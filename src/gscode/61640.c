/* 61640.c -- game-select overlay: the character menu */

#include "common.h"
#include "libultra.h"
#include "gscode/gscode.h"
#include "files.h"

/* ===== Data ===== */

/* the character menu: [0-7] the characters, [9] the cursor, [10] the name */
static menuItem_t gs_menuItems[17] = {
    { -1, FILE_IMG_GS_MODE_MENU_0, 0, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 64, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 128, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 192, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MODE_MENU_0, 256, 8, 0xFF, SLIDE_NONE },
    { -1, FILE_IMG_GS_MENU_ITEMS_0, 40, 12, 0xFF, SLIDE_LEFT },
    { 10, FILE_IMG_GS_MENU_NAMES_0, 216, 48, 0xFF, SLIDE_RIGHT },
    { 0, FILE_IMG_GS_TEAM_ITEMS_10, 32, 188, 0xFF, SLIDE_BOTTOM },
    { 1, FILE_IMG_GS_TEAM_ITEMS_11, 64, 188, 0xFF, SLIDE_BOTTOM },
    { 2, FILE_IMG_GS_TEAM_ITEMS_12, 96, 188, 0xFF, SLIDE_BOTTOM },
    { 3, FILE_IMG_GS_TEAM_ITEMS_13, 128, 188, 0xFF, SLIDE_BOTTOM },
    { 4, FILE_IMG_GS_TEAM_ITEMS_14, 160, 188, 0xFF, SLIDE_BOTTOM },
    { 5, FILE_IMG_GS_TEAM_ITEMS_15, 192, 188, 0xFF, SLIDE_BOTTOM },
    { 6, FILE_IMG_GS_TEAM_ITEMS_16, 224, 188, 0xFF, SLIDE_BOTTOM },
    { 7, FILE_IMG_GS_TEAM_ITEMS_17, 256, 188, 0xFF, SLIDE_BOTTOM },
    { 9, FILE_IMG_GS_MENU_ITEMS_1, 32, 180, 0xFF, SLIDE_BOTTOM },
    { -1, MENU_END, 0, 0, 0xFF, SLIDE_NONE },
};

/* per character: its image once unlocked */
static s16 gs_menuPortraits[8] = {
    FILE_IMG_GS_TEAM_ITEMS_10, FILE_IMG_GS_TEAM_ITEMS_11, FILE_IMG_GS_TEAM_ITEMS_12, FILE_IMG_GS_TEAM_ITEMS_13, FILE_IMG_GS_TEAM_ITEMS_14, FILE_IMG_GS_TEAM_ITEMS_15, FILE_IMG_GS_TEAM_ITEMS_16, FILE_IMG_GS_TEAM_ITEMS_17,
};

/* the scene of the character menu */
static objParams_t gs_menuScene[] = {
    { 1.0f, 0.0f, { FILE_CAM_GA_STAGE_SCENE0, 320.0f, 240.0f } },
    { 0.0f, 10.0f, { FILE_MDL_GA_CHARACTER_6, FILE_ANIM_GS_ANIM_FILES_3, -100.0f, -100.0f, 300.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -0.5f } },
    { -2.0f, 0.0f },
};

/* per character: scale of its model */
static f32 gs_modelScales[8] = {
    1.0f, 1.0f, 1.0f, 1.2f, 1.2f, 0.7f, 1.1f, 1.0f,
};

/* per character: file of its model */
static s16 gs_modelFiles[8] = {
    FILE_MDL_CA_SCENE_PARAMS, FILE_MDL_GA_CHARACTER_0, FILE_MDL_GA_CHARACTER_1, FILE_MDL_GA_CHARACTER_2, FILE_MDL_GA_CHARACTER_3, FILE_MDL_GA_CHARACTER_4, FILE_MDL_GA_CHARACTER_5, FILE_MDL_GA_CHARACTER_6,
};

/* per character: animations in gs_animFiles */
static u8 gs_animCounts[8] = {
    4, 5, 5, 4, 5, 3, 5, 4,
};

