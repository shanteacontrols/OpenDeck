/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/basic/instance/impl/basic_inputs.h"
#include "firmware/src/io/inputs/digital/basic/filter/hw/filter_hw.h"
#include "firmware/src/io/inputs/digital/basic/hwa/hw/hwa_hw.h"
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
         * @brief Constructs the switch builder around the shared digital frame store.
         *
         * @param database Database administrator used for configuration access.
         * @param frame_store Scan frames used to read switch state.
         */
        Builder(database::Admin& database, FrameStore& frame_store)
            : _database(database)
            , _hwa(frame_store)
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

        private:
        Database    _database;
        HwaHw       _hwa;
        FilterHw    _filter;
        BasicInputs _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital::basic
