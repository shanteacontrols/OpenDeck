/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/base.h"

namespace opendeck::firmware::io::indicators
{
    /**
     * @brief Stub indicator subsystem used when traffic indicators are not enabled.
     */
    class Indicators : public io::Base
    {
        public:
        /**
         * @brief Reports that indicators are unavailable.
         *
         * @return Always `false`.
         */
        bool init() override
        {
            return false;
        }

        /** @brief Leaves the inactive indicator backend unchanged. */
        void deinit() override
        {}
    };
}    // namespace opendeck::firmware::io::indicators
