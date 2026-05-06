/**
 * hala_runtime.h - HaLa Unified Runtime & Error Model
 *
 * Document: HaLa-PLAN-02, Topic 01
 * Frozen objects: runtime context, error domain, cancel token,
 *                 warning set, crash evidence, diagnostic snapshot.
 *
 * All shared libraries MUST use this single error propagation,
 * resource release, warning escalation and context passing semantic.
 * No shared library may define a second set of error codes,
 * panic semantics or thread-context protocol.
 */
#ifndef HALA_RUNTIME_H
#define HALA_RUNTIME_H

#include "hala_platform.h"
#include <stdarg.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Extended Status Codes (domain-segmented)
 *
 *  Layout: bits [31..24] = domain, bits [23..0] = code within domain.
 *  HALA_OK == 0 is the universal success value.
 * ════════════════════════════════════════════════════════════════════ */

/** Error domain identifiers (upper 8 bits of status). */
typedef enum {
    HALA_DOMAIN_CORE       = 0x00,  /**< Runtime, memory, platform        */
    HALA_DOMAIN_NUMERIC    = 0x01,  /**< Numeric kernels, special funcs   */
    HALA_DOMAIN_LINALG     = 0x02,  /**< Dense & sparse linear algebra    */
    HALA_DOMAIN_SPARSE     = 0x03,  /**< Sparse formats & preconditioners */
    HALA_DOMAIN_OPTIM      = 0x04,  /**< Optimization & auto-diff         */
    HALA_DOMAIN_STATS      = 0x05,  /**< Statistics, RNG, time-series     */
    HALA_DOMAIN_SIGNAL     = 0x06,  /**< Signal, FFT, filtering           */
    HALA_DOMAIN_IMAGE      = 0x07,  /**< Image, CV, video                 */
    HALA_DOMAIN_ODE        = 0x08,  /**< ODE/DAE, time-stepping           */
    HALA_DOMAIN_GRAPH      = 0x09,  /**< Graph & geometry engine          */
    HALA_DOMAIN_IO         = 0x0A,  /**< I/O & format codec               */
    HALA_DOMAIN_SCHED      = 0x0B,  /**< Task scheduling, work-stealing   */
    HALA_DOMAIN_SIMD       = 0x0C,  /**< SIMD & CPU micro-kernels         */
    HALA_DOMAIN_GPU        = 0x0D,  /**< GPU backend & device abstraction */
    HALA_DOMAIN_SYMBOL     = 0x0E,  /**< Symbolic bridge                  */
    HALA_DOMAIN_BIND       = 0x0F,  /**< Binding layer, plugins, version  */
    HALA_DOMAIN_FEM        = 0x10,  /**< PDE / FEM / multi-physics        */
    HALA_DOMAIN_CFD        = 0x11,  /**< CFD / thermal / CAE              */
    HALA_DOMAIN_EM         = 0x12,  /**< EM / RF / antenna / optics       */
    HALA_DOMAIN_CIRCUIT    = 0x13,  /**< Circuit / electronics / power    */
    HALA_DOMAIN_ROBOT      = 0x14,  /**< Robotics / autonomous / percept  */
    HALA_DOMAIN_GIS        = 0x15,  /**< GIS / remote-sensing / nav       */
    HALA_DOMAIN_FINANCE    = 0x16,  /**< Finance / econometrics           */
    HALA_DOMAIN_GRAPHMINE  = 0x17,  /**< Graph mining / network science   */
    HALA_DOMAIN_TEXT       = 0x18,  /**< Text / NLP / knowledge           */
    HALA_DOMAIN_BIO        = 0x19,  /**< Bioinformatics / medical imaging */
    HALA_DOMAIN_PARALLEL   = 0x1A,  /**< Parallel / GPU accel plan        */
    HALA_DOMAIN_QUANTUM    = 0x1B,  /**< Quantum computing / frontier sim */
    HALA_DOMAIN_USER       = 0xFF,  /**< User / plugin defined            */
} hala_error_domain_t;

/** Build a status code from domain + local code. */
#define HALA_STATUS_MAKE(domain, code) \
    ((hala_status_t)(((int32_t)(domain) << 24) | ((int32_t)(code) & 0x00FFFFFF)))

/** Extract domain from status. */
#define HALA_STATUS_DOMAIN(s) ((hala_error_domain_t)(((int32_t)(s) >> 24) & 0xFF))

/** Extract local code from status. */
#define HALA_STATUS_CODE(s)   ((int32_t)(s) & 0x00FFFFFF)

/**
 * Core-domain status codes (HALA_DOMAIN_CORE).
 * Legacy codes (HALA_OK .. HALA_ERR_NOT_IMPLEMENTED) remain at their
 * original negative values for backward compatibility.  New codes use
 * the domain-segmented layout.
 */
