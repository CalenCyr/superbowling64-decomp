/*
in_sdl.c -- the input devices (port/include/port/inputdev.h) on SDL3: the keyboard, gamepads with hotplug, rumble

Ports: the keyboard plays on keyboard_port (port 1 by default). Each gamepad takes the lowest port without a
gamepad when it is plugged in (the ones already plugged in at start, in SDL's order, then each hotplugged one) and
frees it when it is unplugged; a port's keyboard and gamepad are merged (buttons ORed, each stick axis from the
device that deflects it further). A port is connected while a device is bound to it.

Bindings come from the input config file (SB64_INPUT, or input.cfg in the data folder, settings.c's Cfg_DataDir;
read through its Cfg_Read, which writes the file with the defaults below when it is missing), whose lines override
the defaults below; its format is in docs/porting.md (stage 4). The keyboard's state is kept from its key events rather than SDL's keyboard state, so that the events SB64_PRESS injects drive it
the same way. Besides the N64 inputs, each port may own a Controller Pak (controller_pak), and has a pak swap input
(hal_input.c swaps the pak in its controller, with pak_mode = swap). The port's own hotkeys (screenshot, fast
forward, fullscreen, quit) come from any device; a keyboard hotkey may be a chord with modifiers (Alt+Return),
whose last key then belongs to the hotkey until it is released, and a gamepad hotkey a chord of inputs held
together on one gamepad (leftstick+rightstick), each of which stays whatever N64 input it is bound to. The window's
focus events are kept for pause_on_focus_loss.
*/

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "port/inputdev.h"
#include "port/settings.h"

#include "port/log.h"

#define IN_MAX_BINDS    4
#define IN_MAX_CHORD    4               /* inputs of a gamepad hotkey's chord */

/* ===== Bindings ===== */

/* the inputs a binding names: the N64 buttons, the pak swap (a player's hand at the controller's pak slot), then
   (keyboard only) the stick's directions and half tilt */
typedef enum {
    IN_BTN_A, IN_BTN_B, IN_BTN_Z, IN_BTN_L, IN_BTN_R, IN_BTN_START,
    IN_BTN_DUP, IN_BTN_DDOWN, IN_BTN_DLEFT, IN_BTN_DRIGHT,
    IN_BTN_CU, IN_BTN_CD, IN_BTN_CL, IN_BTN_CR,
    IN_NUM_BUTTONS,
    IN_PAK_SWAP = IN_NUM_BUTTONS,
    IN_NUM_PAD_INPUTS,
    IN_STICK_UP = IN_NUM_PAD_INPUTS, IN_STICK_DOWN, IN_STICK_LEFT, IN_STICK_RIGHT, IN_STICK_HALF,
    IN_NUM_INPUTS
} inInput_t;

static const struct {
    const char *name;
    uint16_t bit;
} in_inputs[IN_NUM_INPUTS] = {
    { "a", IN_A }, { "b", IN_B }, { "z", IN_Z }, { "l", IN_L }, { "r", IN_R }, { "start", IN_START },
    { "up", IN_DUP }, { "down", IN_DDOWN }, { "left", IN_DLEFT }, { "right", IN_DRIGHT },
    { "cu", IN_CU }, { "cd", IN_CD }, { "cl", IN_CL }, { "cr", IN_CR },
    { "pak_swap", 0 },
    { "stick_up", 0 }, { "stick_down", 0 }, { "stick_left", 0 }, { "stick_right", 0 }, { "stick_half", 0 },
};

/* a gamepad input: a button, an axis's positive or negative half (triggers are positive only) */
typedef enum { IN_SRC_NONE, IN_SRC_BUTTON, IN_SRC_AXIS_POS, IN_SRC_AXIS_NEG } inSrcKind_t;
typedef struct {
    uint8_t kind;
    uint8_t index;                      /* SDL_GamepadButton or SDL_GamepadAxis */
} inSrc_t;

/* gamepad input names: positional for the face buttons (south is Xbox A, Nintendo B, PlayStation cross) */
static const struct {
    const char *name;
    int button;
} in_buttonNames[] = {
    { "south", SDL_GAMEPAD_BUTTON_SOUTH }, { "east", SDL_GAMEPAD_BUTTON_EAST }, { "west", SDL_GAMEPAD_BUTTON_WEST },
    { "north", SDL_GAMEPAD_BUTTON_NORTH }, { "back", SDL_GAMEPAD_BUTTON_BACK }, { "guide", SDL_GAMEPAD_BUTTON_GUIDE },
    { "start", SDL_GAMEPAD_BUTTON_START }, { "leftstick", SDL_GAMEPAD_BUTTON_LEFT_STICK },
    { "rightstick", SDL_GAMEPAD_BUTTON_RIGHT_STICK }, { "leftshoulder", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER },
    { "rightshoulder", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER }, { "dpup", SDL_GAMEPAD_BUTTON_DPAD_UP },
    { "dpdown", SDL_GAMEPAD_BUTTON_DPAD_DOWN }, { "dpleft", SDL_GAMEPAD_BUTTON_DPAD_LEFT },
    { "dpright", SDL_GAMEPAD_BUTTON_DPAD_RIGHT }, { "misc1", SDL_GAMEPAD_BUTTON_MISC1 },
};
static const struct {
    const char *name;
    int axis;
} in_axisNames[] = {
    { "leftx", SDL_GAMEPAD_AXIS_LEFTX }, { "lefty", SDL_GAMEPAD_AXIS_LEFTY }, { "rightx", SDL_GAMEPAD_AXIS_RIGHTX },
    { "righty", SDL_GAMEPAD_AXIS_RIGHTY }, { "lefttrigger", SDL_GAMEPAD_AXIS_LEFT_TRIGGER },
    { "righttrigger", SDL_GAMEPAD_AXIS_RIGHT_TRIGGER },
};

