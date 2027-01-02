/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "firmware/src/protocol/osc/packet/packet.h"
#include "firmware/src/protocol/osc/shared/paths.h"

#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>

using namespace opendeck;
using namespace opendeck::firmware::protocol::osc;

namespace
{
    std::span<const uint8_t> packet_span(const PacketBuffer& packet, size_t size)
    {
        return std::span<const uint8_t>(packet.data(), size);
    }
}    // namespace

TEST(OscPacketTest, BuildsAndReadsIntPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet, "/opendeck/analog/0", OscInt32{ 1234 });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto value = message->arg<OscInt32>(0);

    ASSERT_TRUE(value);
    EXPECT_EQ(message->address(), "/opendeck/analog/0");
    EXPECT_EQ(message->type_tags(), ",i");
    EXPECT_EQ(*value, 1234);
}

TEST(OscPacketTest, BuildsIndexedAddressPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  OscIndexedAddress{
                                      .prefix = paths::ANALOG.c_str(),
                                      .index  = 42,
                                  },
                                  OscInt32{ 1234 });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto value = message->arg<OscInt32>(0);

    ASSERT_TRUE(value);
    EXPECT_EQ(message->address(), "/opendeck/analog/42");
    EXPECT_EQ(*value, 1234);
}

TEST(OscPacketTest, BuildsBasicOutputLevelPacket)
{
    PacketBuffer packet = {};
    const auto   size   = make_packet(packet,
                                      firmware::signaling::OscIoSignal{
                                          .source          = firmware::signaling::IoEventSource::BasicOutput,
                                          .component_index = 3,
                                          .int32_value     = 75,
                                          .direction       = firmware::signaling::SignalDirection::Out,
                                      });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);
    EXPECT_EQ(message->address(), "/opendeck/output/3");
    EXPECT_EQ(message->type_tags(), ",i");
    EXPECT_EQ(message->arg<OscInt32>(0), 75);
}

TEST(OscPacketTest, BuildsTouchSensorPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  firmware::signaling::OscSensorSignal{
                                      .payload = firmware::signaling::OscSensorCap1188TouchSignal{
                                          .index = 7,
                                          .value = 1,
                                      },
                                      .direction = firmware::signaling::SignalDirection::Out,
                                  });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto value = message->arg<OscInt32>(0);

    ASSERT_TRUE(value);
    EXPECT_EQ(message->address(), "/opendeck/sensors/cap1188/touch/7");
    EXPECT_EQ(message->type_tags(), ",i");
    EXPECT_EQ(*value, 1);
}

TEST(OscPacketTest, PreservesNegativeIntValue)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet, "/opendeck/encoder/1", OscInt32{ -1 });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto value = message->arg<OscInt32>(0);

    ASSERT_TRUE(value);
    EXPECT_EQ(message->address(), "/opendeck/encoder/1");
    EXPECT_EQ(message->type_tags(), ",i");
    EXPECT_EQ(*value, -1);
}

TEST(OscPacketTest, BuildsAndReadsFloatPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet, "/opendeck/test/float", OscFloat32{ 0.5F });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto value = message->arg<OscFloat32>(0);

    ASSERT_TRUE(value);
    EXPECT_EQ(message->address(), "/opendeck/test/float");
    EXPECT_EQ(message->type_tags(), ",f");
    EXPECT_FLOAT_EQ(*value, 0.5F);
}

TEST(OscPacketTest, BuildsProximitySensorIntPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  firmware::signaling::OscSensorSignal{
                                      .payload = firmware::signaling::OscSensorApds9960ProximitySignal{
                                          .value = 127,
                                      },
                                      .direction = firmware::signaling::SignalDirection::Out,
                                  });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto value = message->arg<OscInt32>(0);

    ASSERT_TRUE(value);
    EXPECT_EQ(message->address(), paths::SENSOR_APDS9960_PROXIMITY.c_str());
    EXPECT_EQ(message->type_tags(), ",i");
    EXPECT_EQ(*value, 127);
}

