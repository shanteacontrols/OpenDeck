/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "firmware/src/protocol/mdns/packet/alias.h"

#include <zephyr/net/dns_resolve.h>

#include <vector>

using namespace opendeck::firmware::protocol::mdns;

namespace
{
    std::vector<uint8_t> lookup(uint8_t type = DNS_QUERY_TYPE_A)
    {
        // clang-format off
        return {
            0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0,
            8, 'o','p','e','n','d','e','c','k', 5, 'l','o','c','a','l', 0,
            0, type, 0, 1,
        };
        // clang-format on
    }
}    // namespace

TEST(MdnsAlias, RecognizesAddressLookups)
{
    EXPECT_TRUE(alias::is_lookup(lookup()));
    EXPECT_TRUE(alias::is_lookup(lookup(DNS_QUERY_TYPE_AAAA)));
    EXPECT_TRUE(alias::is_lookup(lookup(DNS_QUERY_TYPE_ANY)));

    auto packet = lookup();
    packet[13]  = 'O';
    packet[30]  = 0x80;    // Request a unicast response.
    EXPECT_TRUE(alias::is_lookup(packet));
}

TEST(MdnsAlias, RecognizesCompressedNameInLaterQuestion)
{
    auto packet = lookup();
    packet[5]   = 2;
    packet[13]  = 'x';    // First question asks about xpendeck.local.
    // The second name points to the first question's local suffix at byte 21.
    packet.insert(packet.end(), { 8, 'o', 'p', 'e', 'n', 'd', 'e', 'c', 'k', 0xc0, 21, 0, DNS_QUERY_TYPE_A, 0, 1 });
    EXPECT_TRUE(alias::is_lookup(packet));
}

TEST(MdnsAlias, IgnoresUnrelatedQuestionsRepliesAndProbes)
{
    EXPECT_FALSE(alias::is_lookup(lookup(DNS_QUERY_TYPE_PTR)));
    auto packet = lookup();
    packet[13]  = 'x';
    EXPECT_FALSE(alias::is_lookup(packet));
    packet        = lookup();
    packet.back() = 3;    // Non-Internet class.
    EXPECT_FALSE(alias::is_lookup(packet));
    packet    = lookup();
    packet[2] = 0x84;    // Response echoing the question.
    EXPECT_FALSE(alias::is_lookup(packet));

    packet    = lookup(DNS_QUERY_TYPE_ANY);
    packet[9] = 1;    // Proposed IPv4 address in the authority section.
    packet.insert(packet.end(), { 0xc0, 12, 0, DNS_QUERY_TYPE_A, 0, 1, 0, 0, 0, 3, 0, 4, 192, 168, 1, 2 });
    EXPECT_FALSE(alias::is_lookup(packet));
}

TEST(MdnsAlias, RejectsIncompleteOrMalformedQuestions)
{
    auto packet = lookup();
    for (size_t size = 0; size < packet.size(); ++size)
    {
        EXPECT_FALSE(alias::is_lookup(std::span(packet).first(size)));
    }
    packet[2] = 0x02;    // Truncated message.
    EXPECT_FALSE(alias::is_lookup(packet));
    packet    = lookup();
    packet[5] = 2;
    packet.insert(packet.end(), { 0xc0, 32, 0, DNS_QUERY_TYPE_A, 0, 1 });    // Self-referencing name.
    EXPECT_FALSE(alias::is_lookup(packet));
}
