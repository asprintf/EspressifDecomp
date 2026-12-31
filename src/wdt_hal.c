/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fbuiltin -fstrict-volatile-bitfields */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "rom_regs.h"

#define WDT_WP_KEY          0x50D83AA1u
#define TIMG0_BASE          ((volatile uint32_t *)0x60009000u)
#define TIMG1_BASE          ((volatile uint32_t *)0x6000A000u)
#define LP_WDT_BASE         ((volatile uint32_t *)0x600B1C00u)

#define WDT_EN_BIT          (1u << 31)
#define RWDT_STG0_MASK      0x70000000u
#define RWDT_STG1_MASK      0x0E000000u
#define RWDT_STG2_MASK      0x01C00000u
#define RWDT_STG3_MASK      0x00380000u
#define RWDT_STG_HOLD_ALL   (RWDT_STG0_MASK | RWDT_STG1_MASK | RWDT_STG2_MASK | RWDT_STG3_MASK)

#define MWDT_STG0_MASK      0x60000000u
#define MWDT_STG1_MASK      0x18000000u
#define MWDT_STG2_MASK      0x06000000u
#define MWDT_STG3_MASK      0x01800000u
#define MWDT_CONF_UPDATE_EN (1u << 22)

typedef union {
    struct {
        uint32_t reserved0 : 12;
        uint32_t appcpu_reset_en : 1;
        uint32_t procpu_reset_en : 1;
        uint32_t flashboot_mod_en : 1;
        uint32_t sys_reset_length : 3;
        uint32_t cpu_reset_length : 3;
        uint32_t use_xtal : 1;
        uint32_t conf_update_en : 1;
        uint32_t stg3 : 2;
        uint32_t stg2 : 2;
        uint32_t stg1 : 2;
        uint32_t stg0 : 2;
        uint32_t en : 1;
    };
    uint32_t val;
} mwdt_config0_t;

typedef union {
    struct {
        uint32_t reserved0 : 9;
        uint32_t pause_in_slp : 1;
        uint32_t appcpu_reset_en : 1;
        uint32_t procpu_reset_en : 1;
        uint32_t flashboot_mod_en : 1;
        uint32_t sys_reset_length : 3;
        uint32_t cpu_reset_length : 3;
        uint32_t stg3 : 3;
        uint32_t stg2 : 3;
        uint32_t stg1 : 3;
        uint32_t stg0 : 3;
        uint32_t en : 1;
    };
    uint32_t val;
} rwdt_config0_t;

typedef struct {
    uint32_t reserved0[13];
    struct {
        uint32_t reserved0 : 16;
        uint32_t wdt_delay_sel : 2;
        uint32_t reserved18 : 14;
    } rd_repeat_data1;
} efuse_wdt_dev_t;

#define EFUSE               ((volatile efuse_wdt_dev_t *)0x600B0800u)

typedef struct {
    uint32_t reserved0 : 31;
    uint32_t wdt : 1;
} rwdt_int_reg_t;

typedef struct {
    uint32_t t0 : 1;
    uint32_t wdt : 1;
    uint32_t reserved2 : 30;
} timg_int_reg_t;

typedef struct {
    uint32_t inst;
    volatile uint32_t *regs;
} wdt_hal_context_t;

void wdt_hal_init(wdt_hal_context_t *hal, uint32_t wdt_inst, uint32_t prescaler, bool enable_intr)
{
    memset(hal, 0, sizeof(*hal));

    if (wdt_inst == 1u) {
        hal->regs = TIMG0_BASE;
    } else if (wdt_inst == 2u) {
        hal->regs = TIMG1_BASE;
    } else {
        hal->regs = LP_WDT_BASE;
    }
    hal->inst = wdt_inst;

    volatile uint32_t *regs = hal->regs;

    if (wdt_inst == 0u) {
        regs[7] = WDT_WP_KEY;
        regs[0] &= ~WDT_EN_BIT;
        regs[0] &= ~RWDT_STG0_MASK;
        regs[0] &= ~RWDT_STG1_MASK;
        regs[0] &= ~RWDT_STG2_MASK;
        regs[0] &= ~RWDT_STG3_MASK;
        regs[5] &= ~(1u << 8);
        regs[13] |= WDT_EN_BIT;
        ((volatile rwdt_int_reg_t *)&regs[12])->wdt = enable_intr;
        regs[0] |= (1u << 11);
        regs[0] |= (1u << 9);
        regs[0] |= (0x7u << 16);
        regs[0] |= (0x7u << 13);
        regs[7] = 0u;
    } else {
        regs[25] = WDT_WP_KEY;
        regs[18] &= ~WDT_EN_BIT;
        regs[18] &= ~MWDT_STG0_MASK;
        regs[18] |= MWDT_CONF_UPDATE_EN;
        regs[18] &= ~MWDT_STG1_MASK;
        regs[18] |= MWDT_CONF_UPDATE_EN;
        regs[18] &= ~MWDT_STG2_MASK;
        regs[18] |= MWDT_CONF_UPDATE_EN;
        regs[18] &= ~MWDT_STG3_MASK;
        regs[18] |= MWDT_CONF_UPDATE_EN;
        regs[31] |= (1u << 1);
        ((volatile timg_int_reg_t *)&regs[28])->wdt = enable_intr;
        regs[18] |= (0x7u << 18);
        regs[18] |= MWDT_CONF_UPDATE_EN;
        regs[18] |= (0x7u << 15);
        regs[18] |= MWDT_CONF_UPDATE_EN;
        regs[19] = (regs[19] & 0x0000FFFFu) | (prescaler << 16);
        regs[18] |= MWDT_CONF_UPDATE_EN;
        regs[25] = 0u;
    }
}

