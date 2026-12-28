/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_regs.h"

extern int ets_bigint_modcommon(uint32_t start_reg, const uint32_t *z, const uint32_t *x,
                                const uint32_t *y, const uint32_t *m, uint32_t m_dash,
                                uint32_t num_words, uint32_t flag);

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

int ets_bigint_modmult(const uint32_t *z, const uint32_t *x, const uint32_t *y,
                       const uint32_t *m, uint32_t m_dash, uint32_t num_words)
{
    return ets_bigint_modcommon(RSA_MODMULT_START_REG, z, x, y, m, m_dash, 1, num_words);
}

int ets_bigint_modexp(const uint32_t *z, const uint32_t *x, const uint32_t *y,
                      const uint32_t *m, uint32_t m_dash, uint32_t r_inv, uint32_t num_words)
{
    return ets_bigint_modcommon(RSA_MODEXP_START_REG, z, x, y, m, m_dash, r_inv, num_words);
}

void ets_bigint_wait_finish(void)
{
    while (REG_READ(RSA_QUERY_IDLE_REG) != 1) {
    }
    REG_WRITE(RSA_CLEAR_INT_REG, 1);
}
