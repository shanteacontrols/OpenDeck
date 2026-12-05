/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/digital/basic/instance/stub/basic_outputs_stub.h"
#include "firmware/src/io/outputs/digital/basic/hwa/stub/hwa_stub.h"
#include "firmware/src/database/builder/builder.h"

namespace opendeck::firmware::io::outputs::digital::basic
{
    /**
     * @brief Stub builder that wires the output subsystem to a no-op backend.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the output stub builder around the shared database instance.
         *
         * @param database Database administrator used for configuration access.
         */
        explicit Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _database)
        {}

        /**
         * @brief Returns the constructed output subsystem instance.
         *
         * @return Stub-backed output subsystem instance.
         */
        BasicOutputs& instance()
        {
            return _instance;
        }

        private:
        HwaStub      _hwa;
        Database     _database;
        BasicOutputs _instance;
    };
}    // namespace opendeck::firmware::io::outputs::digital::basic
