/*
settings.c -- the port's options (settings.cfg, port/include/port/settings.h) and the config file reader

The reader is the one input.cfg uses too (in_sdl.c): one name = value a line, # starts a comment, white space
around names and values is dropped. A missing file is written with every option at its default, each with a comment
listing its values, so the user has one to edit; an existing file is never written. A setting's environment variable, where it has one, overrides the file (for
testing): SB64_SCALE the resolution.
*/

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#ifndef _WIN32
#include <unistd.h>
#endif

#include "port/settings.h"

#include "port/log.h"

portSettings_t port_settings = {
    2,                  /* resolution: 2x, a 640x480 target */
    0, 0,               /* the window: the resolution's size */
    0,                  /* windowed */
    0,                  /* no multisampling */
    0,                  /* the opening's logos play */
    0,                  /* the game runs on without focus */
    3.0f,               /* fast forward: three times the speed */
    4.0f / 3.0f,        /* the original's 4:3 screen */
    0,                  /* the HUD in the centred 4:3 screen */
    0,                  /* no frame interpolation: the game's 30 frames a second */
    "us",               /* both ROMs found: the US one */
};

/* ===== The reader ===== */

static void Cfg_Trim( char **s, char **end ) {
    while ( *s < *end && isspace( (unsigned char)**s ) ) {
        ( *s )++;
    }
    while ( *end > *s && isspace( (unsigned char)( *end )[-1] ) ) {
        ( *end )--;
    }
}

/* ===== The data folder ===== */

/* the game's folder: the executable's, or on macOS the one that holds the .app bundle (SDL_GetBasePath gives the
   bundle's Contents/Resources/), or for a Linux AppImage the one that holds the .AppImage file; with a trailing
   separator */
int Cfg_GameDir( char *out, int size ) {
    const char *base = SDL_GetBasePath();
    char *app;

    if ( base == NULL ) {
        return 0;
    }
    SDL_strlcpy( out, base, (size_t)size );
#ifdef __linux__
    {
        /* an AppImage runs from its image, mounted read-only (or extracted) at APPDIR for as long as it runs; its
           runtime names the file in APPIMAGE. Only when the executable is inside APPDIR: a program started from
           an AppImage inherits both variables */
        const char *image = getenv( "APPIMAGE" ), *appdir = getenv( "APPDIR" ), *slash;

        if ( image != NULL && appdir != NULL && appdir[0] != '\0' &&
             SDL_strncmp( base, appdir, SDL_strlen( appdir ) ) == 0 && ( slash = SDL_strrchr( image, '/' ) ) != NULL &&
             (int)( slash - image ) + 2 <= size ) {
            SDL_memcpy( out, image, (size_t)( slash - image ) + 1 );
            out[slash - image + 1] = '\0';
        }
    }
#endif
#ifdef __APPLE__
    if ( ( app = SDL_strstr( out, ".app/Contents/" ) ) != NULL ) {
        app[0] = '\0';
        if ( ( app = SDL_strrchr( out, '/' ) ) != NULL ) {
            app[1] = '\0';
        }
    }
#else
    (void)app;
#endif
    return 1;
}

/* whether files can be made in dir: one is created and removed (access() can't see every reason a write fails) */
static int Cfg_Writable( const char *dir ) {
    char path[1100];
    FILE *f;

    SDL_snprintf( path, sizeof( path ), "%s.sb64-write-test", dir );
    if ( ( f = fopen( path, "wb" ) ) == NULL ) {
        return 0;
    }
    if ( fclose( f ) != 0 ) {
        remove( path );
        return 0;
    }
    return remove( path ) == 0;
}

/* whether dir (with a trailing separator) is a folder that holds many apps, where the game's files would lie loose
   among them: on macOS /Applications/ (writable by administrators) and ~/Applications/. Never on other platforms */
static int Cfg_SharedAppFolder( const char *dir ) {
#ifdef __APPLE__
    const char *home = getenv( "HOME" );
    char user[1024];

    if ( SDL_strcmp( dir, "/Applications/" ) == 0 ) {
        return 1;
    }
    if ( home != NULL && home[0] != '\0' ) {
        SDL_snprintf( user, sizeof( user ), "%s%sApplications/", home,
                      home[SDL_strlen( home ) - 1] == '/' ? "" : "/" );
        if ( SDL_strcmp( dir, user ) == 0 ) {
            return 1;
        }
    }
#else
    (void)dir;
#endif
    return 0;
}

