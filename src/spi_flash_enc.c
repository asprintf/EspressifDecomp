/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "rom_regs.h"
#include "spi_flash_chip.h"
#include "spi_flash_rom_vars.h"

void spi_flash_encryption_hal_enable(void)
{
    REG_SET_BIT(SYSTEM_XTS_AES_CONF_REG, 9u);
    REG_WRITE(SPI0_MEM_XTS_DESTINATION_REG, 0u);
}

void spi_flash_encryption_hal_disable(void)
{
    REG_CLR_BIT(SYSTEM_XTS_AES_CONF_REG, 1u);
}

void spi_flash_encryption_hal_prepare(uint32_t flash_addr, const uint32_t *buffer, uint32_t size)
{
    REG_WRITE(SPI0_MEM_XTS_LINESIZE_REG, size >> 5);
    REG_WRITE(SPI0_MEM_XTS_PHYSICAL_ADDR_REG, flash_addr);
    memcpy((void *)(SPI0_MEM_XTS_PLAIN_BASE + (flash_addr & 0x3Fu)), buffer, size);
    REG_WRITE(SPI0_MEM_XTS_TRIGGER_REG, 1u);
}

void spi_flash_encryption_hal_done(void)
{
    while (REG_READ(SPI0_MEM_XTS_STATE_REG) == 1u) {
    }
    REG_WRITE(SPI0_MEM_XTS_RELEASE_REG, 1u);
    while (REG_READ(SPI0_MEM_XTS_STATE_REG) != 3u) {
    }
}

void spi_flash_encryption_hal_destroy(void)
{
    REG_WRITE(SPI0_MEM_XTS_DESTROY_REG, 1u);
}

uint32_t spi_flash_encryption_hal_check(uint32_t addr, uint32_t length)
{
    return (addr % length) == 0u;
}

const spi_flash_enc_funcs_t spi_flash_encryption_default = {
    .enable = spi_flash_encryption_hal_enable,
    .disable = spi_flash_encryption_hal_disable,
    .prepare = spi_flash_encryption_hal_prepare,
    .done = spi_flash_encryption_hal_done,
    .destroy = spi_flash_encryption_hal_destroy,
    .check = spi_flash_encryption_hal_check,
};
