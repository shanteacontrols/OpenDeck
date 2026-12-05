/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "tests/shared/helpers/database.h"

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_BASIC_OUTPUTS

#include "firmware/src/io/outputs/digital/basic/builder/builder.h"
#include "firmware/src/io/outputs/shared/midi_matcher.h"
#include "firmware/src/util/configurable/configurable.h"
#include "firmware/src/global/midi_program.h"
#include "zlibs/utils/midi/midi1.h"

using namespace opendeck;
using namespace opendeck::firmware;

namespace
{
    class TouchscreenListener
    {
        public:
        void on_message(const signaling::TouchscreenIconStateSignal& event)
        {
            event_log.push_back(event);
        }

        std::vector<signaling::TouchscreenIconStateSignal> event_log = {};
    };

    class BasicOutputsTest : public ::testing::Test
    {
        protected:
        void SetUp() override
        {
            ASSERT_TRUE(_database_admin.init(_handlers));
            ASSERT_TRUE(_database_admin.factory_reset());
            ASSERT_EQ(0, _database_admin.current_preset());

            io::Base::resume();

            // outputs calls HWA only for digital out group - for the other groups controls is done via dispatcher.
            // Once init() is called, all outputs should be turned off
            EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
                .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

            _outputs._instance.init();
        }

        void TearDown() override
        {
            ConfigHandler.clear();
            signaling::clear_registry();
        }

        void wait_for_signal_dispatch()
        {
            ASSERT_TRUE(zlibs::utils::signaling::drain());
        }

        void subscribe_touchscreen_listener()
        {
            signaling::subscribe<signaling::TouchscreenIconStateSignal>(
                [this](const signaling::TouchscreenIconStateSignal& signal)
                {
                    _touchscreen_listener.on_message(signal);
                });

            wait_for_signal_dispatch();
            _touchscreen_listener.event_log.clear();
        }

        void wait_for_touchscreen_output_events(size_t expected_count)
        {
            constexpr uint32_t WAIT_STEP_MS    = 10;
            constexpr uint32_t WAIT_TIMEOUT_MS = 500;

            for (uint32_t waited = 0; waited < WAIT_TIMEOUT_MS; waited += WAIT_STEP_MS)
            {
                if (_touchscreen_listener.event_log.size() >= expected_count)
                {
                    return;
                }

                k_msleep(WAIT_STEP_MS);
            }

            ASSERT_GE(_touchscreen_listener.event_log.size(), expected_count);
        }

        static uint8_t expected_level(uint8_t value)
        {
            constexpr std::array<uint8_t, 4> LEVELS = { 25, 50, 75, 100 };
            return value < 16 ? 0 : LEVELS[value % LEVELS.size()];
        }

        static io::outputs::PulseSpeed expected_pulse_speed(uint8_t value)
        {
            if (value < 16)
            {
                return io::outputs::PulseSpeed::NoPulse;
            }

            return static_cast<io::outputs::PulseSpeed>(value % 16 / 4);
        }

        void notify_midi_in(protocol::midi::MessageType message, uint8_t channel, uint16_t index, uint16_t value)
        {
            uint8_t command = 0;
            uint8_t p1      = static_cast<uint8_t>(index);
            uint8_t p2      = static_cast<uint8_t>(value);

            switch (message)
            {
            case protocol::midi::MessageType::NoteOn:
            {
                command = UMP_MIDI_NOTE_ON;
            }
            break;

            case protocol::midi::MessageType::NoteOff:
            {
                command = UMP_MIDI_NOTE_OFF;
            }
            break;

            case protocol::midi::MessageType::ControlChange:
            {
                command = UMP_MIDI_CONTROL_CHANGE;
            }
            break;

            case protocol::midi::MessageType::ProgramChange:
            {
                command = UMP_MIDI_PROGRAM_CHANGE;
                p2      = 0;
            }
            break;

            default:
                return;
            }

            midi_ump packet = {};
            packet.data[0]  = (static_cast<uint32_t>(UMP_MT_MIDI1_CHANNEL_VOICE) << 28U) |
                              ((static_cast<uint32_t>(0U) & 0x0fU) << 24U) |
                              ((static_cast<uint32_t>(command) & 0x0fU) << 20U) |
                              ((static_cast<uint32_t>(channel - 1U) & 0x0fU) << 16U) |
                              ((static_cast<uint32_t>(p1) & 0x7fU) << 8U) |
                              (static_cast<uint32_t>(p2) & 0x7fU);

            signaling::publish(signaling::UmpSignal{
                .direction = signaling::SignalDirection::In,
                .packet    = packet,
            });

            wait_for_signal_dispatch();
        }

