/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fno-guess-branch-probability */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"

#define ESP_OK                      0
#define ESP_ERR_FLASH_BASE          0x10010u
#define ESP_ERR_TIMEOUT             0x107
#define ESP_ERR_NOT_SUPPORTED       0x106
#define ESP_ERR_NOT_FOUND           0x105
#define ESP_ERR_INVALID_RESPONSE    0x108
#define ESP_ERR_FLASH_OP_FAIL       0x6003u

#define G_ROM_SPIFLASH_CHIP_ADDR    0x4084FFE0u
#define G_SPI_FLASH_ENCRYPT_DRV     0x4084FFDCu
#define G_SPI_FLASH_DEFAULT_CHIP    0x4084FFE8u

typedef struct esp_flash_chip_t esp_flash_chip_t;

typedef struct {
    uint8_t flags;
    uint8_t mosi_len;
    uint8_t miso_len;
    uint8_t address_bitlen;
    uint32_t address;
    const uint8_t *mosi_data;
    uint8_t *miso_data;
    uint32_t mosi_data_val;
    uint16_t command;
    uint8_t dummy_bitlen;
} spi_flash_trans_t;

typedef struct {
    uint32_t idle_timeout;
    uint32_t chip_erase_timeout;
    uint32_t block_erase_timeout;
    uint32_t sector_erase_timeout;
    uint32_t page_program_timeout;
} flash_chip_op_timeout_t;

typedef struct {
    uint8_t pad[12];
    void (*delay_us)(void *arg, uint32_t us);
    void *pad2[2];
    int (*check_yield)(void *arg, uint32_t chip_status, uint32_t *out_request);
    int (*yield)(void *arg, uint32_t *out_status);
} spi_flash_os_func_t;

typedef struct {
    void *pad0;
    int (*common_command)(void *host, spi_flash_trans_t *trans);
    void *pad2;
    void (*erase_chip)(void *host);
    void (*erase_sector)(void *host, uint32_t start_address);
    void (*erase_block)(void *host, uint32_t start_address);
    int (*read_reg)(void *host, uint32_t *out_val);
    void (*set_write_protect)(void *host, bool wp);
    void (*program_page)(void *host, const void *buffer, uint32_t address, uint32_t length);
    void *pad9;
    uint32_t (*write_data_slicer)(void *host, uint32_t address, uint32_t len, uint32_t *align_address,
                                  uint32_t page_size);
    int (*read)(void *host, void *buffer, uint32_t address, uint32_t read_len);
    void *pad12;
    uint32_t (*read_data_slicer)(void *host, uint32_t address, uint32_t len, uint32_t *align_address,
                                 uint32_t page_size);
    int (*host_status)(void *host);
    int (*configure_host_io_mode)(void *host, uint32_t cmd, uint32_t addr_bitlen, uint32_t dummy_bitlen,
                                  uint32_t io_mode);
    void *pad16[5];
    int (*suspend_cmd_conf)(void *host, const void *conf);
} spi_flash_host_driver_t;

typedef struct {
    const spi_flash_host_driver_t *driver;
} spi_flash_host_inst_t;

typedef struct {
    const char *name;
    const flash_chip_op_timeout_t *timeout;
    void *pad2[8];
    int (*get_chip_write_protect)(esp_flash_chip_t *chip, bool *out_write_protect);
    int (*set_chip_write_protect)(esp_flash_chip_t *chip, bool write_protect);
    void *pad12[5];
    int (*write_encrypted)(esp_flash_chip_t *chip, const void *buffer, uint32_t address, uint32_t length);
    int (*page_program)(esp_flash_chip_t *chip, const void *buffer, uint32_t address, uint32_t length);
    uint32_t page_size;
    void *pad20;
    int (*wait_idle)(esp_flash_chip_t *chip, uint32_t timeout_ms);
    void *pad22[3];
    int (*read_reg)(esp_flash_chip_t *chip, uint32_t reg_idx, uint32_t *out_val);
} spi_flash_chip_driver_t;

struct esp_flash_chip_t {
    spi_flash_host_inst_t *host;
    const spi_flash_chip_driver_t *chip_drv;
    const spi_flash_os_func_t *os_func;
    void *os_func_data;
    uint32_t read_mode;
    uint32_t size;
    union {
        uint32_t chip_id;
        struct {
            uint16_t chip_id_lo;
            uint16_t mfg_id;
        };
    };
    uint32_t busy;
};

