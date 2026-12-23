/*
 * player.h - shared declarations of FFreeplay, a media player for AmigaOS 3
 * on the FFmpeg shared libraries.
 *
 * Tasks: the main task draws and handles the window, ARexx and the Shell.
 * media.c starts a reader, an audio and a video task.  The sound that is
 * being heard is the clock; pictures wait for it or are dropped.
 */
#ifndef PLAYER_H
#define PLAYER_H

#define __USE_NEW_TIMEVAL__
#include <exec/types.h>
#include <stdint.h>
#include <pthread.h>

#define NAME    "FFreeplay"
#define VERSION "0.1"

#define SECOND  1000000LL               /* all times are in microseconds */
#define NO_TIME INT64_MIN

/* ---- time.c ---- */
int  time_open(void);
void time_close(void);
int64_t now(void);                      /* any task */

/* ---- audio.c: used by the audio task alone, except where noted ---- */
#define ABUFS 4

struct Abuf {
    uint8_t *mem[2];                    /* AHI: one, interleaved; Paula: L, R */
    void *req[2];
    int frames;                         /* filled so far */
    int from;                           /* first frame to play */
    int busy;                           /* with the device */
    int64_t pts, end;
};

struct Audio {
    int paula;                          /* 0 AHI, 1 audio.device */
    int in_rate, channels;              /* what audio_write() takes */
    int shift, rate;                    /* played at rate = in_rate >> shift */
    int sum[2], summed;                 /* the group of samples begun */
    int bufs, size;                     /* buffers used; frames in each */
    int cur;
    void *port, *first;
    struct Abuf buf[ABUFS];
    int volume;                         /* 0-100, any task may set it */
    int underruns;
    int error;                          /* of the device, for a buffer */
    /* the clock; read under Forbid() */
    int valid;
    int64_t base_pts, base_time, limit;
};

int  audio_open(struct Audio *a, int rate, int channels, int force_paula);
void audio_close(struct Audio *a);
int  audio_write(struct Audio *a, int16_t *s, int frames, int64_t pts);
void audio_drain(struct Audio *a);
void audio_flush(struct Audio *a);
void audio_pause(struct Audio *a);      /* silent at once; keeps the rest */
void audio_resume(struct Audio *a);
int64_t audio_clock(struct Audio *a);   /* any task; NO_TIME: not playing */

/* ---- convert.c ---- */
/* What a picture can be made of */
enum { OUT_RGB24, OUT_PAL, OUT_GREY8, OUT_GREY4,
       OUT_CARD = 16 };                 /* + a PIXFMT_ of cgx.h */

struct Copier { uint16_t *code; int w, sw; };

struct Converter {
    struct SwsContext *to_yuv, *to_rgb;
    uint8_t *buf[2];
    int alloc[2];
    struct Copier copier[2];            /* for Y; for U and V */
    uint8_t *card;                      /* tables for card.s */
    int card_format;
};
struct Picture;
struct AVFrame;
int  convert(struct Converter *c, struct AVFrame *f, struct Picture *p,
             int fmt, int w, int h);
int  card_bytes(int pixfmt);            /* 0: OUT_CARD can't make it */
void convert_free(struct Converter *c);
void convert_palette(int fmt, uint32_t *rgb);

/* ---- media.c ---- */
#define NPICS 4

struct Picture {
    uint8_t *data;
    int alloc, stride, w, h, fmt, serial;
    int64_t pts;
};

struct Pkt { struct AVPacket *p; int serial; struct Pkt *next; };
struct Queue { struct Pkt *first, *last; int count, bytes; };

struct Media {
    char name[512];
    struct AVFormatContext *fc;
    struct AVCodecContext *vdec, *adec;
    int vstream, astream;               /* -1: none */
    int width, height;                  /* as shown, with square pixels */
    int64_t duration, start;            /* duration 0: unknown */
    char info[400];

    pthread_mutex_t lock;
    pthread_cond_t cond;                /* anything below has changed */
    pthread_t reader, aplayer, vdecoder;
    int have_reader, have_aplayer, have_vdecoder;
    int quit, paused, serial, eof;
    int seek_req; int64_t seek_to;
    struct Queue aq, vq;
    int audio_done, audio_failed, vdone;
    int audio_serial;                   /* whose sound the clock follows */

