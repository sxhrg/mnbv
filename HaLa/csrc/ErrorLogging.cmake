# CMake configuration for Error Handling and Logging System

# Error handling and logging sources
set(HALA_ERROR_LOGGING_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/core/hala_logging.c
    ${CMAKE_CURRENT_SOURCE_DIR}/core/hala_diagnostics.c
    ${CMAKE_CURRENT_SOURCE_DIR}/core/hala_error_recovery.c
)

# Error handling and logging headers
set(HALA_ERROR_LOGGING_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/include/hala_logging.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/hala_diagnostics.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/hala_error_recovery.h
)

# Add to main library
target_sources(hala PRIVATE ${HALA_ERROR_LOGGING_SOURCES})

# Platform-specific dependencies
if(WIN32)
    # Windows-specific libraries
    target_link_libraries(hala PRIVATE psapi)  # For process memory info
elseif(UNIX)
    # Unix-specific libraries
    target_link_libraries(hala PRIVATE pthread)
    if(NOT APPLE)
        target_link_libraries(hala PRIVATE rt)  # For clock_gettime
    endif()
endif()

# Debug build options
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(hala PRIVATE
        HALA_DEBUG
        HALA_ENABLE_LEAK_DETECTION
    )
endif()

# Optional features
option(HALA_ENABLE_ASYNC_LOGGING "Enable asynchronous logging" ON)
option(HALA_ENABLE_PROFILING "Enable performance profiling" ON)
option(HALA_ENABLE_CRASH_HANDLER "Install crash signal handlers" ON)

if(HALA_ENABLE_ASYNC_LOGGING)
    target_compile_definitions(hala PRIVATE HALA_ASYNC_LOGGING)
endif()

if(HALA_ENABLE_PROFILING)
    target_compile_definitions(hala PRIVATE HALA_ENABLE_PROFILING)
endif()

if(HALA_ENABLE_CRASH_HANDLER)
    target_compile_definitions(hala PRIVATE HALA_ENABLE_CRASH_HANDLER)
endif()

# Test executable
if(BUILD_TESTING)
    add_executable(test_error_logging
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_error_logging.c
    )

    target_link_libraries(test_error_logging PRIVATE hala)

    target_compile_definitions(test_error_logging PRIVATE
        HALA_DEBUG
        HALA_ENABLE_LEAK_DETECTION
    )

    add_test(NAME ErrorLoggingTest COMMAND test_error_logging)
endif()

# Installation
install(FILES ${HALA_ERROR_LOGGING_HEADERS}
    DESTINATION include/hala
)

# Documentation
install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/core/ERROR_LOGGING_SYSTEM.md
    DESTINATION share/doc/hala
)
