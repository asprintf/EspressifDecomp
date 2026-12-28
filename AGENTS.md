# AGENTS.md — EspressifDecomp (ESP32-H2 BootROM)

Clean-room byte-matching decompilation of the **ESP32-H2** boot ROM (`esp32h2-rom.bin`, Build `20221101`).

## Target & Compiler
- **Image:** `esp32-roms/roms/esp32h2-rom.bin` (128 KB, base `0x40000000`, size `0x20000`, RISC-V RV32IMAC, ILP32)
- **Symbols:** `esp32-roms/roms/esp32h2-rom.sym` (`WOKWISYM`, 1,105 symbols, 790 sized entries in `0x40000000..0x40020000`)
- **Linker scripts / headers:** `esp-idf/components/esp_rom/esp32h2/`
- **Toolchain config:** `target.json` (`toolchain/riscv32-esp-elf/bin`, overridable via `$ESP_GCC_BIN`)
- **Per-component flags:** override with `/* CFLAGS: -O2 */` near the top of a `.c` file.

## Commands
```sh
make import-sym   # rebuild decomp/{funcs.txt,names.tsv,data_syms.tsv} from WOKWISYM + .ld
make toolchain    # download riscv32-esp-elf GCC into toolchain/
make build        # compile src/**/*.c to out/
make match        # compare compiled objects vs ROM, write docs/progress/match.json
make permute FUNC=<name> TIME=15   # run clean-C permuter on a single function
make progress     # regenerate CHECKLIST.md, docs/progress/matches.md, and SVG badges/charts
make clean        # remove out/
```

## Workflow
1. Pick functions from `decomp/funcs.txt` / `CHECKLIST.md`.
2. Implement clean C in `src/<module>.c` using shared headers.
3. Run `make match` and use `make permute FUNC=<name>` for stubborn register-allocation or ordering diffs.
4. Run `make progress` to regenerate `CHECKLIST.md`, `docs/progress/matches.md`, and badges/charts.

## Hard Rules
- Follow Espressif's C coding style in `src/` — see `docs/STYLE.md` and `.editorconfig`.
- Never hand-edit generated files: `CHECKLIST.md`, `docs/progress/*`.
- Keep `esp32-roms/`, `esp-idf/`, `toolchain/`, `out/`, `ida_export/`, and IDA databases (`*.i64`, `*.idb`) out of git commits.
- Prefer shared headers over duplicated `extern` prototypes across `.c` files.
- **Never use conventional commit prefixes** (`feat:`, `fix:`, `chore:`, etc.) — write plain, descriptive commit messages.
- **License:** Apache License 2.0 (same as Espressif).
