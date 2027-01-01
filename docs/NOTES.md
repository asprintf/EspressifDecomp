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
- Embedded path: `crosstool-NG/.build/riscv32-esp-elf/src/newlib/newlib/libc/stdlib/rand.c`
- **Proven exact compiler:** `riscv32-esp-elf-gcc (crosstool-NG esp-2021r2-patch5) 8.4.0`
  - Confirmed via `rand` codegen (`lui 0x80000; xori -1; and` vs GCC 11's `slli 1; srli 1`), 29 exact raw `libgcc.a` matches, 24 exact raw `libc.a` matches, and **4/4 exact MD5 matches (2,660 / 2,660 bytes)** under `-Os -msave-restore`.
- Confirmed `-msave-restore` usage via calls into `save-restore.o` (`0x40017B72..0x40017BD2`).

## Third-Party Components Inventory
- **`libgcc.a`** (29 exact raw `.text` matches — recorded in `target.json` `libgcc_spans`, full list in `docs/progress/lib_matches.json`)
- **`newlib` (`libc.a` / `libc_nano.a`, sources in `src/third_party/newlib_*`)** — **24 exact raw `.text` objects + 13 token-exact syms** (`docs/progress/lib_matches.json`), including `memcpy` (190B), `fwalk` (206B), `strcmp` (286B), `setjmp`+`longjmp` (116B), `strlen` (104B), `strcpy` (98B), `rand_r` (84B), `memmove-stub` (74B), `memcmp` (72B), `strlcpy` (62B), `strstr` (54B), `strncat` (46B), `strncmp` (44B), `div`/`ldiv` (40B), `memrchr` (36B), `strncpy` (36B), `strcspn` (34B), `strspn` (34B), `memccpy` (32B), `strcat` (32B), `memchr` (26B), `strchr` (26B), `strnlen` (24B)
- **`MD5`** (`src/third_party/md5.c`, Colin Plumb 1993 via `esp-idf/components/esp_rom/linux/esp_rom_md5.c`) — **4/4 exact matches (2,660 / 2,660 bytes)**: `MD5Init`, `MD5Update`, `MD5Final`, `MD5Transform`
- **`miniz`** (`0x400056E6..0x40008554`, 21 functions + `mz_bitmasks`, ~11.9 KB): `tdefl_*`, `tinfl_*`, `mz_adler32`, `mz_free` (build macros in `esp-idf/components/esp_rom/include/miniz.h`)
