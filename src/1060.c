/* 1060.c -- boot: main, the boot threads, the RSP start-up task, and the main thread */

#include "common.h"
#include "libultra.h"
#include "boot.h"
#include "sched.h"
#include "heap.h"
#include "input.h"
#include "libc.h"
#include "fat.h"
#include "archive.h"
#include "filecache.h"
#include "game.h"
#include "gamesnd.h"
#include "dbgshot.h"
#include "ground.h"
#include "sprite.h"
#include "dbgtext.h"
#include "overlay.h"
#include "files.h"
#include <assert.h>

#define BOOT_STACK_SIZE     0x200       /* bytes of stack of each boot thread */

/* ===== Memory map ===== */

/*
The RAM above the link: the heap from HEAP_START, then the three framebuffers filling the top of RDRAM. Plain
numbers, not linker symbols: main loads them as lui/ori constants. The link asserts that everything it places
(the largest overlay's bss) ends at or below HEAP_START (undefined_syms.txt). main clears all of it, from
knstatic_VRAM up to RAM_END, before it sets up the heap.
*/
#ifndef TARGET_NATIVE
#define RAM_END             0x80400000  /* end of the 4 MB of RDRAM, in KSEG0 */
#define HEAP_START          0x80150000
#else
/* the native port: the same layout in a host allocation (port/include/port/port.h) */
#define RAM_END             ( (uintptr_t)port_ram + PORT_RAM_SIZE )
#define HEAP_START          ( (uintptr_t)port_ram )
#endif
#define SCREEN_FB_SIZE      ( SCREEN_WIDTH * SCREEN_HEIGHT * 2 )  /* bytes of one RGBA5551 framebuffer */
#define SCHED_FRAMEBUFFER( i )  ( RAM_END - ( 3 - ( i ) ) * SCREEN_FB_SIZE )  /* framebuffer i of 3 */
#define HEAP_END            ( SCHED_FRAMEBUFFER( 0 ) - 1 )  /* the heap's last byte, below the framebuffers */

/* ===== Scheduler ===== */

/*
Main_Thread waits on sched_queue for the codes below. The VI, the RSP, the RDP and the reset button post them
through osViSetEvent and osSetEventMesg; the game thread posts SCHED_MSG_GFX when a display list is complete, and
the audio thread SCHED_MSG_AUDIO when its command list is ready.
*/
#define SCHED_MSG_RETRACE   0           /* VI retrace (sched_msgRetrace) */
#define SCHED_MSG_SP_DONE   1           /* RSP task done (sched_msgSpDone) */
#define SCHED_MSG_DP_DONE   2           /* RDP done (sched_msgDpDone) */
#define SCHED_MSG_PRENMI    3           /* reset button pressed (sched_msgPreNmi) */
#define SCHED_MSG_GFX       4           /* the game thread finished a display list (sched_msgGfx) */
#define SCHED_MSG_AUDIO     5           /* the audio thread asks for its task (sched_msgAudio) */

/*
The graphics task (sched_gfxState). The RSP runs one task at a time: an audio request that finds the graphics
task running makes it yield, runs the audio task, and resumes the graphics task when the audio task is done.
*/
#define GFX_IDLE            0           /* no display list on the RSP or the RDP */
#define GFX_RUNNING         1           /* started; its RDP part ends with SCHED_MSG_DP_DONE */
#define GFX_YIELDED         2           /* yielded to the audio task, to be restarted after it */

/* The audio task (sched_audioState). */
#define AUDIO_IDLE          0
#define AUDIO_WAITING       1           /* asked for while the RSP was busy: starts when the graphics task yields */
#define AUDIO_RUNNING       2           /* on the RSP; SCHED_MSG_SP_DONE ends it */

/*
Each of the three framebuffers (sched_fbState). On a retrace the shown one is released, and the next one in
turn (sched_nextFb) is shown once the RDP has finished drawing it.
*/
#define FB_DRAWN            1           /* finished by the RDP, waiting to be shown */
#define FB_SHOWN            4           /* shown, or released: free to be drawn */

/*
Each of the two display lists of sched_gfxFrames (sched_listState): the game thread builds one while the RSP
runs the other.
*/
#define LIST_BUILDING       0           /* the game thread is writing it */
#define LIST_BUILT          1           /* complete (SCHED_MSG_GFX), waiting for the RSP */
#define LIST_RUNNING        2           /* the graphics task runs it */
#define LIST_DONE           3           /* finished by the RDP: free to be built */

/* ===== Game thread ===== */

#define CURSOR_MIN_X        16          /* bounds of the cursor game_cursorX */
#define CURSOR_MAX_X        303
#define CURSOR_MIN_Y        16
#define CURSOR_MAX_Y        227

