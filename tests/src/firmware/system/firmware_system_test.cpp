/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "tests/shared/helpers/database.h"

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_MIDI
#include "tests/shared/helpers/midi.h"
#endif
#include "tests/shared/helpers/misc.h"
#include "firmware/src/database/shared/layout.h"
#include "firmware/src/io/indicators/shared/common.h"
#include "firmware/src/global/midi_program.h"
#include "firmware/src/io/inputs/analog/shared/common.h"
#include "firmware/src/io/inputs/digital/encoders/shared/common.h"
#include "firmware/src/io/inputs/digital/basic/shared/common.h"
#include "firmware/src/io/i2c/peripherals/display/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_apds9960/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_bno085/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_cap1188/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_vl53l4cx/shared/common.h"
#include "firmware/src/io/i2c/peripherals/sensor_vl53l5cx/shared/common.h"
#include "firmware/src/io/microphone/shared/common.h"
#include "firmware/src/io/outputs/digital/basic/common.h"
#include "firmware/src/io/outputs/strips/common.h"
#include "firmware/src/io/touchscreen/shared/common.h"
#include "firmware/src/protocol/midi/shared/common.h"
#include "firmware/src/protocol/osc/shared/common.h"
#include "firmware/src/system/builder/builder.h"

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_TRAFFIC_INDICATORS
#include "common/src/io/indicators/hwa/test/hwa_test.h"
#include "firmware/src/io/indicators/instance/impl/indicators.h"
#endif
#include "firmware/src/signaling/signaling.h"
#include "firmware/src/util/configurable/configurable.h"

#include <atomic>

using namespace opendeck;
using namespace opendeck::firmware;

namespace
{
    LOG_MODULE_REGISTER(system_test, LOG_LEVEL_INF);

    std::vector<uint8_t> handshake_req = { 0xF0, 0x00, 0x53, 0x43, 0x00, 0x00, 0x01, 0xF7 };
    std::vector<uint8_t> handshake_ack = { 0xF0, 0x00, 0x53, 0x43, 0x01, 0x00, 0x01, 0xF7 };

    class SystemTest : public ::testing::Test
    {
        protected:
        void SetUp() override
        {
#ifdef CONFIG_PROJECT_TARGET_SUPPORT_MDNS
            _system._hwa._builder_mdns._hwa.ip_address_value.clear();
#endif
        }

        void TearDown() override
        {
            io::Base::resume();
            protocol::Base::resume();
            ConfigHandler.clear();
            signaling::clear_registry();
        }

        void init_initialized_system()
        {
            ASSERT_TRUE(_system._hwa.database().init(_database_handlers));
            ASSERT_TRUE(_system._instance.init());

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_CONFIG_INTERFACE_USB_MIDI
            handshake();
            unlock_config();
#endif
        }

        sys::Builder _system;
#ifdef CONFIG_PROJECT_TARGET_SUPPORT_MIDI
        tests::MIDIHelper _helper = tests::MIDIHelper(_system);
#endif
        tests::NoOpDatabaseHandlers _database_handlers;

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_CONFIG_INTERFACE_USB_MIDI
        int supported_presets()
        {
            LOG_INF("Checking the number of supported presets");

            auto response = _helper.send_raw_sysex_to_stub(std::vector<uint8_t>({ 0xF0,
                                                                                  0x00,
                                                                                  0x53,
                                                                                  0x43,
                                                                                  0x00,
                                                                                  0x00,
                                                                                  SYSEX_CR_SUPPORTED_PRESETS,
                                                                                  0xF7 }));

            return response.at(8);
        }

        void handshake()
        {
            LOG_INF("Sending handshake");

            auto response = _helper.send_raw_sysex_to_stub(handshake_req);

            ASSERT_EQ(handshake_ack, response);
        }

        void unlock_config()
        {
            const auto token = sys::make_config_unlock_token(_system._hwa.serial);

            for (size_t i = 0; i < token.size(); i++)
            {
                ASSERT_TRUE(_helper.database_write_to_system_via_sysex(sys::Config::Section::Global::ConfigUnlock,
                                                                       i,
                                                                       token.at(i)));
            }
        }
#endif
    };
}    // namespace

#if defined(CONFIG_PROJECT_TARGET_SUPPORT_SWITCHES) && !defined(CONFIG_PROJECT_TARGET_SUPPORT_ENCODERS)
TEST_F(SystemTest, SwitchesInitializeWithoutEncoders)
{
    auto& digital = _system._hwa._builder_digital;

    ASSERT_TRUE(_system._hwa.database().init(_database_handlers));
    EXPECT_CALL(digital._builderBasicInputs._hwa, init()).WillOnce(Return(true));
    ASSERT_TRUE(digital.instance().init());
    EXPECT_EQ(0U, io::inputs::digital::encoders::Collection::size());
    EXPECT_EQ(0U, digital._builderEncoders.instance().refreshable_components());
}
#endif

TEST_F(SystemTest, InitializesRegisteredStripHandler)
{
    auto* strips = _system._hwa.io().at(static_cast<size_t>(io::Io::Strips));

    ASSERT_EQ(strips, &_system._hwa._builder_strips.instance());

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_STRIPS
    ASSERT_TRUE(_system._hwa.database().init(_database_handlers));
    EXPECT_CALL(_system._hwa._builder_strips._hwa, write(_)).Times(2).WillRepeatedly(Return(true));
    EXPECT_CALL(_system._hwa._builder_strips._hwa, init())
        .WillOnce(::testing::Return(true))
        .WillOnce(::testing::Return(false));
    EXPECT_TRUE(strips->init());
#endif
    EXPECT_FALSE(strips->init());
}

#if defined(CONFIG_PROJECT_TARGET_SUPPORT_STRIPS) && defined(CONFIG_PROJECT_TARGET_SUPPORT_OSC)
TEST_F(SystemTest, OscStripPacketReplacesMidiPulseAndUpdatesOnePixel)
{
    using namespace protocol::osc;
    using namespace zlibs::utils::midi::midi1;
    using Section      = database::Config::Section::Strips;
    using StripSetting = io::outputs::strips::Setting;

    if (CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH < 2)
    {
        GTEST_SKIP() << "Requires two configurable pixels";
    }

    auto& db     = _system._hwa.database();
    auto& strips = _system._hwa._builder_strips;
    auto& osc    = _system._hwa._builder_osc;

    ASSERT_TRUE(db.init(_database_handlers));
    ASSERT_TRUE(db.update(Section::Global, StripSetting::ChainLength, 2));
    ASSERT_TRUE(db.update(Section::Global, StripSetting::PulseWithMidiClock, 1));
    ASSERT_TRUE(db.update(Section::ControlType, 0, io::outputs::ControlType::MidiInCcMultiVal));
    ASSERT_TRUE(db.update(Section::Channel, 0, 1));
    ASSERT_TRUE(db.update(Section::ActivationId, 0, 7));
    ASSERT_TRUE(db.update(Section::ControlType, 1, io::outputs::ControlType::Static));
    EXPECT_CALL(strips._hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(strips._hwa, write(_)).Times(4).WillRepeatedly(Return(true));
    ASSERT_TRUE(strips.instance().init());
    io::Base::resume();

    // Put pixel 0 in the dark phase of its 12-tick pulse.
    const auto ticks = [](size_t count)
    {
        for (size_t i = 0; i < count; i++)
        {
            ASSERT_TRUE(signaling::publish(signaling::UmpSignal{ .direction = signaling::SignalDirection::In, .packet = timing_clock(0) }));
        }

        ASSERT_TRUE(zlibs::utils::signaling::drain());
    };

    ASSERT_TRUE(signaling::publish(signaling::UmpSignal{ .direction = signaling::SignalDirection::In, .packet = control_change(0, 0, 7, 105) }));
    ticks(12);

    struct k_sem written;

    k_sem_init(&written, 0, 1);
    EXPECT_CALL(strips._hwa, write(_)).WillOnce([&](std::span<uint8_t> channels)
                                                {
                                                    EXPECT_THAT(channels, ::testing::ElementsAre(62, 62, 63, 255, 255, 255));
                                                    k_sem_give(&written);

                                                    return true;
                                                });

    PacketBuffer packet = {};
    const auto   size   = make_packet(packet, "/opendeck/strip/0", OscInt32{ 123 }, OscInt32{ 124 }, OscInt32{ 125 }, OscInt32{ 50 });

    ASSERT_TRUE(size);
    osc._hwa.push_received(std::span(packet).first(*size), {});
    ASSERT_TRUE(osc.instance().init());

    const auto result = k_sem_take(&written, K_MSEC(1000));

    EXPECT_TRUE(osc.instance().deinit());
    ASSERT_EQ(result, 0);
    ASSERT_TRUE(signaling::publish(signaling::OscStripSignal{ .index = 2, .brightness = 100 }));
    ticks(24);

    uint16_t color = 0;

    ASSERT_EQ(sys::Config::Status::Ack, ConfigHandler.get(sys::Config::Block::Strips, static_cast<uint8_t>(sys::Config::Section::Strips::TestColor), 0, color));
    EXPECT_EQ(color, static_cast<uint16_t>(io::outputs::MidiColor::Custom));
}
#endif

TEST_F(SystemTest, FirstBootDatabaseInitializationCompletesComponentInitialization)
{
    size_t init_complete_cnt = 0;
    size_t program_msg_cnt   = 0;

    signaling::subscribe<signaling::SystemSignal>(
        [&](const signaling::SystemSignal& event)
        {
            if (event.system_event == signaling::SystemEvent::InitComplete)
            {
                init_complete_cnt++;
            }
        });

    signaling::subscribe<signaling::InternalProgram>(
        [&](const signaling::InternalProgram& signal)
        {
            program_msg_cnt++;
        });

    ASSERT_TRUE(_system._instance.init());
    k_msleep(sys::INITIAL_IO_RESUME_DELAY_MS);
    ASSERT_EQ(1, init_complete_cnt);
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return program_msg_cnt > 0;
        }));
}

