/*
hal_adsp.c -- the synthesizer's 15 audio commands, run natively as the synthesizer adds them (port/include/port/audio.h)

On the N64 these commands run on the RSP over its data memory. Here they work on adsp_dmem, a host buffer of the
same size that the synthesizer addresses by the same offsets; samples in it are host-order s16. What each command
does is taken from the synthesizer's use of it (src/19F50.c-src/1E140.c, include/n_libaudio.h) and, for the ADPCM
decoder, from the public description of the VADPCM format. The buffers the commands work on implicitly are
those the synthesizer leaves their data in:

- the ADPCM decoder reads the frames n_aLoadBuffer put at DMEM 0 (Synth_DecodeSamples' inp), from the alignment
  offset it is given, and writes its saved frame and then the decoded samples at its output;
- a resampler writes one frame (N_FRAME_SAMPLES) to the frame-sized buffer its page selects: page n is DMEM
  n * N_FRAME_SAMPLES * 2, so a voice's (page 0) lands at 0 and the effect's lines at N_FX_BUFFER_A or _B;
- the envelope mixer takes that frame at DMEM 0 and adds it, by the volumes and the dry and wet gains, to the main
  bus (N_DMEM_MAIN_L/R) and the effect bus (N_DMEM_AUX_L/R);
- a mix adds one frame; the pole filter runs over the frame its page selects with the coefficient last loaded by
  aLoadADPCM (Synth_RunLowPass);
- the interleave makes the main bus's two channels one stereo frame in their place (N_DMEM_MAIN_L, the
  N_DMEM_FRAME_BYTES that aSaveFrame then saves).

States (ADPCM_STATE, RESAMPLE_STATE, ENVMIX_STATE, POLEF_STATE) are the synthesizer's; their contents are this
file's own layouts, which fit in them.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port/prelude.h"

/* the host's memory functions (prelude.h renames the game's) */
#undef memcpy
#undef memset
#undef memmove
#include "n_libaudio.h"

#define ADSP_DMEM_SIZE          0x1000
#define ADSP_ADPCM_INPUT        0           /* where the decoder reads its frames */
#define ADSP_ENVMIX_INPUT       0           /* where the envelope mixer reads its frame */
#define ADSP_FRAME_BYTES        ( N_FRAME_SAMPLES * 2 )
#define ADSP_BOOK_ENTRIES       ( 64 * 2 * ADPCMVSIZE )    /* 64 predictors of order 2 */

static union {
    u8 bytes[ADSP_DMEM_SIZE];
    s16 align;
} adsp_dmem;

static s16 adsp_book[ADSP_BOOK_ENTRIES];    /* aLoadADPCM: the codebook, or a low-pass's coefficients */
static u32 adsp_bookEntries;
static s16 *adsp_loopState;                 /* aSetLoop */

/* aSetVolume's three settings, as Synth_MixFrame gives them before an A_INIT envelope mixer */
static struct {
    s16 targetL, rateL;
    u16 rateLFrac;
    s16 volL, dry, wet;
    s16 targetR, rateR;
    u16 rateRFrac;
} adsp_vol;

/* the envelope mixer's state in ENVMIX_STATE: volumes and steps in 16.16, per 8 samples */
typedef struct {
    s32 vol[2];
    s32 rate[2];
    s16 target[2];
    s16 dry, wet;
} adspEnvMix_t;

/* the resampler's state in RESAMPLE_STATE: the last four input samples and the position between them */
typedef struct {
    s16 hist[4];
    u32 phase;                              /* fraction of a sample, in 1/0x8000 */
} adspResample_t;

