/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"

#include "firmware/src/io/microphone/instance/impl/events.h"

#include <array>

using namespace opendeck::firmware::io::microphone;

TEST(MicrophoneEvents, SoundDetectionUsesEnvelopeWithTenPercentHysteresis)
{
    Events events;

    // The default 12.5% opens at 4096 and closes 409 PCM units lower.
    EXPECT_FALSE(events.process({ .rms = 5000, .envelope = 4095 }, 0).sound_detected);
    EXPECT_TRUE(events.process({ .envelope = 4096 }, 20).sound_detected);
    EXPECT_TRUE(events.process({ .envelope = 3688 }, 40).sound_detected);
    EXPECT_FALSE(events.process({ .envelope = 3687 }, 60).sound_detected);
    EXPECT_FALSE(events.process({ .envelope = 4095 }, 80).sound_detected);
}

TEST(MicrophoneEvents, SoundDetectionHandlesSilenceAndFullScale)
{
    Events events;

    events.configure({ .detection_level = 0 });

    EXPECT_FALSE(events.process({}, 0).sound_detected);
    EXPECT_TRUE(events.process({ .envelope = 1 }, 20).sound_detected);
    EXPECT_FALSE(events.process({}, 40).sound_detected);

    events.configure({ .detection_level = LEVEL_MAX });
    EXPECT_FALSE(events.process({ .envelope = 32767 }, 60).sound_detected);
    EXPECT_TRUE(events.process({ .envelope = 32768 }, 80).sound_detected);
}

TEST(MicrophoneEvents, SensitivitySetsMinimumTransientRise)
{
    constexpr std::array<uint16_t, 5> RISE = { 8192, 2048, 512, 128, 32 };
    constexpr uint16_t                STEP = 25;

    for (size_t i = 0; i < RISE.size(); i++)
    {
        Events events;

        events.configure({ .transient_sensitivity = static_cast<uint16_t>(i * STEP) });
        events.process({}, 0);

        EXPECT_FALSE(events.process({ .rms = static_cast<uint16_t>(RISE[i] - 1) }, 20).transient_detected);
        EXPECT_FALSE(events.process({}, 40).transient_detected);

        const auto result = events.process({ .rms = RISE[i] }, 60);

        EXPECT_TRUE(result.transient_detected);
        EXPECT_EQ(result.transient_strength, RISE[i]);
    }
}

TEST(MicrophoneEvents, EmitsOnePulsePerRiseAndSuppressesEchoesForOneHundredMilliseconds)
{
    Events events;

    EXPECT_FALSE(events.process({ .rms = 900 }, 0).transient_detected);
    EXPECT_TRUE(events.process({ .rms = 1412 }, 20).transient_detected);
    EXPECT_FALSE(events.process({}, 40).transient_detected);

    const auto echo = events.process({ .rms = 2000 }, 80);

    EXPECT_FALSE(echo.transient_detected);
    EXPECT_EQ(echo.transient_strength, 0);
    EXPECT_FALSE(events.process({}, 100).transient_detected);

    const auto next = events.process({ .rms = 700 }, 120);

    EXPECT_TRUE(next.transient_detected);
    EXPECT_EQ(next.transient_strength, 700);
    EXPECT_FALSE(events.process({ .rms = 1400 }, 240).transient_detected);
    EXPECT_FALSE(events.process({ .rms = 1400 }, 260).transient_detected);
}

TEST(MicrophoneEvents, MeasuresTransientRiseAboveBackgroundAndPreviousRms)
{
    Events events;

    events.process({}, 0);

    EXPECT_FALSE(events.process({ .rms = 400, .noise_floor = 500 }, 20).transient_detected);
    EXPECT_FALSE(events.process({ .rms = 1000, .noise_floor = 500 }, 40).transient_detected);

    const auto transient = events.process({ .rms = 1800, .noise_floor = 1200 }, 60);

    EXPECT_TRUE(transient.transient_detected);
    EXPECT_EQ(transient.transient_strength, 600);
}

TEST(MicrophoneEvents, ResetClearsSoundStateAndCooldownButPreservesSettings)
{
    Events             events;
    constexpr uint16_t SENSITIVITY = 100;

    events.configure({ .transient_sensitivity = SENSITIVITY });
    events.process({}, 0);

    const auto active = events.process({ .rms = 32768, .envelope = 4096 }, 20);

    EXPECT_TRUE(active.sound_detected);
    EXPECT_TRUE(active.transient_detected);
    EXPECT_EQ(active.transient_strength, 32768);

    events.reset();

    const auto restarted = events.process({ .rms = 900, .envelope = 4000 }, 40);

    EXPECT_FALSE(restarted.sound_detected);
    EXPECT_FALSE(restarted.transient_detected);
    EXPECT_TRUE(events.process({ .rms = 932 }, 60).transient_detected);
}

TEST(MicrophoneEvents, SensitivityChangesPreserveSoundStateAndTransientBaseline)
{
    Events events;

    EXPECT_TRUE(events.process({ .rms = 4000, .envelope = 4096 }, 0).sound_detected);

    events.update_config({ .transient_sensitivity = MAX_SENSITIVITY });

    const auto result = events.process({ .rms = 4100, .envelope = 3900 }, 20);

    EXPECT_TRUE(result.sound_detected);
    EXPECT_TRUE(result.transient_detected);
    EXPECT_EQ(result.transient_strength, 100);
}

TEST(MicrophoneEvents, ClosedGateReleasesSoundAndSuppressesTransients)
{
    Amplitude                amplitude;
    Events                   events;
    std::array<int16_t, 320> block = {};

    ASSERT_TRUE(amplitude.configure({ .attack_ms = 0, .release_ms = 20, .noise_gate_level = 125 }, 16000));
    events.configure({ .detection_level = 125, .transient_sensitivity = MAX_SENSITIVITY });

    block.fill(8000);
    EXPECT_TRUE(events.process(amplitude.process(block), 0).sound_detected);

    block.fill(0);
    EXPECT_TRUE(events.process(amplitude.process(block), 20).sound_detected);

    block.fill(2000);

    const auto quiet = events.process(amplitude.process(block), 40);

    EXPECT_FALSE(quiet.sound_detected);
    EXPECT_FALSE(quiet.transient_detected);

    block.fill(8000);

    const auto loud = events.process(amplitude.process(block), 60);

    EXPECT_TRUE(loud.sound_detected);
    EXPECT_TRUE(loud.transient_detected);
}
