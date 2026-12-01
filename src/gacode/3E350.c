/* 3E350.c -- game overlay */

#include "common.h"
#include "libultra.h"
#include "libc.h"
#include "gacode/gacode.h"
#include "files.h"

/*
================
GA_NullCreate
================
*/
void GA_NullCreate( void ) {
}

/*
================
GA_NullUpdate
================
*/
void GA_NullUpdate( void ) {
}

/*
================
GA_SetupLanes

Sets up both lanes: their sprites, scene objects, camera and state; lane 1 is shifted by offset. With
twoTeams set (game_lastTeam), clears each lane's flag in its body objects; in distance mode (mode 3), shows
the lanes' markerObjs[2] objects.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_SetupLanes);
#else
void GA_SetupLanes( u8 twoTeams, f32 offset, u8 distanceMode ) {
    s32 i;
    s32 j;
    s32 base;
    s32 player;

    GA_SetupSprite( &ga_speedGauge[0], FILE_IMG_GA_SETUP_LANES_0, 0x10, 0x41 );
    GA_SetupSprite( &ga_speedGauge[1], FILE_IMG_GA_SETUP_LANES_1, 0x10, 0x41 );
    GA_SetupSprite( &ga_spinGauge[0], FILE_IMG_GA_SETUP_LANES_0, 0x50, 0x7D );
    GA_SetupSprite( &ga_spinGauge[1], FILE_IMG_GA_SETUP_LANES_1, 0x50, 0x7D );
    GA_SetupSprite( &ga_timingGauge[0], FILE_IMG_GA_SETUP_LANES_2, 0x10, 0x58 );
    GA_SetupSprite( &ga_timingGauge[1], FILE_IMG_GA_SETUP_LANES_3, 0x10, 0x58 );
    for ( i = 0; i < 2; i++ ) {
        base = i != 0 ? 120 : 100;
        ga_lanes[i].offsetX = i != 0 ? offset : 0.0f;
        ga_lanes[i].camera = obj_scene[i];
        ga_lanes[i].camera->frame = -1;
        for ( j = 0; j < NUM_BODIES; j++ ) {
            ga_lanes[i].bodyObjs[j] = obj_scene[base + j];
            if ( twoTeams ) {
                ga_lanes[i].bodyObjs[j]->flags &= i == 0 ? ~0x8000 : ~0x4000;
            }
        }
        ga_lanes[i].markerObjs[0] = obj_scene[base + j++];
        ga_lanes[i].markerObjs[1] = obj_scene[base + j++];
        ga_lanes[i].markerObjs[2] = obj_scene[base + j];
        if ( distanceMode ) {
            ga_lanes[i].markerObjs[2]->viewMask = i + 1;
            ga_initialMarkers[2].pos[1] = ga_stage->floorHeight;
        }
        ga_lanes[i].cameraRaise = 2700.0f;
        GA_RestorePalette( &ga_speedGauge[i] );
        GA_RestorePalette( &ga_spinGauge[i] );
        GA_RestorePalette( &ga_timingGauge[i] );
        ga_lanes[i].pinsDown = 0;
        ga_lanes[i].pinsHit = 0;
        ga_lanes[i].frameOver = 0;
        ga_lanes[i].soundHandle = 0;
        ga_lanes[i].timer = 0;
        ga_lanes[i].bounceSound = ga_stage->sounds[0];
        ga_laneAim[i].savedMarkerZ = -1096.0f;
        ga_laneAim[i].push = 0;
        ga_laneAim[i].step = 6;
        ga_laneAim[i].pushRumbled = 0;
    }
    ga_throwCount = 0;
    for ( player = 0; player < MAX_PLAYERS; player++ ) {
        ga_players[player].obj = obj_scene[140 + player];
    }
}
#endif

/*
================
GA_StopLanes

Stops the sound of lanes 0 to lastLane and parks their inputFunc handlers.
================
*/
void GA_StopLanes( u8 lastLane ) {
    s32 i;

    for ( i = 0; i <= lastLane; i++ ) {
        GA_StopLaneSound( &ga_lanes[i].soundHandle );
        ga_lanes[i].inputFunc = GA_InputParked;
    }
}

/*
================
GA_SetupPlayer

Sets up a player: its controller port (-1: played by the game), character and lane.
================
*/
void GA_SetupPlayer( s32 player, s32 port, u8 character, u8 lane ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->lane = &ga_lanes[lane];
    pl->laneIndex = lane;
    pl->port = port;
    memmove( pl->homeMtx, pl->obj->mtx, sizeof( pl->homeMtx ) );
    memmove( &pl->character, &ga_characters[character], sizeof( gaCharacter_t ) );
    pl->ballWeight = ga_characters[character].ballWeight;
    GA_StartTurn( player );
    GA_CameraRaise( player, pl->lane->camera );
}

/*
================
GA_RunPlayer

Runs a player's frame: the lane's turnFunc handler, then its input handler with the controller's buttons
(1: A or B, -1: the other button) and the stick (only its dominant axis), or the game's own input for a
player without a port; then places the lane's bodies and sets its camera. Returns the input handler's
result.
================
*/
#ifdef NON_MATCHING
// NON_MATCHING: register only: before the body loop retail loads pl->lane into a0 (this into v0); the
// loops' pointer order (spot set and stepped first) was found by A/B, and indexed &pl->lane->bodies[i] or a
// lane local miss the loop-invariant base; the permuter (target-only scoring, 1.3k iterations from 15) found nothing better.
// The lane load is a block-local pseudo, so local-alloc picks the first free register (v0); retail's a0 needs a
// hard-register preference this source lacks. Also no effect: &body[i]/&spot[i] on the two pointers, the
// increments in the call or after it, a do-while; a 23k-iteration permuter run stayed at 15.
// Also tried: the increments' order (i first, body first), the pointers set in the for's init, i as
// s16/u8/u32, body declared before spot; body assigned before spot folds the lane load into body's s1.
// Dumps (-dl): the lane load (one block-local pseudo, live from the load to the copy into body) has no hard-register
// suggestion and nothing else is live in v0/v1 there; retail's a0 needs a direct copy of it into a0 or a busy v0/v1.
// No effect: the first loop as an inline helper taking (body, spot, pl), (pl, spot, body) or (pl, lane); a 35-minute
// permuter run found nothing below 15.
// Restricted permuter search (perm macros only, 35 min): declaration order, i s32/s16/u32/u8, the stick's zeroing
// as two stores in either order or chained, the body loop's pointers set before or in the for, increments in each
// order or in the call: nothing at or below the base 15.
// Flags (scratch compiles, -O1, -O3, -fno-inline-functions, 18 -f/-fno- options and their pairs): none moves
// it below its 3 differing lines at the unit's flags.
// Trace (instrumented cc1): the loop-1 lane load (block-local) gets v0 from local-alloc; retail's is a global-alloc
// allocno and takes a0 by the copy preference body passes on. GCC_ALLOC_FORCE_GLOBAL=GA_RunPlayer:178 is
// exact. A lane local assigned for inputFunc and again after GA_PhysicsStep (dies twice: global) fixes loop 1 but
// moves the inputFunc load into a0 too (2 lines).
// Equivalence: 963 random cases (1037 skipped), no difference (tools/equiv.py).
// Trace-scored search (tools/gcc_instr/trace_search.py, 23 candidates): a lane local at turnFunc, inputFunc,
// loop 1 and cameraFunc in all 16 combinations, loop 1 indexed or walked through lane (7 forms): the loop-1 lane
// load stays local-alloc's (v0) unless lane is set at another site, which then takes a0 too; closest 2 lines.
// What makes a pseudo global (gcc 2.7.2 local-alloc.c local_alloc, flow.c): reg_basic_block < 0, i.e. it is
// referenced in two blocks, live at the end of a block (any CODE_LABEL or insn after a jump starts one), live
// at the function's start or live across a setjmp; or reg_n_deaths != 1 (REG_DEAD and REG_UNUSED notes, as
// combine and update_equiv_regs' optimize_reg_copy_2 leave them); or its class has one register. Calls don't
// count. Forcing loop 2's lane load global as well gives it a0 too, so retail's construct is loop 1's only.
// Retail's final code has no label, jump or second set between the load and the copy into body, so the source
// needs a block boundary there that disappears after flow, or a second death. Ruled out: separate pointers
// for each loop, loop 1 in its own block with block-scoped pointers, a while loop, a lane local reset before
// each loop (loop 1 exact, loop 2's load then a0: 3 lines), indexed &lane->bodies[i] with a lane local (50-65).
// Trace-scored again: a lane local with the pointers set inside loop 1 from &lane->spots[i]/&lane->bodies[i] (lane
// stays live in an s-register: 57-59), i <= 10 / 11 > i / &spots[0] spellings (3), every mix of indexed and stepped
// pointers with both init orders (3 at best). gcc 2.7.2 facts checked: flow starts a block at every CODE_LABEL,
// jump deletes unreferenced labels (user labels become notes), thread_jumps' redirect deletes orphaned ones, so a
// boundary must come from a jump removed after flow (combine or jump2); combine does adjust reg_n_deaths.
// Type widths (trace-scored): i and a separate loop-2 counter in every pair of s32/s16/u16/u8/u32 (s32/s32: 3;
// all others 4-45), port reused as the counter (3; for both loops 37), port s8/s16, input s8/s16, result s16
// (5-38), void * pointers, a (u8) index, an unsigned bound (4), &spots[0]/&bodies[0]: none makes the loop-1 load
// global. Its block (after the inputFunc join label) holds three local qtys, all v0; combine finds no pair with it
// (the load can't fold into the add or, with r178 still used, into the copy). Other death sources checked in the
// source: optimize_reg_copy_2 needs a copy back into the lane pseudo; flow's REG_UNUSED needs a dead set kept by a
// side effect; flow's unreachable-loop deletion (the only label left behind without a jump) needs a dead loop
// between the load and the copy, and that also breaks cse of the body load (5).
// No sibling: GA_PlaceBody has this one caller and no other code walks a lane's spots/bodies with two pointers.
// The game's own loop style, `for ( i = 0, spot = ..., body = ...; ...; i++, spot++, body++ )`, in every init
// and increment order: 9-57. -g/-ggdb/-gstabs: the load stays in v0 (and -g adds nops retail lacks).
// Declarations (trace-scored, the lane load stays local-alloc's v0 in all): GA_PlaceBody s32, static, array
// parameters (3; undeclared 52); GA_PhysicsStep s32, s8 port, K&R, static, undeclared (3); GA_CpuInput s8/s16
// (10), u8 (4); K&R turnFunc/inputFunc/cameraFunc, s32 stick parameters, s32 turnFunc (3); game_leaveState s8/s32
// (4), cont_pressed s16 (17), cont_stick u8 (26), unsized arrays (3); the lane's bodies or spots in a nested
// struct or union, a struct tag (3); GA_RunPlayer K&R, unprototyped, static (3); an inline GA_Lane( pl )
// accessor (3), lane access through ga_players[player] (10-107).
s32 GA_RunPlayer( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    s32 port;
    s32 input;
    s16 stick[2];
    s32 result;
    gaSpot_t *spot;
    gaBody_t *body;
    s32 i;

    pl->lane->turnFunc( player );
    port = pl->port;
    input = 0;
    stick[1] = 0;
    stick[0] = 0;
    if ( game_leaveState == 0 ) {
        if ( port >= 0 ) {
            stick[1] = cont_stickY[port];
            stick[0] = cont_stickX[port];
            if ( ( stick[1] < 0 ? -stick[1] : stick[1] ) * 2 <= ( stick[0] < 0 ? -stick[0] : stick[0] ) ) {
                stick[1] = 0;
            } else if ( ( stick[0] < 0 ? -stick[0] : stick[0] ) * 2 <= ( stick[1] < 0 ? -stick[1] : stick[1] ) ) {
                stick[0] = 0;
            }
            if ( cont_pressed[port] & 0x4000 ) {
                input = -1;
            } else {
                input = ( cont_pressed[port] & 0xA000 ) != 0;
            }
        } else {
            input = GA_CpuInput( pl, player );
        }
    }
    result = pl->lane->inputFunc( player, input, stick[0], stick[1] );
    GA_PhysicsStep( player, port );
    spot = pl->lane->spots;
    body = pl->lane->bodies;
    for ( i = 0; i < NUM_BODIES; spot++, body++, i++ ) {
        GA_PlaceBody( body, spot, pl->lane->bodyObjs[i], pl->lane->offsetX );
    }
    spot = pl->lane->markerSpots;
    body = pl->lane->markers;
    for ( i = 0; i < 3; spot++, body++, i++ ) {
        GA_PlaceBody( body, spot, pl->lane->markerObjs[i], pl->lane->offsetX );
    }
    pl->lane->cameraFunc( player, pl->lane->camera );
    GA_PublishBall( pl );
    return result;
}
#else
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_RunPlayer);
#endif

/* An angle in degrees brought back within -180..180. */
#define GA_WRAP_DEGREES( a ) ( ( a ) < -180.0f ? ( a ) + 360.0f : ( a ) >= 180.0f ? ( a ) - 360.0f : ( a ) )

/*
================
GA_PhysicsStep

The per-frame physics step of the player's lane: turns each standing body by its spin (keeping its angles
within -180..180) and moves its spot by its velocity, then lets GA_KeepOnFloor collide each one, playing
the sounds and rumbling the port for the ball's hits, and finally GA_CollideLane and
GA_SettleBodies.
================
*/
void GA_PhysicsStep( s32 player, s32 port ) {
    gaPlayer_t *pl = &ga_players[player];
    gaLane_t *lane = pl->lane;
    gaMotion_t *motion = lane->motion;
    gaSpot_t *spots = lane->spots;
    gaSpot_t *second;
    s32 hit;
    s32 i;
    s32 j; /* body i's second sphere: spots[j] runs on into secondSpots (as in GA_CollideLane) */

    second = lane->secondSpots;
    for ( i = 0; i < NUM_BODIES; i++, second++ ) {
        if ( lane->bodies[i].standState == 0 ) {
            continue;
        }
        if ( lane->bodies[i].kind == 1 ) {
            lane->bodies[i].rot[1] += motion[i].spin[1];
        }
        lane->bodies[i].rot[1] = GA_WRAP_DEGREES( lane->bodies[i].rot[1] );
        lane->bodies[i].rot[2] += motion[i].spin[2];
        lane->bodies[i].rot[2] = GA_WRAP_DEGREES( lane->bodies[i].rot[2] );
        lane->bodies[i].rot[0] += motion[i].spin[0];
        lane->bodies[i].rot[0] = GA_WRAP_DEGREES( lane->bodies[i].rot[0] );
        spots[i].pos[0] += motion[i].vel[0];
        spots[i].pos[1] += motion[i].vel[1];
        spots[i].pos[2] += motion[i].vel[2];
        if ( second->radius == 0.0f ) {
            continue;
        }
        GA_TransformPoint( second->pos, ga_spotOffset, lane->bodies[i].rot, spots[i].pos );
    }
    for ( i = 0, j = NUM_BODIES; i < NUM_BODIES; i++, j++ ) {
        if ( lane->bodies[i].standState == 0 ) {
            continue;
        }
        hit = GA_KeepOnFloor( &motion[i], &spots[i], &spots[j], 180.0f, ga_stage->floorHeight );
        if ( lane->bodies[i].kind != 0 ) {
            continue;
        }
        if ( hit && spots[i].pos[2] > -1050.0 ) {
            if ( spots[i].pos[1] <= -190.0f ) {
                GA_PlayLaneSound( pl->laneIndex, 0x48 );
            } else {
                GA_PlayLaneSound( pl->laneIndex, pl->lane->bounceSound );
            }
            if ( port >= 0 ) {
                if ( pl->lane->bounceSound == ga_stage->sounds[1] ) {
                    cont_rumble[port] = 6;
                } else {
                    cont_rumble[port] = 4;
                }
                cont_rumbleFrames[port] = 10;
            }
        }
        if ( ( ( motion[i].flags >> 2 ) & 1 ) || ( ( motion[i].flags >> 6 ) & 1 ) ) {
            GA_PlayLaneSound( pl->laneIndex, spots[i].pos[1] <= -190.0f ? 0x4C : 0x2F );
            if ( port >= 0 && ( ( motion[i].flags >> 6 ) & 1 ) ) {
                cont_rumble[port] = 5;
                cont_rumbleFrames[port] = 10;
            }
        }
    }
    if ( GA_CollideLane( player, lane->bodies, motion, spots, pl->laneIndex ) && port >= 0 ) {
        cont_rumble[port] = 5;
        cont_rumbleFrames[port] = 15;
    }
    GA_SettleBodies( lane->bodies, motion, spots );
}

