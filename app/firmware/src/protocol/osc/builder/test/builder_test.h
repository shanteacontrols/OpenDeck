/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/osc/instance/impl/osc.h"
#include "firmware/src/protocol/osc/hwa/test/hwa_test.h"
#include "firmware/src/database/builder/builder.h"

namespace opendeck::firmware::protocol::osc
{
    /**
     * @brief Test builder that wires OSC to a test backend.
     */
    class Builder
    {
        public:
        /** @brief Builds an OSC test instance with its own database. */
        Builder()
            : _database(_default_database_builder.instance())
            , _instance(_hwa, _database)
        {}

        /**
         * @brief Constructs the OSC test builder with the same signature as the hardware builder.
         *
         * @param database Database that supplies the component settings.
         */
        explicit Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _database)
        {}

        /**
         * @brief Returns the constructed OSC test backend.
         *
         * @return Test-backed OSC protocol instance.
         */
        Osc& instance()
        {
            return _instance;
        }

        database::Builder _default_database_builder;
        HwaTest           _hwa;
        Database          _database;
        Osc               _instance;
    };
}    // namespace opendeck::firmware::protocol::osc
