#pragma once
#include <stdint.h>

#ifdef CONFIG_OPENDECK_RP2040_DMIC_DIAGNOSTICS
struct capture_stats {
    uint32_t chunks, cycles, max_cycles, dropped, errors;
};

/** Read and clear the counters from the thread that calls dmic_read(). */
#ifdef __cplusplus
extern "C"
#endif
struct capture_stats capture_snapshot(void);
#endif
