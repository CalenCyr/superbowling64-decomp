/* Preprocessor branches are read one configuration at a time, never as one stream: an initialiser whose opening
   line stands in both an `#if` branch and its `#else` branch once swallowed every function after it (the unit then
   reported no functions, and none was checked). Each view (US, JP, native) checks its own branches. */
#include "include_asm.h"

#if VERSION_JP
static int fx_rows[3] = {
    1, 2, 3,
#else
static int fx_rows[2] = {
    1, 2,
#endif
};

#ifdef TARGET_NATIVE
static int fx_native = {
#else
static int fx_native = {
#endif
    7
};

/*
================
Fx_AfterTable

A function after the duplicated opening lines is still parsed and checked.
================
*/
int Fx_AfterTable( int x ) {
    int unused; // expect: R17
    return fx_rows[x] + fx_native;
}

/*
================
Fx_SplitIf

A condition that differs by version: both branches open the same block.
================
*/
int Fx_SplitIf( int x ) {
#if VERSION_JP
    if ( x > 2 ) {
        volatile int carrier = x; // expect: R17
        x = carrier;
#else
    if ( x > 1 ) {
#endif
        x++;
    }
    return x;
}

#ifdef TARGET_NATIVE
/*
================
Fx_NativeOnly

The port's own function: its view checks it.
================
*/
int Fx_NativeOnly( int x ) {
    return x + 0; // expect: R17
}
#endif

/*
================
Fx_SplitCondition

One condition whose last line differs by version: each branch closes the parenthesis and opens the block.
================
*/
int Fx_SplitCondition( int x ) {
    if ( x > 0
#if VERSION_JP
         && x < 9 ) {
#else
         ) {
#endif
        x--;
    }
    return x;
}

/*
================
Fx_UsedInOneBranch

A local only one build reads and a block only one build fills are not fake: the other view's branch holds the use.
================
*/
int Fx_UsedInOneBranch( int x ) {
    int scale;

    scale = 3;
#ifndef TARGET_NATIVE
    x *= scale;
#endif
    if ( x > 4 ) {
#if VERSION_JP
        x = 4;
#endif
    }
    return x;
}

/*
================
Fx_HeaderAbove

A function one build lacks: its header comment stands above the conditional.
================
*/
#ifndef TARGET_NATIVE
int Fx_HeaderAbove( int x ) {
    return x;
}
#endif

int Fx_NoHeader( int x ) { // expect-advisory: R33
    return x;
}

/*
================
Fx_Last

The last function of the unit is counted too.
================
*/
int Fx_Last( int x ) {
    return x;
}
