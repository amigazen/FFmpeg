/*
 * audio.c - sound output through ahi.device, or audio.device (8 bit
 * stereo) without AHI, and the clock made from it.
 *
 * Four buffers of about 90 ms go to the device one after another; with AHI
 * two of 180 ms, as no more than one request may wait behind another.  The
 * clock is the start of the buffer being heard plus the time since then.
 * It is set again whenever we see a buffer end, so the crystal of the sound
 * hardware leads, not the E clock.
 *
 * Sound is played at the rate of the file, or at a half, a quarter... of
 * it where the hardware can't go so fast; each sample is then the mean of
 * two, four...  Real resampling costs more than decoding does.  Paula's
 * period makes the rate up to 0.3% wrong, which the clock makes up for.
 */
#include "player.h"
#include "ahi.h"
#include <exec/memory.h>
#include <devices/audio.h>
#include <graphics/gfxbase.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <string.h>

/* exec has no BeginIO(); amiga.lib's calls this device vector. */
struct Device *PaulaBase;               /* not static: AC loses it then */
void PaulaBegin(struct IORequest *r);
#pragma libcall PaulaBase PaulaBegin 1e 901

static void set_clock(struct Audio *a, int64_t pts, int64_t t)
{
    Forbid();
    a->base_pts = pts;
    a->base_time = t;
    a->valid = 1;
    Permit();
}

int64_t audio_clock(struct Audio *a)
{
    int64_t t, limit;
    int valid;

    Forbid();
    valid = a->valid;
    t = a->base_pts - a->base_time;
    limit = a->limit;
    Permit();
    if (!valid)
        return NO_TIME;
    t += now();
    return t < limit ? t : limit;
}

static int lanes(struct Audio *a)
{
    return a->paula ? 2 : 1;
}

static void set_rate(struct Audio *a, int rate, int channels, int max)
{
    a->channels = channels > 1 ? 2 : 1;
    a->in_rate = rate;
    a->shift = 0;
    while (rate >> a->shift > max)
        a->shift++;
    a->rate = rate >> a->shift;
}

static int open_ahi(struct Audio *a, int rate, int channels)
{
    struct AHIRequest *r;
    int i;

    a->port = CreateMsgPort();
    if (!a->port)
        return 0;
    r = (struct AHIRequest *)CreateIORequest(a->port, sizeof(*r));
    if (!r)
        return 0;
    r->ahir_Version = 4;
    if (OpenDevice((STRPTR)AHI_NAME, 0, (struct IORequest *)r, 0)) {
        DeleteIORequest((struct IORequest *)r);
        return 0;
    }
    a->first = r;
    a->paula = 0;
    a->bufs = 2;
    set_rate(a, rate, channels, 48000);
    a->size = a->rate * 18 / 100;
    for (i = 0; i < a->bufs; i++) {
        struct AHIRequest *c = AllocVec(sizeof(*c), MEMF_PUBLIC);
        if (!c)
            return 0;
        CopyMem(r, c, sizeof(*c));
        a->buf[i].req[0] = c;
        a->buf[i].mem[0] = AllocVec(a->size * 2 * a->channels, MEMF_PUBLIC);
        if (!a->buf[i].mem[0])
            return 0;
    }
    return 1;
}

static int open_paula(struct Audio *a, int rate, int channels)
{
    static UBYTE pairs[4] = { 3, 5, 10, 12 };
    struct IOAudio *r;
    ULONG clock, period, pair;
    int i, k;

    a->port = CreateMsgPort();
    if (!a->port)
        return 0;
    r = (struct IOAudio *)CreateIORequest(a->port, sizeof(*r));
    if (!r)
        return 0;
    r->ioa_Request.io_Message.mn_Node.ln_Pri = 50;
    r->ioa_Data = pairs;
    r->ioa_Length = sizeof(pairs);
    if (OpenDevice((STRPTR)AUDIONAME, 0, (struct IORequest *)r, 0)) {
        DeleteIORequest((struct IORequest *)r);
        return 0;
    }
    PaulaBase = r->ioa_Request.io_Device;
    a->first = r;
    a->paula = 1;
    a->bufs = ABUFS;
    clock = (GfxBase->DisplayFlags & PAL) ? 3546895 : 3579545;
    set_rate(a, rate, channels, 28600);
    period = (clock + a->rate / 2) / a->rate;
    if (period < 124)
        period = 124;
    a->size = (a->rate * 9 / 100) & ~1;
    pair = (ULONG)r->ioa_Request.io_Unit;
    for (i = 0; i < ABUFS; i++)
        for (k = 0; k < 2; k++) {
            struct IOAudio *c = AllocVec(sizeof(*c), MEMF_PUBLIC);
            if (!c)
                return 0;
            CopyMem(r, c, sizeof(*c));
            /* channels 0 and 3 are on the left, 1 and 2 on the right */
            c->ioa_Request.io_Unit = (struct Unit *)(pair & (k ? 6 : 9));
            c->ioa_Period = period;
            a->buf[i].req[k] = c;
            a->buf[i].mem[k] = AllocVec(a->size, MEMF_CHIP);
            if (!a->buf[i].mem[k])
                return 0;
        }
    return 1;
}