typedef struct {
    void (*start)(void);
    void (*end)(void);
    void (*data)(uint32_t addr, const void *buf, uint32_t len);
    void (*enable)(void);
    void (*disable)(void);
    int (*check)(uint32_t addr, uint32_t len);
} spi_flash_enc_funcs_t;

/* Defined by the ROM linker script. */
#include "spi_flash_rom_vars.h"

typedef struct {
    uint8_t dummy_len_plus[6];
    uint8_t page_size_shift;
} rom_spiflash_dummy_t;

int spi_flash_chip_gd_set_io_mode(esp_flash_chip_t *chip)
{
    uint32_t id = chip->chip_id;
    if ((id & 0xFF00u) == 0x6000u || (id & 0xFFu) <= 0x15u) {
        return spi_flash_common_set_io_mode(chip,
                                            (void *)spi_flash_common_write_status_16b_wrsr,
                                            (void *)spi_flash_common_read_status_16b_rdsr_rdsr2,
                                            0x200u);
    }
    return spi_flash_common_set_io_mode(chip,
                                            (void *)spi_flash_common_write_status_8b_wrsr2,
                                            (void *)spi_flash_common_read_status_8b_rdsr2,
                                            2u);
}

// covered: 0x4000EE18 spi_flash_common_write_qe_sr.isra.2 as spi_flash_common_write_qe_sr
__attribute__((noinline)) int spi_flash_common_write_qe_sr(void *host_ptr, uint8_t cmd, uint32_t bits, uint32_t status)
{
    spi_flash_host_inst_t *host = (spi_flash_host_inst_t *)host_ptr;
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.mosi_data = (const uint8_t *)&status;
    t.mosi_len = bits >> 3;
    t.command = cmd;
    return host->driver->common_command(host, &t);
}

// covered: 0x4000EE62 spi_flash_common_read_qe_sr.isra.1.constprop.3 as spi_flash_common_read_qe_sr
__attribute__((noinline)) int spi_flash_common_read_qe_sr(void *host_ptr, uint8_t cmd, uint32_t *out_status)
{
    spi_flash_host_inst_t *host = (spi_flash_host_inst_t *)host_ptr;
    uint32_t status = 0;
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.miso_len = 1;
    t.miso_data = (uint8_t *)&status;
    t.command = cmd;
    int err = host->driver->common_command(host, &t);
    *out_status = status;
    return err;
}

int spi_flash_chip_generic_reset(esp_flash_chip_t *chip)
{
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.command = 0x66u;
    int err = chip->host->driver->common_command(chip->host, &t);
    if (err != 0) {
        return err;
    }
    memset(&t, 0, sizeof(t));
    t.command = 0x99u;
    err = chip->host->driver->common_command(chip->host, &t);
    if (err != 0) {
        return err;
    }
    return chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->idle_timeout);
}

int spi_flash_chip_generic_erase_chip(esp_flash_chip_t *chip)
{
    int err = chip->chip_drv->set_chip_write_protect(chip, false);
    if (err == ESP_OK) {
        err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->idle_timeout);
    }
    if (err != ESP_OK && err != ESP_ERR_NOT_SUPPORTED) {
        return err;
    }
    chip->host->driver->erase_chip(chip->host);
    chip->busy |= 1u;
    err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->chip_erase_timeout);
    if (err == ESP_ERR_NOT_SUPPORTED) {
        err = chip->chip_drv->set_chip_write_protect(chip, true);
    }
    return err;
}

int spi_flash_chip_generic_erase_sector(esp_flash_chip_t *chip, uint32_t start_address)
{
    int err = chip->chip_drv->set_chip_write_protect(chip, false);
    if (err == ESP_OK) {
        err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->idle_timeout);
    }
    if (err != ESP_OK && err != ESP_ERR_NOT_SUPPORTED) {
        return err;
    }
    chip->host->driver->erase_sector(chip->host, start_address);
    chip->busy |= 1u;
    err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->sector_erase_timeout);
    if (err == ESP_ERR_NOT_SUPPORTED) {
        err = chip->chip_drv->set_chip_write_protect(chip, true);
    }
    return err;
}

