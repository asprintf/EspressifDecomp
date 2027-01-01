/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"

void ets_bigint_enable(void)
{
    REG_SET_BIT(PCR_RSA_CONF_REG, PCR_RSA_CLK_EN);
    REG_CLR_BIT(PCR_RSA_CONF_REG, PCR_RSA_RST_EN);
    REG_CLR_BIT(PCR_DS_CONF_REG, PCR_DS_RST_EN);
    REG_CLR_BIT(PCR_ECDSA_CONF_REG, PCR_ECDSA_RST_EN);
    REG_CLR_BIT(PCR_RSA_PD_CTRL_REG, PCR_RSA_MEM_PD);
    while (!(REG_READ(PCR_RSA_CONF_REG) & PCR_RSA_READY)) {
    }
    while (REG_READ(RSA_CLEAN_REG) != 1) {
    }
}

void ets_bigint_disable(void)
{
    REG_SET_BIT(PCR_RSA_PD_CTRL_REG, PCR_RSA_MEM_PD);
    REG_SET_BIT(PCR_RSA_CONF_REG, PCR_RSA_RST_EN);
    REG_CLR_BIT(PCR_RSA_CONF_REG, PCR_RSA_CLK_EN);
}

int ets_bigint_modmult(const uint32_t *x, const uint32_t *y, const uint32_t *m,
                       uint32_t m_dash, const uint32_t *rb, uint32_t num_words)
{
    return ets_bigint_modcommon(RSA_MODMULT_START_REG, x, y, m, m_dash, rb, 1, num_words);
}

int ets_bigint_modexp(const uint32_t *x, const uint32_t *y, const uint32_t *m,
                      uint32_t m_dash, const uint32_t *rb, uint32_t constant_time, uint32_t num_words)
{
    return ets_bigint_modcommon(RSA_MODEXP_START_REG, x, y, m, m_dash, rb, constant_time, num_words);
}

void ets_bigint_wait_finish(void)
{
    while (REG_READ(RSA_QUERY_IDLE_REG) != 1) {
    }
    REG_WRITE(RSA_CLEAR_INT_REG, 1);
}

int ets_bigint_getz(uint32_t *out, uint32_t num_words)
{
    if (num_words > 96u) {
        return 1;
    }
    if (!out) {
        return 1;
    }
    for (uint32_t i = 0; i < num_words; i++) {
        out[i] = REG_READ(RSA_Z_BASE + (i * 4u));
    }
    return 0;
}

/* Copies whole words into peripheral memory. */
static inline __attribute__((always_inline)) void write_mem(uint32_t reg, const uint32_t *data, int nbytes)
{
    for (int i = 0; i < nbytes / 4; i++) {
        REG_WRITE(reg + i * 4, data[i]);
    }
}

static inline __attribute__((always_inline)) void write_operands(const uint32_t *x, const uint32_t *y, int nbytes)
{
    write_mem(RSA_X_MEM_REG, x, nbytes);
    write_mem(RSA_Y_MEM_REG, y, nbytes);
}

static inline __attribute__((always_inline)) void write_words(volatile uint32_t *reg, const uint32_t *data, int nbytes)
{
    for (int i = 0; i < nbytes / 4; i++) {
        reg[i] = data[i];
    }
}

int ets_bigint_modcommon(uint32_t start_reg, const uint32_t *x, const uint32_t *y,
                         const uint32_t *m, uint32_t m_dash, const uint32_t *rb,
                         uint32_t const_time, uint32_t num_words)
{
    if (num_words - 1u > 95u) {
        return 1;
    }
    if (!x || !y || !m || !rb) {
        return 1;
    }
    write_operands(x, y, num_words * 4u);
    write_mem(RSA_M_MEM_REG, m, num_words * 4u);
    write_mem(RSA_Z_BASE, rb, num_words * 4u);
    REG_WRITE(RSA_CONSTANT_TIME_REG, const_time);
    REG_WRITE(RSA_M_PRIME_REG, m_dash);
    REG_WRITE(RSA_MODE_REG, num_words - 1u);
    REG_WRITE(start_reg, 1u);
    return 0;
}

__attribute__((optimize("no-tree-dominator-opts")))
int ets_bigint_multiply(const uint32_t *x, const uint32_t *y, uint32_t num_words)
{
    if (num_words - 1u > 47u) {
        return 1;
    }
    if (!x || !y) {
        return 1;
    }
    write_words((volatile uint32_t *)RSA_X_MEM_REG, x, num_words * 4u);
    write_words((volatile uint32_t *)RSA_Z_BASE + num_words, y, num_words * 4u);
    REG_WRITE(RSA_M_PRIME_REG, 0u);
    REG_WRITE(RSA_MODE_REG, (num_words * 2u) - 1u);
    REG_WRITE(RSA_SET_START_MULT_REG, 1u);
    return 0;
}
