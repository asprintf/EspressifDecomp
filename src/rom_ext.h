/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Crypto / ROM helpers not yet reconstructed
void ets_sha_enable(void);
int ets_bigint_modcommon(uint32_t start_reg, const uint32_t *z, const uint32_t *x,
                         const uint32_t *y, const uint32_t *m, uint32_t m_dash,
                         uint32_t num_words, uint32_t flag);
uint32_t crc32_le(uint32_t crc, uint8_t const *buf, uint32_t len);
void explicit_bzero(void *s, size_t n);

// UART / USB serial / printf helpers not yet reconstructed
void uart_serial_init(uint32_t uart_no);
void uart_serial_config(uint32_t uart_no);
void ets_set_printf_channel(uint8_t ch);
uint32_t uart_serial_baudrate_detect(uint32_t uart_no);
uint32_t usb_serial_device_print_is_enabled(void);
int usb_serial_device_tx_one_char(uint8_t ch);
void usb_serial_device_tx_flush(void);
uint8_t usb_serial_device_rx_one_char_block(void);
int usb_serial_device_rx_one_char(uint8_t *p_rx_char);
void uart_serial_rx_isr_handler(void *arg);

// eFuse / SPI flash helpers not yet reconstructed
uint32_t ets_efuse_usb_print_is_disabled(void);
void Wait_SPI_Idle(void *flashchip);
void _SPI_write_enable(void);
int esp_rom_spiflash_read_user_cmd(uint32_t *status, uint8_t cmd);

#ifdef __cplusplus
}
#endif
