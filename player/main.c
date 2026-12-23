/*
 * main.c - FFreeplay, a media player for AmigaOS 3.
 */
#include "player.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <devices/timer.h>
#include <dos/dos.h>
#include <dos/rdargs.h>
#include <workbench/startup.h>
#include <workbench/workbench.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/icon.h>
#include <libavutil/log.h>
#include <libavutil/pixfmt.h>

struct Library *IconBase, *UtilityBase;
static const char version[] = "$VER: " NAME " " VERSION " (23.12.2026)";

#define TEMPLATE "FILE,FULLSCREEN/S,NATIVE/S,GREY/S,PLAIN/S,NOVIDEO/S," \
    "NOAUDIO/S,PAULA/S,VOLUME/K/N,PUBSCREEN/K,ONCE/S,STATS/S,BENCH/K/N"
enum { A_FILE, A_FULL, A_NATIVE, A_GREY, A_PLAIN, A_NOVIDEO, A_NOAUDIO,
       A_PAULA, A_VOLUME, A_PUBSCREEN, A_ONCE, A_STATS, A_BENCH, A_COUNT };
static LONG arg[A_COUNT];
static char file_arg[512], screen_arg[140];

static struct Media *media;
static struct Display disp;
static struct DisplayWish wish;
static int volume = 100, playing, ended, quitting;
static struct MsgPort *tick_port;
static struct TimeRequest *tick;
static int ticking;
static int64_t draw_time;                /* statistics */

static void complain(const char *name, const char *why)
{
    char b[700];

    snprintf(b, sizeof(b), text(T_CANNOT), name, why);
    if (gui_window())
        gui_say(NAME, b);
    else
        printf("%s\n", b);
}

static const char *base_name(const char *n)
{
    return (const char *)FilePart((STRPTR)n);
}

static void area(void)
{
    gui_area(&disp, media && media->vdec ? media->width : 0,
             media ? media->height : 0);
    if (media)
        media_output(media, disp.fmt, disp.pw, disp.ph);
}

static int open_window(void)
{
    char title[200];

    wish.w = media && media->vdec ? media->width : 0;
    wish.h = media && media->vdec ? media->height : 0;
    snprintf(title, sizeof(title), "%s%s%s", NAME, media ? ": " : "",
             media ? base_name(media->name) : "");
    if (!gui_open(&disp, &wish, title))
        return 0;
    gui_title(title);
    area();
    return 1;
}

static void redraw(void)
{
    struct Picture *p = media ? media_shown(media) : NULL;

    if (p && gui_window())
        display_draw(&disp, gui_window(), p);
}

static void full_screen(void)
{
    gui_close(&disp);
    wish.full = !wish.full;
    if (!open_window()) {
        wish.full = !wish.full;
        if (!open_window())
            quitting = 1;
    }
    /* a smaller picture until the next one comes */
    redraw();
}

static void stats(void)
{
    if (media && arg[A_STATS])
        printf("%s: %d pictures shown in %ld us each, %d dropped, %d late; "
               "mean error %ld us; "
               "sound %s %d Hz, %d gaps, error %d; at %ld ms\n", base_name(media->name),
               media->n_shown, media->n_shown ? (long)(draw_time
               / media->n_shown) : 0L, media->n_dropped, media->n_late,
               media->n_shown ? (long)(media->drift / media->n_shown) : 0L,
               !media->have_aplayer || media->audio_failed ? "none"
               : media->audio.paula ? "Paula" : "AHI",
               media->audio.rate, media->audio.underruns, media->audio.error,
               (long)(media_clock(media) / 1000));
}

static void unload(void)
{
    if (!media)
        return;
    stats();
    media_close(media);
    media = NULL;
    playing = 0;
}

static int load(const char *name)
{
    char err[160], copy[512];
    struct Media *m;

    snprintf(copy, sizeof(copy), "%s", name);
    m = media_open(copy, !arg[A_NOVIDEO], !arg[A_NOAUDIO], arg[A_PAULA] != 0,
                   err, sizeof(err));
    if (!m) {
        complain(copy, err);
        return 0;
    }
    unload();
    media = m;
    media_volume(media, volume);
    if (arg[A_BENCH])
        return 1;
    /* a window for the new film's size, unless ours is a full screen */
    if (gui_window() && !disp.own)
        gui_close(&disp);
    if (gui_window())
        area();
    else if (!open_window()) {
        printf("%s\n", text(T_NOWINDOW));
        return 0;
    }
    if (!media_start(media)) {
        complain(copy, "no memory for its tasks");
        unload();
        return 0;
    }
    playing = 1;
    ended = 0;
    draw_time = 0;
    return 1;
}

