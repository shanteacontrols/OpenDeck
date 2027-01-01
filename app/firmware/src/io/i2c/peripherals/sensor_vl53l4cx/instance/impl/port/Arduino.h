/*
 * Copyright (c) 2026 Igor Petrovic
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>
#include <zephyr/kernel.h>

// NOLINTBEGIN(readability-identifier-naming)

#define OUTPUT 1
#define INPUT  0
#define HIGH   1
#define LOW    0

/**
 * @brief Accepts an Arduino pin direction request without changing board GPIOs.
 *
 * @param pin Arduino pin number.
 * @param mode Requested Arduino pin mode.
 */
inline void pinMode([[maybe_unused]] int pin, [[maybe_unused]] int mode)
{
}

/**
 * @brief Accepts an Arduino output request without driving a pin.
 *
 * @param pin Arduino pin number.
 * @param value Requested digital output level.
 */
inline void digitalWrite([[maybe_unused]] int pin, [[maybe_unused]] int value)
{
}

/**
 * @brief Suspends the calling thread for a millisecond delay.
 *
 * @param ms Delay in milliseconds.
 */
inline void delay(uint32_t ms)
{
    k_sleep(K_MSEC(ms));
}

/**
 * @brief Suspends the calling thread for a microsecond delay.
 *
 * @param us Delay in microseconds.
 */
inline void delayMicroseconds(uint32_t us)
{
    k_sleep(K_USEC(us));
}

/**
 * @brief Reads the Zephyr uptime counter.
 *
 * @return Milliseconds since boot modulo 2^32.
 */
inline uint32_t millis()
{
    return k_uptime_get_32();
}

// NOLINTEND(readability-identifier-naming)
