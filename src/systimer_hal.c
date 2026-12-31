/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include "rom_data.h"

#define SYSTIMER_BASE           ((volatile uint32_t *)0x6000B000u)
#define SYSTIMER_CLK_EN         (1u << 31)
#define SYSTIMER_UPDATE         (1u << 30)
#define SYSTIMER_VALUE_VALID    (1u << 29)
#define SYSTIMER_VALUE_HI_MASK  0x000FFFFFu
#define SYSTIMER_PERIOD_MASK    0x03FFFFFFu
#define SYSTIMER_TARGET_MODE    (1u << 30)
#define SYSTIMER_TARGET_UNIT_BIT 31

typedef struct {
    volatile uint32_t *dev;
    uint64_t (*us_to_ticks)(uint64_t us);
    uint64_t (*ticks_to_us)(uint64_t ticks);
} systimer_hal_context_t;

void systimer_hal_init(systimer_hal_context_t *hal)
{
    hal->dev = SYSTIMER;
    hal->dev[0] |= SYSTIMER_CLK_EN;
}

void systimer_hal_deinit(systimer_hal_context_t *hal)
{
    hal->dev[0] &= ~SYSTIMER_CLK_EN;
    hal->dev = 0;
}

uint64_t systimer_hal_get_counter_value(systimer_hal_context_t *hal, uint32_t counter_id)
{
    volatile uint32_t *dev = hal->dev;
    uint32_t lo;
    uint32_t hi;
    uint32_t hi_prev;

    if (counter_id == 0u) {
        dev[1] |= SYSTIMER_UPDATE;
    } else if (counter_id == 1u) {
        dev[2] |= SYSTIMER_UPDATE;
    }

    for (;;) {
        uint32_t op = 0u;
        if (counter_id == 0u) {
            op = dev[1];
        } else if (counter_id == 1u) {
            op = dev[2];
        } else {
            continue;
        }
        if ((op & SYSTIMER_VALUE_VALID) != 0u) {
            break;
        }
    }

    if (counter_id == 0u) {
        hi_prev = dev[17];
    } else if (counter_id == 1u) {
        hi_prev = dev[19];
    } else {
        hi_prev = 0u;
    }

    do {
        if (counter_id == 0u) {
            lo = dev[16] & SYSTIMER_VALUE_HI_MASK;
            hi = dev[17];
        } else if (counter_id == 1u) {
            lo = dev[18] & SYSTIMER_VALUE_HI_MASK;
            hi = dev[19];
        } else {
            lo = 0u;
            hi = 0u;
        }
        if (hi_prev == hi) {
            break;
        }
        hi_prev = hi;
    } while (1);

    return ((uint64_t)(hi & SYSTIMER_VALUE_HI_MASK) << 32) | lo;
}

void systimer_hal_set_alarm_target(systimer_hal_context_t *hal, uint32_t alarm_id, uint64_t target)
{
    uint64_t ticks = hal->us_to_ticks(target);
    volatile uint32_t *dev = hal->dev;
    uint32_t mask = 1u << (24u - alarm_id);

    dev[0] &= ~mask;

    uint32_t lo = (uint32_t)ticks;
    uint32_t hi = (uint32_t)(ticks >> 32) & SYSTIMER_VALUE_HI_MASK;

    if (alarm_id == 0u) {
        dev[7] = (dev[7] & ~SYSTIMER_VALUE_HI_MASK) | hi;
        dev[8] = lo;
        dev[20] = 1u;
    } else if (alarm_id == 1u) {
        dev[9] = (dev[9] & ~SYSTIMER_VALUE_HI_MASK) | hi;
        dev[10] = lo;
        dev[21] = 1u;
    } else if (alarm_id == 2u) {
        dev[11] = (dev[11] & ~SYSTIMER_VALUE_HI_MASK) | hi;
        dev[12] = lo;
        dev[22] = 1u;
    }

    dev[0] |= mask;
}

