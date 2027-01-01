/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/i2c/peripherals/sensor_bno085/shared/common.h"

#include <array>
#include <cstddef>
#include <stdint.h>

namespace opendeck::firmware::io::i2c::sensor_bno085
{
    /** @brief I2C addresses probed for the BNO085. */
    static constexpr std::array<uint8_t, 2> I2C_ADDRESSES = { 0x4A, 0x4B };

    /** @brief SHTP command packet that requests a sensor reset. */
    static constexpr std::array<uint8_t, 5> SHTP_SOFT_RESET = { 0x05, 0x00, 0x01, 0x00, 0x01 };

    /** @brief Length of the SHTP packet header in bytes. */
    static constexpr uint8_t SHTP_HEADER_SIZE = 4;

    /** @brief SHTP channel used to configure reports. */
    static constexpr uint8_t SHTP_CONTROL_CHANNEL = 0x02;

    /** @brief Command identifier for setting the reporting interval of a feature. */
    static constexpr uint8_t SHTP_SET_FEATURE_COMMAND = 0xFD;

    /** @brief Flag in the packet length that marks a continuation. */
    static constexpr uint16_t SHTP_CONTINUATION = 0x8000;

    /** @brief Largest SHTP packet the receive buffer can hold, in bytes. */
    static constexpr uint16_t SHTP_PACKET_SIZE_MAX = 384;

    /** @brief Total bytes in a set-feature request. */
    static constexpr uint8_t SET_FEATURE_COMMAND_SIZE = 21;

    /** @brief Size of the sensor report buffer in bytes. */
    static constexpr uint8_t SENSOR_REPORT_SIZE = 21;

    /** @brief Byte offset of the report identifier in the incoming packet. */
    static constexpr uint8_t SENSOR_REPORT_ID_OFFSET = 9;

    /** @brief Byte offset of the first measurement in a sensor report. */
    static constexpr uint8_t SENSOR_REPORT_DATA_OFFSET = 13;

    /** @brief Byte offset of the reporting interval in a set-feature request. */
    static constexpr uint8_t SET_FEATURE_INTERVAL_OFFSET = 9;

    /** @brief Report identifier for angular velocity. */
    static constexpr uint8_t GYROSCOPE_REPORT_ID = 0x02;

    /** @brief Report identifier for acceleration with gravity removed. */
    static constexpr uint8_t LINEAR_ACCEL_REPORT_ID = 0x04;

    /** @brief Report identifier for the gravity vector. */
    static constexpr uint8_t GRAVITY_REPORT_ID = 0x06;

    /** @brief Report identifier for the orientation quaternion. */
    static constexpr uint8_t ROTATION_VECTOR_REPORT_ID = 0x29;

    /** @brief Divisor for converting fixed-point quaternion components. */
    static constexpr int32_t ROTATION_VECTOR_SCALE = 1 << 14;

    /** @brief Divisor for converting fixed-point angular velocity samples. */
    static constexpr int32_t GYROSCOPE_SCALE = 1 << 9;

    /** @brief Divisor for converting fixed-point acceleration samples. */
    static constexpr int32_t ACCELERATION_SCALE = 1 << 8;

    /** @brief Multiplier for converting angles in radians to degrees. */
    static constexpr float RADIANS_TO_DEGREES = 57.2957795F;

    /** @brief Weight of the newest sample in percent with smoothing disabled. */
    static constexpr uint8_t SMOOTHING_PERCENTAGE_OFF = 100;

    /** @brief Weight of the newest sample in percent with smoothing set to light. */
    static constexpr uint8_t SMOOTHING_PERCENTAGE_LIGHT = 55;

    /** @brief Weight of the newest sample in percent with smoothing set to medium. */
    static constexpr uint8_t SMOOTHING_PERCENTAGE_MEDIUM = 30;

    /** @brief Weight of the newest sample in percent with smoothing set to heavy. */
    static constexpr uint8_t SMOOTHING_PERCENTAGE_HEAVY = 15;

    /** @brief Interval between output updates in milliseconds. */
    static constexpr int64_t OUTPUT_INTERVAL_MS = 4;

    /** @brief Requested sensor reporting period in microseconds. */
    static constexpr uint32_t REPORT_INTERVAL_US = 10000;

    /** @brief Time in milliseconds for the sensor to restart after a soft reset. */
    static constexpr int32_t SOFT_RESET_DELAY_MS = 300;

    /** @brief Delay in milliseconds after enabling a sensor feature. */
    static constexpr int32_t FEATURE_ENABLE_DELAY_MS = 10;

    /** @brief Retry budget for reading packets during startup. */
    static constexpr uint8_t STARTUP_READ_RETRIES = 10;

    /** @brief Delay between startup reads in milliseconds. */
    static constexpr int32_t STARTUP_READ_DELAY_MS = 20;

    /** @brief Number of sensor reports configured at startup. */
    static constexpr size_t REPORT_COUNT = 4;
}    // namespace opendeck::firmware::io::i2c::sensor_bno085
