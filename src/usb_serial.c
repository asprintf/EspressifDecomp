/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_data.h"
#include "rom_ext.h"
#include "rom_regs.h"

void usb_serial_device_tx_flush(void)
{
    REG_WRITE(USB_SERIAL_JTAG_EP1_CONF_REG, USB_SERIAL_JTAG_WR_DONE);
}

uint8_t usb_serial_device_rx_one_char_block(void)
{
    while ((REG_READ(USB_SERIAL_JTAG_EP1_CONF_REG) & USB_SERIAL_JTAG_RX_AVAIL) == 0) {
    }
    return (uint8_t)(REG_READ(USB_SERIAL_JTAG_EP1_REG) & 0xFFu);
}

ETS_STATUS usb_serial_device_rx_one_char(uint8_t *p_rx_char)
{
    if ((REG_READ(USB_SERIAL_JTAG_EP1_CONF_REG) & USB_SERIAL_JTAG_RX_AVAIL) == 0) {
        return 1;
    }
    *p_rx_char = (uint8_t)(REG_READ(USB_SERIAL_JTAG_EP1_REG) & 0xFFu);
    return 0;
}

uint32_t usb_serial_device_print_is_enabled(void)
{
    return !ets_efuse_usb_print_is_disabled();
}

uint32_t usb_uart_connected = 1u;

ETS_STATUS usb_serial_device_tx_one_char(uint8_t ch)
{
    if (usb_uart_connected != 0u) {
        int retry = 50;

        while ((REG_READ(USB_SERIAL_JTAG_EP1_CONF_REG) & 2u) == 0u && retry != 0) {
            ets_ops_table_ptr->delay_us(100u);
            retry--;
        }
        if (retry != 0) {
            REG_WRITE(USB_SERIAL_JTAG_EP1_REG, ch);
        } else {
            usb_uart_connected = 0u;
        }
    } else if ((REG_READ(USB_SERIAL_JTAG_EP1_CONF_REG) & 2u) != 0u) {
        usb_uart_connected = 1u;
        REG_WRITE(USB_SERIAL_JTAG_EP1_REG, ch);
    }
    return 0;
}
