/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "reply.h"
#include "tests/shared/helpers/database.h"
#include "tests/shared/helpers/misc.h"

#include "firmware/src/protocol/mdns/builder/builder.h"
#include "firmware/src/protocol/mdns/packet/alias.h"
#include "firmware/src/protocol/mdns/http/devices.h"
#include "firmware/src/signaling/signaling.h"
#include "firmware/src/util/configurable/configurable.h"

#include "zlibs/utils/misc/mutex.h"

#include <zephyr/net/http/service.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <vector>

using namespace opendeck;
using namespace opendeck::firmware;

namespace
{
    std::string make_expected_name()
    {
        std::string name = "opendeck-";

        for (const auto* character = OPENDECK_TARGET; *character != '\0'; character++)
        {
            if (std::isalnum(static_cast<unsigned char>(*character)) != 0)
            {
                name.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(*character))));
                continue;
            }

            name.push_back('-');
        }

        name += "-08090a0b.local";

        return name;
    }

    class NetworkIdentityCollector
    {
        public:
        /** @brief Subscribes to network identity changes. */
        NetworkIdentityCollector()
        {
            signaling::subscribe<signaling::NetworkIdentitySignal>(
                [this](const signaling::NetworkIdentitySignal& signal)
                {
                    const zlibs::utils::misc::LockGuard lock(_mutex);

                    _signals.push_back({
                        .name         = std::string(signal.name()),
                        .ipv4_address = std::string(signal.ipv4_address()),
                    });
                });
        }

        struct Signal
        {
            std::string name         = {};
            std::string ipv4_address = {};
        };

        /**
         * @brief Copies the network identities seen by the collector.
         *
         * @return Snapshot of the received identity signals.
         */
        std::vector<Signal> signals() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _signals;
        }

        private:
        mutable zlibs::utils::misc::Mutex _mutex;
        std::vector<Signal>               _signals = {};
    };

    class MdnsTest : public ::testing::Test
    {
        protected:
        void SetUp() override
        {
            ASSERT_TRUE(_database_admin.init(_handlers));
            ASSERT_TRUE(_database_admin.factory_reset());
        }

        void TearDown() override
        {
            _mdns.deinit();
            signaling::clear_registry();
            ConfigHandler.clear();
        }

        void set_custom_hostname(std::string_view hostname)
        {
            ASSERT_LT(hostname.size(), common::protocols::mdns::CUSTOM_HOSTNAME_SIZE);

            for (size_t i = 0; i < hostname.size(); i++)
            {
                ASSERT_TRUE(_database.update(database::Config::Section::Common::MdnsHostname,
                                             i,
                                             static_cast<uint8_t>(hostname[i])));
            }
        }

        void wait_for_signals(const NetworkIdentityCollector& collector, size_t count)
        {
            ASSERT_TRUE(tests::wait_until(
                [&]()
                {
                    return collector.signals().size() == count;
                }));
        }

        bool wait_for_probes(size_t count, int32_t timeout_ms = 500)
        {
            return tests::wait_until(
                [this, count]()
                {
                    return _hwa.probes.load() == count;
                },
                timeout_ms);
        }

        bool wait_for_announcements(size_t count)
        {
            return tests::wait_until(
                [this, count]()
                {
                    return _hwa.announcements.load() == count;
                },
                1300);
        }

        tests::NoOpDatabaseHandlers   _handlers;
        protocol::mdns::Builder       _builder;
        database::Admin&              _database_admin = _builder._default_database_builder.instance();
        protocol::mdns::Database&     _database       = _builder._database;
        protocol::mdns::HwaTest&      _hwa            = _builder._hwa;
        protocol::mdns::ServicesTest& _services       = _builder._services;
        protocol::mdns::Mdns&         _mdns           = _builder.instance();
    };
}    // namespace

