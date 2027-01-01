/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/dfu/staged_update_writer/hwa/test/hwa_test.h"
#include "firmware/src/dfu/staged_update_writer/instance/impl/staged_update_writer.h"

namespace opendeck::firmware::dfu::staged_update_writer
{
    /**
     * @brief Builder that wires staged-update storage to the in-memory test backend.
     */
    class Builder
    {
        public:
        /** @brief Connects the firmware writer to simulated staging storage. */
        Builder()
            : _instance(_hwa)
        {}

        /**
         * @brief Provides access to the staged update writer.
         *
         * @return Writer owned by this builder.
         */
        StagedUpdateWriter& instance()
        {
            return _instance;
        }

        /**
         * @brief Exposes the test backend for fault injection.
         *
         * @return Backend used by the staged update writer.
         */
        HwaTest& hwa()
        {
            return _hwa;
        }

        HwaTest            _hwa;
        StagedUpdateWriter _instance;
    };
}    // namespace opendeck::firmware::dfu::staged_update_writer
