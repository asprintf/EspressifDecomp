/*
 * SPDX-FileCopyrightText: 2015-2026 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fstrict-volatile-bitfields -fno-inline */
/* Partly based on ESP-IDF: components/spi_flash/flash_mmap.c */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "rom_data.h"
#include "rom_ext.h"
#include "rom_regs.h"

#define SPI_MEM_MMU_ITEM_INDEX      (*(volatile uint32_t *)0x60002380u)
#define SPI_MEM_MMU_ITEM_CONTENT    (*(volatile uint32_t *)0x6000237Cu)

#define PAGE_SIZE                   (0x10000 >> MMU_Get_Page_Mode())
#define IROM_END_PAGE               (Cache_Get_IROM_MMU_End() >> 2)
#define DROM_END_PAGE               (Cache_Get_DROM_MMU_End() >> 2)

typedef struct mmap_entry_t {
    uint32_t handle;
    uint32_t page;
    uint32_t count;
    struct mmap_entry_t *next;
    struct mmap_entry_t **prev;
} mmap_entry_t;

/* Defined here so that GCC addresses them through section anchors, as the ROM does. */
void *(*flash_mmap_malloc_internal_cb)(uint32_t size);
void (*flash_mmap_free_internal_cb)(void *ptr);
mmap_entry_t *s_mmap_entries_head;
uint32_t s_mmap_last_handle;
uint8_t *s_mmap_page_refcnt;
uint32_t s_mmap_page_num;

int spi_flash_mmap_page_num_init(uint32_t page_num)
{
    s_mmap_page_refcnt = flash_mmap_malloc_internal_cb(page_num);
    if (s_mmap_page_refcnt == NULL) {
        return 0x101;
    }
    memset(s_mmap_page_refcnt, 0, page_num);
    s_mmap_page_num = page_num;
    return 0;
}
/* Inline copy of ets_efuse_cache_encryption_enabled(), as in the ROM. */
static inline __attribute__((always_inline)) bool flash_encryption_enabled(void)
{
    uint32_t cnt = EFUSE.rd_repeat_data1.spi_boot_crypt_cnt;
    return (((cnt >> 2) ^ (cnt >> 1) ^ cnt) & 1u) != 0u;
}

static inline __attribute__((always_inline)) uint32_t read_mmu_entry(uint32_t index)
{
    SPI_MEM_MMU_ITEM_INDEX = index;
    uint32_t val = SPI_MEM_MMU_ITEM_CONTENT;
    if (flash_encryption_enabled()) {
        val &= ~(1u << 10);
    }
    return val;
}