TEST_F(MdnsTest, PublishesNetworkIdentityOnInit)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    const auto signals = collector.signals();

    EXPECT_EQ(signals.front().name, make_expected_name());
    EXPECT_EQ(signals.front().ipv4_address, "192.168.1.112");
    EXPECT_EQ(std::string(_services.websockets_instance.data()) + ".local", make_expected_name());
    EXPECT_EQ(std::string(_services.osc_instance.data()) + ".local", make_expected_name());
}

TEST_F(MdnsTest, UsesCustomHostnameFromCommonDatabase)
{
    set_custom_hostname("studio-left");

    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);
    EXPECT_EQ(collector.signals().front().name, "studio-left.local");
    EXPECT_EQ(_hwa.hostname, "studio-left");
    EXPECT_EQ(std::string(_services.websockets_instance.data()), "studio-left");
    EXPECT_EQ(std::string(_services.osc_instance.data()), "studio-left");
}

TEST_F(MdnsTest, HandlesHostnameSysExConfig)
{
    uint16_t value = 0;

    ASSERT_TRUE(_mdns.init());
    EXPECT_EQ(ConfigHandler.get(sys::Config::Block::Global,
                                static_cast<uint8_t>(sys::Config::Section::Global::MdnsHostname),
                                0,
                                value),
              sys::Config::Status::Ack);
    EXPECT_EQ(value, 0);
    EXPECT_EQ(ConfigHandler.set(sys::Config::Block::Global,
                                static_cast<uint8_t>(sys::Config::Section::Global::MdnsHostname),
                                0,
                                's'),
              sys::Config::Status::Ack);
    EXPECT_EQ(ConfigHandler.set(sys::Config::Block::Global,
                                static_cast<uint8_t>(sys::Config::Section::Global::MdnsHostname),
                                1,
                                0),
              sys::Config::Status::Ack);
    EXPECT_EQ(ConfigHandler.get(sys::Config::Block::Global,
                                static_cast<uint8_t>(sys::Config::Section::Global::MdnsHostname),
                                0,
                                value),
              sys::Config::Status::Ack);
    EXPECT_EQ(value, 's');
    EXPECT_EQ(ConfigHandler.get(sys::Config::Block::Global,
                                static_cast<uint8_t>(sys::Config::Section::Global::MdnsHostname),
                                1,
                                value),
              sys::Config::Status::Ack);
    EXPECT_EQ(value, 0);
}

TEST_F(MdnsTest, FallsBackToGeneratedHostnameWhenCustomHostnameIsInvalid)
{
    set_custom_hostname("-bad");

    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);
    EXPECT_EQ(collector.signals().front().name, make_expected_name());
    EXPECT_EQ(_hwa.hostname + ".local", make_expected_name());
}

TEST_F(MdnsTest, RepublishesNetworkIdentityWhenIpChanges)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    _hwa.ip_address_value = "192.168.1.113";

    _hwa.trigger_ip_change();

    wait_for_signals(collector, 2);

    const auto signals = collector.signals();

    EXPECT_EQ(signals.back().name, make_expected_name());
    EXPECT_EQ(signals.back().ipv4_address, "192.168.1.113");
}

TEST_F(MdnsTest, StopsIpChangeCallbackOnDeinit)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);
    ASSERT_TRUE(_mdns.deinit());

    _hwa.ip_address_value = "192.168.1.113";

    _hwa.trigger_ip_change();

    ASSERT_EQ(collector.signals().size(), 1U);
}

TEST_F(MdnsTest, FailsWhenOscServiceCannotBeAdvertised)
{
    _hwa.advertise_fail_at = 2;

    EXPECT_FALSE(_mdns.init());
    EXPECT_FALSE(_hwa.packet_callback);
    EXPECT_EQ(_hwa.queries.load(), 0U);
}

