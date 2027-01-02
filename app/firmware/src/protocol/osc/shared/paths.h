/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "zlibs/utils/misc/string.h"

#include <charconv>
#include <cstddef>
#include <optional>
#include <string_view>

namespace opendeck::firmware::protocol::osc::paths
{
    namespace misc = zlibs::utils::misc;

    /** @brief Root address shared by OpenDeck OSC messages. */
    constexpr inline auto ROOT = misc::StringLiteral{ "/opendeck" };

    /** @brief OSC path segment for switch inputs. */
    constexpr inline auto SWITCH_COMPONENT = misc::StringLiteral{ "/switch" };

    /** @brief OSC path segment for rotary encoders. */
    constexpr inline auto ENCODER_COMPONENT = misc::StringLiteral{ "/encoder" };

    /** @brief OSC path segment for analog inputs. */
    constexpr inline auto ANALOG_COMPONENT = misc::StringLiteral{ "/analog" };

    /** @brief OSC path segment for individual digital outputs. */
    constexpr inline auto BASIC_OUTPUT_COMPONENT = misc::StringLiteral{ "/output" };

    /** @brief OSC path segment for LED strips. */
    constexpr inline auto STRIP_COMPONENT = misc::StringLiteral{ "/strip" };

    /** @brief OSC path segment for sensors. */
    constexpr inline auto SENSORS_COMPONENT = misc::StringLiteral{ "/sensors" };

    /** @brief OSC path segment for the APDS9960 sensor. */
    constexpr inline auto APDS9960 = misc::StringLiteral{ "/apds9960" };

    /** @brief OSC path segment for the BNO085 sensor. */
    constexpr inline auto BNO085 = misc::StringLiteral{ "/bno085" };

    /** @brief OSC path segment for the CAP1188 sensor. */
    constexpr inline auto CAP1188 = misc::StringLiteral{ "/cap1188" };

    /** @brief OSC path segment for the microphone. */
    constexpr inline auto MICROPHONE = misc::StringLiteral{ "/microphone" };

    /** @brief OSC path segment for the VL53L4CX sensor. */
    constexpr inline auto VL53L4CX = misc::StringLiteral{ "/vl53l4cx" };

    /** @brief OSC path segment for the VL53L5CX sensor. */
    constexpr inline auto VL53L5CX = misc::StringLiteral{ "/vl53l5cx" };

    /** @brief OSC path segment for proximity. */
    constexpr inline auto PROXIMITY = misc::StringLiteral{ "/proximity" };

    /** @brief OSC path segment for ambient light. */
    constexpr inline auto AMBIENT_LIGHT = misc::StringLiteral{ "/ambient_light" };

    /** @brief OSC path segment for distance in millimeters. */
    constexpr inline auto DISTANCE = misc::StringLiteral{ "/distance" };

    /** @brief OSC path segment for normalized distance. */
    constexpr inline auto DISTANCE_NORM = misc::StringLiteral{ "/distance_norm" };

    /** @brief OSC path segment for touch states. */
    constexpr inline auto TOUCH = misc::StringLiteral{ "/touch" };

    /** @brief OSC path segment for RGB color. */
    constexpr inline auto RGB = misc::StringLiteral{ "/rgb" };

    /** @brief OSC path segment for detected gestures. */
    constexpr inline auto GESTURE = misc::StringLiteral{ "/gesture" };

    /** @brief OSC path segment for orientation quaternions. */
    constexpr inline auto QUATERNION = misc::StringLiteral{ "/quaternion" };

    /** @brief OSC path segment for Euler angles. */
    constexpr inline auto EULER = misc::StringLiteral{ "/euler" };

    /** @brief OSC path segment for angular velocity. */
    constexpr inline auto GYROSCOPE = misc::StringLiteral{ "/gyro" };

    /** @brief OSC path segment for linear acceleration. */
    constexpr inline auto LINEAR_ACCEL = misc::StringLiteral{ "/linear_accel" };

    /** @brief OSC path segment for the gravity vector. */
    constexpr inline auto GRAVITY = misc::StringLiteral{ "/gravity" };

    /** @brief OSC path segment for a row of zone distances. */
    constexpr inline auto ROW = misc::StringLiteral{ "/row" };

    /** @brief OSC path segment for the nearest detected object. */
    constexpr inline auto NEAREST = misc::StringLiteral{ "/nearest" };

    /** @brief OSC path segment for the detected object centroid. */
    constexpr inline auto CENTROID = misc::StringLiteral{ "/centroid" };

    /** @brief OSC path segment for presence. */
    constexpr inline auto PRESENCE = misc::StringLiteral{ "/presence" };

