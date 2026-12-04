/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/database/instance/impl/database.h"

#include <zephyr/drivers/led_strip.h>

#include <span>

namespace opendeck::firmware::io::outputs::strips
{
    /**
     * @brief Database view used by the strip subsystem.
     */
    using Database = database::User<database::Config::Section::Strips,
                                    database::Config::Section::Global>;

    /**
     * @brief Hardware abstraction used by the strip subsystem.
     */
    class Hwa
    {
        public:
        virtual ~Hwa() = default;

        /**
         * @brief Initializes the strip backend.
         *
         * @return `true` if the strip device is ready, otherwise `false`.
         */
        virtual bool init() = 0;

        /**
         * @brief Transmits one RGB frame to the strip.
         *
         * @param pixels Frame in physical chain order. The driver may overwrite it.
         * @return `true` if the complete frame was written.
         */
        virtual bool write(std::span<led_rgb> pixels) = 0;
    };
}    // namespace opendeck::firmware::io::outputs::strips
