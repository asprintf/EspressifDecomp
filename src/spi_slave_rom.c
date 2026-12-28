/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>

bool spi_slave_rom_check_conn(void)
{
    return (*(volatile uint32_t *)(0x60081000u + 164u)) == 0xA5u;
}

void spi_slave_rom_intr_enable(volatile uint32_t *regs)
{
    regs[13] |= (1u << 11);
    regs[13] |= (1u << 8);
    regs[13] |= (1u << 9);
}
