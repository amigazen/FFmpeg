/*
 * cgx.h - the calls of cybergraphics.library that FFreeplay uses.  Picasso96
 * provides them too.  The NDK has no header for it.
 */
#ifndef FFREEPLAY_CGX_H
#define FFREEPLAY_CGX_H
#include <graphics/rastport.h>
#include <utility/tagitem.h>

extern struct Library *CyberGfxBase;
ULONG BestCModeIDTagList(struct TagItem *tags);
BOOL IsCyberModeID(ULONG id);
ULONG GetCyberMapAttr(struct BitMap *bm, ULONG attr);
ULONG ReadPixelArray(APTR dst, UWORD dx, UWORD dy, UWORD mod, struct RastPort *rp,
                     UWORD sx, UWORD sy, UWORD w, UWORD h, UBYTE fmt);
ULONG WritePixelArray(APTR src, UWORD sx, UWORD sy, UWORD mod, struct RastPort *rp,
                      UWORD dx, UWORD dy, UWORD w, UWORD h, UBYTE fmt);
#pragma libcall CyberGfxBase IsCyberModeID 36 001
#pragma libcall CyberGfxBase BestCModeIDTagList 3c 801
#pragma libcall CyberGfxBase GetCyberMapAttr 60 0802
#pragma libcall CyberGfxBase ReadPixelArray 78 76543921080A
#pragma libcall CyberGfxBase WritePixelArray 7e 76543921080A

#define CYBRMATTR_DEPTH       0x80000007
#define CYBRMATTR_ISCYBERGFX  0x80000008
#define CYBRBIDTG_Depth         0x80050000
#define CYBRBIDTG_NominalWidth  0x80050001
#define CYBRBIDTG_NominalHeight 0x80050002
#define RECTFMT_RGB 0
#endif
