/**
 * hala_logging.h - Advanced Logging System
 *
 * Provides multi-level structured logging with:
 * - 6 log levels (TRACE/DEBUG/INFO/WARN/ERROR/FATAL)
 * - Structured logging with key-value pairs
 * - Multiple output sinks (file, console, callback)
 * - Log rotation and archiving
 * - Performance logging and profiling
 * - Thread-safe operation
 * - Low overhead (< 50ns when disabled)
 */
#ifndef HALA_LOGGING_H
#define HALA_LOGGING_H

#include "hala_platform.h"
#include "hala_runtime.h"
#include <stdarg.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Log Levels
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_LOG_LEVEL_TRACE = 0,  /**< Detailed trace for debugging       */
    HALA_LOG_LEVEL_DEBUG = 1,  /**< Debug information                  */
    HALA_LOG_LEVEL_INFO  = 2,  /**< Informational messages             */
    HALA_LOG_LEVEL_WARN  = 3,  /**< Warning messages                   */
    HALA_LOG_LEVEL_ERROR = 4,  /**< Error messages                     */
    HALA_LOG_LEVEL_FATAL = 5,  /**< Fatal errors (program will abort)  */
    HALA_LOG_LEVEL_OFF   = 6,  /**< Logging disabled                   */
} hala_log_level_t;

/** Get human-readable name for log level. */
HALA_EXPORT const char* hala_log_level_name(hala_log_level_t level);

/** Parse log level from string (case-insensitive). Returns -1 on error. */
HALA_EXPORT int hala_log_level_from_string(const char* str);

/* ════════════════════════════════════════════════════════════════════
 *  2. Structured Log Entry
 * ════════════════════════════════════════════════════════════════════ */

#define HALA_LOG_MSG_MAX      512
#define HALA_LOG_CONTEXT_MAX  128
#define HALA_LOG_KV_MAX       16

/** Key-value pair for structured logging. */
typedef struct {
    char key[32];
    char value[64];
} hala_log_kv_t;

/** Complete log entry with metadata. */
typedef struct {
    hala_log_level_t    level;
    int64_t             timestamp_us;
    uint32_t            thread_id;
    hala_error_domain_t domain;
    const char*         file;
    int                 line;
    const char*         func;
    char                context[HALA_LOG_CONTEXT_MAX];
    char                message[HALA_LOG_MSG_MAX];
    hala_log_kv_t       kv_pairs[HALA_LOG_KV_MAX];
    int32_t             kv_count;
} hala_log_entry_t;

/* ════════════════════════════════════════════════════════════════════
 *  3. Log Sinks (output destinations)
 * ════════════════════════════════════════════════════════════════════ */

typedef struct hala_log_sink hala_log_sink_t;

/** Callback for custom log sinks. */
typedef void (*hala_log_sink_fn)(
    const hala_log_entry_t* entry,
    void*                   user_data);

/** Sink types. */
typedef enum {
    HALA_LOG_SINK_CONSOLE,   /**< stdout/stderr                    */
    HALA_LOG_SINK_FILE,      /**< File with rotation               */
    HALA_LOG_SINK_CALLBACK,  /**< User-provided callback           */
    HALA_LOG_SINK_SYSLOG,    /**< System log (Unix)                */
} hala_log_sink_type_t;

/** Log format options. */
typedef enum {
    HALA_LOG_FORMAT_TEXT,      /**< Human-readable text            */
    HALA_LOG_FORMAT_JSON,      /**< JSON structured format         */
    HALA_LOG_FORMAT_COMPACT,   /**< Compact single-line format     */
} hala_log_format_t;

/** File rotation policy. */
typedef struct {
    int64_t max_file_size;     /**< Max bytes per file (0=unlimited) */
    int32_t max_file_count;    /**< Max rotated files to keep        */
    bool    compress_rotated;  /**< Compress old files with gzip     */
} hala_log_rotation_t;

/** Create console sink (stdout for INFO+, stderr for WARN+). */
HALA_EXPORT hala_log_sink_t* hala_log_sink_console_create(
    hala_log_format_t format);

/** Create file sink with rotation. */
HALA_EXPORT hala_log_sink_t* hala_log_sink_file_create(
    const char*              path,
    hala_log_format_t        format,
    const hala_log_rotation_t* rotation);

/** Create callback sink. */
HALA_EXPORT hala_log_sink_t* hala_log_sink_callback_create(
    hala_log_sink_fn callback,
    void*            user_data);

/** Destroy sink. NULL-safe. */
HALA_EXPORT void hala_log_sink_destroy(hala_log_sink_t* sink);

/** Set minimum level for this sink. */
HALA_EXPORT void hala_log_sink_set_level(
    hala_log_sink_t* sink,
    hala_log_level_t min_level);

