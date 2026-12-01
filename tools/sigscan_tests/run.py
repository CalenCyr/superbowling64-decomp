#!/usr/bin/env python3
"""Tests for tools/sigscan (no ROM needed): assembles two small objects with the system MIPS binutils, builds
signatures from them (and from an `ar` archive of them), links them, and scans the linked code as a raw binary and
inside a synthetic .z64 (also byte-swapped .v64 and .n64). Checks masking, aliases, size recovery for an unsized
assembly symbol, ambiguity, the confidence of short functions, call-edge confirmation, VRAM from a function's own
jumps outside the boot segment, propagated names, the JSON round trip, and that no database field holds code."""
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from array import array

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "sigscan"))
import elf  # noqa: E402
import sigdb  # noqa: E402
import sigscan  # noqa: E402

CROSS = os.environ.get("CROSS", "mips64-linux-gnu-")
TEXT = 0x80001000

A_S = r"""
    .set noreorder
    .set noat
    .data
    .globl counter
counter: .word 0
    .globl table
table: .word 0, 0
data_a: .word 1
data_b: .word 2

    .text
    .globl tiny_get
    .type tiny_get,@function
tiny_get:
    lui $v0, %hi(counter)
    jr $ra
    lw $v0, %lo(counter)($v0)
    .size tiny_get, .-tiny_get

    .globl big_caller
    .type big_caller,@function
big_caller:
    addiu $sp, $sp, -24
    sw $ra, 20($sp)
    jal tiny_get
    nop
    jal helper
    move $a0, $v0
    lui $t0, %hi(table)
    addiu $t0, $t0, %lo(table)
    sw $v0, 0($t0)
    beqz $v0, 1f
    nop
    j 2f
    nop
1:  lw $ra, 20($sp)
2:  jr $ra
    addiu $sp, $sp, 24
    .size big_caller, .-big_caller
    .weak big_alias
    .set big_alias, big_caller

    .globl twin_a
    .type twin_a,@function
twin_a:
    lui $t1, %hi(data_a)
    lw $t1, %lo(data_a)($t1)
    addiu $t1, $t1, 1
    sll $t1, $t1, 2
    addu $v0, $t1, $a0
    subu $v0, $v0, $a1
    or $v0, $v0, $a2
    jr $ra
    xor $v0, $v0, $a3
    .size twin_a, .-twin_a

    .globl twin_b
    .type twin_b,@function
twin_b:
    lui $t1, %hi(data_b)
    lw $t1, %lo(data_b)($t1)
    addiu $t1, $t1, 1
    sll $t1, $t1, 2
    addu $v0, $t1, $a0
    subu $v0, $v0, $a1
    or $v0, $v0, $a2
    jr $ra
    xor $v0, $v0, $a3
    .size twin_b, .-twin_b

    .globl lonely
    .type lonely,@function
lonely:
    addiu $v0, $a0, 77
    jr $ra
    sll $v0, $v0, 3
    .size lonely, .-lonely
"""

# an assembly-style function: a global OBJECT symbol with no size, followed by alignment padding
B_S = r"""
    .set noreorder
    .set noat
    .text
    .globl helper
helper:
    addiu $v0, $a0, 3
    srl $v0, $v0, 1
    jr $ra
    nop
    .align 4
"""


def run(cmd):
    subprocess.run(cmd, check=True, capture_output=True)


def tools_present():
    return all(shutil.which(CROSS + t) for t in ("as", "ld", "objcopy", "ar"))


