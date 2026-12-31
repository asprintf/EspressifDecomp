/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fno-tree-dominator-opts -fno-ipa-pure-const */

#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "rom_regs.h"
#include "rom_data.h"

typedef struct {
    uint32_t icache_size;
    uint16_t icache_ways;
    uint8_t dcache_flag;
} cache_mode_t;

typedef struct {
    uint32_t cache_size;
    uint16_t pad;
    uint8_t ways;
} cache_layout_t;

typedef struct rom_cache_op_cb {
    uint16_t (*get_size_cb)(void);
    uint32_t (*addr_through_cache)(uint32_t addr);
    void *pad1;
    void (*invalidate_addr)(uint32_t addr, uint32_t size);
    void (*lock_addr)(uint32_t addr, uint32_t size);
    void (*unlock_addr)(uint32_t addr, uint32_t size);
    uint32_t (*suspend_autoload)(void);
    void (*preload_end)(void);
    uint32_t (*disable_preload)(uint32_t val);
    void (*resume_preload)(uint32_t val);
    int (*op_addr)(uint32_t addr, uint32_t size, uint32_t line_size, uint32_t max_size,
                   void (*op_fn)(uint32_t, uint32_t));
} rom_cache_op_cb_t;

typedef struct rom_cache_if {
    void (*start_op)(void);
    void (*end_op)(void);
} rom_cache_if_t;

/* Defined here so that GCC addresses them through section anchors, as the ROM does. */
rom_cache_op_cb_t *rom_cache_internal_table_ptr;
rom_cache_if_t *rom_cache_op_cb;
uint32_t s_cache_drom_mmu_size;
uint32_t s_cache_irom_mmu_size;

__attribute__((noinline))
uint32_t Cache_Get_ICache_Line_Size(void)
{
    return 32u;
}

void Cache_Get_Mode(cache_mode_t *mode)
{
    mode->icache_size = 0x4000u;
    mode->icache_ways = rom_cache_internal_table_ptr->get_size_cb();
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
    return addr < (0x42000000u + (uint32_t)(0x01000000 >> page_mode));
}

void Cache_Invalidate_ICache_All(void)
{
    rom_cache_internal_table_ptr->invalidate_addr(0u, 0u);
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
    rom_cache_internal_table_ptr->preload_end();
}

void Cache_Enable_ICache_Autoload(void)
{
    REG_SET_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 1u);
}

uint32_t Cache_Suspend_ICache_Autoload(void)
{
    uint32_t enabled = REG_READ(CACHE_L1_AUTOLOAD_CTRL_REG) & 1u;
    if (enabled != 0u) {
        REG_CLR_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 1u);
    }
    while (!(REG_READ(CACHE_L1_AUTOLOAD_CTRL_REG) & 2u)) {
    }
    return enabled;
}

void Cache_Freeze_ICache_Disable(void)
{
    REG_CLR_BIT(CACHE_L1_CACHE_CTRL_REG, (1u << 16));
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
    s_cache_irom_mmu_size = irom_size;
    s_cache_drom_mmu_size = drom_size;
    return 0u;
}

__attribute__((noinline))
uint32_t Cache_Get_IROM_MMU_End(void)
{
    return s_cache_irom_mmu_size;
}

