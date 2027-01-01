/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "common/src/dfu/upload/shared/common.h"
#include "common/src/protocols/websockets/instance/impl/websockets.h"
#include "firmware/src/protocol/base.h"
#include "firmware/src/protocol/osc/shared/packet.h"
#include "firmware/src/signaling/signaling.h"

#include <algorithm>

namespace opendeck::firmware::protocol::websockets
{
    /**
     * @brief Firmware protocol wrapper for the shared WebSockets endpoint.
     */
    class WebSockets : public protocol::Base, public opendeck::common::protocols::websockets::BaseWebSockets
    {
        public:
        /**
         * @brief Connects the firmware WebSocket protocol to its transport.
         *
         * @param hwa Hardware backend used by this transport.
         */
        explicit WebSockets(opendeck::common::protocols::websockets::Hwa& hwa)
            : opendeck::common::protocols::websockets::BaseWebSockets(hwa)
        {}

        /** @brief Releases the firmware WebSocket transport. */
        ~WebSockets() override
        {
            deinit();
        }

        /**
         * @brief Starts the shared WebSocket server.
         *
         * @return `true` if the server started successfully.
         */
        bool init() override
        {
            return opendeck::common::protocols::websockets::BaseWebSockets::init();
        }

        /**
         * @brief Stops the shared WebSocket server.
         *
         * @return `true` if the server stopped successfully.
         */
        bool deinit() override
        {
            return opendeck::common::protocols::websockets::BaseWebSockets::deinit();
        }

        private:
        static constexpr size_t TX_QUEUE_SIZE = 32;

        using WebSocketsBuffers = opendeck::common::protocols::websockets::Buffers<
            opendeck::common::dfu::upload::FRAME_SIZE,
            std::max(opendeck::firmware::signaling::ConfigRequestSignal::DATA_SIZE, opendeck::firmware::protocol::osc::PACKET_BUFFER_SIZE),
            TX_QUEUE_SIZE>;

        opendeck::common::protocols::websockets::BuffersBase& buffers() override
        {
            return _buffers;
        }

        WebSocketsBuffers _buffers;
    };
}    // namespace opendeck::firmware::protocol::websockets
