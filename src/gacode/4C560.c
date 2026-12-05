/* 4C560.c -- game overlay */

#include "common.h"
#include "libultra.h"
#include "ground.h"
#include "gacode/gacode.h"
#include "files.h"

/* ===== Data ===== */

static s32 ga_sceneryStarted = 0;
static s32 ga_frameCount = 0;          /* frame counter */
/* image files of GA_AnimateTextures's animated palettes, by animation frame */
static u16 ga_animImages1663[11] = { FILE_IMG_GA_ANIM1663_0, FILE_IMG_GA_ANIM1663_1, FILE_IMG_GA_ANIM1663_2, FILE_IMG_GA_ANIM1663_2, FILE_IMG_GA_ANIM1663_3, FILE_IMG_GA_ANIM1663_4, FILE_IMG_GA_ANIM1663_0, FILE_IMG_GA_ANIM1663_1, FILE_IMG_GA_ANIM1663_0, FILE_IMG_GA_ANIM1663_1, FILE_IMG_GA_ANIM1663_0 };
static u16 ga_animImages1664[11] = { FILE_IMG_GA_ANIM1664_0, FILE_IMG_GA_ANIM1664_1, FILE_IMG_GA_ANIM1664_2, FILE_IMG_GA_ANIM1664_3, FILE_IMG_GA_ANIM1664_0, FILE_IMG_GA_ANIM1664_0, FILE_IMG_GA_ANIM1664_0, FILE_IMG_GA_ANIM1664_1, FILE_IMG_GA_ANIM1664_0, FILE_IMG_GA_ANIM1664_1, FILE_IMG_GA_ANIM1664_0 };
static u16 ga_animImages1496[2] = { FILE_IMG_GA_ANIM1496_0, FILE_IMG_GA_ANIM1496_1 };
static u16 ga_animImages1528[2] = { FILE_IMG_GA_ANIM1528_0, FILE_IMG_GA_ANIM1528_1 };
static u16 ga_animImages1529[2] = { FILE_IMG_GA_ANIM1529_0, FILE_IMG_GA_ANIM1529_1 };
static u16 ga_animImages1648[9] = { FILE_IMG_GA_ANIM1648_0, FILE_IMG_GA_ANIM1648_1, FILE_IMG_GA_ANIM1648_2, FILE_IMG_GA_ANIM1648_3, FILE_IMG_GA_ANIM1648_4, FILE_IMG_GA_ANIM1648_3, FILE_IMG_GA_ANIM1648_4, FILE_IMG_GA_ANIM1648_3, FILE_IMG_GA_ANIM1648_4 };
/* image files of GA_FlickerLight's four palette slots, by brightness step */
static u16 ga_flickerImages1904[4] = { FILE_IMG_GA_FLICKER1904_0, FILE_IMG_GA_FLICKER1904_1, FILE_IMG_GA_FLICKER1904_2, FILE_IMG_GA_FLICKER1904_3 };
static u16 ga_flickerImages1905[4] = { FILE_IMG_GA_FLICKER1905_0, FILE_IMG_GA_FLICKER1905_1, FILE_IMG_GA_FLICKER1905_2, FILE_IMG_GA_FLICKER1905_3 };
static u16 ga_flickerImages1903[4] = { FILE_IMG_GA_FLICKER1903_0, FILE_IMG_GA_FLICKER1903_1, FILE_IMG_GA_FLICKER1903_2, FILE_IMG_GA_FLICKER1903_3 };
static u16 ga_flickerImages1906[4] = { FILE_IMG_GA_FLICKER1906_0, FILE_IMG_GA_FLICKER1906_1, FILE_IMG_GA_FLICKER1906_2, FILE_IMG_GA_FLICKER1906_3 };
/* Unreferenced; FILE_MTL_GA_UNUSED is in the range of the resource indices the unit patches (1905, 1906). */
static u16 D_8012C998_gacode[2] = { 0x0000, FILE_MTL_GA_UNUSED };
static u16 ga_flickerTimer = 1;         /* frames to the next flicker of GA_FlickerLight */
/* image files of GA_LoadLanePalettes, by its index */
static u16 ga_lanePaletteImages[11][4] = {
    { FILE_IMG_GA_LANE_PALETTE_0, FILE_IMG_GA_LANE_PALETTE_1, FILE_IMG_GA_LANE_PALETTE_2, FILE_IMG_GA_LANE_PALETTE_1 },
    { FILE_IMG_GA_LANE_PALETTE_3, FILE_IMG_GA_LANE_PALETTE_4, FILE_IMG_GA_LANE_PALETTE_5, FILE_IMG_GA_LANE_PALETTE_4 },
    { FILE_IMG_GA_LANE_PALETTE_6, FILE_IMG_GA_LANE_PALETTE_7, FILE_IMG_GA_LANE_PALETTE_8, FILE_IMG_GA_LANE_PALETTE_7 },
    { FILE_IMG_GA_LANE_PALETTE_9, FILE_IMG_GA_LANE_PALETTE_10, FILE_IMG_GA_LANE_PALETTE_11, FILE_IMG_GA_LANE_PALETTE_10 },
    { FILE_IMG_GA_LANE_PALETTE_12, FILE_IMG_GA_LANE_PALETTE_13, FILE_IMG_GA_LANE_PALETTE_14, FILE_IMG_GA_LANE_PALETTE_13 },
    { FILE_IMG_GA_LANE_PALETTE_15, FILE_IMG_GA_LANE_PALETTE_16, FILE_IMG_GA_LANE_PALETTE_17, FILE_IMG_GA_LANE_PALETTE_16 },
    { FILE_IMG_GA_LANE_PALETTE_18, FILE_IMG_GA_LANE_PALETTE_19, FILE_IMG_GA_LANE_PALETTE_20, FILE_IMG_GA_LANE_PALETTE_19 },
    { FILE_IMG_GA_LANE_PALETTE_21, FILE_IMG_GA_LANE_PALETTE_22, FILE_IMG_GA_LANE_PALETTE_23, FILE_IMG_GA_LANE_PALETTE_22 },
    { FILE_IMG_GA_LANE_PALETTE_24, FILE_IMG_GA_LANE_PALETTE_25, FILE_IMG_GA_LANE_PALETTE_26, FILE_IMG_GA_LANE_PALETTE_25 },
    { FILE_IMG_GA_LANE_PALETTE_27, FILE_IMG_GA_LANE_PALETTE_28, FILE_IMG_GA_LANE_PALETTE_29, FILE_IMG_GA_LANE_PALETTE_28 },
    { FILE_IMG_GA_LANE_PALETTE_30, FILE_IMG_GA_LANE_PALETTE_31, FILE_IMG_GA_LANE_PALETTE_32, FILE_IMG_GA_LANE_PALETTE_31 },
};

