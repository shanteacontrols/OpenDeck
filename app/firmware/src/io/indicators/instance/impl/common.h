/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace opendeck::firmware::io::indicators
{
    /** @brief Time in milliseconds to display a factory reset indication. */
    constexpr inline uint32_t FACTORY_RESET_INDICATOR_TIMEOUT_MS = 250;

    /** @brief Time in milliseconds for a startup indication. */
    constexpr inline uint32_t STARTUP_INDICATOR_TIMEOUT_MS = 150;

    /** @brief Number of indicator flashes in the startup sequence. */
    constexpr inline size_t STARTUP_INDICATOR_FLASH_COUNT = 3;
}    // namespace opendeck::firmware::io::indicators
