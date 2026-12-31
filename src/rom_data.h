/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* ROM .data/.bss objects, placed by the esp32h2 ROM linker script (decomp/data_syms.tsv). */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern uint32_t s_cache_drom_mmu_size;
extern uint32_t s_cache_irom_mmu_size;
extern void *volatile common_mutex;
extern void *volatile common_recursive_mutex;
extern void (*volatile ets_printf_lock)(void);
extern void (*volatile ets_printf_unlock)(void);
extern const void *volatile flash_mmap_malloc_internal_cb;
extern void *volatile flash_mmap_free_internal_cb;
extern volatile uint32_t SYSTIMER[];

#ifdef __cplusplus
}
#endif