/* ===== Data ===== */

static u8 game_loadedScene = 0xFF;      /* the scene loaded (game_scene); 0xFF at boot */
s32 sched_rspTime = 0;
s32 sched_rdpTime = 0;
s32 sched_cpuTime = 0;
s32 sound_taskTime = 0;
// volatile: as declared in input.h (Main_Thread reloads it right after its own store)
volatile s32 sched_frameCount = 0;
// volatile: as declared in boot.h (the scheduler reloads it after its own increment)
volatile s32 sched_drawFb = 0;
s32 sched_frameRate = 0;
static s32 sched_rspBusy = 0;           /* a task runs on the RSP */
static s32 sched_yieldAsked = 0;        /* the graphics task was asked to yield */
static s32 sched_building = 0;          /* the game thread is building a list */
static s32 sched_gfxState = GFX_IDLE;   /* GFX_*: the graphics task's state */
static s32 sched_audioState = AUDIO_IDLE;  /* AUDIO_*: the audio task's state */
static s32 sched_fbState[3] = { FB_SHOWN, FB_SHOWN, FB_SHOWN };  /* FB_*: each framebuffer of sched_framebuffers */
static s32 sched_runList = 0;           /* index in sched_gfxFrames of the list the RSP runs */
static s32 sched_listState[2] = { LIST_DONE, LIST_DONE };  /* LIST_*: each list of sched_gfxFrames */
static s32 sched_retraces = 0;          /* retraces since the last swap */
static s32 sched_swaps = 0;             /* swaps this second */
/* pixels a frame the cursor moves by, from the least to the most tilt */
static u8 game_cursorSpeeds[3][4] = {
    { 2, 4, 6, 8 },
    { 3, 6, 9, 12 },
    { 3, 8, 12, 16 },
};
/* the graphics task */
static OSTask sched_gfxTask = { {
    M_GFXTASK, OS_TASK_LOADABLE,
    NULL, 0,                            /* ucode_boot, set per task */
    NULL, SP_UCODE_SIZE,
    NULL, SP_UCODE_DATA_SIZE,
    boot_dramStack, SP_DRAM_STACK_SIZE8,
    SCHED_FIFO_START, SCHED_FIFO_END,   /* the RDP's FIFO: output_buff_size is the buffer's end */
    NULL, 0,                            /* data_ptr, set per task */
    boot_yieldBuffer, OS_YIELD_DATA_SIZE,
} };
static u16 game_demoTitles[4] = { FILE_IMG_GAME_DEMO_TITLES_0, FILE_IMG_GAME_DEMO_TITLES_1, FILE_IMG_GAME_DEMO_TITLES_2, FILE_IMG_GAME_DEMO_TITLES_3 };  /* per demo (game_demo): the image the demo shows its title by */
static u8 game_blankFrames = 0;         /* blank frames drawn before the next scene loads */

/* ===== State ===== */

static OSTask sched_audioTask;      /* the audio task Main_StartAudioTask runs */
static OSThread boot_bootThread;    /* boot thread: starts the managers, then idles */
static u64 boot_bootStack[BOOT_STACK_SIZE / sizeof( u64 )];
static OSThread boot_mainThread;    /* main thread, Main_Thread */
static u64 boot_mainStack[BOOT_STACK_SIZE / sizeof( u64 )];
static OSThread boot_gameThread;    /* game thread, Game_Thread */
static OSThread boot_contThread;    /* controller thread, Cont_Thread */
static s8 game_pulseStep;           /* +12 or -12 */

/*
================
main

Initialises libultra, clears memory from knstatic_VRAM to the end of RDRAM, sets up the heap and the
records, and starts the boot thread.
================
*/
void main( void ) {
    s32 i;

    osInitialize();
    boot_largeFrameCache = 0;
#ifndef TARGET_NATIVE
    memset( knstatic_VRAM, 0, RAM_END - (u32)knstatic_VRAM );
#else
    Port_ClearStaticRam();
#endif
    sched_framebuffers[0] = (u16 *)SCHED_FRAMEBUFFER( 0 );
    sched_framebuffers[1] = (u16 *)SCHED_FRAMEBUFFER( 1 );
    sched_framebuffers[2] = (u16 *)SCHED_FRAMEBUFFER( 2 );
    Mem_Reset( (HeapBlock *)HEAP_START, (u8 *)HEAP_END );
    save_dataPtr = &save_data;
    save_data.checksum = 0;
    save_data.unlocks = 3;
    save_data.difficulty = 1;
    save_data.music = 1;
    save_data.musicVolume = 2;
    save_data.rumble = 1;
    for ( i = 0; i < 4; i++ ) {
        memset( &save_data.records[i], 0, sizeof( playerRecord_t ) );
        save_data.records[i].low = 300;
        memset( save_data.records[i].name, 0xFF, sizeof( save_data.records[i].name ) );
        memset( &game_sessionRecords[i], 0, sizeof( playerRecord_t ) );
        game_sessionRecords[i].low = 300;
        memset( game_sessionRecords[i].name, 0xFF, sizeof( game_sessionRecords[i].name ) );
    }
    osCreateThread( &boot_bootThread, 1, Boot_Thread, NULL, &boot_bootStack[BOOT_STACK_SIZE / sizeof( u64 )], 10 );
    osStartThread( &boot_bootThread );
}

