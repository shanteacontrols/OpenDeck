/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/digital/basic/instance/impl/basic_outputs.h"
#include "firmware/src/io/outputs/digital/basic/hwa/test/hwa_test.h"
#include "firmware/src/database/builder/test/builder_test.h"

namespace opendeck::firmware::io::outputs::digital::basic
{
    /**
     * @brief Test builder that wires the output subsystem to a test backend.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the output test builder around the shared database instance.
         *
         * @param database Database administrator used for configuration access.
         */
        Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _database)
        {}

        /**
         * @brief Returns the constructed output subsystem instance.
         *
         * @return Test-backed output subsystem instance.
         */
        BasicOutputs& instance()
        {
            return _instance;
        }

        HwaTest      _hwa;
        Database     _database;
        BasicOutputs _instance;
    };
}    // namespace opendeck::firmware::io::outputs::digital::basic
