/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define REG_READ(addr)        (*(volatile uint32_t *)(addr))
#define REG_WRITE(addr, val)  (*(volatile uint32_t *)(addr) = (uint32_t)(val))
#define REG_SET_BIT(addr, b)  REG_WRITE((addr), REG_READ(addr) | (uint32_t)(b))
#define REG_CLR_BIT(addr, b)  REG_WRITE((addr), REG_READ(addr) & ~(uint32_t)(b))

// DRAM tick rate variable used by ets_*_cpu_frequency / ets_delay_us
#define G_TICKS_PER_US_ADDR   0x4084FFB4u

// PCR / AES clock & reset register
#define PCR_AES_CONF_REG      0x600960C4u
#define PCR_AES_RST_EN        (1u << 1)
#define PCR_AES_CLK_EN        (1u << 0)

// DS (Digital Signature) busy register
#define DS_QUERY_BUSY_REG     0x6008CE0Cu

#ifdef __cplusplus
}
#endif
