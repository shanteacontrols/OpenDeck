/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Modified for OpenDeck from Zephyr drivers/audio/dmic_rp2040_pio.c.
 * Only one reader, fixed format, single core. START/STOP and read are
 * serialized by the caller. DMA owns head, the reader owns tail until
 * it has finished decoding. An overrun discards the newest raw chunk.
 */
#include <opendeck/rp2040_dmic.h>
#include "filter.h"

#define DT_DRV_COMPAT opendeck_rp2040_pdm

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/audio/dmic.h>
#include <zephyr/drivers/clock_control.h>
#include <zephyr/drivers/dma.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/drivers/misc/pio_rpi_pico/pio_rpi_pico.h>
#include <zephyr/dt-bindings/dma/rpi-pico-dma-common.h>
#include <zephyr/logging/log.h>

#include <hardware/pio.h>

LOG_MODULE_REGISTER(opendeck_rp2040_dmic, CONFIG_AUDIO_DMIC_LOG_LEVEL);

#define RAW_BUFFER_SIZE 512
#define CHUNK_SAMPLES (RAW_BUFFER_SIZE / 8)
#define RAW_SLOTS 6

BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(DT_DRV_COMPAT) == 1);

#ifdef CONFIG_OPENDECK_RP2040_DMIC_DIAGNOSTICS
static struct capture_stats stats;

struct capture_stats capture_snapshot(void)
{
    unsigned key = irq_lock();
    struct capture_stats result = stats;
    stats = (struct capture_stats){0};
    irq_unlock(key);
    return result;
}
#endif

/* --- PIO program -------------------------------------------------------------
 *
 * Ported from ArduinoCore-mbed pdm.pio. Two instructions per PDM clock period:
 *
 * .program pdm_pio
 * .side_set 1
 * .wrap_target
 *     push iffull noblock  side 1   ; clk high, push 8-bit word when full
 *     in   pins, 1         side 0   ; clk low,  sample one bit from DIN
 * .wrap
 */
RPI_PICO_PIO_DEFINE_PROGRAM(pdm_pio, 0, 1, 0x9040, /* 0: push iffull noblock  side 1 */
                            0x4001                 /* 1: in   pins, 1         side 0 */
);

struct rp2040_pdm_config {
    const struct device *piodev;
    const struct pinctrl_dev_config *pcfg;
    const struct device *clk_dev;
    clock_control_subsys_t clk_id;
    const struct device *dma_dev;
    uint32_t dma_channel;
    uint8_t clk_pin;
    uint8_t din_pin;
    uint16_t gain;
};

struct rp2040_pdm_data {

    /* PIO */
    PIO pio;
    size_t sm;
    uint pio_offset;

    /* DMA */
    struct dma_config dma_cfg;
    struct dma_block_config dma_blk;

    uint8_t raw_buf[RAW_SLOTS][RAW_BUFFER_SIZE];
    unsigned head, tail;
    struct k_sem ready;
    volatile bool running;
    bool configured;
    struct filter_state filter;
    struct k_mem_slab *mem_slab;
    uint32_t block_size;
};

static unsigned advance(unsigned slot) { return slot + 1 == RAW_SLOTS ? 0 : slot + 1; }

static void rp2040_pdm_dma_cb(const struct device *dev, void *arg, uint32_t channel, int status)
{
    struct rp2040_pdm_data *data = arg;
    if (!data->running) {
        return;
    }
    unsigned next = advance(data->head);
    bool full = next == data->tail;
    unsigned target = full ? data->head : next;
    if (status < 0 || dma_reload(dev, channel, (uint32_t)&data->pio->rxf[data->sm],
                                 (uint32_t)data->raw_buf[target], RAW_BUFFER_SIZE) < 0) {
        pio_sm_set_enabled(data->pio, data->sm, false);
        data->running = false;
#ifdef CONFIG_OPENDECK_RP2040_DMIC_DIAGNOSTICS
        stats.errors++;
#endif
        k_sem_give(&data->ready);
        return;
    }
    if (full) {
#ifdef CONFIG_OPENDECK_RP2040_DMIC_DIAGNOSTICS
        stats.dropped++;
#endif
        return;
    }
    data->head = next;
    k_sem_give(&data->ready);
}

