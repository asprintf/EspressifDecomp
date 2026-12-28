/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"

void ets_set_user_start(uint32_t start)
{
    REG_WRITE(G_USER_START_ADDR, start);
}

uint8_t ets_get_secure_boot_version(void)
{
    return *(volatile uint8_t *)G_SECURE_BOOT_VER_ADDR;
}

uint32_t ets_clk_get_xtal_freq(void)
{
    uint32_t mhz = (REG_READ(PCR_SYSCLK_FREQ_QUERY_REG) >> 24) & 0x7Fu;
    return mhz * 1000000u;
}

void ets_clock_init(void)
{
    ets_update_cpu_frequency(ets_clk_get_cpu_freq() / 1000000u);
}

uint32_t roundup2(uint32_t size, uint32_t align)
{
    return (size + align - 1u) & -align;
}

bool ets_spi_download_disabled(void)
{
    if (ets_efuse_download_modes_disabled()) {
        return true;
    }
    return ets_efuse_security_download_modes_enabled();
}

bool ets_loader_is_direct_boot_jump(const uint32_t *magic)
{
    return magic[0] == 0xAEDB041Du && magic[1] == 0x5124FBE3u;
}
