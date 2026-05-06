/**
 * hala_parallel.c -- HaLa C core: parallel computing module
 *
 * Pure C11, no external dependencies except pthreads (POSIX) or
 * Windows threads API.
 *
 * Copyright (c) HaLa Project
 */

#include "../include/hala_memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <time.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/*  SECTION 0 -- Platform abstraction layer                           */
/* ================================================================== */

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <process.h>

typedef HANDLE              hala_thread_t;
typedef CRITICAL_SECTION    hala_mutex_t;
typedef CONDITION_VARIABLE  hala_cond_t;

static inline int hala_thread_create(hala_thread_t *t,
                                     unsigned (__stdcall *fn)(void*),
                                     void *arg)
{
    *t = (HANDLE)_beginthreadex(NULL, 0, fn, arg, 0, NULL);
    return (*t == 0) ? -1 : 0;
}
static inline int hala_thread_join(hala_thread_t t)
{
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
    return 0;
}
static inline void hala_mutex_init(hala_mutex_t *m)   { InitializeCriticalSection(m); }
static inline void hala_mutex_destroy(hala_mutex_t *m){ DeleteCriticalSection(m); }
static inline void hala_mutex_lock(hala_mutex_t *m)   { EnterCriticalSection(m); }
static inline void hala_mutex_unlock(hala_mutex_t *m) { LeaveCriticalSection(m); }
static inline void hala_cond_init(hala_cond_t *c)     { InitializeConditionVariable(c); }
static inline void hala_cond_destroy(hala_cond_t *c)  { (void)c; }
static inline void hala_cond_wait(hala_cond_t *c, hala_mutex_t *m)
{
    SleepConditionVariableCS(c, m, INFINITE);
}
static inline int hala_cond_timedwait(hala_cond_t *c, hala_mutex_t *m, int ms)
{
    return SleepConditionVariableCS(c, m, (DWORD)ms) ? 0 : -1;
}
static inline void hala_cond_signal(hala_cond_t *c)    { WakeConditionVariable(c); }
static inline void hala_cond_broadcast(hala_cond_t *c) { WakeAllConditionVariable(c); }
static inline int  hala_get_num_cpus(void)
{
    SYSTEM_INFO si; GetSystemInfo(&si);
    return (int)si.dwNumberOfProcessors;
}
static inline void hala_yield(void) { SwitchToThread(); }

#define HALA_THREAD_FUNC(name) unsigned __stdcall name(void *arg)
#define HALA_THREAD_RETURN     return 0

#else /* POSIX */
#include <pthread.h>
#include <unistd.h>
#include <sched.h>

typedef pthread_t           hala_thread_t;
typedef pthread_mutex_t     hala_mutex_t;
typedef pthread_cond_t      hala_cond_t;

static inline int hala_thread_create(hala_thread_t *t,
                                     void *(*fn)(void*), void *arg)
{
    return pthread_create(t, NULL, fn, arg);
}
static inline int hala_thread_join(hala_thread_t t)
{
    return pthread_join(t, NULL);
}
static inline void hala_mutex_init(hala_mutex_t *m)   { pthread_mutex_init(m, NULL); }
static inline void hala_mutex_destroy(hala_mutex_t *m){ pthread_mutex_destroy(m); }
static inline void hala_mutex_lock(hala_mutex_t *m)   { pthread_mutex_lock(m); }
static inline void hala_mutex_unlock(hala_mutex_t *m) { pthread_mutex_unlock(m); }
static inline void hala_cond_init(hala_cond_t *c)     { pthread_cond_init(c, NULL); }
static inline void hala_cond_destroy(hala_cond_t *c)  { pthread_cond_destroy(c); }
static inline void hala_cond_wait(hala_cond_t *c, hala_mutex_t *m)
{
    pthread_cond_wait(c, m);
}
static inline int hala_cond_timedwait(hala_cond_t *c, hala_mutex_t *m, int ms)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec  += ms / 1000;
    ts.tv_nsec += (ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
    return pthread_cond_timedwait(c, m, &ts);
}
static inline void hala_cond_signal(hala_cond_t *c)    { pthread_cond_signal(c); }
static inline void hala_cond_broadcast(hala_cond_t *c) { pthread_cond_broadcast(c); }
static inline int  hala_get_num_cpus(void)
{
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return (n > 0) ? (int)n : 4;
}
static inline void hala_yield(void) { sched_yield(); }

#define HALA_THREAD_FUNC(name) void *name(void *arg)
#define HALA_THREAD_RETURN     return NULL

#endif /* _WIN32 */

/* ================================================================== */
/*  SECTION 1 -- Thread pool with task queue                          */
/* ================================================================== */

#define HALA_POOL_MAX_TASKS   65536
#define HALA_POOL_MAX_WORKERS 256

typedef void (*hala_task_func_t)(void *arg, void *result);

typedef struct {
    hala_task_func_t func;
    void            *arg;
    void            *result;
    int              done;
    int              task_id;
} hala_task_t;

