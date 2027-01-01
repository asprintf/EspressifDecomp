/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * What start.S copies to RAM and clears there. The real ROM has one entry per linker section, so many are empty.
 * The linker script made these tables; the variables below are the first and last ones of each section.
 */

    /* Copy to start, up to end, from offset in the initial values that follow the tables */
    .macro  COPY start, end, offset
    .word   \start, \end, _bss_table_end + \offset
    .endm

    .macro  CLEAR start, end
    .word   \start, \end
    .endm

    .section .rodata.data_tables, "a"
    .align  2
    .global _data_table_start, _data_table_end
    /* The ROM has one more empty entry in front of the table, which start.S does not read */
    COPY    rom_default_spiflash_legacy_data, rom_default_spiflash_legacy_data, 0x28
    .type   _data_table_start, @object
_data_table_start:
    COPY    rom_cache_internal_table_ptr, rom_cache_internal_table_ptr, 0x00
    COPY    rom_cache_internal_table_ptr, _bss_start_interface_cache, 0x00
    COPY    _data_end_interface_newlib, _data_end_interface_newlib, 0x04
    COPY    heap_tlsf_table_ptr, _bss_end_interface_heap, 0x04
    COPY    spi_flash_encryption, _data_end_interface_spi_flash_chips, 0x08
    COPY    esp_flash_api_funcs, _data_end_interface_esp_flash, 0x10
    COPY    rom_spiflash_legacy_data, _bss_start_interface_spiflash_legacy, 0x14
    COPY    ets_ops_table_ptr, _data_end_interface_common, 0x1c
    COPY    s_is_rsa, ets_intr_count, 0x20
    COPY    _data_start_spi_slave, _data_start_spi_slave, 0x24
    .rept   3
    COPY    _data_start_hal, _data_start_hal, 0x24
    .endr
    COPY    s_poison_check_region, s_poison_check_region, 0x80
    COPY    _data_start_uart, UartDev, 0x24
    COPY    _data_end_riscv, _data_end_riscv, 0x24
    COPY    _data_start_uart, _data_start_uart, 0x24
    COPY    rom_default_spiflash_legacy_data, flash_mmap_free_internal_cb, 0x28
    COPY    s_cache_drom_mmu_size, _putc1, 0x80
    .rept   2
    COPY    _putc1, _putc1, 0x88
    .endr
    COPY    s_ticks_per_us, common_mutex, 0x88
    .rept   4
    COPY    common_mutex, common_mutex, 0x8c
    .endr
    COPY    _data_start_c, _data_start_c, 0x8c
    .rept   6
    COPY    rom_default_spiflash_legacy_data, rom_default_spiflash_legacy_data, 0x28
    .endr
_data_table_end:
    .size   _data_table_start, . - _data_table_start

    .global _bss_table_start, _bss_table_end
    .type   _bss_table_start, @object
_bss_table_start:
    CLEAR   rom_cache_internal_table_ptr, rom_cache_internal_table_ptr
    CLEAR   _bss_start_interface_cache, _data_end_interface_newlib
    CLEAR   _data_end_interface_newlib, _bss_end_interface_newlib
    CLEAR   _bss_end_interface_heap, _bss_end_interface_heap
    CLEAR   _data_end_interface_spi_flash_chips, _data_end_interface_spi_flash_chips
    CLEAR   _data_end_interface_esp_flash, _bss_end_interface_esp_flash
    CLEAR   _bss_start_interface_spiflash_legacy, _bss_end_interface_spiflash_legacy
    CLEAR   _data_end_interface_common, _data_end_interface
    CLEAR   ets_intr_count, _data_start_spi_slave
    CLEAR   _data_start_spi_slave, _data_start_hal
    CLEAR   _data_start_hal, _data_start_hal
    CLEAR   _data_start_hal, _data_end_riscv
    CLEAR   s_poison_check_region, s_cache_drom_mmu_size
    CLEAR   UartDev, rom_default_spiflash_legacy_data
    CLEAR   _data_end_riscv, _data_start_uart
    CLEAR   _data_start_uart, _data_start_uart
    CLEAR   flash_mmap_free_internal_cb, s_poison_check_region
    .rept   2
    CLEAR   _putc1, _putc1
    .endr
    CLEAR   _putc1, s_ticks_per_us
    .rept   4
    CLEAR   common_mutex, common_mutex
    .endr
    CLEAR   common_mutex, _data_start_c
    CLEAR   _data_start_c, _data_start_c
    .rept   6
    CLEAR   rom_default_spiflash_legacy_data, rom_default_spiflash_legacy_data
    .endr
_bss_table_end:
    .size   _bss_table_start, . - _bss_table_start
