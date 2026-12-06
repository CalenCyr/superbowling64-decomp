/*
hal_ovl.c -- the seven overlays, linked into the game library (port/game/gamelib.c)

On the N64, Game_Thread loads a scene's overlay file into the shared slot and clears the rest of the slot up to
the overlay's bss end, so each scene start sees the overlay's initial .data and a zeroed .bss. Here each overlay's
.data and .bss are sections of their own (port/CMakeLists.txt, per object format); their initial .data is saved at
startup and copied back, and their .bss cleared, on each scene start.

The copies are byte loops without sanitizer instrumentation: the sections hold ASan's redzones between globals.

SB64_SCENE=n (SCENE_*, overlay.h) starts scene n in place of the opening, the first scene Game_Thread loads. This is
a port-only way into the development scenes that the retail game never selects (cacode 1, pvcode 2, whose R starts
the floor grid editor, mgcode 5).

skip_intro (settings.cfg) starts the opening at the title (OP_Frame's mode 1) in place of its two logo screens
(modes 0xA and 0): OP_Init still runs first and still chooses the Controller Pak menu (Start held at power-on)
or the no-controller screen, which skip_intro leaves as they are. The logos initialise nothing: the settings are
loaded from the Controller Pak after the title, when Start leaves it (OP_CheckSettings, mode 2), and the title
starts its own music.
*/

#include <stdlib.h>

#include "port/prelude.h"
#include "overlay.h"
#include "game.h"
#include "opcode/opcode.h"
#include "port/settings.h"

/* Each overlay's .data and .bss bounds (port/CMakeLists.txt puts them in sections of their own). An overlay can
   have an empty .data or .bss (clang -O3 moves opcode's never-written data to .rodata): its bounds are then equal,
   or null, and there is nothing to restore. */
#if defined( _WIN32 )
/* PE: the linker sorts the grouped sections .data$ovl_<name>_a, _m (the overlay's .data) and _z, likewise for .bss,
   so these markers enclose the overlay's sections; the start markers' own byte is copied and cleared with them.
   A marker's section must have its overlay section's kind (initialised or not), else the linker keeps the two
   apart: a section attribute makes initialised data even of a zero object, so the bss markers take clang's
   #pragma clang section, which keeps them uninitialised. */
