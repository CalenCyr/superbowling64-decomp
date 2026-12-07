# Native port design

This is a design for building Super Bowling 64 as a native program for Windows, Linux and macOS from the
reconstructed source in `src/`. It describes how the game touches the N64's hardware and SDK today, and how a
port should replace each of those interfaces with native APIs at the source level. Stages 1 to 6, the 2D part
of stage 7 and the opt-in settings are implemented in `port/` (see the staged plan and "Settings"); the matching
build is not affected by them.

Licences: the project's own work, the port's platform layer and packaging included, is under CC0 1.0 (`LICENSE`);
the reconstructed game code is not. `NOTICE` gives the exact scope and the third-party parts ("Decisions").

Two kinds of statement appear below:

- **Measured** statements describe the source as it stands, with counts. The call counts come from the
  `R_MIPS_26` relocations of the game's objects in `build/` (C units and the functions still in assembly, without
  libultra and libkmc). The other counts come from greps of `src/` and `include/`. Run `make` first to reproduce them.
- **Recommended** statements are design decisions for the port. They are proposals, not facts about the game.

## Ground rules

- **No ROM data ships with the port.** At startup the port reads the user's own `rom.z64` (SHA-1
  `56937a9e9536af55ebed06480413265848c4a04a`) or `rom.jp.z64` (the JP ROM, SHA-1
  `faa5ffdffec1fa56125130becb6e150032c6923e`: "Versions"), or the tree that `tools/assets.py extract` derives from
  it. It never ships converted copies of that data.
- **Clean room.** The port does not use Nintendo SDK or other proprietary source, headers, samples or microcode
  implementations, either as a source or as a model. The native renderer and the native audio command
  implementation take their semantics from two sources only: what the game's own code sends, and public
  documentation of the command formats, which the encodings in ultralib's `gbi.h` (already this project's
  dependency) and the project's own `include/n_libaudio.h` express. Copyright notices in files the port reuses are kept.
- **No emulation layer.** The port does not run MIPS code, the RSP or the RDP, and it does not model the N64's
  memory map. It compiles the game's C for the host and replaces the SDK's hardware interfaces with a hardware
  abstraction layer (HAL) shaped by the game's concepts.

## Prerequisite: every function in C

**Measured.** One game function is still `INCLUDE_ASM`: `GA_RunPlayer` (`src/gacode/3E350.c`), whose complete
`#ifdef NON_MATCHING` draft differs from retail in one register (3 instructions) and agrees with it on 963 random
cases of `make equiv`. libkmc's `llmath.c` is original assembly; it contains the 64-bit division helpers
(`__udivdi3`, called at 4 sites), which the host compiler provides anyway.

**Recommended.** The port builds with `NON_MATCHING` defined, so it compiles `GA_RunPlayer`'s draft. Its only
difference is register allocation, which doesn't change what the function does.

## How the game touches the hardware (measured)

### libultra calls by family

| family | call sites | distinct | functions (sites) | where |
|---|---|---|---|---|
| message queues | 76 | 4 | `osRecvMesg` 33, `osSendMesg` 26, `osCreateMesgQueue` 13, `osSetEventMesg` 4 | everywhere; `1060` alone has 80 OS call sites |
| threads | 11 | 3 | `osCreateThread` 5, `osStartThread` 5, `osSetThreadPri` 1 | `1060`, `2DF0`, `1ADA0` |
| interrupts | 2 | 1 | `osSetIntMask` 2 (one critical section) | `1D5D0` |
| VI | 10 | 7 | `osViSetMode` 3, `osViSetSpecialFeatures` 2, `osViSwapBuffer`, `osViSetEvent`, `osViGetCurrent/NextFramebuffer`, `osCreateViManager` | `1060` |
| address translation | 21 | 1 | `osVirtualToPhysical` 21 | display lists and tasks |
| caches | 22 | 4 | `osInvalDCache` 11, `osInvalICache` 7, `osWritebackDCacheAll` 3, `osWritebackDCache` 1 | loaders, overlay loader |
| RSP tasks | 8 | 4 | `osSpTaskLoad` 3, `osSpTaskStartGo` 3, `osSpTaskYield`, `osSpTaskYielded` | `1060` (scheduler), `1A7A0` |
| scheduler client | 2 | 2 | `osScAddClient`, `osScGetCmdQ` | `1A7A0` (the default audio task path) |
| AI | 4 | 4 | `osAiSetFrequency`, `osAiSetNextBuffer`, `osAiGetLength`, `osAiGetStatus` | audio |
| PI / ROM | 15 | 6 | `osEPiStartDma` 5, `__osEPiRawReadIo` 4, `__osEPiRawWriteIo` 2, `osCartRomInit` 2, `osEPiLinkHandle`, `osCreatePiManager` | `3AD0`, `4DC0`, `1A7A0`, `4890`, `47E0` |
| controllers | 7 | 6 | `osContInit`, `osContStartQuery`, `osContGetQuery`, `osContStartReadData` 2, `osContGetReadData`, `osContSetCh` | `2DF0` |
| Controller Pak | 10 | 10 | `osPfsInitPak`, `osPfsFindFile`, `osPfsAllocateFile`, `osPfsReadWriteFile`, `osPfsDeleteFile`, `osPfsFileState`, `osPfsNumFiles`, `osPfsFreeBlocks`, `osPfsIsPlug`, `osPfsRepairId` | `2DF0` |
| Rumble Pak | 3 | 1 | `osMotorInit` 3 (plus the `osMotorStart`/`osMotorStop` macros) | `2DF0` |
| EEPROM / SRAM | 0 | 0 | none (`Sram_GetHandle` sets up a handle that has no caller) | `47E0` |
| time and misc | 10 | 3 | `osGetTime` 7 (profiling only), `osAfterPreNMI` 2, `osGetMemSize` | `1060`, `12C70` |
| gu math | 69 | 20 | `guRandom` 22, `guMtxCatF` 9, `guMtxF2L` 6, `guTranslateF` 4, `guScaleF`/`guRotateRPYF`/`guMtxXFMF`/`guMtxIdentF`/`guMtxIdent` 3 each, `guPerspective`, `guOrtho`, `guLookAt(Reflect)`, `guPosition(F)`, ... | scenes, cameras, objects |
| libm and C | 128 | 7 | `sprintf` 35, `sqrtf` 32, `sinf` 30, `cosf` 24, `coss`/`sins` 4, `atan` 3 (plus single calls of `strlen`, `rand`, `memcpy`, `bzero`) | throughout |
| `al*` (game's audio code) | 40 | 6 | `alHeapDBAlloc` 29, `alLink` 5, `alUnlink` 3, `alHeapInit`, `alFxParam`, `alCopy` | `19F50`-`1E140` |
| `n_alSyn*` | 12 | 8 | the sequencer's calls into the synthesizer | `166B0` |

The `al*` and `n_alSyn*` functions are the project's own clean-room synthesizer (`src/19F50.c` to
`src/1E140.c`), not libultra, and they compile natively unchanged. Only the hardware calls beneath them need
replacing.

### Graphics commands

| what | count |
|---|---|
| GBI macro sites in game C | 290, 49 distinct macros |
| most used | `gDPSetCycleType` 27, `gDPPipeSync` 24, `gDPSetRenderMode` 22, `gDPSetAlphaCompare` 18, `gDPSetTextureLUT` 16, `gDPSetPrimColor` 15, `gSPScisTextureRectangle` 13, `gSPTextureRectangle` 10, `gDPSetCombineLERP` 9 |
| geometry | `gSPVertex` 7, `gSPMatrix` 7, `gSP1Triangle`/`gSP2Triangles` 3, `gSPLine3D`/`gSPLineW3D` 6, `gSPModifyVertex` 1, lights, fog, viewport |
| microcode switches | `gSPLoadUcodeL` 7, among `gspF3DEX2_Rej_fifo`, `gspF3DEX2_fifo` and `gspL3DEX2_fifo` (all F3DEX2 2.08) |
| display lists stored as data | the `KNSTATICSYS` file (256 bytes, 8 objects, 1 absolute pointer), and every model mesh: `Obj_ConvertModel` rewrites 8-byte model commands (end, 1 and 2 triangles, vertex ST) into `Gfx` in place |
| render state from asset data | materials (`fileRefB_t`) carry `gDPSetCombineLERP` arguments, prim and env colours, texture format, wrap and scroll |
| CPU access to framebuffers | `Dbg_ScreenShot` only (development); the depth buffer and the three framebuffers are fixed RAM (`include/boot.h`) |

### Audio commands

**Measured.** The synthesizer builds an RSP audio command list from 15 command macros: `n_aADPCMdec`,
`n_aResample`, `n_aResampleOut`, `n_aEnvMixer`, `n_aPoleFilter`, `n_aLoadBuffer`, `n_aSaveBuffer`, `aMix`,
`aClearBuffer`, `aSetVolume`, `aDMEMMove`, `aLoadADPCM`, `aSetLoop`, `aSaveFrame` and `aInterleaveFrame`; the
ADPCM book and loop state are passed as physical addresses (`K0_TO_PHYS`). All of them are defined in
`include/n_libaudio.h`. The audio thread hands each list to `audio_taskFuncs->runTask` (`audioTaskFuncs_t` = init, waitFrame, runTask). The game
installs its own table (`sound_taskFuncs`, `src/12C70.c`), which sends the task through the main thread's
scheduler. Output is 22050 Hz with 32 voices, and frames are sized in multiples of `AUDIO_FRAME_SAMPLES` (184)
against the AI queue (`Snd_NextFrameSize`).

### Memory, pointers and data

| item | measurement |
|---|---|
| fixed RAM addresses | `RAM_END` 0x80400000, `HEAP_START` 0x80150000, `SCHED_FRAMEBUFFER( i )`, `HEAP_END`, `scene_depthBuffer` 0x80000400 (`include/boot.h`); `main` clears RAM from `knstatic_VRAM` to `RAM_END` with `memset` |
| other numeric addresses in C | none: `make shift-test` reports `SHIFT OK`, so every other reference is a symbol |
| ROM addresses | linker symbols `*_ROM_START`/`*_ROM_END` (10 uses); file table entries hold ROM start and end; wave tables hold ROM sample addresses (`Snd_RelocateWaveBank` adds `romBase` unless the top byte is 0xFF) |
| overlays | 7 overlays at one address; 247 overlay functions; no duplicate global symbol names across all game objects; `Game_Thread` calls the overlay's entry at the slot address |
| pointers stored over file data | `FILE_RELOC` (13 sites, `Cache_GetFile`) turns 32-bit offsets into pointers in place; `Snd_RelocateTable` (7 calls) does the same for sequences and wave banks; 14 pointer fields in `include/filecache.h`, 45 in `include/structs.h` and 34 in `include/n_libaudio.h` |
| pointer-to-integer casts | 32 casts of a pointer to `u32`/`s32` in game C (for example `s32 base = (s32)data` in `Snd_RelocateTable`) |
| `Gfx` words holding addresses | every `gSPVertex`, `gSPMatrix`, `gSPDisplayList`, `gDPSetTextureImage`, `gDPSetColorImage`/`DepthImage` puts a 32-bit address into `w1` |
| big-endian data | all assets: `IDX     SYS` (3 words per file), images (header words, RGBA5551 palettes), meshes (`Vtx` loaded as is), materials, animations and camera paths (`f32`), sequences and wave banks (word tables, ADPCM books), `BFX     SYS`, and `BW64FAT` |
| endian-safe reads | byte-wise assembly such as `Obj_ConvertModel`'s `( cmd[2] << 24 ) + ...` |
| integer model | `s32`/`u32` are `int` (`include/common.h`); `long` appears 5 times; no bitfields in headers |
| floating point | 250 `f32` declarations or uses, 8 `f64`; `-mfp32` single precision; fixed-point `Mtx` through `guMtxF2L` (6) |
| original quirks kept in the source | 11 `R36` notes (for example the Controller Pak probe of port 1 into port 2's `OSPfs`) |

### Timing

| item | measurement |
|---|---|
| retrace | VI at 60 Hz (NTSC; an MPAL mode is set when `osTvType` asks) |
| game frame | the scheduler shows a new framebuffer at most every second retrace: up to 30 frames a second |
| game logic | counted in frames (for example, the title starts a demo after 450 frames); `Game_Thread` runs one `XX_Frame` per drawn frame |
| audio | the audio thread is woken every other retrace; frame sizes adapt to `osAiGetLength` |
| input | `Cont_Thread` reads the pads each retrace |
| clocks | `osGetTime` only measures CPU, RSP and RDP time for the debug scenes |

## Architecture of the port (recommended)

```
src/ (game C, unchanged where possible)
  |  calls through a port header set: include/port/*.h, selected by -DTARGET_NATIVE
  v
HAL: hal_os (threads, queues), hal_gfx (renderer), hal_audio, hal_input, hal_save, hal_rom
  v
platform backend: SDL3 (window, input, rumble, audio device), OpenGL 3.3 / Vulkan / Metal through one renderer
interface, host filesystem
```

`TARGET_NATIVE` excludes N64-only code: `INCLUDE_ASM`, libultra's archive, the `rspboot` and F3DEX2 binaries,
the PI host link (`src/4890.c`) and the boot code in `asm/`. The HAL declares the game-facing subset of the libultra
names it replaces (`OSMesgQueue`, `OSContPad`, `osRecvMesg`, ...), using the same names so that call sites stay
untouched where the semantics carry over. It declares only what the measured tables above use.

### Threads and the scheduler

**Recommended: a cooperative single OS thread.** Each libultra thread (`Boot_Thread`, `Main_Thread`, `Cont_Thread`,
`Game_Thread`, `Audio_Thread`) becomes a coroutine (fibers on Windows, `ucontext` or a small assembly switch
elsewhere). `osRecvMesg` with `OS_MESG_BLOCK` yields while its queue is empty. `osSendMesg` wakes the waiting thread, and the
highest-priority ready coroutine runs next. This keeps libultra's run-to-block, priority-ordered behaviour, which
the game relies on: it has one `osSetIntMask` critical section and no locks. Native preemptive threads would
introduce data races that the original never had.

Hardware events become HAL posts into the queues registered with `osSetEventMesg` and `osViSetEvent`:

- the platform's frame timer posts the retrace message at 60 Hz;
- the renderer posts "RSP done" and "RDP done" when it has drawn a list;
- the audio backend posts "audio task done".

`Main_Thread` remains the scheduler. `osSpTaskLoad`/`osSpTaskStartGo` with a graphics task call
`hal_gfx_run( list )`, and with an audio task call `hal_audio_run( list )`. Both run synchronously, so the
yield path (`osSpTaskYield`) becomes a no-op that reports "not yielded". A later cleanup can replace the coroutine
layer with an explicit host frame loop, one game frame per two retraces, once the port is stable.

### Overlays

**Recommended: link everything.** All seven overlays and main go into one executable, since the symbol names
are already unique. `Game_Thread`'s load step (finding the file in `BW64FAT`, DMA into the slot, invalidating the
caches and calling the slot address) becomes a table `{ init, frame }` indexed by `SCENE_*`.

One behaviour must be kept: on the N64, loading an overlay **restores its `.data` and clears its `.bss`** each
time its scene starts. The port places each overlay's data and bss in named sections (or one object library per
overlay with linker-provided bounds). At startup it snapshots each overlay's initial `.data` image, and on each
scene change it copies the snapshot back and zeroes the overlay's bss, as `Game_Thread`'s load
does today.

### Memory

- **The heap:** `HEAP_START`..`HEAP_END` becomes a host allocation of the same size (about 2.3 MB at retail
  addresses; doubling it is cheap and absorbs the growth of 64-bit structs). `Mem_*` (`src/51F0.c`) keeps its
  first-fit allocator over that arena.
- **The framebuffers and the depth buffer** become renderer targets. `sched_framebuffers[i]` hold opaque handles,
  and `Dbg_ScreenShot` reads back through `hal_gfx_read_pixels`.
- **The boot `memset`** from `knstatic_VRAM` to `RAM_END` becomes zeroing of the static regions that it covered
  (the file table, `KNSTATICSYS`, the RDP FIFO, the overlay sections). The host already zeroes bss.
