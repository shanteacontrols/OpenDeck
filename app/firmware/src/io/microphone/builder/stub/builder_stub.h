/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/database/instance/impl/database.h"

#include "firmware/src/io/microphone/instance/stub/microphone_stub.h"

namespace opendeck::firmware::io::microphone
{
    /**
     * @brief Builds the stub microphone subsystem.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the stub microphone builder.
         *
         * @param database Unused database handle kept for builder-interface consistency.
         */
        explicit Builder([[maybe_unused]] database::Admin& database)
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

        private:
        Microphone _instance;
    };
}    // namespace opendeck::firmware::io::microphone
