/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/analog/instance/stub/analog_stub.h"
#include "firmware/src/io/inputs/analog/filter/stub/filter_stub.h"
#include "firmware/src/io/inputs/analog/hwa/stub/hwa_stub.h"
#include "firmware/src/database/builder/builder.h"

namespace opendeck::firmware::io::inputs::analog
{
    /**
     * @brief Stub builder that wires the analog subsystem to no-op backends.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the analog stub builder around the shared database instance.
         *
         * @param database Database administrator used for configuration access.
         */
        explicit Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _filter, _database)
        {}

        /**
         * @brief Returns the constructed analog subsystem instance.
         *
         * @return Stub-backed analog subsystem instance.
         */
        Analog& instance()
        {
            return _instance;
        }

        private:
        HwaStub    _hwa;
        FilterStub _filter;
        Database   _database;
        Analog     _instance;
    };
}    // namespace opendeck::firmware::io::inputs::analog
