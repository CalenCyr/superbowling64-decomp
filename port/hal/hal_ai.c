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

SB64_WAV=path records every frame as it is queued (22050 Hz stereo s16), with or without a device. At exit (and
under SB64_TRACE every 300 frames) the port prints the frames queued and the range of osAiGetLength.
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
#define AI_FULL_SECONDS     4       /* osAiGetStatus reports the FIFO full past this much queued audio */

static SDL_AudioStream *ai_stream;          /* NULL: the virtual clock */
static SDL_AtomicInt ai_starved;            /* device periods the stream could not fill */
static s32 ai_wanted = TRUE;                /* SB64_AUDIO, and not SB64_FAST */
static u32 ai_rate;
static u32 ai_margin;                       /* sample frames osAiGetLength leaves out */
static u64 ai_queued;                       /* sample frames queued since the start */
static u64 ai_played;                       /* the virtual clock: sample frames played */
static u32 ai_clockRetrace;                 /* the retrace the virtual clock last advanced to */
static u32 ai_clockRemainder;               /* its fraction of a sample frame, in 1/AI_RETRACE_HZ */
static u32 ai_frames;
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
    if ( additional > 0 ) {
        SDL_AddAtomicInt( &ai_starved, 1 );
    }
}

static void Ai_OpenDevice( void ) {
    SDL_AudioSpec spec, device;
    int periodFrames;

    if ( !SDL_InitSubSystem( SDL_INIT_AUDIO ) ) {
        fprintf( stderr, "sb64: no audio: %s\n", SDL_GetError() );
        return;
    }
    spec.format = SDL_AUDIO_S16;
    spec.channels = AI_CHANNELS;
    spec.freq = (int)ai_rate;
    ai_stream = SDL_OpenAudioDeviceStream( SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, Ai_StreamRequest, NULL );
    if ( ai_stream == NULL ) {
        fprintf( stderr, "sb64: no audio device: %s\n", SDL_GetError() );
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
    if ( ai_stream != NULL ) {
        int bytes = SDL_GetAudioStreamQueued( ai_stream );

        return bytes > 0 ? (u32)bytes / AI_FRAME_BYTES : 0;
    }
    Ai_AdvanceClock();
    return (u32)( ai_queued - ai_played );
}

static void Ai_Report( void ) {
    fprintf( stderr, "hal_ai: %u frames, %.1f s queued (%s), osAiGetLength %u..%u samples, %d underruns\n", ai_frames,
             (double)ai_queued / ( ai_rate ? ai_rate : 1 ), ai_stream != NULL ? "device" : "virtual clock",
             ai_lengthMinAll == ~0u ? 0 : ai_lengthMinAll, ai_lengthMaxAll, SDL_GetAtomicInt( &ai_starved ) );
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
    ai_queued += size / AI_FRAME_BYTES;
    if ( ai_stream != NULL ) {
        SDL_PutAudioStreamData( ai_stream, bufPtr, (int)size );
    }
    if ( ai_wav != NULL ) {
        fwrite( bufPtr, 1, size, ai_wav );
        ai_wavBytes += size;
        Ai_WriteWavHeader();
    }
    if ( hal_trace && ai_frames % 300 == 0 ) {
        hal_log( "hal_ai: frame %u at retrace %u: osAiGetLength %u..%u samples, %d underruns\n", ai_frames,
                 hal_retrace_count(), ai_lengthMin, ai_lengthMax, SDL_GetAtomicInt( &ai_starved ) );
        ai_lengthMin = ~0u;
        ai_lengthMax = 0;
    }
    return 0;
}

/* bytes still to play, less the device's margin */
u32 osAiGetLength( void ) {
    u32 pending = Ai_Pending();
    u32 length = pending > ai_margin ? pending - ai_margin : 0;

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

/* full past AI_FULL_SECONDS of queued audio, so a stalled device cannot make the queue grow without bound */
u32 osAiGetStatus( void ) {
    return ai_rate != 0 && Ai_Pending() > AI_FULL_SECONDS * ai_rate ? AI_STATUS_FIFO_FULL : 0;
}

/* ===== Start and end ===== */

void hal_audio_init( void ) {
    const char *audio = getenv( "SB64_AUDIO" );
    const char *wav = getenv( "SB64_WAV" );

    ai_wanted = getenv( "SB64_FAST" ) == NULL && ( audio == NULL || strtol( audio, NULL, 10 ) != 0 );
    if ( wav != NULL && *wav != '\0' ) {
        ai_wav = fopen( wav, "wb" );
        if ( ai_wav == NULL ) {
            fprintf( stderr, "sb64: cannot write %s\n", wav );
        }
    }
}

void hal_audio_shutdown( void ) {
    if ( ai_frames != 0 ) {
        Ai_Report();
    }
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
