/**
 * hala_error_macros.h - Unified Error Propagation & Diagnostic Macros
 *
 * Document: HaLa-PLAN-02, Topic 01
 *
 * All 25 directions MUST use these macros for error handling.
 * No shared library may define a second set of error propagation
 * macros, panic semantics or thread-context protocol.
 *
 * Usage patterns:
 *   - HALA_CHECK(expr)          : early-return on failure
 *   - HALA_CHECK_GOTO(expr, l)  : goto cleanup on failure
 *   - HALA_CHECK_CANCELLED()    : cooperative cancellation
 *   - HALA_WARN(...)            : non-fatal warning
 *   - HALA_ASSERT(cond, msg)    : debug-only assertion
 */
#ifndef HALA_ERROR_MACROS_H
#define HALA_ERROR_MACROS_H

#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Error Creation Macros
 * ════════════════════════════════════════════════════════════════════ */

/** Create a rich error at the current source location. */
#define HALA_MAKE_ERROR(domain, status, msg) \
    hala_error_create((domain), (status), (msg), __FILE__, __LINE__, __func__)

/** Create a rich error with printf formatting. */
#define HALA_MAKE_ERRORF(domain, status, fmt, ...) \
    hala_error_createf((domain), (status), __FILE__, __LINE__, __func__, \
                       (fmt), ##__VA_ARGS__)

/** Wrap an existing error as the cause of a new one. */
#define HALA_WRAP_ERROR(cause, domain, status, msg) \
    hala_error_wrap((cause), (domain), (status), (msg), \
                    __FILE__, __LINE__, __func__)

/* ════════════════════════════════════════════════════════════════════
 *  2. Status Check & Propagation (like Rust's ? operator)
 * ════════════════════════════════════════════════════════════════════ */

/**
 * Check status; return immediately on failure.
 * Use in functions that return hala_status_t.
 *
 *   hala_status_t my_func(void) {
 *       HALA_CHECK(some_operation());
 *       HALA_CHECK(another_operation());
 *       return HALA_OK;
 *   }
 */
#define HALA_CHECK(expr) do { \
    hala_status_t hala__s_ = (expr); \
    if (HALA_UNLIKELY(hala__s_ != HALA_OK)) return hala__s_; \
} while (0)

/**
 * Check status; on failure set `status` and goto label.
 * Use in functions with cleanup sections.
 *
 *   hala_status_t my_func(void) {
 *       hala_status_t status = HALA_OK;
 *       void* buf = hala_alloc(1024);
 *       HALA_CHECK_GOTO(some_op(), cleanup);
 *       HALA_CHECK_GOTO(another_op(), cleanup);
 *   cleanup:
 *       hala_free(buf);
 *       return status;
 *   }
 */
#define HALA_CHECK_GOTO(expr, label) do { \
    hala_status_t hala__s_ = (expr); \
    if (HALA_UNLIKELY(hala__s_ != HALA_OK)) { \
        status = hala__s_; \
        goto label; \
    } \
} while (0)

/**
 * Check pointer is non-NULL; return HALA_ERR_NULL_PTR on failure.
 */
#define HALA_CHECK_PTR(ptr) do { \
    if (HALA_UNLIKELY((ptr) == NULL)) return HALA_ERR_NULL_PTR; \
} while (0)

/**
 * Check pointer; on failure set status and goto label.
 */
#define HALA_CHECK_PTR_GOTO(ptr, label) do { \
    if (HALA_UNLIKELY((ptr) == NULL)) { \
        status = HALA_ERR_NULL_PTR; \
        goto label; \
    } \
} while (0)

/**
 * Check a boolean condition; return HALA_ERR_INVALID_ARG on failure.
 */
#define HALA_CHECK_ARG(cond) do { \
    if (HALA_UNLIKELY(!(cond))) return HALA_ERR_INVALID_ARG; \
} while (0)

/**
 * Check condition; on failure set status and goto label.
 */
#define HALA_CHECK_ARG_GOTO(cond, label) do { \
    if (HALA_UNLIKELY(!(cond))) { \
        status = HALA_ERR_INVALID_ARG; \
        goto label; \
    } \
} while (0)

/**
 * Check allocation result; return HALA_ERR_ALLOC if NULL.
 */