/* the data folder (settings.cfg, input.cfg, saves/, screenshots/), chosen once: the game's folder when files can be
   made there and it isn't a shared applications folder (portable), else SDL's preference directory for the app
   sb64 (per-user: ~/.local/share/sb64/ on Linux); NULL when neither is available. A packaged build opens its log
   there (sb64.log) before printing the choice */
static const char *Cfg_DataFolder( void ) {
    static char dir[1024];
    static int chosen;

    if ( !chosen ) {
        char *pref;
        int shared = 0;

        chosen = 1;
        if ( Cfg_GameDir( dir, sizeof( dir ) ) && !( shared = Cfg_SharedAppFolder( dir ) ) && Cfg_Writable( dir ) ) {
#ifdef SB64_PACKAGE
            hal_log_open( dir );
#endif
            hal_print( "sb64: data folder %s (portable)\n", dir );
        } else if ( ( pref = SDL_GetPrefPath( "", "sb64" ) ) != NULL ) {
            SDL_strlcpy( dir, pref, sizeof( dir ) );
            SDL_free( pref );
#ifdef SB64_PACKAGE
            hal_log_open( dir );
#endif
            hal_print( "sb64: data folder %s (per-user, game folder %s)\n", dir,
                       shared ? "is an Applications folder" : "not writable" );
        } else {
            dir[0] = '\0';
            hal_print( "sb64: no data folder (%s)\n", SDL_GetError() );
        }
    }
    return dir[0] != '\0' ? dir : NULL;
}

int Cfg_DataDir( const char *sub, char *out, int size ) {
    const char *dir = Cfg_DataFolder();

    if ( dir == NULL ) {
        return 0;
    }
    SDL_snprintf( out, (size_t)size, "%s%s", dir, sub != NULL ? sub : "" );
    if ( sub != NULL && *sub != '\0' && !SDL_CreateDirectory( out ) ) {
        return 0;
    }
    return 1;
}

/* makes path holding what write prints, unless a file is there: written whole to a temporary file, then moved into
   place without replacing one (a hard link on POSIX, whose rename would replace it; rename on Windows, whose CRT
   refuses an existing name), so neither a half-written file nor a replaced one is ever seen */
static void Cfg_WriteNew( const char *path, void ( *write )( FILE *f ) ) {
    char tmp[1100];
    FILE *f;
    int ok;

    SDL_snprintf( tmp, sizeof( tmp ), "%s.tmp", path );
    if ( ( f = fopen( tmp, "w" ) ) == NULL ) {
        hal_print( "sb64: can't write %s: %s\n", tmp, strerror( errno ) );
        return;
    }
    write( f );
    ok = !ferror( f );
    if ( fclose( f ) != 0 || !ok ) {
        hal_print( "sb64: can't write %s\n", tmp );
        remove( tmp );
        return;
    }
#ifdef _WIN32
    ok = rename( tmp, path ) == 0;
#else
    if ( link( tmp, path ) == 0 ) {
        ok = 1;
    } else if ( errno == EEXIST ) {
        ok = 0;
    } else if ( ( f = fopen( path, "r" ) ) != NULL ) {
        fclose( f );
        errno = EEXIST;
        ok = 0;
    } else {
        ok = rename( tmp, path ) == 0;  /* a file system without hard links (FAT), and the file still missing */
    }
#endif
    remove( tmp );
    if ( ok ) {
        hal_print( "sb64: wrote %s with the defaults\n", path );
    } else {
        hal_print( "sb64: can't write %s: %s\n", path, strerror( errno ) );
    }
}

