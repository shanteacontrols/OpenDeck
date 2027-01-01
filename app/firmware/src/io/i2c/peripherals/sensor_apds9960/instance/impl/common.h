/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace opendeck::firmware::io::i2c::sensor_apds9960
{
    /** @brief Device ID values accepted when probing an APDS9960. */
    constexpr inline std::array<uint8_t, 4> APDS9960_DEVICE_IDS = {
        0xAB,
        0x9C,
        0xA8,
        0x9E,
    };

    /** @brief I2C addresses probed for the APDS9960. */
    constexpr inline std::array<uint8_t, 1> I2C_ADDRESSES = {
        0x39,
    };

    /** @brief Register address for sensor enable flags. */
    constexpr inline uint8_t APDS9960_REGISTER_ENABLE = 0x80;

    /** @brief Register address for ambient light integration time. */
    constexpr inline uint8_t APDS9960_REGISTER_ATIME = 0x81;

    /** @brief Register address for wait time. */
    constexpr inline uint8_t APDS9960_REGISTER_WTIME = 0x83;

    /** @brief Register address for low light threshold, low byte. */
    constexpr inline uint8_t APDS9960_REGISTER_AILTL = 0x84;

    /** @brief Register address for low light threshold, high byte. */
    constexpr inline uint8_t APDS9960_REGISTER_AILTH = 0x85;

    /** @brief Register address for high light threshold, low byte. */
    constexpr inline uint8_t APDS9960_REGISTER_AIHTL = 0x86;

    /** @brief Register address for high light threshold, high byte. */
    constexpr inline uint8_t APDS9960_REGISTER_AIHTH = 0x87;

    /** @brief Register address for low proximity threshold. */
    constexpr inline uint8_t APDS9960_REGISTER_PILT = 0x89;

    /** @brief Register address for high proximity threshold. */
    constexpr inline uint8_t APDS9960_REGISTER_PIHT = 0x8B;

    /** @brief Register address for interrupt persistence. */
    constexpr inline uint8_t APDS9960_REGISTER_PERS = 0x8C;

    /** @brief Register address for wait configuration. */
    constexpr inline uint8_t APDS9960_REGISTER_CONFIG1 = 0x8D;

    /** @brief Register address for proximity pulse length and count. */
    constexpr inline uint8_t APDS9960_REGISTER_PPULSE = 0x8E;

    /** @brief Register address for sensor gain and LED drive. */
    constexpr inline uint8_t APDS9960_REGISTER_CONTROL = 0x8F;

    /** @brief Register address for LED boost and saturation interrupts. */
    constexpr inline uint8_t APDS9960_REGISTER_CONFIG2 = 0x90;

    /** @brief Register address for device identity. */
    constexpr inline uint8_t APDS9960_REGISTER_ID = 0x92;

    /** @brief Register address for measurement status. */
    constexpr inline uint8_t APDS9960_REGISTER_STATUS = 0x93;

    /** @brief Register address for clear channel, low byte. */
    constexpr inline uint8_t APDS9960_REGISTER_CDATAL = 0x94;

    /** @brief Register address for red channel, low byte. */
    constexpr inline uint8_t APDS9960_REGISTER_RDATAL = 0x96;

    /** @brief Register address for green channel, low byte. */
    constexpr inline uint8_t APDS9960_REGISTER_GDATAL = 0x98;

    /** @brief Register address for blue channel, low byte. */
    constexpr inline uint8_t APDS9960_REGISTER_BDATAL = 0x9A;

    /** @brief Register address for proximity sample. */
    constexpr inline uint8_t APDS9960_REGISTER_PDATA = 0x9C;

    /** @brief Register address for upper and right proximity offset. */
    constexpr inline uint8_t APDS9960_REGISTER_POFFSET_UR = 0x9D;

    /** @brief Register address for lower and left proximity offset. */
    constexpr inline uint8_t APDS9960_REGISTER_POFFSET_DL = 0x9E;

    /** @brief Register address for proximity masking. */
    constexpr inline uint8_t APDS9960_REGISTER_CONFIG3 = 0x9F;

    /** @brief Register address for gesture entry threshold. */
    constexpr inline uint8_t APDS9960_REGISTER_GPENTH = 0xA0;

    /** @brief Register address for gesture exit threshold. */
    constexpr inline uint8_t APDS9960_REGISTER_GEXTH = 0xA1;

    /** @brief Register address for gesture FIFO and exit settings. */
    constexpr inline uint8_t APDS9960_REGISTER_GCONF1 = 0xA2;

    /** @brief Register address for gesture gain, drive and wait time. */
    constexpr inline uint8_t APDS9960_REGISTER_GCONF2 = 0xA3;

    /** @brief Register address for upward gesture offset. */
    constexpr inline uint8_t APDS9960_REGISTER_GOFFSET_U = 0xA4;

    /** @brief Register address for downward gesture offset. */
    constexpr inline uint8_t APDS9960_REGISTER_GOFFSET_D = 0xA5;

    /** @brief Register address for gesture pulse length and count. */
    constexpr inline uint8_t APDS9960_REGISTER_GPULSE = 0xA6;

    /** @brief Register address for left gesture offset. */
    constexpr inline uint8_t APDS9960_REGISTER_GOFFSET_L = 0xA7;

    /** @brief Register address for right gesture offset. */
    constexpr inline uint8_t APDS9960_REGISTER_GOFFSET_R = 0xA9;

    /** @brief Register address for gesture dimensions. */
    constexpr inline uint8_t APDS9960_REGISTER_GCONF3 = 0xAA;

    /** @brief Register address for gesture mode and interrupts. */
    constexpr inline uint8_t APDS9960_REGISTER_GCONF4 = 0xAB;

    /** @brief Register address for gesture FIFO level. */
    constexpr inline uint8_t APDS9960_REGISTER_GFLVL = 0xAE;

    /** @brief Register address for gesture status. */
    constexpr inline uint8_t APDS9960_REGISTER_GSTATUS = 0xAF;

    /** @brief Register address for first upward sample in the gesture FIFO. */
    constexpr inline uint8_t APDS9960_REGISTER_GFIFO_U = 0xFC;

    /** @brief Mask that powers the sensor. */
    constexpr inline uint8_t APDS9960_ENABLE_PON = 0x01;

    /** @brief Mask that enables ambient light measurements. */
    constexpr inline uint8_t APDS9960_ENABLE_AEN = 0x02;

    /** @brief Mask that enables proximity measurements. */
    constexpr inline uint8_t APDS9960_ENABLE_PEN = 0x04;

    /** @brief Mask that enables gesture recognition. */
    constexpr inline uint8_t APDS9960_ENABLE_GEN = 0x40;

    /** @brief Enable bits used together for gesture detection. */
    constexpr inline uint8_t APDS9960_ENABLE_GESTURE = APDS9960_ENABLE_PON | APDS9960_ENABLE_PEN | APDS9960_ENABLE_GEN;

    /** @brief Status bit indicating a valid ambient light sample. */
    constexpr inline uint8_t APDS9960_STATUS_AVALID = 0x01;

    /** @brief Status bit indicating a valid proximity sample. */
    constexpr inline uint8_t APDS9960_STATUS_PVALID = 0x02;

    /** @brief Status bit indicating valid gesture FIFO data. */
    constexpr inline uint8_t APDS9960_GSTATUS_GVALID = 0x01;

    /** @brief Gesture configuration bit that selects gesture mode. */
    constexpr inline uint8_t APDS9960_GCONF4_GMODE = 0x01;

    /** @brief Bit position of the LED drive field in the control register. */
    constexpr inline uint8_t APDS9960_CONTROL_LED_DRIVE_SHIFT = 6;

    /** @brief Bit position of the proximity gain field in the control register. */
    constexpr inline uint8_t APDS9960_CONTROL_PROXIMITY_GAIN_SHIFT = 2;

    /** @brief Delay between sensor updates in milliseconds. */
    constexpr inline int64_t APDS9960_UPDATE_INTERVAL_MS = 30;

    /** @brief Bytes read together for the clear, red, green and blue channels. */
    constexpr inline size_t APDS9960_LIGHT_DATA_SIZE = 8;

    /** @brief Initial setting for ambient light integration time. */
    constexpr inline uint8_t APDS9960_DEFAULT_ATIME = 246;

    /** @brief Initial setting for wait time. */
    constexpr inline uint8_t APDS9960_DEFAULT_WTIME = 246;

    /** @brief Initial setting for proximity pulse length and count. */
    constexpr inline uint8_t APDS9960_DEFAULT_PPULSE = 0x87;

    /** @brief Initial setting for upper and right proximity offset. */
    constexpr inline uint8_t APDS9960_DEFAULT_POFFSET_UR = 0;

    /** @brief Initial setting for lower and left proximity offset. */
    constexpr inline uint8_t APDS9960_DEFAULT_POFFSET_DL = 0;

    /** @brief Initial setting for wait configuration. */
    constexpr inline uint8_t APDS9960_DEFAULT_CONFIG1 = 0x60;

    /** @brief Initial setting for ambient light gain. */
    constexpr inline uint8_t APDS9960_DEFAULT_ALS_GAIN = 0x01;

    /** @brief Initial setting for LED drive strength. */
    constexpr inline uint8_t APDS9960_DEFAULT_LED_DRIVE = 0x00;

    /** @brief Initial setting for proximity gain. */
    constexpr inline uint8_t APDS9960_DEFAULT_PROXIMITY_GAIN = 0x02;

    /** @brief Initial setting for low proximity interrupt threshold. */
    constexpr inline uint8_t APDS9960_DEFAULT_PILT = 0;

    /** @brief Initial setting for high proximity interrupt threshold. */
    constexpr inline uint8_t APDS9960_DEFAULT_PIHT = 50;

    /** @brief Initial setting for low ambient light interrupt threshold. */
    constexpr inline uint16_t APDS9960_DEFAULT_AILT = 0xFFFF;

    /** @brief Initial setting for high ambient light interrupt threshold. */
    constexpr inline uint16_t APDS9960_DEFAULT_AIHT = 0;

    /** @brief Initial setting for interrupt persistence. */
    constexpr inline uint8_t APDS9960_DEFAULT_PERS = 0x11;

    /** @brief Initial setting for LED boost and saturation interrupts. */
    constexpr inline uint8_t APDS9960_DEFAULT_CONFIG2 = 0x01;

    /** @brief Initial setting for proximity mask. */
    constexpr inline uint8_t APDS9960_DEFAULT_CONFIG3 = 0x00;

    /** @brief Initial setting for gesture FIFO and exit settings. */
    constexpr inline uint8_t APDS9960_DEFAULT_GCONF1 = 0x40;

    /** @brief Initial setting for gesture gain, drive and wait time. */
    constexpr inline uint8_t APDS9960_DEFAULT_GCONF2 = 0x41;

    /** @brief Initial setting for gesture dimensions. */
    constexpr inline uint8_t APDS9960_DEFAULT_GCONF3 = 0x00;

    /** @brief Initial setting for gesture entry threshold. */
    constexpr inline uint8_t APDS9960_DEFAULT_GPENTH = 0x28;

    /** @brief Initial setting for gesture exit threshold. */
    constexpr inline uint8_t APDS9960_DEFAULT_GEXTH = 0x1E;

    /** @brief Initial setting for gesture pulse length and count. */
    constexpr inline uint8_t APDS9960_DEFAULT_GPULSE = 0xC9;

    /** @brief Initial setting for directional gesture offset. */
    constexpr inline uint8_t APDS9960_DEFAULT_GOFFSET = 0;
}    // namespace opendeck::firmware::io::i2c::sensor_apds9960
