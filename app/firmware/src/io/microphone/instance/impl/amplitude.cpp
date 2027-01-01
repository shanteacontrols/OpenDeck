/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/microphone/instance/impl/amplitude.h"

#include <algorithm>

using namespace opendeck::firmware::io::microphone;

namespace
{
    // Keep fractional PCM units between blocks so quiet signals can move both trackers.
    constexpr int32_t  SCALE            = 1 << 15;
    constexpr int32_t  FLOOR_RISE_LIMIT = 64 * SCALE;
    constexpr uint16_t FLOOR_RISE_MS    = 1000;
    constexpr uint16_t FLOOR_FALL_MS    = 100;
    constexpr uint32_t MS_PER_SECOND    = 1000;

    uint16_t integer_sqrt(uint32_t mean_square)
    {
        // Test one bit at a time, including the magnitude of INT16_MIN.
        constexpr uint32_t MAX_MAGNITUDE = 1U << 15;
        uint32_t           root          = 0;

        for (uint32_t bit = MAX_MAGNITUDE; bit != 0; bit >>= 1)
        {
            const uint32_t candidate = root | bit;

            if (candidate * candidate <= mean_square)
            {
                root = candidate;
            }
        }

        return static_cast<uint16_t>(root);
    }

    int32_t smooth(int32_t current, int32_t target, uint16_t time_ms, uint32_t rate, size_t count)
    {
        // One-pole filter with weight dt / (time constant + dt).
        const int64_t duration = static_cast<int64_t>(count) * MS_PER_SECOND;
        const int64_t period   = static_cast<int64_t>(time_ms) * rate;

        return current + static_cast<int32_t>((target - current) * duration / (period + duration));
    }
}    // namespace

bool Amplitude::configure(const Config& config, uint32_t sample_rate)
{
    _config      = config;
    _sample_rate = sample_rate;

    reset();

    return _sample_rate != 0;
}

void Amplitude::reset()
{
    _envelope    = 0;
    _noise_floor = 0;
}

Amplitude::Result Amplitude::process(std::span<const int16_t> samples)
{
    if (samples.empty() || !_sample_rate)
    {
        return {};
    }

    uint64_t squares = 0;
    uint16_t peak    = 0;

    for (const int32_t sample : samples)
    {
        squares += static_cast<uint32_t>(sample * sample);
        peak = std::max(peak, static_cast<uint16_t>(sample < 0 ? -sample : sample));
    }

    const uint16_t rms      = integer_sqrt(static_cast<uint32_t>(squares / samples.size()));
    const int32_t  target   = rms * SCALE;
    const auto     response = target > _envelope ? _config.attack_ms : _config.release_ms;
    _envelope               = smooth(_envelope, target, response, _sample_rate, samples.size());

    // Limit upward steps so a single loud transient cannot set the background level.
    const int32_t floor_target   = std::min(target, _noise_floor + std::max(_noise_floor / 2, FLOOR_RISE_LIMIT));
    const auto    floor_response = target > _noise_floor ? FLOOR_RISE_MS : FLOOR_FALL_MS;
    _noise_floor                 = smooth(_noise_floor, floor_target, floor_response, _sample_rate, samples.size());

    return { rms, peak, static_cast<uint16_t>((_envelope + SCALE / 2) / SCALE), static_cast<uint16_t>((_noise_floor + SCALE / 2) / SCALE) };
}
