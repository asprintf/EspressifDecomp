/*
 * SPDX-FileCopyrightText: 2022-2023 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Partly based on ESP-IDF: components/esp_rom/esp32h2/include/esp32h2/rom/cache.h */
#pragma once

#include <stdint.h>

/* The fields of struct cache_internal_stub_table in ESP-IDF */
typedef struct rom_cache_op_cb {
    uint32_t (*icache_line_size)(void);
    uint32_t (*icache_addr)(uint32_t addr);
    uint32_t (*dcache_addr)(uint32_t addr);
    void (*invalidate_icache_items)(uint32_t addr, uint32_t items);
    void (*lock_icache_items)(uint32_t addr, uint32_t items);
    void (*unlock_icache_items)(uint32_t addr, uint32_t items);
    uint32_t (*suspend_icache_autoload)(void);
    void (*resume_icache_autoload)(uint32_t autoload);
    void (*freeze_icache_enable)(uint32_t mode);
    void (*freeze_icache_disable)(void);
    int (*op_addr)(uint32_t addr, uint32_t size, uint32_t line_size, uint32_t max_items,
                   void (*op_fn)(uint32_t, uint32_t));
} rom_cache_op_cb_t;

extern const rom_cache_op_cb_t rom_default_cache_internal_table;

uint32_t Cache_Get_ICache_Line_Size(void);
uint32_t Cache_Address_Through_Cache(uint32_t addr);
void Cache_Invalidate_ICache_Items(uint32_t addr, uint32_t items);
void Cache_Lock_ICache_Items(uint32_t addr, uint32_t items);
void Cache_Unlock_ICache_Items(uint32_t addr, uint32_t items);
uint32_t Cache_Suspend_ICache_Autoload(void);
void Cache_Resume_ICache_Autoload(uint32_t autoload);
void Cache_Freeze_ICache_Enable(uint32_t mode);
void Cache_Freeze_ICache_Disable(void);
int Cache_Op_Addr(uint32_t addr, uint32_t size, uint32_t line_size, uint32_t max_items, void (*op_fn)(uint32_t, uint32_t));
