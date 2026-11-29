/*
hal_files.c -- the str files of the file cache, converted once when Cache_GetFile loads them

The ROM holds every file big-endian, with 32-bit offsets where the runtime types hold pointers. On the N64,
Cache_GetFile relocates the offsets in place (FILE_RELOC); here Port_ConvertFile reads the disk layouts of
port/include/port/disk.h and builds the runtime types the game uses (include/filecache.h, sprite.h), in native
byte order with host pointers. A runtime header wider than the disk one (pointers of 8 bytes) goes at the start
of a new heap block, followed by the file's disk bytes, which its pointers address; the block replaces the file in
cache_files, so Cache_Release frees both at once.

Which loads are images: every Cache_GetFile( id, FILE_RAW ) of the game loads an image file (Draw_Image,
Draw_ImageCopyPalette, Draw_ImageScaled, 7250's 0xB33, 12260, 13490, C650's puffs, 3D50's glyph sheet 0x9CE,
gscode's 0x960, gacode's animation, flicker and lane images); the other raw files (floor grids, BGM sequences)
are read with Str_ReadFile, not through the cache. So the load site identifies an image, and the converter
checks the header and size of each one (Hal_ConvertImage aborts on a file that is not an image).
*/

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>

#include "port/prelude.h"
#include "port/disk.h"
#include "archive.h"
#include "filecache.h"
#include "heap.h"
#include "object.h"
#include "sprite.h"
#include "game.h"

#define HAL_ALIGN16( n )    ( ( (n) + 15 ) & ~(u32)15 )

/* the runtime types that keep the disk layout, converted in place */
_Static_assert( sizeof( fileImage_t ) - 4 == offsetof( fileImage_disk_t, data ), "fileImage_t layout" );
_Static_assert( offsetof( fileType1Part_t, refs ) == offsetof( fileType1Part_disk_t, refs ), "part layout" );
_Static_assert( sizeof( Vtx ) == sizeof( vtx_disk_t ), "Vtx layout" );
_Static_assert( offsetof( fileRefB_t, scroll ) == offsetof( fileRefB_disk_t, scroll ), "material layout" );

/* ===== Byte order ===== */

static u32 Hal_Be32( const void *p ) {
    const u8 *b = p;

    return ( (u32)b[0] << 24 ) | ( (u32)b[1] << 16 ) | ( (u32)b[2] << 8 ) | b[3];
}

static u16 Hal_Be16( const void *p ) {
    const u8 *b = p;

    return (u16)( ( b[0] << 8 ) | b[1] );
}

static f32 Hal_BeF32( const void *p ) {
    u32 w = Hal_Be32( p );
    f32 f;

    __builtin_memcpy( &f, &w, sizeof( f ) );
    return f;
}

/* count big-endian words at p to host order, in place */
static void Hal_Swap32( void *p, u32 count ) {
    u32 *w = p;
    u32 i;

    for ( i = 0; i < count; i++ ) {
        w[i] = Hal_Be32( &w[i] );
    }
}

static void Hal_Swap16( void *p, u32 count ) {
    u16 *h = p;
    u32 i;

    for ( i = 0; i < count; i++ ) {
        h[i] = Hal_Be16( &h[i] );
    }
}

static void Hal_Fail( s16 index, const char *what, u32 value ) {
    fprintf( stderr, "hal_files: file 0x%X: %s (0x%X)\n", index, what, value );
    abort();
}

/* offset off, with need bytes after it, inside a file of size bytes */
static void Hal_Check( s16 index, u32 off, u32 need, u32 size, const char *what ) {
    if ( off > size || need > size - off ) {
        Hal_Fail( index, what, off );
    }
}

/*
Moves file index into a new block of headSize bytes, then its size bytes of disk data; returns the disk data.
The file is copied out and freed first, so that the first-fit heap usually puts the block where the file was.
*/
static u8 *Hal_Rebuild( s16 index, u32 headSize, u32 size ) {
    u8 *copy = malloc( size );
    u8 *block;

    if ( copy == NULL ) {
        Hal_Fail( index, "out of host memory", size );
    }
    __builtin_memcpy( copy, cache_files[index].data, size );
    Mem_Free( cache_files[index].data );
    block = Mem_Alloc( headSize + size );
    __builtin_memcpy( block + headSize, copy, size );
    free( copy );
    cache_files[index].data = block;
    return block + headSize;
}

