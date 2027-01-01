/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const uint16_t crc16_be_table[256];
extern const uint16_t crc16_le_table[256];
extern const uint32_t crc32_be_table[256];
extern const uint32_t crc32_le_table[256];
extern const uint8_t crc8_be_table[256];
extern const uint8_t crc8_le_table[256];
extern const uint8_t *const crc8_be_table_ptr;
extern const uint16_t *const crc16_be_table_ptr;
extern const uint32_t *const crc32_be_table_ptr;
extern const uint8_t *const crc8_le_table_ptr;
extern const uint16_t *const crc16_le_table_ptr;
extern const uint32_t *const crc32_le_table_ptr;

uint32_t crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len);
uint32_t crc32_be(uint32_t crc, const uint8_t *buf, uint32_t len);
uint16_t crc16_le(uint16_t crc, const uint8_t *buf, uint32_t len);
uint16_t crc16_be(uint16_t crc, const uint8_t *buf, uint32_t len);
uint8_t crc8_le(uint8_t crc, const uint8_t *buf, uint32_t len);
uint8_t crc8_be(uint8_t crc, const uint8_t *buf, uint32_t len);
uint8_t esp_crc8(const uint8_t *p, uint32_t len);

#ifdef __cplusplus
}
#endif
