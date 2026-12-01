#!/usr/bin/env python3
"""filemap.py -- map the str file indices of the US ROM to the JP ROM's, by content.

    python3 tools/filemap.py [--us rom.z64] [--jp baserom.jp.z64]            print the whole map
    python3 tools/filemap.py --check include/files.h                         check the header's constants
    python3 tools/filemap.py --lookup 0x9CE 2682 ...                          the JP index of US indices
    python3 tools/filemap.py --reverse 0x8B1 ...                              the US index of JP indices

The two versions number the members of the str segment ("STR     SYS", indexed by "IDX     SYS") differently,
so every file index the code names (Cache_GetFile( index, ... ), image and model tables) differs between them.
This tool finds each US member's JP counterpart from the ROMs alone, in passes:

  content   the decompressed member is byte-identical in JP, and only one JP member holds those bytes;
  model     a model file (FILE_TYPE1, include/filecache.h) names other members by index (its parts' mesh and
            material pairs); with those indices mapped through the map so far, it equals exactly one JP member
            (repeated until nothing changes);
  neighbour the members between two mapped ones whose JP counterparts are as far apart, in either direction (JP
            often numbers a run of US members in reverse), when the JP members between are all unmapped;
  similar   members of the same size whose bytes mostly agree (a localised image keeps its palette and most
            pixels): the best pair first, when at least half its bytes agree and every other candidate is at least
            0.05 worse; then the neighbour pass again.
The last two are weaker: where the JP code names another member, the code decides. Members left over (localised
images whose size changed, say) are unmapped; the JP code alone gives their counterparts.

--check reads the `#define NAME FILE_NUM( us, jp )` lines of include/files.h and fails on a constant whose JP index
contradicts a content or model pairing, unless the line carries a `/* JP: ... */` comment saying why (JP shows
another file there). It prints how each constant's JP index is backed: content, model, neighbour, similar, code
(no pairing, or a weak one the JP code overrules) or noted. The map itself is printed, never stored: nothing from
the ROMs is written to the repository.
"""

import argparse
import hashlib
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import assets  # noqa: E402

ROMS = {
    # version: (default path, BW64FAT ROM offset, its RAM address)
    "us": ("rom.z64", 0x3C2A0, 0x8010A080),
    "jp": ("baserom.jp.z64", 0x3C180, 0x80109F60),
}


def read_members(path, fat_rom, fat_ram):
    """The str segment's members, decompressed, in index order."""
    with open(path, "rb") as f:
        rom = f.read()
    assets.FAT_ROM, assets.FAT_RAM = fat_rom, fat_ram
    fat = {name: (start, end) for name, start, end in assets.read_fat(rom)}
    istart, iend = fat[assets.IDX_NAME]
    sstart, _ = fat[assets.STR_NAME]
    entries, _ = assets.split_idx(rom[istart:iend])
    members = []
    for off, size, raw in entries:
        data = rom[sstart + off:sstart + off + size]
        if size != raw:
            data = assets.lz_decode(data)[:raw]
        members.append(data)
    return members


