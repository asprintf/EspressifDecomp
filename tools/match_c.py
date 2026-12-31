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

DEF = re.compile(r"^(?!extern\b)(?:__attribute__\s*\(\([^)]*\)\)\s+)?[A-Za-z_][^;{}()\n:]*?\b(\w+)\s*\([^;{}/]*\)\s*\{", re.M)
# A compiler clone is claimed by "// covered: 0xADDR name.suffix [as c_ident]", since its
# ROM name is not a C identifier.
CLONE_TAG = re.compile(r"covered:\s*0x([0-9A-Fa-f]{8})\s+([A-Za-z_]\w*(?:\.\w+)+)(?:\s+as\s+(\w+))?")
ASM_DEF = re.compile(r"^\s*\.type\s+(\w+)\s*,\s*@function", re.M)
INSN_RE = re.compile(r"^\s*([0-9a-f]+):\s+([0-9a-f]+)\s+(\S+)(?:\s+(.*?))?\s*$")
RELOC_RE = re.compile(r"^\s*([0-9a-f]+):\s+(R_RISCV_\S+)\s+(\S+)")
HEX_ADDR_RE = re.compile(r"\b([0-9a-f]{7,8})\s*(?:<[^>]+>)?")
BRANCH_MNEMS = {
    "beq", "bne", "blt", "bge", "bltu", "bgeu",
    "beqz", "bnez", "blez", "bgez", "bltz", "bgtz", "bgt", "ble", "bgtu", "bleu",
    "c.beqz", "c.bnez",
}
JUMP_MNEMS = {"j", "jal", "c.j", "c.jal", "tail", "call"}


SAVE_RESTORE_SYMS = {
    0x40017B72: "__riscv_save_12",
    0x40017B76: "__riscv_save_11",
    0x40017B7A: "__riscv_save_10",
    0x40017B7E: "__riscv_save_9",
    0x40017B82: "__riscv_save_8",
    0x40017B86: "__riscv_save_7",
    0x40017B88: "__riscv_save_6",
    0x40017B8C: "__riscv_save_5",
    0x40017B90: "__riscv_save_4",
    0x40017B94: "__riscv_save_3",
    0x40017B9A: "__riscv_save_2",
    0x40017B9E: "__riscv_save_1",
    0x40017BA2: "__riscv_save_0",
    0x40017BA6: "__riscv_restore_12",
    0x40017BAA: "__riscv_restore_11",
    0x40017BAE: "__riscv_restore_10",
    0x40017BB2: "__riscv_restore_9",
    0x40017BB6: "__riscv_restore_8",
    0x40017BB8: "__riscv_restore_7",
    0x40017BBC: "__riscv_restore_6",
    0x40017BBE: "__riscv_restore_5",
    0x40017BC0: "__riscv_restore_4",
    0x40017BC2: "__riscv_restore_3",
    0x40017BC6: "__riscv_restore_2",
    0x40017BCA: "__riscv_restore_1",
    0x40017BCE: "__riscv_restore_0",
}


_CLONE_RE = re.compile(r"\.(?:isra|part|constprop)\.\d+(?:\.(?:isra|part|constprop)\.\d+)*$")


def _canon_save_restore(sym: str) -> str:
    sym = _CLONE_RE.sub("", sym)
    m = re.match(r"^__riscv_(save|restore)_(\d+)$", sym)
    if not m:
        return sym
    kind, n = m.group(1), int(m.group(2))
    if n <= 3:
        return f"__riscv_{kind}_0_3"
    if n <= 7:
        return f"__riscv_{kind}_4_7"
    if n <= 11:
        return f"__riscv_{kind}_8_11"
    return f"__riscv_{kind}_12"


def load_save_restore_syms(tc_bin: Path, prefix: str, cfg: dict) -> dict[int, str]:
    """Read exact __riscv_save_*/__riscv_restore_* entry points inside save-restore.o."""
    sr_base = 0x40017B72
    libgcc = build.find_libgcc(tc_bin, prefix, cfg)
    if not libgcc:
        return {}
    ar = tc_bin / f"{prefix}ar"
    nm = tc_bin / f"{prefix}nm"
    out: dict[int, str] = {}
    with tempfile.TemporaryDirectory() as td:
        res = subprocess.run([str(ar), "x", str(libgcc), "save-restore.o"], cwd=td, capture_output=True)
        obj = Path(td) / "save-restore.o"
        if res.returncode != 0 or not obj.is_file():
            return {}
        nres = subprocess.run([str(nm), "-n", str(obj)], capture_output=True, text=True)
        for line in nres.stdout.splitlines():
            parts = line.split()
            if len(parts) == 3 and parts[1] in ("T", "t") and parts[2].startswith("__riscv_"):
                out[sr_base + int(parts[0], 16)] = _canon_save_restore(parts[2])
    return out


