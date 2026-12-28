/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_regs.h"

uint32_t ds_wait_idle(void)
{
    int timeout = 1000;
    while (REG_READ(DS_QUERY_BUSY_REG) != 0 && timeout != 0) {
        timeout--;
    }
    return timeout != 0;
}

void ets_ds_enable(void)
{
    REG_SET_BIT(PCR_DS_CONF_REG, PCR_DS_CLK_EN);
    REG_SET_BIT(PCR_DS_CONF_REG, PCR_DS_RST_EN);
    REG_CLR_BIT(PCR_DS_CONF_REG, PCR_DS_RST_EN);
    while (!(REG_READ(PCR_DS_CONF_REG) & PCR_DS_READY)) {
    }
}

void ets_ds_disable(void)
{
    REG_SET_BIT(PCR_DS_CONF_REG, PCR_DS_RST_EN);
    REG_CLR_BIT(PCR_DS_CONF_REG, PCR_DS_CLK_EN);
}

uint32_t ets_ds_is_busy(void)
{
    return REG_READ(DS_QUERY_BUSY_REG) != 0;
}

typedef struct {
    uint32_t rsa_length;
} ets_ds_data_t;

int ets_ds_finish_sign(void *signature, const ets_ds_data_t *data)
{
    int ret = 1;
    while (REG_READ(DS_QUERY_BUSY_REG) != 0u) {
    }
    if (!data || !signature) {
        goto cleanup;
    }
    uint32_t rsa_len = data->rsa_length;
    if (rsa_len > 95u) {
        return 1;
    }
    uint32_t check = REG_READ(0x6008CE14u);
    ret = 4;
    if ((check & 1u) != 0u) {
        goto cleanup;
    }
    ret = (int)(check & 2u);
    if (ret != 0) {
        ret = 3;
    }
    uint32_t nbytes = (rsa_len + 1u) * 4u;
    for (uint32_t i = 0u; i != nbytes; i += 4u) {
        *(uint32_t *)((uint8_t *)signature + i) = REG_READ(0x6008CA00u + i);
    }
cleanup:
    REG_WRITE(0x6008CE08u, 1u);
    ds_wait_idle();
    return ret;
}
