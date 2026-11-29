/*
hal_input.c -- libultra's controller and Rumble Pak calls, from the port's input devices (port/include/port/inputdev.h)

The game sees standard controllers on the ports that have a device bound to them (the keyboard on port 1, gamepads
on the ports they took), and no controller elsewhere. A read samples every port when the game starts it
(osContStartReadData) and completes at once with the SI event, as the hardware's interrupt would; osContGetReadData
then hands out that sample. A port's Rumble Pak is its gamepad's rumble, when it has one; the game's own code
pulses it (Cont_Thread). No Controller Pak is plugged in (saves are stage 6).

SB64_PRESS scripts input for testing, merged with the devices' (docs/porting.md, stage 4): entries of the form
[P:]NAME[VALUE]@[+]START[+FRAMES], separated by commas or white space, or @path for a file of them (# comments).
START is a retrace (with +, retraces after the previous entry's start); the entry lasts FRAMES retraces (6 by
default). NAME is one of:
  a b z l r start up down left right cu cd cl cr   a button of port P (default 1), set in the game's pad directly
  x-80 y+40                                        a stick axis of port P, set directly
  key.NAME                                         an SDL key event pair (SDL's scancode name, _ for a space),
                                                   through the window's event queue as a real key would come
  vpad.attach vpad.detach                          plug or unplug a virtual SDL gamepad (hotplug)
  vpad.NAME  vpad.AXIS-32768                       hold a button or axis of the virtual gamepad (in_sdl.c names)
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port/prelude.h"
#include "port/inputdev.h"

/* this file's string calls are the host's (prelude.h renames them for the game) */
#undef memset
#undef strchr
#undef strlen
#undef strncmp

void hal_raise_event( OSEvent event );

_Static_assert( IN_A == A_BUTTON && IN_B == B_BUTTON && IN_Z == Z_TRIG && IN_START == START_BUTTON &&
                IN_L == L_TRIG && IN_R == R_TRIG && IN_DUP == U_JPAD && IN_DDOWN == D_JPAD &&
                IN_DLEFT == L_JPAD && IN_DRIGHT == R_JPAD && IN_CU == U_CBUTTONS && IN_CD == D_CBUTTONS &&
                IN_CL == L_CBUTTONS && IN_CR == R_CBUTTONS, "inputdev.h's button bits are os_cont.h's" );
_Static_assert( IN_PORTS == MAXCONTROLLERS, "one input port per controller port" );

/* ===== The script (SB64_PRESS) ===== */

#define HAL_PRESS_RETRACES  6

typedef enum {
    HAL_PRESS_BUTTON,       /* port's button bits */
    HAL_PRESS_STICK_X,      /* port's stick */
    HAL_PRESS_STICK_Y,
    HAL_PRESS_KEY,          /* a key event pair */
    HAL_PRESS_VPAD_ATTACH,
    HAL_PRESS_VPAD_DETACH,
    HAL_PRESS_VPAD_SET      /* a virtual gamepad input */
} halPressKind_t;

typedef struct {
    halPressKind_t kind;
    s32 port;
    s32 value;              /* the button bits, or the axis value */
    char name[48];          /* key and vpad entries */
    u32 start, end;         /* retraces [start, end) */
} halPress_t;

static halPress_t *hal_presses;
static s32 hal_numPresses;
static u32 hal_scriptPorts;             /* bit per port a direct entry names: that port has a controller */

static void Hal_PressError( const char *entry, const char *why ) {
    fprintf( stderr, "sb64: SB64_PRESS: \"%s\": %s\n", entry, why );
    exit( 1 );
}

/* splits a trailing signed value off name (x-80, vpad.leftx+32767) */
static s32 Hal_PressValue( char *name, s32 *value ) {
    char *sign = strpbrk( name, "+-" );

    if ( sign == NULL || sign == name ) {
        return 0;
    }
    *value = (s32)strtol( sign, NULL, 10 );
    *sign = '\0';
    return 1;
}

