/* 5AD50.c -- game-select overlay: the player setup and its name entry. Originally gs_entry.c (JP's assert() names
   it), whose line numbers this layout keeps up to GS_PlayerSetup's assert: its line, 495, is in the JP bytes (R23). */

#include "common.h"
#include "libultra.h"
#include "gscode/gscode.h"
#include "filecache.h"
#include "dbgtext.h"
#include "libc.h"
#include <assert.h>
#include "files.h"

/* ===== Data ===== */

/* the player setup: [5] its title, ids 9-0x10 the players' names */
static menuItem_t gs_setupMenu[31] = {
    { -1, FILE_IMG_GS_MODE_MENU_0, 0, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 64, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 128, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 192, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 256, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_SETUP_MENU_0, 66, 13, 0xFF, SLIDE_LEFT },
    { -1, FILE_IMG_GS_SETUP_MENU_1, 22, 49, 0xFF, SLIDE_LEFT },
    { 0, FILE_IMG_GS_SETUP_MENU_2, 30, 68, 0xFF, SLIDE_LEFT },
    { 1, 0x0, 0, 68, 0xFF, SLIDE_BOTTOM },
    { 2, 0x0, 0, 68, 0xFF, SLIDE_BOTTOM },
    { 3, 0x0, 0, 68, 0xFF, SLIDE_BOTTOM },
    { 4, 0x0, 0, 68, 0xFF, SLIDE_BOTTOM },
    { 19, FILE_IMG_GS_SETUP_MENU_3, 162, 49, 0xFF, SLIDE_RIGHT },
    { 20, FILE_IMG_GS_SETUP_MENU_4, 265, 66, 0xFF, SLIDE_RIGHT },
    { 21, FILE_IMG_GS_SETUP_MENU_5, 265, 66, 0, SLIDE_RIGHT },
    { 22, FILE_IMG_GS_SETUP_MENU_6, 265, 82, 0, SLIDE_RIGHT },
    { 5, FILE_IMG_GS_SETUP_MENU_7, 47, 102, 0xFF, SLIDE_LEFT },
    { 9, FILE_IMG_GS_SETUP_MENU_8, 47, 115, 0xFF, SLIDE_LEFT },
    { 13, FILE_IMG_GS_SETUP_MENU_9, 43, 129, 0xFF, SLIDE_LEFT },
    { 6, FILE_IMG_GS_SETUP_MENU_10, 109, 102, 0xFF, SLIDE_LEFT },
    { 10, FILE_IMG_GS_SETUP_MENU_8, 109, 115, 0xFF, SLIDE_LEFT },
    { 14, FILE_IMG_GS_SETUP_MENU_9, 105, 129, 0xFF, SLIDE_LEFT },
    { 7, FILE_IMG_GS_SETUP_MENU_11, 171, 102, 111, SLIDE_RIGHT },
    { 11, FILE_IMG_GS_SETUP_MENU_8, 171, 115, 111, SLIDE_RIGHT },
    { 15, FILE_IMG_GS_SETUP_MENU_9, 167, 129, 111, SLIDE_RIGHT },
    { 8, FILE_IMG_GS_SETUP_MENU_12, 233, 102, 111, SLIDE_RIGHT },
    { 12, FILE_IMG_GS_SETUP_MENU_8, 233, 115, 111, SLIDE_RIGHT },
    { 16, FILE_IMG_GS_SETUP_MENU_9, 229, 129, 111, SLIDE_RIGHT },
    { 17, FILE_IMG_GS_SETUP_MENU_13, 58, 188, 0xFF, SLIDE_BOTTOM },
    { 18, FILE_IMG_GS_SETUP_MENU_14, 164, 188, 0xFF, SLIDE_BOTTOM },
    { -1, MENU_END, 0, 0, 0xFF, SLIDE_NONE },
};

/* the name entry: id 0x17 its background, 0x18 the character grid, 0x19 the cursor */
static menuItem_t gs_nameEntryMenu[7] = {
    { 23, 0x0, 0, 0, 0, SLIDE_NONE },
    { 24, 0x0, 0, 0, 0, SLIDE_NONE },
    { 25, 0x0, 0, 0, 0, SLIDE_NONE },
    { 26, 0x0, 0, 0, 0, SLIDE_NONE },
    { 27, 0x0, 0, 0, 0, SLIDE_NONE },
    { 28, 0x0, 0, 0, 0, SLIDE_NONE },
    { -1, MENU_END, 0, 0, 0xFF, SLIDE_NONE },
};

/* images of the Rumble Pak marker's blink */
static s16 gs_rumbleBlink[4] = {
    FILE_IMG_GS_SETUP_MENU_4, FILE_IMG_GS_RUMBLE_BLINK_0, FILE_IMG_GS_RUMBLE_BLINK_1, FILE_IMG_GS_RUMBLE_BLINK_0,
};

/* image of each digit of a handicap */
static u16 gs_handicapDigits[10] = {
    FILE_IMG_GS_HANDICAP_DIGITS, FILE_IMG_SCORE_PLAYER_ICONS_5, FILE_IMG_SCORE_PLAYER_ICONS_6, FILE_IMG_SCORE_PLAYER_ICONS_7, FILE_IMG_SCORE_PLAYER_ICONS_8, FILE_IMG_SCORE_PLAYER_ICONS_9, FILE_IMG_SCORE_PLAYER_ICONS_10, FILE_IMG_SCORE_PLAYER_ICONS_11,
    FILE_IMG_SCORE_PLAYER_ICONS_12, FILE_IMG_SCORE_PLAYER_ICONS_13,
};

static s32 gs_nameEntryStep = 0; /* step of the name entry: 1 next player, 2 backed out, 5 done */

/* the characters of the name entry: per set, case, row (5) and column (12) */
static u16 gs_nameEntryChars[3 * 2 * 5 * 12] = {
    52, 47, 43, 38, 35, 30, 25, 20, 15, 10, 5, 0,
    53, 48, 44, 39, 87, 31, 26, 21, 16, 11, 6, 1,
    54, 49, 87, 40, 36, 32, 27, 22, 17, 12, 7, 2,
    55, 50, 45, 41, 87, 33, 28, 23, 18, 13, 8, 3,
    56, 51, 46, 42, 37, 34, 29, 24, 19, 14, 9, 4,
    87, 87, 87, 87, 87, 87, 82, 77, 72, 67, 62, 57,
    87, 87, 87, 87, 87, 87, 83, 78, 73, 68, 63, 58,
    87, 87, 87, 87, 87, 87, 84, 79, 74, 69, 64, 59,
    87, 87, 87, 87, 87, 87, 85, 80, 75, 70, 65, 60,
    87, 87, 87, 87, 87, 87, 86, 81, 76, 71, 66, 61,
    140, 135, 131, 126, 123, 118, 113, 108, 103, 98, 93, 88,
    141, 136, 132, 127, 87, 119, 114, 109, 104, 99, 94, 89,
    142, 137, 87, 128, 124, 120, 115, 110, 105, 100, 95, 90,
    143, 138, 133, 129, 87, 121, 116, 111, 106, 101, 96, 91,
    144, 139, 134, 130, 125, 122, 117, 112, 107, 102, 97, 92,
    87, 87, 87, 87, 87, 174, 170, 165, 160, 155, 150, 145,
    87, 87, 87, 87, 87, 175, 171, 166, 161, 156, 151, 146,
    87, 87, 87, 87, 87, 87, 172, 167, 162, 157, 152, 147,
    87, 87, 87, 87, 87, 87, 173, 168, 163, 158, 153, 148,
    87, 87, 87, 87, 87, 87, 87, 169, 164, 159, 154, 149,
    176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187,
    188, 189, 190, 191, 192, 193, 194, 195, 196, 197, 198, 199,
    200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211,
    212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 87, 87, 87,
    240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251,
    252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263,
    264, 265, 266, 267, 268, 269, 270, 271, 272, 273, 274, 275,
    276, 277, 278, 279, 280, 281, 282, 283, 284, 285, 286, 287,
    288, 289, 290, 291, 292, 293, 294, 87, 87, 87, 87, 87,
};

