/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/strips/instance/impl/deps.h"

#include <gmock/gmock.h>

namespace opendeck::firmware::io::outputs::strips
{
    /**
     * @brief Test strip backend with mockable initialization and frame writes.
     */
    class HwaTest : public Hwa
    {
        public:
        HwaTest() = default;

        /** @copydoc Hwa::default_format */
        PixelFormat default_format() const override
        {
            return PixelFormat::Grb;
        }

        /** @brief Mocks strip driver initialization. */
        MOCK_METHOD(bool, init, (), (override));

        /** @brief Captures a request to send channel values to the strip. */
        MOCK_METHOD(bool, write, (std::span<uint8_t> channels), (override));
    };
}    // namespace opendeck::firmware::io::outputs::strips
