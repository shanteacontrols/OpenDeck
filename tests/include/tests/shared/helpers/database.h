/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/database/shared/deps.h"

namespace opendeck::tests
{
    /**
     * @brief No-op database lifecycle handler used by tests that only need a valid observer.
     */
    class NoOpDatabaseHandlers : public opendeck::firmware::database::Handlers
    {
        public:
        /** @brief Handles a preset change in the test backend. */
        void preset_change(uint8_t) override
        {
        }

        /** @brief Handles the start of a factory reset in the test backend. */
        void factory_reset_start() override
        {
        }

        /** @brief Handles completion of a factory reset in the test backend. */
        void factory_reset_done() override
        {
        }

        /** @brief Handles database initialization in the test backend. */
        void initialized() override
        {
        }
    };
}    // namespace opendeck::tests
