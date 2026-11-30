/*
hal_gfx.c -- the graphics task: walks the game's display lists and draws them through the renderer interface
(port/include/port/renderer.h)

Path A of docs/porting.md ("Rendering"). The command encodings are those of ultralib's gbi.h (F3DEX_GBI_2), and the
semantics are what the game's own code sends: hal_gfx.c keeps the state those commands set (other modes, combiner,
colours, scissor, tile descriptors, images) and turns each drawing command into rState_t and clip-space triangles.

Textures: a load command (LoadBlock, LoadTile, LoadTLUT) only records which host image (or palette) the game named
for a texture-memory address. A rectangle's tile then names that address, and its format, size and palette select
the host texels to decode: Hal_GetTexture decodes them into RGBA8 once and caches the GL texture by source pointer,
format, size and a hash of the texels and palette (the game rewrites palettes in place between frames). Texture
memory itself is not modelled.

Commands outside the implemented set are reported once each (SB64_TRACE) and skipped; their counts are printed at
exit.

A wide screen (the aspect setting) gives the renderer's targets side margins (R_ScreenMargin); see "Wide screens"
below for what draws into them.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#if !defined( __linux__ )
#include <SDL3/SDL_time.h>  /* the clocks where clock_gettime is absent */
#include <SDL3/SDL_timer.h>
#endif

#include "port/prelude.h"
#include "port/renderer.h"
#include "port/interp.h"
#include "port/settings.h"
#include "boot.h"
#include "ground.h"

int Hal_WritePng( const char *path, const uint8_t *rgba, int width, int height );

/* ===== State the commands set ===== */

typedef struct {
    u8 fmt, siz, palette, cms, cmt, masks, maskt, shifts, shiftt;
    u16 line, tmem;
    u16 uls, ult, lrs, lrt;         /* 10.2 */
} halTile_t;

/* what the game loaded at a texture-memory address: a host image (and its row length in bytes, 0 for a block,
   whose rows the render tile's line gives) or a palette */
typedef struct {
    const u8 *src;
    u32 stride;
    u16 tmem;
    u16 count;                      /* palette entries, 0 for an image */
} halLoad_t;

#define HAL_MAX_LOADS   16
#define HAL_DL_DEPTH    16

static struct {
    u32 modeH, modeL;
    u32 combine0, combine1;
    u8 prim[4], env[4], blend[4], fog[4];
    u8 primLodFrac;
    u32 fill;
    u32 geometry;
    u16 scissor[4];                 /* 10.2 */
    const void *colorImage;         /* the framebuffer drawn into (its base, the render target's id) */
    s32 originX, originY;           /* the colour image's first pixel in it (a camera's view) */
    s32 toDepth;                    /* the colour image is the depth buffer (its clear) */
    s32 fb;                         /* the framebuffer's index in sched_framebuffers (-1: none) */
    s32 hudSide;                    /* G_PORT_HUDVIEW: the split-screen view whose HUD is drawn (-1, 1; 0 none) */
    const void *depthImage;
    struct {
        const u8 *src;
        u8 fmt, siz;
        u16 width;
    } timg;
    halTile_t tiles[8];
    halLoad_t loads[HAL_MAX_LOADS];
    s32 numLoads;
    uintptr_t rdpHalf1;
} hal_gs;

/* ===== Reporting ===== */

static u32 hal_skipped[256];
static u32 hal_dumpFrame;           /* SB64_GFXDUMP: the task whose commands are listed on stderr */
static u32 hal_tasks;
static u32 hal_presents;
static s64 hal_startNs;
static u32 *hal_shotFrames;
static s32 hal_numShots;
static const char *hal_shotDir;
static FILE *hal_frameHashes;       /* SB64_FRAMEHASH: one line per frame shown */
static void *hal_shownFb;           /* the framebuffer the VI shows */
static s32 hal_shotWindow;          /* SB64_SHOT_WINDOW: captures of the window (bars included), not the target */
static u32 hal_showShots[8][2];     /* SB64_SHOW_SHOT=first-last,...: every frame shown at those retraces */
static s32 hal_numShowShots;
static const void *hal_windowShows; /* the target in the window (a framebuffer, or the in-between target) */
static u32 hal_windowFrames;        /* frames put in the window (game and in-between frames) */
static s64 hal_betweenNs;           /* time spent drawing in-between frames (their CPU side) */
static u32 hal_betweens;

static void Hal_Skip( u8 op, const char *why ) {
    if ( hal_skipped[op]++ == 0 ) {
        hal_log( "hal_gfx: command 0x%02X %s, skipped\n", op, why );
    }
}

/* ===== Textures ===== */

typedef struct halTexture_s {
    struct halTexture_s *next;
    const u8 *src;
    const u16 *palette;
    u32 key;                        /* fmt, siz, tlut type */
    s32 width, height;
    u32 stride;
    u64 hash;
    u32 lastUsed;
    rTexture_t *texture;
} halTexture_t;

#define HAL_TEX_BUCKETS     1024
#define HAL_TEX_KEEP        120     /* tasks a texture stays cached unused */

static halTexture_t *hal_textures[HAL_TEX_BUCKETS];
static u8 *hal_texels;              /* decode buffer */
static size_t hal_texelsSize;

static u64 Hal_Hash( u64 h, const u8 *p, size_t n ) {
    size_t i;

    for ( i = 0; i < n; i++ ) {
        h = ( h ^ p[i] ) * 0x100000001B3ULL;
    }
    return h;
}

static const halLoad_t *Hal_FindLoad( u16 tmem, s32 palette ) {
    s32 i;

    /* the newest load that covers the address */
    for ( i = hal_gs.numLoads - 1; i >= 0; i-- ) {
        const halLoad_t *l = &hal_gs.loads[i];

        if ( palette ? l->count != 0 && tmem >= l->tmem && tmem < l->tmem + l->count
                     : l->count == 0 && l->tmem == tmem ) {
            return l;
        }
    }
    return NULL;
}

static void Hal_AddLoad( const u8 *src, u32 stride, u16 tmem, u16 count ) {
    s32 i;

    for ( i = 0; i < hal_gs.numLoads; i++ ) {
        if ( hal_gs.loads[i].tmem == tmem && ( hal_gs.loads[i].count != 0 ) == ( count != 0 ) ) {
            __builtin_memmove( &hal_gs.loads[i], &hal_gs.loads[i + 1], ( hal_gs.numLoads - i - 1 ) * sizeof( halLoad_t ) );
            hal_gs.numLoads--;
            break;
        }
    }
    if ( hal_gs.numLoads == HAL_MAX_LOADS ) {
        __builtin_memmove( &hal_gs.loads[0], &hal_gs.loads[1], ( HAL_MAX_LOADS - 1 ) * sizeof( halLoad_t ) );
        hal_gs.numLoads--;
    }
    hal_gs.loads[hal_gs.numLoads].src = src;
    hal_gs.loads[hal_gs.numLoads].stride = stride;
    hal_gs.loads[hal_gs.numLoads].tmem = tmem;
    hal_gs.loads[hal_gs.numLoads].count = count;
    hal_gs.numLoads++;
}

static void Hal_Rgba5551( u8 *out, u16 c ) {
    u32 r = ( c >> 11 ) & 0x1F, g = ( c >> 6 ) & 0x1F, b = ( c >> 1 ) & 0x1F;

    out[0] = ( r << 3 ) | ( r >> 2 );
    out[1] = ( g << 3 ) | ( g >> 2 );
    out[2] = ( b << 3 ) | ( b >> 2 );
    out[3] = c & 1 ? 0xFF : 0;
}

static void Hal_Ia16( u8 *out, u16 c ) {
    out[0] = out[1] = out[2] = c >> 8;
    out[3] = c & 0xFF;
}

/* the palette colour of index i */
static void Hal_PaletteColour( u8 *out, const u16 *palette, u32 i, s32 ia ) {
    if ( ia ) {
        Hal_Ia16( out, palette[i] );
    } else {
        Hal_Rgba5551( out, palette[i] );
    }
}

/* the texture tile t names, decoded and cached; NULL when nothing is loaded for it */
static rTexture_t *Hal_GetTexture( s32 t, s32 *outWidth, s32 *outHeight ) {
    const halTile_t *tile = &hal_gs.tiles[t];
    const halLoad_t *load = Hal_FindLoad( tile->tmem, FALSE );
    const halLoad_t *tlut = NULL;
    const u16 *palette = NULL;
    s32 width = ( ( tile->lrs - tile->uls ) >> 2 ) + 1;
    s32 height = ( ( tile->lrt - tile->ult ) >> 2 ) + 1;
    s32 bits = 4 << tile->siz;
    s32 ia = ( hal_gs.modeH >> G_MDSFT_TEXTLUT & 3 ) == 3;
    s32 colours = 0;
    u32 stride, key, bucket;
    size_t bytes;
    u64 hash;
    halTexture_t *tex;
    s32 x, y;

    if ( load == NULL ) {
        Hal_Skip( G_TEXRECT, "with no texture loaded for its tile" );
        return NULL;
    }
    /* a mask smaller than the tile wraps the coordinate within it: the texture is one period of 1 << mask */
    if ( tile->masks != 0 && ( 1 << tile->masks ) < width ) {
        width = 1 << tile->masks;
    }
    if ( tile->maskt != 0 && ( 1 << tile->maskt ) < height ) {
        height = 1 << tile->maskt;
    }
    /* a block's rows are the tile's line apart; a 32-bit tile's line counts half its row, which texture memory
       splits between its two banks */
    stride = load->stride != 0 ? load->stride : tile->line * ( tile->siz == G_IM_SIZ_32b ? 16u : 8u );
    if ( width <= 0 || height <= 0 || width > 1024 || height > 1024 ) {
        return NULL;
    }
    if ( tile->fmt == G_IM_FMT_CI ) {
        colours = tile->siz == G_IM_SIZ_4b ? 16 : 256;
        tlut = Hal_FindLoad( 256 + ( tile->siz == G_IM_SIZ_4b ? tile->palette * 16 : 0 ), TRUE );
        if ( tlut == NULL ) {
            Hal_Skip( G_LOADTLUT, "missing for a CI tile" );
            return NULL;
        }
        /* one palette entry a texture-memory word: a 256-entry load covers the 16 of each CI4 palette */
        palette = (const u16 *)tlut->src + ( 256 + ( tile->siz == G_IM_SIZ_4b ? tile->palette * 16 : 0 ) - tlut->tmem );
    }
    bytes = (size_t)stride * ( height - 1 ) + ( (size_t)width * bits + 7 ) / 8;
    hash = Hal_Hash( 0xCBF29CE484222325ULL, load->src, bytes );
    if ( palette != NULL ) {
        hash = Hal_Hash( hash, (const u8 *)palette, colours * 2 );
    }
    key = tile->fmt << 8 | tile->siz << 4 | ia;
    bucket = (u32)( ( (uintptr_t)load->src >> 3 ) ^ hash ) % HAL_TEX_BUCKETS;
    for ( tex = hal_textures[bucket]; tex != NULL; tex = tex->next ) {
        if ( tex->src == load->src && tex->palette == palette && tex->key == key && tex->width == width &&
             tex->height == height && tex->stride == stride && tex->hash == hash ) {
            tex->lastUsed = hal_tasks;
            *outWidth = width;
            *outHeight = height;
            return tex->texture;
        }
    }

    if ( hal_texelsSize < (size_t)width * height * 4 ) {
        hal_texelsSize = (size_t)width * height * 4;
        hal_texels = realloc( hal_texels, hal_texelsSize );
    }
    for ( y = 0; y < height; y++ ) {
        const u8 *row = load->src + (size_t)stride * y;
        u8 *out = hal_texels + (size_t)y * width * 4;

        for ( x = 0; x < width; x++, out += 4 ) {
            u32 v;

            switch ( tile->fmt << 4 | tile->siz ) {
            case G_IM_FMT_CI << 4 | G_IM_SIZ_4b:
                v = x & 1 ? row[x >> 1] & 0xF : row[x >> 1] >> 4;
                Hal_PaletteColour( out, palette, v, ia );
                break;
            case G_IM_FMT_CI << 4 | G_IM_SIZ_8b:
                Hal_PaletteColour( out, palette, row[x], ia );
                break;
            case G_IM_FMT_I << 4 | G_IM_SIZ_4b:
                v = x & 1 ? row[x >> 1] & 0xF : row[x >> 1] >> 4;
                out[0] = out[1] = out[2] = out[3] = v << 4 | v;
                break;
            case G_IM_FMT_I << 4 | G_IM_SIZ_8b:
                out[0] = out[1] = out[2] = out[3] = row[x];
                break;
            case G_IM_FMT_RGBA << 4 | G_IM_SIZ_16b:
                /* 16-bit texels are in host order: the converters swapped them at load */
                Hal_Rgba5551( out, ( (const u16 *)row )[x] );
                break;
            case G_IM_FMT_IA << 4 | G_IM_SIZ_16b:
                Hal_Ia16( out, ( (const u16 *)row )[x] );
                break;
            case G_IM_FMT_IA << 4 | G_IM_SIZ_4b:
                /* 3 bits of intensity, 1 of alpha */
                v = x & 1 ? row[x >> 1] & 0xF : row[x >> 1] >> 4;
                out[0] = out[1] = out[2] = ( v >> 1 ) * 0x49 >> 1;
                out[3] = v & 1 ? 0xFF : 0;
                break;
            case G_IM_FMT_IA << 4 | G_IM_SIZ_8b:
                /* 4 bits of intensity, 4 of alpha */
                out[0] = out[1] = out[2] = ( row[x] >> 4 ) * 0x11;
                out[3] = ( row[x] & 0xF ) * 0x11;
                break;
            case G_IM_FMT_RGBA << 4 | G_IM_SIZ_32b:
                /* bytes R, G, B, A, as stored */
                __builtin_memcpy( out, row + x * 4, 4 );
                break;
            default:
                if ( hal_skipped[G_SETTILE] == 0 ) {
                    hal_log( "hal_gfx: texture format %u, size %u\n", tile->fmt, tile->siz );
                }
                Hal_Skip( G_SETTILE, "with a texture format not implemented" );
                return NULL;
            }
        }
    }
    tex = malloc( sizeof( *tex ) );
    tex->src = load->src;
    tex->palette = palette;
    tex->key = key;
    tex->width = width;
    tex->height = height;
    tex->stride = stride;
    tex->hash = hash;
    tex->lastUsed = hal_tasks;
    tex->texture = R_CreateTexture( width, height, hal_texels );
    tex->next = hal_textures[bucket];
    hal_textures[bucket] = tex;
    *outWidth = width;
    *outHeight = height;
    return tex->texture;
}

