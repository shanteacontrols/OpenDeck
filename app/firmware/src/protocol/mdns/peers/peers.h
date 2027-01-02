/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "common/src/protocols/mdns/shared/common.h"

#include <array>
#include <span>

namespace opendeck::firmware::protocol::mdns
{
    /** @brief Discovered OpenDeck WebSocket endpoint. */
    struct Peer
    {
        /** @brief Null-terminated hostname including `.local`. */
        std::array<char, opendeck::common::protocols::mdns::NETWORK_NAME_SIZE> hostname = {};

        /** @brief IPv4 address in network byte order. */
        std::array<uint8_t, 4> address = {};

        /** @brief WebSocket port in host byte order. */
        uint16_t port = 0;

        /** @brief Expiration time in milliseconds of system uptime. */
        int64_t expires = 0;
    };

    /** @brief Fixed-capacity peer table protected by the discovery mutex. */
    class Peers
    {
        public:
        /** @brief Maximum number of remote peers, excluding the local board. */
        static constexpr size_t CAPACITY = CONFIG_OPENDECK_MDNS_MAX_PEERS;

        /** @brief Maximum lifetime in seconds after the last reply. A shorter DNS TTL takes precedence. */
        static constexpr uint32_t MAX_AGE_SECONDS = 3;

        /** @brief IPv4 address in network byte order. */
        using Address = std::array<uint8_t, 4>;

        /**
         * @brief Updates peers from complete DNS-SD records in a single reply.
         *
         * @param packet Raw mDNS datagram.
         * @param self Local hostname including `.local`.
         * @param local Local IPv4 address in network byte order.
         * @param now System uptime in milliseconds.
         */
        void receive(std::span<const uint8_t> packet, std::string_view self, Address local, int64_t now);

        /**
         * @brief Removes peers whose lifetime has elapsed.
         *
         * @param now System uptime in milliseconds.
         */
        void expire(int64_t now);

        /**
         * @brief Returns the occupied portion of the peer table.
         *
         * @return View valid until the next table update.
         */
        std::span<const Peer> entries() const
        {
            return { _entries.data(), _size };
        }

        private:
        std::array<Peer, CAPACITY> _entries = {};
        size_t                     _size    = 0;

        /**
         * @brief Adds or refreshes a peer by hostname, or removes it on a goodbye.
         *
         * @param peer Advertised endpoint and expiration time.
         * @param now System uptime in milliseconds.
         */
        void update(const Peer& peer, int64_t now);

        /**
         * @brief Fills a removed slot with the last entry.
         *
         * @param index Occupied slot to remove.
         */
        void remove(size_t index);
    };
}    // namespace opendeck::firmware::protocol::mdns
