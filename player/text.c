/* text.c - every text of the interface; FFreeplay.cd is the same for FlexCat */
#include "player.h"
#include <libraries/locale.h>
#include <proto/exec.h>
#include <proto/locale.h>

struct Library *LocaleBase;
static struct Catalog *catalog;
static const char *built_in[T_COUNT] = {
    "Project", "Open...", "Information...", "About...", "Quit",
    "Playback", "Play", "Pause", "Stop", "Back 10 seconds",
    "Forward 10 seconds", "View", "Full screen", "Original size",
    "OK", "No file", "Cannot play %s:\n%s",
    "Cannot open a window or screen"
};

void text_open(void)
{
    LocaleBase = OpenLibrary((STRPTR)"locale.library", 38);
    if (LocaleBase)
        catalog = OpenCatalogA(NULL, (STRPTR)NAME ".catalog", NULL);
}

void text_close(void)
{
    if (LocaleBase) {
        CloseCatalog(catalog);
        CloseLibrary(LocaleBase);
    }
    LocaleBase = NULL;
    catalog = NULL;
}

const char *text(int id)
{
    return catalog ? (const char *)GetCatalogStr(catalog, id + 1,
                                                 (STRPTR)built_in[id])
                   : built_in[id];
}