/* The unit's uninitialised state: file-scope statics, which the assembler allocates in .bss in definition order
   (0x8012CDD0, padded to 16; the overlay's commons follow). */
static void *ga_savedTexels[2];         /* texels of resources 1523 and 1524, saved by GA_AnimateTextures */
static u16 ga_flickerSoundTimer;        /* frames to GA_FlickerLight's flicker sound */

/*
================
GA_CountFrame

Counts a frame; in mode 3, gives resources 1673 and 1674 the game_pulseAlpha value in their byte 7.
Declared inline: retail repeats its body in each caller below, and still has this out-of-line copy, which
nothing calls (gcc 2.7 emits an extern inline function).
================
*/
inline void GA_CountFrame( void ) {
    ga_frameCount++;
    if ( ( game_mode & 0xF ) == 3 ) {
        ( (unkImage_t *)cache_files[FILE_IMG_GA_COUNT_FRAME_0].data )->alpha = game_pulseAlpha;
        ( (unkImage_t *)cache_files[FILE_IMG_GA_COUNT_FRAME_1].data )->alpha = game_pulseAlpha;
    }
}

/*
================
GA_SetPlayerObjectFlags

With set nonzero, gives each player's scene object (140 on) the flag bits of the low nibble of its
game_players entry.
================
*/
void GA_SetPlayerObjectFlags( s32 set ) {
    s32 i;

    if ( !set ) {
        return;
    }
    for ( i = 0; i < game_numPlayers; i++ ) {
        switch ( game_players[i] & 0xF ) {
        case 1:
            ( (sceneObject_t *)obj_scene[140 + i] )->flags |= 0x1400;
            break;
        case 7:
            ( (sceneObject_t *)obj_scene[140 + i] )->flags |= 0x1C00;
            break;
        case 0:
        case 2:
            ( (sceneObject_t *)obj_scene[140 + i] )->flags |= 0x1000;
            break;
        case 4:
            ( (sceneObject_t *)obj_scene[140 + i] )->flags |= 0x1E00;
            break;
        case 3:
        case 6:
            ( (sceneObject_t *)obj_scene[140 + i] )->flags |= 0x3000;
            break;
        case 5:
            ( (sceneObject_t *)obj_scene[140 + i] )->flags |= 0x2800;
            break;
        }
    }
}

