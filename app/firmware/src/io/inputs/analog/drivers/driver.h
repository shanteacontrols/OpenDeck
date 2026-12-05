/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <zephyr/devicetree.h>

#if defined(CONFIG_PROJECT_TARGET_DRIVER_ANALOG_INPUT_NATIVE)
#include "firmware/src/io/inputs/analog/drivers/native/native_driver.h"
#elif defined(CONFIG_PROJECT_TARGET_DRIVER_ANALOG_INPUT_MULTIPLEXER)
#include "firmware/src/io/inputs/analog/drivers/multiplexer/multiplexer_driver.h"
#elif defined(CONFIG_PROJECT_TARGET_DRIVER_ANALOG_INPUT_MUXONMUX)
#include "firmware/src/io/inputs/analog/drivers/mux_on_mux/mux_on_mux_driver.h"
#else
#error "No analog driver selected through DT/Kconfig."
#endif

#define OPENDECK_ADC_BOOT_INIT(node_id, prop, idx) !DT_PROP_OR(DT_PHANDLE_BY_IDX(node_id, prop, idx), zephyr_deferred_init, false)

static_assert(DT_FOREACH_PROP_ELEM_SEP(DT_NODELABEL(opendeck_analog), io_channels, OPENDECK_ADC_BOOT_INIT, (&&)),
              "OpenDeck analog inputs require boot-time initialization; remove zephyr,deferred-init from the ADC controller");

#undef OPENDECK_ADC_BOOT_INIT
