/*
hal_os.c -- libultra's threads, message queues and events, as cooperative coroutines on one OS thread

Each libultra thread is a coroutine with a host stack of its own (the game's stacks are far too small for host
code): a ucontext context on Linux and macOS, a fiber on Windows. The semantics are libultra's: a thread runs until it blocks; osSendMesg and osStartThread make the
woken thread ready and switch to it at once when its priority is higher than the running one's; among ready
threads the highest priority runs, first come first served within a priority. Every switch goes through the
scheduler loop (hal_os_run), which also stands for the interrupts: it posts the 60 Hz retrace and the RSP and RDP
completions that the task calls left pending, and sleeps when no thread is ready.

A thread that lowers itself to OS_PRIORITY_IDLE (Boot_Thread, whose idle loop spins) is never resumed: the
scheduler loop is the idle thread.

Quitting (the window closed, Ctrl+Q or L3+R3, SIGINT or SIGTERM: hal_input_poll) is seen at a retrace, in the
scheduler loop, so no game thread is in the middle of a call: a Controller Pak write has either happened or not
(hal_pak.c). The loop then returns to main, which closes the audio, the input and the window (exit status 0); while
the game is between making its save note and writing it (hal_pak_busy), the game runs on until it has written it,
for at most HAL_QUIT_WAIT retraces.
*/

#if defined( __APPLE__ )
#define _XOPEN_SOURCE 600   /* ucontext_t with its machine context (else too small), and the context calls */
#define _DARWIN_C_SOURCE
#elif !defined( _WIN32 )
#define _GNU_SOURCE
#endif
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined( _WIN32 )
#define HAL_FIBERS 1
#include <windows.h>
#else
#include <ucontext.h>
#endif
#if !defined( __linux__ )
#include <SDL3/SDL_timer.h> /* the monotonic clock and precise sleeps where clock_nanosleep is absent */
#endif

#include "port/prelude.h"
#include "port/settings.h"

#if defined( __SANITIZE_ADDRESS__ )
#define HAL_ASAN 1
#elif defined( __has_feature )
#if __has_feature( address_sanitizer )
#define HAL_ASAN 1
#endif
#endif
#ifdef HAL_ASAN
#include <sanitizer/common_interface_defs.h>
#endif

#define HAL_MAX_THREADS     16
#define HAL_STACK_SIZE      ( 1 << 20 )
#define HAL_RETRACE_NS      ( 1000000000LL / 60 )
#define HAL_QUIT_WAIT       600         /* retraces a quit waits at most for the game's save note to be written */
#define HAL_INTERP_MIN_NS   ( 1000000000LL / 360 )  /* frame_interpolation = display: frames 1/360 s apart at least */

typedef struct {
    OSThread *thread;
#ifdef HAL_FIBERS
    LPVOID fiber;
#else
    ucontext_t context;
#endif
    void *stack;
    void ( *entry )( void * );
    void *arg;
} halThread_t;

static halThread_t hal_threads[HAL_MAX_THREADS];
static s32 hal_numThreads;
#ifdef HAL_FIBERS
static LPVOID hal_schedFiber;               /* the OS thread, converted to a fiber by hal_os_run */
#else
static ucontext_t hal_schedContext;
#endif
static OSThread *hal_running;               /* the thread running, NULL in the scheduler loop */
static OSThread *hal_readyQueue;            /* ready threads, by priority, linked through next */
#ifdef HAL_ASAN
static void *hal_schedFakeStack;
static const void *hal_schedStackBottom;     /* the scheduler loop's stack, as ASan reports it on a switch */
static size_t hal_schedStackSize;
#endif

s32 hal_trace;

void hal_log( const char *fmt, ... ) {
    va_list args;

    if ( !hal_trace ) {
        return;
    }
    va_start( args, fmt );
    hal_vprint( fmt, args );
    va_end( args );
}

/* ===== Queues of threads ===== */

/* inserts t into the queue after every thread of its priority or higher */
static void Hal_Enqueue( OSThread **queue, OSThread *t ) {
    while ( *queue != NULL && ( *queue )->priority >= t->priority ) {
        queue = &( *queue )->next;
    }
    t->next = *queue;
    *queue = t;
    t->queue = queue;
}

