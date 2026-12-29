/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/encoders/instance/impl/encoders.h"
#include "firmware/src/io/inputs/digital/encoders/filter/test/filter_test.h"
#include "firmware/src/io/inputs/digital/encoders/hwa/test/hwa_test.h"
#include "firmware/src/database/builder/test/builder_test.h"

namespace opendeck::firmware::io::inputs::digital::encoders
{
    /**
     * @brief Test builder that wires the encoder subsystem to test backends.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the encoder test builder.
         *
         * @param database Database administrator used for configuration access.
         */
        Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _filter, _database)
        {}

        /**
         * @brief Returns the constructed encoder subsystem instance.
         *
         * @return Test-backed encoder subsystem instance.
         */
        Encoders& instance()
        {
            return _instance;
        }

        HwaTest    _hwa;
        FilterTest _filter;
        Database   _database;
        Encoders   _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital::encoders
