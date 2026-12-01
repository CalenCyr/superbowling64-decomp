#ifndef FILES_H
#define FILES_H

/*
files.h -- the str segment's file indices that the code names (Cache_GetFile, Draw_Image, menu and image tables,
the scenes' objParams_t records), one constant per file. The two versions number the files differently (AGENTS.md,
"Versions"), so each constant is FILE_NUM( US index, JP index ). tools/filemap.py maps the US files to JP's by
content and checks the pairs (--check include/files.h); where the JP file's content differs (an image with Japanese
text, say), the JP index comes from the JP code that names it.

Names are invented (config/names.txt): the kind of file, from its contents (IMG an image, MDL a model, ANIM a
model's animation, CAM a camera path, MTL a material, BGM a music sequence, GRID a floor grid), then the table or
function that names it first, then its order there.
*/

#include "common.h"

#if VERSION_JP
#define FILE_NUM( us, jp )      ( jp )
#else
#define FILE_NUM( us, jp )      ( us )
#endif

/* Game_Thread (1060.c) */
#define FILE_IMG_GAME_THREAD_0                   FILE_NUM( 0x0A71, 0x0B18 )
#define FILE_IMG_GAME_THREAD_1                   FILE_NUM( 0x087F, 0x0B1A )

/* game_demoTitles (1060.c) */
#define FILE_IMG_GAME_DEMO_TITLES_0              FILE_NUM( 0x0A72, 0x0B17 )
#define FILE_IMG_GAME_DEMO_TITLES_1              FILE_NUM( 0x0A73, 0x0B16 )
#define FILE_IMG_GAME_DEMO_TITLES_2              FILE_NUM( 0x0A74, 0x0AD4 )
#define FILE_IMG_GAME_DEMO_TITLES_3              FILE_NUM( 0x0A70, 0x0B19 )

/* Save_SaveSettings (12260.c) */
#define FILE_IMG_SAVE_SAVE_SETTINGS_0            FILE_NUM( 0x095C, 0x08B7 )
#define FILE_IMG_SAVE_SAVE_SETTINGS_1            FILE_NUM( 0x0959, 0x08BB )
#define FILE_IMG_SAVE_SAVE_SETTINGS_2            FILE_NUM( 0x095A, 0x08B9 )
#define FILE_MDL_SAVE_SAVE_SETTINGS_0            FILE_NUM( 0x094C, 0x08C8 )
#define FILE_MDL_SAVE_SAVE_SETTINGS_1            FILE_NUM( 0x095B, 0x08B8 )
#define FILE_MDL_SAVE_SAVE_SETTINGS_2            FILE_NUM( 0x0958, 0x08BC )

/* sound_bgmFiles (12C70.c) */
#define FILE_BGM_SOUND_0                         FILE_NUM( 0x0B72, 0x0B58 )
#define FILE_BGM_SOUND_1                         FILE_NUM( 0x0B71, 0x0B59 )
#define FILE_BGM_SOUND_2                         FILE_NUM( 0x0B70, 0x0B5A )
#define FILE_BGM_SOUND_3                         FILE_NUM( 0x0B6F, 0x0B5B )
#define FILE_BGM_SOUND_4                         FILE_NUM( 0x0B6E, 0x0B5C )
#define FILE_BGM_SOUND_5                         FILE_NUM( 0x0B6D, 0x0B5D )
#define FILE_BGM_SOUND_6                         FILE_NUM( 0x0B6C, 0x0B5E )
#define FILE_BGM_SOUND_7                         FILE_NUM( 0x0B6B, 0x0B5F )
#define FILE_BGM_SOUND_8                         FILE_NUM( 0x0B6A, 0x0B60 )
#define FILE_BGM_SOUND_9                         FILE_NUM( 0x0B69, 0x0B61 )
#define FILE_BGM_SOUND_10                        FILE_NUM( 0x0B68, 0x0B62 )
#define FILE_BGM_SOUND_11                        FILE_NUM( 0x0B67, 0x0B63 )
#define FILE_BGM_SOUND_12                        FILE_NUM( 0x0B66, 0x0B64 )
#define FILE_BGM_SOUND_13                        FILE_NUM( 0x0B64, 0x0B66 )
#define FILE_BGM_SOUND_14                        FILE_NUM( 0x0B63, 0x0B6F )
#define FILE_BGM_SOUND_15                        FILE_NUM( 0x0B62, 0x0B6B )
#define FILE_BGM_SOUND_16                        FILE_NUM( 0x0B61, 0x0B6C )
#define FILE_BGM_SOUND_17                        FILE_NUM( 0x0B60, 0x0B6D )
#define FILE_BGM_SOUND_18                        FILE_NUM( 0x0B5F, 0x0B6E )

/* Menu_DrawBox (13490.c) */
#define FILE_IMG_MENU_DRAW_BOX_0                 FILE_NUM( 0x0865, 0x0B06 )
#define FILE_IMG_MENU_DRAW_BOX_1                 FILE_NUM( 0x0867, 0x0AFD )
#define FILE_IMG_MENU_DRAW_BOX_2                 FILE_NUM( 0x0864, 0x0B07 )
#define FILE_IMG_MENU_DRAW_BOX_3                 FILE_NUM( 0x0866, 0x0AFE )

/* Menu_DrawNamePlate (13490.c) */
#define FILE_IMG_MENU_DRAW_NAME_PLATE            FILE_NUM( 0x090B, 0x08DE )

/* Menu_DrawSmallNamePlate (13490.c) */
#define FILE_IMG_MENU_DRAW_SMALL_NAME_PLATE      FILE_NUM( 0x09FE, 0x0942 )

/* Menu_TwoChoicePrompt (13490.c) */
#define FILE_MDL_TWO_CHOICE_PROMPT               FILE_NUM( 0x0957, 0x08BD )

/* Score_DrawAllBoards (13490.c) */
#define FILE_IMG_SCORE_DRAW_ALL_BOARDS_0         FILE_NUM( 0x0AD3, 0x0A49 )
#define FILE_IMG_SCORE_DRAW_ALL_BOARDS_1         FILE_NUM( 0x09EB, 0x0983 )

/* Score_DrawCardFrame, Score_DrawTotal (13490.c) */
#define FILE_IMG_SCORE_DRAW_CARD_FRAME           FILE_NUM( 0x09EA, 0x0984 )
#define FILE_IMG_SCORE_DRAW_TOTAL_0              FILE_NUM( 0x09ED, 0x0981 )
#define FILE_IMG_SCORE_DRAW_TOTAL_1              FILE_NUM( 0x09E9, 0x0985 )
#define FILE_IMG_SCORE_DRAW_TOTAL_2              FILE_NUM( 0x09EC, 0x0982 )

/* Score_DrawFrame (13490.c) */
#define FILE_IMG_SCORE_DRAW_FRAME_0              FILE_NUM( 0x087D, 0x0901 )
#define FILE_IMG_SCORE_DRAW_FRAME_1              FILE_NUM( 0x085F, 0x0908 )
#define FILE_IMG_SCORE_DRAW_FRAME_2              FILE_NUM( 0x087E, 0x0900 )

/* Score_DrawFrameHeaders (13490.c) */
#define FILE_IMG_SCORE_DRAW_FRAME_HEADERS_0      FILE_NUM( 0x087B, 0x0903 )
#define FILE_IMG_SCORE_DRAW_FRAME_HEADERS_1      FILE_NUM( 0x087C, 0x0902 )

/* Score_DrawNumberBox (13490.c) */
#define FILE_IMG_SCORE_DRAW_NUMBER_BOX           FILE_NUM( 0x09E5, 0x0953 )

/* Score_DrawParCard (13490.c) */
#define FILE_IMG_SCORE_DRAW_PAR_CARD_0           FILE_NUM( 0x0A1C, 0x097D )
#define FILE_IMG_SCORE_DRAW_PAR_CARD_1           FILE_NUM( 0x0A2D, 0x099F )
#define FILE_IMG_SCORE_DRAW_PAR_CARD_2           FILE_NUM( 0x0A3A, 0x0992 )
#define FILE_IMG_SCORE_DRAW_PAR_CARD_3           FILE_NUM( 0x0A2C, 0x09A0 )
#define FILE_IMG_SCORE_DRAW_PAR_CARD_4           FILE_NUM( 0x09E8, 0x0986 )

/* Score_DrawRecordTable (13490.c) */
#define FILE_IMG_SCORE_DRAW_RECORD_TABLE_0       FILE_NUM( 0x09E1, 0x0957 )
#define FILE_IMG_SCORE_DRAW_RECORD_TABLE_1       FILE_NUM( 0x0A15, 0x092B )
#define FILE_IMG_SCORE_DRAW_RECORD_TABLE_2       FILE_NUM( 0x0A11, 0x092F )
#define FILE_IMG_SCORE_DRAW_RECORD_TABLE_3       FILE_NUM( 0x09E2, 0x0956 )
#define FILE_IMG_SCORE_DRAW_RECORD_TABLE_4       FILE_NUM( 0x09E4, 0x0954 )
#define FILE_IMG_SCORE_DRAW_RECORD_TABLE_5       FILE_NUM( 0x09E3, 0x0955 )
#define FILE_IMG_SCORE_DRAW_RECORD_TABLE_6       FILE_NUM( 0x09E7, 0x0951 )
#define FILE_IMG_SCORE_DRAW_RECORD_TABLE_7       FILE_NUM( 0x09E6, 0x0952 )

/* Score_DrawTeamBoard (13490.c) */
#define FILE_IMG_SCORE_DRAW_TEAM_BOARD_0         FILE_NUM( 0x0A12, 0x092E )
#define FILE_IMG_SCORE_DRAW_TEAM_BOARD_1         FILE_NUM( 0x09FB, 0x0945 )
#define FILE_IMG_SCORE_DRAW_TEAM_BOARD_2         FILE_NUM( 0x0A13, 0x092D )
#define FILE_IMG_SCORE_DRAW_TEAM_BOARD_3         FILE_NUM( 0x09FC, 0x0944 )

/* score_images (13490.c) */
#define FILE_IMG_SCORE_0                         FILE_NUM( 0x0A56, 0x08A0 )
#define FILE_IMG_SCORE_1                         FILE_NUM( 0x0A55, 0x08A1 )
#define FILE_IMG_SCORE_2                         FILE_NUM( 0x0A54, 0x08A2 )
#define FILE_IMG_SCORE_3                         FILE_NUM( 0x0A53, 0x08A3 )
#define FILE_IMG_SCORE_4                         FILE_NUM( 0x0A52, 0x08A4 )
#define FILE_IMG_SCORE_5                         FILE_NUM( 0x0A51, 0x08A5 )
#define FILE_IMG_SCORE_6                         FILE_NUM( 0x0A50, 0x08A6 )
#define FILE_IMG_SCORE_7                         FILE_NUM( 0x0A4F, 0x08A7 )
#define FILE_IMG_SCORE_8                         FILE_NUM( 0x0A4E, 0x08A8 )
#define FILE_IMG_SCORE_9                         FILE_NUM( 0x0A4D, 0x08A9 )
#define FILE_IMG_SCORE_10                        FILE_NUM( 0x0861, 0x0907 )
#define FILE_IMG_SCORE_11                        FILE_NUM( 0x085D, 0x0909 )
#define FILE_IMG_SCORE_12                        FILE_NUM( 0x0A4A, 0x08AC )
#define FILE_IMG_SCORE_13                        FILE_NUM( 0x0A4C, 0x08AA )
#define FILE_IMG_SCORE_14                        FILE_NUM( 0x090C, 0x08DD )

/* score_parFrameBoxes (13490.c) */
#define FILE_IMG_SCORE_PAR_FRAME_BOXES_0         FILE_NUM( 0x0A39, 0x0993 )
#define FILE_IMG_SCORE_PAR_FRAME_BOXES_1         FILE_NUM( 0x0A37, 0x0995 )

/* score_parFrameImages (13490.c) */
#define FILE_IMG_SCORE_PAR_FRAME_0               FILE_NUM( 0x0A44, 0x096A )
#define FILE_IMG_SCORE_PAR_FRAME_1               FILE_NUM( 0x0A43, 0x0969 )
#define FILE_IMG_SCORE_PAR_FRAME_2               FILE_NUM( 0x0A42, 0x0968 )
#define FILE_IMG_SCORE_PAR_FRAME_3               FILE_NUM( 0x0A41, 0x0965 )
#define FILE_IMG_SCORE_PAR_FRAME_4               FILE_NUM( 0x0A40, 0x0946 )
#define FILE_IMG_SCORE_PAR_FRAME_5               FILE_NUM( 0x0A3F, 0x0921 )
#define FILE_IMG_SCORE_PAR_FRAME_6               FILE_NUM( 0x0A3E, 0x091E )
#define FILE_IMG_SCORE_PAR_FRAME_7               FILE_NUM( 0x0A3D, 0x091F )
#define FILE_IMG_SCORE_PAR_FRAME_8               FILE_NUM( 0x0A3C, 0x0920 )

/* score_parTotalBoxes (13490.c) */
#define FILE_IMG_SCORE_PAR_TOTAL_BOXES_0         FILE_NUM( 0x0A38, 0x0994 )
#define FILE_IMG_SCORE_PAR_TOTAL_BOXES_1         FILE_NUM( 0x0A36, 0x0996 )

/* score_playerIcons (13490.c) */
#define FILE_IMG_SCORE_PLAYER_ICONS_0            FILE_NUM( 0x08DA, 0x08E9 )
#define FILE_IMG_SCORE_PLAYER_ICONS_1            FILE_NUM( 0x08D8, 0x08EB )
#define FILE_IMG_SCORE_PLAYER_ICONS_2            FILE_NUM( 0x08D6, 0x08ED )
#define FILE_IMG_SCORE_PLAYER_ICONS_3            FILE_NUM( 0x08D4, 0x08EF )
#define FILE_IMG_SCORE_PLAYER_ICONS_4            FILE_NUM( 0x08CE, 0x08F1 )
#define FILE_IMG_SCORE_PLAYER_ICONS_5            FILE_NUM( 0x09DC, 0x0869 )
#define FILE_IMG_SCORE_PLAYER_ICONS_6            FILE_NUM( 0x09DB, 0x086A )
#define FILE_IMG_SCORE_PLAYER_ICONS_7            FILE_NUM( 0x09DA, 0x086B )
#define FILE_IMG_SCORE_PLAYER_ICONS_8            FILE_NUM( 0x09D9, 0x086C )
#define FILE_IMG_SCORE_PLAYER_ICONS_9            FILE_NUM( 0x09D8, 0x086D )
#define FILE_IMG_SCORE_PLAYER_ICONS_10           FILE_NUM( 0x09D7, 0x086E )
#define FILE_IMG_SCORE_PLAYER_ICONS_11           FILE_NUM( 0x09D6, 0x086F )
#define FILE_IMG_SCORE_PLAYER_ICONS_12           FILE_NUM( 0x09D5, 0x0870 )
#define FILE_IMG_SCORE_PLAYER_ICONS_13           FILE_NUM( 0x09D4, 0x0911 )