static OSThread *Hal_Dequeue( OSThread **queue ) {
    OSThread *t = *queue;

    if ( t != NULL ) {
        *queue = t->next;
        t->next = NULL;
        t->queue = NULL;
    }
    return t;
}

static void Hal_Remove( OSThread **queue, OSThread *t ) {
    while ( *queue != NULL ) {
        if ( *queue == t ) {
            *queue = t->next;
            t->next = NULL;
            t->queue = NULL;
            return;
        }
        queue = &( *queue )->next;
    }
}

static halThread_t *Hal_Find( OSThread *t ) {
    s32 i;

    for ( i = 0; i < hal_numThreads; i++ ) {
        if ( hal_threads[i].thread == t ) {
            return &hal_threads[i];
        }
    }
    hal_panic( "hal_os: unknown thread %p", (void *)t );
}

/* ===== Switching ===== */

/* leaves the running thread (already queued where it waits, or not at all) for the scheduler loop; final: the
   thread is never resumed */
static void Hal_Leave( s32 final ) {
    halThread_t *h = Hal_Find( hal_running );
#ifdef HAL_FIBERS
    (void)h;
    (void)final;
    SwitchToFiber( hal_schedFiber );
#else
#ifdef HAL_ASAN
    void *fake = NULL;
    __sanitizer_start_switch_fiber( final ? NULL : &fake, hal_schedStackBottom, hal_schedStackSize );
#endif
    swapcontext( &h->context, &hal_schedContext );
#endif
#ifdef HAL_ASAN
    __sanitizer_finish_switch_fiber( fake, &hal_schedStackBottom, &hal_schedStackSize );
#endif
}

static void Hal_SwitchToScheduler( void ) {
    Hal_Leave( FALSE );
}

/* makes t ready; when it outranks the running thread, the running one yields to it */
static void Hal_MakeReady( OSThread *t ) {
    t->state = OS_STATE_RUNNABLE;
    Hal_Enqueue( &hal_readyQueue, t );
    if ( hal_running != NULL && t->priority > hal_running->priority ) {
        hal_running->state = OS_STATE_RUNNABLE;
        Hal_Enqueue( &hal_readyQueue, hal_running );
        Hal_SwitchToScheduler();
    }
}

static void Hal_ThreadStart( void ) {
    halThread_t *h = Hal_Find( hal_running );

#ifdef HAL_ASAN
    __sanitizer_finish_switch_fiber( NULL, &hal_schedStackBottom, &hal_schedStackSize );
#endif
    h->entry( h->arg );
    /* a libultra thread that returns stops */
    hal_log( "hal_os: thread %d returned\n", h->thread->id );
    h->thread->state = OS_STATE_STOPPED;
    Hal_Leave( TRUE );
    abort();
}

#ifdef HAL_FIBERS
static VOID CALLBACK Hal_FiberStart( LPVOID arg ) {
    (void)arg;
    Hal_ThreadStart();
}
#endif

/* ===== Threads ===== */

void osCreateThread( OSThread *t, OSId id, void ( *entry )( void * ), void *arg, void *sp, OSPri pri ) {
    halThread_t *h;

    if ( hal_numThreads == HAL_MAX_THREADS ) {
        hal_panic( "hal_os: too many threads" );
    }
    h = &hal_threads[hal_numThreads++];
    __builtin_memset( t, 0, sizeof( *t ) );
    t->id = id;
    t->priority = pri;
    t->state = OS_STATE_STOPPED;
    h->thread = t;
    h->entry = entry;
    h->arg = arg;
#ifdef HAL_FIBERS
    h->stack = NULL;
    h->fiber = CreateFiber( HAL_STACK_SIZE, Hal_FiberStart, NULL );
    if ( h->fiber == NULL ) {
        hal_panic( "hal_os: CreateFiber failed (%lu)", (unsigned long)GetLastError() );
    }
#else
    h->stack = malloc( HAL_STACK_SIZE );
    getcontext( &h->context );
    h->context.uc_stack.ss_sp = h->stack;
    h->context.uc_stack.ss_size = HAL_STACK_SIZE;
    h->context.uc_link = NULL;
    makecontext( &h->context, Hal_ThreadStart, 0 );
#endif
    hal_log( "hal_os: thread %d created, priority %d\n", id, pri );
}

