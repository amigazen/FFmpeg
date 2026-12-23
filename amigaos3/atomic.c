/*
 * atomic.c - the read-change-write part of include/stdatomic.h.
 */
#include <stdatomic.h>
#include <exec/types.h>
#include <proto/exec.h>

#define RMW(name, expr)                                 \
intptr_t name(volatile intptr_t *p, intptr_t v)         \
{                                                       \
    intptr_t old;                                       \
    Forbid();                                           \
    old = *p;                                           \
    *p = (expr);                                        \
    Permit();                                           \
    return old;                                         \
}

RMW(ff_atomic_exchange, v)
RMW(ff_atomic_add, old + v)
RMW(ff_atomic_or,  old | v)
RMW(ff_atomic_xor, old ^ v)
RMW(ff_atomic_and, old & v)

int ff_atomic_cas(volatile intptr_t *p, intptr_t *expected, intptr_t v)
{
    intptr_t old;
    int same;

    Forbid();
    old = *p;
    same = old == *expected;
    if (same)
        *p = v;
    else
        *expected = old;
    Permit();
    return same;
}
