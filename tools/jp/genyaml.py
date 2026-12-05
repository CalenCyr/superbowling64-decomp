"""Generate superbowling.jp.yaml from the US yaml, the US->JP map and the libultra placement. MODES: unit -> 'c'|'asm'."""
import yaml, json, sys, bisect, re
from jpcommon import ROOT, OUT
from lookup import IV, IVS, lookup
W = ROOT
S = OUT
Y = yaml.safe_load(open(W + 'superbowling.yaml'))
# MODES: unit -> 'c' | 'asm'; by default the units the committed JP yaml links as C (the decisions it records)
if len(sys.argv) > 1:
    modes = json.load(open(sys.argv[1]))
else:
    # a code unit by its `c` subsegment, a data-only unit (no code) by its `.data` one
    modes = {m.group(1): 'c' for m in re.finditer(r'^      - \[0x[0-9A-F]+, (?:c|\.data), ([\w/]+)\]', open(W + 'superbowling.jp.yaml').read(), re.M)}
place = json.load(open(S + 'place.json'))
def mapro(off):
    i = bisect.bisect_right(IVS, off) - 1
    if i >= 0 and IV[i][0] <= off < IV[i][1]: return IV[i][2] + off - IV[i][0]
    if i + 1 < len(IV): return IV[i+1][2] - (IV[i+1][0] - off)
TEXT_FIX = {0x1060: 0x1050, 0x12260: 0x12330, 0x1B1A0: 0x1B120, 0x5E2B0: 0x5E0E0, 0x61640: 0x61630, 0x6BE70: 0x6BE40}
MAIN_RODATA_JP = [(0x3B570, '1060'), (0x3B648, '2DF0'), (0x3B678, '51F0'), (0x3B690, '5C10'), (0x3B6B0, 'BEF0'),
    (0x3B6C8, 'C650'), (0x3B728, '111A0'), (0x3B7E0, '12260'), (0x3B830, '12C70'), (0x3B854, '13230'), (0x3B860, '13490'),
    (0x3B870, '166B0'), (0x3B950, '19F50'), (0x3B960, '1B2D0'), (0x3B990, '1B890'), (0x3BA00, '1C980'), (0x3BA10, '1CB60'),
    (0x3BA50, '1DB90')]
DATA_FIX = {(0x3B8F0, '.rodata'): 0x3B7E0}
BSS_FIX = {('opcode', 0x80114350): 0x80114010, ('opcode', 0x80114360): 0x80114020, ('opcode', 0x80114370): 0x80114030,
           ('gscode', 0x80120790): 0x80120770, ('gscode', 0x801207A0): 0x80120780, ('gscode', 0x80120A20): 0x80120A00,
           ('gacode', 0x8012CDE0): 0x8012CCA0, ('rdpfifo', 0x8010A350): 0x8010A230, ('main', 0x800619B0): 0x80061890}
JPSEG = {'main': (0x1050, 0x80025C50), 'fat': (0x3C180, 0x80109F60), 'knstatic': (0x3C350, 0x8010A130),
         'rdpfifo': (0x3C450, 0x8010A230), 'gacode': (0x3C450, 0x80112230), 'rscode': (0x56EB0, 0x80112230),
         'gscode': (0x58E10, 0x80112230), 'cacode': (0x67340, 0x80112230), 'pvcode': (0x6A620, 0x80112230),
         'mgcode': (0x6BA60, 0x80112230), 'opcode': (0x6BE40, 0x80112230)}
JPBSS = {'main': 0xA91E0, 'gacode': 0x2580, 'rscode': 0x20, 'gscode': 0x2F0, 'cacode': 0x29260, 'mgcode': 0x1000, 'opcode': 0x2B0, 'rdpfifo': 0x8000}
ASSETS = [('idx', 0x6DC20), ('str', 0x76570), ('bgmptr', 0x3D1CA0), ('bgmwbk', 0x3D69A0), ('septr', 0x4D3D40),
          ('sewbk', 0x4D7270), ('bfx', 0x651680), ('pad', 0x652880)]
