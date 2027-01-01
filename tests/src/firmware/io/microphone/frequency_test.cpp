/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"

#include "firmware/src/io/microphone/instance/impl/frequency.h"

#include <array>
#include <cmath>
#include <numbers>

using namespace opendeck::firmware::io::microphone;

namespace
{
    constexpr uint32_t SAMPLE_RATE       = 16000;
    constexpr uint32_t SECOND_RATE       = 48000;
    constexpr size_t   BLOCKS_PER_SECOND = 50;
    constexpr int16_t  TONE_PEAK         = 12000;
    constexpr uint32_t BASS_HZ           = 100;
    constexpr uint32_t MID_HZ            = 750;
    constexpr uint32_t TREBLE_HZ         = 6000;
    constexpr uint32_t LOWER_HZ          = 250;
    constexpr uint32_t UPPER_HZ          = 2000;

    using Block = std::array<int16_t, SAMPLE_RATE / BLOCKS_PER_SECOND>;

    Frequency::Result measure_tone(uint32_t rate, uint32_t hz)
    {
        Frequency                                            frequency;
        std::array<int16_t, SECOND_RATE / BLOCKS_PER_SECOND> storage = {};
        auto                                                 samples = std::span(storage).first(rate / BLOCKS_PER_SECOND);

        EXPECT_TRUE(frequency.configure(rate));

        for (size_t i = 0; i < samples.size(); i++)
        {
            const auto phase = 2 * std::numbers::pi * hz * static_cast<double>(i) / rate;
            samples[i]       = static_cast<int16_t>(std::lround(TONE_PEAK * std::sin(phase)));
        }

        // All test tones complete an integer number of cycles in 20 ms.
        frequency.process(samples);

        return frequency.process(samples);
    }
}    // namespace

TEST(MicrophoneFrequency, SeparatesTonesAtDifferentSampleRates)
{
    for (const auto rate : { SAMPLE_RATE, SECOND_RATE })
    {
        const auto low    = measure_tone(rate, BASS_HZ);
        const auto middle = measure_tone(rate, MID_HZ);
        const auto high   = measure_tone(rate, TREBLE_HZ);

        EXPECT_GT(low.bass, 2 * low.mid);
        EXPECT_GT(low.bass, 2 * low.treble);
        EXPECT_GT(middle.mid, 2 * middle.bass);
        EXPECT_GT(middle.mid, 2 * middle.treble);
        EXPECT_GT(high.treble, 2 * high.mid);
        EXPECT_GT(high.treble, 2 * high.bass);
    }
}

TEST(MicrophoneFrequency, MeasuresHalfPowerAtFilterCutoffs)
{
    // At -3 dB the filtered sine's RMS is half the input peak.
    constexpr int TOLERANCE = TONE_PEAK / 100;

    for (const auto rate : { SAMPLE_RATE, SECOND_RATE })
    {
        EXPECT_NEAR(measure_tone(rate, LOWER_HZ).bass, TONE_PEAK / 2.0, TOLERANCE);
        EXPECT_NEAR(measure_tone(rate, UPPER_HZ).treble, TONE_PEAK / 2.0, TOLERANCE);
    }
}

TEST(MicrophoneFrequency, KeepsHistoryAcrossBlocksUntilReset)
{
    Frequency frequency;
    Block     block = {};

    ASSERT_TRUE(frequency.configure(SAMPLE_RATE));

    block.back() = INT16_MAX;

    frequency.process(block);
    frequency.process({});
    block.fill(0);

    const auto tail = frequency.process(block);

    EXPECT_GT(tail.bass, 0);
    EXPECT_GT(tail.mid, 0);
    EXPECT_GT(tail.treble, 0);

    block.back() = INT16_MAX;

    frequency.process(block);
    frequency.reset();
    block.fill(0);

    const auto silence = frequency.process(block);

    EXPECT_EQ(silence.bass, 0);
    EXPECT_EQ(silence.mid, 0);
    EXPECT_EQ(silence.treble, 0);
}

TEST(MicrophoneFrequency, HandlesFullScaleAndWideTransients)
{
    Frequency frequency;
    Block     block = {};

    block.fill(INT16_MIN);
    ASSERT_TRUE(frequency.configure(SAMPLE_RATE));
    frequency.process(block);

    const auto dc = frequency.process(block);

    EXPECT_EQ(dc.bass, 32768);
    EXPECT_EQ(dc.mid, 0);
    EXPECT_EQ(dc.treble, 0);

    constexpr int16_t STEP[] = { INT16_MAX };

    EXPECT_EQ(frequency.process(STEP).treble, 32768);

    for (size_t i = 0; i < block.size(); i++)
    {
        block[i] = i % 2 ? INT16_MAX : INT16_MIN;
    }

    frequency.process(block);
    EXPECT_GE(frequency.process(block).treble, 32767);
}

TEST(MicrophoneFrequency, RejectsUnsupportedRatesAndClearsOldConfiguration)
{
    Frequency          frequency;
    constexpr int16_t  SAMPLE[] = { INT16_MAX };
    constexpr uint32_t MIN_RATE = 8000;

    EXPECT_EQ(frequency.process(SAMPLE).bass, 0);
    EXPECT_FALSE(frequency.configure(0));
    ASSERT_TRUE(frequency.configure(MIN_RATE));
    EXPECT_GT(frequency.process(SAMPLE).bass, 0);
    EXPECT_FALSE(frequency.configure(MIN_RATE - 1));
    EXPECT_EQ(frequency.process(SAMPLE).bass, 0);
}
