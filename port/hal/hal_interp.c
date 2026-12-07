/*
hal_interp.c -- frame interpolation (frame_interpolation = 1 or display): in-between frames from the last two
graphics tasks

The game's logic runs at 30 frames a second and the scheduler shows a new framebuffer every second retrace. With
the setting at 1, the retrace between two shown frames shows a frame drawn between them (with display, the
scheduler loop draws them at the display's refresh, at the fraction of the way the clock has come between the two
frames, hal_os.c): the renderer's calls of the
task that will be shown next (B), replayed into a target of their own, with each 3D vertex moved to where the
matrices blended between the task shown (A) and B put it. The game's clock, logic and lists are untouched; the
real frames are drawn and shown exactly as without the setting. See docs/porting.md, "Frame interpolation".

What is recorded (hal_gfx.c, through interp.h): for each task its renderer calls in order (target, depth clear,
margin clear, triangles with their full state and clip-space vertices), the value of every Mtx it loaded by address,
and for each 3D vertex its object-space position and its transform (the addresses of the modelview, view and
projection Mtx, and the viewport mapping).

Matching: an Mtx keeps its address from frame to frame (an object's joint, a camera), except that the game keeps
two of most of them, used in turn by sched_bufferIndex (mtxL[2], viewL[2], projL[2]): a matrix of B at address a
is A's at a, or else at a + ( parity A - parity B ) * sizeof( Mtx ). A matrix A lacks (an object that appears) is
drawn as B has it.

Blending, at t of the way from A to B:
- an object's modelview (rigid with scale): translation and scale linearly, rotation by quaternion slerp; a
  rotation of more than INTERP_MAX_TURN degrees takes B's rotation (a spin too fast to tell its direction), a
  translation of more than INTERP_TELEPORT world units takes B's matrix (a teleport); a matrix that is not a
  rotation and scale (shear) is blended element by element;
- a camera (the view Mtx the game multiplies into the projection): its inverse, the camera's place and
  orientation in the world, is blended as above and inverted back, so the eye moves on a straight line; a cut
  (the eye moved more than INTERP_CUT_DIST, or turned more than INTERP_CUT_TURN degrees) takes B's view and
  projection for every draw of that view, as does a view whose viewport changed shape (a split screen that starts);
- a viewport that keeps its shape (game select's lane preview, which grows each frame): its scale and offset
  linearly, and the scissor of the view's 3D draws moved with it, so the view zooms smoothly;
- the projection (guPerspective, the field of view): element by element.
2D (rectangles, images, text, lines) and everything not in a matched transform is drawn as B drew it: the HUD,
fades and menus are the newer frame's, never blended.
*/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port/interp.h"

#include "port/log.h"

#define INTERP_RECS         4               /* tasks kept (a ring by task number) */
#define INTERP_MAX_TURN     150.0f          /* degrees of an object's turn in one frame blended at most */
#define INTERP_TELEPORT     100.0f          /* world units an object moves in one frame at most (measured: 25) */
#define INTERP_CUT_DIST     100.0f          /* world units a camera's eye moves in one frame at most (measured: 45,
                                               the cuts 177 and more) */
#define INTERP_CUT_TURN     30.0f           /* degrees a camera turns in one frame at most (measured: 4) */
#define INTERP_MTX_SIZE     64              /* sizeof( Mtx ): the step between the per-buffer copies */
#define INTERP_VIEW_SHAPE   1e-3f           /* the largest change of a viewport's aspect (relative) that still blends */

enum { CMD_TARGET, CMD_CLEARDEPTH, CMD_CLEARMARGINS, CMD_DRAW };

typedef struct {
    int op;
    const void *id;                         /* CMD_TARGET */
    rState_t state;                         /* CMD_DRAW */
    int first, count, hasSource;
} interpCmd_t;

typedef struct {
    uintptr_t key;
    float m[4][4];
} interpMtx_t;

typedef struct {
    int valid;
    unsigned task;
    int parity;
    const void *fb;                         /* the framebuffer it draws (NULL: none yet) */
    int otherTarget;                        /* it drew into more than one framebuffer */
    interpCmd_t *cmds;
    int numCmds, capCmds;
    rVertex_t *verts;
    interpSource_t *src;
    int numVerts, capVerts;
    interpXform_t *xforms;
    int numXforms, capXforms;
    interpMtx_t *mtx;
    int numMtx, capMtx;
    int *hash;                              /* open addressing over mtx, capHash a power of two */
    int capHash;
} interpRec_t;

int interp_on;
static float interp_measure[4];             /* SB64_INTERP_LOG: this frame's largest camera move and turn, object move
                                               and turn */
static int interp_measuring;

static interpRec_t interp_recs[INTERP_RECS];
static interpRec_t *interp_rec;             /* the task being recorded */
static unsigned interp_tasks;
static unsigned interp_shownTask;           /* the task of the frame shown (0: none yet) */
static const void *interp_shownFb;
static unsigned interp_no3dTask;            /* the last next task found without 3D to blend */
static char interp_target;                  /* the in-between target's id */
static rVertex_t *interp_out;               /* a draw's vertices, moved */
static int interp_capOut;
enum { EV_CUT, EV_VIEW, EV_ZOOM, EV_TELEPORT, EV_FASTTURN, EV_SHEAR, EV_COUNT };
static const char *const interp_eventNames[EV_COUNT] = { "camera cuts", "view changes", "view zooms", "teleports",
                                                          "fast turns", "shears" };
