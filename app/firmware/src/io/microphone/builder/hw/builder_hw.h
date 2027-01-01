/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/impl/microphone.h"
#include "firmware/src/io/microphone/hwa/hw/hwa_hw.h"

namespace opendeck::firmware::io::microphone
{
    /**
     * @brief Builds the hardware microphone subsystem.
     */
    class Builder
    {
        public:
        /**
         * @brief Connects the microphone to its hardware backend and preset settings.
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

        private:
        Database   _database;
        HwaHw      _hwa;
        Microphone _instance;
    };
}    // namespace opendeck::firmware::io::microphone
