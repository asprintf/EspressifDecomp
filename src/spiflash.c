/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "gpio.h"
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
    int (*erase_area_cb)(uint32_t start_addr, uint32_t area_len);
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
    REG_CLR_BIT(SPI0_CTRL_REG, 0x00008000u);
    REG_WRITE(SPI0_CMD_REG, 1u << 20);
    while (REG_READ(SPI0_CMD_REG) != 0u) {
    }
}

int SPI_chip_erase(void *flashchip)
{
    Wait_SPI_Idle(flashchip);
    REG_WRITE(SPI0_CMD_REG, 1u << 22);
    rom_spi_flash_cb_t *cb;
    while (cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR, REG_READ(SPI0_CMD_REG) != 0u) {
        if (cb->chip_erase_cb) {
            cb->chip_erase_cb();
        }
    }
    Wait_SPI_Idle(flashchip);
    return 0;
}

int esp_rom_spiflash_read_statushigh(void *flashchip, uint32_t *status)
{
    (void)flashchip;
    Wait_SPI_Idle(*(void *volatile *)G_ROM_FLASHCHIP_ADDR);
    int ret = esp_rom_spiflash_read_user_cmd(status, 0x35u);
    *status <<= 8;
    return ret;
}

int SPI_write_enable(void *flashchip)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->write_enable_cb) {
        return cb->write_enable_cb();
    }
    return _SPI_write_enable(flashchip);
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
    if (SPI_write_enable(chip) != 0) {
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

int SPI_sector_erase(rom_spiflash_chip_t *flashchip, uint32_t sector_addr)
{
    if (sector_addr % flashchip->sector_size != 0u) {
        return 1;
    }
    Wait_SPI_Idle(flashchip);
    REG_WRITE(SPI0_BASE + 0x004u, sector_addr);
    REG_WRITE(SPI0_CMD_REG, 0x01020000u);
    rom_spi_flash_cb_t *cb;
    while (cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR, REG_READ(SPI0_CMD_REG) != 0u) {
        if (cb->chip_erase_cb) {
            cb->chip_erase_cb();
        }
    }
    Wait_SPI_Idle(flashchip);
    return 0;
}

int SPI_block_erase(rom_spiflash_chip_t *flashchip, uint32_t block_addr)
{
    Wait_SPI_Idle(flashchip);
    REG_WRITE(SPI0_BASE + 0x004u, block_addr);
    REG_WRITE(SPI0_CMD_REG, 0x00820000u);
    rom_spi_flash_cb_t *cb;
    while (cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR, REG_READ(SPI0_CMD_REG) != 0u) {
        if (cb->chip_erase_cb) {
            cb->chip_erase_cb();
        }
    }
    Wait_SPI_Idle(flashchip);
    return 0;
}

int SPILock(void *flashchip)
{
    (void)flashchip;
    void *const volatile *chip_p = (void *const volatile *)G_ROM_FLASHCHIP_ADDR;
    uint32_t status;
    if (esp_rom_spiflash_read_statushigh(*chip_p, &status) != 0) {
        return 1;
    }
    REG_SET_BIT(SPI0_CTRL_REG, 1u << 22);
    if (SPI_write_enable(*chip_p) != 0) {
        return 1;
    }
    return esp_rom_spiflash_write_status(*chip_p, status | 0x1Cu) != 0;
}

void spi_flash_boot_attach(uint32_t ishspi, uint32_t legacy, uint32_t wakeup)
{
    SelectSpiFunction(ishspi);
    SPI_init(5u, 4u);
    esp_rom_spiflash_config_readmode(5u, legacy);
    if (wakeup != 0u) {
        SPI_WakeUp();
    }
}

int SPIEraseArea(uint32_t start_addr, uint32_t area_len)
{
    rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    if (cb->erase_area_cb) {
        return cb->erase_area_cb(start_addr, area_len);
    }
    return _SPIEraseArea(start_addr, area_len);
}

void esp_rom_spi_flash_send_resume(void)
{
    REG_CLR_BIT(SPI0_SUSP_CTRL_REG, (1u << 4));
    REG_SET_BIT(SPI0_SUSP_CTRL_REG, 1u);
    while (REG_READ(SPI0_SUSP_CTRL_REG) & 1u) {
        rom_spi_flash_cb_t *cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR;
        if (cb->chip_erase_cb) {
            cb->chip_erase_cb();
        }
    }
}

void esp_rom_spi_set_address_bit_len(uint8_t spi_num, int addr_bits)
{
    uint32_t base = (0x60002u + spi_num) << 12;
    REG_WRITE(base + 0x3Cu, (REG_READ(base + 0x3Cu) & ~2u) | ((addr_bits == 32) ? 2u : 0u));
    REG_WRITE(base + 0x18u, (REG_READ(base + 0x18u) & ~(1u << 30)) | ((addr_bits > 0) ? (1u << 30) : 0u));
    REG_WRITE(base + 0x1Cu, (REG_READ(base + 0x1Cu) & ~0xFC000000u) | (((uint32_t)(addr_bits - 1)) << 26));
}

int esp_rom_spiflash_config_clk(uint8_t freqdiv, uint8_t spi)
{
    Wait_SPI_Idle(*(void *volatile *)G_ROM_FLASHCHIP_ADDR);
    uint32_t base = (0x60002u + spi) << 12;
    if (freqdiv <= 1u) {
        REG_WRITE(base + 0x14u, 0x80000000u);
    } else {
        uint32_t n = freqdiv - 1u;
        uint32_t h = (freqdiv >> 1) - 1u;
        REG_WRITE(base + 0x14u, (n << 16) | (h << 8) | n);
    }
    return 0;
}

__attribute__((noinline)) void spi_dummy_len_fix(uint8_t spi_num, uint32_t freqdiv)
{
    (void)freqdiv;
    uint8_t *chip = *(uint8_t *volatile *)G_ROM_FLASHCHIP_ADDR;
    chip[24 + spi_num] = 0u;
    if (chip[27] != 0u) {
        return;
    }
}

void spi_set_dummy_output(uint8_t spi_num, uint8_t dummy_en, uint8_t io_en)
{
    uint32_t base = (0x60002u + spi_num) << 12;
    if (io_en != 0u) {
        REG_SET_BIT(base + 0x08u, 0x000C0000u);
    } else {
        REG_CLR_BIT(base + 0x08u, 0x000C0000u);
    }
    REG_WRITE(base + 0x08u, (REG_READ(base + 0x08u) & ~4u) | (((uint32_t)dummy_en << 2) & 4u));
    REG_WRITE(base + 0x08u, (REG_READ(base + 0x08u) & ~8u) | (((uint32_t)dummy_en << 3) & 8u));
}

void esp_rom_spi_set_rd_cmd_bit_len(uint8_t spi_num, uint8_t addr_bits, uint8_t mode_bits)
{
    uint32_t base = (0x60002u + spi_num) << 12;
    uint32_t addr_32 = (addr_bits == 32u) ? 2u : 0u;
    REG_WRITE(base + 0x3Cu, (REG_READ(base + 0x3Cu) & ~2u) | addr_32);
    int total = (int)addr_bits + (int)mode_bits;
    REG_WRITE(base + 0x18u, (REG_READ(base + 0x18u) & ~(1u << 30)) | ((total > 0) ? (1u << 30) : 0u));
    if (total <= 0) {
        total = 1;
    }
    REG_WRITE(base + 0x1Cu, (REG_READ(base + 0x1Cu) & ~0xFC000000u) | (((uint32_t)(total - 1)) << 26));
}

int esp_rom_spiflash_read_user_cmd(uint32_t *status, uint8_t cmd)
{
    volatile uint32_t *spi = (volatile uint32_t *)0x60003000u;
    uint32_t ctrl = spi[2];
    uint32_t user = spi[6];
    uint32_t user1 = spi[7];
    uint32_t user2 = spi[8];

    spi[2] = ctrl & 0x00200000u;
    spi[10] = 7u;

    const uint8_t *chip = *(const uint8_t *volatile *)G_ROM_FLASHCHIP_ADDR;
    uint8_t dummy = chip[25];
    if (dummy != 0u) {
        spi[6] = 0xB0000000u;
        spi[7] = dummy - 1u;
    } else {
        spi[6] = 0x90000000u;
    }
    spi[8] = cmd | 0x70000000u;
    spi[22] = 0u;
    spi[0] = 0x00040000u;
    while (spi[0] != 0u) {
    }
    *status = spi[22] & 0xFFu;
    spi[2] = ctrl;
    spi[6] = user;
    spi[7] = user1;
    spi[8] = user2;
    return 0;
}

int Wait_SPI_Idle(void *flashchip)
{
    uint32_t status;
    while (REG_READ(0x60003000u) & 0xFu) {
    }
    return esp_rom_spiflash_read_status(flashchip, &status) != 0;
}

void esp_rom_spi_flash_update_id(void)
{
    uint32_t *chip = *(uint32_t *volatile *)G_ROM_FLASHCHIP_ADDR;
    const uint8_t *chip_b = (const uint8_t *)chip;
    uint8_t dummy = chip_b[25];
    volatile uint32_t *spi = (volatile uint32_t *)0x60003000u;
    if (dummy != 0u) {
        spi[6] |= 0x20000000u;
        spi[7] = (spi[7] & ~0x3Fu) | ((dummy - 1u) & 0x3Fu);
    } else {
        spi[6] &= ~0x20000000u;
    }
    spi[22] = 0u;
    spi[0] = 0x10000000u;
    while (spi[0] != 0u) {
    }
    uint32_t raw = spi[22];
    uint32_t v = raw & 0x00FFFFFFu;
    chip[0] = ((v << 16) & 0x00FF0000u) | (raw & 0x0000FF00u) | (v >> 16);
}

bool spi_flash_check_and_flush_cache(uint32_t addr, uint32_t size)
{
    uint32_t page_size = 0x10000u >> MMU_Get_Page_Mode();
    uint32_t start = addr & -(int32_t)page_size;
    uint32_t end = start + (((addr + size - 1u) - start + page_size) & -(int32_t)page_size);
    bool flushed = false;
    uint32_t chip_pages = spi_flash_get_chip_size() / (0x10000u >> MMU_Get_Page_Mode());

    while (start < end) {
        uint32_t page = start / (0x10000u >> MMU_Get_Page_Mode());
        if (page >= chip_pages) {
            return false;
        }
        uint32_t vaddr = spi_flash_phys2cache(start, 0u);
        if (vaddr != 0u) {
            Cache_Invalidate_Addr(vaddr, 0x10000u >> MMU_Get_Page_Mode());
            flushed = true;
        }
        start += 0x10000u >> MMU_Get_Page_Mode();
    }
    return flushed;
}

int spi_flash_read_encrypted(uint32_t addr, void *out_buf, uint32_t len)
{
    if (addr + len > spi_flash_get_chip_size()) {
        return 0x104;
    }
    if (len == 0u) {
        return 0;
    }
    uint32_t page_size = 0x10000u >> MMU_Get_Page_Mode();
    uint32_t aligned = addr & -(int32_t)page_size;
    uint32_t off = addr - aligned;
    const void *ptr;
    uint32_t handle;
    int err = spi_flash_mmap(aligned, off + len, 0u, &ptr, &handle);
    if (err != 0) {
        return err;
    }
    memcpy(out_buf, (const uint8_t *)ptr + off, len);
    spi_flash_munmap(handle);
    return 0;
}

void spi_common_set_flash_cs_timing(void)
{
    volatile uint32_t *spi0 = (volatile uint32_t *)0x60002000u;
    spi0[6] |= 0xC0u;
    spi0[4] = (spi0[4] & ~0x3E0u) | 0x40u;
    spi0[4] = (spi0[4] & ~0x1Fu) | 1u;

    volatile uint32_t *spi1 = (volatile uint32_t *)0x60003000u;
    spi1[6] |= 0xC0u;
    spi1[4] = (spi1[4] & ~0x3E0u) | 0x40u;
    spi1[4] = (spi1[4] & ~0x1Fu) | 1u;
}

void spi_common_set_dummy_output(uint32_t spi_num)
{
    if ((spi_num & ~2u) == 0u) {
        spi_set_dummy_output(0u, 1u, 1u);
        spi_set_dummy_output(1u, 1u, 1u);
    }
}

int _SPI_write_enable(void *flashchip)
{
    uint32_t status = 0u;
    volatile uint32_t *spi = (volatile uint32_t *)0x60003000u;
    Wait_SPI_Idle(flashchip);
    while ((status & 2u) == 0u) {
        spi[0] = 0x40000000u;
        rom_spi_flash_cb_t *cb;
        while (cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR, spi[0] != 0u) {
            if (cb->chip_erase_cb) {
                cb->chip_erase_cb();
            }
        }
        esp_rom_spiflash_read_status(flashchip, &status);
    }
    return 0;
}

int Enable_QMode(void *flashchip)
{
    uint32_t status_hi;
    if (esp_rom_spiflash_read_statushigh(flashchip, &status_hi) != 0) {
        return 1;
    }
    if ((status_hi & 0x200u) != 0u) {
        return 0;
    }
    REG_SET_BIT(0x60003008u, 0x00400000u);
    if (SPI_write_enable(flashchip) != 0) {
        return 1;
    }
    uint32_t status;
    esp_rom_spiflash_read_status(flashchip, &status);
    return esp_rom_spiflash_write_status(flashchip, status | 0x200u) != 0;
}

int Disable_QMode(void *flashchip)
{
    uint32_t status_hi;
    if (esp_rom_spiflash_read_statushigh(flashchip, &status_hi) != 0) {
        return 1;
    }
    if ((status_hi & 0x200u) == 0u) {
        return 0;
    }
    REG_SET_BIT(0x60003008u, 0x00400000u);
    if (SPI_write_enable(flashchip) != 0) {
        return 1;
    }
    uint32_t status;
    esp_rom_spiflash_read_status(flashchip, &status);
    return esp_rom_spiflash_write_status(flashchip, status & 0xFFu) != 0;
}

int esp_rom_spiflash_write_status(void *flashchip, uint32_t status_value)
{
    Wait_SPI_Idle(flashchip);
    REG_WRITE(0x6000302Cu, (REG_READ(0x6000302Cu) & 0xFFFF0000u) | (status_value & 0xFFFFu));
    REG_WRITE(SPI0_CMD_REG, 1u << 26);
    rom_spi_flash_cb_t *cb;
    while (cb = *(rom_spi_flash_cb_t *volatile *)G_ROM_SPI_FLASH_CB_ADDR, REG_READ(SPI0_CMD_REG) != 0u) {
        if (cb->chip_erase_cb) {
            cb->chip_erase_cb();
        }
    }
    Wait_SPI_Idle(flashchip);
    return 0;
}

int _esp_rom_spiflash_unlock(void)
{
    void *const volatile *chip_p = (void *const volatile *)G_ROM_FLASHCHIP_ADDR;
    uint32_t status;
    if (esp_rom_spiflash_read_statushigh(*chip_p, &status) != 0) {
        return 1;
    }
    status &= 0x200u;
    if (SPI_write_enable(*chip_p) != 0) {
        return 1;
    }
    REG_SET_BIT(SPI0_CTRL_REG, 1u << 22);
    return esp_rom_spiflash_write_status(*chip_p, status) != 0;
}

int _esp_rom_spiflash_erase_block(uint32_t block_num)
{
    REG_WRITE(0x60003018u, REG_READ(0x60003018u) & 0xDFFFFFFFu);
    const uint8_t *cb = *(const uint8_t *const volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    esp_rom_spi_set_address_bit_len(1u, (int)cb[2]);
    rom_spiflash_chip_t *chip = *(rom_spiflash_chip_t *volatile *)G_ROM_FLASHCHIP_ADDR;
    if (block_num >= chip->chip_size / chip->block_size) {
        return 1;
    }
    if (SPI_write_enable(chip) != 0) {
        return 1;
    }
    return SPI_block_erase(chip, block_num * chip->block_size) != 0;
}

int _esp_rom_spiflash_erase_sector(uint32_t sector_num)
{
    REG_WRITE(0x60003018u, REG_READ(0x60003018u) & 0xDFFFFFFFu);
    const uint8_t *cb = *(const uint8_t *const volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    esp_rom_spi_set_address_bit_len(1u, (int)cb[1]);
    rom_spiflash_chip_t *chip = *(rom_spiflash_chip_t *volatile *)G_ROM_FLASHCHIP_ADDR;
    if (sector_num >= chip->chip_size / chip->sector_size) {
        return 1;
    }
    if (SPI_write_enable(chip) != 0) {
        return 1;
    }
    return SPI_sector_erase(chip, sector_num * chip->sector_size) != 0;
}

static const uint32_t s_spi_read_mode_bits[6] = {
    0x00100000u, 0x01000000u, 0x00004000u, 0x00002000u, 0x00000000u, 0x00000000u,
};

int SPIMasterReadModeCnfig(uint32_t mode)
{
    void *chip = *(void *volatile *)G_ROM_FLASHCHIP_ADDR;
    Wait_SPI_Idle(chip);
    REG_CLR_BIT(0x60003008u, 0x01906100u);
    REG_CLR_BIT(0x60002008u, 0x01906100u);
    uint32_t bits = 0u;
    if (mode <= 5u) {
        bits = s_spi_read_mode_bits[mode];
    }
    REG_SET_BIT(0x60003008u, bits);
    REG_SET_BIT(0x60002008u, bits);
    spi_cache_mode_switch(bits);
    return 0;
}

int esp_rom_spiflash_read_status(void *flashchip, uint32_t *status)
{
    uint32_t s = 1u;
    const uint8_t *chip_bytes = *(const uint8_t *const volatile *)G_ROM_FLASHCHIP_ADDR;
    if (chip_bytes[25] == 0u) {
        REG_WRITE(0x60003018u, REG_READ(0x60003018u) & 0xDFFFFFFFu);
        while ((s & 1u) != 0u) {
            REG_WRITE(0x6000302Cu, REG_READ(0x6000302Cu) & 0xFFFF0000u);
            REG_WRITE(SPI0_CMD_REG, 0x08000000u);
            while (REG_READ(SPI0_CMD_REG) != 0u) {
            }
            s = ((const rom_spiflash_chip_t *)flashchip)->status_mask & REG_READ(0x6000302Cu);
        }
    } else {
        do {
            esp_rom_spiflash_read_user_cmd(&s, 5u);
        } while ((s & 1u) != 0u);
    }
    *status = s;
    return 0;
}

int esp_rom_spiflash_config_readmode(uint32_t mode, int disable_qmode)
{
    REG_CLR_BIT(0x60003008u, 0x01906100u);
    REG_CLR_BIT(0x60002008u, 0x01906100u);
    uint32_t bits = 0u;
    if (mode <= 5u) {
        bits = s_spi_read_mode_bits[mode];
        if (mode <= 1u) {
            Enable_QMode(*(void *volatile *)G_ROM_FLASHCHIP_ADDR);
        } else if (disable_qmode != 0) {
            Disable_QMode(*(void *volatile *)G_ROM_FLASHCHIP_ADDR);
        }
    } else if (disable_qmode != 0) {
        Disable_QMode(*(void *volatile *)G_ROM_FLASHCHIP_ADDR);
    }
    REG_SET_BIT(0x60003008u, bits);
    REG_SET_BIT(0x60002008u, bits);
    spi_cache_mode_switch(bits);
    return 0;
}

void SelectSpiFunction(int spi_num)
{
    if (spi_num != 0) {
        return;
    }
    gpio_output_disable(18u);
    gpio_pad_select_gpio(18u);
    gpio_output_disable(17u);
    gpio_pad_select_gpio(17u);
    gpio_pad_pullup(19u);
    REG_CLR_BIT(0x60090050u, 0x7000u);
    gpio_pad_unhold(19u);
    gpio_pad_pullup(16u);
    REG_CLR_BIT(0x60090044u, 0x7000u);
    gpio_pad_unhold(16u);
    gpio_pad_input_enable(16u);
    gpio_pad_pullup(20u);
    REG_CLR_BIT(0x60090054u, 0x7000u);
    gpio_pad_unhold(20u);
    gpio_pad_input_enable(20u);
    gpio_pad_pullup(18u);
    gpio_pad_unhold(18u);
    gpio_pad_pullup(17u);
    gpio_pad_unhold(17u);
    gpio_pad_pullup(15u);
    REG_CLR_BIT(0x60090040u, 0x7000u);
    gpio_pad_unhold(15u);
}

void spi_cache_mode_switch(uint32_t mode_bits)
{
    REG_WRITE(0x6000202Cu, REG_READ(0x6000202Cu) & 0xFF00FFFFu);
    const uint8_t *chip_bytes = *(const uint8_t *const volatile *)G_ROM_FLASHCHIP_ADDR;
    uint32_t dummy_len;
    uint32_t mode_len = 0u;
    if ((mode_bits & 0x01002000u) == 0x01002000u) {
        REG_CLR_BIT(0x60002018u, 0x08000000u);
        REG_SET_BIT(0x60002018u, 0x70000000u);
        REG_WRITE(0x60002020u, (REG_READ(0x60002020u) & 0xFFFF0000u) | 0xEBu);
        mode_len = 8u;
        dummy_len = (uint32_t)chip_bytes[24] + 4u;
    } else if ((mode_bits & 0x2000u) != 0u) {
        REG_CLR_BIT(0x60002018u, 0x08000000u);
        REG_SET_BIT(0x60002018u, 0x70000000u);
        REG_WRITE(0x6000201Cu, (REG_READ(0x6000201Cu) & 0x03FFFFFFu) | 0x5C000000u);
        if ((mode_bits & 0x00100000u) != 0u) {
            REG_WRITE(0x60002020u, (REG_READ(0x60002020u) & 0xFFFF0000u) | 0x6Bu);
            dummy_len = (uint32_t)chip_bytes[24] + 8u;
        } else if ((mode_bits & 0x00800000u) != 0u) {
            REG_WRITE(0x60002020u, (REG_READ(0x60002020u) & 0xFFFF0000u) | 0xBBu);
            mode_len = 4u;
            dummy_len = (uint32_t)chip_bytes[24] + 2u;
        } else if ((mode_bits & 0x4000u) != 0u) {
            REG_WRITE(0x60002020u, (REG_READ(0x60002020u) & 0xFFFF0000u) | 0x3Bu);
            dummy_len = (uint32_t)chip_bytes[24] + 8u;
        } else {
            REG_WRITE(0x60002020u, (REG_READ(0x60002020u) & 0xFFFF0000u) | 0x0Bu);
            dummy_len = (uint32_t)chip_bytes[24] + 8u;
        }
    } else {
        REG_CLR_BIT(0x60002018u, 0x08000000u);
        REG_SET_BIT(0x60002018u, 0x50000000u);
        REG_WRITE(0x60002020u, (REG_READ(0x60002020u) & 0xFFFF0000u) | 0x03u);
        dummy_len = chip_bytes[24];
    }
    esp_rom_spi_set_rd_cmd_bit_len(0u, 24u, (uint8_t)mode_len);
    (void)dummy_len;
}

void SPI_init(uint32_t mode, uint32_t freqdiv)
{
    REG_CLR_BIT(0x6009601Cu, 0xFFu);
    REG_SET_BIT(0x6000203Cu, 0x80000000u);
    while ((int32_t)REG_READ(0x60002170u) >= 0) {
    }
    REG_SET_BIT(0x60096018u, 1u);
    REG_SET_BIT(0x60096018u, 2u);
    REG_CLR_BIT(0x60096018u, 2u);
    while ((REG_READ(0x60096018u) & 0x20u) == 0u) {
    }
    REG_CLR_BIT(0x600030A4u, 1u);
    REG_CLR_BIT(0x60002034u, 1u);
    REG_SET_BIT(0x60002034u, 2u);
    spi_common_set_dummy_output(mode);
    spi_common_set_flash_cs_timing();
    uint32_t mode_bits = 0u;
    if (mode <= 5u) {
        mode_bits = s_spi_read_mode_bits[mode];
    }
    spi_dummy_len_fix(0u, freqdiv);
    spi_dummy_len_fix(1u, freqdiv);
    if (freqdiv <= 1u) {
        REG_WRITE(0x60003014u, 0x80000000u);
        REG_WRITE(0x60002014u, 0x80000000u);
    } else {
        uint32_t div = (((freqdiv >> 1) - 1u) << 8) | ((freqdiv - 1u) << 16) | (freqdiv - 1u);
        REG_WRITE(0x60003014u, div);
        REG_WRITE(0x60002014u, div);
    }
    REG_WRITE(0x60003008u, mode_bits | 0x208000u);
    REG_WRITE(0x60002008u, mode_bits | 0x200000u);
    REG_WRITE(0x60002028u, (REG_READ(0x60002028u) & 0xFFFFFC00u) | 0xFFu);
    REG_WRITE(0x60002024u, (REG_READ(0x60002024u) & 0xFFFFFC00u) | 0xFFu);
    REG_WRITE(0x60002020u, (REG_READ(0x60002020u) & 0x0FFFFFFFu) | 0x70000000u);
    REG_SET_BIT(0x6000203Cu, 1u);
    REG_CLR_BIT(0x6000203Cu, 0x80000000u);
    spi_cache_mode_switch(mode_bits);
    REG_SET_BIT(0x6000203Cu, 4u);
}

int SPI_read_data(const rom_spiflash_chip_t *chip, uint32_t addr, uint32_t *dst, int32_t len)
{
    if (chip->chip_size < addr + (uint32_t)len) {
        return 1;
    }
    const uint32_t *cb = *(const uint32_t *const volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    while (len > 0) {
        uint32_t chunk = cb[1];
        if ((uint32_t)len < chunk) {
            REG_WRITE(0x60003004u, addr);
            REG_WRITE(0x60003028u, chunk * 8u - 1u);
            REG_WRITE(SPI0_CMD_REG, 0x40000u);
            while (REG_READ(SPI0_CMD_REG) != 0u) {
            }
            uint32_t words = (uint8_t)((uint32_t)len >> 2);
            if ((len & 3) != 0) {
                words = (uint8_t)(words + 1u);
            }
            for (uint8_t i = 0u; i < words; i++) {
                dst[i] = REG_READ(0x60003058u + (uint32_t)i * 4u);
            }
            return 0;
        }
        REG_WRITE(0x60003028u, chunk * 8u - 1u);
        REG_WRITE(0x60003004u, addr);
        REG_WRITE(SPI0_CMD_REG, 0x40000u);
        while (REG_READ(SPI0_CMD_REG) != 0u) {
        }
        for (uint8_t i = 0u; i < (cb[1] >> 2); i++) {
            *dst++ = REG_READ(0x60003058u + (uint32_t)i * 4u);
        }
        len -= (int32_t)cb[1];
        addr += cb[1];
    }
    return 0;
}

void SetSpiDrvs(uint32_t wp_pin, uint32_t pin_cfg, const uint8_t *drv_cfg)
{
    uint32_t d0 = drv_cfg[0];
    uint32_t d1 = drv_cfg[1];
    uint32_t d2 = drv_cfg[2];
    (void)wp_pin;
    uint32_t clk_pin;
    uint32_t q_pin;
    uint32_t d_pin;
    uint32_t cs0_pin;
    uint32_t hd_pin;
    uint32_t wp_gpio;

    if ((d0 | d1 | d2) != 0u) {
        ets_printf("clk_drv:0x%02x,q_drv:0x%02x,d_drv:0x%02x,cs0_drv:0x%02x,hd_drv:0x%02x,wp_drv:0x%02x\n",
                   d0 & 0xFu, d0 >> 4, d1 & 0xFu, d1 >> 4, d2 & 0xFu, d2 >> 4);
    }
    if (pin_cfg == 0u) {
        clk_pin = 19u;
        q_pin = 16u;
        d_pin = 20u;
        cs0_pin = 15u;
        hd_pin = 18u;
        wp_gpio = 17u;
    } else {
        clk_pin = pin_cfg & 0x3Fu;
        q_pin = (pin_cfg >> 6) & 0x3Fu;
        d_pin = (pin_cfg >> 12) & 0x3Fu;
        cs0_pin = (pin_cfg >> 18) & 0x3Fu;
        hd_pin = (pin_cfg >> 24) & 0x3Fu;
        wp_gpio = wp_pin;
    }
    if ((d0 & 8u) != 0u) {
        gpio_pad_set_drv(clk_pin, d0 & 3u);
    }
    if (((d0 >> 4) & 8u) != 0u) {
        gpio_pad_set_drv(q_pin, (d0 >> 4) & 3u);
    }
    if ((d1 & 8u) != 0u) {
        gpio_pad_set_drv(d_pin, d1 & 3u);
    }
    if (((d1 >> 4) & 8u) != 0u) {
        gpio_pad_set_drv(cs0_pin, (d1 >> 4) & 3u);
    }
    if (hd_pin <= 0x2Eu && (d2 & 8u) != 0u) {
        gpio_pad_set_drv(hd_pin, d2 & 3u);
    }
    if (wp_gpio <= 0x2Eu && ((d2 >> 4) & 8u) != 0u) {
        gpio_pad_set_drv(wp_gpio, (d2 >> 4) & 3u);
    }
}

int _SPIEraseArea(uint32_t start_addr, uint32_t len)
{
    const rom_spiflash_chip_t *const volatile *chip_p =
        (const rom_spiflash_chip_t *const volatile *)G_ROM_FLASHCHIP_ADDR;
    if ((*chip_p)->chip_size < start_addr + len) {
        return 1;
    }
    uint32_t sec_size = (*chip_p)->sector_size;
    if ((start_addr % sec_size) != 0u) {
        return 1;
    }
    if (esp_rom_spiflash_unlock() != 0) {
        return 1;
    }
    sec_size = (*chip_p)->sector_size;
    uint32_t sec_num = start_addr / sec_size;
    uint32_t num_sec = len / sec_size;
    uint32_t sec_per_blk = (*chip_p)->block_size / sec_size;
    if ((len % sec_size) != 0u) {
        num_sec++;
    }
    int32_t head = (int32_t)(sec_per_blk - (sec_num % sec_per_blk));
    if ((int32_t)num_sec < head) {
        head = (int32_t)num_sec;
    }
    uint32_t end_head = sec_num + (uint32_t)head;
    while (sec_num != end_head) {
        if (esp_rom_spiflash_erase_sector(sec_num) != 0) {
            return 1;
        }
        sec_num++;
    }
    uint32_t rem = num_sec - (uint32_t)head;
    while (sec_per_blk < rem) {
        if (esp_rom_spiflash_erase_block(end_head / sec_per_blk) != 0) {
            return 1;
        }
        end_head += sec_per_blk;
        rem -= sec_per_blk;
    }
    while ((int32_t)rem > 0) {
        if (esp_rom_spiflash_erase_sector(end_head) != 0) {
            return 1;
        }
        end_head++;
        rem--;
    }
    return 0;
}

int _esp_rom_spiflash_write(uint32_t dst_addr, const uint32_t *src, int32_t len)
{
    REG_CLR_BIT(0x60003018u, 0x20000000u);
    const uint8_t *cb = *(const uint8_t *const volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    esp_rom_spi_set_address_bit_len(1u, cb[0]);
    uint32_t ctrl_saved = REG_READ(0x60003008u);
    REG_WRITE(0x60003008u, ctrl_saved & 0xFE6FBFFFu);
    rom_spiflash_chip_t *const volatile *chip_p = (rom_spiflash_chip_t *const volatile *)G_ROM_FLASHCHIP_ADDR;
    int ret = 0;
    if ((*chip_p)->chip_size < dst_addr + (uint32_t)len) {
        ret = 1;
    } else {
        uint32_t page_size = (*chip_p)->page_size;
        uint32_t first_len = page_size - (dst_addr % page_size);
        uint32_t ulen = (uint32_t)len;
        if (ulen < first_len) {
            ret = SPI_page_program(*chip_p, dst_addr, src, ulen) != 0;
        } else {
            if (SPI_page_program(*chip_p, dst_addr, src, first_len) != 0) {
                ret = 1;
            } else {
                uint32_t full_pages = ((dst_addr % page_size) - page_size + ulen) / page_size;
                uint32_t off = first_len;
                for (uint8_t i = 0u; i < full_pages; i++) {
                    if (SPI_page_program(*chip_p, dst_addr + off,
                                         (const uint8_t *)src + (off & 0xFFFFFFFCu), page_size) != 0) {
                        ret = 1;
                        goto done;
                    }
                    off += page_size;
                }
                ret = SPI_page_program(*chip_p, dst_addr + off,
                                       (const uint8_t *)src + (off & 0xFFFFFFFCu), ulen - off);
            }
        }
    }
done:
    REG_WRITE(0x60003008u, ctrl_saved);
    return ret;
}

int _esp_rom_spiflash_read(uint32_t src_addr, uint32_t *dest, int32_t len)
{
    rom_spiflash_chip_t *const volatile *chip_p =
        (rom_spiflash_chip_t *const volatile *)G_ROM_FLASHCHIP_ADDR;
    const uint8_t *const volatile *cb_p = (const uint8_t *const volatile *)G_ROM_SPI_FLASH_CB_ADDR;
    Wait_SPI_Idle(*chip_p);
    REG_CLR_BIT(0x60003018u, 0x08000000u);
    REG_SET_BIT(0x60003018u, 0x10000000u);
    REG_WRITE(0x60003020u, (REG_READ(0x60003020u) & 0x0FFFFFFFu) | 0x70000000u);
    REG_WRITE(0x6000302Cu, REG_READ(0x6000302Cu) & 0xFF00FFFFu);
    uint32_t ctrl = REG_READ(0x60003008u);
    uint8_t extra_dummy;
    if ((ctrl & 0x01002000u) == 0x01002000u) {
        REG_WRITE(0x60003020u, (REG_READ(0x60003020u) & 0xFFFF0000u) | 0xEBu);
        extra_dummy = 8u;
    } else if ((ctrl & 0x2000u) != 0u) {
        if ((ctrl & 0x800000u) != 0u) {
            REG_WRITE(0x60003020u, (REG_READ(0x60003020u) & 0xFFFF0000u) | 0xBBu);
            extra_dummy = 4u;
        } else {
            uint32_t cmd;
            if ((ctrl & 0x100000u) != 0u) {
                cmd = 0x6Bu;
            } else if ((ctrl & 0x4000u) != 0u) {
                cmd = 0x3Bu;
            } else {
                cmd = 0x0Bu;
            }
            REG_WRITE(0x60003020u, (REG_READ(0x60003020u) & 0xFFFF0000u) | cmd);
            extra_dummy = 0u;
        }
    } else {
        REG_WRITE(0x60003020u, (REG_READ(0x60003020u) & 0xFFFF0000u) | 3u);
        extra_dummy = 0u;
    }
    esp_rom_spi_set_rd_cmd_bit_len(1u, (*cb_p)[3], extra_dummy);
    return SPI_read_data(*chip_p, src_addr, dest, len) != 0;
}

void esp_rom_spi_flash_auto_sus_res(uint32_t enable)
{
    volatile uint32_t *spi0 = (volatile uint32_t *)SPI0_BASE;
    spi0[39] |= 0x01000000u;
    spi0[39] |= 0x00800000u;
    spi0[39] = (spi0[39] & 0x01FFFFFFu) | 0x0A000000u;
    spi0[39] &= 0xFFBFFFFFu;
    spi0[39] = (spi0[39] & 0xFFC0003Fu) | 0x00002100u;
    spi0[40] = (spi0[40] & 0x0000FFFFu) | 0x00350000u;
    spi0[40] = (spi0[40] & 0xFFFF0000u) | 0x00000075u;
    spi0[40] = (spi0[40] & 0x0000FFFFu) | 0x007A0000u;
    if (enable) {
        spi0[39] |= 0x00000010u;
        spi0[39] |= 0x00000020u;
    } else {
        spi0[39] &= ~0x00000010u;
        spi0[39] &= ~0x00000020u;
    }
}
