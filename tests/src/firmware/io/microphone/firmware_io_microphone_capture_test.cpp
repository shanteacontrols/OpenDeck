/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"
#include "tests/shared/helpers/database.h"

#include "firmware/src/database/builder/builder.h"
#include "firmware/src/io/microphone/builder/builder.h"
#include "firmware/src/signaling/signaling.h"
#include "firmware/src/util/configurable/configurable.h"

#include <array>
#include <vector>

using namespace opendeck::firmware;
using namespace opendeck::firmware::io::microphone;

namespace
{
    class MicrophoneCaptureTest : public ::testing::Test
    {
        protected:
        opendeck::tests::NoOpDatabaseHandlers _handlers;
        database::Builder                     _database;
        Builder                               _builder = Builder(_database.instance());
        Microphone&                           _mic     = _builder.instance();
        HwaTest&                              _hwa     = _builder._hwa;
        k_sem                                 _reading = {};
        k_sem                                 _release = {};
        k_sem                                 _stopped = {};
        k_tid_t                               _owner   = nullptr;

        void SetUp() override
        {
            ASSERT_TRUE(_database.instance().init(_handlers));
            k_sem_init(&_reading, 0, 1);
            k_sem_init(&_release, 0, 1);
            k_sem_init(&_stopped, 0, 1);
            EXPECT_CALL(_hwa, sample_rate()).Times(AnyNumber()).WillRepeatedly(Return(16000));
            Microphone::resume();
        }

        void TearDown() override
        {
            k_sem_give(&_release);
            _mic.deinit();
            Microphone::freeze();
            signaling::clear_registry();
            ConfigHandler.clear();
        }

        void set_setting(Setting setting, uint16_t value)
        {
            constexpr auto SECTION = static_cast<uint8_t>(sys::Config::Section::Microphone::Setting);

            ASSERT_EQ(sys::Config::Status::Ack, ConfigHandler.set(sys::Config::Block::Microphone, SECTION, static_cast<size_t>(setting), value));
        }

        Hwa::ReadResult wait_for_release(uint16_t timeout_ms)
        {
            k_sem_give(&_reading);
            k_sem_take(&_release, K_MSEC(timeout_ms));

            return { Hwa::ReadStatus::Timeout, {} };
        }
    };

    class MicrophoneReportingTest : public MicrophoneCaptureTest
    {
        protected:
        std::array<int16_t, 320>                _samples = {};
        std::vector<signaling::OscSensorSignal> _signals = {};

        void start_capture()
        {
            signaling::subscribe<signaling::OscSensorSignal>(
                [this](const signaling::OscSensorSignal& signal)
                {
                    _signals.push_back(signal);
                });

            EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
            EXPECT_CALL(_hwa, start()).WillRepeatedly(Return(true));
            EXPECT_CALL(_hwa, stop()).WillRepeatedly(Return(true));
            EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t)
                                                      {
                                                          k_sem_give(&_reading);
                                                          k_sem_take(&_release, K_FOREVER);

                                                          return Hwa::ReadResult{ Hwa::ReadStatus::Ok, _samples };
                                                      });
            ASSERT_TRUE(_mic.init());
            ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
        }

        void send_block(int16_t sample)
        {
            _signals.clear();
            _samples.fill(sample);
            k_sem_give(&_release);
            ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
            ASSERT_TRUE(zlibs::utils::signaling::drain());
        }

        template<typename Payload>
        const Payload* payload() const
        {
            for (const auto& signal : _signals)
            {
                if (const auto* value = std::get_if<Payload>(&signal.payload))
                {
                    return value;
                }
            }

            return nullptr;
        }
    };
}    // namespace

