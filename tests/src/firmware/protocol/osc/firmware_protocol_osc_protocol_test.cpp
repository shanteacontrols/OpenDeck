/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "tests/shared/helpers/database.h"
#include "tests/shared/helpers/misc.h"

#include "firmware/src/database/builder/builder.h"
#include "firmware/src/io/inputs/analog/shared/common.h"
#include "firmware/src/protocol/osc/hwa/test/hwa_test.h"
#include "firmware/src/protocol/osc/instance/impl/osc.h"
#include "firmware/src/protocol/osc/packet/packet.h"
#include "firmware/src/protocol/osc/shared/paths.h"
#include "firmware/src/signaling/signaling.h"
#include "firmware/src/util/configurable/configurable.h"

#include "zlibs/utils/misc/mutex.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>

#include <cstdint>
#include <span>
#include <vector>

using namespace opendeck;
using namespace opendeck::firmware;

namespace
{
    constexpr uint8_t  DEST_OCTET_0 = 192;
    constexpr uint8_t  DEST_OCTET_1 = 168;
    constexpr uint8_t  DEST_OCTET_2 = 1;
    constexpr uint8_t  DEST_OCTET_3 = 126;
    constexpr uint16_t DEST_PORT    = 9000;
    constexpr uint16_t LISTEN_PORT  = 9001;

    sockaddr_in endpoint(uint8_t octet0, uint8_t octet1, uint8_t octet2, uint8_t octet3, uint16_t port)
    {
        const uint32_t ipv4 = (static_cast<uint32_t>(octet0) << 24) |
                              (static_cast<uint32_t>(octet1) << 16) |
                              (static_cast<uint32_t>(octet2) << 8) |
                              octet3;

        sockaddr_in address     = {};
        address.sin_family      = AF_INET;
        address.sin_port        = sys_cpu_to_be16(port);
        address.sin_addr.s_addr = sys_cpu_to_be32(ipv4);

        return address;
    }

    std::span<const uint8_t> packet_span(const protocol::osc::PacketBuffer& packet, size_t size)
    {
        return std::span<const uint8_t>(packet.data(), size);
    }

    class RawIoCollector
    {
        public:
        /** @brief Subscribes to raw I/O events emitted during OSC processing. */
        RawIoCollector()
        {
            signaling::subscribe<signaling::OscIoSignal>(
                [this](const signaling::OscIoSignal& signal)
                {
                    const zlibs::utils::misc::LockGuard lock(_mutex);

                    _signals.push_back(signal);
                });
        }

        /**
         * @brief Retrieves raw I/O signals received by the collector.
         *
         * @return Snapshot of the recorded signals.
         */
        std::vector<signaling::OscIoSignal> signals() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _signals;
        }