enum {
    /* ── legacy (kept for ABI compat) ── */
    /* HALA_OK                =  0, already in hala_platform.h */
    /* HALA_ERR_NULL_PTR      = -1, */
    /* HALA_ERR_ALLOC         = -2, */
    /* HALA_ERR_SHAPE         = -3, */
    /* HALA_ERR_DTYPE         = -4, */
    /* HALA_ERR_INDEX         = -5, */
    /* HALA_ERR_SINGULAR      = -6, */
    /* HALA_ERR_CONVERGENCE   = -7, */
    /* HALA_ERR_INVALID_ARG   = -8, */
    /* HALA_ERR_NOT_IMPLEMENTED = -9, */

    /* ── new core codes ── */
    HALA_ERR_CANCELLED     = -10,  /**< Operation cancelled via token    */
    HALA_ERR_TIMEOUT       = -11,  /**< Operation timed out              */
    HALA_ERR_OVERFLOW      = -12,  /**< Arithmetic / buffer overflow     */
    HALA_ERR_UNDERFLOW     = -13,  /**< Arithmetic underflow             */
    HALA_ERR_IO            = -14,  /**< I/O failure                      */
    HALA_ERR_PERMISSION    = -15,  /**< Insufficient permission          */
    HALA_ERR_STATE         = -16,  /**< Invalid state / not initialized  */
    HALA_ERR_UNSUPPORTED   = -17,  /**< Feature not supported on hw/os   */
    HALA_ERR_INTERNAL      = -18,  /**< Internal logic error (bug)       */
    HALA_ERR_RESOURCE      = -19,  /**< Resource exhausted               */
    HALA_ERR_ABI           = -20,  /**< ABI version mismatch             */
    HALA_ERR_PLUGIN        = -21,  /**< Plugin load / call failure       */
    HALA_ERR_FORMAT        = -22,  /**< Data format / parse error        */
    HALA_ERR_DEVICE        = -23,  /**< Device (GPU/accel) error         */
    HALA_ERR_NUMERICAL     = -24,  /**< Generic numerical failure        */
};

/** Get human-readable name for a status code. Thread-safe. */
HALA_EXPORT const char* hala_status_name(hala_status_t status);

/** Get human-readable name for an error domain. Thread-safe. */
HALA_EXPORT const char* hala_domain_name(hala_error_domain_t domain);

/* ════════════════════════════════════════════════════════════════════
 *  2. Error Object (rich, chainable)
 * ════════════════════════════════════════════════════════════════════ */

/** Maximum length of an error message (including NUL). */
#define HALA_ERROR_MSG_MAX  256

/** Maximum depth of nested error chain. */
#define HALA_ERROR_CHAIN_MAX 8

/** Source location snapshot. */
typedef struct {
    const char* file;       /**< __FILE__ (static string, not owned) */
    int         line;       /**< __LINE__                            */
    const char* func;       /**< __func__ (static string, not owned) */
} hala_source_loc_t;

/**
 * Rich error object.
 * Allocated on the heap; ownership follows single-owner rule.
 * The `cause` pointer forms a singly-linked chain (max depth
 * HALA_ERROR_CHAIN_MAX).  Destroying the head destroys the chain.
 */
typedef struct hala_error {
    hala_error_domain_t domain;
    hala_status_t       status;
    char                message[HALA_ERROR_MSG_MAX];
    hala_source_loc_t   location;
    struct hala_error*  cause;          /**< Inner / wrapped error    */
    uint32_t            chain_depth;    /**< 0 = leaf, increments up  */
    int64_t             timestamp_us;   /**< Microseconds since epoch */
} hala_error_t;

/** Create a new error. Caller owns the returned pointer. */
HALA_EXPORT hala_error_t* hala_error_create(
    hala_error_domain_t domain,
    hala_status_t       status,
    const char*         message,
    const char*         file,
    int                 line,
    const char*         func);

/** Create a new error with printf-style formatting. */
HALA_EXPORT hala_error_t* hala_error_createf(
    hala_error_domain_t domain,
    hala_status_t       status,
    const char*         file,
    int                 line,
    const char*         func,
    const char*         fmt, ...);

/** Wrap an existing error as the cause of a new outer error. */
HALA_EXPORT hala_error_t* hala_error_wrap(
    hala_error_t*       cause,
    hala_error_domain_t domain,
    hala_status_t       status,
    const char*         message,
    const char*         file,
    int                 line,
    const char*         func);

/** Destroy error and its entire cause chain. NULL-safe. */
HALA_EXPORT void hala_error_destroy(hala_error_t* err);

/**
 * Format the full error chain into `buf`.
 * Returns the number of characters written (excluding NUL),
 * or the required size if buf_size is too small.
 */
