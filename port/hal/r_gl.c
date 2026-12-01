/*
r_gl.c -- the renderer interface (port/include/port/renderer.h) on OpenGL 3.3 core, through SDL3

One window with a 3.3 core context. Each game framebuffer is a framebuffer object at the internal resolution
(320x240 times the scale, or the window's largest 4:3 rectangle, resized with the window), with a colour texture
and a depth renderbuffer, or with multisampled colour and depth renderbuffers that are resolved into the texture
before the target is shown or read; R_Present scales the one the VI shows into the window, keeping its shape, with
black bars around it. A wide screen (rConfig_t.aspect) widens each target by a margin of whole target pixels on each
side of its 4:3 area, at the same scale: the vertex shader scales clip-space x by the 4:3 area's share of the
target's width (uXScale, 1 at 4:3), and scissors are offset by the left margin. At a resolution that is no whole multiple of 320x240, screen rectangles have their
corners rounded to whole pixels (uSnap), so that abutting rectangles meet without a seam and a pixel at a
rectangle's edge never samples outside its texels. One shader program draws everything: its fragment stage evaluates the colour combiner's
(A - B) * C + D for one or two cycles from uniform input selectors, or passes texel 0 (copy mode) or the fill colour
(fill mode) through, then applies the alpha test. Bilinear filtering is the RDP's three-texel kind, in the shader.
*/

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include "port/renderer.h"

#include "port/log.h"

/* ===== GL 3.3 entry points, from SDL_GL_GetProcAddress ===== */

#define R_GL_FUNCS \
    X( PFNGLGENBUFFERSPROC, glGenBuffers ) \
    X( PFNGLBINDBUFFERPROC, glBindBuffer ) \
    X( PFNGLBUFFERDATAPROC, glBufferData ) \
    X( PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays ) \
    X( PFNGLBINDVERTEXARRAYPROC, glBindVertexArray ) \
    X( PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray ) \
    X( PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer ) \
    X( PFNGLCREATESHADERPROC, glCreateShader ) \
    X( PFNGLSHADERSOURCEPROC, glShaderSource ) \
    X( PFNGLCOMPILESHADERPROC, glCompileShader ) \
    X( PFNGLGETSHADERIVPROC, glGetShaderiv ) \
    X( PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog ) \
    X( PFNGLCREATEPROGRAMPROC, glCreateProgram ) \
    X( PFNGLATTACHSHADERPROC, glAttachShader ) \
    X( PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation ) \
    X( PFNGLLINKPROGRAMPROC, glLinkProgram ) \
    X( PFNGLGETPROGRAMIVPROC, glGetProgramiv ) \
    X( PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog ) \
    X( PFNGLUSEPROGRAMPROC, glUseProgram ) \
    X( PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation ) \
    X( PFNGLUNIFORM1IPROC, glUniform1i ) \
    X( PFNGLUNIFORM1FPROC, glUniform1f ) \
    X( PFNGLUNIFORM4FVPROC, glUniform4fv ) \
    X( PFNGLUNIFORM4IVPROC, glUniform4iv ) \
    X( PFNGLACTIVETEXTUREPROC, glActiveTexture ) \
    X( PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers ) \
    X( PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer ) \
    X( PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D ) \
    X( PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers ) \
    X( PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer ) \
    X( PFNGLRENDERBUFFERSTORAGEPROC, glRenderbufferStorage ) \
    X( PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer ) \
    X( PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus ) \
    X( PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer ) \
    X( PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, glRenderbufferStorageMultisample ) \
    X( PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers ) \
    X( PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers ) \
    X( PFNGLUNIFORM2FPROC, glUniform2f )

#define X( type, name ) static type p_##name;
R_GL_FUNCS
#undef X

#define glGenBuffers                p_glGenBuffers
#define glBindBuffer                p_glBindBuffer
#define glBufferData                p_glBufferData
#define glGenVertexArrays           p_glGenVertexArrays
#define glBindVertexArray           p_glBindVertexArray
#define glEnableVertexAttribArray   p_glEnableVertexAttribArray
#define glVertexAttribPointer       p_glVertexAttribPointer
#define glCreateShader              p_glCreateShader
#define glShaderSource              p_glShaderSource
#define glCompileShader             p_glCompileShader
#define glGetShaderiv               p_glGetShaderiv
#define glGetShaderInfoLog          p_glGetShaderInfoLog
#define glCreateProgram             p_glCreateProgram
#define glAttachShader              p_glAttachShader
#define glBindAttribLocation        p_glBindAttribLocation
#define glLinkProgram               p_glLinkProgram
#define glGetProgramiv              p_glGetProgramiv
#define glGetProgramInfoLog         p_glGetProgramInfoLog
#define glUseProgram                p_glUseProgram
#define glGetUniformLocation        p_glGetUniformLocation
#define glUniform1i                 p_glUniform1i
#define glUniform1f                 p_glUniform1f
#define glUniform4fv                p_glUniform4fv
#define glUniform4iv                p_glUniform4iv
#define glActiveTexture             p_glActiveTexture
#define glGenFramebuffers           p_glGenFramebuffers
#define glBindFramebuffer           p_glBindFramebuffer
#define glFramebufferTexture2D      p_glFramebufferTexture2D
#define glGenRenderbuffers          p_glGenRenderbuffers
#define glBindRenderbuffer          p_glBindRenderbuffer
#define glRenderbufferStorage       p_glRenderbufferStorage
#define glFramebufferRenderbuffer   p_glFramebufferRenderbuffer
#define glCheckFramebufferStatus    p_glCheckFramebufferStatus
#define glBlitFramebuffer           p_glBlitFramebuffer
#define glRenderbufferStorageMultisample p_glRenderbufferStorageMultisample
#define glDeleteFramebuffers        p_glDeleteFramebuffers
#define glDeleteRenderbuffers       p_glDeleteRenderbuffers
#define glUniform2f                 p_glUniform2f

