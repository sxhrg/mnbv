/**
 * hala_abi.c - Cross-Language ABI & Object Lifecycle Implementation
 *
 * Document: HaLa-PLAN-02, Topic 02
 * Implements: handle model, ownership rules, version signature,
 *             release responsibility, FFI conversion table, plugin loader.
 *
 * Thread safety: generation counter is atomic; destructor registry
 * is write-once-at-init so no lock needed after startup.
 */
#define HALA_BUILDING
#include "hala_abi.h"
#include "hala_array.h"
#include "hala_container.h"
#include "hala_memory.h"
#include "hala_sparse.h"
#include "hala_error_macros.h"

#include <stdio.h>
#include <string.h>

#ifdef HALA_WINDOWS
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
#else
    #include <dlfcn.h>
    #include <sched.h>
#endif

/* ================================================================
 *  Internal globals
 * ================================================================ */

static volatile int32_t g_handle_generation = 0;

/** Destructor registry and dynamically-sized live-generation table. */
#define HALA_DESTRUCTOR_TABLE_SIZE 4096
#define HALA_INITIAL_LIVE_HANDLE_CAPACITY 256u

static hala_destructor_fn g_destructors[HALA_DESTRUCTOR_TABLE_SIZE];
static uint32_t* g_live_handle_generations = NULL;
static size_t g_live_handle_capacity = 0;
static volatile int32_t g_live_handle_lock = 0;
static volatile int32_t g_abi_init_state = 0;

static uint32_t next_generation(void);
static void array_destructor(void* ptr);
static void sparse_destructor(void* ptr);
static void plugin_destructor(void* ptr);
static void device_buffer_destructor(void* ptr);
static void hala_ensure_abi_initialized(void);
static void hala_spin_pause(void);
static void hala_lock_i32(volatile int32_t* lock);
static void hala_unlock_i32(volatile int32_t* lock);
static int hala_register_live_generation(uint32_t generation);
static void hala_unregister_live_generation(uint32_t generation);
static int hala_handle_generation_is_live(uint32_t generation);
static int hala_ensure_live_generation_capacity_locked(size_t min_capacity);

#ifdef HALA_MSVC
HALA_INLINE int hala_atomic_compare_exchange_i32(
    volatile int32_t* ptr,
    int32_t expected,
    int32_t desired)
{
    return _InterlockedCompareExchange((long volatile*)ptr, desired, expected) == expected;
}

