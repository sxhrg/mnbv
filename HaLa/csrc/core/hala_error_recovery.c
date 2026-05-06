/**
 * hala_error_recovery.c - Error Recovery Implementation
 */
#include "hala_error_recovery.h"
#include "hala_memory.h"
#include "hala_logging.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdatomic.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <sys/time.h>
#endif

/* ════════════════════════════════════════════════════════════════════
 *  Utility Functions
 * ════════════════════════════════════════════════════════════════════ */

static int64_t get_time_us(void) {
#ifdef _WIN32
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (counter.QuadPart * 1000000) / freq.QuadPart;
#else
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (int64_t)tv.tv_sec * 1000000 + tv.tv_usec;
#endif
}

static void sleep_us(int64_t us) {
#ifdef _WIN32
    Sleep((DWORD)(us / 1000));
#else
    usleep((useconds_t)us);
#endif
}

static int64_t random_jitter(int64_t delay_us, double jitter_factor) {
    double jitter = ((double)rand() / RAND_MAX) * jitter_factor;
    return (int64_t)(delay_us * (1.0 + jitter));
}

/* ════════════════════════════════════════════════════════════════════
 *  1. Retry Policy
 * ════════════════════════════════════════════════════════════════════ */

hala_retry_policy_t hala_retry_policy_default(void) {
    hala_retry_policy_t policy;
    policy.strategy = HALA_RETRY_EXPONENTIAL;
    policy.max_attempts = 3;
    policy.initial_delay_us = 1000000;  // 1 second
    policy.max_delay_us = 30000000;     // 30 seconds
    policy.backoff_multiplier = 2.0;
    policy.retry_on_timeout = true;
    policy.retry_on_resource_error = true;
    return policy;
}

hala_retry_policy_t hala_retry_policy_create(
    hala_retry_strategy_t strategy,
    int32_t max_attempts,
    int64_t initial_delay_us)
{
    hala_retry_policy_t policy;
    policy.strategy = strategy;
    policy.max_attempts = max_attempts;
    policy.initial_delay_us = initial_delay_us;
    policy.max_delay_us = initial_delay_us * 32;
    policy.backoff_multiplier = 2.0;
    policy.retry_on_timeout = true;
    policy.retry_on_resource_error = true;
    return policy;
}

static bool should_retry(hala_status_t status, const hala_retry_policy_t* policy) {
    if (status == HALA_OK) return false;
    if (status == HALA_ERR_CANCELLED) return false;

    if (status == HALA_ERR_TIMEOUT && !policy->retry_on_timeout) {
        return false;
    }

    if (status == HALA_ERR_RESOURCE && !policy->retry_on_resource_error) {
        return false;
    }

    return true;
}

static int64_t calculate_delay(
    const hala_retry_policy_t* policy,
    int32_t attempt)
{
    int64_t delay = policy->initial_delay_us;

    switch (policy->strategy) {
        case HALA_RETRY_NONE:
            return 0;

        case HALA_RETRY_IMMEDIATE:
            return 0;

        case HALA_RETRY_FIXED_DELAY:
            return delay;

        case HALA_RETRY_EXPONENTIAL:
            for (int32_t i = 0; i < attempt; i++) {
                delay = (int64_t)(delay * policy->backoff_multiplier);
                if (delay > policy->max_delay_us) {
                    delay = policy->max_delay_us;
                    break;
                }
            }
            return delay;

        case HALA_RETRY_JITTERED:
            for (int32_t i = 0; i < attempt; i++) {
                delay = (int64_t)(delay * policy->backoff_multiplier);
                if (delay > policy->max_delay_us) {
                    delay = policy->max_delay_us;
                    break;
                }
            }
            return random_jitter(delay, 0.3);

        default:
            return delay;
    }
}