void osStartThread( OSThread *t ) {
    if ( t->state == OS_STATE_STOPPED ) {
        Hal_MakeReady( t );
    }
}

void osSetThreadPri( OSThread *t, OSPri pri ) {
    if ( t == NULL ) {
        t = hal_running;
    }
    if ( pri == OS_PRIORITY_IDLE && t == hal_running ) {
        /* the idle thread: the scheduler loop takes its place, and it is never resumed */
        hal_log( "hal_os: thread %d is now the idle thread\n", t->id );
        t->priority = pri;
        t->state = OS_STATE_WAITING;
        Hal_Leave( TRUE );
        abort();
    }
    t->priority = pri;
    if ( t->state == OS_STATE_RUNNABLE ) {
        Hal_Remove( &hal_readyQueue, t );
        Hal_Enqueue( &hal_readyQueue, t );
    }
    if ( hal_running != NULL && hal_readyQueue != NULL && hal_readyQueue->priority > hal_running->priority ) {
        hal_running->state = OS_STATE_RUNNABLE;
        Hal_Enqueue( &hal_readyQueue, hal_running );
        Hal_SwitchToScheduler();
    }
}

OSPri osGetThreadPri( OSThread *t ) {
    return ( t == NULL ? hal_running : t )->priority;
}

/* ===== Message queues ===== */

void osCreateMesgQueue( OSMesgQueue *mq, OSMesg *msg, s32 count ) {
    mq->mtqueue = NULL;
    mq->fullqueue = NULL;
    mq->validCount = 0;
    mq->first = 0;
    mq->msgCount = count;
    mq->msg = msg;
}

s32 osSendMesg( OSMesgQueue *mq, OSMesg msg, s32 flag ) {
    while ( mq->validCount >= mq->msgCount ) {
        if ( flag != OS_MESG_BLOCK || hal_running == NULL ) {
            return -1;
        }
        hal_running->state = OS_STATE_WAITING;
        Hal_Enqueue( &mq->fullqueue, hal_running );
        Hal_SwitchToScheduler();
    }
    mq->msg[( mq->first + mq->validCount ) % mq->msgCount] = msg;
    mq->validCount++;
    if ( mq->mtqueue != NULL ) {
        Hal_MakeReady( Hal_Dequeue( &mq->mtqueue ) );
    }
    return 0;
}

s32 osJamMesg( OSMesgQueue *mq, OSMesg msg, s32 flag ) {
    while ( mq->validCount >= mq->msgCount ) {
        if ( flag != OS_MESG_BLOCK || hal_running == NULL ) {
            return -1;
        }
        hal_running->state = OS_STATE_WAITING;
        Hal_Enqueue( &mq->fullqueue, hal_running );
        Hal_SwitchToScheduler();
    }
    mq->first = ( mq->first + mq->msgCount - 1 ) % mq->msgCount;
    mq->msg[mq->first] = msg;
    mq->validCount++;
    if ( mq->mtqueue != NULL ) {
        Hal_MakeReady( Hal_Dequeue( &mq->mtqueue ) );
    }
    return 0;
}

s32 osRecvMesg( OSMesgQueue *mq, OSMesg *msg, s32 flag ) {
    while ( mq->validCount == 0 ) {
        if ( flag == OS_MESG_NOBLOCK ) {
            return -1;
        }
        if ( hal_running == NULL ) {
            hal_panic( "hal_os: blocking receive outside a thread" );
        }
        hal_running->state = OS_STATE_WAITING;
        Hal_Enqueue( &mq->mtqueue, hal_running );
        Hal_SwitchToScheduler();
    }
    if ( msg != NULL ) {
        *msg = mq->msg[mq->first];
    }
    mq->first = ( mq->first + 1 ) % mq->msgCount;
    mq->validCount--;
    if ( mq->fullqueue != NULL ) {
        Hal_MakeReady( Hal_Dequeue( &mq->fullqueue ) );
    }
    return 0;
}

/* ===== Events ===== */

typedef struct {
    OSMesgQueue *queue;
    OSMesg msg;
} halEvent_t;