/* ===== Shaders ===== */

static const char *r_vertexShader =
    "#version 330 core\n"
    "in vec4 aPos;\n"
    "in vec2 aUv;\n"
    "in vec4 aShade;\n"
    "out vec2 vUv;\n"
    "out vec4 vShade;\n"
    "out vec2 vDepth;\n"
    "uniform vec2 uSnap;\n"
    "uniform float uXScale;\n"
    "void main() {\n"
    /* the 320x240 area's clip space to the target's, which a wide screen's margins widen */
    "    vec4 pos = vec4( aPos.x * uXScale, aPos.yzw );\n"
    "    gl_Position = pos;\n"
    /* a rectangle's corner to the nearest pixel corner of the target (uSnap: its size; 0: as it is) */
    "    if ( uSnap.x > 0.0 ) {\n"
    "        vec2 p = floor( ( pos.xy / pos.w * 0.5 + 0.5 ) * uSnap + 0.5 );\n"
    "        gl_Position.xy = ( p / uSnap * 2.0 - 1.0 ) * pos.w;\n"
    "    }\n"
    "    vUv = aUv;\n"
    "    vShade = aShade;\n"
    "    vDepth = aPos.zw;\n"
    "}\n";

/* the selectors follow rCombinerInput_t */
static const char *r_fragmentShader =
    "#version 330 core\n"
    "in vec2 vUv;\n"
    "in vec4 vShade;\n"
    "in vec2 vDepth;\n"
    "out vec4 outColor;\n"
    "uniform sampler2D uTex0, uTex1;\n"
    "uniform int uMode, uCycles;\n"
    "uniform ivec4 uColor0, uColor1, uAlpha0, uAlpha1;\n"
    "uniform vec4 uPrim, uEnv, uFill;\n"
    "uniform float uPrimLodFrac, uK5, uAlphaRef;\n"
    "uniform int uFog, uFogShade;\n"
    "uniform float uFogMul, uFogOffset;\n"
    "uniform vec4 uFogColor;\n"
    "uniform int uLinear0, uLinear1;\n"
    "vec4 t0, t1, shade;\n"
    /* the RDP's bilinear filter: of the four texels around the point, the three of the triangle it falls in, by
       its fraction (the textures are bound NEAREST; GL's wrap modes place the neighbours) */
    "vec4 sampleTex( sampler2D t, vec2 uv, int linear ) {\n"
    "    if ( linear == 0 ) {\n"
    "        return texture( t, uv );\n"
    "    }\n"
    "    vec2 size = vec2( textureSize( t, 0 ) );\n"
    "    vec2 p = uv * size - 0.5;\n"
    "    vec2 f = fract( p );\n"
    "    vec2 base = ( floor( p ) + 0.5 ) / size;\n"
    "    vec2 dx = vec2( 1.0 / size.x, 0.0 ), dy = vec2( 0.0, 1.0 / size.y );\n"
    "    if ( f.x + f.y < 1.0 ) {\n"
    "        vec4 c00 = texture( t, base );\n"
    "        return c00 + f.x * ( texture( t, base + dx ) - c00 ) + f.y * ( texture( t, base + dy ) - c00 );\n"
    "    }\n"
    "    vec4 c11 = texture( t, base + dx + dy );\n"
    "    return c11 + ( 1.0 - f.x ) * ( texture( t, base + dy ) - c11 ) + ( 1.0 - f.y ) * ( texture( t, base + dx ) - c11 );\n"
    "}\n"
    "float noise() {\n"
    "    return fract( sin( dot( gl_FragCoord.xy, vec2( 12.9898, 78.233 ) ) ) * 43758.5453 );\n"
    "}\n"
    "vec3 colorIn( int sel, vec4 comb ) {\n"
    "    switch ( sel ) {\n"
    "    case 0: return comb.rgb;\n"
    "    case 1: return t0.rgb;\n"
    "    case 2: return t1.rgb;\n"
    "    case 3: return uPrim.rgb;\n"
    "    case 4: return shade.rgb;\n"
    "    case 5: return uEnv.rgb;\n"
    "    case 6: return vec3( 1.0 );\n"
    "    case 8: return vec3( comb.a );\n"
    "    case 9: return vec3( t0.a );\n"
    "    case 10: return vec3( t1.a );\n"
    "    case 11: return vec3( uPrim.a );\n"
    "    case 12: return vec3( shade.a );\n"
    "    case 13: return vec3( uEnv.a );\n"
    "    case 14: return vec3( uPrimLodFrac );\n"
    "    case 15: return vec3( noise() );\n"
    "    case 16: return vec3( uK5 );\n"
    "    }\n"
    "    return vec3( 0.0 );\n"
    "}\n"
    "float alphaIn( int sel, vec4 comb ) {\n"
    "    switch ( sel ) {\n"
    "    case 0: return comb.a;\n"
    "    case 1: return t0.a;\n"
    "    case 2: return t1.a;\n"
    "    case 3: return uPrim.a;\n"
    "    case 4: return shade.a;\n"
    "    case 5: return uEnv.a;\n"
    "    case 6: return 1.0;\n"
    "    case 14: return uPrimLodFrac;\n"
    "    }\n"
    "    return 0.0;\n"
    "}\n"
    "vec4 combine( ivec4 c, ivec4 a, vec4 comb ) {\n"
    "    vec3 rgb = ( colorIn( c.x, comb ) - colorIn( c.y, comb ) ) * colorIn( c.z, comb ) + colorIn( c.w, comb );\n"
    "    float al = ( alphaIn( a.x, comb ) - alphaIn( a.y, comb ) ) * alphaIn( a.z, comb ) + alphaIn( a.w, comb );\n"
    "    return clamp( vec4( rgb, al ), 0.0, 1.0 );\n"
    "}\n"
    "void main() {\n"
    "    vec4 c;\n"
    "    shade = vShade;\n"
    /* the fog factor of the pixel's own depth: clip-space z and w interpolate with perspective, so their ratio is
       the pixel's (a vertex behind the eye, clipped away, leaves the near plane's depth where the triangle meets it);
       clamped here, after interpolation */
    "    if ( uFogShade != 0 ) {\n"
    "        shade.a = clamp( ( vDepth.x / vDepth.y * uFogMul + uFogOffset ) / 255.0, 0.0, 1.0 );\n"
    "    }\n"
    "    t0 = sampleTex( uTex0, vUv, uLinear0 );\n"
    "    t1 = sampleTex( uTex1, vUv, uLinear1 );\n"
    "    if ( uMode == 1 ) {\n"
    "        c = t0;\n"
    "    } else if ( uMode == 2 ) {\n"
    "        c = uFill;\n"
    "    } else {\n"
    "        c = combine( uColor0, uAlpha0, vec4( 0.0 ) );\n"
    "        if ( uCycles == 2 ) {\n"
    "            c = combine( uColor1, uAlpha1, c );\n"
    "        }\n"
    "    }\n"
    "    if ( c.a < uAlphaRef ) {\n"
    "        discard;\n"
    "    }\n"
    "    if ( uFog != 0 ) {\n"
    "        float f = uFog == 1 ? c.a : uFog == 2 ? uFogColor.a : shade.a;\n"
    "        c.rgb = mix( c.rgb, uFogColor.rgb, f );\n"
    "    }\n"
    "    outColor = c;\n"
    "}\n";

