/*
 * media.c - opens a file, and reads and decodes it in tasks of its own.
 */
#include "player.h"
#include <proto/exec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>

#define QUEUE_BYTES (2 * 1024 * 1024)
#define QUEUE_ENOUGH 50                 /* packets of each stream */
#define US ((AVRational){ 1, 1000000 })

/* ---- packet queues; call with the lock held ---- */

static int put(struct Queue *q, AVPacket *p, int serial)
{
    struct Pkt *n = malloc(sizeof(*n));

    if (!n) {
        av_packet_free(&p);
        return 0;
    }
    n->p = p;
    n->serial = serial;
    n->next = NULL;
    if (q->last)
        q->last->next = n;
    else
        q->first = n;
    q->last = n;
    q->count++;
    q->bytes += p ? p->size : 0;
    return 1;
}

static AVPacket *take(struct Queue *q, int *serial)
{
    struct Pkt *n = q->first;
    AVPacket *p = n->p;

    *serial = n->serial;
    q->first = n->next;
    if (!q->first)
        q->last = NULL;
    q->count--;
    q->bytes -= p ? p->size : 0;
    free(n);
    return p;
}

static void empty(struct Queue *q)
{
    int serial;

    while (q->first) {
        AVPacket *p = take(q, &serial);
        av_packet_free(&p);
    }
}

/* ---- the clock ---- */

static int64_t clock_locked(struct Media *m)
{
    int64_t t = NO_TIME;

    if (m->have_aplayer && !m->audio_done) {
        if (!m->paused && m->audio_serial == m->serial)
            t = audio_clock(&m->audio);
    } else if (m->wall_valid) {
        t = m->wall_pts;
        if (!m->paused)
            t += now() - m->wall_time;
    }
    if (t != NO_TIME)
        m->position = t;
    return t;
}

static void set_wall(struct Media *m, int64_t pts)
{
    m->wall_pts = pts;
    m->wall_time = now();
    m->wall_valid = 1;
}

int64_t media_clock(struct Media *m)
{
    int64_t t;

    pthread_mutex_lock(&m->lock);
    clock_locked(m);
    t = m->position;
    pthread_mutex_unlock(&m->lock);
    if (t < 0)
        t = 0;
    return m->duration && t > m->duration ? m->duration : t;
}

/*
 * Sound comes first, then reading, which feeds it; the window and showing
 * pictures come before decoding more of them.
 */
static void priority(int step)
{
    struct Task *me = FindTask(NULL);

    SetTaskPri(me, me->tc_Node.ln_Pri + step);
}

/* ---- the reader ---- */

static int enough(struct Media *m)
{
    return m->aq.bytes + m->vq.bytes > QUEUE_BYTES
        || ((m->astream < 0 || m->audio_failed || m->aq.count > QUEUE_ENOUGH)
            && (m->vstream < 0 || m->vq.count > QUEUE_ENOUGH));
}

static void *reader(void *arg)
{
    struct Media *m = arg;
    AVPacket *p;
    int serial, r;

    priority(1);
    pthread_mutex_lock(&m->lock);
    while (!m->quit) {
        if (m->seek_req) {
            int64_t to = m->seek_to + m->start;

            m->seek_req = 0;
            pthread_mutex_unlock(&m->lock);
            if (avformat_seek_file(m->fc, -1, INT64_MIN, to, INT64_MAX, 0) < 0)
                av_seek_frame(m->fc, -1, to, AVSEEK_FLAG_BACKWARD);
            pthread_mutex_lock(&m->lock);
            m->eof = 0;
            continue;
        }
        if (m->eof || enough(m)) {
            pthread_cond_wait(&m->cond, &m->lock);
            continue;
        }
        serial = m->serial;
        pthread_mutex_unlock(&m->lock);
        p = av_packet_alloc();
        r = p ? av_read_frame(m->fc, p) : AVERROR(ENOMEM);
        pthread_mutex_lock(&m->lock);
        if (serial != m->serial) {
            av_packet_free(&p);
            continue;
        }
        if (r < 0) {
            /* an empty packet makes a decoder give up its last frames */
            av_packet_free(&p);
            if (r == AVERROR(EAGAIN))
                continue;
            m->eof = 1;
            put(&m->aq, NULL, serial);
            put(&m->vq, NULL, serial);
        } else if (p->stream_index == m->astream && !m->audio_failed)
            put(&m->aq, p, serial);
        else if (p->stream_index == m->vstream)
            put(&m->vq, p, serial);
        else
            av_packet_free(&p);
        pthread_cond_broadcast(&m->cond);
    }
    pthread_mutex_unlock(&m->lock);
    return NULL;
}

