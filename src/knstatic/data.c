/* data.c -- knstatic: the KNSTATICSYS file (no functions)

   The knstatic segment is this one object, linked at 0x8010A250, where main loads the file at boot: a square's
   vertices, the screen's viewport, and the two display lists each frame starts with. */

#include "common.h"
#include "libultra.h"
#include "boot.h"
#include "ground.h"

/* a square, 60 units wide, shaded from blue at the top to dark blue at the bottom; unreferenced */
static Vtx scene_squareVtx[4] = {
    { { { -30, 30, 0 }, 0, { 0, 0 }, { 0x00, 0x00, 0xFF, 0xFF } } },
    { { { 30, 30, 0 }, 0, { 0, 0 }, { 0x00, 0x00, 0xFF, 0xFF } } },
    { { { 30, -30, 0 }, 0, { 0, 0 }, { 0x00, 0x00, 0x10, 0xFF } } },
    { { { -30, -30, 0 }, 0, { 0, 0 }, { 0x00, 0x00, 0x10, 0xFF } } },
};

/* the whole screen, at half the depth range */
Vp scene_viewport = {
    { { SCREEN_WIDTH * 2, SCREEN_HEIGHT * 2, G_MAXZ / 2, 0 },
      { SCREEN_WIDTH * 2, SCREEN_HEIGHT * 2, G_MAXZ / 2, 0 } }
};

/* RSP defaults: the viewport, smooth shading only, no texture */
Gfx scene_rspInitDl[] = {
    gsSPViewport( &scene_viewport ),
    gsSPClearGeometryMode( G_SHADE | G_SHADING_SMOOTH | G_LIGHTING | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR |
                           G_CULL_BOTH | G_FOG | G_LOD ),
    gsSPTexture( 0, 0, 0, G_TX_RENDERTILE, G_OFF ),
    gsSPSetGeometryMode( G_SHADE | G_SHADING_SMOOTH ),
    gsSPEndDisplayList(),
};

/* RDP defaults: one-cycle, full-screen scissor, shade colour, opaque surfaces */
Gfx scene_rdpInitDl[] = {
    gsDPSetCycleType( G_CYC_1CYCLE ),
    gsDPPipelineMode( G_PM_NPRIMITIVE ),
    gsDPSetScissor( G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT ),
    gsDPSetTextureLOD( G_TL_TILE ),
    gsDPSetTextureLUT( G_TT_NONE ),
    gsDPSetTextureDetail( G_TD_CLAMP ),
    gsDPSetTexturePersp( G_TP_PERSP ),
    gsDPSetTextureFilter( G_TF_BILERP ),
    gsDPSetTextureConvert( G_TC_FILT ),
    gsDPSetCombineMode( G_CC_SHADE, G_CC_SHADE ),
    gsDPSetCombineKey( G_CK_NONE ),
    gsDPSetAlphaCompare( G_AC_NONE ),
    gsDPSetRenderMode( G_RM_OPA_SURF, G_RM_OPA_SURF2 ),
    gsDPSetColorDither( G_CD_DISABLE ),
    gsDPSetBlendColor( 0, 0, 0, 0 ),
    gsDPPipeSync(),
    gsSPEndDisplayList(),
};
