/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "bootloader/src/dfu/staged_update_reader/hwa/test/hwa_test.h"
#include "bootloader/src/dfu/staged_update_reader/instance/impl/staged_update_reader.h"

namespace opendeck::bootloader::dfu::staged_update_reader
{
    /**
     * @brief Builder that wires staged-update reader storage to an in-memory test backend.
     */
    class Builder
    {
        public:
        /** @brief Connects the staged update reader to simulated flash. */
        Builder()
            : _instance(_hwa)
        {}

        /**
         * @brief Provides access to the staged update reader.
         *
         * @return Reader owned by this builder.
         */
        StagedUpdateReader& instance()
        {
            return _instance;
        }

        HwaTest _hwa;

        private:
        StagedUpdateReader _instance;
    };
}    // namespace opendeck::bootloader::dfu::staged_update_reader
