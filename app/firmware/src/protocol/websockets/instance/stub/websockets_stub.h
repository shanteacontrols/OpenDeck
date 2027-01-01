/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/base.h"
#include "common/src/protocols/websockets/shared/deps.h"

#include <cerrno>

namespace opendeck::firmware::protocol::websockets
{
    /**
     * @brief Stub WebSocket configuration endpoint used when support is disabled.
     */
    class WebSockets : public protocol::Base, public opendeck::common::protocols::websockets::Endpoint
    {
        public:
        WebSockets()           = default;
        ~WebSockets() override = default;

        /**
         * @brief Keeps the WebSocket stub idle.
         *
         * @return Always `true`.
         */
        bool init() override
        {
            return true;
        }

        /**
         * @brief Completes shutdown of the inactive WebSocket stub.
         *
         * @return Always `true`.
         */
        bool deinit() override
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
}    // namespace opendeck::firmware::protocol::websockets