hala_status_t hala_retry_execute(
    hala_retry_fn fn,
    void* user_data,
    const hala_retry_policy_t* policy)
{
    if (!fn || !policy) return HALA_ERR_NULL_PTR;

    hala_status_t status = HALA_OK;

    for (int32_t attempt = 0; attempt < policy->max_attempts; attempt++) {
        status = fn(user_data);

        if (status == HALA_OK) {
            if (attempt > 0) {
                HALA_LOG_INFO_D(HALA_DOMAIN_CORE,
                    "Operation succeeded after %d retries", attempt);
            }
            return HALA_OK;
        }

        if (!should_retry(status, policy)) {
            HALA_LOG_DEBUG_D(HALA_DOMAIN_CORE,
                "Status %d not retryable", status);
            return status;
        }

        if (attempt < policy->max_attempts - 1) {
            int64_t delay = calculate_delay(policy, attempt);
            HALA_LOG_DEBUG_D(HALA_DOMAIN_CORE,
                "Retry attempt %d/%d after %lld us delay",
                attempt + 1, policy->max_attempts, (long long)delay);
            sleep_us(delay);
        }
    }

    HALA_LOG_WARN_D(HALA_DOMAIN_CORE,
        "Operation failed after %d attempts, final status: %d",
        policy->max_attempts, status);

    return status;
}

hala_status_t hala_retry_execute_with_context(
    hala_retry_fn fn,
    void* user_data,
    const hala_retry_policy_t* policy,
    hala_retry_context_t* context)
{
    if (!fn || !policy || !context) return HALA_ERR_NULL_PTR;

    memset(context, 0, sizeof(*context));
    context->max_attempts = policy->max_attempts;

    int64_t start_time = get_time_us();

    for (int32_t attempt = 0; attempt < policy->max_attempts; attempt++) {
        context->current_attempt = attempt + 1;

        hala_status_t status = fn(user_data);
        context->last_error = status;

        if (status == HALA_OK) {
            context->total_elapsed_us = get_time_us() - start_time;
            return HALA_OK;
        }

        if (!should_retry(status, policy)) {
            context->total_elapsed_us = get_time_us() - start_time;
            return status;
        }

        if (attempt < policy->max_attempts - 1) {
            int64_t delay = calculate_delay(policy, attempt);
            context->last_delay_us = delay;
            sleep_us(delay);
        }
    }

    context->total_elapsed_us = get_time_us() - start_time;
    return context->last_error;
}

/* ════════════════════════════════════════════════════════════════════
 *  2. Circuit Breaker
 * ════════════════════════════════════════════════════════════════════ */

struct hala_circuit_breaker {
    atomic_int           state;
    atomic_int_fast32_t  failure_count;
    atomic_int_fast32_t  success_count;
    int32_t              failure_threshold;
    int64_t              timeout_us;
    int64_t              reset_timeout_us;
    atomic_int_fast64_t  last_failure_time;
    atomic_int_fast64_t  state_change_time;
};

hala_circuit_breaker_t* hala_circuit_breaker_create(
    int32_t failure_threshold,
    int64_t timeout_us,
    int64_t reset_timeout_us)
{
    hala_circuit_breaker_t* breaker =
        (hala_circuit_breaker_t*)hala_malloc(sizeof(hala_circuit_breaker_t));
    if (!breaker) return NULL;

    atomic_init(&breaker->state, HALA_CIRCUIT_CLOSED);
    atomic_init(&breaker->failure_count, 0);
    atomic_init(&breaker->success_count, 0);
    breaker->failure_threshold = failure_threshold;
    breaker->timeout_us = timeout_us;
    breaker->reset_timeout_us = reset_timeout_us;
    atomic_init(&breaker->last_failure_time, 0);
    atomic_init(&breaker->state_change_time, get_time_us());

    return breaker;
}

void hala_circuit_breaker_destroy(hala_circuit_breaker_t* breaker) {
    if (breaker) {
        hala_free(breaker);
    }
}

static void transition_to_open(hala_circuit_breaker_t* breaker) {
    atomic_store(&breaker->state, HALA_CIRCUIT_OPEN);
    atomic_store(&breaker->state_change_time, get_time_us());
    HALA_LOG_WARN_D(HALA_DOMAIN_CORE, "Circuit breaker opened");
}

static void transition_to_half_open(hala_circuit_breaker_t* breaker) {
    atomic_store(&breaker->state, HALA_CIRCUIT_HALF_OPEN);
    atomic_store(&breaker->state_change_time, get_time_us());
    atomic_store(&breaker->success_count, 0);
    HALA_LOG_INFO_D(HALA_DOMAIN_CORE, "Circuit breaker half-open");
}

