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
    uint32_t state[16];
    uint8_t buffer[128];
    uint32_t total[4];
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

int ets_sha_init(void *ctx_ptr, uint32_t type)
{
    ets_sha_ctx_t *ctx = (ets_sha_ctx_t *)ctx_ptr;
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

void ets_sha_update(void *ctx_ptr, const void *input_ptr, uint32_t ilen, int keep)
{
    ets_sha_ctx_t *ctx = (ets_sha_ctx_t *)ctx_ptr;
    const uint8_t *input = (const uint8_t *)input_ptr;
    uint32_t bsize = s_sha_block_len[ctx->mode];
    uint32_t left = (ctx->total[0] >> 3) & (bsize - 1u);
    uint32_t bits = ilen * 8u;
    ctx->total[0] += bits;
    if (ctx->total[0] < bits) {
        if (++ctx->total[1] == 0u) {
            if (++ctx->total[2] == 0u) {
                ctx->total[3]++;
            }
        }
    }
    if (left != 0u) {
        uint32_t fill = bsize - left;
        if (ilen >= fill) {
            memcpy(ctx->buffer + left, input, fill);
            ets_sha_process(ctx, ctx->buffer);
            input += fill;
            ilen -= fill;
            left = 0u;
        }
    }
    while (ilen >= s_sha_block_len[ctx->mode]) {
        ets_sha_process(ctx, input);
        uint32_t step = s_sha_block_len[ctx->mode];
        input += step;
        ilen -= step;
    }
    if (ilen != 0u) {
        memcpy(ctx->buffer + left, input, ilen);
    }
    if (keep != 0 && ctx->cached != 0u) {
        ets_sha_get_state(ctx);
    }
}

static const uint8_t s_sha_padding[64] = { 0x80 };

static inline uint32_t sha_bswap32(uint32_t v)
{
    return (v << 24) | ((v << 8) & 0x00FF0000u) | ((v >> 8) & 0x0000FF00u) | (v >> 24);
}

int ets_sha_finish(void *ctx_ptr, uint8_t *output)
{
    ets_sha_ctx_t *ctx = (ets_sha_ctx_t *)ctx_ptr;
    uint32_t msg_len[2];
    msg_len[0] = sha_bswap32(ctx->total[1]);
    msg_len[1] = sha_bswap32(ctx->total[0]);
    uint8_t last = (uint8_t)((ctx->total[0] >> 3) & (s_sha_block_len[ctx->mode] - 1u));
    uint8_t padn = (last < 56u) ? (uint8_t)(56u - last) : (uint8_t)(120u - last);
    ets_sha_update(ctx, s_sha_padding, padn, 0);
    ets_sha_update(ctx, msg_len, 8u, 1);
    memcpy(output, ctx->state, s_sha_digest_len[ctx->mode]);
    return 0;
}