HALA_EXPORT int hala_error_format(
    const hala_error_t* err,
    char*               buf,
    size_t              buf_size);

/** Print the full error chain to stderr. NULL-safe. */
HALA_EXPORT void hala_error_fprint(const hala_error_t* err);

/* ════════════════════════════════════════════════════════════════════
 *  3. Cancel Token
 * ════════════════════════════════════════════════════════════════════ */

/** Callback invoked when a cancel token is triggered. */
typedef void (*hala_cancel_callback_fn)(void* user_data);

/** Maximum number of cancel callbacks per token. */
#define HALA_CANCEL_CB_MAX 16

typedef struct {
    volatile int32_t    cancelled;      /**< Atomic flag: 0=active, 1=cancelled */
    char                reason[128];    /**< Human-readable cancel reason       */
    int64_t             cancel_time_us; /**< When cancellation was requested    */

    /* Callback registry */
    hala_cancel_callback_fn callbacks[HALA_CANCEL_CB_MAX];
    void*                   cb_userdata[HALA_CANCEL_CB_MAX];
    int32_t                 cb_count;

    volatile int32_t    ref_count;      /**< Reference count for shared use     */
} hala_cancel_token_t;

/** Create a new cancel token (ref_count = 1). */
HALA_EXPORT hala_cancel_token_t* hala_cancel_token_create(void);

/** Increment reference count. Returns the token for chaining. */
HALA_EXPORT hala_cancel_token_t* hala_cancel_token_ref(hala_cancel_token_t* token);

/** Decrement reference count; destroy when it reaches 0. NULL-safe. */
HALA_EXPORT void hala_cancel_token_unref(hala_cancel_token_t* token);

/** Request cancellation. Fires all registered callbacks. Thread-safe. */
HALA_EXPORT void hala_cancel_token_cancel(
    hala_cancel_token_t* token,
    const char*          reason);

/** Check if cancelled. Very cheap (single atomic load). */
HALA_EXPORT bool hala_cancel_token_is_cancelled(
    const hala_cancel_token_t* token);

/** Register a callback. Returns 0 on success, -1 if full. */
HALA_EXPORT int hala_cancel_token_on_cancel(
    hala_cancel_token_t*    token,
    hala_cancel_callback_fn callback,
    void*                   user_data);

/**
 * Check cancellation and return HALA_ERR_CANCELLED if triggered.
 * Intended for use inside compute loops.
 */
HALA_EXPORT hala_status_t hala_cancel_token_check(
    const hala_cancel_token_t* token);

/* ════════════════════════════════════════════════════════════════════
 *  4. Warning Set
 * ════════════════════════════════════════════════════════════════════ */

/** Warning severity levels. */
typedef enum {
    HALA_WARN_INFO     = 0,
    HALA_WARN_LOW      = 1,
    HALA_WARN_MEDIUM   = 2,
    HALA_WARN_HIGH     = 3,
    HALA_WARN_CRITICAL = 4,
} hala_warning_level_t;

/** Maximum warnings stored in a set before ring-buffer wraps. */
#define HALA_WARNING_SET_CAPACITY 64

/** Single warning entry. */
typedef struct {
    hala_warning_level_t level;
    hala_error_domain_t  domain;
    int32_t              code;
    char                 message[HALA_ERROR_MSG_MAX];
    const char*          file;
    int                  line;
    int64_t              timestamp_us;
} hala_warning_entry_t;

/** Ring-buffer based warning collector. */
typedef struct {
    hala_warning_entry_t entries[HALA_WARNING_SET_CAPACITY];
    int32_t              head;           /**< Next write position          */
    int32_t              count;          /**< Total warnings pushed        */
    int32_t              overflow_count; /**< Warnings lost to wrap-around */
    hala_warning_level_t min_level;      /**< Filter: ignore below this    */
} hala_warning_set_t;

/** Create a new warning set. */
HALA_EXPORT hala_warning_set_t* hala_warning_set_create(void);

/** Destroy a warning set. NULL-safe. */
HALA_EXPORT void hala_warning_set_destroy(hala_warning_set_t* ws);

/** Push a warning. Filtered by min_level. */
HALA_EXPORT void hala_warning_set_push(
    hala_warning_set_t*  ws,
    hala_warning_level_t level,
    hala_error_domain_t  domain,
    int32_t              code,
    const char*          message,
    const char*          file,
    int                  line);

/** Push a warning with printf-style formatting. */
HALA_EXPORT void hala_warning_set_pushf(
    hala_warning_set_t*  ws,
    hala_warning_level_t level,
    hala_error_domain_t  domain,
    int32_t              code,
    const char*          file,
    int                  line,
    const char*          fmt, ...);

/** Get stored warning count (min of total pushed and capacity). */
HALA_EXPORT int32_t hala_warning_set_stored_count(
    const hala_warning_set_t* ws);