/* the defaults; each config line replaces one input's list */
static const char *const in_defaultKeys[IN_NUM_INPUTS] = {
    "X", "C", "Z", "Q", "E", "Return",
    "W", "S", "A", "D",
    "I", "K", "J", "L",
    "P",
    "Up", "Down", "Left", "Right", "Left Shift",
};
static const char *const in_defaultPad[IN_NUM_PAD_INPUTS] = {
    "south", "west", "lefttrigger", "leftshoulder", "rightshoulder, righttrigger", "start",
    "dpup", "dpdown", "dpleft", "dpright",
    "-righty", "+righty, east", "-rightx, north", "+rightx",
    "back",
};

static SDL_Scancode in_keyBinds[IN_NUM_INPUTS][IN_MAX_BINDS];
static inSrc_t in_padBinds[IN_NUM_PAD_INPUTS][IN_MAX_BINDS];
static int in_padStick = 0;             /* the stick that is the N64 stick: 0 left, 1 right */
static int in_keyboardPort = 1;         /* 1-based; 0: the keyboard plays on no port */
static int in_rumbleOn = 1;
static int in_rumbleStrength = 100;     /* percent */
static int in_deadzone = 0;             /* percent of each gamepad stick axis, before the game's own */
static int in_stickRange = IN_STICK_RANGE;
static unsigned in_controllerPaks = 1;  /* bit per port (0-based) whose controller holds a Controller Pak */
static int in_paksTogether = 1;        /* pak_mode: both (1) or swap (0) */

/* the port's own keys (not N64 inputs): any device, any port. A keyboard binding may need modifiers
   (Alt+Return); a key that completes such a chord is the hotkey's until it is released, not an N64 input. A
   gamepad binding may be a chord of inputs joined by + (leftstick+rightstick), held together on one gamepad. */
#define IN_MOD_ALT      1
#define IN_MOD_CTRL     2
#define IN_MOD_SHIFT    4

static const char *const in_hotkeyNames[IN_NUM_HOTKEYS] = { "screenshot", "fast_forward", "fullscreen", "quit" };
static const char *const in_defaultHotKeys[IN_NUM_HOTKEYS] = { "F12", "Tab", "Alt+Return", "Ctrl+Q" };
/* quit: both sticks clicked (L3+R3), which no N64 input is bound to by default */
static const char *const in_defaultHotPad[IN_NUM_HOTKEYS] = { "none", "none", "none", "leftstick+rightstick" };

#define IN_BIND_TEXT    32              /* a binding as the config names it, for the log */

static struct {
    SDL_Scancode key;
    uint8_t mods;
    char text[IN_BIND_TEXT];
} in_hotKeyBinds[IN_NUM_HOTKEYS][IN_MAX_BINDS];
static struct {
    inSrc_t chord[IN_MAX_CHORD];        /* held together; IN_SRC_NONE ends it */
    char text[IN_BIND_TEXT];
} in_hotPadBinds[IN_NUM_HOTKEYS][IN_MAX_BINDS];

/* ===== Devices ===== */

static int in_keys[SDL_SCANCODE_COUNT];     /* held, from the key events */
static struct {
    SDL_Gamepad *pad;
    SDL_JoystickID id;
} in_pads[IN_PORTS];                         /* by port */

static int in_swapHeld[IN_PORTS];           /* the pak swap input held at the last IN_TakePakSwap */
static int in_keyChord[SDL_SCANCODE_COUNT];  /* held, and completed a hotkey chord: not an N64 input */
static int in_hotPressed[IN_NUM_HOTKEYS];    /* the hotkey's keys went down since the last IN_TakeHotkey */
static int in_hotPadHeld[IN_NUM_HOTKEYS];    /* its gamepad inputs were held at the last IN_TakeHotkey */
static const char *in_hotKeyBy[IN_NUM_HOTKEYS]; /* the keyboard binding that last pressed it */
static const char *in_hotBy[IN_NUM_HOTKEYS];   /* the binding behind the last IN_TakeHotkey that returned 1 */
static int in_focused = 1;                   /* the window's focus, from its events */

static SDL_JoystickID in_virtualId;          /* SB64_PRESS's virtual gamepad, 0 when none */
static SDL_Joystick *in_virtualJoystick;

