"""Signature database: build signatures from relocatable MIPS objects, load and save the JSON files.

A signature never holds code bytes. Per function it keeps the size, every relocated field (offset, kind, target
name), a SHA-1 of the instruction words with those fields zeroed, and a 32-bit index key mixed from the first two
masked words (used only to find candidates fast; the SHA-1 decides). See docs/library-reuse.md for the format.
"""
import hashlib
import json
import struct

import elf

FORMAT = "sigscan-1"

# relocation type -> (kind, mask of the bits the linker writes)
RELOC_KINDS = {
    elf.R_MIPS_16: ("h16", 0x0000FFFF),
    elf.R_MIPS_32: ("w32", 0xFFFFFFFF),
    elf.R_MIPS_REL32: ("rel32", 0xFFFFFFFF),
    elf.R_MIPS_26: ("j26", 0x03FFFFFF),
    elf.R_MIPS_HI16: ("hi16", 0x0000FFFF),
    elf.R_MIPS_LO16: ("lo16", 0x0000FFFF),
    elf.R_MIPS_GPREL16: ("gprel16", 0x0000FFFF),
    elf.R_MIPS_LITERAL: ("literal", 0x0000FFFF),
    elf.R_MIPS_GOT16: ("got16", 0x0000FFFF),
    elf.R_MIPS_PC16: ("pc16", 0x0000FFFF),
    elf.R_MIPS_CALL16: ("call16", 0x0000FFFF),
    elf.R_MIPS_GPREL32: ("gprel32", 0xFFFFFFFF),
}
KIND_MASKS = {kind: mask for kind, mask in RELOC_KINDS.values()}

# A function shorter than this many instructions is weak evidence on its hash alone: the scanner reports it as
# "low" unless a call edge confirms it.
MIN_STRONG_WORDS = 8

_MIX1, _MIX2 = 0x9E3779B1, 0x85EBCA77


def kind_mask(kind):
    """Mask of a relocation kind; an unknown kind ("r<type>") masks the whole word."""
    return KIND_MASKS.get(kind, 0xFFFFFFFF)


def prefix_key(w0, w1):
    """The index key of a function: a 32-bit mix of its first two masked instruction words."""
    return ((w0 * _MIX1) ^ (w1 * _MIX2) ^ (w0 >> 7)) & 0xFFFFFFFF


