# HalaPlatform.cmake - Platform detection and configuration

# ── OS detection ─────────────────────────────────────────────────
if(WIN32)
    set(HALA_OS "Windows")
    set(HALA_MATH_LIB "")
elseif(APPLE)
    set(HALA_OS "macOS")
    set(HALA_MATH_LIB m)
elseif(UNIX)
    set(HALA_OS "Linux")
    set(HALA_MATH_LIB m)
endif()

# ── Architecture detection ───────────────────────────────────────
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    set(HALA_ARCH "x86_64")
    set(HALA_IS_X86 TRUE)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
    set(HALA_ARCH "arm64")
    set(HALA_IS_ARM TRUE)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "arm|ARM")
    set(HALA_ARCH "arm32")
    set(HALA_IS_ARM TRUE)
else()
    set(HALA_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
endif()

message(STATUS "HaLa: OS=${HALA_OS}, Arch=${HALA_ARCH}, Compiler=${CMAKE_C_COMPILER_ID}")