HALA_INLINE void hala_atomic_store_i32(volatile int32_t* ptr, int32_t value)
{
    _InterlockedExchange((long volatile*)ptr, value);
}
#else
HALA_INLINE int hala_atomic_compare_exchange_i32(
    volatile int32_t* ptr,
    int32_t expected,
    int32_t desired)
{
    return __atomic_compare_exchange_n(ptr, &expected, desired, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

HALA_INLINE void hala_atomic_store_i32(volatile int32_t* ptr, int32_t value)
{
    __atomic_store_n(ptr, value, __ATOMIC_SEQ_CST);
}
#endif

static void hala_spin_pause(void) {
#ifdef HALA_WINDOWS
    Sleep(0);
#else
    sched_yield();
#endif
}

static void hala_lock_i32(volatile int32_t* lock) {
    while (!hala_atomic_compare_exchange_i32(lock, 0, 1)) {
        hala_spin_pause();
    }
}

static void hala_unlock_i32(volatile int32_t* lock) {
    hala_atomic_store_i32(lock, 0);
}

static int hala_ensure_live_generation_capacity_locked(size_t min_capacity) {
    uint32_t* grown = NULL;
    size_t new_capacity = g_live_handle_capacity;

    if (new_capacity >= min_capacity) return 1;

    if (new_capacity == 0u) {
        new_capacity = HALA_INITIAL_LIVE_HANDLE_CAPACITY;
    }
    while (new_capacity < min_capacity) {
        if (new_capacity > (SIZE_MAX / 2u)) {
            new_capacity = min_capacity;
            break;
        }
        new_capacity *= 2u;
    }

    grown = (uint32_t*)hala_realloc(
        g_live_handle_generations,
        new_capacity * sizeof(*g_live_handle_generations));
    if (!grown) return 0;

    if (new_capacity > g_live_handle_capacity) {
        memset(
            grown + g_live_handle_capacity,
            0,
            (new_capacity - g_live_handle_capacity) * sizeof(*grown));
    }

    g_live_handle_generations = grown;
    g_live_handle_capacity = new_capacity;
    return 1;
}

static int hala_register_live_generation(uint32_t generation) {
    size_t i;
    int result = 0;

    if (generation == 0u) return 0;

    hala_lock_i32(&g_live_handle_lock);
    for (i = 0; i < g_live_handle_capacity; ++i) {
        if (g_live_handle_generations[i] == generation) {
            result = 1;
            break;
        }
        if (g_live_handle_generations[i] == 0u) {
            g_live_handle_generations[i] = generation;
            result = 1;
            break;
        }
    }

    if (!result) {
        size_t old_capacity = g_live_handle_capacity;
        if (hala_ensure_live_generation_capacity_locked(g_live_handle_capacity + 1u)) {
            for (i = old_capacity; i < g_live_handle_capacity; ++i) {
                if (g_live_handle_generations[i] == 0u) {
                    g_live_handle_generations[i] = generation;
                    result = 1;
                    break;
                }
            }
        }
    }

    hala_unlock_i32(&g_live_handle_lock);
    return result;
}

static void hala_unregister_live_generation(uint32_t generation) {
    size_t i;

    if (generation == 0u || !g_live_handle_generations) return;

    hala_lock_i32(&g_live_handle_lock);
    for (i = 0; i < g_live_handle_capacity; ++i) {
        if (g_live_handle_generations[i] == generation) {
            g_live_handle_generations[i] = 0u;
            break;
        }
    }
    hala_unlock_i32(&g_live_handle_lock);
}

static int hala_handle_generation_is_live(uint32_t generation) {
    size_t i;
    int is_live = 0;

    if (generation == 0u || !g_live_handle_generations) return 0;

    hala_lock_i32(&g_live_handle_lock);
    for (i = 0; i < g_live_handle_capacity; ++i) {
        if (g_live_handle_generations[i] == generation) {
            is_live = 1;
            break;
        }
    }
    hala_unlock_i32(&g_live_handle_lock);
    return is_live;
}

static hala_handle_t hala_make_handle(
    hala_handle_type_t type,
    hala_ownership_t ownership,
    void* ptr,
    volatile int32_t* ref_count)
{
    hala_handle_t h;
    hala_ensure_abi_initialized();
    if (!ptr) return HALA_HANDLE_NULL;
    h.magic      = HALA_HANDLE_MAGIC;
    h.type_tag   = (uint16_t)type;
    h.ownership  = (uint8_t)ownership;
    h.flags      = 0;
    h.generation = next_generation();
    h.reserved   = 0;
    h.ptr        = ptr;
    h.ref_count  = ref_count;
    if (!hala_register_live_generation(h.generation)) {
        return HALA_HANDLE_NULL;
    }
    return h;
}

static void hala_ensure_abi_initialized(void) {
    int32_t state = HALA_ATOMIC_LOAD(&g_abi_init_state);
    if (state == 2) return;

    if (state == 0 && hala_atomic_compare_exchange_i32(&g_abi_init_state, 0, 1)) {
        memset(g_destructors, 0, sizeof(g_destructors));
        g_handle_generation = 0;
        g_live_handle_generations = NULL;
        g_live_handle_capacity = 0u;
        hala_atomic_store_i32(&g_live_handle_lock, 0);
        hala_ensure_live_generation_capacity_locked(HALA_INITIAL_LIVE_HANDLE_CAPACITY);

        /* Register built-in destructors eagerly so handle release stays correct
         * even when callers enter through direct FFI paths without hala_init(). */
        g_destructors[(uint16_t)HALA_HANDLE_ARRAY] = array_destructor;
        g_destructors[(uint16_t)HALA_HANDLE_SPARSE_MAT] = sparse_destructor;
        g_destructors[(uint16_t)HALA_HANDLE_PLUGIN] = plugin_destructor;
        g_destructors[(uint16_t)HALA_HANDLE_DEVICE] = device_buffer_destructor;

        hala_atomic_store_i32(&g_abi_init_state, 2);
        return;
    }

    while (HALA_ATOMIC_LOAD(&g_abi_init_state) != 2) {
        hala_spin_pause();
    }
}

/* ================================================================
 *  1. ABI Version Signature
 * ================================================================ */

static const hala_abi_info_t g_abi_info = {
    .magic        = HALA_HANDLE_MAGIC,
    .abi_version  = HALA_ABI_VERSION_PACKED,
    .struct_size  = sizeof(hala_abi_info_t),
    .build_id     = __DATE__ " " __TIME__,
    .compiler     = HALA_COMPILER,
    .pointer_size = sizeof(void*),
    .alignment    = HALA_ALIGNMENT,
};

HALA_EXPORT const hala_abi_info_t* hala_abi_info(void) {
    return &g_abi_info;
}

HALA_EXPORT hala_status_t hala_abi_check_compat(
    const hala_abi_info_t* external)
{
    if (!external) return HALA_ERR_NULL_PTR;
    if (external->magic != HALA_HANDLE_MAGIC) return HALA_ERR_ABI;

    /* Extract major versions */
    uint32_t ext_major = (external->abi_version >> 24) & 0xFF;
    uint32_t our_major = (HALA_ABI_VERSION_PACKED >> 24) & 0xFF;

    /* Major version must match exactly */
    if (ext_major != our_major) return HALA_ERR_ABI;

    /* Pointer size must match */
    if (external->pointer_size != sizeof(void*)) return HALA_ERR_ABI;

    /* Alignment must match */
    if (external->alignment != HALA_ALIGNMENT) return HALA_ERR_ABI;

    return HALA_OK;
}

/* ================================================================
 *  2. Handle Model
 * ================================================================ */

static uint32_t next_generation(void) {
    return (uint32_t)HALA_ATOMIC_INC(&g_handle_generation);
}

HALA_EXPORT hala_handle_t hala_handle_create(
    hala_handle_type_t type,
    void*              ptr)
{
    return hala_make_handle(type, HALA_OWN_OWNED, ptr, NULL);
}

HALA_EXPORT hala_handle_t hala_handle_borrow(
    hala_handle_type_t type,
    void*              ptr)
{
    return hala_make_handle(type, HALA_OWN_BORROWED, ptr, NULL);
}

HALA_EXPORT hala_handle_t hala_handle_share(
    hala_handle_type_t type,
    void*              ptr,
    volatile int32_t*  ref_count)
{
    hala_handle_t h = hala_make_handle(type, HALA_OWN_SHARED, ptr, ref_count);

    /* Increment ref count on creation */
    if (ref_count) {
        HALA_ATOMIC_INC(ref_count);
    }
    return h;
}

HALA_EXPORT hala_status_t hala_handle_validate(
    const hala_handle_t* handle,
    hala_handle_type_t   expected_type)
{
    hala_ensure_abi_initialized();
    if (!handle) return HALA_ERR_NULL_PTR;
    if (handle->magic != HALA_HANDLE_MAGIC) return HALA_ERR_INVALID_ARG;
    if (handle->type_tag != (uint16_t)expected_type) return HALA_ERR_INVALID_ARG;
    if (handle->ptr == NULL) return HALA_ERR_INVALID_ARG;
    if (!hala_handle_generation_is_live(handle->generation)) return HALA_ERR_INVALID_ARG;
    return HALA_OK;
}

HALA_EXPORT void* hala_handle_deref(
    const hala_handle_t* handle,
    hala_handle_type_t   expected_type)
{
    if (hala_handle_validate(handle, expected_type) != HALA_OK)
        return NULL;
    return handle->ptr;
}

HALA_EXPORT bool hala_handle_is_null(const hala_handle_t* handle) {
    if (!handle) return true;
    if (handle->magic != HALA_HANDLE_MAGIC) return true;
    if (handle->ptr == NULL) return true;
    if (!hala_handle_generation_is_live(handle->generation)) return true;
    return false;
}

HALA_EXPORT const char* hala_handle_type_name(hala_handle_type_t type) {
    switch (type) {
        case HALA_HANDLE_INVALID:       return "invalid";
        case HALA_HANDLE_CONTEXT:       return "context";
        case HALA_HANDLE_ERROR:         return "error";
        case HALA_HANDLE_CANCEL:        return "cancel_token";
        case HALA_HANDLE_WARNINGS:      return "warning_set";
        case HALA_HANDLE_POOL:          return "pool";
        case HALA_HANDLE_ARRAY:         return "array";
        case HALA_HANDLE_SPARSE_MAT:    return "sparse_matrix";
        case HALA_HANDLE_GRAPH:         return "graph";
        case HALA_HANDLE_MESH:          return "mesh";
        case HALA_HANDLE_LINALG_RESULT: return "linalg_result";
        case HALA_HANDLE_ODE_SYSTEM:    return "ode_system";
        case HALA_HANDLE_OPTIM_PROBLEM: return "optim_problem";
        case HALA_HANDLE_FFT_PLAN:      return "fft_plan";
        case HALA_HANDLE_FILE_READER:   return "file_reader";
        case HALA_HANDLE_FILE_WRITER:   return "file_writer";
        case HALA_HANDLE_CODEC:         return "codec";
        case HALA_HANDLE_DEVICE:        return "device";
        case HALA_HANDLE_STREAM:        return "stream";
        case HALA_HANDLE_KERNEL:        return "kernel";
        case HALA_HANDLE_PLUGIN:        return "plugin";
        case HALA_HANDLE_USER:          return "user";
        default:                        return "unknown";
    }
}

/* ================================================================
 *  3. Destructor Registry & Release
 * ================================================================ */

HALA_EXPORT int hala_handle_register_destructor(
    hala_handle_type_t  type,
    hala_destructor_fn  destructor)
{
    uint16_t idx = (uint16_t)type;
    hala_ensure_abi_initialized();
    if (idx >= HALA_DESTRUCTOR_TABLE_SIZE) return -1;
    if (!destructor) return -1;

    /* Write-once: reject if already registered */
    if (g_destructors[idx] != NULL) return -1;

    g_destructors[idx] = destructor;
    return 0;
}

HALA_EXPORT void hala_handle_release(hala_handle_t* handle) {
    hala_ensure_abi_initialized();
    if (!handle) return;
    if (handle->magic != HALA_HANDLE_MAGIC) return;
    if (handle->ptr == NULL) goto invalidate;
    if (!hala_handle_generation_is_live(handle->generation)) goto invalidate;

    hala_unregister_live_generation(handle->generation);

    hala_ownership_t own = (hala_ownership_t)handle->ownership;

    switch (own) {
    case HALA_OWN_BORROWED:
        /* Borrowed: just invalidate, don't destroy */
        break;

    case HALA_OWN_SHARED:
        /* Shared: decrement ref count */
        if (handle->ref_count) {
            int32_t rc = HALA_ATOMIC_DEC(handle->ref_count);
            if (rc > 0) {
                /* Others still hold references; just invalidate our handle */
                goto invalidate;
            }
        }
        /* Fall through to destroy if ref_count reached 0 */
        /* FALLTHROUGH */

    case HALA_OWN_OWNED: {
        /* Look up destructor */
        uint16_t idx = handle->type_tag;
        if (idx < HALA_DESTRUCTOR_TABLE_SIZE && g_destructors[idx]) {
            g_destructors[idx](handle->ptr);
        } else {
            /* No registered destructor: fall back to hala_free */
            hala_free(handle->ptr);
        }
        break;
    }
    }

invalidate:
    /* Zero out the handle to prevent reuse */
    memset(handle, 0, sizeof(*handle));
}

/* ================================================================
 *  4. FFI Conversion Table
 * ================================================================ */

static const hala_ffi_type_desc_t g_ffi_types[] = {
    { HALA_FFI_VOID,       0,  0, "void",       "void",       "()",          "None"          },
    { HALA_FFI_BOOL,       1,  1, "bool",       "_Bool",      "bool",        "c_bool"        },
    { HALA_FFI_INT8,       1,  1, "int8",       "int8_t",     "i8",          "c_int8"        },
    { HALA_FFI_INT16,      2,  2, "int16",      "int16_t",    "i16",         "c_int16"       },
    { HALA_FFI_INT32,      4,  4, "int32",      "int32_t",    "i32",         "c_int32"       },
    { HALA_FFI_INT64,      8,  8, "int64",      "int64_t",    "i64",         "c_int64"       },
    { HALA_FFI_UINT8,      1,  1, "uint8",      "uint8_t",    "u8",          "c_uint8"       },
    { HALA_FFI_UINT16,     2,  2, "uint16",     "uint16_t",   "u16",         "c_uint16"      },
    { HALA_FFI_UINT32,     4,  4, "uint32",     "uint32_t",   "u32",         "c_uint32"      },
    { HALA_FFI_UINT64,     8,  8, "uint64",     "uint64_t",   "u64",         "c_uint64"      },
    { HALA_FFI_FLOAT32,    4,  4, "float32",    "float",      "f32",         "c_float"       },
    { HALA_FFI_FLOAT64,    8,  8, "float64",    "double",     "f64",         "c_double"      },
    { HALA_FFI_COMPLEX64,  8,  4, "complex64",  "float[2]",   "(f32,f32)",   "c_float*2"     },
    { HALA_FFI_COMPLEX128, 16, 8, "complex128", "double[2]",  "(f64,f64)",   "c_double*2"    },
    { HALA_FFI_STRING,     0,  0, "string",     "const char*","*const c_char","c_char_p"     },
    { HALA_FFI_BYTES,      0,  0, "bytes",      "void*+size", "&[u8]",       "c_void_p+size" },
    { HALA_FFI_HANDLE,    32, 8,  "handle",     "hala_handle_t","HalaHandle","HalaHandle"    },
    { HALA_FFI_STATUS,     4,  4, "status",     "hala_status_t","i32",       "c_int32"       },
    { HALA_FFI_PTR,        0,  0, "ptr",        "void*",      "*mut c_void", "c_void_p"      },
};

#define HALA_FFI_TYPE_COUNT \
    (sizeof(g_ffi_types) / sizeof(g_ffi_types[0]))

HALA_EXPORT const hala_ffi_type_desc_t* hala_ffi_type_info(
    hala_ffi_type_t type)
{
    if ((int)type < 0 || (size_t)type >= HALA_FFI_TYPE_COUNT)
        return NULL;
    return &g_ffi_types[(int)type];
}

HALA_EXPORT int hala_ffi_type_count(void) {
    return (int)HALA_FFI_TYPE_COUNT;
}

/* ================================================================
 *  5. Plugin Loader
 * ================================================================ */

/** Internal plugin state. */
typedef struct {
    hala_plugin_desc_t* desc;
    void*               dll_handle;  /**< HMODULE on Windows, void* on POSIX */
    char                path[512];
} hala_plugin_state_t;

static void plugin_destructor(void* ptr) {
    hala_plugin_state_t* ps = (hala_plugin_state_t*)ptr;
    if (!ps) return;

    if (ps->desc && ps->desc->shutdown) {
        ps->desc->shutdown();
    }

    if (ps->dll_handle) {
#ifdef HALA_WINDOWS
        FreeLibrary((HMODULE)ps->dll_handle);
#else
        dlclose(ps->dll_handle);
#endif
    }

    hala_free(ps);
}

static void array_destructor(void* ptr) {
    hala_array_decref((hala_array_t*)ptr);
}

static void sparse_destructor(void* ptr) {
    hala_sparse_t* s = (hala_sparse_t*)ptr;
    if (!s) return;
    if (s->data) hala_array_decref(s->data);
    if (s->indices) hala_array_decref(s->indices);
    if (s->indptr) hala_array_decref(s->indptr);
    hala_free(s);
}

static void device_buffer_destructor(void* ptr) {
    hala_device_buffer_destroy((hala_device_buffer_t*)ptr);
}

HALA_EXPORT hala_handle_t hala_plugin_load(const char* path) {
    hala_handle_t null_h;
    memset(&null_h, 0, sizeof(null_h));

    if (!path) return null_h;

    /* Load DLL */
    void* dll = NULL;
#ifdef HALA_WINDOWS
    dll = (void*)LoadLibraryA(path);
#else
    dll = dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
    if (!dll) {
        HALA_LOG_ERROR("Failed to load plugin: %s", path);
        return null_h;
    }

    /* Find entry point */
    hala_plugin_entry_fn entry = NULL;
#ifdef HALA_WINDOWS
    entry = (hala_plugin_entry_fn)GetProcAddress(
        (HMODULE)dll, HALA_PLUGIN_ENTRY_NAME);
#else
    entry = (hala_plugin_entry_fn)dlsym(dll, HALA_PLUGIN_ENTRY_NAME);
#endif
    if (!entry) {
        HALA_LOG_ERROR("Plugin missing entry point: %s", HALA_PLUGIN_ENTRY_NAME);
#ifdef HALA_WINDOWS
        FreeLibrary((HMODULE)dll);
#else
        dlclose(dll);
#endif
        return null_h;
    }

    /* Get plugin descriptor */
    hala_plugin_desc_t* desc = entry();
    if (!desc || !desc->abi_info) {
        HALA_LOG_ERROR("Plugin returned invalid descriptor: %s", path);
#ifdef HALA_WINDOWS
        FreeLibrary((HMODULE)dll);
#else
        dlclose(dll);
#endif
        return null_h;
    }

    /* ABI compatibility check */
    if (hala_abi_check_compat(desc->abi_info) != HALA_OK) {
        HALA_LOG_ERROR("Plugin ABI incompatible: %s (plugin=%08X, host=%08X)",
                       path, desc->abi_info->abi_version, HALA_ABI_VERSION_PACKED);
#ifdef HALA_WINDOWS
        FreeLibrary((HMODULE)dll);
#else
        dlclose(dll);
#endif
        return null_h;
    }

    /* Initialize plugin */
    if (desc->init) {
        int rc = desc->init();
        if (rc != 0) {
            HALA_LOG_ERROR("Plugin init failed (rc=%d): %s", rc, path);
#ifdef HALA_WINDOWS
            FreeLibrary((HMODULE)dll);
#else
            dlclose(dll);
#endif
            return null_h;
        }
    }

    /* Create plugin state */
    hala_plugin_state_t* ps = (hala_plugin_state_t*)hala_calloc(
        1, sizeof(hala_plugin_state_t));
    if (!ps) {
        if (desc->shutdown) desc->shutdown();
#ifdef HALA_WINDOWS
        FreeLibrary((HMODULE)dll);
#else
        dlclose(dll);
#endif
        return null_h;
    }

    ps->desc = desc;
    ps->dll_handle = dll;
    strncpy(ps->path, path, sizeof(ps->path) - 1);

    HALA_LOG_INFO("Plugin loaded: %s (%s v%s)",
                  path,
                  desc->plugin_name ? desc->plugin_name : "?",
                  desc->plugin_version ? desc->plugin_version : "?");

    return hala_handle_create(HALA_HANDLE_PLUGIN, ps);
}

HALA_EXPORT void hala_plugin_unload(hala_handle_t* plugin_handle) {
    if (!plugin_handle) return;
    if (hala_handle_validate(plugin_handle, HALA_HANDLE_PLUGIN) != HALA_OK)
        return;
    hala_handle_release(plugin_handle);
}

/* ================================================================
 *  6. ABI Subsystem Lifecycle
 * ================================================================ */

HALA_EXPORT void hala_abi_init(void) {
    hala_ensure_abi_initialized();
}

HALA_EXPORT void hala_abi_shutdown(void) {
    /* The ABI registry is process-lifetime. Handles may outlive a runtime
     * session, so clearing destructor tables or live generations here would
     * strand those handles and turn later release calls into leaks. */
}