int Cfg_Read( const char *path, const char *file,
              void ( *line )( const char *name, const char *value, const char *where ),
              void ( *write )( FILE *f ) ) {
    char full[1024], buf[512], where[1100];
    FILE *f;
    int n = 0;

    if ( path == NULL ) {
        if ( !Cfg_DataDir( NULL, full, sizeof( full ) - 64 ) ) {
            return 0;
        }
        SDL_strlcat( full, file, sizeof( full ) );
        path = full;
    }
    if ( ( f = fopen( path, "r" ) ) == NULL ) {
        hal_log( "settings: no %s\n", path );
        if ( errno == ENOENT && write != NULL ) {
            Cfg_WriteNew( path, write );
        }
        return 0;
    }
    while ( fgets( buf, sizeof( buf ), f ) != NULL ) {
        char *s = buf, *end, *eq, *value, *vend;

        SDL_snprintf( where, sizeof( where ), "%s:%d", path, ++n );
        buf[strcspn( buf, "\r\n" )] = '\0';
        if ( ( end = strchr( buf, '#' ) ) == NULL ) {
            end = buf + strlen( buf );
        }
        Cfg_Trim( &s, &end );
        *end = '\0';
        if ( *s == '\0' ) {
            continue;
        }
        if ( ( eq = strchr( s, '=' ) ) == NULL ) {
            hal_print( "sb64: %s: expected name = value\n", where );
            continue;
        }
        value = eq + 1;
        vend = end;
        Cfg_Trim( &value, &vend );
        *vend = '\0';
        end = eq;
        Cfg_Trim( &s, &end );
        *end = '\0';
        line( s, value, where );
    }
    fclose( f );
    hal_log( "settings: %s read\n", path );
    return 1;
}

/* ===== settings.cfg ===== */

/* a 0 or 1 value */
static int Settings_Bool( const char *name, const char *value, const char *where, int *out ) {
    if ( strcmp( value, "0" ) == 0 || strcmp( value, "1" ) == 0 ) {
        *out = value[0] == '1';
        return 1;
    }
    hal_print( "sb64: %s: %s: \"%s\" is not 0 or 1\n", where, name, value );
    return 0;
}

static void Settings_Line( const char *name, const char *value, const char *where ) {
    portSettings_t *s = &port_settings;

    if ( strcmp( name, "resolution" ) == 0 ) {
        if ( SDL_strcasecmp( value, "window" ) == 0 ) {
            s->resolution = SET_RES_WINDOW;
        } else if ( value[0] >= '1' && value[0] <= '4' && ( value[1] == 'x' || value[1] == 'X' ) &&
                    value[2] == '\0' ) {
            s->resolution = value[0] - '0';
        } else {
            hal_print( "sb64: %s: resolution: \"%s\" is not 1x, 2x, 3x, 4x or window\n", where, value );
        }
    } else if ( strcmp( name, "window_size" ) == 0 ) {
        int w, h;

        if ( SDL_strcasecmp( value, "auto" ) == 0 ) {
            s->windowWidth = 0;
            s->windowHeight = 0;
        } else if ( sscanf( value, "%dx%d", &w, &h ) == 2 && w >= 160 && h >= 120 && w <= 16384 && h <= 16384 ) {
            s->windowWidth = w;
            s->windowHeight = h;
        } else {
            hal_print( "sb64: %s: window_size: \"%s\" is not WIDTHxHEIGHT or auto\n", where, value );
        }
    } else if ( strcmp( name, "fullscreen" ) == 0 ) {
        Settings_Bool( name, value, where, &s->fullscreen );
    } else if ( strcmp( name, "msaa" ) == 0 ) {
        int n = atoi( value );

        if ( ( n == 0 || n == 2 || n == 4 || n == 8 ) && isdigit( (unsigned char)value[0] ) ) {
            s->msaa = n;
        } else {
            hal_print( "sb64: %s: msaa: \"%s\" is not 0, 2, 4 or 8\n", where, value );
        }
    } else if ( strcmp( name, "skip_intro" ) == 0 ) {
        Settings_Bool( name, value, where, &s->skipIntro );
    } else if ( strcmp( name, "pause_on_focus_loss" ) == 0 ) {
        Settings_Bool( name, value, where, &s->pauseOnFocusLoss );
    } else if ( strcmp( name, "fast_forward_speed" ) == 0 ) {
        float f = (float)atof( value );

        if ( f >= 1.0f && f <= 16.0f ) {
            s->fastForwardSpeed = f;
        } else {
            hal_print( "sb64: %s: fast_forward_speed: \"%s\" is not 1 to 16\n", where, value );
        }
    } else if ( strcmp( name, "aspect" ) == 0 ) {
        static const struct {
            const char *name;
            float aspect;
        } aspects[] = { { "4:3", 4.0f / 3.0f }, { "16:9", 16.0f / 9.0f }, { "16:10", 16.0f / 10.0f },
                        { "21:9", 21.0f / 9.0f }, { "window", SET_ASPECT_WINDOW } };
        size_t i;

        for ( i = 0; i < sizeof( aspects ) / sizeof( aspects[0] ); i++ ) {
            if ( SDL_strcasecmp( value, aspects[i].name ) == 0 ) {
                s->aspect = aspects[i].aspect;
                break;
            }
        }
        if ( i == sizeof( aspects ) / sizeof( aspects[0] ) ) {
            hal_print( "sb64: %s: aspect: \"%s\" is not 4:3, 16:9, 16:10, 21:9 or window\n", where, value );
        }
    } else if ( strcmp( name, "hud_anchor" ) == 0 ) {
        if ( SDL_strcasecmp( value, "center" ) == 0 || SDL_strcasecmp( value, "view" ) == 0 ) {
            s->hudView = SDL_strcasecmp( value, "view" ) == 0;
        } else {
            hal_print( "sb64: %s: hud_anchor: \"%s\" is not center or view\n", where, value );
        }
    } else if ( strcmp( name, "frame_interpolation" ) == 0 ) {
        if ( SDL_strcasecmp( value, "display" ) == 0 ) {
            s->frameInterpolation = SET_INTERP_DISPLAY;
        } else if ( strcmp( value, "0" ) == 0 || strcmp( value, "1" ) == 0 ) {
            s->frameInterpolation = value[0] == '1' ? SET_INTERP_60 : SET_INTERP_OFF;
        } else {
            hal_print( "sb64: %s: frame_interpolation: \"%s\" is not 0, 1 or display\n", where, value );
        }
    } else if ( strcmp( name, "rom" ) == 0 ) {
        if ( SDL_strcasecmp( value, "us" ) == 0 || SDL_strcasecmp( value, "jp" ) == 0 ) {
            s->rom[0] = (char)SDL_tolower( (unsigned char)value[0] );
            s->rom[1] = (char)SDL_tolower( (unsigned char)value[1] );
            s->rom[2] = '\0';
        } else {
            hal_print( "sb64: %s: rom: \"%s\" is not us or jp\n", where, value );
        }
    } else {
        hal_print( "sb64: %s: unknown setting \"%s\"\n", where, name );
    }
}

