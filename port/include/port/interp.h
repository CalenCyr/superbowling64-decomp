/*
interp.h -- frame interpolation (frame_interpolation = 1): what hal_gfx.c records of each graphics task, and the
in-between frames hal_interp.c draws from the last two (docs/porting.md, "Frame interpolation")

hal_gfx.c hands every renderer call of a task to the recorder as well (targets, clears, triangles), and for each
vertex of a 3D batch the transform it was loaded with (an Interp_Xform) and its object-space position. A transform
names its matrices by the address of the Mtx the game loaded (the modelview, the projection and the view the camera
multiplies into the projection); the recorder keeps each Mtx's value by address. An in-between frame replays the
newer task's calls into a target of its own, with the vertices of matched transforms placed by matrices blended
between the two tasks' values; everything else is drawn as the newer task drew it.
*/

#ifndef PORT_INTERP_H
#define PORT_INTERP_H

#include <stdint.h>

#include "port/renderer.h"

/* how a vertex of a transform reaches the screen: clip = obj * mv * view * proj, then
   x = clip.x * ax + clip.w * bx, y = clip.y * ay + clip.w * by (the viewport, a camera's corner, a wide view's
   shift), z and w as they are; with fog, shade alpha = clamp( z / w * fogMul + fogOffset ) / 255 */
typedef struct {
    uintptr_t mv, view, proj;       /* the Mtx addresses (view 0: none, the projection alone) */
    float ax, bx, ay, by;
    int fog;
    float fogMul, fogOffset;
} interpXform_t;

/* where a recorded vertex came from: its transform (-1: none, drawn as recorded) and its object-space position */
typedef struct {
    int xform;
    float obj[3];
} interpSource_t;

extern int interp_on;               /* frame_interpolation = 1: the recorder runs */

/* a task begins: parity is the list's index in sched_gfxFrames (the per-buffer Mtx arrays the game indexes by
   sched_bufferIndex sit one Mtx apart) */
void Interp_BeginTask( int parity );
void Interp_EndTask( void );
/* the value of the Mtx at address key, as the task loaded it */
void Interp_Matrix( uintptr_t key, const float m[4][4] );
/* the index of transform x in this task's table (the last one again when unchanged) */
int Interp_Xform( const interpXform_t *x );
/* the renderer's calls, as hal_gfx.c makes them; src: per vertex, or NULL for 2D */
void Interp_SetTarget( const void *id );
void Interp_ClearDepth( void );
void Interp_ClearMargins( void );
void Interp_Draw( const rState_t *state, const rVertex_t *verts, const interpSource_t *src, int count );

/* the VI shows framebuffer fb from now on (its newest task is the frame shown) */
void Interp_Shown( const void *fb );
/* draws the frame between the one shown and the next task, at t (0..1) of the way, into the in-between target;
   returns that target's id, or NULL when there is none to draw (no newer task, nothing in 3D matched) */
const void *Interp_DrawBetween( float t );
void Interp_Report( void );

#endif