static struct {
    unsigned drawn, noNext, noMatch;
    unsigned events[EV_COUNT];          /* in-between frames with at least one */
} interp_stats;
static unsigned interp_frameEvents;     /* EV_* bits of the in-between frame being drawn */

static void *Interp_Grow( void *p, int *cap, int need, size_t size ) {
    if ( need > *cap ) {
        int n = *cap != 0 ? *cap : 256;

        while ( n < need ) {
            n *= 2;
        }
        p = realloc( p, (size_t)n * size );
        if ( p == NULL ) {
            hal_panic( "hal_interp: out of memory" );
        }
        *cap = n;
    }
    return p;
}

/* ===== Recording ===== */

void Interp_BeginTask( int parity ) {
    static int once;

    if ( !once ) {
        once = 1;
        interp_measuring = getenv( "SB64_INTERP_LOG" ) != NULL;
    }
    interpRec_t *r = &interp_recs[++interp_tasks % INTERP_RECS];

    r->valid = 0;
    r->task = interp_tasks;
    r->parity = parity;
    r->fb = NULL;
    r->otherTarget = 0;
    r->numCmds = r->numVerts = r->numXforms = r->numMtx = 0;
    if ( r->hash != NULL ) {
        memset( r->hash, 0xFF, (size_t)r->capHash * sizeof( int ) );
    }
    interp_rec = r;
}

void Interp_EndTask( void ) {
    if ( interp_rec != NULL ) {
        interp_rec->valid = interp_rec->fb != NULL && !interp_rec->otherTarget;
        interp_rec = NULL;
    }
}

static unsigned Interp_HashKey( uintptr_t key, int cap ) {
    return (unsigned)( ( key >> 3 ) * 0x9E3779B1u ) & ( cap - 1 );
}

static const interpMtx_t *Interp_FindMtx( const interpRec_t *r, uintptr_t key ) {
    unsigned h;

    if ( r->capHash == 0 ) {
        return NULL;
    }
    for ( h = Interp_HashKey( key, r->capHash ); r->hash[h] >= 0; h = ( h + 1 ) & ( r->capHash - 1 ) ) {
        if ( r->mtx[r->hash[h]].key == key ) {
            return &r->mtx[r->hash[h]];
        }
    }
    return NULL;
}

static void Interp_Rehash( interpRec_t *r, int cap ) {
    int i;

    r->hash = realloc( r->hash, (size_t)cap * sizeof( int ) );
    r->capHash = cap;
    memset( r->hash, 0xFF, (size_t)cap * sizeof( int ) );
    for ( i = 0; i < r->numMtx; i++ ) {
        unsigned h = Interp_HashKey( r->mtx[i].key, cap );

        while ( r->hash[h] >= 0 ) {
            h = ( h + 1 ) & ( cap - 1 );
        }
        r->hash[h] = i;
    }
}

void Interp_Matrix( uintptr_t key, const float m[4][4] ) {
    interpRec_t *r = interp_rec;
    interpMtx_t *e;

    if ( r == NULL ) {
        return;
    }
    e = (interpMtx_t *)Interp_FindMtx( r, key );
    if ( e == NULL ) {
        if ( 2 * ( r->numMtx + 1 ) > r->capHash ) {
            r->mtx = Interp_Grow( r->mtx, &r->capMtx, r->numMtx + 1, sizeof( interpMtx_t ) );
            Interp_Rehash( r, r->capHash != 0 ? r->capHash * 2 : 512 );
        } else {
            r->mtx = Interp_Grow( r->mtx, &r->capMtx, r->numMtx + 1, sizeof( interpMtx_t ) );
        }
        e = &r->mtx[r->numMtx++];
        e->key = key;
        {
            unsigned h = Interp_HashKey( key, r->capHash );

            while ( r->hash[h] >= 0 ) {
                h = ( h + 1 ) & ( r->capHash - 1 );
            }
            r->hash[h] = r->numMtx - 1;
        }
    }
    memcpy( e->m, m, sizeof( e->m ) );
}

static int Interp_SameXform( const interpXform_t *a, const interpXform_t *b ) {
    return a->mv == b->mv && a->view == b->view && a->proj == b->proj && a->ax == b->ax && a->bx == b->bx &&
           a->ay == b->ay && a->by == b->by;
}

int Interp_Xform( const interpXform_t *x ) {
    interpRec_t *r = interp_rec;

    if ( r == NULL ) {
        return -1;
    }
    if ( r->numXforms != 0 && Interp_SameXform( &r->xforms[r->numXforms - 1], x ) ) {
        return r->numXforms - 1;
    }
    r->xforms = Interp_Grow( r->xforms, &r->capXforms, r->numXforms + 1, sizeof( interpXform_t ) );
    r->xforms[r->numXforms] = *x;
    return r->numXforms++;
}

