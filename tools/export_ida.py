#!/usr/bin/env python3
"""IDAPython export script for EspressifDecomp (IDA Pro 9.x GUI or headless idat).

Headless usage (via `make ida-export`):
  ~/ida-pro-9.4/idat -A -B -p riscv -b 0x40000000 -S"tools/export_ida.py" esp32-roms/roms/esp32h2-rom.bin
  # or better (using our wrapper):
  python3 tools/export_ida.py --run-headless

Inside IDA:
  - Applies decomp/names.tsv, decomp/funcs.txt, and decomp/data_syms.tsv
  - Waits for auto-analysis
  - Exports segments.json, functions.json, names.json, strings.json, and
    optional Hex-Rays pseudocode (decompiled/*.c) to <repo>/ida_export/
"""

import csv
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def _run_headless(ida_dir: str, rom_path: str, out_dir: str) -> int:
    idat = Path(ida_dir).expanduser() / "idat"
    if not idat.is_file():
        sys.exit(f"export_ida: idat not found at {idat}")
    cfg = json.loads((ROOT / "target.json").read_text())
    rom_base = cfg["rom_base"]
    rom_file = Path(rom_path)
    if not rom_file.is_absolute():
        rom_file = ROOT / rom_file
    out = Path(out_dir)
    out.mkdir(parents=True, exist_ok=True)
    rom_base_int = int(rom_base, 16)
    idb_path = out / (rom_file.stem + ".i64")
    log_path = out / "idat.log"
    script_path = Path(__file__).resolve()

    # Wrap raw binary into a temporary 32-bit RISC-V ELF so IDA loads it as RV32
    # with executable permissions and Hex-Rays 32-bit mode automatically.
    target_input = rom_file
    objcopy = ROOT / cfg.get("toolchain_dir", "") / f"{cfg.get('toolchain_prefix', '')}objcopy"
    ld_bin = ROOT / cfg.get("toolchain_dir", "") / f"{cfg.get('toolchain_prefix', '')}ld"
    if objcopy.is_file() and ld_bin.is_file():
        obj_path = out / (rom_file.stem + ".o")
        elf_path = out / (rom_file.stem + ".elf")
        subprocess.check_call([
            str(objcopy),
            "-I", "binary",
            "-O", "elf32-littleriscv",
            "-B", "riscv",
            "--rename-section", ".data=.text,alloc,load,readonly,code,contents",
            str(rom_file),
            str(obj_path),
        ])
        subprocess.check_call([
            str(ld_bin),
            "-m", "elf32lriscv",
            "-Ttext", f"0x{rom_base_int:x}",
            "-e", f"0x{rom_base_int:x}",
            str(obj_path),
            "-o", str(elf_path),
        ])
        target_input = elf_path
        cmd = [
            str(idat),
            "-A",
            "-c",
            f"-L{log_path}",
            f"-o{idb_path}",
            f"-S{script_path}",
            str(target_input),
        ]
    else:
        cmd = [
            str(idat),
            "-A",
            "-c",
            f"-L{log_path}",
            f"-o{idb_path}",
            "-priscv",
            f"-b0x{rom_base_int >> 4:x}",
            f"-S{script_path}",
            str(target_input),
        ]
    print(f"export_ida: running {' '.join(cmd)}")
    res = subprocess.run(cmd)
    if res.returncode != 0:
        tail = log_path.read_text(errors="replace")[-1000:] if log_path.is_file() else ""
        sys.exit(f"export_ida: idat failed (rc={res.returncode})\n{tail}")
    print(f"export_ida: done -> {out} (log: {log_path})")
    return 0


