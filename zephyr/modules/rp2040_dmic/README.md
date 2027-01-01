# OpenDeck RP2040 DMIC

This opt-in Zephyr module adapts the RP2040 PIO driver for one 16 kHz,
16-bit mono stream with a 1.024 MHz PDM clock and 64× decimation.

## Use from a Zephyr application

Append the absolute path of this directory to `EXTRA_ZEPHYR_MODULES`
before `find_package(Zephyr ...)`. Use these application settings.

```conf
CONFIG_AUDIO=y
CONFIG_AUDIO_DMIC=y
CONFIG_OPENDECK_RP2040_DMIC=y
```

Enable DMA and one PIO controller. Add one `opendeck,rp2040-pdm` child
with pinctrl groups named `clk_gpio` and `din_gpio`. Select one pin on
the same PIO controller for each group and set `input-enable` on
`din_gpio`. Use the system clock (`RPI_PICO_CLKID_CLK_SYS`) and a
dedicated DMA channel named `rx`. Supported `gain` values are 4, 8 and 16.
The driver defaults to off and selects DMA when enabled. Leave Zephyr's
`CONFIG_AUDIO_DMIC_RPI_PICO_PIO` at its default. Nodes using
`raspberrypi,rp2040-pdm` continue to use Zephyr's driver. Use only one
compatible per microphone.

Use Zephyr's DMIC API. Provide a PCM slab with a block size divisible
by 128 bytes and return each block to the slab after use. Use a single
reader and serialize configure, start, read and stop. Configuration can
run on another thread before capture starts. Start returns immediately.
The read call decimates 512-byte chunks as they arrive. Keep reading
during capture because the ring holds only five completed chunks (20 ms).
The interrupt synchronization assumes single-core operation.

## Optional capture diagnostics

Diagnostics are off by default. To enable them, set
`CONFIG_OPENDECK_RP2040_DMIC_DIAGNOSTICS=y` in the application configuration,
include `<opendeck/rp2040_dmic.h>` and call
`capture_snapshot()` from the reader thread. It returns and clears the
counters. Timing uses Zephyr hardware cycles. When disabled, the driver
omits the snapshot API, counter storage and timing reads. DMA error
handling and buffer ownership are unchanged.

## Check the filter

With `ZEPHYR_BASE` set, run `python3 zephyr/modules/rp2040_dmic/tests/check_filter.py`
from the repository root. The test compiles the checked-out Zephyr
reference and the optimized filter with a host C compiler and UBSan.