    /** @brief OSC path segment for microphone amplitude levels. */
    constexpr inline auto AMPLITUDE = misc::StringLiteral{ "/amplitude" };

    /** @brief OSC path segment for microphone frequency levels. */
    constexpr inline auto FREQUENCY = misc::StringLiteral{ "/frequency" };

    /** @brief OSC path segment for microphone sound detection. */
    constexpr inline auto SOUND = misc::StringLiteral{ "/sound" };

    /** @brief OSC path segment for microphone transient detection. */
    constexpr inline auto TRANSIENT = misc::StringLiteral{ "/transient" };

    /** @brief OSC path segment for state refresh requests. */
    constexpr inline auto REFRESH = misc::StringLiteral{ "/refresh" };

    /** @brief OSC path segment for discovery. */
    constexpr inline auto DISCOVER = misc::StringLiteral{ "/discover" };

    /** @brief OSC path segment for device information. */
    constexpr inline auto DEVICE = misc::StringLiteral{ "/device" };

    /** @brief OSC address prefix `/opendeck/switch`. */
    constexpr inline auto SWITCH = misc::string_join(ROOT, SWITCH_COMPONENT);

    /** @brief OSC address prefix `/opendeck/encoder`. */
    constexpr inline auto ENCODER = misc::string_join(ROOT, ENCODER_COMPONENT);

    /** @brief OSC address prefix `/opendeck/analog`. */
    constexpr inline auto ANALOG = misc::string_join(ROOT, ANALOG_COMPONENT);

    /** @brief OSC address prefix `/opendeck/output`. */
    constexpr inline auto BASIC_OUTPUT = misc::string_join(ROOT, BASIC_OUTPUT_COMPONENT);

    /** @brief OSC address prefix `/opendeck/strip`. */
    constexpr inline auto STRIP = misc::string_join(ROOT, STRIP_COMPONENT);

    /** @brief OSC address prefix `/opendeck/sensors`. */
    constexpr inline auto SENSORS = misc::string_join(ROOT, SENSORS_COMPONENT);

    /** @brief OSC address prefix `/opendeck/sensors/apds9960`. */
    constexpr inline auto SENSOR_APDS9960 = misc::string_join(SENSORS, APDS9960);

    /** @brief OSC address `/opendeck/sensors/apds9960/proximity`. */
    constexpr inline auto SENSOR_APDS9960_PROXIMITY = misc::string_join(SENSOR_APDS9960, PROXIMITY);

    /** @brief OSC address `/opendeck/sensors/apds9960/ambient_light`. */
    constexpr inline auto SENSOR_APDS9960_AMBIENT_LIGHT = misc::string_join(SENSOR_APDS9960, AMBIENT_LIGHT);

    /** @brief OSC address `/opendeck/sensors/apds9960/rgb`. */
    constexpr inline auto SENSOR_APDS9960_RGB = misc::string_join(SENSOR_APDS9960, RGB);

    /** @brief OSC address `/opendeck/sensors/apds9960/gesture`. */
    constexpr inline auto SENSOR_APDS9960_GESTURE = misc::string_join(SENSOR_APDS9960, GESTURE);

    /** @brief OSC address prefix `/opendeck/sensors/bno085`. */
    constexpr inline auto SENSOR_BNO085 = misc::string_join(SENSORS, BNO085);

    /** @brief OSC address `/opendeck/sensors/bno085/quaternion`. */
    constexpr inline auto SENSOR_BNO085_QUATERNION = misc::string_join(SENSOR_BNO085, QUATERNION);

    /** @brief OSC address `/opendeck/sensors/bno085/euler`. */
    constexpr inline auto SENSOR_BNO085_EULER = misc::string_join(SENSOR_BNO085, EULER);

    /** @brief OSC address `/opendeck/sensors/bno085/gyro`. */
    constexpr inline auto SENSOR_BNO085_GYROSCOPE = misc::string_join(SENSOR_BNO085, GYROSCOPE);

    /** @brief OSC address `/opendeck/sensors/bno085/linear_accel`. */
    constexpr inline auto SENSOR_BNO085_LINEAR_ACCEL = misc::string_join(SENSOR_BNO085, LINEAR_ACCEL);

    /** @brief OSC address `/opendeck/sensors/bno085/gravity`. */
    constexpr inline auto SENSOR_BNO085_GRAVITY = misc::string_join(SENSOR_BNO085, GRAVITY);

    /** @brief OSC address prefix `/opendeck/sensors/cap1188`. */
    constexpr inline auto SENSOR_CAP1188 = misc::string_join(SENSORS, CAP1188);

    /** @brief OSC address `/opendeck/sensors/cap1188/touch`. */
    constexpr inline auto SENSOR_CAP1188_TOUCH = misc::string_join(SENSOR_CAP1188, TOUCH);

    /** @brief OSC address prefix `/opendeck/sensors/microphone`. */
    constexpr inline auto SENSOR_MICROPHONE = misc::string_join(SENSORS, MICROPHONE);

    /** @brief OSC address `/opendeck/sensors/microphone/amplitude`. */
    constexpr inline auto SENSOR_MICROPHONE_AMPLITUDE = misc::string_join(SENSOR_MICROPHONE, AMPLITUDE);

    /** @brief OSC address `/opendeck/sensors/microphone/frequency`. */
    constexpr inline auto SENSOR_MICROPHONE_FREQUENCY = misc::string_join(SENSOR_MICROPHONE, FREQUENCY);

    /** @brief OSC address `/opendeck/sensors/microphone/sound`. */
    constexpr inline auto SENSOR_MICROPHONE_SOUND = misc::string_join(SENSOR_MICROPHONE, SOUND);

    /** @brief OSC address `/opendeck/sensors/microphone/transient`. */
    constexpr inline auto SENSOR_MICROPHONE_TRANSIENT = misc::string_join(SENSOR_MICROPHONE, TRANSIENT);

    /** @brief OSC address prefix `/opendeck/sensors/vl53l4cx`. */
    constexpr inline auto SENSOR_VL53L4CX = misc::string_join(SENSORS, VL53L4CX);

    /** @brief OSC address `/opendeck/sensors/vl53l4cx/distance`. */
    constexpr inline auto SENSOR_VL53L4CX_DISTANCE = misc::string_join(SENSOR_VL53L4CX, DISTANCE);

    /** @brief OSC address `/opendeck/sensors/vl53l4cx/distance_norm`. */
    constexpr inline auto SENSOR_VL53L4CX_DISTANCE_NORM = misc::string_join(SENSOR_VL53L4CX, DISTANCE_NORM);

    /** @brief OSC address prefix `/opendeck/sensors/vl53l5cx`. */
    constexpr inline auto SENSOR_VL53L5CX = misc::string_join(SENSORS, VL53L5CX);

    /** @brief OSC address `/opendeck/sensors/vl53l5cx/row`. */
    constexpr inline auto SENSOR_VL53L5CX_ROW = misc::string_join(SENSOR_VL53L5CX, ROW);

    /** @brief OSC address `/opendeck/sensors/vl53l5cx/nearest`. */
    constexpr inline auto SENSOR_VL53L5CX_NEAREST = misc::string_join(SENSOR_VL53L5CX, NEAREST);

    /** @brief OSC address `/opendeck/sensors/vl53l5cx/centroid`. */
    constexpr inline auto SENSOR_VL53L5CX_CENTROID = misc::string_join(SENSOR_VL53L5CX, CENTROID);

    /** @brief OSC address `/opendeck/sensors/vl53l5cx/presence`. */
    constexpr inline auto SENSOR_VL53L5CX_PRESENCE = misc::string_join(SENSOR_VL53L5CX, PRESENCE);

    /** @brief OSC address `/opendeck/refresh`. */
    constexpr inline auto REFRESH_REQ = misc::string_join(ROOT, REFRESH);

    /** @brief OSC address `/opendeck/discover`. */
    constexpr inline auto DISCOVERY = misc::string_join(ROOT, DISCOVER);

    /** @brief OSC address `/opendeck/device`. */
    constexpr inline auto DEVICE_INFO = misc::string_join(ROOT, DEVICE);

    /**
     * @brief Extracts a component index from an address with a fixed OpenDeck path prefix.
     *
     * @param address OSC address pattern.
     * @param prefix Address prefix ending before the component index.
     *
     * @return Component index, or empty if the address does not match or the index is out of range.
     */
    inline std::optional<size_t> parse_indexed(std::string_view address, std::string_view prefix)
    {
        if ((address.size() <= (prefix.size() + 1U)) ||
            (address.substr(0, prefix.size()) != prefix) ||
            (address[prefix.size()] != '/'))
        {
            return {};
        }

        address.remove_prefix(prefix.size() + 1U);

        size_t     index        = 0;
        const auto begin        = address.data();
        const auto end          = begin + address.size();
        const auto [ptr, error] = std::from_chars(begin, end, index);

        if ((error != std::errc{}) || (ptr != end))
        {
            return {};
        }

        return index;
    }
}    // namespace opendeck::firmware::protocol::osc::paths
