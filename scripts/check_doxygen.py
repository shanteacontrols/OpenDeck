"""Validate the formatter's C and C++ inputs without leaving generated docs in the checkout."""

import json
import re
from pathlib import Path
import subprocess
import sys
import tempfile
from xml.etree import ElementTree

# Extract free functions and private members even in files without a file-level comment.
CONFIG = """
QUIET = YES
GENERATE_HTML = NO
GENERATE_LATEX = NO
GENERATE_XML = YES
XML_PROGRAMLISTING = NO
HAVE_DOT = NO
EXTRACT_ALL = YES
INHERIT_DOCS = NO
EXTRACT_ANON_NSPACES = YES
EXTRACT_PRIVATE = YES
EXTRACT_STATIC = YES
EXTENSION_MAPPING = tpp=C++
MACRO_EXPANSION = YES
EXPAND_ONLY_PREDEF = YES
PREDEFINED = "__attribute__(x)="
WARN_IF_DOC_ERROR = YES
WARN_IF_INCOMPLETE_DOC = YES
WARN_AS_ERROR = FAIL_ON_WARNINGS
"""


def description_text(node):
    """Keep prose and inline markup, excluding parameter tables."""
    if node.tag == "parameterlist":
        return
    yield node.text or ""
    for child in node:
        yield from description_text(child)
        yield child.tail or ""


def returns_value(function):
    """Distinguish value results from constructors, destructors and void functions."""
    result = "".join(function.find("type").itertext()).strip()
    result = re.sub(
        r"^(?:(?:constexpr|consteval|inline|explicit|virtual)\b\s*)+", "", result
    )
    if result == "auto":
        args = function.findtext("argsstring", "")
        if "->" in args:
            result = args.split("->", 1)[1].strip()
    if not result:
        # A conversion operator spells the result in its name.
        return function.findtext("name").startswith("operator ")
    return result != "void"


def has_return_description(function):
    """Accept either a result description or individually documented return values."""
    returns = function.findall('.//simplesect[@kind="return"]')
    values = function.findall(
        './/parameterlist[@kind="retval"]/parameteritem/parameterdescription'
    )
    descriptions = returns + values
    return bool(descriptions) and all(
        "".join(item.itertext()).strip() for item in descriptions
    )


def issues(compound, declaration):
    """Require explicit public API docs, including overrides and header functions."""
    function = declaration.get("kind") == "function"
    if not function and not (
        declaration.get("kind") == "variable" and declaration.get("constexpr") == "yes"
    ):
        return
    if function and re.search(
        r"=\s*(?:delete|default)\s*;?\s*$", declaration.findtext("argsstring", "")
    ):
        return
    location = declaration.find("location")
    source = location.get("declfile", location.get("file"))
    line = location.get("declline", location.get("line"))
    name = declaration.findtext("qualifiedname") or declaration.findtext("name")
    prefix = f"{source}:{line}: error: {name}"
    member = compound.get("kind") in ("class", "struct", "union")
    public = (
        declaration.get("prot") == "public"
        if member
        else source.endswith((".h", ".hpp", ".tpp"))
    )
    if not any(
        "".join(description_text(declaration.find(section))).strip()
        for section in ("briefdescription", "detaileddescription")
    ):
        if public:
            yield f"{prefix} needs a Doxygen comment"
        return

    if not function:
        return

    # Doxygen can accept empty tags or skip checking a function that has no tags at all.
    documented = set()
    for item in declaration.findall('.//parameterlist[@kind="param"]/parameteritem'):
        if "".join(item.find("parameterdescription").itertext()).strip():
            documented.update(
                name.text for name in item.findall("parameternamelist/parametername")
            )
    for name in declaration.findall("param/declname"):
        if name.text not in documented:
            yield f"{prefix} needs a description for @param {name.text}"
    if returns_value(declaration) and not has_return_description(declaration):
        yield f"{prefix} needs a description for @return or @retval"


def check(files):
    if not files:
        return True
    with tempfile.TemporaryDirectory(prefix="opendeck-doxygen-") as directory:
        inputs = " ".join(json.dumps(name, ensure_ascii=False) for name in files)
        config = CONFIG + f'OUTPUT_DIRECTORY = "{directory}"\nINPUT = {inputs}\n'
        result = subprocess.run(["doxygen", "-"], input=config, text=True)
        # FAIL_ON_WARNINGS still produces XML. Report missing docs in the same run.
        errors = set()
        for path in (Path(directory) / "xml").glob("*.xml"):
            for compound in ElementTree.parse(path).iterfind("compounddef"):
                for declaration in compound.iterfind(".//memberdef"):
                    errors.update(issues(compound, declaration))
        for error in sorted(errors):
            print(error, file=sys.stderr)
        return result.returncode == 0 and not errors


if __name__ == "__main__":
    sys.exit(0 if check(json.load(sys.stdin)) else 1)
