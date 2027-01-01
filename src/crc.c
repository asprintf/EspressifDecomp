/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "crc.h"

uint32_t crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len)
{
    crc = ~crc;
    while (len > 3 && ((uintptr_t)buf & 3) == 0) {
        uint32_t word = *(const uint32_t *)buf;
        buf += 4;
        len -= 4;
        crc = crc32_le_table[(uint8_t)(crc ^ word)] ^ (crc >> 8);
        crc = crc32_le_table[(uint8_t)(crc ^ (word >> 8))] ^ (crc >> 8);
        crc = crc32_le_table[(uint8_t)(crc ^ (word >> 16))] ^ (crc >> 8);
        crc = crc32_le_table[(uint8_t)(crc ^ (word >> 24))] ^ (crc >> 8);
    }
    for (int i = 0; i != len; i++) {
        crc = crc32_le_table[(uint8_t)(crc ^ buf[i])] ^ (crc >> 8);
    }
    return ~crc;
}

uint32_t crc32_be(uint32_t crc, const uint8_t *buf, uint32_t len)
{
    crc = ~crc;
    for (uint32_t i = 0; i != len; i++) {
        uint8_t b = buf[i];
        crc = crc32_be_table[(crc >> 24) ^ b] ^ (crc << 8);
    }
    return ~crc;
}

uint16_t crc16_le(uint16_t crc, const uint8_t *buf, uint32_t len)
{
    crc = (uint16_t)~crc;
    for (uint32_t i = 0; i != len; i++) {
        crc = (uint16_t)(crc16_le_table[(uint8_t)(buf[i] ^ crc)] ^ (crc >> 8));
    }
    return (uint16_t)~crc;
}

uint16_t crc16_be(uint16_t crc, const uint8_t *buf, uint32_t len)
{
    crc = (uint16_t)~crc;
    for (uint32_t i = 0; i != len; i++) {
        crc = (uint16_t)(crc16_be_table[(crc >> 8) ^ buf[i]] ^ (crc << 8));
    }
    return (uint16_t)~crc;
}

uint8_t crc8_le(uint8_t crc, const uint8_t *buf, uint32_t len)
{
    crc = (uint8_t)~crc;
    for (uint32_t i = 0; i != len; i++) {
        crc = crc8_le_table[(uint8_t)(crc ^ buf[i])];
    }
    return (uint8_t)~crc;
}

uint8_t crc8_be(uint8_t crc, const uint8_t *buf, uint32_t len)
{
    crc = (uint8_t)~crc;
    for (uint32_t i = 0; i != len; i++) {
        crc = crc8_be_table[(uint8_t)(crc ^ buf[i])];
    }
    return (uint8_t)~crc;
}

uint8_t esp_crc8(const uint8_t *p, uint32_t len)
{
    const uint8_t *end = p + len;
    uint8_t crc = 0;
    while (p != end) {
        crc ^= *p++;
        uint8_t bit = 8;
        do {
            uint8_t carry = crc & 1u;
            crc >>= 1;
            if (carry != 0u) {
                crc ^= 0x8Cu;
            }
            bit--;
        } while (bit != 0u);
    }
    return crc;
}
