/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/encoders/instance/impl/encoders.h"
#include "firmware/src/io/inputs/digital/encoders/filter/test/filter_test.h"
#include "firmware/src/io/inputs/digital/encoders/hwa/test/hwa_test.h"
#include "firmware/src/io/inputs/digital/basic/shared/deps.h"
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
         * @brief Constructs the encoder test builder while accepting an unused switch HWA.
         *
         * @param database Database administrator used for configuration access.
         * @param switches_hwa Unused switch HWA kept for builder-interface compatibility.
         */
        Builder(database::Admin&                                  database,
                [[maybe_unused]] io::inputs::digital::basic::Hwa& switches_hwa)
            : Builder(database)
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
