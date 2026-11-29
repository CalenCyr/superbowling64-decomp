#ifndef BOOT_H
#define BOOT_H

/* boot.h -- boot, threads and the cartridge PI handle (units 1060 and 2DF0) */

#include "common.h"
#include "libultra.h"
#include "structs.h"
#include "functions.h"

#define BOOT_STACK_SIZE     0x200       /* bytes of stack of each boot thread */
#ifndef TARGET_NATIVE
#define RAM_END             0x80400000  /* end of the 4 MB of RDRAM, in KSEG0 */
#else
#define RAM_END             ( (uintptr_t)port_ram + PORT_RAM_SIZE )  /* the native port's (port/include/port/port.h) */
#endif
#define SCREEN_WIDTH        320         /* pixels of the framebuffers of sched_framebuffers */
#define SCREEN_HEIGHT       240
#define SCREEN_FB_SIZE      ( SCREEN_WIDTH * SCREEN_HEIGHT * 2 )  /* bytes of one RGBA5551 framebuffer */

/* The RAM above the link: the heap from HEAP_START, then the three framebuffers filling the top of RDRAM. Plain
   numbers, not linker symbols: main loads them as lui/ori constants. The link asserts that everything it places
   (the largest overlay's bss) ends at or below HEAP_START (undefined_syms.txt). */
#ifndef TARGET_NATIVE
#define HEAP_START          0x80150000
#else
/* the native port: the same layout in a host allocation (port/include/port/port.h) */
#define HEAP_START          ( (uintptr_t)port_ram )
#endif
#define SCHED_FRAMEBUFFER( i )  ( RAM_END - ( 3 - ( i ) ) * SCREEN_FB_SIZE )  /* framebuffer i of 3 */
#define HEAP_END            ( SCHED_FRAMEBUFFER( 0 ) - 1 )  /* the heap's last byte, below the framebuffers */

/* A player's record (RS_AddToRecord), kept four at a time in save_data and game_sessionRecords. Name invented. */
typedef struct {
    /* 0x00 */ u16 name[6];                 /* a player's name, characters ended by 0xFFFF; 0xFF bytes at boot */
    /* 0x0C */ u8 games;                    /* games played, to 255 */
    /* 0x0E */ u16 total;                   /* sum of their scores, to 0xFFFF */
    /* 0x10 */ u16 high;                    /* highest score */
    /* 0x12 */ u16 low;                     /* lowest score; 300 at boot */
    /* 0x14 */ u16 strikes;                 /* to 9999: of 12 a game */
    /* 0x16 */ u16 spares;                  /* of 10 a game */
    /* 0x18 */ u16 splits;                  /* of 10 a game */
    /* 0x1A */ u8 unk_1A[0x02];
} playerRecord_t;                           /* size 0x1C */

/* The records and settings the game saves (save_data; Save_Checksum). Name invented. */
typedef struct {
    /* 0x00 */ s32 checksum;                /* Save_Checksum, checked when the save is read (opcode) */
    /* 0x04 */ u32 unlocks;                 /* bit per character of gscode's character menu: unlocked; 0x200: a perfect game */
    /* 0x08 */ playerRecord_t records[4];
    /* 0x78 */ u8 difficulty;               /* option, 0 to 2: narrows the aim spread of players the game plays */
    /* 0x79 */ u8 music;                    /* option: BGM on */
    /* 0x7A */ u8 musicVolume;              /* option, 0 to 4: index of the BGM volume */
    /* 0x7B */ u8 rumble;                   /* option: use the Rumble Pak */
    /* 0x7C */ u8 unk_7C[0x100 - 0x7C];
} saveData_t;                               /* size 0x100; Save_Checksum sums bytes 0x04-0xFF */

/* What Main_StartAudioTask runs on the RSP; set through sched_audioProgram. Names invented. */
typedef struct {
    /* 0x00 */ u64 *dataPtr;
    /* 0x04 */ u32 dataSize;
    /* 0x08 */ u64 *ucode;
    /* 0x0C */ u64 *ucodeData;
} rspProgram_t;

