/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "ets_intr.h"
#include "rom_ext.h"
#include "rom_regs.h"
#include "uart_hal.h"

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
    int ret = usb_serial_device_print_is_enabled();
    if (ret != 0) {
        ret = usb_serial_device_tx_one_char(ch);
        if (ch == '\n') {
            usb_serial_device_tx_flush();
        }
        return ret;
    }
    return 0;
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
    uint32_t ch = *(const uint8_t *)G_UART_RX_CHAN_ADDR;
    if (ch == 3u) {
        return usb_serial_device_rx_one_char_block();
    }
    return uart_serial_rx_one_char_block(ch);
}

int uart_rx_one_char(uint8_t *p_rx_char)
{
    uint32_t ch = *(const uint8_t *)G_UART_RX_CHAN_ADDR;
    if (ch == 3u) {
        return usb_serial_device_rx_one_char(p_rx_char);
    }
    return uart_serial_rx_one_char(ch, p_rx_char);
}

void uart_rx_intr_handler(void *arg)
{
    uart_serial_rx_isr_handler(arg);
}

void *GetUartDevice(void)
{
    return (void *)0x4084FEE4u;
}

void uartAttach(void *rx_fn, uint32_t uart_no)
{
    uart_serial_param_attach(rx_fn, uart_no);
}

typedef struct {
    uint32_t pad[2];
    uint32_t baud_rate;
} uart_dev_info_t;

int UartConnectProc(const uart_dev_info_t *dev, uint32_t *out_zero, uint32_t *out_baud)
{
    *out_baud = dev->baud_rate;
    *out_zero = 0u;
    return 0;
}

int uart_tx_one_char2(uint8_t ch)
{
    uint32_t chan = *(const uint8_t *)G_UART_RX_CHAN_ADDR;
    if (chan == 3u) {
        int ret = usb_serial_device_tx_one_char(ch);
        if (ch == '\n') {
            usb_serial_device_tx_flush();
        }
        return ret;
    }
    if (chan <= 1u) {
        uart_serial_tx_one_char(chan, ch);
    }
    return 0;
}

typedef struct {
    uint8_t *buf;
    uint8_t *write_pos;
    uint8_t *read_pos;
} uart_rcv_msg_buff_t;

int uart_rx_readbuff(uart_rcv_msg_buff_t *p_rcv_buff, uint8_t *p_data)
{
    uint32_t chan = *(const uint8_t *)G_UART_RX_CHAN_ADDR;
    if (chan == 3u) {
        return usb_serial_device_rx_one_char(p_data);
    }
    if (p_rcv_buff->write_pos == p_rcv_buff->read_pos) {
        return 1;
    }
    *p_data = *p_rcv_buff->read_pos;
    uint8_t *next = p_rcv_buff->read_pos + 1;
    p_rcv_buff->read_pos = next;
    if (next == p_rcv_buff->buf + 0x800u) {
        p_rcv_buff->read_pos = p_rcv_buff->buf;
    }
    return 0;
}

void uart_buff_switch(uint8_t uart_no)
{
    if (uart_no > 1u) {
        uart_serial_rx_intr_disable(0u);
    }
    uint8_t ch;
    while (uart_rx_readbuff((uart_rcv_msg_buff_t *)0x4084FF00u, &ch) == 0) {
    }
    uint8_t *dev = (uint8_t *)0x4084FEE4u;
    *(uint32_t *)(dev + 44) = 0u;
    dev[24] = uart_no;
    if (uart_no <= 1u) {
        uart_serial_rx_intr_enable(uart_no);
    }
}

int SendMsg(const uint8_t *p, int len)
{
    send_packet(p, len);
    return 0;
}

int RcvMsg(uint8_t *p, int len)
{
    return recv_packet(p, len) == 0;
}

typedef struct {
    uint32_t pad[2];
    uint32_t param0;
    uint32_t param1;
} uart_cmd_info_t;

int UartSpiAttachProc(const uart_cmd_info_t *dev, uint32_t *out_zero)
{
    spi_flash_attach(dev->param0, dev->param1 != 0u);
    *out_zero = 0u;
    return 0;
}

int UartSetBaudProc(const uart_cmd_info_t *dev, uint32_t *out_zero, uint32_t *out_baud)
{
    uint32_t flag = dev->param1 & 0xFFu;
    uint32_t baud = dev->param0;
    if (flag != 0u) {
        *out_baud = baud;
    } else {
        *out_baud = 512000000u / baud;
    }
    *out_zero = 0u;
    return 0;
}

int uart_tx_one_char(uint8_t ch)
{
    uint32_t chan = ets_get_printf_channel();
    int usb_en = usb_serial_device_print_is_enabled();
    if (chan == 3u) {
        if (usb_en != 0) {
            int ret = usb_serial_device_tx_one_char(ch);
            if (ch == '\n') {
                usb_serial_device_tx_flush();
            }
            return ret;
        }
        return usb_en;
    }
    if (chan <= 1u) {
        uart_serial_tx_one_char(chan, ch);
    }
    return 0;
}

int UartRxString(uint8_t *str, uint8_t max_len)
{
    uint8_t *start = str;
    uint32_t bias = 1u - (uintptr_t)start;
    while ((uint8_t)((uintptr_t)str + bias) < max_len) {
        while (uart_rx_one_char(str) == 1) {
        }
        if (*str == '\n' || *str == '\r') {
            break;
        }
        str++;
    }
    str[1] = 0u;
    return 0;
}

int UartGetCmdLn(uint8_t *buf)
{
    uint32_t *state = (uint32_t *)(0x4084FEE4u + 44u);
    if (*state != 2u) {
        return 1;
    }
    uint8_t ch;
    while (uart_rx_readbuff((uart_rcv_msg_buff_t *)0x4084FF00u, &ch) == 0) {
        *buf++ = ch;
    }
    *buf = 0u;
    *state = 0u;
    return 0;
}
