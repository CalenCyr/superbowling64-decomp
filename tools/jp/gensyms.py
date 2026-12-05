"""config/jp/symbol_addrs.txt: the linked libultra members' symbols at their JP addresses, then the US names of
symbol_addrs.txt and of the US objects at the JP addresses lookup.py maps them to."""
import sys, re, subprocess, json, collections
from jpcommon import ROOT, OUT
S = OUT
W = ROOT
from lookup import lookup
import elf
place = json.load(open(S + 'place.json'))
VR = 0x80025C50 - 0x1050
def arch(p): return {m: b for m, b in elf.read_ar(open(W + p, 'rb').read(), p) if m.endswith('.o')}
I = arch('build/jp/ultralib/I/libgultra_rom/libgultra_rom.a'); J = arch('build/jp/ultralib/J/libgultra_rom/libgultra_rom.a')
FROM_I = {'sprite.o', 'sched.o', 'aisetnextbuf.o', 'destroythread.o', 'assert.o'}
EXTRA = {'.data': {'thread.o': 0x8005D810, 'reverb.o': 0x8005DB20, 'vitbl.o': 0x8005DBA0, 'vimodentsclan1.o': 0x8005EE00,
                   'vimodepallan1.o': 0x8005EE50, 'vimodempallan1.o': 0x8005EEA0}, '.rodata': {'libm_vals.o': 0x80060A70}}
lines = ['// JP (NBWJ): symbol addresses for superbowling.jp.yaml, the US names (symbol_addrs.txt) at their JP addresses.', '']
lines.append('// libultra (2.0I with its patch members; see AGENTS.md, "Versions"): the linked members\' symbols')
members = {m: d for m, d in place.items()}
for m, va in EXTRA['.data'].items(): members.setdefault(m, {'text': None, 'bases': {}})['bases']['.data'] = {hex(va): 1}
for m, va in EXTRA['.rodata'].items(): members.setdefault(m, {'text': None, 'bases': {}})['bases']['.rodata'] = {hex(va): 1}
libnames = set()
ent = []
for m, d in members.items():
    e = elf.Elf((I if m in FROM_I else J)[m], m)
    base = {'.text': d['text']}
    for k, v in d['bases'].items(): base[k] = int(list(v)[0], 16)
    for s in e.symbols:
        if s.bind != 1 or s.shndx == 0: continue   # global, defined
        if s.shndx >= 0xFF00:
            continue
        sec = e.sections[s.shndx].name
        if sec not in base or base[sec] is None: print('NOBASE', m, s.name, sec, file=sys.stderr); continue
        a = base[sec] + s.value
        typ = s.type
        if sec == '.text': attr = 'type:func defined:True'
        else: attr = ('size:0x%X ' % s.size if s.size else '') + 'defined:True'
        ent.append((a, '%s = 0x%08X; // %s' % (s.name, a, attr)))
        libnames.add(s.name)
lines += [l for _, l in sorted(ent)]
lines += ['', '// libultra boot parameters: absolute symbols defined by parameters.o']
for n, a in [('osTvType', 0x300), ('osRomType', 0x304), ('osRomBase', 0x308), ('osResetType', 0x30C), ('osCicId', 0x310),
             ('osVersion', 0x314), ('osMemSize', 0x318), ('osAppNMIBuffer', 0x31C)]:
    lines.append('%s = 0x%08X; // defined:True' % (n, 0x80000000 + a)); libnames.add(n)
# commons and other symbols the members' code references, at the addresses their JP relocations give
symrefs = json.load(open(S + 'symrefs.json'))
commons = {}
for m in list(J) + list(I):
    e = elf.Elf((J if m in J else I)[m], m)
    for sy in e.symbols:
        if sy.shndx == 0xFFF2: commons[sy.name] = sy.size
lines += ['', '// libultra commons (tentative definitions): the linker allocated them among the game\'s bss; their storage is the',
          '// bss asm\'s, at the address the members\' relocated references give']
for n in sorted(symrefs, key=lambda n: int(list(symrefs[n])[0], 16)):
    if n in libnames or n not in commons: continue
    a = int(list(symrefs[n])[0], 16)
    lines.append('%s = 0x%08X; // size:0x%X' % (n, a, commons[n])); libnames.add(n)
lines += ['', '// libultra members built from lib/ultralib-jp/ (2.0J sources edited back to the earlier JP patch)']
for n, a in [('osPfsFileState', 0x8004DAF0), ('osPfsNumFiles', 0x8004E060), ('osPfsReadWriteFile', 0x8004E160),
             ('osPfsFindFile', 0x8004E600), ('osPfsChecker', 0x80053D50), ('corrupted_init', 0x800541B0),
             ('corrupted', 0x80054308), ('__osContRamRead', 0x80053290)]:
    lines.append('%s = 0x%08X; // type:func defined:True' % (n, a)); libnames.add(n)
