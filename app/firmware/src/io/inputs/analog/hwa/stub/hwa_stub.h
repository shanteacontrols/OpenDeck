/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/inputs/analog/instance/impl/deps.h"

namespace opendeck::firmware::io::inputs::analog
{
    /**
     * @brief Stub analog hardware adapter used when no backend is available.
     */
    class HwaStub : public Hwa
    {
        public:
        HwaStub() = default;

        /**
         * @brief Reports that the stub backend cannot initialize hardware.
         *
         * @return Always `false`.
         */
        bool init() override
        {
            return false;
        }

        /**
         * @brief Deinitializes the stub backend.
         */
        void deinit() override
        {
        }

        /**
         * @brief Returns no sampled frame.
         *
         * @return Always `std::nullopt`.
         */
        std::optional<Frame> read() override
        {
            return {};
        }

        /**
         * @brief Ignores scan-mask updates in the stub backend.
         *
         * @param mask Physical-channel scan mask.
         */
        void set_scan_mask([[maybe_unused]] const ScanMask& mask) override
        {
        }
    };
}    // namespace opendeck::firmware::io::inputs::analog
