/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "tests/shared/helpers/database.h"
#include "tests/shared/helpers/misc.h"

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_ENCODERS

#include "firmware/src/io/inputs/digital/builder/builder.h"
#include "firmware/src/util/configurable/configurable.h"

#include "zlibs/utils/misc/mutex.h"

#include <limits>

using namespace opendeck;
using namespace opendeck::firmware;

namespace
{
    struct TestEvent
    {
        size_t                      component_index = 0;
        uint8_t                     channel         = 0;
        uint16_t                    index           = 0;
        uint16_t                    value           = 0;
        protocol::midi::MessageType message         = protocol::midi::MessageType::Invalid;
        signaling::SystemEvent      system_event    = {};
    };

    class Listener
    {
        public:
        void push(const signaling::MidiIoSignal& signal)
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            event_log.push_back(TestEvent{
                .component_index = signal.component_index,
                .channel         = signal.channel,
                .index           = signal.index,
                .value           = signal.value,
                .message         = signal.message,
            });
        }

        void push(const signaling::SystemSignal& signal)
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);

            event_log.push_back(TestEvent{
                .system_event = signal.system_event,
            });
        }

        void clear()
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);
            event_log.clear();
        }

        size_t size() const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);
            return event_log.size();
        }

        TestEvent at(size_t index) const
        {
            const zlibs::utils::misc::LockGuard lock(_mutex);
            return event_log.at(index);
        }

        private:
        mutable zlibs::utils::misc::Mutex _mutex;

        public:
        std::vector<TestEvent> event_log = {};
    };

    class DigitalEncodersTest : public ::testing::Test
    {
        protected:
        void SetUp() override
        {
            tests::resume_io();

            ASSERT_TRUE(_database_admin.init(_handlers));
            ASSERT_TRUE(_database_admin.factory_reset());
            ASSERT_EQ(0, _database_admin.current_preset());

            // set known state
            for (size_t i = 0; i < io::inputs::digital::encoders::Collection::size(); i++)
            {
                ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Enable, i, 1));
                ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Invert, i, 0));
                ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode, i, io::inputs::digital::encoders::Type::ControlChange7fh01h));
            }

            signaling::subscribe<signaling::MidiIoSignal>(
                [this](const signaling::MidiIoSignal& signal)
                {
                    if (signal.source == signaling::IoEventSource::Encoder)
                    {
                        _listener.push(signal);
                    }
                });

            signaling::subscribe<signaling::SystemSignal>(
                [this](const signaling::SystemSignal& signal)
                {
                    _listener.push(signal);
                });

            k_msleep(20);
            _listener.clear();
        }

        void TearDown() override
        {
            ConfigHandler.clear();
            signaling::clear_registry();
            _listener.clear();
        }

        void state_change_register(uint8_t state)
        {
            _listener.clear();

            EXPECT_CALL(_digital._builderEncoders._hwa, state(_))
                .WillRepeatedly(Return(std::optional<uint8_t>(state)));

            // keep switches at released state to avoid spurious switch signals
            EXPECT_CALL(_digital._builderBasicInputs._hwa, state(_))
                .WillRepeatedly(Return(std::optional<bool>(false)));

            _digital._instance.process_state_changes();
            wait_for_signals();
        }

        void notify_midi_control_change(uint8_t channel, uint8_t index, uint8_t value)
        {
            midi_ump packet = {};
            packet.data[0]  = (static_cast<uint32_t>(UMP_MT_MIDI1_CHANNEL_VOICE) << 28U) |
                              ((static_cast<uint32_t>(UMP_MIDI_CONTROL_CHANGE) & 0x0fU) << 20U) |
                              ((static_cast<uint32_t>(channel - 1U) & 0x0fU) << 16U) |
                              ((static_cast<uint32_t>(index) & 0x7fU) << 8U) |
                              (static_cast<uint32_t>(value) & 0x7fU);

            signaling::publish(signaling::UmpSignal{
                .direction = signaling::SignalDirection::In,
                .packet    = packet,
            });

            k_msleep(20);
        }

        void notify_midi_pitch_bend(uint8_t channel, uint16_t value)
        {
            midi_ump packet = {};
            packet.data[0]  = (static_cast<uint32_t>(UMP_MT_MIDI1_CHANNEL_VOICE) << 28U) |
                              ((static_cast<uint32_t>(UMP_MIDI_PITCH_BEND) & 0x0fU) << 20U) |
                              ((static_cast<uint32_t>(channel - 1U) & 0x0fU) << 16U) |
                              ((static_cast<uint32_t>(value) & 0x7fU) << 8U) |
                              ((static_cast<uint32_t>(value) >> 7U) & 0x7fU);

            signaling::publish(signaling::UmpSignal{
                .direction = signaling::SignalDirection::In,
                .packet    = packet,
            });

            k_msleep(20);
        }

        void wait_for_signals()
        {
            size_t stable_iterations = 0;
            size_t last_size         = static_cast<size_t>(-1);
            size_t max_iterations    = 0;

            while ((stable_iterations < 2) && (max_iterations < 8))
            {
                const size_t current_size = _listener.size();

                if (current_size == last_size)
                {
                    stable_iterations++;
                }
                else
                {
                    stable_iterations = 0;
                    last_size         = current_size;
                }

                k_msleep(1);
                max_iterations++;
            }
        }

        static constexpr std::array<uint8_t, 4> ENCODER_STATE = {
            0b00,
            0b10,
            0b11,
            0b01
        };

        tests::NoOpDatabaseHandlers  _handlers;
        Listener                     _listener;
        database::Builder            _builder_database;
        database::Admin&             _database_admin = _builder_database.instance();
        io::inputs::digital::Builder _digital        = io::inputs::digital::Builder(_database_admin);
    };
}    // namespace