static halEvent_t hal_events[OS_NUM_EVENTS];
static halEvent_t hal_viEvent;
static u32 hal_viRetraceCount = 1;
static u32 hal_retraces;
u32 hal_retrace_count( void ) {
    return hal_retraces;
}

static u32 hal_pendingEvents;               /* bit per OS_EVENT_*: raised, delivered by the scheduler loop */
static void *hal_viCurrentFb;
static void *hal_viNextFb;
static s32 hal_gfxTaskPending;              /* a graphics task runs: it completes at the next retrace */

void osSetEventMesg( OSEvent event, OSMesgQueue *mq, OSMesg msg ) {
    hal_events[event].queue = mq;
    hal_events[event].msg = msg;
}

/* raises event, as its interrupt would: the scheduler loop posts its message once the running thread blocks */
void hal_raise_event( OSEvent event ) {
    hal_pendingEvents |= 1 << event;
}

static void Hal_PostEvents( void ) {
    s32 event;

    while ( hal_pendingEvents != 0 ) {
        for ( event = 0; event < OS_NUM_EVENTS; event++ ) {
            if ( hal_pendingEvents & ( 1 << event ) ) {
                hal_pendingEvents &= ~( 1 << event );
                if ( hal_events[event].queue != NULL ) {
                    osSendMesg( hal_events[event].queue, hal_events[event].msg, OS_MESG_NOBLOCK );
                }
            }
        }
    }
}

void osCreateViManager( OSPri pri ) {
}

void osViSetEvent( OSMesgQueue *mq, OSMesg msg, u32 retraceCount ) {
    hal_viEvent.queue = mq;
    hal_viEvent.msg = msg;
    hal_viRetraceCount = retraceCount;
}

void osViSwapBuffer( void *frameBufPtr ) {
    hal_viNextFb = frameBufPtr;
}

void *osViGetCurrentFramebuffer( void ) {
    return hal_viCurrentFb;
}

void *osViGetNextFramebuffer( void ) {
    return hal_viNextFb;
}

/* fast forwarding: a frame is put in the window at most every 60th of a second of real time */
static s32 hal_fastForward;
static s64 hal_lastShown;
static u32 hal_sinceShown;                  /* retraces since a frame was shown */
static s64 hal_shownAt;                     /* when the last game frame was shown */
static s64 hal_betweenAt;                   /* when the last in-between frame was shown */
static s32 hal_interpDisplay;               /* frame_interpolation = display, in a window with vsync */
static s64 Hal_Now( void );

static void Hal_Retrace( void ) {
    hal_retraces++;
    if ( hal_gfxTaskPending ) {
        hal_gfxTaskPending = FALSE;
        hal_raise_event( OS_EVENT_SP );
        hal_raise_event( OS_EVENT_DP );
    }
    if ( hal_viCurrentFb != hal_viNextFb ) {
        s32 show = TRUE;

        hal_viCurrentFb = hal_viNextFb;
        if ( hal_fastForward ) {
            s64 now = Hal_Now();

            show = now - hal_lastShown >= HAL_RETRACE_NS;
            if ( show ) {
                hal_lastShown = now;
            }
        }
        hal_gfx_present( hal_viCurrentFb, show );
        hal_sinceShown = 0;
        hal_shownAt = Hal_Now();
    } else if ( ++hal_sinceShown == 1 && !hal_fastForward && !hal_interpDisplay ) {
        /* frame_interpolation = 1: the retrace between two of the game's frames */
        hal_gfx_between( 0.5f, TRUE );
    }
    if ( hal_viEvent.queue != NULL && hal_retraces % hal_viRetraceCount == 0 ) {
        osSendMesg( hal_viEvent.queue, hal_viEvent.msg, OS_MESG_NOBLOCK );
    }
}

/* ===== RSP tasks ===== */

/* An audio task completes at once: its commands already ran as the synthesizer added them (hal_adsp.c). A
   graphics task completes at the next retrace, as a renderer presenting with vertical sync would: the game's
   scheduler only paces itself through the VI framebuffers once the first swap happened, so tasks that completed
   at once would let the game thread run hundreds of frames before it. */

