/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_regs.h"

extern void uart_hal_clr_intsts_mask(uint32_t uart_no, uint32_t mask);
extern void uart_hal_enable_intr_mask(uint32_t uart_no, uint32_t mask);
extern void uart_hal_disable_intr_mask(uint32_t uart_no, uint32_t mask);
extern void uart_hal_clk_set_div(uint32_t uart_no, uint32_t div);
extern void uart_hal_txfifo_rst(uint32_t uart_no);
extern void uart_hal_rxfifo_rst(uint32_t uart_no);
extern uint32_t uart_hal_get_txfifo_count(uint32_t uart_no);
extern uint32_t uart_hal_get_rxfifo_count(uint32_t uart_no);
extern uint32_t uart_hal_get_fsm_status(uint32_t uart_no);
extern void uart_hal_write_fifo(uint32_t uart_no, uint8_t ch);
extern uint8_t uart_hal_read_fifo(uint32_t uart_no);
extern void esprv_intc_int_set_type(int intr, int type);
extern void esprv_intc_int_set_priority(int intr, int priority);
extern void uart_serial_init(uint32_t uart_no);
extern void uart_serial_config(uint32_t uart_no);
extern void ets_set_printf_channel(uint8_t ch);
extern uint32_t uart_serial_baudrate_detect(uint32_t uart_no);
extern uint32_t usb_serial_device_print_is_enabled(void);
extern int usb_serial_device_tx_one_char(uint8_t ch);
extern void usb_serial_device_tx_flush(void);
extern uint8_t usb_serial_device_rx_one_char_block(void);
extern int usb_serial_device_rx_one_char(uint8_t *p_rx_char);
extern void uart_serial_rx_isr_handler(void *arg);

void uart_serial_intr_config(uint32_t uart_no)
{
    uart_hal_clr_intsts_mask(uart_no, 0xFFFFFFFFu);
    uart_hal_enable_intr_mask(uart_no, 1u);
    if (uart_no == 0) {
        REG_WRITE(INTERRUPT_UART0_REG, 5u);
        esprv_intc_int_set_type(5, 0);
        esprv_intc_int_set_priority(5, 1);
    }
}

void uart_serial_div_modify(uint32_t uart_no, uint32_t div)
{
    uart_hal_clk_set_div(uart_no, div);
    uart_hal_txfifo_rst(uart_no);
    uart_hal_rxfifo_rst(uart_no);
}

int uart_serial_tx_one_char(uint32_t uart_no, uint8_t ch)
{
    while (uart_hal_get_txfifo_count(uart_no) >= 128u) {
    }
    uart_hal_write_fifo(uart_no, ch);
    return 0;
}

void uart_serial_tx_flush(uint32_t uart_no)
{
    while (uart_hal_get_txfifo_count(uart_no) != 0) {
    }
}

void uart_serial_tx_idle(uint32_t uart_no)
{
    while (uart_hal_get_txfifo_count(uart_no) != 0) {
    }
    while (uart_hal_get_fsm_status(uart_no) != 0) {
    }
}

uint8_t uart_serial_rx_one_char_block(uint32_t uart_no)
{
    while (uart_hal_get_rxfifo_count(uart_no) == 0) {
    }
    return uart_hal_read_fifo(uart_no);
}

int uart_serial_rx_one_char(uint32_t uart_no, uint8_t *p_rx_char)
{
    if (uart_hal_get_rxfifo_count(uart_no) == 0) {
        return 1;
    }
    *p_rx_char = uart_hal_read_fifo(uart_no);
    return 0;
}

void uart_serial_rx_intr_disable(uint32_t uart_no)
{
    uart_hal_clr_intsts_mask(uart_no, 0xFFFFFFFFu);
    uart_hal_disable_intr_mask(uart_no, 1u);
}

void uart_serial_rx_intr_enable(uint32_t uart_no)
{
    uart_hal_clr_intsts_mask(uart_no, 0xFFFFFFFFu);
    uart_hal_enable_intr_mask(uart_no, 1u);
}

void Uart_Init(uint32_t uart_no)
{
    if (uart_no > 1u) {
        return;
    }
    uart_serial_init(uart_no);
    uart_serial_config(uart_no);
    uart_serial_intr_config(uart_no);
}

void uart_tx_switch(uint8_t uart_no)
{
    ets_set_printf_channel(uart_no);
}

uint32_t uart_baudrate_detect(uint32_t uart_no)
{
    if (uart_no > 1u) {
        return 1;
    }
    return uart_serial_baudrate_detect(uart_no);
}

void uart_div_modify(uint32_t uart_no, uint32_t div)
{
    if (uart_no > 1u) {
        return;
    }
    uart_serial_div_modify(uart_no, div);
}

int uart_tx_one_char3(uint8_t ch)
{
    int ret = 0;
    if (usb_serial_device_print_is_enabled()) {
        ret = usb_serial_device_tx_one_char(ch);
        if (ch == '\n') {
            usb_serial_device_tx_flush();
        }
    }
    return ret;
}

void uart_tx_flush(uint32_t uart_no)
{
    if (uart_no == 3u) {
        usb_serial_device_tx_flush();
    } else if (uart_no <= 1u) {
        uart_serial_tx_flush(uart_no);
    }
}

void uart_tx_send_queued_data(uint32_t uart_no)
{
    if (uart_no == 3u) {
        usb_serial_device_tx_flush();
    }
}

void uart_tx_wait_idle(uint32_t uart_no)
{
    if (uart_no > 1u) {
        return;
    }
    uart_serial_tx_idle(uart_no);
}

uint8_t uart_rx_one_char_block(void)
{
    uint8_t ch = *(volatile uint8_t *)G_PRINTF_CHANNEL_ADDR;
    if (ch == 3u) {
        return usb_serial_device_rx_one_char_block();
    }
    return uart_serial_rx_one_char_block(ch);
}

int uart_rx_one_char(uint8_t *p_rx_char)
{
    uint8_t ch = *(volatile uint8_t *)G_PRINTF_CHANNEL_ADDR;
    if (ch == 3u) {
        return usb_serial_device_rx_one_char(p_rx_char);
    }
    return uart_serial_rx_one_char(ch, p_rx_char);
}

void uart_rx_intr_handler(void *arg)
{
    uart_serial_rx_isr_handler(arg);
}