        /**
         * @brief Counts captured raw I/O signals.
         *
         * @return Number of recorded signals.
         */
        size_t count() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            return _signals.size();
        }

        private:
        mutable zlibs::utils::misc::Mutex   _mutex;
        std::vector<signaling::OscIoSignal> _signals = {};
    };

    class OscProtocolTest : public ::testing::Test
    {
        protected:
        void SetUp() override
        {
            ASSERT_TRUE(_database_admin.init(_handlers));
            ASSERT_TRUE(_database_admin.factory_reset());
            configure_osc();
        }

        void TearDown() override
        {
            _osc.deinit();
            k_msleep(10);
            ConfigHandler.clear();
            signaling::clear_registry();
        }

        void configure_osc()
        {
            ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest1Ipv4Octet0, DEST_OCTET_0));
            ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest1Ipv4Octet1, DEST_OCTET_1));
            ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest1Ipv4Octet2, DEST_OCTET_2));
            ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest1Ipv4Octet3, DEST_OCTET_3));
            ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest1Port, DEST_PORT));
            ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::ListenPort, LISTEN_PORT));
            ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::RestrictIncomingToDestIp, 0));
        }

        bool set_osc_setting(protocol::osc::Setting setting, uint16_t value)
        {
            return _database_admin.update(database::Config::Section::Global::OscSettings, setting, value);
        }

        bool wait_for_sent_packets(size_t count) const
        {
            for (size_t i = 0; i < 200; i++)
            {
                if (_hwa.sent_packet_count() >= count)
                {
                    return true;
                }

                k_msleep(1);
            }

            return false;
        }

        bool wait_for_send_attempts(size_t count) const
        {
            for (size_t i = 0; i < 200; i++)
            {
                if (_hwa.send_attempt_count() >= count)
                {
                    return true;
                }

                k_msleep(1);
            }

            return false;
        }

        bool wait_for_raw_io(const RawIoCollector& collector, size_t count) const
        {
            for (size_t i = 0; i < 200; i++)
            {
                if (collector.count() >= count)
                {
                    return true;
                }

                k_msleep(1);
            }

            return false;
        }

        void publish_network_identity()
        {
            ASSERT_TRUE(signaling::publish(signaling::NetworkIdentitySignal("opendeck-test.local", "192.168.1.112")));
            ASSERT_TRUE(zlibs::utils::signaling::drain());
        }

        void publish_network_identity_without_ip()
        {
            ASSERT_TRUE(signaling::publish(signaling::NetworkIdentitySignal("opendeck-test.local", {})));
            ASSERT_TRUE(zlibs::utils::signaling::drain());
        }

        tests::NoOpDatabaseHandlers _handlers;
        database::Builder           _database_builder;
        database::Admin&            _database_admin = _database_builder.instance();
        protocol::osc::HwaTest      _hwa;
        protocol::osc::Database     _database = protocol::osc::Database(_database_admin);
        protocol::osc::Osc          _osc      = protocol::osc::Osc(_hwa, _database);
    };
}    // namespace

TEST_F(OscProtocolTest, PortSettingsAcceptOnlyValuesFrom1To16383)
{
    using protocol::osc::Setting;

    for (const auto setting : { Setting::Dest1Port, Setting::Dest2Port, Setting::Dest3Port, Setting::Dest4Port, Setting::ListenPort })
    {
        const auto set_port = [setting](uint16_t port)
        {
            return ConfigHandler.set(sys::Config::Block::Global,
                                     static_cast<uint8_t>(sys::Config::Section::Global::OscSettings),
                                     static_cast<size_t>(setting),
                                     port);
        };

        EXPECT_EQ(set_port(1), sys::Config::Status::Ack);
        EXPECT_EQ(set_port(16383), sys::Config::Status::Ack);
        EXPECT_EQ(set_port(0), sys::Config::Status::ErrorNewValue);
        EXPECT_EQ(set_port(16384), sys::Config::Status::ErrorNewValue);
        EXPECT_EQ(set_port(UINT16_MAX), sys::Config::Status::ErrorNewValue);
        EXPECT_EQ(_database.read(database::Config::Section::Global::OscSettings, setting), 16383U);
    }
}

TEST_F(OscProtocolTest, SendsDiscoveryAnnouncementOnInit)
{
    publish_network_identity();
    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_sent_packets(1));

    const auto sent = _hwa.sent_packets();

    ASSERT_GE(sent.size(), 1U);

    const auto message = protocol::osc::parse_message(sent.front().data);

    ASSERT_TRUE(message);
    EXPECT_EQ(message->address(), protocol::osc::paths::DEVICE_INFO.c_str());
    EXPECT_EQ(message->type_tags(), ",sssiss");
    EXPECT_EQ(*message->arg<protocol::osc::OscString>(0), "opendeck");
    EXPECT_EQ(*message->arg<protocol::osc::OscString>(1), OPENDECK_TARGET);
    EXPECT_EQ(*message->arg<protocol::osc::OscInt32>(3), LISTEN_PORT);
    EXPECT_EQ(*message->arg<protocol::osc::OscString>(4), "opendeck-test.local");
    EXPECT_EQ(*message->arg<protocol::osc::OscString>(5), "192.168.1.112");
    EXPECT_EQ(sys_be16_to_cpu(sent.front().dest.sin_port), DEST_PORT);
}

