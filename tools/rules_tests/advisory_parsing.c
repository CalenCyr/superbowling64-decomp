#include "common.h"

/* Advisory findings: constructs the parser once misread, next to the genuine finding of each kind.
   Every advisory finding in this file is marked `// expect-advisory: Rnn`. */

#define GPACK_RGBA5551(r, g, b, a) ((((r) << 8) & 0xF800) | (((g) << 3) & 0x7C0) | (((b) >> 2) & 0x3E) | ((a) & 1))

/*
================
Fix_PackGrey

An SDK macro whose name ends in hex-looking characters is not a placeholder (R7).
================
*/
s32 Fix_PackGrey( s32 shade ) {
    return GPACK_RGBA5551( shade, shade, shade, 1 );
}

/*
================
Fix_ReadOpen

Placeholder and address-like names are still open naming (R7).
================
*/
s32 Fix_ReadOpen( void ) { // expect-advisory: R7
    return D_80012345 + lbl_80012346;
}

/*
================
Fix_FloorSamples

A cast after return is not a parenthesised expression (R8).
================
*/
s32 Fix_FloorSamples( f32 samples ) {
    return (s32)samples & ~15;
}

/*
================
Fix_CallView

A function-pointer declarator is not a call (R8).
================
*/
void Fix_CallView( s32 player ) {
    void (*view)( s32 n ) = Fix_ViewFor( player );

    view( player );
}

/*
================
Fix_TightCondition

A condition without spaces inside its parentheses is still reported (R8).
================
*/
s32 Fix_TightCondition( s32 player ) {
    if (player) { // expect-advisory: R8
        return ( player );
    }
    return 0;
}

/*
================
Fix_TightReturn

A parenthesised return expression without spaces is still reported (R8).
================
*/
s32 Fix_TightReturn( s32 player ) {
    return (player + 1); // expect-advisory: R8
}

/*
================
Fix_ReleaseKnr

A K&R definition: parameter declarations between `)` and `{`, which takes its own line. It is a function
of its own (its placeholder callee is charged to it).
================
*/
void Fix_ReleaseKnr( index ) // expect-advisory: R7
s16 index;
{
    func_80012347( index );
}

/*
================
Fix_FreeBelow

The function after a K&R definition keeps its own header comment (R33).
================
*/
void Fix_FreeBelow( s16 count ) {
    Fix_Free( count );
}

void Fix_NoHeader( s16 count ) { // expect-advisory: R33
    Fix_Free( count );
}

/*
================
Fix_AllmanBrace

A brace on its own line after an ANSI head is still reported (R8).
================
*/
void Fix_AllmanBrace( s16 count )
{ // expect-advisory: R8
    Fix_Free( count );
}
