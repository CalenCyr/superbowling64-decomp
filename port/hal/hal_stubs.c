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

/* JP's game is built against libultra 2.0J's declarations, where osInitialize is a function, not 2.0K's macro over
   the two above (the HAL is built against 2.0K's: libultra.h without VERSION_JP) */
#undef osInitialize
void osInitialize( void );
void osInitialize( void ) {
}

/* JP's assert() calls (ultralib's assert.h: the expression's text is always "EX"; file is the source file's path).
   The retail JP ROM links the _FINALROM __assert, which prints nothing and returns, so the game goes on past a
   failed assert; so does the port, after a message naming the assert (each one once, so that a failure in a loop
   does not flood the log). */
void __assert( const char *exp, const char *file, int line ) {
    static struct { const char *file; int line; } reported[16];
    const char *name = file;
    const char *p;
    int i;

    for ( i = 0; i < (int)( sizeof( reported ) / sizeof( reported[0] ) ) && reported[i].file != NULL; i++ ) {
        if ( reported[i].line == line && strcmp( reported[i].file, file ) == 0 ) {
            return;
        }
    }
    if ( i < (int)( sizeof( reported ) / sizeof( reported[0] ) ) ) {
        reported[i].file = file;
        reported[i].line = line;
    }
    for ( p = file; *p != '\0'; p++ ) {
        if ( *p == '/' || *p == '\\' ) {
            name = p + 1;
        }
    }
    hal_print( "sb64: the game's assert failed at %s:%d (\"%s\"); the retail game goes on, and so does the port\n", name,
               line, exp );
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
