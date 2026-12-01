#!/usr/bin/env python3
"""Builds config/signatures/*.json from this repository's own build (run `make` first).

  libultra.json  every function of build/ultralib/K/libgultra_rom/libgultra_rom.a (ultralib, 2.0K libgultra_rom,
                 KMC gcc 2.7.2); the members the game links carry their address and linked hash
  libkmc.json    every function of build/src/libkmc/*.o (KMC's C runtime, libm, llmath)
  n_audio.json   the functions symbol_addrs.txt names n_* (n_audio SDK names), from the game objects that define
                 them

The gate proves those objects' bytes equal retail, so the signatures describe the retail code. No code bytes are
written: only sizes, relocated fields, masked SHA-1s and index keys (sigdb.py).

  build_db.py [--root DIR] [--out DIR] [--check]   (--check: compare with the committed files instead of writing)
"""
import argparse
import glob
import hashlib
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import elf  # noqa: E402
import sigdb  # noqa: E402

ULTRALIB_A = "build/ultralib/K/libgultra_rom/libgultra_rom.a"
LIBRARIES = ("libultra", "libkmc", "n_audio")

HEADERS = {
    "libultra": {
        "library": "libultra",
        "version": "2.0K",
        "variant": "libgultra_rom",
        "source": "decompals ultralib e24c836 (lib/ultralib), TARGET=libgultra_rom VERSION=K",
        "compiler": "KMC GCC 2.7.2 (N64 SDK) + KMC as 2.6",
        "flags": "ultralib makefiles/gcc.mk: -O3 (-O2/-O0 for the files it lists), -G 0 -mgp32 -mfp32 "
                 "-funsigned-char",
        "notes": "every function of the archive; 'linked' marks the members Super Bowling 64 (USA) links, with "
                 "their address there and a SHA-1 of their linked bytes (unmasked)",
    },
    "libkmc": {
        "library": "libkmc",
        "version": "as linked in Super Bowling 64 (USA)",
        "variant": "KMC C runtime, libm, SVID matherr, llmath",
        "source": "src/libkmc/ (reconstructed; llmath is the original hand-written assembly)",
        "compiler": "KMC GCC 2.7.2 (N64 SDK) + KMC as 2.6",
        "flags": "-c -G0 -mips3 -mgp32 -mfp32 -O",
        "notes": "func_8XXXXXXX names are this project's placeholders for KMC internals",
    },
    "n_audio": {
        "library": "n_audio",
        "version": "as linked in Super Bowling 64 (USA)",
        "variant": "n_audio synthesizer calls under their SDK names",
        "source": "this project's clean-room reconstruction (src/1D5D0.c ... src/1DB10.c)",
        "compiler": "KMC GCC 2.7.2 (N64 SDK) + KMC as 2.6",
        "flags": "-c -G0 -mips3 -mgp32 -mfp32 -O2 (the flags that reproduce these bytes)",
        "notes": "only the functions symbol_addrs.txt names n_*; the rest of n_audio has game-style names or is "
                 "not yet identified",
    },
}

MAP_TEXT = re.compile(r"^ \.text\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$")


def map_text(root):
    """{object key: .text VRAM} from the linker map; archive members as 'libgultra_rom.a(x.o)'."""
    out = {}
    with open(os.path.join(root, "build/superbowling.map")) as fp:
        for line in fp:
            m = MAP_TEXT.match(line.rstrip("\n"))
            if m and int(m.group(2), 16):
                out[m.group(3)] = int(m.group(1), 16)
    return out


class Rom:
    """The built ROM, for the linked hashes of the main segment (the gate proves it equals retail)."""

    def __init__(self, root):
        e = elf.Elf(open(os.path.join(root, "build/superbowling.elf"), "rb").read(), "superbowling.elf")
        syms = {s.name: s.value for s in e.symbols}
        self.vram, self.rom = syms["main_VRAM"], syms["main_ROM_START"]
        self.end = syms["main_ROM_END"]
        self.data = open(os.path.join(root, "build/superbowling.z64"), "rb").read()

    def sha1(self, vram, size):
        off = vram - self.vram + self.rom
        assert self.rom <= off and off + size <= self.end
        return hashlib.sha1(self.data[off:off + size]).hexdigest()