/** Get total warnings pushed (including overflowed). */
HALA_EXPORT int32_t hala_warning_set_total_count(
    const hala_warning_set_t* ws);

/** Get overflow count. */
HALA_EXPORT int32_t hala_warning_set_overflow_count(
    const hala_warning_set_t* ws);

/** Get warning by index (0 = oldest stored). NULL if out of range. */
HALA_EXPORT const hala_warning_entry_t* hala_warning_set_get(
    const hala_warning_set_t* ws,
    int32_t                   index);

/** Clear all warnings. */
HALA_EXPORT void hala_warning_set_clear(hala_warning_set_t* ws);

/** Set minimum warning level filter. */
HALA_EXPORT void hala_warning_set_set_min_level(
    hala_warning_set_t*  ws,
    hala_warning_level_t level);

/** Print all stored warnings to stderr. */
HALA_EXPORT void hala_warning_set_fprint(const hala_warning_set_t* ws);

/* ════════════════════════════════════════════════════════════════════
 *  5. Crash Evidence
 * ════════════════════════════════════════════════════════════════════ */

/** Maximum stack frames captured. */
#define HALA_CRASH_STACK_MAX 64

typedef struct {
    /* Identity */
    uint32_t        thread_id;
    int64_t         timestamp_us;
    char            trigger_msg[HALA_ERROR_MSG_MAX];

    /* Stack trace */
    void*           stack_frames[HALA_CRASH_STACK_MAX];
    int32_t         stack_depth;

    /* Memory snapshot */
    int64_t         mem_alloc_count;
    int64_t         mem_free_count;
    int64_t         mem_bytes_allocated;
    int64_t         mem_peak_bytes;
    int64_t         mem_page_pool_total_pages;
    int64_t         mem_page_pool_active_pages;
    int64_t         mem_page_pool_cached_pages;
    int64_t         mem_page_pool_total_bytes;
    int64_t         mem_obj_pool_count;
    int64_t         mem_obj_pool_total_objects;
    int64_t         mem_obj_pool_active_objects;
    int64_t         mem_obj_pool_total_bytes;
    int64_t         mem_lease_active_count;
    int64_t         mem_lease_total_bytes;
    int64_t         mem_device_registered_backend_count;
    int64_t         mem_device_draining_backend_count;
    int64_t         mem_device_host_native_buffer_count;
    int64_t         mem_device_host_native_buffer_bytes;
    int64_t         mem_device_backend_native_buffer_count;
    int64_t         mem_device_backend_native_buffer_bytes;
    int64_t         mem_device_staging_fallback_buffer_count;
    int64_t         mem_device_staging_fallback_buffer_bytes;
    int64_t         mem_leak_count;
    int64_t         mem_leak_bytes;
    double          mem_fragmentation_ratio;

    /* Last error (if any) */
    hala_error_domain_t last_error_domain;
    hala_status_t       last_error_status;
    char                last_error_msg[HALA_ERROR_MSG_MAX];
} hala_crash_evidence_t;

/**
 * Capture crash evidence at the current point.
 * Fills `ev` with stack trace, memory stats, thread info.
 * `trigger_msg` is a human-readable description of what went wrong.
 */
HALA_EXPORT void hala_crash_evidence_capture(
    hala_crash_evidence_t* ev,
    const char*            trigger_msg);

/**
 * Dump crash evidence to a file.
 * If `path` is NULL, dumps to stderr.
 */
HALA_EXPORT void hala_crash_evidence_dump(
    const hala_crash_evidence_t* ev,
    const char*                  path);

/**
 * Format crash evidence into a buffer.
 * Returns required size if buf_size is too small.
 */
HALA_EXPORT int hala_crash_evidence_format(
    const hala_crash_evidence_t* ev,
    char*                        buf,
    size_t                       buf_size);

/* ════════════════════════════════════════════════════════════════════
 *  6. Diagnostic Snapshot
 * ════════════════════════════════════════════════════════════════════ */