def load_libgcc_sym_addrs(tc_bin: Path, prefix: str, cfg: dict, rom_data: bytes, rom_base: int) -> dict[int, str]:
    """Map ROM addresses of libgcc helpers embedded verbatim in the ROM to symbol names.

    Lets a compiled ``jal __ashldi3`` (reloc ``sym:__ashldi3``) normalize to the same
    token as the ROM's raw ``jal <addr>`` into a libgcc span. Only addresses that fall
    inside a configured ``libgcc_spans`` range are accepted, and existing names win.
    """
    libgcc = build.find_libgcc(tc_bin, prefix, cfg)
    if not libgcc:
        return {}
    spans = [(int(a, 16), int(b, 16)) for a, b in cfg.get("libgcc_spans", [])]
    ar = tc_bin / f"{prefix}ar"
    nm = tc_bin / f"{prefix}nm"
    objcopy = tc_bin / f"{prefix}objcopy"
    out: dict[int, str] = {}
    with tempfile.TemporaryDirectory() as td:
        res = subprocess.run([str(ar), "x", str(libgcc)], cwd=td, capture_output=True)
        if res.returncode != 0:
            return {}
        for obj in sorted(Path(td).glob("*.o")):
            binp = obj.with_suffix(".bin")
            r = subprocess.run([str(objcopy), "-O", "binary", "-j", ".text", str(obj), str(binp)],
                               capture_output=True)
            if r.returncode != 0 or not binp.is_file():
                continue
            blob = binp.read_bytes()
            if len(blob) < 16:
                continue
            idx = rom_data.find(blob)
            if idx < 0:
                continue
            obj_base = rom_base + idx
            if spans and not any(s <= obj_base < e for s, e in spans):
                continue
            nres = subprocess.run([str(nm), "-g", "--defined-only", str(obj)], capture_output=True, text=True)
            if nres.returncode != 0:
                continue
            for line in nres.stdout.splitlines():
                parts = line.split()
                if len(parts) == 3 and parts[1] in ("T", "W", "i"):
                    out.setdefault(obj_base + int(parts[0], 16), parts[2])
    return out


def load_names() -> dict[str, int]:
    p = ROOT / "decomp/names.tsv"
    if not p.is_file():
        return {}
    with p.open() as f:
        return {r["name"]: int(r["addr"], 16) for r in csv.DictReader(f, delimiter="\t")}


def load_rom_vars() -> dict[str, int]:
    """Every symbol of decomp/rom_vars.ld, including several names for one address."""
    text = (ROOT / "decomp/rom_vars.ld").read_text()
    return {n: int(a, 16) for n, a in re.findall(r"^(\w+)\s*=\s*(0x[0-9a-fA-F]+)", text, re.M)}


def load_rom_funcs_unnamed() -> dict[int, str]:
    """Code addresses listed in decomp/rom_vars.ld, which the symbol file does not name."""
    text = (ROOT / "decomp/rom_vars.ld").read_text()
    found = re.findall(r"^(\w+)\s*=\s*(0x[0-9a-fA-F]+)", text, re.M)
    return {int(a, 16): n for n, a in found if int(a, 16) < 0x40800000}


def load_data_syms() -> dict[str, int]:
    p = ROOT / "decomp/data_syms.tsv"
    if not p.is_file():
        return {}
    out: dict[str, int] = {}
    for line in p.read_text().splitlines():
        if not line or line.startswith("#") or line.startswith("addr\t"):
            continue
        parts = line.split("\t")
        if len(parts) >= 2:
            out[parts[1]] = int(parts[0], 16)
    # Official names from the ESP-IDF linker scripts (ROM data and peripherals)
    cfg = build.load_config()
    lds = sorted((ROOT / cfg["ld_dir"]).glob("*.ld"))
    lds += sorted((ROOT / "esp-idf/components/soc" / cfg["target"] / "ld").glob("*.ld"))
    lds.append(ROOT / "decomp/rom_vars.ld")
    for ld in lds:
        for m in re.finditer(r"^\s*(?:PROVIDE\s*\(\s*)?(\w+)\s*=\s*(0x[0-9a-fA-F]+)", ld.read_text(), re.M):
            addr = int(m.group(2), 16)
            # RAM and peripherals, plus the version words ahead of the ROM jump table
            if addr >= 0x40800000 or addr < 0x40000018:
                out.setdefault(m.group(1), addr)
    return out


