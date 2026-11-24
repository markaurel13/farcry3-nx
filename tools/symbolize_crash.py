#!/usr/bin/env python3
"""Symbolize logs/rex_crash.log against the fc3.elf of the SAME build.

Usage: tools/symbolize_crash.py [rex_crash.log] [fc3.elf]

Defaults: logs/rex_crash.log and out/switch_elf/fc3.elf. The ELF must come from the same CI run as the
fc3.nro that crashed (artifact "fc3-switch-elf"); the tool checks that by comparing the instruction word that
the crash log recorded at the faulting pc with the one in the ELF, and refuses to name anything if they differ.
"""
import bisect
import re
import subprocess
import sys

DKP = "/opt/devkitpro/devkitA64/bin/aarch64-none-elf-"
log_path = sys.argv[1] if len(sys.argv) > 1 else "logs/rex_crash.log"
elf_path = sys.argv[2] if len(sys.argv) > 2 else "out/switch_elf/fc3.elf"
log = open(log_path, errors="replace").read()

m = re.search(r"^pc 0x[0-9a-f]+ = image\+0x([0-9a-f]+)", log, re.M)
pc_off = int(m.group(1), 16) if m else None
m = re.search(r"^instruction 0x([0-9a-f]{8})", log, re.M)
logged_insn = m.group(1) if m else None

syms = []
out = subprocess.run([DKP + "nm", "-n", elf_path], capture_output=True, text=True).stdout
for line in out.splitlines():
    p = line.split()
    if len(p) >= 3 and p[1] in "tTwW":
        syms.append((int(p[0], 16), p[2]))
addrs = [a for a, _ in syms]


def name(off):
    i = bisect.bisect_right(addrs, off) - 1
    if i < 0:
        return "?"
    n = syms[i][1]
    n = n.replace("__imp__", "")
    return f"{n}+0x{off - syms[i][0]:x}"


if pc_off is not None and logged_insn:
    dis = subprocess.run([DKP + "objdump", "-d", f"--start-address={pc_off:#x}", f"--stop-address={pc_off + 4:#x}", elf_path],
                         capture_output=True, text=True).stdout
    mm = re.search(r"^\s*%x:\s+([0-9a-f]{8})" % pc_off, dis, re.M)
    elf_insn = mm.group(1) if mm else None
    if elf_insn != logged_insn:
        print(f"ELF DOES NOT MATCH THE CRASHED BUILD: the log has instruction {logged_insn} at image+{pc_off:#x}, "
              f"this ELF has {elf_insn}. Download the fc3-switch-elf artifact of the same CI run.")
        sys.exit(1)
    print(f"ELF matches (instruction {logged_insn} at image+{pc_off:#x}).")

if not (pc_off is not None and logged_insn):
    print("WARNING: this log has no instruction word at the pc (abort/trap), so the ELF match cannot be verified: "
          "use the fc3-switch-elf of the SAME CI run or the names below may be wrong.")
print("pc        ", name(pc_off) if pc_off is not None else "?")
m = re.search(r"^lr 0x[0-9a-f]+ = image\+0x([0-9a-f]+)", log, re.M)
if m:
    print("lr        ", name(int(m.group(1), 16)))
print("frame chain:")
for m in re.finditer(r"^\s+#(\d+) image\+0x([0-9a-f]+)", log, re.M):
    print(f"  #{m.group(1):>2} {name(int(m.group(2), 16))}")
print("possible returns on the stack (a guest call stack, innermost first):")
for m in re.finditer(r"^\s+sp\+0x([0-9a-f]+)\s+image\+0x([0-9a-f]+)", log, re.M):
    print(f"  sp+0x{m.group(1):>5} {name(int(m.group(2), 16))}")