/*
================
GA_PlaceBody

Places a body at its spot, offset by offset along x, and sets its object's floorHeight from the spot's height.
================
*/
void GA_PlaceBody( gaBody_t *body, gaSpot_t *spot, sceneObject_t *obj, f32 offset ) {
    f32 height;

    if ( obj->viewMask == 0 ) {
        return;
    }
    body->pos[0] = spot->pos[0] + offset;
    body->pos[1] = spot->pos[1];
    body->pos[2] = spot->pos[2];
    GA_BodyMatrix( obj->mtx, body->pos, body->rot, body->scale );
    if ( spot->pos[2] <= -1186.0f ) {
        obj->floorHeight = -1.0f;
        return;
    }
    switch ( body->kind ) {
    case 0:
        height = 11.25f;
        break;
    case 1:
        height = 6.25f;
        break;
    case 2:
        height = 0.0f;
        break;
    }
    obj->floorHeight = spot->pos[1] - height;
}

/*
================
GA_PublishBall

Publishes the ball of the player's lane to main: its position, and in game_ballState its state (0: no ball,
1 or 2 (the lane in GA_InputGutter): motion[0].flags bit 1 set, 3: below -190).
================
*/
void GA_PublishBall( gaPlayer_t *pl ) {
    gaLane_t *lane = pl->lane;
    gaSpot_t *spot = &lane->spots[0];
    u8 state;

    game_ballPos[pl->laneIndex][0] = lane->bodies[0].pos[0];
    game_ballPos[pl->laneIndex][1] = lane->bodies[0].pos[1];
    game_ballPos[pl->laneIndex][2] = lane->bodies[0].pos[2];
    if ( lane->bodies[0].standState == 0 ) {
        game_ballState[pl->laneIndex] = 0;
        return;
    }
    if ( ( lane->motion[0].flags >> 1 ) & 1 ) {
        if ( pl->lane->inputFunc == GA_InputGutter ) {
            state = 2;
        } else {
            state = 1;
        }
    } else {
        state = 0;
    }
    if ( spot->pos[1] <= -190.0f ) {
        state = 3;
    }
    game_ballState[pl->laneIndex] = state;
}

/*
================
GA_HoldBall

While the ball of the player's lane is held, places it in the player's hand: at the character's offset
from the joint it names, and sets the ball's spot from there (relative to the lane's offsetX).
================
*/
void GA_HoldBall( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    gaCharacterData_t *data;
    f32 mf[4][4];
    u8 joint;

    if ( pl->lane->bodies[0].standState != 0 ) {
        return;
    }
    data = pl->character.data;
    joint = data->ballJoint < 0 ? -data->ballJoint : data->ballJoint;
    guTranslateF( mf, data->ballOffset[0], data->ballOffset[1], data->ballOffset[2] );
    guMtxCatF( mf, pl->obj->joints[joint].mtx, pl->lane->bodyObjs[0]->mtx );
    guMtxXFMF( pl->lane->bodyObjs[0]->mtx, 0.0f, 0.0f, 0.0f, &pl->lane->spots[0].pos[0], &pl->lane->spots[0].pos[1],
               &pl->lane->spots[0].pos[2] );
    pl->lane->spots[0].pos[0] -= pl->lane->offsetX;
    Obj_MakeMatrix( pl->lane->bodyObjs[0] );
}

/*
================
GA_RunPanelFunc

Runs the panelFunc handler of the player's lane.
================
*/
void GA_RunPanelFunc( s32 player ) {
#ifdef TARGET_NATIVE
    /* the panels are the HUD of their lane's view: lane 0's the left one, lane 1's the right (hal_gfx.c) */
    hal_gfx_hud_view( &game_gfx, ga_players[player].laneIndex != 0 ? 1 : -1 );
#endif
    ga_players[player].lane->panelFunc( player );
#ifdef TARGET_NATIVE
    hal_gfx_hud_view( &game_gfx, 0 );
#endif
}

/*
================
GA_FreezePlayerObject
================
*/
void GA_FreezePlayerObject( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    sceneObject_t *obj = pl->obj;

    if ( obj->viewMask != 0 && obj->frame != 0 ) {
        obj->frame--;
    }
    GA_StopLaneSound( &pl->lane->soundHandle );
}

/*
================
GA_ResetViews

Sets the camera's unk_24 to -1, clears the players' ballView and hides scene objects 120 to 133 and 141.
================
*/
void GA_ResetViews( void ) {
    gaPlayer_t *pl;
    s32 player;
    s32 i;

    ( (sceneCamera_t *)obj_scene[1] )->frame = -1;
    for ( player = MAX_PLAYERS - 1; player >= 0; player-- ) {
        pl = &ga_players[player];
        pl->ballView = 0;
    }
    for ( i = 0; i < 14; i++ ) {
        ( (sceneObject_t *)obj_scene[120 + i] )->viewMask = 0;
    }
    ( (sceneObject_t *)obj_scene[141] )->viewMask = 0;
}

/*
================
GA_UpdateLaneCamera

Moves main's camera on from the view the player's lane shows: each cameraFunc handler hands over to the next
camera.
================
*/
void GA_UpdateLaneCamera( s32 player ) {
    void (*view)( s32 player, sceneCamera_t *camera ) = ga_players[player].lane->cameraFunc;
    sceneCamera_t *camera = obj_scene[1];

    if ( view == GA_CameraStepView ) {
        GA_CameraFollowBall( player, camera );
        ga_laneCameraStarted = 0;
    } else if ( view == GA_CameraPinDeck ) {
        if ( ga_laneCameraStarted == 0 ) {
            GA_CameraLane( player, camera );
            ga_laneCameraStarted = 1;
        } else {
            GA_CameraNone( player, camera );
        }
    } else if ( view == GA_CameraTakeBall || view == GA_CameraReaction ) {
        GA_CameraThrow( player, camera );
    } else if ( view == GA_CameraNone ) {
        GA_CameraNone( player, camera );
    } else {
        GA_CameraSpin( player, camera );
    }
}

/*
================
GA_ScoreStandard

A game mode. The player scores for their team when the sub-mode's argument is 1 (players 2 and 3 for player
1). After a GA_TurnFirstBall turn (unless game_throw is 2), records GA_IsSplit's result in the
frame's flags and counts a split in game_splits. When the throw ends the frame, counts the run game_strikeRun on
after a GA_TurnFirstBall turn (returns 2), else ends it (returns 1); otherwise plays the throw's sound
and ends the run, returning 3 when the lane's callout was 3 or the run had reached 3, else 0.
================
*/
s32 GA_ScoreStandard( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    s32 split = 0;
    s32 scorer;
    s32 frame;
    s32 result;

    if ( ( game_mode >> 6 ) == 1 ) {
        scorer = player >= 2;
    } else {
        scorer = player;
    }
    frame = game_frame[scorer];
    if ( pl->lane->turnFunc == GA_TurnFirstBall && game_throw[scorer] != 2 ) {
        split = GA_IsSplit( pl->lane );
        if ( split != 0 ) {
            game_splits[scorer]++;
        }
        game_frameFlags[scorer][frame] = split | ( game_frameFlags[scorer][frame] & 0xF0 );
        if ( frame == 9 && split != 0 ) {
            game_frameFlags[scorer][frame] |= 0x10 << game_throw[scorer];
        }
    }
    GA_ScoreThrow( scorer, pl->lane->pinsHit );
    if ( pl->lane->pinsDown == 10 ) {
        if ( pl->lane->turnFunc == GA_TurnFirstBall ) {
            GA_PlayLaneSound( pl->laneIndex, ga_runSounds[game_strikeRun[scorer]] );
            pl->lane->callout = game_strikeRun[scorer] + 6;
            game_strikeRun[scorer]++;
            game_strikes[scorer]++;
            if ( game_strikeRun[scorer] >= 3 ) {
                GA_PlayLaneSound( pl->laneIndex, 0x36 );
            } else {
                GA_PlayLaneSound( pl->laneIndex, 0x37 );
            }
            result = 2;
        } else {
            if ( frame != 9 ? game_frameFlags[scorer][frame] != 0
                            : ( game_frameFlags[scorer][9] & 1 )
                              && ( ( game_frameFlags[scorer][9] & 0x10 ) || ( game_frameFlags[scorer][9] & 0x20 ) ) ) {
                GA_PlayLaneSound( pl->laneIndex, 0x7E );
            } else {
                GA_PlayLaneSound( pl->laneIndex, 0x5A );
            }
            pl->lane->callout = game_frameFlags[scorer][frame] ? 5 : 1;
            game_strikeRun[scorer] = 0;
            game_spares[scorer]++;
            GA_PlayLaneSound( pl->laneIndex, 0x38 );
            result = 1;
        }
        pl->lane->frameOver = 1;
    } else {
        result = 0;
        if ( pl->lane->callout == 3 ) {
            if ( pl->lane->turnFunc == GA_TurnResetBall ) {
                pl->lane->callout = 4;
            }
            GA_PlayLaneSound( pl->laneIndex, 0x62 );
            result = 3;
        } else if ( game_strikeRun[scorer] >= 3 ) {
            if ( split != 0 ) {
                GA_PlayLaneSound( pl->laneIndex, 0x7C );
                pl->lane->callout = 2;
            } else {
                GA_PlayLaneSound( pl->laneIndex, 0x63 );
            }
            result = 3;
        } else if ( pl->lane->pinsHit == 0 ) {
            GA_PlayLaneSound( pl->laneIndex, 0x62 );
            pl->lane->callout = 4;
        } else if ( split != 0 ) {
            GA_PlayLaneSound( pl->laneIndex, 0x7C );
            pl->lane->callout = 2;
        }
        pl->lane->frameOver = pl->lane->turnFunc == GA_TurnResetBall;
        game_strikeRun[scorer] = 0;
    }
    return result;
}

/*
================
GA_ScoreResult

Result of a game mode for a frame's score, given as 2 + the score against par: 1 for par, 2 for one under, else
3. Retail has no out-of-line copy; GA_ScorePar expands it (the result reaches the caller's variable
through a copy, which a plain ternary there does not give).
================
*/
static inline s32 GA_ScoreResult( s32 score ) {
    return score == 2 ? 1 : score == 1 ? 2 : 3;
}

/*
================
GA_ScorePar

A game mode: when GA_CountParThrow ends the player's frame, plays the sound for its score against par,
sets the lane's callout from the score and returns 1 for par, 2 for one under and 3 otherwise; else 0.
================
*/
s32 GA_ScorePar( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    s32 result;

    if ( ( pl->lane->frameOver = GA_CountParThrow( player, pl->lane->pinsDown == 10 ) ) != 0 ) {
        GA_PlayLaneSound( pl->laneIndex, ga_runSounds[PAR_SOUNDS + game_frameScores[player][game_frame[player] - 1]] );
        pl->lane->callout = game_frameScores[player][game_frame[player] - 1] + 0x1A;
        result = GA_ScoreResult( pl->lane->callout - 0x18 );
    } else {
        pl->lane->callout = 0;
        result = 0;
    }
    return result;
}

/*
================
GA_ScoreSetupGame

A game mode: when GA_EndFrame ends the player's frame, plays the sounds and sets the lane's callout
when the game is over (returns 2) or not (returns 1); else sets callout by game_throw and returns 0.
================
*/
s32 GA_ScoreSetupGame( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( ( pl->lane->frameOver = GA_EndFrame( player, pl->lane->pinsDown == 10 ) ) != 0 ) {
        if ( game_frame[player] == 10 ) {
            GA_PlayLaneSound( pl->laneIndex, 0x77 );
            pl->lane->callout = 0x14;
            GA_PlayLaneSound( pl->laneIndex, 0x36 );
            return 2;
        }
        GA_PlayLaneSound( pl->laneIndex, 0x7D );
        pl->lane->callout = 0x12;
        GA_PlayLaneSound( pl->laneIndex, 0x37 );
        return 1;
    }
    if ( game_throw[player] == 0 ) {
        GA_PlayLaneSound( pl->laneIndex, 0x6E );
        pl->lane->callout = player + 0x15;
    } else {
        GA_PlayLaneSound( pl->laneIndex, 0x6D );
        pl->lane->callout = 0x13;
    }
    return 0;
}

/*
================
GA_ScorePinEditor

A game mode.
================
*/
s32 GA_ScorePinEditor( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->lane->callout = 0;
    pl->lane->frameOver = 1;
    return 0;
}

/*
================
GA_ScoreBattle

A game mode. When the throw ends the frame (pinsDown is 10): after a GA_TurnFirstBall turn plays the sound
for the player's run game_strikeRun, adds to the other player's ga_laneAim push and counts the run on;
otherwise scores by game_throw and game_frameFlags and ends the run. Else scores the throw by GA_IsSplit.
Returns 0.
================
*/
s32 GA_ScoreBattle( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    s32 other = player == 0;
    u8 run;
    u8 result;

    if ( ( pl->lane->frameOver = pl->lane->pinsDown == 10 ) ) {
        if ( pl->lane->turnFunc == GA_TurnFirstBall ) {
            run = game_strikeRun[player];
            if ( run > 10 ) {
                run = 10;
            }
            GA_PlayLaneSound( pl->laneIndex, ga_runSounds[run] );
            pl->lane->callout = run < 10 ? run + 6 : 0;
            ga_laneAim[other].push += 25 + game_strikeRun[player] * 10;
            if ( game_strikeRun[player] < 255 ) {
                game_strikeRun[player]++;
            }
        } else {
            if ( game_throw[player] == 1 ) {
                GA_PlayLaneSound( pl->laneIndex, game_frameFlags[player][0] ? 0x7E : 0x5A );
                pl->lane->callout = game_frameFlags[player][0] ? 5 : 1;
                ga_laneAim[other].push += game_frameFlags[player][0] ? 30 : 0;
                ga_laneAim[player].push -= 15;
            } else {
                ga_laneAim[other].push += game_frameFlags[player][0] ? 10 : 0;
            }
            ga_laneAim[player].push -= 10;
            game_strikeRun[player] = 0;
        }
        game_throw[player] = 0;
    } else {
        result = GA_IsSplit( pl->lane );
        game_frameFlags[player][0] = result;
        if ( pl->lane->callout == 3 ) {
            GA_PlayLaneSound( pl->laneIndex, 0x62 );
            ga_laneAim[player].push += 30;
        } else if ( pl->lane->pinsHit == 0 ) {
            GA_PlayLaneSound( pl->laneIndex, 0x62 );
            pl->lane->callout = 4;
            ga_laneAim[player].push += 20;
        } else if ( result != 0 ) {
            GA_PlayLaneSound( pl->laneIndex, 0x7C );
            pl->lane->callout = 2;
        }
        game_throw[player]++;
    }
    ga_laneAim[player].pushRumbled = 0;
    return 0;
}

/*
================
GA_EndTurn

Ends a player's turn: picks the lane's next turnFunc handler and returns 1 when the game goes on, 0 when it
does not, or -1 instead of 0 when the sub-mode's argument is 1 (in which players 2 and 3 play for player 1, the
others for player 0).
================
*/
s32 GA_EndTurn( s32 player ) {
    gaLane_t *lane = ga_players[player].lane;
    s32 result;
    s32 frame;

    if ( ( game_mode >> 6 ) == 1 ) {
        player = player < 2 ? 0 : 1;
    }
    frame = game_frame[player];
    if ( game_playerDone[player] != 0 ) {
        lane->turnFunc = GA_StartTurn;
        game_pinFrame[player]++;
        lane->frameOver = 0;
        return 1;
    }
    result = 0;
    if ( lane->frameOver != 0 ) {
        lane->turnFunc = GA_StartTurn;
        game_pinFrame[player]++;
        if ( frame != 9 ) {
            result = 1;
        } else if ( game_firstRolls[player][9] != -1 && game_secondRolls[player][9] != -1 ) {
            result = 1;
        }
    } else {
        lane->turnFunc = GA_TurnResetLane;
    }
    if ( result == 0 && ( game_mode >> 6 ) == 1 ) {
        result = -1;
    }
    lane->frameOver = 0;
    return result;
}

/*
================
GA_EndThrowFrame
================
*/
s32 GA_EndThrowFrame( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( pl->lane->frameOver != 0 ) {
        pl->lane->turnFunc = GA_StartTurn;
        return 1;
    }
    pl->lane->turnFunc = GA_TurnResetLane;
    pl->lane->frameOver = 0;
    return 0;
}