typedef struct {
    hala_task_t  tasks[HALA_POOL_MAX_TASKS];
    int          head, tail, count;
    hala_mutex_t lock;
    hala_cond_t  not_empty;
    hala_cond_t  not_full;
} hala_task_queue_t;

static void hala_task_queue_init(hala_task_queue_t *q)
{
    q->head = q->tail = q->count = 0;
    hala_mutex_init(&q->lock);
    hala_cond_init(&q->not_empty);
    hala_cond_init(&q->not_full);
}

static void hala_task_queue_destroy(hala_task_queue_t *q)
{
    hala_mutex_destroy(&q->lock);
    hala_cond_destroy(&q->not_empty);
    hala_cond_destroy(&q->not_full);
}

static int hala_task_queue_push(hala_task_queue_t *q, hala_task_t task)
{
    hala_mutex_lock(&q->lock);
    while (q->count >= HALA_POOL_MAX_TASKS)
        hala_cond_wait(&q->not_full, &q->lock);
    q->tasks[q->tail] = task;
    q->tail = (q->tail + 1) % HALA_POOL_MAX_TASKS;
    q->count++;
    hala_cond_signal(&q->not_empty);
    hala_mutex_unlock(&q->lock);
    return 0;
}

static int hala_task_queue_pop(hala_task_queue_t *q, hala_task_t *out, int wait)
{
    hala_mutex_lock(&q->lock);
    while (q->count == 0) {
        if (!wait) { hala_mutex_unlock(&q->lock); return -1; }
        hala_cond_timedwait(&q->not_empty, &q->lock, 100);
        if (q->count == 0 && !wait) { hala_mutex_unlock(&q->lock); return -1; }
    }
    *out = q->tasks[q->head];
    q->head = (q->head + 1) % HALA_POOL_MAX_TASKS;
    q->count--;
    hala_cond_signal(&q->not_full);
    hala_mutex_unlock(&q->lock);
    return 0;
}

typedef struct hala_thread_pool {
    hala_thread_t       workers[HALA_POOL_MAX_WORKERS];
    int                 n_workers;
    hala_task_queue_t   queue;
    atomic_int          running;
    atomic_int          active_tasks;
    hala_mutex_t        wait_lock;
    hala_cond_t         wait_cond;
} hala_thread_pool_t;

static HALA_THREAD_FUNC(hala_pool_worker)
{
    hala_thread_pool_t *pool = (hala_thread_pool_t *)arg;
    hala_task_t task;
    while (atomic_load(&pool->running)) {
        if (hala_task_queue_pop(&pool->queue, &task, 0) == 0) {
            atomic_fetch_add(&pool->active_tasks, 1);
            task.func(task.arg, task.result);
            task.done = 1;
            atomic_fetch_sub(&pool->active_tasks, 1);
            hala_mutex_lock(&pool->wait_lock);
            hala_cond_broadcast(&pool->wait_cond);
            hala_mutex_unlock(&pool->wait_lock);
        } else {
            hala_mutex_lock(&pool->queue.lock);
            if (pool->queue.count == 0 && atomic_load(&pool->running))
                hala_cond_timedwait(&pool->queue.not_empty, &pool->queue.lock, 50);
            hala_mutex_unlock(&pool->queue.lock);
        }
    }
    HALA_THREAD_RETURN;
}

hala_thread_pool_t *hala_thread_pool_create(int n_workers)
{
    if (n_workers <= 0) n_workers = hala_get_num_cpus();
    if (n_workers > HALA_POOL_MAX_WORKERS) n_workers = HALA_POOL_MAX_WORKERS;
    hala_thread_pool_t *pool = (hala_thread_pool_t *)calloc(1, sizeof(*pool));
    if (!pool) return NULL;
    pool->n_workers = n_workers;
    atomic_store(&pool->running, 1);
    atomic_store(&pool->active_tasks, 0);
    hala_task_queue_init(&pool->queue);
    hala_mutex_init(&pool->wait_lock);
    hala_cond_init(&pool->wait_cond);
    for (int i = 0; i < n_workers; i++)
        hala_thread_create(&pool->workers[i], hala_pool_worker, pool);
    return pool;
}

int hala_thread_pool_submit(hala_thread_pool_t *pool,
                            hala_task_func_t func, void *arg, void *result)
{
    hala_task_t task = { .func = func, .arg = arg, .result = result, .done = 0, .task_id = 0 };
    return hala_task_queue_push(&pool->queue, task);
}

void hala_thread_pool_wait(hala_thread_pool_t *pool)
{
    while (1) {
        hala_mutex_lock(&pool->queue.lock);
        int pending = pool->queue.count;
        hala_mutex_unlock(&pool->queue.lock);
        int active = atomic_load(&pool->active_tasks);
        if (pending == 0 && active == 0) break;
        hala_mutex_lock(&pool->wait_lock);
        hala_cond_timedwait(&pool->wait_cond, &pool->wait_lock, 10);
        hala_mutex_unlock(&pool->wait_lock);
    }
}