/* score_signImages (13490.c) */
#define FILE_IMG_SCORE_SIGN_0                    FILE_NUM( 0x09EF, 0x097F )
#define FILE_IMG_SCORE_SIGN_1                    FILE_NUM( 0x09EE, 0x0980 )
#define FILE_IMG_SCORE_SIGN_2                    FILE_NUM( 0x09F0, 0x097E )

/* score_smallDigitImages (13490.c) */
#define FILE_IMG_SCORE_SMALL_DIGIT_0             FILE_NUM( 0x09FA, 0x0947 )
#define FILE_IMG_SCORE_SMALL_DIGIT_1             FILE_NUM( 0x09F9, 0x0948 )
#define FILE_IMG_SCORE_SMALL_DIGIT_2             FILE_NUM( 0x09F8, 0x0949 )
#define FILE_IMG_SCORE_SMALL_DIGIT_3             FILE_NUM( 0x09F7, 0x094A )
#define FILE_IMG_SCORE_SMALL_DIGIT_4             FILE_NUM( 0x09F6, 0x094B )
#define FILE_IMG_SCORE_SMALL_DIGIT_5             FILE_NUM( 0x09F5, 0x094C )
#define FILE_IMG_SCORE_SMALL_DIGIT_6             FILE_NUM( 0x09F4, 0x094D )
#define FILE_IMG_SCORE_SMALL_DIGIT_7             FILE_NUM( 0x09F3, 0x094E )
#define FILE_IMG_SCORE_SMALL_DIGIT_8             FILE_NUM( 0x09F2, 0x094F )
#define FILE_IMG_SCORE_SMALL_DIGIT_9             FILE_NUM( 0x09F1, 0x0950 )

/* Txt_LoadGlyphSheet (3D50.c) */
#define FILE_IMG_GLYPH_SHEET                     FILE_NUM( 0x09CE, 0x08B1 )

/* Obj_AddToDrawList (5C10.c) */
#define FILE_MDL_OBJ_ADD_TO_DRAW_LIST            FILE_NUM( 0x06E1, 0x071B )
#define FILE_MTL_OBJ_ADD_TO_DRAW_LIST            FILE_NUM( 0x06E0, 0x071A )
#define FILE_MDL_OBJ_ADD_TO_DRAW_LIST_SHADOW     FILE_NUM( 0x06DC, 0x0716 )  /* JP: by the next three, US 0x06DD-0x06DF = JP 0x0717-0x0719 */

/* Draw_RoundedBox (7250.c) */
#define FILE_IMG_BOX_CORNER                      FILE_NUM( 0x0B33, 0x0871 )

/* scene_puffImages (C650.c) */
#define FILE_IMG_SCENE_PUFF                      FILE_NUM( 0x093E, 0x0ACF )

/* CA_CacheFrame (cacode/67370.c) */
#define FILE_IMG_CA_CACHE_FRAME                  FILE_NUM( 0x0A58, 0x089F )

/* ca_sceneParams (cacode/67370.c) */
#define FILE_ANIM_CA_SCENE_PARAMS                FILE_NUM( 0x07BF, 0x07BC )
#define FILE_CAM_CA_SCENE_PARAMS                 FILE_NUM( 0x0809, 0x0825 )
#define FILE_MDL_CA_SCENE_PARAMS                 FILE_NUM( 0x0462, 0x0153 )

/* GA_Frame (gacode/3C570.c) */
#define FILE_IMG_GA_FRAME                        FILE_NUM( 0x0926, 0x08D8 )

/* GA_PageBrowser (gacode/3C570.c) */
#define FILE_IMG_GA_PAGE_BROWSER_0               FILE_NUM( 0x0885, 0x0A15 )
#define FILE_IMG_GA_PAGE_BROWSER_1               FILE_NUM( 0x0884, 0x0A3D )

/* GA_PauseMenu (gacode/3C570.c) */
#define FILE_IMG_GA_PAUSE_MENU                   FILE_NUM( 0x089F, 0x09C9 )
#define FILE_IMG_GA_PAUSE_MENU_1                 FILE_NUM( 0x0882, 0x0A17 )
#define FILE_IMG_GA_PAUSE_MENU_2                 FILE_NUM( 0x08A0, 0x09C8 )

/* GA_PauseScoreboard (gacode/3C570.c) */
#define FILE_IMG_GA_PAUSE_SCOREBOARD             FILE_NUM( 0x089E, 0x09CA )

/* ga_menuPages (gacode/3C570.c) */
#define FILE_IMG_GA_MENU_PAGES_0                 FILE_NUM( 0x0965, 0x0A11 )
#define FILE_IMG_GA_MENU_PAGES_1                 FILE_NUM( 0x0966, 0x0A10 )
#define FILE_IMG_GA_MENU_PAGES_2                 FILE_NUM( 0x0964, 0x0A12 )
#define FILE_MDL_GA_MENU_PAGES_0                 FILE_NUM( 0x0970, 0x09E8 )
#define FILE_MDL_GA_MENU_PAGES_1                 FILE_NUM( 0x096F, 0x0A07 )
#define FILE_MDL_GA_MENU_PAGES_2                 FILE_NUM( 0x096E, 0x0A08 )
#define FILE_MDL_GA_MENU_PAGES_3                 FILE_NUM( 0x096D, 0x0A09 )
#define FILE_MDL_GA_MENU_PAGES_4                 FILE_NUM( 0x0963, 0x0A19 )
#define FILE_MDL_GA_MENU_PAGES_5                 FILE_NUM( 0x096C, 0x0A0A )
#define FILE_MDL_GA_MENU_PAGES_6                 FILE_NUM( 0x096A, 0x0A0C )
#define FILE_MDL_GA_MENU_PAGES_7                 FILE_NUM( 0x0967, 0x0A0F )
#define FILE_MDL_GA_MENU_PAGES_8                 FILE_NUM( 0x096B, 0x0A0B )
#define FILE_MDL_GA_MENU_PAGES_9                 FILE_NUM( 0x0969, 0x0A0D )
#define FILE_MDL_GA_MENU_PAGES_10                FILE_NUM( 0x0968, 0x0A0E )
#define FILE_MDL_GA_MENU_PAGES_11                FILE_NUM( 0x0962, 0x0A1A )

/* GA_DrawAimPanel (gacode/3E350.c) */
#define FILE_IMG_GA_DRAW_AIM_PANEL_0             FILE_NUM( 0x09E0, 0x0B0C )
#define FILE_IMG_GA_DRAW_AIM_PANEL_1             FILE_NUM( 0x09DF, 0x0B0D )
#define FILE_IMG_GA_DRAW_AIM_PANEL_2             FILE_NUM( 0x086D, 0x0AD1 )
#define FILE_IMG_GA_DRAW_AIM_PANEL_3             FILE_NUM( 0x086C, 0x0AD2 )
#define FILE_IMG_GA_DRAW_AIM_PANEL_4             FILE_NUM( 0x086B, 0x0AD3 )
#define FILE_IMG_GA_DRAW_AIM_PANEL_5             FILE_NUM( 0x09F0, 0x097E )
#define FILE_IMG_GA_DRAW_AIM_PANEL_6             FILE_NUM( 0x09EF, 0x097F )

/* GA_DrawFramePanel (gacode/3E350.c) */
#define FILE_IMG_GA_DRAW_FRAME_PANEL_0           FILE_NUM( 0x0AB7, 0x09C7 )
#define FILE_IMG_GA_DRAW_FRAME_PANEL_1           FILE_NUM( 0x0ADB, 0x0B09 )

/* GA_DrawLeadPanel (gacode/3E350.c) */
#define FILE_IMG_GA_LEADS                        FILE_NUM( 0x0851, 0x0AFA )
#define FILE_IMG_GA_LEVEL                        FILE_NUM( 0x0A6B, 0x0B15 )

/* GA_DrawParFramePanel (gacode/3E350.c) */
#define FILE_IMG_GA_DRAW_PAR_FRAME_PANEL_0       FILE_NUM( 0x0A1D, 0x097C )
#define FILE_IMG_GA_DRAW_PAR_FRAME_PANEL_1       FILE_NUM( 0x0A2B, 0x09A1 )

/* GA_DrawParPanel (gacode/3E350.c) */
#define FILE_IMG_GA_DRAW_PAR_PANEL_0             FILE_NUM( 0x0A3B, 0x0991 )
#define FILE_IMG_GA_DRAW_PAR_PANEL_1             FILE_NUM( 0x0A19, 0x0867 )
#define FILE_IMG_GA_DRAW_PAR_PANEL_2             FILE_NUM( 0x0A1B, 0x0865 )
#define FILE_IMG_GA_DRAW_PAR_PANEL_3             FILE_NUM( 0x0A1A, 0x0866 )

/* GA_DrawParkedPrompt (gacode/3E350.c) */
#define FILE_IMG_GA_DRAW_PARKED_PROMPT           FILE_NUM( 0x0891, 0x09CB )

/* GA_DrawPinDiagram (gacode/3E350.c) */
#define FILE_IMG_GA_PIN_DIAGRAM                  FILE_NUM( 0x092A, 0x08D4 )
#define FILE_IMG_GA_PIN_DIAGRAM_PIN              FILE_NUM( 0x0929, 0x08D5 )

/* GA_DrawPinPanel (gacode/3E350.c) */
#define FILE_IMG_GA_DRAW_PIN_PANEL_0             FILE_NUM( 0x0ABA, 0x09C4 )
#define FILE_IMG_GA_DRAW_PIN_PANEL_1             FILE_NUM( 0x0AB9, 0x09C5 )
#define FILE_IMG_GA_DRAW_PIN_PANEL_2             FILE_NUM( 0x0AB8, 0x09C6 )

/* GA_DrawWeightSelector (gacode/3E350.c) */
#define FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_0       FILE_NUM( 0x0AF7, 0x0850 )
#define FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_1       FILE_NUM( 0x0AF5, 0x0852 )
#define FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_2       FILE_NUM( 0x0AF3, 0x0854 )
#define FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_3       FILE_NUM( 0x0AF6, 0x0851 )
#define FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_4       FILE_NUM( 0x0AF4, 0x0853 )

/* GA_PinEditor (gacode/3E350.c) */
#define FILE_IMG_GA_PIN_EDITOR_0                 FILE_NUM( 0x0881, 0x0A18 )
#define FILE_IMG_GA_PIN_EDITOR_1                 FILE_NUM( 0x0883, 0x0A16 )
#define FILE_IMG_GA_PIN_EDITOR_2                 FILE_NUM( 0x0887, 0x0A13 )
#define FILE_IMG_GA_PIN_EDITOR_3                 FILE_NUM( 0x0886, 0x0A14 )

/* GA_SetupLanes (gacode/3E350.c) */
#define FILE_IMG_GA_SETUP_LANES_0                FILE_NUM( 0x0A49, 0x08AD )
#define FILE_IMG_GA_SETUP_LANES_1                FILE_NUM( 0x0A47, 0x08AF )
#define FILE_IMG_GA_SETUP_LANES_2                FILE_NUM( 0x0A48, 0x08AE )
#define FILE_IMG_GA_SETUP_LANES_3                FILE_NUM( 0x0A46, 0x08B0 )

/* GA_AnimateTextures (gacode/4C560.c) */
#define FILE_MTL_GA_ANIMATE_TEXTURES_0           FILE_NUM( 0x05F3, 0x0455 )
#define FILE_MTL_GA_ANIMATE_TEXTURES_1           FILE_NUM( 0x05F4, 0x0456 )
#define FILE_MTL_GA_ANIMATE_TEXTURES_2           FILE_NUM( 0x0670, 0x0428 )
#define FILE_MTL_GA_ANIMATE_TEXTURES_3           FILE_NUM( 0x05F8, 0x045A )
#define FILE_MTL_GA_ANIMATE_TEXTURES_4           FILE_NUM( 0x05F9, 0x045B )
#define FILE_MTL_GA_ANIMATE_TEXTURES_5           FILE_NUM( 0x05D8, 0x0469 )
#define FILE_MTL_GA_ANIMATE_TEXTURES_6           FILE_NUM( 0x067F, 0x0437 )
#define FILE_MTL_GA_ANIMATE_TEXTURES_7           FILE_NUM( 0x0680, 0x0438 )
#define FILE_IMG_GA_ANIMATE_TEXTURES_0           FILE_NUM( 0x0A7A, 0x0B05 )
#define FILE_IMG_GA_ANIMATE_TEXTURES_1           FILE_NUM( 0x0A8A, 0x0B08 )

/* GA_CountFrame (gacode/4C560.c) */
#define FILE_IMG_GA_COUNT_FRAME_0                FILE_NUM( 0x0689, 0x0726 )
#define FILE_IMG_GA_COUNT_FRAME_1                FILE_NUM( 0x068A, 0x0727 )

/* GA_FlickerLight (gacode/4C560.c) */
#define FILE_MTL_GA_FLICKER_LIGHT_0              FILE_NUM( 0x076F, 0x0749 )
#define FILE_MTL_GA_FLICKER_LIGHT_1              FILE_NUM( 0x0770, 0x074A )
#define FILE_MTL_GA_FLICKER_LIGHT_2              FILE_NUM( 0x0771, 0x074B )
#define FILE_MTL_GA_FLICKER_LIGHT_3              FILE_NUM( 0x0772, 0x074C )

/* GA_StageFrame6 (gacode/4C560.c) */
#define FILE_MTL_GA_STAGE_FRAME6                 FILE_NUM( 0x0373, 0x01F5 )