/*
================
GA_StageFrame0
================
*/
void GA_StageFrame0( void ) {
    if ( ga_sceneryStarted == 0 ) {
        ga_sceneryStarted = 1;
        GA_SetPlayerObjectFlags( 0 );
    }
    GA_CountFrame();
}

/*
================
GA_StageFrame1

Like GA_StageFrame3, then on every other frame puts a 0x300 effect near each lane's ball while that
ball's state is 1 (the second lane only when game_lastTeam is 1).
================
*/
void GA_StageFrame1( void ) {
    if ( ga_sceneryStarted == 0 ) {
        ga_sceneryStarted = 1;
        GA_SetPlayerObjectFlags( 1 );
    }
    GA_CountFrame();
    if ( game_ballState[0] == 1 && ( ga_frameCount & 1 ) ) {
        Scene_StartPuff( 0x300, game_ballPos[0][0] + guRandom() % 20 - 10.0f,
                       game_ballPos[0][1] - 10.0f + guRandom() % 20 - 10.0f, game_ballPos[0][2] + 10.0f );
    }
    if ( game_ballState[1] == 1 && game_lastTeam == 1 && ( ga_frameCount & 1 ) ) {
        Scene_StartPuff( 0x300, game_ballPos[1][0] + guRandom() % 20 - 10.0f,
                       game_ballPos[1][1] - 10.0f + guRandom() % 20 - 10.0f, game_ballPos[1][2] + 10.0f );
    }
}

/*
================
GA_AnimateTextures

Animated textures: loads the frame images on the first frame and saves the texels of resources 1523 and 1524,
then points the palettes of seven resources at the images of the current frame of sched_frameCount. Every other
64 frames, resources 1523 and 1524 show images 2682 and 2698 instead of their own texels.
================
*/
void GA_AnimateTextures( void ) {
    s32 i;

    if ( ga_sceneryStarted == 0 ) {
        ga_sceneryStarted = 1;
        GA_SetPlayerObjectFlags( 0 );
        Cache_GetFile( FILE_IMG_GA_ANIMATE_TEXTURES_0, FILE_RAW );
        Cache_GetFile( FILE_IMG_GA_ANIMATE_TEXTURES_1, FILE_RAW );
        ga_savedTexels[0] = ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_0].data )->texels;
        ga_savedTexels[1] = ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_1].data )->texels;
        for ( i = 0; i < 11; i++ ) {
            Cache_GetFile( ga_animImages1663[i], FILE_RAW );
            Cache_GetFile( ga_animImages1664[i], FILE_RAW );
        }
        for ( i = 0; i < 2; i++ ) {
            Cache_GetFile( ga_animImages1496[i], FILE_RAW );
            Cache_GetFile( ga_animImages1528[i], FILE_RAW );
            Cache_GetFile( ga_animImages1529[i], FILE_RAW );
        }
        for ( i = 0; i < 9; i++ ) {
            Cache_GetFile( ga_animImages1648[i], FILE_RAW );
        }
    }
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_2].data )->texels =
        ( (unkImage_t *)cache_files[ga_animImages1648[sched_frameCount / 20 % 9]].data )->palette;
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_3].data )->texels =
        ( (unkImage_t *)cache_files[ga_animImages1528[sched_frameCount / 64 & 1]].data )->palette;
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_4].data )->texels =
        ( (unkImage_t *)cache_files[ga_animImages1529[sched_frameCount / 64 & 1]].data )->palette;
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_5].data )->texels =
        ( (unkImage_t *)cache_files[ga_animImages1496[sched_frameCount / 2 & 1]].data )->palette;
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_6].data )->texels =
        ( (unkImage_t *)cache_files[ga_animImages1663[sched_frameCount / 20 % 11]].data )->palette;
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_7].data )->texels =
        ( (unkImage_t *)cache_files[ga_animImages1664[sched_frameCount / 20 % 11]].data )->palette;
    if ( sched_frameCount & 0x40 ) {
        ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_0].data )->texels = ( (unkImage_t *)cache_files[FILE_IMG_GA_ANIMATE_TEXTURES_0].data )->palette;
        ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_1].data )->texels = ( (unkImage_t *)cache_files[FILE_IMG_GA_ANIMATE_TEXTURES_1].data )->palette;
    } else {
        ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_0].data )->texels = ga_savedTexels[0];
        ( (fileRefB_t *)cache_files[FILE_MTL_GA_ANIMATE_TEXTURES_1].data )->texels = ga_savedTexels[1];
    }
    GA_CountFrame();
}

