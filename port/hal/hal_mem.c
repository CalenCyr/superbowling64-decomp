/*
hal_mem.c -- host storage for what the N64 build places at fixed addresses or in binary segments

The link's own objects (the KNSTATICSYS file and the RDP FIFO after main, the depth buffer in low RAM, the RAM
above the link) become host arrays here. The microcode objects become placeholders: the port runs no microcode,
and the game only takes their addresses for its tasks and gSPLoadUcodeL.
*/

#include "port/prelude.h"
#include "boot.h"
#include "fat.h"

/* the KNSTATICSYS file (0x100 bytes); scene_viewport, scene_rspInitDl and scene_rdpInitDl are addresses inside
   it (--defsym in port/CMakeLists.txt). Stage 2 replaces it with a C data unit of native display lists. */
u8 boot_staticFile[0x100] __attribute__(( aligned( 16 ) ));
u64 sched_rdpFifo[SCHED_FIFO_LEN];
u16 scene_depthBuffer[320 * 240];
u8 port_ram[PORT_RAM_SIZE] __attribute__(( aligned( 16 ) ));

/* the BW64FAT table in its runtime layout (Port_LoadFatTable): the retail file holds 28 entries */
#define HAL_FAT_ENTRIES 64
static struct {
    u8 magic[8];
    FatEntry entries[HAL_FAT_ENTRIES];
} hal_fatTable;
extern FatTable fat_table __attribute__(( alias( "hal_fatTable" ) ));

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
