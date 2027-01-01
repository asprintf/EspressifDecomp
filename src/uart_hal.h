/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void uart_ll_update(uint32_t uart_no);
void uart_hal_clr_intsts_mask(uint32_t uart_no, uint32_t mask);
void uart_hal_enable_intr_mask(uint32_t uart_no, uint32_t mask);
void uart_hal_disable_intr_mask(uint32_t uart_no, uint32_t mask);
uint32_t uart_hal_get_intsts_mask(uint32_t uart_no, uint32_t mask);
void uart_hal_enable_autobaud(uint32_t uart_no);
void uart_hal_disable_autobaud(uint32_t uart_no);
uint32_t uart_hal_get_autobaud_sts(uint32_t uart_no);
void uart_hal_enable_glitch_filter(uint32_t uart_no);
void uart_hal_set_glitch_filter(uint32_t uart_no, uint32_t filt);
uint32_t uart_hal_get_rxd_edge_cnt(uint32_t uart_no);
uint32_t uart_hal_get_low_pulse_cnt(uint32_t uart_no);
uint32_t uart_hal_get_high_pulse_cnt(uint32_t uart_no);
void uart_hal_txfifo_rst(uint32_t uart_no);
void uart_hal_rxfifo_rst(uint32_t uart_no);
void uart_hal_set_rx_stop_err(uint32_t uart_no);
uint32_t uart_hal_get_txfifo_count(uint32_t uart_no);
uint32_t uart_hal_get_rxfifo_count(uint32_t uart_no);
void uart_hal_core_rst(uint32_t uart_no, uint32_t reset);
void uart_hal_clk_enable(uint32_t uart_no);
void uart_hal_clk_set_div(uint32_t uart_no, uint32_t div);
void uart_hal_clk_source_sel(uint32_t uart_no, uint32_t src);
void uart_hal_set_parity(uint32_t uart_no, uint32_t parity);
void uart_hal_set_stop_bits_num(uint32_t uart_no, uint32_t stop_bits);
void uart_hal_set_data_bits_num(uint32_t uart_no, uint32_t data_bits);
void uart_hal_set_rxfifo_trigger(uint32_t uart_no, uint32_t thr);
void uart_hal_write_fifo(uint32_t uart_no, uint8_t ch);
uint8_t uart_hal_read_fifo(uint32_t uart_no);
uint32_t uart_hal_get_fsm_status(uint32_t uart_no);
void uart_hal_gpio_tx_config(uint32_t uart_no, uint32_t gpio_num);
void uart_hal_gpio_rx_config(uint32_t uart_no, uint32_t gpio_num);

#ifdef __cplusplus
}
#endif
