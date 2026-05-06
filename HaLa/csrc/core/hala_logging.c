/**
 * hala_logging.c - Advanced Logging System Implementation
 */
#include "hala_logging.h"
#include "hala_memory.h"
#include "hala_platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdatomic.h>

#ifdef _WIN32
#include <windows.h>
#include <process.h>
#else
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#endif

/* ════════════════════════════════════════════════════════════════════
 *  Internal Structures
 * ════════════════════════════════════════════════════════════════════ */

struct hala_log_sink {
    hala_log_sink_type_t type;
    hala_log_format_t    format;
    hala_log_level_t     min_level;

    union {
        struct {
            FILE* stdout_fp;
            FILE* stderr_fp;
        } console;

        struct {
            FILE*                fp;
            char                 path[256];
            hala_log_rotation_t  rotation;
            int64_t              current_size;
            int32_t              rotation_count;
        } file;

        struct {
            hala_log_sink_fn callback;
            void*            user_data;
        } callback;
    } data;

    atomic_int ref_count;
};

#define HALA_LOG_QUEUE_SIZE 4096

typedef struct {
    hala_log_entry_t entries[HALA_LOG_QUEUE_SIZE];
    atomic_int       head;
    atomic_int       tail;
    atomic_int       count;
} hala_log_queue_t;

struct hala_logger {
    char             name[64];
    hala_log_level_t global_level;
    hala_log_level_t domain_levels[32];

    hala_log_sink_t* sinks[16];
    int32_t          sink_count;

    bool             async_mode;
    hala_log_queue_t queue;

#ifdef _WIN32
    HANDLE           worker_thread;
    HANDLE           shutdown_event;
#else
    pthread_t        worker_thread;
    atomic_bool      shutdown_flag;
#endif

    atomic_int       ref_count;
};

static hala_logger_t* g_default_logger = NULL;
static atomic_bool    g_logger_initialized = false;

/* ════════════════════════════════════════════════════════════════════
 *  Utility Functions
 * ════════════════════════════════════════════════════════════════════ */

static int64_t hala_get_timestamp_us(void) {
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    uint64_t t = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return (int64_t)(t / 10);
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (int64_t)tv.tv_sec * 1000000 + tv.tv_usec;
#endif
}

static uint32_t hala_get_thread_id(void) {
#ifdef _WIN32
    return (uint32_t)GetCurrentThreadId();
#else
    return (uint32_t)pthread_self();
#endif
}

const char* hala_log_level_name(hala_log_level_t level) {
    switch (level) {
        case HALA_LOG_LEVEL_TRACE: return "TRACE";
        case HALA_LOG_LEVEL_DEBUG: return "DEBUG";
        case HALA_LOG_LEVEL_INFO:  return "INFO";
        case HALA_LOG_LEVEL_WARN:  return "WARN";
        case HALA_LOG_LEVEL_ERROR: return "ERROR";
        case HALA_LOG_LEVEL_FATAL: return "FATAL";
        case HALA_LOG_LEVEL_OFF:   return "OFF";
        default: return "UNKNOWN";
    }
}

int hala_log_level_from_string(const char* str) {
    if (!str) return -1;
    if (strcasecmp(str, "TRACE") == 0) return HALA_LOG_LEVEL_TRACE;
    if (strcasecmp(str, "DEBUG") == 0) return HALA_LOG_LEVEL_DEBUG;
    if (strcasecmp(str, "INFO") == 0) return HALA_LOG_LEVEL_INFO;
    if (strcasecmp(str, "WARN") == 0) return HALA_LOG_LEVEL_WARN;
    if (strcasecmp(str, "ERROR") == 0) return HALA_LOG_LEVEL_ERROR;
    if (strcasecmp(str, "FATAL") == 0) return HALA_LOG_LEVEL_FATAL;
    if (strcasecmp(str, "OFF") == 0) return HALA_LOG_LEVEL_OFF;
    return -1;
}

static void format_log_entry_text(const hala_log_entry_t* entry, char* buf, size_t size) {
    time_t t = entry->timestamp_us / 1000000;
    struct tm tm;
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif

    int offset = snprintf(buf, size, "[%04d-%02d-%02d %02d:%02d:%02d.%06lld] [%s] [%s] [%s:%d] ",
        tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
        tm.tm_hour, tm.tm_min, tm.tm_sec,
        (long long)(entry->timestamp_us % 1000000),
        hala_log_level_name(entry->level),
        hala_domain_name(entry->domain),
        entry->file, entry->line);

    if (offset < (int)size) {
        snprintf(buf + offset, size - offset, "%s", entry->message);
    }
}

static void format_log_entry_json(const hala_log_entry_t* entry, char* buf, size_t size) {
    snprintf(buf, size,
        "{\"timestamp\":%lld,\"level\":\"%s\",\"domain\":\"%s\","
        "\"file\":\"%s\",\"line\":%d,\"thread\":%u,\"message\":\"%s\"}",
        (long long)entry->timestamp_us,
        hala_log_level_name(entry->level),
        hala_domain_name(entry->domain),
        entry->file, entry->line, entry->thread_id,
        entry->message);
}

/* Sink implementations */
hala_log_sink_t* hala_log_sink_console_create(hala_log_format_t format) {
    hala_log_sink_t* sink = (hala_log_sink_t*)hala_malloc(sizeof(hala_log_sink_t));
    if (!sink) return NULL;

    memset(sink, 0, sizeof(*sink));
    sink->type = HALA_LOG_SINK_CONSOLE;
    sink->format = format;
    sink->min_level = HALA_LOG_LEVEL_TRACE;
    sink->data.console.stdout_fp = stdout;
    sink->data.console.stderr_fp = stderr;
    atomic_init(&sink->ref_count, 1);

    return sink;
}
