/*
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
    return (EFUSE.rd_repeat_data3 & 1u) != 0u;
}

bool ets_efuse_direct_boot_mode_disabled(void)
{
    return ((EFUSE.rd_repeat_data3 >> 1) & 1u) != 0u;
}

uint32_t ets_efuse_get_uart_print_control(void)
{
    return (EFUSE.rd_repeat_data3 >> 6) & 3u;
}

uint32_t ets_efuse_usb_print_is_disabled(void)
{
    uint32_t dis = (EFUSE.rd_repeat_data3 >> 2) & 1u;
    if (!dis) {
        dis = (EFUSE.rd_repeat_data0 >> 11) & 1u;
    }
    return dis;
}

bool ets_efuse_usb_download_mode_disabled(uint32_t mode)
{
    if (mode == 3u && ((EFUSE.rd_repeat_data0 >> 11) & 1u) == 0u) {
        if ((EFUSE.rd_repeat_data3 >> 4) & 1u) {
            return true;
        }
        return (EFUSE.rd_repeat_data3 & 1u) != 0u;
    }
    return true;
}

bool ets_efuse_usb_device_disabled(void)
{
    return ((EFUSE.rd_repeat_data0 >> 11) & 1u) != 0u;
}

bool ets_efuse_force_send_resume(void)
{
    return ((EFUSE.rd_repeat_data3 >> 8) & 1u) != 0u;
}

bool ets_efuse_security_download_modes_enabled(void)
{
    if ((EFUSE.rd_repeat_data3 >> 5) & 1u) {
        return (EFUSE.rd_repeat_data3 & 1u) == 0u;
    }
    return false;
}

bool ets_efuse_secure_boot_enabled(void)
{
    return ((EFUSE.rd_repeat_data2 >> 20) & 1u) != 0u;
}

bool ets_efuse_secure_boot_aggressive_revoke_enabled(void)
{
    return ((EFUSE.rd_repeat_data2 >> 21) & 1u) != 0u;
}

bool ets_efuse_secure_boot_fast_wake_enabled(void)
{
    return ((EFUSE.rd_repeat_data3 >> 25) & 1u) == 0u;
}

bool ets_efuse_cache_encryption_enabled(void)
{
    uint32_t cnt = (EFUSE.rd_repeat_data1 >> 18) & 7u;
    return (((cnt >> 2) ^ (cnt >> 1) ^ cnt) & 1u) != 0u;
}

uint32_t ets_efuse_get_flash_delay_us(void)
{
    uint32_t val = (EFUSE.rd_repeat_data2 >> 28);
    if (val == 15u) {
        val = 30u;
    }
    return val * 1000u;
}

static const uint32_t s_efuse_block_addrs[10] = {
    0x600B0830u, 0x600B0844u, 0x600B085Cu, 0x600B087Cu, 0x600B089Cu,
    0x600B08BCu, 0x600B08DCu, 0x600B08FCu, 0x600B091Cu, 0x600B093Cu,
};

int ets_efuse_read(void)
{
    REG_WRITE(EFUSE_CONF_REG, (REG_READ(EFUSE_CONF_REG) & 0xFFFF0000u) | 0x5AA5u);
    REG_SET_BIT(EFUSE_CMD_REG, 1u);
    while (REG_READ(EFUSE_CMD_REG) & 1u) {
    }
    while (REG_READ(EFUSE_CMD_REG) & 1u) {
    }
    return 0;
}

void ets_efuse_clear_program_registers(void)
{
    for (uint32_t addr = EFUSE_PGM_DATA0_REG; addr <= 0x600B081Cu; addr += 4u) {
        REG_WRITE(addr, 0u);
    }
    for (uint32_t addr = EFUSE_PGM_CHECK_VALUE0_REG; addr <= 0x600B0828u; addr += 4u) {
        REG_WRITE(addr, 0u);
    }
}

bool ets_efuse_program(uint32_t block)
{
    if (block > 10u) {
        return true;
    }
    REG_WRITE(EFUSE_CONF_REG, 0x5A5Au);
    REG_WRITE(EFUSE_CMD_REG, (block << 2) | 2u);
    while (REG_READ(EFUSE_CMD_REG) & 2u) {
    }
    ets_efuse_clear_program_registers();
    return ets_efuse_read() != 0;
}

uint32_t ets_efuse_get_read_register_address(uint32_t block)
{
    if (block > 9u) {
        return 0u;
    }
    return s_efuse_block_addrs[block];
}

uint32_t ets_efuse_get_key_purpose(uint32_t block)
{
    switch (block) {
    case 4u:
        return (EFUSE.rd_repeat_data1 >> 24) & 0xFu;
    case 5u:
        return (EFUSE.rd_repeat_data1 >> 28) & 0xFu;
    case 6u:
        return EFUSE.rd_repeat_data2 & 0xFu;
    case 7u:
        return (EFUSE.rd_repeat_data2 >> 4) & 0xFu;
    case 8u:
        return (EFUSE.rd_repeat_data2 >> 8) & 0xFu;
    case 9u:
        return (EFUSE.rd_repeat_data2 >> 12) & 0xFu;
    default:
        return 12u;
    }
}

bool ets_efuse_find_purpose(uint32_t key_purpose, uint32_t *block)
{
    uint32_t dummy;
    if (!block) {
        block = &dummy;
    }
    for (uint32_t i = 4u; i != 10u; i++) {
        if (ets_efuse_get_key_purpose(i) == key_purpose) {
            *block = i;
            return true;
        }
    }
    return false;
}

uint32_t ets_efuse_key_block_unused(uint32_t block)
{
    if (block - 4u > 5u) {
        return 0u;
    }
    if (ets_efuse_get_key_purpose(block) != 0u) {
        return 0u;
    }
    uint32_t bit = 1u << (block - 4u);
    if ((EFUSE.rd_repeat_data0 & 0x7Fu & bit) != 0u) {
        return 0u;
    }
    if ((EFUSE.rd_wr_dis & (bit << 23)) != 0u) {
        return 0u;
    }
    if ((EFUSE.rd_wr_dis & (bit << 8)) != 0u) {
        return 0u;
    }
    uint32_t base = s_efuse_block_addrs[block];
    for (uint32_t off = 0u; off != 32u; off += 4u) {
        if (REG_READ(base + off) != 0u) {
            return 0u;
        }
    }
    return 1u;
}

uint32_t ets_efuse_jtag_disabled(void)
{
    uint32_t data0 = EFUSE.rd_repeat_data0;
    if ((data0 & 0x80000u) != 0u) {
        if ((data0 & 0x200u) != 0u) {
            return 1u;
        }
    }
    uint32_t parity = 0u;
    for (uint32_t val = (data0 >> 16) & 7u; val != 0u; val >>= 1) {
        if ((val & 1u) != 0u) {
            parity ^= 1u;
        }
    }
    return parity;
}

uint8_t *ets_efuse_get_mac(uint8_t *mac)
{
    uint32_t r0 = EFUSE.rd_mac_spi_sys_0;
    uint32_t r1 = EFUSE.rd_mac_spi_sys_1;
    mac[5] = (uint8_t)r0;
    mac[4] = (uint8_t)(r0 >> 8);
    mac[3] = (uint8_t)(r0 >> 16);
    mac[2] = (uint8_t)(r0 >> 24);
    mac[1] = (uint8_t)r1;
    mac[0] = (uint8_t)(r1 >> 8);
    mac[7] = (uint8_t)(r1 >> 16);
    mac[6] = (uint8_t)(r1 >> 24);
    return mac;
}

int ets_jtag_enable_temporarily(const uint8_t *hmac_key, uint32_t key_block)
{
    ets_hmac_enable();
    int ret = ets_hmac_calculate_downstream(key_block, 6u);
    if (ret != 0) {
        return ret;
    }
    REG_SET_BIT(0x6008D0F8u, 1u);
    for (int i = 28; i >= 0; i -= 4) {
        uint32_t word;
        memcpy(&word, hmac_key + i, 4u);
        REG_WRITE(0x6008D0FCu, __builtin_bswap32(word));
    }
    return 0;
}

int ets_secure_boot_revoke_public_key_digest(int index)
{
    ets_efuse_clear_program_registers();
    switch (index) {
    case 0:
        REG_SET_BIT(0x600B0808u, 0x00200000u);
        break;
    case 1:
        REG_SET_BIT(0x600B0808u, 0x00400000u);
        break;
    case 2:
        REG_SET_BIT(0x600B0808u, 0x00800000u);
        break;
    default:
        return index;
    }
    return ets_efuse_program(0u);
}
