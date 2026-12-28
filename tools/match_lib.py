#!/usr/bin/env python3
"""Scan libgcc.a and newlib libc.a/libc_nano.a objects against the ROM.

Performs both:
  1. Exact raw .text byte search in the ROM image.
  2. Normalized token comparison against decomp/names.tsv for objects with
     relocations (calls/branches/data references).

usage: tools/match_lib.py [ROM_PATH] [--write]
"""
import argparse
import csv
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build
import match_c


def find_target_libs(tc_bin: Path, prefix: str, cfg: dict) -> list[Path]:
    libs: list[Path] = []
    libgcc = build.find_libgcc(tc_bin, prefix, cfg)
    if libgcc:
        libs.append(libgcc)
    tc_root = tc_bin.parent
    for pat in ("rv32imc/ilp32/libc.a", "rv32imc/ilp32/libc_nano.a"):
        for p in sorted(tc_root.rglob(pat)):
            if p not in libs:
                libs.append(p)
    return libs


def scan_archive_exact(tc_bin: Path, prefix: str, lib: Path, rom: bytes, rom_base: int) -> list[tuple[str, int, int]]:
    ar = tc_bin / f"{prefix}ar"
    objcopy = tc_bin / f"{prefix}objcopy"
    hits: list[tuple[str, int, int]] = []
    with tempfile.TemporaryDirectory() as td:
        subprocess.check_call([str(ar), "x", str(lib)], cwd=td)
        for obj in sorted(Path(td).glob("*.o")):
            out = obj.with_suffix(".bin")
            res = subprocess.run(
                [str(objcopy), "-O", "binary", "-j", ".text", str(obj), str(out)],
                capture_output=True,
            )
            if res.returncode != 0 or not out.is_file():
                continue
            blob = out.read_bytes()
            if len(blob) < 16:
                continue
            idx = rom.find(blob)
            if idx >= 0:
                hits.append((obj.name, rom_base + idx, len(blob)))
    return hits


def scan_archive_symbols(
    tc_bin: Path,
    prefix: str,
    lib: Path,
    rom: bytes,
    rom_base: int,
    name_addrs: dict[str, int],
    addr_names: dict[int, str],
    func_sizes: dict[int, int],
) -> list[tuple[str, str, int, int, float]]:
    """Compare individual symbols in archive objects against ROM via match_c."""
    ar = tc_bin / f"{prefix}ar"
    nm = tc_bin / f"{prefix}nm"
    matches: list[tuple[str, str, int, int, float]] = []
    seen: set[str] = set()
    with tempfile.TemporaryDirectory() as td:
        subprocess.check_call([str(ar), "x", str(lib)], cwd=td)
        for obj in sorted(Path(td).glob("*.o")):
            res = subprocess.run([str(nm), "-g", "--defined-only", str(obj)], capture_output=True, text=True)
            if res.returncode != 0:
                continue
            for line in res.stdout.splitlines():
                parts = line.split()
                if len(parts) < 3 or parts[1] not in ("T", "W"):
                    continue
                sym = parts[2]
                if sym in seen or sym not in name_addrs:
                    continue
                addr = name_addrs[sym]
                size = func_sizes.get(addr, 0)
                if size <= 0:
                    continue
                rom_toks = match_c.parse_rom_slice(tc_bin, prefix, rom, rom_base, addr, size, addr_names)
                obj_toks = match_c.parse_objdump_section(tc_bin, prefix, obj, sym)
                if not rom_toks or not obj_toks:
                    continue
                eq = rom_toks == obj_toks
                score = 1.0 if eq else match_c.score_tokens(rom_toks, obj_toks)
                if eq or score >= 0.9:
                    seen.add(sym)
                    matches.append((obj.name, sym, addr, size, score))
    return matches


def main(argv=None) -> int:
    cfg = build.load_config()
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", nargs="?", default=str(ROOT / cfg["rom_path"]))
    ap.add_argument("--write", action="store_true")
    args = ap.parse_args(argv)

    tc, prefix = build.find_toolchain(cfg)
    if not tc:
        sys.exit(f"match_lib: {prefix}gcc not found")

    rom_base = int(cfg["rom_base"], 16)
    rom_size = int(cfg["rom_size"], 16)
    rom = Path(args.rom).read_bytes()[:rom_size]
    name_addrs = match_c.load_names()
    addr_names = {a: n for n, a in name_addrs.items()}
    func_sizes = match_c.load_funcs()

    libs = find_target_libs(tc, prefix, cfg)
    summary: dict[str, dict] = {}
    for lib in libs:
        rel_lib = str(lib.relative_to(tc.parent))
        print(f"=== {rel_lib} ===")
        exact = scan_archive_exact(tc, prefix, lib, rom, rom_base)
        for obj_name, addr, sz in exact:
            print(f"  [RAW  ] 0x{addr:08X} ({sz:4d}B) {obj_name}")
        sym_hits = scan_archive_symbols(tc, prefix, lib, rom, rom_base, name_addrs, addr_names, func_sizes)
        exact_syms = [h for h in sym_hits if h[4] == 1.0]
        near_syms = [h for h in sym_hits if 0.9 <= h[4] < 1.0]
        for obj_name, sym, addr, sz, score in sorted(exact_syms, key=lambda x: x[2]):
            print(f"  [MATCH] 0x{addr:08X} ({sz:4d}B) {sym:28s} ({obj_name})")
        for obj_name, sym, addr, sz, score in sorted(near_syms, key=lambda x: -x[4])[:15]:
            print(f"  [NEAR ] 0x{addr:08X} ({sz:4d}B) {sym:28s} {score*100:5.1f}% ({obj_name})")
        print(f"  summary: {len(exact)} raw .text, {len(exact_syms)} token-exact syms, {len(near_syms)} near (>=90%)")
        summary[rel_lib] = {
            "raw_exact": [{"obj": o, "addr": f"0x{a:08X}", "size": s} for o, a, s in exact],
            "token_exact": [{"obj": o, "sym": n, "addr": f"0x{a:08X}", "size": s} for o, n, a, s, _ in exact_syms],
            "near": [{"obj": o, "sym": n, "addr": f"0x{a:08X}", "size": s, "score": round(sc, 4)} for o, n, a, s, sc in near_syms],
        }

    if args.write:
        out = ROOT / "docs/progress/lib_matches.json"
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(summary, indent=2) + "\n")
        print(f"match_lib: wrote {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
