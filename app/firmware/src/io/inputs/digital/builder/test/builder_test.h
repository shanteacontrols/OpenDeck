/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/base.h"
#include "firmware/src/io/inputs/digital/basic/builder/builder.h"
#include "firmware/src/io/inputs/digital/encoders/builder/builder.h"
#include "firmware/src/database/builder/test/builder_test.h"

namespace opendeck::firmware::io::inputs::digital
{
    /**
     * @brief Test-only digital subsystem wrapper used by the test builder.
     */
    class DigitalTest : public io::Base
    {
        public:
        /**
         * @brief Constructs the test wrapper around switch and encoder subsystems.
         *
         * @param basic_inputs Switch subsystem instance.
         * @param encoders Encoder subsystem instance.
         */
        DigitalTest(basic::BasicInputs& basic_inputs,
                    encoders::Encoders& encoders)
            : _basic_inputs(basic_inputs)
            , _encoders(encoders)
        {}

        /**
         * @brief Initializes the wrapped switch and encoder subsystems.
         *
         * @return `true` if both subsystems initialized successfully, otherwise `false`.
         */
        bool init() override
        {
            return _basic_inputs.init() && _encoders.init();
        }

        /**
         * @brief Deinitializes the test wrapper.
         */
        void deinit() override
        {
        }

        /**
         * @brief Forwards queued state changes to child subsystems.
         */
        void process_state_changes()
        {
#ifdef CONFIG_PROJECT_TARGET_SUPPORT_SWITCHES
            _basic_inputs.process_state_changes();
#endif
#ifdef CONFIG_PROJECT_TARGET_SUPPORT_ENCODERS
            _encoders.process_state_changes();
#endif
        }

        /**
         * @brief Forces child subsystems to refresh their output state.
         */
        void force_refresh_all()
        {
#ifdef CONFIG_PROJECT_TARGET_SUPPORT_SWITCHES
            _basic_inputs.force_refresh(0, _basic_inputs.refreshable_components());
#endif
#ifdef CONFIG_PROJECT_TARGET_SUPPORT_ENCODERS
            _encoders.force_refresh(0, _encoders.refreshable_components());
#endif
        }

        private:
        basic::BasicInputs& _basic_inputs;
        encoders::Encoders& _encoders;
    };

    /**
     * @brief Test builder that wires switch and encoder test subsystems together.
     */
    class Builder
    {
        public:
        /**
         * @brief Constructs the digital test builder around the shared database instance.
         *
         * @param database Database administrator used for configuration access.
         */
        explicit Builder(database::Admin& database)
            : _builderBasicInputs(database)
            , _builderEncoders(database)
            , _instance(_builderBasicInputs.instance(), _builderEncoders.instance())
        {}

        /**
         * @brief Returns the constructed digital test wrapper.
         *
         * @return Test digital subsystem instance.
         */
        DigitalTest& instance()
        {
            return _instance;
        }

        basic::Builder    _builderBasicInputs;
        encoders::Builder _builderEncoders;
        DigitalTest       _instance;
    };
}    // namespace opendeck::firmware::io::inputs::digital