/*
================
Boot_Thread

Boot thread: starts the VI and PI managers and the main thread, then idles.
================
*/
void Boot_Thread( void *arg ) {
    osCreateViManager( OS_PRIORITY_VIMGR );
    osCreatePiManager( OS_PRIORITY_PIMGR, &boot_piQueue, boot_piMsgs, 8 );
    boot_romHandle = osCartRomInit();
    osCreateThread( &boot_mainThread, 3, Main_Thread, arg, &boot_mainStack[BOOT_STACK_SIZE / sizeof( u64 )], 20 );
    osStartThread( &boot_mainThread );
    osSetThreadPri( NULL, OS_PRIORITY_IDLE );
    for ( ;; ) {
    }
}

/*
================
Main_StartAudioTask

Runs the sched_audioProgram program on the RSP as an audio task; then counts down sound_bgmDelay and starts sequence
sound_bgmStartVolume when it reaches zero.
================
*/
void Main_StartAudioTask( void ) {
    sched_audioState = AUDIO_RUNNING;
    sched_audioTask.t.type = M_AUDTASK;
    sched_audioTask.t.flags = 0;
    sched_audioTask.t.ucode_boot = rspbootTextStart;
    sched_audioTask.t.ucode_boot_size = (u8 *)rspbootTextEnd - (u8 *)rspbootTextStart;
    sched_audioTask.t.ucode = sched_audioProgram->ucode;
    sched_audioTask.t.ucode_data = sched_audioProgram->ucodeData;
    sched_audioTask.t.ucode_size = 0x1000;
    sched_audioTask.t.ucode_data_size = 0x800;
    sched_audioTask.t.data_ptr = (u64 *)sched_audioProgram->cmdList;
    sched_rspBusy = 1;
    sched_audioTask.t.data_size = sched_audioProgram->cmdSize;
    osSpTaskLoad( &sched_audioTask );
    osSpTaskStartGo( &sched_audioTask );
    if ( sound_bgmStartVolume != 0 ) {
        if ( --sound_bgmDelay == 0 ) {
            sound_bgmId = (u32)Snd_PlayBgm( sound_nextBgm );
            Snd_SetVolume( sound_bgmId, sound_bgmStartVolume );
            sound_bgmStartVolume = 0;
        }
    }
}

