#!/usr/bin/env python3
"""Clean-C RISC-V permuter for EspressifDecomp.

Adapted from NspireDecomp/tools/arm_permuter.py:
  - Freezes headers, prototypes, structs, globals, and CFLAGS outside the target body.
  - Applies clean, idiomatic C mutations (commutative swaps, comparison flips,
    statement/decl swaps, assign forms, literal u-suffix, local signedness,
    ternary/if swaps).
  - Compiles candidates in parallel and never compiles the same body twice.
  - Scores directly via tools/match_c.py with a RISC-V-aware instruction cost:
      0   = exact normalized match
      12  = same mnemonic + immediate/reloc family, register-only diff
      25  = same mnemonic, different operands
      100 = mismatched / inserted / deleted instruction
  - Optional --diag tests common GCC optimization flags (diagnostic only).

usage:
  tools/permuter.py FUNC [-t SECS] [-j JOBS] [--diag] [--seed N]
"""
import argparse
import difflib
import os
import random
import re
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build
import match_c

DIAG_FLAGS = [
    ["-Os"],
    ["-O2"],
    ["-O1"],
    ["-O3"],
    ["-Os", "-msave-restore"],
    ["-O2", "-msave-restore"],
    ["-Os", "-fno-schedule-insns", "-fno-schedule-insns2"],
    ["-O2", "-fno-if-conversion"],
    ["-O2", "-fno-ivopts"],
    ["-Os", "-fno-inline"],
    ["-Os", "-fomit-frame-pointer"],
]

OP_FLIP = {"==": "==", "!=": "!=", "<": ">", "<=": ">=", ">": "<", ">=": "<="}
REG_RE = re.compile(r"\bx(?:[12]?\d|3[01])\b")


def riscv_cost(rom_toks: list[tuple[str, str]], obj_toks: list[tuple[str, str]]) -> int:
    if rom_toks == obj_toks and rom_toks:
        return 0
    sm = difflib.SequenceMatcher(None, rom_toks, obj_toks, autojunk=False)
    cost = 0
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == "equal":
            continue
        if tag == "replace" and (i2 - i1) == (j2 - j1):
            for (rm, ro), (om, oo) in zip(rom_toks[i1:i2], obj_toks[j1:j2]):
                if rm == om:
                    if REG_RE.sub("REG", ro) == REG_RE.sub("REG", oo):
                        cost += 12
                    else:
                        cost += 25
                else:
                    cost += 100
        else:
            cost += 100 * max(i2 - i1, j2 - j1)
    return cost