void hala_thread_pool_destroy(hala_thread_pool_t *pool)
{
    if (!pool) return;
    atomic_store(&pool->running, 0);
    hala_mutex_lock(&pool->queue.lock);
    hala_cond_broadcast(&pool->queue.not_empty);
    hala_mutex_unlock(&pool->queue.lock);
    for (int i = 0; i < pool->n_workers; i++)
        hala_thread_join(pool->workers[i]);
    hala_task_queue_destroy(&pool->queue);
    hala_mutex_destroy(&pool->wait_lock);
    hala_cond_destroy(&pool->wait_cond);
    free(pool);
}

/* ================================================================== */
/*  SECTION 2 -- Work-stealing deque                                  */
/* ================================================================== */

#define HALA_DEQUE_CAPACITY 4096

typedef struct {
    hala_task_t  buffer[HALA_DEQUE_CAPACITY];
    atomic_long  top;
    atomic_long  bottom;
} hala_ws_deque_t;

static void hala_ws_deque_init(hala_ws_deque_t *d)
{
    atomic_store(&d->top, 0);
    atomic_store(&d->bottom, 0);
}

static void hala_ws_deque_push(hala_ws_deque_t *d, hala_task_t task)
{
    long b = atomic_load(&d->bottom);
    d->buffer[b % HALA_DEQUE_CAPACITY] = task;
    atomic_thread_fence(memory_order_release);
    atomic_store(&d->bottom, b + 1);
}

static int hala_ws_deque_pop(hala_ws_deque_t *d, hala_task_t *out)
{
    long b = atomic_load(&d->bottom) - 1;
    atomic_store(&d->bottom, b);
    atomic_thread_fence(memory_order_seq_cst);
    long t = atomic_load(&d->top);
    if (t <= b) {
        *out = d->buffer[b % HALA_DEQUE_CAPACITY];
        if (t == b) {
            if (!atomic_compare_exchange_strong(&d->top, &t, t + 1))
                { atomic_store(&d->bottom, t + 1); return -1; }
            atomic_store(&d->bottom, t + 1);
        }
        return 0;
    }
    atomic_store(&d->bottom, t);
    return -1;
}

static int hala_ws_deque_steal(hala_ws_deque_t *d, hala_task_t *out)
{
    long t = atomic_load(&d->top);
    atomic_thread_fence(memory_order_seq_cst);
    long b = atomic_load(&d->bottom);
    if (t < b) {
        *out = d->buffer[t % HALA_DEQUE_CAPACITY];
        if (!atomic_compare_exchange_strong(&d->top, &t, t + 1))
            return -1;
        return 0;
    }
    return -1;
}

/* ================================================================== */
/*  SECTION 3 -- Parallel primitives                                  */
/* ================================================================== */

/* --- parallel_for --- */

typedef struct {
    void (*body)(int idx, void *ctx);
    void  *ctx;
    int    start;
    int    end;
} hala_pfor_chunk_t;

static void hala_pfor_worker(void *arg, void *result)
{
    (void)result;
    hala_pfor_chunk_t *c = (hala_pfor_chunk_t *)arg;
    for (int i = c->start; i < c->end; i++)
        c->body(i, c->ctx);
}

void hala_parallel_for(hala_thread_pool_t *pool, int start, int end,
                       void (*body)(int idx, void *ctx), void *ctx)
{
    if (end <= start) return;
    int n = pool->n_workers;
    int total = end - start;
    int chunk = (total + n - 1) / n;
    if (chunk < 1) chunk = 1;
    int n_chunks = (total + chunk - 1) / chunk;

    hala_pfor_chunk_t *chunks = (hala_pfor_chunk_t *)malloc(
        sizeof(hala_pfor_chunk_t) * (size_t)n_chunks);

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].body  = body;
        chunks[i].ctx   = ctx;
        chunks[i].start = start + i * chunk;
        chunks[i].end   = chunks[i].start + chunk;
        if (chunks[i].end > end) chunks[i].end = end;
        hala_thread_pool_submit(pool, hala_pfor_worker, &chunks[i], NULL);
    }
    hala_thread_pool_wait(pool);
    free(chunks);
}

/* --- parallel_reduce --- */

typedef struct {
    void   (*body)(int idx, void *ctx, void *partial);
    void   (*combine)(void *a, const void *b);
    void    *ctx;
    void    *partial;
    int      start, end;
    size_t   result_size;
} hala_preduce_chunk_t;

static void hala_preduce_worker(void *arg, void *result)
{
    (void)result;
    hala_preduce_chunk_t *c = (hala_preduce_chunk_t *)arg;
    for (int i = c->start; i < c->end; i++)
        c->body(i, c->ctx, c->partial);
}

