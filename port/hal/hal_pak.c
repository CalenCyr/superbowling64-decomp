/*
hal_pak.c -- libultra's Controller Pak calls (osPfs*), over one file per controller port

The port's Controller Pak holds one note, the game's own (the identity in cont_noteCompany, cont_noteGameCode,
cont_noteGameName and cont_noteExtName, NBWE), and the note is a file: <dir>/NBWE-port<n>.bin, exactly the note's
0x100 bytes, the game's saveData_t in the cartridge's big-endian layout. <dir> is SB64_SAVES, or saves/ in the data
folder (settings.c's Cfg_DataDir: the game's folder, or the per-user one when that is not writable). No pak image, directory or inode
table is modelled: each call gives the game the result it would give for that pak.

  - The pak is in port n's controller while hal_input.c says so (hal_pak_inserted; with pak_mode = both, beside
    the port's Rumble Pak); otherwise every call reports PFS_ERR_NOPACK, and a pak swapped since osPfsInitPak
    reports PFS_ERR_NEW_PACK. The pak's id is fixed per port, so the game's check that the pak it loaded from is
    the one it saves to (save_pakId) holds across runs.
  - The note exists while its file does. A file of another size is a damaged pak: osPfsInitPak reports
    PFS_ERR_ID_FATAL, which sends the game to its repair prompt; osPfsRepairId moves the file aside to
    NBWE-port<n>.bin.damaged, which leaves the pak empty, as a repair drops a broken note.
  - The note's data is checked by the game itself (Save_Checksum), so a file of the right size with bad bytes
    reads back as it is and the game reports the data damaged.
  - A write goes to NBWE-port<n>.bin.tmp, flushed to the disk, then renamed over the note, so the file is always
    either the old note or the new one. Each call completes within the game thread's turn (the threads are the
    scheduler's coroutines, hal_os.c), so a quit, taken between turns, never meets a write half done.
  - A new note is two requests some frames apart (Cont_Thread): osPfsAllocateFile makes it, all zeros, and
    osPfsReadWriteFile then writes the save. Until that write, hal_pak_busy holds a quit back (hal_os.c), so that
    quitting while the game creates its note does not leave an empty one, which the game would find damaged.
  - osPfsNumFiles and osPfsFreeBlocks report a 16-note pak of 123 free pages less the note's.
*/

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <SDL3/SDL.h>

/* the host's errno, before prelude.h renames the name for the game's libkmc */
static int Hal_NoFile( void ) {
    return errno == ENOENT;
}

static const char *Hal_ErrorText( void ) {
    return strerror( errno );
}

#undef errno
#include "port/prelude.h"
#include "port/disk.h"
#include "boot.h"
#include "input.h"
#include "port/settings.h"

/* this file's string calls are the host's (prelude.h renames them for the game) */
#undef memcmp
#undef memcpy
#undef memset
#undef strlen

#define HAL_PAK_NOTES       16          /* notes a pak's directory holds */
#define HAL_PAK_PAGES       123         /* pages free on an empty pak */
#define HAL_PAK_PAGE        0x100       /* bytes a page */
#define HAL_NOTE_SIZE       0x100       /* the game's note: one saveData_t */

/* the note's file is the struct as the cartridge holds it: the same offsets, big-endian */
_Static_assert( sizeof( saveData_t ) == HAL_NOTE_SIZE, "the note is one saveData_t" );
_Static_assert( sizeof( playerRecord_t ) == 0x1C && offsetof( saveData_t, records ) == 0x08 &&
                offsetof( playerRecord_t, total ) == 0x0E && offsetof( saveData_t, difficulty ) == 0x78,
                "saveData_t has the cartridge's offsets" );

typedef enum {
    HAL_NOTE_NONE,          /* no file */
    HAL_NOTE_OK,            /* a file of the note's size */
    HAL_NOTE_DAMAGED        /* a file of another size, or one that cannot be read */
} halNote_t;

static u32 hal_pakInitGeneration[MAXCONTROLLERS];  /* hal_pak_generation at the port's last osPfsInitPak */
static u32 hal_pakNewNote;                          /* bit per port whose note was allocated and not yet written */

s32 hal_pak_busy( void ) {
    return hal_pakNewNote != 0;
}

/* ===== The note's file ===== */

static const char *Hal_SaveDir( void ) {
    static char dir[1024];

    if ( dir[0] == '\0' ) {
        const char *env = getenv( "SB64_SAVES" );

        if ( env != NULL && env[0] != '\0' ) {
            SDL_snprintf( dir, sizeof( dir ), "%s%s", env, env[strlen( env ) - 1] == '/' ? "" : "/" );
        } else if ( Cfg_DataDir( NULL, dir, (int)sizeof( dir ) - 8 ) ) {
            SDL_strlcat( dir, "saves/", sizeof( dir ) );
        } else {
            SDL_snprintf( dir, sizeof( dir ), "saves/" );
        }
        hal_log( "hal_pak: notes in %s\n", dir );
    }
    return dir;
}

