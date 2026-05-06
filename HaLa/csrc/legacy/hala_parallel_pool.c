/**
 * hala_parallel_pool.c -- Thread pool, futures, synchronization primitives,
 *                         concurrent queue, and utility implementations.
 *
 * Portable: pthreads on POSIX, Windows threads on Win32.
 * Copyright (c) HaLa Project
 */

#include "../include/hala_parallel.h"
#include "../include/hala_memory.h"

#include <stdlib.h>
#include <string.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define free(ptr) hala_free(ptr)

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#else
#  include <pthread.h>
#  include <unistd.h>
#  include <sched.h>
#  include <sys/time.h>
#endif

/* ================================================================== */
/*  Platform abstraction macros                                        */
/* ================================================================== */

#ifdef _WIN32
typedef HANDLE              hala_thread_t;
typedef CRITICAL_SECTION    hala_mutex_t;
typedef CONDITION_VARIABLE  hala_cond_t;

#define hala_mutex_init(m)      InitializeCriticalSection(m)
#define hala_mutex_destroy(m)   DeleteCriticalSection(m)
#define hala_mutex_lock(m)      EnterCriticalSection(m)
#define hala_mutex_unlock(m)    LeaveCriticalSection(m)

#define hala_cond_init(c)       InitializeConditionVariable(c)
#define hala_cond_destroy(c)    ((void)(c))
#define hala_cond_signal(c)     WakeConditionVariable(c)
#define hala_cond_broadcast(c)  WakeAllConditionVariable(c)
#define hala_cond_wait(c, m)    SleepConditionVariableCS((c), (m), INFINITE)

static int hala_cond_timedwait(hala_cond_t *c, hala_mutex_t *m, int ms) {
    return SleepConditionVariableCS(c, m, (DWORD)ms) ? 0 : -1;
}

static int hala_thread_create(hala_thread_t *t, LPTHREAD_START_ROUTINE fn, void *arg) {
    *t = CreateThread(NULL, 0, fn, arg, 0, NULL);
    return (*t == NULL) ? -1 : 0;
}
#define hala_thread_join(t)     do { WaitForSingleObject((t), INFINITE); CloseHandle((t)); } while(0)

#else /* POSIX */
typedef pthread_t       hala_thread_t;
typedef pthread_mutex_t hala_mutex_t;
typedef pthread_cond_t  hala_cond_t;

#define hala_mutex_init(m)      pthread_mutex_init((m), NULL)
#define hala_mutex_destroy(m)   pthread_mutex_destroy(m)
#define hala_mutex_lock(m)      pthread_mutex_lock(m)
#define hala_mutex_unlock(m)    pthread_mutex_unlock(m)

#define hala_cond_init(c)       pthread_cond_init((c), NULL)
#define hala_cond_destroy(c)    pthread_cond_destroy(c)
#define hala_cond_signal(c)     pthread_cond_signal(c)
#define hala_cond_broadcast(c)  pthread_cond_broadcast(c)
#define hala_cond_wait(c, m)    pthread_cond_wait((c), (m))

static int hala_cond_timedwait(hala_cond_t *c, hala_mutex_t *m, int ms) {
    struct timeval now;
    struct timespec ts;
    gettimeofday(&now, NULL);
    ts.tv_sec  = now.tv_sec + ms / 1000;
    ts.tv_nsec = now.tv_usec * 1000 + (ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec++;
        ts.tv_nsec -= 1000000000L;
    }
    return pthread_cond_timedwait(c, m, &ts) == 0 ? 0 : -1;
}

static int hala_thread_create(hala_thread_t *t, void *(*fn)(void *), void *arg) {
    return pthread_create(t, NULL, fn, arg);
}
#define hala_thread_join(t)     pthread_join((t), NULL)
#endif

/* ================================================================== */
/*  Thread Pool                                                        */
/* ================================================================== */

#define POOL_QUEUE_CAP 4096

typedef struct {
    HalaTaskFn fn;
    void      *arg;
} PoolTask;

struct HalaThreadPool {
    hala_thread_t *threads;
    int            n_threads;

    PoolTask       queue[POOL_QUEUE_CAP];
    int            head;
    int            tail;
    int            count;

    hala_mutex_t   mutex;
    hala_cond_t    not_empty;
    hala_cond_t    all_done;

    volatile int   pending;   /* tasks submitted but not yet finished */
    volatile int   shutdown;
};

