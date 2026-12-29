/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/peers/peers.h"
#include "firmware/src/protocol/mdns/services/common.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/dns_resolve.h>
#include <zephyr/sys/byteorder.h>

#include <algorithm>
#include <cstring>

using namespace opendeck::firmware::protocol::mdns;

namespace
{
    LOG_MODULE_REGISTER(mdns_peers, CONFIG_OPENDECK_LOG_LEVEL);    // NOLINT

    constexpr std::string_view SERVICE              = "_opendeck._tcp.local";
    constexpr std::string_view HOST_SUFFIX          = ".local";
    constexpr size_t           MAX_LABEL_SIZE       = 63;
    constexpr size_t           MAX_NAME_STEPS       = 32;
    constexpr uint8_t          POINTER_MASK         = 0xc0;
    constexpr uint8_t          OFFSET_MASK          = 0x3f;
    constexpr size_t           QUESTION_FIELDS_SIZE = 4;
    constexpr size_t           RECORD_FIELDS_SIZE   = 10;
    constexpr size_t           RECORD_LENGTH_OFFSET = 8;
    constexpr uint16_t         CLASS_MASK           = 0x7fff;    // Ignore the cache-flush bit.
    constexpr size_t           SRV_TARGET_OFFSET    = 6;         // Priority, weight and port.
    constexpr uint8_t          LOOPBACK_PREFIX      = 127;
    constexpr uint8_t          MULTICAST_PREFIX     = 224;
    constexpr size_t           HEADER               = 12;
    // Bound per-packet stack usage independently of the persistent peer table.
    constexpr size_t MAX_RECORDS = 32;
    // Allow several missed queries, even if a service advertises an hours-long TTL.
    constexpr uint32_t MAX_AGE_SECONDS         = 15;
    constexpr uint16_t RESPONSE                = 0x8000;
    constexpr uint16_t OPCODE_TRUNCATION_RCODE = 0x7a0f;
    using Packet                               = std::span<const uint8_t>;

    // OpenDeck instances and hostnames each have a single label before their suffix.
    struct Name
    {
        std::array<char, MAX_LABEL_SIZE + 1 + SERVICE.size()> data{};
        size_t                                                length = 0;

        std::string_view view() const
        {
            return { data.data(), length };
        }

        /**
         * @brief Decodes a DNS name and folds ASCII letters to lowercase.
         *
         * @param packet Datagram containing the name and any compression targets.
         * @param pos On success, advances past the encoded name in the original stream.
         *
         * @return `true` if the complete name fits and all labels are valid.
         */
        bool read(Packet packet, size_t& pos)
        {
            length        = 0;
            size_t cursor = pos;
            bool   jumped = false;
            // Each compression pointer must reference an earlier name, never itself.
            size_t limit = pos;
            for (size_t steps = 0; steps < MAX_NAME_STEPS && cursor < packet.size(); ++steps)
            {
                const auto n = packet[cursor++];
                if ((n & POINTER_MASK) == POINTER_MASK)
                {
                    if (cursor >= packet.size())
                    {
                        return false;
                    }
                    const size_t offset = ((n & OFFSET_MASK) << 8) | packet[cursor++];
                    if (offset < HEADER || offset >= limit)
                    {
                        return false;
                    }
                    // A pointer replaces the rest of the name. The caller resumes just
                    // after this first pointer while cursor follows the shared suffix.
                    if (!jumped)
                    {
                        pos = cursor;
                    }
                    jumped = true;
                    limit = cursor = offset;
                    continue;
                }
                if (!n)
                {
                    if (!jumped)
                    {
                        pos = cursor;
                    }
                    return true;
                }
                if (n > MAX_LABEL_SIZE || cursor + n > packet.size() || length + (length != 0) + n > data.size())
                {
                    return false;
                }
                if (length)
                {
                    data[length++] = '.';
                }
                for (size_t i = 0; i < n; ++i)
                {
                    const auto c = packet[cursor++];
                    if (c < ' ' || c > '~' || c == '.')
                    {
                        return false;
                    }
                    data[length++] = static_cast<char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
                }
            }
            return false;
        }
    };

    /**
     * @brief Tracks a DNS record by byte offset so we can decode names on demand.
     *
     * The owner is the name this record describes. For an A record mapping
     * deck-a.local to 192.168.1.10, owner points to the encoded hostname and
     * [data, end) spans the four IPv4 address bytes in the same packet.
     */
    struct Record
    {
        size_t   owner;
        size_t   data;
        size_t   end;
        uint16_t type;
        uint32_t ttl;

        /** @brief Checks whether this record describes the expected name. */
        bool matches(Packet packet, std::string_view expected) const
        {
            Name name;
            auto pos = owner;
            return name.read(packet, pos) && name.view() == expected;
        }

        /** @brief Reads the name stored in the record's value, skipping the numeric fields for SRV. */
        bool target(Packet packet, Name& name, size_t skip = 0) const
        {
            auto pos = data + skip;
            return pos < end && name.read(packet, pos) && pos == end;
        }

        /** @brief Searches the length-prefixed TXT strings for the WebSocket configuration path. */
        bool config_path(Packet packet) const
        {
            for (auto pos = data; pos < end;)
            {
                const auto length = packet[pos++];
                if (pos + length > end)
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
    };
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
    std::array<Record, MAX_RECORDS> records{};
    const size_t                    count = sys_get_be16(&packet[6]) + sys_get_be16(&packet[8]) + sys_get_be16(&packet[10]);
    if (count > records.size())
    {
        return;
    }
    auto answers = std::span(records).first(count);
    for (auto& rr : answers)
    {
        rr.owner = pos;
        if (!name.read(packet, pos) || pos + RECORD_FIELDS_SIZE > packet.size())
        {
            return;
        }
        // After the owner come TYPE, CLASS, TTL and RDLENGTH, followed by the value.
        // Mark non-Internet records with type zero so the searches below skip them.
        rr.type = (sys_get_be16(&packet[pos + 2]) & CLASS_MASK) == 1 ? sys_get_be16(&packet[pos]) : 0;
        rr.ttl  = sys_get_be32(&packet[pos + 4]);
        rr.data = pos + RECORD_FIELDS_SIZE;
        rr.end  = rr.data + sys_get_be16(&packet[pos + RECORD_LENGTH_OFFSET]);
        if (rr.end > packet.size())
        {
            return;
        }
        pos = rr.end;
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
            if (rr.type == DNS_QUERY_TYPE_TXT && rr.matches(packet, instance) && rr.config_path(packet))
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
