/**
 * QUICK_REFERENCE.h - Error Handling & Logging Quick Reference
 *
 * Copy-paste ready code snippets for common tasks.
 */

/* ═══════════════════════════════════════════════════════════════════
 *  ERROR HANDLING
 * ═══════════════════════════════════════════════════════════════════ */

// Basic error checking
hala_status_t my_function(void) {
    HALA_CHECK_PTR(pointer);                    // Check NULL
    HALA_CHECK_ARG(size > 0);                   // Check argument
    HALA_CHECK(some_operation());               // Check status
    HALA_CHECK_ALLOC(buffer);                   // Check allocation
    return HALA_OK;
}

// Error checking with cleanup
hala_status_t my_function_with_cleanup(void) {
    hala_status_t status = HALA_OK;
    void* buf = hala_malloc(1024);
    HALA_CHECK_GOTO(operation1(), cleanup);
    HALA_CHECK_GOTO(operation2(), cleanup);
cleanup:
    hala_free(buf);
    return status;
}

// Create rich error
hala_error_t* err = HALA_MAKE_ERROR(
    HALA_DOMAIN_LINALG,
    HALA_ERR_SINGULAR,
    "Matrix is singular"
);

// Create formatted error
hala_error_t* err = HALA_MAKE_ERRORF(
    HALA_DOMAIN_NUMERIC,
    HALA_ERR_CONVERGENCE,
    "Failed to converge after %d iterations", max_iter
);

// Return with error
HALA_RETURN_ERROR(HALA_DOMAIN_CORE, HALA_ERR_ALLOC, "Out of memory");

/* ═══════════════════════════════════════════════════════════════════
 *  LOGGING
 * ═══════════════════════════════════════════════════════════════════ */

// Initialize logging (call once at startup)
hala_logger_init_from_env();

// Simple logging
HALA_LOG_TRACE_D(HALA_DOMAIN_CORE, "Detailed trace");
HALA_LOG_DEBUG_D(HALA_DOMAIN_CORE, "Debug info: %d", value);
HALA_LOG_INFO_D(HALA_DOMAIN_CORE, "Operation started");
HALA_LOG_WARN_D(HALA_DOMAIN_CORE, "Warning: %s", msg);
HALA_LOG_ERROR_D(HALA_DOMAIN_CORE, "Error occurred");
HALA_LOG_FATAL_D(HALA_DOMAIN_CORE, "Fatal error");

// Structured logging
HALA_LOG_STRUCT_BEGIN(HALA_LOG_LEVEL_INFO, HALA_DOMAIN_NUMERIC, "Iteration done");
HALA_LOG_STRUCT_KV_INT("iter", i);
HALA_LOG_STRUCT_KV_FLOAT("residual", res);
HALA_LOG_STRUCT_KV("status", "converged");
HALA_LOG_STRUCT_END();

// Performance scope
HALA_PERF_SCOPE("matrix_multiply") {
    // ... expensive operation ...
}

// Custom logger setup
hala_logger_t* logger = hala_logger_create("my_logger");
hala_log_sink_t* console = hala_log_sink_console_create(HALA_LOG_FORMAT_TEXT);
hala_logger_add_sink(logger, console);
hala_logger_set_level(logger, HALA_LOG_LEVEL_DEBUG);
hala_logger_set_default(logger);

/* ═══════════════════════════════════════════════════════════════════
 *  ASSERTIONS
 * ═══════════════════════════════════════════════════════════════════ */

// Basic assertions (debug only)
HALA_ASSERT_MSG(ptr != NULL, "Pointer must not be NULL");
HALA_ASSERT_NOT_NULL(ptr);
HALA_ASSERT_NULL(ptr);

// Comparison assertions
HALA_ASSERT_EQ(a, b);      // a == b
HALA_ASSERT_NE(a, b);      // a != b
HALA_ASSERT_LT(a, b);      // a < b
HALA_ASSERT_LE(a, b);      // a <= b
HALA_ASSERT_GT(a, b);      // a > b
HALA_ASSERT_GE(a, b);      // a >= b

// Range assertion
HALA_ASSERT_RANGE(value, min, max);

// Always-on assertion (never compiled out)
HALA_ASSERT_ALWAYS(critical_condition, "Critical invariant violated");

/* ═══════════════════════════════════════════════════════════════════
 *  MEMORY LEAK DETECTION
 * ═══════════════════════════════════════════════════════════════════ */

// Enable leak detection
hala_leak_detector_set_enabled(true);

// Use tracked allocations
void* ptr = HALA_MALLOC_TRACKED(size);
HALA_FREE_TRACKED(ptr);

// Generate leak report
hala_leak_detector_report(hala_leak_detector_global(), "leaks.txt");

/* ═══════════════════════════════════════════════════════════════════
 *  PERFORMANCE PROFILING
 * ═══════════════════════════════════════════════════════════════════ */

// Enable profiling
hala_profiler_set_enabled(true);

// Profile a scope
HALA_PROFILE("my_function") {
    // ... code to profile ...
}

// Nested profiling
HALA_PROFILE("outer") {
    HALA_PROFILE("inner1") { /* ... */ }
    HALA_PROFILE("inner2") { /* ... */ }
}

// Generate profile report
hala_profiler_report(hala_profiler_global(), "profile.txt");

/* ═══════════════════════════════════════════════════════════════════
 *  ERROR RECOVERY - RETRY
 * ═══════════════════════════════════════════════════════════════════ */

// Simple retry with default policy
hala_status_t unreliable_op(void* data) {
    // ... may fail transiently ...
}

hala_retry_policy_t policy = hala_retry_policy_default();
hala_status_t status = hala_retry_execute(unreliable_op, NULL, &policy);

