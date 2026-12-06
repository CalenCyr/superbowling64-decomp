/*
prelude.h -- forced into every game, libkmc and ultralib gu translation unit of the native build (-include)

The game's C runtime names (the game's own strcpy, libkmc's math and string functions, libultra's memcpy and
sprintf) are also the host C library's. The game declares them with its own types (a 32-bit size_t, strcpy
returning nothing), so its calls must not reach the host's functions directly. Every such name is renamed here,
consistently in the definitions and the call sites: the libkmc and game definitions keep their own code under the
new name, and the libultra ones are supplied by the port (hal_libc.c), forwarding to the host with the host's
types. Port code that does not include this file sees the host's names unchanged.
*/

#ifndef PORT_PRELUDE_H
#define PORT_PRELUDE_H

/* the game's entry point: the host's main is the port's (port/hal/main.c) */
#define main            game_main

/* libultra's C library (os_libc.h and libc.h): supplied by hal_libc.c */
#define memcpy          ultra_memcpy
#define strlen          ultra_strlen
#undef strchr                   /* glibc's <string.h> may define it as a macro (port code includes it first) */
#define strchr          ultra_strchr
#define bzero           ultra_bzero
#define bcopy           ultra_bcopy
#define bcmp            ultra_bcmp
#define sprintf         ultra_sprintf

/* libkmc's memory functions (memmove.c, memcmp.c) and strncmp: their reconstruction relies on gcc 2.7.2's cast-as-lvalue
   extension and on big-endian word compares, so the port supplies them (hal_libc.c) */
#define memset          kmc_memset
#define memmove         kmc_memmove
#define memcmp          kmc_memcmp
#define strncmp         kmc_strncmp

/* the game's own strcpy (unit 4890) */
#define strcpy          game_strcpy

/* libkmc, compiled from src/libkmc */
#define strcat          kmc_strcat
#define atoi            kmc_atoi
#define atol            kmc_atol
#define rand            kmc_rand
#define srand           kmc_srand
#define sqrt            kmc_sqrt
#define atan            kmc_atan
#define atan2           kmc_atan2
#define asin            kmc_asin
#define acos            kmc_acos
#define matherr         kmc_matherr
#define errno           kmc_errno
#define _ctype          kmc_ctype

/* ultralib's gu sinf and cosf (the user's ruling: gu math from ultralib), compiled from lib/ultralib/src/gu */
#define sinf            ultra_sinf
#define cosf            ultra_cosf

/* no asm prelude, and INCLUDE_ASM and INCLUDE_RODATA expand to nothing (include_asm.h) */
#define NO_INCLUDE_ASM

#undef NULL  /* common.h defines it as 0, as the game expects */

/* the SDK's declarations, then the port's replacements of its address macros */
#include "libultra.h"
#include "port/native.h"
#include "port/port.h"

#endif
