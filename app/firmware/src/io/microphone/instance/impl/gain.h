/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/shared/common.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace opendeck::firmware::io::microphone
{
    /**
     * @brief Amplifies a PCM block in place and clips to the signed 16-bit range.
     *
     * @param samples Writable mono samples shared by all analyses.
     * @param gain_db Whole decibels of gain, limited to MAX_GAIN_DB.
     */
    inline void apply_gain(std::span<int16_t> samples, uint16_t gain_db)
    {
        if (!gain_db)
        {
            return;
        }

        // Nine fractional bits keep even the 100x product within signed 32 bits.
        constexpr int32_t     SCALE   = 1 << 9;
        static constexpr auto FACTORS = []()
        {
            // Generate 10^(dB/20) at compile time with extra fractional bits.
            constexpr uint64_t                    UNIT    = 1U << 24;
            constexpr uint64_t                    DB_STEP = 18824346;    // round(10^(1/20) * UNIT)
            constexpr uint64_t                    DIVISOR = UNIT / SCALE;
            std::array<uint16_t, MAX_GAIN_DB + 1> factors = {};
            uint64_t                              factor  = UNIT;

            for (auto& entry : factors)
            {
                entry  = static_cast<uint16_t>((factor + DIVISOR / 2) / DIVISOR);
                factor = (factor * DB_STEP + UNIT / 2) / UNIT;
            }

            return factors;
        }();

        const int32_t gain = FACTORS[std::min(gain_db, MAX_GAIN_DB)];

        for (auto& sample : samples)
        {
            const int32_t product = sample * gain;
            const int32_t rounded = (product + (product < 0 ? -SCALE / 2 : SCALE / 2)) / SCALE;

            sample = static_cast<int16_t>(std::clamp<int32_t>(rounded, INT16_MIN, INT16_MAX));
        }
    }
}    // namespace opendeck::firmware::io::microphone
