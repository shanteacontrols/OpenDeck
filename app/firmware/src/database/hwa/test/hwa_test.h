/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/database/instance/impl/deps.h"
#include "firmware/src/database/shared/layout.h"

#include "zlibs/utils/emueeprom/emueeprom.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace opendeck::firmware::database
{
    /**
     * @brief Test database storage backend.
     */
    class HwaTest : public Hwa
    {
        public:
        /**
         * @brief Backend write granularity used by the test flash.
         */
        static constexpr size_t WRITE_BLOCK_SIZE = sizeof(uint32_t);

        /**
         * @brief Logical size of each test EmuEEPROM page.
         */
        static constexpr size_t EMUEEPROM_PAGE_SIZE = CONFIG_PROJECT_TARGET_EMUEEPROM_PAGE_SIZE;

        /**
         * @brief Number of logical addresses supported by the physical EmuEEPROM journal.
         */
        static constexpr uint32_t EMUEEPROM_ADDRESS_COUNT = static_cast<uint32_t>(zlibs::utils::emueeprom::address_count_for(EMUEEPROM_PAGE_SIZE, WRITE_BLOCK_SIZE));

        /**
         * @brief Number of preset slots supported by the configured database storage.
         */
        static constexpr size_t SUPPORTED_PRESET_COUNT = AppLayout::supported_preset_count_for(EMUEEPROM_ADDRESS_COUNT);

        /**
         * @brief Number of logical database addresses exposed through LessDB.
         */
        static constexpr uint32_t DATABASE_ADDRESS_COUNT = AppLayout::database_size_for_presets(SUPPORTED_PRESET_COUNT);

        static_assert(SUPPORTED_PRESET_COUNT > 0, "Database storage must support at least one preset.");

        HwaTest() = default;

        /**
         * @brief Initializes the in-memory database backend.
         *
         * @return `true` if the backend is ready.
         */
        bool init() override
        {
            return _emueeprom.init();
        }

        /**
         * @brief Reports the size of the simulated address space.
         *
         * @return Number of addressable storage locations.
         */
        uint32_t address_count() override
        {
            return DATABASE_ADDRESS_COUNT;
        }

        /**
         * @brief Clears the simulated database.
         *
         * @return `true` if the contents were cleared.
         */
        bool clear() override
        {
            _clear_count++;

            return _emueeprom.format();
        }

        /**
         * @brief Returns how many times the test storage has been formatted.
         *
         * @return Number of calls to clear().
         */
        size_t clear_count() const
        {
            return _clear_count;
        }

        /**
         * @brief Makes the next factory snapshot restore fail.
         */
        void fail_next_factory_snapshot_restore()
        {
            _fail_next_factory_snapshot_restore = true;
        }

        /**
         * @brief Reads a typed value from simulated storage.
         *
         * @param address Address of the configuration value.
         * @param type Storage value type.
         *
         * @return Stored value, or no value if the read failed.
         */
        std::optional<uint32_t> read(uint32_t address, zlibs::utils::lessdb::SectionParameterType type) override
        {
            uint16_t value = 0;

            switch (type)
            {
            case zlibs::utils::lessdb::SectionParameterType::Bit:
            case zlibs::utils::lessdb::SectionParameterType::Byte:
            case zlibs::utils::lessdb::SectionParameterType::HalfByte:
            case zlibs::utils::lessdb::SectionParameterType::Word:
            {
                const auto read_status = _emueeprom.read(address, value);

                if (read_status == zlibs::utils::emueeprom::ReadStatus::Ok)
                {
                    return value;
                }

                if (read_status == zlibs::utils::emueeprom::ReadStatus::NoVariable)
                {
                    return 0;
                }

                return {};
            }
            break;

            default:
                return {};
            }
        }

        /**
         * @brief Stores a typed value in simulated storage.
         *
         * @param address Address of the configuration value.
         * @param value Value to store.
         * @param type Storage value type.
         *
         * @return `true` if the write succeeded.
         */
        bool write(uint32_t address, uint32_t value, zlibs::utils::lessdb::SectionParameterType type) override
        {
            uint16_t write_value = value;

            switch (type)
            {
            case zlibs::utils::lessdb::SectionParameterType::Bit:
            case zlibs::utils::lessdb::SectionParameterType::Byte:
            case zlibs::utils::lessdb::SectionParameterType::HalfByte:
            case zlibs::utils::lessdb::SectionParameterType::Word:
                return _emueeprom.write(zlibs::utils::emueeprom::make_entry(static_cast<uint16_t>(address), write_value)) == zlibs::utils::emueeprom::WriteStatus::Ok;

            default:
                return false;
            }
        }

        /**
         * @brief Checks whether factory settings have been saved.
         *
         * @return `true` if a snapshot is available.
         */
        bool has_factory_snapshot() override
        {
            return _emueeprom.page_status(zlibs::utils::emueeprom::Page::Factory) ==
                   zlibs::utils::emueeprom::PageStatus::Valid;
        }

        /**
         * @brief Saves the current database as the factory snapshot.
         *
         * @return `true` if the snapshot was saved.
         */
        bool store_factory_snapshot() override
        {
            return _emueeprom.store_to_factory();
        }

        /**
         * @brief Replaces the database with its factory snapshot.
         *
         * @return `true` if the snapshot was restored.
         */
        bool restore_factory_snapshot() override
        {
            if (_fail_next_factory_snapshot_restore)
            {
                _fail_next_factory_snapshot_restore = false;

                return false;
            }

            return _emueeprom.restore_from_factory();
        }

        private:
        using EmuEeprom = zlibs::utils::emueeprom::EmuEeprom<EMUEEPROM_PAGE_SIZE, WRITE_BLOCK_SIZE, DATABASE_ADDRESS_COUNT>;

        /**
         * @brief In-memory emulated EEPROM hardware adapter used by database tests.
         */
        class HwaEmuEeprom : public zlibs::utils::emueeprom::Hwa
        {
            public:
            /**
             * @brief Backend write granularity used by the test flash.
             */
            static constexpr size_t WRITE_BLOCK_SIZE = HwaTest::WRITE_BLOCK_SIZE;

            /**
             * @brief Constructs the in-memory emulated EEPROM backend and initializes all pages to the erased state.
             */
            HwaEmuEeprom()
            {
                erase_page(zlibs::utils::emueeprom::Page::Page1);
                erase_page(zlibs::utils::emueeprom::Page::Page2);
                erase_page(zlibs::utils::emueeprom::Page::Factory);
            }

            /**
             * @brief Initializes the in-memory emulated EEPROM backend.
             *
             * @return Always `true`.
             */
            bool init() override
            {
                return true;
            }

            /**
             * @brief Erases one emulated EEPROM page by filling it with `0xFF`.
             *
             * @param page Emulated EEPROM page to erase.
             *
             * @return Always `true`.
             */
            bool erase_page(zlibs::utils::emueeprom::Page page) override
            {
                auto& storage = page_storage(page);

                std::fill(storage.begin(), storage.end(), static_cast<uint8_t>(0xFF));

                return true;
            }

            /**
             * @brief Writes one backend write block to the selected emulated EEPROM page.
             *
             * @param page Emulated EEPROM page to update.
             * @param offset Byte offset within `page`.
             * @param data Backend write-block bytes to store.
             *
             * @return `true` if the write fits within the page and only clears programmed bits, otherwise `false`.
             */
            bool write(zlibs::utils::emueeprom::Page page, uint32_t offset, std::span<const uint8_t> data) override
            {
                auto& storage = page_storage(page);

                if ((data.size() != WRITE_BLOCK_SIZE) ||
                    ((offset % WRITE_BLOCK_SIZE) != 0) ||
                    ((offset + data.size()) > storage.size()))
                {
                    return false;
                }

                for (size_t i = 0; i < data.size(); i++)
                {
                    if ((data[i] | storage.at(offset + i)) != storage.at(offset + i))
                    {
                        return false;
                    }
                }

                std::copy(data.begin(), data.end(), storage.begin() + offset);

                return true;
            }

            /**
             * @brief Reads one or more backend write blocks from the selected emulated EEPROM page.
             *
             * @param page Emulated EEPROM page to read.
             * @param offset Byte offset within `page`.
             * @param data Output buffer populated with backend write-block bytes.
             *
             * @return `true` if the read fits within the page, otherwise `false`.
             */
            bool read(zlibs::utils::emueeprom::Page page, uint32_t offset, std::span<uint8_t> data) override
            {
                const auto& storage = page_storage(page);

                if ((data.empty()) ||
                    ((data.size() % WRITE_BLOCK_SIZE) != 0) ||
                    ((offset % WRITE_BLOCK_SIZE) != 0) ||
                    ((offset + data.size()) > storage.size()))
                {
                    return false;
                }

                std::copy(storage.begin() + offset, storage.begin() + offset + data.size(), data.begin());

                return true;
            }

            private:
            /**
             * @brief Byte-addressable storage type used for one in-memory emulated EEPROM page.
             */
            using PageStorage = std::array<uint8_t, HwaTest::EMUEEPROM_PAGE_SIZE>;

            /**
             * @brief Returns mutable storage for the selected emulated EEPROM page.
             *
             * @param page Emulated EEPROM page to resolve.
             *
             * @return Mutable storage backing `page`.
             */
            PageStorage& page_storage(zlibs::utils::emueeprom::Page page)
            {
                switch (page)
                {
                case zlibs::utils::emueeprom::Page::Page1:
                    return _page1;

                case zlibs::utils::emueeprom::Page::Page2:
                    return _page2;

                case zlibs::utils::emueeprom::Page::Factory:
                    return _factory;
                }

                return _page1;
            }

            /**
             * @brief Returns read-only storage for the selected emulated EEPROM page.
             *
             * @param page Emulated EEPROM page to resolve.
             *
             * @return Read-only storage backing `page`.
             */
            const PageStorage& page_storage(zlibs::utils::emueeprom::Page page) const
            {
                switch (page)
                {
                case zlibs::utils::emueeprom::Page::Page1:
                    return _page1;

                case zlibs::utils::emueeprom::Page::Page2:
                    return _page2;

                case zlibs::utils::emueeprom::Page::Factory:
                    return _factory;
                }

                return _page1;
            }

            PageStorage _page1   = {};
            PageStorage _page2   = {};
            PageStorage _factory = {};
        };

        HwaEmuEeprom _hwa_emueeprom;
        EmuEeprom    _emueeprom                          = EmuEeprom(_hwa_emueeprom);
        size_t       _clear_count                        = 0;
        bool         _fail_next_factory_snapshot_restore = false;
    };
}    // namespace opendeck::firmware::database
