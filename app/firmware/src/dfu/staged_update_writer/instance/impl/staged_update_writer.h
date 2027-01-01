/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "common/src/dfu/staged_update/shared/common.h"
#include "common/src/dfu/writer/instance/impl/dfu_writer.h"
#include "firmware/src/dfu/staged_update_writer/instance/impl/deps.h"

#include <array>
#include <optional>
#include <span>

namespace opendeck::firmware::dfu::staged_update_writer
{
    /**
     * @brief Stores a validated firmware payload in the configured staging partition.
     */
    class StagedUpdateWriter : public opendeck::common::dfu::writer::DfuWriter
    {
        public:
        /**
         * @brief Constructs staged-update storage around a flash backend.
         *
         * @param hwa Flash storage backend used by staged update.
         */
        explicit StagedUpdateWriter(opendeck::firmware::dfu::staged_update_writer::Hwa& hwa);

        /**
         * @brief Starts a staged upload and invalidates any old staged marker.
         *
         * @param header Firmware update header.
         * @param expected_size Expected firmware payload size in bytes.
         *
         * @return `true` if the writer prepared the staging area for this payload.
         */
        bool begin(const opendeck::common::dfu::dfu_stream_parser::Header& header, uint32_t expected_size) override;

        private:
        opendeck::firmware::dfu::staged_update_writer::Hwa& _hwa;

        /**
         * @brief Erases the first sector so the bootloader ignores any old upload.
         *
         * @return `true` if the sector containing the header was erased.
         */
        bool erase_header_sector();

        /**
         * @brief Writes the accepted DFU header at the beginning of the staged partition.
         *
         * @param header Firmware update header.
         *
         * @return `true` if the header was written successfully.
         */
        bool write_header(const opendeck::common::dfu::dfu_stream_parser::Header& header);

        /**
         * @brief Writes the staged marker after payload bytes are flushed.
         *
         * @param header Firmware update header.
         * @param expected_size Expected firmware payload size in bytes.
         *
         * @return `true` if the completed image was marked as pending.
         */
        bool commit(const opendeck::common::dfu::dfu_stream_parser::Header& header, uint32_t expected_size) override;

        /**
         * @brief Invalidates staged update header after a rejected transfer.
         */
        void cancel() override;

        /**
         * @brief Returns the offset assigned to the first staged payload byte.
         *
         * @return Number of bytes reserved before the staged payload.
         */
        uint32_t payload_offset() const override;
    };
}    // namespace opendeck::firmware::dfu::staged_update_writer
