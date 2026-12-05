/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/encoders/instance/stub/encoders_stub.h"
#include "firmware/src/io/inputs/digital/encoders/filter/stub/filter_stub.h"
#include "firmware/src/io/inputs/digital/encoders/hwa/stub/hwa_stub.h"
#include "firmware/src/io/inputs/digital/basic/shared/deps.h"
#include "firmware/src/database/builder/builder.h"

namespace opendeck::firmware::io::inputs::digital::encoders
{
    /**
     * @brief Stub builder that wires the encoder subsystem to no-op backends.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the encoder stub builder.
         *
         * @param database Database administrator used for configuration access.
         */
        explicit Builder(database::Admin& database)
            : _database(database)
            , _instance(_hwa, _filter, _database)
        {}

        /**
         * @brief Constructs the encoder stub builder while accepting an unused switch HWA.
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
         * @return Stub-backed encoder subsystem instance.
         */
        Encoders& instance()
        {
            return _instance;
        }

        private:
        HwaStub    _hwa;
        FilterStub _filter;
        Database   _database;
        Encoders   _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital::encoders
