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
ap.add_argument("--cross", default="mips64-linux-gnu-", help="binutils prefix (the Makefile's CROSS)")
args = ap.parse_args()
elf, mapfile = args.build + "/superbowling.elf", args.build + "/superbowling.map"

# input .text ranges by output section (the overlays share their VRAM): {section: [(start, end, object)]}
ranges, cur = {}, None
for line in open(mapfile):
    m = re.match(r"^(\.\w+)\s+0x", line)
    if m:
        cur = m.group(1)
    m = re.match(r"^ \.text\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$", line.rstrip("\n"))
    if m and int(m.group(2), 16) and cur:
        a = int(m.group(1), 16)
        ranges.setdefault(cur, []).append((a, a + int(m.group(2), 16), m.group(3)))
secnames = {}
for line in subprocess.run([args.cross + "readelf", "-SW", elf], capture_output=True, text=True,
                           check=True).stdout.splitlines():
    m = re.match(r"\s*\[\s*(\d+)\]\s+(\S+)", line)
    if m:
        secnames[int(m.group(1))] = m.group(2)

orig = set()
for ln in open("config/rules.txt"):
    p = ln.split("#", 1)[0].split()
    if len(p) == 2 and p[0] == "original-asm":
        orig.add(p[1])

syms = subprocess.run([args.cross + "readelf", "-sW", elf], capture_output=True, text=True, check=True).stdout
funcs, twins = set(), set()
for line in syms.splitlines():
    p = line.split()
    if len(p) < 8 or not p[6].isdigit():
        continue
    if p[7].endswith(".NON_MATCHING"):
        twins.add(p[7][:-len(".NON_MATCHING")])
    elif p[3] == "FUNC" and int(p[2], 0) > 0:
        funcs.add((p[7], int(p[1], 16), secnames.get(int(p[6]))))


def owner(addr, section):
    for a, b, obj in ranges.get(section, []):
        if a <= addr < b:
            return obj
    return None


counts = {"game": [0, 0, 0], "libultra": [0, 0, 0]}   # from source, JP asm in a shared unit, JP asm
excluded = 0
for name, addr, section in sorted(funcs):
    obj = owner(addr, section)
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