_Static_assert( sizeof( adspEnvMix_t ) <= sizeof( ENVMIX_STATE ), "ENVMIX_STATE holds the mixer's state" );
_Static_assert( sizeof( adspResample_t ) <= sizeof( RESAMPLE_STATE ), "RESAMPLE_STATE holds the resampler's" );
_Static_assert( sizeof( s16 ) <= sizeof( POLEF_STATE ), "POLEF_STATE holds the filter's last output" );
_Static_assert( sizeof( ADPCM_STATE ) == 16 * sizeof( s16 ), "ADPCM_STATE is one decoded frame" );
_Static_assert( N_DMEM_MAIN_R == N_DMEM_MAIN_L + ADSP_FRAME_BYTES, "the main bus's channels are adjacent" );

static void Adsp_Fail( const char *what, u32 a, u32 b ) {
    fprintf( stderr, "hal_adsp: %s (0x%X, 0x%X)\n", what, a, b );
    abort();
}

/* DMEM bytes [addr, addr + count), bounds-checked */
static u8 *Adsp_Bytes( u32 addr, u32 count ) {
    if ( addr > ADSP_DMEM_SIZE || count > ADSP_DMEM_SIZE - addr ) {
        Adsp_Fail( "DMEM range outside its 4 KB", addr, count );
    }
    return &adsp_dmem.bytes[addr];
}

/* count samples at DMEM addr, which is even */
static s16 *Adsp_Samples( u32 addr, u32 count ) {
    if ( addr & 1 ) {
        Adsp_Fail( "odd DMEM sample address", addr, count );
    }
    return (s16 *)Adsp_Bytes( addr, count * 2 );
}

static s16 Adsp_Clamp( s64 v ) {
    return v > 0x7FFF ? 0x7FFF : v < -0x8000 ? -0x8000 : (s16)v;
}

/* ===== Buffers ===== */

void Hal_AClearBuffer( u32 dmem, u32 count ) {
    memset( Adsp_Bytes( dmem, count ), 0, count );
}

void Hal_ADmemMove( u32 in, u32 out, u32 count ) {
    memmove( Adsp_Bytes( out, count ), Adsp_Bytes( in, count ), count );
}

/* RDRAM to DMEM: sample bytes from the DMA cache, or a delay line of the effect */
void Hal_ALoadBuffer( u32 count, u32 dmem, const void *src ) {
    memcpy( Adsp_Bytes( dmem, count ), src, count );
}

void Hal_ASaveBuffer( u32 count, u32 dmem, void *dst ) {
    memcpy( dst, Adsp_Bytes( dmem, count ), count );
}

/* out += in * gain, one frame; gain is a signed 1.15 factor */
void Hal_AMix( s32 gain, u32 in, u32 out ) {
    const s16 *src = Adsp_Samples( in, N_FRAME_SAMPLES );
    s16 *dst = Adsp_Samples( out, N_FRAME_SAMPLES );
    s32 g = (s16)gain;
    s32 i;

    for ( i = 0; i < N_FRAME_SAMPLES; i++ ) {
        dst[i] = Adsp_Clamp( dst[i] + ( ( src[i] * g ) >> 15 ) );
    }
}

/* ===== ADPCM ===== */

/* the codebook, count bytes of host-order s16 (hal_sound.c swaps the bank's books at load) */
void Hal_ALoadAdpcm( u32 count, const void *book ) {
    if ( count > sizeof( adsp_book ) || ( count & 1 ) ) {
        Adsp_Fail( "codebook size", count, 0 );
    }
    memcpy( adsp_book, book, count );
    adsp_bookEntries = count / 2;
}

void Hal_ASetLoop( void *state ) {
    adsp_loopState = state;
}