static void IN_Trim( char **s, char **end ) {
    while ( *s < *end && isspace( (unsigned char)**s ) ) {
        ( *s )++;
    }
    while ( *end > *s && isspace( (unsigned char)( *end )[-1] ) ) {
        ( *end )--;
    }
}

static int IN_ParseKey( const char *name, SDL_Scancode *key ) {
    char buf[64];
    size_t i;

    for ( i = 0; name[i] != '\0' && i < sizeof( buf ) - 1; i++ ) {
        buf[i] = name[i] == '_' ? ' ' : name[i];
    }
    buf[i] = '\0';
    *key = SDL_GetScancodeFromName( buf );
    return *key != SDL_SCANCODE_UNKNOWN;
}

static int IN_ParseSrc( const char *name, inSrc_t *src ) {
    int sign = 0;
    size_t i;

    if ( *name == '+' || *name == '-' ) {
        sign = *name++ == '+' ? 1 : -1;
    }
    for ( i = 0; i < sizeof( in_axisNames ) / sizeof( in_axisNames[0] ); i++ ) {
        if ( SDL_strcasecmp( name, in_axisNames[i].name ) == 0 ) {
            src->kind = sign < 0 ? IN_SRC_AXIS_NEG : IN_SRC_AXIS_POS;
            src->index = (uint8_t)in_axisNames[i].axis;
            return 1;
        }
    }
    for ( i = 0; sign == 0 && i < sizeof( in_buttonNames ) / sizeof( in_buttonNames[0] ); i++ ) {
        if ( SDL_strcasecmp( name, in_buttonNames[i].name ) == 0 ) {
            src->kind = IN_SRC_BUTTON;
            src->index = (uint8_t)in_buttonNames[i].button;
            return 1;
        }
    }
    return 0;
}

/* a gamepad chord, inputs joined by + (leftstick+rightstick); an axis's sign stays its own (+righty+east) */
static int IN_ParseChord( const char *text, inSrc_t *chord ) {
    char name[64];
    const char *p = text;
    int n = 0;

    while ( *p != '\0' ) {
        const char *start = p;

        if ( *p == '+' || *p == '-' ) {
            p++;
        }
        p += strcspn( p, "+" );
        if ( n == IN_MAX_CHORD || p - start >= (int)sizeof( name ) ) {
            return 0;
        }
        SDL_memcpy( name, start, (size_t)( p - start ) );
        name[p - start] = '\0';
        if ( !IN_ParseSrc( name, &chord[n++] ) ) {
            return 0;
        }
        if ( *p == '+' && *++p == '\0' ) {
            return 0;
        }
    }
    return n != 0;
}

/* sets input's keyboard (gamepad: 0) or gamepad (1) bindings from a comma-separated list; "none" clears them */
static int IN_Bind( int gamepad, int input, const char *list, const char *where ) {
    char buf[256];
    char *p = buf;
    int n = 0;

    SDL_strlcpy( buf, list, sizeof( buf ) );
    if ( gamepad ) {
        memset( in_padBinds[input], 0, sizeof( in_padBinds[input] ) );
    } else {
        memset( in_keyBinds[input], 0, sizeof( in_keyBinds[input] ) );
    }
    while ( *p != '\0' ) {
        char *end = strchr( p, ',' );
        char *next = end != NULL ? end + 1 : p + strlen( p );
        char *s = p;

        if ( end == NULL ) {
            end = next;
        }
        IN_Trim( &s, &end );
        *end = '\0';
        if ( *s != '\0' && SDL_strcasecmp( s, "none" ) != 0 ) {
            int ok = n < IN_MAX_BINDS && ( gamepad ? IN_ParseSrc( s, &in_padBinds[input][n] )
                                                   : IN_ParseKey( s, &in_keyBinds[input][n] ) );
            if ( !ok ) {
                hal_print( "sb64: %s: no %s input \"%s\" (or more than %d)\n", where,
                           gamepad ? "gamepad" : "keyboard", s, IN_MAX_BINDS );
                return 0;
            }
            n++;
        }
        p = next;
    }
    return 1;
}

/* controller_pak's value: a comma-separated list of ports (1-4), or none */
static void IN_ParsePorts( const char *value, const char *where ) {
    char buf[64];
    char *p;

    in_controllerPaks = 0;
    SDL_strlcpy( buf, value, sizeof( buf ) );
    for ( p = strtok( buf, ", \t" ); p != NULL; p = strtok( NULL, ", \t" ) ) {
        int port = atoi( p );

        if ( port >= 1 && port <= IN_PORTS ) {
            in_controllerPaks |= 1u << ( port - 1 );
        } else if ( SDL_strcasecmp( p, "none" ) != 0 ) {
            hal_print( "sb64: %s: controller_pak: no port \"%s\"\n", where, p );
        }
    }
}

/* a hotkey's keyboard (gamepad: 0) or gamepad (1) bindings from a comma-separated list; a key may carry
   modifiers, Alt+, Ctrl+ and Shift+ (either side's key), and a gamepad binding be a chord (IN_ParseChord) */