TEST_F(DigitalEncodersTest, StateDecoding)
{
    if (!io::inputs::digital::encoders::Collection::size())
    {
        return;
    }

    auto verify_value = [&](protocol::midi::MessageType message, uint16_t value)
    {
        for (size_t i = 0; i < io::inputs::digital::encoders::Collection::size(); i++)
        {
            ASSERT_EQ(message, _listener.event_log.at(i).message);
            ASSERT_EQ(value, _listener.event_log.at(i).value);
        }
    };

    auto setup = [&](io::inputs::digital::encoders::Type type)
    {
        for (size_t i = 0; i < io::inputs::digital::encoders::Collection::size(); i++)
        {
            ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode, i, type));
            _digital._builderEncoders._instance.reset(i);
            state_change_register(0b00);
        }
    };

    auto rotate = [this](bool clockwise)
    {
        size_t state_index = 0;

        auto next_value = [&]()
        {
            if (clockwise)
            {
                state_index++;
            }
            else
            {
                state_index--;
            }

            state_index %= ENCODER_STATE.size();
            return ENCODER_STATE.at(state_index);
        };

        for (size_t pulse = 0; pulse < io::inputs::digital::encoders::Filter::PULSES_PER_STEP; pulse++)
        {
            state_change_register(next_value());
        }
    };

    setup(io::inputs::digital::encoders::Type::ControlChange7fh01h);
    rotate(true);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::ControlChange, 1);

    rotate(true);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::ControlChange, 1);

    rotate(false);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::ControlChange, 127);
}

TEST_F(DigitalEncodersTest, FirstMovementAfterResetIsNotAccelerated)
{
    if (!io::inputs::digital::encoders::Collection::size())
    {
        return;
    }

    for (size_t i = 0; i < io::inputs::digital::encoders::Collection::size(); i++)
    {
        ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode,
                                                               i,
                                                               io::inputs::digital::encoders::Type::ControlChange));
        ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Acceleration,
                                                               i,
                                                               io::inputs::digital::encoders::Acceleration::Medium));
        _digital._builderEncoders._instance.reset(i);
    }

    state_change_register(0b00);

    for (size_t state_index = 1; state_index <= ENCODER_STATE.size(); state_index++)
    {
        state_change_register(ENCODER_STATE.at(state_index % ENCODER_STATE.size()));
    }

    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());

    for (size_t i = 0; i < io::inputs::digital::encoders::Collection::size(); i++)
    {
        EXPECT_EQ(1, _listener.event_log.at(i).value);
    }
}

