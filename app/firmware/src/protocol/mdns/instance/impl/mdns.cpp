/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/instance/impl/mdns.h"
#include "firmware/src/signaling/signaling.h"
#include "firmware/src/util/configurable/configurable.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/net_ip.h>

#include <algorithm>
#include <array>

using namespace opendeck::firmware::protocol::mdns;
using namespace opendeck::firmware;

namespace
{
    LOG_MODULE_REGISTER(mdns, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT

    /** @brief Time between multicast queries. */
    constexpr int QUERY_MS = 4000;
    /** @brief Time to keep the socket open after each query. */
    constexpr int    WINDOW_MS         = 1000;
    constexpr int    REPLY_POLL_MS     = 100;
    constexpr int    IDLE_POLL_MS      = 1000;
    constexpr size_t MAX_DATAGRAM_SIZE = 768;

    /** @brief Limit work per poll so other workqueue users can run during bursts. */
    constexpr size_t MAX_DATAGRAMS_PER_POLL = 8;
}    // namespace

Mdns::Mdns(Hwa& hwa, Services& services, Database& database)
    : _hwa(hwa)
    , _base_mdns(hwa)
    , _services(services)
    , _database(database)
    , _network_identity_work([this]()
                             {
                                 const auto identity = _base_mdns.network_identity(_ip_address);

                                 if (identity.name.empty())
                                 {
                                     return;
                                 }

                                 publish_network_identity(identity);
                             },
                             []()
                             {
                                 return threads::SystemWorkqueue::handle();
                             })
    , _discovery_work([this]()
                      {
                          poll_discovery();
                      },
                      []()
                      {
                          return threads::SystemWorkqueue::handle();
                      })
{
    ConfigHandler.register_config(
        // read
        sys::Config::Block::Global,
        [this](uint8_t section, size_t index, uint16_t& value)
        {
            return sys_config_get(static_cast<sys::Config::Section::Global>(section), index, value);
        },

        // write
        [this](uint8_t section, size_t index, uint16_t value)
        {
            return sys_config_set(static_cast<sys::Config::Section::Global>(section), index, value);
        });
}

bool Mdns::init()
{
    const auto hostname = make_hostname();

    if (hostname.empty())
    {
        LOG_WRN("Failed to build mDNS hostname");
        return false;
    }

    const auto identity = _base_mdns.network_identity(_ip_address);

    if (identity.name.empty())
    {
        LOG_WRN("Failed to build mDNS network name");
        return false;
    }

    if (!_base_mdns.set_hostname(hostname))
    {
        LOG_WRN("Failed to set mDNS hostname");
        return false;
    }

    for (auto* service : _services.services())
    {
        if (!_base_mdns.advertise_service(service->service(), hostname))
        {
            LOG_WRN("Failed to advertise service over mDNS");
            return false;
        }
    }

    {
        zlibs::utils::misc::LockGuard guard(_discovery_mutex);
        _enabled = true;
    }

    _base_mdns.register_ip_address_changed_callback(
        [this]()
        {
            handle_ip_address_changed();
        });

    schedule_network_identity_publish();

    return true;
}

bool Mdns::deinit()
{
    _base_mdns.register_ip_address_changed_callback({});
    _network_identity_work.cancel();
    zlibs::utils::misc::LockGuard guard(_discovery_mutex);
    _enabled = false;
    reset_discovery();
    return true;
}

std::string_view Mdns::make_hostname()
{
    const auto custom_hostname = append_custom_hostname();

    if (!custom_hostname.empty())
    {
        return custom_hostname;
    }

    return _base_mdns.default_hostname();
}

std::string_view Mdns::append_custom_hostname()
{
    load_custom_hostname();

    const auto hostname = _base_mdns.custom_hostname(_custom_hostname);

    if (!hostname.empty())
    {
        return hostname;
    }

    if (_custom_hostname.front() != '\0')
    {
        LOG_WRN("Ignoring invalid custom mDNS hostname");
    }

    return {};
}

void Mdns::load_custom_hostname()
{
    if (_custom_hostname_loaded)
    {
        return;
    }

    _custom_hostname.fill(0);

    for (size_t i = 0; i < _custom_hostname.size(); i++)
    {
        const auto value = static_cast<uint8_t>(_database.read(database::Config::Section::Common::MdnsHostname, i));

        _custom_hostname[i] = value;

        if (value == '\0')
        {
            break;
        }
    }

    _custom_hostname_loaded = true;
}

void Mdns::publish_network_identity(const opendeck::common::protocols::mdns::NetworkIdentity& identity)
{
    opendeck::common::protocols::mdns::BaseMdns::log_network_identity(identity);

    update_discovery(identity);

    signaling::publish(signaling::NetworkIdentitySignal(identity.name, identity.ip_address));
}

void Mdns::reset_discovery()
{
    _discovery_work.cancel();
    _hwa.close();
    _listening = false;
    _name[0]   = 0;
    _peers.expire(INT64_MAX);
}

void Mdns::update_discovery(const opendeck::common::protocols::mdns::NetworkIdentity& identity)
{
    zlibs::utils::misc::LockGuard guard(_discovery_mutex);
    if (!_enabled)
    {
        return;
    }
    reset_discovery();
    if (identity.name.empty() || identity.name.size() >= _name.size() || identity.ip_address.empty() ||
        net_addr_pton(NET_AF_INET, _ip_address.data(), _local.data()) != 0)
    {
        return;
    }
    std::copy(identity.name.begin(), identity.name.end(), _name.begin());
    _name[identity.name.size()] = 0;
    _next_query                 = 0;
    _discovery_work.reschedule(0);
}

size_t Mdns::copy_peers(std::span<Peer> output)
{
    zlibs::utils::misc::LockGuard guard(_discovery_mutex);
    _peers.expire(k_uptime_get());
    const auto peers = _peers.entries();
    const auto count = std::min(peers.size(), output.size());
    std::copy_n(peers.begin(), count, output.begin());
    return count;
}

void Mdns::poll_discovery()
{
    zlibs::utils::misc::LockGuard guard(_discovery_mutex);
    if (!_name[0])
    {
        return;
    }

    const auto now = k_uptime_get();
    _peers.expire(now);
    if (now >= _next_query)
    {
        _next_query = now + QUERY_MS;
        _listening  = _hwa.query();
    }
    else if (_listening)
    {
        std::array<uint8_t, MAX_DATAGRAM_SIZE> packet{};
        for (size_t i = 0; i < MAX_DATAGRAMS_PER_POLL; ++i)
        {
            const auto bytes = _hwa.receive(packet);
            if (!bytes)
            {
                break;
            }
            _peers.receive(std::span(packet).first(bytes), _name.data(), _local, now);
        }
        if (now >= _next_query - QUERY_MS + WINDOW_MS)
        {
            _hwa.close();
            _listening = false;
        }
    }
    _discovery_work.reschedule(_listening ? REPLY_POLL_MS : IDLE_POLL_MS);
}

void Mdns::schedule_network_identity_publish()
{
    _network_identity_work.reschedule(0);
}

void Mdns::handle_ip_address_changed()
{
    schedule_network_identity_publish();
}

std::optional<uint8_t> Mdns::sys_config_get(sys::Config::Section::Global section, size_t index, uint16_t& value)
{
    if (section != sys::Config::Section::Global::MdnsHostname)
    {
        return {};
    }

    value = _custom_hostname[index];
    return sys::Config::Status::Ack;
}

std::optional<uint8_t> Mdns::sys_config_set(sys::Config::Section::Global section, size_t index, uint16_t value)
{
    if (section != sys::Config::Section::Global::MdnsHostname)
    {
        return {};
    }

    auto result = _database.update(database::Config::Section::Common::MdnsHostname, index, value)
                      ? sys::Config::Status::Ack
                      : sys::Config::Status::ErrorWrite;

    if (result == sys::Config::Status::Ack)
    {
        _custom_hostname[index] = static_cast<uint8_t>(value);
        _custom_hostname_loaded = true;
    }

    return result;
}
