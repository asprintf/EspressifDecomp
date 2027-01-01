/*
 * SPDX-FileCopyrightText: 2021 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fstrict-volatile-bitfields */
/* Partly based on ESP-IDF: components/hal/systimer_hal.c */

#include <stdbool.h>
#include <stdint.h>
#include "rom_data.h"

typedef struct {
    union {
        struct {
            uint32_t target0_hi : 20;
            uint32_t reserved20 : 12;
        };
        uint32_t val;
    } hi;
    uint32_t lo;
} systimer_time_reg_t;

typedef struct {
    uint32_t hi : 20;
    uint32_t reserved20 : 12;
    uint32_t lo;
} systimer_load_reg_t;

typedef union {
    struct {
        uint32_t period : 26;
        uint32_t reserved26 : 4;
        uint32_t period_mode : 1;
        uint32_t unit_sel : 1;
    };
    uint32_t val;
} systimer_target_conf_reg_t;

typedef union {
    struct {
        uint32_t reserved0 : 29;
        uint32_t value_valid : 1;
        uint32_t update : 1;
        uint32_t reserved31 : 1;
    };
    uint32_t val;
} systimer_unit_op_reg_t;

typedef struct {
    uint32_t hi : 20;
    uint32_t reserved20 : 12;
    uint32_t lo;
} systimer_value_reg_t;

typedef volatile struct {
    uint32_t conf;                              /* 0x00 */
    systimer_unit_op_reg_t unit0_op;            /* 0x04 */
    systimer_unit_op_reg_t unit1_op;            /* 0x08 */
    systimer_load_reg_t unit0_load;             /* 0x0c */
    systimer_load_reg_t unit1_load;             /* 0x14 */
    systimer_load_reg_t target0;                /* 0x1c */
    systimer_load_reg_t target1;                /* 0x24 */
    systimer_load_reg_t target2;                /* 0x2c */
    systimer_target_conf_reg_t target0_conf;    /* 0x34 */
    systimer_target_conf_reg_t target1_conf;    /* 0x38 */
    systimer_target_conf_reg_t target2_conf;    /* 0x3c */
    systimer_value_reg_t unit0_value;           /* 0x40 */
    systimer_value_reg_t unit1_value;           /* 0x48 */
    uint32_t comp0_load;                        /* 0x50 */
    uint32_t comp1_load;                        /* 0x54 */
    uint32_t comp2_load;                        /* 0x58 */
    uint32_t unit0_load_apply;                  /* 0x5c */
    uint32_t unit1_load_apply;                  /* 0x60 */
    uint32_t int_ena;                           /* 0x64 */
} systimer_dev_t;

typedef struct {
    systimer_dev_t *dev;
    uint64_t (*ticks_to_us)(uint64_t ticks);
    uint64_t (*us_to_ticks)(uint64_t us);
} systimer_hal_context_t;

typedef struct {
    uint64_t (*ticks_to_us)(uint64_t ticks);
    uint64_t (*us_to_ticks)(uint64_t us);
} systimer_tick_rate_ops_t;

typedef union {
    struct {
        uint32_t lo;
        uint32_t hi : 20;
        uint32_t reserved52 : 12;
    };
    uint64_t val;
} systimer_counter_value_t;

#define SYSTIMER_DEV            ((systimer_dev_t *)SYSTIMER)
#define SYSTIMER_CLK_EN         (1u << 31)
#define SYSTIMER_VALUE_HI_MASK  0x000FFFFFu

static inline void systimer_ll_enable_counter(systimer_dev_t *dev, uint32_t counter_id)
{
    dev->conf |= 1u << (30u - counter_id);
}

static inline void systimer_ll_counter_snapshot(systimer_dev_t *dev, uint32_t counter_id)
{
    if (counter_id == 0) {
        dev->unit0_op.update = 1;
    } else if (counter_id == 1) {
        dev->unit1_op.update = 1;
    }
}

static inline bool systimer_ll_is_counter_value_valid(systimer_dev_t *dev, uint32_t counter_id)
{
    if (counter_id == 0) {
        return dev->unit0_op.value_valid;
    } else if (counter_id == 1) {
        return dev->unit1_op.value_valid;
    }
    return false;
}