TEST_F(DigitalEncodersTest, MapperDecrements14BitValuesWithoutTruncatingCurrentValue)
{
    if (!io::inputs::digital::encoders::Collection::size())
    {
        return;
    }

    io::inputs::digital::encoders::Mapper mapper(_digital._builderEncoders._database);

    const std::array<io::inputs::digital::encoders::Type, 3> types = {
        io::inputs::digital::encoders::Type::PitchBend,
        io::inputs::digital::encoders::Type::Nrpn14Bit,
        io::inputs::digital::encoders::Type::ControlChange14Bit,
    };

    for (const auto type : types)
    {
        ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode, 0, type));
        mapper.set_value(0, protocol::midi::MIDI_PITCH_BEND_CENTER);

        const auto result = mapper.result(0, io::inputs::digital::encoders::Position::Ccw, 1);

        ASSERT_TRUE(result.has_value());
        ASSERT_TRUE(result->midi.has_value());
        EXPECT_EQ(protocol::midi::MIDI_PITCH_BEND_CENTER - 1, result->midi->value);
    }
}

TEST_F(DigitalEncodersTest, MapperPreservesAccelerated14BitStepWidth)
{
    if (!io::inputs::digital::encoders::Collection::size())
    {
        return;
    }

    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode,
                                                           0,
                                                           io::inputs::digital::encoders::Type::PitchBend));

    io::inputs::digital::encoders::Mapper mapper(_digital._builderEncoders._database);
    mapper.set_value(0, protocol::midi::MIDI_PITCH_BEND_CENTER);

    const auto result = mapper.result(0, io::inputs::digital::encoders::Position::Cw, 100);

    ASSERT_TRUE(result.has_value());
    ASSERT_TRUE(result->midi.has_value());
    EXPECT_EQ(protocol::midi::MIDI_PITCH_BEND_CENTER + 400, result->midi->value);
}

TEST_F(DigitalEncodersTest, MapperSelectsTwoNoteIdAfterApplyingInversion)
{
    if (!io::inputs::digital::encoders::Collection::size())
    {
        return;
    }

    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode,
                                                           0,
                                                           io::inputs::digital::encoders::Type::TwoNoteFixedValBothDir));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Invert, 0, 1));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::MidiId1, 0, 10));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::MidiId2, 0, 20));

    io::inputs::digital::encoders::Mapper mapper(_digital._builderEncoders._database);
    const auto                            result = mapper.result(0, io::inputs::digital::encoders::Position::Cw, 1);

    ASSERT_TRUE(result.has_value());
    ASSERT_TRUE(result->midi.has_value());
    EXPECT_EQ(20, result->midi->index);
}

TEST_F(DigitalEncodersTest, RemoteSyncUsesGlobalChannelInsteadOfEncoderChannel)
{
    if (!io::inputs::digital::encoders::Collection::size())
    {
        return;
    }

    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode,
                                                           0,
                                                           io::inputs::digital::encoders::Type::ControlChange));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Channel, 0, 1));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::MidiId1, 0, 10));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::RemoteSync, 0, 1));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Global::MidiSettings,
                                                           protocol::midi::Setting::GlobalChannel,
                                                           2));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Global::MidiSettings,
                                                           protocol::midi::Setting::UseGlobalChannel,
                                                           1));
    _digital._builderEncoders._instance.reset(0);

    notify_midi_control_change(2, 10, 64);

    _listener.clear();
    _digital._builderEncoders._instance.force_refresh(0, 1);
    wait_for_signals();

    ASSERT_EQ(1, _listener.size());
    EXPECT_EQ(64, _listener.at(0).value);
}