TEST_F(MdnsTest, RepeatedAliasLookupsShareThreeSpacedProbes)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_probes(1));
    EXPECT_EQ(_hwa.proposed_address.load(), (protocol::mdns::Peers::Address{ 192, 168, 1, 112 }));
    _hwa.deliver(mdns_test::lookup());

    const auto first = k_uptime_get();

    ASSERT_TRUE(wait_for_probes(3, 800));
    // Allow one 20 ms polling interval when measuring from the first observed send.
    EXPECT_GE(k_uptime_get() - first, 480);
    _hwa.deliver(mdns_test::lookup());
    k_sleep(K_MSEC(600));
    EXPECT_EQ(_hwa.probes.load(), 3U);
    EXPECT_EQ(_hwa.queries.load(), 0U);
}

TEST_F(MdnsTest, AliasReplyStopsPendingProbes)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_probes(1));
    _hwa.deliver(mdns_test::announcement());
    k_sleep(K_MSEC(400));
    EXPECT_EQ(_hwa.probes.load(), 1U);
}

TEST_F(MdnsTest, LosingATieDelaysRetryAndRestartsAllThreeProbes)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_probes(1));
    _hwa.deliver(protocol::mdns::alias::make_probe({ 192, 168, 1, 113 }));
    _hwa.deliver(mdns_test::lookup());
    k_sleep(K_MSEC(900));
    EXPECT_EQ(_hwa.probes.load(), 1U);
    ASSERT_TRUE(wait_for_probes(4, 900));
}

TEST_F(MdnsTest, AddressChangeAndDeinitDiscardPendingProbes)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_probes(1));

    _hwa.ip_address_value = "192.168.1.113";

    _hwa.trigger_ip_change();
    wait_for_signals(collector, 2);
    k_sleep(K_MSEC(400));
    EXPECT_EQ(_hwa.probes.load(), 1U);

    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_probes(2));
    EXPECT_EQ(_hwa.proposed_address.load().back(), 113);
    ASSERT_TRUE(_mdns.deinit());
    k_sleep(K_MSEC(400));
    EXPECT_EQ(_hwa.probes.load(), 2U);
}

TEST_F(MdnsTest, FailedProbeStopsTheAttempt)
{
    NetworkIdentityCollector collector;
    _hwa.probe_result = false;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_probes(1));
    k_sleep(K_MSEC(400));
    EXPECT_EQ(_hwa.probes.load(), 1U);
}

TEST_F(MdnsTest, SkipsProbingWhenCustomHostnameAlreadyMatches)
{
    NetworkIdentityCollector collector;

    set_custom_hostname("OpenDeck");
    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);
    _hwa.deliver(mdns_test::lookup());
    k_sleep(K_MSEC(400));
    EXPECT_EQ(_hwa.probes.load(), 0U);
}

TEST_F(MdnsTest, ClaimsAliasAlongsidePrimaryNameAndAnnouncesTwice)
{
    NetworkIdentityCollector collector;

    set_custom_hostname("studio-left");
    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_probes(3, 1000));
    EXPECT_FALSE(_hwa.alias_enabled.load());
    ASSERT_TRUE(wait_for_announcements(1));
    EXPECT_TRUE(_hwa.alias_enabled.load());
    EXPECT_EQ(_hwa.hostname, "studio-left");
    EXPECT_EQ(_hwa.service_instance, "studio-left");
    EXPECT_EQ(_hwa.announced_address.load(), _hwa.proposed_address.load());

    // Our own announcement, a new lookup and another board's probe cannot
    // dislodge an owner. Zephyr answers the questions directly.
    _hwa.deliver(protocol::mdns::alias::make_announcement(_hwa.announced_address.load(), CONFIG_MDNS_RESPONDER_ALIAS_TTL));
    _hwa.deliver(mdns_test::lookup());
    _hwa.deliver(protocol::mdns::alias::make_probe({ 192, 168, 1, 113 }));
    k_sleep(K_MSEC(900));
    EXPECT_EQ(_hwa.announcements.load(), 1U);
    ASSERT_TRUE(wait_for_announcements(2));
    k_sleep(K_MSEC(1200));
    EXPECT_EQ(_hwa.announcements.load(), 2U);
    EXPECT_EQ(_hwa.probes.load(), 3U);
    EXPECT_EQ(_hwa.queries.load(), 0U);
    EXPECT_TRUE(_hwa.alias_enabled.load());
    ASSERT_TRUE(_mdns.deinit());
    EXPECT_FALSE(_hwa.alias_enabled.load());
    EXPECT_EQ(_hwa.goodbyes.load(), 1U);
}

