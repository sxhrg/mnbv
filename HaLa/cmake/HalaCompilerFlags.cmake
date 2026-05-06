# HalaCompilerFlags.cmake - Compiler flags and SIMD detection

# ── Base flags ───────────────────────────────────────────────────
if(MSVC)
    add_compile_options(
        /W3
        /fp:fast
        "$<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>,$<CONFIG:MinSizeRel>>:/O2>"
    )
    # MSVC enables SSE2 by default on x64
    if(HALA_ENABLE_AVX2)
        add_compile_options(/arch:AVX2)
    endif()
    if(HALA_ENABLE_AVX512)
        add_compile_options(/arch:AVX512)
    endif()
else()
    # GCC / Clang
    add_compile_options(-Wall -Wextra -O2 -ffast-math)

    if(HALA_IS_X86)
        add_compile_options(-msse2)
        if(HALA_ENABLE_AVX2)
            add_compile_options(-mavx2 -mfma)
        endif()
        if(HALA_ENABLE_AVX512)
            add_compile_options(-mavx512f)
        endif()
    elseif(HALA_IS_ARM)
        # NEON is default on ARM64
        if(NOT HALA_ARCH STREQUAL "arm64")
            add_compile_options(-mfpu=neon)
        endif()
    endif()
endif()

# ── SIMD feature summary ────────────────────────────────────────
message(STATUS "HaLa SIMD: AVX2=${HALA_ENABLE_AVX2}, AVX512=${HALA_ENABLE_AVX512}")
