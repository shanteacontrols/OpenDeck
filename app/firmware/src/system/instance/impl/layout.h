/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/system/instance/impl/custom_ids.h"
#include "firmware/src/io/inputs/digital/basic/shared/common.h"
#include "firmware/src/io/inputs/digital/encoders/shared/common.h"
#include "firmware/src/io/inputs/analog/shared/common.h"
#include "firmware/src/io/outputs/digital/basic/common.h"
#include "firmware/src/io/outputs/strips/common.h"
#include "firmware/src/io/outputs/shared/midi_output_value.h"
#include "firmware/src/io/i2c/peripherals/display/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_apds9960/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_bno085/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_cap1188/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_vl53l4cx/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_vl53l5cx/shared/common.h"
#include "firmware/src/io/microphone/shared/common.h"
#include "firmware/src/io/touchscreen/shared/common.h"
#include "common/src/protocols/mdns/shared/common.h"
#include "firmware/src/protocol/midi/shared/common.h"
#include "firmware/src/protocol/osc/shared/common.h"
#include "firmware/src/system/shared/config.h"

namespace opendeck::firmware::sys
{
    namespace common_mdns = opendeck::common::protocols::mdns;

    /**
     * @brief SysEx configuration layout used by the system backup and restore flow.
     */
    class Layout
    {
        private:
        static constexpr size_t GLOBAL_SECTION_COUNT       = 6;
        static constexpr size_t SWITCH_SECTION_COUNT       = 5;
        static constexpr size_t ENCODER_SECTION_COUNT      = 13;
        static constexpr size_t ANALOG_SECTION_COUNT       = 12;
        static constexpr size_t BASIC_OUTPUT_SECTION_COUNT = 8;
        static constexpr size_t I2C_SECTION_COUNT          = 6;
        static constexpr size_t TOUCHSCREEN_SECTION_COUNT  = 9;
        static constexpr size_t STRIP_SECTION_COUNT        = 6;
        static constexpr size_t MICROPHONE_SECTION_COUNT   = 1;
        static constexpr size_t BLOCK_COUNT                = 9;
        static constexpr size_t CUSTOM_REQUEST_COUNT       = 14;
        static constexpr size_t GLOBAL_BLOCK_INDEX         = 0;
        static constexpr size_t SWITCH_BLOCK_INDEX         = 1;
        static constexpr size_t ENCODER_BLOCK_INDEX        = 2;
        static constexpr size_t ANALOG_BLOCK_INDEX         = 3;
        static constexpr size_t BASIC_OUTPUT_BLOCK_INDEX   = 4;
        static constexpr size_t I2C_BLOCK_INDEX            = 5;
        static constexpr size_t TOUCHSCREEN_BLOCK_INDEX    = 6;
        static constexpr size_t STRIP_BLOCK_INDEX          = 7;
        static constexpr size_t MICROPHONE_BLOCK_INDEX     = 8;

        static constexpr auto GLOBAL_SECTIONS = zlibs::utils::sysex_conf::make_block(std::array<zlibs::utils::sysex_conf::Section, GLOBAL_SECTION_COUNT>{
            // midi settings section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(protocol::midi::Setting::Count),
                                              0,
                                              0),

            // blank for compatibility
            zlibs::utils::sysex_conf::Section(1,
                                              0,
                                              1),

            // system settings section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(Config::SystemSetting::Count),
                                              0,
                                              0),

            // OSC settings section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(protocol::osc::Setting::Count),
                                              0,
                                              0),