TEST_F(MicrophoneCaptureTest, RegistersFactoryDefaultsForEveryPreset)
{
    constexpr auto SECTION  = database::Config::Section::Microphone::Setting;
    auto&          admin    = _database.instance();
    auto&          settings = _builder._database;

    for (size_t preset = 0; preset < admin.supported_presets(); preset++)
    {
        ASSERT_TRUE(admin.set_preset(preset));
        EXPECT_EQ(settings.read(SECTION, Setting::EnableAmplitude), 0);
        EXPECT_EQ(settings.read(SECTION, Setting::EnableFrequency), 0);
        EXPECT_EQ(settings.read(SECTION, Setting::EnableSoundDetection), 0);
        EXPECT_EQ(settings.read(SECTION, Setting::EnableTransientDetection), 0);
        EXPECT_EQ(settings.read(SECTION, Setting::Gain), 0);
        EXPECT_EQ(settings.read(SECTION, Setting::Attack), DEFAULT_ATTACK_MS);
        EXPECT_EQ(settings.read(SECTION, Setting::Release), DEFAULT_RELEASE_MS);
        EXPECT_EQ(settings.read(SECTION, Setting::NoiseGateLevel), 0);
        EXPECT_EQ(settings.read(SECTION, Setting::DetectionLevel), DEFAULT_DETECTION_LEVEL);
        EXPECT_EQ(settings.read(SECTION, Setting::TransientSensitivity), DEFAULT_TRANSIENT_SENSITIVITY);
        EXPECT_EQ(settings.read(SECTION, Setting::ReportInterval), DEFAULT_REPORT_INTERVAL_MS);
        ASSERT_TRUE(settings.update(SECTION, Setting::EnableAmplitude, 1));
        ASSERT_TRUE(settings.update(SECTION, Setting::Release, 5000));
        ASSERT_TRUE(settings.update(SECTION, Setting::NoiseGateLevel, LEVEL_MAX));
    }

    ASSERT_TRUE(admin.factory_reset());

    for (size_t preset = 0; preset < admin.supported_presets(); preset++)
    {
        ASSERT_TRUE(admin.set_preset(preset));
        EXPECT_EQ(settings.read(SECTION, Setting::EnableAmplitude), 0);
        EXPECT_EQ(settings.read(SECTION, Setting::Release), DEFAULT_RELEASE_MS);
        EXPECT_EQ(settings.read(SECTION, Setting::NoiseGateLevel), 0);
    }
}

TEST_F(MicrophoneCaptureTest, ValidatesSettingsBeforeUpdatingTheActivePreset)
{
    constexpr auto BLOCK   = sys::Config::Block::Microphone;
    constexpr auto SECTION = static_cast<uint8_t>(sys::Config::Section::Microphone::Setting);

    struct Range
    {
        Setting  setting;
        uint16_t minimum;
        uint16_t maximum;
    };

    constexpr Range RANGES[] = {
        { Setting::EnableAmplitude, 0, 1 },
        { Setting::EnableFrequency, 0, 1 },
        { Setting::EnableSoundDetection, 0, 1 },
        { Setting::EnableTransientDetection, 0, 1 },
        { Setting::Gain, 0, MAX_GAIN_DB },
        { Setting::Attack, 0, MAX_ATTACK_MS },
        { Setting::Release, 0, MAX_RELEASE_MS },
        { Setting::NoiseGateLevel, 0, LEVEL_MAX },
        { Setting::DetectionLevel, 0, LEVEL_MAX },
        { Setting::TransientSensitivity, 0, MAX_SENSITIVITY },
        { Setting::ReportInterval, MIN_REPORT_INTERVAL_MS, MAX_REPORT_INTERVAL_MS },
    };

    static_assert(std::size(RANGES) == static_cast<size_t>(Setting::Count));

    for (const auto& range : RANGES)
    {
        const auto index = static_cast<size_t>(range.setting);

        SCOPED_TRACE(index);

        uint16_t value = 0;

        ASSERT_EQ(sys::Config::Status::Ack, ConfigHandler.set(BLOCK, SECTION, index, range.minimum));
        ASSERT_EQ(sys::Config::Status::Ack, ConfigHandler.get(BLOCK, SECTION, index, value));
        EXPECT_EQ(range.minimum, value);
        ASSERT_EQ(sys::Config::Status::Ack, ConfigHandler.set(BLOCK, SECTION, index, range.maximum));
        EXPECT_EQ(sys::Config::Status::ErrorWrite, ConfigHandler.set(BLOCK, SECTION, index, range.maximum + 1));

        if (range.minimum > 0)
        {
            EXPECT_EQ(sys::Config::Status::ErrorWrite, ConfigHandler.set(BLOCK, SECTION, index, range.minimum - 1));
        }

        ASSERT_EQ(sys::Config::Status::Ack, ConfigHandler.get(BLOCK, SECTION, index, value));
        EXPECT_EQ(range.maximum, value);
    }
}

