/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/database/instance/impl/database.h"

#include "firmware/src/io/outputs/strips/pixel_format.h"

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
         * @brief Returns the factory pixel format for the strip device.
         *
         * @return Format used to initialize the preset's pixel format setting.
         */
        virtual PixelFormat default_format() const = 0;

        /**
         * @brief Transmits one frame of RGB or RGBW channels in wire order.
         *
         * @param[in,out] channels One byte per channel, grouped by pixel in the selected wire order.
         *                         The driver may overwrite the buffer during the transfer.
         * @return `true` if the complete frame was written.
         */
        virtual bool write(std::span<uint8_t> channels) = 0;
    };
}    // namespace opendeck::firmware::io::outputs::strips
