/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "ets_intr.h"
#include "gpio.h"
#include "rom_regs.h"

void gpio_output_set(uint32_t set_mask, uint32_t clear_mask, uint32_t enable_mask, uint32_t disable_mask)
{
    REG_WRITE(GPIO_OUT_W1TS_REG, set_mask);
    REG_WRITE(GPIO_OUT_W1TC_REG, clear_mask);
    REG_WRITE(GPIO_ENABLE_W1TS_REG, enable_mask);
    REG_WRITE(GPIO_ENABLE_W1TC_REG, disable_mask);
}

uint32_t gpio_input_get(void)
{
    return REG_READ(GPIO_IN_REG);
}

void gpio_pin_wakeup_enable(uint32_t i, uint32_t intr_state)
{
    ets_intr_lock();
    uint32_t val = REG_READ(GPIO_PIN_REG(i));
    val = ((intr_state << 7) | (val & ~GPIO_PIN_INT_TYPE_M)) | GPIO_PIN_WAKEUP_EN;
    REG_WRITE(GPIO_PIN_REG(i), val);
    ets_intr_unlock();
}

void gpio_pin_wakeup_disable(void)
{
    for (uint32_t i = 0; i < 32; i++) {
        uint32_t val = REG_READ(GPIO_PIN_REG(i));
        if (val & GPIO_PIN_WAKEUP_EN) {
            val &= ~(GPIO_PIN_WAKEUP_EN | GPIO_PIN_INT_TYPE_M);
            REG_WRITE(GPIO_PIN_REG(i), val);
        }
    }
}

void gpio_bypass_matrix_in(uint32_t signal_idx)
{
    uint32_t val = REG_READ(GPIO_FUNC_IN_SEL(signal_idx));
    val &= ~GPIO_SIG_IN_SEL_M;
    REG_WRITE(GPIO_FUNC_IN_SEL(signal_idx), val);
}

void gpio_matrix_in(uint32_t gpio, uint32_t signal_idx, uint32_t inv)
{
    volatile uint32_t *reg = (volatile uint32_t *)GPIO_FUNC_IN_SEL(signal_idx);
    uint32_t val = gpio;
    if (inv) {
        val |= GPIO_SIG_IN_INV_M;
    }
    if (gpio != GPIO_FUNC_IN_GPIO_SEL) {
        val |= GPIO_SIG_IN_SEL_M;
    }
    *reg = val;
}

void gpio_matrix_out(uint32_t gpio, uint32_t signal_idx, uint32_t out_inv, uint32_t oen_inv)
{
    if (gpio > GPIO_MAX_PIN) {
        return;
    }
    uint32_t val = signal_idx;
    if (out_inv) {
        val |= GPIO_SIG_OUT_INV_M;
    }
    if (oen_inv) {
        val |= GPIO_SIG_OEN_INV_M;
    }
    REG_WRITE(GPIO_FUNC_OUT_SEL(gpio), val);
    REG_WRITE(GPIO_ENABLE_W1TS_REG, 1u << gpio);
}

void gpio_output_enable(uint32_t gpio)
{
    if (gpio > GPIO_MAX_PIN) {
        return;
    }
    REG_SET_BIT(GPIO_ENABLE_REG, 1u << gpio);
}

void gpio_output_disable(uint32_t gpio)
{
    if (gpio > GPIO_MAX_PIN) {
        return;
    }
    REG_CLR_BIT(GPIO_ENABLE_REG, 1u << gpio);
}

void gpio_pad_select_gpio(uint32_t gpio_num)
{
    if (gpio_num > IO_MUX_MAX_PIN) {
        return;
    }
    uint32_t val = REG_READ(IO_MUX_PIN_REG(gpio_num));
    val = (val & ~IO_MUX_MCU_SEL_M) | IO_MUX_MCU_SEL_GPIO;
    REG_WRITE(IO_MUX_PIN_REG(gpio_num), val);
}

void gpio_pad_set_drv(uint32_t gpio_num, uint32_t drv)
{
    if (gpio_num > IO_MUX_MAX_PIN) {
        return;
    }
    uint32_t drv_bits = (drv << 10) & IO_MUX_FUN_DRV_M;
    uint32_t val = REG_READ(IO_MUX_PIN_REG(gpio_num)) & ~IO_MUX_FUN_DRV_M;
    REG_WRITE(IO_MUX_PIN_REG(gpio_num), drv_bits | val);
}

void gpio_pad_pullup(uint32_t gpio_num)
{
    if (gpio_num > IO_MUX_MAX_PIN) {
        return;
    }
    REG_CLR_BIT(IO_MUX_PIN_REG(gpio_num), IO_MUX_FUN_WPD);
    REG_SET_BIT(IO_MUX_PIN_REG(gpio_num), IO_MUX_FUN_WPU);
}

void gpio_pad_pulldown(uint32_t gpio_num)
{
    if (gpio_num > IO_MUX_MAX_PIN) {
        return;
    }
    REG_CLR_BIT(IO_MUX_PIN_REG(gpio_num), IO_MUX_FUN_WPU);
    REG_SET_BIT(IO_MUX_PIN_REG(gpio_num), IO_MUX_FUN_WPD);
}

void gpio_pad_input_enable(uint32_t gpio_num)
{
    if (gpio_num > IO_MUX_MAX_PIN) {
        return;
    }
    REG_SET_BIT(IO_MUX_PIN_REG(gpio_num), IO_MUX_FUN_IE);
}

void gpio_pad_input_disable(uint32_t gpio_num)
{
    if (gpio_num > IO_MUX_MAX_PIN) {
        return;
    }
    REG_CLR_BIT(IO_MUX_PIN_REG(gpio_num), IO_MUX_FUN_IE);
}

void gpio_pad_unhold(uint32_t gpio_num)
{
    if (gpio_num > GPIO_MAX_PIN) {
        return;
    }
    REG_CLR_BIT(LP_SYS_GPIO_HOLD_REG, 1u << gpio_num);
}

void gpio_pad_hold(uint32_t gpio_num)
{
    if (gpio_num > GPIO_MAX_PIN) {
        return;
    }
    REG_SET_BIT(LP_SYS_GPIO_HOLD_REG, 1u << gpio_num);
}
