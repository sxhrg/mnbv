add_library(hola_diag STATIC
    trace.h trace.cpp
    metrics.h metrics.cpp
    crash_report.h crash_report.cpp
    health.h health.cpp
    health_session_reporter.h health_session_reporter.cpp
    perf_baseline.h perf_baseline.cpp
    profiler.h profiler.cpp
    leak_detector.h leak_detector.cpp
    log_analyzer.h log_analyzer.cpp
    log_sink.h log_sink.cpp
    test_host.h test_host.cpp
    gpu_regression.h gpu_regression.cpp
)
target_include_directories(hola_diag PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_diag PUBLIC hola_core)
target_compile_features(hola_diag PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/health_session_reporter_smoke.cpp)
    add_executable(hola_diag_health_session_reporter_smoke
        health_session_reporter_smoke.cpp
    )
    target_link_libraries(hola_diag_health_session_reporter_smoke PRIVATE hola_diag)
    add_test(NAME hola_diag_health_session_reporter_smoke
             COMMAND hola_diag_health_session_reporter_smoke)
endif()
