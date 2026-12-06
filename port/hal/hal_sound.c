/*
hal_sound.c -- the sound driver's data files, converted once when the game loads them

On the N64, Sound_Init reads the BGMPTR and SEPTR wave banks and the BFX SE table straight into their globals, and
Snd_RelocateWaveBank, Snd_LoadSeTable and Snd_StartBgm turn their 32-bit offsets into pointers in place. Here the
load points call these converters instead, which read the disk layouts (port/include/port/disk.h) and build the
runtime types (include/structs.h, PR/libaudio.h) in host order with host pointers; the game's relocation functions
then skip their offset arithmetic (their TARGET_NATIVE blocks) and keep the rest: the tunings' conversion to
semitones and the samples' ROM base. Byte streams (sequence and SE commands, envelopes, tune digits) stay as they
are. The wave banks and the SE table live for the whole run, as their globals do on the N64.
*/

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>

#include "port/prelude.h"
#include "port/disk.h"
#include "fat.h"
#include "structs.h"

static void Hal_SoundFail( const char *file, const char *what, u32 value ) {
    hal_panic( "hal_sound: %s: %s (0x%X)", file, what, value );
}

static void Hal_SoundCheck( const char *file, u32 off, u32 need, u32 size, const char *what ) {
    if ( off > size || need > size - off ) {
        Hal_SoundFail( file, what, off );
    }
}

/* the whole of FAT file name, read by the game's FAT_ReadFile into a host buffer */
static u8 *Hal_ReadFatFile( const char *name, u32 *size ) {
    s32 n = port_game->getFileSize( (u8 *)name );
    u8 *data;

    if ( n <= 0 ) {
        Hal_SoundFail( name, "not in BW64FAT", (u32)n );
    }
    data = malloc( n );
    if ( data == NULL ) {
        Hal_SoundFail( name, "out of host memory", (u32)n );
    }
    port_game->readFile( (u8 *)name, data, n, 0 );
    *size = (u32)n;
    return data;
}

/* ===== Wave banks ===== */

/* Whether offset off was converted already (wave tables share loops and books); remembers it if not. */
static s32 Hal_Seen( u32 *seen, s32 *numSeen, u32 off ) {
    s32 i;

    for ( i = 0; i < *numSeen; i++ ) {
        if ( seen[i] == off ) {
            return TRUE;
        }
    }
    seen[( *numSeen )++] = off;
    return FALSE;
}

