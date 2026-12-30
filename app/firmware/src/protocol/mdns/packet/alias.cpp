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
    constexpr std::string_view HOSTNAME                = "opendeck.local";
    constexpr size_t           FLAGS_OFFSET            = 2;
    constexpr size_t           QUESTION_COUNT_OFFSET   = 4;
    constexpr size_t           ANSWER_COUNT_OFFSET     = 6;
    constexpr size_t           AUTHORITY_COUNT_OFFSET  = 8;
    constexpr size_t           ADDITIONAL_COUNT_OFFSET = 10;
    constexpr uint8_t          LOOPBACK_PREFIX         = 127;
    constexpr uint8_t          MULTICAST_PREFIX        = 224;
}    // namespace

alias::Probe alias::make_probe(std::array<uint8_t, 4> local)
{
    using opendeck::common::protocols::mdns::HOSTNAME_PREFIX;
    using opendeck::common::protocols::mdns::LOCAL_DOMAIN;

    constexpr uint16_t UNICAST_RESPONSE = 0x8000;
    constexpr uint16_t NAME_POINTER     = 0xc000;
    constexpr size_t   NAME_SIZE        = 1 + HOSTNAME_PREFIX.size() + 1 + LOCAL_DOMAIN.size() + 1;
    constexpr size_t   QUESTION_SIZE    = NAME_SIZE + QUESTION_FIELDS_SIZE;
    constexpr size_t   RECORD_SIZE      = 4 * sizeof(uint16_t) + sizeof(uint32_t) + local.size();

    static_assert(HEADER + QUESTION_SIZE + RECORD_SIZE == PROBE_SIZE);

    Probe packet = {};
    sys_put_be16(1, &packet[QUESTION_COUNT_OFFSET]);
    sys_put_be16(1, &packet[AUTHORITY_COUNT_OFFSET]);

    // Ask for all records belonging to opendeck.local and request a direct reply.
    size_t pos = HEADER;
    for (const auto label : { HOSTNAME_PREFIX, LOCAL_DOMAIN })
    {
        packet[pos++] = static_cast<uint8_t>(label.size());
        std::copy(label.begin(), label.end(), &packet[pos]);
        pos += label.size();
    }
    packet[pos++] = 0;

    const auto append_u16 = [&](uint16_t value)
    {
        sys_put_be16(value, &packet[pos]);
        pos += sizeof(value);
    };
    append_u16(DNS_QUERY_TYPE_ANY);
    append_u16(INTERNET_CLASS | UNICAST_RESPONSE);

    // Other boards probing at the same time compare proposed addresses.
    // The record refers back to the name immediately after the DNS header.
    append_u16(NAME_POINTER | HEADER);
    append_u16(DNS_QUERY_TYPE_A);
    append_u16(INTERNET_CLASS);
    sys_put_be32(CONFIG_MDNS_RESPONDER_TTL, &packet[pos]);
    pos += sizeof(uint32_t);
    append_u16(local.size());
    std::copy(local.begin(), local.end(), &packet[pos]);
    return packet;
}

bool alias::is_lookup(Packet packet)
{
    if (packet.size() < HEADER || (sys_get_be16(&packet[FLAGS_OFFSET]) & (RESPONSE | OPCODE_TRUNCATION_RCODE)) != 0)
    {
        return false;
    }

    // A board probing for ownership also asks about opendeck.local, but
    // includes its proposed address in the authority section.
    if (sys_get_be16(&packet[AUTHORITY_COUNT_OFFSET]) != 0)
    {
        return false;
    }

    // A single packet can ask about several names. Check the entire
    // question section so a malformed question invalidates the lookup.
    const auto count = sys_get_be16(&packet[QUESTION_COUNT_OFFSET]);
    size_t     pos   = HEADER;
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

        if (query_class == INTERNET_CLASS && name.view() == HOSTNAME &&
            (type == DNS_QUERY_TYPE_A || type == DNS_QUERY_TYPE_AAAA || type == DNS_QUERY_TYPE_ANY))
        {
            found = true;
        }
    }
    return found;
}

bool alias::has_other_owner(Packet packet, std::array<uint8_t, 4> local)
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
        if (name.view() != HOSTNAME || record.type != DNS_QUERY_TYPE_A || !record.ttl || record.end - record.data != local.size())
        {
            continue;
        }
        const auto* address = &packet[record.data];
        if (address[0] && address[0] != LOOPBACK_PREFIX && address[0] < MULTICAST_PREFIX &&
            !std::equal(local.begin(), local.end(), address))
        {
            found = true;
        }
    }
    return found;
}