/* ===== State ===== */

struct rTexture_s {
    GLuint name;
    int width, height;
};

/* a game framebuffer: drawn through fbo; with multisampling fbo holds the samples (msColor), resolved into color
(through resolveFbo) when dirty, else fbo holds color itself */
typedef struct {
    const void *id;
    GLuint fbo, color, depth;
    GLuint msColor, resolveFbo;
    int dirty;                      /* drawn since its last resolve */
} rTarget_t;

#define R_MAX_TARGETS   8

static SDL_Window *r_window;
static SDL_GLContext r_context;
static int r_scale;                      /* the configured scale; 0: the window's size */
static float r_aspect;                  /* the screen's width / height; 0: the window's */
static int r_width, r_height;           /* the targets' size */
static int r_w43;                       /* the width of their 4:3 area */
static int r_margin;                    /* the pixels left and right of it (a wide screen; 0 at 4:3) */
static int r_snap;                      /* the 4:3 area is no whole multiple of 320x240: rectangles snap */
static int r_samples;                   /* multisampling (0: none) */
static GLuint r_program, r_vao, r_vbo, r_white;
static rTexture_t *r_whiteTexture;        /* bound where a draw has no texture */
static rTarget_t r_targets[R_MAX_TARGETS];
static int r_numTargets;
static rTarget_t *r_current;

static struct {
    GLint mode, cycles, color0, color1, alpha0, alpha1, prim, env, fill, primLodFrac, k5, alphaRef, tex0, tex1;
    GLint fog, fogColor, fogShade, fogMul, fogOffset, linear0, linear1, snap, xScale;
} r_uniforms;

static void R_Fatal( const char *what, const char *detail ) {
    hal_fatal( "%s%s%s", what, detail != NULL ? ": " : "", detail != NULL ? detail : "" );
}

static GLuint R_CompileShader( GLenum type, const char *source ) {
    GLuint shader = glCreateShader( type );
    GLint ok;
    char log[1024];

    glShaderSource( shader, 1, &source, NULL );
    glCompileShader( shader );
    glGetShaderiv( shader, GL_COMPILE_STATUS, &ok );
    if ( !ok ) {
        glGetShaderInfoLog( shader, sizeof( log ), NULL, log );
        R_Fatal( "shader", log );
    }
    return shader;
}