- **`osVirtualToPhysical` (21 sites), the cache calls (22) and `K0_TO_PHYS`** become identity or no-ops. The
  renderer and the audio code take host pointers directly.

### File I/O and the ROM

**Recommended:** `hal_rom` opens the user's ROM, checks its SHA-1 and maps it read-only. PI DMA (`osEPiStartDma`,
5 sites) becomes a `memcpy` from that image, given the ROM offset the game already computes. `FAT_ReadFile`,
`Str_ReadFile`, `LZ_Decompress` and the audio sample DMA (`src/1A7A0.c`) then work unchanged. As an option, the
port reads the extracted tree (`assets_ext/`, `manifest.json`) from `tools/assets.py`, so that edited assets load
without a repacked ROM. Two sources change role:

- The overlay files are no longer read: the overlays are linked code. `KNSTATICSYS` (a viewport and two display
  lists) is still read from the ROM and converted at load into native objects (`Port_ConvertStaticFile`); a C data
  unit of `gsSP*`/`gsDP*` initialisers would put the file's content in the repository, which the ground rules forbid.
- The development host link (`src/4890.c`, PI registers at `0x11000000`, `__osEPiRaw*`) becomes file access in a
  `host/` directory, behind `cache_hostMode`, or is left out.

### Data loading: endianness and pointer width

This is the largest piece of work, and the reason for a 64-bit design.

- **Recommended: explicit load-time conversion at the existing relocation points.** All in-place relocation
  already happens in a few places: `Cache_GetFile` (one case per `FILE_TYPE*`), `Snd_RelocateWaveBank`,
  `Snd_RelocateTable` (sequences, SE tables) and `Sound_Init`'s bank tables. In the port, each of those reads
  the big-endian disk layout (`u32` offsets) and builds a runtime struct with native pointers. The disk layout is
  declared as a separate `*_disk_t` with fixed-width fields and offset comments, and the runtime struct as the
  type the game already uses. The game code past those functions keeps using the runtime types.
- **Byte swapping** happens in the same converters: header words, `Vtx` fields, `f32` animation and camera data,
  palettes, sequence word tables, ADPCM books. Streams that are read byte by byte (sequence byte code, LZSS, CI4/CI8
  pixels) stay as they are.
- **`Gfx` on 64-bit:** the port's `Gfx` is `{ u32 w0; uintptr_t w1; }`, so that addresses fit. `Obj_ConvertModel`
  can no longer convert 8-byte model commands in place, so the mesh converter writes the list into the mesh's
  block instead (`Hal_ConvertModelCmds`, the same four commands); the game's function is compiled but not called.
- **The 32 pointer-to-integer casts** become `uintptr_t` (or go away once the converters produce pointers).
- **Alternative, for an early bring-up only:** a 32-bit build (`-m32` on Linux, Win32 on Windows) avoids the
  pointer-width work and allows the in-place relocation. macOS has no 32-bit target, so this cannot be the end
  state.

### Rendering

The game emits F3DEX2 display lists through ultralib's `gbi.h` macros: 290 sites and 49 distinct macros, plus lists
held as data (models, `KNSTATICSYS`) and combiner state read from materials. There are two ways to replace the RSP
and RDP:

| | A. native renderer for the game's GBI commands | B. replace the drawing calls |
|---|---|---|
| what changes | a renderer that walks the `Gfx` lists and turns each command into native draw state and draw calls | `Scene_Draw`, `Draw_*`, `Txt_*`, `Menu_*`, `Score_*` and model loading call `R_*` HAL functions directly; meshes become native vertex buffers at load |
| game code touched | none outside `Obj_ConvertModel` and the `Gfx` type | every one of the 290 sites, the model converter, and the material path |
| covers data lists | yes | only after models and `KNSTATICSYS` are converted to native meshes and state |
| first frame | early: all scenes draw at once | late: one subsystem at a time |
| risk | creeping into RDP emulation (TMEM images, per-pixel blender) | divergence in the many hand-tuned 2D draw paths |
| end-state readability | the game's lists remain the interface | idiomatic native drawing |

**Recommended: A first, with a strict boundary, then B where it pays.** The renderer supports exactly the
command set the game sends (the 49 macros plus the 4 model commands; anything else is a hard error during
development). It translates them as follows:

- vertices and matrices go to a native vertex buffer and transform, with the 32-vertex cache that `gSPVertex`
  indexes;
- `gDPSetCombineLERP` and `gDPSetRenderMode` go to generated shaders and native blend and depth state;
- `gDPSetTextureImage` plus the `LoadBlock`/`LoadTextureBlock`/`SetTile` group go to a texture cache keyed by
  source pointer, format and size, decoded on the CPU from CI4, CI8, I4, I8 and RGBA16 with the TLUT;
- rectangles (`gSPTextureRectangle`, `gSPScisTextureRectangle`, `gDPFillRectangle`) go to screen-space quads;
- `gSPLoadUcodeL` goes to a mode flag (triangles, or lines for `L3DEX2`), and the line commands go to native lines.

The renderer models no TMEM byte image, no DMEM, no RDP FIFO, no cycle timing and no coverage or dither
behaviour beyond what the measured render modes visibly need. Its command semantics are written from the game's
use and from the public command formats that `gbi.h` encodes, not from any microcode. After that, the 2D paths
(`Draw_*`, `Txt_*`), which build their lists in code and split images into texture-memory strips
(`Draw_CiImage`), are good candidates for B: each becomes one textured quad. Stage 7 does this for images and
glyphs.

Resolution: the game draws to 320x240. The renderer scales the native target (the `resolution` setting). 2D
coordinates are in screen pixels (10.2 fixed point in rectangles); a wider screen (the `aspect` setting) keeps them
in a centred 4:3 area and widens only the 3D views, the fades and the clears (below "Settings").

### Audio

**Recommended: run the game's sequencer and synthesizer natively, and replace only the RSP stage.** The
sequencer (`Snd_*`, `src/166B0.c`) and the synthesizer (`Synth_*`, `n_alSyn*`, `al*`) are game C and compile
as they are. They produce a list of the 15 commands above for each audio frame. The port replaces the RSP step in one of two ways:

- **Execute the list** in `hal_audio_run`: a native implementation of the 15 commands over a working buffer
  addressed by the commands' offsets (ADPCM decode with the bank's book and loop state, resampling, envelope mix
  with the volume ramps, the pole filter, buffer moves, interleave). The result is a stereo 16-bit frame that
  goes to the audio device. This needs no change in the synthesizer.
- **Or redefine the command macros** of `include/n_libaudio.h` under `TARGET_NATIVE` so that each one calls its
  native DSP function at once instead of appending to a list. That removes the list altogether and is the
  cleaner end state.

Either way, the semantics come from how `src/19F50.c`-`src/1E140.c` use each command (buffer sizes, state
pointers, the `A_INIT`/`A_CONTINUE`/`A_LOOP` flags) and from the public command layout in `include/n_libaudio.h`.
`osAiSetFrequency` becomes the device rate (22050 Hz, or host resampling), `osAiSetNextBuffer` queues a frame,
and `osAiGetLength` returns the queued sample count, so `Snd_NextFrameSize` keeps the queue steady with the
host device instead of the AI. Sample DMA from `bgmwbk`/`sewbk` reads the mapped ROM. Stage 5 implements the
second way (below).

### Input and rumble

**Recommended** (implemented in stage 4): `hal_input` fills the game's `OSContPad` (buttons, `stick_x`, `stick_y`)
for the ports the game reads (`NUM_PLAYERS`, two) from SDL gamepads or the keyboard, and reports a port without
a device as empty. It maps N64 buttons to configurable bindings and scales the stick to the N64's range of about ±80, since
`Cont_ReadPads` applies its own dead zone. `osContInit` and the query calls report the connected pads. The Rumble
Pak (`osMotorInit`, start and stop) maps to SDL rumble; the pulse pattern that `cont_rumble` produces is kept as
it is. No PIF or SI protocol is modelled: the calls fill the game-facing structures directly.

### Saves

**Measured:** the game saves one 0x100-byte `saveData_t`, with its own checksum, in a Controller Pak note of game code
`NBWE`. It has no EEPROM or SRAM saves. All Pak access goes through `Cont_Thread`'s request queue
(`contRequest_t`: find, allocate, read, write, delete, count notes and free space, open, repair, probe rumble).

**Recommended** (implemented in stage 6): implement the request handler's Pak operations over a file, one note per
port, for example `saves/NBWE-port1.bin`, holding the 0x100 bytes in their big-endian on-cartridge layout so that
`Save_Checksum` and the loaders work as they are. `osPfsNumFiles`/`osPfsFreeBlocks` report one note and plenty of
free space. `OP_PakScreen`, which lists the notes of a pak, shows only the game's own note. A full Controller Pak
image format is not needed.

### Build

**Recommended:** a CMake project (`port/CMakeLists.txt`) that compiles `src/*.c`, `src/<overlay>/*.c` and the
HAL with the host compiler, with `-DTARGET_NATIVE -DNON_MATCHING`. The settings:

- `-fno-strict-aliasing` and `-fwrapv`, since the original was compiled by gcc 2.7.2 without type-based alias
  analysis, and signed overflow wraps on MIPS;
- `-ffp-contract=off`, so that no FMA changes `f32` results;
- `-funsigned-char` must not be given: plain `char` is signed, as on the N64;
- sanitizers (ASan, UBSan) in debug builds;
- warnings for pointer truncation (`-Wpointer-to-int-cast`, `/W4` on MSVC).

Linked from the project's sources: libkmc's C (`src/libkmc/*.c`, the project's reconstruction), so that `atan`
(CORDIC), `sqrt`, `rand` and `asin`/`acos` give the original's results; and the `gu*` and `sinf`/`cosf`
functions the game calls, either compiled from ultralib's sources (a decision for the maintainers, recorded with
the port) or written natively and checked against values captured from the matching build. `guRandom` (22
sites) decides gameplay randomness, so its sequence must be reproduced exactly. The matching `Makefile` and the
gate are untouched. The port is a second consumer of the same `src/`, and any `#ifdef TARGET_NATIVE` in game code must
leave the matching build's bytes unchanged (`make gate`).

## Decisions (user rulings)

- **64-bit from the start.** No 32-bit bring-up: the disk-to-runtime converters at the relocation points are
  written in stage 2, before the first frame.
- **gu math from ultralib.** The port compiles decompals' ultralib `gu` sources (the matching build's libultra,
  the submodule `lib/ultralib`) for the host, so matrices, `sinf`/`cosf` and `guRandom` give the N64's results.
  ultralib has no licence file, and its gu files keep their own notices (Silicon Graphics, 1994 and 1995); `NOTICE`
  and every package's `THIRD-PARTY-NOTICES.txt` credit ultralib with its URL and pinned commit and state those facts.
  Keeping this code in the port is accepted (user ruling); if it ever has to go, native implementations can replace
  it, checked against values from the matching build (`guRandom` included).
- **SDL3 from the system.** CMake finds SDL3 through pkg-config on Linux (Fedora: `SDL3-devel`, plus
  `mesa-libGL-devel`), and through SDL3's CMake package elsewhere (MSYS2's or Fedora's mingw64 `SDL3`, Homebrew's
  `sdl3`), with CMake's OpenGL module (`opengl32`, the OpenGL framework);
  nothing is vendored. The packages carry the SDL3 they were built against (Homebrew's in the `.app`, MSYS2's DLL,
  and in the Linux AppImage one built in CI from a pinned SDL release), never a copy in this repository.
- **In this repository.** The port lives in `port/` and builds the shared `src/` and `include/`; `make gate` keeps
  checking that no `TARGET_NATIVE` change moves a byte of the matching build.
