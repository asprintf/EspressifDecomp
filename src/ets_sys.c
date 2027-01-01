/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <stdint.h>
#include "rom_data.h"
#include "rom_regs.h"

uint32_t s_ticks_per_us = 32u;

static inline uint32_t read_csr_0x802(void)
{
    uint32_t val;
    __asm__ volatile ("csrrs %0, 0x802, zero" : "=r"(val));
    return val;
}

void ets_update_cpu_frequency(uint32_t ticks_per_us)
{
    s_ticks_per_us = ticks_per_us;
}

uint32_t ets_get_cpu_frequency(void)
{
    return s_ticks_per_us;
}

void ets_delay_us(uint32_t us)
{
    uint32_t start = read_csr_0x802();
    uint32_t ticks = us * s_ticks_per_us;
    do {
    } while ((uint32_t)(read_csr_0x802() - start) < ticks);
}

const struct ets_ops ets_ops_default_table = {
    .delay_us = ets_delay_us,
};

const struct ets_ops *ets_ops_table_ptr = &ets_ops_default_table;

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
