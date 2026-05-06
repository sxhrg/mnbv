/**
 * test_error_logging.c - Test and Example Usage
 *
 * Demonstrates the error handling and logging system.
 * Compile with: gcc -DHALA_DEBUG test_error_logging.c -o test_error_logging
 */
#include "hala_logging.h"
#include "hala_diagnostics.h"
#include "hala_error_recovery.h"
#include "hala_error_macros.h"
#include <stdio.h>
#include <stdlib.h>

/* ════════════════════════════════════════════════════════════════════
 *  Example 1: Basic Error Handling
 * ════════════════════════════════════════════════════════════════════ */

hala_status_t divide_numbers(double a, double b, double* result) {
    HALA_CHECK_PTR(result);
    HALA_CHECK_ARG(b != 0.0);

    *result = a / b;
    return HALA_OK;
}

void test_basic_error_handling(void) {
    printf("\n=== Test 1: Basic Error Handling ===\n");

    double result;
    hala_status_t status;

    // Success case
    status = divide_numbers(10.0, 2.0, &result);
    if (status == HALA_OK) {
        printf("10.0 / 2.0 = %.2f\n", result);
    }

    // Error case: division by zero
    status = divide_numbers(10.0, 0.0, &result);
    if (status != HALA_OK) {
        printf("Error: %s\n", hala_status_name(status));
    }

    // Error case: null pointer
    status = divide_numbers(10.0, 2.0, NULL);
    if (status != HALA_OK) {
        printf("Error: %s\n", hala_status_name(status));
    }
}

/* ════════════════════════════════════════════════════════════════════
 *  Example 2: Logging System
 * ════════════════════════════════════════════════════════════════════ */

void test_logging_system(void) {
    printf("\n=== Test 2: Logging System ===\n");

    // Initialize logger
    hala_logger_t* logger = hala_logger_create("test_logger");

    // Add console sink
    hala_log_sink_t* console = hala_log_sink_console_create(HALA_LOG_FORMAT_TEXT);
    hala_logger_add_sink(logger, console);

    // Set log level
    hala_logger_set_level(logger, HALA_LOG_LEVEL_DEBUG);
    hala_logger_set_default(logger);

    // Log messages at different levels
    HALA_LOG_TRACE_D(HALA_DOMAIN_CORE, "This is a trace message");
    HALA_LOG_DEBUG_D(HALA_DOMAIN_CORE, "This is a debug message");
    HALA_LOG_INFO_D(HALA_DOMAIN_CORE, "This is an info message");
    HALA_LOG_WARN_D(HALA_DOMAIN_CORE, "This is a warning message");
    HALA_LOG_ERROR_D(HALA_DOMAIN_CORE, "This is an error message");

    // Structured logging
    HALA_LOG_STRUCT_BEGIN(HALA_LOG_LEVEL_INFO, HALA_DOMAIN_NUMERIC,
                          "Matrix computation completed");
    HALA_LOG_STRUCT_KV_INT("rows", 1000);
    HALA_LOG_STRUCT_KV_INT("cols", 1000);
    HALA_LOG_STRUCT_KV_FLOAT("time_ms", 123.45);
    HALA_LOG_STRUCT_KV("status", "success");
    HALA_LOG_STRUCT_END();

    hala_logger_flush(logger);
}

/* ════════════════════════════════════════════════════════════════════
 *  Example 3: Assertions
 * ════════════════════════════════════════════════════════════════════ */

void test_assertions(void) {
    printf("\n=== Test 3: Assertions ===\n");

    int x = 10;
    int y = 20;

    // These assertions will pass
    HALA_ASSERT_GT(y, x);
    HALA_ASSERT_LT(x, y);
    HALA_ASSERT_RANGE(x, 0, 100);
    HALA_ASSERT_EQ(x + 10, y);

    printf("All assertions passed!\n");

    // This would fail and abort (commented out for safety)
    // HALA_ASSERT_EQ(x, y);
}

/* ════════════════════════════════════════════════════════════════════
 *  Example 4: Memory Leak Detection
 * ════════════════════════════════════════════════════════════════════ */

void test_leak_detection(void) {
    printf("\n=== Test 4: Memory Leak Detection ===\n");

    hala_leak_detector_set_enabled(true);

    // Allocate some memory
    void* ptr1 = HALA_MALLOC_TRACKED(1024);
    void* ptr2 = HALA_MALLOC_TRACKED(2048);
    void* ptr3 = HALA_MALLOC_TRACKED(512);

    printf("Allocated 3 blocks\n");

    // Free some but not all
    HALA_FREE_TRACKED(ptr1);
    HALA_FREE_TRACKED(ptr3);

    printf("Freed 2 blocks, 1 leak remaining\n");

    // Check for leaks
    int64_t leak_count = hala_leak_detector_alloc_count(
        hala_leak_detector_global());
    int64_t leak_bytes = hala_leak_detector_alloc_bytes(
        hala_leak_detector_global());

    printf("Detected %lld leaks, %lld bytes\n",
           (long long)leak_count, (long long)leak_bytes);

    // Clean up
    HALA_FREE_TRACKED(ptr2);
}

/* ════════════════════════════════════════════════════════════════════
 *  Example 5: Performance Profiling
 * ════════════════════════════════════════════════════════════════════ */

void expensive_computation(void) {
    volatile double sum = 0.0;
    for (int i = 0; i < 1000000; i++) {
        sum += i * 0.5;
    }
}

