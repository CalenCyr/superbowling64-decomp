#!/usr/bin/env python3
"""Library signature scanner for MIPS N64 code: names the library functions in a ROM or a raw code binary.

  sigscan.py ROM.z64 [--db FILE ...] [--all] [--json] [--names]
  sigscan.py CODE.bin --base 0x80000400 [...]

A .z64 (big-endian; .v64 and .n64 byte orders are converted) is scanned whole, at every 4-byte offset; ROM offsets
map to VRAM through the header's entrypoint (the boot segment is loaded from ROM 0x1000 there; --boot overrides it
for CICs that move it). A raw binary (--base) maps file offset 0 to the given VRAM. Every ROM offset from the boot
segment's start on gets that mapping, which is wrong past the boot segment's end (overlays): a function whose
jumps into its own object's code imply another VRAM is given that one instead ('vram from its jumps'); offsets
before the boot segment show '?'.

Confidence, per match:
  high       at least sigdb.MIN_STRONG_WORDS instructions;
  confirmed  shorter, but a call edge confirms it: a high or confirmed caller's jal lands on it under its expected
             name, or its own jal lands on such a function under the name its relocation carries;
  plausible  shorter, unconfirmed, but some jal in the image targets it (so it is at least a function start);
  low        shorter and nothing else known (printed only with --all, as are matches inside a longer match).
'exact' adds that the unmasked bytes equal the linked copy the database records (the same build at the same
address), for functions with relocations. Signatures with identical masked code are one group: a match is
reported with every name of its group (ambiguous) unless call edges single one name out ('by callers' or 'by
callees').

Default databases: config/signatures/*.json next to this tool's repository.
"""
import argparse
import glob
import hashlib
import json
import os
import re
import struct
import sys
from array import array

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sigdb  # noqa: E402

DEFAULT_DB_DIR = os.path.join(os.path.dirname(os.path.dirname(HERE)), "config", "signatures")
FULL = 0xFFFFFFFF
ADDEND = re.compile(r"^(.*?)([+-]0x[0-9a-fA-F]+)$")


# ---- input -----------------------------------------------------------------------------------------------------

def to_big_endian(data):
    """Returns (bytes in .z64 order, format name) for a ROM in any of the three byte orders."""
    magic = data[:4]
    if magic == b"\x37\x80\x40\x12":                       # .v64: 16-bit byte-swapped
        a = array("H", data[:len(data) & ~1])
        a.byteswap()
        return a.tobytes(), "v64"
    if magic == b"\x40\x12\x37\x80":                       # .n64: 32-bit little-endian
        a = array("I", data[:len(data) & ~3])
        a.byteswap()
        return a.tobytes(), "n64"
    return data, "z64"


def words_of(data):
    a = array("I", data[:len(data) & ~3])
    if sys.byteorder == "little":
        a.byteswap()
    return a


# ---- database --------------------------------------------------------------------------------------------------

class Group:
    """Signatures with identical masked code: the same size, masked fields and masked SHA-1."""

    def __init__(self, sig):
        self.size = sig["size"]
        self.nwords = sig["size"] // 4
        self.sha1 = sig["sha1"]
        self.key = sig["key"]
        self.masks = sigdb.word_masks(self.nwords, sig["relocs"])
        self.masked_at = [(i, m) for i, m in enumerate(self.masks) if m != FULL]
        self.sigs = []

    @property
    def strong(self):
        return self.nwords >= sigdb.MIN_STRONG_WORDS

    def names(self):
        return sorted({s["name"] for s in self.sigs})

    def matches(self, words, i):
        n = self.nwords
        if i + n > len(words):
            return False
        chunk = words[i:i + n]
        for j, m in self.masked_at:
            chunk[j] &= m
        if sys.byteorder == "little":
            chunk.byteswap()
        return hashlib.sha1(chunk.tobytes()).hexdigest() == self.sha1


class Database:
    def __init__(self, paths):
        self.docs = [sigdb.load(p) for p in paths]
        self.groups = {}
        for doc in self.docs:
            for s in doc["functions"]:
                gid = (s["sha1"], s["size"], tuple((r[0], r[1]) for r in s["relocs"]))
                g = self.groups.get(gid)
                if g is None:
                    g = self.groups[gid] = Group(s)
                g.sigs.append(s)
        # index: (mask of word 0, mask of word 1) -> {key: [groups]}
        self.index = {}
        for g in self.groups.values():
            self.index.setdefault((g.masks[0], g.masks[1]), {}).setdefault(g.key, []).append(g)

    @property
    def functions(self):
        return [s for d in self.docs for s in d["functions"]]


