# EspressifDecomp

Byte-matching decompilation of the **ESP32-H2** boot ROM (`esp32h2-rom.bin`).

- **Target:** RISC-V RV32IMAC (ILP32), base `0x40000000`, size `128 KB` (`0x20000`)
- **ROM Build:** `20221101` (supplied locally in `esp32-roms/roms/esp32h2-rom.bin`)
- **Tooling:** adapted from `NspireDecomp` (progress badges/treemap/history, relocation-aware byte matcher, clean-C permuter)

## Progress

![functions](docs/progress/badge.svg) ![code bytes](docs/progress/badge-bytes.svg) ![GCC byte match](docs/progress/badge-match.svg) ![last 7 days](docs/progress/badge-week.svg)

![progress](docs/progress/progress.svg)

[Per-function checklist](CHECKLIST.md) | [Byte-match leaderboard](docs/progress/matches.md) | [History](docs/progress/history.md)

![history](docs/progress/history.svg)

Everything above is generated from the repository itself, never edited by hand:
```sh
make match
make progress
```

## Setup
```sh
make import-sym
make toolchain
make build
make match
make progress
```

## Credits and license
The ESP32-H2 boot ROM was written by [Espressif Systems](https://www.espressif.com), and many names, types and functions
here come from [ESP-IDF](https://github.com/espressif/esp-idf), which is under the Apache License 2.0. This is an
unofficial project, not affiliated with or endorsed by Espressif.

The ROM also contains newlib, TLSF, miniz and an MD5 implementation. They are in `src/third_party/` under their own
licenses; [its README](src/third_party/README.md) lists the authors.

Everything else is licensed under the [Apache License 2.0](LICENSE).