- **Data converted once, at load.** Images and other files are converted to native byte order and pointers when
  the file cache (or the game's other load sites) loads them; the drawing code reads native data unchanged.
- **libaudio clean-room.** The port's libaudio utilities (heap, links, copy, reverb) are written from the ROM's
  assembly and the game's needs, like n_audio; ultralib's audio sources are not compiled or used as a model.
- **clang for the sanitizer build.** The Debug build (ASan, UBSan) is documented with clang; gcc builds Release.
- **Retrace pacing.** A graphics task is drawn when the scheduler starts it and completes at the next 60 Hz retrace,
  so the game runs at most 30 frames a second by the port's own timer; vsync only paces the window's buffer swaps,
  never the game.
- **UBSan's function-type check is off** (`-fno-sanitize=function`): the object classes call handlers through
  `void (*)( void * )`, as the original does; the source is not retyped.
- **The Controller Pak prompt's overrun gets its own storage.** Under `TARGET_NATIVE` the four `save_choice*` arrays
  have a third entry (`SAVE_CHOICE_SLOTS`), so the original's write past them (R36) can't reach host memory.
- **The results screen's ranking overrun is guarded.** Under `TARGET_NATIVE`, `RS_RankHighest` uses its stray fifth
  entry (R36) only inside the caller's four entries and with a score between `low` and `high` (`RS_IN_TALLY`).
- **Fog is perspective-correct** (user ruling): the fog factor is the N64's `z / w * fm + fo`, evaluated at each
  pixel and clamped there, not at the vertices and interpolated over the screen, so a triangle the near plane
  clips fogs by its pixels' own depth.
- **N64-style texture filtering is kept:** three-texel bilinear, as the RDP filters, not GL's four-texel bilinear.
- **`SB64_SCENE` is kept:** a port-only way to start the development scenes the retail game never reaches.
- **`hud_anchor = view` is kept** as an option (default `center`): each split-screen view's HUD moves with its
  widened view. Anchoring HUD elements to the screen edges is not offered: the panels are built from images that
  straddle their view's middle.
- **Enhancements are opt-in settings.** Each one (resolution, fullscreen, multisampling, skipping the logos, pause
  on focus loss, fast forward, a wide screen, frame interpolation) is a `settings.cfg` option or a key; without the
  file the port keeps the original look and behaviour.
- **Widescreen is opt-in** (`aspect`); the original 4:3 stays the default.
- **60 frames a second by interpolation is opt-in** (`frame_interpolation`); the original 30 stays the default, and
  the game's logic stays at 30 frames a second either way.
- **Frame interpolation is one setting,** `frame_interpolation = 0 | 1 | display` (default 0): `1` draws one in-between
  frame for 60 fps, `display` draws them at the display's refresh. There is no separate `frame_rate` key.
- **Windows, macOS and Linux from one CMake project** ("Platforms" below). The libultra threads are `ucontext`
  coroutines on Linux and macOS and fibers on Windows; each overlay's `.data`/`.bss` bounds come from the object
  format (ELF `__start_`/`__stop_`, PE grouped sections with markers, Mach-O `section$start$`/`section$end$`); the
  ROM segments' bounds are constants under `TARGET_NATIVE`, since PE and Mach-O images can't address absolute
  symbols. Sanitizers are on by default in Debug only on Linux.
- **A portable data folder.** `settings.cfg`, `input.cfg`, `saves/` and `screenshots/` go in the game's own folder,
  the executable's directory (for a macOS `.app` bundle, the folder that holds the `.app`), when a file can be
  created and removed there and it isn't a shared applications folder (on macOS `/Applications/` or
  `~/Applications/`, where the files would lie loose among other apps; an administrator can write to
  `/Applications`); otherwise in the per-user folder: `~/.local/share/sb64/` on Linux, SDL's preference
  directory on Windows (`%APPDATA%\sb64\`) and macOS (`~/Library/Application Support/sb64/`). For a Linux AppImage
  the game's folder is the one holding the `.AppImage` file (`$APPIMAGE`; the image itself is mounted read-only, or
  extracted to a temporary folder, at `$APPDIR`), so the portable rule and the ROM lookup beside the game apply to
  that folder. This holds on every platform, Linux included; `SB64_SETTINGS`, `SB64_INPUT` and `SB64_SAVES` still win. The port prints the folder it
  chose at startup (`sb64: data folder <path> (portable)`, `(per-user, game folder not writable)` or `(per-user, game folder is an
  Applications folder)`) and never
  copies files between the two.
- **Platform defaults kept as built:** the libultra threads stay `ucontext` coroutines on macOS (deprecated there,
  working on arm64 and x86_64; an assembly switch only if a macOS release breaks it); sanitizers stay on by default in
  Debug only on Linux; Windows builds need clang (the overlay bss markers use `#pragma clang section`).
- **A packaged build logs to `sb64.log`** (user ruling, all platforms). With `-DSB64_PACKAGE=ON` every message the
  port prints (the data folder line, `wrote ... with the defaults`, errors, and `SB64_TRACE`'s log) goes to
  `sb64.log` in the data folder as well as to stderr, truncated at each start and flushed after each message
  (`hal_log.c`), with SDL's own log; its first line names the commit built ("Releases"). A Windows GUI program, a
  macOS `.app` and a game started from a Linux file manager have no terminal. Every fatal error (`hal_fatal`: the ROM, SDL, GL; `hal_panic`: an internal error, which
  aborts) is also shown in a message box that names the log, unless `SB64_HIDDEN` is set. Builds without
  `SB64_PACKAGE` write no log.
- **The Windows package hides the console** (user ruling). A packaged Windows build is a GUI-subsystem program
  (`-mwindows`; `main` stays the entry point, as mingw-w64's startup calls it for both subsystems), so no console
  window opens with the game. Started from a terminal (`cmd`, PowerShell) with no standard error of its own, it
  attaches to that console (`AttachConsole(ATTACH_PARENT_PROCESS)`) and prints there too; a standard error the parent
  gives it (a pipe, a file, an MSYS2 shell) is kept. Builds without `SB64_PACKAGE` stay console programs.
- **Linux is packaged as an AppImage** (user ruling), for any current distribution and the Steam Deck (SteamOS 3,
  run as a non-Steam game, in Game Mode under gamescope too). It is built in CI on Ubuntu 22.04 (glibc 2.35; the files ask for 2.34) with
  SDL3 built from a pinned release (3.4.20, checked by SHA-256) with the headers of every backend it may load (X11,
  Wayland, PipeWire, PulseAudio, ALSA, udev, D-Bus, IBus, KMSDRM), and holds the game and that `libSDL3.so.0`; glibc, the GL
  driver and the libraries SDL loads at run time come from the host (never libGL, libEGL, libdrm, libstdc++ or
  glibc). appimagetool (1.9.1) and the type-2 runtime (20251108) are pinned and checked by SHA-256. The tar.gz of
  the system-SDL3 build (`package.sh linux`) is still made and smoke-tested on Fedora but not uploaded (user ruling): it
  needs the newest glibc and a system SDL3, which the AppImage doesn't. The Linux download holds the AppImage and its
  `README.txt` (user ruling), since an AppImage alone shows no instructions. Gamepads under Steam Input reach SDL as
  Steam's virtual controllers, and Steam hides the physical ones (`SDL_GAMECONTROLLER_IGNORE_DEVICES`); the port
  opens every gamepad SDL reports, up to four, with no filter of its own.
- **macOS 15.0 as the minimum is accepted** (user ruling): the `.app`'s `LSMinimumSystemVersion` is what the
  executable and Homebrew's SDL3 need, 15.0 on CI's `macos-15` runners.
- **The bundle identifier `io.github.sb64port.sb64` is kept** (user ruling).
- **Linux builds position-independent,** like Windows and macOS (no `-no-pie`/`-fno-pie`): the game's globals and
  heap sit above 4 GB on every platform, so a pointer cut to 32 bits shows on Linux too. Frame hashes matched the
  non-PIE build.
- **Release file names follow the Decomp Buddy naming guide.** Every release file is named so the guide
  (<https://decompbuddy.com/developers/naming>) reads it as its platform alone ("Release file names"); the Intel
  packages became `x64` (`sb64-windows-x64.zip`, `sb64-macos-x64.zip`), and `check-release-names.py` keeps it so in CI.
- **Releases are Windows, Linux/Steam Deck and macOS** (user ruling): `sb64-windows-x64.zip`,
  `sb64-linux-x86_64.AppImage` (which also serves the Steam Deck) and, from v0.2.0, the universal
  `sb64-macos-universal.zip` (Apple Silicon and Intel in one app), with `SHA256SUMS.txt`. The per-architecture
  macOS zips stay CI artifacts and are not released. The macOS package is marked untested on real Mac hardware (CI
  only) in the release notes and its `README.txt`. A pushed tag `vX.Y.Z` makes a **draft** release of the packages CI
  built and tested for that main commit, never rebuilt and never published by the workflow: the owner reviews the
  draft and publishes it ("Releases").
- **Quit: L3+R3 and Ctrl+Q** (user ruling; the original has no exit). The port's `quit` key, bindable in
  `input.cfg` like the other port keys: `keyboard.quit = Ctrl+Q` (either Ctrl) and `gamepad.quit =
  leftstick+rightstick`, both sticks clicked together on one gamepad (a gamepad binding of a port key may be a chord
  of inputs joined by `+`). Neither stick click is an N64 input by default; one bound to an N64 input in `input.cfg`
  still works alone, and the chord quits. Closing the window (its close button, Alt+F4) and SDL's quit event
  (SIGINT, SIGTERM, a log-off) quit the same way. A quit is taken at a retrace, between the game threads' turns, so
  no Controller Pak write is half done (each is a temporary file, flushed and renamed over the note: `hal_pak.c`);
  while the game is between making a new note (all zeros) and writing its save into it, the game runs on until the
  write, for at most 10 s (`hal_pak_busy`). The audio device plays out its queue and a 20 ms fade to silence. The
  port prints `sb64: quit (Ctrl+Q) at retrace N` (or `leftstick+rightstick`, `window closed`, `quit event`; in
  `sb64.log` in a packaged build) and exits with status 0; no settings or config file is written. The replays
  unbind it (`replay.sh` writes `keyboard.quit = none` and `gamepad.quit = none`).
- **CC0 1.0, scoped to the project's own work** (user ruling). `LICENSE` is the CC0 1.0 legal text; `NOTICE` says
  what it covers: the tools, `port/` (the platform layer, build files, packaging and test scripts, not `port/data`),
  `docs/`, `config/`, the `Makefile` and the workflows. It does not cover the reconstructed game code (`src/` and the
  game's headers in `include/`) or anything derived from the game's ROM or assets, since the rights in the original
  game stay with their owners and the project can't license them. `NOTICE` also names the third-party parts under
  their own terms: the ultralib submodule (credited with its pinned commit; no licence file; the port compiles its
  gu sources, which keep their Silicon Graphics notices: "gu math from ultralib"), decomp-permuter (MIT), the KMC
  GCC and binutils downloads (GPL), and the packages' libraries.
- **Packages carry the licences of what they bundle** (user ruling): each package's `licenses/` ("Packages") holds
  `LICENSE.txt`, `NOTICE.txt`, `THIRD-PARTY-NOTICES.txt` (each library's version, licence, source and where the copy
  came from) and each library's licence files, copied at package time from where its package installed them; a
  missing one, or a bundled DLL `package.sh` has no entry for, fails the packaging.
- **What 1.0 means** (user ruling): every item of [testing-by-hand.md](testing-by-hand.md) confirmed by hand, no
  known bug open, and the Steam Deck verified on real hardware.
- **The JP ROM is supported too** (user ruling): the port also runs on the Japanese ROM (`NBWJ`, "Versions" in
  `AGENTS.md`).
- **One program for both ROMs** (user ruling): one executable, and one package per platform, runs either ROM, choosing
  the version by the ROM's SHA-1 at start ("Versions" below: each version's game is a library the program loads).
- **Both ROMs present: US** (user ruling): when no ROM is named (command line, `SB64_ROM`) and both versions' ROM
  files are found, the program plays the US one; `settings.cfg`'s `rom = jp` chooses the JP one instead. The command
  line and `SB64_ROM` take precedence over the setting.
- **Windows packages stay unsigned** (user ruling): `sb64.exe` is not code-signed; the release notes and the zip's
  `README.txt` keep the SmartScreen note ("More info" > "Run anyway").
- **Bug reports go through the issue template** (user ruling): `.github/ISSUE_TEMPLATE/bug_report.yml` asks for the
  release, platform, GPU, controller, steps, expected and actual, with `sb64.log` attached (its first line names the
  build's commit), and never ROM files, saves or game data.
- **Replay saves are generated at test time; no save file is committed** (user ruling). The forest replay's
  Controller Pak note is written by `port/test/replay/forest-save.sh` into the run's own save folder just before
  the game starts, field by field from `saveData_t` (`include/boot.h`) with `Save_Checksum`'s sum computed by the
  script; its bytes equal those of the file it replaced, so the reference results hold. That file,
  `forest-save.bin`, was committed earlier and is still in the history: main is never force-pushed, so it is not
  rewritten away.

## Staged plan (recommended)

1. **Compile and link.** Build all of `src/` natively against stub HAL functions that return success. Fix the
   pointer-width and type errors that the compiler and `-Wpointer-to-int-cast` report. Run the coroutine
   scheduler with a 60 Hz retrace and no output. Exit criterion: `Game_Thread` reaches `OP_Init` and loops through
   `OP_Frame` under ASan without faults.

   Build (Debug, with ASan and UBSan; clang, whose sanitizer runtime Fedora ships with compiler-rt):
   `cmake -S port -B build-port -G Ninja -DCMAKE_C_COMPILER=clang && cmake --build build-port -j4`. With gcc,
   add `-DSB64_SANITIZE=OFF` unless `libasan` and `libubsan` are installed, or use `-DCMAKE_BUILD_TYPE=Release`.
   Run: `build-port/sb64 [rom.z64]` (default: `SB64_ROM`, else `rom.z64` in the repository root, beside the
   executable, or in the current directory). Building on Windows and macOS: "Platforms" below. Besides the data
   folder it chose (above, "Decisions"), it prints nothing unless `SB64_TRACE=1` (threads, scene starts, graphics tasks); `SB64_SECONDS=n` stops after n seconds of
   retraces, and `SB64_FAST=1` does not wait for the 60 Hz retrace.

   The layout: `port/CMakeLists.txt` (flags, the generated 64-bit `gbi.h`, the overlays' sections),
   `port/cmake/mingw-w64.cmake` (the Windows cross build), `port/include/port/prelude.h` (forced into the game's
   units: renames of the C-runtime names, `NO_INCLUDE_ASM`, the address macros and ROM segment bounds of
   `native.h`), `port/data/` (the globals the matching build still defines
   in assembly), `port/hal/` (the executable: `hal_os.c` threads and events, `hal_rom.c` the ROM, PI DMA and the
   BW64FAT and IDX conversions, `hal_game.c` the game library's load, `hal_mem.c` the fixed RAM, `hal_stubs.c` the
   rest) and `port/game/` (compiled into each version's game library, "Versions": `hal_ovl.c` the overlays,
   `hal_files.c` the str files, `hal_libc.c` the game's C library, `gamelib.c` what the HAL uses of the game). The game's own
   hooks are the `TARGET_NATIVE` blocks in `include/boot.h` and `src/1060.c`.
2. **ROM and data.** Every file the game loads is converted once, at its load point, into native byte order and
   host pointers; the game code past those points reads the runtime types unchanged. Exit criterion: the opening,
   the title's demo games and game select load and convert their files, and the sound driver runs, under ASan and
   UBSan without faults.

   The disk layouts are declared in `port/include/port/disk.h` (`*_disk_t`, fixed-width fields with the file's
   offsets, and the `Disk_Be32`/`Disk_Swap16` readers); only the converters read them. A runtime type wider than
   its disk layout (8-byte pointers) is built in a new block: its header, then the file's disk bytes, which its
   pointers address. The converters and their hooks:

   | data | converter | hook |
   |---|---|---|
   | images (CI4, CI8; RGBA16 lane textures): header words and palette or texels | `hal_files.c` `Hal_ConvertImage`, in place | `Cache_GetFile( id, FILE_RAW )`: every raw cache load of the game is an image; each is checked by header and size |
   | models, meshes (`Vtx`, model commands to a `Gfx` list), materials (palettes, RGBA16 texels) | `Hal_ConvertModel`, `Hal_ConvertMesh`, `Hal_ConvertMaterial` | `Cache_GetFile( id, FILE_TYPE1 )` (`Port_ConvertFile` replaces the `FILE_RELOC` switch) |
   | animations (masks, floats), camera paths (floats, light, background image) | `Hal_ConvertAnim`, `Hal_ConvertCameraPath` | `FILE_TYPE2`, `FILE_TYPE3` |
   | floor grids | `Port_ConvertFloorGrid` | after `Str_ReadFile` in `Game_Thread` and `GA_Init` |
   | `KNSTATICSYS` | `hal_mem.c` `Port_ConvertStaticFile` | after main's `FAT_ReadFile` |
   | wave banks (`BGMPTR`, `SEPTR`: wave tables, loops, ADPCM books), the `BFX` SE table | `hal_sound.c` `Port_LoadWaveBank`, `Port_LoadSeTable` | `Sound_Init`; `Snd_RelocateWaveBank` and `Snd_LoadSeTable` skip their offset arithmetic and keep the tunings and the ROM base |
   | BGM sequences (track tables, drum maps, programs) | `Port_ConvertSequence`, in the sequence's buffer | after `Str_ReadFile` in `Sound_PlayBgm`; the sequence comes out relocated |

   `sound_heap` is twice the retail size in the port (`SOUND_HEAP_SIZE`), and `sound_seTable` holds as many entries
   as the retail object. ultralib's `sinf.c` and `cosf.c` are compiled from generated copies whose double constants
   follow the host's byte order, and libkmc's `sqrt` orders its double's words by it. For testing, `SB64_PRESS`
   scripts controller input (stage 4).
3. **First frame (the milestone).** `hal_gfx` with path A for the subset that the opening's logo and title
   screens use: 2D rectangles, CI4/CI8 images, fill and copy modes, the `KNSTATICSYS` lists. Exit criterion: the
   logos and the title screen draw correctly in a window at 30 frames a second. Then extend to the 3D path
   (`Scene_Draw`, models, cameras, fog, lines) until the demo game runs.
   Implemented in `port/hal/`: `hal_gfx.c` walks the display list (path A) and keeps the state its commands set;
   `r_gl.c` implements the renderer interface `port/include/port/renderer.h` on OpenGL 3.3 core through SDL3 (one
   window, vsync); `hal_png.c` writes captures. The interface takes decoded state only (`rState_t`: mode, combiner
   inputs, colours, textures, blend, fog, alpha test, depth, cull, scissor) and clip-space triangles, so another
   backend replaces `r_gl.c` alone. The pieces:

   - **Targets.** Each game framebuffer is a render target at the internal resolution (`resolution`, below "Settings":
     320x240 times 1 to 4, or the window's largest 4:3 rectangle, plus side margins with a wide `aspect`), named
     by its address. A
     colour image inside a framebuffer draws to that framebuffer from the pixel it addresses (`Scene_BeginView`'s
     split-screen views); one inside `scene_depthBuffer` is the depth clear. `osViSwapBuffer`'s framebuffer is shown
     in the window at the retrace that makes it current, scaled to the largest rectangle of its shape with black
     bars around it. With `msaa` the targets are multisampled and resolved before they are shown or read. At a resolution that
     is no whole multiple of 320x240 (`resolution = window`), the corners of screen rectangles (fill and texture
     rectangles, the native 2D commands) and the scissor go to whole target pixels, rounded alike, so that
     rectangles that meet leave no seam and a pixel at a rectangle's edge never samples past its texels.
   - **Textures.** `G_LOADBLOCK`, `G_LOADTILE` and `G_LOADTLUT` record which host image (with its row length) or
     palette the game loaded for a texture-memory address; nothing is copied. A tile naming that address, with its
     format, size, line and palette, selects the texels, which are decoded to RGBA8 (CI4 and CI8 through RGBA16 or
     IA16 palettes, I4, I8, IA4, IA8, IA16, RGBA16, RGBA32; 16-bit texels and palettes are host order after the stage 2 converters)
     and cached by source, palette, format, size and a hash of their bytes, since the game rewrites palettes and
     texels in place. Unused textures are dropped after 120 tasks. With `G_TF_BILERP` the shader filters as the
     RDP does, from three texels: of the four around the sample point, those of the triangle (upper-left or
     lower-right) its fraction falls in; a triangle's texel n sits at coordinate n, a half texel from GL's centre. A tile's coordinates start at its upper-left
     corner (`G_SETTILESIZE`), and a mask smaller than the tile wraps them every `1 << mask` texels even when the
     tile clamps: such a texture is decoded as that one period and repeats, in S and T alike. `Txt_DrawGlyphs`
     relies on it: it loads each glyph as an 8 x 16 sub-tile and draws it in copy mode from s, t = 0, 0, which the
     masks wrap onto the glyph's first texel.
   - **Rectangles.** `G_FILLRECT`, `G_TEXRECT` and `G_TEXRECTFLIP` (S down and T across; each with its two
     `G_RDPHALF` words) become screen quads; in fill and
     copy modes the lower-right corner is inclusive and copy mode steps 4 texels a pixel. Copy mode draws texel 0
     as it is and drops alpha 0 under `G_AC_THRESHOLD`; fill mode draws the fill colour's first RGBA5551 pixel. A
     texture rectangle whose combiner reads no texel (the opening's fades) draws without a texture.
   - **Combiner and blender.** One shader evaluates `(A - B) * C + D` for each cycle from the `G_SETCOMBINE` muxes
     (the inputs as gbi.h's `G_CCMUX_`/`G_ACMUX_` number them; key and LOD fraction inputs read 0). The blender
     blends `pixel * alpha + memory * (1 - alpha)` when `FORCE_BL` selects exactly that, mixes the fog colour in
     when its first cycle is `CLR_FOG` over `CLR_IN`, and is opaque otherwise; `G_AC_THRESHOLD` compares against
     the blend colour's alpha, and `CVG_X_ALPHA` without blending drops alpha below one half.
   - **Geometry.** `G_MTX` (projection, and the modelview with its push stack) and `G_POPMTX`; `G_VTX` transforms
     each vertex at load (row vectors, as gu builds `Mtx`, read as the words `guMtxF2L` stores), maps it through the
     `G_MOVEMEM` viewport, lights it from the directional and ambient lights of `gSPSetLights2` and `gSPNumLights`
     with `G_LIGHTING`, generates texture coordinates from the LookAt directions with `G_TEXTURE_GEN`, and scales
     them by `G_TEXTURE`; `G_MODIFYVTX` sets a vertex's ST; `G_TRI1`/`G_TRI2` go to the renderer in batches of
     equal state, with depth from `G_ZBUFFER` and `Z_CMP`/`Z_UPD`, a depth offset for `ZMODE_DEC`, culling from
     `G_CULL_BACK`/`G_CULL_FRONT` and flat shading from the first vertex. `G_LINE3D` (the L3DEX2 lines of the
     floor grid editor, `Draw_Line3D` and cacode's axes) is a quad around the projected segment, `1.5 + wd / 2`
     pixels wide as gbi.h's `gSPLineW3D` gives the width, at its ends' depth, clipped to the near plane, never culled. With `G_FOG` the shade alpha is the fog
     factor `z / w * fm + fo` of `gSPFogPosition`'s multiplier and offset (0 at its near position, 256 at its far
     one), taken at each pixel from its own clip-space z and w (interpolated with perspective, after GL's clipping)
     and clamped to 0..255 there, flat shading or not (the batch's state carries the multiplier and offset;
     `G_MW_FOG` ends the batch). A factor computed and clamped at each vertex and interpolated linearly on the screen
     went wrong where the near plane clips a triangle: in the forest demo's left view the camera stands on a lane
     quad that reaches behind it, whose behind-the-eye corner took the near plane's factor and spread the far end's
     fog evenly over the near lane. In-between frames (`hal_interp.c`) draw with the recorded batch state, so they
     fog the same way.
   - **Ignored on purpose:** syncs, `gSPSegment( 0, 0 )` (addresses are host pointers), `G_LOAD_UCODE` (the
     microcodes differ in what the game draws, not in the commands here), clip ratio, perspective normalization.
   - **Not implemented** (reported once each under `SB64_TRACE`, counted at exit, and skipped): every other
     command, among them `G_SETCONVERT` (YUV textures), `G_MOVEWORD` targets other than the number of lights, fog,
     segment 0, clip ratio and perspective normalization, `G_MOVEMEM` targets other than the viewport and the lights
     (with the LookAt), and the texture formats not listed above (YUV, I16 render tiles).
   - **What the game sends** (measured over the scripted replay of the opening, game select, a game and the
     results, a game on each of the eight lanes, and the development scenes cacode, pvcode with the grid editor and
     mgcode): the geometry commands `G_VTX`, `G_MODIFYVTX` (ST only), `G_TRI1`, `G_TRI2`, `G_LINE3D`, `G_TEXTURE`,
     `G_GEOMETRYMODE`, `G_MTX`, `G_DL`, `G_ENDDL`, `G_LOAD_UCODE`, `G_MOVEWORD` (lights, clip ratio, segment 0, fog,
     perspective normalization) and `G_MOVEMEM` (viewport, lights); the RDP's `G_TEXRECT`, `G_FILLRECT`, the syncs,
     `G_SETSCISSOR`, the other modes, the combiner, the colours, the images, `G_SETTILE`, `G_SETTILESIZE`,
     `G_LOADBLOCK`, `G_LOADTLUT` and `G_RDPHALF_1`; the textures CI4, CI8, I4, I8 and RGBA16; and the two port
     commands. It sends no `G_LOADTILE` (its one user, `Txt_DrawGlyphs`, is a port command), no
     `G_TEXRECTFLIP`, `G_SETCONVERT`, IA or RGBA32 texture, and no `G_TEXTURE_GEN`: no material in the ROM has
     `MAT_TEXGEN`, so the texture generation above is not exercised. `G_MODIFYVTX`'s ST is taken as it is, without
     `G_TEXTURE`'s scale: the meshes' ST commands carry half the texture coordinates of the vertices they rewrite,
     which the game draws at a scale of one half (vertex 21 of mesh 0xB9: 227, -1223 in the vertex, 113, -611 in the
     command).

   Options: `SB64_SCALE=n` (render scale 1-8; overrides the `resolution` setting), `SB64_HIDDEN=1` (no window
   shown; for headless captures), `SB64_VSYNC=0|1` (default on, off with `SB64_FAST` or `SB64_HIDDEN`),
   `SB64_SHOT=frame[,frame...]` with `SB64_SHOT_DIR=dir` (default `.`; captures go under the ignored `build-port/`,
   never into the repository) writes the framebuffer each listed graphics task (1-based) drew as
   `dir/frameNNNNN.png` (RGB, stored deflate, no compression library; with `SB64_SHOT_WINDOW=1`, the window as it
   shows that framebuffer, bars included, in place of the framebuffer), and `SB64_GFXDUMP=frame` lists that task's
   commands on stderr. `SB64_SCENE=n` (`SCENE_*`, `include/overlay.h`) starts scene n in place of the opening
   (`hal_ovl.c`): the retail game never selects the development scenes cacode (1), pvcode (2) and mgcode (5). In
   pvcode, R starts the floor grid editor (`GridEd_Frame`), which draws the lane's floor grid in lines:
   `SB64_SCENE=2 SB64_PRESS=r@300`. `SB64_FRAMEHASH=file` writes one line per frame shown (its number, the retrace and a
   64-bit hash of its pixels); with `SB64_FAST`, a fixed `SB64_PRESS` script and `SB64_WAV`, two runs give identical
   files, so a change meant to keep the output can be checked frame by frame. At exit the port prints the tasks drawn, the frames shown and their rate. The opening's
   first logo is task 60, the second 240 and the title 390 (`SB64_SHOT=60,240,390`). LeakSanitizer is told to skip
   the few allocations the system's SDL3 keeps past `SDL_Quit`.
4. **Input.** `hal_input` and rumble. Exit criterion: a full game can be played from game select to results.

   Implemented in `port/hal/`: `hal_input.c` is the libultra side (`osContInit`, the query and read calls,
   `osMotorInit` and `__osMotorAccess`, which `osMotorStart`/`osMotorStop` expand to, and the `SB64_PRESS` script);
   `in_sdl.c` implements the device interface `port/include/port/inputdev.h` on SDL3 (the window's event pump,
   the keyboard, gamepads through the `SDL_Gamepad` API, rumble). The design:

   - **Ports.** The keyboard plays on port 1 (`keyboard_port`). Each gamepad takes the lowest port without a
     gamepad when it is plugged in (those plugged in at start first, in SDL's order) and frees it when it is
     unplugged; a keyboard and a gamepad on one port are merged. A port with a device (or a scripted entry) is a
     standard controller; the others report `CONT_NO_RESPONSE_ERROR`. The game reads ports 1 and 2
     (`NUM_PLAYERS`); `osContInit` sets its controller mask at boot, and game select's player setup queries the
     status again (`cont_pollStatus`, `Cont_FindStandard`), so a gamepad plugged in later joins there.
   - **Reads.** `osContStartReadData` samples every port and completes at once with the SI event;
     `osContGetReadData` hands that sample to `Cont_Thread`. The gamepad stick (left by default) is scaled to
     ±80 (`stick_range`) after an optional dead zone (`deadzone`, 0 by default, since `Cont_ReadPads` applies
     the game's own of 6); the keyboard's stick keys give ±80, or ±40 with the half-tilt key.
   - **Rumble.** A port whose gamepad can rumble owns a Rumble Pak: while it is in the controller (stage 6),
     `osMotorInit` succeeds, and each motor start or stop is an SDL rumble at `rumble_strength` (both motors) or
     off. The pulses are the game's own (`Cont_Thread`). Each start is bounded to 1 s should the game stop calling.
     `rumble = 0` hides every Rumble Pak.
   - **Paks.** The query status shows `CONT_CARD_ON` while a pak is in the controller (so game select's prompt
     finds a pak put in later); which paks those are, and the Controller Pak, are stage 6's.

   **Controls** (defaults; the config file below changes them):

   | N64 | keyboard (port 1) | gamepad (SDL positional names) |
   |---|---|---|
   | stick | arrow keys (Left Shift: half tilt) | left stick |
   | A | X | south (Xbox A, PlayStation cross) |
   | B | C | west (Xbox X, PlayStation square) |
   | Z | Z | left trigger |
   | L | Q | left shoulder |
   | R | E | right shoulder, right trigger |
   | Start | Return | start |
   | D-pad | W A S D | D-pad |
   | C-buttons | I J K L (up, left, down, right) | right stick; also east = C-down, north = C-left |
   | pak swap (stage 6, `pak_mode = swap`; not an N64 button) | P | back |
   | screenshot (port key, below "Settings") | F12 | none |
   | fast forward, held (port key) | Tab | none |
   | fullscreen (port key) | Alt+Return | none |
   | quit (port key) | Ctrl+Q | leftstick+rightstick (L3+R3: both sticks clicked) |

   In the game: Start leaves the title; A confirms and B goes back in the menus; in a throw, the stick moves the
   aim and then the stance, A confirms each, A at the swing releases the ball.

   **Config file.** `SB64_INPUT=path`, or else `input.cfg` in the data folder (the game's folder, or the per-user
   one when that is not writable: "Decisions"). It is the user's file and is not in the repository. When it is
   missing, the port writes it with every binding and option at its default, under comments that list the values
   (`sb64: wrote <path> with the defaults` on stderr); `SB64_INPUT` naming a missing file gets the same, if its
   folder exists. The file is written to `<path>.tmp` and moved into place without replacing a file, and an
   existing file is never written. One `name = value` per line, `#` starts a comment; a binding line replaces that input's
   defaults with its comma-separated list (at most 4; `none` unbinds):

   ```
   keyboard.a = Space, X          # SDL key names: Return, Left Shift, Keypad 8, F1, ...
   keyboard.stick_half = Right Shift
   gamepad.a = south              # south east west north start back guide leftshoulder rightshoulder
   gamepad.cu = -righty, north    #   leftstick rightstick dpup dpdown dpleft dpright misc1;
   gamepad.z = lefttrigger        #   axes as +/-leftx, lefty, rightx, righty; lefttrigger, righttrigger
   gamepad.stick = left           # or right
   keyboard_port = 1              # 1-4; 0: no keyboard
   deadzone = 0                   # percent of each gamepad stick axis
   stick_range = 80               # a full deflection
   rumble = 1
   rumble_strength = 100          # percent
   controller_pak = 1             # ports whose controller holds a Controller Pak (stage 6): 1,2 or none
   pak_mode = both                # stage 6: both paks in at once (both), or one at a time (swap)
   keyboard.pak_swap = P          # stage 6, pak_mode = swap: swap the pak in the keyboard's port
   gamepad.pak_swap = back
   keyboard.screenshot = F12      # the port's keys: any device, any port
   keyboard.fast_forward = Tab
   keyboard.fullscreen = Alt+Return   # a key may need Alt+, Ctrl+ or Shift+ (either side's)
   keyboard.quit = Ctrl+Q
   gamepad.fast_forward = rightstick  # none by default
   gamepad.quit = leftstick+rightstick   # a chord: inputs held together on one gamepad
   ```

   The N64 inputs are `a b z l r start up down left right cu cd cl cr` (`up` to `right` are the D-pad), then
   `pak_swap`, and for the keyboard also `stick_up stick_down stick_left stick_right stick_half`. The port's keys
   are `screenshot fast_forward fullscreen quit`, for the keyboard and gamepads alike, read from every device whichever
   port it plays on; a keyboard binding with modifiers is a chord, and its last key is not an N64 input while it
   completes one (Alt+Return does not also press Start, Ctrl+Q does not press L). A gamepad binding of a port key
   may be a chord of up to 4 inputs joined by `+` (`leftstick+rightstick`, `back+start`; an axis keeps its own sign:
   `-lefty+east`), pressed when its last input joins the others on one gamepad; each of its inputs stays whatever
   N64 input it is bound to. A file without a binding line keeps that input's default, so an `input.cfg` written
   before the `quit` key existed gets Ctrl+Q and L3+R3. Unknown names are reported on stderr and skipped. The
   file is read by the same reader as `settings.cfg` (`port/hal/settings.c`).

   **Scripted input** (`SB64_PRESS`, for automated runs): entries `[P:]NAME[VALUE]@[+]START[+FRAMES]`, separated by
   commas or white space, or `SB64_PRESS=@file` with one or more per line and `#` comments. `START` is a retrace
   (with `+`, retraces after the previous entry's start); an entry lasts `FRAMES` retraces (default 6). `NAME`:

   | entry | effect |
   |---|---|
   | `a`, `2:start`, `cu`, ... | holds that button of port P (default 1), merged into the game's pad directly |
   | `x-80`, `y+40` | sets that stick axis of port P |
   | `key.X`, `key.Left_Shift` | an SDL key-down event at the start and a key-up at the end, through the window's event queue (SDL scancode names, `_` for a space), so they drive the keyboard bindings like real keys |
   | `vpad.attach`, `vpad.detach` | plugs or unplugs a virtual SDL gamepad (it takes a port as a real one would, and can rumble) |
   | `vpad.south`, `vpad.leftx-32768`, `vpad.lefttrigger+32767` | holds a button or axis of the virtual gamepad |
   | `pak.swap`, `2:pak.swap` | swaps the pak in port P's controller at `START` (stage 6, `pak_mode = swap`) |
   | `focus.lost` | a focus-lost event for the window at `START`, and focus-gained `FRAMES` polls later: retraces, or 60ths of a second while `pause_on_focus_loss` holds the game, when retraces stop |
   | `window.1920x1080` | resizes the window to that many pixels at `START` (a hidden window's own surface keeps its first size, so `SB64_SHOT_WINDOW` captures after it are cut off; the targets follow) |

   A port named by a direct entry counts as connected. With `SB64_TRACE`, every change of a port's pad is logged
   (`hal_input: port 1 at retrace 1000: buttons 0x8000 stick 0,0`), as are gamepads plugged in or out and the
   virtual gamepad's rumble. A hidden window (`SB64_HIDDEN`) takes gamepad input in the background.

   Example, a whole one-player game (Player's Choice, Open, Single) driven by keyboard events, in a hidden window:
   `SB64_HIDDEN=1 SB64_FAST=1 SB64_PRESS=@play.txt`, where `play.txt` holds `key.Return@800`, then `key.X` at
   1000, 1200, 1420, 1900, 2100, 2500, 2700, 2900, 3100, 3300 and 3500 (title, menus, player entry, save slot,
   character, lane, Rumble Pak prompt), then `key.X@T+3` every 10 retraces from 3800 (a tap reaches each
   throw's swing early in its window, which knocks pins down). Game select's menu is task 700, the results
   (`rscode`) start at retrace 18370 (task 9185); `SB64_SHOT=700,6200,9400` captures the three.
   The script answers the opening's prompts for a port without a Controller Pak (X at 1000 and 1200: "No
   Controller Pak detected", then "Start without saving?"), so it runs with `SB64_INPUT` naming a config file
   that holds `controller_pak = none` (stage 6).
5. **Audio.** The 15 commands natively, with the AI calls on an SDL audio stream. Exit criterion: BGM and effects
   play at the correct pitch, and the queue stays steady when the window's refresh rate changes.

   Implemented in `port/`: the second of the two ways above. `port/include/port/audio.h`, which
   `include/n_libaudio.h` includes at its end under `TARGET_NATIVE`, redefines the command macros (abi.h's
   `aClearBuffer`, `aMix`, `aSetVolume`, `aDMEMMove`, `aLoadADPCM`, `aSetLoop`, and n_libaudio.h's own) so that
   each one runs its native function in `hal_adsp.c` as the synthesizer adds it, and still advances the list
   pointer, so the synthesizer counts its commands as before. This was chosen over executing the list because the
   N64 layouts pack host addresses into 24-bit fields (`n_aADPCMdec`'s and `n_aResample`'s state in `w0`) that a
   widened `Acmd` could not hold without new layouts; called directly, every state, codebook and RDRAM buffer
   is a host pointer, and the frame runs at the point the RSP task used to be built. The audio task itself then
   completes at once (`osSpTaskStartGo`).

   The commands work on a 4 KB host buffer that stands for DMEM, addressed by the synthesizer's offsets
   (`N_DMEM_*`, `N_DECODE_BUFFER`, `N_FX_BUFFER_*`), in host-order `s16`:

   | command | native behaviour (from the game's use) |
   |---|---|
   | `n_aLoadBuffer`, `n_aSaveBuffer`, `aClearBuffer`, `aDMEMMove` | copies between RDRAM and DMEM, clears, moves |
   | `aLoadADPCM` | loads the codebook (or the low-pass's coefficients, `Synth_RunLowPass`) |
   | `aSetLoop`, `n_aADPCMdec` | VADPCM: writes the 16 samples of the frame decoded before (the state's, zeroes with `N_ADPCM_INIT`, the loop state with `N_ADPCM_LOOP`), then decodes the 9-byte frames loaded at DMEM 0 (from the alignment offset) with the order-2 predictors of the book; the state keeps the last frame. Saturates where a sample overflows |
   | `n_aResample`, `n_aResampleOut` | one frame of 184 samples at `pitch / 0x8000` input samples each, cubic (Catmull-Rom) interpolation two samples behind the input; the state keeps four samples and the fraction, so the input consumed equals the count the synthesizer decoded; a frame's last outputs take their fourth tap from the DMEM sample after the input, as the RSP reads past its input; output page `n` is DMEM `n * 0x170` (a voice's is 0) |
   | `aSetVolume`, `n_aEnvMixer` | the three settings `Synth_MixFrame` sends (left target and step, left volume with the dry and wet gains, right target and step), then the frame at DMEM 0 into the main and effect buses; the volumes step every 8 samples (as `Synth_RampVolume` models them) toward their targets, interpolated across the 8 |
   | `aMix` | adds one frame times a signed 1.15 gain, saturating |
   | `n_aPoleFilter` | one-pole low-pass in place, `y = ( gain * x + c * y[-1] ) / 0x8000` |
   | `aInterleaveFrame`, `aSaveFrame` | the main bus's left and right frames into one stereo frame in their place, then saved to the output buffer |

   The effect (the big room by default, `Synth_SetupFx`) is the game's own: its delay lines, feedback and
   feed-forward run as the commands above. `hal_audio.c` supplies the libaudio helpers it calls:
   `_init_lpfilter` (gain `fc` and pole `0x7FFF - fc`, for the pole filter above), `_doModFunc` (a triangle
   modulation of the line's length, for the chorus and flange presets, which the game's sequences can select
   with command 0xAA), and `alFxParam`/`alFxParamHdl`, which have nothing to do. The decoder was checked
   against the wave banks: each loop's stored state is the decoded frame that holds the loop start, and the
   decoder reproduces 75 of the 76 loop states exactly (the last differs in one sample, where the bank's
   encoder wrapped and this decoder saturates).

   For 64-bit hosts, `TARGET_NATIVE` changes in the game's audio code: a voice's DMA routine returns
   `N_ALDmaAddr` (a `uintptr_t`; `Audio_DmaRead`, `Synth_DecodeAdpcm`), the effect's delay offsets
   (`ALDelay.input`, `output`) are signed, since the effect indexes back by `-input`, and the decoder reads a
   wave table's ROM address through `WAVE_ROM_ADDR`.

   `hal_ai.c` is the AI: `osAiSetFrequency` opens an SDL audio stream at 22050 Hz stereo (SDL resamples to the
   device), `osAiSetNextBuffer` queues each frame, and `osAiGetLength` reports what is still queued less a margin
   of two device periods (SDL takes a period at a time; the game's own target is 15% of a frame). The device
   starts with the margin of silence queued. `osAiGetStatus` reports the FIFO full while more than the last frame
   is still to play past the margin, as the N64's two-buffer AI FIFO does; without it the queue creeps up, since
   the usual frame is 736 samples where two retraces play 735 and `Snd_NextFrameSize` makes a short frame only
   once the queue has come back into range. The game makes a frame every other retrace of the port's own 60 Hz
   timer and counts the sequencer's time in output samples, so neither the window's vsync nor the frame sizes
   change pitch or tempo. Without a device (`SB64_AUDIO=0`, none found, or `SB64_FAST`, whose retraces run
   faster than real time) the queue drains on a virtual clock of 22050 samples per 60 retraces instead.

   Options: `SB64_WAV=path` records every frame as it is queued (22050 Hz stereo 16-bit WAV), with or without a
   device, including under `SB64_FAST` and `SB64_HIDDEN` (recordings belong under the ignored `build-port/`);
   `SB64_AUDIO=0` plays nothing; `SB64_VOLUME=0..100` scales the device's output (not the recording). At exit the
   port prints the frames queued, the range of `osAiGetLength` and the FIFO-full and underrun counts; with
   `SB64_TRACE` it prints them every 300 frames, and each underrun.
6. **Saves.** Controller Pak requests over a file. Exit criterion: settings and records survive a restart, and a
   corrupted file goes through the game's own repair prompt.

   Implemented in `port/hal/`: `hal_pak.c` is libultra's Controller Pak calls (`osPfsInitPak`, `osPfsFindFile`,
   `osPfsAllocateFile`, `osPfsReadWriteFile`, `osPfsDeleteFile`, `osPfsFileState`, `osPfsNumFiles`,
   `osPfsFreeBlocks`, `osPfsIsPlug`, `osPfsRepairId`); `hal_input.c` decides which pak is in each controller. No
   pak image, directory, inode table or PIF protocol is modelled: each call gives the game the result it would
   give for that pak.

   - **Files.** A Controller Pak holds one note, the game's own (company `0x364B`, game code `NBWE`, the name and
     extension in `cont_note*`), and the note is a file: `NBWE-port<n>.bin` in `SB64_SAVES=dir`, or else in
     `saves/` of the data folder ("Decisions"). The file is exactly the
     note's 0x100 bytes: the game's `saveData_t` in the cartridge's big-endian layout (the checksum word, the unlock
     bits, four 0x1C-byte records of 16-bit fields, then the option bytes), so `Save_Checksum`, the sum of bytes
     0x04-0xFF, holds for the file as it is. `osPfsReadWriteFile` reads or writes the whole note and swaps its
     16- and 32-bit fields between that layout and the host's. A test run's saves belong under the ignored
     `build-port/`, never in the repository.
   - **Writes** go to `NBWE-port<n>.bin.tmp`, which is flushed to the disk and then renamed over the note, so the
     file is always either the old note or the new one.
   - **The pak's state.** The note exists while its file does (`osPfsAllocateFile` creates it zeroed, the game then
     writes it; `osPfsDeleteFile` removes it). A file of another size is a damaged pak: `osPfsInitPak` reports
     `PFS_ERR_ID_FATAL`, the game shows its "Corrupt Controller Pak detected. Attempt repair?" prompt, and its
     repair (`osPfsRepairId`) moves the file aside to `NBWE-port<n>.bin.damaged`, which leaves the pak empty; the
     game then offers to create the note. A file of the right size with bad bytes reads back as it is: the game's
     checksum fails and it shows "Load failed", then "Start without saving?". Its own way out, as on the N64, is the
     Controller Pak menu (hold Start at power-on), whose "Delete note" removes the file. `osPfsNumFiles` reports a
     16-note pak, `osPfsFreeBlocks` 123 free pages less the note's, and `OP_PakScreen` lists the one note. The
     pak's id is fixed per port, so the game's check that it saves to the pak it loaded from holds across runs.
   - **Which ports have a Controller Pak:** port 1 by default; `controller_pak` in the input config file (stage 4)
     lists the ports (`controller_pak = 1, 2`), or `none`. A pak plugs into a controller: a port without one has no
     pak.
   - **Both paks at once** (`pak_mode = both`, the default). A port that owns both a Controller Pak and a Rumble
     Pak (a gamepad that can rumble) has both in: the save probes (`osPfsInitPak` and the other Pfs calls) find the
     Controller Pak and the rumble probe (`osMotorInit`, the motor's start and stop) the Rumble Pak, so the opening
     loads the settings, game select finds the Rumble Pak, play rumbles and the results save, with no swapping and
     no pak prompt. The save path (the opening's settings check and `Save_SaveSettings`) first asks
     `Cont_Thread` whether a Rumble Pak is in instead of the Controller Pak (`CONT_REQ_MOTOR_INIT`); under
     `TARGET_NATIVE` that request calls `hal_pak_save_motor_init`, which the Controller Pak answers as it would on
     its own (`PFS_ERR_DEVICE`). The pak swap input does nothing in this mode.
   - **One pak at a time** (`pak_mode = swap`). As on the N64, a controller holds one pak. A port that owns both
     starts with the Controller Pak in, so the opening loads the settings; the pak swap input (P on the keyboard's
     port, back on a gamepad; `keyboard.pak_swap`, `gamepad.pak_swap`; `pak.swap` in `SB64_PRESS`) changes the one
     that is in, through half a second with none. On a port that owns one pak, it pulls the pak out or puts it
     back. The game's own probes then ask for the pak they need: game select's "To use the Rumble Pak insert it in
     the Controller and press any Button" (swap, then a button), and, when the game saves with the Rumble Pak in,
     "Rumble Pak detected in Controller 1", "No Controller Pak detected in Controller 1: Save / Cancel" and "Insert
     Controller Pak in Controller 1 and press any Button" (swap, then Save and a button). A pak changed since
     `osPfsInitPak` reports `PFS_ERR_NEW_PACK`; `osPfsInitPak` on a Rumble Pak reports `PFS_ERR_DEVICE`, and
     `osMotorInit` on a Controller Pak too.
   - **No Controller Pak** (`controller_pak = none`, or pulled out): the opening shows "No Controller Pak detected in
     Controller 1" and "Start without saving?"; the game then plays and never saves.

   **Resetting saves:** delete `NBWE-port<n>.bin` (the game then offers to create the note), or use the game's
   Controller Pak menu. With `SB64_TRACE`, the port logs the save directory, each write, delete and repair, each pak
   swap and the paks in each controller as they change.
7. **Cleanup toward B.** Native 2D drawing paths and the coroutine layer replaced with a host frame loop, as
   each one proves equivalent (the audio macros are direct calls since stage 5).

   Implemented for 2D: a draw can't go to the renderer when the game builds its list, since the list runs later,
   in a graphics task, in order with the 3D scene, the target switches and the depth clear. So under
   `TARGET_NATIVE` the game puts one port command in its list in place of the GBI that loads and draws an image in
   texture-memory pieces, and `hal_gfx.c` hands it to the renderer as one quad of one texture (its format: the
   comment above `G_PORT_CIIMAGE` in `hal_gfx.c`):

   | game function | port command | in place of |
   |---|---|---|
   | `Draw_CiImage` (so `Draw_Image`, `Draw_ImageCopyPalette`, `Menu_DrawImage` and the camera backgrounds) | `G_PORT_CIIMAGE`, the whole CI4 or CI8 image (`hal_gfx_ci_image`) | a `gDPLoadTextureBlock` and a `gSPScisTextureRectangle` per strip |
   | `Txt_DrawGlyphs` | `G_PORT_CI4TILE`, each glyph's 8 x 16 tile of the sheet (`hal_gfx_ci4_tile`) | a `gDPLoadTextureTile_4b` and a `gSPTextureRectangle` per glyph |

   The palette load stays GBI, and the commands draw in the list's state (copy mode, its alpha test and scissor).
   Where the GBI's result depends on more than the image, the game keeps its GBI (the functions return FALSE):
   a negative corner, which the rectangle macros clamp while offsetting each strip's texture coordinates on its
   own (by a quarter texel a pixel in T), and strips narrower than a texture-memory word, which are read a word a
   row. The other 2D functions already draw one rectangle per load (`Draw_FillRect`, `Draw_RectOutline`,
   `Draw_RoundedBox`, `Txt_DrawString`'s characters of the loaded font) or truncate each strip's scaled corners on
   its own (`Draw_ImageScaled`), so they keep their GBI. Each step was checked with `SB64_FRAMEHASH`: the
   scripted replay's frame hashes and WAV are identical before and after it.

## Platforms (implemented)

The port builds with clang on Linux (x86_64), Windows (x86_64, mingw-w64) and macOS (arm64 and x86_64).
`.github/workflows/build.yml` builds a Release executable on each (jobs `port-linux` on Fedora with its SDL3,
`port-linux-appimage` on Ubuntu 22.04 with SDL3 built from source, `port-windows`, and `port-macos` on `macos-15` and
`macos-15-intel`), packages it (below), runs the attract mode headless for 60 seconds of retraces from an unpacked
copy of the package with the baserom beside the game (the AppImage in `port-linux-appimage-test`, on Fedora 43 and
Arch Linux), runs the scripted replays twice ("Replay check" below), deletes the ROM, and uploads the package as an
artifact; no ROM data is ever uploaded. A Release build is `-DCMAKE_BUILD_TYPE=Release`; a Debug
build has ASan and UBSan only on Linux (`SB64_SANITIZE`).

- **Linux:** stage 1 above (Fedora: `clang cmake ninja-build SDL3-devel mesa-libGL-devel`).
- **Windows, cross-compiled from Fedora:** clang, lld and the mingw64 packages `mingw64-headers`, `mingw64-crt`,
  `mingw64-gcc` (for `libgcc`), `mingw64-binutils` (`objcopy`) and `mingw64-SDL3`, then
  `cmake -S port -B build-port-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PWD/port/cmake/mingw-w64.cmake
  -DCMAKE_BUILD_TYPE=Release && cmake --build build-port-win -j4`. The toolchain file's `SB64_MINGW_SYSROOT`
  (default `/usr/x86_64-w64-mingw32/sys-root/mingw`) and `SB64_MINGW_OBJCOPY` point elsewhere when the mingw tree
  lives elsewhere. The build copies `SDL3.dll` beside `sb64.exe`; Wine runs it (`wine build-port-win/sb64.exe
  rom.z64`).
- **Windows, native (MSYS2):** in the UCRT64 shell, `pacman -S git mingw-w64-ucrt-x86_64-{clang,lld,binutils,cmake,
  ninja,sdl3}`, then `cmake -S port -B build-port -G Ninja -DCMAKE_C_COMPILER=clang
  -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld -DCMAKE_BUILD_TYPE=Release && cmake --build build-port -j4`. The Windows
  build needs clang (the overlays' bss markers use `#pragma clang section`). To give the game to someone, make
  its package ("Packages" below), which holds the DLLs from MSYS2 that it needs.
- **macOS:** `brew install cmake ninja sdl3`, then `cmake -S port -B build-port -G Ninja -DCMAKE_BUILD_TYPE=Release &&
  cmake --build build-port -j4` (Apple clang). The executable uses Homebrew's `libSDL3.dylib`; its package carries its own copy.

Running is the same everywhere: `sb64 [path/to/rom.z64]`, or `SB64_ROM`, or the first `rom.z64` or `rom.jp.z64` (in the source
tree `baserom.jp.z64`; with both, US unless `settings.cfg` says `rom = jp`: "Versions") of the source tree the port was built from (not in a packaged build), the game's folder (beside the executable; on macOS beside the
`.app`), the data folder, and the current directory; a ROM that can't be opened or is neither retail ROM (by SHA-1) is reported on
stderr (and a packaged build's `sb64.log`) and, unless `SB64_HIDDEN` is set, in a message box; the environment variables above work on every platform (on Windows, `set SB64_HIDDEN=1` in
`cmd`, or `$env:SB64_HIDDEN=1` in PowerShell). Settings, bindings, saves and screenshots go in the data folder
("Decisions"): the executable's folder when it is writable (a portable install) and, on macOS, not
`/Applications` or `~/Applications`, else `~/.local/share/sb64/`
(Linux), `%APPDATA%\sb64\` (Windows) or `~/Library/Application Support/sb64/` (macOS). Text written by the port
(frame hashes) is the same bytes on every host: with one OpenGL driver, the scripted replays give identical
`SB64_FRAMEHASH` files on Linux and on Windows (under Wine).

### Versions

One program runs either retail ROM (user ruling, "Decisions"): the US ROM (`NBWE`) and the Japanese one (`NBWJ`
revision 0), from the one source tree, as the matching build builds both (`AGENTS.md`, "Versions"). The program
hashes the ROM it is given and loads the game of that version.

**The design: a game library per version.** The game's code (`src/`, libkmc, ultralib's gu, the seven overlays) is
compiled twice, with `VERSION_US=1` and `NDEBUG` or with `VERSION_JP=1`, each time into a loadable module of its own:
`sb64-us` and `sb64-jp` (`.so` on Linux, `.dll` on Windows, on macOS a bundle named `.so`). The executable `sb64` holds
the HAL (`port/hal/`), the same for both versions: it is compiled without a version (libultra.h then gives 2.0K's
declarations; the JP game's `osInitialize` and `__assert` are defined for both), hashes the ROM (`hal_rom.c`), takes
the version whose SHA-1 it is, and loads that version's library with SDL's `SDL_LoadObject` (`dlopen`,
`LoadLibrary`; `hal_game.c`). Each library keeps its own namespace, so the two copies of the game's 948 global symbols
never meet and nothing is renamed.

- **The library's references to the HAL** (the libultra replacements, the converters' helpers, `port_settings`, the
  RAM objects such as `fat_table` and `scene_viewport`: 126 symbols) resolve in the executable, which exports its
  symbols (CMake's `ENABLE_EXPORTS`, with the libraries linked to the executable target): on Linux the executable is
  linked with `-rdynamic` and the library resolves at `dlopen` (`RTLD_NOW`, local); on macOS each library is an
  `MH_BUNDLE` linked with `-bundle_loader sb64`, so the linker checks every reference against the executable; on
  Windows the executable exports every symbol (`--export-all-symbols`) and the link writes its import library
  (`libsb64.dll.a`), which the DLLs import from `sb64.exe` (data through mingw-w64's auto-import and pseudo-relocations,
  as clang's `.refptr` stubs allow). On ELF the library is linked with `-Bsymbolic`, so that its own references bind
  to its own definitions (no name of the game's can be taken by one of the host's); Mach-O's two-level namespace and
  PE's import tables do that already.
- **The HAL's references to the game** go through one table. Of the 25 game symbols the HAL named, 16 belonged to
  code that names the game's own symbols or is the game's C runtime, which moved into the library (`port/game/`:
  `hal_ovl.c` the overlays, `hal_files.c` the str file converters, `hal_libc.c` the renamed C library); the other 9
  (the game's `main`, `sched_framebuffers`, `sched_gfxFrames[1].list`, the Controller Pak note's identity,
  `FAT_GetFileSize`, `FAT_ReadFile`) are the fields of the library's `portGame_t`, which its one exported function
  `Port_GameLib` returns (`port/include/port/version.h`, `port/game/gamelib.c`); the HAL checks that its version is
  the one it asked for. On Windows that function is the DLL's only export.
- **The overlays' sections** work as before inside each library: the per-section bounds are per linked image on every
  object format (ELF `__start_`/`__stop_`, PE grouped `.data$`/`.bss$` sections with `hal_ovl.c`'s markers in the same
  DLL, Mach-O `section$start$`/`section$end$`), and `hal_ovl.c`'s constructor saves the initial `.data` when the library
  is loaded, before any game code runs.
- **Threads** (`hal_os.c`'s coroutines) are the executable's; the game's thread functions run on them from the
  library unchanged.
- **Position-independent code:** the game was already compiled as position-independent (PIE on Linux; Windows and
  macOS images are PIC); in a library its globals are reached through the GOT on ELF. Behaviour is unchanged: the
  replays below are identical.
- **Where the library is looked for:** beside the executable, then `../lib/` (an AppImage's `usr/lib/`, beside
  `usr/bin/`), then `../Frameworks/` (a macOS app's `Contents/Frameworks/`, beside `Contents/MacOS/`). A missing one is
  a fatal error naming the file ("Unpack the whole package"). On Windows the DLLs import `sb64.exe` by name: the
  executable must keep that name.

**Measured** (reference machine, clang 23, Release, `-j4`): a clean build of the program and both libraries takes
3.0 s (7.8 s of CPU; one version alone took 1.6 s and 4.4 s). The executable has 157 KB of code and the HAL's 5.8 MB
heap in bss; each library 377 KB of code, 72 KB of data and 1.3 MB of bss (the one-version executable had 461 KB,
73 KB and 7.1 MB: the same parts). Only the loaded version's library is mapped. The US replays `forest` and `full`
and the JP replays `jp-forest` and `jp-full` ("Replay check") give exactly `expected.txt`'s frames, timing, WAV and
reference pixel hashes, as the one-version builds did; a Debug build with ASan and UBSan runs `forest` and
`jp-forest` with the same results and no report. The Windows and macOS libraries are built and tested by CI
(`build.yml`'s smoke tests load each version from the unpacked package).

**Alternatives weighed.** (a) one executable per version (the design before this one: CMake's `SB64_VERSION`) costs
a package per version and platform. Renaming one version's symbols inside one executable (`objcopy --redefine-syms`
or `--prefix-symbols`, or a generated `#define` header) needs a list of the 948 names, a rename of the HAL's 25
references through a table anyway, a third path on macOS, whose toolchain has no objcopy, and a forced header renames
struct members and locals of the same names. The libraries need none of that, so the renaming was not pursued.

**Building.** `cmake -S port -B build-port -G Ninja && cmake --build build-port -j4` makes `sb64` and both libraries
(targets `sb64`, `sb64-us`, `sb64-jp`: a quick rebuild of one version is `cmake --build build-port --target sb64
sb64-us`). The libraries are built beside the executable, where it finds them.

**Choosing the ROM** (`main.c`). A ROM named on the command line or in `SB64_ROM` is played whatever its name, if its
SHA-1 is one of the two; an unknown one is a fatal error listing both ROMs, their file names and SHA-1s. Without one,
each version's ROM file is looked for (`rom.z64` for US, `rom.jp.z64` for JP; in the source tree, for a build that is
not packaged, `rom.z64` and `baserom.jp.z64`) in the source tree, the game's folder, the data folder and the current
directory, the first place that has it. When both versions' are found, `settings.cfg`'s `rom` (`us`, the default,
or `jp`) chooses (user ruling: US). The log (`sb64.log` in a packaged build) names the ROM, its version and the
library loaded:

    sb64: ROM /path/rom.jp.z64: Super Bowling (Japan) (jp), SHA-1 OK
    sb64: game /path/sb64-jp.so

**What a version changes.**

- **The ROM's layout** comes from that version's splat configuration (`superbowling.yaml` or
  `superbowling.jp.yaml`), read by `port/CMakeLists.txt`: each library gets its version's as the generated
  `sb64_version.h` (the start of the segments the game names by linker symbols, `fat`, `knstatic`, `str`, `bgmwbk`,
  `sewbk`, a segment ending where the next starts, which `native.h` gives the game as the `*_ROM_START` constants),
  and the executable gets both as `sb64_versions.h` (`SB64_VERSIONS`: title, SHA-1, file names, library, and the
  BW64FAT and KNSTATICSYS bounds that `hal_rom.c` and `hal_mem.c` use, through `port_version`). Nothing of the ROM is
  written into the port: the file numbers are `include/files.h`'s `FILE_NUM` pairs, and the overlays are linked in
  for either version.
- **Asserts.** JP's code calls `__assert` (seven `assert()`s, `AGENTS.md`); the retail JP ROM links the `_FINALROM`
  `__assert`, which prints nothing and returns, so the game goes on past a failed assert. The port does the same
  after one line naming the source file and line (each assert once): `sb64: the game's assert failed at
  51F0.c:48 ...`. Aborting would stop a game the retail console keeps running. US builds with `NDEBUG`, as the
  matching build does.
- **Saves** are named by the version's game code (`NBWE-port1.bin`, `NBWJ-port1.bin`), the note the game itself
  writes, so the versions keep separate saves in one data folder; settings and bindings are shared.

**Verified** with the JP ROM (reference machine, radeonsi): the Athena logo, the title, the Controller Pak prompts in
Japanese (`コントローラ1に コントローラパックがありません。`, drawn from the ROM's own font), the menus, a one-player
game to the results, and the attract mode's demo games of each mode (Open, Golf, Challenge, Versus) in the forest and
other lanes. No assert fired. The replays `jp-full` and `jp-forest` ("Replay check") run the US scripts with the JP
ROM and repeat run to run.

**Packaging.** Every package carries the program and both libraries, under the same file names as before
("Packages", "Release file names"); CI smoke-tests each package with the US ROM beside it (and, when the baserom
repository holds the JP ROM, with both ROMs beside it: the program must choose US, then JP with `rom = jp`), runs the
US replays on it, and the JP replays on the Linux package.

### Packages

`port/package/package.sh` makes a ready-to-run package of a Release build configured with `-DSB64_PACKAGE=ON` (which
drops the source tree's ROM lookup): a folder holding the game (the program and its two game libraries, `sb64-us`
and `sb64-jp`: "Versions"), the libraries it needs that the system lacks and a
`README.txt` (`port/package/README-*.txt` with the controls of `keys.txt`: where the ROM goes, where settings and
saves go, the keys), archived. It copies only those files, and fails if the folder holds anything ROM-like (by
extension or by the N64 header), so a package never carries ROM data; the player supplies `rom.z64` or `rom.jp.z64`.

Every package also has a folder `licenses/` (in the AppImage, `usr/share/doc/sb64/licenses/`): the project's
`LICENSE.txt` (CC0 1.0) and `NOTICE.txt`, and `THIRD-PARTY-NOTICES.txt` with an entry for ultralib (the gu code
compiled into every package's program: its URL, the submodule's pinned commit, no licence, the files' own notices)
and for each library the package carries or links in statically with a notice to keep (version, licence, upstream source, and the package its copy
came from: MSYS2's source tarball and recipe, Fedora's source RPM, Homebrew's formula, or a build from source), whose
licence files are copied beside it from where the library's package installed them:

| package | `licenses/` holds, besides the project's files |
|---|---|
| Windows (MSYS2) | `SDL3/` (zlib), `libiconv/` (LGPL 2.1 or later: `COPYING.LIB`, and the rest of MSYS2's licence folder; the notice gives the GNU tarball and MSYS2's source package), `mingw-w64/` (the runtime linked into `sb64.exe`: ZPL 2.1 and its other notices, from MSYS2's `crt` package) |
| Windows (Fedora cross build) | `SDL3/` (Fedora's `mingw64-SDL3`), `mingw-w64/` (Fedora's `mingw64-crt`) |
| AppImage | `SDL3/`, from the install of the SDL3 built in CI (`share/licenses/SDL3/LICENSE.txt`, SDL's own `LICENSE.txt`) |
| macOS | `SDL3/`, from Homebrew's `sdl3` keg; the universal package joins the two packages' SDL3 entries (one per architecture, `SDL3/arm64/` and `SDL3/x64/`, when the two runners' Homebrew SDL3 versions differ) |
| Linux tar.gz | no library (SDL3 is the system's) |

A licence file that isn't there fails the packaging, and so does a bundled DLL with no entry in `package.sh`
("Licences"). Runtimes linked in statically without a notice requirement are not listed: clang's compiler-rt
builtins (Apache 2.0 with the LLVM exception) and gcc's libgcc (the GCC runtime library exception).

| platform | command | package |
|---|---|---|
| Linux | `package.sh appimage build-port dist` | `sb64-linux-x86_64/sb64-linux-x86_64.AppImage` and `README.txt` (`README-appimage.txt`). The AppImage holds `usr/bin/sb64` (stripped; a Linux `SB64_PACKAGE` build has the one run path `$ORIGIN/../lib`), the game libraries `usr/lib/sb64-us.so` and `sb64-jp.so`, the `libSDL3.so.0` that `pkg-config` gave the build, a desktop entry (`Categories=Game;SportsGame;`) and the port's icon (`sb64.svg`, a plain bowling pin); `AppRun` is a link to the game. Any other library either file needs fails unless it is glibc's or the GL driver's. appimagetool and its runtime are downloaded once into `SB64_APPIMAGE_TOOLS` (default `<out-dir>/.appimage-tools`) and checked by SHA-256; appimagetool runs extracted, so no FUSE is needed to build. The README names the glibc the files need (CI: 2.34) |
| Linux, system SDL3 | `package.sh linux build-port dist` | `sb64-linux-x86_64.tar.gz`: `sb64`, `sb64-us.so`, `sb64-jp.so` (stripped), `README.txt`. SDL3 and OpenGL come from the system; the README names the glibc the build needs (CI's Fedora 43: 2.42). Not uploaded by CI |
| Windows | `package.sh windows build-port dist [dll-dir]` | `sb64-windows-x64.zip`: `sb64.exe`, `sb64-us.dll`, `sb64-jp.dll` (which import `sb64.exe`), `SDL3.dll`, `README.txt` (CRLF), and what they import that Windows lacks. Every DLL an executable or DLL of the package imports that isn't Windows' own is copied from the build folder or `dll-dir` (default: the folder of the `clang` in `PATH`, MSYS2's `/ucrt64/bin`); an import found nowhere fails. With MSYS2's UCRT64 clang the package adds `libiconv-2.dll`, which MSYS2's `SDL3.dll` imports (the Fedora cross build's SDL3 needs nothing) |
| macOS | `package.sh macos build-port dist` | `sb64-macos-<arch>.zip`: `SB64.app` (`Info.plist` with `io.github.sb64port.sb64`, `LSMinimumSystemVersion` the later of the executable's and SDL3's, `NSHighResolutionCapable`), the game libraries `sb64-us.so` and `sb64-jp.so` (bundles) and Homebrew's `libSDL3.0.dylib` in `Contents/Frameworks`, SDL3 with its install name and the executable's reference rewritten to `@rpath` and the one rpath `@executable_path/../Frameworks`, signed ad hoc (`codesign -s -`), and `README.txt` (the ROM beside `SB64.app` or in `~/Library/Application Support/sb64/`; Control-click > Open the first time) |
| macOS, both architectures | `package.sh macos-universal sb64-macos-arm64.zip sb64-macos-x64.zip dist` | `sb64-macos-universal.zip`: the two apps' executable, game libraries and SDL3 joined by `lipo`, signed again |

CI uploads each package as the artifact of its name (`sb64-linux-x86_64.AppImage`, `sb64-windows-x64`,
`sb64-macos-arm64`, `sb64-macos-x64`, and `sb64-macos-universal` from the job `port-macos-universal`); GitHub
wraps each in a zip of its own, so a download is unzipped once to reach the package. A release takes the Windows zip, the
AppImage and the universal macOS zip ("Releases"). The Linux, Windows and
per-architecture macOS jobs run the smoke test from the unpacked package with the ROM beside the game and no
argument (Windows with MSYS2's folders out of `PATH`, macOS with Homebrew's SDL3 uninstalled), which tests the
package's self-containment and its ROM lookup; the universal app is started without a ROM and must report it
missing. On macOS a downloaded app is quarantined: Gatekeeper's first-run Open (or `xattr -dr
com.apple.quarantine SB64.app`) also stops App Translocation, which would otherwise run the app from a temporary
copy where the ROM beside it isn't found (the data folder's `rom.z64` is found either way).

The Linux artifact `sb64-linux-x86_64.AppImage` holds the AppImage and its `README.txt`. The test job runs it in
containers, which have no FUSE, with `APPIMAGE_EXTRACT_AND_RUN=1` (the runtime extracts the image to a temporary
folder and runs it from there; `--appimage-extract-and-run` is the same as an argument), and checks that the data
folder chosen is the AppImage's own. The smoke tests of every package also check that `sb64.log` was written in
the game's folder, and the Windows job that `sb64.exe` is a GUI program. Using the AppImage:

- **Desktop:** put the AppImage and `rom.z64` in a folder of their own, `chmod +x sb64-linux-x86_64.AppImage`, and run
  it (double-click, or from a terminal). Settings, saves and `sb64.log` go beside it, or in `~/.local/share/sb64/`
  when that folder is read-only.
- **Steam Deck:** in Desktop Mode, the same folder (for example `~/Games/SuperBowling64/`), the file made executable
  in Dolphin's Properties, then Steam's "Add a Non-Steam Game" with the AppImage; it then starts from Game Mode
  too, with the Deck's controls as a gamepad through Steam Input.

### Release file names

Every file of a release follows the Decomp Buddy release naming guide (<https://decompbuddy.com/developers/naming>),
which picks a player's download from the file names alone: each package is read as its platform and no other, and
each Mac package names its architecture with the guide's words.

| package | read as |
|---|---|
| `sb64-windows-x64.zip` | Windows |
| `sb64-macos-arm64.zip` | macOS, Apple Silicon |
| `sb64-macos-x64.zip` | macOS, Intel |
| `sb64-macos-universal.zip` | macOS, both |
| `sb64-linux-x86_64.AppImage` | Linux (x86_64; the guide's own example) |

The pattern is `sb64-<platform>-<arch>.<ext>`: platform `windows`, `macos` or `linux`; architecture `x64`, `arm64`
or `universal` (Linux keeps AppImage's `x86_64`, which the guide uses; an ARM Linux build would be
`sb64-linux-aarch64.AppImage`). A name with no platform word (`sb64.zip`) is offered to nobody, and `x86_64` is not
the guide's word for an Intel Mac. A file that is not a package, such as the Linux `README.txt`, carries no
platform word and is offered to nobody, which is what it should be.

`port/package/check-release-names.py` holds the guide's matching patterns and checks the names `package.sh` makes;
CI runs it in `port-macos` (on the zip it built) and in `port-macos-universal` (on every package name), and the
release workflow on each release file, the universal macOS zip included ("Releases"); its platform `none` checks a
file that is not a package (`SHA256SUMS.txt`), which must be read as no platform. A new package or a rename updates
its list.

### Replay check

`port/test/replay/` holds two scripted replays, input timings only (`SB64_PRESS` files), and `replay.sh`, a POSIX sh
runner (Linux, macOS, MSYS2's bash). `replay.sh <sb64> <rom.z64> <out-dir> [full|forest]` runs each headless under
`SB64_FAST` with every setting at its default but `SB64_SCALE=1` (320x240 targets, which CI's software renderers
draw several times faster than 640x480) and the `quit` key unbound (a hidden window takes a gamepad's input in the
background), and a save and settings folder of its own, and prints one line: the frames
shown, `timing` (the SHA-1 of its `SB64_FRAMEHASH` file without the pixel hashes: each frame's number and the
retrace it was shown at), `wav` (the SHA-1 of its `SB64_WAV` recording) and `hashes` (the SHA-1 of the whole
frame-hash file). `full` is stage 4's game (title, menus, a one-player game to the results, 330 s of retraces, no
Controller Pak); `forest` starts with a Controller Pak whose save (a 256-byte game note with every lane and
character unlocked, which `forest-save.sh` writes into the run's save folder: "Decisions") lets it pick the forest
lane (240 s). With `REPLAY_RUNS=n` each replay runs n
times and every run must repeat the first (the first differing frame-hash line is printed otherwise);
`replay.sh --check expected.txt results.txt` compares the printed lines with `expected.txt`. `jp-full` and
`jp-forest` run the same two scripts with the JP ROM (the program loads its JP game), the forest save named
`NBWJ-port1.bin`; `expected.txt` lists their frames, timing and WAV, and the reference renderer's pixels. They are
run only when named (`replay.sh build-port/sb64 baserom.jp.z64 out jp-full jp-forest`): CI's `port-linux` runs
them twice on the packaged program, as the US ones, when the baserom repository holds the JP ROM.

What is compared, and why:

- **Frames, timing and WAV: must equal `expected.txt` on every host, and repeat from run to run.** They are the
  game's own work on the CPU: under `SB64_FAST` a retrace comes whenever the game's threads are idle, so neither the
  host's speed nor its clock enters the game (`osGetTime` is real time, but only the development scenes' CPU, RSP
  and RDP meters read it); which frame is shown at which retrace follows the game's logic, and the sound, mixed by
  the port's audio code, follows every game event (throws, pins, menus, music). A difference here is a difference
  in game logic, or in the port's C code on that compiler or architecture.
- **Pixel hashes: each host must repeat itself, and are compared with the known renderers' only for information.**
  They hash rendered pixels, which depend on the OpenGL driver and its version: radeonsi, llvmpipe with LLVM 21
  (Fedora 43) and llvmpipe with LLVM 23 (Arch Linux, Fedora 45 and MSYS2's Mesa on Windows,
  the same bytes on all three) all differ, and Apple's software renderer on x86_64 differs again (the same bytes on
  two runners). `expected.txt` lists the known ones; a match is reported, a mismatch is reported as
  renderer-dependent and does not fail (`FRAMES_MUST_MATCH=1` makes it fail, for a developer on a listed driver).
  Apple's software renderer, which CI's macOS runners use (they have no GPU), does not always repeat itself: on
  arm64 the second run of a build differs from the first in a few scattered frames (62 to 84 of 9899 in `full`, 5
  to 12 of 7199 in `forest`), the same frames with the same two hashes on two runners (frame 1591: `93617DD9733AF2A3` in
  the first run, `2ABFFE52EBBBF2A3` in the second), while frames, timing and WAV stay identical to each other and to
  Linux, and a third and fourth run gave identical pixels; on x86_64 every run was identical (four, on two
  runners). That is the renderer's
  state (most likely its shaders, compiled anew in the first run and cached after it), not the game's. So on macOS arm64 (`REPLAY_PIXELS_MAY_VARY=1`)
  differing pixel hashes are counted and printed, not failed. It is also why the 60-second attract-mode smoke
  test's frame hashes differed from run to run on macOS arm64; the smoke test's differences between Linux hosts are
  those of llvmpipe's versions (Fedora 43's LLVM 21 against Arch's and MSYS2's LLVM 23).

CI runs both replays twice on each platform job (`port-linux`, `port-linux-appimage-test` on Fedora and Arch,
`port-windows` with Mesa's llvmpipe, `port-macos` on arm64 and x86_64) from the unpacked package after the smoke
test, fails the job on frames, timing or WAV that differ from `expected.txt`, or on a second run that does not
repeat the first, and uploads the per-frame hash text (`replay-hashes-<job>`) so two hosts can be compared frame by
frame; the WAVs stay on the runner and are deleted with the ROM. The step takes about 2 minutes on Linux, 13 to 20 on
Windows (llvmpipe), about 20 on macOS arm64 and 30 to 60 on macOS x86_64 (Apple's software renderer).

### Releases

A release holds the Windows, Linux and universal macOS packages that `build.yml` built and tested for one main
commit, nothing rebuilt ("Decisions"). `.github/workflows/release.yml` makes it as a **draft**; it never publishes
one and never creates a tag.

| asset | what |
|---|---|
| `sb64-windows-x64.zip` | the artifact `sb64-windows-x64`'s zip, as CI tested it |
| `sb64-linux-x86_64.AppImage` | the AppImage of the artifact `sb64-linux-x86_64.AppImage` |
| `sb64-macos-universal.zip` | the artifact `sb64-macos-universal`'s zip (job `port-macos-universal`), as CI made it |
| `SHA256SUMS.txt` | `sha256sum` of the three, checkable with `sha256sum -c` |

The instructions are the release notes, `port/package/release-notes.md` filled in by `port/package/release.sh`
(the version, the commit, the CI run, the AppImage's glibc and the macOS app's minimum version from their READMEs,
the controls of `keys.txt` and the checksums): what the port is, the ROMs the player supplies (US `rom.z64` and JP
`rom.jp.z64`, their SHA-1s, US when both are found unless `rom = jp`; no game data included), quick start for
Windows, the Linux desktop, the Steam Deck and macOS (the unsigned app's first launch: open it once, then Privacy &
Security > "Open Anyway", or `xattr -dr com.apple.quarantine`), requirements, the data folder and `sb64.log`, known
limitations (including what has and hasn't been tested: the macOS app only in CI, not on a real Mac), bug reports
through the issue form with `sb64.log`, and that the project is not affiliated with Nintendo or the publisher.
No README is a separate asset: a name like `README-linux.txt` would be read as a Linux package by the naming guide
("Release file names"), and one generic `README.txt` beside both packages would describe only one of them. The
packages keep theirs (the Windows and macOS zips beside `sb64.exe` and `SB64.app`, the AppImage at
`usr/share/doc/sb64/README.txt` inside it).

The first line of a package's `sb64.log` names the commit it was built from (`sb64: built from commit <sha>`: CMake
takes CI's `GITHUB_SHA`, else the source tree's `HEAD` when it configures). The version itself is not built in:
the packages are made on the main commit before its tag exists, and releasing exactly what CI tested rules out
rebuilding them with it; the commit names the build, and the release notes pair it with the version.

To cut a release:

1. Push to main and wait for `build.yml` on that commit to finish green (every job, the macOS ones included).
2. Tag that commit with the version and push the tag: `git tag v0.1.0 <sha> && git push origin v0.1.0`. A version is
   `vMAJOR.MINOR.PATCH`; a `0.x` version is marked a prerelease.
3. The tag starts `release.yml`: it checks the version, that the commit is on main and that its `build.yml` run
   succeeded (it waits for a run still going, up to about 2.5 hours, and fails with a message when there is no green
   one), downloads the three artifacts, checks them (the zips' layout, the AppImage's magic, the macOS executable's
   universal header with arm64 and x86_64, each package's licences, nothing ROM-like, the names), and creates the
   draft with `gh release create --draft --verify-tag`. Only that last job has `contents: write`.
4. Review the draft on GitHub (Releases): the assets, the notes, the checksums. Publish it by hand, or delete it
   (and the tag) to start over.

Before tagging 1.0 the owner works through the hand-test checklist, [testing-by-hand.md](testing-by-hand.md): what
CI cannot test (the Steam Deck, gamepads and rumble, real GPUs and monitors, every game mode, saves, the opt-in
settings, a long session, macOS). Problems found go in as bug reports ("Decisions").

If the workflow failed (for example, CI was red or its artifacts expired), fix the cause and run it again from the
Actions tab (workflow_dispatch) with the tag and `dry_run` off; it then drafts for the existing tag.

**Dry run.** `gh workflow run release.yml --ref <branch> -f tag=v0.1.0 -f sha=<main commit with a green build.yml>`
(`dry_run` defaults to true) assembles the release without the tag and uploads it as the artifact `release-dry-run`
(`assets/` and `release-notes.md`); no release is created. `port/package/release.sh <tag> <sha> <run-url>
<windows-dir> <linux-dir> <macos-dir> <out-dir>` does the same locally from downloaded artifacts
(`gh run download <run> -n sb64-windows-x64 -D <windows-dir>`, likewise `-n sb64-linux-x86_64.AppImage` and
`-n sb64-macos-universal`).

## Settings (implemented)

The port's options beyond the original are opt-in: without a settings file the port looks and behaves as the
stages above describe, and the scripted replays give the same frame hashes and WAV as without this section's code.
They live in `settings.cfg`, next to `input.cfg` in the data folder ("Decisions"), or in `SB64_SETTINGS=path` (for testing; a test run's files belong under the
ignored `build-port/`). It is the user's file and is not in the repository. When it is missing (the data
folder's, or the one `SB64_SETTINGS` names, if its folder exists) the port writes it as below, every option at its
default with a comment listing its values, and prints `sb64: wrote <path> with the defaults`; like `input.cfg`, it
is written atomically and never replaces a file, so the defaults it holds are the ones the port used without it.
The format is `input.cfg`'s: one `name = value` a line, `#` starts a comment; an unknown name or a bad value is
reported on stderr and skipped.

```
resolution = 2x            # 1x, 2x, 3x, 4x: targets of 320x240 times that; window: the window's own pixels
window_size = auto         # WIDTHxHEIGHT: the window's first size; auto (default): the resolution's, 640x480 with window
fullscreen = 0             # 1: start in borderless fullscreen at the desktop's resolution
msaa = 0                   # 0, 2, 4 or 8 samples per pixel
skip_intro = 0             # 1: the opening starts at the title
pause_on_focus_loss = 0    # 1: everything stops while the window has no focus
fast_forward_speed = 3     # 1 to 16: the game's speed while the fast forward key is held
aspect = 4:3               # 4:3, 16:9, 16:10, 21:9, or window: the window's shape
hud_anchor = center        # wide screens: center, the game's HUD in the 4:3 screen; view, with its split-screen view
frame_interpolation = 0     # 1: 60 frames a second, a frame interpolated between each two of the game's;
                            # display: frames at the display's refresh (vsync), interpolated as far as each is
rom = us                   # us or jp: the ROM played when both rom.z64 and rom.jp.z64 are found ("Versions")
```

- **The ROM** (`port/hal/main.c`, "Versions"). `rom` matters only when no ROM is named (command line, `SB64_ROM`) and
  both versions' ROM files are found: it chooses which is played, US by default (user ruling). A settings file
  written before this option has no `rom` line, which is the default.

- **Resolution and the window** (`port/hal/r_gl.c`). The window can be resized freely; the picture keeps its
  shape (4:3, or the `aspect`) in the largest rectangle that fits, with black bars (it is never stretched). With `resolution = window` the
  targets are that rectangle's size in the window's real pixels (on a display that scales windows too) and follow
  every resize, keeping their picture scaled until the next frame is drawn; the other resolutions are scaled into
  the window. Alt+Return (the `fullscreen` key) switches between the window and borderless desktop fullscreen.
  `SB64_SCALE` overrides `resolution`.
- **Wide screens** (`port/hal/r_gl.c`, `hal_gfx.c`, "Wide screens"). With an `aspect` wider than 4:3 each target is
  the 4:3 area of the resolution's scale plus a margin of whole target pixels left and right (with
  `resolution = window`, the whole is the window's largest rectangle of that shape; with `aspect = window`, the
  targets follow the window's shape). The game is unchanged and keeps drawing a 320x240 screen, which sits centred:
  the vertex shader scales clip-space x by the 4:3 area's share of the target's width, so that the HAL's clip space
  and scissors stay in the game's pixels, and scissors may reach into the margins (`R_ScreenMargin`). What draws
  into the margins:
  - **3D views, hor+.** A view whose scissor meets an edge of the screen extends to the wide screen's edge on that
    side. Its projection is the game's (`guPerspective` with the view's own aspect), so the vertical field of view
    stays and the horizontal one widens; the viewport's centre moves by half the view's growth (`Hal_ViewShift`),
    so a full-screen view stays centred and the two views of the split screen (each meeting one edge) stay split
    down the middle, each centred in its widened half. The game's own culling does not depend on the screen's
    width: `Obj_AddToDrawList` drops an object only for a camera whose eye plane it is behind
    (`dir . ( pos - eye ) < 0`), with no horizontal bound, so nothing pops in or out at the new edges. Measured:
    with that test switched off, the scripted replay and the forest lane at 21:9 give identical frame hashes, so
    the objects it drops (tens of thousands in each) are never visible.
  - **Fades and overlays.** An untextured rectangle across the screen's whole width (the scene fades, the dimming
    behind pop-up messages and the pause menu) is widened to the edges, so a fade leaves no bars.
  - **Clears.** A fill-mode rectangle over the whole screen is a clear; its colour fills the margins only when a 3D
    view first draws into them in that frame.
  - Everything else (images, text, the HUD, 2D backgrounds) stays where the game puts it, in the centred 4:3 area.
    The margins of each framebuffer start black in each frame, so screens of 2D alone (the title, the menus, the
    results' picture) are pillarboxed in black, and a fade over them darkens or tints the bars with the picture.
  - **The HUD of a split-screen view** stays at its 4:3 place by default (`hud_anchor = center`), so in a widened
    view it sits off the view's new centre by half the margin. With `hud_anchor = view` it moves with its view's
    centre and keeps its place in the view: under `TARGET_NATIVE` the game marks the draws of a view's HUD with a
    port command (`hal_gfx_hud_view`: `GA_RunPanelFunc` for its lane's panels, lane 0's view on the left; the
    "LIVE" sign of the right view in `GA_Frame`), and the HAL moves those rectangles and images by half the margin
    towards that view's side (`Hal_HudShift`). Everything else (menus, the pause menu, the scoreboard, the title
    over the demo) stays centred. Anchoring each element to the screen's edges instead was not done: the game's
    panels are built from several images whose places straddle the view's middle, so a per-element anchor would
    pull a panel apart, and the split screen's inner edge does not move.
  At 4:3 the margins are 0 and every path above is the original one: the replays give identical frame hashes and
  WAV.
- **Skipping the logos** (`port/game/hal_ovl.c`). The opening's mode machine (`OP_Frame`) starts at the title (mode
  1) in place of its two logo screens (modes 0xA and 0). `OP_Init` still runs first, so holding Start at power-on
  still opens the Controller Pak menu and a missing controller still shows its screen. The logos initialise
  nothing: the settings are loaded from the Controller Pak when Start leaves the title (`OP_CheckSettings`, mode
  2), as without the option, and the title starts its own music.
- **Pause on focus loss** (`port/hal/hal_os.c`). When the window loses the focus, the scheduler loop stops at the
  next retrace: no thread runs and no retrace is counted, the audio device is paused with its queue as it is
  (`hal_audio_pause`), and the window is still redrawn, its title says "paused", and its events and the port's
  keys are handled. When the focus comes back the retrace clock restarts from that moment, so the game sees no
  time pass and the audio queue resumes where it stopped.
- **Screenshots** (`port/hal/hal_gfx.c`). The `screenshot` key (F12) writes the frame the VI shows, at the internal
  resolution, as `screenshots/sb64-YYYYMMDD-HHMMSS-mmm.png` in the data folder (`hal_png.c`'s writer).
- **Fast forward** (`port/hal/hal_os.c`, `hal_ai.c`). While the `fast_forward` key (Tab) is held, retraces come
  `fast_forward_speed` times as often, but a retrace that comes due while a thread runs waits until the threads
  are idle, as under `SB64_FAST`, so the game never misses one; a frame is put in the window at most every 60th of
  a second. The audio is muted rather than played in part (one frame in N at the normal pitch would click 30
  times a second): the device's stream is emptied and the AI's queue drains on the virtual clock of `SB64_FAST`,
  starting from the device's queue, so `osAiGetLength` goes on unbroken and the game makes the frames it makes at
  normal speed (the WAV recording keeps them). When the key is released the device's queue starts again with as
  much silence as the virtual queue holds (at least the device's margin), so the reported length again goes on
  unbroken and the device does not starve. With `SB64_TRACE` the AI logs the queue at each switch and at a pause.
- **Frame interpolation** (`port/hal/hal_interp.c`, hooks in `hal_gfx.c` and `hal_os.c`). The game keeps its 30
  frames a second: its logic, timers and lists are untouched, and each of its frames is drawn and shown as without the
  setting. With `frame_interpolation = 1` the retrace between two shown frames, which the window otherwise spends
  showing the older one again, shows a frame drawn between them, so the window gets 60 frames a second. With
  `frame_interpolation = display` the scheduler loop, while no thread is ready between two retraces, draws a frame
  at the fraction of the way it has come between the frame shown and the next (by the clock, from the retrace that
  showed the older), puts it in the window and draws the next as soon as the buffer swap returns: with vsync, one
  frame a refresh of the display; without it, one every 1/360 s at most. The game's frames are still shown at
  their retraces. Under `SB64_FAST` or `SB64_HIDDEN`, `display` behaves as 1.
  - **What is recorded.** While a graphics task is drawn, every renderer call it makes (target, depth and margin
    clears, triangles with their state and clip-space vertices) is kept for the last four tasks, with the value of
    every `Mtx` the task loaded, by address, and for each 3D vertex its object-space position and its transform:
    the addresses of the modelview, view and projection `Mtx` it was transformed by (the camera loads `projL` and
    multiplies `viewL` into the projection; objects load their joint's `mtxL` or `mirrorL` as the modelview) and the
    viewport mapping (the camera's viewport and corner, a wide view's shift, fog).
  - **Matching.** A matrix is identified by its address. The game keeps two copies of each per-frame `Mtx` and
    uses them in turn (`mtxL[sched_bufferIndex]`, `viewL`, `projL`), so a matrix of the newer task B at address a
    is the older task A's at a, or else at a plus one `Mtx` times the difference of the tasks' list indices (which
    of `sched_gfxFrames` the task's list is). A matrix A lacks belongs to something that appeared: it is drawn as in B.
  - **Blending.** The in-between frame is B's calls replayed into a target of its own, with each vertex of a matched
    transform placed by matrices blended at its fraction (halfway with 1): an object's modelview by its translation and scale (linearly)
    and its rotation (quaternion slerp); a camera by its inverse, its place and orientation in the world, so the
    eye moves on a straight line; the projection element by element. A matrix that is not a rotation with scale
    (shear, or a mirror on one side only) is blended element by element.
  - **Fallbacks to the newer frame.** A camera cut (the eye moves more than 100 world units in a frame, or the
    camera turns more than 30 degrees; measured on the scripted replay: smooth moves reach 45 units and 4
    degrees, the cuts 177 units and more) or a viewport that changes shape (a split screen that starts) draws that
    view with B's camera; an object
    that moves more than 100 units (a teleport; the fastest measured is 25) is drawn where B has it, and one that
    turns more than 150 degrees in a frame takes B's rotation (its translation still blends).
    2D (rectangles, images, text), lines, fades and the HUD are always B's, never blended.
  - **Zooming views.** A viewport that keeps its shape (the ratio of its width to its height) but changes size or
    place, as game select's lane preview grows each frame, is blended: its scale and offset linearly. The view's 3D
    draws take its scissor moved with it (each edge kept at its place in the view; an edge at the screen's edge
    stays), and so does any draw with that scissor, and a screen rectangle that covers the view's area exactly (the
    preview's black backdrop) is moved and scaled with it. On the scripted replay the preview's 7 in-between
    frames zoom; the game's frames are unchanged. A task without any
    matched 3D transform (the menus, the title, a scene's first frame) draws no in-between frame: the window keeps
    the frame shown, as without the setting.
  - **Latency.** None added to the game's frames: each is shown at the retrace it is shown at without the setting.
    The scheduler draws a frame's task before the retrace between it and the frame shown (on the scripted replay,
    all but 4 of 9899 frames), so the in-between frame blends toward a frame already drawn; it shows B's 2D one
    retrace (a 60th of a second) early (with `display`, from the first in-between frame on). Where B is not drawn
    yet the window keeps the frame shown (no extrapolation).
  - Measured (Debug build with ASan, 2x, a 60 Hz display with vsync): 59.95 frames a second in the window during
    play, the game's 29.9; the 2D screens stay at 30. An in-between frame takes about 3 ms to draw. Without vsync,
    `display` reaches about 270 frames a second.
  - Fast forward shows no in-between frames; pausing keeps the frame the window shows; wide screens, the
    resolution and multisampling apply to the in-between target as to the framebuffers.
  - Testing: with `SB64_FRAMEHASH` an in-between frame's line starts with `i`, so the other lines are those of a run
    without the setting; `SB64_SHOW_SHOT=first-last[,first-last...]` writes every frame shown at those retraces
    (both kinds) as `show<retrace>-<window frame>r.png` (a game frame) or `...i.png` (in-between) in
    `SB64_SHOT_DIR`; `SB64_INTERP_LOG` prints each in-between frame's largest camera and object move and turn; with `SB64_TRACE`
    each fallback is logged with its task and the window's frame rate every 120 frames; at exit the port prints
    how many in-between frames were drawn, skipped, and drawn with each fallback, and their average draw time.

## Risks

| risk | where (measured) | mitigation |
|---|---|---|
| pointer width | 93 pointer fields in file and sound structs, in-place relocation (13 `FILE_RELOC`, 7 `Snd_RelocateTable` calls), 32 pointer-to-int casts, 32-bit `Gfx.w1` | disk/runtime struct split in the converters; widened `Gfx`; a 32-bit build only for bring-up |
| endianness | every asset format; `Vtx`, `f32` data, ADPCM books, save block | swap in the converters only; keep save files in the cartridge layout |
| undefined behaviour the original relied on | `Obj_ConvertModel` copies 0x18 bytes from each 8-byte command, which reads past the end of the last one; float-to-unsigned casts of parameter floats (`(u32)params->args[5]`); writes through structs overlaid on file data (aliasing); the 11 `R36` quirks | pad file buffers; `-fno-strict-aliasing -fwrapv`; check float-to-int conversions under UBSan and match MIPS truncation where values can be negative; keep the R36 behaviour |
| one draft | `GA_RunPlayer` (`NON_MATCHING`, register allocation only, tested equivalent) | suspect it first if a player's turn misbehaves |
| timing | logic counted in 30 Hz frames, audio woken every other retrace, frame sizes tied to the AI queue | fixed 30 Hz simulation step, 60 Hz retrace tick, audio paced by the device queue; never tie the step to the monitor's refresh rate |
| floating point | single precision (`-mfp32`), gcc 2.7.2's promotions to `double` in literals, `guMtxF2L` fixed point | compile with the same literal types as `src/`; no FMA; the gu math from one source |
| overlay state | each scene start restores `.data` and clears `.bss` | per-overlay section snapshots |
| stealth emulation | the GBI renderer and the audio command executor | the closed measured command sets above; no DMEM/TMEM/register model; migrate to B over time |
| legal | ROM data, SDK material | the user's ROM only, checked by hash; no SDK sources, headers, samples or microcode used or imitated |

### Known limitations and checks (1.0)

What the port does differently from the hardware, or leaves undone, on purpose, and what the checks below found.

- **Four functions return no value** (`Scene_Draw`, `GS_Frame`, `GS_NameEntry`, `OP_Frame`): declared `s32`, they
  fall off their end, as the original does (each says so at its header; the return register's liveness shapes the
  retail code). Every caller ignores the value, so in C nothing is undefined, and the native build keeps them:
  clang and gcc warn (`-Wreturn-type`, the only warnings left in clang's build), and MemorySanitizer's eager check
  (clang's default `-fsanitize-memory-param-retval`) reports `GS_Frame` and `OP_Frame` at their return. An MSan run
  passes `-fno-sanitize-memory-param-retval`.
- **Narrowing on a 64-bit host.** clang's `-Wshorten-64-to-32` lists 40 conversions (game, HAL, gu, libkmc); none
  truncates a pointer (`-Wpointer-to-int-cast` is on and silent). They are sizes and differences within one buffer
  (display and command lists, the heaps, the ADPCM ring), GBI words carried in `uintptr_t`, `osGetTime` intervals, and
  the BGM id the game keeps in a `u64` but issues as 32 bits. The ROM offsets the port holds as pointer constants and
  the wave tables' ROM addresses go through `uintptr_t`.
- **gcc's `-Wmaybe-uninitialized`** (in `-Wall`, Release) gives 18 warnings in game code (`7250.c`'s `pad` and
  `texels`, `Scene_Draw`'s `cms`/`cmt` when a material's wrap bits are 3, gacode and gscode locals set in some
  branches of a switch or in a loop). They are the original's control flow; ASan and UBSan runs of both replays, with
  `MALLOC_PERTURB_`, repeat Release's frames, timing and WAV exactly, and MemorySanitizer (below) reports none of
  them in the `forest` replay.
- **`Txt_DrawString` is called undeclared** in gacode's `GA_DebugText`, as in the original (the prototype changes
  the retail call); the native build includes `dbgtext.h` there, so its `s16` arguments are passed as such.
- **Fog is per pixel** (Decisions), where the RSP computes it per vertex and the RDP interpolates it: the same
  factor wherever no triangle is clipped by the near plane, a different (and correct) one where it is.
- **Texture generation** (`G_TEXTURE_GEN`) is implemented from the LookAt directions but never exercised: no
  material the game draws sets `MAT_TEXGEN` ("What the game sends"). `G_TEXTURE_GEN_LINEAR`, which the game only
  ever clears, is not implemented.
- **Lines** (`G_LINE3D`) are drawn as quads `1.5 + wd / 2` pixels wide; the RDP's own line edges are not modelled.
- **Frame interpolation steps a view that changes shape.** A view whose viewport changes its proportions between two
  frames (a split screen that starts) draws the in-between frame with the newer frame's camera. Views that only
  zoom (the lane preview) blend. Only with the opt-in `frame_interpolation`; the default draws the game's frames
  only.

The checks, and how to repeat them (Linux, clang):

- **Warnings:** `-DCMAKE_C_FLAGS="-Wextra -Wshorten-64-to-32 -Wno-sign-compare -Wno-unused-parameter
  -Wno-missing-field-initializers"` (above); gcc with the same, less `-Wshorten-64-to-32`.
- **ASan and UBSan:** the Debug build (`SB64_SANITIZE`) runs both replays (`replay.sh`) with frames, timing, WAV and
  pixel hashes equal to `expected.txt`, without a report, also with `MALLOC_PERTURB_=85`.
- **Uninitialised heap:** `MALLOC_PERTURB_=85` and `170` give Release's results. The converters write every field they
  produce (`Port_LoadWaveBank` sets a wave table's loop and book pointers to NULL where the file has none, as the
  original's relocation leaves a 0 offset), so no `calloc` stands in for the file's zeros.
- **MemorySanitizer:** SDL3, Mesa, libudev and D-Bus are not instrumented, so their own code reports by the thousand.
  Built with `-fsanitize=memory -fsanitize-recover=memory -fno-sanitize-memory-param-retval`, with `r_gl.c`,
  `in_sdl.c`, `main.c` and `settings.c` in an ignore list (`-fsanitize-ignorelist`; they hand SDL's and GL's data on),
  and run with `MSAN_OPTIONS=halt_on_error=0:intercept_memcmp=0:intercept_strstr=0:intercept_send=0` (Mesa's and
  libudev's calls through the interceptors), the whole `forest` replay gives no report whose first frame is in the
  executable, and its frames, timing and WAV equal `expected.txt`'s. It runs about 50 times slower than Release (10
  minutes).
