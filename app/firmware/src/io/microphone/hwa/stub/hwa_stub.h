/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/impl/deps.h"

namespace opendeck::firmware::io::microphone
{
    /** @brief Represents a target without a microphone. */
    class HwaStub final : public Hwa
    {
        public:
        /**
         * @brief Reports that no microphone can be configured.
         *
         * @return Always `false`.
         */
        bool init() override
        {
            return false;
        }

        /**
         * @brief Declines the capture request.
         *
         * @return Always `false`.
         */
        bool start() override
        {
            return false;
        }

        /**
         * @brief Leaves the stub idle.
         *
         * @return Always `true` because no stream is active.
         */
        bool stop() override
        {
            return true;
        }

        /**
         * @brief Reports the absence of a PCM stream.
         *
         * @return Always zero.
         */
        uint32_t sample_rate() const override
        {
            return 0;
        }

        /**
         * @brief Ignores the timeout and immediately reports unavailable capture.
         *
         * @return ReadStatus::Error with an empty sample view.
         */
        ReadResult read(uint16_t) override
        {
            return { ReadStatus::Error, {} };
        }
    };
}    // namespace opendeck::firmware::io::microphone
