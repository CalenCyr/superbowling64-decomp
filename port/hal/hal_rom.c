/*
hal_rom.c -- the user's ROM: loaded once, its version chosen by its SHA-1; the PI calls read from it

The ROM's SHA-1 must be one of the retail ROMs' (SB64_VERSIONS, port/include/port/version.h): it chooses the version,
whose game library hal_game.c loads next. PI DMA is a memcpy from the image at the ROM offset the game computes
(devAddr is relative to the cartridge handle's base, as libultra's is). The game's ROM addresses (fat_ROM_START, ...)
are constants with the ROM offsets as values (port/include/port/native.h).
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port/prelude.h"
#include "fat.h"
#include "sb64_versions.h"

static u8 *hal_rom;
static u32 hal_romSize;

const portVersion_t port_versions[] = { SB64_VERSIONS };
const int port_versionCount = sizeof( port_versions ) / sizeof( port_versions[0] );
const portVersion_t *port_version;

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
    __builtin_memset( tail, 0, sizeof( tail ) );
    __builtin_memcpy( tail, data + size - rest, rest );
    tail[rest] = 0x80;
    for ( i = 0; i < 8; i++ ) {
        tail[tailSize - 1 - i] = (u8)( bits >> ( i * 8 ) );
    }
    for ( i = 0; i < tailSize; i += 64 ) {
        Hal_Sha1Block( h, tail + i );
    }
    for ( i = 0; i < 5; i++ ) {
        snprintf( hex + i * 8, 9, "%08x", h[i] );
    }
}

/* ===== The image ===== */

/* the accepted ROMs, one a line, for the messages */
static void Hal_RomList( char *out, size_t size ) {
    size_t n = 0;
    int i;

    out[0] = '\0';
    for ( i = 0; i < port_versionCount && n < size; i++ ) {
        n += (size_t)snprintf( out + n, size - n, "\n%s (%s): SHA-1 %s", port_versions[i].title,
                               port_versions[i].romFile, port_versions[i].sha1 );
    }
}

void hal_rom_init( const char *path ) {
    FILE *f = fopen( path, "rb" );
    char hex[41], roms[512];
    long size;
    int i;

    Hal_RomList( roms, sizeof( roms ) );
    if ( f == NULL ) {
        hal_fatal( "cannot open the ROM %s.\n\nPut your ROM beside the game (see README.txt), give its path as the "
                   "first argument, or set SB64_ROM. The game runs either retail ROM, as a big-endian .z64:%s", path,
                   roms );
    }
    fseek( f, 0, SEEK_END );
    size = ftell( f );
    fseek( f, 0, SEEK_SET );
    hal_rom = malloc( size );
    if ( hal_rom == NULL || fread( hal_rom, 1, size, f ) != (size_t)size ) {
        hal_fatal( "cannot read %s", path );
    }
    fclose( f );
    hal_romSize = (u32)size;
    Hal_Sha1( hal_rom, hal_romSize, hex );
    for ( i = 0; i < port_versionCount; i++ ) {
        if ( strcmp( hex, port_versions[i].sha1 ) == 0 ) {
            port_version = &port_versions[i];
        }
    }
    if ( port_version == NULL ) {
        hal_fatal( "%s has SHA-1 %s, not a retail ROM's.\n\nThe game runs either retail ROM, as a big-endian .z64:%s",
                   path, hex, roms );
    }
    hal_print( "sb64: ROM %s: %s (%s), SHA-1 OK\n", path, port_version->title, port_version->name );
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
            hal_panic( "hal_rom: DMA of 0x%X bytes from 0x%08X is outside the ROM", mb->size, mb->devAddr );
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

extern FatEntry *hal_fat_entries( s32 *count );
extern u8 *hal_fat_magic( void );

void Port_LoadFatTable( void ) {
    u32 start = port_version->fatStart, size = port_version->fatEnd - port_version->fatStart;
    static u8 *file;
    const u8 *src = hal_rom_data( start, size );
    FatEntry *entries;
    s32 count, i;

    file = malloc( size );
    __builtin_memcpy( file, src, size );
    __builtin_memcpy( hal_fat_magic(), file, 8 );
    entries = hal_fat_entries( &count );
    for ( i = 0; i < count && 8 + ( i + 1 ) * 16 <= (s32)size; i++ ) {
        const u8 *disk = file + 8 + i * 16;
        u32 name = Hal_Word( disk );

        if ( name == 0 ) {
            break;
        }
        if ( name < port_version->fatVram || name - port_version->fatVram + FAT_NAME_LEN > size ) {
            hal_panic( "hal_rom: BW64FAT entry %d names 0x%08X, outside the file", i, name );
        }
        entries[i].name = file + ( name - port_version->fatVram );
        entries[i].romStart = Hal_Word( disk + 4 );
        entries[i].romEnd = Hal_Word( disk + 8 );
        entries[i].unk_0C = Hal_Word( disk + 12 );
    }
    if ( i == count ) {
        hal_panic( "hal_rom: BW64FAT has more than %d entries", count );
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
