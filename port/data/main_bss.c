/*
main_bss.c -- the main segment's uninitialised globals that the matching build still defines in assembly
(asm/data/80066B30.bss.s, the linker's COMMON allocation, and 2DF0's bss), defined here with their header types
for the native build. The comment gives each object's address and extent in the retail link; arrays declared
without a bound get the retail extent.
*/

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
#include "dbgtext.h"
#include "ground.h"
#include "sprite.h"
#include "overlay.h"
#include "object.h"
#include "menu.h"
#include "save.h"
#include "sram.h"
#include "hostio.h"
#include "gridedit.h"
#include "variables.h"
#include "functions.h"
#include "gacode/gacode.h"

u8 scene_renderModeChanged;                                            /* 0x80066B30, 0x1 bytes on the N64 */
u8 scene_cullBack;                                                     /* 0x80066B31, 0x1 bytes on the N64 */
u8 scene_lighting;                                                     /* 0x80066B32, 0x6 bytes on the N64 */
OSMesgQueue cont_siQueue;                                              /* 0x80066B38, 0x18 bytes on the N64 */
audioTask_t *sched_audioProgram;                                      /* 0x80066B50, 0x8 bytes on the N64 */
OSContPad cont_pads[MAXCONTROLLERS];                                   /* 0x80066B58, 0x18 bytes on the N64 */
OSIoMesg boot_dmaRequest;                                              /* 0x80066B70, 0x18 bytes on the N64 */
s32 mem_lastFree;                                                      /* 0x80066B88, 0x4 bytes on the N64 */
s32 cont_result;                                                       /* 0x80066B8C, 0x4 bytes on the N64 */
s32 sched_msgDpDone;                                                   /* 0x80066B90, 0x8 bytes on the N64 */
OSPfs cont_pakPfs;                                                     /* 0x80066B98, 0x68 bytes on the N64 */
OSPfsState cont_noteState;                                             /* 0x80066C00, 0x20 bytes on the N64 */
u8 game_pinFrame[4];                                                   /* 0x80066C20, 0x4 bytes on the N64 */
s16 cont_rumblePhase[NUM_PLAYERS];                                     /* 0x80066C24, 0x4 bytes on the N64 */
s32 cont_maxNotes;                                                     /* 0x80066C28, 0x4 bytes on the N64 */
OSMesg cont_requestMsgs[1];                                            /* 0x80066C2C, 0x4 bytes on the N64 */
u8 scene_ucode;                                                        /* 0x80066C34, 0x4 bytes on the N64 */
u16 *sched_framebuffers[3];                                            /* 0x80066C38, 0xC bytes on the N64 */
u16 save_promptChoice;                                                 /* 0x80066C44, 0x4 bytes on the N64 */
OSTime sched_gfxStartTime;                                             /* 0x80066C48, 0x8 bytes on the N64 */
objNode_t obj_list;                                                    /* 0x80066E00, 0x10 bytes on the N64 */
u8 cont_deleteExtName[4];                                              /* 0x80066E10, 0x4 bytes on the N64 */
u16 scene_addLayer;                                                    /* 0x80066E14, 0x4 bytes on the N64 */
s8 game_firstRolls[4][10];                                             /* 0x80066E18, 0x28 bytes on the N64 */
/* sound_seTable (0x80066E40, 0x1390 bytes on the N64): at the end of this file */
playerName_t game_playerNames[4];                                       /* 0x80068218, 0x38 bytes on the N64 */
u64 boot_contStack[CONT_STACK_SIZE / sizeof( u64 )];                   /* 0x80068250, 0x800 bytes on the N64 */
u8 game_throw[8];                                                       /* 0x80068A50, 0x8 bytes on the N64 */
rgba8_t scene_primColor;                                               /* 0x80068ACC, 0x804 bytes on the N64 */
s8 cont_stickX[NUM_PLAYERS];                                           /* 0x800692D0, 0x4 bytes on the N64 */
s32 cont_usedNotes;                                                    /* 0x800692D4, 0x4 bytes on the N64 */
HostPacket host_packet;                                                /* 0x800692D8, 0x60 bytes on the N64 */
OSPiHandle sram_handle;                                                /* 0x80069338, 0x74 bytes on the N64 */
u8 scene_addByMaterial;                                                /* 0x800693AC, 0x4 bytes on the N64 */
u32 cont_demoFrames;                                                   /* 0x800693B0, 0x8 bytes on the N64 */
OSMesg boot_piMsgs[8];                                                 /* 0x800693B8, 0x20 bytes on the N64 */
OSPiHandle *audio_samplePiHandle;                                      /* 0x800693D8, 0x4 bytes on the N64 */
u8 game_gamesWon[2];                                                   /* 0x800693DC, 0x2 bytes on the N64 */
u8 cont_pakPlugged;                                                    /* 0x800693DE, 0x2 bytes on the N64 */
u8 save_pakId[0x20];                                                   /* 0x800693E8, 0x20 bytes on the N64 */
s32 sched_msgRetrace;                                                  /* 0x80069408, 0x4 bytes on the N64 */
u8 scene_texturing;                                                    /* 0x8006940C, 0x1 bytes on the N64 */
u8 cont_rumbleFrames[NUM_PLAYERS];                                     /* 0x8006940D, 0x3 bytes on the N64 */
GfxFrame sched_gfxFrames[2];                                           /* 0x80069410, 0x30010 bytes on the N64 */
void *scene_addMatrix;                                                 /* 0x80099420, 0x8 bytes on the N64 */
OSMesgQueue sched_queue;                                               /* 0x80099428, 0x18 bytes on the N64 */
OSTime sched_drawStartTime;                                            /* 0x80099440, 0x8 bytes on the N64 */
u8 scene_addNoZBuffer;                                                 /* 0x80099448, 0x4 bytes on the N64 */
s32 cont_freeBytes;                                                    /* 0x8009944C, 0x4 bytes on the N64 */
OSTime sound_taskStart;                                                /* 0x80099450, 0x8 bytes on the N64 */
u8 game_frameFlags[4][10];                                             /* 0x80099458, 0x28 bytes on the N64 */
s32 cam_count;                                                         /* 0x80099480, 0x8 bytes on the N64 */
f32 score_splitRates[3][4];                                            /* 0x80099488, 0x30 bytes on the N64 */
s8 game_thirdRolls[4];                                                      /* 0x800994B8, 0x4 bytes on the N64 */
u16 cont_allHeld;                                                      /* 0x800994BC, 0x2 bytes on the N64 */
u8 game_playerDone[0x12];                                                  /* 0x800994BE, 0x12 bytes on the N64 */
waveBank_t sound_seWaveBank;                                           /* 0x800994D0, 0x3A98 bytes on the N64 */
u16 scene_tmemNext;                                                    /* 0x8009CF68, 0x4 bytes on the N64 */
u32 cont_deleteGameCode;                                               /* 0x8009CF6C, 0x4 bytes on the N64 */
combine_t scene_combine;                                               /* 0x8009CF70, 0x10 bytes on the N64 */
u16 game_splits[4];                                                    /* 0x8009CF80, 0x8 bytes on the N64 */
u8 scene_viewMask;                                                     /* 0x8009CF89, 0x3 bytes on the N64 */
OSMesg sound_frameMsgs[1];                                             /* 0x8009CF8C, 0x4 bytes on the N64 */
OSMesg D_8009CF98[1];                                                  /* 0x8009CF98, 0x4 bytes on the N64 */
u8 scene_addSurface;                                                   /* 0x8009CF9C, 0x2 bytes on the N64 */
u16 cam_perspNorm;                                                     /* 0x8009CF9E, 0x2 bytes on the N64 */
sceneCamera_t *cam_cameras[4];                                          /* 0x8009CFA0, 0x10 bytes on the N64 */
u8 game_pulseAlpha;                                                    /* 0x8009CFB0, 0x8 bytes on the N64 */
OSMesg cont_replyMsgs[1];                                              /* 0x8009D02C, 0x4 bytes on the N64 */
u16 game_duelScores[2][3];                                             /* 0x8009D030, 0x10 bytes on the N64 */
OSMesgQueue sound_doneQueue;                                           /* 0x8009D040, 0x18 bytes on the N64 */
s32 sched_msgPreNmi;                                                   /* 0x8009D058, 0x4 bytes on the N64 */
s8 cont_allStickX;                                                     /* 0x8009D05C, 0x4 bytes on the N64 */
OSMesg sched_retraceMsgs[1];                                           /* 0x8009D060, 0x4 bytes on the N64 */
u16 scene_addMaterial;                                                 /* 0x8009D064, 0x4 bytes on the N64 */
OSMesg game_drawMsgs[1];                                               /* 0x8009D068, 0x8 bytes on the N64 */
u16 game_spares[4];                                                    /* 0x8009D088, 0x8 bytes on the N64 */
u16 cont_deleteCompany;                                                /* 0x8009D090, 0x8 bytes on the N64 */
saveData_t save_data;                                                  /* 0x8009D098, 0x100 bytes on the N64 */
u16 cont_lastHeld[NUM_PLAYERS];                                        /* 0x8009D198, 0x4 bytes on the N64 */
u8 game_frame[4];                                                      /* 0x8009D19C, 0x4 bytes on the N64 */
drawEntry_t scene_drawList[0x5DC0 / 0xC];                                          /* 0x8009D1A0, 0x5DC0 bytes on the N64 */
s32 sched_msgGfx;                                                      /* 0x800A2FD4, 0x4 bytes on the N64 */
s8 cont_stickY[NUM_PLAYERS];                                           /* 0x800A2FD8, 0x4 bytes on the N64 */
s32 obj_paramsEnded;                                                   /* 0x800A2FDC, 0x4 bytes on the N64 */
objParams_t *obj_params;                                               /* 0x800A2FE0, 0x4 bytes on the N64 */
u8 boot_largeFrameCache;                                                         /* 0x800A2FE4, 0x4 bytes on the N64 */
f32 score_spareRates[3][4];                                            /* 0x800A2FE8, 0x30 bytes on the N64 */
u8 scene_view;                                                         /* 0x800A3018, 0x8 bytes on the N64 */
s8 game_secondRolls[4][10];                                            /* 0x800A3020, 0x28 bytes on the N64 */
seqHeader_t *sound_nextBgm;                                            /* 0x800A3048, 0x4 bytes on the N64 */
u8 game_strikeRun[4];                                                  /* 0x800A304C, 0x4 bytes on the N64 */
u16 game_firstBallPins[4][12];                                         /* 0x800A3050, 0x60 bytes on the N64 */
void *scene_modelMtx;                                                  /* 0x800A30B0, 0x4 bytes on the N64 */
u8 scene_surface;                                                      /* 0x800A30B4, 0xC bytes on the N64 */
u32 str_files[0x8CA0 / 4];                                                       /* 0x800A30C0, 0x8CA0 bytes on the N64 */
OSPiHandle *boot_romHandle;                                            /* 0x800ABD60, 0x10 bytes on the N64 */
u8 sound_heap[SOUND_HEAP_SIZE] __attribute__(( aligned( 16 ) ));                                                 /* 0x800ABD70, 0x33800 bytes on the N64 */
u32 scene_geometryMode;                                                /* 0x800DF570, 0x8 bytes on the N64 */
OSMesgQueue boot_dmaQueue;                                             /* 0x800DF578, 0x18 bytes on the N64 */
s16 save_choiceWidth[SAVE_CHOICE_SLOTS];                                               /* 0x800DF590, 0x4 bytes on the N64 */
u8 game_ballState[2];                                                  /* 0x800DF595, 0x3 bytes on the N64 */
gameSetup_t game_setup;                                                /* 0x800DF59C, 0x34 bytes on the N64 */
s8 score_plateNumbers[4];                                               /* 0x800DF5D0, 0x4 bytes on the N64 */
u16 scene_material;                                                    /* 0x800DF5D4, 0x4 bytes on the N64 */
f32 score_strikeRates[3][4];                                           /* 0x800DF5D8, 0x30 bytes on the N64 */
s8 cont_allStickY;                                                     /* 0x800DF628, 0x8 bytes on the N64 */
s16 game_frameScores[4][10];                                           /* 0x800DF630, 0x50 bytes on the N64 */
u8 cont_rumble[NUM_PLAYERS];                                           /* 0x800DF680, 0x2 bytes on the N64 */
u8 scene_geometryChanged;                                              /* 0x800DF682, 0x6 bytes on the N64 */
OSMesgQueue game_drawQueue;                                            /* 0x800DF688, 0x18 bytes on the N64 */
OSMesg sound_doneMsgs[1];                                              /* 0x800DF6A0, 0x4 bytes on the N64 */
s32 sched_msgAudio;                                                    /* 0x800DF6A4, 0x4 bytes on the N64 */
s16 scene_drawHead;                                                    /* 0x800DF6A8, 0x4 bytes on the N64 */
s32 audio_sampleFlags;                                                 /* 0x800DF6B0, 0x4 bytes on the N64 */
u16 game_strikes[4];                                                   /* 0x800DF6B4, 0x8 bytes on the N64 */
u16 scene_addMesh;                                                     /* 0x800DF6BC, 0x4 bytes on the N64 */
waveBank_t sound_bgmWaveBank;                                          /* 0x800DF6C0, 0x4E20 bytes on the N64 */
u16 cont_pressed[NUM_PLAYERS];                                         /* 0x800E44E0, 0x8 bytes on the N64 */
playerRecord_t game_sessionRecords[4];                                 /* 0x800E44E8, 0x70 bytes on the N64 */
s32 sched_msgSpDone;                                                   /* 0x800E4558, 0x8 bytes on the N64 */
s16 scene_bucketTails[DRAW_BUCKETS];                                   /* 0x800E4560, 0x800 bytes on the N64 */
u8 scene_zBuffer;                                                      /* 0x800E4D60, 0x2 bytes on the N64 */
u16 cont_allPressed;                                                   /* 0x800E4D62, 0x2 bytes on the N64 */
u32 scene_renderMode2;                                                 /* 0x800E4D64, 0x4 bytes on the N64 */
u16 save_choiceY[SAVE_CHOICE_SLOTS];                                                   /* 0x800E4D68, 0x4 bytes on the N64 */
u8 scene_twoCycle;                                                     /* 0x800E4D6C, 0x4 bytes on the N64 */
puff_t scene_puffs[NUM_PUFFS];                                         /* 0x800E4D70, 0x258 bytes on the N64 */
s32 cont_pakPort;                                                      /* 0x800E4FC8, 0x4 bytes on the N64 */
OSMesg cont_siMsgs;                                                    /* 0x800E4FCC, 0x4 bytes on the N64 */
u8 cont_hasRumble[NUM_PLAYERS];                                        /* 0x800E4FD0, 0x10 bytes on the N64 */
s16 scene_bucketHeads[DRAW_BUCKETS];                                   /* 0x800E4FE0, 0x800 bytes on the N64 */
u16 save_choiceX[SAVE_CHOICE_SLOTS];                                                   /* 0x800E57E0, 0x4 bytes on the N64 */
u16 cont_held[NUM_PLAYERS];                                            /* 0x800E57E4, 0x4 bytes on the N64 */
OSMesgQueue sched_retraceQueue;                                        /* 0x800E57E8, 0x18 bytes on the N64 */
u64 boot_yieldBuffer[OS_YIELD_DATA_SIZE / sizeof( u64 )];              /* 0x800E5800, 0xC00 bytes on the N64 */
OSPfs cont_rumblePfs[NUM_PLAYERS];                                     /* 0x800E6400, 0xD0 bytes on the N64 */
N_ALGlobals audio_globals;                                             /* 0x800E64D0, 0x50 bytes on the N64 */
OSMesgQueue sound_frameQueue;                                          /* 0x800E6520, 0x18 bytes on the N64 */
s16 save_choiceHeight[SAVE_CHOICE_SLOTS];                                              /* 0x800E6538, 0x28 bytes on the N64 */
f32 game_ballPos[2][3];                                                /* 0x800E6560, 0x18 bytes on the N64 */
u8 cont_pakWrite;                                                      /* 0x800E6578, 0x1 bytes on the N64 */
u8 scene_smooth;                                                       /* 0x800E6579, 0x3 bytes on the N64 */
objClass_t *obj_classes;                                               /* 0x800E657C, 0x4 bytes on the N64 */
u8 scene_addTwoCycle;                                                  /* 0x800E6580, 0x4 bytes on the N64 */
s32 cont_noteIndex;                                                    /* 0x800E6584, 0x4 bytes on the N64 */
u8 scene_fog;                                                          /* 0x800E6588, 0x8 bytes on the N64 */
OSMesgQueue cont_requestQueue;                                         /* 0x800E6690, 0x20 bytes on the N64 */
f32 score_averages[3][4];                                              /* 0x800E66B0, 0x30 bytes on the N64 */
u16 cont_allDpadRepeat;                                                /* 0x800E6758, 0x4 bytes on the N64 */
OSMesg boot_dmaMsgs[1];                                                /* 0x800E675C, 0x4 bytes on the N64 */
u16 cont_dpadRepeat[NUM_PLAYERS];                                      /* 0x800E6760, 0x10 bytes on the N64 */
Mtx scene_puffMtx[2][NUM_PUFFS];                                       /* 0x800E6770, 0x1900 bytes on the N64 */
s16 scene_numDraws;                                                    /* 0x800E8070, 0x8 bytes on the N64 */
OSMesgQueue D_800E8078;                                                /* 0x800E8078, 0x18 bytes on the N64 */
u64 boot_gameStack[GAME_STACK_SIZE / sizeof( u64 )];                   /* 0x800E8090, 0x2000 bytes on the N64 */
s16 game_totals[4];                                                     /* 0x800EA090, 0x8 bytes on the N64 */
N_ALSynth *synth_driver;                                               /* 0x800EA098, 0x10 bytes on the N64 */
fxStorage_t synth_fxStorage;                                           /* 0x800EA0A8, 0x18 bytes on the N64 */
s32 cam_manual;                                                        /* 0x800EA0C0, 0x4 bytes on the N64 */
rgba8_t scene_envColor;                                                /* 0x800EA0C8, 0x4 bytes on the N64 */
u8 scene_combineChanged;                                               /* 0x800EA0CC, 0x14 bytes on the N64 */
void *obj_scene[0x320 / 4];                                                     /* 0x800EA120, 0x320 bytes on the N64 */
u8 sound_bgmBuffers[2][BGM_BUFFER_SIZE] __attribute__(( aligned( 16 ) ));                            /* 0x800EA440, 0x8CA0 bytes on the N64 */
u8 obj_hostFile[0x4B00];                                               /* 0x800F30E0, 0x4B00 bytes on the N64 */
u8 scene_texGen;                                                       /* 0x800F7BE0, 0x8 bytes on the N64 */
OSContStatus cont_status[MAXCONTROLLERS];                              /* 0x800F7BE8, 0x10 bytes on the N64 */
s32 obj_frameStep;                                                     /* 0x800F7BF8, 0x8 bytes on the N64 */
u16 game_secondBallPins[4][12];                                        /* 0x800F7C18, 0x60 bytes on the N64 */
u8 cont_deleteGameName[16];                                            /* 0x800F7C78, 0x18 bytes on the N64 */
u64 boot_dramStack[SP_DRAM_STACK_SIZE64];                              /* 0x800F7C90, 0x400 bytes on the N64 */
u8 scene_addCullBack;                                                  /* 0x800F8090, 0x4 bytes on the N64 */
Gfx *game_gfx;                                                         /* 0x800F8094, 0x4 bytes on the N64 */
OSMesgQueue cont_replyQueue;                                           /* 0x800F8098, 0x18 bytes on the N64 */
fileCacheEntry_t cache_files[FILECACHE_SIZE];                          /* 0x800F80B0, 0x8000 bytes on the N64 */
u8 scene_addUcode;                                                     /* 0x801000B0, 0x4 bytes on the N64 */
u32 scene_renderMode1;                                                 /* 0x801000B4, 0x4 bytes on the N64 */
saveData_t *save_dataPtr;                                              /* 0x801000B8, 0x8 bytes on the N64 */
OSMesg sched_msgs[8];                                                  /* 0x801000C0, 0x20 bytes on the N64 */
OSMesgQueue boot_piQueue;                                              /* 0x801000E0, 0x20 bytes on the N64 */
floorGrid_t game_floorGrids[2];                                        /* 0x80100100, 0x1F58 bytes on the N64 */
GfxFrame *sched_buildFrame;                                            /* 0x80102070, 0x10 bytes on the N64 */
u8 lz_readBuffer[0x8000];                                                    /* 0x80102080, 0x8000 bytes on the N64 */
u16 cont_stickDpad[NUM_PLAYERS];                                       /* 0x800619B0, 0x8 bytes on the N64 */
u8 cont_siEvent[0x28];                                                     /* 0x800619B8, 0x28 bytes on the N64 */

/* sound_seTable holds the BFX file's entries after its header, as many as the retail object's 0x1390 bytes hold on
   the N64 (8 bytes each); a host seEntry_t is wider, so the storage is a header and that many entries */
#ifdef __APPLE__
/* Mach-O has no aliases: the storage takes sound_seTable's symbol name itself */
struct {
    seTable_t table;
    seEntry_t more[PORT_SETABLE_ENTRIES - 1];
} port_seTable __asm__( "_sound_seTable" );
#else
static struct {
    seTable_t table;
    seEntry_t more[PORT_SETABLE_ENTRIES - 1];
} port_seTable;
extern seTable_t sound_seTable __attribute__(( alias( "port_seTable" ) ));
#endif
