/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/digital/basic/instance/impl/deps.h"

#include <gmock/gmock.h>

namespace opendeck::firmware::io::outputs::digital::basic
{
    /**
     * @brief Test output backend with mockable state updates.
     */
    class HwaTest : public Hwa
    {
        public:
        HwaTest() = default;

        /** @brief Records a request to change a digital output level. */
        MOCK_METHOD2(set_level, void(size_t index, uint8_t level));
    };
}    // namespace opendeck::firmware::io::outputs::digital::basic
