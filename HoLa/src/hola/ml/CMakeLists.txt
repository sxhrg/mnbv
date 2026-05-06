add_library(hola_ml STATIC
    tensor.h tensor.cpp
    ops.h ops.cpp
    model.h model.cpp
    layers.h layers.cpp
    serialize.h serialize.cpp
    quantize.h quantize.cpp
    inference.h inference.cpp
    onnx_loader.h onnx_loader.cpp
    runtime.h runtime.cpp
    runtime_workspace.h runtime_workspace.cpp
    runtime_workspace_archive.cpp
    tensor2.h tensor2.cpp
    memory_planner.h memory_planner.cpp
    dataset_manifest.h dataset_manifest.cpp
)

target_include_directories(hola_ml PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_ml PUBLIC
    hola_core
    hola_algo
    hola_diag
    hola_node
    hola_automation
    hola_security
)
target_compile_features(hola_ml PUBLIC cxx_std_20)

add_executable(hola_ml_runtime_probe
    runtime_probe.cpp
)

target_link_libraries(hola_ml_runtime_probe PRIVATE
    hola_ml
)

target_compile_features(hola_ml_runtime_probe PRIVATE cxx_std_20)
