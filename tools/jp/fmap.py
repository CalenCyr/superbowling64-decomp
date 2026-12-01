"""Map every US function to JP ROM: exact masked matches (all occurrences), pick nearest to running delta."""
import subprocess, struct, sys, re, json
from jpcommon import ROOT, OUT
W = ROOT
ELF = W+'build/superbowling.elf'
us = open(W+'rom.z64','rb').read(); jp = open(W+'baserom.jp.z64','rb').read()
secs = {}
for l in subprocess.run(['mips64-linux-gnu-objdump','-h',ELF],capture_output=True,text=True).stdout.splitlines():
    m = re.match(r'\s*(\d+)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)', l)
    if m: secs[m.group(2)] = (int(m.group(4),16), int(m.group(5),16), int(m.group(3),16))
names = {}
for l in subprocess.run(['mips64-linux-gnu-readelf','-SW',ELF],capture_output=True,text=True).stdout.splitlines():
    m = re.match(r'\s*\[\s*(\d+)\]\s+(\S+)', l)
    if m: names[int(m.group(1))] = m.group(2)
funcs = {}
for l in subprocess.run(['mips64-linux-gnu-readelf','-sW',ELF],capture_output=True,text=True).stdout.splitlines():
    p = l.split()
    if len(p) >= 8 and p[3] == 'FUNC' and p[6].isdigit() and int(p[2]) > 0 and not p[7].endswith('.NON_MATCHING'):
        sec = names[int(p[6])]
        if sec not in secs: continue
        vma, lma, size = secs[sec]
        a = int(p[1],16); off = lma + a - vma
        funcs[off] = (sec, p[7], off, int(p[2]), a)
funcs = sorted(funcs.values(), key=lambda f: f[2])
def mask(w):
    op = w >> 26; rs = (w >> 21) & 31
    if op in (2,3): return w & 0xFC000000
    if op == 15: return w & 0xFFFF0000
    if op in (9,0x20,0x21,0x23,0x24,0x25,0x28,0x29,0x2B,0x31,0x35,0x39,0x3D,0x37,0x3F,0x27) and rs != 29:
        return w & 0xFFFF0000
    return w
N = 0x70000
jpm = struct.pack('>%dI' % (N//4), *[mask(x) for x in struct.unpack('>%dI' % (N//4), jp[:N])])
rows = []
delta = 0
for sec, name, off, size, va in funcs:
    if off >= N: continue
    w = struct.pack('>%dI' % (size//4), *[mask(x) for x in struct.unpack('>%dI' % (size//4), us[off:off+size])])
    occ = []; pos = jpm.find(w)
    while pos != -1:
        if pos % 4 == 0: occ.append(pos)
        pos = jpm.find(w, pos+1)
    if occ:
        j = min(occ, key=lambda p: abs(p - off - delta))
        st = 'same' if len(occ) == 1 else 'same%d' % len(occ)
        delta = j - off
    else:
        j = None; st = 'diff'
    rows.append(dict(sec=sec, name=name, us=off, size=size, va=va, jp=j, st=st))
json.dump(rows, open(OUT + 'fmap.json','w'), indent=0)
prev = None
for r in rows:
    d = None if r['jp'] is None else r['jp'] - r['us']
    if d != prev or r['st'] != 'same':
        print(f"{r['sec']:8} {r['name']:30} US {r['us']:#07x} {r['size']:#06x} JP {str(r['jp'] if r['jp'] is None else hex(r['jp'])):>9} d={str(d if d is None else hex(d))} {r['st']}")
    prev = d