int spi_flash_chip_generic_erase_block(esp_flash_chip_t *chip, uint32_t start_address)
{
    int err = chip->chip_drv->set_chip_write_protect(chip, false);
    if (err == ESP_OK) {
        err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->idle_timeout);
    }
    if (err != ESP_OK && err != ESP_ERR_NOT_SUPPORTED) {
        return err;
    }
    chip->host->driver->erase_block(chip->host, start_address);
    chip->busy |= 1u;
    err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->block_erase_timeout);
    if (err == ESP_ERR_NOT_SUPPORTED) {
        err = chip->chip_drv->set_chip_write_protect(chip, true);
    }
    return err;
}

int spi_flash_chip_generic_page_program(esp_flash_chip_t *chip, const void *buffer, uint32_t address, uint32_t length)
{
    int err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->idle_timeout);
    if (err != ESP_OK && err != ESP_ERR_NOT_SUPPORTED) {
        return err;
    }
    chip->host->driver->program_page(chip->host, buffer, address, length);
    chip->busy |= 1u;
    err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->page_program_timeout);
    if (err == ESP_ERR_NOT_SUPPORTED) {
        err = chip->chip_drv->set_chip_write_protect(chip, true);
    }
    return err;
}

int spi_flash_chip_generic_write(esp_flash_chip_t *chip, const void *buffer, uint32_t address, uint32_t length)
{
    uint32_t page_size = chip->chip_drv->page_size;
    const uint8_t *src = (const uint8_t *)buffer;
    int err = ESP_OK;

    while (err == ESP_OK && length != 0u) {
        uint8_t buf[64];
        memset(buf, 0xFF, sizeof(buf));
        uint32_t align_addr;
        uint32_t slice = chip->host->driver->write_data_slicer(chip->host, address, length, &align_addr, page_size);
        uint32_t end = address + length;
        if (align_addr + slice < end) {
            end = align_addr + slice;
        }
        uint32_t chunk = end - address;
        memcpy(buf + (address - align_addr), src, chunk);
        err = chip->chip_drv->set_chip_write_protect(chip, false);
        if (err != ESP_OK) {
            break;
        }
        err = chip->chip_drv->page_program(chip, buf, align_addr, slice);
        length -= chunk;
        src += chunk;
        address = align_addr + slice;
    }
    return err;
}

int spi_flash_chip_generic_write_encrypted(esp_flash_chip_t *chip, const void *buffer, uint32_t address,
                                           uint32_t length)
{
    const spi_flash_enc_funcs_t **enc = &spi_flash_encryption;
    if (chip != esp_flash_default_chip) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    if (!(*enc)->check(address, length)) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    (*enc)->start();
    const uint8_t *src = (const uint8_t *)buffer;
    while (length != 0u) {
        uint32_t block_size;
        if ((address & 63u) == 0u && length >= 64u) {
            block_size = 64u;
        } else if ((address & 31u) == 0u && length >= 32u) {
            block_size = 32u;
        } else {
            block_size = 16u;
        }
        (*enc)->data(address, src, block_size);
        int err = chip->chip_drv->set_chip_write_protect(chip, false);
        if (err != ESP_OK) {
            return err;
        }
        (*enc)->enable();
        err = chip->chip_drv->write_encrypted(chip, src, address, length);
        if (err != ESP_OK) {
            return err;
        }
        err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->page_program_timeout);
        if (err != ESP_OK) {
            return err;
        }
        (*enc)->disable();
        length -= block_size;
        src += block_size;
        address += block_size;
    }
    (*enc)->end();
    return ESP_OK;
}

int spi_flash_chip_generic_set_write_protect(esp_flash_chip_t *chip, bool write_protect)
{
    int err = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->idle_timeout);
    if (err == ESP_OK || err == ESP_ERR_NOT_SUPPORTED) {
        chip->host->driver->set_write_protect(chip->host, write_protect);
    }
    uint8_t status;
    err = chip->chip_drv->get_chip_write_protect(chip, (bool *)&status);
    if (err == ESP_OK && status != (uint8_t)write_protect) {
        return ESP_ERR_NOT_FOUND;
    }
    return err;
}

