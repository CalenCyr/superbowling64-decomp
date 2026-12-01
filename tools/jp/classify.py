"""Per C unit: compile for JP, compare each function (relocated fields masked) and .data/.rodata with the JP ROM."""
import sys, re, struct, subprocess, json, os
from jpcommon import ROOT, OUT
W = ROOT
import elf
jp = open(W + 'baserom.jp.z64', 'rb').read()
# subsegment table from the generated JP yaml
subs = []
seg = None
for l in open(W + 'superbowling.jp.yaml'):
    m = re.match(r'  - name: (\w+)', l)
    if m: seg = m.group(1)
    m = re.match(r'      - \[(0x[0-9A-F]+), (\.?\w+)(?:, ([^,\]]+))?(?:, ([^,\]]+))?(?:, ([^,\]]+))?\]', l)
    if m: subs.append((int(m.group(1), 16), m.group(2), m.group(3), seg))
    m = re.match(r'  - \[(0x[0-9A-F]+)\]', l)
    if m: subs.append((int(m.group(1), 16), 'end', None, None))
    m = re.match(r'    start: (0x[0-9A-F]+)', l)
starts = sorted(set(s[0] for s in subs))
def rng(unit, kind):
    for s in subs:
        if s[2] == unit and s[1] == kind:
            nxt = min(x for x in starts if x > s[0])
            return s[0], nxt
    return None
MASK = {2: 0, 4: 0xFC000000, 5: 0xFFFF0000, 6: 0xFFFF0000}
def cmp_section(e, sec, rom):
    n = sec.size
    m = bytearray(b'\xff' * n)
    for r in e.relocs.get(sec.index, []):
        mk = MASK.get(r.type, 0)
        for k in range(4):
            m[r.offset + k] &= (mk >> (24 - 8 * k)) & 0xFF
    diffs = [i for i in range(n) if (sec.data[i] & m[i]) != (jp[rom + i] & m[i])]
    return diffs
units = json.load(open(sys.argv[1]))
JPSYM = {}
for l in open(W + 'config/jp/symbol_addrs.txt'):
    m = re.match(r'^(\w+) = 0x([0-9A-F]+);(.*)', l)
    if m and 'type:func' in m.group(3):
        sg = re.search(r'segment:(\w+)', m.group(3))
        JPSYM[(m.group(1), sg.group(1) if sg else 'main')] = int(m.group(2), 16)
SEGBASE = {'main': (0x1050, 0x80025C50)}
for o, st in (('gacode', 0x3C450), ('rscode', 0x56EB0), ('gscode', 0x58E10), ('cacode', 0x67340), ('pvcode', 0x6A620), ('mgcode', 0x6BA60), ('opcode', 0x6BE40)):
    SEGBASE[o] = (st, 0x80112230)
def func_rom(name, seg):
    va = JPSYM.get((name, seg))
    if va is None: return None
    return SEGBASE[seg][0] + va - SEGBASE[seg][1]
def cmp_func(e, sec, off, size, rom):
    m = bytearray(b'\xff' * size)
    for r in e.relocs.get(sec.index, []):
        if off <= r.offset < off + size:
            mk = MASK.get(r.type, 0)
            for k in range(4):
                m[r.offset - off + k] &= (mk >> (24 - 8 * k)) & 0xFF
    return any((sec.data[off + i] & m[i]) != (jp[rom + i] & m[i]) for i in range(size))
res = {}
env = dict(os.environ)
for u in units:
    src = 'src/%s.c' % u
    obj = 'build/jp/src/%s.o' % u
    p = subprocess.run(['make', '-s', 'VERSION=jp', obj], cwd=W, capture_output=True, text=True, env=env)
    if p.returncode:
        res[u] = {'error': p.stderr[-300:]}; print(u, 'COMPILE ERROR'); continue
    e = elf.Elf(open(W + obj, 'rb').read(), obj)
    secs = {s.name: s for s in e.sections}
    r = {'funcs_diff': [], 'notes': []}
    t = rng(u, 'c')
    tsec = secs.get('.text')
    jsize = t[1] - t[0]
    r['text'] = (tsec.size, jsize)
    if tsec.size != jsize: r['notes'].append('text size %#x vs JP %#x' % (tsec.size, jsize))
    funcs = sorted([(s.value, s.size, s.name) for s in e.symbols if s.type == 2 and s.shndx == tsec.index])
    useg = u.split('/')[0] if '/' in u and not u.startswith('libkmc') else 'main'
    for off, size, name in funcs:
        rom = func_rom(name, useg)
        if rom is None: rom = t[0] + off
        if cmp_func(e, tsec, off, size, rom): r['funcs_diff'].append(name)
    for kind in ('.data', '.rodata'):
        s = secs.get(kind)
        rr = rng(u, kind)
        if s is None or s.size == 0:
            if rr: r['notes'].append('%s: JP has %#x, C none' % (kind, rr[1] - rr[0]))
            continue
        if rr is None: r['notes'].append('%s %#x: no JP subsegment' % (kind, s.size)); continue
        js = rr[1] - rr[0]
        if s.size > js: r['notes'].append('%s size %#x > JP %#x' % (kind, s.size, js)); continue
        if s.size < js and (js - s.size) >= 16: r['notes'].append('%s size %#x < JP %#x' % (kind, s.size, js))
        d = cmp_section(e, s, rr[0])
        if d:
            # symbols covering differing bytes
            syms = sorted([(x.value, x.size, x.name) for x in e.symbols if x.shndx == s.index and x.type in (0, 1) and x.name])
            hit = set()
            for dd in d:
                for off, size, name in syms:
                    if off <= dd < off + max(size, 1): hit.add(name)
            r['notes'].append('%s differs at %d bytes (%s)' % (kind, len(d), ','.join(sorted(hit)) or hex(d[0])))
    res[u] = r
    print(u, 'text %#x/%#x' % r['text'], 'DIFF:' + ','.join(r['funcs_diff']) if r['funcs_diff'] else 'ok', '|', '; '.join(r['notes']))
json.dump(res, open(sys.argv[2], 'w'), indent=1)