TEST_F(SystemTest, FullDatabaseInitialValues)
{
    init_initialized_system();

    auto& db = _system._hwa.database();

    const auto expected_signature = static_cast<uint16_t>(database::AppLayout::common_uid() ^
                                                          database::AppLayout::preset_uid() ^
                                                          static_cast<uint16_t>(OPENDECK_TARGET_UID) ^
                                                          static_cast<uint16_t>(db.supported_presets()));

    auto verify = [&](uint32_t expected, auto section, auto index)
    {
        uint32_t actual = 0;

        ASSERT_TRUE(db.read(section, index, actual));
        ASSERT_EQ(expected, actual);
    };

    auto verify_common = [&](uint32_t expected, auto index)
    {
        verify(expected, database::Config::Section::Common::CommonSettings, index);
    };

    for (int preset = 0; preset < db.supported_presets(); preset++)
    {
        ASSERT_TRUE(db.set_preset(preset));
        verify_common(preset, database::Config::CommonSetting::ActivePreset);
        verify_common(0, database::Config::CommonSetting::PresetPreserve);

        for (int i = static_cast<int>(database::Config::CommonSetting::CustomCommonSettingStart);
             i < static_cast<int>(database::Config::CommonSetting::CustomCommonSettingEnd);
             i++)
        {
            verify_common(0, i);
        }

        verify_common(expected_signature, database::Config::CommonSetting::Uid);

        using StripSetting = io::outputs::strips::Setting;
        verify(0, database::Config::Section::Strips::Global, StripSetting::PulseWithMidiClock);
        verify(0, database::Config::Section::Strips::Global, StripSetting::UseStartupAnimation);
        verify(0, database::Config::Section::Strips::Global, StripSetting::UseMidiProgramOffset);
        verify(CONFIG_PROJECT_TARGET_STRIP_DEFAULT_LENGTH, database::Config::Section::Strips::Global, StripSetting::ChainLength);

        for (int i = 0; i < static_cast<uint8_t>(protocol::midi::Setting::Count); i++)
        {
            uint32_t expected = 0;

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_MIDI
            if (i == static_cast<int>(protocol::midi::Setting::GlobalChannel))
            {
                expected = 1;
            }
#endif

            verify(expected, database::Config::Section::Global::MidiSettings, i);
        }

        for (int i = 0; i < static_cast<uint8_t>(protocol::osc::Setting::Count); i++)
        {
            uint32_t expected = 0;

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_OSC
            if ((i == static_cast<int>(protocol::osc::Setting::Dest1Port)) ||
                (i == static_cast<int>(protocol::osc::Setting::Dest2Port)) ||
                (i == static_cast<int>(protocol::osc::Setting::Dest3Port)) ||
                (i == static_cast<int>(protocol::osc::Setting::Dest4Port)))
            {
                expected = protocol::osc::DEFAULT_DEST_PORT;
            }
            else if (i == static_cast<int>(protocol::osc::Setting::ListenPort))
            {
                expected = protocol::osc::DEFAULT_LISTEN_PORT;
            }
#endif

            verify(expected, database::Config::Section::Global::OscSettings, i);
        }

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_SWITCHES
        for (size_t i = 0; i < io::inputs::digital::basic::Collection::size(); i++)
        {
            verify(0, database::Config::Section::Switch::Type, i);
            verify(0, database::Config::Section::Switch::MessageType, i);
            verify(127, database::Config::Section::Switch::Value, i);
            verify(1, database::Config::Section::Switch::Channel, i);
        }

        for (size_t group = 0; group < io::inputs::digital::basic::Collection::groups(); group++)
        {
            for (size_t i = 0; i < io::inputs::digital::basic::Collection::size(group); i++)
            {
                verify(i, database::Config::Section::Switch::MidiId, i + io::inputs::digital::basic::Collection::start_index(group));
            }
        }
#endif

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_ENCODERS
        for (size_t i = 0; i < io::inputs::digital::encoders::Collection::size(); i++)
        {
            verify(0, database::Config::Section::Encoder::Enable, i);
            verify(0, database::Config::Section::Encoder::Invert, i);
            verify(0, database::Config::Section::Encoder::Mode, i);
            verify(i, database::Config::Section::Encoder::MidiId1, i);
            verify(1, database::Config::Section::Encoder::Channel, i);
            verify(0, database::Config::Section::Encoder::LowerLimit, i);
            verify(16383, database::Config::Section::Encoder::UpperLimit, i);
            verify(127, database::Config::Section::Encoder::RepeatedValue, i);
            verify(i, database::Config::Section::Encoder::MidiId2, i);
        }
#endif

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_ADC
        for (size_t i = 0; i < io::inputs::analog::Collection::size(); i++)
        {
            verify(0, database::Config::Section::Analog::Enable, i);
            verify(0, database::Config::Section::Analog::Invert, i);
            verify(0, database::Config::Section::Analog::Type, i);
            verify(0, database::Config::Section::Analog::LowerLimit, i);
            verify(16383, database::Config::Section::Analog::UpperLimit, i);
            verify(1, database::Config::Section::Analog::Channel, i);
            verify(0, database::Config::Section::Analog::LowerOffset, i);
            verify(0, database::Config::Section::Analog::UpperOffset, i);
        }

        for (size_t group = 0; group < io::inputs::analog::Collection::groups(); group++)
        {
            for (size_t i = 0; i < io::inputs::analog::Collection::size(group); i++)
            {
                verify(i, database::Config::Section::Analog::MidiId, i + io::inputs::analog::Collection::start_index(group));
            }
        }
#endif

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_BASIC_OUTPUTS
        for (int i = 0; i < static_cast<uint8_t>(io::outputs::digital::basic::Setting::Count); i++)
        {
            verify(0, database::Config::Section::BasicOutputs::Global, i);
        }

        for (size_t group = 0; group < io::outputs::digital::basic::Collection::groups(); group++)
        {
            for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(group); i++)
            {
                const auto index = i + io::outputs::digital::basic::Collection::start_index(group);

                verify(i, database::Config::Section::BasicOutputs::ActivationId, index);
                verify(static_cast<uint32_t>(io::outputs::ControlType::MidiInNoteSingleVal),
                       database::Config::Section::BasicOutputs::ControlType,
                       index);
            }
        }

        for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(); i++)
        {
            verify(127, database::Config::Section::BasicOutputs::ActivationValue, i);
            verify(1, database::Config::Section::BasicOutputs::Channel, i);
        }
