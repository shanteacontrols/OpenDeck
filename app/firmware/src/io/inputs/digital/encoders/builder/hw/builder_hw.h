/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/encoders/instance/impl/encoders.h"
#include "firmware/src/io/inputs/digital/encoders/filter/hw/filter_hw.h"
#include "firmware/src/io/inputs/digital/encoders/hwa/hw/hwa_hw.h"
#include "firmware/src/database/builder/builder.h"

namespace opendeck::firmware::io::inputs::digital::encoders
{
    /**
     * @brief Convenience builder that wires the hardware encoder subsystem.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the encoder builder around the shared digital frame store.
         *
         * @param database Database administrator used for configuration access.
         * @param frame_store Scan frames used to derive encoder pair state.
         */
        Builder(database::Admin& database, FrameStore& frame_store)
            : _database(database)
            , _hwa(frame_store)
            , _instance(_hwa, _filter, _database)
        {}

        /**
         * @brief Returns the constructed encoder subsystem instance.
         *
         * @return Hardware-backed encoder subsystem instance.
         */
        Encoders& instance()
        {
            return _instance;
        }

        private:
        Database _database;
        HwaHw    _hwa;
        FilterHw _filter;
        Encoders _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital::encoders
