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
    uint32_t block_size;
    uint32_t sector_size;
    uint32_t page_size;
    uint32_t status_mask;
} rom_spiflash_chip_t;

typedef struct {
    uint8_t pad0[12];
    int (*unlock_cb)(void);
    int (*erase_sector_cb)(uint32_t sector_num);
    int (*erase_block_cb)(uint32_t block_num);
    int (*read_cb)(uint32_t src_addr, uint32_t *dest, int32_t len);
    int (*write_cb)(uint32_t dest_addr, const uint32_t *src, int32_t len);
    int (*write_enc_cb)(uint32_t flash_addr, const uint32_t *data, uint32_t len);
    void (*chip_erase_cb)(void);
    int (*write_enable_cb)(void);
    void (*wait_idle_cb)(void);
} rom_spi_flash_cb_t;

void esp_rom_spiflash_select_qio_pins(uint8_t wp_gpio_num, uint32_t spiconfig)
{
    (void)wp_gpio_num;
    if (spiconfig != 0) {
        return;
    }
    REG_CLR_BIT(IO_MUX_GPIO19_REG, IO_MUX_MCU_SEL_M);
    REG_CLR_BIT(IO_MUX_GPIO18_REG, IO_MUX_MCU_SEL_M);
}

int esp_rom_spiflash_write_disable(void)
{
    REG_WRITE(SPI0_CMD_REG, 1u << 29);
    while (REG_READ(SPI0_CMD_REG) != 0u) {
    }
    return 0;
}

void SPI_WakeUp(void)
{
    uint32_t val = REG_READ(SPI0_CTRL1_REG) & ~0x00000FFCu;
    REG_WRITE(SPI0_CTRL1_REG, val | 0x000007FCu);
    REG_CLR_BIT(SPI0_MISC_REG, 1u << 3);
    REG_CLR_BIT(SPI0_CTRL_REG, 0x00007FFFu);
    REG_WRITE(SPI0_CMD_REG, 1u << 20);
    while (REG_READ(SPI0_CMD_REG) != 0u) {
    }
}

int SPI_chip_erase(void *flashchip)
{
    Wait_SPI_Idle(flashchip);
    REG_WRITE(SPI0_CMD_REG, 1u << 22);
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    while (REG_READ(SPI0_CMD_REG) != 0u) {
        if (cb->chip_erase_cb) {
            cb->chip_erase_cb();
        }
    }
    Wait_SPI_Idle(flashchip);
    return 0;
}

void esp_rom_spiflash_read_statushigh(void *flashchip, uint32_t *status)
{
    (void)flashchip;
    Wait_SPI_Idle(*(void *volatile *)G_ROM_FLASHCHIP_ADDR);
    esp_rom_spiflash_read_user_cmd(status, 0x35u);
    *status <<= 8;
}

int SPI_write_enable(void)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->write_enable_cb) {
        return cb->write_enable_cb();
    }
    _SPI_write_enable();
    return 0;
}

void esp_rom_spiflash_wait_idle(void)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->wait_idle_cb) {
        cb->wait_idle_cb();
    } else {
        Wait_SPI_Idle(*(void *volatile *)G_ROM_FLASHCHIP_ADDR);
    }
}

int esp_rom_spiflash_unlock(void)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->unlock_cb) {
        return cb->unlock_cb();
    }
    return _esp_rom_spiflash_unlock();
}

int esp_rom_spiflash_erase_chip(void)
{
    rom_spiflash_chip_t *chip = *(rom_spiflash_chip_t *volatile *)G_ROM_FLASHCHIP_ADDR;
    if (SPI_write_enable() != 0) {
        return 1;
    }
    return SPI_chip_erase(chip) != 0;
}

int esp_rom_spiflash_erase_block(uint32_t block_num)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->erase_block_cb) {
        return cb->erase_block_cb(block_num);
    }
    return _esp_rom_spiflash_erase_block(block_num);
}

int esp_rom_spiflash_erase_sector(uint32_t sector_num)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->erase_sector_cb) {
        return cb->erase_sector_cb(sector_num);
    }
    return _esp_rom_spiflash_erase_sector(sector_num);
}

int esp_rom_spiflash_write(uint32_t dest_addr, const uint32_t *src, int32_t len)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->write_cb) {
        return cb->write_cb(dest_addr, src, len);
    }
    return _esp_rom_spiflash_write(dest_addr, src, len);
}

int esp_rom_spiflash_read(uint32_t src_addr, uint32_t *dest, int32_t len)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->read_cb) {
        return cb->read_cb(src_addr, dest, len);
    }
    return _esp_rom_spiflash_read(src_addr, dest, len);
}

int esp_rom_spiflash_config_param(uint32_t device_id, uint32_t chip_size, uint32_t block_size,
                                  uint32_t sector_size, uint32_t page_size, uint32_t status_mask)
{
    rom_spiflash_chip_t *chip = *(rom_spiflash_chip_t *volatile *)G_ROM_FLASHCHIP_ADDR;
    chip->device_id = device_id;
    chip->chip_size = chip_size;
    chip->block_size = block_size;
    chip->sector_size = sector_size;
    chip->page_size = page_size;
    chip->status_mask = status_mask;
    return 0;
}

void esp_rom_spiflash_write_encrypted_enable(void)
{
    REG_SET_BIT(SYSTEM_XTS_AES_CONF_REG, 9u);
    ets_aes_enable();
}

void esp_rom_spiflash_write_encrypted_disable(void)
{
    REG_CLR_BIT(SYSTEM_XTS_AES_CONF_REG, 1u);
}

int esp_rom_spiflash_write_encrypted(uint32_t flash_addr, const uint32_t *data, uint32_t len)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->write_enc_cb) {
        return cb->write_enc_cb(flash_addr, data, len);
    }
    return esp_rom_spiflash_write_encrypted_dest(0u, flash_addr, data, len, 0u);
}
