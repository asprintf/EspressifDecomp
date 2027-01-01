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

struct rom_cache_op_cb;
struct rom_cache_if;

extern struct rom_cache_op_cb *rom_cache_internal_table_ptr;
extern struct rom_cache_if *rom_cache_op_cb;
/* ROM operations table; only the first slot is used so far. */
struct ets_ops {
    void (*delay_us)(uint32_t us);
};

extern const uint32_t _rom_eco_version;
extern uint8_t _bss_start_shared_bufs[]; /* flash_dwnld_ctx_t in download mode */
extern uint8_t g_uart_dwnld_buf[0x2000];
extern uint32_t _data_start_c[]; /* start of the RAM that the ROM keeps for itself */
extern const struct ets_ops *ets_ops_table_ptr;

/* Boot state set up by main(). */
extern void (*user_code_start)(void);
extern void (*ets_startup_callback)(void);
extern uint32_t g_saved_pc;
typedef struct {
    void (*start)(void);
    void (*end)(void);
} spi_flash_guard_funcs_t;

extern const spi_flash_guard_funcs_t *g_flash_guard_ops;
extern uint32_t s_cache_drom_mmu_size;
extern uint32_t s_cache_irom_mmu_size;
extern void *volatile common_mutex;
extern void *volatile common_recursive_mutex;
extern void (*_putc1)(char c);
extern void (*_putc2)(char c);
extern void (*volatile ets_printf_lock)(void);
extern void (*volatile ets_printf_unlock)(void);
extern void *(*flash_mmap_malloc_internal_cb)(uint32_t size);
extern void (*flash_mmap_free_internal_cb)(void *ptr);
extern volatile uint32_t SYSTIMER[];

/* State of the SPI slave download protocol (the start of its .data). */
typedef struct {
    uint32_t rx_state;
    uint32_t tx_state;
    uint8_t tx_busy;
    uint32_t reserved;
} spi_slave_state_t;

extern spi_slave_state_t _data_start_spi_slave;

#ifdef __cplusplus
}
#endif
