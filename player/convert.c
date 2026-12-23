/*
 * convert.c - decoded pictures to what the display takes.
 *
 * Everything is made YUV 4:2:0 of the right size first; swscale makes true
 * colour of that.  A screen of the Amiga chips has no use
 * for RGB: its palette has 16 levels of brightness of each of 15 tints (3 of
 * U by 5 of V), so that the bytes of the film need only be dithered and put
 * together (rows.s).
 */
#include "player.h"
#include <string.h>
#include <libavutil/pixdesc.h>
#include <libavutil/avutil.h>
#include <libavutil/frame.h>
#include <libavutil/mem.h>
#include <libswscale/swscale.h>

void yuv_rows(const uint8_t *y1, const uint8_t *y2, uint8_t *d1, uint8_t *d2,
              const uint8_t *u, const uint8_t *v, const uint16_t *tab,
              int quads, uint32_t dither1, uint32_t dither2);

#define U_LOW   48                      /* the tints: U 48 128 208, */
#define U_STEP  80
#define V_LOW   40                      /* V 40 84 128 172 216 */
#define V_STEP  44

static const uint32_t dither[4] = { 0x0008020A, 0x0C040E06,
                                    0x030B0109, 0x0F070D05 };
static uint16_t tints[512];

static int level(int x, int low, int step, int n)
{
    x = (x - low + step / 2 + 8 * step) / step - 8;
    return x < 0 ? 0 : x >= n ? n - 1 : x;
}

static void make_tints(void)
{
    int i;

    for (i = 0; i < 256; i++) {
        tints[2 * i] = level(i + U_STEP / 4, U_LOW, U_STEP, 3) << 8
                   | level(i - U_STEP / 4, U_LOW, U_STEP, 3);
        tints[2 * i + 1] = level(i + V_STEP / 4, V_LOW, V_STEP, 5) * 3 << 8
                         | level(i - V_STEP / 4, V_LOW, V_STEP, 5) * 3;
    }
}

static int clip(int x)
{
    x = (x + 512) >> 10;
    return x < 0 ? 0 : x > 255 ? 255 : x;
}

/* The colours, 0xRRGGBB.  Every 16th (15, 31 ... 255) is a grey for the
 * window's own use. */
void convert_palette(int fmt, uint32_t *rgb)
{
    int i, n = fmt == OUT_GREY4 ? 16 : 256;

    for (i = 0; i < n; i++) {
        int y, u = 128, v = 128;

        if (fmt == OUT_GREY8)
            y = i;
        else {
            y = (fmt == OUT_GREY4 ? i : i >> 4) * 256 / 15;
            if (fmt == OUT_PAL) {
                if ((i & 15) == 15) {
                    rgb[i] = (uint32_t)(i >> 4) * 0x111111UL;
                    continue;
                }
                u = U_LOW + (i & 15) % 3 * U_STEP;
                v = V_LOW + (i & 15) / 3 * V_STEP;
            }
        }
        y = (y - 16) * 1192;
        u -= 128;
        v -= 128;
        rgb[i] = (uint32_t)clip(y + 1634 * v) << 16
                 | clip(y - 401 * u - 832 * v) << 8 | clip(y + 2066 * u);
    }
    rgb[0] = 0;                         /* also the border */
}

/* Dithered to 16 greys, one to a byte */
static void grey4(uint8_t *d, const uint8_t *s, int w, uint32_t pat)
{
    const uint32_t *a = (const uint32_t *)s;
    uint32_t *b = (uint32_t *)d, x;

    for (w >>= 2; w > 0; w--) {
        x = *a++;
        x = x - (x >> 4 & 0x0F0F0F0FUL) + pat;
        *b++ = x >> 4 & 0x0F0F0F0FUL;
    }
}

static int room(uint8_t **p, int *alloc, int need)
{
    if (need > *alloc) {
        av_freep(p);
        *p = av_malloc(need);
        *alloc = *p ? need : 0;
    }
    return *p != NULL;
}

/*
 * The nearest pixel; swscale's scaler takes longer than most decoders.
 * tab, if there is one, changes the values.
 */
static void scale(uint8_t *d, int w, int h, const uint8_t *s, int ls,
                  int sw, int sh, const uint8_t *tab)
{
    static uint16_t map[4096];
    const uint8_t *from, *last = NULL;
    const uint16_t *m;
    int x, y;

    if (w > 4096)
        w = 4096;
    for (x = 0; x < w; x++)
        map[x] = (2 * x + 1) * sw / (2 * w);
    for (y = 0; y < h; y++, d += w) {
        from = s + (2 * y + 1) * sh / (2 * h) * ls;
        if (from == last) {
            memcpy(d, d - w, w);
            continue;
        }
        last = from;
        m = map;
        if (tab) {
            for (x = 0; x < w; x++)
                d[x] = tab[from[*m++]];
            continue;
        }
        for (x = w >> 3; x > 0; x--, d += 8, m += 8) {
            d[0] = from[m[0]]; d[1] = from[m[1]];
            d[2] = from[m[2]]; d[3] = from[m[3]];
            d[4] = from[m[4]]; d[5] = from[m[5]];
            d[6] = from[m[6]]; d[7] = from[m[7]];
        }
        for (x = w & 7; x > 0; x--)
            *d++ = from[*m++];
        d -= w;
    }
}

