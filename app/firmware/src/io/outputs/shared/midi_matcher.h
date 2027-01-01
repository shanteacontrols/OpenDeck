/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief MIDI message matching for output control.
 */

#pragma once

#include "firmware/src/database/shared/config.h"
#include "firmware/src/io/outputs/shared/common.h"
#include "firmware/src/io/outputs/shared/midi_output_value.h"
#include "firmware/src/protocol/midi/shared/common.h"
#include "firmware/src/signaling/signaling.h"

#include <cstddef>
#include <optional>

namespace opendeck::firmware::io::outputs
{
    /**
     * @brief Matches one MIDI message against each output's control type, channel, and activation ID.
     *
     * For example, an incoming Control Change can drive either MIDI-in CC control type.
     * Each output's configuration determines whether it uses a single activation value
     * or maps the CC value to color, brightness, and pulse speed.
     */
    class MidiMatcher
    {
        public:
        /** @brief Requested level, with color and pulse speed supplied by multi-value controls. */
        struct Action
        {
            uint8_t                   level;
            std::optional<MidiColor>  color       = {};
            std::optional<PulseSpeed> pulse_speed = {};
        };

        /**
         * @brief Selects the output control types that can respond to one MIDI message.
         *
         * @param message Decoded message supplying the type, MIDI channel, and data fields.
         * @param direction For notes and CCs, `In` selects MIDI-in bindings and `Out` selects
         *                  local bindings. Program Change uses the same binding in either direction.
         */
        MidiMatcher(const protocol::midi::Message& message, signaling::SignalDirection direction)
            : _channel(message.channel)
            , _id(message.data1)
            , _value(message.data2)
        {
            const bool incoming = direction == signaling::SignalDirection::In;

            switch (message.type)
            {
            case protocol::midi::MessageType::NoteOff:
            case protocol::midi::MessageType::NoteOn:
            {
                _single = incoming ? ControlType::MidiInNoteSingleVal : ControlType::LocalNoteSingleVal;
                _multi  = incoming ? ControlType::MidiInNoteMultiVal : ControlType::LocalNoteMultiVal;
            }
            break;

            case protocol::midi::MessageType::ControlChange:
            {
                _single = incoming ? ControlType::MidiInCcSingleVal : ControlType::LocalCcSingleVal;
                _multi  = incoming ? ControlType::MidiInCcMultiVal : ControlType::LocalCcMultiVal;
            }
            break;

            case protocol::midi::MessageType::ProgramChange:
            {
                _single = ControlType::PcSingleVal;
            }
            break;

            default:
                break;
            }
        }

        /**
         * @brief Returns the MIDI message produced by a local control that can drive outputs.
         *
         * @param signal Local I/O event to translate into a MIDI message.
         *
         * @return Local MIDI message, or no value if the signal cannot be mapped.
         */
        static std::optional<protocol::midi::Message> local_message(const signaling::MidiIoSignal& signal)
        {
            switch (signal.source)
            {
            case signaling::IoEventSource::Switch:
            case signaling::IoEventSource::Analog:
            case signaling::IoEventSource::AnalogSwitch:
            case signaling::IoEventSource::Encoder:
                return protocol::midi::Message{ .type = signal.message, .channel = signal.channel, .data1 = signal.index, .data2 = signal.value };

            default:
                return {};
            }
        }

        /**
         * @brief Returns the configured global MIDI channel override, if enabled.
         *
         * @param db Database containing the global MIDI settings.
         *
         * @return Configured global MIDI channel, or no value if unavailable.
         */
        template<typename Database>
        static std::optional<uint8_t> global_channel(Database& db)
        {
            if (db.read(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::UseGlobalChannel))
            {
                return db.read(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::GlobalChannel);
            }

            return {};
        }

        /**
         * @brief Determines the level of a program or preset indicator.
         *
         * @param activation_id Program number assigned to the output.
         * @param program Selected program or preset.
         * @param offset Optional offset applied to the assignment within the seven-bit MIDI range.
         * @return Full brightness for a matching assignment, otherwise zero.
         */
        static uint8_t program_level(uint8_t activation_id, uint16_t program, std::optional<uint8_t> offset)
        {
            if (offset)
            {
                activation_id = (activation_id + *offset) & zlibs::utils::midi::MIDI_DATA_BYTE_MASK;
            }

            return activation_id == program ? OUTPUT_LEVEL_MAX : OUTPUT_LEVEL_MIN;
        }

        /**
         * @brief Maps this message using one output's MIDI binding.
         *
         * @tparam Section The caller's database section enum for output bindings.
         * @param database Database view for that block. Binding fields are read as needed.
         * @param index Output index in that block.
         * @param global_channel Effective global override, or empty to use the output's channel.
         * @param program_offset Optional seven-bit offset applied to Program Change activation IDs.
         * @return Empty for unrelated messages. Single-value and program bindings request a level
         *         only. Multi-value bindings also supply the color and pulse speed.
         */
        template<typename Section, typename Database>
        std::optional<Action> map(Database& database, std::size_t index, std::optional<uint8_t> global_channel, std::optional<uint8_t> program_offset) const
        {
            const auto binding_mode = mode(static_cast<ControlType>(database.read(Section::ControlType, index)));

            if (binding_mode == Mode::Ignore)
            {
                return std::nullopt;
            }

            const uint8_t channel = global_channel ? *global_channel : database.read(Section::Channel, index);

            if (channel != protocol::midi::OMNI_CHANNEL && channel != _channel)
            {
                return std::nullopt;
            }

            const uint8_t activation_id = database.read(Section::ActivationId, index);

            if (binding_mode == Mode::ProgramChange)
            {
                return Action{ .level = program_level(activation_id, _id, program_offset) };
            }

            if (activation_id != _id)
            {
                return std::nullopt;
            }

            if (binding_mode == Mode::MultiValue)
            {
                const auto decoded = decode_midi_output_value(_value);

                return Action{ .level = decoded.level, .color = decoded.color, .pulse_speed = decoded.pulse_speed };
            }

            const auto activation_value = database.read(Section::ActivationValue, index);

            return Action{ .level = _value == activation_value ? OUTPUT_LEVEL_MAX : OUTPUT_LEVEL_MIN };
        }

        private:
        /** @brief How the output mapper interprets a message for a given control type. */
        enum class Mode : uint8_t
        {
            Ignore,          ///< The message does not apply to this control type.
            SingleValue,     ///< Compare the velocity or CC value with the configured activation value.
            MultiValue,      ///< Map the velocity or CC value to color, brightness, and pulse speed.
            ProgramChange    ///< Turn the output on for its assigned program and off for other programs.
        };

        const uint8_t  _channel;
        const uint16_t _id;
        const uint16_t _value;
        ControlType    _single = ControlType::Count;
        ControlType    _multi  = ControlType::Count;

        /**
         * @brief Checks whether the configured control type accepts this message type and direction.
         *
         * @param type Control type configured for the output.
         * @return The applicable mapping mode, or Mode::Ignore if the control type does not match.
         */
        Mode mode(ControlType type) const
        {
            if (type == ControlType::Count)
            {
                return Mode::Ignore;
            }

            if (type == _single)
            {
                return type == ControlType::PcSingleVal ? Mode::ProgramChange : Mode::SingleValue;
            }

            return type == _multi ? Mode::MultiValue : Mode::Ignore;
        }
    };
}    // namespace opendeck::firmware::io::outputs
