# Reusing the native port's foundation

How another N64 decompilation could build a native port on this one's foundation: `port/` (the HAL, the renderer,
the audio command implementation, the build), the packaging and the CI replay check. It inventories every file,
says what is generic and what belongs to Super Bowling 64, describes the boundary a reusing project implements,
and lists what assumes F3DEX2, libultra 2.0K, n_audio and KMC's data layout. The design itself is in
[porting.md](porting.md); this document doesn't repeat it.

Nothing here changes code. The proposals at the end are follow-ups.

## Classes

- **(1) generic:** an N64/libultra HAL part that another game can use as it is. The one change it always needs is
  cross-cutting: the `SB64_` prefix of the environment variables and CMake options and the `sb64` name in messages
  (see "Parameters everywhere" below).
- **(2) generic with parameters:** the mechanism is game-independent, but the file holds values or a few entries
  that belong to this game. The parameters are named.
- **(3) game-specific:** this game's file formats, globals, tests or content. A reusing project writes its own, and
  can use these as worked examples.

## Inventory of `port/`

47 files: 7 generic, 25 generic with parameters, 15 game-specific.

### Build

| file | class | what it is; parameters |
|---|---|---|
| `port/CMakeLists.txt` | 2 | Host build of `src/` against the HAL: generates a 64-bit `gbi.h` from ultralib's (`Gfx.w1` as `uintptr_t`, `long` to `int`), sets flags that match the original's semantics (gnu89, `-fno-strict-aliasing`, `-fwrapv`, `-ffp-contract=off`, signed `char`), compiles ultralib's `gu` sources (with `sinf`/`cosf` constants swapped for a little-endian host), puts each overlay's `.data`/`.bss` in sections of its own per object format (ELF and PE through `objcopy`, Mach-O through `#pragma clang section`), and links SDL3 and OpenGL from the system. Parameters: the project and executable name (`sb64`), the overlay list (`OVERLAYS`), the source globs and their exclusions (`src/3990.c`; libkmc's `llmath.c`, `memcmp.c`, `memmove.c`, `strncmp.c`), the `gu` file list, the `data/*_bss.c` files, the options `SB64_SANITIZE`, `SB64_PACKAGE`, `SB64_ROOT` |
| `port/cmake/mingw-w64.cmake` | 1 | Cross toolchain file for Windows from Linux (clang, lld, mingw-w64 sysroot). Only its variable names carry the prefix (`SB64_MINGW_SYSROOT`, `SB64_MINGW_OBJCOPY`) |

### HAL: `port/hal/`

| file | class | what it is; parameters |
|---|---|---|
| `hal_os.c` | 1 | libultra threads as cooperative coroutines on one OS thread (ucontext on Linux and macOS, fibers on Windows), message queues, events, the VI (framebuffer swap, retrace messages), `osSpTaskStartGo` dispatch (graphics tasks to `hal_gfx_run`, audio tasks complete at once), `osGetTime`, `osSetIntMask`, the scheduler loop with its 60 Hz retrace clock, fast forward, pause and frame-interpolation timing. Assumes NTSC (60 retraces a second) and that the game paces itself through VI framebuffers |
| `hal_stubs.c` | 2 | libultra calls that do nothing on a host (cache, VI mode, `__osInitialize_*`, `osScAddClient`, ...). Parameter: the set of calls the game makes, which another game extends |
| `hal_libc.c` | 2 | The libultra C routines (`memcpy`, `sprintf`, ...) and the libkmc ones not compiled, forwarding to the host's with the host's types. Parameter: the C-runtime names the game declares (with `prelude.h`) |
| `hal_rom.c` | 2 | Loads the user's ROM, checks its SHA-1 (an in-file SHA-1), serves PI DMA (`osEPiStartDma`; the raw `__osEPiRaw*` reads and writes) as a `memcpy` at the ROM offset. Parameters: `HAL_ROM_SHA1`, the product name in the error message. Game-specific part: `Port_LoadFatTable` and `Port_ConvertIdx` (the `BW64FAT` table at `HAL_FAT_VRAM`, the `IDX     SYS` words), which belong with the file converters |
| `hal_mem.c` | 3 | Host storage for what the N64 link places at fixed addresses: `port_ram` (heap and framebuffers), `scene_depthBuffer`, `sched_rdpFifo`, the `KNSTATICSYS` conversion (`scene_viewport`, `scene_rspInitDl`, `scene_rdpInitDl`), `Port_ClearStaticRam`; and placeholder symbols for the microcode objects (`gspF3DEX2_fifoTextStart`, ...), which only need to exist |
| `hal_ovl.c` | 2 | Overlays linked in: reads each overlay's section bounds per object format, snapshots its initial `.data`, and on each scene start restores it and clears the `.bss`, as the N64's overlay load does. Parameters: the overlay list, the scene-number to init-function table (`SCENE_*`, `GA_Init`, `OP_Init`, ...), `SB64_SCENE`; game-specific extra: `skip_intro` (`OP_Init`, `op_nextMode`) |
| `hal_gfx.c` | 2 | The graphics task: walks F3DEX2 display lists (ultralib's `gbi.h` encodings, `F3DEX_GBI_2`) and the `L3DEX2` line command, keeps the state they set (other modes, combiner, tiles, images, lights, matrix stack, 32-vertex buffer), decodes textures from what load commands named (CI4, CI8, I4, I8, IA, RGBA16 with TLUT; texture memory is not modelled) and turns each draw into `renderer.h` calls; wide-screen margins; records tasks for interpolation; frame hashes and captures. Parameters: 320x240 screen; how a colour or depth image address is recognised (`sched_framebuffers`, `scene_depthBuffer`, from `boot.h`/`ground.h`); the command set (the 49 macros and 4 model commands this game sends: anything else is reported and skipped); the wide-screen rules (which full-width rectangles are fades or clears, tuned to this game's draws). Game-specific extras: the port's own commands `G_PORT_CIIMAGE`, `G_PORT_CI4TILE` (for `Draw_CiImage`, `Txt_DrawGlyphs`) and `G_PORT_HUDVIEW` (the split-screen HUD) |
| `r_gl.c` | 2 | The renderer interface on OpenGL 3.3 core through SDL3: the window, render targets per framebuffer (MSAA, scale, aspect margins), one shader that evaluates the colour combiner's `(A - B) * C + D` for one or two cycles, the RDP's three-texel bilinear filter, alpha test, fog, blend and depth state, present with letterboxing. Parameter: the window title (`"Super Bowling 64"`) |
| `hal_interp.c` | 2 | Frame interpolation: replays the newer task's renderer calls with 3D vertices moved by matrices blended between the last two tasks (translation and scale linearly, rotation by slerp). Parameter: how a matrix is matched between frames, by address, with this game's double-buffered matrices (`sched_bufferIndex` parity, an offset of one `Mtx`) |
| `hal_ai.c` | 2 | The audio interface on an SDL audio stream: `osAiSetFrequency` opens it, `osAiSetNextBuffer` queues, `osAiGetLength` reports the queue less a device margin; a virtual clock without a device or under fast forward; `SB64_WAV` recording; volume. Parameters: the virtual clock's 22050 samples per 60 retraces (the game's rate) and the device margin, which suits a game that sizes its frames from `osAiGetLength` |
| `hal_adsp.c` | 2 | The 15 n_audio RSP commands run natively over a host stand-in for DMEM (ADPCM decode, resample, envelope mix with ramps, mix, pole filter, load and save buffers, interleave), written from this game's synthesizer's use and the public VADPCM description. Parameters: the DMEM layout (`N_DMEM_*`, `N_FX_BUFFER_*` from `include/n_libaudio.h`) and the state layouts, which are this file's own |
| `hal_audio.c` | 2 | libaudio's utility routines (`alHeapInit`/`alHeapDBAlloc`, `alLink`/`alUnlink`, `alCopy`) and the effect helpers (`_init_lpfilter`, `_doModFunc`, `alFxParam`, `alFxParamHdl`), written from their documented behaviour and this game's effect code. Parameter: the effect helpers match this port's pole filter and resampler |
| `hal_sound.c` | 3 | This game's sound-driver files (`BGMPTR`, `SEPTR` wave banks, the `BFX` SE table, sequences) converted from their disk layouts at load |
| `hal_files.c` | 3 | This game's file cache formats (images, models with meshes and materials, animations, camera paths, floor grids) converted at load |
| `hal_input.c` | 2 | libultra's controller calls (`osContInit`, `osContStartReadData`, `osContGetReadData`, queries), the Rumble Pak (`osMotor*`), which pak is in which port (`pak_mode` both or swap), and `SB64_PRESS` scripted input. Parameters: four ports with the standard controller; the save path's motor probe `hal_pak_save_motor_init`, a hook for this game's `Cont_Thread` |
| `in_sdl.c` | 1 | Input devices on SDL3: keyboard and gamepads with hotplug, port assignment, merged devices, rumble, bindings from `input.cfg` (written with defaults when missing), the port's hotkeys (screenshot, fast forward, fullscreen) |
| `hal_pak.c` | 2 | Controller Pak (`osPfs*`) over one file per port holding one note in its cartridge byte order, with atomic writes and a damaged-file path. Parameters: the note's identity (company, game code `NBWE`, game and extension names, read from the game's `cont_note*`), the note size (0x100, one `saveData_t`, checked by static asserts), the file name `NBWE-port<n>.bin`, one note per pak |
| `hal_png.c` | 1 | A minimal PNG writer for screenshots and captures (stored deflate, no library) |
| `hal_log.c` | 2 | Messages to stderr and, in a packaged build, to a log file; fatal errors in a message box; the Windows console. Parameters: the log name `sb64.log`, the message-box title |
| `settings.c` | 2 | The `name = value` config reader shared with `input.cfg`, the data folder (portable beside the executable, else SDL's per-user folder), and the port's options. Parameters: the app name for the per-user folder (`sb64`), the file names, the option set: generic (`resolution`, `window_size`, `fullscreen`, `msaa`, `aspect`, `pause_on_focus_loss`, `fast_forward_speed`, `frame_interpolation`) and this game's (`skip_intro`, `hud_anchor`) |
| `main.c` | 2 | The entry point: chooses the ROM (argument, `SB64_ROM`, the source tree, the game folder, the data folder, the current directory), initialises the HAL in order, calls the game's `main` (renamed `game_main` by `prelude.h`), runs the threads. Parameters: the environment variable names, `SB64_ROOT` |

### Headers: `port/include/port/`

| file | class | what it is; parameters |
|---|---|---|
| `renderer.h` | 1 | The renderer interface between the display-list walker and a graphics backend: targets, clears, render state (`rState_t`: combiner, blend, depth, fog, texture), clip-space triangles, rectangles, present, read-back |
| `inputdev.h` | 1 | The input-device interface behind `hal_input.c` (plain C types) |
| `log.h` | 1 | `hal_print`, `hal_log`, `hal_fatal` |
| `settings.h` | 2 | `portSettings_t` and the config reader; the same parameters as `settings.c` |
| `interp.h` | 2 | What `hal_gfx.c` records for interpolation; the matrix-matching rule of `hal_interp.c` |
| `audio.h` | 2 | Under `TARGET_NATIVE`, replaces the n_audio command macros of `include/n_libaudio.h` with calls into `hal_adsp.c`. Parameter: it is written against this project's `n_libaudio.h` (the command names and DMEM offsets) |
| `native.h` | 2 | Address conversions as identities in `uintptr_t` (`OS_K0_TO_PHYSICAL`, `K0_TO_PHYS`, `osVirtualToPhysical`): generic. Parameters: the ROM segment bounds (`fat_ROM_START`, `str_ROM_START`, `bgmwbk_ROM_START`, ...) as ROM-offset constants |
| `prelude.h` | 2 | Forced into every game unit: renames the game's C-runtime names (its `strcpy`, libkmc's math and string functions, libultra's `memcpy`/`sprintf`, `main`) so that they don't collide with the host's. Parameter: the rename list |
| `port.h` | 2 | Two interfaces in one file: the HAL's internal one (generic: `hal_gfx_*`, `hal_input_*`, `hal_audio_*`, `hal_os_run`, `hal_rom_*`) and the game's hooks into the port (game-specific: `Port_ConvertFile`, `Port_LoadWaveBank`, `Port_LoadOverlay`, `Port_ClearStaticRam`, ..., `contMsg_t`, the heap size `PORT_RETAIL_HEAP_SIZE` from this game's `HEAP_START`) |
| `disk.h` | 3 | This game's disk layouts (`*_disk_t`) |

### Data, packaging, tests

| file | class | what it is |
|---|---|---|
| `port/data/main_bss.c`, `port/data/gacode_bss.c` | 3 | This game's uninitialised globals that the matching build still defines in assembly (`COMMON`), defined for the host |
| `port/package/package.sh` | 2 | Packages a Release build: Linux AppImage (appimagetool fetched and checked by SHA-256), Linux tar.gz, Windows zip with the DLLs it imports, macOS `.app` with SDL3 in `Frameworks`, `@rpath`, ad hoc signing, and a universal app by `lipo`; refuses anything ROM-like. Parameters: the executable name (`sb64`), the app name (`Super Bowling 64`), the bundle id (`io.github.sb64port.sb64`), the desktop entry's name, comment and categories (`Game;SportsGame;`), the icon file, the README files |
| `port/package/keys.txt` | 2 | The default controls, pasted into the READMEs (follows `in_sdl.c`'s defaults) |
| `port/package/README-linux.txt`, `README-appimage.txt`, `README-windows.txt`, `README-macos.txt` | 3 | Player-facing text for this game (ROM name and SHA-1, folders, controls); their structure is a template |
| `port/package/sb64.svg` | 3 | The icon |
| `port/test/replay/replay.sh` | 2 | Runs scripted replays headless under `SB64_FAST` and prints frames, a timing digest, a WAV digest and a pixel digest; `--check` holds them to `expected.txt`; `REPLAY_RUNS`, `REPLAY_PIXELS_MAY_VARY`, `FRAMES_MUST_MATCH`. Parameters: the replay names, the environment variable names |
| `port/test/replay/full.txt`, `forest.txt`, `forest-save.sh`, `expected.txt` | 3 | This game's input scripts, the generator of a 256-byte save note that unlocks every lane (written at test time), and the expected results |

### Parameters everywhere

Every file that reads the environment or names the program uses `SB64_` or `sb64`: 22 environment variables
(`SB64_ROM`, `SB64_TRACE`, `SB64_SECONDS`, `SB64_FAST`, `SB64_SCALE`, `SB64_HIDDEN`, `SB64_VSYNC`, `SB64_SHOT`,
`SB64_SHOT_DIR`, `SB64_GFXDUMP`, `SB64_FRAMEHASH`, `SB64_PRESS`, `SB64_INPUT`, `SB64_AUDIO`, `SB64_WAV`,
`SB64_VOLUME`, `SB64_SETTINGS`, `SB64_SAVES`, `SB64_SCENE`, `SB64_SHOT_WINDOW`, `SB64_SHOW_SHOT`,
`SB64_INTERP_LOG`), the CMake options, the log name and the per-user
folder. A reusing project renames them in one pass; a follow-up below makes the prefix one definition.

## The `TARGET_NATIVE` seams in `src/` and `include/`

50 `#if`/`#ifdef` lines in 25 files (17 sources, 8 headers). Each keeps the matching build's bytes (`make gate`).
By kind:

| kind | where | reusable as a pattern? |
|---|---|---|
| pointer width and absolute symbols: a `(s32)` cast of a pointer becomes `(uintptr_t)`; linker ROM symbols become constants | `src/4DC0.c`, `src/1A7A0.c`, `src/1B2D0.c`, `src/1CB60.c`, `src/1C260.c`, `src/12C70.c` (in part), `src/166B0.c` (in part), `include/fat.h`, `include/archive.h`, `include/gamesnd.h`, `include/n_libaudio.h` (`N_ALDmaAddr`, the delay line's fields) | yes: every 32-bit N64 game has them |
| memory layout: `RAM_END`, `HEAP_START`, a larger sound heap | `include/boot.h`, `include/gamesnd.h` | yes, with the game's values |
| load-time conversion at the game's relocation points (`Port_Convert*`, `Port_Load*`), and relocation code skipped | `src/BEF0.c`, `src/12C70.c`, `src/166B0.c`, `src/1060.c` (FAT, IDX, `KNSTATICSYS`, floor grid), `src/gacode/3C570.c` | the pattern; the code is the game's |
| boot and overlays: the boot `memset`, the overlay load | `src/1060.c` (`Port_ClearStaticRam`, `Port_LoadOverlay`) | yes: one call each |
| C runtime on a little-endian host | `src/libkmc/sqrt.c`, `src/libkmc/strcat.c`, `include/libc.h` (`size_t`) | yes, for any KMC game |
| audio commands run natively | `include/n_libaudio.h` (includes `port/audio.h`) | for n_audio games |
| controller: the request message's width, the motor probe | `include/input.h` (`contMsg_t`), `src/2DF0.c` | game-specific |
| port features: native 2D images and glyphs, the split-screen HUD | `src/7250.c`, `src/3D50.c`, `src/gacode/3C570.c`, `src/gacode/3E350.c` | optional; game-specific |
| an original bug guarded on the host | `src/rscode/56FF0.c`, `include/save.h` | the policy (R36: keep the bug, guard only what would corrupt host memory) |

## The boundary a reusing project implements

A project that takes the generic files keeps the libultra-facing HAL as it is and supplies the following. The
names are this port's; nothing declares them in one place yet (see the follow-ups).

**Configuration values**

- the ROM's SHA-1 and the product name (`hal_rom.c`), the window title (`r_gl.c`), the log name and message-box
  title (`hal_log.c`), the per-user folder name (`settings.c`), the environment and CMake prefix;
- the screen size (320x240 here) if the game uses another VI mode, and PAL timing (50 Hz) if it is a PAL game;
- the ROM segment bounds the game passes to PI DMA (`native.h`), as ROM-offset constants;
- the heap and RAM sizes (`port.h`, `include/boot.h`);
- the Controller Pak note identity and size (`hal_pak.c`), or nothing if the game saves to EEPROM, SRAM or
  FlashRAM (then a new `hal_eeprom.c`/`hal_sram.c` over a file, on the same pattern);
- the packaging names: executable, app name, bundle id, desktop entry, icon, READMEs.

**Hooks the game calls (under `TARGET_NATIVE`)**

- one converter per file format at the game's load or relocation points (here `Port_ConvertFile`,
  `Port_LoadWaveBank`, `Port_LoadSeTable`, `Port_ConvertSequence`, `Port_ConvertFloorGrid`, `Port_LoadFatTable`,
  `Port_ConvertIdx`, `Port_ConvertStaticFile`), with the disk layouts in a `disk.h` of its own. This is the largest
  piece of game work: it is where big-endian 32-bit data becomes host structs with pointers;
- `Port_ClearStaticRam` for the boot clear, and `Port_LoadOverlay( scene )` returning the scene's init function;
- the game's own uninitialised globals still in assembly, defined in `port/data/` (none once data is all in C).

**Hooks the HAL calls into the game's world**

- the overlay table: overlay names, their section bounds (generated by CMake), the scene-to-init mapping;
- which addresses are colour images and which the depth buffer (`hal_gfx.c` compares against
  `sched_framebuffers` and `scene_depthBuffer`);
- the frame-interpolation matrix-matching rule, if the game double-buffers its matrices differently;
- the C-runtime rename list (`prelude.h`, `hal_libc.c`) and the libultra calls to stub (`hal_stubs.c`).

**Build inputs (`CMakeLists.txt`)**

- the source globs, the overlay list, the files excluded (assembly-only, cast-as-lvalue code), the `gu` files the
  game calls, the libultra headers' path (ultralib), the defines (`TARGET_NATIVE NON_MATCHING`).

## Where each subsystem sits

| subsystem | files | generic part | game-specific part |
|---|---|---|---|
| renderer | `hal_gfx.c` (F3DEX2 command interpretation into renderer calls), `renderer.h` (the interface), `r_gl.c` (OpenGL 3.3 draw calls through SDL3) | the walker, state, texture decode, combiner shader, render targets | framebuffer and depth-buffer identification; the wide-screen rules; the `G_PORT_*` native 2D commands; the set of implemented commands |
| audio | `include/n_libaudio.h` + `audio.h` (commands run as the synthesizer adds them), `hal_adsp.c` (the RSP audio ABI natively), `hal_audio.c` (libaudio utilities), `hal_ai.c` (AI to an SDL stream) | the AI, the n_audio command implementation, the WAV recording | the file formats (`hal_sound.c`); which libaudio variant |
| threads | `hal_os.c` | all of it (ucontext, fibers, queues, events, VI, task dispatch, the retrace clock) | none beyond the libultra calls the game makes |
| overlays | `hal_ovl.c`, the overlay part of `CMakeLists.txt` | section bounds per object format, snapshot, restore, clear | the overlay list and the scene table |
| saves and Controller Pak | `hal_pak.c`, the pak part of `hal_input.c` | `osPfs*` over files, atomic writes, pak presence and swap | the note identity and size; the motor-probe hook |
| input | `hal_input.c`, `in_sdl.c`, `inputdev.h`, `SB64_PRESS` scripting | all of it | the default bindings text (`keys.txt`) |
| settings and data folder | `settings.c`, `settings.h` | the reader, the portable/per-user data folder | the app name; `skip_intro`, `hud_anchor` |
| logging | `hal_log.c`, `log.h` | all of it | the names |
| ROM | `hal_rom.c` | load, SHA-1, PI DMA | the hash; the FAT and IDX converters |
| packaging | `port/package/package.sh` | AppImage, Windows zip with DLL discovery, macOS `.app` with rpath and signing, the no-ROM check | the names, icon and READMEs |
| replay CI | `port/test/replay/replay.sh`, the `port-*` jobs of `.github/workflows/build.yml` | the runner and the comparison policy (game logic, timing and sound must be identical on every host; pixel hashes are renderer-dependent and only reported) | the input scripts, the save note, `expected.txt` |

The replay check needs a baserom on the CI runner (here a private repository fetched with a deploy key, push
events only) and never uploads ROM data, WAVs or captures; a reusing project copies that arrangement with its own
baserom repository.

## Assumptions about the platform layer

| assumption | where | what another game changes |
|---|---|---|
| **F3DEX2** display lists (`F3DEX_GBI_2` encodings; the 32-entry vertex buffer; `G_VTX`, `G_TRI1/2`, `G_MTX` with its stack, `G_MOVEMEM`/`G_MOVEWORD` for lights and viewports) and **L3DEX2** lines, switched by `gSPLoadUcodeL` | `hal_gfx.c`, the generated `gbi.h` | F3DEX or F3DEX_GBI (1.x): other opcodes and argument packing (vertex counts and indices are encoded differently), a 16-entry vertex buffer in older ucodes; F3DLX/F3DLP vary in clipping and precision; Turbo3D, S2DEX (sprites, `gSPObjRectangle`, backgrounds) and custom microcodes need command sets of their own. The walker's structure (state, texture, rectangle and geometry sections) carries over; the opcode table and decoders don't |
| only the commands this game sends are implemented; others are reported and skipped | `hal_gfx.c` | run the game with `SB64_TRACE` and implement what is reported |
| the RDP is not emulated: no TMEM image, coverage, dither, or cycle-exact blender | `hal_gfx.c`, `r_gl.c` | a game that reads back TMEM-dependent effects, uses the framebuffer as a texture, or relies on coverage needs more |
| **libultra 2.0K** structs and call semantics (`OSTask`, `OSMesgQueue`, `OSContPad`, `OSPfs`, VI events) from ultralib's headers | `hal_os.c`, `hal_input.c`, `hal_pak.c`, `hal_stubs.c`, `hal_ai.c` | other 2.0x versions differ in internals the HAL doesn't model; struct layouts the game touches should be checked against the version's ultralib headers (`VERSION=` in ultralib). A game using libultra's own scheduler (`osScCreateScheduler`) or the PI manager differently needs those calls added |
| **n_audio** (the size-optimised audio library): 15 commands, the DMEM offsets of `include/n_libaudio.h`, one stereo 16-bit frame per task | `hal_adsp.c`, `audio.h`, `hal_audio.c` | standard libaudio (`aspMain` with `alAudioFrame`'s command list) uses a different ABI and buffer layout: the decoder, resampler and envelope mixer carry over as DSP routines, the command decoding doesn't. MusyX, Factor 5's or Rare's microcode need their own implementation |
| **KMC GCC data layout**: big-endian 32-bit data with 32-bit offsets in files; signed `char`; `long` 32-bit in SDK headers; libkmc's C runtime (`size_t`, `strcat`'s word scan, `sqrt`'s word order) | `CMakeLists.txt` (`gbi.h` rewrite, flags), `prelude.h`, `hal_libc.c`, the libkmc seams | IDO-built games: `char` is unsigned (`-funsigned-char` then), no libkmc (libultra's or the game's own C routines), and their own builtins; the `gbi.h` rewrite is the same |
| NTSC, 60 retraces a second; the game paces itself by VI swaps | `hal_os.c`, `hal_ai.c` (22050 samples per 60 retraces) | PAL: 50 Hz and the game's rate |
| cooperative threads are enough: no busy-wait on hardware registers, no preemption the game relies on beyond priorities | `hal_os.c` | a game that polls a register in a loop (SP status, a VI counter) needs that register's read to yield to the scheduler |

## Proposed follow-ups

None is done in this lane. Estimates are for one person familiar with the port, including a green `make gate`, the
port build on Linux and the replay check.

1. **A game-hooks header, `port/include/port/game.h`** (about 1 day). Move every game-specific value and hook out
   of the generic files behind one declared boundary: the identity (SHA-1, names, prefix, bundle id), the screen
   and timing, the ROM bounds, the heap sizes, the Controller Pak note, the overlay table, the colour and depth
   image test (`Hal_IsColorImage`, `Hal_IsDepthImage`), the interpolation matrix-matching rule, the extra settings.
   Split `port.h` into the HAL's internal interface and the game hooks. The replay hashes must not change.
2. **A `port/game/` directory** (half a day, after 1). Move the class-3 files (`hal_files.c`, `hal_sound.c`,
   `hal_mem.c`, `disk.h`, `data/`, the FAT/IDX part of `hal_rom.c`, `skip_intro` from `hal_ovl.c`) there, so that
   `port/hal/` holds only reusable code.
3. **One prefix** (half a day). A `PORT_ENV( "ROM" )` helper and a CMake `PORT_NAME` variable, so that the 22
   environment variables, the log name, the data folder and the CMake options follow one definition.
4. **The `G_PORT_*` commands behind an option** (half a day). Keep them, but make the native 2D path and the
   split-screen HUD a documented extension point rather than a fixed part of `hal_gfx.c`.
5. **A command table in `hal_gfx.c`** (2 to 3 days). Dispatch through a per-microcode opcode table, so that an
   F3DEX (1.x) or S2DEX table can be added beside F3DEX2's without touching the state and draw code.
6. **Packaging and replay parameters** (half a day). Read the names, bundle id, icon and README files from one
   file (`port/package/game.conf`), and the replay names from the files present.
7. **A separate repository** (1 to 2 days, after 1 to 3, and a user decision): the generic HAL as its own project
   that a game includes as a submodule, with this port as its first user. This needs a licence decision for the
   port's code.
