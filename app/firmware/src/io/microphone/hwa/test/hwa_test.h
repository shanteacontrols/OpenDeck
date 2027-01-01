/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/impl/deps.h"

#include <gmock/gmock.h>

namespace opendeck::firmware::io::microphone
{
    /** @brief Mocks microphone calls for tests of PCM consumers. */
    class HwaTest final : public Hwa
    {
        public:
        /**
         * @brief Mocks microphone configuration.
         *
         * @return The configured initialization result.
         */
        MOCK_METHOD(bool, init, (), (override));

        /**
         * @brief Mocks the start of capture.
         *
         * @return The configured start result.
         */
        MOCK_METHOD(bool, start, (), (override));

        /**
         * @brief Mocks the stop request.
         *
         * @return The configured stop result.
         */
        MOCK_METHOD(bool, stop, (), (override));

        /**
         * @brief Supplies the sample rate used by the consumer.
         *
         * @return The simulated PCM rate in samples per second.
         */
        MOCK_METHOD(uint32_t, sample_rate, (), (const, override));

        /**
         * @brief Mocks a timed read. The test owns the backing sample storage.
         *
         * @return The programmed status and sample view.
         */
        MOCK_METHOD(ReadResult, read, (uint16_t), (override));
    };
}    // namespace opendeck::firmware::io::microphone
