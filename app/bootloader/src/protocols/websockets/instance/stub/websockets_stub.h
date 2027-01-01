/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "common/src/protocols/websockets/shared/deps.h"

#include <cerrno>

namespace opendeck::bootloader::protocols::websockets
{
    /**
     * @brief Stub bootloader WebSockets endpoint used when network DFU is disabled.
     */
    class WebSockets : public opendeck::common::protocols::websockets::Endpoint
    {
        public:
        WebSockets()           = default;
        ~WebSockets() override = default;

        /**
         * @brief Treats disabled WebSockets as initialized.
         *
         * @return Always `true`.
         */
        bool init() override
        {
            return true;
        }

        /**
         * @brief Rejects client connections when WebSockets are unavailable.
         *
         * @param socket WebSocket descriptor.
         *
         * @return `-ENOTSUP` for every socket.
         */
        int accept_client([[maybe_unused]] int socket) override
        {
            return -ENOTSUP;
        }
    };
}    // namespace opendeck::bootloader::protocols::websockets