void hala_parallel_reduce(hala_thread_pool_t *pool, int start, int end,
                          void (*body)(int idx, void *ctx, void *partial),
                          void (*combine)(void *a, const void *b),
                          void *ctx, void *result, size_t result_size)
{
    if (end <= start) return;
    int n = pool->n_workers;
    int total = end - start;
    int chunk = (total + n - 1) / n;
    int n_chunks = (total + chunk - 1) / chunk;

    hala_preduce_chunk_t *chunks = (hala_preduce_chunk_t *)malloc(
        sizeof(hala_preduce_chunk_t) * (size_t)n_chunks);
    char *partials = (char *)calloc((size_t)n_chunks, result_size);

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].body        = body;
        chunks[i].combine     = combine;
        chunks[i].ctx         = ctx;
        chunks[i].partial     = partials + (size_t)i * result_size;
        chunks[i].start       = start + i * chunk;
        chunks[i].end         = chunks[i].start + chunk;
        chunks[i].result_size = result_size;
        if (chunks[i].end > end) chunks[i].end = end;
        hala_thread_pool_submit(pool, hala_preduce_worker, &chunks[i], NULL);
    }
    hala_thread_pool_wait(pool);

    memcpy(result, partials, result_size);
    for (int i = 1; i < n_chunks; i++)
        combine(result, partials + (size_t)i * result_size);

    free(partials);
    free(chunks);
}

/* --- parallel_map --- */

typedef struct {
    void  (*map_fn)(const void *in, void *out, void *ctx);
    const char *input;
    char       *output;
    void       *ctx;
    size_t      elem_in, elem_out;
    int         start, end;
} hala_pmap_chunk_t;

static void hala_pmap_worker(void *arg, void *result)
{
    (void)result;
    hala_pmap_chunk_t *c = (hala_pmap_chunk_t *)arg;
    for (int i = c->start; i < c->end; i++)
        c->map_fn(c->input + (size_t)i * c->elem_in,
                   c->output + (size_t)i * c->elem_out, c->ctx);
}

void hala_parallel_map(hala_thread_pool_t *pool,
                       const void *input, void *output, int count,
                       size_t elem_in, size_t elem_out,
                       void (*map_fn)(const void *in, void *out, void *ctx),
                       void *ctx)
{
    if (count <= 0) return;
    int n = pool->n_workers;
    int chunk = (count + n - 1) / n;
    int n_chunks = (count + chunk - 1) / chunk;

    hala_pmap_chunk_t *chunks = (hala_pmap_chunk_t *)malloc(
        sizeof(hala_pmap_chunk_t) * (size_t)n_chunks);

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].map_fn  = map_fn;
        chunks[i].input   = (const char *)input;
        chunks[i].output  = (char *)output;
        chunks[i].ctx     = ctx;
        chunks[i].elem_in = elem_in;
        chunks[i].elem_out= elem_out;
        chunks[i].start   = i * chunk;
        chunks[i].end     = chunks[i].start + chunk;
        if (chunks[i].end > count) chunks[i].end = count;
        hala_thread_pool_submit(pool, hala_pmap_worker, &chunks[i], NULL);
    }
    hala_thread_pool_wait(pool);
    free(chunks);
}

/* --- parallel_scan (prefix sum) --- */

typedef struct {
    const double *input;
    double       *output;
    double        local_sum;
    int           start, end;
} hala_pscan_chunk_t;

static void hala_pscan_local(void *arg, void *result)
{
    (void)result;
    hala_pscan_chunk_t *c = (hala_pscan_chunk_t *)arg;
    double sum = 0.0;
    for (int i = c->start; i < c->end; i++) {
        sum += c->input[i];
        c->output[i] = sum;
    }
    c->local_sum = sum;
}

void hala_parallel_scan(hala_thread_pool_t *pool,
                        const double *input, double *output, int count)
{
    if (count <= 0) return;
    int n = pool->n_workers;
    int chunk = (count + n - 1) / n;
    int n_chunks = (count + chunk - 1) / chunk;

    hala_pscan_chunk_t *chunks = (hala_pscan_chunk_t *)malloc(
        sizeof(hala_pscan_chunk_t) * (size_t)n_chunks);

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].input  = input;
        chunks[i].output = output;
        chunks[i].start  = i * chunk;
        chunks[i].end    = chunks[i].start + chunk;
        if (chunks[i].end > count) chunks[i].end = count;
        hala_thread_pool_submit(pool, hala_pscan_local, &chunks[i], NULL);
    }
    hala_thread_pool_wait(pool);

    /* fixup: add prefix sums from previous chunks */
    for (int i = 1; i < n_chunks; i++) {
        double prefix = 0.0;
        for (int j = 0; j < i; j++)
            prefix += chunks[j].local_sum;
        for (int k = chunks[i].start; k < chunks[i].end; k++)
            output[k] += prefix;
    }
    free(chunks);
}

/* ================================================================== */
/*  SECTION 4 -- Parallel sort (merge sort)                           */
/* ================================================================== */

typedef int (*hala_cmp_func_t)(const void *a, const void *b);

typedef struct {
    char           *data;
    char           *temp;
    size_t          elem_size;
    hala_cmp_func_t cmp;
    int             start, end;
} hala_psort_chunk_t;