TEST_F(MicrophoneCaptureTest, RejectsUnknownSectionsAndSettingIndices)
{
    constexpr auto BLOCK           = sys::Config::Block::Microphone;
    constexpr auto SECTION         = static_cast<uint8_t>(sys::Config::Section::Microphone::Setting);
    constexpr auto INVALID_SECTION = static_cast<uint8_t>(sys::Config::Section::Microphone::Count);
    uint16_t       value           = 0;

    EXPECT_EQ(sys::Config::Status::ErrorNotSupported, ConfigHandler.set(BLOCK, INVALID_SECTION, 0, 1));
    EXPECT_EQ(sys::Config::Status::ErrorNotSupported, ConfigHandler.get(BLOCK, INVALID_SECTION, 0, value));

    for (const auto index : { static_cast<size_t>(Setting::Count), size_t{ 256 } })
    {
        EXPECT_EQ(sys::Config::Status::ErrorWrite, ConfigHandler.set(BLOCK, SECTION, index, 1));
        EXPECT_EQ(sys::Config::Status::ErrorRead, ConfigHandler.get(BLOCK, SECTION, index, value));
    }
}

TEST_F(MicrophoneCaptureTest, StartsAndStopsCaptureWithTheFirstAndLastEnabledGroup)
{
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).Times(1).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t timeout_ms)
                                              {
                                                  return wait_for_release(timeout_ms);
                                              });
    EXPECT_CALL(_hwa, stop()).WillOnce([this]()
                                       {
                                           k_sem_give(&_stopped);

                                           return true;
                                       })
        .WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    EXPECT_NE(0, k_sem_take(&_reading, K_MSEC(100)));
    set_setting(Setting::EnableSoundDetection, 1);
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    set_setting(Setting::EnableFrequency, 1);
    set_setting(Setting::EnableSoundDetection, 0);
    k_sem_give(&_release);
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    set_setting(Setting::EnableFrequency, 0);
    k_sem_give(&_release);
    ASSERT_EQ(0, k_sem_take(&_stopped, K_SECONDS(1)));
}

TEST_F(MicrophoneCaptureTest, ReadsOutputSwitchesBetweenBlocksWithoutASysExWrite)
{
    constexpr auto SECTION  = database::Config::Section::Microphone::Setting;
    auto&          settings = _builder._database;

    ASSERT_TRUE(settings.update(SECTION, Setting::EnableAmplitude, 1));
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t timeout_ms)
                                              {
                                                  return wait_for_release(timeout_ms);
                                              });
    EXPECT_CALL(_hwa, stop()).WillOnce([this]()
                                       {
                                           k_sem_give(&_stopped);

                                           return true;
                                       })
        .WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    ASSERT_TRUE(settings.update(SECTION, Setting::EnableAmplitude, 0));
    k_sem_give(&_release);
    ASSERT_EQ(0, k_sem_take(&_stopped, K_SECONDS(1)));
}

