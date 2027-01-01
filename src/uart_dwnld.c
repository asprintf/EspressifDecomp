/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "ets_intr.h"
#include "rom_ext.h"
#include "rom_regs.h"
#include "rom_data.h"
#include "uart_dev.h"
#include "uart_dwnld.h"

ETS_STATUS MemDwnLdStopReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx, uint32_t *entry)
{
    if (pkt->size > 8u) {
        *err = 5u;
        return 1;
    }
    ctx->state = ((pkt->p0 & 0xFFu) == 0u) ? 2u : 0u;
    *entry = pkt->p1;
    return 0;
}

ETS_STATUS FlashDwnLdParamCfgMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err)
{
    if (pkt->size != 24u) {
        *err = 5u;
        return 1;
    }
    esp_rom_spiflash_config_param(pkt->p0, pkt->p1, pkt->p2, pkt->p3, pkt->p4, pkt->p5);
    return 0;
}

ETS_STATUS UartSpiReadProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, void *out_buf)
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

__attribute__((optimize("no-caller-saves")))
ETS_STATUS FlashDwnLdStopDeflatedReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx)
{
    ctx->state = 2u;
    if (ctx->written_size != ctx->total_size) {
        *err = 6u;
        return 1;
    }
    SPILock((void *)pkt);
    if (*(const uint8_t *)&pkt->p0 == 0u) {
        *err = 0xC7u;
    }
    return 0;
}

ETS_STATUS MemDwnLdStartMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx)
{
    if (pkt->size != 16u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p2 > 0x1800u) {
        *err = 5u;
        return 1;
    }
    ctx->remain_size = pkt->p0;
    ctx->total_size = pkt->p1;
    ctx->block_size = pkt->p2;
    ctx->entry_addr = pkt->p3;
    ctx->written_size = 0u;
    ctx->start_addr = 0u;
    return 0;
}

__attribute__((optimize("no-caller-saves")))
ETS_STATUS FlashDwnLdStopReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx)
{
    ctx->state = 2u;
    if (ctx->written_size != ctx->total_size) {
        *err = 6u;
        return 1;
    }
    if (ctx->remain_size != ctx->start_addr) {
        *err = 6u;
        return 1;
    }
    SPILock((void *)pkt);
    if (*(const uint8_t *)&pkt->p0 == 0u) {
        *err = 0xC7u;
    }
    return 0;
}

ETS_STATUS GetSecurityInfoProc(const void *pkt, uint32_t *err, void *out_buf)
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
    if (EFUSE.rd_repeat_data1.secure_boot_key_revoke0) {
        info.flags |= 8u;
    }
    if (EFUSE.rd_repeat_data1.secure_boot_key_revoke1) {
        info.flags |= 0x10u;
    }
    if (EFUSE.rd_repeat_data1.secure_boot_key_revoke2) {
        info.flags |= 0x20u;
    }
    uint32_t crypt_cnt = EFUSE.rd_repeat_data0.soft_dis_jtag;
    if (crypt_cnt == 1u || crypt_cnt == 2u || crypt_cnt == 4u || crypt_cnt == 7u) {
        info.flags |= 0x40u;
    }
    if (EFUSE.rd_repeat_data0.dis_pad_jtag) {
        info.flags |= 0x80u;
    }
    if ((EFUSE.rd_repeat_data0.val & (1u << 13))) {
        info.flags |= 0x400u;
    }
    info.flash_crypt_cnt = EFUSE.rd_repeat_data1.spi_boot_crypt_cnt;
    for (uint32_t i = 0; i < 7u; i++) {
        info.key_purposes[i] = (uint8_t)ets_efuse_get_key_purpose(4u + i);
    }
    info.chip_id = 16u;
    info.eco_version = _rom_eco_version;
    memcpy(out_buf, &info, sizeof(info));
    return 0;
}

#define TINFL_FLAG_PARSE_ZLIB_HEADER    1u
#define TINFL_FLAG_HAS_MORE_INPUT       2u

