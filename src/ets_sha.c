/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "rom_regs.h"

#define ETS_SHA_CTX_SIZE  216u
#define ETS_SHA_ERR_PARAM 258

typedef struct {
    uint8_t state_flag;
    uint8_t cached;
    uint8_t pad[2];
    uint32_t mode;
    uint32_t state[8];
    uint8_t rest[ETS_SHA_CTX_SIZE - 40];
} ets_sha_ctx_t;

static const uint8_t s_sha_digest_len[3] = { 20, 28, 32 };
static const uint8_t s_sha_block_len[3] = { 64, 64, 64 };

void ets_sha_enable(void)
{
    REG_SET_BIT(PCR_SHA_CONF_REG, PCR_SHA_CLK_EN);
    REG_CLR_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_RST_EN);
    REG_CLR_BIT(PCR_DS_CONF_REG, PCR_DS_RST_EN);
    REG_CLR_BIT(PCR_ECDSA_CONF_REG, PCR_ECDSA_RST_EN);
    REG_CLR_BIT(PCR_SHA_CONF_REG, PCR_SHA_RST_EN);
    while (!(REG_READ(PCR_SHA_CONF_REG) & PCR_SHA_READY)) {
    }
}

void ets_sha_disable(void)
{
    REG_SET_BIT(PCR_SHA_CONF_REG, PCR_SHA_RST_EN);
    REG_CLR_BIT(PCR_SHA_CONF_REG, PCR_SHA_CLK_EN);
}

int ets_sha_init(ets_sha_ctx_t *ctx, uint32_t type)
{
    if (!ctx || type > 2) {
        return ETS_SHA_ERR_PARAM;
    }
    explicit_bzero(ctx, ETS_SHA_CTX_SIZE);
    ctx->mode = type;
    return 0;
}

int ets_sha_starts(ets_sha_ctx_t *ctx)
{
    if (!ctx) {
        return ETS_SHA_ERR_PARAM;
    }
    ctx->state_flag = 0;
    return 0;
}

void ets_sha_get_state(ets_sha_ctx_t *ctx)
{
    while (REG_READ(SHA_BUSY_REG) != 0) {
    }
    uint32_t len = s_sha_digest_len[ctx->mode] & 0xFCu;
    uint32_t offset = 0;
    while (offset != len) {
        *(uint32_t *)((uint8_t *)ctx->state + offset) = REG_READ(SHA_H_BASE + offset);
        offset += 4u;
    }
    ctx->cached = 1;
}

void ets_sha_clone(ets_sha_ctx_t *dst, const ets_sha_ctx_t *src)
{
    memcpy(dst, src, ETS_SHA_CTX_SIZE);
    if (src->cached) {
        ets_sha_get_state(dst);
        dst->cached = 0;
    }
}

void ets_sha_process(ets_sha_ctx_t *ctx, const uint8_t *block)
{
    uint32_t mode = ctx->mode;
    uint32_t block_len = s_sha_block_len[mode] & 0xFCu;
    REG_WRITE(0x60089000u, mode);
    for (uint32_t i = 0; i != block_len; i += 4u) {
        REG_WRITE(0x60089080u + i, *(const uint32_t *)(block + i));
    }
    while (REG_READ(SHA_BUSY_REG) != 0u) {
    }
    if (ctx->state_flag != 0u && ctx->cached == 0u) {
        uint32_t state_len = s_sha_digest_len[mode] & 0xFCu;
        for (uint32_t i = 0; i != state_len; i += 4u) {
            REG_WRITE(SHA_H_BASE + i, *(const uint32_t *)((const uint8_t *)ctx->state + i));
        }
    }
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if (ctx->state_flag != 0u) {
        REG_WRITE(0x60089014u, 1u);
    } else {
        REG_WRITE(0x60089010u, 1u);
        ctx->state_flag = 1u;
    }
    ctx->cached = 1u;
}
