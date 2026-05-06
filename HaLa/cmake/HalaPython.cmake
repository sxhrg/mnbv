# HalaPython.cmake - Python 打包与绑定辅助逻辑

set(HALA_PYTHON_PACKAGE_DIR "" CACHE PATH "Python 包原生产物输出目录")

function(hala_resolve_python_artifact_layout)
    if(HALA_PYTHON_PACKAGE_DIR)
        file(TO_CMAKE_PATH "${HALA_PYTHON_PACKAGE_DIR}" _hala_package_dir)
    elseif(CMAKE_LIBRARY_OUTPUT_DIRECTORY)
        file(TO_CMAKE_PATH "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}" _hala_package_dir)
    elseif(HALA_BUILD_PYTHON)
        set(_hala_package_dir "${CMAKE_SOURCE_DIR}/src/hala")
    else()
        set(_hala_package_dir "")
    endif()

    if(_hala_package_dir)
        set(HALA_PYTHON_ARTIFACT_DIR "${_hala_package_dir}" PARENT_SCOPE)
        set(HALA_PYTHON_NATIVE_DIR "${_hala_package_dir}/_native" PARENT_SCOPE)
    else()
        set(HALA_PYTHON_ARTIFACT_DIR "" PARENT_SCOPE)
        set(HALA_PYTHON_NATIVE_DIR "" PARENT_SCOPE)
    endif()

    set(HALA_NATIVE_ARCHIVE_DIR "${CMAKE_BINARY_DIR}/native-archives" PARENT_SCOPE)
endfunction()

