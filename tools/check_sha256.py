#!/usr/bin/env python3
"""Build a ROM image from src/ and compare its SHA-256 with the real ROM.

usage: tools/check_sha256.py [-v] [-o IMAGE]

Every source file is linked by itself, with each function at its ROM address. Strings and constant tables are linked where the ROM has the same
content. Nothing is copied from the ROM: bytes that src/ does not produce stay zero in the image, so the hash can
only match once the sources produce all of them. The ROM is read to find addresses and to compare.

Known limit: the ROM was linked in one go, and there the linker left many calls 4 bytes long that it makes 2 bytes
here. It shortens a call by the distance it sees while earlier code is still shrinking, so matching that needs one
link of all files in ROM order. Until then those functions differ in length although their instructions match.

Exit status: 0 if the hashes match, 1 if not.
"""
import argparse
import hashlib
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build
import match_c

ROOT = build.ROOT
JOBS = 6
PASSES = 4          # a table of pointers is found only after the things it points to
SCRATCH = 0x10000000


def run(*args) -> subprocess.CompletedProcess:
    return subprocess.run([str(a) for a in args], capture_output=True, text=True)


class Rom:
    def __init__(self, cfg: dict):
        self.data = (ROOT / cfg["rom_path"]).read_bytes()
        self.base = int(cfg["rom_base"], 16)
        self.text_end = int(cfg["text_end"], 16)

    def at(self, addr: int, size: int) -> bytes:
        return self.data[addr - self.base:addr - self.base + size]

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
        if re.match(r"\s*\.section\s+\.rodata\S*\.str1\.\d+", line) or re.match(r"\s*\.section\s+\.rodata\.(str|cst)", line):
            in_str, align = True, "0"
            continue
        if in_str and re.match(r"\s*\.align\s+\d+", line):
            align = line.split()[1]
            continue
        if in_str and (m := re.match(r"(\.LC\d+):", line)):
            out.append(f'\t.section\t.rodata.lit{m[1]},"a",@progbits\n\t.align\t{align}')
        elif re.match(r"\s*\.(section|text|data|bss)\b", line):
            in_str = False
        out.append(line)
    return "\n".join(out)


