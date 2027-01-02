/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/impl/amplitude.h"
#include "firmware/src/io/microphone/instance/impl/deps.h"
#include "firmware/src/io/microphone/instance/impl/events.h"
#include "firmware/src/io/microphone/instance/impl/frequency.h"
#include "firmware/src/io/microphone/instance/impl/mapper.h"
#include "firmware/src/io/base.h"
#include "firmware/src/threads.h"

#include <atomic>

namespace opendeck::firmware::io::microphone
{
    /**
     * @brief Owns the capture worker for a single microphone.
     */
    class Microphone : public io::Base
    {
        public:
        /**
         * @brief Binds the subsystem to a microphone backend.
         *
         * @param hwa Backend that outlives the capture worker.
         * @param database Microphone preset settings and factory defaults.
         */
        Microphone(Hwa& hwa, Database& database);

        /** @brief Stops capture before releasing the worker storage. */
        ~Microphone() override;

        /**
         * @brief Configures the microphone and defers capture while I/O is frozen.
         *
         * @return `true` if configuration succeeded and the worker is running.
         *         The worker retries capture start failures asynchronously.
         */
        bool init() override;

        /** @brief Stops capture permanently for this instance. */
        void deinit() override;

        private:
        static constexpr uint16_t READ_TIMEOUT_MS = 50;
        static constexpr uint16_t RETRY_DELAY_MS  = 100;

        enum class State : uint8_t
        {
            Idle,
            Running,
            Stopped
        };

        struct DatabaseInfo
        {
            bool              amplitude_enabled           = false;
            bool              frequency_enabled           = false;
            bool              sound_detection_enabled     = false;
            bool              transient_detection_enabled = false;
            uint16_t          gain_db                     = 0;
            uint16_t          report_interval_ms          = DEFAULT_REPORT_INTERVAL_MS;
            Amplitude::Config amplitude                   = {};
            Events::Config    events                      = {};
        };

        Hwa&                      _hwa;
        Database&                 _database;
        struct k_sem              _capture_wakeup = {};
        Amplitude                 _amplitude;
        Frequency                 _frequency;
        Events                    _events;
        Mapper                    _mapper;
        std::optional<int64_t>    _last_amplitude_ms = {};
        std::optional<int64_t>    _last_frequency_ms = {};
        std::atomic<bool>         _refresh_requested = false;
        std::atomic<State>        _state             = State::Idle;
        threads::MicrophoneThread _thread;

        /**
         * @brief Reads the active preset for one capture block.
         *
         * @return Enabled outputs and analysis parameters.
         */
        DatabaseInfo read_database_info() const;

        /** @brief Serializes backend operations and restarts capture after a read failure. */
        void capture();

        /**
         * @brief Runs the enabled analyses on one PCM block.
         *
         * @param samples Borrowed mono samples to amplify in place.
         * @param info Settings for this block.
         */
        void process(std::span<int16_t> samples, const DatabaseInfo& info);

        /**
         * @brief Publishes changed levels at the configured interval and events immediately.
         *
         * @param info Enabled outputs and reporting interval.
         * @param amplitude Amplitude measurements for the current block.
         * @param frequency Band levels, or silence when gated.
         * @param events Sound state and any transient from this block.
         * @param now Current uptime in milliseconds.
         */
        void publish_result(const DatabaseInfo& info, const Amplitude::Result& amplitude, const Frequency::Result& frequency, const Events::Result& events, int64_t now);

        /** @brief Stops the worker before releasing the last PCM block and stopping the hardware. */
        void shutdown();

        /**
         * @brief Reads a microphone setting from the active preset.
         *
         * @param section Requested SysEx section.
         * @param index Setting index.
         * @param value Receives the stored value.
         *
         * @return SysEx status or no result for an unhandled section.
         */
        std::optional<uint8_t> sys_config_get(sys::Config::Section::Microphone section, size_t index, uint16_t& value);

        /**
         * @brief Validates and stores a microphone setting in the active preset.
         *
         * @param section Requested SysEx section.
         * @param index Setting index.
         * @param value New setting value.
         *
         * @return SysEx status or no result for an unhandled section.
         */
        std::optional<uint8_t> sys_config_set(sys::Config::Section::Microphone section, size_t index, uint16_t value);
    };
}    // namespace opendeck::firmware::io::microphone
