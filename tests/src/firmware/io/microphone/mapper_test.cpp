/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"

#include "firmware/src/io/microphone/instance/impl/mapper.h"

using namespace opendeck::firmware;
using namespace opendeck::firmware::io::microphone;

TEST(MicrophoneMapper, NormalizesAmplitudeAndReportsChangesToIndividualLevels)
{
    Mapper            mapper;
    Amplitude::Result levels = { .rms = 16384, .peak = 32768, .envelope = 8192, .noise_floor = 4096 };

    const auto result = mapper.amplitude_result(levels);

    ASSERT_TRUE(result);
    EXPECT_EQ(result->direction, signaling::SignalDirection::Out);

    const auto* payload = std::get_if<signaling::OscSensorMicrophoneAmplitudeSignal>(&result->payload);

    ASSERT_NE(payload, nullptr);
    EXPECT_FLOAT_EQ(payload->rms, 0.5F);
    EXPECT_FLOAT_EQ(payload->peak, 1.0F);
    EXPECT_FLOAT_EQ(payload->envelope, 0.25F);
    EXPECT_FLOAT_EQ(payload->noise_floor, 0.125F);
    EXPECT_FALSE(mapper.amplitude_result(levels));

    levels.rms--;
    EXPECT_TRUE(mapper.amplitude_result(levels));
    levels.peak--;
    EXPECT_TRUE(mapper.amplitude_result(levels));
    levels.envelope--;
    EXPECT_TRUE(mapper.amplitude_result(levels));
    levels.noise_floor--;
    EXPECT_TRUE(mapper.amplitude_result(levels));

    levels.gated = true;

    EXPECT_FALSE(mapper.amplitude_result(levels));
}

TEST(MicrophoneMapper, NormalizesBandsAndReportsReturnToSilenceOnce)
{
    Mapper            mapper;
    Frequency::Result bands = { .bass = 32768, .mid = 16384, .treble = 8192 };

    const auto result = mapper.frequency_result(bands);

    ASSERT_TRUE(result);
    EXPECT_EQ(result->direction, signaling::SignalDirection::Out);

    const auto* payload = std::get_if<signaling::OscSensorMicrophoneFrequencySignal>(&result->payload);

    ASSERT_NE(payload, nullptr);
    EXPECT_FLOAT_EQ(payload->bass, 1.0F);
    EXPECT_FLOAT_EQ(payload->mid, 0.5F);
    EXPECT_FLOAT_EQ(payload->treble, 0.25F);
    EXPECT_FALSE(mapper.frequency_result(bands));

    bands.bass = 0;

    EXPECT_TRUE(mapper.frequency_result(bands));

    bands.mid = 0;

    EXPECT_TRUE(mapper.frequency_result(bands));

    bands.treble = 0;

    EXPECT_TRUE(mapper.frequency_result(bands));
    EXPECT_FALSE(mapper.frequency_result({}));
}

TEST(MicrophoneMapper, ReportsInitialSoundStateAndBothTransitions)
{
    Mapper mapper;

    for (const bool detected : { false, true, false })
    {
        const auto result = mapper.sound_result(detected);

        ASSERT_TRUE(result);
        EXPECT_EQ(result->direction, signaling::SignalDirection::Out);

        const auto* payload = std::get_if<signaling::OscSensorMicrophoneSoundSignal>(&result->payload);

        ASSERT_NE(payload, nullptr);
        EXPECT_EQ(payload->detected, detected);
        EXPECT_FALSE(mapper.sound_result(detected));
    }
}

TEST(MicrophoneMapper, ReportsEveryTransientEvenWhenStrengthIsUnchanged)
{
    Events::Result events = { .transient_detected = true, .transient_strength = 8192 };

    for (size_t i = 0; i < 2; i++)
    {
        const auto result = Mapper::transient_result(events);

        ASSERT_TRUE(result);
        EXPECT_EQ(result->direction, signaling::SignalDirection::Out);

        const auto* payload = std::get_if<signaling::OscSensorMicrophoneTransientSignal>(&result->payload);

        ASSERT_NE(payload, nullptr);
        EXPECT_FLOAT_EQ(payload->strength, 0.25F);
    }

    events.transient_detected = false;

    EXPECT_FALSE(Mapper::transient_result(events));
}

TEST(MicrophoneMapper, ResetAllowsUnchangedStateToBeReportedAgain)
{
    Mapper mapper;

    EXPECT_TRUE(mapper.amplitude_result({}));
    EXPECT_TRUE(mapper.frequency_result({}));
    EXPECT_TRUE(mapper.sound_result(false));
    EXPECT_FALSE(mapper.amplitude_result({}));
    EXPECT_FALSE(mapper.frequency_result({}));
    EXPECT_FALSE(mapper.sound_result(false));

    mapper.reset();

    EXPECT_TRUE(mapper.amplitude_result({}));
    EXPECT_TRUE(mapper.frequency_result({}));
    EXPECT_TRUE(mapper.sound_result(false));
}