/** Flush buffered output. */
HALA_EXPORT void hala_log_sink_flush(hala_log_sink_t* sink);

/* ════════════════════════════════════════════════════════════════════
 *  4. Logger Configuration
 * ════════════════════════════════════════════════════════════════════ */

typedef struct hala_logger hala_logger_t;

/** Create a new logger. */
HALA_EXPORT hala_logger_t* hala_logger_create(const char* name);

/** Destroy logger. NULL-safe. */
HALA_EXPORT void hala_logger_destroy(hala_logger_t* logger);

/** Add a sink to the logger. Logger takes ownership. */
HALA_EXPORT void hala_logger_add_sink(
    hala_logger_t*   logger,
    hala_log_sink_t* sink);

/** Set global minimum log level. */
HALA_EXPORT void hala_logger_set_level(
    hala_logger_t*   logger,
    hala_log_level_t level);

/** Set log level for specific domain. */
HALA_EXPORT void hala_logger_set_domain_level(
    hala_logger_t*      logger,
    hala_error_domain_t domain,
    hala_log_level_t    level);

/** Enable/disable async logging (uses background thread). */
HALA_EXPORT void hala_logger_set_async(
    hala_logger_t* logger,
    bool           async);

/** Flush all sinks. */
HALA_EXPORT void hala_logger_flush(hala_logger_t* logger);

/* ════════════════════════════════════════════════════════════════════
 *  5. Global Logger Management
 * ════════════════════════════════════════════════════════════════════ */

/** Get the global default logger. Created on first access. */
HALA_EXPORT hala_logger_t* hala_logger_default(void);

/** Set the global default logger. Takes ownership. */
HALA_EXPORT void hala_logger_set_default(hala_logger_t* logger);

/** Initialize logging from environment variables:
 *  - HALA_LOG_LEVEL: global level (TRACE/DEBUG/INFO/WARN/ERROR/FATAL)
 *  - HALA_LOG_FILE: log file path
 *  - HALA_LOG_FORMAT: format (TEXT/JSON/COMPACT)
 *  - HALA_LOG_ASYNC: enable async (0/1)
 */
HALA_EXPORT void hala_logger_init_from_env(void);

/** Shutdown logging system, flush all buffers. */
HALA_EXPORT void hala_logger_shutdown(void);

/* ════════════════════════════════════════════════════════════════════
 *  6. Core Logging Functions
 * ════════════════════════════════════════════════════════════════════ */

/** Log a message with full metadata. */
HALA_EXPORT void hala_log(
    hala_log_level_t    level,
    hala_error_domain_t domain,
    const char*         file,
    int                 line,
    const char*         func,
    const char*         fmt,
    ...);

/** Log with va_list. */
HALA_EXPORT void hala_logv(
    hala_log_level_t    level,
    hala_error_domain_t domain,
    const char*         file,
    int                 line,
    const char*         func,
    const char*         fmt,
    va_list             args);

/** Log with structured key-value pairs. */
HALA_EXPORT void hala_log_structured(
    hala_log_level_t    level,
    hala_error_domain_t domain,
    const char*         file,
    int                 line,
    const char*         func,
    const char*         message,
    const hala_log_kv_t* kv_pairs,
    int32_t             kv_count);

/** Check if a log level is enabled (for avoiding expensive formatting). */
HALA_EXPORT bool hala_log_is_enabled(
    hala_log_level_t    level,
    hala_error_domain_t domain);

/* ════════════════════════════════════════════════════════════════════
 *  7. Convenience Macros
 * ════════════════════════════════════════════════════════════════════ */

