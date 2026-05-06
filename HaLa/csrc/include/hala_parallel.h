/**
 * hala_parallel.h -- Parallel computing C API
 *
 * Thread pool, parallel algorithms (sort, reduce, prefix sum, map),
 * synchronization primitives (barrier, spinlock, rwlock, atomic counter),
 * work-stealing scheduler, futures/promises, concurrent data structures.
 *
 * Uses pthreads on POSIX, Windows threads on Win32.
 * Pure C11, no external dependencies beyond OS threading.
 * Copyright (c) HaLa Project
 */

#ifndef HALA_PARALLEL_H
#define HALA_PARALLEL_H

#include <stdint.h>
#include <stddef.h>

#include "hala_parallel_scheduler.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Thread Pool                                                        */
/* ================================================================== */

typedef struct HalaThreadPool HalaThreadPool;

typedef void (*HalaTaskFn)(void *arg);

HalaThreadPool *hala_thread_pool_create(int n_threads);
void hala_thread_pool_destroy(HalaThreadPool *pool);
int  hala_thread_pool_submit(HalaThreadPool *pool, HalaTaskFn fn, void *arg);
void hala_thread_pool_wait(HalaThreadPool *pool);
int  hala_thread_pool_num_threads(const HalaThreadPool *pool);

/* ================================================================== */
/*  Future / Async                                                     */
/* ================================================================== */

typedef struct HalaFuture HalaFuture;

HalaFuture *hala_future_create(void);
void  hala_future_free(HalaFuture *f);
void  hala_future_set(HalaFuture *f, void *result);
void  hala_future_set_error(HalaFuture *f, int error_code);
void *hala_future_get(HalaFuture *f);           /* blocks until ready */
int   hala_future_wait(HalaFuture *f, int timeout_ms); /* 0=ready, -1=timeout */
int   hala_future_is_ready(const HalaFuture *f);

/* Submit task and get future */
HalaFuture *hala_thread_pool_submit_future(HalaThreadPool *pool, HalaTaskFn fn, void *arg);

/* ================================================================== */
/*  Synchronization Primitives                                         */
/* ================================================================== */

/* Barrier */
typedef struct HalaBarrier HalaBarrier;
HalaBarrier *hala_barrier_create(int count);
void hala_barrier_destroy(HalaBarrier *b);
void hala_barrier_wait(HalaBarrier *b);

/* Spinlock */
typedef struct { volatile int lock; } HalaSpinlock;
void hala_spin_init(HalaSpinlock *s);
void hala_spin_lock(HalaSpinlock *s);
void hala_spin_unlock(HalaSpinlock *s);
int  hala_spin_trylock(HalaSpinlock *s);

/* Read-Write Lock */
typedef struct HalaRWLock HalaRWLock;
HalaRWLock *hala_rwlock_create(void);
void hala_rwlock_destroy(HalaRWLock *rw);
void hala_rwlock_read_lock(HalaRWLock *rw);
void hala_rwlock_read_unlock(HalaRWLock *rw);
void hala_rwlock_write_lock(HalaRWLock *rw);
void hala_rwlock_write_unlock(HalaRWLock *rw);

/* Atomic Counter */
typedef struct { volatile int64_t value; } HalaAtomicCounter;
void    hala_atomic_init(HalaAtomicCounter *c, int64_t val);
int64_t hala_atomic_load(const HalaAtomicCounter *c);
void    hala_atomic_store(HalaAtomicCounter *c, int64_t val);
int64_t hala_atomic_add(HalaAtomicCounter *c, int64_t delta);
int64_t hala_atomic_sub(HalaAtomicCounter *c, int64_t delta);
int     hala_atomic_cas(HalaAtomicCounter *c, int64_t expected, int64_t desired);

/* ================================================================== */
/*  Parallel Algorithms                                                */
/* ================================================================== */

/* Parallel sort (merge sort, uses thread pool) */
void hala_parallel_sort_double(double *arr, int n, HalaThreadPool *pool);
void hala_parallel_sort_int(int *arr, int n, HalaThreadPool *pool);

/* Parallel prefix sum (inclusive) */
void hala_parallel_prefix_sum(double *arr, int n, double *out, HalaThreadPool *pool);

/* Parallel reduce */
typedef double (*HalaReduceFn)(double a, double b);
double hala_parallel_reduce(const double *arr, int n, double init,
                             HalaReduceFn op, HalaThreadPool *pool);

/* Parallel map */
typedef double (*HalaMapFn)(double x, void *ctx);
void hala_parallel_map(const double *in, int n, double *out,
                        HalaMapFn fn, void *ctx, HalaThreadPool *pool);

/* Parallel for */
typedef void (*HalaForFn)(int start, int end, void *ctx);
void hala_parallel_for(int start, int end, HalaForFn fn, void *ctx,
                        HalaThreadPool *pool);

/* Parallel matrix multiply (tiled) */
void hala_parallel_matmul(const double *A, const double *B, double *C,
                           int M, int N, int K, HalaThreadPool *pool);

/* ================================================================== */
/*  Concurrent Queue                                                   */
/* ================================================================== */

typedef struct HalaConcurrentQueue HalaConcurrentQueue;

HalaConcurrentQueue *hala_cqueue_create(int capacity);
void  hala_cqueue_destroy(HalaConcurrentQueue *q);
int   hala_cqueue_push(HalaConcurrentQueue *q, void *item);  /* 0=ok, -1=full */
void *hala_cqueue_pop(HalaConcurrentQueue *q);                /* NULL if empty */
int   hala_cqueue_size(const HalaConcurrentQueue *q);
int   hala_cqueue_is_empty(const HalaConcurrentQueue *q);

/* ================================================================== */
/*  Work-Stealing Scheduler                                            */
/* ================================================================== */

typedef struct HalaWorkStealer HalaWorkStealer;

typedef struct {
    HalaTaskFn fn;
    void *arg;
    int priority;
} HalaWorkItem;

HalaWorkStealer *hala_ws_create(int n_workers);
void hala_ws_destroy(HalaWorkStealer *ws);
void hala_ws_submit(HalaWorkStealer *ws, HalaTaskFn fn, void *arg, int priority);
void hala_ws_wait(HalaWorkStealer *ws);

/* ================================================================== */
/*  MapReduce                                                          */
/* ================================================================== */

typedef void *(*HalaMapperFn)(const void *input, void *ctx);
typedef void *(*HalaReducerFn)(const void *a, const void *b, void *ctx);

void *hala_mapreduce(const void **inputs, int n_inputs,
                      HalaMapperFn mapper, HalaReducerFn reducer,
                      void *ctx, HalaThreadPool *pool);

/* ================================================================== */
/*  Utility                                                            */
/* ================================================================== */

int  hala_cpu_count(void);
void hala_parallel_run_tests(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_PARALLEL_H */