/* path of port's note file, with suffix ("", ".tmp", ".damaged") */
static void Hal_NotePath( s32 port, const char *suffix, char *path, size_t size ) {
    u32 code = *port_game->noteGameCode;

    SDL_snprintf( path, size, "%s%c%c%c%c-port%d.bin%s", Hal_SaveDir(), (char)( code >> 24 ), (char)( code >> 16 ),
                  (char)( code >> 8 ), (char)code, port + 1, suffix );
}

/* reads port's note into disk (HAL_NOTE_SIZE bytes, cartridge layout) when it is HAL_NOTE_OK */
static halNote_t Hal_ReadNote( s32 port, u8 *disk ) {
    char path[1100];
    FILE *f;
    size_t n;
    u8 extra;

    Hal_NotePath( port, "", path, sizeof( path ) );
    if ( ( f = fopen( path, "rb" ) ) == NULL ) {
        return Hal_NoFile() ? HAL_NOTE_NONE : HAL_NOTE_DAMAGED;
    }
    n = fread( disk, 1, HAL_NOTE_SIZE, f );
    if ( n == HAL_NOTE_SIZE && fread( &extra, 1, 1, f ) == 0 && !ferror( f ) ) {
        fclose( f );
        return HAL_NOTE_OK;
    }
    fclose( f );
    hal_log( "hal_pak: %s is damaged (not %d bytes)\n", path, HAL_NOTE_SIZE );
    return HAL_NOTE_DAMAGED;
}

static s32 Hal_Replace( const char *from, const char *to ) {
#ifdef _WIN32
    return MoveFileExA( from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) ? 0 : -1;
#else
    return rename( from, to );
#endif
}

/* writes port's note from disk atomically: a temporary file, flushed, renamed over the note; 0 on success */
static s32 Hal_WriteNote( s32 port, const u8 *disk ) {
    char path[1100], tmp[1100];
    FILE *f;
    s32 ok;

    if ( !SDL_CreateDirectory( Hal_SaveDir() ) ) {
        hal_print( "sb64: cannot create %s: %s\n", Hal_SaveDir(), SDL_GetError() );
        return -1;
    }
    Hal_NotePath( port, "", path, sizeof( path ) );
    Hal_NotePath( port, ".tmp", tmp, sizeof( tmp ) );
    if ( ( f = fopen( tmp, "wb" ) ) == NULL ) {
        hal_print( "sb64: cannot write %s: %s\n", tmp, Hal_ErrorText() );
        return -1;
    }
    ok = fwrite( disk, 1, HAL_NOTE_SIZE, f ) == HAL_NOTE_SIZE && fflush( f ) == 0;
#ifdef _WIN32
    ok = ok && _commit( _fileno( f ) ) == 0;
#else
    ok = ok && fsync( fileno( f ) ) == 0;
#endif
    ok = fclose( f ) == 0 && ok;
    if ( !ok || Hal_Replace( tmp, path ) != 0 ) {
        hal_print( "sb64: cannot write %s: %s\n", path, Hal_ErrorText() );
        remove( tmp );
        return -1;
    }
    hal_log( "hal_pak: wrote %s\n", path );
    return 0;
}

/* the note's bytes between the cartridge's big-endian layout and the host's saveData_t; the same swap both ways */
static void Hal_SwapNote( saveData_t *save ) {
    s32 i;

    Disk_Swap32( &save->checksum, 1 );
    Disk_Swap32( &save->unlocks, 1 );
    for ( i = 0; i < 4; i++ ) {
        playerRecord_t *rec = &save->records[i];

        Disk_Swap16( rec->name, 6 );
        Disk_Swap16( &rec->total, 1 );
        Disk_Swap16( &rec->high, 1 );
        Disk_Swap16( &rec->low, 1 );
        Disk_Swap16( &rec->strikes, 1 );
        Disk_Swap16( &rec->spares, 1 );
        Disk_Swap16( &rec->splits, 1 );
    }
}

/* ===== The pak ===== */

/* the pak in pfs's port, initialised since its last change: 0, or the call's error */
static s32 Hal_CheckPak( OSPfs *pfs ) {
    s32 port = pfs->channel;

    if ( port < 0 || port >= MAXCONTROLLERS || !( pfs->status & PFS_INITIALIZED ) ) {
        return PFS_ERR_INVALID;
    }
    if ( !( hal_pak_inserted( port ) & HAL_PAK_CONTROLLER ) ) {
        return PFS_ERR_NOPACK;
    }
    if ( hal_pak_generation( port ) != hal_pakInitGeneration[port] ) {
        return PFS_ERR_NEW_PACK;
    }
    return 0;
}

