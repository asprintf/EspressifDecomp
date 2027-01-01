/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Packets and state of the ROM's serial download protocol (UART and SPI slave). */

#pragma once

#include <stdint.h>
#include "uart_dev.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t direction;
    uint8_t command;
    uint16_t size;
    uint32_t value;
    uint32_t p0;
    uint32_t p1;
    uint32_t p2;
    uint32_t p3;
    uint32_t p4;
    uint32_t p5;
} uart_dwnld_pkt_t;

/* A reply: the result bytes follow any returned data. */
typedef struct {
    uint8_t direction;
    uint8_t command;
    uint16_t size;
    uint32_t value;
    uint8_t data[68];
} uart_dwnld_resp_t;

/* Secure download mode returns less, and keeps a smaller reply. */
typedef struct {
    uint8_t direction;
    uint8_t command;
    uint16_t size;
    uint32_t value;
    uint8_t data[24];
} uart_dwnld_secure_resp_t;

typedef struct {
    uint32_t remain_size;
    uint32_t total_size;
    uint32_t block_size;
    uint32_t written_size;
    uint32_t start_addr;
    uint32_t entry_addr;
    uint32_t state;
    uint8_t encrypted;  /* written through flash_dwnld_ctx_t by the flash commands */
    uint8_t pad[3];
} uart_dwnld_ctx_t;

/* Reply to the "get security info" command. */
typedef struct {
    uint32_t flags;
    uint8_t flash_crypt_cnt;
    uint8_t key_purposes[7];
    uint32_t chip_id;
    uint32_t eco_version;
} uart_security_info_t;

/* The start of miniz's inflator state: tinfl_init() only has to clear m_state. */
typedef struct {
    uint32_t m_state;
} tinfl_decompressor;

typedef struct {
    uint32_t remain_size;
    uint32_t total_size;
    uint32_t block_size;
    uint32_t written_size;
    uint32_t start_addr;
    uint32_t entry_addr;
    uint32_t state;
    uint8_t encrypted;
    uint8_t pad[3];
    uint8_t *buf_ptr;
    uint8_t buf[32768];
    tinfl_decompressor inflator;
} flash_dwnld_ctx_t;

ETS_STATUS MemDwnLdStopReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx, uint32_t *entry);
ETS_STATUS FlashDwnLdParamCfgMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err);
ETS_STATUS UartSpiReadProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, void *out_buf);
ETS_STATUS FlashDwnLdStopDeflatedReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx);
ETS_STATUS MemDwnLdStartMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx);
ETS_STATUS FlashDwnLdStopReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx);
ETS_STATUS GetSecurityInfoProc(const void *pkt, uint32_t *err, void *out_buf);
ETS_STATUS FlashDwnLdStartMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx);
ETS_STATUS FlashDwnLdDeflatedStartMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx);
ETS_STATUS MemPacketSendReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx);
ETS_STATUS FilePacketSendReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx);
ETS_STATUS FilePacketSendDeflatedReqMsgProc(uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx);
ETS_STATUS VerifyFlashMd5Proc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uint8_t *out_hex);
ETS_STATUS UartRegReadProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uint32_t *out_val);
ETS_STATUS UartRegWriteProc(const uart_dwnld_pkt_t *pkt, uint32_t *err);
ETS_STATUS UartConnectProc(const uart_dev_info_t *dev, uint32_t *out_zero, uint32_t *out_baud);
ETS_STATUS UartSpiAttachProc(const uart_cmd_info_t *dev, uint32_t *out_zero);
ETS_STATUS UartSetBaudProc(const uart_cmd_info_t *dev, uint32_t *out_zero, uint32_t *out_baud);

#ifdef __cplusplus
}
#endif
