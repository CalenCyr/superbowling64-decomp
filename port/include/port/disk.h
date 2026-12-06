/*
disk.h -- the disk layouts of the game's data files, as the ROM holds them: big-endian, with 32-bit offsets or
N64 addresses where the runtime types (include/filecache.h, sprite.h, structs.h, ...) hold pointers

Each *_disk_t is read only by the converters (port/game/hal_files.c, port/hal/hal_sound.c), which build the runtime type
the game already uses, in native byte order with host pointers, once, when the file is loaded. Fields are fixed
width; the offsets are the file's. A field named off* is an offset from the start of the object that holds it.
*/

#ifndef PORT_DISK_H
#define PORT_DISK_H

#include "common.h"

/* ===== Reading the disk layouts ===== */

static inline u32 Disk_Be32( const void *p ) {
    const u8 *b = p;

    return ( (u32)b[0] << 24 ) | ( (u32)b[1] << 16 ) | ( (u32)b[2] << 8 ) | b[3];
}

static inline u16 Disk_Be16( const void *p ) {
    const u8 *b = p;

    return (u16)( ( b[0] << 8 ) | b[1] );
}

static inline f32 Disk_BeF32( const void *p ) {
    u32 w = Disk_Be32( p );
    f32 f;

    __builtin_memcpy( &f, &w, sizeof( f ) );
    return f;
}

/* count big-endian words (halfwords) at p to host order, in place */
static inline void Disk_Swap32( void *p, u32 count ) {
    u32 *w = p;
    u32 i;

    for ( i = 0; i < count; i++ ) {
        w[i] = Disk_Be32( &w[i] );
    }
}

static inline void Disk_Swap16( void *p, u32 count ) {
    u16 *h = p;
    u32 i;

    for ( i = 0; i < count; i++ ) {
        h[i] = Disk_Be16( &h[i] );
    }
}

/* ===== File cache (unit BEF0) ===== */

/* An image file (fileImage_t, sprite.h). The palette is RGBA5551 words; the pixels are bytes. */
#define IMAGE_DISK_RGBA16   2       /* fileImage_disk_t.type: no palette, width * height RGBA5551 words: the
                                       textures gacode puts in materials' texels (unkImage_t, GA_LoadLanePalettes) */

typedef struct {
    /* 0x00 */ u32 type;            /* IMAGE_CI4, IMAGE_CI8 or IMAGE_DISK_RGBA16 */
    /* 0x04 */ u32 width;
    /* 0x08 */ u32 height;
    /* 0x0C */ u32 unk_0C;          /* 0 in every image */
    /* 0x10 */ u8 data[1];          /* 16 or 256 palette words, then the pixels in Draw_CiImage's column strips */
} fileImage_disk_t;

/* FILE_TYPE1: a model (fileType1_t) */
typedef struct {
    /* 0x00 */ u32 numParts;
    /* 0x04 */ u32 off04;           /* unk_04: the end of the file in every model */
    /* 0x08 */ u32 offParts[1];     /* numParts fileType1Part_t, which hold no pointers */
} fileType1_disk_t;

/* fileType1Part_t as stored (the same fields, big-endian) */
typedef struct {
    /* 0x00 */ u32 flags;
    /* 0x04 */ s32 parent;
    /* 0x08 */ u32 rot[3];          /* f32 */
    /* 0x14 */ u32 trans[3];        /* f32 */
    /* 0x20 */ u32 scale[3];        /* f32 */
    /* 0x2C */ u16 layer;
    /* 0x2E */ s16 numRefs;
    /* 0x30 */ u16 refs[1][2];      /* numRefs pairs: mesh, material */
} fileType1Part_disk_t;

/* A mesh (fileRefA_t): numVerts Vtx at offVerts, model commands of 8 bytes at offCmds (Obj_ConvertModel) */
typedef struct {
    /* 0x00 */ u16 numVerts;
    /* 0x02 */ u8 unk_02[0x02];
    /* 0x04 */ u32 offVerts;
    /* 0x08 */ u32 offCmds;
} fileRefA_disk_t;

/* Vtx as stored */
typedef struct {
    /* 0x00 */ s16 ob[3];
    /* 0x06 */ u16 flag;
    /* 0x08 */ s16 tc[2];
    /* 0x0C */ u8 cn[4];
} vtx_disk_t;

/* A material (fileRefB_t): the colours and combiner are bytes */
typedef struct {
    /* 0x00 */ u32 flags;
    /* 0x04 */ u8 bytes04[0x20];    /* prim, env, combine, width ... wrap2: copied as they are */
    /* 0x24 */ u16 scroll[2];
    /* 0x28 */ u8 unk_28[0x04];
    /* 0x2C */ u32 offPalette;
    /* 0x30 */ u32 offTexels;
    /* 0x34 */ u32 offPalette2;
    /* 0x38 */ u32 offTexels2;
} fileRefB_disk_t;

/* FILE_TYPE2: an animation (fileType2_t). masks (u16) run from offMasks to offData, the floats to the end. */
typedef struct {
    /* 0x00 */ u32 numFrames;
    /* 0x04 */ u8 unk_04[0x04];
    /* 0x08 */ u32 numJoints;
    /* 0x0C */ u32 frameSize;
    /* 0x10 */ u32 offMasks;
    /* 0x14 */ u32 offData;
} fileType2_disk_t;

