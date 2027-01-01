/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/microphone/instance/impl/events.h"

#include <algorithm>

using namespace opendeck::firmware::io::microphone;

void Events::configure(const Config& config)
{
    _config            = config;
    _config.hysteresis = std::min(config.hysteresis, config.threshold);

    reset();
}

void Events::reset()
{
    _previous_rms     = 0;
    _have_previous    = false;
    _rising           = false;
    _threshold_active = false;
}

Events::Result Events::process(const Amplitude::Result& amplitude)
{
    if (_config.threshold && amplitude.envelope >= _config.threshold)
    {
        _threshold_active = true;
    }
    else if (amplitude.envelope <= _config.threshold - _config.hysteresis)
    {
        _threshold_active = false;
    }

    Result result           = {};
    result.threshold_active = _threshold_active;

    const auto baseline = std::max(_previous_rms, amplitude.noise_floor);
    const auto rise     = amplitude.rms - baseline;
    const bool rising   = _have_previous && _config.onset_rise && rise >= _config.onset_rise;

    if (rising && !_rising)
    {
        result.onset          = true;
        result.onset_strength = static_cast<uint16_t>(rise);
    }

    _previous_rms  = amplitude.rms;
    _have_previous = true;
    _rising        = rising;

    return result;
}
