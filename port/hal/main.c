/*
main.c -- the port's entry point: loads the ROM, runs the game's main (which starts the boot thread), then the
threads

Usage: sb64 [rom.z64]. Either retail ROM runs: its SHA-1 chooses the version, whose game library is loaded
(hal_rom.c, hal_game.c). Environment: SB64_ROM (the ROM, when no argument is given; else each version's ROM file,
rom.z64 for US and rom.jp.z64 for JP, is looked for in the source tree the port was built from (there rom.z64 or
baserom.jp.z64), beside the executable (on macOS beside the .app), in the data folder and in the current directory,
the first place that has it; when both versions' are found, settings.cfg's rom chooses, US by default), SB64_TRACE (log the HAL's
events to stderr), SB64_SECONDS (stop after that many seconds of retraces), SB64_FAST (no waiting for the 60 Hz
retrace: a retrace whenever no thread is ready), and the renderer's (hal_gfx.c): SB64_SCALE, SB64_HIDDEN, SB64_VSYNC,
SB64_SHOT, SB64_SHOT_DIR, SB64_GFXDUMP (docs/porting.md, stage 3); and the input's (hal_input.c, in_sdl.c):
SB64_PRESS, SB64_INPUT (stage 4); and the audio's (hal_ai.c): SB64_AUDIO, SB64_WAV (stage 5); SB64_SETTINGS, the
settings file (settings.c; docs/porting.md, "Settings"). A packaged build (SB64_PACKAGE) also writes its messages to
sb64.log in the data folder (hal_log.c).
*/

#include <stdio.h>
#include <stdlib.h>

#include <SDL3/SDL_stdinc.h>

#include "port/prelude.h"
#include "port/settings.h"

/* LeakSanitizer: the system's SDL3 and GL driver keep a few allocations past SDL_Quit */
const char *__lsan_default_suppressions( void );
const char *__lsan_default_suppressions( void ) {
    return "leak:libSDL3.so\n";
}

/* whether path names a file that can be read */
static int Port_Readable( const char *path ) {
    FILE *f = fopen( path, "rb" );

    if ( f == NULL ) {
        return 0;
    }
    fclose( f );
    return 1;
}

/* the first place that has the ROM file of version v, or NULL: the source tree (not in a packaged build), the
   game's folder (beside the executable, or on macOS beside the .app), the data folder, else the current directory */
static const char *Port_FindRom( const portVersion_t *v, char *path, int size ) {
    char dir[1024];

#ifdef SB64_ROOT
    SDL_snprintf( path, size, "%s/%s", SB64_ROOT, v->romTree );
    if ( Port_Readable( path ) ) {
        return path;
    }
#endif
    if ( Cfg_GameDir( dir, sizeof( dir ) ) ) {
        SDL_snprintf( path, size, "%s%s", dir, v->romFile );
        if ( Port_Readable( path ) ) {
            return path;
        }
    }
    if ( Cfg_DataDir( NULL, dir, sizeof( dir ) ) ) {
        SDL_snprintf( path, size, "%s%s", dir, v->romFile );
        if ( Port_Readable( path ) ) {
            return path;
        }
    }
    SDL_strlcpy( path, v->romFile, size );
    return Port_Readable( path ) ? path : NULL;
}

/* the default ROM: the version's that settings.cfg's rom names when its file is found, else the first version's
   (US) found, else the next's; with none, the first version's file name (for the message) */
static const char *Port_DefaultRom( void ) {
    static char paths[2][2048];
    const char *found = NULL;
    int i;

    for ( i = 0; i < port_versionCount && i < 2; i++ ) {
        const char *path = Port_FindRom( &port_versions[i], paths[i], sizeof( paths[i] ) );

        if ( path != NULL && ( found == NULL || SDL_strcmp( port_versions[i].name, port_settings.rom ) == 0 ) ) {
            found = path;
        }
    }
    return found != NULL ? found : port_versions[0].romFile;
}

#undef main
int main( int argc, char **argv ) {
    const char *rom = argc > 1 ? argv[1] : getenv( "SB64_ROM" );
    char folder[1024];

    hal_console_init();
    hal_trace = getenv( "SB64_TRACE" ) != NULL;
    Cfg_DataDir( NULL, folder, sizeof( folder ) );  /* chooses the data folder and prints it */
    Settings_Load();
    hal_rom_init( rom != NULL ? rom : Port_DefaultRom() );
    hal_game_load();
    hal_gfx_init();
    hal_input_init();
    hal_audio_init();
    port_game->gameMain();
    hal_os_run();
    hal_audio_shutdown();
    hal_input_shutdown();
    hal_gfx_shutdown();
    return 0;
}