void spi_flash_mmap_init(void)
{
    if (s_mmap_page_refcnt[IROM_END_PAGE] != 0u) {
        return;
    }
    for (uint32_t i = 0; i < s_mmap_page_num; i++) {
        uint32_t entry = read_mmu_entry(i);
        SPI_MEM_MMU_ITEM_INDEX = i;
        if ((SPI_MEM_MMU_ITEM_CONTENT & 0x200u) != 0u && (IROM_END_PAGE == i || i == 0u || entry != 0x200u)) {
            s_mmap_page_refcnt[i] = 1u;
        } else {
            SPI_MEM_MMU_ITEM_INDEX = i;
            SPI_MEM_MMU_ITEM_CONTENT = 0u;
        }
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
    int start_page;
    int page_count;
    uint32_t start_vaddr;
    if (memory == 0u) {
        rom_get_mmu_region((uint32_t *)&start_page, (uint32_t *)&page_count, &start_vaddr);
    } else {
        start_page = 0;
        page_count = IROM_END_PAGE - start_page;
        start_vaddr = 0x42000000u;
    }
    uint32_t free_pages = 0u;
    for (int i = start_page; i < start_page + page_count; i++) {
        SPI_MEM_MMU_ITEM_INDEX = i;
        uint32_t entry = SPI_MEM_MMU_ITEM_CONTENT;
        if (s_mmap_page_refcnt[i] == 0u && (entry & 0x200u) == 0u) {
            free_pages++;
        }
    }
    return free_pages;
}

uint32_t spi_flash_cache2phys(const void *cached)
{
    int addr = (int)cached;
    /* Internal SRAM is never flash-mapped. */
    if (addr - 0x40800000u < 0x50000u) {
        return 0xFFFFFFFFu;
    }
    int page;
    if (addr >= 0x42000000u + IROM_END_PAGE * PAGE_SIZE && (int)addr < 0x43000000) {
        page = (addr - 0x42000000u - IROM_END_PAGE * PAGE_SIZE) / PAGE_SIZE + IROM_END_PAGE;
    } else {
        page = (int)(addr - 0x42000000) / (int)PAGE_SIZE;
    }
    if ((uint32_t)page >= (IROM_END_PAGE > DROM_END_PAGE ? IROM_END_PAGE : DROM_END_PAGE)) {
        return 0xFFFFFFFFu;
    }
    uint32_t entry = read_mmu_entry(page);
    SPI_MEM_MMU_ITEM_INDEX = page;
    if ((SPI_MEM_MMU_ITEM_CONTENT & 0x200u) == 0u) {
        return 0xFFFFFFFFu;
    }
    return ((entry & 0xFFu) * PAGE_SIZE) | (addr & (PAGE_SIZE - 1));
}

uint32_t spi_flash_phys2cache(uint32_t phys_offs, uint32_t memory)
{
    uint32_t target_page = phys_offs / PAGE_SIZE;
    int start;
    int end;
    int base_page;
    uint32_t base_vaddr;

    if (memory == 0u) {
        start = IROM_END_PAGE;
        end = DROM_END_PAGE;
        base_vaddr = 0x42000000u + IROM_END_PAGE * PAGE_SIZE;
        base_page = Cache_Get_IROM_MMU_End() > 3u ? IROM_END_PAGE : 0;
    } else {
        start = 0;
        end = IROM_END_PAGE;
        base_vaddr = 0x42000000u;
        /* Never true, but the ROM still reads the page count for it */
        base_page = 0 > IROM_END_PAGE ? IROM_END_PAGE : 0;
    }
    for (int i = start; i < end; i++) {
        uint32_t entry = read_mmu_entry(i);
        if ((entry & 0xFFu) == target_page) {
            return (base_vaddr + (i - base_page) * PAGE_SIZE) | (phys_offs & (PAGE_SIZE - 1u));
        }
    }
    return 0u;
}



/* Maps the given flash pages into a free (or compatible) run of MMU entries, as in ESP-IDF 4.4. */
int spi_flash_mmap_pages(const int *pages, uint32_t page_count, uint32_t memory, const void **out_ptr,
                         uint32_t *out_handle)
{
    int ret;

    if (page_count == 0) {
        return 0x102;
    }
    for (int i = 0; i < page_count; i++) {
        if (pages[i] < 0 || pages[i] * PAGE_SIZE >= spi_flash_get_chip_size()) {
            return 0x102;
        }
    }
    if (flash_mmap_malloc_internal_cb == NULL || flash_mmap_free_internal_cb == NULL) {
        __assert_func("spi_flash_mmap.c", 106, "spi_flash_mmap_pages",
                      "flash_mmap_malloc_internal_cb != NULL && flash_mmap_free_internal_cb != NULL");
    }
    mmap_entry_t *new_entry = flash_mmap_malloc_internal_cb(sizeof(mmap_entry_t));
    if (new_entry == NULL) {
        return 0x101;
    }
    if (g_flash_guard_ops != NULL && g_flash_guard_ops->start != NULL) {
        g_flash_guard_ops->start();
    }
    spi_flash_mmap_init();

    int region_begin;
    int region_size;
    uint32_t region_addr;
    if (memory == 0) {
        rom_get_mmu_region((uint32_t *)&region_begin, (uint32_t *)&region_size, &region_addr);
    } else {
        region_begin = 0;
        region_size = IROM_END_PAGE - region_begin;
        region_addr = 0x42000000;
    }
    if ((uint32_t)region_size < page_count) {
        /* The ROM leaks new_entry here */
        if (g_flash_guard_ops != NULL && g_flash_guard_ops->end != NULL) {
            g_flash_guard_ops->end();
        }
        return 0x101;
    }

    int start;
    uint32_t limit = region_begin + region_size - page_count + 1;
    for (start = region_begin; start < (int)limit; start++) {
        int i;
        int pos = 0;
        for (i = start; i < start + page_count; i++, pos++) {
            int entry = read_mmu_entry(i);
            uint8_t refcnt = s_mmap_page_refcnt[i];
            if (refcnt != 0 && (entry ^ 0x200) != pages[pos]) {
                break;
            }
        }
        uint32_t matched = i - start;
        if (matched == page_count) {
            break;
        }
    }

    if (start == limit) {
        *out_handle = 0;
        *out_ptr = NULL;
        ret = 0x101;
    } else {
        uint32_t pageno = 0;
        for (int i = start; i != start + page_count; i++, pageno++) {
            int entry = read_mmu_entry(i);
            uint8_t refcnt = s_mmap_page_refcnt[i];
            if (!(refcnt == 0 || (pages[pageno] == (entry ^ 0x200)))) {
                __assert_func("spi_flash_mmap.c", 157, "spi_flash_mmap_pages",
                              "s_mmap_page_refcnt[i] == 0 || (entry_pro == PAGE_IN_FLASH(pages[pageno]))");
            }
            if (refcnt == 0) {
                if (pages[pageno] != (entry ^ 0x200)) {
                    uint32_t value = pages[pageno];
                    if (flash_encryption_enabled()) {
                        value |= 1u << 10;
                    }
                    SPI_MEM_MMU_ITEM_INDEX = i;
                    SPI_MEM_MMU_ITEM_CONTENT = value ^ 0x200;
                    Cache_Invalidate_Addr(region_addr + (i - region_begin) * PAGE_SIZE, PAGE_SIZE);
                }
            }
            s_mmap_page_refcnt[i]++;
        }
        new_entry->next = s_mmap_entries_head;
        if (s_mmap_entries_head != NULL) {
            s_mmap_entries_head->prev = &new_entry->next;
        }
        s_mmap_entries_head = new_entry;
        new_entry->prev = &s_mmap_entries_head;
        new_entry->page = start;
        uint32_t handle = s_mmap_last_handle + 1;
        new_entry->handle = handle;
        new_entry->count = page_count;
        *out_handle = handle;
        s_mmap_last_handle = handle;
        *out_ptr = (const void *)(region_addr + (start - region_begin) * PAGE_SIZE);
        ret = 0;
    }

    if (g_flash_guard_ops != NULL && g_flash_guard_ops->end != NULL) {
        g_flash_guard_ops->end();
    }
    if (*out_ptr == NULL) {
        flash_mmap_free_internal_cb(new_entry);
    }
    return ret;
}

int spi_flash_mmap(uint32_t src_addr, uint32_t size, uint32_t memory, const void **out_ptr, uint32_t *out_handle)
{
    if ((src_addr & (PAGE_SIZE - 1u)) != 0u || src_addr + size > spi_flash_get_chip_size()) {
        return 0x102;
    }
    int start_page = src_addr / PAGE_SIZE;
    int page_count = (size + PAGE_SIZE - 1u) / PAGE_SIZE;
    if (flash_mmap_malloc_internal_cb == NULL || flash_mmap_free_internal_cb == NULL) {
        __assert_func("spi_flash_mmap.c", 196, "spi_flash_mmap",
                      "flash_mmap_malloc_internal_cb != NULL && flash_mmap_free_internal_cb != NULL");
    }
    int *pages = (int *)flash_mmap_malloc_internal_cb(page_count * 4);
    if (pages == NULL) {
        return 0x101;
    }
    for (int i = 0; i < page_count; i++) {
        pages[i] = start_page + i;
    }
    int err = spi_flash_mmap_pages(pages, page_count, memory, out_ptr, out_handle);
    flash_mmap_free_internal_cb(pages);
    return err;
}

void spi_flash_munmap(uint32_t handle)
{
    if (g_flash_guard_ops != NULL && g_flash_guard_ops->start != NULL) {
        g_flash_guard_ops->start();
    }
    mmap_entry_t *it = s_mmap_entries_head;
    while (it != NULL) {
        if (it->handle == handle) {
            int i = it->page;
            uint8_t *refcnt = s_mmap_page_refcnt;
            for (; i < (int)(it->page + it->count); i++) {
                if (refcnt[i] == 0u) {
                    __assert_func("spi_flash_mmap.c", 221, "spi_flash_munmap", "s_mmap_page_refcnt[i] > 0");
                }
                if (--refcnt[i] == 0u) {
                    SPI_MEM_MMU_ITEM_INDEX = i;
                    SPI_MEM_MMU_ITEM_CONTENT = 0u;
                }
            }
            if (it->next != NULL) {
                it->next->prev = it->prev;
            }
            *it->prev = it->next;
            break;
        }
        it = it->next;
    }
    if (g_flash_guard_ops != NULL && g_flash_guard_ops->end != NULL) {
        g_flash_guard_ops->end();
    }
    if (it == NULL) {
        __assert_func("spi_flash_mmap.c", 232, "spi_flash_munmap",
                      "0 && \"invalid handle, or handle already unmapped\"");
    }
    flash_mmap_free_internal_cb(it);
}

void spi_flash_mmap_dump(void)
{
    spi_flash_mmap_init();
    for (mmap_entry_t *entry = s_mmap_entries_head; entry != NULL; entry = entry->next) {
        ets_printf("handle=%d page=%d count=%d\n", entry->handle, entry->page, entry->count);
    }
    for (uint32_t i = 0u; i < s_mmap_page_num; i++) {
        if (s_mmap_page_refcnt[i] != 0u) {
            uint32_t paddr = read_mmu_entry(i) ^ 0x200u;
            ets_printf("page %d: refcnt=%d paddr=%d\n", i, s_mmap_page_refcnt[i], paddr);
        }
    }
}
