/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/system/shared/config.h"

#include <functional>
#include <optional>

namespace opendeck::firmware::util
{
    class Configurable
    {
        public:
        using GetHandler = std::function<std::optional<uint8_t>(uint8_t section, size_t index, uint16_t& value)>;
        using SetHandler = std::function<std::optional<uint8_t>(uint8_t section, size_t index, uint16_t value)>;

        /**
         * @brief Provides the shared configuration dispatcher.
         *
         * @return Process-wide dispatcher instance.
         */
        static Configurable& instance()
        {
            static Configurable instance;

            return instance;
        }

        /**
         * @brief Registers read and write handlers for a configuration block.
         *
         * @param block Configuration block to access.
         * @param get_handler Callback for reading settings in this block.
         * @param set_handler Callback for writing settings in this block.
         */
        void register_config(sys::Config::Block block, GetHandler&& get_handler, SetHandler&& set_handler);

        /**
         * @brief Requests a value from the registered block handler.
         *
         * @param block Configuration block to access.
         * @param section Section within the configuration block.
         * @param index Setting index within the section.
         * @param value Receives the requested setting.
         *
         * @return Configuration status code reported to the requester.
         */
        uint8_t get(sys::Config::Block block, uint8_t section, size_t index, uint16_t& value);

        /**
         * @brief Passes a value to the registered block handler.
         *
         * @param block Configuration block to access.
         * @param section Section within the configuration block.
         * @param index Setting index within the section.
         * @param value Value to store.
         *
         * @return Configuration status code reported to the requester.
         */
        uint8_t set(sys::Config::Block block, uint8_t section, size_t index, uint16_t value);

        /** @brief Clears registered configuration handlers. */
        void clear();

        private:
        Configurable() = default;

        /**
         * @brief Associates a configuration block with its read handler.
         */
        struct GetHandlerInternal
        {
            sys::Config::Block block   = sys::Config::Block::Global;
            GetHandler         handler = nullptr;
        };

        /**
         * @brief Associates a configuration block with its write handler.
         */
        struct SetHandlerInternal
        {
            sys::Config::Block block   = sys::Config::Block::Global;
            SetHandler         handler = nullptr;
        };

        std::vector<GetHandlerInternal> _getters = {};
        std::vector<SetHandlerInternal> _setters = {};
    };
}    // namespace opendeck::firmware::util

#define ConfigHandler util::Configurable::instance()
