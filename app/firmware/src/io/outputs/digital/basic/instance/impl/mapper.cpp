/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/outputs/digital/basic/instance/impl/mapper.h"
#include "firmware/src/io/outputs/shared/midi_matcher.h"
#include "firmware/src/global/midi_program.h"

using namespace opendeck::firmware::io::outputs::digital::basic;
using namespace opendeck::firmware;

Mapper::Result Mapper::midi_result(const protocol::midi::Message& message, signaling::SignalDirection direction)
{
    using Section = database::Config::Section::BasicOutputs;

    Result                 result         = {};
    const auto             global_channel = MidiMatcher::global_channel(_database);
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
    Result                 result = {};
    std::optional<uint8_t> program_offset;

    if (_database.read(database::Config::Section::BasicOutputs::Global, Setting::UseMidiProgramOffset))
    {
        program_offset = MidiProgram.offset();
    }

    for (size_t i = 0; i < Collection::size(); i++)
    {
        auto control_type = static_cast<ControlType>(_database.read(database::Config::Section::BasicOutputs::ControlType, i));

        if (control_type != ControlType::Preset)
        {
            continue;
        }

        const auto activation_id = _database.read(database::Config::Section::BasicOutputs::ActivationId, i);
        result[i].level_command  = Action::LevelCommand::Set;
        result[i].level          = MidiMatcher::program_level(activation_id, preset, program_offset);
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
