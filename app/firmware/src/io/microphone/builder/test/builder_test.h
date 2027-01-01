/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/impl/microphone.h"
#include "firmware/src/io/microphone/hwa/test/hwa_test.h"

namespace opendeck::firmware::io::microphone
{
    /**
     * @brief Builds the test microphone subsystem.
     */
    class Builder
    {
        public:
        /** @brief Connects the microphone to its test backend. */
        Builder()
            : _instance(_hwa)
        {}

        /**
         * @brief Provides access to the microphone subsystem.
         *
         * @return Microphone instance owned by this builder.
         */
        Microphone& instance()
        {
            return _instance;
        }

        HwaTest _hwa;

        private:
        Microphone _instance;
    };
}    // namespace opendeck::firmware::io::microphone
