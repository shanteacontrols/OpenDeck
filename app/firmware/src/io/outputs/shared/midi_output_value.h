/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Multi-value MIDI mapping for outputs.
 */

#pragma once

#include <cstdint>

namespace opendeck::firmware::io::outputs
{
    /**
     * @brief Selects how many incoming MIDI Clock ticks elapse between phase changes.
     */
    enum class PulseSpeed : uint8_t
    {
        Ticks48,    ///< Toggle every 48 ticks.
        Ticks24,    ///< Toggle every 24 ticks.
        Ticks12,    ///< Toggle every 12 ticks.
        NoPulse     ///< Hold the output at its requested level.
    };

    /** @brief Palette entries in MIDI value order, with 16 values per color. */
    enum class MidiColor : uint8_t
    {
        Off,
        Red,
        Green,
        Yellow,
        Blue,
        Magenta,
        Cyan,
        White,
        Custom    ///< SysEx readback for an RGB color outside the MIDI palette.
    };

    /** @brief Color, brightness, and pulse rate selected by one multi-value Note or CC. */
    struct MidiOutputValue
    {
        MidiColor  color       = MidiColor::Off;
        uint8_t    level       = 0;
        PulseSpeed pulse_speed = PulseSpeed::NoPulse;
    };

    /**
     * @brief Decodes the palette shared by incoming and local MIDI controls.
     *
     * @param value Note velocity or CC value.
     * @return Values 0–15 select off. Each subsequent 16-value color group contains
     *         four pulse rates, each with brightness steps of 25, 50, 75, and 100 percent.
     *         Values outside the 7-bit MIDI range select off.
     */
    constexpr MidiOutputValue decode_midi_output_value(uint16_t value)
    {
        constexpr uint8_t VALUES_PER_COLOR   = 16;
        constexpr uint8_t BRIGHTNESS_STEPS   = 4;
        constexpr uint8_t LEVEL_STEP_PERCENT = 25;

        const auto color_index = value / VALUES_PER_COLOR;

        if (color_index == 0 || color_index > static_cast<uint8_t>(MidiColor::White))
        {
            return {};
        }

        return {
            .color       = static_cast<MidiColor>(color_index),
            .level       = static_cast<uint8_t>(LEVEL_STEP_PERCENT * (1 + value % BRIGHTNESS_STEPS)),
            .pulse_speed = static_cast<PulseSpeed>((value % VALUES_PER_COLOR) / BRIGHTNESS_STEPS),
        };
    }
}    // namespace opendeck::firmware::io::outputs