/* per character: files of its animations; [0] the idle one */
static s16 gs_animFiles[8][6] = {
    { FILE_ANIM_GS_ANIM_FILES_0, FILE_ANIM_GA_CHARACTER_1, FILE_ANIM_GA_CHARACTER_2, FILE_ANIM_GA_CHARACTER_3, FILE_ANIM_GA_CHARACTER_4, FILE_ANIM_GA_CHARACTER_1 },
    { FILE_ANIM_GS_ANIM_FILES_1, FILE_ANIM_GA_CHARACTER_6, FILE_ANIM_GA_CHARACTER_7, FILE_ANIM_GA_CHARACTER_8, FILE_ANIM_GA_CHARACTER_9, FILE_ANIM_GA_CHARACTER_10 },
    { FILE_ANIM_GS_ANIM_FILES_2, FILE_ANIM_GA_CHARACTER_12, FILE_ANIM_GA_CHARACTER_13, FILE_ANIM_GA_CHARACTER_14, FILE_ANIM_GA_CHARACTER_15, FILE_ANIM_GA_CHARACTER_16 },
    { FILE_ANIM_GS_ANIM_FILES_3, FILE_ANIM_GA_CHARACTER_18, FILE_ANIM_GA_CHARACTER_19, FILE_ANIM_GA_CHARACTER_20, FILE_ANIM_GA_CHARACTER_21, FILE_ANIM_GA_CHARACTER_18 },
    { FILE_ANIM_GS_ANIM_FILES_4, FILE_ANIM_GA_CHARACTER_23, FILE_ANIM_GA_CHARACTER_24, FILE_ANIM_GA_CHARACTER_25, FILE_ANIM_GA_CHARACTER_26, FILE_ANIM_GA_CHARACTER_27 },
    { FILE_ANIM_GS_ANIM_FILES_5, FILE_ANIM_GA_CHARACTER_29, FILE_ANIM_GA_CHARACTER_30, FILE_ANIM_GA_CHARACTER_31, FILE_ANIM_GA_CHARACTER_31, FILE_ANIM_GA_CHARACTER_29 },
    { FILE_ANIM_GS_ANIM_FILES_6, FILE_ANIM_GA_CHARACTER_33, FILE_ANIM_GA_CHARACTER_34, FILE_ANIM_GA_CHARACTER_35, FILE_ANIM_GS_ANIM_FILES_7, FILE_ANIM_GA_CHARACTER_36 },
    { FILE_ANIM_GS_ANIM_FILES_8, FILE_ANIM_GA_CHARACTER_38, FILE_ANIM_GA_CHARACTER_39, FILE_ANIM_GA_CHARACTER_40, FILE_ANIM_GA_CHARACTER_41, FILE_ANIM_GA_CHARACTER_39 },
};

#if !VERSION_JP
/* per character: image of its name (JP's names are numbered in character order: GS_CharacterMenu adds) */
static s16 gs_menuNames[8] = {
    FILE_IMG_GS_MENU_NAMES_0, FILE_IMG_GS_MENU_NAMES_1, FILE_IMG_GS_MENU_NAMES_2, FILE_IMG_GS_MENU_NAMES_3,
    FILE_IMG_GS_MENU_NAMES_4, FILE_IMG_GS_MENU_NAMES_5, FILE_IMG_GS_MENU_NAMES_6, FILE_IMG_GS_MENU_NAMES_7,
};
#endif

static u8 gs_menuSlideStep = 30; /* slide step of the character menu */
static u8 gs_menuChoice = 0; /* CHOICE_IN etc. */
static u8 gs_menuCharacter = 0; /* highlighted character, 0 to 7 */
static u8 gs_menuFlags = 1; /* bit 0: the character menu takes input */
static u8 gs_menuAnim = 0; /* animation of the highlighted character */

/* ===== State ===== */

static u16 gs_shownModel;               /* character whose model is shown; 0xFFFF: none */
static fileType1_t *gs_models[8];   /* per character: its loaded model */
static u16 gs_loadedAnims[8];            /* per character: file of its loaded animation */