/* Planes of w x h 4:2:0 in buffer n; 0: no memory */
static int planes(struct Converter *c, int n, int w, int h, uint8_t **p, int *ls)
{
    int cw = (w + 1) / 2;

    ls[0] = FFALIGN(w, 16);
    ls[1] = ls[2] = FFALIGN(cw, 16);
    if (!room(&c->buf[n], &c->alloc[n], (ls[0] + ls[1]) * (h + 1) + 64))
        return 0;
    p[0] = c->buf[n];
    p[1] = p[0] + ls[0] * h;
    p[2] = p[1] + ls[1] * ((h + 1) / 2);
    return 1;
}

/* Three planes of bytes, whatever the size of the chroma ones? */
static int planar(const AVPixFmtDescriptor *t)
{
    return t && !(t->flags & (AV_PIX_FMT_FLAG_RGB | AV_PIX_FMT_FLAG_PAL
                              | AV_PIX_FMT_FLAG_HWACCEL))
        && (t->flags & AV_PIX_FMT_FLAG_PLANAR) && t->nb_components >= 3
        && t->comp[0].depth == 8 && t->comp[0].step == 1
        && t->comp[1].step == 1 && t->comp[1].plane == 1;
}

/* Black at 0 and white at 255, as in JPEG, instead of 16 and 235? */
static int full_range(struct AVFrame *f)
{
    return f->color_range == AVCOL_RANGE_JPEG
        || f->format == AV_PIX_FMT_YUVJ420P || f->format == AV_PIX_FMT_YUVJ422P
        || f->format == AV_PIX_FMT_YUVJ444P || f->format == AV_PIX_FMT_YUVJ440P;
}

/* Picture p from frame f, w x h pixels (w: a multiple of 16; h: even) */
int convert(struct Converter *c, struct AVFrame *f, struct Picture *p,
            int fmt, int w, int h)
{
    uint8_t *src[4] = { NULL, NULL, NULL, NULL };
    uint8_t *dst[4] = { NULL, NULL, NULL, NULL };
    int ls[4] = { 0, 0, 0, 0 }, stride[4] = { 0, 0, 0, 0 }, i, y;
    int cw = 1, ch = 1;                 /* log2 of pixels to a chroma value */
    const AVPixFmtDescriptor *desc = av_pix_fmt_desc_get(f->format);
    static uint8_t narrow[256];
    const uint8_t *tab = NULL;

    p->stride = fmt == OUT_RGB24 ? w * 3 : w;
    if (!room(&p->data, &p->alloc, p->stride * h + 64))
        return 0;
    p->w = w;
    p->h = h;
    p->fmt = fmt;
    for (i = 0; i < 4; i++) {
        src[i] = f->data[i];
        ls[i] = f->linesize[i];
    }
    if (planar(desc)) {
        cw = desc->log2_chroma_w;
        ch = desc->log2_chroma_h;
        if (full_range(f)) {
            if (!narrow[255])
                for (i = 0; i < 256; i++)
                    narrow[i] = 16 + i * 219 / 255;
            tab = narrow;
        }
    } else {
        if (!planes(c, 0, f->width, f->height, dst, stride))
            return 0;
        c->to_yuv = sws_getCachedContext(c->to_yuv, f->width, f->height,
                                         f->format, f->width, f->height,
                                         AV_PIX_FMT_YUV420P, SWS_POINT,
                                         NULL, NULL, NULL);
        if (!c->to_yuv)
            return 0;
        sws_scale(c->to_yuv, (const uint8_t * const *)src, ls, 0, f->height,
                  dst, stride);
        memcpy(src, dst, sizeof(src));
        memcpy(ls, stride, sizeof(ls));
    }
    if (w != f->width || h != f->height || cw != 1 || ch != 1 || tab) {
        if (!planes(c, 1, w, h, dst, stride))
            return 0;
        scale(dst[0], w, h, src[0], ls[0], f->width, f->height, tab);
        for (i = 1; i < 3; i++)
            scale(dst[i], w / 2, h / 2, src[i], ls[i],
                  -(-f->width >> cw), -(-f->height >> ch), NULL);
        memcpy(src, dst, sizeof(src));
        ls[0] = w;
        ls[1] = ls[2] = w / 2;
    }
    if (fmt == OUT_RGB24) {
        dst[0] = p->data;
        stride[0] = p->stride;
        c->to_rgb = sws_getCachedContext(c->to_rgb, w, h, AV_PIX_FMT_YUV420P,
                                         w, h, AV_PIX_FMT_RGB24, SWS_POINT,
                                         NULL, NULL, NULL);
        if (!c->to_rgb)
            return 0;
        sws_scale(c->to_rgb, (const uint8_t * const *)src, ls, 0, h, dst, stride);
        return 1;
    }
    if (fmt == OUT_PAL && !tints[511])
        make_tints();
    for (y = 0; y < h; y += 2) {
        const uint8_t *s = src[0] + y * ls[0];
        uint8_t *d = p->data + y * w;

        if (fmt == OUT_PAL)
            yuv_rows(s, s + ls[0], d, d + w, src[1] + y / 2 * ls[1],
                     src[2] + y / 2 * ls[2], tints, w / 4,
                     dither[y & 2], dither[(y & 2) + 1]);
        else if (fmt == OUT_GREY4) {
            grey4(d, s, w, dither[y & 2]);
            grey4(d + w, s + ls[0], w, dither[(y & 2) + 1]);
        } else {
            memcpy(d, s, w);
            memcpy(d + w, s + ls[0], w);
        }
    }
    return 1;
}

void convert_free(struct Converter *c)
{
    int i;

    sws_freeContext(c->to_yuv);
    sws_freeContext(c->to_rgb);
    c->to_yuv = c->to_rgb = NULL;
    for (i = 0; i < 2; i++) {
        av_freep(&c->buf[i]);
        c->alloc[i] = 0;
    }
}
