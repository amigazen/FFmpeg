/*
 * libinit.c - the exec side of an FFmpeg .library.
 *
 * ac-cc links this into each library with a generated ROMTag, function
 * table and ff_libs[] (see ac-shared.py).  Code and data are shared by all
 * programs, as on AmigaOS 4.  The library has its own copy of ac.lib; the
 * parts that ac.lib's program start-up would define are here.
 */
#define __USE_NEW_TIMEVAL__
#include "libs.h"
#include <exec/resident.h>
#include <exec/memory.h>
#include <dos/dosextens.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

struct FFBase {
    struct Library lib;
    UWORD pad;
    BPTR seglist;
};

extern const char ff_libname[], ff_libid[];
extern const UWORD ff_version, ff_revision;

struct ExecBase *SysBase;
struct DosLibrary *DOSBase;
void *_WBenchMsg;
long __ac_exitsp;

static BPTR nil;                    /* the C streams between programs */
static jmp_buf expunge_jmp;
static int expunging;

/*
 * exit() ends here.  At expunge that is the way to run ac.lib's clean-up.
 * Otherwise FFmpeg has called abort(): a library cannot end the program,
 * so stop this task and leave the rest of the system running.
 */
void __ac_final(int rc)
{
    if (expunging)
        longjmp(expunge_jmp, 1);
    for (;;)
        Wait(0L);
}

void __ac_unwind(int rc)
{
    __ac_final(rc);
}

static void free_base(struct FFBase *base)
{
    FreeMem((char *)base - base->lib.lib_NegSize,
            base->lib.lib_NegSize + base->lib.lib_PosSize);
}

static void clean_up(void)
{
    if (!setjmp(expunge_jmp)) {
        expunging = 1;
        exit(0);
    }
    ff_close_table();
    ff_math_exit();
    if (nil)
        Close(nil);
    if (DOSBase)
        CloseLibrary((struct Library *)DOSBase);
}

struct FFBase *__asm ff_lib_init(register __d0 struct FFBase *base,
                                 register __a0 BPTR seglist,
                                 register __a6 struct ExecBase *sys)
{
    SysBase = sys;
    base->lib.lib_Node.ln_Type = NT_LIBRARY;
    base->lib.lib_Node.ln_Name = (char *)ff_libname;
    base->lib.lib_Flags = LIBF_SUMUSED | LIBF_CHANGED;
    base->lib.lib_Version = ff_version;
    base->lib.lib_Revision = ff_revision;
    base->lib.lib_IdString = (APTR)ff_libid;
    base->seglist = seglist;

    DOSBase = (struct DosLibrary *)OpenLibrary("dos.library", 37);
    if (DOSBase)
        nil = Open("NIL:", MODE_OLDFILE);
    if (!nil || ff_math_init() || ff_open_table()) {
        clean_up();
        free_base(base);
        return NULL;
    }
    signal(SIGINT, SIG_IGN);        /* Ctrl-C is for the program */
    return base;
}

struct FFBase *__asm ff_lib_open(register __a6 struct FFBase *base)
{
    base->lib.lib_OpenCnt++;
    base->lib.lib_Flags &= ~LIBF_DELEXP;
    return base;
}

BPTR __asm ff_lib_expunge(register __a6 struct FFBase *base)
{
    BPTR seglist = base->seglist;

    if (base->lib.lib_OpenCnt) {
        base->lib.lib_Flags |= LIBF_DELEXP;
        return 0;
    }
    Remove(&base->lib.lib_Node);
    clean_up();
    free_base(base);
    return seglist;
}

BPTR __asm ff_lib_close(register __a6 struct FFBase *base)
{
    if (--base->lib.lib_OpenCnt == 0 && (base->lib.lib_Flags & LIBF_DELEXP))
        return ff_lib_expunge(base);
    return 0;
}

long ff_lib_null(void)
{
    return 0;
}

/* The library's C streams write where the last program to start writes. */
static void set_streams(BPTR out, BPTR err)
{
    fputs("", stdout);              /* first use: mark them open */
    fputs("", stderr);
    fflush(stdout);
    fflush(stderr);
    stdout->_unit = out;
    stderr->_unit = err;
}

void ff_lib_enter(void)
{
    BPTR out = Output(), err = ((struct Process *)FindTask(NULL))->pr_CES;

    ff_math_task();
    if (!out)
        out = nil;
    set_streams(out, err ? err : out);
}

#ifdef LIB_avutil
/* As in libavutil/log.h, which needs a configured tree. */
#define AV_LOG_INFO 32
void av_log_default_callback(void *avcl, int level, const char *fmt, char *vl);
void av_log_set_callback(void (*fn)(void *, int, const char *, char *));
void av_log_set_level(int level);
void av_log_set_flags(int flags);
#endif

/* The program's own functions and streams are about to go away. */
void ff_lib_leave(void)
{
    set_streams(nil, nil);
#ifdef LIB_avutil
    av_log_set_callback(av_log_default_callback);
    av_log_set_level(AV_LOG_INFO);
    av_log_set_flags(0);
#endif
}
