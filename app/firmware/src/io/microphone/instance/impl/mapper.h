/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/impl/amplitude.h"
#include "firmware/src/io/microphone/instance/impl/events.h"
#include "firmware/src/io/microphone/instance/impl/frequency.h"
#include "firmware/src/signaling/signaling.h"

#include <optional>

namespace opendeck::firmware::io::microphone
{
    /** @brief Maps microphone measurements to outgoing OSC sensor signals. */
    class Mapper
    {
        public:
        /**
         * @brief Maps RMS, peak, envelope and noise floor to normalized levels.
         *
         * @param amplitude Measurements from one PCM block.
         *
         * @return Amplitude signal on the first report or when a reported level changes.
         */
        std::optional<signaling::OscSensorSignal> amplitude_result(const Amplitude::Result& amplitude);

        /**
         * @brief Maps the three frequency bands to normalized levels.
         *
         * @param frequency Band measurements from one PCM block.
         *
         * @return Frequency signal on the first report or when a band changes.
         */
        std::optional<signaling::OscSensorSignal> frequency_result(const Frequency::Result& frequency);

        /**
         * @brief Maps the current sound detection state.
         *
         * @param detected Whether sound is present.
         *
         * @return Sound signal on the first report or when the state changes.
         */
        std::optional<signaling::OscSensorSignal> sound_result(bool detected);

        /**
         * @brief Maps each detected transient, including consecutive events of equal strength.
         *
         * @param events Detection results for one PCM block.
         *
         * @return Normalized transient strength signal or no signal when there was no transient.
         */
        static std::optional<signaling::OscSensorSignal> transient_result(const Events::Result& events);

        /** @brief Forgets the last amplitude report when the group is disabled. */
        void reset_amplitude();

        /** @brief Forgets the last frequency report when the group is disabled. */
        void reset_frequency();

        /** @brief Forgets the last sound state when detection is disabled. */
        void reset_sound();

        /** @brief Clears duplicate suppression so the next report includes the current state. */
        void reset();

        private:
        std::optional<Amplitude::Result> _last_amplitude = {};
        std::optional<Frequency::Result> _last_frequency = {};
        std::optional<bool>              _last_sound     = {};
    };
}    // namespace opendeck::firmware::io::microphone