        static void set_pulse_switch(uint16_t value)
        {
            ASSERT_EQ(sys::Config::Status::Ack,
                      ConfigHandler.set(sys::Config::Block::BasicOutputs,
                                        static_cast<uint8_t>(sys::Config::Section::BasicOutputs::Global),
                                        static_cast<size_t>(io::outputs::digital::basic::Setting::PulseWithMidiClock),
                                        value));
        }

        void send_midi_packets(const midi_ump& packet, size_t count)
        {
            for (size_t i = 0; i < count; i++)
            {
                ASSERT_TRUE(signaling::publish(signaling::UmpSignal{
                    .direction = signaling::SignalDirection::In,
                    .packet    = packet,
                }));
            }
            wait_for_signal_dispatch();
        }

        void notify_local(signaling::IoEventSource    source,
                          protocol::midi::MessageType message,
                          uint8_t                     channel,
                          uint16_t                    index,
                          uint16_t                    value)
        {
            signaling::publish(signaling::MidiIoSignal{
                .source          = source,
                .component_index = 0,
                .channel         = channel,
                .index           = index,
                .value           = value,
                .message         = message,
            });

            wait_for_signal_dispatch();
        }

        void notify_program(uint8_t channel, uint16_t program)
        {
            signaling::publish(signaling::InternalProgram{
                .channel = channel,
                .index   = program,
                .value   = 0,
            });

            wait_for_signal_dispatch();
        }

        void notify_osc_output(size_t index, int32_t value)
        {
            signaling::publish(signaling::OscIoSignal{
                .source          = signaling::IoEventSource::BasicOutput,
                .component_index = index,
                .int32_value     = value,
                .direction       = signaling::SignalDirection::In,
            });

            wait_for_signal_dispatch();
        }

        static constexpr size_t                 MIDI_CHANNEL  = 1;
        static constexpr std::array<uint8_t, 3> SAMPLE_VALUES = { 0, 64, 127 };

        struct PulseSpeedCase
        {
            uint8_t                 value;
            io::outputs::PulseSpeed speed;
        };

        static constexpr std::array<PulseSpeedCase, 10> PULSE_SPEED_CASES = { {
            { 0, io::outputs::PulseSpeed::NoPulse },
            { 15, io::outputs::PulseSpeed::NoPulse },
            { 16, io::outputs::PulseSpeed::Ticks48 },
            { 19, io::outputs::PulseSpeed::Ticks48 },
            { 20, io::outputs::PulseSpeed::Ticks24 },
            { 23, io::outputs::PulseSpeed::Ticks24 },
            { 24, io::outputs::PulseSpeed::Ticks12 },
            { 27, io::outputs::PulseSpeed::Ticks12 },
            { 28, io::outputs::PulseSpeed::NoPulse },
            { 127, io::outputs::PulseSpeed::NoPulse },
        } };

        tests::NoOpDatabaseHandlers          _handlers;
        database::Builder                    _builder_database;
        database::Admin&                     _database_admin = _builder_database.instance();
        io::outputs::digital::basic::Builder _outputs        = io::outputs::digital::basic::Builder(_database_admin);
        TouchscreenListener                  _touchscreen_listener;
    };
}    // namespace

TEST_F(BasicOutputsTest, MultiValue)
{
    if (!io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs))
    {
        return;
    }

    // MIDI_IN_NOTE_MULTI_VAL
    //----------------------------------

    for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(); i++)
    {
        ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, i, io::outputs::ControlType::MidiInNoteMultiVal));
    }

    for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
    {
        EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
            .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

        _outputs._instance.set_all_off();

        for (auto value : SAMPLE_VALUES)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(value)))
                .Times(1);

            notify_midi_in(protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

            ASSERT_EQ(expected_pulse_speed(value), _outputs._instance.pulse_speed(output));
        }
    }

    // MIDI_IN_CC_MULTI_VAL
    //----------------------------------

    for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(); i++)
    {
        ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, i, io::outputs::ControlType::MidiInCcMultiVal));
    }

    for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
    {
        EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
            .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

        _outputs._instance.set_all_off();

        for (auto value : SAMPLE_VALUES)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(value)))
                .Times(1);

            notify_midi_in(protocol::midi::MessageType::ControlChange, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

            ASSERT_EQ(expected_pulse_speed(value), _outputs._instance.pulse_speed(output));
        }
    }

    // LOCAL_NOTE_MULTI_VAL
    //----------------------------------

    for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(); i++)
    {
        ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, i, io::outputs::ControlType::LocalNoteMultiVal));
    }

    for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
    {
        EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
            .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

        _outputs._instance.set_all_off();

        for (auto value : SAMPLE_VALUES)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(value)))
                .Times(1);

            notify_local(signaling::IoEventSource::Switch, protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

            ASSERT_EQ(expected_pulse_speed(value), _outputs._instance.pulse_speed(output));
        }
    }

    // same test for analog components
    for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
    {
        EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
            .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

        _outputs._instance.set_all_off();

        for (auto value : SAMPLE_VALUES)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(value)))
                .Times(1);

            notify_local(signaling::IoEventSource::Analog, protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

            ASSERT_EQ(expected_pulse_speed(value), _outputs._instance.pulse_speed(output));
        }
    }

    // LOCAL_CC_MULTI_VAL
    //----------------------------------

    for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(); i++)
    {
        ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, i, io::outputs::ControlType::LocalCcMultiVal));
    }

    for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
    {
        EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
            .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

        _outputs._instance.set_all_off();

        for (auto value : SAMPLE_VALUES)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(value)))
                .Times(1);

            notify_local(signaling::IoEventSource::Switch, protocol::midi::MessageType::ControlChange, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

            ASSERT_EQ(expected_pulse_speed(value), _outputs._instance.pulse_speed(output));
        }
    }

    for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
    {
        EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
            .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

        _outputs._instance.set_all_off();

        for (auto value : SAMPLE_VALUES)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(value)))
                .Times(1);

            notify_local(signaling::IoEventSource::Analog, protocol::midi::MessageType::ControlChange, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

            ASSERT_EQ(expected_pulse_speed(value), _outputs._instance.pulse_speed(output));
        }
    }
}