__attribute__((noinline))
uint32_t Cache_Get_DROM_MMU_End(void)
{
    return s_cache_irom_mmu_size + s_cache_drom_mmu_size;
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

void Cache_Invalidate_ICache_Items(uint32_t addr, uint32_t items)
{
    REG_WRITE(CACHE_L1_INV_ADDR_REG, addr);
    REG_WRITE(CACHE_L1_INV_SIZE_REG, (REG_READ(CACHE_L1_INV_SIZE_REG) & 0xFF000000u) | (items & 0x00FFFFFFu));
    REG_SET_BIT(CACHE_L1_INV_CTRL_REG, 1u);
    while (!(REG_READ(CACHE_L1_INV_CTRL_REG) & 16u)) {
    }
}

int Cache_Op_Addr(uint32_t addr, uint32_t size, uint32_t line_size, uint32_t max_items,
                  void (*op_fn)(uint32_t, uint32_t))
{
    uint32_t chunk_max = max_items * line_size;
    uint32_t offset = addr & (line_size - 1u);
    uint32_t cur = addr - offset;
    uint32_t remain = (size + (line_size - 1u) + offset) & ~(line_size - 1u);

    if (rom_cache_op_cb && rom_cache_op_cb->start_op) {
        rom_cache_op_cb->start_op();
    }
    while (remain != 0u) {
        uint32_t boundary = (cur + chunk_max) & -chunk_max;
        uint32_t step = boundary - cur;
        if (remain < step) {
            step = remain;
        }
        op_fn(cur, step);
        cur += step;
        remain -= step;
    }
    if (rom_cache_op_cb && rom_cache_op_cb->end_op) {
        rom_cache_op_cb->end_op();
    }
    return 0;
}

void Cache_Lock_ICache_Items(uint32_t addr, uint32_t items)
{
    REG_WRITE(CACHE_L1_SYNC_ADDR_REG, addr);
    REG_WRITE(CACHE_L1_SYNC_MAP_REG, 63u);
    REG_WRITE(CACHE_L1_SYNC_SIZE_REG, (REG_READ(CACHE_L1_SYNC_SIZE_REG) & ~0xFFFFu) | (items & 0xFFFFu));
    REG_SET_BIT(CACHE_L1_SYNC_CTRL_REG, 1u);
    while (!(REG_READ(CACHE_L1_SYNC_CTRL_REG) & 4u)) {
    }
}

void Cache_Unlock_ICache_Items(uint32_t addr, uint32_t items)
{
    REG_WRITE(CACHE_L1_SYNC_ADDR_REG, addr);
    REG_WRITE(CACHE_L1_SYNC_MAP_REG, 63u);
    REG_WRITE(CACHE_L1_SYNC_SIZE_REG, (REG_READ(CACHE_L1_SYNC_SIZE_REG) & ~0xFFFFu) | (items & 0xFFFFu));
    REG_SET_BIT(CACHE_L1_SYNC_CTRL_REG, 2u);
    while (!(REG_READ(CACHE_L1_SYNC_CTRL_REG) & 4u)) {
    }
}

void Cache_Freeze_ICache_Enable(uint32_t mode)
{
    if (mode == 0u) {
        REG_CLR_BIT(CACHE_L1_CACHE_CTRL_REG, (1u << 17));
    } else {
        REG_SET_BIT(CACHE_L1_CACHE_CTRL_REG, (1u << 17));
    }
    REG_SET_BIT(CACHE_L1_CACHE_CTRL_REG, (1u << 16));
    while (!(REG_READ(CACHE_L1_CACHE_CTRL_REG) & (1u << 18))) {
    }
}

int Cache_Invalidate_Addr(uint32_t addr, uint32_t size)
{
    if (!rom_cache_internal_table_ptr->addr_through_cache(addr) || !rom_cache_internal_table_ptr->addr_through_cache(addr + size - 1u)) {
        return 1;
    }
    uint32_t line_size = rom_cache_internal_table_ptr->get_size_cb();
    return rom_cache_internal_table_ptr->op_addr(addr, size, line_size, 0x800000u, rom_cache_internal_table_ptr->invalidate_addr);
}

void Cache_Disable_ICache_Autoload(void)
{
    REG_CLR_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 1u);
    while (!(REG_READ(CACHE_L1_AUTOLOAD_CTRL_REG) & 2u)) {
    }
    REG_CLR_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, (1u << 8));
    REG_CLR_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, (1u << 9));
}

