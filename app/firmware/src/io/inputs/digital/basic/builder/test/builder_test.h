/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/basic/instance/impl/basic_inputs.h"
#include "firmware/src/io/inputs/digital/basic/filter/test/filter_test.h"
#include "firmware/src/io/inputs/digital/basic/hwa/test/hwa_test.h"
#include "firmware/src/database/builder/test/builder_test.h"

namespace opendeck::firmware::io::inputs::digital::basic
{
    /**
     * @brief Test builder that wires the switch subsystem to test backends.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the switch test builder around the shared database instance.
         *
         * @param database Database administrator used for configuration access.
         */
        Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _filter, _database)
        {}

        /**
         * @brief Returns the constructed switch subsystem instance.
         *
         * @return Test-backed switch subsystem instance.
         */
        BasicInputs& instance()
        {
            return _instance;
        }

        Database    _database;
        HwaTest     _hwa;
        FilterTest  _filter;
        BasicInputs _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital::basic
