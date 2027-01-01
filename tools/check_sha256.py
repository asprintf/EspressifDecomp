#!/usr/bin/env python3
"""Build a ROM image from src/ and compare its SHA-256 with the real ROM.

usage: tools/check_sha256.py [-v] [-o IMAGE]

Everything is linked at once, in ROM order: src/, and the compiler and C library objects listed in
decomp/lib_objects.tsv, which come from the toolchain. The linker alone decides where code ends up. Strings and
constant tables are put where the ROM has the same content. Nothing is copied from the ROM: what has no source stays
zero, so the hash can only match once all of it is there. Functions with the wrong length are left out as well, since
they would move all the code after them.

Exit status: 0 if the hashes match, 1 if not.
"""
import argparse
import hashlib
import json
import re
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build
import match_c
import match_lib

ROOT = build.ROOT
JOBS = 6
PASSES = 4          # a table of pointers is found only after the things it points to
SCRATCH = 0x10000000
HELD = "__held"

# The C library was compiled without -ffunction-sections: the functions of one of its files are one block of code,
# in this order, and calls inside a block are shorter.
UNITS = [
    ["_strtol_l_impl", "_strtol_r", "strtol_l", "strtol"],
    ["_strtoul_l_impl", "_strtoul_r", "strtoul_l", "strtoul"],
    ["__sflush_r", "_fflush_r", "fflush"],
    ["__sfputc_r", "__sfputs_r", "__sprint_r", "_vfiprintf_r", "vfiprintf"],
    ["_printf_common", "_printf_i"],
    ["_fprintf_r", "fprintf"],
    ["_printf_r", "printf"],
    ["swapfunc", "med3", "qsort"],
    ["__itoa", "itoa"],
    ["__swhatbuf_r", "__smakebuf_r"],
    ["__utoa", "utoa"],
    ["__strtok_r", "strtok_r"],
]

# The C library looked for these functions and did not find them, although the ROM has functions of that name.
ABSENT = {"src/third_party/newlib_vfprintf.c": ["_printf_float"]}


@dataclass
class Piece:
    obj: str
    sec: str
    end: int | None     # where it ends in the ROM, if known
    name: str


@dataclass
class Const:
    obj: str
    sec: str
    addr: int | None
    align: int


def held_functions(ln) -> dict[str, int]:
    """Functions that do not match yet and have the wrong length, under the name src/ gives them, and their ROM address."""
    res = json.loads((ROOT / "docs/progress/match.json").read_text())["functions"]
    out = {}
    for addr, f in res.items():
        if f["status"] != "match" and f["obj_insns"] != f["rom_insns"]:
            m = re.search(r"covered: " + addr + r" \S+ as (\w+)", (ROOT / f["src"]).read_text(), re.I)
            out[m[1] if m else f["name"]] = int(addr, 16)
    return out


def group_units(asm: str, held: set[str]) -> str:
    """Join the functions of each unit into one section, and rename the held ones so that nothing calls them."""
    parts = re.split(r"(?m)^(?=\t\.section\t\.text\.)", asm)
    funcs, tails = {}, {}
    for i, part in enumerate(parts[1:], 1):
        sym = re.search(r"(?m)^\t\.type\t(\S+), @function", part)
        end = sym and re.search(r"(?m)^\t\.size\t" + re.escape(sym[1]) + r",.*\n", part)
        if not end:
            continue
        base = re.sub(r"\.\d+$|\.(isra|constprop|part)\.\d+$", "", sym[1])
        if base in held:
            parts[i] = re.sub(r"(?m)^(\t\.(?:globl|type|size)\t)?" + re.escape(sym[1]) + r"(?=[:,\n])",
                              lambda m: (m[1] or "") + sym[1] + HELD, part).replace(
                                  f".-{sym[1]}\n", f".-{sym[1]}{HELD}\n")
        else:
            funcs[base], tails[base] = i, end.end()
    for unit in UNITS:
        have = [f for f in unit if f in funcs]
        if len(have) < 2:
            continue
        code = [re.sub(r"^\t\.section\t.*\n", "", parts[funcs[f]][:tails[f]]) for f in have]
        rest = "".join(parts[funcs[f]][tails[f]:] for f in have)
        for f in have:
            parts[funcs[f]] = ""
        parts[funcs[have[0]]] = f'\t.section\t.text.unit.{have[0]},"ax",@progbits\n' + "".join(code) + rest
    return "".join(parts)


def run(*args) -> subprocess.CompletedProcess:
    return subprocess.run([str(a) for a in args], capture_output=True, text=True)