def _riscv_hi_lo(addr: int) -> tuple[int, int]:
    lo = addr & 0xFFF
    if lo >= 0x800:
        lo -= 0x1000
    hi = (addr - lo) >> 12
    return hi, lo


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
    pat = ASM_DEF if path.suffix == ".S" else DEF
    return [(m.group(1), name_addrs[m.group(1)]) for m in pat.finditer(text) if m.group(1) in name_addrs]


def c_clones(path: Path, name_addrs: dict[str, int]) -> list[tuple[str, int, str]]:
    """(ROM name, address, C identifier) for every clone claimed by a source file."""
    out = []
    for m in CLONE_TAG.finditer(path.read_text(errors="replace")):
        addr, name = int(m.group(1), 16), m.group(2)
        if name_addrs.get(name) == addr:
            out.append((name, addr, m.group(3) or name.split(".")[0]))
    return out


def find_clone_symbols(tc_bin: Path, prefix: str, obj: Path, clones: list[tuple[str, int, str]]) -> dict[str, str]:
    """Map object function symbols to ROM clone names.

    The symbol is the ROM name itself when the source sets it with __asm__, else the
    C identifier, possibly with a suffix GCC appended (nested functions, .isra, .part).
    """
    res = subprocess.run([str(tc_bin / f"{prefix}objdump"), "-t", str(obj)], capture_output=True, text=True)
    funcs = re.findall(r"^[0-9a-f]{8} .{6}F \S+\s+[0-9a-f]{8}\s+(?:\.hidden\s+)?(\S+)$", res.stdout, re.M)
    out: dict[str, str] = {}
    for name, _addr, ident in clones:
        if name in funcs:
            out[name] = name
            continue
        pat = re.compile(re.escape(ident) + r"(?:\.(?:isra|part|constprop|\d+))*$")
        found = [f for f in funcs if pat.match(f)]
        if len(found) == 1:
            out[found[0]] = name
    return out


def load_anchor_syms(tc_bin: Path, prefix: str, obj: Path) -> dict[str, str]:
    """Map GCC section anchors (.LANCHORn) to the object defined at the same place.

    Globals defined in the translation unit are addressed through an anchor, which
    the linker resolves to the variable's own address.
    """
    res = subprocess.run([str(tc_bin / f"{prefix}objdump"), "-t", str(obj)], capture_output=True, text=True)
    anchors: dict[str, tuple[str, int]] = {}
    objects: dict[tuple[str, int], str] = {}
    for line in res.stdout.splitlines():
        m = re.match(r"^([0-9a-f]{8}) .{7} (\S+)\s+[0-9a-f]{8}\s+(?:\.hidden\s+)?(\S+)$", line)
        if not m:
            continue
        where = (m.group(2), int(m.group(1), 16))
        if m.group(3).startswith(".LANCHOR"):
            anchors[m.group(3)] = where
        elif " O " in line:
            objects[where] = m.group(3)
    return {a: objects[w] for a, w in anchors.items() if w in objects}


def load_section_labels(tc_bin: Path, prefix: str, obj: Path, func_name: str) -> dict[str, int]:
    """Offsets of the symbols in a function's section, for label references the linker resolves."""
    res = subprocess.run([str(tc_bin / f"{prefix}objdump"), "-t", str(obj)], capture_output=True, text=True)
    syms = []
    for line in res.stdout.splitlines():
        m = re.match(r"^([0-9a-f]{8}) .{7} (\S+)\s+[0-9a-f]{8}\s+(?:\.hidden\s+)?(\S+)\s*$", line)
        if m:
            # objdump prints the control character in numeric local labels as ^B only when disassembling
            syms.append((m.group(3).replace("\x02", "^B"), m.group(2), int(m.group(1), 16)))
    section = next((sec for name, sec, _v in syms if name == func_name), None)
    return {name: value for name, sec, value in syms if sec == section}


def _rom_static_name(sym: str, data_syms: dict[str, int] | None) -> str:
    """The ROM name of a function-local static.

    GCC appends a number that differs between builds (init_flg.6616 in the ROM), so
    the base name is matched when exactly one numbered ROM symbol has it.
    """
    m = re.fullmatch(r"([A-Za-z_]\w*)\.\d+", sym)
    if not m or not data_syms or sym in data_syms:
        return sym
    found = [s for s in data_syms if re.fullmatch(rf"{m.group(1)}\.\d+", s)]
    return found[0] if len(found) == 1 else sym


