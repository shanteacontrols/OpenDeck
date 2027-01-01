"""Compile the OpenDeck filter and the checked-out Zephyr reference together."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile

module = Path(__file__).resolve().parents[1]
zephyr = Path(os.environ["ZEPHYR_BASE"])
source = (zephyr / "drivers/audio/dmic_rp2040_pio.c").read_text()
# Extract only the standalone C filter, excluding hardware and Zephyr headers.
reference = source[
    source.index("#define PDM_FILTER_SINCN") : source.index(
        "static void pdm_filter_decimate_128"
    )
]
reference = (
    reference[: reference.index("static int32_t pdm_filter_table_mono_128")]
    + reference[reference.index("static void pdm_filter_convolve") :]
)
with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    (work / "reference.inc").write_text(reference)
    subprocess.run(
        [
            sys.executable,
            module / "drivers/audio/generate_filter.py",
            work / "pdm_weights.inc",
        ],
        check=True,
    )
    subprocess.run(
        [
            os.environ.get("CC", "cc"),
            "-std=c11",
            "-O2",
            "-Wall",
            "-Werror",
            "-fsanitize=undefined",
            "-fno-sanitize-recover=all",
            "-I",
            work,
            "-I",
            module / "drivers/audio",
            module / "tests/filter_test.c",
            "-o",
            work / "check",
        ],
        check=True,
    )
    subprocess.run([work / "check"], check=True)
