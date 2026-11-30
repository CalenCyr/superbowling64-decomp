/*
log.h -- the port's messages (hal_log.c): stderr and, in a packaged build, the log file; fatal errors

A packaged build (SB64_PACKAGE) writes every message to sb64.log in the data folder as well, truncated at each
start, since a game started from a file manager, a .app bundle or a Windows GUI program has no terminal to show
stderr. A fatal error is also shown in a message box (unless SB64_HIDDEN is set). Plain C types only: the HAL's files
and the SDL backends both use it.
*/

#ifndef PORT_LOG_H
#define PORT_LOG_H

#include <stdarg.h>

/* a message: stderr, and the log file when one is open */
__attribute__(( format( printf, 1, 2 ) )) void hal_print( const char *fmt, ... );
void hal_vprint( const char *fmt, va_list ap );
/* a message when SB64_TRACE is set (hal_trace) */
void hal_log( const char *fmt, ... );

/* a problem the player can fix (the ROM, the graphics driver): "sb64: <message>" printed, the message in a box,
   exit status 1 */
__attribute__(( noreturn, format( printf, 1, 2 ) )) void hal_fatal( const char *fmt, ... );
/* an error inside the port: the message printed as given and in a box, then abort() */
__attribute__(( noreturn, format( printf, 1, 2 ) )) void hal_panic( const char *fmt, ... );

/* opens dir's sb64.log (dir ends in a separator), truncated, for hal_print; SDL's own log goes there too. Called
   once, by the data folder's choice (settings.c), in a packaged build */
void hal_log_open( const char *dir );
/* Windows, packaged (a GUI program): stderr goes to the console of the program that started the game, when it has
   one and stderr goes nowhere else; elsewhere nothing */
void hal_console_init( void );

#endif
