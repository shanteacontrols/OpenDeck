/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/digital/basic/instance/impl/deps.h"

namespace opendeck::firmware::io::outputs::digital::basic
{
    /**
     * @brief No-op output driver used for touchscreen-only targets.
     */
    class Driver : public Hwa
    {
        public:
        /** @brief Ignores output changes on a board without digital outputs. */
        void set_level(size_t, uint8_t) override
        {
        }
    };
}    // namespace opendeck::firmware::io::outputs::digital::basic
