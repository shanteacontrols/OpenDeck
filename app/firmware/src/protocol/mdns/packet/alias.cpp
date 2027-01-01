/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/packet/alias.h"
#include "firmware/src/protocol/mdns/packet/internal.h"
#include "common/src/protocols/mdns/shared/common.h"

#include <zephyr/net/dns_resolve.h>
#include <zephyr/sys/byteorder.h>

#include <algorithm>

using namespace opendeck::firmware::protocol::mdns;
using namespace opendeck::firmware::protocol::mdns::internal;

namespace
{
    using alias::HOSTNAME;
    using opendeck::common::protocols::mdns::HOSTNAME_PREFIX;
    using opendeck::common::protocols::mdns::LOCAL_DOMAIN;

    constexpr size_t NAME_SIZE           = 1 + HOSTNAME_PREFIX.size() + 1 + LOCAL_DOMAIN.size() + 1;
    constexpr size_t ADDRESS_FIELDS_SIZE = RECORD_FIELDS_SIZE + sizeof(uint32_t);

    constexpr size_t  FLAGS_OFFSET            = 2;
    constexpr size_t  QUESTION_COUNT_OFFSET   = 4;
    constexpr size_t  ANSWER_COUNT_OFFSET     = 6;
    constexpr size_t  AUTHORITY_COUNT_OFFSET  = 8;
    constexpr size_t  ADDITIONAL_COUNT_OFFSET = 10;
    constexpr uint8_t LOOPBACK_PREFIX         = 127;
    constexpr uint8_t MULTICAST_PREFIX        = 224;

    enum class Query
    {
        Lookup,
        Probe
    };

    /**
     * @brief Checks the query and advances pos past all questions to the first record.
     *
     * @param packet Raw mDNS datagram.
     * @param expected Expected DNS query kind.
     * @param pos Packet cursor advanced past the question section.
     *
     * @return `true` if the packet contains a matching query.
     */
    bool read_query(Packet packet, Query expected, size_t& pos)
    {
        if (packet.size() < HEADER || (sys_get_be16(&packet[FLAGS_OFFSET]) & (RESPONSE | OPCODE_TRUNCATION_RCODE)) != 0)
        {
            return false;
        }

        // A board probing for ownership also asks about opendeck.local, but
        // includes its proposed address in the authority section.
        const auto query = sys_get_be16(&packet[AUTHORITY_COUNT_OFFSET]) ? Query::Probe : Query::Lookup;

        if (query != expected)
        {
            return false;
        }

        // A single packet can ask about several names. Check the entire
        // question section so a malformed question invalidates the query.
        const auto count = sys_get_be16(&packet[QUESTION_COUNT_OFFSET]);
        bool       found = false;
        Name       name;

        for (size_t i = 0; i < count; ++i)
        {
            if (!name.read(packet, pos) || pos + QUESTION_FIELDS_SIZE > packet.size())
            {
                return false;
            }

            const auto type        = sys_get_be16(&packet[pos]);
            const auto query_class = sys_get_be16(&packet[pos + 2]) & CLASS_MASK;
            pos += QUESTION_FIELDS_SIZE;

            // An IPv6-only question cannot compete with our proposed IPv4 address.
            const bool asks_for_ipv4 = type == DNS_QUERY_TYPE_A || type == DNS_QUERY_TYPE_ANY;

            if (query_class == INTERNET_CLASS && name.view() == HOSTNAME &&
                (asks_for_ipv4 || (query == Query::Lookup && type == DNS_QUERY_TYPE_AAAA)))
            {
                found = true;
            }
        }

        return found;
    }

    /**
     * @brief Checks for a live IPv4 address belonging to the shared hostname.
     *
     * @param packet Raw mDNS datagram.
     * @param name Decoded record name.
     * @param record Resource record to inspect.
     *
     * @return `true` if the record describes the shared alias address.
     */
    bool is_alias_address(Packet packet, const Name& name, const Record& record)
    {
        if (name.view() != HOSTNAME || record.type != DNS_QUERY_TYPE_A || !record.ttl || record.end - record.data != sizeof(uint32_t))
        {
            return false;
        }

        const auto prefix = packet[record.data];

        return prefix && prefix != LOOPBACK_PREFIX && prefix < MULTICAST_PREFIX;
    }

    /**
     * @brief Writes the two DNS labels and the terminating root label.
     *
     * @param name Destination for the wire-encoded hostname.
     */
    void write_name(std::span<uint8_t, NAME_SIZE> name)
    {
        size_t pos = 0;

        for (const auto label : { HOSTNAME_PREFIX, LOCAL_DOMAIN })
        {
            name[pos++] = static_cast<uint8_t>(label.size());

            std::copy(label.begin(), label.end(), &name[pos]);

            pos += label.size();
        }

        name[pos] = 0;
    }

    /**
     * @brief Writes the A record fields following the full name or a compression pointer.
     *
     * @param fields Destination for the encoded resource record fields.
     * @param local Local IPv4 address in network byte order.
     * @param record_class DNS class field including any cache-flush flag.
     * @param ttl Record lifetime in seconds, or zero to withdraw it.
     */
    void write_address(std::span<uint8_t, ADDRESS_FIELDS_SIZE> fields, std::array<uint8_t, 4> local, uint16_t record_class, uint32_t ttl)
    {
        sys_put_be16(DNS_QUERY_TYPE_A, fields.data());
        sys_put_be16(record_class, &fields[2]);
        sys_put_be32(ttl, &fields[4]);
        sys_put_be16(local.size(), &fields[RECORD_LENGTH_OFFSET]);
        std::copy(local.begin(), local.end(), fields.begin() + RECORD_FIELDS_SIZE);
    }
}    // namespace