int spi_flash_chip_generic_get_write_protect(esp_flash_chip_t *chip, bool *out_write_protect)
{
    if (!out_write_protect) {
        __assert_func("spi_flash_chip_generic.c", 323, "spi_flash_chip_generic_get_write_protect",
                      "out_write_protect != NULL");
    }
    uint32_t sr;
    int err = chip->chip_drv->read_reg(chip, 1u, &sr);
    if (err == ESP_OK) {
        *out_write_protect = ((sr & 2u) == 0u);
    }
    return err;
}

int spi_flash_generic_wait_host_idle(esp_flash_chip_t *chip, uint32_t *timeout_us)
{
    const rom_spiflash_dummy_t *rom_chip = *(const rom_spiflash_dummy_t *volatile *)G_ROM_SPIFLASH_CHIP_ADDR;
    uint32_t delay = rom_chip->page_size_shift;
    if (delay == 0u) {
        delay = 1u;
    }
    for (;;) {
        if (chip->host->driver->host_status(chip->host)) {
            return ESP_OK;
        }
        if (*timeout_us == 0u) {
            return ESP_OK;
        }
        if (*timeout_us <= 1u) {
            return ESP_ERR_TIMEOUT;
        }
        uint32_t step = (delay < *timeout_us) ? delay : *timeout_us;
        chip->os_func->delay_us(chip->os_func_data, step);
        *timeout_us -= step;
    }
}

int spi_flash_chip_generic_wait_idle(esp_flash_chip_t *chip, uint32_t timeout_us)
{
    const rom_spiflash_dummy_t *rom_chip = *(const rom_spiflash_dummy_t *volatile *)G_ROM_SPIFLASH_CHIP_ADDR;
    uint32_t delay = rom_chip->page_size_shift;
    if (delay == 0u) {
        delay = 1u;
    }
    timeout_us++;
    while (timeout_us != 0u) {
        int err = spi_flash_generic_wait_host_idle(chip, &timeout_us);
        if (err != ESP_OK) {
            return err;
        }
        uint32_t sr;
        err = chip->chip_drv->read_reg(chip, 1u, &sr);
        if (err != ESP_OK) {
            return err;
        }
        if ((sr & 1u) == 0u) {
            if (chip->busy & 1u) {
                chip->busy &= ~1u;
                if (sr & 2u) {
                    return ESP_ERR_NOT_SUPPORTED;
                }
            }
            break;
        }
        if (timeout_us != 0u) {
            uint32_t step = timeout_us;
            if (delay < step) {
                step = delay;
            }
            chip->os_func->delay_us(chip->os_func_data, step);
            timeout_us -= step;
        }
    }
    return (timeout_us != 0u) ? ESP_OK : ESP_ERR_TIMEOUT;
}

int spi_flash_chip_generic_config_host_io_mode(esp_flash_chip_t *chip, uint32_t flags)
{
    uint32_t mode = chip->read_mode & 0xFFFFu;
    if (mode > 5u) {
        return ESP_ERR_FLASH_OP_FAIL;
    }
    const rom_spiflash_dummy_t *rom_chip = *(const rom_spiflash_dummy_t *volatile *)G_ROM_SPIFLASH_CHIP_ADDR;
    uint32_t cmd;
    uint32_t addr_bitlen;
    uint32_t dummy_bitlen;
    uint32_t io_mode = chip->read_mode;

    switch (mode) {
    case 0u:
        dummy_bitlen = rom_chip->dummy_len_plus[1];
        cmd = flags ? 0xECu : 0xEBu;
        addr_bitlen = flags ? 32u : 24u;
        io_mode |= 0x80000000u;
        break;
    case 1u:
        dummy_bitlen = rom_chip->dummy_len_plus[2];
        cmd = flags ? 0x6Cu : 0x6Bu;
        addr_bitlen = flags ? 32u : 24u;
        break;
    case 2u:
        dummy_bitlen = rom_chip->dummy_len_plus[0];
        cmd = flags ? 0xBCu : 0xBBu;
        addr_bitlen = flags ? 32u : 24u;
        io_mode |= 0x80000000u;
        break;
    case 3u:
        dummy_bitlen = rom_chip->dummy_len_plus[3];
        cmd = flags ? 0x3Cu : 0x3Bu;
        addr_bitlen = flags ? 32u : 24u;
        break;
    case 4u:
        dummy_bitlen = rom_chip->dummy_len_plus[4];
        cmd = flags ? 0x0Cu : 0x0Bu;
        addr_bitlen = flags ? 32u : 24u;
        break;
    default:
        dummy_bitlen = rom_chip->dummy_len_plus[5];
        cmd = flags ? 0x13u : 0x03u;
        addr_bitlen = flags ? 32u : 24u;
        break;
    }
    return chip->host->driver->configure_host_io_mode(chip->host, cmd, addr_bitlen, dummy_bitlen, io_mode);
}