lines.append('__osPfsLastChannel = 0x8005EF60; // size:0x4 defined:True'); libnames.add('__osPfsLastChannel')
lines += ['', '// libultra members still asm in JP (their 2.0I patch versions match no ultralib build)']
for n, a in [('__osContRamWrite', 0x80053490)]:
    lines.append('%s = 0x%08X; // type:func' % (n, a)); libnames.add(n)
# US libultra regions (vram) where the near-map is meaningless
US_LIB = [(0x80042E10, 0x80055820), (0x8005D120, 0x8005F0F0), (0x80060790, 0x80060DE0), (0x800645C0, 0x80066B20)]
from lookup import rom_of
def rombss(seg, a):
    return rom_of(seg if seg in ('gacode','rscode','gscode','cacode','pvcode','mgcode','opcode') else 'main', a) is None
# data/rodata subsegments of the same size in both versions: a symbol inside maps linearly (its table's contents may
# differ, file numbers above all, but not its layout)
import yaml
def subsegs(path, segbase):
    Y = yaml.safe_load(open(path))
    out = []
    for sg in Y['segments']:
        if not isinstance(sg, dict) or 'subsegments' not in sg: continue
        lst = [x for x in sg['subsegments'] if isinstance(x, list)]
        for k, x in enumerate(lst):
            if len(x) > 2 and x[1] in ('.data', 'data', '.rodata', 'rodata') and k + 1 < len(lst):
                out.append((sg['name'], str(x[2]), x[1].lstrip('.'), x[0], lst[k + 1][0], sg['start'], sg['vram']))
    return out
US_SS = {(s[0], s[1], s[2]): s for s in subsegs(W + 'superbowling.yaml', None)}
JP_SS = {(s[0], s[1], s[2]): s for s in subsegs(W + 'superbowling.jp.yaml', None)}
def linear(seg, a):
    for k, u in US_SS.items():
        ua, ub = u[3] - u[5] + u[6], u[4] - u[5] + u[6]
        if k[0] == seg and ua <= a < ub and k in JP_SS:
            j = JP_SS[k]
            if j[4] - j[3] == u[4] - u[3]:
                return j[3] - j[5] + j[6] + a - ua
    return None
def in_uslib(a): return any(x <= a < y for x, y in US_LIB)
# US symbol_addrs lines
seen = set(libnames)
DROP = {'D_800603B8'}   # US 2DF0's 8 trailing zero bytes: JP has none (its address there is 51F0's strings)
cand = []
LIBCOMMONS = set()
_inc = False
for l in open(W + 'symbol_addrs.txt'):
    if l.startswith('// libultra commons'): _inc = True
    elif _inc and not l.strip(): _inc = False
    elif _inc and not l.startswith('//'): LIBCOMMONS.add(l.split()[0])
# by hand: commons whose JP address no matched code pairs, so lookup() guesses from a neighbour, and the guess is wrong;
# the JP address is the one the JP code (by now C, compiled for JP) names
FIX = {'scene_addUcode': 0x800FFF90}  # JP Obj_AddToDrawList stores it, JP Scene_AddToDrawList reads it
out2 = ['', '// game, libkmc, microcode and libultra commons: symbol_addrs.txt\'s names, mapped']
miss = []
for l in open(W + 'symbol_addrs.txt'):
    m = re.match(r'^(\S+)\s*=\s*0x([0-9A-Fa-f]+);\s*(?://\s*(.*))?$', l.strip())
    if not m: continue
    name, a, attr = m.group(1), int(m.group(2), 16), (m.group(3) or '')
    if name in seen or 'ignore:True' in attr or 'defined:True' in attr or name in DROP: continue
    sm = re.search(r'segment:(\w+)', attr)
    seg = sm.group(1) if sm else ('main' if a < 0x80112350 or a >= 0x80150000 else None)
    if seg is None: miss.append(('noseg', name)); continue
    if in_uslib(a) and seg == 'main': miss.append(('uslib', name)); continue
    j, q = lookup(seg, a)
    if name in FIX: j, q = FIX[name], 'ref'
    if j is None: miss.append(('unmapped', name, hex(a))); continue
    if name in LIBCOMMONS and q != 'ref': miss.append(('libcommon-unref', name, q)); continue
    if q not in ('exact', 'ref') and not rombss(seg, a):
        lj = linear(seg, a)
        if lj is not None: j, q = lj, 'linear'
        elif q != 'near:0x0': miss.append(('approx', name, hex(a), q)); continue
    seen.add(name)
    attr = re.sub(r'\s*align:0x[0-9A-Fa-f]+', '', attr).strip()
    seg2 = sm.group(1) if sm else 'main'
    cand.append((seg2, j, name, a, q, 'out2', '%s = 0x%08X;%s' % (name, j, (' // ' + attr) if attr else '')))
