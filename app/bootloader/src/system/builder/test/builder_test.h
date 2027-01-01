/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "bootloader/src/system/instance/impl/system.h"

namespace opendeck::bootloader::system
{
    /**
     * @brief Convenience builder that wires the test bootloader system.
     */
    class Builder
    {
        public:
        /** @brief Builds the bootloader system with the test backend. */
        Builder()
            : _instance(_hwa)
        {}

        /**
         * @brief Returns the bootloader system instance.
         *
         * @return Bootloader system instance.
         */
        System& instance()
        {
            return _instance;
        }

        HwaTest _hwa;

        private:
        System _instance;
    };
}    // namespace opendeck::bootloader::system
