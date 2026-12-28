# ESP32-H2 BootROM Notes

## Image & Memory Map
- **File:** `esp32-roms/roms/esp32h2-rom.bin`
- **Base address:** `0x40000000`
- **Size:** `0x20000` (128 KB)
- **Build tag:** `20221101`
- **Architecture:** RISC-V `rv32imac` (`ilp32`, little-endian)

## Key Regions (from `esp32h2-rom.sym`)
- `0x40000000..0x400009FF`: ROM entry jump table (exported addresses in `esp32h2.rom.ld`)
- `0x40000A00..0x40000CFF`: `_vector_table`, `_interrupt_handler`, `_init`
- `0x40000CAC..`: `ets_*` hardware drivers (AES, bigint, delay, DS, HMAC, interrupts, SPI, UART, etc.)
- `0x4001xxxx`: libc / newlib / libgcc / rodata tables
- `0x4001FFE4..0x4001FFFF`: CRC table pointers and `ets_rom_layout_p`

## Compiler Fingerprinting
- ROM build date: `20221101`
- Target Espressif toolchain: `riscv32-esp-elf-gcc` (11.2.0 / 12.2.0 era — verify via `make match` and `make match-lib`).