/* D_8012C998_gacode (gacode/4C560.c) */
#define FILE_MTL_GA_UNUSED                       FILE_NUM( 0x0765, 0x073F )

/* ga_animImages1496 (gacode/4C560.c) */
#define FILE_IMG_GA_ANIM1496_0                   FILE_NUM( 0x0A89, 0x0B42 )
#define FILE_IMG_GA_ANIM1496_1                   FILE_NUM( 0x0A88, 0x0B41 )

/* ga_animImages1528 (gacode/4C560.c) */
#define FILE_IMG_GA_ANIM1528_0                   FILE_NUM( 0x0A87, 0x0B3E )
#define FILE_IMG_GA_ANIM1528_1                   FILE_NUM( 0x0A86, 0x0B3D )

/* ga_animImages1529 (gacode/4C560.c) */
#define FILE_IMG_GA_ANIM1529_0                   FILE_NUM( 0x0A85, 0x0B3F )
#define FILE_IMG_GA_ANIM1529_1                   FILE_NUM( 0x0A84, 0x0B40 )

/* ga_animImages1648 (gacode/4C560.c) */
#define FILE_IMG_GA_ANIM1648_0                   FILE_NUM( 0x085A, 0x0B46 )
#define FILE_IMG_GA_ANIM1648_1                   FILE_NUM( 0x0859, 0x0B44 )
#define FILE_IMG_GA_ANIM1648_2                   FILE_NUM( 0x0858, 0x0B45 )
#define FILE_IMG_GA_ANIM1648_3                   FILE_NUM( 0x0857, 0x0B43 )
#define FILE_IMG_GA_ANIM1648_4                   FILE_NUM( 0x0856, 0x0B47 )

/* ga_animImages1663 (gacode/4C560.c) */
#define FILE_IMG_GA_ANIM1663_0                   FILE_NUM( 0x0932, 0x0B39 )
#define FILE_IMG_GA_ANIM1663_1                   FILE_NUM( 0x0933, 0x0B35 )
#define FILE_IMG_GA_ANIM1663_2                   FILE_NUM( 0x0936, 0x0B36 )
#define FILE_IMG_GA_ANIM1663_3                   FILE_NUM( 0x0935, 0x0B37 )
#define FILE_IMG_GA_ANIM1663_4                   FILE_NUM( 0x0934, 0x0B38 )

/* ga_animImages1664 (gacode/4C560.c) */
#define FILE_IMG_GA_ANIM1664_0                   FILE_NUM( 0x092E, 0x0B3A )
#define FILE_IMG_GA_ANIM1664_1                   FILE_NUM( 0x092F, 0x0B34 )
#define FILE_IMG_GA_ANIM1664_2                   FILE_NUM( 0x0931, 0x0B3B )
#define FILE_IMG_GA_ANIM1664_3                   FILE_NUM( 0x0930, 0x0B3C )

/* ga_flickerImages1903 (gacode/4C560.c) */
#define FILE_IMG_GA_FLICKER1903_0                FILE_NUM( 0x084D, 0x0B56 )
#define FILE_IMG_GA_FLICKER1903_1                FILE_NUM( 0x084E, 0x0B55 )
#define FILE_IMG_GA_FLICKER1903_2                FILE_NUM( 0x084F, 0x0B54 )
#define FILE_IMG_GA_FLICKER1903_3                FILE_NUM( 0x0850, 0x0B53 )

/* ga_flickerImages1904 (gacode/4C560.c) */
#define FILE_IMG_GA_FLICKER1904_0                FILE_NUM( 0x08F9, 0x0B4A )
#define FILE_IMG_GA_FLICKER1904_1                FILE_NUM( 0x08FA, 0x0B49 )
#define FILE_IMG_GA_FLICKER1904_2                FILE_NUM( 0x08FB, 0x0B11 )
#define FILE_IMG_GA_FLICKER1904_3                FILE_NUM( 0x08FC, 0x0B4E )

/* ga_flickerImages1905 (gacode/4C560.c) */
#define FILE_IMG_GA_FLICKER1905_0                FILE_NUM( 0x08F1, 0x0B52 )
#define FILE_IMG_GA_FLICKER1905_1                FILE_NUM( 0x08F2, 0x0B51 )
#define FILE_IMG_GA_FLICKER1905_2                FILE_NUM( 0x08F3, 0x0B50 )
#define FILE_IMG_GA_FLICKER1905_3                FILE_NUM( 0x08F4, 0x0B4F )

/* ga_flickerImages1906 (gacode/4C560.c) */
#define FILE_IMG_GA_FLICKER1906_0                FILE_NUM( 0x08F5, 0x0B48 )
#define FILE_IMG_GA_FLICKER1906_1                FILE_NUM( 0x08F6, 0x0B4D )
#define FILE_IMG_GA_FLICKER1906_2                FILE_NUM( 0x08F7, 0x0B4C )
#define FILE_IMG_GA_FLICKER1906_3                FILE_NUM( 0x08F8, 0x0B4B )

/* ga_lanePaletteImages (gacode/4C560.c) */
#define FILE_IMG_GA_LANE_PALETTE_0               FILE_NUM( 0x0B55, 0x098E )
#define FILE_IMG_GA_LANE_PALETTE_1               FILE_NUM( 0x0B57, 0x098C )
#define FILE_IMG_GA_LANE_PALETTE_2               FILE_NUM( 0x0B56, 0x098D )
#define FILE_IMG_GA_LANE_PALETTE_3               FILE_NUM( 0x0B52, 0x0A1B )
#define FILE_IMG_GA_LANE_PALETTE_4               FILE_NUM( 0x0B54, 0x098F )
#define FILE_IMG_GA_LANE_PALETTE_5               FILE_NUM( 0x0B53, 0x0A06 )
#define FILE_IMG_GA_LANE_PALETTE_6               FILE_NUM( 0x0B4F, 0x0AC6 )
#define FILE_IMG_GA_LANE_PALETTE_7               FILE_NUM( 0x0B51, 0x0A3B )
#define FILE_IMG_GA_LANE_PALETTE_8               FILE_NUM( 0x0B50, 0x0A3C )
#define FILE_IMG_GA_LANE_PALETTE_9               FILE_NUM( 0x0B4C, 0x0AF6 )
#define FILE_IMG_GA_LANE_PALETTE_10              FILE_NUM( 0x0B4E, 0x0AC7 )
#define FILE_IMG_GA_LANE_PALETTE_11              FILE_NUM( 0x0B4D, 0x0AF5 )
#define FILE_IMG_GA_LANE_PALETTE_12              FILE_NUM( 0x0B46, 0x0AF8 )
#define FILE_IMG_GA_LANE_PALETTE_13              FILE_NUM( 0x0B48, 0x0AF7 )
#define FILE_IMG_GA_LANE_PALETTE_14              FILE_NUM( 0x0B47, 0x0987 )
#define FILE_IMG_GA_LANE_PALETTE_15              FILE_NUM( 0x0B42, 0x0B14 )
#define FILE_IMG_GA_LANE_PALETTE_16              FILE_NUM( 0x0B44, 0x0AF9 )
#define FILE_IMG_GA_LANE_PALETTE_17              FILE_NUM( 0x0B43, 0x0B13 )
#define FILE_IMG_GA_LANE_PALETTE_18              FILE_NUM( 0x0B3E, 0x0B1D )
#define FILE_IMG_GA_LANE_PALETTE_19              FILE_NUM( 0x0B40, 0x0B1B )
#define FILE_IMG_GA_LANE_PALETTE_20              FILE_NUM( 0x0B3F, 0x0B1C )
#define FILE_IMG_GA_LANE_PALETTE_21              FILE_NUM( 0x0B3A, 0x0B20 )
#define FILE_IMG_GA_LANE_PALETTE_22              FILE_NUM( 0x0B3C, 0x0B1E )
#define FILE_IMG_GA_LANE_PALETTE_23              FILE_NUM( 0x0B3B, 0x0B1F )
#define FILE_IMG_GA_LANE_PALETTE_24              FILE_NUM( 0x0B37, 0x0B23 )
#define FILE_IMG_GA_LANE_PALETTE_25              FILE_NUM( 0x0B39, 0x0B21 )
#define FILE_IMG_GA_LANE_PALETTE_26              FILE_NUM( 0x0B38, 0x0B22 )
#define FILE_IMG_GA_LANE_PALETTE_27              FILE_NUM( 0x0B34, 0x0B26 )
#define FILE_IMG_GA_LANE_PALETTE_28              FILE_NUM( 0x0B36, 0x0B24 )
#define FILE_IMG_GA_LANE_PALETTE_29              FILE_NUM( 0x0B35, 0x0B25 )
#define FILE_IMG_GA_LANE_PALETTE_30              FILE_NUM( 0x0B30, 0x0B29 )
#define FILE_IMG_GA_LANE_PALETTE_31              FILE_NUM( 0x0B32, 0x0B27 )
#define FILE_IMG_GA_LANE_PALETTE_32              FILE_NUM( 0x0B31, 0x0B28 )

/* ga_calloutImages (gacode/data.c) */
#define FILE_IMG_GA_CALLOUT_0                    FILE_NUM( 0x0862, 0x096C )
#define FILE_IMG_GA_CALLOUT_1                    FILE_NUM( 0x0860, 0x096D )
#define FILE_IMG_GA_CALLOUT_2                    FILE_NUM( 0x0A18, 0x0966 )
#define FILE_IMG_GA_CALLOUT_3                    FILE_NUM( 0x085E, 0x096E )
#define FILE_IMG_GA_CALLOUT_4                    FILE_NUM( 0x0A6F, 0x0964 )
#define FILE_IMG_GA_CALLOUT_5                    FILE_NUM( 0x0855, 0x096F )
#define FILE_IMG_GA_CALLOUT_6                    FILE_NUM( 0x0B2B, 0x095E )
#define FILE_IMG_GA_CALLOUT_7                    FILE_NUM( 0x0B2A, 0x095F )
#define FILE_IMG_GA_CALLOUT_8                    FILE_NUM( 0x0B29, 0x0960 )
#define FILE_IMG_GA_CALLOUT_9                    FILE_NUM( 0x0B28, 0x0961 )
#define FILE_IMG_GA_CALLOUT_10                   FILE_NUM( 0x0B27, 0x0962 )
#define FILE_IMG_GA_CALLOUT_11                   FILE_NUM( 0x0B26, 0x0963 )
#define FILE_IMG_GA_CALLOUT_12                   FILE_NUM( 0x0B45, 0x0922 )
#define FILE_IMG_GA_CALLOUT_13                   FILE_NUM( 0x0B41, 0x0923 )
#define FILE_IMG_GA_CALLOUT_14                   FILE_NUM( 0x0B3D, 0x095D )
#define FILE_IMG_GA_CALLOUT_15                   FILE_NUM( 0x0ADA, 0x09A7 )
#define FILE_IMG_GA_CALLOUT_16                   FILE_NUM( 0x0AD9, 0x09A8 )
#define FILE_IMG_GA_CALLOUT_17                   FILE_NUM( 0x0AD7, 0x09AA )
#define FILE_IMG_GA_CALLOUT_18                   FILE_NUM( 0x0AD8, 0x09A9 )
#define FILE_IMG_GA_CALLOUT_19                   FILE_NUM( 0x0AD6, 0x09A6 )
#define FILE_IMG_GA_CALLOUT_20                   FILE_NUM( 0x0AD5, 0x0B0A )
#define FILE_IMG_GA_CALLOUT_21                   FILE_NUM( 0x0AD4, 0x0B0B )
#define FILE_IMG_GA_CALLOUT_22                   FILE_NUM( 0x0AE2, 0x09A3 )
#define FILE_IMG_GA_CALLOUT_23                   FILE_NUM( 0x08A1, 0x0988 )
#define FILE_IMG_GA_CALLOUT_24                   FILE_NUM( 0x0AE1, 0x09A4 )
#define FILE_IMG_GA_CALLOUT_25                   FILE_NUM( 0x0A6C, 0x09A5 )
#define FILE_IMG_GA_CALLOUT_26                   FILE_NUM( 0x0894, 0x0989 )
#define FILE_IMG_GA_CALLOUT_27                   FILE_NUM( 0x0893, 0x098A )
#define FILE_IMG_GA_CALLOUT_28                   FILE_NUM( 0x0892, 0x098B )
#define FILE_MDL_GA_CALLOUT                      FILE_NUM( 0x090D, 0x0967 )