def link(funcs, base, rom):
    for f in funcs:
        if base is not None:
            vram = base + f["offset"]
            f["linked"] = {"vram": "0x%08X" % vram, "sha1": rom.sha1(vram, f["size"])}


def build_libultra(root, tmap, rom):
    path = os.path.join(root, ULTRALIB_A)
    funcs = []
    data = open(path, "rb").read()
    for member, body in elf.read_ar(data, path):
        if not member.endswith(".o"):
            continue
        fs = sigdb.signatures_from_object(body, member)
        link(fs, tmap.get("%s(%s)" % (ULTRALIB_A, member)), rom)
        funcs += fs
    return funcs


def build_libkmc(root, tmap, rom):
    funcs = []
    for path in sorted(glob.glob(os.path.join(root, "build/src/libkmc/*.o"))):
        rel = os.path.relpath(path, root)
        fs = sigdb.signatures_from_object(open(path, "rb").read(), os.path.basename(path))
        link(fs, tmap.get(rel), rom)
        funcs += fs
    return funcs


def n_audio_names(root):
    names = {}
    with open(os.path.join(root, "symbol_addrs.txt")) as fp:
        for line in fp:
            m = re.match(r"^(n_\w+)\s*=\s*0x([0-9A-Fa-f]+);.*type:func", line)
            if m:
                names[m.group(1)] = int(m.group(2), 16)
    return names


def build_n_audio(root, tmap, rom):
    wanted = n_audio_names(root)
    funcs = []
    for obj, base in sorted(tmap.items(), key=lambda kv: kv[1]):
        if not obj.startswith("build/src/") or "(" in obj:
            continue
        path = os.path.join(root, obj)
        fs = [f for f in sigdb.signatures_from_object(open(path, "rb").read(), os.path.basename(obj))
              if f["name"] in wanted]
        link(fs, base, rom)
        for f in fs:
            if int(f["linked"]["vram"], 16) != wanted[f["name"]]:
                raise SystemExit("n_audio: %s linked at %s, symbol_addrs.txt says 0x%08X"
                                 % (f["name"], f["linked"]["vram"], wanted[f["name"]]))
        funcs += fs
    missing = set(wanted) - {f["name"] for f in funcs}
    if missing:
        raise SystemExit("n_audio: no object defines " + ", ".join(sorted(missing)))
    return funcs


def build_all(root):
    tmap = map_text(root)
    rom = Rom(root)
    return {
        "libultra": build_libultra(root, tmap, rom),
        "libkmc": build_libkmc(root, tmap, rom),
        "n_audio": build_n_audio(root, tmap, rom),
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", default=os.path.dirname(os.path.dirname(HERE)))
    ap.add_argument("--out", default=None, help="output directory (default <root>/config/signatures)")
    ap.add_argument("--check", action="store_true", help="fail if the committed files differ from a rebuild")
    args = ap.parse_args()
    out = args.out or os.path.join(args.root, "config/signatures")
    libs = build_all(args.root)
    stale = []
    for lib in LIBRARIES:
        path = os.path.join(out, lib + ".json")
        if args.check:
            tmp = path + ".tmp"
            sigdb.save(tmp, HEADERS[lib], libs[lib])
            same = os.path.exists(path) and open(tmp).read() == open(path).read()
            os.unlink(tmp)
            if not same:
                stale.append(path)
            continue
        os.makedirs(out, exist_ok=True)
        sigdb.save(path, HEADERS[lib], libs[lib])
        print("%s: %d functions" % (os.path.relpath(path, args.root), len(libs[lib])))
    if stale:
        print("stale signature database (rerun tools/sigscan/build_db.py): " + ", ".join(stale))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