TEST_F(MicrophoneCaptureTest, LoadsCaptureSettingsOnPresetChangeWithoutForcedRefresh)
{
    auto& admin = _database.instance();

    ASSERT_GT(admin.supported_presets(), 1);
    ASSERT_TRUE(admin.set_preset(1));
    ASSERT_TRUE(_builder._database.update(database::Config::Section::Microphone::Setting, Setting::EnableTransientDetection, 1));
    ASSERT_TRUE(admin.set_preset(0));
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t timeout_ms)
                                              {
                                                  return wait_for_release(timeout_ms);
                                              });
    EXPECT_CALL(_hwa, stop()).WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    EXPECT_NE(0, k_sem_take(&_reading, K_MSEC(100)));
    ASSERT_TRUE(admin.set_preset(1));
    signaling::publish(signaling::SystemSignal{
        .system_event = signaling::SystemEvent::PresetChanged,
        .value        = 1,
    });
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
}

TEST_F(MicrophoneCaptureTest, RejectsBackendFailureBeforeStart)
{
    EXPECT_CALL(_hwa, init()).WillOnce(Return(false));
    EXPECT_CALL(_hwa, start()).Times(0);
    EXPECT_CALL(_hwa, read(_)).Times(0);
    EXPECT_FALSE(_mic.init());
}

TEST_F(MicrophoneCaptureTest, RejectsInvalidSampleRateBeforeStart)
{
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, sample_rate()).WillOnce(Return(0));
    EXPECT_CALL(_hwa, start()).Times(0);
    EXPECT_FALSE(_mic.init());
}

TEST_F(MicrophoneCaptureTest, RejectsUnsupportedFrequencyFilterRateBeforeStart)
{
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, sample_rate()).WillOnce(Return(4000));
    EXPECT_CALL(_hwa, start()).Times(0);
    EXPECT_FALSE(_mic.init());
}

TEST_F(MicrophoneCaptureTest, RetriesStartFailureOnTheWorker)
{
    set_setting(Setting::EnableAmplitude, 1);

    InSequence sequence;

    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(false)).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t timeout_ms)
                                              {
                                                  return wait_for_release(timeout_ms);
                                              });
    EXPECT_CALL(_hwa, stop()).WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    _mic.deinit();
}

TEST_F(MicrophoneCaptureTest, ShutdownBeforeInitLeavesBackendIdle)
{
    EXPECT_CALL(_hwa, init()).Times(0);
    EXPECT_CALL(_hwa, start()).Times(0);
    _mic.deinit();
    EXPECT_FALSE(_mic.init());
}

TEST_F(MicrophoneCaptureTest, ReadsBlocksAndTimeoutsOnTheCaptureThread)
{
    set_setting(Setting::EnableAmplitude, 1);
    set_setting(Setting::EnableFrequency, 1);
    set_setting(Setting::Gain, 20);

    int16_t    samples[] = { -100, 100 };
    InSequence sequence;

    EXPECT_CALL(_hwa, init()).WillOnce([caller = k_current_get()]()
                                       {
                                           return caller == k_current_get();
                                       });
    EXPECT_CALL(_hwa, start()).WillOnce([this]()
                                        {
                                            _owner = k_current_get();

                                            return true;
                                        });
    EXPECT_CALL(_hwa, read(Gt(0))).WillOnce(Return(Hwa::ReadResult{ Hwa::ReadStatus::Ok, samples }));
    EXPECT_CALL(_hwa, read(Gt(0))).WillOnce(Return(Hwa::ReadResult{ Hwa::ReadStatus::Timeout, {} }));
    EXPECT_CALL(_hwa, read(Gt(0))).WillRepeatedly([this](uint16_t timeout_ms)
                                                  {
                                                      EXPECT_EQ(_owner, k_current_get());

                                                      return wait_for_release(timeout_ms);
                                                  });
    EXPECT_CALL(_hwa, stop()).WillOnce([caller = k_current_get()]()
                                       {
                                           EXPECT_EQ(caller, k_current_get());

                                           return true;
                                       });
    ASSERT_TRUE(_mic.init());
    ASSERT_TRUE(_mic.init());
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    EXPECT_NE(_owner, k_current_get());
    EXPECT_EQ(samples[0], -1000);
    EXPECT_EQ(samples[1], 1000);
    _mic.deinit();
    _mic.deinit();
}

