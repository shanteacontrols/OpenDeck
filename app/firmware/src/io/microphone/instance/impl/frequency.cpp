/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/microphone/instance/impl/frequency.h"
#include "firmware/src/io/microphone/instance/impl/rms.h"

using namespace opendeck::firmware::io::microphone;

namespace
{
    constexpr uint32_t LOWER_HZ        = 250;
    constexpr uint32_t UPPER_HZ        = 2000;
    constexpr uint32_t MIN_SAMPLE_RATE = 4 * UPPER_HZ;

    // Five fractional sample bits leave room for a full-scale difference
    // multiplied by a ten-bit coefficient in a signed 32-bit register.
    constexpr int32_t SAMPLE_BITS      = 5;
    constexpr int32_t SAMPLE_SCALE     = 1 << SAMPLE_BITS;
    constexpr int32_t COEFFICIENT_BITS = 10;
    constexpr int32_t SCALE            = 1 << COEFFICIENT_BITS;

    int32_t coefficient(uint32_t cutoff, uint32_t rate)
    {
        // Bilinear one-pole filter. For x = pi * cutoff / rate <= pi/4,
        // approximate x / tan(x) by 1 - x^2/3 to compensate frequency warping.
        constexpr uint32_t PI_SCALED   = 3217;
        const int32_t      x           = static_cast<int32_t>((PI_SCALED * cutoff + rate / 2) / rate);
        const int32_t      denominator = SCALE + x - x * x / (3 * SCALE);

        return (2 * x * SCALE + denominator / 2) / denominator;
    }

    uint32_t square(int32_t value)
    {
        // A difference of two filtered samples can exceed signed 16-bit range.
        const auto magnitude = static_cast<uint32_t>(value < 0 ? -value : value);

        return magnitude * magnitude;
    }
}    // namespace

int32_t Frequency::LowPass::update(int32_t midpoint)
{
    // Retain the product's fractional bits so the filter can decay to silence.
    state += (midpoint - (state >> COEFFICIENT_BITS)) * coefficient;

    return (state + SAMPLE_SCALE * SCALE / 2) >> (SAMPLE_BITS + COEFFICIENT_BITS);
}

bool Frequency::configure(uint32_t sample_rate)
{
    reset();

    _lower.coefficient = sample_rate >= MIN_SAMPLE_RATE ? coefficient(LOWER_HZ, sample_rate) : 0;
    _upper.coefficient = _lower.coefficient ? coefficient(UPPER_HZ, sample_rate) : 0;

    return _lower.coefficient != 0;
}

void Frequency::reset()
{
    _previous    = 0;
    _lower.state = 0;
    _upper.state = 0;
}

Frequency::Result Frequency::process(std::span<const int16_t> samples)
{
    if (samples.empty() || !_lower.coefficient)
    {
        return {};
    }

    uint64_t bass   = 0;
    uint64_t mid    = 0;
    uint64_t treble = 0;

    for (const int32_t sample : samples)
    {
        const int32_t midpoint = (sample + _previous) * (SAMPLE_SCALE / 2);
        _previous              = sample;

        const int32_t lower = _lower.update(midpoint);
        const int32_t upper = _upper.update(midpoint);

        bass += square(lower);
        mid += square(upper - lower);
        treble += square(sample - upper);
    }

    return { rms_level(bass, samples.size()), rms_level(mid, samples.size()), rms_level(treble, samples.size()) };
}
