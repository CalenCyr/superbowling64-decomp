/*
hal_ai.c -- the audio interface (AI): the game's output frames go to an SDL audio stream

osAiSetFrequency opens a stream at the game's rate (22050 Hz, stereo s16), which SDL resamples to the device;
osAiSetNextBuffer queues a frame into it, and osAiGetLength reports what is still queued, so that
Snd_NextFrameSize keeps the queue steady against the host device as it does against the AI's DMA. The reported
length leaves out a margin of two device periods: SDL takes a period's samples at a time, and the game's own target
(15% of a frame) is shorter than one.

Pacing. The game makes a frame every other retrace by the port's own 60 Hz timer (hal_os.c), never by the
window's vsync, and the sequencer's time is counted in output samples (Synth_MakeFrame), so pitch and tempo depend
on neither. Without a device (SB64_AUDIO=0, no device, or SB64_FAST, which runs retraces faster than real time) the
queue drains on a virtual clock instead: 22050 samples per 60 retraces, so the game sees the queue it would at
full speed and makes the same frames.

SB64_WAV=path records every frame as it is queued (22050 Hz stereo s16), with or without a device; SB64_VOLUME
(0-100, default 100) scales what the device plays, not the recording. At exit (and
under SB64_TRACE every 300 frames) the port prints the frames queued and the range of osAiGetLength.

At exit the device plays out what is queued and then a short fade from the last sample to silence (AI_FADE_MS), so
quitting does not cut the sound off with a click; the recording has neither.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "port/prelude.h"

/* the host's memory functions (prelude.h renames the game's) */
#undef memcpy
#undef memset
#undef memmove

#define AI_CHANNELS         2
#define AI_FRAME_BYTES      ( AI_CHANNELS * sizeof( s16 ) )
#define AI_RETRACE_HZ       60
#define AI_FADE_MS          20          /* the fade to silence at exit */
#define AI_DRAIN_MS         500         /* the longest exit waits for the device to play out its queue */

static SDL_AudioStream *ai_stream;          /* NULL: the virtual clock */
static SDL_AtomicInt ai_starved;            /* device periods the stream could not fill, once it had a frame */
static SDL_AtomicInt ai_started;            /* the first frame was queued */
static SDL_AtomicInt ai_muted;              /* fast forward: the stream is left empty on purpose */
static s32 ai_virtual;                      /* fast forward: the virtual clock, though there is a device */
static s32 ai_paused;                       /* pause_on_focus_loss stopped the device */
static s16 ai_tail[AI_CHANNELS];            /* the last sample frame queued to the device */
static s32 ai_wanted = TRUE;                /* SB64_AUDIO, and not SB64_FAST */
static f32 ai_volume = 1.0f;                /* SB64_VOLUME, in percent: the device's gain (not the recording's) */
static u32 ai_rate;
static u32 ai_margin;                       /* sample frames osAiGetLength leaves out */
static u64 ai_queued;                       /* sample frames queued since the start */
static u64 ai_played;                       /* the virtual clock: sample frames played */
static u32 ai_clockRetrace;                 /* the retrace the virtual clock last advanced to */
static u32 ai_clockRemainder;               /* its fraction of a sample frame, in 1/AI_RETRACE_HZ */
static u32 ai_frames;
static u32 ai_lastFrame;                    /* sample frames of the last buffer queued */
static u32 ai_full;                         /* osAiGetStatus's FIFO-full reports */
static u32 ai_lengthMin = ~0u, ai_lengthMax;    /* osAiGetLength since the last report, in sample frames */
static u32 ai_lengthMinAll = ~0u, ai_lengthMaxAll;
static FILE *ai_wav;
static u32 ai_wavBytes;

/* ===== WAV recording ===== */

static void Ai_Put32( u8 *p, u32 v ) {
    p[0] = v;
    p[1] = v >> 8;
    p[2] = v >> 16;
    p[3] = v >> 24;
}

/* the RIFF header for ai_wavBytes of data */
static void Ai_WriteWavHeader( void ) {
    u8 h[44];

    memcpy( h, "RIFF", 4 );
    Ai_Put32( h + 4, 36 + ai_wavBytes );
    memcpy( h + 8, "WAVEfmt ", 8 );
    Ai_Put32( h + 16, 16 );
    h[20] = 1;                                  /* PCM */
    h[21] = 0;
    h[22] = AI_CHANNELS;
    h[23] = 0;
    Ai_Put32( h + 24, ai_rate );
    Ai_Put32( h + 28, ai_rate * AI_FRAME_BYTES );
    h[32] = AI_FRAME_BYTES;
    h[33] = 0;
    h[34] = 16;
    h[35] = 0;
    memcpy( h + 36, "data", 4 );
    Ai_Put32( h + 40, ai_wavBytes );
    fseek( ai_wav, 0, SEEK_SET );
    fwrite( h, 1, sizeof( h ), ai_wav );
    fseek( ai_wav, 0, SEEK_END );
}

