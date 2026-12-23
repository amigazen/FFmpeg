/*
 * pthread.h - the part of POSIX threads that FFmpeg uses, on exec and dos.
 * See ../pthread.c.  There is no cancel, timed wait, key or attribute.
 */
#ifndef FF_AMIGA_PTHREAD_H
#define FF_AMIGA_PTHREAD_H

typedef struct ff_thread *pthread_t;
typedef int pthread_attr_t;                 /* pass NULL */
typedef int pthread_mutexattr_t;            /* pass NULL */
typedef int pthread_condattr_t;             /* pass NULL */

/* Holds a struct SignalSemaphore, set up when the mutex is first used. */
typedef struct {
    long ready;
    unsigned long sem[12];
} pthread_mutex_t;

typedef struct {
    struct ff_waiter *first, *last;
} pthread_cond_t;

typedef struct {
    volatile long done;
    pthread_mutex_t lock;
} pthread_once_t;

#define PTHREAD_MUTEX_INITIALIZER { 0 }
#define PTHREAD_COND_INITIALIZER  { 0 }
#define PTHREAD_ONCE_INIT         { 0 }

int pthread_create(pthread_t *t, const pthread_attr_t *attr,
                   void *(*start)(void *), void *arg);
int pthread_join(pthread_t t, void **result);

int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *attr);
int pthread_mutex_destroy(pthread_mutex_t *m);
int pthread_mutex_lock(pthread_mutex_t *m);
int pthread_mutex_unlock(pthread_mutex_t *m);

int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *attr);
int pthread_cond_destroy(pthread_cond_t *c);
int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m);
int pthread_cond_signal(pthread_cond_t *c);
int pthread_cond_broadcast(pthread_cond_t *c);

int pthread_once(pthread_once_t *once, void (*fn)(void));

#endif
