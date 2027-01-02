/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/shared/common.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace opendeck::firmware::io::microphone
{
    /**
     * @brief Converts a microphone level to a linear PCM magnitude.
     *
     * @param level Tenths of a percent of full scale.
     *
     * @return Rounded PCM magnitude from 0 to 32768.
     */
    constexpr uint16_t level_to_pcm(uint16_t level)
    {
        constexpr uint32_t FULL_SCALE = 1U << 15;

        return static_cast<uint16_t>((std::min(level, LEVEL_MAX) * FULL_SCALE + LEVEL_MAX / 2) / LEVEL_MAX);
    }

    /**
     * @brief Computes the integer RMS level of a nonempty PCM block.
     *
     * @param squares Sum of squared sample values.
     * @param count Number of samples in the block, greater than zero.
     *
     * @return RMS rounded down and limited to the full-scale magnitude of 32768.
     */
    inline uint16_t rms_level(uint64_t squares, size_t count)
    {
        const uint64_t     mean_square   = squares / count;
        constexpr uint32_t MAX_MAGNITUDE = 1U << 15;
        constexpr uint32_t MAX_SQUARE    = MAX_MAGNITUDE * MAX_MAGNITUDE;
        uint32_t           root          = 0;

        if (mean_square >= MAX_SQUARE)
        {
            return MAX_MAGNITUDE;
        }

        for (uint32_t bit = MAX_MAGNITUDE / 2; bit != 0; bit >>= 1)
        {
            const uint32_t candidate = root | bit;

            if (candidate * candidate <= static_cast<uint32_t>(mean_square))
            {
                root = candidate;
            }
        }

        return static_cast<uint16_t>(root);
    }
}    // namespace opendeck::firmware::io::microphone
