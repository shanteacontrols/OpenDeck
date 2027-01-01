"""Exercise the formatter's documentation check with real Doxygen output."""

import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

CHECK = Path(__file__).resolve().parents[2] / "scripts/check_doxygen.py"


class DoxygenCheck(unittest.TestCase):
    def test_formatter_propagates_errors_and_skips_build_output(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            subprocess.run(["git", "init", "--quiet"], cwd=root, check=True)
            scripts = root / "scripts"
            scripts.mkdir()
            for name in ("code_format.py", "check_doxygen.py"):
                shutil.copy(CHECK.parent / name, scripts)
            (root / ".clang-format").write_text("BasedOnStyle: LLVM\n")
            build = root / "app/build"
            build.mkdir(parents=True)
            generated = build / "generated.hpp"
            generated.write_text("void generated( );\n")
            header = root / "app/store.hpp"
            header.write_text("""struct Store {
  /// Refresh the catalog.
  virtual void scan() = 0;
};
struct Presets : Store {
  void scan( ) override;
};
""")

            def format_source(*args):
                return subprocess.run(
                    [sys.executable, "scripts/code_format.py", *args],
                    cwd=root,
                    capture_output=True,
                    text=True,
                )

            original = header.read_text()
            result = format_source("--check")
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(header.read_text(), original)
            self.assertIn("Presets::scan needs a Doxygen comment", result.stderr)
            result = format_source()
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("Presets::scan needs a Doxygen comment", result.stderr)
            self.assertIn("void scan() override;", header.read_text())
            self.assertEqual(generated.read_text(), "void generated( );\n")
            result = format_source("--check")
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("0 need formatting", result.stdout)
            self.assertIn("Presets::scan needs a Doxygen comment", result.stderr)
            header.write_text(
                header.read_text().replace(
                    "  void scan() override;",
                    "  /// Reload user presets from disk.\n  void scan() override;",
                )
            )
            result = format_source()
            self.assertEqual(result.returncode, 0, result.stderr)
            result = format_source("--check")
            self.assertEqual(result.returncode, 0, result.stderr)

    def run_check(self, source):
        with tempfile.TemporaryDirectory() as directory:
            file = Path(directory) / "sample input.hpp"
            file.write_text(source)
            return subprocess.run(
                [sys.executable, CHECK],
                input=json.dumps([str(file)]),
                capture_output=True,
                text=True,
                cwd=directory,
            )

    def test_public_constexpr_declarations_require_prose(self):
        result = self.run_check("""
constexpr int global_limit = 10;
namespace audio {
inline constexpr auto rate = 48000;
struct BufferConfig {
    static constexpr unsigned playback_delay_ms = 250;
    /** */
    static constexpr unsigned empty = 0;
    /// Minimum and maximum queue lengths in frames.
    static constexpr unsigned minimum = 1, maximum = 32;
    unsigned frames;
protected:
    static constexpr int hidden = 1;
};
class Worker {
    static constexpr int internal = 2;
public:
    static constexpr int capacity = 4;
};
}
""")
        self.assertNotEqual(result.returncode, 0)
        for name in ("global_limit", "rate", "playback_delay_ms", "empty", "capacity"):
            self.assertIn(f"{name} needs a Doxygen comment", result.stderr)
        self.assertEqual(
            result.stderr.count("needs a Doxygen comment"), 5, result.stderr
        )

    def test_partial_empty_absent_and_unknown_parameter_docs_fail(self):
        for tags, missing in [
            ("@param rate Graph rate in Hz.", "frames"),
            ("@param rate Graph rate in Hz.\n * @param frames", "frames"),
            ("", "rate"),
            ("@param rate Graph rate in Hz.\n * @param count Block size.", "count"),
        ]:
            with self.subTest(tags=tags):
                result = self.run_check(
                    f"/** @brief Process audio.\n * {tags}\n */\n"
                    "void process(unsigned rate, unsigned frames);\n"
                )
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("sample input.hpp:", result.stderr)
                self.assertIn(missing, result.stderr)

    def test_parameter_tags_alone_do_not_describe_the_function(self):
        result = self.run_check(
            "/// @param rate Graph rate in Hz.\nvoid start(unsigned rate);\n"
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("start needs a Doxygen comment", result.stderr)

    def test_return_docs_are_required_and_must_not_be_empty(self):
        for tag in ("", "@return", "@retval false"):
            with self.subTest(tag=tag):
                result = self.run_check(f"""/**
 * @brief Transform a block.
 * @param block Buffer to transform.
 * {tag}
 */
static bool aes_block(unsigned char* block);
""")
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("sample input.hpp:", result.stderr)
                self.assertIn(
                    "return" if not tag else tag[1:].split()[0], result.stderr
                )

    def test_result_types_and_lifetime_methods(self):
        result = self.run_check("""
struct Engine {
    /// Create an idle engine.
    explicit Engine();
    /// Stop the worker.
    virtual ~Engine();
    /// Clear the buffers.
    auto reset() -> void;
    /// Read the current frame.
    /// @return Pointer to the frame, or null when idle.
    void* frame();
    /// Try to start playback.
    /// @retval true Playback started.
    /// @retval false The device is busy.
    bool start();
};
""")
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_conversion_and_trailing_return_require_docs(self):
        result = self.run_check("""
struct Engine {
    /// Check readiness.
    explicit operator bool() const;
    /// Read the graph rate.
    auto rate() const -> unsigned;
};
""")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Engine::operator bool", result.stderr)
        self.assertIn("Engine::rate", result.stderr)

    def test_require_explicit_public_docs_including_overrides(self):
        result = self.run_check("""
struct Store {
    /// Refresh the catalog.
    virtual void scan() = 0;
};
class Presets : public Store {
public:
    Presets();
    ~Presets();
    // Ordinary comment
    void scan() override;
    static int size() { return 0; }
    bool operator==(const Presets&) const;
};
struct Port { virtual void open() = 0; };
void helper(int value);
""")
        self.assertNotEqual(result.returncode, 0)
        for method in (
            "Presets::Presets",
            "Presets::~Presets",
            "Presets::scan",
            "Presets::size",
            "Presets::operator==",
            "Port::open",
            "helper",
        ):
            self.assertIn(method, result.stderr)

    def test_defaulted_deleted_and_nonpublic_methods_need_no_docs(self):
        result = self.run_check("""
class Engine {
public:
    Engine() = default;
    ~Engine() = default;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    bool operator==(const Engine&) const = default;
protected:
    void prepare();
private:
    void helper(int value);
};
""")
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_documented_declaration_covers_definition(self):
        result = self.run_check("""
struct Engine {
    /** @brief Start the graph.
     * @param rate Graph rate in Hz.
     */
    void start(unsigned rate);
};
void Engine::start(unsigned rate) {}

""")
        self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
