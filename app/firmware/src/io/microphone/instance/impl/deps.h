/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/database/instance/impl/database.h"

#include <cstdint>
#include <span>

namespace opendeck::firmware::io::microphone
{
    /** @brief Database view restricted to the microphone preset block. */
    using Database = database::User<database::Config::Section::Microphone>;

    /**
     * @brief Captures signed 16-bit mono PCM for a single reader.
     *
     * Complete init() before starting capture. Calls may run on different threads
     * but must never overlap. Use a single reader and call start() before reading.
     * After a successful stop(), call start() to resume capture.
     */
    class Hwa
    {
        public:
        /** @brief Outcome of a single attempt to acquire a PCM block. */
        enum class ReadStatus : uint8_t
        {
            Ok,         ///< A complete block is available.
            Timeout,    ///< No block arrived within the requested wait time.
            Error       ///< Capture is inactive or the backend failed to provide valid PCM.
        };

        /**
         * @brief Result of a read, with a borrowed view into the backend's buffer.
         *
         * Copying this result does not extend the lifetime of the samples.
         */
        struct ReadResult
        {
            ReadStatus         status  = ReadStatus::Error;    ///< Outcome of the read.
            std::span<int16_t> samples = {};                   ///< Empty unless the status is ReadStatus::Ok.
        };

        virtual ~Hwa() = default;

        /**
         * @brief Configures the microphone for capture.
         *
         * @return `true` if the microphone is ready to start.
         */
        virtual bool init() = 0;

        /**
         * @brief Starts capture on a configured microphone.
         *
         * @return `true` if capture is running.
         */
        virtual bool start() = 0;

        /**
         * @brief Invalidates any borrowed samples and requests capture to stop.
         *
         * @return `true` if capture was already stopped or the backend accepted the request.
         */
        virtual bool stop() = 0;

        /**
         * @brief Reports the nominal PCM sample rate.
         *
         * @return Samples per second, or zero when no microphone is available.
         */
        virtual uint32_t sample_rate() const = 0;

        /**
         * @brief Borrows the next complete block of PCM samples.
         *
         * The reader may modify the samples in place.
         * The view expires on the next call to read() or stop(), even if that call
         * fails, or when the microphone is destroyed. Copy samples before then if
         * they need to outlive the view.
         *
         * @param timeout_ms Maximum wait for data in milliseconds. Use zero to poll.
         *
         * @return A block on success, or an empty view with a timeout or error status.
         */
        virtual ReadResult read(uint16_t timeout_ms) = 0;
    };
}    // namespace opendeck::firmware::io::microphone