static interpCmd_t *Interp_AddCmd( int op ) {
    interpRec_t *r = interp_rec;

    r->cmds = Interp_Grow( r->cmds, &r->capCmds, r->numCmds + 1, sizeof( interpCmd_t ) );
    r->cmds[r->numCmds].op = op;
    r->cmds[r->numCmds].hasSource = 0;
    return &r->cmds[r->numCmds++];
}

void Interp_SetTarget( const void *id ) {
    if ( interp_rec == NULL ) {
        return;
    }
    if ( interp_rec->fb == NULL ) {
        interp_rec->fb = id;
    } else if ( interp_rec->fb != id ) {
        interp_rec->otherTarget = 1;
    }
    Interp_AddCmd( CMD_TARGET )->id = id;
}

void Interp_ClearDepth( void ) {
    if ( interp_rec != NULL ) {
        Interp_AddCmd( CMD_CLEARDEPTH );
    }
}

void Interp_ClearMargins( void ) {
    if ( interp_rec != NULL ) {
        Interp_AddCmd( CMD_CLEARMARGINS );
    }
}

void Interp_Draw( const rState_t *state, const rVertex_t *verts, const interpSource_t *src, int count ) {
    interpRec_t *r = interp_rec;
    interpCmd_t *c;

    if ( r == NULL || count <= 0 ) {
        return;
    }
    c = Interp_AddCmd( CMD_DRAW );
    c->state = *state;
    c->first = r->numVerts;
    c->count = count;
    c->hasSource = src != NULL;
    if ( r->numVerts + count > r->capVerts ) {
        r->verts = Interp_Grow( r->verts, &r->capVerts, r->numVerts + count, sizeof( rVertex_t ) );
        r->src = realloc( r->src, (size_t)r->capVerts * sizeof( interpSource_t ) );
    }
    memcpy( r->verts + r->numVerts, verts, (size_t)count * sizeof( rVertex_t ) );
    if ( src != NULL ) {
        memcpy( r->src + r->numVerts, src, (size_t)count * sizeof( interpSource_t ) );
    }
    r->numVerts += count;
}

/* ===== Matrices ===== */

typedef struct {
    float x, y, z, w;
} interpQuat_t;

static void Interp_Mul( float out[4][4], const float a[4][4], const float b[4][4] ) {
    float r[4][4];
    int i, j;

    for ( i = 0; i < 4; i++ ) {
        for ( j = 0; j < 4; j++ ) {
            r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
        }
    }
    memcpy( out, r, sizeof( r ) );
}

static void Interp_Lerp( float out[4][4], const float a[4][4], const float b[4][4], float t ) {
    int i, j;

    for ( i = 0; i < 4; i++ ) {
        for ( j = 0; j < 4; j++ ) {
            out[i][j] = a[i][j] + ( b[i][j] - a[i][j] ) * t;
        }
    }
}

/* the inverse of an affine matrix (row vectors: the last column 0, 0, 0, 1); FALSE when it is singular or not
   affine */
static int Interp_InvertAffine( float out[4][4], const float m[4][4] ) {
    float det, inv[3][3];
    int i, j;

    if ( fabsf( m[0][3] ) > 1e-4f || fabsf( m[1][3] ) > 1e-4f || fabsf( m[2][3] ) > 1e-4f ||
         fabsf( m[3][3] - 1.0f ) > 1e-4f ) {
        return 0;
    }
    inv[0][0] = m[1][1] * m[2][2] - m[1][2] * m[2][1];
    inv[0][1] = m[0][2] * m[2][1] - m[0][1] * m[2][2];
    inv[0][2] = m[0][1] * m[1][2] - m[0][2] * m[1][1];
    inv[1][0] = m[1][2] * m[2][0] - m[1][0] * m[2][2];
    inv[1][1] = m[0][0] * m[2][2] - m[0][2] * m[2][0];
    inv[1][2] = m[0][2] * m[1][0] - m[0][0] * m[1][2];
    inv[2][0] = m[1][0] * m[2][1] - m[1][1] * m[2][0];
    inv[2][1] = m[0][1] * m[2][0] - m[0][0] * m[2][1];
    inv[2][2] = m[0][0] * m[1][1] - m[0][1] * m[1][0];
    det = m[0][0] * inv[0][0] + m[0][1] * inv[1][0] + m[0][2] * inv[2][0];
    if ( fabsf( det ) < 1e-12f ) {
        return 0;
    }
    for ( i = 0; i < 3; i++ ) {
        for ( j = 0; j < 3; j++ ) {
            out[i][j] = inv[i][j] / det;
        }
        out[i][3] = 0.0f;
    }
    for ( j = 0; j < 3; j++ ) {
        out[3][j] = -( m[3][0] * out[0][j] + m[3][1] * out[1][j] + m[3][2] * out[2][j] );
    }
    out[3][3] = 1.0f;
    return 1;
}

