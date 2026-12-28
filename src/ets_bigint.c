/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <stdint.h>
#include "rom_regs.h"

void ets_bigint_wait_finish(void)
{
    while (REG_READ(RSA_QUERY_IDLE_REG) != 1) {
    }
    REG_WRITE(RSA_CLEAR_INT_REG, 1);
}