/* ---- the audio task ---- */

/* To 16 bit stereo or mono.  The rate stays, unless it changes on the way. */
static SwrContext *resampler(struct Media *m, AVFrame *f)
{
    SwrContext *s = NULL;
    AVChannelLayout out;

    av_channel_layout_default(&out, m->audio.channels);
    if (swr_alloc_set_opts2(&s, &out,
            AV_SAMPLE_FMT_S16, m->audio.in_rate, &f->ch_layout, f->format, f->sample_rate,
            0, NULL) < 0 || swr_init(s) < 0)
        swr_free(&s);
    return s;
}

static void no_sound(struct Media *m)
{
    pthread_mutex_lock(&m->lock);
    m->audio_failed = m->audio_done = 1;
    empty(&m->aq);
    pthread_cond_broadcast(&m->cond);
    pthread_mutex_unlock(&m->lock);
}

static void *audio_task(void *arg)
{
    struct Media *m = arg;
    AVStream *st = m->fc->streams[m->astream];
    AVFrame *f = av_frame_alloc();
    SwrContext *swr = NULL;
    uint8_t *out = NULL;
    int out_size = 0, serial = 0, silent = 0, ps, n, failed = 0, fmt = -1, rate = 0, ch = 0;
    int64_t next = 0;
    AVPacket *p;

    /* sound first: it must never wait for a picture */
    priority(2);
    if (!f || !audio_open(&m->audio, m->adec->sample_rate,
                          m->adec->ch_layout.nb_channels, m->force_paula)) {
        no_sound(m);
        av_frame_free(&f);
        return NULL;
    }
    for (;;) {
        pthread_mutex_lock(&m->lock);
        for (;;) {
            if (m->quit)
                break;
            if (serial != m->serial) {
                serial = m->serial;
                pthread_mutex_unlock(&m->lock);
                audio_flush(&m->audio);
                avcodec_flush_buffers(m->adec);
                swr_free(&swr);
                pthread_mutex_lock(&m->lock);
                m->audio_serial = serial;
                continue;
            }
            if (m->paused && !silent) {
                pthread_mutex_unlock(&m->lock);
                audio_pause(&m->audio);
                silent = 1;
                pthread_mutex_lock(&m->lock);
                continue;
            }
            if (!m->paused && silent) {
                pthread_mutex_unlock(&m->lock);
                audio_resume(&m->audio);
                silent = 0;
                pthread_mutex_lock(&m->lock);
                continue;
            }
            if (!m->paused && m->aq.count)
                break;
            pthread_cond_wait(&m->cond, &m->lock);
        }
        if (m->quit) {
            pthread_mutex_unlock(&m->lock);
            break;
        }
        p = take(&m->aq, &ps);
        pthread_cond_broadcast(&m->cond);
        pthread_mutex_unlock(&m->lock);
        if (ps != serial) {
            av_packet_free(&p);
            continue;
        }
        n = avcodec_send_packet(m->adec, p);
        while (avcodec_receive_frame(m->adec, f) >= 0) {
            if (m->quit || m->serial != serial)
                continue;
            if (!swr || fmt != f->format || rate != f->sample_rate
                || ch != f->ch_layout.nb_channels) {
                swr_free(&swr);
                swr = resampler(m, f);
                fmt = f->format; rate = f->sample_rate;
                ch = f->ch_layout.nb_channels;
                if (!swr)
                    continue;
            }
            if (f->pts != AV_NOPTS_VALUE)
                next = av_rescale_q(f->pts, st->time_base, US) - m->start;
            n = swr_get_out_samples(swr, f->nb_samples);
            if (n > out_size) {
                av_freep(&out);
                out = av_malloc(n * 4 + 64);
                out_size = out ? n : 0;
            }
            n = swr_convert(swr, &out, out_size,
                            (const uint8_t **)f->extended_data, f->nb_samples);
            if (n > 0) {
                if (!audio_write(&m->audio, (int16_t *)out, n, next)) {
                    av_packet_free(&p);
                    failed = 1;
                    break;
                }
                next += n * SECOND / m->audio.in_rate;
            }
        }
        if (failed)
            break;
        if (!p) {
            /* the end; a pause or seek meanwhile is noticed afterwards */
            audio_drain(&m->audio);
            pthread_mutex_lock(&m->lock);
            if (m->serial == serial) {
                set_wall(m, next);
                m->audio_done = 1;
            }
            pthread_cond_broadcast(&m->cond);
            pthread_mutex_unlock(&m->lock);
        }
        av_packet_free(&p);
    }
    if (failed)
        no_sound(m);
    audio_close(&m->audio);
    swr_free(&swr);
    av_freep(&out);
    av_frame_free(&f);
    return NULL;
}