/* ga_characterFiles (gacode/data.c) */
#define FILE_ANIM_GA_CHARACTER_0                 FILE_NUM( 0x07D6, 0x07B6 )
#define FILE_ANIM_GA_CHARACTER_1                 FILE_NUM( 0x07FE, 0x07D9 )
#define FILE_ANIM_GA_CHARACTER_2                 FILE_NUM( 0x07D5, 0x07DE )
#define FILE_ANIM_GA_CHARACTER_3                 FILE_NUM( 0x07D7, 0x07DC )
#define FILE_ANIM_GA_CHARACTER_4                 FILE_NUM( 0x07D9, 0x07DD )
#define FILE_ANIM_GA_CHARACTER_5                 FILE_NUM( 0x07DF, 0x07D3 )
#define FILE_ANIM_GA_CHARACTER_6                 FILE_NUM( 0x07DE, 0x07CE )
#define FILE_ANIM_GA_CHARACTER_7                 FILE_NUM( 0x07DD, 0x07CF )
#define FILE_ANIM_GA_CHARACTER_8                 FILE_NUM( 0x07E0, 0x07CD )
#define FILE_ANIM_GA_CHARACTER_9                 FILE_NUM( 0x07DA, 0x07D0 )
#define FILE_ANIM_GA_CHARACTER_10                FILE_NUM( 0x07E1, 0x07D1 )
#define FILE_ANIM_GA_CHARACTER_11                FILE_NUM( 0x07FB, 0x07B0 )
#define FILE_ANIM_GA_CHARACTER_12                FILE_NUM( 0x07F7, 0x07D6 )
#define FILE_ANIM_GA_CHARACTER_13                FILE_NUM( 0x07F6, 0x07D4 )
#define FILE_ANIM_GA_CHARACTER_14                FILE_NUM( 0x07F8, 0x07D5 )
#define FILE_ANIM_GA_CHARACTER_15                FILE_NUM( 0x07F5, 0x07DF )
#define FILE_ANIM_GA_CHARACTER_16                FILE_NUM( 0x07FA, 0x07E0 )
#define FILE_ANIM_GA_CHARACTER_17                FILE_NUM( 0x07EF, 0x07C7 )
#define FILE_ANIM_GA_CHARACTER_18                FILE_NUM( 0x07ED, 0x07E3 )
#define FILE_ANIM_GA_CHARACTER_19                FILE_NUM( 0x07EC, 0x07E1 )
#define FILE_ANIM_GA_CHARACTER_20                FILE_NUM( 0x07EE, 0x07E2 )
#define FILE_ANIM_GA_CHARACTER_21                FILE_NUM( 0x07F1, 0x07E4 )
#define FILE_ANIM_GA_CHARACTER_22                FILE_NUM( 0x07B6, 0x07F2 )
#define FILE_ANIM_GA_CHARACTER_23                FILE_NUM( 0x07B5, 0x07F0 )
#define FILE_ANIM_GA_CHARACTER_24                FILE_NUM( 0x07B4, 0x07ED )
#define FILE_ANIM_GA_CHARACTER_25                FILE_NUM( 0x07B7, 0x07EE )
#define FILE_ANIM_GA_CHARACTER_26                FILE_NUM( 0x07B2, 0x07EF )
#define FILE_ANIM_GA_CHARACTER_27                FILE_NUM( 0x07B8, 0x07EC )
#define FILE_ANIM_GA_CHARACTER_28                FILE_NUM( 0x07CB, 0x07F9 )
#define FILE_ANIM_GA_CHARACTER_29                FILE_NUM( 0x07CA, 0x07D7 )
#define FILE_ANIM_GA_CHARACTER_30                FILE_NUM( 0x07C9, 0x07D8 )
#define FILE_ANIM_GA_CHARACTER_31                FILE_NUM( 0x07CC, 0x07DB )
#define FILE_ANIM_GA_CHARACTER_32                FILE_NUM( 0x07E9, 0x07CC )
#define FILE_ANIM_GA_CHARACTER_33                FILE_NUM( 0x07E7, 0x07E8 )
#define FILE_ANIM_GA_CHARACTER_34                FILE_NUM( 0x07E6, 0x07E9 )
#define FILE_ANIM_GA_CHARACTER_35                FILE_NUM( 0x07E8, 0x07E7 )
#define FILE_ANIM_GA_CHARACTER_36                FILE_NUM( 0x07EB, 0x07EA )
#define FILE_ANIM_GA_CHARACTER_37                FILE_NUM( 0x07C5, 0x07F8 )
#define FILE_ANIM_GA_CHARACTER_38                FILE_NUM( 0x07C4, 0x07F5 )
#define FILE_ANIM_GA_CHARACTER_39                FILE_NUM( 0x07C3, 0x07F3 )
#define FILE_ANIM_GA_CHARACTER_40                FILE_NUM( 0x07C6, 0x07F6 )
#define FILE_ANIM_GA_CHARACTER_41                FILE_NUM( 0x07C1, 0x07F4 )
#define FILE_MDL_GA_CHARACTER_0                  FILE_NUM( 0x04E0, 0x05E5 )
#define FILE_MDL_GA_CHARACTER_1                  FILE_NUM( 0x06DC, 0x0082 )
#define FILE_MDL_GA_CHARACTER_2                  FILE_NUM( 0x05BE, 0x0558 )
#define FILE_MDL_GA_CHARACTER_3                  FILE_NUM( 0x013A, 0x0687 )
#define FILE_MDL_GA_CHARACTER_4                  FILE_NUM( 0x02AA, 0x0614 )
#define FILE_MDL_GA_CHARACTER_5                  FILE_NUM( 0x0590, 0x059F )
#define FILE_MDL_GA_CHARACTER_6                  FILE_NUM( 0x0238, 0x06B4 )

/* ga_followCamPaths (gacode/data.c) */
#define FILE_CAM_GA_FOLLOW_0                     FILE_NUM( 0x0836, 0x0803 )
#define FILE_CAM_GA_FOLLOW_1                     FILE_NUM( 0x0835, 0x0804 )
#define FILE_CAM_GA_FOLLOW_2                     FILE_NUM( 0x0834, 0x0805 )
#define FILE_CAM_GA_FOLLOW_3                     FILE_NUM( 0x0833, 0x0806 )
#define FILE_CAM_GA_FOLLOW_4                     FILE_NUM( 0x0832, 0x0807 )
#define FILE_CAM_GA_FOLLOW_5                     FILE_NUM( 0x0831, 0x0808 )
#define FILE_CAM_GA_FOLLOW_6                     FILE_NUM( 0x0830, 0x0813 )
#define FILE_CAM_GA_FOLLOW_7                     FILE_NUM( 0x082F, 0x082D )
#define FILE_CAM_GA_FOLLOW_8                     FILE_NUM( 0x082E, 0x082C )
#define FILE_CAM_GA_FOLLOW_9                     FILE_NUM( 0x082D, 0x0842 )

/* ga_laneCamPaths (gacode/data.c) */
#define FILE_CAM_GA_LANE_0                       FILE_NUM( 0x0845, 0x0843 )
#define FILE_CAM_GA_LANE_1                       FILE_NUM( 0x0843, 0x0845 )
#define FILE_CAM_GA_LANE_2                       FILE_NUM( 0x0842, 0x0846 )
#define FILE_CAM_GA_LANE_3                       FILE_NUM( 0x0841, 0x0847 )

/* ga_panelImages (gacode/data.c) */
#define FILE_IMG_GA_PANEL_0                      FILE_NUM( 0x0B02, 0x0B2A )
#define FILE_IMG_GA_PANEL_1                      FILE_NUM( 0x0B01, 0x084E )
#define FILE_IMG_GA_PANEL_2                      FILE_NUM( 0x0B00, 0x0B2B )
#define FILE_IMG_GA_PANEL_3                      FILE_NUM( 0x0AFF, 0x0B2C )
#define FILE_IMG_GA_PANEL_4                      FILE_NUM( 0x0AFE, 0x0B2D )
#define FILE_IMG_GA_PANEL_5                      FILE_NUM( 0x0AFD, 0x0B2E )
#define FILE_IMG_GA_PANEL_6                      FILE_NUM( 0x0AFC, 0x0B2F )
#define FILE_IMG_GA_PANEL_7                      FILE_NUM( 0x0AFB, 0x0B30 )
#define FILE_IMG_GA_PANEL_8                      FILE_NUM( 0x0AFA, 0x0B31 )
#define FILE_IMG_GA_PANEL_9                      FILE_NUM( 0x0AF9, 0x0B32 )
#define FILE_IMG_GA_PANEL_10                     FILE_NUM( 0x0AF8, 0x0B33 )
#define FILE_IMG_GA_PANEL_11                     FILE_NUM( 0x0A2A, 0x09A2 )
#define FILE_IMG_GA_PANEL_12                     FILE_NUM( 0x0A29, 0x0970 )
#define FILE_IMG_GA_PANEL_13                     FILE_NUM( 0x0A28, 0x0971 )
#define FILE_IMG_GA_PANEL_14                     FILE_NUM( 0x0A27, 0x0972 )
#define FILE_IMG_GA_PANEL_15                     FILE_NUM( 0x0A26, 0x0973 )
#define FILE_IMG_GA_PANEL_16                     FILE_NUM( 0x0A25, 0x0974 )
#define FILE_IMG_GA_PANEL_17                     FILE_NUM( 0x0A24, 0x0975 )
#define FILE_IMG_GA_PANEL_18                     FILE_NUM( 0x0A23, 0x0976 )
#define FILE_IMG_GA_PANEL_19                     FILE_NUM( 0x0A22, 0x0977 )

/* ga_parStageImages (gacode/data.c) */
#define FILE_IMG_GA_PAR_STAGE_0                  FILE_NUM( 0x0A35, 0x0997 )
#define FILE_IMG_GA_PAR_STAGE_1                  FILE_NUM( 0x0A34, 0x0998 )
#define FILE_IMG_GA_PAR_STAGE_2                  FILE_NUM( 0x0A32, 0x099A )
#define FILE_IMG_GA_PAR_STAGE_3                  FILE_NUM( 0x0A2F, 0x099D )
#define FILE_IMG_GA_PAR_STAGE_4                  FILE_NUM( 0x0A31, 0x099B )
#define FILE_IMG_GA_PAR_STAGE_5                  FILE_NUM( 0x0A2E, 0x099E )
#define FILE_IMG_GA_PAR_STAGE_6                  FILE_NUM( 0x0A33, 0x0999 )
#define FILE_IMG_GA_PAR_STAGE_7                  FILE_NUM( 0x0A30, 0x099C )

/* ga_setupPinSets (gacode/data.c) */
#define FILE_IMG_GA_SETUP_PIN_SETS_0             FILE_NUM( 0x0ACE, 0x09AF )
#define FILE_IMG_GA_SETUP_PIN_SETS_1             FILE_NUM( 0x0AD1, 0x09AC )
#define FILE_IMG_GA_SETUP_PIN_SETS_2             FILE_NUM( 0x0ACF, 0x09AE )
#define FILE_IMG_GA_SETUP_PIN_SETS_3             FILE_NUM( 0x0AC9, 0x09B5 )
#define FILE_IMG_GA_SETUP_PIN_SETS_4             FILE_NUM( 0x0ACD, 0x09B0 )
#define FILE_IMG_GA_SETUP_PIN_SETS_5             FILE_NUM( 0x0AC5, 0x09B9 )
#define FILE_IMG_GA_SETUP_PIN_SETS_6             FILE_NUM( 0x0AD0, 0x09AD )
#define FILE_IMG_GA_SETUP_PIN_SETS_7             FILE_NUM( 0x0AC6, 0x09B8 )
#define FILE_IMG_GA_SETUP_PIN_SETS_8             FILE_NUM( 0x0AC8, 0x09B6 )
#define FILE_IMG_GA_SETUP_PIN_SETS_9             FILE_NUM( 0x0AD2, 0x09AB )
#define FILE_IMG_GA_SETUP_PIN_SETS_10            FILE_NUM( 0x0AC7, 0x09B7 )
#define FILE_IMG_GA_SETUP_PIN_SETS_11            FILE_NUM( 0x0ACA, 0x09B3 )
#define FILE_IMG_GA_SETUP_PIN_SETS_12            FILE_NUM( 0x0ACB, 0x09B2 )
#define FILE_IMG_GA_SETUP_PIN_SETS_13            FILE_NUM( 0x0ACC, 0x09B1 )

/* ga_spinImageIds (gacode/data.c) */
#define FILE_IMG_GA_SPIN_0                       FILE_NUM( 0x0AF2, 0x0877 )
#define FILE_IMG_GA_SPIN_1                       FILE_NUM( 0x0AF1, 0x0878 )
#define FILE_IMG_GA_SPIN_2                       FILE_NUM( 0x0AF0, 0x0879 )
#define FILE_IMG_GA_SPIN_3                       FILE_NUM( 0x0AEF, 0x087A )
#define FILE_IMG_GA_SPIN_4                       FILE_NUM( 0x0AEE, 0x087B )
#define FILE_IMG_GA_SPIN_5                       FILE_NUM( 0x0AED, 0x087C )
#define FILE_IMG_GA_SPIN_6                       FILE_NUM( 0x0AEC, 0x087D )
#define FILE_IMG_GA_SPIN_7                       FILE_NUM( 0x0AEB, 0x087E )
#define FILE_IMG_GA_SPIN_8                       FILE_NUM( 0x0AEA, 0x087F )
#define FILE_IMG_GA_SPIN_9                       FILE_NUM( 0x0AE9, 0x0880 )
#define FILE_IMG_GA_SPIN_10                      FILE_NUM( 0x0AE8, 0x0881 )
#define FILE_IMG_GA_SPIN_11                      FILE_NUM( 0x0AE7, 0x0882 )

/* ga_stageScene0 (gacode/data.c) */
#define FILE_ANIM_GA_STAGE_SCENE0_0              FILE_NUM( 0x07BE, 0x07BD )
#define FILE_ANIM_GA_STAGE_SCENE0_1              FILE_NUM( 0x07BD, 0x07BE )
#define FILE_ANIM_GA_STAGE_SCENE0_2              FILE_NUM( 0x07B9, 0x07B3 )
#define FILE_ANIM_GA_STAGE_SCENE0_3              FILE_NUM( 0x07BA, 0x07BF )
#define FILE_ANIM_GA_STAGE_SCENE0_4              FILE_NUM( 0x07BC, 0x07AF )
#define FILE_CAM_GA_STAGE_SCENE0                 FILE_NUM( 0x0808, 0x0826 )
#define FILE_MDL_GA_STAGE_SCENE0_0               FILE_NUM( 0x01AE, 0x028E )
#define FILE_MDL_GA_STAGE_SCENE0_1               FILE_NUM( 0x01A0, 0x0299 )
#define FILE_MDL_GA_STAGE_SCENE0_2               FILE_NUM( 0x0171, 0x04CF )
#define FILE_MDL_GA_STAGE_SCENE0_3               FILE_NUM( 0x0181, 0x0723 )
#define FILE_MDL_GA_STAGE_SCENE0_4               FILE_NUM( 0x016A, 0x02C1 )
#define FILE_MDL_GA_STAGE_SCENE0_5               FILE_NUM( 0x06F9, 0x0027 )
#define FILE_MDL_GA_STAGE_SCENE0_6               FILE_NUM( 0x06E8, 0x002E )
#define FILE_MDL_GA_STAGE_SCENE0_7               FILE_NUM( 0x040C, 0x015B )
#define FILE_MDL_GA_STAGE_SCENE0_8               FILE_NUM( 0x0707, 0x000E )
#define FILE_MDL_GA_STAGE_SCENE0_9               FILE_NUM( 0x0006, 0x052B )
#define FILE_MDL_GA_STAGE_SCENE0_10              FILE_NUM( 0x06FA, 0x0016 )
#define FILE_MDL_GA_STAGE_SCENE0_11              FILE_NUM( 0x00FD, 0x02CB )
#define FILE_MDL_GA_STAGE_SCENE0_12              FILE_NUM( 0x0179, 0x047A )
#define FILE_MDL_GA_STAGE_SCENE0_13              FILE_NUM( 0x000B, 0x03A9 )
#define FILE_MDL_GA_STAGE_SCENE0_14              FILE_NUM( 0x068B, 0x0728 )

