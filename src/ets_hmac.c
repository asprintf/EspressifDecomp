/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"

void hmac_wait_idle(void)
{
    while (REG_READ(HMAC_QUERY_BUSY_REG) != 0) {
    }
}

void ets_hmac_enable(void)
{
    REG_SET_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_CLK_EN);
    REG_SET_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_RST_EN);
    REG_CLR_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_RST_EN);
    while (!(REG_READ(PCR_HMAC_CONF_REG) & PCR_HMAC_READY)) {
    }
    ets_sha_enable();
}

void ets_hmac_disable(void)
{
    REG_SET_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_RST_EN);
    REG_CLR_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_CLK_EN);
}

int ets_hmac_calculate_downstream(uint32_t key_block, uint32_t key_purpose)
{
    if (key_purpose - 6u > 1u) {
        return 1;
    }
    return hmac_start(key_purpose, key_block);
}

int ets_hmac_invalidate_downstream(uint32_t key_purpose)
{
    hmac_wait_idle();
    switch (key_purpose) {
    case 6u:
        REG_WRITE(HMAC_SET_INVALIDATE_JTAG_REG, 1u);
        return 0;
    case 7u:
        REG_WRITE(HMAC_SET_INVALIDATE_DS_REG, 1u);
        return 0;
    default:
        return 1;
    }
}

void hmac_write_block(const uint32_t *block)
{
    for (uint32_t i = 0; i < 64u; i += 4u) {
        REG_WRITE(HMAC_WR_MESSAGE_MEM + i, *(const uint32_t *)((const uint8_t *)block + i));
    }
    REG_WRITE(HMAC_SET_MESSAGE_ONE_REG, 1u);
    hmac_wait_idle();
}

int hmac_start(uint32_t key_block, uint32_t key_purpose)
{
    if (key_purpose - 4u > 5u) {
        return 1;
    }
    volatile uint32_t *hmac = (volatile uint32_t *)DR_REG_HMAC_BASE;
    hmac_wait_idle();
    hmac[16] = 1u;
    hmac_wait_idle();
    hmac[17] = key_block;
    hmac[18] = key_purpose - 4u;
    hmac[19] = 1u;
    hmac_wait_idle();
    int err = (int)hmac[26];
    if (err != 0) {
        hmac[23] = 2u;
        err = 1;
    }
    hmac_wait_idle();
    return err;
}
