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

typedef struct {
    uint8_t pad[24];
    int (*read_reg)(void *host, uint32_t *out_val);
} spi_flash_host_driver_t;

typedef struct {
    const spi_flash_host_driver_t *driver;
} spi_flash_host_inst_t;

typedef struct {
    uint8_t pad[24];
    int (*get_io_mode)(void *host, uint32_t *out_mode);
    int (*set_io_mode)(void *host, uint32_t mode);
} esp_flash_os_t;

int spi_flash_chip_generic_probe(void)
{
    return 0;
}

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

int spi_flash_chip_generic_read_reg(esp_flash_t *chip, uint32_t reg, uint32_t *out_val)
{
    (void)reg;
    spi_flash_host_inst_t *host = (spi_flash_host_inst_t *)chip->host;
    return host->driver->read_reg(host, out_val);
}

int spi_flash_common_read_status_8b_rdsr2(void *chip, uint32_t *out_status)
{
    return spi_flash_common_read_qe_sr(((esp_flash_t *)chip)->host, 0x35u, out_status);
}

int spi_flash_common_read_status_8b_rdsr(esp_flash_t *chip, uint32_t *out_status)
{
    return spi_flash_common_read_qe_sr(chip->host, 0x05u, out_status);
}

int spi_flash_common_write_status_8b_wrsr(esp_flash_t *chip, uint32_t status)
{
    return spi_flash_common_write_qe_sr(chip->host, 0x01u, 8u, status);
}

int spi_flash_common_write_status_16b_wrsr(void *chip, uint32_t status)
{
    return spi_flash_common_write_qe_sr(((esp_flash_t *)chip)->host, 0x01u, 16u, status);
}

uint32_t spi_flash_chip_generic_get_caps(const esp_flash_t *chip)
{
    uint32_t caps = chip->chip_mfg == 0xCDu;
    return caps | 4u;
}

void spi_flash_mmap_os_func_set(const void *funcs, void *arg)
{
    flash_mmap_malloc_internal_cb = funcs;
    flash_mmap_free_internal_cb = arg;
}

int spi_flash_common_write_status_8b_wrsr2(void *chip, uint32_t status)
{
    return spi_flash_common_write_qe_sr(((esp_flash_t *)chip)->host, 0x31u, 8u, status);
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

int spi_flash_chip_gd_get_io_mode(esp_flash_t *chip, uint32_t *out_io_mode)
{
    uint32_t sr2;
    int err = spi_flash_common_read_status_8b_rdsr2(chip, &sr2);
    if (err == 0) {
        *out_io_mode = (sr2 << 1) & 4u;
    }
    return err;
}

int spi_flash_chip_generic_get_io_mode(esp_flash_t *chip, uint32_t *out_io_mode)
{
    uint32_t sr2;
    int err = spi_flash_common_read_status_8b_rdsr2(chip, &sr2);
    if (err != 0) {
        return err;
    }
    *out_io_mode = (sr2 << 1) & 4u;
    return 0;
}

int spi_flash_chip_generic_set_io_mode(esp_flash_t *chip)
{
    return spi_flash_common_set_io_mode(chip,
                                        (void *)spi_flash_common_write_status_16b_wrsr,
                                        (void *)spi_flash_common_read_status_16b_rdsr_rdsr2,
                                        0x200u);
}

int spi_flash_chip_gd_probe(esp_flash_t *chip, uint32_t flash_id)
{
    (void)chip;
    if ((flash_id >> 16) != 0xC8u) {
        return 0x105;
    }
    if ((flash_id & 0xDF00u) != 0x4000u) {
        return 0x105;
    }
    return 0;
}

int spi_flash_chip_generic_detect_size(esp_flash_t *chip, uint32_t *size)
{
    uint32_t id = *(const uint32_t *)&chip->chip_id_lo;
    uint32_t low = id & 0xFFFFu;
    if (low == 0u) {
bad:
        *size = 0u;
        return 0x6005;
    }
    if (low == 0xFFFFu) {
        goto bad;
    }
    *size = 1u << id;
    return 0;
}

int spi_flash_mmap_page_num_init(uint32_t page_num)
{
    uint32_t (*get_free)(void) = *(uint32_t (*volatile *)(void))G_ROM_MMAP_OS_FUNC_ADDR;
    void *ptr = (void *)(uintptr_t)get_free();
    *(void *volatile *)0x4084FF88u = ptr;
    if (!ptr) {
        return 0x101;
    }
    for (uint32_t i = 0; i < page_num; i++) {
        ((uint8_t *)ptr)[i] = 0u;
    }
    *(volatile uint32_t *)0x4084FF84u = page_num;
    return 0;
}

int spi_flash_common_read_status_16b_rdsr_rdsr2(void *chip, uint32_t *out_status)
{
    esp_flash_t *flash = (esp_flash_t *)chip;
    uint32_t sr1;
    uint32_t sr2;
    int err = spi_flash_common_read_qe_sr(flash->host, 0x35u, &sr2);
    if (err != 0) {
        return err;
    }
    err = spi_flash_common_read_qe_sr(flash->host, 0x05u, &sr1);
    if (err != 0) {
        return err;
    }
    *out_status = ((sr2 << 8) & 0xFFFFu) | (sr1 & 0xFFu);
    return 0;
}

int spi_flash_chip_generic_yield(esp_flash_t *chip)
{
    const esp_flash_os_t *os = (const esp_flash_os_t *)chip->os_func;
    if (!os->get_io_mode) {
        return 0;
    }
    uint32_t status;
    int err = os->get_io_mode(chip->os_func_data, &status);
    if (err != 0) {
        return 0;
    }
    if ((status & 1u) && os->set_io_mode) {
        uint32_t dummy;
        return os->set_io_mode(chip->os_func_data, (uint32_t)(uintptr_t)&dummy);
    }
    return 0;
}

int esp_flash_chip_driver_initialized(const esp_flash_t *chip)
{
    return chip->driver != 0;
}

void memspi_host_set_max_read_len(uint8_t max_len)
{
    *(volatile uint8_t *)0x4084FF70u = max_len;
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
