"""The libultra members JP links: each one's .text offset (members.json, or by hand), and its .data/.rodata/.bss bases
from its relocations against the JP ROM: place.json; symrefs.json, the JP addresses its references to outside
symbols (commons) resolve to."""
import sys, struct, json, collections
from jpcommon import ROOT, OUT
import elf
S = OUT
jp = open(ROOT + 'baserom.jp.z64', 'rb').read()
VR = 0x80025C50 - 0x1050
def arch(p): return {m: b for m, b in elf.read_ar(open(p, 'rb').read(), p) if m.endswith('.o')}
I = arch(ROOT + 'build/jp/ultralib/I/libgultra_rom/libgultra_rom.a'); J = arch(ROOT + 'build/jp/ultralib/J/libgultra_rom/libgultra_rom.a')
FROM_I = {'sprite.o', 'sched.o', 'aisetnextbuf.o', 'destroythread.o', 'assert.o'}
r = json.load(open(S + 'members.json'))
manual = {'parameters.o': 0x20A00, 'vigetcurrframebuf.o': 0x23C80, 'vigetnextframebuf.o': 0x23CC0,
          'vigetcurrcontext.o': 0x2CE50, 'siacs.o': 0x2CEC0, 'piacs.o': 0x2CFD0, 'sirawread.o': 0x2FA80, 'sirawwrite.o': 0x2FAD0, 'assert.o': 0x21530}
skip = {'heapcheck.o', 'getactivequeue.o', 'getcurrfaultthread.o', 'vigetnextcontext.o', 'pigettype.o', 'sprawread.o', 'sprawwrite.o',
        'ackramromread.o', 'ackramromwrite.o', 'synfreefx.o'}
text = {}
for m, d in r.items():
    if m in skip: continue
    if m in manual: text[m] = manual[m]; continue
    t = 'I' if m in FROM_I else 'J'
    if t in d and len(d[t][1]) == 1: text[m] = d[t][1][0]
    elif t in d and len(d[t][1]) > 1: print('AMBIG', m, d[t][1])
def sext(v): return v - 0x10000 if v & 0x8000 else v
out = {}
symrefs = collections.defaultdict(collections.Counter)
for m, off in sorted(text.items(), key=lambda kv: kv[1]):
    body = (I if m in FROM_I else J)[m]
    e = elf.Elf(body, m)
    secs = {s.index: s for s in e.sections}
    tsec = [s for s in e.sections if s.name == '.text'][0]
    bases = collections.defaultdict(collections.Counter)
    rel = e.relocs.get(tsec.index, [])
    pend = []
    for rr in rel:
        sym = e.symbols[rr.sym]
        if sym.shndx in secs and secs[sym.shndx].name in ('.data', '.rodata', '.bss'):
            tname = secs[sym.shndx].name
        else:
            tname = None
        if rr.type == 4 and tname is None and sym.name:
            w = struct.unpack('>I', jp[off+rr.offset:off+rr.offset+4])[0]
            ow = struct.unpack('>I', tsec.data[rr.offset:rr.offset+4])[0]
            symrefs[sym.name][0x80000000 | ((w & 0x3FFFFFF) << 2)] += 1
        if rr.type == 5:
            pend.append(rr)
        elif rr.type == 6:
            lo_obj = struct.unpack('>I', tsec.data[rr.offset:rr.offset+4])[0] & 0xFFFF
            lo_jp = struct.unpack('>I', jp[off+rr.offset:off+rr.offset+4])[0] & 0xFFFF
            for h in pend:
                hi_obj = struct.unpack('>I', tsec.data[h.offset:h.offset+4])[0] & 0xFFFF
                hi_jp = struct.unpack('>I', jp[off+h.offset:off+h.offset+4])[0] & 0xFFFF
                if tname is None and sym.name and e.symbols[h.sym].name == sym.name:
                    ahl = (hi_obj << 16) + sext(lo_obj)
                    addr = ((hi_jp << 16) + sext(lo_jp)) & 0xFFFFFFFF
                    symrefs[sym.name][addr - ahl] += 1
                if tname:
                    ahl = (hi_obj << 16) + sext(lo_obj) + sym.value
                    addr = ((hi_jp << 16) + sext(lo_jp)) & 0xFFFFFFFF
                    bases[tname][addr - ahl] += 1
            if not pend and tname:
                pass
            pend = [] if True else pend
    # .data's word relocations to named symbols, once the member's .data base is known
    dsec = [x for x in e.sections if x.name == '.data']
    db = bases.get('.data')
    if dsec and db and len(db) == 1:
        dbase = list(db)[0]
        for rr in e.relocs.get(dsec[0].index, []):
            sym = e.symbols[rr.sym]
            if rr.type == 2 and sym.name and sym.type != 3:
                o = dbase - VR + rr.offset
                w = struct.unpack('>I', jp[o:o+4])[0]
                ow = struct.unpack('>I', dsec[0].data[rr.offset:rr.offset+4])[0]
                symrefs[sym.name][w - ow] += 1
    sizes = {s.name: s.size for s in e.sections if s.name in ('.text', '.data', '.rodata', '.bss')}
    out[m] = {'text': VR + off, 'sizes': sizes, 'src': 'I' if m in FROM_I else 'J',
              'bases': {k: {hex(a): n for a, n in v.items()} for k, v in bases.items()}}
    print('%-22s %s text %08X %s  %s' % (m, out[m]['src'], VR + off, {k: hex(v) for k, v in sizes.items() if v}, {k: list(v) for k, v in out[m]['bases'].items()}))
json.dump(out, open(S + 'place.json', 'w'), indent=1)
json.dump({k: {hex(a): n for a, n in v.items()} for k, v in symrefs.items()}, open(S + 'symrefs.json', 'w'), indent=1)
for k, v in sorted(symrefs.items()):
    if len(v) > 1: print('MULTI', k, {hex(a): n for a, n in v.items()})
