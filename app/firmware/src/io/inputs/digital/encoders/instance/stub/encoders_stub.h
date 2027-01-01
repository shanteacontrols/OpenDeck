/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/base.h"
#include "firmware/src/io/inputs/digital/encoders/instance/impl/deps.h"

namespace opendeck::firmware::io::inputs::digital::encoders
{
    /**
     * @brief Stub encoder subsystem used when no encoder implementation is available.
     */
    class Encoders : public io::Base
    {
        public:
        /**
         * @brief Constructs the stub encoder subsystem.
         *
         * @param hwa Stub hardware backend.
         * @param filter Stub filter backend.
         * @param database Database view used by the subsystem.
         */
        Encoders(Hwa&      hwa,
                 Filter&   filter,
                 Database& database)
        {}

        /**
         * @brief Allow the switch subsystem to start without encoders.
         *
         * @return Always `true`. The stub needs no hardware initialization.
         */
        bool init() override
        {
            return true;
        }

        /** @brief Ignores state changes when encoders are unavailable. */
        void process_state_changes()
        {
        }

        /**
         * @brief Deinitializes the stub encoder subsystem.
         */
        void deinit() override
        {
        }
    };
}    // namespace opendeck::firmware::io::inputs::digital::encoders