def parse_objdump_section(
    tc_bin: Path,
    prefix: str,
    obj: Path,
    func_name: str,
    data_syms: dict[str, int] | None = None,
    renames: dict[str, str] | None = None,
    func_addr: int | None = None,
    link_addrs: dict[str, int] | None = None,
) -> list[tuple[str, str]]:
    renames = renames or {}
    objdump = tc_bin / f"{prefix}objdump"
    sec = f".text.{func_name}"
    res = subprocess.run(
        [str(objdump), "-dr", "-M", "no-aliases,numeric", "-j", sec, str(obj)],
        capture_output=True,
        text=True,
    )
    if res.returncode != 0 or not INSN_RE.search(res.stdout):
        res = subprocess.run(
            [str(objdump), "-dr", "-M", "no-aliases,numeric", f"--disassemble={func_name}", str(obj)],
            capture_output=True,
            text=True,
        )
    if res.returncode != 0 or sec not in res.stdout:
        res = subprocess.run(
            [str(objdump), "-dr", "-M", "no-aliases,numeric", str(obj)],
            capture_output=True,
            text=True,
        )
    anchor_syms = load_anchor_syms(tc_bin, prefix, obj)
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
            if rm.group(2) == "R_RISCV_RELAX":
                continue
            anchor, plus, addend = rm.group(3).partition("+")
            anchor = anchor_syms.get(anchor, anchor)
            anchor = _rom_static_name(anchor, data_syms)
            relocs[int(rm.group(1), 16)] = (rm.group(2), renames.get(anchor, anchor) + plus + addend)
            continue
        im = INSN_RE.match(line)
        if im:
            off = int(im.group(1), 16)
            mnem = im.group(3)
            ops = (im.group(4) or "").strip()
            insns.append((off, mnem, ops))
    if not insns:
        return []
    # Map every instruction byte offset to its relaxed token index so local
    # branch targets match even when unrelaxed auipc+jalr pairs shift byte offsets.
    weak = load_weak_undefined(tc_bin, prefix, obj)
    off_to_idx: dict[int, int] = {}
    tidx = 0
    skip_next = False
    for idx, (off, mnem, _ops) in enumerate(insns):
        if skip_next:
            skip_next = False
            continue
        off_to_idx[off] = tidx
        sym = relocs.get(off, ("", ""))[1].split("+")[0]
        if sym in weak and mnem == "lui":
            continue  # the linker drops the lui of a zero address
        if sym in weak and mnem == "auipc":
            tidx += 2  # an unrelaxed call to address 0 stays two instructions
            skip_next = True
            continue
        tidx += 1
        if off in relocs and relocs[off][0].startswith("R_RISCV_CALL") and mnem == "auipc" and idx + 1 < len(insns):
            if insns[idx + 1][1] == "jalr":
                skip_next = True

    base = insns[0][0]
    labels = load_section_labels(tc_bin, prefix, obj, func_name)
    pcrel_lo: dict[int, int] = {}  # auipc offset -> %pcrel_lo of the label it points at
    tokens: list[tuple[str, str]] = []
    skip_next = False
    for idx, (off, mnem, ops) in enumerate(insns):
        if skip_next:
            skip_next = False
            continue
        ops_nocomment = re.sub(r"\s*#.*$", "", ops).strip()
        if off in relocs:
            _rtype, sym = relocs[off]
            sym = sym.split("+")[0]
            self_sym = renames.get(func_name, func_name)
            if _rtype == "R_RISCV_PCREL_HI20" and mnem == "auipc" and sym in labels:
                hi, pcrel_lo[off] = _riscv_hi_lo(labels[sym] - off)
                rd = ops_nocomment.split(",")[0].strip()
                tokens.append((mnem, f"{rd},0x{hi & 0xfffff:x}"))
                continue
            if (_rtype == "R_RISCV_PCREL_HI20" and mnem == "auipc" and func_addr is not None
                    and link_addrs and sym in link_addrs):
                hi, pcrel_lo[off] = _riscv_hi_lo(link_addrs[sym] - (func_addr + off - base))
                rd = ops_nocomment.split(",")[0].strip()
                tokens.append((mnem, f"{rd},0x{hi & 0xfffff:x}"))
                continue
            # Every `la` labels its auipc ".L0", so that name means the nearest auipc before it
            hi_off = max(pcrel_lo, default=None) if sym == ".L0" else labels.get(sym)
            if _rtype == "R_RISCV_PCREL_LO12_I" and hi_off in pcrel_lo:
                lo = pcrel_lo[hi_off]
                m_jalr = re.match(r"^(x\d+),\s*.*\((x\d+)\)$", ops_nocomment)
                if m_jalr:
                    tokens.append((mnem, f"{m_jalr.group(1)},{lo}({m_jalr.group(2)})"))
                else:
                    rd, rs = [p.strip() for p in ops_nocomment.split(",")][:2]
                    tokens.append((mnem, f"{rd},{rs},{lo}"))
                continue
            if sym in weak:
                rd = ops_nocomment.split(",")[0].strip()
                if mnem == "lui":
                    continue
                if mnem == "auipc":
                    skip_next = True
                    tokens.append(("auipc", "x1,0x0"))
                    tokens.append(("jalr", "x1,0(x0)"))
                    continue
                if mnem == "addi":
                    tokens.append(("addi", f"{rd},x0,0"))
                    continue
            # Collapse linker-relaxable auipc+jalr call/tail pairs (R_RISCV_CALL*)
            if _rtype.startswith("R_RISCV_CALL") and mnem == "auipc" and idx + 1 < len(insns):
                _noff, nmnem, nops = insns[idx + 1]
                if nmnem == "jalr":
                    skip_next = True
                    rd = nops.split(",")[0].strip()
                    if sym == self_sym:
                        tokens.append(("jal", f"{rd},local#0"))
                    else:
                        tokens.append(("jal", f"{rd},sym:{_canon_save_restore(sym)}"))
                    continue
            if mnem in JUMP_MNEMS or "CALL" in _rtype:
                if sym == self_sym and mnem == "jal":
                    rd = ops_nocomment.split(",")[0].strip()
                    if rd.startswith("x"):
                        tokens.append((mnem, f"{rd},local#0"))
                        continue
                if sym.startswith(".L"):
                    m_t = re.search(r"([0-9a-f]+)\s*(?:<[^>]+>)?$", ops_nocomment)
                    if m_t:
                        t = int(m_t.group(1), 16)
                        prefix_rd = ""
                        if mnem == "jal":
                            m_rd = re.match(r"^(x\d+),\s*", ops_nocomment)
                            if m_rd:
                                prefix_rd = f"{m_rd.group(1)},"
                        tokens.append((mnem, f"{prefix_rd}local#{off_to_idx.get(t, t - base)}"))
                        continue
                m_rd = re.match(r"^(x\d+),", ops_nocomment)
                rd = f"{m_rd.group(1)}," if _rtype == "R_RISCV_JAL" and mnem == "jal" and m_rd else ""
                tokens.append((mnem, f"{rd}sym:{_canon_save_restore(sym)}"))
                continue
            if mnem in BRANCH_MNEMS or "BRANCH" in _rtype:
                m_t = re.search(r"([0-9a-f]+)\s*(?:<[^>]+>)?$", ops_nocomment)
                if m_t:
                    t = int(m_t.group(1), 16)
                    ops_nocomment = ops_nocomment[: m_t.start()] + f"local#{off_to_idx.get(t, t - base)}"
                tokens.append((mnem, ops_nocomment.replace(" ", "")))
                continue
            if _rtype in ("R_RISCV_HI20", "R_RISCV_PCREL_HI20") and mnem == "lui":
                rd = ops_nocomment.split(",")[0].strip()
                if data_syms and sym in data_syms:
                    raw_sym = relocs[off][1]
                    addend = int(raw_sym.split("+")[1], 16) if "+" in raw_sym else 0
                    addr = data_syms[sym] + addend
                    hi, _lo = _riscv_hi_lo(addr)
                    if 0x4001C <= hi <= 0x40020:
                        tokens.append((mnem, f"{rd},<ro-hi>"))
                    else:
                        tokens.append((mnem, f"{rd},0x{hi:x}"))
                else:
                    tokens.append((mnem, f"{rd},<ro-hi>"))
                continue
            # Resolve %lo(data_sym) on loads/stores to the linked displacement
            if _rtype in ("R_RISCV_LO12_I", "R_RISCV_LO12_S") and data_syms and sym in data_syms:
                m_mem = re.match(r"^(x\d+),\s*-?\d+\((x\d+)\)$", ops_nocomment)
                if m_mem:
                    raw_sym = relocs[off][1]
                    addend = int(raw_sym.split("+")[1], 16) if "+" in raw_sym else 0
                    _hi, lo = _riscv_hi_lo(data_syms[sym] + addend)
                    tokens.append((mnem, f"{m_mem.group(1)},{lo}({m_mem.group(2)})"))
                    continue
            if _rtype in ("R_RISCV_LO12_I", "R_RISCV_PCREL_LO12_I") and mnem == "addi":
                parts = [p.strip() for p in ops_nocomment.split(",")]
                if len(parts) == 3:
                    if data_syms and sym in data_syms:
                        raw_sym = relocs[off][1]
                        addend = int(raw_sym.split("+")[1], 16) if "+" in raw_sym else 0
                        addr = data_syms[sym] + addend
                        hi, lo = _riscv_hi_lo(addr)
                        if 0x4001C <= hi <= 0x40020:
                            tokens.append((mnem, f"{parts[0]},{parts[1]},<ro-lo>"))
                        else:
                            tokens.append((mnem, f"{parts[0]},{parts[1]},{lo}"))
                    else:
                        tokens.append((mnem, f"{parts[0]},{parts[1]},<ro-lo>"))
                    continue
            ops_nocomment = re.sub(r"(?<![A-Za-z0-9_])(?:-?0x[0-9a-f]+|-?\d+)", f"sym:{sym}", ops_nocomment, count=1)
        elif mnem in BRANCH_MNEMS or mnem in JUMP_MNEMS:
            m_t = re.search(r"([0-9a-f]+)\s*(?:<[^>]+>)?$", ops_nocomment)
            if m_t:
                t = int(m_t.group(1), 16)
                rep = f"local#{off_to_idx.get(t, t - base)}" if base <= t <= insns[-1][0] + 4 else f"0x{t:08x}"
                ops_nocomment = ops_nocomment[: m_t.start()] + rep
        tokens.append((mnem, ops_nocomment.replace(" ", "")))
    return tokens