/* Program the (disabled) state machine for the given clock divider */
static void rp2040_pdm_sm_init(const struct rp2040_pdm_config *cfg, struct rp2040_pdm_data *data,
                               float clk_div)
{
    pio_sm_config c = pio_get_default_sm_config();

    sm_config_set_wrap(&c, data->pio_offset + RPI_PICO_PIO_GET_WRAP_TARGET(pdm_pio),
                       data->pio_offset + RPI_PICO_PIO_GET_WRAP(pdm_pio));
    /* Side-set drives the clock pin, IN reads from the DIN pin */
    sm_config_set_sideset(&c, 1, false, false);
    sm_config_set_sideset_pins(&c, cfg->clk_pin);
    sm_config_set_in_pins(&c, cfg->din_pin);
    /* Shift left, no autopush, push threshold = 8 bits */
    sm_config_set_in_shift(&c, false, false, 8);
    /* RX only: 8-deep FIFO gives the DMA re-arm more slack */
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
    sm_config_set_clkdiv(&c, clk_div);

    pio_sm_set_consecutive_pindirs(data->pio, data->sm, cfg->din_pin, 1, false);
    pio_sm_set_consecutive_pindirs(data->pio, data->sm, cfg->clk_pin, 1, true);
    pio_sm_set_pins_with_mask(data->pio, data->sm, 0, BIT(cfg->clk_pin));

    /* Leaves the state machine disabled; trigger START enables it */
    pio_sm_init(data->pio, data->sm, data->pio_offset, &c);
}

static int rp2040_pdm_configure(const struct device *dev, struct dmic_cfg *cfg)
{
    const struct rp2040_pdm_config *hw = dev->config;
    struct rp2040_pdm_data *data = dev->data;
    uint32_t hz;
    if (data->running) {
        return -EBUSY;
    }
    if (!cfg || cfg->channel.req_num_streams != 1 || cfg->channel.req_num_chan != 1 ||
        !cfg->streams || cfg->streams->pcm_width != 16 || cfg->streams->pcm_rate != 16000 ||
        cfg->io.min_pdm_clk_freq > 1024000 ||
        (cfg->io.max_pdm_clk_freq && cfg->io.max_pdm_clk_freq < 1024000) ||
        !cfg->streams->mem_slab || !cfg->streams->block_size ||
        cfg->streams->block_size % (CHUNK_SAMPLES * sizeof(int16_t)) ||
        cfg->streams->block_size > cfg->streams->mem_slab->info.block_size) {
        return -EINVAL;
    }
    int ret = clock_control_get_rate(hw->clk_dev, hw->clk_id, &hz);
    if (ret < 0) {
        return ret;
    }
    data->mem_slab = cfg->streams->mem_slab;
    data->block_size = cfg->streams->block_size;
    cfg->channel.act_num_chan = 1;
    cfg->channel.act_num_streams = 1;
    pio_sm_set_enabled(data->pio, data->sm, false);
    rp2040_pdm_sm_init(hw, data, (float)hz / 2048000.0f);
    data->configured = true;
    return 0;
}

