/* rtgscreen.c - a true colour public screen, made the default, until Ctrl-C:
 * for testing FFreeplay's window where Workbench is not on the graphics card */
#include <stdio.h>
#include <exec/libraries.h>
#include <dos/dos.h>
#include <graphics/modeid.h>
#include <intuition/screens.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include "../cgx.h"

struct Library *CyberGfxBase;
struct IntuitionBase *IntuitionBase;

int main(int argc, char **argv)
{
    static UWORD pens[] = { 0xFFFF };
    struct TagItem t[10];
    struct Screen *s;
    ULONG id;

    IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 39);
    CyberGfxBase = OpenLibrary("cybergraphics.library", 40);
    if (!CyberGfxBase)
        return 10;
    t[0].ti_Tag = CYBRBIDTG_Depth; t[0].ti_Data = 16;
    t[1].ti_Tag = CYBRBIDTG_NominalWidth; t[1].ti_Data = 800;
    t[2].ti_Tag = CYBRBIDTG_NominalHeight; t[2].ti_Data = 600;
    t[3].ti_Tag = TAG_DONE;
    id = BestCModeIDTagList(t);
    printf("mode %08lx\n", id);
    if (id == INVALID_ID)
        return 10;
    t[0].ti_Tag = SA_DisplayID; t[0].ti_Data = id;
    t[1].ti_Tag = SA_Depth; t[1].ti_Data = 16;
    t[2].ti_Tag = SA_Width; t[2].ti_Data = 800;
    t[3].ti_Tag = SA_Height; t[3].ti_Data = 600;
    t[4].ti_Tag = SA_PubName; t[4].ti_Data = (ULONG)"RTG";
    t[5].ti_Tag = SA_Pens; t[5].ti_Data = (ULONG)pens;
    t[6].ti_Tag = SA_Title; t[6].ti_Data = (ULONG)"RTG test screen";
    t[7].ti_Tag = SA_SharePens; t[7].ti_Data = TRUE;
    t[8].ti_Tag = TAG_DONE;
    s = OpenScreenTagList(NULL, t);
    if (!s)
        return 10;
    PubScreenStatus(s, 0);
    SetDefaultPubScreen("RTG");
    printf("screen %d x %d\n", s->Width, s->Height);
    fflush(stdout);
    Wait(SIGBREAKF_CTRL_C);
    SetDefaultPubScreen(NULL);
    while (!CloseScreen(s))
        Wait(SIGBREAKF_CTRL_C);
    return 0;
}
