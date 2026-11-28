#!/usr/bin/env python3
"""Generate KBUILD_EXTRA_SYMBOLS symvers from KJ7 prebuilt vendor .ko modules."""
import argparse
import os
import re
import subprocess


def extract_crcs(ko_path, nm_bin):
    out = subprocess.check_output([nm_bin, ko_path], text=True, stderr=subprocess.DEVNULL)
    crcs = {}
    exported = set()
    for line in out.splitlines():
        m = re.match(r"([0-9a-fA-F]+)\s+A\s+__crc_(\S+)", line)
        if m:
            crcs[m.group(2)] = int(m.group(1), 16)
            continue
        m = re.match(r"[0-9a-fA-F]+\s+[rR]\s+__ksymtab_(\S+)", line)
        if m:
            exported.add(m.group(1))
    # Fallback: emit all __crc_ symbols found in the .ko
    if not exported:
        exported = set(crcs.keys())
    return {sym: crcs[sym] for sym in sorted(exported & crcs.keys())}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--nm", default="llvm-nm")
    p.add_argument("--out", required=True)
    p.add_argument("--prefix-dir", required=True, help="Directory holding vendor .ko files")
    p.add_argument("modules", nargs="*", default=[
        "mtk_panel_ext.ko",
        "mtk-cmdq-drv-ext.ko",
        "adaptive-ts.ko",
        "mtk_disp_notify.ko",
        "clkbuf.ko",
    ])
    args = p.parse_args()

    entries = []
    for mod in args.modules:
        ko_path = mod if os.path.isabs(mod) else os.path.join(args.prefix_dir, mod)
        if not os.path.exists(ko_path):
            raise FileNotFoundError(f"Missing vendor module: {ko_path}")
        mod_stem = os.path.splitext(os.path.basename(ko_path))[0]
        for sym, crc in extract_crcs(ko_path, args.nm).items():
            entries.append((crc, sym, mod_stem))

    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as f:
        for crc, sym, mod_stem in entries:
            f.write(f"0x{crc:08x}\t{sym}\t{mod_stem}\tEXPORT_SYMBOL\t\n")
    print(f"Wrote {len(entries)} symbols to {args.out}")


if __name__ == "__main__":
    main()
