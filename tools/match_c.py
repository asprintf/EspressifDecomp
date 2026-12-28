#!/usr/bin/env python3
"""Per-function normalized byte match of src/**/*.c against an ESP32-H2 ROM.

usage: tools/match_c.py [ROM_PATH] [--write] [-v] [NAME ...]

Compiles src/**/*.c via tools/build.py, disassembles both the compiled ELF
object section (.text.<func>) and the corresponding ROM slice using
riscv32-esp-elf-objdump, normalizes link-dependent immediates/relocations,
and compares token streams.

--write  record results in docs/progress/match.json (read by tools/progress.py)
-v       print one line per function
NAME ... check only these functions and show a unified diff on mismatch
"""
import argparse
import csv
import difflib
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build

DEF = re.compile(r"^(?!extern\b)[A-Za-z_][^;{}()\n:]*?\b(\w+)\s*\([^;{}/]*\)\s*\{", re.M)
INSN_RE = re.compile(r"^\s*([0-9a-f]+):\s+([0-9a-f]+)\s+(\S+)(?:\s+(.*?))?\s*$")
RELOC_RE = re.compile(r"^\s*([0-9a-f]+):\s+(R_RISCV_\S+)\s+(\S+)")
HEX_ADDR_RE = re.compile(r"\b([0-9a-f]{7,8})\s*(?:<[^>]+>)?")
BRANCH_MNEMS = {
    "beq", "bne", "blt", "bge", "bltu", "bgeu",
    "beqz", "bnez", "blez", "bgez", "bltz", "bgtz", "bgt", "ble", "bgtu", "bleu",
    "c.beqz", "c.bnez",
}
JUMP_MNEMS = {"j", "jal", "c.j", "c.jal", "tail", "call"}


def load_names() -> dict[str, int]:
    p = ROOT / "decomp/names.tsv"
    if not p.is_file():
        return {}
    with p.open() as f:
        return {r["name"]: int(r["addr"], 16) for r in csv.DictReader(f, delimiter="\t")}


def load_funcs() -> dict[int, int]:
    out: dict[int, int] = {}
    p = ROOT / "decomp/funcs.txt"
    if not p.is_file():
        return out
    for line in p.read_text().splitlines():
        parts = line.split()
        if len(parts) >= 3 and not parts[0].startswith("#"):
            out[int(parts[0], 16)] = int(parts[2])
    return out


def c_functions(path: Path, name_addrs: dict[str, int]) -> list[tuple[str, int]]:
    text = path.read_text(errors="replace")
    return [(m.group(1), name_addrs[m.group(1)]) for m in DEF.finditer(text) if m.group(1) in name_addrs]


def parse_objdump_section(tc_bin: Path, prefix: str, obj: Path, func_name: str) -> list[tuple[str, str]]:
    objdump = tc_bin / f"{prefix}objdump"
    sec = f".text.{func_name}"
    res = subprocess.run(
        [str(objdump), "-dr", "-M", "no-aliases,numeric", "-j", sec, str(obj)],
        capture_output=True,
        text=True,
    )
    if res.returncode != 0 or sec not in res.stdout:
        res = subprocess.run(
            [str(objdump), "-dr", "-M", "no-aliases,numeric", str(obj)],
            capture_output=True,
            text=True,
        )
    insns: list[tuple[int, str, str]] = []
    relocs: dict[int, tuple[str, str]] = {}
    in_func = False
    for line in res.stdout.splitlines():
        if line.endswith(f"<{func_name}>:"):
            in_func = True
            insns.clear()
            relocs.clear()
            continue
        if in_func and re.match(r"^[0-9a-f]+\s+<([^.][^>]*)>:", line):
            break
        if not in_func:
            continue
        rm = RELOC_RE.match(line)
        if rm:
            relocs[int(rm.group(1), 16)] = (rm.group(2), rm.group(3))
            continue
        im = INSN_RE.match(line)
        if im:
            off = int(im.group(1), 16)
            mnem = im.group(3)
            ops = (im.group(4) or "").strip()
            insns.append((off, mnem, ops))
    if not insns:
        return []
    base = insns[0][0]
    tokens: list[tuple[str, str]] = []
    for off, mnem, ops in insns:
        if off in relocs:
            _rtype, sym = relocs[off]
            sym = sym.split("+")[0]
            if mnem in JUMP_MNEMS or "CALL" in _rtype:
                tokens.append((mnem, f"sym:{sym}"))
                continue
            if mnem in BRANCH_MNEMS or "BRANCH" in _rtype:
                m_t = re.search(r"([0-9a-f]+)\s*(?:<[^>]+>)?$", ops)
                if m_t:
                    t = int(m_t.group(1), 16)
                    ops = ops[: m_t.start()] + f"local+{t - base}"
                tokens.append((mnem, re.sub(r"\s*#.*$", "", ops).replace(" ", "")))
                continue
            ops = re.sub(r"-?0x[0-9a-f]+|-?\d+", f"sym:{sym}", ops, count=1)
        elif mnem in BRANCH_MNEMS or mnem in JUMP_MNEMS:
            def _norm_target(m):
                t = int(m.group(1), 16)
                return f"local+{t - base}" if base <= t <= insns[-1][0] + 4 else f"0x{t:08x}"
            ops = re.sub(r"\b([0-9a-f]+)\s*(?:<[^>]+>)?$", _norm_target, ops)
        else:
            ops = re.sub(r"\s*#.*$", "", ops)
        tokens.append((mnem, ops.replace(" ", "")))
    return tokens