/*
Decodes count bytes of samples (rounded up to whole 16-sample frames) from the 9-byte frames at
DMEM ADSP_ADPCM_INPUT + align to DMEM out, after the 16 samples of the frame decoded before them: the state's,
zeroes with N_ADPCM_INIT, or the loop state with N_ADPCM_LOOP. The state keeps the last frame decoded.

A frame (VADPCM) is a header byte, the scale's shift in the high nibble and the predictor in the low one, then
16 signed 4-bit residuals, high nibble first. Each half of 8 samples is predicted from the last two outputs and
the residuals before it in the half: with the predictor's two rows c0 and c1 of 8 coefficients (order 2, in
1/2048), sample i is ( c0[i] * s[-2] + c1[i] * s[-1] + sum over j < i of c1[i - 1 - j] * r[j] ) / 2048 + r[i].
*/
void Hal_AAdpcmDec( void *state, u32 flags, u32 count, u32 align, u32 out ) {
    s16 *saved = state;
    u32 frames = ( count + 31 ) / 32;
    s16 *dst = Adsp_Samples( out, 16 + frames * 16 );
    const u8 *src = Adsp_Bytes( ADSP_ADPCM_INPUT + align, frames * N_ADPCM_FRAME_BYTES );
    u32 f;

    if ( flags & N_ADPCM_LOOP ) {
        if ( adsp_loopState == NULL ) {
            Adsp_Fail( "ADPCM loop without a loop state", flags, 0 );
        }
        memcpy( dst, adsp_loopState, 32 );
    } else if ( flags & N_ADPCM_INIT ) {
        memset( dst, 0, 32 );
    } else {
        memcpy( dst, saved, 32 );
    }
    dst += 16;

    for ( f = 0; f < frames; f++, src += N_ADPCM_FRAME_BYTES, dst += 16 ) {
        u32 shift = src[0] >> 4;
        u32 predictor = src[0] & 0xF;
        const s16 *c0 = &adsp_book[predictor * 2 * ADPCMVSIZE];
        const s16 *c1 = c0 + ADPCMVSIZE;
        s32 half;

        if ( ( predictor + 1 ) * 2 * ADPCMVSIZE > adsp_bookEntries ) {
            Adsp_Fail( "ADPCM predictor past the codebook", predictor, adsp_bookEntries );
        }
        for ( half = 0; half < 2; half++ ) {
            s16 *o = dst + half * 8;
            s32 s2 = o[-2];
            s32 s1 = o[-1];
            s32 r[8];
            s32 i, j;

            for ( i = 0; i < 8; i++ ) {
                s32 nibble = ( i & 1 ) ? src[1 + half * 4 + i / 2] & 0xF : src[1 + half * 4 + i / 2] >> 4;

                if ( nibble >= 8 ) {
                    nibble -= 16;
                }
                r[i] = nibble * ( 1 << shift );
            }
            for ( i = 0; i < 8; i++ ) {
                s64 acc = (s64)c0[i] * s2 + (s64)c1[i] * s1 + (s64)r[i] * 2048;

                for ( j = 0; j < i; j++ ) {
                    acc += (s64)c1[i - 1 - j] * r[j];
                }
                o[i] = Adsp_Clamp( acc >> 11 );
            }
        }
    }
    memcpy( saved, dst - 16, 32 );
}

/* ===== Resampler ===== */