#endif

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_I2C
        for (int i = 0; i < static_cast<uint8_t>(io::i2c::display::Setting::Count); i++)
        {
            uint32_t expected = 0;

            if (i == static_cast<int>(io::i2c::display::Setting::Controller))
            {
                expected = static_cast<uint32_t>(io::i2c::display::DisplayController::Ssd1306);
            }
            else if (i == static_cast<int>(io::i2c::display::Setting::Resolution))
            {
                expected = static_cast<uint32_t>(io::i2c::display::DisplayResolution::Res128x64);
            }

            verify(expected, database::Config::Section::I2c::Display, i);
        }

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_OSC
        for (int i = 0; i < static_cast<uint8_t>(io::i2c::sensor_apds9960::Setting::Count); i++)
        {
            uint32_t expected = 0;

            if (i == static_cast<int>(io::i2c::sensor_apds9960::Setting::ProximityGain))
            {
                expected = 2;
            }
            else if (i == static_cast<int>(io::i2c::sensor_apds9960::Setting::AlsGain))
            {
                expected = 1;
            }
            else if (i == static_cast<int>(io::i2c::sensor_apds9960::Setting::ProximityUpperValue))
            {
                expected = io::i2c::sensor_apds9960::APDS9960_PROXIMITY_RAW_MAX;
            }

            verify(expected, database::Config::Section::I2c::Apds9960, i);
        }

        for (int i = 0; i < static_cast<uint8_t>(io::i2c::sensor_vl53l4cx::Setting::Count); i++)
        {
            uint32_t expected = 0;

            if (i == static_cast<int>(io::i2c::sensor_vl53l4cx::Setting::TrackingArea))
            {
                expected = static_cast<uint32_t>(io::i2c::sensor_vl53l4cx::TrackingArea::Narrow);
            }
            else if (i == static_cast<int>(io::i2c::sensor_vl53l4cx::Setting::Smoothing))
            {
                expected = static_cast<uint32_t>(io::i2c::sensor_vl53l4cx::Smoothing::Heavy);
            }
            else if (i == static_cast<int>(io::i2c::sensor_vl53l4cx::Setting::DistanceMode))
            {
                expected = static_cast<uint32_t>(io::i2c::sensor_vl53l4cx::DistanceMode::Medium);
            }
            else if (i == static_cast<int>(io::i2c::sensor_vl53l4cx::Setting::DistanceUpperValue))
            {
                expected = io::i2c::sensor_vl53l4cx::DISTANCE_MAX_MM;
            }

            verify(expected, database::Config::Section::I2c::Vl53l4cx, i);
        }

        for (int i = 0; i < static_cast<uint8_t>(io::i2c::sensor_cap1188::Setting::Count); i++)
        {
            uint32_t expected = 0;

            if (i == static_cast<int>(io::i2c::sensor_cap1188::Setting::Sensitivity))
            {
                expected = static_cast<uint32_t>(io::i2c::sensor_cap1188::Sensitivity::Medium);
            }

            verify(expected, database::Config::Section::I2c::Cap1188, i);
        }

        for (int i = 0; i < static_cast<uint8_t>(io::i2c::sensor_bno085::Setting::Count); i++)
        {
            verify(0, database::Config::Section::I2c::Bno085, i);
        }

        for (int i = 0; i < static_cast<uint8_t>(io::i2c::sensor_vl53l5cx::Setting::Count); i++)
        {
            uint32_t expected = 0;

            if (i == static_cast<int>(io::i2c::sensor_vl53l5cx::Setting::OutputRate))
            {
                expected = static_cast<uint32_t>(io::i2c::sensor_vl53l5cx::OutputRate::Normal);
            }

            verify(expected, database::Config::Section::I2c::Vl53l5cx, i);
        }
#endif
#endif

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_TOUCHSCREEN
        for (int i = 0; i < static_cast<uint8_t>(io::touchscreen::Setting::Count); i++)
        {
            verify(0, database::Config::Section::Touchscreen::Setting, i);
        }

        for (size_t i = 0; i < io::touchscreen::Collection::size(); i++)
        {
            verify(0, database::Config::Section::Touchscreen::XPos, i);
            verify(0, database::Config::Section::Touchscreen::YPos, i);
            verify(0, database::Config::Section::Touchscreen::Width, i);
            verify(0, database::Config::Section::Touchscreen::Height, i);
            verify(0, database::Config::Section::Touchscreen::OnScreen, i);
            verify(0, database::Config::Section::Touchscreen::OffScreen, i);
            verify(0, database::Config::Section::Touchscreen::PageSwitchEnabled, i);
            verify(0, database::Config::Section::Touchscreen::PageSwitchIndex, i);
        }
#endif
    }
}

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_CONFIG_INTERFACE_USB_MIDI
TEST_F(SystemTest, ForcedResendOnPresetChange)
{
    constexpr uint32_t END_WAIT_TIMEOUT_MS           = 1000;
    constexpr size_t   PRESET_CHANGE_LOOP_ITERATIONS = 5;
    size_t             start_received_cnt            = 0;
    size_t             stop_received_cnt             = 0;
    size_t             preset_change_received_cnt    = 0;

    signaling::subscribe<signaling::ForcedRefreshStart>(
        [&](const signaling::ForcedRefreshStart& event)
        {
            start_received_cnt++;
        });

    signaling::subscribe<signaling::ForcedRefreshStop>(
        [&](const signaling::ForcedRefreshStop& event)
        {
            stop_received_cnt++;
        });

    signaling::subscribe<signaling::SystemSignal>(
        [&](const signaling::SystemSignal& event)
        {
            if (event.system_event == signaling::SystemEvent::PresetChanged)
            {
                preset_change_received_cnt++;
            }
        });

    init_initialized_system();

    auto presets = supported_presets();

    if (presets < 2)
    {
        LOG_WRN("Not enough supported presets for further tests, exiting");
        return;
    }

    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(sys::Config::Section::Global::SystemSettings,
                                                           sys::Config::SystemSetting::ActivePreset,
                                                           1));

    // preset change message is published immediately
    ASSERT_EQ(1, preset_change_received_cnt);
    k_msleep(sys::PRESET_CHANGE_FORCED_REFRESH_DELAY);
    ASSERT_EQ(1, start_received_cnt);
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return stop_received_cnt == 1;
        },
        END_WAIT_TIMEOUT_MS));

    // now test rapid preset change - PRESET_CHANGE_FORCED_REFRESH_DELAY should block it

    for (size_t i = 0; i < PRESET_CHANGE_LOOP_ITERATIONS; i++)
    {
        auto new_preset = i % 2 ? 0 : 1;

        ASSERT_TRUE(_helper.database_write_to_system_via_sysex(sys::Config::Section::Global::SystemSettings,
                                                               sys::Config::SystemSetting::ActivePreset,
                                                               new_preset));
    }

    k_msleep(sys::PRESET_CHANGE_FORCED_REFRESH_DELAY);
    ASSERT_EQ(2, start_received_cnt);
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return stop_received_cnt == 2;
        },
        END_WAIT_TIMEOUT_MS));
}
#endif

TEST_F(SystemTest, ForcedResendOnNetworkIdentity)
{
    constexpr uint32_t     END_WAIT_TIMEOUT_MS = 1000;
    size_t                 start_received_cnt  = 0;
    size_t                 stop_received_cnt   = 0;
    sys::ForcedRefreshType refresh_type        = {};

    signaling::subscribe<signaling::ForcedRefreshStart>(
        [&](const signaling::ForcedRefreshStart& event)
        {
            start_received_cnt++;

            refresh_type = event.type;
        });

    signaling::subscribe<signaling::ForcedRefreshStop>(
        [&](const signaling::ForcedRefreshStop& event)
        {
            stop_received_cnt++;

            refresh_type = event.type;
        });

    init_initialized_system();

    signaling::publish(signaling::NetworkIdentitySignal("opendeck-test.local", "192.168.1.112"));

    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return start_received_cnt == 1;
        },
        sys::NETWORK_CHANGE_FORCED_REFRESH_DELAY + END_WAIT_TIMEOUT_MS));
    ASSERT_EQ(sys::ForcedRefreshType::NetworkInit, refresh_type);
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return stop_received_cnt == 1;
        },
        END_WAIT_TIMEOUT_MS));
}

TEST_F(SystemTest, NetworkIdentityWithoutAddressDoesNotForceRefresh)
{
    size_t start_received_cnt = 0;

    signaling::subscribe<signaling::ForcedRefreshStart>(
        [&](const signaling::ForcedRefreshStart& event)
        {
            if (event.type == sys::ForcedRefreshType::NetworkInit)
            {
                start_received_cnt++;
            }
        });

    init_initialized_system();

    signaling::publish(signaling::NetworkIdentitySignal("opendeck-test.local", {}));

    k_msleep(sys::NETWORK_CHANGE_FORCED_REFRESH_DELAY + 100);
    ASSERT_EQ(0, start_received_cnt);
}

TEST_F(SystemTest, ForcedResendOnOscRefreshRequest)
{
    constexpr uint32_t     END_WAIT_TIMEOUT_MS = 1000;
    size_t                 start_received_cnt  = 0;
    size_t                 stop_received_cnt   = 0;
    sys::ForcedRefreshType refresh_type        = {};

    signaling::subscribe<signaling::ForcedRefreshStart>(
        [&](const signaling::ForcedRefreshStart& event)
        {
            start_received_cnt++;

            refresh_type = event.type;
        });

    signaling::subscribe<signaling::ForcedRefreshStop>(
        [&](const signaling::ForcedRefreshStop& event)
        {
            stop_received_cnt++;

            refresh_type = event.type;
        });

    init_initialized_system();

    signaling::publish(signaling::SystemSignal{
        .system_event = signaling::SystemEvent::OscRefreshReq,
    });

    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return start_received_cnt == 1;
        },
        END_WAIT_TIMEOUT_MS));
    ASSERT_EQ(sys::ForcedRefreshType::OscRequest, refresh_type);
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return stop_received_cnt == 1;
        },
        END_WAIT_TIMEOUT_MS));
}