# libultra members that match no ultralib build: asm, or built from lib/ultralib-jp/ (the Makefile adds those to the archive)
LIB_ASM = {0x2E890: 'contramwrite'}
LIB_PATCH = {0x28EF0: 'pfsfilestate', 0x29460: 'pfsnumfiles', 0x29560: 'pfsreadwritefile', 0x29A00: 'pfssearchfile',
             0x2E690: 'contramread', 0x2F150: 'pfschecker'}
VR = 0x80025C50 - 0x1050
HEADER = '''# Super Bowling (Japan, NBWJ revision 0): the JP version's splat config (AGENTS.md, "Versions").
# Segments and units follow superbowling.yaml's (US): a `c` unit builds from the shared src/<unit>.c with
# -DVERSION_JP=1, an `asm` unit from JP's splat output in ver/jp/asm/. main's .rodata has 51F0's (Mem_Alloc's assert
# strings, absent in US). libultra: members of build/jp/ultralib/libgultra_rom.a (2.0J's, with 2.0I's for
# config/jp/libultra_2.0I.txt, and lib/ultralib-jp/'s) at their JP addresses; the members still asm are
# `asm, libultra/<member>`.
name: Super Bowling (Japan)
sha1: faa5ffdffec1fa56125130becb6e150032c6923e
options:
  basename: superbowling
  target_path: baserom.jp.z64
  elf_path: build/jp/superbowling.elf
  base_path: .
  platform: n64
  compiler: KMC

  build_path: build/jp
  asm_path: ver/jp/asm
  asset_path: ver/jp/assets
  src_path: src
  lib_path: build/jp/ultralib

  ld_script_path: superbowling.jp.ld
  ld_dependencies: True

  find_file_boundaries: True
  header_encoding: ASCII

  o_as_suffix: True
  use_legacy_include_asm: False
  generate_asm_macros_files: False
  mips_abi_float_regs: o32

  symbol_addrs_path:
    - config/jp/symbol_addrs.txt
  reloc_addrs_path:
    - config/jp/reloc_addrs.txt

  undefined_funcs_auto_path: ver/jp/undefined_funcs_auto.txt
  undefined_syms_auto_path: ver/jp/undefined_syms_auto.txt

  rodata_string_guesser_level: 2
  data_string_guesser_level: 2
  libultra_symbols: True
  gfx_ucode: f3dex
'''
def h(x): return '0x%X' % x
def mode(unit): return modes.get(unit, 'asm')
out = []
P = out.append
def lib_lines(section):
    items = []
    if section == '.text':
        for m, d in place.items():
            items.append((d['text'] - VR, '[%s, lib, libgultra_rom, %s]' % (h(d['text'] - VR), m[:-2])))
        for a, n in LIB_ASM.items():
            items.append((a, '[%s, asm, libultra/%s]' % (h(a), n)))
        for a, n in LIB_PATCH.items():
            items.append((a, '[%s, lib, libgultra_rom, %s]' % (h(a), n)))
    else:
        extra = {'.data': {'thread.o': 0x8005D810, 'reverb.o': 0x8005DB20, 'vitbl.o': 0x8005DBA0, 'vimodentsclan1.o': 0x8005EE00,
                           'vimodepallan1.o': 0x8005EE50, 'vimodempallan1.o': 0x8005EEA0},
                 '.rodata': {'libm_vals.o': 0x80060A70}, '.bss': {}}[section]
        for m, d in place.items():
            b = d['bases'].get(section)
            if b: extra.setdefault(m, int(list(b)[0], 16))
        for m, va in extra.items():
            if section == '.bss':
                items.append((va, '{ type: lib, vram: %s, name: libgultra_rom, object: %s, section: .bss }' % (h(va), m[:-2])))
            else:
                items.append((va - VR, '[%s, lib, libgultra_rom, %s, %s]' % (h(va - VR), m[:-2], section)))
        if section == '.data':
            items.append((0x8005EF60 - VR, '[%s, lib, libgultra_rom, contramread, .data]' % h(0x8005EF60 - VR)))
    return [l for _, l in sorted(items)]
