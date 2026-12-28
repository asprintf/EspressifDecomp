/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -O2 */

#include <stdint.h>
#include "rom_regs.h"

static inline uint32_t read_csr_0x802(void)
{
    uint32_t val;
    __asm__ volatile ("csrrs %0, 0x802, zero" : "=r"(val));
    return val;
}

void ets_update_cpu_frequency(uint32_t ticks_per_us)
{
    REG_WRITE(G_TICKS_PER_US_ADDR, ticks_per_us);
}

uint32_t ets_get_cpu_frequency(void)
{
    return REG_READ(G_TICKS_PER_US_ADDR);
}

void ets_delay_us(uint32_t us)
{
    uint32_t start = read_csr_0x802();
    uint32_t ticks = us * *(uint32_t *)G_TICKS_PER_US_ADDR;
    do {
    } while ((uint32_t)(read_csr_0x802() - start) < ticks);
}