/* ===== Images ===== */

/* An image in place (its header words and palette to host order); size bytes from the image to the file's end. */
static void Hal_ConvertImage( s16 index, void *data, u32 size ) {
    fileImage_disk_t *disk = data;
    fileImage_t *image = data;
    u32 type, width, height, colours = 0, pixels = 0;

    Hal_Check( index, 0, offsetof( fileImage_disk_t, data ), size, "image header past the end" );
    type = Hal_Be32( &disk->type );
    width = Hal_Be32( &disk->width );
    height = Hal_Be32( &disk->height );
    if ( type == IMAGE_CI4 ) {
        colours = 16;
        pixels = ( width * height + 1 ) / 2;
    } else if ( type == IMAGE_CI8 ) {
        colours = 256;
        pixels = width * height;
    } else {
        Hal_Fail( index, "not a CI4 or CI8 image", type );
    }
    if ( width == 0 || width >= 1024 || height == 0 || height >= 1024 || Hal_Be32( &disk->unk_0C ) != 0 ) {
        Hal_Fail( index, "image header out of range", width << 16 | height );
    }
    Hal_Check( index, offsetof( fileImage_disk_t, data ), colours * 2 + pixels, size, "image past the end" );
    image->type = type;
    image->width = width;
    image->height = height;
    image->unk_0C = 0;
    Hal_Swap16( image->data, colours );
    hal_log( "hal_files: file 0x%X: image %s %ux%u\n", index, type == IMAGE_CI4 ? "CI4" : "CI8", width, height );
}

/* ===== FILE_TYPE1: models, meshes and materials ===== */

/*
Obj_ConvertModel's conversion for the port: on the N64 it rewrites the 8-byte model commands in place into the Gfx
they stand for, but a Gfx is 16 bytes here, so the list goes to gfx, which the mesh's block holds, from the
commands at cmds. The command semantics are Obj_ConvertModel's (src/53B0.c), which the native build still
compiles but never calls.
*/
static void Hal_ConvertModelCmds( Gfx *gfx, const u8 *cmds ) {
    const u8 *cmd;
    s32 end = 0;

    do {
        cmd = cmds;
        cmds += 8;
        switch ( cmd[0] ) {
        case MDLCMD_END:
            gSPEndDisplayList( gfx++ );
            end = -1;
            break;
        case MDLCMD_TRI1:
            gSP1Triangle( gfx++, cmd[1], cmd[2], cmd[3], cmd[4] );
            break;
        case MDLCMD_TRI2:
            gSP2Triangles( gfx++, cmd[1], cmd[2], cmd[3], cmd[7] & 0xF, cmd[4], cmd[5], cmd[6], cmd[7] >> 4 );
            break;
        case MDLCMD_VTX_ST:
            gSPModifyVertex( gfx++, cmd[1], G_MWO_POINT_ST, Hal_Be32( &cmd[2] ) );
            break;
        }
    } while ( end != -1 );
}

