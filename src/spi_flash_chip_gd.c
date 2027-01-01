/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include "rom_ext.h"
#include "spi_flash_chip.h"

int spi_flash_chip_gd_probe(esp_flash_chip_t *chip, uint32_t flash_id)
{
    (void)chip;
    if ((flash_id >> 16) != 0xC8u) {
        return 0x105;
    }
    if ((flash_id & 0xDF00u) != 0x4000u) {
        return 0x105;
    }
    return 0;
}

int spi_flash_chip_gd_set_io_mode(esp_flash_chip_t *chip)
{
    uint32_t id = chip->chip_id;
    if ((id & 0xFF00u) == 0x6000u || (id & 0xFFu) <= 0x15u) {
        return spi_flash_common_set_io_mode(chip,
                                            (void *)spi_flash_common_write_status_16b_wrsr,
                                            (void *)spi_flash_common_read_status_16b_rdsr_rdsr2,
                                            0x200u);
    }
    return spi_flash_common_set_io_mode(chip,
                                            (void *)spi_flash_common_write_status_8b_wrsr2,
                                            (void *)spi_flash_common_read_status_8b_rdsr2,
                                            2u);
}

int spi_flash_chip_gd_get_io_mode(esp_flash_chip_t *chip, uint32_t *out_io_mode)
{
    uint32_t sr2;
    int err = spi_flash_common_read_status_8b_rdsr2(chip, &sr2);
    if (err == 0) {
        *out_io_mode = (sr2 << 1) & 4u;
    }
    return err;
}
