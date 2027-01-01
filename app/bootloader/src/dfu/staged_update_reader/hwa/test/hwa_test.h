/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "bootloader/src/dfu/staged_update_reader/instance/impl/deps.h"
#include "common/src/dfu/dfu_stream_parser/shared/common.h"
#include "common/src/dfu/flash_area/hwa/test/hwa_test.h"
#include "common/src/dfu/staged_update/shared/common.h"

#include "zlibs/utils/misc/bit.h"

#include <cstring>
#include <span>

namespace opendeck::bootloader::dfu::staged_update_reader
{
    /**
     * @brief In-memory staged DFU storage used by reader tests.
     */
    class HwaTest : public Hwa
    {
        public:
        /**
         * @brief Provides the simulated staging partition.
         *
         * @return Flash area used by the reader.
         */
        opendeck::common::dfu::flash_area::Hwa& flash_area() override
        {
            return _area;
        }

        /**
         * @brief Records a clear request and erases the header sector.
         *
         * @return `true` if the header sector was erased.
         */
        bool clear_pending() override
        {
            _clear_pending_calls++;

            const auto header_sector = _area.sector(0);

            return header_sector.has_value() &&
                   _area.erase(header_sector->offset, header_sector->size);
        }

        /** @brief Restores the simulated staging area to its initial state. */
        void reset_storage()
        {
            _area.reset_storage();

            _clear_pending_calls = 0;
        }

        /**
         * @brief Places a test header and payload in the staging area.
         *
         * @param payload Firmware bytes to include.
         * @param start_magic Marker stored at the beginning of the test header.
         * @param format_version Format version stored in the update header.
         * @param target_uid Device identifier encoded in the update header.
         */
        void stage(std::span<const uint8_t> payload,
                   uint32_t                 start_magic    = opendeck::common::dfu::dfu_stream_parser::START_COMMAND,
                   uint32_t                 format_version = opendeck::common::dfu::dfu_stream_parser::FORMAT_VERSION,
                   uint32_t                 target_uid     = OPENDECK_TARGET_UID)
        {
            opendeck::common::dfu::dfu_stream_parser::Header header = {};

            write_word(header, 0, start_magic);
            write_word(header, 1, format_version);
            write_word(header, 2, target_uid);
            write_word(header, 3, payload.size());

            _area.write(0, header);
            _area.write(opendeck::common::dfu::staged_update::HEADER_STORAGE_SIZE, payload);
        }

        /**
         * @brief Reads the staged image marker.
         *
         * @return First magic word stored in the header.
         */
        uint32_t header_start_magic() const
        {
            uint32_t   magic   = 0;
            const auto storage = _area.storage();

            std::memcpy(&magic, storage.data(), sizeof(magic));

            return magic;
        }

        /**
         * @brief Counts requests to invalidate the staged image.
         *
         * @return Number of calls to clear_pending().
         */
        size_t clear_pending_calls() const
        {
            return _clear_pending_calls;
        }

        /**
         * @brief Checks whether the reader tried to open the staging area.
         *
         * @return `true` if the flash backend received an open request.
         */
        bool init_called() const
        {
            return _area.open_called();
        }

        /**
         * @brief Controls whether the simulated flash area can be opened.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_init_result(bool result)
        {
            _area.set_open_result(result);
        }

        /**
         * @brief Controls whether simulated flash reads succeed.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_read_result(bool result)
        {
            _area.set_read_result(result);
        }

        private:
        static void write_word(opendeck::common::dfu::dfu_stream_parser::Header& header, size_t word_index, uint32_t value)
        {
            const size_t offset = word_index * sizeof(value);

            for (size_t i = 0; i < sizeof(value); i++)
            {
                header[offset + i] = (value >> (i * zlibs::utils::misc::BYTE_BIT_COUNT)) & zlibs::utils::misc::BYTE_MASK;
            }
        }

        opendeck::common::dfu::flash_area::HwaTest _area;
        size_t                                     _clear_pending_calls = 0;
    };
}    // namespace opendeck::bootloader::dfu::staged_update_reader
