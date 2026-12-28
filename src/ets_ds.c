/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <stdint.h>
#include "rom_regs.h"

uint32_t ds_wait_idle(void)
{
    int timeout = 1000;
    while (REG_READ(DS_QUERY_BUSY_REG) != 0 && timeout != 0) {
        timeout--;
    }
    return timeout != 0;
}

void ets_ds_enable(void)
{
    REG_SET_BIT(PCR_DS_CONF_REG, PCR_DS_CLK_EN);
    REG_SET_BIT(PCR_DS_CONF_REG, PCR_DS_RST_EN);
    REG_CLR_BIT(PCR_DS_CONF_REG, PCR_DS_RST_EN);
    while (!(REG_READ(PCR_DS_CONF_REG) & PCR_DS_READY)) {
    }
}

void ets_ds_disable(void)
{
    REG_SET_BIT(PCR_DS_CONF_REG, PCR_DS_RST_EN);
    REG_CLR_BIT(PCR_DS_CONF_REG, PCR_DS_CLK_EN);
}

uint32_t ets_ds_is_busy(void)
{
    return REG_READ(DS_QUERY_BUSY_REG) != 0;
}