static void R_InitProgram( void ) {
    GLint ok;
    char log[1024];

    r_program = glCreateProgram();
    glAttachShader( r_program, R_CompileShader( GL_VERTEX_SHADER, r_vertexShader ) );
    glAttachShader( r_program, R_CompileShader( GL_FRAGMENT_SHADER, r_fragmentShader ) );
    glBindAttribLocation( r_program, 0, "aPos" );
    glBindAttribLocation( r_program, 1, "aUv" );
    glBindAttribLocation( r_program, 2, "aShade" );
    glLinkProgram( r_program );
    glGetProgramiv( r_program, GL_LINK_STATUS, &ok );
    if ( !ok ) {
        glGetProgramInfoLog( r_program, sizeof( log ), NULL, log );
        R_Fatal( "program", log );
    }
    glUseProgram( r_program );
#define U( field, name ) r_uniforms.field = glGetUniformLocation( r_program, name )
    U( mode, "uMode" );
    U( cycles, "uCycles" );
    U( color0, "uColor0" );
    U( color1, "uColor1" );
    U( alpha0, "uAlpha0" );
    U( alpha1, "uAlpha1" );
    U( prim, "uPrim" );
    U( env, "uEnv" );
    U( fill, "uFill" );
    U( primLodFrac, "uPrimLodFrac" );
    U( k5, "uK5" );
    U( alphaRef, "uAlphaRef" );
    U( tex0, "uTex0" );
    U( tex1, "uTex1" );
    U( fog, "uFog" );
    U( fogColor, "uFogColor" );
    U( fogShade, "uFogShade" );
    U( fogMul, "uFogMul" );
    U( fogOffset, "uFogOffset" );
    U( linear0, "uLinear0" );
    U( linear1, "uLinear1" );
    U( snap, "uSnap" );
    U( xScale, "uXScale" );
#undef U
    glUniform1i( r_uniforms.tex0, 0 );
    glUniform1i( r_uniforms.tex1, 1 );

    glGenVertexArrays( 1, &r_vao );
    glBindVertexArray( r_vao );
    glGenBuffers( 1, &r_vbo );
    glBindBuffer( GL_ARRAY_BUFFER, r_vbo );
    glEnableVertexAttribArray( 0 );
    glEnableVertexAttribArray( 1 );
    glEnableVertexAttribArray( 2 );
    glVertexAttribPointer( 0, 4, GL_FLOAT, GL_FALSE, sizeof( rVertex_t ), (void *)offsetof( rVertex_t, pos ) );
    glVertexAttribPointer( 1, 2, GL_FLOAT, GL_FALSE, sizeof( rVertex_t ), (void *)offsetof( rVertex_t, uv ) );
    glVertexAttribPointer( 2, 4, GL_FLOAT, GL_FALSE, sizeof( rVertex_t ), (void *)offsetof( rVertex_t, shade ) );
}

/* the largest rectangle of tw by th's shape in a window of ww by wh pixels */
static void R_Fit( int ww, int wh, int tw, int th, int *w, int *h ) {
    if ( (long long)ww * th > (long long)wh * tw ) {
        *h = wh;
        *w = (int)( (long long)wh * tw / th );
    } else {
        *w = ww;
        *h = (int)( (long long)ww * th / tw );
    }
}

/* whether aspect (0: the window's, of ww by wh pixels) is wider than 4:3, and how much */
static float R_Aspect( int ww, int wh ) {
    float aspect = r_aspect > 0.0f ? r_aspect : wh > 0 ? (float)ww / wh : 0.0f;

    return aspect > (float)R_SCREEN_WIDTH / R_SCREEN_HEIGHT + 0.001f ? aspect : 0.0f;
}

/* the targets' 4:3 area (*w43 by *h) and side margins for a window of ww by wh pixels: 320x240 times the scale,
   or the window's largest 4:3 rectangle; a wide screen adds margins of whole pixels at the same scale (in the
   window's case, so that the whole is the window's largest rectangle of that shape) */
static void R_TargetSize( int ww, int wh, int *w43, int *h, int *margin ) {
    float aspect = R_Aspect( ww, wh );

    *margin = 0;
    if ( r_scale != 0 ) {
        *w43 = R_SCREEN_WIDTH * r_scale;
        *h = R_SCREEN_HEIGHT * r_scale;
        if ( aspect > 0.0f ) {
            *margin = (int)floorf( ( *h * aspect - *w43 ) / 2.0f + 0.5f );
        }
    } else if ( aspect == 0.0f ) {
        R_Fit( ww, wh, R_SCREEN_WIDTH, R_SCREEN_HEIGHT, w43, h );
    } else {
        int w;

        if ( ww > wh * aspect ) {
            *h = wh;
            w = (int)( wh * aspect + 0.5f );
        } else {
            w = ww;
            *h = (int)( ww / aspect + 0.5f );
        }
        *w43 = *h * R_SCREEN_WIDTH / R_SCREEN_HEIGHT;
        *margin = w > *w43 ? ( w - *w43 ) / 2 : 0;
    }
}

static void R_SetSize( int w43, int h, int margin ) {
    r_w43 = w43 > 0 ? w43 : 1;
    r_height = h > 0 ? h : 1;
    r_margin = margin > 0 ? margin : 0;
    r_width = r_w43 + 2 * r_margin;
    r_snap = r_w43 % R_SCREEN_WIDTH != 0 || r_height % R_SCREEN_HEIGHT != 0 ||
             r_w43 / R_SCREEN_WIDTH != r_height / R_SCREEN_HEIGHT;
}