/* whether a directory entry names the game's note */
static s32 Hal_IsGameNote( u16 company_code, u32 game_code, const u8 *game_name, const u8 *ext_name ) {
    return company_code == *port_game->noteCompany && game_code == *port_game->noteGameCode &&
           memcmp( game_name, *port_game->noteGameName, sizeof( *port_game->noteGameName ) ) == 0 &&
           memcmp( ext_name, *port_game->noteExtName, sizeof( *port_game->noteExtName ) ) == 0;
}

s32 osPfsInitPak( OSMesgQueue *queue, OSPfs *pfs, s32 channel ) {
    u8 disk[HAL_NOTE_SIZE];
    s32 pak;

    memset( pfs, 0, sizeof( *pfs ) );
    pfs->queue = queue;
    pfs->channel = channel;
    if ( channel < 0 || channel >= MAXCONTROLLERS ) {
        return PFS_ERR_INVALID;
    }
    pak = hal_pak_inserted( channel );
    if ( !( pak & HAL_PAK_CONTROLLER ) ) {
        return pak & HAL_PAK_RUMBLE ? PFS_ERR_DEVICE : PFS_ERR_NOPACK;
    }
    hal_pakInitGeneration[channel] = hal_pak_generation( channel );
    if ( Hal_ReadNote( channel, disk ) == HAL_NOTE_DAMAGED ) {
        return PFS_ERR_ID_FATAL;
    }
    /* the pak's id: fixed per port, so the pak a save was loaded from is the one found at the next save */
    SDL_snprintf( (char *)pfs->id, sizeof( pfs->id ), "sb64 Controller Pak, port %d", channel + 1 );
    pfs->status = PFS_INITIALIZED;
    pfs->dir_size = HAL_PAK_NOTES;
    pfs->banks = 1;
    return 0;
}

s32 osPfsRepairId( OSPfs *pfs ) {
    char path[1100], damaged[1100];
    u8 disk[HAL_NOTE_SIZE];
    s32 port = pfs->channel;

    if ( port < 0 || port >= MAXCONTROLLERS ) {
        return PFS_ERR_INVALID;
    }
    if ( !( hal_pak_inserted( port ) & HAL_PAK_CONTROLLER ) ) {
        return PFS_ERR_NOPACK;
    }
    if ( Hal_ReadNote( port, disk ) == HAL_NOTE_DAMAGED ) {
        Hal_NotePath( port, "", path, sizeof( path ) );
        Hal_NotePath( port, ".damaged", damaged, sizeof( damaged ) );
        if ( Hal_Replace( path, damaged ) != 0 ) {
            hal_print( "sb64: cannot move %s aside: %s\n", path, Hal_ErrorText() );
            return PFS_ERR_CONTRFAIL;
        }
        hal_log( "hal_pak: repaired port %d's pak: its note moved to %s\n", port + 1, damaged );
    }
    return 0;
}

s32 osPfsIsPlug( OSMesgQueue *queue, u8 *pattern ) {
    s32 port;

    *pattern = 0;
    for ( port = 0; port < MAXCONTROLLERS; port++ ) {
        if ( hal_pak_inserted( port ) != HAL_PAK_NONE ) {
            *pattern |= 1 << port;
        }
    }
    return 0;
}

/* ===== Notes ===== */

s32 osPfsFindFile( OSPfs *pfs, u16 company_code, u32 game_code, u8 *game_name, u8 *ext_name, s32 *file_no ) {
    u8 disk[HAL_NOTE_SIZE];
    s32 err = Hal_CheckPak( pfs );

    if ( err != 0 ) {
        return err;
    }
    if ( !Hal_IsGameNote( company_code, game_code, game_name, ext_name ) ||
         Hal_ReadNote( pfs->channel, disk ) == HAL_NOTE_NONE ) {
        return PFS_ERR_INVALID;
    }
    *file_no = 0;
    return 0;
}

s32 osPfsAllocateFile( OSPfs *pfs, u16 company_code, u32 game_code, u8 *game_name, u8 *ext_name, s32 length,
                       s32 *file_no ) {
    u8 disk[HAL_NOTE_SIZE];
    s32 err = Hal_CheckPak( pfs );

    if ( err != 0 ) {
        return err;
    }
    if ( !Hal_IsGameNote( company_code, game_code, game_name, ext_name ) || length != HAL_NOTE_SIZE ) {
        hal_print( "sb64: osPfsAllocateFile: only the game's note of %d bytes is supported\n", HAL_NOTE_SIZE );
        return PFS_ERR_INVALID;
    }
    if ( Hal_ReadNote( pfs->channel, disk ) != HAL_NOTE_NONE ) {
        return PFS_ERR_EXIST;
    }
    memset( disk, 0, sizeof( disk ) );
    if ( Hal_WriteNote( pfs->channel, disk ) != 0 ) {
        return PFS_ERR_CONTRFAIL;
    }
    hal_pakNewNote |= 1u << pfs->channel;
    *file_no = 0;
    return 0;
}

