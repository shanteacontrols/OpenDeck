/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/basic/instance/impl/basic_inputs.h"
#include "firmware/src/io/inputs/digital/basic/filter/hw/filter_hw.h"
#include "firmware/src/io/inputs/digital/basic/hwa/hw/hwa_hw.h"
#include "firmware/src/io/inputs/digital/drivers/driver.h"
#include "firmware/src/database/builder/builder.h"

namespace opendeck::firmware::io::inputs::digital::basic
{
    /**
     * @brief Convenience builder that wires the hardware switch subsystem.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the switch builder around the shared database instance.
         *
         * @param database Database administrator used for configuration access.
         */
        Builder(database::Admin& database)
            : _database(database)
            , _hwa(_driver)
            , _instance(_hwa, _filter, _database)
        {}

        /**
         * @brief Returns the constructed switch subsystem instance.
         *
         * @return Hardware-backed switch subsystem instance.
         */
        BasicInputs& instance()
        {
            return _instance;
        }

        /**
         * @brief Returns the switch hardware backend used by the builder.
         *
         * @return Switch HWA instance.
         */
        Hwa& hwa()
        {
            return _hwa;
        }

        private:
        Database    _database;
        Driver      _driver;
        HwaHw       _hwa;
        FilterHw    _filter;
        BasicInputs _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital::basic
