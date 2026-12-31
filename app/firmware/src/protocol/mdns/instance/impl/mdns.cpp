/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/instance/impl/mdns.h"
#include "firmware/src/protocol/mdns/packet/alias.h"
#include "common/src/protocols/websockets/shared/common.h"
#include "firmware/src/signaling/signaling.h"
#include "firmware/src/util/configurable/configurable.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/random/random.h>

#include <algorithm>

using namespace opendeck::firmware::protocol::mdns;
using namespace opendeck::firmware;

namespace
{
    LOG_MODULE_REGISTER(mdns, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT

    /** @brief Time to accept answers after each query. */
    constexpr int WINDOW_MS = 1000;

    // RFC 6762 sections 8.1 to 8.3.
    constexpr uint8_t  PROBE_COUNT              = 3;
    constexpr uint32_t PROBE_INTERVAL_MS        = 250;
    constexpr uint32_t PROBE_RETRY_MS           = 1000;
    constexpr uint32_t ANNOUNCEMENT_INTERVAL_MS = 1000;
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
    , _alias_work([this]()
                  {
                      run_alias_work();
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

    _hwa.register_packet_callback(
        [this](std::span<const uint8_t> packet)
        {
            handle_packet(packet);
        });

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
    {
        zlibs::utils::misc::LockGuard guard(_discovery_mutex);
        _enabled = false;

        reset_discovery();
    }

    // Both operations can wait for callbacks that take the discovery mutex.
    _alias_work.cancel();
    _hwa.register_packet_callback({});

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
    _alias_due.reset();

    if (_owns_alias)
    {
        _hwa.set_alias(false);

        _owns_alias = false;

        // A goodbye refers to the previous address. If the link is already
        // down, clients will have to wait for the short alias TTL to expire.
        _hwa.announce_alias(_local, 0);
    }

    _reply_deadline = 0;
    _name[0]        = 0;

    _peers.expire(INT64_MAX);
}

void Mdns::update_discovery(const opendeck::common::protocols::mdns::NetworkIdentity& identity)
{
    zlibs::utils::misc::LockGuard guard(_discovery_mutex);

    if (!_enabled)
    {
        return;
    }

    Peers::Address local = {};

    if (identity.name.empty() || identity.name.size() >= _name.size() || identity.ip_address.empty() ||
        net_addr_pton(NET_AF_INET, _ip_address.data(), local.data()) != 0)
    {
        reset_discovery();

        return;
    }

    // Repeated notifications for the same address must not withdraw a live alias.
    if (_local == local && identity.name == std::string_view(_name.data()))
    {
        return;
    }

    reset_discovery();

    _local = local;

    std::copy(identity.name.begin(), identity.name.end(), _name.begin());

    _name[identity.name.size()] = 0;
}

size_t Mdns::discover(std::span<Peer> output)
{
    zlibs::utils::misc::LockGuard guard(_discovery_mutex);

    if (!_name[0] || output.empty())
    {
        return 0;
    }

    // Send a query only on request. For one second after a successful
    // query, return the results so far without sending another query.
    const auto now = k_uptime_get();

    if (now >= _reply_deadline)
    {
        if (!_hwa.query())
        {
            return 0;
        }

        _reply_deadline = k_uptime_get() + WINDOW_MS;
    }

    // Return immediately. Replies to this query appear on the next poll.
    output.front() = Peer{ .hostname = _name, .address = _local, .port = opendeck::common::protocols::websockets::DEFAULT_PORT };

    _peers.expire(now);

    const auto peers = _peers.entries();
    const auto count = std::min(peers.size(), output.size() - 1);

    std::copy_n(peers.begin(), count, output.begin() + 1);

    return 1 + count;
}

void Mdns::handle_packet(std::span<const uint8_t> packet)
{
    zlibs::utils::misc::LockGuard guard(_discovery_mutex);

    if (!_name[0])
    {
        return;
    }

    handle_alias_packet(packet);

    // Zephyr forwards mDNS questions and answers even when discovery is idle.
    // Only accept peer replies within one second of our last successful query.
    const auto now = k_uptime_get();

    if (now < _reply_deadline)
    {
        _peers.receive(packet, _name.data(), _local, now);
    }
}

void Mdns::handle_alias_packet(std::span<const uint8_t> packet)
{
    if (_owns_alias)
    {
        // Zephyr already answers lookups and competing probes. A different
        // live answer means two owners, for example after networks merge.
        // Stop answering and probe again so that only one board keeps the name.
        if (alias::has_other_owner(packet, _local))
        {
            _hwa.set_alias(false);

            _owns_alias  = false;
            _probes_sent = 0;

            schedule_alias_work(PROBE_RETRY_MS);
        }

        return;
    }

    if (!_alias_due)
    {
        // A custom hostname of "opendeck" already makes Zephyr answer for this name.
        if (alias::is_lookup(packet) && std::string_view(_name.data()) != alias::HOSTNAME)
        {
            _probes_sent = 0;

            schedule_alias_work(sys_rand32_get() % (PROBE_INTERVAL_MS + 1));
        }

        return;
    }

    // Repeated lookups must not restart a sequence already in progress.
    if (alias::has_other_owner(packet, _local))
    {
        _alias_due.reset();
    }
    else if (_probes_sent && alias::should_defer(packet, _local))
    {
        // Give the other board a second to finish. If it disappears before
        // announcing the name, start again with a full set of probes.
        _probes_sent = 0;

        schedule_alias_work(PROBE_RETRY_MS);
    }
}

void Mdns::schedule_alias_work(uint32_t delay_ms)
{
    _alias_due = k_uptime_get() + delay_ms;

    if (!_alias_work.reschedule(delay_ms))
    {
        _alias_due.reset();
    }
}

void Mdns::run_alias_work()
{
    zlibs::utils::misc::LockGuard guard(_discovery_mutex);

    // Work may already be queued when a reply cancels the attempt or a
    // competing probe moves the deadline. Ignore that earlier wakeup.
    if (!_alias_due || k_uptime_get() < *_alias_due)
    {
        return;
    }

    _alias_due.reset();

    if (_owns_alias)
    {
        // Repeat the announcement once in case the first multicast was lost.
        _hwa.announce_alias(_local, CONFIG_PROJECT_PROTOCOL_MDNS_ALIAS_TTL);
        return;
    }

    // The third probe's response window has elapsed without another owner.
    if (_probes_sent == PROBE_COUNT)
    {
        if (_hwa.set_alias(true))
        {
            _owns_alias = true;

            _hwa.announce_alias(_local, CONFIG_PROJECT_PROTOCOL_MDNS_ALIAS_TTL);
            schedule_alias_work(ANNOUNCEMENT_INTERVAL_MS);
        }

        return;
    }

    if (_hwa.probe(_local))
    {
        ++_probes_sent;
        schedule_alias_work(PROBE_INTERVAL_MS);
    }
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
