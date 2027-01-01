/*
 * SPDX-FileCopyrightText: 2010-2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fbuiltin -fstrict-volatile-bitfields */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "gpio.h"
#include "ets_intr.h"
#include "rom_ext.h"
#include "rom_regs.h"
#include "rom_data.h"
#include "uart_dwnld.h"

#define LLDESC_MAX_NUM_PER_DESC (4096 - 4)

typedef struct lldesc_s {
    volatile uint32_t size : 12;
    volatile uint32_t length : 12;
    volatile uint32_t offset : 5;
    volatile uint32_t sosf : 1;
    volatile uint32_t eof : 1;
    volatile uint32_t owner : 1;
    volatile const uint8_t *buf;
    struct lldesc_s *empty;
} lldesc_t;

/* GDMA in/out link register */
typedef union {
    struct {
        uint32_t addr : 20;
        uint32_t ctrl : 12;
    };
    uint32_t val;
} gdma_link_reg_t;

static lldesc_t dmadesc_rx[3];
lldesc_t dmadesc_tx;

int spi_slave_rom_check_conn(void)
{
    return (*(volatile uint32_t *)(DR_REG_SPI2_BASE + 164u)) == 0xA5u;
}

void spi_slave_rom_intr_enable(volatile uint32_t *regs)
{
    regs[13] |= (1u << 11);
    regs[13] |= (1u << 8);
    regs[13] |= (1u << 9);
}

void spi_slave_rom_init_hw(volatile uint32_t *spi)
{
    volatile uint32_t *gdma = (volatile uint32_t *)GDMA_IN_INT_RAW_CH0_REG;
    spi[3] = 0u;
    spi[4] = 0u;
    spi[2] = 0u;
    spi[4] &= ~(1u << 17);
    spi[56] |= (1u << 27);
    spi[56] &= ~(1u << 27);
    spi[12] = 0xE0000000u;
    spi[12] = 0u;
    spi[12] &= ~(1u << 21);
    spi[4] &= ~1u;
    spi[56] |= (1u << 26);
    gdma[56] &= ~(1u << 21);
    gdma[32] &= ~(1u << 22);
    gdma[52] &= ~(1u << 5);
    gdma[52] |= (1u << 4);
    gdma[28] |= (1u << 2);
    gdma[52] |= (1u << 3);
    spi[5] = (spi[5] & 0x07FFFFFFu) | 0x38000000u;
    spi[4] |= (1u << 30);
    spi[6] = (spi[6] & 0x0FFFFFFFu) | 0x70000000u;
    spi[4] |= (1u << 31);
    spi[5] = (spi[5] & 0xFFFFFF00u) | 7u;
    spi[4] |= (1u << 29);
    spi[2] &= 0xFE7FFFFFu;
    spi[2] &= 0xF9FFFFFFu;
    spi[8] &= ~(1u << 29);
    spi[4] &= ~(1u << 8);
    spi[4] &= ~(1u << 5);
    spi[56] &= ~(1u << 3);
    spi[56] &= ~(1u << 2);
    spi[13] &= ~(1u << 10);
    spi[13] &= ~(1u << 11);
    spi[13] &= ~(1u << 8);
    spi[13] &= ~(1u << 9);
    spi[13] &= ~(1u << 12);
    spi[14] |= (1u << 12);
    spi[14] |= (1u << 8);
    spi[14] |= (1u << 9);
    spi[14] |= (1u << 10);
    spi[14] |= (1u << 11);
    gdma[15] |= (1u << 3);
    gdma[15] |= (1u << 1);
    gdma[3] |= (1u << 1);
    spi[56] &= ~(1u << 10);
    spi[56] |= (1u << 11);
    spi[56] |= (1u << 8);
    spi[56] |= (1u << 9);
}

int spi_slave_rom_rxdma_load(volatile uint32_t *spi, void *buf, uint32_t len)
{
    volatile uint32_t *gdma = (volatile uint32_t *)GDMA_IN_INT_RAW_CH0_REG;
    void *desc = dmadesc_rx;
    lldesc_setup(desc, len, buf, 1);
    gdma[28] |= 1u;
    gdma[28] &= ~1u;
    spi[12] = 0xE0000000u;
    spi[12] |= 0x08000000u;
    gdma_link_reg_t link;
    link.val = gdma[32];
    link.addr = (uintptr_t)desc;
    gdma[32] = link.val;
    gdma[3] |= (1u << 6);
    gdma[32] |= (1u << 22);
    return 0;
}