/* ---- the video task ---- */

/* A free slot, never the one on show.  Called with the lock held. */
static struct Picture *free_slot(struct Media *m, int serial)
{
    while (!m->quit && m->serial == serial && m->ready >= NPICS - 1)
        pthread_cond_wait(&m->cond, &m->lock);
    return m->quit || m->serial != serial ? NULL
        : &m->pic[(m->head + m->ready) % NPICS];
}

/* Decode less while we are behind: first the loop filter, then B frames. */
static void hurry(AVCodecContext *c, int64_t late)
{
    if (late > 300000)
        c->skip_frame = AVDISCARD_NONREF;
    else if (late < 60000)
        c->skip_frame = AVDISCARD_DEFAULT;
    if (late > 100000)
        c->skip_loop_filter = AVDISCARD_ALL;
    else if (late < 0)
        c->skip_loop_filter = AVDISCARD_DEFAULT;
}

/*
 * Too late: go on with the next key picture in the queue that is still to
 * come, or else the last one there is.  Called with the lock held.
 */
static void leap(struct Media *m, AVStream *st, int64_t t)
{
    struct Pkt *n, *key = NULL;
    int serial;

    for (n = m->vq.first; n && n->p; n = n->next)
        if (n->p->flags & AV_PKT_FLAG_KEY) {
            key = n;
            if (n->p->pts != AV_NOPTS_VALUE
                && av_rescale_q(n->p->pts, st->time_base, US) - m->start >= t)
                break;
        }
    while (key && m->vq.first != key) {
        AVPacket *p = take(&m->vq, &serial);
        av_packet_free(&p);
        m->n_late++;
    }
}

static void *video_task(void *arg)
{
    struct Media *m = arg;
    AVStream *st = m->fc->streams[m->vstream];
    AVRational fr = av_guess_frame_rate(m->fc, st, NULL);
    int64_t frame = fr.num && fr.den ? av_rescale(SECOND, fr.den, fr.num) : 40000;
    int64_t next = 0, t, late;
    AVFrame *f = av_frame_alloc();
    struct Converter conv;
    int serial = 0, ps, dropped = 0, fmt, w, h;
    struct Picture *pic;
    AVPacket *p;

    priority(-1);
    memset(&conv, 0, sizeof(conv));
    while (f) {
        pthread_mutex_lock(&m->lock);
        while (!m->quit && serial == m->serial && !m->vq.count)
            pthread_cond_wait(&m->cond, &m->lock);
        if (m->quit) {
            pthread_mutex_unlock(&m->lock);
            break;
        }
        if (serial != m->serial) {
            serial = m->serial;
            pthread_mutex_unlock(&m->lock);
            avcodec_flush_buffers(m->vdec);
            dropped = 0;
            continue;
        }
        p = take(&m->vq, &ps);
        pthread_cond_broadcast(&m->cond);
        pthread_mutex_unlock(&m->lock);
        if (ps != serial) {
            av_packet_free(&p);
            continue;
        }
        avcodec_send_packet(m->vdec, p);
        while (avcodec_receive_frame(m->vdec, f) >= 0) {
            t = f->best_effort_timestamp;
            t = t == AV_NOPTS_VALUE ? next
                : av_rescale_q(t, st->time_base, US) - m->start;
            next = t + frame;
            pthread_mutex_lock(&m->lock);
            late = m->paused || m->step ? NO_TIME : clock_locked(m);
            late = late == NO_TIME ? 0 : late - t;
            hurry(m->vdec, late);
            if (late > 200000)
                leap(m, st, t + late);
            if (late > frame + 80000 && dropped < 8) {
                /* Too late, but show one now and then.  Not sooner: decoding
                 * took most of the time, and that is spent. */
                dropped++;
                m->n_late++;
                pthread_mutex_unlock(&m->lock);
                continue;
            }
            dropped = 0;
            pic = free_slot(m, serial);
            fmt = m->out_fmt; w = m->out_w; h = m->out_h;
            pthread_mutex_unlock(&m->lock);
            if (!pic)
                break;
            if (w <= 0 || h <= 0 || !convert(&conv, f, pic, fmt, w, h))
                continue;
            pic->pts = t;
            pthread_mutex_lock(&m->lock);
            if (m->serial == serial) {
                pic->serial = serial;
                m->ready++;
                pthread_cond_broadcast(&m->cond);
            }
            pthread_mutex_unlock(&m->lock);
        }
        if (!p) {
            pthread_mutex_lock(&m->lock);
            if (m->serial == serial)
                m->vdone = 1;
            pthread_mutex_unlock(&m->lock);
        }
        av_packet_free(&p);
    }
    convert_free(&conv);
    av_frame_free(&f);
    return NULL;
}