class Rom:
    def __init__(self, cfg: dict):
        self.data = (ROOT / cfg["rom_path"]).read_bytes()
        self.base = int(cfg["rom_base"], 16)
        self.text_end = int(cfg["text_end"], 16)

    def at(self, addr: int, size: int) -> bytes:
        return self.data[addr - self.base:addr - self.base + size]

    def find_string(self, text: bytes, align: int) -> int | None:
        """Address the linker gives a string. A string that is the end of a longer one is not stored again; of several
        longer ones, the linker takes the first when they are sorted by their last letter, the one before it, and so on.
        """
        best, pos = None, self.data.find(text, self.text_end - self.base)
        while pos >= 0:
            start = self.data.rfind(b"\0", 0, pos) + 1
            whole = self.data[start:pos + len(text)]
            if pos % align == 0 and all(c in b"\t\n\r" or 32 <= c < 127 for c in whole[:-1]):
                key = (len(whole) == len(text), whole[-2::-1])
                if best is None or key < best[0]:
                    best = key, self.base + pos
            pos = self.data.find(text, pos + 1)
        return best and best[1]

    def find(self, blob: bytes, align: int, near: int | None) -> int | None:
        """Address of the same content in the constant area; the one closest to near if there are several."""
        hits, pos = [], self.data.find(blob, self.text_end - self.base)
        while pos >= 0 and len(hits) < 200:
            if pos % align == 0:
                hits.append(self.base + pos)
            pos = self.data.find(blob, pos + 1)
        return min(hits, key=lambda a: abs(a - (near or a))) if hits else None


def split_literals(asm: str) -> str:
    """Give every string literal its own section, so that each can have its own address."""
    out, in_str, align = [], False, "2"
    for line in asm.split("\n"):
        if m := re.match(r"\s*\.section\s+\.rodata\S*\.(?:str1|cst)\.?(\d+)", line):
            in_str, align = True, str(int(m[1]).bit_length() - 1)
            continue
        if in_str and re.match(r"\s*\.(align|zero)\s+\d+", line):     # padding: all of them have the same alignment
            continue
        if in_str and (m := re.match(r"(\.LC\d+):", line)):
            out.append(f'\t.section\t.rodata.lit{m[1]},"a",@progbits\n\t.align\t{align}')
        elif re.match(r"\s*\.(section|text|data|bss)\b", line):
            in_str = False
        out.append(line)
    return "\n".join(out)


def compile_one(tc: Path, pre: str, cfg: dict, src: Path, out: Path, held: set[str]) -> None:
    gcc, flags = tc / f"{pre}gcc", [*build.file_cflags(src, cfg), "-I", ROOT / "src"]
    if src.suffix == ".S":
        r = run(gcc, *flags, "-c", src, "-o", out)
    else:
        asm = out.with_suffix(".s")
        r = run(gcc, *flags, "-S", src, "-o", asm)
        if r.returncode == 0:
            asm.write_text(split_literals(group_units(asm.read_text(), held)))
            r = run(gcc, *flags, "-c", asm, "-o", out)
    if r.returncode:
        raise RuntimeError(f"failed compiling {src}:\n{r.stderr}")