def word_masks(nwords, relocs):
    """Per-word masks (1 bits are kept) for a function of nwords words with relocs [(offset, kind, ...)]."""
    masks = [0xFFFFFFFF] * nwords
    for r in relocs:
        masks[r[0] // 4] &= ~kind_mask(r[1]) & 0xFFFFFFFF
    return masks


def masked_sha1(words, masks):
    return hashlib.sha1(struct.pack(">%dI" % len(words), *[w & m for w, m in zip(words, masks)])).hexdigest()


def is_delay_slot_owner(w):
    """True if instruction word w is a jump or branch, whose next word is its delay slot."""
    op = w >> 26
    if op == 0:
        return (w & 0x3F) in (0x08, 0x09)                      # jr, jalr
    if op == 1:
        return ((w >> 16) & 0x1F) in (0, 1, 2, 3, 0x10, 0x11, 0x12, 0x13)  # bltz..bgezall
    if op in (2, 3, 4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17):     # j, jal, beq..bgtz, beql..bgtzl
        return True
    if op in (0x10, 0x11, 0x12) and ((w >> 21) & 0x1F) == 8:  # bc0/bc1/bc2
        return True
    return False


def _sext16(v):
    return v - 0x10000 if v & 0x8000 else v


class _Object:
    """Function extraction and relocation naming for one relocatable object."""

    def __init__(self, data, name):
        self.elf = elf.Elf(data, name)
        self.name = name
        # names of symbols defined in each section, by offset (for section-relative targets)
        self.defined = {}
        for s in self.elf.symbols:
            if s.name and s.type in (elf.STT_FUNC, elf.STT_OBJECT, elf.STT_NOTYPE) and 0 < s.shndx < 0xFF00 \
                    and "." not in s.name:
                cur = self.defined.setdefault((s.shndx, s.value), s)
                if cur.bind == elf.STB_LOCAL and s.bind != elf.STB_LOCAL:
                    self.defined[(s.shndx, s.value)] = s

    def _addend(self, sec, relocs, i):
        """The addend the assembler left in the instruction for relocs[i] (REL: in the field)."""
        r = relocs[i]
        w = struct.unpack_from(">I", sec.data, r.offset)[0]
        if r.type == elf.R_MIPS_26:
            return (w & 0x03FFFFFF) << 2
        if r.type == elf.R_MIPS_HI16:
            for r2 in relocs[i + 1:]:
                if r2.type == elf.R_MIPS_LO16 and r2.sym == r.sym:
                    w2 = struct.unpack_from(">I", sec.data, r2.offset)[0]
                    return ((w & 0xFFFF) << 16) + _sext16(w2 & 0xFFFF)
            return (w & 0xFFFF) << 16
        if r.type == elf.R_MIPS_LO16:
            for r2 in reversed(relocs[:i]):
                if r2.type == elf.R_MIPS_HI16 and r2.sym == r.sym:
                    w2 = struct.unpack_from(">I", sec.data, r2.offset)[0]
                    return ((w2 & 0xFFFF) << 16) + _sext16(w & 0xFFFF)
            return _sext16(w & 0xFFFF)
        if r.type in (elf.R_MIPS_32, elf.R_MIPS_GPREL32):
            return w
        if r.type in (elf.R_MIPS_16, elf.R_MIPS_GPREL16, elf.R_MIPS_LITERAL):
            return _sext16(w & 0xFFFF)
        return 0

    def _target(self, sec, relocs, i):
        r = relocs[i]
        sym = self.elf.symbols[r.sym]
        addend = self._addend(sec, relocs, i)
        if sym.type == elf.STT_SECTION:
            tsec = self.elf.sections[sym.shndx]
            named = self.defined.get((sym.shndx, addend))
            if named is not None:
                return named.name, named.bind == elf.STB_LOCAL
            return ("%s+0x%X" % (tsec.name, addend) if addend else tsec.name), False
        local = sym.bind == elf.STB_LOCAL
        if r.type == elf.R_MIPS_26 or not addend:
            return sym.name, local
        return "%s%+#x" % (sym.name, addend), local

    def functions(self):
        """Yields dicts with name, aliases, local, section offset, size and relocs for each function."""
        e = self.elf
        for sec in e.sections:
            if not sec.executable or not sec.data:
                continue
            syms = [s for s in e.symbols if s.shndx == sec.index and s.name and "." not in s.name]
            funcs = [s for s in syms if s.type == elf.STT_FUNC
                     or (s.type in (elf.STT_OBJECT, elf.STT_NOTYPE) and s.bind != elf.STB_LOCAL)]
            by_addr = {}
            for s in funcs:
                by_addr.setdefault(s.value, []).append(s)
            starts = sorted(by_addr)
            relocs = e.relocs.get(sec.index, [])
            for k, start in enumerate(starts):
                group = by_addr[start]
                # primary: a sized FUNC, a global before a weak alias before a local
                group.sort(key=lambda s: (s.size == 0, s.type != elf.STT_FUNC,
                                          {elf.STB_GLOBAL: 0, elf.STB_WEAK: 1}.get(s.bind, 2), s.name))
                primary = group[0]
                size = primary.size
                if not size:
                    end = starts[k + 1] if k + 1 < len(starts) else sec.size
                    nw = (end - start) // 4
                    words = struct.unpack_from(">%dI" % nw, sec.data, start)
                    while nw and words[nw - 1] == 0:
                        nw -= 1
                    if nw and nw < (end - start) // 4 and is_delay_slot_owner(words[nw - 1]):
                        nw += 1                                   # the delay slot nop
                    size = nw * 4
                if size < 8 or start + size > sec.size:
                    continue
                rl = []
                for i, r in enumerate(relocs):
                    if start <= r.offset < start + size:
                        kind = RELOC_KINDS.get(r.type, ("r%d" % r.type, 0))[0]
                        if kind == "r0":
                            continue
                        target, local = self._target(sec, relocs, i)
                        # a 4th element "local" marks a target that is static to the object
                        rl.append([r.offset - start, kind, target] + (["local"] if local else []))
                yield {
                    "name": primary.name,
                    "aliases": sorted({s.name for s in group[1:]} - {primary.name}),
                    "local": primary.bind == elf.STB_LOCAL,
                    "section": sec.name,
                    "offset": start,
                    "size": size,
                    "relocs": rl,
                    "words": struct.unpack_from(">%dI" % (size // 4), sec.data, start),
                }


def signatures_from_object(data, objname):
    """Signature dicts for every function of one relocatable object (bytes)."""
    out = []
    for f in _Object(data, objname).functions():
        words = f.pop("words")
        masks = word_masks(len(words), f["relocs"])
        f["object"] = objname
        f["sha1"] = masked_sha1(words, masks)
        f["key"] = prefix_key(words[0] & masks[0], words[1] & masks[1])
        out.append(f)
    return out


# ---- database files -------------------------------------------------------------------------------------------

FUNC_FIELDS = ("name", "aliases", "object", "section", "offset", "size", "local", "sha1", "key", "relocs", "linked")


def save(path, header, functions):
    """Writes a database: the header pretty-printed, then one function per line (diff-friendly)."""
    doc = dict(header)
    doc["format"] = FORMAT
    lines = ["{"]
    for k, v in doc.items():
        lines.append("  %s: %s," % (json.dumps(k), json.dumps(v, sort_keys=True)))
    lines.append('  "functions": [')
    body = []
    for f in functions:
        g = {k: f[k] for k in FUNC_FIELDS if k in f and f[k] is not None and f[k] is not False and f[k] != []}
        body.append("    " + json.dumps(g, separators=(", ", ": ")))
    lines.append(",\n".join(body))
    lines.append("  ]")
    lines.append("}")
    with open(path, "w") as fp:
        fp.write("\n".join(lines) + "\n")


def load(path):
    with open(path) as fp:
        doc = json.load(fp)
    if doc.get("format") != FORMAT:
        raise ValueError("%s: format %r, expected %r" % (path, doc.get("format"), FORMAT))
    for f in doc["functions"]:
        f.setdefault("aliases", [])
        f.setdefault("relocs", [])
        f.setdefault("local", False)
        f["library"] = doc["library"]
    return doc