/* a new settings.cfg: every option at its default, with its values */
static void Settings_Write( FILE *f ) {
    fputs( "# Super Bowling 64 (native port) settings: one name = value a line, # starts a comment.\n"
           "# Written with the defaults (the original's look and behaviour) when it was missing; edit freely.\n"
           "\n"
           "resolution = 2x                # 1x, 2x, 3x, 4x: 320x240 times that; window: the window's own pixels\n"
           "window_size = auto             # WIDTHxHEIGHT: the window's first size; auto: the resolution's\n"
           "fullscreen = 0                 # 0 or 1: start in borderless fullscreen\n"
           "msaa = 0                       # 0, 2, 4 or 8 samples per pixel\n"
           "skip_intro = 0                 # 0 or 1: start at the title, past the logos\n"
           "pause_on_focus_loss = 0        # 0 or 1: everything stops while the window has no focus\n"
           "fast_forward_speed = 3         # 1 to 16: the speed while the fast forward key is held\n"
           "aspect = 4:3                   # 4:3, 16:9, 16:10, 21:9, or window: the window's shape\n"
           "hud_anchor = center            # center or view: a split-screen view's HUD on a wide screen\n"
           "frame_interpolation = 0        # 0: 30 frames a second; 1: 60; display: the display's refresh\n"
           "rom = us                       # us or jp: the ROM played when both rom.z64 and rom.jp.z64 are found\n",
           f );
}

void Settings_Load( void ) {
    const char *scale = getenv( "SB64_SCALE" );

    Cfg_Read( getenv( "SB64_SETTINGS" ), "settings.cfg", Settings_Line, Settings_Write );
    if ( scale != NULL ) {
        long n = strtol( scale, NULL, 10 );

        port_settings.resolution = n >= 1 && n <= 8 ? (int)n : 2;
    }
}
