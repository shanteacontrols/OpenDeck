/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/outputs/strips/instance/impl/strips.h"

#include "firmware/src/global/midi_program.h"
#include "firmware/src/io/outputs/strips/common.h"
#include "firmware/src/util/configurable/configurable.h"
#include "firmware/src/util/conversion/conversion.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <algorithm>

using namespace opendeck::firmware;
using namespace opendeck::firmware::io::outputs::strips;

namespace
{
    LOG_MODULE_REGISTER(strips, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT

    constexpr uint16_t STARTUP_COLOR_DELAY_MS = 150;
    constexpr uint8_t  STARTUP_COLOR_LEVEL    = 25;

    led_rgb palette_rgb(io::outputs::MidiColor color)
    {
        // Indexed by MidiColor and the configurator's TestColor value.
        static constexpr std::array<led_rgb, static_cast<size_t>(io::outputs::MidiColor::White) + 1> PALETTE = { {
            { .r = 0, .g = 0, .b = 0 },                            // Off
            { .r = UINT8_MAX, .g = 0, .b = 0 },                    // Red
            { .r = 0, .g = UINT8_MAX, .b = 0 },                    // Green
            { .r = UINT8_MAX, .g = UINT8_MAX, .b = 0 },            // Yellow
            { .r = 0, .g = 0, .b = UINT8_MAX },                    // Blue
            { .r = UINT8_MAX, .g = 0, .b = UINT8_MAX },            // Magenta
            { .r = 0, .g = UINT8_MAX, .b = UINT8_MAX },            // Cyan
            { .r = UINT8_MAX, .g = UINT8_MAX, .b = UINT8_MAX },    // White
        } };

        return PALETTE[static_cast<size_t>(color)];
    }
}    // namespace

Strips::Strips(Hwa& hwa, Database& database)
    : _hwa(hwa)
    , _database(database)
{
    _database.register_layout_init_provider(
        database::Config::Section::Strips::Global,
        [this](size_t index) -> std::optional<uint32_t>
        {
            switch (static_cast<Setting>(index))
            {
            // NOLINTNEXTLINE(bugprone-branch-clone): Only some boards use the maximum as their default.
            case Setting::ChainLength:
                return CONFIG_PROJECT_TARGET_STRIP_DEFAULT_LENGTH;

            case Setting::MaxChainLength:
                return CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH;

            case Setting::PixelFormat:
                return static_cast<uint32_t>(_hwa.default_format());

            default:
                return {};
            }
        });

    _database.register_layout_init_provider(
        database::Config::Section::Strips::ActivationId,
        [](size_t index) -> std::optional<uint32_t>
        {
            return index & zlibs::utils::midi::MIDI_DATA_BYTE_MASK;
        });

    signaling::subscribe<signaling::UmpSignal>(
        [this](const signaling::UmpSignal& signal)
        {
            if (signal.direction == signaling::SignalDirection::In && !is_frozen())
            {
                handle_midi(protocol::midi::decode_message(signal.packet), signal.direction);
            }
        });

    signaling::subscribe<signaling::MidiIoSignal>(
        [this](const signaling::MidiIoSignal& signal)
        {
            if (!is_frozen())
            {
                if (const auto message = MidiMatcher::local_message(signal))
                {
                    handle_midi(*message, signaling::SignalDirection::Out);
                }
            }
        });

    signaling::subscribe<signaling::OscStripSignal>(
        [this](const signaling::OscStripSignal& signal)
        {
            if (signal.direction != signaling::SignalDirection::In)
            {
                return;
            }

            const zlibs::utils::misc::LockGuard lock(_state_mutex);

            if (is_frozen() || signal.index >= _length)
            {
                return;
            }

            _pixels[signal.index] = {
                .color = { .r = signal.red, .g = signal.green, .b = signal.blue },
                .level = signal.brightness,
            };

            write_frame(_length);
        });

    signaling::subscribe<signaling::InternalProgram>(
        [this](const signaling::InternalProgram& signal)
        {
            if (!is_frozen())
            {
                handle_midi({ .type = protocol::midi::MessageType::ProgramChange, .channel = signal.channel, .data1 = signal.index, .data2 = signal.value },
                            signaling::SignalDirection::In);
            }
        });

    signaling::subscribe<signaling::SystemSignal>(
        [this](const signaling::SystemSignal& signal)
        {
            if (signal.system_event == signaling::SystemEvent::PresetChanged && !is_frozen())
            {
                const zlibs::utils::misc::LockGuard lock(_state_mutex);

                if (_length)
                {
                    load_preset(false);
                }
            }
        });

    ConfigHandler.register_config(
        sys::Config::Block::Strips,
        // read
        [this](uint8_t section, size_t index, uint16_t& value)
        {
            return sys_config_get(static_cast<sys::Config::Section::Strips>(section), index, value);
        },

        // write
        [this](uint8_t section, size_t index, uint16_t value)
        {
            return sys_config_set(static_cast<sys::Config::Section::Strips>(section), index, value);
        });
}

bool Strips::init()
{
    const zlibs::utils::misc::LockGuard lock(_state_mutex);

    if (!_hwa.init())
    {
        _length = 0;

        LOG_ERR("Strip backend is not ready");
        return false;
    }

    if (!load_preset(true))
    {
        _length = 0;

        clear_strip();
        return false;
    }

    return true;
}

void Strips::deinit()
{
    const zlibs::utils::misc::LockGuard lock(_state_mutex);

    if (_length)
    {
        clear_strip();

        _length = 0;
    }
}

size_t Strips::refreshable_components() const
{
    const zlibs::utils::misc::LockGuard lock(_state_mutex);

    return IS_ENABLED(CONFIG_PROJECT_TARGET_SUPPORT_OSC) ? _length : 0;
}

void Strips::force_refresh(size_t start_index, size_t count)
{
    const zlibs::utils::misc::LockGuard lock(_state_mutex);

    if (start_index >= _length)
    {
        return;
    }

    const auto end = start_index + std::min(count, _length - start_index);

    for (size_t i = start_index; i < end; i++)
    {
        const auto& pixel = _pixels[i];

        signaling::publish(signaling::OscStripSignal{
            .index      = i,
            .red        = pixel.color.r,
            .green      = pixel.color.g,
            .blue       = pixel.color.b,
            .brightness = pixel.visible ? pixel.level : OUTPUT_LEVEL_MIN,
            .direction  = signaling::SignalDirection::Out,
        });
    }
}

std::optional<uint8_t> Strips::program_offset()
{
    if (_database.read(database::Config::Section::Strips::Global, Setting::UseMidiProgramOffset))
    {
        return MidiProgram.offset();
    }

    return {};
}

void Strips::restore_pixels(size_t first, size_t end)
{
    const auto preset = _database.current_preset();
    const auto offset = program_offset();

    for (size_t i = first; i < end; i++)
    {
        const auto type  = static_cast<ControlType>(_database.read(database::Config::Section::Strips::ControlType, i));
        uint8_t    level = OUTPUT_LEVEL_MIN;

        if (type == ControlType::Static)
        {
            level = OUTPUT_LEVEL_MAX;
        }
        else if (type == ControlType::Preset)
        {
            level = MidiMatcher::program_level(_database.read(database::Config::Section::Strips::ActivationId, i), preset, offset);
        }

        _pixels[i] = { .color = palette_rgb(MidiColor::White), .level = level };
    }
}

bool Strips::load_preset(bool startup)
{
    const size_t length = std::min<size_t>(_database.read(database::Config::Section::Strips::Global, Setting::ChainLength), _pixels.size());

    const auto stored = _database.read(database::Config::Section::Strips::Global, Setting::PixelFormat);
    const auto format = stored < static_cast<uint32_t>(PixelFormat::Count) ? static_cast<PixelFormat>(stored) : _hwa.default_format();
    const bool clear  = startup || (length != _length) || (format != _format);
    _format           = format;

    if (clear && !clear_strip())
    {
        return false;
    }

    _length = length;

    _midi_pulse_clock.reset();

    _pulse_with_midi_clock = _database.read(database::Config::Section::Strips::Global, Setting::PulseWithMidiClock);

    if (startup && _database.read(database::Config::Section::Strips::Global, Setting::UseStartupAnimation))
    {
        for (auto color : { MidiColor::Red, MidiColor::Green, MidiColor::Blue })
        {
            std::fill_n(_pixels.begin(), _length, Pixel{ .color = palette_rgb(color), .level = STARTUP_COLOR_LEVEL });

            if (!write_frame(_length))
            {
                return false;
            }

            k_msleep(STARTUP_COLOR_DELAY_MS);
        }
    }

    restore_pixels(0, _length);

    return write_frame(_length);
}

void Strips::apply_pulse_changes(const MidiPulseClock::Changes& changes)
{
    bool changed = false;

    for (size_t rate = 0; rate < changes.size(); rate++)
    {
        if (!changes[rate].has_value())
        {
            continue;
        }

        for (size_t i = 0; i < _length; i++)
        {
            auto& pixel = _pixels[i];

            if (pixel.pulse_speed == static_cast<PulseSpeed>(rate) && pixel.visible != *changes[rate])
            {
                pixel.visible = *changes[rate];
                changed       = true;
            }
        }
    }

    if (changed)
    {
        write_frame(_length);
    }
}

void Strips::handle_midi(const protocol::midi::Message& message, signaling::SignalDirection direction)
{
    using Type = protocol::midi::MessageType;

    const zlibs::utils::misc::LockGuard lock(_state_mutex);

    if (!_length)
    {
        return;
    }

    switch (message.type)
    {
    case Type::SysRealTimeClock:
    case Type::SysRealTimeStart:
    {
        if (direction == signaling::SignalDirection::In && _pulse_with_midi_clock)
        {
            apply_pulse_changes(message.type == Type::SysRealTimeClock ? _midi_pulse_clock.advance() : _midi_pulse_clock.reset());
        }

        return;
    }
    break;

    case Type::NoteOn:
    case Type::NoteOff:
    case Type::ControlChange:
    case Type::ProgramChange:
        break;

    default:
        return;
    }

    const auto        offset = message.type == Type::ProgramChange ? program_offset() : std::nullopt;
    const MidiMatcher matcher(message, direction);
    const auto        global_channel = MidiMatcher::global_channel(_database);
    bool              matched        = false;

    for (size_t i = 0; i < _length; i++)
    {
        if (const auto action = matcher.map<database::Config::Section::Strips>(_database, i, global_channel, offset))
        {
            _pixels[i] = { .color = palette_rgb(action->color.value_or(MidiColor::White)), .level = action->level, .pulse_speed = action->pulse_speed.value_or(PulseSpeed::NoPulse) };
            matched    = true;
        }
    }

    if (matched)
    {
        write_frame(_length);
    }
}

bool Strips::clear_strip()
{
    const size_t length = std::min<size_t>(_database.read(database::Config::Section::Strips::Global, Setting::MaxChainLength), _pixels.size());

    if (!length)
    {
        return false;
    }

    std::fill_n(_pixels.begin(), length, Pixel{});

    return write_frame(length);
}

bool Strips::write_frame(size_t length)
{
    return write_frame(length, _format);
}

bool Strips::write_frame(size_t length, PixelFormat format)
{
    if (!length)
    {
        return true;
    }

    const auto order = channel_order(format);
    auto       out   = _frame.begin();

    for (size_t i = 0; i < length; i++)
    {
        const auto& pixel = _pixels[i];
        const auto  level = pixel.visible ? pixel.level : OUTPUT_LEVEL_MIN;

        const auto channel = [level](uint8_t intensity) -> uint8_t
        {
            return (intensity * level + OUTPUT_LEVEL_MAX / 2) / OUTPUT_LEVEL_MAX;
        };

        std::array<uint8_t, 4> channels = {};
        channels[LED_COLOR_ID_RED]      = channel(pixel.color.r);
        channels[LED_COLOR_ID_GREEN]    = channel(pixel.color.g);
        channels[LED_COLOR_ID_BLUE]     = channel(pixel.color.b);

        if (order.size() == 4)
        {
            const auto white = std::min({ channels[LED_COLOR_ID_RED],
                                          channels[LED_COLOR_ID_GREEN],
                                          channels[LED_COLOR_ID_BLUE] });

            channels[LED_COLOR_ID_WHITE] = white;
            channels[LED_COLOR_ID_RED] -= white;
            channels[LED_COLOR_ID_GREEN] -= white;
            channels[LED_COLOR_ID_BLUE] -= white;
        }

        // Append this pixel to the frame one channel at a time, in wire order (e.g. green, red, blue, white for GRBW).
        for (const auto id : order)
        {
            *out++ = channels[id];
        }
    }

    if (!_hwa.write(std::span(_frame).first(length * order.size())))
    {
        LOG_ERR("Failed to write strip frame");
        return false;
    }

    return true;
}

std::optional<uint8_t> Strips::sys_config_get(sys::Config::Section::Strips section, size_t index, uint16_t& value)
{
    if (section == sys::Config::Section::Strips::TestColor)
    {
        const zlibs::utils::misc::LockGuard lock(_state_mutex);

        if (index >= _pixels.size())
        {
            return sys::Config::Status::ErrorIndex;
        }

        if (index >= _length || !_pixels[index].level)
        {
            value = static_cast<uint16_t>(MidiColor::Off);

            return sys::Config::Status::Ack;
        }

        const auto& color = _pixels[index].color;

        for (uint16_t i = 0; i <= static_cast<uint16_t>(MidiColor::White); i++)
        {
            const auto entry = palette_rgb(static_cast<MidiColor>(i));

            if (color.r == entry.r && color.g == entry.g && color.b == entry.b)
            {
                value = i;

                return sys::Config::Status::Ack;
            }
        }

        value = static_cast<uint16_t>(MidiColor::Custom);

        return sys::Config::Status::Ack;
    }

    uint32_t   stored = 0;
    const bool read   = _database.read(util::Conversion::sys_2_db_section(section), index, stored);
    value             = stored;

    return read ? sys::Config::Status::Ack : sys::Config::Status::ErrorRead;
}

std::optional<uint8_t> Strips::sys_config_set(sys::Config::Section::Strips section, size_t index, uint16_t value)
{
    const zlibs::utils::misc::LockGuard lock(_state_mutex);

    if (section == sys::Config::Section::Strips::TestColor)
    {
        if (index >= _length)
        {
            return sys::Config::Status::ErrorIndex;
        }

        if (value > static_cast<uint16_t>(MidiColor::White))
        {
            return sys::Config::Status::ErrorNewValue;
        }

        const auto previous = _pixels[index];
        _pixels[index]      = { .color = palette_rgb(static_cast<MidiColor>(value)), .level = value ? OUTPUT_LEVEL_MAX : OUTPUT_LEVEL_MIN };

        if (!write_frame(_length))
        {
            _pixels[index] = previous;

            return sys::Config::Status::ErrorWrite;
        }

        return sys::Config::Status::Ack;
    }

    if (section == sys::Config::Section::Strips::Global)
    {
        if (index == static_cast<size_t>(Setting::MaxChainLength))
        {
            return sys::Config::Status::ErrorNotSupported;
        }

        if (index == static_cast<size_t>(Setting::ChainLength))
        {
            if (value == 0 || value > CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH)
            {
                return sys::Config::Status::ErrorNewValue;
            }

            if (_length && value != _length && !clear_strip())
            {
                return sys::Config::Status::ErrorWrite;
            }
        }
        else if (index == static_cast<size_t>(Setting::PixelFormat))
        {
            if (value >= static_cast<uint16_t>(PixelFormat::Count))
            {
                return sys::Config::Status::ErrorNewValue;
            }

            const auto format = static_cast<PixelFormat>(value);

            if (_length && format != _format)
            {
                if (!write_frame(_length, format))
                {
                    return sys::Config::Status::ErrorWrite;
                }

                if (!_database.update(database::Config::Section::Strips::Global, Setting::PixelFormat, value))
                {
                    write_frame(_length);
                    return sys::Config::Status::ErrorWrite;
                }

                _format = format;

                return sys::Config::Status::Ack;
            }
        }
        else if (value > 1)
        {
            return sys::Config::Status::ErrorNewValue;
        }
    }

    if (!_database.update(util::Conversion::sys_2_db_section(section), index, value))
    {
        return sys::Config::Status::ErrorWrite;
    }

    if (!_length)
    {
        return sys::Config::Status::Ack;
    }

    if (section == sys::Config::Section::Strips::ControlType && index < _length)
    {
        restore_pixels(index, index + 1);

        return write_frame(_length) ? sys::Config::Status::Ack : sys::Config::Status::ErrorWrite;
    }

    if (section == sys::Config::Section::Strips::Global)
    {
        switch (static_cast<Setting>(index))
        {
        case Setting::ChainLength:
        {
            _length = value;
        }
        break;

        case Setting::PulseWithMidiClock:
        {
            if (_pulse_with_midi_clock != static_cast<bool>(value))
            {
                _pulse_with_midi_clock = value;

                apply_pulse_changes(_midi_pulse_clock.reset());
            }
        }
        break;

        default:
            break;
        }
    }

    return sys::Config::Status::Ack;
}
