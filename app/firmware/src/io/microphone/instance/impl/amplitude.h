/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/shared/common.h"

#include <cstdint>
#include <span>

namespace opendeck::firmware::io::microphone
{
    /** @brief Measures the amplitude of successive signed 16-bit mono PCM blocks. */
    class Amplitude
    {
        public:
        /** @brief Envelope timing and post-gain RMS noise gate settings. */
        struct Config
        {
            uint16_t attack_ms        = DEFAULT_ATTACK_MS;     ///< Response time for rising RMS levels.
            uint16_t release_ms       = DEFAULT_RELEASE_MS;    ///< Response time for falling RMS levels.
            uint16_t noise_gate_level = 0;                     ///< Opening level in tenths of a percent. Zero disables gating.
        };

        /** @brief Linear amplitudes in PCM units from 0 to 32768 inclusive. */
        struct Result
        {
            uint16_t rms         = 0;        ///< Root mean square of the block, including DC.
            uint16_t peak        = 0;        ///< Largest absolute sample in the block.
            uint16_t envelope    = 0;        ///< RMS smoothed with independent attack and release.
            uint16_t noise_floor = 0;        ///< Background estimate measured before gating.
            bool     gated       = false;    ///< True when the gate suppressed this block.
        };

        /**
         * @brief Sets the envelope response and clears the previous stream's history.
         *
         * @param config Envelope timing and noise gate settings.
         * @param sample_rate Number of mono samples per second.
         *
         * @return `false` for a zero sample rate.
         */
        bool configure(const Config& config, uint32_t sample_rate);

        /**
         * @brief Updates envelope timing and gate level without clearing the envelope or noise floor.
         *
         * @param config New envelope timing and noise gate settings.
         */
        void update_config(const Config& config);

        /**
         * @brief Tracks background RMS and applies the gate before envelope smoothing.
         *
         * @param samples Borrowed mono samples in capture order.
         *
         * @return The block measurements, or zeros without advancing history for
         *         an empty block or an unconfigured stream.
         */
        Result process(std::span<const int16_t> samples);

        /** @brief Clears the envelope, noise floor and gate state. */
        void reset();

        private:
        Config   _config      = {};
        uint32_t _sample_rate = 0;
        int32_t  _envelope    = 0;
        int32_t  _noise_floor = 0;
        bool     _gate_open   = false;
    };
}    // namespace opendeck::firmware::io::microphone