/*
libultra's raw PI register access, which the SDK headers of 2.0K declare only in the library's internal
piint.h; prototypes as there.
*/
s32 __osEPiRawReadIo( OSPiHandle *pihandle, u32 devAddr, u32 *data );
s32 __osEPiRawWriteIo( OSPiHandle *pihandle, u32 devAddr, u32 data );

extern OSPiHandle *boot_romHandle;  /* cartridge ROM handle */
extern OSIoMesg boot_dmaRequest;    /* the request of each ROM DMA */
extern OSMesgQueue boot_dmaQueue;   /* where ROM DMAs report completion */

extern u8 boot_staticFile[];        /* start of the memory main clears at boot (the KNSTATICSYS file) */
extern u8 D_800A2FE4;
extern u16 *sched_framebuffers[3];  /* RGBA5551 320x240 framebuffers: SCHED_FRAMEBUFFER( 0-2 ) at boot */
/* index in sched_framebuffers of the framebuffer being drawn */
// volatile: the scheduler (1060) reloads it after its own increment, before the compare with 3
extern volatile s32 sched_drawFb;
extern s32 sched_rspTime;           /* RSP time of the last frame (mgcode's meter shows it as RSP) */
extern s32 sched_rdpTime;           /* RDP time of the last frame (shown as RDP) */
extern s32 sched_cpuTime;           /* CPU time of the last frame (shown as CPU) */
extern s32 sched_frameRate;         /* frame rate (shown as FRATE) */
/* sched_bufferIndex: declared in sched.h (unit 53B0 has its own, non-volatile view) */
extern Gfx *game_gfx;               /* next command of the display list being built */
extern saveData_t save_data;
extern saveData_t *save_dataPtr;    /* &save_data */
extern playerRecord_t game_sessionRecords[4];  /* per character: records since power-on, not saved */

extern OSMesgQueue boot_piQueue;    /* PI manager commands */
extern OSMesg boot_piMsgs[8];

extern rspProgram_t *sched_audioProgram;
extern u64 sound_bgmId;             /* sound id of the playing BGM, zero-extended; 0: none */
extern s32 sound_bgmDelay;          /* frames until the BGM sound_nextBgm starts */
extern s32 sound_bgmStartVolume;    /* volume it starts at; nonzero while it waits */
extern seqHeader_t *sound_nextBgm;  /* the BGM Sound_PlayBgm loaded */

/* The main thread (Main_Thread) schedules the RSP and RDP; these are its messages, queues and state. */
#define SCHED_MSG_RETRACE   0           /* VI retrace (sched_msgRetrace) */
#define SCHED_MSG_SP_DONE   1           /* RSP task done (sched_msgSpDone) */
#define SCHED_MSG_DP_DONE   2           /* RDP done (sched_msgDpDone) */
#define SCHED_MSG_PRENMI    3           /* reset button pressed (sched_msgPreNmi) */
#define SCHED_MSG_GFX       4           /* the game thread finished a display list (sched_msgGfx) */
#define SCHED_MSG_AUDIO     5           /* the audio thread asks for its task (sched_msgAudio) */

/* each message is a pointer to its code */
extern s32 sched_msgRetrace;
extern s32 sched_msgSpDone;
extern s32 sched_msgDpDone;
extern s32 sched_msgPreNmi;
extern s32 sched_msgGfx;

extern OSMesg boot_dmaMsgs[1];      /* buffer of boot_dmaQueue */
extern OSMesg sched_msgs[8];        /* buffer of sched_queue */
extern OSMesgQueue sched_retraceQueue;  /* gets the retrace message each VI */
extern OSMesg sched_retraceMsgs[1];
extern OSMesg sound_frameMsgs[1];   /* buffer of sound_frameQueue */
extern OSMesgQueue D_800E8078;
extern OSMesg D_8009CF98[1];
extern OSMesg sound_doneMsgs[1];    /* buffer of sound_doneQueue */
extern OSMesg cont_requestMsgs[1];  /* buffer of cont_requestQueue */
extern OSMesg cont_replyMsgs[1];    /* buffer of cont_replyQueue */
extern OSMesgQueue game_drawQueue;  /* tells the game thread which framebuffer to draw next */
extern OSMesg game_drawMsgs[1];

