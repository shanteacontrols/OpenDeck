/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "reply.h"
#include "tests/shared/helpers/database.h"
#include "tests/shared/helpers/misc.h"

#include "firmware/src/protocol/mdns/builder/builder.h"
#include "firmware/src/signaling/signaling.h"
#include "firmware/src/util/configurable/configurable.h"

#include "zlibs/utils/misc/mutex.h"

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

        bool wait_for_query()
        {
            return tests::wait_until([this]()
                                     {
                                         return _hwa.queries.load() > 0;
                                     });
        }

        void wait_for_signals(const NetworkIdentityCollector& collector, size_t count)
        {
            ASSERT_TRUE(tests::wait_until(
                [&]()
                {
                    return collector.signals().size() == count;
                }));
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
    EXPECT_FALSE(_hwa.reply_callback);
    EXPECT_EQ(_hwa.queries.load(), 0U);
}

TEST_F(MdnsTest, DiscoveryFollowsNetworkIdentityAndStopsOnDeinit)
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

    // Both the local hostname and local IP are excluded by the real peer table.
    std::array<protocol::mdns::Peer, 3> output = {};
    ASSERT_TRUE(wait_for_query());
    send_replies();
    ASSERT_EQ(_mdns.copy_peers(output), 1U);
    EXPECT_STREQ(output[0].hostname.data(), "c.local");

    _hwa.ip_address_value.clear();
    _hwa.trigger_ip_change();
    wait_for_signals(collector, 2);
    send_replies();
    EXPECT_EQ(_mdns.copy_peers(output), 0U);

    _hwa.ip_address_value = "192.168.1.113";
    _hwa.trigger_ip_change();
    wait_for_signals(collector, 3);
    ASSERT_TRUE(tests::wait_until([this]()
                                  {
                                      return _hwa.queries.load() == 2;
                                  }));
    send_replies();
    ASSERT_EQ(_mdns.copy_peers(output), 1U);
    EXPECT_STREQ(output[0].hostname.data(), "b.local");

    const auto callback = _hwa.reply_callback;
    ASSERT_TRUE(callback);
    ASSERT_TRUE(_mdns.deinit());
    EXPECT_FALSE(_hwa.reply_callback);
    callback(mdns_test::response());
    EXPECT_EQ(_mdns.copy_peers(output), 0U);
}

TEST_F(MdnsTest, ProcessesEachReplyImmediatelyAndBoundsSnapshots)
{
    ASSERT_TRUE(_mdns.init());
    ASSERT_TRUE(wait_for_query());

    // Test configuration deliberately exceeds the default hardware capacity.
    constexpr auto                             capacity = protocol::mdns::Peers::CAPACITY;
    std::array<protocol::mdns::Peer, capacity> output   = {};
    for (size_t i = 0; i < capacity; ++i)
    {
        const auto packet = mdns_test::response(static_cast<uint8_t>('a' + i));
        _hwa.deliver(packet);
        _hwa.deliver(packet);
        EXPECT_EQ(_mdns.copy_peers(output), i + 1);
    }
    EXPECT_GT(capacity, 8U);
    EXPECT_STREQ(output.front().hostname.data(), "a.local");
    EXPECT_EQ(output.back().hostname.front(), 'a' + capacity - 1);
    EXPECT_EQ(_mdns.copy_peers(std::span(output).first(1)), 1U);
}

TEST_F(MdnsTest, IgnoresAnswersBetweenQueries)
{
    ASSERT_TRUE(_mdns.init());
    ASSERT_TRUE(wait_for_query());
    std::array<protocol::mdns::Peer, 2> output = {};
    _hwa.deliver(mdns_test::response('a'));
    ASSERT_EQ(_mdns.copy_peers(output), 1U);

    // Zephyr keeps dispatching answers after the one-second window ends.
    k_sleep(K_MSEC(1100));
    _hwa.deliver(mdns_test::response('b'));
    EXPECT_EQ(_hwa.queries.load(), 1U);
    ASSERT_EQ(_mdns.copy_peers(output), 1U);
    EXPECT_STREQ(output[0].hostname.data(), "a.local");
}

TEST_F(MdnsTest, RetriesFailedQueryWithoutOpeningAReplyWindow)
{
    _hwa.query_result = false;
    ASSERT_TRUE(_mdns.init());
    ASSERT_TRUE(tests::wait_until([this]()
                                  {
                                      return _hwa.queries.load() == 1;
                                  }));
    std::array<protocol::mdns::Peer, 1> output = {};
    _hwa.deliver(mdns_test::response());
    EXPECT_EQ(_mdns.copy_peers(output), 0U);
    ASSERT_TRUE(tests::wait_until([this]()
                                  {
                                      return _hwa.queries.load() == 2;
                                  },
                                  4500));
    _hwa.deliver(mdns_test::response());
    EXPECT_EQ(_mdns.copy_peers(output), 0U);
}