TEST(MidiOutputValueTest, DecodesEveryPaletteEntry)
{
    using io::outputs::MidiColor;
    using io::outputs::PulseSpeed;
    constexpr std::array COLORS = { MidiColor::Off, MidiColor::Red, MidiColor::Green, MidiColor::Yellow, MidiColor::Blue, MidiColor::Magenta, MidiColor::Cyan, MidiColor::White };
    constexpr std::array SPEEDS = { PulseSpeed::Ticks48, PulseSpeed::Ticks24, PulseSpeed::Ticks12, PulseSpeed::NoPulse };
    constexpr std::array LEVELS = { 25, 50, 75, 100 };

    uint16_t value = 0;
    for (const auto color : COLORS)
    {
        for (const auto speed : SPEEDS)
        {
            for (const auto level : LEVELS)
            {
                SCOPED_TRACE(value);
                const auto decoded = io::outputs::decode_midi_output_value(value++);
                EXPECT_EQ(decoded.color, color);
                EXPECT_EQ(decoded.level, color == MidiColor::Off ? 0 : level);
                EXPECT_EQ(decoded.pulse_speed, color == MidiColor::Off ? PulseSpeed::NoPulse : speed);
            }
        }
    }
}

TEST_F(BasicOutputsTest, MidiMappingSuppliesPaletteOnlyForMultiValueControls)
{
    using Section = database::Config::Section::BasicOutputs;

    constexpr size_t               OUTPUT_INDEX = 0;
    constexpr uint8_t              CC           = 7;
    constexpr uint8_t              VALUE        = 43;
    const io::outputs::MidiMatcher matcher(
        { .type = protocol::midi::MessageType::ControlChange, .channel = MIDI_CHANNEL, .data1 = CC, .data2 = VALUE },
        signaling::SignalDirection::In);

    ASSERT_TRUE(_outputs._database.update(Section::Channel, OUTPUT_INDEX, MIDI_CHANNEL));
    ASSERT_TRUE(_outputs._database.update(Section::ActivationId, OUTPUT_INDEX, CC));
    ASSERT_TRUE(_outputs._database.update(Section::ControlType, OUTPUT_INDEX, io::outputs::ControlType::MidiInCcMultiVal));

    const auto multi = matcher.map<Section>(_outputs._database, OUTPUT_INDEX, std::nullopt, std::nullopt);
    ASSERT_TRUE(multi);
    EXPECT_EQ(multi->level, io::outputs::OUTPUT_LEVEL_MAX);
    EXPECT_EQ(multi->color, io::outputs::MidiColor::Green);
    EXPECT_EQ(multi->pulse_speed, io::outputs::PulseSpeed::Ticks12);

    ASSERT_TRUE(_outputs._database.update(Section::ControlType, OUTPUT_INDEX, io::outputs::ControlType::MidiInCcSingleVal));
    ASSERT_TRUE(_outputs._database.update(Section::ActivationValue, OUTPUT_INDEX, VALUE));

    const auto single = matcher.map<Section>(_outputs._database, OUTPUT_INDEX, std::nullopt, std::nullopt);
    ASSERT_TRUE(single);
    EXPECT_EQ(single->level, io::outputs::OUTPUT_LEVEL_MAX);
    EXPECT_FALSE(single->color.has_value());
    EXPECT_FALSE(single->pulse_speed.has_value());
}

