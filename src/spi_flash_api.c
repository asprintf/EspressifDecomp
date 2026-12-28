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
    uint32_t device_id;
    uint32_t chip_size;
} rom_flashchip_t;

typedef struct {
    void *host;
    uint8_t pad[22];
    uint16_t chip_id;
} esp_flash_t;

typedef struct {
    uint8_t pad[24];
    int (*read_reg)(void *host, uint32_t reg, uint32_t *out_val);
} spi_flash_host_driver_t;

typedef struct {
    const spi_flash_host_driver_t *driver;
} spi_flash_host_inst_t;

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

int spi_flash_attach(uint32_t ishspi)
{
    return spi_flash_attach_impl(ishspi, 1u);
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
    spi_flash_host_inst_t *host = (spi_flash_host_inst_t *)chip->host;
    return host->driver->read_reg(host, reg, out_val);
}

int spi_flash_common_read_status_8b_rdsr2(esp_flash_t *chip, uint32_t *out_status)
{
    return spi_flash_common_read_status(chip->host, 0x35u, out_status);
}

int spi_flash_common_read_status_8b_rdsr(esp_flash_t *chip, uint32_t *out_status)
{
    return spi_flash_common_read_status(chip->host, 0x05u, out_status);
}

int spi_flash_common_write_status_8b_wrsr(esp_flash_t *chip, uint32_t status)
{
    return spi_flash_common_write_status(chip->host, 0x01u, 8u, status);
}

int spi_flash_common_write_status_16b_wrsr(esp_flash_t *chip, uint32_t status)
{
    return spi_flash_common_write_status(chip->host, 0x01u, 16u, status);
}

uint32_t spi_flash_chip_generic_get_caps(const esp_flash_t *chip)
{
    uint32_t caps = 4u;
    if (chip->chip_id == 0xCDu) {
        caps |= 1u;
    }
    return caps;
}

void spi_flash_mmap_os_func_set(const void *funcs, void *arg)
{
    *(const void *volatile *)G_ROM_MMAP_OS_FUNC_ADDR = funcs;
    *(void *volatile *)G_ROM_MMAP_OS_ARG_ADDR = arg;
}