static void play(int on)
{
    if (!media)
        return;
    if (on && ended) {
        media_seek(media, 0);
        ended = 0;
    }
    media_pause(media, !on);
    playing = on;
}

static void handle(struct Event *e)
{
    char b[700];

    switch (e->what) {
    case EV_QUIT:   quitting = 1; break;
    case EV_PLAY:
        if (media) { play(!playing); break; }
        /* fall through: nothing to play yet */
    case EV_OPEN:
        if (gui_ask_file(b, sizeof(b))) load(b);
        break;
    case EV_DROP:   load(e->text); break;
    case EV_STOP:
        if (media) { play(0); media_seek(media, 0); ended = 0; }
        break;
    case EV_SKIP:
        if (media) {
            media_seek(media, media_clock(media) + e->arg * SECOND);
            ended = 0;
        }
        break;
    case EV_SEEK:
        if (media && media->duration) {
            media_seek(media, media->duration * e->arg / 1000);
            ended = 0;
        }
        break;
    case EV_VOLSTEP: e->arg += volume;
        /* fall through */
    case EV_VOLUME:
        volume = e->arg < 0 ? 0 : e->arg > 100 ? 100 : e->arg;
        if (media) media_volume(media, volume);
        break;
    case EV_FULL:   full_screen(); break;
    case EV_SIZE:   area(); redraw(); break;
    case EV_ORIGINAL:
        if (media) gui_original(&disp, media->width, media->height);
        break;
    case EV_INFO:
        snprintf(b, sizeof(b), "%s\n%s", media ? media->name : text(T_NOFILE),
                 media ? media->info : "");
        gui_say(NAME, b);
        break;
    case EV_ABOUT:
        gui_say(NAME, NAME " " VERSION "\nPlays films and sound with the "
                "FFmpeg libraries (LGPL).");
        break;
    }
}

static void start_tick(int64_t us)
{
    tick->tr_node.io_Command = TR_ADDREQUEST;
    tick->tr_time.tv_secs = 0;
    tick->tr_time.tv_micro = us < 1000 ? 1000 : us > 200000 ? 200000 : (ULONG)us;
    SendIO(&tick->tr_node);
    ticking = 1;
}

static void loop(void)
{
    struct Event e;
    struct Status s;
    struct Picture *p;
    int64_t wait, shown_at = 0;
    ULONG sig;
    int r;

    while (!quitting) {
        wait = 100000;
        if (media) {
            while ((p = media_picture(media, &wait)) != NULL) {
                draw_time -= now();
                display_draw(&disp, gui_window(), p);
                draw_time += now();
                if (wait == 0 && now() - shown_at > 200000)
                    break;              /* leave time for the window */
            }
            if (playing && !ended && media_ended(media)) {
                ended = 1;
                playing = 0;
                media_pause(media, 1);
                if (arg[A_ONCE])
                    break;
            }
        }
        if (now() - shown_at > 200000) {
            gui_show(playing, media ? media_clock(media) : 0,
                     media ? media->duration : 0, volume);
            shown_at = now();
        }
        if (!ticking)
            start_tick(wait);
        sig = Wait(1UL << tick_port->mp_SigBit | gui_signals() | rexx_signal()
                   | SIGBREAKF_CTRL_C);
        if (sig & SIGBREAKF_CTRL_C)
            break;
        if (GetMsg(tick_port))
            ticking = 0;
        while (!quitting && gui_event(&disp, &e))
            handle(&e);
        do {
            memset(&s, 0, sizeof(s));
            s.file = media ? media->name : "";
            s.info = media ? media->info : "";
            s.loaded = media != NULL;
            s.playing = playing;
            s.volume = volume;
            s.pos = media ? media_clock(media) : 0;
            s.dur = media ? media->duration : 0;
            r = rexx_event(&e, &s);
            if (r > 0)
                handle(&e);
        } while (r && !quitting);
    }
}