TEST_F(MdnsTest, WithdrawsOnlyTheOldAddressAndWaitsForAnotherLookup)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);
    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_announcements(1));

    _hwa.trigger_ip_change();
    wait_for_signals(collector, 2);
    EXPECT_TRUE(_hwa.alias_enabled.load());
    EXPECT_EQ(_hwa.goodbyes.load(), 0U);

    _hwa.ip_address_value = "192.168.1.113";

    _hwa.trigger_ip_change();
    wait_for_signals(collector, 3);
    EXPECT_FALSE(_hwa.alias_enabled.load());
    EXPECT_EQ(_hwa.goodbyes.load(), 1U);
    EXPECT_EQ(_hwa.announced_address.load().back(), 112);
    k_sleep(K_MSEC(1200));
    EXPECT_EQ(_hwa.announcements.load(), 1U);
    EXPECT_EQ(_hwa.probes.load(), 3U);

    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_announcements(2));
    EXPECT_EQ(_hwa.announced_address.load().back(), 113);
}

TEST_F(MdnsTest, TakesOverOnlyWhenAnExistingOwnerStopsAnswering)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);
    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_probes(1));
    _hwa.deliver(mdns_test::announcement());
    k_sleep(K_MSEC(1100));
    EXPECT_FALSE(_hwa.alias_enabled.load());
    EXPECT_EQ(_hwa.announcements.load(), 0U);

    // The owner disappeared. A new lookup triggers a fresh attempt.
    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_announcements(1));
    EXPECT_TRUE(_hwa.alias_enabled.load());
    EXPECT_EQ(_hwa.probes.load(), 4U);

    // If the previous owner comes back, stop replying and probe again.
    _hwa.deliver(mdns_test::announcement());
    EXPECT_FALSE(_hwa.alias_enabled.load());
    ASSERT_TRUE(wait_for_probes(5, 1300));
    _hwa.deliver(mdns_test::announcement());
    k_sleep(K_MSEC(1100));
    EXPECT_EQ(_hwa.announcements.load(), 1U);
    EXPECT_FALSE(_hwa.alias_enabled.load());
}

TEST_F(MdnsTest, NeverAdvertisesAnAliasRejectedByTheResponder)
{
    NetworkIdentityCollector collector;
    _hwa.alias_result = false;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);
    _hwa.deliver(mdns_test::lookup());
    ASSERT_TRUE(wait_for_probes(3, 1000));
    k_sleep(K_MSEC(400));
    EXPECT_FALSE(_hwa.alias_enabled.load());
    EXPECT_EQ(_hwa.announcements.load(), 0U);
    ASSERT_TRUE(_mdns.deinit());
    EXPECT_EQ(_hwa.goodbyes.load(), 0U);
}

