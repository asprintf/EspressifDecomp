#!/usr/bin/env python3
"""Byte-for-byte check of src/**/*.S against the ROM."""
import argparse
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build

SPAN_RE = re.compile(r"/\*\s*BASE:\s*0x([0-9A-Fa-f]+)\s+SIZE:\s*0x([0-9A-Fa-f]+)\s*\*/")


def main(argv=None) -> int:
    cfg = build.load_config()
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", nargs="?", default=str(ROOT / cfg["rom_path"]))
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args(argv)

    tc, prefix = build.find_toolchain(cfg)
    if not tc:
        sys.exit(f"match_s: {prefix}gcc not found")
    rom_base = int(cfg["rom_base"], 16)
    rom_size = int(cfg["rom_size"], 16)
    rom_data = Path(args.rom).read_bytes()[:rom_size]
    src_dir = ROOT / "src"
    s_files = sorted(src_dir.rglob("*.S")) if src_dir.is_dir() else []
    if not s_files:
        print("match_s: 0 asm files")
        return 0
    matched = 0
    with tempfile.TemporaryDirectory() as td:
        for sf in s_files:
            m = SPAN_RE.search(sf.read_text(errors="replace")[:512])
            if not m:
                print(f"[SKIP] {sf.relative_to(ROOT)} (no /* BASE: 0x... SIZE: 0x... */ header)")
                continue
            base, size = int(m.group(1), 16), int(m.group(2), 16)
            obj = Path(td) / (sf.stem + ".o")
            binf = Path(td) / (sf.stem + ".bin")
            subprocess.check_call([
                str(tc / f"{prefix}gcc"), f"-march={cfg['isa']}", f"-mabi={cfg['abi']}",
                "-c", str(sf), "-o", str(obj),
            ])
            subprocess.check_call([str(tc / f"{prefix}objcopy"), "-O", "binary", "-j", ".text", str(obj), str(binf)])
            got = binf.read_bytes()
            want = rom_data[base - rom_base : base - rom_base + size]
            ok = got == want
            if ok:
                matched += 1
            if args.verbose or not ok:
                print(f"[{'MATCH' if ok else 'DIFF'}] {sf.relative_to(ROOT)} 0x{base:08X} ({len(got)}/{size}B)")
    print(f"match_s: {matched}/{len(s_files)} matched")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