typedef struct {
    /* Timestamp */
    int64_t  timestamp_us;

    /* Memory */
    int64_t  mem_alloc_count;
    int64_t  mem_free_count;
    int64_t  mem_bytes_current;
    int64_t  mem_peak_bytes;
    int64_t  mem_page_pool_total_pages;
    int64_t  mem_page_pool_active_pages;
    int64_t  mem_page_pool_cached_pages;
    int64_t  mem_page_pool_total_bytes;
    int64_t  mem_obj_pool_count;
    int64_t  mem_obj_pool_total_objects;
    int64_t  mem_obj_pool_active_objects;
    int64_t  mem_obj_pool_total_bytes;
    int64_t  mem_lease_active_count;
    int64_t  mem_lease_total_bytes;
    int64_t  mem_device_registered_backend_count;
    int64_t  mem_device_draining_backend_count;
    int64_t  mem_device_host_native_buffer_count;
    int64_t  mem_device_host_native_buffer_bytes;
    int64_t  mem_device_backend_native_buffer_count;
    int64_t  mem_device_backend_native_buffer_bytes;
    int64_t  mem_device_staging_fallback_buffer_count;
    int64_t  mem_device_staging_fallback_buffer_bytes;
    int64_t  mem_leak_count;
    int64_t  mem_leak_bytes;
    double   mem_fragmentation_ratio;

    /* Contexts */
    int32_t  active_context_count;
    int32_t  total_contexts_created;

    /* Warnings */
    int32_t  total_warnings;
    int32_t  warnings_by_level[5]; /**< Indexed by hala_warning_level_t */

    /* Cancel tokens */
    int32_t  active_cancel_tokens;
    int32_t  cancelled_count;

    /* Performance */
    int64_t  uptime_us;            /**< Since hala_init()               */
    uint32_t cpu_features;         /**< Bitmask of detected ISA         */
} hala_diagnostic_snapshot_t;

/** Capture a snapshot of the current runtime state. */
HALA_EXPORT void hala_diagnostic_snapshot_capture(
    hala_diagnostic_snapshot_t* snap);

/** Print diagnostic snapshot to stderr. */
HALA_EXPORT void hala_diagnostic_snapshot_fprint(
    const hala_diagnostic_snapshot_t* snap);

/** Format diagnostic snapshot into buffer. */
HALA_EXPORT int hala_diagnostic_snapshot_format(
    const hala_diagnostic_snapshot_t* snap,
    char*                             buf,
    size_t                            buf_size);

/* ════════════════════════════════════════════════════════════════════
 *  7. Runtime Context
 *
 *  Thread-local context stack.  Each thread has an implicit default
 *  context.  Users may push/pop scoped contexts for isolation.
 * ════════════════════════════════════════════════════════════════════ */

/** Log levels for context-scoped logging. */
typedef enum {
    HALA_LOG_LEVEL_TRACE = 0,
    HALA_LOG_LEVEL_DEBUG = 1,
    HALA_LOG_LEVEL_INFO  = 2,
    HALA_LOG_LEVEL_WARN  = 3,
    HALA_LOG_LEVEL_ERROR = 4,
    HALA_LOG_LEVEL_FATAL = 5,
    HALA_LOG_LEVEL_OFF   = 6,
} hala_log_level_t;

/** User-provided log sink callback. */
typedef void (*hala_log_sink_fn)(
    hala_log_level_t level,
    const char*      file,
    int              line,
    const char*      message,
    void*            user_data);

/** Maximum context stack depth per thread. */
#define HALA_CONTEXT_STACK_MAX 16

/**
 * Runtime context.
 *
 * Holds per-scope error state, warnings, cancel token, allocator
 * preference, log level and user data.  Contexts form a thread-local
 * stack; the topmost context is "current".
 */
typedef struct hala_context {
    /* Error state */
    hala_error_t*        last_error;     /**< Owned; NULL if no error      */
    hala_status_t        last_status;    /**< Quick-check without alloc    */

    /* Warning collector */
    hala_warning_set_t*  warnings;       /**< Owned                        */

    /* Cancellation */
    hala_cancel_token_t* cancel_token;   /**< Borrowed (ref-counted)       */

    /* Logging */
    hala_log_level_t     log_level;
    hala_log_sink_fn     log_sink;       /**< NULL = default stderr sink   */
    void*                log_sink_data;

    /* Identity */
    uint32_t             thread_id;
    uint32_t             context_id;     /**< Monotonic, for diagnostics   */
    const char*          scope_name;     /**< Human-readable scope label   */

    /* User extension */
    void*                user_data;

    /* Stack linkage (internal) */
    struct hala_context* parent;         /**< Previous context on stack    */
} hala_context_t;

/**
 * Create a new context.
 * If `scope_name` is NULL, a default name is generated.
 * The context is NOT automatically pushed onto the stack.
 */
HALA_EXPORT hala_context_t* hala_context_create(const char* scope_name);

/** Destroy a context. Must not be on the stack. NULL-safe. */
HALA_EXPORT void hala_context_destroy(hala_context_t* ctx);

/**
 * Get the current (topmost) context for this thread.
 * If no context has been pushed, returns the thread-default context.
 * Never returns NULL after hala_init().
 */
HALA_EXPORT hala_context_t* hala_context_current(void);

/** Push a context onto this thread's stack. */
HALA_EXPORT void hala_context_push(hala_context_t* ctx);

/**
 * Pop the topmost context from this thread's stack.
 * Returns the popped context (caller must destroy it or reuse it).
 * Returns NULL if only the default context remains.
 */
HALA_EXPORT hala_context_t* hala_context_pop(void);

