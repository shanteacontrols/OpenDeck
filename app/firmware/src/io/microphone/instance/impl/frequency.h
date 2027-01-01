/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>
#include <span>

namespace opendeck::firmware::io::microphone
{
    /** @brief Splits mono PCM into three overlapping bands using fixed-point filters. */
    class Frequency
    {
        public:
        /** @brief Band RMS levels in linear PCM units from 0 to 32768 inclusive. */
        struct Result
        {
            uint16_t bass   = 0;    ///< Low frequencies below approximately 250 Hz, including DC.
            uint16_t mid    = 0;    ///< Frequencies between approximately 250 Hz and 2 kHz.
            uint16_t treble = 0;    ///< High frequencies above approximately 2 kHz.
        };

        /**
         * @brief Derives both filter coefficients and clears the previous stream's history.
         *
         * @param sample_rate Mono samples per second.
         *
         * @return `true` for rates of at least 8 kHz with representable coefficients.
         */
        bool configure(uint32_t sample_rate);

        /**
         * @brief Measures a block while preserving filter history between calls.
         *
         * @param samples Borrowed mono samples in capture order.
         *
         * @return Band levels, or zeros for an empty block or unconfigured stream.
         */
        Result process(std::span<const int16_t> samples);

        /** @brief Clears filter history while preserving the configured sample rate. */
        void reset();

        private:
        struct LowPass
        {
            int32_t coefficient = 0;
            int32_t state       = 0;

            /**
             * @brief Advances the low-pass filter by one sample.
             *
             * @param midpoint Average of adjacent inputs with five fractional bits.
             *
             * @return Filtered sample rounded to the nearest PCM unit.
             */
            int32_t update(int32_t midpoint);
        };

        LowPass _lower    = {};
        LowPass _upper    = {};
        int32_t _previous = 0;
    };
}    // namespace opendeck::firmware::io::microphone
