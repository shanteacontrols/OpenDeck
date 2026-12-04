/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/outputs/basic/instance/impl/mapper.h"
#include "firmware/src/io/outputs/shared/midi_matcher.h"
#include "firmware/src/global/midi_program.h"

using namespace opendeck::firmware::io::outputs::basic;
using namespace opendeck::firmware;

namespace zmidi = zlibs::utils::midi;

Mapper::Result Mapper::midi_result(const protocol::midi::Message& message, signaling::SignalDirection direction)
{
    Result result = {};

    using Section = database::Config::Section::BasicOutputs;

    std::optional<uint8_t> global_channel;

    if (_database.read(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::UseGlobalChannel))
    {
        global_channel = _database.read(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::GlobalChannel);
    }

    std::optional<uint8_t> program_offset;

    if (message.type == protocol::midi::MessageType::ProgramChange && _database.read(Section::Global, Setting::UseMidiProgramOffset))
    {
        program_offset = MidiProgram.offset();
    }

    const MidiMatcher matcher(message, direction);
    for (size_t i = 0; i < Collection::size(); i++)
    {
        if (const auto action = matcher.map<Section>(_database, i, global_channel, program_offset))
        {
            result[i].level_command = Action::LevelCommand::Set;
            result[i].level         = action->level;
            result[i].pulse_speed   = action->pulse_speed;
        }
    }

    return result;
}

Mapper::Result Mapper::preset_result(uint8_t preset)
{
    Result result = {};

    for (size_t i = 0; i < Collection::size(); i++)
    {
        auto control_type = static_cast<ControlType>(_database.read(database::Config::Section::BasicOutputs::ControlType, i));

        if (control_type != ControlType::Preset)
        {
            continue;
        }

        uint8_t activation_id = _database.read(database::Config::Section::BasicOutputs::ActivationId, i);

        if (_database.read(database::Config::Section::BasicOutputs::Global, Setting::UseMidiProgramOffset))
        {
            activation_id += MidiProgram.offset();
            activation_id &= zmidi::MIDI_DATA_BYTE_MASK;
        }

        result[i].level_command = Action::LevelCommand::Set;
        result[i].level         = activation_id == preset ? OUTPUT_LEVEL_MAX : OUTPUT_LEVEL_MIN;
    }

    return result;
}

Mapper::Action Mapper::osc_result(int32_t value) const
{
    if (value <= OUTPUT_LEVEL_MIN)
    {
        return {
            .level_command = Action::LevelCommand::Set,
            .level         = OUTPUT_LEVEL_MIN,
        };
    }

    if (value >= OUTPUT_LEVEL_MAX)
    {
        return {
            .level_command = Action::LevelCommand::Set,
            .level         = OUTPUT_LEVEL_MAX,
        };
    }

    return {
        .level_command = Action::LevelCommand::Set,
        .level         = static_cast<uint8_t>(value),
    };
}
