/*
 * malloc.c - ac.lib's malloc with a lock, for FFmpeg's threads and for
 * libraries that several programs call.  Linked before ac.lib, so its own
 * malloc is not used.
 */
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define __USE_NEW_TIMEVAL__
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/semaphores.h>
#include <proto/exec.h>

extern void (*__ac_mem_exit)(void);     /* ac.lib: exit() calls it last */

static APTR pool;
static struct SignalSemaphore lock;
static int ready;

static void mem_exit(void)
{
    if (pool)
        DeletePool(pool);
    pool = NULL;
}

static void obtain(void)
{
    if (!ready) {
        Forbid();
        if (!ready) {
            InitSemaphore(&lock);
            __ac_mem_exit = mem_exit;
            ready = 1;
        }
        Permit();
    }
    ObtainSemaphore(&lock);
}

/* A block has its size in front of it. */
void *malloc(size_t n)
{
    unsigned long *p = NULL;

    if (n == 0)
        n = 1;
    if (n <= 0x7FFFFFF0UL) {
        obtain();
        if (!pool)
            pool = CreatePool(MEMF_ANY, 16384L, 4096L);
        if (pool)
            p = AllocPooled(pool, n + 4);
        ReleaseSemaphore(&lock);
    }
    if (!p) {
        errno = ENOMEM;
        return NULL;
    }
    *p = n;
    return p + 1;
}

void free(void *v)
{
    unsigned long *p = v;

    if (!v)
        return;
    p--;
    obtain();
    FreePooled(pool, p, *p + 4);
    ReleaseSemaphore(&lock);
}

void *calloc(size_t n, size_t size)
{
    unsigned long total = (unsigned long)n * size;
    void *p;

    if (size && total / size != n) {
        errno = ENOMEM;
        return NULL;
    }
    p = malloc(total);
    if (p)
        memset(p, 0, total);
    return p;
}

void *realloc(void *v, size_t n)
{
    unsigned long old;
    void *p;

    if (!v)
        return malloc(n);
    if (n == 0) {
        free(v);
        return NULL;
    }
    old = ((unsigned long *)v)[-1];
    if (n <= old && n + 64 > old)
        return v;
    p = malloc(n);
    if (p) {
        memcpy(p, v, old < n ? old : n);
        free(v);
    }
    return p;
}