static inline uint32_t systimer_ll_get_counter_value_low(systimer_dev_t *dev, uint32_t counter_id)
{
    if (counter_id == 0) {
        return dev->unit0_value.lo;
    } else if (counter_id == 1) {
        return dev->unit1_value.lo;
    }
    return 0;
}

static inline uint32_t systimer_ll_get_counter_value_high(systimer_dev_t *dev, uint32_t counter_id)
{
    if (counter_id == 0) {
        return dev->unit0_value.hi;
    } else if (counter_id == 1) {
        return dev->unit1_value.hi;
    }
    return 0;
}

static inline void systimer_ll_enable_alarm(systimer_dev_t *dev, uint32_t alarm_id, bool en)
{
    if (en) {
        dev->conf |= 1 << (24 - alarm_id);
    } else {
        dev->conf &= ~(1 << (24 - alarm_id));
    }
}

static inline void systimer_ll_set_alarm_target(systimer_dev_t *dev, uint32_t alarm_id, uint64_t value)
{
    systimer_counter_value_t alarm = { .val = value };

    if (alarm_id == 0) {
        dev->target0.hi = alarm.hi;
        dev->target0.lo = alarm.lo;
    } else if (alarm_id == 1) {
        dev->target1.hi = alarm.hi;
        dev->target1.lo = alarm.lo;
    } else if (alarm_id == 2) {
        dev->target2.hi = alarm.hi;
        dev->target2.lo = alarm.lo;
    }
}

static inline void systimer_ll_set_alarm_period(systimer_dev_t *dev, uint32_t alarm_id, uint32_t period)
{
    if (alarm_id == 0) {
        dev->target0_conf.period = period;
    } else {
        switch (alarm_id) {
        case 1:
            dev->target1_conf.period = period;
            break;
        case 2:
            dev->target2_conf.period = period;
            break;
        }
    }
}

static inline void systimer_ll_apply_alarm_value(systimer_dev_t *dev, uint32_t alarm_id)
{
    if (alarm_id == 0) {
        dev->comp0_load = 1;
    } else {
        switch (alarm_id) {
        case 1:
            dev->comp1_load = 1;
            break;
        case 2:
            dev->comp2_load = 1;
            break;
        }
    }
}

static inline void systimer_ll_set_period_mode(systimer_dev_t *dev, uint32_t alarm_id, uint32_t mode)
{
    if (alarm_id == 0) {
        dev->target0_conf.period_mode = mode;
    } else {
        switch (alarm_id) {
        case 1:
            dev->target1_conf.period_mode = mode;
            break;
        case 2:
            dev->target2_conf.period_mode = mode;
            break;
        }
    }
}

static inline void systimer_ll_set_unit_sel(systimer_dev_t *dev, uint32_t alarm_id, uint32_t counter_id)
{
    if (alarm_id == 0) {
        dev->target0_conf.unit_sel = counter_id;
    } else {
        switch (alarm_id) {
        case 1:
            dev->target1_conf.unit_sel = counter_id;
            break;
        case 2:
            dev->target2_conf.unit_sel = counter_id;
            break;
        }
    }
}

static inline void systimer_ll_counter_can_stall_by_cpu(systimer_dev_t *dev, uint32_t counter_id, uint32_t cpu_id, bool can)
{
    uint32_t mask = 1u << ((28u - counter_id * 2) - cpu_id);

    if (can) {
        dev->conf |= mask;
    } else {
        dev->conf &= ~mask;
    }
}

static inline void systimer_ll_set_counter_value(systimer_dev_t *dev, uint32_t counter_id, uint64_t value)
{
    systimer_counter_value_t cnt = { .val = value };

    if (counter_id == 0) {
        dev->unit0_load.hi = cnt.hi;
        dev->unit0_load.lo = cnt.lo;
    } else if (counter_id == 1) {
        dev->unit1_load.hi = cnt.hi;
        dev->unit1_load.lo = cnt.lo;
    }
}

static inline void systimer_ll_apply_counter_value(systimer_dev_t *dev, uint32_t counter_id)
{
    if (counter_id == 0) {
        dev->unit0_load_apply = 1;
    } else if (counter_id == 1) {
        dev->unit1_load_apply = 1;
    }
}

void systimer_hal_init(systimer_hal_context_t *hal)
{
    hal->dev = SYSTIMER_DEV;
    hal->dev->conf |= SYSTIMER_CLK_EN;
}