/*
================
GA_StageFrame3
================
*/
void GA_StageFrame3( void ) {
    if ( ga_sceneryStarted == 0 ) {
        ga_sceneryStarted = 1;
        GA_SetPlayerObjectFlags( 1 );
    }
    GA_CountFrame();
}

/*
================
GA_StageFrame4
================
*/
void GA_StageFrame4( void ) {
    if ( ga_sceneryStarted == 0 ) {
        ga_sceneryStarted = 1;
        GA_SetPlayerObjectFlags( 0 );
    }
    GA_CountFrame();
}

/*
================
GA_FlickerLight

Flickering light: loads the four palette images of every brightness step on the first frame, then counts down
to a random flicker; in its last five frames the brightness is random (100 to 254), else 100. The brightness
sets lights 0 and 1 and picks the palettes of resources 1903 to 1906.
================
*/
void GA_FlickerLight( void ) {
    s32 i;
    u8 color[3];
    u8 level;
    s32 step;              /* brightness step, 0 to 3 */

    if ( ga_sceneryStarted == 0 ) {
        ga_sceneryStarted = 1;
        GA_SetPlayerObjectFlags( 1 );
        for ( i = 0; i < 4; i++ ) {
            Cache_GetFile( ga_flickerImages1904[i], FILE_RAW );
            Cache_GetFile( ga_flickerImages1905[i], FILE_RAW );
            Cache_GetFile( ga_flickerImages1903[i], FILE_RAW );
            Cache_GetFile( ga_flickerImages1906[i], FILE_RAW );
        }
    }
    if ( --ga_flickerTimer == 0 ) {
        ga_flickerTimer = guRandom() % 140 + 10;
    }
    if ( --ga_flickerSoundTimer == 0 ) {
        Sound_PlaySe( 70, 3 );
    }
    if ( ga_flickerTimer < 6 ) {
        if ( ga_flickerTimer == 1 ) {
            ga_flickerSoundTimer = 30;
        }
        level = guRandom() % 155 + 100;
    } else {
        level = 100;
    }
    color[0] = color[1] = color[2] = level;
    Cam_SetAmbient( 0, color );
    Cam_SetAmbient( 1, color );
    step = ( level - 100 ) / 39;
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_FLICKER_LIGHT_0].data )->texels =
        ( (unkImage_t *)cache_files[ga_flickerImages1903[step]].data )->palette;
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_FLICKER_LIGHT_1].data )->texels =
        ( (unkImage_t *)cache_files[ga_flickerImages1904[step]].data )->palette;
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_FLICKER_LIGHT_2].data )->texels =
        ( (unkImage_t *)cache_files[ga_flickerImages1905[step]].data )->palette;
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_FLICKER_LIGHT_3].data )->texels =
        ( (unkImage_t *)cache_files[ga_flickerImages1906[step]].data )->palette;
    GA_CountFrame();
}