static void hala_merge(char *data, char *temp, size_t es,
                       int lo, int mid, int hi, hala_cmp_func_t cmp)
{
    memcpy(temp + (size_t)lo * es, data + (size_t)lo * es,
           (size_t)(hi - lo) * es);
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (cmp(temp + (size_t)i * es, temp + (size_t)j * es) <= 0)
            { memcpy(data + (size_t)k * es, temp + (size_t)i * es, es); i++; }
        else
            { memcpy(data + (size_t)k * es, temp + (size_t)j * es, es); j++; }
        k++;
    }
    while (i < mid) { memcpy(data + (size_t)k * es, temp + (size_t)i * es, es); i++; k++; }
    while (j < hi)  { memcpy(data + (size_t)k * es, temp + (size_t)j * es, es); j++; k++; }
}

static void hala_seq_mergesort(char *data, char *temp, size_t es,
                               int lo, int hi, hala_cmp_func_t cmp)
{
    if (hi - lo <= 1) return;
    int mid = lo + (hi - lo) / 2;
    hala_seq_mergesort(data, temp, es, lo, mid, cmp);
    hala_seq_mergesort(data, temp, es, mid, hi, cmp);
    hala_merge(data, temp, es, lo, mid, hi, cmp);
}

static void hala_psort_worker(void *arg, void *result)
{
    (void)result;
    hala_psort_chunk_t *c = (hala_psort_chunk_t *)arg;
    hala_seq_mergesort(c->data, c->temp, c->elem_size,
                       c->start, c->end, c->cmp);
}

void hala_parallel_sort(hala_thread_pool_t *pool,
                        void *data, int count, size_t elem_size,
                        hala_cmp_func_t cmp)
{
    if (count <= 1) return;
    char *temp = (char *)malloc((size_t)count * elem_size);
    int n = pool->n_workers;
    int chunk = (count + n - 1) / n;
    int n_chunks = (count + chunk - 1) / chunk;

    hala_psort_chunk_t *chunks = (hala_psort_chunk_t *)malloc(
        sizeof(hala_psort_chunk_t) * (size_t)n_chunks);

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].data      = (char *)data;
        chunks[i].temp      = temp;
        chunks[i].elem_size = elem_size;
        chunks[i].cmp       = cmp;
        chunks[i].start     = i * chunk;
        chunks[i].end       = chunks[i].start + chunk;
        if (chunks[i].end > count) chunks[i].end = count;
        hala_thread_pool_submit(pool, hala_psort_worker, &chunks[i], NULL);
    }
    hala_thread_pool_wait(pool);

    /* merge sorted chunks */
    for (int size = chunk; size < count; size *= 2) {
        for (int lo = 0; lo < count; lo += 2 * size) {
            int mid = lo + size;
            int hi  = lo + 2 * size;
            if (mid > count) mid = count;
            if (hi  > count) hi  = count;
            if (mid < hi)
                hala_merge((char *)data, temp, elem_size, lo, mid, hi, cmp);
        }
    }
    free(temp);
    free(chunks);
}

/* ================================================================== */
/*  SECTION 5 -- Synchronization primitives                           */
/* ================================================================== */

/* --- Barrier --- */

typedef struct {
    hala_mutex_t lock;
    hala_cond_t  cond;
    int          count;
    int          threshold;
    int          generation;
} hala_barrier_t;

void hala_barrier_init(hala_barrier_t *b, int n)
{
    hala_mutex_init(&b->lock);
    hala_cond_init(&b->cond);
    b->count = 0;
    b->threshold = n;
    b->generation = 0;
}

void hala_barrier_destroy(hala_barrier_t *b)
{
    hala_mutex_destroy(&b->lock);
    hala_cond_destroy(&b->cond);
}

void hala_barrier_wait(hala_barrier_t *b)
{
    hala_mutex_lock(&b->lock);
    int gen = b->generation;
    b->count++;
    if (b->count >= b->threshold) {
        b->count = 0;
        b->generation++;
        hala_cond_broadcast(&b->cond);
    } else {
        while (gen == b->generation)
            hala_cond_wait(&b->cond, &b->lock);
    }
    hala_mutex_unlock(&b->lock);
}

/* --- Spin lock --- */

typedef struct {
    atomic_flag flag;
} hala_spinlock_t;

void hala_spinlock_init(hala_spinlock_t *s)   { atomic_flag_clear(&s->flag); }
void hala_spinlock_lock(hala_spinlock_t *s)
{
    while (atomic_flag_test_and_set_explicit(&s->flag, memory_order_acquire))
        hala_yield();
}
void hala_spinlock_unlock(hala_spinlock_t *s)
{
    atomic_flag_clear_explicit(&s->flag, memory_order_release);
}

/* --- Read-write lock --- */

typedef struct {
    hala_mutex_t lock;
    hala_cond_t  read_cond;
    hala_cond_t  write_cond;
    int          readers, writers, write_waiters;
} hala_rwlock_t;

