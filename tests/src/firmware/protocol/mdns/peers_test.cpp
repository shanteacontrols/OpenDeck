/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "reply.h"
#include "firmware/src/protocol/mdns/peers/peers.h"

#include <vector>

using namespace opendeck::firmware::protocol::mdns;

namespace
{
    using mdns_test::response;
    using Packet = std::vector<uint8_t>;
    constexpr Peers::Address LOCAL{ 192, 168, 1, 1 };
    constexpr int64_t        MAX_AGE_MS = Peers::MAX_AGE_SECONDS * MSEC_PER_SEC;

    void ingest(Peers& peers, const Packet& packet, int64_t now = 0)
    {
        peers.receive(packet, "self.local", LOCAL, now);
    }
}    // namespace

TEST(MdnsPeers, MatchesCompressedRecordsByOwnerAndRefreshesExpiry)
{
    constexpr int64_t REFRESH_AT_MS = MSEC_PER_SEC;
    constexpr int64_t EXPIRES_AT_MS = REFRESH_AT_MS + MAX_AGE_MS;

    Peers peers;

    ingest(peers, response('A', 2, 60));
    ingest(peers, response('a', 2, 60), REFRESH_AT_MS);
    peers.expire(EXPIRES_AT_MS - 1);
    ASSERT_EQ(peers.entries().size(), 1U);
    EXPECT_STREQ(peers.entries()[0].hostname.data(), "a.local");
    EXPECT_EQ(peers.entries()[0].address[3], 2);
    EXPECT_EQ(peers.entries()[0].port, 80);
    peers.expire(EXPIRES_AT_MS);
    EXPECT_TRUE(peers.entries().empty());
}

TEST(MdnsPeers, UpdatesEndpointAndHandlesGoodbye)
{
    Peers peers;

    ingest(peers, response());

    auto changed                = response('a', 3);
    changed[changed.size() - 3] = 81;

    ingest(peers, changed);
    ASSERT_EQ(peers.entries().size(), 1U);
    EXPECT_EQ(peers.entries()[0].address[3], 3);
    EXPECT_EQ(peers.entries()[0].port, 81);
    ingest(peers, response('a', 3, 0));
    EXPECT_TRUE(peers.entries().empty());
}

TEST(MdnsPeers, ExcludesOwnHostnameAndOwnAddress)
{
    Peers peers;

    peers.receive(response(), "a.local", LOCAL, 0);
    ingest(peers, response('b', 1));
    EXPECT_TRUE(peers.entries().empty());
}

TEST(MdnsPeers, RejectsInvalidAndUnrelatedReplies)
{
    Peers peers;
    auto  packet = response();

    for (size_t size = 0; size < packet.size(); ++size)
    {
        peers.receive(std::span(packet).first(size), "self.local", LOCAL, 0);
    }

    packet[2] = 0x86;    // truncated response

    ingest(peers, packet);

    packet     = response();
    packet[39] = 38;    // cyclic owner

    ingest(peers, packet);

    packet        = response();
    packet.back() = 50;    // SRV target is the service instance

    ingest(peers, packet);

    packet     = response();
    packet[96] = 'x';    // wrong path

    ingest(peers, packet);

    packet     = response();
    packet[14] = 'x';    // wrong service

    ingest(peers, packet);
    EXPECT_TRUE(peers.entries().empty());
}

TEST(MdnsPeers, BoundsStorageAndReusesExpiredSlots)
{
    Peers peers;

    for (size_t i = 0; i <= Peers::CAPACITY; ++i)
    {
        ingest(peers, response('a' + i, 2, 60));
    }

    ASSERT_EQ(peers.entries().size(), Peers::CAPACITY);
    peers.expire(MAX_AGE_MS);
    EXPECT_TRUE(peers.entries().empty());
    ingest(peers, response('z'), MAX_AGE_MS);
    ASSERT_EQ(peers.entries().size(), 1U);
    EXPECT_STREQ(peers.entries()[0].hostname.data(), "z.local");
}

TEST(MdnsPeers, JoinsTwoInstancesInOneMulticastReply)
{
    Peers peers;
    auto  packet      = response();
    packet[11]        = 7;    // Four additional records for Y. Its SRV references b.local.
    auto       other  = response('b', 3);
    const auto offset = packet.size() - 38;
    other[51]         = 'Y';
    other[73] += offset;
    other[98] += offset;
    other.back() += offset;
    other[other.size() - 3] = 81;

    packet.insert(packet.end(), other.begin() + 38, other.end());
    ingest(peers, packet);
    ASSERT_EQ(peers.entries().size(), 2U);
    EXPECT_STREQ(peers.entries()[0].hostname.data(), "a.local");
    EXPECT_EQ(peers.entries()[0].address[3], 2);
    EXPECT_EQ(peers.entries()[0].port, 80);
    EXPECT_STREQ(peers.entries()[1].hostname.data(), "b.local");
    EXPECT_EQ(peers.entries()[1].address[3], 3);
    EXPECT_EQ(peers.entries()[1].port, 81);
}