static void transition_to_closed(hala_circuit_breaker_t* breaker) {
    atomic_store(&breaker->state, HALA_CIRCUIT_CLOSED);
    atomic_store(&breaker->state_change_time, get_time_us());
    atomic_store(&breaker->failure_count, 0);
    atomic_store(&breaker->success_count, 0);
    HALA_LOG_INFO_D(HALA_DOMAIN_CORE, "Circuit breaker closed");
}

hala_status_t hala_circuit_breaker_execute(
    hala_circuit_breaker_t* breaker,
    hala_retry_fn fn,
    void* user_data)
{
    if (!breaker || !fn) return HALA_ERR_NULL_PTR;

    hala_circuit_state_t state = atomic_load(&breaker->state);
    int64_t now = get_time_us();

    if (state == HALA_CIRCUIT_OPEN) {
        int64_t state_time = atomic_load(&breaker->state_change_time);
        if (now - state_time >= breaker->reset_timeout_us) {
            transition_to_half_open(breaker);
        } else {
            return HALA_ERR_STATE;
        }
    }

    hala_status_t status = fn(user_data);

    if (status == HALA_OK) {
        if (state == HALA_CIRCUIT_HALF_OPEN) {
            int32_t successes = atomic_fetch_add(&breaker->success_count, 1) + 1;
            if (successes >= 3) {
                transition_to_closed(breaker);
            }
        } else if (state == HALA_CIRCUIT_CLOSED) {
            atomic_store(&breaker->failure_count, 0);
        }
    } else {
        atomic_store(&breaker->last_failure_time, now);

        if (state == HALA_CIRCUIT_HALF_OPEN) {
            transition_to_open(breaker);
        } else if (state == HALA_CIRCUIT_CLOSED) {
            int32_t failures = atomic_fetch_add(&breaker->failure_count, 1) + 1;
            if (failures >= breaker->failure_threshold) {
                transition_to_open(breaker);
            }
        }
    }

    return status;
}

hala_circuit_state_t hala_circuit_breaker_state(
    const hala_circuit_breaker_t* breaker)
{
    if (!breaker) return HALA_CIRCUIT_CLOSED;
    return (hala_circuit_state_t)atomic_load(&breaker->state);
}

void hala_circuit_breaker_reset(hala_circuit_breaker_t* breaker) {
    if (breaker) {
        transition_to_closed(breaker);
    }
}

/* ════════════════════════════════════════════════════════════════════
 *  3. Fallback Mechanism
 * ════════════════════════════════════════════════════════════════════ */

hala_status_t hala_try_with_fallback(
    hala_retry_fn primary_fn,
    void* primary_data,
    hala_fallback_fn fallback_fn,
    void* fallback_data)
{
    if (!primary_fn) return HALA_ERR_NULL_PTR;

    hala_status_t status = primary_fn(primary_data);

    if (status == HALA_OK) {
        return HALA_OK;
    }

    if (fallback_fn) {
        HALA_LOG_INFO_D(HALA_DOMAIN_CORE,
            "Primary function failed with %d, trying fallback", status);

        hala_error_t* err = hala_error_create(
            HALA_DOMAIN_CORE, status, "Primary operation failed",
            __FILE__, __LINE__, __func__);

        status = fallback_fn(err, fallback_data);
        hala_error_destroy(err);

        if (status == HALA_OK) {
            HALA_LOG_INFO_D(HALA_DOMAIN_CORE, "Fallback succeeded");
        }
    }

    return status;
}

hala_status_t hala_fallback_chain_execute(
    const hala_fallback_chain_t* chain)
{
    if (!chain || chain->count == 0) return HALA_ERR_NULL_PTR;

    for (int32_t i = 0; i < chain->count; i++) {
        if (!chain->fns[i]) continue;

        hala_status_t status = chain->fns[i](chain->user_data[i]);

        if (status == HALA_OK) {
            if (i > 0) {
                HALA_LOG_INFO_D(HALA_DOMAIN_CORE,
                    "Fallback chain succeeded at level %d", i);
            }
            return HALA_OK;
        }

        HALA_LOG_DEBUG_D(HALA_DOMAIN_CORE,
            "Fallback level %d failed with %d", i, status);
    }

    return HALA_ERR_INTERNAL;
}
