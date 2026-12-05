/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/instance/impl/digital.h"
#include "firmware/src/io/inputs/digital/instance/impl/frame_store.h"
#include "firmware/src/io/inputs/digital/drivers/driver.h"
#include "firmware/src/io/inputs/digital/hwa/hw/hwa_hw.h"
#include "firmware/src/io/inputs/digital/basic/instance/impl/basic_inputs.h"
#include "firmware/src/io/inputs/digital/basic/filter/hw/filter_hw.h"
#include "firmware/src/io/inputs/digital/basic/hwa/hw/hwa_hw.h"
#include "firmware/src/io/inputs/digital/encoders/instance/impl/encoders.h"
#include "firmware/src/io/inputs/digital/encoders/filter/hw/filter_hw.h"
#include "firmware/src/io/inputs/digital/encoders/hwa/hw/hwa_hw.h"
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
            : _basic_database(database)
            , _encoders_database(database)
            , _hwa(_driver)
            , _frame_store(_hwa)
            , _basic_hwa(_frame_store)
            , _basic_inputs(_basic_hwa, _basic_filter, _basic_database)
            , _encoders_hwa(_frame_store)
            , _encoders(_encoders_hwa, _encoders_filter, _encoders_database)
            , _instance(_hwa, _frame_store, _basic_inputs, _encoders)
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
        basic::Database    _basic_database;
        encoders::Database _encoders_database;
        drivers::Driver    _driver;
        HwaHw              _hwa;
        FrameStore         _frame_store;
        basic::HwaHw       _basic_hwa;
        basic::FilterHw    _basic_filter;
        basic::BasicInputs _basic_inputs;
        encoders::HwaHw    _encoders_hwa;
        encoders::FilterHw _encoders_filter;
        encoders::Encoders _encoders;
        Digital            _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital
