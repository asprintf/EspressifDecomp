/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "rom_regs.h"

#define HMAC_PURPOSE_UP 8u

void hmac_wait_idle(void)
{
    while (REG_READ(HMAC_QUERY_BUSY_REG) != 0) {
    }
}

void ets_hmac_enable(void)
{
    REG_SET_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_CLK_EN);
    REG_SET_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_RST_EN);
    REG_CLR_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_RST_EN);
    while (!(REG_READ(PCR_HMAC_CONF_REG) & PCR_HMAC_READY)) {
    }
    ets_sha_enable();
}

void ets_hmac_disable(void)
{
    REG_SET_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_RST_EN);
    REG_CLR_BIT(PCR_HMAC_CONF_REG, PCR_HMAC_CLK_EN);
}

int ets_hmac_calculate_downstream(uint32_t key_block, uint32_t key_purpose)
{
    if (key_purpose - 6u > 1u) {
        return 1;
    }
    return hmac_start(key_purpose, key_block);
}

int ets_hmac_invalidate_downstream(uint32_t key_purpose)
{
    int ret = 0;

    hmac_wait_idle();
    switch (key_purpose) {
    case 7u:
        REG_WRITE(HMAC_SET_INVALIDATE_DS_REG, 1u);
        break;
    case 6u:
        REG_WRITE(HMAC_SET_INVALIDATE_JTAG_REG, 1u);
        break;
    default:
        ret = 1;
        break;
    }
    return ret;
}

void hmac_write_block(const uint32_t *block)
{
    for (uint32_t i = 0; i < 64u; i += 4u) {
        REG_WRITE(HMAC_WR_MESSAGE_MEM + i, *(const uint32_t *)((const uint8_t *)block + i));
    }
    REG_WRITE(HMAC_SET_MESSAGE_ONE_REG, 1u);
    hmac_wait_idle();
}

__attribute__((optimize("no-tree-dominator-opts", "no-tree-vrp")))
int hmac_start(uint32_t key_purpose, uint32_t key_block)
{
    if (key_block - 4u > 5u) {
        return 1;
    }
    volatile uint32_t *hmac = (volatile uint32_t *)DR_REG_HMAC_BASE;
    hmac_wait_idle();
    hmac[16] = 1u;
    hmac_wait_idle();
    hmac[17] = key_purpose;
    hmac[18] = key_block - 4u;
    hmac[19] = 1u;
    hmac_wait_idle();
    int err = (int)hmac[26];
    if (err != 0) {
        hmac[23] = 2u;
        return 1;
    }
    hmac_wait_idle();
    return err;
}

/* HMAC-SHA256 of a message with an eFuse key ("upstream" mode), padding the last block in software. */
int ets_hmac_calculate_message(uint32_t key_block, const void *message, uint32_t message_len, uint8_t *hmac)
{
    const uint8_t *msg = (const uint8_t *)message;

    uint32_t rest = message_len;
    int err = 1;

    if (msg == NULL || hmac == NULL) {
        return err;
    }
    err = hmac_start(HMAC_PURPOSE_UP, key_block);
    if (err != 0) {
        return err;
    }

    while (rest >= 64u) {
        hmac_write_block((const uint32_t *)msg);
        msg += 64;
        rest -= 64u;
        if (rest >= 64u) {
            REG_WRITE(HMAC_SET_MESSAGE_ING_REG, 1u);
            hmac_wait_idle();
        }
    }

    if (rest == 0u && message_len != 0u) {
        REG_WRITE(HMAC_SET_MESSAGE_END_REG, 1u);
    } else {
        union {
            uint8_t bytes[64];
            uint64_t words[8];
        } block;
        /* The bit count includes the 64-byte key block, and is stored big-endian. */
        uint64_t bit_len = __builtin_bswap64((message_len + 64u) * 8u);

        memcpy(block.bytes, msg, rest);
        block.bytes[rest] = 0x80;
        explicit_bzero(&block.bytes[rest + 1u], 63u - rest);
        if (rest >= 56u) {
            REG_WRITE(HMAC_SET_MESSAGE_ING_REG, 1u);
            hmac_wait_idle();
            hmac_write_block((const uint32_t *)block.bytes);
            explicit_bzero(block.bytes, sizeof(block));
        }
        if (message_len >= 56u) {
            REG_WRITE(HMAC_SET_MESSAGE_PAD_REG, 1u);
        }
        memcpy(&block.words[7], &bit_len, sizeof(bit_len));
        hmac_write_block((const uint32_t *)block.bytes);
        if (message_len < 56u) {
            REG_WRITE(HMAC_ONE_BLOCK_REG, 1u);
        }
    }
    hmac_wait_idle();

    for (uint32_t i = 0; i < 32u; i += 4u) {
        *(uint32_t *)(hmac + i) = REG_READ(HMAC_RD_RESULT_MEM + i);
    }
    REG_WRITE(HMAC_SET_RESULT_FINISH_REG, 2u);
    return err;
}