/** Set the last error on the current context. Takes ownership of `err`. */
HALA_EXPORT void hala_context_set_error(hala_error_t* err);

/** Get the last error from the current context. Does NOT transfer ownership. */
HALA_EXPORT const hala_error_t* hala_context_get_error(void);

/** Clear the last error on the current context. */
HALA_EXPORT void hala_context_clear_error(void);

/** Get the last status from the current context. */
HALA_EXPORT hala_status_t hala_context_get_status(void);

/** Attach a cancel token to the current context (ref is incremented). */
HALA_EXPORT void hala_context_set_cancel_token(hala_cancel_token_t* token);

/** Set log level for the current context. */
HALA_EXPORT void hala_context_set_log_level(hala_log_level_t level);

/** Set custom log sink for the current context. */
HALA_EXPORT void hala_context_set_log_sink(
    hala_log_sink_fn sink,
    void*            user_data);

/* ════════════════════════════════════════════════════════════════════
 *  8. Logging (routed through current context)
 * ════════════════════════════════════════════════════════════════════ */

/** Log a message through the current context's sink. */
HALA_EXPORT void hala_runtime_log(
    hala_log_level_t level,
    const char*      file,
    int              line,
    const char*      fmt, ...);

/** Log with va_list. */
HALA_EXPORT void hala_runtime_logv(
    hala_log_level_t level,
    const char*      file,
    int              line,
    const char*      fmt,
    va_list          args);

/* ════════════════════════════════════════════════════════════════════
 *  9. Runtime Lifecycle (extends hala_init / hala_shutdown)
 * ════════════════════════════════════════════════════════════════════ */

/**
 * Initialize the runtime subsystem.
 * Called automatically by hala_init().  Idempotent, thread-safe.
 */
HALA_EXPORT void hala_runtime_init(void);

/**
 * Shutdown the runtime subsystem.
 * Called automatically by hala_shutdown().
 * Destroys all thread-default contexts, flushes logs.
 */
HALA_EXPORT void hala_runtime_shutdown(void);

/* ════════════════════════════════════════════════════════════════════
 *  10. Time Utilities (internal, exposed for diagnostics)
 * ════════════════════════════════════════════════════════════════════ */

/** Get current time in microseconds since Unix epoch. */
HALA_EXPORT int64_t hala_time_now_us(void);

/** Get monotonic time in microseconds (for elapsed measurements). */
HALA_EXPORT int64_t hala_time_monotonic_us(void);

/* ================================================================
 *  11. Stable Object Identity & References
 * ================================================================ */

#define HALA_OBJECT_LABEL_MAX    64
#define HALA_OBJECT_SCOPE_MAX    64
#define HALA_OBJECT_ID_TEXT_MAX  48

typedef struct {
    uint64_t hi;
    uint64_t lo;
} hala_object_id_t;

typedef struct {
    hala_object_id_t object_id;
    uint32_t         generation;
    char             object_type[HALA_OBJECT_LABEL_MAX];
    char             scope_name[HALA_OBJECT_SCOPE_MAX];
} hala_stable_ref_t;

HALA_EXPORT void hala_object_id_clear(hala_object_id_t* object_id);
HALA_EXPORT bool hala_object_id_is_nil(const hala_object_id_t* object_id);
HALA_EXPORT hala_object_id_t hala_object_id_generate(void);
HALA_EXPORT int hala_object_id_compare(
    const hala_object_id_t* lhs,
    const hala_object_id_t* rhs);
HALA_EXPORT int hala_object_id_format(
    const hala_object_id_t* object_id,
    char*                   buf,
    size_t                  buf_size);

HALA_EXPORT hala_status_t hala_stable_ref_init(
    hala_stable_ref_t* ref,
    const char*        object_type,
    const char*        scope_name);
HALA_EXPORT hala_status_t hala_stable_ref_rebind(
    hala_stable_ref_t* ref,
    uint32_t           generation,
    const char*        scope_name);
HALA_EXPORT int hala_stable_ref_format(
    const hala_stable_ref_t* ref,
    char*                    buf,
    size_t                   buf_size);

/* ================================================================
 *  12. Version Contracts & Migration Markers
 * ================================================================ */

#define HALA_VERSION_LABEL_MAX 32

typedef enum {
    HALA_COMPAT_EXACT        = 0,
    HALA_COMPAT_BACKWARD     = 1,
    HALA_COMPAT_FORWARD      = 2,
    HALA_COMPAT_INCOMPATIBLE = 3,
} hala_compat_level_t;

typedef enum {
    HALA_MIGRATION_NONE     = 0,
    HALA_MIGRATION_OPTIONAL = 1,
    HALA_MIGRATION_REQUIRED = 2,
    HALA_MIGRATION_BLOCKED  = 3,
} hala_migration_level_t;