/* mesh file index, just loaded by Cache_LoadFile: Vtx to host order, the model commands to a Gfx list */
static void Hal_ConvertMesh( s16 index ) {
    u32 size = STR_FILE( index, STR_FILE_RAWSIZE );
    fileRefA_disk_t *disk = cache_files[index].data;
    u32 numVerts, offVerts, offCmds, numCmds, headSize, i;
    fileRefA_t *mesh;
    vtx_disk_t *verts;
    u8 *data;

    Hal_Check( index, 0, sizeof( fileRefA_disk_t ), size, "mesh header past the end" );
    numVerts = Hal_Be16( &disk->numVerts );
    offVerts = Hal_Be32( &disk->offVerts );
    offCmds = Hal_Be32( &disk->offCmds );
    Hal_Check( index, offVerts, numVerts * sizeof( vtx_disk_t ), size, "mesh vertices past the end" );
    for ( numCmds = 1;; numCmds++ ) {
        Hal_Check( index, offCmds + ( numCmds - 1 ) * 8, 8, size, "mesh commands without an end" );
        if ( ( (u8 *)disk )[offCmds + ( numCmds - 1 ) * 8] == MDLCMD_END ) {
            break;
        }
    }
    headSize = HAL_ALIGN16( sizeof( fileRefA_t ) ) + numCmds * sizeof( Gfx );
    data = Hal_Rebuild( index, headSize, size );
    mesh = cache_files[index].data;
    mesh->numVerts = numVerts;
    mesh->unk_02[0] = data[2];
    mesh->unk_02[1] = data[3];
    mesh->verts = data + offVerts;
    mesh->cmds = (Gfx *)( (u8 *)mesh + HAL_ALIGN16( sizeof( fileRefA_t ) ) );
    verts = mesh->verts;
    for ( i = 0; i < numVerts; i++ ) {
        Hal_Swap16( &verts[i], 8 - 2 );     /* ob[3], flag, tc[2]; then the cn bytes */
    }
    Hal_ConvertModelCmds( mesh->cmds, data + offCmds );
}

/* material file index, just loaded: its palettes and 16-bit texels to host order */
static void Hal_ConvertMaterial( s16 index ) {
    u32 size = STR_FILE( index, STR_FILE_RAWSIZE );
    fileRefB_disk_t *disk = cache_files[index].data;
    u32 offPalette, offTexels, texels;
    fileRefB_t *mat;
    u8 *data;

    Hal_Check( index, 0, sizeof( fileRefB_disk_t ), size, "material header past the end" );
    offPalette = Hal_Be32( &disk->offPalette );
    offTexels = Hal_Be32( &disk->offTexels );
    data = Hal_Rebuild( index, HAL_ALIGN16( sizeof( fileRefB_t ) ), size );
    disk = (fileRefB_disk_t *)data;
    mat = cache_files[index].data;
    mat->flags = Hal_Be32( &disk->flags );
    __builtin_memcpy( &mat->prim, disk->bytes04, sizeof( disk->bytes04 ) );
    mat->scroll[0] = Hal_Be16( &disk->scroll[0] );
    mat->scroll[1] = Hal_Be16( &disk->scroll[1] );
    __builtin_memcpy( mat->unk_28, disk->unk_28, sizeof( disk->unk_28 ) );
    Hal_Check( index, offPalette, 0, size, "material palette past the end" );
    Hal_Check( index, offTexels, 0, size, "material texels past the end" );
    mat->palette = data + offPalette;
    mat->texels = data + offTexels;
    /*
    R36: the original relocates palette2 and texels2 from the already relocated palette and texels
    (FILE_RELOC( refB, refB->palette )), which gives no address in the file. No material of the ROM sets
    MAT_TEXTURE2, the only reader of the two, so they stay NULL here.
    */
    mat->palette2 = NULL;
    mat->texels2 = NULL;
    if ( mat->flags & MAT_TEXTURE2 ) {
        Hal_Fail( index, "material with a second texture", mat->flags );
    }
    if ( mat->fmt == MAT_CI4 || mat->fmt == MAT_CI8 ) {
        u32 colours = mat->fmt == MAT_CI4 ? 16 : 256;

        Hal_Check( index, offPalette, colours * 2, size, "material palette past the end" );
        Hal_Swap16( mat->palette, colours );
    } else if ( mat->fmt == MAT_RGBA16 ) {
        texels = (u32)mat->width * mat->height;
        Hal_Check( index, offTexels, texels * 2, size, "material texels past the end" );
        Hal_Swap16( mat->texels, texels );
    }
}