static interpQuat_t Interp_QuatFromRot( const float m[3][3] ) {
    interpQuat_t q;
    float tr = m[0][0] + m[1][1] + m[2][2], s;

    if ( tr > 0.0f ) {
        s = sqrtf( tr + 1.0f ) * 2.0f;
        q.w = s / 4.0f;
        q.x = ( m[2][1] - m[1][2] ) / s;
        q.y = ( m[0][2] - m[2][0] ) / s;
        q.z = ( m[1][0] - m[0][1] ) / s;
    } else if ( m[0][0] > m[1][1] && m[0][0] > m[2][2] ) {
        s = sqrtf( 1.0f + m[0][0] - m[1][1] - m[2][2] ) * 2.0f;
        q.w = ( m[2][1] - m[1][2] ) / s;
        q.x = s / 4.0f;
        q.y = ( m[0][1] + m[1][0] ) / s;
        q.z = ( m[0][2] + m[2][0] ) / s;
    } else if ( m[1][1] > m[2][2] ) {
        s = sqrtf( 1.0f + m[1][1] - m[0][0] - m[2][2] ) * 2.0f;
        q.w = ( m[0][2] - m[2][0] ) / s;
        q.x = ( m[0][1] + m[1][0] ) / s;
        q.y = s / 4.0f;
        q.z = ( m[1][2] + m[2][1] ) / s;
    } else {
        s = sqrtf( 1.0f + m[2][2] - m[0][0] - m[1][1] ) * 2.0f;
        q.w = ( m[1][0] - m[0][1] ) / s;
        q.x = ( m[0][2] + m[2][0] ) / s;
        q.y = ( m[1][2] + m[2][1] ) / s;
        q.z = s / 4.0f;
    }
    return q;
}

static void Interp_RotFromQuat( float m[3][3], interpQuat_t q ) {
    m[0][0] = 1.0f - 2.0f * ( q.y * q.y + q.z * q.z );
    m[0][1] = 2.0f * ( q.x * q.y - q.z * q.w );
    m[0][2] = 2.0f * ( q.x * q.z + q.y * q.w );
    m[1][0] = 2.0f * ( q.x * q.y + q.z * q.w );
    m[1][1] = 1.0f - 2.0f * ( q.x * q.x + q.z * q.z );
    m[1][2] = 2.0f * ( q.y * q.z - q.x * q.w );
    m[2][0] = 2.0f * ( q.x * q.z - q.y * q.w );
    m[2][1] = 2.0f * ( q.y * q.z + q.x * q.w );
    m[2][2] = 1.0f - 2.0f * ( q.x * q.x + q.y * q.y );
}

/* an affine matrix as rows of a rotation times per-row scales (a mirror makes the first scale negative), and its
   translation; FALSE when its rows are not perpendicular (shear) or it is not affine */
static int Interp_Decompose( const float m[4][4], float rot[3][3], float scale[3], float trans[3] ) {
    float det;
    int i, j;

    if ( fabsf( m[0][3] ) > 1e-4f || fabsf( m[1][3] ) > 1e-4f || fabsf( m[2][3] ) > 1e-4f ||
         fabsf( m[3][3] - 1.0f ) > 1e-4f ) {
        return 0;
    }
    for ( i = 0; i < 3; i++ ) {
        scale[i] = sqrtf( m[i][0] * m[i][0] + m[i][1] * m[i][1] + m[i][2] * m[i][2] );
        if ( scale[i] < 1e-8f ) {
            return 0;
        }
        for ( j = 0; j < 3; j++ ) {
            rot[i][j] = m[i][j] / scale[i];
        }
        trans[i] = m[3][i];
    }
    for ( i = 0; i < 3; i++ ) {
        const float *a = rot[i], *b = rot[( i + 1 ) % 3];

        if ( fabsf( a[0] * b[0] + a[1] * b[1] + a[2] * b[2] ) > 2e-3f ) {
            return 0;
        }
    }
    det = rot[0][0] * ( rot[1][1] * rot[2][2] - rot[1][2] * rot[2][1] ) -
          rot[0][1] * ( rot[1][0] * rot[2][2] - rot[1][2] * rot[2][0] ) +
          rot[0][2] * ( rot[1][0] * rot[2][1] - rot[1][1] * rot[2][0] );
    if ( det < 0.0f ) {
        scale[0] = -scale[0];
        for ( j = 0; j < 3; j++ ) {
            rot[0][j] = -rot[0][j];
        }
    }
    return 1;
}

/* the angle in degrees between two rotations */
static float Interp_TurnOf( interpQuat_t a, interpQuat_t b ) {
    float d = fabsf( a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w );

    return 2.0f * acosf( d > 1.0f ? 1.0f : d ) * ( 180.0f / 3.14159265f );
}

static interpQuat_t Interp_Slerp( interpQuat_t a, interpQuat_t b, float t ) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w, wa, wb, len;
    interpQuat_t q;

    if ( d < 0.0f ) {
        b.x = -b.x, b.y = -b.y, b.z = -b.z, b.w = -b.w;
        d = -d;
    }
    if ( d > 0.9995f ) {
        wa = 1.0f - t;
        wb = t;
    } else {
        float th = acosf( d ), s = sinf( th );

        wa = sinf( ( 1.0f - t ) * th ) / s;
        wb = sinf( t * th ) / s;
    }
    q.x = a.x * wa + b.x * wb;
    q.y = a.y * wa + b.y * wb;
    q.z = a.z * wa + b.z * wb;
    q.w = a.w * wa + b.w * wb;
    len = sqrtf( q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w );
    q.x /= len, q.y /= len, q.z /= len, q.w /= len;
    return q;
}

enum { BLEND_OK, BLEND_JUMP, BLEND_FASTTURN, BLEND_SHEAR };

