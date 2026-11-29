/*
hal_stubs.c -- the libultra calls the port does not implement yet: each succeeds and does nothing

Stage 1 of docs/porting.md (the window, the sound, the input and the Controller Pak are in their own files
since).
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

/* ===== The libultra scheduler's client calls (1A7A0's default audio path, which the game replaces) ===== */

static OSMesgQueue hal_scCmdQueue;

void osScAddClient( OSSched *sc, OSScClient *c, OSMesgQueue *msgQ ) {
}

OSMesgQueue *osScGetCmdQ( OSSched *sc ) {
    return &hal_scCmdQueue;
}
