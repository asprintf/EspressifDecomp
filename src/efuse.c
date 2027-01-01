/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fstrict-volatile-bitfields -fno-tree-forwprop */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "rom_regs.h"
#include "secure_boot.h"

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
    return EFUSE.rd_repeat_data3.dis_download_mode;
}

bool ets_efuse_direct_boot_mode_disabled(void)
{
    return EFUSE.rd_repeat_data3.dis_direct_boot;
}

uint32_t ets_efuse_get_uart_print_control(void)
{
    return EFUSE.rd_repeat_data3.uart_print_control;
}

uint32_t ets_efuse_usb_print_is_disabled(void)
{
    return EFUSE.rd_repeat_data3.dis_usb_serial_jtag_rom_print || EFUSE.rd_repeat_data0.dis_usb_serial_jtag;
}

bool ets_efuse_usb_download_mode_disabled(uint32_t mode)
{
    bool ret = true;

    if (mode == 3u && (EFUSE.rd_repeat_data0.val & (1u << 11)) == 0u) {
        ret = EFUSE.rd_repeat_data3.dis_usb_serial_jtag_download_mode;
    }
    return EFUSE.rd_repeat_data3.dis_download_mode || ret;
}

bool ets_efuse_usb_device_disabled(void)
{
    return EFUSE.rd_repeat_data0.dis_usb_serial_jtag;
}

bool ets_efuse_force_send_resume(void)
{
    return EFUSE.rd_repeat_data3.force_send_resume;
}

bool ets_efuse_security_download_modes_enabled(void)
{
    return EFUSE.rd_repeat_data3.enable_security_download && !EFUSE.rd_repeat_data3.dis_download_mode;
}

bool ets_efuse_secure_boot_enabled(void)
{
    return EFUSE.rd_repeat_data2.secure_boot_en;
}

bool ets_efuse_secure_boot_aggressive_revoke_enabled(void)
{
    return EFUSE.rd_repeat_data2.secure_boot_aggressive_revoke;
}

bool ets_efuse_secure_boot_fast_wake_enabled(void)
{
    return !EFUSE.rd_repeat_data3.secure_boot_disable_fast_wake;
}

bool ets_efuse_cache_encryption_enabled(void)
{
    uint32_t cnt = EFUSE.rd_repeat_data1.spi_boot_crypt_cnt;
    return (((cnt >> 2) ^ (cnt >> 1) ^ cnt) & 1u) != 0u;
}

uint32_t ets_efuse_get_flash_delay_us(void)
{
    uint32_t val = EFUSE.rd_repeat_data2.flash_tpuw;
    if (val == 15u) {
        val = 30u;
    }
    return val * 1000u;
}

static const uint32_t s_efuse_block_addrs[10] = {
    EFUSE_RD_REPEAT_DATA0_REG, EFUSE_RD_MAC_SPI_SYS_0_REG, EFUSE_RD_SYS_PART1_DATA0_REG, EFUSE_RD_USR_DATA0_REG, EFUSE_RD_KEY0_DATA0_REG,
    EFUSE_RD_KEY1_DATA0_REG, EFUSE_RD_KEY2_DATA0_REG, EFUSE_RD_KEY3_DATA0_REG, EFUSE_RD_KEY4_DATA0_REG, EFUSE_RD_KEY5_DATA0_REG,
};

int ets_efuse_read(void)
{
    EFUSE.conf.op_code = 0x5AA5u;
    EFUSE.cmd.read_cmd = 1;
    while (EFUSE.cmd.read_cmd) {
    }
    while (EFUSE.cmd.read_cmd) {
    }
    return 0;
}

static inline __attribute__((always_inline)) void efuse_clear_program_registers(void)
{
    for (uint32_t r = (uintptr_t)&EFUSE.pgm_data[0]; r <= (uintptr_t)&EFUSE.pgm_data[7]; r += 4u) {
        *(volatile uint32_t *)r = 0u;
    }
    for (uint32_t r = (uintptr_t)&EFUSE.pgm_check_value[0]; r <= (uintptr_t)&EFUSE.pgm_check_value[2]; r += 4u) {
        *(volatile uint32_t *)r = 0u;
    }
}

void ets_efuse_clear_program_registers(void)
{
    efuse_clear_program_registers();
}

