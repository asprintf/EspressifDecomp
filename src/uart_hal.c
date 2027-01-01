/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "gpio.h"
#include "rom_regs.h"
#include "uart_hal.h"

void uart_ll_update(uint32_t uart_no)
{
    while (REG_READ(UART_ID_REG(uart_no)) & UART_REG_UPDATE) {
    }
    REG_SET_BIT(UART_ID_REG(uart_no), UART_REG_UPDATE);
}

void uart_hal_core_rst(uint32_t uart_no, uint32_t reset)
{
    (void)uart_no;
    (void)reset;
}

void uart_hal_clk_enable(uint32_t uart_no)
{
    REG_WRITE(UART_CLK_CONF_REG(uart_no), 0x03000000u);
    if (uart_no == 0u) {
        REG_WRITE(PCR_UART0_SCLK_CONF_REG, 0x00400000u);
        REG_CLR_BIT(PCR_UART0_SCLK_CONF_REG, 0x000FF000u);
    } else if (uart_no == 1u) {
        REG_WRITE(PCR_UART1_SCLK_CONF_REG, 0x00400000u);
        REG_CLR_BIT(PCR_UART1_SCLK_CONF_REG, 0x000FF000u);
    }
}

void uart_hal_clr_intsts_mask(uint32_t uart_no, uint32_t mask)
{
    REG_WRITE(UART_INT_CLR_REG(uart_no), mask);
}

void uart_hal_enable_intr_mask(uint32_t uart_no, uint32_t mask)
{
    REG_WRITE(UART_INT_ENA_REG(uart_no), mask | REG_READ(UART_INT_ENA_REG(uart_no)));
}

void uart_hal_disable_intr_mask(uint32_t uart_no, uint32_t mask)
{
    REG_WRITE(UART_INT_ENA_REG(uart_no), (~mask) & REG_READ(UART_INT_ENA_REG(uart_no)));
}

uint32_t uart_hal_get_intsts_mask(uint32_t uart_no, uint32_t mask)
{
    return REG_READ(UART_INT_ST_REG(uart_no)) & mask;
}

void uart_hal_enable_autobaud(uint32_t uart_no)
{
    REG_SET_BIT(UART_CONF0_REG(uart_no), UART_AUTOBAUD_EN);
    uart_ll_update(uart_no);
}

void uart_hal_disable_autobaud(uint32_t uart_no)
{
    REG_CLR_BIT(UART_CONF0_REG(uart_no), UART_AUTOBAUD_EN);
    uart_ll_update(uart_no);
}

uint32_t uart_hal_get_autobaud_sts(uint32_t uart_no)
{
    return REG_READ(UART_CONF0_REG(uart_no)) & UART_AUTOBAUD_EN;
}

void uart_hal_enable_glitch_filter(uint32_t uart_no)
{
    REG_SET_BIT(UART_RX_FILT_REG(uart_no), UART_GLITCH_FILT_EN);
}

void uart_hal_set_glitch_filter(uint32_t uart_no, uint32_t filt)
{
    uint32_t val = REG_READ(UART_RX_FILT_REG(uart_no)) & ~UART_GLITCH_FILT_M;
    REG_WRITE(UART_RX_FILT_REG(uart_no), filt | val);
}

uint32_t uart_hal_get_rxd_edge_cnt(uint32_t uart_no)
{
    return REG_READ(UART_RXD_CNT_REG(uart_no)) & 0x3FFu;
}

uint32_t uart_hal_get_low_pulse_cnt(uint32_t uart_no)
{
    return REG_READ(UART_LOWPULSE_REG(uart_no)) & 0xFFFu;
}

uint32_t uart_hal_get_high_pulse_cnt(uint32_t uart_no)
{
    return REG_READ(UART_HIGHPULSE_REG(uart_no)) & 0xFFFu;
}

void uart_hal_txfifo_rst(uint32_t uart_no)
{
    REG_SET_BIT(UART_CONF0_REG(uart_no), 1u << 23);
    uart_ll_update(uart_no);
    REG_CLR_BIT(UART_CONF0_REG(uart_no), 1u << 23);
    uart_ll_update(uart_no);
}

void uart_hal_rxfifo_rst(uint32_t uart_no)
{
    REG_SET_BIT(UART_CONF0_REG(uart_no), 1u << 22);
    uart_ll_update(uart_no);
    REG_CLR_BIT(UART_CONF0_REG(uart_no), 1u << 22);
    uart_ll_update(uart_no);
}

void uart_hal_set_rx_stop_err(uint32_t uart_no)
{
    REG_SET_BIT(UART_CONF0_REG(uart_no), UART_ERR_WR_MASK);
    uart_ll_update(uart_no);
}

