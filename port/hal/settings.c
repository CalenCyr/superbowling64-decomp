/*
settings.c -- the port's options (settings.cfg, port/include/port/settings.h) and the config file reader

The reader is the one input.cfg uses too (in_sdl.c): one name = value a line, # starts a comment, white space
around names and values is dropped. A setting's environment variable, where it has one, overrides the file (for
testing): SB64_SCALE the resolution.
*/

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "port/settings.h"

void hal_log( const char *fmt, ... );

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
   bundle's Contents/Resources/); with a trailing separator */
static int Cfg_GameDir( char *out, int size ) {
    const char *base = SDL_GetBasePath();
    char *app;

    if ( base == NULL ) {
        return 0;
    }
    SDL_strlcpy( out, base, (size_t)size );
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

/* the data folder (settings.cfg, input.cfg, saves/, screenshots/), chosen once: the game's folder when files can be
   made there (portable), else SDL's preference directory for the app sb64 (per-user: ~/.local/share/sb64/ on
   Linux); NULL when neither is available */
static const char *Cfg_DataFolder( void ) {
    static char dir[1024];
    static int chosen;

    if ( !chosen ) {
        char *pref;

        chosen = 1;
        if ( Cfg_GameDir( dir, sizeof( dir ) ) && Cfg_Writable( dir ) ) {
            fprintf( stderr, "sb64: data folder %s (portable)\n", dir );
        } else if ( ( pref = SDL_GetPrefPath( "", "sb64" ) ) != NULL ) {
            SDL_strlcpy( dir, pref, sizeof( dir ) );
            SDL_free( pref );
            fprintf( stderr, "sb64: data folder %s (per-user, game folder not writable)\n", dir );
        } else {
            dir[0] = '\0';
            fprintf( stderr, "sb64: no data folder (%s)\n", SDL_GetError() );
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

int Cfg_Read( const char *path, const char *file,
              void ( *line )( const char *name, const char *value, const char *where ) ) {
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
            fprintf( stderr, "sb64: %s: expected name = value\n", where );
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
    fprintf( stderr, "sb64: %s: %s: \"%s\" is not 0 or 1\n", where, name, value );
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
            fprintf( stderr, "sb64: %s: resolution: \"%s\" is not 1x, 2x, 3x, 4x or window\n", where, value );
        }
    } else if ( strcmp( name, "window_size" ) == 0 ) {
        int w, h;

        if ( sscanf( value, "%dx%d", &w, &h ) == 2 && w >= 160 && h >= 120 && w <= 16384 && h <= 16384 ) {
            s->windowWidth = w;
            s->windowHeight = h;
        } else {
            fprintf( stderr, "sb64: %s: window_size: \"%s\" is not WIDTHxHEIGHT\n", where, value );
        }
    } else if ( strcmp( name, "fullscreen" ) == 0 ) {
        Settings_Bool( name, value, where, &s->fullscreen );
    } else if ( strcmp( name, "msaa" ) == 0 ) {
        int n = atoi( value );

        if ( ( n == 0 || n == 2 || n == 4 || n == 8 ) && isdigit( (unsigned char)value[0] ) ) {
            s->msaa = n;
        } else {
            fprintf( stderr, "sb64: %s: msaa: \"%s\" is not 0, 2, 4 or 8\n", where, value );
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
            fprintf( stderr, "sb64: %s: fast_forward_speed: \"%s\" is not 1 to 16\n", where, value );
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
            fprintf( stderr, "sb64: %s: aspect: \"%s\" is not 4:3, 16:9, 16:10, 21:9 or window\n", where, value );
        }
    } else if ( strcmp( name, "hud_anchor" ) == 0 ) {
        if ( SDL_strcasecmp( value, "center" ) == 0 || SDL_strcasecmp( value, "view" ) == 0 ) {
            s->hudView = SDL_strcasecmp( value, "view" ) == 0;
        } else {
            fprintf( stderr, "sb64: %s: hud_anchor: \"%s\" is not center or view\n", where, value );
        }
    } else if ( strcmp( name, "frame_interpolation" ) == 0 ) {
        if ( SDL_strcasecmp( value, "display" ) == 0 ) {
            s->frameInterpolation = SET_INTERP_DISPLAY;
        } else if ( strcmp( value, "0" ) == 0 || strcmp( value, "1" ) == 0 ) {
            s->frameInterpolation = value[0] == '1' ? SET_INTERP_60 : SET_INTERP_OFF;
        } else {
            fprintf( stderr, "sb64: %s: frame_interpolation: \"%s\" is not 0, 1 or display\n", where, value );
        }
    } else {
        fprintf( stderr, "sb64: %s: unknown setting \"%s\"\n", where, name );
    }
}

void Settings_Load( void ) {
    const char *scale = getenv( "SB64_SCALE" );

    Cfg_Read( getenv( "SB64_SETTINGS" ), "settings.cfg", Settings_Line );
    if ( scale != NULL ) {
        long n = strtol( scale, NULL, 10 );

        port_settings.resolution = n >= 1 && n <= 8 ? (int)n : 2;
    }
}