void osSpTaskLoad( OSTask *task ) {
}

void osSpTaskStartGo( OSTask *task ) {
    static u32 tasks;

    if ( tasks++ < 8 || tasks % 30 == 0 ) {
        hal_log( "hal_os: %s task %u at retrace %u\n", task->t.type == M_GFXTASK ? "graphics" : "audio", tasks,
                 hal_retraces );
    }
    if ( task->t.type == M_GFXTASK ) {
        hal_gfx_run( task );
        hal_gfxTaskPending = TRUE;
    } else {
        hal_raise_event( OS_EVENT_SP );
    }
}

void osSpTaskYield( void ) {
}

OSYieldResult osSpTaskYielded( OSTask *task ) {
    return 0;
}

/* ===== Time and interrupts ===== */

static s64 Hal_Now( void ) {
#ifdef __linux__
    struct timespec ts;

    clock_gettime( CLOCK_MONOTONIC, &ts );
    return (s64)ts.tv_sec * 1000000000LL + ts.tv_nsec;
#else
    return (s64)SDL_GetTicksNS();
#endif
}

/* sleeps until Hal_Now() reaches wake */
static void Hal_SleepUntil( s64 wake ) {
#ifdef __linux__
    struct timespec ts;

    ts.tv_sec = wake / 1000000000LL;
    ts.tv_nsec = wake % 1000000000LL;
    clock_nanosleep( CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL );
#else
    s64 now = Hal_Now();

    if ( wake > now ) {
        SDL_DelayPrecise( (Uint64)( wake - now ) );
    }
#endif
}

static s64 hal_startTime;

OSTime osGetTime( void ) {
    /* the CPU counter runs at 46.875 MHz: 3 counts every 64 ns */
    return (OSTime)( Hal_Now() - hal_startTime ) * 3 / 64;
}

OSIntMask osSetIntMask( OSIntMask mask ) {
    static OSIntMask current = OS_IM_ALL;
    OSIntMask previous = current;

    current = mask;
    return previous;
}

/* ===== The scheduler loop ===== */

/* pause_on_focus_loss: while the window has no focus nothing runs, neither the threads nor the retraces, and the
   audio device stops where it is; the window is still redrawn and its events handled. Returns FALSE once the user
   quits. */
static s32 Hal_Pause( void ) {
    s32 open = TRUE;

    hal_log( "hal_os: paused at retrace %u\n", hal_retraces );
    hal_audio_pause( TRUE );
    hal_gfx_set_title( "paused" );
    while ( hal_input_paused() ) {
        Hal_SleepUntil( Hal_Now() + HAL_RETRACE_NS );
        if ( !( open = hal_input_poll() ) ) {
            break;
        }
        hal_gfx_redraw();
    }
    hal_gfx_set_title( NULL );
    hal_audio_pause( FALSE );
    hal_log( "hal_os: resumed at retrace %u\n", hal_retraces );
    return open;
}