/* ===== The device ===== */

/* SDL's request for more of the stream (its audio thread): counts the periods it could not fill */
static void SDLCALL Ai_StreamRequest( void *userdata, SDL_AudioStream *stream, int additional, int total ) {
    if ( additional > 0 && SDL_GetAtomicInt( &ai_started ) && !SDL_GetAtomicInt( &ai_muted ) ) {
        SDL_AddAtomicInt( &ai_starved, 1 );
    }
}

static void Ai_OpenDevice( void ) {
    SDL_AudioSpec spec, device;
    int periodFrames;

    if ( !SDL_InitSubSystem( SDL_INIT_AUDIO ) ) {
        hal_print( "sb64: no audio: %s\n", SDL_GetError() );
        return;
    }
    spec.format = SDL_AUDIO_S16;
    spec.channels = AI_CHANNELS;
    spec.freq = (int)ai_rate;
    ai_stream = SDL_OpenAudioDeviceStream( SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, Ai_StreamRequest, NULL );
    if ( ai_stream == NULL ) {
        hal_print( "sb64: no audio device: %s\n", SDL_GetError() );
        SDL_QuitSubSystem( SDL_INIT_AUDIO );
        return;
    }
    if ( SDL_GetAudioDeviceFormat( SDL_GetAudioStreamDevice( ai_stream ), &device, &periodFrames ) && device.freq > 0 ) {
        ai_margin = (u32)( 2 * (s64)periodFrames * ai_rate / device.freq );
    } else {
        ai_margin = ai_rate / 20;
    }
    hal_log( "hal_ai: %s at %d Hz, a period of %d frames: %u samples kept back\n", SDL_GetCurrentAudioDriver(),
             device.freq, periodFrames, ai_margin );
    SDL_SetAudioStreamGain( ai_stream, ai_volume );
    SDL_ResumeAudioStreamDevice( ai_stream );
}

/* the virtual clock: plays AI_RETRACE_HZ-ths of a second of the queue each retrace, starving when it is empty */
static void Ai_AdvanceClock( void ) {
    u32 now = hal_retrace_count();
    u64 step = (u64)( now - ai_clockRetrace ) * ai_rate + ai_clockRemainder;

    ai_clockRetrace = now;
    ai_clockRemainder = (u32)( step % AI_RETRACE_HZ );
    ai_played += step / AI_RETRACE_HZ;
    if ( ai_played > ai_queued ) {
        if ( ai_queued != 0 ) {
            SDL_AddAtomicInt( &ai_starved, 1 );
        }
        ai_played = ai_queued;
    }
}

/* sample frames still to play */
static u32 Ai_Pending( void ) {
    if ( ai_stream != NULL && !ai_virtual ) {
        int bytes = SDL_GetAudioStreamQueued( ai_stream );

        return bytes > 0 ? (u32)bytes / AI_FRAME_BYTES : 0;
    }
    Ai_AdvanceClock();
    return (u32)( ai_queued - ai_played );
}

static void Ai_Report( void ) {
    hal_print( "hal_ai: %u frames, %.1f s queued (%s), osAiGetLength %u..%u samples, %u full, %d underruns\n",
               ai_frames, (double)ai_queued / ( ai_rate ? ai_rate : 1 ), ai_stream != NULL ? "device" : "virtual clock",
               ai_lengthMinAll == ~0u ? 0 : ai_lengthMinAll, ai_lengthMaxAll, ai_full, SDL_GetAtomicInt( &ai_starved ) );
}

/* ===== libultra's AI calls ===== */

s32 osAiSetFrequency( u32 frequency ) {
    ai_rate = frequency;
    if ( ai_wanted && ai_stream == NULL ) {
        Ai_OpenDevice();
    }
    if ( ai_wav != NULL ) {
        Ai_WriteWavHeader();
    }
    ai_clockRetrace = hal_retrace_count();
    return (s32)frequency;
}