/* a rigid (rotation, scale, translation) blend of a and b at t into out; maxMove and maxTurn: the jump
   thresholds (a jump: out is b); *moved and *turned: what it measured */
static int Interp_BlendRigid( float out[4][4], const float a[4][4], const float b[4][4], float t, float maxMove,
                              float maxTurn, int turnIsJump ) {
    float ra[3][3], rb[3][3], sa[3], sb[3], ta[3], tb[3], r[3][3], move;
    interpQuat_t qa, qb;
    float turn;
    int i, j, result = BLEND_OK;

    if ( memcmp( a, b, sizeof( float[4][4] ) ) == 0 ) {
        memcpy( out, b, sizeof( float[4][4] ) );
        return BLEND_OK;
    }
    if ( !Interp_Decompose( a, ra, sa, ta ) || !Interp_Decompose( b, rb, sb, tb ) || ( sa[0] < 0 ) != ( sb[0] < 0 ) ) {
        Interp_Lerp( out, a, b, t );
        return BLEND_SHEAR;
    }
    move = sqrtf( ( tb[0] - ta[0] ) * ( tb[0] - ta[0] ) + ( tb[1] - ta[1] ) * ( tb[1] - ta[1] ) +
                  ( tb[2] - ta[2] ) * ( tb[2] - ta[2] ) );
    if ( interp_measuring ) {
        int k = turnIsJump ? 0 : 2;
        interpQuat_t ma = Interp_QuatFromRot( ra ), mb = Interp_QuatFromRot( rb );
        float tu = Interp_TurnOf( ma, mb );

        interp_measure[k] = move > interp_measure[k] ? move : interp_measure[k];
        interp_measure[k + 1] = tu > interp_measure[k + 1] ? tu : interp_measure[k + 1];
    }
    if ( move > maxMove ) {
        memcpy( out, b, sizeof( float[4][4] ) );
        return BLEND_JUMP;
    }
    qa = Interp_QuatFromRot( ra );
    qb = Interp_QuatFromRot( rb );
    turn = Interp_TurnOf( qa, qb );
    if ( turn > maxTurn ) {
        if ( turnIsJump ) {
            memcpy( out, b, sizeof( float[4][4] ) );
            return BLEND_JUMP;
        }
        memcpy( r, rb, sizeof( r ) );
        result = BLEND_FASTTURN;
    } else {
        Interp_RotFromQuat( r, Interp_Slerp( qa, qb, t ) );
    }
    for ( i = 0; i < 3; i++ ) {
        float s = sa[i] + ( sb[i] - sa[i] ) * t;

        for ( j = 0; j < 3; j++ ) {
            out[i][j] = r[i][j] * s;
        }
        out[i][3] = 0.0f;
        out[3][i] = ta[i] + ( tb[i] - ta[i] ) * t;
    }
    out[3][3] = 1.0f;
    return result;
}

/* ===== The in-between frame ===== */

void Interp_Shown( const void *fb ) {
    unsigned best = 0;
    int i;

    for ( i = 0; i < INTERP_RECS; i++ ) {
        const interpRec_t *r = &interp_recs[i];

        if ( r->task != 0 && r->fb == fb && r->task > best && r->task > interp_shownTask ) {
            best = r->task;
        }
    }
    if ( best != 0 ) {
        interp_shownTask = best;
    }
    interp_shownFb = fb;
}

static interpRec_t *Interp_Rec( unsigned task ) {
    interpRec_t *r = &interp_recs[task % INTERP_RECS];

    return task != 0 && r->task == task && r->valid ? r : NULL;
}

/* B's Mtx key in A */
static const interpMtx_t *Interp_Match( const interpRec_t *a, const interpRec_t *b, uintptr_t key ) {
    const interpMtx_t *m = Interp_FindMtx( a, key );

    if ( m == NULL && a->parity != b->parity ) {
        m = Interp_FindMtx( a, key + ( a->parity - b->parity ) * INTERP_MTX_SIZE );
    }
    return m;
}

/* A's transform of B's camera (view and projection keys), for its viewport */
static const interpXform_t *Interp_FindView( const interpRec_t *a, const interpRec_t *b, const interpXform_t *x ) {
    uintptr_t d = (uintptr_t)( (intptr_t)( a->parity - b->parity ) * INTERP_MTX_SIZE );
    int i;

    for ( i = 0; i < a->numXforms; i++ ) {
        const interpXform_t *y = &a->xforms[i];

        if ( ( y->proj == x->proj || y->proj == x->proj + d ) &&
             ( y->view == x->view || ( x->view != 0 && y->view == x->view + d ) ) ) {
            return y;
        }
    }
    return NULL;
}

typedef struct {
    int state;                              /* 0: not computed; 1: blended; 2: as recorded */
    float mvp[4][4];
    float vp[4];                            /* the viewport mapping: ax, bx, ay, by (interpXform_t's), blended */
    int zoom;                               /* vp differs from B's */
} interpBlend_t;

/* whether viewports a and b differ */
static int Interp_ViewMoved( const interpXform_t *a, const interpXform_t *b ) {
    return fabsf( a->ax - b->ax ) > 1e-5f || fabsf( a->bx - b->bx ) > 1e-5f || fabsf( a->ay - b->ay ) > 1e-5f ||
           fabsf( a->by - b->by ) > 1e-5f;
}

