/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_regs.h"

int tee_hal_config_master_mode(uint32_t master_id, uint32_t mode)
{
    if (mode > 3u || master_id > 30u) {
        return 1;
    }
    REG_WRITE(TEE_M0_MODE_CTRL_REG + master_id * 4u, mode);
    return 0;
}