def find_func_span(text: str, name: str) -> tuple[int, int] | None:
    m = re.search(rf"^(?!extern\b)[A-Za-z_][^;{{}}()\n:]*?\b{re.escape(name)}\s*\([^;{{}}/]*\)\s*\{{", text, re.M)
    if not m:
        return None
    start = m.end() - 1
    depth = 0
    for i in range(start, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return start + 1, i
    return None


def find_func_file(name: str) -> Path | None:
    src_dir = ROOT / "src"
    if not src_dir.is_dir():
        return None
    for p in sorted(src_dir.rglob("*.c")):
        if find_func_span(p.read_text(errors="replace"), name):
            return p
    return None


RETYPE = {
    "int": ("uint32_t",), "uint32_t": ("int", "size_t"), "size_t": ("uint32_t",), "int32_t": ("uint32_t",),
    "uint8_t": ("uint32_t", "int"), "uint16_t": ("uint32_t",), "bool": ("int", "uint32_t"),
}
# (pattern, replacement) pairs. Some change behaviour in corner cases: review a match before keeping it.
EXTRA_MUTATIONS = [
    # local type
    (r"^([ \t]+)(int|uint32_t|size_t|int32_t|uint8_t|uint16_t|bool)(?= \w+\s*[=;])",
     lambda m, rng: m[1] + rng.choice(RETYPE[m[2]])),
    # split a declaration from its initialiser
    (r"^([ \t]+)(int|uint32_t|size_t|uint8_t|uint16_t|bool) (\w+) = ([^;]+);",
     lambda m, rng: f"{m[1]}{m[2]} {m[3]};\n{m[1]}{m[3]} = {m[4]};"),
    # test against zero
    (r"\bif \((\w+(?:->\w+|\.\w+)*) != 0u?\)", lambda m, rng: f"if ({m[1]})"),
    (r"\bif \((\w+(?:->\w+|\.\w+)*)\)", lambda m, rng: f"if ({m[1]} != 0)"),
    # invert an if / else with single-level blocks
    (r"^([ \t]+)if \(([^\n]+)\) \{\n((?:\1    [^\n]*\n)+)\1\} else \{\n((?:\1    [^\n]*\n)+)\1\}",
     lambda m, rng: f"{m[1]}if (!({m[2]})) {{\n{m[4]}{m[1]}}} else {{\n{m[3]}{m[1]}}}"),
    # loop condition
    (r"(?<=; )(\w+) < (\w+)(?=;)", lambda m, rng: f"{m[1]} != {m[2]}"),
]


def mutate_body(body: str, rng: random.Random) -> str:
    ops = []
    # 1. Flip comparison operand order: (a < b) -> (b > a)
    if re.search(r"\b(\w+)\s*(==|!=|<=|>=|<|>)\s*(\w+)\b", body):
        ops.append("cmp_flip")
    # 2. Swap simple adjacent statements ending with ';'
    lines = body.splitlines()
    stmt_idxs = [
        i for i, l in enumerate(lines)
        if l.strip().endswith(";") and not any(k in l for k in ("return ", "if ", "for ", "while ", "break;", "continue;"))
    ]
    if len(stmt_idxs) >= 2:
        ops.append("stmt_swap")
    # 3. Toggle integer literal u suffix
    if re.search(r"\b(0x[0-9A-Fa-f]+|[1-9]\d*)(u?)\b", body):
        ops.append("lit_u")
    # 4. Toggle compound assign: x = x + y <-> x += y
    if re.search(r"\b(\w+)\s*=\s*\1\s*([+\-|&^])\s*([^;]+);", body) or re.search(r"\b(\w+)\s*([+\-|&^])=\s*([^;]+);", body):
        ops.append("assign_form")
    # 5. Swap operands of + | & ^
    if re.search(r"\b(\w+)\s*([+|&^])\s*(\w+)\b", body):
        ops.append("comm_swap")

    extra = [(m, repl) for pattern, make in EXTRA_MUTATIONS for m in re.finditer(pattern, body, re.M)
             for repl in [make(m, rng)]]
    if extra:
        ops += ["extra"] * 3

    if not ops:
        return body
    choice = rng.choice(ops)
    if choice == "extra":
        m, repl = rng.choice(extra)
        return body[: m.start()] + repl + body[m.end() :]
    if choice == "cmp_flip":
        matches = list(re.finditer(r"\b(\w+)\s*(==|!=|<=|>=|<|>)\s*(\w+)\b", body))
        m = rng.choice(matches)
        a, op, b = m.groups()
        return body[: m.start()] + f"{b} {OP_FLIP[op]} {a}" + body[m.end() :]
    if choice == "stmt_swap":
        pairs = [(a, b) for a, b in zip(stmt_idxs, stmt_idxs[1:]) if b == a + 1]
        if pairs:
            a, b = rng.choice(pairs)
            lines[a], lines[b] = lines[b], lines[a]
            return "\n".join(lines)
    if choice == "lit_u":
        matches = list(re.finditer(r"\b(0x[0-9A-Fa-f]+|[1-9]\d*)(u?)\b", body))
        m = rng.choice(matches)
        lit, suf = m.groups()
        repl = lit if suf else lit + "u"
        return body[: m.start()] + repl + body[m.end() :]
    if choice == "assign_form":
        m = re.search(r"\b(\w+)\s*=\s*\1\s*([+\-|&^])\s*([^;]+);", body)
        if m:
            v, op, rhs = m.groups()
            return body[: m.start()] + f"{v} {op}= {rhs.strip()};" + body[m.end() :]
        m = re.search(r"\b(\w+)\s*([+\-|&^])=\s*([^;]+);", body)
        if m:
            v, op, rhs = m.groups()
            return body[: m.start()] + f"{v} = {v} {op} {rhs.strip()};" + body[m.end() :]
    if choice == "comm_swap":
        matches = list(re.finditer(r"\b(\w+)\s*([+|&^])\s*(\w+)\b", body))
        m = rng.choice(matches)
        a, op, b = m.groups()
        return body[: m.start()] + f"{b} {op} {a}" + body[m.end() :]
    return body


def compile_and_score(
    tc_bin: Path,
    prefix: str,
    cfg: dict,
    src_text: str,
    func_name: str,
    rom_toks: list[tuple[str, str]],
    extra_opt: list[str] | None = None,
    data_syms: dict[str, int] | None = None,
    src_dir: Path = ROOT / "src",
) -> tuple[int | None, list[tuple[str, str]]]:
    gcc = tc_bin / f"{prefix}gcc"
    with tempfile.TemporaryDirectory() as td:
        cfile = Path(td) / "cand.c"
        ofile = Path(td) / "cand.o"
        cfile.write_text(src_text)
        opt = extra_opt if extra_opt is not None else cfg.get("default_opt", ["-Os"])
        cflags = opt + list(cfg.get("base_cflags", []))
        res = subprocess.run([str(gcc), "-pipe"] + cflags + ["-I", str(ROOT / "src"), "-iquote", str(src_dir), "-c", str(cfile), "-o", str(ofile)],
                             capture_output=True, text=True)
        if res.returncode != 0:
            return None, []
        obj_toks = match_c.parse_objdump_section(tc_bin, prefix, ofile, func_name, data_syms)
        return riscv_cost(rom_toks, obj_toks), obj_toks


def main(argv=None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("func")
    ap.add_argument("-t", "--time", type=float, default=15.0)
    ap.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 1)
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("--diag", action="store_true")
    args = ap.parse_args(argv)

    cfg = build.load_config()
    tc, prefix = build.find_toolchain(cfg)
    if not tc:
        sys.exit(f"permuter: {prefix}gcc not found")

    name_addrs = match_c.load_names()
    addr_names = {a: n for n, a in name_addrs.items()}
    addr_names.update(match_c.load_save_restore_syms(tc, prefix, cfg))
    data_syms = match_c.load_data_syms()
    func_sizes = match_c.load_funcs()
    if args.func not in name_addrs:
        sys.exit(f"permuter: unknown function {args.func} in decomp/names.tsv")
    addr = name_addrs[args.func]
    size = func_sizes.get(addr, 0)
    rom_data = (ROOT / cfg["rom_path"]).read_bytes()[: int(cfg["rom_size"], 16)]
    rom_base = int(cfg["rom_base"], 16)
    for a, n in match_c.load_libgcc_sym_addrs(tc, prefix, cfg, rom_data, rom_base).items():
        addr_names.setdefault(a, n)
    for a, n in match_c.load_rom_funcs_unnamed().items():
        addr_names.setdefault(a, n)
    rom_toks = match_c.parse_rom_slice(tc, prefix, rom_data, int(cfg["rom_base"], 16), addr, size, addr_names)

    src_path = find_func_file(args.func)
    if not src_path:
        sys.exit(f"permuter: definition of {args.func} not found in src/**/*.c")
    orig_text = src_path.read_text()
    span = find_func_span(orig_text, args.func)
    assert span is not None
    b_start, b_end = span

    file_opt = build.file_cflags(src_path, cfg)[: -len(cfg.get("base_cflags", []))] if cfg.get("base_cflags") else cfg.get("default_opt", ["-Os"])
    def score(text: str, opt: list[str]) -> int | None:
        return compile_and_score(tc, prefix, cfg, text, args.func, rom_toks, opt, data_syms, src_path.parent)[0]

    base_cost = score(orig_text, file_opt)
    print(f"permuter: {args.func} @ 0x{addr:08X} ({src_path.relative_to(ROOT)}) baseline cost={base_cost}")

    if args.diag:
        print("diag: testing optimization flags (diagnostic only):")
        for fl in DIAG_FLAGS:
            print(f"  {' '.join(fl):45s} cost={score(orig_text, fl)}")

    if base_cost == 0:
        print("permuter: already a 0-cost exact match!")
        return 0

    rng = random.Random(args.seed)
    best_cost = base_cost if base_cost is not None else 10**9
    best_body = orig_text[b_start:b_end]
    cur_body = best_body
    seen = {best_body}
    iters = 0
    stale = 0
    deadline = time.monotonic() + args.time
    with ThreadPoolExecutor(args.jobs) as pool:
        while time.monotonic() < deadline and best_cost != 0 and stale < 200:
            batch: list[str] = []
            for _ in range(args.jobs * 20):
                body = mutate_body(cur_body if rng.random() < 0.7 else best_body, rng)
                if body not in seen:
                    seen.add(body)
                    batch.append(body)
                if len(batch) == args.jobs:
                    break
            if not batch:
                # Every neighbour was tried: walk away from the current body, then give up.
                stale += 1
                cur_body = mutate_body(mutate_body(cur_body, rng), rng)
                continue
            stale = 0
            texts = [orig_text[:b_start] + body + orig_text[b_end:] for body in batch]
            for body, c in zip(batch, pool.map(lambda t: score(t, file_opt), texts)):
                iters += 1
                if c is None:
                    continue
                if c < best_cost:
                    best_cost = c
                    best_body = body
                    cur_body = body
                    print(f"  [iter {iters}] NEW BEST cost={best_cost}")
                elif c <= best_cost + 25:
                    cur_body = body

    print(f"permuter: finished {iters} iters, best cost={best_cost}")
    if best_body != orig_text[b_start:b_end]:
        print("best candidate diff:")
        for line in difflib.unified_diff(
            orig_text[b_start:b_end].splitlines(), best_body.splitlines(),
            fromfile="orig", tofile="best", lineterm=""
        ):
            print("  " + line)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
