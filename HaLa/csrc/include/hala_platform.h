/**
 * hala_platform.h - Platform abstraction macros
 *
 * Cross-platform support for Windows/Linux/macOS, x86/ARM.
 */
#ifndef HALA_PLATFORM_H
#define HALA_PLATFORM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#if defined(_MSC_VER) && !defined(_USE_MATH_DEFINES)
#define _USE_MATH_DEFINES
#endif
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_E
#define M_E 2.71828182845904523536
#endif

/* ── Compiler detection ─────────────────────────────────────────── */
#if defined(_MSC_VER)
    #define HALA_MSVC 1
    #define HALA_COMPILER "MSVC"
#elif defined(__clang__)
    #define HALA_CLANG 1
    #define HALA_COMPILER "Clang"
#elif defined(__GNUC__)
    #define HALA_GCC 1
    #define HALA_COMPILER "GCC"
#else
    #define HALA_COMPILER "Unknown"
#endif

/* ── OS detection ───────────────────────────────────────────────── */
#if defined(_WIN32) || defined(_WIN64)
    #define HALA_WINDOWS 1
#elif defined(__APPLE__)
    #define HALA_MACOS 1
#elif defined(__linux__)
    #define HALA_LINUX 1
#endif

/* ── Architecture detection ─────────────────────────────────────── */
#if defined(__x86_64__) || defined(_M_X64)
    #define HALA_X86_64 1
#elif defined(__i386__) || defined(_M_IX86)
    #define HALA_X86 1
#elif defined(__aarch64__) || defined(_M_ARM64)
    #define HALA_ARM64 1
#elif defined(__arm__) || defined(_M_ARM)
    #define HALA_ARM32 1
#endif

/* ── Export/Import macros ───────────────────────────────────────── */
#ifdef HALA_WINDOWS
    #ifdef HALA_BUILD_SHARED
        #define HALA_EXPORT __declspec(dllexport)
    #else
        #define HALA_EXPORT __declspec(dllimport)
    #endif
    #define HALA_HIDDEN
#else
    #define HALA_EXPORT __attribute__((visibility("default")))
    #define HALA_HIDDEN __attribute__((visibility("hidden")))
#endif

/* When building the library itself, always export */
#ifdef HALA_BUILDING
    #undef HALA_EXPORT
    #ifdef HALA_WINDOWS
        #define HALA_EXPORT __declspec(dllexport)
    #else
        #define HALA_EXPORT __attribute__((visibility("default")))
    #endif
#endif

/* ── Aligned memory ─────────────────────────────────────────────── */
#define HALA_ALIGNMENT 64  /* Cache line + AVX-512 */

#ifdef HALA_WINDOWS
    #include <malloc.h>
    #define HALA_ALIGNED_ALLOC(size, align) _aligned_malloc((size), (align))
    #define HALA_ALIGNED_FREE(ptr)          _aligned_free(ptr)
#else
    #include <stdlib.h>
    static inline void* hala_posix_aligned_alloc(size_t align, size_t size) {
        /* aligned_alloc requires size to be multiple of align */
        size_t aligned_size = (size + align - 1) & ~(align - 1);
        return aligned_alloc(align, aligned_size);
    }
    #define HALA_ALIGNED_ALLOC(size, align) hala_posix_aligned_alloc((align), (size))
    #define HALA_ALIGNED_FREE(ptr)          free(ptr)
#endif

/* ── Atomic operations ──────────────────────────────────────────── */
#ifdef HALA_MSVC
    #include <intrin.h>
    #define HALA_ATOMIC_INC(ptr)  _InterlockedIncrement((long volatile*)(ptr))
    #define HALA_ATOMIC_DEC(ptr)  _InterlockedDecrement((long volatile*)(ptr))
    #define HALA_ATOMIC_LOAD(ptr) (*(volatile int32_t*)(ptr))
#else
    #define HALA_ATOMIC_INC(ptr)  __atomic_add_fetch((ptr), 1, __ATOMIC_SEQ_CST)
    #define HALA_ATOMIC_DEC(ptr)  __atomic_sub_fetch((ptr), 1, __ATOMIC_SEQ_CST)
    #define HALA_ATOMIC_LOAD(ptr) __atomic_load_n((ptr), __ATOMIC_SEQ_CST)
#endif

/* ── Inline / restrict ──────────────────────────────────────────── */
#ifdef HALA_MSVC
    #define HALA_INLINE    __forceinline
    #define HALA_RESTRICT  __restrict
    #define HALA_ALIGN(n)  __declspec(align(n))
#else
    #define HALA_INLINE    static inline __attribute__((always_inline))
    #define HALA_RESTRICT  __restrict__
    #define HALA_ALIGN(n)  __attribute__((aligned(n)))
#endif

/* ── Branch prediction hints ────────────────────────────────────── */
#ifdef HALA_MSVC
    #define HALA_LIKELY(x)   (x)
    #define HALA_UNLIKELY(x) (x)
#else
    #define HALA_LIKELY(x)   __builtin_expect(!!(x), 1)
    #define HALA_UNLIKELY(x) __builtin_expect(!!(x), 0)
#endif

/* ── Thread local storage ───────────────────────────────────────── */
#ifdef HALA_MSVC
    #define HALA_THREAD_LOCAL __declspec(thread)
#else
    #define HALA_THREAD_LOCAL _Thread_local
#endif

/* ── Min/Max ────────────────────────────────────────────────────── */
#define HALA_MIN(a, b) ((a) < (b) ? (a) : (b))
#define HALA_MAX(a, b) ((a) > (b) ? (a) : (b))

/* ── Error codes ────────────────────────────────────────────────── */
typedef int32_t hala_status_t;
enum {
    HALA_OK = 0,
    HALA_ERR_NULL_PTR = -1,
    HALA_ERR_ALLOC = -2,
    HALA_ERR_SHAPE = -3,
    HALA_ERR_DTYPE = -4,
    HALA_ERR_INDEX = -5,
    HALA_ERR_SINGULAR = -6,
    HALA_ERR_CONVERGENCE = -7,
    HALA_ERR_INVALID_ARG = -8,
    HALA_ERR_NOT_IMPLEMENTED = -9,
    HALA_ERR_OUT_OF_MEMORY = -10,
};

typedef char hala_status_type_is_i32_[sizeof(hala_status_t) == sizeof(int32_t) ? 1 : -1];

#endif /* HALA_PLATFORM_H */