/*
================
GA_EndThrowNextTurn
================
*/
s32 GA_EndThrowNextTurn( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->lane->turnFunc = GA_StartTurn;
    pl->lane->frameOver = 0;
    return 1;
}

/*
================
GA_ParkLane
================
*/
void GA_ParkLane( s32 player, u8 restart ) {
    gaLane_t *lane = ga_players[player].lane;
    s32 i;

    for ( i = 1; i <= NUM_PINS; i++ ) {
        lane->bodyObjs[i]->viewMask = 0;
    }
    lane->turnFunc = GA_TurnResetBall;
    lane->panelFunc = GA_DrawParkedPrompt;
    lane->cameraFunc = GA_FreeCamera;
    if ( restart ) {
        lane->inputFunc = GA_InputParkedRestart;
    } else {
        lane->inputFunc = GA_InputParked;
    }
}

/*
================
GA_IsParkedRestart
================
*/
s32 GA_IsParkedRestart( s32 player ) {
    return ga_players[player].lane->inputFunc == GA_InputParkedRestart;
}

/*
================
GA_StopViewHandlers

When the players of every lane are done (inputFunc parked), stops their panelFunc and cameraFunc handlers too.
================
*/
s32 GA_StopViewHandlers( u8 twoLanes ) {
    if ( twoLanes ) {
        if ( ga_lanes[0].inputFunc != GA_InputParked ) {
            return 0;
        }
        if ( ga_lanes[1].inputFunc != GA_InputParked ) {
            return 0;
        }
        ga_lanes[1].panelFunc = GA_PanelNone;
        ga_lanes[0].panelFunc = GA_PanelNone;
        ga_lanes[1].cameraFunc = GA_CameraNone;
        ga_lanes[0].cameraFunc = GA_CameraNone;
        return 1;
    }
    if ( ga_lanes[0].inputFunc != GA_InputParked ) {
        return 0;
    }
    ga_lanes[0].panelFunc = GA_PanelNone;
    ga_lanes[0].cameraFunc = GA_CameraNone;
    return 1;
}

/*
================
GA_StopPanelHandlers

When the players of every lane are done, or wait in GA_InputParkedRestart (whose lanes then restart at
GA_StartTurn), stops their panelFunc handlers; returns 1 then.
================
*/
s32 GA_StopPanelHandlers( u8 twoLanes ) {
    if ( twoLanes ) {
        if ( ga_lanes[0].inputFunc == GA_InputParked && ga_lanes[1].inputFunc == ga_lanes[0].inputFunc ) {
            ga_lanes[1].panelFunc = GA_PanelNone;
            ga_lanes[0].panelFunc = GA_PanelNone;
            return 1;
        }
        if ( ga_lanes[0].inputFunc == GA_InputParkedRestart && ga_lanes[1].inputFunc == ga_lanes[0].inputFunc ) {
            ga_lanes[1].turnFunc = GA_StartTurn;
            ga_lanes[0].turnFunc = GA_StartTurn;
            ga_lanes[1].panelFunc = GA_PanelNone;
            ga_lanes[0].panelFunc = GA_PanelNone;
            return 1;
        }
    } else {
        if ( ga_lanes[0].inputFunc == GA_InputParked ) {
            ga_lanes[0].panelFunc = GA_PanelNone;
            return 1;
        }
        if ( ga_lanes[0].inputFunc == GA_InputParkedRestart ) {
            ga_lanes[0].turnFunc = GA_StartTurn;
            ga_lanes[0].panelFunc = GA_PanelNone;
            return 1;
        }
    }
    return 0;
}

/*
================
GA_EndDuelGame

Ends a game of a duel: records both scores, sets both lanes to the result handlers with each player's win (3)
or loss (4) animation, and plays SE 0x7A for the winner, or sound 0x63 on a tie. Returns the winning lane, or
-1 on a tie.
================
*/
s32 GA_EndDuelGame( void ) {
    s32 winner;
    s32 i;

    if ( game_totals[0] > game_totals[1] ) {
        winner = 0;
    } else {
        winner = game_totals[0] < game_totals[1] ? 1 : -1;
    }
    for ( i = 0; i < 2; i++ ) {
        gaPlayer_t *pl;
        s16 *files;
        s32 rival;

        game_duelScores[i][game_gamesWon[0] + game_gamesWon[1]] = game_totals[i];
        pl = &ga_players[i];
        files = pl->character.data->fileIndices;
        pl->lane->inputFunc = GA_InputGameOver;
        pl->lane->panelFunc = GA_DrawLeadPanel;
        pl->lane->cameraFunc = GA_CameraReaction;
        rival = i != 1;
        pl->lane->reaction = game_totals[i] > game_totals[rival] ? 3 : 4;
        pl->obj->frame = 0;
        pl->obj->anim = Cache_GetFile( files[pl->lane->reaction + 2], FILE_TYPE2 );
    }
    if ( winner >= 0 ) {
        GA_PlayLaneSound( winner, 0x7A );
    } else {
        Sound_PlaySe( 0x63, 0 );
    }
    return winner;
}

/*
================
GA_EndGameOverTurns

Once both lanes wait in GA_InputGameOver, ends the turn of players 0 and 1: with skip set, parks
their lanes' input; else first runs GA_ClearScores and sets the lanes' view handlers.
================
*/
void GA_EndGameOverTurns( s32 skip ) {
    gaPlayer_t *pl;
    s32 i;

    if ( ga_lanes[0].inputFunc != GA_InputGameOver || ga_lanes[1].inputFunc != ga_lanes[0].inputFunc ) {
        return;
    }
    ga_throwCount = 0;
    if ( !skip ) {
        GA_ClearScores();
    }
    for ( i = 0; i < 2; i++ ) {
        pl = &ga_players[i];
        if ( skip ) {
            pl->lane->inputFunc = GA_InputParked;
        } else {
            pl->lane->cameraRaise = 2700.0f;
            pl->lane->cameraFunc = GA_CameraNone;
            pl->lane->turnFunc = GA_StartTurn;
        }
        pl->lane->panelFunc = GA_PanelNone;
    }
}

/*
================
GA_StartTurn

Sets up the pins of the player's lane for the game mode and frame, then starts the turn: with
ga_throwCount at 0 through the lane's opening handlers, else through GA_SetTurnHandlers.
================
*/
void GA_StartTurn( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    u8 pins[NUM_PINS];
    // R36: unused in the original: retail's frame reserves 0x20 bytes no instruction touches
    u8 setupPins[NUM_PINS], parPins[NUM_PINS];
    u16 mask;

    if ( ga_gameMode == GA_ScorePinEditor ) {
        mask = ga_editorPins;
    } else if ( ga_gameMode == GA_ScoreSetupGame ) {
        mask = ga_setupPinSets[game_setup.frameSetups[game_frame[player]]].pins;
    } else if ( ga_gameMode == GA_ScorePar ) {
        mask = ga_parPinSets[game_setup.frameSetups[game_frame[player]]].pins;
    } else {
        mask = 0x3FF;
    }
    GA_UnpackPinMask( pins, mask );
    GA_ResetLane( player, pins );
    pl->lane->turnFunc = GA_TurnFirstBall;
    if ( ga_throwCount == 0 ) {
        pl->lane->inputFunc = GA_InputWaitCamera;
        pl->lane->panelFunc = GA_PanelNone;
        pl->lane->cameraFunc = GA_CameraRaise;
    } else {
        GA_SetTurnHandlers( pl );
    }
}

/*
================
GA_TurnFirstBall

A turnFunc handler that does nothing.
================
*/
void GA_TurnFirstBall( s32 player ) {
}

/*
================
GA_TurnResetLane

A turnFunc handler: passes which pins stand to GA_ResetLane, then idles.
================
*/
void GA_TurnResetLane( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    u8 pins[NUM_PINS];
    gaBody_t *body = &pl->lane->bodies[1];
    s32 i;

    for ( i = 0; i < NUM_PINS; i++ ) {
        pins[i] = body->standState;
        body++;
    }
    GA_ResetLane( player, pins );
    pl->lane->turnFunc = GA_TurnResetBall;
}

/*
================
GA_TurnResetBall

A turnFunc handler that does nothing.
================
*/
void GA_TurnResetBall( s32 player ) {
}

/*
================
GA_ResetLane

Resets a player's lane for a new turn: puts the player's object back, resets the character's aim, copies the
lane's initial bodies and spots with the given pins standing, and starts the turn's handlers.
================
*/
void GA_ResetLane( s32 player, u8 *pins ) {
    gaPlayer_t *pl = &ga_players[player];
    gaLane_t *lane = pl->lane;
    gaBody_t *body;
    gaSpot_t *spot;
    gaSpot_t *spot2;
    s32 i;

    memmove( pl->obj->mtx, pl->homeMtx, sizeof( pl->homeMtx ) );
    pl->character.hook = ga_stage->hook;
    pl->character.timingAngle = 1.5707964f;
    pl->character.spin = pl->character.aim[0] = pl->character.stance[0] = 0.0f;
    pl->character.speed = pl->character.minSpeed;
    memmove( lane->bodies, ga_initBodies, sizeof( lane->bodies ) );
    memmove( lane->motion, ga_initMotion, sizeof( ga_initMotion ) );
    spot = lane->spots;
    memmove( spot, ga_initSpots, sizeof( ga_initSpots ) );
    body = lane->bodies;
    spot2 = lane->secondSpots;
    for ( i = 0; i < NUM_BODIES; i++, spot2++ ) {
        if ( i != 0 ) {
            body[i].standState = pins[i - 1];
            body[i].pos[1] += ga_stage->floorHeight;
        }
        spot[i].pos[0] = body[i].pos[0];
        spot[i].pos[1] = body[i].pos[1];
        spot[i].pos[2] = body[i].pos[2];
        spot2->contacts = 0;
        spot[i].contacts = 0;
    }
    body = lane->markers;
    spot = lane->markerSpots;
    for ( i = 0; i < 3; i++ ) {
        if ( i == 2 && ga_throwCount ) {
            ga_laneAim[pl->laneIndex].savedMarkerZ = body[2].pos[2];
        }
        memmove( &body[i], &ga_initialMarkers[i], sizeof( gaBody_t ) );
        if ( i == 2 && ga_throwCount ) {
            body[2].pos[2] = ga_laneAim[pl->laneIndex].savedMarkerZ;
        }
        spot[i].pos[0] = body[i].pos[0];
        spot[i].pos[1] = body[i].pos[1];
        spot[i].pos[2] = body[i].pos[2];
    }
    lane->bodyObjs[0]->viewMask = 0;
    lane->panelFunc = GA_PanelWeight;
    lane->cameraFunc = GA_CameraBehindAim;
    lane->callout = 0;
    lane->inputFunc = GA_InputBeginTurn;
    if ( pl->port >= 0 ) {
        cont_rumble[pl->port] = 8;
        cont_rumbleFrames[pl->port] = 0;
    }
}

/*
================
GA_SetTurnHandlers

Sets the handlers of a player's turn for the game mode.
================
*/
void GA_SetTurnHandlers( gaPlayer_t *pl ) {
    if ( ga_gameMode == GA_ScoreSetupGame || ga_gameMode == GA_ScorePar ) {
        pl->lane->inputFunc = GA_InputWaitStart;
        pl->lane->panelFunc = GA_DrawModePanel;
    } else if ( ga_gameMode == GA_ScorePinEditor ) {
        pl->lane->inputFunc = GA_InputIdle;
        pl->lane->panelFunc = GA_DrawModePanel;
    } else {
        pl->lane->inputFunc = GA_InputBeginTurn;
        pl->lane->panelFunc = GA_PanelWeight;
    }
    pl->lane->cameraFunc = GA_CameraBehindAim;
}

/*
================
GA_ShowStandingPins
================
*/
void GA_ShowStandingPins( gaLane_t *lane ) {
    s32 i;

    lane->bodies[0].standState = 0;
    for ( i = 1; i <= NUM_PINS; i++ ) {
        lane->bodyObjs[i]->viewMask = ( lane->bodies[i].standState == 1 ) ? 3 : 0;
    }
}

/*
================
GA_HidePins

Hides the pins.
================
*/
void GA_HidePins( gaLane_t *lane ) {
    s32 i;

    for ( i = 1; i <= NUM_PINS; i++ ) {
        lane->bodyObjs[i]->viewMask = 0;
    }
}

/*
================
GA_SoundThrowResult

Sounds the result of a throw from the stage's list: 0x49 for a ball in the gutter, else by how far the
lane's motion[0].vel[2] got, the second list when strong is set; keeps the sound in the lane's soundHandle.

Declared inline: nothing calls this copy; GA_RollBall and GA_RollBallSpin expand it.
================
*/
inline void GA_SoundThrowResult( s32 player, gaPlayer_t *pl, u8 strong ) {
    s32 id;

    if ( pl->lane->spots[0].pos[1] <= -190.0f ) {
        id = 0x49;
    } else if ( pl->lane->motion[0].vel[2] >= -13.0f ) {
        id = strong ? ga_stage->sounds[5] : ga_stage->sounds[2];
    } else if ( pl->lane->motion[0].vel[2] <= -16.0f ) {
        id = strong ? ga_stage->sounds[7] : ga_stage->sounds[4];
    } else {
        id = strong ? ga_stage->sounds[6] : ga_stage->sounds[3];
    }
    pl->lane->soundHandle = GA_PlayLaneSound( pl->laneIndex, id );
}

/*
================
GA_CheckGutter
Declared inline: nothing calls this copy; GA_RollBall and GA_RollBallSpin expand it.
================
*/
inline s32 GA_CheckGutter( gaPlayer_t *pl ) {
    gaLane_t *lane = pl->lane;
    f32 height = lane->spots[0].pos[1] - lane->spots[0].radius;

    if ( lane->spots[0].pos[2] > -1186.0f
         && height < ga_stage->floorHeight
         && ( lane->motion[0].flags & 1 ) ) {
        GA_StopLaneSound( &lane->soundHandle );
        GA_PlayLaneSound( pl->laneIndex, 0x2F );
        pl->lane->bodies[0].rot[2] = pl->lane->motion[0].spin[2] = 0.0f;
        pl->lane->callout = 3;
        pl->lane->inputFunc = GA_InputGutter;
        return 1;
    }
    return 0;
}

/*
================
GA_CheckBallStopped
Declared inline: nothing calls this copy; GA_RollBall and GA_RollBallSpin expand it.
================
*/
inline s32 GA_CheckBallStopped( gaPlayer_t *pl ) {
    if ( pl->lane->motion[0].vel[2] >= 0.0f ) {
        GA_StopLaneSound( &pl->lane->soundHandle );
        pl->lane->inputFunc = GA_InputCountPins;
        return 1;
    }
    return 0;
}

/*
================
GA_StepClamped

Moves *value by delta / 50, within -50 to 50.
================
*/
void GA_StepClamped( s32 player, f32 *value, s16 delta ) {
    *value += delta / 50.0f;
    if ( *value < -50.0f ) {
        *value = -50.0f;
    } else if ( 50.0f < *value ) {
        *value = 50.0f;
    }
}

/*
================
GA_SteerCharacter

Moves the character's speed by the stick's y and spin against its x, each kept in its range.

Declared inline: nothing calls this copy, and GA_InputSetThrow and GA_InputApproach repeat its body.
================
*/
inline void GA_SteerCharacter( gaPlayer_t *pl, s16 stickX, s16 stickY ) {
    if ( stickX == 0 && stickY == 0 ) {
        return;
    }
    pl->character.speed += stickY / 200.0f;
    pl->character.speed = pl->character.speed < pl->character.minSpeed ? pl->character.minSpeed
                         : ( pl->character.speed > pl->character.maxSpeed ? pl->character.maxSpeed : pl->character.speed );
    pl->character.spin -= stickX / 120.0f;
    if ( pl->character.reverseSpin != 0 ) {
        pl->character.spin = pl->character.spin < -pl->character.maxSpin ? -pl->character.maxSpin
                             : ( pl->character.spin > 0.0 ? 0.0f : pl->character.spin );
    } else {
        pl->character.spin = pl->character.spin < 0.0 ? 0.0f
                             : ( pl->character.spin > pl->character.maxSpin ? pl->character.maxSpin : pl->character.spin );
    }
}