/* drops the textures no task used for a while */
static void Hal_EvictTextures( void ) {
    s32 i;

    for ( i = 0; i < HAL_TEX_BUCKETS; i++ ) {
        halTexture_t **p = &hal_textures[i];

        while ( *p != NULL ) {
            halTexture_t *tex = *p;

            if ( hal_tasks - tex->lastUsed > HAL_TEX_KEEP ) {
                *p = tex->next;
                R_DeleteTexture( tex->texture );
                free( tex );
            } else {
                p = &tex->next;
            }
        }
    }
}

/* ===== Render state ===== */

static void Hal_Colour( float *out, const u8 *c ) {
    s32 i;

    for ( i = 0; i < 4; i++ ) {
        out[i] = c[i] / 255.0f;
    }
}

/* the combiner's inputs, by slot, as gbi.h's G_CCMUX_ and G_ACMUX_ number them */
static u8 Hal_ColorA( u32 v ) {
    return v <= G_CCMUX_ENVIRONMENT ? v : v == G_CCMUX_1 ? R_CC_ONE : v == G_CCMUX_NOISE ? R_CC_NOISE : R_CC_ZERO;
}

static u8 Hal_ColorB( u32 v ) {
    return v <= G_CCMUX_ENVIRONMENT ? v : R_CC_ZERO;
}

static u8 Hal_ColorC( u32 v ) {
    static const u8 inputs[16] = {
        R_CC_COMBINED, R_CC_TEXEL0, R_CC_TEXEL1, R_CC_PRIM, R_CC_SHADE, R_CC_ENV, R_CC_ZERO,
        R_CC_COMBINED_ALPHA, R_CC_TEXEL0_ALPHA, R_CC_TEXEL1_ALPHA, R_CC_PRIM_ALPHA, R_CC_SHADE_ALPHA,
        R_CC_ENV_ALPHA, R_CC_ZERO, R_CC_PRIM_LOD_FRAC, R_CC_K5,
    };
    return v < 16 ? inputs[v] : R_CC_ZERO;
}

static u8 Hal_ColorD( u32 v ) {
    return v <= G_CCMUX_ENVIRONMENT ? v : v == 6 ? R_CC_ONE : R_CC_ZERO;
}

static u8 Hal_AlphaABD( u32 v ) {
    return v <= G_ACMUX_ENVIRONMENT ? v : v == G_ACMUX_1 ? R_CC_ONE : R_CC_ZERO;
}

static u8 Hal_AlphaC( u32 v ) {
    return v == G_ACMUX_LOD_FRACTION ? R_CC_ZERO : v <= G_ACMUX_ENVIRONMENT ? v
         : v == G_ACMUX_PRIM_LOD_FRAC ? R_CC_PRIM_LOD_FRAC : R_CC_ZERO;
}

static u32 Hal_CycleType( void ) {
    return hal_gs.modeH & ( 3 << G_MDSFT_CYCLETYPE );
}

/* the render state for a rectangle (texture tile t, or -1) or a triangle */
static void Hal_BuildState( rState_t *s ) {
    u32 w0 = hal_gs.combine0, w1 = hal_gs.combine1;
    u32 cycle = Hal_CycleType();
    u32 blender, p, a, m, b;

    __builtin_memset( s, 0, sizeof( *s ) );
    s->mode = cycle == G_CYC_COPY ? R_MODE_COPY : cycle == G_CYC_FILL ? R_MODE_FILL : R_MODE_COMBINE;
    s->cycles = cycle == G_CYC_2CYCLE ? 2 : 1;
    s->color[0][0] = Hal_ColorA( w0 >> 20 & 0xF );
    s->color[0][1] = Hal_ColorB( w1 >> 28 & 0xF );
    s->color[0][2] = Hal_ColorC( w0 >> 15 & 0x1F );
    s->color[0][3] = Hal_ColorD( w1 >> 15 & 7 );
    s->alpha[0][0] = Hal_AlphaABD( w0 >> 12 & 7 );
    s->alpha[0][1] = Hal_AlphaABD( w1 >> 12 & 7 );
    s->alpha[0][2] = Hal_AlphaC( w0 >> 9 & 7 );
    s->alpha[0][3] = Hal_AlphaABD( w1 >> 9 & 7 );
    s->color[1][0] = Hal_ColorA( w0 >> 5 & 0xF );
    s->color[1][1] = Hal_ColorB( w1 >> 24 & 0xF );
    s->color[1][2] = Hal_ColorC( w0 & 0x1F );
    s->color[1][3] = Hal_ColorD( w1 >> 6 & 7 );
    s->alpha[1][0] = Hal_AlphaABD( w1 >> 21 & 7 );
    s->alpha[1][1] = Hal_AlphaABD( w1 >> 3 & 7 );
    s->alpha[1][2] = Hal_AlphaC( w1 >> 18 & 7 );
    s->alpha[1][3] = Hal_AlphaABD( w1 & 7 );
    Hal_Colour( s->prim, hal_gs.prim );
    Hal_Colour( s->env, hal_gs.env );
    {
        u8 fill[4];

        Hal_Rgba5551( fill, hal_gs.fill >> 16 );
        fill[3] = 0xFF;
        Hal_Colour( s->fill, fill );
    }
    s->primLodFrac = hal_gs.primLodFrac / 255.0f;

    /* the blender: the second cycle's mux in two-cycle mode, else the first's; it blends with memory only with
       FORCE_BL, as pixel * alpha + memory * (1 - alpha) */
    blender = hal_gs.modeL;
    if ( s->cycles == 2 ) {
        p = blender >> 28 & 3, a = blender >> 24 & 3, m = blender >> 20 & 3, b = blender >> 16 & 3;
    } else {
        p = blender >> 30 & 3, a = blender >> 26 & 3, m = blender >> 22 & 3, b = blender >> 18 & 3;
    }
    s->blend = R_BLEND_NONE;
    if ( s->mode == R_MODE_COMBINE && ( blender & FORCE_BL ) && p == G_BL_CLR_IN && a == G_BL_A_IN &&
         m == G_BL_CLR_MEM && b == G_BL_1MA ) {
        s->blend = R_BLEND_ALPHA;
    }
    /* fog: a first cycle of fog colour * alpha + pixel * (1 - alpha) */
    p = blender >> 30 & 3, a = blender >> 26 & 3, m = blender >> 22 & 3, b = blender >> 18 & 3;
    s->fog = R_FOG_NONE;
    if ( s->mode == R_MODE_COMBINE && p == G_BL_CLR_FOG && m == G_BL_CLR_IN && b == G_BL_1MA ) {
        s->fog = a == G_BL_A_IN ? R_FOG_COMBINED_ALPHA : a == G_BL_A_FOG ? R_FOG_FOG_ALPHA
               : a == G_BL_A_SHADE ? R_FOG_SHADE_ALPHA : R_FOG_NONE;
    }
    Hal_Colour( s->fogColor, hal_gs.fog );

    /* the alpha compare: copy mode drops texels whose alpha is 0; the other modes drop alpha below the blend
       colour's */
    s->alphaRef = -1.0f;
    if ( ( hal_gs.modeL & 3 ) == G_AC_THRESHOLD ) {
        s->alphaRef = s->mode == R_MODE_COPY ? 0.5f : hal_gs.blend[3] / 255.0f;
    }
    /* coverage times alpha, without blending (the texture-edge modes): the texels below half alpha drop out */
    if ( s->mode == R_MODE_COMBINE && s->blend == R_BLEND_NONE && ( hal_gs.modeL & CVG_X_ALPHA ) &&
         s->alphaRef < 0.5f ) {
        s->alphaRef = 0.5f;
    }
    if ( s->mode == R_MODE_FILL ) {
        s->alphaRef = -1.0f;
    }

    s->scissor[0] = ( hal_gs.scissor[0] >> 2 ) + hal_gs.originX;
    s->scissor[1] = ( hal_gs.scissor[1] >> 2 ) + hal_gs.originY;
    s->scissor[2] = ( ( hal_gs.scissor[2] + 3 ) >> 2 ) + hal_gs.originX;
    s->scissor[3] = ( ( hal_gs.scissor[3] + 3 ) >> 2 ) + hal_gs.originY;
    if ( s->scissor[2] > R_SCREEN_WIDTH ) {
        s->scissor[2] = R_SCREEN_WIDTH;
    }
    if ( s->scissor[3] > R_SCREEN_HEIGHT ) {
        s->scissor[3] = R_SCREEN_HEIGHT;
    }
}

static rWrap_t Hal_Wrap( u8 cm ) {
    return cm & G_TX_CLAMP ? R_WRAP_CLAMP : cm & G_TX_MIRROR ? R_WRAP_MIRROR : R_WRAP_REPEAT;
}

/* a tile's wrap in one direction (span: its lower-right less upper-left corner, 10.2): a mask smaller than the
   tile repeats every 1 << mask texels even when the tile clamps, since the texture is then that one period
   (Hal_GetTexture) */
static rWrap_t Hal_TileWrap( u8 cm, u8 mask, s32 span ) {
    rWrap_t wrap = Hal_Wrap( cm );

    if ( mask != 0 && wrap == R_WRAP_CLAMP && ( 1 << mask ) < ( span >> 2 ) + 1 ) {
        wrap = R_WRAP_REPEAT;
    }
    return wrap;
}

