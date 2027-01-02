"""Regression tests for OpenDeck's C++ formatting rules."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from code_format import space_code


class EmptyInitializers(unittest.TestCase):
    def test_declarations(self):
        for declaration in (
            "k_sem _ready",
            "inline static k_mem_slab pcm_slab",
            "std::array<uint8_t, 4> address",
            "std::span<const int16_t> samples",
            "char buffer[8]",
            "const char* text",
        ):
            with self.subTest(declaration=declaration):
                original = f"    {declaration}{{}};  ///< Buffer\n"
                expected = f"    {declaration} = {{}};  ///< Buffer\n"
                self.assertEqual(space_code(original), expected)
                self.assertEqual(space_code(expected), expected)

    def test_preserve_other_braces(self):
        for source in (
            "return Response{};",
            "factor * Value{};",
            "return {};",
            "auto value = Response{};",
            "int value{42};",
            "struct Empty {};",
            "class Empty final {};",
            "void foo() {};",
            "const char* text = \"k_sem ready{};\";",
            "// k_sem ready{};",
            "#define READY k_sem ready{};",
            "// clang-format off\nk_sem ready{};\n// clang-format on",
        ):
            with self.subTest(source=source):
                self.assertEqual(space_code(source), source)
