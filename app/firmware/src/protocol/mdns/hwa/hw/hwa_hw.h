/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/mdns/instance/impl/deps.h"
#include "common/src/protocols/mdns/hwa/hw/hwa_hw.h"

#include <zephyr/net/dns_resolve.h>

namespace opendeck::firmware::protocol::mdns
{
    /** @brief Shared Zephyr mDNS hooks plus firmware-only DNS-SD queries. */
    class HwaHw : public opendeck::common::protocols::mdns::HwaHw, public Hwa
    {
        public:
        using opendeck::common::protocols::mdns::HwaHw::HwaHw;

        /**
         * @brief Shares Zephyr's mDNS listener to receive questions and answers.
         *
         * @param callback Callback to store. Passing an empty callback disables notifications.
         */
        void register_packet_callback(PacketCallback callback) override;

        /**
         * @brief Sends a DNS-SD query, retrying listener registration if needed.
         *
         * @return `true` if the query was sent and the receiver is ready.
         */
        bool query() override;

        private:
        PacketCallback        _packet_callback = {};
        dns_socket_dispatcher _dispatcher      = {};

        /**
         * @brief Attaches the packet callback to Zephyr's mDNS responder without sending a query.
         *
         * @return `true` if the listener is ready.
         */
        bool listen();
    };
}    // namespace opendeck::firmware::protocol::mdns