void test_profiling(void) {
    printf("\n=== Test 5: Performance Profiling ===\n");

    hala_profiler_set_enabled(true);

    HALA_PROFILE("initialization") {
        printf("Initializing...\n");
    }

    for (int i = 0; i < 5; i++) {
        HALA_PROFILE("iteration") {
            HALA_PROFILE("computation") {
                expensive_computation();
            }
            HALA_PROFILE("logging") {
                printf("Iteration %d complete\n", i);
            }
        }
    }

    printf("Profiling complete. Check profile_report.txt\n");
}

/* ════════════════════════════════════════════════════════════════════
 *  Example 6: Retry Mechanism
 * ════════════════════════════════════════════════════════════════════ */

static int g_attempt_count = 0;

hala_status_t flaky_operation(void* data) {
    (void)data;
    g_attempt_count++;

    printf("Attempt %d...\n", g_attempt_count);

    // Fail first 2 attempts, succeed on 3rd
    if (g_attempt_count < 3) {
        return HALA_ERR_TIMEOUT;
    }

    return HALA_OK;
}

void test_retry_mechanism(void) {
    printf("\n=== Test 6: Retry Mechanism ===\n");

    g_attempt_count = 0;

    hala_retry_policy_t policy = hala_retry_policy_create(
        HALA_RETRY_EXPONENTIAL,
        5,          // max 5 attempts
        100000      // 100ms initial delay
    );

    hala_retry_context_t context;
    hala_status_t status = hala_retry_execute_with_context(
        flaky_operation,
        NULL,
        &policy,
        &context
    );

    if (status == HALA_OK) {
        printf("Operation succeeded after %d attempts\n",
               context.current_attempt);
        printf("Total time: %lld us\n",
               (long long)context.total_elapsed_us);
    } else {
        printf("Operation failed after %d attempts\n",
               context.max_attempts);
    }
}

/* ════════════════════════════════════════════════════════════════════
 *  Example 7: Circuit Breaker
 * ════════════════════════════════════════════════════════════════════ */

static int g_service_call_count = 0;

hala_status_t unreliable_service(void* data) {
    (void)data;
    g_service_call_count++;

    // Simulate service that fails frequently
    if (g_service_call_count % 3 == 0) {
        return HALA_OK;
    }
    return HALA_ERR_IO;
}

void test_circuit_breaker(void) {
    printf("\n=== Test 7: Circuit Breaker ===\n");

    g_service_call_count = 0;

    hala_circuit_breaker_t* breaker = hala_circuit_breaker_create(
        3,          // open after 3 failures
        1000000,    // 1 second timeout
        5000000     // 5 second reset timeout
    );

    for (int i = 0; i < 10; i++) {
        hala_status_t status = hala_circuit_breaker_execute(
            breaker,
            unreliable_service,
            NULL
        );

        hala_circuit_state_t state = hala_circuit_breaker_state(breaker);
        const char* state_name =
            (state == HALA_CIRCUIT_CLOSED) ? "CLOSED" :
            (state == HALA_CIRCUIT_OPEN) ? "OPEN" : "HALF_OPEN";

        printf("Call %d: status=%d, circuit=%s\n", i + 1, status, state_name);
    }

    hala_circuit_breaker_destroy(breaker);
}

/* ════════════════════════════════════════════════════════════════════
 *  Example 8: Resource Monitoring
 * ════════════════════════════════════════════════════════════════════ */

void test_resource_monitoring(void) {
    printf("\n=== Test 8: Resource Monitoring ===\n");

    hala_resource_snapshot_t snapshot;
    hala_resource_snapshot_capture(&snapshot);

    printf("System Resources:\n");
    printf("  CPU Count: %d\n", snapshot.cpu_count);
    printf("  Memory Total: %lld MB\n",
           (long long)(snapshot.mem_total_bytes / (1024 * 1024)));
    printf("  Memory Used: %lld MB (%.1f%%)\n",
           (long long)(snapshot.mem_used_bytes / (1024 * 1024)),
           snapshot.mem_usage_percent);
    printf("  Process RSS: %lld MB\n",
           (long long)(snapshot.proc_rss_bytes / (1024 * 1024)));
}

/* ════════════════════════════════════════════════════════════════════
 *  Example 9: Crash Report
 * ════════════════════════════════════════════════════════════════════ */

void test_crash_report(void) {
    printf("\n=== Test 9: Crash Report Generation ===\n");

    hala_crash_report_t report;
    hala_crash_report_generate(&report, "Test crash report");

    printf("Crash report generated:\n");
    printf("  Thread ID: %u\n", report.evidence.thread_id);
    printf("  Memory allocations: %lld\n",
           (long long)report.evidence.mem_alloc_count);
    printf("  Memory frees: %lld\n",
           (long long)report.evidence.mem_free_count);

    // Write to file
    hala_crash_report_write(&report, "crash_report.txt");
    printf("Report written to crash_report.txt\n");
}

/* ════════════════════════════════════════════════════════════════════
 *  Main Test Runner
 * ════════════════════════════════════════════════════════════════════ */

int main(void) {
    printf("HaLa Error Handling and Logging System - Test Suite\n");
    printf("====================================================\n");

    // Initialize systems
    hala_logger_init_from_env();
    hala_debug_init_from_env();

    // Run tests
    test_basic_error_handling();
    test_logging_system();
    test_assertions();
    test_leak_detection();
    test_profiling();
    test_retry_mechanism();
    test_circuit_breaker();
    test_resource_monitoring();
    test_crash_report();

    // Cleanup
    hala_debug_shutdown();
    hala_logger_shutdown();

    printf("\n====================================================\n");
    printf("All tests completed successfully!\n");

    return 0;
}
