cmake_minimum_required(VERSION 3.15)

# Codegen library
set(CODEGEN_SOURCES
    ir.cpp
    passes.cpp
    codegen.cpp
    jit.cpp
    symbolic.cpp
    analysis.cpp
    optimization.cpp
    backend.cpp
    symbolic_compiler.cpp
)

set(CODEGEN_HEADERS
    ir.hpp
    passes.hpp
    codegen.hpp
    jit.hpp
    symbolic.hpp
    analysis.hpp
    optimization.hpp
    backend.hpp
    symbolic_compiler.hpp
)

add_library(hala_codegen STATIC ${CODEGEN_SOURCES})

target_include_directories(hala_codegen PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_compile_features(hala_codegen PUBLIC cxx_std_17)

# Optional LLVM support
find_package(LLVM QUIET)
if(LLVM_FOUND)
    target_include_directories(hala_codegen PRIVATE ${LLVM_INCLUDE_DIRS})
    target_link_libraries(hala_codegen PRIVATE ${LLVM_LIBRARIES})
    target_compile_definitions(hala_codegen PRIVATE HALA_USE_LLVM)
endif()

# Optional CUDA support
find_package(CUDA QUIET)
if(CUDA_FOUND)
    target_include_directories(hala_codegen PRIVATE ${CUDA_INCLUDE_DIRS})
    target_compile_definitions(hala_codegen PRIVATE HALA_USE_CUDA)
endif()

# Install targets
install(TARGETS hala_codegen
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${CODEGEN_HEADERS}
    DESTINATION include/hala/codegen
)
