/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/strips/instance/impl/strips.h"
#include "firmware/src/io/outputs/strips/hwa/test/hwa_test.h"

namespace opendeck::firmware::io::outputs::strips
{
    /**
     * @brief Test builder that wires the strip subsystem to a mock backend.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the strip test builder.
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
         * @return Test-backed strip subsystem instance.
         */
        Strips& instance()
        {
            return _instance;
        }

        Database _database;
        HwaTest  _hwa;
        Strips   _instance;
    };
}    // namespace opendeck::firmware::io::outputs::strips