#define HALA_CHECK_ALLOC(ptr) do { \
    if (HALA_UNLIKELY((ptr) == NULL)) return HALA_ERR_ALLOC; \
} while (0)

/**
 * Check allocation; on failure set status and goto label.
 */
#define HALA_CHECK_ALLOC_GOTO(ptr, label) do { \
    if (HALA_UNLIKELY((ptr) == NULL)) { \
        status = HALA_ERR_ALLOC; \
        goto label; \
    } \
} while (0)

/* ════════════════════════════════════════════════════════════════════
 *  3. Cancellation Check Macros
 * ════════════════════════════════════════════════════════════════════ */

/**
 * Check the current context's cancel token.
 * Returns HALA_ERR_CANCELLED if cancellation was requested.
 * Very lightweight: one pointer check + one atomic load.
 */
#define HALA_CHECK_CANCELLED() do { \
    hala_context_t* hala__ctx_ = hala_context_current(); \
    if (hala__ctx_ && hala__ctx_->cancel_token && \
        hala_cancel_token_is_cancelled(hala__ctx_->cancel_token)) \
        return HALA_ERR_CANCELLED; \
} while (0)

/**
 * Periodic cancellation check inside loops.
 * Only checks every `interval` iterations to minimize overhead.
 *
 *   int cancel_ctr = 0;
 *   for (int i = 0; i < n; i++) {
 *       HALA_CHECK_CANCELLED_EVERY(cancel_ctr, 1024);
 *       // ... heavy work ...
 *   }
 */
#define HALA_CHECK_CANCELLED_EVERY(counter, interval) do { \
    if (HALA_UNLIKELY(++(counter) >= (int)(interval))) { \
        (counter) = 0; \
        HALA_CHECK_CANCELLED(); \
    } \
} while (0)

/**
 * Cancellation check with goto.
 */
#define HALA_CHECK_CANCELLED_GOTO(label) do { \
    hala_context_t* hala__ctx_ = hala_context_current(); \
    if (hala__ctx_ && hala__ctx_->cancel_token && \
        hala_cancel_token_is_cancelled(hala__ctx_->cancel_token)) { \
        status = HALA_ERR_CANCELLED; \
        goto label; \
    } \
} while (0)

/* ════════════════════════════════════════════════════════════════════
 *  4. Warning Macros
 * ════════════════════════════════════════════════════════════════════ */

/**
 * Push a warning to the current context's warning set.
 */
#define HALA_WARN(level, domain, code, msg) do { \
    hala_context_t* hala__ctx_ = hala_context_current(); \
    if (hala__ctx_ && hala__ctx_->warnings) \
        hala_warning_set_push(hala__ctx_->warnings, \
            (level), (domain), (code), (msg), __FILE__, __LINE__); \
} while (0)

/**
 * Push a formatted warning.
 */
#define HALA_WARNF(level, domain, code, fmt, ...) do { \
    hala_context_t* hala__ctx_ = hala_context_current(); \
    if (hala__ctx_ && hala__ctx_->warnings) \
        hala_warning_set_pushf(hala__ctx_->warnings, \
            (level), (domain), (code), __FILE__, __LINE__, \
            (fmt), ##__VA_ARGS__); \
} while (0)

/**
 * Conditional warning: only pushes if `cond` is true.
 */
#define HALA_WARN_IF(cond, level, domain, code, msg) do { \
    if (HALA_UNLIKELY(cond)) { \
        HALA_WARN((level), (domain), (code), (msg)); \
    } \
} while (0)

/* ════════════════════════════════════════════════════════════════════
 *  5. Context Scope Helpers
 * ════════════════════════════════════════════════════════════════════ */

/**
 * Begin a scoped context block.  Must pair with HALA_CONTEXT_SCOPE_END.
 * Use with goto-based cleanup:
 *
 *   hala_status_t my_func(void) {
 *       hala_status_t status = HALA_OK;
 *       HALA_CONTEXT_SCOPE_BEGIN("my_func");
 *       // ... work ...
 *   cleanup:
 *       HALA_CONTEXT_SCOPE_END();
 *       return status;
 *   }
 */
#define HALA_CONTEXT_SCOPE_BEGIN(name) \
    hala_context_t* hala__scope_ctx_ = hala_context_create(name); \
    hala_context_push(hala__scope_ctx_)

