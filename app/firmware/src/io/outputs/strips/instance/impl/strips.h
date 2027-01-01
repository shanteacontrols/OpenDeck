/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/base.h"
#include "firmware/src/io/outputs/strips/instance/impl/deps.h"
#include "firmware/src/system/shared/config.h"

#include "firmware/src/io/outputs/shared/midi_matcher.h"
#include "firmware/src/io/outputs/shared/midi_pulse_clock.h"
#include "zlibs/utils/misc/mutex.h"

#include <zephyr/drivers/led_strip.h>

#include <array>
#include <optional>

namespace opendeck::firmware::io::outputs::strips
{
    /**
     * @brief Top-level subsystem for addressable LED strips.
     */
    class Strips : public io::Base
    {
        public:
        /**
         * @brief Constructs the strip subsystem.
         *
         * @param hwa Hardware backend used to initialize the strip and write RGB or RGBW frames.
         * @param database Database view used by the strip subsystem.
         */
        Strips(Hwa& hwa, Database& database);

        /**
         * @brief Clears the strip, runs any startup animation, and displays the active preset.
         *
         * @return `false` if the backend is unavailable or the initial frame write fails, otherwise `true`.
         */
        bool init() override;

        /**
         * @brief Turns off the active pixels and stops processing pixel updates.
         */
        void deinit() override;

        /**
         * @brief Returns the number of active pixels that can report their state over OSC.
         *
         * @return Number of strip components available for a state refresh.
         */
        size_t refreshable_components() const override;

        /**
         * @brief Publishes the RGB color and visible brightness of each active pixel in the range.
         *
         * @param start_index First pixel index to refresh.
         * @param count Number of pixels to refresh.
         */
        void force_refresh(size_t start_index, size_t count) override;

        private:
        struct Pixel
        {
            led_rgb    color       = {};
            uint8_t    level       = 0;
            PulseSpeed pulse_speed = PulseSpeed::NoPulse;
            bool       visible     = true;
        };

        Hwa&                                                            _hwa;
        Database&                                                       _database;
        mutable zlibs::utils::misc::Mutex                               _state_mutex;
        std::array<Pixel, CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH>       _pixels = {};
        std::array<uint8_t, CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH * 4> _frame  = {};
        size_t                                                          _length = 0;
        PixelFormat                                                     _format = PixelFormat::Grb;
        MidiPulseClock                                                  _midi_pulse_clock;
        bool                                                            _pulse_with_midi_clock = false;

        /**
         * @brief Applies channel messages and incoming MIDI Clock or Start to the active pixels.
         *
         * @param message Decoded MIDI message.
         * @param direction `In` selects MIDI input bindings. `Out` selects local control bindings.
         */
        void handle_midi(const protocol::midi::Message& message, signaling::SignalDirection direction);

        /**
         * @brief Updates pixels assigned to a pulse rate whose phase changed and writes one frame if needed.
         *
         * @param changes New visibility for each rate that changed phase.
         */
        void apply_pulse_changes(const MidiPulseClock::Changes& changes);

        /**
         * @brief Restores static and preset indicators and clears other pixels in the specified range.
         *
         * @param first First pixel to restore.
         * @param end One past the last pixel to restore.
         */
        void restore_pixels(size_t first, size_t end);

        /**
         * @brief Returns the MIDI program offset when enabled in the strip settings.
         *
         * @return The current offset, or an empty value if disabled.
         */
        std::optional<uint8_t> program_offset();

        /**
         * @brief Loads the preset's chain length, pixel format, and MIDI clock setting, then displays its indicators.
         *
         * The strip is cleared at startup and when loading a different chain length or pixel format.
         *
         * @param startup Whether this is startup, when the configured animation can run.
         *
         * @return `false` if the strip write fails, otherwise `true`.
         */
        bool load_preset(bool startup);

        /**
         * @brief Resets live pixel state and sends an all-off frame of MaxChainLength pixels.
         *
         * @return `true` if the strip was cleared successfully.
         */
        bool clear_strip();

        /**
         * @brief Writes the stored pixel colors and visible brightness using the active pixel format.
         *
         * @param length Number of pixels requested for this transfer.
         *
         * @return `true` if the frame was written or no pixels needed updating, otherwise `false`.
         */
        bool write_frame(size_t length);

        /**
         * @brief Writes a frame using the supplied pixel format.
         *
         * For RGBW formats, the smallest brightness-scaled RGB value goes to the white channel
         * and is subtracted from red, green, and blue.
         *
         * @param length Number of pixels to write, starting at pixel zero.
         * @param format Channel order to use for this transfer.
         *
         * @return `true` if the write succeeds or length is zero, otherwise `false`.
         */
        bool write_frame(size_t length, PixelFormat format);

        /**
         * @brief Reads a strip setting or the current test color of a pixel.
         *
         * @param section Strip configuration section.
         * @param index Parameter index within the section.
         * @param value Receives the requested setting or palette color.
         *
         * @return SysEx status code for the request.
         */
        std::optional<uint8_t> sys_config_get(sys::Config::Section::Strips section, size_t index, uint16_t& value);

        /**
         * @brief Updates a strip setting or applies a test color to an active pixel.
         *
         * @param section Strip configuration section.
         * @param index Parameter index within the section.
         * @param value Setting value or palette color to apply.
         *
         * @return SysEx status code for the request.
         */
        std::optional<uint8_t> sys_config_set(sys::Config::Section::Strips section, size_t index, uint16_t value);
    };
}    // namespace opendeck::firmware::io::outputs::strips
