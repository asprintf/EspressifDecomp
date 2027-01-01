/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Partly based on ESP-IDF: components/esp_rom/esp32h2/include/esp32h2/rom/ets_sys.h */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void ets_intr_lock(void);
void ets_intr_unlock(void);
void ets_waiti0(void);
void ets_isr_attach(int intr, void (*handler)(void *), void *arg);
void ets_isr_mask(uint32_t mask);
void ets_isr_unmask(uint32_t mask);
void intr_matrix_set(int cpu_no, uint32_t model_num, uint32_t intr_num);

// External ROM interrupt controller functions (not yet reconstructed)
void intr_handler_set(int int_no, void (*fn)(void *), void *arg);
void esprv_intc_int_disable(int int_no);
void esprv_intc_int_enable(int int_no);
void esprv_intc_int_set_type(int intr, int type);
void esprv_intc_int_set_priority(int intr, int priority);
void esprv_intc_int_set_threshold(int threshold);

#ifdef __cplusplus
}
#endif
