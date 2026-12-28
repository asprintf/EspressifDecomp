/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -O2 */

#include <stdint.h>
#include "rom_regs.h"

void ets_aes_disable(void)
{
    REG_SET_BIT(PCR_AES_CONF_REG, PCR_AES_RST_EN);
    REG_CLR_BIT(PCR_AES_CONF_REG, PCR_AES_CLK_EN);
}