/* ga_stageScene1 (gacode/data.c) */
#define FILE_ANIM_GA_STAGE_SCENE1_0              FILE_NUM( 0x07E2, 0x07B4 )
#define FILE_ANIM_GA_STAGE_SCENE1_1              FILE_NUM( 0x07E4, 0x07B1 )
#define FILE_ANIM_GA_STAGE_SCENE1_2              FILE_NUM( 0x07E3, 0x07B2 )
#define FILE_CAM_GA_STAGE_SCENE1                 FILE_NUM( 0x0823, 0x0815 )
#define FILE_MDL_GA_STAGE_SCENE1_0               FILE_NUM( 0x0526, 0x00EA )
#define FILE_MDL_GA_STAGE_SCENE1_1               FILE_NUM( 0x054E, 0x008B )
#define FILE_MDL_GA_STAGE_SCENE1_2               FILE_NUM( 0x0547, 0x0092 )
#define FILE_MDL_GA_STAGE_SCENE1_3               FILE_NUM( 0x0535, 0x009D )
#define FILE_MDL_GA_STAGE_SCENE1_4               FILE_NUM( 0x053E, 0x03AF )
#define FILE_MDL_GA_STAGE_SCENE1_5               FILE_NUM( 0x052E, 0x009F )
#define FILE_MDL_GA_STAGE_SCENE1_6               FILE_NUM( 0x052B, 0x00A4 )
#define FILE_MDL_GA_STAGE_SCENE1_7               FILE_NUM( 0x0538, 0x0096 )
#define FILE_MDL_GA_STAGE_SCENE1_8               FILE_NUM( 0x026F, 0x0791 )

/* ga_stageScene2 (gacode/data.c) */
#define FILE_ANIM_GA_STAGE_SCENE2_0              FILE_NUM( 0x07F3, 0x07C4 )
#define FILE_ANIM_GA_STAGE_SCENE2_1              FILE_NUM( 0x07F4, 0x07C3 )
#define FILE_ANIM_GA_STAGE_SCENE2_2              FILE_NUM( 0x07F2, 0x07C5 )
#define FILE_CAM_GA_STAGE_SCENE2                 FILE_NUM( 0x0829, 0x082F )
#define FILE_MDL_GA_STAGE_SCENE2_0               FILE_NUM( 0x05FB, 0x045D )
#define FILE_MDL_GA_STAGE_SCENE2_1               FILE_NUM( 0x0686, 0x043E )
#define FILE_MDL_GA_STAGE_SCENE2_2               FILE_NUM( 0x05DC, 0x046D )
#define FILE_MDL_GA_STAGE_SCENE2_3               FILE_NUM( 0x05CB, 0x0476 )
#define FILE_MDL_GA_STAGE_SCENE2_4               FILE_NUM( 0x05C2, 0x0796 )

/* ga_stageScene3 (gacode/data.c) */
#define FILE_ANIM_GA_STAGE_SCENE3_0              FILE_NUM( 0x07C0, 0x07BA )
#define FILE_ANIM_GA_STAGE_SCENE3_1              FILE_NUM( 0x07C7, 0x07B5 )
#define FILE_CAM_GA_STAGE_SCENE3                 FILE_NUM( 0x080A, 0x0824 )
#define FILE_MDL_GA_STAGE_SCENE3_0               FILE_NUM( 0x01C3, 0x026E )
#define FILE_MDL_GA_STAGE_SCENE3_1               FILE_NUM( 0x01FB, 0x0255 )
#define FILE_MDL_GA_STAGE_SCENE3_2               FILE_NUM( 0x026A, 0x022D )
#define FILE_MDL_GA_STAGE_SCENE3_3               FILE_NUM( 0x01D1, 0x0760 )
#define FILE_MDL_GA_STAGE_SCENE3_4               FILE_NUM( 0x01E1, 0x0752 )
#define FILE_MDL_GA_STAGE_SCENE3_5               FILE_NUM( 0x01DC, 0x025F )
#define FILE_MDL_GA_STAGE_SCENE3_6               FILE_NUM( 0x0249, 0x023A )
#define FILE_MDL_GA_STAGE_SCENE3_7               FILE_NUM( 0x023E, 0x07AD )
#define FILE_MDL_GA_STAGE_SCENE3_8               FILE_NUM( 0x024F, 0x07A8 )
#define FILE_MDL_GA_STAGE_SCENE3_9               FILE_NUM( 0x01B4, 0x079A )

/* ga_stageScene4 (gacode/data.c) */
#define FILE_ANIM_GA_STAGE_SCENE4_0              FILE_NUM( 0x07CD, 0x07FA )
#define FILE_ANIM_GA_STAGE_SCENE4_1              FILE_NUM( 0x07CE, 0x07FB )
#define FILE_CAM_GA_STAGE_SCENE4                 FILE_NUM( 0x0813, 0x083B )
#define FILE_MDL_GA_STAGE_SCENE4_0               FILE_NUM( 0x02E4, 0x0709 )
#define FILE_MDL_GA_STAGE_SCENE4_1               FILE_NUM( 0x030B, 0x06D6 )
#define FILE_MDL_GA_STAGE_SCENE4_2               FILE_NUM( 0x02F8, 0x06EA )
#define FILE_MDL_GA_STAGE_SCENE4_3               FILE_NUM( 0x031F, 0x04D4 )
#define FILE_MDL_GA_STAGE_SCENE4_4               FILE_NUM( 0x0322, 0x04D7 )
#define FILE_MDL_GA_STAGE_SCENE4_5               FILE_NUM( 0x031A, 0x06C3 )
#define FILE_MDL_GA_STAGE_SCENE4_6               FILE_NUM( 0x0410, 0x0162 )

/* ga_stageScene5 (gacode/data.c) */
#define FILE_ANIM_GA_STAGE_SCENE5_0              FILE_NUM( 0x07FD, 0x07C6 )
#define FILE_ANIM_GA_STAGE_SCENE5_1              FILE_NUM( 0x07FC, 0x07FE )
#define FILE_CAM_GA_STAGE_SCENE5                 FILE_NUM( 0x084A, 0x0834 )
#define FILE_MDL_GA_STAGE_SCENE5_0               FILE_NUM( 0x07AD, 0x04BD )
#define FILE_MDL_GA_STAGE_SCENE5_1               FILE_NUM( 0x0798, 0x04FC )
#define FILE_MDL_GA_STAGE_SCENE5_2               FILE_NUM( 0x0738, 0x04A8 )
#define FILE_MDL_GA_STAGE_SCENE5_3               FILE_NUM( 0x074E, 0x04C8 )
#define FILE_MDL_GA_STAGE_SCENE5_4               FILE_NUM( 0x0743, 0x050D )
#define FILE_MDL_GA_STAGE_SCENE5_5               FILE_NUM( 0x0725, 0x0525 )
#define FILE_MDL_GA_STAGE_SCENE5_6               FILE_NUM( 0x0773, 0x074D )
#define FILE_MDL_GA_STAGE_SCENE5_7               FILE_NUM( 0x02C4, 0x07A2 )

/* ga_stageScene6 (gacode/data.c) */
#define FILE_ANIM_GA_STAGE_SCENE6_0              FILE_NUM( 0x07D0, 0x07B9 )
#define FILE_ANIM_GA_STAGE_SCENE6_1              FILE_NUM( 0x07D2, 0x07B8 )
#define FILE_ANIM_GA_STAGE_SCENE6_2              FILE_NUM( 0x07D3, 0x07C8 )
#define FILE_CAM_GA_STAGE_SCENE6                 FILE_NUM( 0x0815, 0x081E )
#define FILE_MDL_GA_STAGE_SCENE6_0               FILE_NUM( 0x037B, 0x01CE )
#define FILE_MDL_GA_STAGE_SCENE6_1               FILE_NUM( 0x0378, 0x01F9 )
#define FILE_MDL_GA_STAGE_SCENE6_2               FILE_NUM( 0x03B5, 0x01C7 )
#define FILE_MDL_GA_STAGE_SCENE6_3               FILE_NUM( 0x03DC, 0x070F )
#define FILE_MDL_GA_STAGE_SCENE6_4               FILE_NUM( 0x0385, 0x0713 )
#define FILE_MDL_GA_STAGE_SCENE6_5               FILE_NUM( 0x037E, 0x01CA )
#define FILE_MDL_GA_STAGE_SCENE6_6               FILE_NUM( 0x03B9, 0x0198 )
#define FILE_MDL_GA_STAGE_SCENE6_7               FILE_NUM( 0x0382, 0x0716 )
#define FILE_MDL_GA_STAGE_SCENE6_8               FILE_NUM( 0x03D6, 0x055D )
#define FILE_MDL_GA_STAGE_SCENE6_9               FILE_NUM( 0x03D1, 0x018A )
#define FILE_MDL_GA_STAGE_SCENE6_10              FILE_NUM( 0x03F7, 0x0495 )
#define FILE_MDL_GA_STAGE_SCENE6_11              FILE_NUM( 0x034D, 0x079E )

/* ga_stageScene7 (gacode/data.c) */
#define FILE_MDL_GA_STAGE_SCENE7                 FILE_NUM( 0x00AF, 0x0101 )

/* ga_stages (gacode/data.c) */
#define FILE_GRID_GA_STAGES_0                    FILE_NUM( 0x0B5C, 0x0B69 )
#define FILE_GRID_GA_STAGES_1                    FILE_NUM( 0x0B5D, 0x0B68 )
#define FILE_GRID_GA_STAGES_2                    FILE_NUM( 0x0B5E, 0x0B67 )
#define FILE_GRID_GA_STAGES_3                    FILE_NUM( 0x0B5B, 0x0B6A )

/* ga_throwCamPaths (gacode/data.c) */
#define FILE_CAM_GA_THROW_0                      FILE_NUM( 0x0840, 0x0811 )
#define FILE_CAM_GA_THROW_1                      FILE_NUM( 0x083F, 0x080B )
#define FILE_CAM_GA_THROW_2                      FILE_NUM( 0x083E, 0x080C )
#define FILE_CAM_GA_THROW_3                      FILE_NUM( 0x083D, 0x080D )
#define FILE_CAM_GA_THROW_4                      FILE_NUM( 0x083C, 0x080E )

/* ga_throwCamPathsLate (gacode/data.c) */
#define FILE_CAM_GA_THROW_LATE_0                 FILE_NUM( 0x083B, 0x0841 )
#define FILE_CAM_GA_THROW_LATE_1                 FILE_NUM( 0x083A, 0x080F )
#define FILE_CAM_GA_THROW_LATE_2                 FILE_NUM( 0x0839, 0x0810 )
#define FILE_CAM_GA_THROW_LATE_3                 FILE_NUM( 0x0838, 0x080A )
#define FILE_CAM_GA_THROW_LATE_4                 FILE_NUM( 0x0837, 0x0812 )

/* gs_modeBlink (gscode/59490.c) */
#define FILE_IMG_GS_MODE_BLINK_0                 FILE_NUM( 0x09A6, 0x0A91 )
#define FILE_IMG_GS_MODE_BLINK_1                 FILE_NUM( 0x09A5, 0x0A92 )
#define FILE_IMG_GS_MODE_BLINK_2                 FILE_NUM( 0x09A4, 0x0A90 )
#define FILE_IMG_GS_MODE_BLINK_3                 FILE_NUM( 0x09A3, 0x0A94 )
#define FILE_IMG_GS_MODE_BLINK_4                 FILE_NUM( 0x09A2, 0x0A95 )
#define FILE_IMG_GS_MODE_BLINK_5                 FILE_NUM( 0x097C, 0x0ABB )
#define FILE_IMG_GS_MODE_BLINK_6                 FILE_NUM( 0x097B, 0x0ABC )
#define FILE_IMG_GS_MODE_BLINK_7                 FILE_NUM( 0x097A, 0x0ABD )
#define FILE_IMG_GS_MODE_BLINK_8                 FILE_NUM( 0x0979, 0x0ABA )
#define FILE_IMG_GS_MODE_BLINK_9                 FILE_NUM( 0x0978, 0x0ABF )
#define FILE_IMG_GS_MODE_BLINK_10                FILE_NUM( 0x098E, 0x0AA9 )
#define FILE_IMG_GS_MODE_BLINK_11                FILE_NUM( 0x098D, 0x0AAA )
#define FILE_IMG_GS_MODE_BLINK_12                FILE_NUM( 0x098C, 0x0AAB )
#define FILE_IMG_GS_MODE_BLINK_13                FILE_NUM( 0x098B, 0x0AA8 )
#define FILE_IMG_GS_MODE_BLINK_14                FILE_NUM( 0x098A, 0x0AAD )
#define FILE_IMG_GS_MODE_BLINK_15                FILE_NUM( 0x099A, 0x0A9D )
#define FILE_IMG_GS_MODE_BLINK_16                FILE_NUM( 0x0999, 0x0A9C )
#define FILE_IMG_GS_MODE_BLINK_17                FILE_NUM( 0x0998, 0x0A9F )
#define FILE_IMG_GS_MODE_BLINK_18                FILE_NUM( 0x0997, 0x0AA0 )
#define FILE_IMG_GS_MODE_BLINK_19                FILE_NUM( 0x0996, 0x0AA1 )
#define FILE_IMG_GS_MODE_BLINK_20                FILE_NUM( 0x0976, 0x0AC1 )
#define FILE_IMG_GS_MODE_BLINK_21                FILE_NUM( 0x0975, 0x0AC0 )
#define FILE_IMG_GS_MODE_BLINK_22                FILE_NUM( 0x0974, 0x0AC3 )
#define FILE_IMG_GS_MODE_BLINK_23                FILE_NUM( 0x0973, 0x0AC4 )
#define FILE_IMG_GS_MODE_BLINK_24                FILE_NUM( 0x0972, 0x0AC5 )

