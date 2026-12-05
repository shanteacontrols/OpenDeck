/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/shared/common.h"
#include "firmware/src/io/outputs/shared/common.h"

namespace opendeck::firmware::io::outputs::digital::basic
{
    /**
     * @brief Basic outputs, indexed across physical outputs and touchscreen components.
     */
    class Collection : public io::common::BaseCollection<CONFIG_PROJECT_TARGET_BASIC_OUTPUT_LOGICAL_COUNT,
                                                         CONFIG_PROJECT_TARGET_TOUCHSCREEN_COMPONENT_COUNT>
    {
        public:
        /**
         * @brief Prevents instantiation of this compile-time output collection descriptor.
         */
        Collection() = delete;
    };

    /**
     * @brief Group indices used with `Collection`.
     */
    enum
    {
        GroupDigitalOutputs,
        GroupTouchscreenComponents
    };

    /**
     * @brief Global basic output settings stored in the database.
     */
    enum class Setting : uint8_t
    {
        PulseWithMidiClock,
        Unused,
        UseStartupAnimation,
        UseMidiProgramOffset,
        Count
    };
}    // namespace opendeck::firmware::io::outputs::digital::basic
