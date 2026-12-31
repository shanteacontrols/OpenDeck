/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/outputs/strips/instance/impl/deps.h"

#include <zephyr/device.h>
#include <zephyr/drivers/led_strip.h>

#define OPENDECK_STRIPS_NODE       DT_NODELABEL(opendeck_strips)
#define OPENDECK_STRIP_DEVICE_NODE DT_PHANDLE(OPENDECK_STRIPS_NODE, strip)

static_assert(!DT_PROP_OR(OPENDECK_STRIP_DEVICE_NODE, zephyr_deferred_init, false),
              "OpenDeck strips require boot-time initialization; remove zephyr,deferred-init from the strip device");
static_assert(CONFIG_PROJECT_TARGET_STRIP_DEFAULT_LENGTH > 0 &&
                  CONFIG_PROJECT_TARGET_STRIP_DEFAULT_LENGTH <= CONFIG_PROJECT_TARGET_STRIP_MAX_LENGTH,
              "Strip length must be between one pixel and the hardware device capacity");
static_assert(!DT_NODE_HAS_COMPAT(OPENDECK_STRIP_DEVICE_NODE, worldsemi_ws2812_gpio),
              "OpenDeck strips require hardware-driven output");
#if DT_NODE_HAS_COMPAT(OPENDECK_STRIP_DEVICE_NODE, worldsemi_ws2812_spi)
// Nordic SPIM uses its own EasyDMA hardware without a devicetree DMA channel.
static_assert(DT_NODE_HAS_COMPAT(DT_BUS(OPENDECK_STRIP_DEVICE_NODE), nordic_nrf_spim) ||
                  DT_DMAS_HAS_NAME(DT_BUS(OPENDECK_STRIP_DEVICE_NODE), tx),
              "Strip SPI controller requires TX DMA");
#if defined(CONFIG_SPI_STM32)
static_assert(IS_ENABLED(CONFIG_SPI_STM32_DMA) && DT_DMAS_HAS_NAME(DT_BUS(OPENDECK_STRIP_DEVICE_NODE), rx),
              "STM32 SPI requires RX and TX DMA for strip transfers");
#elif DT_NODE_HAS_COMPAT(DT_BUS(OPENDECK_STRIP_DEVICE_NODE), atmel_sam0_spi)
static_assert(IS_ENABLED(CONFIG_SPI_SAM0_DMA) && DT_DMAS_HAS_NAME(DT_BUS(OPENDECK_STRIP_DEVICE_NODE), rx),
              "SAM0 SPI requires RX and TX DMA for strip transfers");
#endif
#elif DT_NODE_HAS_COMPAT(OPENDECK_STRIP_DEVICE_NODE, worldsemi_ws2812_uart)
static_assert(DT_DMAS_HAS_NAME(DT_BUS(OPENDECK_STRIP_DEVICE_NODE), tx),
              "Strip UART controller requires TX DMA");
#endif

namespace opendeck::firmware::io::outputs::strips
{
    /**
     * @brief Hardware backend for the Zephyr LED strip device.
     */
    class HwaHw : public Hwa
    {
        public:
        /**
         * @brief Checks whether the strip device is ready after Zephyr boot initialization.
         *
         * @return `true` if the device is ready, otherwise `false`.
         */
        bool init() override
        {
            return device_is_ready(DEVICE_DT_GET(OPENDECK_STRIP_DEVICE_NODE));
        }

        /** @copydoc Hwa::default_format */
        PixelFormat default_format() const override
        {
            static constexpr uint8_t MAPPING[] = DT_PROP(OPENDECK_STRIP_DEVICE_NODE, color_mapping);
            constexpr auto           FORMAT    = default_pixel_format(MAPPING);

            static_assert(FORMAT != PixelFormat::Count, "Unsupported default strip color order");

            return FORMAT;
        }

        /** @copydoc Hwa::write */
        bool write(std::span<uint8_t> channels) override
        {
            return led_strip_update_channels(DEVICE_DT_GET(OPENDECK_STRIP_DEVICE_NODE), channels.data(), channels.size()) == 0;
        }
    };
}    // namespace opendeck::firmware::io::outputs::strips

#undef OPENDECK_STRIP_DEVICE_NODE
#undef OPENDECK_STRIPS_NODE