def main():
    if not tools_present():
        print("sigscan-test: SKIPPED (%sas/ld/objcopy/ar not found)" % CROSS)
        return 0
    errors = []

    def want(cond, msg):
        if not cond:
            errors.append(msg)

    with tempfile.TemporaryDirectory() as tmp:
        p = lambda n: os.path.join(tmp, n)  # noqa: E731
        open(p("a.s"), "w").write(A_S)
        open(p("b.s"), "w").write(B_S)
        for n in ("a", "b"):
            run([CROSS + "as", "-EB", "-march=vr4300", "-mabi=32", "-G0", "-o", p(n + ".o"), p(n + ".s")])
        long_name = p("a_member_with_a_long_name.o")
        shutil.copy(p("a.o"), long_name)
        run([CROSS + "ar", "rcs", p("lib.a"), long_name, p("b.o")])
        run([CROSS + "ld", "-m", "elf32btsmip", "-Ttext=0x%X" % TEXT, "-e", "big_caller", "-o", p("out.elf"),
             p("a.o"), p("b.o")])
        run([CROSS + "objcopy", "-O", "binary", "-j", ".text", p("out.elf"), p("code.bin")])

        # ---- signatures ------------------------------------------------------------------------------------
        sigs = []
        members = list(elf.read_ar(open(p("lib.a"), "rb").read(), "lib.a"))
        want([m for m, _ in members] == ["a_member_with_a_long_name.o", "b.o"], "ar members: %r" %
             [m for m, _ in members])
        for name, body in members:
            sigs += sigdb.signatures_from_object(body, name)
        by = {s["name"]: s for s in sigs}
        want(sorted(by) == ["big_caller", "helper", "lonely", "tiny_get", "twin_a", "twin_b"], "functions: %r"
             % sorted(by))
        want(by["big_caller"]["aliases"] == ["big_alias"], "alias: %r" % by["big_caller"]["aliases"])
        want(by["helper"]["size"] == 16, "helper size from padding: %d" % by["helper"]["size"])
        kinds = [(r[0], r[1], r[2]) for r in by["big_caller"]["relocs"]]
        want((8, "j26", "tiny_get") in kinds and (16, "j26", "helper") in kinds, "jal relocs: %r" % kinds)
        want((24, "hi16", "table") in kinds and (28, "lo16", "table") in kinds, "hi/lo relocs: %r" % kinds)
        want(any(k == "j26" and t.startswith(".text") for _, k, t in kinds), "own-section jump: %r" % kinds)
        want(by["twin_a"]["sha1"] == by["twin_b"]["sha1"], "twins hash alike")
        want(by["twin_a"]["relocs"][0][2] == "data_a" and by["twin_b"]["relocs"][0][2] == "data_b",
             "twin targets named from local data symbols: %r %r" % (by["twin_a"]["relocs"], by["twin_b"]["relocs"]))

        # the database stores no code: no instruction word of the linked code appears in it
        db_path = p("test.json")
        sigdb.save(db_path, {"library": "testlib", "version": "1"}, sigs)
        text = open(db_path).read()
        code = open(p("code.bin"), "rb").read()
        for k in range(0, len(code), 4):
            w = struct.unpack_from(">I", code, k)[0]
            if w and ("%08x" % w in text.lower() or '"%d"' % w in text or " %d," % w in text):
                errors.append("database holds code word %08X" % w)
        loaded = sigdb.load(db_path)["functions"]
        want([f["offset"] for f in loaded] == [s["offset"] for s in sigs], "offsets survive the round trip")
        want(all(f["library"] == "testlib" for f in loaded), "library on each function")
        json.loads(text)

        db = sigscan.Database([db_path])

        # ---- raw binary --------------------------------------------------------------------------------------
        e = elf.Elf(open(p("out.elf"), "rb").read())
        addr = {s.name: s.value for s in e.symbols if s.name}
        scan = sigscan.scan_file(p("code.bin"), db, base=TEXT)
        got = {m.name(): m for m in scan.matches}
        want("big_caller" in got and got["big_caller"].confidence == "high", "big_caller high")
        want(got.get("big_caller") and got["big_caller"].vram == addr["big_caller"], "big_caller vram")
        for short in ("tiny_get", "helper"):
            m = got.get(short)
            want(m is not None and m.confidence == "confirmed", "%s confirmed by its caller: %s" %
                 (short, m and m.confidence))
        want(got.get("lonely") is not None and got["lonely"].confidence == "low", "lonely stays low")
        want("lonely" not in [m.name() for m in scan.reported()], "low matches are not reported by default")
        twins = [m for m in scan.matches if m.group.names() == ["twin_a", "twin_b"]]
        want(len(twins) == 2 and all(m.ambiguous for m in twins), "twins ambiguous: %r" %
             [(m.name(), m.ambiguous) for m in twins])
        names = scan.propagated_names()
        for n in ("counter", "table", "tiny_get", "helper", "big_caller", "big_alias"):
            want(names.get(n) == {addr[n]}, "propagated %s: %r, want 0x%X" % (n, names.get(n), addr[n]))

        # ---- synthetic .z64: boot segment at 0x1000 -> TEXT, a second copy outside it ---------------------------
        rom = bytearray(0x4000)
        rom[0:4] = b"\x80\x37\x12\x40"
        struct.pack_into(">I", rom, 8, TEXT)
        rom[0x1000:0x1000 + len(code)] = code
        rom[0x3000:0x3000 + len(code)] = code
        z64 = bytes(rom)
        for fmt in ("z64", "v64", "n64"):
            img = z64
            if fmt == "v64":
                a = array("H", z64)
                a.byteswap()
                img = a.tobytes()
            elif fmt == "n64":
                img = struct.pack("<%dI" % (len(z64) // 4), *struct.unpack(">%dI" % (len(z64) // 4), z64))
            path = p("t." + fmt)
            open(path, "wb").write(img)
            scan = sigscan.scan_file(path, db)
            bc = sorted((m.rom, m.vram, m.vram_from) for m in scan.matches if m.name() == "big_caller")
            off = addr["big_caller"] - TEXT
            want(bc == [(0x1000 + off, addr["big_caller"], "boot"), (0x3000 + off, addr["big_caller"], "jumps")],
                 "%s: big_caller copies %r" % (fmt, bc))

        # the command line runs and prints a table
        out = subprocess.run([sys.executable, os.path.join(os.path.dirname(HERE), "sigscan", "sigscan.py"),
                              p("code.bin"), "--base", "0x%X" % TEXT, "--db", db_path], capture_output=True,
                             text=True)
        want(out.returncode == 0 and "big_caller" in out.stdout, "cli: %s %s" % (out.stdout, out.stderr))

    for e in errors:
        print("FAIL: " + e)
    print("sigscan-test: %s" % ("%d failure(s)" % len(errors) if errors else "OK"))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