def default_dbs():
    return sorted(glob.glob(os.path.join(DEFAULT_DB_DIR, "*.json")))


# ---- matching --------------------------------------------------------------------------------------------------

class Match:
    def __init__(self, group, index, rom):
        self.group = group
        self.index = index                  # word index in the scanned image
        self.rom = rom                      # ROM (or file) offset
        self.vram = None
        self.vram_from = None               # 'boot', 'base', 'jumps'
        self.confidence = "high" if group.strong else "low"
        self.exact = []                     # signatures whose linked bytes equal these
        self.names = group.names()
        self.resolved_by = None
        self.inside = None
        self.edges = {}                     # sig name -> confirmed callee names
        self.called_as = set()              # names that matched callers call it by
        self.jal_sites = 0                  # jal instructions anywhere in the image that target it

    @property
    def end(self):
        return self.rom + self.group.size

    @property
    def ambiguous(self):
        return len(self.names) > 1

    def name(self):
        return "|".join(self.names)


def find(db, words):
    """All (group, word index) pairs whose masked code is at that index."""
    found = []
    n = len(words)
    masked = {FULL: words}

    def view(m):
        if m not in masked:
            masked[m] = array("I", (w & m for w in words))
        return masked[m]

    c1, c2, mask = sigdb._MIX1, sigdb._MIX2, FULL
    for (m0, m1), table in db.index.items():
        a, b = view(m0), view(m1)
        hits = [i for i, x, y in zip(range(n - 1), a, b[1:])
                if (((x * c1) ^ (y * c2) ^ (x >> 7)) & mask) in table]
        for i in hits:
            k = ((a[i] * c1) ^ (b[i + 1] * c2) ^ (a[i] >> 7)) & mask
            for g in table[k]:
                if g.matches(words, i):
                    found.append((g, i))
    return found


def jal_target(word, pc):
    return (pc & 0xF0000000) | ((word & 0x03FFFFFF) << 2)


def split_target(name):
    m = ADDEND.match(name)
    if m and not name.startswith("."):
        return m.group(1), int(m.group(2), 16)
    return name, 0