int tinfl_decompress(tinfl_decompressor *r, const uint8_t *in_next, size_t *in_size, uint8_t *out_start,
                     uint8_t *out_next, size_t *out_size, uint32_t flags);

ETS_STATUS FlashDwnLdStartMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx)
{
    if (pkt->size != 20u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p2 > 0x1800u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p4 != 0u && (EFUSE.rd_repeat_data0.val & (1u << 20)) != 0u) {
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

ETS_STATUS FlashDwnLdDeflatedStartMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx)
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

/* XOR of the payload bytes, as esptool computes it */
__attribute__((always_inline))
static inline uint8_t uart_dwnld_checksum(const uint8_t *data, int len)
{
    uint8_t csum = 0xEFu;
    for (int i = 0; i < len; i++) {
        csum ^= data[i];
    }
    return csum;
}

ETS_STATUS MemPacketSendReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uart_dwnld_ctx_t *ctx)
{
    if (pkt->size > 0x1810u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p1 != ctx->written_size || ctx->block_size < pkt->p0) {
        *err = 5u;
        return 1;
    }
    ctx->written_size++;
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

ETS_STATUS FilePacketSendReqMsgProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx)
{
    if (pkt->size > 0x1810u) {
        *err = 5u;
        return 1;
    }
    if (pkt->p1 != ctx->written_size || ctx->block_size < pkt->p0 || (pkt->p0 & 3u) != 0u) {
        *err = 5u;
        return 1;
    }
    ctx->written_size++;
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

ETS_STATUS FilePacketSendDeflatedReqMsgProc(uart_dwnld_pkt_t *pkt, uint32_t *err, flash_dwnld_ctx_t *ctx)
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
    const uint8_t *data = (const uint8_t *)&pkt->p4;
    uint32_t next_seq = ++ctx->written_size;
    uint8_t expect = (uint8_t)pkt->value;
    if (expect != uart_dwnld_checksum(data, pkt->p0)) {
        *err = 7u;
        return 1;
    }

    uint32_t total = ctx->total_size;
    uint32_t flags = TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_HAS_MORE_INPUT;
    if (next_seq == total) {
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

    if (next_seq == total) {
        esp_rom_spiflash_write(ctx->entry_addr, (const uint32_t *)ctx->buf, (ctx->buf_ptr - ctx->buf + 3) & ~3);
    }
    ctx->start_addr += pkt->p0;
    return 0;
}

ETS_STATUS VerifyFlashMd5Proc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uint8_t *out_hex)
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
        ETS_FAULT_RESET();
    }
}

ETS_STATUS UartRegReadProc(const uart_dwnld_pkt_t *pkt, uint32_t *err, uint32_t *out_val)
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

ETS_STATUS UartRegWriteProc(const uart_dwnld_pkt_t *pkt, uint32_t *err)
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
    if (UartDev.rcv_state == 2u) {
        uint8_t ch;

        while (uart_rx_readbuff(&UartDev.rcv_buff, &ch) == 0) {
            *buf++ = ch;
        }
        *buf = 0u;
        UartDev.rcv_state = 0u;
        return 0;
    }
    return 1;
}

__attribute__((noinline))
int RcvMsg(uint8_t *p, int len, int is_sync)
{
    return recv_packet(p, len, is_sync) == 0;
}

__attribute__((noinline))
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
    if (RcvMsg(_bss_start_shared_bufs.uart_dwnld, 0x2000, 1) != 0 || ((uart_dwnld_pkt_t *)_bss_start_shared_bufs.uart_dwnld)->command != 8u || ((uart_dwnld_pkt_t *)_bss_start_shared_bufs.uart_dwnld)->direction != 0u) {
        return 0;
    }

    /* Answer the sync request, echoing its value. */
    resp.direction = 1u;
    resp.command = 8u;
    resp.size = 4u;
    resp.value = ((uart_dwnld_pkt_t *)_bss_start_shared_bufs.uart_dwnld)->p0;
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

__attribute__((noinline))
ETS_STATUS UartConnectProc(const uart_dev_info_t *dev, uint32_t *out_zero, uint32_t *out_baud)
{
    *out_baud = dev->baud_rate;
    *out_zero = 0u;
    return 0;
}