int R_Init( const rConfig_t *config ) {
    /* resolution = window renders at the window's real pixels, also on a display that scales its windows */
    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE |
                            ( config->scale == 0 ? SDL_WINDOW_HIGH_PIXEL_DENSITY : 0 ) |
                            ( config->hidden ? SDL_WINDOW_HIDDEN : 0 );
    static const uint8_t white[4] = { 255, 255, 255, 255 };
    int ww = config->windowWidth, wh = config->windowHeight, w43, h, margin;

    if ( !SDL_Init( SDL_INIT_VIDEO ) ) {
        R_Fatal( "SDL_Init", SDL_GetError() );
    }
    SDL_GL_SetAttribute( SDL_GL_CONTEXT_MAJOR_VERSION, 3 );
    SDL_GL_SetAttribute( SDL_GL_CONTEXT_MINOR_VERSION, 3 );
    SDL_GL_SetAttribute( SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE );
#ifdef __APPLE__
    /* macOS gives a 3.2+ core context only to a forward-compatible request */
    SDL_GL_SetAttribute( SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG );
#endif
    SDL_GL_SetAttribute( SDL_GL_DOUBLEBUFFER, 1 );
    r_scale = config->scale;
    r_aspect = config->aspect;
    if ( ww <= 0 || wh <= 0 ) {
        ww = R_SCREEN_WIDTH * ( r_scale ? r_scale : 2 );
        wh = R_SCREEN_HEIGHT * ( r_scale ? r_scale : 2 );
    }
    r_window = SDL_CreateWindow( "Super Bowling 64", ww, wh, flags );
    if ( r_window == NULL ) {
        R_Fatal( "SDL_CreateWindow", SDL_GetError() );
    }
    r_context = SDL_GL_CreateContext( r_window );
    if ( r_context == NULL ) {
        R_Fatal( "SDL_GL_CreateContext", SDL_GetError() );
    }
    SDL_GL_SetSwapInterval( config->vsync ? 1 : 0 );
#define X( type, name ) \
    if ( ( p_##name = (type)SDL_GL_GetProcAddress( #name ) ) == NULL ) { \
        R_Fatal( "missing GL function", #name ); \
    }
    R_GL_FUNCS
#undef X
    if ( config->msaa > 1 ) {
        GLint max = 0;

        glGetIntegerv( GL_MAX_SAMPLES, &max );
        r_samples = config->msaa < max ? config->msaa : max;
        if ( r_samples < 2 ) {
            r_samples = 0;
        }
    }
    if ( config->fullscreen ) {
        R_ToggleFullscreen();
    }
    SDL_GetWindowSizeInPixels( r_window, &ww, &wh );
    R_TargetSize( ww, wh, &w43, &h, &margin );
    R_SetSize( w43, h, margin );
    hal_print( "r_gl: %s, targets %dx%d%s, %d samples\n", (const char *)glGetString( GL_RENDERER ), r_width,
               r_height, r_scale ? "" : " (the window's)", r_samples );
    R_InitProgram();
    r_whiteTexture = R_CreateTexture( 1, 1, white );
    r_white = r_whiteTexture->name;
    glDisable( GL_CULL_FACE );
    return 1;
}

void R_ToggleFullscreen( void ) {
    int on = !( SDL_GetWindowFlags( r_window ) & SDL_WINDOW_FULLSCREEN );

    /* no display mode: borderless, at the desktop's */
    SDL_SetWindowFullscreenMode( r_window, NULL );
    if ( !SDL_SetWindowFullscreen( r_window, on ) ) {
        hal_print( "r_gl: fullscreen: %s\n", SDL_GetError() );
        return;
    }
    SDL_SyncWindow( r_window );
    {
        int ww, wh;

        SDL_GetWindowSizeInPixels( r_window, &ww, &wh );
        hal_print( "r_gl: %s, the window %dx%d pixels\n", on ? "fullscreen" : "windowed", ww, wh );
    }
}

void R_SetWindowSize( int width, int height ) {
    int ww, wh;

    SDL_SetWindowSize( r_window, width, height );
    SDL_SyncWindow( r_window );
    SDL_GetWindowSizeInPixels( r_window, &ww, &wh );
    hal_log( "r_gl: the window %dx%d pixels\n", ww, wh );
}

void R_SetTitle( const char *title ) {
    SDL_SetWindowTitle( r_window, title );
}

void R_Shutdown( void ) {
    if ( r_whiteTexture != NULL ) {
        R_DeleteTexture( r_whiteTexture );
        r_whiteTexture = NULL;
    }
    if ( r_context != NULL ) {
        SDL_GL_DestroyContext( r_context );
    }
    if ( r_window != NULL ) {
        SDL_DestroyWindow( r_window );
    }
    SDL_Quit();
}

/* ===== Targets ===== */

/* t's GL objects at the targets' size, cleared */
static void R_CreateStorage( rTarget_t *t ) {
    glGenTextures( 1, &t->color );
    glBindTexture( GL_TEXTURE_2D, t->color );
    glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, r_width, r_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
    glGenRenderbuffers( 1, &t->depth );
    glBindRenderbuffer( GL_RENDERBUFFER, t->depth );
    if ( r_samples ) {
        glRenderbufferStorageMultisample( GL_RENDERBUFFER, r_samples, GL_DEPTH_COMPONENT24, r_width, r_height );
        glGenRenderbuffers( 1, &t->msColor );
        glBindRenderbuffer( GL_RENDERBUFFER, t->msColor );
        glRenderbufferStorageMultisample( GL_RENDERBUFFER, r_samples, GL_RGBA8, r_width, r_height );
        glGenFramebuffers( 1, &t->resolveFbo );
        glBindFramebuffer( GL_FRAMEBUFFER, t->resolveFbo );
        glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->color, 0 );
        if ( glCheckFramebufferStatus( GL_FRAMEBUFFER ) != GL_FRAMEBUFFER_COMPLETE ) {
            R_Fatal( "incomplete framebuffer", "resolve" );
        }
        glDisable( GL_SCISSOR_TEST );
        glClearColor( 0, 0, 0, 1 );
        glClear( GL_COLOR_BUFFER_BIT );
    } else {
        glRenderbufferStorage( GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, r_width, r_height );
    }
    glGenFramebuffers( 1, &t->fbo );
    glBindFramebuffer( GL_FRAMEBUFFER, t->fbo );
    if ( r_samples ) {
        glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, t->msColor );
    } else {
        glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->color, 0 );
        t->resolveFbo = t->fbo;
    }
    glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t->depth );
    if ( glCheckFramebufferStatus( GL_FRAMEBUFFER ) != GL_FRAMEBUFFER_COMPLETE ) {
        R_Fatal( "incomplete framebuffer", NULL );
    }
    glDisable( GL_SCISSOR_TEST );
    glClearColor( 0, 0, 0, 1 );
    glClearDepth( 1.0 );
    glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
    t->dirty = 0;
}