class Scan:
    """One scan: the matches and what they say about each other."""

    def __init__(self, db, data, base=None, boot=None, rom_start=0):
        self.db = db
        self.words = words_of(data)
        self.data = data
        self.base = base                    # raw binary: VRAM of file offset 0
        self.boot = boot                    # z64: (rom offset, vram) of the boot segment
        self.rom_start = rom_start
        self.matches = [Match(g, i, rom_start + i * 4) for g, i in find(db, self.words)]
        self.matches.sort(key=lambda m: (m.rom, -m.group.size))
        self._vram()
        self._exact()
        self._nesting()
        self._edges()

    def word_at(self, m, off):
        return self.words[m.index + off // 4]

    def header_vram(self, rom):
        if self.base is not None:
            return self.base + rom
        if self.boot is not None and rom >= self.boot[0]:
            return self.boot[1] + rom - self.boot[0]
        return None

    def _vram(self):
        for m in self.matches:
            hv = self.header_vram(m.rom)
            jv = self._vram_from_jumps(m)
            if hv is not None and (jv is None or jv == hv):
                m.vram, m.vram_from = hv, "base" if self.base is not None else "boot"
            elif jv is not None:
                m.vram, m.vram_from = jv, "jumps"

    def _vram_from_jumps(self, m):
        """The VRAM that the function's jumps into its own object's code imply, or None."""
        votes = {}
        for s in m.group.sigs:
            for off, kind, target in (r[:3] for r in s["relocs"]):
                if kind != "j26" or not target.startswith(s.get("section", ".text")):
                    continue
                rest = target[len(s.get("section", ".text")):]
                x = int(rest[1:], 16) if rest.startswith("+") else 0 if not rest else None
                if x is None:
                    continue
                hv = self.header_vram(m.rom)
                top = (hv if hv is not None else 0x80000000) & 0xF0000000
                j = jal_target(self.word_at(m, off), top)
                start = j - x + s["offset"]
                votes[start] = votes.get(start, 0) + 1
            if votes:
                break
        if len(votes) == 1:
            return next(iter(votes))
        return None

    def _exact(self):
        for m in self.matches:
            digest = None
            for s in m.group.sigs:
                linked = s.get("linked")
                if not linked or not s["relocs"]:
                    continue
                if digest is None:
                    digest = hashlib.sha1(self.data[m.index * 4:m.index * 4 + m.group.size]).hexdigest()
                if digest == linked["sha1"]:
                    m.exact.append(s["name"])

    def _nesting(self):
        """Marks a match that lies inside a longer high-confidence match (a tail or a common fragment)."""
        outer = None
        for m in self.matches:
            if outer is not None and m.rom < outer.end and m is not outer:
                if not (m.rom == outer.rom and m.group.size == outer.group.size):
                    m.inside = outer
                    continue
            if m.group.strong and (outer is None or m.end > outer.end):
                outer = m

    def _edges(self):
        """Confirms short matches by their calls, and singles out one name of an ambiguous group by its callees."""
        by_vram = {}
        for m in self.matches:
            if m.vram is not None and m.inside is None:
                by_vram.setdefault(m.vram, []).append(m)
        trusted = lambda m: m.confidence in ("high", "confirmed")  # noqa: E731
        changed = True
        while changed:
            changed = False
            for m in self.matches:
                if m.vram is None or m.inside is not None:
                    continue
                for s in m.group.sigs:
                    hits = set()
                    for off, kind, target in (r[:3] for r in s["relocs"]):
                        if kind != "j26" or target.startswith("."):
                            continue
                        j = jal_target(self.word_at(m, off), m.vram + off)
                        for callee in by_vram.get(j, ()):
                            if target in callee.names or any(target in c.get("aliases", ()) for c in
                                                             callee.group.sigs):
                                hits.add(target)
                                if trusted(m):
                                    callee.called_as.add(target)
                                if trusted(m) and not trusted(callee):
                                    callee.confidence, changed = "confirmed", True
                                if trusted(callee) and not trusted(m):
                                    m.confidence, changed = "confirmed", True
                    m.edges[s["name"]] = hits
        for m in self.matches:
            if not m.ambiguous:
                continue
            callers = sorted(m.called_as & set(m.names))
            if len(callers) == 1:
                m.resolved_by, m.names = "callers", callers
                continue
            if m.edges:
                best = max(len(v) for v in m.edges.values())
                top = [n for n, v in m.edges.items() if len(v) == best]
                if best and len(top) == 1:
                    m.resolved_by, m.names = "callees", top
        self._jal_census()

    def _jal_census(self):
        """A short match that some jal in the image calls is at least a function start: 'plausible'."""
        low = {m.vram: m for m in self.matches if m.confidence == "low" and m.inside is None and m.vram is not None}
        if not low:
            return
        for k, w in enumerate(self.words):
            if w >> 26 == 3:
                hv = self.header_vram(self.rom_start + k * 4)
                m = low.get(jal_target(w, hv if hv is not None else 0x80000000))
                if m is not None:
                    m.jal_sites += 1
        for m in low.values():
            if m.jal_sites:
                m.confidence = "plausible"

    # ---- reporting ----------------------------------------------------------------------------------------------

    def reported(self, all_=False):
        return [m for m in self.matches if all_ or (m.confidence != "low" and m.inside is None)]

    def trusted(self):
        return [m for m in self.matches if m.confidence in ("high", "confirmed") and m.inside is None]

    def propagated_names(self):
        """{name: set of VRAMs} for the matched functions and the targets their relocations name."""
        out = {}

        def add(name, vram):
            out.setdefault(name, set()).add(vram)

        for m in self.trusted():
            if m.vram is None or m.ambiguous:
                continue
            add(m.names[0], m.vram)
            sig = next(s for s in m.group.sigs if s["name"] == m.names[0])
            for a in sig.get("aliases", ()):
                add(a, m.vram)
            relocs = sig["relocs"]
            for k, r in enumerate(relocs):
                off, kind, target = r[:3]
                if target.startswith("."):
                    continue
                name, addend = split_target(target)
                if len(r) > 3:                      # static to its object: qualify it, as a comment
                    name = "%s:%s" % (sig["object"], name)
                if kind == "j26":
                    add(name, jal_target(self.word_at(m, off), m.vram + off) - addend)
                elif kind == "hi16":
                    lo = next((r for r in relocs[k + 1:] if r[1] == "lo16" and r[2] == target), None)
                    if lo is None:
                        continue
                    hi_w, lo_w = self.word_at(m, off) & 0xFFFF, self.word_at(m, lo[0]) & 0xFFFF
                    addr = ((hi_w << 16) + (lo_w - 0x10000 if lo_w & 0x8000 else lo_w)) & FULL
                    add(name, (addr - addend) & FULL)
                elif kind == "w32":
                    add(name, (self.word_at(m, off) - addend) & FULL)
        return out


def boot_of(data):
    """(ROM offset, VRAM) of the boot segment from a .z64 header, or None if it does not look like one."""
    if len(data) < 0x1000 or data[:4] != b"\x80\x37\x12\x40":
        return None
    entry = struct.unpack_from(">I", data, 8)[0]
    if not 0x80000000 <= entry < 0x80800000:
        return None
    return 0x1000, entry


def scan_file(path, dbs=None, base=None, boot=None):
    raw = open(path, "rb").read()
    db = dbs if isinstance(dbs, Database) else Database(dbs or default_dbs())
    if base is not None:
        return Scan(db, raw, base=base)
    data, _ = to_big_endian(raw)
    return Scan(db, data, boot=boot or boot_of(data))


def fmt_vram(m):
    if m.vram is None:
        return "?"
    return "0x%08X" % m.vram


def as_json(scan, all_=False):
    out = []
    for m in scan.reported(all_):
        out.append({
            "rom": m.rom, "vram": m.vram, "vram_from": m.vram_from, "size": m.group.size,
            "names": m.names, "group": m.group.names(), "library": sorted({s["library"] for s in m.group.sigs}),
            "objects": sorted({s["object"] for s in m.group.sigs if s["name"] in m.names}),
            "confidence": m.confidence, "exact": m.exact, "resolved_by": m.resolved_by,
            "inside": m.inside.name() if m.inside else None,
        })
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("image", help=".z64/.v64/.n64 ROM, or a raw big-endian code binary with --base")
    ap.add_argument("--db", action="append", help="signature database (repeatable; default: config/signatures)")
    ap.add_argument("--base", type=lambda s: int(s, 0), help="raw binary: VRAM of its first byte")
    ap.add_argument("--boot", help="ROM:VRAM of the boot segment, overriding the header (e.g. 0x1000:0x80000400)")
    ap.add_argument("--all", action="store_true", help="also print low-confidence and nested matches")
    ap.add_argument("--json", action="store_true", help="JSON output")
    ap.add_argument("--names", action="store_true",
                    help="print splat-style symbol lines for the matches and the names their relocations carry")
    args = ap.parse_args(argv)
    boot = None
    if args.boot:
        r, v = args.boot.split(":")
        boot = (int(r, 0), int(v, 0))
    scan = scan_file(args.image, args.db, args.base, boot)
    if args.json:
        json.dump(as_json(scan, args.all), sys.stdout, indent=1)
        print()
        return 0
    if args.names:
        for name, vrams in sorted(scan.propagated_names().items(), key=lambda kv: (min(kv[1]), kv[0])):
            if ":" in name:
                print("// static %s = %s;" % (name, ", ".join("0x%08X" % v for v in sorted(vrams))))
            elif len(vrams) == 1:
                print("%s = 0x%08X;" % (name, next(iter(vrams))))
            else:
                print("// %s: conflicting addresses %s" % (name, ", ".join("0x%08X" % v for v in sorted(vrams))))
        return 0
    col = "OFFSET" if args.base is not None else "ROM"
    print("%-9s %-10s %6s  %-9s %-9s %s" % (col, "VRAM", "SIZE", "CONF", "LIBRARY", "NAME"))
    for m in scan.reported(args.all):
        libs = ",".join(sorted({s["library"] for s in m.group.sigs}))
        notes = []
        if m.exact:
            notes.append("exact")
        if m.ambiguous:
            notes.append("ambiguous")
        if m.resolved_by:
            notes.append("one of %s, by %s" % ("|".join(m.group.names()), m.resolved_by))
        if m.vram_from == "jumps":
            notes.append("vram from its jumps")
        if m.inside:
            notes.append("inside %s" % m.inside.name())
        print("0x%07X %-10s %6d  %-9s %-9s %s%s" % (m.rom, fmt_vram(m), m.group.size, m.confidence, libs, m.name(),
                                                    "  (" + "; ".join(notes) + ")" if notes else ""))
    counts = {}
    for m in scan.matches:
        key = "nested" if m.inside else m.confidence
        counts[key] = counts.get(key, 0) + 1
    print("# %d signatures in %d groups; matches: %s" % (
        len(scan.db.functions), len(scan.db.groups),
        ", ".join("%s %d" % kv for kv in sorted(counts.items()))), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
