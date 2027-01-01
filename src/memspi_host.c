/*
 * SPDX-FileCopyrightText: 2015-2026 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */
/* Partly based on ESP-IDF: components/spi_flash/memspi_host_driver.c */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "rom_regs.h"

static uint8_t s_spi_flash_hal_max_read_len = 64u;

typedef struct spi_flash_host_inst spi_flash_host_inst_t;

typedef struct {
    void (*dev_config)(spi_flash_host_inst_t *host);
    int (*common_command)(spi_flash_host_inst_t *host, void *trans);
} spi_flash_host_driver_t;

struct spi_flash_host_inst {
    const spi_flash_host_driver_t *driver;
    volatile uint32_t *dev;
};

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
    uint16_t dummy_bitlen;
} spi_flash_trans_t;

int memspi_host_read_id_hs(spi_flash_host_inst_t *host, uint32_t *id)
{
    uint32_t raw = 0u;
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.miso_len = 3u;
    t.miso_data = (uint8_t *)&raw;
    t.command = 0x9Fu;
    host->driver->common_command(host, &t);

    if (raw == 0x00FFFFFFu || raw == 0u) {
        return 0x108;
    }

    uint32_t v = ((raw >> 16) | (raw & 0xFFFFFF00u)) & 0x0000FFFFu;
    v |= (raw << 16) & 0x00FF0000u;
    *id = v;
    return 0;
}

int memspi_host_read_status_hs(spi_flash_host_inst_t *host, uint8_t *out_sr)
{
    uint32_t raw = 0u;
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.miso_len = 1u;
    t.miso_data = (uint8_t *)&raw;
    t.command = 0x05u;
    int err = host->driver->common_command(host, &t);
    if (err == 0) {
        *out_sr = (uint8_t)raw;
    }
    return err;
}

int memspi_host_flush_cache(spi_flash_host_inst_t *host, uint32_t addr, uint32_t size)
{
    if (host->dev == SPIMEM1) {
        spi_flash_check_and_flush_cache(addr, size);
    }
    return 0;
}

void memspi_host_erase_chip(spi_flash_host_inst_t *host)
{
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.command = 0xC7u;
    host->driver->common_command(host, &t);
}

void memspi_host_erase_sector(spi_flash_host_inst_t *host, uint32_t start_address)
{
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.address_bitlen = 24u;
    t.command = 0x20u;
    t.address = start_address;
    host->driver->common_command(host, &t);
}

void memspi_host_erase_block(spi_flash_host_inst_t *host, uint32_t start_address)
{
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.address_bitlen = 24u;
    t.command = 0xD8u;
    t.address = start_address;
    host->driver->common_command(host, &t);
}

void memspi_host_program_page(spi_flash_host_inst_t *host, const void *buffer, uint32_t address, uint32_t length)
{
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.address_bitlen = 24u;
    t.command = 0x02u;
    t.address = address;
    t.mosi_len = (uint8_t)length;
    t.mosi_data = (const uint8_t *)buffer;
    host->driver->common_command(host, &t);
}

int memspi_host_read(spi_flash_host_inst_t *host, void *buffer, uint32_t address, uint32_t read_len)
{
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.address_bitlen = 24u;
    t.command = 0x03u;
    t.address = address;
    t.miso_len = (uint8_t)read_len;
    t.miso_data = (uint8_t *)buffer;
    host->driver->common_command(host, &t);
    return 0;
}

int memspi_host_set_write_protect(spi_flash_host_inst_t *host, bool wp)
{
    spi_flash_trans_t t;
    memset(&t, 0, sizeof(t));
    t.command = wp ? 0x04u : 0x06u;
    host->driver->common_command(host, &t);
    return 0;
}

int memspi_host_write_data_slicer(spi_flash_host_inst_t *host, uint32_t address, uint32_t len, uint32_t *align_address,
                                  uint32_t page_size)
{
    (void)host;
    uint32_t aligned = address & ~15u;
    uint32_t slice = (len + 15u + address - aligned) & ~15u;
    *align_address = aligned;
    if (slice > 64u) {
        slice = 64u;
    }
    uint32_t to_page_end = ((aligned / page_size) + 1u) * page_size - aligned;
    return (int)(to_page_end < slice ? to_page_end : slice);
}

int memspi_host_read_data_slicer(spi_flash_host_inst_t *host, uint32_t address, uint32_t len, uint32_t *align_address,
                                 uint32_t page_size)
{
    (void)host;
    uint32_t aligned = address & ~15u;
    uint32_t slice = (len + 15u + address - aligned) & ~15u;
    uint32_t max_len = s_spi_flash_hal_max_read_len;
    if (slice > max_len) {
        slice = max_len;
    }
    *align_address = aligned;
    uint32_t to_page_end = ((aligned / page_size) + 1u) * page_size - aligned;
    return (int)(to_page_end < slice ? to_page_end : slice);
}

void memspi_host_set_max_read_len(uint8_t max_len)
{
    s_spi_flash_hal_max_read_len = max_len;
}