TEST_F(OscProtocolTest, SkipsDiscoveryAnnouncementWithoutNetworkIdentity)
{
    ASSERT_TRUE(_osc.init());
    k_msleep(10);
    EXPECT_EQ(_hwa.sent_packet_count(), 0U);
}

TEST_F(OscProtocolTest, SendsDiscoveryAnnouncementWhenNetworkIdentityArrives)
{
    ASSERT_TRUE(_osc.init());
    k_msleep(10);
    ASSERT_EQ(_hwa.sent_packet_count(), 0U);
    publish_network_identity();
    ASSERT_TRUE(wait_for_sent_packets(1));

    const auto sent = _hwa.sent_packets();

    ASSERT_EQ(sent.size(), 1U);

    const auto message = protocol::osc::parse_message(sent.front().data);

    ASSERT_TRUE(message);
    EXPECT_EQ(message->address(), protocol::osc::paths::DEVICE_INFO.c_str());
    EXPECT_EQ(*message->arg<protocol::osc::OscString>(4), "opendeck-test.local");
    EXPECT_EQ(*message->arg<protocol::osc::OscString>(5), "192.168.1.112");
}

TEST_F(OscProtocolTest, SkipsDiscoveryAnnouncementWhenNetworkIdentityHasNoIpText)
{
    publish_network_identity_without_ip();
    ASSERT_TRUE(_osc.init());
    k_msleep(10);
    EXPECT_EQ(_hwa.sent_packet_count(), 0U);
}

TEST_F(OscProtocolTest, SendsInputAfterLateNetworkIdentity)
{
    ASSERT_TRUE(_osc.init());
    k_msleep(10);
    ASSERT_EQ(_hwa.sent_packet_count(), 0U);
    publish_network_identity();
    ASSERT_TRUE(wait_for_sent_packets(1));
    _hwa.clear_sent_packets();

    signaling::publish(signaling::OscIoSignal{
        .source          = signaling::IoEventSource::Analog,
        .component_index = 3,
        .int32_value     = static_cast<int32_t>(io::inputs::analog::POSITION_MAX_VALUE / 2U),
        .float_value     = 0.5F,
        .direction       = signaling::SignalDirection::Out,
    });

    ASSERT_TRUE(wait_for_sent_packets(1));

    const auto sent = _hwa.sent_packets();

    ASSERT_EQ(sent.size(), 1U);

    const auto message = protocol::osc::parse_message(sent.front().data);

    ASSERT_TRUE(message);
    EXPECT_EQ(message->address(), "/opendeck/analog/3");
    EXPECT_EQ(message->type_tags(), ",f");
    EXPECT_FLOAT_EQ(*message->arg<protocol::osc::OscFloat32>(0), 0.5F);
}

TEST_F(OscProtocolTest, SendsRawAnalogInputAsNormalizedFloatOscPacket)
{
    publish_network_identity();
    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_sent_packets(1));
    _hwa.clear_sent_packets();

    signaling::publish(signaling::OscIoSignal{
        .source          = signaling::IoEventSource::Analog,
        .component_index = 3,
        .int32_value     = static_cast<int32_t>(io::inputs::analog::POSITION_MAX_VALUE),
        .float_value     = 1.0F,
        .direction       = signaling::SignalDirection::Out,
    });

    ASSERT_TRUE(wait_for_sent_packets(1));

    const auto sent = _hwa.sent_packets();

    ASSERT_EQ(sent.size(), 1U);

    const auto message = protocol::osc::parse_message(sent.front().data);

    ASSERT_TRUE(message);
    EXPECT_EQ(message->address(), "/opendeck/analog/3");
    EXPECT_EQ(message->type_tags(), ",f");
    EXPECT_FLOAT_EQ(*message->arg<protocol::osc::OscFloat32>(0), 1.0F);
}

