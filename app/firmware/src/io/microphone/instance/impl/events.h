/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/impl/amplitude.h"

namespace opendeck::firmware::io::microphone
{
    /** @brief Detects sustained levels and sudden rises in successive PCM blocks. */
    class Events
    {
        public:
        /** @brief Default envelope level that opens the gate, in PCM units. */
        static constexpr uint16_t DEFAULT_THRESHOLD = 4096;

        /** @brief Default distance between the gate's opening and closing levels. */
        static constexpr uint16_t DEFAULT_HYSTERESIS = 512;

        /** @brief Default minimum increase in RMS level for an onset. */
        static constexpr uint16_t DEFAULT_ONSET_RISE = 512;

        /** @brief Detection settings in the same linear PCM units as Amplitude::Result. */
        struct Config
        {
            uint16_t threshold  = DEFAULT_THRESHOLD;     ///< Opening level. Zero disables the gate.
            uint16_t hysteresis = DEFAULT_HYSTERESIS;    ///< Closing margin, limited to the opening level.
            uint16_t onset_rise = DEFAULT_ONSET_RISE;    ///< Minimum rise per block. Zero disables onsets.
        };

        /** @brief Gate state and onset pulse for one block. */
        struct Result
        {
            bool     threshold_active = false;    ///< Stays active until the envelope reaches the closing level.
            bool     onset            = false;    ///< True only on the first block of a qualifying rise.
            uint16_t onset_strength   = 0;        ///< RMS increase above the previous level or noise floor, whichever is higher.
        };

        /**
         * @brief Applies new detection settings and clears the previous history.
         *
         * @param config Gate and onset settings in linear PCM units.
         */
        void configure(const Config& config);

        /**
         * @brief Updates the gate from the envelope and detects an onset from the RMS rise.
         *
         * @param amplitude Measurements for the next block in capture order.
         *
         * @return The current gate state and any onset. The first block establishes
         *         the RMS baseline without emitting an onset.
         */
        Result process(const Amplitude::Result& amplitude);

        /** @brief Closes the gate and clears onset history while preserving the settings. */
        void reset();

        private:
        Config   _config           = {};
        uint16_t _previous_rms     = 0;
        bool     _have_previous    = false;
        bool     _rising           = false;
        bool     _threshold_active = false;
    };
}    // namespace opendeck::firmware::io::microphone
