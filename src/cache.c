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
    uint32_t cache_size;
    uint16_t pad;
    uint8_t ways;
} cache_layout_t;

typedef struct {
    uint16_t (*get_size_cb)(void);
    void *pad1[2];
    void (*invalidate_addr)(uint32_t addr, uint32_t size);
    void *pad2[3];
    void (*preload_end)(void);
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

void MMU_Set_Page_Mode(uint32_t mode)
{
    uint32_t val = REG_READ(SPI_MEM_MMU_POWER_CTRL_REG) & ~(3u << 3);
    REG_WRITE(SPI_MEM_MMU_POWER_CTRL_REG, val | ((mode & 3u) << 3));
}

uint32_t MMU_Get_Page_Mode(void)
{
    return (REG_READ(SPI_MEM_MMU_POWER_CTRL_REG) >> 3) & 3u;
}

uint32_t Cache_Address_Through_Cache(uint32_t addr)
{
    if (addr < 0x42000000u) {
        return 0u;
    }
    uint32_t page_mode = MMU_Get_Page_Mode();
    return addr < (0x42000000u + (0x01000000u >> page_mode));
}

void Cache_Invalidate_ICache_All(void)
{
    rom_cache_op_cb_t *cb = *(rom_cache_op_cb_t *volatile *)G_ROM_CACHE_OP_CB_ADDR;
    cb->invalidate_addr(0u, 0u);
}

void Cache_Mask_All(void)
{
    REG_SET_BIT(CACHE_L1_CACHE_BUS_CTRL_REG, 3u);
}

void Cache_UnMask_Dram0(void)
{
    REG_CLR_BIT(CACHE_L1_CACHE_BUS_CTRL_REG, 2u);
}

uint32_t Cache_ICache_Preload_Done(void)
{
    return REG_READ(CACHE_L1_PRELOAD_CTRL_REG) & 2u;
}

void Cache_End_ICache_Preload(void)
{
    rom_cache_op_cb_t *cb = *(rom_cache_op_cb_t *volatile *)G_ROM_CACHE_OP_CB_ADDR;
    cb->preload_end();
}

void Cache_Enable_ICache_Autoload(void)
{
    REG_SET_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 1u);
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

void Cache_Disable_ICache_PreLock(uint32_t section)
{
    if (section == 0u) {
        REG_CLR_BIT(CACHE_L1_PRELOCK_CTRL_REG, 1u);
    } else {
        REG_CLR_BIT(CACHE_L1_PRELOCK_CTRL_REG, 2u);
    }
}

void Cache_Enable_ICache(uint32_t autoload)
{
    REG_CLR_BIT(CACHE_L1_CACHE_BUS_CTRL_REG, 3u);
    Cache_Resume_ICache_Autoload(autoload);
}

uint32_t Cache_Set_IDROM_MMU_Size(uint32_t irom_size, uint32_t drom_size)
{
    if (irom_size + drom_size > 1024u) {
        return 1u;
    }
    if ((irom_size | drom_size) & 3u) {
        return 1u;
    }
    REG_WRITE(G_IROM_MMU_END_ADDR, irom_size);
    REG_WRITE(G_DROM_MMU_SIZE_ADDR, drom_size);
    return 0u;
}

uint32_t Cache_Get_IROM_MMU_End(void)
{
    return REG_READ(G_IROM_MMU_END_ADDR);
}

uint32_t Cache_Get_DROM_MMU_End(void)
{
    return REG_READ(G_IROM_MMU_END_ADDR) + REG_READ(G_DROM_MMU_SIZE_ADDR);
}

void Cache_MMU_Init(void)
{
    for (uint32_t i = 0; i < 256u; i++) {
        REG_WRITE(SPI_MEM_MMU_ITEM_INDEX_REG, i);
        REG_WRITE(SPI_MEM_MMU_ITEM_CONTENT_REG, 0u);
    }
}

uint32_t Cache_Get_Virtual_Addr(const cache_layout_t *mode, uint32_t way, uint32_t addr)
{
    uint32_t offset = (mode->cache_size / mode->ways) * way;
    int32_t page_mode = (int32_t)MMU_Get_Page_Mode();
    uint32_t mask = (uint32_t)(0x01000000 >> page_mode) - 1u;
    return 0x42000000u + addr + (offset & mask);
}
