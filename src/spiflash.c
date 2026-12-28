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
    uint8_t pad0[36];
    void (*chip_erase_cb)(void);
    void (*write_enable_cb)(void);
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

void SPI_write_enable(void)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->write_enable_cb) {
        cb->write_enable_cb();
    } else {
        _SPI_write_enable();
    }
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
