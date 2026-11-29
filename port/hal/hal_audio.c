/*
hal_audio.c -- the libaudio utility routines the game's synthesizer calls (libultra members in the N64 build)

The heap, list and copy routines are written here from their documented behaviour; the effect's helpers
(_init_lpfilter, _doModFunc, alFxParam, alFxParamHdl) from what the game's effect code (src/19F50.c, src/1CB60.c)
needs of them, to go with this port's pole filter and resampler (hal_adsp.c).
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

/* ===== The effect's helpers ===== */

/* Synth_SetFxPreset's notice that the effect was set up again for its bus: nothing to do */
s32 alFxParam( void *filter, s32 paramID, void *param ) {
    return 0;
}

/* ALFx.paramHdl: the game sets its effect up through Synth_SetupFx and never changes it through this */
s32 alFxParamHdl( void *filter, s32 paramID, void *param ) {
    return 0;
}

/*
A delay line's low-pass for its cutoff fc (1.15): Hal_APoleFilter's y = ( fgain * x + c * y[-1] ) / 0x8000 with
fgain = fc, the share of each new sample, and pole c = 0x7FFF - fc, so that a constant passes unchanged. The
presets give 0x5000 (a pole of 0.375: about -3 dB at 3.5 kHz at 22050 Hz).
*/
void _init_lpfilter( ALLowPass *lp ) {
    s32 i;

    lp->fgain = lp->fc;
    lp->fcvec.fccoef[0] = 0x7FFF - lp->fc;
    for ( i = 1; i < 16; i++ ) {
        lp->fcvec.fccoef[i] = 0;
    }
    lp->first = TRUE;
}

/*
A modulated delay line's change of length over the next count samples, in units Synth_ReadDelayLine divides by
the line's length to get the reading pitch: 1 - change / count samples. The length swings by d->rsgain samples
either way on a triangle whose phase d->rsval advances d->rsinc per sample over a period of N_FX_RANGE.
*/
f32 _doModFunc( ALDelay *d, s32 count ) {
    f32 before = d->rsval;
    f32 after = before + d->rsinc * count;
    f32 length = (f32)( d->output - d->input );

    while ( after >= N_FX_RANGE ) {
        after -= N_FX_RANGE;
    }
    d->rsval = after;
    /* triangle( p ): -1 at 0, 1 at N_FX_RANGE / 2, -1 at N_FX_RANGE */
#define HAL_TRIANGLE( p )   ( (p) < N_FX_RANGE / 2 ? 4.0f * (p) / N_FX_RANGE - 1.0f : 3.0f - 4.0f * (p) / N_FX_RANGE )
    return d->rsgain * ( HAL_TRIANGLE( after ) - HAL_TRIANGLE( before ) ) * length / count;
#undef HAL_TRIANGLE
}