    struct Audio audio;
    int force_paula, volume;

    /* pictures: `ready' ones from `head'; the one before head is shown */
    struct Picture pic[NPICS];
    int head, ready, shown;             /* shown: index or -1 */
    int step;                           /* show the next one at once */
    int out_fmt, out_w, out_h;          /* what the display wants */

    /* the clock without sound */
    int wall_valid; int64_t wall_pts, wall_time;
    int64_t position;                   /* of the last look */

    int n_shown, n_dropped, n_late;     /* statistics */
    int64_t drift;                      /* sum of |picture - clock| */
};

struct Media *media_open(const char *name, int use_video, int use_audio,
                         int force_paula, char *err, int errlen);
int  media_start(struct Media *m);
void media_close(struct Media *m);
void media_pause(struct Media *m, int on);
void media_seek(struct Media *m, int64_t to);
void media_volume(struct Media *m, int volume);
int64_t media_clock(struct Media *m);
void media_output(struct Media *m, int fmt, int w, int h);
struct Picture *media_picture(struct Media *m, int64_t *wait);
struct Picture *media_shown(struct Media *m);
int  media_ended(struct Media *m);
int  media_bench(struct Media *m, int seconds);

/* ---- display.c ---- */
struct Screen; struct Window;
struct Display {
    struct Screen *own;                 /* our screen, or NULL */
    int fmt;                            /* OUT_ of the pictures */
    int rtg, depth, grey;
    int x, y, w, h;                     /* the video area of the window */
    int pw, ph;                         /* size of pictures wanted */
};
struct DisplayWish { int full, native, grey, w, h; char *pubscreen; };

int  display_init(void);
void display_exit(void);
/* Picks or opens a screen; the caller unlocks *lock when it has a window. */
struct Screen *display_screen(struct Display *d, struct DisplayWish *w,
                              struct Screen **lock);
void display_close_screen(struct Display *d);
void display_area(struct Display *d, struct Window *win, int x, int y,
                  int w, int h, int vw, int vh);
void display_draw(struct Display *d, struct Window *win, struct Picture *p);

/* ---- gui.c ---- */
enum { EV_NONE, EV_QUIT, EV_OPEN, EV_PLAY, EV_STOP, EV_SKIP, EV_SEEK,
       EV_VOLUME, EV_VOLSTEP, EV_FULL, EV_SIZE, EV_ORIGINAL, EV_INFO, EV_ABOUT,
       EV_DROP };
struct Event { int what; long arg; char *text; };

int  gui_init(int plain);
void gui_exit(void);
int  gui_open(struct Display *d, struct DisplayWish *w, const char *title);
void gui_close(struct Display *d);
ULONG gui_signals(void);
int  gui_event(struct Display *d, struct Event *e);     /* 0: no more */
void gui_area(struct Display *d, int vw, int vh);
void gui_show(int playing, int64_t pos, int64_t dur, int volume);
void gui_title(const char *title);
void gui_original(struct Display *d, int vw, int vh);
int  gui_ask_file(char *name, int size);
void gui_say(const char *title, const char *text);
struct Window *gui_window(void);

/* ---- rexx.c ---- */
struct Status { int loaded, playing, volume; int64_t pos, dur;
                const char *file, *info; };
int  rexx_open(void);
void rexx_close(void);
ULONG rexx_signal(void);
int  rexx_event(struct Event *e, struct Status *s);

/* ---- text.c ---- */
enum { T_PROJECT, T_OPEN, T_INFO, T_ABOUT, T_QUIT, T_PLAYBACK, T_PLAY,
       T_PAUSE, T_STOP, T_BACK, T_FORWARD, T_VIEW, T_FULL, T_ORIGINAL,
       T_OK, T_NOFILE, T_CANNOT, T_NOWINDOW, T_COUNT };
void text_open(void);
void text_close(void);
const char *text(int id);

#endif
