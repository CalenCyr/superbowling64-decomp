# Library reuse and signatures

Super Bowling 64 links three libraries whose code another N64 decompilation is likely to meet as well: libultra
2.0K (`libgultra_rom`), KMC's C runtime (libkmc) and the n_audio synthesizer. This page explains how another
project can reuse this project's pieces, and how to use the signature scanner (`tools/sigscan/`) to name library
functions in a new ROM.

## What can be reused

### libkmc: `src/libkmc/`

KMC's C runtime as the KMC GCC 2.7.2 toolchain links it: `asin`/`acos`, `atan`/`atan2`, `atoi`/`atol`, `memcmp`,
`memmove`/`memset`, `rand`/`srand`, `sqrt`, `strcat`, `strncmp`, the SVID `matherr` hook and its error dispatcher,
the `_ctype` table, and `llmath`, the hand-written long long helpers (`__divdi3`, `__moddi3`, `__udivdi3`,
`__umoddi3`, `__fixdfdi`, `__floatdidf`, two internal division routines and an unreferenced multiply). It is
reconstructed C, compiled with `-c -G0 -mips3 -mgp32 -mfp32 -O` (not `-O2`; see the Makefile), except `llmath`,
which was assembly in the original and stays so. Declarations are in `include/libc.h`.

To reuse it, copy `src/libkmc/` and `include/libc.h` and build them with the same compiler and flags. Expect
differences:

- KMC shipped more than this game links. Only the functions here are reconstructed.
- `strcat` calls `strcpy`; in this game `strcpy` is the game's own routine (unit 4890), so another game must
  supply one.
- KMC internals whose original names are unknown carry invented names (`__atan_cordic`, `__math_error`, `__bcopy`,
  `__bfill`, `__memcpy_backward`, the `llmath` division and multiply helpers; `config/names.txt` marks them
  `invented:`); the lone `nop` at the start of `llmath` keeps its placeholder `func_80056700`.

### libultra: link it from ultralib, placed by splat `lib` subsegments

The game's libultra is not kept as assembly. `lib/ultralib` (decompals' ultralib, a submodule) is built as 2.0K
`libgultra_rom` with the same KMC compiler:

```make
TARGET=libgultra_rom VERSION=K COMPARE=0 COMPILER_DIR=<KMC gcc 2.7.2> MDEBUG_FILES=
```

The resulting archive is placed by splat `lib` subsegments, one per member, in `superbowling.yaml`:

```yaml
lib_path: build/ultralib/K/libgultra_rom
...
      - [0x1E210, lib, libgultra_rom, setintmask]
```

Each subsegment puts that member's `.text` at its retail ROM offset. The same member's `.data`, `.rodata` and
`.bss` get subsegments at their own retail addresses. The archive also goes on the `ld` command line, so the
link pulls members by symbol as the original link did. The gate then proves that the placement and the bytes are
right.

For another game:

1. Find which members it links (see below).
2. Write one `lib` subsegment per section of each member, in link order.
3. Name every member symbol in `symbol_addrs.txt` with `defined:True`. Splat then emits no absolute copy, and asm
   references bind to the archive's definitions.

Data-only members (here `vitbl`, `vimodentsclan1`, `vimodepallan1`, `vimodempallan1`, `libm_vals`) have no code
to scan. Find them by content, or by the addresses the code's relocations point at.

### Commons in `symbol_addrs.txt`