static void IN_BindHotkey( int gamepad, int hotkey, const char *list, const char *where ) {
    char buf[256];
    char *p;
    int n = 0;

    SDL_strlcpy( buf, list, sizeof( buf ) );
    if ( gamepad ) {
        memset( in_hotPadBinds[hotkey], 0, sizeof( in_hotPadBinds[hotkey] ) );
    } else {
        memset( in_hotKeyBinds[hotkey], 0, sizeof( in_hotKeyBinds[hotkey] ) );
    }
    for ( p = strtok( buf, "," ); p != NULL; p = strtok( NULL, "," ) ) {
        char *end = p + strlen( p );
        uint8_t mods = 0;
        int ok;

        IN_Trim( &p, &end );
        *end = '\0';
        if ( *p == '\0' || SDL_strcasecmp( p, "none" ) == 0 ) {
            continue;
        }
        if ( n < IN_MAX_BINDS ) {
            SDL_strlcpy( gamepad ? in_hotPadBinds[hotkey][n].text : in_hotKeyBinds[hotkey][n].text, p, IN_BIND_TEXT );
        }
        if ( gamepad ) {
            ok = n < IN_MAX_BINDS && IN_ParseChord( p, in_hotPadBinds[hotkey][n].chord );
        } else {
            for ( ;; ) {
                if ( SDL_strncasecmp( p, "Alt+", 4 ) == 0 ) {
                    mods |= IN_MOD_ALT;
                    p += 4;
                } else if ( SDL_strncasecmp( p, "Ctrl+", 5 ) == 0 ) {
                    mods |= IN_MOD_CTRL;
                    p += 5;
                } else if ( SDL_strncasecmp( p, "Shift+", 6 ) == 0 ) {
                    mods |= IN_MOD_SHIFT;
                    p += 6;
                } else {
                    break;
                }
            }
            ok = n < IN_MAX_BINDS && IN_ParseKey( p, &in_hotKeyBinds[hotkey][n].key );
            if ( ok ) {
                in_hotKeyBinds[hotkey][n].mods = mods;
            }
        }
        if ( !ok ) {
            hal_print( "sb64: %s: no %s input \"%s\" (or more than %d)\n", where,
                       gamepad ? "gamepad" : "keyboard", p, IN_MAX_BINDS );
            if ( gamepad && n < IN_MAX_BINDS ) {
                memset( &in_hotPadBinds[hotkey][n], 0, sizeof( in_hotPadBinds[hotkey][n] ) );   /* a chord in part */
            }
            return;
        }
        n++;
    }
}

/* the modifiers held, from the key events */
static uint8_t IN_Mods( void ) {
    return ( in_keys[SDL_SCANCODE_LALT] || in_keys[SDL_SCANCODE_RALT] ? IN_MOD_ALT : 0 ) |
           ( in_keys[SDL_SCANCODE_LCTRL] || in_keys[SDL_SCANCODE_RCTRL] ? IN_MOD_CTRL : 0 ) |
           ( in_keys[SDL_SCANCODE_LSHIFT] || in_keys[SDL_SCANCODE_RSHIFT] ? IN_MOD_SHIFT : 0 );
}

/* key went down: counts the hotkeys it completes; a chord's key stops being an N64 input until it is released */
static void IN_HotkeyDown( SDL_Scancode key ) {
    uint8_t mods = IN_Mods();
    int i, j;

    for ( i = 0; i < IN_NUM_HOTKEYS; i++ ) {
        for ( j = 0; j < IN_MAX_BINDS && in_hotKeyBinds[i][j].key != SDL_SCANCODE_UNKNOWN; j++ ) {
            if ( in_hotKeyBinds[i][j].key == key && ( mods & in_hotKeyBinds[i][j].mods ) == in_hotKeyBinds[i][j].mods ) {
                in_hotPressed[i]++;
                in_hotKeyBy[i] = in_hotKeyBinds[i][j].text;
                if ( in_hotKeyBinds[i][j].mods != 0 ) {
                    in_keyChord[key] = 1;
                }
            }
        }
    }
}