void hala_rwlock_init(hala_rwlock_t *rw)
{
    hala_mutex_init(&rw->lock);
    hala_cond_init(&rw->read_cond);
    hala_cond_init(&rw->write_cond);
    rw->readers = rw->writers = rw->write_waiters = 0;
}

void hala_rwlock_destroy(hala_rwlock_t *rw)
{
    hala_mutex_destroy(&rw->lock);
    hala_cond_destroy(&rw->read_cond);
    hala_cond_destroy(&rw->write_cond);
}

void hala_rwlock_read_lock(hala_rwlock_t *rw)
{
    hala_mutex_lock(&rw->lock);
    while (rw->writers > 0 || rw->write_waiters > 0)
        hala_cond_wait(&rw->read_cond, &rw->lock);
    rw->readers++;
    hala_mutex_unlock(&rw->lock);
}

void hala_rwlock_read_unlock(hala_rwlock_t *rw)
{
    hala_mutex_lock(&rw->lock);
    rw->readers--;
    if (rw->readers == 0) hala_cond_signal(&rw->write_cond);
    hala_mutex_unlock(&rw->lock);
}

void hala_rwlock_write_lock(hala_rwlock_t *rw)
{
    hala_mutex_lock(&rw->lock);
    rw->write_waiters++;
    while (rw->readers > 0 || rw->writers > 0)
        hala_cond_wait(&rw->write_cond, &rw->lock);
    rw->write_waiters--;
    rw->writers++;
    hala_mutex_unlock(&rw->lock);
}

void hala_rwlock_write_unlock(hala_rwlock_t *rw)
{
    hala_mutex_lock(&rw->lock);
    rw->writers--;
    hala_cond_broadcast(&rw->read_cond);
    hala_cond_signal(&rw->write_cond);
    hala_mutex_unlock(&rw->lock);
}

/* ================================================================== */
/*  SECTION 6 -- Parallel matrix multiply (tiled)                     */
/* ================================================================== */

typedef struct {
    const double *A;
    const double *B;
    double       *C;
    int           M, N, K;
    int           row_start, row_end;
} hala_matmul_chunk_t;

static void hala_matmul_worker(void *arg, void *result)
{
    (void)result;
    hala_matmul_chunk_t *c = (hala_matmul_chunk_t *)arg;
    const int TILE = 64;
    for (int i = c->row_start; i < c->row_end; i++) {
        for (int jj = 0; jj < c->N; jj += TILE) {
            int j_end = jj + TILE;
            if (j_end > c->N) j_end = c->N;
            for (int kk = 0; kk < c->K; kk += TILE) {
                int k_end = kk + TILE;
                if (k_end > c->K) k_end = c->K;
                for (int j = jj; j < j_end; j++) {
                    double sum = 0.0;
                    for (int k = kk; k < k_end; k++)
                        sum += c->A[i * c->K + k] * c->B[k * c->N + j];
                    c->C[i * c->N + j] += sum;
                }
            }
        }
    }
}

void hala_parallel_matmul(hala_thread_pool_t *pool,
                          const double *A, const double *B, double *C,
                          int M, int N, int K)
{
    memset(C, 0, sizeof(double) * (size_t)M * (size_t)N);
    int n = pool->n_workers;
    int chunk = (M + n - 1) / n;
    int n_chunks = (M + chunk - 1) / chunk;

    hala_matmul_chunk_t *chunks = (hala_matmul_chunk_t *)malloc(
        sizeof(hala_matmul_chunk_t) * (size_t)n_chunks);

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].A = A;
        chunks[i].B = B;
        chunks[i].C = C;
        chunks[i].M = M;
        chunks[i].N = N;
        chunks[i].K = K;
        chunks[i].row_start = i * chunk;
        chunks[i].row_end   = chunks[i].row_start + chunk;
        if (chunks[i].row_end > M) chunks[i].row_end = M;
        hala_thread_pool_submit(pool, hala_matmul_worker, &chunks[i], NULL);
    }
    hala_thread_pool_wait(pool);
    free(chunks);
}

/* ================================================================== */
/*  SECTION 7 -- Pipeline (staged parallel execution)                 */
/* ================================================================== */

#define HALA_PIPELINE_MAX_STAGES 32

typedef void (*hala_stage_func_t)(void *data, int stage_id, void *ctx);

typedef struct {
    hala_stage_func_t stages[HALA_PIPELINE_MAX_STAGES];
    void             *stage_ctx[HALA_PIPELINE_MAX_STAGES];
    int               n_stages;
    hala_thread_pool_t *pool;
} hala_pipeline_t;

void hala_pipeline_init(hala_pipeline_t *p, hala_thread_pool_t *pool)
{
    p->n_stages = 0;
    p->pool = pool;
}

int hala_pipeline_add_stage(hala_pipeline_t *p, hala_stage_func_t fn, void *ctx)
{
    if (p->n_stages >= HALA_PIPELINE_MAX_STAGES) return -1;
    p->stages[p->n_stages] = fn;
    p->stage_ctx[p->n_stages] = ctx;
    p->n_stages++;
    return 0;
}

