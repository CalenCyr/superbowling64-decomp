/*
port.h -- what the game's TARGET_NATIVE code calls in the port (port/hal), and the HAL's internal interface

Included by prelude.h (so every game unit sees it) and by the HAL's own files.
*/

#ifndef PORT_PORT_H
#define PORT_PORT_H

#include "libultra.h"
#include "port/log.h"
#include "port/version.h"

/* ===== Game types that hold an OSMesg ===== */

/* input.h's contMsg_t: a request code that the reply OSMesg (a pointer here) is received over; Cont_Thread reads
   the code as an s32 at its address, the low word on a little-endian host */
typedef intptr_t contMsg_t;
_Static_assert( __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "contMsg_t's code is its low word" );

/* ===== hal_mem.c: host allocations in place of the N64's fixed RAM ===== */

/* The RAM above the link on the N64, HEAP_START to RAM_END: the heap, then the three framebuffers. The port keeps
   the shape with a heap twice the retail size, which absorbs the growth of 64-bit structs. */
#define PORT_RETAIL_HEAP_SIZE   ( 0x80400000 - 0x80150000 - 3 * 320 * 240 * 2 )
#define PORT_RAM_SIZE           ( 2 * PORT_RETAIL_HEAP_SIZE + 3 * 320 * 240 * 2 )
extern u8 port_ram[PORT_RAM_SIZE];

/* main's boot memset, from knstatic_VRAM to the end of RDRAM: clears what it covered (KNSTATICSYS, the RDP
   FIFO, the heap and the framebuffers; the overlays' sections start cleared and are reset at each scene start) */
void Port_ClearStaticRam( void );

/* main's load of KNSTATICSYS into knstatic_VRAM: builds scene_viewport, scene_rspInitDl and scene_rdpInitDl from
   it (native Vp and Gfx; its one address, the viewport's, becomes &scene_viewport) */
void Port_ConvertStaticFile( void );

/* ===== hal_rom.c: the user's ROM ===== */

/* Main_Thread's DMA of the BW64FAT file into fat_table: reads the disk layout (big-endian words, 32-bit name
   pointers into the file) and builds the runtime table */
void Port_LoadFatTable( void );
/* the "IDX     SYS" file: its big-endian words to host order, in place */
void Port_ConvertIdx( u32 *words, s32 size );

/* ===== hal_files.c: the str files, converted once at load (port/include/port/disk.h) ===== */

/* Cache_GetFile's load of file index (just read by Cache_LoadFile) as type: FILE_RAW is an image, FILE_TYPE1 a
   model with its meshes and materials, FILE_TYPE2 an animation, FILE_TYPE3 a camera path. A file with pointers
   moves to a block that holds its runtime header, then the disk bytes it points into. */
void Port_ConvertFile( s16 index, s16 type );

/* a floor grid (floorGrid_t, all 16-bit) of size bytes, just read by Str_ReadFile, to host order in place */
void Port_ConvertFloorGrid( void *grid, u32 size );

/* ===== hal_sound.c: the sound driver's files, converted once at load (port/include/port/disk.h) ===== */

/* entries of sound_seTable: as many as the retail object (0x1390 bytes, 8 per entry after a 0x18-byte header)
   holds */
#define PORT_SETABLE_ENTRIES    ( ( 0x1390 - 0x18 ) / 8 )

/* Sound_Init's loads of the BGMPTR and SEPTR wave banks and the BFX SE table (FAT file name), into the game's
   globals (a waveBank_t, a seTable_t of capacity entries); Snd_RelocateWaveBank and Snd_LoadSeTable then do the rest of their work */
void Port_LoadWaveBank( void *bank, const char *name );
void Port_LoadSeTable( void *table, const char *name, s32 capacity );
/* Sound_PlayBgm's load of a sequence of size bytes into buffer (capacity bytes): its runtime seqHeader_t at the
   start, relocated, then its track tables and disk bytes */
void Port_ConvertSequence( u8 *buffer, u32 size, u32 capacity );

/* ===== hal_ovl.c: the overlays, linked in ===== */

/* restores the .data of scene's overlay and clears its .bss, as loading its file does on the N64; returns its
   init function, or NULL for an unknown scene */
void ( *Port_LoadOverlay( s32 scene ) )( void );

/* ===== HAL internals ===== */

/* hal_gfx.c: the renderer (SB64_SCALE, SB64_HIDDEN, SB64_VSYNC, SB64_SHOT, SB64_SHOT_DIR) */
void hal_gfx_init( void );
void hal_gfx_run( OSTask *task );           /* draws a graphics task's display list */
/* framebuffer fb is the VI's current one from now on; show: put it in the window (FALSE: a frame skipped while
   fast forwarding; it is still counted, hashed and captured) */
