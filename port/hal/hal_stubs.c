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

/* ===== Controllers ===== */

static void Hal_ContStatus( OSContStatus *data ) {
    s32 i;

    for ( i = 0; i < MAXCONTROLLERS; i++ ) {
        data[i].type = i == 0 ? CONT_TYPE_NORMAL : 0;
        data[i].status = 0;
        data[i].errno = i == 0 ? 0 : CONT_NO_RESPONSE_ERROR;
    }
}

s32 osContInit( OSMesgQueue *mq, u8 *bitpattern, OSContStatus *data ) {
    *bitpattern = 1;
    Hal_ContStatus( data );
    return 0;
}

s32 osContStartQuery( OSMesgQueue *mq ) {
    hal_raise_event( OS_EVENT_SI );
    return 0;
}

void osContGetQuery( OSContStatus *data ) {
    Hal_ContStatus( data );
}

s32 osContStartReadData( OSMesgQueue *mq ) {
    hal_raise_event( OS_EVENT_SI );
    return 0;
}

/*
Scripted presses on controller 1 for testing, until stage 4's input: SB64_PRESS="start@600,a@900" holds each named
button for HAL_PRESS_RETRACES retraces from the given retrace. Names: a b z l r start up down left right cu cd cl
cr.
*/
#define HAL_PRESS_MAX       32
#define HAL_PRESS_RETRACES  6

static struct {
    u16 button;
    u32 retrace;
} hal_presses[HAL_PRESS_MAX];
static s32 hal_numPresses = -1;             /* -1: SB64_PRESS not read yet */

static void Hal_ReadPresses( void ) {
    static const struct {
        const char *name;
        u16 button;
    } names[] = {
        { "a", A_BUTTON }, { "b", B_BUTTON }, { "z", Z_TRIG }, { "l", L_TRIG }, { "r", R_TRIG },
        { "start", START_BUTTON }, { "up", U_JPAD }, { "down", D_JPAD }, { "left", L_JPAD }, { "right", R_JPAD },
        { "cu", U_CBUTTONS }, { "cd", D_CBUTTONS }, { "cl", L_CBUTTONS }, { "cr", R_CBUTTONS },
    };
    const char *p = getenv( "SB64_PRESS" );
    char name[8];
    u32 retrace;
    s32 n, i;

    hal_numPresses = 0;
    while ( p != NULL && *p != '\0' && hal_numPresses < HAL_PRESS_MAX ) {
        if ( sscanf( p, "%7[a-z]@%u%n", name, &retrace, &n ) != 2 ) {
            fprintf( stderr, "sb64: SB64_PRESS: cannot read \"%s\"\n", p );
            exit( 1 );
        }
        for ( i = 0; i < (s32)( sizeof( names ) / sizeof( names[0] ) ) && strcmp( names[i].name, name ) != 0; i++ ) {
        }
        if ( i == (s32)( sizeof( names ) / sizeof( names[0] ) ) ) {
            fprintf( stderr, "sb64: SB64_PRESS: no button \"%s\"\n", name );
            exit( 1 );
        }
        hal_presses[hal_numPresses].button = names[i].button;
        hal_presses[hal_numPresses++].retrace = retrace;
        p += n;
        if ( *p == ',' ) {
            p++;
        }
    }
}

static u16 Hal_PressedButtons( void ) {
    u32 now = hal_retrace_count();
    u16 buttons = 0;
    s32 i;

    if ( hal_numPresses < 0 ) {
        Hal_ReadPresses();
    }
    for ( i = 0; i < hal_numPresses; i++ ) {
        if ( now >= hal_presses[i].retrace && now < hal_presses[i].retrace + HAL_PRESS_RETRACES ) {
            if ( now == hal_presses[i].retrace ) {
                hal_log( "hal_input: button 0x%04X pressed at retrace %u\n", hal_presses[i].button, now );
            }
            buttons |= hal_presses[i].button;
        }
    }
    return buttons;
}

void osContGetReadData( OSContPad *data ) {
    s32 i;

    for ( i = 0; i < MAXCONTROLLERS; i++ ) {
        data[i].button = i == 0 ? Hal_PressedButtons() : 0;
        data[i].stick_x = 0;
        data[i].stick_y = 0;
        data[i].errno = i == 0 ? 0 : CONT_NO_RESPONSE_ERROR;
    }
}

s32 osContSetCh( u8 ch ) {
    return 0;
}

/* ===== Controller Pak and Rumble Pak: none plugged in ===== */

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

s32 osMotorInit( OSMesgQueue *mq, OSPfs *pfs, int channel ) {
    return PFS_ERR_NOPACK;
}

s32 __osMotorAccess( OSPfs *pfs, s32 flag ) {
    return PFS_ERR_NOPACK;
}
