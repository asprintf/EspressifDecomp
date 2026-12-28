/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"

#define G_MMU_PAGE_NUM_ADDR         0x4084FF84u
#define G_MMAP_REF_COUNT_ADDR       0x4084FF88u
#define SPI_MEM_MMU_ITEM_INDEX      (*(volatile uint32_t *)0x60002380u)
#define SPI_MEM_MMU_ITEM_CONTENT    (*(volatile uint32_t *)0x6000237Cu)

static uint32_t read_mmu_entry(uint32_t index)
{
    SPI_MEM_MMU_ITEM_INDEX = index;
    uint32_t val = SPI_MEM_MMU_ITEM_CONTENT;
    if (ets_efuse_cache_encryption_enabled()) {
        val &= ~(1u << 10);
    }
    return val;
}

void spi_flash_mmap_init(void)
{
    uint8_t *ref_cnt = *(uint8_t *volatile *)G_MMAP_REF_COUNT_ADDR;
    uint32_t irom_end = Cache_Get_IROM_MMU_End() >> 2;
    if (ref_cnt[irom_end] != 0u) {
        return;
    }
    uint32_t total_pages = *(volatile uint32_t *)G_MMU_PAGE_NUM_ADDR;
    for (uint32_t i = 0; i < total_pages; i++) {
        uint32_t entry = read_mmu_entry(i);
        SPI_MEM_MMU_ITEM_INDEX = i;
        if ((SPI_MEM_MMU_ITEM_CONTENT & 0x200u) != 0u) {
            if (i == (Cache_Get_IROM_MMU_End() >> 2) || i == 0u || entry == 0x200u) {
                ref_cnt[i] = 1u;
                continue;
            }
        }
        SPI_MEM_MMU_ITEM_INDEX = i;
        SPI_MEM_MMU_ITEM_CONTENT = 0u;
    }
}

void rom_get_mmu_region(uint32_t *start_page, uint32_t *page_count, uint32_t *start_vaddr)
{
    *start_page = Cache_Get_IROM_MMU_End() >> 2;
    *page_count = (Cache_Get_DROM_MMU_End() >> 2) - (Cache_Get_IROM_MMU_End() >> 2);
    uint32_t page_size = 0x10000u >> MMU_Get_Page_Mode();
    *start_vaddr = 0x42000000u + (Cache_Get_IROM_MMU_End() >> 2) * page_size;
}

uint32_t spi_flash_mmap_get_free_pages(uint32_t memory)
{
    spi_flash_mmap_init();
    uint32_t start_page;
    uint32_t page_count;
    uint32_t start_vaddr;
    if (memory == 0u) {
        rom_get_mmu_region(&start_page, &page_count, &start_vaddr);
    } else {
        start_page = 0u;
        page_count = Cache_Get_IROM_MMU_End() >> 2;
        start_vaddr = 0x42000000u;
    }
    uint8_t *ref_cnt = *(uint8_t *volatile *)G_MMAP_REF_COUNT_ADDR;
    uint32_t free_pages = 0u;
    for (uint32_t i = start_page; i < start_page + page_count; i++) {
        SPI_MEM_MMU_ITEM_INDEX = i;
        uint32_t entry = SPI_MEM_MMU_ITEM_CONTENT;
        if (ref_cnt[i] == 0u && (entry & 0x200u) == 0u) {
            free_pages++;
        }
    }
    return free_pages;
}

uint32_t spi_flash_cache2phys(const void *cached)
{
    uintptr_t addr = (uintptr_t)cached;
    if (addr < 0x42000000u || addr >= 0x42500000u) {
        return 0xFFFFFFFFu;
    }
    uint32_t page_size = 0x10000u >> MMU_Get_Page_Mode();
    uint32_t irom_end_page = Cache_Get_IROM_MMU_End() >> 2;
    uint32_t drom_start_vaddr = 0x42000000u + irom_end_page * page_size;
    int32_t page;
    if (addr < drom_start_vaddr) {
        page = (int32_t)(addr - 0x42000000u) / (int32_t)page_size;
    } else if (addr < 0x43000000u) {
        page = (int32_t)(((addr - 0x42000000u) - irom_end_page * page_size) / page_size + irom_end_page);
    } else {
        page = (int32_t)(addr - 0x42000000u) / (int32_t)page_size;
    }
    uint32_t limit = (Cache_Get_DROM_MMU_End() >> 2) >= irom_end_page
                     ? (Cache_Get_DROM_MMU_End() >> 2)
                     : irom_end_page;
    if ((uint32_t)page >= limit) {
        return 0xFFFFFFFFu;
    }
    uint32_t entry = read_mmu_entry((uint32_t)page);
    SPI_MEM_MMU_ITEM_INDEX = (uint32_t)page;
    if ((SPI_MEM_MMU_ITEM_CONTENT & 0x200u) == 0u) {
        return 0xFFFFFFFFu;
    }
    return ((entry & 0xFFu) * page_size) | (addr & (page_size - 1u));
}

uint32_t spi_flash_phys2cache(uint32_t phys_offs, uint32_t memory)
{
    uint32_t page_size = 0x10000u >> MMU_Get_Page_Mode();
    uint32_t target_page = phys_offs / page_size;
    uint32_t start;
    uint32_t end;
    uint32_t base_vaddr;
    uint32_t base_page;

    if (memory == 0u) {
        start = Cache_Get_IROM_MMU_End() >> 2;
        end = Cache_Get_DROM_MMU_End() >> 2;
        base_vaddr = 0x42000000u + start * page_size;
        base_page = (Cache_Get_IROM_MMU_End() > 3u) ? start : 0u;
    } else {
        start = 0u;
        end = Cache_Get_IROM_MMU_End() >> 2;
        base_vaddr = 0x42000000u;
        base_page = 0u;
    }
    for (uint32_t i = start; i < end; i++) {
        uint32_t entry = read_mmu_entry(i);
        if ((entry & 0xFFu) == target_page) {
            return (base_vaddr + (i - base_page) * page_size) | (phys_offs & (page_size - 1u));
        }
    }
    return 0u;
}
