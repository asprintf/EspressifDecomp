/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "rom_layout.h"

const ets_rom_layout_t ets_rom_layout = {
    .dram0_stack_shared_mem_start = _bss_end_shared_bufs,
    .dram0_rtos_reserved_start = _data_start_uart,
    .stack_sentry = _stack_sentry,
    .stack = __stack,
    .dram_start_usb_reserved_rom = _data_start_uart,
    .dram_end_usb_reserved_rom = _data_start_uart,
    .dram_start_uart_rom = _data_start_uart,
    .dram_end_uart_rom = _data_end_uart,
    .eh_frame_start = _rom_eh_frame_start,
    .eh_frame_hdr_start = _rom_eh_frame_hdr_start,
};

/* The last word of the ROM */
const ets_rom_layout_t *const ets_rom_layout_p = &ets_rom_layout;
