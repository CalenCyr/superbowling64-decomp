/*
settings.h -- the port's options (settings.cfg) and the config file reader that input.cfg shares

settings.cfg lives next to input.cfg in the data folder (Cfg_DataDir below; or SB64_SETTINGS=path), one
name = value a line, # comments; docs/porting.md ("Settings") lists every option. Without the file every option
keeps its default, which is the original look and behaviour. Plain C types only: the HAL's files and the SDL
backends both read it.
*/

#ifndef PORT_SETTINGS_H
#define PORT_SETTINGS_H

#include <stdio.h>

/* resolution: the internal resolution of the game's render targets */
#define SET_RES_WINDOW      0           /* the window's own pixels (its largest rectangle of the aspect) */

/* aspect: the shape of the screen; wider than 4:3, the 3D views see more at the sides (docs/porting.md, "Settings") */
#define SET_ASPECT_WINDOW   0.0f        /* the window's own shape */

/* frame_interpolation: frames drawn between the game's 30 a second (docs/porting.md, "Frame interpolation") */
#define SET_INTERP_OFF      0           /* the game's frames only */
#define SET_INTERP_60       1           /* one between each two: 60 a second */
#define SET_INTERP_DISPLAY  2           /* as many as the display's refresh shows (vsync) */

typedef struct {
    int resolution;                     /* 1-4: 320x240 times that; SET_RES_WINDOW (default 2, or SB64_SCALE) */
    int windowWidth, windowHeight;      /* the window's first size (default 320x240 times the resolution, or
                                           640x480 with SET_RES_WINDOW) */
    int fullscreen;                     /* borderless desktop fullscreen at start (default 0) */
    int msaa;                           /* samples per pixel of the render targets: 0, 2, 4 or 8 (default 0) */
    int skipIntro;                      /* the opening starts at the title, past the two logos (default 0) */
    int pauseOnFocusLoss;               /* game, audio and retrace clock stop while the window has no focus */
    float fastForwardSpeed;             /* retraces a 60th of a second while fast_forward is held (default 3) */
    float aspect;                       /* the screen's width / height: 4/3 (default, the original's), 16/9, 16/10,
                                           21/9; SET_ASPECT_WINDOW: the window's */
    int hudView;                        /* hud_anchor = view: a split-screen view's HUD keeps its place in the
                                           view as it widens (default 0, center: in the 4:3 screen) */
    int frameInterpolation;             /* frame_interpolation: SET_INTERP_OFF (default), SET_INTERP_60 (the
                                           retraces between the game's frames show frames interpolated between
                                           them) or SET_INTERP_DISPLAY (frames at the display's refresh) */
    char rom[4];                        /* the version whose ROM file is used when both versions' are found and none
                                           is named (main.c): "us" (default, a user ruling) or "jp" */
} portSettings_t;

extern portSettings_t port_settings;

/* reads settings.cfg (SB64_SETTINGS, or the data folder's) over the defaults; reports bad lines on stderr and skips
   them */
void Settings_Load( void );

/* a config file of name = value lines: path, or else file in the data folder; line gets each line's trimmed name
   and value and where (path:line, for messages); returns 0 when the file is missing, and then, with write, makes
   it holding what write prints (the defaults; atomically, never replacing a file) */
int Cfg_Read( const char *path, const char *file,
              void ( *line )( const char *name, const char *value, const char *where ),
              void ( *write )( FILE *f ) );
/* the data folder, with sub (a directory, created) appended, into out; 0 on failure. The data folder is the game's
   folder (the executable's; on macOS the one holding the .app) when files can be made there, else SDL's preference
   directory for the app sb64 (~/.local/share/sb64/ on Linux); it is chosen and printed on stderr at the first
   call */
int Cfg_DataDir( const char *sub, char *out, int size );
/* the game's folder, with a trailing separator, into out: the executable's, or on macOS the one holding the .app
   bundle; 0 when SDL can't tell */
int Cfg_GameDir( char *out, int size );

#endif