int Cache_Lock_Addr(uint32_t addr, uint32_t size)
{
    if (!rom_cache_internal_table_ptr->addr_through_cache(addr) || !rom_cache_internal_table_ptr->addr_through_cache(addr + size - 1u)) {
        return 1;
    }
    uint32_t line_size = rom_cache_internal_table_ptr->get_size_cb();
    return rom_cache_internal_table_ptr->op_addr(addr, size, line_size, 0x8000u, rom_cache_internal_table_ptr->lock_addr);
}

int Cache_Unlock_Addr(uint32_t addr, uint32_t size)
{
    if (!rom_cache_internal_table_ptr->addr_through_cache(addr) || !rom_cache_internal_table_ptr->addr_through_cache(addr + size - 1u)) {
        return 1;
    }
    uint32_t line_size = rom_cache_internal_table_ptr->get_size_cb();
    return rom_cache_internal_table_ptr->op_addr(addr, size, line_size, 0x8000u, rom_cache_internal_table_ptr->unlock_addr);
}

uint32_t Cache_Disable_ICache(void)
{
    REG_SET_BIT(CACHE_L1_CACHE_BUS_CTRL_REG, 3u);
    uint32_t autoload = Cache_Suspend_ICache_Autoload();
    while (!(REG_READ(CACHE_L1_PRELOAD_CTRL_REG) & 2u)) {
    }
    while (!(REG_READ(CACHE_L1_INV_CTRL_REG) & 16u)) {
    }
    uint32_t val = rom_cache_internal_table_ptr->disable_preload(0u);
    rom_cache_internal_table_ptr->resume_preload(val);
    rom_cache_internal_table_ptr->invalidate_addr(0u, 0u);
    return autoload;
}

uint32_t Cache_Suspend_ICache(void)
{
    REG_SET_BIT(CACHE_L1_CACHE_BUS_CTRL_REG, 3u);
    uint32_t autoload = rom_cache_internal_table_ptr->suspend_autoload();
    while (!(REG_READ(CACHE_L1_PRELOAD_CTRL_REG) & 2u)) {
    }
    uint32_t val = rom_cache_internal_table_ptr->disable_preload(0u);
    rom_cache_internal_table_ptr->resume_preload(val);
    return autoload;
}

int Cache_MSPI_MMU_Set(uint32_t sensitive, uint32_t ext_ram, uint32_t vaddr, uint32_t paddr, uint32_t psize, uint32_t num, uint32_t fixed)
{
    int mask = 0xFFFF >> (64u / psize - 1u);
    if (((vaddr | paddr) & mask) != 0u) {
        return 2;
    }
    uint32_t shift;
    if (psize == 64u) {
        shift = 16u;
    } else if (psize == 32u) {
        shift = 15u;
    } else if (psize == 16u) {
        shift = 14u;
    } else if (psize == 8u) {
        shift = 13u;
    } else {
        return 3;
    }
    while (num != 0u) {
        uint32_t next = vaddr + (0x1000000 >> MMU_Get_Page_Mode());
        uint32_t end_vaddr = next & -(0x1000000 >> MMU_Get_Page_Mode());
        int chunk = end_vaddr - vaddr;
        int pages = chunk >> shift;
        if (num < pages) {
            pages = num;
        }
        uint32_t pentry = paddr >> shift;
        if (vaddr < 0x42000000u || vaddr >= 0x42000000u + (0x1000000 >> MMU_Get_Page_Mode())) {
            return 4;
        }
        uint32_t idx_base = (vaddr & ((0x1000000 >> MMU_Get_Page_Mode()) - 1)) >> shift;
        uint32_t i;
        uint32_t idx;
        for (i = 0; idx = i + idx_base, i != pages; i++) {
            REG_WRITE(SPI_MEM_MMU_ITEM_INDEX_REG, idx);
            if (fixed == 0u) {
                REG_WRITE(SPI_MEM_MMU_ITEM_CONTENT_REG, (i + pentry) | sensitive | 0x200u);
            } else {
                REG_WRITE(SPI_MEM_MMU_ITEM_CONTENT_REG, pentry | sensitive | 0x200u);
            }
        }
        num -= i;
        if (fixed == 0u) {
            paddr += chunk;
        }
        vaddr = end_vaddr;
    }
    return 0;
}