TEST_F(SystemTest, ProgramIndicatedOnStartup)
{
    size_t program_msg_cnt = 0;

    signaling::subscribe<signaling::InternalProgram>(
        [&](const signaling::InternalProgram& signal)
        {
            program_msg_cnt++;
        });

    init_initialized_system();
    k_msleep(sys::INITIAL_IO_RESUME_DELAY_MS);

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_CONFIG_INTERFACE_USB_MIDI
    ASSERT_EQ(16, program_msg_cnt);
#else
    ASSERT_EQ(0, program_msg_cnt);
#endif
}

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_CONFIG_INTERFACE_USB_MIDI
#ifdef CONFIG_PROJECT_TARGET_SUPPORT_STRIPS
TEST_F(SystemTest, MidiMessagesWriteOneStripFrameForAllMatchingPixels)
{
    using Section = database::Config::Section::Strips;
    using Setting = io::outputs::strips::Setting;
    using Control = io::outputs::ControlType;
    using Rgb     = std::array<uint8_t, 3>;

    if (CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH < 3)
    {
        GTEST_SKIP() << "Requires three configurable pixels";
    }

    auto& db     = _system._hwa.database();
    auto& strips = _system._hwa._builder_strips;

    ASSERT_TRUE(db.init(_database_handlers));
    ASSERT_TRUE(db.update(Section::Global, Setting::ChainLength, 3));
    ASSERT_TRUE(db.update(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::UseGlobalChannel, 1));
    ASSERT_TRUE(db.update(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::GlobalChannel, 3));

    for (size_t i = 0; i < 3; i++)
    {
        ASSERT_TRUE(db.update(Section::ActivationId, i, 7));
        ASSERT_TRUE(db.update(Section::Channel, i, 1));
        ASSERT_TRUE(db.update(Section::ControlType, i, i == 1 ? Control::LocalNoteSingleVal : Control::MidiInCcMultiVal));
    }

    ASSERT_TRUE(db.update(Section::ActivationValue, 1, 127));
    EXPECT_CALL(strips._hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(strips._hwa, write(_)).Times(2).WillRepeatedly(Return(true));
    ASSERT_TRUE(strips.instance().init());
    io::Base::resume();

    struct k_sem frame_written;

    k_sem_init(&frame_written, 0, 1);

    std::vector<Rgb> frame;

    EXPECT_CALL(strips._hwa, write(_)).Times(4).WillRepeatedly([&](std::span<uint8_t> channels)
                                                               {
                                                                   frame.clear();

                                                                   for (size_t i = 0; i + 2 < channels.size(); i += 3)
                                                                   {
                                                                       frame.push_back({ channels[i + 1], channels[i], channels[i + 2] });
                                                                   }

                                                                   std::ranges::fill(channels, 0);    // The driver may overwrite the transfer buffer.
                                                                   k_sem_give(&frame_written);

                                                                   return true;
                                                               });

    const Rgb off   = {};
    const Rgb red   = { 128, 0, 0 };
    const Rgb white = { 255, 255, 255 };

    // CC value 29 selects steady red at half brightness. Only the incoming bindings respond.
    ASSERT_TRUE(signaling::publish(signaling::UmpSignal{
        .direction = signaling::SignalDirection::In,
        .packet    = zlibs::utils::midi::midi1::control_change(0, 2, 7, 29),
    }));
    ASSERT_EQ(0, k_sem_take(&frame_written, K_MSEC(500)));
    EXPECT_EQ(frame, (std::vector<Rgb>{ red, off, red }));

    signaling::MidiIoSignal local_note = {
        .source  = signaling::IoEventSource::Switch,
        .channel = 3,
        .index   = 7,
        .value   = 127,
        .message = protocol::midi::MessageType::NoteOn,
    };

    ASSERT_TRUE(signaling::publish(local_note));
    ASSERT_EQ(0, k_sem_take(&frame_written, K_MSEC(500)));
    EXPECT_EQ(frame, (std::vector<Rgb>{ red, white, red }));
    ASSERT_EQ(sys::Config::Status::Ack, ConfigHandler.set(sys::Config::Block::Strips, static_cast<uint8_t>(sys::Config::Section::Strips::Global), static_cast<size_t>(Setting::ChainLength), 2));
    ASSERT_EQ(0, k_sem_take(&frame_written, K_MSEC(500)));
    EXPECT_EQ(frame, std::vector<Rgb>(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, off));

    local_note.message = protocol::midi::MessageType::NoteOff;
    local_note.value   = 0;

    ASSERT_TRUE(signaling::publish(local_note));
    ASSERT_EQ(0, k_sem_take(&frame_written, K_MSEC(500)));
    EXPECT_EQ(frame, (std::vector<Rgb>{ off, off }));
}

namespace
{
    class StripFrameTest : public SystemTest
    {
        protected:
        using Section = database::Config::Section::Strips;
        using Setting = io::outputs::strips::Setting;
        using Control = io::outputs::ControlType;
        using Rgb     = std::array<uint8_t, 3>;
        using Frame   = std::vector<Rgb>;

        void SetUp() override
        {
            SystemTest::SetUp();

            if (CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH < 2)
            {
                GTEST_SKIP() << "Requires two configurable pixels";
            }

            ASSERT_TRUE(db.init(_database_handlers));
            ASSERT_TRUE(db.update(Section::Global, Setting::ChainLength, 2));
            EXPECT_CALL(strips._hwa, init()).WillOnce(Return(true));
            EXPECT_CALL(strips._hwa, write(_)).WillRepeatedly([this](std::span<uint8_t> channels)
                                                              {
                                                                  auto& frame = frames.emplace_back();

                                                                  for (size_t i = 0; i + 2 < channels.size(); i += 3)
                                                                  {
                                                                      frame.push_back({ channels[i + 1], channels[i], channels[i + 2] });
                                                                  }

                                                                  return true;
                                                              });
            io::Base::resume();
        }

        void TearDown() override
        {
            MidiProgram.set_offset(previous_offset);
            ASSERT_TRUE(zlibs::utils::signaling::drain());
            SystemTest::TearDown();
        }

        void send(const midi_ump& packet, size_t count = 1)
        {
            for (size_t i = 0; i < count; i++)
            {
                ASSERT_TRUE(signaling::publish(signaling::UmpSignal{ .direction = signaling::SignalDirection::In, .packet = packet }));
            }

            ASSERT_TRUE(zlibs::utils::signaling::drain());
        }

        static constexpr Rgb          off    = {};
        static constexpr Rgb          white  = { 255, 255, 255 };
        database::Admin&              db     = _system._hwa.database();
        io::outputs::strips::Builder& strips = _system._hwa._builder_strips;
        std::vector<Frame>            frames;
        const uint8_t                 previous_offset = MidiProgram.offset();
    };
}    // namespace

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_OSC
TEST_F(StripFrameTest, RefreshReportsActivePixelsAtVisibleBrightnessWithoutWritingAFrame)
{
    using namespace zlibs::utils::midi::midi1;
    ASSERT_TRUE(db.update(Section::Global, Setting::PulseWithMidiClock, 1));
    ASSERT_TRUE(db.update(Section::ControlType, 0, Control::MidiInCcMultiVal));
    ASSERT_TRUE(db.update(Section::Channel, 0, 1));
    ASSERT_TRUE(db.update(Section::ActivationId, 0, 7));
    ASSERT_TRUE(strips.instance().init());
    ASSERT_EQ(strips.instance().refreshable_components(), 2U);
    send(control_change(0, 0, 7, 105));
    send(timing_clock(0), 12);
    ASSERT_TRUE(signaling::publish(signaling::OscStripSignal{ .index = 1, .red = 123, .green = 124, .blue = 125, .brightness = 50 }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());

    std::vector<signaling::OscStripSignal> feedback;

    signaling::subscribe<signaling::OscStripSignal>(
        [&](const signaling::OscStripSignal& signal)
        {
            feedback.push_back(signal);
        });
    frames.clear();
    strips.instance().force_refresh(0, 1);
    strips.instance().force_refresh(1, CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH);
    strips.instance().force_refresh(2, 1);
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    ASSERT_EQ(feedback.size(), 2U);
    EXPECT_EQ(feedback[0].index, 0U);
    EXPECT_EQ(feedback[0].direction, signaling::SignalDirection::Out);
    EXPECT_EQ((Rgb{ feedback[0].red, feedback[0].green, feedback[0].blue }), (Rgb{ 0, 255, 255 }));
    EXPECT_EQ(feedback[0].brightness, 0);
    EXPECT_EQ(feedback[1].index, 1U);
    EXPECT_EQ(feedback[1].direction, signaling::SignalDirection::Out);
    EXPECT_EQ((Rgb{ feedback[1].red, feedback[1].green, feedback[1].blue }), (Rgb{ 123, 124, 125 }));
    EXPECT_EQ(feedback[1].brightness, 50);
    EXPECT_TRUE(frames.empty());
}
#endif

TEST_F(StripFrameTest, PixelFormatRedrawsTheCurrentColorsInWireOrder)
{
    using Format = io::outputs::strips::PixelFormat;
    ASSERT_TRUE(db.update(Section::ControlType, 1, Control::Static));
    ASSERT_TRUE(strips.instance().init());
    ASSERT_TRUE(signaling::publish(signaling::OscStripSignal{ .index = 0, .red = 100, .green = 60, .blue = 20, .brightness = 50 }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());

    auto check_format = [&](Format format, const std::vector<uint8_t>& expected)
    {
        EXPECT_CALL(strips._hwa, write(_)).WillOnce([&](std::span<uint8_t> channels)
                                                    {
                                                        EXPECT_THAT(channels, ::testing::ElementsAreArray(expected));

                                                        return true;
                                                    })
            .RetiresOnSaturation();
        EXPECT_EQ(sys::Config::Status::Ack, ConfigHandler.set(sys::Config::Block::Strips, static_cast<uint8_t>(sys::Config::Section::Strips::Global), static_cast<size_t>(Setting::PixelFormat), static_cast<uint16_t>(format)));
    };

    EXPECT_CALL(strips._hwa, write(_)).WillOnce(Return(false)).RetiresOnSaturation();
    EXPECT_EQ(sys::Config::Status::ErrorWrite, ConfigHandler.set(sys::Config::Block::Strips, static_cast<uint8_t>(sys::Config::Section::Strips::Global), static_cast<size_t>(Setting::PixelFormat), static_cast<uint16_t>(Format::Wrgb)));
    EXPECT_EQ(db.read(Section::Global, Setting::PixelFormat), static_cast<uint16_t>(Format::Grb));

    // Pixel 0 is (50, 30, 10) after brightness scaling. Pixel 1 is full white.
    check_format(Format::Rgb, { 50, 30, 10, 255, 255, 255 });
    check_format(Format::Grbw, { 20, 40, 0, 10, 0, 0, 0, 255 });
    check_format(Format::Rgbw, { 40, 20, 0, 10, 0, 0, 0, 255 });
    check_format(Format::Wrgb, { 10, 40, 20, 0, 255, 0, 0, 0 });
    check_format(Format::Grb, { 30, 50, 10, 255, 255, 255 });
}

TEST_F(StripFrameTest, PresetFormatAppliesToTheStartupClearAndTheFirstFrame)
{
    using Format = io::outputs::strips::PixelFormat;
    ASSERT_TRUE(db.update(Section::Global, Setting::PixelFormat, Format::Wrgb));
    ASSERT_TRUE(db.update(Section::ControlType, 0, Control::Static));

    std::vector<std::vector<uint8_t>> writes;

    EXPECT_CALL(strips._hwa, write(_)).WillRepeatedly([&](std::span<uint8_t> channels)
                                                      {
                                                          writes.emplace_back(channels.begin(), channels.end());

                                                          return true;
                                                      });
    ASSERT_TRUE(strips.instance().init());

    const std::vector<uint8_t> rgbw_white_off = { 255, 0, 0, 0, 0, 0, 0, 0 };

    EXPECT_THAT(writes, ::testing::ElementsAre(std::vector<uint8_t>(4 * CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, 0), rgbw_white_off));

    writes.clear();
    ASSERT_TRUE(db.update(Section::Global, Setting::PixelFormat, Format::Rgb));
    ASSERT_TRUE(signaling::publish(signaling::SystemSignal{ .system_event = signaling::SystemEvent::PresetChanged, .value = db.current_preset() }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());

    const std::vector<uint8_t> rgb_white_off = { 255, 255, 255, 0, 0, 0 };

    EXPECT_THAT(writes, ::testing::ElementsAre(std::vector<uint8_t>(3 * CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, 0), rgb_white_off));
}

TEST_F(StripFrameTest, FailedStartupClearRetriesTheFullStrip)
{
    EXPECT_CALL(strips._hwa, write(_)).WillOnce(Return(false)).RetiresOnSaturation();
    EXPECT_FALSE(strips.instance().init());
    EXPECT_THAT(frames, ::testing::ElementsAre(Frame(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, off)));
}

TEST_F(StripFrameTest, ExtendingChainTurnsOffExistingAndNewPixels)
{
    ASSERT_TRUE(db.update(Section::Global, Setting::ChainLength, 1));
    ASSERT_TRUE(db.update(Section::ControlType, 0, Control::Static));
    ASSERT_TRUE(db.update(Section::ControlType, 1, Control::Static));
    ASSERT_TRUE(strips.instance().init());
    ASSERT_THAT(frames, ::testing::ElementsAre(Frame(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, off), Frame{ white }));

    frames.clear();
    ASSERT_EQ(sys::Config::Status::Ack, ConfigHandler.set(sys::Config::Block::Strips, static_cast<uint8_t>(sys::Config::Section::Strips::Global), static_cast<size_t>(Setting::ChainLength), 2));
    EXPECT_THAT(frames, ::testing::ElementsAre(Frame(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, off)));
}

TEST_F(StripFrameTest, RetryingFailedResizeClearsTheBoardMaximumOnce)
{
    ASSERT_TRUE(strips.instance().init());
    frames.clear();

    auto set_length = [&](uint16_t length)
    {
        return ConfigHandler.set(sys::Config::Block::Strips, static_cast<uint8_t>(sys::Config::Section::Strips::Global), static_cast<size_t>(Setting::ChainLength), length);
    };

    EXPECT_CALL(strips._hwa, write(_)).WillOnce(Return(false)).RetiresOnSaturation();
    EXPECT_EQ(sys::Config::Status::ErrorWrite, set_length(1));
    EXPECT_EQ(2, db.read(Section::Global, Setting::ChainLength));
    ASSERT_EQ(sys::Config::Status::Ack, set_length(1));
    ASSERT_EQ(sys::Config::Status::Ack, set_length(1));
    EXPECT_THAT(frames, ::testing::ElementsAre(Frame(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, off)));
}

TEST_F(StripFrameTest, PulseUpdatesOneFramePerEdgeAndRestoresStoredColor)
{
    using namespace zlibs::utils::midi::midi1;
    ASSERT_TRUE(db.update(Section::Global, Setting::PulseWithMidiClock, 1));

    for (size_t i = 0; i < 2; i++)
    {
        ASSERT_TRUE(db.update(Section::ControlType, i, Control::MidiInCcMultiVal));
        ASSERT_TRUE(db.update(Section::Channel, i, 1));
        ASSERT_TRUE(db.update(Section::ActivationId, i, 7));
    }

    ASSERT_TRUE(strips.instance().init());
    frames.clear();

    const Frame lit(2, Rgb{ 0, 128, 128 });    // CC 105 selects half-bright cyan and a 12-tick pulse.
    const Frame dark(2, off);

    send(control_change(0, 0, 7, 105));
    send(timing_clock(0), 11);
    EXPECT_THAT(frames, ::testing::ElementsAre(lit));
    send(timing_clock(0));
    send(start(0));
    send(timing_clock(0), 12);
    EXPECT_THAT(frames, ::testing::ElementsAre(lit, dark, lit, dark));
    ASSERT_EQ(sys::Config::Status::Ack, ConfigHandler.set(sys::Config::Block::Strips, static_cast<uint8_t>(sys::Config::Section::Strips::Global), static_cast<size_t>(Setting::PulseWithMidiClock), 0));
    send(timing_clock(0), 24);
    EXPECT_THAT(frames, ::testing::ElementsAre(lit, dark, lit, dark, lit));
}

TEST_F(StripFrameTest, ProgramAndPresetIndicatorsUseTheConfiguredOffset)
{
    using namespace zlibs::utils::midi::midi1;
    MidiProgram.set_offset(1);
    ASSERT_TRUE(db.update(Section::Global, Setting::UseMidiProgramOffset, 1));
    ASSERT_TRUE(db.update(Section::ControlType, 0, Control::Preset));
    ASSERT_TRUE(db.update(Section::ControlType, 1, Control::PcSingleVal));
    ASSERT_TRUE(db.update(Section::ActivationId, 0, 127));
    ASSERT_TRUE(db.update(Section::ActivationId, 1, 127));
    ASSERT_TRUE(db.update(Section::Channel, 1, 3));
    ASSERT_TRUE(strips.instance().init());
    ASSERT_THAT(frames, ::testing::ElementsAre(Frame(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, off), Frame({ white, off })));
    frames.clear();
    send(program_change(0, 1, 0));
    EXPECT_TRUE(frames.empty());
    send(program_change(0, 2, 0));
    ASSERT_TRUE(signaling::publish(signaling::InternalProgram{ .channel = 3, .index = 1 }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    EXPECT_THAT(frames, ::testing::ElementsAre(Frame({ white, white }), Frame({ white, off })));
}

TEST_F(StripFrameTest, StartupAnimationFinishesOnPresetAndStaticIndicators)
{
    ASSERT_TRUE(db.update(Section::ControlType, 0, Control::Static));
    ASSERT_TRUE(db.update(Section::ControlType, 1, Control::Preset));
    ASSERT_TRUE(db.update(Section::ActivationId, 1, 0));
    ASSERT_TRUE(db.update(Section::Global, Setting::UseStartupAnimation, 1));
    ASSERT_TRUE(strips.instance().init());
    EXPECT_THAT(frames, ::testing::ElementsAre(Frame(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, off), Frame(2, Rgb{ 64, 0, 0 }), Frame(2, Rgb{ 0, 64, 0 }), Frame(2, Rgb{ 0, 0, 64 }), Frame(2, white)));
    ASSERT_TRUE(db.update(Section::ActivationId, 1, 1));
    frames.clear();
    ASSERT_TRUE(signaling::publish(signaling::SystemSignal{ .system_event = signaling::SystemEvent::PresetChanged, .value = db.current_preset() }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    EXPECT_THAT(frames, ::testing::ElementsAre(Frame({ white, off })));
}

TEST_F(SystemTest, StripTestColorWritesAndReadsTheLivePaletteViaSysEx)
{
    using Section = sys::Config::Section::Strips;

    auto& hwa = _system._hwa._builder_strips._hwa;

    ON_CALL(hwa, init()).WillByDefault(Return(true));
    ON_CALL(hwa, write(_)).WillByDefault(Return(true));
    init_initialized_system();
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(Section::Global, io::outputs::strips::Setting::ChainLength, 1));

    constexpr std::array<std::array<uint8_t, 3>, 8> rgb = { {
        { 0, 0, 0 },
        { 255, 0, 0 },
        { 0, 255, 0 },
        { 255, 255, 0 },
        { 0, 0, 255 },
        { 255, 0, 255 },
        { 0, 255, 255 },
        { 255, 255, 255 },
    } };

    for (size_t color = 0; color < rgb.size(); color++)
    {
        EXPECT_CALL(hwa, write(_)).WillOnce([&](std::span<uint8_t> channels)
                                            {
                                                EXPECT_THAT(channels, ::testing::ElementsAre(rgb[color][1], rgb[color][0], rgb[color][2]));

                                                return true;
                                            });
        ASSERT_TRUE(_helper.database_write_to_system_via_sysex(Section::TestColor, 0, color));
        EXPECT_EQ(color, _helper.database_read_from_system_via_sysex(Section::TestColor, 0));
    }

    EXPECT_FALSE(_helper.database_write_to_system_via_sysex(Section::TestColor, 0, rgb.size()));
    EXPECT_FALSE(_helper.database_write_to_system_via_sysex(Section::TestColor, 1, 2));
    EXPECT_CALL(hwa, write(_)).WillOnce(Return(false));
    EXPECT_FALSE(_helper.database_write_to_system_via_sysex(Section::TestColor, 0, 1));
    EXPECT_EQ(7, _helper.database_read_from_system_via_sysex(Section::TestColor, 0));
    EXPECT_CALL(hwa, write(_)).WillOnce(Return(true));
    ASSERT_TRUE(signaling::publish(signaling::OscStripSignal{ .index = 0, .red = 123, .green = 124, .blue = 125, .brightness = 50 }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    EXPECT_EQ(static_cast<uint16_t>(io::outputs::MidiColor::Custom), _helper.database_read_from_system_via_sysex(Section::TestColor, 0));
}

TEST_F(SystemTest, StripSettingsAndReportedLengthFollowThePreset)
{
    using Section = sys::Config::Section::Strips;
    using Setting = io::outputs::strips::Setting;
    init_initialized_system();

    auto check_length = [&](uint16_t expected)
    {
        ASSERT_EQ(expected, _helper.database_read_from_system_via_sysex(Section::Global, Setting::ChainLength));
        EXPECT_EQ(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, _helper.database_read_from_system_via_sysex(Section::Global, Setting::MaxChainLength));

        const auto response = _helper.send_raw_sysex_to_stub({ 0xF0, 0x00, 0x53, 0x43, 0x00, 0x00, SYSEX_CR_MAX_COMPONENTS, 0xF7 });

        ASSERT_EQ(20, response.size());    // Seven header bytes, six 14-bit counts and the terminator.
        EXPECT_EQ(expected, util::Conversion::Merge14Bit(response[17], response[18]).value());
    };

    check_length(CONFIG_PROJECT_TARGET_STRIP_DEFAULT_LENGTH);
    EXPECT_EQ(0, _helper.database_read_from_system_via_sysex(Section::Global, Setting::PixelFormat));
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(Section::Global, Setting::PixelFormat, 3));
    EXPECT_FALSE(_helper.database_write_to_system_via_sysex(Section::Global, Setting::PixelFormat, 5));
    EXPECT_EQ(3, _helper.database_read_from_system_via_sysex(Section::Global, Setting::PixelFormat));
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(Section::Global, Setting::ChainLength, CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH));
    EXPECT_FALSE(_helper.database_write_to_system_via_sysex(Section::Global, Setting::ChainLength, 0));
    EXPECT_FALSE(_helper.database_write_to_system_via_sysex(Section::Global, Setting::ChainLength, CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH + 1));
    check_length(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH);

    for (auto setting : { Setting::PulseWithMidiClock, Setting::UseStartupAnimation, Setting::UseMidiProgramOffset })
    {
        ASSERT_TRUE(_helper.database_write_to_system_via_sysex(Section::Global, setting, 1));
        EXPECT_FALSE(_helper.database_write_to_system_via_sysex(Section::Global, setting, 2));
        EXPECT_EQ(1, _helper.database_read_from_system_via_sysex(Section::Global, setting));
    }

    auto& db = _system._hwa.database();

    if (db.supported_presets() > 1)
    {
        ASSERT_TRUE(db.set_preset(1));
        EXPECT_EQ(0, _helper.database_read_from_system_via_sysex(Section::Global, Setting::PixelFormat));
        check_length(CONFIG_PROJECT_TARGET_STRIP_DEFAULT_LENGTH);
        EXPECT_EQ(0, _helper.database_read_from_system_via_sysex(Section::Global, Setting::PulseWithMidiClock));
        ASSERT_TRUE(db.set_preset(0));
        EXPECT_EQ(3, _helper.database_read_from_system_via_sysex(Section::Global, Setting::PixelFormat));
        check_length(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH);
    }
}

TEST_F(SystemTest, StripBulkMappingsCoverCapacityWithOneActivePixel)
{
    using Section = sys::Config::Section::Strips;
    using namespace zlibs::utils::sysex_conf;
    init_initialized_system();
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(Section::Global, io::outputs::strips::Setting::ChainLength, 1));
    EXPECT_FALSE(_helper.database_write_to_system_via_sysex(Section::Global, io::outputs::strips::Setting::MaxChainLength, 1));
    EXPECT_EQ(CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH, _helper.database_read_from_system_via_sysex(Section::Global, io::outputs::strips::Setting::MaxChainLength));

    constexpr size_t last_pixel = CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH - 1;
    constexpr size_t last_part  = last_pixel / PARAMS_PER_MESSAGE;
    constexpr size_t part_size  = last_pixel % PARAMS_PER_MESSAGE + 1;

    EXPECT_EQ(last_pixel % 128, _helper.database_read_from_system_via_sysex(Section::ActivationId, last_pixel));
    EXPECT_EQ(127, _helper.database_read_from_system_via_sysex(Section::ActivationValue, last_pixel));
    EXPECT_EQ(static_cast<uint16_t>(io::outputs::ControlType::MidiInNoteMultiVal),
              _helper.database_read_from_system_via_sysex(Section::ControlType, last_pixel));

    auto get                                        = _helper.generate_sysex_get_req(Section::Channel, 0);
    get[static_cast<size_t>(ByteOrder::PartByte)]   = last_part;
    get[static_cast<size_t>(ByteOrder::AmountByte)] = static_cast<uint8_t>(Amount::All);

    auto set                                      = get;
    set[static_cast<size_t>(ByteOrder::WishByte)] = static_cast<uint8_t>(Wish::Set);

    set.resize(static_cast<size_t>(ByteOrder::IndexByte));

    for (size_t i = 0; i < part_size; ++i)
    {
        set.push_back(0);
        set.push_back(17);
    }

    set.push_back(0xF7);
    ASSERT_EQ(sys::Config::Status::Ack, _helper.send_raw_sysex_to_stub(set).at(static_cast<size_t>(ByteOrder::StatusByte)));

    const auto response = _helper.send_raw_sysex_to_stub(get);

    ASSERT_EQ(get.size() + part_size * BYTES_PER_VALUE, response.size());
    EXPECT_EQ(sys::Config::Status::Ack, response.at(static_cast<size_t>(ByteOrder::StatusByte)));
    EXPECT_EQ(17, _helper.database_read_from_system_via_sysex(Section::Channel, last_pixel));
    EXPECT_FALSE(_helper.database_write_to_system_via_sysex(Section::Channel, last_pixel + 1, 1));
}
#else
TEST_F(SystemTest, StripBlockHasZeroPixelsOnTargetWithoutStrips)
{
    init_initialized_system();

    const auto counts = _helper.send_raw_sysex_to_stub({ 0xF0, 0x00, 0x53, 0x43, 0x00, 0x00, SYSEX_CR_MAX_COMPONENTS, 0xF7 });

    ASSERT_EQ(20, counts.size());
    EXPECT_EQ(0, util::Conversion::Merge14Bit(counts[17], counts[18]).value());

    const auto global_request  = _helper.generate_sysex_get_req(sys::Config::Section::Strips::Global, io::outputs::strips::Setting::ChainLength);
    const auto global_response = _helper.send_raw_sysex_to_stub(global_request);

    EXPECT_EQ(sys::Config::Status::ErrorNotSupported, global_response.at(static_cast<size_t>(zlibs::utils::sysex_conf::ByteOrder::StatusByte)));

    auto       request  = _helper.generate_sysex_get_req(sys::Config::Section::Strips::Channel, 0);
    const auto response = _helper.send_raw_sysex_to_stub(request);

    ASSERT_EQ(sys::Config::Status::ErrorIndex, response.at(static_cast<size_t>(zlibs::utils::sysex_conf::ByteOrder::StatusByte)));
}
#endif

TEST_F(SystemTest, MicrophoneSettingsViaSysEx)
{
    init_initialized_system();

    constexpr auto SECTION = sys::Config::Section::Microphone::Setting;
    constexpr auto SETTING = io::microphone::Setting::Release;

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_MICROPHONE
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(SECTION, SETTING, 5000));
    EXPECT_EQ(5000, _helper.database_read_from_system_via_sysex(SECTION, SETTING));
    EXPECT_FALSE(_helper.database_write_to_system_via_sysex(SECTION, SETTING, 5001));
    EXPECT_EQ(5000, _helper.database_read_from_system_via_sysex(SECTION, SETTING));

    constexpr auto GATE     = io::microphone::Setting::NoiseGateLevel;
    constexpr auto INTERVAL = io::microphone::Setting::ReportInterval;

    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(SECTION, GATE, io::microphone::LEVEL_MAX));
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(SECTION, INTERVAL, io::microphone::MAX_REPORT_INTERVAL_MS));
    EXPECT_EQ(io::microphone::LEVEL_MAX, _helper.database_read_from_system_via_sysex(SECTION, GATE));
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(SECTION, GATE, 0));
    EXPECT_EQ(0, _helper.database_read_from_system_via_sysex(SECTION, GATE));
    EXPECT_EQ(io::microphone::MAX_REPORT_INTERVAL_MS, _helper.database_read_from_system_via_sysex(SECTION, INTERVAL));
#else
    const auto request  = _helper.generate_sysex_get_req(SECTION, SETTING);
    const auto response = _helper.send_raw_sysex_to_stub(request);

    EXPECT_EQ(sys::Config::Status::ErrorNotSupported, response.at(static_cast<size_t>(zlibs::utils::sysex_conf::ByteOrder::StatusByte)));
#endif
}

TEST_F(SystemTest, MaxComponentsReportsSwitchesAndOptionalEncoderPairs)
{
    init_initialized_system();

    const auto counts = _helper.send_raw_sysex_to_stub({ 0xF0, 0x00, 0x53, 0x43, 0x00, 0x00, SYSEX_CR_MAX_COMPONENTS, 0xF7 });

    ASSERT_EQ(20, counts.size());
    EXPECT_EQ(io::inputs::digital::basic::Collection::size(), util::Conversion::Merge14Bit(counts[7], counts[8]).value());

    const auto expected = IS_ENABLED(CONFIG_PROJECT_TARGET_SUPPORT_ENCODERS) ? CONFIG_PROJECT_TARGET_SWITCH_LOGICAL_COUNT / 2 : 0;

    EXPECT_EQ(expected, util::Conversion::Merge14Bit(counts[9], counts[10]).value());
}

TEST_F(SystemTest, SerialNumberCustomRequestReturnsHwaSerial)
{
    init_initialized_system();

    const auto response = _helper.send_raw_sysex_to_stub(std::vector<uint8_t>({ 0xF0,
                                                                                0x00,
                                                                                0x53,
                                                                                0x43,
                                                                                0x00,
                                                                                0x00,
                                                                                SYSEX_CR_SERIAL_NUM,
                                                                                0xF7 }));

    ASSERT_EQ(7 + (_system._hwa.serial.size() * 2) + 1, response.size());
    ASSERT_EQ(0xF0, response.at(0));
    ASSERT_EQ(0x00, response.at(1));
    ASSERT_EQ(0x53, response.at(2));
    ASSERT_EQ(0x43, response.at(3));
    ASSERT_EQ(static_cast<uint8_t>(zlibs::utils::sysex_conf::Status::Ack), response.at(4));
    ASSERT_EQ(0x00, response.at(5));
    ASSERT_EQ(SYSEX_CR_SERIAL_NUM, response.at(6));
    ASSERT_EQ(0xF7, response.back());

    for (size_t i = 0; i < _system._hwa.serial.size(); i++)
    {
        const auto response_index = 7 + (i * 2);

        EXPECT_EQ(0, response.at(response_index));
        EXPECT_EQ(_system._hwa.serial.at(i), response.at(response_index + 1));
    }
}

TEST_F(SystemTest, ConfigurationWritesRequireUnlockToken)
{
    ASSERT_TRUE(_system._hwa.database().init(_database_handlers));
    ASSERT_TRUE(_system._instance.init());
    handshake();
    ASSERT_FALSE(_helper.database_write_to_system_via_sysex(sys::Config::Section::Global::SystemSettings,
                                                            sys::Config::SystemSetting::DisableForcedRefreshAfterPresetChange,
                                                            1));
    unlock_config();
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(sys::Config::Section::Global::SystemSettings,
                                                           sys::Config::SystemSetting::DisableForcedRefreshAfterPresetChange,
                                                           1));
}

TEST_F(SystemTest, ConfigurationSessionTimesOutAfterInactivity)
{
    std::atomic_size_t opened_cnt = 0;
    std::atomic_size_t closed_cnt = 0;

    signaling::subscribe<signaling::SystemSignal>(
        [&](const signaling::SystemSignal& event)
        {
            switch (event.system_event)
            {
            case signaling::SystemEvent::ConfigurationSessionOpened:
            {
                opened_cnt++;
            }
            break;

            case signaling::SystemEvent::ConfigurationSessionClosed:
            {
                closed_cnt++;
            }
            break;

            default:
                break;
            }
        });

    init_initialized_system();
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return opened_cnt.load() == 1;
        }));
    ASSERT_EQ(0, closed_cnt.load());
    k_msleep(sys::SYSEX_CONFIGURATION_TIMEOUT_MS / 2);
    handshake();
    k_msleep((sys::SYSEX_CONFIGURATION_TIMEOUT_MS / 2) + 100);
    ASSERT_EQ(0, closed_cnt.load());
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return closed_cnt.load() == 1;
        },
        sys::SYSEX_CONFIGURATION_TIMEOUT_MS));

    auto response = _helper.send_raw_sysex_to_stub(_helper.generate_sysex_get_req(sys::Config::Section::Global::SystemSettings,
                                                                                  sys::Config::SystemSetting::ActivePreset));

    ASSERT_FALSE(response.empty());
    ASSERT_EQ(static_cast<uint8_t>(zlibs::utils::sysex_conf::Status::ErrorConnection), response.at(4));
}
#endif

