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

        /**
         * @brief Multicasts one ownership probe for `opendeck.local`.
         *
         * @param local This board's proposed IPv4 address in network byte order.
         *
         * @return `true` if the probe was sent and the receiver is ready.
         */
        bool probe(Peers::Address local) override;

        /**
         * @brief Enables or disables replies for `opendeck.local` alongside the primary hostname.
         *
         * @param enabled Whether this board owns the shared name.
         *
         * @return `true` if the responder accepted the change.
         */
        bool set_alias(bool enabled) override;

        /**
         * @brief Multicasts this board's address for `opendeck.local`.
         *
         * @param local IPv4 address in network byte order.
         * @param ttl Lifetime in seconds, or zero to withdraw the address.
         */
        void announce_alias(Peers::Address local, uint32_t ttl) override;

        private:
        PacketCallback        _packet_callback = {};
        dns_socket_dispatcher _dispatcher      = {};

        /**
         * @brief Attaches the packet callback to Zephyr's mDNS responder without sending a query.
         *
         * @return `true` if the listener is ready.
         */
        bool listen();

        /**
         * @brief Sends a packet to the IPv4 mDNS multicast group from UDP port 5353.
         *
         * @param packet Complete mDNS datagram.
         *
         * @return `true` if the packet was sent and the receiver is ready.
         */
        bool multicast(std::span<const uint8_t> packet);
    };
}    // namespace opendeck::firmware::protocol::mdns