#ifndef __clang__
#error "the Windows build needs clang (the overlays' bss markers use #pragma clang section)"
#endif
#define HAL_STR( x ) #x
#define HAL_XSTR( x ) HAL_STR( x )
#define HAL_BSS_SECTION( s ) _Pragma( HAL_XSTR( clang section bss = HAL_STR( s ) ) )
#define HAL_OVERLAY( name ) \
    __attribute__(( section( ".data$ovl_" #name "_a" ) )) u8 hal_ovl_##name##_data[1] = { 1 }; \
    __attribute__(( section( ".data$ovl_" #name "_z" ) )) u8 hal_ovl_##name##_dataEnd[1] = { 1 }; \
    HAL_BSS_SECTION( .bss$ovl_##name##_a ) u8 hal_ovl_##name##_bss[1]; \
    HAL_BSS_SECTION( .bss$ovl_##name##_z ) u8 hal_ovl_##name##_bssEnd[1]; \
    HAL_BSS_SECTION()
#define HAL_BOUNDS( name ) \
    hal_ovl_##name##_data, hal_ovl_##name##_dataEnd, hal_ovl_##name##_bss, hal_ovl_##name##_bssEnd
#elif defined( __APPLE__ )
/* Mach-O: ld64's bounds of the sections __DATA,ovl_<name>_d and _b (an absent section has equal bounds) */
#define HAL_OVERLAY( name ) \
    extern u8 hal_ovl_##name##_data[] __asm( "section$start$__DATA$ovl_" #name "_d" ); \
    extern u8 hal_ovl_##name##_dataEnd[] __asm( "section$end$__DATA$ovl_" #name "_d" ); \
    extern u8 hal_ovl_##name##_bss[] __asm( "section$start$__DATA$ovl_" #name "_b" ); \
    extern u8 hal_ovl_##name##_bssEnd[] __asm( "section$end$__DATA$ovl_" #name "_b" );
#define HAL_BOUNDS( name ) \
    hal_ovl_##name##_data, hal_ovl_##name##_dataEnd, hal_ovl_##name##_bss, hal_ovl_##name##_bssEnd
#else
/* ELF: the linker's __start_ and __stop_ symbols of the sections ovl_<name>_data and _bss. Weak: for a section
   that is absent the linker defines no bounds; both stay null. */
#define HAL_OVERLAY( name ) \
    extern u8 __start_ovl_##name##_data[] __attribute__(( weak )), __stop_ovl_##name##_data[] __attribute__(( weak )); \
    extern u8 __start_ovl_##name##_bss[] __attribute__(( weak )), __stop_ovl_##name##_bss[] __attribute__(( weak ));
#define HAL_BOUNDS( name ) \
    __start_ovl_##name##_data, __stop_ovl_##name##_data, __start_ovl_##name##_bss, __stop_ovl_##name##_bss
#endif
HAL_OVERLAY( gacode )
HAL_OVERLAY( rscode )
HAL_OVERLAY( gscode )
HAL_OVERLAY( cacode )
HAL_OVERLAY( pvcode )
HAL_OVERLAY( mgcode )
HAL_OVERLAY( opcode )

typedef struct {
    const char *name;
    void ( *init )( void );
    u8 *data, *dataEnd;
    u8 *bss, *bssEnd;
    u8 *initialData;
} halOverlay_t;

#define HAL_ENTRY( name, init ) { #name, init, HAL_BOUNDS( name ), NULL }

/* by SCENE_* */
static halOverlay_t hal_overlays[] = {
    HAL_ENTRY( gacode, GA_Init ),
    HAL_ENTRY( cacode, CA_Init ),
    HAL_ENTRY( pvcode, PV_Init ),
    HAL_ENTRY( opcode, OP_Init ),
    HAL_ENTRY( gscode, GS_Init ),
    HAL_ENTRY( mgcode, MG_Init ),
    HAL_ENTRY( rscode, RS_Init ),
};

__attribute__(( no_sanitize( "address" ) )) static void Hal_Copy( u8 *dst, const u8 *src, uintptr_t size ) {
    uintptr_t i;

    for ( i = 0; i < size; i++ ) {
        dst[i] = src[i];
    }
}

__attribute__(( no_sanitize( "address" ) )) static void Hal_Clear( u8 *dst, uintptr_t size ) {
    uintptr_t i;

    for ( i = 0; i < size; i++ ) {
        dst[i] = 0;
    }
}

/* saves each overlay's initial .data, before any game code runs */
__attribute__(( constructor )) static void Hal_SaveOverlays( void ) {
    u32 i;

    for ( i = 0; i < sizeof( hal_overlays ) / sizeof( hal_overlays[0] ); i++ ) {
        halOverlay_t *o = &hal_overlays[i];
        uintptr_t size = (uintptr_t)( o->dataEnd - o->data );
        o->initialData = malloc( size ? size : 1 );
        Hal_Copy( o->initialData, o->data, size );
    }
}

/* OP_Init, then the title in place of the logos (skip_intro) */
static void Hal_OpeningAtTitle( void ) {
    OP_Init();
    if ( op_nextMode == 10 ) {
        hal_log( "hal_ovl: skip_intro: the opening starts at the title\n" );
        op_nextMode = 1;
    }
}

void ( *Port_LoadOverlay( s32 scene ) )( void ) {
    static s32 firstDone;
    const char *start = getenv( "SB64_SCENE" );
    halOverlay_t *o;

    if ( !firstDone ) {
        firstDone = TRUE;
        if ( start != NULL && *start != '\0' ) {
            scene = (s32)strtol( start, NULL, 10 );
            game_scene = scene;
        }
    }
    if ( scene < 0 || scene >= (s32)( sizeof( hal_overlays ) / sizeof( hal_overlays[0] ) ) ) {
        return NULL;
    }
    o = &hal_overlays[scene];
    Hal_Copy( o->data, o->initialData, (uintptr_t)( o->dataEnd - o->data ) );
    Hal_Clear( o->bss, (uintptr_t)( o->bssEnd - o->bss ) );
    hal_log( "hal_ovl: scene %d, %s (.data 0x%lX bytes, .bss 0x%lX bytes)\n", scene, o->name,
             (unsigned long)( o->dataEnd - o->data ), (unsigned long)( o->bssEnd - o->bss ) );
    if ( scene == SCENE_OPCODE && port_settings.skipIntro ) {
        return Hal_OpeningAtTitle;
    }
    return o->init;
}
