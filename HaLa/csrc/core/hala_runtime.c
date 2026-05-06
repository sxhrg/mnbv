/**
 * hala_runtime.c - HaLa Unified Runtime & Error Model Implementation
 *
 * Document: HaLa-PLAN-02, Topic 01
 * Thread safety: All global state protected by atomics or TLS.
 * Platform: Windows-first, POSIX fallback.
 */
#define HALA_BUILDING
#include "hala_runtime.h"
#include "hala_abi.h"
#include "hala_mempool.h"
#include "hala_memory.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#ifdef HALA_WINDOWS
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
#else
    #include <pthread.h>
    #include <unistd.h>
    #include <sys/time.h>
#endif

/* ================================================================
 *  Internal globals
 * ================================================================ */

static volatile int32_t g_runtime_initialized = 0;
static int64_t          g_init_time_us = 0;
static volatile int32_t g_context_id_counter = 0;
static volatile int32_t g_active_context_count = 0;
static volatile int32_t g_total_contexts_created = 0;
static volatile int32_t g_active_cancel_tokens = 0;
static volatile int32_t g_cancelled_count = 0;
static volatile int32_t g_object_id_counter = 0;

/* Thread-local context stack */
HALA_THREAD_LOCAL hala_context_t* tls_context_stack = NULL;
HALA_THREAD_LOCAL hala_context_t* tls_default_ctx   = NULL;

/* ================================================================
 *  10. Time Utilities
 * ================================================================ */

