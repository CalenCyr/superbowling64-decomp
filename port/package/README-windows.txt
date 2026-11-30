Super Bowling 64 (native PC port) for Windows (x86_64)
=====================================================

This is a native build of the game's reconstructed source. It does not include the game's data: you need your
own copy of the cartridge as a ROM file, Super Bowling 64 (USA) in big-endian .z64 format,
SHA-1 56937a9e9536af55ebed06480413265848c4a04a.

Running
  1. Unzip this folder anywhere you can write to (not C:\Program Files).
  2. Put your ROM beside sb64.exe and name it rom.z64.
  3. Double-click sb64.exe.
  Or give the ROM's path on the command line: sb64.exe C:\path\to\rom.z64 (or set SB64_ROM).
  Windows SmartScreen may warn about an unsigned program: "More info" > "Run anyway".
  The game opens no console window. Its messages go to sb64.log in its data folder (below), and also to the
  Command Prompt or PowerShell window it is started from. An error that stops the game is shown in a message box.

Files the game writes (its data folder)
  The folder holding sb64.exe, when it can write there: settings.cfg, input.cfg, saves\ (Controller Pak saves),
  screenshots\ and sb64.log (the game's messages, written anew at each start). Otherwise they go in
  %APPDATA%\sb64\.

@KEYS@

Requirements: 64-bit Windows 10 or later and an OpenGL 3.3 driver. Everything else is in this folder.