static int rp2040_pdm_start(const struct device *dev)
{
    const struct rp2040_pdm_config *hw = dev->config;
    struct rp2040_pdm_data *data = dev->data;
    struct dma_config *dcfg = &data->dma_cfg;
    struct dma_block_config *blk = &data->dma_blk;
    int ret;

    k_sem_reset(&data->ready);
    data->head = data->tail = 0;
    data->filter = (struct filter_state){0};

    /* PIO RX FIFO -> raw_buf[0], 8-bit transfers paced by the SM's RX DREQ */
    memset(dcfg, 0, sizeof(*dcfg));
    memset(blk, 0, sizeof(*blk));
    dcfg->channel_direction = PERIPHERAL_TO_MEMORY;
    dcfg->dma_slot = RPI_PICO_DMA_DREQ_TO_SLOT(pio_get_dreq(data->pio, data->sm, false));
    dcfg->source_data_size = 1;
    dcfg->dest_data_size = 1;
    dcfg->source_burst_length = 1;
    dcfg->dest_burst_length = 1;
    dcfg->block_count = 1;
    dcfg->head_block = blk;
    dcfg->dma_callback = rp2040_pdm_dma_cb;
    dcfg->user_data = data;
    blk->source_address = (uint32_t)&data->pio->rxf[data->sm];
    blk->dest_address = (uint32_t)data->raw_buf[0];
    blk->block_size = RAW_BUFFER_SIZE;
    blk->source_addr_adj = DMA_ADDR_ADJ_NO_CHANGE;
    blk->dest_addr_adj = DMA_ADDR_ADJ_INCREMENT;

    ret = dma_config(hw->dma_dev, hw->dma_channel, dcfg);
    if (ret < 0) {
        LOG_ERR("dma_config failed %d", ret);
        return ret;
    }

    /* Start the PDM clock from a clean state machine */
    pio_sm_clear_fifos(data->pio, data->sm);
    pio_sm_restart(data->pio, data->sm);
    pio_sm_exec(data->pio, data->sm, pio_encode_jmp(data->pio_offset));

    data->running = true;
    ret = dma_start(hw->dma_dev, hw->dma_channel);
    if (ret < 0) {
        data->running = false;
        LOG_ERR("dma_start failed %d", ret);
        return ret;
    }
    pio_sm_set_enabled(data->pio, data->sm, true);

    return 0;
}

static void rp2040_pdm_stop(const struct device *dev)
{
    const struct rp2040_pdm_config *hw = dev->config;
    struct rp2040_pdm_data *data = dev->data;
    struct dma_status stat = {.busy = true};

    data->running = false;
    pio_sm_set_enabled(data->pio, data->sm, false);
    dma_stop(hw->dma_dev, hw->dma_channel);

    /* dma_stop() does not wait for the abort to complete */
    for (int i = 0; i < 1000 && stat.busy; i++) {
        if (dma_get_status(hw->dma_dev, hw->dma_channel, &stat) < 0) {
            break;
        }
    }
}

static int rp2040_pdm_trigger(const struct device *dev, enum dmic_trigger cmd)
{
    struct rp2040_pdm_data *data = dev->data;

    switch (cmd) {
    case DMIC_TRIGGER_START:
        if (!data->configured) {
            return -EIO;
        }
        if (data->running) {
            return 0;
        }
        return rp2040_pdm_start(dev);

    case DMIC_TRIGGER_STOP:
        if (data->running) {
            rp2040_pdm_stop(dev);
        }
        return 0;

    default:
        return -EINVAL;
    }
}

static int rp2040_pdm_read(const struct device *dev, uint8_t stream, void **buf, size_t *size,
                           int32_t timeout)
{
    const struct rp2040_pdm_config *hw = dev->config;
    struct rp2040_pdm_data *data = dev->data;
    if (stream != 0 || !data->running) {
        return -EIO;
    }
    k_timepoint_t end = sys_timepoint_calc(timeout == SYS_FOREVER_MS ? K_FOREVER : K_MSEC(timeout));
    void *block;
    int ret = k_mem_slab_alloc(data->mem_slab, &block, K_NO_WAIT);
    if (ret < 0) {
        return ret;
    }
    for (unsigned i = 0; i < data->block_size / sizeof(int16_t); i += CHUNK_SAMPLES) {
        ret = k_sem_take(&data->ready, sys_timepoint_timeout(end));
        if (ret < 0 || !data->running) {
            k_mem_slab_free(data->mem_slab, block);
            return ret < 0 ? ret : -EIO;
        }
#ifdef CONFIG_OPENDECK_RP2040_DMIC_DIAGNOSTICS
        uint32_t start = k_cycle_get_32();
#endif
        decimate(&data->filter, data->raw_buf[data->tail], (int16_t *)block + i, CHUNK_SAMPLES,
                 hw->gain);
#ifdef CONFIG_OPENDECK_RP2040_DMIC_DIAGNOSTICS
        uint32_t elapsed = k_cycle_get_32() - start;
#endif
        unsigned key = irq_lock();
        data->tail = advance(data->tail);
        irq_unlock(key);
#ifdef CONFIG_OPENDECK_RP2040_DMIC_DIAGNOSTICS
        stats.chunks++;
        stats.cycles += elapsed;
        stats.max_cycles = MAX(stats.max_cycles, elapsed);
#endif
    }
    *buf = block;
    *size = data->block_size;
    return 0;
}