typedef struct {
    hala_stage_func_t func;
    void *data;
    int   stage_id;
    void *ctx;
} hala_pipeline_task_t;

static void hala_pipeline_stage_worker(void *arg, void *result)
{
    (void)result;
    hala_pipeline_task_t *t = (hala_pipeline_task_t *)arg;
    t->func(t->data, t->stage_id, t->ctx);
}

void hala_pipeline_execute(hala_pipeline_t *p, void **items, int n_items)
{
    if (p->n_stages == 0 || n_items == 0) return;

    hala_pipeline_task_t *tasks = (hala_pipeline_task_t *)malloc(
        sizeof(hala_pipeline_task_t) * (size_t)n_items);

    for (int s = 0; s < p->n_stages; s++) {
        for (int i = 0; i < n_items; i++) {
            tasks[i].func     = p->stages[s];
            tasks[i].data     = items[i];
            tasks[i].stage_id = s;
            tasks[i].ctx      = p->stage_ctx[s];
            hala_thread_pool_submit(p->pool, hala_pipeline_stage_worker,
                                    &tasks[i], NULL);
        }
        hala_thread_pool_wait(p->pool);
    }
    free(tasks);
}

/* ================================================================== */
/*  SECTION 8 -- Parallel dot product & vector ops                    */
/* ================================================================== */

typedef struct {
    const double *a;
    const double *b;
    double        partial;
    int           start, end;
} hala_dot_chunk_t;

static void hala_dot_worker(void *arg, void *result)
{
    (void)result;
    hala_dot_chunk_t *c = (hala_dot_chunk_t *)arg;
    double sum = 0.0;
    for (int i = c->start; i < c->end; i++)
        sum += c->a[i] * c->b[i];
    c->partial = sum;
}

double hala_parallel_dot(hala_thread_pool_t *pool,
                         const double *a, const double *b, int n)
{
    if (n <= 0) return 0.0;
    int nw = pool->n_workers;
    int chunk = (n + nw - 1) / nw;
    int n_chunks = (n + chunk - 1) / chunk;

    hala_dot_chunk_t *chunks = (hala_dot_chunk_t *)malloc(
        sizeof(hala_dot_chunk_t) * (size_t)n_chunks);

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].a     = a;
        chunks[i].b     = b;
        chunks[i].start = i * chunk;
        chunks[i].end   = chunks[i].start + chunk;
        if (chunks[i].end > n) chunks[i].end = n;
        chunks[i].partial = 0.0;
        hala_thread_pool_submit(pool, hala_dot_worker, &chunks[i], NULL);
    }
    hala_thread_pool_wait(pool);

    double total = 0.0;
    for (int i = 0; i < n_chunks; i++)
        total += chunks[i].partial;
    free(chunks);
    return total;
}

/* --- parallel vector add: c = a + b --- */

typedef struct {
    const double *a;
    const double *b;
    double       *c;
    int           start, end;
} hala_vadd_chunk_t;

static void hala_vadd_worker(void *arg, void *result)
{
    (void)result;
    hala_vadd_chunk_t *ch = (hala_vadd_chunk_t *)arg;
    for (int i = ch->start; i < ch->end; i++)
        ch->c[i] = ch->a[i] + ch->b[i];
}

void hala_parallel_vadd(hala_thread_pool_t *pool,
                        const double *a, const double *b, double *c, int n)
{
    if (n <= 0) return;
    int nw = pool->n_workers;
    int chunk = (n + nw - 1) / nw;
    int n_chunks = (n + chunk - 1) / chunk;

    hala_vadd_chunk_t *chunks = (hala_vadd_chunk_t *)malloc(
        sizeof(hala_vadd_chunk_t) * (size_t)n_chunks);

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].a     = a;
        chunks[i].b     = b;
        chunks[i].c     = c;
        chunks[i].start = i * chunk;
        chunks[i].end   = chunks[i].start + chunk;
        if (chunks[i].end > n) chunks[i].end = n;
        hala_thread_pool_submit(pool, hala_vadd_worker, &chunks[i], NULL);
    }
    hala_thread_pool_wait(pool);
    free(chunks);
}

/* --- parallel scalar multiply: b = alpha * a --- */

typedef struct {
    const double *a;
    double       *b;
    double        alpha;
    int           start, end;
} hala_vscale_chunk_t;

static void hala_vscale_worker(void *arg, void *result)
{
    (void)result;
    hala_vscale_chunk_t *ch = (hala_vscale_chunk_t *)arg;
    for (int i = ch->start; i < ch->end; i++)
        ch->b[i] = ch->alpha * ch->a[i];
}

