/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/basic/instance/stub/basic_inputs_stub.h"
#include "firmware/src/io/inputs/digital/basic/filter/stub/filter_stub.h"
#include "firmware/src/io/inputs/digital/basic/hwa/stub/hwa_stub.h"
#include "firmware/src/database/builder/builder.h"

namespace opendeck::firmware::io::inputs::digital::basic
{
    /**
     * @brief Stub builder that wires the switch subsystem to no-op backends.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the switch stub builder around the shared database instance.
         *
         * @param database Database administrator used for configuration access.
         */
        explicit Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _filter, _database)
        {}

        /**
         * @brief Returns the constructed switch subsystem instance.
         *
         * @return Stub-backed switch subsystem instance.
         */
        BasicInputs& instance()
        {
            return _instance;
        }

        private:
        HwaStub     _hwa;
        FilterTest  _filter;
        Database    _database;
        BasicInputs _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital::basic
