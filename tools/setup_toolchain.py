#!/usr/bin/env python3
"""Download and extract riscv32-esp-elf GCC 8.4.0 (esp-2021r2-patch5) into toolchain/.

Exact compiler verified against ESP32-H2 ROM (29 raw libgcc.a matches, 24 raw
newlib libc.a matches, and exact MD5Transform match).
usage: tools/setup_toolchain.py [--url URL] [--dest DIR]
"""
import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_URL = "https://github.com/espressif/crosstool-NG/releases/download/esp-2021r2-patch5/riscv32-esp-elf-gcc8_4_0-esp-2021r2-patch5-linux-amd64.tar.gz"
DEFAULT_DEST = ROOT / "toolchain/riscv32-esp-elf"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--url", default=DEFAULT_URL)
    ap.add_argument("--dest", default=str(DEFAULT_DEST))
    args = ap.parse_args(argv)

    dest = Path(args.dest)
    gcc = dest / "bin/riscv32-esp-elf-gcc"
    if gcc.is_file():
        print(f"setup_toolchain: already installed at {gcc}")
        return 0

    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as td:
        tarball = Path(td) / "toolchain.tar.gz"
        print(f"setup_toolchain: downloading {args.url}")
        subprocess.check_call(["curl", "-fSL", "-o", str(tarball), args.url])
        print(f"setup_toolchain: extracting to {dest}")
        extract_dir = Path(td) / "extract"
        extract_dir.mkdir()
        subprocess.check_call(["tar", "-xf", str(tarball), "-C", str(extract_dir)])
        subdirs = [p for p in extract_dir.iterdir() if p.is_dir()]
        src_root = subdirs[0] if len(subdirs) == 1 else extract_dir
        if dest.exists():
            shutil.rmtree(dest)
        shutil.move(str(src_root), str(dest))

    if not gcc.is_file():
        sys.exit(f"setup_toolchain: expected compiler missing at {gcc}")
    ver = subprocess.check_output([str(gcc), "--version"], text=True).splitlines()[0]
    print(f"setup_toolchain: installed {ver}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
