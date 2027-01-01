/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stddef.h>
#include "cache.h"

const rom_cache_op_cb_t rom_default_cache_internal_table = {
    .icache_line_size = Cache_Get_ICache_Line_Size,
    .icache_addr = Cache_Address_Through_Cache,
    .dcache_addr = NULL,
    .invalidate_icache_items = Cache_Invalidate_ICache_Items,
    .lock_icache_items = Cache_Lock_ICache_Items,
    .unlock_icache_items = Cache_Unlock_ICache_Items,
    .suspend_icache_autoload = Cache_Suspend_ICache_Autoload,
    .resume_icache_autoload = Cache_Resume_ICache_Autoload,
    .freeze_icache_enable = Cache_Freeze_ICache_Enable,
    .freeze_icache_disable = Cache_Freeze_ICache_Disable,
    .op_addr = Cache_Op_Addr,
};
