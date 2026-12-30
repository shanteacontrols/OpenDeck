/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "reply.h"
#include "firmware/src/protocol/mdns/packet/alias.h"

#include <zephyr/net/dns_resolve.h>
#include <zephyr/sys/byteorder.h>

#include <algorithm>
#include <vector>

using namespace opendeck::firmware::protocol::mdns;

namespace
{
    constexpr std::array<uint8_t, 4> LOCAL = { 192, 168, 1, 1 };

    using mdns_test::announcement;
    using mdns_test::lookup;
}    // namespace

TEST(MdnsAlias, ProbesForAllRecordsAndProposesLocalAddress)
{
    auto expected = lookup(DNS_QUERY_TYPE_ANY);
    expected[9]   = 1;       // One authority record.
    expected[30]  = 0x80;    // Request a unicast response.

    // The A record points to opendeck.local at byte 12 and proposes 192.168.1.1.
    expected.insert(expected.end(), { 0xc0, 12, 0, DNS_QUERY_TYPE_A, 0, 1, 0, 0, 0, 0, 0, 4, 192, 168, 1, 1 });
    sys_put_be32(CONFIG_MDNS_RESPONDER_ALIAS_TTL, &expected[38]);

    const auto probe = alias::make_probe(LOCAL);
    EXPECT_TRUE(std::equal(probe.begin(), probe.end(), expected.begin(), expected.end()));
    EXPECT_FALSE(alias::is_lookup(probe));
    EXPECT_FALSE(alias::has_other_owner(probe, { 192, 168, 1, 2 }));
}

TEST(MdnsAlias, AnnouncesOneAddressAndWithdrawsItWithZeroLifetime)
{
    constexpr std::array<uint8_t, 4> ADDRESS  = { 192, 168, 1, 2 };
    auto                             expected = announcement();
    sys_put_be32(CONFIG_MDNS_RESPONDER_ALIAS_TTL, &expected[32]);
    const auto answer = alias::make_announcement(ADDRESS, CONFIG_MDNS_RESPONDER_ALIAS_TTL);
    EXPECT_TRUE(std::equal(answer.begin(), answer.end(), expected.begin(), expected.end()));
    EXPECT_TRUE(alias::has_other_owner(answer, LOCAL));
    EXPECT_FALSE(alias::has_other_owner(answer, ADDRESS));

    sys_put_be32(0, &expected[32]);
    const auto goodbye = alias::make_announcement(ADDRESS, 0);
    EXPECT_TRUE(std::equal(goodbye.begin(), goodbye.end(), expected.begin(), expected.end()));
    EXPECT_FALSE(alias::has_other_owner(goodbye, LOCAL));
}

TEST(MdnsAlias, OnlyTheBoardWithTheLowerAddressDefers)
{
    // The third byte decides the tie even though the last byte is smaller.
    constexpr std::array<uint8_t, 4> LOWER  = { 169, 254, 99, 200 };
    constexpr std::array<uint8_t, 4> HIGHER = { 169, 254, 200, 50 };
    EXPECT_TRUE(alias::should_defer(alias::make_probe(HIGHER), LOWER));
    EXPECT_FALSE(alias::should_defer(alias::make_probe(LOWER), HIGHER));
    EXPECT_FALSE(alias::should_defer(alias::make_probe(LOCAL), LOCAL));
}

TEST(MdnsAlias, OnlyCompetingIPv4ProbesCanWinATie)
{
    EXPECT_FALSE(alias::should_defer(lookup(DNS_QUERY_TYPE_ANY), LOCAL));
    EXPECT_FALSE(alias::should_defer(announcement(), LOCAL));

    auto packet = alias::make_probe({ 192, 168, 1, 2 });
    for (size_t size = 0; size < packet.size(); ++size)
    {
        EXPECT_FALSE(alias::should_defer(std::span(packet).first(size), LOCAL));
    }
    packet[13] = 'x';    // Different hostname.
    EXPECT_FALSE(alias::should_defer(packet, LOCAL));
    packet[13] = 'o';
    packet[29] = DNS_QUERY_TYPE_AAAA;
    EXPECT_FALSE(alias::should_defer(packet, LOCAL));
    packet[29] = DNS_QUERY_TYPE_A;
    EXPECT_TRUE(alias::should_defer(packet, LOCAL));
    packet[35] = DNS_QUERY_TYPE_TXT;
    EXPECT_FALSE(alias::should_defer(packet, LOCAL));
}

TEST(MdnsAlias, ComparesOnlyAddressesInTheAuthoritySection)
{
    const auto                       higher = alias::make_probe({ 192, 168, 1, 3 });
    const auto                       lower  = alias::make_probe({ 192, 168, 1, 1 });
    constexpr std::array<uint8_t, 4> OURS   = { 192, 168, 1, 2 };
    std::vector<uint8_t>             packet(higher.begin(), higher.end());
    packet.insert(packet.end(), lower.begin() + 32, lower.end());

    packet[7] = 1;    // The higher address is a cached answer.
    EXPECT_FALSE(alias::should_defer(packet, OURS));
    packet[7]  = 0;
    packet[11] = 1;    // The lower address is an additional record.
    EXPECT_TRUE(alias::should_defer(packet, OURS));
    packet[11] = 0;
    packet[9]  = 2;    // Both proposed. Compare the lower address first.
    EXPECT_FALSE(alias::should_defer(packet, OURS));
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
