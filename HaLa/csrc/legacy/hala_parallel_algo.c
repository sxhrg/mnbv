/**
 * hala_parallel_algo.c -- Parallel algorithms, work-stealing scheduler,
 *                         mapreduce, and self-test suite.
 *
 * Implements the algorithm portion of hala_parallel.h.
 * Depends on the pool/sync primitives from hala_parallel_pool.c.
 *
 * Copyright (c) HaLa Project
 */

#include "../include/hala_parallel.h"
#include "../include/hala_memory.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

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
#endif

/* ================================================================== */
/*  Parallel For                                                        */
/* ================================================================== */

typedef struct {
    HalaForFn   fn;
    void        *ctx;
    int          start;
    int          end;
} PForChunk;

static void pfor_worker(void *arg) {
    PForChunk *c = (PForChunk *)arg;
    c->fn(c->start, c->end, c->ctx);
}

void hala_parallel_for(int start, int end, HalaForFn fn, void *ctx,
                        HalaThreadPool *pool)
{
    if (!fn || end <= start) return;
    if (!pool) { fn(start, end, ctx); return; }

    int n = hala_thread_pool_num_threads(pool);
    int total = end - start;
    int chunk = (total + n - 1) / n;
    if (chunk < 1) chunk = 1;
    int n_chunks = (total + chunk - 1) / chunk;

    PForChunk *chunks = (PForChunk *)malloc(sizeof(PForChunk) * (size_t)n_chunks);
    if (!chunks) { fn(start, end, ctx); return; }

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].fn    = fn;
        chunks[i].ctx   = ctx;
        chunks[i].start = start + i * chunk;
        chunks[i].end   = chunks[i].start + chunk;
        if (chunks[i].end > end) chunks[i].end = end;
        hala_thread_pool_submit(pool, pfor_worker, &chunks[i]);
    }
    hala_thread_pool_wait(pool);
    free(chunks);
}

/* ================================================================== */
/*  Parallel Map                                                        */
/* ================================================================== */

typedef struct {
    HalaMapFn     fn;
    void         *ctx;
    const double *in;
    double       *out;
    int           start;
    int           end;
} PMapChunk;

static void pmap_worker(void *arg) {
    PMapChunk *c = (PMapChunk *)arg;
    for (int i = c->start; i < c->end; i++)
        c->out[i] = c->fn(c->in[i], c->ctx);
}

void hala_parallel_map(const double *in, int n, double *out,
                        HalaMapFn fn, void *ctx, HalaThreadPool *pool)
{
    if (!in || !out || !fn || n <= 0) return;
    if (!pool) {
        for (int i = 0; i < n; i++) out[i] = fn(in[i], ctx);
        return;
    }

    int nw = hala_thread_pool_num_threads(pool);
    int chunk = (n + nw - 1) / nw;
    int n_chunks = (n + chunk - 1) / chunk;

    PMapChunk *chunks = (PMapChunk *)malloc(sizeof(PMapChunk) * (size_t)n_chunks);
    if (!chunks) {
        for (int i = 0; i < n; i++) out[i] = fn(in[i], ctx);
        return;
    }

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].fn    = fn;
        chunks[i].ctx   = ctx;
        chunks[i].in    = in;
        chunks[i].out   = out;
        chunks[i].start = i * chunk;
        chunks[i].end   = chunks[i].start + chunk;
        if (chunks[i].end > n) chunks[i].end = n;
        hala_thread_pool_submit(pool, pmap_worker, &chunks[i]);
    }
    hala_thread_pool_wait(pool);
    free(chunks);
}

/* ================================================================== */
/*  Parallel Reduce                                                     */
/* ================================================================== */

typedef struct {
    const double *arr;
    HalaReduceFn  op;
    double        partial;
    double        init;
    int           start;
    int           end;
    int           first_chunk; /* 1 if this is chunk 0 */
} PReduceChunk;

static void preduce_worker(void *arg) {
    PReduceChunk *c = (PReduceChunk *)arg;
    double acc = c->first_chunk ? c->init : c->arr[c->start];
    int begin = c->first_chunk ? c->start : c->start + 1;
    for (int i = begin; i < c->end; i++)
        acc = c->op(acc, c->arr[i]);
    c->partial = acc;
}

