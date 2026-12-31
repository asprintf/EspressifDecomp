/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include <string.h>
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
    uint32_t check = REG_READ(DS_QUERY_CHECK_REG);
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
    REG_WRITE(DS_SET_FINISH_REG, 1u);
    ds_wait_idle();
    return ret;
}

typedef struct {
    void *dst;
    uint32_t len;
} ets_ds_mem_block_t;

typedef struct {
    uint32_t rsa_length;
    uint32_t iv[4];
    uint8_t c[384 + 384 + 384 + 48];
} ets_ds_start_data_t;

static const ets_ds_mem_block_t s_ds_blocks[4] = {
    { (void *)DS_Y_MEM, 384u },
    { (void *)DS_M_MEM, 384u },
    { (void *)DS_RB_MEM, 384u },
    { (void *)DS_BOX_MEM, 48u },
};

int ets_ds_start_sign(const void *message, const ets_ds_start_data_t *data)
{
    int ret = 1;
    if (!data || !message) {
        return ret;
    }
    uint32_t rsa_len = data->rsa_length;
    if (rsa_len > 95u) {
        return ret;
    }
    REG_WRITE(DS_SET_START_REG, 1u);
    if (ds_wait_idle() == 0u || REG_READ(DS_QUERY_KEY_WRONG_REG) != 0u) {
        REG_WRITE(DS_SET_FINISH_REG, 1u);
        ds_wait_idle();
        return 2;
    }
    ets_ds_mem_block_t blocks[4];
    memcpy(blocks, s_ds_blocks, sizeof(blocks));
    const uint8_t *src = data->c;
    for (uint32_t i = 0; i < 4u; i++) {
        memcpy(blocks[i].dst, src, blocks[i].len);
        src += blocks[i].len;
    }
    REG_WRITE(DS_IV_MEM, data->iv[0]);
    REG_WRITE((DS_IV_MEM + 4u), data->iv[1]);
    REG_WRITE((DS_IV_MEM + 8u), data->iv[2]);
    REG_WRITE((DS_IV_MEM + 12u), data->iv[3]);
    uint32_t nbytes = (rsa_len + 1u) * 4u;
    for (uint32_t i = 0u; i != nbytes; i += 4u) {
        REG_WRITE(DS_X_MEM + i, *(const uint32_t *)((const uint8_t *)message + i));
    }
    REG_WRITE(DS_SET_CONTINUE_REG, 1u);
    return 0;
}