ETS_STATUS UartSpiAttachProc(const uart_cmd_info_t *dev, uint32_t *out_zero)
{
    spi_flash_attach(dev->param0, dev->param1 != 0u);
    *out_zero = 0u;
    return 0;
}

ETS_STATUS UartSetBaudProc(const uart_cmd_info_t *dev, uint32_t *out_zero, uint32_t *out_baud)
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

int recv_packet(uint8_t *p, int len, int is_sync)
{
    uint8_t ch = 0;
    uint8_t saved;
    int count;

    if (is_sync) {
        /* The receive state and byte count survive between calls */
        count = UartDev.rcv_tmp;
        if (UartDev.tx_wait == 2) {
            while (uart_rx_readbuff(&UartDev.rcv_buff, &ch) == 0) {
                if (ch == SLIP_END) {
                    UartDev.tx_wait = 3;
                    goto start;
                }
            }
            if (ch != SLIP_END) {
                return 0;
            }
        }
    } else {
        do {
            while (uart_rx_readbuff(&UartDev.rcv_buff, &ch) == 1) {
            }
        } while (ch != SLIP_END);
        count = 0;
    }

start:
    saved = 0;
    for (;;) {
        if (uart_rx_readbuff(&UartDev.rcv_buff, &ch) == 0) {
            if (is_sync && UartDev.tx_wait == 4) {
                saved = ch;
                ch = SLIP_ESC;
            }
            switch (ch) {
            case SLIP_END:
                if (count == 0) {
                    continue;
                }
                if (is_sync) {
                    UartDev.rcv_tmp = 0;
                    UartDev.tx_wait = 2;
                }
                return count;
            case SLIP_ESC:
                if (!is_sync) {
                    while (uart_rx_readbuff(&UartDev.rcv_buff, &ch) == 1) {
                    }
                } else if (UartDev.tx_wait == 3) {
                    UartDev.tx_wait = 4;
                    if (uart_rx_readbuff(&UartDev.rcv_buff, &ch) == 1) {
                        return 0;
                    }
                } else {
                    ch = saved;
                }
                switch (ch) {
                case SLIP_ESC_END:
                    ch = SLIP_END;
                    break;
                case SLIP_ESC_ESC:
                    ch = SLIP_ESC;
                    break;
                default:
                    break;
                }
                if (is_sync) {
                    UartDev.tx_wait = 3;
                }
                break;
            default:
                break;
            }
            if (count < len) {
                p[count++] = ch;
                UartDev.rcv_tmp++;
            }
        } else if (is_sync) {
            return 0;
        }
    }
}

/* Each SLIP_END the host sees ends a frame; two flush anything half sent. */
__attribute__((always_inline))
static inline void uart_send_frame_end(void)
{
    uart_tx_one_char2(SLIP_END);
    uart_tx_one_char2(SLIP_END);
}

__attribute__((always_inline))
static inline void download_disabled_check(const char *file, int line)
{
    if (ets_efuse_download_modes_disabled()) {
        ets_printf("%s %u \n", file, line);
        for (;;) {
        }
    }
}

__attribute__((always_inline))
static inline void check_cond_uart_dwnld_repeated(void)
{
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
    check_cond_uart_dwnld();
}

