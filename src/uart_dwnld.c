/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fno-expensive-optimizations */

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "rom_regs.h"
#include "rom_data.h"
#include "uart_dev.h"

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

/* Reply to the "get security info" command. */
typedef struct {
    uint32_t flags;
    uint8_t flash_crypt_cnt;
    uint8_t key_purposes[7];
    uint32_t chip_id;
    uint32_t eco_version;
} uart_security_info_t;

int GetSecurityInfoProc(const void *pkt, uint32_t *err, void *out_buf)
{
    (void)pkt;
    (void)err;
    uart_security_info_t info = {0};

    if (ets_efuse_secure_boot_enabled()) {
        info.flags = 1u;
    }
    if (ets_efuse_secure_boot_aggressive_revoke_enabled()) {
        info.flags |= 2u;
    }
    if (ets_efuse_security_download_modes_enabled()) {
        info.flags |= 4u;
    }
    if (REG_READ(EFUSE_RD_REPEAT_DATA1_REG) & 0x200000u) {
        info.flags |= 8u;
    }
    if (REG_READ(EFUSE_RD_REPEAT_DATA1_REG) & 0x400000u) {
        info.flags |= 0x10u;
    }
    if (REG_READ(EFUSE_RD_REPEAT_DATA1_REG) & 0x800000u) {
        info.flags |= 0x20u;
    }
    uint32_t crypt_cnt = (REG_READ(EFUSE_RD_REPEAT_DATA0_REG) >> 16) & 7u;
    if (crypt_cnt == 1u || crypt_cnt == 2u || crypt_cnt == 4u || crypt_cnt == 7u) {
        info.flags |= 0x40u;
    }
    if (REG_READ(EFUSE_RD_REPEAT_DATA0_REG) & 0x80000u) {
        info.flags |= 0x80u;
    }
    if (REG_READ(EFUSE_RD_REPEAT_DATA0_REG) & 0x2000u) {
        info.flags |= 0x400u;
    }
    info.flash_crypt_cnt = (REG_READ(EFUSE_RD_REPEAT_DATA1_REG) >> 18) & 7u;
    for (uint32_t i = 0; i < 7u; i++) {
        info.key_purposes[i] = (uint8_t)ets_efuse_get_key_purpose(4u + i);
    }
    info.chip_id = 16u;
    info.eco_version = REG_READ(ROM_ECO_VERSION_ADDR);
    memcpy(out_buf, &info, sizeof(info));
    return 0;
}

/* The start of miniz's inflator state: tinfl_init() only has to clear m_state. */
typedef struct {
    uint32_t m_state;
} tinfl_decompressor;

#define TINFL_FLAG_PARSE_ZLIB_HEADER    1u
#define TINFL_FLAG_HAS_MORE_INPUT       2u

int tinfl_decompress(tinfl_decompressor *r, const uint8_t *in_next, size_t *in_size, uint8_t *out_start,
                     uint8_t *out_next, size_t *out_size, uint32_t flags);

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

int FlashDwnLdStartMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx)
{
    if (pkt->size != 20u || pkt->p2 > 0x1800u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p4 != 0u && (REG_READ(EFUSE_RD_REPEAT_DATA0_REG) & 0x100000u) != 0u) {
        *err = 100u;
        return 1;
    }
    ctx->remain_size = pkt->p0;
    ctx->total_size = pkt->p1;
    ctx->block_size = pkt->p2;
    ctx->entry_addr = pkt->p3;
    ctx->written_size = 0u;
    ctx->start_addr = 0u;
    ctx->encrypted = (pkt->p4 != 0u);
    if (SPIEraseArea(pkt->p3, pkt->p0) != 0) {
        *err = 6u;
        return 1;
    }
    return 0;
}

int FlashDwnLdDeflatedStartMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx)
{
    if (pkt->size != 20u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p2 > 0x1800u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p4 != 0u) {
        *err = 100u;
        return 1;
    }
    ctx->remain_size = pkt->p0;
    ctx->total_size = pkt->p1;
    ctx->block_size = pkt->p2;
    ctx->entry_addr = pkt->p3;
    ctx->written_size = 0u;
    ctx->start_addr = 0u;
    ctx->encrypted = 0u;
    ctx->inflator.m_state = 0u;
    ctx->buf_ptr = ctx->buf;
    if (SPIEraseArea(pkt->p3, pkt->p0) != 0) {
        *err = 6u;
        return 1;
    }
    return 0;
}

int MemPacketSendReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx)
{
    if (pkt->size > 0x1810u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p1 != ctx->written_size || ctx->block_size < pkt->p0) {
        *err = 5u;
        return 1;
    }
    ctx->written_size = pkt->p1 + 1u;
    uint8_t expect = (uint8_t)pkt->value;
    const uint8_t *data = (const uint8_t *)&pkt->p4;
    uint8_t csum = 0xEFu;
    for (int i = 0; i < (int)pkt->p0; i++) {
        csum ^= data[i];
    }
    if (expect != csum) {
        *err = 7u;
        return 1;
    }
    memcpy((void *)(uintptr_t)ctx->entry_addr, data, pkt->p0);
    ctx->start_addr += pkt->p0;
    ctx->entry_addr += pkt->p0;
    return 0;
}

int FilePacketSendReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx)
{
    if (pkt->size > 0x1810u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p1 != ctx->written_size || ctx->block_size < pkt->p0 || (pkt->p0 & 3u) != 0u) {
        *err = 5u;
        return 1;
    }
    ctx->written_size = pkt->p1 + 1u;
    uint8_t expect = (uint8_t)pkt->value;
    uint32_t *data = (uint32_t *)&pkt->p4;
    uint8_t csum = 0xEFu;
    for (int i = 0; i < (int)pkt->p0; i++) {
        csum ^= ((const uint8_t *)data)[i];
    }
    if (expect != csum) {
        *err = 7u;
        return 1;
    }
    if (ctx->encrypted) {
        if (((ctx->entry_addr | pkt->p0) & 15u) != 0u) {
            *err = 100u;
            return 1;
        }
        esp_rom_spiflash_write_encrypted(ctx->entry_addr, data, pkt->p0);
    } else {
        esp_rom_spiflash_write(ctx->entry_addr, data, pkt->p0);
        /* Read the block back over the packet and check it again. */
        esp_rom_spiflash_read(ctx->entry_addr, data, pkt->p0);
        csum = 0xEFu;
        for (int i = 0; i < (int)pkt->p0; i++) {
            csum ^= ((const uint8_t *)data)[i];
        }
        if (expect != csum) {
            *err = 8u;
            return 1;
        }
    }
    ctx->start_addr += pkt->p0;
    ctx->entry_addr += pkt->p0;
    return 0;
}

int FilePacketSendDeflatedReqMsgProc(uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx)
{
    size_t in_bytes = 0u;
    size_t out_bytes = 0u;

    if (pkt->size > 0x1810u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p1 != ctx->written_size || ctx->block_size < pkt->p0) {
        *err = 5u;
        return 1;
    }
    uint32_t next_seq = pkt->p1 + 1u;
    uint8_t expect = (uint8_t)pkt->value;
    ctx->written_size = next_seq;
    const uint8_t *data = (const uint8_t *)&pkt->p4;
    uint8_t csum = 0xEFu;
    for (int i = 0; i < (int)pkt->p0; i++) {
        csum ^= data[i];
    }
    if (expect != csum) {
        *err = 7u;
        return 1;
    }

    uint32_t flags = TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_HAS_MORE_INPUT;
    if (next_seq == ctx->total_size) {
        flags = TINFL_FLAG_PARSE_ZLIB_HEADER;
    }
    do {
        in_bytes = pkt->p0;
        out_bytes = sizeof(ctx->buf) - (ctx->buf_ptr - ctx->buf);
        int status = tinfl_decompress(&ctx->inflator, data, &in_bytes, ctx->buf, ctx->buf_ptr, &out_bytes, flags);
        if (status < 0) {
            *err = 10 - status;
            return 1;
        }
        data += in_bytes;
        pkt->p0 -= in_bytes;
        ctx->buf_ptr += out_bytes;
        if (ctx->buf_ptr == ctx->buf + sizeof(ctx->buf)) {
            esp_rom_spiflash_write(ctx->entry_addr, (const uint32_t *)ctx->buf, sizeof(ctx->buf));
            ctx->entry_addr += sizeof(ctx->buf);
            ctx->buf_ptr = ctx->buf;
        }
    } while (pkt->p0 != 0u);

    if (next_seq == ctx->total_size) {
        esp_rom_spiflash_write(ctx->entry_addr, (const uint32_t *)ctx->buf, (ctx->buf_ptr - ctx->buf + 3) & ~3);
    }
    ctx->start_addr += pkt->p0;
    return 0;
}

int VerifyFlashMd5Proc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uint8_t *out_hex)
{
    if (pkt->size > 0x1810u) {
        *err = 5u;
        return 1;
    }
    uint8_t md5_ctx[88];
    uint8_t buf[128];
    MD5Init(md5_ctx);
    int32_t rem = (int32_t)pkt->p1;
    uint32_t addr = pkt->p0;
    while (rem > 0) {
        int32_t chunk = (rem > 128) ? 128 : rem;
        if (esp_rom_spiflash_read(addr, (uint32_t *)buf, (chunk + 3) & ~3) != 0) {
            *err = 9u;
            return 1;
        }
        MD5Update(md5_ctx, buf, (uint32_t)chunk);
        addr += (uint32_t)chunk;
        rem -= chunk;
    }
    MD5Final(buf, md5_ctx);
    for (int i = 0; i != 32; i++) {
        int b = buf[i >> 1];
        int nib = ((i & 1) == 0) ? (b >> 4) : (b & 0xF);
        if (nib <= 9) {
            out_hex[i] = (uint8_t)(nib + 48);
        } else {
            out_hex[i] = (uint8_t)(nib + 87);
        }
    }
    *err = 0u;
    return 0;
}