#ifdef _WIN32
static DWORD WINAPI pool_worker(LPVOID arg)
#else
static void *pool_worker(void *arg)
#endif
{
    HalaThreadPool *pool = (HalaThreadPool *)arg;
    for (;;) {
        hala_mutex_lock(&pool->mutex);
        while (pool->count == 0 && !pool->shutdown)
            hala_cond_wait(&pool->not_empty, &pool->mutex);

        if (pool->shutdown && pool->count == 0) {
            hala_mutex_unlock(&pool->mutex);
            break;
        }

        PoolTask task = pool->queue[pool->head];
        pool->head = (pool->head + 1) % POOL_QUEUE_CAP;
        pool->count--;
        hala_mutex_unlock(&pool->mutex);

        task.fn(task.arg);

        hala_mutex_lock(&pool->mutex);
        pool->pending--;
        if (pool->pending == 0)
            hala_cond_broadcast(&pool->all_done);
        hala_mutex_unlock(&pool->mutex);
    }
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}

HalaThreadPool *hala_thread_pool_create(int n_threads) {
    if (n_threads <= 0) n_threads = hala_cpu_count();
    if (n_threads <= 0) n_threads = 1;

    HalaThreadPool *pool = (HalaThreadPool *)calloc(1, sizeof(HalaThreadPool));
    if (!pool) return NULL;

    pool->n_threads = n_threads;
    pool->head = pool->tail = pool->count = 0;
    pool->pending = 0;
    pool->shutdown = 0;

    hala_mutex_init(&pool->mutex);
    hala_cond_init(&pool->not_empty);
    hala_cond_init(&pool->all_done);

    pool->threads = (hala_thread_t *)calloc((size_t)n_threads, sizeof(hala_thread_t));
    if (!pool->threads) {
        free(pool);
        return NULL;
    }

    for (int i = 0; i < n_threads; i++)
        hala_thread_create(&pool->threads[i], pool_worker, pool);

    return pool;
}

void hala_thread_pool_destroy(HalaThreadPool *pool) {
    if (!pool) return;

    hala_mutex_lock(&pool->mutex);
    pool->shutdown = 1;
    hala_cond_broadcast(&pool->not_empty);
    hala_mutex_unlock(&pool->mutex);

    for (int i = 0; i < pool->n_threads; i++)
        hala_thread_join(pool->threads[i]);

    hala_mutex_destroy(&pool->mutex);
    hala_cond_destroy(&pool->not_empty);
    hala_cond_destroy(&pool->all_done);
    free(pool->threads);
    free(pool);
}

int hala_thread_pool_submit(HalaThreadPool *pool, HalaTaskFn fn, void *arg) {
    if (!pool || !fn) return -1;

    hala_mutex_lock(&pool->mutex);
    if (pool->count >= POOL_QUEUE_CAP) {
        hala_mutex_unlock(&pool->mutex);
        return -1; /* queue full */
    }

    pool->queue[pool->tail].fn  = fn;
    pool->queue[pool->tail].arg = arg;
    pool->tail = (pool->tail + 1) % POOL_QUEUE_CAP;
    pool->count++;
    pool->pending++;

    hala_cond_signal(&pool->not_empty);
    hala_mutex_unlock(&pool->mutex);
    return 0;
}

void hala_thread_pool_wait(HalaThreadPool *pool) {
    if (!pool) return;
    hala_mutex_lock(&pool->mutex);
    while (pool->pending > 0)
        hala_cond_wait(&pool->all_done, &pool->mutex);
    hala_mutex_unlock(&pool->mutex);
}

int hala_thread_pool_num_threads(const HalaThreadPool *pool) {
    return pool ? pool->n_threads : 0;
}

/* ================================================================== */
/*  Future                                                             */
/* ================================================================== */

struct HalaFuture {
    hala_mutex_t mutex;
    hala_cond_t  cond;
    void        *result;
    int          error_code;
    int          ready;
};

HalaFuture *hala_future_create(void) {
    HalaFuture *f = (HalaFuture *)calloc(1, sizeof(HalaFuture));
    if (!f) return NULL;
    hala_mutex_init(&f->mutex);
    hala_cond_init(&f->cond);
    f->result     = NULL;
    f->error_code = 0;
    f->ready      = 0;
    return f;
}

void hala_future_free(HalaFuture *f) {
    if (!f) return;
    hala_mutex_destroy(&f->mutex);
    hala_cond_destroy(&f->cond);
    free(f);
}