TEST_F(SystemTest, PublishesTrafficOnlyWhenIndicatorsAreSupported)
{
    size_t received = 0;

    signaling::subscribe<signaling::TrafficSignal>(
        [&](const signaling::TrafficSignal& signal)
        {
            EXPECT_EQ(signaling::TrafficTransport::Network, signal.transport);
            EXPECT_EQ(signaling::SignalDirection::Out, signal.direction);
            ++received;
        });

    io::indicators::notify_traffic(signaling::TrafficTransport::Network, signaling::SignalDirection::Out);
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    EXPECT_EQ(IS_ENABLED(CONFIG_PROJECT_TARGET_SUPPORT_TRAFFIC_INDICATORS) ? 1U : 0U, received);
}

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_TRAFFIC_INDICATORS
TEST_F(SystemTest, IndicatorsInvertWhileConfigurationSessionIsOpen)
{
    common::io::indicators::HwaTest hwa;
    io::indicators::Indicators      indicators(hwa);

    ASSERT_TRUE(indicators.init());
    ASSERT_FALSE(hwa.is_on(common::io::indicators::Type::UsbIn));
    ASSERT_FALSE(hwa.is_on(common::io::indicators::Type::UsbOut));

    signaling::SystemSignal open_signal = {};
    open_signal.system_event            = signaling::SystemEvent::ConfigurationSessionOpened;

    signaling::publish(open_signal);

    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return hwa.is_on(common::io::indicators::Type::UsbIn) &&
                   hwa.is_on(common::io::indicators::Type::UsbOut);
        }));

    signaling::TrafficSignal traffic_signal = {};
    traffic_signal.transport                = signaling::TrafficTransport::Usb;
    traffic_signal.direction                = signaling::SignalDirection::In;

    signaling::publish(traffic_signal);

    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return !hwa.is_on(common::io::indicators::Type::UsbIn);
        }));
    k_msleep(io::indicators::TRAFFIC_INDICATOR_TIMEOUT_MS + 20);
    ASSERT_TRUE(hwa.is_on(common::io::indicators::Type::UsbIn));

    signaling::SystemSignal close_signal = {};
    close_signal.system_event            = signaling::SystemEvent::ConfigurationSessionClosed;

    signaling::publish(close_signal);

    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return !hwa.is_on(common::io::indicators::Type::UsbIn) &&
                   !hwa.is_on(common::io::indicators::Type::UsbOut);
        }));
}
#endif

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_CONFIG_INTERFACE_USB_MIDI
TEST_F(SystemTest, ConfigurationSessionTimeoutDoesNotCloseBackup)
{
    bool   backup_active             = false;
    bool   closed_during_backup      = false;
    size_t backup_start_received_cnt = 0;
    size_t backup_end_received_cnt   = 0;

    signaling::subscribe<signaling::SystemSignal>(
        [&](const signaling::SystemSignal& event)
        {
            switch (event.system_event)
            {
            case signaling::SystemEvent::BackupStart:
            {
                backup_active = true;
                backup_start_received_cnt++;
            }
            break;

            case signaling::SystemEvent::BackupEnd:
            {
                backup_active = false;
                backup_end_received_cnt++;
            }
            break;

            case signaling::SystemEvent::ConfigurationSessionClosed:
            {
                if (backup_active)
                {
                    closed_during_backup = true;
                }
            }
            break;

            default:
                break;
            }
        });

    init_initialized_system();

    auto response = _helper.send_raw_sysex_to_stub(std::vector<uint8_t>({ 0xF0,
                                                                          0x00,
                                                                          0x53,
                                                                          0x43,
                                                                          0x00,
                                                                          0x00,
                                                                          SYSEX_CR_FULL_BACKUP,
                                                                          0xF7 }));

    ASSERT_FALSE(response.empty());
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return backup_start_received_cnt == 1;
        }));
    k_msleep(sys::SYSEX_CONFIGURATION_TIMEOUT_MS + 100);
    ASSERT_FALSE(closed_during_backup);
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return backup_end_received_cnt == 1;
        },
        10000));
    ASSERT_FALSE(closed_during_backup);
}
#endif

