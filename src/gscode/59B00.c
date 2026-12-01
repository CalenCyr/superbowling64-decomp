/* 59B00.c -- game-select overlay: a menu of three choices */

#include "common.h"
#include "libultra.h"
#include "gscode/gscode.h"
#include "files.h"

/* ===== Data ===== */

/* the three-choice menu; [5]: its title */
static menuItem_t gs_subModeMenu[10] = {
    { -1, FILE_IMG_GS_MODE_MENU_0, 0, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 64, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 128, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 192, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 256, 8, 0xFF, SLIDE_NONE },
#if VERSION_JP
    { -1, FILE_IMG_GS_SUB_MODE_MENU_0, 88, 12, 0xFF, SLIDE_LEFT }, /* JP: placed for its own title image */
#else
    { -1, FILE_IMG_GS_SUB_MODE_MENU_0, 52, 12, 0xFF, SLIDE_LEFT },
#endif
    { 0, FILE_IMG_GS_SUB_MODE_MENU_1, 40, 56, 0xFF, SLIDE_LEFT },
    { 1, FILE_IMG_GS_SUB_MODE_MENU_2, 184, 56, 0xFF, SLIDE_RIGHT },
    { 2, FILE_IMG_GS_SUB_MODE_MENU_3, 112, 144, 0xFF, SLIDE_BOTTOM },
    { -1, MENU_END, 0, 0, 0xFF, SLIDE_NONE },
};

/* per choice: images of its blink */
static s16 gs_subModeBlink[3][6] = {
    { FILE_IMG_GS_SUB_MODE_MENU_1, FILE_IMG_GS_SUB_MODE_BLINK_0, FILE_IMG_GS_SUB_MODE_BLINK_1, FILE_IMG_GS_SUB_MODE_BLINK_2, FILE_IMG_GS_SUB_MODE_BLINK_3, FILE_IMG_GS_SUB_MODE_BLINK_4 },
    { FILE_IMG_GS_SUB_MODE_MENU_2, FILE_IMG_GS_SUB_MODE_BLINK_5, FILE_IMG_GS_SUB_MODE_BLINK_6, FILE_IMG_GS_SUB_MODE_BLINK_7, FILE_IMG_GS_SUB_MODE_BLINK_6, FILE_IMG_GS_SUB_MODE_BLINK_8 },
    { FILE_IMG_GS_SUB_MODE_MENU_3, FILE_IMG_GS_SUB_MODE_BLINK_9, FILE_IMG_GS_SUB_MODE_BLINK_10, FILE_IMG_GS_SUB_MODE_BLINK_11, FILE_IMG_GS_SUB_MODE_BLINK_12, FILE_IMG_GS_SUB_MODE_BLINK_13 },
};

static u8 gs_subModeSlide = 30; /* slide step of the three-choice menu */
static u8 gs_subModeState = 0; /* CHOICE_IN etc. */
static u8 gs_subModeCursor = 0; /* highlighted choice: 0 left, 1 right, 2 below */
static u8 gs_subModeBlinkFrame = 0; /* blink frame, 0 to 29 */