s32 osAiSetNextBuffer( void *bufPtr, u32 size ) {
    ai_frames++;
    ai_lastFrame = size / AI_FRAME_BYTES;
    ai_queued += ai_lastFrame;
    if ( ai_stream != NULL && !ai_virtual ) {
        if ( !SDL_GetAtomicInt( &ai_started ) ) {
            /* the device starts with the margin's worth of silence queued, so it does not starve while the game
               fills the queue up to its target */
            s16 *silence = calloc( ai_margin, AI_FRAME_BYTES );

            if ( silence != NULL ) {
                SDL_PutAudioStreamData( ai_stream, silence, (int)( ai_margin * AI_FRAME_BYTES ) );
                free( silence );
            }
            SDL_SetAtomicInt( &ai_started, 1 );
        }
        SDL_PutAudioStreamData( ai_stream, bufPtr, (int)size );
        if ( size >= AI_FRAME_BYTES ) {
            memcpy( ai_tail, (const u8 *)bufPtr + size - AI_FRAME_BYTES, AI_FRAME_BYTES );
        }
    }
    if ( ai_wav != NULL ) {
        fwrite( bufPtr, 1, size, ai_wav );
        ai_wavBytes += size;
        Ai_WriteWavHeader();
    }
    if ( hal_trace && ai_frames % 300 == 0 ) {
        hal_log( "hal_ai: frame %u at retrace %u: osAiGetLength %u..%u samples, %u full, %d underruns\n", ai_frames,
                 hal_retrace_count(), ai_lengthMin, ai_lengthMax, ai_full, SDL_GetAtomicInt( &ai_starved ) );
        ai_lengthMin = ~0u;
        ai_lengthMax = 0;
    }
    return 0;
}

/* bytes still to play, less the device's margin */
u32 osAiGetLength( void ) {
    u32 pending = Ai_Pending();
    u32 length = pending > ai_margin ? pending - ai_margin : 0;
    static s32 starved;

    if ( SDL_GetAtomicInt( &ai_starved ) != starved ) {
        starved = SDL_GetAtomicInt( &ai_starved );
        hal_log( "hal_ai: underrun before retrace %u (frame %u, %u samples queued now)\n", hal_retrace_count(),
                 ai_frames, pending );
    }

    if ( length < ai_lengthMin ) {
        ai_lengthMin = length;
    }
    if ( length > ai_lengthMax ) {
        ai_lengthMax = length;
    }
    if ( ai_frames > 30 ) {     /* past the start, while the queue fills */
        if ( length < ai_lengthMinAll ) {
            ai_lengthMinAll = length;
        }
        if ( length > ai_lengthMaxAll ) {
            ai_lengthMaxAll = length;
        }
    }
    return length * AI_FRAME_BYTES;
}

/*
The AI's FIFO holds two buffers: the one playing and one queued. It is full when more than the last buffer is
still to play (past the margin), and then Audio_Thread waits for its next wake without queuing a frame. This is
what bounds the queue from above: Snd_NextFrameSize only makes another short frame once the queue has come back
into its range, and its usual frame (736 samples, where two retraces play 735) adds a little every time.
*/
u32 osAiGetStatus( void ) {
    u32 pending = Ai_Pending();

    if ( ai_lastFrame != 0 && pending > ai_margin + ai_lastFrame ) {
        ai_full++;
        return AI_STATUS_FIFO_FULL;
    }
    return 0;
}

/* ===== Pause and fast forward ===== */

void hal_audio_pause( s32 paused ) {
    if ( ai_stream == NULL ) {
        return;         /* the virtual clock stops with the retraces */
    }
    ai_paused = paused;
    if ( paused ) {
        SDL_PauseAudioStreamDevice( ai_stream );
    } else {
        SDL_ResumeAudioStreamDevice( ai_stream );
    }
    hal_log( "hal_ai: %s with %u samples queued, %d underruns\n", paused ? "paused" : "resumed", Ai_Pending(),
             SDL_GetAtomicInt( &ai_starved ) );
}