TEST_F(MdnsTest, OnlyDiscoversOnRequestAndResetsOnAddressChange)
{
    NetworkIdentityCollector collector;

    set_custom_hostname("a");

    const auto send_replies = [this]()
    {
        _hwa.deliver(mdns_test::response('a'));
        _hwa.deliver(mdns_test::response('b', 112));
        _hwa.deliver(mdns_test::response('c', 113));
    };

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);
    EXPECT_EQ(_hwa.queries.load(), 0U);
    EXPECT_EQ(_hwa.probes.load(), 0U);
    EXPECT_TRUE(_hwa.packet_callback);

    std::array<protocol::mdns::Peer, 3> output = {};

    ASSERT_EQ(_mdns.discover(output), 1U);
    EXPECT_STREQ(output[0].hostname.data(), "a.local");
    EXPECT_EQ(output[0].address[3], 112);
    EXPECT_EQ(output[0].port, 80);

    // Both the local hostname and local IP are excluded from remote results.
    send_replies();
    ASSERT_EQ(_mdns.discover(output), 2U);
    EXPECT_STREQ(output[1].hostname.data(), "c.local");
    EXPECT_EQ(_hwa.queries.load(), 1U);
    EXPECT_EQ(_hwa.probes.load(), 0U);

    _hwa.ip_address_value.clear();
    _hwa.trigger_ip_change();
    wait_for_signals(collector, 2);
    send_replies();
    EXPECT_EQ(_mdns.discover(output), 0U);

    _hwa.ip_address_value = "192.168.1.113";

    _hwa.trigger_ip_change();
    wait_for_signals(collector, 3);
    EXPECT_EQ(_hwa.queries.load(), 1U);
    ASSERT_EQ(_mdns.discover(output), 1U);
    EXPECT_EQ(output[0].address[3], 113);
    EXPECT_EQ(_hwa.queries.load(), 2U);
    send_replies();
    ASSERT_EQ(_mdns.discover(output), 2U);
    EXPECT_STREQ(output[1].hostname.data(), "b.local");

    const auto callback = _hwa.packet_callback;

    ASSERT_TRUE(callback);
    ASSERT_TRUE(_mdns.deinit());
    EXPECT_FALSE(_hwa.packet_callback);
    callback(mdns_test::response());
    EXPECT_EQ(_mdns.discover(output), 0U);
}

TEST_F(MdnsTest, IncomingQuestionsDoNotStartDiscoveryOrAddPeers)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);
    ASSERT_TRUE(_hwa.packet_callback);

    // A question can include records the sender already knows. Even during
    // a scan, those records are not a reply from the advertised board.
    auto question = mdns_test::response();
    question[2]   = 0;

    _hwa.deliver(question);
    EXPECT_EQ(_hwa.queries.load(), 0U);

    std::array<protocol::mdns::Peer, 2> output = {};

    ASSERT_EQ(_mdns.discover(output), 1U);
    _hwa.deliver(question);
    EXPECT_EQ(_mdns.discover(output), 1U);
    EXPECT_EQ(_hwa.queries.load(), 1U);
}

TEST_F(MdnsTest, ProcessesEachReplyImmediatelyAndBoundsSnapshots)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    // Test configuration deliberately exceeds the default hardware capacity.
    constexpr auto                                 capacity = protocol::mdns::Peers::CAPACITY;
    std::array<protocol::mdns::Peer, capacity + 1> output   = {};

    EXPECT_EQ(_mdns.discover({}), 0U);
    ASSERT_EQ(_mdns.discover(output), 1U);

    for (size_t i = 0; i < capacity; ++i)
    {
        const auto packet = mdns_test::response(static_cast<uint8_t>('a' + i));

        _hwa.deliver(packet);
        _hwa.deliver(packet);
        EXPECT_EQ(_mdns.discover(output), i + 2);
    }

    EXPECT_GT(capacity, 8U);
    EXPECT_STREQ(output[1].hostname.data(), "a.local");
    EXPECT_EQ(output.back().hostname.front(), 'a' + capacity - 1);
    EXPECT_EQ(_mdns.discover(std::span(output).first(1)), 1U);
    EXPECT_EQ(_hwa.queries.load(), 1U);
}

TEST_F(MdnsTest, IgnoresLateRepliesAndWaitsForAnotherRequest)
{
    NetworkIdentityCollector collector;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    std::array<protocol::mdns::Peer, 3> output = {};

    ASSERT_EQ(_mdns.discover(output), 1U);
    // Advertise a two-second TTL so this peer expires during the idle period.
    _hwa.deliver(mdns_test::response('a', 2, 2));
    ASSERT_EQ(_mdns.discover(output), 2U);
    k_sleep(K_MSEC(1100));
    _hwa.deliver(mdns_test::response('b'));
    EXPECT_EQ(_hwa.queries.load(), 1U);
    ASSERT_EQ(_mdns.discover(output), 2U);
    EXPECT_STREQ(output[1].hostname.data(), "a.local");
    EXPECT_EQ(_hwa.queries.load(), 2U);

    // Wait past the old four-second interval. Only another request should send a query.
    k_sleep(K_MSEC(4100));
    EXPECT_EQ(_hwa.queries.load(), 2U);
    ASSERT_EQ(_mdns.discover(output), 1U);
    EXPECT_EQ(_hwa.queries.load(), 3U);
}