void hala_parallel_vscale(hala_thread_pool_t *pool,
                          const double *a, double *b, double alpha, int n)
{
    if (n <= 0) return;
    int nw = pool->n_workers;
    int chunk = (n + nw - 1) / nw;
    int n_chunks = (n + chunk - 1) / chunk;

    hala_vscale_chunk_t *chunks = (hala_vscale_chunk_t *)malloc(
        sizeof(hala_vscale_chunk_t) * (size_t)n_chunks);

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].a     = a;
        chunks[i].b     = b;
        chunks[i].alpha = alpha;
        chunks[i].start = i * chunk;
        chunks[i].end   = chunks[i].start + chunk;
        if (chunks[i].end > n) chunks[i].end = n;
        hala_thread_pool_submit(pool, hala_vscale_worker, &chunks[i], NULL);
    }
    hala_thread_pool_wait(pool);
    free(chunks);
}

/* ================================================================== */
/*  SECTION 9 -- Global pool singleton & convenience API              */
/* ================================================================== */

static hala_thread_pool_t *g_hala_pool = NULL;
static hala_mutex_t         g_hala_pool_lock;
static atomic_int           g_hala_pool_init = ATOMIC_VAR_INIT(0);

hala_thread_pool_t *hala_get_global_pool(void)
{
    if (atomic_load(&g_hala_pool_init) == 0) {
        /* first-time init (not perfectly thread-safe for the very first call,
           but acceptable for a global singleton created at startup) */
        hala_mutex_init(&g_hala_pool_lock);
        atomic_store(&g_hala_pool_init, 1);
    }
    hala_mutex_lock(&g_hala_pool_lock);
    if (!g_hala_pool)
        g_hala_pool = hala_thread_pool_create(0); /* auto-detect CPUs */
    hala_mutex_unlock(&g_hala_pool_lock);
    return g_hala_pool;
}

void hala_destroy_global_pool(void)
{
    if (g_hala_pool) {
        hala_thread_pool_destroy(g_hala_pool);
        g_hala_pool = NULL;
    }
}

/* ================================================================== */
/*  SECTION 10 -- Self-test / demo (compile with -DHALA_PARALLEL_TEST)*/
/* ================================================================== */

#ifdef HALA_PARALLEL_TEST

static void square_body(int idx, void *ctx)
{
    double *arr = (double *)ctx;
    arr[idx] = (double)idx * (double)idx;
}

static void sum_body(int idx, void *ctx, void *partial)
{
    (void)ctx;
    double *s = (double *)partial;
    *s += (double)idx;
}

static void sum_combine(void *a, const void *b)
{
    *(double *)a += *(const double *)b;
}

static int int_cmp(const void *a, const void *b)
{
    int ia = *(const int *)a, ib = *(const int *)b;
    return (ia > ib) - (ia < ib);
}

int main(void)
{
    printf("HaLa parallel module self-test\n");
    printf("Detected %d CPUs\n", hala_get_num_cpus());

    hala_thread_pool_t *pool = hala_thread_pool_create(4);

    /* test parallel_for */
    {
        double arr[100];
        hala_parallel_for(pool, 0, 100, square_body, arr);
        int ok = 1;
        for (int i = 0; i < 100; i++)
            if (fabs(arr[i] - (double)i * (double)i) > 1e-9) { ok = 0; break; }
        printf("parallel_for:    %s\n", ok ? "PASS" : "FAIL");
    }

    /* test parallel_reduce */
    {
        double result = 0.0;
        hala_parallel_reduce(pool, 0, 1000, sum_body, sum_combine,
                             NULL, &result, sizeof(double));
        double expected = 999.0 * 1000.0 / 2.0;
        printf("parallel_reduce: %s (got %.0f, expected %.0f)\n",
               fabs(result - expected) < 1e-9 ? "PASS" : "FAIL",
               result, expected);
    }

    /* test parallel_sort */
    {
        int arr[200];
        for (int i = 0; i < 200; i++) arr[i] = 200 - i;
        hala_parallel_sort(pool, arr, 200, sizeof(int), int_cmp);
        int ok = 1;
        for (int i = 1; i < 200; i++)
            if (arr[i] < arr[i-1]) { ok = 0; break; }
        printf("parallel_sort:   %s\n", ok ? "PASS" : "FAIL");
    }

    /* test parallel_dot */
    {
        double a[500], b[500];
        for (int i = 0; i < 500; i++) { a[i] = 1.0; b[i] = (double)i; }
        double dot = hala_parallel_dot(pool, a, b, 500);
        double expected = 499.0 * 500.0 / 2.0;
        printf("parallel_dot:    %s (got %.0f, expected %.0f)\n",
               fabs(dot - expected) < 1e-9 ? "PASS" : "FAIL",
               dot, expected);
    }

    /* test parallel_scan */
    {
        double in[50], out[50];
        for (int i = 0; i < 50; i++) in[i] = 1.0;
        hala_parallel_scan(pool, in, out, 50);
        int ok = 1;
        for (int i = 0; i < 50; i++)
            if (fabs(out[i] - (double)(i + 1)) > 1e-9) { ok = 0; break; }
        printf("parallel_scan:   %s\n", ok ? "PASS" : "FAIL");
    }

    hala_thread_pool_destroy(pool);
    printf("All tests completed.\n");
    return 0;
}

#endif /* HALA_PARALLEL_TEST */
