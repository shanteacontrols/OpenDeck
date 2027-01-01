/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/system/instance/impl/deps.h"
#include "firmware/src/database/builder/builder.h"
#include "common/src/mcu/builder/builder.h"
#include "firmware/src/protocol/midi/builder/builder.h"
#include "firmware/src/protocol/osc/builder/builder.h"
#include "firmware/src/protocol/websockets/builder/builder.h"
#include "firmware/src/protocol/mdns/builder/builder.h"
#include "firmware/src/io/inputs/analog/builder/builder.h"
#include "firmware/src/io/inputs/digital/builder/builder.h"
#include "firmware/src/io/touchscreen/builder/builder.h"
#include "firmware/src/io/i2c/builder/builder.h"
#include "firmware/src/io/microphone/builder/builder.h"
#include "firmware/src/io/indicators/builder/builder.h"
#include "firmware/src/io/outputs/digital/basic/builder/builder.h"
#include "firmware/src/io/outputs/strips/builder/builder.h"

namespace opendeck::firmware::sys
{
    /**
     * @brief Hardware-backed system backend that controls reboot mode selection.
     */
    class HwaHw : public Hwa
    {
        public:
        HwaHw() = default;

        /**
         * @brief Initializes the hardware backend.
         *
         * @return Always `true`.
         */
        bool init() override
        {
            return true;
        }

        /**
         * @brief Provides the system's input and output subsystems.
         *
         * @return I/O collection owned by this backend.
         */
        IoCollection& io() override
        {
            return _io;
        }

        /**
         * @brief Provides the system's communication protocols.
         *
         * @return Protocol collection owned by this backend.
         */
        ProtocolCollection& protocol() override
        {
            return _protocol;
        }

        /**
         * @brief Provides administrative access to the settings database.
         *
         * @return Database administrator used by this backend.
         */
        database::Admin& database() override
        {
            return _database;
        }

        /**
         * @brief Selects the next boot target and performs a cold reboot.
         *
         * @param type Firmware target to reboot into.
         */
        void reboot(opendeck::common::mcu::BootTarget type) override
        {
            _mcu.reboot(type);
        }

        /**
         * @brief Returns the MCU hardware serial-number bytes.
         *
         * @return View into the MCU-owned serial-number bytes, or an empty span when unavailable.
         */
        std::span<uint8_t> serial_number() override
        {
            return _mcu.serial_number();
        }

        private:
        opendeck::common::mcu::Builder       _builder_mcu;
        opendeck::common::mcu::Hwa&          _mcu                   = _builder_mcu.instance();
        database::Admin&                     _database              = database::Builder::instance();
        io::inputs::digital::Builder         _builder_digital       = io::inputs::digital::Builder(_database);
        io::inputs::analog::Builder          _builder_analog        = io::inputs::analog::Builder(_database);
        io::outputs::digital::basic::Builder _builder_basic_outputs = io::outputs::digital::basic::Builder(_database);
        io::outputs::strips::Builder         _builder_strips        = io::outputs::strips::Builder(_database);
        io::touchscreen::Builder             _builder_touchscreen   = io::touchscreen::Builder(_database);
        io::i2c::Builder                     _builder_i2c           = io::i2c::Builder(_database);
        io::microphone::Builder              _builder_microphone    = io::microphone::Builder(_database);
        io::indicators::Builder              _builder_indicators    = io::indicators::Builder(_database);
        protocol::midi::Builder              _builder_midi          = protocol::midi::Builder(_database);
        protocol::osc::Builder               _builder_osc           = protocol::osc::Builder(_database);
        protocol::websockets::Builder        _builder_websockets;
        protocol::mdns::Builder              _builder_mdns = protocol::mdns::Builder(_database, _mcu);
        IoCollection                         _io           = {
            &_builder_digital.instance(),
            &_builder_analog.instance(),
            &_builder_basic_outputs.instance(),
            &_builder_i2c.instance(),
            &_builder_touchscreen.instance(),
            &_builder_indicators.instance(),
            &_builder_strips.instance(),
            &_builder_microphone.instance(),
        };
        ProtocolCollection _protocol = {
            &_builder_midi.instance(),
            &_builder_osc.instance(),
            &_builder_websockets.instance(),
            &_builder_mdns.instance(),
        };
    };
}    // namespace opendeck::firmware::sys
