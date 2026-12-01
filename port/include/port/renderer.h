/*
renderer.h -- the renderer interface: what hal_gfx.c (the display-list walker) asks of a native graphics backend

hal_gfx.c reads the game's display lists and turns each command into the state and draw calls below. A backend
(r_gl.c: OpenGL 3.3 core through SDL3) owns the window, the render targets and the textures. It knows nothing of
the game's command encodings: every value here is already decoded (colours as floats, combiner inputs as
rCombinerInput_t, positions in clip space).

Targets: the game draws into framebuffers it names by address (its colour image). The backend keeps one target of
the logical size (320x240, rendered at the configured internal resolution: 320x240 times a scale, or the window's
largest 4:3 rectangle, which follows the window's size) for each such address, and shows one in the window when
the VI swaps to it, in the window's largest rectangle of the target's shape with bars around it. Everything the HAL
hands over is in the logical size's coordinates (clip space, scissor in 320x240 pixels), so the resolution is the
backend's alone.

A wider screen (rConfig_t.aspect) adds a margin to each side of the 320x240 area, R_ScreenMargin() logical pixels
wide (0 at 4:3): the target is the 4:3 area at the same scale with whole target pixels added left and right. The
HAL's coordinates stay those of the 320x240 area, which sits centred: clip-space x of -1..1 still spans its 320
pixels (the backend scales x by the 4:3 area's share of the target), so a vertex with |x| > w lands in a margin,
and scissor x runs from -R_ScreenMargin() to 320 + R_ScreenMargin() (clamped to the target).
*/

#ifndef PORT_RENDERER_H
#define PORT_RENDERER_H

#include <stdint.h>

#define R_SCREEN_WIDTH      320
#define R_SCREEN_HEIGHT     240

/* a combiner input, as the colour combiner's (A - B) * C + D selects it */
typedef enum {
    R_CC_COMBINED,          /* the first cycle's result (second cycle only) */
    R_CC_TEXEL0,
    R_CC_TEXEL1,
    R_CC_PRIM,
    R_CC_SHADE,
    R_CC_ENV,
    R_CC_ONE,
    R_CC_ZERO,
    R_CC_COMBINED_ALPHA,
    R_CC_TEXEL0_ALPHA,
    R_CC_TEXEL1_ALPHA,
    R_CC_PRIM_ALPHA,
    R_CC_SHADE_ALPHA,
    R_CC_ENV_ALPHA,
    R_CC_PRIM_LOD_FRAC,
    R_CC_NOISE,
    R_CC_K5,
    R_CC_COUNT
} rCombinerInput_t;

typedef enum {
    R_MODE_COMBINE,         /* one or two combiner cycles */
    R_MODE_COPY,            /* texel 0 as it is */
    R_MODE_FILL             /* the fill colour */
} rMode_t;

typedef enum {
    R_BLEND_NONE,           /* the pixel replaces the target's */
    R_BLEND_ALPHA           /* pixel * alpha + target * (1 - alpha) */
} rBlend_t;

typedef enum {
    R_CULL_NONE,
    R_CULL_BACK,                    /* clockwise on screen */
    R_CULL_FRONT,
    R_CULL_BOTH
} rCull_t;

typedef enum {
    R_FOG_NONE,
    R_FOG_COMBINED_ALPHA,           /* the blender's first cycle mixes the fog colour in by this alpha */
    R_FOG_FOG_ALPHA,
    R_FOG_SHADE_ALPHA
} rFog_t;

typedef enum {
    R_WRAP_REPEAT,
    R_WRAP_MIRROR,
    R_WRAP_CLAMP
} rWrap_t;

typedef struct rTexture_s rTexture_t;

typedef struct {
    rMode_t mode;
    int cycles;                     /* 1 or 2 (R_MODE_COMBINE) */
    uint8_t color[2][4];            /* per cycle: A, B, C, D of the colour combiner (rCombinerInput_t) */
    uint8_t alpha[2][4];            /* per cycle: A, B, C, D of the alpha combiner */
    float prim[4], env[4], fill[4];
    float primLodFrac, k5;
    rTexture_t *texture[2];         /* texel 0 and texel 1, or NULL */
    int linear[2];                  /* bilinear filtering */
    rWrap_t wrapS[2], wrapT[2];
    rBlend_t blend;
    rFog_t fog;
    float fogColor[4];
    float alphaRef;                 /* discard below this alpha (< 0: no alpha test) */
    int depthTest, depthWrite;
    int decal;                      /* depth pulled towards the viewer (coplanar decals) */
    rCull_t cull;
    int fogShade;                   /* the shade alpha is the fog factor, clamp( z / w * fogMul + fogOffset ) / 255
                                       of each pixel's own clip-space z and w (perspective-correct, and right on a
                                       triangle the near plane clips); the vertices' shade alpha is unused */
    float fogMul, fogOffset;        /* gSPFogPosition's multiplier and offset */
    int scissor[4];                 /* x0, y0, x1, y1 in screen pixels, x1 and y1 exclusive; x may reach into the
                                       margins of a wide screen, and is clamped to the target */
    int rect;                       /* a screen-space rectangle (fill, texture rectangle, 2D image): at an internal
                                       resolution that is no whole multiple of 320x240 its corners go to whole
                                       pixels of the target, so that rectangles that meet leave no seam and none
                                       samples past its texels' edge */
} rState_t;

typedef struct {
    float pos[4];                   /* clip space */
    float uv[2];                    /* texture coordinates, 1.0 = the texture's size */
    float shade[4];                 /* with rState_t.fogShade, shade[3] is unused (the fog factor is per pixel) */
} rVertex_t;

typedef struct {
    int scale;                      /* targets of 320x240 times scale (1-8); 0: the window's largest 4:3 rectangle */
    int windowWidth, windowHeight;  /* the window's first size; 0: 320x240 times the scale (2 for 0) */
    int fullscreen;                 /* borderless, at the desktop's resolution */
    int msaa;                       /* samples per pixel of the targets (0: none) */
    int hidden;                     /* no window shown */
    int vsync;
    float aspect;                   /* the screen's width / height: 4/3 the original's, wider adds side margins;
                                       0: the window's */
} rConfig_t;

/* opens the window and the context; 0 on failure */
int R_Init( const rConfig_t *config );
void R_Shutdown( void );

/* the target of colour image address id, created on first use; subsequent draws go to it */
void R_SetTarget( const void *id );
/* clears the current target's depth */
void R_ClearDepth( void );
/* the width of each side margin of a wide screen, in logical pixels (0 at 4:3); it follows the window when the
   aspect is the window's */
float R_ScreenMargin( void );
/* clears the current target's side margins to black */
void R_ClearMargins( void );
/* triangles (count vertices, a multiple of 3) in state */
void R_DrawTriangles( const rState_t *state, const rVertex_t *verts, int count );

/* an RGBA8 texture of width by height texels, row-major from the top */
rTexture_t *R_CreateTexture( int width, int height, const uint8_t *rgba );
void R_DeleteTexture( rTexture_t *texture );

/* shows target id in the window */
void R_Present( const void *id );
/* between the window and borderless desktop fullscreen */
void R_ToggleFullscreen( void );
void R_SetTitle( const char *title );
/* resizes the window (a test hook: the user resizes it with the mouse) */
void R_SetWindowSize( int width, int height );
/* reads target id back as RGBA8, top row first, into rgba (*width by *height); returns 0 if it has none */
int R_ReadTarget( const void *id, uint8_t **rgba, int *width, int *height );
/* reads the window as it shows target id (bars included), the same way */
int R_ReadWindow( const void *id, uint8_t **rgba, int *width, int *height );

#endif