static void R_DeleteStorage( rTarget_t *t ) {
    if ( t->resolveFbo != t->fbo ) {
        glDeleteFramebuffers( 1, &t->resolveFbo );
        glDeleteRenderbuffers( 1, &t->msColor );
    }
    glDeleteFramebuffers( 1, &t->fbo );
    glDeleteRenderbuffers( 1, &t->depth );
    glDeleteTextures( 1, &t->color );
    t->fbo = t->resolveFbo = t->msColor = t->depth = t->color = 0;
}

/* the samples drawn into t since its last resolve, into its colour texture */
static void R_Resolve( rTarget_t *t ) {
    if ( t->dirty && t->resolveFbo != t->fbo ) {
        glDisable( GL_SCISSOR_TEST );
        glBindFramebuffer( GL_READ_FRAMEBUFFER, t->fbo );
        glBindFramebuffer( GL_DRAW_FRAMEBUFFER, t->resolveFbo );
        glBlitFramebuffer( 0, 0, r_width, r_height, 0, 0, r_width, r_height, GL_COLOR_BUFFER_BIT, GL_NEAREST );
    }
    t->dirty = 0;
}

/* every target to a new size (the window's, resolution = window or aspect = window), keeping its picture scaled */
static void R_ResizeTargets( int w43, int h, int margin ) {
    int oldW = r_width, oldH = r_height, i;

    R_SetSize( w43, h, margin );
    for ( i = 0; i < r_numTargets; i++ ) {
        rTarget_t old = r_targets[i];
        rTarget_t *t = &r_targets[i];

        R_Resolve( &old );
        R_CreateStorage( t );
        glDisable( GL_SCISSOR_TEST );
        glBindFramebuffer( GL_READ_FRAMEBUFFER, old.resolveFbo );
        glBindFramebuffer( GL_DRAW_FRAMEBUFFER, t->resolveFbo );
        glBlitFramebuffer( 0, 0, oldW, oldH, 0, 0, r_width, r_height, GL_COLOR_BUFFER_BIT, GL_LINEAR );
        R_DeleteStorage( &old );
    }
    hal_log( "r_gl: targets %dx%d\n", r_width, r_height );
}

static rTarget_t *R_FindTarget( const void *id, int create ) {
    rTarget_t *t;
    int i;

    for ( i = 0; i < r_numTargets; i++ ) {
        if ( r_targets[i].id == id ) {
            return &r_targets[i];
        }
    }
    if ( !create ) {
        return NULL;
    }
    if ( r_numTargets == R_MAX_TARGETS ) {
        R_Fatal( "too many render targets", NULL );
    }
    t = &r_targets[r_numTargets++];
    t->id = id;
    R_CreateStorage( t );
    return t;
}

void R_SetTarget( const void *id ) {
    r_current = R_FindTarget( id, 1 );
    glBindFramebuffer( GL_FRAMEBUFFER, r_current->fbo );
    glViewport( 0, 0, r_width, r_height );
}

float R_ScreenMargin( void ) {
    return r_margin == 0 ? 0.0f : r_margin * (float)R_SCREEN_WIDTH / r_w43;
}

void R_ClearMargins( void ) {
    if ( r_current == NULL || r_margin == 0 ) {
        return;
    }
    glEnable( GL_SCISSOR_TEST );
    glClearColor( 0, 0, 0, 1 );
    glScissor( 0, 0, r_margin, r_height );
    glClear( GL_COLOR_BUFFER_BIT );
    glScissor( r_margin + r_w43, 0, r_width - r_margin - r_w43, r_height );
    glClear( GL_COLOR_BUFFER_BIT );
    r_current->dirty = 1;
}

