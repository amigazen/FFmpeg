/*
 * display.c - where pictures go: a window on a true or high colour screen
 * (CyberGraphX, Picasso96), or a screen of our own on the Amiga chips, in
 * 256 colours (AGA) or 16 greys.
 */
#include "player.h"
#include "cgx.h"
#include <graphics/clip.h>
#include <graphics/gfxbase.h>
#include <graphics/modeid.h>
#include <graphics/videocontrol.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <string.h>

struct Library *CyberGfxBase;
struct GfxBase *GfxBase;
struct IntuitionBase *IntuitionBase;

int display_init(void)
{
    GfxBase = (struct GfxBase *)OpenLibrary((STRPTR)"graphics.library", 40);
    IntuitionBase = (struct IntuitionBase *)
        OpenLibrary((STRPTR)"intuition.library", 40);
    if (!GfxBase || !IntuitionBase)
        return 0;
    CyberGfxBase = OpenLibrary((STRPTR)"cybergraphics.library", 40);
    return 1;
}

void display_exit(void)
{
    if (CyberGfxBase)
        CloseLibrary(CyberGfxBase);
    CyberGfxBase = NULL;
    if (IntuitionBase)
        CloseLibrary((struct Library *)IntuitionBase);
    if (GfxBase)
        CloseLibrary((struct Library *)GfxBase);
}

static int true_colour(struct Screen *s)
{
    struct BitMap *bm = s->RastPort.BitMap;

    return CyberGfxBase && GetCyberMapAttr(bm, CYBRMATTR_ISCYBERGFX)
        && GetCyberMapAttr(bm, CYBRMATTR_DEPTH) > 8;
}

static int card_format(struct Screen *s)
{
    int f = GetCyberMapAttr(s->RastPort.BitMap, CYBRMATTR_PIXFMT);

    return card_bytes(f) ? OUT_CARD + f : OUT_RGB24;
}

static void palette(struct Screen *s, int fmt)
{
    static uint32_t rgb[256];
    static ULONG t[2 + 256 * 3];
    int i, n = fmt == OUT_GREY4 ? 16 : 256;
    ULONG *c = t;

    convert_palette(fmt, rgb);
    *c++ = (ULONG)n << 16;
    for (i = 0; i < n; i++) {
        *c++ = (rgb[i] >> 16) * 0x01010101UL;
        *c++ = (rgb[i] >> 8 & 255) * 0x01010101UL;
        *c++ = (rgb[i] & 255) * 0x01010101UL;
    }
    *c = 0;
    LoadRGB32(&s->ViewPort, t);
}

static struct Screen *open_screen(ULONG id, int w, int h, int depth, UWORD *pens)
{
    /* the pointer in colours 241-243: 17-19, as usual, are nearly black */
    static struct TagItem sprites[] = {
        { VTAG_SPEVEN_BASE_SET, 240 }, { VTAG_END_CM, 0 }
    };
    struct TagItem t[16];
    int n = 0;

#define TAG(a, b) (t[n].ti_Tag = (a), t[n++].ti_Data = (ULONG)(b))
    TAG(SA_DisplayID, id);
    TAG(SA_Width, w);
    TAG(SA_Height, h);
    TAG(SA_Depth, depth);
    TAG(SA_Title, NAME);
    TAG(SA_ShowTitle, FALSE);
    TAG(SA_Quiet, TRUE);
    TAG(SA_Type, CUSTOMSCREEN);
    TAG(SA_Pens, pens);
    if (depth > 8)
        TAG(SA_SharePens, TRUE);
    if (depth == 8)
        TAG(SA_VideoControl, sprites);
    TAG(TAG_DONE, 0);
    return OpenScreenTagList(NULL, t);
}

static struct Screen *own_rtg(int w, int h)
{
    static UWORD pens[] = { 0xFFFF };
    static int depths[] = { 24, 32, 16, 15 };
    struct DimensionInfo di;
    struct TagItem t[4];
    struct Screen *s;
    ULONG id;
    int i;

    for (i = 0; i < 4; i++) {
        t[0].ti_Tag = CYBRBIDTG_Depth;         t[0].ti_Data = depths[i];
        t[1].ti_Tag = CYBRBIDTG_NominalWidth;  t[1].ti_Data = w < 640 ? 640 : w;
        t[2].ti_Tag = CYBRBIDTG_NominalHeight; t[2].ti_Data = h < 480 ? 480 : h;
        t[3].ti_Tag = TAG_DONE;
        id = BestCModeIDTagList(t);
        if (id == INVALID_ID || !IsCyberModeID(id)
            || !GetDisplayInfoData(NULL, (UBYTE *)&di, sizeof(di), DTAG_DIMS, id))
            continue;
        s = open_screen(id, di.Nominal.MaxX + 1, di.Nominal.MaxY + 1,
                        depths[i], pens);
        if (s && true_colour(s))
            return s;
        if (s)
            CloseScreen(s);
    }
    return NULL;
}

