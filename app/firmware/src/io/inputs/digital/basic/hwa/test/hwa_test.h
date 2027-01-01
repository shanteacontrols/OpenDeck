/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/basic/shared/deps.h"

#include <gmock/gmock.h>

namespace opendeck::firmware::io::inputs::digital::basic
{
    /**
     * @brief Test switch backend with mockable state access.
     */
    class HwaTest : public Hwa
    {
        public:
        HwaTest() = default;

        /** @brief Mocks initialization of the digital input scanner. */
        MOCK_METHOD0(init, bool());

        /** @brief Supplies the simulated state of the requested switch. */
        MOCK_METHOD1(state, std::optional<bool>(size_t index));

        /** @brief Supplies a simulated encoder sample for the requested index. */
        MOCK_METHOD1(encoder_state, std::optional<uint8_t>(size_t index));

        /**
         * @brief Maps two switches to one encoder in the test backend.
         *
         * @param index Switch index to map.
         *
         * @return Switch index divided by two.
         */
        size_t switch_to_encoder_index(size_t index) override
        {
            return index / 2;
        }
    };
}    // namespace opendeck::firmware::io::inputs::digital::basic
