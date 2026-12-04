/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

namespace opendeck::firmware::io::outputs
{
    /**
     * @brief Selects which signal source controls an output.
     */
    enum class ControlType : uint8_t
    {
        MidiInNoteSingleVal,
        LocalNoteSingleVal,
        MidiInCcSingleVal,
        LocalCcSingleVal,
        PcSingleVal,
        Preset,
        MidiInNoteMultiVal,
        LocalNoteMultiVal,
        MidiInCcMultiVal,
        LocalCcMultiVal,
        Static,
        Count
    };

    /** @brief Minimum logical output level, expressed as percent. */
    constexpr uint8_t OUTPUT_LEVEL_MIN = 0;

    /** @brief Maximum logical output level, expressed as percent. */
    constexpr uint8_t OUTPUT_LEVEL_MAX = 100;
}    // namespace opendeck::firmware::io::outputs