TEST_F(OscProtocolTest, SendsMicrophoneAmplitudeThroughTheSensorQueue)
{
    using namespace protocol::osc;
    publish_network_identity();
    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_sent_packets(1));
    _hwa.clear_sent_packets();

    signaling::publish(signaling::OscSensorSignal{
        .payload = signaling::OscSensorMicrophoneAmplitudeSignal{
            .rms         = 0.5F,
            .peak        = 1.0F,
            .envelope    = 0.25F,
            .noise_floor = 0.125F,
        },
        .direction = signaling::SignalDirection::Out,
    });

    ASSERT_TRUE(wait_for_sent_packets(1));

    const auto sent = _hwa.sent_packets();

    ASSERT_EQ(sent.size(), 1U);

    const auto message = parse_message(sent.front().data);

    ASSERT_TRUE(message);
    EXPECT_EQ(message->address(), paths::SENSOR_MICROPHONE_AMPLITUDE.c_str());
    EXPECT_EQ(message->type_tags(), ",ffff");
    EXPECT_EQ(message->arg<OscFloat32>(0), 0.5F);
    EXPECT_EQ(message->arg<OscFloat32>(1), 1.0F);
    EXPECT_EQ(message->arg<OscFloat32>(2), 0.25F);
    EXPECT_EQ(message->arg<OscFloat32>(3), 0.125F);
}

TEST_F(OscProtocolTest, SendsOnlyOutgoingStripFeedback)
{
    using namespace protocol::osc;
    publish_network_identity();
    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_sent_packets(1));
    _hwa.clear_sent_packets();

    signaling::publish(signaling::OscStripSignal{ .index = 0, .brightness = 100, .direction = signaling::SignalDirection::In });
    signaling::publish(signaling::OscStripSignal{ .index = 3, .red = 123, .green = 124, .blue = 125, .brightness = 75, .direction = signaling::SignalDirection::Out });

    ASSERT_TRUE(wait_for_sent_packets(1));

    const auto sent = _hwa.sent_packets();

    ASSERT_EQ(sent.size(), 1U);

    const auto message = parse_message(sent.front().data);

    ASSERT_TRUE(message);
    EXPECT_EQ(message->address(), "/opendeck/strip/3");
    EXPECT_EQ(message->type_tags(), ",iiii");
    EXPECT_EQ(message->arg<OscInt32>(0), 123);
    EXPECT_EQ(message->arg<OscInt32>(1), 124);
    EXPECT_EQ(message->arg<OscInt32>(2), 125);
    EXPECT_EQ(message->arg<OscInt32>(3), 75);
}

TEST_F(OscProtocolTest, SendsOutboundPacketsToAllConfiguredDestinations)
{
    constexpr uint8_t  SECOND_DEST_OCTET_3 = 127;
    constexpr uint16_t SECOND_DEST_PORT    = 9100;

    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet0, DEST_OCTET_0));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet1, DEST_OCTET_1));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet2, DEST_OCTET_2));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet3, SECOND_DEST_OCTET_3));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Port, SECOND_DEST_PORT));
    publish_network_identity();
    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_sent_packets(2));
    _hwa.clear_sent_packets();

    signaling::publish(signaling::OscIoSignal{
        .source          = signaling::IoEventSource::Analog,
        .component_index = 3,
        .int32_value     = static_cast<int32_t>(io::inputs::analog::POSITION_MAX_VALUE),
        .float_value     = 1.0F,
        .direction       = signaling::SignalDirection::Out,
    });

    ASSERT_TRUE(wait_for_sent_packets(2));

    const auto sent = _hwa.sent_packets();

    ASSERT_EQ(sent.size(), 2U);
    EXPECT_EQ(sent.at(0).dest.sin_addr.s_addr,
              endpoint(DEST_OCTET_0, DEST_OCTET_1, DEST_OCTET_2, DEST_OCTET_3, 0).sin_addr.s_addr);
    EXPECT_EQ(sys_be16_to_cpu(sent.at(0).dest.sin_port), DEST_PORT);
    EXPECT_EQ(sent.at(1).dest.sin_addr.s_addr,
              endpoint(DEST_OCTET_0, DEST_OCTET_1, DEST_OCTET_2, SECOND_DEST_OCTET_3, 0).sin_addr.s_addr);
    EXPECT_EQ(sys_be16_to_cpu(sent.at(1).dest.sin_port), SECOND_DEST_PORT);
}

