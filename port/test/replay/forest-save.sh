#!/bin/sh
# forest-save.sh <file>: writes the Controller Pak save the forest replay starts with (replay.sh), a port save note
# (port/hal/hal_pak.c: NBWE-port<n>.bin, the game's 0x100-byte saveData_t in the cartridge's big-endian layout).
# It is the save the game makes at boot (Boot_Main, src/1060.c), every field at its default, but with every
# character, and so every lane, unlocked, so the replay can pick the forest lane. The layout is saveData_t and
# playerRecord_t (include/boot.h); the checksum is Save_Checksum's (src/12260.c), which the game checks when it
# reads the note (opcode). No save file is committed: replays generate theirs (docs/porting.md, "Decisions").
# POSIX sh and printf only: Linux, macOS, MSYS2.
set -eu

[ $# -eq 1 ] || { echo "usage: $0 <file>" >&2; exit 2; }

# the note's bytes after the checksum word, as decimal numbers, appended big-endian
body=
u8()  { body="$body $1"; }
u16() { u8 $(( ($1 >> 8) & 255 )); u8 $(( $1 & 255 )); }
u32() { u16 $(( ($1 >> 16) & 65535 )); u16 $(( $1 & 65535 )); }
fill() { n=$1; while [ "$n" -gt 0 ]; do u8 "$2"; n=$((n - 1)); done; }  # fill <count> <byte>

# 0x04 unlocks: bits 0-7, one per character of gscode's character menu (game_stage 0-7: a character and its lane),
# all set (the game's default, 3, has the first two). Bit 8 (a finished game's message shown, RS_StartMode0; read
# as ga_steerBall) and bit 9 (a perfect game's message shown; read as ga_earlyCommit) stay clear, as at boot.
u32 0xFF

# 0x08 records[4], one playerRecord_t (0x1C bytes) each, as Boot_Main clears them: no games played
i=0
while [ $i -lt 4 ]; do
    fill 12 0xFF    # 0x00 name[6]: no name (0xFF bytes; a name's characters end with 0xFFFF)
    u8 0            # 0x0C games played
    u8 0            # 0x0D (alignment of total; zero, as Boot_Main's memset leaves it)
    u16 0           # 0x0E total of the scores
    u16 0           # 0x10 highest score
    u16 300         # 0x12 lowest score: 300 before the first game
    u16 0           # 0x14 strikes
    u16 0           # 0x16 spares
    u16 0           # 0x18 splits
    u16 0           # 0x1A unk_1A (unused; zero)
    i=$((i + 1))
done

# 0x78 the options, at their boot defaults
u8 1                # 0x78 difficulty: 1 of 0-2
u8 1                # 0x79 music: BGM on
u8 2                # 0x7A musicVolume: 2 of 0-4
u8 1                # 0x7B rumble: use the Rumble Pak
fill $((0x100 - 0x7C)) 0    # 0x7C unk_7C, to the end of the note: unused by the game; zero (cleared at boot)

# 0x00 checksum: Save_Checksum, the sum of bytes 0x04-0xFF as a signed 32-bit word (here 0x3188)
sum=0
for b in $body; do sum=$((sum + b)); done

rest=$body body=
u32 "$sum"
[ $(echo $body $rest | wc -w) -eq 256 ] || { echo "$0: the note is not 0x100 bytes" >&2; exit 1; }

# the note: one printf of octal escapes (POSIX printf has no hex escapes)
format=
for b in $body $rest; do format="$format\\$(printf %o "$b")"; done
printf "$format" > "$1"
