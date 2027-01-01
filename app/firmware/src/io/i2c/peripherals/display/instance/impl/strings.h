/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/midi/shared/common.h"

namespace opendeck::firmware::io::i2c::display
{
    /**
     * @brief Collection of string constants used by the display subsystem.
     */
    class Strings
    {
        public:
        Strings() = default;

        /**
         * @brief String table used by the display subsystem for board labels, activity indicators,
         * note names, and human-readable MIDI event names.
         */
        static constexpr auto TARGET_NAME_STRING = CONFIG_BOARD;

        /** @brief Label for incoming MIDI events. */
        static constexpr auto IN_EVENT_STRING = "<";

        /** @brief Label for outgoing MIDI events. */
        static constexpr auto OUT_EVENT_STRING = ">";

        /** @brief Display label for the pitch class C. */
        static constexpr auto NOTE_C_STRING = "C";

        /** @brief Display label for the pitch class C sharp. */
        static constexpr auto NOTE_C_SHARP_STRING = "C#";

        /** @brief Display label for the pitch class D. */
        static constexpr auto NOTE_D_STRING = "D";

        /** @brief Display label for the pitch class D sharp. */
        static constexpr auto NOTE_D_SHARP_STRING = "D#";

        /** @brief Display label for the pitch class E. */
        static constexpr auto NOTE_E_STRING = "E";

        /** @brief Display label for the pitch class F. */
        static constexpr auto NOTE_F_STRING = "F";

        /** @brief Display label for the pitch class F sharp. */
        static constexpr auto NOTE_F_SHARP_STRING = "F#";

        /** @brief Display label for the pitch class G. */
        static constexpr auto NOTE_G_STRING = "G";

        /** @brief Display label for the pitch class G sharp. */
        static constexpr auto NOTE_G_SHARP_STRING = "G#";

        /** @brief Display label for the pitch class A. */
        static constexpr auto NOTE_A_STRING = "A";

        /** @brief Display label for the pitch class A sharp. */
        static constexpr auto NOTE_A_SHARP_STRING = "A#";

        /** @brief Display label for the pitch class B. */
        static constexpr auto NOTE_B_STRIG = "B";

        /** @brief Display label for note off. */
        static constexpr auto EVENT_NOTE_OFF_STRING = "Note Off";

        /** @brief Display label for note on. */
        static constexpr auto EVENT_NOTE_ON_STRING = "Note On";

        /** @brief Display label for control change. */
        static constexpr auto EVENT_CC_STRING = "CC";

        /** @brief Display label for program change. */
        static constexpr auto EVENT_PC_STRING = "PC";

        /** @brief Display label for channel pressure. */
        static constexpr auto EVENT_CH_AT_STRING = "CH AT";

        /** @brief Display label for polyphonic aftertouch. */
        static constexpr auto EVENT_AT_STRING = "AT";

        /** @brief Display label for pitch bend. */
        static constexpr auto EVENT_PB_STRING = "Pitch Bend";

        /** @brief Display label for SysEx configuration. */
        static constexpr auto EVENT_SYS_EX_CONFIG_STRING = "SysEx Conf";

        /** @brief Display label for timing clock. */
        static constexpr auto EVENT_RT_CLOCK_STRING = "RT Clock";

        /** @brief Display label for transport start. */
        static constexpr auto EVENT_RT_START_STRING = "RT Start";

        /** @brief Display label for transport continue. */
        static constexpr auto EVENT_RT_CONTINUE_STRING = "RT Continue";

        /** @brief Display label for transport stop. */
        static constexpr auto EVENT_RT_STOP_STRING = "RT Stop";

        /** @brief Display label for active sensing. */
        static constexpr auto EVENT_RT_ASENS_STRING = "RT ASens";

        /** @brief Display label for system reset. */
        static constexpr auto EVENT_RT_SYSRST_STRING = "RT SysRst";

        /** @brief Display label for MMC play. */
        static constexpr auto EVENT_MMC_PLAY_STRING = "MMC Play";

        /** @brief Display label for MMC stop. */
        static constexpr auto EVENT_MMC_STOP_STRING = "MMC Stop";