/* gs_modeMenu (gscode/59490.c) */
#define FILE_IMG_GS_MODE_MENU_0                  FILE_NUM( 0x085B, 0x090A )
#define FILE_IMG_GS_MODE_MENU_1                  FILE_NUM( 0x0A45, 0x0A1E )
#define FILE_IMG_GS_MODE_MENU_2                  FILE_NUM( 0x09A7, 0x0A93 )
#define FILE_IMG_GS_MODE_MENU_3                  FILE_NUM( 0x097D, 0x0ABE )
#define FILE_IMG_GS_MODE_MENU_4                  FILE_NUM( 0x098F, 0x0AAC )
#define FILE_IMG_GS_MODE_MENU_5                  FILE_NUM( 0x099B, 0x0A9E )
#define FILE_IMG_GS_MODE_MENU_6                  FILE_NUM( 0x0977, 0x0AC2 )

/* gs_subModeBlink (gscode/59B00.c) */
#define FILE_IMG_GS_SUB_MODE_BLINK_0             FILE_NUM( 0x09AC, 0x0A8B )
#define FILE_IMG_GS_SUB_MODE_BLINK_1             FILE_NUM( 0x09AB, 0x0A84 )
#define FILE_IMG_GS_SUB_MODE_BLINK_2             FILE_NUM( 0x09AA, 0x0A8D )
#define FILE_IMG_GS_SUB_MODE_BLINK_3             FILE_NUM( 0x09A9, 0x0A8E )
#define FILE_IMG_GS_SUB_MODE_BLINK_4             FILE_NUM( 0x09A8, 0x0A8F )
#define FILE_IMG_GS_SUB_MODE_BLINK_5             FILE_NUM( 0x09B7, 0x0A74 )
#define FILE_IMG_GS_SUB_MODE_BLINK_6             FILE_NUM( 0x09B5, 0x0A75 )
#define FILE_IMG_GS_SUB_MODE_BLINK_7             FILE_NUM( 0x09B6, 0x0A76 )
#define FILE_IMG_GS_SUB_MODE_BLINK_8             FILE_NUM( 0x09B4, 0x0A77 )
#define FILE_IMG_GS_SUB_MODE_BLINK_9             FILE_NUM( 0x09C9, 0x0A51 )
#define FILE_IMG_GS_SUB_MODE_BLINK_10            FILE_NUM( 0x09C8, 0x0A50 )
#define FILE_IMG_GS_SUB_MODE_BLINK_11            FILE_NUM( 0x09C7, 0x0A53 )
#define FILE_IMG_GS_SUB_MODE_BLINK_12            FILE_NUM( 0x09C6, 0x0A54 )
#define FILE_IMG_GS_SUB_MODE_BLINK_13            FILE_NUM( 0x09C5, 0x0A55 )

/* gs_subModeMenu (gscode/59B00.c) */
#define FILE_IMG_GS_SUB_MODE_MENU_0              FILE_NUM( 0x0ADC, 0x0A1F )
#define FILE_IMG_GS_SUB_MODE_MENU_1              FILE_NUM( 0x09AD, 0x0A8A )
#define FILE_IMG_GS_SUB_MODE_MENU_2              FILE_NUM( 0x09B8, 0x0A73 )
#define FILE_IMG_GS_SUB_MODE_MENU_3              FILE_NUM( 0x09CA, 0x0A52 )

/* gs_teamSizeBlink (gscode/5A020.c) */
#define FILE_IMG_GS_TEAM_SIZE_BLINK_0            FILE_NUM( 0x0994, 0x0AA3 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_1            FILE_NUM( 0x0993, 0x0AA4 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_2            FILE_NUM( 0x0992, 0x0AA2 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_3            FILE_NUM( 0x0991, 0x0AA6 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_4            FILE_NUM( 0x0990, 0x0AA7 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_5            FILE_NUM( 0x0982, 0x0AB5 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_6            FILE_NUM( 0x0981, 0x0AB4 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_7            FILE_NUM( 0x0980, 0x0AB7 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_8            FILE_NUM( 0x097F, 0x0AB8 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_9            FILE_NUM( 0x097E, 0x0AB9 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_10           FILE_NUM( 0x09BD, 0x0A62 )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_11           FILE_NUM( 0x09BC, 0x0A6A )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_12           FILE_NUM( 0x09BB, 0x0A6B )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_13           FILE_NUM( 0x09BA, 0x0A6C )
#define FILE_IMG_GS_TEAM_SIZE_BLINK_14           FILE_NUM( 0x09B9, 0x0A6D )

/* gs_teamSizeMenu (gscode/5A020.c) */
#define FILE_IMG_GS_TEAM_SIZE_MENU_0             FILE_NUM( 0x0863, 0x0A1C )
#define FILE_IMG_GS_TEAM_SIZE_MENU_1             FILE_NUM( 0x0995, 0x0AA5 )
#define FILE_IMG_GS_TEAM_SIZE_MENU_2             FILE_NUM( 0x0983, 0x0AB6 )
#define FILE_IMG_GS_TEAM_SIZE_MENU_3             FILE_NUM( 0x09BE, 0x0A68 )

/* gs_playersBlink (gscode/5A580.c) */
#define FILE_IMG_GS_PLAYERS_BLINK_0              FILE_NUM( 0x0988, 0x0AAF )
#define FILE_IMG_GS_PLAYERS_BLINK_1              FILE_NUM( 0x0987, 0x0AB0 )
#define FILE_IMG_GS_PLAYERS_BLINK_2              FILE_NUM( 0x0986, 0x0AAE )
#define FILE_IMG_GS_PLAYERS_BLINK_3              FILE_NUM( 0x0985, 0x0AB2 )
#define FILE_IMG_GS_PLAYERS_BLINK_4              FILE_NUM( 0x0984, 0x0AB3 )
#define FILE_IMG_GS_PLAYERS_BLINK_5              FILE_NUM( 0x09B2, 0x0A7F )
#define FILE_IMG_GS_PLAYERS_BLINK_6              FILE_NUM( 0x09B1, 0x0A80 )
#define FILE_IMG_GS_PLAYERS_BLINK_7              FILE_NUM( 0x09B0, 0x0A81 )
#define FILE_IMG_GS_PLAYERS_BLINK_8              FILE_NUM( 0x09AF, 0x0A82 )
#define FILE_IMG_GS_PLAYERS_BLINK_9              FILE_NUM( 0x09AE, 0x0A83 )

/* gs_playersMenu (gscode/5A580.c) */
#define FILE_IMG_GS_PLAYERS_MENU_0               FILE_NUM( 0x0989, 0x0AB1 )
#define FILE_IMG_GS_PLAYERS_MENU_1               FILE_NUM( 0x09B3, 0x0A7E )

/* gs_twoChoiceBlink (gscode/5A990.c) */
#define FILE_IMG_GS_TWO_CHOICE_BLINK_0           FILE_NUM( 0x09A0, 0x0A97 )
#define FILE_IMG_GS_TWO_CHOICE_BLINK_1           FILE_NUM( 0x099F, 0x0A98 )
#define FILE_IMG_GS_TWO_CHOICE_BLINK_2           FILE_NUM( 0x099E, 0x0A99 )
#define FILE_IMG_GS_TWO_CHOICE_BLINK_3           FILE_NUM( 0x099D, 0x0A96 )
#define FILE_IMG_GS_TWO_CHOICE_BLINK_4           FILE_NUM( 0x099C, 0x0A9B )
#define FILE_IMG_GS_TWO_CHOICE_BLINK_5           FILE_NUM( 0x09C3, 0x0A5D )
#define FILE_IMG_GS_TWO_CHOICE_BLINK_6           FILE_NUM( 0x09C2, 0x0A5E )
#define FILE_IMG_GS_TWO_CHOICE_BLINK_7           FILE_NUM( 0x09C1, 0x0A5F )
#define FILE_IMG_GS_TWO_CHOICE_BLINK_8           FILE_NUM( 0x09C0, 0x0A60 )
#define FILE_IMG_GS_TWO_CHOICE_BLINK_9           FILE_NUM( 0x09BF, 0x0A61 )

/* gs_twoChoiceMenu (gscode/5A990.c) */
#define FILE_IMG_GS_TWO_CHOICE_MENU_0            FILE_NUM( 0x09A1, 0x0A9A )
#define FILE_IMG_GS_TWO_CHOICE_MENU_1            FILE_NUM( 0x09C4, 0x0A56 )

/* GS_DrawTintedImage (gscode/5AD50.c) */
#define FILE_IMG_GS_TINTED                       FILE_NUM( 0x0960, 0x08B3 )

/* GS_NameEntry (gscode/5AD50.c) */
#define FILE_IMG_GS_NAME_ENTRY_0                 FILE_NUM( 0x093B, 0x08CE )
#define FILE_IMG_GS_NAME_ENTRY_1                 FILE_NUM( 0x093A, 0x08CF )
#define FILE_IMG_GS_NAME_ENTRY_2                 FILE_NUM( 0x0939, 0x08D0 )
#define FILE_IMG_GS_NAME_ENTRY_3                 FILE_NUM( 0x0938, 0x08D1 )
#define FILE_IMG_GS_NAME_ENTRY_4                 FILE_NUM( 0x093D, 0x08CC )
#define FILE_IMG_GS_NAME_ENTRY_5                 FILE_NUM( 0x093C, 0x08CD )
#define FILE_IMG_GS_NAME_ENTRY_6                 FILE_NUM( 0x0A8C, 0x088B )
#define FILE_IMG_GS_NAME_ENTRY_7                 FILE_NUM( 0x0A8B, 0x088C )
#define FILE_MDL_GS_NAME_ENTRY                   FILE_NUM( 0x0937, 0x08D2 )

/* GS_PlayerSetup (gscode/5AD50.c) */
#define FILE_IMG_GS_PLAYER_SETUP_0               FILE_NUM( 0x0897, 0x08F6 )
#define FILE_IMG_GS_PLAYER_SETUP_1               FILE_NUM( 0x0895, 0x08F8 )
#define FILE_IMG_GS_PLAYER_SETUP_2               FILE_NUM( 0x0896, 0x08F7 )
#define FILE_IMG_GS_PLAYER_SETUP_3               FILE_NUM( 0x08FF, 0x08E7 )
#define FILE_IMG_GS_PLAYER_SETUP_4               FILE_NUM( 0x084C, 0x090E )
#define FILE_IMG_GS_PLAYER_SETUP_5               FILE_NUM( 0x084B, 0x090F )
#define FILE_IMG_GS_PLAYER_SETUP_6               FILE_NUM( 0x0906, 0x08E0 )
#define FILE_IMG_GS_PLAYER_SETUP_7               FILE_NUM( 0x0905, 0x08E1 )
#define FILE_IMG_GS_PLAYER_SETUP_8               FILE_NUM( 0x0904, 0x08E2 )
#define FILE_IMG_GS_PLAYER_SETUP_9               FILE_NUM( 0x0903, 0x08E3 )
#define FILE_IMG_GS_PLAYER_SETUP_10              FILE_NUM( 0x08FD, 0x08E8 )
#define FILE_IMG_GS_PLAYER_SETUP_11              FILE_NUM( 0x0AE4, 0x0885 )
#define FILE_IMG_GS_PLAYER_SETUP_12              FILE_NUM( 0x088E, 0x08FA )
#define FILE_IMG_GS_PLAYER_SETUP_13              FILE_NUM( 0x0AE5, 0x0884 )
#define FILE_IMG_GS_PLAYER_SETUP_14              FILE_NUM( 0x088F, 0x08F9 )
#define FILE_IMG_GS_PLAYER_SETUP_15              FILE_NUM( 0x0AB6, 0x088A )
#define FILE_IMG_GS_PLAYER_SETUP_16              FILE_NUM( 0x0A83, 0x088D )
#define FILE_IMG_GS_PLAYER_SETUP_17              FILE_NUM( 0x0A78, 0x0895 )
#define FILE_IMG_GS_PLAYER_SETUP_18              FILE_NUM( 0x0A77, 0x0896 )
#define FILE_IMG_GS_PLAYER_SETUP_19              FILE_NUM( 0x0A76, 0x0897 )
#define FILE_IMG_GS_PLAYER_SETUP_20              FILE_NUM( 0x09CF, 0x0914 )
#define FILE_IMG_GS_PLAYER_SETUP_21              FILE_NUM( 0x09D0, 0x0990 )
#define FILE_IMG_GS_PLAYER_SETUP_22              FILE_NUM( 0x09D1, 0x096B )
#define FILE_IMG_GS_PLAYER_SETUP_23              FILE_NUM( 0x09D2, 0x0913 )
#define FILE_IMG_GS_PLAYER_SETUP_24              FILE_NUM( 0x09D3, 0x0912 )
#define FILE_IMG_GS_PLAYER_SETUP_25              FILE_NUM( 0x0A5A, 0x0876 )
#define FILE_MDL_GS_PLAYER_SETUP_0               FILE_NUM( 0x0949, 0x08CB )
#define FILE_MDL_GS_PLAYER_SETUP_1               FILE_NUM( 0x093F, 0x0A48 )

/* gs_handicapDigits (gscode/5AD50.c) */
#define FILE_IMG_GS_HANDICAP_DIGITS              FILE_NUM( 0x09DD, 0x0868 )

/* gs_rumbleBlink (gscode/5AD50.c) */
#define FILE_IMG_GS_RUMBLE_BLINK_0               FILE_NUM( 0x08A4, 0x08F3 )
#define FILE_IMG_GS_RUMBLE_BLINK_1               FILE_NUM( 0x08A3, 0x08F4 )