static u8 gs_gridExitColumn = 4; /* column the cursor left the grid from */
#if !VERSION_JP
static s32 gs_clearRecordAnswer = 0; /* answer of the prompt to clear a team's record */
#endif
static s32 gs_setupFrames = 0; /* frame counter of the player setup */
static u8 gs_setupSlide = 30; /* slide step of the player setup */
static u8 gs_setupState = 0; /* CHOICE_IN etc. */
static u8 gs_cHeldFrames = 0; /* frames a C button is held */

/* ===== State ===== */

static u8 gs_teamPromptChoice;                /* choice of the team prompt: 0 keep the name, 1 clear the record */
static u8 gs_rumbleStatus[2];                 /* per port: controller status the Rumble Pak check compares with */
static u8 gs_namePlayer;                      /* player whose name is entered */
static s8 gs_nameCursorX;                     /* column of the cursor; on the row below the grid, 4 to 6 the sets, 7 the end */
static s8 gs_nameCursorY;                     /* row of the cursor, 0 to 4; -1: the row below the grid */
static u8 gs_nameCharSet;                     /* character set, 0 to 2 */
static u8 gs_nameCharCase;                    /* case of the character set, 0 or 1 */
static u8 gs_nameLength;                      /* characters entered of the name, 0 to 5 */

/*
================
GS_DrawTintedImage

Draws the image of file FILE_IMG_GS_TINTED tinted with the colour r, g, b, a: its pixels are three 4-bit intensity
textures behind the image's 16-colour palette, two 128x32 strips one above the other and a 32x64 strip on
their right, from (x - 8, y - 8).
================
*/
void GS_DrawTintedImage( s16 x, s16 y, u8 r, u8 g, u8 b, u8 a ) {
    draw_rdpMode = DRAW2D_FILL; /* neither cached mode: the next image or text sets its mode up again */
    if ( cache_files[FILE_IMG_GS_TINTED].refCount == 0 ) {
        Cache_GetFile( FILE_IMG_GS_TINTED, FILE_RAW );
    }
    gDPSetCycleType( game_gfx++, G_CYC_1CYCLE );
    gDPSetRenderMode( game_gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2 );
    gDPSetCombineLERP( game_gfx++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, TEXEL0, 0,
                       PRIMITIVE, 0 );
    gDPSetTextureLUT( game_gfx++, G_TT_NONE );
    gDPSetPrimColor( game_gfx++, 0, 0, r, g, b, a );

    gDPLoadTextureBlock_4b( game_gfx++, ( (fileImage_t *)cache_files[FILE_IMG_GS_TINTED].data )->data + CI4_PALETTE_SIZE,
                            G_IM_FMT_I, 128, 32, 0, G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                            G_TX_NOLOD );
    gSPTextureRectangle( game_gfx++, ( x - 8 ) << 2, ( y - 8 ) << 2, ( x + 120 ) << 2, ( y + 24 ) << 2,
                         G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10 );

    gDPLoadTextureBlock_4b( game_gfx++,
                            ( (fileImage_t *)cache_files[FILE_IMG_GS_TINTED].data )->data + CI4_PALETTE_SIZE + 128 * 32 / 2,
                            G_IM_FMT_I, 128, 32, 0, G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                            G_TX_NOLOD );
    gSPTextureRectangle( game_gfx++, ( x - 8 ) << 2, ( y + 24 ) << 2, ( x + 120 ) << 2, ( y + 56 ) << 2,
                         G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10 );

    gDPLoadTextureBlock_4b( game_gfx++,
                            ( (fileImage_t *)cache_files[FILE_IMG_GS_TINTED].data )->data + CI4_PALETTE_SIZE + 128 * 32,
                            G_IM_FMT_I, 32, 64, 0, G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                            G_TX_NOLOD );
    gSPTextureRectangle( game_gfx++, ( x + 120 ) << 2, ( y - 8 ) << 2, ( x + 152 ) << 2, ( y + 56 ) << 2,
                         G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10 );

    gDPPipeSync( game_gfx++ );
    gDPSetTextureLUT( game_gfx++, G_TT_RGBA16 );
}