static void Hal_ConvertModel( s16 index ) {
    u32 size = STR_FILE( index, STR_FILE_RAWSIZE );
    fileType1_disk_t *disk = cache_files[index].data;
    fileType1_t *model;
    u32 numParts, i;
    s32 j;
    u8 *data;

    Hal_Check( index, 0, offsetof( fileType1_disk_t, offParts ), size, "model header past the end" );
    numParts = Hal_Be32( &disk->numParts );
    Hal_Check( index, offsetof( fileType1_disk_t, offParts ), numParts * 4, size, "model parts past the end" );
    data = Hal_Rebuild( index, HAL_ALIGN16( offsetof( fileType1_t, parts ) + numParts * sizeof( void * ) ), size );
    disk = (fileType1_disk_t *)data;
    model = cache_files[index].data;
    model->numParts = numParts;
    Hal_Check( index, Hal_Be32( &disk->off04 ), 0, size, "model unk_04 past the end" );
    model->unk_04 = data + Hal_Be32( &disk->off04 );
    for ( i = 0; i < numParts; i++ ) {
        u32 off = Hal_Be32( &disk->offParts[i] );
        fileType1Part_t *part;
        s32 numRefs;

        Hal_Check( index, off, offsetof( fileType1Part_disk_t, refs ), size, "model part past the end" );
        part = (fileType1Part_t *)( data + off );
        numRefs = (s16)Hal_Be16( &( (fileType1Part_disk_t *)part )->numRefs );
        Hal_Check( index, off + offsetof( fileType1Part_disk_t, refs ), numRefs * 4, size, "part refs past the end" );
        Hal_Swap32( part, offsetof( fileType1Part_disk_t, layer ) / 4 );    /* flags to scale */
        Hal_Swap16( &part->layer, 2 + numRefs * 2 );                         /* layer, numRefs, the refs */
        model->parts[i] = part;
    }
    /* the meshes and materials the parts name, as Cache_GetFile loads them: each once */
    for ( i = 0; i < numParts; i++ ) {
        for ( j = 0; j < model->parts[i]->numRefs; j++ ) {
            if ( cache_files[model->parts[i]->refs[j].mesh].refCount == 0 ) {
                Cache_LoadFile( model->parts[i]->refs[j].mesh );
                Hal_ConvertMesh( model->parts[i]->refs[j].mesh );
            }
            if ( cache_files[model->parts[i]->refs[j].material].refCount == 0 ) {
                Cache_LoadFile( model->parts[i]->refs[j].material );
                Hal_ConvertMaterial( model->parts[i]->refs[j].material );
            }
        }
    }
    hal_log( "hal_files: file 0x%X: model, %u parts\n", index, numParts );
}

/* ===== FILE_TYPE2: animations ===== */

static void Hal_ConvertAnim( s16 index ) {
    u32 size = STR_FILE( index, STR_FILE_RAWSIZE );
    fileType2_disk_t *disk = cache_files[index].data;
    u32 offMasks, offData;
    fileType2_t *anim;
    u8 *data;

    Hal_Check( index, 0, sizeof( fileType2_disk_t ), size, "animation header past the end" );
    offMasks = Hal_Be32( &disk->offMasks );
    offData = Hal_Be32( &disk->offData );
    if ( offMasks < sizeof( fileType2_disk_t ) || offData < offMasks || offData > size || ( offData & 3 ) ) {
        Hal_Fail( index, "animation offsets", offData );
    }
    data = Hal_Rebuild( index, HAL_ALIGN16( sizeof( fileType2_t ) ), size );
    disk = (fileType2_disk_t *)data;
    anim = cache_files[index].data;
    anim->numFrames = Hal_Be32( &disk->numFrames );
    __builtin_memcpy( anim->unk_04, disk->unk_04, sizeof( disk->unk_04 ) );
    anim->numJoints = Hal_Be32( &disk->numJoints );
    anim->frameSize = Hal_Be32( &disk->frameSize );
    anim->masks = (u16 *)( data + offMasks );
    anim->data = (f32 *)( data + offData );
    if ( ( offData - offMasks ) / 2 < anim->numJoints ) {
        Hal_Fail( index, "animation masks", anim->numJoints );
    }
    Hal_Swap16( anim->masks, ( offData - offMasks ) / 2 );
    Hal_Swap32( anim->data, ( size - offData ) / 4 );
    hal_log( "hal_files: file 0x%X: animation, %u frames, %u joints\n", index, anim->numFrames, anim->numJoints );
}

/* ===== FILE_TYPE3: camera paths ===== */