s32 osPfsReadWriteFile( OSPfs *pfs, s32 file_no, u8 flag, s32 offset, s32 nbytes, u8 *data_buffer ) {
    saveData_t note;
    s32 err = Hal_CheckPak( pfs );

    if ( err != 0 ) {
        return err;
    }
    /* the game reads and writes its whole saveData_t (Cont_Thread), which is what the byte order is known for */
    if ( file_no != 0 || offset != 0 || nbytes != HAL_NOTE_SIZE || ( flag != PFS_READ && flag != PFS_WRITE ) ) {
        hal_print( "sb64: osPfsReadWriteFile: only the whole note is supported\n" );
        return PFS_ERR_INVALID;
    }
    if ( flag == PFS_READ ) {
        switch ( Hal_ReadNote( pfs->channel, (u8 *)&note ) ) {
        case HAL_NOTE_OK:
            break;
        case HAL_NOTE_NONE:
            return PFS_ERR_INVALID;
        default:
            return PFS_ERR_INCONSISTENT;
        }
        Hal_SwapNote( &note );
        memcpy( data_buffer, &note, sizeof( note ) );
        return 0;
    }
    if ( Hal_ReadNote( pfs->channel, (u8 *)&note ) == HAL_NOTE_NONE ) {
        return PFS_ERR_INVALID;
    }
    memcpy( &note, data_buffer, sizeof( note ) );
    Hal_SwapNote( &note );
    if ( Hal_WriteNote( pfs->channel, (const u8 *)&note ) != 0 ) {
        return PFS_ERR_CONTRFAIL;
    }
    hal_pakNewNote &= ~( 1u << pfs->channel );
    return 0;
}

s32 osPfsDeleteFile( OSPfs *pfs, u16 company_code, u32 game_code, u8 *game_name, u8 *ext_name ) {
    char path[1100];
    s32 err = Hal_CheckPak( pfs );

    if ( err != 0 ) {
        return err;
    }
    if ( !Hal_IsGameNote( company_code, game_code, game_name, ext_name ) ) {
        return PFS_ERR_INVALID;
    }
    Hal_NotePath( pfs->channel, "", path, sizeof( path ) );
    if ( remove( path ) != 0 ) {
        return Hal_NoFile() ? PFS_ERR_INVALID : PFS_ERR_CONTRFAIL;
    }
    hal_pakNewNote &= ~( 1u << pfs->channel );
    hal_log( "hal_pak: deleted %s\n", path );
    return 0;
}

s32 osPfsFileState( OSPfs *pfs, s32 file_no, OSPfsState *state ) {
    u8 disk[HAL_NOTE_SIZE];
    s32 err = Hal_CheckPak( pfs );

    if ( err != 0 ) {
        return err;
    }
    if ( file_no != 0 || Hal_ReadNote( pfs->channel, disk ) == HAL_NOTE_NONE ) {
        return PFS_ERR_INVALID;
    }
    state->file_size = HAL_NOTE_SIZE;
    state->game_code = *port_game->noteGameCode;
    state->company_code = *port_game->noteCompany;
    memcpy( state->ext_name, *port_game->noteExtName, sizeof( state->ext_name ) );
    memcpy( state->game_name, *port_game->noteGameName, sizeof( state->game_name ) );
    return 0;
}

s32 osPfsNumFiles( OSPfs *pfs, s32 *max_files, s32 *files_used ) {
    u8 disk[HAL_NOTE_SIZE];
    s32 err = Hal_CheckPak( pfs );

    if ( err != 0 ) {
        return err;
    }
    *max_files = HAL_PAK_NOTES;
    *files_used = Hal_ReadNote( pfs->channel, disk ) != HAL_NOTE_NONE;
    return 0;
}

s32 osPfsFreeBlocks( OSPfs *pfs, s32 *bytes_not_used ) {
    u8 disk[HAL_NOTE_SIZE];
    s32 err = Hal_CheckPak( pfs );

    if ( err != 0 ) {
        return err;
    }
    *bytes_not_used = HAL_PAK_PAGES * HAL_PAK_PAGE;
    if ( Hal_ReadNote( pfs->channel, disk ) != HAL_NOTE_NONE ) {
        *bytes_not_used -= HAL_NOTE_SIZE / HAL_PAK_PAGE * HAL_PAK_PAGE;
    }
    return 0;
}