/*
================
GA_StageFrame6

Scrolls the texture of resource 883 by one texel step in s, then puts 0x301 effects near each lane's ball
while its state is 3: with two lanes on frames 0 (first lane) and 2 (second lane) of every four, with one lane
on every other frame.
================
*/
void GA_StageFrame6( void ) {
    if ( ga_sceneryStarted == 0 ) {
        ga_sceneryStarted = 1;
        GA_SetPlayerObjectFlags( 1 );
    }
    ( (fileRefB_t *)cache_files[FILE_MTL_GA_STAGE_FRAME6].data )->scroll[0]--;
    GA_CountFrame();
    if ( game_lastTeam == 1 ) {
        if ( game_ballState[0] == 3 && ( ga_frameCount & 3 ) == 0 ) {
            Scene_StartPuff( 0x301, game_ballPos[0][0] + guRandom() % 10 - 5.0f,
                           game_ballPos[0][1] + 15.0f + guRandom() % 10 - 5.0f, game_ballPos[0][2] + 10.0f );
        }
        if ( game_ballState[1] == 3 && ( ga_frameCount & 3 ) == 2 ) {
            Scene_StartPuff( 0x301, game_ballPos[1][0] + guRandom() % 10 - 5.0f,
                           game_ballPos[1][1] + 15.0f + guRandom() % 20 - 10.0f, game_ballPos[1][2] + 10.0f );
        }
    } else {
        if ( game_ballState[0] == 3 && ( ga_frameCount & 1 ) == 0 ) {
            Scene_StartPuff( 0x301, game_ballPos[0][0] + guRandom() % 10 - 5.0f,
                           game_ballPos[0][1] + 15.0f + guRandom() % 10 - 5.0f, game_ballPos[0][2] + 10.0f );
        }
    }
}

/*
================
GA_StageFrame7
================
*/
void GA_StageFrame7( void ) {
    if ( ga_sceneryStarted == 0 ) {
        ga_sceneryStarted = 1;
        GA_SetPlayerObjectFlags( 1 );
    }
    GA_CountFrame();
}

/*
================
GA_LoadLanePalettes

Loads the image files of ga_lanePaletteImages[index] and points the palettes of the first four parts' second
files of the lane's scene object (100 or 120) at them; the first part takes file 1, or file 0 when alt is set.
================
*/
void GA_LoadLanePalettes( s32 lane, s32 alt, s32 index ) {
    sceneObject_t *obj;

    if ( lane == 0 ) {
        obj = obj_scene[100];
    } else {
        obj = obj_scene[120];
    }
    Cache_GetFile( ga_lanePaletteImages[index][2], FILE_RAW );
    Cache_GetFile( ga_lanePaletteImages[index][3], FILE_RAW );
    ( (fileRefB_t *)cache_files[obj->model->parts[0]->refs[1].material].data )->texels =
        ( (unkImage_t *)cache_files[ga_lanePaletteImages[index][3]].data )->palette;
    ( (fileRefB_t *)cache_files[obj->model->parts[0]->refs[2].material].data )->texels =
        ( (unkImage_t *)cache_files[ga_lanePaletteImages[index][2]].data )->palette;
    ( (fileRefB_t *)cache_files[obj->model->parts[0]->refs[3].material].data )->texels =
        ( (unkImage_t *)cache_files[ga_lanePaletteImages[index][2]].data )->palette;
    if ( alt == 0 ) {
        Cache_GetFile( ga_lanePaletteImages[index][1], FILE_RAW );
        ( (fileRefB_t *)cache_files[obj->model->parts[0]->refs[0].material].data )->texels =
            ( (unkImage_t *)cache_files[ga_lanePaletteImages[index][1]].data )->palette;
    } else {
        Cache_GetFile( ga_lanePaletteImages[index][0], FILE_RAW );
        ( (fileRefB_t *)cache_files[obj->model->parts[0]->refs[0].material].data )->texels =
            ( (unkImage_t *)cache_files[ga_lanePaletteImages[index][0]].data )->palette;
    }
}
