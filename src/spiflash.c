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
#include "spiflash.h"

#define SPI_FLASH_CMD_PP 0x02u

typedef struct {
    uint8_t pp_addr_bit_len;
    uint8_t se_addr_bit_len;
    uint8_t be_addr_bit_len;
    uint8_t rd_addr_bit_len;
    uint32_t read_sub_len;
    uint32_t write_sub_len;
    int (*unlock_cb)(void);
    int (*erase_sector_cb)(uint32_t sector_num);
    int (*erase_block_cb)(uint32_t block_num);
    int (*read_cb)(uint32_t src_addr, uint32_t *dest, int32_t len);
    int (*write_cb)(uint32_t dest_addr, const uint32_t *src, int32_t len);
    int (*write_enc_cb)(uint32_t flash_addr, const uint32_t *data, uint32_t len);
    void (*check_sus_cb)(void);
    int (*write_enable_cb)(void);
    int (*wait_idle_cb)(void);
    int (*erase_area_cb)(uint32_t start_addr, uint32_t area_len);
} rom_spi_flash_cb_t;

/* Defined here so that GCC addresses them through section anchors, as the ROM does. */
rom_spiflash_legacy_data_t *rom_spiflash_legacy_data;
rom_spi_flash_cb_t *rom_spiflash_legacy_funcs;

static inline uint32_t spi_read_mode_bits(uint32_t mode)
{
    switch (mode) {
    case 0u:
        return 0x00100000u;
    case 1u:
        return 0x01000000u;
    case 2u:
        return 0x00004000u;
    case 3u:
        return 0x00002000u;
    case 4u:
        return 0x00000000u;
    case 5u:
        return 0x00000000u;
    default:
        return 0x00000000u;
    }
}

void esp_rom_spiflash_select_qio_pins(uint8_t wp_gpio_num, uint32_t spiconfig)
{
    (void)wp_gpio_num;
    if (spiconfig != 0) {
        return;
    }
    REG_CLR_BIT(IO_MUX_GPIO19_REG, IO_MUX_MCU_SEL_M);
    REG_CLR_BIT(IO_MUX_GPIO18_REG, IO_MUX_MCU_SEL_M);
}

esp_rom_spiflash_result_t esp_rom_spiflash_write_disable(void)
{
    REG_WRITE(SPI1_MEM_CMD_REG, 1u << 29);
    while (REG_READ(SPI1_MEM_CMD_REG) != 0u) {
    }
    return 0;
}

void SPI_WakeUp(void)
{
    uint32_t val = REG_READ(SPI1_MEM_CTRL1_REG) & ~0x00000FFCu;
    REG_WRITE(SPI1_MEM_CTRL1_REG, val | 0x000007FCu);
    REG_CLR_BIT(SPI1_MEM_MISC_REG, 1u << 3);
    REG_CLR_BIT(SPI1_MEM_CTRL_REG, 0x00008000u);
    REG_WRITE(SPI1_MEM_CMD_REG, 1u << 20);
    while (REG_READ(SPI1_MEM_CMD_REG) != 0u) {
    }
}

esp_rom_spiflash_result_t SPI_chip_erase(void *flashchip)
{
    Wait_SPI_Idle(flashchip);
    REG_WRITE(SPI1_MEM_CMD_REG, 1u << 22);
    rom_spi_flash_cb_t *cb;
    while (cb = rom_spiflash_legacy_funcs, REG_READ(SPI1_MEM_CMD_REG) != 0u) {
        if (cb->check_sus_cb) {
            cb->check_sus_cb();
        }
    }
    Wait_SPI_Idle(flashchip);
    return 0;
}

esp_rom_spiflash_result_t esp_rom_spiflash_read_statushigh(void *flashchip, uint32_t *status)
{
    (void)flashchip;
    Wait_SPI_Idle(rom_spiflash_legacy_data);
    int ret = esp_rom_spiflash_read_user_cmd(status, 0x35u);
    *status <<= 8;
    return ret;
}

esp_rom_spiflash_result_t SPI_write_enable(void *flashchip)
{
    rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
    if (cb->write_enable_cb) {
        return cb->write_enable_cb();
    }
    return _SPI_write_enable(flashchip);
}

esp_rom_spiflash_result_t SPI_page_program(rom_spiflash_chip_t *flashchip, uint32_t addr, const uint32_t *src, int32_t len)
{
    if ((len & 3) != 0) {
        return 1;
    }
    if (flashchip->page_size < (addr % flashchip->page_size) + len) {
        return 1;
    }
    Wait_SPI_Idle(flashchip);
    while (len > 0) {
        if (SPI_write_enable(flashchip) != 0) {
            return 1;
        }
        if ((uint32_t)len >= rom_spiflash_legacy_funcs->write_sub_len) {
            REG_WRITE(SPI1_MEM_ADDR_REG, addr);
            REG_SET_FIELD(SPI1_MEM_MOSI_DLEN_REG, SPI_MEM_USR_MOSI_DBITLEN, (rom_spiflash_legacy_funcs->write_sub_len << 3) - 1);
            for (uint8_t i = 0u; i < (rom_spiflash_legacy_funcs->write_sub_len >> 2); i++) {
                REG_WRITE(SPI1_MEM_W0_REG + i * 4u, *src++);
            }
            len -= rom_spiflash_legacy_funcs->write_sub_len;
            addr += rom_spiflash_legacy_funcs->write_sub_len;
        } else {
            REG_WRITE(SPI1_MEM_ADDR_REG, addr);
            REG_SET_FIELD(SPI1_MEM_MOSI_DLEN_REG, SPI_MEM_USR_MOSI_DBITLEN, (len << 3) - 1);
            uint8_t words = (0 == (len & 3)) ? (len >> 2) : (len >> 2) + 1;
            for (uint8_t i = 0u; i < words; i++) {
                REG_WRITE(SPI1_MEM_W0_REG + i * 4u, *src++);
            }
            len = 0;
        }
        REG_SET_BIT(SPI1_MEM_USER_REG, SPI_MEM_USR_COMMAND | SPI_MEM_USR_ADDR | SPI_MEM_USR_MOSI);
        REG_CLR_BIT(SPI1_MEM_USER_REG, SPI_MEM_USR_MISO | SPI_MEM_USR_DUMMY);
        REG_WRITE(SPI1_MEM_USER2_REG, (7u << SPI_MEM_USR_COMMAND_BITLEN_S) | SPI_FLASH_CMD_PP);
        REG_WRITE(SPI1_MEM_CMD_REG, 0x60000u);
        while (REG_READ(SPI1_MEM_CMD_REG) != 0u) {
            if (rom_spiflash_legacy_funcs->check_sus_cb) {
                rom_spiflash_legacy_funcs->check_sus_cb();
            }
        }
        Wait_SPI_Idle(flashchip);
    }
    return 0;
}

