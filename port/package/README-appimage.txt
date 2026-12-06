Super Bowling 64 (native PC port) for Linux (x86_64, AppImage)
==============================================================

This is a native build of the game's reconstructed source. It does not include the game's data: you need your
own copy of the cartridge as a ROM file in big-endian .z64 format, of either version:
  Super Bowling 64 (USA)    rom.z64      SHA-1 56937a9e9536af55ebed06480413265848c4a04a
  Super Bowling (Japan)     rom.jp.z64   SHA-1 faa5ffdffec1fa56125130becb6e150032c6923e
The game tells the two apart by their contents and plays the one it finds. When both are there it plays the US
one, unless settings.cfg says rom = jp. A ROM given on the command line (or in SB64_ROM) is played whatever its name.

Running
  1. Put sb64-linux-x86_64.AppImage in a folder of its own that you can write to, for example
     ~/Games/SuperBowling64/.
  2. Put your ROM in the same folder, named rom.z64 (the Japanese one rom.jp.z64).
  3. Make the AppImage executable (chmod +x sb64-linux-x86_64.AppImage, or the file's Properties >
     Permissions > "Allow executing file as program") and run it (double-click, or
     ./sb64-linux-x86_64.AppImage; a ROM elsewhere: ./sb64-linux-x86_64.AppImage /path/to/rom.z64, or set SB64_ROM).
  If the ROM can't be found, the game says so in a message box.
  Without FUSE (some containers and minimal systems), run ./sb64-linux-x86_64.AppImage --appimage-extract-and-run.

Steam Deck (and other Steam setups)
  1. In Desktop Mode, put the AppImage and rom.z64 (or rom.jp.z64) in one folder, for example /home/deck/Games/SuperBowling64/.
  2. Make the AppImage executable: right-click it in Dolphin > Properties > Permissions > "Is executable"
     (or chmod +x in Konsole).
  3. In Steam (Desktop Mode): Games > Add a Non-Steam Game to My Library > Browse > the AppImage > Add Selected
     Programs. It then starts from Steam, in Game Mode too.
  The Deck's controls (and any controller Steam knows) reach the game as a gamepad through Steam Input; the
  default Steam Input layout ("Gamepad") is the one to use. The window fills the screen in Game Mode; for
  fullscreen in Desktop Mode use Alt+Return, or fullscreen = 1 in settings.cfg. To quit, click both sticks
  (L3+R3) together, or use Exit Game in Steam's menu.

Files the game writes (its data folder)
  The folder holding the AppImage, when the game can write there: settings.cfg, input.cfg, saves/ (Controller
  Pak saves), screenshots/ and sb64.log (the game's messages, written anew at each start). Otherwise they go in
  ~/.local/share/sb64/. The game also looks for rom.z64 and rom.jp.z64 there.

@KEYS@

Requirements: an x86_64 Linux with glibc @GLIBC@ or later (Ubuntu 22.04, Debian 12, Fedora 36, SteamOS 3 and
later) and an OpenGL 3.3 driver (Mesa or the vendor's). SDL3 is inside the AppImage; nothing else needs
installing.
