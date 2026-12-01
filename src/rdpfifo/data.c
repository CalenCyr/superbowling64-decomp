/* data.c -- rdpfifo: the RDP's FIFO buffer (no functions)

   The rdpfifo segment is this one object, after KNSTATICSYS at 0x8010A350: the buffer the RSP writes the RDP's
   commands into for each graphics task (sched_gfxTask's output buffer). It has no ROM contents. */

#include "common.h"
#include "libultra.h"
#include "boot.h"

u64 sched_rdpFifo[SCHED_FIFO_LEN];