/*
Makes one frame of N_FRAME_SAMPLES samples at DMEM outPage * ADSP_FRAME_BYTES from the input at DMEM in, which
advances pitch / 0x8000 input samples per output sample. The input consumed is the whole samples the position
passes: ( phase + N_FRAME_SAMPLES * pitch ) / 0x8000, which is the count the synthesizer has just decoded
(Synth_ResampleFrame, Synth_ReadDelayLine). Each output is a cubic (Catmull-Rom) interpolation over four input
samples; the stream runs two samples behind, so that the last four inputs (kept in the state) cover every
position. A_INIT (the synthesizer's rsFirst) clears the state.

The last outputs of a frame can lie past the last input consumed, where their fourth tap is the sample after it:
like the RSP's resampler, this one reads it from DMEM, past the input. It is the next decoded sample when the
decoder's whole frames reach it (as they mostly do), else what DMEM holds there.
*/
void Hal_AResample( void *state, u32 flags, u32 pitch, u32 in, u32 outPage ) {
    adspResample_t *rs = state;
    u32 total, consumed, k;
    s16 *dst = Adsp_Samples( outPage * ADSP_FRAME_BYTES, N_FRAME_SAMPLES );
    const s16 *src;
    s16 y[4 + 2 * N_FRAME_SAMPLES + 4 + 1];
    u32 pos;

    if ( flags ) {
        memset( rs, 0, sizeof( *rs ) );
    }
    pitch &= 0xFFFF;
    total = rs->phase + N_FRAME_SAMPLES * pitch;
    consumed = total >> 15;
    if ( consumed > 2 * N_FRAME_SAMPLES + 4 ) {
        Adsp_Fail( "resampler input too long", consumed, pitch );
    }
    /* the consumed input and the sample after it in DMEM (the last outputs' fourth tap) */
    src = Adsp_Samples( in, consumed + 1 );
    memcpy( y, rs->hist, sizeof( rs->hist ) );
    memcpy( y + 4, src, ( consumed + 1 ) * 2 );

    pos = rs->phase;
    for ( k = 0; k < N_FRAME_SAMPLES; k++, pos += pitch ) {
        u32 m = pos >> 15;
        f32 t = ( pos & 0x7FFF ) / 32768.0f;
        f32 s0 = y[m + 1], s1 = y[m + 2], s2 = y[m + 3], s3 = y[m + 4];
        f32 v = s1 + 0.5f * t * ( s2 - s0 + t * ( 2.0f * s0 - 5.0f * s1 + 4.0f * s2 - s3
                                                  + t * ( 3.0f * ( s1 - s2 ) + s3 - s0 ) ) );

        dst[k] = Adsp_Clamp( (s64)( v < 0 ? v - 0.5f : v + 0.5f ) );
    }
    memcpy( rs->hist, y + consumed, sizeof( rs->hist ) );
    rs->phase = total & 0x7FFF;
}

/* ===== Envelope mixer ===== */

/*
aSetVolume, in the three forms Synth_MixFrame sends before an A_INIT mixer: A_RATE gives the left target and
its step (whole, fraction) per 8 samples, A_VOL | A_LEFT the left start volume and the dry and wet gains, and
A_VOL | A_RIGHT the right target and step. The mixer command itself gives the right start volume.
*/
void Hal_ASetVolume( u32 flags, s32 v, s32 t, s32 r ) {
    if ( flags == A_RATE ) {
        adsp_vol.targetL = v;
        adsp_vol.rateL = t;
        adsp_vol.rateLFrac = r;
    } else if ( flags == ( A_VOL | A_LEFT ) ) {
        adsp_vol.volL = v;
        adsp_vol.dry = t;
        adsp_vol.wet = r;
    } else if ( flags == ( A_VOL | A_RIGHT ) ) {
        adsp_vol.targetR = v;
        adsp_vol.rateR = t;
        adsp_vol.rateRFrac = r;
    } else {
        Adsp_Fail( "aSetVolume flags", flags, 0 );
    }
}

/* the volume after one 8-sample step toward target; the step stops at the target */
static s32 Adsp_RampStep( s32 vol, s32 rate, s16 target ) {
    s64 next = (s64)vol + rate;
    s64 end = (s64)target << 16;

    if ( ( rate >= 0 && next >= end ) || ( rate < 0 && next <= end ) ) {
        return (s32)end;
    }
    return (s32)next;
}