void Port_LoadWaveBank( void *runtime, const char *name ) {
    waveBank_t *bank = runtime;
    u32 size, offTuneDigits, offTunes, offWaves, *tableOffs, *seen;
    u8 *data = Hal_ReadFatFile( name, &size );
    waveBank_disk_t *disk = (waveBank_disk_t *)data;
    ALWaveTable *tables;
    s32 numWaves, numTables = 0, numSeen = 0, i, j;

    Hal_SoundCheck( name, 0, sizeof( waveBank_disk_t ), size, "header past the end" );
    numWaves = (s32)Disk_Be32( &disk->numWaves );
    offTuneDigits = Disk_Be32( &disk->offTuneDigits );
    offTunes = Disk_Be32( &disk->offTunes );
    offWaves = Disk_Be32( &disk->offWaves );
    if ( numWaves <= 0 || ( offTunes & 3 ) || ( offWaves & 3 ) ) {
        Hal_SoundFail( name, "header", (u32)numWaves );
    }
    Hal_SoundCheck( name, offTuneDigits, numWaves, size, "tune digits past the end" );
    Hal_SoundCheck( name, offTunes, numWaves * 4, size, "tunes past the end" );
    Hal_SoundCheck( name, offWaves, numWaves * 4, size, "wave offsets past the end" );
    __builtin_memcpy( bank->magic, disk->magic, sizeof( bank->magic ) );
    bank->flags = (s32)Disk_Be32( &disk->flags );
    __builtin_memcpy( bank->unk_14, disk->unk_14, sizeof( bank->unk_14 ) );
    bank->numWaves = numWaves;
    bank->tuneDigits = data + offTuneDigits;
    /* a tune's byte is the first of its word, where waveTune_t.raw is on either byte order */
    bank->tunes = (waveTune_t *)( data + offTunes );
    bank->waves = malloc( numWaves * sizeof( ALWaveTable * ) );
    tables = malloc( numWaves * sizeof( ALWaveTable ) );
    tableOffs = malloc( numWaves * sizeof( u32 ) );
    seen = malloc( 2 * numWaves * sizeof( u32 ) );
    if ( bank->waves == NULL || tables == NULL || tableOffs == NULL || seen == NULL ) {
        Hal_SoundFail( name, "out of host memory", (u32)numWaves );
    }
    for ( i = 0; i < numWaves; i++ ) {
        u32 off = Disk_Be32( data + offWaves + i * 4 );
        waveTable_disk_t *dw;
        ALWaveTable *wt;

        for ( j = 0; j < numTables && tableOffs[j] != off; j++ ) {
        }
        if ( j < numTables ) {
            bank->waves[i] = &tables[j];    /* a wave table that several waves share */
            continue;
        }
        Hal_SoundCheck( name, off, sizeof( waveTable_disk_t ), size, "wave table past the end" );
        tableOffs[numTables] = off;
        wt = &tables[numTables++];
        bank->waves[i] = wt;
        dw = (waveTable_disk_t *)( data + off );
        wt->base = (u8 *)(uintptr_t)Disk_Be32( &dw->base );     /* a ROM address: Snd_RelocateWaveBank adds the base */
        wt->len = (s32)Disk_Be32( &dw->len );
        wt->type = dw->type;
        wt->flags = dw->flags;
        /* every field as the file holds it: an offset of 0 (no loop; no book in a raw wave) stays NULL, which the
           synthesizer tests (a loop) */
        wt->waveInfo.adpcmWave.loop = NULL;
        wt->waveInfo.adpcmWave.book = NULL;
        if ( Disk_Be32( &dw->offLoop ) != 0 ) {
            u32 offLoop = Disk_Be32( &dw->offLoop );
            u32 loopSize = dw->type == AL_ADPCM_WAVE ? sizeof( ALADPCMloop ) : sizeof( ALRawLoop );

            Hal_SoundCheck( name, offLoop, loopSize, size, "loop past the end" );
            wt->waveInfo.adpcmWave.loop = (ALADPCMloop *)( data + offLoop );
            if ( !Hal_Seen( seen, &numSeen, offLoop ) ) {
                Disk_Swap32( data + offLoop, 3 );               /* start, end, count */
                if ( dw->type == AL_ADPCM_WAVE ) {
                    Disk_Swap16( wt->waveInfo.adpcmWave.loop->state, 16 );
                }
            }
        }
        if ( dw->type == AL_ADPCM_WAVE ) {
            u32 offBook = Disk_Be32( &dw->offBook );
            ALADPCMBook *book;

            Hal_SoundCheck( name, offBook, 8, size, "book past the end" );
            book = (ALADPCMBook *)( data + offBook );
            wt->waveInfo.adpcmWave.book = book;
            if ( !Hal_Seen( seen, &numSeen, offBook ) ) {
                Disk_Swap32( book, 2 );                         /* order, npredictors */
                if ( book->order <= 0 || book->npredictors <= 0 || book->order * book->npredictors > 64 ) {
                    Hal_SoundFail( name, "book size", (u32)( book->order << 16 | book->npredictors ) );
                }
                Hal_SoundCheck( name, offBook + 8, book->order * book->npredictors * 8 * 2, size, "book past the end" );
                Disk_Swap16( book->book, book->order * book->npredictors * 8 );
            }
        } else if ( dw->type != AL_RAW16_WAVE ) {
            Hal_SoundFail( name, "wave type", dw->type );
        }
    }
    free( tableOffs );
    free( seen );
    hal_log( "hal_sound: %s, %d waves in %d wave tables\n", name, numWaves, numTables );
}

/* ===== SE tables ===== */

void Port_LoadSeTable( void *runtime, const char *name, s32 capacity ) {
    seTable_t *table = runtime;
    u32 size, offPrograms;
    u8 *data = Hal_ReadFatFile( name, &size );
    seTable_disk_t *disk = (seTable_disk_t *)data;
    s32 i;

    Hal_SoundCheck( name, 0, offsetof( seTable_disk_t, entries ), size, "header past the end" );
    table->numEntries = (s32)Disk_Be32( &disk->numEntries );
    if ( table->numEntries < 0 || table->numEntries > capacity ) {
        Hal_SoundFail( name, "entries", (u32)table->numEntries );
    }
    Hal_SoundCheck( name, offsetof( seTable_disk_t, entries ), table->numEntries * sizeof( seEntry_disk_t ), size,
                    "entries past the end" );
    table->unk_04 = (s32)Disk_Be32( &disk->unk_04 );
    table->numPrograms = (s32)Disk_Be32( &disk->numPrograms );
    table->flags = (s32)Disk_Be32( &disk->flags );
    table->waveBank = NULL;
    offPrograms = Disk_Be32( &disk->offPrograms );
    Hal_SoundCheck( name, offPrograms, 0, size, "programs past the end" );
    table->programs = (u16 *)( data + offPrograms );
    Disk_Swap16( table->programs, ( size - offPrograms ) / 2 );
    for ( i = 0; i < table->numEntries; i++ ) {
        u32 off = Disk_Be32( &disk->entries[i].offCmds );

        Hal_SoundCheck( name, off, 1, size, "effect commands past the end" );
        table->entries[i].cmds = data + off;
        table->entries[i].priority = (s32)Disk_Be32( &disk->entries[i].priority );
    }
    hal_log( "hal_sound: %s, %d sound effects\n", name, table->numEntries );
}

/* ===== BGM sequences ===== */

/* the end of the object at off: the next larger offset the sequence holds, or the file's end */
static u32 Hal_SeqEnd( const u32 *offs, s32 count, u32 off, u32 size ) {
    u32 end = size;
    s32 i;

    for ( i = 0; i < count; i++ ) {
        if ( offs[i] > off && offs[i] < end ) {
            end = offs[i];
        }
    }
    return end;
}

