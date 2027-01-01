/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <inttypes.h>
#include <stddef.h>

namespace opendeck::firmware::database
{
    /**
     * @brief Compile-time identifiers and limits for database blocks and sections.
     */
    class Config
    {
        public:
        /**
         * @brief Prevents instantiation of this compile-time database configuration holder.
         */
        Config() = delete;

        /** @brief Maximum number of custom common settings reserved for applications. */
        static constexpr size_t MAX_CUSTOM_COMMON_SETTINGS = 10;

        /**
         * @brief Identifies one top-level database block.
         */
        enum class Block : uint8_t
        {
            Global,
            Switches,
            Encoders,
            Analog,
            BasicOutputs,
            I2c,
            Touchscreen,
            Strips,
            Microphone,
            Count
        };

        /**
         * @brief Groups section identifiers by database block.
         */
        class Section
        {
            public:
            /**
             * @brief Prevents instantiation of this section-identifier namespace.
             */
            Section() = delete;

            /**
             * @brief Identifies sections stored in the common block.
             */
            enum class Common : uint8_t
            {
                CommonSettings,
                MdnsHostname,
                Count
            };

            /**
             * @brief Identifies sections stored in the global preset block.
             */
            enum class Global : uint8_t
            {
                MidiSettings,
                OscSettings,
                Count
            };

            /**
             * @brief Identifies sections stored in the switch preset block.
             */
            enum class Switch : uint8_t
            {
                Type,
                MessageType,
                MidiId,
                Value,
                Channel,
                Count
            };

            /**
             * @brief Identifies sections stored in the encoder preset block.
             */
            enum class Encoder : uint8_t
            {
                Enable,
                Invert,
                Mode,
                MidiId1,
                Channel,
                Acceleration,
                RemoteSync,
                LowerLimit,
                UpperLimit,
                RepeatedValue,
                MidiId2,
                Count
            };

            /**
             * @brief Identifies sections stored in the analog preset block.
             */
            enum class Analog : uint8_t
            {
                Enable,
                Invert,
                Type,
                MidiId,
                LowerLimit,
                UpperLimit,
                Channel,
                LowerOffset,
                UpperOffset,
                Count
            };

            /**
             * @brief Identifies sections stored in the basic output preset block.
             */
            enum class BasicOutputs : uint8_t
            {
                Global,
                ActivationId,
                ControlType,
                ActivationValue,
                Channel,
                Count
            };

            /**
             * @brief Identifies addressable strip configuration sections.
             */
            enum class Strips : uint8_t
            {
                Global,
                ActivationId,
                ControlType,
                ActivationValue,
                Channel,
                Count
            };

            /**
             * @brief Identifies sections stored in the I2C preset block.
             */
            enum class I2c : uint8_t
            {
                Display,
                Apds9960,
                Bno085,
                Cap1188,
                Vl53l4cx,
                Vl53l5cx,
                Count
            };

            /**
             * @brief Identifies sections stored in the touchscreen preset block.
             */
            enum class Touchscreen : uint8_t
            {
                Setting,
                XPos,
                YPos,
                Width,
                Height,
                OnScreen,
                OffScreen,
                PageSwitchEnabled,
                PageSwitchIndex,
                Count
            };

            /** @brief Identifies sections stored in the microphone preset block. */
            enum class Microphone : uint8_t
            {
                Setting,
                Count
            };
        };

        /**
         * @brief Identifies common settings stored outside preset-specific data.
         */
        enum class CommonSetting : uint8_t
        {
            ActivePreset             = 0,
            PresetPreserve           = 1,
            CustomCommonSettingStart = 2,
            CustomCommonSettingEnd   = CustomCommonSettingStart + MAX_CUSTOM_COMMON_SETTINGS,
            Uid                      = CustomCommonSettingEnd + 1,
            Count                    = Uid + 1
        };
    };
}    // namespace opendeck::firmware::database