/* whether viewports a and b have one shape (the ratio of their scales), so that one zooms into the other */
static int Interp_ViewSameShape( const interpXform_t *a, const interpXform_t *b ) {
    float l = a->ax * b->ay, r = a->ay * b->ax;

    return a->ax > 0.0f && a->ay > 0.0f && b->ax > 0.0f && b->ay > 0.0f &&
           fabsf( l - r ) <= INTERP_VIEW_SHAPE * fabsf( r );
}

static interpBlend_t *interp_blends;

static int interp_capBlends;

/* transform i of b blended at t, or FALSE for B's vertices as they are */
static int Interp_BlendXform( const interpRec_t *a, const interpRec_t *b, int i, float t, int *changed ) {
    interpBlend_t *bl = &interp_blends[i];
    const interpXform_t *x = &b->xforms[i];
    const interpMtx_t *mvA, *mvB, *viewA = NULL, *viewB = NULL, *projA, *projB;
    const interpXform_t *va;
    float mv[4][4], view[4][4], proj[4][4];
    int camera = 1, r;

    if ( bl->state != 0 ) {
        return bl->state == 1;
    }
    bl->state = 2;
    bl->vp[0] = x->ax;
    bl->vp[1] = x->bx;
    bl->vp[2] = x->ay;
    bl->vp[3] = x->by;
    bl->zoom = 0;
    mvB = Interp_FindMtx( b, x->mv );
    projB = Interp_FindMtx( b, x->proj );
    if ( mvB == NULL || projB == NULL ) {
        return 0;
    }
    if ( x->view != 0 && ( viewB = Interp_FindMtx( b, x->view ) ) == NULL ) {
        return 0;
    }
    mvA = Interp_Match( a, b, x->mv );
    if ( mvA == NULL ) {
        /* an object that appears */
        return 0;
    }
    /* the camera: matched, with the same viewport or one of the same shape, and no cut */
    projA = Interp_Match( a, b, x->proj );
    if ( x->view != 0 ) {
        viewA = Interp_Match( a, b, x->view );
    }
    va = Interp_FindView( a, b, x );
    if ( projA == NULL || ( x->view != 0 && viewA == NULL ) || va == NULL ||
         ( Interp_ViewMoved( va, x ) && !Interp_ViewSameShape( va, x ) ) ) {
        interp_frameEvents |= 1 << EV_VIEW;
        camera = 0;
    }
    if ( camera ) {
        Interp_Lerp( proj, projA->m, projB->m, t );
        if ( viewB != NULL ) {
            float ia[4][4], ib[4][4], cam[4][4];

            if ( Interp_InvertAffine( ia, viewA->m ) && Interp_InvertAffine( ib, viewB->m ) ) {
                r = Interp_BlendRigid( cam, ia, ib, t, INTERP_CUT_DIST, INTERP_CUT_TURN, 1 );
                if ( r == BLEND_JUMP || !Interp_InvertAffine( view, cam ) ) {
                    interp_frameEvents |= 1 << EV_CUT;
                    camera = 0;
                }
            } else {
                Interp_Lerp( view, viewA->m, viewB->m, t );
            }
        }
    }
    if ( camera && Interp_ViewMoved( va, x ) ) {
        bl->vp[0] = va->ax + ( x->ax - va->ax ) * t;
        bl->vp[1] = va->bx + ( x->bx - va->bx ) * t;
        bl->vp[2] = va->ay + ( x->ay - va->ay ) * t;
        bl->vp[3] = va->by + ( x->by - va->by ) * t;
        bl->zoom = 1;
        interp_frameEvents |= 1 << EV_ZOOM;
    }
    if ( !camera ) {
        memcpy( proj, projB->m, sizeof( proj ) );
        if ( viewB != NULL ) {
            memcpy( view, viewB->m, sizeof( view ) );
        }
    }
    r = Interp_BlendRigid( mv, mvA->m, mvB->m, t, INTERP_TELEPORT, INTERP_MAX_TURN, 0 );
    interp_frameEvents |= r == BLEND_JUMP ? 1 << EV_TELEPORT : r == BLEND_FASTTURN ? 1 << EV_FASTTURN
                        : r == BLEND_SHEAR ? 1 << EV_SHEAR : 0;
    if ( !camera && r == BLEND_JUMP ) {
        return 0;
    }
    if ( viewB != NULL ) {
        Interp_Mul( mv, mv, view );
    }
    Interp_Mul( bl->mvp, mv, proj );
    bl->state = 1;
    *changed = 1;
    return 1;
}

/* the scissors of the views that zoom in this in-between frame: B's, and where they move to */
typedef struct {
    int from[4], to[4];
} interpZoom_t;

#define INTERP_ZOOMS        8

static interpZoom_t interp_zooms[INTERP_ZOOMS];

static int interp_numZooms;

static const interpZoom_t *Interp_FindZoom( const int sc[4] ) {
    int i;

    for ( i = 0; i < interp_numZooms; i++ ) {
        if ( memcmp( interp_zooms[i].from, sc, sizeof( interp_zooms[i].from ) ) == 0 ) {
            return &interp_zooms[i];
        }
    }
    return NULL;
}