class Linker:
    def __init__(self, cfg: dict, tmp: Path):
        self.cfg, self.tmp, self.rom = cfg, tmp, Rom(cfg)
        self.tc, self.pre = build.find_toolchain(cfg)
        if self.tc is None:
            sys.exit("no toolchain, run make toolchain")
        self.names, self.sizes = match_c.load_names(), match_c.load_funcs()
        self.data_syms = match_c.load_data_syms()
        self.syms = {**match_c.load_rom_vars(), **self.data_syms}
        for ld in sorted((ROOT / cfg["ld_dir"]).glob("*.ld")):
            for m in re.finditer(r"^\s*(?:PROVIDE\s*\(\s*)?(\w+)\s*=\s*(0x\w+)\s*\)?;", ld.read_text(), re.M):
                self.syms.setdefault(m[1], int(m[2], 16))
        self.syms.update(self.names)
        lib = match_c.load_libgcc_sym_addrs(self.tc, self.pre, cfg, self.rom.data, self.rom.base)
        self.syms.update({n: a for a, n in lib.items()})
        # the save/restore entry points share addresses, so they are named from libgcc itself
        run(self.tool("ar"), "x", build.find_libgcc(self.tc, self.pre, cfg), "save-restore.o", "--output", tmp)
        entries = [ln.split() for ln in run(self.tool("nm"), tmp / "save-restore.o").stdout.splitlines()]
        entries = {p[2]: int(p[0], 16) for p in entries if len(p) == 3 and p[1] in "Tt"}
        known = next((a, n) for a, n in lib.items() if n in entries)
        for n, off in entries.items():
            self.syms[n] = known[0] - entries[known[1]] + off

    def tool(self, name: str) -> Path:
        return self.tc / (self.pre + name)

    def sections(self, elf: Path) -> dict[str, tuple[int, int, int]]:
        """name -> address, size, alignment"""
        out = {}
        for ln in run(self.tool("objdump"), "-h", "-w", elf).stdout.splitlines():
            p = ln.split()
            if len(p) > 6 and p[0].isdigit():
                out[p[1]] = (int(p[3], 16), int(p[2], 16), 1 << int(p[6].split("**")[1]))
        return out

    def symbols(self, obj: Path) -> dict[str, tuple[int, str, str]]:
        """name -> value, flags, section"""
        out = {}
        for ln in run(self.tool("objdump"), "-t", obj).stdout.splitlines():
            m = re.match(r"^([0-9a-f]{8}) (.{7}) (\S+)\s+([0-9a-f]{8})\s+(?:\.hidden\s+)?(\S+)$", ln)
            if m:
                out[m[5]] = (int(m[1], 16), m[2], m[3])
        return out

    def compile(self, rel: str) -> Path:
        obj = self.tmp / (re.sub(r"\W", "_", rel) + ".o")
        compile_one(self.tc, self.pre, self.cfg, ROOT / rel, obj, self.held)
        for name in ABSENT.get(rel, []):
            run(self.tool("objcopy"), "--redefine-sym", f"{name}={name}__absent", obj)
        return obj

    def add_object(self, obj: Path, ren: dict[str, str], lib_addr: int | None = None) -> None:
        """Sort the sections of one object into code, constants and variables."""
        self.objs.append(obj)
        secs, tab = self.sections(obj), self.symbols(obj)
        for k, v in tab.items():
            if v[2] != "*UND*":
                self.defined.add(k)
        for sec, (_, size, align) in secs.items():
            if not size:
                continue
            here = [(ren.get(k, k), v[0], v[1]) for k, v in tab.items() if v[2] == sec]
            if sec.startswith(".text"):
                addrs = [(off, self.code_syms[n]) for n, off, _ in here if n in self.code_syms]
                if lib_addr is not None:
                    self.code[lib_addr] = Piece(obj.name, sec, lib_addr + self.lib_sizes[lib_addr], obj.name)
                elif addrs:
                    off, start = min(addrs)     # offsets change when the linker shrinks the code, the first one does not
                    if off:
                        self.problems.append(f"{obj.name} {sec}: the address of its first function is not known")
                        continue
                    ends = [f + self.sizes[f] for _, f in addrs if f in self.sizes]
                    name = next(n for n, _, _ in here if n in self.code_syms)
                    inside = [a for a in self.code if start <= a < max(ends, default=start)]
                    if len(addrs) > 1:
                        for a in inside:        # a whole block replaces a second copy of one of its functions
                            del self.code[a]
                        inside = []
                    if inside or any(a <= start < (p.end or a) for a, p in self.code.items()):
                        self.problems.append(f"{name}: {obj.name} has a second copy, it is ignored")
                    else:
                        self.code[start] = Piece(obj.name, sec, max(ends) if ends else None, name)
            elif re.match(r"\.s?rodata\.cst\d+$", sec):
                self.merged.append((obj.name, sec))
            elif re.match(r"\.(s?bss|s?data|s?rodata)", sec):
                known = [self.syms.get(match_c._rom_static_name(n, self.data_syms), 0) - off
                         for n, off, fl in sorted(here, key=lambda h: h[1]) if "O" in fl
                         and match_c._rom_static_name(n, self.data_syms) in self.syms]
                (self.consts if re.search("rodata|sdata2", sec) else self.vars).append(
                    Const(obj.name, sec, known[0] if known else None, align))

    def text_script(self) -> list[str]:
        """The one code section: every piece in ROM order. What has no source becomes a gap that holds its names."""
        out, pos, self.gaps = [], self.rom.base, []
        for addr in sorted(self.code):
            piece = self.code[addr]
            if pos is not None and addr > pos:
                self.gaps.append((pos, addr - pos))
                for a, n in sorted((a, n) for n, a in self.syms.items() if pos <= a < addr and n not in self.defined):
                    if a > pos:
                        out.append(f". += {a - pos};")
                        pos = a
                    out.append(f'"{n}" = .;')
                    self.in_gap.add(n)
                for n, a in self.held_syms.items():
                    if a == pos:
                        out.append(f'"{n}" = .;')
                out.append(f". += {addr - pos};")
            out.append(f'KEEP(*{piece.obj}("{piece.sec}"))')
            pos = piece.end
        return out

    def link(self) -> Path:
        """Link everything at once: the linker sizes the calls while the code shrinks, as it did for the ROM."""
        text = self.text_script()
        out = [f".text {self.rom.base:#x} : {{\n" + "\n".join(text) + "\n}"]
        out += [f'.v{i} {c.addr or SCRATCH * 2 + i * 0x10000:#x} : {{ KEEP(*{c.obj}("{c.sec}")) }}'
                for i, c in enumerate(self.vars)]
        out += [f'.c{i} {c.addr or SCRATCH * 3 + i * 0x10000:#x} : {{ KEEP(*{c.obj}("{c.sec}")) }}'
                for i, c in enumerate(self.consts)]
        merged = " ".join(f'KEEP(*{o}("{s}"))' for o, s in self.merged)
        out.append(f".merged {self.merged_addr or SCRATCH * 4:#x} : {{ {merged} }}")
        out.append(f".rest {SCRATCH:#x} : {{ *(.text .text.*) }}")
        out.append("/DISCARD/ : { *(.comment .riscv.attributes .eh_frame*) }")
        names = "".join(f'"{k}" = {v:#x};\n' for k, v in self.syms.items() if k not in self.defined and k not in self.in_gap)
        script, elf = self.tmp / "rom.ld", self.tmp / "rom.elf"
        script.write_text(names + "SECTIONS {\n" + "\n".join(out) + "\n}\n")
        elf.unlink(missing_ok=True)
        r = run(self.tool("ld"), "-T", script, "-e", "0", "--no-check-sections", "--no-warn-mismatch", "-z", "muldefs",
                "--unresolved-symbols=ignore-all", "-Map", self.tmp / "rom.map", *self.objs, "-o", elf)
        if not elf.exists():
            sys.exit("link failed:\n" + r.stderr[:2000])
        return elf

    def build(self, held: dict[str, int]) -> Path:
        """held: functions left out because they are known not to match; their wrong length would move all later code."""
        self.held, self.held_syms = set(held), {}
        self.code: dict[int, Piece] = {}
        self.consts, self.vars, self.objs, self.problems = [], [], [], []
        self.merged, self.merged_addr = [], None        # number constants: the linker drops those it already has
        self.defined, self.in_gap = set(), set()
        self.lib_sizes, libs = {}, {p.name: p for p in match_lib.find_target_libs(self.tc, self.pre, self.cfg)}
        self.code_syms = {n: a for n, a in self.syms.items() if self.rom.base <= a < self.rom.text_end}
        rels = sorted(str(p.relative_to(ROOT)) for e in ("*.c", "*.S") for p in (ROOT / "src").rglob(e))
        with ThreadPoolExecutor(JOBS) as ex:
            objs = list(ex.map(self.compile, rels))
        for rel, obj in zip(rels, objs):
            ren = match_c.find_clone_symbols(self.tc, self.pre, obj, match_c.c_clones(ROOT / rel, self.names))
            for sym in self.symbols(obj):
                if sym.endswith(HELD) and (name := next((h for h in held if re.sub(r"\.\d+$", "", sym[:-len(HELD)]) == h), None)):
                    self.held_syms[sym[:-len(HELD)]] = held[name]
            self.add_object(obj, ren)
        for row in sorted((ROOT / "decomp/lib_objects.tsv").read_text().splitlines()[1:]):
            addr, size, lib, member = row.split("\t")
            self.lib_sizes[int(addr, 16)] = int(size)
            obj = self.tmp / f"{Path(lib).stem}_{member}"
            run(self.tool("ar"), "x", libs[lib], member, "--output", self.tmp)
            (self.tmp / member).rename(obj)
            self.add_object(obj, {}, int(addr, 16))
        for _ in range(PASSES):
            elf, found = self.link(), 0
            for i, c in enumerate(self.consts):
                if c.addr is None and (blob := self.dump(elf, f".c{i}")):
                    near = next((d.addr for d in self.consts if d.obj == c.obj and d.addr), None)
                    if ".rodata.lit" in c.sec and blob.find(b"\0") == len(blob) - 1:
                        c.addr = self.rom.find_string(blob, c.align)
                    c.addr = c.addr or self.rom.find(blob, c.align, near)
                    found += c.addr is not None
            if self.merged and self.merged_addr is None and (blob := self.dump(elf, ".merged")):
                self.merged_addr = self.rom.find(blob, 8, None)
                found += self.merged_addr is not None
            if not found:
                return elf
        return self.link()

    def dump(self, elf: Path, sec: str) -> bytes:
        f = elf.with_suffix(sec + ".bin")
        run(self.tool("objcopy"), "-O", "binary", "-j", sec, elf, f)
        return f.read_bytes() if f.exists() else b""


