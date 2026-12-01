"""Minimal readers for 32-bit big-endian MIPS ELF files and `ar` archives (stdlib only).

Only what the signature builder needs: sections, the symbol table and REL relocations of a relocatable object, and the
symbols of a linked executable. ELF64, little-endian and RELA sections are rejected or ignored.
"""
import struct

SHT_SYMTAB = 2
SHT_REL = 9
SHT_NOBITS = 8
SHF_EXECINSTR = 0x4

STT_NOTYPE, STT_OBJECT, STT_FUNC, STT_SECTION, STT_FILE = 0, 1, 2, 3, 4
STB_LOCAL, STB_GLOBAL, STB_WEAK = 0, 1, 2
SHN_UNDEF, SHN_ABS, SHN_COMMON = 0, 0xFFF1, 0xFFF2

# MIPS relocation types (System V MIPS ABI)
R_MIPS_NONE, R_MIPS_16, R_MIPS_32, R_MIPS_REL32, R_MIPS_26 = 0, 1, 2, 3, 4
R_MIPS_HI16, R_MIPS_LO16, R_MIPS_GPREL16, R_MIPS_LITERAL = 5, 6, 7, 8
R_MIPS_GOT16, R_MIPS_PC16, R_MIPS_CALL16, R_MIPS_GPREL32 = 9, 10, 11, 12


class Section:
    def __init__(self, index, name, type_, flags, addr, offset, size, link, info, entsize, data):
        self.index, self.name, self.type, self.flags = index, name, type_, flags
        self.addr, self.offset, self.size = addr, offset, size
        self.link, self.info, self.entsize = link, info, entsize
        self.data = data

    @property
    def executable(self):
        return bool(self.flags & SHF_EXECINSTR)


class Symbol:
    def __init__(self, index, name, value, size, info, shndx):
        self.index, self.name, self.value, self.size, self.shndx = index, name, value, size, shndx
        self.type = info & 0xF
        self.bind = info >> 4


class Reloc:
    def __init__(self, offset, type_, sym):
        self.offset, self.type, self.sym = offset, type_, sym


class Elf:
    """A parsed ELF32 big-endian file. `sections` by index, `symbols` by index, `relocs[section index]`."""

    def __init__(self, data, name="?"):
        self.name = name
        if data[:4] != b"\x7fELF":
            raise ValueError("%s: not an ELF file" % name)
        if data[4] != 1 or data[5] != 2:
            raise ValueError("%s: only ELF32 big-endian is supported" % name)
        (self.type, self.machine, _, self.entry, _, shoff, self.flags, _, _, _, shentsize, shnum,
         shstrndx) = struct.unpack_from(">HHIIIIIHHHHHH", data, 16)
        raw = []
        for i in range(shnum):
            raw.append(struct.unpack_from(">IIIIIIIIII", data, shoff + i * shentsize))
        strtab = raw[shstrndx]
        names = data[strtab[4]:strtab[4] + strtab[5]]

        def cstr(blob, off):
            return blob[off:blob.index(b"\0", off)].decode("latin-1")

        self.sections = []
        for i, (nm, ty, fl, ad, of, sz, li, inf, al, es) in enumerate(raw):
            body = b"" if ty == SHT_NOBITS else data[of:of + sz]
            self.sections.append(Section(i, cstr(names, nm), ty, fl, ad, of, sz, li, inf, es, body))

        self.symbols = []
        self.relocs = {}
        for sec in self.sections:
            if sec.type == SHT_SYMTAB:
                symstr = self.sections[sec.link].data
                for j in range(sec.size // 16):
                    nm, val, sz, info, _, shndx = struct.unpack_from(">IIIBBH", sec.data, j * 16)
                    self.symbols.append(Symbol(j, cstr(symstr, nm), val, sz, info, shndx))
        for sec in self.sections:
            if sec.type == SHT_REL:
                lst = self.relocs.setdefault(sec.info, [])
                for j in range(sec.size // 8):
                    off, info = struct.unpack_from(">II", sec.data, j * 8)
                    lst.append(Reloc(off, info & 0xFF, info >> 8))
                lst.sort(key=lambda r: r.offset)


def read_ar(data, name="?"):
    """Yields (member name, bytes) for each regular member of a System V / GNU `ar` archive."""
    if data[:8] != b"!<arch>\n":
        raise ValueError("%s: not an ar archive" % name)
    pos, longnames = 8, b""
    while pos + 60 <= len(data):
        hdr = data[pos:pos + 60]
        ident = hdr[:16].decode("latin-1").rstrip()
        size = int(hdr[48:58].decode("latin-1").strip())
        body = data[pos + 60:pos + 60 + size]
        pos += 60 + size + (size & 1)
        if ident == "/" or ident == "/SYM64/":
            continue
        if ident == "//":
            longnames = body
            continue
        if ident.startswith("/") and ident[1:].isdigit():
            off = int(ident[1:])
            end = longnames.index(b"\n", off)
            ident = longnames[off:end].decode("latin-1")
        yield ident.rstrip("/"), body
