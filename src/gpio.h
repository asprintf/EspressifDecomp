/*
 * SPDX-FileCopyrightText: 2022-2023 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Partly based on ESP-IDF: components/esp_rom/esp32h2/include/esp32h2/rom/gpio.h */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void gpio_output_set(uint32_t set_mask, uint32_t clear_mask, uint32_t enable_mask, uint32_t disable_mask);
uint32_t gpio_input_get(void);
void gpio_pin_wakeup_enable(uint32_t i, uint32_t intr_state);
void gpio_pin_wakeup_disable(void);
void gpio_bypass_matrix_in(uint32_t signal_idx);
void gpio_matrix_in(uint32_t gpio, uint32_t signal_idx, uint32_t inv);
void gpio_matrix_out(uint32_t gpio, uint32_t signal_idx, uint32_t out_inv, uint32_t oen_inv);
void gpio_output_enable(uint32_t gpio);
void gpio_output_disable(uint32_t gpio);
void gpio_pad_select_gpio(uint32_t gpio_num);
void gpio_pad_set_drv(uint32_t gpio_num, uint32_t drv);
void gpio_pad_pullup(uint32_t gpio_num);
void gpio_pad_pulldown(uint32_t gpio_num);
void gpio_pad_input_enable(uint32_t gpio_num);
void gpio_pad_input_disable(uint32_t gpio_num);
void gpio_pad_unhold(uint32_t gpio_num);
void gpio_pad_hold(uint32_t gpio_num);

#ifdef __cplusplus
}
#endif
