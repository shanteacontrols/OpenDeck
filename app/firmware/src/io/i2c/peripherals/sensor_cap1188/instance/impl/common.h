/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <array>
#include <cstdint>

namespace opendeck::firmware::io::i2c::sensor_cap1188
{
    /** @brief I2C addresses probed for the CAP1188. */
    constexpr inline std::array<uint8_t, 5> I2C_ADDRESSES = {
        0x28,
        0x29,
        0x2A,
        0x2B,
        0x2C,
    };

    /** @brief Expected CAP1188 product identifier. */
    constexpr inline uint8_t CAP1188_PRODUCT_ID = 0x50;

    /** @brief Expected manufacturer identifier for a CAP1188. */
    constexpr inline uint8_t CAP1188_MANUFACTURER_ID = 0x5D;

    /** @brief Main control register address. */
    constexpr inline uint8_t CAP1188_REGISTER_MAIN_CONTROL = 0x00;

    /** @brief Address of the touch status bitmap. */
    constexpr inline uint8_t CAP1188_REGISTER_SENSOR_INPUT = 0x03;

    /** @brief Address of the sensitivity control register. */
    constexpr inline uint8_t CAP1188_REGISTER_SENSITIVITY = 0x1F;

    /** @brief Address of the register linking touch inputs to LEDs. */
    constexpr inline uint8_t CAP1188_REGISTER_LED_LINKING = 0x72;

    /** @brief Address of the product ID register. */
    constexpr inline uint8_t CAP1188_REGISTER_PRODUCT_ID = 0xFD;

    /** @brief Address of the manufacturer ID register. */
    constexpr inline uint8_t CAP1188_REGISTER_MANUFACTURER_ID = 0xFE;

    /** @brief Address of the silicon revision register. */
    constexpr inline uint8_t CAP1188_REGISTER_REVISION = 0xFF;

    /** @brief Main control bit that signals a pending interrupt. */
    constexpr inline uint8_t CAP1188_MAIN_CONTROL_INTERRUPT = 0x01;

    /** @brief Number of capacitive touch inputs on one controller. */
    constexpr inline uint8_t CAP1188_SENSOR_INPUT_COUNT = 8;

    /** @brief Bitmap linking every touch input to its corresponding LED. */
    constexpr inline uint8_t CAP1188_LED_LINK_ALL_INPUTS = 0xFF;

    /** @brief Mask for the delta sensitivity field. */
    constexpr inline uint8_t CAP1188_SENSITIVITY_MASK = 0x70;

    /** @brief Sensitivity field encoding for 64x delta gain. */
    constexpr inline uint8_t CAP1188_DELTA_SENSE_64X = 0x10;

    /** @brief Sensitivity field encoding for 32x delta gain. */
    constexpr inline uint8_t CAP1188_DELTA_SENSE_32X = 0x20;

    /** @brief Sensitivity field encoding for 16x delta gain. */
    constexpr inline uint8_t CAP1188_DELTA_SENSE_16X = 0x30;
}    // namespace opendeck::firmware::io::i2c::sensor_cap1188
