/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "common/src/protocols/mdns/shared/common.h"
#include "common/src/protocols/mdns/shared/deps.h"
#include "firmware/src/database/instance/impl/database.h"
#include "firmware/src/protocol/mdns/peers/peers.h"

#include <functional>
#include <span>

namespace opendeck::firmware::protocol::mdns
{
    /**
     * @brief Database view used by mDNS for device-wide discovery settings.
     */
    using Database = database::User<database::Config::Section::Common>;

    /** @brief Provides the local board and discovered peers. */
    class Discovery
    {
        public:
        virtual ~Discovery() = default;

        /**
         * @brief Requests a scan and copies the current list without waiting for replies.
         *
         * @param output Storage for the local board followed by unexpired peers.
         *
         * @return Device count, or zero if discovery is unavailable or output is empty.
         */
        virtual size_t discover(std::span<Peer> output) = 0;
    };

    /** @brief Firmware adds peer discovery to the shared mDNS platform hooks. */
    class Hwa : public virtual opendeck::common::protocols::mdns::Hwa
    {
        public:
        using PacketCallback = std::function<void(std::span<const uint8_t>)>;

        /**
         * @brief Starts listening for mDNS questions and answers. Packet data is valid only during the call.
         *
         * @param callback Callback to store. Passing an empty callback disables notifications.
         */
        virtual void register_packet_callback(PacketCallback callback) = 0;

        /**
         * @brief Sends a PTR query for OpenDeck WebSocket services.
         *
         * @return `true` if the query was sent and the receiver is ready.
         */
        virtual bool query() = 0;

        /**
         * @brief Sends one ownership probe for `opendeck.local`.
         *
         * @param local This board's proposed IPv4 address in network byte order.
         *
         * @return `true` if the probe was sent and the receiver is ready.
         */
        virtual bool probe(Peers::Address local) = 0;

        /**
         * @brief Enables or disables replies for `opendeck.local` alongside the primary hostname.
         *
         * @param enabled Whether this board owns the shared name.
         *
         * @return `true` if the responder accepted the change.
         */
        virtual bool set_alias(bool enabled) = 0;

        /**
         * @brief Multicasts this board's address for `opendeck.local`.
         *
         * @param local IPv4 address in network byte order.
         * @param ttl Lifetime in seconds, or zero to withdraw the address.
         */
        virtual void announce_alias(Peers::Address local, uint32_t ttl) = 0;
    };

    /**
     * @brief Produces one DNS-SD service descriptor advertised by mDNS.
     */
    class ServiceProvider
    {
        public:
        virtual ~ServiceProvider() = default;

        /**
         * @brief Returns the DNS-SD service descriptor.
         *
         * @return DNS-SD service descriptor.
         */
        virtual opendeck::common::protocols::mdns::Service service() = 0;
    };

    /**
     * @brief DNS-SD services advertised by the firmware mDNS backend.
     */
    class Services
    {
        public:
        virtual ~Services() = default;

        /**
         * @brief Returns DNS-SD service providers to advertise.
         *
         * @return DNS-SD service providers.
         */
        virtual std::span<ServiceProvider* const> services() = 0;
    };
}    // namespace opendeck::firmware::protocol::mdns