TEST_F(SystemTest, WebSocketsDisconnectClosesConfigurationSession)
{
    std::atomic_size_t opened_cnt = 0;
    std::atomic_size_t closed_cnt = 0;

    signaling::subscribe<signaling::SystemSignal>(
        [&](const signaling::SystemSignal& event)
        {
            switch (event.system_event)
            {
            case signaling::SystemEvent::ConfigurationSessionOpened:
            {
                opened_cnt++;
            }
            break;

            case signaling::SystemEvent::ConfigurationSessionClosed:
            {
                closed_cnt++;
            }
            break;

            default:
                break;
            }
        });

    ASSERT_TRUE(_system._hwa.database().init(_database_handlers));
    ASSERT_TRUE(_system._instance.init());
    ASSERT_TRUE(signaling::publish(signaling::ConfigRequestSignal(signaling::ConfigTransport::WebSockets, handshake_req, 1)));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return opened_cnt.load() == 1;
        }));
    ASSERT_TRUE(signaling::publish(signaling::ConfigDisconnectSignal{
        .transport  = signaling::ConfigTransport::WebSockets,
        .session_id = 1,
    }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return closed_cnt.load() == 1;
        }));
}

TEST_F(SystemTest, StaleWebSocketsDisconnectDoesNotCloseNewerConfigurationSession)
{
    std::atomic_size_t opened_cnt = 0;
    std::atomic_size_t closed_cnt = 0;

    signaling::subscribe<signaling::SystemSignal>(
        [&](const signaling::SystemSignal& event)
        {
            switch (event.system_event)
            {
            case signaling::SystemEvent::ConfigurationSessionOpened:
            {
                opened_cnt++;
            }
            break;

            case signaling::SystemEvent::ConfigurationSessionClosed:
            {
                closed_cnt++;
            }
            break;

            default:
                break;
            }
        });

    ASSERT_TRUE(_system._hwa.database().init(_database_handlers));
    ASSERT_TRUE(_system._instance.init());
    ASSERT_TRUE(signaling::publish(signaling::ConfigRequestSignal(signaling::ConfigTransport::WebSockets, handshake_req, 1)));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return opened_cnt.load() == 1;
        }));
    ASSERT_TRUE(signaling::publish(signaling::ConfigRequestSignal(signaling::ConfigTransport::WebSockets, handshake_req, 2)));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    ASSERT_TRUE(signaling::publish(signaling::ConfigDisconnectSignal{
        .transport  = signaling::ConfigTransport::WebSockets,
        .session_id = 1,
    }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    EXPECT_EQ(closed_cnt.load(), 0U);
    ASSERT_TRUE(signaling::publish(signaling::ConfigDisconnectSignal{
        .transport  = signaling::ConfigTransport::WebSockets,
        .session_id = 2,
    }));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return closed_cnt.load() == 1;
        }));
}

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_CONFIG_INTERFACE_USB_MIDI
TEST_F(SystemTest, FactoryResetRequestIsDeferred)
{
    size_t factory_reset_start_cnt = 0;

    signaling::subscribe<signaling::SystemSignal>(
        [&](const signaling::SystemSignal& event)
        {
            if (event.system_event == signaling::SystemEvent::FactoryResetStart)
            {
                factory_reset_start_cnt++;
            }
        });

    init_initialized_system();

    auto response = _helper.send_raw_sysex_to_stub(std::vector<uint8_t>({ 0xF0,
                                                                          0x00,
                                                                          0x53,
                                                                          0x43,
                                                                          0x00,
                                                                          0x00,
                                                                          SYSEX_CR_FACTORY_RESET,
                                                                          0xF7 }));

    ASSERT_FALSE(response.empty());
    ASSERT_EQ(0, factory_reset_start_cnt);
    k_msleep(sys::FACTORY_RESET_DELAY_MS / 2);
    ASSERT_EQ(0, factory_reset_start_cnt);
    ASSERT_TRUE(tests::wait_until(
        [&]()
        {
            return factory_reset_start_cnt == 1;
        },
        sys::FACTORY_RESET_DELAY_MS));
}
#endif

