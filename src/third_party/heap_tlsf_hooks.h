/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Heap poisoning hooks that the ESP32-H2 ROM adds to TLSF. */
#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef void (*poison_fill_t)(void *start, size_t size, bool is_free);
typedef bool (*poison_check_t)(void *start, size_t size, bool is_free, bool print_errors);

/* Defined by the ROM linker script. */
extern poison_fill_t s_poison_fill_region;
extern poison_check_t s_poison_check_region;