/*
Mixes the frame at DMEM ADSP_ENVMIX_INPUT into the main and effect buses: each channel's sample is the input
times its volume, added to the main bus times the dry gain and to the effect bus times the wet one (all 1.15).
The volumes ramp by their steps every 8 samples (Synth_RampVolume's model of the same ramp), interpolated
across the 8. A_INIT starts from the aSetVolume settings and volR; A_CONTINUE goes on from the state.
*/
void Hal_AEnvMixer( void *state, u32 flags, s32 volR ) {
    adspEnvMix_t *em = state;
    const s16 *in = Adsp_Samples( ADSP_ENVMIX_INPUT, N_FRAME_SAMPLES );
    s16 *mainL = Adsp_Samples( N_DMEM_MAIN_L, N_FRAME_SAMPLES );
    s16 *mainR = Adsp_Samples( N_DMEM_MAIN_R, N_FRAME_SAMPLES );
    s16 *auxL = Adsp_Samples( N_DMEM_AUX_L, N_FRAME_SAMPLES );
    s16 *auxR = Adsp_Samples( N_DMEM_AUX_R, N_FRAME_SAMPLES );
    s32 i, j, c;

    if ( flags == A_INIT ) {
        em->vol[0] = adsp_vol.volL << 16;
        em->vol[1] = (s16)volR << 16;
        em->rate[0] = (s32)( ( (u32)(u16)adsp_vol.rateL << 16 ) | adsp_vol.rateLFrac );
        em->rate[1] = (s32)( ( (u32)(u16)adsp_vol.rateR << 16 ) | adsp_vol.rateRFrac );
        em->target[0] = adsp_vol.targetL;
        em->target[1] = adsp_vol.targetR;
        em->dry = adsp_vol.dry;
        em->wet = adsp_vol.wet;
    }
    for ( i = 0; i < N_FRAME_SAMPLES; i += 8 ) {
        s32 from[2], to[2];

        for ( c = 0; c < 2; c++ ) {
            from[c] = em->vol[c];
            to[c] = Adsp_RampStep( em->vol[c], em->rate[c], em->target[c] );
            em->vol[c] = to[c];
        }
        for ( j = 0; j < 8; j++ ) {
            s32 x = in[i + j];

            for ( c = 0; c < 2; c++ ) {
                s64 vol = from[c] + ( ( (s64)to[c] - from[c] ) * j >> 3 );
                s32 s = (s32)( ( x * ( vol >> 16 ) ) >> 15 );
                s16 *dryBus = c == 0 ? mainL : mainR;
                s16 *wetBus = c == 0 ? auxL : auxR;

                dryBus[i + j] = Adsp_Clamp( dryBus[i + j] + ( ( s * em->dry ) >> 15 ) );
                wetBus[i + j] = Adsp_Clamp( wetBus[i + j] + ( ( s * em->wet ) >> 15 ) );
            }
        }
    }
}

/* ===== Pole filter (the effect's low-pass) ===== */

/*
One-pole low-pass over the frame at page * ADSP_FRAME_BYTES, in place: y = ( gain * x + c * y[-1] ) / 0x8000,
with the pole c the first coefficient that Synth_RunLowPass loaded (_init_lpfilter in hal_audio.c sets both).
The state keeps the last output; a first run (lp->first) starts from 0.
*/
void Hal_APoleFilter( void *state, u32 flags, s32 gain, u32 page ) {
    s16 *last = state;
    s16 *buf = Adsp_Samples( page * ADSP_FRAME_BYTES, N_FRAME_SAMPLES );
    s32 c = adsp_book[0];
    s32 g = (s16)gain;
    s32 y = flags ? 0 : *last;
    s32 i;

    for ( i = 0; i < N_FRAME_SAMPLES; i++ ) {
        y = Adsp_Clamp( ( (s64)g * buf[i] + (s64)c * y ) >> 15 );
        buf[i] = y;
    }
    *last = y;
}

/* ===== Output ===== */

/* the main bus's left and right frames, interleaved into one stereo frame in their place */
void Hal_AInterleave( void ) {
    s16 *l = Adsp_Samples( N_DMEM_MAIN_L, 2 * N_FRAME_SAMPLES );
    s16 frame[2 * N_FRAME_SAMPLES];
    s32 i;

    for ( i = 0; i < N_FRAME_SAMPLES; i++ ) {
        frame[2 * i] = l[i];
        frame[2 * i + 1] = l[N_FRAME_SAMPLES + i];
    }
    memcpy( l, frame, sizeof( frame ) );
}

void Hal_ASaveFrame( u32 count, void *out ) {
    memcpy( out, Adsp_Bytes( N_DMEM_MAIN_L, count ), count );
}
