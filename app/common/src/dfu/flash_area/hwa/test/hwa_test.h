/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "common/src/dfu/flash_area/shared/deps.h"
#include <algorithm>
#include <array>
#include <span>
#include <vector>

namespace opendeck::common::dfu::flash_area
{
    /**
     * @brief In-memory flash-area backend used by tests.
     */
    class HwaTest : public Hwa
    {
        public:
        /** @brief Capacity of the simulated flash area in bytes. */
        static constexpr uint32_t STORAGE_SIZE = 4096U;

        /** @brief Number of bytes erased together in a simulated sector. */
        static constexpr uint32_t SECTOR_SIZE = 1024U;

        /** @brief Default write alignment in bytes. */
        static constexpr size_t WRITE_BLOCK_SIZE = 8U;

        /** @brief Initializes the simulated flash area with erased storage. */
        HwaTest()
        {
            reset_storage();
        }

        /**
         * @brief Attempts to open the simulated flash area.
         *
         * @return `true` if the configured open operation succeeded.
         */
        bool open() override
        {
            _open_called = true;
            _opened      = _open_result;

            return _open_result;
        }

        /**
         * @brief Checks whether the simulated flash area is open.
         *
         * @return `true` after a successful open.
         */
        bool opened() const override
        {
            return _opened;
        }

        /**
         * @brief Reports the usable flash area size.
         *
         * @return Capacity in bytes.
         */
        uint32_t size() const override
        {
            return STORAGE_SIZE;
        }

        /**
         * @brief Reports the alignment required for writes.
         *
         * @return Size of a write block in bytes.
         */
        size_t write_block_size() const override
        {
            return _write_block_size;
        }

        /**
         * @brief Copies bytes from simulated flash into the caller's buffer.
         *
         * @param offset Byte offset from the start of the flash area.
         * @param data Destination for the bytes read from flash.
         *
         * @return `true` if the requested bytes were read.
         */
        bool read(uint32_t offset, std::span<uint8_t> data) const override
        {
            if (!_read_result || !range_valid(offset, data.size()))
            {
                return false;
            }

            std::copy(_storage.begin() + offset, _storage.begin() + offset + data.size(), data.begin());

            return true;
        }

        /**
         * @brief Writes a block to simulated flash.
         *
         * @param offset Byte offset from the start of the flash area.
         * @param data Bytes to write to flash.
         *
         * @return `true` if the backend accepted the write.
         */
        bool write(uint32_t offset, std::span<const uint8_t> data) const override
        {
            _write_calls++;

            if (!_write_result || !range_valid(offset, data.size()))
            {
                return false;
            }

            std::copy(data.begin(), data.end(), _storage.begin() + offset);

            return true;
        }

        /**
         * @brief Restores the selected range to its erased state.
         *
         * @param offset Byte offset from the start of the flash area.
         * @param size Length of the range in bytes.
         *
         * @return `true` if the range was erased.
         */
        bool erase(uint32_t offset, uint32_t size) const override
        {
            _erase_calls.push_back({
                .offset = offset,
                .size   = size,
            });

            if (!_erase_result || !range_valid(offset, size))
            {
                return false;
            }

            std::fill(_storage.begin() + offset, _storage.begin() + offset + size, opendeck::common::dfu::flash_area::ERASED_BYTE);

            return true;
        }

        /**
         * @brief Looks up a sector by its position in the flash area.
         *
         * @param index Zero-based flash sector index.
         *
         * @return Sector offset and size, or no value for an invalid index.
         */
        std::optional<Sector> sector(const size_t index) const override
        {
            if (index >= this->sector_count())
            {
                return std::nullopt;
            }

            return this->sector_at(index);
        }

        /**
         * @brief Lists the sectors in the simulated flash area.
         *
         * @param sectors Destination for the sector descriptors.
         * @param sector_count Receives the number of descriptors written.
         *
         * @return `true` if the complete list fits in the supplied buffer.
         */
        bool sectors(std::span<Sector> sectors, size_t& sector_count) const override
        {
            if (sectors.size() < this->sector_count())
            {
                return false;
            }

            for (size_t i = 0; i < this->sector_count(); i++)
            {
                sectors[i] = sector_at(i);
            }

            sector_count = this->sector_count();

            return true;
        }

        /**
         * @brief Calculates the location of a simulated flash sector.
         *
         * @param index Zero-based flash sector index.
         *
         * @return Byte offset and length of the requested sector.
         */
        Sector sector_at(size_t index) const
        {
            return {
                .offset = static_cast<uint32_t>(index * SECTOR_SIZE),
                .size   = SECTOR_SIZE,
            };
        }

        /** @brief Resets the simulated flash contents and operation history. */
        void reset_storage()
        {
            std::fill(_storage.begin(), _storage.end(), opendeck::common::dfu::flash_area::ERASED_BYTE);
            _erase_calls.clear();

            _write_calls      = 0;
            _open_called      = false;
            _opened           = false;
            _open_result      = true;
            _read_result      = true;
            _erase_result     = true;
            _write_result     = true;
            _write_block_size = WRITE_BLOCK_SIZE;
        }

        /**
         * @brief Exposes the simulated flash contents for inspection.
         *
         * @return Read-only view of the entire storage area.
         */
        std::span<const uint8_t> storage() const
        {
            return _storage;
        }

        /**
         * @brief Lists the ranges submitted for erasure.
         *
         * @return Recorded erase operations in call order.
         */
        const std::vector<Sector>& erase_calls() const
        {
            return _erase_calls;
        }

        /**
         * @brief Counts flash write requests.
         *
         * @return Number of recorded writes.
         */
        size_t write_calls() const
        {
            return _write_calls;
        }

        /**
         * @brief Checks whether the backend received an open request.
         *
         * @return `true` if open() was called.
         */
        bool open_called() const
        {
            return _open_called;
        }

        /**
         * @brief Controls whether the simulated flash area opens successfully.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_open_result(bool result)
        {
            _open_result = result;
        }

        /**
         * @brief Sets the result of simulated flash reads.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_read_result(bool result)
        {
            _read_result = result;
        }

        /**
         * @brief Sets the result of simulated flash erases.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_erase_result(bool result)
        {
            _erase_result = result;
        }

        /**
         * @brief Sets the result of simulated flash writes.
         *
         * @param result `true` to allow the operation, `false` to simulate failure.
         */
        void set_write_result(bool result)
        {
            _write_result = result;
        }

        /**
         * @brief Changes the write alignment reported by the flash backend.
         *
         * @param size Write block size in bytes.
         */
        void set_write_block_size(size_t size)
        {
            _write_block_size = size;
        }

        /**
         * @brief Calculates how many sectors fit in the storage area.
         *
         * @return Number of simulated flash sectors.
         */
        static constexpr size_t sector_count()
        {
            return STORAGE_SIZE / SECTOR_SIZE;
        }

        private:
        static constexpr bool range_valid(uint32_t offset, size_t size)
        {
            return (offset <= STORAGE_SIZE) &&
                   (size <= (STORAGE_SIZE - offset));
        }

        mutable std::array<uint8_t, STORAGE_SIZE> _storage          = {};
        mutable std::vector<Sector>               _erase_calls      = {};
        mutable size_t                            _write_calls      = 0;
        size_t                                    _write_block_size = WRITE_BLOCK_SIZE;
        bool                                      _open_called      = false;
        bool                                      _opened           = false;
        bool                                      _open_result      = true;
        bool                                      _read_result      = true;
        bool                                      _erase_result     = true;
        bool                                      _write_result     = true;
    };
}    // namespace opendeck::common::dfu::flash_area