void systimer_hal_set_alarm_period(systimer_hal_context_t *hal, uint32_t alarm_id, uint32_t period)
{
    volatile uint32_t *dev = hal->dev;
    uint32_t mask = 1u << (24u - alarm_id);

    dev[0] &= ~mask;

    uint32_t ticks = (uint32_t)hal->us_to_ticks(period) & SYSTIMER_PERIOD_MASK;

    if (alarm_id == 0u) {
        dev[13] = (dev[13] & ~SYSTIMER_PERIOD_MASK) | ticks;
    } else if (alarm_id == 1u) {
        dev[14] = (dev[14] & ~SYSTIMER_PERIOD_MASK) | ticks;
    } else if (alarm_id == 2u) {
        dev[15] = (dev[15] & ~SYSTIMER_PERIOD_MASK) | ticks;
    }

    dev = hal->dev;
    if (alarm_id == 0u) {
        dev[20] = 1u;
    } else if (alarm_id == 1u) {
        dev[21] = 1u;
    } else if (alarm_id == 2u) {
        dev[22] = 1u;
    }

    dev[0] |= mask;
}

uint64_t systimer_hal_get_alarm_value(systimer_hal_context_t *hal, uint32_t alarm_id)
{
    volatile uint32_t *dev = hal->dev;
    uint32_t lo;
    uint32_t hi;

    if (alarm_id == 0u) {
        hi = dev[7];
        lo = dev[8];
    } else if (alarm_id == 1u) {
        hi = dev[9];
        lo = dev[10];
    } else if (alarm_id == 2u) {
        hi = dev[11];
        lo = dev[12];
    } else {
        return 0u;
    }

    return ((uint64_t)(hi & SYSTIMER_VALUE_HI_MASK) << 32) | lo;
}

void systimer_hal_counter_value_advance(systimer_hal_context_t *hal, uint32_t counter_id, int64_t time_us)
{
    uint64_t cur = systimer_hal_get_counter_value(hal, counter_id);
    uint64_t val = cur + hal->us_to_ticks((uint64_t)time_us);
    volatile uint32_t *dev = hal->dev;
    uint32_t hi = (uint32_t)(val >> 32) & SYSTIMER_VALUE_HI_MASK;
    uint32_t lo = (uint32_t)val;

    if (counter_id == 0u) {
        dev[3] = (dev[3] & ~SYSTIMER_VALUE_HI_MASK) | hi;
        dev[4] = lo;
        dev[23] = 1u;
    } else if (counter_id == 1u) {
        dev[5] = (dev[5] & ~SYSTIMER_VALUE_HI_MASK) | hi;
        dev[6] = lo;
        dev[24] = 1u;
    }
}

void systimer_hal_enable_counter(systimer_hal_context_t *hal, uint32_t counter_id)
{
    hal->dev[0] |= 1u << (30u - counter_id);
}

void systimer_hal_select_alarm_mode(systimer_hal_context_t *hal, uint32_t alarm_id, uint32_t mode)
{
    if (mode == 0u) {
        volatile uint32_t *dev = hal->dev;
        if (alarm_id == 0u) {
            dev[13] &= ~SYSTIMER_TARGET_MODE;
        } else if (alarm_id == 1u) {
            dev[14] &= ~SYSTIMER_TARGET_MODE;
        } else if (alarm_id == 2u) {
            dev[15] &= ~SYSTIMER_TARGET_MODE;
        }
    } else if (mode == 1u) {
        volatile uint32_t *dev = hal->dev;
        if (alarm_id == 0u) {
            dev[13] |= SYSTIMER_TARGET_MODE;
        } else if (alarm_id == 1u) {
            dev[14] |= SYSTIMER_TARGET_MODE;
        } else if (alarm_id == 2u) {
            dev[15] |= SYSTIMER_TARGET_MODE;
        }
    }
}

void systimer_hal_connect_alarm_counter(systimer_hal_context_t *hal, uint32_t alarm_id, uint32_t counter_id)
{
    volatile uint32_t *dev = hal->dev;
    uint32_t bit = counter_id << SYSTIMER_TARGET_UNIT_BIT;
    uint32_t mask = ~(1u << SYSTIMER_TARGET_UNIT_BIT);

    if (alarm_id == 0u) {
        dev[13] = (dev[13] & mask) | bit;
    } else if (alarm_id == 1u) {
        dev[14] = (dev[14] & mask) | bit;
    } else if (alarm_id == 2u) {
        dev[15] = (dev[15] & mask) | bit;
    }
}

void systimer_hal_counter_can_stall_by_cpu(systimer_hal_context_t *hal, uint32_t counter_id, uint32_t cpu_id, bool can)
{
    volatile uint32_t *dev = hal->dev;
    uint32_t shift = (28u - cpu_id) - 2u * counter_id;
    uint32_t mask = 1u << shift;

    if (can) {
        dev[0] |= mask;
    } else {
        dev[0] &= ~mask;
    }
}
