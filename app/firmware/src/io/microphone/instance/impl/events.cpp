/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/microphone/instance/impl/events.h"

#include <algorithm>
#include <array>

using namespace opendeck::firmware::io::microphone;

namespace
{
    constexpr uint32_t FULL_SCALE            = 32768;
    constexpr uint16_t HYSTERESIS_DIVISOR    = 10;
    constexpr int64_t  TRANSIENT_COOLDOWN_MS = 100;

    uint16_t transient_rise(uint16_t sensitivity)
    {
        // Interpolate between the minimum RMS rises at 0, 25, 50, 75 and 100 percent.
        constexpr std::array<uint16_t, 5> RISE  = { 8192, 2048, 512, 128, 32 };
        constexpr uint16_t                STEP  = 25;
        const size_t                      index = sensitivity / STEP;

        if (index >= RISE.size() - 1)
        {
            return RISE.back();
        }

        const auto drop = (RISE[index] - RISE[index + 1]) * (sensitivity % STEP) / STEP;

        return static_cast<uint16_t>(RISE[index] - drop);
    }
}    // namespace

Events::Events()
{
    configure({});
}

void Events::configure(const Config& config)
{
    update_config(config);
    reset();
}

void Events::update_config(const Config& config)
{
    const auto level = std::min(config.detection_level, LEVEL_MAX);
    const auto pcm   = static_cast<uint16_t>((level * FULL_SCALE + LEVEL_MAX / 2) / LEVEL_MAX);

    // At 0% any nonzero envelope counts as sound. Silence always clears it.
    _detection_level = std::max<uint16_t>(1, pcm);
    _release_level   = _detection_level - std::max<uint16_t>(1, _detection_level / HYSTERESIS_DIVISOR);
    _transient_rise  = transient_rise(config.transient_sensitivity);
}

void Events::reset()
{
    _next_transient_ms = 0;
    _previous_rms      = 0;
    _have_previous     = false;
    _rising            = false;
    _sound_detected    = false;
}

Events::Result Events::process(const Amplitude::Result& amplitude, int64_t now_ms)
{
    if (amplitude.envelope >= _detection_level)
    {
        _sound_detected = true;
    }
    else if (amplitude.envelope <= _release_level)
    {
        _sound_detected = false;
    }

    Result result         = {};
    result.sound_detected = _sound_detected;

    const auto baseline = std::max(_previous_rms, amplitude.noise_floor);
    const auto rise     = amplitude.rms - baseline;
    const bool rising   = _have_previous && rise >= _transient_rise;

    if (rising && !_rising && now_ms >= _next_transient_ms)
    {
        result.transient_detected = true;
        result.transient_strength = static_cast<uint16_t>(rise);
        _next_transient_ms        = now_ms + TRANSIENT_COOLDOWN_MS;
    }

    _previous_rms  = amplitude.rms;
    _have_previous = true;
    _rising        = rising;

    return result;
}
