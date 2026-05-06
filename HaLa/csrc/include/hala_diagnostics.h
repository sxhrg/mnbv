/**
 * hala_diagnostics.h - Diagnostic and Debugging Tools
 *
 * Provides comprehensive diagnostic capabilities:
 * - Enhanced assertions with context capture
 * - Memory leak detection and tracking
 * - Performance bottleneck analysis
 * - Deadlock detection
 * - Resource usage monitoring
 * - Debug mode controls
 */
#ifndef HALA_DIAGNOSTICS_H
#define HALA_DIAGNOSTICS_H

#include "hala_platform.h"
#include "hala_runtime.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Enhanced Assertions
 * ════════════════════════════════════════════════════════════════════ */

/** Assertion failure handler callback. */
typedef void (*hala_assert_handler_fn)(
    const char* condition,
    const char* message,
    const char* file,
    int         line,
    const char* func,
    void*       user_data);

/** Set custom assertion handler. Returns previous handler. */
HALA_EXPORT hala_assert_handler_fn hala_assert_set_handler(
    hala_assert_handler_fn handler,
    void*                  user_data);

/** Default assertion handler (prints to stderr and aborts). */
HALA_EXPORT void hala_assert_default_handler(
    const char* condition,
    const char* message,
    const char* file,
    int         line,
    const char* func,
    void*       user_data);

/** Trigger assertion failure. */
HALA_EXPORT HALA_NORETURN void hala_assert_fail(
    const char* condition,
    const char* message,
    const char* file,
    int         line,
    const char* func);

/* Enhanced assertion macros with better diagnostics */
#if defined(HALA_DEBUG) || defined(_DEBUG) || !defined(NDEBUG)

#define HALA_ASSERT_MSG(cond, msg) do { \
    if (HALA_UNLIKELY(!(cond))) { \
        hala_assert_fail(#cond, (msg), __FILE__, __LINE__, __func__); \
    } \
} while (0)

