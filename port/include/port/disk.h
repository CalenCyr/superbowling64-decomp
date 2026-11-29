/*
disk.h -- the disk layouts of the game's data files, as the ROM holds them: big-endian, with 32-bit offsets or
N64 addresses where the runtime types (include/filecache.h, sprite.h, structs.h, ...) hold pointers

Each *_disk_t is read only by the converters (port/hal/hal_files.c, hal_sound.c), which build the runtime type
the game already uses, in native byte order with host pointers, once, when the file is loaded. Fields are fixed
width; the offsets are the file's. A field named off* is an offset from the start of the object that holds it.
*/

#ifndef PORT_DISK_H
#define PORT_DISK_H

#include "common.h"

/* ===== File cache (unit BEF0) ===== */

/* An image file (fileImage_t, sprite.h). The palette is RGBA5551 words; the pixels are bytes. */
typedef struct {
    /* 0x00 */ u32 type;            /* IMAGE_CI4 or IMAGE_CI8 */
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
   offLight is bytes; offImage (unk_50) is the background image when flags has bit 1 (C650's Scene_Draw), else the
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

/* ===== KNSTATICSYS (main's boot load into boot_staticFile) ===== */

#define KNSTATIC_VRAM       0x8010A250  /* where the N64 loads it: the address its G_MOVEMEM command names */
#define KNSTATIC_SIZE       0x100
#define KNSTATIC_VIEWPORT   0x40        /* a Vp: 8 s16 */
#define KNSTATIC_RSPINIT    0x50        /* display list of 8-byte commands, to KNSTATIC_RDPINIT */
#define KNSTATIC_RDPINIT    0x78        /* display list, to the end of the file */

#endif