static void tool_types(struct WBStartup *wb)
{
    static struct { char *name; int arg; } sw[] = {
        { "FULLSCREEN", A_FULL }, { "NATIVE", A_NATIVE }, { "GREY", A_GREY },
        { "PLAIN", A_PLAIN }, { "PAULA", A_PAULA }, { NULL, 0 }
    };
    struct WBArg *w = &wb->sm_ArgList[0];
    struct DiskObject *icon;
    BPTR old;
    STRPTR v;
    int i;

    if (wb->sm_NumArgs > 1) {
        if (NameFromLock(wb->sm_ArgList[1].wa_Lock, (STRPTR)file_arg,
                         sizeof(file_arg))
            && AddPart((STRPTR)file_arg, (STRPTR)wb->sm_ArgList[1].wa_Name,
                       sizeof(file_arg)))
            arg[A_FILE] = (LONG)file_arg;
    }
    if (!IconBase)
        return;
    old = CurrentDir(w->wa_Lock);
    icon = GetDiskObject((STRPTR)w->wa_Name);
    if (icon) {
        for (i = 0; sw[i].name; i++)
            if (FindToolType(icon->do_ToolTypes, (STRPTR)sw[i].name))
                arg[sw[i].arg] = 1;
        v = FindToolType(icon->do_ToolTypes, (STRPTR)"VOLUME");
        if (v)
            volume = atoi((char *)v);
        v = FindToolType(icon->do_ToolTypes, (STRPTR)"PUBSCREEN");
        if (v) {
            snprintf(screen_arg, sizeof(screen_arg), "%s", (char *)v);
            arg[A_PUBSCREEN] = (LONG)screen_arg;
        }
        FreeDiskObject(icon);
    }
    CurrentDir(old);
}

static int timer_open(void)
{
    tick_port = CreateMsgPort();
    tick = tick_port ? (struct TimeRequest *)CreateIORequest(tick_port,
                                                     sizeof(*tick)) : NULL;
    return tick && !OpenDevice((STRPTR)TIMERNAME, UNIT_MICROHZ,
                               &tick->tr_node, 0);
}

static void timer_close(void)
{
    if (tick) {
        if (ticking) {
            AbortIO(&tick->tr_node);
            WaitIO(&tick->tr_node);
        }
        if (tick->tr_node.io_Device)
            CloseDevice(&tick->tr_node);
        DeleteIORequest(&tick->tr_node);
    }
    if (tick_port)
        DeleteMsgPort(tick_port);
}

int main(int argc, char **argv)
{
    struct RDArgs *rd = NULL;
    int rc = RETURN_FAIL;

    IconBase = OpenLibrary((STRPTR)"icon.library", 37);
    UtilityBase = OpenLibrary((STRPTR)"utility.library", 37);
    if (argc == 0)
        tool_types((struct WBStartup *)argv);
    else {
        rd = ReadArgs((STRPTR)TEMPLATE, arg, NULL);
        if (!rd) {
            PrintFault(IoErr(), (STRPTR)NAME);
            goto out;
        }
        if (arg[A_VOLUME])
            volume = *(LONG *)arg[A_VOLUME];
    }
    volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
    wish.full = arg[A_FULL] != 0;
    wish.native = arg[A_NATIVE] != 0;
    wish.grey = arg[A_GREY] != 0;
    wish.pubscreen = (char *)arg[A_PUBSCREEN];
    av_log_set_level(arg[A_STATS] ? AV_LOG_WARNING : AV_LOG_FATAL);
    text_open();
    if (!display_init() || !time_open() || !timer_open() || !gui_init(arg[A_PLAIN] != 0))
        goto out;
    if (arg[A_BENCH]) {
        rc = RETURN_WARN;
        if (arg[A_FILE] && load((char *)arg[A_FILE])) {
            int w = wish.native ? 320 : media->width;
            media_output(media, !wish.native ? OUT_CARD + 5
                         : wish.grey ? OUT_GREY4 : OUT_PAL,
                         w & ~15, media->width ? (int)((int64_t)media->height
                         * w / media->width) & ~1 : 0);
            rc = media_bench(media, *(LONG *)arg[A_BENCH]);
        }
        goto out;
    }
    rexx_open();
    rc = RETURN_OK;
    if (arg[A_FILE] && !load((char *)arg[A_FILE]))
        rc = RETURN_WARN;
    if (!media && arg[A_ONCE])
        goto out;
    if (!gui_window() && !open_window()) {
        printf("%s\n", text(T_NOWINDOW));
        rc = RETURN_FAIL;
        goto out;
    }
    loop();
out:
    unload();
    gui_close(&disp);
    rexx_close();
    gui_exit();
    display_exit();
    timer_close();
    time_close();
    text_close();
    if (rd)
        FreeArgs(rd);
    if (UtilityBase)
        CloseLibrary(UtilityBase);
    if (IconBase)
        CloseLibrary(IconBase);
    return rc;
}
