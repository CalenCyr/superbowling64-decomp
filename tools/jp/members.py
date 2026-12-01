"""Where each ultralib member's .text (2.0I, 2.0J, 2.0K archives) matches the JP ROM's libultra region, relocated
fields masked: members.json, one {archive: (size, [ROM offsets])} per member."""
import sys, struct, json
from jpcommon import ROOT, OUT
import elf
MASK = {2: 0, 4: 0xFC000000, 5: 0xFFFF0000, 6: 0xFFFF0000}
# JP's libultra region of main (ROM), and the three ultralib builds' archives (2.0I, 2.0J: JP; 2.0K: US)
LO, HI = 0x1E190, 0x30AF0
ARCHIVES = [ROOT + 'build/jp/ultralib/%s/libgultra_rom/libgultra_rom.a' % v for v in 'IJ'] + [ROOT + 'build/ultralib/K/libgultra_rom/libgultra_rom.a']
jp = open(ROOT + 'baserom.jp.z64', 'rb').read()
jw = struct.unpack('>%dI' % ((HI - LO) // 4), jp[LO:HI])
res = {}
for tag, path in zip('IJK', ARCHIVES):
    for member, body in elf.read_ar(open(path, 'rb').read(), path):
        if not member.endswith('.o'): continue
        e = elf.Elf(body, member)
        for sec in e.sections:
            if sec.name != '.text' or sec.size == 0: continue
            n = sec.size // 4
            w = struct.unpack('>%dI' % n, sec.data)
            m = [0xFFFFFFFF] * n
            for r in e.relocs.get(sec.index, []):
                m[r.offset // 4] &= MASK.get(r.type, 0)
            # strip trailing zero padding (nops) from comparison length? keep full
            hits = []
            for p in range(0, len(jw) - n + 1, 4):   # 16-byte steps
                if all((jw[p + i] & m[i]) == (w[i] & m[i]) for i in range(n)):
                    hits.append(LO + p * 4)
            res.setdefault(member, {})[tag] = (sec.size, hits)
json.dump(res, open(OUT + 'members.json', 'w'))
for mem in sorted(res, key=lambda k: min([h for t in res[k].values() for h in t[1]] or [1 << 30])):
    r = res[mem]
    if any(h for _, h in r.values()):
        print(mem, ' '.join('%s:%#x:%s' % (t, r[t][0], ','.join(hex(x) for x in r[t][1])) for t in 'IJK' if t in r))