#define HALA_CONTEXT_SCOPE_END() do { \
    hala_context_pop(); \
    hala_context_destroy(hala__scope_ctx_); \
} while (0)

/* ════════════════════════════════════════════════════════════════════
 *  6. Diagnostic & Assertion Macros
 * ════════════════════════════════════════════════════════════════════ */

/**
 * Debug-only assertion.  In release builds, compiles to nothing.
 * On failure: captures crash evidence, dumps to stderr, aborts.
 */
#if defined(HALA_DEBUG) || defined(_DEBUG) || !defined(NDEBUG)
#define HALA_ASSERT(cond, msg) do { \
    if (HALA_UNLIKELY(!(cond))) { \
        hala_crash_evidence_t hala__ev_; \
        hala_crash_evidence_capture(&hala__ev_, \
            "ASSERTION FAILED: " #cond " -- " msg); \
        hala_crash_evidence_dump(&hala__ev_, NULL); \
        abort(); \
    } \
} while (0)
#else
#define HALA_ASSERT(cond, msg) ((void)0)
#endif

/**
 * Always-on assertion for invariants that must never be violated.
 */
#define HALA_ASSERT_ALWAYS(cond, msg) do { \
    if (HALA_UNLIKELY(!(cond))) { \
        hala_crash_evidence_t hala__ev_; \
        hala_crash_evidence_capture(&hala__ev_, \
            "FATAL ASSERTION: " #cond " -- " msg); \
        hala_crash_evidence_dump(&hala__ev_, NULL); \
        abort(); \
    } \
} while (0)

/**
 * Mark unreachable code paths.  Always aborts with evidence.
 */
#define HALA_UNREACHABLE(msg) do { \
    hala_crash_evidence_t hala__ev_; \
    hala_crash_evidence_capture(&hala__ev_, "UNREACHABLE: " msg); \
    hala_crash_evidence_dump(&hala__ev_, NULL); \
    abort(); \
} while (0)

/* ════════════════════════════════════════════════════════════════════
 *  7. Logging Macros (routed through current context)
 * ════════════════════════════════════════════════════════════════════ */

#define HALA_LOG_TRACE(fmt, ...) \
    hala_runtime_log(HALA_LOG_LEVEL_TRACE, __FILE__, __LINE__, (fmt), ##__VA_ARGS__)

#define HALA_LOG_DEBUG(fmt, ...) \
    hala_runtime_log(HALA_LOG_LEVEL_DEBUG, __FILE__, __LINE__, (fmt), ##__VA_ARGS__)

#define HALA_LOG_INFO(fmt, ...) \
    hala_runtime_log(HALA_LOG_LEVEL_INFO, __FILE__, __LINE__, (fmt), ##__VA_ARGS__)

#define HALA_LOG_WARN(fmt, ...) \
    hala_runtime_log(HALA_LOG_LEVEL_WARN, __FILE__, __LINE__, (fmt), ##__VA_ARGS__)

#define HALA_LOG_ERROR(fmt, ...) \
    hala_runtime_log(HALA_LOG_LEVEL_ERROR, __FILE__, __LINE__, (fmt), ##__VA_ARGS__)

#define HALA_LOG_FATAL(fmt, ...) \
    hala_runtime_log(HALA_LOG_LEVEL_FATAL, __FILE__, __LINE__, (fmt), ##__VA_ARGS__)

/* ════════════════════════════════════════════════════════════════════
 *  8. Return-with-error helpers
 * ════════════════════════════════════════════════════════════════════ */

/**
 * Set error on current context and return status.
 * Combines error creation + context attachment + return.
 */
#define HALA_RETURN_ERROR(domain, status_code, msg) do { \
    hala_error_t* hala__err_ = HALA_MAKE_ERROR((domain), (status_code), (msg)); \
    hala_context_set_error(hala__err_); \
    return (status_code); \
} while (0)

/**
 * Set formatted error on current context and return status.
 */
#define HALA_RETURN_ERRORF(domain, status_code, fmt, ...) do { \
    hala_error_t* hala__err_ = HALA_MAKE_ERRORF((domain), (status_code), \
                                                 (fmt), ##__VA_ARGS__); \
    hala_context_set_error(hala__err_); \
    return (status_code); \
} while (0)

#ifdef __cplusplus
}
#endif

#endif /* HALA_ERROR_MACROS_H */