esp_rom_spiflash_result_t esp_rom_spiflash_wait_idle(void)
{
    rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
    if (cb->wait_idle_cb) {
        return cb->wait_idle_cb();
    }
    return Wait_SPI_Idle(rom_spiflash_legacy_data);
}

esp_rom_spiflash_result_t esp_rom_spiflash_unlock(void)
{
    rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
    if (cb->unlock_cb) {
        return cb->unlock_cb();
    }
    return _esp_rom_spiflash_unlock();
}

esp_rom_spiflash_result_t esp_rom_spiflash_erase_chip(void)
{
    if (SPI_write_enable(rom_spiflash_legacy_data) != 0) {
        return 1;
    }
    return SPI_chip_erase(&rom_spiflash_legacy_data->chip) != 0;
}

esp_rom_spiflash_result_t esp_rom_spiflash_erase_block(uint32_t block_num)
{
    rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
    if (cb->erase_block_cb) {
        return cb->erase_block_cb(block_num);
    }
    return _esp_rom_spiflash_erase_block(block_num);
}

esp_rom_spiflash_result_t esp_rom_spiflash_erase_sector(uint32_t sector_num)
{
    rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
    if (cb->erase_sector_cb) {
        return cb->erase_sector_cb(sector_num);
    }
    return _esp_rom_spiflash_erase_sector(sector_num);
}

esp_rom_spiflash_result_t esp_rom_spiflash_write(uint32_t dest_addr, const uint32_t *src, int32_t len)
{
    rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
    if (cb->write_cb) {
        return cb->write_cb(dest_addr, src, len);
    }
    return _esp_rom_spiflash_write(dest_addr, src, len);
}

esp_rom_spiflash_result_t esp_rom_spiflash_read(uint32_t src_addr, uint32_t *dest, int32_t len)
{
    rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
    if (cb->read_cb) {
        return cb->read_cb(src_addr, dest, len);
    }
    return _esp_rom_spiflash_read(src_addr, dest, len);
}