def parse_rom_slice(
    tc_bin: Path,
    prefix: str,
    rom_data: bytes,
    rom_base: int,
    addr: int,
    size: int,
    addr_names: dict[int, str],
) -> list[tuple[str, str]]:
    objdump = tc_bin / f"{prefix}objdump"
    off = addr - rom_base
    if off < 0 or off + size > len(rom_data):
        return []
    with tempfile.NamedTemporaryFile(suffix=".bin") as tf:
        tf.write(rom_data[off : off + size])
        tf.flush()
        res = subprocess.run(
            [
                str(objdump), "-D", "-b", "binary", "-m", "riscv:rv32",
                f"--adjust-vma=0x{addr:08x}", "-M", "no-aliases,numeric", tf.name,
            ],
            capture_output=True,
            text=True,
        )
    tokens: list[tuple[str, str]] = []
    end = addr + size
    for line in res.stdout.splitlines():
        im = INSN_RE.match(line)
        if not im:
            continue
        pc = int(im.group(1), 16)
        mnem = im.group(3)
        ops = (im.group(4) or "").strip()
        if mnem in BRANCH_MNEMS or mnem in JUMP_MNEMS:
            def _norm_rom_target(m):
                t = int(m.group(1), 16)
                if addr <= t < end:
                    return f"local+{t - addr}"
                if t in addr_names:
                    return f"sym:{addr_names[t]}"
                return f"0x{t:08x}"
            ops = re.sub(r"\b([0-9a-f]+)$", _norm_rom_target, ops)
            if not any(o.startswith("local+") or o.startswith("sym:") for o in (ops,)):
                m2 = re.search(r"0x([0-9a-f]+)$", ops)
                if m2:
                    t = int(m2.group(1), 16)
                    if addr <= t < end:
                        ops = ops[: m2.start()] + f"local+{t - addr}"
                    elif t in addr_names:
                        ops = ops[: m2.start()] + f"sym:{addr_names[t]}"
        else:
            ops = re.sub(r"\s*#.*$", "", ops)
        tokens.append((mnem, ops.replace(" ", "")))
    return tokens


def score_tokens(rom_toks: list[tuple[str, str]], obj_toks: list[tuple[str, str]]) -> float:
    if not rom_toks and not obj_toks:
        return 1.0
    if not rom_toks or not obj_toks:
        return 0.0
    sm = difflib.SequenceMatcher(None, rom_toks, obj_toks, autojunk=False)
    return sm.ratio()


def fmt_toks(toks: list[tuple[str, str]]) -> list[str]:
    return [f"{m} {o}".rstrip() for m, o in toks]


def main(argv=None) -> int:
    cfg = build.load_config()
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", nargs="?", default=str(ROOT / cfg["rom_path"]))
    ap.add_argument("--write", action="store_true")
    ap.add_argument("-v", "--verbose", action="store_true")
    ap.add_argument("names", nargs="*")
    args = ap.parse_args(argv)

    tc, prefix = build.find_toolchain(cfg)
    if not tc:
        sys.exit(f"match_c: {prefix}gcc not found (run `make toolchain` or set ESP_GCC_BIN)")

    rom_base = int(cfg["rom_base"], 16)
    rom_size = int(cfg["rom_size"], 16)
    rom_data = Path(args.rom).read_bytes()[:rom_size]
    name_addrs = load_names()
    addr_names = {a: n for n, a in name_addrs.items()}
    func_sizes = load_funcs()
    wanted = set(args.names)

    results: dict[str, dict] = {}
    matched = 0
    total = 0

    with tempfile.TemporaryDirectory() as td:
        objs = build.compile_c(tc, prefix, Path(td), cfg=cfg)
        for rel, obj in objs.items():
            for name, addr in c_functions(ROOT / rel, name_addrs):
                if wanted and name not in wanted:
                    continue
                size = func_sizes.get(addr, 0)
                if size <= 0:
                    continue
                total += 1
                rom_toks = parse_rom_slice(tc, prefix, rom_data, rom_base, addr, size, addr_names)
                obj_toks = parse_objdump_section(tc, prefix, obj, name)
                eq = rom_toks == obj_toks and len(rom_toks) > 0
                score = 1.0 if eq else score_tokens(rom_toks, obj_toks)
                if eq:
                    matched += 1
                results[f"0x{addr:08X}"] = {
                    "name": name,
                    "status": "match" if eq else "diff",
                    "score": round(score, 4),
                    "src": rel,
                    "rom_insns": len(rom_toks),
                    "obj_insns": len(obj_toks),
                }
                if args.verbose or wanted:
                    tag = "MATCH" if eq else f"DIFF {score * 100:5.1f}%"
                    print(f"[{tag}] 0x{addr:08X} {name} ({size}B, {rel})")
                if wanted and not eq:
                    for line in difflib.unified_diff(
                        fmt_toks(rom_toks), fmt_toks(obj_toks),
                        fromfile=f"rom:{name}", tofile=f"obj:{name}", lineterm="",
                    ):
                        print("  " + line)

    if args.write:
        out = ROOT / "docs/progress/match.json"
        out.parent.mkdir(parents=True, exist_ok=True)
        payload = {
            "target": cfg["target"],
            "compiler": subprocess.check_output(
                [str(tc / f"{prefix}gcc"), "--version"], text=True
            ).splitlines()[0],
            "matched": matched,
            "total": total,
            "functions": results,
        }
        out.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n")
        print(f"match_c: {matched}/{total} matched -> {out}")
    else:
        print(f"match_c: {matched}/{total} matched")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
