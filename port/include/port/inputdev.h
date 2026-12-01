/*
inputdev.h -- the input devices behind hal_input.c: the keyboard and gamepads, mapped to N64 controller ports

hal_input.c (the libultra controller and Rumble Pak calls) reads each port through this interface; in_sdl.c
implements it on SDL3 (events, gamepad hotplug, rumble) with the bindings of the user's input config file
(docs/porting.md, stage 4). Plain C types only, so that the backend needs no libultra header.
*/

#ifndef PORT_INPUTDEV_H
#define PORT_INPUTDEV_H

#include <stdint.h>

#define IN_PORTS            4           /* the N64's controller ports */
#define IN_STICK_RANGE      80          /* a full stick deflection, as a standard controller reports it */

/* the button bits of a pad, as libultra's OSContPad.button has them (os_cont.h; hal_input.c checks them) */
#define IN_CR       0x0001
#define IN_CL       0x0002
#define IN_CD       0x0004
#define IN_CU       0x0008
#define IN_R        0x0010
#define IN_L        0x0020
#define IN_DRIGHT   0x0100
#define IN_DLEFT    0x0200
#define IN_DDOWN    0x0400
#define IN_DUP      0x0800
#define IN_START    0x1000
#define IN_Z        0x2000
#define IN_B        0x4000
#define IN_A        0x8000

typedef struct {
    uint16_t buttons;
    int8_t stick_x;                     /* -IN_STICK_RANGE (left) to IN_STICK_RANGE (right) */
    int8_t stick_y;                     /* -IN_STICK_RANGE (down) to IN_STICK_RANGE (up) */
} inPad_t;

/* opens the gamepad subsystem and the gamepads already plugged in, and reads the config file; background: take
   gamepad input while the window has no focus (a hidden window) */
void IN_Init( int background );
void IN_Shutdown( void );
/* handles the pending window, keyboard and gamepad events; returns 0 once the user closed the window or the
   system asked the program to quit (SDL_EVENT_QUIT: SIGINT, SIGTERM, log-off), with *quit set to which */
int IN_Poll( const char **quit );
/* the state of port (0-based) from every device bound to it; returns 0 when no device is */
int IN_Read( int port, inPad_t *pad );
/* whether port's gamepad can rumble (and rumble is on in the config) */
int IN_HasRumble( int port );
/* runs or stops the rumble motor of port's gamepad */
void IN_Rumble( int port, int on );
/* whether port's controller holds a Controller Pak (the config's controller_pak; port 1 by default) */
int IN_HasControllerPak( int port );
/* whether a port that owns both paks has both in its controller at once (pak_mode = both, the default), rather than
   one at a time that the pak swap input changes (pak_mode = swap) */
int IN_PaksTogether( void );
/* whether the pak swap input of port (keyboard.pak_swap, gamepad.pak_swap) went down since the last call; call it
   once a retrace for each port */
int IN_TakePakSwap( int port );

/* the port's own keys (keyboard.NAME, gamepad.NAME in the config file), from any device and port */
typedef enum {
    IN_HOT_SCREENSHOT,                  /* F12 */
    IN_HOT_FAST_FORWARD,                /* Tab, held */
    IN_HOT_FULLSCREEN,                  /* Alt+Return */
    IN_HOT_QUIT,                        /* Ctrl+Q; gamepad leftstick+rightstick (L3+R3) */
    IN_NUM_HOTKEYS
} inHotkey_t;

/* whether hotkey is held now */
int IN_HotkeyHeld( inHotkey_t hotkey );
/* whether hotkey went down since the last call (a gamepad chord: when its last input joined the others) */
int IN_TakeHotkey( inHotkey_t hotkey );
/* the binding, as the config file names it (Ctrl+Q, leftstick+rightstick), behind the last IN_TakeHotkey of hotkey
   that returned 1 */
const char *IN_HotkeyBy( inHotkey_t hotkey );
/* whether the window has the focus, by its focus events (1 until it loses it) */
int IN_Focused( void );

/* test hooks for SB64_PRESS: a key event through SDL's queue (SDL's scancode name, '_' for a space); a virtual
   SDL gamepad attached or detached, and set by input name (south, dpup, leftx, lefttrigger, ...) to value (0 or 1
   for a button, -32768 to 32767 for an axis); each returns 0 when the name is unknown */
int IN_InjectKey( const char *name, int down );
int IN_VirtualPad( int attach );
int IN_VirtualPadSet( const char *name, int value );
/* a window focus event (gained or lost) through SDL's queue */
void IN_InjectFocus( int gained );

#endif
