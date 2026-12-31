/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include "ets_loader.h"
#include "rom_ext.h"
#include "rom_data.h"
#include "rom_regs.h"
#include "uart_dev.h"

#define LOADER_ASSERT(cond, line)                             \
    do {                                                      \
        if (!(cond)) {                                        \
            ets_printf("%s %u \n", "ets_loader.c", (line));   \
            for (;;) {                                        \
            }                                                 \
        }                                                     \
    } while (0)

const void *ets_loader_map_range(ets_loader_map_t *map, uint32_t offset, uint32_t len, bool allow_ram)
{
    LOADER_ASSERT((offset & 3u) == 0u, 62);
    LOADER_ASSERT((len & 3u) == 0u, 63);
    LOADER_ASSERT(len <= 0x100000u, 64);
    uint32_t end = offset + len;
    uint32_t map_offset = map->offset;
    uint32_t map_len = map->len;

    if (allow_ram && ets_efuse_secure_boot_enabled()) {
        LOADER_ASSERT(offset < LOADER_STAGING_SIZE && end <= LOADER_STAGING_SIZE, 68);
        return (const void *)(LOADER_STAGING_ADDR + offset);
    }
    if (offset < map->offset || map_offset + map_len < end) {
        map->offset = offset & -(0x10000 >> MMU_Get_Page_Mode());
        map->len = (offset + len - 1u + (0x10000 >> MMU_Get_Page_Mode()) - map->offset)
                   & -(0x10000 >> MMU_Get_Page_Mode());
        uint32_t autoload = Cache_Suspend_ICache();
        Cache_Invalidate_ICache_All();
        uint32_t sensitive = ets_efuse_cache_encryption_enabled() ? 0x400u : 0u;
        uint32_t paddr = map->offset;
        int err = Cache_MSPI_MMU_Set(sensitive, 0u, 0x42000000u, paddr, 64u, map->len / (0x10000 >> MMU_Get_Page_Mode()),
                                     0u);
        LOADER_ASSERT(err == 0, 83);
        Cache_Enable_ICache(autoload);
    }
    return (const void *)(0x42000000u + offset - map->offset);
}

void check_cond_direct_boot(void) __asm__("check_condCOUNTER.4694");

// covered: 0x400041AA check_condCOUNTER.4694 as check_cond_direct_boot
__attribute__((noinline)) void check_cond_direct_boot(void)
{
    if (ets_efuse_secure_boot_enabled() || ets_efuse_direct_boot_mode_disabled()) {
        software_reset();
    }
}

void ets_run_direct_boot(void)
{
    ROM_Direct_Boot_Cache_Init();
    if (ROM_Direct_Boot_MMU_Init() != 0) {
        ets_printf("%s %u \n", "ets_loader.c", 250);
        for (;;) {
        }
    }
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    check_cond_direct_boot();
    ((void (*)(void))DIRECT_BOOT_ENTRY_ADDR)();
    ets_printf("Direct boot returned");
    uart_tx_flush(UartDev.buff_uart_no);
    ets_ops_table_ptr->delay_us(200u);
    software_reset();
    for (;;) {
    }
}