TEST_F(OscProtocolTest, BacksOffFailedDestinationWithoutRetryingQueuedEvents)
{
    publish_network_identity();
    _hwa.set_send_result(false);

    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_send_attempts(1));

    const auto first_attempts = _hwa.send_attempts();

    ASSERT_EQ(first_attempts.size(), 1U);
    EXPECT_FALSE(first_attempts.front().result);
    EXPECT_EQ(first_attempts.front().flags, ZSOCK_MSG_DONTWAIT);

    _hwa.set_send_result(true);

    signaling::publish(signaling::OscIoSignal{
        .source          = signaling::IoEventSource::Analog,
        .component_index = 3,
        .int32_value     = static_cast<int32_t>(io::inputs::analog::POSITION_MAX_VALUE),
        .float_value     = 1.0F,
        .direction       = signaling::SignalDirection::Out,
    });

    k_msleep(20);
    EXPECT_EQ(_hwa.send_attempt_count(), 1U);
    EXPECT_EQ(_hwa.sent_packet_count(), 0U);
}

TEST_F(OscProtocolTest, ReceivesOutputCommand)
{
    publish_network_identity();

    RawIoCollector              collector;
    protocol::osc::PacketBuffer packet = {};
    const auto                  size   = protocol::osc::make_packet(packet,
                                                                    protocol::osc::OscIndexedAddress{
                                                                        .prefix = protocol::osc::paths::BASIC_OUTPUT.c_str(),
                                                                        .index  = 5,
                                                                    },
                                                                    protocol::osc::OscInt32{ 64 });

    ASSERT_TRUE(size);
    _hwa.push_received(packet_span(packet, *size), endpoint(192, 168, 1, 10, 50000));

    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_raw_io(collector, 1));

    const auto signals = collector.signals();

    ASSERT_EQ(signals.size(), 1U);
    EXPECT_EQ(signals.front().source, signaling::IoEventSource::BasicOutput);
    EXPECT_EQ(signals.front().component_index, 5U);
    ASSERT_TRUE(signals.front().int32_value.has_value());
    EXPECT_EQ(*signals.front().int32_value, 64);
    EXPECT_EQ(signals.front().direction, signaling::SignalDirection::In);
}