Tentative definitions in libultra, such as `__osPiAccessQueue` and `__osContPifRam`, are commons. The original
linker allocated them among the game's own uninitialised globals, after every `.bss` section, so no member
places them. This project names them in `symbol_addrs.txt` with their retail addresses and sizes. The game's bss
asm then defines their storage there, and the members' references resolve to it. A common that nothing
references keeps no address: here `__osEepromTimer` (`controller.o`) is dropped by `ld`. Another project finds
its commons' addresses the same way: from the `hi16`/`lo16` pairs of the functions that use them. `sigscan.py
--names` prints them.

### Which members a ROM pulls in

- **From a build:** the linker map lists every member that `ld` pulled from the archive, and why.
- **From a ROM alone:**
  1. Run the scanner.
  2. Collect the `objects` field of each match in the `--json` output.
  3. Expect gaps. Members without code don't show up, nor do members whose functions are all short and
     unconfirmed. Members that are body-identical twins (`piacs`/`siacs`, `sprite`/`spriteex`) are ambiguous
     until a caller or data reference decides.
  4. The order of the matches gives the link order, which the `lib` subsegments must follow.

In this ROM the scan finds every function of the 155 linked members that have functions. The 156th member with
`.text`, `parameters.o`, holds no function symbol.

## The signature database

`config/signatures/libultra.json`, `libkmc.json` and `n_audio.json` are generated from this repository's own
build by `make sigdb` (`tools/sigscan/build_db.py`). The gate proves that the objects they come from equal
retail.

- **libultra:** every function in `build/ultralib/K/libgultra_rom/libgultra_rom.a`: 590 functions from the archive's
  425 members, both those the game links and those it doesn't.
- **libkmc:** every function of `build/src/libkmc/*.o`: 29 functions.
- **n_audio:** every function of the game's n_audio units (`src/1B2D0.c` to `src/1E140.c`, listed in
  `build_db.py`): 42 functions. Ten carry SDK names: the eight `n_alSyn*` calls and `__n_allocParam`/`__n_freeParam`
  (bodies identical to libaudio's `__allocParam`/`__freeParam`; the `__n_` prefix is inferred). The other 32 carry
  this project's invented `Synth_*` names (`config/names.txt`): their SDK names are not known, so a match reports
  the code, not the SDK's name for it.

The databases contain no code bytes. Each file starts with a header and then lists one function per line:

| field | meaning |
|---|---|
| header `library`, `version`, `variant`, `source`, `compiler`, `flags`, `notes` | where the objects came from |
| header `format` | `sigscan-1` |
| `name`, `aliases` | the symbol, and other symbols at the same address (weak aliases such as `cosf` for `__cosf`) |
| `object`, `section`, `offset` | the member and its section, and the function's offset in it |
| `size` | bytes; from `st_size`, or for an unsized assembly symbol, up to the next symbol, without trailing zero padding (but keeping a delay slot) |
| `local` | the symbol is static to its object |
| `relocs` | `[offset, kind, target]` for each relocated field, with a 4th element `"local"` when the target is static to the object. Kinds: `j26` (R_MIPS_26, low 26 bits), `hi16`, `lo16`, `gprel16`, `got16`, `call16`, `literal`, `pc16`, `h16` (low 16 bits), `w32`, `rel32`, `gprel32` (the whole word); an unknown type `r<n>` masks the whole word. A target is a symbol name (with `+0x..` for an addend), or `<section>+0x..` for an anonymous place in the object |
| `sha1` | SHA-1 of the function's instruction words, big-endian, with every relocated field zeroed |
| `key` | a 32-bit mix of the first two masked words: an index for finding candidates fast, never evidence on its own |
| `linked` | for functions this game links: `vram` there, and `sha1` of the linked bytes without masks (identifies this exact build) |

Two signatures with the same size, relocated fields and `sha1` are one group: the bytes can't tell them apart.

## The scanner

```sh
python3 tools/sigscan/sigscan.py ROM.z64                 # table: ROM offset, VRAM, size, confidence, library, name
python3 tools/sigscan/sigscan.py ROM.z64 --all           # also low-confidence and nested matches
python3 tools/sigscan/sigscan.py ROM.z64 --json
python3 tools/sigscan/sigscan.py ROM.z64 --names         # splat symbol lines: matches plus the names their relocations give
python3 tools/sigscan/sigscan.py code.bin --base 0x80000400   # raw big-endian code
python3 tools/sigscan/sigscan.py ROM.z64 --db other.json # other or more databases (repeatable)
```

**Input.** `.v64` and `.n64` byte orders are converted. The whole file is scanned at every 4-byte offset; no
segment table is needed. ROM offsets map to VRAM through the header's entrypoint: the boot segment, loaded from
ROM 0x1000. `--boot ROM:VRAM` overrides this for CICs that load elsewhere (6103 and 6106 move the entrypoint).
Past the boot segment (in overlays) that mapping is wrong. There, a function that jumps into its own object's code
(a `j` with an R_MIPS_26 against its own section) gets the VRAM those jumps imply.

**Confidence.**

- `high`: the match is at least 8 instructions long.
- Shorter matches start weaker:
  - `confirmed`: a call edge confirms it. A trusted caller's `jal` lands on it under its expected name, or its
    own `jal` lands on a trusted function under the name its relocation carries.
  - `plausible`: some `jal` in the image targets it.
  - `low`: nothing more is known. Low matches print only with `--all`.
- A match inside a longer high match is "nested" and is hidden as well.
- `exact` marks a match whose unmasked bytes equal the database's linked copy.

**Ambiguity.** A match prints every name in its group. Call edges can single out one name: a caller's relocation
names it ("by callers"), or its own calls land on functions with the names its signature expects ("by
callees"). Otherwise it stays ambiguous, for example `spDraw|spXDraw`: `sprite` and `spriteex` compile to the same
code.

**Checks.**

- `make sigscan-test` needs no ROM. It assembles small fixtures with the system MIPS binutils, then checks
  masking, size recovery, aliases, ambiguity, confidence, VRAM from jumps, byte orders and name propagation.
- `make sigscan-check` scans `rom.z64` and holds every linked library function to its address in the build. It
  fails if the databases are stale or if any function is missing, misplaced or misnamed. It lists ambiguities,
  false positives, and library bodies it finds inside the game's own code. In this ROM, n_audio's `__n_allocParam` and
  `__n_freeParam` have the bodies of libaudio's `__allocParam` and `__freeParam` (which the game also links, from
  ultralib); that is where their names come from. The game's own synthesizer set-up (`src/19F50.c`) holds two more
  n_audio bodies: `Synth_Create` is `Synth_BuildSynth`'s and `Synth_CreateFx` is `Synth_NewFx`'s.

## Limits

- **Other compilers or flags give other bytes.** The signatures describe KMC GCC 2.7.2 output, at the flags
  above. A different optimisation level, a different scheduler or `-mips2` changes the instructions, not only the
  masked fields, so nothing matches.
- **libultra versions.** These are 2.0K `libgultra_rom` signatures. Other releases (2.0D to 2.0L) change some
  functions and not others. The unchanged ones still match, so a scan says little about the version unless the
  changed functions are found. The debug `libgultra_d` and non-ROM `libgultra` differ from `libgultra_rom` too.
- **IDO versus KMC.** Most N64 games link the IDO-built `libultra_rom`, which SGI's compiler produced. Its code
  differs from this KMC build almost everywhere except hand-written assembly (`bcopy`, `bzero`, the `__osGet*`
  and `__osSet*` register accessors, the exception code). Those few match, but they are short, so expect mostly
  `low`, `plausible` or `confirmed` results. For an IDO game, build an IDO database (below).
- **Short functions** (getters, `jr ra; nop`) occur everywhere. Without a call edge they are weak evidence, which
  is what the confidence levels say.
- **Game code.** Game code that copies a library function's body matches it (see above). Names that propagate
  from relocations then point at the game's data, not the library's. `--names` shows such clashes as
  conflicting addresses.
- **Overlays.** In overlays the VRAM is right only for functions with internal jumps. The scanner doesn't read
  any game's overlay table.
- **Data and rodata** are not signed. Jump tables, float constants and data-only members are not found.
- **Compressed code** must be decompressed first, and given to the scanner as a raw binary with `--base`.

## Extending the database

Signatures come from relocatable objects, so any build of a library can be added. Ultralib built for another
`VERSION`, with IDO (`COMPILER=ido`), or as `libgultra`/`libgultra_d` is one example. Another option is a library
reconstructed in another decompilation. For an archive:

```python
import sys; sys.path.insert(0, "tools/sigscan")
import elf, sigdb
funcs = []
data = open("libultra_rom.a", "rb").read()
for member, body in elf.read_ar(data):
    if member.endswith(".o"):
        funcs += sigdb.signatures_from_object(body, member)
sigdb.save("config/signatures/libultra_ido_2.0L.json",
           {"library": "libultra", "version": "2.0L", "variant": "libultra_rom",
            "compiler": "IDO 5.3", "flags": "..."}, funcs)
```

Then pass it with `--db`, or drop it into `config/signatures/`, which the scanner loads by default. Generate only
from objects you built from source, never from vendor SDK archives. Objects must be ELF32 big-endian with REL
relocations, as both GNU as and IDO produce them.