int audio_open(struct Audio *a, int rate, int channels, int force_paula)
{
    int volume = a->volume;

    memset(a, 0, sizeof(*a));
    if (!force_paula && open_ahi(a, rate, channels)) {
        a->volume = volume;
        return 1;
    }
    audio_close(a);
    if (open_paula(a, rate, channels)) {
        a->volume = volume;
        return 1;
    }
    audio_close(a);
    return 0;
}

static int playing(struct Abuf *b)
{
    return b->busy && !CheckIO((struct IORequest *)b->req[0]);
}

/* Paula: both channels start in the same instant. */
static void both(struct Audio *a, int command)
{
    struct IOAudio r = *(struct IOAudio *)a->first;

    r.ioa_Request.io_Command = command;
    r.ioa_Request.io_Flags = IOF_QUICK;
    PaulaBegin((struct IORequest *)&r);
    if (!(r.ioa_Request.io_Flags & IOF_QUICK))
        WaitIO((struct IORequest *)&r);
}

static void submit(struct Audio *a, int n)
{
    struct Abuf *b = &a->buf[n], *prev = &a->buf[(n + a->bufs - 1) % a->bufs];
    int going = playing(prev), len = b->frames - b->from, k;
    int volume = a->volume;

    if (len <= 0) {
        b->frames = b->from = 0;
        return;
    }
    if (!going && a->valid)
        a->underruns++;
    if (a->paula) {
        if (!going)
            both(a, CMD_STOP);
        for (k = 0; k < 2; k++) {
            struct IOAudio *r = b->req[k];
            r->ioa_Request.io_Command = CMD_WRITE;
            r->ioa_Request.io_Flags = ADIOF_PERVOL;
            r->ioa_Data = b->mem[k] + (b->from & ~1);
            r->ioa_Length = len & ~1;
            r->ioa_Volume = volume * 64 / 100;
            r->ioa_Cycles = 1;
            PaulaBegin((struct IORequest *)r);
        }
        if (!going)
            both(a, CMD_START);
    } else {
        struct AHIRequest *r = b->req[0];
        int bytes = 2 * a->channels;

        r->ahir_Std.io_Command = CMD_WRITE;
        r->ahir_Std.io_Data = b->mem[0] + b->from * bytes;
        r->ahir_Std.io_Length = len * bytes;
        r->ahir_Std.io_Offset = 0;
        r->ahir_Type = a->channels == 2 ? AHI_S16S : AHI_M16S;
        r->ahir_Frequency = a->rate;
        r->ahir_Volume = volume * 0x10000L / 100;
        r->ahir_Position = 0x8000;
        r->ahir_Link = going ? prev->req[0] : NULL;
        SendIO((struct IORequest *)r);
    }
    b->busy = 1;
    a->limit = b->end;
    if (!going)
        set_clock(a, b->pts + b->from * SECOND / a->rate, now());
}

/* Until buffer n is free. */
static void finish(struct Audio *a, int n)
{
    struct Abuf *b = &a->buf[n];
    int k, waited = playing(b);

    if (!b->busy)
        return;
    for (k = 0; k < lanes(a); k++)
        WaitIO((struct IORequest *)b->req[k]);
    a->error = ((struct IORequest *)b->req[0])->io_Error;
    if (waited)                         /* the next one starts now */
        set_clock(a, b->end, now());
    b->busy = b->frames = b->from = 0;
}

/* n frames for Paula: 8 bits, a channel for each side */
static void put8(struct Audio *a, struct Abuf *b, int16_t *s, int n)
{
    int k, i, v, ch = a->channels, shift = a->shift, group = 1 << shift;

    for (k = 0; k < 2; k++) {
        int8_t *d = (int8_t *)b->mem[k] + b->frames;
        int16_t *q = s + (k < ch ? k : 0);

        if (shift == 0)
            for (i = n; i > 0; i--, q += ch)
                *d++ = *q >> 8;
        else if (shift == 1)
            for (i = n; i > 0; i--, q += 2 * ch)
                *d++ = (q[0] + q[ch]) >> 9;
        else
            for (i = n; i > 0; i--) {
                int g;
                for (v = 0, g = group; g > 0; g--, q += ch)
                    v += *q;
                *d++ = v >> (shift + 8);
            }
    }
}

static void put16(struct Audio *a, struct Abuf *b, int16_t *s, int n)
{
    int ch = a->channels, k, i, g, v;
    int16_t *d = (int16_t *)b->mem[0] + b->frames * ch;

    if (!a->shift) {
        CopyMem(s, d, n * 2 * ch);
        return;
    }
    for (i = n; i > 0; i--, s += ch << a->shift)
        for (k = 0; k < ch; k++) {
            for (v = g = 0; g < 1 << a->shift; g++)
                v += s[g * ch + k];
            *d++ = v >> a->shift;
        }
}

