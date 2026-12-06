/* BEF0.c -- reference-counted cache of the files of the str segment, by file index. Originally res.c (JP's
   assert() names it), whose line numbers this layout keeps up to Cache_ReleaseData's assert, line 114 (R23). */

#include "object.h"
#include "archive.h"
#include "filecache.h"
#include "heap.h"
#include "hostio.h"
#include <assert.h>

static u8 D_8005C1A0[2][24] = {             /* unreferenced */
    { 0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 6, 15, 6, 6, 7, 0, 7, 15, 0, 0 },
    { 0, 1, 2, 3, 4, 5, 0, 0, 0, 0, 0, 0, 0, 6, 6, 7, 0, 0, 0, 0, 0, 0, 0, 0 },
};

/* ===== Cache_Clear ===== empties the cache, without freeing what it holds */
void Cache_Clear( void ) {
    s32 i;
    for ( i = FILECACHE_SIZE - 1; i >= 0; i-- ) {
        cache_files[i].refCount = 0;
    }
}

/* ===== Cache_LoadFile ===== allocates and loads file index, from the host when host files are on, one reference */
inline void Cache_LoadFile( s16 index ) {
    u8 name[0x18];
    u32 size;
    void *data;
    if ( cache_hostMode && cache_hostFiles ) {
        sprintf( name, "data.%4.4d", index );
        size = Host_GetFileSize( name );
    } else {
        size = STR_FILE( index, STR_FILE_RAWSIZE );
    }
    data = Mem_Alloc( size );
    cache_files[index].refCount = 1;
    cache_files[index].data = data;
    if ( cache_hostMode && cache_hostFiles ) {
        Host_ReadFile( data );
    } else {
        Str_ReadFile( index, data );
    }
}

/* ===== Cache_GetFile ===== returns file index; one not in the cache is loaded and relocated by type */
void *Cache_GetFile( s16 index, s16 type ) {
    fileType1_t *file1;
    fileRefA_t *refA;
    fileRefB_t *refB;
    fileType2_t *file2;
    fileType3_t *file3;
    u32 i;
    s32 j;
    if ( cache_files[index].refCount != 0 ) {
        return cache_files[index].data;
    }
    Cache_LoadFile( index );
#ifdef TARGET_NATIVE
    Port_ConvertFile( index, type );    /* to the runtime types, native order, host pointers (port/game/hal_files.c) */
#else
    switch ( type ) {
    case FILE_TYPE1:
        file1 = cache_files[index].data;
        file1->unk_04 = FILE_RELOC( file1, file1->unk_04 );
        for ( i = 0; i < file1->numParts; i++ ) {
            file1->parts[i] = FILE_RELOC( file1, file1->parts[i] );
            for ( j = 0; j < file1->parts[i]->numRefs; j++ ) {
                if ( cache_files[file1->parts[i]->refs[j].mesh].refCount == 0 ) {
                    Cache_LoadFile( file1->parts[i]->refs[j].mesh );
                    refA = cache_files[file1->parts[i]->refs[j].mesh].data;
                    refA->verts = FILE_RELOC( refA, refA->verts );
                    refA->cmds = FILE_RELOC( refA, refA->cmds );
                    Obj_ConvertModel( refA->cmds );
                }
                if ( cache_files[file1->parts[i]->refs[j].material].refCount == 0 ) {
                    Cache_LoadFile( file1->parts[i]->refs[j].material );
                    refB = cache_files[file1->parts[i]->refs[j].material].data;
                    refB->palette = FILE_RELOC( refB, refB->palette );
                    refB->texels = FILE_RELOC( refB, refB->texels );
                    refB->palette2 = FILE_RELOC( refB, refB->palette );
                    refB->texels2 = FILE_RELOC( refB, refB->texels );
                }
            }
        }
        break;
    case FILE_TYPE2:
        file2 = cache_files[index].data;
        file2->masks = FILE_RELOC( file2, file2->masks );
        file2->data = FILE_RELOC( file2, file2->data );
        break;
    case FILE_TYPE3:
        file3 = cache_files[index].data;
        file3->frames = FILE_RELOC( file3, file3->frames );
        file3->light = FILE_RELOC( file3, file3->light );
        file3->image = FILE_RELOC( file3, file3->image );
        break;
    }
#endif
    return cache_files[index].data;
}

/* ===== Cache_ReleaseData ===== drops a reference to the cached file at data, freeing it with the last one.
   R36: JP's assert fails whenever this call frees nothing (data not cached, or still referenced). */
void Cache_ReleaseData( void *data ) {
    s32 i;
    for ( i = 0; i < FILECACHE_SIZE; i++ ) {
        if ( cache_files[i].data == data ) {
            if ( --cache_files[i].refCount == 0 ) {
                Mem_Free( cache_files[i].data );
                return;
            }
        }
    }
    assert( FALSE );
}

/* ===== Cache_Release ===== drops a reference to file index; frees it with the last one */
void Cache_Release( index )
s16 index;
{
    if ( --cache_files[index].refCount == 0 ) {
        Mem_Free( cache_files[index].data );
    }
}

/* ===== Cache_FreeBelow ===== frees the cached files below index count */
void Cache_FreeBelow( s16 count ) {
    s32 i;
    for ( i = 0; i < count; i++ ) {
        if ( cache_files[i].refCount != 0 ) {
            Mem_Free( cache_files[i].data );
            cache_files[i].refCount = 0;
        }
    }
}
