/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "firmware/src/io/microphone/instance/impl/deps.h"

#include <cerrno>
#include <climits>
#include <zephyr/audio/dmic.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>

/**
 * @brief Checks whether Zephyr initialized the device with the DMIC API.
 *
 * DEVICE_API_IS declares linker symbols in the enclosing namespace.
 *
 * @param dev Device referenced by the microphone configuration.
 * @return `true` if the device is ready and exposes the DMIC API.
 */
inline bool opendeck_dmic_ready(const device* dev)
{
    return device_is_ready(dev) && DEVICE_API_IS(dmic, dev);
}

namespace opendeck::firmware::io::microphone
{
    /** @brief Reads mono PCM from one Zephyr DMIC device using a shared memory slab. */
    class HwaHw final : public Hwa
    {
        public:
        HwaHw() = default;

        /**
         * @brief Releases any borrowed block and attempts to stop active capture.
         */
        ~HwaHw() override
        {
            HwaHw::stop();
        }

        HwaHw(const HwaHw&)            = delete;
        HwaHw& operator=(const HwaHw&) = delete;

        /**
         * @brief Configures one left-channel stream of 16-bit PCM at 16 kHz.
         *
         * @return `true` if already configured or the device accepted the configuration.
         */
        bool init() override
        {
            if (_configured)
            {
                return true;
            }

            if (!opendeck_dmic_ready(_device))
            {
                return false;
            }

            // Two DMA blocks, one queued block and one borrowed by the reader.
            constexpr uint32_t BLOCK_COUNT = 4;

            alignas(void*) static char buffer[BLOCK_BYTES * BLOCK_COUNT];

            static const int slab_result = k_mem_slab_init(&pcm_slab, buffer, BLOCK_BYTES, BLOCK_COUNT);

            if (slab_result != 0)
            {
                return false;
            }

            pcm_stream_cfg stream = {};
            stream.pcm_rate       = SAMPLE_RATE_HZ;
            stream.pcm_width      = sizeof(int16_t) * CHAR_BIT;
            stream.block_size     = BLOCK_BYTES;
            stream.mem_slab       = &pcm_slab;

            dmic_cfg cfg                = {};
            cfg.io.min_pdm_clk_freq     = MIN_PDM_CLOCK_HZ;
            cfg.io.max_pdm_clk_freq     = MAX_PDM_CLOCK_HZ;
            cfg.io.min_pdm_clk_dc       = MIN_DUTY_PERCENT;
            cfg.io.max_pdm_clk_dc       = MAX_DUTY_PERCENT;
            cfg.streams                 = &stream;
            cfg.channel.req_num_streams = 1;
            cfg.channel.req_num_chan    = 1;
            cfg.channel.req_chan_map_lo = dmic_build_channel_map(0, 0, PDM_CHAN_LEFT);

            _configured = dmic_configure(_device, &cfg) == 0;

            return _configured;
        }

        /**
         * @brief Starts the configured stream unless it is already running.
         *
         * @return `false` if init() has not succeeded or the start trigger failed.
         */
        bool start() override
        {
            if (_configured && !_running)
            {
                _running = dmic_trigger(_device, DMIC_TRIGGER_START) == 0;
            }

            return _running;
        }

        /**
         * @brief Returns the borrowed block to the slab before stopping capture.
         *
         * @return `false` if the stop trigger failed. The caller can retry stop().
         */
        bool stop() override
        {
            release();

            if (_running && dmic_trigger(_device, DMIC_TRIGGER_STOP) != 0)
            {
                return false;
            }

            _running = false;

            return true;
        }

        /**
         * @brief Reports the requested PCM rate, independent of the PDM clock.
         *
         * @return The nominal rate of 16000 samples per second.
         */
        uint32_t sample_rate() const override
        {
            return SAMPLE_RATE_HZ;
        }

        /**
         * @brief Releases the previous block and requests one 20 ms block from stream zero.
         *
         * @param timeout_ms Maximum wait in milliseconds. Zero requests a nonblocking read.
         *
         * @return A borrowed block of 320 samples, a timeout, or an error
         *         for inactive capture, driver failure or an invalid block.
         */
        ReadResult read(uint16_t timeout_ms) override
        {
            release();

            if (!_running)
            {
                return { ReadStatus::Error, {} };
            }

            void*     buffer = nullptr;
            size_t    bytes  = 0;
            const int ret    = dmic_read(_device, 0, &buffer, &bytes, timeout_ms);

            if (ret == -EAGAIN || (timeout_ms == 0 && ret == -EBUSY))
            {
                return { ReadStatus::Timeout, {} };
            }

            if (ret != 0 || !buffer)
            {
                return { ReadStatus::Error, {} };
            }

            _block = buffer;

            if (bytes != BLOCK_BYTES)
            {
                release();
                return { ReadStatus::Error, {} };
            }

            return { ReadStatus::Ok,
                     { static_cast<const int16_t*>(_block), BLOCK_SAMPLES } };
        }

        private:
        static constexpr uint32_t MIN_PDM_CLOCK_HZ = 1000000;
        static constexpr uint32_t MAX_PDM_CLOCK_HZ = 3250000;
        static constexpr uint8_t  MIN_DUTY_PERCENT = 40;
        static constexpr uint8_t  MAX_DUTY_PERCENT = 60;
        static constexpr uint32_t SAMPLE_RATE_HZ   = 16000;
        static constexpr size_t   BLOCK_SAMPLES    = SAMPLE_RATE_HZ / 50;    // 20 ms
        static constexpr size_t   BLOCK_BYTES      = BLOCK_SAMPLES * sizeof(int16_t);

        // Keep the slab alive while the driver finishes returning DMA buffers.
        inline static k_mem_slab pcm_slab = {};

        /**
         * @brief Returns the outstanding PCM block to the slab, if one is held.
         */
        void release()
        {
            if (_block)
            {
                k_mem_slab_free(&pcm_slab, _block);

                _block = nullptr;
            }
        }

        static_assert(DT_NODE_EXISTS(DT_NODELABEL(opendeck_microphone)), "OpenDeck microphone node must exist.");
        static_assert(!DT_NODE_HAS_PROP(DT_NODELABEL(opendeck_microphone), i2s), "I2S microphone support is not implemented.");
        static_assert(DT_NODE_HAS_PROP(DT_NODELABEL(opendeck_microphone), dmic), "OpenDeck microphone node must define a DMIC phandle.");
        static_assert(DT_NODE_HAS_STATUS_OKAY(DT_PHANDLE(DT_NODELABEL(opendeck_microphone), dmic)),
                      "OpenDeck microphone device must be enabled.");

        const device* const _device     = DEVICE_DT_GET(DT_PHANDLE(DT_NODELABEL(opendeck_microphone), dmic));
        void*               _block      = nullptr;
        bool                _configured = false;
        bool                _running    = false;
    };
}    // namespace opendeck::firmware::io::microphone