#define CONT_STACK_SIZE     0x800       /* bytes of stack of the controller thread */
#define GAME_STACK_SIZE     0x2000      /* bytes of stack of the game thread */
extern u64 boot_contStack[CONT_STACK_SIZE / sizeof( u64 )];
extern u64 boot_gameStack[GAME_STACK_SIZE / sizeof( u64 )];

/* A display list the game thread builds, two of them used in turn. */
#define GFX_LIST_LEN        0x3000
typedef struct {
    /* 0x00000 */ Gfx list[GFX_LIST_LEN];
    /* 0x18000 */ u32 size;             /* bytes of list, the task's data_size */
    /* 0x18004 */ s32 fbIndex;          /* index in sched_framebuffers of the framebuffer it draws */
} GfxFrame;                             /* size 0x18008 */

extern GfxFrame sched_gfxFrames[2];
extern GfxFrame *sched_buildFrame;  /* the one of sched_gfxFrames the game thread builds */
extern u64 boot_yieldBuffer[OS_YIELD_DATA_SIZE / sizeof( u64 )];  /* the graphics task's yield buffer */
extern u64 boot_dramStack[SP_DRAM_STACK_SIZE64];  /* the graphics task's DRAM stack */
/* the RDP's FIFO (sched_gfxTask's output buffer): the rdpfifo segment, 0x8000 bytes of RAM between the
   KNSTATICSYS file and the overlay slot (superbowling.yaml), 0x8010A350 in retail */
#define SCHED_FIFO_LEN      ( 0x8000 / sizeof( u64 ) )
extern u64 sched_rdpFifo[SCHED_FIFO_LEN];
#define SCHED_FIFO_START    sched_rdpFifo
#define SCHED_FIFO_END      ( sched_rdpFifo + SCHED_FIFO_LEN )
/* framebuffer to show next */
// volatile: the scheduler (1060) reads it with lbu and a separate sign extension, and reloads it right after each store
extern volatile s8 sched_nextFb;
/* framebuffer shown */
// volatile: the scheduler (1060) reads it with lbu and a separate sign extension, and reloads it right after each store
extern volatile s8 sched_shownFb;
extern u8 sched_reset[2];           /* [0]: reset pressed; [1]: tasks stopped after it */
extern OSTime sched_gfxStartTime;   /* when the graphics task started */
extern OSTime sched_drawStartTime;  /* when the game thread was told to draw */

void Game_Thread( void *arg );

/* The game thread (Game_Thread): its state. */
#define CURSOR_MIN_X        16          /* bounds of the cursor game_cursorX */
#define CURSOR_MAX_X        303
#define CURSOR_MIN_Y        16
#define CURSOR_MAX_Y        227
extern u8 game_pulseAlpha;          /* pulses between 75 and 255 by game_pulseStep a frame */
extern s16 game_cursorX;            /* a cursor's x, moved by the stick; 160 at boot */
extern s16 game_cursorY;            /* its y; 120 at boot */
extern u8 game_cursorSpeed;         /* row of game_cursorSpeeds the cursor moves by */
extern u8 game_cursorLocked;        /* when set, the cursor stays */
extern Gfx scene_rdpInitDl[];            /* RDP defaults, then RSP defaults: the KNSTATICSYS display lists each frame starts with */
extern Gfx scene_rspInitDl[];

void Boot_Thread( void *arg );
void Main_StartAudioTask( void );
void Main_Thread( void *arg );
void Rumble_StartBoth( void );
void Game_StartPulse( void );


#endif
