/*
 * pthread.c - the POSIX threads calls FFmpeg makes, on exec.library and
 * dos.library alone.  Linked into each program and library that uses it.
 *
 * A thread is a dos process, because FFmpeg reads files from its threads.
 * A mutex is an exec semaphore.  A condition variable is a list of waiting
 * tasks, changed under Forbid() for a few instructions; each waiter has a
 * flag, so a signal bit left over from something else does no harm.
 */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __USE_NEW_TIMEVAL__
#include <exec/types.h>
#include <exec/semaphores.h>
#include <exec/tasks.h>
#include <dos/dosextens.h>
#include <dos/dostags.h>
#include <proto/exec.h>
#include <proto/dos.h>

#ifndef FF_THREAD_STACK
#define FF_THREAD_STACK 262144L
#endif

struct ff_thread {
    struct Message msg;             /* takes the block to the new process */
    void *(*start)(void *);
    void *arg;
    void *result;
    struct Task *joiner;
    volatile long done;
};

void ff_math_task(void);            /* math.c */

struct ff_waiter {
    struct ff_waiter *next;
    struct Task *task;
    volatile long woken;
};

/* A task's own wait bit: exec's semaphores use it too, always in a loop or
 * after clearing it, so it needs no AllocSignal() that could fail. */
static void wait_for(volatile long *flag)
{
    while (!*flag)
        Wait(SIGF_SINGLE);
    SetSignal(0L, SIGF_SINGLE);
}

static void thread_entry(void)
{
    struct Process *me = (struct Process *)FindTask(NULL);
    struct ff_thread *t;

    WaitPort(&me->pr_MsgPort);
    t = (struct ff_thread *)GetMsg(&me->pr_MsgPort);
    ff_math_task();
    t->result = t->start(t->arg);

    /* Not ended with Permit(): the joiner may unload this code, and must
     * not run before the process has left it. */
    Forbid();
    t->done = 1;
    if (t->joiner)
        Signal(t->joiner, SIGF_SINGLE);
}

int pthread_create(pthread_t *out, const pthread_attr_t *attr,
                   void *(*start)(void *), void *arg)
{
    struct Process *me = (struct Process *)FindTask(NULL), *p;
    struct ff_thread *t = calloc(1, sizeof(*t));
    struct TagItem tags[12];

    if (!t)
        return EAGAIN;
    /* The C streams take their handles at first use: do that here. */
    fputs("", stdout);
    fputs("", stderr);

    t->start = start;
    t->arg = arg;
    t->msg.mn_Length = sizeof(*t);
    tags[0].ti_Tag = NP_Entry;       tags[0].ti_Data = (ULONG)thread_entry;
    tags[1].ti_Tag = NP_Name;        tags[1].ti_Data = (ULONG)"FFmpeg thread";
    tags[2].ti_Tag = NP_StackSize;   tags[2].ti_Data = FF_THREAD_STACK;
    tags[3].ti_Tag = NP_Priority;    tags[3].ti_Data = me->pr_Task.tc_Node.ln_Pri;
    tags[4].ti_Tag = NP_Input;       tags[4].ti_Data = (ULONG)Input();
    tags[5].ti_Tag = NP_CloseInput;  tags[5].ti_Data = FALSE;
    tags[6].ti_Tag = NP_Output;      tags[6].ti_Data = (ULONG)Output();
    tags[7].ti_Tag = NP_CloseOutput; tags[7].ti_Data = FALSE;
    tags[8].ti_Tag = NP_CopyVars;    tags[8].ti_Data = FALSE;
    tags[9].ti_Tag = TAG_DONE;       tags[9].ti_Data = 0;
    p = CreateNewProc(tags);
    if (!p) {
        free(t);
        return EAGAIN;
    }
    *out = t;
    PutMsg(&p->pr_MsgPort, &t->msg);
    return 0;
}

int pthread_join(pthread_t t, void **result)
{
    Forbid();
    t->joiner = FindTask(NULL);
    Permit();
    wait_for(&t->done);
    if (result)
        *result = t->result;
    free(t);
    return 0;
}

static struct SignalSemaphore *sem_of(pthread_mutex_t *m)
{
    struct SignalSemaphore *s = (struct SignalSemaphore *)m->sem;

    if (!m->ready) {                /* a static initialiser */
        Forbid();
        if (!m->ready) {
            memset(s, 0, sizeof(*s));
            InitSemaphore(s);
            m->ready = 1;
        }
        Permit();
    }
    return s;
}

int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *attr)
{
    m->ready = 0;
    sem_of(m);
    return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *m)
{
    m->ready = 0;
    return 0;
}

int pthread_mutex_lock(pthread_mutex_t *m)
{
    ObtainSemaphore(sem_of(m));
    return 0;
}

int pthread_mutex_unlock(pthread_mutex_t *m)
{
    ReleaseSemaphore(sem_of(m));
    return 0;
}

int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *attr)
{
    c->first = c->last = NULL;
    return 0;
}

int pthread_cond_destroy(pthread_cond_t *c)
{
    return 0;
}

int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m)
{
    struct ff_waiter w;

    w.next = NULL;
    w.task = FindTask(NULL);
    w.woken = 0;
    Forbid();
    if (c->first)
        c->last->next = &w;
    else
        c->first = &w;
    c->last = &w;
    Permit();
    pthread_mutex_unlock(m);
    wait_for(&w.woken);
    pthread_mutex_lock(m);
    return 0;
}

/* Called under Forbid(): once woken is set, w may go at the next Permit(). */
static void wake_first(pthread_cond_t *c)
{
    struct ff_waiter *w = c->first;

    c->first = w->next;
    w->woken = 1;
    Signal(w->task, SIGF_SINGLE);
}

int pthread_cond_signal(pthread_cond_t *c)
{
    Forbid();
    if (c->first)
        wake_first(c);
    Permit();
    return 0;
}

int pthread_cond_broadcast(pthread_cond_t *c)
{
    Forbid();
    while (c->first)
        wake_first(c);
    Permit();
    return 0;
}

int pthread_once(pthread_once_t *once, void (*fn)(void))
{
    if (!once->done) {
        pthread_mutex_lock(&once->lock);
        if (!once->done) {
            fn();
            once->done = 1;
        }
        pthread_mutex_unlock(&once->lock);
    }
    return 0;
}