/* the zooming view whose area (B's scissor) the screen rectangle verts covers exactly, or NULL */
static const interpZoom_t *Interp_ZoomRect( const rVertex_t *verts, int count ) {
    float bb[4] = { 1e9f, 1e9f, -1e9f, -1e9f };
    int i, k;

    for ( i = 0; i < count; i++ ) {
        float px = ( verts[i].pos[0] / verts[i].pos[3] + 1.0f ) * ( R_SCREEN_WIDTH / 2 );
        float py = ( 1.0f - verts[i].pos[1] / verts[i].pos[3] ) * ( R_SCREEN_HEIGHT / 2 );

        bb[0] = fminf( bb[0], px );
        bb[1] = fminf( bb[1], py );
        bb[2] = fmaxf( bb[2], px );
        bb[3] = fmaxf( bb[3], py );
    }
    for ( i = 0; i < interp_numZooms; i++ ) {
        for ( k = 0; k < 4 && fabsf( bb[k] - (float)interp_zooms[i].from[k] ) < 0.5f; k++ ) {
        }
        if ( k == 4 ) {
            return &interp_zooms[i];
        }
    }
    return NULL;
}

/* the scissor sc (screen pixels) of a view whose viewport is x's in B, moved to viewport vp (ax, bx, ay, by): each
   edge kept at its place in the view. An edge at or past the screen's (a wide screen's view, widened to its edge)
   stays */
static void Interp_ZoomScissor( int sc[4], const interpXform_t *x, const float vp[4] ) {
    int k;

    for ( k = 0; k < 4; k++ ) {
        int vertical = k & 1;
        float half = vertical ? R_SCREEN_HEIGHT / 2 : R_SCREEN_WIDTH / 2, n, u, e;

        if ( sc[k] <= 0 || sc[k] >= ( vertical ? R_SCREEN_HEIGHT : R_SCREEN_WIDTH ) ) {
            continue;
        }
        /* screen pixels to normalised device coordinates (y up), into the view's own, and back by vp */
        n = vertical ? 1.0f - sc[k] / half : sc[k] / half - 1.0f;
        u = vertical ? ( n - x->by ) / x->ay : ( n - x->bx ) / x->ax;
        n = vertical ? u * vp[2] + vp[3] : u * vp[0] + vp[1];
        e = vertical ? ( 1.0f - n ) * half : ( n + 1.0f ) * half;
        sc[k] = k < 2 ? (int)floorf( e ) : (int)ceilf( e );
    }
}

