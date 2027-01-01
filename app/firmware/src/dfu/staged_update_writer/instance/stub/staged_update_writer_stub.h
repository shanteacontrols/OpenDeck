/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "common/src/dfu/flash_area/shared/deps.h"
#include "common/src/dfu/writer/instance/impl/dfu_writer.h"

#include <optional>
#include <span>

namespace opendeck::firmware::dfu::staged_update_writer
{
    /**
     * @brief Disabled staged-update destination used when staged updates are not supported.
     */
    class StagedUpdateWriter : public opendeck::common::dfu::writer::DfuWriter
    {
        private:
        class NullFlashArea : public opendeck::common::dfu::flash_area::Hwa
        {
            public:
            /**
             * @brief Rejects attempts to open the unavailable flash area.
             *
             * @return Always `false`.
             */
            bool open() override
            {
                return false;
            }

            /**
             * @brief Reports that the stub has no open partition.
             *
             * @return Always `false`.
             */
            bool opened() const override
            {
                return false;
            }

            /**
             * @brief Reports the capacity of the absent partition.
             *
             * @return Zero bytes.
             */
            uint32_t size() const override
            {
                return 0;
            }

            /**
             * @brief Reports that no write block is available.
             *
             * @return Zero bytes.
             */
            size_t write_block_size() const override
            {
                return 0;
            }

            /**
             * @brief Rejects reads from the unavailable partition.
             *
             * @return Always `false`.
             */
            bool read(uint32_t, std::span<uint8_t>) const override
            {
                return false;
            }

            /**
             * @brief Rejects writes to the unavailable partition.
             *
             * @return Always `false`.
             */
            bool write(uint32_t, std::span<const uint8_t>) const override
            {
                return false;
            }

            /**
             * @brief Rejects erase requests for the unavailable partition.
             *
             * @return Always `false`.
             */
            bool erase(uint32_t, uint32_t) const override
            {
                return false;
            }

            /**
             * @brief Reports that no sector exists at the requested index.
             *
             * @return An empty optional.
             */
            std::optional<opendeck::common::dfu::flash_area::Sector> sector(size_t) const override
            {
                return std::nullopt;
            }

            /**
             * @brief Rejects sector enumeration for the unavailable partition.
             *
             * @return Always `false`.
             */
            bool sectors(std::span<opendeck::common::dfu::flash_area::Sector>, size_t&) const override
            {
                return false;
            }
        };

        public:
        /** @brief Binds the writer to the unavailable storage backend. */
        StagedUpdateWriter()
            : DfuWriter(_hwa)
        {}

        /**
         * @brief Reports that staged updates are unavailable.
         *
         * @return Always `false`.
         */
        bool supported() const override
        {
            return false;
        }

        private:
        inline static NullFlashArea _hwa = {};
    };
}    // namespace opendeck::firmware::dfu::staged_update_writer