/* whether the combiner reads texel n (0 or 1) */
static s32 Hal_ReadsTexel( const rState_t *s, s32 n ) {
    u8 texel = n == 0 ? R_CC_TEXEL0 : R_CC_TEXEL1;
    u8 texelAlpha = n == 0 ? R_CC_TEXEL0_ALPHA : R_CC_TEXEL1_ALPHA;
    s32 c, i;

    for ( c = 0; c < s->cycles; c++ ) {
        for ( i = 0; i < 4; i++ ) {
            if ( s->color[c][i] == texel || s->color[c][i] == texelAlpha || s->alpha[c][i] == texel ) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* ===== Wide screens ===== */

/*
With an aspect wider than 4:3 the targets have a margin left and right of the 320x240 screen, hal_margin pixels
wide (R_ScreenMargin, fetched for each task). The game's coordinates stay the 4:3 screen's, so everything it draws
lands in the centred 4:3 area as it did; only these draw into the margins:

- 3D views, hor+: a view whose scissor meets an edge of the screen reaches the wide screen's edge on that side, with
  the projection as it is, so the vertical field of view stays and the horizontal one widens. Its viewport's centre
  moves by half its growth, so that a view at both edges stays centred and the two views of the split screen
  (each at one edge) stay split down the middle, each centred in its wider half (Hal_ViewShift).
- Untextured rectangles across the whole width (the fades and the dimming behind the pop-up messages): they are
  widened to the edges, so that a fade leaves no bars.
- A fill-mode rectangle across the whole screen is a clear: it is drawn in the 4:3 area and kept, and its colour
  fills the margins only once a 3D view draws into them, so that a screen of 2D alone (the menus clear to grey
  behind their images) shows black bars, and a 3D scene shows its clear colour at the sides.

The margins of each framebuffer are cleared to black when a task first draws into it. Textured 2D (images, text,
the HUD) stays where the game puts it, in the 4:3 area; with hud_anchor = view, the HUD the game marks as a
split-screen view's (G_PORT_HUDVIEW, hal_gfx_hud_view) moves with that view's centre instead, by half the margin
(Hal_HudShift), so that it keeps its place in the widened view.
*/

static float hal_margin;            /* R_ScreenMargin() for this task (0 at 4:3) */
static u32 hal_marginTask[3];       /* per framebuffer: the task that last cleared its margins */
static struct {
    s32 valid;
    const void *target;
    rState_t state;
    float y0, y1;                   /* in the framebuffer's rows */
} hal_clear;                        /* the clear that has not filled the margins yet */

/* the edge beyond the margins, for a scissor or a rectangle widened to the wide screen's edge */
static s32 Hal_WideEdge( void ) {
    return (s32)ceilf( hal_margin ) + 1;
}

/* whether the span x0..x1 of the colour image's columns covers the screen's 320 */
static s32 Hal_SpansScreen( float x0, float x1 ) {
    return x0 + hal_gs.originX <= 0.0f && x1 + hal_gs.originX >= R_SCREEN_WIDTH;
}

/* s's scissor out to the wide screen's edge where it meets the screen's (left, right: which edges it meets);
   whether any did */
static s32 Hal_WidenScissor( rState_t *s ) {
    s32 left = s->scissor[0] <= 0, right = s->scissor[2] >= R_SCREEN_WIDTH;

    if ( left ) {
        s->scissor[0] = -Hal_WideEdge();
    }
    if ( right ) {
        s->scissor[2] = R_SCREEN_WIDTH + Hal_WideEdge();
    }
    return left || right;
}

/* the pixels by which the current view's centre moves: half the margin away from an edge of the screen its
   scissor meets, towards the one it does not (0 for a view across the whole width) */
static float Hal_ViewShift( void ) {
    s32 x0 = ( hal_gs.scissor[0] >> 2 ) + hal_gs.originX, x1 = ( ( hal_gs.scissor[2] + 3 ) >> 2 ) + hal_gs.originX;

    return ( ( x1 >= R_SCREEN_WIDTH ) - ( x0 <= 0 ) ) * hal_margin / 2.0f;
}

static void Hal_QuadFlip( const rState_t *s, float x0, float y0, float x1, float y1, float u0, float v0, float u1,
                          float v1, s32 flip );

/* the x shift of the 2D rectangle from x0 to x1 (the colour image's columns): half the margin towards the side of
   the view whose HUD is drawn, with hud_anchor = view (none for one across the screen, which Hal_WidenRect may
   widen); its scissor then reaches into that side's margin */
static float Hal_HudShift( rState_t *s, float x0, float x1 ) {
    if ( hal_margin == 0.0f || hal_gs.hudSide == 0 || !port_settings.hudView || Hal_SpansScreen( x0, x1 ) ) {
        return 0.0f;
    }
    if ( hal_gs.hudSide < 0 && s->scissor[0] <= 0 ) {
        s->scissor[0] = -Hal_WideEdge();
    } else if ( hal_gs.hudSide > 0 && s->scissor[2] >= R_SCREEN_WIDTH ) {
        s->scissor[2] = R_SCREEN_WIDTH + Hal_WideEdge();
    }
    return hal_gs.hudSide * hal_margin / 2.0f;
}

/* the kept clear's colour into the margins of its target (a 3D view is about to draw into them) */
static void Hal_FlushClear( void ) {
    float ox = (float)hal_gs.originX, oy = (float)hal_gs.originY;
    float edge = (float)Hal_WideEdge();

    if ( !hal_clear.valid || hal_clear.target != hal_gs.colorImage ) {
        return;
    }
    hal_clear.valid = FALSE;
    Hal_QuadFlip( &hal_clear.state, -edge - ox, hal_clear.y0 - oy, -ox, hal_clear.y1 - oy, 0, 0, 0, 0, FALSE );
    Hal_QuadFlip( &hal_clear.state, R_SCREEN_WIDTH - ox, hal_clear.y0 - oy, R_SCREEN_WIDTH + edge - ox,
                  hal_clear.y1 - oy, 0, 0, 0, 0, FALSE );
}

/* an untextured rectangle from x0 to x1 (the colour image's columns) in state s: widened to the wide screen's
   edges when it spans the screen; a fill across the whole screen is kept as the clear (Hal_FlushClear) instead.
   Whether it was widened */
static s32 Hal_WidenRect( rState_t *s, float *x0, float y0, float *x1, float y1 ) {
    if ( hal_margin == 0.0f || !Hal_SpansScreen( *x0, *x1 ) || s->scissor[0] > 0 ||
         s->scissor[2] < R_SCREEN_WIDTH ) {
        return FALSE;
    }
    if ( s->mode == R_MODE_FILL ) {
        if ( y0 + hal_gs.originY <= 0.0f && y1 + hal_gs.originY >= R_SCREEN_HEIGHT ) {
            hal_clear.valid = TRUE;
            hal_clear.target = hal_gs.colorImage;
            hal_clear.state = *s;
            Hal_WidenScissor( &hal_clear.state );
            hal_clear.y0 = y0 + hal_gs.originY;
            hal_clear.y1 = y1 + hal_gs.originY;
        }
        return FALSE;
    }
    Hal_WidenScissor( s );
    *x0 = -Hal_WideEdge() - hal_gs.originX;
    *x1 = R_SCREEN_WIDTH + Hal_WideEdge() - hal_gs.originX;
    return TRUE;
}

/* ===== Rectangles ===== */

static void Hal_Vertex( rVertex_t *v, float x, float y, float u, float t ) {
    v->pos[0] = ( x + hal_gs.originX ) / ( R_SCREEN_WIDTH / 2 ) - 1.0f;
    v->pos[1] = 1.0f - ( y + hal_gs.originY ) / ( R_SCREEN_HEIGHT / 2 );
    v->pos[2] = 0.0f;
    v->pos[3] = 1.0f;
    v->uv[0] = u;
    v->uv[1] = t;
    v->shade[0] = v->shade[1] = v->shade[2] = v->shade[3] = 0.0f;
}

/* a screen-space quad from (x0, y0) to (x1, y1), its texture coordinates from (u0, v0) to (u1, v1); flipped, u
   runs down the quad and v across it */
static void Hal_QuadFlip( const rState_t *s, float x0, float y0, float x1, float y1, float u0, float v0, float u1,
                          float v1, s32 flip ) {
    rVertex_t q[6];
    rState_t rect = *s;

    rect.rect = TRUE;
    Hal_Vertex( &q[0], x0, y0, u0, v0 );
    Hal_Vertex( &q[1], x1, y0, flip ? u0 : u1, flip ? v1 : v0 );
    Hal_Vertex( &q[2], x0, y1, flip ? u1 : u0, flip ? v0 : v1 );
    q[3] = q[1];
    Hal_Vertex( &q[4], x1, y1, u1, v1 );
    q[5] = q[2];
    R_DrawTriangles( &rect, q, 6 );
    if ( interp_on ) {
        Interp_Draw( &rect, q, NULL, 6 );
    }
}

static void Hal_Quad( const rState_t *s, float x0, float y0, float x1, float y1, float u0, float v0, float u1,
                      float v1 ) {
    Hal_QuadFlip( s, x0, y0, x1, y1, u0, v0, u1, v1, FALSE );
}

/* G_FILLRECT: in fill and copy modes the lower-right corner is inclusive */
static void Hal_FillRect( u32 w0, u32 w1 ) {
    float x0 = ( w1 >> 12 & 0xFFF ) / 4.0f, y0 = ( w1 & 0xFFF ) / 4.0f;
    float x1 = ( w0 >> 12 & 0xFFF ) / 4.0f, y1 = ( w0 & 0xFFF ) / 4.0f;
    u32 cycle = Hal_CycleType();
    rState_t s;
    float shift;

    if ( hal_gs.toDepth ) {
        /* the depth buffer's clear */
        R_ClearDepth();
        if ( interp_on ) {
            Interp_ClearDepth();
        }
        return;
    }
    if ( cycle == G_CYC_FILL || cycle == G_CYC_COPY ) {
        x0 = (s32)x0;
        y0 = (s32)y0;
        x1 = (s32)x1 + 1;
        y1 = (s32)y1 + 1;
    }
    Hal_BuildState( &s );
    shift = Hal_HudShift( &s, x0, x1 );
    Hal_WidenRect( &s, &x0, y0, &x1, y1 );
    Hal_Quad( &s, x0 + shift, y0, x1 + shift, y1, 0, 0, 0, 0 );
}

/* G_TEXRECT and G_TEXRECTFLIP (flip: S steps down the rectangle by dsdx and T across it by dtdy), with their two
   RDPHALF commands */
static void Hal_TexRect( const Gfx *cmd, s32 flip ) {
    u32 w0 = cmd[0].words.w0, w1 = cmd[0].words.w1;
    u32 h1 = cmd[1].words.w1, h2 = cmd[2].words.w1;
    float xh = ( w0 >> 12 & 0xFFF ) / 4.0f, yh = ( w0 & 0xFFF ) / 4.0f;
    float xl = ( w1 >> 12 & 0xFFF ) / 4.0f, yl = ( w1 & 0xFFF ) / 4.0f;
    s32 t = w1 >> 24 & 7;
    float s0 = (s16)( h1 >> 16 ) / 32.0f, t0 = (s16)( h1 & 0xFFFF ) / 32.0f;
    float dsdx = (s16)( h2 >> 16 ) / 1024.0f, dtdy = (s16)( h2 & 0xFFFF ) / 1024.0f;
    const halTile_t *tile = &hal_gs.tiles[t];
    u32 cycle = Hal_CycleType();
    s32 width, height;
    rState_t s;
    float s1, t1, ox, oy, shift;

    if ( hal_gs.toDepth ) {
        return;
    }
    Hal_BuildState( &s );
    if ( cycle == G_CYC_COPY ) {
        /* copy mode moves 4 texels a step: the rectangle's corner is inclusive, and dsdx is 4 per pixel */
        xl = (s32)xl;
        yl = (s32)yl;
        xh = (s32)xh + 1;
        yh = (s32)yh + 1;
        dsdx /= 4.0f;
    } else if ( cycle == G_CYC_FILL ) {
        xh = (s32)xh + 1;
        yh = (s32)yh + 1;
    }
    shift = Hal_HudShift( &s, xl, xh );
    if ( s.mode == R_MODE_COMBINE && !Hal_ReadsTexel( &s, 0 ) && !Hal_ReadsTexel( &s, 1 ) ) {
        /* a rectangle of the combiner's colour (the opening's fades over its logos): no texture read */
        Hal_WidenRect( &s, &xl, yl, &xh, yh );
        Hal_Quad( &s, xl + shift, yl, xh + shift, yh, 0.0f, 0.0f, 0.0f, 0.0f );
        return;
    }
    if ( s.cycles == 2 ) {
        s.texture[1] = Hal_GetTexture( ( t + 1 ) & 7, &width, &height );
    }
    s.texture[0] = Hal_GetTexture( t, &width, &height );
    if ( s.texture[0] == NULL ) {
        return;
    }
    if ( s.texture[1] == NULL ) {
        s.texture[1] = s.texture[0];
    }
    s.linear[0] = s.linear[1] = cycle != G_CYC_COPY && ( hal_gs.modeH >> G_MDSFT_TEXTFILT & 3 ) != 0;
    s.wrapS[0] = s.wrapS[1] = Hal_TileWrap( tile->cms, tile->masks, tile->lrs - tile->uls );
    s.wrapT[0] = s.wrapT[1] = Hal_TileWrap( tile->cmt, tile->maskt, tile->lrt - tile->ult );
    s1 = s0 + ( flip ? yh - yl : xh - xl ) * dsdx;
    t1 = t0 + ( flip ? xh - xl : yh - yl ) * dtdy;
    ox = ( tile->uls >> 2 );
    oy = ( tile->ult >> 2 );
    Hal_QuadFlip( &s, xl + shift, yl, xh + shift, yh, ( s0 - ox ) / width, ( t0 - oy ) / height, ( s1 - ox ) / width,
                  ( t1 - oy ) / height, flip );
}

/* ===== Native 2D: colour-indexed images and glyphs ===== */

/*
The port's own commands, two words each, which the game's 2D drawing puts in the list under TARGET_NATIVE in place
of texture-memory loads and rectangles. Each draws one quad of one texture, in the list's order and state, through
the palette loaded at texture-memory address 256 before it (G_LOADTLUT, still sent by the game), in copy mode.

G_PORT_CIIMAGE, from Draw_CiImage (hal_gfx_ci_image): a whole CI4 or CI8 image.
  word 0: w0 = G_PORT_CIIMAGE << 24 | x << 12 | y            w1 = the pixels
  word 1: w0 = G_PORT_CIIMAGE << 24 | ci4 << 16 | height     w1 = stripWidth << 16 | restWidth
The pixels are stored as Draw_CiImage draws them: the image's left stripWidth columns row after row, then its
right restWidth columns (0 when stripWidth covers the padded width) row after row; each width is a power of two,
and the quad covers both, padding included, as the strips do.

G_PORT_CI4TILE, from Txt_DrawGlyphs (hal_gfx_ci4_tile): a width by height CI4 tile of a larger image.
  word 0: w0 = G_PORT_CI4TILE << 24 | x << 12 | y            w1 = the tile's first texel's byte
  word 1: w0 = G_PORT_CI4TILE << 24 | width << 12 | height   w1 = the image's row length in bytes
*/

#define G_PORT_CIIMAGE  0x40        /* no microcode command has these numbers */
#define G_PORT_CI4TILE  0x41
#define G_PORT_HUDVIEW  0x42        /* one word: w1 = the side of the view whose HUD follows (hal_gfx_hud_view) */

/* whether a quad at (x, y) of width by height can be a native command: the rectangles' negative corners are
   clamped by the texture rectangle macros, which offset the texture coordinates of each strip on its own (by a
   quarter texel a pixel in T), and their corners are 10.2 fields */
static s32 Hal_NativeCorner( s32 x, s32 y, s32 width, s32 height ) {
    return x >= 0 && y >= 0 && width > 0 && height > 0 && x + width <= 1024 && y + height <= 1024;
}

s32 hal_gfx_ci_image( Gfx **gdl, s32 ci4, s32 x, s32 y, s32 stripWidth, s32 restWidth, s32 height,
                      const void *pixels ) {
    Gfx *g = *gdl;
    s32 minWidth = ci4 ? 16 : 8;    /* a texture-memory word a row */

    /* a strip of rows narrower than a texture-memory word is read a word a row: those images keep their strips */
    if ( !Hal_NativeCorner( x, y, stripWidth + restWidth, height ) || stripWidth < minWidth ||
         ( restWidth != 0 && restWidth < minWidth ) ) {
        return FALSE;
    }
    g[0].words.w0 = (u32)G_PORT_CIIMAGE << 24 | (u32)x << 12 | (u32)y;
    g[0].words.w1 = (uintptr_t)pixels;
    g[1].words.w0 = (u32)G_PORT_CIIMAGE << 24 | ( ci4 ? 1u : 0u ) << 16 | (u32)height;
    g[1].words.w1 = (uintptr_t)stripWidth << 16 | (uintptr_t)restWidth;
    *gdl = g + 2;
    return TRUE;
}

void hal_gfx_hud_view( Gfx **gdl, s32 side ) {
    Gfx *g = *gdl;

    g->words.w0 = (u32)G_PORT_HUDVIEW << 24;
    g->words.w1 = (uintptr_t)( side + 1 );
    *gdl = g + 1;
}

s32 hal_gfx_ci4_tile( Gfx **gdl, s32 x, s32 y, const u8 *image, s32 imageWidth, s32 s, s32 t, s32 width,
                      s32 height ) {
    Gfx *g = *gdl;

    /* a tile must start on a byte */
    if ( !Hal_NativeCorner( x, y, width, height ) || ( s & 1 ) || width > 0xFFF || height > 0xFFF ) {
        return FALSE;
    }
    g[0].words.w0 = (u32)G_PORT_CI4TILE << 24 | (u32)x << 12 | (u32)y;
    g[0].words.w1 = (uintptr_t)( image + (size_t)t * ( imageWidth / 2 ) + s / 2 );
    g[1].words.w0 = (u32)G_PORT_CI4TILE << 24 | (u32)width << 12 | (u32)height;
    g[1].words.w1 = (uintptr_t)( imageWidth / 2 );
    *gdl = g + 2;
    return TRUE;
}

/* the texture of a native command: a left block of leftWidth texels a row (leftStride bytes apart) and a right
   block of rightWidth (none when 0) side by side, height rows, through the palette loaded at 256 */
static rTexture_t *Hal_CiTexture( s32 ci4, const u8 *left, u32 leftStride, s32 leftWidth, const u8 *right,
                                  u32 rightStride, s32 rightWidth, s32 height ) {
    const halLoad_t *tlut = Hal_FindLoad( 256, TRUE );
    s32 ia = ( hal_gs.modeH >> G_MDSFT_TEXTLUT & 3 ) == 3;
    s32 width = leftWidth + rightWidth;
    const u16 *palette;
    u32 key, bucket;
    u64 hash;
    halTexture_t *tex;
    s32 x, y;

    if ( tlut == NULL ) {
        Hal_Skip( G_LOADTLUT, "missing for a CI tile" );
        return NULL;
    }
    palette = (const u16 *)tlut->src + ( 256 - tlut->tmem );
    hash = Hal_Hash( 0xCBF29CE484222325ULL, left, (size_t)leftStride * ( height - 1 ) + ( ci4 ? leftWidth / 2 : leftWidth ) );
    if ( rightWidth != 0 ) {
        hash = Hal_Hash( hash, right, (size_t)rightStride * ( height - 1 ) + ( ci4 ? rightWidth / 2 : rightWidth ) );
    }
    hash = Hal_Hash( hash, (const u8 *)palette, ( ci4 ? 16 : 256 ) * 2 );
    key = 0x10000 | G_IM_FMT_CI << 8 | ( ci4 ? G_IM_SIZ_4b : G_IM_SIZ_8b ) << 4 | ia;
    bucket = (u32)( ( (uintptr_t)left >> 3 ) ^ hash ) % HAL_TEX_BUCKETS;
    for ( tex = hal_textures[bucket]; tex != NULL; tex = tex->next ) {
        if ( tex->src == left && tex->palette == palette && tex->key == key && tex->width == width &&
             tex->height == height && tex->stride == ( leftStride << 16 | (u32)leftWidth ) && tex->hash == hash ) {
            tex->lastUsed = hal_tasks;
            return tex->texture;
        }
    }

    if ( hal_texelsSize < (size_t)width * height * 4 ) {
        hal_texelsSize = (size_t)width * height * 4;
        hal_texels = realloc( hal_texels, hal_texelsSize );
    }
    for ( y = 0; y < height; y++ ) {
        u8 *out = hal_texels + (size_t)y * width * 4;

        for ( x = 0; x < width; x++, out += 4 ) {
            const u8 *row = x < leftWidth ? left + (size_t)leftStride * y : right + (size_t)rightStride * y;
            s32 col = x < leftWidth ? x : x - leftWidth;
            u32 v = !ci4 ? row[col] : col & 1 ? row[col >> 1] & 0xF : row[col >> 1] >> 4;

            Hal_PaletteColour( out, palette, v, ia );
        }
    }
    tex = malloc( sizeof( *tex ) );
    tex->src = left;
    tex->palette = palette;
    tex->key = key;
    tex->width = width;
    tex->height = height;
    tex->stride = leftStride << 16 | (u32)leftWidth;
    tex->hash = hash;
    tex->lastUsed = hal_tasks;
    tex->texture = R_CreateTexture( width, height, hal_texels );
    tex->next = hal_textures[bucket];
    hal_textures[bucket] = tex;
    return tex->texture;
}

/* a native command's quad of texture at (x, y), width by height pixels, one texel a pixel as copy mode draws */
static void Hal_NativeQuad( u8 op, rTexture_t *texture, s32 x, s32 y, s32 width, s32 height ) {
    rState_t s;
    float shift;

    if ( texture == NULL || hal_gs.toDepth ) {
        return;
    }
    if ( Hal_CycleType() != G_CYC_COPY ) {
        Hal_Skip( op, "outside copy mode" );
        return;
    }
    Hal_BuildState( &s );
    s.texture[0] = s.texture[1] = texture;
    s.linear[0] = s.linear[1] = FALSE;
    s.wrapS[0] = s.wrapS[1] = s.wrapT[0] = s.wrapT[1] = R_WRAP_CLAMP;
    shift = Hal_HudShift( &s, x, x + width );
    Hal_Quad( &s, x + shift, y, x + width + shift, y + height, 0.0f, 0.0f, 1.0f, 1.0f );
}

/* G_PORT_CIIMAGE, both words */
static void Hal_CiImage( const Gfx *cmd ) {
    u32 w0 = cmd[0].words.w0, h0 = cmd[1].words.w0;
    uintptr_t h1 = cmd[1].words.w1;
    const u8 *pixels = (const u8 *)cmd[0].words.w1;
    s32 ci4 = h0 >> 16 & 1, height = h0 & 0xFFFF;
    s32 stripWidth = h1 >> 16 & 0xFFFF, restWidth = h1 & 0xFFFF;
    u32 leftStride = ci4 ? stripWidth / 2 : stripWidth, rightStride = ci4 ? restWidth / 2 : restWidth;

    if ( hal_gs.toDepth ) {
        return;
    }
    Hal_NativeQuad( G_PORT_CIIMAGE,
                    Hal_CiTexture( ci4, pixels, leftStride, stripWidth, pixels + (size_t)leftStride * height,
                                   rightStride, restWidth, height ),
                    w0 >> 12 & 0xFFF, w0 & 0xFFF, stripWidth + restWidth, height );
}

/* G_PORT_CI4TILE, both words */
static void Hal_Ci4Tile( const Gfx *cmd ) {
    u32 w0 = cmd[0].words.w0, h0 = cmd[1].words.w0;
    s32 width = h0 >> 12 & 0xFFF, height = h0 & 0xFFF;

    if ( hal_gs.toDepth ) {
        return;
    }
    Hal_NativeQuad( G_PORT_CI4TILE,
                    Hal_CiTexture( TRUE, (const u8 *)cmd[0].words.w1, (u32)cmd[1].words.w1, width, NULL, 0, 0,
                                   height ),
                    w0 >> 12 & 0xFFF, w0 & 0xFFF, width, height );
}

/* ===== Geometry: matrices, vertices, lights and triangles ===== */

/*
The vertex commands' semantics, from gbi.h's encodings and the game's use: a vertex is transformed when it is
loaded, by the modelview matrix (gSPMatrix without G_MTX_PROJECTION, with a stack for G_MTX_PUSH) and the
projection, then mapped by the viewport into the screen; with G_LIGHTING its normal is lit by the directional
lights and the ambient light; with G_TEXTURE_GEN its texture coordinates come from the normal and the LookAt
directions; with G_FOG its shade alpha is the fog factor (gSPFogPosition's multiplier and offset over the screen
depth). Matrices are row-major and multiply row vectors, as gu builds them. The triangles go to the renderer in
batches, one for each run of triangles drawn in the same state.
*/

#define HAL_VERTICES    64
#define HAL_MTX_DEPTH   32
#define HAL_LIGHTS      10          /* LookAt X and Y, then up to 8 lights */
#define HAL_BATCH       ( 3 * 2048 )

typedef struct {
    float pos[4];                   /* clip space, viewport applied */
    float shade[4];
    float s, t;                     /* texture coordinates in texels, gSPTexture's scale applied */
    float obj[3];                   /* frame interpolation: the position in object space */
    s32 xform;                      /* and its transform (Interp_Xform) */
} halVertex_t;

static struct {
    float projection[4][4];
    float modelview[HAL_MTX_DEPTH][4][4];
    s32 depth;
    /* frame interpolation: the Mtx addresses the matrices came from (0: a product the recorder does not follow) */
    uintptr_t mvKey[HAL_MTX_DEPTH];
    uintptr_t projKey, viewKey;
    s32 projMuls;
    float mvp[4][4];
    s32 mvpValid;
    float vscale[3], vtrans[3];     /* the viewport, in screen pixels */
    u8 lights[HAL_LIGHTS][16];      /* Light_t, by gSPLight's slot */
    s32 numLights;
    s16 fogMul, fogOffset;
    float texScaleS, texScaleT;
    u8 texTile, texOn;
    halVertex_t vtx[HAL_VERTICES];
} hal_geo;

static rVertex_t hal_batch[HAL_BATCH];
static s32 hal_batchCount;
static s32 hal_batchLines;          /* the batch holds lines (G_LINE3D), not triangles */
static rState_t hal_batchState;
static interpSource_t hal_batchSrc[HAL_BATCH];  /* frame interpolation: where each batch vertex came from */
static float hal_batchTex[2][4];    /* per texture: width, height, uls, ult in texels */
static float hal_batchShift[2][2];  /* per texture: s and t factors of the tile's shifts */

static void Hal_MtxMul( float out[4][4], const float a[4][4], const float b[4][4] ) {
    float r[4][4];
    s32 i, j;

    for ( i = 0; i < 4; i++ ) {
        for ( j = 0; j < 4; j++ ) {
            r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
        }
    }
    __builtin_memcpy( out, r, sizeof( r ) );
}

/* an Mtx as guMtxF2L stores it: 16.16 fixed point, the integer halves of the elements, two to a word, then the
   fractions, read as words so that the host's byte order does not matter */
static void Hal_LoadMtx( float out[4][4], const void *mtx ) {
    const u32 *w = mtx;
    s32 i, j;

    for ( i = 0; i < 4; i++ ) {
        for ( j = 0; j < 4; j++ ) {
            u32 hi = w[i * 2 + j / 2], lo = w[8 + i * 2 + j / 2];
            u32 ip = j & 1 ? hi & 0xFFFF : hi >> 16;
            u32 fp = j & 1 ? lo & 0xFFFF : lo >> 16;

            out[i][j] = (s32)( ip << 16 | fp ) / 65536.0f;
        }
    }
}

static void Hal_Matrix( u32 w0, uintptr_t w1 ) {
    u32 flags = ( w0 & 0xFF ) ^ G_MTX_PUSH;
    float m[4][4];

    Hal_LoadMtx( m, (const void *)w1 );
    if ( interp_on ) {
        Interp_Matrix( w1, m );
    }
    if ( flags & G_MTX_PROJECTION ) {
        if ( flags & G_MTX_LOAD ) {
            __builtin_memcpy( hal_geo.projection, m, sizeof( m ) );
            hal_geo.projKey = w1;
            hal_geo.viewKey = 0;
            hal_geo.projMuls = 0;
        } else {
            Hal_MtxMul( hal_geo.projection, m, hal_geo.projection );
            /* a camera: its view times the loaded projection */
            if ( hal_geo.projMuls++ == 0 ) {
                hal_geo.viewKey = w1;
            } else {
                hal_geo.projKey = 0;
            }
        }
    } else {
        if ( ( flags & G_MTX_PUSH ) && hal_geo.depth < HAL_MTX_DEPTH - 1 ) {
            __builtin_memcpy( hal_geo.modelview[hal_geo.depth + 1], hal_geo.modelview[hal_geo.depth], sizeof( m ) );
            hal_geo.mvKey[hal_geo.depth + 1] = hal_geo.mvKey[hal_geo.depth];
            hal_geo.depth++;
        }
        if ( flags & G_MTX_LOAD ) {
            __builtin_memcpy( hal_geo.modelview[hal_geo.depth], m, sizeof( m ) );
            hal_geo.mvKey[hal_geo.depth] = w1;
        } else {
            Hal_MtxMul( hal_geo.modelview[hal_geo.depth], m, hal_geo.modelview[hal_geo.depth] );
            hal_geo.mvKey[hal_geo.depth] = 0;
        }
    }
    hal_geo.mvpValid = FALSE;
}

static void Hal_PopMatrix( uintptr_t w1 ) {
    u32 n = (u32)w1 / 64;

    hal_geo.depth = hal_geo.depth > (s32)n ? hal_geo.depth - (s32)n : 0;
    hal_geo.mvpValid = FALSE;
}

static void Hal_Normalize( float *v ) {
    float len = sqrtf( v[0] * v[0] + v[1] * v[1] + v[2] * v[2] );

    if ( len > 0.0f ) {
        v[0] /= len;
        v[1] /= len;
        v[2] /= len;
    }
}

/* the direction of light slot i, normalized */
static void Hal_LightDir( float *out, s32 i ) {
    out[0] = (s8)hal_geo.lights[i][8];
    out[1] = (s8)hal_geo.lights[i][9];
    out[2] = (s8)hal_geo.lights[i][10];
    Hal_Normalize( out );
}

/* G_VTX: n vertices from v into the buffer from v0 */
static void Hal_Vertices( const Vtx *v, s32 n, s32 v0 ) {
    const float( *mv )[4];
    float shift = hal_margin != 0.0f ? Hal_ViewShift() : 0.0f;
    s32 i, k, xform = -1;

    if ( v0 < 0 || n < 0 || v0 + n > HAL_VERTICES ) {
        Hal_Skip( G_VTX, "out of the vertex buffer" );
        return;
    }
    mv = hal_geo.modelview[hal_geo.depth];
    if ( !hal_geo.mvpValid ) {
        Hal_MtxMul( hal_geo.mvp, mv, hal_geo.projection );
        hal_geo.mvpValid = TRUE;
    }
    if ( interp_on && hal_geo.mvKey[hal_geo.depth] != 0 && hal_geo.projKey != 0 ) {
        /* the transform below, for the in-between frames */
        interpXform_t x;

        x.mv = hal_geo.mvKey[hal_geo.depth];
        x.view = hal_geo.viewKey;
        x.proj = hal_geo.projKey;
        x.ax = hal_geo.vscale[0] / ( R_SCREEN_WIDTH / 2 );
        x.bx = ( hal_geo.vtrans[0] + hal_gs.originX ) / ( R_SCREEN_WIDTH / 2 ) - 1.0f + shift / ( R_SCREEN_WIDTH / 2 );
        x.ay = hal_geo.vscale[1] / ( R_SCREEN_HEIGHT / 2 );
        x.by = 1.0f - ( hal_geo.vtrans[1] + hal_gs.originY ) / ( R_SCREEN_HEIGHT / 2 );
        x.fog = ( hal_gs.geometry & G_FOG ) != 0;
        x.fogMul = hal_geo.fogMul;
        x.fogOffset = hal_geo.fogOffset;
        xform = Interp_Xform( &x );
    }
    for ( i = 0; i < n; i++, v++ ) {
        halVertex_t *out = &hal_geo.vtx[v0 + i];
        float in[3] = { v->v.ob[0], v->v.ob[1], v->v.ob[2] };
        float c[4];

        for ( k = 0; k < 4; k++ ) {
            c[k] = in[0] * hal_geo.mvp[0][k] + in[1] * hal_geo.mvp[1][k] + in[2] * hal_geo.mvp[2][k] +
                   hal_geo.mvp[3][k];
        }
        /* the viewport, then back to the whole screen's clip space (w kept, for perspective) */
        out->pos[0] = c[0] * hal_geo.vscale[0] / ( R_SCREEN_WIDTH / 2 ) +
                      c[3] * ( ( hal_geo.vtrans[0] + hal_gs.originX ) / ( R_SCREEN_WIDTH / 2 ) - 1.0f );
        if ( shift != 0.0f ) {
            /* a wide screen: the view's centre in its widened scissor */
            out->pos[0] += c[3] * shift / ( R_SCREEN_WIDTH / 2 );
        }
        out->pos[1] = c[1] * hal_geo.vscale[1] / ( R_SCREEN_HEIGHT / 2 ) +
                      c[3] * ( 1.0f - ( hal_geo.vtrans[1] + hal_gs.originY ) / ( R_SCREEN_HEIGHT / 2 ) );
        out->pos[2] = c[2];
        out->pos[3] = c[3];
        out->s = v->v.tc[0] * hal_geo.texScaleS / 32.0f;
        out->t = v->v.tc[1] * hal_geo.texScaleT / 32.0f;
        out->xform = xform;
        __builtin_memcpy( out->obj, in, sizeof( in ) );

        if ( hal_gs.geometry & G_LIGHTING ) {
            float nrm[3], dir[3];
            s32 l;

            for ( k = 0; k < 3; k++ ) {
                nrm[k] = v->n.n[0] * mv[0][k] + v->n.n[1] * mv[1][k] + v->n.n[2] * mv[2][k];
            }
            Hal_Normalize( nrm );
            /* the ambient light follows the directional ones */
            for ( k = 0; k < 3; k++ ) {
                out->shade[k] = hal_geo.lights[2 + hal_geo.numLights][k] / 255.0f;
            }
            for ( l = 0; l < hal_geo.numLights; l++ ) {
                float d;

                Hal_LightDir( dir, 2 + l );
                d = nrm[0] * dir[0] + nrm[1] * dir[1] + nrm[2] * dir[2];
                if ( d > 0.0f ) {
                    for ( k = 0; k < 3; k++ ) {
                        out->shade[k] += d * hal_geo.lights[2 + l][k] / 255.0f;
                    }
                }
            }
            for ( k = 0; k < 3; k++ ) {
                if ( out->shade[k] > 1.0f ) {
                    out->shade[k] = 1.0f;
                }
            }
            out->shade[3] = v->n.a / 255.0f;
            if ( hal_gs.geometry & G_TEXTURE_GEN ) {
                /* the normal's projections on the LookAt X and Y directions, from -1..1 to the texture's range */
                Hal_LightDir( dir, 0 );
                out->s = ( nrm[0] * dir[0] + nrm[1] * dir[1] + nrm[2] * dir[2] + 1.0f ) * 16384.0f *
                         hal_geo.texScaleS / 32.0f;
                Hal_LightDir( dir, 1 );
                out->t = ( nrm[0] * dir[0] + nrm[1] * dir[1] + nrm[2] * dir[2] + 1.0f ) * 16384.0f *
                         hal_geo.texScaleT / 32.0f;
            }
        } else {
            for ( k = 0; k < 4; k++ ) {
                out->shade[k] = v->v.cn[k] / 255.0f;
            }
        }
        if ( hal_gs.geometry & G_FOG ) {
            /* the fog factor of the vertex: gSPFogPosition( min, max ) sends fogMul = 128000 / ( max - min ) and
               fogOffset = ( 500 - min ) * 256 / ( max - min ), so z / w * fogMul + fogOffset is 0 at min and 256 at
               max, where min and max run from 0 at the near plane to 1000 at the far plane; it is clamped to the
               shade alpha's 0..255 here, at the vertex, and interpolated over the screen (rState_t.fogShade). A
               vertex behind the eye takes the near plane's */
            float depth = c[3] > 0.0f ? c[2] / c[3] : -1.0f;
            float fog = depth * hal_geo.fogMul + hal_geo.fogOffset;

            out->shade[3] = ( fog < 0.0f ? 0.0f : fog > 255.0f ? 255.0f : fog ) / 255.0f;
        }
    }
}

/* the batch's texture t (texel 0 or 1) from tile tile */
static rTexture_t *Hal_BatchTexture( s32 t, s32 tile ) {
    const halTile_t *d = &hal_gs.tiles[tile];
    s32 width, height;
    rTexture_t *tex = Hal_GetTexture( tile, &width, &height );
    s32 k;

    if ( tex == NULL ) {
        return NULL;
    }
    hal_batchTex[t][0] = width;
    hal_batchTex[t][1] = height;
    hal_batchTex[t][2] = d->uls >> 2;
    hal_batchTex[t][3] = d->ult >> 2;
    for ( k = 0; k < 2; k++ ) {
        u8 shift = k == 0 ? d->shifts : d->shiftt;

        hal_batchShift[t][k] = shift == 0 ? 1.0f : shift <= 10 ? 1.0f / ( 1 << shift ) : (float)( 1 << ( 16 - shift ) );
    }
    hal_batchState.wrapS[t] = Hal_TileWrap( d->cms, d->masks, d->lrs - d->uls );
    hal_batchState.wrapT[t] = Hal_TileWrap( d->cmt, d->maskt, d->lrt - d->ult );
    return tex;
}

static void Hal_FlushTriangles( void ) {
    if ( hal_batchCount != 0 ) {
        R_DrawTriangles( &hal_batchState, hal_batch, hal_batchCount );
        if ( interp_on ) {
            Interp_Draw( &hal_batchState, hal_batch, hal_batchSrc, hal_batchCount );
        }
        hal_batchCount = 0;
    }
}

/* the state of the triangles that follow */
static void Hal_BeginBatch( void ) {
    rState_t *s = &hal_batchState;
    u32 geometry = hal_gs.geometry;

    Hal_BuildState( s );
    if ( hal_geo.texOn ) {
        s->texture[0] = Hal_BatchTexture( 0, hal_geo.texTile );
        if ( s->cycles == 2 && Hal_ReadsTexel( s, 1 ) ) {
            s->texture[1] = Hal_BatchTexture( 1, ( hal_geo.texTile + 1 ) & 7 );
        }
        if ( s->texture[1] == NULL ) {
            s->texture[1] = s->texture[0];
            __builtin_memcpy( hal_batchTex[1], hal_batchTex[0], sizeof( hal_batchTex[0] ) );
            __builtin_memcpy( hal_batchShift[1], hal_batchShift[0], sizeof( hal_batchShift[0] ) );
            s->wrapS[1] = s->wrapS[0];
            s->wrapT[1] = s->wrapT[0];
        }
        s->linear[0] = s->linear[1] = ( hal_gs.modeH >> G_MDSFT_TEXTFILT & 3 ) != 0;
    }
    s->depthTest = ( geometry & G_ZBUFFER ) && ( hal_gs.modeL & Z_CMP );
    s->depthWrite = ( geometry & G_ZBUFFER ) && ( hal_gs.modeL & Z_UPD );
    s->decal = ( hal_gs.modeL & ZMODE_DEC ) == ZMODE_DEC;
    s->fogShade = ( geometry & G_FOG ) != 0;
    s->cull = ( geometry & G_CULL_BOTH ) == G_CULL_BOTH ? R_CULL_BOTH : geometry & G_CULL_BACK ? R_CULL_BACK
            : geometry & G_CULL_FRONT ? R_CULL_FRONT : R_CULL_NONE;
    if ( hal_margin != 0.0f && Hal_WidenScissor( s ) ) {
        /* a 3D view reaches into the margins: the clear's colour first */
        Hal_FlushClear();
    }
}

/* a batch vertex at clip-space pos from vertex v, coloured as flat (smooth shading: v itself) */
static void Hal_BatchVertex( const float *pos, const halVertex_t *v, const halVertex_t *flat ) {
    rVertex_t *out = &hal_batch[hal_batchCount];
    interpSource_t *src = &hal_batchSrc[hal_batchCount++];
    /* bilinear filtering takes texel n at coordinate n, GL at n + 0.5 */
    float half = hal_batchState.linear[0] ? 0.5f : 0.0f;

    __builtin_memcpy( out->pos, pos, sizeof( out->pos ) );
    /* a line's corners are not its vertices: they stay as drawn */
    src->xform = pos == v->pos ? v->xform : -1;
    __builtin_memcpy( src->obj, v->obj, sizeof( src->obj ) );
    __builtin_memcpy( out->shade, ( hal_gs.geometry & G_SHADING_SMOOTH ) ? v->shade : flat->shade,
                      sizeof( out->shade ) );
    if ( hal_gs.geometry & G_FOG ) {
        /* the fog factor is the vertex's own depth, flat shading or not: a flat triangle taking its first vertex's
           would fog each triangle of a quad evenly and differently, a seam along the diagonal (the forest lanes,
           drawn flat, whose far and near corners fog differently); interpolated frames (hal_interp.c) do the same */
        out->shade[3] = v->shade[3];
    }
    if ( hal_batchState.texture[0] != NULL ) {
        out->uv[0] = ( v->s * hal_batchShift[0][0] - hal_batchTex[0][2] + half ) / hal_batchTex[0][0];
        out->uv[1] = ( v->t * hal_batchShift[0][1] - hal_batchTex[0][3] + half ) / hal_batchTex[0][1];
    } else {
        out->uv[0] = out->uv[1] = 0.0f;
    }
}

/* starts a batch of triangles (lines FALSE) or of lines, ending a batch of the other kind */
static void Hal_Batch( s32 vertices, s32 lines ) {
    if ( hal_batchCount != 0 && ( hal_batchLines != lines || hal_batchCount + vertices > HAL_BATCH ) ) {
        Hal_FlushTriangles();
    }
    if ( hal_batchCount == 0 ) {
        Hal_BeginBatch();
        hal_batchLines = lines;
        if ( lines ) {
            /* a line has no facing */
            hal_batchState.cull = R_CULL_NONE;
        }
    }
}

static void Hal_Triangle( s32 a, s32 b, s32 c ) {
    const s32 idx[3] = { a, b, c };
    s32 i;

    if ( a >= HAL_VERTICES || b >= HAL_VERTICES || c >= HAL_VERTICES ) {
        Hal_Skip( G_TRI1, "with a vertex outside the buffer" );
        return;
    }
    if ( hal_gs.toDepth ) {
        return;
    }
    Hal_Batch( 3, FALSE );
    for ( i = 0; i < 3; i++ ) {
        /* flat shading: the first vertex's colour */
        Hal_BatchVertex( hal_geo.vtx[idx[i]].pos, &hal_geo.vtx[idx[i]], &hal_geo.vtx[a] );
    }
}

/* clips the clip-space segment p0-p1 (and its parameter t0-t1 along the line) to the side d0, d1 >= 0 of a plane;
   FALSE when nothing is left */
static s32 Hal_ClipSegment( float *p0, float *p1, float *t0, float *t1, float d0, float d1 ) {
    float f;
    s32 k;

    if ( d0 < 0.0f && d1 < 0.0f ) {
        return FALSE;
    }
    if ( d0 < 0.0f ) {
        f = d0 / ( d0 - d1 );
        for ( k = 0; k < 4; k++ ) {
            p0[k] += ( p1[k] - p0[k] ) * f;
        }
        *t0 += ( *t1 - *t0 ) * f;
    } else if ( d1 < 0.0f ) {
        f = d1 / ( d1 - d0 );
        for ( k = 0; k < 4; k++ ) {
            p1[k] += ( p0[k] - p1[k] ) * f;
        }
        *t1 += ( *t0 - *t1 ) * f;
    }
    return TRUE;
}

/*
G_LINE3D (the L3DEX2 microcode's line): w0 = G_LINE3D << 24 | v0 * 2 << 16 | v1 * 2 << 8 | wd, gbi.h's
gSPLine3D and gSPLineW3D. The line is 1.5 + wd / 2 screen pixels wide (gbi.h's comment on gSPLineW3D). It goes to
the renderer as a quad around the projected segment, its corners moved across the segment on the screen and kept at
their ends' clip-space depth, so that it is depth tested as the segment is; the segment is first clipped to the
near plane. Its colour and texture coordinates follow the vertices as a triangle's do (flat: v0's).
*/
static void Hal_Line( s32 a, s32 b, s32 wd ) {
    const halVertex_t *va = &hal_geo.vtx[a], *vb = &hal_geo.vtx[b];
    float p0[4], p1[4], t0 = 0.0f, t1 = 1.0f;
    float half = ( 1.5f + wd * 0.5f ) * 0.5f;
    float dx, dy, len, ox, oy;
    float q[4][4];
    halVertex_t e0, e1;
    s32 k;

    if ( a >= HAL_VERTICES || b >= HAL_VERTICES ) {
        Hal_Skip( G_LINE3D, "with a vertex outside the buffer" );
        return;
    }
    if ( hal_gs.toDepth ) {
        return;
    }
    __builtin_memcpy( p0, va->pos, sizeof( p0 ) );
    __builtin_memcpy( p1, vb->pos, sizeof( p1 ) );
    if ( !Hal_ClipSegment( p0, p1, &t0, &t1, p0[2] + p0[3], p1[2] + p1[3] ) ||
         !Hal_ClipSegment( p0, p1, &t0, &t1, p0[3] - 1e-5f, p1[3] - 1e-5f ) ) {
        return;
    }
    /* the ends' attributes at the clipped ends */
    e0 = *va;
    e1 = *va;
    for ( k = 0; k < 4; k++ ) {
        e0.shade[k] = va->shade[k] + ( vb->shade[k] - va->shade[k] ) * t0;
        e1.shade[k] = va->shade[k] + ( vb->shade[k] - va->shade[k] ) * t1;
    }
    e0.s = va->s + ( vb->s - va->s ) * t0;
    e0.t = va->t + ( vb->t - va->t ) * t0;
    e1.s = va->s + ( vb->s - va->s ) * t1;
    e1.t = va->t + ( vb->t - va->t ) * t1;

    /* the direction on the screen, in pixels, and the offset across it, in normalized device coordinates */
    dx = ( p1[0] / p1[3] - p0[0] / p0[3] ) * ( R_SCREEN_WIDTH / 2 );
    dy = ( p1[1] / p1[3] - p0[1] / p0[3] ) * ( R_SCREEN_HEIGHT / 2 );
    len = sqrtf( dx * dx + dy * dy );
    if ( len < 1e-6f ) {
        dx = 1.0f;
        dy = 0.0f;
        len = 1.0f;
    }
    ox = -dy / len * half / ( R_SCREEN_WIDTH / 2 );
    oy = dx / len * half / ( R_SCREEN_HEIGHT / 2 );
    for ( k = 0; k < 4; k++ ) {
        const float *p = k < 2 ? p0 : p1;
        float side = k == 0 || k == 3 ? 1.0f : -1.0f;

        q[k][0] = p[0] + ox * side * p[3];
        q[k][1] = p[1] + oy * side * p[3];
        q[k][2] = p[2];
        q[k][3] = p[3];
    }
    Hal_Batch( 6, TRUE );
    Hal_BatchVertex( q[0], &e0, &e0 );
    Hal_BatchVertex( q[1], &e0, &e0 );
    Hal_BatchVertex( q[2], &e1, &e0 );
    Hal_BatchVertex( q[0], &e0, &e0 );
    Hal_BatchVertex( q[2], &e1, &e0 );
    Hal_BatchVertex( q[3], &e1, &e0 );
}

/* G_MOVEMEM: the viewport, the lights and the LookAt directions */
static void Hal_MoveMem( u32 w0, uintptr_t w1 ) {
    u32 index = w0 & 0xFF, offset = ( w0 >> 8 & 0xFF ) * 8;

    if ( index == G_MV_VIEWPORT ) {
        const Vp *vp = (const Vp *)w1;
        s32 i;

        for ( i = 0; i < 3; i++ ) {
            hal_geo.vscale[i] = vp->vp.vscale[i] / 4.0f;
            hal_geo.vtrans[i] = vp->vp.vtrans[i] / 4.0f;
        }
    } else if ( index == G_MV_LIGHT && offset / 24 < HAL_LIGHTS ) {
        __builtin_memcpy( hal_geo.lights[offset / 24], (const void *)w1, 16 );
    } else {
        Hal_Skip( G_MOVEMEM, "to a target not implemented" );
    }
}

/* G_MOVEWORD: the number of lights, fog, segment 0 (addresses are host pointers), clip ratio and perspective
   normalization (GL clips and divides) */
static void Hal_MoveWord( u32 w0, uintptr_t w1 ) {
    switch ( w0 >> 16 & 0xFF ) {
    case G_MW_NUMLIGHT:
        hal_geo.numLights = (s32)( (u32)w1 / 24 );
        if ( hal_geo.numLights > HAL_LIGHTS - 3 ) {
            hal_geo.numLights = HAL_LIGHTS - 3;
        }
        break;
    case G_MW_FOG:
        hal_geo.fogMul = (s16)( w1 >> 16 );
        hal_geo.fogOffset = (s16)w1;
        break;
    case G_MW_SEGMENT:
        if ( w1 != 0 ) {
            Hal_Skip( G_MOVEWORD, "(a segment) not implemented" );
        }
        break;
    case G_MW_CLIP:
    case G_MW_PERSPNORM:
        break;
    default:
        Hal_Skip( G_MOVEWORD, "not implemented" );
        break;
    }
}

/* G_SETCIMG: an address in one of the game's framebuffers names that framebuffer, from the pixel at that address
   on (Scene_BeginView points the colour image at a camera's corner); an address in the depth buffer is its clear */
static void Hal_SetColorImage( const u16 *image ) {
    s32 i;

    hal_gs.colorImage = image;
    hal_gs.originX = hal_gs.originY = 0;
    hal_gs.fb = -1;
    hal_gs.toDepth = image >= scene_depthBuffer && image < scene_depthBuffer + R_SCREEN_WIDTH * R_SCREEN_HEIGHT;
    for ( i = 0; i < 3; i++ ) {
        if ( image >= sched_framebuffers[i] && image < sched_framebuffers[i] + R_SCREEN_WIDTH * R_SCREEN_HEIGHT ) {
            hal_gs.colorImage = sched_framebuffers[i];
            hal_gs.fb = i;
            hal_gs.originX = ( image - sched_framebuffers[i] ) % R_SCREEN_WIDTH;
            hal_gs.originY = ( image - sched_framebuffers[i] ) / R_SCREEN_WIDTH;
        }
    }
}

/* ===== The display list ===== */

static void Hal_SetOtherMode( u32 *mode, u32 w0, u32 w1 ) {
    u32 len = ( w0 & 0xFF ) + 1;
    u32 sft = 32 - ( w0 >> 8 & 0xFF ) - len;
    u32 mask = ( len >= 32 ? 0xFFFFFFFFu : ( 1u << len ) - 1 ) << sft;

    *mode = ( *mode & ~mask ) | ( (u32)w1 & mask );
}

static void Hal_SetColour( u8 *c, u32 w1 ) {
    c[0] = w1 >> 24;
    c[1] = w1 >> 16;
    c[2] = w1 >> 8;
    c[3] = w1;
}

static void Hal_RunList( const Gfx *dl ) {
    const Gfx *stack[HAL_DL_DEPTH];
    s32 depth = 0;

    for ( ;; ) {
        const Gfx *cmd = dl++;
        u32 w0 = cmd->words.w0;
        uintptr_t w1 = cmd->words.w1;
        u8 op = w0 >> 24;

        /* a command that changes the drawing state ends the batch of triangles */
        if ( hal_batchCount != 0 && op != G_VTX && op != G_TRI1 && op != G_TRI2 && op != G_LINE3D && op != G_MODIFYVTX &&
             op != G_MTX && op != G_POPMTX && op != G_MOVEMEM && op != G_MOVEWORD && op != G_DL &&
             op != G_ENDDL && op != G_RDPPIPESYNC && op != G_RDPLOADSYNC && op != G_RDPTILESYNC && op != G_NOOP &&
             op != G_SPNOOP ) {
            Hal_FlushTriangles();
        }
        if ( hal_dumpFrame == hal_tasks ) {
            fprintf( stderr, "%*s%02X %08X %016llX\n", depth * 2, "", op, w0, (unsigned long long)w1 );
        }
        switch ( op ) {
        case G_NOOP:
        case G_SPNOOP:
        case G_RDPPIPESYNC:
        case G_RDPLOADSYNC:
        case G_RDPTILESYNC:
        case G_RDPFULLSYNC:
            break;
        case G_ENDDL:
            if ( depth == 0 ) {
                Hal_FlushTriangles();
                return;
            }
            dl = stack[--depth];
            break;
        case G_DL:
            if ( ( w0 >> 16 & 0xFF ) == G_DL_PUSH ) {
                if ( depth == HAL_DL_DEPTH ) {
                    fprintf( stderr, "hal_gfx: display lists nested too deep\n" );
                    abort();
                }
                stack[depth++] = dl;
            }
            dl = (const Gfx *)w1;
            break;
        case G_MOVEWORD:
            Hal_MoveWord( w0, w1 );
            break;
        case G_MOVEMEM:
            Hal_MoveMem( w0, w1 );
            break;
        case G_MTX:
            Hal_Matrix( w0, w1 );
            break;
        case G_POPMTX:
            Hal_PopMatrix( w1 );
            break;
        case G_TEXTURE:
            hal_geo.texScaleS = ( w1 >> 16 & 0xFFFF ) / 65536.0f;
            hal_geo.texScaleT = ( w1 & 0xFFFF ) / 65536.0f;
            hal_geo.texTile = w0 >> 8 & 7;
            hal_geo.texOn = ( w0 >> 1 & 0x7F ) != 0;
            break;
        case G_VTX: {
            s32 n = w0 >> 12 & 0xFF;

            Hal_Vertices( (const Vtx *)w1, n, ( w0 >> 1 & 0x7F ) - n );
            break;
        }
        case G_MODIFYVTX: {
            s32 v = ( w0 & 0xFFFF ) / 2;

            if ( ( w0 >> 16 & 0xFF ) == G_MWO_POINT_ST && v < HAL_VERTICES ) {
                hal_geo.vtx[v].s = (s16)( w1 >> 16 ) / 32.0f;
                hal_geo.vtx[v].t = (s16)w1 / 32.0f;
            } else {
                Hal_Skip( op, "not implemented for this field" );
            }
            break;
        }
        case G_TRI1:
            Hal_Triangle( ( w0 >> 16 & 0xFF ) / 2, ( w0 >> 8 & 0xFF ) / 2, ( w0 & 0xFF ) / 2 );
            break;
        case G_TRI2:
            Hal_Triangle( ( w0 >> 16 & 0xFF ) / 2, ( w0 >> 8 & 0xFF ) / 2, ( w0 & 0xFF ) / 2 );
            Hal_Triangle( ( w1 >> 16 & 0xFF ) / 2, ( w1 >> 8 & 0xFF ) / 2, ( w1 & 0xFF ) / 2 );
            break;
        case G_LINE3D:
            Hal_Line( ( w0 >> 16 & 0xFF ) / 2, ( w0 >> 8 & 0xFF ) / 2, w0 & 0xFF );
            break;
        case G_LOAD_UCODE:
            /* gSPLoadUcodeL: the microcodes differ in what the game draws with them (lines with L3DEX2), not
               in the commands implemented here */
            break;
        case G_SETOTHERMODE_H:
            Hal_SetOtherMode( &hal_gs.modeH, w0, w1 );
            break;
        case G_SETOTHERMODE_L:
            Hal_SetOtherMode( &hal_gs.modeL, w0, w1 );
            break;
        case G_RDPSETOTHERMODE:
            hal_gs.modeH = w0 & 0xFFFFFF;
            hal_gs.modeL = w1;
            break;
        case G_GEOMETRYMODE:
            hal_gs.geometry = ( hal_gs.geometry & ( w0 & 0xFFFFFF ) ) | (u32)w1;
            break;
        case G_SETCOMBINE:
            hal_gs.combine0 = w0 & 0xFFFFFF;
            hal_gs.combine1 = w1;
            break;
        case G_SETPRIMCOLOR:
            hal_gs.primLodFrac = w0 & 0xFF;
            Hal_SetColour( hal_gs.prim, w1 );
            break;
        case G_SETENVCOLOR:
            Hal_SetColour( hal_gs.env, w1 );
            break;
        case G_SETBLENDCOLOR:
            Hal_SetColour( hal_gs.blend, w1 );
            break;
        case G_SETFOGCOLOR:
            Hal_SetColour( hal_gs.fog, w1 );
            break;
        case G_SETFILLCOLOR:
            hal_gs.fill = w1;
            break;
        case G_SETSCISSOR:
            hal_gs.scissor[0] = w0 >> 12 & 0xFFF;
            hal_gs.scissor[1] = w0 & 0xFFF;
            hal_gs.scissor[2] = w1 >> 12 & 0xFFF;
            hal_gs.scissor[3] = w1 & 0xFFF;
            break;
        case G_SETCIMG:
            Hal_SetColorImage( (const u16 *)w1 );
            if ( !hal_gs.toDepth ) {
                R_SetTarget( hal_gs.colorImage );
                if ( interp_on ) {
                    Interp_SetTarget( hal_gs.colorImage );
                }
                if ( hal_margin != 0.0f && hal_gs.fb >= 0 && hal_marginTask[hal_gs.fb] != hal_tasks ) {
                    /* a wide screen's margins start black in each frame */
                    hal_marginTask[hal_gs.fb] = hal_tasks;
                    R_ClearMargins();
                    if ( interp_on ) {
                        Interp_ClearMargins();
                    }
                    hal_clear.valid = FALSE;
                }
            }
            break;
        case G_SETZIMG:
            hal_gs.depthImage = (const void *)w1;
            break;
        case G_SETTIMG:
            hal_gs.timg.src = (const u8 *)w1;
            hal_gs.timg.fmt = w0 >> 21 & 7;
            hal_gs.timg.siz = w0 >> 19 & 3;
            hal_gs.timg.width = ( w0 & 0xFFF ) + 1;
            break;
        case G_SETTILE: {
            halTile_t *tile = &hal_gs.tiles[w1 >> 24 & 7];

            tile->fmt = w0 >> 21 & 7;
            tile->siz = w0 >> 19 & 3;
            tile->line = w0 >> 9 & 0x1FF;
            tile->tmem = w0 & 0x1FF;
            tile->palette = w1 >> 20 & 0xF;
            tile->cmt = w1 >> 18 & 3;
            tile->maskt = w1 >> 14 & 0xF;
            tile->cms = w1 >> 8 & 3;
            tile->masks = w1 >> 4 & 0xF;
            tile->shiftt = w1 >> 10 & 0xF;
            tile->shifts = w1 & 0xF;
            break;
        }
        case G_SETTILESIZE: {
            halTile_t *tile = &hal_gs.tiles[w1 >> 24 & 7];

            tile->uls = w0 >> 12 & 0xFFF;
            tile->ult = w0 & 0xFFF;
            tile->lrs = w1 >> 12 & 0xFFF;
            tile->lrt = w1 & 0xFFF;
            break;
        }
        case G_LOADBLOCK: {
            const halTile_t *tile = &hal_gs.tiles[w1 >> 24 & 7];
            u32 uls = w0 >> 12 & 0xFFF;

            Hal_AddLoad( hal_gs.timg.src + ( uls << hal_gs.timg.siz >> 1 ), 0, tile->tmem, 0 );
            break;
        }
        case G_LOADTILE: {
            const halTile_t *tile = &hal_gs.tiles[w1 >> 24 & 7];
            u32 uls = ( w0 >> 12 & 0xFFF ) >> 2, ult = ( w0 & 0xFFF ) >> 2;
            u32 stride = ( hal_gs.timg.width << hal_gs.timg.siz ) >> 1;

            Hal_AddLoad( hal_gs.timg.src + ult * stride + ( uls << hal_gs.timg.siz >> 1 ), stride, tile->tmem, 0 );
            break;
        }
        case G_LOADTLUT: {
            const halTile_t *tile = &hal_gs.tiles[w1 >> 24 & 7];

            Hal_AddLoad( hal_gs.timg.src, 0, tile->tmem, ( w1 >> 14 & 0x3FF ) + 1 );
            break;
        }
        case G_FILLRECT:
            Hal_FillRect( w0, w1 );
            break;
        case G_TEXRECT:
        case G_TEXRECTFLIP:
            Hal_TexRect( cmd, op == G_TEXRECTFLIP );
            dl += 2;
            break;
        case G_RDPHALF_1:
            hal_gs.rdpHalf1 = w1;
            break;
        case G_PORT_CIIMAGE:
            Hal_CiImage( cmd );
            dl++;
            break;
        case G_PORT_CI4TILE:
            Hal_Ci4Tile( cmd );
            dl++;
            break;
        case G_PORT_HUDVIEW:
            hal_gs.hudSide = (s32)w1 - 1;
            break;
        default:
            Hal_Skip( op, "not implemented" );
            break;
        }
    }
}

/* ===== The task ===== */

static s64 Hal_GfxNow( void ) {
#ifdef __linux__
    struct timespec ts;

    clock_gettime( CLOCK_MONOTONIC, &ts );
    return (s64)ts.tv_sec * 1000000000LL + ts.tv_nsec;
#else
    return (s64)SDL_GetTicksNS();
#endif
}

static void Hal_Capture( u32 frame ) {
    s32 i;

    for ( i = 0; i < hal_numShots; i++ ) {
        if ( hal_shotFrames[i] == frame ) {
            uint8_t *rgba;
            int w, h;
            char path[1024];

            if ( !( hal_shotWindow ? R_ReadWindow : R_ReadTarget )( hal_gs.colorImage, &rgba, &w, &h ) ) {
                return;
            }
            snprintf( path, sizeof( path ), "%s/frame%05u.png", hal_shotDir, frame );
            if ( Hal_WritePng( path, rgba, w, h ) ) {
                fprintf( stderr, "hal_gfx: frame %u written to %s\n", frame, path );
            } else {
                fprintf( stderr, "hal_gfx: cannot write %s\n", path );
            }
            free( rgba );
            return;
        }
    }
}

void hal_gfx_init( void ) {
    const char *shots = getenv( "SB64_SHOT" );
    const char *vsync = getenv( "SB64_VSYNC" );
    s32 hidden = getenv( "SB64_HIDDEN" ) != NULL;
    s32 fast = getenv( "SB64_FAST" ) != NULL;
    rConfig_t config;

    /* the settings (settings.cfg; SB64_SCALE overrides the resolution) */
    config.scale = port_settings.resolution;
    config.windowWidth = port_settings.windowWidth;
    config.windowHeight = port_settings.windowHeight;
    config.fullscreen = port_settings.fullscreen;
    config.msaa = port_settings.msaa;
    config.hidden = hidden;
    config.vsync = vsync != NULL ? (s32)strtol( vsync, NULL, 10 ) : !fast && !hidden;
    config.aspect = port_settings.aspect;
    R_Init( &config );
    if ( getenv( "SB64_GFXDUMP" ) != NULL ) {
        hal_dumpFrame = (u32)strtoul( getenv( "SB64_GFXDUMP" ), NULL, 10 );
    }
    hal_shotDir = getenv( "SB64_SHOT_DIR" ) != NULL ? getenv( "SB64_SHOT_DIR" ) : ".";
    hal_shotWindow = getenv( "SB64_SHOT_WINDOW" ) != NULL;
    if ( shots != NULL ) {
        const char *p = shots;

        while ( *p != '\0' ) {
            char *end;
            unsigned long frame = strtoul( p, &end, 10 );

            if ( end == p ) {
                break;
            }
            hal_shotFrames = realloc( hal_shotFrames, ( hal_numShots + 1 ) * sizeof( u32 ) );
            hal_shotFrames[hal_numShots++] = frame;
            p = *end == ',' ? end + 1 : end;
        }
    }
    if ( getenv( "SB64_FRAMEHASH" ) != NULL ) {
        hal_frameHashes = fopen( getenv( "SB64_FRAMEHASH" ), "wb" );  /* binary: the same bytes on every host */
        if ( hal_frameHashes == NULL ) {
            fprintf( stderr, "hal_gfx: cannot write %s\n", getenv( "SB64_FRAMEHASH" ) );
        }
    }
    if ( getenv( "SB64_SHOW_SHOT" ) != NULL ) {
        const char *p = getenv( "SB64_SHOW_SHOT" );

        while ( hal_numShowShots < 8 &&
                sscanf( p, "%u-%u", &hal_showShots[hal_numShowShots][0], &hal_showShots[hal_numShowShots][1] ) == 2 ) {
            hal_numShowShots++;
            if ( ( p = __builtin_strchr( p, ',' ) ) == NULL ) {
                break;
            }
            p++;
        }
    }
    interp_on = port_settings.frameInterpolation;
    hal_startNs = Hal_GfxNow();
}

/* draws a graphics task's display list (the task completes at the next retrace, hal_os.c) */
void hal_gfx_run( OSTask *task ) {
    hal_tasks++;
    hal_margin = R_ScreenMargin();
    hal_gs.hudSide = 0;
    if ( interp_on ) {
        Interp_BeginTask( (const Gfx *)task->t.data_ptr == sched_gfxFrames[1].list );
    }
    Hal_RunList( (const Gfx *)task->t.data_ptr );
    if ( interp_on ) {
        Interp_EndTask();
    }
    Hal_Capture( hal_tasks );
    if ( hal_tasks % 64 == 0 ) {
        Hal_EvictTextures();
    }
}

/* SB64_FRAMEHASH: the frame shown, its retrace and a hash of its pixels (FNV-1a over 64-bit words), so that two
   runs of one SB64_FAST script can be compared frame by frame; an in-between frame's line starts with "i" (the
   others are those of a run without frame interpolation) */
static void Hal_HashFrame( const void *fb, const char *tag ) {
    uint8_t *rgba;
    int w, h;
    size_t i, n;
    u64 hash = 0xCBF29CE484222325ULL;

    if ( !R_ReadTarget( fb, &rgba, &w, &h ) ) {
        fprintf( hal_frameHashes, "%s%u %u none\n", tag, hal_presents, hal_retrace_count() );
        return;
    }
    n = (size_t)w * h * 4 / 8;
    for ( i = 0; i < n; i++ ) {
        u64 v;

        __builtin_memcpy( &v, rgba + i * 8, 8 );
        hash = ( hash ^ v ) * 0x100000001B3ULL;
    }
    fprintf( hal_frameHashes, "%s%u %u %016llX\n", tag, hal_presents, hal_retrace_count(),
             (unsigned long long)hash );
    free( rgba );
}

/* SB64_SHOW_SHOT: target id as the window shows it at this retrace, as show<retrace>-<window frame><r|i>.png in
   SB64_SHOT_DIR (r: a game frame, i: an in-between frame) */
static void Hal_ShowShot( const void *id, char kind ) {
    u32 retrace = hal_retrace_count();
    uint8_t *rgba;
    int w, h;
    char path[1024];
    s32 i;

    for ( i = 0; i < hal_numShowShots; i++ ) {
        if ( retrace >= hal_showShots[i][0] && retrace <= hal_showShots[i][1] ) {
            break;
        }
    }
    if ( i == hal_numShowShots || !R_ReadTarget( id, &rgba, &w, &h ) ) {
        return;
    }
    snprintf( path, sizeof( path ), "%s/show%05u-%06u%c.png", hal_shotDir, retrace, hal_windowFrames, kind );
    if ( !Hal_WritePng( path, rgba, w, h ) ) {
        fprintf( stderr, "hal_gfx: cannot write %s\n", path );
    }
    free( rgba );
}

/* SB64_TRACE: the frames put in the window a second, over each 120 of them */
static void Hal_WindowRate( void ) {
    static s64 last;
    s64 now;

    if ( hal_windowFrames % 120 == 0 ) {
        now = Hal_GfxNow();
        if ( last != 0 ) {
            hal_log( "hal_gfx: window %.2f frames a second\n", 120 / ( ( now - last ) / 1e9 ) );
        }
        last = now;
    }
}

/* the VI shows framebuffer fb from this retrace on */
void hal_gfx_present( void *fb, s32 show ) {
    if ( fb != NULL ) {
        hal_shownFb = fb;
        if ( show ) {
            R_Present( fb );
            hal_windowShows = fb;
            hal_windowFrames++;
            Hal_WindowRate();
        }
        hal_presents++;
        if ( interp_on ) {
            Interp_Shown( fb );
        }
        if ( hal_frameHashes != NULL ) {
            Hal_HashFrame( fb, "" );
        }
        if ( hal_numShowShots != 0 ) {
            Hal_ShowShot( fb, 'r' );
        }
        if ( hal_presents % 300 == 0 ) {
            hal_log( "hal_gfx: %u frames shown, %.2f a second\n", hal_presents,
                     hal_presents / ( ( Hal_GfxNow() - hal_startNs ) / 1e9 ) );
        }
    }
}

/* frame interpolation: the frame t (0..1) of the way between the frame shown and the next task's; FALSE when there
   is none to show */
s32 hal_gfx_between( float t, s32 show ) {
    const void *id;
    s64 start = Hal_GfxNow();

    if ( !interp_on || ( id = Interp_DrawBetween( t ) ) == NULL ) {
        return FALSE;
    }
    hal_betweenNs += Hal_GfxNow() - start;
    hal_betweens++;
    if ( show ) {
        R_Present( id );
        hal_windowShows = id;
        hal_windowFrames++;
        Hal_WindowRate();
    }
    if ( hal_frameHashes != NULL ) {
        Hal_HashFrame( id, "i" );
    }
    if ( hal_numShowShots != 0 ) {
        Hal_ShowShot( id, 'i' );
    }
    return TRUE;
}

void hal_gfx_redraw( void ) {
    if ( hal_windowShows != NULL ) {
        R_Present( hal_windowShows );
    }
}

/* the screenshot key: the frame the VI shows, at the internal resolution, as
   <data folder>/screenshots/sb64-YYYYMMDD-HHMMSS-mmm.png */
void hal_gfx_screenshot( void ) {
    char dir[1024], path[1200], stamp[32];
    uint8_t *rgba;
    int w, h;
    struct timespec ts;
    struct tm tm;

    if ( hal_shownFb == NULL || !R_ReadTarget( hal_shownFb, &rgba, &w, &h ) ) {
        return;
    }
    if ( !Cfg_DataDir( "screenshots", dir, sizeof( dir ) ) ) {
        fprintf( stderr, "hal_gfx: no screenshot directory\n" );
        free( rgba );
        return;
    }
#ifdef _WIN32
    {
        SDL_Time now = 0;

        SDL_GetCurrentTime( &now );
        ts.tv_sec = (time_t)( now / SDL_NS_PER_SECOND );
        ts.tv_nsec = (long)( now % SDL_NS_PER_SECOND );
    }
    localtime_s( &tm, &ts.tv_sec );
#else
    clock_gettime( CLOCK_REALTIME, &ts );
    localtime_r( &ts.tv_sec, &tm );
#endif
    strftime( stamp, sizeof( stamp ), "%Y%m%d-%H%M%S", &tm );
    snprintf( path, sizeof( path ), "%s/sb64-%s-%03ld.png", dir, stamp, ts.tv_nsec / 1000000 );
    if ( Hal_WritePng( path, rgba, w, h ) ) {
        fprintf( stderr, "hal_gfx: screenshot %s (%dx%d)\n", path, w, h );
    } else {
        fprintf( stderr, "hal_gfx: cannot write %s\n", path );
    }
    free( rgba );
}

void hal_gfx_toggle_fullscreen( void ) {
    R_ToggleFullscreen();
}

void hal_gfx_set_window_size( s32 width, s32 height ) {
    R_SetWindowSize( width, height );
}

void hal_gfx_set_title( const char *suffix ) {
    char title[128];

    snprintf( title, sizeof( title ), "Super Bowling 64%s%s", suffix != NULL ? " - " : "",
              suffix != NULL ? suffix : "" );
    R_SetTitle( title );
}

void hal_gfx_shutdown( void ) {
    double seconds = ( Hal_GfxNow() - hal_startNs ) / 1e9;
    s32 i;

    fprintf( stderr, "hal_gfx: %u tasks drawn, %u frames shown in %.1f s (%.2f a second), %u put in the window (%.2f a "
             "second)\n", hal_tasks, hal_presents, seconds, hal_presents / seconds, hal_windowFrames,
             hal_windowFrames / seconds );
    if ( hal_frameHashes != NULL ) {
        fclose( hal_frameHashes );
    }
    Interp_Report();
    if ( hal_betweens != 0 ) {
        fprintf( stderr, "hal_gfx: an in-between frame took %.3f ms to draw on average\n",
                 hal_betweenNs / 1e6 / hal_betweens );
    }
    for ( i = 0; i < 256; i++ ) {
        if ( hal_skipped[i] != 0 ) {
            fprintf( stderr, "hal_gfx: command 0x%02X skipped %u times\n", i, hal_skipped[i] );
        }
    }
    R_Shutdown();
}
