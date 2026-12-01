/*
hal_log.c -- the port's messages (port/include/port/log.h): stderr and, in a packaged build, sb64.log in the data
folder; fatal errors in a message box; the console of a packaged Windows build

Every message the HAL prints goes through hal_print, which writes it to stderr and, once hal_log_open has opened the
log file, to the file as well, flushed at once, so a crash loses nothing that was printed before it. A packaged
build opens the log on all hosts: a Windows GUI program, a macOS .app and a game started from a Linux file manager
all lack a terminal. The log's first line names the commit the package was built from. A Windows packaged build is
a GUI program (no console window opens with it); started from a terminal, it prints there too, through the console
it attaches to (hal_console_init).
*/

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include <SDL3/SDL.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "port/log.h"

#define HAL_LOG_NAME    "sb64.log"

static FILE *hal_logFile;
static char hal_logPath[1100];

void hal_vprint( const char *fmt, va_list ap ) {
    va_list copy;

    va_copy( copy, ap );
    vfprintf( stderr, fmt, ap );
    if ( hal_logFile != NULL ) {
        vfprintf( hal_logFile, fmt, copy );
        fflush( hal_logFile );
    }
    va_end( copy );
}

void hal_print( const char *fmt, ... ) {
    va_list ap;

    va_start( ap, fmt );
    hal_vprint( fmt, ap );
    va_end( ap );
}

/* ===== The log file ===== */

/* SDL's own messages (errors and warnings by default), into the log as well */
static void SDLCALL Hal_SdlLog( void *userdata, int category, SDL_LogPriority priority, const char *message ) {
    static const char *const names[] = { "", "trace", "verbose", "debug", "info", "warning", "error", "critical" };

    (void)userdata;
    (void)category;
    hal_print( "SDL %s: %s\n", priority > 0 && priority < (int)SDL_arraysize( names ) ? names[priority] : "log",
               message );
}

void hal_log_open( const char *dir ) {
    if ( hal_logFile != NULL ) {
        return;
    }
    SDL_snprintf( hal_logPath, sizeof( hal_logPath ), "%s%s", dir, HAL_LOG_NAME );
    if ( ( hal_logFile = fopen( hal_logPath, "w" ) ) == NULL ) {
        hal_print( "sb64: can't write %s\n", hal_logPath );
        return;
    }
    SDL_SetLogOutputFunction( Hal_SdlLog, NULL );
#ifdef SB64_COMMIT
    /* the log's first line: the commit the package was built from (CMakeLists.txt), so a report names its build */
    hal_print( "sb64: built from commit %s\n", SB64_COMMIT );
#endif
}

/* ===== Fatal errors ===== */

/* msg printed, and unless the window is hidden (SB64_HIDDEN) shown in a box with where the log is */
static void Hal_Report( const char *printed, const char *msg ) {
    char box[2200];

    hal_print( "%s%s\n", printed, msg );
    if ( getenv( "SB64_HIDDEN" ) != NULL ) {
        return;
    }
    if ( hal_logFile != NULL ) {
        SDL_snprintf( box, sizeof( box ), "%s\n\nThe log is %s", msg, hal_logPath );
    } else {
        SDL_strlcpy( box, msg, sizeof( box ) );
    }
    SDL_ShowSimpleMessageBox( SDL_MESSAGEBOX_ERROR, "Super Bowling 64", box, NULL );
}

void hal_fatal( const char *fmt, ... ) {
    char msg[1024];
    va_list ap;

    va_start( ap, fmt );
    vsnprintf( msg, sizeof( msg ), fmt, ap );
    va_end( ap );
    Hal_Report( "sb64: ", msg );
    exit( 1 );
}

void hal_panic( const char *fmt, ... ) {
    char msg[1024];
    va_list ap;

    va_start( ap, fmt );
    vsnprintf( msg, sizeof( msg ), fmt, ap );
    va_end( ap );
    Hal_Report( "", msg );
    abort();
}

/* ===== The console ===== */

void hal_console_init( void ) {
#if defined( _WIN32 ) && defined( SB64_PACKAGE )
    HANDLE err = GetStdHandle( STD_ERROR_HANDLE );

    /* a GUI program has no console; stderr is kept when the parent gave it one (a pipe, a file, an MSYS2 shell) */
    if ( ( err == NULL || err == INVALID_HANDLE_VALUE ) && AttachConsole( ATTACH_PARENT_PROCESS ) ) {
        if ( freopen( "CONOUT$", "w", stderr ) != NULL ) {
            setvbuf( stderr, NULL, _IONBF, 0 );
        }
    }
#endif
}