/*
================
GA_RollBall

Rolls the ball of a player's throw, unless GA_CheckGutter or GA_CheckBallStopped ends it: while the
lane's motion[0].flags bit 1 is set, adds the character's hook to its motion[0].vel[0] and starts the roll's sound;
else stops it.
================
*/
void GA_RollBall( s32 player, gaPlayer_t *pl ) {
    if ( GA_CheckGutter( pl ) ) {
        return;
    }
    if ( GA_CheckBallStopped( pl ) ) {
        return;
    }
    if ( ( pl->lane->motion[0].flags >> 1 ) & 1 ) {
        pl->lane->motion[0].vel[0] += pl->character.hook;
        if ( pl->lane->soundHandle == 0 ) {
            GA_SoundThrowResult( player, pl, 0 );
        }
    } else {
        GA_StopLaneSound( &pl->lane->soundHandle );
    }
    pl->lane->motion[0].spin[0] = 2.0f;
    pl->lane->motion[0].spin[2] = pl->lane->motion[0].spin[1] * 2.0f;
}

/*
================
GA_RollBallSpin

As GA_RollBall, scaling the character's hook by the stage's slide, and turns the lane's
motion[0].vel into the ball's spin.
================
*/
void GA_RollBallSpin( s32 player, gaPlayer_t *pl ) {
    if ( GA_CheckGutter( pl ) ) {
        return;
    }
    if ( GA_CheckBallStopped( pl ) ) {
        return;
    }
    if ( ( pl->lane->motion[0].flags >> 1 ) & 1 ) {
        pl->lane->motion[0].vel[0] += pl->character.hook * ga_stage->slide;
        if ( pl->lane->soundHandle == 0 ) {
            GA_SoundThrowResult( player, pl, 0 );
        }
    } else {
        GA_StopLaneSound( &pl->lane->soundHandle );
    }
    pl->lane->motion[0].spin[0] = pl->lane->motion[0].vel[2] * 1.5;
    GA_SetBallHeading( pl->lane->motion[0].vel, &pl->lane->bodies[0] );
}

/*
================
GA_StepAim

Steps the lane's aim to step once x passes its mark (730 - 60 per step): from the step below it the lane just
takes it; from the step above it also plays the step's SE and rumbles the port. Returns 1 when the lane is at
step.

Declared inline: nothing calls this copy, and GA_MoveAimMarker repeats its body.
================
*/
inline s32 GA_StepAim( s32 lane, s8 port, f32 x, u8 step ) {
    s16 seIds[5] = { 0x69, 0x68, 0x67, 0x66, 0x65 };

    if ( 730 - step * 60 < x ) {
        if ( ga_laneAim[lane].step == step ) {
            return 1;
        } else if ( ga_laneAim[lane].step == step - 1 ) {
            ga_laneAim[lane].step = step;
            return 1;
        } else if ( ga_laneAim[lane].step == step + 1 ) {
            GA_PlayLaneSound( lane, seIds[step - 1] );
            if ( port >= 0 ) {
                cont_rumble[port] = 8 - step;
                cont_rumbleFrames[port] = 10;
            }
            ga_laneAim[lane].step = step;
            return 1;
        }
    }
    return 0;
}

/*
================
GA_MoveAimMarker

Moves the lane's aim marker (markerSpots[2]) while its object is shown: ga_laneAim push (kept within
999 either way) pushes it on 5 per frame and counts down (rumbling the port on the first push), a negative
one pulls it back 5; else it creeps on 1. Past 730 every player is done and both lanes hand over to the
GA_CameraNone view (returns 1); otherwise steps the aim by GA_StepAim, step 6 once below
every mark. Returns 0.
================
*/
s32 GA_MoveAimMarker( s32 player, gaPlayer_t *pl ) {
    f32 move;
    s32 i;

    if ( pl->lane->markerObjs[2]->viewMask != 0 ) {
        ga_laneAim[player].push = ga_laneAim[player].push < -999 ? -999
                                         : ga_laneAim[player].push > 999  ? 999
                                                                                   : ga_laneAim[player].push;
        if ( ga_laneAim[player].push > 0 ) {
            GA_PlayLaneSound( pl->laneIndex, 0x4E );
            if ( ga_laneAim[player].pushRumbled == 0 ) {
                ga_laneAim[player].pushRumbled = 1;
                if ( pl->port >= 0 ) {
                    cont_rumble[pl->port] = 3;
                    cont_rumbleFrames[pl->port] = ga_laneAim[player].push;
                }
            }
            ga_laneAim[player].push--;
            move = 5.0f;
        } else if ( ga_laneAim[player].push < 0 ) {
            GA_PlayLaneSound( pl->laneIndex, 0x4F );
            move = -5.0f;
            ga_laneAim[player].pushRumbled = 0;
            ga_laneAim[player].push++;
        } else {
            move = 1.0f;
            ga_laneAim[player].pushRumbled = 0;
        }
        if ( ( pl->lane->markerSpots[2].pos[2] += move ) < -1096.0f ) {
            pl->lane->markerSpots[2].pos[2] = -1096.0f;
        }
        pl->lane->markerSpots[2].pos[1] = GA_FloorHeight( pl->lane->markerSpots[2].pos[0], pl->lane->markerSpots[2].pos[2], 0 );
        if ( pl->lane->markerSpots[2].pos[2] >= 730.0f ) {
            pl->lane->markerSpots[2].pos[2] = 730.0f;
            for ( i = 0; i != 2; i++ ) {
                game_playerDone[i] = 1;
                if ( i != player ) {
                    game_totals[i] = 1;
                } else {
                    GA_PlayLaneSound( player, 0x6A );
                    if ( pl->port >= 0 ) {
                        cont_rumble[pl->port] = 7;
                        cont_rumbleFrames[pl->port] = 20;
                    }
                }
                GA_StopLaneSound( &ga_lanes[i].soundHandle );
                ga_lanes[i].frameOver = 1;
                ga_lanes[i].callout = 0x20;
                ga_lanes[i].timer = 0;
                ga_lanes[i].bodies[0].standState = 0;
                ga_lanes[i].bodyObjs[0]->viewMask = ga_lanes[i].markerObjs[0]->viewMask =
                    ga_lanes[i].markerObjs[1]->viewMask = 0;
                ga_lanes[i].cameraFunc = GA_CameraNone;
                ga_lanes[i].panelFunc = GA_DrawLaneShade;
                ga_lanes[i].inputFunc = GA_InputNextTurn;
            }
            return 1;
        }
        if ( !GA_StepAim( player, pl->port, pl->lane->markerSpots[2].pos[2], 1 )
             && !GA_StepAim( player, pl->port, pl->lane->markerSpots[2].pos[2], 2 )
             && !GA_StepAim( player, pl->port, pl->lane->markerSpots[2].pos[2], 3 )
             && !GA_StepAim( player, pl->port, pl->lane->markerSpots[2].pos[2], 4 )
             && !GA_StepAim( player, pl->port, pl->lane->markerSpots[2].pos[2], 5 ) ) {
            ga_laneAim[player].step = 6;
        }
    }
    return 0;
}

/*
================
GA_InputWaitCamera

Lane input handler: hides the player and, once the lane's cameraRaise camera offset is down to 0, plays SE 100
(for player 0) and picks the lane's next handlers by the game mode.
================
*/
s32 GA_InputWaitCamera( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->obj->viewMask = 0;
    if ( pl->lane->cameraRaise > 0.0f ) {
        return 0;
    }
    if ( player == 0 ) {
        Sound_PlaySe( 100, 0 );
    }
    if ( ga_gameMode == GA_ScoreSetupGame || ga_gameMode == GA_ScorePar ) {
        pl->lane->inputFunc = GA_InputWaitStart;
        pl->lane->panelFunc = GA_DrawModePanel;
    } else if ( ga_gameMode == GA_ScorePinEditor ) {
        pl->lane->inputFunc = GA_InputIdle;
        pl->lane->panelFunc = GA_DrawModePanel;
    } else {
        pl->lane->inputFunc = GA_InputBeginTurn;
        pl->lane->panelFunc = GA_PanelWeight;
    }
    pl->lane->cameraFunc = GA_CameraBehindAim;
    return 0;
}

/*
================
GA_InputWaitStart

Lane input handler: on button 1 of a human player, or after 30 frames for the game's own player, sounds
effect 1 and moves the lane on to GA_InputBeginTurn.
================
*/
s32 GA_InputWaitStart( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];
    s8 port;

    pl->obj->viewMask = 0;
    pl->lane->timer++;
    port = pl->port;
    if ( ( port >= 0 && input == 1 ) || ( port < 0 && pl->lane->timer >= 30 ) ) {
        pl->lane->timer = 0;
        GA_PlayLaneSound( pl->laneIndex, 1 );
        pl->lane->inputFunc = GA_InputBeginTurn;
        pl->lane->panelFunc = GA_PanelWeight;
    }
    return 0;
}

/*
================
GA_InputIdle

Lane input handler of the pin-editor mode's turn: only hides the player.
================
*/
s32 GA_InputIdle( s32 player, s32 input, s16 stickX, s16 stickY ) {
    ga_players[player].obj->viewMask = 0;
    return 0;
}

/*
================
GA_InputBeginTurn

Lane input handler: shows the standing pins (unk_4A 3) and hides the rest and the player, loads the
character's file 1 for it, shows objects markerObjs (2 on lane 1, else 1) and moves on to
GA_InputAim.
================
*/
s32 GA_InputBeginTurn( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];
    s16 *files = pl->character.data->fileIndices;
    gaLane_t *lane = pl->lane;
    s32 i;

    lane->bodies[0].standState = 0;
    for ( i = 1; i < NUM_BODIES; i++ ) {
        lane->bodyObjs[i]->viewMask = lane->bodies[i].standState == 1 ? 3 : 0;
    }
    pl->obj->viewMask = 0;
    pl->obj->frame = 0;
    pl->obj->anim = Cache_GetFile( files[1], FILE_TYPE2 );
    pl->lane->markerObjs[0]->viewMask = pl->lane->markerObjs[1]->viewMask = ga_players[player].laneIndex != 0 ? 2 : 1;
    pl->lane->inputFunc = GA_InputAim;
    return 0;
}


/*
================
GA_InputAim

Lane input handler: unless GA_MoveAimMarker handles the frame, turns the lane's markers[0] and on 1 goes
on to GA_InputStance; else the stick moves the character's aim (within 50) and the lane's
markerSpots[0] with it.
================
*/
s32 GA_InputAim( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( GA_MoveAimMarker( player, pl ) ) {
        return 0;
    }
    pl->obj->frame = pl->character.data->timingEndFrame;
    pl->lane->markers[0].rot[1] += 8.0;
    pl->lane->markers[1].rot[1] = 0.0f;
    if ( input == 1 ) {
        GA_PlayLaneSound( pl->laneIndex, 0xB );
        pl->lane->cameraFunc = GA_CameraBehindStance;
        pl->lane->inputFunc = GA_InputStance;
        return 0;
    }
    pl->character.aim[0] += stickX / 50.0f;
    if ( pl->character.aim[0] < -50.0f ) {
        pl->character.aim[0] = -50.0f;
    } else if ( pl->character.aim[0] > 50.0f ) {
        pl->character.aim[0] = 50.0f;
    }
    pl->lane->markerSpots[0].pos[0] = pl->character.aim[0];
    return 0;
}

/*
================
GA_InputStance

Lane input handler: unless GA_MoveAimMarker handles the frame, turns the lane's markers[1]; 1 moves the
player's object across to the character's stance, sets its direction from stance and aim and goes on to
GA_InputTakeBall, -1 goes back to GA_InputAim; else the stick moves the character's stance[0]
(within 50) and the lane's markerSpots[1] with it.
================
*/
s32 GA_InputStance( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];
    f32 mf[4][4];

    if ( GA_MoveAimMarker( player, pl ) ) {
        return 0;
    }
    pl->obj->frame = pl->character.data->timingEndFrame;
    pl->lane->markers[0].rot[1] = 0.0f;
    pl->lane->markers[1].rot[1] += 8.0;
    if ( input == 1 ) {
        GA_PlayLaneSound( pl->laneIndex, 0xB );
        pl->obj->frame = 0;
        pl->lane->markerObjs[0]->viewMask = pl->lane->markerObjs[1]->viewMask = 0;
        guTranslateF( mf, pl->character.stance[0] - pl->lane->spots[0].pos[0], 0.0f, 0.0f );
        guMtxCatF( pl->obj->mtx, mf, pl->obj->mtx );
        GA_VecDirection( pl->character.direction, pl->character.stance, pl->character.aim );
        pl->lane->inputFunc = GA_InputTakeBall;
        return 0;
    }
    if ( input == -1 ) {
        GA_PlayLaneSound( pl->laneIndex, 0xC );
        pl->lane->cameraFunc = GA_CameraBehindAim;
        pl->lane->inputFunc = GA_InputAim;
        return 0;
    }
    pl->character.stance[0] += stickX / 50.0f;
    if ( pl->character.stance[0] < -50.0f ) {
        pl->character.stance[0] = -50.0f;
    } else if ( pl->character.stance[0] > 50.0f ) {
        pl->character.stance[0] = 50.0f;
    }
    pl->lane->markerSpots[1].pos[0] = pl->character.stance[0];
    return 0;
}

/*
================
GA_InputTakeBall

inputFunc handler: shows the player and the ball and picks the lane's next handlers by whether its markerObjs[2]
object is shown.
================
*/
s32 GA_InputTakeBall( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->obj->frame = 0;
    GA_LoadLanePalettes( pl->laneIndex, 0, pl->ballWeight );
    pl->lane->motion[0].mass = ga_ballMasses[pl->ballWeight];
    pl->lane->bodyObjs[0]->viewMask = pl->obj->viewMask = pl->laneIndex != 0 ? 2 : 1;
    if ( pl->port >= 0 ) {
        cont_rumble[pl->port] = 8;
        cont_rumbleFrames[pl->port] = 0;
    }
    pl->lane->cameraFunc = GA_CameraTakeBall;
    if ( pl->lane->markerObjs[2]->viewMask != 0 ) {
        pl->lane->panelFunc = GA_PanelFade;
        pl->lane->inputFunc = GA_InputApproach;
    } else {
        pl->lane->panelFunc = GA_PanelFrame;
        pl->lane->inputFunc = GA_InputSetThrow;
    }
    return 0;
}

/*
================
GA_InputSetThrow

Lane input handler: 1 goes on to GA_InputApproach; -1 backs out (hides the player and the ball, restores
the player's placement and goes back to GA_InputStance); else the stick moves the character's speed and
spin.
================
*/
s32 GA_InputSetThrow( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->obj->frame = 0;
    if ( input == 1 ) {
        GA_PlayLaneSound( pl->laneIndex, 0xB );
        pl->lane->panelFunc = GA_PanelFade;
        pl->lane->inputFunc = GA_InputApproach;
        return 0;
    }
    if ( input == -1 ) {
        GA_PlayLaneSound( pl->laneIndex, 0xC );
        pl->obj->frame = pl->character.data->timingEndFrame;
        pl->lane->bodyObjs[0]->viewMask = pl->obj->viewMask = 0;
        pl->lane->markerObjs[0]->viewMask = pl->lane->markerObjs[1]->viewMask = pl->laneIndex != 0 ? 2 : 1;
        memmove( pl->obj->mtx, pl->homeMtx, sizeof( pl->homeMtx ) );
        pl->lane->panelFunc = GA_PanelWeight;
        pl->lane->cameraFunc = GA_CameraBehindStance;
        pl->lane->inputFunc = GA_InputStance;
        return 0;
    }
    GA_SteerCharacter( pl, stickX, stickY );
    return 0;
}

/*
================
GA_InputApproach

Lane input handler: the stick moves the character's speed and spin until the player object's unk_48 passes
the character's timingStartFrame, then goes on to GA_InputSwing.
================
*/
s32 GA_InputApproach( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( pl->obj->frame > pl->character.data->timingStartFrame ) {
        pl->lane->panelFunc = GA_PanelTiming;
        pl->lane->inputFunc = GA_InputSwing;
        return 0;
    }
    GA_SteerCharacter( pl, stickX, stickY );
    return 0;
}

/*
================
GA_InputSwing

Lane input handler: commits the throw (keeps the player object's unk_48 in releaseFrame and goes on to
GA_InputRelease) once the sine of the character's timingAngle is down to -0.3, on B at the last frame when
ga_earlyCommit allows it, or on input 1 while the sine is at most 0.5.
================
*/
s32 GA_InputSwing( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( sinf( pl->character.timingAngle ) <= -0.3 ||
         ( ga_earlyCommit && pl->port >= 0 && ( cont_held[pl->port] & B_BUTTON ) &&
           pl->obj->frame == pl->character.data->timingEndFrame ) ||
         ( sinf( pl->character.timingAngle ) <= 0.5 && input == 1 ) ) {
        pl->releaseFrame = pl->obj->frame;
        pl->lane->inputFunc = GA_InputRelease;
        pl->lane->panelFunc = GA_PanelRelease;
        return 0;
    }
    return 0;
}

