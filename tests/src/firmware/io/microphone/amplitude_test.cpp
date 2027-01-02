/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"

#include "firmware/src/io/microphone/instance/impl/amplitude.h"

#include <array>

using namespace opendeck::firmware::io::microphone;

namespace
{
    constexpr uint32_t SAMPLE_RATE   = 16000;
    constexpr size_t   BLOCK_SAMPLES = 320;
    using Block                      = std::array<int16_t, BLOCK_SAMPLES>;
}    // namespace

TEST(MicrophoneAmplitude, MeasuresPeakAndRmsIndependently)
{
    Amplitude         amplitude;
    constexpr int16_t SAMPLES[] = { -800, 0, 0, 0 };

    ASSERT_TRUE(amplitude.configure({}, SAMPLE_RATE));

    const auto result = amplitude.process(SAMPLES);

    EXPECT_EQ(result.peak, 800);
    EXPECT_EQ(result.rms, 400);
}

TEST(MicrophoneAmplitude, HandlesBothLimitsWithoutOverflow)
{
    Amplitude amplitude;
    Block     block = {};

    ASSERT_TRUE(amplitude.configure({ 0, 0 }, SAMPLE_RATE));
    block.fill(INT16_MIN);

    const auto negative = amplitude.process(block);

    EXPECT_EQ(negative.peak, 32768);
    EXPECT_EQ(negative.rms, 32768);
    EXPECT_EQ(negative.envelope, 32768);

    block.fill(INT16_MAX);

    const auto positive = amplitude.process(block);

    EXPECT_EQ(positive.peak, 32767);
    EXPECT_EQ(positive.rms, 32767);
    EXPECT_EQ(positive.envelope, 32767);

    block.fill(0);
    EXPECT_EQ(amplitude.process(block).envelope, 0);
}

TEST(MicrophoneAmplitude, UsesSeparateAttackAndReleaseTimes)
{
    constexpr int16_t LEVEL = 1650;
    Amplitude         amplitude;
    Block             block = {};

    ASSERT_TRUE(amplitude.configure({}, SAMPLE_RATE));
    block.fill(LEVEL);
    EXPECT_EQ(amplitude.process(block).envelope, 1100);

    block.fill(0);
    EXPECT_EQ(amplitude.process(block).envelope, 1000);
}

TEST(MicrophoneAmplitude, ScalesTimingWithBlockDuration)
{
    constexpr int16_t LEVEL = 1200;
    Amplitude         amplitude;
    Block             block = {};

    block.fill(LEVEL);

    ASSERT_TRUE(amplitude.configure({ 20, 20 }, SAMPLE_RATE));
    EXPECT_EQ(amplitude.process(block).envelope, 600);
    ASSERT_TRUE(amplitude.configure({ 20, 20 }, SAMPLE_RATE / 2));
    EXPECT_EQ(amplitude.process(block).envelope, 800);

    amplitude.reset();
    EXPECT_EQ(amplitude.process(std::span(block).first(BLOCK_SAMPLES / 2)).envelope, 600);
}

TEST(MicrophoneAmplitude, IgnoresEmptyBlocksAndInvalidConfiguration)
{
    constexpr int16_t LEVEL = 1000;
    Amplitude         amplitude;
    Block             block = {};

    block.fill(LEVEL);

    EXPECT_FALSE(amplitude.configure({}, 0));
    EXPECT_EQ(amplitude.process(block).peak, 0);
    ASSERT_TRUE(amplitude.configure({ 20, 20 }, SAMPLE_RATE));
    EXPECT_EQ(amplitude.process(block).envelope, 500);
    EXPECT_EQ(amplitude.process({}).rms, 0);
    EXPECT_EQ(amplitude.process(block).envelope, 750);
}

TEST(MicrophoneAmplitude, TracksQuietBackgroundAndLimitsTransientResponse)
{
    constexpr size_t  SETTLING_BLOCKS = 300;
    constexpr int16_t BACKGROUND      = 40;
    Amplitude         amplitude;
    Block             block = {};

    ASSERT_TRUE(amplitude.configure({}, SAMPLE_RATE));
    EXPECT_EQ(amplitude.process(block).noise_floor, 0);

    block.fill(BACKGROUND);

    for (size_t i = 0; i < SETTLING_BLOCKS; i++)
    {
        amplitude.process(block);
    }

    EXPECT_EQ(amplitude.process(block).noise_floor, BACKGROUND);
    block.fill(INT16_MAX);

    const auto spike = amplitude.process(block);

    EXPECT_LE(spike.noise_floor, BACKGROUND + 2);
    EXPECT_GT(spike.envelope, 20000);

    block.fill(0);
    EXPECT_LT(amplitude.process(block).noise_floor, BACKGROUND);

    amplitude.reset();

    const auto silence = amplitude.process(block);

    EXPECT_EQ(silence.noise_floor, 0);
    EXPECT_EQ(silence.envelope, 0);
}