function(hala_collect_mingw_runtime_dlls out_var)
    if(NOT WIN32 OR NOT MINGW)
        set(${out_var} "" PARENT_SCOPE)
        return()
    endif()

    set(_hala_runtime_names
        libgcc_s_seh-1.dll
        libstdc++-6.dll
        libwinpthread-1.dll
    )
    set(_hala_runtime_dlls)
    set(_hala_compiler_candidates)

    if(CMAKE_CXX_COMPILER)
        list(APPEND _hala_compiler_candidates "${CMAKE_CXX_COMPILER}")
    endif()
    if(CMAKE_C_COMPILER)
        list(APPEND _hala_compiler_candidates "${CMAKE_C_COMPILER}")
    endif()

    list(REMOVE_DUPLICATES _hala_compiler_candidates)

    foreach(_hala_compiler IN LISTS _hala_compiler_candidates)
        foreach(_hala_runtime_name IN LISTS _hala_runtime_names)
            execute_process(
                COMMAND "${_hala_compiler}" "-print-file-name=${_hala_runtime_name}"
                OUTPUT_VARIABLE _hala_runtime_path
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            if(_hala_runtime_path
               AND NOT _hala_runtime_path STREQUAL _hala_runtime_name
               AND EXISTS "${_hala_runtime_path}")
                list(APPEND _hala_runtime_dlls "${_hala_runtime_path}")
            endif()
        endforeach()
    endforeach()

    list(REMOVE_DUPLICATES _hala_runtime_dlls)
    set(${out_var} "${_hala_runtime_dlls}" PARENT_SCOPE)
endfunction()

function(hala_register_python_runtime_dlls runtime_dlls)
    if(NOT runtime_dlls)
        return()
    endif()

    get_property(_hala_registered GLOBAL PROPERTY HALA_PYTHON_RUNTIME_DLLS)
    if(_hala_registered)
        list(APPEND _hala_registered ${runtime_dlls})
    else()
        set(_hala_registered ${runtime_dlls})
    endif()

    list(REMOVE_DUPLICATES _hala_registered)
    set_property(GLOBAL PROPERTY HALA_PYTHON_RUNTIME_DLLS "${_hala_registered}")
endfunction()

function(hala_get_python_runtime_dlls out_var)
    get_property(_hala_runtime_dlls GLOBAL PROPERTY HALA_PYTHON_RUNTIME_DLLS)
    if(NOT _hala_runtime_dlls)
        set(_hala_runtime_dlls "")
    endif()
    set(${out_var} "${_hala_runtime_dlls}" PARENT_SCOPE)
endfunction()

function(hala_apply_python_output_dirs target output_dir)
    if(NOT TARGET ${target} OR NOT output_dir)
        return()
    endif()

    # Create the Python artifact directory during configure time so parallel
    # post-build steps do not race to create the same path on Windows/Ninja.
    file(MAKE_DIRECTORY "${output_dir}")

    if(HALA_NATIVE_ARCHIVE_DIR)
        set(_hala_archive_dir "${HALA_NATIVE_ARCHIVE_DIR}/${target}")
    else()
        set(_hala_archive_dir "${CMAKE_BINARY_DIR}/native-archives/${target}")
    endif()

    set_target_properties(${target} PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${output_dir}"
        RUNTIME_OUTPUT_DIRECTORY "${output_dir}"
        ARCHIVE_OUTPUT_DIRECTORY "${_hala_archive_dir}"
    )

    foreach(config Debug Release RelWithDebInfo MinSizeRel)
        string(TOUPPER "${config}" config_upper)
        set_target_properties(${target} PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY_${config_upper} "${output_dir}"
            RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${output_dir}"
            ARCHIVE_OUTPUT_DIRECTORY_${config_upper} "${_hala_archive_dir}/${config}"
        )
    endforeach()

    hala_collect_mingw_runtime_dlls(_hala_runtime_dlls)
    if(_hala_runtime_dlls)
        hala_register_python_runtime_dlls("${_hala_runtime_dlls}")
        get_property(_hala_runtime_destinations GLOBAL PROPERTY HALA_PYTHON_RUNTIME_DLL_DESTINATIONS)
        if(NOT _hala_runtime_destinations)
            set(_hala_runtime_destinations "")
        endif()

        list(FIND _hala_runtime_destinations "${output_dir}" _hala_runtime_destination_index)
        if(_hala_runtime_destination_index EQUAL -1)
            foreach(_hala_runtime_dll IN LISTS _hala_runtime_dlls)
                add_custom_command(
                    TARGET ${target}
                    POST_BUILD
                    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_hala_runtime_dll}" "${output_dir}"
                    VERBATIM
                )
            endforeach()

            list(APPEND _hala_runtime_destinations "${output_dir}")
            set_property(GLOBAL PROPERTY HALA_PYTHON_RUNTIME_DLL_DESTINATIONS "${_hala_runtime_destinations}")
        endif()
    endif()
endfunction()

function(hala_find_pybind11 out_var)
    if(TARGET pybind11::module)
        set(${out_var} TRUE PARENT_SCOPE)
        return()
    endif()

    find_package(pybind11 CONFIG QUIET)

    if(NOT pybind11_FOUND)
        set(_hala_python_candidates)

        if(Python3_EXECUTABLE)
            list(APPEND _hala_python_candidates "${Python3_EXECUTABLE}")
        endif()

        if(PYTHON_EXECUTABLE)
            list(APPEND _hala_python_candidates "${PYTHON_EXECUTABLE}")
        endif()

        list(REMOVE_DUPLICATES _hala_python_candidates)

        foreach(_hala_python IN LISTS _hala_python_candidates)
            execute_process(
                COMMAND "${_hala_python}" -m pybind11 --cmakedir
                RESULT_VARIABLE _hala_pybind11_result
                OUTPUT_VARIABLE _hala_pybind11_dir
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )

            if(_hala_pybind11_result EQUAL 0 AND EXISTS "${_hala_pybind11_dir}")
                set(pybind11_DIR "${_hala_pybind11_dir}" CACHE PATH "pybind11 CMake package path" FORCE)
                find_package(pybind11 CONFIG QUIET)
            endif()

            if(pybind11_FOUND)
                break()
            endif()
        endforeach()
    endif()

    set(${out_var} ${pybind11_FOUND} PARENT_SCOPE)
endfunction()
