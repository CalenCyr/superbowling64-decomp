#!/usr/bin/env python3
"""ROM check for the signature scanner (needs rom.z64 and a `make` build): scans the retail ROM with the committed
databases and holds the result against the build's own record of where every library function is.

  1. the databases equal a rebuild from build/ (build_db.py --check);
  2. every function the game links (placed libultra members, libkmc, n_audio; the databases' 'linked' entries)
     is found at its address, with its name in the matched group, at the VRAM the build gives;
  3. every reported match elsewhere is listed: the build's symbols at that address show whether it is a false
     positive, a library body inside the game's own code, or an ambiguity.

Exit status 1 if a linked function is missing, misplaced or resolved to a wrong name, or if the databases are
stale. `make sigscan-check`.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import elf  # noqa: E402
import sigscan  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))


class Truth:
    """Segments and symbols of the built ELF (the gate proves its ROM equals retail)."""

    def __init__(self, path):
        e = elf.Elf(open(path, "rb").read(), path)
        syms = {}
        self.names = {}
        for s in e.symbols:
            if not s.name or s.type in (elf.STT_SECTION, elf.STT_FILE):
                continue
            syms[s.name] = s.value
            if s.shndx != elf.SHN_ABS and not s.name.startswith(("L8", ".")):
                self.names.setdefault(s.value, set()).add(s.name)
        self.segments = []
        for name, value in syms.items():
            if name.endswith("_ROM_START"):
                seg = name[:-len("_ROM_START")]
                if seg + "_VRAM" in syms and seg + "_ROM_END" in syms:
                    self.segments.append((value, syms[seg + "_ROM_END"], syms[seg + "_VRAM"], seg))
        self.segments.sort()
        self.main = next(s for s in self.segments if s[3] == "main")

    def locate(self, rom):
        """(segment, VRAM) of a ROM offset, or (None, None) outside every segment with code."""
        for start, end, vram, seg in self.segments:
            if start <= rom < end:
                return seg, vram + rom - start
        return None, None

    def main_rom(self, vram):
        start, _, base, _ = self.main
        return vram - base + start


def main():
    rom_path = os.path.join(ROOT, "rom.z64")
    elf_path = os.path.join(ROOT, "build/superbowling.elf")
    for p in (rom_path, elf_path):
        if not os.path.exists(p):
            print("sigscan-check: %s is missing" % os.path.relpath(p, ROOT))
            return 1
    failed = False
    if subprocess.call([sys.executable, os.path.join(HERE, "build_db.py"), "--check", "--root", ROOT]):
        failed = True

    truth = Truth(elf_path)
    db = sigscan.Database(sigscan.default_dbs())
    scan = sigscan.scan_file(rom_path, db)
    at = {}
    for m in scan.matches:
        at.setdefault(m.rom, []).append(m)

    counts = {}
    problems, notes = [], []
    expected_at = {}
    for doc in db.docs:
        lib = doc["library"]
        for s in doc["functions"]:
            if "linked" not in s:
                continue
            vram = int(s["linked"]["vram"], 16)
            rom = truth.main_rom(vram)
            expected_at.setdefault(rom, set()).add(s["name"])
            names = {s["name"]} | set(s["aliases"])
            ms = [m for m in at.get(rom, ()) if names & set(m.group.names())]
            if not ms:
                problems.append("missing   %-8s %-28s 0x%08X" % (lib, s["name"], vram))
                continue
            m = max(ms, key=lambda x: x.group.size)
            label = "%-8s %-28s 0x%08X %4d bytes" % (lib, s["name"], vram, s["size"])
            if m.vram != vram:
                problems.append("vram      %s: scanner says %s" % (label, sigscan.fmt_vram(m)))
                continue
            if not names & set(m.names):
                problems.append("misnamed  %s: resolved to %s by %s" % (label, m.name(), m.resolved_by))
                continue
            if m.inside is not None:
                kind = "nested"
            else:
                kind = m.confidence
            if m.ambiguous:
                kind += "+ambiguous"
                notes.append("ambiguous %s: %s" % (label, m.name()))
            elif m.resolved_by:
                kind += "+resolved"
                notes.append("resolved  %s: one of %s, by %s" % (label, "|".join(m.group.names()), m.resolved_by))
            if m.confidence == "low" or m.inside is not None:
                notes.append("weak      %s: %s%s" % (label, m.confidence, ", inside " + m.inside.name()
                                                     if m.inside else ""))
            counts.setdefault(lib, {}).setdefault(kind, 0)
            counts[lib][kind] += 1

    others = {"false positive": [], "library body in game code": []}
    for m in scan.reported():
        if m.rom in expected_at and expected_at[m.rom] & set(m.group.names()):
            continue
        seg, vram = truth.locate(m.rom)
        there = sorted(truth.names.get(vram, ())) if vram is not None else []
        line = "0x%07X %-10s %-9s %-9s %s  (build: %s%s)" % (
            m.rom, sigscan.fmt_vram(m), m.confidence, ",".join(sorted({s["library"] for s in m.group.sigs})),
            m.name(), "%s " % seg if seg else "", ", ".join(there) if there else "no symbol")
        if there and not any(n in expected_at.get(m.rom, ()) for n in there):
            others["library body in game code"].append(line)
        else:
            others["false positive"].append(line)

    unreported = [m for m in scan.matches if m not in scan.reported()
                  and not (m.rom in expected_at and expected_at[m.rom] & set(m.group.names()))]
    for line in problems:
        print("FAIL " + line)
    for line in notes:
        print("note " + line)
    for kind, lines in others.items():
        for line in lines:
            print("%s: %s" % (kind, line))
    total = 0
    for lib in sorted(counts):
        n = sum(counts[lib].values())
        total += n
        print("%-8s found %3d: %s" % (lib, n, ", ".join("%s %d" % kv for kv in sorted(counts[lib].items()))))
    nobj = len({s["object"] for d in db.docs if d["library"] == "libultra" for s in d["functions"]
                if "linked" in s})
    print("linked libultra members with code: %d" % nobj)
    print("sigscan-check: %d found, %d missing or wrong, %d ambiguous, %d false positives, %d library bodies in "
          "game code" % (total, len(problems), sum(1 for n in notes if n.startswith("ambiguous")),
                         len(others["false positive"]), len(others["library body in game code"])))
    print("not reported (low confidence or inside a longer match), elsewhere: %d low, %d nested; the shortest "
          "signatures (%s) match anywhere such code occurs" % (
              sum(1 for m in unreported if m.inside is None), sum(1 for m in unreported if m.inside is not None),
              ", ".join(sorted({"%d bytes" % m.group.size for m in unreported}, key=lambda t: int(t.split()[0]))[:4])))
    if problems or failed:
        print("sigscan-check: FAILED")
        return 1
    print("sigscan-check: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
