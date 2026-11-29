/*
hal_png.c -- a minimal PNG writer for the renderer's captures (SB64_SHOT): 8-bit RGB, no filtering, and the image
data in stored (uncompressed) deflate blocks, so that no compression library is needed
*/

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int Hal_WritePng( const char *path, const uint8_t *rgba, int width, int height );

static uint32_t hal_crcTable[256];

static uint32_t Hal_Crc( uint32_t crc, const uint8_t *p, size_t n ) {
    size_t i;

    if ( hal_crcTable[1] == 0 ) {
        uint32_t c, k;

        for ( i = 0; i < 256; i++ ) {
            c = (uint32_t)i;
            for ( k = 0; k < 8; k++ ) {
                c = c & 1 ? 0xEDB88320u ^ ( c >> 1 ) : c >> 1;
            }
            hal_crcTable[i] = c;
        }
    }
    crc = ~crc;
    for ( i = 0; i < n; i++ ) {
        crc = hal_crcTable[( crc ^ p[i] ) & 0xFF] ^ ( crc >> 8 );
    }
    return ~crc;
}

static void Hal_Put32( uint8_t *p, uint32_t v ) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

static void Hal_Chunk( FILE *f, const char *type, const uint8_t *data, uint32_t size ) {
    uint8_t head[8], tail[4];
    uint32_t crc;

    Hal_Put32( head, size );
    memcpy( head + 4, type, 4 );
    crc = Hal_Crc( 0, head + 4, 4 );
    crc = Hal_Crc( crc, data, size );
    Hal_Put32( tail, crc );
    fwrite( head, 1, 8, f );
    fwrite( data, 1, size, f );
    fwrite( tail, 1, 4, f );
}

/* writes rgba (width by height, top row first) as an RGB PNG; returns 0 on failure */
int Hal_WritePng( const char *path, const uint8_t *rgba, int width, int height ) {
    static const uint8_t signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    size_t rowBytes = (size_t)width * 3 + 1, rawSize = rowBytes * height, blocks, zSize, i, pos, left;
    uint8_t *raw, *z, ihdr[13];
    uint32_t a = 1, b = 0;
    FILE *f;
    int x, y;

    raw = malloc( rawSize );
    for ( y = 0; y < height; y++ ) {
        uint8_t *row = raw + rowBytes * y;

        row[0] = 0;     /* filter: none */
        for ( x = 0; x < width; x++ ) {
            memcpy( row + 1 + x * 3, rgba + ( (size_t)y * width + x ) * 4, 3 );
        }
    }
    /* zlib: header, stored blocks of up to 65535 bytes, Adler-32 */
    blocks = ( rawSize + 65534 ) / 65535;
    zSize = 2 + blocks * 5 + rawSize + 4;
    z = malloc( zSize );
    z[0] = 0x78;
    z[1] = 0x01;
    pos = 2;
    for ( i = 0, left = rawSize; i < blocks; i++ ) {
        size_t n = left > 65535 ? 65535 : left;

        z[pos++] = i == blocks - 1;
        z[pos++] = n & 0xFF;
        z[pos++] = n >> 8;
        z[pos++] = ~n & 0xFF;
        z[pos++] = ( ~n >> 8 ) & 0xFF;
        memcpy( z + pos, raw + ( rawSize - left ), n );
        pos += n;
        left -= n;
    }
    for ( i = 0; i < rawSize; i++ ) {
        a = ( a + raw[i] ) % 65521;
        b = ( b + a ) % 65521;
    }
    Hal_Put32( z + pos, b << 16 | a );

    f = fopen( path, "wb" );
    if ( f == NULL ) {
        free( raw );
        free( z );
        return 0;
    }
    fwrite( signature, 1, 8, f );
    Hal_Put32( ihdr, width );
    Hal_Put32( ihdr + 4, height );
    ihdr[8] = 8;        /* bit depth */
    ihdr[9] = 2;        /* RGB */
    ihdr[10] = 0;
    ihdr[11] = 0;
    ihdr[12] = 0;
    Hal_Chunk( f, "IHDR", ihdr, 13 );
    Hal_Chunk( f, "IDAT", z, (uint32_t)zSize );
    Hal_Chunk( f, "IEND", NULL, 0 );
    fclose( f );
    free( raw );
    free( z );
    return 1;
}