TEST(OscPacketTest, BuildsAmbientLightSensorFloatPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  firmware::signaling::OscSensorSignal{
                                      .payload = firmware::signaling::OscSensorApds9960AmbientLightSignal{
                                          .value = 0.25F,
                                      },
                                      .direction = firmware::signaling::SignalDirection::Out,
                                  });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto value = message->arg<OscFloat32>(0);

    ASSERT_TRUE(value);
    EXPECT_EQ(message->address(), paths::SENSOR_APDS9960_AMBIENT_LIGHT.c_str());
    EXPECT_EQ(message->type_tags(), ",f");
    EXPECT_FLOAT_EQ(*value, 0.25F);
}

TEST(OscPacketTest, BuildsDistanceSensorIntPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  firmware::signaling::OscSensorSignal{
                                      .payload = firmware::signaling::OscSensorVl53l4cxDistanceSignal{
                                          .value = 1234,
                                      },
                                      .direction = firmware::signaling::SignalDirection::Out,
                                  });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto value = message->arg<OscInt32>(0);

    ASSERT_TRUE(value);
    EXPECT_EQ(message->address(), paths::SENSOR_VL53L4CX_DISTANCE.c_str());
    EXPECT_EQ(message->type_tags(), ",i");
    EXPECT_EQ(*value, 1234);
}

TEST(OscPacketTest, BuildsDistanceNormSensorFloatPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  firmware::signaling::OscSensorSignal{
                                      .payload = firmware::signaling::OscSensorVl53l4cxDistanceNormSignal{
                                          .value = 0.5F,
                                      },
                                      .direction = firmware::signaling::SignalDirection::Out,
                                  });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto value = message->arg<OscFloat32>(0);

    ASSERT_TRUE(value);
    EXPECT_EQ(message->address(), paths::SENSOR_VL53L4CX_DISTANCE_NORM.c_str());
    EXPECT_EQ(message->type_tags(), ",f");
    EXPECT_FLOAT_EQ(*value, 0.5F);
}

TEST(OscPacketTest, BuildsRgbSensorFloatPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  firmware::signaling::OscSensorSignal{
                                      .payload = firmware::signaling::OscSensorApds9960RgbSignal{
                                          .red   = 0.25F,
                                          .green = 0.5F,
                                          .blue  = 0.75F,
                                      },
                                      .direction = firmware::signaling::SignalDirection::Out,
                                  });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto red   = message->arg<OscFloat32>(0);
    const auto green = message->arg<OscFloat32>(1);
    const auto blue  = message->arg<OscFloat32>(2);

    ASSERT_TRUE(red);
    ASSERT_TRUE(green);
    ASSERT_TRUE(blue);
    EXPECT_EQ(message->address(), paths::SENSOR_APDS9960_RGB.c_str());
    EXPECT_EQ(message->type_tags(), ",fff");
    EXPECT_FLOAT_EQ(*red, 0.25F);
    EXPECT_FLOAT_EQ(*green, 0.5F);
    EXPECT_FLOAT_EQ(*blue, 0.75F);
}

TEST(OscPacketTest, BuildsMicrophoneAmplitudePacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  firmware::signaling::OscSensorSignal{
                                      .payload = firmware::signaling::OscSensorMicrophoneAmplitudeSignal{
                                          .rms         = 0.5F,
                                          .peak        = 1.0F,
                                          .envelope    = 0.25F,
                                          .noise_floor = 0.125F,
                                      },
                                      .direction = firmware::signaling::SignalDirection::Out,
                                  });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto rms         = message->arg<OscFloat32>(0);
    const auto peak        = message->arg<OscFloat32>(1);
    const auto envelope    = message->arg<OscFloat32>(2);
    const auto noise_floor = message->arg<OscFloat32>(3);

    ASSERT_TRUE(rms);
    ASSERT_TRUE(peak);
    ASSERT_TRUE(envelope);
    ASSERT_TRUE(noise_floor);
    EXPECT_EQ(message->address(), "/opendeck/sensors/microphone/amplitude");
    EXPECT_EQ(message->type_tags(), ",ffff");
    EXPECT_FLOAT_EQ(*rms, 0.5F);
    EXPECT_FLOAT_EQ(*peak, 1.0F);
    EXPECT_FLOAT_EQ(*envelope, 0.25F);
    EXPECT_FLOAT_EQ(*noise_floor, 0.125F);
}