void wdt_hal_deinit(wdt_hal_context_t *hal)
{
    uint32_t inst = hal->inst;
    volatile uint32_t *regs = hal->regs;

    if (inst == 0u) {
        regs[7] = WDT_WP_KEY;
        regs[6] |= WDT_EN_BIT;
        regs[0] &= ~WDT_EN_BIT;
        regs[13] |= WDT_EN_BIT;
        regs[12] &= ~WDT_EN_BIT;
        regs[7] = 0u;
    } else {
        regs[25] = WDT_WP_KEY;
        regs[24] = 1u;
        regs[18] &= ~WDT_EN_BIT;
        regs[31] |= (1u << 1);
        regs[28] &= ~(1u << 1);
        regs[25] = 0u;
    }
    hal->regs = 0;
}

void wdt_hal_config_stage(wdt_hal_context_t *hal, uint32_t stage, uint32_t timeout, uint32_t behavior)
{
    volatile uint32_t *regs = hal->regs;

    if (hal->inst == 0u) {
        switch (stage) {
        case 0:
            ((volatile rwdt_config0_t *)regs)->stg0 = behavior;
            regs[1] = timeout >> (1 + EFUSE->rd_repeat_data1.wdt_delay_sel);
            break;
        case 1:
            ((volatile rwdt_config0_t *)regs)->stg1 = behavior;
            regs[2] = timeout;
            break;
        case 2:
            ((volatile rwdt_config0_t *)regs)->stg2 = behavior;
            regs[3] = timeout;
            break;
        case 3:
            ((volatile rwdt_config0_t *)regs)->stg3 = behavior;
            regs[4] = timeout;
            break;
        default:
            abort();
        }
    } else {
        switch (stage) {
        case 0:
            ((volatile mwdt_config0_t *)&regs[18])->stg0 = behavior;
            regs[20] = timeout;
            break;
        case 1:
            ((volatile mwdt_config0_t *)&regs[18])->stg1 = behavior;
            regs[21] = timeout;
            break;
        case 2:
            ((volatile mwdt_config0_t *)&regs[18])->stg2 = behavior;
            regs[22] = timeout;
            break;
        case 3:
            ((volatile mwdt_config0_t *)&regs[18])->stg3 = behavior;
            regs[23] = timeout;
            break;
        default:
            break;
        }
        ((volatile mwdt_config0_t *)&regs[18])->conf_update_en = 1;
    }
}

void wdt_hal_write_protect_disable(wdt_hal_context_t *hal)
{
    uint32_t inst = hal->inst;
    volatile uint32_t *regs = hal->regs;

    if (inst == 0u) {
        regs[7] = WDT_WP_KEY;
    } else {
        regs[25] = WDT_WP_KEY;
    }
}

void wdt_hal_write_protect_enable(wdt_hal_context_t *hal)
{
    uint32_t inst = hal->inst;
    volatile uint32_t *regs = hal->regs;

    if (inst == 0u) {
        regs[7] = 0u;
    } else {
        regs[25] = 0u;
    }
}

void wdt_hal_enable(wdt_hal_context_t *hal)
{
    uint32_t inst = hal->inst;
    volatile uint32_t *regs = hal->regs;

    if (inst == 0u) {
        regs[6] |= WDT_EN_BIT;
        regs[0] |= WDT_EN_BIT;
    } else {
        regs[24] = 1u;
        regs[18] |= WDT_EN_BIT;
    }
}

void wdt_hal_disable(wdt_hal_context_t *hal)
{
    uint32_t inst = hal->inst;
    volatile uint32_t *regs = hal->regs;

    if (inst == 0u) {
        regs[0] &= ~WDT_EN_BIT;
    } else {
        regs[18] &= ~WDT_EN_BIT;
    }
}

void wdt_hal_handle_intr(wdt_hal_context_t *hal)
{
    uint32_t inst = hal->inst;
    volatile uint32_t *regs = hal->regs;

    if (inst == 0u) {
        regs[6] |= WDT_EN_BIT;
        regs[13] |= WDT_EN_BIT;
    } else {
        regs[24] = 1u;
        regs[31] |= (1u << 1);
    }
}

void wdt_hal_feed(wdt_hal_context_t *hal)
{
    uint32_t inst = hal->inst;
    volatile uint32_t *regs = hal->regs;

    if (inst == 0u) {
        regs[6] |= WDT_EN_BIT;
    } else {
        regs[24] = 1u;
    }
}

void wdt_hal_set_flashboot_en(wdt_hal_context_t *hal, int enable)
{
    uint32_t inst = hal->inst;
    volatile uint32_t *regs = hal->regs;
    uint32_t val = (uint32_t)enable & 1u;

    if (inst == 0u) {
        regs[0] = (val << 12) | (regs[0] & ~(1u << 12));
    } else {
        regs[18] = (regs[18] & ~(1u << 14)) | (val << 14);
        regs[18] |= MWDT_CONF_UPDATE_EN;
    }
}

void disable_default_watchdog(void)
{
    volatile uint32_t *reg = (volatile uint32_t *)LP_WDT_CONFIG0_REG;
    *reg &= ~(1u << 12);
    wdt_hal_set_flashboot_en(0, 0);
}

bool wdt_hal_is_enabled(const wdt_hal_context_t *hal)
{
    if (hal->inst == 0u) {
        return (hal->regs[0] >> 31) != 0u;
    }
    return (hal->regs[18] >> 31) != 0u;
}
