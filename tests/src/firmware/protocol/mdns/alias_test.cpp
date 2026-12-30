/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "firmware/src/protocol/mdns/packet/alias.h"

#include <zephyr/net/dns_resolve.h>
#include <zephyr/sys/byteorder.h>

#include <algorithm>
#include <vector>

using namespace opendeck::firmware::protocol::mdns;

namespace
{
    constexpr std::array<uint8_t, 4> LOCAL = { 192, 168, 1, 1 };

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

    std::vector<uint8_t> announcement()
    {
        // One A record for opendeck.local with a three-second lifetime.
        // clang-format off
        return {
            0, 0, 0x84, 0, 0, 0, 0, 1, 0, 0, 0, 0,
            8, 'o','p','e','n','d','e','c','k', 5, 'l','o','c','a','l', 0,
            0, DNS_QUERY_TYPE_A, 0x80, 1, 0, 0, 0, 3, 0, 4, 192, 168, 1, 2,
        };
        // clang-format on
    }
}    // namespace

TEST(MdnsAlias, ProbesForAllRecordsAndProposesLocalAddress)
{
    auto expected = lookup(DNS_QUERY_TYPE_ANY);
    expected[9]   = 1;       // One authority record.
    expected[30]  = 0x80;    // Request a unicast response.

    // The A record points to opendeck.local at byte 12 and proposes 192.168.1.1.
    expected.insert(expected.end(), { 0xc0, 12, 0, DNS_QUERY_TYPE_A, 0, 1, 0, 0, 0, 0, 0, 4, 192, 168, 1, 1 });
    sys_put_be32(CONFIG_MDNS_RESPONDER_TTL, &expected[38]);

    const auto probe = alias::make_probe(LOCAL);
    EXPECT_TRUE(std::equal(probe.begin(), probe.end(), expected.begin(), expected.end()));
    EXPECT_FALSE(alias::is_lookup(probe));
    EXPECT_FALSE(alias::has_other_owner(probe, { 192, 168, 1, 2 }));
}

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
    EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));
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

TEST(MdnsAlias, RecognizesAnotherOwnerAndIgnoresOwnAnnouncements)
{
    auto packet = announcement();
    EXPECT_TRUE(alias::has_other_owner(packet, LOCAL));
    packet.back() = LOCAL.back();
    EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));

    // The first record is ours. Another device's address follows in the
    // additional section, referring back to the same name at byte 12.
    packet[11] = 1;
    packet.insert(packet.end(), { 0xc0, 12, 0, DNS_QUERY_TYPE_A, 0, 1, 0, 0, 0, 3, 0, 4, 192, 168, 1, 2 });
    EXPECT_TRUE(alias::has_other_owner(packet, LOCAL));

    // The same record in the authority section is not an address answer.
    packet[11] = 0;
    packet[9]  = 1;
    EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));
}

TEST(MdnsAlias, DistinguishesCachedAnswersInQuestionsFromReplies)
{
    auto packet = lookup();
    packet[7]   = 1;
    packet.insert(packet.end(), { 0xc0, 12, 0, DNS_QUERY_TYPE_A, 0, 1, 0, 0, 0, 3, 0, 4, 192, 168, 1, 2 });
    EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));
    packet[2] = 0x84;    // Reply echoing the question.
    EXPECT_TRUE(alias::has_other_owner(packet, LOCAL));
}

TEST(MdnsAlias, IgnoresWithdrawnUnrelatedAndInvalidAddresses)
{
    auto packet = announcement();
    packet[35]  = 0;    // Zero TTL withdraws the address.
    EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));
    packet     = announcement();
    packet[13] = 'x';
    EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));
    packet     = announcement();
    packet[31] = 3;    // Non-Internet class.
    EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));
    packet     = announcement();
    packet[29] = DNS_QUERY_TYPE_TXT;
    EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));
    packet = announcement();
    for (const auto prefix : { 0, 127, 224, 255 })
    {
        packet[38] = prefix;
        EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));
    }
}

TEST(MdnsAlias, RejectsIncompleteRepliesEvenAfterAMatchingRecord)
{
    auto packet = announcement();
    for (size_t size = 0; size < packet.size(); ++size)
    {
        EXPECT_FALSE(alias::has_other_owner(std::span(packet).first(size), LOCAL));
    }
    packet[7] = 2;    // Missing second answer.
    EXPECT_FALSE(alias::has_other_owner(packet, LOCAL));
}
