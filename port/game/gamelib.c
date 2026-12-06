/*
gamelib.c -- the game library's one export (port/include/port/version.h): what the HAL uses of this version's game

port/game/ is compiled into each version's game library with the game (port/CMakeLists.txt): hal_ovl.c, hal_files.c
and hal_libc.c name the game's own symbols or are its C runtime, so each version has its own copy; port/hal/ is the
executable, the same for both versions.
*/

#include "port/prelude.h"
#include "boot.h"
#include "fat.h"
#include "input.h"

#ifdef _WIN32
#define PORT_EXPORT __declspec( dllexport )   /* the DLL's only export (no other is then exported) */
#else
#define PORT_EXPORT __attribute__(( visibility( "default" ) ))
#endif

void game_main( void );  /* the game's main (prelude.h) */

PORT_EXPORT const portGame_t *Port_GameLib( void );

const portGame_t *Port_GameLib( void ) {
    static const portGame_t game = {
        SB64_VERSION_NAME,
        game_main,
        sched_framebuffers,
        sched_gfxFrames[1].list,
        &cont_noteCompany,
        &cont_noteGameCode,
        &cont_noteGameName,
        &cont_noteExtName,
        FAT_GetFileSize,
        FAT_ReadFile,
    };

    return &game;
}
