/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/encoders/instance/impl/deps.h"

#include <gmock/gmock.h>

namespace opendeck::firmware::io::inputs::digital::encoders
{
    /**
     * @brief Test encoder backend with mockable state access.
     */
    class HwaTest : public Hwa
    {
        public:
        HwaTest() = default;

        /** @brief Supplies the simulated encoder sample for the requested index. */
        MOCK_METHOD1(state, std::optional<uint8_t>(size_t index));
    };
}    // namespace opendeck::firmware::io::inputs::digital::encoders
