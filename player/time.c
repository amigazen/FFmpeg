/* time.c - microseconds from the E clock, for every task */
#include "player.h"
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include <string.h>

struct Library *TimerBase;
static struct TimeRequest req;

int time_open(void)
{
    memset(&req, 0, sizeof(req));
    if (OpenDevice((STRPTR)TIMERNAME, UNIT_ECLOCK, &req.tr_node, 0))
        return 0;
    TimerBase = (struct Library *)req.tr_node.io_Device;
    return 1;
}

void time_close(void)
{
    if (TimerBase)
        CloseDevice(&req.tr_node);
    TimerBase = NULL;
}

int64_t now(void)
{
    struct EClockVal v;
    ULONG f = ReadEClock(&v);
    uint64_t t = (uint64_t)v.ev_hi << 32 | v.ev_lo;

    /* whole seconds first: the product would overflow after 7 months */
    return (int64_t)(t / f * 1000000 + t % f * 1000000 / f);
}
