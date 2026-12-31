/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"
#include "rom_data.h"

typedef struct {
    uint32_t device_id;
    uint32_t chip_size;
} rom_flashchip_t;

typedef struct {
    void *host;
    const void *driver;
    void *os_func;
    void *os_func_data;
    uint32_t read_mode;
    uint32_t size;
    uint16_t chip_id_lo;
    uint16_t chip_mfg;
} esp_flash_t;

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

void spi_flash_attach(uint32_t ishspi, int legacy)
{
    spi_flash_boot_attach(ishspi, (uint32_t)legacy, 1u);
}

uint32_t spi_flash_cache_enabled(void)
{
    return *(volatile uint32_t *)G_ROM_FLASH_CACHE_EN_ADDR == 1u;
}

void spi_flash_enable_cache(void)
{
    *(volatile uint32_t *)G_ROM_FLASH_CACHE_EN_ADDR = 1u;
}

void spi_flash_mmap_os_func_set(const void *funcs, void *arg)
{
    flash_mmap_malloc_internal_cb = (void *(*)(uint32_t))funcs;
    flash_mmap_free_internal_cb = (void (*)(void *))arg;
}

void spi_flash_disable_cache(uint32_t cpuid, uint32_t *saved_state)
{
    uint32_t state = Cache_Suspend_ICache();
    *(volatile uint32_t *)G_ROM_FLASH_CACHE_EN_ADDR = 0u;
    *saved_state = state;
    (void)cpuid;
}

void spi_flash_restore_cache(uint32_t cpuid, uint32_t saved_state)
{
    Cache_Enable_ICache(saved_state);
    *(volatile uint32_t *)G_ROM_FLASH_CACHE_EN_ADDR = 1u;
    (void)cpuid;
}

int esp_flash_chip_driver_initialized(const esp_flash_t *chip)
{
    return chip->driver != 0;
}

void memspi_host_set_max_read_len(uint8_t max_len)
{
    *(volatile uint8_t *)G_SPI_FLASH_HAL_MAX_READ_LEN_ADDR = max_len;
}

int esp_flash_read_chip_id(esp_flash_t *chip, uint32_t *out_id)
{
    return read_id_core(chip, out_id, 1);
}

typedef struct {
    uint8_t pad[108];
    int (*suspend_cmd_conf)(esp_flash_t *chip);
} esp_flash_chip_drv_t;

int esp_flash_suspend_cmd_init(esp_flash_t *chip)
{
    const esp_flash_chip_drv_t *drv = (const esp_flash_chip_drv_t *)chip->driver;
    return drv->suspend_cmd_conf(chip);
}
