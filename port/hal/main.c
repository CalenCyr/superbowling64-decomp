/*
main.c -- the port's entry point: loads the ROM, runs the game's main (which starts the boot thread), then the
threads

Usage: sb64 [rom.z64]. Environment: SB64_ROM (the ROM, when no argument is given; else rom.z64 in the source tree
the port was built from, beside the executable, or in the current directory, the first that exists), SB64_TRACE (log the HAL's
events to stderr), SB64_SECONDS (stop after that many seconds of retraces), SB64_FAST (no waiting for the 60 Hz
retrace: a retrace whenever no thread is ready), and the renderer's (hal_gfx.c): SB64_SCALE, SB64_HIDDEN, SB64_VSYNC,
SB64_SHOT, SB64_SHOT_DIR, SB64_GFXDUMP (docs/porting.md, stage 3); and the input's (hal_input.c, in_sdl.c):
SB64_PRESS, SB64_INPUT (stage 4); and the audio's (hal_ai.c): SB64_AUDIO, SB64_WAV (stage 5); SB64_SETTINGS, the
settings file (settings.c; docs/porting.md, "Settings").
*/

#include <stdio.h>
#include <stdlib.h>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#include "port/prelude.h"
#include "port/settings.h"

void game_main( void );

/* LeakSanitizer: the system's SDL3 and GL driver keep a few allocations past SDL_Quit */
const char *__lsan_default_suppressions( void );
const char *__lsan_default_suppressions( void ) {
    return "leak:libSDL3.so\n";
}

/* the default ROM: rom.z64 in the source tree, beside the executable, or in the current directory */
static const char *Port_DefaultRom( void ) {
    static char path[2048];
    const char *base = SDL_GetBasePath();
    FILE *f;

    if ( ( f = fopen( SB64_ROOT "/rom.z64", "rb" ) ) != NULL ) {
        fclose( f );
        return SB64_ROOT "/rom.z64";
    }
    if ( base != NULL ) {
        SDL_snprintf( path, sizeof( path ), "%srom.z64", base );
        if ( ( f = fopen( path, "rb" ) ) != NULL ) {
            fclose( f );
            return path;
        }
    }
    return "rom.z64";
}

#undef main
int main( int argc, char **argv ) {
    const char *rom = argc > 1 ? argv[1] : getenv( "SB64_ROM" );
    char folder[1024];

    hal_trace = getenv( "SB64_TRACE" ) != NULL;
    Cfg_DataDir( NULL, folder, sizeof( folder ) );  /* chooses the data folder and prints it */
    Settings_Load();
    hal_rom_init( rom != NULL ? rom : Port_DefaultRom() );
    hal_gfx_init();
    hal_input_init();
    hal_audio_init();
    game_main();
    hal_os_run();
    hal_audio_shutdown();
    hal_input_shutdown();
    hal_gfx_shutdown();
    return 0;
}
