/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "tests/shared/helpers/database.h"

#include "firmware/src/database/builder/builder.h"
#include "firmware/src/io/i2c/hwa/test/hwa_test.h"
#include "firmware/src/io/i2c/peripherals/display/instance/impl/display.h"
#include "firmware/src/util/configurable/configurable.h"

using namespace opendeck::firmware;
using namespace opendeck::firmware::io::i2c;

namespace
{
    class DisplayTest : public ::testing::Test
    {
        protected:
        void SetUp() override
        {
            ASSERT_TRUE(_admin.init(_handlers));
            ASSERT_TRUE(_admin.factory_reset());
        }

        void TearDown() override
        {
            ConfigHandler.clear();
            signaling::clear_registry();
        }

        void send_note()
        {
            midi_ump packet = {};
            packet.data[0]  = (static_cast<uint32_t>(UMP_MT_MIDI1_CHANNEL_VOICE) << 28U) |
                              ((static_cast<uint32_t>(UMP_MIDI_NOTE_ON) & 0x0fU) << 20U) | (60U << 8U) | 100U;

            ASSERT_TRUE(signaling::publish(signaling::UmpSignal{ .direction = signaling::SignalDirection::In, .packet = packet }));
            ASSERT_TRUE(zlibs::utils::signaling::drain());
        }

        bool refresh()
        {
            _hwa.write_addresses.clear();
            k_msleep(35);

            return _display.update();
        }

        opendeck::tests::NoOpDatabaseHandlers _handlers;
        database::Builder                     _builder;
        database::Admin&                      _admin = _builder.instance();
        HwaTest                               _hwa;
        display::Database                     _database{ _admin };
        display::Display                      _display{ _hwa, _database };
    };
}    // namespace

TEST(DisplayText, PadsAndTracksOnlyChangedPositions)
{
    display::DisplayElement<5, 0, 0, true> element;

    EXPECT_TRUE(element.empty());
    element.set_text("100%");
    EXPECT_FALSE(element.empty());
    EXPECT_STREQ("100% ", element.text());
    EXPECT_EQ(0x1fU, element.change());
    element.clear_change();

    const auto previous = element.last_update_time();

    k_msleep(2);
    element.set_text("100%");
    EXPECT_EQ(0U, element.change());
    EXPECT_GT(element.last_update_time(), previous);

    element.set_text("%d", 10);
    EXPECT_STREQ("10   ", element.text());
    EXPECT_EQ(0x0cU, element.change());
    element.set_text("");
    EXPECT_EQ(0x0fU, element.change());
    EXPECT_STREQ("     ", element.text());
    EXPECT_TRUE(element.empty());
    element.set_text("%d", 42);
    EXPECT_FALSE(element.empty());
}

TEST(DisplayText, ClipsToElementWidthAndRejectsOversizedInput)
{
    display::DisplayElement<4, 0, 0, true> element;

    element.set_text("CH%d %d", 12, 127);
    EXPECT_STREQ("CH12", element.text());
    element.clear_change();
    element.set_text("1234567890123456789012345678901");
    element.set_text("%s", "12345678901234567890123456789012");
    EXPECT_STREQ("CH12", element.text());
    EXPECT_EQ(0U, element.change());
}

TEST_F(DisplayTest, DefersReinitializationUntilDisplayUpdate)
{
    ASSERT_TRUE(_display.init(0));
    ASSERT_TRUE(refresh());
    _hwa.write_addresses.clear();

    ASSERT_EQ(ConfigHandler.set(sys::Config::Block::I2c,
                                static_cast<uint8_t>(sys::Config::Section::I2c::Display),
                                static_cast<size_t>(display::Setting::Resolution),
                                display::DisplayResolution::Res128x32),
              sys::Config::Status::Ack);
    EXPECT_TRUE(_hwa.write_addresses.empty());
    ASSERT_TRUE(_display.update());
    EXPECT_FALSE(_hwa.write_addresses.empty());
    ASSERT_TRUE(refresh());
    ASSERT_TRUE(refresh());
    EXPECT_TRUE(_hwa.write_addresses.empty());
}

TEST_F(DisplayTest, AcceptsEventsAfterLateConnectionAndReconnect)
{
    _hwa.connected = false;

    EXPECT_FALSE(_display.init(0));
    send_note();
    EXPECT_FALSE(refresh());
    EXPECT_TRUE(_hwa.write_addresses.empty());

    _hwa.connected = true;

    ASSERT_TRUE(_display.init(0));
    ASSERT_TRUE(refresh());
    ASSERT_FALSE(_hwa.write_addresses.empty());

    const auto startup_writes = _hwa.write_addresses.size();

    send_note();
    ASSERT_TRUE(refresh());
    EXPECT_FALSE(_hwa.write_addresses.empty());
    send_note();
    ASSERT_TRUE(refresh());
    EXPECT_TRUE(_hwa.write_addresses.empty());

    _hwa.connected = false;

    ASSERT_TRUE(signaling::publish(signaling::MidiIoSignal{ .channel = 1, .index = 10, .value = 42, .message = protocol::midi::MessageType::ControlChange }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    EXPECT_FALSE(refresh());
    ASSERT_TRUE(_display.deinit());
    send_note();
    EXPECT_FALSE(refresh());

    _hwa.connected = true;

    ASSERT_TRUE(_display.init(1));
    ASSERT_TRUE(refresh());
    EXPECT_EQ(startup_writes, _hwa.write_addresses.size());
    send_note();
    EXPECT_TRUE(refresh());
    EXPECT_FALSE(_hwa.write_addresses.empty());
}