TEST_F(OscProtocolTest, ReceivesStripCommandsWithFourIntegerArguments)
{
    using namespace protocol::osc;
    publish_network_identity();

    std::vector<signaling::OscStripSignal> pixels;

    signaling::subscribe<signaling::OscStripSignal>(
        [&](const signaling::OscStripSignal& signal)
        {
            pixels.push_back(signal);
        });

    const auto queue = [&](std::string_view address, const auto&... args)
    {
        PacketBuffer packet = {};
        const auto   size   = make_packet(packet, address, args...);

        ASSERT_TRUE(size);
        _hwa.push_received(packet_span(packet, *size), endpoint(192, 168, 1, 10, 50000));
    };

    queue("/opendeck/strip/0", OscInt32{ 1 }, OscInt32{ 2 }, OscInt32{ 3 });
    queue("/opendeck/strip/0", OscInt32{ 1 }, OscInt32{ 2 }, OscInt32{ 3 }, OscFloat32{ 0.5F });
    queue("/opendeck/strip/0", OscInt32{ 1 }, OscInt32{ 2 }, OscInt32{ 3 }, OscInt32{ 4 }, OscInt32{ 5 });
    queue("/opendeck/strip/5", OscInt32{ 255 }, OscInt32{ 64 }, OscInt32{ 9 }, OscInt32{ 50 });
    queue("/opendeck/strip/0", OscInt32{ -1 }, OscInt32{ 256 }, OscInt32{ 0 }, OscInt32{ 101 });

    // Wait for a subsequent command so rejected packets need no timeout.
    RawIoCollector collector;

    queue("/opendeck/output/0", OscInt32{ 0 });
    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_raw_io(collector, 1));
    ASSERT_EQ(pixels.size(), 2U);
    EXPECT_EQ(pixels[0].index, 5U);
    EXPECT_EQ(pixels[0].red, 255);
    EXPECT_EQ(pixels[0].green, 64);
    EXPECT_EQ(pixels[0].blue, 9);
    EXPECT_EQ(pixels[0].brightness, 50);
    EXPECT_EQ(pixels[1].index, 0U);
    EXPECT_EQ(pixels[1].red, 0);
    EXPECT_EQ(pixels[1].green, 255);
    EXPECT_EQ(pixels[1].blue, 0);
    EXPECT_EQ(pixels[1].brightness, 100);
}

TEST_F(OscProtocolTest, DiscoveryResponseUsesConfiguredDestinationPort)
{
    publish_network_identity();

    protocol::osc::PacketBuffer packet = {};
    const auto                  size   = protocol::osc::make_packet(packet, protocol::osc::paths::DISCOVERY.c_str());

    ASSERT_TRUE(size);

    _hwa.push_received(packet_span(packet, *size), endpoint(192, 168, 1, 77, 54321));

    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_sent_packets(2));

    const auto sent           = _hwa.sent_packets();
    bool       found_response = false;

    for (const auto& sent_packet : sent)
    {
        const auto message = protocol::osc::parse_message(sent_packet.data);

        if (!message || (message->address() != protocol::osc::paths::DEVICE_INFO.c_str()))
        {
            continue;
        }

        if (sent_packet.dest.sin_addr.s_addr != endpoint(192, 168, 1, 77, 0).sin_addr.s_addr)
        {
            continue;
        }

        found_response = true;

        EXPECT_EQ(sys_be16_to_cpu(sent_packet.dest.sin_port), DEST_PORT);
        EXPECT_EQ(message->type_tags(), ",sssiss");
        EXPECT_EQ(*message->arg<protocol::osc::OscInt32>(3), LISTEN_PORT);
        EXPECT_EQ(*message->arg<protocol::osc::OscString>(4), "opendeck-test.local");
        EXPECT_EQ(*message->arg<protocol::osc::OscString>(5), "192.168.1.112");
    }

    EXPECT_TRUE(found_response);
}

TEST_F(OscProtocolTest, DiscoveryResponseUsesAllConfiguredDestinationPorts)
{
    constexpr uint8_t  SECOND_DEST_OCTET_3 = 127;
    constexpr uint16_t SECOND_DEST_PORT    = 9100;

    publish_network_identity();
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet0, DEST_OCTET_0));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet1, DEST_OCTET_1));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet2, DEST_OCTET_2));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet3, SECOND_DEST_OCTET_3));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Port, SECOND_DEST_PORT));

    protocol::osc::PacketBuffer packet = {};
    const auto                  size   = protocol::osc::make_packet(packet, protocol::osc::paths::DISCOVERY.c_str());

    ASSERT_TRUE(size);

    _hwa.push_received(packet_span(packet, *size), endpoint(192, 168, 1, 77, 54321));

    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_sent_packets(4));

    const auto sent          = _hwa.sent_packets();
    size_t     response_cnt  = 0;
    bool       found_port_1  = false;
    bool       found_port_2  = false;
    const auto response_dest = endpoint(192, 168, 1, 77, 0);

    for (const auto& sent_packet : sent)
    {
        const auto message = protocol::osc::parse_message(sent_packet.data);

        if (!message || (message->address() != protocol::osc::paths::DEVICE_INFO.c_str()))
        {
            continue;
        }

        if (sent_packet.dest.sin_addr.s_addr != response_dest.sin_addr.s_addr)
        {
            continue;
        }

        response_cnt++;

        found_port_1 |= sys_be16_to_cpu(sent_packet.dest.sin_port) == DEST_PORT;
        found_port_2 |= sys_be16_to_cpu(sent_packet.dest.sin_port) == SECOND_DEST_PORT;
    }

    EXPECT_EQ(response_cnt, 2U);
    EXPECT_TRUE(found_port_1);
    EXPECT_TRUE(found_port_2);
}

