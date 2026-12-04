/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/outputs/basic/instance/impl/basic_outputs.h"
#include "firmware/src/signaling/signaling.h"
#include "firmware/src/util/conversion/conversion.h"
#include "firmware/src/util/configurable/configurable.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

using namespace opendeck::firmware::io::outputs::basic;
using namespace opendeck::firmware;

namespace zmisc = zlibs::utils::misc;

namespace
{
    LOG_MODULE_REGISTER(basic_outputs, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT

    constexpr uint16_t STARTUP_ANIMATION_ON_DELAY_MS   = 1000;
    constexpr uint16_t STARTUP_ANIMATION_STEP_DELAY_MS = 35;
}    // namespace

BasicOutputs::BasicOutputs(Hwa& hwa, Database& database)
    : _hwa(hwa)
    , _database(database)
    , _mapper(_database)
{
    _database.register_layout_init_provider(
        database::Config::Section::BasicOutputs::ActivationId,
        [](size_t index) -> std::optional<uint32_t>
        {
            for (size_t group = 0; group < Collection::groups(); group++)
            {
                const auto start = Collection::start_index(group);
                const auto end   = start + Collection::size(group);

                if ((index >= start) && (index < end))
                {
                    return index - start;
                }
            }

            return {};
        });

    _database.register_layout_init_provider(
        database::Config::Section::BasicOutputs::ControlType,
        [](size_t) -> std::optional<uint32_t>
        {
            return static_cast<uint32_t>(ControlType::MidiInNoteMultiVal);
        });

    signaling::subscribe<signaling::UmpSignal>(
        [this](const signaling::UmpSignal& signal)
        {
            if (is_frozen())
            {
                return;
            }

            if (signal.direction != signaling::SignalDirection::In)
            {
                return;
            }

            const auto message = protocol::midi::decode_message(signal.packet);

            switch (message.type)
            {
            case protocol::midi::MessageType::NoteOn:
            case protocol::midi::MessageType::NoteOff:
            case protocol::midi::MessageType::ControlChange:
            case protocol::midi::MessageType::ProgramChange:
            {
                const zmisc::LockGuard lock(_state_mutex);
                apply_mapper_result(_mapper.midi_result(message, signaling::SignalDirection::In));
            }
            break;

            case protocol::midi::MessageType::SysRealTimeClock:
            {
                const zmisc::LockGuard lock(_state_mutex);

                if (_pulse_with_midi_clock)
                {
                    apply_pulse_changes(_midi_pulse_clock.advance());
                }
            }
            break;

            case protocol::midi::MessageType::SysRealTimeStart:
            {
                const zmisc::LockGuard lock(_state_mutex);

                if (_pulse_with_midi_clock)
                {
                    reset_pulse();
                }
            }
            break;

            default:
                break;
            }
        });

    signaling::subscribe<signaling::SystemSignal>(
        [this](const signaling::SystemSignal& signal)
        {
            if (is_frozen())
            {
                return;
            }

            switch (signal.system_event)
            {
            case signaling::SystemEvent::PresetChanged:
            {
                const zmisc::LockGuard lock(_state_mutex);
                set_all_off();
                set_pulse_with_midi_clock(_database.read(database::Config::Section::BasicOutputs::Global, Setting::PulseWithMidiClock) == 1);
                apply_mapper_result(_mapper.preset_result(signal.value));
            }
            break;

            default:
                break;
            }
        });

    signaling::subscribe<signaling::TouchscreenScreenChangedSignal>(
        [this](const signaling::TouchscreenScreenChangedSignal&)
        {
            if (is_frozen())
            {
                return;
            }

            force_refresh(Collection::start_index(GroupTouchscreenComponents), Collection::size(GroupTouchscreenComponents));
        });

    signaling::subscribe<signaling::OscIoSignal>(
        [this](const signaling::OscIoSignal& signal)
        {
            if (is_frozen())
            {
                return;
            }

            if (signal.direction != signaling::SignalDirection::In)
            {
                return;
            }

            if (signal.source != signaling::IoEventSource::BasicOutput)
            {
                return;
            }

            if (signal.component_index >= Collection::size())
            {
                return;
            }

            const zmisc::LockGuard lock(_state_mutex);
            const auto             value = signal.int32_value.value_or(0);

            apply_mapper_action(signal.component_index, _mapper.osc_result(value));
        });

    signaling::subscribe<signaling::MidiIoSignal>(
        [this](const signaling::MidiIoSignal& signal)
        {
            if (is_frozen())
            {
                return;
            }

            switch (signal.source)
            {
            case signaling::IoEventSource::Switch:
            case signaling::IoEventSource::Analog:
            case signaling::IoEventSource::AnalogSwitch:
            case signaling::IoEventSource::Encoder:
                break;

            default:
                return;
            }

            const zmisc::LockGuard lock(_state_mutex);

            apply_mapper_result(_mapper.midi_result(
                {
                    .type    = signal.message,
                    .channel = signal.channel,
                    .data1   = signal.index,
                    .data2   = signal.value,
                },
                signaling::SignalDirection::Out));
        });

    signaling::subscribe<signaling::InternalProgram>(
        [this](const signaling::InternalProgram& signal)
        {
            if (is_frozen())
            {
                return;
            }

            const zmisc::LockGuard lock(_state_mutex);

            apply_mapper_result(_mapper.midi_result(
                {
                    .type    = protocol::midi::MessageType::ProgramChange,
                    .channel = signal.channel,
                    .data1   = signal.index,
                    .data2   = signal.value,
                },
                signaling::SignalDirection::In));
        });

    ConfigHandler.register_config(
        sys::Config::Block::BasicOutputs,
        // read
        [this](uint8_t section, size_t index, uint16_t& value)
        {
            return sys_config_get(static_cast<sys::Config::Section::BasicOutputs>(section), index, value);
        },

        // write
        [this](uint8_t section, size_t index, uint16_t value)
        {
            return sys_config_set(static_cast<sys::Config::Section::BasicOutputs>(section), index, value);
        });
}

bool BasicOutputs::init()
{
    const zmisc::LockGuard lock(_state_mutex);

    set_all_off();

    if (_database.read(database::Config::Section::BasicOutputs::Global, Setting::UseStartupAnimation))
    {
        start_up_animation();
    }

    _midi_pulse_clock.reset();
    _pulse_with_midi_clock = _database.read(database::Config::Section::BasicOutputs::Global, Setting::PulseWithMidiClock) == 1;
    set_all_static_on();
    apply_mapper_result(_mapper.preset_result(_database.current_preset()));

    return true;
}

void BasicOutputs::deinit()
{
    const zmisc::LockGuard lock(_state_mutex);
    _pulse_with_midi_clock = false;
}

size_t BasicOutputs::refreshable_components() const
{
    return Collection::size();
}

void BasicOutputs::force_refresh(size_t start_index, size_t count)
{
    const auto total = Collection::size();

    if (start_index >= total)
    {
        return;
    }

    const auto end = start_index + std::min(count, total - start_index);

    const zmisc::LockGuard lock(_state_mutex);

    for (size_t i = start_index; i < end; i++)
    {
        write_level(i);
    }
}

void BasicOutputs::set_pulse_with_midi_clock(bool enabled)
{
    if (_pulse_with_midi_clock != enabled)
    {
        _pulse_with_midi_clock = enabled;
        reset_pulse();
    }
}

void BasicOutputs::reset_pulse()
{
    _midi_pulse_clock.reset();

    for (size_t i = 0; i < Collection::size(); i++)
    {
        auto& output = _outputs[i];

        if (output.pulse_speed != PulseSpeed::NoPulse && !output.visible)
        {
            output.visible = true;
            write_level(i);
        }
    }
}

void BasicOutputs::apply_pulse_changes(const MidiPulseClock::Changes& changes)
{
    for (size_t i = 0; i < changes.size(); i++)
    {
        if (!changes[i].has_value())
        {
            continue;
        }

        // assign changed state to all outputs which have this speed
        for (size_t j = 0; j < Collection::size(); j++)
        {
            auto& output = _outputs[j];

            if (output.pulse_speed == static_cast<PulseSpeed>(i))
            {
                output.visible = *changes[i];
                write_level(j);
            }
        }
    }
}

void BasicOutputs::start_up_animation()
{
    // turn all outputs on first
    set_all_on();

    k_msleep(STARTUP_ANIMATION_ON_DELAY_MS);

    for (size_t i = 0; i < Collection::size(GroupDigitalOutputs); i++)
    {
        set_level(i, OUTPUT_LEVEL_MIN);
        k_msleep(STARTUP_ANIMATION_STEP_DELAY_MS);
    }

    for (size_t i = 0; i < Collection::size(GroupDigitalOutputs); i++)
    {
        set_level(Collection::size(GroupDigitalOutputs) - 1 - i, OUTPUT_LEVEL_MAX);
        k_msleep(STARTUP_ANIMATION_STEP_DELAY_MS);
    }

    for (size_t i = 0; i < Collection::size(GroupDigitalOutputs); i++)
    {
        set_level(i, OUTPUT_LEVEL_MIN);
        k_msleep(STARTUP_ANIMATION_STEP_DELAY_MS);
    }

    // turn all off again
    set_all_off();
}

void BasicOutputs::apply_mapper_result(const Mapper::Result& result)
{
    for (size_t i = 0; i < result.size(); i++)
    {
        apply_mapper_action(i, result[i]);
    }
}

void BasicOutputs::apply_mapper_action(size_t index, const Mapper::Action& action)
{
    if (action.pulse_speed.has_value())
    {
        _outputs[index].pulse_speed = *action.pulse_speed;
    }

    switch (action.level_command)
    {
    case Mapper::Action::LevelCommand::Set:
    {
        set_level(index, action.level);
    }
    break;

    case Mapper::Action::LevelCommand::None:
        break;
    }
}

void BasicOutputs::set_all_on()
{
    // turn on all outputs
    for (size_t i = 0; i < Collection::size(); i++)
    {
        set_level(i, OUTPUT_LEVEL_MAX);
    }
}

void BasicOutputs::set_all_static_on()
{
    // turn on all static outputs
    for (size_t i = 0; i < Collection::size(); i++)
    {
        if (_database.read(database::Config::Section::BasicOutputs::ControlType, i) == static_cast<uint8_t>(ControlType::Static))
        {
            set_level(i, OUTPUT_LEVEL_MAX);
        }
    }
}

void BasicOutputs::set_all_off()
{
    // turn off all outputs
    for (size_t i = 0; i < Collection::size(); i++)
    {
        set_level(i, OUTPUT_LEVEL_MIN);
    }
}

io::outputs::PulseSpeed BasicOutputs::pulse_speed(size_t index)
{
    const zmisc::LockGuard lock(_state_mutex);
    return _outputs[index].pulse_speed;
}

void BasicOutputs::set_level(size_t index, uint8_t level)
{
    auto& output   = _outputs[index];
    output.level   = level;
    output.visible = level > OUTPUT_LEVEL_MIN;
    if (!output.visible)
    {
        output.pulse_speed = PulseSpeed::NoPulse;
    }

    write_level(index);
}

void BasicOutputs::write_level(size_t index)
{
    const auto& output = _outputs[index];
    const auto  level  = output.visible ? output.level : OUTPUT_LEVEL_MIN;

    signaling::publish(signaling::OscIoSignal{
        .source          = signaling::IoEventSource::BasicOutput,
        .component_index = index,
        .int32_value     = static_cast<int32_t>(level),
        .direction       = signaling::SignalDirection::Out,
    });

    if (index < Collection::size(GroupDigitalOutputs))
    {
        _hwa.set_level(index, level);
    }
}

std::optional<uint8_t> BasicOutputs::sys_config_get(sys::Config::Section::BasicOutputs section, size_t index, uint16_t& value)
{
    uint32_t read_value = 0;
    auto     result     = sys::Config::Status::Ack;

    switch (section)
    {
    case sys::Config::Section::BasicOutputs::State:
    {
        const zmisc::LockGuard lock(_state_mutex);
        read_value = _outputs[index].level > OUTPUT_LEVEL_MIN ? 1 : 0;
    }
    break;

    default:
    {
        result = _database.read(util::Conversion::sys_2_db_section(section),
                                index,
                                read_value)
                     ? sys::Config::Status::Ack
                     : sys::Config::Status::ErrorRead;
    }
    break;
    }

    value = read_value;

    return result;
}

std::optional<uint8_t> BasicOutputs::sys_config_set(sys::Config::Section::BasicOutputs section, size_t index, uint16_t value)
{
    const zmisc::LockGuard lock(_state_mutex);
    uint8_t                result = sys::Config::Status::ErrorWrite;

    switch (section)
    {
    case sys::Config::Section::BasicOutputs::State:
    {
        set_level(index, value ? OUTPUT_LEVEL_MAX : OUTPUT_LEVEL_MIN);
        result = sys::Config::Status::Ack;
    }
    break;

    case sys::Config::Section::BasicOutputs::Global:
    {
        auto output_setting = static_cast<Setting>(index);

        switch (output_setting)
        {
        case Setting::PulseWithMidiClock:
        case Setting::UseStartupAnimation:
        {
            if (value <= 1)
            {
                result = sys::Config::Status::Ack;
            }
        }
        break;

        case Setting::UseMidiProgramOffset:
        case Setting::Unused:
        {
            result = sys::Config::Status::Ack;
        }
        break;

        default:
            break;
        }

        // write to db if success is true and writing should take place
        if (result == sys::Config::Status::Ack)
        {
            result = _database.update(util::Conversion::sys_2_db_section(section), index, value)
                         ? sys::Config::Status::Ack
                         : sys::Config::Status::ErrorWrite;

            if (result == sys::Config::Status::Ack && output_setting == Setting::PulseWithMidiClock)
            {
                set_pulse_with_midi_clock(value != 0);
            }
        }
    }
    break;

    case sys::Config::Section::BasicOutputs::ActivationId:
    case sys::Config::Section::BasicOutputs::ControlType:
    case sys::Config::Section::BasicOutputs::Channel:
    {
        // first, turn the output off if control type is being changed
        if (section == sys::Config::Section::BasicOutputs::ControlType)
        {
            set_level(index,
                      value == static_cast<uint8_t>(ControlType::Static) ? OUTPUT_LEVEL_MAX : OUTPUT_LEVEL_MIN);
        }

        result = _database.update(util::Conversion::sys_2_db_section(section), index, value)
                     ? sys::Config::Status::Ack
                     : sys::Config::Status::ErrorWrite;
    }
    break;

    default:
    {
        result = _database.update(util::Conversion::sys_2_db_section(section), index, value)
                     ? sys::Config::Status::Ack
                     : sys::Config::Status::ErrorWrite;
    }
    break;
    }

    return result;
}
