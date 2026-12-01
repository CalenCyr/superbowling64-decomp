/* A function JP takes from asm: the INCLUDE_ASM of its `#if VERSION_JP` branch is JP-only (not a parked US function),
   its `#else` branch is US's C and is checked, and its header comment stands above the `#if VERSION_JP`. */
#include "include_asm.h"

/*
================
Fx_Shared

Both versions' C.
================
*/
int Fx_Shared( int x ) {
    return x + 1;
}

/*
================
Fx_Differs

JP's differs: JP takes it from asm.
================
*/
#if VERSION_JP
INCLUDE_RODATA("asm/nonmatchings/fixture", D_80123456_fixture);
INCLUDE_ASM("asm/nonmatchings/fixture", Fx_Differs);
#else
int Fx_Differs( int x ) {
    return x * 2;
}
#endif

#if VERSION_JP
INCLUDE_ASM("asm/nonmatchings/fixture", Fx_NoHeader);
#else
int Fx_NoHeader( int x ) { // expect-advisory: R33
    volatile int carrier = x; // expect: R17
    return carrier;
}
#endif