static void IN_ConfigLine( const char *s, const char *value, const char *where ) {
    int i, gamepad;

    if ( strcmp( s, "keyboard_port" ) == 0 ) {
        in_keyboardPort = SDL_clamp( atoi( value ), 0, IN_PORTS );
    } else if ( strcmp( s, "rumble" ) == 0 ) {
        in_rumbleOn = atoi( value ) != 0;
    } else if ( strcmp( s, "rumble_strength" ) == 0 ) {
        in_rumbleStrength = SDL_clamp( atoi( value ), 0, 100 );
    } else if ( strcmp( s, "deadzone" ) == 0 ) {
        in_deadzone = SDL_clamp( atoi( value ), 0, 90 );
    } else if ( strcmp( s, "stick_range" ) == 0 ) {
        in_stickRange = SDL_clamp( atoi( value ), 1, 127 );
    } else if ( strcmp( s, "controller_pak" ) == 0 ) {
        IN_ParsePorts( value, where );
    } else if ( strcmp( s, "pak_mode" ) == 0 ) {
        if ( SDL_strcasecmp( value, "both" ) == 0 || SDL_strcasecmp( value, "swap" ) == 0 ) {
            in_paksTogether = SDL_strcasecmp( value, "both" ) == 0;
        } else {
            hal_print( "sb64: %s: pak_mode: \"%s\" is not both or swap\n", where, value );
        }
    } else if ( strcmp( s, "gamepad.stick" ) == 0 ) {
        in_padStick = SDL_strcasecmp( value, "right" ) == 0;
    } else if ( strncmp( s, "keyboard.", 9 ) == 0 || strncmp( s, "gamepad.", 8 ) == 0 ) {
        gamepad = s[0] == 'g';
        s += gamepad ? 8 : 9;
        for ( i = 0; i < IN_NUM_HOTKEYS; i++ ) {
            if ( strcmp( in_hotkeyNames[i], s ) == 0 ) {
                IN_BindHotkey( gamepad, i, value, where );
                return;
            }
        }
        for ( i = 0; i < ( gamepad ? IN_NUM_PAD_INPUTS : IN_NUM_INPUTS ) && strcmp( in_inputs[i].name, s ) != 0;
              i++ ) {
        }
        if ( i == ( gamepad ? IN_NUM_PAD_INPUTS : IN_NUM_INPUTS ) ) {
            hal_print( "sb64: %s: no N64 input \"%s\"\n", where, s );
            return;
        }
        IN_Bind( gamepad, i, value, where );
    } else {
        hal_print( "sb64: %s: unknown setting \"%s\"\n", where, s );
    }
}

/* a new input.cfg: every binding and option at its default, with its values */
static void IN_WriteConfig( FILE *f ) {
    int i;

    fputs( "# Super Bowling 64 (native port) controls: one name = value a line, # starts a comment.\n"
           "# Written with the defaults when it was missing; edit freely. A binding is a comma-separated list of\n"
           "# at most 4 inputs, or none. Keyboard: SDL key names (Return, Left Shift, Keypad 8, F1, ...); the\n"
           "# port's keys may need Alt+, Ctrl+ or Shift+. Gamepad: south east west north start back guide\n"
           "# leftshoulder rightshoulder leftstick rightstick dpup dpdown dpleft dpright misc1, or an axis's\n"
           "# half: +/-leftx, lefty, rightx, righty; lefttrigger, righttrigger. A gamepad binding of the port's\n"
           "# keys may be a chord, inputs held together: leftstick+rightstick.\n"
           "\n"
           "keyboard_port = 1              # 1-4: the port the keyboard plays on; 0: none\n"
           "gamepad.stick = left           # left or right: the stick that is the N64 stick\n",
           f );
    fputs( "deadzone = 0                   # 0-90: percent of each gamepad stick axis\n"
           "stick_range = 80               # 1-127: a full deflection\n"
           "rumble = 1                     # 0 or 1\n"
           "rumble_strength = 100          # 0-100 percent\n"
           "controller_pak = 1             # the ports whose controller holds a Controller Pak: 1,2 ... or none\n"
           "pak_mode = both                # both: every pak in at once; swap: one at a time, by pak_swap\n"
           "\n"
           "# N64 inputs (up, down, left, right: the D-pad; cu, cd, cl, cr: the C buttons)\n",
           f );
    for ( i = 0; i < IN_NUM_INPUTS; i++ ) {
        fprintf( f, "keyboard.%s = %s\n", in_inputs[i].name, in_defaultKeys[i] );
    }
    for ( i = 0; i < IN_NUM_PAD_INPUTS; i++ ) {
        fprintf( f, "gamepad.%s = %s\n", in_inputs[i].name, in_defaultPad[i] );
    }
    fputs( "\n# the port's keys: any device, any port\n", f );
    for ( i = 0; i < IN_NUM_HOTKEYS; i++ ) {
        fprintf( f, "keyboard.%s = %s\n", in_hotkeyNames[i], in_defaultHotKeys[i] );
    }
    for ( i = 0; i < IN_NUM_HOTKEYS; i++ ) {
        fprintf( f, "gamepad.%s = %s\n", in_hotkeyNames[i], in_defaultHotPad[i] );
    }
}

static void IN_ReadConfig( void ) {
    int i;

    for ( i = 0; i < IN_NUM_INPUTS; i++ ) {
        IN_Bind( 0, i, in_defaultKeys[i], "defaults" );
        if ( i < IN_NUM_PAD_INPUTS ) {
            IN_Bind( 1, i, in_defaultPad[i], "defaults" );
        }
    }
    for ( i = 0; i < IN_NUM_HOTKEYS; i++ ) {
        IN_BindHotkey( 0, i, in_defaultHotKeys[i], "defaults" );
        IN_BindHotkey( 1, i, in_defaultHotPad[i], "defaults" );
    }
    Cfg_Read( getenv( "SB64_INPUT" ), "input.cfg", IN_ConfigLine, IN_WriteConfig );
}