TEST(MicrophoneAmplitude, ResponseChangesPreserveEnvelopeAndNoiseFloor)
{
    Amplitude amplitude;
    Block     block = {};

    block.fill(10000);
    ASSERT_TRUE(amplitude.configure({ .attack_ms = 0 }, SAMPLE_RATE));

    for (size_t i = 0; i < 20; i++)
    {
        amplitude.process(block);
    }

    amplitude.update_config({ .release_ms = 20 });
    block.fill(0);

    const auto result = amplitude.process(block);

    EXPECT_EQ(result.envelope, 5000);
    EXPECT_GT(result.noise_floor, 0);
}

TEST(MicrophoneAmplitude, ManualGateUsesBlockRmsAndOpensAtTheConfiguredLevel)
{
    Amplitude amplitude;
    Block     block = {};

    ASSERT_TRUE(amplitude.configure({ .noise_gate_level = 125 }, SAMPLE_RATE));

    block.fill(4096);

    const auto open = amplitude.process(block);

    EXPECT_FALSE(open.gated);
    EXPECT_EQ(open.rms, 4096);
    EXPECT_GT(open.envelope, 0);

    block.fill(3600);

    block.front()     = 4200;
    const auto closed = amplitude.process(block);

    EXPECT_TRUE(closed.gated);
    EXPECT_EQ(closed.rms, 0);
    EXPECT_EQ(closed.peak, 0);
    EXPECT_GT(closed.envelope, 0);
    EXPECT_LT(closed.envelope, open.envelope);
    EXPECT_GT(closed.noise_floor, open.noise_floor);

    amplitude.update_config({ .noise_gate_level = 0 });

    const auto bypass = amplitude.process(block);

    EXPECT_FALSE(bypass.gated);
    EXPECT_EQ(bypass.peak, 4200);
    EXPECT_EQ(bypass.rms, 3602);
}

TEST(MicrophoneAmplitude, ManualGateSupportsZeroAndFullScale)
{
    Amplitude amplitude;
    Block     block = {};

    ASSERT_TRUE(amplitude.configure({ .noise_gate_level = 0 }, SAMPLE_RATE));
    EXPECT_FALSE(amplitude.process(block).gated);

    amplitude.update_config({ .noise_gate_level = LEVEL_MAX });
    block.fill(INT16_MAX);
    EXPECT_TRUE(amplitude.process(block).gated);

    block.fill(INT16_MIN);
    EXPECT_FALSE(amplitude.process(block).gated);
}

TEST(MicrophoneAmplitude, ManualGateClosesBelowNinetyPercentAndRequiresFullLevelToReopen)
{
    Amplitude amplitude;
    Block     block = {};

    ASSERT_TRUE(amplitude.configure({ .noise_gate_level = 125 }, SAMPLE_RATE));

    block.fill(4095);
    EXPECT_TRUE(amplitude.process(block).gated);
    block.fill(4096);
    EXPECT_FALSE(amplitude.process(block).gated);
    block.fill(3687);
    EXPECT_FALSE(amplitude.process(block).gated);
    block.fill(3686);
    EXPECT_TRUE(amplitude.process(block).gated);
    block.fill(4095);
    EXPECT_TRUE(amplitude.process(block).gated);
    block.fill(4096);
    EXPECT_FALSE(amplitude.process(block).gated);
}

TEST(MicrophoneAmplitude, ClosedGateFeedsSilenceThroughConfiguredRelease)
{
    Amplitude amplitude;
    Block     block = {};

    ASSERT_TRUE(amplitude.configure({ .attack_ms = 0, .release_ms = 20, .noise_gate_level = 125 }, SAMPLE_RATE));
    block.fill(8000);
    EXPECT_EQ(amplitude.process(block).envelope, 8000);
    block.fill(2000);
    EXPECT_EQ(amplitude.process(block).envelope, 4000);
    EXPECT_EQ(amplitude.process(block).envelope, 2000);

    amplitude.update_config({ .release_ms = 0, .noise_gate_level = 125 });
    EXPECT_EQ(amplitude.process(block).envelope, 0);
}
