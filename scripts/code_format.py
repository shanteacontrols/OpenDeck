#!/usr/bin/env python3
"""Format OpenDeck C/C++ sources and check Doxygen documentation."""

import argparse
import difflib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
EXTENSIONS = {".c", ".h", ".cc", ".cpp", ".cxx", ".hpp", ".tpp"}
EXCLUDED = {"build", "generated", "modules", "third_party"}


def source_files():
    """Include new sources, excluding ignored files, deleted files and symlinks."""
    names = subprocess.check_output(
        [
            "git",
            "ls-files",
            "-z",
            "--cached",
            "--others",
            "--exclude-standard",
            "--deduplicate",
            "--",
            "app",
            "module",
            "tests",
        ],
        cwd=ROOT,
    )
    for name in names.split(b"\0"):
        path = ROOT / os.fsdecode(name)
        if path.suffix not in EXTENSIONS or EXCLUDED.intersection(path.relative_to(ROOT).parts):
            continue
        if path.is_file() and path.resolve() == path:
            yield path


# Keep multiline tokens and continued macros intact. Only the unmasked code
# determines whether a line opens a block or ends a statement.
TOKEN = re.compile(
    r"(?:/\*|//)[ \t]*clang-format off\b[\s\S]*?"
    r"(?://[ \t]*clang-format on\b|/\*[ \t]*clang-format on[ \t]*\*/|\Z)"
    r'|R"([^\s()\\]{0,16})\([\s\S]*?\)\1"'
    r'|"(?:\\[\s\S]|[^"\\])*"'
    r"|'(?:\\[\s\S]|[^'\\\n])*'"
    r"|/\*[\s\S]*?\*/|//(?:\\\n|[^\n])*|\\\n|\n"
)


def logical_lines(text):
    """Yield the original text and the code outside comments and literals."""
    start = end = 0
    code = ""
    for token in TOKEN.finditer(text):
        code += text[end : token.start()]
        end = token.end()
        if token[0] == "\n":
            yield text[start:end], code.strip()
            start = end
            code = ""
        else:
            code += " "
    if start < len(text):
        yield text[start:], (code + text[end:]).strip()


# C++ declarations in OpenDeck frequently use qualified names, templates
# and references. Keep them in the same group as plain C declarations.
VARIABLE = re.compile(
    r"(?!(?:return|goto|break|continue|case|else|if|for|while|switch|do|using|throw)\b)"
    r"(?:\[\[.*?\]\]\s*)*"
    r"(?:(?:static|extern|const|constexpr|volatile|signed|unsigned|long|struct|enum)\s+)*"
    r"[\w:]+(?:<[^;{}]+>)?(?:\s+|\s*[*&]+\s*)(?:const\s+)?\w+\s*[=;{(\[]"
)
ASSIGNMENT = re.compile(
    r"(?:\*\w+_cast<[^>]+>\([^)]+\)|\**[\w:]+(?:(?:\.|->)\w+(?:\(\))?|\[[^]]+\])*)"
    r"\s*(?:=(?!=)|[+\-*/%&|^]=|<<=|>>=)"
)
CONTROL = re.compile(r"(?:if(?: constexpr)?|while|for|switch)\s*\(|do\b")
CASE = re.compile(r"(?:case\b.*|default\s*):")
SIMPLE_CASE = re.compile(r"(?:break|return\b[^;]*);")
CALL = re.compile(r"(?!(?:return|sizeof|static_assert)\b)\w+\s*\(")
DOC = re.compile(r"\s*(?:/\*[*!]|//[/!])(?!<)")
EMPTY_INITIALIZER = re.compile(
    r"(?:\[\[.*?\]\]\s*)*"
    r"(?:(?:inline|static|thread_local|mutable|const|constexpr|constinit|volatile|signed|unsigned|long)\s+)*"
    r"(?!(?:class|struct|union|enum|return|co_return|co_yield|throw|new|delete|else|using|typedef)\b)"
    r"[\w:]+(?:<[^;{}=]+>)?\**\s+(?:const\s+)?\w+(?:\[[^\]]*\])*"
    r"\s*\{\s*\};"
)


