/* 6BE70.c -- opcode overlay */

#include "common.h"
#include "libultra.h"
#include "opcode/opcode.h"
#include "files.h"

/* The unit's uninitialised state (it has no .data). */
static u16 op_modeFrames; /* frames in the current mode */

/* frames of the logo of mode 0: JP shows it longer (it has no logo of mode 0xA before it) */
#if VERSION_JP
#define OP_LOGO_FRAMES  80
#else
#define OP_LOGO_FRAMES  70
#endif

/*
================
OP_Init

Entry of the overlay: in mode 0xA, Start held selects mode 0xFE, and no controller in port 1 mode 0xFD.
JP opens on its first logo (mode 0) instead, where Start held selects mode 0xFE and otherwise the logo's
sound plays; it has no no-controller screen.
================
*/
void OP_Init( void ) {
    op_modeFrames = 0;
#if VERSION_JP
    if ( op_nextMode == 0 ) {
        if ( cont_allHeld & START_BUTTON ) {
            op_nextMode = 0xFE;
        } else {
            Sound_PlaySe( 0x43, 0 );
        }
    }
#else
    if ( op_nextMode == 10 ) {
        if ( cont_allHeld & START_BUTTON ) {
            op_nextMode = 0xFE;
        }
        if ( cont_noController == 1 ) {
            op_nextMode = 0xFD;
        }
    }
#endif
}

/*
================
OP_Frame

The opening's modes: two logo screens, the title with its demo games, then OP_CheckSettings's and
OP_PakScreen's screens. Each logo and the title count frames in op_modeFrames, then ask to leave.
JP has one logo (mode 0, longer), no no-controller screen, and returns from the Controller Pak screen to it.
================
*/
// RULE-EXCEPTION: s32 with no return value: retail keeps v0 live at the exit
s32 OP_Frame( void ) {
    s32 i;

    switch ( op_nextMode ) {
#if !VERSION_JP
    case 10:
        Draw_ClearScreen( 0xE0, 0xE0, 0xE0 );
        Draw_Image( 0xB58, 0, 0 );
        if ( ++op_modeFrames >= 150 ) {
            game_leaveState = 1;
            if ( game_fade == 0xFF ) {
                game_fade = 0x107;
                game_leaveState = 2;
                op_nextMode = 0;
                op_modeFrames = 0;
                Sound_PlaySe( 0x43, 0 );
            }
        }
        break;
#endif
    case 0:
        Draw_ClearScreen( 0xE0, 0xE0, 0xE0 );
        Draw_Image( FILE_IMG_OP_FRAME_0, 0x3C, 0x58 );
        if ( ++op_modeFrames >= OP_LOGO_FRAMES ) {
            game_leaveState = 1;
            if ( game_fade == 0xFF ) {
                game_fade = 0x107;
                game_leaveState = 2;
                op_nextMode = 1;
                op_modeFrames = 0;
            }
        }
        break;
    case 1:
        if ( op_modeFrames == 6 ) {
            Sound_PlayBgm( 0 );
        }
        Draw_ClearScreen( 0xE0, 0xE0, 0xE0 );
        Draw_Image( FILE_IMG_OP_FRAME_1, 0, 0 );
#if VERSION_JP
        Draw_ImageScaled( FILE_IMG_OP_FRAME_2, 0x44, 0xA8, game_pulseAlpha, 1.0f, 1.0f );
#else
        Draw_ImageScaled( FILE_IMG_OP_FRAME_2, 0x44, 0xA0, game_pulseAlpha, 1.0f, 1.0f );
#endif
        if ( ++op_modeFrames >= 450 ) {
            game_leaveState = 1;
            if ( game_fade == 0xFF ) {
                game_fade = 0x107;
                game_scene = 0;
                game_leaveState = 2;
                cont_demoFrames = 1200;
                cont_demoMode = 1;
                save_data.music = 0;
                if ( ++game_demo == 4 ) {
                    game_demo = 0;
                }
                game_mode = 0;
                switch ( game_demo ) {
                case 0:
                    game_lastTeam = guRandom() % 2;
                    game_numPlayers = game_lastTeam + 1;
                    break;
                case 1:
                    game_mode = 0x10;
                    game_lastTeam = guRandom() % 2;
                    game_numPlayers = game_lastTeam + 1;
                    break;
                case 2:
                    game_mode = 0x20;
                    game_lastTeam = guRandom() % 2;
                    game_numPlayers = game_lastTeam + 1;
                    break;
                case 3:
                    game_mode = game_demo;   /* demo 3 plays game mode 3 */
                    game_lastTeam = 1;
                    game_numPlayers = 2;
                    break;
                }
                game_stage = guRandom() % 80 / 10;
                for ( i = 0; i < game_numPlayers; i++ ) {
                    game_players[i] = ( game_demoCharacter++ & 7 ) | 0x80;
                }
                for ( i = 0; i < game_numPlayers; i++ ) {
                    if ( ( game_players[i] >> 7 ) || !( ( game_players[i] >> 4 ) & 7 ) ) {
                        game_playerNames[i] = game_defaultNames[game_players[i] & 0xF];
                    }
                }
            }
        }
        if ( ( cont_pressed[0] & START_BUTTON ) && !game_leaveState ) {
            Sound_PlaySe( 1, 0 );
            op_nextMode = 2;
            op_modeFrames = 0;
        }
        break;
    case 2:
        Draw_ClearScreen( 0xE0, 0xE0, 0xE0 );
        Draw_Image( FILE_IMG_OP_FRAME_1, 0, 0 );
        if ( !OP_CheckSettings() ) {
            game_leaveState = 1;
            op_nextMode = 3;
        }
        break;
    case 3:
        Draw_ClearScreen( 0xE0, 0xE0, 0xE0 );
        Draw_Image( FILE_IMG_OP_FRAME_1, 0, 0 );
        if ( game_fade == 0xFF ) {
            game_fade = 0x107;
            game_leaveState = 2;
            game_scene = 4;
        }
        break;
#if VERSION_JP
    case 0xFF:
        /* an empty mode: the compiled switch tests for it and leaves */
        break;
    case 0xFE:
        if ( !OP_PakScreen() ) {
            Sound_PlaySe( 0x43, 0 );
            op_nextMode = 0;
        }
        break;
#else
    case 0xFD:
        Draw_ClearScreen( 0xE0, 0xE0, 0xE0 );
        Draw_Image( 0xB5A, 0x48, 0x60 );
        break;
    case 0xFE:
        if ( !OP_PakScreen() ) {
            op_nextMode = 10;
        }
        break;
#endif
    }
}

