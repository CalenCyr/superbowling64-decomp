/*
hal_mem.c -- host storage for what the N64 build places at fixed addresses or in binary segments

The link's own objects (the KNSTATICSYS file and the RDP FIFO after main, the depth buffer in low RAM, the RAM
above the link) become host arrays here. The microcode objects become placeholders: the port runs no microcode,
and the game only takes their addresses for its tasks and gSPLoadUcodeL.
*/

#include "port/prelude.h"
#include "boot.h"
#include "fat.h"
#include "ground.h"
#include "port/disk.h"

#include <stdio.h>
#include <stdlib.h>

/* the KNSTATICSYS file as main reads it (0x100 bytes, big-endian), and the objects inside it that the game names,
   built from it by Port_ConvertStaticFile in host order, with 16-byte Gfx */
u8 boot_staticFile[KNSTATIC_SIZE] __attribute__(( aligned( 16 ) ));
Vp scene_viewport;
Gfx scene_rspInitDl[( KNSTATIC_RDPINIT - KNSTATIC_RSPINIT ) / 8];
Gfx scene_rdpInitDl[( KNSTATIC_SIZE - KNSTATIC_RDPINIT ) / 8];
u64 sched_rdpFifo[SCHED_FIFO_LEN];
u16 scene_depthBuffer[320 * 240];
u8 port_ram[PORT_RAM_SIZE] __attribute__(( aligned( 16 ) ));

/* the BW64FAT table in its runtime layout (Port_LoadFatTable): the retail file holds 28 entries */
#define HAL_FAT_ENTRIES 64
#ifdef __APPLE__
/* Mach-O has no aliases: the storage takes fat_table's symbol name itself */
struct {
    u8 magic[8];
    FatEntry entries[HAL_FAT_ENTRIES];
} hal_fatTable __asm__( "_fat_table" );
#else
static struct {
    u8 magic[8];
    FatEntry entries[HAL_FAT_ENTRIES];
} hal_fatTable;
extern FatTable fat_table __attribute__(( alias( "hal_fatTable" ) ));
#endif

/* microcode placeholders */
long long int rspbootTextStart[1], rspbootTextEnd[1];
long long int gspF3DEX2_Rej_fifoTextStart[1], gspF3DEX2_Rej_fifoDataStart[1];
long long int gspF3DEX2_fifoTextStart[1], gspF3DEX2_fifoDataStart[1];
long long int gspL3DEX2_fifoTextStart[1], gspL3DEX2_fifoDataStart[1];
long long int aspMainTextStart[1], aspMainDataStart[1];

void Port_ClearStaticRam( void ) {
    __builtin_memset( boot_staticFile, 0, sizeof( boot_staticFile ) );
    __builtin_memset( sched_rdpFifo, 0, sizeof( sched_rdpFifo ) );
    __builtin_memset( port_ram, 0, sizeof( port_ram ) );
}

/* fat_table's storage, for hal_rom.c */
FatEntry *hal_fat_entries( s32 *count ) {
    *count = HAL_FAT_ENTRIES;
    return hal_fatTable.entries;
}

u8 *hal_fat_magic( void ) {
    return hal_fatTable.magic;
}

/* ===== KNSTATICSYS ===== */

static u32 Hal_MemBe32( const u8 *p ) {
    return ( (u32)p[0] << 24 ) | ( (u32)p[1] << 16 ) | ( (u32)p[2] << 8 ) | p[3];
}

/*
One display list of the file, from disk offset start to end, into list: each 8-byte command becomes a Gfx with the
same words. An address operand (the file's own objects, at its N64 load address) becomes the host object's.
*/
static void Hal_ConvertStaticList( Gfx *list, u32 start, u32 end ) {
    u32 off;

    for ( off = start; off < end; off += 8, list++ ) {
        u32 w0 = Hal_MemBe32( boot_staticFile + off );
        u32 w1 = Hal_MemBe32( boot_staticFile + off + 4 );

        list->words.w0 = w0;
        list->words.w1 = w1;
        switch ( w0 >> 24 ) {
        case G_MOVEMEM:
        case G_DL:
        case G_VTX:
        case G_MTX:
        case G_SETTIMG:
        case G_SETZIMG:
        case G_SETCIMG:
            if ( w1 == KNSTATIC_VRAM + KNSTATIC_VIEWPORT ) {
                list->words.w1 = (uintptr_t)&scene_viewport;
            } else {
                fprintf( stderr, "hal_mem: KNSTATICSYS command at 0x%X names 0x%08X, not one of its objects\n", off,
                         w1 );
                abort();
            }
            break;
        }
    }
}

void Port_ConvertStaticFile( void ) {
    s32 i;

    for ( i = 0; i < 4; i++ ) {
        const u8 *p = boot_staticFile + KNSTATIC_VIEWPORT + i * 2;

        scene_viewport.vp.vscale[i] = (s16)( ( p[0] << 8 ) | p[1] );
        scene_viewport.vp.vtrans[i] = (s16)( ( p[8] << 8 ) | p[9] );
    }
    Hal_ConvertStaticList( scene_rspInitDl, KNSTATIC_RSPINIT, KNSTATIC_RDPINIT );
    Hal_ConvertStaticList( scene_rdpInitDl, KNSTATIC_RDPINIT, KNSTATIC_SIZE );
    hal_log( "hal_mem: KNSTATICSYS, viewport %d x %d, display lists of %d and %d commands\n",
             scene_viewport.vp.vscale[0] / 2, scene_viewport.vp.vscale[1] / 2,
             (s32)( sizeof( scene_rspInitDl ) / sizeof( Gfx ) ), (s32)( sizeof( scene_rdpInitDl ) / sizeof( Gfx ) ) );
}