esp_rom_spiflash_result_t esp_rom_spiflash_config_param(uint32_t device_id, uint32_t chip_size, uint32_t block_size,
                                  uint32_t sector_size, uint32_t page_size, uint32_t status_mask)
{
    rom_spiflash_chip_t *chip = &rom_spiflash_legacy_data->chip;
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

    if (((flash_addr | len) & 15) != 0) {
        return 1;
    }
    esp_rom_spiflash_write_encrypted_enable();
    if (dest == 0) {
        REG_CLR_BIT(SPI0_MEM_XTS_DESTINATION_REG, 1);
    } else if (dest == 1) {
        REG_SET_BIT(SPI0_MEM_XTS_DESTINATION_REG, 1);
    } else {
        ret = 1;
        goto out;
    }
    ret = esp_rom_spiflash_unlock();
    if (ret != 0) {
        goto out;
    }

    uint32_t cmd = use_user_cmd ? (SPI_MEM_USR | SPI_MEM_FLASH_PE) : SPI_MEM_FLASH_PP;
    while (len != 0) {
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
        while (REG_READ(SPI0_MEM_XTS_STATE_REG) != 3 && tries != 100000) {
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
        rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
        while (REG_READ(SPI1_MEM_CMD_REG) != 0) {
            if (cb->check_sus_cb) {
                cb->check_sus_cb();
            }
        }
        REG_SET_BIT(SPI0_MEM_XTS_DESTROY_REG, 1);
        len -= block;
        src += block;
        flash_addr += block;
    }
    ret = esp_rom_spiflash_wait_idle();

out:
    esp_rom_spiflash_write_encrypted_disable();
    return ret;
}

esp_rom_spiflash_result_t SPI_sector_erase(rom_spiflash_chip_t *flashchip, uint32_t sector_addr)
{
    int ret = 1;

    if (sector_addr % flashchip->sector_size == 0u) {
        Wait_SPI_Idle(flashchip);
        REG_WRITE(DR_REG_SPI1_BASE + 0x004u, sector_addr);
        REG_WRITE(SPI1_MEM_CMD_REG, 0x01020000u);
        rom_spi_flash_cb_t *cb;
        while (cb = rom_spiflash_legacy_funcs, (ret = *(volatile int *)SPI1_MEM_CMD_REG) != 0) {
            if (cb->check_sus_cb) {
                cb->check_sus_cb();
            }
        }
        Wait_SPI_Idle(flashchip);
    }
    return ret;
}
esp_rom_spiflash_result_t SPI_block_erase(rom_spiflash_chip_t *flashchip, uint32_t block_addr)
{
    Wait_SPI_Idle(flashchip);
    REG_WRITE(DR_REG_SPI1_BASE + 0x004u, block_addr);
    REG_WRITE(SPI1_MEM_CMD_REG, 0x00820000u);
    rom_spi_flash_cb_t *cb;
    while (cb = rom_spiflash_legacy_funcs, REG_READ(SPI1_MEM_CMD_REG) != 0u) {
        if (cb->check_sus_cb) {
            cb->check_sus_cb();
        }
    }
    Wait_SPI_Idle(flashchip);
    return 0;
}

esp_rom_spiflash_result_t SPILock(void *flashchip)
{
    (void)flashchip;
    uint32_t status;
    if (esp_rom_spiflash_read_statushigh(rom_spiflash_legacy_data, &status) != 0) {
        return 1;
    }
    REG_SET_BIT(SPI1_MEM_CTRL_REG, 1u << 22);
    if (SPI_write_enable(rom_spiflash_legacy_data) != 0) {
        return 1;
    }
    return esp_rom_spiflash_write_status(rom_spiflash_legacy_data, status | 0x1Cu) != 0;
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

esp_rom_spiflash_result_t SPIEraseArea(uint32_t start_addr, uint32_t area_len)
{
    rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
    if (cb->erase_area_cb) {
        return cb->erase_area_cb(start_addr, area_len);
    }
    return _SPIEraseArea(start_addr, area_len);
}

void esp_rom_spi_flash_send_resume(void)
{
    REG_CLR_BIT(SPI1_MEM_SUSP_CTRL_REG, (1u << 4));
    REG_SET_BIT(SPI1_MEM_SUSP_CTRL_REG, 1u);
    while (REG_READ(SPI1_MEM_SUSP_CTRL_REG) & 1u) {
        rom_spi_flash_cb_t *cb = rom_spiflash_legacy_funcs;
        if (cb->check_sus_cb) {
            cb->check_sus_cb();
        }
    }
}

void esp_rom_spi_set_address_bit_len(uint8_t spi_num, int addr_bits)
{
    uint32_t base = REG_SPI_MEM_BASE(spi_num);
    REG_WRITE(base + 0x3Cu, (REG_READ(base + 0x3Cu) & ~2u) | ((addr_bits == 32) ? 2u : 0u));
    REG_WRITE(base + 0x18u, (REG_READ(base + 0x18u) & ~(1u << 30)) | ((addr_bits > 0) ? (1u << 30) : 0u));
    REG_WRITE(base + 0x1Cu, (REG_READ(base + 0x1Cu) & ~0xFC000000u) | (((uint32_t)(addr_bits - 1)) << 26));
}

esp_rom_spiflash_result_t esp_rom_spiflash_config_clk(uint8_t freqdiv, uint8_t spi)
{
    Wait_SPI_Idle(rom_spiflash_legacy_data);
    uint32_t base = REG_SPI_MEM_BASE(spi);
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
    if (rom_spiflash_legacy_data->sig_matrix != 0u) {
        rom_spiflash_legacy_data->dummy_len_plus[spi_num] = 0u;
    } else {
        rom_spiflash_legacy_data->dummy_len_plus[spi_num] = 0u;
    }
}

void spi_set_dummy_output(uint8_t spi_num, uint8_t dummy_en, uint8_t io_en)
{
    uint32_t base = REG_SPI_MEM_BASE(spi_num);
    if (io_en != 0u) {
        REG_SET_BIT(base + 0x08u, 0x000C0000u);
    } else {
        REG_CLR_BIT(base + 0x08u, 0x000C0000u);
    }
    REG_WRITE(base + 0x08u, (REG_READ(base + 0x08u) & ~4u) | (((uint32_t)dummy_en << 2) & 4u));
    REG_WRITE(base + 0x08u, (REG_READ(base + 0x08u) & ~8u) | (((uint32_t)dummy_en << 3) & 8u));
}

void esp_rom_spi_set_rd_cmd_bit_len(int spi_num, int addr_bits, int mode_bits, int dummy_bits)
{
    uint32_t base = REG_SPI_MEM_BASE(spi_num);
    REG_WRITE(base + 0x3Cu, (REG_READ(base + 0x3Cu) & ~2u) | ((addr_bits == 32) ? 2u : 0u));
    mode_bits += addr_bits;
    REG_WRITE(base + 0x18u, (REG_READ(base + 0x18u) & ~(1u << 30)) | (((mode_bits > 0) & 1u) << 30));
    REG_WRITE(base + 0x1Cu, (REG_READ(base + 0x1Cu) & ~0xFC000000u) |
              (((uint32_t)(((mode_bits > 0) ? mode_bits : 1) - 1)) << 26));
    REG_WRITE(base + 0x18u, (REG_READ(base + 0x18u) & ~(1u << 29)) | (((dummy_bits > 0) & 1u) << 29));
    REG_WRITE(base + 0x1Cu, (REG_READ(base + 0x1Cu) & ~0x3Fu) |
              (((uint32_t)(((dummy_bits > 0) ? dummy_bits : 1) - 1)) & 0x3Fu));
}

esp_rom_spiflash_result_t esp_rom_spiflash_read_user_cmd(uint32_t *status, uint8_t cmd)
{
    volatile uint32_t *spi = (volatile uint32_t *)DR_REG_SPI1_BASE;
    uint32_t ctrl = spi[2];
    uint32_t user = spi[6];
    uint32_t user1 = spi[7];
    uint32_t user2 = spi[8];

    spi[2] = ctrl & 0x00200000u;
    spi[10] = 7u;

    if (rom_spiflash_legacy_data->dummy_len_plus[1] == 0) {
        spi[6] = 0x90000000u;
    } else {
        spi[6] = 0xB0000000u;
        spi[7] = rom_spiflash_legacy_data->dummy_len_plus[1] - 1u;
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

/* Sends one user command on SPI1 and waits for it. */
static inline __attribute__((always_inline)) void spi1_start_and_wait(void)
{
    REG_WRITE(SPI1_MEM_CMD_REG, SPI_MEM_USR);
    while (REG_READ(SPI1_MEM_CMD_REG) != 0) {
    }
}

uint16_t SPI_Common_Command(void *cmd)
{
    const spi_flash_status_op_t *op = (const spi_flash_status_op_t *)cmd;
    uint32_t flags = *(const uint8_t *)cmd; /* the bit-fields of op, read at once */
    int len = flags & 3;
    uint16_t checked_len = len;
    uint16_t read_len;
    uint16_t read_high_len;
    uint16_t write_len;
    int dummy_bits;

    if (flags & SPI_STATUS_OP_CHECK_ONLY) {
        int dummy_bytes = (flags >> 2) & 0xF;
        read_len = checked_len;
        read_high_len = 0;
        write_len = 0;
        dummy_bits = dummy_bytes * 8;
        if (checked_len == 3 || checked_len == 0) {
            return 1;
        }
    } else {
        uint8_t high = (flags >> 2) & 3;
        uint8_t write = (flags >> 4) & 3;
        uint16_t checked_high = high;
        uint16_t checked_write = write;

        if (checked_len == 0) {
            return 1;
        }
        if (checked_len == 3) {
            return 1;
        }
        dummy_bits = 0;
        if (checked_len == 2) {
            if (checked_high == 0 && checked_write == checked_len) {
                read_len = 2;
                read_high_len = 0;
                write_len = write;
            } else {
                return 1;
            }
        } else {
            if (checked_high <= 1 && checked_write == (checked_high ? 2 : 1)) {
                read_len = checked_len;
                read_high_len = high;
                write_len = (checked_high != 0) + 1;
            } else {
                return 1;
            }
        }
    }
    uint16_t ret = !(flags & SPI_STATUS_OP_QUIET);

    Wait_SPI_Idle(rom_spiflash_legacy_data);
    uint32_t ctrl = REG_READ(SPI1_MEM_CTRL_REG);
    uint32_t user = REG_READ(SPI1_MEM_USER_REG);
    uint32_t user1 = REG_READ(SPI1_MEM_USER1_REG);
    uint32_t user2 = REG_READ(SPI1_MEM_USER2_REG);
    REG_WRITE(SPI1_MEM_CTRL_REG, ctrl & SPI_MEM_WP_M);

    uint32_t mask = op->mask;
    if (mask == 0) {
        /* Nothing to read back: just send read_cmd */
        REG_WRITE(SPI1_MEM_USER_REG, SPI_MEM_USR_COMMAND);
        REG_WRITE(SPI1_MEM_USER2_REG, op->read_cmd | (7u << SPI_MEM_USR_COMMAND_BITLEN_S));
        spi1_start_and_wait();
    } else {
        REG_WRITE(SPI1_MEM_MISO_DLEN_REG, read_len * 8 - 1);
        if (dummy_bits == 0) {
            if (rom_spiflash_legacy_data->dummy_len_plus[1] == 0) {
                REG_WRITE(SPI1_MEM_USER_REG, SPI_MEM_USR_COMMAND | SPI_MEM_USR_MISO);
            } else {
                REG_WRITE(SPI1_MEM_USER_REG, SPI_MEM_USR_COMMAND | SPI_MEM_USR_MISO | SPI_MEM_USR_DUMMY);
                REG_WRITE(SPI1_MEM_USER1_REG, rom_spiflash_legacy_data->dummy_len_plus[1] - 1);
            }
        } else {
            REG_WRITE(SPI1_MEM_USER_REG, SPI_MEM_USR_COMMAND | SPI_MEM_USR_MISO | SPI_MEM_USR_DUMMY);
            REG_WRITE(SPI1_MEM_USER1_REG, dummy_bits + rom_spiflash_legacy_data->dummy_len_plus[1] - 1);
        }
        REG_WRITE(SPI1_MEM_USER2_REG, op->read_cmd | (7u << SPI_MEM_USR_COMMAND_BITLEN_S));
        REG_WRITE(SPI1_MEM_W0_REG, 0);
        spi1_start_and_wait();
        uint16_t status = REG_READ(SPI1_MEM_W0_REG);
        if (read_len == 1) {
            status &= 0xFF;
        }
        uint16_t high = 0;
        if (read_high_len != 0) {
            REG_WRITE(SPI1_MEM_USER_REG, SPI_MEM_USR_COMMAND | SPI_MEM_USR_MISO);
            REG_WRITE(SPI1_MEM_USER2_REG, op->read_high_cmd | (7u << SPI_MEM_USR_COMMAND_BITLEN_S));
            REG_WRITE(SPI1_MEM_W0_REG, 0);
            spi1_start_and_wait();
            high = REG_READ(SPI1_MEM_W0_REG) & 0xFF;
        }
        status |= high << 8;

        uint32_t value = op->value;
        if (flags & SPI_STATUS_OP_CHECK_ONLY) {
            if (value != status) {
                ret = mask;
            }
            if (flags & SPI_STATUS_OP_QUIET) {
                ret = 0;
            }
        } else if (((status ^ value) & mask) != 0) {
            REG_WRITE(SPI1_MEM_MOSI_DLEN_REG, write_len * 8 - 1);
            REG_WRITE(SPI1_MEM_USER_REG, SPI_MEM_USR_COMMAND | SPI_MEM_USR_MOSI);
            REG_WRITE(SPI1_MEM_USER2_REG, op->write_cmd | (7u << SPI_MEM_USR_COMMAND_BITLEN_S));
            REG_WRITE(SPI1_MEM_W0_REG, value);
            spi1_start_and_wait();
        }
    }

    REG_WRITE(SPI1_MEM_CTRL_REG, ctrl);
    REG_WRITE(SPI1_MEM_USER_REG, user);
    REG_WRITE(SPI1_MEM_USER1_REG, user1);
    REG_WRITE(SPI1_MEM_USER2_REG, user2);
    Wait_SPI_Idle(rom_spiflash_legacy_data);
    return ret;
}

esp_rom_spiflash_result_t Wait_SPI_Idle(void *flashchip)
{
    uint32_t status;
    while (REG_READ(DR_REG_SPI1_BASE) & 0xFu) {
    }
    return esp_rom_spiflash_read_status(flashchip, &status) != 0;
}

void esp_rom_spi_flash_update_id(void)
{
    if (rom_spiflash_legacy_data->dummy_len_plus[1] == 0) {
        REG_CLR_BIT(SPI1_MEM_USER_REG, SPI_MEM_USR_DUMMY);
    } else {
        REG_SET_BIT(SPI1_MEM_USER_REG, SPI_MEM_USR_DUMMY);
        REG_WRITE(SPI1_MEM_USER1_REG, rom_spiflash_legacy_data->dummy_len_plus[1] - 1);
    }
    REG_WRITE(SPI1_MEM_W0_REG, 0);
    REG_WRITE(SPI1_MEM_CMD_REG, SPI_MEM_FLASH_RDID);
    while (REG_READ(SPI1_MEM_CMD_REG) != 0) {
    }
    uint32_t raw = REG_READ(SPI1_MEM_W0_REG) & 0xffffff;
    rom_spiflash_legacy_data->chip.device_id = ((raw & 0xff) << 16) | (raw & 0xff00) | ((raw & 0xff0000) >> 16);
}

bool spi_flash_check_and_flush_cache(uint32_t addr, uint32_t size)
{
    uint32_t start = addr & -(0x10000 >> MMU_Get_Page_Mode());
    size = ((addr + size - 1u) - start + (0x10000 >> MMU_Get_Page_Mode())) & -(0x10000 >> MMU_Get_Page_Mode());
    bool flushed = false;

    for (uint32_t pos = start; pos < start + size; pos += 0x10000 >> MMU_Get_Page_Mode()) {
        uint32_t page = pos / (0x10000 >> MMU_Get_Page_Mode());
        uint32_t chip_pages = spi_flash_get_chip_size() / (0x10000 >> MMU_Get_Page_Mode());
        if (page >= chip_pages) {
            return false;
        }
        uint32_t vaddr = spi_flash_phys2cache(pos, 0u);
        if (vaddr != 0u) {
            Cache_Invalidate_Addr(vaddr, 0x10000 >> MMU_Get_Page_Mode());
            flushed = true;
        }
    }
    return flushed;
}

esp_rom_spiflash_result_t spi_flash_read_encrypted(uint32_t addr, void *out_buf, uint32_t len)
{
    int err = 0x104;

    if (addr + len <= rom_spiflash_legacy_data->chip.chip_size) {
        err = 0;
        if (len != 0u) {
            uint32_t aligned = addr & -(0x10000 >> MMU_Get_Page_Mode());
            int off = addr - aligned;
            const void *ptr;
            uint32_t handle;
            err = spi_flash_mmap(aligned, off + len, 0u, &ptr, &handle);
            if (err == 0) {
                memcpy(out_buf, (const uint8_t *)ptr + off, len);
                spi_flash_munmap(handle);
            }
        }
    }
    return err;
}

void spi_common_set_flash_cs_timing(void)
{
    volatile uint32_t *spi0 = (volatile uint32_t *)DR_REG_SPI0_BASE;
    spi0[6] |= 0xC0u;
    spi0[4] = (spi0[4] & ~0x3E0u) | 0x40u;
    spi0[4] = (spi0[4] & ~0x1Fu) | 1u;

    volatile uint32_t *spi1 = (volatile uint32_t *)DR_REG_SPI1_BASE;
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

esp_rom_spiflash_result_t _SPI_write_enable(void *flashchip)
{
    uint32_t status = 0u;
    volatile uint32_t *spi = (volatile uint32_t *)DR_REG_SPI1_BASE;
    Wait_SPI_Idle(flashchip);
    while ((status & 2u) == 0u) {
        spi[0] = 0x40000000u;
        rom_spi_flash_cb_t *cb;
        while (cb = rom_spiflash_legacy_funcs, spi[0] != 0u) {
            if (cb->check_sus_cb) {
                cb->check_sus_cb();
            }
        }
        esp_rom_spiflash_read_status(flashchip, &status);
    }
    return 0;
}

esp_rom_spiflash_result_t Enable_QMode(void *flashchip)
{
    uint32_t status_hi;
    if (esp_rom_spiflash_read_statushigh(flashchip, &status_hi) != 0) {
        return 1;
    }
    if ((status_hi & 0x200u) != 0u) {
        return 0;
    }
    REG_SET_BIT(SPI1_MEM_CTRL_REG, 0x00400000u);
    if (SPI_write_enable(flashchip) != 0) {
        return 1;
    }
    uint32_t status;
    esp_rom_spiflash_read_status(flashchip, &status);
    return esp_rom_spiflash_write_status(flashchip, status | 0x200u) != 0;
}

esp_rom_spiflash_result_t Disable_QMode(void *flashchip)
{
    uint32_t status_hi;
    if (esp_rom_spiflash_read_statushigh(flashchip, &status_hi) != 0) {
        return 1;
    }
    uint32_t qe = status_hi & 0x200u;

    if (!qe) {
        return qe;
    }
    REG_SET_BIT(SPI1_MEM_CTRL_REG, 0x00400000u);
    if (SPI_write_enable(flashchip) != 0) {
        return 1;
    }
    uint32_t status;
    esp_rom_spiflash_read_status(flashchip, &status);
    return esp_rom_spiflash_write_status(flashchip, status & 0xFFu) != 0;
}

esp_rom_spiflash_result_t esp_rom_spiflash_write_status(void *flashchip, uint32_t status_value)
{
    Wait_SPI_Idle(flashchip);
    REG_WRITE(SPI1_MEM_RD_STATUS_REG, (REG_READ(SPI1_MEM_RD_STATUS_REG) & 0xFFFF0000u) | (status_value & 0xFFFFu));
    REG_WRITE(SPI1_MEM_CMD_REG, 1u << 26);
    rom_spi_flash_cb_t *cb;
    while (cb = rom_spiflash_legacy_funcs, REG_READ(SPI1_MEM_CMD_REG) != 0u) {
        if (cb->check_sus_cb) {
            cb->check_sus_cb();
        }
    }
    Wait_SPI_Idle(flashchip);
    return 0;
}

esp_rom_spiflash_result_t _esp_rom_spiflash_unlock(void)
{
    uint32_t status;
    if (esp_rom_spiflash_read_statushigh(rom_spiflash_legacy_data, &status) != 0) {
        return 1;
    }
    status &= 0x200u;
    if (SPI_write_enable(rom_spiflash_legacy_data) != 0) {
        return 1;
    }
    REG_SET_BIT(SPI1_MEM_CTRL_REG, 1u << 22);
    return esp_rom_spiflash_write_status(rom_spiflash_legacy_data, status) != 0;
}

esp_rom_spiflash_result_t _esp_rom_spiflash_erase_block(uint32_t block_num)
{
    REG_WRITE(SPI1_MEM_USER_REG, REG_READ(SPI1_MEM_USER_REG) & 0xDFFFFFFFu);
    esp_rom_spi_set_address_bit_len(1u, rom_spiflash_legacy_funcs->be_addr_bit_len);
    if (block_num >= rom_spiflash_legacy_data->chip.chip_size / rom_spiflash_legacy_data->chip.block_size) {
        return 1;
    }
    if (SPI_write_enable(rom_spiflash_legacy_data) != 0) {
        return 1;
    }
    return SPI_block_erase(&rom_spiflash_legacy_data->chip, block_num * rom_spiflash_legacy_data->chip.block_size) != 0;
}

esp_rom_spiflash_result_t _esp_rom_spiflash_erase_sector(uint32_t sector_num)
{
    REG_WRITE(SPI1_MEM_USER_REG, REG_READ(SPI1_MEM_USER_REG) & 0xDFFFFFFFu);
    esp_rom_spi_set_address_bit_len(1u, rom_spiflash_legacy_funcs->se_addr_bit_len);
    if (sector_num >= rom_spiflash_legacy_data->chip.chip_size / rom_spiflash_legacy_data->chip.sector_size) {
        return 1;
    }
    if (SPI_write_enable(rom_spiflash_legacy_data) != 0) {
        return 1;
    }
    return SPI_sector_erase(&rom_spiflash_legacy_data->chip, sector_num * rom_spiflash_legacy_data->chip.sector_size) != 0;
}

esp_rom_spiflash_result_t SPIMasterReadModeCnfig(uint32_t mode)
{
    void *chip = rom_spiflash_legacy_data;
    Wait_SPI_Idle(chip);
    REG_CLR_BIT(SPI1_MEM_CTRL_REG, 0x01906100u);
    REG_CLR_BIT(SPI0_MEM_CTRL_REG, 0x01906100u);
    uint32_t bits;
    switch (mode) {
    case 0u:
        bits = 0x00100000u;
        break;
    case 1u:
        bits = 0x01000000u;
        break;
    case 2u:
        bits = 0x00004000u;
        break;
    case 3u:
        bits = 0x00002000u;
        break;
    case 4u:
        bits = 0x00000000u;
        break;
    case 5u:
        bits = 0x00000000u;
        break;
    default:
        bits = 0u;
        break;
    }
    REG_SET_BIT(SPI1_MEM_CTRL_REG, bits);
    REG_SET_BIT(SPI0_MEM_CTRL_REG, bits);
    spi_cache_mode_switch(bits);
    return 0;
}

esp_rom_spiflash_result_t esp_rom_spiflash_read_status(void *flashchip, uint32_t *status)
{
    uint32_t s = 1u;
    const uint8_t *chip_bytes = (const uint8_t *)rom_spiflash_legacy_data;
    if (chip_bytes[25] == 0u) {
        REG_WRITE(SPI1_MEM_USER_REG, REG_READ(SPI1_MEM_USER_REG) & 0xDFFFFFFFu);
        while ((s & 1u) != 0u) {
            REG_WRITE(SPI1_MEM_RD_STATUS_REG, REG_READ(SPI1_MEM_RD_STATUS_REG) & 0xFFFF0000u);
            REG_WRITE(SPI1_MEM_CMD_REG, 0x08000000u);
            while (REG_READ(SPI1_MEM_CMD_REG) != 0u) {
            }
            s = ((const rom_spiflash_chip_t *)flashchip)->status_mask & REG_READ(SPI1_MEM_RD_STATUS_REG);
        }
    } else {
        do {
            esp_rom_spiflash_read_user_cmd(&s, 5u);
        } while ((s & 1u) != 0u);
    }
    *status = s;
    return 0;
}

esp_rom_spiflash_result_t esp_rom_spiflash_config_readmode(uint32_t mode, int disable_qmode)
{
    REG_CLR_BIT(SPI1_MEM_CTRL_REG, 0x01906100u);
    REG_CLR_BIT(SPI0_MEM_CTRL_REG, 0x01906100u);
    uint32_t bits;
    switch (mode) {
    case 0u:
        bits = 0x00100000u;
        break;
    case 1u:
        bits = 0x01000000u;
        break;
    case 2u:
        bits = 0x00004000u;
        break;
    case 3u:
        bits = 0x00002000u;
        break;
    case 4u:
        bits = 0x00000000u;
        break;
    case 5u:
        bits = 0x00000000u;
        break;
    default:
        bits = 0u;
        break;
    }
    if (mode <= 1u) {
        Enable_QMode(rom_spiflash_legacy_data);
    } else if (disable_qmode != 0) {
        Disable_QMode(rom_spiflash_legacy_data);
    }
    REG_SET_BIT(SPI1_MEM_CTRL_REG, bits);
    REG_SET_BIT(SPI0_MEM_CTRL_REG, bits);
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
    REG_CLR_BIT(IO_MUX_PIN_REG(19u), 0x7000u);
    gpio_pad_unhold(19u);
    gpio_pad_pullup(16u);
    REG_CLR_BIT(IO_MUX_PIN_REG(16u), 0x7000u);
    gpio_pad_unhold(16u);
    gpio_pad_input_enable(16u);
    gpio_pad_pullup(20u);
    REG_CLR_BIT(IO_MUX_PIN_REG(20u), 0x7000u);
    gpio_pad_unhold(20u);
    gpio_pad_input_enable(20u);
    gpio_pad_pullup(18u);
    gpio_pad_unhold(18u);
    gpio_pad_pullup(17u);
    gpio_pad_unhold(17u);
    gpio_pad_pullup(15u);
    REG_CLR_BIT(IO_MUX_PIN_REG(15u), 0x7000u);
    gpio_pad_unhold(15u);
}

void spi_cache_mode_switch(uint32_t mode_bits)
{
    REG_WRITE(SPI0_MEM_RD_STATUS_REG, REG_READ(SPI0_MEM_RD_STATUS_REG) & 0xFF00FFFFu);
    const rom_spiflash_legacy_data_t *data = rom_spiflash_legacy_data;
    uint32_t dummy_len;
    int mode_len = 0;
    if ((mode_bits & 0x01002000u) == 0x01002000u) {
        REG_CLR_BIT(SPI0_MEM_USER_REG, 0x08000000u);
        REG_SET_BIT(SPI0_MEM_USER_REG, 0x70000000u);
        REG_WRITE(SPI0_MEM_USER2_REG, (REG_READ(SPI0_MEM_USER2_REG) & 0xFFFF0000u) | 0xEBu);
        mode_len = 8u;
        dummy_len = (uint32_t)data->dummy_len_plus[0] + 4u;
    } else if ((mode_bits & 0x2000u) != 0u) {
        REG_CLR_BIT(SPI0_MEM_USER_REG, 0x08000000u);
        REG_SET_BIT(SPI0_MEM_USER_REG, 0x70000000u);
        REG_WRITE(SPI0_MEM_USER1_REG, (REG_READ(SPI0_MEM_USER1_REG) & 0x03FFFFFFu) | 0x5C000000u);
        if ((mode_bits & 0x00100000u) != 0u) {
            REG_WRITE(SPI0_MEM_USER2_REG, (REG_READ(SPI0_MEM_USER2_REG) & 0xFFFF0000u) | 0x6Bu);
            dummy_len = (uint32_t)data->dummy_len_plus[0] + 8u;
        } else if ((mode_bits & 0x00800000u) != 0u) {
            REG_WRITE(SPI0_MEM_USER2_REG, (REG_READ(SPI0_MEM_USER2_REG) & 0xFFFF0000u) | 0xBBu);
            mode_len = 4u;
            dummy_len = (uint32_t)data->dummy_len_plus[0] + 2u;
        } else if ((mode_bits & 0x4000u) != 0u) {
            REG_WRITE(SPI0_MEM_USER2_REG, (REG_READ(SPI0_MEM_USER2_REG) & 0xFFFF0000u) | 0x3Bu);
            dummy_len = (uint32_t)data->dummy_len_plus[0] + 8u;
        } else {
            REG_WRITE(SPI0_MEM_USER2_REG, (REG_READ(SPI0_MEM_USER2_REG) & 0xFFFF0000u) | 0x0Bu);
            dummy_len = (uint32_t)data->dummy_len_plus[0] + 8u;
        }
    } else {
        REG_CLR_BIT(SPI0_MEM_USER_REG, 0x08000000u);
        REG_SET_BIT(SPI0_MEM_USER_REG, 0x50000000u);
        REG_WRITE(SPI0_MEM_USER2_REG, (REG_READ(SPI0_MEM_USER2_REG) & 0xFFFF0000u) | 0x03u);
        dummy_len = data->dummy_len_plus[0];
    }
    esp_rom_spi_set_rd_cmd_bit_len(0, 24, mode_len, dummy_len);
}

void SPI_init(uint32_t mode, uint32_t freqdiv)
{
    REG_CLR_BIT(PCR_MSPI_CLK_CONF_REG, 0xFFu);
    REG_SET_BIT(SPI0_MEM_CACHE_FCTRL_REG, 0x80000000u);
    while ((int32_t)REG_READ(SPI0_MEM_AXI_ERR_ADDR_REG) >= 0) {
    }
    REG_SET_BIT(PCR_MSPI_CONF_REG, 1u);
    REG_SET_BIT(PCR_MSPI_CONF_REG, 2u);
    REG_CLR_BIT(PCR_MSPI_CONF_REG, 2u);
    while ((REG_READ(PCR_MSPI_CONF_REG) & 0x20u) == 0u) {
    }
    REG_CLR_BIT(SPI1_MEM_MISC_REG, 1u);
    REG_CLR_BIT(SPI0_MEM_MISC_REG, 1u);
    REG_SET_BIT(SPI0_MEM_MISC_REG, 2u);
    spi_common_set_dummy_output(mode);
    spi_common_set_flash_cs_timing();
    uint32_t mode_bits = spi_read_mode_bits(mode);
    spi_dummy_len_fix(0u, freqdiv);
    spi_dummy_len_fix(1u, freqdiv);
    if (freqdiv <= 1u) {
        REG_WRITE(SPI1_MEM_CLOCK_REG, 0x80000000u);
        REG_WRITE(SPI0_MEM_CLOCK_REG, 0x80000000u);
    } else {
        uint32_t div = (((freqdiv >> 1) - 1u) << 8) | ((freqdiv - 1u) << 16) | (freqdiv - 1u);
        REG_WRITE(SPI1_MEM_CLOCK_REG, div);
        REG_WRITE(SPI0_MEM_CLOCK_REG, div);
    }
    REG_WRITE(SPI1_MEM_CTRL_REG, mode_bits | 0x208000u);
    REG_WRITE(SPI0_MEM_CTRL_REG, mode_bits | 0x200000u);
    REG_WRITE(SPI0_MEM_MISO_DLEN_REG, (REG_READ(SPI0_MEM_MISO_DLEN_REG) & 0xFFFFFC00u) | 0xFFu);
    REG_WRITE(SPI0_MEM_MOSI_DLEN_REG, (REG_READ(SPI0_MEM_MOSI_DLEN_REG) & 0xFFFFFC00u) | 0xFFu);
    REG_WRITE(SPI0_MEM_USER2_REG, (REG_READ(SPI0_MEM_USER2_REG) & 0x0FFFFFFFu) | 0x70000000u);
    REG_SET_BIT(SPI0_MEM_CACHE_FCTRL_REG, 1u);
    REG_CLR_BIT(SPI0_MEM_CACHE_FCTRL_REG, 0x80000000u);
    spi_cache_mode_switch(mode_bits);
    REG_SET_BIT(SPI0_MEM_CACHE_FCTRL_REG, 4u);
}

esp_rom_spiflash_result_t SPI_read_data(const rom_spiflash_chip_t *chip, uint32_t addr, uint32_t *dst, int32_t len)
{
    if (addr + len > chip->chip_size) {
        return 1;
    }
    const uint32_t *cb = (const uint32_t *)rom_spiflash_legacy_funcs;
    while (len > 0) {
        if (len >= cb[1]) {
            REG_WRITE(SPI1_MEM_MISO_DLEN_REG, (cb[1] << 3) - 1);
            REG_WRITE(SPI1_MEM_ADDR_REG, addr);
            REG_WRITE(SPI1_MEM_CMD_REG, 0x40000u);
            while (REG_READ(SPI1_MEM_CMD_REG) != 0u) {
            }
            for (uint8_t i = 0u; i < (cb[1] >> 2); i++) {
                *dst++ = REG_READ(SPI1_MEM_W0_REG + i * 4u);
            }
            len -= cb[1];
            addr += cb[1];
        } else {
            REG_WRITE(SPI1_MEM_ADDR_REG, addr);
            REG_WRITE(SPI1_MEM_MISO_DLEN_REG, (cb[1] << 3) - 1);
            REG_WRITE(SPI1_MEM_CMD_REG, 0x40000u);
            while (REG_READ(SPI1_MEM_CMD_REG) != 0u) {
            }
            uint8_t words = (0 == (len & 3)) ? (len >> 2) : (len >> 2) + 1;
            for (uint8_t i = 0u; i < words; i++) {
                dst[i] = REG_READ(SPI1_MEM_W0_REG + i * 4u);
            }
            len = 0;
        }
    }
    return 0;
}

void SetSpiDrvs(uint32_t wp_pin, uint32_t pin_cfg, const uint8_t *drv_cfg)
{
    uint8_t clk_drv = drv_cfg[0] & 0xF;
    uint8_t q_drv = drv_cfg[0] >> 4;
    uint8_t d_drv = drv_cfg[1] & 0xF;
    uint8_t cs0_drv = drv_cfg[1] >> 4;
    uint8_t hd_drv = drv_cfg[2] & 0xF;
    uint8_t wp_drv = drv_cfg[2] >> 4;
    uint32_t clk_pin;
    uint32_t q_pin;
    uint32_t d_pin;
    uint32_t cs0_pin;
    uint32_t hd_pin;
    uint32_t wp_gpio;

    if (drv_cfg[0] != 0 || drv_cfg[1] != 0 || drv_cfg[2] != 0) {
        ets_printf("clk_drv:0x%02x,q_drv:0x%02x,d_drv:0x%02x,cs0_drv:0x%02x,hd_drv:0x%02x,wp_drv:0x%02x\n",
                   clk_drv, q_drv, d_drv, cs0_drv, hd_drv, wp_drv);
    }
    if (pin_cfg == 0) {
        clk_pin = 19;
        q_pin = 16;
        d_pin = 20;
        cs0_pin = 15;
        hd_pin = 18;
        wp_gpio = 17;
    } else {
        clk_pin = pin_cfg & 0x3F;
        q_pin = (pin_cfg >> 6) & 0x3F;
        d_pin = (pin_cfg >> 12) & 0x3F;
        cs0_pin = (pin_cfg >> 18) & 0x3F;
        hd_pin = (pin_cfg >> 24) & 0x3F;
        wp_gpio = wp_pin;
    }
    if ((clk_drv & 8) != 0) {
        gpio_pad_set_drv(clk_pin, clk_drv & 3);
    }
    if ((q_drv & 8) != 0) {
        gpio_pad_set_drv(q_pin, q_drv & 3);
    }
    if ((d_drv & 8) != 0) {
        gpio_pad_set_drv(d_pin, d_drv & 3);
    }
    if ((cs0_drv & 8) != 0) {
        gpio_pad_set_drv(cs0_pin, cs0_drv & 3);
    }
    if (hd_pin <= 46 && (hd_drv & 8) != 0) {
        gpio_pad_set_drv(hd_pin, hd_drv & 3);
    }
    if (wp_gpio <= 46 && (wp_drv & 8) != 0) {
        gpio_pad_set_drv(wp_gpio, wp_drv & 3);
    }
}

esp_rom_spiflash_result_t _SPIEraseArea(uint32_t start_addr, uint32_t len)
{
    int32_t total_sector_num;
    int32_t head_sector_num;
    uint32_t sector_no;
    uint32_t sector_num_per_block;

    if ((start_addr + len) > rom_spiflash_legacy_data->chip.chip_size) {
        return 1;
    }
    if (0 != (start_addr % rom_spiflash_legacy_data->chip.sector_size)) {
        return 1;
    }
    if (0 != esp_rom_spiflash_unlock()) {
        return 1;
    }
    sector_no = start_addr / rom_spiflash_legacy_data->chip.sector_size;
    sector_num_per_block = rom_spiflash_legacy_data->chip.block_size / rom_spiflash_legacy_data->chip.sector_size;
    total_sector_num = (0 == (len % rom_spiflash_legacy_data->chip.sector_size)) ? len / rom_spiflash_legacy_data->chip.sector_size :
                       1 + (len / rom_spiflash_legacy_data->chip.sector_size);
    head_sector_num = sector_num_per_block - (sector_no % sector_num_per_block);
    head_sector_num = (head_sector_num >= total_sector_num) ? total_sector_num : head_sector_num;
    total_sector_num -= head_sector_num;
    while (0 != head_sector_num) {
        if (0 != esp_rom_spiflash_erase_sector(sector_no)) {
            return 1;
        }
        sector_no++;
        head_sector_num--;
    }
    while (total_sector_num > sector_num_per_block) {
        if (0 != esp_rom_spiflash_erase_block(sector_no / sector_num_per_block)) {
            return 1;
        }
        sector_no += sector_num_per_block;
        total_sector_num -= sector_num_per_block;
    }
    while (0 < total_sector_num) {
        if (0 != esp_rom_spiflash_erase_sector(sector_no)) {
            return 1;
        }
        sector_no++;
        total_sector_num--;
    }
    return 0;
}

esp_rom_spiflash_result_t _esp_rom_spiflash_write(uint32_t dst_addr, const uint32_t *src, int32_t len)
{
    REG_CLR_BIT(SPI1_MEM_USER_REG, 0x20000000u);
    esp_rom_spi_set_address_bit_len(1u, rom_spiflash_legacy_funcs->pp_addr_bit_len);
    uint32_t ctrl_saved = REG_READ(SPI1_MEM_CTRL_REG);
    REG_CLR_BIT(SPI1_MEM_CTRL_REG, 0x01904000u);
    int ret = 0;
    if ((dst_addr + len) > rom_spiflash_legacy_data->chip.chip_size) {
        ret = 1;
    } else {
        uint32_t page_size = rom_spiflash_legacy_data->chip.page_size;
        uint32_t first_len = page_size - (dst_addr % page_size);
        uint32_t ulen = (uint32_t)len;
        if (ulen < first_len) {
            ret = SPI_page_program(&rom_spiflash_legacy_data->chip, dst_addr, src, ulen) != 0;
        } else {
            if (SPI_page_program(&rom_spiflash_legacy_data->chip, dst_addr, src, first_len) != 0) {
                ret = 1;
            } else {
                uint32_t full_pages = ((dst_addr % page_size) - page_size + ulen) / page_size;
                uint32_t off = first_len;
                for (uint8_t i = 0u; i < full_pages; i++) {
                    if (SPI_page_program(&rom_spiflash_legacy_data->chip, dst_addr + off,
                                         src + (off >> 2), page_size) != 0) {
                        ret = 1;
                        goto done;
                    }
                    off += page_size;
                }
                ret = SPI_page_program(&rom_spiflash_legacy_data->chip, dst_addr + off,
                                       src + (off >> 2), ulen - off) != 0;
            }
        }
    }
done:
    REG_WRITE(SPI1_MEM_CTRL_REG, ctrl_saved);
    return ret;
}

esp_rom_spiflash_result_t _esp_rom_spiflash_read(uint32_t src_addr, uint32_t *dest, int32_t len)
{
    Wait_SPI_Idle(rom_spiflash_legacy_data);
    uint32_t ctrl = REG_READ(SPI1_MEM_CTRL_REG);
    REG_CLR_BIT(SPI1_MEM_USER_REG, SPI_MEM_USR_MOSI);
    REG_SET_BIT(SPI1_MEM_USER_REG, SPI_MEM_USR_MISO);
    REG_WRITE(SPI1_MEM_USER2_REG, (REG_READ(SPI1_MEM_USER2_REG) & 0x0FFFFFFFu) | 0x70000000u);
    REG_WRITE(SPI1_MEM_RD_STATUS_REG, REG_READ(SPI1_MEM_RD_STATUS_REG) & 0xFF00FFFFu);
    if ((ctrl & 0x01002000u) == 0x01002000u) {
        REG_WRITE(SPI1_MEM_USER2_REG, (REG_READ(SPI1_MEM_USER2_REG) & 0xFFFF0000u) | 0xEBu);
        esp_rom_spi_set_rd_cmd_bit_len(1, rom_spiflash_legacy_funcs->rd_addr_bit_len, 8,
                                       rom_spiflash_legacy_data->dummy_len_plus[1] + 4);
    } else if ((ctrl & 0x2000u) != 0u) {
        if ((ctrl & 0x800000u) != 0u) {
            REG_WRITE(SPI1_MEM_USER2_REG, (REG_READ(SPI1_MEM_USER2_REG) & 0xFFFF0000u) | 0xBBu);
            esp_rom_spi_set_rd_cmd_bit_len(1, rom_spiflash_legacy_funcs->rd_addr_bit_len, 4,
                                           rom_spiflash_legacy_data->dummy_len_plus[1] + 2);
        } else {
            if ((ctrl & 0x100000u) != 0u) {
                REG_WRITE(SPI1_MEM_USER2_REG, (REG_READ(SPI1_MEM_USER2_REG) & 0xFFFF0000u) | 0x6Bu);
            } else if ((ctrl & 0x4000u) != 0u) {
                REG_WRITE(SPI1_MEM_USER2_REG, (REG_READ(SPI1_MEM_USER2_REG) & 0xFFFF0000u) | 0x3Bu);
            } else {
                REG_WRITE(SPI1_MEM_USER2_REG, (REG_READ(SPI1_MEM_USER2_REG) & 0xFFFF0000u) | 0x0Bu);
            }
            esp_rom_spi_set_rd_cmd_bit_len(1, rom_spiflash_legacy_funcs->rd_addr_bit_len, 0,
                                           rom_spiflash_legacy_data->dummy_len_plus[1] + 8);
        }
    } else {
        REG_WRITE(SPI1_MEM_USER2_REG, (REG_READ(SPI1_MEM_USER2_REG) & 0xFFFF0000u) | 0x03u);
        esp_rom_spi_set_rd_cmd_bit_len(1, rom_spiflash_legacy_funcs->rd_addr_bit_len, 0,
                                       rom_spiflash_legacy_data->dummy_len_plus[1]);
    }
    return SPI_read_data(&rom_spiflash_legacy_data->chip, src_addr, dest, len) != 0;
}

void esp_rom_spi_flash_auto_sus_res(uint32_t enable)
{
    volatile uint32_t *spi0 = (volatile uint32_t *)DR_REG_SPI1_BASE;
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

void spi_flash_attach(uint32_t ishspi, int legacy)
{
    spi_flash_boot_attach(ishspi, (uint32_t)legacy, 1u);
}