/*
================
GS_CharacterMenu

Frame of the character menu: the eight characters' images (the locked ones as a blank) slide in, the
highlighted character's model turns in the scene behind them, left and right move the cursor between the
unlocked characters, A or Z plays its next animation and B backs out. Returns 0 while the menu runs; once
it has slid out, 1 when a character was taken and 2 for backing out.
================
*/
s32 GS_CharacterMenu( void ) {
    s32 i;

#if VERSION_JP
    Menu_SetItem( gs_menuItems, 10, FILE_IMG_GS_MENU_NAMES_0 + gs_menuCharacter, MENU_NONE, MENU_NONE, MENU_NONE );
#else
    Menu_SetItem( gs_menuItems, 10, gs_menuNames[gs_menuCharacter], MENU_NONE, MENU_NONE, MENU_NONE );
#endif
    for ( i = 0; i < 8; i++ ) {
        if ( save_data.unlocks & ( 1 << i ) ) {
            Menu_SetItem( gs_menuItems, i, gs_menuPortraits[i], MENU_NONE, MENU_NONE, MENU_NONE );
        } else {
            Menu_SetItem( gs_menuItems, i, FILE_IMG_GS_TEAM_SELECT_2, MENU_NONE, MENU_NONE, MENU_NONE );
        }
    }

    if ( ( gs_menuFlags & 1 ) && gs_menuChoice == CHOICE_RUN ) {
        if ( cont_allPressed & ( A_BUTTON | Z_TRIG ) ) {
            Sound_PlaySe( SE_DECIDE, 0 );
            if ( ++gs_menuAnim == gs_animCounts[gs_menuCharacter] ) {
                gs_menuAnim = 0;
            }
            ( (sceneObject_t *)obj_scene[10] )->frame = 1;
            Cache_Release( gs_loadedAnims[gs_menuCharacter] );
            gs_loadedAnims[gs_menuCharacter] = gs_animFiles[gs_menuCharacter][gs_menuAnim + 1];
            ( (sceneObject_t *)obj_scene[10] )->anim =
                Cache_GetFile( gs_animFiles[gs_menuCharacter][gs_menuAnim + 1], FILE_TYPE2 );
        }
        if ( cont_allPressed & B_BUTTON ) {
            Sound_PlaySe( 2, 0 );
            gs_menuChoice = CHOICE_BACK;
        }
        if ( cont_allDpadRepeat & L_JPAD ) {
            do {
                if ( --gs_menuCharacter == 0xFF ) {
                    gs_menuCharacter = 7;
                }
            } while ( !( save_data.unlocks & ( 1 << gs_menuCharacter ) ) );
            Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
        }
        if ( cont_allDpadRepeat & R_JPAD ) {
            do {
                if ( ++gs_menuCharacter == 8 ) {
                    gs_menuCharacter = 0;
                }
            } while ( !( save_data.unlocks & ( 1 << gs_menuCharacter ) ) );
            Sound_PlaySe( SE_CURSOR, SE_NO_REUSE );
        }
    }

    Menu_SetItem( gs_menuItems, 9, MENU_NONE, ( gs_menuCharacter + 1 ) * 32, MENU_NONE, MENU_NONE );
    Draw_ClearScreen( 0, 0, 0 );
    if ( gs_menuFlags & 1 ) {
        Draw_Image( FILE_IMG_CA_CACHE_FRAME, 0, 0 );
    }
    Menu_DrawItems( gs_menuItems, gs_menuSlideStep );

    if ( gs_menuChoice == CHOICE_RUN ) {
        if ( gs_shownModel == gs_menuCharacter ) {
            if ( ( (sceneObject_t *)obj_scene[10] )->frame ) {
                goto draw;
            }
        } else {
            gs_menuAnim = 0;
        }
        ( (sceneObject_t *)obj_scene[10] )->frame = 0;
        ( (sceneObject_t *)obj_scene[10] )->model = gs_models[gs_menuCharacter];
        gs_shownModel = gs_menuCharacter;
        Cache_Release( gs_loadedAnims[gs_menuCharacter] );
        gs_loadedAnims[gs_menuCharacter] = gs_animFiles[gs_menuCharacter][0];
        ( (sceneObject_t *)obj_scene[10] )->anim = Cache_GetFile( gs_animFiles[gs_menuCharacter][0], FILE_TYPE2 );
        Mtx_SetRotScaleTrans( ( (sceneObject_t *)obj_scene[10] )->mtx, 0.0f, 0.0f, 0.0f,
                       gs_modelScales[gs_menuCharacter] * 1.2, -100.0f, -100.0f, 300.0f );
    draw:
        Obj_Frame();
    }

    switch ( gs_menuChoice ) {
    case CHOICE_IN:
        gs_menuSlideStep -= 2;
        if ( gs_menuSlideStep == 0 ) {
            gs_menuChoice = CHOICE_RUN;
            Game_StartPulse();
            Obj_CreateAll( gs_classes, gs_menuScene );
            gs_shownModel = 0xFFFF;
            cam_cameras[0]->path->flags |= 4;
        } else if ( gs_menuSlideStep == 28 ) {
            for ( i = 0; i < 8; i++ ) {
                gs_models[i] = Cache_GetFile( gs_modelFiles[i], FILE_TYPE1 );
                Cache_GetFile( gs_animFiles[i][0], FILE_TYPE2 );
                gs_loadedAnims[i] = gs_animFiles[i][0];
            }
        }
        break;
    case CHOICE_TAKEN:
    case CHOICE_BACK:
        gs_menuItems[5].slide = SLIDE_RIGHT;
        gs_menuSlideStep += 2;
        if ( gs_menuSlideStep == 30 ) {
            Sound_PlayBgm( 1 );
            Obj_FreeAll();
            Cache_FreeBelow( FILE_CAM_GS_CHARACTER_SELECT );
            gs_menuItems[5].slide = SLIDE_LEFT;
            if ( gs_menuChoice == CHOICE_TAKEN ) {
                gs_menuChoice = CHOICE_IN;
                return 1;
            }
            gs_menuChoice = CHOICE_IN;
            return 2;
        }
        break;
    }
    return 0;
}