for seg in Y['segments']:
    if not isinstance(seg, dict): continue
    name = seg['name']
    if seg['type'] == 'bin' and name in dict(ASSETS):
        P('  - name: %s\n    type: bin\n    start: %s\n' % (name, h(dict(ASSETS)[name]))); continue
    if name in ('header', 'ipl3'):
        P('  - name: %s\n    type: %s\n    start: %s\n' % (name, seg['type'], h(seg['start']))); continue
    if name == 'entry':
        P('  - name: entry\n    type: code\n    start: 0x1000\n    vram: 0x80025C00\n    subsegments:\n      - [0x1000, hasm]\n'); continue
    if name == 'pad': P('  - name: pad\n    type: bin\n    start: 0x652880\n'); continue
    rs, vs = JPSEG[name]
    lines = ['  - name: %s' % name, '    type: code', '    start: %s' % h(rs), '    vram: %s' % h(vs)]
    for k in ('follows_vram', 'exclusive_ram_id', 'symbol_name_format'):
        if k in seg: lines.append('    %s: %s' % (k, seg[k]))
    if name in JPBSS and 'bss_size' in seg: lines.append('    bss_size: %s' % h(JPBSS[name]))
    if 'subalign' in seg: lines.append('    subalign: null')
    if seg.get('bss_contains_common'): lines.append('    bss_contains_common: True')
    lines.append('    subsegments:')
    done_lib = set()
    for ss in seg['subsegments']:
        if isinstance(ss, list):
            st, ty = ss[0], ss[1]
            if ty == 'lib':
                sec = ss[4] if len(ss) > 4 else '.text'
                if sec not in done_lib:
                    done_lib.add(sec); lines += ['      - ' + l for l in lib_lines(sec)]
                continue
            if ty == 'c':
                unit = str(ss[2]) if len(ss) > 2 else '%X' % st
                j = TEXT_FIX.get(st) or mapro(st)
                lines.append('      - [%s, %s, %s]' % (h(j), 'c' if mode(unit) == 'c' else 'asm', unit))
            elif ty == '.rodata' and name == 'main' and not str(ss[2]).startswith('libkmc'):
                if 'mainrodata' in done_lib: continue
                done_lib.add('mainrodata')
                for a, unit in MAIN_RODATA_JP:
                    lines.append('      - [%s, %s, %s]' % (h(a), '.rodata' if mode(unit) == 'c' else 'rodata', unit))
            elif ty in ('.data', '.rodata'):
                unit = str(ss[2])
                j = DATA_FIX.get((st, ty)) or mapro(st)
                if mode(unit) == 'c': lines.append('      - [%s, %s, %s]' % (h(j), ty, unit))
                else: lines.append('      - [%s, %s, %s]' % (h(j), ty[1:], unit))
            elif ty == 'data':
                j = mapro(st)
                lines.append('      - [%s, data]' % h(j))
            elif ty == 'bin':
                lines.append('      - [%s, bin, %s]' % (h(mapro(st) if st != 0x32100 else 0x31FB0), ss[2]))
            elif ty == 'hasm':
                lines.append('      - [0x1000, hasm]')
        else:
            if ss['type'] == 'lib':
                if '.bss' not in done_lib:
                    done_lib.add('.bss'); lines += ['      - ' + l for l in lib_lines('.bss')]
                continue
            va = ss['vram']
            j = BSS_FIX.get((name, va))
            if j is None: j, q = lookup(name, va)
            unit = str(ss['name']) if ss.get('name') is not None else None
            ty = ss['type']
            if ty == '.bss' and mode(unit) != 'c': ty = 'bss'
            if unit: lines.append('      - { type: %s, vram: %s, name: %s }' % (ty, h(j), unit))
            else: lines.append('      - { type: %s, vram: %s }' % (ty, h(j)))
    # bss_contains_common only where the code units are C
    P('\n'.join(lines) + '\n')
hdr = HEADER
open(OUT + 'superbowling.jp.yaml', 'w').write(hdr + 'segments:\n' + '\n'.join(out) + '\n  - [0x800000]\n')
