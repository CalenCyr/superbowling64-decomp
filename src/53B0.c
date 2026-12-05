/* 53B0.c -- the object list, created from parameter records. Originally obj.c (user ruling); ddd.c (5C10.c)
   follows it from Mtx_Translate. */

#include "common.h"
#include "libultra.h"
#include "libc.h"
#include "heap.h"
#include "hostio.h"
#include "object.h"
#include "ground.h"
#include "boot.h"
#include "filecache.h"
#include "input.h"
#include "game.h"
#include "overlay.h"
#include "sprite.h"
#include "dbgtext.h"
#include "files.h"

/*
================
Obj_ClearList

Empties the object list, without freeing its objects.
================
*/
void Obj_ClearList( void ) {
    obj_list.next = NULL;
    obj_list.priority = 0;
    cam_count = 0;
    cam_manual = 0;
    obj_frameStep = 1;
    Scene_InitPuffs();
}

/*
================
Obj_Create

Creates the object of params with its class and inserts it into the list, after the objects of the same or
a lower priority.
================
*/
void Obj_Create( objParams_t *params ) {
    objNode_t *obj;
    objNode_t *prev;

    obj = obj_classes[(u32)params->type].create( params );
    obj->update = obj_classes[(u32)params->type].update;
    obj->priority = params->priority;
    obj->type = params->type;
    for ( prev = &obj_list; prev->next != NULL; prev = prev->next ) {
        if ( prev->next->priority > (u32)params->priority ) {
            break;
        }
    }
    obj->next = prev->next;
    prev->next = obj;
}

/*
================
Obj_CreateAll

Creates the objects of the records params with classes, up to the first record of a negative type.
================
*/
void Obj_CreateAll( objClass_t *classes, objParams_t *params ) {
    s32 i;

    obj_classes = classes;
    obj_params = params;
    for ( i = 0; !( obj_params[i].type <= OBJ_PARAMS_END ); i++ ) {
        if ( obj_params[i].type != OBJ_PARAMS_SKIP ) {
            Obj_Create( &obj_params[i] );
        }
    }
    if ( obj_params[i].type == OBJ_PARAMS_END ) {
        obj_paramsEnded = TRUE;
    } else {
        obj_paramsEnded = FALSE;
    }
}

/*
================
Obj_Frame

Runs a frame of the object list: in the pvcode scene, C-down and C-up switch the cameras to manual and back, and
while manual the animations step only with C-right (forward) and C-left (back). Then updates every object, draws
the scene, and draws the images of the records of type OBJ_PARAMS_SKIP over it.
================
*/
void Obj_Frame( void ) {
    objNode_t *obj;
    s32 i;

    if ( cam_manual == FALSE && ( cont_allPressed & D_CBUTTONS ) && game_scene == SCENE_PVCODE ) {
        cam_manual = TRUE;
        obj_frameStep = 0;
    }
    if ( cam_manual == TRUE && ( cont_allPressed & U_CBUTTONS ) && game_scene == SCENE_PVCODE ) {
        cam_manual = FALSE;
        obj_frameStep = 1;
    }
    obj_frameStep = 1;
    if ( cam_manual == TRUE ) {
        obj_frameStep = 0;
        if ( cont_allHeld & R_CBUTTONS ) {
            obj_frameStep = 1;
        }
        if ( cont_allHeld & L_CBUTTONS ) {
            obj_frameStep = -1;
        }
    }
    Scene_ClearDrawList();
    for ( obj = &obj_list; obj->next != NULL; obj = obj->next ) {
        obj->next->update( obj->next + 1 );
    }
    Scene_Draw();
    Scene_DrawPuffs();
    Scene_BeginFrame();
    gDPSetAlphaCompare( game_gfx++, G_AC_THRESHOLD );
    gDPSetTexturePersp( game_gfx++, G_TP_NONE );
    gDPSetTextureLUT( game_gfx++, G_TT_RGBA16 );
    gDPSetPrimColor( game_gfx++, 0, 0, 255, 255, 255, 255 );
    draw_rdpMode = DRAW2D_FILL;
    for ( i = 0; !( obj_params[i].type <= OBJ_PARAMS_END ); i++ ) {
        if ( obj_params[i].type == OBJ_PARAMS_SKIP ) {
            Draw_ImageScaled( (u32)obj_params[i].priority, obj_params[i].args[0], obj_params[i].args[1],
                              (u32)obj_params[i].args[2], obj_params[i].args[3], obj_params[i].args[4] );
        }
    }
}

/*
================
Obj_Free

Removes obj from the list and frees it.
================
*/
void Obj_Free( objNode_t *obj ) {
    objNode_t *prev;

    prev = &obj_list;
    if ( obj_list.next == obj ) {
        obj_list.next = obj->next;
    } else {
        do {
            prev = prev->next;
        } while ( prev->next != obj );
        prev->next = obj->next;
    }
    Mem_Free( obj );
}

/*
================
Obj_FreeAll

Frees every object, and empties the list.
================
*/
void Obj_FreeAll( void ) {
    objNode_t *head;

    head = &obj_list;
    while ( TRUE ) {
        if ( head->next == NULL ) {
            break;
        }
        Obj_Free( head->next );
    }
    Obj_ClearList();
}

/*
================
Str_ParseFloat

Returns the decimal number str, with its fraction after a '.'.
================
*/
f32 Str_ParseFloat( u8 *str ) {
    f32 whole;
    f32 fraction;
    u8 *point;
    s32 scale;
    s32 digits;
    s32 i;

    whole = atoi( str );
    fraction = 0.0f;
    point = strchr( str, '.' );
    if ( point != NULL ) {
        point++;
        digits = strlen( point );
        scale = 1;
        for ( i = 0; i < digits; i++ ) {
            scale *= 10;
        }
        fraction = (f32)atoi( point ) / scale;
    }
    return whole + fraction;
}

/*
================
Host_ReadFileToObjBuf

Reads host file name into obj_hostFile.
================
*/
void Host_ReadFileToObjBuf( u8 *name ) {
    /* BUG: the read allows 0x8000 bytes, more than the buffer; a longer file overruns the bss after it */
    Host_LoadFile( name, obj_hostFile, 0x8000 );
}
