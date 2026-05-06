# Tests CMakeLists.txt

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_plugin_fixture.c)
    add_library(test_plugin_fixture SHARED test_plugin_fixture.c)
    target_include_directories(test_plugin_fixture PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(test_plugin_fixture PRIVATE HALA_BUILDING)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_plugin_bad_abi_fixture.c)
    add_library(test_plugin_bad_abi_fixture SHARED test_plugin_bad_abi_fixture.c)
    target_include_directories(test_plugin_bad_abi_fixture PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(test_plugin_bad_abi_fixture PRIVATE HALA_BUILDING)
endif()

# Core array tests (C)
add_executable(test_array test_array.c)
target_include_directories(test_array PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_array PRIVATE hala_c hala_core ${HALA_MATH_LIB})
add_test(NAME test_array COMMAND test_array)

# Runtime / ABI / memory foundation tests (C)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_runtime.c)
    add_executable(test_runtime test_runtime.c)
    target_include_directories(test_runtime PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_runtime PRIVATE hala_core ${HALA_MATH_LIB})
    add_test(NAME test_runtime COMMAND test_runtime)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_abi.c)
    add_executable(test_abi test_abi.c)
    target_include_directories(test_abi PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_abi PRIVATE hala_sparse hala_core ${HALA_MATH_LIB})
    add_test(NAME test_abi COMMAND test_abi)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_mempool.c)
    add_executable(test_mempool test_mempool.c)
    target_include_directories(test_mempool PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_mempool PRIVATE hala_core ${HALA_MATH_LIB})
    add_test(NAME test_mempool COMMAND test_mempool)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_hala_header_surface.c)
    add_executable(test_hala_header_surface test_hala_header_surface.c)
    target_include_directories(test_hala_header_surface PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_hala_header_surface PRIVATE hala_core ${HALA_MATH_LIB})
    add_test(NAME test_hala_header_surface COMMAND test_hala_header_surface)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_plugin_loader.c)
    add_executable(test_plugin_loader test_plugin_loader.c)
    target_include_directories(test_plugin_loader PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(test_plugin_loader PRIVATE
        HALA_BUILDING
        HALA_TEST_PLUGIN_FIXTURE_PATH="$<TARGET_FILE:test_plugin_fixture>"
        HALA_TEST_PLUGIN_BAD_ABI_FIXTURE_PATH="$<TARGET_FILE:test_plugin_bad_abi_fixture>"
    )
    add_dependencies(test_plugin_loader test_plugin_fixture test_plugin_bad_abi_fixture)
    target_link_libraries(test_plugin_loader PRIVATE hala_core ${HALA_MATH_LIB})
    add_test(NAME test_plugin_loader COMMAND test_plugin_loader)
endif()

# Image/pixel/I-O tests (C)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_image_api.c)
    add_executable(test_image_api test_image_api.c)
    target_include_directories(test_image_api PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_image_api PRIVATE hala_image hala_core ${HALA_MATH_LIB})
    add_test(NAME test_image_api COMMAND test_image_api)
endif()

# Linalg tests (C++)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_linalg.cpp)
    add_executable(test_linalg test_linalg.cpp)
    target_include_directories(test_linalg PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_linalg PRIVATE hala_linalg hala_core ${HALA_MATH_LIB})
    add_test(NAME test_linalg COMMAND test_linalg)
endif()

# FFT tests (C++)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_fft.cpp)
    add_executable(test_fft test_fft.cpp)
    target_include_directories(test_fft PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_fft PRIVATE hala_fft hala_core ${HALA_MATH_LIB})
    add_test(NAME test_fft COMMAND test_fft)
endif()

# Special functions tests (C++)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_special.cpp)
    add_executable(test_special test_special.cpp)
    target_include_directories(test_special PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_special PRIVATE hala_special hala_core ${HALA_MATH_LIB})
    add_test(NAME test_special COMMAND test_special)
endif()

# Task scheduler tests (C)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_task_scheduler.c)
    add_executable(test_task_scheduler test_task_scheduler.c)
    target_include_directories(test_task_scheduler PRIVATE
        ${HALA_INCLUDE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(test_task_scheduler PRIVATE hala_scheduler hala_core ${HALA_MATH_LIB})
    add_test(NAME test_task_scheduler COMMAND test_task_scheduler)
endif()

# Shell workspace tests (C++)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_shell_workspace.cpp)
    set(HALA_SHELL_WORKSPACE_TEST_SOURCE ${PROJECT_SOURCE_DIR}/csrc/tests/test_shell_workspace.cpp)
    add_executable(test_shell_workspace ${HALA_SHELL_WORKSPACE_TEST_SOURCE})
    target_include_directories(test_shell_workspace PRIVATE
        ${HALA_INCLUDE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(test_shell_workspace PRIVATE hala_shell)
    add_test(NAME test_shell_workspace COMMAND test_shell_workspace)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_shell_delivery_registry.cpp)
    add_executable(test_shell_delivery_registry test_shell_delivery_registry.cpp)
    target_include_directories(test_shell_delivery_registry PRIVATE
        ${HALA_INCLUDE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(test_shell_delivery_registry PRIVATE hala_shell)
    add_test(NAME test_shell_delivery_registry COMMAND test_shell_delivery_registry)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_shell_offline_distribution.cpp)
    add_executable(test_shell_offline_distribution test_shell_offline_distribution.cpp)
    target_include_directories(test_shell_offline_distribution PRIVATE
        ${HALA_INCLUDE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(test_shell_offline_distribution PRIVATE hala_shell)
    add_test(NAME test_shell_offline_distribution COMMAND test_shell_offline_distribution)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_shell_route_registry.cpp)
    add_executable(test_shell_route_registry test_shell_route_registry.cpp)
    target_include_directories(test_shell_route_registry PRIVATE
        ${HALA_INCLUDE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(test_shell_route_registry PRIVATE hala_shell)
    add_test(NAME test_shell_route_registry COMMAND test_shell_route_registry)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_shell_release_train_registry.cpp)
    add_executable(test_shell_release_train_registry test_shell_release_train_registry.cpp)
    target_include_directories(test_shell_release_train_registry PRIVATE
        ${HALA_INCLUDE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(test_shell_release_train_registry PRIVATE hala_shell)
    add_test(NAME test_shell_release_train_registry COMMAND test_shell_release_train_registry)
endif()

# Sparse tests (C++)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_sparse.cpp)
    add_executable(test_sparse test_sparse.cpp)
    target_include_directories(test_sparse PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_sparse PRIVATE hala_sparse hala_core ${HALA_MATH_LIB})
    add_test(NAME test_sparse COMMAND test_sparse)
endif()

# Stats tests (C++)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_stats.cpp)
    add_executable(test_stats test_stats.cpp)
    target_include_directories(test_stats PRIVATE ${HALA_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_stats PRIVATE hala_stats hala_special hala_linalg hala_core ${HALA_MATH_LIB})
    add_test(NAME test_stats COMMAND test_stats)
endif()