#define HALA_ASSERT_EQ(a, b) do { \
    auto hala__a_ = (a); \
    auto hala__b_ = (b); \
    if (HALA_UNLIKELY(hala__a_ != hala__b_)) { \
        char hala__buf_[256]; \
        snprintf(hala__buf_, sizeof(hala__buf_), \
                 "Expected %s == %s, got %lld != %lld", \
                 #a, #b, (long long)hala__a_, (long long)hala__b_); \
        hala_assert_fail(#a " == " #b, hala__buf_, __FILE__, __LINE__, __func__); \
    } \
} while (0)

#define HALA_ASSERT_NE(a, b) do { \
    auto hala__a_ = (a); \
    auto hala__b_ = (b); \
    if (HALA_UNLIKELY(hala__a_ == hala__b_)) { \
        char hala__buf_[256]; \
        snprintf(hala__buf_, sizeof(hala__buf_), \
                 "Expected %s != %s, both are %lld", \
                 #a, #b, (long long)hala__a_); \
        hala_assert_fail(#a " != " #b, hala__buf_, __FILE__, __LINE__, __func__); \
    } \
} while (0)

#define HALA_ASSERT_LT(a, b) do { \
    auto hala__a_ = (a); \
    auto hala__b_ = (b); \
    if (HALA_UNLIKELY(hala__a_ >= hala__b_)) { \
        char hala__buf_[256]; \
        snprintf(hala__buf_, sizeof(hala__buf_), \
                 "Expected %s < %s, got %lld >= %lld", \
                 #a, #b, (long long)hala__a_, (long long)hala__b_); \
        hala_assert_fail(#a " < " #b, hala__buf_, __FILE__, __LINE__, __func__); \
    } \
} while (0)

#define HALA_ASSERT_LE(a, b) do { \
    auto hala__a_ = (a); \
    auto hala__b_ = (b); \
    if (HALA_UNLIKELY(hala__a_ > hala__b_)) { \
        char hala__buf_[256]; \
        snprintf(hala__buf_, sizeof(hala__buf_), \
                 "Expected %s <= %s, got %lld > %lld", \
                 #a, #b, (long long)hala__a_, (long long)hala__b_); \
        hala_assert_fail(#a " <= " #b, hala__buf_, __FILE__, __LINE__, __func__); \
    } \
} while (0)

#define HALA_ASSERT_GT(a, b) HALA_ASSERT_LT(b, a)
#define HALA_ASSERT_GE(a, b) HALA_ASSERT_LE(b, a)

#define HALA_ASSERT_NULL(ptr) \
    HALA_ASSERT_MSG((ptr) == NULL, #ptr " should be NULL")

#define HALA_ASSERT_NOT_NULL(ptr) \
    HALA_ASSERT_MSG((ptr) != NULL, #ptr " should not be NULL")

#define HALA_ASSERT_RANGE(val, min, max) do { \
    auto hala__v_ = (val); \
    auto hala__min_ = (min); \
    auto hala__max_ = (max); \
    if (HALA_UNLIKELY(hala__v_ < hala__min_ || hala__v_ > hala__max_)) { \
        char hala__buf_[256]; \
        snprintf(hala__buf_, sizeof(hala__buf_), \
                 "Expected %s in [%lld, %lld], got %lld", \
                 #val, (long long)hala__min_, (long long)hala__max_, \
                 (long long)hala__v_); \
        hala_assert_fail(#min " <= " #val " <= " #max, hala__buf_, \
                        __FILE__, __LINE__, __func__); \
    } \
} while (0)

#else
#define HALA_ASSERT_MSG(cond, msg) ((void)0)
#define HALA_ASSERT_EQ(a, b) ((void)0)
#define HALA_ASSERT_NE(a, b) ((void)0)
#define HALA_ASSERT_LT(a, b) ((void)0)
#define HALA_ASSERT_LE(a, b) ((void)0)
#define HALA_ASSERT_GT(a, b) ((void)0)
#define HALA_ASSERT_GE(a, b) ((void)0)
#define HALA_ASSERT_NULL(ptr) ((void)0)
#define HALA_ASSERT_NOT_NULL(ptr) ((void)0)
#define HALA_ASSERT_RANGE(val, min, max) ((void)0)
#endif

/* ════════════════════════════════════════════════════════════════════
 *  2. Memory Leak Detection
 * ════════════════════════════════════════════════════════════════════ */

/** Memory allocation record. */
typedef struct {
    void*       ptr;
    size_t      size;
    const char* file;
    int         line;
    const char* func;
    int64_t     timestamp_us;
    uint32_t    thread_id;
    void*       stack_frames[16];
    int32_t     stack_depth;
} hala_mem_alloc_record_t;

/** Memory leak detector. */
typedef struct hala_leak_detector hala_leak_detector_t;

/** Create leak detector. */
HALA_EXPORT hala_leak_detector_t* hala_leak_detector_create(void);

/** Destroy leak detector. */
HALA_EXPORT void hala_leak_detector_destroy(hala_leak_detector_t* detector);

/** Record allocation. */
HALA_EXPORT void hala_leak_detector_record_alloc(
    hala_leak_detector_t* detector,
    void*                 ptr,
    size_t                size,
    const char*           file,
    int                   line,
    const char*           func);

/** Record deallocation. */
HALA_EXPORT void hala_leak_detector_record_free(
    hala_leak_detector_t* detector,
    void*                 ptr);

/** Get current allocation count. */
HALA_EXPORT int64_t hala_leak_detector_alloc_count(
    const hala_leak_detector_t* detector);

/** Get current allocated bytes. */
HALA_EXPORT int64_t hala_leak_detector_alloc_bytes(
    const hala_leak_detector_t* detector);

/** Check for leaks and report to file. Returns leak count. */
HALA_EXPORT int64_t hala_leak_detector_report(
    const hala_leak_detector_t* detector,
    const char*                 output_path);

/** Get global leak detector. */
HALA_EXPORT hala_leak_detector_t* hala_leak_detector_global(void);

/** Enable/disable leak detection. */
HALA_EXPORT void hala_leak_detector_set_enabled(bool enabled);

/** Check if leak detection is enabled. */
HALA_EXPORT bool hala_leak_detector_is_enabled(void);

/* Instrumented allocation macros */
#if defined(HALA_DEBUG) || defined(HALA_ENABLE_LEAK_DETECTION)
#define HALA_MALLOC_TRACKED(size) \
    hala_malloc_tracked((size), __FILE__, __LINE__, __func__)
#define HALA_FREE_TRACKED(ptr) \
    hala_free_tracked((ptr))
#else
#define HALA_MALLOC_TRACKED(size) hala_malloc(size)
#define HALA_FREE_TRACKED(ptr) hala_free(ptr)
#endif

HALA_EXPORT void* hala_malloc_tracked(
    size_t      size,
    const char* file,
    int         line,
    const char* func);

HALA_EXPORT void hala_free_tracked(void* ptr);

/* ════════════════════════════════════════════════════════════════════
 *  3. Performance Bottleneck Analysis
 * ════════════════════════════════════════════════════════════════════ */

/** Performance hotspot record. */
typedef struct {
    const char* name;
    const char* file;
    int         line;
    int64_t     call_count;
    int64_t     total_time_us;
    int64_t     min_time_us;
    int64_t     max_time_us;
    double      avg_time_us;
} hala_perf_hotspot_t;

/** Performance profiler. */
typedef struct hala_profiler hala_profiler_t;

/** Create profiler. */
HALA_EXPORT hala_profiler_t* hala_profiler_create(void);

/** Destroy profiler. */
HALA_EXPORT void hala_profiler_destroy(hala_profiler_t* profiler);

/** Begin timing a region. Returns region ID. */
HALA_EXPORT int64_t hala_profiler_begin(
    hala_profiler_t* profiler,
    const char*      name,
    const char*      file,
    int              line);

/** End timing a region. */
HALA_EXPORT void hala_profiler_end(
    hala_profiler_t* profiler,
    int64_t          region_id);

/** Get hotspot count. */
HALA_EXPORT int32_t hala_profiler_hotspot_count(
    const hala_profiler_t* profiler);

/** Get hotspot by index (sorted by total time, descending). */
HALA_EXPORT const hala_perf_hotspot_t* hala_profiler_get_hotspot(
    const hala_profiler_t* profiler,
    int32_t                index);

/** Generate profiling report. */
HALA_EXPORT void hala_profiler_report(
    const hala_profiler_t* profiler,
    const char*            output_path);

/** Reset profiler statistics. */
HALA_EXPORT void hala_profiler_reset(hala_profiler_t* profiler);

/** Get global profiler. */
HALA_EXPORT hala_profiler_t* hala_profiler_global(void);

/** Enable/disable profiling. */
HALA_EXPORT void hala_profiler_set_enabled(bool enabled);

/** Check if profiling is enabled. */
HALA_EXPORT bool hala_profiler_is_enabled(void);

/* Profiling scope helper */
typedef struct {
    hala_profiler_t* profiler;
    int64_t          region_id;
} hala_profile_scope_t;

HALA_EXPORT void hala_profile_scope_begin(
    hala_profile_scope_t* scope,
    const char*           name,
    const char*           file,
    int                   line);

HALA_EXPORT void hala_profile_scope_end(hala_profile_scope_t* scope);

#define HALA_PROFILE(name) \
    hala_profile_scope_t hala__prof_scope_; \
    hala_profile_scope_begin(&hala__prof_scope_, (name), __FILE__, __LINE__); \
    for (int hala__prof_once_ = 1; hala__prof_once_; \
         hala__prof_once_ = 0, hala_profile_scope_end(&hala__prof_scope_))

/* ════════════════════════════════════════════════════════════════════
 *  4. Deadlock Detection
 * ════════════════════════════════════════════════════════════════════ */

/** Lock acquisition record. */
typedef struct {
    void*       lock_addr;
    const char* lock_name;
    uint32_t    thread_id;
    int64_t     acquire_time_us;
    const char* file;
    int         line;
    const char* func;
} hala_lock_record_t;

/** Deadlock detector. */
typedef struct hala_deadlock_detector hala_deadlock_detector_t;

/** Create deadlock detector. */
HALA_EXPORT hala_deadlock_detector_t* hala_deadlock_detector_create(void);

/** Destroy deadlock detector. */
HALA_EXPORT void hala_deadlock_detector_destroy(
    hala_deadlock_detector_t* detector);

/** Record lock acquisition attempt. */
HALA_EXPORT void hala_deadlock_detector_before_lock(
    hala_deadlock_detector_t* detector,
    void*                     lock_addr,
    const char*               lock_name,
    const char*               file,
    int                       line,
    const char*               func);

/** Record successful lock acquisition. */
HALA_EXPORT void hala_deadlock_detector_after_lock(
    hala_deadlock_detector_t* detector,
    void*                     lock_addr);

/** Record lock release. */
HALA_EXPORT void hala_deadlock_detector_unlock(
    hala_deadlock_detector_t* detector,
    void*                     lock_addr);

/** Check for potential deadlocks. Returns true if detected. */
HALA_EXPORT bool hala_deadlock_detector_check(
    hala_deadlock_detector_t* detector);

/** Generate deadlock report. */
HALA_EXPORT void hala_deadlock_detector_report(
    const hala_deadlock_detector_t* detector,
    const char*                     output_path);

/** Get global deadlock detector. */
HALA_EXPORT hala_deadlock_detector_t* hala_deadlock_detector_global(void);

/** Enable/disable deadlock detection. */
HALA_EXPORT void hala_deadlock_detector_set_enabled(bool enabled);

/** Check if deadlock detection is enabled. */
HALA_EXPORT bool hala_deadlock_detector_is_enabled(void);

/* ════════════════════════════════════════════════════════════════════
 *  5. Resource Usage Monitoring
 * ════════════════════════════════════════════════════════════════════ */

/** System resource snapshot. */
typedef struct {
    /* Memory */
    int64_t mem_total_bytes;
    int64_t mem_available_bytes;
    int64_t mem_used_bytes;
    double  mem_usage_percent;

    /* Process memory */
    int64_t proc_rss_bytes;          /**< Resident set size       */
    int64_t proc_vms_bytes;          /**< Virtual memory size     */
    int64_t proc_shared_bytes;       /**< Shared memory           */

    /* CPU */
    int32_t cpu_count;
    double  cpu_usage_percent;       /**< Overall CPU usage       */
    double  proc_cpu_percent;        /**< Process CPU usage       */

    /* Threads */
    int32_t thread_count;
    int32_t thread_peak_count;

    /* File descriptors */
    int32_t fd_count;
    int32_t fd_limit;

    /* GPU (if available) */
    int32_t gpu_count;
    int64_t gpu_mem_total_bytes;
    int64_t gpu_mem_used_bytes;
    double  gpu_usage_percent;

    int64_t timestamp_us;
} hala_resource_snapshot_t;

/** Capture current resource usage. */
HALA_EXPORT void hala_resource_snapshot_capture(
    hala_resource_snapshot_t* snapshot);

/** Resource monitor (tracks over time). */
typedef struct hala_resource_monitor hala_resource_monitor_t;

/** Create resource monitor. */
HALA_EXPORT hala_resource_monitor_t* hala_resource_monitor_create(
    int64_t sample_interval_us);

/** Destroy resource monitor. */
HALA_EXPORT void hala_resource_monitor_destroy(
    hala_resource_monitor_t* monitor);

/** Start monitoring. */
HALA_EXPORT void hala_resource_monitor_start(
    hala_resource_monitor_t* monitor);

/** Stop monitoring. */
HALA_EXPORT void hala_resource_monitor_stop(
    hala_resource_monitor_t* monitor);

/** Get latest snapshot. */
HALA_EXPORT const hala_resource_snapshot_t* hala_resource_monitor_latest(
    const hala_resource_monitor_t* monitor);

/** Get peak memory usage. */
HALA_EXPORT int64_t hala_resource_monitor_peak_memory(
    const hala_resource_monitor_t* monitor);

/** Get peak CPU usage. */
HALA_EXPORT double hala_resource_monitor_peak_cpu(
    const hala_resource_monitor_t* monitor);

/** Generate resource usage report. */
HALA_EXPORT void hala_resource_monitor_report(
    const hala_resource_monitor_t* monitor,
    const char*                    output_path);

/** Get global resource monitor. */
HALA_EXPORT hala_resource_monitor_t* hala_resource_monitor_global(void);

/* ════════════════════════════════════════════════════════════════════
 *  6. Debug Mode Controls
 * ════════════════════════════════════════════════════════════════════ */

/** Debug flags. */
typedef enum {
    HALA_DEBUG_NONE           = 0,
    HALA_DEBUG_MEMORY         = 1 << 0,  /**< Memory allocation tracking  */
    HALA_DEBUG_LOCKS          = 1 << 1,  /**< Lock acquisition tracking   */
    HALA_DEBUG_PERFORMANCE    = 1 << 2,  /**< Performance profiling       */
    HALA_DEBUG_ASSERTIONS     = 1 << 3,  /**< Enable runtime assertions   */
    HALA_DEBUG_VERBOSE_ERRORS = 1 << 4,  /**< Detailed error messages     */
    HALA_DEBUG_STACK_TRACES   = 1 << 5,  /**< Capture stack traces        */
    HALA_DEBUG_RESOURCE_USAGE = 1 << 6,  /**< Monitor resource usage      */
    HALA_DEBUG_ALL            = 0x7F,    /**< Enable all debug features   */
} hala_debug_flags_t;

/** Set debug flags. */
HALA_EXPORT void hala_debug_set_flags(uint32_t flags);

/** Get current debug flags. */
HALA_EXPORT uint32_t hala_debug_get_flags(void);

/** Check if a debug flag is set. */
HALA_EXPORT bool hala_debug_is_enabled(hala_debug_flags_t flag);

/** Initialize debug system from environment variables:
 *  - HALA_DEBUG: comma-separated list of flags
 *  - HALA_DEBUG_OUTPUT: output directory for debug files
 */
HALA_EXPORT void hala_debug_init_from_env(void);

/** Shutdown debug system and generate final reports. */
HALA_EXPORT void hala_debug_shutdown(void);

/* ════════════════════════════════════════════════════════════════════
 *  7. Crash Report Generation
 * ════════════════════════════════════════════════════════════════════ */

/** Crash report structure. */
typedef struct {
    hala_crash_evidence_t   evidence;
    hala_resource_snapshot_t resources;
    char                    log_tail[4096];  /**< Last log messages */
    int32_t                 leak_count;
    int64_t                 leak_bytes;
} hala_crash_report_t;

/** Generate comprehensive crash report. */
HALA_EXPORT void hala_crash_report_generate(
    hala_crash_report_t* report,
    const char*          trigger_msg);

/** Write crash report to file. */
HALA_EXPORT void hala_crash_report_write(
    const hala_crash_report_t* report,
    const char*                output_path);

/** Install crash handler (catches SIGSEGV, SIGABRT, etc.). */
HALA_EXPORT void hala_crash_handler_install(void);

/** Uninstall crash handler. */
HALA_EXPORT void hala_crash_handler_uninstall(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_DIAGNOSTICS_H */