TEST_F(DigitalEncodersTest, RemoteSyncAcceptsPitchBendFeedback)
{
    if (!io::inputs::digital::encoders::Collection::size())
    {
        return;
    }

    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode,
                                                           0,
                                                           io::inputs::digital::encoders::Type::PitchBend));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Channel, 0, 1));
    ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::RemoteSync, 0, 1));
    _digital._builderEncoders._instance.reset(0);

    notify_midi_pitch_bend(1, 10000);

    _listener.clear();
    _digital._builderEncoders._instance.force_refresh(0, 1);
    wait_for_signals();

    ASSERT_EQ(1, _listener.size());
    EXPECT_EQ(10000, _listener.at(0).value);
}

TEST_F(DigitalEncodersTest, ForceRefreshClampsCountWithoutOverflow)
{
    if (io::inputs::digital::encoders::Collection::size() < 2)
    {
        return;
    }

    for (size_t i = 1; i < io::inputs::digital::encoders::Collection::size(); i++)
    {
        ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode,
                                                               i,
                                                               io::inputs::digital::encoders::Type::ControlChange));
        _digital._builderEncoders._instance.reset(i);
    }

    _listener.clear();
    _digital._builderEncoders._instance.force_refresh(1, std::numeric_limits<size_t>::max());
    wait_for_signals();

    EXPECT_EQ(io::inputs::digital::encoders::Collection::size() - 1, _listener.size());
}

TEST_F(DigitalEncodersTest, Messages)
{
    if (!io::inputs::digital::encoders::Collection::size())
    {
        return;
    }

    auto setup = [&](io::inputs::digital::encoders::Type type)
    {
        for (size_t i = 0; i < io::inputs::digital::encoders::Collection::size(); i++)
        {
            ASSERT_TRUE(_digital._builderEncoders._database.update(database::Config::Section::Encoder::Mode, i, type));
            _digital._builderEncoders._instance.reset(i);

            // simulate initial reading
            state_change_register(0b00);
        }
    };

    auto verify_value = [&](protocol::midi::MessageType message, uint16_t value)
    {
        for (size_t i = 0; i < io::inputs::digital::encoders::Collection::size(); i++)
        {
            ASSERT_EQ(message, _listener.event_log.at(i).message);
            ASSERT_EQ(value, _listener.event_log.at(i).value);
        }
    };

    auto rotate = [this](bool clockwise)
    {
        // skip the initial state
        size_t state_index = 0;

        auto next_value = [&]()
        {
            if (clockwise)
            {
                state_index++;
            }
            else
            {
                state_index--;
            }

            state_index %= ENCODER_STATE.size();
            return ENCODER_STATE.at(state_index);
        };

        for (size_t pulse = 0; pulse < io::inputs::digital::encoders::Filter::PULSES_PER_STEP; pulse++)
        {
            state_change_register(next_value());
        }
    };

    setup(io::inputs::digital::encoders::Type::ControlChange7fh01h);
    rotate(true);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::ControlChange, 1);
    rotate(false);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::ControlChange, 127);

    setup(io::inputs::digital::encoders::Type::ControlChange3fh41h);
    rotate(true);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::ControlChange, 65);
    rotate(false);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::ControlChange, 63);

    setup(io::inputs::digital::encoders::Type::ControlChange41h01h);
    rotate(true);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::ControlChange, 1);
    rotate(false);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::ControlChange, 65);

    setup(io::inputs::digital::encoders::Type::SingleNoteVariableVal);
    rotate(true);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::NoteOn, 1);
    rotate(false);
    ASSERT_EQ(io::inputs::digital::encoders::Collection::size(), _listener.event_log.size());
    verify_value(protocol::midi::MessageType::NoteOn, 0);
}

#else
TEST(DigitalEncodersTest, SkippedWhenPresetDoesNotSupportEncoders)
{
    SUCCEED();
}
#endif
