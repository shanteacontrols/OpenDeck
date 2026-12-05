/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

namespace opendeck::firmware::io::outputs::strips
{
    /**
     * @brief Global strip settings stored in each preset.
     */
    enum class Setting : uint8_t
    {
        PulseWithMidiClock,
        UseStartupAnimation,
        UseMidiProgramOffset,
        ChainLength,
        MaxChainLength,    // Read-only board limit.
        PixelFormat,
        Count
    };
}    // namespace opendeck::firmware::io::outputs::strips
