#!/usr/bin/env python3
"""Progress of a version other than US (`make report VERSION=jp`): where each linked function comes from.

    python3 tools/version_report.py [--build build/jp]

objdiff and tools/progress.py measure US (AGENTS.md, "Versions"). A JP function is counted from the link
(<build>/superbowling.elf and .map): from the shared C when a src/ object defines it outside INCLUDE_ASM, from
ultralib when an archive member defines it, and JP asm otherwise (an asm-only unit under ver/jp/asm/, or a
`#if VERSION_JP` INCLUDE_ASM in a shared unit, whose symbol carries splat's `.NON_MATCHING` twin). The bytes are
the gate's to judge; this only says which source each function is built from. ORIGINAL-ASM functions
(config/rules.txt) are left out, as in the US headline."""
import argparse
import re
import subprocess
import sys

ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
ap.add_argument("--build", default="build/jp")
args = ap.parse_args()
elf, mapfile = args.build + "/superbowling.elf", args.build + "/superbowling.map"

# input .text ranges: (start, end, object)
ranges = []
for line in open(mapfile):
    m = re.match(r"^ \.text\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$", line.rstrip("\n"))
    if m and int(m.group(2), 16):
        a = int(m.group(1), 16)
        ranges.append((a, a + int(m.group(2), 16), m.group(3)))
ranges.sort()

orig = set()
for ln in open("config/rules.txt"):
    p = ln.split("#", 1)[0].split()
    if len(p) == 2 and p[0] == "original-asm":
        orig.add(p[1])

syms = subprocess.run(["mips64-linux-gnu-readelf", "-sW", elf], capture_output=True, text=True, check=True).stdout
funcs, twins = {}, set()
for line in syms.splitlines():
    p = line.split()
    if len(p) < 8 or not p[6].isdigit():
        continue
    if p[7].endswith(".NON_MATCHING"):
        twins.add(p[7][:-len(".NON_MATCHING")])
    elif p[3] == "FUNC" and int(p[2], 0) > 0:
        funcs.setdefault(p[7], int(p[1], 16))


def owner(addr):
    for a, b, obj in ranges:
        if a <= addr < b:
            return obj
    return None


counts = {"game": [0, 0, 0], "libultra": [0, 0, 0]}   # from source, JP asm in a shared unit, JP asm
excluded = 0
for name, addr in funcs.items():
    obj = owner(addr)
    if obj is None or "/assets/" in obj:
        continue
    if name in orig:
        excluded += 1
        continue
    lib = ".a(" in obj or "/asm/libultra/" in obj
    c = counts["libultra" if lib else "game"]
    if (".a(" in obj or "/src/" in obj) and name not in twins:
        c[0] += 1
    elif "/src/" in obj:
        c[1] += 1
    else:
        c[2] += 1
for cat, (src, shared_asm, asm) in counts.items():
    total = src + shared_asm + asm
    origin = "the shared C" if cat == "game" else "ultralib"
    print(f"jp {cat:9} from {origin} {src}/{total} functions ({100.0 * src / max(total, 1):.2f}%), JP asm {shared_asm + asm}"
          f" ({shared_asm} of them in shared units)")
print(f"ORIGINAL-ASM (excluded): {excluded}")
sys.exit(0)
