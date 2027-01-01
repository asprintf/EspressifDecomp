/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "rom_regs.h"
#include "spiflash.h"

void esp_rom_spiflash_write_encrypted_enable(void)
{
    REG_SET_BIT(SYSTEM_XTS_AES_CONF_REG, 9u);
    ets_aes_enable();
}

void esp_rom_spiflash_write_encrypted_disable(void)
{
    REG_CLR_BIT(SYSTEM_XTS_AES_CONF_REG, 1u);
}

esp_rom_spiflash_result_t esp_rom_spiflash_write_encrypted(uint32_t flash_addr, const uint32_t *data, uint32_t len)
{
    rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
    if (cb->write_enc_cb) {
        return cb->write_enc_cb(flash_addr, data, len);
    }
    return esp_rom_spiflash_write_encrypted_dest(0u, flash_addr, data, len, 0u);
}

/*
 * Encrypts and writes len bytes in blocks of 16, 32 or 64. dest picks internal (0) or
 * external (1) memory; both addr and len must be 16-byte aligned.
 */
esp_rom_spiflash_result_t esp_rom_spiflash_write_encrypted_dest(uint32_t dest, uint32_t flash_addr, const uint32_t *data,
                                          uint32_t len, uint32_t use_user_cmd)
{
    const uint8_t *src = (const uint8_t *)data;
    int ret;

    if ((flash_addr & 15) != 0 || (len & 15) != 0) {
        return 1;
    }
    esp_rom_spiflash_write_encrypted_enable();
    switch (dest) {
    case 0:
        REG_CLR_BIT(SPI0_MEM_XTS_DESTINATION_REG, 1);
        break;
    case 1:
        REG_SET_BIT(SPI0_MEM_XTS_DESTINATION_REG, 1);
        break;
    default:
        ret = 1;
        goto out;
    }
    ret = esp_rom_spiflash_unlock();
    if (ret != 0) {
        goto out;
    }

    uint32_t cmd = SPI_MEM_FLASH_PP;
    if (use_user_cmd) {
        cmd = SPI_MEM_USR | SPI_MEM_FLASH_PE;
    }
    for (;;) {
        if (len == 0) {
            ret = esp_rom_spiflash_wait_idle();
            break;
        }
        uint32_t page_size = rom_spiflash_legacy_data->chip.page_size;
        int block;
        if ((flash_addr & 63) == 0 && len > 63 && page_size - flash_addr % page_size > 63) {
            block = 64;
        } else if ((flash_addr & 31) == 0 && len > 31 && page_size - flash_addr % page_size > 31) {
            block = 32;
        } else {
            block = 16;
        }
        REG_WRITE(SPI0_MEM_XTS_LINESIZE_REG, (REG_READ(SPI0_MEM_XTS_LINESIZE_REG) & ~3) | (block >> 5));
        memcpy((void *)(SPI0_MEM_XTS_PLAIN_BASE + (flash_addr & 63)), src, block);
        REG_WRITE(SPI0_MEM_XTS_PHYSICAL_ADDR_REG,
                  (REG_READ(SPI0_MEM_XTS_PHYSICAL_ADDR_REG) & 0xFC000000) | (flash_addr & 0x3FFFFFF));
        REG_SET_BIT(SPI0_MEM_XTS_TRIGGER_REG, 1);
        ret = SPI_write_enable(rom_spiflash_legacy_data);
        if (ret != 0) {
            goto out;
        }
        /* One timeout budget covers both waits */
        uint32_t tries = 0;
        while (REG_READ(SPI0_MEM_XTS_STATE_REG) != 2 && tries != 100000) {
            tries++;
        }
        if (tries == 100000) {
            ret = 2;
            goto out;
        }
        esp_rom_spiflash_wait_idle();
        REG_SET_BIT(SPI0_MEM_XTS_RELEASE_REG, 1);
        while (REG_READ(SPI0_MEM_XTS_STATE_REG) != 3) {
            if (tries == 100000) {
                break;
            }
            tries++;
        }
        if (tries == 100000) {
            ret = 2;
            goto out;
        }
        ret = esp_rom_spiflash_wait_idle();
        if (ret != 0) {
            goto out;
        }
        REG_WRITE(SPI1_MEM_CMD_REG, cmd);
        rom_spi_flash_cb_t *cb;
        while (cb = rom_spiflash_legacy_funcs, REG_READ(SPI1_MEM_CMD_REG) != 0) {
            if (cb->check_sus_cb) {
                cb->check_sus_cb();
            }
        }
        REG_SET_BIT(SPI0_MEM_XTS_DESTROY_REG, 1);
        len -= block;
        src += block;
        flash_addr += block;
    }

out:
    esp_rom_spiflash_write_encrypted_disable();
    return ret;
}
