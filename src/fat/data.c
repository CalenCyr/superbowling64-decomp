/* data.c -- fat: the BW64FAT file table (no functions)

   The fat segment is this one object, linked at 0x8010A080, where main loads it at boot. Each entry's ROM bounds are
   the linker's bounds of the segment that holds the file; gcc puts the name strings in .rodata, after the table,
   in reverse order. */

#include "common.h"
#include "fat.h"
#include "archive.h"
#include "gamesnd.h"

FatTable fat_table = {
    "BW64FAT",
    {
        { "GACODE  SYS", (u32)gacode_ROM_START, (u32)gacode_ROM_END, 0 },
        { "RSCODE  SYS", (u32)rscode_ROM_START, (u32)rscode_ROM_END, 0 },
        { "GSCODE  SYS", (u32)gscode_ROM_START, (u32)gscode_ROM_END, 0 },
        { "CACODE  SYS", (u32)cacode_ROM_START, (u32)cacode_ROM_END, 0 },
        { "PVCODE  SYS", (u32)pvcode_ROM_START, (u32)pvcode_ROM_END, 0 },
        { "MGCODE  SYS", (u32)mgcode_ROM_START, (u32)mgcode_ROM_END, 0 },
        { "OPCODE  SYS", (u32)opcode_ROM_START, (u32)opcode_ROM_END, 0 },
        { "KNSTATICSYS", (u32)knstatic_ROM_START, (u32)knstatic_ROM_END, 0 },
        { "IDX     SYS", (u32)idx_ROM_START, (u32)idx_ROM_END, 0 },
        { "STR     SYS", (u32)str_ROM_START, (u32)str_ROM_END, 0 },
        { "BGMWBK  SYS", (u32)bgmwbk_ROM_START, (u32)bgmwbk_ROM_END, 0 },
        { "BGMPTR  SYS", (u32)bgmptr_ROM_START, (u32)bgmptr_ROM_END, 0 },
        { "SEWBK   SYS", (u32)sewbk_ROM_START, (u32)sewbk_ROM_END, 0 },
        { "SEPTR   SYS", (u32)septr_ROM_START, (u32)septr_ROM_END, 0 },
        { "BFX     SYS", (u32)bfx_ROM_START, (u32)bfx_ROM_END, 0 },
        { NULL, 0, 0, 0 },
    },
};