/*
================
GA_InputRelease

Lane input handler at the release: sets the ball's standState, aims from the ball's spot towards the character's
aim (into direction), sets the ball's velocity from speed (turned by the sine and cosine of timingAngle, the sideways
part curved by its square), its spin from spin, scales hook by the spin, picks the stage's sounds[1] or
sounds[0] by how far timingAngle turns the throw, and hands over to GA_InputRoll.
================
*/
s32 GA_InputRelease( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];
    vec3_t from;
    s32 side;
    f32 bend;
    f32 dir;

    GA_LoadLanePalettes( pl->laneIndex, 1, pl->ballWeight );
    if ( pl->obj->frame == pl->character.data->releaseFrame ) {
        pl->obj->frame--;
    }
    pl->lane->bodies[0].standState = 1;
    from[0] = pl->lane->spots[0].pos[0];
    from[1] = pl->character.stance[1];
    from[2] = pl->character.stance[2];
    GA_VecDirection( pl->character.direction, from, pl->character.aim );
    pl->lane->motion[0].vel[1] = pl->character.speed * pl->character.direction[2];
    pl->lane->motion[0].vel[2] = pl->character.speed * pl->character.direction[2];
    pl->lane->motion[0].vel[0] = pl->character.speed * pl->character.direction[0];
    side = pl->character.data->ballJoint < 0 ? -1 : 1;
    pl->lane->motion[0].vel[1] *= sinf( pl->character.timingAngle ) * side;
    pl->lane->motion[0].vel[2] *= cosf( pl->character.timingAngle );
    side = pl->character.reverseSpin ? -1 : 1;
    bend = sinf( pl->character.timingAngle ) * 10.0f;
    dir = bend < 0.0f ? -1.0f : 1.0f;
    pl->lane->motion[0].vel[0] += pl->character.speed / 2.0f * ( dir * bend * bend / 100.0f ) * side;
    pl->lane->motion[0].spin[1] = pl->character.spin;
    pl->character.hook = pl->character.hook * ( -pl->lane->motion[0].spin[1] / 15.0 );
    if ( FABS( sinf( pl->character.timingAngle ) ) >= 0.15 ) {
        pl->lane->bounceSound = ga_stage->sounds[1];
    } else {
        pl->lane->bounceSound = ga_stage->sounds[0];
    }
    pl->lane->inputFunc = GA_InputRoll;
    return 0;
}

/*
================
GA_InputRoll

Lane input handler while the ball rolls: halves the character's hook when the ball's motion flag bit 6 is set,
hands the view to the ball at the character's releaseFrame frame, rolls the ball (GA_RollBallSpin while bit 1
is set and the ball is short of the stage's hookStartZ, else GA_RollBall), switches the camera at -1050,
lets Z steer it by the stick when ga_steerBall is set, and at -1186 stops the roll's sound and hands
over to GA_InputCountPins.
================
*/
s32 GA_InputRoll( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( ( pl->lane->motion[0].flags >> 6 ) & 1 ) {
        pl->character.hook /= 2.0f;
    }
    if ( pl->obj->frame == pl->character.data->releaseFrame ) {
        pl->obj->frame--;
        pl->lane->bodyObjs[0]->viewMask = 3;
        pl->obj->viewMask = 0;
        pl->lane->panelFunc = GA_PanelNone;
        pl->lane->cameraFunc = GA_CameraStepView;
    }
    if ( ( ( pl->lane->motion[0].flags >> 1 ) & 1 ) && pl->lane->spots[0].pos[2] < ga_stage->hookStartZ ) {
        pl->lane->bodies[0].rot[2] = pl->lane->motion[0].spin[2] = 0.0f;
        GA_RollBallSpin( player, pl );
    } else {
        GA_RollBall( player, pl );
    }
    if ( pl->lane->spots[0].pos[2] <= -1050.0 ) {
        pl->lane->cameraFunc = GA_CameraPinDeck;
    }
    if ( ga_steerBall && pl->port >= 0 && ( cont_held[pl->port] & Z_TRIG ) ) {
        pl->lane->motion[0].vel[0] += stickX / 1800.0f;
    }
    if ( pl->lane->spots[0].pos[2] <= -1186.0f ) {
        GA_StopLaneSound( &pl->lane->soundHandle );
        pl->lane->inputFunc = GA_InputCountPins;
    }
    return 0;
}

/*
================
GA_InputCountPins

Lane input handler after the roll: waits 45 frames, then (outside modes 2 and sub-mode 2) raises the stage's
slide by 0.05, hides the ball, counts the pins knocked down this throw (standState 2: marked in the frame's
first pin mask after a GA_TurnFirstBall turn, else in the second) into pinsHit and the pins down into
pinsDown, and asks the game mode for the result: nonzero shows the player again, hides the fallen pins, picks
the character's reaction (1 to 3) and hands over to GA_InputReaction, else to GA_InputNextTurn.
================
*/
s32 GA_InputCountPins( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];
    s16 *files = pl->character.data->fileIndices;
    s32 scorer;
    s32 result;
    s32 reaction;
    s32 i;

    pl->obj->frame = 0;
    if ( ++pl->lane->timer != 45 ) {
        return 0;
    }
    pl->lane->timer = 0;
    if ( ( game_mode & 0xF ) != 2 && ( ( game_mode >> 4 ) & 3 ) != 2 ) {
        ga_stage->slide += 0.05;
    }
    pl->lane->bodies[0].standState = 0;
    pl->lane->bodyObjs[0]->viewMask = 0;
    if ( ( game_mode >> 6 ) == 1 ) {
        scorer = player >= 2;
    } else {
        scorer = player;
    }
    pl->lane->pinsHit = pl->lane->pinsDown = 0;
    for ( i = 1; i < NUM_BODIES; i++ ) {
        if ( pl->lane->bodies[i].standState == 2 ) {
            pl->lane->bodies[i].standState = 0;
            pl->lane->pinsHit++;
            if ( pl->lane->turnFunc == GA_TurnFirstBall ) {
                game_firstBallPins[scorer][game_pinFrame[scorer]] |= 1 << ( 10 - i );
            } else {
                game_secondBallPins[scorer][game_pinFrame[scorer]] |= 1 << ( 10 - i );
            }
        }
        if ( pl->lane->bodies[i].standState == 0 ) {
            pl->lane->pinsDown++;
        }
    }
    if ( pl->lane->callout == 3 && pl->lane->pinsHit != 0 ) {
        pl->lane->callout = 0;
    }
    result = ga_gameMode( player );
    if ( result != 0 ) {
        pl->obj->viewMask = pl->laneIndex ? 2 : 1;
        for ( i = 1; i < NUM_BODIES; i++ ) {
            if ( pl->lane->bodies[i].standState == 0 ) {
                pl->lane->bodyObjs[i]->viewMask = 0;
            }
        }
        if ( result > 0 ) {
            if ( result < 4 ) {
                reaction = result;
            } else {
                reaction = 3;
            }
        } else {
            reaction = 1;
        }
        pl->lane->reaction = reaction - 1;
        pl->obj->frame = 0;
        pl->obj->anim = Cache_GetFile( files[pl->lane->reaction + 2], 2 );
        pl->lane->inputFunc = GA_InputReaction;
    } else {
        pl->lane->inputFunc = GA_InputNextTurn;
    }
    if ( pl->lane->callout != 0 ) {
        pl->lane->panelFunc = GA_DrawCallout;
    }
    return 0;
}

/*
================
GA_InputReaction

Lane input handler: plays the character's reaction animation to its end (or A/Z after 30 frames).
================
*/
s32 GA_InputReaction( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->lane->cameraFunc = GA_CameraReaction;
    pl->lane->timer++;
    if ( pl->obj->frame == pl->character.data->reactionFrames[pl->lane->reaction] - 1
         || ( pl->lane->timer >= 30 && ( cont_pressed[pl->laneIndex] & ( A_BUTTON | Z_TRIG ) ) ) ) {
        pl->lane->timer = 0;
        pl->lane->cameraFunc = GA_CameraNone;
        ga_throwCount++;
        pl->lane->inputFunc = GA_InputEndThrow;
    }
    return 0;
}

/*
================
GA_InputEndThrow

Lane input handler: hides the player and ends the throw by the game mode's ga_endThrowFunc handler.
================
*/
s32 GA_InputEndThrow( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->obj->frame = 0;
    pl->obj->viewMask = 0;
    pl->lane->panelFunc = GA_PanelNone;
    pl->lane->cameraFunc = GA_CameraBehindLane;
    return ga_endThrowFunc( player );
}

/*
================
GA_InputNextTurn

Lane input handler: after the throw (40 frames of it when callout is set), starts the next turn.
================
*/
s32 GA_InputNextTurn( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( pl->obj->frame != 0 ) {
        pl->obj->frame--;
    }
    pl->lane->timer++;
    if ( pl->lane->callout != 0 ) {
        if ( pl->lane->timer < 40 ) {
            return 0;
        }
        pl->lane->timer = 0;
    } else {
        pl->lane->timer = 0;
    }
    pl->obj->frame = 0;
    ga_throwCount++;
    return ga_endThrowFunc( player );
}

/*
================
GA_InputGameOver

Lane input handler at a duel game's end (GA_EndDuelGame): holds the reaction animation's last frame, returns -1
there.
================
*/
s32 GA_InputGameOver( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->obj->viewMask = pl->laneIndex ? 2 : 1;
    if ( pl->obj->frame == pl->character.data->reactionFrames[pl->lane->reaction] ) {
        pl->obj->frame--;
        return -1;
    }
    return 0;
}

/*
================
GA_InputParkedRestart

Lane input handler of a lane parked until the lanes restart at GA_StartTurn (debug text ' WAIT... ').
================
*/
s32 GA_InputParkedRestart( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->obj->viewMask = 0;
    pl->obj->frame = 0;
    return 0;
}

/*
================
GA_InputParked

Lane input handler of a parked lane: the lanes' first handler (GA_SetupLanes), and where their players wait
once done (debug text ' WAIT... ').
================
*/
s32 GA_InputParked( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    pl->obj->viewMask = 0;
    pl->obj->frame = 0;
    return 0;
}

/*
================
GA_InputGutter

Lane input handler while the ball rolls, as GA_InputRoll with the strong sounds: hands the view to the ball once the player's animation is past
the character's timingStartFrame frame, spins the ball by its speed down the lane, sounds the roll from the stage's
second list while motion[0].flags bit 1 is set (else stops it), switches the camera at -1050, and at -1186
or once the ball stops going down the lane stops the sound and hands over to GA_InputCountPins.
================
*/
s32 GA_InputGutter( s32 player, s32 input, s16 stickX, s16 stickY ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( pl->obj->frame <= pl->character.data->timingStartFrame ) {
        pl->obj->frame = pl->character.data->releaseFrame;
        pl->lane->bodyObjs[0]->viewMask = 3;
        pl->obj->viewMask = 0;
        pl->lane->cameraFunc = GA_CameraStepView;
    }
    pl->lane->motion[0].spin[0] = pl->lane->motion[0].vel[2];
    if ( ( pl->lane->motion[0].flags >> 1 ) & 1 ) {
        if ( pl->lane->soundHandle == 0 ) {
            GA_SoundThrowResult( player, pl, 1 );
        }
    } else {
        GA_StopLaneSound( &pl->lane->soundHandle );
    }
    if ( pl->lane->spots[0].pos[2] <= -1050.0 ) {
        pl->lane->cameraFunc = GA_CameraPinDeck;
    }
    if ( pl->lane->spots[0].pos[2] <= -1186.0f ) {
        GA_StopLaneSound( &pl->lane->soundHandle );
        pl->lane->inputFunc = GA_InputCountPins;
    }
    if ( pl->lane->motion[0].vel[2] >= 0.0f ) {
        GA_StopLaneSound( &pl->lane->soundHandle );
        pl->lane->inputFunc = GA_InputCountPins;
    }
    return 0;
}

/*
================
GA_DrawScorePanel

Draws a player's score panel on the lane's side: the name, the row of three frames ending at the current
one (from the scores of the lane's team player in a team game), and the games won.
================
*/
void GA_DrawScorePanel( s32 player, u8 lane ) {
    s32 x;
    s16 y;
    s32 scorer;
    s32 first;
    s32 i;

    x = 0xAC;
    if ( lane == 0 ) {
        x = 0x18;
    }
    Menu_DrawNamePlate( player, game_players[player] >> 7, game_playerNames[player].chars, x, 0x19 );
    x += 0x38;
    y = 0x10;
    if ( ( game_mode >> 6 ) == 1 ) {
        scorer = player >= 2;
    } else {
        scorer = player;
    }
    if ( game_frame[scorer] < 2 ) {
        first = 0;
    } else {
        first = game_frame[scorer] - 2;
    }
    Score_DrawFrameHeaders( 3, first, x, y );
    for ( i = 0; i < 3; i++ ) {
        Score_DrawFrame( scorer, first + i, game_frame[scorer], game_throw[scorer], game_playerDone[scorer], x, y + 9 );
        x += 0x14;
    }
    x = 0xAC;
    if ( lane == 0 ) {
        x = 0x78;
    }
    Menu_DrawBox( player, game_gamesWon[player], 0, x, y + 0x20 );
}

/*
================
GA_DrawPinDiagram

Draws the pin diagram of the player's lane on its side of the screen: the frame (FILE_IMG_GA_PIN_DIAGRAM), then image FILE_IMG_GA_PIN_DIAGRAM_PIN for
each pin still standing. Declared inline: GA_PanelWeight and GA_PanelFrame repeat its body.
================
*/
#if VERSION_JP
INCLUDE_RODATA("asm/nonmatchings/gacode/3E350", D_8012C938_gacode);
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawPinDiagram);
#else
inline void GA_DrawPinDiagram( gaPlayer_t *pl ) {
    s16 offsets[NUM_BODIES][2] = {
        { 0x00, 0x00 },                 /* the ball: unused */
        { 0x10, 0x1C },
        { 0x0C, 0x14 }, { 0x14, 0x14 },
        { 0x08, 0x0C }, { 0x10, 0x0C }, { 0x18, 0x0C },
        { 0x04, 0x04 }, { 0x0C, 0x04 }, { 0x14, 0x04 }, { 0x1C, 0x04 },
    };
    s16 x = pl->laneIndex != 0 ? 0xFC : 0x18;
    s16 y = 0x30;
    s32 i;

    Draw_Image( FILE_IMG_GA_PIN_DIAGRAM, x, y );
    for ( i = 1; i < NUM_BODIES; i++ ) {
        if ( pl->lane->bodies[i].standState == 1 ) {
            Draw_Image( FILE_IMG_GA_PIN_DIAGRAM_PIN, x + offsets[i][0], y + offsets[i][1] );
        }
    }
}
#endif

/*
================
GA_DrawWeightSelector

Draws a human player's ball weight selector on its lane's side, and steps ballWeight (0 to 10, wrapping) down on C-left
and up on C-right.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawWeightSelector);
#else
void GA_DrawWeightSelector( gaPlayer_t *pl ) {
    s32 x;
    s16 y;

    if ( pl->port < 0 ) {
        return;
    }
    x = pl->laneIndex == 0 ? 0x6C : 0xA4;
    y = 0xC8;
    Draw_Image( FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_0, x, y );
    Draw_Image( ga_panelImages.weights[pl->ballWeight], x + 0x10, y );
    Draw_Image( FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_1, x + 0x20, y );
    Score_DrawNumber( pl->ballWeight + 6, x - 6, 0xD9 );
    Draw_Image( FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_2, x + 0x10, 0xD8 );
    if ( cont_pressed[pl->port] & L_CBUTTONS ) {
        Draw_Image( FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_3, x, y );
        GA_PlayLaneSound( pl->laneIndex, 0 );
        pl->ballWeight = pl->ballWeight == 0 ? 10 : pl->ballWeight - 1;
    }
    if ( cont_pressed[pl->port] & R_CBUTTONS ) {
        Draw_Image( FILE_IMG_GA_DRAW_WEIGHT_SELECTOR_4, x + 0x20, y );
        GA_PlayLaneSound( pl->laneIndex, 0 );
        if ( pl->ballWeight == 10 ) {
            pl->ballWeight = 0;
        } else {
            pl->ballWeight++;
        }
    }
}
#endif

/*
================
GA_SetGaugeSprites

Sets the lane's two gauge sprites from the player's speed (between its limits) and spin (against its
range), and picks the lane's ga_spinImages image by the size of spin (full at 15), from the second
half of the list when reverseSpin is set.
================
*/
void GA_SetGaugeSprites( gaPlayer_t *pl ) {
    f32 t;

    GA_FillPaletteFraction( &ga_speedGauge[pl->laneIndex], 0,
                          ( pl->character.speed - pl->character.minSpeed ) / ( pl->character.maxSpeed - pl->character.minSpeed ) );
    t = FABS( pl->character.spin ) / FABS( pl->character.maxSpin );
    GA_FillPaletteFraction( &ga_spinGauge[pl->laneIndex], 0, t );
    t = FABS( pl->character.spin ) / 15.0;
    if ( t < 0.0 ) {
        t = 0.0f;
    } else if ( t > 1.0 ) {
        t = 1.0f;
    }
    ga_spinImages[pl->laneIndex].cur = (u16)( ga_spinImages[pl->laneIndex].count * t ) + ( pl->character.reverseSpin ? 8 : 0 );
}