void hala_future_set(HalaFuture *f, void *result) {
    if (!f) return;
    hala_mutex_lock(&f->mutex);
    f->result = result;
    f->ready  = 1;
    hala_cond_broadcast(&f->cond);
    hala_mutex_unlock(&f->mutex);
}

void hala_future_set_error(HalaFuture *f, int error_code) {
    if (!f) return;
    hala_mutex_lock(&f->mutex);
    f->error_code = error_code;
    f->ready      = 1;
    hala_cond_broadcast(&f->cond);
    hala_mutex_unlock(&f->mutex);
}

void *hala_future_get(HalaFuture *f) {
    if (!f) return NULL;
    hala_mutex_lock(&f->mutex);
    while (!f->ready)
        hala_cond_wait(&f->cond, &f->mutex);
    void *res = f->result;
    hala_mutex_unlock(&f->mutex);
    return res;
}

int hala_future_wait(HalaFuture *f, int timeout_ms) {
    if (!f) return -1;
    hala_mutex_lock(&f->mutex);
    if (f->ready) {
        hala_mutex_unlock(&f->mutex);
        return 0;
    }
    if (timeout_ms <= 0) {
        /* non-blocking check */
        hala_mutex_unlock(&f->mutex);
        return -1;
    }
    int rc = hala_cond_timedwait(&f->cond, &f->mutex, timeout_ms);
    int ready = f->ready;
    hala_mutex_unlock(&f->mutex);
    return (rc == 0 && ready) ? 0 : -1;
}

int hala_future_is_ready(const HalaFuture *f) {
    if (!f) return 0;
    return f->ready;
}

/* Wrapper for submit_future: task runs fn(arg), then sets future result to arg */
typedef struct {
    HalaTaskFn  fn;
    void       *arg;
    HalaFuture *future;
} FutureTask;

static void future_task_wrapper(void *data) {
    FutureTask *ft = (FutureTask *)data;
    ft->fn(ft->arg);
    hala_future_set(ft->future, ft->arg);
    free(ft);
}

HalaFuture *hala_thread_pool_submit_future(HalaThreadPool *pool, HalaTaskFn fn, void *arg) {
    if (!pool || !fn) return NULL;

    HalaFuture *f = hala_future_create();
    if (!f) return NULL;

    FutureTask *ft = (FutureTask *)malloc(sizeof(FutureTask));
    if (!ft) {
        hala_future_free(f);
        return NULL;
    }
    ft->fn     = fn;
    ft->arg    = arg;
    ft->future = f;

    if (hala_thread_pool_submit(pool, future_task_wrapper, ft) != 0) {
        free(ft);
        hala_future_free(f);
        return NULL;
    }
    return f;
}

/* ================================================================== */
/*  Barrier                                                            */
/* ================================================================== */

struct HalaBarrier {
#if !defined(_WIN32) && defined(__linux__)
    pthread_barrier_t barrier;
#else
    hala_mutex_t mutex;
    hala_cond_t  cond;
    int          threshold;
    int          count;
    int          generation;
#endif
};

HalaBarrier *hala_barrier_create(int count) {
    if (count <= 0) return NULL;
    HalaBarrier *b = (HalaBarrier *)calloc(1, sizeof(HalaBarrier));
    if (!b) return NULL;

#if !defined(_WIN32) && defined(__linux__)
    pthread_barrier_init(&b->barrier, NULL, (unsigned)count);
#else
    hala_mutex_init(&b->mutex);
    hala_cond_init(&b->cond);
    b->threshold  = count;
    b->count      = 0;
    b->generation = 0;
#endif
    return b;
}

void hala_barrier_destroy(HalaBarrier *b) {
    if (!b) return;
#if !defined(_WIN32) && defined(__linux__)
    pthread_barrier_destroy(&b->barrier);
#else
    hala_mutex_destroy(&b->mutex);
    hala_cond_destroy(&b->cond);
#endif
    free(b);
}

void hala_barrier_wait(HalaBarrier *b) {
    if (!b) return;
#if !defined(_WIN32) && defined(__linux__)
    pthread_barrier_wait(&b->barrier);
#else
    hala_mutex_lock(&b->mutex);
    int gen = b->generation;
    b->count++;
    if (b->count >= b->threshold) {
        b->count = 0;
        b->generation++;
        hala_cond_broadcast(&b->cond);
    } else {
        while (gen == b->generation)
            hala_cond_wait(&b->cond, &b->mutex);
    }
    hala_mutex_unlock(&b->mutex);
#endif
}