/* ---- for the main task ---- */

/* The next picture if it is due, else NULL and the time until it is. */
struct Picture *media_picture(struct Media *m, int64_t *wait)
{
    struct Picture *p = NULL, *q;
    int64_t t, d;

    *wait = 40000;
    pthread_mutex_lock(&m->lock);
    t = clock_locked(m);
    while (m->ready) {
        q = &m->pic[m->head];
        if (q->serial != m->serial || q->fmt != m->out_fmt) {
            m->head = (m->head + 1) % NPICS;
            m->ready--;
            m->shown = -1;
            pthread_cond_broadcast(&m->cond);
            continue;
        }
        if (!m->step) {
            if (m->paused)
                break;
            if (t == NO_TIME) {
                if (m->have_aplayer && !m->audio_done) {
                    *wait = 5000;       /* the sound has not started */
                    break;
                }
                set_wall(m, q->pts);
                t = q->pts;
            }
            d = q->pts - t;
            if (d > 4000) {
                if (d < *wait)
                    *wait = d;
                break;
            }
            if (m->ready > 1 && m->pic[(m->head + 1) % NPICS].pts <= t) {
                m->n_dropped++;
                m->head = (m->head + 1) % NPICS;
                m->ready--;
                m->shown = -1;
                pthread_cond_broadcast(&m->cond);
                continue;
            }
            m->drift += d < 0 ? -d : d;
        } else if (!m->have_aplayer || m->audio_done)
            set_wall(m, q->pts);
        if (m->step)
            m->position = q->pts;
        m->step = 0;
        m->n_shown++;
        m->shown = m->head;
        m->head = (m->head + 1) % NPICS;
        m->ready--;
        p = q;
        *wait = 0;                      /* look at the one after it */
        pthread_cond_broadcast(&m->cond);
        break;
    }
    pthread_mutex_unlock(&m->lock);
    return p;
}

struct Picture *media_shown(struct Media *m)
{
    return m->shown < 0 || m->pic[m->shown].fmt != m->out_fmt ? NULL
        : &m->pic[m->shown];
}

int media_ended(struct Media *m)
{
    int r;

    pthread_mutex_lock(&m->lock);
    r = m->eof && !m->seek_req && (!m->have_aplayer || m->audio_done)
        && (!m->have_vdecoder || (m->vdone && !m->ready));
    pthread_mutex_unlock(&m->lock);
    return r;
}

void media_output(struct Media *m, int fmt, int w, int h)
{
    int again;

    pthread_mutex_lock(&m->lock);
    again = m->out_w && (fmt != m->out_fmt || w != m->out_w || h != m->out_h)
            && m->paused;
    m->out_fmt = fmt;
    m->out_w = w;
    m->out_h = h;
    pthread_mutex_unlock(&m->lock);
    if (again)                          /* the still picture in its new size */
        media_seek(m, media_clock(m));
}

void media_pause(struct Media *m, int on)
{
    pthread_mutex_lock(&m->lock);
    if (on != m->paused) {
        clock_locked(m);
        m->paused = on;
        if (m->wall_valid)
            set_wall(m, on ? m->position : m->wall_pts);
        pthread_cond_broadcast(&m->cond);
    }
    pthread_mutex_unlock(&m->lock);
}

void media_seek(struct Media *m, int64_t to)
{
    if (to < 0)
        to = 0;
    if (m->duration && to > m->duration - SECOND)
        to = m->duration > SECOND ? m->duration - SECOND : 0;
    pthread_mutex_lock(&m->lock);
    m->seek_to = to;
    m->seek_req = 1;
    m->serial++;
    m->eof = m->vdone = 0;
    m->audio_done = m->audio_failed;
    m->audio.valid = 0;
    m->wall_valid = 0;
    m->step = m->have_vdecoder;
    m->position = to;
    empty(&m->aq);
    empty(&m->vq);
    pthread_cond_broadcast(&m->cond);
    pthread_mutex_unlock(&m->lock);
}