/*
 * Low resolution unless the film is much larger: every pixel costs a
 * chunky to planar conversion into slow chip memory.
 */
static struct Screen *own_native(struct Display *d, int w, int h, int grey)
{
    /*
     * Background, also of windows and requesters, is always colour 0, and
     * that is black here, for films: so text is white.  In turn: detail,
     * block, TEXT, shine, shadow, fill, text on fill, BACKGROUND, highlighted
     * text, and the menus' text, background and frame.
     */
    static UWORD colour[] = { 0, 255, 255, 255, 95, 159, 0, 0, 255,
                              0, 255, 0, 0xFFFF };
    static UWORD greys[] = { 0, 15, 15, 15, 5, 9, 0, 0, 15, 0, 15, 0, 0xFFFF };
    static UWORD greys8[] = { 0, 255, 255, 255, 80, 150, 0, 0, 255,
                              0, 255, 0, 0xFFFF };
    int aga = (GfxBase->ChipRevBits0 & (GFXF_AA_ALICE | GFXF_AA_LISA))
              == (GFXF_AA_ALICE | GFXF_AA_LISA);
    int pal = (GfxBase->DisplayFlags & PAL) != 0;
    ULONG id = pal ? PAL_MONITOR_ID : NTSC_MONITOR_ID;
    struct Screen *s;
    int sh = pal ? 256 : 200;

    grey |= !aga;
    s = open_screen(id | LORES_KEY, 320, sh, aga ? 8 : 4,
                    !aga ? greys : grey ? greys8 : colour);
    if (!s)
        return NULL;
    d->depth = aga ? 8 : 4;
    d->grey = grey;
    d->fmt = !aga ? OUT_GREY4 : grey ? OUT_GREY8 : OUT_PAL;
    palette(s, d->fmt);
    return s;
}

struct Screen *display_screen(struct Display *d, struct DisplayWish *w,
                              struct Screen **lock)
{
    struct Screen *s = LockPubScreen((STRPTR)w->pubscreen);

    *lock = NULL;
    d->own = NULL;
    d->grey = 0;
    if (!s && w->pubscreen)
        s = LockPubScreen(NULL);
    if (s && !w->full && !w->native && true_colour(s)) {
        d->rtg = 1;
        d->fmt = card_format(s);
        *lock = s;
        return s;
    }
    if (s)
        UnlockPubScreen(NULL, s);
    s = NULL;
    if (CyberGfxBase && !w->native)
        s = own_rtg(w->w, w->h);
    if (s) {
        d->rtg = 1;
        d->fmt = card_format(s);
    } else {
        s = own_native(d, w->w, w->h, w->grey);
        d->rtg = 0;
    }
    d->own = s;
    return s;
}

void display_close_screen(struct Display *d)
{
    if (d->own)
        CloseScreen(d->own);
    d->own = NULL;
}

static void black(struct Display *d, struct Window *win, int x, int y,
                  int w, int h)
{
    if (w <= 0 || h <= 0)
        return;
    if (d->own && !d->rtg)
        SetAPen(win->RPort, 0);
    else {
        struct DrawInfo *di = GetScreenDrawInfo(win->WScreen);
        SetAPen(win->RPort, di ? di->dri_Pens[SHADOWPEN] : 1);
        if (di)
            FreeScreenDrawInfo(win->WScreen, di);
    }
    SetDrMd(win->RPort, JAM1);
    RectFill(win->RPort, x, y, x + w - 1, y + h - 1);
}

/* The video area has moved: how large will pictures be in it? */
void display_area(struct Display *d, struct Window *win, int x, int y,
                  int w, int h, int vw, int vh)
{
    d->x = x; d->y = y; d->w = w; d->h = h;
    d->pw = d->ph = 0;
    if (w < 16 || h < 16)
        return;
    black(d, win, x, y, w, h);
    if (vw <= 0 || vh <= 0)
        return;
    if ((int64_t)w * vh > (int64_t)h * vw) {
        d->ph = h;
        d->pw = (int)((int64_t)h * vw / vh);
    } else {
        d->pw = w;
        d->ph = (int)((int64_t)w * vh / vw);
    }
    d->pw &= d->rtg ? ~15 : ~31;        /* direct() wants groups of 32 */
    d->ph &= ~1;
    if (d->pw < 32)
        d->pw = 32;
    if (d->ph < 2)
        d->ph = 2;
}

void c2p_high(const uint8_t *src, uint32_t *low, uint8_t **planes, int n);
void c2p_low(const uint32_t *low, uint8_t **planes, int n);