/*
================
GS_NameEntry

One frame of the name entry of player gs_namePlayer: shows the grid of the character set and case, writes
the character under the cursor after the name, and moves the cursor. The C buttons change the case, B erases
a character (or backs out), A and Z take the character, or, on the row below the grid, the end.
Declared s32 but returns nothing (the caller ignores it): the original's return register is live at the
exit, which keeps the delay slots of the branches to it empty.
================
*/
s32 GS_NameEntry( void ) {
    s32 player;

    player = ( ( game_players[gs_namePlayer] >> 4 ) & 7 ) - 1;

    if ( gs_nameCursorY == -1 && gs_nameCursorX >= 4 && gs_nameCursorX <= 6 ) {
        gs_nameCharSet = gs_nameCursorX - 4;
    }
    Menu_SetItem( gs_nameEntryMenu, 0x17, FILE_MDL_GS_NAME_ENTRY, 0x30, 0x30, 0xFF );
    switch ( gs_nameCharSet ) {
    case 0:
        if ( gs_nameCharCase == 0 ) {
            Menu_SetItem( gs_nameEntryMenu, 0x18, FILE_IMG_GS_NAME_ENTRY_0, 0x40, 0x58, 0xFF );
        } else {
            Menu_SetItem( gs_nameEntryMenu, 0x18, FILE_IMG_GS_NAME_ENTRY_1, 0x40, 0x58, 0xFF );
        }
        break;
    case 1:
        if ( gs_nameCharCase == 0 ) {
            Menu_SetItem( gs_nameEntryMenu, 0x18, FILE_IMG_GS_NAME_ENTRY_2, 0x40, 0x58, 0xFF );
        } else {
            Menu_SetItem( gs_nameEntryMenu, 0x18, FILE_IMG_GS_NAME_ENTRY_3, 0x40, 0x58, 0xFF );
        }
        break;
    case 2:
        if ( gs_nameCharCase == 0 ) {
            Menu_SetItem( gs_nameEntryMenu, 0x18, FILE_IMG_GS_NAME_ENTRY_4, 0x40, 0x58, 0xFF );
        } else {
            Menu_SetItem( gs_nameEntryMenu, 0x18, FILE_IMG_GS_NAME_ENTRY_5, 0x40, 0x58, 0xFF );
        }
        break;
    }

    if ( gs_nameCursorY == -1 ) {
        save_data.records[player].name[gs_nameLength] = 0xFFFF;
        if ( gs_nameCursorX == 7 ) {
            Menu_SetItem( gs_nameEntryMenu, 0x19, FILE_IMG_GS_NAME_ENTRY_6, 0xC0, 0x40, game_pulseAlpha );
        } else {
            Menu_SetItem( gs_nameEntryMenu, 0x19, FILE_IMG_GS_NAME_ENTRY_7, gs_nameCursorX * 16 + 0x3E, 0x3E, game_pulseAlpha );
        }
    } else {
        if ( gs_nameLength < 5 ) {
            save_data.records[player].name[gs_nameLength] =
                gs_nameEntryChars[gs_nameCursorY * 12 +
                                  ( ( gs_nameCharSet * 2 + gs_nameCharCase ) * 60 + gs_nameCursorX )];
            save_data.records[player].name[gs_nameLength + 1] = 0xFFFF;
        }
        Menu_SetItem( gs_nameEntryMenu, 0x19, FILE_IMG_GS_NAME_ENTRY_7, gs_nameCursorX * 16 + 0x3E, gs_nameCursorY * 16 + 0x56,
                       game_pulseAlpha );
    }

    if ( cont_allDpadRepeat & U_JPAD ) {
        Sound_PlaySe( 0, 0 );
        gs_nameCursorY--;
        if ( gs_nameCursorY == -1 ) {
            gs_gridExitColumn = gs_nameCursorX;
#if VERSION_JP
            /* JP's row below the grid: the column above, kept within its four places (4 to 7) */
            if ( gs_nameCursorX < 5 ) {
                gs_nameCursorX = 4;
            } else if ( gs_nameCursorX >= 7 ) {
                gs_nameCursorX = 7;
            }
#else
            gs_nameCursorX = 7;
#endif
        }
        if ( gs_nameCursorY == -2 ) {
            gs_nameCursorY = 4;
            gs_nameCursorX = gs_gridExitColumn;
        }
    }
    if ( cont_allDpadRepeat & D_JPAD ) {
        Sound_PlaySe( 0, 0 );
        gs_nameCursorY++;
        if ( gs_nameCursorY == 0 ) {
            gs_nameCursorX = gs_gridExitColumn;
        }
        if ( gs_nameCursorY == 5 ) {
            gs_nameCursorY = 0;
        }
    }
    if ( cont_allDpadRepeat & L_JPAD ) {
        if ( gs_nameCursorY == -1 ) {
#if VERSION_JP
            if ( gs_nameCursorX >= 5 ) {
                gs_nameCursorX--;
                Sound_PlaySe( 0, 0 );
            }
#endif
        } else {
            Sound_PlaySe( 0, 0 );
            gs_nameCursorX--;
            if ( gs_nameCursorX == -1 ) {
                gs_nameCursorX = 11;
            }
        }
    }
    if ( cont_allDpadRepeat & R_JPAD ) {
        if ( gs_nameCursorY == -1 ) {
            if ( gs_nameCursorX < 7 ) {
                gs_nameCursorX++;
                Sound_PlaySe( 0, 0 );
            }
        } else {
            Sound_PlaySe( 0, 0 );
            gs_nameCursorX++;
            if ( gs_nameCursorX == 12 ) {
                gs_nameCursorX = 0;
            }
        }
    }

    if ( ( cont_allPressed & R_CBUTTONS ) && gs_nameCharCase == 0 ) {
        Sound_PlaySe( 0, 0 );
        gs_nameCharCase = 1;
    }
    if ( ( cont_allPressed & L_CBUTTONS ) && gs_nameCharCase == 1 ) {
        Sound_PlaySe( 0, 0 );
        gs_nameCharCase = 0;
    }
    if ( cont_allPressed & B_BUTTON ) {
        Sound_PlaySe( 2, 0 );
        if ( gs_nameLength != 0 ) {
            gs_nameLength--;
        } else {
            gs_nameEntryStep = 2;
            save_data.records[player].name[0] = 0xFFFF;
        }
    }
    if ( cont_allPressed & ( A_BUTTON | Z_TRIG ) ) {
        if ( gs_nameCursorY == -1 ) {
            if ( gs_nameCursorX == 7 ) {
                if ( gs_nameLength == 0 ) {
                    save_data.records[player].name[0] = 0x57;
                    save_data.records[player].name[1] = 0xFFFF;
                }
                Sound_PlaySe( 6, 0 );
                if ( gs_namePlayer < game_numPlayers - 1 ) {
                    gs_namePlayer++;
                    gs_nameEntryStep = 1;
                } else {
                    gs_nameEntryStep = 5;
                }
            }
        } else {
            Sound_PlaySe( 5, 0 );
            gs_nameLength++;
            if ( gs_nameLength >= 5 ) {
                gs_nameLength = 5;
                gs_nameCursorY = -1;
                gs_nameCursorX = 7;
            }
        }
    }
}

