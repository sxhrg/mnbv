/**
 * hala_error_recovery.h - Error Recovery Mechanisms
 *
 * Provides automatic error recovery strategies:
 * - Retry with exponential backoff
 * - Fallback to alternative implementations
 * - Circuit breaker pattern
 * - Error context preservation
 */
#ifndef HALA_ERROR_RECOVERY_H
#define HALA_ERROR_RECOVERY_H

#include "hala_platform.h"
#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Retry Policy
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_RETRY_NONE,           /**< No retry                          */
    HALA_RETRY_IMMEDIATE,      /**< Retry immediately                 */
    HALA_RETRY_FIXED_DELAY,    /**< Fixed delay between retries       */
    HALA_RETRY_EXPONENTIAL,    /**< Exponential backoff               */
    HALA_RETRY_JITTERED,       /**< Exponential with random jitter    */
} hala_retry_strategy_t;

typedef struct {
    hala_retry_strategy_t strategy;
    int32_t               max_attempts;
    int64_t               initial_delay_us;
    int64_t               max_delay_us;
    double                backoff_multiplier;
    bool                  retry_on_timeout;
    bool                  retry_on_resource_error;
} hala_retry_policy_t;

/** Default retry policy (3 attempts, exponential backoff). */
HALA_EXPORT hala_retry_policy_t hala_retry_policy_default(void);

/** Create custom retry policy. */
HALA_EXPORT hala_retry_policy_t hala_retry_policy_create(
    hala_retry_strategy_t strategy,
    int32_t               max_attempts,
    int64_t               initial_delay_us);

/* ════════════════════════════════════════════════════════════════════
 *  2. Retry Executor
 * ════════════════════════════════════════════════════════════════════ */

/** Function to retry. Returns HALA_OK on success. */
typedef hala_status_t (*hala_retry_fn)(void* user_data);

/** Execute function with retry policy. */
HALA_EXPORT hala_status_t hala_retry_execute(
    hala_retry_fn              fn,
    void*                      user_data,
    const hala_retry_policy_t* policy);

/** Retry context for tracking attempts. */
typedef struct {
    int32_t current_attempt;
    int32_t max_attempts;
    int64_t last_delay_us;
    int64_t total_elapsed_us;
    hala_status_t last_error;
} hala_retry_context_t;

/** Execute with context tracking. */
HALA_EXPORT hala_status_t hala_retry_execute_with_context(
    hala_retry_fn              fn,
    void*                      user_data,
    const hala_retry_policy_t* policy,
    hala_retry_context_t*      context);

/* ════════════════════════════════════════════════════════════════════
 *  3. Circuit Breaker
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_CIRCUIT_CLOSED,       /**< Normal operation                  */
    HALA_CIRCUIT_OPEN,         /**< Failing, reject immediately       */
    HALA_CIRCUIT_HALF_OPEN,    /**< Testing if recovered              */
} hala_circuit_state_t;

typedef struct hala_circuit_breaker hala_circuit_breaker_t;

/** Create circuit breaker. */
HALA_EXPORT hala_circuit_breaker_t* hala_circuit_breaker_create(
    int32_t failure_threshold,
    int64_t timeout_us,
    int64_t reset_timeout_us);

/** Destroy circuit breaker. */
HALA_EXPORT void hala_circuit_breaker_destroy(
    hala_circuit_breaker_t* breaker);

/** Execute function through circuit breaker. */
HALA_EXPORT hala_status_t hala_circuit_breaker_execute(
    hala_circuit_breaker_t* breaker,
    hala_retry_fn           fn,
    void*                   user_data);

/** Get current circuit state. */
HALA_EXPORT hala_circuit_state_t hala_circuit_breaker_state(
    const hala_circuit_breaker_t* breaker);

/** Reset circuit breaker to closed state. */
HALA_EXPORT void hala_circuit_breaker_reset(
    hala_circuit_breaker_t* breaker);

/* ════════════════════════════════════════════════════════════════════
 *  4. Fallback Mechanism
 * ════════════════════════════════════════════════════════════════════ */

/** Fallback function type. */
typedef hala_status_t (*hala_fallback_fn)(
    hala_error_t* original_error,
    void*         user_data);

/** Try primary function, fallback on error. */
HALA_EXPORT hala_status_t hala_try_with_fallback(
    hala_retry_fn    primary_fn,
    void*            primary_data,
    hala_fallback_fn fallback_fn,
    void*            fallback_data);

/** Chain multiple fallback strategies. */
typedef struct {
    hala_retry_fn fns[8];
    void*         user_data[8];
    int32_t       count;
} hala_fallback_chain_t;

HALA_EXPORT hala_status_t hala_fallback_chain_execute(
    const hala_fallback_chain_t* chain);

/* ════════════════════════════════════════════════════════════════════
 *  5. Error Context Preservation
 * ════════════════════════════════════════════════════════════════════ */

/** Extended error context with recovery info. */
typedef struct {
    hala_error_t*         original_error;
    int32_t               retry_count;
    int64_t               total_retry_time_us;
    hala_circuit_state_t  circuit_state;
    bool                  fallback_used;
    char                  recovery_notes[256];
} hala_error_context_t;

/** Create error context. */
HALA_EXPORT hala_error_context_t* hala_error_context_create(
    hala_error_t* error);

/** Destroy error context. */
HALA_EXPORT void hala_error_context_destroy(
    hala_error_context_t* ctx);

/** Add recovery note. */
HALA_EXPORT void hala_error_context_add_note(
    hala_error_context_t* ctx,
    const char*           note);

/** Format full error context. */
HALA_EXPORT int hala_error_context_format(
    const hala_error_context_t* ctx,
    char*                       buf,
    size_t                      buf_size);

/* ════════════════════════════════════════════════════════════════════
 *  6. Convenience Macros
 * ════════════════════════════════════════════════════════════════════ */

/** Retry a code block with default policy. */
#define HALA_RETRY_BLOCK(code) do { \
    hala_status_t hala__retry_status_; \
    hala_retry_policy_t hala__policy_ = hala_retry_policy_default(); \
    for (int hala__attempt_ = 0; hala__attempt_ < hala__policy_.max_attempts; \
         hala__attempt_++) { \
        hala__retry_status_ = (code); \
        if (hala__retry_status_ == HALA_OK) break; \
        if (hala__attempt_ < hala__policy_.max_attempts - 1) { \
            hala_sleep_us(hala__policy_.initial_delay_us * \
                         (1 << hala__attempt_)); \
        } \
    } \
    if (hala__retry_status_ != HALA_OK) return hala__retry_status_; \
} while (0)

/** Try with fallback. */
#define HALA_TRY_OR_FALLBACK(primary, fallback) do { \
    hala_status_t hala__status_ = (primary); \
    if (hala__status_ != HALA_OK) { \
        hala__status_ = (fallback); \
    } \
    if (hala__status_ != HALA_OK) return hala__status_; \
} while (0)

#ifdef __cplusplus
}
#endif

#endif /* HALA_ERROR_RECOVERY_H */
