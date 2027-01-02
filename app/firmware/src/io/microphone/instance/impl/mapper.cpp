/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#include "firmware/src/io/microphone/instance/impl/mapper.h"
#include "firmware/src/io/microphone/instance/impl/rms.h"

#include <algorithm>

using namespace opendeck::firmware;
using namespace opendeck::firmware::io::microphone;

namespace
{
    float normalize(uint16_t magnitude)
    {
        constexpr auto FULL_SCALE = level_to_pcm(LEVEL_MAX);

        return static_cast<float>(std::min(magnitude, FULL_SCALE)) / static_cast<float>(FULL_SCALE);
    }
}    // namespace

std::optional<signaling::OscSensorSignal> Mapper::amplitude_result(const Amplitude::Result& amplitude)
{
    if (_last_amplitude && _last_amplitude->rms == amplitude.rms && _last_amplitude->peak == amplitude.peak &&
        _last_amplitude->envelope == amplitude.envelope && _last_amplitude->noise_floor == amplitude.noise_floor)
    {
        return {};
    }

    _last_amplitude = amplitude;

    return signaling::OscSensorSignal{
        .payload = signaling::OscSensorMicrophoneAmplitudeSignal{
            .rms         = normalize(amplitude.rms),
            .peak        = normalize(amplitude.peak),
            .envelope    = normalize(amplitude.envelope),
            .noise_floor = normalize(amplitude.noise_floor),
        },
        .direction = signaling::SignalDirection::Out,
    };
}

std::optional<signaling::OscSensorSignal> Mapper::frequency_result(const Frequency::Result& frequency)
{
    if (_last_frequency && _last_frequency->bass == frequency.bass && _last_frequency->mid == frequency.mid &&
        _last_frequency->treble == frequency.treble)
    {
        return {};
    }

    _last_frequency = frequency;

    return signaling::OscSensorSignal{
        .payload = signaling::OscSensorMicrophoneFrequencySignal{
            .bass   = normalize(frequency.bass),
            .mid    = normalize(frequency.mid),
            .treble = normalize(frequency.treble),
        },
        .direction = signaling::SignalDirection::Out,
    };
}

std::optional<signaling::OscSensorSignal> Mapper::sound_result(bool detected)
{
    if (_last_sound == detected)
    {
        return {};
    }

    _last_sound = detected;

    return signaling::OscSensorSignal{
        .payload = signaling::OscSensorMicrophoneSoundSignal{
            .detected = detected,
        },
        .direction = signaling::SignalDirection::Out,
    };
}

std::optional<signaling::OscSensorSignal> Mapper::transient_result(const Events::Result& events)
{
    if (!events.transient_detected)
    {
        return {};
    }

    return signaling::OscSensorSignal{
        .payload = signaling::OscSensorMicrophoneTransientSignal{
            .strength = normalize(events.transient_strength),
        },
        .direction = signaling::SignalDirection::Out,
    };
}

void Mapper::reset_amplitude()
{
    _last_amplitude.reset();
}

void Mapper::reset_frequency()
{
    _last_frequency.reset();
}

void Mapper::reset_sound()
{
    _last_sound.reset();
}

void Mapper::reset()
{
    reset_amplitude();
    reset_frequency();
    reset_sound();
}
