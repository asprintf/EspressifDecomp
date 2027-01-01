/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fno-tree-coalesce-vars */

#include <stdbool.h>
#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"

uint32_t rtc_get_reset_reason(int cpu_no)
{
    (void)cpu_no;
    return REG_READ(LP_AON_RESET_CAUSE) & 0x1Fu;
}

uint32_t rtc_get_wakeup_cause(void)
{
    return REG_READ(LP_AON_WAKEUP_CAUSE);
}

bool rtc_is_deep_sleep_reset(int cpu_no)
{
    (void)cpu_no;
    return (REG_READ(LP_AON_RESET_CAUSE) & 0x1Fu) == 5u;
}

void esp_rom_set_rtc_wake_addr(uint32_t entry_addr, uint32_t length)
{
    if (entry_addr == 0 || length > 0x4000u || (length & 3u) != 0) {
        REG_WRITE(LP_SYS_WAKE_ADDR, 0);
        REG_WRITE(LP_SYS_WAKE_LEN, 0);
        REG_WRITE(LP_SYS_WAKE_CRC, 0);
        return;
    }
    uint32_t crc = crc32_le(0, (const uint8_t *)entry_addr, length);
    REG_WRITE(LP_SYS_WAKE_ADDR, entry_addr);
    REG_WRITE(LP_SYS_WAKE_LEN, length);
    REG_WRITE(LP_SYS_WAKE_CRC, crc);
}

uint32_t esp_rom_get_rtc_wake_addr(void)
{
    uint32_t entry_addr = REG_READ(LP_SYS_WAKE_ADDR);
    uint32_t length = REG_READ(LP_SYS_WAKE_LEN);
    uint32_t crc = REG_READ(LP_SYS_WAKE_CRC);

    if (entry_addr == 0) {
        return 0;
    }
    if ((length - 1u) < 0x4000u && ((entry_addr | length) & 3u) == 0
            && crc32_le(0, (const uint8_t *)entry_addr, length) == crc) {
        return entry_addr;
    }
    return 0;
}

void rtc_unhold_all_pads(void)
{
    REG_SET_BIT(LP_AON_PAD_HOLD, 1u << 29);
    REG_SET_BIT(LP_AON_PAD_HOLD, 1u << 31);
}

void clear_super_wdt_reset_flag(void)
{
    if (REG_READ(LP_WDT_SWD_CONFIG_REG) & 1u) {
        REG_SET_BIT(LP_WDT_SWD_CONFIG_REG, 1u << 19);
    }
}

void software_reset(void)
{
    REG_SET_BIT(LP_SYS_SW_RESET_REG, 1u << 31);
}

void software_reset_cpu(void)
{
    REG_SET_BIT(LP_SYS_CPU_RESET_REG, 1u << 28);
}

bool analog_super_wdt_reset_happened(uint32_t cpu_no)
{
    uint32_t happened = 0;

    if (cpu_no == 1u) {
        happened = REG_READ(LP_WDT_SWD_CONFIG_REG) & 1u;
        if (happened) {
            REG_SET_BIT(LP_WDT_SWD_CONFIG_REG, 1u << 19);
        }
    }
    return happened;
}