TEST_F(MdnsTest, RetriesFailedQueryOnlyOnRequest)
{
    NetworkIdentityCollector collector;
    _hwa.query_result = false;

    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    std::array<protocol::mdns::Peer, 2> output = {};

    EXPECT_EQ(_mdns.discover(output), 0U);
    _hwa.deliver(mdns_test::response());

    _hwa.query_result = true;

    ASSERT_EQ(_mdns.discover(output), 1U);
    EXPECT_EQ(_hwa.queries.load(), 2U);
    _hwa.deliver(mdns_test::response());
    EXPECT_EQ(_mdns.discover(output), 2U);
}

TEST_F(MdnsTest, DeviceListReturnsOneSnapshotPerHttpRequest)
{
    NetworkIdentityCollector collector;

    set_custom_hostname("local-board");
    ASSERT_TRUE(_mdns.init());
    wait_for_signals(collector, 1);

    http_resource_detail_dynamic* resource = nullptr;

    HTTP_RESOURCE_FOREACH(websockets_service, entry)
    {
        if (std::string_view(entry->resource) == "/devices")
        {
            resource = static_cast<http_resource_detail_dynamic*>(entry->detail);
        }
    }

    ASSERT_NE(resource, nullptr);
    ASSERT_EQ(resource->common.bitmask_of_supported_http_methods, BIT(HTTP_GET));
    EXPECT_STREQ(resource->common.content_type, "application/json");

    http_response_ctx response = {};
    const auto        request  = [&](http_transaction_status status)
    {
        response = {};

        EXPECT_EQ(resource->cb(nullptr, status, nullptr, &response, resource->user_data), 0);

        return response.body ? std::string(reinterpret_cast<const char*>(response.body), response.body_len) : std::string{};
    };

    request(HTTP_SERVER_REQUEST_DATA_FINAL);
    EXPECT_EQ(response.status, HTTP_503_SERVICE_UNAVAILABLE);
    EXPECT_TRUE(response.final_chunk);
    request(HTTP_SERVER_TRANSACTION_COMPLETE);

    protocol::mdns::http::Devices endpoint(_mdns);

    const std::string local = R"([{"hostname":"local-board.local","address":"192.168.1.112","port":80})";

    EXPECT_EQ(request(HTTP_SERVER_REQUEST_DATA_FINAL), local + "]");
    EXPECT_TRUE(response.final_chunk);
    request(HTTP_SERVER_TRANSACTION_COMPLETE);

    _hwa.deliver(mdns_test::response());
    EXPECT_EQ(request(HTTP_SERVER_REQUEST_DATA_FINAL), local);
    EXPECT_FALSE(response.final_chunk);
    request(HTTP_SERVER_TRANSACTION_ABORTED);
    EXPECT_EQ(request(HTTP_SERVER_REQUEST_DATA_FINAL), local);
    _hwa.deliver(mdns_test::response('b', 3));
    EXPECT_EQ(request(HTTP_SERVER_REQUEST_DATA_FINAL), R"(,{"hostname":"a.local","address":"192.168.1.2","port":80}])");
    EXPECT_TRUE(response.final_chunk);
    request(HTTP_SERVER_TRANSACTION_COMPLETE);
    EXPECT_EQ(_hwa.queries.load(), 1U);
    ASSERT_TRUE(_mdns.deinit());
    request(HTTP_SERVER_REQUEST_DATA_FINAL);
    EXPECT_EQ(response.status, HTTP_503_SERVICE_UNAVAILABLE);
    EXPECT_TRUE(response.final_chunk);
    request(HTTP_SERVER_TRANSACTION_COMPLETE);
}