TEST(OscPacketTest, BuildsMicrophoneFrequencyPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  firmware::signaling::OscSensorSignal{
                                      .payload = firmware::signaling::OscSensorMicrophoneFrequencySignal{
                                          .bass   = 0.0F,
                                          .mid    = 0.5F,
                                          .treble = 1.0F,
                                      },
                                      .direction = firmware::signaling::SignalDirection::Out,
                                  });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto bass   = message->arg<OscFloat32>(0);
    const auto mid    = message->arg<OscFloat32>(1);
    const auto treble = message->arg<OscFloat32>(2);

    ASSERT_TRUE(bass);
    ASSERT_TRUE(mid);
    ASSERT_TRUE(treble);
    EXPECT_EQ(message->address(), "/opendeck/sensors/microphone/frequency");
    EXPECT_EQ(message->type_tags(), ",fff");
    EXPECT_FLOAT_EQ(*bass, 0.0F);
    EXPECT_FLOAT_EQ(*mid, 0.5F);
    EXPECT_FLOAT_EQ(*treble, 1.0F);
}

TEST(OscPacketTest, BuildsMicrophoneSoundPacket)
{
    PacketBuffer packet = {};

    for (const bool detected : { false, true })
    {
        const auto size = make_packet(packet,
                                      firmware::signaling::OscSensorSignal{
                                          .payload = firmware::signaling::OscSensorMicrophoneSoundSignal{
                                              .detected = detected,
                                          },
                                          .direction = firmware::signaling::SignalDirection::Out,
                                      });

        ASSERT_TRUE(size);

        const auto message = parse_message(packet_span(packet, *size));

        ASSERT_TRUE(message);

        const auto value = message->arg<OscInt32>(0);

        ASSERT_TRUE(value);
        EXPECT_EQ(message->address(), "/opendeck/sensors/microphone/sound");
        EXPECT_EQ(message->type_tags(), ",i");
        EXPECT_EQ(*value, detected ? 1 : 0);
    }
}

TEST(OscPacketTest, BuildsMicrophoneTransientPacket)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  firmware::signaling::OscSensorSignal{
                                      .payload = firmware::signaling::OscSensorMicrophoneTransientSignal{
                                          .strength = 0.75F,
                                      },
                                      .direction = firmware::signaling::SignalDirection::Out,
                                  });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto strength = message->arg<OscFloat32>(0);

    ASSERT_TRUE(strength);
    EXPECT_EQ(message->address(), "/opendeck/sensors/microphone/transient");
    EXPECT_EQ(message->type_tags(), ",f");
    EXPECT_FLOAT_EQ(*strength, 0.75F);
}

TEST(OscPacketTest, RejectsMalformedIntPacket)
{
    constexpr std::array<uint8_t, 4> packet = {
        '/',
        'x',
        'x',
        'x',
    };

    EXPECT_FALSE(parse_message(packet));
}

TEST(OscPacketTest, ParsesDiscoveryWithoutArguments)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet, paths::DISCOVERY.c_str());

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);
    EXPECT_EQ(message->address(), paths::DISCOVERY.c_str());
    EXPECT_TRUE(message->empty());
}

