/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/impl/amplitude.h"
#include "firmware/src/io/microphone/shared/common.h"

namespace opendeck::firmware::io::microphone
{
    /** @brief Detects sustained sound and sudden rises in successive PCM blocks. */
    class Events
    {
        public:
        /** @brief User controls for sound and transient detection. */
        struct Config
        {
            uint16_t detection_level       = DEFAULT_DETECTION_LEVEL;          ///< Tenths of a percent of full scale.
            uint16_t transient_sensitivity = DEFAULT_TRANSIENT_SENSITIVITY;    ///< Sensitivity from 0 to 100 percent.
        };

        /** @brief Sound state and transient pulse for one block. */
        struct Result
        {
            bool     sound_detected     = false;    ///< Remains active until the envelope falls to the closing level.
            bool     transient_detected = false;    ///< True on the first qualifying rise outside the cooldown.
            uint16_t transient_strength = 0;        ///< RMS increase above the previous level or noise floor, whichever is higher.
        };

        /** @brief Starts with the default sound and transient settings. */
        Events();

        /**
         * @brief Converts user settings to PCM units and clears detection history.
         *
         * @param config Sound detection level and transient sensitivity.
         */
        void configure(const Config& config);

        /**
         * @brief Updates detection parameters while retaining sound state and transient history.
         *
         * @param config New sound level and transient sensitivity.
         */
        void update_config(const Config& config);

        /**
         * @brief Detects sound from the envelope and transients from RMS increases.
         *
         * @param amplitude Measurements for the next block in capture order.
         * @param now_ms Monotonic time in milliseconds.
         *
         * @return Sound state and any transient. The first block establishes
         *         the RMS baseline without emitting a transient.
         */
        Result process(const Amplitude::Result& amplitude, int64_t now_ms);

        /** @brief Clears sound state, transient history and cooldown while preserving settings. */
        void reset();

        private:
        uint16_t _detection_level   = 0;
        uint16_t _release_level     = 0;
        uint16_t _transient_rise    = 0;
        int64_t  _next_transient_ms = 0;
        uint16_t _previous_rms      = 0;
        bool     _have_previous     = false;
        bool     _rising            = false;
        bool     _sound_detected    = false;
    };
}    // namespace opendeck::firmware::io::microphone