static void Hal_ParseEntry( char *entry, u32 *lastStart ) {
    static const struct {
        const char *name;
        u16 button;
    } buttons[] = {
        { "a", A_BUTTON }, { "b", B_BUTTON }, { "z", Z_TRIG }, { "l", L_TRIG }, { "r", R_TRIG },
        { "start", START_BUTTON }, { "up", U_JPAD }, { "down", D_JPAD }, { "left", L_JPAD }, { "right", R_JPAD },
        { "cu", U_CBUTTONS }, { "cd", D_CBUTTONS }, { "cl", L_CBUTTONS }, { "cr", R_CBUTTONS },
    };
    halPress_t press;
    char *at = strchr( entry, '@' );
    char *name = entry, *p;
    u32 frames = HAL_PRESS_RETRACES;
    s32 i;

    memset( &press, 0, sizeof( press ) );
    if ( at == NULL ) {
        Hal_PressError( entry, "no @start" );
    }
    *at = '\0';
    p = at + 1;
    press.start = *p == '+' ? *lastStart + (u32)strtoul( p + 1, &p, 10 ) : (u32)strtoul( p, &p, 10 );
    if ( *p == '+' ) {
        frames = (u32)strtoul( p + 1, &p, 10 );
    }
    if ( *p != '\0' || frames == 0 ) {
        *at = '@';
        Hal_PressError( entry, "expected @[+]start[+frames]" );
    }
    press.end = press.start + frames;
    *lastStart = press.start;

    if ( name[0] >= '1' && name[0] <= '0' + MAXCONTROLLERS && name[1] == ':' ) {
        press.port = name[0] - '1';
        name += 2;
    }
    if ( strncmp( name, "key.", 4 ) == 0 ) {
        press.kind = HAL_PRESS_KEY;
        name += 4;
    } else if ( strcmp( name, "vpad.attach" ) == 0 ) {
        press.kind = HAL_PRESS_VPAD_ATTACH;
    } else if ( strcmp( name, "vpad.detach" ) == 0 ) {
        press.kind = HAL_PRESS_VPAD_DETACH;
    } else if ( strncmp( name, "vpad.", 5 ) == 0 ) {
        press.kind = HAL_PRESS_VPAD_SET;
        name += 5;
        press.value = 1;
        Hal_PressValue( name, &press.value );
    } else if ( Hal_PressValue( name, &press.value ) ) {
        if ( strcmp( name, "x" ) != 0 && strcmp( name, "y" ) != 0 ) {
            Hal_PressError( entry, "only x and y take a value" );
        }
        press.kind = name[0] == 'x' ? HAL_PRESS_STICK_X : HAL_PRESS_STICK_Y;
        hal_scriptPorts |= 1 << press.port;
    } else {
        for ( i = 0; i < (s32)( sizeof( buttons ) / sizeof( buttons[0] ) ) && strcmp( buttons[i].name, name ) != 0;
              i++ ) {
        }
        if ( i == (s32)( sizeof( buttons ) / sizeof( buttons[0] ) ) ) {
            Hal_PressError( entry, "no such button" );
        }
        press.kind = HAL_PRESS_BUTTON;
        press.value = buttons[i].button;
        hal_scriptPorts |= 1 << press.port;
    }
    if ( strlen( name ) >= sizeof( press.name ) ) {
        Hal_PressError( entry, "name too long" );
    }
    snprintf( press.name, sizeof( press.name ), "%s", name );
    hal_presses = realloc( hal_presses, sizeof( halPress_t ) * ( hal_numPresses + 1 ) );
    hal_presses[hal_numPresses++] = press;
}

