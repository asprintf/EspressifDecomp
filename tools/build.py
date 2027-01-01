#!/usr/bin/env python3
"""Compile src/**/*.c using the target toolchain configured in target.json.

usage: tools/build.py [OUT_DIR]

Toolchain lookup order:
  1. $ESP_GCC_BIN
  2. <repo>/<target.json toolchain_dir>
  3. PATH (<toolchain_prefix>gcc)

Per-file overrides: add `/* CFLAGS: -O2 ... */` near the top of a .c file
to replace the default optimization flags for that translation unit.
"""
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CFLAGS_OVERRIDE = re.compile(r"/\*\s*CFLAGS:\s*([^*]+?)\s*\*/")


def load_config(path: Path | None = None) -> dict:
    p = path or (ROOT / "target.json")
    return json.loads(p.read_text())


def find_toolchain(cfg: dict | None = None) -> tuple[Path, str] | tuple[None, str]:
    cfg = cfg or load_config()
    prefix = cfg.get("toolchain_prefix", "riscv32-esp-elf-")
    gcc_name = prefix + "gcc"
    cands = []
    if os.environ.get("ESP_GCC_BIN"):
        cands.append(Path(os.environ["ESP_GCC_BIN"]))
    if cfg.get("toolchain_dir"):
        cands.append(ROOT / cfg["toolchain_dir"])
    which = shutil.which(gcc_name)
    if which:
        cands.append(Path(which).parent)
    for d in cands:
        if (d / gcc_name).is_file():
            return d, prefix
    return None, prefix


def file_cflags(path: Path, cfg: dict | None = None) -> list[str]:
    cfg = cfg or load_config()
    default_opt = cfg.get("default_opt", ["-Os"])
    base = list(cfg.get("base_cflags", []))
    head = path.read_text(errors="replace")[:1024]
    m = CFLAGS_OVERRIDE.search(head)
    opt = m.group(1).split() if m else default_opt
    if "-fbuiltin" in opt:
        base = [f for f in base if f not in ("-fno-builtin", "-ffreestanding")]
    return opt + base


def compile_c(tc_bin: Path, prefix: str, out_dir: Path, c_files: list[str] | None = None, cfg: dict | None = None) -> dict[str, Path]:
    cfg = cfg or load_config()
    gcc = tc_bin / f"{prefix}gcc"
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    if c_files is None:
        src_dir = ROOT / "src"
        c_files = sorted(
            str(p.relative_to(ROOT))
            for ext in ("*.c", "*.S")
            for p in src_dir.rglob(ext)
        ) if src_dir.is_dir() else []
    objs: dict[str, Path] = {}
    for rel in c_files:
        src = ROOT / rel
        obj = out_dir / (Path(rel).stem + ".o")
        cflags = file_cflags(src, cfg)
        cmd = [str(gcc)] + cflags + ["-I", str(ROOT / "src"), "-c", str(src), "-o", str(obj)]
        res = subprocess.run(cmd, capture_output=True, text=True)
        if res.returncode != 0:
            raise RuntimeError(f"failed compiling {rel}:\n{res.stderr}")
        objs[rel] = obj
    return objs


def find_libgcc(tc_bin: Path, prefix: str, cfg: dict | None = None) -> Path | None:
    cfg = cfg or load_config()
    isa = cfg.get("isa", "rv32imac")
    abi = cfg.get("abi", "ilp32")
    gcc = tc_bin / f"{prefix}gcc"
    res = subprocess.run(
        [str(gcc), f"-march={isa}", f"-mabi={abi}", "-print-libgcc-file-name"],
        capture_output=True,
        text=True,
    )
    if res.returncode == 0:
        p = Path(res.stdout.strip())
        if p.is_file():
            return p
    return None


def main(argv=None) -> int:
    out_dir = Path(argv[1]) if argv and len(argv) > 1 else ROOT / "out"
    cfg = load_config()
    tc, prefix = find_toolchain(cfg)
    if not tc:
        sys.exit(f"build: {prefix}gcc not found (run `make toolchain` or set ESP_GCC_BIN)")
    objs = compile_c(tc, prefix, out_dir, cfg=cfg)
    print(f"build: compiled {len(objs)} C files with {tc / (prefix + 'gcc')} into {out_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
