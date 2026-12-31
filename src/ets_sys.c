/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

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

uint32_t ets_clk_get_cpu_freq(void)
{
    uint32_t sel = (REG_READ(PCR_SYSCLK_FREQ_QUERY_REG) >> 16) & 3u;

    if (sel == 0u) {
        return (1000000u * ((REG_READ(PCR_SYSCLK_FREQ_QUERY_REG) >> 24) & 0x7Fu))
               / ((REG_READ(PCR_CPU_FREQ_CONF_REG) & 0xFFu) + 1u);
    } else if (sel == 1u) {
        return 96000000u / ((REG_READ(PCR_CPU_FREQ_CONF_REG) & 0xFFu) + 1u);
    } else if (sel == 2u) {
        return 8000000u / ((REG_READ(PCR_CPU_FREQ_CONF_REG) & 0xFFu) + 1u);
    }
    return 64000000u / ((REG_READ(PCR_CPU_FREQ_CONF_REG) & 0xFFu) + 1u);
}
