/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/shared/midi_pulse_clock.h"
#include "firmware/src/io/outputs/digital/basic/instance/impl/mapper.h"
#include "firmware/src/io/outputs/digital/basic/instance/impl/deps.h"
#include "firmware/src/database/instance/impl/database.h"
#include "firmware/src/io/shared/common.h"
#include "firmware/src/system/shared/config.h"
#include "firmware/src/io/base.h"

#include "zlibs/utils/misc/mutex.h"

#include <array>
#include <optional>

namespace opendeck::firmware::io::outputs::digital::basic
{
    /**
     * @brief Manages output levels and MIDI-clock pulsing.
     */
    class BasicOutputs : public io::Base
    {
        public:
        /**
         * @brief Constructs an output controller bound to hardware and database services.
         *
         * @param hwa Hardware abstraction used to update outputs.
         * @param database Database interface used to read output configuration.
         */
        BasicOutputs(Hwa& hwa, Database& database);

        /**
         * @brief Initializes the basic output subsystem.
         *
         * @return `true` if initialization completed successfully, otherwise `false`.
         */
        bool init() override;

        /**
         * @brief Stops output pulse processing.
         */
        void deinit() override;

        /**
         * @brief Returns the number of logical outputs that can report their level over OSC.
         *
         * @return Number of logical outputs available for a state refresh.
         */
        size_t refreshable_components() const override;

        /**
         * @brief Reports the visible levels of the requested logical outputs over OSC.
         *
         * @param start_index First output index to refresh.
         * @param count Number of output indices to refresh.
         */
        void force_refresh(size_t start_index, size_t count) override;

        /**
         * @brief Returns the configured pulse speed for the specified output.
         *
         * @param index output index to query.
         *
         * @return Pulse speed assigned to the output.
         */
        PulseSpeed pulse_speed(size_t index);

        /**
         * @brief Turns all outputs off.
         */
        void set_all_off();

        private:
        struct OutputState
        {
            uint8_t    level       = OUTPUT_LEVEL_MIN;
            PulseSpeed pulse_speed = PulseSpeed::NoPulse;
            bool       visible     = false;

            /**
             * @brief Returns the output level in percent for the current pulse phase.
             *
             * @return Configured level when visible, otherwise the minimum output level.
             */
            uint8_t visible_level() const
            {
                return visible ? level : OUTPUT_LEVEL_MIN;
            }
        };

        static constexpr size_t STORAGE_SIZE = Collection::size() ? Collection::size() : 1;

        Hwa&                      _hwa;
        Database&                 _database;
        Mapper                    _mapper;
        zlibs::utils::misc::Mutex _state_mutex;

        std::array<OutputState, STORAGE_SIZE> _outputs = {};
        MidiPulseClock                        _midi_pulse_clock;
        bool                                  _pulse_with_midi_clock = false;

        /**
         * @brief Turns every output fully on.
         */
        void set_all_on();

        /**
         * @brief Forces every output into a non-pulsing on state.
         */
        void set_all_static_on();

        /**
         * @brief Applies the pulse setting when configuration or the active preset changes.
         *
         * @param enabled `true` to synchronize output pulses with MIDI clock ticks.
         */
        void set_pulse_with_midi_clock(bool enabled);

        /**
         * Resets the local count of incoming MIDI Clock ticks for each pulse rate.
         * Pulsing outputs begin in the lit phase. Any that were dark return to their stored brightness.
         */
        void reset_pulse();

        /**
         * @brief Writes the new phase to outputs assigned to each rate that toggled.
         *
         * @param changes Pending pulse updates for the logical outputs.
         */
        void apply_pulse_changes(const MidiPulseClock::Changes& changes);

        /**
         * @brief Plays the startup output animation.
         */
        void start_up_animation();

        /**
         * @brief Applies mapped output actions.
         *
         * @param result Mapped output actions to apply.
         */
        void apply_mapper_result(const Mapper::Result& result);

        /**
         * @brief Applies one mapped output action.
         *
         * @param index output index to update.
         * @param action Mapped action to apply.
         */
        void apply_mapper_action(size_t index, const Mapper::Action& action);

        /**
         * @brief Sets the logical level for one output.
         *
         * Updates cached state, then writes the level.
         *
         * @param index output index to update.
         * @param level Logical level percentage to store and write.
         */
        void set_level(size_t index, uint8_t level);

        /**
         * @brief Writes an effective level for one output.
         *
         * @param index Output index to update.
         */
        void write_level(size_t index);

        /**
         * @brief Serves SysEx configuration reads for the basic output block.
         *
         * @param section output configuration section being read.
         * @param index Parameter index within the section.
         * @param value Output storage for the returned value.
         *
         * @return Status code for handled requests, otherwise `std::nullopt`.
         */
        std::optional<uint8_t> sys_config_get(sys::Config::Section::BasicOutputs section, size_t index, uint16_t& value);

        /**
         * @brief Serves SysEx configuration writes for the basic output block.
         *
         * @param section output configuration section being written.
         * @param index Parameter index within the section.
         * @param value Value to store.
         *
         * @return Status code for handled requests, otherwise `std::nullopt`.
         */
        std::optional<uint8_t> sys_config_set(sys::Config::Section::BasicOutputs section, size_t index, uint16_t value);
    };
}    // namespace opendeck::firmware::io::outputs::digital::basic
