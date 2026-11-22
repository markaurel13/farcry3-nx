#!/usr/bin/env python3
"""Dump Xenos shader containers from --assets into --out and write manifest.csv."""
import argparse
import os
import re
import struct
import xxhash

SHADER_MAGIC = re.compile(rb"\x10\x2a\x11", re.S)


def find_shader_headers(data, aligned=False):
    hdrs = []
    for m in SHADER_MAGIC.finditer(data):
        o = m.start()
        if (aligned and o % 4) or o + 0x24 > len(data):
            continue
        virt, phys = struct.unpack_from(">II", data, o + 4)
        ct, dt, so = struct.unpack_from(">III", data, o + 0x10)
        if not (0x24 <= virt < 0x10000 and 0 < phys < 0x100000 and o + virt <= len(data)):
            continue
        if ct >= virt or dt >= virt or not (0x24 <= so < virt - 8):
            continue
        poff, psize = struct.unpack_from(">II", data, o + so)
        if poff + psize != phys or o + virt + phys > len(data):
            continue
        hdrs.append(o)
    return hdrs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--assets", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--allow-problems", action="store_true")
    a = ap.parse_args()

    os.makedirs(a.out, exist_ok=True)
    rows = []
    seen = set()
    for root, _, files in os.walk(a.assets):
        for name in sorted(files):
            path = os.path.join(root, name)
            if not os.path.isfile(path):
                continue
            data = open(path, "rb").read()
            for off in find_shader_headers(data, aligned=name.endswith(".xex")):
                virt, phys = struct.unpack_from(">II", data, off + 4)
                blob = data[off : off + virt + phys]
                h = xxhash.xxh3_64_intdigest(blob)
                if h in seen:
                    continue
                seen.add(h)
                kind = "vs" if (data[off + 3] & 1) else "ps"
                out_name = f"{kind}_{h:016x}.bin"
                with open(os.path.join(a.out, out_name), "wb") as f:
                    f.write(blob)
                rows.append(f"{out_name},{kind},{h:016x},{name},{off}\n")

    with open(os.path.join(a.out, "manifest.csv"), "w", encoding="utf-8") as f:
        f.write("file,kind,hash,source,offset\n")
        f.writelines(rows)
    print(f"dump_shaders: {len(rows)} shaders written to {a.out}")


if __name__ == "__main__":
    main()
