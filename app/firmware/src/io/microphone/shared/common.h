/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

namespace opendeck::firmware::io::microphone
{
    /** @brief Identifies microphone settings. All four OSC output groups default to disabled. */
    enum class Setting : uint8_t
    {
        EnableAmplitude,             ///< Report RMS, peak, envelope and noise floor together.
        EnableFrequency,             ///< Report bass, mid and treble together.
        EnableSoundDetection,        ///< Report changes in sound presence.
        EnableTransientDetection,    ///< Report the strength of each detected transient.
        Gain,                        ///< Input gain in dB, from 0 to 40. Defaults to 0.
        Attack,                      ///< Envelope attack in milliseconds, from 0 to 1000.
        Release,                     ///< Envelope release in milliseconds, from 0 to 5000.
        NoiseGateLevel,              ///< RMS gate level in tenths of a percent of full scale. Zero disables gating.
        DetectionLevel,              ///< Sound detection level in tenths of a percent of full scale.
        TransientSensitivity,        ///< Sensitivity from 0 to 100 percent. Higher values detect smaller rises.
        ReportInterval,              ///< Continuous OSC report interval in milliseconds, from 20 to 1000.
        Count
    };

    /** @brief Full-scale level in tenths of a percent. */
    constexpr inline uint16_t LEVEL_MAX = 1000;

    /** @brief Maximum input gain in decibels. */
    constexpr inline uint16_t MAX_GAIN_DB = 40;

    /** @brief Maximum envelope attack in milliseconds. */
    constexpr inline uint16_t MAX_ATTACK_MS = 1000;

    /** @brief Maximum envelope release in milliseconds. */
    constexpr inline uint16_t MAX_RELEASE_MS = 5000;

    /** @brief Maximum transient sensitivity in percent. */
    constexpr inline uint16_t MAX_SENSITIVITY = 100;

    /** @brief Minimum continuous OSC report interval in milliseconds. */
    constexpr inline uint16_t MIN_REPORT_INTERVAL_MS = 20;

    /** @brief Maximum continuous OSC report interval in milliseconds. */
    constexpr inline uint16_t MAX_REPORT_INTERVAL_MS = 1000;

    /** @brief Default envelope attack in milliseconds. */
    constexpr inline uint16_t DEFAULT_ATTACK_MS = 10;

    /** @brief Default envelope release in milliseconds. */
    constexpr inline uint16_t DEFAULT_RELEASE_MS = 200;

    /** @brief Default sound detection level of 12.5% of full scale. */
    constexpr inline uint16_t DEFAULT_DETECTION_LEVEL = 125;

    /** @brief Default transient sensitivity in percent. */
    constexpr inline uint16_t DEFAULT_TRANSIENT_SENSITIVITY = 50;

    /** @brief Default continuous OSC report interval in milliseconds. */
    constexpr inline uint16_t DEFAULT_REPORT_INTERVAL_MS = 20;
}    // namespace opendeck::firmware::io::microphone
