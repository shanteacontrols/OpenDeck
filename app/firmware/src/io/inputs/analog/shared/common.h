/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/shared/common.h"

#include <array>
#include <cstdint>

namespace opendeck::firmware::io::inputs::analog
{
    /** @brief Number of stable physical-position steps produced by the continuous analog filter. */
    static constexpr uint16_t POSITION_STEP_COUNT = 512;

    /** @brief Maximum stable physical-position value produced by the continuous analog filter. */
    static constexpr uint16_t POSITION_MAX_VALUE = POSITION_STEP_COUNT - 1U;

    /**
     * @brief Frame of raw analog samples, indexed by analog input.
     */
    using Frame = std::array<uint16_t, CONFIG_PROJECT_TARGET_ANALOG_PHYSICAL_COUNT>;

    /**
     * @brief Physical-channel scan mask used to skip disabled analog inputs.
     */
    using ScanMask = std::array<bool, CONFIG_PROJECT_TARGET_ANALOG_PHYSICAL_COUNT>;

    /**
     * @brief Flattened collection of analog-capable inputs.
     */
    class Collection : public io::common::BaseCollection<CONFIG_PROJECT_TARGET_ANALOG_LOGICAL_COUNT>
    {
        public:
        /**
         * @brief Prevents instantiation of this compile-time analog collection descriptor.
         */
        Collection() = delete;
    };

    /**
     * @brief Group indices used with `Collection`.
     */
    enum
    {
        GroupAnalogInputs,
    };

    /**
     * @brief Selects the action emitted by an analog input.
     */
    enum class Type : uint8_t
    {
        PotentiometerControlChange,
        PotentiometerNote,
        Fsr,
        Switch,
        Nrpn7Bit,
        Nrpn14Bit,
        PitchBend,
        ControlChange14Bit,
        Reserved,
        Count
    };

    /**
     * @brief ADC profile used by the analog filter and drivers.
     */
    struct AdcConfig
    {
        /** @brief Lowest raw ADC reading. */
        static constexpr uint16_t ADC_MIN_VALUE = 0;

        /** @brief Highest raw ADC reading. */
        static constexpr uint16_t ADC_MAX_VALUE = 4095;

        /** @brief Lower bound of the force sensor's working range in ADC counts. */
        static constexpr uint16_t FSR_MIN_VALUE = 160;

        /** @brief Upper bound of the force sensor's working range in ADC counts. */
        static constexpr uint16_t FSR_MAX_VALUE = 1360;

        /** @brief Upper bound of the aftertouch range in ADC counts. */
        static constexpr uint16_t AFTERTOUCH_MAX_VALUE = 2400;

        /** @brief ADC threshold for switching a digital input on. */
        static constexpr uint16_t DIGITAL_VALUE_THRESHOLD_ON = 3000;

        /** @brief ADC threshold for switching a digital input off. */
        static constexpr uint16_t DIGITAL_VALUE_THRESHOLD_OFF = 1000;
    };
}    // namespace opendeck::firmware::io::inputs::analog
