/*
hal_audio.c -- the libaudio utility routines the game's synthesizer calls (libultra members in the N64 build)

The heap, list and copy routines are written here from their documented behaviour. The reverb routines
(_init_lpfilter, _doModFunc, alFxParam, alFxParamHdl) are stubs until stage 5 decides their source.
*/

#include "port/prelude.h"
#include "n_libaudio.h"

#define HAL_AL_ALIGN( n )   ( ( (n) + 15 ) & ~15 )

void alHeapInit( ALHeap *hp, u8 *base, s32 len ) {
    u8 *aligned = (u8 *)HAL_AL_ALIGN( (uintptr_t)base );

    hp->base = aligned;
    hp->cur = aligned;
    hp->len = len - (s32)( aligned - base );
    hp->count = 0;
}

void *alHeapDBAlloc( u8 *file, s32 line, ALHeap *hp, s32 num, s32 size ) {
    s32 bytes = HAL_AL_ALIGN( num * size );
    u8 *p = hp->cur;

    if ( hp->cur + bytes > hp->base + hp->len ) {
        hal_log( "hal_audio: audio heap full (%d bytes asked)\n", bytes );
        return NULL;
    }
    hp->cur += bytes;
    hp->count++;
    return p;
}

void alLink( ALLink *element, ALLink *after ) {
    element->next = after->next;
    element->prev = after;
    if ( after->next != NULL ) {
        after->next->prev = element;
    }
    after->next = element;
}

void alUnlink( ALLink *element ) {
    if ( element->next != NULL ) {
        element->next->prev = element->prev;
    }
    if ( element->prev != NULL ) {
        element->prev->next = element->next;
    }
}

void alCopy( void *src, void *dest, s32 len ) {
    __builtin_memmove( dest, src, len );
}

/* reverb: stage 5 */

s32 alFxParam( void *filter, s32 paramID, void *param ) {
    return 0;
}

s32 alFxParamHdl( void *filter, s32 paramID, void *param ) {
    return 0;
}

void _init_lpfilter( ALLowPass *lp ) {
}

f32 _doModFunc( ALDelay *d, s32 count ) {
    return 0.0f;
}