/* ================================================================== */
/*  Spinlock                                                           */
/* ================================================================== */

void hala_spin_init(HalaSpinlock *s) {
    if (s) s->lock = 0;
}

void hala_spin_lock(HalaSpinlock *s) {
    if (!s) return;
#ifdef _MSC_VER
    while (_InterlockedExchange((volatile long *)&s->lock, 1))
        while (s->lock) { _mm_pause(); }
#else
    while (__sync_lock_test_and_set(&s->lock, 1))
        while (s->lock) {
#if defined(__x86_64__) || defined(__i386__)
            __asm__ __volatile__("pause" ::: "memory");
#endif
        }
#endif
}

void hala_spin_unlock(HalaSpinlock *s) {
    if (!s) return;
#ifdef _MSC_VER
    _InterlockedExchange((volatile long *)&s->lock, 0);
#else
    __sync_lock_release(&s->lock);
#endif
}

int hala_spin_trylock(HalaSpinlock *s) {
    if (!s) return -1;
#ifdef _MSC_VER
    return _InterlockedExchange((volatile long *)&s->lock, 1) == 0 ? 0 : -1;
#else
    return __sync_lock_test_and_set(&s->lock, 1) == 0 ? 0 : -1;
#endif
}

/* ================================================================== */
/*  Read-Write Lock                                                    */
/* ================================================================== */

struct HalaRWLock {
#if !defined(_WIN32)
    pthread_rwlock_t rwlock;
#else
    hala_mutex_t mutex;
    hala_cond_t  read_cond;
    hala_cond_t  write_cond;
    int          readers;
    int          writers;
    int          write_waiters;
#endif
};

HalaRWLock *hala_rwlock_create(void) {
    HalaRWLock *rw = (HalaRWLock *)calloc(1, sizeof(HalaRWLock));
    if (!rw) return NULL;
#if !defined(_WIN32)
    pthread_rwlock_init(&rw->rwlock, NULL);
#else
    hala_mutex_init(&rw->mutex);
    hala_cond_init(&rw->read_cond);
    hala_cond_init(&rw->write_cond);
    rw->readers       = 0;
    rw->writers       = 0;
    rw->write_waiters = 0;
#endif
    return rw;
}

void hala_rwlock_destroy(HalaRWLock *rw) {
    if (!rw) return;
#if !defined(_WIN32)
    pthread_rwlock_destroy(&rw->rwlock);
#else
    hala_mutex_destroy(&rw->mutex);
    hala_cond_destroy(&rw->read_cond);
    hala_cond_destroy(&rw->write_cond);
#endif
    free(rw);
}

void hala_rwlock_read_lock(HalaRWLock *rw) {
    if (!rw) return;
#if !defined(_WIN32)
    pthread_rwlock_rdlock(&rw->rwlock);
#else
    hala_mutex_lock(&rw->mutex);
    while (rw->writers > 0 || rw->write_waiters > 0)
        hala_cond_wait(&rw->read_cond, &rw->mutex);
    rw->readers++;
    hala_mutex_unlock(&rw->mutex);
#endif
}

void hala_rwlock_read_unlock(HalaRWLock *rw) {
    if (!rw) return;
#if !defined(_WIN32)
    pthread_rwlock_unlock(&rw->rwlock);
#else
    hala_mutex_lock(&rw->mutex);
    rw->readers--;
    if (rw->readers == 0)
        hala_cond_signal(&rw->write_cond);
    hala_mutex_unlock(&rw->mutex);
#endif
}

void hala_rwlock_write_lock(HalaRWLock *rw) {
    if (!rw) return;
#if !defined(_WIN32)
    pthread_rwlock_wrlock(&rw->rwlock);
#else
    hala_mutex_lock(&rw->mutex);
    rw->write_waiters++;
    while (rw->readers > 0 || rw->writers > 0)
        hala_cond_wait(&rw->write_cond, &rw->mutex);
    rw->write_waiters--;
    rw->writers = 1;
    hala_mutex_unlock(&rw->mutex);
#endif
}

void hala_rwlock_write_unlock(HalaRWLock *rw) {
    if (!rw) return;
#if !defined(_WIN32)
    pthread_rwlock_unlock(&rw->rwlock);
#else
    hala_mutex_lock(&rw->mutex);
    rw->writers = 0;
    if (rw->write_waiters > 0)
        hala_cond_signal(&rw->write_cond);
    else
        hala_cond_broadcast(&rw->read_cond);
    hala_mutex_unlock(&rw->mutex);
#endif
}

