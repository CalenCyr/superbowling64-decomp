/*
gacode_bss.c -- the gacode overlay's uninitialised globals that the matching build still defines in assembly
(asm/data/56FF0.bss.s, the overlay's COMMON allocation), defined here with their header types for the native
build. Built into the overlay, so that its scene start clears them with the rest of its bss.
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

u8 ga_bonusOwed[4];                                                    /* 0x8012CDE0, 0x8 bytes on the N64 */
s64 ga_sound;                                                          /* 0x8012CDE8, 0x8 bytes on the N64 */
gaState_t ga_state;                                                    /* 0x8012CDF0, 0x4 bytes on the N64 */
gaPlayerFunc_t ga_gameMode;                                            /* 0x8012CDF4, 0x4 bytes on the N64 */
u8 ga_teamCurrent[2];                                                  /* 0x8012CDF8, 0x4 bytes on the N64 */
gaState_t ga_modeLoop;                                                 /* 0x8012CDFC, 0x4 bytes on the N64 */
s16 ga_bgm;                                                            /* 0x8012CE00, 0x2 bytes on the N64 */
s8 ga_teamPlayers[2][5];                                               /* 0x8012CE02, 0xE bytes on the N64 */
gaSprite_t ga_spinGauge[2];                                            /* 0x8012CE10, 0x410 bytes on the N64 */
gaStage_t *ga_stage;                                                   /* 0x8012D220, 0x4 bytes on the N64 */
u8 ga_steerBall;                                                       /* 0x8012D224, 0x1 bytes on the N64 */
u8 ga_earlyCommit;                                                     /* 0x8012D225, 0x3 bytes on the N64 */
gaLaneAim_t ga_laneAim[2];                                             /* 0x8012D228, 0x10 bytes on the N64 */
u8 ga_parFrame;                                                        /* 0x8012D238, 0x1 bytes on the N64 */
u8 ga_pauseCursor;                                                     /* 0x8012D239, 0x3 bytes on the N64 */
gaPlayerFunc_t ga_endThrowFunc;                                        /* 0x8012D23C, 0x4 bytes on the N64 */
gaSprite_t ga_speedGauge[2];                                           /* 0x8012D240, 0x410 bytes on the N64 */
u8 ga_paused;                                                          /* 0x8012D650, 0x1 bytes on the N64 */
u8 ga_lastScorer;                                                      /* 0x8012D651, 0x7 bytes on the N64 */
gaPlayer_t ga_players[MAX_PLAYERS];                                    /* 0x8012D658, 0x280 bytes on the N64 */
u16 ga_throwCount;                                                     /* 0x8012D8D8, 0x2 bytes on the N64 */
u8 ga_pinsDown;                                                        /* 0x8012D8DA, 0x6 bytes on the N64 */
gaSprite_t ga_timingGauge[2];                                          /* 0x8012D8E0, 0x410 bytes on the N64 */
gaLane_t ga_lanes[2];                                                  /* 0x8012DCF0, 0x1660 bytes on the N64 */
