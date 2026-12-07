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
     home folder, or to Applications.
  2. Put your ROM in the folder that holds SB64.app, named rom.z64 (the Japanese one rom.jp.z64). With the app
     in Applications, or in a folder it can't write to, put the ROM in ~/Library/Application Support/sb64/
     instead (Finder: Go > Go to Folder; create the sb64 folder if it isn't there).
  3. The app is not signed or notarized by Apple, so macOS blocks its first launch. Open SB64.app once (macOS
     says it can't verify it; choose Done), then go to System Settings > Privacy & Security, choose
     "Open Anyway" beside the message about SB64 near the bottom, and confirm. After that it opens with a
     double-click.
     (From Terminal, in the folder that holds it: xattr -dr com.apple.quarantine SB64.app removes the download's
     quarantine, and the app then opens without the prompt.)
  Do step 3 after moving the app: macOS runs a quarantined app from a temporary copy, where the ROM beside it
  isn't found. If the ROM can't be found, the app says so and where it looked for it.

Files the game writes (its data folder)
  The folder holding SB64.app, when the game can write there: settings.cfg, input.cfg, saves/ (Controller Pak
  saves), screenshots/ and sb64.log (the game's messages, written anew at each start), unless that is the
  Applications folder. Otherwise they go in ~/Library/Application Support/sb64/. The first lines of sb64.log name the build's commit and the data folder
  chosen.

@KEYS@

Requirements: macOS @MINOS@ or later. SDL3 is inside the app; nothing else needs installing.

This macOS build is tested only in CI (GitHub's macOS 15 runners, with software rendering), not on real Mac
hardware. Report problems with the project's bug report form, with sb64.log attached:
  https://github.com/CalenCyr/superbowling64-decomp/issues/new/choose
Never attach ROM files, saves or other game data.