static void Hal_ConvertCameraPath( s16 index ) {
    u32 size = STR_FILE( index, STR_FILE_RAWSIZE );
    fileType3_disk_t *disk = cache_files[index].data;
    u32 offFrames, offLight, offImage, i;
    fileType3_t *path;
    u8 *data;

    Hal_Check( index, 0, sizeof( fileType3_disk_t ), size, "camera path header past the end" );
    offFrames = Hal_Be32( &disk->offFrames );
    offLight = Hal_Be32( &disk->offLight );
    offImage = Hal_Be32( &disk->offImage );
    if ( offFrames < sizeof( fileType3_disk_t ) || offLight < offFrames || ( offFrames & 3 ) ) {
        Hal_Fail( index, "camera path offsets", offLight );
    }
    Hal_Check( index, offLight, sizeof( Lights1 ), size, "camera path light past the end" );
    Hal_Check( index, offImage, 0, size, "camera path image past the end" );
    data = Hal_Rebuild( index, HAL_ALIGN16( sizeof( fileType3_t ) ), size );
    disk = (fileType3_disk_t *)data;
    path = cache_files[index].data;
    path->numFrames = Hal_Be32( &disk->numFrames );
    __builtin_memcpy( path->unk_04, disk->unk_04, sizeof( disk->unk_04 ) );
    path->fovy = Hal_BeF32( &disk->fovy );
    path->frameSize = Hal_Be16( &disk->frameSize );
    __builtin_memcpy( path->unk_0E, disk->unk_0E, sizeof( disk->unk_0E ) );
    path->eyeMask = Hal_Be16( &disk->eyeMask );
    path->upPointMask = Hal_Be16( &disk->upPointMask );
    for ( i = 0; i < 3; i++ ) {
        path->at[i] = Hal_BeF32( &disk->at[i] );
        path->eye[i] = Hal_BeF32( &disk->eye[i] );
        path->upPoint[i] = Hal_BeF32( &disk->upPoint[i] );
    }
    path->flags = Hal_Be32( &disk->flags );
    path->fogColor = Hal_Be32( &disk->fogColor );
    path->fogFar = Hal_Be16( &disk->fogFar );
    path->fogNear = Hal_Be16( &disk->fogNear );
    path->clearColor = Hal_Be32( &disk->clearColor );
    path->frames = (f32 *)( data + offFrames );
    path->light = (Lights1 *)( data + offLight );       /* bytes only */
    path->unk_50 = data + offImage;
    if ( (u64)path->numFrames * path->frameSize * 4 > offLight - offFrames ) {
        Hal_Fail( index, "camera path frames overlap the light", path->numFrames );
    }
    Hal_Swap32( path->frames, ( offLight - offFrames ) / 4 );
    if ( path->flags & FILE3_IMAGE ) {
        Hal_ConvertImage( index, path->unk_50, size - offImage );
    }
    hal_log( "hal_files: file 0x%X: camera path, %u frames\n", index, path->numFrames );
}

/* ===== Cache_GetFile ===== */

void Port_ConvertFile( s16 index, s16 type ) {
    switch ( type ) {
    case FILE_RAW:
        Hal_ConvertImage( index, cache_files[index].data, STR_FILE( index, STR_FILE_RAWSIZE ) );
        break;
    case FILE_TYPE1:
        Hal_ConvertModel( index );
        break;
    case FILE_TYPE2:
        Hal_ConvertAnim( index );
        break;
    case FILE_TYPE3:
        Hal_ConvertCameraPath( index );
        break;
    default:
        Hal_Fail( index, "unknown file type", type );
    }
}

/* ===== Str_ReadFile's other loads ===== */

void Port_ConvertFloorGrid( void *grid, u32 size ) {
    floorGrid_t *g = grid;

    if ( size > sizeof( floorGrid_t ) || size < offsetof( floorGrid_t, heights ) ) {
        Hal_Fail( -1, "floor grid size", size );
    }
    Hal_Swap16( grid, size / 2 );
    if ( offsetof( floorGrid_t, heights ) + (u32)g->numX * g->numZ * 2 > size ) {
        Hal_Fail( -1, "floor grid points past the end", g->numX << 16 | g->numZ );
    }
    hal_log( "hal_files: floor grid %ux%u points\n", g->numX, g->numZ );
}
