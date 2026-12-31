/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/inputs/digital/encoders/instance/impl/encoders.h"
#include "firmware/src/util/conversion/conversion.h"
#include "firmware/src/util/configurable/configurable.h"
#include "firmware/src/global/bpm.h"

#include "zlibs/utils/misc/bit.h"
#include "zlibs/utils/misc/numeric.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

using namespace opendeck::firmware::io::inputs::digital::encoders;
using namespace opendeck::firmware::protocol;
using namespace opendeck::firmware;

namespace
{
    LOG_MODULE_REGISTER(encoders, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT
}    // namespace

Encoders::Encoders(Hwa&      hwa,
                   Filter&   filter,
                   Database& database)
    : _hwa(hwa)
    , _filter(filter)
    , _database(database)
    , _mapper(_database)
{
    signaling::subscribe<signaling::UmpSignal>(
        [this](const signaling::UmpSignal& event)
        {
            if (is_frozen())
            {
                return;
            }

            if (event.direction != signaling::SignalDirection::In)
            {
                return;
            }

            const auto message = midi::decode_message(event.packet);

            auto sync_value = [&](Type type, bool match_midi_id)
            {
                const uint8_t global_channel     = _database.read(database::Config::Section::Global::MidiSettings, midi::Setting::GlobalChannel);
                const bool    use_global_channel = _database.read(database::Config::Section::Global::MidiSettings,
                                                                  midi::Setting::UseGlobalChannel);

                for (size_t i = 0; i < Collection::size(); i++)
                {
                    if (!_database.read(database::Config::Section::Encoder::RemoteSync, i))
                    {
                        continue;
                    }

                    if (_database.read(database::Config::Section::Encoder::Mode, i) != static_cast<uint32_t>(type))
                    {
                        continue;
                    }

                    const uint8_t encoder_channel = _database.read(database::Config::Section::Encoder::Channel, i);
                    const uint8_t sync_channel    = use_global_channel ? global_channel : encoder_channel;

                    if ((sync_channel != midi::OMNI_CHANNEL) && (sync_channel != message.channel))
                    {
                        continue;
                    }

                    if (match_midi_id &&
                        (_database.read(database::Config::Section::Encoder::MidiId1, i) != message.data1))
                    {
                        continue;
                    }

                    _mapper.set_value(i, message.data2);
                }
            };

            switch (message.type)
            {
            case midi::MessageType::ControlChange:
            {
                sync_value(Type::ControlChange, true);
            }
            break;

            case midi::MessageType::PitchBend:
            {
                sync_value(Type::PitchBend, false);
            }
            break;

            default:
                break;
            }
        });

    ConfigHandler.register_config(
        sys::Config::Block::Encoders,
        // read
        [this](uint8_t section, size_t index, uint16_t& value)
        {
            return sys_config_get(static_cast<sys::Config::Section::Encoder>(section), index, value);
        },

        // write
        [this](uint8_t section, size_t index, uint16_t value)
        {
            return sys_config_set(static_cast<sys::Config::Section::Encoder>(section), index, value);
        });
}

Encoders::~Encoders()
{
    shutdown();
}

void Encoders::deinit()
{
    shutdown();
}

void Encoders::shutdown()
{
}

bool Encoders::init()
{
    for (size_t i = 0; i < Collection::size(); i++)
    {
        reset(i);
    }

    return true;
}

size_t Encoders::refreshable_components() const
{
    return Collection::size();
}

void Encoders::force_refresh(size_t start_index, size_t count)
{
    const auto total = Collection::size();

    if (start_index >= total)
    {
        return;
    }

    const auto end = start_index + std::min(count, total - start_index);

    for (size_t i = start_index; i < end; i++)
    {
        if (!_database.read(database::Config::Section::Encoder::Enable, i))
        {
            continue;
        }

        const auto result = _mapper.last_result(i);

        if (!result.has_value())
        {
            continue;
        }

        if (result->osc.has_value())
        {
            signaling::publish(result->osc.value());
        }

        if (result->midi.has_value())
        {
            signaling::publish(result->midi.value());
        }

        if (result->system.has_value())
        {
            signaling::publish(result->system.value());
        }
    }
}

void Encoders::process_state_changes()
{
    if (is_frozen())
    {
        return;
    }

    for (size_t i = 0; i < Collection::size(); i++)
    {
        if (!_database.read(database::Config::Section::Encoder::Enable, i))
        {
            continue;
        }

        const auto state = _hwa.state(i);

        if (!state.has_value())
        {
            continue;
        }

        process_reading(i, state.value(), k_uptime_get_32());
    }
}

void Encoders::process_reading(size_t index, uint8_t pair_value, uint32_t sample_time)
{
    Position                      position              = Position::Stopped;
    const std::optional<uint32_t> movement_elapsed_time = _last_movement_time[index].has_value()
                                                              ? std::optional<uint32_t>(sample_time - _last_movement_time[index].value())
                                                              : std::nullopt;

    if (_filter.is_filtered(index,
                            pair_value,
                            position,
                            movement_elapsed_time))
    {
        if (position != Position::Stopped)
        {
            uint8_t enc_acceleration = _database.read(database::Config::Section::Encoder::Acceleration, index);

            if (enc_acceleration)
            {
                // when time difference between two movements is smaller than ENCODERS_SPEED_TIMEOUT,
                // start accelerating
                if (movement_elapsed_time.has_value() &&
                    (movement_elapsed_time.value() < ENCODERS_SPEED_TIMEOUT_MS))
                {
                    _encoder_speed[index] = zlibs::utils::misc::constrain(static_cast<uint8_t>(_encoder_speed[index] + ENCODER_SPEED_CHANGE[enc_acceleration]),
                                                                          static_cast<uint8_t>(0),
                                                                          ENCODER_ACCELERATION_STEP_INC[enc_acceleration]);
                }
                else
                {
                    _encoder_speed[index] = 0;
                }
            }
            else
            {
                _encoder_speed[index] = 0;
            }

            _last_movement_time[index] = sample_time;

            const auto result = _mapper.result(index, position, (_encoder_speed[index] > 0) ? _encoder_speed[index] : 1);

            if (!result.has_value())
            {
                return;
            }

            if (result->osc.has_value())
            {
                signaling::publish(result->osc.value());
            }

            if (result->midi.has_value())
            {
                signaling::publish(result->midi.value());
            }

            if (result->system.has_value())
            {
                signaling::publish(result->system.value());
            }
        }
    }
}

void Encoders::reset(size_t index)
{
    _mapper.reset(index);
    _filter.reset(index);

    _encoder_speed[index] = 0;

    _last_movement_time[index].reset();
}

std::optional<uint8_t> Encoders::sys_config_get(sys::Config::Section::Encoder section, size_t index, uint16_t& value)
{
    uint32_t read_value = 0;

    auto result = _database.read(util::Conversion::sys_2_db_section(section), index, read_value)
                      ? sys::Config::Status::Ack
                      : sys::Config::Status::ErrorRead;

    if (result == sys::Config::Status::Ack)
    {
        if (section == sys::Config::Section::Encoder::Reserved1)
        {
            return sys::Config::Status::ErrorNotSupported;
        }
    }

    value = read_value;

    return result;
}

std::optional<uint8_t> Encoders::sys_config_set(sys::Config::Section::Encoder section, size_t index, uint16_t value)
{
    switch (section)
    {
    case sys::Config::Section::Encoder::Reserved1:
        return sys::Config::Status::ErrorNotSupported;

    default:
        break;
    }

    auto result = _database.update(util::Conversion::sys_2_db_section(section), index, value)
                      ? sys::Config::Status::Ack
                      : sys::Config::Status::ErrorWrite;

    if (result == sys::Config::Status::Ack)
    {
        reset(index);
    }

    return result;
}
