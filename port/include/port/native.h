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

#endif
