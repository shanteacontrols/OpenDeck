/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tests/shared/common.h"

#include "firmware/src/io/microphone/instance/impl/gain.h"

#include <cmath>

using namespace opendeck::firmware::io::microphone;

TEST(MicrophoneGain, ZeroDecibelsPreservesEverySample)
{
    constexpr std::array<int16_t, 5> INPUT   = { INT16_MIN, -1, 0, 1, INT16_MAX };
    auto                             samples = INPUT;

    apply_gain(samples, 0);
    EXPECT_EQ(samples, INPUT);
}

TEST(MicrophoneGain, TracksEachDecibelStepWithSymmetricRounding)
{
    for (uint16_t db = 0; db <= MAX_GAIN_DB; db++)
    {
        SCOPED_TRACE(db);

        int16_t samples[] = { -300, 0, 300 };

        apply_gain(samples, db);
        EXPECT_EQ(samples[0], -samples[2]);
        EXPECT_EQ(samples[1], 0);
        EXPECT_NEAR(samples[2], 300 * std::pow(10.0, db / 20.0), 1.0);
    }
}

TEST(MicrophoneGain, SaturatesAtBothLimitsWithoutWrapping)
{
    constexpr std::array<int16_t, 8> EXPECTED = { INT16_MIN, INT16_MIN, -32700, -100, 100, 32700, INT16_MAX, INT16_MAX };

    for (const uint16_t db : { MAX_GAIN_DB, static_cast<uint16_t>(UINT16_MAX) })
    {
        std::array<int16_t, 8> samples = { INT16_MIN, -328, -327, -1, 1, 327, 328, INT16_MAX };

        apply_gain(samples, db);
        EXPECT_EQ(samples, EXPECTED);
    }
}