def brace_cases(lines):
    """Keep a lone break or single-line return unbraced, including stacked cases."""
    # Work backwards so inserting braces leaves earlier label positions intact.
    for i in reversed(range(len(lines))):
        raw, label = lines[i]
        if not CASE.fullmatch(label):
            continue

        # Simplify existing blocks before adding breaks to returning cases.
        # Match the raw braces and break so attached comments are preserved.
        if (
            i + 3 < len(lines)
            and lines[i + 1][0].strip() == "{"
            and SIMPLE_CASE.fullmatch(lines[i + 2][1])
            and lines[i + 3][0].strip() == "}"
        ):
            lines[i + 1 : i + 4] = [lines[i + 2]]

        if i + 1 < len(lines) and SIMPLE_CASE.fullmatch(lines[i + 1][1]):
            following = i + 2
            while following < len(lines) and not lines[following][0].strip():
                following += 1
            if following < len(lines) and lines[following][0].strip() == "break;":
                del lines[i + 2 : following + 1]
            continue

        # zenv aligns labels, case braces and the switch's closing brace.
        # Stacked labels share one body. Never span a preprocessor boundary.
        indent = raw[: len(raw) - len(raw.lstrip())]
        body = []
        for j in range(i + 1, len(lines)):
            text, code = lines[j]
            if "clang-format off" in text:
                break
            if not code:
                continue
            if not text.startswith(indent + " ") or code.startswith("#"):
                break
            body.append(j)
        else:
            continue
        if not body or not (CASE.fullmatch(code) or code == "}"):
            continue

        last = body[-1]
        text, statement = lines[last]
        if len(body) == 1 and SIMPLE_CASE.fullmatch(statement):
            continue

        # Only move a top-level break outside the block.
        end = last + 1
        first = lines[body[0]][0]
        if statement == "break;" and len(text) - len(text.lstrip()) == len(first) - len(
            first.lstrip()
        ):
            end = last
            while not lines[end - 1][0].strip():
                end -= 1
        lines.insert(end, (indent + "}\n", "}"))
        lines.insert(i + 1, (indent + "{\n", "{"))


def statement_groups(code):
    """Mark complete statements, skipping fields, parameters and initializers."""
    groups = {}
    starts, ends = {}, {}
    blocks = []
    previous = ""
    for i, line in enumerate(code):
        if not line or line.startswith("#"):
            continue
        if line == "{":
            # zenv puts the opening brace on its own line. A function can
            # also be a method in a class or a function inside a namespace.
            if CASE.fullmatch(previous):
                blocks.append("case")
            elif CONTROL.match(previous) or previous in ("else", "do", "try", "{"):
                blocks.append("block")
            elif ")" in previous or previous.endswith("]"):
                blocks.append("function")
            else:
                blocks.append("type")
        elif line.startswith("}") and blocks:
            if blocks.pop() == "case":
                ends[i] = "case"
        elif blocks and blocks[-1] == "case" and previous.endswith(("{", "}", ";", ":")):
            if re.match(r"return\b", line):
                groups[i] = "case_return"
        elif (
            blocks
            and blocks[-1] in ("block", "function")
            and previous.endswith(("{", "}", ";", ":"))
        ):
            if VARIABLE.match(line) or ASSIGNMENT.match(line):
                groups[i] = "variable"
            elif CALL.match(line) and not CONTROL.match(line):
                groups[i] = "call"
            elif blocks[-1] == "function" and re.match(r"return\b", line):
                groups[i] = "return"
        if line != "{" and line.endswith("{"):
            blocks.append("initializer")
        previous = line

    for i, kind in groups.items():
        depth = 0
        for j in range(i, len(code)):
            line = code[j]
            if line.startswith("#"):
                break
            depth += sum(line.count(c) for c in "([{") - sum(line.count(c) for c in ")]}")
            if depth < 0:
                break
            if depth == 0 and line.endswith(";"):
                if kind != "return" or (j + 1 < len(code) and code[j + 1].startswith("}")):
                    starts[i] = kind
                    ends[j] = kind
                break
    return starts, ends


