/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/digital/basic/instance/impl/deps.h"
#include "firmware/src/io/outputs/shared/midi_output_value.h"
#include "firmware/src/protocol/midi/shared/common.h"
#include "firmware/src/signaling/signaling.h"

#include <array>
#include <optional>

namespace opendeck::firmware::io::outputs::digital::basic
{
    /**
     * @brief Maps incoming protocol and internal events into output actions.
     */
    class Mapper
    {
        public:
        /**
         * @brief Output action requested by one mapped event.
         */
        struct Action
        {
            enum class LevelCommand
            {
                None,
                Set,
            };

            LevelCommand              level_command = LevelCommand::None;
            uint8_t                   level         = OUTPUT_LEVEL_MIN;
            std::optional<PulseSpeed> pulse_speed   = {};
        };

        using Result = std::array<Action, Collection::size()>;

        /**
         * @brief Binds the digital output mapper to its configuration database.
         *
         * @param database Database that supplies the component settings.
         */
        explicit Mapper(Database& database)
            : _database(database)
        {}

        /**
         * @brief Maps one MIDI event into output actions.
         *
         * @param message Decoded MIDI message to process.
         * @param direction Traffic direction associated with the message.
         *
         * @return Output actions requested by the MIDI event.
         */
        Result midi_result(const protocol::midi::Message& message, opendeck::firmware::signaling::SignalDirection direction);

        /**
         * @brief Maps one preset change into output actions.
         *
         * @param preset Active preset index.
         *
         * @return Output actions requested by the preset change.
         */
        Result preset_result(uint8_t preset);

        /**
         * @brief Maps one OSC output write into an output action.
         *
         * @param value Incoming OSC integer value.
         *
         * @return Output action requested by the OSC event.
         */
        Action osc_result(int32_t value) const;

        private:
        Database& _database;
    };
}    // namespace opendeck::firmware::io::outputs::digital::basic