void R_ClearDepth( void ) {
    if ( r_current == NULL ) {
        return;
    }
    glDisable( GL_SCISSOR_TEST );
    glDepthMask( GL_TRUE );
    glClearDepth( 1.0 );
    glClear( GL_DEPTH_BUFFER_BIT );
}

/* ===== Drawing ===== */

static void R_BindTexture( int unit, rTexture_t *texture, int linear, rWrap_t s, rWrap_t t ) {
    static const GLint wraps[] = { GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE };

    glActiveTexture( GL_TEXTURE0 + unit );
    glBindTexture( GL_TEXTURE_2D, texture != NULL ? texture->name : r_white );
    /* bilinear filtering is the shader's (sampleTex) */
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
    glUniform1i( unit == 0 ? r_uniforms.linear0 : r_uniforms.linear1, linear );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wraps[s] );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wraps[t] );
}

void R_DrawTriangles( const rState_t *state, const rVertex_t *verts, int count ) {
    GLint sel[4];
    int i, w, h, x0, y0, x1, y1;

    if ( r_current == NULL || count <= 0 ) {
        return;
    }
    w = state->scissor[2] - state->scissor[0];
    h = state->scissor[3] - state->scissor[1];
    if ( w <= 0 || h <= 0 ) {
        return;
    }
    if ( !r_snap ) {
        int k = r_w43 / R_SCREEN_WIDTH;

        x0 = state->scissor[0] * k + r_margin;
        x1 = state->scissor[2] * k + r_margin;
        y0 = ( R_SCREEN_HEIGHT - state->scissor[3] ) * k;
        y1 = ( R_SCREEN_HEIGHT - state->scissor[1] ) * k;
    } else {
        /* rounded as the rectangles' corners are */
        float kx = (float)r_w43 / R_SCREEN_WIDTH, ky = (float)r_height / R_SCREEN_HEIGHT;

        x0 = (int)floorf( state->scissor[0] * kx + 0.5f ) + r_margin;
        x1 = (int)floorf( state->scissor[2] * kx + 0.5f ) + r_margin;
        y0 = (int)floorf( ( R_SCREEN_HEIGHT - state->scissor[3] ) * ky + 0.5f );
        y1 = (int)floorf( ( R_SCREEN_HEIGHT - state->scissor[1] ) * ky + 0.5f );
    }
    /* a wide screen's edges, as the HAL extends them, to the target's */
    x0 = x0 < 0 ? 0 : x0;
    x1 = x1 > r_width ? r_width : x1;
    y0 = y0 < 0 ? 0 : y0;
    y1 = y1 > r_height ? r_height : y1;
    if ( x1 <= x0 || y1 <= y0 ) {
        return;
    }
    glEnable( GL_SCISSOR_TEST );
    glScissor( x0, y0, x1 - x0, y1 - y0 );
    r_current->dirty = 1;
    glUniform1f( r_uniforms.xScale, (float)r_w43 / r_width );
    if ( r_snap && state->rect ) {
        glUniform2f( r_uniforms.snap, (float)r_width, (float)r_height );
    } else {
        glUniform2f( r_uniforms.snap, 0.0f, 0.0f );
    }

    glUniform1i( r_uniforms.mode, state->mode );
    glUniform1i( r_uniforms.cycles, state->cycles );
#define SEL( loc, src ) \
    for ( i = 0; i < 4; i++ ) { \
        sel[i] = ( src )[i]; \
    } \
    glUniform4iv( loc, 1, sel )
    SEL( r_uniforms.color0, state->color[0] );
    SEL( r_uniforms.color1, state->color[1] );
    SEL( r_uniforms.alpha0, state->alpha[0] );
    SEL( r_uniforms.alpha1, state->alpha[1] );
#undef SEL
    glUniform4fv( r_uniforms.prim, 1, state->prim );
    glUniform4fv( r_uniforms.env, 1, state->env );
    glUniform4fv( r_uniforms.fill, 1, state->fill );
    glUniform1f( r_uniforms.primLodFrac, state->primLodFrac );
    glUniform1f( r_uniforms.k5, state->k5 );
    glUniform1f( r_uniforms.alphaRef, state->alphaRef );
    glUniform1i( r_uniforms.fog, state->fog );
    glUniform1i( r_uniforms.fogShade, state->fogShade );
    glUniform1f( r_uniforms.fogMul, state->fogMul );
    glUniform1f( r_uniforms.fogOffset, state->fogOffset );
    glUniform4fv( r_uniforms.fogColor, 1, state->fogColor );
    for ( i = 0; i < 2; i++ ) {
        R_BindTexture( i, state->texture[i], state->linear[i], state->wrapS[i], state->wrapT[i] );
    }

    if ( state->blend == R_BLEND_ALPHA ) {
        glEnable( GL_BLEND );
        glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
    } else {
        glDisable( GL_BLEND );
    }
    if ( state->depthTest || state->depthWrite ) {
        glEnable( GL_DEPTH_TEST );
        glDepthFunc( state->depthTest ? GL_LEQUAL : GL_ALWAYS );
    } else {
        glDisable( GL_DEPTH_TEST );
    }
    glDepthMask( state->depthWrite ? GL_TRUE : GL_FALSE );
    if ( state->decal ) {
        glEnable( GL_POLYGON_OFFSET_FILL );
        glPolygonOffset( -1.0f, -2.0f );
    } else {
        glDisable( GL_POLYGON_OFFSET_FILL );
    }
    if ( state->cull != R_CULL_NONE ) {
        static const GLenum faces[] = { GL_BACK, GL_BACK, GL_FRONT, GL_FRONT_AND_BACK };

        glEnable( GL_CULL_FACE );
        glCullFace( faces[state->cull] );
    } else {
        glDisable( GL_CULL_FACE );
    }

    glBufferData( GL_ARRAY_BUFFER, count * sizeof( rVertex_t ), verts, GL_STREAM_DRAW );
    glDrawArrays( GL_TRIANGLES, 0, count );
}