#define HALA_LOG(level, domain, fmt, ...) \
    hala_log((level), (domain), __FILE__, __LINE__, __func__, (fmt), ##__VA_ARGS__)

#define HALA_LOG_TRACE_D(domain, fmt, ...) \
    HALA_LOG(HALA_LOG_LEVEL_TRACE, (domain), (fmt), ##__VA_ARGS__)

#define HALA_LOG_DEBUG_D(domain, fmt, ...) \
    HALA_LOG(HALA_LOG_LEVEL_DEBUG, (domain), (fmt), ##__VA_ARGS__)

#define HALA_LOG_INFO_D(domain, fmt, ...) \
    HALA_LOG(HALA_LOG_LEVEL_INFO, (domain), (fmt), ##__VA_ARGS__)

#define HALA_LOG_WARN_D(domain, fmt, ...) \
    HALA_LOG(HALA_LOG_LEVEL_WARN, (domain), (fmt), ##__VA_ARGS__)

#define HALA_LOG_ERROR_D(domain, fmt, ...) \
    HALA_LOG(HALA_LOG_LEVEL_ERROR, (domain), (fmt), ##__VA_ARGS__)

#define HALA_LOG_FATAL_D(domain, fmt, ...) \
    HALA_LOG(HALA_LOG_LEVEL_FATAL, (domain), (fmt), ##__VA_ARGS__)

/* Structured logging builder pattern */
#define HALA_LOG_STRUCT_BEGIN(level, domain, msg) do { \
    hala_log_kv_t hala__kv_[HALA_LOG_KV_MAX]; \
    int32_t hala__kv_count_ = 0; \
    const char* hala__msg_ = (msg); \
    hala_log_level_t hala__level_ = (level); \
    hala_error_domain_t hala__domain_ = (domain)

#define HALA_LOG_STRUCT_KV(k, v) do { \
    if (hala__kv_count_ < HALA_LOG_KV_MAX) { \
        snprintf(hala__kv_[hala__kv_count_].key, 32, "%s", (k)); \
        snprintf(hala__kv_[hala__kv_count_].value, 64, "%s", (v)); \
        hala__kv_count_++; \
    } \
} while (0)

#define HALA_LOG_STRUCT_KV_INT(k, v) do { \
    if (hala__kv_count_ < HALA_LOG_KV_MAX) { \
        snprintf(hala__kv_[hala__kv_count_].key, 32, "%s", (k)); \
        snprintf(hala__kv_[hala__kv_count_].value, 64, "%lld", (long long)(v)); \
        hala__kv_count_++; \
    } \
} while (0)

#define HALA_LOG_STRUCT_KV_FLOAT(k, v) do { \
    if (hala__kv_count_ < HALA_LOG_KV_MAX) { \
        snprintf(hala__kv_[hala__kv_count_].key, 32, "%s", (k)); \
        snprintf(hala__kv_[hala__kv_count_].value, 64, "%.6g", (double)(v)); \
        hala__kv_count_++; \
    } \
} while (0)

#define HALA_LOG_STRUCT_END() \
    hala_log_structured(hala__level_, hala__domain_, __FILE__, __LINE__, \
                        __func__, hala__msg_, hala__kv_, hala__kv_count_); \
} while (0)

/* ════════════════════════════════════════════════════════════════════
 *  8. Performance Logging
 * ════════════════════════════════════════════════════════════════════ */

/** Performance event types. */
typedef enum {
    HALA_PERF_FUNCTION_CALL,
    HALA_PERF_KERNEL_LAUNCH,
    HALA_PERF_MEMORY_ALLOC,
    HALA_PERF_MEMORY_FREE,
    HALA_PERF_IO_READ,
    HALA_PERF_IO_WRITE,
    HALA_PERF_LOCK_ACQUIRE,
    HALA_PERF_LOCK_RELEASE,
} hala_perf_event_type_t;

/** Performance event record. */
typedef struct {
    hala_perf_event_type_t type;
    const char*            name;
    int64_t                start_us;
    int64_t                end_us;
    int64_t                duration_us;
    uint32_t               thread_id;
    int64_t                bytes;        /**< For memory/IO events */
    const char*            file;
    int                    line;
} hala_perf_event_t;

/** Performance logger (separate from main logger). */
typedef struct hala_perf_logger hala_perf_logger_t;

/** Create performance logger. */
HALA_EXPORT hala_perf_logger_t* hala_perf_logger_create(
    const char* output_path);

/** Destroy performance logger. */
HALA_EXPORT void hala_perf_logger_destroy(hala_perf_logger_t* perf);

/** Record a performance event. */
HALA_EXPORT void hala_perf_logger_record(
    hala_perf_logger_t*    perf,
    const hala_perf_event_t* event);

/** Get global performance logger. */
HALA_EXPORT hala_perf_logger_t* hala_perf_logger_default(void);

/** Enable/disable performance logging. */
HALA_EXPORT void hala_perf_logger_set_enabled(bool enabled);

/** Check if performance logging is enabled. */
HALA_EXPORT bool hala_perf_logger_is_enabled(void);

/* Performance timing scope helper */
typedef struct {
    const char* name;
    int64_t     start_us;
    const char* file;
    int         line;
} hala_perf_scope_t;

HALA_EXPORT void hala_perf_scope_begin(
    hala_perf_scope_t* scope,
    const char*        name,
    const char*        file,
    int                line);

HALA_EXPORT void hala_perf_scope_end(hala_perf_scope_t* scope);

#define HALA_PERF_SCOPE(name) \
    hala_perf_scope_t hala__perf_scope_; \
    hala_perf_scope_begin(&hala__perf_scope_, (name), __FILE__, __LINE__); \
    for (int hala__perf_once_ = 1; hala__perf_once_; \
         hala__perf_once_ = 0, hala_perf_scope_end(&hala__perf_scope_))

#ifdef __cplusplus
}
#endif

#endif /* HALA_LOGGING_H */