/*
Fast forward runs the retraces faster than real time, so the device can't play the frames as they come. The
frames are muted rather than played in part (one in N at the normal pitch would click at every seam, 30 times a
second): the stream is emptied, and the virtual clock takes over from the queue the device had, so osAiGetLength
goes on from the same length and the game makes the frames it makes at normal speed (the WAV recording keeps
them all). When fast forward ends, the device's queue starts again with as much silence as the virtual queue holds,
so the game sees the length go on unbroken and the device does not starve. Either queue holds at least the margin
at the switch (osAiGetLength reports 0 below it either way): the device's dips under it between its periods, and
the game's frame sizing (Snd_NextFrameSize) climbs back only slowly from a queue that starts short.
*/
void hal_audio_fast_forward( s32 on ) {
    u32 pending;

    if ( ai_stream == NULL || on == ai_virtual ) {
        return;
    }
    pending = Ai_Pending();
    if ( on ) {
        SDL_SetAtomicInt( &ai_muted, 1 );
        SDL_ClearAudioStream( ai_stream );
        /* at least the device's margin, which the device's queue only dips under between its periods: the
           reported length (the queue past the margin) stays what it was */
        if ( pending < ai_margin ) {
            pending = ai_margin;
        }
        ai_played = ai_queued - pending;
        ai_clockRetrace = hal_retrace_count();
        ai_clockRemainder = 0;
        ai_virtual = TRUE;
    } else {
        s16 *silence;

        if ( pending < ai_margin ) {
            pending = ai_margin;
        }
        silence = calloc( pending, AI_FRAME_BYTES );

        ai_virtual = FALSE;
        memset( ai_tail, 0, sizeof( ai_tail ) );
        if ( silence != NULL ) {
            SDL_PutAudioStreamData( ai_stream, silence, (int)( pending * AI_FRAME_BYTES ) );
            free( silence );
        }
        SDL_SetAtomicInt( &ai_muted, 0 );
    }
    hal_log( "hal_ai: fast forward %s at retrace %u with %u samples queued (osAiGetLength %u), %d underruns\n",
             on ? "on" : "off", hal_retrace_count(), pending, pending > ai_margin ? pending - ai_margin : 0,
             SDL_GetAtomicInt( &ai_starved ) );
}

/* ===== Start and end ===== */

void hal_audio_init( void ) {
    const char *audio = getenv( "SB64_AUDIO" );
    const char *wav = getenv( "SB64_WAV" );
    const char *volume = getenv( "SB64_VOLUME" );

    ai_wanted = getenv( "SB64_FAST" ) == NULL && ( audio == NULL || strtol( audio, NULL, 10 ) != 0 );
    if ( volume != NULL ) {
        ai_volume = strtol( volume, NULL, 10 ) / 100.0f;
        ai_volume = ai_volume < 0.0f ? 0.0f : ai_volume > 1.0f ? 1.0f : ai_volume;
    }
    if ( wav != NULL && *wav != '\0' ) {
        ai_wav = fopen( wav, "wb" );
        if ( ai_wav == NULL ) {
            hal_print( "sb64: cannot write %s\n", wav );
        }
    }
}

/* a playing device: the queue played out, then a fade from its last sample to silence and a little silence after
   it, so the device's last period is quiet when it closes */
static void Ai_FadeOut( void ) {
    u32 fade = ai_rate * AI_FADE_MS / 1000;
    u32 total = fade + ai_margin;
    s16 *ramp;
    u64 start;
    u32 i;
    s32 c;

    if ( ai_stream == NULL || ai_virtual || ai_paused || !SDL_GetAtomicInt( &ai_started ) ||
         ( ramp = calloc( total, AI_FRAME_BYTES ) ) == NULL ) {
        return;
    }
    for ( i = 0; i < fade; i++ ) {
        for ( c = 0; c < AI_CHANNELS; c++ ) {
            ramp[i * AI_CHANNELS + c] = (s16)( (s32)ai_tail[c] * (s32)( fade - 1 - i ) / (s32)fade );
        }
    }
    SDL_PutAudioStreamData( ai_stream, ramp, (int)( total * AI_FRAME_BYTES ) );
    free( ramp );
    SDL_FlushAudioStream( ai_stream );
    start = SDL_GetTicks();
    while ( SDL_GetAudioStreamQueued( ai_stream ) > 0 && SDL_GetTicks() - start < AI_DRAIN_MS ) {
        SDL_Delay( 2 );
    }
    hal_log( "hal_ai: played out and faded in %u ms\n", (unsigned)( SDL_GetTicks() - start ) );
}

void hal_audio_shutdown( void ) {
    if ( ai_frames != 0 ) {
        Ai_Report();
    }
    Ai_FadeOut();
    if ( ai_stream != NULL ) {
        SDL_DestroyAudioStream( ai_stream );
        ai_stream = NULL;
        SDL_QuitSubSystem( SDL_INIT_AUDIO );
    }
    if ( ai_wav != NULL ) {
        Ai_WriteWavHeader();
        fclose( ai_wav );
        ai_wav = NULL;
    }
}
