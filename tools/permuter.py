#!/usr/bin/env python3
"""Clean-C RISC-V permuter for EspressifDecomp.

Adapted from NspireDecomp/tools/arm_permuter.py:
  - Mutates the target function and the static helpers it calls; everything else is frozen.
  - Applies clean, idiomatic C mutations (commutative swaps, comparison flips,
    statement/decl swaps, assign forms, literal u-suffix, local signedness,
    ternary/if swaps).
  - Toggles inlining and per-function optimisation attributes, caches struct members, inlines
    locals, moves statements and splits conditions, often several changes at once.
  - Searches by simulated annealing, so it can pass through worse candidates.
  - Rejects candidates that break an already matching function in the same file.
  - Never edits src/: the best candidate is written to out/permuter/FUNC.c. Some mutations can
    change behaviour, so read the diff before using it.
  - Compiles candidates in parallel and never compiles the same file twice.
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
import math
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


DEF_RE = re.compile(
    r"^(?!extern\b|typedef\b)[A-Za-z_][^;{}=\n]*?\b(?!(?:__attribute__|optimize)\b)(\w+)\s*\([^;{}]*?\)\s*\{[ \t]*\n", re.M)


def find_funcs(text: str) -> dict[str, tuple[int, int, int]]:
    """name -> (header start, body start, body end) for every top-level function."""
    out = {}
    for m in DEF_RE.finditer(text):
        end = text.find("\n}\n", m.end() - 1)
        if end >= 0:
            out[m.group(1)] = (m.start(), m.end(), end + 1)
    return out


def helpers_of(text: str, name: str) -> list[str]:
    """The target followed by the static functions of the same file that it reaches."""
    funcs = find_funcs(text)
    todo, seen = [name], [name]
    while todo:
        _, b_start, b_end = funcs[todo.pop()]
        for callee in re.findall(r"\b(\w+)\b", text[b_start:b_end]):
            if callee in funcs and callee not in seen and text[funcs[callee][0]:].startswith("static"):
                seen.append(callee)
                todo.append(callee)
    return seen


def find_func_file(name: str) -> Path | None:
    for p in sorted((ROOT / "src").rglob("*.c")):
        if name in find_funcs(p.read_text(errors="replace")):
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


TYPES = r"(?:int|bool|size_t|u?int(?:8|16|32)_t)"
DECL_RE = re.compile(rf"^([ \t]+)({TYPES}) (\w+) = ([^;\n]+);\n", re.M)
SIMPLE_RE = re.compile(r"^[ \t]+(?!return\b|goto\b|break\b|continue\b)[^\n{}]*;[ \t]*(?:/\*[^\n]*)?$")
ATTRS = ("", "__attribute__((always_inline)) ", "__attribute__((noinline)) ")
OPTIMIZE = ("no-schedule-insns2", "no-tree-ter", "no-ivopts", "no-tree-reassoc", "no-move-loop-invariants",
            "no-caller-saves", "no-reorder-blocks", "no-if-conversion", "no-tree-dominator-opts",
            "no-tree-forwprop", "no-tree-vrp", "no-gcse", "O2")


def m_inline_attr(head: str, body: str, rng: random.Random, is_target: bool):
    if is_target:
        return None
    old = next((a for a in ATTRS[1:] if a in head), "")
    new = rng.choice([a for a in ATTRS if a != old])
    head = head.replace(old, "") if old else head
    if new and "noinline" in new:
        head = head.replace("static inline ", "static ")
    return re.sub(r"^static (inline )?", lambda m: m[0] + new, head), body


def m_optimize(head: str, body: str, rng: random.Random, is_target: bool):
    if not is_target:
        return None
    if "__attribute__((optimize" in head:
        return re.sub(r'__attribute__\(\(optimize\("[^"]*"\)\)\)\n', "", head), body
    return f'__attribute__((optimize("{rng.choice(OPTIMIZE)}")))\n' + head, body


def m_cache_member(head: str, body: str, rng: random.Random, is_target: bool):
    found = sorted(set(re.findall(r"\b\w+(?:->|\.)\w+(?!\w|\s*(?:=[^=]|\(|->|\.|\[|\+\+|--|[|&^+\-]=))", body)))
    if not found:
        return None
    expr = rng.choice(found)
    name = re.sub(r"\W+", "_", expr)
    if re.search(rf"\b{name}\b", body):
        return None
    uses = [m for m in re.finditer(rf"(?<![\w.>]){re.escape(expr)}\b(?!\s*=[^=])", body)]
    if not uses:
        return None
    for m in reversed(uses):
        if len(uses) == 1 or rng.random() < 0.85:
            body = body[:m.start()] + name + body[m.end():]
    if not re.search(rf"\b{name}\b", body):
        return None  # none of the uses was picked
    lines = body.splitlines(True)
    first = next(i for i, l in enumerate(lines) if name in l)
    spots = [i for i in range(first + 1) if lines[i].startswith("    ") and not lines[i].startswith("     ")]
    at = rng.choice(spots or [0])
    lines.insert(at, f"    {rng.choice(('uint32_t', 'uint16_t', 'uint8_t', 'int'))} {name} = {expr};\n")
    return head, "".join(lines)


def m_inline_local(head: str, body: str, rng: random.Random, is_target: bool):
    decls = [m for m in DECL_RE.finditer(body)
             if not re.search(rf"(?:\b{m[3]}\s*(?:=[^=]|[|&^+\-*/]=|<<=|>>=|\+\+|--)|&{m[3]}\b)", body[m.end():])]
    if not decls:
        return None
    m = rng.choice(decls)
    rest = re.sub(rf"(?<![\w.>]){m[3]}\b", lambda _: f"({m[4]})", body[m.end():])
    return head, body[:m.start()] + rest


def m_move_stmt(head: str, body: str, rng: random.Random, is_target: bool):
    lines = body.splitlines(True)
    idx = [i for i, l in enumerate(lines) if SIMPLE_RE.match(l.rstrip("\n"))]
    if not idx:
        return None
    i = rng.choice(idx)
    indent = len(lines[i]) - len(lines[i].lstrip())
    step = rng.choice((-1, 1))
    j = i
    for _ in range(rng.randint(1, 5)):
        k = j + step
        if not (0 <= k < len(lines)) or k not in idx or len(lines[k]) - len(lines[k].lstrip()) != indent:
            break
        j = k
    if i == j:
        return None
    line = lines.pop(i)
    lines.insert(j, line)
    return head, "".join(lines)


def m_hoist_decl(head: str, body: str, rng: random.Random, is_target: bool):
    decls = list(DECL_RE.finditer(body))
    if not decls:
        return None
    m = rng.choice(decls)
    body = body[:m.start()] + f"{m[1]}{m[3]} = {m[4]};\n" + body[m.end():]
    lines = body.splitlines(True)
    spots = [i for i, l in enumerate(lines) if re.match(rf"    {TYPES} ", l)] or [0]
    lines.insert(rng.choice(spots + [0]), f"    {m[2]} {m[3]};\n")
    return head, "".join(lines)


def m_retype(head: str, body: str, rng: random.Random, is_target: bool):
    found = list(re.finditer(rf"^[ \t]+(?:const )?({TYPES})(?= \w+\s*[=;,])", body, re.M))
    if not found:
        return None
    types = ("int", "bool", "uint8_t", "uint16_t", "uint32_t", "int8_t", "int16_t", "size_t")
    for m in sorted(rng.sample(found, min(len(found), rng.choice((1, 1, 2, 3)))), key=lambda x: -x.start()):
        body = body[:m.start(1)] + rng.choice(types) + body[m.end(1):]
    return head, body


def m_swap_logic(head: str, body: str, rng: random.Random, is_target: bool):
    found = list(re.finditer(r"(?<=\()([\w.>\-]+ (?:==|!=|<|>|<=|>=) [\w.>\-]+) (\|\||&&) "
                             r"([\w.>\-]+ (?:==|!=|<|>|<=|>=) [\w.>\-]+)(?=\))", body))
    if not found:
        return None
    m = rng.choice(found)
    return head, body[:m.start()] + f"{m[3]} {m[2]} {m[1]}" + body[m.end():]


def m_split_or(head: str, body: str, rng: random.Random, is_target: bool):
    found = list(re.finditer(r"^([ \t]+)if \(([^()\n]+) \|\| ([^()\n]+)\) \{\n(\1    (?:return|goto)\b[^\n]*\n)\1\}\n",
                             body, re.M))
    if not found:
        return None
    m = rng.choice(found)
    one = lambda c: f"{m[1]}if ({c}) {{\n{m[4]}{m[1]}}}\n"
    return head, body[:m.start()] + one(m[2]) + one(m[3]) + body[m.end():]


def m_ternary(head: str, body: str, rng: random.Random, is_target: bool):
    found = list(re.finditer(r"^([ \t]+)if \(([^\n]+)\) \{\n\1    (\w+) = ([^;\n]+);\n\1\}\n", body, re.M))
    if not found:
        return None
    m = rng.choice(found)
    return head, body[:m.start()] + f"{m[1]}{m[3]} = ({m[2]}) ? {m[4]} : {m[3]};\n" + body[m.end():]


def m_cast(head: str, body: str, rng: random.Random, is_target: bool):
    """Drop a cast to a narrow or unsigned type."""
    found = list(re.finditer(rf"\({TYPES}\)(?=[\w(])", body))
    if not found:
        return None
    m = rng.choice(found)
    return head, body[:m.start()] + body[m.end():]


def m_swap_operands(head: str, body: str, rng: random.Random, is_target: bool):
    """Swap the operands of + | & ^ when either side is bracketed or indexed."""
    atom = r"(?:\w+(?:(?:->|\.)\w+)*(?:\[\w+\])?|\([^()\n]*\))"
    found = list(re.finditer(rf"(?<=[\[(=] )?(?<![\w.>\]\)])({atom}) ([+|&^]) ({atom})(?=[\]);])", body))
    if not found:
        return None
    m = rng.choice(found)
    return head, body[:m.start()] + f"{m[3]} {m[2]} {m[1]}" + body[m.end():]


def m_basic(head: str, body: str, rng: random.Random, is_target: bool):
    new = mutate_body(body, rng)
    return (head, new) if new != body else None


STRUCTURAL = (m_inline_attr, m_optimize, m_cache_member, m_inline_local, m_move_stmt, m_hoist_decl,
              m_retype, m_swap_logic, m_split_or, m_ternary, m_cast,
              m_swap_operands, m_basic)
WEIGHTS = (3, 1, 4, 3, 5, 3, 4, 2, 1, 1, 3, 3, 8)


def mutate_text(text: str, names: list[str], rng: random.Random) -> str:
    """Apply one to four mutations, each to the target or to one of its helpers."""
    for _ in range(rng.choice((1, 1, 1, 2, 2, 3, 4))):
        funcs = find_funcs(text)
        name = names[0] if len(names) == 1 or rng.random() < 0.6 else rng.choice(names[1:])
        if name not in funcs:
            continue
        h, b, e = funcs[name]
        done = rng.choices(STRUCTURAL, WEIGHTS)[0](text[h:b], text[b:e], rng, name == names[0])
        if done:
            text = text[:h] + done[0] + done[1] + text[e:]
    return text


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
    keep: dict[str, list] | None = None,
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
        cost = riscv_cost(rom_toks, obj_toks)
        for name, want in (keep or {}).items():
            if match_c.parse_objdump_section(tc_bin, prefix, ofile, name, data_syms) != want:
                return None, []
        return cost, obj_toks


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
    names = helpers_of(orig_text, args.func)

    base_flags = cfg.get("base_cflags", [])
    file_opt = build.file_cflags(src_path, cfg)[: -len(base_flags)] if base_flags else cfg.get("default_opt", ["-Os"])

    def run(text: str, opt: list[str], keep=None):
        return compile_and_score(tc, prefix, cfg, text, args.func, rom_toks, opt, data_syms, src_path.parent, keep)

    # Functions of this file that match now must keep matching.
    keep = {}
    for other in find_funcs(orig_text):
        o_addr = name_addrs.get(other)
        if other == args.func or o_addr is None or not func_sizes.get(o_addr):
            continue
        with tempfile.TemporaryDirectory() as td:
            ofile = Path(td) / "base.o"
            subprocess.run([str(tc / f"{prefix}gcc")] + file_opt + list(base_flags) +
                           ["-I", str(ROOT / "src"), "-c", str(src_path), "-o", str(ofile)], check=True)
            toks = match_c.parse_objdump_section(tc, prefix, ofile, other, data_syms)
        want = match_c.parse_rom_slice(tc, prefix, rom_data, rom_base, o_addr, func_sizes[o_addr], addr_names)
        if toks and toks == want:
            keep[other] = toks

    base_cost, base_toks = run(orig_text, file_opt)
    print(f"permuter: {args.func} @ 0x{addr:08X} ({src_path.relative_to(ROOT)}) baseline cost={base_cost}")
    print(f"permuter: mutating {', '.join(names)}; guarding {len(keep)} matched functions")

    if args.diag:
        print("diag: testing optimization flags (diagnostic only):")
        for fl in DIAG_FLAGS:
            print(f"  {' '.join(fl):45s} cost={run(orig_text, fl)[0]}")

    if base_cost == 0:
        print("permuter: already a 0-cost exact match!")
        return 0

    def ratio(toks):
        return difflib.SequenceMatcher(None, rom_toks, toks, autojunk=False).ratio()

    rng = random.Random(args.seed)
    best_cost = cur_cost = base_cost if base_cost is not None else 10**9
    best_text = cur_text = orig_text
    best_toks = base_toks
    seen = {orig_text}
    iters = 0
    last_gain = 0
    start = time.monotonic()
    deadline = start + args.time
    hot = max(150.0, min(2000.0, best_cost * 0.02))
    with ThreadPoolExecutor(args.jobs) as pool:
        while time.monotonic() < deadline and best_cost != 0:
            # temperature falls from hot to cold in repeated cycles
            phase = ((time.monotonic() - start) % max(20.0, args.time / 4)) / max(20.0, args.time / 4)
            temp = hot * (1.0 - phase) + 5.0
            batch: list[str] = []
            for _ in range(args.jobs * 40):
                text = mutate_text(cur_text, names, rng)
                if text not in seen:
                    seen.add(text)
                    batch.append(text)
                    if len(batch) == args.jobs * 2:
                        break
            if not batch:
                cur_text, cur_cost = best_text, best_cost
                last_gain += 1
                if last_gain > 1000:
                    break
                continue
            for text, (cost, toks) in zip(batch, pool.map(lambda x: run(x, file_opt), batch)):
                iters += 1
                if cost is None:
                    continue
                if cost < best_cost:
                    if keep and run(text, file_opt, keep)[0] is None:
                        continue  # it breaks a matched neighbour
                    best_cost, best_text, best_toks = cost, text, toks
                    cur_cost, cur_text = cost, text
                    last_gain = iters
                    print(f"  [iter {iters}] NEW BEST cost={best_cost} score={ratio(toks):.3f}", flush=True)
                elif rng.random() < math.exp(min(0.0, (cur_cost - cost) / temp)):
                    cur_cost, cur_text = cost, text
            if iters - last_gain > 3000:
                cur_cost, cur_text = best_cost, best_text
                last_gain = iters

    print(f"permuter: finished {iters} iters, cost {base_cost} -> {best_cost}, "
          f"score {ratio(base_toks):.3f} -> {ratio(best_toks):.3f}")
    if best_text != orig_text:
        out = ROOT / "out" / "permuter" / f"{args.func}.c"
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(best_text)
        print(f"best candidate written to {out.relative_to(ROOT)} (check behaviour before using it):")
        for line in difflib.unified_diff(orig_text.splitlines(), best_text.splitlines(),
                                         fromfile="orig", tofile="best", lineterm=""):
            print("  " + line)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
