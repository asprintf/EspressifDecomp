/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_regs.h"

extern void ets_sha_enable(void);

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