void Port_ConvertSequence( u8 *buffer, u32 size, u32 capacity ) {
    static const char name[] = "BGM sequence";
    seqHeader_disk_t *disk;
    seqHeader_t *hdr = (seqHeader_t *)buffer;
    u32 headSize, tablesSize, offTables[3], offEnvelopes, offDrumMaps, offPrograms, offMasterCmds, *offs, end, k;
    s32 numTracks, numOffs = 0, i, t;
    u8 **tables[3];
    u8 *copy, *data;

    if ( size < sizeof( seqHeader_disk_t ) ) {
        Hal_SoundFail( name, "smaller than its header", size );
    }
    copy = malloc( size );
    __builtin_memcpy( copy, buffer, size );
    disk = (seqHeader_disk_t *)copy;
    numTracks = (s32)Disk_Be32( &disk->numTracks );
    if ( numTracks < 0 || numTracks > 64 ) {
        Hal_SoundFail( name, "tracks", (u32)numTracks );
    }
    headSize = ( sizeof( seqHeader_t ) + 7 ) & ~7u;
    tablesSize = ( 3 * numTracks * sizeof( u8 * ) + 15 ) & ~15u;
    if ( headSize + tablesSize + size > capacity ) {
        Hal_SoundFail( name, "does not fit its buffer once converted", headSize + tablesSize + size );
    }
    data = buffer + headSize + tablesSize;
    __builtin_memmove( data, copy, size );
    offs = malloc( ( 5 + 3 * numTracks ) * sizeof( u32 ) );
    offTables[0] = Disk_Be32( &disk->offTrackCmds );
    offTables[1] = Disk_Be32( &disk->offTrackVolStreams );
    offTables[2] = Disk_Be32( &disk->offTrackBendStreams );
    offEnvelopes = Disk_Be32( &disk->offEnvelopes );
    offDrumMaps = Disk_Be32( &disk->offDrumMaps );
    offPrograms = Disk_Be32( &disk->offPrograms );
    offMasterCmds = Disk_Be32( &disk->offMasterCmds );
    offs[numOffs++] = offEnvelopes;
    offs[numOffs++] = offDrumMaps;
    offs[numOffs++] = offPrograms;
    offs[numOffs++] = offMasterCmds;
    hdr->unk_00 = (s32)Disk_Be32( &disk->unk_00 );
    hdr->numTracks = numTracks;
    hdr->numPrograms = (s32)Disk_Be32( &disk->numPrograms );
    for ( t = 0; t < 3; t++ ) {
        tables[t] = (u8 **)( buffer + headSize ) + t * numTracks;
        Hal_SoundCheck( name, offTables[t], numTracks * 4, size, "track table past the end" );
        offs[numOffs++] = offTables[t];
        for ( i = 0; i < numTracks; i++ ) {
            u32 off = Disk_Be32( copy + offTables[t] + i * 4 );

            Hal_SoundCheck( name, off, 0, size, "track stream past the end" );
            tables[t][i] = off != 0 ? data + off : NULL;
            if ( off != 0 ) {
                offs[numOffs++] = off;
            }
        }
    }
    hdr->trackCmds = tables[0];
    hdr->trackVolStreams = tables[1];
    hdr->trackBendStreams = tables[2];
    Hal_SoundCheck( name, offEnvelopes, 0, size, "envelopes past the end" );
    Hal_SoundCheck( name, offDrumMaps, 0, size, "drum maps past the end" );
    Hal_SoundCheck( name, offPrograms, 0, size, "programs past the end" );
    Hal_SoundCheck( name, offMasterCmds, 0, size, "master stream past the end" );
    hdr->envelopes = offEnvelopes != 0 ? (envelope_t *)( data + offEnvelopes ) : NULL;
    hdr->drumMaps = offDrumMaps != 0 ? (drumEntry_t *)( data + offDrumMaps ) : NULL;
    hdr->programs = offPrograms != 0 ? (u16 *)( data + offPrograms ) : NULL;
    hdr->masterCmds = offMasterCmds != 0 ? data + offMasterCmds : NULL;
    /* the pointers are made: Snd_StartBgm's relocation is done */
    hdr->relocated = 1;
    if ( offPrograms != 0 ) {
        end = Hal_SeqEnd( offs, numOffs, offPrograms, size );
        Disk_Swap16( data + offPrograms, ( end - offPrograms ) / 2 );
    }
    /* drum maps sharing their offset with another object (the envelopes) are empty: nothing of theirs to swap */
    if ( offDrumMaps != 0 && offDrumMaps != offEnvelopes && offDrumMaps != offPrograms && offDrumMaps != offMasterCmds ) {
        end = Hal_SeqEnd( offs, numOffs, offDrumMaps, size );
        for ( k = offDrumMaps; k + sizeof( drumEntry_t ) <= end; k += sizeof( drumEntry_t ) ) {
            Disk_Swap16( data + k, 2 );     /* program, envelope; then pan and note */
        }
    }
    free( offs );
    free( copy );
    hal_log( "hal_sound: BGM sequence, %d tracks, %u bytes\n", numTracks, size );
}