typedef struct {
    uint16_t major;
    uint16_t minor;
    uint16_t patch;
    uint16_t abi_revision;
    char     prerelease[HALA_VERSION_LABEL_MAX];
} hala_version_tag_t;

typedef struct {
    hala_version_tag_t     source;
    hala_version_tag_t     target;
    hala_compat_level_t    compatibility;
    hala_migration_level_t migration;
    char                   note[HALA_ERROR_MSG_MAX];
} hala_version_contract_t;

HALA_EXPORT const char* hala_compat_level_name(hala_compat_level_t level);
HALA_EXPORT const char* hala_migration_level_name(hala_migration_level_t level);
HALA_EXPORT hala_status_t hala_version_tag_init(
    hala_version_tag_t* version,
    uint16_t            major,
    uint16_t            minor,
    uint16_t            patch,
    uint16_t            abi_revision,
    const char*         prerelease);
HALA_EXPORT int hala_version_tag_compare(
    const hala_version_tag_t* lhs,
    const hala_version_tag_t* rhs);
HALA_EXPORT int hala_version_tag_format(
    const hala_version_tag_t* version,
    char*                     buf,
    size_t                    buf_size);
HALA_EXPORT hala_compat_level_t hala_version_check_compat(
    const hala_version_tag_t* host,
    const hala_version_tag_t* guest);
HALA_EXPORT hala_status_t hala_version_contract_build(
    const hala_version_tag_t* source,
    const hala_version_tag_t* target,
    const char*               note,
    hala_version_contract_t*  out_contract);

/* ================================================================
 *  13. Lifecycle State Machine
 * ================================================================ */

typedef enum {
    HALA_LIFECYCLE_UNINITIALIZED = 0,
    HALA_LIFECYCLE_CREATED       = 1,
    HALA_LIFECYCLE_CONFIGURED    = 2,
    HALA_LIFECYCLE_READY         = 3,
    HALA_LIFECYCLE_RUNNING       = 4,
    HALA_LIFECYCLE_PAUSED        = 5,
    HALA_LIFECYCLE_STOPPED       = 6,
    HALA_LIFECYCLE_FAILED        = 7,
    HALA_LIFECYCLE_DESTROYED     = 8,
} hala_lifecycle_state_t;

typedef struct {
    hala_lifecycle_state_t state;
    hala_status_t          last_status;
    uint32_t               transition_count;
    int64_t                last_transition_us;
    char                   owner[HALA_OBJECT_LABEL_MAX];
    char                   detail[HALA_ERROR_MSG_MAX];
} hala_lifecycle_t;

HALA_EXPORT const char* hala_lifecycle_state_name(hala_lifecycle_state_t state);
HALA_EXPORT hala_status_t hala_lifecycle_init(
    hala_lifecycle_t* lifecycle,
    const char*       owner);
HALA_EXPORT bool hala_lifecycle_can_transition(
    hala_lifecycle_state_t from_state,
    hala_lifecycle_state_t to_state);
HALA_EXPORT hala_status_t hala_lifecycle_transition(
    hala_lifecycle_t*      lifecycle,
    hala_lifecycle_state_t to_state,
    hala_status_t          status,
    const char*            detail);

/* ================================================================
 *  14. Config Sets & Layered Overrides
 * ================================================================ */

#define HALA_CONFIG_KEY_MAX    64
#define HALA_CONFIG_VALUE_MAX  256
#define HALA_CONFIG_ENTRY_MAX  128

typedef enum {
    HALA_CONFIG_LAYER_DEFAULT  = 0,
    HALA_CONFIG_LAYER_ENV      = 1,
    HALA_CONFIG_LAYER_USER     = 2,
    HALA_CONFIG_LAYER_PROJECT  = 3,
    HALA_CONFIG_LAYER_SESSION  = 4,
    HALA_CONFIG_LAYER_OVERRIDE = 5,
} hala_config_layer_t;

typedef struct {
    char                key[HALA_CONFIG_KEY_MAX];
    char                value[HALA_CONFIG_VALUE_MAX];
    hala_config_layer_t layer;
    uint32_t            revision;
} hala_config_entry_t;

typedef struct {
    hala_config_entry_t entries[HALA_CONFIG_ENTRY_MAX];
    int32_t             count;
    uint32_t            revision;
} hala_config_set_t;

HALA_EXPORT const char* hala_config_layer_name(hala_config_layer_t layer);
HALA_EXPORT void hala_config_init(hala_config_set_t* config);
HALA_EXPORT void hala_config_clear(hala_config_set_t* config);
HALA_EXPORT int32_t hala_config_count(const hala_config_set_t* config);
HALA_EXPORT hala_status_t hala_config_set_value(
    hala_config_set_t*  config,
    const char*         key,
    const char*         value,
    hala_config_layer_t layer);
