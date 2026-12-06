/*
native.h -- the native build's replacements for the SDK's address conversions (included by prelude.h after
libultra.h)

The port has no N64 memory map: a host pointer is what the renderer and the audio code receive, so every
virtual-to-physical conversion is the identity, carried in a uintptr_t so that no address is truncated.
*/

#ifndef PORT_NATIVE_H
#define PORT_NATIVE_H

#include <stdint.h>

#undef OS_K0_TO_PHYSICAL
#undef OS_K1_TO_PHYSICAL
#undef OS_PHYSICAL_TO_K0
#undef OS_PHYSICAL_TO_K1
#define OS_K0_TO_PHYSICAL( x )  ( (uintptr_t)( x ) )
#define OS_K1_TO_PHYSICAL( x )  ( (uintptr_t)( x ) )
#define OS_PHYSICAL_TO_K0( x )  ( (void *)(uintptr_t)( x ) )
#define OS_PHYSICAL_TO_K1( x )  ( (void *)(uintptr_t)( x ) )

#undef K0_TO_K1
#undef K1_TO_K0
#undef K0_TO_PHYS
#undef K1_TO_PHYS
#undef KDM_TO_PHYS
#undef PHYS_TO_K0
#undef PHYS_TO_K1
#define K0_TO_K1( x )           ( (uintptr_t)( x ) )
#define K1_TO_K0( x )           ( (uintptr_t)( x ) )
#define K0_TO_PHYS( x )         ( (uintptr_t)( x ) )
#define K1_TO_PHYS( x )         ( (uintptr_t)( x ) )
#define KDM_TO_PHYS( x )        ( (uintptr_t)( x ) )
#define PHYS_TO_K0( x )         ( (uintptr_t)( x ) )
#define PHYS_TO_K1( x )         ( (uintptr_t)( x ) )

/* osVirtualToPhysical (21 sites): the identity, without the declared u32 result */
#define osVirtualToPhysical( p )    ( (uintptr_t)( p ) )

/* The ROM segments' bounds, which the game passes to PI DMA as ROM offsets. The retail link gives them as absolute
   symbols (build/superbowling.map), which fat.h, archive.h and gamesnd.h declare as u8 arrays; here they are those
   values as u8 pointers, since a position-independent host image (PE, Mach-O) can't address an absolute symbol.
   The values are the game library's version's, from its splat configuration (sb64_version.h, port/CMakeLists.txt;
   SB64_GAME: the code of a game library, port/include/port/version.h). The HAL has the loaded version's in
   port_version. */
#ifdef SB64_GAME
#include "sb64_version.h"
#define fat_ROM_START           ( (u8 *)SB64_SEG_FAT_START )
#define fat_ROM_END             ( (u8 *)SB64_SEG_FAT_END )
#define knstatic_ROM_START      ( (u8 *)SB64_SEG_KNSTATIC_START )
#define knstatic_ROM_END        ( (u8 *)SB64_SEG_KNSTATIC_END )
#define str_ROM_START           ( (u8 *)SB64_SEG_STR_START )
#define bgmwbk_ROM_START        ( (u8 *)SB64_SEG_BGMWBK_START )
#define sewbk_ROM_START         ( (u8 *)SB64_SEG_SEWBK_START )
#endif

#endif