void media_volume(struct Media *m, int volume)
{
    m->volume = m->audio.volume = volume;
}

/* Where FFmpeg has two, the integer decoder: far faster on a 68k. */
static const AVCodec *find_decoder(enum AVCodecID id)
{
    const AVCodec *c = NULL;

    switch (id) {
    case AV_CODEC_ID_MP1: c = avcodec_find_decoder_by_name("mp1"); break;
    case AV_CODEC_ID_MP2: c = avcodec_find_decoder_by_name("mp2"); break;
    case AV_CODEC_ID_MP3: c = avcodec_find_decoder_by_name("mp3"); break;
    case AV_CODEC_ID_AAC: c = avcodec_find_decoder_by_name("aac_fixed"); break;
    case AV_CODEC_ID_AC3: c = avcodec_find_decoder_by_name("ac3_fixed"); break;
    }
    return c ? c : avcodec_find_decoder(id);
}

static AVCodecContext *decoder(struct Media *m, int stream)
{
    AVCodecParameters *par = m->fc->streams[stream]->codecpar;
    const AVCodec *codec = find_decoder(par->codec_id);
    AVCodecContext *c = codec ? avcodec_alloc_context3(codec) : NULL;

    if (!c)
        return NULL;
    c->thread_count = 1;                /* one CPU */
    /* Its small errors last until the next key picture.  MPEG-4 can have
     * hundreds of pictures between two of them, so it keeps the exact one. */
    if (codec->id == AV_CODEC_ID_MPEG1VIDEO
        || codec->id == AV_CODEC_ID_MPEG2VIDEO
        || codec->id == AV_CODEC_ID_MJPEG)
        c->idct_algo = FF_IDCT_FASTM68K;
    if (avcodec_parameters_to_context(c, par) < 0
        || (c->pkt_timebase = m->fc->streams[stream]->time_base,
            avcodec_open2(c, codec, NULL) < 0))
        avcodec_free_context(&c);
    return c;
}

struct Media *media_open(const char *name, int use_video, int use_audio,
                         int force_paula, char *err, int errlen)
{
    struct Media *m = calloc(1, sizeof(*m));
    char url[520];
    int r, n;

    if (!m) {
        snprintf(err, errlen, "%s", "out of memory");
        return NULL;
    }
    snprintf(m->name, sizeof(m->name), "%s", name);
    m->vstream = m->astream = m->shown = -1;
    m->force_paula = force_paula;
    m->out_fmt = -1;
    pthread_mutex_init(&m->lock, NULL);
    pthread_cond_init(&m->cond, NULL);
    /* a volume could be called like one of FFmpeg's protocols */
    snprintf(url, sizeof(url), "%s%s", strstr(name, "://") ? "" : "file:", name);
    r = avformat_open_input(&m->fc, url, NULL, NULL);
    if (r >= 0)
        r = avformat_find_stream_info(m->fc, NULL);
    if (r < 0) {
        av_strerror(r, err, errlen);
        media_close(m);
        return NULL;
    }
    n = use_video ? av_find_best_stream(m->fc, AVMEDIA_TYPE_VIDEO, -1, -1,
                                        NULL, 0) : -1;
    /* a cover picture is not a film */
    if (n >= 0 && !(m->fc->streams[n]->disposition
                    & AV_DISPOSITION_ATTACHED_PIC)
        && (m->vdec = decoder(m, n)) != NULL)
        m->vstream = n;
    n = use_audio ? av_find_best_stream(m->fc, AVMEDIA_TYPE_AUDIO, -1,
                                        m->vstream, NULL, 0) : -1;
    if (n >= 0 && (m->adec = decoder(m, n)) != NULL)
        m->astream = n;
    if (m->vstream < 0 && m->astream < 0) {
        snprintf(err, errlen, "%s", "no video or audio that can be played");
        media_close(m);
        return NULL;
    }
    for (n = 0; n < (int)m->fc->nb_streams; n++)
        if (n != m->vstream && n != m->astream)
            m->fc->streams[n]->discard = AVDISCARD_ALL;
    m->duration = m->fc->duration > 0 ? m->fc->duration : 0;
    m->start = m->fc->start_time != AV_NOPTS_VALUE ? m->fc->start_time : 0;
    n = 0;
    if (m->vdec) {
        AVRational sar = av_guess_sample_aspect_ratio(m->fc,
                             m->fc->streams[m->vstream], NULL);
        m->width = m->vdec->width;
        m->height = m->vdec->height;
        if (sar.num > 0 && sar.den > 0)
            m->width = (int)av_rescale(m->width, sar.num, sar.den);
        n = snprintf(m->info, sizeof(m->info), "%s %dx%d", 
                     avcodec_get_name(m->vdec->codec_id),
                     m->vdec->width, m->vdec->height);
    }
    if (m->adec)
        snprintf(m->info + n, sizeof(m->info) - n, "%s%s %d Hz %d ch",
                 n ? ", " : "", avcodec_get_name(m->adec->codec_id),
                 m->adec->sample_rate, m->adec->ch_layout.nb_channels);
    return m;
}