/* FILE_TYPE3: a camera path (fileType3_t). The frames' floats run from offFrames to offLight; the Lights1 at
   offLight is bytes; offImage (image) is the background image when flags has bit 1 (C650's Scene_Draw), else the
   end of the file. */
typedef struct {
    /* 0x00 */ u32 numFrames;
    /* 0x04 */ u8 unk_04[0x04];
    /* 0x08 */ u32 fovy;            /* f32 */
    /* 0x0C */ u16 frameSize;
    /* 0x0E */ u8 unk_0E[0x02];
    /* 0x10 */ u16 eyeMask;
    /* 0x12 */ u16 upPointMask;
    /* 0x14 */ u32 at[3];           /* f32 */
    /* 0x20 */ u32 eye[3];          /* f32 */
    /* 0x2C */ u32 upPoint[3];      /* f32 */
    /* 0x38 */ u32 flags;
    /* 0x3C */ u32 fogColor;
    /* 0x40 */ u16 fogFar;
    /* 0x42 */ u16 fogNear;
    /* 0x44 */ u32 clearColor;
    /* 0x48 */ u32 offFrames;
    /* 0x4C */ u32 offLight;
    /* 0x50 */ u32 offImage;
} fileType3_disk_t;                 /* size 0x54 */

#define FILE3_IMAGE         2       /* fileType3_disk_t.flags: offImage is a background image */

/* ===== KNSTATICSYS (main's boot load into knstatic_VRAM) ===== */

#define KNSTATIC_VRAM       ( port_version->knstaticVram )  /* where the N64 loads it: the address its G_MOVEMEM
                                                       command names (the HAL's; port/include/port/version.h) */
#define KNSTATIC_SIZE       0x100
#define KNSTATIC_VIEWPORT   0x40        /* a Vp: 8 s16 */
#define KNSTATIC_RSPINIT    0x50        /* display list of 8-byte commands, to KNSTATIC_RDPINIT */
#define KNSTATIC_RDPINIT    0x78        /* display list, to the end of the file */

/* ===== Sound (units 12C70, 166B0) ===== */

/* A wave bank (waveBank_t): the BGMPTR and SEPTR files. The three offsets are from the file's start. */
typedef struct {
    /* 0x00 */ u8 magic[0x10];      /* "N64 PtrTablesV2" */
    /* 0x10 */ s32 flags;
    /* 0x14 */ u8 unk_14[0x20 - 0x14];
    /* 0x20 */ s32 numWaves;
    /* 0x24 */ u32 offTuneDigits;   /* numWaves bytes */
    /* 0x28 */ u32 offTunes;        /* numWaves words: the tune's byte first (waveTune_t.raw) */
    /* 0x2C */ u32 offWaves;        /* numWaves offsets of waveTable_disk_t */
} waveBank_disk_t;

/* ALWaveTable (PR/libaudio.h) as stored. loop is an ALADPCMloop (an ALRawLoop for AL_RAW16_WAVE), book an
   ALADPCMBook; both hold no pointers and are converted in place. */
typedef struct {
    /* 0x00 */ u32 base;            /* the samples: an offset into the bank's ROM segment, or tagged 0xFF000000 */
    /* 0x04 */ s32 len;
    /* 0x08 */ u8 type;             /* AL_ADPCM_WAVE, AL_RAW16_WAVE */
    /* 0x09 */ u8 flags;            /* 0 until Snd_RelocateWaveBank patches it */
    /* 0x0A */ u8 pad[2];
    /* 0x0C */ u32 offLoop;         /* 0: none */
    /* 0x10 */ u32 offBook;         /* AL_ADPCM_WAVE */
} waveTable_disk_t;                 /* size 0x14 */

/* An SE table (seTable_t): the BFX file */
typedef struct {
    /* 0x00 */ u32 offCmds;         /* the effect's command stream (bytes) */
    /* 0x04 */ s32 priority;
} seEntry_disk_t;

typedef struct {
    /* 0x00 */ s32 numEntries;
    /* 0x04 */ s32 unk_04;
    /* 0x08 */ s32 numPrograms;
    /* 0x0C */ s32 flags;
    /* 0x10 */ u32 waveBank;        /* 0 */
    /* 0x14 */ u32 offPrograms;     /* u16 words, to the end of the file */
    /* 0x18 */ seEntry_disk_t entries[1];
} seTable_disk_t;

/* A BGM sequence (seqHeader_t): str files 0xB5F-0xB72. Offsets are from the file's start, 0: none. */
typedef struct {
    /* 0x00 */ s32 unk_00;
    /* 0x04 */ s32 numTracks;
    /* 0x08 */ s32 numPrograms;
    /* 0x0C */ u32 offTrackCmds;    /* numTracks offsets of byte streams */
    /* 0x10 */ u32 offTrackVolStreams;
    /* 0x14 */ u32 offTrackBendStreams;
    /* 0x18 */ u32 offEnvelopes;    /* envelope_t, bytes */
    /* 0x1C */ u32 offDrumMaps;     /* drumEntry_t: two u16, two u8 */
    /* 0x20 */ u32 offPrograms;     /* u16 */
    /* 0x24 */ u32 offMasterCmds;   /* byte stream */
    /* 0x28 */ s32 relocated;       /* 0 */
} seqHeader_disk_t;                 /* size 0x2C */

#endif
