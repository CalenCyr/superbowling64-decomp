Super Bowling 64 (native PC port) for Linux (x86_64)
===================================================

This is a native build of the game's reconstructed source. It does not include the game's data: you need your
own copy of the cartridge as a ROM file in big-endian .z64 format, of either version:
  Super Bowling 64 (USA)    rom.z64      SHA-1 56937a9e9536af55ebed06480413265848c4a04a
  Super Bowling (Japan)     rom.jp.z64   SHA-1 faa5ffdffec1fa56125130becb6e150032c6923e
The game tells the two apart by their contents and plays the one it finds. When both are there it plays the US
one, unless settings.cfg says rom = jp. A ROM given on the command line (or in SB64_ROM) is played whatever its name.

Requirements
  SDL3 (3.2 or later) and OpenGL 3.3, from your distribution:
    Fedora:          sudo dnf install SDL3
    Debian/Ubuntu:   sudo apt install libsdl3-0     (Debian 13, Ubuntu 25.04 and later)
    Arch:            sudo pacman -S sdl3
  The executable was built on Fedora (glibc @GLIBC@ or later needed).

Running
  1. Unpack this folder anywhere you can write to.
  2. Put your ROM beside sb64, named rom.z64 (the Japanese one rom.jp.z64). Keep sb64-us.so and sb64-jp.so,
     the game of each version, beside sb64.
  3. Run ./sb64 (or ./sb64 /path/to/rom.z64, or set SB64_ROM).

Files the game writes (its data folder)
  The folder holding sb64, when it can write there: settings.cfg, input.cfg, saves/ (Controller Pak saves),
  screenshots/ and sb64.log (the game's messages, written anew at each start). Otherwise they go in
  ~/.local/share/sb64/.

@KEYS@
