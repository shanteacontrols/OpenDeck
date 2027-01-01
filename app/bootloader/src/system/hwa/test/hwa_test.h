/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "bootloader/src/system/instance/impl/deps.h"

namespace opendeck::bootloader::system
{
    /**
     * @brief Test system hardware hooks.
     */
    class HwaTest : public Hwa
    {
        public:
        /**
         * @brief Simulates processing a pending firmware update.
         *
         * @return Configured result of the update attempt.
         */
        bool consume_staged_update() override
        {
            return _consume_staged_update;
        }

        /** @brief Records a request to reboot into the application. */
        void reboot_application() override
        {
            _reboot_application_called = true;
        }

        /** @brief Records a request to initialize the bootloader indicators. */
        void init_indicators() override
        {
            _init_indicators_called = true;
        }

        /**
         * @brief Simulates WebUSB startup.
         *
         * @return Configured WebUSB initialization result.
         */
        bool init_webusb() override
        {
            return _init_webusb_result;
        }

        /**
         * @brief Simulates mDNS startup.
         *
         * @return Configured mDNS initialization result.
         */
        bool init_mdns() override
        {
            return _init_mdns_result;
        }

        bool _consume_staged_update     = false;
        bool _reboot_application_called = false;
        bool _init_indicators_called    = false;
        bool _init_webusb_result        = true;
        bool _init_mdns_result          = true;
    };
}    // namespace opendeck::bootloader::system
