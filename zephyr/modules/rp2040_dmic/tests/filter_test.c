#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "filter.h"
#include "reference.inc"

int main(void)
{
    uint8_t bytes[512];
    int16_t expected[64], actual[64];
    for (int gain = 4; gain <= 16; gain *= 2) {
        struct filter_state state = {0};
        struct pdm_filter_state original = {
            .Fs = 16000,
            .Decimation = 64,
            .filterGain = gain,
            .MaxVolume = 64,
            .nSamples = 64,
            .HP_HZ = 10,
            .LP_HZ = 8000,
        };
        pdm_filter_init(&original);
        uint32_t seed = 42;
        for (int chunk = 0; chunk < 1024; ++chunk) {
            if (chunk < 128) {
                memset(bytes, chunk < 64 ? 0x00 : 0xff, sizeof(bytes));
            } else if (chunk < 384) {
                memset(bytes, chunk - 128, sizeof(bytes));
            } else {
                for (unsigned j = 0; j < sizeof(bytes); ++j) {
                    seed = seed * 1664525u + 1013904223u;
                    bytes[j] = seed >> 24;
                }
            }
            pdm_filter_decimate_64(bytes, expected, 64, &original);
            decimate(&state, bytes, actual, 64, gain);
            assert(memcmp(expected, actual, sizeof(actual)) == 0);
        }
        printf("Gain %d: 65536 PCM samples identical to Zephyr\n", gain);
    }
}