#if defined(CONFIG_PROJECT_TARGET_SUPPORT_DIN_MIDI) && defined(CONFIG_PROJECT_TARGET_SUPPORT_USB_MIDI)
TEST_F(SystemTest, UsbThruDin)
{
    init_initialized_system();

    // enable both din midi and usb to din thru

    EXPECT_CALL(_system._hwa._builder_midi._hwaSerial, init())
        .WillOnce(Return(true));
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(sys::Config::Section::Global::MidiSettings,
                                                           protocol::midi::Setting::DinEnabled,
                                                           1));
    ASSERT_TRUE(_helper.database_write_to_system_via_sysex(sys::Config::Section::Global::MidiSettings,
                                                           protocol::midi::Setting::UsbThruDin,
                                                           1));

    // generate incoming USB message

    tests::MIDIInputEvent event = {};
    event.channel               = 1;
    event.index                 = 0;
    event.value                 = 127;
    event.message               = protocol::midi::MessageType::ControlChange;

    _helper.process_incoming(event);

    ASSERT_EQ(1, _system._hwa._builder_midi._hwaSerial._writeParser.total_written_channel_messages());

    _helper.process_incoming(event);

    ASSERT_EQ(1, _system._hwa._builder_midi._hwaSerial._writeParser.total_written_channel_messages());
}
#endif
