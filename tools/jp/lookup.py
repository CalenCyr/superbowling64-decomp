"""lookup(segment, US address) -> (JP address, quality): exact (in a mapped interval), ref (a referenced-address pair),
near:<delta> (from the nearest interval or bss reference below)."""
import json, bisect, collections
from jpcommon import OUT
D = json.load(open(OUT + 'addrmap.json'))
SEGS = {s[0]: s for s in D['segs']}
IV = sorted(D['intervals'])
IVS = [i[0] for i in IV]
# bss ranges (US vram start, end, JP vram start) per segment
BSS = {'main': (0x80060EA0, 0x8010A080), 'gacode': (0x8012CDD0, 0x8012F350), 'rscode': (0x801142A0, 0x801142C0),
       'gscode': (0x80120780, 0x80120A70), 'cacode': (0x80115630, 0x8013E890), 'mgcode': (0x80112730, 0x80113730),
       'opcode': (0x80114350, 0x80114600), 'rdpfifo': (0x8010A350, 0x80112350)}
OVL = ('gacode','rscode','gscode','cacode','pvcode','mgcode','opcode')
refs = collections.defaultdict(dict)
for seg, u, j, n in D['refs']:
    ctx = seg if 0x80112350 <= u < 0x80150000 and seg in OVL else 'main'
    if ctx == 'main' and 0x80112350 <= u: continue  # main code can't name overlay addresses reliably
    refs[ctx][u] = j
REFK = {k: sorted(v) for k, v in refs.items()}
def rom_of(seg, va):
    s = SEGS.get(seg)
    if not s: return None
    off = s[1] + va - s[3]
    if s[1] <= off < s[2]: return off
    return None
def jp_rom_to_vram(seg, joff):
    s = SEGS[seg]; return s[6] + joff - s[4]
def lookup(seg, va):
    """-> (jp vram, quality) quality in exact/ref/near:<delta src>/None"""
    ctx = seg if seg in OVL else ('main' if seg in ('main', 'entry') else seg)
    off = rom_of(ctx, va) if ctx in SEGS else None
    if off is not None:
        i = bisect.bisect_right(IVS, off) - 1
        if i >= 0 and IV[i][0] <= off < IV[i][1]:
            return jp_rom_to_vram(ctx, IV[i][2] + off - IV[i][0]), 'exact'
        if va in refs.get(ctx, {}): return refs[ctx][va], 'ref'
        # nearest lower interval in the same segment
        if i >= 0 and rom_of(ctx, va - (off - IV[i][1]) ) is not None and IV[i][0] >= SEGS[ctx][1]:
            d = (IV[i][2] - IV[i][0])
            return jp_rom_to_vram(ctx, off + d), 'near:%#x' % (off - IV[i][1])
        return None, None
    # bss / rdpfifo
    rk = 'rdpfifo' if seg == 'rdpfifo' else ctx
    if va in refs.get(ctx, {}): return refs[ctx][va], 'ref'
    lst = REFK.get(ctx, [])
    b = BSS.get(rk)
    if b and b[0] <= va < b[1]:
        cand = [u for u in lst if b[0] <= u < b[1]]
        k = bisect.bisect_right(cand, va) - 1
        if k >= 0:
            u = cand[k]; return refs[ctx][u] + va - u, 'near:%#x' % (va - u)
        if cand:
            u = cand[0]; return refs[ctx][u] + va - u, 'nearup:%#x' % (u - va)
    return None, None
