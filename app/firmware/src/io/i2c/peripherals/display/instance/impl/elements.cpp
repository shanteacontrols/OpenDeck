/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/i2c/peripherals/display/instance/impl/display.h"

#include "zlibs/utils/misc/bit.h"

#include <zephyr/kernel.h>

using namespace opendeck::firmware::io::i2c::display;
using namespace opendeck::firmware::protocol;
using namespace opendeck::firmware;

Display::Elements::Elements(Display& display)
    : _display(display)
{
    // Register callbacks in the constructor since init() may be called multiple times.
    signaling::subscribe<signaling::UmpSignal>(
        [this](const signaling::UmpSignal& event)
        {
            if (!_display._initialized || event.direction != signaling::SignalDirection::In)
            {
                return;
            }

            const auto message = midi::decode_message(event.packet);

            if (message.type == midi::MessageType::SysEx)
            {
                return;
            }

            const zlibs::utils::misc::LockGuard lock(_mutex);

            _message_type_in.set_text(Strings::midi_message(message.type));
            _midi_updater.update_midi_value(_message_value_in, message.channel, message.data1, message.data2, message.type);
        });

    signaling::subscribe<signaling::MidiIoSignal>(
        [this](const signaling::MidiIoSignal& signal)
        {
            if (!_display._initialized)
            {
                return;
            }

            switch (signal.source)
            {
            case signaling::IoEventSource::Analog:
            case signaling::IoEventSource::Switch:
            case signaling::IoEventSource::Encoder:
            {
                const zlibs::utils::misc::LockGuard lock(_mutex);
                _message_type_out.set_text(Strings::midi_message(signal.message));
                _midi_updater.update_midi_value(_message_value_out, signal.channel, signal.index, signal.value, signal.message);
            }
            break;

            default:
                break;
            }
        });

    signaling::subscribe<signaling::SystemSignal>(
        [this](const signaling::SystemSignal& event)
        {
            if (_display._initialized && event.system_event == signaling::SystemEvent::PresetChanged)
            {
                set_preset(event.value + 1);
            }
        });
}

void Display::Elements::reset()
{
    const zlibs::utils::misc::LockGuard lock(_mutex);
    _message_type_in       = {};
    _message_value_in      = {};
    _message_type_out      = {};
    _message_value_out     = {};
    _preset                = {};
    _in_message_indicator  = {};
    _out_message_indicator = {};

    _in_message_indicator.set_text(Strings::IN_EVENT_STRING);
    _out_message_indicator.set_text(Strings::OUT_EVENT_STRING);
}

void Display::Elements::update()
{
    const auto now = k_uptime_get_32();

    if ((now - _last_refresh_time) < REFRESH_TIME)
    {
        return;
    }

    for (auto* element : _elements)
    {
        // Snapshot the changed characters so signaling never waits for I2C writes.
        std::array<char, MAX_COLUMNS> text;
        uint32_t                      change;

        {
            const zlibs::utils::misc::LockGuard lock(_mutex);
            // Read the time again since the signaling thread may have updated the element after we captured now.
            if (_message_retention_time && element->use_retention() && !element->empty() &&
                (k_uptime_get_32() - element->last_update_time() > _message_retention_time))
            {
                element->set_text("");
            }

            change = element->change();

            if (!change)
            {
                continue;
            }

            memcpy(text.data(), element->text(), element->max_length());
            element->clear_change();
        }

        for (size_t index = 0; index < element->max_length(); index++)
        {
            if (zlibs::utils::misc::bit_read(change, index))
            {
                u8x8_DrawGlyph(&_display._u8x8,
                               element->column() + index,
                               Display::ROW_MAP[_display._resolution][element->row()],
                               text[index]);
            }
        }
    }

    _last_refresh_time = k_uptime_get_32();
}

void Display::Elements::set_retention_time(uint32_t retention_time)
{
    const zlibs::utils::misc::LockGuard lock(_mutex);
    _message_retention_time = retention_time;

    if (!_message_retention_time)
    {
        return;
    }

    for (auto* element : _elements)
    {
        if (element->use_retention() && !element->empty())
        {
            element->set_text("");
        }
    }
}

void Display::Elements::use_alternate_note(bool state)
{
    const zlibs::utils::misc::LockGuard lock(_mutex);

    _midi_updater.use_alternate_note(state);
}

void Display::Elements::set_preset(uint8_t preset)
{
    const zlibs::utils::misc::LockGuard lock(_mutex);

    _preset.set_text("P%d", preset);
}

void Display::Elements::MIDIUpdater::use_alternate_note(bool state)
{
    _use_alternate_note = state;
}

void Display::Elements::MIDIUpdater::update_midi_value(DisplayTextControl& element,
                                                       uint8_t             channel,
                                                       uint16_t            index,
                                                       uint16_t            value,
                                                       midi::MessageType   message)
{
    switch (message)
    {
    case midi::MessageType::NoteOff:
    case midi::MessageType::NoteOn:
    {
        if (!_use_alternate_note)
        {
            element.set_text("CH%d %d v%d", channel, index, value);
        }
        else
        {
            element.set_text("CH%d %s%d v%d",
                             channel,
                             Strings::note(midi::note_to_tonic(static_cast<int8_t>(index))),
                             midi::note_to_octave(static_cast<int8_t>(index)),
                             value);
        }
    }
    break;

    case midi::MessageType::ProgramChange:
    {
        element.set_text("CH%d %d", channel, index);
    }
    break;

    case midi::MessageType::ControlChange:
    case midi::MessageType::ControlChange14Bit:
    case midi::MessageType::Nrpn7Bit:
    case midi::MessageType::Nrpn14Bit:
    {
        element.set_text("CH%d %d %d", channel, index, value);
    }
    break;

    case midi::MessageType::MmcPlay:
    case midi::MessageType::MmcStop:
    case midi::MessageType::MmcRecordStart:
    case midi::MessageType::MmcRecordStop:
    case midi::MessageType::MmcPause:
    {
        element.set_text("CH%d", index);
    }
    break;

    case midi::MessageType::SysRealTimeClock:
    case midi::MessageType::SysRealTimeStart:
    case midi::MessageType::SysRealTimeContinue:
    case midi::MessageType::SysRealTimeStop:
    case midi::MessageType::SysRealTimeActiveSensing:
    case midi::MessageType::SysRealTimeSystemReset:
    case midi::MessageType::SysEx:
    default:
        break;
    }
}