int media_start(struct Media *m)
{
    m->audio.volume = m->volume;
    m->step = m->vdec != NULL;
    if (m->adec)
        m->have_aplayer = !pthread_create(&m->aplayer, NULL, audio_task, m);
    if (m->vdec)
        m->have_vdecoder = !pthread_create(&m->vdecoder, NULL, video_task, m);
    m->have_reader = !pthread_create(&m->reader, NULL, reader, m);
    return m->have_reader && (m->have_aplayer || m->have_vdecoder);
}

void media_close(struct Media *m)
{
    int i;

    if (!m)
        return;
    pthread_mutex_lock(&m->lock);
    m->quit = 1;
    pthread_cond_broadcast(&m->cond);
    pthread_mutex_unlock(&m->lock);
    if (m->have_reader)
        pthread_join(m->reader, NULL);
    if (m->have_vdecoder)
        pthread_join(m->vdecoder, NULL);
    if (m->have_aplayer)
        pthread_join(m->aplayer, NULL);
    empty(&m->aq);
    empty(&m->vq);
    for (i = 0; i < NPICS; i++)
        av_freep(&m->pic[i].data);
    avcodec_free_context(&m->vdec);
    avcodec_free_context(&m->adec);
    avformat_close_input(&m->fc);
    free(m);
}

/* How fast is this machine?  Decodes and converts without showing. */
int media_bench(struct Media *m, int seconds)
{
    AVPacket *p = av_packet_alloc();
    AVFrame *f = av_frame_alloc();
    struct Converter conv;
    struct Picture pic;
    int64_t begin = now(), t, tv = 0, ta = 0, tc = 0, tr = 0, alen = 0;
    int nv = 0, r;
    AVRational fr = { 0, 1 };

    memset(&pic, 0, sizeof(pic));
    memset(&conv, 0, sizeof(conv));
    if (m->vdec)
        fr = av_guess_frame_rate(m->fc, m->fc->streams[m->vstream], NULL);
    while (p && f && now() - begin < seconds * SECOND) {
        AVCodecContext *c;

        t = now();
        r = av_read_frame(m->fc, p);
        tr += now() - t;
        if (r < 0)
            break;
        c = p->stream_index == m->vstream ? m->vdec
            : p->stream_index == m->astream ? m->adec : NULL;
        t = now();
        if (c && avcodec_send_packet(c, p) >= 0)
            while (avcodec_receive_frame(c, f) >= 0) {
                if (c == m->adec) {
                    alen += f->nb_samples * SECOND / f->sample_rate;
                    continue;
                }
                tv += now() - t;
                t = now();
                convert(&conv, f, &pic, m->out_fmt, m->out_w, m->out_h);
                tc += now() - t;
                t = now();
                nv++;
            }
        if (c == m->adec)
            ta += now() - t;
        else if (c)
            tv += now() - t;
        av_packet_unref(p);
    }
    t = now() - begin;
    printf("%s\n%s\nread %ld ms", m->name, m->info, (long)(tr / 1000));
    if (nv)
        printf("; video %d frames, decode %ld ms, convert to %dx%d %ld ms: "
               "%.1f of %.1f frames/s", nv, (long)(tv / 1000), m->out_w,
               m->out_h, (long)(tc / 1000), nv * 1e6 / (double)(tv + tc + 1),
               fr.den ? (double)fr.num / fr.den : 0.0);
    if (alen)
        printf("; audio %ld ms in %ld ms: %.1f times real time",
               (long)(alen / 1000), (long)(ta / 1000),
               (double)alen / (double)(ta + 1));
    printf("\n");
    av_freep(&pic.data);
    convert_free(&conv);
    av_frame_free(&f);
    av_packet_free(&p);
    return 0;
}