HALA_EXPORT const char* hala_config_get_value(
    const hala_config_set_t* config,
    const char*              key,
    const char*              default_value);
HALA_EXPORT hala_status_t hala_config_get_i64(
    const hala_config_set_t* config,
    const char*              key,
    int64_t                  default_value,
    int64_t*                 out_value);
HALA_EXPORT hala_status_t hala_config_get_bool(
    const hala_config_set_t* config,
    const char*              key,
    bool                     default_value,
    bool*                    out_value);
HALA_EXPORT hala_status_t hala_config_overlay(
    hala_config_set_t*       dest,
    const hala_config_set_t* source,
    hala_config_layer_t      min_layer);
HALA_EXPORT hala_status_t hala_config_load_kv_file(
    hala_config_set_t*  config,
    const char*         path,
    hala_config_layer_t layer);

/* ================================================================
 *  15. Feature Flags & Experimental Gates
 * ================================================================ */

#define HALA_FEATURE_NAME_MAX  64
#define HALA_FEATURE_FLAG_MAX  128

typedef enum {
    HALA_FEATURE_STAGE_STABLE       = 0,
    HALA_FEATURE_STAGE_EXPERIMENTAL = 1,
    HALA_FEATURE_STAGE_INTERNAL     = 2,
    HALA_FEATURE_STAGE_DEPRECATED   = 3,
} hala_feature_stage_t;

typedef struct {
    char                 name[HALA_FEATURE_NAME_MAX];
    hala_feature_stage_t stage;
    int32_t              enabled;
    int32_t              locked;
    uint32_t             revision;
} hala_feature_flag_t;

typedef struct {
    hala_feature_flag_t entries[HALA_FEATURE_FLAG_MAX];
    int32_t             count;
} hala_feature_registry_t;

HALA_EXPORT const char* hala_feature_stage_name(hala_feature_stage_t stage);
HALA_EXPORT void hala_feature_registry_init(hala_feature_registry_t* registry);
HALA_EXPORT void hala_feature_registry_clear(hala_feature_registry_t* registry);
HALA_EXPORT int32_t hala_feature_registry_count(
    const hala_feature_registry_t* registry);
HALA_EXPORT const hala_feature_flag_t* hala_feature_find(
    const hala_feature_registry_t* registry,
    const char*                    name);
HALA_EXPORT hala_status_t hala_feature_register(
    hala_feature_registry_t* registry,
    const char*              name,
    hala_feature_stage_t     stage,
    bool                     enabled_by_default);
HALA_EXPORT hala_status_t hala_feature_set_enabled(
    hala_feature_registry_t* registry,
    const char*              name,
    bool                     enabled);
HALA_EXPORT hala_status_t hala_feature_lock(
    hala_feature_registry_t* registry,
    const char*              name,
    bool                     locked);
HALA_EXPORT bool hala_feature_is_enabled(
    const hala_feature_registry_t* registry,
    const char*                    name,
    bool                           fallback_value);
HALA_EXPORT hala_status_t hala_feature_apply_config(
    hala_feature_registry_t* registry,
    const hala_config_set_t* config,
    const char*              key_prefix);

/* ================================================================
 *  16. Service Registration & Discovery Contracts
 * ================================================================ */

#define HALA_SERVICE_NAME_MAX 64
#define HALA_SERVICE_MAX      64

typedef void (*hala_service_release_fn)(void* instance);

typedef struct {
    char                   name[HALA_SERVICE_NAME_MAX];
    hala_stable_ref_t      stable_ref;
    hala_version_tag_t     version;
    hala_lifecycle_t       lifecycle;
    void*                  instance;
    hala_service_release_fn release_fn;
} hala_service_entry_t;

typedef struct {
    hala_service_entry_t entries[HALA_SERVICE_MAX];
    int32_t              count;
} hala_service_registry_t;

HALA_EXPORT void hala_service_registry_init(hala_service_registry_t* registry);
HALA_EXPORT void hala_service_registry_clear(hala_service_registry_t* registry);
HALA_EXPORT int32_t hala_service_registry_count(
    const hala_service_registry_t* registry);
HALA_EXPORT const hala_service_entry_t* hala_service_find(
    const hala_service_registry_t* registry,
    const char*                    name);
HALA_EXPORT void* hala_service_resolve(
    const hala_service_registry_t* registry,
    const char*                    name);
HALA_EXPORT hala_status_t hala_service_register(
    hala_service_registry_t* registry,
    const char*              name,
    const hala_version_tag_t* version,
    void*                    instance,
    hala_service_release_fn  release_fn,
    const char*              object_type,
    const char*              scope_name);
HALA_EXPORT hala_status_t hala_service_unregister(
    hala_service_registry_t* registry,
    const char*              name);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RUNTIME_H */
