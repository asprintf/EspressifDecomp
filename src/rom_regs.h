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

// PCR clock & reset registers
#define PCR_AES_CONF_REG      0x600960C4u
#define PCR_AES_RST_EN        (1u << 1)
#define PCR_AES_CLK_EN        (1u << 0)
#define PCR_AES_READY         (1u << 2)

#define PCR_DS_CONF_REG       0x600960DCu
#define PCR_DS_RST_EN         (1u << 1)
#define PCR_DS_CLK_EN         (1u << 0)

// AES peripheral registers
#define AES_KEY_BASE          0x60088000u
#define AES_TEXT_IN_BASE      0x60088020u
#define AES_TEXT_OUT_BASE     0x60088030u
#define AES_MODE_REG          0x60088040u
#define AES_TRIGGER_REG       0x60088048u
#define AES_STATE_REG         0x6008804Cu

// RSA / BigInt peripheral registers
#define RSA_QUERY_IDLE_REG    0x6008A818u
#define RSA_CLEAR_INT_REG     0x6008A81Cu

// DS (Digital Signature) registers
#define DS_QUERY_BUSY_REG     0x6008CE0Cu

#ifdef __cplusplus
}
#endif