def is_image(data):
    """An image (fileImage_t, Draw_Image): a 16-byte header {type, width, height, 0}, then for type 0 a 16-colour
    palette and 4-bit pixels, for type 1 a 256-colour palette and 8-bit pixels, for type 2 16-bit pixels."""
    if len(data) < 16:
        return False
    itype, width, height, zero = struct.unpack(">4I", data[:16])
    sizes = {0: 32 + width * height // 2, 1: 512 + width * height, 2: width * height * 2}
    return zero == 0 and itype in sizes and 0 < width <= 1024 and 0 < height <= 1024 and len(data) == 16 + sizes[itype]


def model_refs(data):
    """Byte offsets of the u16 file indices in a FILE_TYPE1 model, or None when data is not one."""
    if len(data) < 12 or is_image(data):
        return None
    nparts = struct.unpack(">I", data[:4])[0]
    if nparts == 0 or nparts > 64 or 8 + 4 * nparts > len(data):
        return None
    offs = []
    for i in range(nparts):
        part = struct.unpack(">I", data[8 + 4 * i:12 + 4 * i])[0]
        if part < 8 + 4 * nparts or part + 0x30 > len(data) or part % 4:
            return None
        nrefs = struct.unpack(">h", data[part + 0x2E:part + 0x30])[0]
        if nrefs < 0 or part + 0x30 + 4 * nrefs > len(data):
            return None
        offs += [part + 0x30 + 2 * k for k in range(2 * nrefs)]
    return offs


def _neighbours(result, taken):
    """Map the runs between two anchors whose JP images are as far apart, in either direction (JP often numbers a
    run of US members in reverse), when the JP members between are all unmapped."""
    anchors = sorted(result)
    for a, b in zip(anchors, anchors[1:]):
        if b - a < 2:
            continue
        ja, jb = result[a][0], result[b][0]
        if abs(jb - ja) != b - a:
            continue
        step = 1 if jb > ja else -1
        if any(ja + step * k in taken for k in range(1, b - a)):
            continue
        for k in range(1, b - a):
            result[a + k] = (ja + step * k, "neighbour")
            taken.add(ja + step * k)


def _similar(us, jp, result, taken):
    """Pair the unmapped members of equal size by the share of equal bytes (a localised image keeps its palette
    and most of its pixels): the best pair first, when it is the best of its row and column, at least half its
    bytes agree, and every other candidate of its row and column is at least 0.05 worse."""
    uu = [i for i in range(len(us)) if i not in result]
    uj = [j for j in range(len(jp)) if j not in taken]
    score = {}
    for i in uu:
        for j in uj:
            if len(us[i]) == len(jp[j]) and us[i][:4] == jp[j][:4]:
                a, b = us[i], jp[j]
                score[i, j] = sum(x == y for x, y in zip(a, b)) / len(a)
    while score:
        (i, j), s = max(score.items(), key=lambda kv: kv[1])
        row = sorted((v for (x, y), v in score.items() if x == i and y != j), reverse=True)
        col = sorted((v for (x, y), v in score.items() if y == j and x != i), reverse=True)
        if s < 0.5:
            break
        if (row and row[0] > s - 0.05) or (col and col[0] > s - 0.05):
            # a tie: leave both to the neighbour pass or the code's evidence
            for k in [k for k in score if k[0] == i or k[1] == j]:
                del score[k]
            continue
        result[i] = (j, "similar")
        taken.add(j)
        for k in [k for k in score if k[0] == i or k[1] == j]:
            del score[k]


def build_map(us, jp):
    """{US index: (JP index, pass)}"""
    hj = {}
    for j, d in enumerate(jp):
        hj.setdefault(hashlib.sha1(d).digest(), []).append(j)
    result = {}
    taken = set()
    for i, d in enumerate(us):
        cand = hj.get(hashlib.sha1(d).digest(), [])
        if len(cand) == 1:
            result[i] = (cand[0], "content")
            taken.add(cand[0])

    # models: substitute the indices they name, then compare
    jrefs = {j: model_refs(d) for j, d in enumerate(jp)}
    urefs = {i: model_refs(d) for i, d in enumerate(us)}
    changed = True
    while changed:
        changed = False
        jnorm = {}
        for j, offs in jrefs.items():
            if offs is not None and j not in taken:
                jnorm.setdefault(hashlib.sha1(jp[j]).digest(), []).append(j)
        for i, offs in urefs.items():
            if offs is None or i in result:
                continue
            d = bytearray(us[i])
            ok = True
            for o in offs:
                ref = struct.unpack(">H", d[o:o + 2])[0]
                if ref not in result:
                    ok = False
                    break
                d[o:o + 2] = struct.pack(">H", result[ref][0])
            if not ok:
                continue
            cand = jnorm.get(hashlib.sha1(bytes(d)).digest(), [])
            if len(cand) == 1 and cand[0] not in taken:
                result[i] = (cand[0], "model")
                taken.add(cand[0])
                changed = True

    _neighbours(result, taken)
    _similar(us, jp, result, taken)
    _neighbours(result, taken)
    return result


def parse_header(path):
    """{name: (US index, JP index, noted)} from the header's `#define NAME FILE_NUM( us, jp )` lines; noted when
    the line carries a `/* JP: ... */` comment, which accepts a JP index that is not the US file's counterpart."""
    consts = {}
    for line in open(path):
        m = re.match(r"\s*#\s*define\s+(\w+)\s+FILE_NUM\(\s*(0x[0-9A-Fa-f]+|\d+)\s*,\s*(0x[0-9A-Fa-f]+|\d+)\s*\)", line)
        if m:
            consts[m.group(1)] = (int(m.group(2), 0), int(m.group(3), 0), "/* JP:" in line)
    return consts


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--us", default=ROMS["us"][0])
    ap.add_argument("--jp", default=ROMS["jp"][0])
    ap.add_argument("--check", metavar="HEADER")
    ap.add_argument("--lookup", nargs="+", metavar="INDEX")
    ap.add_argument("--reverse", nargs="+", metavar="INDEX")
    args = ap.parse_args(argv)
    us = read_members(args.us, *ROMS["us"][1:])
    jp = read_members(args.jp, *ROMS["jp"][1:])
    fmap = build_map(us, jp)

    if args.lookup:
        for s in args.lookup:
            i = int(s, 0)
            j = fmap.get(i)
            print("%#06x -> %s" % (i, "%#06x (%s)" % j if j else "unmapped"))
        return 0
    if args.reverse:
        back = {j: (i, kind) for i, (j, kind) in fmap.items()}
        for s in args.reverse:
            j = int(s, 0)
            i = back.get(j)
            print("JP %#06x -> %s" % (j, "US %#06x (%s)" % i if i else "unmapped"))
        return 0
    if args.check:
        consts = parse_header(args.check)
        tally = {}
        bad = 0
        for name in sorted(consts):
            u, j, noted = consts[name]
            got = fmap.get(u)
            if got is None:
                verdict = "code"            # no counterpart by content: the JP code alone gives it
            elif got[0] == j:
                verdict = got[1]
            elif got[1] in ("similar", "neighbour"):
                verdict = "code"            # a weak pairing the JP code overrules
                print("%s: %s: JP %#x, where %s pairing gives %#x (the JP code decides)" % (args.check, name, j,
                                                                                         got[1], got[0]))
            elif noted:
                verdict = "noted"           # the JP code names another file here, and the header says why
            else:
                verdict = "conflict"
                print("%s: %s: JP %#x, but US %#x is JP %#x by %s" % (args.check, name, j, u, got[0], got[1]))
                bad += 1
            tally[verdict] = tally.get(verdict, 0) + 1
        print("FILEMAP %s: %d constants (%s)" % ("OK" if not bad else "FAIL", len(consts),
                                                ", ".join("%s %d" % kv for kv in sorted(tally.items()))))
        return 1 if bad else 0

    counts = {}
    for i in range(len(us)):
        j = fmap.get(i)
        kind = j[1] if j else "unmapped"
        counts[kind] = counts.get(kind, 0) + 1
        print("%#06x %s %s" % (i, "%#06x" % j[0] if j else "-", kind))
    print("# US %d members, JP %d; %s" % (len(us), len(jp), ", ".join("%s %d" % kv for kv in sorted(counts.items()))))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