/* gs_setupMenu (gscode/5AD50.c) */
#define FILE_IMG_GS_SETUP_MENU_0                 FILE_NUM( 0x0A59, 0x089E )
#define FILE_IMG_GS_SETUP_MENU_1                 FILE_NUM( 0x0961, 0x08B2 )
#define FILE_IMG_GS_SETUP_MENU_2                 FILE_NUM( 0x0A79, 0x0894 )
#define FILE_IMG_GS_SETUP_MENU_3                 FILE_NUM( 0x088B, 0x08FB )
#define FILE_IMG_GS_SETUP_MENU_4                 FILE_NUM( 0x08A5, 0x08F2 )
#define FILE_IMG_GS_SETUP_MENU_5                 FILE_NUM( 0x0A6A, 0x089B )
#define FILE_IMG_GS_SETUP_MENU_6                 FILE_NUM( 0x0A69, 0x089C )
#define FILE_IMG_GS_SETUP_MENU_7                 FILE_NUM( 0x08D9, 0x08EA )
#define FILE_IMG_GS_SETUP_MENU_8                 FILE_NUM( 0x0910, 0x08DA )
#define FILE_IMG_GS_SETUP_MENU_9                 FILE_NUM( 0x0902, 0x08E4 )
#define FILE_IMG_GS_SETUP_MENU_10                FILE_NUM( 0x08D7, 0x08EC )
#define FILE_IMG_GS_SETUP_MENU_11                FILE_NUM( 0x08D5, 0x08EE )
#define FILE_IMG_GS_SETUP_MENU_12                FILE_NUM( 0x08D3, 0x08F0 )
#define FILE_IMG_GS_SETUP_MENU_13                FILE_NUM( 0x0875, 0x0906 )
#define FILE_IMG_GS_SETUP_MENU_14                FILE_NUM( 0x0A6D, 0x089A )

/* GS_CharacterSelect (gscode/5E2B0.c) */
#define FILE_CAM_GS_CHARACTER_SELECT             FILE_NUM( 0x0825, 0x0838 )

/* gs_markerImages (gscode/5E2B0.c) */
#define FILE_IMG_GS_MARKER_0                     FILE_NUM( 0x0913, 0x0916 )
#define FILE_IMG_GS_MARKER_1                     FILE_NUM( 0x0912, 0x0917 )
#define FILE_IMG_GS_MARKER_2                     FILE_NUM( 0x0911, 0x0918 )

/* gs_modelScene7 (gscode/5E2B0.c) */
#define FILE_ANIM_GS_MODEL_SCENE7_0              FILE_NUM( 0x07AF, 0x07C2 )
#define FILE_ANIM_GS_MODEL_SCENE7_1              FILE_NUM( 0x07B1, 0x07C0 )
#define FILE_CAM_GS_MODEL_SCENE7                 FILE_NUM( 0x0801, 0x082A )
#define FILE_MDL_GS_SCENE7_0                     FILE_NUM( 0x00A8, 0x03A4 )
#define FILE_MDL_GS_SCENE7_1                     FILE_NUM( 0x00C9, 0x02FB )
#define FILE_MDL_GS_SCENE7_2                     FILE_NUM( 0x00F6, 0x02D9 )
#define FILE_MDL_GS_SCENE7_3                     FILE_NUM( 0x00BE, 0x0307 )
#define FILE_MDL_GS_SCENE7_4                     FILE_NUM( 0x00C1, 0x03B2 )

/* gs_nameImages (gscode/5E2B0.c) */
#define FILE_IMG_GS_NAME_0                       FILE_NUM( 0x0919, 0x09F3 )
#define FILE_IMG_GS_NAME_1                       FILE_NUM( 0x0924, 0x09F0 )
#define FILE_IMG_GS_NAME_2                       FILE_NUM( 0x091A, 0x09F2 )
#define FILE_IMG_GS_NAME_3                       FILE_NUM( 0x0918, 0x09F4 )
#define FILE_IMG_GS_NAME_4                       FILE_NUM( 0x0923, 0x09F1 )
#define FILE_IMG_GS_NAME_5                       FILE_NUM( 0x0915, 0x09F7 )
#define FILE_IMG_GS_NAME_6                       FILE_NUM( 0x0917, 0x09F5 )

/* gs_nameItems (gscode/5E2B0.c) */
#define FILE_IMG_GS_NAME_ITEMS_0                 FILE_NUM( 0x0916, 0x09F6 )
#define FILE_IMG_GS_NAME_ITEMS_1                 FILE_NUM( 0x0914, 0x0915 )

/* gs_portraitImages (gscode/5E2B0.c): JP numbers the eight portraits in character order, US in reverse */
#define FILE_IMG_GS_PORTRAIT_IMAGES_0            FILE_NUM( 0x0922, 0x09F8 )
#define FILE_IMG_GS_PORTRAIT_IMAGES_1            FILE_NUM( 0x0921, 0x09F9 )
#define FILE_IMG_GS_PORTRAIT_IMAGES_2            FILE_NUM( 0x0920, 0x09FA )
#define FILE_IMG_GS_PORTRAIT_IMAGES_3            FILE_NUM( 0x091F, 0x09FB )
#define FILE_IMG_GS_PORTRAIT_IMAGES_4            FILE_NUM( 0x091E, 0x09FC )
#define FILE_IMG_GS_PORTRAIT_IMAGES_5            FILE_NUM( 0x091D, 0x09FD )
#define FILE_IMG_GS_PORTRAIT_IMAGES_6            FILE_NUM( 0x091C, 0x09FE )
#define FILE_IMG_GS_PORTRAIT_IMAGES_7            FILE_NUM( 0x091B, 0x09FF )

/* gs_selectItems (gscode/5E2B0.c) */
#define FILE_IMG_GS_SELECT_ITEMS_0               FILE_NUM( 0x092C, 0x09CE )

/* GS_TeamSelect (gscode/5EC00.c) */
#define FILE_IMG_GS_TEAM_SELECT_0                FILE_NUM( 0x08CF, 0x09E2 )
#define FILE_IMG_GS_TEAM_SELECT_1                FILE_NUM( 0x08D0, 0x09D1 )
#define FILE_IMG_GS_TEAM_SELECT_2                FILE_NUM( 0x08BC, 0x09DB )

/* gs_cpuNameImages (gscode/5EC00.c): JP numbers them in player order, US in reverse */
#define FILE_IMG_GS_CPU_NAME_IMAGES_0            FILE_NUM( 0x08CD, 0x09D2 )
#define FILE_IMG_GS_CPU_NAME_IMAGES_1            FILE_NUM( 0x08CC, 0x09D3 )
#define FILE_IMG_GS_CPU_NAME_IMAGES_2            FILE_NUM( 0x08CB, 0x09D4 )
#define FILE_IMG_GS_CPU_NAME_IMAGES_3            FILE_NUM( 0x08CA, 0x09D5 )

/* gs_cursorImages (gscode/5EC00.c) */
#define FILE_IMG_GS_CURSOR_0                     FILE_NUM( 0x08B3, 0x0A05 )
#define FILE_IMG_GS_CURSOR_1                     FILE_NUM( 0x08B6, 0x0A04 )
#define FILE_IMG_GS_CURSOR_2                     FILE_NUM( 0x08AF, 0x0A03 )
#define FILE_IMG_GS_CURSOR_3                     FILE_NUM( 0x08B4, 0x09E1 )
#define FILE_IMG_GS_CURSOR_4                     FILE_NUM( 0x08B0, 0x0A02 )
#define FILE_IMG_GS_CURSOR_5                     FILE_NUM( 0x08B5, 0x09EB )
#define FILE_IMG_GS_CURSOR_6                     FILE_NUM( 0x08B2, 0x0A01 )
#define FILE_IMG_GS_CURSOR_7                     FILE_NUM( 0x08B1, 0x0A00 )

/* gs_nameLine1Images (gscode/5EC00.c) */
#define FILE_IMG_GS_NAME_LINE1_0                 FILE_NUM( 0x0A5C, 0x0864 )

/* gs_nameLine2Images (gscode/5EC00.c) */
#define FILE_IMG_GS_NAME_LINE2_0                 FILE_NUM( 0x0A61, 0x085F )
#define FILE_IMG_GS_NAME_LINE2_1                 FILE_NUM( 0x0A62, 0x085B )
#define FILE_IMG_GS_NAME_LINE2_2                 FILE_NUM( 0x0A5F, 0x0861 )
#define FILE_IMG_GS_NAME_LINE2_3                 FILE_NUM( 0x0A5E, 0x0862 )
#define FILE_IMG_GS_NAME_LINE2_4                 FILE_NUM( 0x0A64, 0x0859 )

/* gs_teamItems (gscode/5EC00.c) */
#define FILE_IMG_GS_TEAM_ITEMS_0                 FILE_NUM( 0x08A6, 0x09ED )
#define FILE_IMG_GS_TEAM_ITEMS_1                 FILE_NUM( 0x08D2, 0x09CF )
#define FILE_IMG_GS_TEAM_ITEMS_2                 FILE_NUM( 0x08A9, 0x09E9 )
#define FILE_IMG_GS_TEAM_ITEMS_3                 FILE_NUM( 0x08D1, 0x09D0 )
#define FILE_IMG_GS_TEAM_ITEMS_4                 FILE_NUM( 0x08A8, 0x09EA )
#define FILE_IMG_GS_TEAM_ITEMS_5                 FILE_NUM( 0x08B7, 0x09E0 )
#define FILE_IMG_GS_TEAM_ITEMS_6                 FILE_NUM( 0x08AD, 0x09E4 )
#define FILE_IMG_GS_TEAM_ITEMS_7                 FILE_NUM( 0x08AC, 0x09E5 )
#define FILE_IMG_GS_TEAM_ITEMS_8                 FILE_NUM( 0x08AB, 0x09E6 )
#define FILE_IMG_GS_TEAM_ITEMS_9                 FILE_NUM( 0x08AA, 0x09E7 )
#define FILE_IMG_GS_TEAM_ITEMS_10                FILE_NUM( 0x08C2, 0x0A41 )
#define FILE_IMG_GS_TEAM_ITEMS_11                FILE_NUM( 0x08C5, 0x0A40 )
#define FILE_IMG_GS_TEAM_ITEMS_12                FILE_NUM( 0x08BE, 0x0A45 )
#define FILE_IMG_GS_TEAM_ITEMS_13                FILE_NUM( 0x08C3, 0x0A3E )
#define FILE_IMG_GS_TEAM_ITEMS_14                FILE_NUM( 0x08BF, 0x0A44 )
#define FILE_IMG_GS_TEAM_ITEMS_15                FILE_NUM( 0x08C4, 0x0A3F )
#define FILE_IMG_GS_TEAM_ITEMS_16                FILE_NUM( 0x08C1, 0x0A42 )
#define FILE_IMG_GS_TEAM_ITEMS_17                FILE_NUM( 0x08C0, 0x0A43 )
#define FILE_IMG_GS_TEAM_ITEMS_18                FILE_NUM( 0x08C9, 0x09D6 )
#define FILE_IMG_GS_TEAM_ITEMS_19                FILE_NUM( 0x08C8, 0x09D7 )
#define FILE_IMG_GS_TEAM_ITEMS_20                FILE_NUM( 0x08C7, 0x09D8 )
#define FILE_IMG_GS_TEAM_ITEMS_21                FILE_NUM( 0x08C6, 0x09D9 )

/* gs_teamNameItems (gscode/5EC00.c); _2 only in JP's, whose four extra items show it */
#define FILE_IMG_GS_TEAM_NAME_ITEMS_0            FILE_NUM( 0x0A5D, 0x0863 )
#define FILE_IMG_GS_TEAM_NAME_ITEMS_1            FILE_NUM( 0x0A68, 0x0855 )
#define FILE_IMG_GS_TEAM_NAME_ITEMS_2            FILE_NUM( 0x08AE, 0x09E3 )

/* GS_Options (gscode/605D0.c) */
#define FILE_IMG_GS_OPTIONS                      FILE_NUM( 0x08EF, 0x0ACE )

/* gs_creditsScript (gscode/605D0.c) */
#define FILE_IMG_GS_CREDITS_SCRIPT_0             FILE_NUM( 0x0971, 0x0AF3 )
#define FILE_IMG_GS_CREDITS_SCRIPT_1             FILE_NUM( 0x0AB4, 0x0AF4 )
#define FILE_IMG_GS_CREDITS_SCRIPT_2             FILE_NUM( 0x0A9A, 0x0AEE )
#define FILE_IMG_GS_CREDITS_SCRIPT_3             FILE_NUM( 0x0AB1, 0x0AD8 )
#define FILE_IMG_GS_CREDITS_SCRIPT_4             FILE_NUM( 0x0AB0, 0x09B4 )
#define FILE_IMG_GS_CREDITS_SCRIPT_5             FILE_NUM( 0x0AB2, 0x0AD7 )
#define FILE_IMG_GS_CREDITS_SCRIPT_6             FILE_NUM( 0x0AAF, 0x0AD9 )
#define FILE_IMG_GS_CREDITS_SCRIPT_7             FILE_NUM( 0x0AAE, 0x0ADA )
#define FILE_IMG_GS_CREDITS_SCRIPT_8             FILE_NUM( 0x0AAD, 0x0ADB )
#define FILE_IMG_GS_CREDITS_SCRIPT_9             FILE_NUM( 0x0A97, 0x0AF1 )
#define FILE_IMG_GS_CREDITS_SCRIPT_10            FILE_NUM( 0x0AAC, 0x0ADC )
#define FILE_IMG_GS_CREDITS_SCRIPT_11            FILE_NUM( 0x0AAB, 0x0ADD )
#define FILE_IMG_GS_CREDITS_SCRIPT_12            FILE_NUM( 0x0A9C, 0x0AEC )
#define FILE_IMG_GS_CREDITS_SCRIPT_13            FILE_NUM( 0x0AAA, 0x0ADE )
#define FILE_IMG_GS_CREDITS_SCRIPT_14            FILE_NUM( 0x0A99, 0x0AEF )
#define FILE_IMG_GS_CREDITS_SCRIPT_15            FILE_NUM( 0x0AA9, 0x0ADF )
#define FILE_IMG_GS_CREDITS_SCRIPT_16            FILE_NUM( 0x0AA8, 0x0AE0 )
#define FILE_IMG_GS_CREDITS_SCRIPT_17            FILE_NUM( 0x0A98, 0x0AF0 )
#define FILE_IMG_GS_CREDITS_SCRIPT_18            FILE_NUM( 0x0AA7, 0x0AE1 )
#define FILE_IMG_GS_CREDITS_SCRIPT_19            FILE_NUM( 0x0AA6, 0x0AE2 )
#define FILE_IMG_GS_CREDITS_SCRIPT_20            FILE_NUM( 0x0A96, 0x0AF2 )
#define FILE_IMG_GS_CREDITS_SCRIPT_21            FILE_NUM( 0x0AB3, 0x0AD6 )
#define FILE_IMG_GS_CREDITS_SCRIPT_22            FILE_NUM( 0x0AA5, 0x0AE3 )
#define FILE_IMG_GS_CREDITS_SCRIPT_23            FILE_NUM( 0x0AA4, 0x0AE4 )
#define FILE_IMG_GS_CREDITS_SCRIPT_24            FILE_NUM( 0x0AA3, 0x0AE5 )
#define FILE_IMG_GS_CREDITS_SCRIPT_25            FILE_NUM( 0x0AA2, 0x0AE6 )
#define FILE_IMG_GS_CREDITS_SCRIPT_26            FILE_NUM( 0x0AA1, 0x0AE7 )
#define FILE_IMG_GS_CREDITS_SCRIPT_27            FILE_NUM( 0x0AA0, 0x0AE8 )
#define FILE_IMG_GS_CREDITS_SCRIPT_28            FILE_NUM( 0x0A9F, 0x0AE9 )
#define FILE_IMG_GS_CREDITS_SCRIPT_29            FILE_NUM( 0x0A9E, 0x0AEA )
#define FILE_IMG_GS_CREDITS_SCRIPT_30            FILE_NUM( 0x0A9B, 0x0AED )
#define FILE_IMG_GS_CREDITS_SCRIPT_31            FILE_NUM( 0x0A9D, 0x0AEB )
#define FILE_IMG_GS_CREDITS_SCRIPT_32            FILE_NUM( 0x088A, 0x0AD5 )