/* ===== Textures ===== */

rTexture_t *R_CreateTexture( int width, int height, const uint8_t *rgba ) {
    rTexture_t *texture = malloc( sizeof( *texture ) );

    texture->width = width;
    texture->height = height;
    glGenTextures( 1, &texture->name );
    glActiveTexture( GL_TEXTURE0 );
    glBindTexture( GL_TEXTURE_2D, texture->name );
    glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
    glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0 );
    return texture;
}

void R_DeleteTexture( rTexture_t *texture ) {
    glDeleteTextures( 1, &texture->name );
    free( texture );
}

/* ===== The window ===== */

/* t in the window's back buffer: its largest rectangle of the targets' shape, centred, black around it; the
window's size into *ww, *wh. The targets first follow the window's size (resolution = window) or shape
(aspect = window) */
static void R_DrawWindow( rTarget_t *t, int *ww, int *wh ) {
    int w, h, x, y, w43, margin;

    SDL_GetWindowSizeInPixels( r_window, ww, wh );
    R_TargetSize( *ww, *wh, &w43, &h, &margin );
    if ( w43 > 0 && h > 0 && ( w43 != r_w43 || h != r_height || margin != r_margin ) ) {
        R_ResizeTargets( w43, h, margin );
    }
    R_Fit( *ww, *wh, r_width, r_height, &w, &h );
    x = ( *ww - w ) / 2;
    y = ( *wh - h ) / 2;
    R_Resolve( t );
    glBindFramebuffer( GL_DRAW_FRAMEBUFFER, 0 );
    glDisable( GL_SCISSOR_TEST );
    glViewport( 0, 0, *ww, *wh );
    glClearColor( 0, 0, 0, 1 );
    glClear( GL_COLOR_BUFFER_BIT );
    glBindFramebuffer( GL_READ_FRAMEBUFFER, t->resolveFbo );
    glBlitFramebuffer( 0, 0, r_width, r_height, x, y, x + w, y + h, GL_COLOR_BUFFER_BIT,
                       w == r_width && h == r_height ? GL_NEAREST : GL_LINEAR );
}

/* back to the target being drawn */
static void R_Rebind( void ) {
    glBindFramebuffer( GL_FRAMEBUFFER, r_current != NULL ? r_current->fbo : 0 );
    if ( r_current != NULL ) {
        glViewport( 0, 0, r_width, r_height );
    }
}

void R_Present( const void *id ) {
    rTarget_t *t = R_FindTarget( id, 0 );
    int ww, wh;

    if ( t == NULL ) {
        return;
    }
    R_DrawWindow( t, &ww, &wh );
    SDL_GL_SwapWindow( r_window );
    R_Rebind();
}

/* reads w by h RGBA8 pixels of the framebuffer bound for reading, top row first */
static uint8_t *R_ReadPixels( int w, int h ) {
    uint8_t *pixels = malloc( (size_t)w * h * 4 ), *row = malloc( (size_t)w * 4 );
    int y;

    glPixelStorei( GL_PACK_ALIGNMENT, 1 );
    glReadPixels( 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels );
    /* GL's rows run from the bottom */
    for ( y = 0; y < h / 2; y++ ) {
        memcpy( row, pixels + (size_t)y * w * 4, (size_t)w * 4 );
        memcpy( pixels + (size_t)y * w * 4, pixels + (size_t)( h - 1 - y ) * w * 4, (size_t)w * 4 );
        memcpy( pixels + (size_t)( h - 1 - y ) * w * 4, row, (size_t)w * 4 );
    }
    free( row );
    return pixels;
}

int R_ReadWindow( const void *id, uint8_t **rgba, int *width, int *height ) {
    rTarget_t *t = R_FindTarget( id, 0 );

    if ( t == NULL ) {
        return 0;
    }
    R_DrawWindow( t, width, height );
    glBindFramebuffer( GL_READ_FRAMEBUFFER, 0 );
    glReadBuffer( GL_BACK );
    *rgba = R_ReadPixels( *width, *height );
    R_Rebind();
    return 1;
}

int R_ReadTarget( const void *id, uint8_t **rgba, int *width, int *height ) {
    rTarget_t *t = R_FindTarget( id, 0 );

    if ( t == NULL ) {
        return 0;
    }
    R_Resolve( t );
    glBindFramebuffer( GL_READ_FRAMEBUFFER, t->resolveFbo );
    *rgba = R_ReadPixels( r_width, r_height );
    R_Rebind();
    *width = r_width;
    *height = r_height;
    return 1;
}