def load_weak_undefined(tc_bin: Path, prefix: str, obj: Path) -> set[str]:
    """Symbols the object only references weakly; with no definition they link to address 0."""
    out = subprocess.check_output([str(tc_bin / f"{prefix}nm"), str(obj)], text=True)
    return {line.split()[-1] for line in out.splitlines() if line.split()[0] == "w"}


def ro_hi_regs_per_insn(insns: list[tuple[int, str, str]]) -> list[set[str]]:
    """For each ROM instruction, the registers that may hold the upper half of a rodata address."""
    index = {pc: i for i, (pc, _m, _o) in enumerate(insns)}
    states: list[set[str]] = [set() for _ in insns]
    changed = True
    while changed:
        changed = False
        for i, (_pc, mnem, ops) in enumerate(insns):
            ops = re.sub(r"\s*#.*$", "", ops).strip()
            out = set(states[i])
            m_rd = re.match(r"^(x\d+),", ops)
            if m_rd and mnem not in BRANCH_MNEMS and mnem not in ("sw", "sh", "sb", "c.sw", "c.sh", "c.sb", "c.swsp"):
                out.discard(m_rd.group(1))
                if mnem in ("lui", "c.lui") and re.match(r"^x\d+,\s*0x(4001[cdef]|40020)$", ops):
                    out.add(m_rd.group(1))
            if mnem in ("jal", "jalr", "c.jal", "c.jalr") and not ops.startswith("x0,"):
                out -= {f"x{r}" for r in (1, 5, 6, 7, *range(10, 18), *range(28, 32))}
            succ = []
            if mnem not in ("c.j", "c.jr") and not (mnem in ("jal", "jalr") and ops.startswith("x0,")):
                succ.append(i + 1)
            m_t = re.search(r"(?:0x)?([0-9a-f]{8})$", ops)
            if m_t and (mnem in BRANCH_MNEMS or mnem in JUMP_MNEMS):
                succ.append(index.get(int(m_t.group(1), 16), len(insns)))
            for j in succ:
                if j < len(insns) and not out <= states[j]:
                    states[j] |= out
                    changed = True
    return states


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
    insns: list[tuple[int, str, str]] = []
    end = addr + size
    for line in res.stdout.splitlines():
        im = INSN_RE.match(line)
        if not im:
            continue
        insns.append((int(im.group(1), 16), im.group(3), (im.group(4) or "").strip()))
    off_to_idx = {off: i for i, (off, _m, _o) in enumerate(insns)}
    ro_in = ro_hi_regs_per_insn(insns)
    prev_ro_regs: dict[str, bool] = {}
    prev_hi_regs: dict[str, int] = {}
    tokens: list[tuple[str, str]] = []
    for insn_idx, (_pc, mnem, ops) in enumerate(insns):
        if mnem == "lui":
            m_hi_any = re.match(r"^(x\d+),\s*0x([0-9a-f]+)$", ops)
            if m_hi_any:
                prev_hi_regs[m_hi_any.group(1)] = int(m_hi_any.group(2), 16)
            m_hi_trk = re.match(r"^(x\d+),\s*0x(4001[cdef]|40020)$", ops)
            if m_hi_trk:
                prev_ro_regs[m_hi_trk.group(1)] = True
            else:
                m_rd = re.match(r"^(x\d+),", ops)
                if m_rd:
                    prev_ro_regs.pop(m_rd.group(1), None)
        if mnem in BRANCH_MNEMS or mnem in JUMP_MNEMS:
            def _norm_rom_target(m):
                t = int(m.group(1), 16)
                if addr <= t < end:
                    return f"local#{off_to_idx.get(t, t - addr)}"
                if t in addr_names:
                    return f"sym:{_canon_save_restore(addr_names[t])}"
                if t in SAVE_RESTORE_SYMS:
                    return f"sym:{SAVE_RESTORE_SYMS[t]}"
                return f"0x{t:08x}"
            ops = re.sub(r"\b([0-9a-f]+)$", _norm_rom_target, ops)
            if not any(o.startswith("local#") or o.startswith("sym:") for o in (ops,)):
                m2 = re.search(r"0x([0-9a-f]+)$", ops)
                if m2:
                    t = int(m2.group(1), 16)
                    if addr <= t < end:
                        ops = ops[: m2.start()] + f"local#{off_to_idx.get(t, t - addr)}"
                    elif t in addr_names:
                        ops = ops[: m2.start()] + f"sym:{_canon_save_restore(addr_names[t])}"
                    elif t in SAVE_RESTORE_SYMS:
                        ops = ops[: m2.start()] + f"sym:{SAVE_RESTORE_SYMS[t]}"
        else:
            ops_nc = re.sub(r"\s*#.*$", "", ops).strip()
            # Normalize ROM rodata address materialization (0x4001D000..0x4001FFFF)
            # and ROM code function-pointer materialization (0x40000000..0x4001BFFF)
            if mnem == "lui":
                m_hi = re.match(r"^(x\d+),\s*0x(4001[cdef]|40020)$", ops_nc)
                if m_hi:
                    prev_ro_regs[m_hi.group(1)] = True
                    tokens.append((mnem, f"{m_hi.group(1)},<ro-hi>"))
                    continue
                m_code_hi = re.match(r"^(x\d+),\s*0x(400[01][0-9a-f])$", ops_nc)
                if m_code_hi and int(m_code_hi.group(2), 16) < 0x4001C:
                    prev_hi_regs[m_code_hi.group(1)] = int(m_code_hi.group(2), 16)
            elif mnem == "addi" and _pc is not None:
                m_lo = re.match(r"^(x\d+),\s*(x\d+),\s*(-?\d+)$", ops_nc)
                if m_lo and (prev_ro_regs.get(m_lo.group(2)) or m_lo.group(2) in ro_in[insn_idx]):
                    if m_lo.group(1) == m_lo.group(2):
                        prev_ro_regs.pop(m_lo.group(2), None)
                    tokens.append((mnem, f"{m_lo.group(1)},{m_lo.group(2)},<ro-lo>"))
                    continue
                if m_lo and m_lo.group(2) in prev_hi_regs:
                    rd, rs, imm = m_lo.group(1), m_lo.group(2), int(m_lo.group(3))
                    hi = prev_hi_regs[rs]
                    if imm == 0 and rd == rs and hi >= 0x60000:
                        # Skip linker %lo(sym) == 0 no-op on page-aligned MMIO bases
                        prev_hi_regs.pop(rs, None)
                        continue
                    if 0x40000 <= hi < 0x4001C and ((hi << 12) + imm) in addr_names:
                        # Back-patch matching lui token to <ro-hi>
                        for bi in range(len(tokens) - 1, -1, -1):
                            if tokens[bi][0] == "lui" and tokens[bi][1] == f"{rs},0x{hi:x}":
                                tokens[bi] = ("lui", f"{rs},<ro-hi>")
                                break
                        if rd == rs:
                            prev_hi_regs.pop(rs, None)
                        tokens.append((mnem, f"{rd},{rs},<ro-lo>"))
                        continue
                m_rd = re.match(r"^(x\d+),", ops_nc)
                if m_rd:
                    prev_ro_regs.pop(m_rd.group(1), None)
                    prev_hi_regs.pop(m_rd.group(1), None)
            else:
                # Any other write to rd clears its tracked rodata hi20 state
                m_rd = re.match(r"^(x\d+),", ops_nc)
                if m_rd and mnem not in ("sw", "sh", "sb", "c.sw", "c.sh", "c.sb", "c.swsp"):
                    prev_ro_regs.pop(m_rd.group(1), None)
                    prev_hi_regs.pop(m_rd.group(1), None)
            ops = ops_nc
        if mnem == "c.jal":
            mnem = "jal"
            if not ops.startswith("x1,"):
                ops = "x1," + ops
        elif mnem == "c.j" and ops.startswith("sym:"):
            mnem = "jal"
            ops = "x0," + ops
        tokens.append((mnem, ops.replace(" ", "")))
    # Re-index local# targets if any %lo(sym)==0 addi no-op was skipped
    if len(tokens) != len(insns):
        kept_map: dict[int, int] = {}
        new_idx = 0
        skip_check_hi: dict[str, int] = {}
        for old_idx, (_pc, mnem, ops) in enumerate(insns):
            ops_nc = re.sub(r"\s*#.*$", "", ops).strip()
            if mnem == "lui":
                m_hi_any = re.match(r"^(x\d+),\s*0x([0-9a-f]+)$", ops_nc)
                if m_hi_any:
                    skip_check_hi[m_hi_any.group(1)] = int(m_hi_any.group(2), 16)
            elif mnem == "addi":
                m_lo = re.match(r"^(x\d+),\s*(x\d+),\s*(-?\d+)$", ops_nc)
                if m_lo and m_lo.group(2) in skip_check_hi:
                    rd, rs, imm = m_lo.group(1), m_lo.group(2), int(m_lo.group(3))
                    if imm == 0 and rd == rs and skip_check_hi[rs] >= 0x60000:
                        skip_check_hi.pop(rs, None)
                        kept_map[old_idx] = new_idx
                        continue
            elif mnem not in ("sw", "sh", "sb", "c.sw", "c.sh", "c.sb", "c.swsp"):
                m_rd = re.match(r"^(x\d+),", ops_nc)
                if m_rd:
                    skip_check_hi.pop(m_rd.group(1), None)
            kept_map[old_idx] = new_idx
            new_idx += 1
        tokens = [
            (m, re.sub(r"local#(\d+)", lambda lm: f"local#{kept_map.get(int(lm.group(1)), int(lm.group(1)))}", o))
            for m, o in tokens
        ]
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
    data_syms = load_data_syms()
    addr_names = {a: n for n, a in name_addrs.items()}
    addr_names.update(load_save_restore_syms(tc, prefix, cfg))
    for _a, _n in load_libgcc_sym_addrs(tc, prefix, cfg, rom_data, rom_base).items():
        addr_names.setdefault(_a, _n)
    for _a, _n in load_rom_funcs_unnamed().items():
        addr_names.setdefault(_a, _n)
    func_sizes = load_funcs()
    link_addrs = {**data_syms, **load_rom_vars()}
    wanted = set(args.names)

    results: dict[str, dict] = {}
    matched = 0
    total = 0

    with tempfile.TemporaryDirectory() as td:
        objs = build.compile_c(tc, prefix, Path(td), cfg=cfg)
        for rel, obj in objs.items():
            clones = c_clones(ROOT / rel, name_addrs)
            renames = find_clone_symbols(tc, prefix, obj, clones)
            symbols = {rom: sym for sym, rom in renames.items()}
            funcs = c_functions(ROOT / rel, name_addrs)
            funcs += [(name, addr) for name, addr, _ident in clones if name in symbols]
            for name, addr in funcs:
                if wanted and name not in wanted:
                    continue
                size = func_sizes.get(addr, 0)
                if size <= 0:
                    continue
                total += 1
                rom_toks = parse_rom_slice(tc, prefix, rom_data, rom_base, addr, size, addr_names)
                obj_toks = parse_objdump_section(tc, prefix, obj, symbols.get(name, name), data_syms, renames,
                                                 addr, link_addrs)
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