def _in_ida_main() -> None:
    import ida_auto
    import ida_bytes
    import ida_funcs
    import ida_name
    import ida_pro
    import ida_segment
    import idautils

    try:
        import ida_hexrays
        has_hexrays = ida_hexrays.init_hexrays_plugin()
    except Exception:
        ida_hexrays = None
        has_hexrays = False

    out_dir = ROOT / "ida_export"
    out_dir.mkdir(parents=True, exist_ok=True)

    # Ensure ROM segment is 32-bit (bitness=1) for RV32IMAC before analysis
    for seg_ea in idautils.Segments():
        seg = ida_segment.getseg(seg_ea)
        if seg and seg.bitness != 1:
            ida_segment.set_segm_addressing(seg, 1)

    # Apply known function names & boundaries from decomp/
    names_tsv = ROOT / "decomp/names.tsv"
    funcs_txt = ROOT / "decomp/funcs.txt"
    data_tsv = ROOT / "decomp/data_syms.tsv"

    func_sizes = {}
    if funcs_txt.is_file():
        for line in funcs_txt.read_text().splitlines():
            parts = line.split()
            if len(parts) >= 3 and not parts[0].startswith("#"):
                func_sizes[int(parts[0], 16)] = int(parts[2])

    if names_tsv.is_file():
        with names_tsv.open() as f:
            for r in csv.DictReader(f, delimiter="\t"):
                ea = int(r["addr"], 16)
                name = r["name"]
                sz = func_sizes.get(ea, 0)
                if sz > 0 and ida_funcs.get_func(ea) is None:
                    ida_funcs.add_func(ea, ea + sz)
                ida_name.set_name(ea, name, ida_name.SN_NOWARN | ida_name.SN_FORCE)

    if data_tsv.is_file():
        with data_tsv.open() as f:
            for r in csv.DictReader(f, delimiter="\t"):
                ea = int(r["addr"], 16)
                if 0x40000000 <= ea < 0x40020000:
                    ida_name.set_name(ea, r["name"], ida_name.SN_NOWARN | ida_name.SN_FORCE)

    ida_auto.auto_wait()

    # Export segments
    segs = []
    for seg_ea in idautils.Segments():
        seg = ida_segment.getseg(seg_ea)
        if not seg:
            continue
        segs.append({
            "name": ida_segment.get_segm_name(seg),
            "start": f"0x{seg.start_ea:08x}",
            "end": f"0x{seg.end_ea:08x}",
            "size": seg.end_ea - seg.start_ea,
            "perm": seg.perm,
            "bitness": seg.bitness,
        })
    (out_dir / "segments.json").write_text(json.dumps(segs, indent=2) + "\n")

    # Export functions
    funcs = []
    for ea in idautils.Functions():
        func = ida_funcs.get_func(ea)
        if not func:
            continue
        name = ida_funcs.get_func_name(ea) or f"sub_{ea:08x}"
        callers = sorted({f"0x{ref:08x}" for ref in idautils.CodeRefsTo(ea, 0)})
        callees = sorted({
            f"0x{ref:08x}"
            for head in idautils.FuncItems(ea)
            for ref in idautils.CodeRefsFrom(head, 0)
            if not (func.start_ea <= ref < func.end_ea)
        })
        funcs.append({
            "name": name,
            "start": f"0x{func.start_ea:08x}",
            "end": f"0x{func.end_ea:08x}",
            "size": func.end_ea - func.start_ea,
            "flags": func.flags,
            "comment": ida_funcs.get_func_cmt(func, False) or "",
            "callers": callers,
            "callees": callees,
        })
    (out_dir / "functions.json").write_text(json.dumps(funcs, indent=2) + "\n")

    # Export names
    names = []
    for ea, name in idautils.Names():
        fobj = ida_funcs.get_func(ea)
        names.append({
            "ea": f"0x{ea:08x}",
            "name": name,
            "is_func": fobj is not None and fobj.start_ea == ea,
            "comment": ida_bytes.get_cmt(ea, False) or "",
        })
    (out_dir / "names.json").write_text(json.dumps(names, indent=2) + "\n")

    # Export strings
    strs = []
    for s in idautils.Strings():
        if s is None:
            continue
        strs.append({
            "ea": f"0x{s.ea:08x}",
            "length": s.length,
            "value": str(s),
            "xrefs": sorted({f"0x{ref:08x}" for ref in idautils.DataRefsTo(s.ea)}),
        })
    (out_dir / "strings.json").write_text(json.dumps(strs, indent=2) + "\n")

    # Optional Hex-Rays export (skip huge tables/stubs to stay fast)
    decompiled = 0
    if has_hexrays:
        dec_dir = out_dir / "decompiled"
        dec_dir.mkdir(exist_ok=True)
        for ea in idautils.Functions():
            func = ida_funcs.get_func(ea)
            if not func or (func.end_ea - func.start_ea) < 4:
                continue
            try:
                cfunc = ida_hexrays.decompile(ea)
            except Exception:
                continue
            if cfunc is None:
                continue
            name = ida_funcs.get_func_name(ea) or f"sub_{ea:08x}"
            safe = "".join(c if c.isalnum() or c == "_" else "_" for c in name)
            (dec_dir / f"{ea:08x}_{safe}.c").write_text(f"/* 0x{ea:08x} {name} */\n{cfunc}\n")
            decompiled += 1

    summary = {
        "segments": len(segs),
        "functions": len(funcs),
        "names": len(names),
        "strings": len(strs),
        "hexrays": has_hexrays,
        "decompiled": decompiled,
    }
    (out_dir / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    ida_pro.qexit(0)


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--run-headless":
        import argparse
        ap = argparse.ArgumentParser()
        ap.add_argument("--run-headless", action="store_true")
        ap.add_argument("--ida-dir", default=os.environ.get("IDA_DIR", str(Path.home() / "ida-pro-9.4")))
        ap.add_argument("--rom", default="esp32-roms/roms/esp32h2-rom.bin")
        ap.add_argument("--out", default="ida_export")
        args = ap.parse_args()
        raise SystemExit(_run_headless(args.ida_dir, args.rom, args.out))
    _in_ida_main()