TEST_F(MicrophoneCaptureTest, StopsAndRestartsAfterReadFailure)
{
    set_setting(Setting::EnableAmplitude, 1);

    InSequence sequence;

    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillOnce(Return(Hwa::ReadResult{ Hwa::ReadStatus::Error, {} }));
    EXPECT_CALL(_hwa, stop()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t timeout_ms)
                                              {
                                                  return wait_for_release(timeout_ms);
                                              });
    EXPECT_CALL(_hwa, stop()).WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    _mic.deinit();
}

TEST_F(MicrophoneCaptureTest, PausesCaptureWhenFrozenAndCanShutdownWhileFrozen)
{
    set_setting(Setting::EnableAmplitude, 1);

    Microphone::freeze();
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, read(_)).WillRepeatedly([this](uint16_t timeout_ms)
                                              {
                                                  return wait_for_release(timeout_ms);
                                              });
    EXPECT_CALL(_hwa, stop()).WillOnce([this]()
                                       {
                                           k_sem_give(&_stopped);

                                           return true;
                                       })
        .WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    EXPECT_NE(0, k_sem_take(&_reading, K_NO_WAIT));
    Microphone::resume();
    ASSERT_EQ(0, k_sem_take(&_reading, K_SECONDS(1)));
    Microphone::freeze();
    k_sem_give(&_release);
    ASSERT_EQ(0, k_sem_take(&_stopped, K_SECONDS(1)));
    _mic.deinit();
}

TEST_F(MicrophoneCaptureTest, CanShutdownBeforeFirstResume)
{
    set_setting(Setting::EnableAmplitude, 1);

    Microphone::freeze();
    EXPECT_CALL(_hwa, init()).WillOnce(Return(true));
    EXPECT_CALL(_hwa, start()).Times(0);
    EXPECT_CALL(_hwa, read(_)).Times(0);
    EXPECT_CALL(_hwa, stop()).WillOnce(Return(true));
    ASSERT_TRUE(_mic.init());
    _mic.deinit();
    EXPECT_FALSE(_mic.init());
}

TEST_F(MicrophoneReportingTest, ReportsEventsImmediatelyBetweenContinuousReports)
{
    set_setting(Setting::EnableAmplitude, 1);
    set_setting(Setting::EnableFrequency, 1);
    set_setting(Setting::EnableSoundDetection, 1);
    set_setting(Setting::EnableTransientDetection, 1);
    set_setting(Setting::ReportInterval, MAX_REPORT_INTERVAL_MS);
    set_setting(Setting::Attack, 0);
    set_setting(Setting::Release, 0);
    start_capture();
    send_block(0);
    ASSERT_EQ(_signals.size(), 3);
    ASSERT_TRUE(payload<signaling::OscSensorMicrophoneAmplitudeSignal>());
    ASSERT_TRUE(payload<signaling::OscSensorMicrophoneFrequencySignal>());

    const auto* initial = payload<signaling::OscSensorMicrophoneSoundSignal>();

    ASSERT_TRUE(initial);
    EXPECT_FALSE(initial->detected);
    send_block(16384);
    ASSERT_EQ(_signals.size(), 2);

    const auto* sound     = payload<signaling::OscSensorMicrophoneSoundSignal>();
    const auto* transient = payload<signaling::OscSensorMicrophoneTransientSignal>();

    ASSERT_TRUE(sound);
    ASSERT_TRUE(transient);
    EXPECT_TRUE(sound->detected);
    // The first loud block raises the noise floor by one PCM unit.
    EXPECT_FLOAT_EQ(transient->strength, (16384.0F - 1.0F) / 32768.0F);
    send_block(16384);
    EXPECT_TRUE(_signals.empty());
    k_msleep(MAX_REPORT_INTERVAL_MS);
    send_block(16384);
    ASSERT_EQ(_signals.size(), 2);

    const auto* amplitude = payload<signaling::OscSensorMicrophoneAmplitudeSignal>();
    const auto* frequency = payload<signaling::OscSensorMicrophoneFrequencySignal>();

    ASSERT_TRUE(amplitude);
    ASSERT_TRUE(frequency);
    EXPECT_FLOAT_EQ(amplitude->rms, 0.5F);
    EXPECT_GT(frequency->bass, 0.0F);
    send_block(0);
    ASSERT_EQ(_signals.size(), 1);

    const auto* silence = payload<signaling::OscSensorMicrophoneSoundSignal>();

    ASSERT_TRUE(silence);
    EXPECT_FALSE(silence->detected);
}

