/* threads.c - tests pthread.c, malloc.c and atomic.c on a real exec. */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N 4
#define LOOPS 5000
#define ITEMS 2000

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static pthread_mutex_t qlock;
static pthread_cond_t not_empty, not_full;
static int queue[4], head, count;
static long counter, once_runs, consumed, sum;
static atomic_int atom = ATOMIC_VAR_INIT(0);
static int bad;

static void run_once(void) { once_runs++; }

/* Locked and atomic counting, and malloc from every thread at once. */
static void *count_up(void *arg)
{
    char *keep[16];
    int i, j, id = (int)(long)arg;

    memset(keep, 0, sizeof(keep));
    pthread_once(&once, run_once);
    for (i = 0; i < LOOPS; i++) {
        volatile long v;
        pthread_mutex_lock(&lock);
        v = counter;
        for (j = 0; j < 5; j++)
            ;
        counter = v + 1;
        pthread_mutex_unlock(&lock);
        atomic_fetch_add(&atom, 1);
        j = i & 15;
        if (keep[j] && (keep[j][0] != id || keep[j][j * 40] != id))
            bad++;
        free(keep[j]);
        keep[j] = malloc(j * 40 + 1);
        keep[j][0] = keep[j][j * 40] = (char)id;
    }
    for (j = 0; j < 16; j++)
        free(keep[j]);
    return (void *)(long)(id * 10);
}

static void *producer(void *arg)
{
    int i;
    for (i = 1; i <= ITEMS; i++) {
        pthread_mutex_lock(&qlock);
        while (count == 4)
            pthread_cond_wait(&not_full, &qlock);
        queue[(head + count++) & 3] = i;
        pthread_cond_signal(&not_empty);
        pthread_mutex_unlock(&qlock);
    }
    return NULL;
}

static void *consumer(void *arg)
{
    pthread_mutex_lock(&qlock);
    for (;;) {
        while (!count && consumed < 2 * ITEMS)
            pthread_cond_wait(&not_empty, &qlock);
        if (consumed == 2 * ITEMS)
            break;
        sum += queue[head];
        head = (head + 1) & 3;
        count--;
        if (++consumed == 2 * ITEMS)
            pthread_cond_broadcast(&not_empty);
        pthread_cond_signal(&not_full);
    }
    pthread_mutex_unlock(&qlock);
    return NULL;
}

/* A thread joined by one that did not create it. */
static void *joiner(void *arg)
{
    void *r;
    pthread_join(*(pthread_t *)arg, &r);
    return r;
}

static void check(const char *what, long got, long want)
{
    printf("%s %s: %ld\n", got == want ? "ok  " : "FAIL", what, got);
    if (got != want)
        bad++;
}

int main(void)
{
    pthread_t t[N], j;
    void *r;
    long i, results = 0;

    for (i = 0; i < N; i++)
        if (pthread_create(&t[i], NULL, count_up, (void *)(i + 1)))
            return 20;
    for (i = 0; i < N; i++) {
        pthread_join(t[i], &r);
        results += (long)r;
    }
    check("results", results, 100);
    check("locked counter", counter, (long)N * LOOPS);
    check("atomic counter", atom, (long)N * LOOPS);
    check("once", once_runs, 1);
    check("heap errors", bad, 0);

    pthread_mutex_init(&qlock, NULL);
    pthread_cond_init(&not_empty, NULL);
    pthread_cond_init(&not_full, NULL);
    pthread_create(&t[0], NULL, producer, NULL);
    pthread_create(&t[1], NULL, producer, NULL);
    pthread_create(&t[2], NULL, consumer, NULL);
    pthread_create(&t[3], NULL, consumer, NULL);
    for (i = 0; i < N; i++)
        pthread_join(t[i], NULL);
    check("items", consumed, 2L * ITEMS);
    check("sum", sum, (long)ITEMS * (ITEMS + 1));

    pthread_create(&t[0], NULL, count_up, (void *)7L);
    pthread_create(&j, NULL, joiner, &t[0]);
    pthread_join(j, &r);
    check("joined by another", (long)r, 70);
    return bad ? 20 : 0;
}