HALA_EXPORT int64_t hala_time_now_us(void) {
#ifdef HALA_WINDOWS
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    int64_t t = ((int64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    t -= 116444736000000000LL;
    return t / 10;
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (int64_t)tv.tv_sec * 1000000LL + tv.tv_usec;
#endif
}

HALA_EXPORT int64_t hala_time_monotonic_us(void) {
#ifdef HALA_WINDOWS
    static int64_t freq = 0;
    if (freq == 0) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        freq = f.QuadPart;
    }
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (int64_t)(counter.QuadPart * 1000000LL / freq);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000LL + ts.tv_nsec / 1000;
#endif
}

static uint32_t get_current_thread_id(void) {
#ifdef HALA_WINDOWS
    return (uint32_t)GetCurrentThreadId();
#else
    return (uint32_t)(uintptr_t)pthread_self();
#endif
}

/* ================================================================
 *  1. Status & Domain Name Tables
 * ================================================================ */

HALA_EXPORT const char* hala_status_name(hala_status_t status) {
    switch (status) {
        case HALA_OK:                  return "OK";
        case HALA_ERR_NULL_PTR:        return "NULL_PTR";
        case HALA_ERR_ALLOC:           return "ALLOC";
        case HALA_ERR_SHAPE:           return "SHAPE";
        case HALA_ERR_DTYPE:           return "DTYPE";
        case HALA_ERR_INDEX:           return "INDEX";
        case HALA_ERR_SINGULAR:        return "SINGULAR";
        case HALA_ERR_CONVERGENCE:     return "CONVERGENCE";
        case HALA_ERR_INVALID_ARG:     return "INVALID_ARG";
        case HALA_ERR_NOT_IMPLEMENTED: return "NOT_IMPLEMENTED";
        case HALA_ERR_CANCELLED:       return "CANCELLED";
        case HALA_ERR_TIMEOUT:         return "TIMEOUT";
        case HALA_ERR_OVERFLOW:        return "OVERFLOW";
        case HALA_ERR_UNDERFLOW:       return "UNDERFLOW";
        case HALA_ERR_IO:              return "IO";
        case HALA_ERR_PERMISSION:      return "PERMISSION";
        case HALA_ERR_STATE:           return "STATE";
        case HALA_ERR_UNSUPPORTED:     return "UNSUPPORTED";
        case HALA_ERR_INTERNAL:        return "INTERNAL";
        case HALA_ERR_RESOURCE:        return "RESOURCE";
        case HALA_ERR_ABI:             return "ABI";
        case HALA_ERR_PLUGIN:          return "PLUGIN";
        case HALA_ERR_FORMAT:          return "FORMAT";
        case HALA_ERR_DEVICE:          return "DEVICE";
        case HALA_ERR_NUMERICAL:       return "NUMERICAL";
        default:                       return "UNKNOWN";
    }
}

HALA_EXPORT const char* hala_domain_name(hala_error_domain_t domain) {
    switch (domain) {
        case HALA_DOMAIN_CORE:      return "core";
        case HALA_DOMAIN_NUMERIC:   return "numeric";
        case HALA_DOMAIN_LINALG:    return "linalg";
        case HALA_DOMAIN_SPARSE:    return "sparse";
        case HALA_DOMAIN_OPTIM:     return "optim";
        case HALA_DOMAIN_STATS:     return "stats";
        case HALA_DOMAIN_SIGNAL:    return "signal";
        case HALA_DOMAIN_IMAGE:     return "image";
        case HALA_DOMAIN_ODE:       return "ode";
        case HALA_DOMAIN_GRAPH:     return "graph";
        case HALA_DOMAIN_IO:        return "io";
        case HALA_DOMAIN_SCHED:     return "sched";
        case HALA_DOMAIN_SIMD:      return "simd";
        case HALA_DOMAIN_GPU:       return "gpu";
        case HALA_DOMAIN_SYMBOL:    return "symbol";
        case HALA_DOMAIN_BIND:      return "bind";
        case HALA_DOMAIN_FEM:       return "fem";
        case HALA_DOMAIN_CFD:       return "cfd";
        case HALA_DOMAIN_EM:        return "em";
        case HALA_DOMAIN_CIRCUIT:   return "circuit";
        case HALA_DOMAIN_ROBOT:     return "robot";
        case HALA_DOMAIN_GIS:       return "gis";
        case HALA_DOMAIN_FINANCE:   return "finance";
        case HALA_DOMAIN_GRAPHMINE: return "graphmine";
        case HALA_DOMAIN_TEXT:      return "text";
        case HALA_DOMAIN_BIO:       return "bio";
        case HALA_DOMAIN_PARALLEL:  return "parallel";
        case HALA_DOMAIN_QUANTUM:   return "quantum";
        case HALA_DOMAIN_USER:      return "user";
        default:                    return "unknown";
    }
}

/* ================================================================
 *  2. Error Object
 * ================================================================ */

HALA_EXPORT hala_error_t* hala_error_create(
    hala_error_domain_t domain,
    hala_status_t       status,
    const char*         message,
    const char*         file,
    int                 line,
    const char*         func)
{
    hala_error_t* err = (hala_error_t*)hala_calloc(1, sizeof(hala_error_t));
    if (!err) return NULL;

    err->domain = domain;
    err->status = status;
    if (message) {
        strncpy(err->message, message, HALA_ERROR_MSG_MAX - 1);
        err->message[HALA_ERROR_MSG_MAX - 1] = '\0';
    }
    err->location.file = file;
    err->location.line = line;
    err->location.func = func;
    err->cause = NULL;
    err->chain_depth = 0;
    err->timestamp_us = hala_time_now_us();

    return err;
}

HALA_EXPORT hala_error_t* hala_error_createf(
    hala_error_domain_t domain,
    hala_status_t       status,
    const char*         file,
    int                 line,
    const char*         func,
    const char*         fmt, ...)
{
    hala_error_t* err = (hala_error_t*)hala_calloc(1, sizeof(hala_error_t));
    if (!err) return NULL;

    err->domain = domain;
    err->status = status;
    if (fmt) {
        va_list args;
        va_start(args, fmt);
        vsnprintf(err->message, HALA_ERROR_MSG_MAX, fmt, args);
        va_end(args);
    }
    err->location.file = file;
    err->location.line = line;
    err->location.func = func;
    err->cause = NULL;
    err->chain_depth = 0;
    err->timestamp_us = hala_time_now_us();

    return err;
}

HALA_EXPORT hala_error_t* hala_error_wrap(
    hala_error_t*       cause,
    hala_error_domain_t domain,
    hala_status_t       status,
    const char*         message,
    const char*         file,
    int                 line,
    const char*         func)
{
    if (cause && cause->chain_depth >= HALA_ERROR_CHAIN_MAX - 1) {
        hala_error_t* err = hala_error_create(domain, status, message,
                                               file, line, func);
        hala_error_destroy(cause);
        return err;
    }

    hala_error_t* err = hala_error_create(domain, status, message,
                                           file, line, func);
    if (!err) {
        hala_error_destroy(cause);
        return NULL;
    }

    err->cause = cause;
    err->chain_depth = cause ? cause->chain_depth + 1 : 0;
    return err;
}

HALA_EXPORT void hala_error_destroy(hala_error_t* err) {
    while (err) {
        hala_error_t* cause = err->cause;
        hala_free(err);
        err = cause;
    }
}

HALA_EXPORT int hala_error_format(
    const hala_error_t* err,
    char*               buf,
    size_t              buf_size)
{
    if (!err) {
        if (buf && buf_size > 0) buf[0] = '\0';
        return 0;
    }

    int total = 0;
    int depth = 0;
    const hala_error_t* e = err;

    while (e) {
        int n;
        size_t remaining = buf_size > (size_t)total ? buf_size - total : 0;
        if (depth == 0) {
            n = snprintf(buf + total, remaining,
                "[%s:%s] %s (%s:%d in %s)\n",
                hala_domain_name(e->domain),
                hala_status_name(e->status),
                e->message,
                e->location.file ? e->location.file : "?",
                e->location.line,
                e->location.func ? e->location.func : "?");
        } else {
            n = snprintf(buf + total, remaining,
                "  caused by: [%s:%s] %s (%s:%d in %s)\n",
                hala_domain_name(e->domain),
                hala_status_name(e->status),
                e->message,
                e->location.file ? e->location.file : "?",
                e->location.line,
                e->location.func ? e->location.func : "?");
        }
        if (n > 0) total += n;
        e = e->cause;
        depth++;
    }

    return total;
}

HALA_EXPORT void hala_error_fprint(const hala_error_t* err) {
    if (!err) return;
    char buf[2048];
    hala_error_format(err, buf, sizeof(buf));
    fprintf(stderr, "%s", buf);
}

/* ================================================================
 *  3. Cancel Token
 * ================================================================ */

HALA_EXPORT hala_cancel_token_t* hala_cancel_token_create(void) {
    hala_cancel_token_t* token = (hala_cancel_token_t*)hala_calloc(
        1, sizeof(hala_cancel_token_t));
    if (!token) return NULL;

    token->cancelled = 0;
    token->ref_count = 1;
    token->cb_count = 0;
    token->cancel_time_us = 0;
    token->reason[0] = '\0';

    HALA_ATOMIC_INC(&g_active_cancel_tokens);
    return token;
}

HALA_EXPORT hala_cancel_token_t* hala_cancel_token_ref(
    hala_cancel_token_t* token)
{
    if (token) {
        HALA_ATOMIC_INC(&token->ref_count);
    }
    return token;
}

HALA_EXPORT void hala_cancel_token_unref(hala_cancel_token_t* token) {
    if (!token) return;
    int32_t rc = HALA_ATOMIC_DEC(&token->ref_count);
    if (rc <= 0) {
        HALA_ATOMIC_DEC(&g_active_cancel_tokens);
        hala_free(token);
    }
}

HALA_EXPORT void hala_cancel_token_cancel(
    hala_cancel_token_t* token,
    const char*          reason)
{
    if (!token) return;

#ifdef HALA_MSVC
    long prev = _InterlockedCompareExchange(
        (long volatile*)&token->cancelled, 1, 0);
    if (prev != 0) return;
#else
    int32_t expected = 0;
    if (!__atomic_compare_exchange_n(&token->cancelled, &expected, 1,
                                      0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
        return;
#endif

    token->cancel_time_us = hala_time_now_us();
    if (reason) {
        strncpy(token->reason, reason, sizeof(token->reason) - 1);
        token->reason[sizeof(token->reason) - 1] = '\0';
    }

    HALA_ATOMIC_INC(&g_cancelled_count);

    for (int32_t i = 0; i < token->cb_count; i++) {
        if (token->callbacks[i]) {
            token->callbacks[i](token->cb_userdata[i]);
        }
    }
}

HALA_EXPORT bool hala_cancel_token_is_cancelled(
    const hala_cancel_token_t* token)
{
    if (!token) return false;
    return HALA_ATOMIC_LOAD(&token->cancelled) != 0;
}

HALA_EXPORT int hala_cancel_token_on_cancel(
    hala_cancel_token_t*    token,
    hala_cancel_callback_fn callback,
    void*                   user_data)
{
    if (!token || !callback) return -1;
    if (token->cb_count >= HALA_CANCEL_CB_MAX) return -1;

    int32_t idx = token->cb_count++;
    token->callbacks[idx] = callback;
    token->cb_userdata[idx] = user_data;

    if (hala_cancel_token_is_cancelled(token)) {
        callback(user_data);
    }

    return 0;
}

HALA_EXPORT hala_status_t hala_cancel_token_check(
    const hala_cancel_token_t* token)
{
    if (token && hala_cancel_token_is_cancelled(token))
        return HALA_ERR_CANCELLED;
    return HALA_OK;
}

/* ================================================================
 *  4. Warning Set
 * ================================================================ */

HALA_EXPORT hala_warning_set_t* hala_warning_set_create(void) {
    hala_warning_set_t* ws = (hala_warning_set_t*)hala_calloc(
        1, sizeof(hala_warning_set_t));
    if (!ws) return NULL;
    ws->min_level = HALA_WARN_INFO;
    return ws;
}

HALA_EXPORT void hala_warning_set_destroy(hala_warning_set_t* ws) {
    if (ws) hala_free(ws);
}

HALA_EXPORT void hala_warning_set_push(
    hala_warning_set_t*  ws,
    hala_warning_level_t level,
    hala_error_domain_t  domain,
    int32_t              code,
    const char*          message,
    const char*          file,
    int                  line)
{
    if (!ws) return;
    if (level < ws->min_level) return;

    int32_t idx = ws->head % HALA_WARNING_SET_CAPACITY;
    hala_warning_entry_t* entry = &ws->entries[idx];

    entry->level = level;
    entry->domain = domain;
    entry->code = code;
    if (message) {
        strncpy(entry->message, message, HALA_ERROR_MSG_MAX - 1);
        entry->message[HALA_ERROR_MSG_MAX - 1] = '\0';
    } else {
        entry->message[0] = '\0';
    }
    entry->file = file;
    entry->line = line;
    entry->timestamp_us = hala_time_now_us();

    ws->head++;
    ws->count++;
    if (ws->count > HALA_WARNING_SET_CAPACITY) {
        ws->overflow_count++;
    }
}

HALA_EXPORT void hala_warning_set_pushf(
    hala_warning_set_t*  ws,
    hala_warning_level_t level,
    hala_error_domain_t  domain,
    int32_t              code,
    const char*          file,
    int                  line,
    const char*          fmt, ...)
{
    if (!ws) return;
    if (level < ws->min_level) return;

    char msg[HALA_ERROR_MSG_MAX];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    hala_warning_set_push(ws, level, domain, code, msg, file, line);
}

HALA_EXPORT int32_t hala_warning_set_stored_count(
    const hala_warning_set_t* ws)
{
    if (!ws) return 0;
    return ws->count < HALA_WARNING_SET_CAPACITY
        ? ws->count : HALA_WARNING_SET_CAPACITY;
}

HALA_EXPORT int32_t hala_warning_set_total_count(
    const hala_warning_set_t* ws)
{
    return ws ? ws->count : 0;
}

HALA_EXPORT int32_t hala_warning_set_overflow_count(
    const hala_warning_set_t* ws)
{
    return ws ? ws->overflow_count : 0;
}

HALA_EXPORT const hala_warning_entry_t* hala_warning_set_get(
    const hala_warning_set_t* ws,
    int32_t                   index)
{
    if (!ws) return NULL;
    int32_t stored = hala_warning_set_stored_count(ws);
    if (index < 0 || index >= stored) return NULL;

    int32_t real_idx = (ws->head - stored + index) % HALA_WARNING_SET_CAPACITY;
    if (real_idx < 0) real_idx += HALA_WARNING_SET_CAPACITY;
    return &ws->entries[real_idx];
}

HALA_EXPORT void hala_warning_set_clear(hala_warning_set_t* ws) {
    if (!ws) return;
    ws->head = 0;
    ws->count = 0;
    ws->overflow_count = 0;
}

HALA_EXPORT void hala_warning_set_set_min_level(
    hala_warning_set_t*  ws,
    hala_warning_level_t level)
{
    if (ws) ws->min_level = level;
}

HALA_EXPORT void hala_warning_set_fprint(const hala_warning_set_t* ws) {
    if (!ws) return;
    int32_t stored = hala_warning_set_stored_count(ws);
    if (stored == 0) {
        fprintf(stderr, "[HaLa] No warnings.\n");
        return;
    }

    static const char* level_names[] = {
        "INFO", "LOW", "MEDIUM", "HIGH", "CRITICAL"
    };

    fprintf(stderr, "[HaLa] %d warnings (%d overflow):\n",
            ws->count, ws->overflow_count);
    for (int32_t i = 0; i < stored; i++) {
        const hala_warning_entry_t* e = hala_warning_set_get(ws, i);
        if (!e) continue;
        const char* lvl = (e->level >= 0 && e->level <= 4)
            ? level_names[e->level] : "?";
        fprintf(stderr, "  [%s/%s] %s (%s:%d)\n",
                lvl, hala_domain_name(e->domain),
                e->message,
                e->file ? e->file : "?",
                e->line);
    }
}

/* ================================================================
 *  5. Crash Evidence
 * ================================================================ */

HALA_EXPORT void hala_crash_evidence_capture(
    hala_crash_evidence_t* ev,
    const char*            trigger_msg)
{
    if (!ev) return;
    memset(ev, 0, sizeof(*ev));

    ev->thread_id = get_current_thread_id();
    ev->timestamp_us = hala_time_now_us();

    if (trigger_msg) {
        strncpy(ev->trigger_msg, trigger_msg, HALA_ERROR_MSG_MAX - 1);
        ev->trigger_msg[HALA_ERROR_MSG_MAX - 1] = '\0';
    }

    /* Stack trace */
#ifdef HALA_WINDOWS
    ev->stack_depth = (int32_t)CaptureStackBackTrace(
        0, HALA_CRASH_STACK_MAX, ev->stack_frames, NULL);
#else
    /* POSIX: backtrace() if available */
    #if defined(__GLIBC__)
    #include <execinfo.h>
    ev->stack_depth = backtrace(ev->stack_frames, HALA_CRASH_STACK_MAX);
    #else
    ev->stack_depth = 0;
    #endif
#endif

    /* Memory snapshot */
    hala_mem_stats_t ms = hala_mem_get_stats();
    ev->mem_alloc_count = ms.alloc_count;
    ev->mem_free_count = ms.free_count;
    ev->mem_bytes_allocated = ms.bytes_allocated;
    ev->mem_peak_bytes = ms.peak_bytes;
    {
        hala_frag_stats_t mem_stats;
        memset(&mem_stats, 0, sizeof(mem_stats));
        hala_mempool_capture_global_stats(&mem_stats);
        ev->mem_page_pool_total_pages = (int64_t)mem_stats.page_pool_total_pages;
        ev->mem_page_pool_active_pages = (int64_t)mem_stats.page_pool_active_pages;
        ev->mem_page_pool_cached_pages = (int64_t)mem_stats.page_pool_cached_pages;
        ev->mem_page_pool_total_bytes = (int64_t)mem_stats.page_pool_total_bytes;
        ev->mem_obj_pool_count = (int64_t)mem_stats.obj_pool_count;
        ev->mem_obj_pool_total_objects = (int64_t)mem_stats.obj_pool_total_objects;
        ev->mem_obj_pool_active_objects = (int64_t)mem_stats.obj_pool_active_objects;
        ev->mem_obj_pool_total_bytes = (int64_t)mem_stats.obj_pool_total_bytes;
        ev->mem_lease_active_count = (int64_t)mem_stats.lease_active_count;
        ev->mem_lease_total_bytes = (int64_t)mem_stats.lease_total_bytes;
        ev->mem_device_registered_backend_count = (int64_t)mem_stats.device_registered_backend_count;
        ev->mem_device_draining_backend_count = (int64_t)mem_stats.device_draining_backend_count;
        ev->mem_device_host_native_buffer_count = (int64_t)mem_stats.device_host_native_buffer_count;
        ev->mem_device_host_native_buffer_bytes = (int64_t)mem_stats.device_host_native_buffer_bytes;
        ev->mem_device_backend_native_buffer_count = (int64_t)mem_stats.device_backend_native_buffer_count;
        ev->mem_device_backend_native_buffer_bytes = (int64_t)mem_stats.device_backend_native_buffer_bytes;
        ev->mem_device_staging_fallback_buffer_count = (int64_t)mem_stats.device_staging_fallback_buffer_count;
        ev->mem_device_staging_fallback_buffer_bytes = (int64_t)mem_stats.device_staging_fallback_buffer_bytes;
        ev->mem_leak_count = (int64_t)mem_stats.leak_count;
        ev->mem_leak_bytes = (int64_t)mem_stats.leak_bytes;
        ev->mem_fragmentation_ratio = mem_stats.fragmentation_ratio;
    }

    /* Last error from current context */
    hala_context_t* ctx = tls_context_stack ? tls_context_stack : tls_default_ctx;
    if (ctx && ctx->last_error) {
        ev->last_error_domain = ctx->last_error->domain;
        ev->last_error_status = ctx->last_error->status;
        strncpy(ev->last_error_msg, ctx->last_error->message,
                HALA_ERROR_MSG_MAX - 1);
        ev->last_error_msg[HALA_ERROR_MSG_MAX - 1] = '\0';
    }
}

HALA_EXPORT int hala_crash_evidence_format(
    const hala_crash_evidence_t* ev,
    char*                        buf,
    size_t                       buf_size)
{
    if (!ev || !buf || buf_size == 0) return 0;

    int n = snprintf(buf, buf_size,
        "=== HaLa Crash Evidence ===\n"
        "Thread:    %u\n"
        "Trigger:   %s\n"
        "Memory:    alloc=%lld free=%lld current=%lld peak=%lld\n"
        "Pools:     pages=%lld active=%lld cached=%lld obj=%lld active_obj=%lld\n"
        "Leases:    active=%lld bytes=%lld leaks=%lld leak_bytes=%lld frag=%.1f%%\n"
        "Device:    reg=%lld draining=%lld host=%lld/%lld native=%lld/%lld staging=%lld/%lld\n"
        "Stack frames: %d\n",
        ev->thread_id,
        ev->trigger_msg,
        (long long)ev->mem_alloc_count,
        (long long)ev->mem_free_count,
        (long long)ev->mem_bytes_allocated,
        (long long)ev->mem_peak_bytes,
        (long long)ev->mem_page_pool_total_pages,
        (long long)ev->mem_page_pool_active_pages,
        (long long)ev->mem_page_pool_cached_pages,
        (long long)ev->mem_obj_pool_count,
        (long long)ev->mem_obj_pool_active_objects,
        (long long)ev->mem_lease_active_count,
        (long long)ev->mem_lease_total_bytes,
        (long long)ev->mem_leak_count,
        (long long)ev->mem_leak_bytes,
        ev->mem_fragmentation_ratio * 100.0,
        (long long)ev->mem_device_registered_backend_count,
        (long long)ev->mem_device_draining_backend_count,
        (long long)ev->mem_device_host_native_buffer_count,
        (long long)ev->mem_device_host_native_buffer_bytes,
        (long long)ev->mem_device_backend_native_buffer_count,
        (long long)ev->mem_device_backend_native_buffer_bytes,
        (long long)ev->mem_device_staging_fallback_buffer_count,
        (long long)ev->mem_device_staging_fallback_buffer_bytes,
        ev->stack_depth);

    if (n < 0) return 0;
    int total = n;

    /* Stack addresses */
    for (int32_t i = 0; i < ev->stack_depth && (size_t)total < buf_size; i++) {
        n = snprintf(buf + total, buf_size - total,
            "  [%2d] %p\n", i, ev->stack_frames[i]);
        if (n > 0) total += n;
    }

    /* Last error */
    if (ev->last_error_status != HALA_OK && (size_t)total < buf_size) {
        n = snprintf(buf + total, buf_size - total,
            "Last error: [%s:%s] %s\n",
            hala_domain_name(ev->last_error_domain),
            hala_status_name(ev->last_error_status),
            ev->last_error_msg);
        if (n > 0) total += n;
    }

    return total;
}

HALA_EXPORT void hala_crash_evidence_dump(
    const hala_crash_evidence_t* ev,
    const char*                  path)
{
    if (!ev) return;

    char buf[4096];
    hala_crash_evidence_format(ev, buf, sizeof(buf));

    if (path) {
        FILE* f = fopen(path, "w");
        if (f) {
            fputs(buf, f);
            fclose(f);
        } else {
            fprintf(stderr, "[HaLa] Cannot write crash evidence to %s\n", path);
            fputs(buf, stderr);
        }
    } else {
        fputs(buf, stderr);
    }
}

/* ================================================================
 *  6. Diagnostic Snapshot
 * ================================================================ */

HALA_EXPORT void hala_diagnostic_snapshot_capture(
    hala_diagnostic_snapshot_t* snap)
{
    if (!snap) return;
    memset(snap, 0, sizeof(*snap));

    snap->timestamp_us = hala_time_now_us();

    /* Memory */
    hala_mem_stats_t ms = hala_mem_get_stats();
    snap->mem_alloc_count = ms.alloc_count;
    snap->mem_free_count = ms.free_count;
    snap->mem_bytes_current = ms.bytes_allocated;
    snap->mem_peak_bytes = ms.peak_bytes;
    {
        hala_frag_stats_t mem_stats;
        memset(&mem_stats, 0, sizeof(mem_stats));
        hala_mempool_capture_global_stats(&mem_stats);
        snap->mem_page_pool_total_pages = (int64_t)mem_stats.page_pool_total_pages;
        snap->mem_page_pool_active_pages = (int64_t)mem_stats.page_pool_active_pages;
        snap->mem_page_pool_cached_pages = (int64_t)mem_stats.page_pool_cached_pages;
        snap->mem_page_pool_total_bytes = (int64_t)mem_stats.page_pool_total_bytes;
        snap->mem_obj_pool_count = (int64_t)mem_stats.obj_pool_count;
        snap->mem_obj_pool_total_objects = (int64_t)mem_stats.obj_pool_total_objects;
        snap->mem_obj_pool_active_objects = (int64_t)mem_stats.obj_pool_active_objects;
        snap->mem_obj_pool_total_bytes = (int64_t)mem_stats.obj_pool_total_bytes;
        snap->mem_lease_active_count = (int64_t)mem_stats.lease_active_count;
        snap->mem_lease_total_bytes = (int64_t)mem_stats.lease_total_bytes;
        snap->mem_device_registered_backend_count = (int64_t)mem_stats.device_registered_backend_count;
        snap->mem_device_draining_backend_count = (int64_t)mem_stats.device_draining_backend_count;
        snap->mem_device_host_native_buffer_count = (int64_t)mem_stats.device_host_native_buffer_count;
        snap->mem_device_host_native_buffer_bytes = (int64_t)mem_stats.device_host_native_buffer_bytes;
        snap->mem_device_backend_native_buffer_count = (int64_t)mem_stats.device_backend_native_buffer_count;
        snap->mem_device_backend_native_buffer_bytes = (int64_t)mem_stats.device_backend_native_buffer_bytes;
        snap->mem_device_staging_fallback_buffer_count = (int64_t)mem_stats.device_staging_fallback_buffer_count;
        snap->mem_device_staging_fallback_buffer_bytes = (int64_t)mem_stats.device_staging_fallback_buffer_bytes;
        snap->mem_leak_count = (int64_t)mem_stats.leak_count;
        snap->mem_leak_bytes = (int64_t)mem_stats.leak_bytes;
        snap->mem_fragmentation_ratio = mem_stats.fragmentation_ratio;
    }

    /* Contexts */
    snap->active_context_count = HALA_ATOMIC_LOAD(&g_active_context_count);
    snap->total_contexts_created = HALA_ATOMIC_LOAD(&g_total_contexts_created);

    /* Cancel tokens */
    snap->active_cancel_tokens = HALA_ATOMIC_LOAD(&g_active_cancel_tokens);
    snap->cancelled_count = HALA_ATOMIC_LOAD(&g_cancelled_count);

    /* Warnings from current context */
    hala_context_t* ctx = tls_context_stack ? tls_context_stack : tls_default_ctx;
    if (ctx && ctx->warnings) {
        snap->total_warnings = ctx->warnings->count;
        int32_t stored = hala_warning_set_stored_count(ctx->warnings);
        for (int32_t i = 0; i < stored; i++) {
            const hala_warning_entry_t* e = hala_warning_set_get(ctx->warnings, i);
            if (e && e->level >= 0 && e->level <= 4) {
                snap->warnings_by_level[e->level]++;
            }
        }
    }

    /* Uptime */
    if (g_init_time_us > 0) {
        snap->uptime_us = hala_time_monotonic_us() - g_init_time_us;
    }
}

HALA_EXPORT int hala_diagnostic_snapshot_format(
    const hala_diagnostic_snapshot_t* snap,
    char*                             buf,
    size_t                            buf_size)
{
    if (!snap || !buf || buf_size == 0) return 0;

    return snprintf(buf, buf_size,
        "=== HaLa Diagnostic Snapshot ===\n"
        "Uptime:     %.3f s\n"
        "Memory:     alloc=%lld free=%lld current=%lld peak=%lld\n"
        "Topic03:    pages=%lld active=%lld cached=%lld obj=%lld active_obj=%lld\n"
        "Topic03+:   lease=%lld lease_bytes=%lld leaks=%lld leak_bytes=%lld frag=%.1f%%\n"
        "Device:     reg=%lld draining=%lld host=%lld/%lld native=%lld/%lld staging=%lld/%lld\n"
        "Contexts:   active=%d total=%d\n"
        "Warnings:   total=%d [I=%d L=%d M=%d H=%d C=%d]\n"
        "Cancels:    active_tokens=%d cancelled=%d\n",
        snap->uptime_us / 1000000.0,
        (long long)snap->mem_alloc_count,
        (long long)snap->mem_free_count,
        (long long)snap->mem_bytes_current,
        (long long)snap->mem_peak_bytes,
        (long long)snap->mem_page_pool_total_pages,
        (long long)snap->mem_page_pool_active_pages,
        (long long)snap->mem_page_pool_cached_pages,
        (long long)snap->mem_obj_pool_count,
        (long long)snap->mem_obj_pool_active_objects,
        (long long)snap->mem_lease_active_count,
        (long long)snap->mem_lease_total_bytes,
        (long long)snap->mem_leak_count,
        (long long)snap->mem_leak_bytes,
        snap->mem_fragmentation_ratio * 100.0,
        (long long)snap->mem_device_registered_backend_count,
        (long long)snap->mem_device_draining_backend_count,
        (long long)snap->mem_device_host_native_buffer_count,
        (long long)snap->mem_device_host_native_buffer_bytes,
        (long long)snap->mem_device_backend_native_buffer_count,
        (long long)snap->mem_device_backend_native_buffer_bytes,
        (long long)snap->mem_device_staging_fallback_buffer_count,
        (long long)snap->mem_device_staging_fallback_buffer_bytes,
        snap->active_context_count,
        snap->total_contexts_created,
        snap->total_warnings,
        snap->warnings_by_level[0],
        snap->warnings_by_level[1],
        snap->warnings_by_level[2],
        snap->warnings_by_level[3],
        snap->warnings_by_level[4],
        snap->active_cancel_tokens,
        snap->cancelled_count);
}

HALA_EXPORT void hala_diagnostic_snapshot_fprint(
    const hala_diagnostic_snapshot_t* snap)
{
    if (!snap) return;
    char buf[1024];
    hala_diagnostic_snapshot_format(snap, buf, sizeof(buf));
    fputs(buf, stderr);
}

/* ================================================================
 *  7. Runtime Context
 * ================================================================ */

/** Ensure the thread-default context exists. */
static hala_context_t* ensure_default_context(void) {
    if (tls_default_ctx) return tls_default_ctx;

    hala_context_t* ctx = (hala_context_t*)hala_calloc(
        1, sizeof(hala_context_t));
    if (!ctx) return NULL;

    ctx->warnings = hala_warning_set_create();
    ctx->log_level = HALA_LOG_LEVEL_WARN;
    ctx->thread_id = get_current_thread_id();
    ctx->context_id = (uint32_t)HALA_ATOMIC_INC(&g_context_id_counter);
    ctx->scope_name = "thread-default";
    ctx->parent = NULL;

    HALA_ATOMIC_INC(&g_active_context_count);
    HALA_ATOMIC_INC(&g_total_contexts_created);

    tls_default_ctx = ctx;
    return ctx;
}

HALA_EXPORT hala_context_t* hala_context_create(const char* scope_name) {
    hala_context_t* ctx = (hala_context_t*)hala_calloc(
        1, sizeof(hala_context_t));
    if (!ctx) return NULL;

    ctx->warnings = hala_warning_set_create();
    ctx->log_level = HALA_LOG_LEVEL_WARN;
    ctx->thread_id = get_current_thread_id();
    ctx->context_id = (uint32_t)HALA_ATOMIC_INC(&g_context_id_counter);
    ctx->scope_name = scope_name ? scope_name : "unnamed";
    ctx->parent = NULL;

    HALA_ATOMIC_INC(&g_active_context_count);
    HALA_ATOMIC_INC(&g_total_contexts_created);

    return ctx;
}

HALA_EXPORT void hala_context_destroy(hala_context_t* ctx) {
    if (!ctx) return;

    /* Must not destroy a context that is still on the stack */
    if (ctx == tls_context_stack) return;
    if (ctx == tls_default_ctx) return;

    if (ctx->last_error) {
        hala_error_destroy(ctx->last_error);
        ctx->last_error = NULL;
    }
    if (ctx->warnings) {
        hala_warning_set_destroy(ctx->warnings);
        ctx->warnings = NULL;
    }
    if (ctx->cancel_token) {
        hala_cancel_token_unref(ctx->cancel_token);
        ctx->cancel_token = NULL;
    }

    HALA_ATOMIC_DEC(&g_active_context_count);
    hala_free(ctx);
}

HALA_EXPORT hala_context_t* hala_context_current(void) {
    if (tls_context_stack) return tls_context_stack;
    return ensure_default_context();
}

HALA_EXPORT void hala_context_push(hala_context_t* ctx) {
    if (!ctx) return;
    ctx->parent = tls_context_stack ? tls_context_stack : ensure_default_context();
    tls_context_stack = ctx;
}

HALA_EXPORT hala_context_t* hala_context_pop(void) {
    if (!tls_context_stack) return NULL;

    /* Don't pop the default context */
    if (tls_context_stack == tls_default_ctx) return NULL;

    hala_context_t* popped = tls_context_stack;
    tls_context_stack = popped->parent;
    popped->parent = NULL;

    /* If stack is now empty, point to default */
    if (!tls_context_stack) {
        tls_context_stack = NULL; /* will fall through to default */
    }

    return popped;
}

HALA_EXPORT void hala_context_set_error(hala_error_t* err) {
    hala_context_t* ctx = hala_context_current();
    if (!ctx) {
        hala_error_destroy(err);
        return;
    }
    if (ctx->last_error) {
        hala_error_destroy(ctx->last_error);
    }
    ctx->last_error = err;
    ctx->last_status = err ? err->status : HALA_OK;
}

HALA_EXPORT const hala_error_t* hala_context_get_error(void) {
    hala_context_t* ctx = hala_context_current();
    return ctx ? ctx->last_error : NULL;
}

HALA_EXPORT void hala_context_clear_error(void) {
    hala_context_t* ctx = hala_context_current();
    if (!ctx) return;
    if (ctx->last_error) {
        hala_error_destroy(ctx->last_error);
        ctx->last_error = NULL;
    }
    ctx->last_status = HALA_OK;
}

HALA_EXPORT hala_status_t hala_context_get_status(void) {
    hala_context_t* ctx = hala_context_current();
    return ctx ? ctx->last_status : HALA_OK;
}

HALA_EXPORT void hala_context_set_cancel_token(hala_cancel_token_t* token) {
    hala_context_t* ctx = hala_context_current();
    if (!ctx) return;

    /* Release old token */
    if (ctx->cancel_token) {
        hala_cancel_token_unref(ctx->cancel_token);
    }
    /* Acquire new token */
    ctx->cancel_token = token ? hala_cancel_token_ref(token) : NULL;
}

HALA_EXPORT void hala_context_set_log_level(hala_log_level_t level) {
    hala_context_t* ctx = hala_context_current();
    if (ctx) ctx->log_level = level;
}

HALA_EXPORT void hala_context_set_log_sink(
    hala_log_sink_fn sink,
    void*            user_data)
{
    hala_context_t* ctx = hala_context_current();
    if (!ctx) return;
    ctx->log_sink = sink;
    ctx->log_sink_data = user_data;
}

/* ================================================================
 *  8. Logging
 * ================================================================ */

static const char* log_level_str(hala_log_level_t level) {
    switch (level) {
        case HALA_LOG_LEVEL_TRACE: return "TRACE";
        case HALA_LOG_LEVEL_DEBUG: return "DEBUG";
        case HALA_LOG_LEVEL_INFO:  return "INFO";
        case HALA_LOG_LEVEL_WARN:  return "WARN";
        case HALA_LOG_LEVEL_ERROR: return "ERROR";
        case HALA_LOG_LEVEL_FATAL: return "FATAL";
        default:                   return "?";
    }
}

HALA_EXPORT void hala_runtime_logv(
    hala_log_level_t level,
    const char*      file,
    int              line,
    const char*      fmt,
    va_list          args)
{
    hala_context_t* ctx = hala_context_current();

    /* Filter by level */
    hala_log_level_t min_level = ctx ? ctx->log_level : HALA_LOG_LEVEL_WARN;
    if (level < min_level) return;

    char msg[1024];
    vsnprintf(msg, sizeof(msg), fmt, args);

    /* Route to custom sink or default stderr */
    if (ctx && ctx->log_sink) {
        ctx->log_sink(level, file, line, msg, ctx->log_sink_data);
    } else {
        /* Extract just the filename from path */
        const char* basename = file;
        if (file) {
            const char* p = file;
            while (*p) {
                if (*p == '/' || *p == '\\') basename = p + 1;
                p++;
            }
        }
        fprintf(stderr, "[HaLa/%s] %s (%s:%d)\n",
                log_level_str(level), msg,
                basename ? basename : "?", line);
    }
}

HALA_EXPORT void hala_runtime_log(
    hala_log_level_t level,
    const char*      file,
    int              line,
    const char*      fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    hala_runtime_logv(level, file, line, fmt, args);
    va_end(args);
}

/* ================================================================
 *  9. Runtime Lifecycle
 * ================================================================ */

HALA_EXPORT void hala_runtime_init(void) {
    if (g_runtime_initialized) return;

    g_init_time_us = hala_time_monotonic_us();
    g_context_id_counter = 0;
    g_active_context_count = 0;
    g_total_contexts_created = 0;
    g_active_cancel_tokens = 0;
    g_cancelled_count = 0;

    /* Ensure the calling thread has a default context */
    ensure_default_context();

    /* Initialize ABI subsystem */
    hala_abi_init();

    /* Initialize memory pool subsystem */
    hala_mempool_init();

    g_runtime_initialized = 1;
}

HALA_EXPORT void hala_runtime_shutdown(void) {
    if (!g_runtime_initialized) return;

    /* Shutdown ABI subsystem first */
    hala_abi_shutdown();

    /* Shutdown memory pool subsystem */
    hala_mempool_shutdown();

    /* Destroy thread-default context for this thread */
    if (tls_default_ctx) {
        /* Pop any remaining contexts */
        while (tls_context_stack && tls_context_stack != tls_default_ctx) {
            hala_context_t* popped = tls_context_stack;
            tls_context_stack = popped->parent;
            popped->parent = NULL;
            /* Don't destroy - user might still hold reference */
        }
        tls_context_stack = NULL;

        /* Destroy default context internals */
        if (tls_default_ctx->last_error) {
            hala_error_destroy(tls_default_ctx->last_error);
        }
        if (tls_default_ctx->warnings) {
            hala_warning_set_destroy(tls_default_ctx->warnings);
        }
        if (tls_default_ctx->cancel_token) {
            hala_cancel_token_unref(tls_default_ctx->cancel_token);
        }
        hala_free(tls_default_ctx);
        tls_default_ctx = NULL;
    }

    g_runtime_initialized = 0;
}

/* ================================================================
 *  11. Stable Object Identity & References
 * ================================================================ */

static void hala_copy_cstr(char* dst, size_t dst_size, const char* src) {
    size_t i = 0;
    if (!dst || dst_size == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    for (; i + 1 < dst_size && src[i] != '\0'; ++i) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

static int hala_ascii_icmp(const char* lhs, const char* rhs) {
    unsigned char a = 0;
    unsigned char b = 0;
    if (lhs == rhs) {
        return 0;
    }
    if (!lhs) {
        return -1;
    }
    if (!rhs) {
        return 1;
    }
    while (*lhs != '\0' && *rhs != '\0') {
        a = (unsigned char)tolower((unsigned char)*lhs);
        b = (unsigned char)tolower((unsigned char)*rhs);
        if (a != b) {
            return (int)a - (int)b;
        }
        ++lhs;
        ++rhs;
    }
    return (int)(unsigned char)*lhs - (int)(unsigned char)*rhs;
}

static char* hala_trim_left(char* text) {
    while (text && *text != '\0' && isspace((unsigned char)*text)) {
        ++text;
    }
    return text;
}

static void hala_trim_right(char* text) {
    size_t len = 0;
    if (!text) {
        return;
    }
    len = strlen(text);
    while (len > 0 && isspace((unsigned char)text[len - 1])) {
        text[len - 1] = '\0';
        --len;
    }
}

static int hala_parse_bool_text_ext(const char* text, bool* out_value) {
    if (!text || !out_value) {
        return 0;
    }
    if (hala_ascii_icmp(text, "1") == 0 ||
        hala_ascii_icmp(text, "true") == 0 ||
        hala_ascii_icmp(text, "yes") == 0 ||
        hala_ascii_icmp(text, "on") == 0)
    {
        *out_value = true;
        return 1;
    }
    if (hala_ascii_icmp(text, "0") == 0 ||
        hala_ascii_icmp(text, "false") == 0 ||
        hala_ascii_icmp(text, "no") == 0 ||
        hala_ascii_icmp(text, "off") == 0)
    {
        *out_value = false;
        return 1;
    }
    return 0;
}

static int hala_is_valid_key(const char* text, size_t max_size) {
    if (!text || text[0] == '\0') {
        return 0;
    }
    return strlen(text) < max_size;
}

HALA_EXPORT void hala_object_id_clear(hala_object_id_t* object_id) {
    if (!object_id) {
        return;
    }
    object_id->hi = 0u;
    object_id->lo = 0u;
}

HALA_EXPORT bool hala_object_id_is_nil(const hala_object_id_t* object_id) {
    return !object_id || (object_id->hi == 0u && object_id->lo == 0u);
}

HALA_EXPORT hala_object_id_t hala_object_id_generate(void) {
    hala_object_id_t object_id;
    uint64_t now_us = (uint64_t)hala_time_now_us();
    uint64_t mono_us = (uint64_t)hala_time_monotonic_us();
    uint64_t thread_id = (uint64_t)get_current_thread_id();
    uint64_t counter = (uint64_t)(uint32_t)HALA_ATOMIC_INC(&g_object_id_counter);

    object_id.hi = (now_us << 16) ^ (thread_id & 0xFFFFu);
    object_id.lo = (mono_us << 20) ^ (counter & 0xFFFFFu);
    if (object_id.hi == 0u && object_id.lo == 0u) {
        object_id.lo = counter ? counter : 1u;
    }
    return object_id;
}

HALA_EXPORT int hala_object_id_compare(
    const hala_object_id_t* lhs,
    const hala_object_id_t* rhs)
{
    if (lhs == rhs) {
        return 0;
    }
    if (!lhs) {
        return -1;
    }
    if (!rhs) {
        return 1;
    }
    if (lhs->hi < rhs->hi) {
        return -1;
    }
    if (lhs->hi > rhs->hi) {
        return 1;
    }
    if (lhs->lo < rhs->lo) {
        return -1;
    }
    if (lhs->lo > rhs->lo) {
        return 1;
    }
    return 0;
}

HALA_EXPORT int hala_object_id_format(
    const hala_object_id_t* object_id,
    char*                   buf,
    size_t                  buf_size)
{
    if (!buf || buf_size == 0 || !object_id) {
        return 0;
    }
    return snprintf(
        buf,
        buf_size,
        "%016llx%016llx",
        (unsigned long long)object_id->hi,
        (unsigned long long)object_id->lo);
}

HALA_EXPORT hala_status_t hala_stable_ref_init(
    hala_stable_ref_t* ref,
    const char*        object_type,
    const char*        scope_name)
{
    if (!ref || !object_type) {
        return HALA_ERR_NULL_PTR;
    }
    if (!hala_is_valid_key(object_type, HALA_OBJECT_LABEL_MAX)) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(ref, 0, sizeof(*ref));
    ref->object_id = hala_object_id_generate();
    ref->generation = 1u;
    hala_copy_cstr(ref->object_type, sizeof(ref->object_type), object_type);
    hala_copy_cstr(ref->scope_name, sizeof(ref->scope_name), scope_name);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_stable_ref_rebind(
    hala_stable_ref_t* ref,
    uint32_t           generation,
    const char*        scope_name)
{
    if (!ref) {
        return HALA_ERR_NULL_PTR;
    }
    if (hala_object_id_is_nil(&ref->object_id)) {
        ref->object_id = hala_object_id_generate();
    }
    ref->generation = generation == 0u ? (ref->generation + 1u) : generation;
    if (ref->generation == 0u) {
        ref->generation = 1u;
    }
    if (scope_name) {
        hala_copy_cstr(ref->scope_name, sizeof(ref->scope_name), scope_name);
    }
    return HALA_OK;
}

HALA_EXPORT int hala_stable_ref_format(
    const hala_stable_ref_t* ref,
    char*                    buf,
    size_t                   buf_size)
{
    if (!buf || buf_size == 0 || !ref) {
        return 0;
    }
    return snprintf(
        buf,
        buf_size,
        "%s/%s/%016llx%016llx#%u",
        ref->object_type[0] ? ref->object_type : "-",
        ref->scope_name[0] ? ref->scope_name : "-",
        (unsigned long long)ref->object_id.hi,
        (unsigned long long)ref->object_id.lo,
        (unsigned int)ref->generation);
}

/* ================================================================
 *  12. Version Contracts & Migration Markers
 * ================================================================ */

HALA_EXPORT const char* hala_compat_level_name(hala_compat_level_t level) {
    switch (level) {
        case HALA_COMPAT_EXACT:        return "exact";
        case HALA_COMPAT_BACKWARD:     return "backward";
        case HALA_COMPAT_FORWARD:      return "forward";
        case HALA_COMPAT_INCOMPATIBLE: return "incompatible";
        default:                       return "unknown";
    }
}

HALA_EXPORT const char* hala_migration_level_name(hala_migration_level_t level) {
    switch (level) {
        case HALA_MIGRATION_NONE:     return "none";
        case HALA_MIGRATION_OPTIONAL: return "optional";
        case HALA_MIGRATION_REQUIRED: return "required";
        case HALA_MIGRATION_BLOCKED:  return "blocked";
        default:                      return "unknown";
    }
}

HALA_EXPORT hala_status_t hala_version_tag_init(
    hala_version_tag_t* version,
    uint16_t            major,
    uint16_t            minor,
    uint16_t            patch,
    uint16_t            abi_revision,
    const char*         prerelease)
{
    if (!version) {
        return HALA_ERR_NULL_PTR;
    }
    memset(version, 0, sizeof(*version));
    version->major = major;
    version->minor = minor;
    version->patch = patch;
    version->abi_revision = abi_revision;
    hala_copy_cstr(version->prerelease, sizeof(version->prerelease), prerelease);
    return HALA_OK;
}

HALA_EXPORT int hala_version_tag_compare(
    const hala_version_tag_t* lhs,
    const hala_version_tag_t* rhs)
{
    int prerelease_cmp = 0;
    if (lhs == rhs) {
        return 0;
    }
    if (!lhs) {
        return -1;
    }
    if (!rhs) {
        return 1;
    }
    if (lhs->major != rhs->major) {
        return lhs->major < rhs->major ? -1 : 1;
    }
    if (lhs->minor != rhs->minor) {
        return lhs->minor < rhs->minor ? -1 : 1;
    }
    if (lhs->patch != rhs->patch) {
        return lhs->patch < rhs->patch ? -1 : 1;
    }
    if (lhs->abi_revision != rhs->abi_revision) {
        return lhs->abi_revision < rhs->abi_revision ? -1 : 1;
    }
    if (lhs->prerelease[0] == '\0' && rhs->prerelease[0] != '\0') {
        return 1;
    }
    if (lhs->prerelease[0] != '\0' && rhs->prerelease[0] == '\0') {
        return -1;
    }
    prerelease_cmp = strcmp(lhs->prerelease, rhs->prerelease);
    return prerelease_cmp < 0 ? -1 : (prerelease_cmp > 0 ? 1 : 0);
}

HALA_EXPORT int hala_version_tag_format(
    const hala_version_tag_t* version,
    char*                     buf,
    size_t                    buf_size)
{
    if (!buf || buf_size == 0 || !version) {
        return 0;
    }
    if (version->prerelease[0] != '\0') {
        return snprintf(
            buf,
            buf_size,
            "%u.%u.%u+abi%u-%s",
            (unsigned int)version->major,
            (unsigned int)version->minor,
            (unsigned int)version->patch,
            (unsigned int)version->abi_revision,
            version->prerelease);
    }
    return snprintf(
        buf,
        buf_size,
        "%u.%u.%u+abi%u",
        (unsigned int)version->major,
        (unsigned int)version->minor,
        (unsigned int)version->patch,
        (unsigned int)version->abi_revision);
}

HALA_EXPORT hala_compat_level_t hala_version_check_compat(
    const hala_version_tag_t* host,
    const hala_version_tag_t* guest)
{
    int cmp = 0;
    if (!host || !guest) {
        return HALA_COMPAT_INCOMPATIBLE;
    }
    if (host->major != guest->major || host->abi_revision != guest->abi_revision) {
        return HALA_COMPAT_INCOMPATIBLE;
    }
    cmp = hala_version_tag_compare(host, guest);
    if (cmp == 0) {
        return HALA_COMPAT_EXACT;
    }
    return cmp > 0 ? HALA_COMPAT_BACKWARD : HALA_COMPAT_FORWARD;
}

HALA_EXPORT hala_status_t hala_version_contract_build(
    const hala_version_tag_t* source,
    const hala_version_tag_t* target,
    const char*               note,
    hala_version_contract_t*  out_contract)
{
    hala_compat_level_t compatibility;
    if (!source || !target || !out_contract) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_contract, 0, sizeof(*out_contract));
    out_contract->source = *source;
    out_contract->target = *target;
    compatibility = hala_version_check_compat(target, source);
    out_contract->compatibility = compatibility;
    if (compatibility == HALA_COMPAT_EXACT) {
        out_contract->migration = HALA_MIGRATION_NONE;
    } else if (compatibility == HALA_COMPAT_BACKWARD || compatibility == HALA_COMPAT_FORWARD) {
        out_contract->migration = HALA_MIGRATION_OPTIONAL;
    } else {
        out_contract->migration =
            source->major == target->major ? HALA_MIGRATION_REQUIRED : HALA_MIGRATION_BLOCKED;
    }
    hala_copy_cstr(out_contract->note, sizeof(out_contract->note), note);
    return HALA_OK;
}

/* ================================================================
 *  13. Lifecycle State Machine
 * ================================================================ */

HALA_EXPORT const char* hala_lifecycle_state_name(hala_lifecycle_state_t state) {
    switch (state) {
        case HALA_LIFECYCLE_UNINITIALIZED: return "uninitialized";
        case HALA_LIFECYCLE_CREATED:       return "created";
        case HALA_LIFECYCLE_CONFIGURED:    return "configured";
        case HALA_LIFECYCLE_READY:         return "ready";
        case HALA_LIFECYCLE_RUNNING:       return "running";
        case HALA_LIFECYCLE_PAUSED:        return "paused";
        case HALA_LIFECYCLE_STOPPED:       return "stopped";
        case HALA_LIFECYCLE_FAILED:        return "failed";
        case HALA_LIFECYCLE_DESTROYED:     return "destroyed";
        default:                           return "unknown";
    }
}

HALA_EXPORT hala_status_t hala_lifecycle_init(
    hala_lifecycle_t* lifecycle,
    const char*       owner)
{
    if (!lifecycle) {
        return HALA_ERR_NULL_PTR;
    }
    memset(lifecycle, 0, sizeof(*lifecycle));
    lifecycle->state = HALA_LIFECYCLE_CREATED;
    lifecycle->last_status = HALA_OK;
    lifecycle->last_transition_us = hala_time_now_us();
    hala_copy_cstr(lifecycle->owner, sizeof(lifecycle->owner), owner ? owner : "anonymous");
    return HALA_OK;
}

HALA_EXPORT bool hala_lifecycle_can_transition(
    hala_lifecycle_state_t from_state,
    hala_lifecycle_state_t to_state)
{
    if (from_state == to_state) {
        return true;
    }
    switch (from_state) {
        case HALA_LIFECYCLE_UNINITIALIZED:
            return to_state == HALA_LIFECYCLE_CREATED || to_state == HALA_LIFECYCLE_DESTROYED;
        case HALA_LIFECYCLE_CREATED:
            return to_state == HALA_LIFECYCLE_CONFIGURED ||
                   to_state == HALA_LIFECYCLE_FAILED ||
                   to_state == HALA_LIFECYCLE_DESTROYED;
        case HALA_LIFECYCLE_CONFIGURED:
            return to_state == HALA_LIFECYCLE_READY ||
                   to_state == HALA_LIFECYCLE_FAILED ||
                   to_state == HALA_LIFECYCLE_DESTROYED;
        case HALA_LIFECYCLE_READY:
            return to_state == HALA_LIFECYCLE_RUNNING ||
                   to_state == HALA_LIFECYCLE_STOPPED ||
                   to_state == HALA_LIFECYCLE_FAILED ||
                   to_state == HALA_LIFECYCLE_DESTROYED;
        case HALA_LIFECYCLE_RUNNING:
            return to_state == HALA_LIFECYCLE_PAUSED ||
                   to_state == HALA_LIFECYCLE_STOPPED ||
                   to_state == HALA_LIFECYCLE_FAILED ||
                   to_state == HALA_LIFECYCLE_DESTROYED;
        case HALA_LIFECYCLE_PAUSED:
            return to_state == HALA_LIFECYCLE_RUNNING ||
                   to_state == HALA_LIFECYCLE_STOPPED ||
                   to_state == HALA_LIFECYCLE_FAILED ||
                   to_state == HALA_LIFECYCLE_DESTROYED;
        case HALA_LIFECYCLE_STOPPED:
            return to_state == HALA_LIFECYCLE_READY ||
                   to_state == HALA_LIFECYCLE_DESTROYED;
        case HALA_LIFECYCLE_FAILED:
            return to_state == HALA_LIFECYCLE_CONFIGURED ||
                   to_state == HALA_LIFECYCLE_STOPPED ||
                   to_state == HALA_LIFECYCLE_DESTROYED;
        case HALA_LIFECYCLE_DESTROYED:
        default:
            return false;
    }
}

HALA_EXPORT hala_status_t hala_lifecycle_transition(
    hala_lifecycle_t*      lifecycle,
    hala_lifecycle_state_t to_state,
    hala_status_t          status,
    const char*            detail)
{
    if (!lifecycle) {
        return HALA_ERR_NULL_PTR;
    }
    if (!hala_lifecycle_can_transition(lifecycle->state, to_state)) {
        return HALA_ERR_STATE;
    }
    if (lifecycle->state != to_state) {
        lifecycle->state = to_state;
        lifecycle->transition_count += 1u;
    }
    lifecycle->last_status = status;
    lifecycle->last_transition_us = hala_time_now_us();
    hala_copy_cstr(lifecycle->detail, sizeof(lifecycle->detail), detail);
    return HALA_OK;
}

/* ================================================================
 *  14. Config Sets & Layered Overrides
 * ================================================================ */

static int hala_config_find_best_index(
    const hala_config_set_t* config,
    const char*              key)
{
    int32_t best_index = -1;
    hala_config_layer_t best_layer = HALA_CONFIG_LAYER_DEFAULT;
    int32_t i = 0;
    if (!config || !key) {
        return -1;
    }
    for (i = 0; i < config->count; ++i) {
        const hala_config_entry_t* entry = &config->entries[i];
        if (strcmp(entry->key, key) != 0) {
            continue;
        }
        if (best_index < 0 || entry->layer >= best_layer) {
            best_index = i;
            best_layer = entry->layer;
        }
    }
    return best_index;
}

static int hala_config_find_exact_index(
    const hala_config_set_t* config,
    const char*              key,
    hala_config_layer_t      layer)
{
    int32_t i = 0;
    if (!config || !key) {
        return -1;
    }
    for (i = 0; i < config->count; ++i) {
        const hala_config_entry_t* entry = &config->entries[i];
        if (entry->layer == layer && strcmp(entry->key, key) == 0) {
            return i;
        }
    }
    return -1;
}

HALA_EXPORT const char* hala_config_layer_name(hala_config_layer_t layer) {
    switch (layer) {
        case HALA_CONFIG_LAYER_DEFAULT:  return "default";
        case HALA_CONFIG_LAYER_ENV:      return "env";
        case HALA_CONFIG_LAYER_USER:     return "user";
        case HALA_CONFIG_LAYER_PROJECT:  return "project";
        case HALA_CONFIG_LAYER_SESSION:  return "session";
        case HALA_CONFIG_LAYER_OVERRIDE: return "override";
        default:                         return "unknown";
    }
}

HALA_EXPORT void hala_config_init(hala_config_set_t* config) {
    if (!config) {
        return;
    }
    memset(config, 0, sizeof(*config));
}

HALA_EXPORT void hala_config_clear(hala_config_set_t* config) {
    hala_config_init(config);
}

HALA_EXPORT int32_t hala_config_count(const hala_config_set_t* config) {
    return config ? config->count : 0;
}

HALA_EXPORT hala_status_t hala_config_set_value(
    hala_config_set_t*  config,
    const char*         key,
    const char*         value,
    hala_config_layer_t layer)
{
    hala_config_entry_t* entry = NULL;
    int32_t index = -1;
    if (!config || !key || !value) {
        return HALA_ERR_NULL_PTR;
    }
    if (!hala_is_valid_key(key, HALA_CONFIG_KEY_MAX) ||
        strlen(value) >= HALA_CONFIG_VALUE_MAX)
    {
        return HALA_ERR_INVALID_ARG;
    }

    index = hala_config_find_exact_index(config, key, layer);
    if (index < 0) {
        if (config->count >= HALA_CONFIG_ENTRY_MAX) {
            return HALA_ERR_RESOURCE;
        }
        index = config->count++;
        memset(&config->entries[index], 0, sizeof(config->entries[index]));
        hala_copy_cstr(config->entries[index].key, sizeof(config->entries[index].key), key);
        config->entries[index].layer = layer;
    }

    entry = &config->entries[index];
    config->revision += 1u;
    entry->revision = config->revision;
    hala_copy_cstr(entry->value, sizeof(entry->value), value);
    return HALA_OK;
}

HALA_EXPORT const char* hala_config_get_value(
    const hala_config_set_t* config,
    const char*              key,
    const char*              default_value)
{
    int32_t index = hala_config_find_best_index(config, key);
    if (index < 0) {
        return default_value;
    }
    return config->entries[index].value;
}

HALA_EXPORT hala_status_t hala_config_get_i64(
    const hala_config_set_t* config,
    const char*              key,
    int64_t                  default_value,
    int64_t*                 out_value)
{
    const char* text = NULL;
    char* end_ptr = NULL;
    long long parsed = 0;
    if (!out_value) {
        return HALA_ERR_NULL_PTR;
    }
    text = hala_config_get_value(config, key, NULL);
    if (!text) {
        *out_value = default_value;
        return HALA_OK;
    }
    parsed = strtoll(text, &end_ptr, 10);
    if (end_ptr == text) {
        return HALA_ERR_FORMAT;
    }
    while (end_ptr && *end_ptr != '\0') {
        if (!isspace((unsigned char)*end_ptr)) {
            return HALA_ERR_FORMAT;
        }
        ++end_ptr;
    }
    *out_value = (int64_t)parsed;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_config_get_bool(
    const hala_config_set_t* config,
    const char*              key,
    bool                     default_value,
    bool*                    out_value)
{
    const char* text = NULL;
    bool parsed = false;
    if (!out_value) {
        return HALA_ERR_NULL_PTR;
    }
    text = hala_config_get_value(config, key, NULL);
    if (!text) {
        *out_value = default_value;
        return HALA_OK;
    }
    if (!hala_parse_bool_text_ext(text, &parsed)) {
        return HALA_ERR_FORMAT;
    }
    *out_value = parsed;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_config_overlay(
    hala_config_set_t*       dest,
    const hala_config_set_t* source,
    hala_config_layer_t      min_layer)
{
    int32_t i = 0;
    if (!dest || !source) {
        return HALA_ERR_NULL_PTR;
    }
    for (i = 0; i < source->count; ++i) {
        const hala_config_entry_t* entry = &source->entries[i];
        hala_status_t status;
        if (entry->layer < min_layer) {
            continue;
        }
        status = hala_config_set_value(dest, entry->key, entry->value, entry->layer);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_config_load_kv_file(
    hala_config_set_t*  config,
    const char*         path,
    hala_config_layer_t layer)
{
    FILE* fp = NULL;
    char line[512];
    if (!config || !path) {
        return HALA_ERR_NULL_PTR;
    }
    fp = fopen(path, "r");
    if (!fp) {
        return HALA_ERR_IO;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        char* key = NULL;
        char* value = NULL;
        char* eq = NULL;
        hala_status_t status;

        hala_trim_right(line);
        key = hala_trim_left(line);
        if (*key == '\0' || *key == '#' || *key == ';') {
            continue;
        }

        eq = strchr(key, '=');
        if (!eq) {
            fclose(fp);
            return HALA_ERR_FORMAT;
        }

        *eq = '\0';
        value = hala_trim_left(eq + 1);
        hala_trim_right(key);
        hala_trim_right(value);
        if (*key == '\0') {
            fclose(fp);
            return HALA_ERR_FORMAT;
        }

        status = hala_config_set_value(config, key, value, layer);
        if (status != HALA_OK) {
            fclose(fp);
            return status;
        }
    }

    fclose(fp);
    return HALA_OK;
}

/* ================================================================
 *  15. Feature Flags & Experimental Gates
 * ================================================================ */
/* ================================================================
 *  15. Feature Flags & Experimental Gates
 * ================================================================ */

static int hala_feature_find_index(
    const hala_feature_registry_t* registry,
    const char*                    name)
{
    int32_t i = 0;
    if (!registry || !name) {
        return -1;
    }
    for (i = 0; i < registry->count; ++i) {
        if (strcmp(registry->entries[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

HALA_EXPORT const char* hala_feature_stage_name(hala_feature_stage_t stage) {
    switch (stage) {
        case HALA_FEATURE_STAGE_STABLE:       return "stable";
        case HALA_FEATURE_STAGE_EXPERIMENTAL: return "experimental";
        case HALA_FEATURE_STAGE_INTERNAL:     return "internal";
        case HALA_FEATURE_STAGE_DEPRECATED:   return "deprecated";
        default:                              return "unknown";
    }
}

HALA_EXPORT void hala_feature_registry_init(hala_feature_registry_t* registry) {
    if (!registry) {
        return;
    }
    memset(registry, 0, sizeof(*registry));
}

HALA_EXPORT void hala_feature_registry_clear(hala_feature_registry_t* registry) {
    hala_feature_registry_init(registry);
}

HALA_EXPORT int32_t hala_feature_registry_count(
    const hala_feature_registry_t* registry)
{
    return registry ? registry->count : 0;
}

HALA_EXPORT const hala_feature_flag_t* hala_feature_find(
    const hala_feature_registry_t* registry,
    const char*                    name)
{
    int index = hala_feature_find_index(registry, name);
    if (index < 0) {
        return NULL;
    }
    return &registry->entries[index];
}

HALA_EXPORT hala_status_t hala_feature_register(
    hala_feature_registry_t* registry,
    const char*              name,
    hala_feature_stage_t     stage,
    bool                     enabled_by_default)
{
    hala_feature_flag_t* entry = NULL;
    if (!registry || !name) {
        return HALA_ERR_NULL_PTR;
    }
    if (!hala_is_valid_key(name, HALA_FEATURE_NAME_MAX)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_feature_find_index(registry, name) >= 0) {
        return HALA_ERR_STATE;
    }
    if (registry->count >= HALA_FEATURE_FLAG_MAX) {
        return HALA_ERR_RESOURCE;
    }

    entry = &registry->entries[registry->count++];
    memset(entry, 0, sizeof(*entry));
    hala_copy_cstr(entry->name, sizeof(entry->name), name);
    entry->stage = stage;
    entry->enabled = enabled_by_default ? 1 : 0;
    entry->locked = 0;
    entry->revision = 1u;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_feature_set_enabled(
    hala_feature_registry_t* registry,
    const char*              name,
    bool                     enabled)
{
    int index = hala_feature_find_index(registry, name);
    if (!registry || !name) {
        return HALA_ERR_NULL_PTR;
    }
    if (index < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (registry->entries[index].locked) {
        return HALA_ERR_STATE;
    }
    registry->entries[index].enabled = enabled ? 1 : 0;
    registry->entries[index].revision += 1u;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_feature_lock(
    hala_feature_registry_t* registry,
    const char*              name,
    bool                     locked)
{
    int index = hala_feature_find_index(registry, name);
    if (!registry || !name) {
        return HALA_ERR_NULL_PTR;
    }
    if (index < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    registry->entries[index].locked = locked ? 1 : 0;
    registry->entries[index].revision += 1u;
    return HALA_OK;
}

HALA_EXPORT bool hala_feature_is_enabled(
    const hala_feature_registry_t* registry,
    const char*                    name,
    bool                           fallback_value)
{
    const hala_feature_flag_t* entry = hala_feature_find(registry, name);
    return entry ? (entry->enabled != 0) : fallback_value;
}

HALA_EXPORT hala_status_t hala_feature_apply_config(
    hala_feature_registry_t* registry,
    const hala_config_set_t* config,
    const char*              key_prefix)
{
    char keybuf[HALA_CONFIG_KEY_MAX];
    size_t prefix_len = key_prefix ? strlen(key_prefix) : 0u;
    int32_t i = 0;
    if (!registry || !config) {
        return HALA_ERR_NULL_PTR;
    }
    for (i = 0; i < registry->count; ++i) {
        bool enabled = registry->entries[i].enabled != 0;
        hala_status_t status;

        if (prefix_len == 0u) {
            if (strlen(registry->entries[i].name) >= sizeof(keybuf)) {
                return HALA_ERR_INVALID_ARG;
            }
            snprintf(keybuf, sizeof(keybuf), "%s", registry->entries[i].name);
        } else if (key_prefix[prefix_len - 1] == '.') {
            if (prefix_len + strlen(registry->entries[i].name) + 1u > sizeof(keybuf)) {
                return HALA_ERR_INVALID_ARG;
            }
            snprintf(keybuf, sizeof(keybuf), "%s%s", key_prefix, registry->entries[i].name);
        } else {
            if (prefix_len + strlen(registry->entries[i].name) + 2u > sizeof(keybuf)) {
                return HALA_ERR_INVALID_ARG;
            }
            snprintf(keybuf, sizeof(keybuf), "%s.%s", key_prefix, registry->entries[i].name);
        }

        status = hala_config_get_bool(config, keybuf, enabled, &enabled);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_feature_set_enabled(registry, registry->entries[i].name, enabled);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

/* ================================================================
 *  16. Service Registration & Discovery Contracts
 * ================================================================ */

static int hala_service_find_index(
    const hala_service_registry_t* registry,
    const char*                    name)
{
    int32_t i = 0;
    if (!registry || !name) {
        return -1;
    }
    for (i = 0; i < registry->count; ++i) {
        if (strcmp(registry->entries[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static void hala_service_entry_dispose(hala_service_entry_t* entry) {
    if (!entry) {
        return;
    }
    if (entry->release_fn && entry->instance) {
        entry->release_fn(entry->instance);
    }
    memset(entry, 0, sizeof(*entry));
}

HALA_EXPORT void hala_service_registry_init(hala_service_registry_t* registry) {
    if (!registry) {
        return;
    }
    memset(registry, 0, sizeof(*registry));
}

HALA_EXPORT void hala_service_registry_clear(hala_service_registry_t* registry) {
    if (!registry) {
        return;
    }
    while (registry->count > 0) {
        hala_service_unregister(registry, registry->entries[registry->count - 1].name);
    }
}

HALA_EXPORT int32_t hala_service_registry_count(
    const hala_service_registry_t* registry)
{
    return registry ? registry->count : 0;
}

HALA_EXPORT const hala_service_entry_t* hala_service_find(
    const hala_service_registry_t* registry,
    const char*                    name)
{
    int index = hala_service_find_index(registry, name);
    if (index < 0) {
        return NULL;
    }
    return &registry->entries[index];
}

HALA_EXPORT void* hala_service_resolve(
    const hala_service_registry_t* registry,
    const char*                    name)
{
    const hala_service_entry_t* entry = hala_service_find(registry, name);
    if (!entry || entry->lifecycle.state == HALA_LIFECYCLE_DESTROYED) {
        return NULL;
    }
    return entry->instance;
}

HALA_EXPORT hala_status_t hala_service_register(
    hala_service_registry_t* registry,
    const char*              name,
    const hala_version_tag_t* version,
    void*                    instance,
    hala_service_release_fn  release_fn,
    const char*              object_type,
    const char*              scope_name)
{
    hala_service_entry_t* entry = NULL;
    hala_status_t status = HALA_OK;
    if (!registry || !name || !version || !instance) {
        return HALA_ERR_NULL_PTR;
    }
    if (!hala_is_valid_key(name, HALA_SERVICE_NAME_MAX)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_service_find_index(registry, name) >= 0) {
        return HALA_ERR_STATE;
    }
    if (registry->count >= HALA_SERVICE_MAX) {
        return HALA_ERR_RESOURCE;
    }

    entry = &registry->entries[registry->count];
    memset(entry, 0, sizeof(*entry));
    hala_copy_cstr(entry->name, sizeof(entry->name), name);
    entry->version = *version;
    entry->instance = instance;
    entry->release_fn = release_fn;

    status = hala_stable_ref_init(&entry->stable_ref, object_type ? object_type : name, scope_name);
    if (status != HALA_OK) {
        memset(entry, 0, sizeof(*entry));
        return status;
    }
    status = hala_lifecycle_init(&entry->lifecycle, name);
    if (status == HALA_OK) {
        status = hala_lifecycle_transition(&entry->lifecycle, HALA_LIFECYCLE_CONFIGURED, HALA_OK, "service configured");
    }
    if (status == HALA_OK) {
        status = hala_lifecycle_transition(&entry->lifecycle, HALA_LIFECYCLE_READY, HALA_OK, "service ready");
    }
    if (status != HALA_OK) {
        memset(entry, 0, sizeof(*entry));
        return status;
    }

    registry->count += 1;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_service_unregister(
    hala_service_registry_t* registry,
    const char*              name)
{
    int index = 0;
    if (!registry || !name) {
        return HALA_ERR_NULL_PTR;
    }
    index = hala_service_find_index(registry, name);
    if (index < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    (void)hala_lifecycle_transition(
        &registry->entries[index].lifecycle,
        HALA_LIFECYCLE_DESTROYED,
        HALA_OK,
        "service unregistered");
    hala_service_entry_dispose(&registry->entries[index]);
    for (; index + 1 < registry->count; ++index) {
        registry->entries[index] = registry->entries[index + 1];
    }
    registry->count -= 1;
    memset(&registry->entries[registry->count], 0, sizeof(registry->entries[registry->count]));
    return HALA_OK;
}