/*
================
GA_DrawPlayerPanel

Draws a human player's panel on its lane's side: the frame, its second part when full is set, and the
current image of the lane's ga_spinImages list. Declared inline: GA_PanelFrame repeats its body
with full set.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawPlayerPanel);
#else
inline void GA_DrawPlayerPanel( s32 player, u8 full ) {
    gaPlayer_t *pl = &ga_players[player];
    s32 x;
    s16 y;

    if ( pl->port < 0 ) {
        return;
    }
    if ( pl->laneIndex != 0 ) {
        x = 0xB0;
    } else {
        x = 0x18;
    }
    y = 0xA8;
    Draw_ImageCopyPalette( pl->laneIndex != 0 ? FILE_IMG_GA_SETUP_LANES_3 : FILE_IMG_GA_SETUP_LANES_2, x, y );
    if ( full ) {
        Draw_ImageCopyPalette( pl->laneIndex != 0 ? 0xA47 : 0xA49, x + 0x1D, y );
    }
    Menu_DrawImage( ga_spinImages[pl->laneIndex].ids[ga_spinImages[pl->laneIndex].cur], x + 0xD, y + 0x11 );
}
#endif

/*
================
GA_DrawParPanel

Draws the par game's panel for a player on the lane's side: the name, the frame and its par, the par
mark, and a mark per throw of the frame, the last one blended.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawParPanel);
#else
void GA_DrawParPanel( s32 player, u8 lane ) {
    s16 x;
    s16 y;
    s32 i;

    x = lane != 0 ? 0xA8 : 0x18;
    Menu_DrawNamePlate( player, game_players[player] >> 7, game_playerNames[player].chars, x, 0x18 );
    x += 0x38;
    Draw_Image( FILE_IMG_GA_DRAW_PAR_PANEL_0, x, 0x10 );
    Score_DrawNumber( ga_parFrame + 1, x + 0x24, 0x15 );
    Score_DrawNumber( game_frameFlags[0][ga_parFrame], x + 0x24, 0x21 );
    y = 0x30;
    if ( lane != 0 ) {
        x -= 0x38;
    }
    Draw_Image( game_frameFlags[0][ga_parFrame] == 1 ? 0xA1B : 0xA1A, x, y );
    x += 2;
    for ( i = 0; i < game_firstRolls[player][game_frame[player]]; i++ ) {
        Draw_Image( FILE_IMG_GA_DRAW_PAR_PANEL_1, x, y );
        x += 0xA;
    }
    Draw_ImageScaled( FILE_IMG_GA_DRAW_PAR_PANEL_1, x, y, (u8)ga_blinkLevel + 0x1F, 1.0f, 1.0f );
}
#endif

/*
================
GA_DrawParFramePanel

Draws the par game's frame panel on the lane's side: the frame number, its par, and a chart of the pins
the frame starts with.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawParFramePanel);
#else
void GA_DrawParFramePanel( s32 player, u8 lane ) {
    u8 pins[NUM_PINS];
    s16 x;
    s16 y;
    s32 i;

    x = lane != 0 ? 0xB0 : 0x20;
    y = 0x30;
    Draw_Image( FILE_IMG_GA_DRAW_PAR_FRAME_PANEL_0, x, y );
    Draw_Image( ga_panelImages.numbers[ga_parFrame + 1], x + 0x48, 0x36 );
    Draw_Image( ga_panelImages.numbers[game_frameFlags[0][ga_parFrame]], x + 0x48, 0x46 );
    GA_UnpackPinMask( pins, ga_parPinSets[game_setup.frameSetups[ga_parFrame]].pins );
    for ( i = 0; i < NUM_PINS; i++ ) {
        if ( pins[i] == 1 ) {
            Draw_Image( FILE_IMG_GA_DRAW_PAR_FRAME_PANEL_1, x + ga_parChartPins[i][0], y + ga_parChartPins[i][1] );
        }
    }
    Draw_Image( ga_parStageImages[game_stage], x + 0xC, y + 0x80 );
}
#endif

/*
================
GA_DrawFramePanel

Draws a player's frame panel on the lane's side: the name, the frame number and a mark per game_throw
count, the last one blended.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawFramePanel);
#else
void GA_DrawFramePanel( s32 player, u8 lane ) {
    s16 digits[4];
    s16 x;
    s16 y;
    s32 i;

    x = lane != 0 ? 0xA8 : 0x18;
    Menu_DrawNamePlate( player, game_players[player] >> 7, game_playerNames[player].chars, x, 0x18 );
    x += 0x38;
    Draw_Image( FILE_IMG_GA_DRAW_FRAME_PANEL_0, x, 0x10 );
    Score_GetDigits( digits, game_frame[player] + 1, 0, 0 );
    Menu_DrawImage( digits[2], x + 0x30, 0x11 );
    Menu_DrawImage( digits[3], x + 0x38, 0x11 );
    x += 0xF;
    y = 0x20;
    for ( i = 0; i < game_throw[player] - 1; i++ ) {
        Draw_Image( FILE_IMG_GA_DRAW_FRAME_PANEL_1, x, y );
        x += 0xA;
    }
    Draw_ImageScaled( FILE_IMG_GA_DRAW_FRAME_PANEL_1, x, y, (u8)ga_blinkLevel + 0x40, 1.0f, 1.0f );
}
#endif

/*
================
GA_DrawPinPanel

Draws the pin panel of a player's frame on the lane's side: the frame, a chart of the pins the frame's
setup starts with, the frame number, the setup's image and a mark per par throw.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawPinPanel);
#else
void GA_DrawPinPanel( s32 player, u8 lane ) {
    u8 pins[NUM_PINS];
    s16 x;
    s16 y;
    s32 setup;
    s32 i;

    x = lane != 0 ? 0xBC : 0x24;
    y = 0x40;
    setup = game_setup.frameSetups[game_frame[player]];
    Draw_Image( FILE_IMG_GA_DRAW_PIN_PANEL_0, x, y );
    GA_UnpackPinMask( pins, ga_setupPinSets[setup].pins );
    for ( i = 0; i < NUM_PINS; i++ ) {
        if ( pins[i] == 1 ) {
            Draw_Image( FILE_IMG_GA_DRAW_PIN_PANEL_1, x + ga_pinPanelPins[i][0], y + ga_pinPanelPins[i][1] );
        }
    }
    Score_DrawNumber( game_frame[player] + 1, x + 0x3E, y + 6 );
    Draw_Image( ga_setupPinSets[setup].image, x + 7, y + 0x11 );
    for ( i = 0; i < ga_setupPinSets[setup].par; i++ ) {
        Draw_Image( FILE_IMG_GA_DRAW_PIN_PANEL_2, x + 0x26 + i * 0xA, y + 0x68 );
    }
}
#endif

/*
================
GA_DrawAimPanel

Draws a player's aim panel on the lane's side (over a dark band while the lane's aim step is below 6): the
frame, the name, the aim value of ga_laneAim with its sign mark (blended when positive), and the
distance of the lane's markerSpots[2] from 730 units, in four digits.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawAimPanel);
#else
void GA_DrawAimPanel( s32 player, u8 lane ) {
    gaPlayer_t *pl = &ga_players[player];
    s16 digits[4];
    s16 x;
    s16 y;
    s16 aim;

    if ( ga_laneAim[lane].step < 6 ) {
        Draw_FillRect( lane ? 0xA0 : 0, 0, 0xA0, 0xF0, 0xFF, 0x7F, 0, (u8)ga_blinkLevel );
    }
    x = lane ? 0xA8 : 0x18;
    Draw_Image( FILE_IMG_GA_DRAW_AIM_PANEL_0, x + 0x38, 0x10 );
    Draw_Image( FILE_IMG_GA_DRAW_AIM_PANEL_1, x + 0x58, 0x10 );
    Menu_DrawNamePlate( player, game_players[player] >> 7, game_playerNames[player].chars, x, 0x19 );
    x += 0x38;
    y = 0x19;
    Draw_Image( FILE_IMG_GA_DRAW_AIM_PANEL_2, x, y );
    aim = ga_laneAim[player].push;
    Score_DrawNumber( aim < 0 ? -aim : aim, x + 0xB, 0x20 );
    if ( ga_laneAim[player].push != 0 ) {
        Draw_Image( ga_laneAim[player].push < 0 ? 0x9F0 : 0x9EF, x + 3, 0x1D );
        if ( ga_laneAim[player].push > 0 ) {
            Draw_ImageScaled( FILE_IMG_GA_DRAW_AIM_PANEL_3, x, y, (u8)ga_blinkLevel + 0x40, 1.0f, 1.0f );
        }
    }
    x += 0x20;
    Draw_Image( FILE_IMG_GA_DRAW_AIM_PANEL_4, x, y );
    Score_GetDigits( digits, FABS( 730.0f - pl->lane->markerSpots[2].pos[2] ), 1, 0 );
    y += 4;
    Menu_DrawImage( digits[0], x + 0x5, y );
    Menu_DrawImage( digits[1], x + 0xD, y );
    Menu_DrawImage( digits[2], x + 0x15, y );
    Menu_DrawImage( digits[3], x + 0x1D, y );
}
#endif

/*
================
GA_DrawDistancePanels

Draws both players' distance panels: for each lane side the frame, the player's name, and the distance of
the lane's markerSpots[2] from 730 units, in four digits.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawDistancePanels);
#else
void GA_DrawDistancePanels( void ) {
    gaPlayer_t *pl;
    s16 digits[4];
    s32 i;
    s16 x;
    s16 y;

    for ( i = 0; i < 2; i++ ) {
        x = i != 0 ? 0xB8 : 0x28;
        y = 0x60;
        pl = &ga_players[i];
        Draw_Image( FILE_IMG_GA_DRAW_AIM_PANEL_1, x + 0x38, y );
        y += 9;
        Menu_DrawNamePlate( i, game_players[i] >> 7, game_playerNames[i].chars, x, y );
        x += 0x38;
        Draw_Image( FILE_IMG_GA_DRAW_AIM_PANEL_4, x, y );
        Score_GetDigits( digits, FABS( 730.0f - pl->lane->markerSpots[2].pos[2] ), 1, 0 );
        y += 4;
        Menu_DrawImage( digits[0], x + 5, y );
        Menu_DrawImage( digits[1], x + 0xD, y );
        Menu_DrawImage( digits[2], x + 0x15, y );
        Menu_DrawImage( digits[3], x + 0x1D, y );
    }
}
#endif

/*
================
GA_TogglePin

Stands body i of a lane's bodies up if it is not standing, else knocks it down (standState 1 or 0), and returns the
new state. Retail has no out-of-line copy; GA_PinEditor expands it (the call gives the cursor index and
the body address their own registers, which the open-coded toggle does not).
================
*/
static inline u8 GA_TogglePin( gaBody_t *bodies, s32 i ) {
    return bodies[i].standState = bodies[i].standState != 1;
}

/*
================
GA_PinEditor

Pin editor of GA_ScorePinEditor's mode: draws the pin chart of ga_editorPins with the cursor (on a pin,
or on the button below the chart), and unless the overlay is leaving reads the first controller: up enters
the chart or moves up a row, down moves down a row (off the top row back to the button), left and right move
along a row, and A or Z on the button starts the throw (GA_InputBeginTurn), on a pin stands it up or knocks
it down.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_PinEditor);
#else
void GA_PinEditor( gaPlayer_t *pl ) {
    u8 pins[NUM_PINS];
    s16 x;
    s16 y;
    s32 i;

    x = 0x20;
    y = 0x30;
    Draw_Image( FILE_IMG_GA_PIN_EDITOR_0, x, y );
    GA_UnpackPinMask( pins, ga_editorPins );
    for ( i = 0; i < NUM_PINS; i++ ) {
        if ( pins[i] == 1 ) {
            Draw_Image( FILE_IMG_GA_PIN_EDITOR_1, x + ga_editorPinPos[i][0], y + ga_editorPinPos[i][1] );
        }
    }
    if ( ga_editorOnPins ) {
        Draw_ImageScaled( FILE_IMG_GA_PIN_EDITOR_2, x + ga_editorPinPos[ga_editorCursor][0] - 1,
                       y + ga_editorPinPos[ga_editorCursor][1] - 1, (u8)ga_blinkLevel + 0x7F, 1.0f, 1.0f );
    }
    if ( !ga_editorOnPins ) {
        Draw_ImageScaled( FILE_IMG_GA_PIN_EDITOR_3, x + 8, y + 0x7A, (u8)ga_blinkLevel + 0x30, 1.0f, 1.0f );
    }
    if ( game_leaveState ) {
        return;
    }
    if ( cont_dpadRepeat[0] & U_JPAD ) {
        if ( !ga_editorOnPins ) {
            Sound_PlaySe( 0, 0 );
            ga_editorOnPins = 1;
            ga_editorCursor = 0;
        } else {
            switch ( ga_editorCursor ) {
                case 0:
                case 1:
                case 2:
                case 3:
                case 4:
                case 5:
                    Sound_PlaySe( 0, 0 );
                    break;
            }
            switch ( ga_editorCursor ) {
                case 0:
                    ga_editorCursor = 1;
                    break;
                case 1:
                case 2:
                    ga_editorCursor = 4;
                    break;
                case 3:
                    ga_editorCursor = 6;
                    break;
                case 4:
                    ga_editorCursor = 7;
                    break;
                case 5:
                    ga_editorCursor = 8;
                    break;
            }
        }
    }
    if ( ga_editorOnPins == 1 ) {
        if ( cont_dpadRepeat[0] & D_JPAD ) {
            Sound_PlaySe( 0, 0 );
            switch ( ga_editorCursor ) {
                case 0:
                    ga_editorOnPins = 0;
                    break;
                case 1:
                case 2:
                    ga_editorCursor = 0;
                    break;
                case 3:
                case 4:
                    ga_editorCursor = 1;
                    break;
                case 5:
                    ga_editorCursor = 2;
                    break;
                case 6:
                    ga_editorCursor = 3;
                    break;
                case 7:
                case 8:
                    ga_editorCursor = 4;
                    break;
                case 9:
                    ga_editorCursor = 5;
                    break;
            }
        }
        if ( cont_dpadRepeat[0] & L_JPAD ) {
            switch ( ga_editorCursor ) {
                case 2:
                case 4:
                case 5:
                case 7:
                case 8:
                case 9:
                    Sound_PlaySe( 0, 0 );
                    ga_editorCursor--;
                    break;
            }
        }
        if ( cont_dpadRepeat[0] & R_JPAD ) {
            switch ( ga_editorCursor ) {
                case 1:
                case 3:
                case 4:
                case 6:
                case 7:
                case 8:
                    Sound_PlaySe( 0, 0 );
                    ga_editorCursor++;
                    break;
            }
        }
    }
    if ( cont_pressed[0] & ( A_BUTTON | Z_TRIG ) ) {
        if ( !ga_editorOnPins ) {
            Sound_PlaySe( 1, 0 );
            pl->lane->inputFunc = GA_InputBeginTurn;
            pl->lane->panelFunc = GA_PanelWeight;
        } else {
            Sound_PlaySe( 0xB, 0 );
            if ( GA_TogglePin( pl->lane->bodies, ga_editorCursor + 1 ) == 1 ) {
                ga_editorPins |= 1 << ( 9 - ga_editorCursor );
            } else {
                ga_editorPins &= ~( 1 << ( 9 - ga_editorCursor ) );
            }
        }
    }
}
#endif

/*
================
GA_DrawAimLine

Draws the lane's aim line between its markers[0] and markers[1] bodies, in a colour that cycles: two
channels follow the cosine of ga_aimColorAngle, the third is full, and the channels rotate (ga_aimChannelOrders)
each time the angle passes half a turn.
================
*/
void GA_DrawAimLine( gaPlayer_t *pl ) {
    u8 color[5] = { 0x7F, 0x7F, 0x7F, 0xC0, 0x01 };
    u8 channel;

    channel = ga_aimChannelOrders[ga_aimChannelOrder % 3][0];
    color[channel] = -coss( ga_aimColorAngle ) / 256 + 0x7F;
    channel = ga_aimChannelOrders[ga_aimChannelOrder % 3][1];
    color[channel] = coss( ga_aimColorAngle ) / 256 + 0x7F;
    channel = ga_aimChannelOrders[ga_aimChannelOrder % 3][2];
    color[channel] = 0xFF;
    Draw_Line3D( pl->laneIndex, pl->lane->markers[0].pos, pl->lane->markers[1].pos, color );
    ga_aimColorAngle += 0x5B0;
    if ( ga_aimColorAngle >= 0x8000 ) {
        ga_aimColorAngle = 0;
        ga_aimChannelOrder++;
    }
}

