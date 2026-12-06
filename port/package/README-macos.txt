Super Bowling 64 (native PC port) for macOS (@ARCH@)
===================================================

This is a native build of the game's reconstructed source. It does not include the game's data: you need your
own copy of the cartridge as a ROM file in big-endian .z64 format, of either version:
  Super Bowling 64 (USA)    rom.z64      SHA-1 56937a9e9536af55ebed06480413265848c4a04a
  Super Bowling (Japan)     rom.jp.z64   SHA-1 faa5ffdffec1fa56125130becb6e150032c6923e
The game tells the two apart by their contents and plays the one it finds. When both are there it plays the US
one, unless settings.cfg says rom = jp. A ROM given on the command line (or in SB64_ROM) is played whatever its name.

Running
  1. Move SB64.app (with Finder) to a folder of your own, for example a "Super Bowling 64" folder in your
     home folder or in Applications.
  2. Put your ROM in the folder that holds SB64.app, named rom.z64 (the Japanese one rom.jp.z64). If you would
     rather keep the app in Applications, put it in ~/Library/Application Support/sb64/ instead.
  3. The app is not notarized by Apple. The first time, Control-click (or right-click) SB64.app and choose
     Open, then Open again in the dialog. On macOS 15 and later, if there is no Open button: try to open the
     app once, then System Settings > Privacy & Security > "Open Anyway".
     (From Terminal, xattr -dr com.apple.quarantine SB64.app does the same.)
  If the ROM can't be found, the app says so and where it looked for it.

Files the game writes (its data folder)
  The folder holding SB64.app, when the game can write there: settings.cfg, input.cfg, saves/ (Controller Pak
  saves), screenshots/ and sb64.log (the game's messages, written anew at each start). Otherwise (for example in
  /Applications) they go in ~/Library/Application Support/sb64/.

@KEYS@

Requirements: macOS @MINOS@ or later. SDL3 is inside the app; nothing else needs installing.