/* `n' frames of the played rate, `n << shift' in s */
static void put_frames(struct Audio *a, int16_t *s, int frames, int64_t pts)
{
    int done = 0, n;

    while (done < frames) {
        struct Abuf *b = &a->buf[a->cur];

        finish(a, a->cur);
        if (!b->frames)
            b->pts = pts + done * SECOND / a->rate;
        n = a->size - b->frames;
        if (n > frames - done)
            n = frames - done;
        if (a->paula)
            put8(a, b, s, n);
        else
            put16(a, b, s, n);
        s += (n << a->shift) * a->channels;
        b->frames += n;
        done += n;
        b->end = b->pts + b->frames * SECOND / a->rate;
        if (b->frames == a->size) {
            submit(a, a->cur);
            a->cur = (a->cur + 1) % a->bufs;
        }
    }
}

/* 16 bit samples at in_rate, the channels in turn.  0: no sound any more */
int audio_write(struct Audio *a, int16_t *s, int frames, int64_t pts)
{
    int group = 1 << a->shift, k, n;
    int16_t mean[2 << 5];

    if (a->error && !a->paula) {
        /* AHI opens even when its preferences name a mode it can't use */
        int rate = a->in_rate, channels = a->channels, volume = a->volume;
        audio_close(a);
        if (!open_paula(a, rate, channels))
            audio_close(a);
        a->volume = volume;
        group = 1 << a->shift;
    }
    if (!a->first)
        return 0;

    /* the group the last call left unfinished */
    while (a->summed && frames > 0) {
        for (k = 0; k < a->channels; k++)
            a->sum[k] += *s++;
        frames--;
        pts += SECOND / a->in_rate;
        if (++a->summed == group) {
            a->summed = 0;
            for (n = 0; n < group; n++)
                for (k = 0; k < a->channels; k++)
                    mean[n * a->channels + k] = a->sum[k] >> a->shift;
            put_frames(a, mean, 1, pts);
        }
    }
    n = frames >> a->shift;
    if (n > 0)
        put_frames(a, s, n, pts);
    s += (n << a->shift) * a->channels;
    frames -= n << a->shift;
    if (frames > 0) {
        a->sum[0] = a->sum[1] = 0;
        a->summed = frames;
        while (frames-- > 0)
            for (k = 0; k < a->channels; k++)
                a->sum[k] += *s++;
    }
    return 1;
}

void audio_drain(struct Audio *a)
{
    int i;

    if (a->buf[a->cur].frames && !a->buf[a->cur].busy) {
        submit(a, a->cur);
        a->cur = (a->cur + 1) % a->bufs;
    }
    for (i = 0; i < a->bufs; i++)
        finish(a, (a->cur + i) % a->bufs);
}

static void stop(struct Audio *a)
{
    int i, k, n;

    for (i = a->bufs - 1; i >= 0; i--) {        /* the last one first */
        n = (a->cur + i) % a->bufs;
        for (k = 0; k < lanes(a); k++)
            if (a->buf[n].busy)
                AbortIO((struct IORequest *)a->buf[n].req[k]);
    }
    for (i = 0; i < ABUFS; i++)
        if (a->buf[i].busy) {
            for (k = 0; k < lanes(a); k++)
                WaitIO((struct IORequest *)a->buf[i].req[k]);
            a->buf[i].busy = 0;
        }
}

void audio_flush(struct Audio *a)
{
    int i;

    stop(a);
    for (i = 0; i < ABUFS; i++)
        a->buf[i].frames = a->buf[i].from = 0;
    a->cur = a->summed = 0;
    a->valid = 0;
}

void audio_pause(struct Audio *a)
{
    int64_t pos = audio_clock(a);
    int i, from;

    stop(a);
    if (pos != NO_TIME)
        for (i = 0; i < ABUFS; i++) {
            struct Abuf *b = &a->buf[i];
            if (b->frames && b->pts < pos) {
                from = (int)((pos - b->pts) * a->rate / SECOND);
                if (from >= b->frames)
                    b->frames = b->from = 0;
                else if (from > b->from)
                    b->from = from;
            }
        }
    a->valid = 0;
}

void audio_resume(struct Audio *a)
{
    int i, n, cur = a->cur;

    for (i = 0; i < a->bufs; i++) {
        n = (cur + i) % a->bufs;
        /* the one being filled is last in line, and may not be full */
        if (a->buf[n].frames == a->size && !a->buf[n].busy)
            submit(a, n);
    }
}

void audio_close(struct Audio *a)
{
    int i, k;

    if (a->first)
        stop(a);
    for (i = 0; i < ABUFS; i++)
        for (k = 0; k < 2; k++) {
            if (a->buf[i].req[k])
                FreeVec(a->buf[i].req[k]);
            if (a->buf[i].mem[k])
                FreeVec(a->buf[i].mem[k]);
        }
    if (a->first) {
        struct IORequest *r = a->first;
        CloseDevice(r);
        DeleteIORequest(r);
    }
    if (a->port)
        DeleteMsgPort(a->port);
    memset(a, 0, sizeof(*a));
}
