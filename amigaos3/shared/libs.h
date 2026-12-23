/*
 * libs.h - the libraries a program or library uses.  ac-cc writes the
 * table ff_libs[] for each link, in the order in which to open them: a
 * library comes after those it needs itself.
 */
#ifndef FF_LIBS_H
#define FF_LIBS_H

#include <exec/types.h>
#include <exec/libraries.h>

struct ff_lib {
    const char *name;               /* NULL ends the table */
    long version;                   /* the FFmpeg major version: must match */
    struct Library **base;
};
extern struct ff_lib ff_libs[];

const char *ff_open_table(void);    /* the name of a missing one, or NULL */
void ff_close_table(void);

const char *ff_math_init(void);     /* ../math.c */
void ff_math_task(void);
void ff_math_exit(void);

/* Each library's two private slots, after exec's four. */
#define FF_LVO_ENTER 30             /* a program has opened the library */
#define FF_LVO_LEAVE 36             /* ... and is about to close it */

#endif
