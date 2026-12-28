/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include <stdbool.h>
#include "rom_regs.h"

extern uint32_t crc32_le(uint32_t crc, uint8_t const *buf, uint32_t len);

uint32_t rtc_get_reset_reason(void)
{
    return REG_READ(LP_AON_RESET_CAUSE) & 0x1Fu;
}

uint32_t rtc_get_wakeup_cause(void)
{
    return REG_READ(LP_AON_WAKEUP_CAUSE);
}

bool rtc_is_deep_sleep_reset(void)
{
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
    if ((length - 1u) >= 0x4000u || ((entry_addr | length) & 3u) != 0) {
        return 0;
    }
    if (crc32_le(0, (const uint8_t *)entry_addr, length) != crc) {
        return 0;
    }
    return entry_addr;
}

void rtc_unhold_all_pads(void)
{
    REG_SET_BIT(LP_AON_PAD_HOLD, 1u << 29);
    REG_SET_BIT(LP_AON_PAD_HOLD, 1u << 31);
}