void hal_gfx_present( void *fb, s32 show );
/* frame interpolation (frame_interpolation): shows the frame t (0..1) of the way between the frame shown and the
   next one, if that one is drawn (show: in the window; it is hashed and captured either way); FALSE if none */
s32 hal_gfx_between( float t, s32 show );
void hal_gfx_redraw( void );                /* shows the VI's current framebuffer again (while paused) */
void hal_gfx_screenshot( void );            /* the screenshot key: a PNG of the frame shown */
void hal_gfx_toggle_fullscreen( void );     /* the fullscreen key */
void hal_gfx_set_window_size( s32 width, s32 height );  /* a window.WxH entry of SB64_PRESS */
void hal_gfx_set_title( const char *suffix );   /* the window's title, with suffix (NULL: none) */
void hal_gfx_shutdown( void );
/* Draw_CiImage's native path: puts one command for the whole image in the list at *gdl (its palette already
   loaded); FALSE, with nothing put, where the image keeps its strips (a negative corner, narrow strips) */
s32 hal_gfx_ci_image( Gfx **gdl, s32 ci4, s32 x, s32 y, s32 stripWidth, s32 restWidth, s32 height,
                      const void *pixels );
/* Txt_DrawGlyphs's native path: one command for the width by height CI4 tile at (s, t) of image, imageWidth
   texels wide (its palette already loaded), drawn at (x, y); FALSE, with nothing put, where the tile keeps its load
   and rectangle */
s32 hal_gfx_ci4_tile( Gfx **gdl, s32 x, s32 y, const u8 *image, s32 imageWidth, s32 s, s32 t, s32 width,
                      s32 height );
/* the game's HUD for a split-screen view from here on: side -1 the left view's, 1 the right view's, 0 none (the
   whole screen's); with hud_anchor = view and a wide screen it moves with its view's centre (hal_gfx.c) */
void hal_gfx_hud_view( Gfx **gdl, s32 side );
/* hal_input.c: the controllers (SB64_PRESS, the input config file) */
void hal_input_init( void );
s32 hal_input_poll( void );                 /* the window's and the devices' events; FALSE once the user quits */
s32 hal_input_paused( void );               /* pause_on_focus_loss, and the window has no focus */
s32 hal_input_fast_forward( void );         /* the fast forward key is held */
void hal_input_shutdown( void );
/* the paks in port's controller (0-based), a mask of HAL_PAK_CONTROLLER and HAL_PAK_RUMBLE (both with pak_mode =
   both), and a count that changes whenever that changes (a swap, a gamepad plugged in or out) */
#define HAL_PAK_NONE        0
#define HAL_PAK_CONTROLLER  1
#define HAL_PAK_RUMBLE      2
#define HAL_PAK_BOTH        ( HAL_PAK_CONTROLLER | HAL_PAK_RUMBLE )
s32 hal_pak_inserted( s32 port );
u32 hal_pak_generation( s32 port );
/* osMotorInit for the save path's check (Cont_Thread's CONT_REQ_MOTOR_INIT) whether a Rumble Pak is in instead of
   the Controller Pak: with both in, the Controller Pak answers (PFS_ERR_DEVICE) */
s32 hal_pak_save_motor_init( OSMesgQueue *mq, OSPfs *pfs, int channel );
/* hal_pak.c: whether the game is between making its note (all zeros) and writing its save into it */
s32 hal_pak_busy( void );

/* hal_ai.c: the audio interface on an SDL audio stream (SB64_AUDIO, SB64_WAV); the device opens at
   osAiSetFrequency */
void hal_audio_init( void );
void hal_audio_shutdown( void );            /* closes the device and completes the WAV recording */
void hal_audio_pause( s32 paused );         /* stops the device where it is, or resumes it */
/* fast forward: the device is muted and the queue drains on the virtual clock (the game's retraces), so the game
   makes the frames it would at normal speed; when it ends the device takes the queue over again */
void hal_audio_fast_forward( s32 on );

void hal_os_run( void );                    /* runs the threads that main started, for ever */
void hal_rom_init( const char *path );      /* loads the ROM and chooses its version (port_version) by its SHA-1;
                                               exits on failure */
void hal_game_load( void );                 /* hal_game.c: loads port_version's game library (port_game) */
const u8 *hal_rom_data( u32 offset, u32 size );  /* bounds-checked view of the ROM image; NULL if outside */
u32 hal_retrace_count( void );             /* retraces so far */
extern s32 hal_trace;

#endif
