/* grab.c - save the front screen as a PPM file: grab FILE [TICKS]... waits
 * TICKS fiftieths of a second before each picture, FILE gets a number */
#include <stdio.h>
#include <stdlib.h>
#include <graphics/gfxbase.h>
#include <intuition/intuitionbase.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include "../cgx.h"

struct Library *CyberGfxBase;
struct GfxBase *GfxBase;
struct IntuitionBase *IntuitionBase;

static void grab(char *name)
{
    struct Screen *s = IntuitionBase->FirstScreen;
    struct RastPort *rp = &s->RastPort;
    FILE *f = fopen(name, "wb");
    UBYTE *row = malloc(s->Width * 3 + 64);
    ULONG c[3];
    int x, y, k, rtg;

    if (!f || !row)
        return;
    rtg = CyberGfxBase && GetCyberMapAttr(rp->BitMap, CYBRMATTR_ISCYBERGFX)
        && GetCyberMapAttr(rp->BitMap, CYBRMATTR_DEPTH) > 8;
    if (!rtg) {
        struct ColorMap *cm = s->ViewPort.ColorMap;
        static ULONG p[3][3];
        k = cm->SpriteBase_Even;
        GetRGB32(cm, k + 1, 3, p[0]);
        printf("pointer colours from %d: %06lx %06lx %06lx\n", k,
               p[0][0] >> 24 << 16 | p[0][1] >> 24 << 8 | p[0][2] >> 24,
               p[1][0] >> 24 << 16 | p[1][1] >> 24 << 8 | p[1][2] >> 24,
               p[2][0] >> 24 << 16 | p[2][1] >> 24 << 8 | p[2][2] >> 24);
    }
    fprintf(f, "P6\n%d %d\n255\n", s->Width, s->Height);
    for (y = 0; y < s->Height; y++) {
        if (rtg)
            ReadPixelArray(row, 0, 0, s->Width * 3, rp, 0, y, s->Width, 1,
                           RECTFMT_RGB);
        else
            for (x = 0; x < s->Width; x++) {
                static ULONG pal[256][3];
                if (!x && !y)
                    GetRGB32(s->ViewPort.ColorMap, 0,
                             s->ViewPort.ColorMap->Count > 256 ? 256
                             : s->ViewPort.ColorMap->Count, pal[0]);
                k = ReadPixel(rp, x, y);
                row[x * 3] = pal[k][0] >> 24;
                row[x * 3 + 1] = pal[k][1] >> 24;
                row[x * 3 + 2] = pal[k][2] >> 24;
            }
        fwrite(row, 3, s->Width, f);
    }
    fclose(f);
    free(row);
}

int main(int argc, char **argv)
{
    char n[100];
    int i;

    GfxBase = (struct GfxBase *)OpenLibrary("graphics.library", 39);
    IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 39);
    CyberGfxBase = OpenLibrary("cybergraphics.library", 40);
    for (i = 2; i < argc; i++) {
        Delay(atoi(argv[i]));
        sprintf(n, "%s%d.ppm", argv[1], i - 1);
        grab(n);
    }
    if (CyberGfxBase)
        CloseLibrary(CyberGfxBase);
    return 0;
}
