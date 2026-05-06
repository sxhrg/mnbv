# hola_gpu - GPU compute and device management

add_library(hola_gpu STATIC
    gpu_device.h
    gpu_device.cpp
    vulkan_device.h
    vulkan_device.cpp
    gpu_compute.h
    gpu_compute.cpp
    device_caps.h
    device_caps.cpp
    texture.h
    texture.cpp
    shader.h
    shader.cpp
    gpu_device2.h
    gpu_device2.cpp
    shader_ir.h
    shader_ir.cpp
    gpu_transfer.h
    gpu_transfer.cpp
)

target_include_directories(hola_gpu PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_gpu PUBLIC hola_core hola_img hola_simd)

if(HOLA_WITH_VULKAN)
    find_package(Vulkan QUIET)
    if(Vulkan_FOUND)
        target_compile_definitions(hola_gpu PUBLIC HOLA_WITH_VULKAN)
        target_link_libraries(hola_gpu PUBLIC Vulkan::Vulkan)
    else()
        message(WARNING "HOLA_WITH_VULKAN is ON, but Vulkan SDK was not found. Disabling Vulkan backend for this configure.")
        message(STATUS "Vulkan SDK not found; forcing HOLA_WITH_VULKAN=OFF so the build can fall back without Vulkan headers.")
        set(HOLA_WITH_VULKAN OFF CACHE BOOL "Enable Vulkan GPU backend" FORCE)
    endif()
endif()

if(HOLA_WITH_D3D12)
    target_compile_definitions(hola_gpu PUBLIC HOLA_WITH_D3D12)
endif()

if(HOLA_WITH_METAL)
    target_compile_definitions(hola_gpu PUBLIC HOLA_WITH_METAL)
endif()

# Test executable
