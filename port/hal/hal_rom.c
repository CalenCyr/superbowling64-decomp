/*
hal_rom.c -- the user's ROM: loaded once and checked by SHA-1; the PI calls read from it

PI DMA is a memcpy from the image at the ROM offset the game computes (devAddr is relative to the cartridge
handle's base, as libultra's is). The game's ROM addresses (fat_ROM_START, ...) are constants with the ROM offsets
as values (port/include/port/native.h).
*/

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL_messagebox.h>

#include "port/prelude.h"
#include "fat.h"

#define HAL_ROM_SHA1    "56937a9e9536af55ebed06480413265848c4a04a"

static u8 *hal_rom;
static u32 hal_romSize;

/* ===== SHA-1 (FIPS 180-4) ===== */

static u32 Hal_Rol( u32 x, s32 n ) {
    return ( x << n ) | ( x >> ( 32 - n ) );
}

static void Hal_Sha1Block( u32 h[5], const u8 *p ) {
    u32 w[80], a, b, c, d, e, f, k, t;
    s32 i;

    for ( i = 0; i < 16; i++ ) {
        w[i] = ( (u32)p[i * 4] << 24 ) | ( (u32)p[i * 4 + 1] << 16 ) | ( (u32)p[i * 4 + 2] << 8 ) | p[i * 4 + 3];
    }
    for ( i = 16; i < 80; i++ ) {
        w[i] = Hal_Rol( w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1 );
    }
    a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for ( i = 0; i < 80; i++ ) {
        if ( i < 20 ) {
            f = ( b & c ) | ( ~b & d ), k = 0x5A827999;
        } else if ( i < 40 ) {
            f = b ^ c ^ d, k = 0x6ED9EBA1;
        } else if ( i < 60 ) {
            f = ( b & c ) | ( b & d ) | ( c & d ), k = 0x8F1BBCDC;
        } else {
            f = b ^ c ^ d, k = 0xCA62C1D6;
        }
        t = Hal_Rol( a, 5 ) + f + e + k + w[i];
        e = d, d = c, c = Hal_Rol( b, 30 ), b = a, a = t;
    }
    h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
}

static void Hal_Sha1( const u8 *data, u32 size, char hex[41] ) {
    u32 h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    u8 tail[128];
    u32 i, rest = size % 64, tailSize = rest < 56 ? 64 : 128;
    u64 bits = (u64)size * 8;

    for ( i = 0; i + 64 <= size; i += 64 ) {
        Hal_Sha1Block( h, data + i );
    }
    memset( tail, 0, sizeof( tail ) );
    memcpy( tail, data + size - rest, rest );
    tail[rest] = 0x80;
    for ( i = 0; i < 8; i++ ) {
        tail[tailSize - 1 - i] = (u8)( bits >> ( i * 8 ) );
    }
    for ( i = 0; i < tailSize; i += 64 ) {
        Hal_Sha1Block( h, tail + i );
    }
    for ( i = 0; i < 5; i++ ) {
        sprintf( hex + i * 8, "%08x", h[i] );
    }
}

/* ===== The image ===== */

/* a ROM that can't be used: the message on stderr and, unless the window is hidden, in a message box (a game
   started from a file manager has no terminal), then the exit */
static void Hal_RomFail( const char *fmt, ... ) {
    char msg[1024];
    va_list ap;

    va_start( ap, fmt );
    vsnprintf( msg, sizeof( msg ), fmt, ap );
    va_end( ap );
    fprintf( stderr, "sb64: %s\n", msg );
    if ( getenv( "SB64_HIDDEN" ) == NULL ) {
        SDL_ShowSimpleMessageBox( SDL_MESSAGEBOX_ERROR, "Super Bowling 64", msg, NULL );
    }
    exit( 1 );
}

void hal_rom_init( const char *path ) {
    FILE *f = fopen( path, "rb" );
    char hex[41];
    long size;

    if ( f == NULL ) {
        Hal_RomFail( "cannot open the ROM %s.\n\nPut your rom.z64 beside the game (see README.txt), give its path as "
                     "the first argument, or set SB64_ROM.", path );
    }
    fseek( f, 0, SEEK_END );
    size = ftell( f );
    fseek( f, 0, SEEK_SET );
    hal_rom = malloc( size );
    if ( hal_rom == NULL || fread( hal_rom, 1, size, f ) != (size_t)size ) {
        Hal_RomFail( "cannot read %s", path );
    }
    fclose( f );
    hal_romSize = (u32)size;
    Hal_Sha1( hal_rom, hal_romSize, hex );
    if ( strcmp( hex, HAL_ROM_SHA1 ) != 0 ) {
        Hal_RomFail( "%s has SHA-1 %s, not the retail ROM's %s (Super Bowling 64, USA, as a big-endian .z64)", path,
                     hex, HAL_ROM_SHA1 );
    }
    hal_log( "hal_rom: %s, %u bytes, SHA-1 OK\n", path, hal_romSize );
}

