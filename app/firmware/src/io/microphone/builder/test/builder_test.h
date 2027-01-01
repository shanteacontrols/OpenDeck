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
        /**
         * @brief Connects the microphone to its test backend and preset settings.
         *
         * @param database Database administrator used for configuration access.
         */
        explicit Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _database)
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

        Database _database;
        HwaTest  _hwa;

        private:
        Microphone _instance;
    };
}    // namespace opendeck::firmware::io::microphone