uint32_t uart_hal_get_txfifo_count(uint32_t uart_no)
{
    return (REG_READ(UART_STATUS_REG(uart_no)) >> 16) & 0xFFu;
}

uint32_t uart_hal_get_rxfifo_count(uint32_t uart_no)
{
    return REG_READ(UART_STATUS_REG(uart_no)) & 0xFFu;
}

void uart_hal_clk_set_div(uint32_t uart_no, uint32_t div)
{
    uint32_t val = REG_READ(UART_CLKDIV_REG(uart_no)) & ~UART_CLKDIV_M;
    REG_WRITE(UART_CLKDIV_REG(uart_no), ((div >> 4) & UART_CLKDIV_M) | val);
    val = REG_READ(UART_CLKDIV_REG(uart_no)) & ~UART_CLKDIV_FRAG_M;
    REG_WRITE(UART_CLKDIV_REG(uart_no), ((div << 20) & UART_CLKDIV_FRAG_M) | val);
    uart_ll_update(uart_no);
}

void uart_hal_clk_source_sel(uint32_t uart_no, uint32_t src)
{
    if (uart_no == 0) {
        uint32_t val = REG_READ(PCR_UART0_SCLK_CONF_REG) & ~PCR_UART_SCLK_SEL_M;
        REG_WRITE(PCR_UART0_SCLK_CONF_REG, ((src << 20) & PCR_UART_SCLK_SEL_M) | val);
    } else if (uart_no == 1) {
        uint32_t val = REG_READ(PCR_UART1_SCLK_CONF_REG) & ~PCR_UART_SCLK_SEL_M;
        REG_WRITE(PCR_UART1_SCLK_CONF_REG, ((src << 20) & PCR_UART_SCLK_SEL_M) | val);
    }
}

void uart_hal_set_parity(uint32_t uart_no, uint32_t parity)
{
    uint32_t val = REG_READ(UART_CONF0_REG(uart_no));
    uint32_t p = parity & UART_PARITY_M;
    REG_WRITE(UART_CONF0_REG(uart_no), (val & ~UART_PARITY_M) | p);
    uart_ll_update(uart_no);
}

void uart_hal_set_stop_bits_num(uint32_t uart_no, uint32_t stop_bits)
{
    uint32_t val = REG_READ(UART_CONF0_REG(uart_no)) & ~UART_STOP_BIT_NUM_M;
    REG_WRITE(UART_CONF0_REG(uart_no), ((stop_bits << 4) & UART_STOP_BIT_NUM_M) | val);
    uart_ll_update(uart_no);
}

void uart_hal_set_data_bits_num(uint32_t uart_no, uint32_t data_bits)
{
    uint32_t val = REG_READ(UART_CONF0_REG(uart_no)) & ~UART_BIT_NUM_M;
    REG_WRITE(UART_CONF0_REG(uart_no), ((data_bits << 2) & UART_BIT_NUM_M) | val);
    uart_ll_update(uart_no);
}

void uart_hal_set_rxfifo_trigger(uint32_t uart_no, uint32_t thr)
{
    uint32_t val = REG_READ(UART_CONF1_REG(uart_no));
    uint32_t t = thr & 0xFFu;
    REG_WRITE(UART_CONF1_REG(uart_no), (val & ~0xFFu) | t);
}

void uart_hal_write_fifo(uint32_t uart_no, uint8_t ch)
{
    REG_WRITE(UART_FIFO_REG(uart_no), ch);
}

uint8_t uart_hal_read_fifo(uint32_t uart_no)
{
    return (uint8_t)(REG_READ(UART_FIFO_REG(uart_no)) & 0xFFu);
}

uint32_t uart_hal_get_fsm_status(uint32_t uart_no)
{
    return (REG_READ(UART_FSM_STATUS_REG(uart_no)) >> 4) & 0xFu;
}

void uart_hal_gpio_tx_config(uint32_t uart_no, uint32_t gpio_num)
{
    if (uart_no != 0) {
        return;
    }
    REG_CLR_BIT(IO_MUX_GPIO24_REG, IO_MUX_MCU_SEL_M);
    REG_SET_BIT(IO_MUX_PIN_REG(gpio_num), IO_MUX_FUN_WPU);
    gpio_pad_unhold(gpio_num);
}

void uart_hal_gpio_rx_config(uint32_t uart_no, uint32_t gpio_num)
{
    if (uart_no != 0) {
        return;
    }
    REG_CLR_BIT(IO_MUX_GPIO23_REG, IO_MUX_MCU_SEL_M);
    REG_SET_BIT(IO_MUX_PIN_REG(gpio_num), IO_MUX_FUN_WPU);
    gpio_pad_unhold(gpio_num);
}