void hal_os_run( void ) {
    s64 nextRetrace;
    s64 limit = 0;
    s32 fast = getenv( "SB64_FAST" ) != NULL;
    const char *seconds = getenv( "SB64_SECONDS" );
    s64 interval = HAL_RETRACE_NS;
    u32 quitBy = 0;                 /* a quit was asked: the retrace by which it is taken */

#ifdef HAL_FIBERS
    if ( ( hal_schedFiber = ConvertThreadToFiber( NULL ) ) == NULL ) {
        hal_panic( "hal_os: ConvertThreadToFiber failed (%lu)", (unsigned long)GetLastError() );
    }
#endif
    hal_startTime = Hal_Now();
    nextRetrace = hal_startTime + HAL_RETRACE_NS;
    /* frame_interpolation = display needs real time and a window (else it is 1); without vsync its frames come at
       most every HAL_INTERP_MIN_NS */
    hal_interpDisplay = port_settings.frameInterpolation == SET_INTERP_DISPLAY && !fast && getenv( "SB64_HIDDEN" ) == NULL;
    if ( seconds != NULL ) {
        limit = (s64)( atof( seconds ) * 60 );
    }
    for ( ;; ) {
        OSThread *t;

        Hal_PostEvents();
        /* SB64_FAST: a retrace whenever the threads are idle; fast forward: when they are idle and its time came,
           so that no thread misses a retrace at the faster rate (a retrace that comes due while a thread runs
           waits for it, as under SB64_FAST); else at its time */
        if ( fast ? hal_readyQueue == NULL
                  : Hal_Now() >= nextRetrace && ( !hal_fastForward || hal_readyQueue == NULL ) ) {
            Hal_Retrace();
            nextRetrace += interval;
            if ( limit != 0 && hal_retraces >= limit ) {
                hal_log( "hal_os: %u retraces, stopping\n", hal_retraces );
                return;
            }
            if ( !hal_input_poll() && quitBy == 0 ) {
                quitBy = hal_retraces + HAL_QUIT_WAIT;
                if ( hal_pak_busy() ) {
                    hal_print( "sb64: quitting once the Controller Pak save is written\n" );
                }
            }
            if ( quitBy == 0 && hal_input_paused() ) {
                if ( !Hal_Pause() ) {
                    quitBy = hal_retraces + HAL_QUIT_WAIT;
                }
                /* the clock goes on from now: no time passed for the game */
                nextRetrace = Hal_Now() + interval;
            }
            if ( quitBy != 0 && ( !hal_pak_busy() || hal_retraces >= quitBy ) ) {
                if ( hal_pak_busy() ) {
                    hal_print( "sb64: quitting without the Controller Pak save: the game did not write it\n" );
                }
                hal_log( "hal_os: quit at retrace %u\n", hal_retraces );
                return;
            }
            if ( hal_input_fast_forward() != hal_fastForward ) {
                hal_fastForward = !hal_fastForward;
                interval = hal_fastForward ? (s64)( HAL_RETRACE_NS / port_settings.fastForwardSpeed )
                                           : HAL_RETRACE_NS;
                hal_log( "hal_os: fast forward %s at retrace %u\n", hal_fastForward ? "on" : "off", hal_retraces );
                hal_audio_fast_forward( hal_fastForward );
                nextRetrace = Hal_Now() + interval;
            } else if ( hal_fastForward && nextRetrace < Hal_Now() - 4 * interval ) {
                /* fast forwarding as fast as the host can: the clock that fell behind restarts from now rather
                   than catching up in a burst once the key is released */
                nextRetrace = Hal_Now() + interval;
            }
            continue;
        }
        t = Hal_Dequeue( &hal_readyQueue );
        if ( t == NULL ) {
            s64 wake = nextRetrace;

            if ( hal_interpDisplay && !hal_fastForward && hal_sinceShown < 2 ) {
                /* frame_interpolation = display: between retraces, a frame at the time it is drawn (the buffer swap
                   waits for the display's refresh), but none sooner than HAL_INTERP_MIN_NS after the last */
                s64 now = Hal_Now();

                if ( now - hal_betweenAt >= HAL_INTERP_MIN_NS && nextRetrace - now > HAL_INTERP_MIN_NS / 2 ) {
                    /* none to show (the next frame is not drawn yet, or 2D): another try after the interval */
                    s32 shown = hal_gfx_between( (float)( now - hal_shownAt ) / ( 2 * HAL_RETRACE_NS ), TRUE );

                    hal_betweenAt = now;
                    if ( shown ) {
                        continue;
                    }
                }
                if ( hal_betweenAt + HAL_INTERP_MIN_NS < wake ) {
                    wake = hal_betweenAt + HAL_INTERP_MIN_NS;
                }
            }
            Hal_SleepUntil( wake );
            continue;
        }
        hal_running = t;
        t->state = OS_STATE_RUNNING;
        {
            halThread_t *h = Hal_Find( t );
#ifdef HAL_FIBERS
            SwitchToFiber( h->fiber );
#else
#ifdef HAL_ASAN
            __sanitizer_start_switch_fiber( &hal_schedFakeStack, h->stack, HAL_STACK_SIZE );
#endif
            swapcontext( &hal_schedContext, &h->context );
#endif
#ifdef HAL_ASAN
            __sanitizer_finish_switch_fiber( hal_schedFakeStack, NULL, NULL );
#endif
        }
        hal_running = NULL;
    }
}