/*
================
Main_Thread

Main thread: creates the message queues, loads the file table, IDX and KNSTATICSYS, starts the controller
and game threads, then schedules the RSP and RDP for ever: it swaps the framebuffers on retrace, runs the
audio task when asked (making the graphics task yield), and starts each display list the game thread builds.
================
*/
void Main_Thread( void *arg ) {
    OSMesg msg;
    s32 index;

    osCreateMesgQueue( &boot_dmaQueue, boot_dmaMsgs, 1 );
    osCreateMesgQueue( &sched_queue, sched_msgs, 8 );
    osCreateMesgQueue( &sched_retraceQueue, sched_retraceMsgs, 1 );
    osCreateMesgQueue( &sound_frameQueue, sound_frameMsgs, 1 );
    osCreateMesgQueue( &D_800E8078, D_8009CF98, 1 );
    osCreateMesgQueue( &sound_doneQueue, sound_doneMsgs, 1 );
    osCreateMesgQueue( &cont_requestQueue, cont_requestMsgs, 1 );
    osCreateMesgQueue( &cont_replyQueue, cont_replyMsgs, 1 );
    osCreateMesgQueue( &game_drawQueue, game_drawMsgs, 1 );
    /* each event message is a pointer to its code */
    sched_msgSpDone = SCHED_MSG_SP_DONE;
    sched_msgDpDone = SCHED_MSG_DP_DONE;
    sched_msgPreNmi = SCHED_MSG_PRENMI;
    sched_msgAudio = SCHED_MSG_AUDIO;
    sched_msgRetrace = SCHED_MSG_RETRACE;
    sched_msgGfx = SCHED_MSG_GFX;
    osSetEventMesg( OS_EVENT_SP, &sched_queue, &sched_msgSpDone );
    osSetEventMesg( OS_EVENT_DP, &sched_queue, &sched_msgDpDone );
    osSetEventMesg( OS_EVENT_PRENMI, &sched_queue, &sched_msgPreNmi );
    osViSetEvent( &sched_queue, &sched_msgRetrace, 1 );

    /* the file table first, by its own DMA: FAT_ReadFile finds every other file through it */
    osInvalDCache( &fat_table, fat_ROM_END - fat_ROM_START );
    boot_dmaRequest.hdr.pri = OS_MESG_PRI_NORMAL;
    boot_dmaRequest.hdr.retQueue = &boot_dmaQueue;
#ifndef TARGET_NATIVE
    boot_dmaRequest.dramAddr = &fat_table;
    boot_dmaRequest.devAddr = (u32)fat_ROM_START;
    boot_dmaRequest.size = fat_ROM_END - fat_ROM_START;
    osEPiStartDma( boot_romHandle, &boot_dmaRequest, OS_READ );
    osRecvMesg( &boot_dmaQueue, NULL, OS_MESG_BLOCK );
#else
    Port_LoadFatTable();    /* the file's 32-bit name pointers become host pointers */
#endif
    /* then the index of the str files (IDX) and KNSTATICSYS: the viewport and the RSP and RDP init lists */
    FAT_ReadFile( "IDX     SYS", str_files, FAT_GetFileSize( "IDX     SYS" ), 0 );
#ifdef TARGET_NATIVE
    Port_ConvertIdx( str_files, FAT_GetFileSize( "IDX     SYS" ) );
#endif
    osInvalDCache( knstatic_VRAM, knstatic_ROM_END - knstatic_ROM_START );
    FAT_ReadFile( "KNSTATICSYS", knstatic_VRAM, FAT_GetFileSize( "KNSTATICSYS" ), 0 );
#ifdef TARGET_NATIVE
    Port_ConvertStaticFile();   /* the viewport and the two display lists, in host order with 16-byte Gfx */
#endif
    /* the controller thread runs above the game thread (priority 0x11 to 8), both below this one (20) */
    Cont_Init();
    osContStartReadData( &cont_siQueue );
    osCreateThread( &boot_contThread, 2, Cont_Thread, arg, &boot_contStack[CONT_STACK_SIZE / sizeof( u64 )], 0x11 );
    osStartThread( &boot_contThread );
    osCreateThread( &boot_gameThread, 5, Game_Thread, arg, &boot_gameStack[GAME_STACK_SIZE / sizeof( u64 )], 8 );
    osStartThread( &boot_gameThread );
    Sound_Init();

    /* each message, then start whatever work it made possible */
    for ( ;; ) {
        osRecvMesg( &sched_queue, &msg, OS_MESG_BLOCK );
        switch ( *(s32 *)msg ) {
        case SCHED_MSG_PRENMI:
            /* start no more tasks; osAfterPreNMI fails while the RSP runs one, and SCHED_MSG_SP_DONE retries */
            sched_reset[0] = TRUE;
            if ( osAfterPreNMI() == 0 ) {
                sched_reset[1] = TRUE;
            }
            break;
        case SCHED_MSG_RETRACE:
            /* the audio thread makes a frame every other retrace */
            if ( sched_frameCount & 1 ) {
                osSendMesg( &sound_frameQueue, &msg, OS_MESG_NOBLOCK );
            }
            osSendMesg( &sched_retraceQueue, &sched_msgRetrace, OS_MESG_NOBLOCK );
            ++sched_frameCount;
            if ( sched_frameCount % 60 == 0 ) {
                sched_frameRate = sched_swaps;
                sched_swaps = 0;
            }
            /* at most every other retrace: release the shown framebuffer, and show the next one once drawn */
            if ( sched_retraces++ != 0 ) {
                sched_fbState[sched_shownFb] = FB_SHOWN;
                if ( sched_fbState[sched_nextFb] == FB_DRAWN ) {
                    osViSwapBuffer( sched_framebuffers[sched_nextFb] );
                    sched_shownFb = sched_nextFb;
                    if ( ++sched_nextFb == 3 ) {
                        sched_nextFb = 0;
                    }
                    sched_retraces = 0;
                    sched_swaps++;
                }
            }
            break;
        case SCHED_MSG_SP_DONE:
            /* the audio task ended (resume a yielded graphics task), or the graphics task yielded to a waiting
               audio task, or the graphics task's RSP part ended (its time) */
            sched_rspBusy = 0;
            if ( sched_reset[0] == TRUE && sched_reset[1] == FALSE ) {
                if ( osAfterPreNMI() == 0 ) {
                    sched_reset[1] = TRUE;
                }
            } else if ( sched_audioState == AUDIO_RUNNING ) {
                sched_audioState = AUDIO_IDLE;
                if ( sched_gfxState == GFX_YIELDED ) {
                    sched_rspBusy = 1;
                    sched_gfxState = GFX_RUNNING;
                    osSpTaskLoad( &sched_gfxTask );
                    osSpTaskStartGo( &sched_gfxTask );
                }
                osSendMesg( &sound_doneQueue, &msg, OS_MESG_NOBLOCK );
            } else if ( sched_audioState == AUDIO_WAITING ) {
                if ( sched_yieldAsked != 0 ) {
                    sched_yieldAsked = 0;
                    if ( osSpTaskYielded( &sched_gfxTask ) ) {
                        sched_gfxState = GFX_YIELDED;
                    }
                }
                Main_StartAudioTask();
            } else if ( sched_gfxState == GFX_RUNNING ) {
                sched_rspTime = OS_CYCLES_TO_USEC( osGetTime() - sched_gfxStartTime );
            }
            break;
        case SCHED_MSG_DP_DONE:
            /* the list is done and its framebuffer drawn; in host mode, Z held with L takes a screenshot */
            sched_listState[sched_runList] = LIST_DONE;
            sched_fbState[sched_gfxFrames[sched_runList].fbIndex] = FB_DRAWN;
            sched_gfxState = GFX_IDLE;
            if ( sched_fbState[sched_nextFb] != FB_DRAWN ) {
                sched_nextFb = sched_gfxFrames[sched_runList].fbIndex;
            }
            sched_rdpTime = OS_CYCLES_TO_USEC( osGetTime() - sched_gfxStartTime );
            if ( cache_hostMode != 0 && game_scene != 1 && ( cont_allHeld & Z_TRIG ) && ( cont_allPressed & L_TRIG ) ) {
                Dbg_ScreenShot();
            }
            break;
        case SCHED_MSG_AUDIO:
            /* a busy RSP yields first, and the audio task starts on its SCHED_MSG_SP_DONE; the continue skips
               the checks below meanwhile */
            if ( sched_reset[0] == FALSE ) {
                if ( sched_rspBusy != 0 ) {
                    osSpTaskYield();
                    sched_yieldAsked = 1;
                    sched_audioState = AUDIO_WAITING;
                    continue;
                }
                Main_StartAudioTask();
            }
            break;
        case SCHED_MSG_GFX:
            /* the game thread's list is complete */
            sched_building = 0;
            sched_listState[sched_bufferIndex] = LIST_BUILT;
            break;
        default:
            assert( FALSE );
        }

        index = sched_drawFb + 1;
        if ( index == 3 ) {
            index = 0;
        }
        if ( sched_building == 0 && sched_listState[( sched_bufferIndex + 1 ) & 1] == LIST_DONE ) {
            if ( ++sched_drawFb == 3 ) {
                sched_drawFb = 0;
            }
            if ( ++sched_bufferIndex == 2 ) {
                sched_bufferIndex = 0;
            }
            sched_building = 1;
            sched_listState[sched_bufferIndex] = LIST_BUILDING;
            sched_gfxFrames[sched_bufferIndex].fbIndex = sched_drawFb;
            osSendMesg( &game_drawQueue, &index, OS_MESG_NOBLOCK );
            sched_drawStartTime = osGetTime();
        }
        if ( sched_rspBusy == 0 && sched_gfxState == GFX_IDLE && sched_reset[0] == FALSE ) {
            index = ( sched_runList + 1 ) & 1;
            if ( sched_listState[index] != LIST_BUILDING &&
                 sched_framebuffers[sched_gfxFrames[index].fbIndex] != osViGetCurrentFramebuffer() &&
                 sched_framebuffers[sched_gfxFrames[index].fbIndex] != osViGetNextFramebuffer() ) {
                sched_runList = ( sched_runList + 1 ) & 1;
                sched_listState[sched_runList] = LIST_RUNNING;
                sched_gfxTask.t.flags = OS_TASK_LOADABLE;
                sched_gfxTask.t.ucode_boot_size = (u8 *)rspbootTextEnd - (u8 *)rspbootTextStart;
                sched_gfxTask.t.ucode_boot = (u64 *)rspbootTextStart;
                sched_gfxTask.t.ucode = (u64 *)gspF3DEX2_Rej_fifoTextStart;
                sched_gfxTask.t.ucode_data = (u64 *)gspF3DEX2_Rej_fifoDataStart;
                sched_gfxTask.t.data_ptr = (u64 *)sched_gfxFrames[sched_runList].list;
                sched_gfxTask.t.data_size = sched_gfxFrames[sched_runList].size;
                sched_rspBusy = 1;
                sched_gfxState = GFX_RUNNING;
                osWritebackDCacheAll();
                osSpTaskLoad( &sched_gfxTask );
                osSpTaskStartGo( &sched_gfxTask );
                sched_gfxStartTime = osGetTime();
            }
        }
    }
}

