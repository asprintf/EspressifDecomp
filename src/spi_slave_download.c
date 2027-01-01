/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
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

/* Defined here so that GCC addresses it through a section anchor, as the ROM does. */
spi_slave_state_t _data_start_spi_slave;

void spi_slave_rom_isr_handler(void *arg)
{
    spi_slave_state_t *state = (spi_slave_state_t *)arg;

    if ((REG_READ(SPI2_DMA_INT_RAW_REG) >> 9) & 1) {
        while (!GDMA.in_raw.in_suc_eof) {
        }
        GDMA.in_clr.in_suc_eof = 1;
        REG_SET_BIT(SPI2_DMA_INT_CLR_REG, SPI2_CMD7_INT);
        REG_WRITE(SPI2_W1_REG, state->rx.val);
    }
    if ((REG_READ(SPI2_DMA_INT_RAW_REG) >> 8) & 1) {
        while (!GDMA.out_raw.out_done) {
        }
        GDMA.out_clr.out_done = 1;
        REG_SET_BIT(SPI2_DMA_INT_CLR_REG, SPI2_CMD8_INT);
        REG_WRITE(SPI2_W2_REG, state->tx.val);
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

int spi_slave_rom_check_conn(void)
{
    return (*(volatile uint32_t *)(DR_REG_SPI2_BASE + 164u)) == 0xA5u;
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
    static const spi_slave_state_t initial_state = { .rx.val = 3, .tx.val = 3 };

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
    GDMA.out_link |= 1u << 20;
    REG_CLR_BIT(SPI2_DMA_CONF_REG, SPI2_DMA_AFIFO_RST_BITS_27);
    GDMA.in_link |= 1u << 21;
    REG_WRITE(SPI2_W0_REG, 0x20200618);
    REG_WRITE(SPI2_W1_REG, 3);
    REG_WRITE(SPI2_W2_REG, 3);
    REG_WRITE(SPI2_W3_REG, 0xAA);
    REG_SET_BIT(PCR_GDMA_CONF_REG, PCR_CLK_EN);
    REG_SET_BIT(PCR_GDMA_CONF_REG, PCR_RST_EN);
    REG_CLR_BIT(PCR_GDMA_CONF_REG, PCR_RST_EN);
    GDMA.in_conf0 |= 1u << 0;
    GDMA.in_conf0 &= ~(1u << 0);
    GDMA.out_conf0 |= 1u << 0;
    GDMA.out_conf0 &= ~(1u << 0);
    GDMA.in_conf0 &= ~(1u << 2);
    GDMA.out_conf0 &= ~(1u << 5);
    GDMA.in_conf0 &= ~(1u << 3);
    GDMA.out_conf1 = 0;
    GDMA.in_conf1 = 0;
    GDMA.in_conf1 &= ~(1u << 12);
    GDMA.out_conf1 &= ~(1u << 12);
    GDMA.out_peri_sel &= ~0x3F;
    GDMA.in_peri_sel &= ~0x3F;
    /* The interrupt handler reads this */
    *(volatile uint32_t *)&_data_start_spi_slave.rx.val = 0;
    spi_slave_rom_rxdma_load((volatile uint32_t *)DR_REG_SPI2_BASE,
                             _bss_start_shared_bufs.spi_slave_dwnld, 0x2000);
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

#define SPI_SLAVE_BUF _bss_start_shared_bufs.spi_slave_dwnld
#define SPI_SLAVE_PKT ((uart_dwnld_pkt_t *)SPI_SLAVE_BUF)
/* Bytes the host has not transferred yet */
#define SPI_SLAVE_BUSY_LEN(reg) ((REG_READ(reg) >> 2) & 0xFFFFFF)

/* The download protocol of the UART, carried over the SPI slave port. */
void spi_slave_download(uint32_t *entry)
{
    volatile uint32_t *spi = (volatile uint32_t *)DR_REG_SPI2_BASE;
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
        memset(SPI_SLAVE_BUF, 0, sizeof(SPI_SLAVE_BUF));
        spi_slave_rom_intr_enable(spi);

        spi_slave_link_t *rx = &_data_start_spi_slave.rx;
        rx->val ^= 1;
        uint32_t rx_ready = rx->val | (sizeof(SPI_SLAVE_BUF) << 2);
        rx->val &= ~2u;
        spi_slave_rom_rxdma_load(spi, SPI_SLAVE_BUF, sizeof(SPI_SLAVE_BUF));
        REG_WRITE(SPI2_W1_REG, rx_ready);
        while (SPI_SLAVE_BUSY_LEN(SPI2_W1_REG) != 0) {
        }
        (void)REG_READ(SPI2_SLAVE1_REG);

        int status;
        if (SPI_SLAVE_PKT->direction != 0) {
            err = 5;
            status = 1;
        } else switch (SPI_SLAVE_PKT->command) {
        case 5:
            status = MemDwnLdStartMsgProc(SPI_SLAVE_PKT, &err, &ctx);
            resp.command = 5;
            break;
        case 7:
            status = MemPacketSendReqMsgProc(SPI_SLAVE_PKT, &err, &ctx);
            resp.command = 7;
            break;
        case 6:
            status = MemDwnLdStopReqMsgProc(SPI_SLAVE_PKT, &err, &ctx, entry);
            resp.command = 6;
            break;
        case 9:
            status = UartRegWriteProc(SPI_SLAVE_PKT, &err);
            resp.command = 9;
            break;
        case 10:
            status = UartRegReadProc(SPI_SLAVE_PKT, &err, &resp.value);
            resp.command = 10;
            break;
        default:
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
            spi_slave_link_t *tx = &_data_start_spi_slave.tx;
            tx->val ^= 1;
            uint32_t tx_ready = tx->val | (12 << 2);
            tx->val &= ~2u;
            spi_slave_rom_txdma_load(spi, &resp, 12);
            REG_WRITE(SPI2_W2_REG, tx_ready);
            while (SPI_SLAVE_BUSY_LEN(SPI2_W2_REG) != 0) {
            }
        }
    }
    REG_WRITE(SPI2_W3_REG, 0x55);
}