TEST_F(MicrophoneReportingTest, RefreshResendsCurrentStateWithoutReplayingTransient)
{
    set_setting(Setting::EnableAmplitude, 1);
    set_setting(Setting::EnableFrequency, 1);
    set_setting(Setting::EnableSoundDetection, 1);
    set_setting(Setting::EnableTransientDetection, 1);
    set_setting(Setting::ReportInterval, MAX_REPORT_INTERVAL_MS);
    start_capture();
    send_block(0);
    send_block(8192);
    ASSERT_TRUE(payload<signaling::OscSensorMicrophoneTransientSignal>());
    ASSERT_TRUE(signaling::publish(signaling::ForcedRefreshStart{}));
    ASSERT_TRUE(zlibs::utils::signaling::drain());
    send_block(8192);
    ASSERT_EQ(_signals.size(), 3);
    EXPECT_TRUE(payload<signaling::OscSensorMicrophoneAmplitudeSignal>());
    EXPECT_TRUE(payload<signaling::OscSensorMicrophoneFrequencySignal>());
    EXPECT_TRUE(payload<signaling::OscSensorMicrophoneSoundSignal>());
    EXPECT_FALSE(payload<signaling::OscSensorMicrophoneTransientSignal>());
    send_block(8192);
    EXPECT_TRUE(_signals.empty());
}

TEST_F(MicrophoneReportingTest, FrequencyOnlyReportsSilenceWhenGateCloses)
{
    set_setting(Setting::EnableFrequency, 1);
    set_setting(Setting::NoiseGateLevel, 125);
    set_setting(Setting::ReportInterval, MIN_REPORT_INTERVAL_MS);
    start_capture();
    send_block(8192);
    ASSERT_EQ(_signals.size(), 1);

    const auto* open = payload<signaling::OscSensorMicrophoneFrequencySignal>();

    ASSERT_TRUE(open);
    EXPECT_GT(open->bass, 0.0F);
    k_msleep(MIN_REPORT_INTERVAL_MS);
    send_block(1024);
    ASSERT_EQ(_signals.size(), 1);

    const auto* gated = payload<signaling::OscSensorMicrophoneFrequencySignal>();

    ASSERT_TRUE(gated);
    EXPECT_FLOAT_EQ(gated->bass, 0.0F);
    EXPECT_FLOAT_EQ(gated->mid, 0.0F);
    EXPECT_FLOAT_EQ(gated->treble, 0.0F);
    k_msleep(MIN_REPORT_INTERVAL_MS);
    send_block(1024);
    EXPECT_TRUE(_signals.empty());
}

TEST_F(MicrophoneReportingTest, ReenabledGroupPublishesItsInitialStateIndependently)
{
    set_setting(Setting::EnableAmplitude, 1);
    set_setting(Setting::EnableFrequency, 1);
    set_setting(Setting::ReportInterval, MAX_REPORT_INTERVAL_MS);
    start_capture();
    send_block(0);
    ASSERT_EQ(_signals.size(), 2);

    // Settings for the pending read have already been loaded.
    set_setting(Setting::EnableAmplitude, 0);
    send_block(0);
    send_block(0);
    EXPECT_TRUE(_signals.empty());
    set_setting(Setting::EnableAmplitude, 1);
    send_block(0);
    send_block(0);
    ASSERT_EQ(_signals.size(), 1);
    EXPECT_TRUE(payload<signaling::OscSensorMicrophoneAmplitudeSignal>());
}