# ELF symbols not in symbol_addrs
ELF = W + 'build/superbowling.elf'
secname = {}
for l in subprocess.run(['mips64-linux-gnu-readelf','-SW',ELF],capture_output=True,text=True).stdout.splitlines():
    mm = re.match(r'\s*\[\s*(\d+)\]\s+(\S+)', l)
    if mm: secname[int(mm.group(1))] = mm.group(2)
skip = re.compile(r'^(\.|L[0-9A-F]{8}|_binary_|gcc2_compiled|.*\.|.*_(ROM_START|ROM_END|VRAM|VRAM_END|TEXT_START|TEXT_END|TEXT_SIZE|DATA_START|DATA_END|DATA_SIZE|RODATA_START|RODATA_END|RODATA_SIZE|BSS_START|BSS_END|BSS_SIZE)$|__romPos|jtbl_)')
out3 = ['', '// symbols the US objects define (C units), mapped']
for l in subprocess.run(['mips64-linux-gnu-readelf','-sW',ELF],capture_output=True,text=True).stdout.splitlines():
    p = l.split()
    if len(p) >= 8 and p[6].isdigit() and p[3] in ('FUNC', 'OBJECT'):
        name = p[7]
        if name in seen or skip.match(name) or '.' in name: continue
        sec = secname[int(p[6])].lstrip('.')
        seg = sec[:-4] if sec.endswith('_bss') else sec
        if seg in ('entry', 'header', 'ipl3'): continue
        a = int(p[1], 16); size = int(p[2], 0)
        if seg == 'main' and in_uslib(a): continue
        j, q = lookup(seg, a)
        if j is None: miss.append(('elf-unmapped', name, hex(a))); continue
        if name in LIBCOMMONS: continue
        if q not in ('exact', 'ref') and not rombss(seg, a):
            lj = linear(seg, a)
            if lj is not None: j, q = lj, 'linear'
            elif q != 'near:0x0': miss.append(('elf-approx', name, hex(a), q)); continue
        seen.add(name)
        attr = []
        if p[3] == 'FUNC': attr.append('type:func')
        elif size: attr.append('size:0x%X' % size)
        if seg not in ('main', 'fat', 'knstatic', 'rdpfifo'): attr.append('segment:' + seg)
        cand.append((seg if seg not in ('fat','knstatic','rdpfifo') else 'main', j, name, a, q, 'out3', '%s = 0x%08X;%s' % (name, j, (' // ' + ' '.join(attr)) if attr else '')))
RANK = {'ref': 0, 'exact': 1, 'linear': 1}
byaddr = collections.defaultdict(list)
for c in cand: byaddr[(c[0], c[1])].append(c)
libaddrs = set()
for l in lines:
    mm = re.match(r'^\S+ = 0x([0-9A-F]+);', l)
    if mm: libaddrs.add(int(mm.group(1), 16))
for k, lst in byaddr.items():
    if k[0] == 'main' and k[1] in libaddrs:
        for c in lst: miss.append(('clash-lib', c[2], hex(c[3]), c[4]))
        continue
    if len(lst) > 1:
        best = min(RANK.get(c[4], 2) for c in lst)
        keep = [c for c in lst if RANK.get(c[4], 2) == best]
        if best == 2 or len({c[3] for c in keep}) > 1:
            for c in lst: miss.append(('clash', c[2], hex(c[3]), c[4], hex(k[1])))
            continue
        lst = keep[:1]
    c = lst[0]
    (out2 if c[5] == 'out2' else out3).append(c[6])
MANUAL = ['entrypoint = 0x80025C00; // type:func', 'main = 0x80025C50; // type:func', 'fat_table = 0x80109F60;',
          'scene_rspInitDl = 0x8010A180;', 'gspF3DEX2_fifoTextStart = 0x80057E10;', 'gspL3DEX2_fifoTextStart = 0x800591A0;', 'scene_rdpInitDl = 0x8010A1A8;',
          'OP_Init = 0x80112230; // type:func segment:opcode', 'OP_Frame = 0x80112284; // type:func segment:opcode']
for l in open(W + 'symbol_addrs.txt'):
    m = re.match(r'^(op_\w+)\s*=\s*0x([0-9A-Fa-f]+);\s*(?://\s*(.*))?$', l.strip())
    if m and 0x80114350 <= int(m.group(2), 16) < 0x80114600:
        MANUAL.append('%s = 0x%08X; // %s' % (m.group(1), int(m.group(2), 16) - 0x340, m.group(3) or 'segment:opcode'))
out3 += ['', '// by hand: the entry, main, fat, knstatic and opcode symbols the map cannot place'] + [l for l in MANUAL if l.split()[0] not in seen]
open(OUT + 'symbol_addrs.txt', 'w').write('\n'.join(lines + out2 + out3) + '\n')
for x in miss: print(*x, file=sys.stderr)