uint32_t Cache_Start_ICache_Preload(uint32_t addr, uint32_t size, uint32_t order)
{
    uint32_t autoload = rom_cache_internal_table_ptr->suspend_autoload();
    REG_WRITE(CACHE_L1_DCACHE_PRELOAD_ADDR_REG, addr);
    if (order != 0u) {
        REG_SET_BIT(CACHE_L1_PRELOAD_CTRL_REG, 4u);
    } else {
        REG_CLR_BIT(CACHE_L1_PRELOAD_CTRL_REG, 4u);
    }
    REG_WRITE(CACHE_L1_DCACHE_PRELOAD_SIZE_REG, (REG_READ(CACHE_L1_DCACHE_PRELOAD_SIZE_REG) & ~0x3FFFu) |
              ((size / Cache_Get_ICache_Line_Size()) & 0x3FFFu));
    REG_SET_BIT(CACHE_L1_PRELOAD_CTRL_REG, 1u);
    return autoload;
}

typedef struct {
    uint8_t order;
    uint8_t trigger;
    uint8_t ena0;
    uint8_t ena1;
    uint32_t addr0;
    uint32_t size0;
    uint32_t addr1;
    uint32_t size1;
} cache_autoload_config_t;

void Cache_Config_ICache_Autoload(const cache_autoload_config_t *config)
{
    REG_CLR_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 1u);
    while (!(REG_READ(CACHE_L1_AUTOLOAD_CTRL_REG) & 2u)) {
    }
    REG_WRITE(CACHE_L1_CACHE_AUTOLOAD_SCT0_ADDR_REG, config->addr0);
    REG_WRITE(CACHE_L1_CACHE_AUTOLOAD_SCT0_SIZE_REG, (REG_READ(CACHE_L1_CACHE_AUTOLOAD_SCT0_SIZE_REG) & 0xFF000000u) | (config->size0 & 0x00FFFFFFu));
    REG_WRITE(CACHE_L1_CACHE_AUTOLOAD_SCT1_ADDR_REG, config->addr1);
    REG_WRITE(CACHE_L1_CACHE_AUTOLOAD_SCT1_SIZE_REG, (REG_READ(CACHE_L1_CACHE_AUTOLOAD_SCT1_SIZE_REG) & 0xFF000000u) | (config->size1 & 0x00FFFFFFu));
    if (config->order == 1u) {
        REG_SET_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 4u);
    } else {
        REG_CLR_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 4u);
    }
    REG_WRITE(CACHE_L1_AUTOLOAD_CTRL_REG, (REG_READ(CACHE_L1_AUTOLOAD_CTRL_REG) & ~24u) | (((uint32_t)config->trigger << 3) & 24u));
    if (config->ena0 != 0u) {
        REG_SET_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 256u);
    } else {
        REG_CLR_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 256u);
    }
    if (config->ena1 != 0u) {
        REG_SET_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 512u);
    } else {
        REG_CLR_BIT(CACHE_L1_AUTOLOAD_CTRL_REG, 512u);
    }
}

typedef struct {
    uint32_t addr;
    uint16_t size;
    uint16_t gid;
} cache_prelock_config_t;

void Cache_Enable_ICache_PreLock(const cache_prelock_config_t *config)
{
    if (config->gid == 0u) {
        REG_WRITE(CACHE_L1_CACHE_PRELOCK_SCT0_ADDR_REG, config->addr);
        REG_WRITE(CACHE_L1_DCACHE_PRELOCK_SCT_SIZE_REG, (REG_READ(CACHE_L1_DCACHE_PRELOCK_SCT_SIZE_REG) & ~0x3FFFu) | (config->size & 0x3FFFu));
        REG_SET_BIT(CACHE_L1_PRELOCK_CTRL_REG, 1u);
    } else {
        REG_WRITE(CACHE_L1_DCACHE_PRELOCK_SCT1_ADDR_REG, config->addr);
        REG_WRITE(CACHE_L1_DCACHE_PRELOCK_SCT_SIZE_REG, (REG_READ(CACHE_L1_DCACHE_PRELOCK_SCT_SIZE_REG) & ~0x3FFF0000u) | (((uint32_t)config->size << 16) & 0x3FFF0000u));
        REG_SET_BIT(CACHE_L1_PRELOCK_CTRL_REG, 2u);
    }
}

