#ifndef FAT_H
#define FAT_H

/* fat.h -- the BW64FAT file table and the ROM file loader (unit 3AD0) */

#include "common.h"

#define FAT_NAME_LEN    11          /* 8.3 name without the dot */
#define FAT_DMA_CHUNK   0x2000      /* bytes per ROM DMA */
#define FAT_NUM_ENTRIES 16          /* the table's 15 files and the NULL entry that ends it */

/* One file of the table. */
typedef struct {
    /* 0x00 */ u8 *name;            /* FAT_NAME_LEN characters; NULL ends the table */
    /* 0x04 */ u32 romStart;
    /* 0x08 */ u32 romEnd;
    /* 0x0C */ u32 unk_0C;
} FatEntry;

/* The BW64FAT file (ROM 0x3C2A0, the fat segment), which boot loads to fat_table, where it is linked. */
typedef struct {
    /* 0x000 */ u8 magic[8];        /* "BW64FAT" */
    /* 0x008 */ FatEntry entries[FAT_NUM_ENTRIES];
} FatTable;

extern FatTable fat_table;          /* the BW64FAT file */
#ifndef TARGET_NATIVE  /* the native port defines them as constants (port/include/port/native.h) */
extern u8 fat_ROM_START[];          /* linker: ROM address of the fat segment */
extern u8 fat_ROM_END[];
extern u8 knstatic_ROM_START[];     /* linker: ROM address of the knstatic segment (the KNSTATICSYS file) */
extern u8 knstatic_ROM_END[];
/* linker: ROM bounds of the other segments the table lists (str's, bgmwbk's and sewbk's starts are declared in
   archive.h and gamesnd.h) */
extern u8 gacode_ROM_START[];
extern u8 gacode_ROM_END[];
extern u8 rscode_ROM_START[];
extern u8 rscode_ROM_END[];
extern u8 gscode_ROM_START[];
extern u8 gscode_ROM_END[];
extern u8 cacode_ROM_START[];
extern u8 cacode_ROM_END[];
extern u8 pvcode_ROM_START[];
extern u8 pvcode_ROM_END[];
extern u8 mgcode_ROM_START[];
extern u8 mgcode_ROM_END[];
extern u8 opcode_ROM_START[];
extern u8 opcode_ROM_END[];
extern u8 idx_ROM_START[];
extern u8 idx_ROM_END[];
extern u8 str_ROM_END[];
extern u8 bgmwbk_ROM_END[];
extern u8 bgmptr_ROM_START[];
extern u8 bgmptr_ROM_END[];
extern u8 sewbk_ROM_END[];
extern u8 septr_ROM_START[];
extern u8 septr_ROM_END[];
extern u8 bfx_ROM_START[];
extern u8 bfx_ROM_END[];
#endif

s16 FAT_FindFile( u8 *name );
s32 FAT_ReadFile( u8 *name, void *dst, s32 size, u32 offset );
s32 FAT_GetFileSize( u8 *name );

#endif