/*
================
GA_DrawModePanel

Runs the part of the game mode's ending that belongs to the mode.
================
*/
void GA_DrawModePanel( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( ga_gameMode == GA_ScoreSetupGame ) {
        GA_DrawPinPanel( player, pl->laneIndex );
    } else if ( ga_gameMode == GA_ScorePar ) {
        GA_DrawParFramePanel( player, pl->laneIndex );
    } else if ( ga_gameMode == GA_ScorePinEditor ) {
        GA_PinEditor( pl );
    }
}

/*
================
GA_PanelWeight

panelFunc handler: runs the game mode's part of the frame, draws the lane's pin diagram and the player's
ball weight selector.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_PanelWeight);
#else
void GA_PanelWeight( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( ga_gameMode == GA_ScorePinEditor ) {
        GA_DrawAimLine( pl );
    } else if ( ga_gameMode == GA_ScoreSetupGame ) {
        GA_DrawFramePanel( player, pl->laneIndex );
    } else if ( ga_gameMode == GA_ScorePar ) {
        GA_DrawParPanel( player, pl->laneIndex );
    } else if ( ga_gameMode == GA_ScoreBattle ) {
        GA_DrawAimPanel( player, pl->laneIndex );
    } else {
        GA_DrawScorePanel( player, pl->laneIndex );
    }
    GA_DrawPinDiagram( pl );
    GA_DrawWeightSelector( pl );
}
#endif

/*
================
GA_PanelFrame

panelFunc handler: runs the game mode's part of the frame (none for GA_ScorePinEditor), draws the lane's pin
diagram, runs GA_SetGaugeSprites, clears the lane's ga_timingGauge sprite and draws a human player's
full panel.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_PanelFrame);
#else
void GA_PanelFrame( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( ga_gameMode != GA_ScorePinEditor ) {
        if ( ga_gameMode == GA_ScoreSetupGame ) {
            GA_DrawFramePanel( player, pl->laneIndex );
        } else if ( ga_gameMode == GA_ScorePar ) {
            GA_DrawParPanel( player, pl->laneIndex );
        } else if ( ga_gameMode == GA_ScoreBattle ) {
            GA_DrawAimPanel( player, pl->laneIndex );
        } else {
            GA_DrawScorePanel( player, pl->laneIndex );
        }
    }
    GA_DrawPinDiagram( pl );
    GA_SetGaugeSprites( pl );
    GA_FillPaletteFraction( &ga_timingGauge[pl->laneIndex], 0, 0.0f );
    GA_DrawPlayerPanel( player, 1 );
}
#endif

/*
================
GA_PanelFade

panelFunc handler: runs GA_SetGaugeSprites, fades the lane's ga_timingGauge sprite by the player object's
unk_48 against the character's timingStartFrame, and draws a human player's full panel.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_PanelFade);
#else
void GA_PanelFade( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    s32 x;

    GA_SetGaugeSprites( pl );
    GA_FillPaletteFraction( &ga_timingGauge[pl->laneIndex], 0,
                          (f32)pl->obj->frame / (f32)pl->character.data->timingStartFrame );
    if ( pl->port < 0 ) {
        return;
    }
    x = pl->laneIndex != 0 ? 0xB0 : 0x18;
    Draw_ImageCopyPalette( pl->laneIndex != 0 ? FILE_IMG_GA_SETUP_LANES_3 : FILE_IMG_GA_SETUP_LANES_2, x, 0xA8 );
    Draw_ImageCopyPalette( pl->laneIndex != 0 ? 0xA47 : 0xA49, x + 0x1D, 0xA8 );
    Menu_DrawImage( ga_spinImages[pl->laneIndex].ids[ga_spinImages[pl->laneIndex].cur], x + 0xD, 0xA8 + 0x11 );
}
#endif


/*
================
GA_PanelTiming

panelFunc handler: as GA_PanelRelease, by the player object's unk_48, and sets the character's timingAngle
from the same fraction (-pi/2 to pi/2).
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_PanelTiming);
#else
void GA_PanelTiming( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    gaCharacterData_t *data = pl->character.data;
    s32 last = data->timingEndFrame - 1;
    s32 range = ( last - data->timingStartFrame ) * 2;
    s32 cur = pl->obj->frame - 1;
    f32 t = (f32)( range - ( cur - data->timingStartFrame ) ) / (f32)range;
    s32 x;

    GA_FillPaletteFraction( &ga_timingGauge[pl->laneIndex], 0x7C1, t );
    if ( pl->port >= 0 ) {
        x = pl->laneIndex != 0 ? 0xB0 : 0x18;
        Draw_ImageCopyPalette( pl->laneIndex != 0 ? FILE_IMG_GA_SETUP_LANES_3 : FILE_IMG_GA_SETUP_LANES_2, x, 0xA8 );
        Menu_DrawImage( ga_spinImages[pl->laneIndex].ids[ga_spinImages[pl->laneIndex].cur], x + 0xD,
                       0xA8 + 0x11 );
    }
    pl->character.timingAngle = ( t - 0.5 ) * M_PI;
}
#endif

/*
================
GA_PanelRelease

panelFunc handler: fades the lane's ga_timingGauge sprite by how far releaseFrame has come in the character's
timingStartFrame to timingEndFrame range, and draws a human player's panel.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_PanelRelease);
#else
void GA_PanelRelease( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    gaCharacterData_t *data = pl->character.data;
    s32 last = data->timingEndFrame - 1;
    s32 range = ( last - data->timingStartFrame ) * 2;
    s32 cur = pl->releaseFrame - 1;
    s32 x;

    GA_FillPaletteFraction( &ga_timingGauge[pl->laneIndex], 0x7C1,
                          (f32)( range - ( cur - data->timingStartFrame ) ) / (f32)range );
    if ( pl->port < 0 ) {
        return;
    }
    x = pl->laneIndex != 0 ? 0xB0 : 0x18;
    Draw_ImageCopyPalette( pl->laneIndex != 0 ? FILE_IMG_GA_SETUP_LANES_3 : FILE_IMG_GA_SETUP_LANES_2, x, 0xA8 );
    Menu_DrawImage( ga_spinImages[pl->laneIndex].ids[ga_spinImages[pl->laneIndex].cur], x + 0xD, 0xA8 + 0x11 );
}
#endif

/*
================
GA_PanelNone

A panelFunc handler that does nothing.
================
*/
void GA_PanelNone( s32 player ) {
}

/*
================
GA_DrawCallout
================
*/
void GA_DrawCallout( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    s32 x;
    s16 id;

    x = pl->laneIndex ? 0xA8 : 0x18;
    id = ga_calloutImages[pl->lane->callout];
    if ( id >= 0 ) {
        Draw_ImageScaled( id, x, 0x18, (u8)ga_blinkLevel + 0x5F, 1.0f, 1.0f );
    }
}

/*
================
GA_DrawLeadPanel

Shows image FILE_IMG_GA_LEADS over the lane's side when its score leads, or FILE_IMG_GA_LEVEL when the two scores are level; then,
except in mode GA_ScoreBattle, draws the lane's panel.
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawLeadPanel);
#else
void GA_DrawLeadPanel( s32 lane ) {
    s32 rival = lane == 0;

    if ( game_totals[lane] > game_totals[rival] ) {
        Draw_ImageScaled( FILE_IMG_GA_LEADS, lane == 0 ? 0x14 : 0xA4, 0x94, (u8)ga_blinkLevel + 0x7F, 1.0f, 1.0f );
    } else if ( game_totals[lane] == game_totals[rival] ) {
        Draw_ImageScaled( FILE_IMG_GA_LEVEL, lane != 0 ? 0xB4 : 0x24, 0x94, (u8)ga_blinkLevel + 0x7F, 1.0f, 1.0f );
    }
    if ( ga_gameMode != GA_ScoreBattle ) {
        Score_DrawPlayerBoard( lane, 0x18, lane == 0 ? 0x10 : 0xC0 );
    }
}
#endif

/*
================
GA_DrawParkedPrompt
================
*/
#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/gacode/3E350", GA_DrawParkedPrompt);
#else
void GA_DrawParkedPrompt( s32 player ) {
    s32 x;

    x = ga_players[player].laneIndex == 0 ? 0x14 : 0xA4;
    Draw_ImageScaled( FILE_IMG_GA_DRAW_PARKED_PROMPT, x, 0xB4, (u8)ga_blinkLevel + 0x5F, 1.0f, 1.0f );
}
#endif

/*
================
GA_DrawLaneShade
================
*/
void GA_DrawLaneShade( s32 lane ) {
    if ( game_totals[lane] == 0 ) {
        Draw_FillRect( lane ? 0xA0 : 0, 0, 0xA0, 0xF0, 0xFF, 0x7F, 0, (u8)ga_blinkLevel + 0x4F );
    }
}

/*
================
GA_SetBallView

Sets the lane's camera to one of five views of the ball (view, clamped to 0 to 4): behind it, high behind
it, behind it looking up the lane's middle, in front of it, and high to the lane's outer side.
================
*/
void GA_SetBallView( gaPlayer_t *pl, s32 view ) {
    sceneCamera_t *camera = pl->lane->camera;
    gaLane_t *lane = pl->lane;
    s32 side;

    view = view < 0 ? 0 : ( view > 4 ? 4 : view );
    side = pl->laneIndex != 0 ? -1 : 1;
    switch ( view ) {
    case 0:
        // identity: view 0's eye offset is tuned to zero, and retail still adds it (mtc1 zero / add.s)
        camera->eye[2] = lane->bodies[0].pos[2] + 0.0f;
        camera->eye[0] = lane->bodies[0].pos[0];
        camera->eye[1] = lane->bodies[0].pos[1] + 20.0f;
        camera->at[2] = lane->bodies[0].pos[2] - 1000.0f;
        camera->at[0] = lane->bodies[0].pos[0];
        camera->at[1] = lane->bodies[0].pos[1];
        camera->upPoint[2] = camera->eye[2];
        camera->upPoint[0] = camera->eye[0];
        camera->upPoint[1] = 512.0f;
        break;
    case 1:
        camera->eye[2] = lane->bodies[0].pos[2] + 100.0f;
        camera->eye[0] = lane->bodies[0].pos[0];
        camera->eye[1] = lane->bodies[0].pos[1] + 75.0f;
        camera->at[2] = lane->bodies[0].pos[2] - 50.0f;
        camera->at[0] = lane->bodies[0].pos[0];
        camera->at[1] = lane->bodies[0].pos[1];
        camera->upPoint[2] = camera->eye[2];
        camera->upPoint[0] = camera->eye[0];
        camera->upPoint[1] = 512.0f;
        break;
    case 2:
        camera->eye[2] = lane->bodies[0].pos[2] + 100.0f;
        camera->eye[0] = lane->bodies[0].pos[0];
        camera->eye[1] = lane->bodies[0].pos[1] + 20.0f;
        camera->at[2] = lane->bodies[0].pos[2] - 1000.0f;
        camera->at[0] = lane->bodies[0].pos[0];
        camera->at[1] = lane->bodies[0].pos[1];
        camera->upPoint[2] = camera->eye[2];
        camera->upPoint[0] = -pl->lane->spots[0].pos[0] + pl->lane->offsetX;
        camera->upPoint[1] = 512.0f;
        break;
    case 3:
        camera->eye[2] = lane->bodies[0].pos[2] - 125.0f;
        camera->eye[0] = lane->bodies[0].pos[0];
        camera->eye[1] = lane->bodies[0].pos[1] + 50.0f;
        camera->at[2] = lane->bodies[0].pos[2] + 25.0f;
        camera->at[0] = lane->bodies[0].pos[0];
        camera->at[1] = lane->bodies[0].pos[1];
        camera->upPoint[2] = camera->eye[2];
        camera->upPoint[0] = camera->eye[0];
        camera->upPoint[1] = 512.0f;
        break;
    case 4:
        camera->eye[2] = lane->bodies[0].pos[2] + 128.0f;
        camera->eye[0] = lane->bodies[0].pos[0] + side * 128;
        camera->eye[1] = lane->bodies[0].pos[1] + 256.0f;
        camera->at[2] = lane->bodies[0].pos[2];
        camera->at[0] = lane->bodies[0].pos[0];
        camera->at[1] = lane->bodies[0].pos[1];
        camera->upPoint[2] = camera->eye[2];
        camera->upPoint[0] = camera->eye[0];
        camera->upPoint[1] = 512.0f;
        break;
    }
}

/*
================
GA_CameraRaise

A cameraFunc handler: the camera of GA_CameraBehindLane, raised by cameraRaise, which falls by 45 a frame to 0.
================
*/
void GA_CameraRaise( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];

    camera->eye[2] = 960.0f;
    camera->eye[0] = pl->lane->offsetX;
    camera->eye[1] = pl->lane->cameraRaise + 150.0f;
    camera->at[2] = 335.0f;
    camera->at[0] = pl->lane->offsetX;
    camera->at[1] = 0.0f;
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
    pl->lane->cameraRaise -= 45.0f;
    if ( pl->lane->cameraRaise < 0.0f ) {
        pl->lane->cameraRaise = 0.0f;
    }
}

/*
================
GA_CameraBehindAim
================
*/
void GA_CameraBehindAim( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];

    camera->eye[2] = 960.0f;
    camera->eye[0] = pl->character.aim[0] + pl->lane->offsetX;
    camera->eye[1] = 150.0f;
    camera->at[2] = 335.0f;
    camera->at[0] = pl->character.aim[0] + pl->lane->offsetX;
    camera->at[1] = 0.0f;
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
}

/*
================
GA_CameraBehindStance
================
*/
void GA_CameraBehindStance( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];

    camera->eye[2] = 1130.0f;
    camera->eye[0] = pl->character.stance[0] + pl->lane->offsetX;
    camera->eye[1] = 200.0f;
    camera->at[2] = ga_initialMarkers[0].pos[2];
    camera->at[0] = pl->character.stance[0] + pl->lane->offsetX;
    camera->at[1] = 0.0f;
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
}

/*
================
GA_CameraTakeBall
================
*/
void GA_CameraTakeBall( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];
    s32 side = pl->laneIndex ? -1 : 1;

    camera->eye[2] = 730.0f;
    camera->eye[0] = pl->obj->mtx[3][0] + side * 250.0;
    camera->eye[1] = 40.0f;
    camera->at[2] = pl->obj->joints[1].mtx[3][2];
    camera->at[0] = pl->obj->joints[1].mtx[3][0];
    camera->at[1] = 60.0f;
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
}

/*
================
GA_CameraStepView

A cameraFunc handler: R and L step ballView through 0 to 4, wrapping; the camera is GA_SetBallView's.
================
*/
void GA_CameraStepView( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];

    if ( cont_pressed[pl->laneIndex] & R_TRIG ) {
        GA_PlayLaneSound( pl->laneIndex, 0x33 );
        if ( pl->ballView == 4 ) {
            pl->ballView = 0;
        } else {
            pl->ballView++;
        }
    }
    if ( cont_pressed[pl->laneIndex] & L_TRIG ) {
        GA_PlayLaneSound( pl->laneIndex, 0x33 );
        if ( pl->ballView == 0 ) {
            pl->ballView = 4;
        } else {
            pl->ballView--;
        }
    }
    GA_SetBallView( pl, pl->ballView );
}

/*
================
GA_CameraPinDeck
================
*/
void GA_CameraPinDeck( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];

    camera->eye[2] = -896.0f;
    camera->eye[0] = pl->lane->offsetX;
    camera->eye[1] = ga_stage->floorHeight + 80.0f;
    camera->at[2] = -1096.0f;
    camera->at[0] = pl->lane->offsetX;
    camera->at[1] = ga_stage->floorHeight + 24.0f;
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
}

