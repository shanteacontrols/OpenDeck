/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/microphone/instance/impl/amplitude.h"
#include "firmware/src/io/microphone/instance/impl/rms.h"

#include <algorithm>

using namespace opendeck::firmware::io::microphone;

namespace
{
    // Keep fractional PCM units between blocks so quiet signals can move both trackers.
    constexpr int32_t  SCALE              = 1 << 15;
    constexpr int32_t  FLOOR_RISE_LIMIT   = 64 * SCALE;
    constexpr uint16_t FLOOR_RISE_MS      = 1000;
    constexpr uint16_t FLOOR_FALL_MS      = 100;
    constexpr uint32_t MS_PER_SECOND      = 1000;
    constexpr uint32_t HYSTERESIS_DIVISOR = 10;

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

void Amplitude::update_config(const Config& config)
{
    if (config.noise_gate_level != _config.noise_gate_level)
    {
        _gate_open = false;
    }

    _config = config;
}

void Amplitude::reset()
{
    _envelope    = 0;
    _noise_floor = 0;
    _gate_open   = false;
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

    const auto rms = rms_level(squares, samples.size());

    // Track the ungated input, limiting how far a transient can raise the estimate.
    const int32_t input          = rms * SCALE;
    const int32_t floor_target   = std::min(input, _noise_floor + std::max(_noise_floor / 2, FLOOR_RISE_LIMIT));
    const auto    floor_response = input > _noise_floor ? FLOOR_RISE_MS : FLOOR_FALL_MS;
    _noise_floor                 = smooth(_noise_floor, floor_target, floor_response, _sample_rate, samples.size());

    // Close 10% below the opening level. At zero the gate stays open.
    const auto level = level_to_pcm(_config.noise_gate_level);
    _gate_open       = rms >= (_gate_open ? level - level / HYSTERESIS_DIVISOR : level);

    const int32_t target   = _gate_open ? input : 0;
    const auto    response = target > _envelope ? _config.attack_ms : _config.release_ms;
    _envelope              = smooth(_envelope, target, response, _sample_rate, samples.size());

    return {
        .rms         = static_cast<uint16_t>(_gate_open ? rms : 0),
        .peak        = static_cast<uint16_t>(_gate_open ? peak : 0),
        .envelope    = static_cast<uint16_t>((_envelope + SCALE / 2) / SCALE),
        .noise_floor = static_cast<uint16_t>((_noise_floor + SCALE / 2) / SCALE),
        .gated       = !_gate_open,
    };
}