TEST(OutputMidiPulseClockTest, RatesToggleAtTheirMidiClockDivisions)
{
    io::outputs::MidiPulseClock     clock;
    constexpr std::array<size_t, 3> INTERVALS = { 48, 24, 12 };
    for (size_t tick = 1; tick <= 96; tick++)
    {
        const auto changes = clock.advance();
        for (size_t rate = 0; rate < INTERVALS.size(); rate++)
        {
            const auto interval = INTERVALS[rate];
            if (tick % interval == 0)
            {
                EXPECT_EQ(changes[rate], (tick / interval) % 2 == 0);
            }
            else
            {
                EXPECT_FALSE(changes[rate].has_value());
            }
        }
    }
}

#if CONFIG_PROJECT_TARGET_BASIC_OUTPUT_LOGICAL_COUNT > 0
TEST_F(BasicOutputsTest, MidiClockSwitchControlsPulsing)
{
    constexpr size_t OUTPUT_INDEX = 0;
    constexpr auto   VALUE        = 27;    // toggles every 12 MIDI clocks
    const auto       level        = expected_level(VALUE);

    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, OUTPUT_INDEX, io::outputs::ControlType::MidiInNoteMultiVal));

    const auto tick  = zlibs::utils::midi::midi1::timing_clock(0);
    const auto start = zlibs::utils::midi::midi1::start(0);

    std::vector<uint8_t> levels;
    EXPECT_CALL(_outputs._hwa, set_level(OUTPUT_INDEX, _))
        .WillRepeatedly([&levels](size_t, uint8_t value)
                        {
                            levels.push_back(value);
                        });

    notify_midi_in(protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, OUTPUT_INDEX, VALUE);
    send_midi_packets(tick, 24);
    EXPECT_THAT(levels, ::testing::ElementsAre(level));

    set_pulse_switch(1);
    send_midi_packets(tick, 11);
    EXPECT_THAT(levels, ::testing::ElementsAre(level));
    send_midi_packets(tick, 1);
    EXPECT_THAT(levels, ::testing::ElementsAre(level, 0));

    levels.clear();
    send_midi_packets(start, 1);
    send_midi_packets(tick, 11);
    EXPECT_THAT(levels, ::testing::ElementsAre(level));
    send_midi_packets(tick, 1);
    EXPECT_THAT(levels, ::testing::ElementsAre(level, 0));

    levels.clear();
    set_pulse_switch(0);
    EXPECT_THAT(levels, ::testing::ElementsAre(level));
    send_midi_packets(start, 1);
    send_midi_packets(tick, 24);
    EXPECT_THAT(levels, ::testing::ElementsAre(level));
}

TEST_F(BasicOutputsTest, DarkOutputRefreshesAtZeroAndRelightsOnNoteOn)
{
    constexpr size_t OUTPUT_INDEX = 0;
    constexpr auto   VALUE        = 27;    // toggles every 12 MIDI clocks
    const auto       level        = expected_level(VALUE);

    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, OUTPUT_INDEX, io::outputs::ControlType::MidiInNoteMultiVal));

    std::vector<uint8_t> levels;
    EXPECT_CALL(_outputs._hwa, set_level(OUTPUT_INDEX, _))
        .WillRepeatedly([&levels](size_t, uint8_t value)
                        {
                            levels.push_back(value);
                        });

    set_pulse_switch(1);
    notify_midi_in(protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, OUTPUT_INDEX, VALUE);
    send_midi_packets(zlibs::utils::midi::midi1::timing_clock(0), 15);
    ASSERT_THAT(levels, ::testing::ElementsAre(level, 0));

    uint16_t active = 0;
    ASSERT_EQ(sys::Config::Status::Ack,
              ConfigHandler.get(sys::Config::Block::BasicOutputs,
                                static_cast<uint8_t>(sys::Config::Section::BasicOutputs::State),
                                OUTPUT_INDEX,
                                active));
    EXPECT_EQ(active, 1);

    std::vector<std::optional<int32_t>> feedback;
    signaling::subscribe<signaling::OscIoSignal>(
        [&](const signaling::OscIoSignal& signal)
        {
            if (signal.source == signaling::IoEventSource::BasicOutput && signal.direction == signaling::SignalDirection::Out)
            {
                feedback.push_back(signal.int32_value);
            }
        });
    levels.clear();
    _outputs._instance.force_refresh(OUTPUT_INDEX, 1);
    wait_for_signal_dispatch();
    EXPECT_TRUE(levels.empty());
    if constexpr (IS_ENABLED(CONFIG_PROJECT_TARGET_SUPPORT_OSC))
    {
        EXPECT_THAT(feedback, ::testing::ElementsAre(std::optional<int32_t>{ 0 }));
    }
    else
    {
        EXPECT_TRUE(feedback.empty());
    }

    notify_midi_in(protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, OUTPUT_INDEX, VALUE);
    EXPECT_THAT(levels, ::testing::ElementsAre(level));
}
#endif