/*
================
Rumble_StartBoth

Sets cont_rumble of both ports to 8.
================
*/
inline void Rumble_StartBoth( void ) {
    cont_rumble[0] = cont_rumble[1] = 8;
}

/*
================
Game_StartPulse
================
*/
inline void Game_StartPulse( void ) {
    game_pulseAlpha = 75;
    game_pulseStep = 12;
}

/*
================
Game_Thread

Game thread: finishes the first three frames empty, sets the VI mode for the TV type, loads the floor grid,
then draws a frame each time the main thread asks: it moves the cursor by the stick, starts the display list,
and when the scene changed, draws two blank frames, then loads the scene's overlay and runs its init; then
the scene's per-frame function, the demo's titles, the fade of game_leaveState with the master volume, and the
CPU time of the frame.
================
*/
void Game_Thread( void *arg ) {
    s32 i;              // RULE-EXCEPTION: R30, the frame counter, then each overlay's file size, then the scene switched on; retail keeps all three in s2
    // R36: unused in the original: retail's frame reserves 16 bytes no instruction touches
    u8 unused[16];

    Game_StartPulse();
    for ( i = 0; i < 3; i++ ) {
        osRecvMesg( &game_drawQueue, NULL, OS_MESG_BLOCK );
        sched_buildFrame = &sched_gfxFrames[sched_bufferIndex];
        game_gfx = sched_buildFrame->list;
        gDPFullSync( game_gfx++ );
        gSPEndDisplayList( game_gfx++ );
        osSendMesg( &sched_queue, &sched_msgGfx, OS_MESG_NOBLOCK );
    }
#if VERSION_JP
    /* Japan's televisions are NTSC */
    osViSetMode( &osViModeTable[OS_VI_NTSC_LPN1] );
#else
    if ( osTvType == OS_TV_NTSC ) {
        osViSetMode( &osViModeTable[OS_VI_NTSC_LPN1] );
    } else if ( osTvType == OS_TV_MPAL ) {
        osViSetMode( &osViModeTable[OS_VI_MPAL_LPN1] );
    } else {
        for ( ;; ) {
        }
    }
#endif
    osViSetSpecialFeatures( OS_VI_GAMMA_OFF | OS_VI_DITHER_FILTER_ON );
    Cont_ReadPads();
    i = Str_ReadFile( FILE_GRID_GA_STAGES_0, (u8 *)&game_floorGrids[0] );
#ifdef TARGET_NATIVE
    Port_ConvertFloorGrid( &game_floorGrids[0], i );
#endif
    memcpy( &game_floorGrids[1], &game_floorGrids[0], i );

    for ( ;; ) {
        osRecvMesg( &game_drawQueue, NULL, OS_MESG_BLOCK );
        guRandom();
        Cont_ReadPads();
        game_pulseAlpha += game_pulseStep;
        if ( game_pulseAlpha == 255 || game_pulseAlpha == 75 ) {
            game_pulseStep *= -1;
        }

        if ( game_cursorLocked == 0 ) {
            if ( cont_allStickX > 60 ) {
                game_cursorX += game_cursorSpeeds[game_cursorSpeed][3];
            } else if ( cont_allStickX > 45 ) {
                game_cursorX += game_cursorSpeeds[game_cursorSpeed][2];
            } else if ( cont_allStickX > 35 ) {
                game_cursorX += game_cursorSpeeds[game_cursorSpeed][1];
            } else if ( cont_allStickX > 25 ) {
                game_cursorX += game_cursorSpeeds[game_cursorSpeed][0];
            } else if ( cont_allStickX > 10 ) {
                game_cursorX += 1;
            } else if ( cont_allStickX < -9 ) {
                if ( cont_allStickX > -25 ) {
                    game_cursorX -= 1;
                } else if ( cont_allStickX > -35 ) {
                    game_cursorX -= game_cursorSpeeds[game_cursorSpeed][0];
                } else if ( cont_allStickX > -45 ) {
                    game_cursorX -= game_cursorSpeeds[game_cursorSpeed][1];
                } else if ( cont_allStickX > -60 ) {
                    game_cursorX -= game_cursorSpeeds[game_cursorSpeed][2];
                } else {
                    game_cursorX -= game_cursorSpeeds[game_cursorSpeed][3];
                }
            }
            if ( cont_allStickY > 60 ) {
                game_cursorY -= game_cursorSpeeds[game_cursorSpeed][3];
            } else if ( cont_allStickY > 45 ) {
                game_cursorY -= game_cursorSpeeds[game_cursorSpeed][2];
            } else if ( cont_allStickY > 35 ) {
                game_cursorY -= game_cursorSpeeds[game_cursorSpeed][1];
            } else if ( cont_allStickY > 25 ) {
                game_cursorY -= game_cursorSpeeds[game_cursorSpeed][0];
            } else if ( cont_allStickY > 10 ) {
                game_cursorY -= 1;
            } else if ( cont_allStickY < -9 ) {
                if ( cont_allStickY > -25 ) {
                    game_cursorY += 1;
                } else if ( cont_allStickY > -35 ) {
                    game_cursorY += game_cursorSpeeds[game_cursorSpeed][0];
                } else if ( cont_allStickY > -45 ) {
                    game_cursorY += game_cursorSpeeds[game_cursorSpeed][1];
                } else if ( cont_allStickY > -60 ) {
                    game_cursorY += game_cursorSpeeds[game_cursorSpeed][2];
                } else {
                    game_cursorY += game_cursorSpeeds[game_cursorSpeed][3];
                }
            }
            if ( game_cursorX < CURSOR_MIN_X ) {
                game_cursorX = CURSOR_MIN_X;
            }
            if ( game_cursorX > CURSOR_MAX_X ) {
                game_cursorX = CURSOR_MAX_X;
            }
            if ( game_cursorY < CURSOR_MIN_Y ) {
                game_cursorY = CURSOR_MIN_Y;
            }
            if ( game_cursorY > CURSOR_MAX_Y ) {
                game_cursorY = CURSOR_MAX_Y;
            }
        }

        sched_buildFrame = &sched_gfxFrames[sched_bufferIndex];
        game_gfx = sched_buildFrame->list;
        gSPSegment( game_gfx++, 0, 0 );
        gSPDisplayList( game_gfx++, scene_rdpInitDl );
        gSPDisplayList( game_gfx++, scene_rspInitDl );
        gDPSetDepthImage( game_gfx++, osVirtualToPhysical( scene_depthBuffer ) );
        gDPSetColorImage( game_gfx++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WIDTH,
                          osVirtualToPhysical( sched_framebuffers[sched_drawFb] ) );
        gDPPipeSync( game_gfx++ );

        if ( game_loadedScene != game_scene ) {
            if ( game_blankFrames < 2 ) {
                gDPSetCycleType( game_gfx++, G_CYC_FILL );
                gDPSetFillColor( game_gfx++, ( GPACK_RGBA5551( 192, 192, 192, 1 ) << 16 ) |
                                               GPACK_RGBA5551( 192, 192, 192, 1 ) );
                gDPFillRectangle( game_gfx++, 0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1 );
                gDPPipeSync( game_gfx++ );
                gDPFullSync( game_gfx++ );
                gSPEndDisplayList( game_gfx++ );
                sched_buildFrame->size = ( game_gfx - sched_buildFrame->list ) * sizeof( Gfx );
                osSendMesg( &sched_queue, &sched_msgGfx, OS_MESG_NOBLOCK );
                game_blankFrames++;
                continue;
            }
            game_blankFrames = 0;
            Mem_Reset( NULL, NULL );
            Cache_Clear();
            Obj_ClearList();
#ifdef TARGET_NATIVE
            /* the overlays are linked in: their files are not read, but each scene start still restores its
               overlay's .data and clears its .bss */
            {
                void ( *init )( void ) = Port_LoadOverlay( game_scene );

                if ( init != NULL ) {
                    Rumble_StartBoth();
                    init();
                }
            }
#else
            switch ( game_scene ) {
            case SCENE_GACODE:
                i = FAT_GetFileSize( "GACODE  SYS" );
                memset( gacode_VRAM + i, 0, gacode_BSS_END - gacode_VRAM - i );
                osInvalICache( gacode_VRAM, i );
                osInvalDCache( gacode_VRAM, i );
                FAT_ReadFile( "GACODE  SYS", gacode_VRAM, i, 0 );
                Rumble_StartBoth();
                GA_Init();
                break;
            case SCENE_RSCODE:
                i = FAT_GetFileSize( "RSCODE  SYS" );
                memset( rscode_VRAM + i, 0, rscode_BSS_END - rscode_VRAM - i );
                osInvalICache( rscode_VRAM, i );
                osInvalDCache( rscode_VRAM, i );
                FAT_ReadFile( "RSCODE  SYS", rscode_VRAM, i, 0 );
                Rumble_StartBoth();
                RS_Init();
                break;
            case SCENE_GSCODE:
                i = FAT_GetFileSize( "GSCODE  SYS" );
                memset( gscode_VRAM + i, 0, gscode_BSS_END - gscode_VRAM - i );
                osInvalICache( gscode_VRAM, i );
                osInvalDCache( gscode_VRAM, i );
                FAT_ReadFile( "GSCODE  SYS", gscode_VRAM, i, 0 );
                Rumble_StartBoth();
                GS_Init();
                break;
            case SCENE_CACODE:
                i = FAT_GetFileSize( "CACODE  SYS" );
                memset( cacode_VRAM + i, 0, cacode_BSS_END - cacode_VRAM - i );
                osInvalICache( cacode_VRAM, i );
                osInvalDCache( cacode_VRAM, i );
                FAT_ReadFile( "CACODE  SYS", cacode_VRAM, i, 0 );
                Rumble_StartBoth();
                CA_Init();
                break;
            case SCENE_PVCODE:
                i = FAT_GetFileSize( "PVCODE  SYS" );
                memset( pvcode_VRAM + i, 0, pvcode_BSS_END - pvcode_VRAM - i );
                osInvalICache( pvcode_VRAM, i );
                osInvalDCache( pvcode_VRAM, i );
                FAT_ReadFile( "PVCODE  SYS", pvcode_VRAM, i, 0 );
                Rumble_StartBoth();
                PV_Init();
                break;
            case SCENE_MGCODE:
                i = FAT_GetFileSize( "MGCODE  SYS" );
                memset( mgcode_VRAM + i, 0, mgcode_BSS_END - mgcode_VRAM - i );
                osInvalICache( mgcode_VRAM, i );
                osInvalDCache( mgcode_VRAM, i );
                FAT_ReadFile( "MGCODE  SYS", mgcode_VRAM, i, 0 );
                Rumble_StartBoth();
                MG_Init();
                break;
            case SCENE_OPCODE:
                i = FAT_GetFileSize( "OPCODE  SYS" );
                memset( opcode_VRAM + i, 0, opcode_BSS_END - opcode_VRAM - i );
                osInvalICache( opcode_VRAM, i );
                osInvalDCache( opcode_VRAM, i );
                FAT_ReadFile( "OPCODE  SYS", opcode_VRAM, i, 0 );
                Rumble_StartBoth();
                OP_Init();
                break;
            }
#endif
            game_loadedScene = game_scene;
        }

        i = game_scene;
        switch ( i ) {
        case SCENE_GACODE:
            GA_Frame();
            break;
        case SCENE_RSCODE:
            RS_Frame();
            break;
        case SCENE_GSCODE:
            GS_Frame();
            break;
        case SCENE_CACODE:
            CA_Frame();
            break;
        case SCENE_PVCODE:
            PV_Frame();
            break;
        case SCENE_MGCODE:
            MG_Frame();
            break;
        case SCENE_OPCODE:
            OP_Frame();
            break;
        }

        if ( cont_demoMode != 0 ) {
            draw_rdpMode = DRAW2D_FILL;
            Draw_ImageScaled( FILE_IMG_GAME_THREAD_0, 80, 120, game_pulseAlpha, 1.0f, 1.0f );
            Draw_Image( FILE_IMG_GAME_THREAD_1, 200, 152 );
            Draw_Image( game_demoTitles[game_demo], 200, 200 );
            if ( --cont_demoFrames < 40 ) {
                game_leaveState = 1;
                if ( game_fade >= 248 ) {
                    GA_FreezeScene();
                    game_leaveState = 2;
                    game_fade = 263;
                    game_scene = SCENE_OPCODE;
                    cont_demoMode = 0;
                    save_data.music = 1;
                }
            }
        }

        if ( game_leaveState != 0 ) {
            if ( game_leaveState == 1 ) {
                game_fade += 8;
                if ( game_fade > 255 ) {
                    game_fade = 255;
                }
            } else {
                game_fade -= 8;
                if ( game_fade < 0 ) {
                    game_fade = 0;
                    game_leaveState = 0;
                }
            }
            Draw_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 192, 192, 192, game_fade );
            Snd_SetMasterVolume( SND_BGM, ( 255 - game_fade ) * 96 + 0x2000 );
        }

        gDPFullSync( game_gfx++ );
        gSPEndDisplayList( game_gfx++ );
        sched_buildFrame->size = ( game_gfx - sched_buildFrame->list ) * sizeof( Gfx );
        sched_cpuTime = OS_CYCLES_TO_USEC( osGetTime() - sched_drawStartTime );
        osSendMesg( &sched_queue, &sched_msgGfx, OS_MESG_NOBLOCK );
    }
}