/* gs_difficultyImages (gscode/605D0.c) */
#define FILE_IMG_GS_DIFFICULTY_0                 FILE_NUM( 0x08E3, 0x0A2C )
#define FILE_IMG_GS_DIFFICULTY_1                 FILE_NUM( 0x08E2, 0x0A2D )

/* gs_digitImages (gscode/605D0.c) */
#define FILE_IMG_GS_DIGIT_0                      FILE_NUM( 0x08ED, 0x0A22 )
#define FILE_IMG_GS_DIGIT_1                      FILE_NUM( 0x08EC, 0x0A23 )
#define FILE_IMG_GS_DIGIT_2                      FILE_NUM( 0x08EB, 0x0A24 )
#define FILE_IMG_GS_DIGIT_3                      FILE_NUM( 0x08EA, 0x0A25 )
#define FILE_IMG_GS_DIGIT_4                      FILE_NUM( 0x08E9, 0x0A26 )
#define FILE_IMG_GS_DIGIT_5                      FILE_NUM( 0x08E8, 0x0A27 )
#define FILE_IMG_GS_DIGIT_6                      FILE_NUM( 0x08E7, 0x0A28 )
#define FILE_IMG_GS_DIGIT_7                      FILE_NUM( 0x08E6, 0x0A29 )
#define FILE_IMG_GS_DIGIT_8                      FILE_NUM( 0x08E5, 0x0A2A )

/* gs_onOffImages (gscode/605D0.c) */
#define FILE_IMG_GS_ON_OFF                       FILE_NUM( 0x08E0, 0x0A2F )

/* gs_optionsMenu (gscode/605D0.c) */
#define FILE_IMG_GS_OPTIONS_MENU_0               FILE_NUM( 0x08DB, 0x0A32 )
#define FILE_IMG_GS_OPTIONS_MENU_1               FILE_NUM( 0x08F0, 0x0A20 )
#define FILE_IMG_GS_OPTIONS_MENU_2               FILE_NUM( 0x08DD, 0x085D )
#define FILE_IMG_GS_OPTIONS_MENU_3               FILE_NUM( 0x08DE, 0x085C )
#define FILE_IMG_GS_OPTIONS_MENU_4               FILE_NUM( 0x08E4, 0x0A2B )
#define FILE_IMG_GS_OPTIONS_MENU_5               FILE_NUM( 0x08E1, 0x0A2E )
#define FILE_IMG_GS_OPTIONS_MENU_6               FILE_NUM( 0x08EE, 0x0A21 )
#define FILE_IMG_GS_OPTIONS_MENU_7               FILE_NUM( 0x08DF, 0x0A30 )
#define FILE_MDL_GS_OPTIONS_MENU                 FILE_NUM( 0x08DC, 0x0A31 )

/* gs_animFiles (gscode/61640.c) */
#define FILE_ANIM_GS_ANIM_FILES_0                FILE_NUM( 0x07D8, 0x07C9 )
#define FILE_ANIM_GS_ANIM_FILES_1                FILE_NUM( 0x07DB, 0x07D2 )
#define FILE_ANIM_GS_ANIM_FILES_2                FILE_NUM( 0x07F9, 0x07CB )
#define FILE_ANIM_GS_ANIM_FILES_3                FILE_NUM( 0x07F0, 0x07CA )
#define FILE_ANIM_GS_ANIM_FILES_4                FILE_NUM( 0x07B3, 0x07F1 )
#define FILE_ANIM_GS_ANIM_FILES_5                FILE_NUM( 0x07C8, 0x07DA )
#define FILE_ANIM_GS_ANIM_FILES_6                FILE_NUM( 0x07EA, 0x07E6 )
#define FILE_ANIM_GS_ANIM_FILES_7                FILE_NUM( 0x07E5, 0x07E5 )
#define FILE_ANIM_GS_ANIM_FILES_8                FILE_NUM( 0x07C2, 0x07F7 )

/* gs_menuItems (gscode/61640.c) */
#define FILE_IMG_GS_MENU_ITEMS_0                 FILE_NUM( 0x0A8D, 0x0A1D )
#define FILE_IMG_GS_MENU_ITEMS_1                 FILE_NUM( 0x092D, 0x09CD )

/* gs_menuNames (gscode/61640.c): JP numbers the eight names in character order, US in reverse */
#define FILE_IMG_GS_MENU_NAMES_0                 FILE_NUM( 0x0A95, 0x0A33 )
#define FILE_IMG_GS_MENU_NAMES_1                 FILE_NUM( 0x0A94, 0x0A34 )
#define FILE_IMG_GS_MENU_NAMES_2                 FILE_NUM( 0x0A93, 0x0A35 )
#define FILE_IMG_GS_MENU_NAMES_3                 FILE_NUM( 0x0A92, 0x0A36 )
#define FILE_IMG_GS_MENU_NAMES_4                 FILE_NUM( 0x0A91, 0x0A37 )
#define FILE_IMG_GS_MENU_NAMES_5                 FILE_NUM( 0x0A90, 0x0A38 )
#define FILE_IMG_GS_MENU_NAMES_6                 FILE_NUM( 0x0A8F, 0x0A39 )
#define FILE_IMG_GS_MENU_NAMES_7                 FILE_NUM( 0x0A8E, 0x0A3A )

/* GS_PakCheck (gscode/61CA0.c) */
#define FILE_IMG_GS_PAK_CHECK_3                  FILE_NUM( 0x0945, 0x0AC9 )
#define FILE_IMG_GS_PAK_CHECK_4                  FILE_NUM( 0x0947, 0x08BA )
#define FILE_IMG_GS_PAK_CHECK_5                  FILE_NUM( 0x0944, 0x0ACA )
#define FILE_IMG_GS_PAK_CHECK_6                  FILE_NUM( 0x0946, 0x0AC8 )
#define FILE_MDL_GS_PAK_CHECK_0                  FILE_NUM( 0x0948, 0x0A46 )
#define FILE_MDL_GS_PAK_CHECK_1                  FILE_NUM( 0x0940, 0x0A47 )

/* gs_pakCheckImages (gscode/61CA0.c) */
#define FILE_IMG_GS_PAK_CHECK_0                  FILE_NUM( 0x0943, 0x0ACB )
#define FILE_IMG_GS_PAK_CHECK_1                  FILE_NUM( 0x0942, 0x0ACC )
#define FILE_IMG_GS_PAK_CHECK_2                  FILE_NUM( 0x0941, 0x0ACD )

/* mg_sceneObjects (mgcode/6BA90.c) */
#define FILE_IMG_MG_SCENE_OBJECTS                FILE_NUM( 0x090F, 0x08DB )

/* OP_Frame (opcode/6BE70.c) */
#define FILE_IMG_OP_FRAME_0                      FILE_NUM( 0x0925, 0x08D9 )
#define FILE_IMG_OP_FRAME_1                      FILE_NUM( 0x0ADD, 0x0889 )
#define FILE_IMG_OP_FRAME_2                      FILE_NUM( 0x0890, 0x0B12 )

/* OP_CheckSettings (opcode/6C470.c) */
#define FILE_IMG_OP_CHECK_SETTINGS_0             FILE_NUM( 0x0955, 0x08BF )
#define FILE_IMG_OP_CHECK_SETTINGS_1             FILE_NUM( 0x0954, 0x08C0 )
#define FILE_IMG_OP_CHECK_SETTINGS_2             FILE_NUM( 0x0953, 0x08C1 )
#define FILE_IMG_OP_CHECK_SETTINGS_3             FILE_NUM( 0x094D, 0x08C7 )
#define FILE_IMG_OP_CHECK_SETTINGS_4             FILE_NUM( 0x0951, 0x08C3 )
#define FILE_MDL_OP_CHECK_SETTINGS_0             FILE_NUM( 0x0950, 0x08C4 )
#define FILE_MDL_OP_CHECK_SETTINGS_1             FILE_NUM( 0x094F, 0x08C5 )
#define FILE_MDL_OP_CHECK_SETTINGS_2             FILE_NUM( 0x094E, 0x08C6 )
#define FILE_MDL_OP_CHECK_SETTINGS_3             FILE_NUM( 0x0956, 0x08BE )
#define FILE_MDL_OP_CHECK_SETTINGS_4             FILE_NUM( 0x0952, 0x08C2 )

/* OP_PakScreen (opcode/6CC50.c) */
#define FILE_IMG_OP_PAK_SCREEN_0                 FILE_NUM( 0x0888, 0x08FD )
#define FILE_IMG_OP_PAK_SCREEN_1                 FILE_NUM( 0x0889, 0x08FC )
#define FILE_IMG_OP_PAK_SCREEN_2                 FILE_NUM( 0x094A, 0x08CA )
#define FILE_MDL_OP_PAK_SCREEN                   FILE_NUM( 0x094B, 0x08C9 )

/* op_cursorImages (opcode/6CC50.c) */
#define FILE_IMG_OP_CURSOR_0                     FILE_NUM( 0x0AE0, 0x0886 )
#define FILE_IMG_OP_CURSOR_1                     FILE_NUM( 0x0ADF, 0x0887 )
#define FILE_IMG_OP_CURSOR_2                     FILE_NUM( 0x0ADE, 0x0888 )

/* op_pakImages (opcode/6CC50.c) */
#define FILE_IMG_OP_PAK_0                        FILE_NUM( 0x0880, 0x08FF )
#define FILE_IMG_OP_PAK_1                        FILE_NUM( 0x0878, 0x0904 )
#define FILE_IMG_OP_PAK_2                        FILE_NUM( 0x0927, 0x08D7 )
#define FILE_IMG_OP_PAK_3                        FILE_NUM( 0x0928, 0x08D6 )
#define FILE_IMG_OP_PAK_4                        FILE_NUM( 0x0901, 0x08E5 )
#define FILE_IMG_OP_PAK_5                        FILE_NUM( 0x0900, 0x08E6 )
#define FILE_IMG_OP_PAK_6                        FILE_NUM( 0x08A2, 0x08F5 )

/* RS_DrawPinDiagram (rscode/56FF0.c) */
#define FILE_IMG_RS_PIN_DIAGRAM                  FILE_NUM( 0x0899, 0x0958 )
#define FILE_IMG_RS_PIN_DIAGRAM_FIRST            FILE_NUM( 0x089D, 0x0910 )
#define FILE_IMG_RS_PIN_DIAGRAM_SECOND           FILE_NUM( 0x089C, 0x085E )

/* RS_DrawPinDiagrams (rscode/56FF0.c) */
#define FILE_IMG_RS_PIN_PAGE_0                   FILE_NUM( 0x089A, 0x09EF )
#define FILE_IMG_RS_PIN_PAGE_1                   FILE_NUM( 0x089B, 0x09EE )

/* RS_DuelResults (rscode/56FF0.c) */
#define FILE_IMG_RS_DUEL_RESULTS_0               FILE_NUM( 0x0871, 0x0B04 )
#define FILE_IMG_RS_DUEL_RESULTS_1               FILE_NUM( 0x0869, 0x0B00 )
#define FILE_IMG_RS_DUEL_RESULTS_2               FILE_NUM( 0x0870, 0x0B57 )
#define FILE_MDL_RS_DUEL_RESULTS                 FILE_NUM( 0x086A, 0x0AFF )
#define FILE_IMG_RS_DUEL_RESULTS_3               FILE_NUM( 0x0874, 0x0B01 )
#define FILE_IMG_RS_DUEL_RESULTS_4               FILE_NUM( 0x0873, 0x0B02 )
#define FILE_IMG_RS_DUEL_RESULTS_5               FILE_NUM( 0x0872, 0x0B03 )

/* RS_FinishedMessage (rscode/56FF0.c) */
#define FILE_IMG_RS_FINISHED_MESSAGE             FILE_NUM( 0x088C, 0x084B )

/* RS_Menu (rscode/56FF0.c) */
#define FILE_IMG_RS_MENU_0                       FILE_NUM( 0x0AB5, 0x0924 )
#define FILE_IMG_RS_MENU_1                       FILE_NUM( 0x0A57, 0x0928 )

/* RS_PerfectMessage (rscode/56FF0.c) */
#define FILE_IMG_RS_PERFECT_MESSAGE              FILE_NUM( 0x0AE3, 0x084C )

/* RS_ScoreSheet (rscode/56FF0.c) */
#define FILE_IMG_RS_SCORE_SHEET_0                FILE_NUM( 0x087A, 0x095B )
#define FILE_IMG_RS_SCORE_SHEET_1                FILE_NUM( 0x0898, 0x0959 )
#define FILE_IMG_RS_SCORE_SHEET_2                FILE_NUM( 0x088D, 0x095A )
#define FILE_IMG_RS_SCORE_SHEET_3                FILE_NUM( 0x0A82, 0x0925 )
#define FILE_IMG_RS_SCORE_SHEET_4                FILE_NUM( 0x0A81, 0x0926 )

#endif