int spi_flash_chip_generic_read(esp_flash_chip_t *chip, void *buffer, uint32_t address, uint32_t length)
{
    uint32_t page_size = chip->chip_drv->page_size;
    uint8_t *dst = (uint8_t *)buffer;
    int err = spi_flash_chip_generic_config_host_io_mode(chip, 0u);
    if (err == ESP_ERR_NOT_SUPPORTED) {
        return err;
    }
    while (err == ESP_OK && length != 0u) {
        uint8_t buf[64];
        memset(buf, 0xFF, sizeof(buf));
        uint32_t align_addr;
        uint32_t slice = chip->host->driver->read_data_slicer(chip->host, address, length, &align_addr, page_size);
        uint32_t left = address - align_addr;
        uint32_t chunk = ((align_addr + slice < address + length) ? align_addr + slice : address + length) - address;
        err = chip->host->driver->read(chip->host, buf, align_addr, slice);
        memcpy(dst, buf + left, chunk);
        length -= chunk;
        dst += chunk;
        address = align_addr + slice;
    }
    return err;
}

int spi_flash_common_set_io_mode(void *chip_ptr, void *wrsr_fn_ptr, void *rdsr_fn_ptr, uint32_t qe_bit)
{
    esp_flash_chip_t *chip = (esp_flash_chip_t *)chip_ptr;
    int (*wrsr_fn)(esp_flash_chip_t *, uint32_t) = (int (*)(esp_flash_chip_t *, uint32_t))wrsr_fn_ptr;
    int (*rdsr_fn)(esp_flash_chip_t *, uint32_t *) = (int (*)(esp_flash_chip_t *, uint32_t *))rdsr_fn_ptr;
    int ret = ESP_OK;
    const bool is_quad_mode = (chip->read_mode == 4u || chip->read_mode == 5u);
    bool update_config = false;

    uint32_t sr_update;
    if (is_quad_mode) {
        uint32_t sr;
        ret = rdsr_fn(chip, &sr);
        if (ret != ESP_OK) {
            return ret;
        }
        sr_update = sr | qe_bit;
        if (sr != sr_update) {
            update_config = true;
        }
    }

    if (update_config) {
        chip->chip_drv->set_chip_write_protect(chip, false);

        ret = wrsr_fn(chip, sr_update);
        if (ret != ESP_OK) {
            chip->chip_drv->set_chip_write_protect(chip, true);
            return ret;
        }

        ret = chip->chip_drv->wait_idle(chip, chip->chip_drv->timeout->idle_timeout);
        if (ret == ESP_ERR_NOT_SUPPORTED) {
            chip->chip_drv->set_chip_write_protect(chip, true);
        }
        if (ret != ESP_OK && ret != ESP_ERR_NOT_SUPPORTED) {
            return ret;
        }

        uint32_t sr;
        ret = rdsr_fn(chip, &sr);
        if (ret != ESP_OK) {
            return ret;
        }
        if (sr != sr_update) {
            ret = ESP_ERR_INVALID_RESPONSE;
        }
    }
    return ret;
}

int spi_flash_chip_generic_read_unique_id(esp_flash_chip_t *chip, uint64_t *flash_unique_id)
{
    uint64_t uid = 0u;
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.miso_len = 8u;
    t.miso_data = (uint8_t *)&uid;
    t.command = 0x4Bu;
    t.dummy_bitlen = 32u;
    int err = chip->host->driver->common_command(chip->host, &t);
    if (uid == 0u || uid == UINT64_MAX) {
        *flash_unique_id = uid;
        return ESP_ERR_NOT_SUPPORTED;
    }
    *flash_unique_id = __builtin_bswap64(uid);
    return err;
}

