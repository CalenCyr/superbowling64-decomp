/*
hal_stubs.c -- the libultra calls the port does not implement yet: each succeeds and does nothing

Stage 1 of docs/porting.md: no window, no sound, no input. The controller calls report one standard controller
on port 1 with nothing pressed and no pak; the serial reads complete at once with the SI event, as the
hardware's interrupt would.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port/prelude.h"

void hal_raise_event( OSEvent event );

/* ===== Boot ===== */

s32 osTvType = OS_TV_NTSC;
OSViMode osViModeTable[56];

void __osInitialize_common( void ) {
}

void __osInitialize_autodetect( void ) {
}

s32 osAfterPreNMI( void ) {
    return 0;
}

/* ===== VI ===== */

void osViSetMode( OSViMode *mode ) {
}

void osViSetSpecialFeatures( u32 func ) {
}

/* ===== Caches: the host's are coherent ===== */

void osInvalDCache( void *vaddr, s32 nbytes ) {
}

void osInvalICache( void *vaddr, s32 nbytes ) {
}

void osWritebackDCache( void *vaddr, s32 nbytes ) {
}

void osWritebackDCacheAll( void ) {
}

/* ===== AI ===== */

s32 osAiSetFrequency( u32 frequency ) {
    return (s32)frequency;
}

s32 osAiSetNextBuffer( void *bufPtr, u32 size ) {
    return 0;
}

u32 osAiGetLength( void ) {
    return 0;
}

u32 osAiGetStatus( void ) {
    return 0;
}

/* ===== The libultra scheduler's client calls (1A7A0's default audio path, which the game replaces) ===== */

static OSMesgQueue hal_scCmdQueue;

void osScAddClient( OSSched *sc, OSScClient *c, OSMesgQueue *msgQ ) {
}

OSMesgQueue *osScGetCmdQ( OSSched *sc ) {
    return &hal_scCmdQueue;
}

/* ===== Controller Pak: none plugged in (the controllers and Rumble Paks are hal_input.c's) ===== */

s32 osPfsInitPak( OSMesgQueue *queue, OSPfs *pfs, s32 channel ) {
    return PFS_ERR_NOPACK;
}

s32 osPfsIsPlug( OSMesgQueue *queue, u8 *pattern ) {
    *pattern = 0;
    return 0;
}

s32 osPfsFindFile( OSPfs *pfs, u16 company_code, u32 game_code, u8 *game_name, u8 *ext_name, s32 *file_no ) {
    return PFS_ERR_NOPACK;
}

s32 osPfsAllocateFile( OSPfs *pfs, u16 company_code, u32 game_code, u8 *game_name, u8 *ext_name, s32 length,
                       s32 *file_no ) {
    return PFS_ERR_NOPACK;
}

s32 osPfsReadWriteFile( OSPfs *pfs, s32 file_no, u8 flag, s32 offset, s32 nbytes, u8 *data_buffer ) {
    return PFS_ERR_NOPACK;
}

s32 osPfsDeleteFile( OSPfs *pfs, u16 company_code, u32 game_code, u8 *game_name, u8 *ext_name ) {
    return PFS_ERR_NOPACK;
}

s32 osPfsFileState( OSPfs *pfs, s32 file_no, OSPfsState *state ) {
    return PFS_ERR_NOPACK;
}

s32 osPfsNumFiles( OSPfs *pfs, s32 *max_files, s32 *files_used ) {
    return PFS_ERR_NOPACK;
}

s32 osPfsFreeBlocks( OSPfs *pfs, s32 *bytes_not_used ) {
    return PFS_ERR_NOPACK;
}

s32 osPfsRepairId( OSPfs *pfs ) {
    return PFS_ERR_NOPACK;
}
