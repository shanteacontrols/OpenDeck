/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/instance/impl/deps.h"
#include "firmware/src/io/inputs/digital/drivers/remap.h"

namespace opendeck::firmware::io::inputs::digital
{
    /**
     * @brief Hardware-backed digital subsystem adapter.
     */
    class HwaHw : public Hwa
    {
        public:
        /**
         * @brief Wraps the board's digital input driver.
         *
         * @param driver Digital scanner selected for this board.
         */
        explicit HwaHw(Hwa& driver)
            : _driver(driver)
        {}

        /**
         * @brief Initializes the underlying scanner.
         *
         * @return `true` if the scanner is ready.
         */
        bool init() override
        {
            return _driver.init();
        }

        /**
         * @brief Reads the next digital input frame.
         *
         * @return Sampled frame, or no value if the driver has no new frame.
         */
        std::optional<Frame> read() override
        {
            const auto driver_frame = _driver.read();

            if (!driver_frame.has_value())
            {
                return {};
            }

            Frame frame = {};

            for (size_t i = 0; i < driver_frame.value().size(); i++)
            {
                const auto logical_index = Remap::logical(i);

                if (logical_index < frame.size())
                {
                    frame[logical_index] = driver_frame.value()[i];
                }
            }

            return frame;
        }

        /**
         * @brief Reports how many encoders the driver exposes.
         *
         * @return Number of configured encoders.
         */
        size_t encoder_count() const override
        {
            return _driver.encoder_count();
        }

        /**
         * @brief Maps a switch input to its encoder.
         *
         * @param index Switch index to map.
         *
         * @return Encoder index assigned by the driver.
         */
        size_t switch_to_encoder_index(size_t index) override
        {
            return _driver.switch_to_encoder_index(index);
        }

        /**
         * @brief Resolves one encoder component to its input.
         *
         * @param index Encoder index to resolve.
         * @param component Encoder input to resolve.
         *
         * @return Switch index for the selected component.
         */
        size_t encoder_component_from_encoder(size_t index, EncoderComponent component) override
        {
            return _driver.encoder_component_from_encoder(index, component);
        }

        private:
        Hwa& _driver;
    };
}    // namespace opendeck::firmware::io::inputs::digital
