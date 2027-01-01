/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/mdns/instance/impl/deps.h"

#include <algorithm>
#include <atomic>
#include <string>
#include <utility>

namespace opendeck::firmware::protocol::mdns
{
    /**
     * @brief In-memory mDNS platform hooks used by tests.
     */
    class HwaTest : public Hwa
    {
        public:
        std::string                   serial              = "08090a0b";
        std::string                   ip_address_value    = "192.168.1.112";
        std::string                   hostname            = {};
        std::string                   service_instance    = {};
        Hwa::IpAddressChangedCallback ip_changed_callback = {};
        Hwa::PacketCallback           packet_callback     = {};
        std::atomic<size_t>           queries             = 0;
        std::atomic<size_t>           probes              = 0;
        std::atomic<Peers::Address>   proposed_address    = {};
        std::atomic<bool>             alias_enabled       = false;
        std::atomic<size_t>           announcements       = 0;
        std::atomic<size_t>           goodbyes            = 0;
        std::atomic<Peers::Address>   announced_address   = {};
        bool                          alias_result        = true;
        bool                          query_result        = true;
        bool                          probe_result        = true;
        bool                          hostname_result     = true;
        bool                          service_result      = true;
        size_t                        advertise_count     = 0;
        size_t                        advertise_fail_at   = 0;

        /**
         * @brief Returns the configured test serial number suffix.
         *
         * @return Serial suffix text.
         */
        std::string_view serial_number() override
        {
            return serial;
        }

        /**
         * @brief Copies the configured test IPv4 address.
         *
         * @param buffer Destination buffer.
         *
         * @return IPv4 address text, or an empty view if it does not fit.
         */
        std::string_view ip_address(std::span<char> buffer) override
        {
            if (ip_address_value.size() >= buffer.size())
            {
                return {};
            }

            std::fill(buffer.begin(), buffer.end(), '\0');
            std::copy(ip_address_value.begin(), ip_address_value.end(), buffer.begin());

            return std::string_view(buffer.data(), ip_address_value.size());
        }

        /**
         * @brief Stores the callback used by tests to emulate IP changes.
         *
         * @param callback Callback to store.
         */
        void register_ip_address_changed_callback(Hwa::IpAddressChangedCallback callback) override
        {
            ip_changed_callback = std::move(callback);
        }

        /**
         * @brief Stores the hostname requested by the mDNS backend.
         *
         * @param hostname Hostname without the `.local` suffix.
         *
         * @return Configured test result.
         */
        bool set_hostname(std::string_view hostname) override
        {
            this->hostname = std::string(hostname);

            return hostname_result;
        }

        /**
         * @brief Stores the requested generic DNS-SD service instance name.
         *
         * @param instance Service instance name.
         * @param buffer DNS-SD record instance storage.
         * @param service_port DNS-SD record port storage.
         * @param port Service port in host byte order.
         *
         * @return Configured test result.
         */
        bool advertise_service(std::string_view instance,
                               std::span<char>  buffer,
                               uint16_t&        service_port,
                               const uint16_t   port) override
        {
            advertise_count++;

            if ((advertise_fail_at != 0U) && (advertise_count == advertise_fail_at))
            {
                return false;
            }

            service_instance = std::string(instance);

            if (instance.size() >= buffer.size())
            {
                return false;
            }

            std::fill(buffer.begin(), buffer.end(), '\0');
            std::copy(instance.begin(), instance.end(), buffer.begin());

            service_port = port;

            return service_result;
        }

        /**
         * @brief Triggers the stored IP-change callback.
         */
        void trigger_ip_change()
        {
            if (ip_changed_callback)
            {
                ip_changed_callback();
            }
        }

        /**
         * @brief Stores the callback used by tests to emulate incoming mDNS packets.
         *
         * @param callback Callback to store.
         */
        void register_packet_callback(PacketCallback callback) override
        {
            packet_callback = std::move(callback);
        }

        /**
         * @brief Simulates a query with the configured result.
         *
         * @return `true` if a packet callback is registered and the simulated query succeeds.
         */
        bool query() override
        {
            if (!packet_callback)
            {
                return false;
            }

            ++queries;

            return query_result;
        }

        /**
         * @brief Records an ownership probe without sending a packet.
         *
         * @param local Proposed IPv4 address in network byte order.
         *
         * @return Configured probe result, or `false` if no listener is registered.
         */
        bool probe(Peers::Address local) override
        {
            if (!packet_callback)
            {
                return false;
            }

            proposed_address = local;

            ++probes;

            return probe_result;
        }

        /**
         * @brief Tracks whether the responder answers for the shared name.
         *
         * @param enabled `true` to claim the shared hostname, `false` to release it.
         *
         * @return `true` if the requested alias state was accepted.
         */
        bool set_alias(bool enabled) override
        {
            alias_enabled = enabled && alias_result;

            return !enabled || alias_result;
        }

        /**
         * @brief Records announcements and withdrawals without sending packets.
         *
         * @param local Local IPv4 address in network byte order.
         * @param ttl Record lifetime in seconds, or zero to withdraw it.
         */
        void announce_alias(Peers::Address local, uint32_t ttl) override
        {
            announced_address = local;

            if (ttl)
            {
                ++announcements;
            }
            else
            {
                ++goodbyes;
            }
        }

        /**
         * @brief Simulates delivery by the mDNS dispatcher.
         *
         * @param packet Packet available for the duration of the callback.
         */
        void deliver(std::span<const uint8_t> packet)
        {
            if (packet_callback)
            {
                packet_callback(packet);
            }
        }
    };
}    // namespace opendeck::firmware::protocol::mdns
