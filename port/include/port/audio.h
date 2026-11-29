/*
audio.h -- the native build's audio commands: each one runs at once, as the synthesizer adds it

Included at the end of include/n_libaudio.h under TARGET_NATIVE, so it replaces the command macros of the SDK's
abi.h and of n_libaudio.h for every unit of the synthesizer. On the N64 those macros append a 64-bit command to the
frame's list, which the RSP's audio microcode then runs over its 4 KB data memory (DMEM). Here each macro calls
its native implementation in port/hal/hal_adsp.c over a host buffer that stands for that memory, addressed by the
same offsets (N_DMEM_*, N_DECODE_BUFFER, N_FX_BUFFER_*), and still advances the list pointer, so that the
synthesizer counts its commands as it does on the N64 (Audio_Thread only queues a frame that has some). No address
is stored in a 32-bit command word: the states, the codebook and the RDRAM buffers are passed as host pointers.

The semantics are those the game's code gives each command (docs/porting.md, stage 5).
*/

#ifndef PORT_AUDIO_H
#define PORT_AUDIO_H

#include <stdint.h>

/* ===== The commands (hal_adsp.c) ===== */

void Hal_AClearBuffer( u32 dmem, u32 count );
void Hal_AMix( s32 gain, u32 in, u32 out );
void Hal_ASetVolume( u32 flags, s32 v, s32 t, s32 r );
void Hal_ADmemMove( u32 in, u32 out, u32 count );
void Hal_ALoadAdpcm( u32 count, const void *book );
void Hal_ASetLoop( void *state );
void Hal_AInterleave( void );
void Hal_ASaveFrame( u32 count, void *out );
void Hal_ALoadBuffer( u32 count, u32 dmem, const void *src );
void Hal_ASaveBuffer( u32 count, u32 dmem, void *dst );
void Hal_AAdpcmDec( void *state, u32 flags, u32 count, u32 align, u32 out );
void Hal_AResample( void *state, u32 flags, u32 pitch, u32 in, u32 outPage );
void Hal_AEnvMixer( void *state, u32 flags, s32 volR );
void Hal_APoleFilter( void *state, u32 flags, s32 gain, u32 page );

#define HAL_APTR( s )   ( (void *)(uintptr_t)( s ) )

/* ===== abi.h's commands, as the synthesizer uses them ===== */

#undef aClearBuffer
#undef aMix
#undef aSetVolume
#undef aDMEMMove
#undef aLoadADPCM
#undef aSetLoop
#define aClearBuffer( pkt, d, c )       ( (void)( pkt ), Hal_AClearBuffer( d, c ) )
#define aMix( pkt, f, g, i, o )         ( (void)( pkt ), Hal_AMix( g, i, o ) )
#define aSetVolume( pkt, f, v, t, r )   ( (void)( pkt ), Hal_ASetVolume( f, v, t, r ) )
#define aDMEMMove( pkt, i, o, c )       ( (void)( pkt ), Hal_ADmemMove( i, o, c ) )
#define aLoadADPCM( pkt, c, d )         ( (void)( pkt ), Hal_ALoadAdpcm( c, HAL_APTR( d ) ) )
#define aSetLoop( pkt, a )              ( (void)( pkt ), Hal_ASetLoop( HAL_APTR( a ) ) )

/* ===== n_libaudio.h's commands ===== */

#undef aInterleaveFrame
#undef aSaveFrame
#undef n_aLoadBuffer
#undef n_aSaveBuffer
#undef n_aADPCMdec
#undef n_aResample
#undef n_aResampleOut
#undef n_aEnvMixer
#undef n_aPoleFilter
#define aInterleaveFrame( pkt )                 ( (void)( pkt ), Hal_AInterleave() )
#define aSaveFrame( pkt, c, s )                 ( (void)( pkt ), Hal_ASaveFrame( c, HAL_APTR( s ) ) )
#define n_aLoadBuffer( pkt, c, d, s )           ( (void)( pkt ), Hal_ALoadBuffer( c, d, HAL_APTR( s ) ) )
#define n_aSaveBuffer( pkt, c, d, s )           ( (void)( pkt ), Hal_ASaveBuffer( c, d, HAL_APTR( s ) ) )
#define n_aADPCMdec( pkt, s, f, c, a, d )       ( (void)( pkt ), Hal_AAdpcmDec( HAL_APTR( s ), f, c, a, d ) )
#define n_aResample( pkt, f, p, s, i )          ( (void)( pkt ), Hal_AResample( HAL_APTR( s ), f, p, i, 0 ) )
#define n_aResampleOut( pkt, f, p, s, i, o )    ( (void)( pkt ), Hal_AResample( HAL_APTR( s ), f, p, i, o ) )
#define n_aEnvMixer( pkt, f, v, s )             ( (void)( pkt ), Hal_AEnvMixer( HAL_APTR( s ), f, v ) )
#define n_aPoleFilter( pkt, f, g, t, s )        ( (void)( pkt ), Hal_APoleFilter( HAL_APTR( s ), f, g, t ) )

#endif