static void Hal_ParseScript( char *text ) {
    u32 lastStart = 0;
    char *p = text;

    while ( *p != '\0' ) {
        char *entry;

        if ( *p == '#' ) {
            p += strcspn( p, "\n" );
            continue;
        }
        if ( *p == ',' || *p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' ) {
            p++;
            continue;
        }
        entry = p;
        p += strcspn( p, ", \t\r\n#" );
        if ( *p != '\0' && *p != '#' ) {
            *p++ = '\0';
            Hal_ParseEntry( entry, &lastStart );
        } else {
            char save = *p;
            *p = '\0';
            Hal_ParseEntry( entry, &lastStart );
            *p = save;
        }
    }
}

static void Hal_ReadScript( void ) {
    const char *env = getenv( "SB64_PRESS" );
    char *text;

    if ( env == NULL ) {
        return;
    }
    if ( env[0] == '@' ) {
        FILE *f = fopen( env + 1, "rb" );
        long size;

        if ( f == NULL ) {
            fprintf( stderr, "sb64: SB64_PRESS: cannot open %s\n", env + 1 );
            exit( 1 );
        }
        fseek( f, 0, SEEK_END );
        size = ftell( f );
        fseek( f, 0, SEEK_SET );
        text = calloc( 1, (size_t)size + 1 );
        if ( fread( text, 1, (size_t)size, f ) != (size_t)size ) {
            fprintf( stderr, "sb64: SB64_PRESS: cannot read %s\n", env + 1 );
            exit( 1 );
        }
        fclose( f );
    } else {
        text = strdup( env );
    }
    Hal_ParseScript( text );
    free( text );
    hal_log( "hal_input: %d scripted entries\n", hal_numPresses );
}

/* the key and virtual gamepad entries that start or end at this retrace go to the devices */
static void Hal_RunScript( u32 now ) {
    s32 i;

    for ( i = 0; i < hal_numPresses; i++ ) {
        halPress_t *press = &hal_presses[i];
        s32 ok = 1;

        if ( now != press->start && now != press->end ) {
            continue;
        }
        switch ( press->kind ) {
        case HAL_PRESS_KEY:
            ok = IN_InjectKey( press->name, now == press->start );
            break;
        case HAL_PRESS_VPAD_ATTACH:
        case HAL_PRESS_VPAD_DETACH:
            if ( now == press->start ) {
                ok = IN_VirtualPad( press->kind == HAL_PRESS_VPAD_ATTACH );
                hal_log( "hal_input: virtual gamepad %s at retrace %u\n",
                         press->kind == HAL_PRESS_VPAD_ATTACH ? "attached" : "detached", now );
            }
            break;
        case HAL_PRESS_VPAD_SET:
            ok = IN_VirtualPadSet( press->name, now == press->start ? press->value : 0 );
            break;
        default:
            break;
        }
        if ( !ok ) {
            fprintf( stderr, "sb64: SB64_PRESS: %s \"%s\" at retrace %u: unknown, or no virtual gamepad\n",
                     press->kind == HAL_PRESS_KEY ? "key" : "vpad", press->name, now );
        }
    }
}

/* the direct entries active at this retrace, merged into port's pad */
static void Hal_ScriptPad( s32 port, u32 now, OSContPad *pad ) {
    s32 i;

    for ( i = 0; i < hal_numPresses; i++ ) {
        halPress_t *press = &hal_presses[i];

        if ( press->port != port || now < press->start || now >= press->end ) {
            continue;
        }
        switch ( press->kind ) {
        case HAL_PRESS_BUTTON:
            pad->button |= (u16)press->value;
            break;
        case HAL_PRESS_STICK_X:
            pad->stick_x = (s8)press->value;
            break;
        case HAL_PRESS_STICK_Y:
            pad->stick_y = (s8)press->value;
            break;
        default:
            break;
        }
    }
}

/* ===== Set-up and events ===== */

void hal_input_init( void ) {
    Hal_ReadScript();
    IN_Init( getenv( "SB64_HIDDEN" ) != NULL );
}

void hal_input_shutdown( void ) {
    IN_Shutdown();
    free( hal_presses );
}