alias::Probe alias::make_probe(std::array<uint8_t, 4> local)
{
    constexpr uint16_t NAME_POINTER    = 0xc000;
    constexpr size_t   QUESTION_FIELDS = HEADER + NAME_SIZE;
    constexpr size_t   AUTHORITY       = QUESTION_FIELDS + QUESTION_FIELDS_SIZE;

    static_assert(AUTHORITY + sizeof(uint16_t) + ADDRESS_FIELDS_SIZE == PROBE_SIZE);

    Probe packet = {};

    sys_put_be16(1, &packet[QUESTION_COUNT_OFFSET]);
    sys_put_be16(1, &packet[AUTHORITY_COUNT_OFFSET]);

    // Zephyr's listener is bound to 224.0.0.251. Leave the unicast-response
    // bit clear so an existing owner replies on the multicast group we hear.
    write_name(std::span(packet).subspan<HEADER, NAME_SIZE>());
    sys_put_be16(DNS_QUERY_TYPE_ANY, &packet[QUESTION_FIELDS]);
    sys_put_be16(INTERNET_CLASS, &packet[QUESTION_FIELDS + 2]);

    // Other boards probing at the same time compare proposed addresses.
    // The record refers back to the name immediately after the DNS header.
    sys_put_be16(NAME_POINTER | HEADER, &packet[AUTHORITY]);
    write_address(std::span(packet).last<ADDRESS_FIELDS_SIZE>(), local, INTERNET_CLASS, CONFIG_PROJECT_PROTOCOL_MDNS_ALIAS_TTL);

    return packet;
}

alias::Announcement alias::make_announcement(std::array<uint8_t, 4> local, uint32_t ttl)
{
    constexpr uint16_t AUTHORITATIVE = 0x0400;
    constexpr uint16_t CACHE_FLUSH   = 0x8000;

    static_assert(HEADER + NAME_SIZE + ADDRESS_FIELDS_SIZE == ANNOUNCEMENT_SIZE);

    Announcement packet = {};

    sys_put_be16(RESPONSE | AUTHORITATIVE, &packet[FLAGS_OFFSET]);
    sys_put_be16(1, &packet[ANSWER_COUNT_OFFSET]);

    // There is no question to point back to. The answer carries the full name.
    write_name(std::span(packet).subspan<HEADER, NAME_SIZE>());
    write_address(std::span(packet).last<ADDRESS_FIELDS_SIZE>(), local, INTERNET_CLASS | CACHE_FLUSH, ttl);

    return packet;
}

bool alias::is_lookup(std::span<const uint8_t> packet)
{
    size_t pos = HEADER;

    return read_query(packet, Query::Lookup, pos);
}

bool alias::should_defer(std::span<const uint8_t> packet, std::array<uint8_t, 4> local)
{
    size_t pos = HEADER;

    if (!read_query(packet, Query::Probe, pos))
    {
        return false;
    }

    // Only the authority section contains proposed addresses. Skip any
    // cached answers before it and ignore additional records after it.
    const size_t answers       = sys_get_be16(&packet[ANSWER_COUNT_OFFSET]);
    const size_t authority_end = answers + sys_get_be16(&packet[AUTHORITY_COUNT_OFFSET]);
    const size_t count         = authority_end + sys_get_be16(&packet[ADDITIONAL_COUNT_OFFSET]);
    const auto   ours          = sys_get_be32(local.data());
    bool         defer         = false;
    Name         name;

    for (size_t i = 0; i < count; ++i)
    {
        Record record = {};

        if (!record.read(packet, name, pos))
        {
            return false;
        }

        if (i < answers || i >= authority_end || !is_alias_address(packet, name, record))
        {
            continue;
        }

        // RFC 6762 section 8.2 compares the addresses in network byte order.
        // We propose one address, so the lowest competing address is compared
        // with ours first. An echo of our own probe is a tie.
        const auto proposed = sys_get_be32(&packet[record.data]);

        if (proposed < ours)
        {
            return false;
        }

        if (proposed > ours)
        {
            defer = true;
        }
    }

    return defer;
}

bool alias::has_other_owner(std::span<const uint8_t> packet, std::array<uint8_t, 4> local)
{
    // Questions can contain cached answers or proposed addresses. Only a
    // response tells us that a device is advertising the name.
    if (packet.size() < HEADER || (sys_get_be16(&packet[FLAGS_OFFSET]) & (RESPONSE | OPCODE_TRUNCATION_RCODE)) != RESPONSE)
    {
        return false;
    }

    // Some responders echo the questions before the first record.
    size_t     pos = HEADER;
    Name       name;
    const auto questions = sys_get_be16(&packet[QUESTION_COUNT_OFFSET]);

    for (size_t i = 0; i < questions; ++i)
    {
        if (!name.read(packet, pos) || pos + QUESTION_FIELDS_SIZE > packet.size())
        {
            return false;
        }

        pos += QUESTION_FIELDS_SIZE;
    }

    // The address can be a direct answer or an additional record.
    const size_t answers          = sys_get_be16(&packet[ANSWER_COUNT_OFFSET]);
    const size_t additional_start = answers + sys_get_be16(&packet[AUTHORITY_COUNT_OFFSET]);
    const size_t count            = additional_start + sys_get_be16(&packet[ADDITIONAL_COUNT_OFFSET]);
    bool         found            = false;

    for (size_t i = 0; i < count; ++i)
    {
        Record record = {};

        if (!record.read(packet, name, pos))
        {
            return false;
        }

        if (i >= answers && i < additional_start)
        {
            continue;
        }

        // A zero TTL withdraws the address. We can also receive our own
        // multicast announcement, which must not make us give up the name.
        if (is_alias_address(packet, name, record) && !std::equal(local.begin(), local.end(), &packet[record.data]))
        {
            found = true;
        }
    }

    return found;
}
