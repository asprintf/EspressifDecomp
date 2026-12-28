#!/usr/bin/env python3
"""Scan libgcc.a objects against the ROM to fingerprint compiler & library spans."""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build


def main(argv=None) -> int:
    cfg = build.load_config()
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", nargs="?", default=str(ROOT / cfg["rom_path"]))
    args = ap.parse_args(argv)

    tc, prefix = build.find_toolchain(cfg)
    if not tc:
        sys.exit(f"match_lib: {prefix}gcc not found")
    libgcc = build.find_libgcc(tc, prefix, cfg)
    if not libgcc:
        sys.exit("match_lib: libgcc.a not found")

    rom_base = int(cfg["rom_base"], 16)
    rom_size = int(cfg["rom_size"], 16)
    rom = Path(args.rom).read_bytes()[:rom_size]
    ar = tc / f"{prefix}ar"
    objcopy = tc / f"{prefix}objcopy"

    print(f"match_lib: scanning {libgcc}")
    hits = 0
    with tempfile.TemporaryDirectory() as td:
        subprocess.check_call([str(ar), "x", str(libgcc)], cwd=td)
        for obj in sorted(Path(td).glob("*.o")):
            out = obj.with_suffix(".bin")
            res = subprocess.run([str(objcopy), "-O", "binary", "-j", ".text", str(obj), str(out)], capture_output=True)
            if res.returncode != 0 or not out.is_file():
                continue
            blob = out.read_bytes()
            if len(blob) < 16:
                continue
            idx = rom.find(blob)
            if idx >= 0:
                hits += 1
                print(f"  [EXACT] {obj.name:24s} 0x{rom_base + idx:08X}..0x{rom_base + idx + len(blob):08X} ({len(blob)}B)")
    print(f"match_lib: {hits} exact libgcc.a matches")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