int spi_slave_rom_txdma_load(volatile uint32_t *spi, void *buf, uint32_t len)
{
    if (len > 0xFFCu) {
        return 0x104;
    }
    volatile uint32_t *gdma = (volatile uint32_t *)GDMA_IN_INT_RAW_CH0_REG;
    void *desc = &dmadesc_tx;
    lldesc_setup(desc, len, buf, 0);
    gdma[52] |= 1u;
    gdma[52] &= ~1u;
    gdma_link_reg_t link;
    link.val = gdma[56];
    link.addr = (uintptr_t)desc;
    gdma[56] = link.val;
    gdma[56] |= (1u << 21);
    spi[12] = 0xE0000000u;
    spi[12] |= 0x10000000u;
    return 0;
}

/* Adapted from lldesc_setup_link_constrained() in ESP-IDF (components/soc/lldesc.c) */
void lldesc_setup(void *desc_ptr, uint32_t len, void *buf_ptr, int is_rx)
{
    lldesc_t *dmadesc = (lldesc_t *)desc_ptr;
    const uint8_t *data = (const uint8_t *)buf_ptr;
    int remain = len;
    int n = 0;

    while (remain) {
        int dmachunklen = remain;
        if (dmachunklen > LLDESC_MAX_NUM_PER_DESC) {
            dmachunklen = LLDESC_MAX_NUM_PER_DESC;
        }
        if (is_rx) {
            /* Receive needs DMA length rounded to next 32-bit boundary */
            dmadesc[n].size = (dmachunklen + 3) & (~3);
            dmadesc[n].length = (dmachunklen + 3) & (~3);
        } else {
            dmadesc[n].size = dmachunklen;
            dmadesc[n].length = dmachunklen;
        }
        dmadesc[n].buf = data;
        dmadesc[n].eof = 0;
        dmadesc[n].sosf = 0;
        dmadesc[n].owner = 1;
        dmadesc[n].empty = &dmadesc[n + 1];
        remain -= dmachunklen;
        data += dmachunklen;
        n++;
    }
    dmadesc[n - 1].eof = 1;
    dmadesc[n - 1].empty = NULL;
}

void spi_slave_rom_isr_handler(void *arg)
{
    spi_slave_state_t *state = (spi_slave_state_t *)arg;

    if ((REG_READ(SPI2_DMA_INT_RAW_REG) >> 9) & 1) {
        while (!GDMA.raw.in_suc_eof) {
        }
        GDMA.clr.in_suc_eof = 1;
        REG_SET_BIT(SPI2_DMA_INT_CLR_REG, SPI2_CMD7_INT);
        REG_WRITE(SPI2_W1_REG, state->rx_state);
    }
    if ((REG_READ(SPI2_DMA_INT_RAW_REG) >> 8) & 1) {
        while (!(REG_READ(GDMA_OUT_INT_RAW_CH0_REG) & GDMA_OUT_DONE_INT)) {
        }
        REG_SET_BIT(GDMA_OUT_INT_CLR_CH0_REG, GDMA_OUT_DONE_INT);
        REG_SET_BIT(SPI2_DMA_INT_CLR_REG, SPI2_CMD8_INT);
        REG_WRITE(SPI2_W2_REG, state->tx_state);
        state->tx_busy = 0;
    }
    if ((REG_READ(SPI2_DMA_INT_RAW_REG) >> 11) & 1) {
        REG_SET_BIT(SPI2_DMA_INT_CLR_REG, SPI2_CMDA_INT);
        (void)REG_READ(SPI2_SLAVE1_REG);
        uint32_t cmd = REG_READ(SPI2_W3_REG);
        switch (cmd) {
        case 0xFE:
            software_reset();
            break;
        case 0xA5:
            REG_WRITE(SPI2_W3_REG, cmd);
            break;
        default:
            break;
        }
    }
}

#define SPI_SLAVE_PIN_INPUT(pin)                                                           \
    do {                                                                                   \
        gpio_pad_input_enable(pin);                                                        \
        gpio_pad_pullup(pin);                                                              \
        REG_WRITE(IO_MUX_PIN_REG(pin),                                                     \
                  (REG_READ(IO_MUX_PIN_REG(pin)) & ~IO_MUX_MCU_SEL_M) | IO_MUX_MCU_SEL_FSPI); \
    } while (0)

