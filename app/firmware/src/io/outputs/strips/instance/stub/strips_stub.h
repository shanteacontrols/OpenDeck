/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/base.h"

namespace opendeck::firmware::io::outputs::strips
{
    /**
     * @brief Stub strip subsystem used on targets without addressable strips.
     */
    class Strips : public io::Base
    {
        public:
        /**
         * @brief Reports that the strip subsystem is unavailable.
         *
         * @return Always `false`.
         */
        bool init() override
        {
            return false;
        }

        /**
         * @brief Deinitializes the stub strip subsystem.
         */
        void deinit() override
        {}
    };
}    // namespace opendeck::firmware::io::outputs::strips