/* ================================================================== */
/*  Atomic Counter                                                     */
/* ================================================================== */

void hala_atomic_init(HalaAtomicCounter *c, int64_t val) {
    if (c) c->value = val;
}

int64_t hala_atomic_load(const HalaAtomicCounter *c) {
    if (!c) return 0;
#ifdef _MSC_VER
    return InterlockedCompareExchange64((volatile LONG64 *)&c->value, 0, 0);
#else
    return __sync_add_and_fetch((volatile int64_t *)&c->value, 0);
#endif
}

void hala_atomic_store(HalaAtomicCounter *c, int64_t val) {
    if (!c) return;
#ifdef _MSC_VER
    InterlockedExchange64((volatile LONG64 *)&c->value, val);
#else
    /* GCC __sync doesn't have a direct store; use xchg pattern */
    (void)__sync_lock_test_and_set(&c->value, val);
#endif
}

int64_t hala_atomic_add(HalaAtomicCounter *c, int64_t delta) {
    if (!c) return 0;
#ifdef _MSC_VER
    return InterlockedExchangeAdd64((volatile LONG64 *)&c->value, delta) + delta;
#else
    return __sync_add_and_fetch(&c->value, delta);
#endif
}

int64_t hala_atomic_sub(HalaAtomicCounter *c, int64_t delta) {
    if (!c) return 0;
#ifdef _MSC_VER
    return InterlockedExchangeAdd64((volatile LONG64 *)&c->value, -delta) - delta;
#else
    return __sync_sub_and_fetch(&c->value, delta);
#endif
}

int hala_atomic_cas(HalaAtomicCounter *c, int64_t expected, int64_t desired) {
    if (!c) return 0;
#ifdef _MSC_VER
    return InterlockedCompareExchange64((volatile LONG64 *)&c->value,
                                        desired, expected) == expected ? 1 : 0;
#else
    return __sync_bool_compare_and_swap(&c->value, expected, desired) ? 1 : 0;
#endif
}

/* ================================================================== */
/*  Concurrent Queue                                                   */
/* ================================================================== */

struct HalaConcurrentQueue {
    void       **buffer;
    int          capacity;
    int          head;
    int          tail;
    int          count;
    hala_mutex_t mutex;
};

HalaConcurrentQueue *hala_cqueue_create(int capacity) {
    if (capacity <= 0) capacity = 256;

    HalaConcurrentQueue *q = (HalaConcurrentQueue *)calloc(1, sizeof(HalaConcurrentQueue));
    if (!q) return NULL;

    q->buffer = (void **)calloc((size_t)capacity, sizeof(void *));
    if (!q->buffer) {
        free(q);
        return NULL;
    }
    q->capacity = capacity;
    q->head = q->tail = q->count = 0;
    hala_mutex_init(&q->mutex);
    return q;
}

void hala_cqueue_destroy(HalaConcurrentQueue *q) {
    if (!q) return;
    hala_mutex_destroy(&q->mutex);
    free(q->buffer);
    free(q);
}

int hala_cqueue_push(HalaConcurrentQueue *q, void *item) {
    if (!q) return -1;
    hala_mutex_lock(&q->mutex);
    if (q->count >= q->capacity) {
        hala_mutex_unlock(&q->mutex);
        return -1;
    }
    q->buffer[q->tail] = item;
    q->tail = (q->tail + 1) % q->capacity;
    q->count++;
    hala_mutex_unlock(&q->mutex);
    return 0;
}

void *hala_cqueue_pop(HalaConcurrentQueue *q) {
    if (!q) return NULL;
    hala_mutex_lock(&q->mutex);
    if (q->count == 0) {
        hala_mutex_unlock(&q->mutex);
        return NULL;
    }
    void *item = q->buffer[q->head];
    q->head = (q->head + 1) % q->capacity;
    q->count--;
    hala_mutex_unlock(&q->mutex);
    return item;
}

int hala_cqueue_size(const HalaConcurrentQueue *q) {
    if (!q) return 0;
    /* Single read of int is atomic enough for a size hint */
    return q->count;
}

int hala_cqueue_is_empty(const HalaConcurrentQueue *q) {
    if (!q) return 1;
    return q->count == 0;
}

/* ================================================================== */
/*  CPU Count                                                          */
/* ================================================================== */

int hala_cpu_count(void) {
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return (int)si.dwNumberOfProcessors;
#else
    int n = (int)sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? n : 1;
#endif
}