void spi_slave_rom_init(void)
{
    static bool init_flg;
    static const spi_slave_state_t initial_state = { .rx_state = 3, .tx_state = 3 };

    if (init_flg) {
        return;
    }
    REG_SET_BIT(PCR_SPI2_CONF_REG, PCR_RST_EN);
    REG_SET_BIT(PCR_SPI2_CONF_REG, PCR_RST_EN);
    REG_CLR_BIT(PCR_SPI2_CONF_REG, PCR_RST_EN);
    while (!(REG_READ(PCR_SPI2_CONF_REG) & PCR_READY)) {
    }
    spi_slave_rom_init_hw((volatile uint32_t *)DR_REG_SPI2_BASE);
    SPI_SLAVE_PIN_INPUT(1);
    SPI_SLAVE_PIN_INPUT(4);
    SPI_SLAVE_PIN_INPUT(5);
    gpio_output_enable(5);
    SPI_SLAVE_PIN_INPUT(0);
    gpio_output_enable(0);
    SPI_SLAVE_PIN_INPUT(3);
    gpio_output_enable(3);
    SPI_SLAVE_PIN_INPUT(2);
    gpio_output_enable(2);
    memcpy(&_data_start_spi_slave, &initial_state, sizeof(initial_state));
    REG_WRITE(SPI2_W3_REG, 0xFE);
    REG_CLR_BIT(SPI2_DMA_CONF_REG, SPI2_DMA_AFIFO_RST_BITS_28);
    REG_SET_BIT(GDMA_OUT_LINK_CH0_REG, 1u << 20);
    REG_CLR_BIT(SPI2_DMA_CONF_REG, SPI2_DMA_AFIFO_RST_BITS_27);
    REG_SET_BIT(GDMA_IN_LINK_CH0_REG, 1u << 21);
    REG_WRITE(SPI2_W0_REG, 0x20200618);
    REG_WRITE(SPI2_W1_REG, 3);
    REG_WRITE(SPI2_W2_REG, 3);
    REG_WRITE(SPI2_W3_REG, 0xAA);
    REG_SET_BIT(PCR_GDMA_CONF_REG, PCR_CLK_EN);
    REG_SET_BIT(PCR_GDMA_CONF_REG, PCR_RST_EN);
    REG_CLR_BIT(PCR_GDMA_CONF_REG, PCR_RST_EN);
    REG_SET_BIT(GDMA_IN_CONF0_CH0_REG, 1u << 0);
    REG_CLR_BIT(GDMA_IN_CONF0_CH0_REG, 1u << 0);
    REG_SET_BIT(GDMA_OUT_CONF0_CH0_REG, 1u << 0);
    REG_CLR_BIT(GDMA_OUT_CONF0_CH0_REG, 1u << 0);
    REG_CLR_BIT(GDMA_IN_CONF0_CH0_REG, 1u << 2);
    REG_CLR_BIT(GDMA_OUT_CONF0_CH0_REG, 1u << 5);
    REG_CLR_BIT(GDMA_IN_CONF0_CH0_REG, 1u << 3);
    REG_WRITE(GDMA_OUT_CONF1_CH0_REG, 0);
    REG_WRITE(GDMA_IN_CONF1_CH0_REG, 0);
    REG_CLR_BIT(GDMA_IN_CONF1_CH0_REG, 1u << 12);
    REG_CLR_BIT(GDMA_OUT_CONF1_CH0_REG, 1u << 12);
    REG_CLR_BIT(GDMA_OUT_PERI_SEL_CH0_REG, 0x3F);
    REG_CLR_BIT(GDMA_IN_PERI_SEL_CH0_REG, 0x3F);
    _data_start_spi_slave.rx_state = 0;
    spi_slave_rom_rxdma_load((volatile uint32_t *)DR_REG_SPI2_BASE,
                             (void *)G_SPI_SLAVE_DWNLD_BUF_ADDR, 0x2000);
    REG_WRITE(SPI2_W1_REG, 0x8002);
    init_flg = true;
    REG_WRITE(INTMTX_CORE0_SPI_INTR_2_MAP_REG, 1);
    ets_isr_mask(1u << 1);
    ets_isr_attach(1, spi_slave_rom_isr_handler, &_data_start_spi_slave);
    ets_isr_unmask(1u << 1);
    esprv_intc_int_set_type(1, 0);
    esprv_intc_int_set_priority(1, 1);
    REG_SET_BIT(SPI2_DMA_INT_CLR_REG, SPI2_CMD7_INT);
    REG_SET_BIT(SPI2_DMA_INT_CLR_REG, SPI2_CMD8_INT);
    REG_SET_BIT(SPI2_DMA_INT_CLR_REG, SPI2_CMDA_INT);
    REG_WRITE(SPI2_W3_REG, 0xAA);
    spi_slave_rom_intr_enable((volatile uint32_t *)DR_REG_SPI2_BASE);
}

