/*
 * libs.c - open and close the libraries in ff_libs[].
 */
#define __USE_NEW_TIMEVAL__
#include "libs.h"
#include <proto/exec.h>

void ff_close_table(void)
{
    struct ff_lib *l;
    int n = 0;

    while (ff_libs[n].name)
        n++;
    while (n-- > 0) {
        l = &ff_libs[n];
        if (*l->base)
            CloseLibrary(*l->base);
        *l->base = NULL;
    }
}

const char *ff_open_table(void)
{
    struct ff_lib *l;

    for (l = ff_libs; l->name; l++) {
        *l->base = OpenLibrary((STRPTR)l->name, l->version);
        if (!*l->base || (*l->base)->lib_Version != l->version) {
            ff_close_table();
            return l->name;
        }
    }
    return NULL;
}
