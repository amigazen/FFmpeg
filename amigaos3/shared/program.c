/*
 * program.c - called by start.s before and after the program.  ac.lib's
 * start-up has not run yet, or is finished: only SysBase is set.
 */
#define __USE_NEW_TIMEVAL__
#include "libs.h"
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>

static int entered;

static void tell(int offset)
{
    struct ff_lib *l;

    for (l = ff_libs; l->name; l++)
        ((void (*)(void))((char *)*l->base - offset))();
}

int ff_open_libs(void)
{
    const char *missing = ff_math_init();

    if (!missing)
        missing = ff_open_table();
    if (!missing) {
        tell(FF_LVO_ENTER);
        entered = 1;
        return 0;
    }
    DOSBase = (struct DosLibrary *)OpenLibrary("dos.library", 37);
    if (DOSBase) {
        BPTR out = Output();
        if (out) {
            Write(out, "Cannot open ", 12);
            Write(out, (APTR)missing, strlen(missing));
            Write(out, " of the right version\n", 22);
        }
        CloseLibrary((struct Library *)DOSBase);
    }
    ff_math_exit();
    return 20;
}

void ff_close_libs(void)
{
    if (!entered)
        return;
    entered = 0;
    tell(FF_LVO_LEAVE);
    ff_close_table();
    ff_math_exit();
}
