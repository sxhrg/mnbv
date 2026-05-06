/**
 * hala_diagnostics.c - Diagnostic Tools Implementation
 */
#include "hala_diagnostics.h"
#include "hala_memory.h"
#include "hala_logging.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>

/* ════════════════════════════════════════════════════════════════════
 *  1. Enhanced Assertions
 * ════════════════════════════════════════════════════════════════════ */

static hala_assert_handler_fn g_assert_handler = hala_assert_default_handler;
static void* g_assert_user_data = NULL;

hala_assert_handler_fn hala_assert_set_handler(
    hala_assert_handler_fn handler,
    void* user_data)
{
    hala_assert_handler_fn old = g_assert_handler;
    g_assert_handler = handler ? handler : hala_assert_default_handler;
    g_assert_user_data = user_data;
    return old;
}

void hala_assert_default_handler(
    const char* condition,
    const char* message,
    const char* file,
    int line,
    const char* func,
    void* user_data)
{
    (void)user_data;
    fprintf(stderr, "\n=== ASSERTION FAILED ===\n");
    fprintf(stderr, "Condition: %s\n", condition);
    fprintf(stderr, "Message: %s\n", message);
    fprintf(stderr, "Location: %s:%d in %s\n", file, line, func);
    fprintf(stderr, "========================\n\n");
    fflush(stderr);
}

HALA_NORETURN void hala_assert_fail(
    const char* condition,
    const char* message,
    const char* file,
    int line,
    const char* func)
{
    if (g_assert_handler) {
        g_assert_handler(condition, message, file, line, func, g_assert_user_data);
    }
    abort();
}

/* ════════════════════════════════════════════════════════════════════
 *  2. Memory Leak Detection - Stub Implementation
 * ════════════════════════════════════════════════════════════════════ */

struct hala_leak_detector {
    atomic_int_fast64_t alloc_count;
    atomic_int_fast64_t alloc_bytes;
    atomic_bool enabled;
    /* Full implementation would include hash table for tracking allocations */
};

static hala_leak_detector_t g_global_leak_detector = {0};

hala_leak_detector_t* hala_leak_detector_global(void) {
    return &g_global_leak_detector;
}

void hala_leak_detector_set_enabled(bool enabled) {
    atomic_store(&g_global_leak_detector.enabled, enabled);
}

bool hala_leak_detector_is_enabled(void) {
    return atomic_load(&g_global_leak_detector.enabled);
}

/* Additional functions would track allocations in a thread-safe hash table */

/* ════════════════════════════════════════════════════════════════════
 *  3. Performance Profiler - Stub Implementation
 * ════════════════════════════════════════════════════════════════════ */

struct hala_profiler {
    atomic_bool enabled;
    /* Full implementation would include region tracking data structures */
};

static hala_profiler_t g_global_profiler = {0};

hala_profiler_t* hala_profiler_global(void) {
    return &g_global_profiler;
}

void hala_profiler_set_enabled(bool enabled) {
    atomic_store(&g_global_profiler.enabled, enabled);
}

bool hala_profiler_is_enabled(void) {
    return atomic_load(&g_global_profiler.enabled);
}

/* ════════════════════════════════════════════════════════════════════
 *  4. Resource Monitoring
 * ════════════════════════════════════════════════════════════════════ */

void hala_resource_snapshot_capture(hala_resource_snapshot_t* snapshot) {
    if (!snapshot) return;
    memset(snapshot, 0, sizeof(*snapshot));

#ifdef _WIN32
    MEMORYSTATUSEX mem_status;
    mem_status.dwLength = sizeof(mem_status);
    if (GlobalMemoryStatusEx(&mem_status)) {
        snapshot->mem_total_bytes = mem_status.ullTotalPhys;
        snapshot->mem_available_bytes = mem_status.ullAvailPhys;
        snapshot->mem_used_bytes = mem_status.ullTotalPhys - mem_status.ullAvailPhys;
        snapshot->mem_usage_percent = (double)snapshot->mem_used_bytes / snapshot->mem_total_bytes * 100.0;
    }

    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        snapshot->proc_rss_bytes = pmc.WorkingSetSize;
        snapshot->proc_vms_bytes = pmc.PagefileUsage;
    }

    SYSTEM_INFO sys_info;
    GetSystemInfo(&sys_info);
    snapshot->cpu_count = sys_info.dwNumberOfProcessors;
#else
    /* Linux/Unix implementation using /proc filesystem */
    FILE* fp = fopen("/proc/meminfo", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            if (sscanf(line, "MemTotal: %lld kB", &snapshot->mem_total_bytes) == 1) {
                snapshot->mem_total_bytes *= 1024;
            } else if (sscanf(line, "MemAvailable: %lld kB", &snapshot->mem_available_bytes) == 1) {
                snapshot->mem_available_bytes *= 1024;
            }
        }
        fclose(fp);
        snapshot->mem_used_bytes = snapshot->mem_total_bytes - snapshot->mem_available_bytes;
        if (snapshot->mem_total_bytes > 0) {
            snapshot->mem_usage_percent = (double)snapshot->mem_used_bytes / snapshot->mem_total_bytes * 100.0;
        }
    }

    snapshot->cpu_count = sysconf(_SC_NPROCESSORS_ONLN);