typedef struct {
    uint32_t mode[2];
    uint32_t tag_addr;
    uint32_t tag_offset;
    uint32_t tag[16];
} cache_tag_desc_t;

void Cache_Travel_Tag_Memory(cache_mode_t *mode, uint32_t tag_addr, void (*cb)(cache_tag_desc_t *))
{
    cache_tag_desc_t desc;
    Cache_Get_Mode(mode);
    memcpy(&desc, mode, 8u);
    uint32_t autoload = Cache_Suspend_ICache();
    uint32_t way_size = mode->icache_size / mode->dcache_flag;
    uint32_t line_size = mode->icache_ways;
    uint32_t line = (tag_addr % way_size) / line_size;
    desc.tag_addr = tag_addr;
    REG_WRITE(CACHE_L1_CACHE_OBJECT_CTRL_REG, 16u);
    REG_WRITE(CACHE_L1_CACHE_VADDR_REG, tag_addr);
    for (uint32_t i = 0; i < mode->dcache_flag; i++) {
        REG_WRITE(CACHE_L1_CACHE_WAY_OBJECT_REG, i);
        desc.tag[i] = REG_READ(CACHE_L1_CACHE_DEBUG_BUS_REG);
    }
    uint32_t off = tag_addr % line_size;
    desc.tag_offset = line_size * line + off;
    cb(&desc);
    Cache_Enable_ICache(autoload);
}

void ROM_Direct_Boot_Cache_Init(void)
{
    ROM_Boot_Cache_Init();
    REG_CLR_BIT(CACHE_L1_CACHE_BUS_CTRL_REG, 2u);
    REG_CLR_BIT(CACHE_L1_CACHE_BUS_CTRL_REG, 1u);
}

void ROM_Boot_Cache_Init(void)
{
    REG_SET_BIT(PCR_CACHE_CONF_REG, 1u);
    REG_SET_BIT(PCR_CACHE_CONF_REG, 2u);
    REG_CLR_BIT(PCR_CACHE_CONF_REG, 2u);
    Cache_MMU_Init();
    Cache_Enable_ICache(0u);
    Cache_UnMask_Dram0();
}

int ROM_Direct_Boot_MMU_Init(void)
{
    int enc = ets_efuse_cache_encryption_enabled() ? 0x400 : 0;
    int pm0 = (int)MMU_Get_Page_Mode();
    int pm1 = (int)MMU_Get_Page_Mode();
    int pm2 = (int)MMU_Get_Page_Mode();
    int page_bytes = 0x10000 >> pm2;
    int map_bytes = 0x1000000 >> pm1;
    return Cache_MSPI_MMU_Set((uint32_t)enc, 0u, 0x42000000u, 0u, (uint32_t)(64 >> pm0), (uint32_t)(map_bytes / page_bytes), 0u);
}

// covered: 0x4000F7B8 rom_get_mmu_region.part.1
void rom_get_mmu_region(uint32_t *out_irom_mmu_end, uint32_t *out_drom_mmu_size, uint32_t *out_vaddr)
{
    *out_irom_mmu_end = Cache_Get_IROM_MMU_End() >> 2;
    *out_drom_mmu_size = (Cache_Get_DROM_MMU_End() >> 2) - (Cache_Get_IROM_MMU_End() >> 2);
    *out_vaddr = 0x42000000u + (Cache_Get_IROM_MMU_End() >> 2) * (uint32_t)(0x10000 >> MMU_Get_Page_Mode());
}
