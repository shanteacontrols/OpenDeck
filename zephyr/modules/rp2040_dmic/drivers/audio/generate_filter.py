"""Generate the RP2040 OpenPDMFilter sinc³ weights for 64:1, MSB first."""

import sys
from pathlib import Path


def weights():
    taps = [1]
    for _ in range(3):
        taps = [sum(taps[max(0, i - 63) : i + 1]) for i in range(len(taps) + 63)]
    taps = [0, *taps, 0]
    assert len(taps) == 192 and sum(taps) == 64**3
    assert sum(taps[:64]) == sum(taps[-64:]) == 43680
    for pos in range(16):
        yield "{"
        for value in range(16):
            indices = [4 * pos + i for i in range(4) if value & (8 >> i)]
            sums = [sum(taps[stage * 64 + i] for i in indices) for stage in range(3)]
            assert max(sums) <= 65535
            yield "{%du,%du}," % (sums[0] | (sums[2] << 16), sums[1])
        yield "},"


if __name__ == "__main__":
    Path(sys.argv[1]).write_text("\n".join(weights()) + "\n")
