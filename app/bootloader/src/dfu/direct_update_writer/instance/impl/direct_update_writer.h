/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "bootloader/src/dfu/direct_update_writer/instance/impl/deps.h"
#include "common/src/dfu/dfu_stream_parser/shared/common.h"
#include "common/src/dfu/flash_area/shared/deps.h"
#include "common/src/dfu/writer/instance/impl/dfu_writer.h"

namespace opendeck::bootloader::dfu::direct_update_writer
{
    /**
     * @brief Writes validated firmware payload bytes to the application slot.
     */
    class DirectUpdateWriter : public opendeck::common::dfu::writer::DfuWriter
    {
        public:
        /**
         * @brief Constructs a direct-update writer bound to the hardware abstraction.
         *
         * @param flash_area Destination flash area for the incoming image.
         * @param hwa Bootloader backend that applies the completed update.
         */
        explicit DirectUpdateWriter(opendeck::common::dfu::flash_area::Hwa&               flash_area,
                                    opendeck::bootloader::dfu::direct_update_writer::Hwa& hwa);

        private:
        opendeck::bootloader::dfu::direct_update_writer::Hwa& _hwa;

        /**
         * @brief Applies the completed firmware payload.
         *
         * @param header Firmware update header.
         * @param expected_size Expected firmware payload size in bytes.
         *
         * @return `true` if the bootloader accepted the completed image.
         */
        bool commit(const opendeck::common::dfu::dfu_stream_parser::Header& header, uint32_t expected_size) override;
    };
}    // namespace opendeck::bootloader::dfu::direct_update_writer
