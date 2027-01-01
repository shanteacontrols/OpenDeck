/*
 * SPDX-License-Identifier: Apache-2.0
 * Modified from Zephyr dmic_rp2040_pio.c (Arduino s.r.l. and affiliates)
 * and OpenPDMFilter (Copyright (c) 2018 STMicroelectronics).
 * Fixed 16 kHz, mono, decimation 64. One state per stream.
 */
#pragma once
#include <stdint.h>

struct filter_state {
    int32_t carry, delayed, previous, high, low;
};

struct contribution {
    uint32_t outer, middle;
};

/* A nibble table keeps all three partial sums in 2048 bytes of flash. */
static const struct contribution weights[16][16] = {
#include "pdm_weights.inc"
};

static inline void decimate(struct filter_state *s, const uint8_t *raw, int16_t *pcm,
                            unsigned count, int gain)
{
    for (unsigned i = 0; i < count; ++i) {
        /* Each outer stage sums to 43680 at most, so adding two packed
         * 16-bit lanes cannot carry from the lower lane into the upper. */
        uint32_t outer = 0, middle = 0;
        const struct contribution(*row)[16] = weights;
        for (unsigned j = 0; j < 8; ++j) {
            unsigned byte = *raw++;
            const struct contribution *hi = &row[0][byte >> 4];
            const struct contribution *lo = &row[1][byte & 15];
            outer += hi->outer + lo->outer;
            middle += hi->middle + lo->middle;
            row += 2;
        }
        int32_t a = outer & 65535, b = middle, c = outer >> 16;
        /* The complete kernel sums to 64^3. Center the unipolar bitstream. */
        int32_t z = s->carry + c - 131072;
        s->carry = s->delayed + b;
        s->delayed = a;
        /* Q8 coefficients for the original 10 Hz HP and 8 kHz LP.
         * The centered input is bounded by +/-131072. Even a full-scale
         * reversal fits in 32 bits after the Q8 multiply. */
        s->high = (254 * (s->high + z - s->previous)) >> 8;
        s->previous = z;
        s->low = (62 * s->low + 194 * s->high) >> 8;
        /* Supported gains are multiples of 4 that divide 256 exactly. */
        int32_t out = s->low * (gain / 4);
        pcm[i] = out < -32700 ? -32700 : out > 32700 ? 32700 : out;
    }
}