def space_code(text):
    """Add case braces and adjust blank lines between complete logical lines."""
    lines = list(logical_lines(text))
    brace_cases(lines)
    code = [line for _, line in lines]
    starts, ends = statement_groups(code)
    nonempty = [i for i, line in enumerate(code) if line]
    # Keep the explicit break after a braced case even when its last
    # statement returns. Leave existing breaks and fallthroughs alone.
    for previous, closing, following in zip(nonempty, nonempty[1:], nonempty[2:]):
        if (
            ends.get(previous) == "case_return"
            and ends.get(closing) == "case"
            and (CASE.fullmatch(code[following]) or code[following] == "}")
        ):
            raw, line = lines[closing]
            indent = raw[: len(raw) - len(raw.lstrip())]
            lines[closing] = (raw + indent + "break;\n", line)

    # Only a header guard gets padding inside its final #endif.
    guard_end = None
    if len(nonempty) >= 3:
        match = re.fullmatch(r"#ifndef\s+(\w+)", code[nonempty[0]])
        if match and code[nonempty[1]] == f"#define {match[1]}":
            guard_end = nonempty[-1]

    result = []
    previous = None
    for i, (raw, line) in enumerate(lines):
        if not raw.strip():
            result.append(raw)
            continue
        # Match the entire declaration so temporaries such as return T{} stay intact.
        if EMPTY_INITIALIZER.fullmatch(line) and raw.lstrip().startswith(line):
            declaration = line[: line.rindex("{")].rstrip()
            raw = raw.replace(line, declaration + " = {};", 1)
        if previous is not None:
            before = code[previous]
            after = starts.get(i)
            prior = ends.get(previous)
            blank = i > previous + 1
            if i == guard_end and line == "#endif":
                blank = True
            elif re.match(r"#\s*(?:if|ifdef|ifndef|elif|else)\b", before) or re.match(
                r"#\s*(?:elif|else|endif)\b", line
            ):
                blank = False
            elif re.match(r"\s*}\s*//\s*namespace\b", raw):
                blank = False
            elif before == "#pragma once":
                blank = True
            elif any(
                before.startswith(d) and not line.startswith(d) for d in ("#include", "#define")
            ):
                blank = True
            elif before.endswith((";", "}", ",")) and DOC.match(raw):
                blank = True
            elif before == "};" and re.match(r"(?:class|struct|union|enum)\b", line):
                blank = True
            elif prior == "case" and line == "break;":
                blank = False
            elif before == "}" and not re.match(r"}|else\b|catch\b|while\b|[),;]", line):
                blank = True
            elif CONTROL.match(line) and before.endswith(";"):
                blank = True
            elif prior == after == "call":
                blank = False
            elif after == "variable" and prior != "variable" and before.endswith(";"):
                blank = True
            elif prior == "variable" and after != "variable" and not line.startswith(("}", "#")):
                blank = True
            elif after == "return" and before.endswith(";"):
                blank = True

            if blank and i == previous + 1:
                result.append("\n")
            elif not blank:
                for _ in range(i - previous - 1):
                    result.pop()
        result.append(raw)
        previous = i
    return "".join(result)


def clang_format(paths, style):
    """Run bounded batches, including paths that contain spaces."""
    clang = os.environ.get("CLANG_FORMAT", "clang-format")
    for start in range(0, len(paths), 100):
        subprocess.run(
            [clang, f"--style=file:{style}", "-i", *paths[start : start + 100]],
            check=True,
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="show differences without writing")
    args = parser.parse_args()
    if not shutil.which("doxygen"):
        parser.error("Doxygen is required to check C/C++ documentation. Install doxygen and retry.")

    style = ROOT / ".clang-format"
    if not style.is_file():
        workspace = Path(os.environ.get("ZEPHYR_WS", ROOT.parent))
        style = workspace / "zenv/clang-format/.clang-format"
    if not style.is_file():
        parser.error(f"missing clang-format style: {style}")

    # Work on copies so check mode and failed tool invocations never modify sources.
    with tempfile.TemporaryDirectory() as directory:
        files = {}
        for path in source_files():
            copy = Path(directory) / path.relative_to(ROOT)
            copy.parent.mkdir(parents=True, exist_ok=True)
            copy.write_bytes(path.read_bytes())
            files[copy] = path

        clang_format(list(files), style)
        changed = []
        for copy in files:
            text = copy.read_text()
            spaced = space_code(text)
            if text != spaced:
                copy.write_text(spaced)
                changed.append(copy)
        # Re-align columns after splitting or merging declaration groups.
        clang_format(changed, style)

        count = 0
        for copy, path in files.items():
            original = path.read_bytes()
            formatted = copy.read_bytes()
            if original == formatted:
                continue
            count += 1
            name = str(path.relative_to(ROOT))
            if args.check:
                diff = difflib.unified_diff(
                    original.decode().splitlines(True),
                    formatted.decode().splitlines(True),
                    name,
                    name,
                )
                print("".join(diff), end="")
            else:
                path.write_bytes(formatted)
        print(
            f"{len(files)} source files, {count} {'need formatting' if args.check else 'formatted'}"
        )

        print("Checking Doxygen comments", flush=True)
        result = subprocess.run(
            [sys.executable, ROOT / "scripts/check_doxygen.py"],
            cwd=ROOT,
            input=json.dumps([str(path.relative_to(ROOT)) for path in files.values()]),
            text=True,
        )
        return int(result.returncode != 0 or (args.check and count > 0))


if __name__ == "__main__":
    raise SystemExit(main())