/* The commands allowed when secure download mode is on. */
ETS_STATUS UartSecureDwnLdProc(void *buf, uint32_t len)
{
    uart_dwnld_pkt_t *pkt = (uart_dwnld_pkt_t *)buf;
    uart_dwnld_secure_resp_t resp;
    uart_dwnld_ctx_t ctx;
    uint32_t err;
    uint32_t baud;
    int restart = 0;

    memset(&resp, 0, sizeof(resp));
    err = 0;
    baud = 0;
    download_disabled_check("msg_proc_secure_boot.c", 42);
    resp.direction = 1;
    resp.size = 4;
    ctx.state = 0;
    ets_isr_unmask(1u << 5);
    while (ctx.state != 2) {
        download_disabled_check("msg_proc_secure_boot.c", 54);
        if (RcvMsg(buf, (uint16_t)len, 0) == 1) {
            ets_isr_mask(1u << 5);
            return 1;
        }

        int extra = 0;
        ETS_STATUS status;
        if (pkt->direction != 0u) {
            err = 5;
            status = 1;
        } else switch (pkt->command) {
        case 11:
            status = FlashDwnLdParamCfgMsgProc(pkt, &err);
            resp.command = 11;
            break;
        case 2:
            status = FlashDwnLdStartMsgProc(pkt, &err, (flash_dwnld_ctx_t *)&ctx);
            resp.command = 2;
            break;
        case 3:
            status = FilePacketSendReqMsgProc(pkt, &err, (flash_dwnld_ctx_t *)&ctx);
            resp.command = 3;
            break;
        case 4:
            status = FlashDwnLdStopReqMsgProc(pkt, &err, &ctx);
            resp.command = 4;
            break;
        case 8:
            status = UartConnectProc((const uart_dev_info_t *)pkt, &err, &resp.value);
            resp.command = 8;
            break;
        case 13:
            status = UartSpiAttachProc((const uart_cmd_info_t *)pkt, &err);
            resp.command = 13;
            break;
        case 15:
            status = UartSetBaudProc((const uart_cmd_info_t *)pkt, &err, &baud);
            resp.command = 15;
            break;
        case 20:
            status = GetSecurityInfoProc(pkt, &err, resp.data);
            resp.command = 20;
            extra = sizeof(uart_security_info_t);
            break;
        default:
            err = 5;
            status = 1;
            break;
        }

        if (err == 0xC7) {
            err = 0;
            restart = 1;
        }
        uint8_t *tail = (uint8_t *)&resp + (extra + 8);
        tail[0] = status != 0;
        tail[1] = err;
        resp.size = extra + 4;
        int tries = resp.command == 8 ? 8 : 1;
        do {
            download_disabled_check("msg_proc_secure_boot.c", 172);
            if (SendMsg((const uint8_t *)&resp, (uint16_t)(extra + 12)) == 1) {
                ets_isr_mask(1u << 5);
                return 1;
            }
        } while (--tries != 0);

        if (restart) {
            uart_device_t *dev = (uart_device_t *)GetUartDevice();
            uart_send_frame_end();
            uart_tx_wait_idle(dev->buff_uart_no);
            software_reset();
        }
        if (baud != 0) {
            uart_device_t *dev = (uart_device_t *)GetUartDevice();
            uart_send_frame_end();
            uart_tx_wait_idle(dev->buff_uart_no);
            uart_div_modify(dev->buff_uart_no, baud);
            baud = 0;
        }
    }

    ets_isr_mask(1u << 5);
    uart_tx_wait_idle(((uart_device_t *)GetUartDevice())->buff_uart_no);
    software_reset();
    for (;;) {
    }
}

