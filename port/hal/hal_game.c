/*
hal_game.c -- loads the game library of the ROM's version (port/include/port/version.h)

The library (sb64-us or sb64-jp, SB64_LIB_SUFFIX: .so, .dll, or on macOS a bundle's .so) is looked for beside the
executable, then in ../lib (an AppImage's usr/lib, beside usr/bin) and ../Frameworks (a macOS app's
Contents/Frameworks, beside Contents/MacOS); SDL loads it (dlopen, LoadLibrary) and the one symbol PORT_GAME_LIB
gives its game.
*/

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_loadso.h>
#include <SDL3/SDL_stdinc.h>

#include "port/prelude.h"

const portGame_t *port_game;

/* the executable's folder: SDL_GetBasePath, except in a macOS .app, where it is Contents/Resources/ */
static void Hal_ExeDir( char *out, size_t size ) {
    const char *base = SDL_GetBasePath();
    char *res;

    SDL_strlcpy( out, base != NULL ? base : "", size );
#ifdef __APPLE__
    if ( ( res = SDL_strstr( out, ".app/Contents/Resources/" ) ) != NULL ) {
        SDL_strlcpy( res, ".app/Contents/MacOS/", size - (size_t)( res - out ) );
    }
#else
    (void)res;
#endif
}

void hal_game_load( void ) {
    static const char *const dirs[] = { "", "../lib/", "../Frameworks/" };
    char dir[1024], path[1200];
    SDL_SharedObject *lib = NULL;
    portGameLib_t gameLib;
    size_t i;

    Hal_ExeDir( dir, sizeof( dir ) );
    for ( i = 0; i < SDL_arraysize( dirs ) && lib == NULL; i++ ) {
        SDL_snprintf( path, sizeof( path ), "%s%s%s" SB64_LIB_SUFFIX, dir, dirs[i], port_version->library );
        if ( ( lib = SDL_LoadObject( path ) ) == NULL ) {
            hal_log( "hal_game: %s: %s\n", path, SDL_GetError() );
        }
    }
    if ( lib == NULL ) {
        hal_fatal( "cannot load the game of %s: %s" SB64_LIB_SUFFIX " is not beside the game (%s). Unpack the whole "
                   "package.", port_version->title, port_version->library, SDL_GetError() );
    }
    gameLib = (portGameLib_t)SDL_LoadFunction( lib, PORT_GAME_LIB );
    if ( gameLib == NULL || ( port_game = gameLib() ) == NULL ||
         SDL_strcmp( port_game->version, port_version->name ) != 0 ) {
        hal_fatal( "%s is not the game of %s", path, port_version->title );
    }
    hal_print( "sb64: game %s\n", path );
}
