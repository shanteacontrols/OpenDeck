/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/protocol/mdns/packet/alias.h"
#include "firmware/src/protocol/mdns/packet/internal.h"

#include <zephyr/net/dns_resolve.h>
#include <zephyr/sys/byteorder.h>

using namespace opendeck::firmware::protocol::mdns;
using namespace opendeck::firmware::protocol::mdns::internal;

namespace
{
    constexpr std::string_view HOSTNAME               = "opendeck.local";
    constexpr uint16_t         INTERNET_CLASS         = 1;
    constexpr size_t           FLAGS_OFFSET           = 2;
    constexpr size_t           QUESTION_COUNT_OFFSET  = 4;
    constexpr size_t           AUTHORITY_COUNT_OFFSET = 8;
}    // namespace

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
