/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief MIDI Clock timing for output pulses.
 */

#pragma once

#include "firmware/src/io/outputs/shared/midi_output_value.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace opendeck::firmware::io::outputs
{
    /**
     * @brief Tracks a common lit or dark phase for outputs assigned to the same pulse rate.
     *
     * The output handler calls advance() once per incoming MIDI Clock message while
     * pulsing is enabled and applies the reported changes to the corresponding outputs.
     */
    class MidiPulseClock
    {
        public:
        /** @brief Number of timed pulse rates, excluding PulseSpeed::NoPulse. */
        static constexpr std::size_t RATE_COUNT = static_cast<std::size_t>(PulseSpeed::NoPulse);

        /** @brief Phase changes indexed by the numeric value of each timed PulseSpeed. */
        using Changes = std::array<std::optional<bool>, RATE_COUNT>;

        /** @brief Initializes all rates at tick zero in the lit phase. */
        MidiPulseClock()
        {
            reset();
        }

        /**
         * @brief Clears the local tick counts and returns all rates to the lit phase.
         *
         * Each rate stays lit until its full toggle interval has elapsed.
         *
         * @return The lit phase for every timed rate.
         */
        Changes reset()
        {
            _ticks.fill(0);
            _phase.fill(true);

            Changes changes;

            changes.fill(true);

            return changes;
        }

        /**
         * @brief Counts one incoming MIDI Clock tick for every rate.
         *
         * @return For each rate, `true` when it toggles to lit, `false` when it toggles
         *         to dark, or `std::nullopt` when its phase stays the same.
         */
        Changes advance()
        {
            Changes changes = {};

            for (std::size_t i = 0; i < RATE_COUNT; i++)
            {
                if (++_ticks[i] >= MIDI_TICKS[i])
                {
                    _ticks[i]  = 0;
                    _phase[i]  = !_phase[i];
                    changes[i] = _phase[i];
                }
            }

            return changes;
        }

        private:
        static constexpr std::array<uint8_t, RATE_COUNT> MIDI_TICKS = { 48, 24, 12 };

        std::array<uint8_t, RATE_COUNT> _ticks = {};
        std::array<bool, RATE_COUNT>    _phase = {};
    };
}    // namespace opendeck::firmware::io::outputs
