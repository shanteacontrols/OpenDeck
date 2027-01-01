/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <array>
#include <cstdint>

namespace opendeck::firmware::io::i2c::sensor_vl53l5cx
{
    /** @brief I2C addresses probed for the VL53L5CX. */
    constexpr inline std::array<uint8_t, 1> I2C_ADDRESSES = {
        0x29,
    };

    /** @brief Address of the register that selects the active register page. */
    constexpr inline uint16_t VL53L5CX_REGISTER_PAGE_SELECT = 0x7FFF;

    /** @brief Address of the device ID on the identity page. */
    constexpr inline uint16_t VL53L5CX_REGISTER_DEVICE_ID = 0x0000;

    /** @brief Address of the revision ID on the identity page. */
    constexpr inline uint16_t VL53L5CX_REGISTER_REVISION_ID = 0x0001;

    /** @brief Register page used to read the device and revision IDs. */
    constexpr inline uint8_t VL53L5CX_IDENTITY_PAGE = 0x00;

    /** @brief Register page restored after probing the sensor. */
    constexpr inline uint8_t VL53L5CX_DEFAULT_PAGE = 0x02;

    /** @brief Expected VL53L5CX device identifier. */
    constexpr inline uint8_t VL53L5CX_EXPECTED_DEVICE_ID = 0xF0;

    /** @brief Expected VL53L5CX revision identifier. */
    constexpr inline uint8_t VL53L5CX_EXPECTED_REVISION_ID = 0x02;
}    // namespace opendeck::firmware::io::i2c::sensor_vl53l5cx
