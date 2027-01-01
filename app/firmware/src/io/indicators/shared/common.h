/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/signaling/signaling.h"

#include <cstdint>

#include <zephyr/sys/util.h>

namespace opendeck::firmware::io::indicators
{
    /** @brief Duration of a traffic indicator pulse in milliseconds. */
    constexpr inline uint32_t TRAFFIC_INDICATOR_TIMEOUT_MS = 50;

    /**
     * @brief Reports transport activity only on targets with traffic indicators.
     *
     * @param transport Transport that handled the message.
     * @param direction Direction of the message.
     */
    inline void notify_traffic(signaling::TrafficTransport transport, signaling::SignalDirection direction)
    {
        if (IS_ENABLED(CONFIG_PROJECT_TARGET_SUPPORT_TRAFFIC_INDICATORS))
        {
            signaling::publish(signaling::TrafficSignal{ .transport = transport, .direction = direction });
        }
    }
}    // namespace opendeck::firmware::io::indicators
