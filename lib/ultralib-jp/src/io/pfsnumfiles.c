/*
 * JP (Super Bowling, NBWJ) libultra patch member. Copied from decompals ultralib
 * (https://github.com/decompals/ultralib), lib/ultralib at commit e24c836, src/io/pfsnumfiles.c; built as 2.0J.
 * Removed: 2.0J's closing `ret = __osPfsGetStatus(pfs->queue, pfs->channel); return ret;`
 *          (the function ends in `return 0`).
 * JP links an earlier patch of the pfs members than 2.0J (its "2.0I_patch" files), which does not have these
 * yet; the rest of the file is ultralib's, unchanged. AGENTS.md, "Versions" (JP libultra).
 */
#include "PR/os_internal.h"
#include "PRinternal/controller.h"

s32 osPfsNumFiles(OSPfs* pfs, s32* max_files, s32* files_used) {
    int j;
    s32 ret;
    __OSDir dir;
    int files = 0;

    PFS_CHECK_STATUS();
#if BUILD_VERSION >= VERSION_J
    ERRCK(__osCheckId(pfs));
#else
    PFS_CHECK_ID();
#endif
    SET_ACTIVEBANK_TO_ZERO();

    for (j = 0; j < pfs->dir_size; j++) {
        ERRCK(__osContRamRead(pfs->queue, pfs->channel, pfs->dir_table + j, (u8*)&dir));

        if (dir.company_code != 0 && dir.game_code != 0) {
            files++;
        }
    }
    *files_used = files;
    *max_files = pfs->dir_size;

    return 0;
}