#define SPI_SLAVE_BUSY_LEN(reg) ((REG_READ(reg) >> 2) & 0xFFFFFF)

/* The download protocol of the UART, carried over the SPI slave port. */
void spi_slave_download(uint32_t *entry)
{
    volatile uint32_t *spi = (volatile uint32_t *)DR_REG_SPI2_BASE;
    uint8_t *buf = (uint8_t *)G_SPI_SLAVE_DWNLD_BUF_ADDR;
    uart_dwnld_pkt_t *pkt = (uart_dwnld_pkt_t *)buf;
    uart_dwnld_resp_t resp;
    uart_dwnld_ctx_t ctx;
    uint32_t err;

    tee_hal_config_master_mode(16, 0);
    spi_slave_rom_init();
    if (REG_READ(SPI2_W3_REG) == 0x55) {
        return;
    }
    memset(&resp, 0, sizeof(resp));
    err = 0;
    if (ets_efuse_download_modes_disabled()) {
        ets_printf("%s %u \n", "esp32h2/spi_slave_download.c", 325);
        for (;;) {
        }
    }
    ctx.state = 0;
    while (ctx.state != 2) {
        if (ets_efuse_download_modes_disabled()) {
            ets_printf("%s %u \n", "esp32h2/spi_slave_download.c", 329);
            for (;;) {
            }
        }
        memset(&resp, 0, sizeof(resp));
        resp.direction = 1;
        resp.size = 4;
        memset(buf, 0, 0x2000);
        spi_slave_rom_intr_enable(spi);

        uint32_t rx = _data_start_spi_slave.rx_state ^ 1;
        _data_start_spi_slave.rx_state = rx & ~2u;
        spi_slave_rom_rxdma_load(spi, buf, 0x2000);
        REG_WRITE(SPI2_W1_REG, rx | 0x8000);
        while (SPI_SLAVE_BUSY_LEN(SPI2_W1_REG) != 0) {
        }
        (void)REG_READ(SPI2_SLAVE1_REG);

        int status;
        if (buf[0] != 0) {
            goto bad_command;
        }
        switch (buf[1]) {
        case 5:
            status = MemDwnLdStartMsgProc(pkt, &err, &ctx);
            resp.command = 5;
            break;
        case 6:
            status = MemDwnLdStopReqMsgProc(pkt, &err, &ctx, entry);
            resp.command = 6;
            break;
        case 7:
            status = MemPacketSendReqMsgProc(pkt, &err, &ctx);
            resp.command = 7;
            break;
        case 9:
            status = UartRegWriteProc(pkt, &err);
            resp.command = 9;
            break;
        case 10:
            status = UartRegReadProc(pkt, &err, &resp.value);
            resp.command = 10;
            break;
        default:
        bad_command:
            err = 5;
            status = 1;
            break;
        }
        resp.data[0] = status != 0;
        resp.data[1] = err;
        resp.size = 4;

        spi_slave_rom_intr_enable(spi);
        if (!_data_start_spi_slave.tx_busy) {
            _data_start_spi_slave.tx_busy = 1;
            uint32_t tx = _data_start_spi_slave.tx_state ^ 1;
            _data_start_spi_slave.tx_state = tx & ~2u;
            spi_slave_rom_txdma_load(spi, &resp, 12);
            REG_WRITE(SPI2_W2_REG, tx | 0x30);
            while (SPI_SLAVE_BUSY_LEN(SPI2_W2_REG) != 0) {
            }
        }
    }
    REG_WRITE(SPI2_W3_REG, 0x55);
}
