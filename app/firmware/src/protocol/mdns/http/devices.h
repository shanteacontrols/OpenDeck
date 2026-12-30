/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/mdns/instance/impl/deps.h"

namespace opendeck::firmware::protocol::mdns::http
{
    /** @brief Serves the device list on the firmware's HTTP server. */
    class Devices
    {
        public:
        /**
         * @brief Connects GET /devices to its discovery provider.
         *
         * @param discovery Device list provider that outlives the endpoint.
         */
        explicit Devices(Discovery& discovery);

        /** @brief Detaches the provider from the HTTP resource. */
        ~Devices();

        Devices(const Devices&)            = delete;
        Devices& operator=(const Devices&) = delete;
    };
}    // namespace opendeck::firmware::protocol::mdns::http