/*
================
GA_CameraReaction
================
*/
void GA_CameraReaction( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];

    camera->eye[2] = pl->obj->joints[1].mtx[3][2] - 256.0f;
    camera->eye[0] = pl->obj->joints[1].mtx[3][0];
    camera->eye[1] = 50.0f;
    camera->at[2] = pl->obj->joints[1].mtx[3][2];
    camera->at[0] = pl->obj->joints[1].mtx[3][0];
    camera->at[1] = pl->obj->joints[1].mtx[3][1];
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
}

/*
================
GA_FreeCamera

A cameraFunc handler: a free camera. The stick turns the lane's ga_spinCameraAngle angle, or with Z held
moves ga_freeCameraPos sideways; stick y moves it along the angle. ga_freeCameraPos stays within -50 to 50
across and -1000 to 0 along the lane, and the eye looks 1024 out along the angle.
================
*/
void GA_FreeCamera( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];
    f32 angle = ga_spinCameraAngle[pl->laneIndex] + M_PI;
    f32 speed;

    if ( cont_held[pl->laneIndex] & Z_TRIG ) {
        speed = cont_stickX[pl->laneIndex] / 16.0f;
        ga_freeCameraPos[pl->laneIndex][2] -= speed * sinf( -angle );
        ga_freeCameraPos[pl->laneIndex][0] -= speed * cosf( -angle );
    } else {
        ga_spinCameraAngle[pl->laneIndex] -= cont_stickX[pl->laneIndex] * 0.01 * ( M_PI / 180.0 );
    }
    speed = cont_stickY[pl->laneIndex] / 8.0f;
    ga_freeCameraPos[pl->laneIndex][2] += speed * cosf( angle );
    ga_freeCameraPos[pl->laneIndex][0] += speed * sinf( angle );
    ga_freeCameraPos[pl->laneIndex][2] = ga_freeCameraPos[pl->laneIndex][2] < -1000.0f ? -1000.0f
        : ( ga_freeCameraPos[pl->laneIndex][2] > 0.0f ? 0.0f : ga_freeCameraPos[pl->laneIndex][2] );
    ga_freeCameraPos[pl->laneIndex][0] = ga_freeCameraPos[pl->laneIndex][0] < -50.0f ? -50.0f
        : ( ga_freeCameraPos[pl->laneIndex][0] > 50.0f ? 50.0f : ga_freeCameraPos[pl->laneIndex][0] );
    camera->eye[2] = ga_freeCameraPos[pl->laneIndex][2] + 730.0f;
    camera->eye[0] = pl->lane->offsetX + ga_freeCameraPos[pl->laneIndex][0];
    camera->eye[1] = 150.0f;
    camera->at[2] = camera->eye[2] + cosf( angle ) * 1024.0f;
    camera->at[0] = camera->eye[0] + sinf( angle ) * 1024.0f;
    camera->at[1] = 20.0f;
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
}

/*
================
GA_CameraBehindLane
================
*/
void GA_CameraBehindLane( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];

    camera->eye[2] = 960.0f;
    camera->eye[0] = pl->lane->offsetX;
    camera->eye[1] = 150.0f;
    camera->at[2] = 335.0f;
    camera->at[0] = pl->lane->offsetX;
    camera->at[1] = 0.0f;
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
}

/*
================
GA_CameraSpin

Camera handler: eye above the origin, looking out at the lane's ga_spinCameraAngle angle, which turns by
0.3 degrees a frame.
================
*/
void GA_CameraSpin( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];

    camera->eye[2] = 0.0f;
    camera->eye[0] = 0.0f;
    camera->eye[1] = 80.0f;
    camera->at[2] = cosf( ga_spinCameraAngle[pl->laneIndex] ) * 256.0f;
    camera->at[0] = sinf( ga_spinCameraAngle[pl->laneIndex] ) * 256.0f;
    camera->at[1] = camera->eye[1];
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
    ga_spinCameraAngle[pl->laneIndex] += M_PI / 600.0;
}

/*
================
GA_CameraThrow

Camera handler during the throw: shows the ball and the player in both views, puts the eye on one of five
paths (ga_throwCamPathsLate while the lane's inputFunc is GA_InputReaction or GA_InputGameOver, else
ga_throwCamPaths; by ga_throwCount) at the frame that follows the player's animation, and looks at the
player object's second joint.
================
*/
void GA_CameraThrow( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];
    s32 joint;
    u16 file;
    u8 frames;
    s16 frame;

    if ( pl->lane->bodyObjs[0]->viewMask ) {
        pl->lane->bodyObjs[0]->viewMask |= 2;
    }
    if ( pl->obj->viewMask ) {
        pl->obj->viewMask |= 2;
    }
    joint = 1;
    if ( pl->lane->inputFunc == GA_InputReaction || pl->lane->inputFunc == GA_InputGameOver ) {
        file = ga_throwCamPathsLate[ga_throwCount % 5];
        frames = pl->character.data->reactionFrames[pl->lane->reaction];
    } else {
        file = ga_throwCamPaths[ga_throwCount % 5];
        frames = pl->character.data->releaseFrame;
    }
    frame = pl->obj->frame * 200 / frames;
    frame = frame < 0 ? 0 : ( frame > 200 ? 200 : frame );
    Cam_ReadPathFrame( file, frame, camera->eye, camera->upPoint );
    camera->at[2] = pl->obj->joints[joint].mtx[3][2];
    camera->at[0] = pl->obj->joints[joint].mtx[3][0];
    camera->at[1] = pl->obj->joints[joint].mtx[3][1];
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
}

/*
================
GA_CameraFollowBall

Camera handler: puts the eye on the ga_followCamPaths path (one of ten, by ga_throwCount) at the frame that
follows the ball down the lane, looking at the ball.
================
*/
void GA_CameraFollowBall( s32 player, sceneCamera_t *camera ) {
    gaLane_t *lane = ga_players[player].lane;
    s16 frame;

    frame = ( 730.0f - lane->spots[0].pos[2] ) * 480.0f / 1780.0;
    frame = frame < 0 ? 0 : ( frame > 480 ? 480 : frame );
    Cam_ReadPathFrame( ga_followCamPaths[ga_throwCount % 10], frame, camera->eye, camera->upPoint );
    camera->at[2] = lane->bodies[0].pos[2];
    camera->at[0] = lane->bodies[0].pos[0];
    camera->at[1] = lane->bodies[0].pos[1];
}

/*
================
GA_CameraLane

Camera handler: puts the eye on frame ga_throwCount % 5 of the ga_laneCamPaths paths, looking down the
lane.
================
*/
void GA_CameraLane( s32 player, sceneCamera_t *camera ) {
    gaPlayer_t *pl = &ga_players[player];

    Cam_ReadPathFrame( ga_laneCamPaths[ga_throwCount % 5], 0, camera->eye, camera->upPoint );
    camera->at[2] = -1096.0f;
    camera->at[0] = pl->lane->offsetX;
    camera->at[1] = ga_stage->floorHeight;
    camera->upPoint[2] = camera->eye[2];
    camera->upPoint[0] = camera->eye[0];
    camera->upPoint[1] = 512.0f;
}

/*
================
GA_CameraNone

A cameraFunc handler that leaves the camera as it is.
================
*/
void GA_CameraNone( s32 player, sceneCamera_t *camera ) {
}

/*
================
GA_CpuInput

Input of a player the game plays, by the lane's inputFunc step: sets the player up first, then moves the
character's aim and stance towards cpuAim and cpuStance, and presses after speed (doubled in
GA_InputSetThrow) frames or when the animation reaches the character's frame.
================
*/
s32 GA_CpuInput( gaPlayer_t *pl, s32 player ) {
    s16 wait = pl->character.speed;
    s16 longWait = wait * 2;
    s32 steps;

    steps = ( game_mode & 0xF ) == 3 ? 20 : 25;
    if ( pl->lane->inputFunc == GA_InputBeginTurn ) {
        if ( ( ( game_mode >> 4 ) & 3 ) == 2 && game_stage == 0 && ( game_players[player] & 0xF ) == 0 ) {
            GA_SetCpuThrow( pl, player );
        } else {
            GA_CpuSetup( pl, player );
        }
        return 0;
    } else if ( pl->lane->inputFunc == GA_InputAim ) {
        if ( FABS( pl->character.aim[0] ) >= FABS( pl->cpuAim ) ) {
            pl->character.aim[0] = pl->cpuAim;
            if ( pl->lane->timer++ < wait ) {
                return 0;
            }
            pl->lane->timer = 0;
            return 1;
        } else {
            pl->character.aim[0] += pl->cpuAim / steps;
        }
    } else if ( pl->lane->inputFunc == GA_InputStance ) {
        if ( FABS( pl->character.stance[0] ) >= FABS( pl->cpuStance ) ) {
            pl->character.stance[0] = pl->cpuStance;
            if ( pl->lane->timer++ >= wait ) {
                pl->lane->timer = 0;
                return 1;
            }
        } else {
            pl->character.stance[0] += pl->cpuStance / steps;
        }
    } else if ( pl->lane->inputFunc == GA_InputSetThrow ) {
        if ( pl->lane->timer++ < longWait ) {
            return 0;
        }
        pl->lane->timer = 0;
        return 1;
    } else if ( pl->lane->inputFunc == GA_InputSwing ) {
        if ( pl->obj->frame == pl->character.data->timingEndFrame ) {
            return 1;
        }
    }
    return 0;
}

/*
================
GA_CpuSetup

Set-up of a player the game plays: picks speed at random between the character's limits, takes the
GA_PickAimPin target with a random sideways error (bounded by the mode and save_data.difficulty), then
chooses cpuAim and cpuStance (where GA_CpuInput moves aim and stance) and the spin that
GA_AimSpin gives for them. A character whose maxSpin exceeds 12 tries a crossing set-up first; when
spin falls outside the character's range, a set-up from 30.48 to the side follows, and last one with spin 0.
================
*/
void GA_CpuSetup( gaPlayer_t *pl, s32 player ) {
    s32 side = pl->character.reverseSpin ? -1 : 1;
    s32 range = ( pl->character.maxSpeed - pl->character.minSpeed ) * 100.0f;
    s32 spread;
    s32 bias;
    f32 gutter;
    vec3_t target;
    vec3_t dir;
    vec3_t to;
    vec3_t from;

    pl->character.speed = RAND( range ) / 100.0f + pl->character.minSpeed;
    GA_PickAimPin( target, pl->lane->bodies, pl->lane->spots, pl->character.reverseSpin );
    if ( ( game_mode & 0xF ) == 3 || ( ( game_mode >> 4 ) & 3 ) == 1 ) {
        switch ( save_data.difficulty ) {
            case 0:
                spread = 32;
                bias = 16;
                break;
            case 1:
                spread = 6;
                bias = 3;
                break;
            case 2:
                spread = 2;
                bias = 1;
                break;
        }
    } else {
        switch ( save_data.difficulty ) {
            case 0:
                spread = 96;
                bias = 48;
                break;
            case 1:
                spread = 16;
                bias = 8;
                break;
            case 2:
                spread = 2;
                bias = 1;
                break;
        }
    }
    target[0] += ( spread != 0 ? RAND( spread ) * 100 / 100.0f : 0.0f ) - bias;

    if ( pl->character.maxSpin > 12.0 ) {
        target[0] -= side * 0.9;
        pl->cpuAim = side * 5.0;
        pl->cpuStance = side * -5.0;
        to[0] = pl->cpuAim;
        to[1] = pl->character.aim[1];
        to[2] = pl->character.aim[2];
        from[0] = pl->cpuStance;
        from[1] = pl->character.stance[1];
        from[2] = pl->character.stance[2];
        GA_VecDirection( dir, from, to );
        pl->character.spin = GA_AimSpin( target, dir, from[0], pl->character.speed );
        if ( ga_stage->floorHeight >= 0.0f && FABS( pl->character.spin ) <= FABS( pl->character.maxSpin ) ) {
            return;
        }
    }

    target[0] += side * 0.9;
    pl->cpuAim = side * 30.48;
    if ( ( side > 0 && target[0] >= pl->cpuAim ) || ( side < 0 && target[0] <= pl->cpuAim ) ) {
        gutter = FABS( target[2] - 730.0f );
        pl->cpuStance = target[0] - ( target[0] - pl->cpuAim ) * gutter / ( gutter - 395.0f );
        pl->character.spin = 0.0f;
    } else {
        pl->cpuStance = pl->cpuAim;
        to[0] = pl->cpuAim;
        to[1] = pl->character.aim[1];
        to[2] = pl->character.aim[2];
        from[0] = pl->cpuStance;
        from[1] = pl->character.stance[1];
        from[2] = pl->character.stance[2];
        GA_VecDirection( dir, from, to );
        pl->character.spin = GA_AimSpin( target, dir, from[0], pl->character.speed );
    }
    if ( ga_stage->floorHeight >= 0.0f && FABS( pl->character.spin ) <= FABS( pl->character.maxSpin ) ) {
        return;
    }

    target[0] += side * 2.0;
    pl->cpuStance = side * 30.48;
    gutter = FABS( target[2] - 730.0f );
    pl->cpuAim = target[0] + ( pl->cpuStance - target[0] ) * ( gutter - 395.0f ) / gutter;
    pl->character.spin = 0.0f;
}

/*
================
GA_SetCpuThrow

Gives the player the four values of the ga_cpuThrows row its current frame's setup selects.
================
*/
void GA_SetCpuThrow( gaPlayer_t *pl, s32 player ) {
    f32 *values = ga_cpuThrows[game_setup.frameSetups[game_frame[player]]];

    pl->cpuAim = values[0];
    pl->cpuStance = values[1];
    pl->character.speed = values[2];
    pl->character.spin = values[3];
}

/*
================
GA_DebugText

Debug text for the player: the stage's slide, the animation frame, speed and spin, the pin table (in the
modes that have one), and a value of the lane's current inputFunc step.
================
*/
// Each step's branch draws its own line: gcc's cross-jumping (after reload) merges the identical draws into one
// tail, and their uses of row and lane before that give those two the first call-saved registers.
void GA_DebugText( s32 player ) {
    gaPlayer_t *pl = &ga_players[player];
    u8 lane;
    s32 row;
    u8 text[40];
    vec3_t target;

    lane = pl->laneIndex;
    row = 14;
    sprintf( text, "SL[%8.4f]", ga_stage->slide );
    Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
    row++;
    sprintf( text, "FRM[%3d]", pl->obj->frame );
    Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
    row++;
    sprintf( text, "T[%6.2f]R[%6.2f]", pl->character.speed, pl->character.spin );
    Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
    row++;
    if ( ga_gameMode == GA_ScoreSetupGame || ga_gameMode == GA_ScorePar ) {
        sprintf( text, "TABLE[%d]", game_setup.frameSetups[game_frame[player]] );
        Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
        row++;
    }
    if ( pl->lane->inputFunc == GA_InputAim ) {
        sprintf( text, "ATX[%6.2f]", pl->character.aim[0] );
        Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
    } else if ( pl->lane->inputFunc == GA_InputStance ) {
        sprintf( text, "STX[%6.2f]", pl->character.stance[0] );
        Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
    } else if ( pl->lane->inputFunc == GA_InputSetThrow ) {
        if ( pl->port >= 0 ) {
            GA_PickAimPin( target, pl->lane->bodies, pl->lane->spots, pl->character.reverseSpin );
            sprintf( text, "TECH RO[%6.2f]",
                GA_AimSpin( target, pl->character.direction, pl->character.stance[0], pl->character.speed ) );
            Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
        }
    } else if ( pl->lane->inputFunc == GA_InputApproach || pl->lane->inputFunc == GA_InputSwing
        || pl->lane->inputFunc == GA_InputRelease ) {
        sprintf( text, "FR SIN[%8.4f]", sinf( pl->character.timingAngle ) );
        Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
    } else if ( pl->lane->inputFunc == GA_InputRoll || pl->lane->inputFunc == GA_InputGutter ) {
        sprintf( text, "NOW Z[%8.4f]", pl->lane->spots[0].pos[2] );
        Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
    } else if ( pl->lane->inputFunc == GA_InputReaction || pl->lane->inputFunc == GA_InputNextTurn ) {
        return;
    } else if ( pl->lane->inputFunc == GA_InputParkedRestart || pl->lane->inputFunc == GA_InputParked ) {
        sprintf( text, " WAIT... " );
        Txt_DrawString( &game_gfx, lane * 144 + 16, ( row + 2 ) * 8, text );
    }
}