double hala_parallel_reduce(const double *arr, int n, double init,
                             HalaReduceFn op, HalaThreadPool *pool)
{
    if (!arr || !op || n <= 0) return init;
    if (!pool) {
        double acc = init;
        for (int i = 0; i < n; i++) acc = op(acc, arr[i]);
        return acc;
    }

    int nw = hala_thread_pool_num_threads(pool);
    int chunk = (n + nw - 1) / nw;
    int n_chunks = (n + chunk - 1) / chunk;

    PReduceChunk *chunks = (PReduceChunk *)malloc(sizeof(PReduceChunk) * (size_t)n_chunks);
    if (!chunks) {
        double acc = init;
        for (int i = 0; i < n; i++) acc = op(acc, arr[i]);
        return acc;
    }

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].arr         = arr;
        chunks[i].op          = op;
        chunks[i].init        = init;
        chunks[i].partial     = 0.0;
        chunks[i].first_chunk = (i == 0) ? 1 : 0;
        chunks[i].start       = i * chunk;
        chunks[i].end         = chunks[i].start + chunk;
        if (chunks[i].end > n) chunks[i].end = n;
        hala_thread_pool_submit(pool, preduce_worker, &chunks[i]);
    }
    hala_thread_pool_wait(pool);

    double result = chunks[0].partial;
    for (int i = 1; i < n_chunks; i++)
        result = op(result, chunks[i].partial);

    free(chunks);
    return result;
}

/* ================================================================== */
/*  Parallel Prefix Sum (inclusive)                                     */
/* ================================================================== */

typedef struct {
    const double *in;
    double       *out;
    double        local_sum;
    int           start;
    int           end;
} PScanChunk;

static void pscan_local_worker(void *arg) {
    PScanChunk *c = (PScanChunk *)arg;
    double sum = 0.0;
    for (int i = c->start; i < c->end; i++) {
        sum += c->in[i];
        c->out[i] = sum;
    }
    c->local_sum = sum;
}

void hala_parallel_prefix_sum(double *arr, int n, double *out,
                               HalaThreadPool *pool)
{
    if (!arr || !out || n <= 0) return;
    if (!pool) {
        double sum = 0.0;
        for (int i = 0; i < n; i++) { sum += arr[i]; out[i] = sum; }
        return;
    }

    int nw = hala_thread_pool_num_threads(pool);
    int chunk = (n + nw - 1) / nw;
    int n_chunks = (n + chunk - 1) / chunk;

    PScanChunk *chunks = (PScanChunk *)malloc(sizeof(PScanChunk) * (size_t)n_chunks);
    if (!chunks) {
        double sum = 0.0;
        for (int i = 0; i < n; i++) { sum += arr[i]; out[i] = sum; }
        return;
    }

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].in    = arr;
        chunks[i].out   = out;
        chunks[i].start = i * chunk;
        chunks[i].end   = chunks[i].start + chunk;
        if (chunks[i].end > n) chunks[i].end = n;
        hala_thread_pool_submit(pool, pscan_local_worker, &chunks[i]);
    }
    hala_thread_pool_wait(pool);

    /* Fixup: add prefix sums from previous chunks */
    for (int i = 1; i < n_chunks; i++) {
        double prefix = 0.0;
        for (int j = 0; j < i; j++)
            prefix += chunks[j].local_sum;
        for (int k = chunks[i].start; k < chunks[i].end; k++)
            out[k] += prefix;
    }
    free(chunks);
}

/* ================================================================== */
/*  Parallel Sort (merge sort)                                         */
/* ================================================================== */

/* --- double sort --- */

static void merge_double(double *data, double *temp, int lo, int mid, int hi) {
    memcpy(temp + lo, data + lo, sizeof(double) * (size_t)(hi - lo));
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (temp[i] <= temp[j]) data[k++] = temp[i++];
        else                    data[k++] = temp[j++];
    }
    while (i < mid) data[k++] = temp[i++];
    while (j < hi)  data[k++] = temp[j++];
}

static void seq_mergesort_double(double *data, double *temp, int lo, int hi) {
    if (hi - lo <= 1) return;
    int mid = lo + (hi - lo) / 2;
    seq_mergesort_double(data, temp, lo, mid);
    seq_mergesort_double(data, temp, mid, hi);
    merge_double(data, temp, lo, mid, hi);
}

