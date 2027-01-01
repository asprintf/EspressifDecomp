/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "rom_regs.h"

__attribute__((noinline))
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

/* The encrypted RSA parameters. */
typedef struct {
    uint32_t rsa_length;
    uint32_t iv[4];
    uint8_t c[384 + 384 + 384 + 48];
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
        *(uint32_t *)((uint8_t *)signature + i) = REG_READ(DS_Z_MEM + i);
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


static const ets_ds_mem_block_t s_ds_blocks[4] = {
    { (void *)DS_Y_MEM, 384u },
    { (void *)DS_M_MEM, 384u },
    { (void *)DS_RB_MEM, 384u },
    { (void *)DS_BOX_MEM, 48u },
};

ETS_STATUS ets_ds_start_sign(const void *message, const ets_ds_data_t *data)
{
    if (!data || !message) {
        return ETS_FAILED;
    }
    int rsa_len = data->rsa_length;
    if ((uint32_t)rsa_len > 95u) {
        return ETS_FAILED;
    }
    REG_WRITE(DS_SET_START_REG, 1u);
    if (!ds_wait_idle()) {
        goto no_key;
    }
    ETS_STATUS ret = REG_READ(DS_QUERY_KEY_WRONG_REG);
    if (ret != ETS_OK) {
        goto no_key;
    }

    ets_ds_mem_block_t blocks[4];
    memcpy(blocks, s_ds_blocks, sizeof(blocks));
    const uint8_t *src = data->c;
    for (int i = 0; i < 4; i++) {
        size_t len = blocks[i].len;
        memcpy(blocks[i].dst, src, len);
        src += len;
    }
    REG_WRITE(DS_IV_MEM, data->iv[0]);
    REG_WRITE((DS_IV_MEM + 4u), data->iv[1]);
    REG_WRITE((DS_IV_MEM + 8u), data->iv[2]);
    REG_WRITE((DS_IV_MEM + 12u), data->iv[3]);
    int nbytes = (rsa_len + 1) * 4;
    for (int i = 0; i != nbytes; i += 4) {
        REG_WRITE(DS_X_MEM + i, *(const uint32_t *)((const uint8_t *)message + i));
    }
    REG_WRITE(DS_SET_CONTINUE_REG, 1u);
    return ret;

no_key:
    REG_WRITE(DS_SET_FINISH_REG, 1u);
    ds_wait_idle();
    return 2;
}

/* The plaintext RSA parameters given to ets_ds_encrypt_params(). */
typedef struct {
    uint32_t y[96];
    uint32_t m[96];
    uint32_t rb[96];
    uint32_t m_prime;
    uint32_t length;
} ets_ds_p_data_t;

/* What gets encrypted: the parameters with a digest over them and the IV, and PKCS#7 padding. */
typedef struct {
    uint32_t y[96];
    uint32_t m[96];
    uint32_t rb[96];
    uint8_t digest[32];
    uint32_t m_prime;
    uint32_t length;
    uint8_t padding[8];
} ets_ds_plain_t;

#define ETS_DS_KEY_AES  1
#define SHA2_256        2

/* HMAC-SHA256 of one 32-byte message with a 32-byte key. The inner digest replaces the message. */
static inline void ds_hmac_sha256(const uint8_t *key, uint8_t *message, uint8_t *mac)
{
    uint8_t pad[64];
    uint8_t ctx[216];
    size_t i;

    memcpy(pad, key, 32);
    for (i = 0; i < 32; i++) {
        pad[i] = key[i] ^ 0x36;
    }
    for (; i < 64; i++) {
        pad[i] = 0x36;
    }
    ets_sha_init(ctx, SHA2_256);
    ets_sha_update(ctx, pad, 64, 0);
    ets_sha_update(ctx, message, 32, 0);
    ets_sha_finish(ctx, message);
    for (i = 0; i < 32; i++) {
        pad[i] = key[i] ^ 0x5C;
    }
    for (; i < 64; i++) {
        pad[i] = 0x5C;
    }
    ets_sha_init(ctx, SHA2_256);
    ets_sha_update(ctx, pad, 64, 0);
    ets_sha_update(ctx, message, 32, 0);
    ets_sha_finish(ctx, mac);
}

int ets_ds_encrypt_params(ets_ds_data_t *data, const void *iv, const ets_ds_p_data_t *p_data,
                          const void *key, uint32_t key_type)
{
    uint8_t digest[32];
    uint8_t aes_key[32];
    ets_ds_plain_t plain;

    if (!data || !iv || !p_data || !key) {
        return 1;
    }
    if (key_type > ETS_DS_KEY_AES || p_data->length > 95) {
        return 1;
    }
    {
        uint8_t ctx[216];
        ets_sha_init(ctx, SHA2_256);
        ets_sha_update(ctx, p_data->y, sizeof(p_data->y), 0);
        ets_sha_update(ctx, p_data->m, sizeof(p_data->m), 0);
        ets_sha_update(ctx, p_data->rb, sizeof(p_data->rb), 0);
        ets_sha_update(ctx, &p_data->m_prime, sizeof(p_data->m_prime), 0);
        ets_sha_update(ctx, &p_data->length, sizeof(p_data->length), 0);
        ets_sha_update(ctx, iv, 16, 0);
        ets_sha_finish(ctx, digest);
    }
    memcpy(plain.y, p_data->y, sizeof(plain.y));
    memcpy(plain.m, p_data->m, sizeof(plain.m));
    memcpy(plain.rb, p_data->rb, sizeof(plain.rb));
    memcpy(plain.digest, digest, sizeof(plain.digest));
    memcpy(&plain.m_prime, &p_data->m_prime, sizeof(plain.m_prime));
    memcpy(&plain.length, &p_data->length, sizeof(plain.length));
    ((uint32_t *)plain.padding)[0] = 0x08080808;
    ((uint32_t *)plain.padding)[1] = 0x08080808;

    if (key_type == ETS_DS_KEY_AES) {
        memcpy(aes_key, key, sizeof(aes_key));
    } else {
        /* HMAC key: the AES key is the HMAC of 32 bytes of 0xFF, as the peripheral derives it */
        uint8_t ones[32];
        memset(ones, 0xFF, sizeof(ones));
        ds_hmac_sha256((const uint8_t *)key, ones, aes_key);
    }

    /* AES-256-CBC */
    uint8_t block[16];
    data->rsa_length = p_data->length;
    memcpy(data->iv, iv, sizeof(data->iv));
    memcpy(block, iv, sizeof(block));
    ets_aes_setkey(AES_ENC, aes_key, AES256);
    uint8_t *out = data->c;
    const uint8_t *in = (const uint8_t *)&plain;
    for (uint32_t off = 0; off < sizeof(data->c); off += 16) {
        for (int i = 0; i < 16; i++) {
            block[i] ^= in[i];
        }
        ets_aes_block(block, block);
        memcpy(out, block, 16);
        in += 16;
        out += 16;
    }
    explicit_bzero(&plain, sizeof(plain));
    explicit_bzero(digest, sizeof(digest));
    explicit_bzero(aes_key, sizeof(aes_key));
    return 0;
}
