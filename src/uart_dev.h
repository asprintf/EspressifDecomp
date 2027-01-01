/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* The ROM's UART device state. UartDev is defined in uart.c. */

#pragma once

#include <stdint.h>
#include "rom_ext.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t *buf;
    uint8_t *write_pos;
    uint8_t *read_pos;
} uart_rcv_msg_buff_t;

typedef struct {
    uint32_t baud_rate;
    uint32_t data_bits;
    uint32_t exist_parity;
    uint32_t parity;
    uint32_t stop_bits;
    uint32_t flow_ctrl;
    uint8_t buff_uart_no;
    uint8_t pad[3];
    uart_rcv_msg_buff_t rcv_buff;
    uint8_t rxfifo_full_thrhd;
    uint8_t pad2[3];
    uint32_t rcv_state;
    uint32_t tx_wait;
    uint32_t rcv_tmp;
} uart_device_t;

extern uart_device_t UartDev;

typedef struct {
    uint32_t pad[2];
    uint32_t baud_rate;
} uart_dev_info_t;

typedef struct {
    uint32_t pad[2];
    uint32_t param0;
    uint32_t param1;
} uart_cmd_info_t;

/*
 * Power-glitch counter check. The compiler cloned it once per translation unit,
 * so the ROM symbol carries a numeric suffix.
 */
void check_cond_uart_dwnld(void) __asm__("check_condCOUNTER.5223");

/* SLIP framing of the download protocol */
#define SLIP_END        0xC0
#define SLIP_ESC        0xDB
#define SLIP_ESC_END    0xDC
#define SLIP_ESC_ESC    0xDD

ETS_STATUS uart_tx_one_char2(uint8_t ch);
int recv_packet(uint8_t *p, int len, int is_sync);
int RcvMsg(uint8_t *p, int len, int is_sync);
void *GetUartDevice(void);
ETS_STATUS uart_rx_readbuff(uart_rcv_msg_buff_t *p_rcv_buff, uint8_t *p_data);
void uart_buff_switch(uint32_t uart_no);
ETS_STATUS SendMsg(const uint8_t *p, int len);
uint32_t uart_baudrate_detect(uint32_t uart_no, int is_sync);
void uart_div_modify(uint32_t uart_no, uint32_t div);

#ifdef __cplusplus
}
#endif
