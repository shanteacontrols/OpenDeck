/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/basic/shared/deps.h"
#include "firmware/src/io/inputs/digital/instance/impl/frame_store.h"

namespace opendeck::firmware::io::inputs::digital::basic
{
    /**
     * @brief Hardware-backed switch backend that reads state from the shared frame store.
     */
    class HwaHw : public Hwa
    {
        public:
        /**
         * @brief Constructs the switch backend around a shared frame store.
         *
         * @param frame_store Frame store that exposes current switch and encoder state.
         */
        explicit HwaHw(io::inputs::digital::FrameStore& frame_store)
            : _frame_store(frame_store)
        {}

        /**
         * @brief Initializes the hardware-backed switch backend.
         *
         * @return Always `true`.
         */
        bool init() override
        {
            return true;
        }

        /**
         * @brief Returns the current state for one switch.
         *
         * @param index Switch index to query.
         *
         * @return Switch state, or `std::nullopt` when unavailable.
         */
        std::optional<bool> state(size_t index) override
        {
            return _frame_store.state(index);
        }

        /**
         * @brief Returns the current encoded state for the encoder paired with a switch.
         *
         * @param index Switch index to query.
         *
         * @return Encoded encoder state, or `std::nullopt` when unavailable.
         */
        std::optional<uint8_t> encoder_state(size_t index) override
        {
            return _frame_store.encoder_state(index);
        }

        /**
         * @brief Maps a switch index to the corresponding encoder index.
         *
         * @param index Switch index to map.
         *
         * @return Encoder index associated with the switch.
         */
        size_t switch_to_encoder_index(size_t index) override
        {
            return _frame_store.switch_to_encoder_index(index);
        }

        private:
        io::inputs::digital::FrameStore& _frame_store;
    };
}    // namespace opendeck::firmware::io::inputs::digital::basic
