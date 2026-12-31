#!/usr/bin/env python3
"""Import WOKWISYM (.sym) + ESP-IDF linker scripts (.ld) into decomp/*.

Generates:
  decomp/funcs.txt      <hex_addr> <mode> <size>   (mode=0 for RV32/Xtensa)
  decomp/names.tsv      addr\tname\tevidence
  decomp/data_syms.tsv  addr\tname\tevidence

usage: tools/import_sym.py [--config target.json]
"""
import argparse
import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LD_ASSIGN = re.compile(r"^\s*(?:PROVIDE\s*\(\s*)?([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(0x[0-9A-Fa-f]+)\s*\)?\s*;", re.M)

# Known data table / non-code symbols inside the ROM address window
DATA_NAME_HINTS = re.compile(
    r"(_table|_ptr|_layout|sdesc\.|exc_cause_table|\.rodata|_str$|_lut$|^crc\d+_.*table|^rom_default_)"
)


def parse_wokwisym(path: Path) -> list[tuple[int, int, str]]:
    data = path.read_bytes()
    if data[:8] != b"WOKWISYM":
        raise ValueError(f"{path}: unexpected magic {data[:8]!r}")
    _ver, _hdr_count = struct.unpack_from("<II", data, 8)
    pos = 16
    syms = []
    while pos + 12 <= len(data):
        addr, size, nlen = struct.unpack_from("<III", data, pos)
        pos += 12
        if pos + nlen > len(data):
            break
        name = data[pos : pos + nlen].decode("utf-8", "replace")
        pos += nlen
        syms.append((addr, size, name))
    return syms


def parse_ld_dir(ld_dir: Path) -> dict[str, int]:
    out: dict[str, int] = {}
    if not ld_dir.is_dir():
        return out
    for ld in sorted(ld_dir.glob("*.ld")):
        text = ld.read_text(errors="replace")
        for m in LD_ASSIGN.finditer(text):
            out.setdefault(m.group(1), int(m.group(2), 16))
    return out


def sanitize_c_name(name: str) -> str:
    # GCC static clones like check_condCOUNTER.3875 -> keep original in names.tsv,
    # or sanitize only if needed by callers. Here we preserve exact symbol names.
    return name.strip()


def is_data_sym(name: str, addr: int, size: int, rom_base: int, rom_end: int, text_end: int) -> bool:
    if not (rom_base <= addr < rom_end):
        return True
    if size == 0:
        return False
    # Everything past the end of the code is .rodata
    if addr >= text_end or DATA_NAME_HINTS.search(name):
        return True
    return False


def main(argv=None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--config", default=str(ROOT / "target.json"))
    args = ap.parse_args(argv)

    cfg = json.loads(Path(args.config).read_text())
    rom_base = int(cfg["rom_base"], 16)
    rom_size = int(cfg["rom_size"], 16)
    rom_end = rom_base + rom_size
    text_end = int(cfg.get("text_end", hex(rom_end)), 16)
    sym_path = ROOT / cfg["sym_path"]
    ld_dir = ROOT / cfg["ld_dir"]

    syms = parse_wokwisym(sym_path)
    ld_syms = parse_ld_dir(ld_dir)

    # Deduplicate by address, preferring non-zero size and cleaner names
    by_addr: dict[int, tuple[int, str, str]] = {}
    data_syms: dict[int, tuple[str, str]] = {}

    for addr, size, raw_name in syms:
        name = sanitize_c_name(raw_name)
        if not name:
            continue
        if rom_base <= addr < rom_end:
            if is_data_sym(name, addr, size, rom_base, rom_end, text_end):
                data_syms.setdefault(addr, (name, "wokwisym"))
                continue
            if size == 0:
                continue
            prev = by_addr.get(addr)
            if prev is None or (size > prev[0]) or (size == prev[0] and "." in prev[1] and "." not in name):
                by_addr[addr] = (size, name, "wokwisym")
        elif addr != 0:
            data_syms.setdefault(addr, (name, "wokwisym"))

    # Add LD symbols that aren't already present as data (note: on ESP32-H2,
    # esp32h2.rom.ld addresses are often jump-table trampolines in 0x40000000..0x400009FF).
    ld_by_addr: dict[int, str] = {}
    for name, addr in ld_syms.items():
        ld_by_addr.setdefault(addr, name)
        if not (rom_base <= addr < rom_end):
            data_syms.setdefault(addr, (name, "esp-idf-ld"))

    # Sort functions and cap any overlapping spans so total bytes <= rom_size
    sorted_addrs = sorted(by_addr)
    funcs = []
    for idx, addr in enumerate(sorted_addrs):
        size, name, ev = by_addr[addr]
        # Skip jump-table entries inside 0x40000000..0x400009FF if they are 4-byte aliases
        # Keep real functions with size > 0
        if idx + 1 < len(sorted_addrs):
            next_addr = sorted_addrs[idx + 1]
            if addr + size > next_addr:
                size = max(next_addr - addr, 0)
        if size <= 0:
            continue
        if addr + size > rom_end:
            size = rom_end - addr
        if name in ld_syms and ev == "wokwisym":
            ev = "wokwisym+esp-idf-ld"
        funcs.append((addr, size, name, ev))

    decomp = ROOT / "decomp"
    decomp.mkdir(parents=True, exist_ok=True)

    with (decomp / "funcs.txt").open("w") as f:
        f.write(f"# {cfg['name']} ROM functions (imported from {cfg['sym_path']})\n")
        f.write("# addr\tmode\tsize\n")
        for addr, size, _name, _ev in funcs:
            f.write(f"0x{addr:08X}\t0\t{size}\n")

    # Names added by hand (evidence other than the two imported sources) are kept
    names_path = decomp / "names.tsv"
    rows = {addr: (name, ev) for addr, _size, name, ev in funcs}
    if names_path.is_file():
        for line in names_path.read_text().splitlines()[1:]:
            addr, name, ev = line.split("\t")
            if "wokwisym" not in ev and "esp-idf-ld" not in ev:
                rows[int(addr, 16)] = (name, ev)
    with names_path.open("w") as f:
        f.write("addr\tname\tevidence\n")
        for addr in sorted(rows):
            name, ev = rows[addr]
            f.write(f"0x{addr:08X}\t{name}\t{ev}\n")

    with (decomp / "data_syms.tsv").open("w") as f:
        f.write("addr\tname\tevidence\n")
        for addr in sorted(data_syms):
            name, ev = data_syms[addr]
            f.write(f"0x{addr:08X}\t{name}\t{ev}\n")

    total_bytes = sum(s for _a, s, _n, _e in funcs)
    print(
        f"import_sym: wrote {len(funcs)} functions ({total_bytes:,} bytes), "
        f"{len(data_syms)} data/MMIO symbols to {decomp}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