typedef struct {
    double *data;
    double *temp;
    int     start;
    int     end;
} PSortDoubleChunk;

static void psort_double_worker(void *arg) {
    PSortDoubleChunk *c = (PSortDoubleChunk *)arg;
    seq_mergesort_double(c->data, c->temp, c->start, c->end);
}

void hala_parallel_sort_double(double *arr, int n, HalaThreadPool *pool) {
    if (!arr || n <= 1) return;
    double *temp = (double *)malloc(sizeof(double) * (size_t)n);
    if (!temp) return;

    if (!pool) {
        seq_mergesort_double(arr, temp, 0, n);
        free(temp);
        return;
    }

    int nw = hala_thread_pool_num_threads(pool);
    int chunk = (n + nw - 1) / nw;
    int n_chunks = (n + chunk - 1) / chunk;

    PSortDoubleChunk *chunks = (PSortDoubleChunk *)malloc(
        sizeof(PSortDoubleChunk) * (size_t)n_chunks);
    if (!chunks) {
        seq_mergesort_double(arr, temp, 0, n);
        free(temp);
        return;
    }

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].data  = arr;
        chunks[i].temp  = temp;
        chunks[i].start = i * chunk;
        chunks[i].end   = chunks[i].start + chunk;
        if (chunks[i].end > n) chunks[i].end = n;
        hala_thread_pool_submit(pool, psort_double_worker, &chunks[i]);
    }
    hala_thread_pool_wait(pool);

    /* Iterative merge of sorted chunks */
    for (int size = chunk; size < n; size *= 2) {
        for (int lo = 0; lo < n; lo += 2 * size) {
            int mid = lo + size;
            int hi  = lo + 2 * size;
            if (mid > n) mid = n;
            if (hi  > n) hi  = n;
            if (mid < hi)
                merge_double(arr, temp, lo, mid, hi);
        }
    }
    free(temp);
    free(chunks);
}

/* --- int sort --- */

static void merge_int(int *data, int *temp, int lo, int mid, int hi) {
    memcpy(temp + lo, data + lo, sizeof(int) * (size_t)(hi - lo));
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (temp[i] <= temp[j]) data[k++] = temp[i++];
        else                    data[k++] = temp[j++];
    }
    while (i < mid) data[k++] = temp[i++];
    while (j < hi)  data[k++] = temp[j++];
}

static void seq_mergesort_int(int *data, int *temp, int lo, int hi) {
    if (hi - lo <= 1) return;
    int mid = lo + (hi - lo) / 2;
    seq_mergesort_int(data, temp, lo, mid);
    seq_mergesort_int(data, temp, mid, hi);
    merge_int(data, temp, lo, mid, hi);
}

typedef struct {
    int *data;
    int *temp;
    int  start;
    int  end;
} PSortIntChunk;

static void psort_int_worker(void *arg) {
    PSortIntChunk *c = (PSortIntChunk *)arg;
    seq_mergesort_int(c->data, c->temp, c->start, c->end);
}

void hala_parallel_sort_int(int *arr, int n, HalaThreadPool *pool) {
    if (!arr || n <= 1) return;
    int *temp = (int *)malloc(sizeof(int) * (size_t)n);
    if (!temp) return;

    if (!pool) {
        seq_mergesort_int(arr, temp, 0, n);
        free(temp);
        return;
    }

    int nw = hala_thread_pool_num_threads(pool);
    int chunk = (n + nw - 1) / nw;
    int n_chunks = (n + chunk - 1) / chunk;

    PSortIntChunk *chunks = (PSortIntChunk *)malloc(
        sizeof(PSortIntChunk) * (size_t)n_chunks);
    if (!chunks) {
        seq_mergesort_int(arr, temp, 0, n);
        free(temp);
        return;
    }

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].data  = arr;
        chunks[i].temp  = temp;
        chunks[i].start = i * chunk;
        chunks[i].end   = chunks[i].start + chunk;
        if (chunks[i].end > n) chunks[i].end = n;
        hala_thread_pool_submit(pool, psort_int_worker, &chunks[i]);
    }
    hala_thread_pool_wait(pool);

    for (int size = chunk; size < n; size *= 2) {
        for (int lo = 0; lo < n; lo += 2 * size) {
            int mid = lo + size;
            int hi  = lo + 2 * size;
            if (mid > n) mid = n;
            if (hi  > n) hi  = n;
            if (mid < hi)
                merge_int(arr, temp, lo, mid, hi);
        }
    }
    free(temp);
    free(chunks);
}

