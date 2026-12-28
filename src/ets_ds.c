/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <stdint.h>
#include "rom_regs.h"

uint32_t ets_ds_is_busy(void)
{
    return REG_READ(DS_QUERY_BUSY_REG) != 0;
}