#if CONFIG_PROJECT_TARGET_TOUCHSCREEN_COMPONENT_COUNT > 0
TEST_F(BasicOutputsTest, PageChangeResendsDarkTouchscreenOutput)
{
    constexpr size_t OUTPUT_INDEX = io::outputs::digital::basic::Collection::start_index(io::outputs::digital::basic::GroupTouchscreenComponents);
    constexpr auto   CHANNEL      = MIDI_CHANNEL + 1;
    constexpr auto   VALUE        = 27;
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::Channel, OUTPUT_INDEX, CHANNEL));

    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, OUTPUT_INDEX, io::outputs::ControlType::MidiInNoteMultiVal));

    std::vector<bool> states;
    signaling::subscribe<signaling::TouchscreenIconStateSignal>(
        [&](const signaling::TouchscreenIconStateSignal& signal)
        {
            if (signal.index == 0)
            {
                states.push_back(signal.on);
            }
        });

    wait_for_signal_dispatch();
    states.clear();

    set_pulse_switch(1);
    notify_midi_in(protocol::midi::MessageType::NoteOn, CHANNEL, 0, VALUE);
    send_midi_packets(zlibs::utils::midi::midi1::timing_clock(0), 12);
    ASSERT_THAT(states, ::testing::ElementsAre(true, false));

    states.clear();
    ASSERT_TRUE(signaling::publish(signaling::TouchscreenScreenChangedSignal{}));
    wait_for_signal_dispatch();
    ASSERT_THAT(states, ::testing::ElementsAre(false));

    states.clear();
    _outputs._instance.force_refresh(OUTPUT_INDEX, 1);
    wait_for_signal_dispatch();
    EXPECT_TRUE(states.empty());
}
#endif

TEST_F(BasicOutputsTest, PulseSpeedBoundaries)
{
    if (!io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs))
    {
        return;
    }

    constexpr size_t OUTPUT_INDEX = 0;

    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, OUTPUT_INDEX, io::outputs::ControlType::MidiInNoteMultiVal));

    for (const auto& test_case : PULSE_SPEED_CASES)
    {
        EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(test_case.value)))
            .Times(1);

        notify_midi_in(protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, OUTPUT_INDEX, test_case.value);

        ASSERT_EQ(test_case.speed, _outputs._instance.pulse_speed(OUTPUT_INDEX));
    }
}

TEST_F(BasicOutputsTest, SingleValue)
{
    if (!io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs))
    {
        return;
    }

    // MIDI_IN_NOTE_SINGLE_VAL
    //----------------------------------

    for (auto activation_value : SAMPLE_VALUES)
    {
        for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(); i++)
        {
            ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, i, io::outputs::ControlType::MidiInNoteSingleVal));
            ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ActivationValue, i, activation_value));
        }

        for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
                .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

            _outputs._instance.set_all_off();

            for (auto value : SAMPLE_VALUES)
            {
                EXPECT_CALL(_outputs._hwa, set_level(_, value == activation_value ? io::outputs::OUTPUT_LEVEL_MAX : io::outputs::OUTPUT_LEVEL_MIN))
                    .Times(1);

                notify_midi_in(protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

                ASSERT_EQ(io::outputs::PulseSpeed::NoPulse, _outputs._instance.pulse_speed(output));
            }
        }
    }

    // MIDI_IN_CC_SINGLE_VAL
    //----------------------------------

    for (auto activation_value : SAMPLE_VALUES)
    {
        for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(); i++)
        {
            ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, i, io::outputs::ControlType::MidiInCcSingleVal));
            ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ActivationValue, i, activation_value));
        }

        for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
                .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

            _outputs._instance.set_all_off();

            for (auto value : SAMPLE_VALUES)
            {
                EXPECT_CALL(_outputs._hwa, set_level(_, value == activation_value ? io::outputs::OUTPUT_LEVEL_MAX : io::outputs::OUTPUT_LEVEL_MIN))
                    .Times(1);

                notify_midi_in(protocol::midi::MessageType::ControlChange, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

                ASSERT_EQ(io::outputs::PulseSpeed::NoPulse, _outputs._instance.pulse_speed(output));
            }
        }
    }

    // LOCAL_NOTE_SINGLE_VAL
    //----------------------------------

    for (auto activation_value : SAMPLE_VALUES)
    {
        for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(); i++)
        {
            ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, i, io::outputs::ControlType::LocalNoteSingleVal));
            ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ActivationValue, i, activation_value));
        }

        for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
                .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

            _outputs._instance.set_all_off();

            for (auto value : SAMPLE_VALUES)
            {
                EXPECT_CALL(_outputs._hwa, set_level(_, value == activation_value ? io::outputs::OUTPUT_LEVEL_MAX : io::outputs::OUTPUT_LEVEL_MIN))
                    .Times(1);

                notify_local(signaling::IoEventSource::Switch, protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

                ASSERT_EQ(io::outputs::PulseSpeed::NoPulse, _outputs._instance.pulse_speed(output));
            }
        }
    }

    // LOCAL_CC_SINGLE_VAL
    //----------------------------------

    for (auto activation_value : SAMPLE_VALUES)
    {
        for (size_t i = 0; i < io::outputs::digital::basic::Collection::size(); i++)
        {
            ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, i, io::outputs::ControlType::LocalCcSingleVal));
            ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ActivationValue, i, activation_value));
        }

        for (size_t output = 0; output < io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs); output++)
        {
            EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
                .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

            _outputs._instance.set_all_off();

            for (auto value : SAMPLE_VALUES)
            {
                EXPECT_CALL(_outputs._hwa, set_level(_, value == activation_value ? io::outputs::OUTPUT_LEVEL_MAX : io::outputs::OUTPUT_LEVEL_MIN))
                    .Times(1);

                notify_local(signaling::IoEventSource::Switch, protocol::midi::MessageType::ControlChange, MIDI_CHANNEL, static_cast<uint16_t>(output), value);

                ASSERT_EQ(io::outputs::PulseSpeed::NoPulse, _outputs._instance.pulse_speed(output));
            }
        }
    }
}

