/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/strips/instance/impl/strips.h"
#include "firmware/src/io/outputs/strips/hwa/hw/hwa_hw.h"

namespace opendeck::firmware::io::outputs::strips
{
    /**
     * @brief Convenience builder that wires the hardware strip subsystem.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the strip builder.
         *
         * @param database Database administrator used for configuration access.
         */
        explicit Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _database)
        {}

        /**
         * @brief Returns the constructed strip subsystem instance.
         *
         * @return Hardware-backed strip subsystem instance.
         */
        Strips& instance()
        {
            return _instance;
        }

        private:
        Database _database;
        HwaHw    _hwa;
        Strips   _instance;
    };
}    // namespace opendeck::firmware::io::outputs::strips