/*
 * To the bitplanes of our own screen, many times faster than
 * WriteChunkyPixels() of Kickstart 3.1.  Not when something is in front of
 * the window; menus hold the layer lock while they are up.
 */
static int direct(struct Window *win, struct Picture *p, int x, int y,
                  int w, int h)
{
    static uint32_t low[4 * 64];
    struct BitMap *bm = win->WScreen->RastPort.BitMap;
    struct Layer *l = win->WLayer;
    uint8_t *planes[8], *s = p->data;
    uint32_t *q = (uint32_t *)low;
    int i, k, n = w / 32, ok;

    x += win->LeftEdge;
    y += win->TopEdge;
    if ((x & 15) || (w & 31) || n < 1 || n > 64 || (p->stride & 3)
        || (bm->Depth != 8 && bm->Depth != 4) || x < 0 || y < 0
        || y + h > bm->Rows || x + w > bm->BytesPerRow * 8
        || !(GetBitMapAttr(bm, BMA_FLAGS) & BMF_STANDARD))
        return 0;
    LockLayerRom(l);
    ok = l->ClipRect && !l->ClipRect->Next && !l->ClipRect->obscured;
    if (ok) {
        for (k = 0; k < bm->Depth; k++)
            planes[k] = bm->Planes[k] + (long)y * bm->BytesPerRow + x / 8;
        for (i = 0; i < h; i++, s += p->stride) {
            if (bm->Depth == 8)
                c2p_high(s, q, planes + 4, n);
            else
                for (k = 0; k < n * 4; k++)
                    q[k] = ((uint32_t *)s)[2 * k] << 4
                           | ((uint32_t *)s)[2 * k + 1];
            c2p_low(q, planes, n);
            for (k = 0; k < bm->Depth; k++)
                planes[k] += bm->BytesPerRow;
        }
    }
    UnlockLayerRom(l);
    return ok;
}

/*
 * Straight into the memory of the card, wherever the window can be seen.
 * Nothing else may be called while the bitmap is locked.
 */
static void to_card(struct Window *win, struct Picture *p, int x, int y,
                    int w, int h)
{
    struct Layer *l = win->WLayer;
    struct ClipRect *cr;
    struct TagItem t[4];
    ULONG base = 0, row = 0, format = ~0UL;
    int bytes = card_bytes(p->fmt - OUT_CARD), x0, y0, x1, y1, n;
    APTR lock;

    t[0].ti_Tag = LBMI_BASEADDRESS; t[0].ti_Data = (ULONG)&base;
    t[1].ti_Tag = LBMI_BYTESPERROW; t[1].ti_Data = (ULONG)&row;
    t[2].ti_Tag = LBMI_PIXFMT;      t[2].ti_Data = (ULONG)&format;
    t[3].ti_Tag = TAG_DONE;
    LockLayerRom(l);
    x += l->bounds.MinX;
    y += l->bounds.MinY;
    lock = LockBitMapTagList(win->RPort->BitMap, t);
    if (lock) {
        if (base && format == p->fmt - OUT_CARD)
            for (cr = l->ClipRect; cr; cr = cr->Next) {
                if (cr->obscured)
                    continue;
                x0 = cr->bounds.MinX > x ? cr->bounds.MinX : x;
                y0 = cr->bounds.MinY > y ? cr->bounds.MinY : y;
                x1 = cr->bounds.MaxX + 1 < x + w ? cr->bounds.MaxX + 1 : x + w;
                y1 = cr->bounds.MaxY + 1 < y + h ? cr->bounds.MaxY + 1 : y + h;
                n = (x1 - x0) * bytes;
                if (n > 0)
                    for (; y0 < y1; y0++)
                        memcpy((uint8_t *)base + y0 * row + x0 * bytes,
                               p->data + (y0 - y) * p->stride
                               + (x0 - x) * bytes, n);
            }
        UnLockBitMap(lock);
    }
    UnlockLayerRom(l);
}

void display_draw(struct Display *d, struct Window *win, struct Picture *p)
{
    int w = p->w, h = p->h, x, y;

    if (d->w < 16 || d->h < 16)
        return;
    if (w > d->w)
        w = d->w;
    if (h > d->h)
        h = d->h;
    x = d->x + (d->w - w) / 2;
    y = d->y + (d->h - h) / 2;
    if (p->fmt >= OUT_CARD)
        to_card(win, p, x, y, w, h);
    else if (d->rtg)
        WritePixelArray(p->data, 0, 0, p->stride, win->RPort, x, y, w, h,
                        RECTFMT_RGB);
    else if (!d->own || !direct(win, p, x, y, w, h)) {
        WriteChunkyPixels(win->RPort, x, y, x + w - 1, y + h - 1,
                          p->data, p->stride);
    }
}
