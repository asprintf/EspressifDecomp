/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"
#include "rom_data.h"

static volatile uint32_t s_flash_cache_enable = 1u;

typedef struct {
    uint32_t device_id;
    uint32_t chip_size;
} rom_flashchip_t;

uint32_t spi_flash_get_chip_size(void)
{
    rom_flashchip_t *chip = *(rom_flashchip_t *volatile *)G_ROM_FLASHCHIP_ADDR;
    return chip->chip_size;
}

void spi_flash_guard_set(const void *funcs)
{
    *(const void *volatile *)G_ROM_SPI_FLASH_GUARD_ADDR = funcs;
}

const void *spi_flash_guard_get(void)
{
    return *(const void *volatile *)G_ROM_SPI_FLASH_GUARD_ADDR;
}

uint32_t spi_flash_cache_enabled(void)
{
    return s_flash_cache_enable == 1u;
}

void spi_flash_enable_cache(void)
{
    s_flash_cache_enable = 1u;
}

void spi_flash_mmap_os_func_set(const void *funcs, void *arg)
{
    flash_mmap_malloc_internal_cb = (void *(*)(uint32_t))funcs;
    flash_mmap_free_internal_cb = (void (*)(void *))arg;
}

void spi_flash_disable_cache(uint32_t cpuid, uint32_t *saved_state)
{
    uint32_t state = Cache_Suspend_ICache();
    s_flash_cache_enable = 0u;
    *saved_state = state;
    (void)cpuid;
}

void spi_flash_restore_cache(uint32_t cpuid, uint32_t saved_state)
{
    Cache_Enable_ICache(saved_state);
    s_flash_cache_enable = 1u;
    (void)cpuid;
}
