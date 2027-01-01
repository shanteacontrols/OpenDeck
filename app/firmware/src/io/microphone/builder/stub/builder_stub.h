/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/stub/microphone_stub.h"

namespace opendeck::firmware::io::microphone
{
    /**
     * @brief Builds the stub microphone subsystem.
     */
    class Builder
    {
        public:
        Builder() = default;

        /**
         * @brief Provides access to the microphone subsystem.
         *
         * @return Microphone instance owned by this builder.
         */
        Microphone& instance()
        {
            return _instance;
        }

        private:
        Microphone _instance;
    };
}    // namespace opendeck::firmware::io::microphone
