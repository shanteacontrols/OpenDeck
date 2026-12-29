/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/instance/impl/digital.h"
#include "firmware/src/io/inputs/digital/instance/impl/frame_store.h"
#include "firmware/src/io/inputs/digital/drivers/driver.h"
#include "firmware/src/io/inputs/digital/hwa/hw/hwa_hw.h"
#include "firmware/src/io/inputs/digital/basic/builder/builder.h"
#include "firmware/src/io/inputs/digital/encoders/builder/builder.h"
#include "firmware/src/database/builder/builder.h"

namespace opendeck::firmware::io::inputs::digital
{
    /**
     * @brief Convenience builder that wires the hardware digital subsystem.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the digital builder around the shared database instance.
         *
         * @param database Database administrator used for configuration access.
         */
        explicit Builder(database::Admin& database)
            : _hwa(_driver)
            , _frame_store(_hwa)
            , _basic_inputs(database, _frame_store)
            , _encoders(database, _frame_store)
            , _instance(_hwa, _frame_store, _basic_inputs.instance(), _encoders.instance())
        {}

        /**
         * @brief Returns the constructed digital subsystem instance.
         *
         * @return Hardware-backed digital subsystem instance.
         */
        Digital& instance()
        {
            return _instance;
        }

        private:
        drivers::Driver   _driver;
        HwaHw             _hwa;
        FrameStore        _frame_store;
        basic::Builder    _basic_inputs;
        encoders::Builder _encoders;
        Digital           _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital
