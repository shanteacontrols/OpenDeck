/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Pixel formats and channel transmission order for addressable LED strips.
 */

#pragma once

#include <zephyr/dt-bindings/led/led.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace opendeck::firmware::io::outputs::strips
{
    /** @brief Wire formats offered by the configurator, in SysEx value order. */
    enum class PixelFormat : uint8_t
    {
        Grb,
        Rgb,
        Grbw,
        Rgbw,
        Wrgb,
        Count
    };

    /** @brief Channel IDs in transmission order. LED_COLOR_ID_MAX marks an unused slot. */
    inline constexpr std::array<std::array<uint8_t, 4>, static_cast<size_t>(PixelFormat::Count)> CHANNEL_ORDERS = { {
        { LED_COLOR_ID_GREEN, LED_COLOR_ID_RED, LED_COLOR_ID_BLUE, LED_COLOR_ID_MAX },
        { LED_COLOR_ID_RED, LED_COLOR_ID_GREEN, LED_COLOR_ID_BLUE, LED_COLOR_ID_MAX },
        { LED_COLOR_ID_GREEN, LED_COLOR_ID_RED, LED_COLOR_ID_BLUE, LED_COLOR_ID_WHITE },
        { LED_COLOR_ID_RED, LED_COLOR_ID_GREEN, LED_COLOR_ID_BLUE, LED_COLOR_ID_WHITE },
        { LED_COLOR_ID_WHITE, LED_COLOR_ID_RED, LED_COLOR_ID_GREEN, LED_COLOR_ID_BLUE },
    } };

    /**
     * @brief Looks up the channel order for one pixel.
     *
     * @param format Supported pixel format. PixelFormat::Count is excluded.
     * @return Three channel IDs for RGB or four for RGBW, in transmission order.
     */
    constexpr std::span<const uint8_t> channel_order(PixelFormat format)
    {
        const auto& order = CHANNEL_ORDERS[static_cast<size_t>(format)];

        return std::span(order).first(order.back() == LED_COLOR_ID_MAX ? 3 : 4);
    }

    /**
     * @brief Looks up the factory pixel format for a strip device.
     *
     * @param mapping Channel IDs from the devicetree color-mapping property, in transmission order.
     * @return The matching format, or PixelFormat::Count if the mapping is unsupported.
     */
    constexpr PixelFormat default_pixel_format(std::span<const uint8_t> mapping)
    {
        for (size_t i = 0; i < CHANNEL_ORDERS.size(); i++)
        {
            const auto format = static_cast<PixelFormat>(i);

            if (std::ranges::equal(mapping, channel_order(format)))
            {
                return format;
            }
        }

        return PixelFormat::Count;
    }
}    // namespace opendeck::firmware::io::outputs::strips