static DEVICE_API(dmic, rp2040_pdm_ops) = {
    .configure = rp2040_pdm_configure,
    .trigger = rp2040_pdm_trigger,
    .read = rp2040_pdm_read,
};

/* --- Driver instance init --------------------------------------------------- */

static int rp2040_pdm_init(const struct device *dev)
{
    const struct rp2040_pdm_config *hw = dev->config;
    struct rp2040_pdm_data *data = dev->data;
    int ret;

    if (!device_is_ready(hw->piodev) || !device_is_ready(hw->dma_dev) ||
        !device_is_ready(hw->clk_dev)) {
        return -ENODEV;
    }

    ret = pinctrl_apply_state(hw->pcfg, PINCTRL_STATE_DEFAULT);
    if (ret < 0) {
        return ret;
    }

    data->pio = pio_rpi_pico_get_pio(hw->piodev);

    if (!pio_can_add_program(data->pio, RPI_PICO_PIO_GET_PROGRAM(pdm_pio))) {
        return -EBUSY;
    }

    ret = pio_rpi_pico_allocate_sm(hw->piodev, &data->sm);
    if (ret < 0) {
        return ret;
    }

    data->pio_offset = pio_add_program(data->pio, RPI_PICO_PIO_GET_PROGRAM(pdm_pio));

    k_sem_init(&data->ready, 0, RAW_SLOTS);
    return 0;
}

BUILD_ASSERT(DT_INST_PROP(0, gain) == 4 || DT_INST_PROP(0, gain) == 8 ||
             DT_INST_PROP(0, gain) == 16);
/* --- DT instance macro ------------------------------------------------------ */

#define RP2040_PDM_INIT(inst)                                                                      \
    PINCTRL_DT_INST_DEFINE(inst);                                                                  \
    static struct rp2040_pdm_data rp2040_pdm_data_##inst;                                          \
    static const struct rp2040_pdm_config rp2040_pdm_cfg_##inst = {                                \
        .piodev = DEVICE_DT_GET(DT_INST_PARENT(inst)),                                             \
        .pcfg = PINCTRL_DT_INST_DEV_CONFIG_GET(inst),                                              \
        .clk_dev = DEVICE_DT_GET(DT_INST_CLOCKS_CTLR(inst)),                                       \
        .clk_id = (clock_control_subsys_t)DT_INST_PHA_BY_IDX(inst, clocks, 0, clk_id),             \
        .dma_dev = DEVICE_DT_GET(DT_INST_DMAS_CTLR_BY_NAME(inst, rx)),                             \
        .dma_channel = DT_INST_DMAS_CELL_BY_NAME(inst, rx, channel),                               \
        .clk_pin = DT_INST_RPI_PICO_PIO_PIN_BY_NAME(inst, default, 0, clk_gpio, 0),                \
        .din_pin = DT_INST_RPI_PICO_PIO_PIN_BY_NAME(inst, default, 0, din_gpio, 0),                \
        .gain = DT_INST_PROP(inst, gain),                                                          \
    };                                                                                             \
    DEVICE_DT_INST_DEFINE(inst, rp2040_pdm_init, NULL, &rp2040_pdm_data_##inst,                    \
                          &rp2040_pdm_cfg_##inst, POST_KERNEL, CONFIG_AUDIO_DMIC_INIT_PRIORITY,    \
                          &rp2040_pdm_ops);

DT_INST_FOREACH_STATUS_OKAY(RP2040_PDM_INIT)
