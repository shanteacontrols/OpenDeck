/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/base.h"

namespace opendeck::firmware::io::microphone
{
    /** @brief Inactive subsystem for targets without a microphone. */
    class Microphone : public io::Base
    {
        public:
        Microphone() = default;

        /**
         * @brief Reports that capture is unavailable.
         *
         * @return Always `false`.
         */
        bool init() override
        {
            return false;
        }

        /** @brief Leaves the stub idle. */
        void deinit() override
        {}
    };
}    // namespace opendeck::firmware::io::microphone