def compile_one(tc: Path, pre: str, cfg: dict, src: Path, out: Path) -> None:
    gcc, flags = tc / f"{pre}gcc", build.file_cflags(src, cfg)
    if src.suffix == ".S":
        r = run(gcc, *flags, "-c", src, "-o", out)
    else:
        asm = out.with_suffix(".s")
        r = run(gcc, *flags, "-S", src, "-o", asm)
        if r.returncode == 0:
            asm.write_text(split_literals(asm.read_text()))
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

    def link(self, rel: str) -> dict:
        """Link one source file. Returns the pieces it produces: [(address, bytes, name, kind)], and the problems."""
        src, stem = ROOT / rel, re.sub(r"\W", "_", rel)
        obj = self.tmp / f"{stem}.o"
        compile_one(self.tc, self.pre, self.cfg, src, obj)
        secs, tab = self.sections(obj), self.symbols(obj)
        ren = match_c.find_clone_symbols(self.tc, self.pre, obj, match_c.c_clones(src, self.names))
        place, kind, problems = {}, {}, []
        for sym, (off, flags, sec) in tab.items():
            name = ren.get(sym, sym)
            addr = self.names.get(name)
            if "F" in flags or (sec.startswith(".text") and name in self.names):
                if addr in self.sizes and sec not in place:
                    place[sec], kind[sec] = addr - off, name
        for sec in secs:
            if re.match(r"\.(s?bss|s?data|s?rodata)", sec):
                for off, sym in sorted((v[0], k) for k, v in tab.items() if v[2] == sec and "O" in v[1]):
                    addr = self.syms.get(match_c._rom_static_name(sym, self.data_syms))
                    if addr:
                        place[sec], kind[sec] = addr - off, sym
                        break
        ro = [s for s in secs if re.match(r"\.s?rodata", s) and s not in place and secs[s][1]]
        elf = self.tmp / f"{stem}.elf"
        defined = {k for k, v in tab.items() if v[2] != "*UND*"}
        names = "".join(f'"{k}" = {v:#x};\n' for k, v in self.syms.items() if k not in defined)
        for _ in range(PASSES):
            rest = [s for s in secs if s not in place and not s.startswith((".comment", ".riscv"))]
            body = [f'.p{i} {a:#x} : {{ KEEP(*("{s}")) }}' for i, (s, a) in enumerate(place.items())]
            body += [f'.q{i} {SCRATCH + i * 0x10000:#x} : {{ KEEP(*("{s}")) }}' for i, s in enumerate(rest)]
            script = self.tmp / f"{stem}.ld"
            script.write_text(names + "SECTIONS {\n" + "\n".join(body) +
                              "\n/DISCARD/ : { *(.comment .riscv.attributes .eh_frame*) } }\n")
            elf.unlink(missing_ok=True)
            r = run(self.tool("ld"), "-T", script, "-e", "0", "--no-check-sections", "--no-warn-mismatch",
                    "--unresolved-symbols=ignore-all", obj, "-o", elf)
            if not elf.exists():
                return dict(pieces=[], problems=[(rel, "link: " + r.stderr.strip()[:300])])
            todo = [s for s in ro if s not in place]
            near = [a for s, a in place.items() if s in ro]
            found = {}
            for s in todo:
                blob = self.dump(elf, f".q{rest.index(s)}")
                hit = self.rom.find(blob, secs[s][2], near[0] if near else None) if blob else None
                if hit:
                    found[s] = hit
                    near = near or [hit]
            if not found:
                break
            place.update(found)
        pieces = []
        for i, (s, a) in enumerate(place.items()):
            if re.match(r"\.(s?bss|s?data)", s):
                continue  # RAM
            blob = self.dump(elf, f".p{i}")
            if blob:
                pieces.append((a, blob, kind.get(s, s), "code" if s in kind and not s.startswith((".rodata", ".srodata")) else "data"))
        problems += [(rel, f"no such content in the ROM: {s} ({secs[s][1]} bytes)") for s in ro if s not in place]
        return dict(pieces=pieces, problems=problems)

    def dump(self, elf: Path, sec: str) -> bytes:
        f = elf.with_suffix(sec + ".bin")
        run(self.tool("objcopy"), "-O", "binary", "-j", sec, elf, f)
        return f.read_bytes() if f.exists() else b""


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("-v", "--verbose", action="store_true", help="list every piece that differs")
    ap.add_argument("-o", "--output", type=Path, help="write the image here")
    args = ap.parse_args()
    with tempfile.TemporaryDirectory() as td:
        ln = Linker(build.load_config(), Path(td))
        rels = sorted(str(p.relative_to(ROOT)) for e in ("*.c", "*.S") for p in (ROOT / "src").rglob(e))
        with ThreadPoolExecutor(JOBS) as ex:
            results = list(ex.map(ln.link, rels))
    rom = ln.rom
    image, made = bytearray(len(rom.data)), bytearray(len(rom.data))
    bad = []
    for res in results:
        for addr, blob, name, kind in res["pieces"]:
            size = ln.sizes.get(addr, len(blob)) if kind == "code" else len(blob)
            want = rom.at(addr, size)
            if blob != want:
                bad.append((addr, kind, name, len(blob), size, sum(x != y for x, y in zip(blob, want))))
            off = addr - rom.base
            blob = blob[:size]  # a longer function must not run over the next one
            image[off:off + len(blob)] = blob
            made[off:off + len(blob)] = b"\1" * len(blob)
    total, text = len(rom.data), rom.text_end - rom.base
    same = [m and x == y for m, x, y in zip(made, image, rom.data)]
    print(f"code: {sum(made[:text]):6} of {text} bytes built, {sum(same[:text])} the same as the ROM")
    print(f"data: {sum(made[text:]):6} of {total - text} bytes built, {sum(same[text:])} the same as the ROM")
    sized = [b for b in bad if b[3] != b[4]]
    print(f"{len(bad)} pieces differ, {len(sized)} of them in length")
    if args.verbose:
        for addr, kind, name, got, size, n in sorted(bad):
            print(f"  {addr:#x} {kind} {name}: " + (f"{got} bytes, ROM has {size}" if got != size else f"{n} of {size} bytes differ"))
        for res in results:
            for rel, why in res["problems"]:
                print(f"  {rel}: {why}")
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(image)
    ours, real = hashlib.sha256(image).hexdigest(), hashlib.sha256(rom.data).hexdigest()
    print(f"ours {ours}\nROM  {real}\n{'SHA-256 OK' if ours == real else 'SHA-256 DIFFERS'}")
    return ours != real


if __name__ == "__main__":
    sys.exit(main())