TEST_F(BasicOutputsTest, SingleOutputState)
{
    if (!io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs))
    {
        return;
    }

    static constexpr size_t MIDI_ID = 0;

    // The factory activation velocity is 127.
    EXPECT_CALL(_outputs._hwa, set_level(MIDI_ID, io::outputs::OUTPUT_LEVEL_MAX))
        .Times(1);

    notify_midi_in(protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, MIDI_ID, 127);

    EXPECT_CALL(_outputs._hwa, set_level(MIDI_ID, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(2);

    notify_midi_in(protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, MIDI_ID, 64);
    notify_midi_in(protocol::midi::MessageType::NoteOn, MIDI_CHANNEL, MIDI_ID, 0);
}

TEST_F(BasicOutputsTest, OscOutputLevel)
{
    if (!io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs))
    {
        return;
    }

    constexpr size_t OUTPUT_INDEX = 0;

    EXPECT_CALL(_outputs._hwa, set_level(OUTPUT_INDEX, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(1);
    notify_osc_output(OUTPUT_INDEX, -1);

    EXPECT_CALL(_outputs._hwa, set_level(OUTPUT_INDEX, 64))
        .Times(1);
    notify_osc_output(OUTPUT_INDEX, 64);

    EXPECT_CALL(_outputs._hwa, set_level(OUTPUT_INDEX, io::outputs::OUTPUT_LEVEL_MAX))
        .Times(1);
    notify_osc_output(OUTPUT_INDEX, 127);
}

TEST_F(BasicOutputsTest, ReportsOscLevelOnlyOnForcedRefresh)
{
    if constexpr (io::outputs::digital::basic::Collection::size() == 0)
    {
        GTEST_SKIP() << "Requires a basic output";
    }

    constexpr size_t                    OUTPUT_INDEX = io::outputs::digital::basic::Collection::size() - 1;
    std::vector<signaling::OscIoSignal> feedback;
    signaling::subscribe<signaling::OscIoSignal>(
        [&](const signaling::OscIoSignal& signal)
        {
            if (signal.source == signaling::IoEventSource::BasicOutput && signal.direction == signaling::SignalDirection::Out)
            {
                feedback.push_back(signal);
            }
        });

    if constexpr (io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupTouchscreenComponents) == 0)
    {
        EXPECT_CALL(_outputs._hwa, set_level(OUTPUT_INDEX, 75)).Times(1);
    }

    notify_osc_output(OUTPUT_INDEX, 75);
    ASSERT_TRUE(signaling::publish(signaling::TouchscreenScreenChangedSignal{}));
    wait_for_signal_dispatch();
    EXPECT_TRUE(feedback.empty());

    _outputs._instance.force_refresh(OUTPUT_INDEX, 1);
    wait_for_signal_dispatch();
    if constexpr (!IS_ENABLED(CONFIG_PROJECT_TARGET_SUPPORT_OSC))
    {
        EXPECT_EQ(_outputs._instance.refreshable_components(), 0U);
        EXPECT_TRUE(feedback.empty());
        return;
    }

    ASSERT_EQ(_outputs._instance.refreshable_components(), io::outputs::digital::basic::Collection::size());
    ASSERT_EQ(feedback.size(), 1U);
    EXPECT_EQ(feedback.front().component_index, OUTPUT_INDEX);
    EXPECT_EQ(feedback.front().int32_value, 75);
}

TEST_F(BasicOutputsTest, SysExStateControlsOutput)
{
    if (!io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs))
    {
        return;
    }

    static constexpr size_t OUTPUT_INDEX = 0;
    uint16_t                state        = 0;

    EXPECT_CALL(_outputs._hwa, set_level(OUTPUT_INDEX, io::outputs::OUTPUT_LEVEL_MAX))
        .Times(1);

    ASSERT_EQ(sys::Config::Status::Ack,
              ConfigHandler.set(sys::Config::Block::BasicOutputs,
                                static_cast<uint8_t>(sys::Config::Section::BasicOutputs::State),
                                OUTPUT_INDEX,
                                1));

    ASSERT_EQ(sys::Config::Status::Ack,
              ConfigHandler.get(sys::Config::Block::BasicOutputs,
                                static_cast<uint8_t>(sys::Config::Section::BasicOutputs::State),
                                OUTPUT_INDEX,
                                state));
    ASSERT_EQ(1, state);

    EXPECT_CALL(_outputs._hwa, set_level(OUTPUT_INDEX, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(1);

    ASSERT_EQ(sys::Config::Status::Ack,
              ConfigHandler.set(sys::Config::Block::BasicOutputs,
                                static_cast<uint8_t>(sys::Config::Section::BasicOutputs::State),
                                OUTPUT_INDEX,
                                0));

    ASSERT_EQ(sys::Config::Status::Ack,
              ConfigHandler.get(sys::Config::Block::BasicOutputs,
                                static_cast<uint8_t>(sys::Config::Section::BasicOutputs::State),
                                OUTPUT_INDEX,
                                state));
    ASSERT_EQ(0, state);
}

TEST_F(BasicOutputsTest, ProgramChangeWithOffset)
{
    if (io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs) < 4)
    {
        return;
    }

    // configure first four outputs to indicate program change
    static constexpr size_t PC_OUTPUTS = 4;

    for (size_t i = 0; i < PC_OUTPUTS; i++)
    {
        ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, i, io::outputs::ControlType::PcSingleVal));
    }

    // notify program change
    uint8_t program = 0;

    // first output should be on, rest is off
    EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MAX))
        .Times(1);

    EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(3);

    notify_program(MIDI_CHANNEL, program);

    // now increase the program by 1
    program++;

    // second output should be on, rest is off
    EXPECT_CALL(_outputs._hwa, set_level(0, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(1);

    EXPECT_CALL(_outputs._hwa, set_level(1, io::outputs::OUTPUT_LEVEL_MAX))
        .Times(1);

    EXPECT_CALL(_outputs._hwa, set_level(2, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(1);

    EXPECT_CALL(_outputs._hwa, set_level(3, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(1);

    notify_program(MIDI_CHANNEL, program);

    // change the MIDI program offset
    MidiProgram.set_offset(1);

    // nothing should change yet
    // second output should be on, rest is off
    EXPECT_CALL(_outputs._hwa, set_level(0, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(1);

    EXPECT_CALL(_outputs._hwa, set_level(1, io::outputs::OUTPUT_LEVEL_MAX))
        .Times(1);

    EXPECT_CALL(_outputs._hwa, set_level(2, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(1);

    EXPECT_CALL(_outputs._hwa, set_level(3, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(1);

    notify_program(MIDI_CHANNEL, program);

    // enable output sync with offset
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::Global, io::outputs::digital::basic::Setting::UseMidiProgramOffset, 1));

    // notify the program 1 again
    // this time, due to the offset, first output should be on, and the rest should be off
    // when sync is active, all activation IDs for outputs that use program change message type are incremented by the program offset
    EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MAX))
        .Times(1);

    EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
        .Times(3);

    notify_program(MIDI_CHANNEL, program);
}

TEST_F(BasicOutputsTest, StaticOutputsOnInitially)
{
    constexpr size_t OUTPUT_INDEX = 0;
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, OUTPUT_INDEX, io::outputs::ControlType::Static));

    if constexpr (io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs) != 0)
    {
        // Once init() is called, all outputs should be turned off
        EXPECT_CALL(_outputs._hwa, set_level(_, io::outputs::OUTPUT_LEVEL_MIN))
            .Times(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs));

        // output at OUTPUT_INDEX should be turned on
        EXPECT_CALL(_outputs._hwa, set_level(OUTPUT_INDEX, io::outputs::OUTPUT_LEVEL_MAX))
            .Times(1);
    }
    else if constexpr (io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupTouchscreenComponents) != 0)
    {
        subscribe_touchscreen_listener();
    }

    _outputs._instance.init();

    if constexpr (io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupTouchscreenComponents) != 0 &&
                  io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs) == 0)
    {
        wait_for_touchscreen_output_events(io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupTouchscreenComponents));

        const auto matching_event = std::find_if(_touchscreen_listener.event_log.begin(),
                                                 _touchscreen_listener.event_log.end(),
                                                 [](const signaling::TouchscreenIconStateSignal& event)
                                                 {
                                                     return event.index == OUTPUT_INDEX && event.on;
                                                 });

        ASSERT_NE(_touchscreen_listener.event_log.end(), matching_event);
    }
}