const u8 *hal_rom_data( u32 offset, u32 size ) {
    if ( offset > hal_romSize || size > hal_romSize - offset ) {
        return NULL;
    }
    return hal_rom + offset;
}

static u32 Hal_Word( const u8 *p ) {
    return ( (u32)p[0] << 24 ) | ( (u32)p[1] << 16 ) | ( (u32)p[2] << 8 ) | p[3];
}

/* ===== PI ===== */

static OSPiHandle hal_cartHandle;

OSPiHandle *osCartRomInit( void ) {
    hal_cartHandle.type = DEVICE_TYPE_CART;
    return &hal_cartHandle;
}

void osCreatePiManager( OSPri pri, OSMesgQueue *cmdQ, OSMesg *cmdBuf, s32 cmdMsgCnt ) {
}

s32 osEPiLinkHandle( OSPiHandle *handle ) {
    return 0;
}

s32 osEPiStartDma( OSPiHandle *pihandle, OSIoMesg *mb, s32 direction ) {
    if ( direction == OS_READ ) {
        const u8 *src = hal_rom_data( mb->devAddr, mb->size );
        if ( src == NULL ) {
            fprintf( stderr, "hal_rom: DMA of 0x%X bytes from 0x%08X is outside the ROM\n", mb->size, mb->devAddr );
            abort();
        }
        __builtin_memcpy( mb->dramAddr, src, mb->size );
    } else {
        hal_log( "hal_rom: DMA write of 0x%X bytes to 0x%08X ignored\n", mb->size, mb->devAddr );
    }
    if ( mb->hdr.retQueue != NULL ) {
        osSendMesg( mb->hdr.retQueue, (OSMesg)mb, OS_MESG_NOBLOCK );
    }
    return 0;
}

/* the PI registers of the development host link (src/4890.c) and the SRAM: no device */
s32 __osEPiRawReadIo( OSPiHandle *pihandle, u32 devAddr, u32 *data ) {
    *data = 0;
    return 0;
}

s32 __osEPiRawWriteIo( OSPiHandle *pihandle, u32 devAddr, u32 data ) {
    return 0;
}

/* ===== Converters at the load points ===== */

#define HAL_FAT_VRAM    0x8010A080      /* where the N64 loads BW64FAT: its name pointers are addresses in it */

extern FatEntry *hal_fat_entries( s32 *count );
extern u8 *hal_fat_magic( void );

void Port_LoadFatTable( void ) {
    u32 start = (u32)(uintptr_t)fat_ROM_START, size = (u32)( fat_ROM_END - fat_ROM_START );
    static u8 *file;
    const u8 *src = hal_rom_data( start, size );
    FatEntry *entries;
    s32 count, i;

    file = malloc( size );
    memcpy( file, src, size );
    memcpy( hal_fat_magic(), file, 8 );
    entries = hal_fat_entries( &count );
    for ( i = 0; i < count && 8 + ( i + 1 ) * 16 <= (s32)size; i++ ) {
        const u8 *disk = file + 8 + i * 16;
        u32 name = Hal_Word( disk );

        if ( name == 0 ) {
            break;
        }
        if ( name < HAL_FAT_VRAM || name - HAL_FAT_VRAM + FAT_NAME_LEN > size ) {
            fprintf( stderr, "hal_rom: BW64FAT entry %d names 0x%08X, outside the file\n", i, name );
            abort();
        }
        entries[i].name = file + ( name - HAL_FAT_VRAM );
        entries[i].romStart = Hal_Word( disk + 4 );
        entries[i].romEnd = Hal_Word( disk + 8 );
        entries[i].unk_0C = Hal_Word( disk + 12 );
    }
    if ( i == count ) {
        fprintf( stderr, "hal_rom: BW64FAT has more than %d entries\n", count );
        abort();
    }
    entries[i].name = NULL;
    hal_log( "hal_rom: BW64FAT, %d files\n", i );
}

void Port_ConvertIdx( u32 *words, s32 size ) {
    s32 i;

    for ( i = 0; i < size / 4; i++ ) {
        words[i] = Hal_Word( (const u8 *)&words[i] );
    }
}
