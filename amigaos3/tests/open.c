/* open.c - open the named libraries in turn, call "enter" and "leave" in
 * each, close them and make exec unload them. */
#include <stdio.h>
#include <string.h>
#define __USE_NEW_TIMEVAL__
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/libraries.h>
#include <exec/execbase.h>
#include <proto/exec.h>

int main(int argc, char **argv)
{
    struct Library *b[16];
    struct Node *n;
    int i, bad = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    printf("free at start: %lu\n", AvailMem(MEMF_ANY));
    for (i = 1; i < argc && i < 16; i++) {
        printf("open %s\n", argv[i]);
        b[i] = OpenLibrary(argv[i], 0);
        if (!b[i]) {
            printf("  FAILED\n");
            bad = 20;
            continue;
        }
        printf("  %d.%d %s", b[i]->lib_Version, b[i]->lib_Revision,
               (char *)b[i]->lib_IdString);
        ((void (*)(void))((char *)b[i] - 30))();
        printf("  entered\n");
    }
    while (--i > 0)
        if (b[i]) {
            ((void (*)(void))((char *)b[i] - 36))();
            CloseLibrary(b[i]);
        }
    printf("closed\n");
    AllocMem(0x7FFFFFF0L, MEMF_ANY);
    Forbid();
    for (n = SysBase->LibList.lh_Head; n->ln_Succ; n = n->ln_Succ)
        if (!strncmp(n->ln_Name, "av", 2) || !strncmp(n->ln_Name, "sw", 2))
            printf("still loaded: %s, open %d, flags %x\n", n->ln_Name,
                   ((struct Library *)n)->lib_OpenCnt, ((struct Library *)n)->lib_Flags);
    Permit();
    printf("free after expunge: %lu\n", AvailMem(MEMF_ANY));
    return bad;
}
