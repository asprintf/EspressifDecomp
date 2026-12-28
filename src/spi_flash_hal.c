/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include "rom_regs.h"

typedef struct spi_flash_host_inst spi_flash_host_inst_t;

typedef struct {
    uint8_t pad0[64];
    void (*sus_res_cb)(uint32_t arg);
    uint8_t pad1[4];
    void (*poll_cb)(spi_flash_host_inst_t *host);
} spi_flash_host_driver_t;

struct spi_flash_host_inst {
    const spi_flash_host_driver_t *driver;
    volatile uint32_t *spi;
    uint8_t pad[16];
    uint32_t flags;
};

void spi_flash_hal_poll_cmd_done(spi_flash_host_inst_t *host, bool check_sus)
{
    while (host->spi[0] != 0u) {
        if (host->driver->poll_cb && check_sus) {
            host->driver->poll_cb(host);
        }
    }
}

void spi_flash_hal_erase_chip(spi_flash_host_inst_t *host)
{
    host->spi[0] |= (1u << 22);
    if (!(host->flags & 1u)) {
        host->driver->sus_res_cb(1u);
    }
}

int spi_flash_hal_set_write_protect(spi_flash_host_inst_t *host, bool wp)
{
    uint32_t mask = wp ? (1u << 29) : (1u << 30);
    host->spi[0] |= mask;
    host->driver->sus_res_cb(0u);
    return 0;
}

bool spi_flash_hal_host_idle(spi_flash_host_inst_t *host)
{
    uint32_t status = host->spi[0] & 0xFu;
    if (host->spi == (volatile uint32_t *)SPI0_BASE) {
        status |= REG_READ(SPI1_BASE) & 0xFu;
    }
    return status == 0u;
}

uint32_t spi_flash_hal_check_status(spi_flash_host_inst_t *host)
{
    uint32_t idle = (host->spi[0] & 0xFu) == 0u;
    uint32_t sus = (host->spi[41] & 1u) << 1;
    return idle | sus;
}

void spi_flash_hal_setup_auto_resume_mode(void)
{
    REG_SET_BIT(SPI0_SUSP_CTRL_REG, (1u << 4));
    uint32_t val = REG_READ(SPI0_SUSP_CTRL_REG) & ~(1u << 25);
    val |= (10u << 24);
    REG_WRITE(SPI0_SUSP_CTRL_REG, val);
    REG_SET_BIT(SPI0_SUSP_CTRL_REG, (1u << 23));
}

void spi_flash_hal_disable_auto_resume_mode(void)
{
    REG_CLR_BIT(SPI0_SUSP_CTRL_REG, (1u << 4));
    uint32_t val = REG_READ(SPI0_SUSP_CTRL_REG) & ~(1u << 25);
    val |= (10u << 24);
    REG_WRITE(SPI0_SUSP_CTRL_REG, val);
    REG_CLR_BIT(SPI0_SUSP_CTRL_REG, (1u << 23));
}

void spi_flash_hal_resume(spi_flash_host_inst_t *host)
{
    host->spi[39] |= 1u;
}

void spi_flash_hal_suspend(spi_flash_host_inst_t *host)
{
    host->spi[39] |= 2u;
}

void spi_flash_hal_erase_block(spi_flash_host_inst_t *host, uint32_t start_address)
{
    volatile uint32_t *spi = host->spi;
    spi[7] = (spi[7] & ~0xFC000000u) | 0x5C000000u;
    spi[6] |= 0x40000000u;
    spi[1] = start_address & 0x00FFFFFFu;
    spi[0] = 0x00820000u;
    if (!(host->flags & 1u)) {
        host->driver->sus_res_cb(1u);
    }
}

void spi_flash_hal_erase_sector(spi_flash_host_inst_t *host, uint32_t start_address)
{
    volatile uint32_t *spi = host->spi;
    spi[7] = (spi[7] & ~0xFC000000u) | 0x5C000000u;
    spi[6] |= 0x40000000u;
    spi[1] = start_address & 0x00FFFFFFu;
    spi[2] = 0u;
    spi[0] = 0x01020000u;
    if (!(host->flags & 1u)) {
        host->driver->sus_res_cb(1u);
    }
}
