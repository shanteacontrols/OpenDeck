/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/peers/peers.h"
#include "firmware/src/protocol/mdns/packet/internal.h"
#include "firmware/src/protocol/mdns/services/common.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/dns_resolve.h>
#include <zephyr/sys/byteorder.h>

#include <algorithm>
#include <cstring>

using namespace opendeck::firmware::protocol::mdns;
using namespace opendeck::firmware::protocol::mdns::internal;

namespace
{
    LOG_MODULE_REGISTER(mdns_peers, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT

    constexpr std::string_view HOST_SUFFIX       = ".local";
    constexpr size_t           SRV_TARGET_OFFSET = 6;    // Priority, weight and port.
    constexpr uint8_t          LOOPBACK_PREFIX   = 127;
    constexpr uint8_t          MULTICAST_PREFIX  = 224;
    // Bound per-packet stack usage independently of the persistent peer table.
    constexpr size_t MAX_RECORDS = 32;

    /**
     * @brief Searches the length-prefixed TXT strings for the WebSocket configuration path.
     *
     * @param packet Raw mDNS datagram.
     * @param record Resource record to inspect.
     *
     * @return `true` if the TXT data advertises the configuration path.
     */
    bool has_config_path(Packet packet, const Record& record)
    {
        for (auto pos = record.data; pos < record.end;)
        {
            const auto length = packet[pos++];

            if (pos + length > record.end)
            {
                return false;
            }

            if (length == WEBSOCKETS_TXT[0] && !memcmp(&packet[pos], WEBSOCKETS_TXT + 1, length))
            {
                return true;
            }

            pos += length;
        }

        return false;
    }
}    // namespace

// OpenDeck sends all four records in one datagram. Zephyr's resolver callbacks
// omit the owner names we need to match records when several devices reply.
// Read the packet directly and follow the names regardless of record order.
//
// Type   Owner                         Value
// PTR    _opendeck._tcp.local           a._opendeck._tcp.local
// SRV    a._opendeck._tcp.local         deck-a.local, port 80
// TXT    a._opendeck._tcp.local         path=/config
// A      deck-a.local                   192.168.1.10
void Peers::receive(Packet packet, std::string_view self, Address local, int64_t now)
{
    if (packet.size() < HEADER ||
        (sys_get_be16(&packet[2]) & (RESPONSE | OPCODE_TRUNCATION_RCODE)) != RESPONSE)
    {
        return;
    }

    // Skip any questions echoed in the reply. Each has a name, type and class.
    size_t pos = HEADER;
    Name   name;

    for (size_t i = 0; i < sys_get_be16(&packet[4]); ++i)
    {
        if (!name.read(packet, pos) || pos + QUESTION_FIELDS_SIZE > packet.size())
        {
            return;
        }

        pos += QUESTION_FIELDS_SIZE;
    }

    // Index the answer, authority and additional sections together. The address
    // can appear in a different section from the service that refers to it.
    std::array<Record, MAX_RECORDS> records = {};
    const size_t                    count   = sys_get_be16(&packet[6]) + sys_get_be16(&packet[8]) + sys_get_be16(&packet[10]);

    if (count > records.size())
    {
        return;
    }

    auto answers = std::span(records).first(count);

    for (auto& rr : answers)
    {
        if (!rr.read(packet, name, pos))
        {
            return;
        }
    }

    expire(now);

    // Each PTR for the shared service type names one candidate instance.
    for (const auto& ptr : answers)
    {
        if (ptr.type != DNS_QUERY_TYPE_PTR || !ptr.matches(packet, SERVICE) || !ptr.target(packet, name))
        {
            continue;
        }

        const auto instance = name.view();

        if (instance.substr(instance.find('.') + 1) != SERVICE)
        {
            continue;
        }

        // Both the endpoint (SRV) and configuration path (TXT) must belong
        // to this instance, even if another device advertises the same path.
        const Record* srv = nullptr;
        const Record* txt = nullptr;

        for (const auto& rr : answers)
        {
            if (rr.type == DNS_QUERY_TYPE_SRV && rr.matches(packet, instance))
            {
                srv = &rr;
            }

            if (rr.type == DNS_QUERY_TYPE_TXT && rr.matches(packet, instance) && has_config_path(packet, rr))
            {
                txt = &rr;
            }
        }

        // We are done with instance. Reuse its backing buffer for the SRV
        // target hostname, which can differ from the service instance name.
        if (!srv || !txt || !srv->target(packet, name, SRV_TARGET_OFFSET))
        {
            continue;
        }

        const auto host = name.view();
        Peer       peer;

        if (host.size() <= HOST_SUFFIX.size() || !host.ends_with(HOST_SUFFIX) || host.size() >= peer.hostname.size() || host == self || host.front() == '-' || host[host.size() - HOST_SUFFIX.size() - 1] == '-' ||
            host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != host.size() - HOST_SUFFIX.size())
        {
            continue;
        }

        peer.port = sys_get_be16(&packet[srv->data + 4]);

        if (!peer.port)
        {
            continue;
        }

        std::copy(host.begin(), host.end(), peer.hostname.begin());

        // Only an A record owned by deck-a.local can supply its IP address.
        // An address for deck-b.local may appear first in the same reply.
        for (const auto& rr : answers)
        {
            if (rr.type != DNS_QUERY_TYPE_A || rr.end - rr.data != peer.address.size() || !rr.matches(packet, host))
            {
                continue;
            }

            std::copy_n(&packet[rr.data], peer.address.size(), peer.address.begin());

            if (peer.address == local || !peer.address[0] || peer.address[0] == LOOPBACK_PREFIX || peer.address[0] >= MULTICAST_PREFIX)
            {
                continue;
            }

            // The endpoint depends on all four records. A zero TTL on any
            // of them is a goodbye and causes update() to remove the peer.
            const int64_t lifetime = std::min({ ptr.ttl, srv->ttl, txt->ttl, rr.ttl, MAX_AGE_SECONDS });
            peer.expires           = now + lifetime * MSEC_PER_SEC;

            update(peer, now);
            break;
        }
    }
}

void Peers::remove(size_t index)
{
    LOG_INF("Peer expired: %s", _entries[index].hostname.data());

    _entries[index] = _entries[--_size];
}

void Peers::expire(int64_t now)
{
    for (auto i = _size; i > 0; --i)
    {
        if (_entries[i - 1].expires <= now)
        {
            remove(i - 1);
        }
    }
}

void Peers::update(const Peer& peer, int64_t now)
{
    size_t i = 0;

    while (i < _size && _entries[i].hostname != peer.hostname)
    {
        ++i;
    }

    if (peer.expires <= now)
    {
        if (i < _size)
        {
            remove(i);
        }

        return;
    }

    if (i == CAPACITY)
    {
        return;
    }

    if (i == _size || _entries[i].address != peer.address || _entries[i].port != peer.port)
    {
        const auto& ip = peer.address;

        LOG_INF("Peer %s: %s %u.%u.%u.%u:%u", i == _size ? "added" : "updated", peer.hostname.data(), ip[0], ip[1], ip[2], ip[3], peer.port);
    }

    if (i == _size)
    {
        ++_size;
    }

    _entries[i] = peer;
}