/* ================================================================== */
/*  Parallel Matrix Multiply (tiled)                                   */
/* ================================================================== */

typedef struct {
    const double *A;
    const double *B;
    double       *C;
    int           N;
    int           K;
    int           row_start;
    int           row_end;
} PMatmulChunk;

#define MATMUL_TILE 64

static void pmatmul_worker(void *arg) {
    PMatmulChunk *c = (PMatmulChunk *)arg;
    for (int i = c->row_start; i < c->row_end; i++) {
        for (int jj = 0; jj < c->N; jj += MATMUL_TILE) {
            int j_end = jj + MATMUL_TILE;
            if (j_end > c->N) j_end = c->N;
            for (int kk = 0; kk < c->K; kk += MATMUL_TILE) {
                int k_end = kk + MATMUL_TILE;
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

void hala_parallel_matmul(const double *A, const double *B, double *C,
                           int M, int N, int K, HalaThreadPool *pool)
{
    if (!A || !B || !C || M <= 0 || N <= 0 || K <= 0) return;
    memset(C, 0, sizeof(double) * (size_t)M * (size_t)N);

    if (!pool) {
        for (int i = 0; i < M; i++)
            for (int j = 0; j < N; j++) {
                double sum = 0.0;
                for (int k = 0; k < K; k++)
                    sum += A[i * K + k] * B[k * N + j];
                C[i * N + j] = sum;
            }
        return;
    }

    int nw = hala_thread_pool_num_threads(pool);
    int chunk = (M + nw - 1) / nw;
    int n_chunks = (M + chunk - 1) / chunk;

    PMatmulChunk *chunks = (PMatmulChunk *)malloc(
        sizeof(PMatmulChunk) * (size_t)n_chunks);
    if (!chunks) return;

    for (int i = 0; i < n_chunks; i++) {
        chunks[i].A         = A;
        chunks[i].B         = B;
        chunks[i].C         = C;
        chunks[i].N         = N;
        chunks[i].K         = K;
        chunks[i].row_start = i * chunk;
        chunks[i].row_end   = chunks[i].row_start + chunk;
        if (chunks[i].row_end > M) chunks[i].row_end = M;
        hala_thread_pool_submit(pool, pmatmul_worker, &chunks[i]);
    }
    hala_thread_pool_wait(pool);
    free(chunks);
}

/* ================================================================== */
/*  Work-Stealing Scheduler                                            */
/* ================================================================== */

#define WS_DEQUE_CAP 4096

typedef struct {
    HalaWorkItem items[WS_DEQUE_CAP];
    volatile int top;
    volatile int bottom;
} WSDeque;

struct HalaWorkStealer {
    HalaThreadPool *pool;
    int              n_workers;
    WSDeque         *deques;       /* one per worker */
    volatile int     running;
    volatile int     pending;
    HalaSpinlock     pending_lock;
};

static void ws_deque_init(WSDeque *d) {
    d->top = 0;
    d->bottom = 0;
}

static int ws_deque_push(WSDeque *d, HalaWorkItem item) {
    int b = d->bottom;
    if (b - d->top >= WS_DEQUE_CAP) return -1;
    d->items[b % WS_DEQUE_CAP] = item;
#ifdef _MSC_VER
    _ReadWriteBarrier();
#else
    __sync_synchronize();
#endif
    d->bottom = b + 1;
    return 0;
}

static int ws_deque_pop(WSDeque *d, HalaWorkItem *out) {
    int b = d->bottom - 1;
    d->bottom = b;
#ifdef _MSC_VER
    _ReadWriteBarrier();
#else
    __sync_synchronize();
#endif
    int t = d->top;
    if (t <= b) {
        *out = d->items[b % WS_DEQUE_CAP];
        if (t == b) {
#ifdef _MSC_VER
            if (InterlockedCompareExchange((volatile long *)&d->top, t + 1, t) != t) {
                d->bottom = t + 1;
                return -1;
            }
#else
            if (!__sync_bool_compare_and_swap(&d->top, t, t + 1)) {
                d->bottom = t + 1;
                return -1;
            }
#endif
            d->bottom = t + 1;
        }
        return 0;
    }
    d->bottom = t;
    return -1;
}

static int ws_deque_steal(WSDeque *d, HalaWorkItem *out) {
    int t = d->top;
#ifdef _MSC_VER
    _ReadWriteBarrier();
#else
    __sync_synchronize();
#endif
    int b = d->bottom;
    if (t < b) {
        *out = d->items[t % WS_DEQUE_CAP];
#ifdef _MSC_VER
        if (InterlockedCompareExchange((volatile long *)&d->top, t + 1, t) != t)
            return -1;
#else
        if (!__sync_bool_compare_and_swap(&d->top, t, t + 1))
            return -1;
#endif
        return 0;
    }
    return -1;
}

/* The work-stealing scheduler uses the thread pool for execution.
   Each submitted item goes into a round-robin deque. Workers try
   their own deque first, then steal from others. */

typedef struct {
    HalaWorkStealer *ws;
    int              worker_id;
} WSWorkerArg;

static void ws_executor(void *arg) {
    WSWorkerArg *wa = (WSWorkerArg *)arg;
    HalaWorkStealer *ws = wa->ws;
    int id = wa->worker_id;
    HalaWorkItem item;

    /* Try own deque first */
    if (ws_deque_pop(&ws->deques[id], &item) == 0) {
        item.fn(item.arg);
        hala_spin_lock(&ws->pending_lock);
        ws->pending--;
        hala_spin_unlock(&ws->pending_lock);
        free(wa);
        return;
    }

    /* Try stealing from others */
    for (int i = 0; i < ws->n_workers; i++) {
        if (i == id) continue;
        if (ws_deque_steal(&ws->deques[i], &item) == 0) {
            item.fn(item.arg);
            hala_spin_lock(&ws->pending_lock);
            ws->pending--;
            hala_spin_unlock(&ws->pending_lock);
            free(wa);
            return;
        }
    }
    free(wa);
}

HalaWorkStealer *hala_ws_create(int n_workers) {
    if (n_workers <= 0) n_workers = hala_cpu_count();
    HalaWorkStealer *ws = (HalaWorkStealer *)calloc(1, sizeof(HalaWorkStealer));
    if (!ws) return NULL;

    ws->pool = hala_thread_pool_create(n_workers);
    if (!ws->pool) { free(ws); return NULL; }

    ws->n_workers = n_workers;
    ws->running   = 1;
    ws->pending   = 0;
    hala_spin_init(&ws->pending_lock);

    ws->deques = (WSDeque *)calloc((size_t)n_workers, sizeof(WSDeque));
    if (!ws->deques) {
        hala_thread_pool_destroy(ws->pool);
        free(ws);
        return NULL;
    }
    for (int i = 0; i < n_workers; i++)
        ws_deque_init(&ws->deques[i]);

    return ws;
}

void hala_ws_destroy(HalaWorkStealer *ws) {
    if (!ws) return;
    ws->running = 0;
    hala_thread_pool_wait(ws->pool);
    hala_thread_pool_destroy(ws->pool);
    free(ws->deques);
    free(ws);
}

static int ws_next_worker = 0;

void hala_ws_submit(HalaWorkStealer *ws, HalaTaskFn fn, void *arg, int priority) {
    if (!ws || !fn) return;
    HalaWorkItem item;
    item.fn       = fn;
    item.arg      = arg;
    item.priority = priority;

    /* Round-robin assignment to deques */
    int target = ws_next_worker % ws->n_workers;
    ws_next_worker++;
    ws_deque_push(&ws->deques[target], item);

    hala_spin_lock(&ws->pending_lock);
    ws->pending++;
    hala_spin_unlock(&ws->pending_lock);

    /* Submit a worker task to the pool to process it */
    WSWorkerArg *wa = (WSWorkerArg *)malloc(sizeof(WSWorkerArg));
    if (wa) {
        wa->ws        = ws;
        wa->worker_id = target;
        hala_thread_pool_submit(ws->pool, ws_executor, wa);
    }
}

void hala_ws_wait(HalaWorkStealer *ws) {
    if (!ws) return;
    hala_thread_pool_wait(ws->pool);
}

/* ================================================================== */
/*  MapReduce                                                          */
/* ================================================================== */

typedef struct {
    HalaMapperFn  mapper;
    const void   *input;
    void         *ctx;
    void         *result;
} MRMapTask;

static void mr_map_worker(void *arg) {
    MRMapTask *t = (MRMapTask *)arg;
    t->result = t->mapper(t->input, t->ctx);
}

void *hala_mapreduce(const void **inputs, int n_inputs,
                      HalaMapperFn mapper, HalaReducerFn reducer,
                      void *ctx, HalaThreadPool *pool)
{
    if (!inputs || !mapper || !reducer || n_inputs <= 0) return NULL;

    MRMapTask *tasks = (MRMapTask *)malloc(sizeof(MRMapTask) * (size_t)n_inputs);
    if (!tasks) return NULL;

    /* Map phase: run mapper on each input in parallel */
    for (int i = 0; i < n_inputs; i++) {
        tasks[i].mapper = mapper;
        tasks[i].input  = inputs[i];
        tasks[i].ctx    = ctx;
        tasks[i].result = NULL;
        if (pool)
            hala_thread_pool_submit(pool, mr_map_worker, &tasks[i]);
        else
            mr_map_worker(&tasks[i]);
    }
    if (pool) hala_thread_pool_wait(pool);

    /* Reduce phase: sequential tree reduction */
    void *acc = tasks[0].result;
    for (int i = 1; i < n_inputs; i++)
        acc = reducer(acc, tasks[i].result, ctx);

    free(tasks);
    return acc;
}

/* ================================================================== */
/*  Self-Test Suite                                                     */
/* ================================================================== */

static double test_add(double a, double b) { return a + b; }
static double test_square(double x, void *ctx) { (void)ctx; return x * x; }

static void test_for_body(int start, int end, void *ctx) {
    double *arr = (double *)ctx;
    for (int i = start; i < end; i++)
        arr[i] = (double)i * (double)i;
}

typedef struct {
    double *arr;
    int     idx;
} WSTestCtx;

static void test_ws_task(void *arg) {
    WSTestCtx *c = (WSTestCtx *)arg;
    c->arr[c->idx] = (double)(c->idx * 10);
}

static void *test_mr_mapper(const void *input, void *ctx) {
    (void)ctx;
    int val = *(const int *)input;
    int *result = (int *)malloc(sizeof(int));
    if (result) *result = val * 2;
    return result;
}

static void *test_mr_reducer(const void *a, const void *b, void *ctx) {
    (void)ctx;
    int va = *(const int *)a;
    int vb = *(const int *)b;
    int *result = (int *)malloc(sizeof(int));
    if (result) *result = va + vb;
    free((void *)a);
    free((void *)b);
    return result;
}

void hala_parallel_run_tests(void) {
    printf("=== HaLa parallel module tests ===\n");
    printf("CPU count: %d\n", hala_cpu_count());

    HalaThreadPool *pool = hala_thread_pool_create(4);
    if (!pool) {
        printf("FAIL: could not create thread pool\n");
        return;
    }

    int pass = 0, fail = 0;

    /* Test: parallel_for */
    {
        double arr[100];
        memset(arr, 0, sizeof(arr));
        hala_parallel_for(0, 100, test_for_body, arr, pool);
        int ok = 1;
        for (int i = 0; i < 100; i++)
            if (fabs(arr[i] - (double)i * (double)i) > 1e-9) { ok = 0; break; }
        printf("parallel_for:        %s\n", ok ? "PASS" : "FAIL");
        ok ? pass++ : fail++;
    }

    /* Test: parallel_map */
    {
        double in[50], out[50];
        for (int i = 0; i < 50; i++) in[i] = (double)i;
        hala_parallel_map(in, 50, out, test_square, NULL, pool);
        int ok = 1;
        for (int i = 0; i < 50; i++)
            if (fabs(out[i] - (double)i * (double)i) > 1e-9) { ok = 0; break; }
        printf("parallel_map:        %s\n", ok ? "PASS" : "FAIL");
        ok ? pass++ : fail++;
    }

    /* Test: parallel_reduce */
    {
        double arr[1000];
        for (int i = 0; i < 1000; i++) arr[i] = (double)i;
        double result = hala_parallel_reduce(arr, 1000, 0.0, test_add, pool);
        double expected = 999.0 * 1000.0 / 2.0;
        int ok = fabs(result - expected) < 1e-6;
        printf("parallel_reduce:     %s (got %.0f, expected %.0f)\n",
               ok ? "PASS" : "FAIL", result, expected);
        ok ? pass++ : fail++;
    }

    /* Test: parallel_prefix_sum */
    {
        double in[50], out[50];
        for (int i = 0; i < 50; i++) in[i] = 1.0;
        hala_parallel_prefix_sum(in, 50, out, pool);
        int ok = 1;
        for (int i = 0; i < 50; i++)
            if (fabs(out[i] - (double)(i + 1)) > 1e-9) { ok = 0; break; }
        printf("parallel_prefix_sum: %s\n", ok ? "PASS" : "FAIL");
        ok ? pass++ : fail++;
    }

    /* Test: parallel_sort_double */
    {
        double arr[200];
        for (int i = 0; i < 200; i++) arr[i] = (double)(200 - i);
        hala_parallel_sort_double(arr, 200, pool);
        int ok = 1;
        for (int i = 1; i < 200; i++)
            if (arr[i] < arr[i - 1]) { ok = 0; break; }
        printf("parallel_sort_double:%s\n", ok ? "PASS" : "FAIL");
        ok ? pass++ : fail++;
    }

    /* Test: parallel_sort_int */
    {
        int arr[200];
        for (int i = 0; i < 200; i++) arr[i] = 200 - i;
        hala_parallel_sort_int(arr, 200, pool);
        int ok = 1;
        for (int i = 1; i < 200; i++)
            if (arr[i] < arr[i - 1]) { ok = 0; break; }
        printf("parallel_sort_int:   %s\n", ok ? "PASS" : "FAIL");
        ok ? pass++ : fail++;
    }

    /* Test: parallel_matmul */
    {
        /* 4x3 * 3x2 = 4x2 */
        double A[12], B[6], C[8];
        for (int i = 0; i < 12; i++) A[i] = (double)(i + 1);
        for (int i = 0; i < 6; i++)  B[i] = (double)(i + 1);
        hala_parallel_matmul(A, B, C, 4, 2, 3, pool);
        /* C[0][0] = 1*1+2*3+3*5 = 22, C[0][1] = 1*2+2*4+3*6 = 28 */
        int ok = (fabs(C[0] - 22.0) < 1e-9 && fabs(C[1] - 28.0) < 1e-9);
        printf("parallel_matmul:     %s\n", ok ? "PASS" : "FAIL");
        ok ? pass++ : fail++;
    }

    /* Test: work-stealing scheduler */
    {
        HalaWorkStealer *ws = hala_ws_create(4);
        if (ws) {
            double ws_arr[20];
            memset(ws_arr, 0, sizeof(ws_arr));
            WSTestCtx ws_ctxs[20];
            for (int i = 0; i < 20; i++) {
                ws_ctxs[i].arr = ws_arr;
                ws_ctxs[i].idx = i;
            }
            for (int i = 0; i < 20; i++)
                hala_ws_submit(ws, test_ws_task, &ws_ctxs[i], 0);
            hala_ws_wait(ws);

            int ok = 1;
            for (int i = 0; i < 20; i++)
                if (fabs(ws_arr[i] - (double)(i * 10)) > 1e-9) { ok = 0; break; }
            printf("work_stealing:       %s\n", ok ? "PASS" : "FAIL");
            ok ? pass++ : fail++;
            hala_ws_destroy(ws);
        } else {
            printf("work_stealing:       FAIL (create failed)\n");
            fail++;
        }
    }

    /* Test: mapreduce */
    {
        int vals[5] = {1, 2, 3, 4, 5};
        const void *inputs[5];
        for (int i = 0; i < 5; i++) inputs[i] = &vals[i];

        void *result = hala_mapreduce(inputs, 5, test_mr_mapper,
                                       test_mr_reducer, NULL, pool);
        int ok = 0;
        if (result) {
            /* mapper doubles: 2+4+6+8+10 = 30 */
            ok = (*(int *)result == 30);
            printf("mapreduce:           %s (got %d, expected 30)\n",
                   ok ? "PASS" : "FAIL", *(int *)result);
            free(result);
        } else {
            printf("mapreduce:           FAIL (null result)\n");
        }
        ok ? pass++ : fail++;
    }

    hala_thread_pool_destroy(pool);
    printf("=== Results: %d passed, %d failed ===\n", pass, fail);
}