typedef struct {
    volatile uint32_t *addr;
    uint32_t val;
    uint32_t mask;
    uint32_t delay_us;
} uart_reg_write_item_t;

// covered: 0x4000BE62 check_condCOUNTER.5223 as check_cond_uart_dwnld
__attribute__((noinline)) void check_cond_uart_dwnld(void)
{
    if (ets_efuse_download_modes_disabled() || ets_efuse_security_download_modes_enabled()) {
        software_reset();
    }
}

int UartRegReadProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uint32_t *out_val)
{
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    volatile uint32_t *reg = (volatile uint32_t *)pkt->p0;
    *out_val = *reg;
    *err = 0u;
    return 0;
}

int UartRegWriteProc(const uart_dwnld_pkt_t *pkt, uint32_t *err)
{
    const uart_reg_write_item_t *item = (const uart_reg_write_item_t *)(uintptr_t)&pkt->p0;
    uint32_t count = pkt->size >> 4;
    while (count != 0u) {
        ets_ops_table_ptr->delay_us(item->delay_us);
        uint32_t old = *item->addr;
        check_cond_uart_dwnld();
        check_cond_uart_dwnld();
        check_cond_uart_dwnld();
        check_cond_uart_dwnld();
        check_cond_uart_dwnld();
        check_cond_uart_dwnld();
        check_cond_uart_dwnld();
        *item->addr = ((old ^ item->val) & item->mask) ^ old;
        item++;
        count--;
    }
    *err = 0u;
    return 0;
}

void uart_buff_switch(uint32_t uart_no)
{
    if (uart_no > 1u) {
        uart_serial_rx_intr_disable(0u);
    }
    uint8_t ch;
    while (uart_rx_readbuff(&UartDev.rcv_buff, &ch) == 0) {
    }
    UartDev.rcv_state = 0u;
    UartDev.buff_uart_no = (uint8_t)uart_no;
    if (uart_no <= 1u) {
        uart_serial_rx_intr_enable(uart_no);
    }
}

int UartGetCmdLn(uint8_t *buf)
{
    if (UartDev.rcv_state != 2u) {
        return 1;
    }
    uint8_t ch;
    while (uart_rx_readbuff(&UartDev.rcv_buff, &ch) == 0) {
        *buf++ = ch;
    }
    *buf = 0u;
    UartDev.rcv_state = 0u;
    return 0;
}

int RcvMsg(uint8_t *p, int len, int is_sync)
{
    return recv_packet(p, len, is_sync) == 0;
}

void *GetUartDevice(void)
{
    return &UartDev;
}

typedef struct {
    uint8_t direction;
    uint8_t command;
    uint16_t size;
    uint32_t value;
    uint16_t status;
} uart_sync_resp_t;

int UartConnCheck(uint32_t uart_no)
{
    uart_sync_resp_t resp = {0};

    uart_buff_switch(uart_no);
    /* tx_wait doubles as the download mode's baud rate detection state */
    if (uart_no <= 1u && UartDev.tx_wait <= 1u) {
        uint16_t div = (uint16_t)uart_baudrate_detect(uart_no, 1);
        if (div == 0u) {
            return 0;
        }
        uart_div_modify(uart_no, div);
        UartDev.tx_wait = 2u;
    }
    ets_ops_table_ptr->delay_us(1000u);
    uint8_t *pkt = (uint8_t *)G_UART_DWNLD_BUF_ADDR;
    if (RcvMsg(pkt, 0x2000, 1) != 0 || (pkt[0] | ((uint32_t)pkt[1] << 8)) != 0x0800u) {
        return 0;
    }

    /* Answer the sync request, echoing its value. */
    resp.direction = 1u;
    resp.command = 8u;
    resp.size = 4u;
    resp.value = pkt[8] | ((uint32_t)pkt[9] << 8) | ((uint32_t)pkt[10] << 16) | ((uint32_t)pkt[11] << 24);
    resp.status = 0u;
    for (int retries = 8; retries != 0; retries--) {
        if (SendMsg((const uint8_t *)&resp, sizeof(resp)) == 1) {
            return 0;
        }
    }
    if (uart_no == 0u) {
        REG_WRITE(INTMTX_CORE0_UART1_INTR_MAP_REG, 0u);
    }
    return 2;
}

int UartConnectProc(const uart_dev_info_t *dev, uint32_t *out_zero, uint32_t *out_baud)
{
    *out_baud = dev->baud_rate;
    *out_zero = 0u;
    return 0;
}

int UartSpiAttachProc(const uart_cmd_info_t *dev, uint32_t *out_zero)
{
    spi_flash_attach(dev->param0, dev->param1 != 0u);
    *out_zero = 0u;
    return 0;
}

int UartSetBaudProc(const uart_cmd_info_t *dev, uint32_t *out_zero, uint32_t *out_baud)
{
    uint32_t flag = dev->param1 & 0xFFu;
    uint32_t baud = dev->param0;
    if (flag != 0u) {
        *out_baud = baud;
    } else {
        *out_baud = 512000000u / baud;
    }
    *out_zero = 0u;
    return 0;
}