TEST_F(BasicOutputsTest, GlobalChannel)
{
    if (!io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs))
    {
        return;
    }

    constexpr auto OUTPUT_INDEX    = 0;
    const auto     default_channel = _outputs._database.read(database::Config::Section::BasicOutputs::Channel, OUTPUT_INDEX);
    const auto     global_channel  = default_channel + 1;
    constexpr auto ON_VALUE        = 127;

    ASSERT_TRUE(_outputs._database.update(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::GlobalChannel, global_channel));
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::UseGlobalChannel, true));
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType, OUTPUT_INDEX, io::outputs::ControlType::MidiInNoteMultiVal));

    EXPECT_CALL(_outputs._hwa, set_level(_, _))
        .Times(0);

    // this shouldn't turn the output on because global channel is used instead of the default one

    notify_midi_in(protocol::midi::MessageType::NoteOn, default_channel, OUTPUT_INDEX, ON_VALUE);

    // verify that the output at OUTPUT_INDEX is turned on with global channel
    EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(ON_VALUE)))
        .Times(1);

    notify_midi_in(protocol::midi::MessageType::NoteOn, global_channel, OUTPUT_INDEX, ON_VALUE);

    // disable the global channel but now use omni channel instead
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::UseGlobalChannel, false));
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::Channel, OUTPUT_INDEX, protocol::midi::OMNI_CHANNEL));

    for (size_t i = 0; i < 16; i++)
    {
        // the output should be turned on for every received channel
        EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(ON_VALUE)))
            .Times(1);

        notify_midi_in(protocol::midi::MessageType::NoteOn, i, OUTPUT_INDEX, ON_VALUE);
    }

    // same test, but this time use omni as global channel
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::GlobalChannel, protocol::midi::OMNI_CHANNEL));
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::Global::MidiSettings, protocol::midi::Setting::UseGlobalChannel, true));
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::Channel, OUTPUT_INDEX, 1));

    for (size_t i = 0; i < 16; i++)
    {
        // the output should be turned on for every received channel
        EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(ON_VALUE)))
            .Times(1);

        notify_midi_in(protocol::midi::MessageType::NoteOn, i, OUTPUT_INDEX, ON_VALUE);
    }
}