/*
================
GS_SubModeMenu

Frame of a three-choice menu built like GS_PlayersMenu: two choices side by side and a third
below them. Taking a choice sets the sub-mode of game_mode to it (bits 4-5); the third also sets up
one player on one team and clears the argument. Returns 0 while the menu runs; once it has slid out,
1 for a choice taken and 2 for backing out.
================
*/
s32 GS_SubModeMenu( void ) {
    u8 choice;

    if ( gs_subModeState == CHOICE_RUN && ( cont_allPressed & ( A_BUTTON | Z_TRIG ) ) ) {
        Sound_PlaySe( SE_DECIDE, 0 );
        switch ( gs_subModeCursor ) {
        case 0:
            game_mode = game_mode & 0xCF;
            break;
        case 1:
            game_mode = ( game_mode & 0xCF ) | 0x10;
            break;
        case 2:
            game_numPlayers = 1;
            game_lastTeam = 0;
            game_mode = ( ( game_mode & 0xCF ) | 0x20 ) & 0x3F;
            break;
        }
        gs_subModeState = CHOICE_TAKEN;
    }
    if ( gs_subModeState == CHOICE_RUN && ( cont_allPressed & B_BUTTON ) ) {
        Sound_PlaySe( 2, 0 );
        gs_subModeState = CHOICE_BACK;
    }

    Draw_ClearScreen( 0xE0, 0xE0, 0xE0 );
    Draw_Image( FILE_IMG_CA_CACHE_FRAME, 0, 0 );
    Menu_SetItem( gs_subModeMenu, 0, gs_subModeBlink[0][0], MENU_NONE, MENU_NONE, MENU_NONE );
    Menu_SetItem( gs_subModeMenu, 1, gs_subModeBlink[1][0], MENU_NONE, MENU_NONE, MENU_NONE );
    Menu_SetItem( gs_subModeMenu, 2, gs_subModeBlink[2][0], MENU_NONE, MENU_NONE, MENU_NONE );

    if ( gs_subModeState == CHOICE_RUN ) {
        if ( ++gs_subModeBlinkFrame == 30 ) {
            gs_subModeBlinkFrame = 0;
        }
        choice = gs_subModeCursor;
        switch ( choice ) {
        case 0:
            Menu_SetItem( gs_subModeMenu, 0, gs_subModeBlink[0][gs_subModeBlinkFrame / 5],
                           MENU_NONE, MENU_NONE, MENU_NONE );
            Draw_RoundedBox( 0x28, 0x38, 0x60, 0x48, 0xE0, 0xE0, 0xE0, game_pulseAlpha );
            if ( cont_allDpadRepeat & R_JPAD ) {
                gs_subModeCursor = 1;
            }
            if ( cont_allDpadRepeat & D_JPAD ) {
                gs_subModeCursor = 2;
            }
            break;
        case 1:
            Menu_SetItem( gs_subModeMenu, 1, gs_subModeBlink[1][gs_subModeBlinkFrame / 5],
                           MENU_NONE, MENU_NONE, MENU_NONE );
            Draw_RoundedBox( 0xB8, 0x38, 0x60, 0x48, 0xE0, 0xE0, 0xE0, game_pulseAlpha );
            if ( cont_allDpadRepeat & L_JPAD ) {
                gs_subModeCursor = 0;
            }
            if ( cont_allDpadRepeat & D_JPAD ) {
                gs_subModeCursor = 2;
            }
            break;
        case 2:
            Menu_SetItem( gs_subModeMenu, 2, gs_subModeBlink[2][gs_subModeBlinkFrame / 5],
                           MENU_NONE, MENU_NONE, MENU_NONE );
            Draw_RoundedBox( 0x70, 0x90, 0x60, 0x48, 0xE0, 0xE0, 0xE0, game_pulseAlpha );
            if ( cont_allDpadRepeat & L_JPAD ) {
                gs_subModeCursor = 0;
            }
            if ( cont_allDpadRepeat & R_JPAD ) {
                gs_subModeCursor = 1;
            }
            break;
        }
        if ( gs_subModeCursor != choice ) {
            gs_subModeBlinkFrame = 0;
            Game_StartPulse();
            Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
        }
    }

    Menu_DrawItems( gs_subModeMenu, gs_subModeSlide );
    switch ( gs_subModeState ) {
    case CHOICE_IN:
        gs_subModeMenu[5].slide = SLIDE_LEFT;
        gs_subModeSlide -= 2;
        if ( gs_subModeSlide == 0 ) {
            gs_subModeState = CHOICE_RUN;
            Game_StartPulse();
        }
        break;
    case CHOICE_TAKEN:
    case CHOICE_BACK:
        gs_subModeMenu[5].slide = SLIDE_RIGHT;
        gs_subModeSlide += 2;
        if ( gs_subModeSlide == 30 ) {
            if ( gs_subModeState == CHOICE_TAKEN ) {
                gs_subModeState = CHOICE_IN;
                return 1;
            }
            gs_subModeState = CHOICE_IN;
            return 2;
        }
        break;
    }
    return 0;
}
