# CMakeLists.txt for HaLa Python bindings

cmake_minimum_required(VERSION 3.18)

if(TARGET _hala_core)
    return()
endif()

# Find Python and pybind11
find_package(Python COMPONENTS Interpreter Development REQUIRED)
find_package(pybind11 CONFIG REQUIRED)

# ══════════════════════════════════════════════════════════════════
#  Core Python Module
# ══════════════════════════════════════════════════════════════════

pybind11_add_module(_hala_core
    python/hala_py_core.cpp
)

target_include_directories(_hala_core PRIVATE
    ${HALA_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(_hala_core PRIVATE
    hala_core
    hala_c
)

if(MINGW)
    set_target_properties(_hala_core PROPERTIES SUFFIX ".pyd")
endif()

# Set output directory for Python artifacts
if(COMMAND hala_apply_python_output_dirs AND HALA_PYTHON_ARTIFACT_DIR)
    hala_apply_python_output_dirs(_hala_core "${HALA_PYTHON_ARTIFACT_DIR}")
endif()

install(TARGETS _hala_core
    LIBRARY DESTINATION hala
    RUNTIME DESTINATION hala
)

# ══════════════════════════════════════════════════════════════════
#  Numeric Python Module
# ══════════════════════════════════════════════════════════════════

pybind11_add_module(_hala_numeric
    python/hala_py_numeric.cpp
)

target_include_directories(_hala_numeric PRIVATE
    ${HALA_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(_hala_numeric PRIVATE
    hala_core
    hala_linalg
    hala_sparse
    hala_ode
    hala_optim
    hala_special
    hala_stats
    hala_c
)

if(MINGW)
    set_target_properties(_hala_numeric PROPERTIES SUFFIX ".pyd")
endif()

if(COMMAND hala_apply_python_output_dirs AND HALA_PYTHON_ARTIFACT_DIR)
    hala_apply_python_output_dirs(_hala_numeric "${HALA_PYTHON_ARTIFACT_DIR}")
endif()

install(TARGETS _hala_numeric
    LIBRARY DESTINATION hala
    RUNTIME DESTINATION hala
)

# ══════════════════════════════════════════════════════════════════
#  Signal/Image Processing Module
# ══════════════════════════════════════════════════════════════════

pybind11_add_module(_hala_signal
    python/hala_py_signal.cpp
)

target_include_directories(_hala_signal PRIVATE
    ${HALA_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(_hala_signal PRIVATE
    hala_core
    hala_signal
    hala_image
    hala_fft
    hala_c
)

if(MINGW)
    set_target_properties(_hala_signal PROPERTIES SUFFIX ".pyd")
endif()

if(COMMAND hala_apply_python_output_dirs AND HALA_PYTHON_ARTIFACT_DIR)
    hala_apply_python_output_dirs(_hala_signal "${HALA_PYTHON_ARTIFACT_DIR}")
endif()

install(TARGETS _hala_signal
    LIBRARY DESTINATION hala
    RUNTIME DESTINATION hala
)

# ══════════════════════════════════════════════════════════════════
#  Machine Learning Module
# ══════════════════════════════════════════════════════════════════

if(TARGET hala_ml)
    pybind11_add_module(_hala_ml
        python/hala_py_ml.cpp
    )

    target_include_directories(_hala_ml PRIVATE
        ${HALA_INCLUDE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../include
    )

    target_link_libraries(_hala_ml PRIVATE
        hala_core
        hala_ml
        hala_c
    )

    if(MINGW)
        set_target_properties(_hala_ml PROPERTIES SUFFIX ".pyd")
    endif()

    if(COMMAND hala_apply_python_output_dirs AND HALA_PYTHON_ARTIFACT_DIR)
        hala_apply_python_output_dirs(_hala_ml "${HALA_PYTHON_ARTIFACT_DIR}")
    endif()

    install(TARGETS _hala_ml
        LIBRARY DESTINATION hala
        RUNTIME DESTINATION hala
    )
endif()

# ══════════════════════════════════════════════════════════════════
#  C API Shared Library
# ══════════════════════════════════════════════════════════════════

add_library(hala_c_api SHARED
    c_api/hala_c_api.c
)

target_include_directories(hala_c_api PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/c_api
    ${HALA_INCLUDE_DIR}
)

target_link_libraries(hala_c_api PRIVATE
    hala_core
    hala_linalg
    hala_sparse
    hala_fft
    hala_special
    hala_stats
    hala_c
)

set_target_properties(hala_c_api PROPERTIES
    OUTPUT_NAME "hala_c"
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)

if(WIN32)
    set_target_properties(hala_c_api PROPERTIES
        WINDOWS_EXPORT_ALL_SYMBOLS ON
    )
endif()

install(TARGETS hala_c_api
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
    ARCHIVE DESTINATION lib
)

install(FILES c_api/hala_c_api.h
    DESTINATION include
)

# ══════════════════════════════════════════════════════════════════
#  Type Stubs Generation
# ══════════════════════════════════════════════════════════════════

if(Python_FOUND)
    # Generate .pyi stub files for type checking
    add_custom_target(generate_stubs
        COMMAND ${Python_EXECUTABLE} -m pybind11_stubgen _hala_core -o ${CMAKE_CURRENT_BINARY_DIR}/stubs
        COMMAND ${Python_EXECUTABLE} -m pybind11_stubgen _hala_numeric -o ${CMAKE_CURRENT_BINARY_DIR}/stubs
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Generating Python type stubs"
        VERBATIM
    )
endif()

# ══════════════════════════════════════════════════════════════════
#  Documentation
# ══════════════════════════════════════════════════════════════════

find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
    set(DOXYGEN_GENERATE_HTML YES)
    set(DOXYGEN_GENERATE_MAN NO)
    set(DOXYGEN_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/docs)

    doxygen_add_docs(bindings_docs
        ${CMAKE_CURRENT_SOURCE_DIR}/c_api
        ${CMAKE_CURRENT_SOURCE_DIR}/python
        COMMENT "Generate C API documentation"
    )
endif()