// Custom retry policy
hala_retry_policy_t policy = hala_retry_policy_create(
    HALA_RETRY_EXPONENTIAL,  // strategy
    5,                       // max attempts
    1000000                  // 1 second initial delay
);

// Retry with context
hala_retry_context_t ctx;
hala_status_t status = hala_retry_execute_with_context(
    unreliable_op, NULL, &policy, &ctx
);
printf("Succeeded after %d attempts in %lld us\n",
       ctx.current_attempt, ctx.total_elapsed_us);

/* ═══════════════════════════════════════════════════════════════════
 *  ERROR RECOVERY - CIRCUIT BREAKER
 * ═══════════════════════════════════════════════════════════════════ */

// Create circuit breaker
hala_circuit_breaker_t* breaker = hala_circuit_breaker_create(
    5,          // open after 5 failures
    30000000,   // 30 second timeout
    60000000    // 60 second reset timeout
);

// Execute through circuit breaker
hala_status_t status = hala_circuit_breaker_execute(
    breaker, external_service_call, NULL
);

if (status == HALA_ERR_STATE) {
    // Circuit is open, use fallback
}

// Check circuit state
hala_circuit_state_t state = hala_circuit_breaker_state(breaker);

// Cleanup
hala_circuit_breaker_destroy(breaker);

/* ═══════════════════════════════════════════════════════════════════
 *  ERROR RECOVERY - FALLBACK
 * ═══════════════════════════════════════════════════════════════════ */

// Try with fallback
hala_status_t status = hala_try_with_fallback(
    primary_function, primary_data,
    fallback_function, fallback_data
);

// Fallback chain
hala_fallback_chain_t chain = {
    .fns = {fast_method, medium_method, slow_method},
    .user_data = {NULL, NULL, NULL},
    .count = 3
};
hala_status_t status = hala_fallback_chain_execute(&chain);

/* ═══════════════════════════════════════════════════════════════════
 *  RESOURCE MONITORING
 * ═══════════════════════════════════════════════════════════════════ */

// Capture resource snapshot
hala_resource_snapshot_t snapshot;
hala_resource_snapshot_capture(&snapshot);
printf("Memory: %lld / %lld bytes (%.1f%%)\n",
       snapshot.mem_used_bytes,
       snapshot.mem_total_bytes,
       snapshot.mem_usage_percent);

// Continuous monitoring
hala_resource_monitor_t* monitor = hala_resource_monitor_create(1000000);
hala_resource_monitor_start(monitor);
// ... run workload ...
hala_resource_monitor_stop(monitor);
hala_resource_monitor_report(monitor, "resources.txt");
hala_resource_monitor_destroy(monitor);

/* ═══════════════════════════════════════════════════════════════════
 *  DEBUG SYSTEM
 * ═══════════════════════════════════════════════════════════════════ */

// Initialize debug system from environment
hala_debug_init_from_env();

// Set debug flags programmatically
hala_debug_set_flags(HALA_DEBUG_MEMORY | HALA_DEBUG_PERFORMANCE);

// Check if debug feature is enabled
if (hala_debug_is_enabled(HALA_DEBUG_MEMORY)) {
    // ... extra memory tracking ...
}

// Shutdown and generate reports
hala_debug_shutdown();

/* ═══════════════════════════════════════════════════════════════════
 *  CRASH REPORTING
 * ═══════════════════════════════════════════════════════════════════ */

// Install crash handler (call at startup)
hala_crash_handler_install();

// Generate crash report manually
hala_crash_report_t report;
hala_crash_report_generate(&report, "Manual crash report");
hala_crash_report_write(&report, "crash.txt");

/* ═══════════════════════════════════════════════════════════════════
 *  ENVIRONMENT VARIABLES
 * ═══════════════════════════════════════════════════════════════════ */

/*
# Logging
export HALA_LOG_LEVEL=DEBUG              # TRACE/DEBUG/INFO/WARN/ERROR/FATAL
export HALA_LOG_FILE=/var/log/hala.log  # Log file path
export HALA_LOG_FORMAT=JSON              # TEXT/JSON/COMPACT
export HALA_LOG_ASYNC=1                  # Enable async logging

# Debugging
export HALA_DEBUG=memory,performance     # Comma-separated flags
export HALA_DEBUG_OUTPUT=/tmp/debug      # Debug output directory

# Available debug flags:
# - memory: Memory leak detection
# - locks: Lock acquisition tracking
# - performance: Performance profiling
# - assertions: Runtime assertions
# - verbose_errors: Detailed error messages
# - stack_traces: Capture stack traces
# - resource_usage: Monitor resource usage
# - all: Enable all debug features
*/

/* ═══════════════════════════════════════════════════════════════════
 *  COMPLETE EXAMPLE
 * ═══════════════════════════════════════════════════════════════════ */

int main(void) {
    // Initialize systems
    hala_logger_init_from_env();
    hala_debug_init_from_env();
    hala_crash_handler_install();

    // Enable features
    hala_leak_detector_set_enabled(true);
    hala_profiler_set_enabled(true);

    HALA_LOG_INFO_D(HALA_DOMAIN_CORE, "Application started");

    // Your application code
    HALA_PROFILE("main_computation") {
        hala_status_t status = my_computation();
        if (status != HALA_OK) {
            HALA_LOG_ERROR_D(HALA_DOMAIN_CORE,
                "Computation failed: %s", hala_status_name(status));
        }
    }

    // Cleanup and generate reports
    hala_debug_shutdown();
    hala_logger_shutdown();

    HALA_LOG_INFO_D(HALA_DOMAIN_CORE, "Application finished");
    return 0;
}
