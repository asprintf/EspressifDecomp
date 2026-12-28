/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "rom_regs.h"

extern void explicit_bzero(void *s, size_t n);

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