void systimer_hal_deinit(systimer_hal_context_t *hal)
{
    hal->dev->conf &= ~SYSTIMER_CLK_EN;
    hal->dev = 0;
}

uint64_t systimer_hal_get_counter_value(systimer_hal_context_t *hal, uint32_t counter_id)
{
    uint32_t lo;
    uint32_t lo_start;
    uint32_t hi;

    systimer_ll_counter_snapshot(hal->dev, counter_id);
    while (!systimer_ll_is_counter_value_valid(hal->dev, counter_id)) {
    }

    lo_start = systimer_ll_get_counter_value_low(hal->dev, counter_id);
    do {
        lo = lo_start;
        hi = systimer_ll_get_counter_value_high(hal->dev, counter_id);
        lo_start = systimer_ll_get_counter_value_low(hal->dev, counter_id);
    } while (lo_start != lo);

    systimer_counter_value_t result;

    result.lo = lo;
    result.hi = hi;
    return result.val;
}

void systimer_hal_set_alarm_target(systimer_hal_context_t *hal, uint32_t alarm_id, uint64_t target)
{
    systimer_counter_value_t alarm = { .val = hal->us_to_ticks(target) };

    systimer_ll_enable_alarm(hal->dev, alarm_id, false);
    systimer_ll_set_alarm_target(hal->dev, alarm_id, alarm.val);
    systimer_ll_apply_alarm_value(hal->dev, alarm_id);
    systimer_ll_enable_alarm(hal->dev, alarm_id, true);
}

void systimer_hal_set_alarm_period(systimer_hal_context_t *hal, uint32_t alarm_id, uint32_t period)
{
    systimer_ll_enable_alarm(hal->dev, alarm_id, false);
    systimer_ll_set_alarm_period(hal->dev, alarm_id, hal->us_to_ticks(period));
    systimer_ll_apply_alarm_value(hal->dev, alarm_id);
    systimer_ll_enable_alarm(hal->dev, alarm_id, true);
}

uint64_t systimer_hal_get_alarm_value(systimer_hal_context_t *hal, uint32_t alarm_id)
{
    volatile uint32_t *dev = (volatile uint32_t *)hal->dev;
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
    systimer_counter_value_t new_count = {
        .val = systimer_hal_get_counter_value(hal, counter_id) + hal->us_to_ticks(time_us),
    };

    systimer_ll_set_counter_value(hal->dev, counter_id, new_count.val);
    systimer_ll_apply_counter_value(hal->dev, counter_id);
}

void systimer_hal_enable_counter(systimer_hal_context_t *hal, uint32_t counter_id)
{
    systimer_ll_enable_counter(hal->dev, counter_id);
}

void systimer_hal_select_alarm_mode(systimer_hal_context_t *hal, uint32_t alarm_id, uint32_t mode)
{
    switch (mode) {
    case 0:
        systimer_ll_set_period_mode(hal->dev, alarm_id, 0);
        break;
    case 1:
        systimer_ll_set_period_mode(hal->dev, alarm_id, 1);
        break;
    }
}

void systimer_hal_connect_alarm_counter(systimer_hal_context_t *hal, uint32_t alarm_id, uint32_t counter_id)
{
    systimer_ll_set_unit_sel(hal->dev, alarm_id, counter_id);
}

void systimer_hal_counter_can_stall_by_cpu(systimer_hal_context_t *hal, uint32_t counter_id, uint32_t cpu_id, bool can)
{
    systimer_ll_counter_can_stall_by_cpu(hal->dev, counter_id, cpu_id, can);
}

void systimer_hal_set_tick_rate_ops(systimer_hal_context_t *hal, const systimer_tick_rate_ops_t *ops)
{
    hal->ticks_to_us = ops->ticks_to_us;
    hal->us_to_ticks = ops->us_to_ticks;
}

uint64_t systimer_hal_get_time(systimer_hal_context_t *hal, uint32_t counter_id)
{
    return hal->ticks_to_us(systimer_hal_get_counter_value(hal, counter_id));
}

void systimer_hal_enable_alarm_int(systimer_hal_context_t *hal, uint32_t alarm_id)
{
    hal->dev->int_ena |= (1u << alarm_id);
}

void systimer_hal_on_apb_freq_update(void *hal, uint32_t apb_ticks_per_us)
{
    (void)hal;
    (void)apb_ticks_per_us;
}
