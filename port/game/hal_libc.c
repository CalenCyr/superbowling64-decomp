/*
hal_libc.c -- the C library routines the game gets from libultra, and libkmc's that the port does not compile
(prelude.h renames them in the game's code); each game library has its own copy (port/game/gamelib.c)

The game declares their sizes as its 32-bit size_t; each forwards to the host's routine with the host's types.
*/

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* libultra */

void *ultra_memcpy( void *dst, const void *src, unsigned int n ) {
    return memcpy( dst, src, n );
}

unsigned int ultra_strlen( const char *s ) {
    return (unsigned int)strlen( s );
}

char *ultra_strchr( const char *s, int c ) {
    return strchr( s, c );
}

void ultra_bzero( void *p, int n ) {
    memset( p, 0, (unsigned int)n );
}

void ultra_bcopy( const void *src, void *dst, int n ) {
    memmove( dst, src, (unsigned int)n );
}

int ultra_bcmp( const void *a, const void *b, int n ) {
    return memcmp( a, b, (unsigned int)n );
}

/* libultra's sprintf: the game's formats (%d, %x, %s, %c, %f with widths) mean the same to the host's */
int ultra_sprintf( char *s, const char *fmt, ... ) {
    va_list args;
    int n;

    va_start( args, fmt );
    n = vsprintf( s, fmt, args );
    va_end( args );
    return n;
}

/* libkmc's memory and string routines (src/libkmc/memmove.c, memcmp.c and strncmp.c are not compiled) */

void *kmc_memset( void *dst, int c, unsigned int n ) {
    return memset( dst, c, n );
}

void *kmc_memmove( void *dst, const void *src, unsigned int n ) {
    return memmove( dst, src, n );
}

int kmc_memcmp( const void *a, const void *b, unsigned int n ) {
    return memcmp( a, b, n );
}

int kmc_strncmp( const char *a, const char *b, unsigned int n ) {
    return strncmp( a, b, n );
}

/* libkmc's errno (its definition is not in the reconstructed units) */
int kmc_errno;

/* ultralib's libm_vals.s: the quiet NaN sinf and cosf return for an argument out of range */
static const unsigned int hal_qnanBits = 0x7F810000;
float __libm_qnan_f;

__attribute__(( constructor )) static void Hal_InitLibm( void ) {
    memcpy( &__libm_qnan_f, &hal_qnanBits, sizeof( __libm_qnan_f ) );
}

/* ultralib's sinf and cosf define __sinf and __cosf and name them by #pragma weak, whose names gcc does not
   macro-expand: the game's calls (renamed by prelude.h) reach them here */
float __sinf( float x );
float __cosf( float x );

float ultra_sinf( float x ) {
    return __sinf( x );
}

float ultra_cosf( float x ) {
    return __cosf( x );
}
