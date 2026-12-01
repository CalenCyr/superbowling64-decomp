"""compare every US function (from the linked ELF) with the JP ROM: masked instruction words (jal/j targets,
lui immediates, and non-sp-based addiu/load/store immediates masked)."""
import subprocess, struct, sys, re, collections
ELF, US, JP = sys.argv[1:4]
us = open(US,'rb').read(); jp = open(JP,'rb').read()
secs = {}
for l in subprocess.run(['mips64-linux-gnu-objdump','-h',ELF],capture_output=True,text=True).stdout.splitlines():
    m = re.match(r'\s*(\d+)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)', l)
    if m: secs[m.group(2)] = (int(m.group(4),16), int(m.group(5),16), int(m.group(3),16))
names = {}
for l in subprocess.run(['mips64-linux-gnu-readelf','-SW',ELF],capture_output=True,text=True).stdout.splitlines():
    m = re.match(r'\s*\[\s*(\d+)\]\s+(\S+)', l)
    if m: names[int(m.group(1))] = m.group(2)
funcs = []
for l in subprocess.run(['mips64-linux-gnu-readelf','-sW',ELF],capture_output=True,text=True).stdout.splitlines():
    p = l.split()
    if len(p) >= 8 and p[3] == 'FUNC' and p[6].isdigit() and int(p[2]) > 0 and not p[7].endswith('.NON_MATCHING'):
        sec = names[int(p[6])]
        if sec not in secs: continue
        vma, lma, size = secs[sec]
        a = int(p[1],16); funcs.append((sec, p[7], lma + a - vma, int(p[2])))
def mask(w):
    op = w >> 26; rs = (w >> 21) & 31
    if op in (2,3): return w & 0xFC000000
    if op == 15: return w & 0xFFFF0000
    if op in (9,0x20,0x21,0x23,0x24,0x25,0x28,0x29,0x2B,0x31,0x35,0x39,0x3D,0x37,0x3F,0x27) and rs != 29:
        return w & 0xFFFF0000
    return w
def words(d, o, n): return [mask(x) for x in struct.unpack('>%dI' % (n//4), d[o:o+n])]
jpw = [mask(x) for x in struct.unpack('>%dI' % (len(jp)//4), jp[:len(jp)//4*4])]
jpb = struct.pack('>%dI' % (0x6F000//4), *jpw[0x1000//4:0x70000//4])
index = collections.defaultdict(list)
K = 6
for i in range(0x1000//4, 0x70000//4):
    index[tuple(jpw[i:i+K])].append(i)
stats = collections.Counter(); rows = []
for sec, name, off, size in sorted(funcs, key=lambda f: f[2]):
    if off >= 0x70000 or sec.startswith('.') and sec[1:] in ('fat','knstatic'): continue
    w = words(us, off, size)
    cand = index.get(tuple(w[:K]), []) if len(w) >= K else []
    best = None
    wb = struct.pack('>%dI' % len(w), *w)
    pos = jpb.find(wb)
    while pos != -1 and pos % 4: pos = jpb.find(wb, pos + 1)
    if pos != -1: best = ('same', 0x1000 + pos)
    if not best:
        # look for a JP function with the same start but a different body: best prefix length
        bl, bc = 0, None
        for c in cand:
            n = 0
            while n < len(w) and jpw[c+n] == w[n]: n += 1
            if n > bl: bl, bc = n, c
        best = ('diff', bc*4 if bc is not None else None, bl)
    stats[(sec, best[0])] += 1
    rows.append((sec, name, off, size, best))
for sec in sorted({s for s, _ in stats}):
    print(f"{sec:10} same {stats[(sec,'same')]:4}  differ/not found {stats[(sec,'diff')]:4}")
print()
for sec, name, off, size, b in rows:
    if b[0] != 'same':
        print(f"{sec:10} {name:32} US {off:#08x} {size:#06x}  JP start {('%#08x' % b[1]) if b[1] is not None else 'not found':>10} matching prefix {b[2]*4:#x}")