TEST(OscPacketTest, BuildsDiscoveryResponse)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  paths::DEVICE_INFO.c_str(),
                                  OscString{ "opendeck" },
                                  OscString{ OPENDECK_TARGET },
                                  OscString{ "8.0.1" },
                                  OscInt32{ 9001 },
                                  OscString{ "opendeck-test.local" },
                                  OscString{ "192.168.1.112" });

    ASSERT_TRUE(size);

    const auto message = parse_message(packet_span(packet, *size));

    ASSERT_TRUE(message);

    const auto product = message->arg<OscString>(0);
    const auto target  = message->arg<OscString>(1);
    const auto version = message->arg<OscString>(2);
    const auto port    = message->arg<OscInt32>(3);
    const auto name    = message->arg<OscString>(4);
    const auto ip      = message->arg<OscString>(5);

    ASSERT_TRUE(product);
    ASSERT_TRUE(target);
    ASSERT_TRUE(version);
    ASSERT_TRUE(port);
    ASSERT_TRUE(name);
    ASSERT_TRUE(ip);
    EXPECT_EQ(message->address(), paths::DEVICE_INFO.c_str());
    EXPECT_EQ(message->type_tags(), ",sssiss");
    EXPECT_EQ(*product, "opendeck");
    EXPECT_EQ(*target, OPENDECK_TARGET);
    EXPECT_EQ(*version, "8.0.1");
    EXPECT_EQ(*port, 9001);
    EXPECT_EQ(*name, "opendeck-test.local");
    EXPECT_EQ(*ip, "192.168.1.112");
}

TEST(OscPacketTest, RejectsPacketWhichDoesNotFitBuffer)
{
    PacketBuffer packet = {};

    const std::string_view too_long_address(
        "/opendeck/analog/000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000");

    EXPECT_FALSE(make_packet(packet, too_long_address, OscInt32{ 1 }));
}

TEST(OscPacketTest, RejectsTruncatedArgument)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet, "/opendeck/analog/0", OscInt32{ 1234 });

    ASSERT_TRUE(size);
    ASSERT_GT(*size, sizeof(uint32_t));
    EXPECT_FALSE(parse_message(packet_span(packet, *size - 1U)));
}

TEST(OscPacketTest, RejectsUnterminatedString)
{
    constexpr std::array<uint8_t, 8> packet = {
        '/',
        'o',
        'p',
        'e',
        'n',
        'd',
        'e',
        'c',
    };

    EXPECT_FALSE(parse_message(packet));
}

TEST(OscPacketTest, RejectsUnsupportedArgumentCount)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet,
                                  "/opendeck/test/too-many",
                                  OscInt32{ 0 },
                                  OscInt32{ 1 },
                                  OscInt32{ 2 },
                                  OscInt32{ 3 },
                                  OscInt32{ 4 },
                                  OscInt32{ 5 },
                                  OscInt32{ 6 },
                                  OscInt32{ 7 },
                                  OscInt32{ 8 });

    ASSERT_TRUE(size);
    EXPECT_FALSE(parse_message(packet_span(packet, *size)));
}

TEST(OscPacketTest, RejectsExtraTrailingBytes)
{
    PacketBuffer packet = {};

    const auto size = make_packet(packet, "/opendeck/analog/0", OscInt32{ 1234 });

    ASSERT_TRUE(size);
    ASSERT_LT(*size, packet.size());

    packet[*size] = 0xff;

    EXPECT_FALSE(parse_message(packet_span(packet, *size + 1U)));
}

TEST(OscAddressTest, ParsesIndexedAddress)
{
    const auto index = paths::parse_indexed("/opendeck/output/42", paths::BASIC_OUTPUT.c_str());

    ASSERT_TRUE(index);
    EXPECT_EQ(*index, 42);
}

TEST(OscAddressTest, RejectsInvalidIndexedAddress)
{
    EXPECT_FALSE(paths::parse_indexed("/opendeck/output", paths::BASIC_OUTPUT.c_str()));
    EXPECT_FALSE(paths::parse_indexed("/opendeck/output/foo", paths::BASIC_OUTPUT.c_str()));
    EXPECT_FALSE(paths::parse_indexed("/opendeck/switch/1", paths::BASIC_OUTPUT.c_str()));
}

TEST(OscAddressTest, ChecksIndexRangeForOutputsAndStrips)
{
    const auto maximum = std::numeric_limits<size_t>::max();

    for (const auto* prefix :
         { paths::BASIC_OUTPUT.c_str(), paths::STRIP.c_str() })
    {
        const auto address = std::string(prefix) + "/" + std::to_string(maximum);

        EXPECT_EQ(paths::parse_indexed(address, prefix), maximum);
        EXPECT_FALSE(paths::parse_indexed(address + "0", prefix));
        EXPECT_FALSE(paths::parse_indexed(address + "x", prefix));
    }
}
