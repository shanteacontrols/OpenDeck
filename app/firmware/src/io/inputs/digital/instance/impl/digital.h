/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/digital/instance/impl/deps.h"
#include "firmware/src/io/inputs/digital/instance/impl/frame_store.h"
#include "firmware/src/io/base.h"
#include "firmware/src/io/inputs/digital/basic/instance/impl/basic_inputs.h"
#include "firmware/src/threads.h"

#ifdef CONFIG_PROJECT_TARGET_SUPPORT_ENCODERS
#include "firmware/src/io/inputs/digital/encoders/instance/impl/encoders.h"
#else
#include "firmware/src/io/inputs/digital/encoders/instance/stub/encoders_stub.h"
#endif

namespace opendeck::firmware::io::inputs::digital
{
    /**
     * @brief Top-level digital-input subsystem that coordinates switches and encoders.
     */
    class Digital : public io::Base
    {
        public:
        /**
         * @brief Constructs the digital subsystem around its driver and child components.
         *
         * @param hwa Low-level digital scan driver.
         * @param frame_store Shared frame cache populated from the driver.
         * @param basic_inputs Switch subsystem instance.
         * @param encoders Encoder subsystem instance.
         */
        Digital(Hwa&                hwa,
                FrameStore&         frame_store,
                basic::BasicInputs& basic_inputs,
                encoders::Encoders& encoders);

        /** @brief Releases the digital input subsystem's resources. */
        ~Digital() override;

        /**
         * @brief Initializes the digital subsystem and its child components.
         *
         * @return `true` if initialization succeeded, otherwise `false`.
         */
        bool init() override;

        /**
         * @brief Deinitializes the digital subsystem.
         */
        void deinit() override;

        /**
         * @brief Returns the number of refreshable digital components.
         *
         * @return Total number of digital input components available for refresh.
         */
        size_t refreshable_components() const override;

        /**
         * @brief Republishes a staged subset of switch and encoder state.
         *
         * @param start_index First digital component index to refresh.
         * @param count Number of digital component indices to refresh.
         */
        void force_refresh(size_t start_index, size_t count) override;

        private:
        Hwa&                   _hwa;
        FrameStore&            _frame_store;
        basic::BasicInputs&    _basic_inputs;
        encoders::Encoders&    _encoders;
        threads::DigitalThread _thread;

        /**
         * @brief Stops subsystem activity and releases runtime resources.
         */
        void shutdown();
    };
}    // namespace opendeck::firmware::io::inputs::digital