__attribute__((noinline)) int ets_efuse_program(uint32_t block)
{
    if (block > 10u) {
        return 1;
    }
    REG_WRITE(EFUSE_CONF_REG, 0x5A5Au);
    REG_WRITE(EFUSE_CMD_REG, (block << 2) | 2u);
    while (*(volatile uint32_t *)EFUSE_CMD_REG & 2u) {
    }
    efuse_clear_program_registers();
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
        return EFUSE.rd_repeat_data1.key_purpose_0;
    case 5u:
        return EFUSE.rd_repeat_data1.key_purpose_1;
    case 6u:
        return EFUSE.rd_repeat_data2.key_purpose_2;
    case 7u:
        return EFUSE.rd_repeat_data2.key_purpose_3;
    case 8u:
        return EFUSE.rd_repeat_data2.key_purpose_4;
    case 9u:
        return EFUSE.rd_repeat_data2.key_purpose_5;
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
    if ((EFUSE.rd_repeat_data0.rd_dis & bit) != 0u) {
        return 0u;
    }
    if ((EFUSE.rd_wr_dis.val & (bit << 23)) != 0u) {
        return 0u;
    }
    if ((EFUSE.rd_wr_dis.val & (bit << 8)) != 0u) {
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
    if (EFUSE.rd_repeat_data0.dis_pad_jtag) {
        uint32_t usb = EFUSE.rd_repeat_data0.dis_usb_jtag;
        if (usb) {
            return usb;
        }
    }
    uint32_t parity = 0u;
    for (uint32_t val = EFUSE.rd_repeat_data0.soft_dis_jtag; val != 0u; val >>= 1) {
        if ((val & 1u) != 0u) {
            parity ^= 1u;
        }
    }
    return parity;
}

/* Key blocks 4 to 9: programs the purpose, then the key, then write and read protection. */
__attribute__((optimize("no-tree-reassoc")))
int ets_efuse_write_key(uint32_t key_block, uint32_t purpose, const void *data, size_t data_len)
{
    uint32_t block_data[8] = {0};
    uint32_t rs_values[3];
    uint32_t key = key_block - 4;

    if (key > 5 || data_len > sizeof(block_data) || !ets_efuse_key_block_unused(key_block)) {
        return 1;
    }
    efuse_clear_program_registers();
    switch (key_block) {
    case 4:
    default:
        REG_SET_FIELD(EFUSE_PGM_DATA2_REG, EFUSE_KEY_PURPOSE_0, purpose);
        break;
    case 5:
        REG_SET_FIELD(EFUSE_PGM_DATA2_REG, EFUSE_KEY_PURPOSE_1, purpose);
        break;
    case 6:
        REG_SET_FIELD(EFUSE_PGM_DATA3_REG, EFUSE_KEY_PURPOSE_2, purpose);
        break;
    case 7:
        REG_SET_FIELD(EFUSE_PGM_DATA3_REG, EFUSE_KEY_PURPOSE_3, purpose);
        break;
    case 8:
        REG_SET_FIELD(EFUSE_PGM_DATA3_REG, EFUSE_KEY_PURPOSE_4, purpose);
        break;
    case 9:
        REG_SET_FIELD(EFUSE_PGM_DATA3_REG, EFUSE_KEY_PURPOSE_5, purpose);
        break;
    }
    if (ets_efuse_program(0)) {
        return 1;
    }
    memcpy(block_data, data, data_len);
    ets_efuse_rs_calculate(block_data, rs_values);
    for (int i = 0; i < 8; i++) {
        REG_WRITE(EFUSE_PGM_DATA0_REG + i * 4, block_data[i]);
    }
    for (int i = 0; i < 3; i++) {
        REG_WRITE(EFUSE_PGM_CHECK_VALUE0_REG + i * 4, rs_values[i]);
    }
    ets_efuse_program(key_block);
    efuse_clear_program_registers();
    REG_SET_BIT(EFUSE_PGM_DATA0_REG, (1u << key) << 8);
    REG_SET_BIT(EFUSE_PGM_DATA0_REG, (1u << key) << 23);
    return ets_efuse_program(0) != 0;
}

void ets_efuse_get_mac(uint8_t *mac)
{
    uint32_t mac_0 = EFUSE.rd_mac_spi_sys_0.mac_0;
    uint32_t mac_1 = EFUSE.rd_mac_spi_sys_1.mac_1;
    uint32_t mac_ext = EFUSE.rd_mac_spi_sys_1.mac_ext;

    /* The extension bytes come last in the buffer, but the ROM stores them first. */
    mac[6] = mac_ext >> 8;
    mac[7] = mac_ext;
    mac[0] = mac_1 >> 8;
    mac[1] = mac_1;
    mac[2] = mac_0 >> 24;
    mac[3] = mac_0 >> 16;
    mac[4] = mac_0 >> 8;
    mac[5] = mac_0;
}

int ets_jtag_enable_temporarily(const uint8_t *hmac_key, uint32_t key_block)
{
    ets_hmac_enable();
    int ret = ets_hmac_calculate_downstream(key_block, 6u);
    if (ret != 0) {
        return ret;
    }
    REG_SET_BIT(HMAC_SOFT_JTAG_CTRL_REG, 1u);
    for (int i = 28; i >= 0; i -= 4) {
        uint32_t word;
        memcpy(&word, hmac_key + i, 4u);
        REG_WRITE(HMAC_WR_JTAG_REG, __builtin_bswap32(word));
    }
    return 0;
}

int ets_secure_boot_revoke_public_key_digest(int index)
{
    ets_efuse_clear_program_registers();
    switch (index) {
    case 0:
        REG_SET_BIT(EFUSE_PGM_DATA2_REG, 0x00200000u);
        break;
    case 1:
        REG_SET_BIT(EFUSE_PGM_DATA2_REG, 0x00400000u);
        break;
    case 2:
        REG_SET_BIT(EFUSE_PGM_DATA2_REG, 0x00800000u);
        break;
    default:
        return index;
    }
    return ets_efuse_program(0u);
}