/*
================
GS_PlayerSetup

One frame of the player setup: the number of players (or teams), each player's team and handicap, the
name entry of a new team, and the prompts to clear a team's record and to insert a controller. Returns 1
once the setup is taken, 2 once it is backed out of, else 0.
================
*/
s32 GS_PlayerSetup( void ) {
    u8 minPlayers;
    u8 maxPlayers;
    u8 kind;
    s32 i;
    s32 j;
    s16 team;
    s16 human;

    cont_pollStatus = 1;
    Cont_FindStandard();
    Menu_SetItem( gs_setupMenu, 1, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_setupMenu, 2, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_setupMenu, 3, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_setupMenu, 4, MENU_NONE, MENU_NONE, MENU_NONE, 0 );

    if ( ( game_mode & 0xF ) == 0 ) {
        switch ( ( game_mode >> 4 ) & 3 ) {
        case 0:
            switch ( game_mode >> 6 ) {
            case 0:
                minPlayers = 1;
                maxPlayers = 4;
                kind = 0;
                switch ( game_numPlayers ) {
                case 1:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x94, MENU_NONE, 0xFF );
                    break;
                case 2:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x80, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0xA8, MENU_NONE, 0xFF );
                    break;
                case 3:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x68, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0x94, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 3, FILE_IMG_GS_PLAYER_SETUP_0, 0xC0, MENU_NONE, 0xFF );
                    break;
                case 4:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x58, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0x80, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 3, FILE_IMG_GS_PLAYER_SETUP_0, 0xA8, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 4, FILE_IMG_GS_PLAYER_SETUP_0, 0xD0, MENU_NONE, 0xFF );
                    break;
                }
                break;
            case 2:
                minPlayers = 2;
                maxPlayers = 4;
                kind = 1;
                switch ( game_numPlayers ) {
                case 2:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_1, 0x8C, MENU_NONE, 0xFF );
                    break;
                case 4:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_1, 0x73, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_1, 0xA5, MENU_NONE, 0xFF );
                    break;
                }
                break;
            case 1:
                minPlayers = 2;
                maxPlayers = 4;
                kind = 1;
                switch ( game_numPlayers ) {
                case 2:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_2, 0x8C, MENU_NONE, 0xFF );
                    break;
                case 4:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_2, 0x73, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_2, 0xA5, MENU_NONE, 0xFF );
                    break;
                }
                break;
            }
            break;
        case 1:
            switch ( game_mode >> 6 ) {
            case 0:
                minPlayers = 1;
                maxPlayers = 4;
                kind = 0;
                switch ( game_numPlayers ) {
                case 1:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x94, MENU_NONE, 0xFF );
                    break;
                case 2:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x80, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0xA8, MENU_NONE, 0xFF );
                    break;
                case 3:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x68, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0x94, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 3, FILE_IMG_GS_PLAYER_SETUP_0, 0xC0, MENU_NONE, 0xFF );
                    break;
                case 4:
                    Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x58, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0x80, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 3, FILE_IMG_GS_PLAYER_SETUP_0, 0xA8, MENU_NONE, 0xFF );
                    Menu_SetItem( gs_setupMenu, 4, FILE_IMG_GS_PLAYER_SETUP_0, 0xD0, MENU_NONE, 0xFF );
                    break;
                }
                break;
            case 1:
                minPlayers = 1;
                maxPlayers = 2;
                kind = 4;
                Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x80, MENU_NONE, 0xFF );
                Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0xA8, MENU_NONE, 0xFF );
                break;
            }
            break;
        case 2:
            minPlayers = 1;
            maxPlayers = 4;
            kind = 2;
            switch ( game_numPlayers ) {
            case 1:
                Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x94, MENU_NONE, 0xFF );
                break;
            case 2:
                Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x80, MENU_NONE, 0xFF );
                Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0xA8, MENU_NONE, 0xFF );
                break;
            case 3:
                Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x68, MENU_NONE, 0xFF );
                Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0x94, MENU_NONE, 0xFF );
                Menu_SetItem( gs_setupMenu, 3, FILE_IMG_GS_PLAYER_SETUP_0, 0xC0, MENU_NONE, 0xFF );
                break;
            case 4:
                Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x58, MENU_NONE, 0xFF );
                Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0x80, MENU_NONE, 0xFF );
                Menu_SetItem( gs_setupMenu, 3, FILE_IMG_GS_PLAYER_SETUP_0, 0xA8, MENU_NONE, 0xFF );
                Menu_SetItem( gs_setupMenu, 4, FILE_IMG_GS_PLAYER_SETUP_0, 0xD0, MENU_NONE, 0xFF );
                break;
            }
            break;
        }
    } else if ( ( game_mode & 0xF ) == 3 ) {
        minPlayers = 2;
        maxPlayers = 2;
        kind = 4;
        game_lastTeam = 1;
        Menu_SetItem( gs_setupMenu, 1, FILE_IMG_GS_PLAYER_SETUP_0, 0x80, MENU_NONE, 0xFF );
        Menu_SetItem( gs_setupMenu, 2, FILE_IMG_GS_PLAYER_SETUP_0, 0xA8, MENU_NONE, 0xFF );
    } else {
        assert( FALSE );
    }

    gs_setupFrames++;
    Draw_ClearScreen( 0xE0, 0xE0, 0xE0 );
    Draw_Image( FILE_IMG_CA_CACHE_FRAME, 0, 0 );
    Menu_SetItem( gs_nameEntryMenu, 0x17, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_nameEntryMenu, 0x18, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_nameEntryMenu, 0x19, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_nameEntryMenu, 0x1A, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_nameEntryMenu, 0x1B, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_nameEntryMenu, 0x1C, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_setupMenu, 0, FILE_IMG_GS_SETUP_MENU_2, MENU_NONE, MENU_NONE, MENU_NONE );
    Menu_SetItem( gs_setupMenu, 5, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
    Menu_SetItem( gs_setupMenu, 9, FILE_IMG_GS_SETUP_MENU_8, MENU_NONE, MENU_NONE, 0xFF );
    Menu_SetItem( gs_setupMenu, 0xD, FILE_IMG_GS_PLAYER_SETUP_3, MENU_NONE, MENU_NONE, 0xFF );
    Menu_SetItem( gs_setupMenu, 6, MENU_NONE, MENU_NONE, MENU_NONE, 0x6F );
    Menu_SetItem( gs_setupMenu, 0xA, FILE_IMG_GS_SETUP_MENU_8, MENU_NONE, MENU_NONE, 0x6F );
    Menu_SetItem( gs_setupMenu, 0xE, FILE_IMG_GS_PLAYER_SETUP_3, MENU_NONE, MENU_NONE, 0x6F );
    Menu_SetItem( gs_setupMenu, 7, MENU_NONE, MENU_NONE, MENU_NONE, 0x6F );
    Menu_SetItem( gs_setupMenu, 0xB, FILE_IMG_GS_SETUP_MENU_8, MENU_NONE, MENU_NONE, 0x6F );
    Menu_SetItem( gs_setupMenu, 0xF, FILE_IMG_GS_PLAYER_SETUP_3, MENU_NONE, MENU_NONE, 0x6F );
    Menu_SetItem( gs_setupMenu, 8, MENU_NONE, MENU_NONE, MENU_NONE, 0x6F );
    Menu_SetItem( gs_setupMenu, 0xC, FILE_IMG_GS_SETUP_MENU_8, MENU_NONE, MENU_NONE, 0x6F );
    Menu_SetItem( gs_setupMenu, 0x10, FILE_IMG_GS_PLAYER_SETUP_3, MENU_NONE, MENU_NONE, 0x6F );

    if ( gs_setupState == CHOICE_RUN ) {
        switch ( gs_nameEntryStep ) {
        case 0:
            switch ( kind ) {
            case 0:
            case 2:
                GS_DrawTintedImage( 0x16, 0x31, 0xFF, 0xFF, 0xFF, game_pulseAlpha );
                if ( ( cont_allDpadRepeat & L_JPAD ) && game_numPlayers >= 2 ) {
                    Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                    game_numPlayers--;
                    if ( game_lastTeam == 1 && game_numPlayers == 1 ) {
                        game_lastTeam = 0;
                    }
                }
                if ( ( cont_allDpadRepeat & R_JPAD ) && game_numPlayers < 4 ) {
                    s32 addedTeam;

                    Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                    /* the added player keeps his team unless another player already has it */
                    addedTeam = ( game_players[game_numPlayers] >> 4 ) & 7;
                    for ( i = 0; i < game_numPlayers; i++ ) {
                        // RULE-EXCEPTION: R30, j holds each player's team here: a local of its own takes v0, retail
                        // keeps it in j's register
                        j = ( game_players[i] >> 4 ) & 7;
                        if ( j == 0 ) {
                            continue;
                        }
                        if ( j == addedTeam ) {
                            break;
                        }
                    }
                    if ( i != game_numPlayers ) {
                        game_players[game_numPlayers] &= 0x8F;
                    }
                    game_numPlayers++;
                }
                break;
            case 1:
                GS_DrawTintedImage( 0x16, 0x31, 0xFF, 0xFF, 0xFF, game_pulseAlpha );
                if ( ( cont_allDpadRepeat & L_JPAD ) && game_numPlayers == 4 ) {
                    Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                    game_numPlayers = 2;
                    game_lastTeam = 0;
                }
                if ( ( cont_allDpadRepeat & R_JPAD ) && game_numPlayers == 2 ) {
                    Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                    game_numPlayers = 4;
                }
                break;
            case 3:
            case 4:
                minPlayers = 2;
                maxPlayers = 2;
                game_numPlayers = 2;
                gs_nameEntryStep = 1;
                gs_namePlayer = 0;
                break;
            }
            if ( cont_allPressed & ( A_BUTTON | Z_TRIG ) ) {
                Sound_PlaySe( SE_DECIDE, 0 );
                gs_nameEntryStep = 1;
                gs_namePlayer = 0;
            }
            if ( cont_allPressed & B_BUTTON ) {
                Sound_PlaySe( 2, 0 );
                gs_setupState = CHOICE_BACK;
            }
            if ( minPlayers < game_numPlayers ) {
                Menu_SetItem( gs_nameEntryMenu, 0x17, FILE_IMG_GS_PLAYER_SETUP_4, 0xE, 0x4A, game_pulseAlpha );
            }
            if ( game_numPlayers < maxPlayers ) {
                Menu_SetItem( gs_nameEntryMenu, 0x18, FILE_IMG_GS_PLAYER_SETUP_5, 0x36, 0x4A, game_pulseAlpha );
            }
            break;

        case 1:
            if ( kind == 2 || kind == 3 || gs_namePlayer == 0 ) {
                gs_nameEntryStep = 2;
                break;
            }
            Draw_RoundedBox( gs_namePlayer * 62 + 0x2F, 0x78, 0x28, 2, 0xE0, 0xE0, 0xE0, game_pulseAlpha );
            if ( game_players[gs_namePlayer] & 0x80 ) {
                Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_4, gs_namePlayer * 62 + 0x1F, 0x71, game_pulseAlpha, 1.0f, 1.0f );
            } else {
                Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_5, gs_namePlayer * 62 + 0x57, 0x71, game_pulseAlpha, 1.0f, 1.0f );
            }
            if ( ( cont_allDpadRepeat & L_JPAD ) && ( game_players[gs_namePlayer] & 0x80 ) ) {
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                game_players[gs_namePlayer] &= 0x7F;
            }
            if ( ( cont_allDpadRepeat & R_JPAD ) && !( game_players[gs_namePlayer] & 0x80 ) ) {
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                game_players[gs_namePlayer] = 0x80;
                score_plateNumbers[gs_namePlayer] = 0;
            }
            if ( cont_allPressed & ( A_BUTTON | Z_TRIG ) ) {
                Sound_PlaySe( SE_DECIDE, 0 );
                gs_nameEntryStep = 2;
            } else if ( cont_allPressed & B_BUTTON ) {
                Sound_PlaySe( 2, 0 );
                if ( gs_namePlayer != 0 ) {
                    gs_namePlayer--;
                    if ( !( game_players[gs_namePlayer] & 0x80 ) ) {
                        gs_nameEntryStep = 2;
                    }
                } else {
                    gs_nameEntryStep = 0;
                }
            }
            break;

        case 2:
            if ( game_players[gs_namePlayer] & 0x80 ) {
                if ( gs_namePlayer < game_numPlayers - 1 ) {
                    gs_namePlayer++;
                    gs_nameEntryStep = 1;
                } else {
                    gs_nameEntryStep = 5;
                }
                break;
            }
            if ( cont_allDpadRepeat & L_JPAD ) {
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                i = ( game_players[gs_namePlayer] >> 4 ) & 7;
                do {
                    i--;
                    if ( i == -1 ) {
                        i = 4;
                    }
                    if ( i == 0 ) {
                        break;
                    }
                    for ( j = 0; j < game_numPlayers; j++ ) {
                        if ( i == ( ( game_players[j] >> 4 ) & 7 ) ) {
                            break;
                        }
                    }
                } while ( j != game_numPlayers );
                game_players[gs_namePlayer] = ( game_players[gs_namePlayer] & 0x8F ) | ( i << 4 );
            }
            if ( cont_allDpadRepeat & R_JPAD ) {
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                i = ( game_players[gs_namePlayer] >> 4 ) & 7;
                do {
                    i++;
                    if ( i == 5 ) {
                        i = 0;
                    }
                    if ( i == 0 ) {
                        break;
                    }
                    for ( j = 0; j < game_numPlayers; j++ ) {
                        if ( i == ( ( game_players[j] >> 4 ) & 7 ) ) {
                            break;
                        }
                    }
                } while ( j != game_numPlayers );
                game_players[gs_namePlayer] = ( game_players[gs_namePlayer] & 0x8F ) | ( i << 4 );
            }
            if ( cont_allPressed & ( A_BUTTON | Z_TRIG ) ) {
                Sound_PlaySe( SE_DECIDE, 0 );
                i = ( game_players[gs_namePlayer] >> 4 ) & 7;
                if ( i == 0 ) {
                    if ( gs_namePlayer < game_numPlayers - 1 ) {
                        gs_namePlayer++;
                        gs_nameEntryStep = 1;
                    } else {
                        gs_nameEntryStep = 5;
                    }
                } else if ( save_data.records[i - 1].name[0] == 0xFFFF ) {
#if VERSION_JP
                    /* JP's entry opens on the row below the grid, on the first set */
                    gs_nameCursorX = 4;
                    gs_nameCursorY = -1;
                    gs_nameCharSet = 0;
#else
                    gs_nameCharSet = 2;
                    gs_nameCursorX = 0;
                    gs_nameCursorY = 0;
#endif
                    gs_nameCharCase = 0;
                    gs_nameLength = 0;
                    gs_nameEntryStep = 4;
                } else {
                    gs_nameEntryStep = 3;
                    gs_teamPromptChoice = 0;
                }
            } else if ( cont_allPressed & B_BUTTON ) {
                Sound_PlaySe( 2, 0 );
                if ( gs_namePlayer == 0 ) {
                    gs_nameEntryStep = 0;
                    if ( kind == 3 || kind == 4 ) {
                        gs_setupState = CHOICE_BACK;
                    }
                } else if ( kind < 2 ) {
                    gs_nameEntryStep = 1;
                } else {
                    gs_namePlayer--;
                    if ( !( game_players[gs_namePlayer] & 0x80 ) ) {
                        gs_nameEntryStep = 2;
                    }
                }
            } else {
                Draw_RoundedBox( gs_namePlayer * 62 + 0x2B, 0x81, 0x30, 0x28, 0xE0, 0xE0, 0xE0, game_pulseAlpha );
                Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_4, gs_namePlayer * 62 + 0x1B, 0x95, game_pulseAlpha, 1.0f, 1.0f );
                Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_5, gs_namePlayer * 62 + 0x5B, 0x95, game_pulseAlpha, 1.0f, 1.0f );
                switch ( ( game_players[gs_namePlayer] >> 4 ) & 7 ) {
                case 1:
                    Menu_SetItem( gs_nameEntryMenu, 0x17, FILE_IMG_GS_PLAYER_SETUP_6, gs_namePlayer * 62 + 0x3F, 0x97, 0xFF );
                    break;
                case 2:
                    Menu_SetItem( gs_nameEntryMenu, 0x17, FILE_IMG_GS_PLAYER_SETUP_7, gs_namePlayer * 62 + 0x3F, 0x97, 0xFF );
                    break;
                case 3:
                    Menu_SetItem( gs_nameEntryMenu, 0x17, FILE_IMG_GS_PLAYER_SETUP_8, gs_namePlayer * 62 + 0x3F, 0x97, 0xFF );
                    break;
                case 4:
                    Menu_SetItem( gs_nameEntryMenu, 0x17, FILE_IMG_GS_PLAYER_SETUP_9, gs_namePlayer * 62 + 0x3F, 0x97, 0xFF );
                    break;
                }
            }
            break;

        case 3:
            if ( ( cont_allDpadRepeat & U_JPAD ) && gs_teamPromptChoice == 1 ) {
                gs_teamPromptChoice = 0;
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
            }
            if ( ( cont_allDpadRepeat & D_JPAD ) && gs_teamPromptChoice == 0 ) {
                gs_teamPromptChoice = 1;
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
            }
            Menu_SetItem( gs_nameEntryMenu, 0x17, FILE_IMG_GS_PLAYER_SETUP_10, gs_namePlayer * 62 + 0x2B, 0x81, 0xFF );
            Menu_SetItem( gs_nameEntryMenu, 0x18, 0x8FE, gs_namePlayer * 62 + 0x2B, gs_teamPromptChoice * 16 + 0x81,
                           game_pulseAlpha );
            if ( cont_allPressed & ( A_BUTTON | Z_TRIG ) ) {
                Sound_PlaySe( SE_DECIDE, 0 );
                if ( gs_teamPromptChoice == 0 ) {
                    if ( gs_namePlayer < game_numPlayers - 1 ) {
                        gs_namePlayer++;
                        gs_nameEntryStep = 1;
                    } else {
                        gs_nameEntryStep = 5;
                    }
                } else {
#if VERSION_JP
                    /* JP clears the team's record at once; US asks first (step 9) */
                    i = ( ( game_players[gs_namePlayer] >> 4 ) & 7 ) - 1;
                    memset( &save_data.records[i], 0, sizeof( save_data.records[i] ) );
                    save_data.records[i].low = 300;
                    memset( save_data.records[i].name, 0xFF, sizeof( save_data.records[i].name ) );
                    memset( &game_sessionRecords[i], 0, sizeof( game_sessionRecords[i] ) );
                    game_sessionRecords[i].low = 300;
                    memset( game_sessionRecords[i].name, 0xFF, sizeof( game_sessionRecords[i].name ) );
                    gs_nameEntryStep = 2;
#else
                    gs_nameEntryStep = 9;
#endif
                }
            }
            if ( cont_allPressed & B_BUTTON ) {
                Sound_PlaySe( 2, 0 );
                gs_nameEntryStep = 2;
            }
            break;