int spi_flash_chip_generic_suspend_cmd_conf(esp_flash_chip_t *chip)
{
    if (chip->mfg_id != 0xCDu) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    struct {
        uint32_t sus_mask;
        uint32_t cmd_rdsr : 8;
        uint32_t sus_cmd : 8;
        uint32_t res_cmd : 8;
        uint32_t reserved : 8;
    } conf = {
        .sus_mask = 0x84u,
        .cmd_rdsr = 0x35u,
        .sus_cmd = 0x75u,
        .res_cmd = 0x7Au,
    };
    return chip->host->driver->suspend_cmd_conf(chip->host, &conf);
}

int spi_flash_chip_gd_probe(esp_flash_chip_t *chip, uint32_t flash_id)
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

int spi_flash_chip_gd_get_io_mode(esp_flash_chip_t *chip, uint32_t *out_io_mode)
{
    uint32_t sr2;
    int err = spi_flash_common_read_status_8b_rdsr2(chip, &sr2);
    if (err == 0) {
        *out_io_mode = (sr2 << 1) & 4u;
    }
    return err;
}

int spi_flash_common_write_status_16b_wrsr(void *chip, uint32_t status)
{
    return spi_flash_common_write_qe_sr(((esp_flash_chip_t *)chip)->host, 0x01u, 16u, status);
}

int spi_flash_common_read_status_16b_rdsr_rdsr2(void *chip, uint32_t *out_status)
{
    esp_flash_chip_t *flash = (esp_flash_chip_t *)chip;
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

int spi_flash_chip_generic_probe(void)
{
    return 0;
}

int spi_flash_chip_generic_detect_size(esp_flash_chip_t *chip, uint32_t *size)
{
    uint32_t id = chip->chip_id;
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

int spi_flash_chip_generic_read_reg(esp_flash_chip_t *chip, uint32_t reg, uint32_t *out_val)
{
    (void)reg;
    spi_flash_host_inst_t *host = (spi_flash_host_inst_t *)chip->host;
    return host->driver->read_reg(host, out_val);
}

int spi_flash_chip_generic_yield(esp_flash_chip_t *chip, uint32_t wip)
{
    const spi_flash_os_func_t *os = (const spi_flash_os_func_t *)chip->os_func;
    int err = 0;

    if (os->check_yield) {
        uint32_t request;
        err = os->check_yield(chip->os_func_data, wip, &request);
        if (err == 0) {
            if ((request & 1u) && ((const spi_flash_os_func_t *)chip->os_func)->yield) {
                uint32_t status;
                err = ((const spi_flash_os_func_t *)chip->os_func)->yield(chip->os_func_data, &status);
            } else {
                err = 0;
            }
        }
    }
    return err;
}

int spi_flash_common_read_status_8b_rdsr2(void *chip, uint32_t *out_status)
{
    return spi_flash_common_read_qe_sr(((esp_flash_chip_t *)chip)->host, 0x35u, out_status);
}

int spi_flash_chip_generic_get_io_mode(esp_flash_chip_t *chip, uint32_t *out_io_mode)
{
    uint32_t sr2;
    int err = spi_flash_common_read_status_8b_rdsr2(chip, &sr2);
    if (err != 0) {
        return err;
    }
    *out_io_mode = (sr2 << 1) & 4u;
    return 0;
}

int spi_flash_common_read_status_8b_rdsr(esp_flash_chip_t *chip, uint32_t *out_status)
{
    return spi_flash_common_read_qe_sr(chip->host, 0x05u, out_status);
}

int spi_flash_common_write_status_8b_wrsr(esp_flash_chip_t *chip, uint32_t status)
{
    return spi_flash_common_write_qe_sr(chip->host, 0x01u, 8u, status);
}

int spi_flash_common_write_status_8b_wrsr2(void *chip, uint32_t status)
{
    return spi_flash_common_write_qe_sr(((esp_flash_chip_t *)chip)->host, 0x31u, 8u, status);
}

int spi_flash_chip_generic_set_io_mode(esp_flash_chip_t *chip)
{
    return spi_flash_common_set_io_mode(chip,
                                        (void *)spi_flash_common_write_status_16b_wrsr,
                                        (void *)spi_flash_common_read_status_16b_rdsr_rdsr2,
                                        0x200u);
}

uint32_t spi_flash_chip_generic_get_caps(const esp_flash_chip_t *chip)
{
    uint32_t caps = chip->mfg_id == 0xCDu;
    return caps | 4u;
}