/* ===== Gamepads ===== */

static void IN_AddPad( SDL_JoystickID id ) {
    int port;

    for ( port = 0; port < IN_PORTS; port++ ) {
        if ( in_pads[port].pad != NULL && in_pads[port].id == id ) {
            return;
        }
    }
    for ( port = 0; port < IN_PORTS && in_pads[port].pad != NULL; port++ ) {
    }
    if ( port == IN_PORTS ) {
        hal_log( "in_sdl: gamepad %u ignored: every port has one\n", (unsigned)id );
        return;
    }
    if ( ( in_pads[port].pad = SDL_OpenGamepad( id ) ) == NULL ) {
        hal_print( "sb64: cannot open gamepad %u: %s\n", (unsigned)id, SDL_GetError() );
        return;
    }
    in_pads[port].id = id;
    SDL_SetGamepadPlayerIndex( in_pads[port].pad, port );
    hal_log( "in_sdl: gamepad \"%s\" on port %d%s\n", SDL_GetGamepadName( in_pads[port].pad ), port + 1,
             IN_HasRumble( port ) ? ", rumble" : "" );
}

static void IN_RemovePad( SDL_JoystickID id ) {
    int port;

    for ( port = 0; port < IN_PORTS; port++ ) {
        if ( in_pads[port].pad != NULL && in_pads[port].id == id ) {
            hal_log( "in_sdl: gamepad on port %d unplugged\n", port + 1 );
            SDL_CloseGamepad( in_pads[port].pad );
            in_pads[port].pad = NULL;
            in_pads[port].id = 0;
        }
    }
}

/* an axis's value as an N64 stick value: the config's dead zone, then scaled to the stick range */
static int IN_ScaleAxis( int value ) {
    float f = value / 32767.0f;
    float dz = in_deadzone / 100.0f;
    float mag = f < 0 ? -f : f;

    if ( mag > 1.0f ) {
        mag = 1.0f;
    }
    if ( mag <= dz ) {
        return 0;
    }
    mag = ( mag - dz ) / ( 1.0f - dz );
    return (int)( ( f < 0 ? -mag : mag ) * in_stickRange + ( f < 0 ? -0.5f : 0.5f ) );
}

static int IN_SrcHeld( SDL_Gamepad *pad, const inSrc_t *src ) {
    int v;

    switch ( src->kind ) {
    case IN_SRC_BUTTON:
        return SDL_GetGamepadButton( pad, (SDL_GamepadButton)src->index );
    case IN_SRC_AXIS_POS:
    case IN_SRC_AXIS_NEG:
        v = SDL_GetGamepadAxis( pad, (SDL_GamepadAxis)src->index );
        return src->kind == IN_SRC_AXIS_POS ? v > 16384 : v < -16384;
    }
    return 0;
}

/* ===== The interface ===== */

