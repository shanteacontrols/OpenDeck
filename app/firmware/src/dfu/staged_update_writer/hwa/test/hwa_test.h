/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "common/src/dfu/flash_area/hwa/test/hwa_test.h"
#include "firmware/src/dfu/staged_update_writer/instance/impl/deps.h"

namespace opendeck::firmware::dfu::staged_update_writer
{
    /**
     * @brief In-memory staged DFU storage used by writer tests.
     */
    class HwaTest : public Hwa
    {
        public:
        /**
         * @brief Provides access to the simulated staging partition.
         *
         * @return Flash area used by the writer.
         */
        opendeck::common::dfu::flash_area::Hwa& flash_area() override
        {
            return _area;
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
         * @brief Exposes the staged image for inspection.
         *
         * @return Read-only view of the simulated partition.
         */
        std::span<const uint8_t> storage() const
        {
            return _area.storage();
        }

        /**
         * @brief Lists the ranges submitted for erasure.
         *
         * @return Recorded erase operations in call order.
         */
        const std::vector<opendeck::common::dfu::flash_area::Sector>& erase_calls() const
        {
            return _area.erase_calls();
        }

        /**
         * @brief Changes the write alignment reported by the flash backend.
         *
         * @param size Write block size in bytes.
         */
        void set_write_block_size(size_t size)
        {
            _area.set_write_block_size(size);
        }

        /**
         * @brief Sets the result of simulated flash writes.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_write_result(bool result)
        {
            _area.set_write_result(result);
        }

        /**
         * @brief Reports the size of the staging area.
         *
         * @return Partition capacity in bytes.
         */
        uint32_t size() const
        {
            return _area.size();
        }

        private:
        opendeck::common::dfu::flash_area::HwaTest _area;
    };
}    // namespace opendeck::firmware::dfu::staged_update_writer
