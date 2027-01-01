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

void ets_aes_enable(void)
{
    REG_SET_BIT(PCR_AES_CONF_REG, PCR_AES_CLK_EN);
    REG_CLR_BIT(PCR_AES_CONF_REG, PCR_AES_RST_EN);
    REG_CLR_BIT(PCR_DS_CONF_REG, PCR_DS_RST_EN);
    while (!(REG_READ(PCR_AES_CONF_REG) & PCR_AES_READY)) {
    }
}

void ets_aes_disable(void)
{
    REG_SET_BIT(PCR_AES_CONF_REG, PCR_AES_RST_EN);
    REG_CLR_BIT(PCR_AES_CONF_REG, PCR_AES_CLK_EN);
}

ETS_STATUS ets_aes_setkey(enum AES_TYPE type, const void *key, enum AES_BITS bits)
{
    if (!key) {
        return ETS_FAILED;
    }
    if ((bits != AES128 && bits != AES256) || type > AES_DEC) {
        return ETS_FAILED;
    }

    int key_bytes = ((int)bits + 2) * 8;
    uint32_t mode = bits;
    if (type == AES_DEC) {
        mode |= 4;
    }
    REG_WRITE(AES_MODE_REG, mode);
    for (unsigned i = 0; i < key_bytes / 4; i++) {
        REG_WRITE(AES_KEY_BASE + i * 4, ((const uint32_t *)key)[i]);
    }
    return ETS_OK;
}

int ets_aes_setkey_enc(const void *key, enum AES_BITS bits)
{
    return ets_aes_setkey(AES_ENC, key, bits);
}

int ets_aes_setkey_dec(const void *key, enum AES_BITS bits)
{
    return ets_aes_setkey(AES_DEC, key, bits);
}

void ets_aes_block(const void *input, void *output)
{
    const uint32_t *in = (const uint32_t *)input;
    uint32_t *out = (uint32_t *)output;

    REG_WRITE(AES_TEXT_IN_BASE + 0x0, in[0]);
    REG_WRITE(AES_TEXT_IN_BASE + 0x4, in[1]);
    REG_WRITE(AES_TEXT_IN_BASE + 0x8, in[2]);
    REG_WRITE(AES_TEXT_IN_BASE + 0xC, in[3]);
    REG_WRITE(AES_TRIGGER_REG, 1);
    while (REG_READ(AES_STATE_REG) != 0) {
    }
    out[0] = REG_READ(AES_TEXT_OUT_BASE + 0x0);
    out[1] = REG_READ(AES_TEXT_OUT_BASE + 0x4);
    out[2] = REG_READ(AES_TEXT_OUT_BASE + 0x8);
    out[3] = REG_READ(AES_TEXT_OUT_BASE + 0xC);
}
