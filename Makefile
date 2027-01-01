# ESP32-H2 BootROM byte-matching decompilation -- shortcuts for tools/.
#
#   make              compile src/**/*.c with riscv32-esp-elf-gcc to $(OUT)/
#   make import-sym   generate decomp/{funcs.txt,names.tsv,data_syms.tsv} from WOKWISYM + .ld
#   make match        per-function normalized byte match against the ROM, writes docs/progress/match.json
#   make match-s      byte-for-byte check of src/**/*.S against the ROM
#   make sha256       build a ROM image from src/ and compare its SHA-256 with the ROM
#   make match-lib    fingerprint/check ROM objects against libgcc.a
#   make permute      run C permuter: make permute FUNC=ets_delay_us
#   make progress     regenerate badges, charts, checklist and match leaderboard
#   make toolchain    download riscv32-esp-elf GCC into toolchain/ (gitignored)
#   make clean

ROM     ?= esp32-roms/roms/esp32h2-rom.bin
OUT     ?= out
IDA_DIR ?= $(HOME)/ida-pro-9.4
FUNC    ?=
TIME    ?= 15

.PHONY: all build import-sym match match-s match-lib sha256 permute progress toolchain ida-export clean check-rom

all: build

build:
	python3 tools/build.py $(OUT)

import-sym:
	python3 tools/import_sym.py

check-rom:
	@test -f "$(ROM)" || { echo "no ROM dump at $(ROM)"; exit 1; }

match: check-rom
	python3 tools/match_c.py $(ROM) --write -v

match-s: check-rom
	python3 tools/match_s.py $(ROM) -v

match-lib: check-rom
	python3 tools/match_lib.py $(ROM)

sha256: check-rom
	python3 tools/check_sha256.py -o $(OUT)/rom.bin

permute: check-rom
	@test -n "$(FUNC)" || { echo "usage: make permute FUNC=<name> [TIME=15]"; exit 1; }
	python3 tools/permuter.py $(FUNC) -t $(TIME)

progress:
	python3 tools/progress.py --checklist CHECKLIST.md
	python3 tools/progress_history.py --worktree
	python3 tools/match_table.py

toolchain:
	python3 tools/setup_toolchain.py

ida-export: check-rom
	python3 tools/export_ida.py --run-headless --ida-dir $(IDA_DIR) --rom $(ROM)

clean:
	rm -rf $(OUT)