        /** @brief Display label for MMC pause. */
        static constexpr auto EVENT_MMC_PAUSE_STRING = "MMC Pause";

        /** @brief Display label for MMC record start. */
        static constexpr auto EVENT_MMC_RECORD_ON_STRING = "MMC Rec On";

        /** @brief Display label for MMC record stop. */
        static constexpr auto EVENT_MMC_RECORD_OFF_STRING = "MMC Rec Off";

        /** @brief Display label for non-registered parameter changes. */
        static constexpr auto EVENT_NRPN_STRING = "NRPN";

        /** @brief Display label for unrecognized events. */
        static constexpr auto EVENT_INVALID_STRING = "";

        /**
         * @brief Returns the display label for one MIDI message type.
         *
         * @param message MIDI message type to stringify.
         *
         * @return Display string matching the message type.
         */
        static constexpr const char* midi_message(protocol::midi::MessageType message)
        {
            switch (message)
            {
            case protocol::midi::MessageType::NoteOff:
                return EVENT_NOTE_OFF_STRING;

            case protocol::midi::MessageType::NoteOn:
                return EVENT_NOTE_ON_STRING;

            case protocol::midi::MessageType::ControlChange:
            case protocol::midi::MessageType::ControlChange14Bit:
                return EVENT_CC_STRING;

            case protocol::midi::MessageType::ProgramChange:
                return EVENT_PC_STRING;

            case protocol::midi::MessageType::AfterTouchChannel:
                return EVENT_CH_AT_STRING;

            case protocol::midi::MessageType::AfterTouchPoly:
                return EVENT_AT_STRING;

            case protocol::midi::MessageType::PitchBend:
                return EVENT_PB_STRING;

            case protocol::midi::MessageType::SysEx:
                return EVENT_SYS_EX_CONFIG_STRING;

            case protocol::midi::MessageType::SysRealTimeClock:
                return EVENT_RT_CLOCK_STRING;

            case protocol::midi::MessageType::SysRealTimeStart:
                return EVENT_RT_START_STRING;

            case protocol::midi::MessageType::SysRealTimeContinue:
                return EVENT_RT_CONTINUE_STRING;

            case protocol::midi::MessageType::SysRealTimeStop:
                return EVENT_RT_STOP_STRING;

            case protocol::midi::MessageType::SysRealTimeActiveSensing:
                return EVENT_RT_ASENS_STRING;

            case protocol::midi::MessageType::SysRealTimeSystemReset:
                return EVENT_RT_SYSRST_STRING;

            case protocol::midi::MessageType::MmcPlay:
                return EVENT_MMC_PLAY_STRING;

            case protocol::midi::MessageType::MmcStop:
                return EVENT_MMC_STOP_STRING;

            case protocol::midi::MessageType::MmcPause:
                return EVENT_MMC_PAUSE_STRING;

            case protocol::midi::MessageType::MmcRecordStart:
                return EVENT_MMC_RECORD_ON_STRING;

            case protocol::midi::MessageType::MmcRecordStop:
                return EVENT_MMC_RECORD_OFF_STRING;

            case protocol::midi::MessageType::Nrpn7Bit:
            case protocol::midi::MessageType::Nrpn14Bit:
                return EVENT_NRPN_STRING;

            default:
                return EVENT_INVALID_STRING;
            }
        }

        /**
         * @brief Returns the display label for one note tonic.
         *
         * @param note Note tonic to stringify.
         *
         * @return Display string matching the note tonic.
         */
        static constexpr const char* note(protocol::midi::Note note)
        {
            return NOTE_NAME_ARRAY[static_cast<uint8_t>(note)];
        }

        private:
        static constexpr const char* NOTE_NAME_ARRAY[] = {
            NOTE_C_STRING,
            NOTE_C_SHARP_STRING,
            NOTE_D_STRING,
            NOTE_D_SHARP_STRING,
            NOTE_E_STRING,
            NOTE_F_STRING,
            NOTE_F_SHARP_STRING,
            NOTE_G_STRING,
            NOTE_G_SHARP_STRING,
            NOTE_A_STRING,
            NOTE_A_SHARP_STRING,
            NOTE_B_STRIG
        };
    };
}    // namespace opendeck::firmware::io::i2c::display