s32 hal_input_poll( void ) {
    Hal_RunScript( hal_retrace_count() );
    return IN_Poll();
}

/* ===== Controllers ===== */

static OSContPad hal_pads[MAXCONTROLLERS];  /* the sample of the last osContStartReadData */

static s32 Hal_Connected( s32 port ) {
    inPad_t pad;

    return IN_Read( port, &pad ) || ( hal_scriptPorts >> port & 1 );
}

static void Hal_ContStatus( OSContStatus *data ) {
    s32 i;

    for ( i = 0; i < MAXCONTROLLERS; i++ ) {
        s32 connected = Hal_Connected( i );

        data[i].type = connected ? CONT_TYPE_NORMAL : 0;
        data[i].status = connected && IN_HasRumble( i ) ? CONT_CARD_ON : 0;
        data[i].errno = connected ? 0 : CONT_NO_RESPONSE_ERROR;
    }
}

s32 osContInit( OSMesgQueue *mq, u8 *bitpattern, OSContStatus *data ) {
    s32 i;

    Hal_ContStatus( data );
    *bitpattern = 0;
    for ( i = 0; i < MAXCONTROLLERS; i++ ) {
        if ( data[i].errno == 0 ) {
            *bitpattern |= 1 << i;
        }
    }
    hal_log( "hal_input: controllers 0x%X\n", *bitpattern );
    return 0;
}

s32 osContStartQuery( OSMesgQueue *mq ) {
    hal_raise_event( OS_EVENT_SI );
    return 0;
}

void osContGetQuery( OSContStatus *data ) {
    Hal_ContStatus( data );
}

s32 osContStartReadData( OSMesgQueue *mq ) {
    u32 now = hal_retrace_count();
    s32 i;

    for ( i = 0; i < MAXCONTROLLERS; i++ ) {
        OSContPad pad;
        inPad_t in;
        s32 connected = IN_Read( i, &in ) || ( hal_scriptPorts >> i & 1 );

        pad.button = in.buttons;
        pad.stick_x = in.stick_x;
        pad.stick_y = in.stick_y;
        Hal_ScriptPad( i, now, &pad );
        pad.errno = connected ? 0 : CONT_NO_RESPONSE_ERROR;
        if ( !connected ) {
            pad.button = 0;
            pad.stick_x = pad.stick_y = 0;
        }
        if ( pad.button != hal_pads[i].button || pad.stick_x != hal_pads[i].stick_x ||
             pad.stick_y != hal_pads[i].stick_y || pad.errno != hal_pads[i].errno ) {
            hal_log( "hal_input: port %d at retrace %u: buttons 0x%04X stick %d,%d%s\n", i + 1, now, pad.button,
                     pad.stick_x, pad.stick_y, connected ? "" : " (no controller)" );
        }
        hal_pads[i] = pad;
    }
    hal_raise_event( OS_EVENT_SI );
    return 0;
}

void osContGetReadData( OSContPad *data ) {
    s32 i;

    for ( i = 0; i < MAXCONTROLLERS; i++ ) {
        data[i] = hal_pads[i];
    }
}

s32 osContSetCh( u8 ch ) {
    return 0;
}

/* ===== Rumble Pak: a gamepad's rumble ===== */

s32 osMotorInit( OSMesgQueue *mq, OSPfs *pfs, int channel ) {
    pfs->queue = mq;
    pfs->channel = channel;
    pfs->status = 0;
    if ( channel < 0 || channel >= MAXCONTROLLERS || !IN_HasRumble( channel ) ) {
        return PFS_ERR_NOPACK;
    }
    return 0;
}

s32 __osMotorAccess( OSPfs *pfs, s32 flag ) {
    if ( pfs->channel < 0 || pfs->channel >= MAXCONTROLLERS || !IN_HasRumble( pfs->channel ) ) {
        return PFS_ERR_NOPACK;
    }
    IN_Rumble( pfs->channel, flag == MOTOR_START );
    return 0;
}
