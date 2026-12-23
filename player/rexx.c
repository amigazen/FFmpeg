/*
 * rexx.c - the ARexx port, FFREEPLAY (FFREEPLAY.1, ... for a second player).
 *   OPEN file | PLAY | PAUSE | TOGGLE | STOP | SEEK seconds | SKIP seconds
 *   VOLUME 0-100 | FULLSCREEN | QUIT
 *   STATUS, POSITION, DURATION, FILE, INFO give their value in RESULT.
 */
#include "player.h"
#include <rexx/errors.h>
#include <rexx/storage.h>
#include <proto/exec.h>
#include <proto/rexxsyslib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct RxsLib *RexxSysBase;
static struct MsgPort *port;
static char port_name[16], line[600];

int rexx_open(void)
{
    int i;

    RexxSysBase = (struct RxsLib *)OpenLibrary((STRPTR)"rexxsyslib.library", 36);
    if (!RexxSysBase)
        return 0;
    port = CreateMsgPort();
    if (!port)
        return 0;
    strcpy(port_name, "FFREEPLAY");
    Forbid();
    for (i = 1; FindPort((STRPTR)port_name) && i < 100; i++)
        snprintf(port_name, sizeof(port_name), "FFREEPLAY.%d", i);
    port->mp_Node.ln_Name = port_name;
    AddPort(port);
    Permit();
    return 1;
}

static void answer(struct RexxMsg *m, int rc, const char *result)
{
    m->rm_Result1 = rc;
    m->rm_Result2 = 0;
    if (!rc && result && (m->rm_Action & RXFF_RESULT))
        m->rm_Result2 = (LONG)CreateArgstring((STRPTR)result, strlen(result));
    ReplyMsg(&m->rm_Node);
}

void rexx_close(void)
{
    struct RexxMsg *m;

    if (port) {
        Forbid();
        RemPort(port);
        while ((m = (struct RexxMsg *)GetMsg(port)) != NULL)
            answer(m, RC_FATAL, NULL);
        DeleteMsgPort(port);
        Permit();
    }
    port = NULL;
    if (RexxSysBase)
        CloseLibrary((struct Library *)RexxSysBase);
    RexxSysBase = NULL;
}

ULONG rexx_signal(void)
{
    return port ? 1UL << port->mp_SigBit : 0;
}

static int is(const char *word, int len, const char *name)
{
    int i;

    for (i = 0; i < len; i++)
        if ((word[i] & 0xDF) != name[i])
            return 0;
    return !name[len];
}

/* One command.  1: *e has something to do; -1: only answered; 0: none */
int rexx_event(struct Event *e, struct Status *s)
{
    struct RexxMsg *m = port ? (struct RexxMsg *)GetMsg(port) : NULL;
    char *arg, *end;
    const char *res = NULL;
    char num[24];
    int n, rc = 0, number;

    if (!m)
        return 0;
    memset(e, 0, sizeof(*e));
    snprintf(line, sizeof(line), "%s", (char *)ARG0(m));
    for (arg = line; *arg == ' '; arg++)
        ;
    n = strcspn(arg, " ");
    end = arg;
    arg += n + strspn(arg + n, " ");
    if (*arg == '"') {
        arg++;
        arg[strcspn(arg, "\"")] = 0;
    }
    number = *arg == '-' || (*arg >= '0' && *arg <= '9');
    e->arg = atol(arg);
#define IS(x) is(end, n, x)
    if (IS("OPEN") && *arg)               { e->what = EV_DROP; e->text = arg; }
    else if (IS("QUIT"))                    e->what = EV_QUIT;
    else if (IS("FULLSCREEN"))              e->what = EV_FULL;
    else if (IS("VOLUME") && number)        e->what = EV_VOLUME;
    else if (IS("STATUS"))
        res = !s->loaded ? "EMPTY" : s->playing ? "PLAYING" : "PAUSED";
    else if (IS("FILE"))                    res = s->file;
    else if (IS("INFO"))                    res = s->info;
    else if (IS("POSITION") || IS("DURATION")) {
        snprintf(num, sizeof(num), "%ld",
                 (long)((IS("POSITION") ? s->pos : s->dur) / 1000000));
        res = num;
    } else if (!s->loaded)                  rc = RC_WARN;
    else if (IS("PLAY"))   { if (!s->playing) e->what = EV_PLAY; }
    else if (IS("PAUSE"))  { if (s->playing) e->what = EV_PLAY; }
    else if (IS("TOGGLE"))                  e->what = EV_PLAY;
    else if (IS("STOP"))                    e->what = EV_STOP;
    else if (IS("SKIP") && number)          e->what = EV_SKIP;
    else if (IS("SEEK") && number) {
        e->what = EV_SKIP;
        e->arg -= (long)(s->pos / 1000000);
    } else
        rc = RC_ERROR;
    answer(m, rc, res);
    return e->what ? 1 : -1;
}
