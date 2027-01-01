/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once

/* Where the ROM keeps its RAM. The first eight fields are those of ets_rom_layout_t in ESP-IDF. */
typedef struct {
    void *dram0_stack_shared_mem_start;
    void *dram0_rtos_reserved_start;
    void *stack_sentry;
    void *stack;
    void *dram_start_usb_reserved_rom;
    void *dram_end_usb_reserved_rom;
    void *dram_start_uart_rom;
    void *dram_end_uart_rom;
    void *eh_frame_start;
    void *eh_frame_hdr_start;
} ets_rom_layout_t;

extern const ets_rom_layout_t ets_rom_layout;
extern const ets_rom_layout_t *const ets_rom_layout_p;

/* Addresses that the linker script of the ROM defines */
extern char _bss_end_shared_bufs[];
extern char _data_start_uart[];
extern char _data_end_uart[];
extern char _stack_sentry[];
extern char __stack[];
extern char _rom_eh_frame_start[];
extern char _rom_eh_frame_hdr_start[];
