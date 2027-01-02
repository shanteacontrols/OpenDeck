/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/protocol/mdns/instance/impl/deps.h"
#include "firmware/src/protocol/mdns/peers/peers.h"
#include "firmware/src/protocol/base.h"
#include "firmware/src/system/shared/config.h"
#include "firmware/src/threads.h"
#include "common/src/protocols/mdns/instance/impl/mdns.h"

#include "zlibs/utils/misc/kwork_delayable.h"
#include "zlibs/utils/misc/mutex.h"

#include <array>
#include <optional>
#include <string_view>

namespace opendeck::firmware::protocol::mdns
{
    /**
     * @brief mDNS/DNS-SD discovery backend.
     */
    class Mdns : public protocol::Base, public Discovery
    {
        public:
        /**
         * @brief Constructs the discovery backend.
         *
         * @param hwa Platform hooks for advertising and peer discovery.
         * @param services DNS-SD service descriptors advertised by firmware mDNS.
         * @param database Device-wide database settings used by mDNS.
         */
        Mdns(Hwa& hwa, Services& services, Database& database);

        /**
         * @brief Configures the mDNS hostname and WebSockets service advertisement.
         *
         * @return `true` if discovery was configured, otherwise `false`.
         */
        bool init() override;

        /**
         * @brief Stops probing and peer discovery and leaves Zephyr's mDNS responder running.
         *
         * @return Always `true`.
         */
        bool deinit() override;

        /**
         * @brief Requests a scan and copies the current list without waiting for replies.
         *
         * @param output Storage for the local board followed by unexpired peers.
         *
         * @return Device count, or zero if discovery is unavailable or output is empty.
         */
        size_t discover(std::span<Peer> output) override;

        private:
        Hwa&                                                                         _hwa;
        opendeck::common::protocols::mdns::BaseMdns                                  _base_mdns;
        Services&                                                                    _services;
        Database&                                                                    _database;
        zlibs::utils::misc::KworkDelayable                                           _network_identity_work;
        std::array<char, opendeck::common::protocols::mdns::IPV4_ADDRESS_SIZE>       _ip_address             = {};
        std::array<uint8_t, opendeck::common::protocols::mdns::CUSTOM_HOSTNAME_SIZE> _custom_hostname        = {};
        bool                                                                         _custom_hostname_loaded = false;

        zlibs::utils::misc::Mutex                                              _discovery_mutex;
        Peers                                                                  _peers;
        Peers::Address                                                         _local          = {};
        std::array<char, opendeck::common::protocols::mdns::NETWORK_NAME_SIZE> _name           = {};
        bool                                                                   _enabled        = false;
        int64_t                                                                _reply_deadline = 0;

        // Probing and the second announcement share a timer. Once both
        // announcements have gone out, Zephyr answers queries on its own.
        bool                               _owns_alias  = false;
        std::optional<int64_t>             _alias_due   = {};
        uint8_t                            _probes_sent = 0;
        zlibs::utils::misc::KworkDelayable _alias_work;

        /**
         * @brief Withdraws the alias and clears the peer table while the caller holds the discovery lock.
         */
        void reset_discovery();

        /**
         * @brief Clears old results and saves the local identity for the next request.
         *
         * @param identity Local network identity used to exclude this device.
         */
        void update_discovery(const opendeck::common::protocols::mdns::NetworkIdentity& identity);

        /**
         * @brief Handles alias traffic independently of the peer discovery reply window.
         *
         * @param packet Raw mDNS datagram.
         */
        void handle_packet(std::span<const uint8_t> packet);

        /**
         * @brief Starts, stops or postpones probing while the caller holds the discovery lock.
         *
         * @param packet Raw mDNS datagram.
         */
        void handle_alias_packet(std::span<const uint8_t> packet);

        /**
         * @brief Schedules the next probe, ownership decision or second announcement.
         *
         * @param delay_ms Delay in milliseconds before the next step.
         */
        void schedule_alias_work(uint32_t delay_ms);

        /** @brief Sends one probe or announcement and returns without waiting for replies. */
        void run_alias_work();

        /**
         * @brief Builds the hostname used by mDNS.
         *
         * @return Hostname without `.local`, or an empty view on failure.
         */
        std::string_view make_hostname();

        /**
         * @brief Appends the stored custom hostname if one is configured.
         *
         * @return Custom hostname, or an empty view if none is configured.
         */
        std::string_view append_custom_hostname();

        /**
         * @brief Loads the custom hostname bytes from the database.
         */
        void load_custom_hostname();

        /**
         * @brief Publishes the network identity built by mDNS.
         *
         * @param identity Full `.local` name and current IPv4 address.
         */
        void publish_network_identity(const opendeck::common::protocols::mdns::NetworkIdentity& identity);

        /**
         * @brief Schedules network identity publishing outside the caller's stack context.
         */
        void schedule_network_identity_publish();

        /**
         * @brief Republishes network identity after the local IP address changes.
         */
        void handle_ip_address_changed();

        /**
         * @brief Reads one mDNS SysEx configuration value.
         *
         * @param section Global SysEx configuration section.
         * @param index Entry index within `section`.
         * @param value Output storage for the returned value.
         *
         * @return Optional status code, or empty if the section is not owned by mDNS.
         */
        std::optional<uint8_t> sys_config_get(sys::Config::Section::Global section, size_t index, uint16_t& value);

        /**
         * @brief Writes one mDNS SysEx configuration value.
         *
         * @param section Global SysEx configuration section.
         * @param index Entry index within `section`.
         * @param value Value to store.
         *
         * @return Optional status code, or empty if the section is not owned by mDNS.
         */
        std::optional<uint8_t> sys_config_set(sys::Config::Section::Global section, size_t index, uint16_t value);
    };
}    // namespace opendeck::firmware::protocol::mdns