#if !VERSION_JP
        case 9:
            save_choiceWidth[0] = save_choiceWidth[1] = 0x24;
            save_choiceHeight[0] = save_choiceHeight[1] = 0x10;
            save_choiceX[0] = 0x24;
            save_choiceY[0] = 0x1E;
            save_choiceX[1] = 0x4E;
            save_choiceY[1] = 0x1E;
            if ( gs_clearRecordAnswer != 0 ) {
                gs_clearRecordAnswer = 0;
                if ( save_promptChoice == 0 ) {
                    i = ( ( game_players[gs_namePlayer] >> 4 ) & 7 ) - 1;
                    memset( &save_data.records[i], 0, sizeof( save_data.records[i] ) );
                    save_data.records[i].low = 300;
                    memset( save_data.records[i].name, 0xFF, sizeof( save_data.records[i].name ) );
                    memset( &game_sessionRecords[i], 0, sizeof( game_sessionRecords[i] ) );
                    game_sessionRecords[i].low = 300;
                    memset( game_sessionRecords[i].name, 0xFF, sizeof( game_sessionRecords[i].name ) );
                    gs_nameEntryStep = 2;
                } else {
                    gs_nameEntryStep = 3;
                }
            }
            break;
#endif

        case 4:
            GS_NameEntry();
            break;

        case 5:
            if ( game_lastTeam == 0 ) {
                Draw_RoundedBox( 0x3A, 0xBC, 0x64, 0x10, 0xFF, 0xFF, 0xFF, game_pulseAlpha );
                if ( minPlayers < game_numPlayers ) {
                    Menu_SetItem( gs_nameEntryMenu, 0x17, FILE_IMG_GS_PLAYER_SETUP_5, 0x9C, 0xBC, game_pulseAlpha );
                }
            } else {
                Draw_RoundedBox( 0xA4, 0xBC, 0x64, 0x10, 0xFF, 0xFF, 0xFF, game_pulseAlpha );
                if ( minPlayers < game_numPlayers ) {
                    Menu_SetItem( gs_nameEntryMenu, 0x17, FILE_IMG_GS_PLAYER_SETUP_4, 0x94, 0xBC, game_pulseAlpha );
                }
                switch ( game_numPlayers ) {
                case 2:
                    Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_11, 0x2C, 0x5A, 0x99, 1.0f, 1.0f );
                    Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_12, 0x6A, 0x5A, 0x99, 1.0f, 1.0f );
                    break;
                case 3:
                    Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_13, 0x2C, 0x5A, 0x99, 1.0f, 1.0f );
                    Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_12, 0xA8, 0x5A, 0x99, 1.0f, 1.0f );
                    break;
                case 4:
                    Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_13, 0x2C, 0x5A, 0x99, 1.0f, 1.0f );
                    Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_14, 0xA8, 0x5A, 0x99, 1.0f, 1.0f );
                    break;
                }
            }
            if ( ( cont_allDpadRepeat & L_JPAD ) && game_lastTeam == 1 && minPlayers < game_numPlayers ) {
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                game_lastTeam = 0;
            }
            if ( ( cont_allDpadRepeat & R_JPAD ) && game_lastTeam == 0 && minPlayers < game_numPlayers ) {
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                game_lastTeam = 1;
            }
            if ( cont_allPressed & ( A_BUTTON | Z_TRIG ) ) {
                if ( game_lastTeam == 1 ) {
                    human = FALSE;
                    if ( kind < 2 ) {
                        switch ( game_numPlayers ) {
                        case 2:
                            if ( ( game_players[1] >> 7 ) == 0 ) {
                                human = TRUE;
                            }
                            break;
                        case 3:
                            if ( ( game_players[2] >> 7 ) == 0 ) {
                                human = TRUE;
                            }
                            break;
                        case 4:
                            if ( ( game_players[2] >> 7 ) == 0 ) {
                                human = TRUE;
                            }
                            if ( ( game_players[3] >> 7 ) == 0 ) {
                                human = TRUE;
                            }
                            break;
                        }
                    } else {
                        human = TRUE;
                    }
                    if ( human == TRUE ) {
                        if ( kind == 4 ) {
                            if ( ( game_players[1] >> 7 ) == 0 && !( cont_standardMask & 2 ) ) {
                                Sound_PlaySe( 2, 0 );
                                gs_nameEntryStep = 7;
                                break;
                            }
                        } else if ( !( cont_standardMask & 2 ) ) {
                            Sound_PlaySe( 2, 0 );
                            gs_nameEntryStep = 6;
                            break;
                        }
                    }
                }
                Sound_PlaySe( SE_DECIDE, 0 );
                for ( i = 0; i < 4; i++ ) {
                    memcpy( game_sessionRecords[i].name, save_data.records[i].name,
                            sizeof( game_sessionRecords[i].name ) );
                }
                for ( i = 0; i < game_numPlayers; i++ ) {
                    team = ( game_players[i] >> 4 ) & 7;
                    if ( team != 0 ) {
                        memcpy( &game_playerNames[i], save_data.records[team - 1].name, sizeof( game_playerNames[i] ) );
                    } else {
                        memset( &game_playerNames[i], 0xFF, sizeof( game_playerNames[i] ) );
                    }
                }
                gs_setupState = CHOICE_TAKEN;
            }
            if ( cont_allPressed & B_BUTTON ) {
                Sound_PlaySe( 2, 0 );
                gs_nameEntryStep = 1;
                gs_namePlayer = 0;
            }
            break;
        }
    }

    if ( game_players[0] & 0x80 ) {
        Menu_SetItem( gs_setupMenu, 9, FILE_IMG_GS_PLAYER_SETUP_15, MENU_NONE, MENU_NONE, MENU_NONE );
    } else if ( game_players[0] & 0x70 ) {
        if ( save_data.records[( ( game_players[0] >> 4 ) & 7 ) - 1].name[0] == 0xFFFF ) {
            Menu_SetItem( gs_setupMenu, 0xD, FILE_IMG_GS_SETUP_MENU_9, MENU_NONE, MENU_NONE, MENU_NONE );
        } else {
            Menu_SetItem( gs_setupMenu, 0xD, FILE_IMG_GS_PLAYER_SETUP_16, MENU_NONE, MENU_NONE, MENU_NONE );
        }
    }
    if ( game_numPlayers >= 2 ) {
        Menu_SetItem( gs_setupMenu, 0, FILE_IMG_GS_PLAYER_SETUP_17, MENU_NONE, MENU_NONE, MENU_NONE );
        Menu_SetItem( gs_setupMenu, 6, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        Menu_SetItem( gs_setupMenu, 0xA, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        Menu_SetItem( gs_setupMenu, 0xE, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        if ( game_players[1] & 0x80 ) {
            Menu_SetItem( gs_setupMenu, 0xA, FILE_IMG_GS_PLAYER_SETUP_15, MENU_NONE, MENU_NONE, MENU_NONE );
        } else if ( game_players[1] & 0x70 ) {
            if ( save_data.records[( ( game_players[1] >> 4 ) & 7 ) - 1].name[0] == 0xFFFF ) {
                Menu_SetItem( gs_setupMenu, 0xE, FILE_IMG_GS_SETUP_MENU_9, MENU_NONE, MENU_NONE, 0xFF );
            } else {
                Menu_SetItem( gs_setupMenu, 0xE, FILE_IMG_GS_PLAYER_SETUP_16, MENU_NONE, MENU_NONE, 0xFF );
            }
        }
    }
    if ( game_numPlayers >= 3 ) {
        Menu_SetItem( gs_setupMenu, 0, FILE_IMG_GS_PLAYER_SETUP_18, MENU_NONE, MENU_NONE, MENU_NONE );
        Menu_SetItem( gs_setupMenu, 7, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        Menu_SetItem( gs_setupMenu, 0xB, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        Menu_SetItem( gs_setupMenu, 0xF, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        if ( game_players[2] & 0x80 ) {
            Menu_SetItem( gs_setupMenu, 0xB, FILE_IMG_GS_PLAYER_SETUP_15, MENU_NONE, MENU_NONE, MENU_NONE );
        } else if ( game_players[2] & 0x70 ) {
            if ( save_data.records[( ( game_players[2] >> 4 ) & 7 ) - 1].name[0] == 0xFFFF ) {
                Menu_SetItem( gs_setupMenu, 0xF, FILE_IMG_GS_SETUP_MENU_9, MENU_NONE, MENU_NONE, 0xFF );
            } else {
                Menu_SetItem( gs_setupMenu, 0xF, FILE_IMG_GS_PLAYER_SETUP_16, MENU_NONE, MENU_NONE, 0xFF );
            }
        }
    }
    if ( game_numPlayers >= 4 ) {
        Menu_SetItem( gs_setupMenu, 0, FILE_IMG_GS_PLAYER_SETUP_19, MENU_NONE, MENU_NONE, MENU_NONE );
        Menu_SetItem( gs_setupMenu, 8, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        Menu_SetItem( gs_setupMenu, 0xC, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        Menu_SetItem( gs_setupMenu, 0x10, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        if ( game_players[3] & 0x80 ) {
            Menu_SetItem( gs_setupMenu, 0xC, FILE_IMG_GS_PLAYER_SETUP_15, MENU_NONE, MENU_NONE, MENU_NONE );
        } else if ( game_players[3] & 0x70 ) {
            if ( save_data.records[( ( game_players[3] >> 4 ) & 7 ) - 1].name[0] == 0xFFFF ) {
                Menu_SetItem( gs_setupMenu, 0x10, FILE_IMG_GS_SETUP_MENU_9, MENU_NONE, MENU_NONE, 0xFF );
            } else {
                Menu_SetItem( gs_setupMenu, 0x10, FILE_IMG_GS_PLAYER_SETUP_16, MENU_NONE, MENU_NONE, 0xFF );
            }
        }
    }
    if ( game_lastTeam == 0 ) {
        Menu_SetItem( gs_setupMenu, 0x11, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
        Menu_SetItem( gs_setupMenu, 0x12, MENU_NONE, MENU_NONE, MENU_NONE, 0x6F );
    } else {
        Menu_SetItem( gs_setupMenu, 0x11, MENU_NONE, MENU_NONE, MENU_NONE, 0x6F );
        Menu_SetItem( gs_setupMenu, 0x12, MENU_NONE, MENU_NONE, MENU_NONE, 0xFF );
    }
    Menu_DrawItems( gs_setupMenu, gs_setupSlide );
    Txt_LoadGlyphSheet( &game_gfx );

    if ( gs_setupState == CHOICE_RUN ) {
        for ( i = 0; i < game_numPlayers; i++ ) {
            team = ( game_players[i] >> 4 ) & 7;
            if ( team != 0 && !( game_players[i] & 0x80 ) && save_data.records[team - 1].name[0] != 0xFFFF ) {
                Txt_DrawGlyphs( &game_gfx, i * 62 + 0x2F, 0x85, 8, save_data.records[team - 1].name );
            }
        }
        if ( game_mode == 0 ) {
            for ( i = 0; i < game_numPlayers; i++ ) {
                if ( score_plateNumbers[i] != 0 ) {
                    Draw_Image( FILE_IMG_GS_PLAYER_SETUP_20, i * 62 + 0x2B, 0x99 );
                    if ( score_plateNumbers[i] / 10 != 0 ) {
                        Draw_Image( gs_handicapDigits[score_plateNumbers[i] / 10], i * 62 + 0x3F, 0xA1 );
                    }
                    Draw_Image( gs_handicapDigits[score_plateNumbers[i] % 10], i * 62 + 0x47, 0xA1 );
                }
            }
        }
        if ( gs_nameEntryStep == 2 && game_mode == 0 && !( game_players[gs_namePlayer] & 0x80 ) ) {
            Draw_Image( FILE_IMG_GS_PLAYER_SETUP_20, gs_namePlayer * 62 + 0x2B, 0x99 );
            if ( score_plateNumbers[gs_namePlayer] / 10 != 0 ) {
                Draw_Image( gs_handicapDigits[score_plateNumbers[gs_namePlayer] / 10], gs_namePlayer * 62 + 0x3F,
                               0xA1 );
            }
            Draw_Image( gs_handicapDigits[score_plateNumbers[gs_namePlayer] % 10], gs_namePlayer * 62 + 0x47,
                           0xA1 );
            Draw_Image( FILE_IMG_GS_PLAYER_SETUP_21, gs_namePlayer * 62 + 0x51, 0xA1 );
            Draw_Image( FILE_IMG_GS_PLAYER_SETUP_22, gs_namePlayer * 62 + 0x2F, 0xA1 );
            if ( ( cont_allPressed & R_CBUTTONS ) || ( ( cont_allHeld & R_CBUTTONS ) && gs_cHeldFrames >= 9 ) ) {
                gs_cHeldFrames = 0;
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                Draw_Image( FILE_IMG_GS_PLAYER_SETUP_23, gs_namePlayer * 62 + 0x51, 0xA1 );
                score_plateNumbers[gs_namePlayer] += 5;
                if ( score_plateNumbers[gs_namePlayer] >= 0x60 ) {
                    score_plateNumbers[gs_namePlayer] = 0;
                }
            }
            if ( ( cont_allPressed & L_CBUTTONS ) || ( ( cont_allHeld & L_CBUTTONS ) && gs_cHeldFrames >= 9 ) ) {
                gs_cHeldFrames = 0;
                Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
                Draw_Image( FILE_IMG_GS_PLAYER_SETUP_24, gs_namePlayer * 62 + 0x2F, 0xA1 );
                score_plateNumbers[gs_namePlayer] -= 5;
                if ( score_plateNumbers[gs_namePlayer] < 0 ) {
                    score_plateNumbers[gs_namePlayer] = 0x5F;
                }
            }
            if ( cont_allHeld & ( R_CBUTTONS | L_CBUTTONS ) ) {
                gs_cHeldFrames++;
            } else {
                gs_cHeldFrames = 0;
            }
        }
    }

#if VERSION_JP
    if ( gs_nameEntryStep == 4 || gs_nameEntryStep == 6 || gs_nameEntryStep == 7 ) {
        Draw_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 0x80 );
    }
#else
    if ( gs_nameEntryStep == 4 || gs_nameEntryStep == 6 || gs_nameEntryStep == 7 || gs_nameEntryStep == 9 ) {
        Draw_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 0x80 );
        if ( gs_nameEntryStep == 9 ) {
            gs_clearRecordAnswer = Save_ShowPrompt( 0x94B, PROMPT_CHOICE2_H );
        }
    }
#endif
    Menu_SetItem( gs_setupMenu, 0x15, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    Menu_SetItem( gs_setupMenu, 0x16, MENU_NONE, MENU_NONE, MENU_NONE, 0 );
    for ( i = 0; i < 2; i++ ) {
        if ( ( ( cont_status[i].status ^ gs_rumbleStatus[i] ) & 3 ) & cont_status[i].status ) {
            if ( !cont_rumble[i] ) {
                cont_rumble[i] = 8;
            }
        }
    }
    if ( save_data.rumble && gs_setupState == CHOICE_RUN && ( cont_hasRumble[0] || cont_hasRumble[1] ) ) {
        if ( cont_hasRumble[0] ) {
            Menu_SetItem( gs_setupMenu, 0x15, MENU_NONE, MENU_NONE, MENU_NONE, 0xA0 );
        }
        if ( cont_hasRumble[1] ) {
            Menu_SetItem( gs_setupMenu, 0x16, MENU_NONE, MENU_NONE, MENU_NONE, 0xA0 );
        }
        Menu_SetItem( gs_setupMenu, 0x14, gs_rumbleBlink[gs_setupFrames % 4], MENU_NONE, MENU_NONE,
                       MENU_NONE );
    }
    Menu_DrawItems( gs_nameEntryMenu, gs_setupSlide );

    if ( gs_nameEntryStep == 4 ) {
        Txt_LoadGlyphSheet( &game_gfx );
        Txt_DrawGlyphs( &game_gfx, 0x40, 0x40, 0xA,
                       save_data.records[( ( game_players[gs_namePlayer] >> 4 ) & 7 ) - 1].name );
        if ( gs_nameLength < 5 ) {
            Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_25, gs_nameLength * 10 + 0x40, 0x40, game_pulseAlpha, 1.0f, 1.0f );
            if ( gs_nameLength + 1 < 5 ) {
                Draw_ImageScaled( FILE_IMG_GS_PLAYER_SETUP_25, ( gs_nameLength + 1 ) * 10 + 0x40, 0x40, game_pulseAlpha, 1.0f, 1.0f );
            }
        }
    }
    switch ( gs_nameEntryStep ) {
    case 6:
        if ( Save_ShowPrompt( FILE_MDL_GS_PLAYER_SETUP_0, PROMPT_ANY_BUTTON ) ) {
            gs_nameEntryStep = 5;
        }
        break;
    case 7:
        if ( Save_ShowPrompt( FILE_MDL_GS_PLAYER_SETUP_1, PROMPT_ANY_BUTTON ) ) {
            gs_nameEntryStep = 5;
        }
        break;
    }

    switch ( gs_setupState ) {
    case CHOICE_IN:
        gs_setupMenu[5].slide = SLIDE_LEFT;
        gs_setupSlide -= 2;
        if ( gs_setupSlide == 0 ) {
            gs_setupState = CHOICE_RUN;
            Game_StartPulse();
            gs_rumbleStatus[1] = 0;
            gs_rumbleStatus[0] = 0;
        }
        break;
    case CHOICE_TAKEN:
    case CHOICE_BACK:
        gs_setupMenu[5].slide = SLIDE_RIGHT;
        gs_setupSlide += 2;
        if ( gs_setupSlide == 30 ) {
            cont_pollStatus = 0;
            if ( gs_setupState == CHOICE_TAKEN ) {
                gs_setupState = CHOICE_IN;
                return 1;
            }
            for ( i = 0; i < 4; i++ ) {
                game_players[i] = 0;
                score_plateNumbers[i] = 0;
            }
            game_stage = 0;
            gs_setupState = CHOICE_IN;
            return 2;
        }
        break;
    }
    return 0;
}
