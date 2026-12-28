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

typedef struct {
    uint32_t rd_wr_dis;
    uint32_t pad[11];
    uint32_t rd_repeat_data0;
    uint32_t rd_repeat_data1;
    uint32_t rd_repeat_data2;
    uint32_t rd_repeat_data3;
} efuse_dev_t;

static volatile efuse_dev_t *const EFUSE = (volatile efuse_dev_t *)0x600B0800u;

uint32_t ets_efuse_find_unused_key_block(void)
{
    for (uint32_t i = 4; i < 10; i++) {
        if (ets_efuse_key_block_unused(i)) {
            return i;
        }
    }
    return 11;
}

uint32_t ets_efuse_count_unused_key_blocks(void)
{
    uint32_t count = 0;
    for (uint32_t i = 4; i < 10; i++) {
        if (ets_efuse_key_block_unused(i)) {
            count++;
        }
    }
    return count;
}

bool ets_efuse_download_modes_disabled(void)
{
    return (EFUSE->rd_repeat_data3 & 1u) != 0u;
}

bool ets_efuse_direct_boot_mode_disabled(void)
{
    return ((EFUSE->rd_repeat_data3 >> 1) & 1u) != 0u;
}

uint32_t ets_efuse_get_uart_print_control(void)
{
    return (EFUSE->rd_repeat_data3 >> 6) & 3u;
}

uint32_t ets_efuse_usb_print_is_disabled(void)
{
    if ((EFUSE->rd_repeat_data3 >> 2) & 1u) {
        return 1u;
    }
    return (EFUSE->rd_repeat_data0 >> 11) & 1u;
}

bool ets_efuse_usb_download_mode_disabled(uint32_t mode)
{
    if (mode == 3u && ((EFUSE->rd_repeat_data0 >> 11) & 1u) == 0u) {
        if ((EFUSE->rd_repeat_data3 >> 4) & 1u) {
            return true;
        }
        return (EFUSE->rd_repeat_data3 & 1u) != 0u;
    }
    return true;
}

bool ets_efuse_usb_device_disabled(void)
{
    return ((EFUSE->rd_repeat_data0 >> 11) & 1u) != 0u;
}

bool ets_efuse_force_send_resume(void)
{
    return ((EFUSE->rd_repeat_data3 >> 8) & 1u) != 0u;
}

bool ets_efuse_security_download_modes_enabled(void)
{
    if ((EFUSE->rd_repeat_data3 >> 5) & 1u) {
        return (EFUSE->rd_repeat_data3 & 1u) == 0u;
    }
    return false;
}

bool ets_efuse_secure_boot_enabled(void)
{
    return ((EFUSE->rd_repeat_data2 >> 20) & 1u) != 0u;
}

bool ets_efuse_secure_boot_aggressive_revoke_enabled(void)
{
    return ((EFUSE->rd_repeat_data2 >> 21) & 1u) != 0u;
}

bool ets_efuse_secure_boot_fast_wake_enabled(void)
{
    return ((EFUSE->rd_repeat_data3 >> 25) & 1u) == 0u;
}

bool ets_efuse_cache_encryption_enabled(void)
{
    uint32_t cnt = (EFUSE->rd_repeat_data1 >> 18) & 7u;
    return (((cnt >> 2) ^ (cnt >> 1) ^ cnt) & 1u) != 0u;
}

uint32_t ets_efuse_get_flash_delay_us(void)
{
    uint32_t val = (EFUSE->rd_repeat_data2 >> 28);
    if (val == 15u) {
        val = 30u;
    }
    return val * 1000u;
}