            // mDNS hostname byte section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(common_mdns::CUSTOM_HOSTNAME_SIZE),
                                              0,
                                              255),

            // hidden configuration unlock token section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(CONFIG_UNLOCK_TOKEN_WORDS),
                                              0,
                                              CONFIG_UNLOCK_TOKEN_WORD_MASK),
        });

        static constexpr auto SWITCH_SECTIONS = zlibs::utils::sysex_conf::make_block(std::array<zlibs::utils::sysex_conf::Section, SWITCH_SECTION_COUNT>{
            // type section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::basic::Collection::size(),
                                              0,
                                              static_cast<uint16_t>(io::inputs::digital::basic::Type::Count) - 1),

            // message type section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::basic::Collection::size(),
                                              0,
                                              static_cast<uint16_t>(io::inputs::digital::basic::MessageType::Count) - 1),

            // midi id section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::basic::Collection::size(),
                                              0,
                                              127),

            // value section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::basic::Collection::size(),
                                              0,
                                              127),

            // channel section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::basic::Collection::size(),
                                              1,
                                              17),
        });

        static constexpr auto ENCODER_SECTIONS = zlibs::utils::sysex_conf::make_block(std::array<zlibs::utils::sysex_conf::Section, ENCODER_SECTION_COUNT>{
            // encoder enabled section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              1),

            // encoder inverted section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              1),

            // encoding mode section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              static_cast<uint16_t>(io::inputs::digital::encoders::Type::Count) - 1),

            // midi id 1 section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              16383),

            // channel section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              1,
                                              17),

            // unused, reserved for compatibility
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              127),

            // acceleration section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              static_cast<uint16_t>(io::inputs::digital::encoders::Acceleration::Count) - 1),

            // unused, reserved for compatibility
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              127),

            // remote sync section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              1),

            // lower value limit section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              16383),

            // upper value limit section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              16383),

            // repeated value section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              16383),

            // midi id 2 section
            zlibs::utils::sysex_conf::Section(io::inputs::digital::encoders::Collection::size(),
                                              0,
                                              16383),
        });

        static constexpr auto ANALOG_SECTIONS = zlibs::utils::sysex_conf::make_block(std::array<zlibs::utils::sysex_conf::Section, ANALOG_SECTION_COUNT>{
            // analog enabled section
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              1),

            // analog inverted section
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              1),

            // analog type section
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              static_cast<uint16_t>(io::inputs::analog::Type::Count) - 1),

            // midi id section
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              16383),

            // unused, reserved for compatibility
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              127),

            // lower value limit section
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              16383),

            // unused, reserved for compatibility
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              127),

            // upper value limit section
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              16383),

            // unused, reserved for compatibility
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              127),

            // channel section
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              1,
                                              17),

            // lower adc percentage offset section
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              100),

            // upper adc percentage offset section
            zlibs::utils::sysex_conf::Section(io::inputs::analog::Collection::size(),
                                              0,
                                              100),
        });

        static constexpr auto BASIC_OUTPUT_SECTIONS = zlibs::utils::sysex_conf::make_block(std::array<zlibs::utils::sysex_conf::Section, BASIC_OUTPUT_SECTION_COUNT>{
            // output state section
            zlibs::utils::sysex_conf::Section(io::outputs::digital::basic::Collection::size(),
                                              0,
                                              1),

            // output pulse test section
            zlibs::utils::sysex_conf::Section(io::outputs::digital::basic::Collection::size(),
                                              0,
                                              1),

            // global parameters section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::outputs::digital::basic::Setting::Count),
                                              0,
                                              0),

            // activation id section
            zlibs::utils::sysex_conf::Section(io::outputs::digital::basic::Collection::size(),
                                              0,
                                              127),

            // reserved section
            zlibs::utils::sysex_conf::Section(0,
                                              0,
                                              0),

            // output control type section
            zlibs::utils::sysex_conf::Section(io::outputs::digital::basic::Collection::size(),
                                              0,
                                              static_cast<uint16_t>(io::outputs::ControlType::Count) - 1),

            // single output activation value section
            zlibs::utils::sysex_conf::Section(io::outputs::digital::basic::Collection::size(),
                                              0,
                                              127),

            // channel section
            zlibs::utils::sysex_conf::Section(io::outputs::digital::basic::Collection::size(),
                                              1,
                                              17),
        });

        static constexpr auto STRIP_SECTIONS = zlibs::utils::sysex_conf::make_block(std::array<zlibs::utils::sysex_conf::Section, STRIP_SECTION_COUNT>{
            // Test color
            zlibs::utils::sysex_conf::Section(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, 0, static_cast<uint16_t>(io::outputs::MidiColor::White)),
            // Global settings use individual value limits in the strip handler.
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::outputs::strips::Setting::Count), 0, 0),
            // ActivationId
            zlibs::utils::sysex_conf::Section(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, 0, 127),
            // ControlType
            zlibs::utils::sysex_conf::Section(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, 0, static_cast<uint16_t>(io::outputs::ControlType::Count) - 1),
            // ActivationValue
            zlibs::utils::sysex_conf::Section(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, 0, 127),
            // Channel
            zlibs::utils::sysex_conf::Section(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, 1, 17),
        });

        static constexpr auto I2C_SECTIONS = zlibs::utils::sysex_conf::make_block(std::array<zlibs::utils::sysex_conf::Section, I2C_SECTION_COUNT>{
            // display section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::i2c::display::Setting::Count),
                                              0,
                                              0),

            // APDS9960 section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::i2c::sensor_apds9960::Setting::Count),
                                              0,
                                              io::i2c::sensor_apds9960::APDS9960_PROXIMITY_RAW_MAX),

            // BNO085 section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::i2c::sensor_bno085::Setting::Count),
                                              0,
                                              0),

            // CAP1188 section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::i2c::sensor_cap1188::Setting::Count),
                                              0,
                                              0),

            // VL53L4CX section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::i2c::sensor_vl53l4cx::Setting::Count),
                                              0,
                                              io::i2c::sensor_vl53l4cx::DISTANCE_MAX_MM),

            // VL53L5CX section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::i2c::sensor_vl53l5cx::Setting::Count),
                                              0,
                                              0),
        });

        static constexpr auto TOUCHSCREEN_SECTIONS = zlibs::utils::sysex_conf::make_block(std::array<zlibs::utils::sysex_conf::Section, TOUCHSCREEN_SECTION_COUNT>{
            // setting section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::touchscreen::Setting::Count),
                                              0,
                                              0),

            // x position section
            zlibs::utils::sysex_conf::Section(io::touchscreen::Collection::size(),
                                              0,
                                              0),

            // y position section
            zlibs::utils::sysex_conf::Section(io::touchscreen::Collection::size(),
                                              0,
                                              0),

            // width section
            zlibs::utils::sysex_conf::Section(io::touchscreen::Collection::size(),
                                              0,
                                              1024),

            // height section
            zlibs::utils::sysex_conf::Section(io::touchscreen::Collection::size(),
                                              0,
                                              600),

            // on screen section
            zlibs::utils::sysex_conf::Section(io::touchscreen::Collection::size(),
                                              0,
                                              15),

            // off screen section
            zlibs::utils::sysex_conf::Section(io::touchscreen::Collection::size(),
                                              0,
                                              15),

            // page switch enabled section
            zlibs::utils::sysex_conf::Section(io::touchscreen::Collection::size(),
                                              0,
                                              1),

            // page switch index section
            zlibs::utils::sysex_conf::Section(io::touchscreen::Collection::size(),
                                              0,
                                              15),
        });

        static constexpr auto MICROPHONE_SECTIONS = zlibs::utils::sysex_conf::make_block(std::array<zlibs::utils::sysex_conf::Section, MICROPHONE_SECTION_COUNT>{
            // setting section
            zlibs::utils::sysex_conf::Section(static_cast<uint16_t>(io::microphone::Setting::Count), 0, 0),
        });

        static constexpr auto LAYOUT = zlibs::utils::sysex_conf::make_layout(std::array<zlibs::utils::sysex_conf::Block, BLOCK_COUNT>{
            zlibs::utils::sysex_conf::Block(GLOBAL_SECTIONS),
            zlibs::utils::sysex_conf::Block(SWITCH_SECTIONS),
            zlibs::utils::sysex_conf::Block(ENCODER_SECTIONS),
            zlibs::utils::sysex_conf::Block(ANALOG_SECTIONS),
            zlibs::utils::sysex_conf::Block(BASIC_OUTPUT_SECTIONS),
            zlibs::utils::sysex_conf::Block(I2C_SECTIONS),
            zlibs::utils::sysex_conf::Block(TOUCHSCREEN_SECTIONS),
            zlibs::utils::sysex_conf::Block(STRIP_SECTIONS),
            zlibs::utils::sysex_conf::Block(MICROPHONE_SECTIONS),
        });

        static constexpr std::array<zlibs::utils::sysex_conf::CustomRequest, CUSTOM_REQUEST_COUNT> CUSTOM_REQUESTS = { {
            {
                .request_id      = SYSEX_CR_FIRMWARE_VERSION,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_HARDWARE_UID,
                .conn_open_check = false,
            },
            {
                .request_id      = SYSEX_CR_SERIAL_NUM,
                .conn_open_check = false,
            },
            {
                .request_id      = SYSEX_CR_FIRMWARE_VERSION_HARDWARE_UID,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_REBOOT_APP,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_REBOOT_BTLDR,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_FACTORY_RESET,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_MAX_COMPONENTS,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_SUPPORTED_PRESETS,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_BOOTLOADER_SUPPORT,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_STAGED_UPDATE_SUPPORT,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_FULL_BACKUP,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_RESTORE_START,
                .conn_open_check = true,
            },
            {
                .request_id      = SYSEX_CR_RESTORE_END,
                .conn_open_check = true,
            },
        } };

        public:
        Layout() = default;

        /**
         * @brief Exposes the configuration layout.
         *
         * @return View of the configured blocks and their sections.
         */
        constexpr std::span<const zlibs::utils::sysex_conf::Block> layout() const
        {
            return LAYOUT;
        }

        /**
         * @brief Lists requests handled outside the standard configuration layout.
         *
         * @return View of custom request descriptors.
         */
        constexpr std::span<const zlibs::utils::sysex_conf::CustomRequest> custom_requests() const
        {
            return CUSTOM_REQUESTS;
        }

        /**
         * @brief Counts the blocks in the configuration layout.
         *
         * @return Number of configuration blocks.
         */
        constexpr size_t blocks() const
        {
            return LAYOUT.size();
        }

        /**
         * @brief Counts the sections in one configuration block.
         *
         * @param block Configuration block to access.
         *
         * @return Number of sections defined for the block.
         */
        constexpr size_t sections(size_t block) const
        {
            switch (block)
            {
            case GLOBAL_BLOCK_INDEX:
                return GLOBAL_SECTIONS.size();
            case SWITCH_BLOCK_INDEX:
                return SWITCH_SECTIONS.size();
            case ENCODER_BLOCK_INDEX:
                return ENCODER_SECTIONS.size();
            case ANALOG_BLOCK_INDEX:
                return ANALOG_SECTIONS.size();
            case BASIC_OUTPUT_BLOCK_INDEX:
                return BASIC_OUTPUT_SECTIONS.size();
            case I2C_BLOCK_INDEX:
                return I2C_SECTIONS.size();
            case TOUCHSCREEN_BLOCK_INDEX:
                return TOUCHSCREEN_SECTIONS.size();
            case STRIP_BLOCK_INDEX:
                return STRIP_SECTIONS.size();
            case MICROPHONE_BLOCK_INDEX:
                return MICROPHONE_SECTIONS.size();
            default:
                return 0;
            }
        }
    };
}    // namespace opendeck::firmware::sys
