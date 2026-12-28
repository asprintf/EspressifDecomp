/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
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

int usb_serial_device_rx_one_char(uint8_t *p_rx_char)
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

int usb_serial_device_tx_one_char(uint8_t ch)
{
    volatile uint32_t *attached = (volatile uint32_t *)0x4084FEE0u;
    if (*attached == 0u) {
        if ((REG_READ(USB_SERIAL_JTAG_EP1_CONF_REG) & 2u) != 0u) {
            *attached = 1u;
            REG_WRITE(USB_SERIAL_JTAG_EP1_REG, ch);
        }
        return 0;
    }
    int retry = 50;
    void (*const volatile *delay_p)(uint32_t) = (void (*const volatile *)(uint32_t))0x4084FFF8u;
    while ((REG_READ(USB_SERIAL_JTAG_EP1_CONF_REG) & 2u) == 0u) {
        if (retry == 0) {
            *attached = 0u;
            return 0;
        }
        retry--;
        (*delay_p)(100u);
    }
    REG_WRITE(USB_SERIAL_JTAG_EP1_REG, ch);
    return 0;
}
