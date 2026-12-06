A native PC build of **Super Bowling 64** (Nintendo 64, USA and Japan), for Windows and Linux (including the Steam Deck).

It is built from this repository's matching decompilation: the game's C source, reconstructed so that the original compiler turns it back into the retail ROM byte for byte, compiled for a PC with a new platform layer (SDL3 and OpenGL 3.3) in place of the N64's hardware and SDK. The game's own code runs natively; the N64 is not emulated.

**No game data is included.** You need your own legally obtained copy of the cartridge as a ROM file, big-endian `.z64`, of either version:

| ROM | file name | SHA-1 |
|---|---|---|
| Super Bowling 64 (USA) | `rom.z64` | `56937a9e9536af55ebed06480413265848c4a04a` |
| Super Bowling (Japan) | `rom.jp.z64` | `faa5ffdffec1fa56125130becb6e150032c6923e` |

One program runs both: it checks the ROM's hash at start, plays the version it is, and says so in a message box when the ROM is missing or neither. With both ROMs beside it, it plays the US one unless `settings.cfg` says `rom = jp`; a ROM given on the command line (or in `SB64_ROM`) is played whatever its name.

Version @VERSION@, built from commit @COMMIT@ by CI run @RUN_URL@.

## Downloads

| file | for |
|---|---|
| `sb64-windows-x64.zip` | Windows 10 or later, 64-bit |
| `sb64-linux-x86_64.AppImage` | Linux desktops and the Steam Deck (x86_64) |
| `SHA256SUMS.txt` | the SHA-256 of both |

Each package carries a `README.txt` with these instructions (the Windows zip beside `sb64.exe`; the AppImage at `usr/share/doc/sb64/README.txt` inside it).

## Quick start

### Windows

1. Unzip `sb64-windows-x64.zip` anywhere you can write to (not `C:\Program Files`).
2. Put your ROM beside `sb64.exe`, named `rom.z64` (the Japanese one `rom.jp.z64`).
3. Double-click `sb64.exe`. The program is not signed: if SmartScreen warns, choose "More info" > "Run anyway".

You can also give the ROM's path on the command line (`sb64.exe C:\path\to\rom.z64`) or in `SB64_ROM`.

### Linux desktop

1. Put `sb64-linux-x86_64.AppImage` in a folder of its own that you can write to, for example `~/Games/SuperBowling64/`.
2. Put your ROM in the same folder, named `rom.z64` (the Japanese one `rom.jp.z64`).
3. Make the AppImage executable (`chmod +x sb64-linux-x86_64.AppImage`, or the file's Properties > Permissions) and run it (double-click, or `./sb64-linux-x86_64.AppImage`; a ROM elsewhere: `./sb64-linux-x86_64.AppImage /path/to/rom.z64`, or set `SB64_ROM`).

Without FUSE (some containers and minimal systems), run `./sb64-linux-x86_64.AppImage --appimage-extract-and-run`.

### Steam Deck

1. In Desktop Mode, put the AppImage and `rom.z64` in one folder, for example `/home/deck/Games/SuperBowling64/`.
2. Make the AppImage executable: right-click it in Dolphin > Properties > Permissions > "Is executable" (or `chmod +x` in Konsole).
3. In Steam (Desktop Mode): Games > Add a Non-Steam Game to My Library > Browse > the AppImage > Add Selected Programs. It then starts from Steam, in Game Mode too.

The Deck's controls (and any controller Steam knows) reach the game as a gamepad through Steam Input; use the default Steam Input layout ("Gamepad"). The window fills the screen in Game Mode; in Desktop Mode, Alt+Return toggles fullscreen.

## Requirements

- **Windows:** 64-bit Windows 10 or later and an OpenGL 3.3 driver. Everything else is in the zip.
- **Linux:** x86_64 with glibc @GLIBC@ or later (Ubuntu 22.04, Debian 12, Fedora 36, SteamOS 3 and later) and an OpenGL 3.3 driver (Mesa or the vendor's). SDL3 is inside the AppImage; nothing else needs installing.

## Controls

```
@KEYS@
```

(On Windows the fullscreen key is Alt+Enter.)

## Settings, saves and the log

The game keeps its files in its data folder: the folder holding `sb64.exe` or the AppImage, when the game can write there. Otherwise they go in `%APPDATA%\sb64\` (Windows) or `~/.local/share/sb64/` (Linux). The data folder holds:

- `settings.cfg` (display and other options) and `input.cfg` (key and gamepad bindings), written with their defaults on the first run;
- `saves/`, the Controller Pak saves;
- `screenshots/` (F12);
- `sb64.log`, the game's messages, written anew at each start. Its first line names the commit the build came from; please attach it to a bug report.

The game also looks for `rom.z64` and `rom.jp.z64` in the data folder.

## Known limitations

- Windows and Linux only. The macOS builds are made and tested in CI, but are not released.
- Only the two ROMs above are supported (the JP ROM is revision 0, NBWJ). The CI replays play the US ROM, and the JP ROM where CI has it.
- The programs are not signed (Windows SmartScreen warns on the first run).
- What has been tested: CI builds every package from this commit and runs it from the unpacked package with a ROM beside it (60 seconds of the attract mode, then two scripted replays of play, each run twice and compared with the expected frames, frame timing and sound): the Windows zip on a Windows Server runner with Mesa's software OpenGL, and the AppImage in Fedora 43 and Arch Linux containers with software OpenGL. The Steam Deck instructions have not been tried on real Steam Deck hardware.
- The CI replays play with scripted keyboard input; gamepads and rumble are not tested in CI.

## Licences

The project's own work (its tools, the port's platform layer, packaging and documentation) is dedicated to the public domain under CC0 1.0. The reconstructed game code is not: the rights in Super Bowling 64 stay with their owners. Each package has a `licenses` folder (the Windows zip beside `sb64.exe`; the AppImage at `usr/share/doc/sb64/licenses/` inside it) with the project's `LICENSE.txt` and `NOTICE.txt`, which says exactly what CC0 covers, and the licences of what the package bundles: SDL3 (zlib), and in the Windows zip GNU libiconv (LGPL 2.1 or later) and the mingw-w64 runtime. `THIRD-PARTY-NOTICES.txt` there names each one's version and where its source is.

## Checksums

```
@SHA256SUMS@
```

Check a download with `sha256sum -c SHA256SUMS.txt --ignore-missing` (Linux) or `Get-FileHash sb64-windows-x64.zip` (PowerShell).

---

This project is not affiliated with or endorsed by Nintendo or the game's publisher. All trademarks belong to their owners.
