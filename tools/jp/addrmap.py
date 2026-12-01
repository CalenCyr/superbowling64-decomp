"""US -> JP address pairs: positional (ROM) intervals and referenced-address pairs (VRAM)."""
import json, struct, difflib, collections
from jpcommon import ROOT, OUT
W = ROOT
us = open(W+'rom.z64','rb').read(); jp = open(W+'baserom.jp.z64','rb').read()
# segments: name, US rom start, US rom end, US vram, JP rom start, JP rom end, JP vram, US data start, JP data start
SEGS = [
 ('main',   0x1060, 0x3C2A0, 0x80025C60, 0x1050, 0x3C180, 0x80025C50, 0x364E0, 0x36390),
 ('gacode', 0x3C570, 0x56FF0, 0x80112350, 0x3C450, 0x56EB0, 0x80112230, 0x4D820, 0x4D6E0),
 ('rscode', 0x56FF0, 0x58F40, 0x80112350, 0x56EB0, 0x58E10, 0x80112230, 0x58EF0, 0x58DC0),
 ('gscode', 0x58F40, 0x67370, 0x80112350, 0x58E10, 0x67340, 0x80112230, 0x62130, 0x62110),
 ('cacode', 0x67370, 0x6A650, 0x80112350, 0x67340, 0x6A620, 0x80112230, 0x6A380, 0x6A350),
 ('pvcode', 0x6A650, 0x6BA90, 0x80112350, 0x6A620, 0x6BA60, 0x80112230, 0x6A950, 0x6A920),
 ('mgcode', 0x6BA90, 0x6BE70, 0x80112350, 0x6BA60, 0x6BE40, 0x80112230, 0x6BC90, 0x6BC60),
 ('opcode', 0x6BE70, 0x6DE70, 0x80112350, 0x6BE40, 0x6DC20, 0x80112230, 0x6DBD0, 0x6D980),
 ('fat',    0x3C2A0, 0x3C470, 0x8010A080, 0x3C180, 0x3C350, 0x80109F60, 0x3C2A0, 0x3C180),
 ('knstatic',0x3C470,0x3C570, 0x8010A250, 0x3C350, 0x3C450, 0x8010A130, 0x3C470, 0x3C350),
]
def seg_of_rom(off):
    for s in SEGS:
        if s[1] <= off < s[2]: return s
def us_vram(off):
    s = seg_of_rom(off); return s[3] + off - s[1]
def jp_vram_from_seg(s, joff): return s[6] + joff - s[4]
def mask(w):
    op = w >> 26; rs = (w >> 21) & 31
    if op in (2,3): return w & 0xFC000000
    if op == 15: return w & 0xFFFF0000
    if op in (9,0x20,0x21,0x23,0x24,0x25,0x28,0x29,0x2B,0x31,0x35,0x39,0x3D,0x37,0x3F,0x27) and rs != 29:
        return w & 0xFFFF0000
    return w
LOADSTORE = (9,0x20,0x21,0x23,0x24,0x25,0x27,0x28,0x29,0x2B,0x31,0x35,0x39,0x3D,0x37,0x3F)
GPR_LOAD = (0x20,0x21,0x23,0x24,0x25,0x27,0x37)
def sext(v): return v - 0x10000 if v & 0x8000 else v
def dest(w):
    op = w >> 26
    if op == 0: return (w >> 11) & 31
    if 8 <= op <= 15 or op in GPR_LOAD or op in (0x18,0x19): return (w >> 16) & 31
    if op == 3: return 31
    return None
fmap = json.load(open(OUT + 'fmap.json'))
intervals = []   # (us_rom, us_rom_end, jp_rom)
refs = collections.Counter()  # (seg, us_vram, jp_vram)
def code_pairs(uoff, joff, n, segname):
    hi = {}
    for i in range(0, n, 4):
        a = struct.unpack('>I', us[uoff+i:uoff+i+4])[0]; b = struct.unpack('>I', jp[joff+i:joff+i+4])[0]
        if mask(a) != mask(b): hi.clear(); continue
        op = a >> 26; rs = (a >> 21) & 31; rt = (a >> 16) & 31
        if op == 3:
            ut = ((uoff + 0x80000000) & 0xF0000000) | ((a & 0x3FFFFFF) << 2)
            jt = ((joff + 0x80000000) & 0xF0000000) | ((b & 0x3FFFFFF) << 2)
            ut = 0x80000000 | ((a & 0x3FFFFFF) << 2); jt = 0x80000000 | ((b & 0x3FFFFFF) << 2)
            refs[(segname, ut, jt)] += 1
        elif op == 15:
            hi[rt] = (a & 0xFFFF, b & 0xFFFF); continue
        elif op in LOADSTORE and rs in hi and rs != 29:
            ua = (hi[rs][0] << 16) + sext(a & 0xFFFF); ja = (hi[rs][1] << 16) + sext(b & 0xFFFF)
            refs[(segname, ua & 0xFFFFFFFF, ja & 0xFFFFFFFF)] += 1
        d = dest(a)
        if d is not None and d in hi: del hi[d]
for r in fmap:
    if r['jp'] is None: continue
    if 0x1E210 <= r['us'] < 0x30C20: continue   # libultra: its JP link order and members differ
    intervals.append((r['us'], r['us'] + r['size'], r['jp']))
    s = seg_of_rom(r['us'])
    code_pairs(r['us'], r['jp'], r['size'], s[0])
# data regions
def toks(d, a, b):
    return ['P' if 0x80000000 <= x < 0x80400000 else x for (x,) in struct.iter_unpack('>I', d[a:b])]
for s in SEGS:
    name, ua, ub, uv, ja, jb, jv, ud, jd = s
    U = toks(us, ud, ub); J = toks(jp, jd, jb)
    sm = difflib.SequenceMatcher(None, U, J, autojunk=False)
    for i, j, n in sm.get_matching_blocks():
        if n < 3: continue
        intervals.append((ud + i*4, ud + (i+n)*4, jd + j*4))
        for k in range(n):
            if U[i+k] == 'P':
                a = struct.unpack('>I', us[ud+(i+k)*4:ud+(i+k)*4+4])[0]
                b = struct.unpack('>I', jp[jd+(j+k)*4:jd+(j+k)*4+4])[0]
                refs[(name, a, b)] += 1
intervals.sort()
json.dump({'intervals': intervals, 'refs': [[k[0], k[1], k[2], v] for k, v in refs.items()], 'segs': SEGS}, open(OUT + 'addrmap.json', 'w'))
print(len(intervals), 'intervals', len(refs), 'refs')