const void *Interp_DrawBetween( float t ) {
    interpRec_t *a = Interp_Rec( interp_shownTask ), *b = Interp_Rec( interp_shownTask + 1 );
    const void *id = &interp_target;
    int i, inTarget = 0, matched = 0;

    if ( a == NULL || b == NULL || b->fb == interp_shownFb ) {
        interp_stats.noNext++;
        return NULL;
    }
    if ( b->task == interp_no3dTask ) {
        /* asked again (frame_interpolation = display): still nothing to blend */
        return NULL;
    }
    interp_blends = Interp_Grow( interp_blends, &interp_capBlends, b->numXforms + 1, sizeof( interpBlend_t ) );
    memset( interp_blends, 0, (size_t)b->numXforms * sizeof( interpBlend_t ) );
    /* does any 3D transform blend at all? (2D screens: the frame shown stays) */
    interp_frameEvents = 0;
    for ( i = 0; i < b->numXforms; i++ ) {
        Interp_BlendXform( a, b, i, t, &matched );
    }
    if ( interp_measuring ) {
        hal_print( "hal_interp: task %u camera %.2f %.2f object %.2f %.2f\n", b->task, interp_measure[0],
                   interp_measure[1], interp_measure[2], interp_measure[3] );
        memset( interp_measure, 0, sizeof( interp_measure ) );
    }
    if ( !matched ) {
        interp_no3dTask = b->task;
        interp_stats.noMatch++;
        return NULL;
    }
    /* the zooming views' scissors, from their 3D draws */
    interp_numZooms = 0;
    for ( i = 0; i < b->numCmds && ( interp_frameEvents & 1 << EV_ZOOM ); i++ ) {
        const interpCmd_t *c = &b->cmds[i];
        const interpSource_t *s;
        int k;

        if ( c->op != CMD_DRAW || !c->hasSource || Interp_FindZoom( c->state.scissor ) != NULL ) {
            continue;
        }
        for ( k = 0, s = &b->src[c->first]; k < c->count; k++, s++ ) {
            if ( s->xform >= 0 && interp_blends[s->xform].state == 1 && interp_blends[s->xform].zoom ) {
                break;
            }
        }
        if ( k < c->count && interp_numZooms < INTERP_ZOOMS ) {
            interpZoom_t *z = &interp_zooms[interp_numZooms++];

            memcpy( z->from, c->state.scissor, sizeof( z->from ) );
            memcpy( z->to, c->state.scissor, sizeof( z->to ) );
            Interp_ZoomScissor( z->to, &b->xforms[s->xform], interp_blends[s->xform].vp );
        }
    }
    for ( i = 0; i < b->numCmds; i++ ) {
        const interpCmd_t *c = &b->cmds[i];

        switch ( c->op ) {
        case CMD_TARGET:
            inTarget = c->id == b->fb;
            if ( inTarget ) {
                R_SetTarget( id );
            }
            break;
        case CMD_CLEARDEPTH:
            if ( inTarget ) {
                R_ClearDepth();
            }
            break;
        case CMD_CLEARMARGINS:
            if ( inTarget ) {
                R_ClearMargins();
            }
            break;
        case CMD_DRAW: {
            const rVertex_t *v = b->verts + c->first;
            const interpZoom_t *zoom;
            const rState_t *state;
            rState_t st;
            int k;

            if ( !inTarget ) {
                break;
            }
            if ( ( zoom = Interp_FindZoom( c->state.scissor ) ) != NULL ) {
                /* a zooming view's draw (its 3D, and the 2D it shares the scissor with: its background) */
                st = c->state;
                memcpy( st.scissor, zoom->to, sizeof( st.scissor ) );
                state = &st;
            } else {
                state = &c->state;
            }
            if ( !c->hasSource ) {
                if ( zoom == NULL && c->state.rect && ( zoom = Interp_ZoomRect( v, c->count ) ) != NULL ) {
                    /* a rectangle over a zooming view's whole area (its backdrop): moved with the view */
                    interp_out = Interp_Grow( interp_out, &interp_capOut, c->count, sizeof( rVertex_t ) );
                    memcpy( interp_out, v, (size_t)c->count * sizeof( rVertex_t ) );
                    for ( k = 0; k < c->count; k++ ) {
                        rVertex_t *o = &interp_out[k];
                        float px = ( o->pos[0] / o->pos[3] + 1.0f ) * ( R_SCREEN_WIDTH / 2 );
                        float py = ( 1.0f - o->pos[1] / o->pos[3] ) * ( R_SCREEN_HEIGHT / 2 );

                        px = zoom->to[0] + ( px - zoom->from[0] ) * ( zoom->to[2] - zoom->to[0] ) /
                                               (float)( zoom->from[2] - zoom->from[0] );
                        py = zoom->to[1] + ( py - zoom->from[1] ) * ( zoom->to[3] - zoom->to[1] ) /
                                               (float)( zoom->from[3] - zoom->from[1] );
                        o->pos[0] = ( px / ( R_SCREEN_WIDTH / 2 ) - 1.0f ) * o->pos[3];
                        o->pos[1] = ( 1.0f - py / ( R_SCREEN_HEIGHT / 2 ) ) * o->pos[3];
                    }
                    v = interp_out;
                }
                R_DrawTriangles( state, v, c->count );
                break;
            }
            interp_out = Interp_Grow( interp_out, &interp_capOut, c->count, sizeof( rVertex_t ) );
            memcpy( interp_out, v, (size_t)c->count * sizeof( rVertex_t ) );
            for ( k = 0; k < c->count; k++ ) {
                const interpSource_t *s = &b->src[c->first + k];
                const interpBlend_t *bl;
                const float( *m )[4];
                rVertex_t *o = &interp_out[k];
                float cl[4];
                int j;

                if ( s->xform < 0 || interp_blends[s->xform].state != 1 ) {
                    continue;
                }
                bl = &interp_blends[s->xform];
                m = bl->mvp;
                for ( j = 0; j < 4; j++ ) {
                    cl[j] = s->obj[0] * m[0][j] + s->obj[1] * m[1][j] + s->obj[2] * m[2][j] + m[3][j];
                }
                o->pos[0] = cl[0] * bl->vp[0] + cl[3] * bl->vp[1];
                o->pos[1] = cl[1] * bl->vp[2] + cl[3] * bl->vp[3];
                o->pos[2] = cl[2];
                o->pos[3] = cl[3];
            }
            R_DrawTriangles( state, interp_out, c->count );
            break;
        }
        }
    }
    interp_stats.drawn++;
    for ( i = 0; i < EV_COUNT; i++ ) {
        interp_stats.events[i] += interp_frameEvents >> i & 1;
    }
    if ( interp_frameEvents != 0 ) {
        hal_log( "hal_interp: task %u:%s%s%s%s%s%s\n", b->task, interp_frameEvents & 1 << EV_CUT ? " camera cut" : "",
                 interp_frameEvents & 1 << EV_VIEW ? " view change" : "",
                 interp_frameEvents & 1 << EV_ZOOM ? " view zoom" : "",
                 interp_frameEvents & 1 << EV_TELEPORT ? " teleport" : "",
                 interp_frameEvents & 1 << EV_FASTTURN ? " fast turn" : "",
                 interp_frameEvents & 1 << EV_SHEAR ? " shear" : "" );
    }
    return id;
}

void Interp_Report( void ) {
    if ( !interp_on ) {
        return;
    }
    int i;

    hal_print( "hal_interp: %u in-between frames drawn; none drawn: %u without the next task, %u without 3D\n",
               interp_stats.drawn, interp_stats.noNext, interp_stats.noMatch );
    hal_print( "hal_interp: in-between frames with" );
    for ( i = 0; i < EV_COUNT; i++ ) {
        hal_print( "%s %u %s", i != 0 ? "," : "", interp_stats.events[i], interp_eventNames[i] );
    }
    hal_print( "\n" );
}
