/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"

#include "firmware/src/io/microphone/instance/impl/events.h"

using namespace opendeck::firmware::io::microphone;

namespace
{
    constexpr uint16_t THRESHOLD  = 100;
    constexpr uint16_t ONSET_RISE = 100;
}    // namespace

TEST(MicrophoneEvents, GateUsesEnvelopeWithSeparateOpeningAndClosingLevels)
{
    Events events;

    constexpr uint16_t OPEN_LEVEL  = 1000;
    constexpr uint16_t CLOSE_LEVEL = 800;

    events.configure({ .threshold = OPEN_LEVEL, .hysteresis = OPEN_LEVEL - CLOSE_LEVEL });

    EXPECT_FALSE(events.process({ .rms = 2000, .envelope = OPEN_LEVEL - 1 }).threshold_active);
    EXPECT_TRUE(events.process({ .envelope = OPEN_LEVEL }).threshold_active);
    EXPECT_TRUE(events.process({ .envelope = CLOSE_LEVEL + 1 }).threshold_active);
    EXPECT_FALSE(events.process({ .envelope = CLOSE_LEVEL }).threshold_active);
    EXPECT_FALSE(events.process({ .envelope = OPEN_LEVEL - 1 }).threshold_active);
}

TEST(MicrophoneEvents, GateHandlesZeroAndOversizedHysteresis)
{
    Events events;

    events.configure({ .threshold = THRESHOLD, .hysteresis = 0 });

    EXPECT_TRUE(events.process({ .envelope = THRESHOLD }).threshold_active);
    EXPECT_TRUE(events.process({ .envelope = THRESHOLD }).threshold_active);
    EXPECT_FALSE(events.process({ .envelope = THRESHOLD - 1 }).threshold_active);

    events.configure({ .threshold = THRESHOLD, .hysteresis = 2 * THRESHOLD });
    EXPECT_TRUE(events.process({ .envelope = THRESHOLD }).threshold_active);
    EXPECT_TRUE(events.process({ .envelope = 1 }).threshold_active);
    EXPECT_FALSE(events.process({}).threshold_active);
}

TEST(MicrophoneEvents, EmitsOnePulsePerRiseAndRearmsAfterAFall)
{
    Events events;

    events.configure({ .onset_rise = ONSET_RISE });

    EXPECT_FALSE(events.process({ .rms = 500 }).onset);
    EXPECT_FALSE(events.process({ .rms = 599 }).onset);

    const auto first = events.process({ .rms = 699 });

    EXPECT_TRUE(first.onset);
    EXPECT_EQ(first.onset_strength, ONSET_RISE);

    const auto continued = events.process({ .rms = 1200 });

    EXPECT_FALSE(continued.onset);
    EXPECT_EQ(continued.onset_strength, 0);
    EXPECT_FALSE(events.process({ .rms = 1200 }).onset);
    EXPECT_FALSE(events.process({ .rms = 200 }).onset);

    const auto next = events.process({ .rms = 700 });

    EXPECT_TRUE(next.onset);
    EXPECT_EQ(next.onset_strength, 500);
}

TEST(MicrophoneEvents, MeasuresRiseAboveTheHigherOfBackgroundAndPreviousRms)
{
    Events events;

    events.configure({ .onset_rise = ONSET_RISE });
    events.process({});

    EXPECT_FALSE(events.process({ .rms = 400, .noise_floor = 500 }).onset);
    EXPECT_FALSE(events.process({ .rms = 550, .noise_floor = 500 }).onset);

    const auto onset = events.process({ .rms = 900, .noise_floor = 600 });

    EXPECT_TRUE(onset.onset);
    EXPECT_EQ(onset.onset_strength, 300);
}

TEST(MicrophoneEvents, ResetClearsGateAndSuppressesStartupOnset)
{
    Events events;

    events.configure({ .threshold = THRESHOLD, .hysteresis = THRESHOLD / 2, .onset_rise = 1 });
    events.process({});

    const auto active = events.process({ .rms = 32768, .envelope = THRESHOLD });

    EXPECT_TRUE(active.threshold_active);
    EXPECT_TRUE(active.onset);
    EXPECT_EQ(active.onset_strength, 32768);

    events.reset();

    const auto restarted = events.process({ .rms = 900, .envelope = 75 });

    EXPECT_FALSE(restarted.threshold_active);
    EXPECT_FALSE(restarted.onset);
    EXPECT_TRUE(events.process({ .rms = 901, .envelope = THRESHOLD }).onset);
}

TEST(MicrophoneEvents, ZeroSettingsDisableDetectorsIndependently)
{
    Events events;

    events.configure({ .threshold = 0 });
    events.process({});

    const auto pulse = events.process({ .rms = 32768, .envelope = 32768 });

    EXPECT_FALSE(pulse.threshold_active);
    EXPECT_TRUE(pulse.onset);

    events.configure({ .onset_rise = 0 });
    events.process({});

    const auto gate = events.process({ .rms = 32768, .envelope = 32768 });

    EXPECT_TRUE(gate.threshold_active);
    EXPECT_FALSE(gate.onset);
    EXPECT_EQ(gate.onset_strength, 0);
}