TEST_F(OscProtocolTest, ReceivesRefreshCommand)
{
    publish_network_identity();

    size_t refresh_req_cnt = 0;

    signaling::subscribe<signaling::SystemSignal>(
        [&](const signaling::SystemSignal& signal)
        {
            if (signal.system_event == signaling::SystemEvent::OscRefreshReq)
            {
                refresh_req_cnt++;
            }
        });

    protocol::osc::PacketBuffer packet = {};
    const auto                  size   = protocol::osc::make_packet(packet, protocol::osc::paths::REFRESH_REQ.c_str());

    ASSERT_TRUE(size);

    _hwa.push_received(packet_span(packet, *size), endpoint(192, 168, 1, 10, 50000));

    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return refresh_req_cnt == 1;
        },
        1000));
}

TEST_F(OscProtocolTest, RestrictsIncomingPacketsToConfiguredDestinationIp)
{
    publish_network_identity();
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::RestrictIncomingToDestIp, 1));

    RawIoCollector              collector;
    protocol::osc::PacketBuffer packet = {};
    const auto                  size   = protocol::osc::make_packet(packet,
                                                                    protocol::osc::OscIndexedAddress{
                                                                        .prefix = protocol::osc::paths::BASIC_OUTPUT.c_str(),
                                                                        .index  = 5,
                                                                    },
                                                                    protocol::osc::OscInt32{ 1 });

    ASSERT_TRUE(size);
    _hwa.push_received(packet_span(packet, *size), endpoint(192, 168, 1, 77, 50000));

    ASSERT_TRUE(_osc.init());
    k_msleep(20);
    EXPECT_EQ(collector.count(), 0U);
}

TEST_F(OscProtocolTest, RestrictsIncomingPacketsToAnyConfiguredDestinationIp)
{
    constexpr uint8_t SECOND_DEST_OCTET_3 = 77;

    publish_network_identity();
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet0, DEST_OCTET_0));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet1, DEST_OCTET_1));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet2, DEST_OCTET_2));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Ipv4Octet3, SECOND_DEST_OCTET_3));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::Dest2Port, DEST_PORT));
    ASSERT_TRUE(set_osc_setting(protocol::osc::Setting::RestrictIncomingToDestIp, 1));

    RawIoCollector              collector;
    protocol::osc::PacketBuffer packet = {};
    const auto                  size   = protocol::osc::make_packet(packet,
                                                                    protocol::osc::OscIndexedAddress{
                                                                        .prefix = protocol::osc::paths::BASIC_OUTPUT.c_str(),
                                                                        .index  = 5,
                                                                    },
                                                                    protocol::osc::OscInt32{ 1 });

    ASSERT_TRUE(size);
    _hwa.push_received(packet_span(packet, *size), endpoint(DEST_OCTET_0, DEST_OCTET_1, DEST_OCTET_2, SECOND_DEST_OCTET_3, 50000));

    ASSERT_TRUE(_osc.init());
    ASSERT_TRUE(wait_for_raw_io(collector, 1));
    EXPECT_EQ(collector.count(), 1U);
}