#endif

    snapshot->timestamp_us = hala_get_timestamp_us();
}

/* ════════════════════════════════════════════════════════════════════
 *  5. Debug System
 * ════════════════════════════════════════════════════════════════════ */

static atomic_uint_fast32_t g_debug_flags = 0;

void hala_debug_set_flags(uint32_t flags) {
    atomic_store(&g_debug_flags, flags);
}

uint32_t hala_debug_get_flags(void) {
    return atomic_load(&g_debug_flags);
}

bool hala_debug_is_enabled(hala_debug_flags_t flag) {
    return (atomic_load(&g_debug_flags) & flag) != 0;
}

void hala_debug_init_from_env(void) {
    const char* debug_env = getenv("HALA_DEBUG");
    if (!debug_env) return;

    uint32_t flags = 0;
    if (strstr(debug_env, "memory")) flags |= HALA_DEBUG_MEMORY;
    if (strstr(debug_env, "locks")) flags |= HALA_DEBUG_LOCKS;
    if (strstr(debug_env, "performance")) flags |= HALA_DEBUG_PERFORMANCE;
    if (strstr(debug_env, "all")) flags = HALA_DEBUG_ALL;

    hala_debug_set_flags(flags);

    if (flags & HALA_DEBUG_MEMORY) {
        hala_leak_detector_set_enabled(true);
    }
    if (flags & HALA_DEBUG_PERFORMANCE) {
        hala_profiler_set_enabled(true);
    }
}

void hala_debug_shutdown(void) {
    uint32_t flags = hala_debug_get_flags();

    if (flags & HALA_DEBUG_MEMORY) {
        hala_leak_detector_t* detector = hala_leak_detector_global();
        const char* output = getenv("HALA_DEBUG_OUTPUT");
        char path[512];
        snprintf(path, sizeof(path), "%s/leak_report.txt",
                 output ? output : ".");
        hala_leak_detector_report(detector, path);
    }

    if (flags & HALA_DEBUG_PERFORMANCE) {
        hala_profiler_t* profiler = hala_profiler_global();
        const char* output = getenv("HALA_DEBUG_OUTPUT");
        char path[512];
        snprintf(path, sizeof(path), "%s/profile_report.txt",
                 output ? output : ".");
        hala_profiler_report(profiler, path);
    }
}

/* ════════════════════════════════════════════════════════════════════
 *  6. Crash Report Generation
 * ════════════════════════════════════════════════════════════════════ */

void hala_crash_report_generate(
    hala_crash_report_t* report,
    const char* trigger_msg)
{
    if (!report) return;
    memset(report, 0, sizeof(*report));

    hala_crash_evidence_capture(&report->evidence, trigger_msg);
    hala_resource_snapshot_capture(&report->resources);

    if (hala_leak_detector_is_enabled()) {
        hala_leak_detector_t* detector = hala_leak_detector_global();
        report->leak_count = hala_leak_detector_alloc_count(detector);
        report->leak_bytes = hala_leak_detector_alloc_bytes(detector);
    }
}

void hala_crash_report_write(
    const hala_crash_report_t* report,
    const char* output_path)
{
    if (!report || !output_path) return;

    FILE* fp = fopen(output_path, "w");
    if (!fp) return;

    fprintf(fp, "=== HaLa Crash Report ===\n\n");
    fprintf(fp, "Trigger: %s\n", report->evidence.trigger_msg);
    fprintf(fp, "Timestamp: %lld us\n", (long long)report->evidence.timestamp_us);
    fprintf(fp, "Thread ID: %u\n\n", report->evidence.thread_id);

    fprintf(fp, "Memory Statistics:\n");
    fprintf(fp, "  Allocations: %lld\n", (long long)report->evidence.mem_alloc_count);
    fprintf(fp, "  Frees: %lld\n", (long long)report->evidence.mem_free_count);
    fprintf(fp, "  Bytes Allocated: %lld\n", (long long)report->evidence.mem_bytes_allocated);
    fprintf(fp, "  Peak Bytes: %lld\n", (long long)report->evidence.mem_peak_bytes);
    fprintf(fp, "  Leaks: %d allocations, %lld bytes\n\n",
            report->leak_count, (long long)report->leak_bytes);

    fprintf(fp, "Resource Usage:\n");
    fprintf(fp, "  CPU Count: %d\n", report->resources.cpu_count);
    fprintf(fp, "  Memory Total: %lld bytes\n", (long long)report->resources.mem_total_bytes);
    fprintf(fp, "  Memory Used: %lld bytes (%.1f%%)\n",
            (long long)report->resources.mem_used_bytes,
            report->resources.mem_usage_percent);
    fprintf(fp, "  Process RSS: %lld bytes\n", (long long)report->resources.proc_rss_bytes);

    fclose(fp);
}