def put_initial_values(ln: Linker, elf: Path, put) -> None:
    """Variables start with values that the startup code copies from the ROM. Our own copy table says from where."""
    syms = ln.symbols(elf)
    table = next((ln.dump(elf, f".c{i}") for i, c in enumerate(ln.consts) if "data_tables" in c.sec), b"")
    size = syms["_data_table_end"][0] - syms["_data_table_start"][0] if table else 0
    entries = list(struct.iter_unpack("<3I", table[:size]))
    for i, c in enumerate(ln.vars):
        if c.addr is None or "bss" in c.sec:
            continue
        load = next((src + c.addr - start for start, end, src in entries if start <= c.addr < end), None)
        if load is None:
            ln.problems.append(f"{c.obj} {c.sec}: has initial values, but the copy table does not cover it")
        else:
            put(load, ln.dump(elf, f".v{i}"))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("-v", "--verbose", action="store_true", help="list everything that differs or is missing")
    ap.add_argument("-o", "--output", type=Path, help="write the image here")
    args = ap.parse_args()
    with tempfile.TemporaryDirectory() as td:
        ln = Linker(build.load_config(), Path(td))
        rom = ln.rom
        elf = ln.build(held_functions(ln))
        image, made = bytearray(len(rom.data)), bytearray(len(rom.data))

        def put(addr: int, blob: bytes) -> None:
            off = addr - rom.base
            blob = blob[:len(image) - off]
            image[off:off + len(blob)] = blob
            made[off:off + len(blob)] = b"\1" * len(blob)

        text = ln.dump(elf, ".text")
        put(rom.base, text[:rom.text_end - rom.base])
        for pos, size in ln.gaps:
            made[pos - rom.base:pos - rom.base + size] = bytes(size)
        for i, c in enumerate(ln.consts):
            if c.addr is not None:
                put(c.addr, ln.dump(elf, f".c{i}"))
        if ln.merged_addr is not None:
            put(ln.merged_addr, ln.dump(elf, ".merged"))
        put_initial_values(ln, elf, put)
        at = {}
        for m in re.finditer(r"^ (\.\S+)\s+(0x[0-9a-f]+)\s+0x[0-9a-f]+ (\S+)$", (Path(td) / "rom.map").read_text(), re.M):
            at[Path(m[3]).name, m[1]] = int(m[2], 16)
    total, code = len(rom.data), rom.text_end - rom.base
    wrong = [x != y for x, y in zip(image, rom.data)]
    lost = [w and not m for w, m in zip(wrong, made)]
    print(f"code: {sum(wrong[:code]):6} of {code} bytes differ, {sum(lost[:code])} of them have no source or are held out")
    print(f"data: {sum(wrong[code:]):6} of {total - code} bytes differ, {sum(lost[code:])} of them have no source")
    print(f"total {sum(wrong)} of {total} bytes differ; code ends {len(text) - code:+d} bytes from where the ROM's does")
    if args.verbose:
        order = sorted(ln.code)
        for addr, after in zip(order, order[1:] + [rom.text_end]):
            p = ln.code[addr]
            n = sum(wrong[addr - rom.base:(p.end or after) - rom.base])
            moved = at.get((p.obj, p.sec), addr) - addr
            if n or moved:
                print(f"  {addr:#x} {p.name}: {n} bytes differ" + (f", moved {moved:+d}" if moved else ""))
        for pos, size in ln.gaps:
            if any(rom.at(pos, size)):
                print(f"  {pos:#x} {size} bytes of code without source")
        for c in ln.consts:
            if c.addr is None:
                print(f"  {c.obj} {c.sec}: no such content in the ROM")
        for p in ln.problems:
            print("  " + p)
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(image)
    ours, real = hashlib.sha256(image).hexdigest(), hashlib.sha256(rom.data).hexdigest()
    print(f"ours {ours}\nROM  {real}\n{'SHA-256 OK' if ours == real else 'SHA-256 DIFFERS'}")
    return ours != real


if __name__ == "__main__":
    sys.exit(main())
