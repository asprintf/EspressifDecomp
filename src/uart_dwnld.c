/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_ext.h"

typedef struct {
    uint16_t cmd;
    uint16_t size;
    uint32_t value;
    uint32_t p0;
    uint32_t p1;
    uint32_t p2;
    uint32_t p3;
    uint32_t p4;
    uint32_t p5;
} uart_dwnld_pkt_t;

typedef struct {
    uint32_t remain_size;
    uint32_t total_size;
    uint32_t block_size;
    uint32_t written_size;
    uint32_t start_addr;
    uint32_t entry_addr;
    uint32_t state;
} uart_dwnld_ctx_t;

int MemDwnLdStopReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx, uint32_t *entry)
{
    if (pkt->size > 8u) {
        *err = 5u;
        return 1;
    }
    ctx->state = ((pkt->p0 & 0xFFu) == 0u) ? 2u : 0u;
    *entry = pkt->p1;
    return 0;
}

int FlashDwnLdParamCfgMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err)
{
    if (pkt->size != 24u) {
        *err = 5u;
        return 1;
    }
    esp_rom_spiflash_config_param(pkt->p0, pkt->p1, pkt->p2, pkt->p3, pkt->p4, pkt->p5);
    return 0;
}

int UartSpiReadProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, void *out_buf)
{
    if (pkt->p1 > 64u) {
        *err = 10u;
        return 1;
    }
    if (esp_rom_spiflash_read(pkt->p0, (uint32_t *)out_buf, (int)pkt->p1) != 0) {
        *err = 9u;
        return 1;
    }
    *err = 0u;
    return 0;
}

int FlashDwnLdStopDeflatedReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx)
{
    ctx->state = 2u;
    if (ctx->written_size != ctx->total_size) {
        *err = 6u;
        return 1;
    }
    SPILock((void *)pkt);
    if ((pkt->p0 & 0xFFu) == 0u) {
        *err = 0xC7u;
    }
    return 0;
}

int MemDwnLdStartMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx)
{
    if (pkt->size != 16u || pkt->p2 > 0x1800u) {
        *err = 5u;
        return 1;
    }
    ctx->remain_size = pkt->p0;
    ctx->total_size = pkt->p1;
    ctx->block_size = pkt->p2;
    ctx->written_size = 0u;
    ctx->start_addr = 0u;
    ctx->entry_addr = pkt->p3;
    return 0;
}

int FlashDwnLdStopReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx)
{
    ctx->state = 2u;
    if (ctx->written_size != ctx->total_size || ctx->remain_size != ctx->start_addr) {
        *err = 6u;
        return 1;
    }
    SPILock((void *)pkt);
    if ((pkt->p0 & 0xFFu) == 0u) {
        *err = 0xC7u;
    }
    return 0;
}
