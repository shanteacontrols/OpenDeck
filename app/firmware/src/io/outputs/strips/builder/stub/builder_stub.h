/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/database/instance/impl/database.h"
#include "firmware/src/io/outputs/strips/instance/stub/strips_stub.h"

namespace opendeck::firmware::io::outputs::strips
{
    /**
     * @brief Stub builder that exposes a no-op strip subsystem.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the stub strip builder.
         *
         * @param database Unused database handle kept for builder-interface consistency.
         */
        explicit Builder([[maybe_unused]] database::Admin& database)
        {}

        /**
         * @brief Returns the constructed strip subsystem instance.
         *
         * @return Stub strip subsystem instance.
         */
        Strips& instance()
        {
            return _instance;
        }

        private:
        Strips _instance;
    };
}    // namespace opendeck::firmware::io::outputs::strips