ETS_STATUS UartDwnLdProc(void *buf, uint32_t len, uint32_t *entry)
{
    uart_dwnld_pkt_t *pkt = (uart_dwnld_pkt_t *)buf;
    flash_dwnld_ctx_t *flash_ctx = (flash_dwnld_ctx_t *)_bss_start_shared_bufs.flash_dwnld;
    uart_dwnld_resp_t resp;
    uart_dwnld_ctx_t ctx;
    uint32_t err;
    uint32_t baud;
    int restart = 0;

    memset(&resp, 0, sizeof(resp));
    err = 0;
    baud = 0;
    if (ets_efuse_download_modes_disabled() || ets_efuse_security_download_modes_enabled()) {
        ets_printf("%s %u \n", "msg_proc.c", 122);
        for (;;) {
        }
    }
    resp.direction = 1;
    resp.size = 4;
    flash_ctx->state = 0;
    ctx.state = 0;
    ets_isr_unmask(1u << 5);
    while (ctx.state != 2) {
        check_cond_uart_dwnld_repeated();
        if (RcvMsg(buf, (uint16_t)len, 0) == 1) {
            ets_isr_mask(1u << 5);
            return 1;
        }

        int extra = 0;
        ETS_STATUS status;
        if (pkt->direction != 0u) {
            err = 5;
            status = 1;
        } else switch (pkt->command) {
        case 5:
            status = MemDwnLdStartMsgProc(pkt, &err, &ctx);
            resp.command = 5;
            break;
        case 7:
            status = MemPacketSendReqMsgProc(pkt, &err, &ctx);
            resp.command = 7;
            break;
        case 6:
            status = MemDwnLdStopReqMsgProc(pkt, &err, &ctx, entry);
            resp.command = 6;
            break;
        case 11:
            status = FlashDwnLdParamCfgMsgProc(pkt, &err);
            resp.command = 11;
            break;
        case 2:
            status = FlashDwnLdStartMsgProc(pkt, &err, (flash_dwnld_ctx_t *)&ctx);
            resp.command = 2;
            break;
        case 3:
            status = FilePacketSendReqMsgProc(pkt, &err, (flash_dwnld_ctx_t *)&ctx);
            resp.command = 3;
            break;
        case 4:
            status = FlashDwnLdStopReqMsgProc(pkt, &err, &ctx);
            *entry = 0;
            resp.command = 4;
            break;
        case 8:
            err = 0;
            status = 0;
            resp.value = pkt->p0;
            resp.command = 8;
            break;
        case 9:
            status = UartRegWriteProc(pkt, &err);
            resp.command = 9;
            break;
        case 10:
            status = UartRegReadProc(pkt, &err, &resp.value);
            resp.command = 10;
            break;
        case 13:
            status = UartSpiAttachProc((const uart_cmd_info_t *)pkt, &err);
            resp.command = 13;
            break;
        case 14:
            status = UartSpiReadProc(pkt, &err, resp.data);
            resp.command = 14;
            extra = 64;
            break;
        case 15:
            status = UartSetBaudProc((const uart_cmd_info_t *)pkt, &err, &baud);
            resp.command = 15;
            break;
        case 16:
            status = FlashDwnLdDeflatedStartMsgProc(pkt, &err, flash_ctx);
            resp.command = 16;
            break;
        case 17:
            status = FilePacketSendDeflatedReqMsgProc(pkt, &err, flash_ctx);
            resp.command = 17;
            break;
        case 18:
            status = FlashDwnLdStopDeflatedReqMsgProc(pkt, &err, (uart_dwnld_ctx_t *)flash_ctx);
            *entry = 0;
            resp.command = 18;
            break;
        case 19:
            status = VerifyFlashMd5Proc(pkt, &err, resp.data);
            resp.command = 19;
            extra = 32;
            break;
        case 20:
            status = GetSecurityInfoProc(pkt, &err, resp.data);
            resp.command = 20;
            extra = sizeof(uart_security_info_t);
            break;
        default:
            err = 5;
            status = 1;
            break;
        }

        if (err == 0xC7) {
            err = 0;
            restart = 1;
        }
        uint8_t *tail = (uint8_t *)&resp + (extra + 8);
        tail[0] = status != 0;
        tail[1] = err;
        resp.size = extra + 4;
        int tries = resp.command == 8 ? 8 : 1;
        do {
            check_cond_uart_dwnld_repeated();
            if (SendMsg((const uint8_t *)&resp, (uint16_t)(extra + 12)) == 1) {
                ets_isr_mask(1u << 5);
                return 1;
            }
        } while (--tries != 0);

        if (restart) {
            uart_device_t *dev = (uart_device_t *)GetUartDevice();
            uart_send_frame_end();
            uart_tx_wait_idle(dev->buff_uart_no);
            software_reset();
        }
        if (baud != 0) {
            uart_device_t *dev = (uart_device_t *)GetUartDevice();
            uart_send_frame_end();
            uart_tx_wait_idle(dev->buff_uart_no);
            uart_div_modify(dev->buff_uart_no, baud);
            baud = 0;
        }
    }

    ets_isr_mask(1u << 5);
    return 0;
}
