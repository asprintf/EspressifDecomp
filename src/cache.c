/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"

typedef struct {
    uint16_t icache_size;
    uint16_t icache_line_size;
    uint16_t icache_ways;
    uint8_t dcache_flag;
} cache_mode_t;

typedef struct {
    uint16_t (*get_size_cb)(void);
} rom_cache_op_cb_t;

uint32_t Cache_Get_ICache_Line_Size(void)
{
    return 32u;
}

void Cache_Get_Mode(cache_mode_t *mode)
{
    mode->icache_size = 0x4000u;
    mode->icache_line_size = 0u;
    rom_cache_op_cb_t *cb = *(rom_cache_op_cb_t *volatile *)G_ROM_CACHE_OP_CB_ADDR;
    mode->icache_ways = cb->get_size_cb();
    mode->dcache_flag = 8u;
}

uint32_t Cache_Address_Through_Cache(uint32_t addr)
{
    if (addr < 0x42000000u) {
        return 0u;
    }
    uint32_t page_mode = MMU_Get_Page_Mode();
    return addr < (0x42000000u + (0x01000000u >> page_mode));
}

uint32_t Cache_Suspend_ICache_Autoload(void)
{
    uint32_t enabled = REG_READ(CACHE_L1_AUTOLOAD_CTRL_REG) & 1u;
    if (enabled) {
        REG_CLR_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 1u);
        while (!(REG_READ(CACHE_L1_AUTOLOAD_CTRL_REG) & 2u)) {
        }
    }
    return enabled;
}

void Cache_Freeze_ICache_Disable(void)
{
    REG_CLR_BIT(CACHE_L1_CACHE_CTRL_REG, 0x0000F000u);
    while (REG_READ(CACHE_L1_CACHE_CTRL_REG) & (1u << 18)) {
    }
}

void Cache_Resume_ICache_Autoload(uint32_t autoload)
{
    if (autoload) {
        REG_SET_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 1u);
    }
}