void IN_Init( int background ) {
    SDL_JoystickID *ids;
    int i, count;

    IN_ReadConfig();
    if ( background ) {
        SDL_SetHint( SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1" );
    }
    if ( !SDL_InitSubSystem( SDL_INIT_GAMEPAD ) ) {
        hal_print( "sb64: no gamepads: %s\n", SDL_GetError() );
        return;
    }
    if ( ( ids = SDL_GetGamepads( &count ) ) != NULL ) {
        for ( i = 0; i < count; i++ ) {
            IN_AddPad( ids[i] );
        }
        SDL_free( ids );
    }
}

void IN_Shutdown( void ) {
    int port;

    for ( port = 0; port < IN_PORTS; port++ ) {
        if ( in_pads[port].pad != NULL ) {
            SDL_CloseGamepad( in_pads[port].pad );
            in_pads[port].pad = NULL;
        }
    }
    IN_VirtualPad( 0 );
    SDL_QuitSubSystem( SDL_INIT_GAMEPAD );
}

int IN_Poll( const char **quit ) {
    SDL_Event event;
    int open = 1;

    while ( SDL_PollEvent( &event ) ) {
        switch ( event.type ) {
        case SDL_EVENT_QUIT:
            /* the last window closed, or the system's request: SIGINT or SIGTERM (SDL's handlers), log-off */
            if ( open ) {
                *quit = "quit event";
            }
            open = 0;
            break;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            /* the window's close button, Alt+F4 */
            if ( open ) {
                *quit = "window closed";
            }
            open = 0;
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if ( event.key.scancode < SDL_SCANCODE_COUNT ) {
                in_keys[event.key.scancode] = event.key.down;
                if ( event.key.down && !event.key.repeat ) {
                    IN_HotkeyDown( event.key.scancode );
                } else if ( !event.key.down ) {
                    in_keyChord[event.key.scancode] = 0;
                }
            }
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            memset( in_keys, 0, sizeof( in_keys ) );    /* the key-up events go to the other window */
            memset( in_keyChord, 0, sizeof( in_keyChord ) );
            in_focused = 0;
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            in_focused = 1;
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            IN_AddPad( event.gdevice.which );
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            IN_RemovePad( event.gdevice.which );
            break;
        }
    }
    return open;
}

/* the axis value of the larger magnitude */
static int IN_Larger( int a, int b ) {
    return ( a < 0 ? -a : a ) >= ( b < 0 ? -b : b ) ? a : b;
}

int IN_Read( int port, inPad_t *pad ) {
    SDL_Gamepad *gp = in_pads[port].pad;
    int connected = 0, x = 0, y = 0;
    int i, j;

    pad->buttons = 0;
    if ( in_keyboardPort == port + 1 ) {
        int range = in_stickRange;

        connected = 1;
        for ( i = 0; i < IN_NUM_INPUTS; i++ ) {
            int held = 0;

            for ( j = 0; j < IN_MAX_BINDS && in_keyBinds[i][j] != SDL_SCANCODE_UNKNOWN; j++ ) {
                held |= in_keys[in_keyBinds[i][j]] && !in_keyChord[in_keyBinds[i][j]];
            }
            if ( !held ) {
                continue;
            }
            switch ( i ) {
            case IN_STICK_UP:       y++; break;
            case IN_STICK_DOWN:     y--; break;
            case IN_STICK_LEFT:     x--; break;
            case IN_STICK_RIGHT:    x++; break;
            case IN_STICK_HALF:     range = in_stickRange / 2; break;
            case IN_PAK_SWAP:       break;
            default:                pad->buttons |= in_inputs[i].bit; break;
            }
        }
        x *= range;
        y *= range;
    }
    if ( gp != NULL ) {
        connected = 1;
        for ( i = 0; i < IN_NUM_BUTTONS; i++ ) {
            for ( j = 0; j < IN_MAX_BINDS && in_padBinds[i][j].kind != IN_SRC_NONE; j++ ) {
                if ( IN_SrcHeld( gp, &in_padBinds[i][j] ) ) {
                    pad->buttons |= in_inputs[i].bit;
                }
            }
        }
        x = IN_Larger( x, IN_ScaleAxis( SDL_GetGamepadAxis( gp, in_padStick ? SDL_GAMEPAD_AXIS_RIGHTX
                                                                              : SDL_GAMEPAD_AXIS_LEFTX ) ) );
        /* SDL's y axis grows downwards, the N64's upwards */
        y = IN_Larger( y, -IN_ScaleAxis( SDL_GetGamepadAxis( gp, in_padStick ? SDL_GAMEPAD_AXIS_RIGHTY
                                                                               : SDL_GAMEPAD_AXIS_LEFTY ) ) );
    }
    pad->stick_x = (int8_t)SDL_clamp( x, -128, 127 );
    pad->stick_y = (int8_t)SDL_clamp( y, -128, 127 );
    return connected;
}

int IN_HasRumble( int port ) {
    SDL_Gamepad *gp = in_pads[port].pad;

    return in_rumbleOn && gp != NULL &&
           SDL_GetBooleanProperty( SDL_GetGamepadProperties( gp ), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false );
}

void IN_Rumble( int port, int on ) {
    Uint16 strength = (Uint16)( 0xFFFF * in_rumbleStrength / 100 );

    if ( IN_HasRumble( port ) ) {
        /* the motor runs until the game stops it; the duration only bounds it should the game stall */
        SDL_RumbleGamepad( in_pads[port].pad, on ? strength : 0, on ? strength : 0, on ? 1000 : 0 );
    }
}

int IN_HasControllerPak( int port ) {
    return in_controllerPaks >> port & 1;
}

int IN_PaksTogether( void ) {
    return in_paksTogether;
}

int IN_TakePakSwap( int port ) {
    SDL_Gamepad *gp = in_pads[port].pad;
    int held = 0, was = in_swapHeld[port];
    int j;

    if ( in_keyboardPort == port + 1 ) {
        for ( j = 0; j < IN_MAX_BINDS && in_keyBinds[IN_PAK_SWAP][j] != SDL_SCANCODE_UNKNOWN; j++ ) {
            held |= in_keys[in_keyBinds[IN_PAK_SWAP][j]];
        }
    }
    if ( gp != NULL ) {
        for ( j = 0; j < IN_MAX_BINDS && in_padBinds[IN_PAK_SWAP][j].kind != IN_SRC_NONE; j++ ) {
            held |= IN_SrcHeld( gp, &in_padBinds[IN_PAK_SWAP][j] );
        }
    }
    in_swapHeld[port] = held;
    return held && !was;
}

/* whether every input of chord is held on pad */
static int IN_ChordHeld( SDL_Gamepad *pad, const inSrc_t *chord ) {
    int k;

    for ( k = 0; k < IN_MAX_CHORD && chord[k].kind != IN_SRC_NONE; k++ ) {
        if ( !IN_SrcHeld( pad, &chord[k] ) ) {
            return 0;
        }
    }
    return k != 0;
}

/* the gamepad binding of hotkey that is held on some port (every input of its chord on one gamepad), or NULL */
static const char *IN_HotPadHeld( int hotkey ) {
    int port, j;

    for ( port = 0; port < IN_PORTS; port++ ) {
        for ( j = 0; in_pads[port].pad != NULL && j < IN_MAX_BINDS &&
                     in_hotPadBinds[hotkey][j].chord[0].kind != IN_SRC_NONE;
              j++ ) {
            if ( IN_ChordHeld( in_pads[port].pad, in_hotPadBinds[hotkey][j].chord ) ) {
                return in_hotPadBinds[hotkey][j].text;
            }
        }
    }
    return NULL;
}

int IN_HotkeyHeld( inHotkey_t hotkey ) {
    uint8_t mods = IN_Mods();
    int j;

    for ( j = 0; j < IN_MAX_BINDS && in_hotKeyBinds[hotkey][j].key != SDL_SCANCODE_UNKNOWN; j++ ) {
        if ( in_keys[in_hotKeyBinds[hotkey][j].key] &&
             ( mods & in_hotKeyBinds[hotkey][j].mods ) == in_hotKeyBinds[hotkey][j].mods ) {
            return 1;
        }
    }
    return IN_HotPadHeld( hotkey ) != NULL;
}

int IN_TakeHotkey( inHotkey_t hotkey ) {
    const char *pad = IN_HotPadHeld( hotkey );
    int padPressed = pad != NULL && !in_hotPadHeld[hotkey];
    int pressed = in_hotPressed[hotkey] != 0 || padPressed;

    if ( pressed ) {
        in_hotBy[hotkey] = in_hotPressed[hotkey] != 0 ? in_hotKeyBy[hotkey] : pad;
    }
    in_hotPressed[hotkey] = 0;
    in_hotPadHeld[hotkey] = pad != NULL;
    return pressed;
}

const char *IN_HotkeyBy( inHotkey_t hotkey ) {
    return in_hotBy[hotkey] != NULL ? in_hotBy[hotkey] : "";
}

int IN_Focused( void ) {
    return in_focused;
}

/* ===== Test hooks ===== */

int IN_InjectKey( const char *name, int down ) {
    SDL_Event event;
    SDL_Scancode key;

    if ( !IN_ParseKey( name, &key ) ) {
        return 0;
    }
    SDL_zero( event );
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.timestamp = SDL_GetTicksNS();
    event.key.scancode = key;
    event.key.key = SDL_GetKeyFromScancode( key, SDL_KMOD_NONE, false );
    event.key.down = down != 0;
    SDL_PushEvent( &event );
    return 1;
}

void IN_InjectFocus( int gained ) {
    SDL_Event event;

    SDL_zero( event );
    event.type = gained ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_FOCUS_LOST;
    event.window.timestamp = SDL_GetTicksNS();
    SDL_PushEvent( &event );
}

static bool SDLCALL IN_VirtualRumble( void *userdata, Uint16 low, Uint16 high ) {
    static Uint16 last = 0;

    if ( ( low != 0 ) != ( last != 0 ) ) {
        hal_log( "in_sdl: virtual gamepad rumble %s (0x%04X, 0x%04X)\n", low != 0 ? "on" : "off", low, high );
    }
    last = low;
    return true;
}

int IN_VirtualPad( int attach ) {
    SDL_VirtualJoystickDesc desc;

    if ( !attach ) {
        if ( in_virtualId != 0 ) {
            SDL_CloseJoystick( in_virtualJoystick );
            SDL_DetachVirtualJoystick( in_virtualId );
            in_virtualJoystick = NULL;
            in_virtualId = 0;
        }
        return 1;
    }
    if ( in_virtualId != 0 ) {
        return 1;
    }
    SDL_INIT_INTERFACE( &desc );
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
    desc.button_mask = ( 1u << desc.nbuttons ) - 1;
    desc.axis_mask = ( 1u << desc.naxes ) - 1;
    desc.name = "sb64 virtual gamepad";
    desc.Rumble = IN_VirtualRumble;
    if ( ( in_virtualId = SDL_AttachVirtualJoystick( &desc ) ) == 0 ||
         ( in_virtualJoystick = SDL_OpenJoystick( in_virtualId ) ) == NULL ) {
        hal_print( "sb64: no virtual gamepad: %s\n", SDL_GetError() );
        in_virtualId = 0;
        return 0;
    }
    return 1;
}

int IN_VirtualPadSet( const char *name, int value ) {
    inSrc_t src;

    if ( in_virtualJoystick == NULL || !IN_ParseSrc( name, &src ) ) {
        return 0;
    }
    /* the virtual joystick's buttons and axes are SDL's gamepad ones, in order (its masks are contiguous) */
    if ( src.kind == IN_SRC_BUTTON ) {
        SDL_SetJoystickVirtualButton( in_virtualJoystick, src.index, value != 0 );
    } else {
        SDL_SetJoystickVirtualAxis( in_virtualJoystick, src.index, (Sint16)SDL_clamp( value, -32768, 32767 ) );
    }
    return 1;
}