TEST_F(BasicOutputsTest, GlobalChannelOverridesOutputOmniChannel)
{
    if (!io::outputs::digital::basic::Collection::size(io::outputs::digital::basic::GroupDigitalOutputs))
    {
        return;
    }

    constexpr auto OUTPUT_INDEX   = 0;
    constexpr auto GLOBAL_CHANNEL = 2;
    constexpr auto OTHER_CHANNEL  = 3;
    constexpr auto ON_VALUE       = 127;

    ASSERT_TRUE(_outputs._database.update(database::Config::Section::Global::MidiSettings,
                                          protocol::midi::Setting::GlobalChannel,
                                          GLOBAL_CHANNEL));
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::Global::MidiSettings,
                                          protocol::midi::Setting::UseGlobalChannel,
                                          true));
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::Channel,
                                          OUTPUT_INDEX,
                                          protocol::midi::OMNI_CHANNEL));
    ASSERT_TRUE(_outputs._database.update(database::Config::Section::BasicOutputs::ControlType,
                                          OUTPUT_INDEX,
                                          io::outputs::ControlType::MidiInNoteMultiVal));

    EXPECT_CALL(_outputs._hwa, set_level(_, _))
        .Times(0);

    notify_midi_in(protocol::midi::MessageType::NoteOn, OTHER_CHANNEL, OUTPUT_INDEX, ON_VALUE);

    EXPECT_CALL(_outputs._hwa, set_level(_, expected_level(ON_VALUE)))
        .Times(1);

    notify_midi_in(protocol::midi::MessageType::NoteOn, GLOBAL_CHANNEL, OUTPUT_INDEX, ON_VALUE);
}

#else
TEST(BasicOutputsTest, SkippedWhenPresetDoesNotSupportOutputs)
{
    SUCCEED();
}
#endif
