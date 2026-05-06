/**
 * hala_abi.h - Cross-Language ABI & Object Lifecycle
 *
 * Document: HaLa-PLAN-02, Topic 02
 * Frozen assets: handle model, ownership rules, version signature,
 *                release responsibility, FFI conversion table.
 *
 * All objects crossing language boundaries (C <-> Rust, C <-> Python,
 * C <-> plugins) MUST go through this handle layer.  No direction may
 * rely on implicit shared memory, undeclared ownership or compiler-
 * private ABI details.
 *
 * Upstream: runtime, allocator
 * Downstream: Python bridge, plugin loader, application calls,
 *             long-term version compatibility
 */
#ifndef HALA_ABI_H
#define HALA_ABI_H

#include "hala_platform.h"
#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. ABI Version Signature
 *
 *  Every shared library / DLL / plugin must embed this signature.
 *  The loader checks it before accepting any handle exchange.
 * ════════════════════════════════════════════════════════════════════ */

/** ABI version components. */
#define HALA_ABI_VERSION_MAJOR  0
#define HALA_ABI_VERSION_MINOR  3
#define HALA_ABI_VERSION_PATCH  0

/**
 * Packed ABI version: major(8) | minor(8) | patch(16).
 * Major bump = breaking change.  Minor bump = additive only.
 */
#define HALA_ABI_VERSION_PACKED \
    (((uint32_t)HALA_ABI_VERSION_MAJOR << 24) | \
     ((uint32_t)HALA_ABI_VERSION_MINOR << 16) | \
     ((uint32_t)HALA_ABI_VERSION_PATCH))

/** Magic bytes for handle validation: "HaLa" in ASCII. */
#define HALA_HANDLE_MAGIC  0x48614C61u

/**
 * ABI info structure embedded in every shared module.
 * Plugins export a function returning a pointer to this.
 */
typedef struct {
    uint32_t    magic;          /**< Must be HALA_HANDLE_MAGIC          */
    uint32_t    abi_version;    /**< HALA_ABI_VERSION_PACKED            */
    uint32_t    struct_size;    /**< sizeof(hala_abi_info_t) for compat */
    const char* build_id;       /**< Compile-time build identifier      */
    const char* compiler;       /**< HALA_COMPILER from platform.h      */
    uint32_t    pointer_size;   /**< sizeof(void*) at build time        */
    uint32_t    alignment;      /**< HALA_ALIGNMENT at build time       */
} hala_abi_info_t;

/** Get the ABI info for the current HaLa build. Thread-safe. */
HALA_EXPORT const hala_abi_info_t* hala_abi_info(void);

/**
 * Check if an external ABI info is compatible with this build.
 * Returns HALA_OK if compatible, HALA_ERR_ABI otherwise.
 */
HALA_EXPORT hala_status_t hala_abi_check_compat(
    const hala_abi_info_t* external);

/* ════════════════════════════════════════════════════════════════════
 *  2. Opaque Handle Model
 *
 *  All objects exposed across FFI boundaries are wrapped in a
 *  hala_handle_t.  The handle carries type tag, ownership info,
 *  version and a pointer to the real object.
 *
 *  This prevents:
 *  - Use-after-free across language boundaries
 *  - Type confusion (wrong handle passed to wrong function)
 *  - Dangling pointers from stale plugin references
 * ════════════════════════════════════════════════════════════════════ */

/** Handle type tags for type-safe dispatch. */
typedef enum {
    HALA_HANDLE_INVALID     = 0x0000,

    /* Core types */
    HALA_HANDLE_CONTEXT     = 0x0001,
    HALA_HANDLE_ERROR       = 0x0002,
    HALA_HANDLE_CANCEL      = 0x0003,
    HALA_HANDLE_WARNINGS    = 0x0004,
    HALA_HANDLE_POOL        = 0x0005,

    /* Container types */
    HALA_HANDLE_ARRAY       = 0x0100,
    HALA_HANDLE_SPARSE_MAT  = 0x0101,
    HALA_HANDLE_GRAPH       = 0x0102,
    HALA_HANDLE_MESH        = 0x0103,

    /* Solver types */
    HALA_HANDLE_LINALG_RESULT = 0x0200,
    HALA_HANDLE_ODE_SYSTEM    = 0x0201,
    HALA_HANDLE_OPTIM_PROBLEM = 0x0202,
    HALA_HANDLE_FFT_PLAN      = 0x0203,

    /* I/O types */
    HALA_HANDLE_FILE_READER = 0x0300,
    HALA_HANDLE_FILE_WRITER = 0x0301,
    HALA_HANDLE_CODEC       = 0x0302,

    /* Device types */
    HALA_HANDLE_DEVICE      = 0x0400,
    HALA_HANDLE_STREAM      = 0x0401,
    HALA_HANDLE_KERNEL      = 0x0402,

    /* Plugin / extension */
    HALA_HANDLE_PLUGIN      = 0x0500,
    HALA_HANDLE_USER        = 0x0F00,
} hala_handle_type_t;

/** Ownership semantics for handles. */
typedef enum {
    HALA_OWN_OWNED    = 0,  /**< Caller owns; must call release       */
    HALA_OWN_BORROWED = 1,  /**< Caller borrows; must NOT release     */
    HALA_OWN_SHARED   = 2,  /**< Ref-counted; release decrements      */
} hala_ownership_t;

/**
 * Opaque handle.
 *
 * Fixed 32-byte layout for ABI stability.
 * The `ptr` field points to the actual object.
 * `magic` and `type_tag` enable runtime type checking.
 * `generation` is a live-handle token.  Independently created handles get
 * a fresh token; copied handles keep the same token and therefore become
 * stale together once any copy is released.
 */
typedef struct {
    uint32_t          magic;       /**< HALA_HANDLE_MAGIC                */
    uint16_t          type_tag;    /**< hala_handle_type_t               */
    uint8_t           ownership;   /**< hala_ownership_t                 */
    uint8_t           flags;       /**< Reserved for future use          */
    uint32_t          generation;  /**< Monotonic; detects stale handles */
    uint32_t          reserved;    /**< Padding for alignment            */
    void*             ptr;         /**< Pointer to actual object         */
    volatile int32_t* ref_count;   /**< NULL if not ref-counted          */
} hala_handle_t;

/* Compile-time size check */
typedef char hala_handle_size_check_[sizeof(hala_handle_t) <= 32 ? 1 : -1];

/** Sentinel for invalid / null handles. */
#ifdef __cplusplus
#define HALA_HANDLE_NULL hala_handle_t{0, 0, 0, 0, 0, 0, NULL, NULL}
#else
#define HALA_HANDLE_NULL ((hala_handle_t){0, 0, 0, 0, 0, 0, NULL, NULL})
#endif

/**
 * Create an owned handle wrapping `ptr`.
 * The caller is responsible for eventually calling hala_handle_release().
 */
HALA_EXPORT hala_handle_t hala_handle_create(
    hala_handle_type_t type,
    void*              ptr);

/**
 * Create a borrowed handle.
 * The caller must NOT call hala_handle_release() on this.
 * The underlying object must outlive the handle.
 */
HALA_EXPORT hala_handle_t hala_handle_borrow(
    hala_handle_type_t type,
    void*              ptr);

/**
 * Create a shared (ref-counted) handle.
 * `ref_count` must point to a valid atomic int32_t owned by the object.
 * Each hala_handle_release() decrements the ref count.
 */
HALA_EXPORT hala_handle_t hala_handle_share(
    hala_handle_type_t type,
    void*              ptr,
    volatile int32_t*  ref_count);

/**
 * Validate a handle: checks magic, type tag, and that the generation token
 * is still live.
 * Returns HALA_OK if valid, HALA_ERR_INVALID_ARG otherwise.
 */
HALA_EXPORT hala_status_t hala_handle_validate(
    const hala_handle_t* handle,
    hala_handle_type_t   expected_type);

/**
 * Extract the raw pointer from a handle after validation.
 * Returns NULL if the handle is invalid or type mismatches.
 */
HALA_EXPORT void* hala_handle_deref(
    const hala_handle_t* handle,
    hala_handle_type_t   expected_type);

/**
 * Check if a handle is null / invalid.
 */
HALA_EXPORT bool hala_handle_is_null(const hala_handle_t* handle);

/**
 * Get the type tag name as a string. Thread-safe.
 */
HALA_EXPORT const char* hala_handle_type_name(hala_handle_type_t type);

/* ════════════════════════════════════════════════════════════════════
 *  3. Release & Destructor Registry
 *
 *  Each handle type has a registered destructor.  When a handle is
 *  released, the registry looks up the destructor by type tag and
 *  calls it.  This ensures correct cleanup across DLL boundaries.
 * ════════════════════════════════════════════════════════════════════ */

/** Destructor function signature. */
typedef void (*hala_destructor_fn)(void* ptr);

/**
 * Register a destructor for a handle type.
 * Must be called during module initialization.
 * Returns 0 on success, -1 if the type already has a destructor.
 */
HALA_EXPORT int hala_handle_register_destructor(
    hala_handle_type_t  type,
    hala_destructor_fn  destructor);

/**
 * Release a handle.
 *
 * Behavior depends on ownership:
 * - OWNED:    calls registered destructor, invalidates handle
 * - BORROWED: no-op (just invalidates the handle struct)
 * - SHARED:   decrements ref_count; destructs only when count reaches 0
 *
 * Releasing a handle invalidates its generation token before any destruction
 * work runs, so copied stale handles fail future validate/deref checks.
 * Independently created handles to the same object keep their own token and
 * remain valid until they are released.
 */
HALA_EXPORT void hala_handle_release(hala_handle_t* handle);

/* ════════════════════════════════════════════════════════════════════
 *  4. FFI Conversion Table
 *
 *  Standardized conversions between C types and FFI representations.
 *  Used by Python bindings, Rust FFI, and plugin interfaces.
 * ════════════════════════════════════════════════════════════════════ */

/** FFI type identifiers for the conversion table. */
typedef enum {
    HALA_FFI_VOID       = 0,
    HALA_FFI_BOOL       = 1,
    HALA_FFI_INT8       = 2,
    HALA_FFI_INT16      = 3,
    HALA_FFI_INT32      = 4,
    HALA_FFI_INT64      = 5,
    HALA_FFI_UINT8      = 6,
    HALA_FFI_UINT16     = 7,
    HALA_FFI_UINT32     = 8,
    HALA_FFI_UINT64     = 9,
    HALA_FFI_FLOAT32    = 10,
    HALA_FFI_FLOAT64    = 11,
    HALA_FFI_COMPLEX64  = 12,  /**< float real + float imag  */
    HALA_FFI_COMPLEX128 = 13,  /**< double real + double imag */
    HALA_FFI_STRING     = 14,  /**< NUL-terminated UTF-8     */
    HALA_FFI_BYTES      = 15,  /**< Raw byte buffer + length */
    HALA_FFI_HANDLE     = 16,  /**< hala_handle_t            */
    HALA_FFI_STATUS     = 17,  /**< hala_status_t            */
    HALA_FFI_PTR        = 18,  /**< Raw void*                */
} hala_ffi_type_t;

/** FFI type descriptor. */
typedef struct {
    hala_ffi_type_t type;
    uint32_t        size;       /**< sizeof() for this type   */
    uint32_t        alignment;  /**< alignof() for this type  */
    const char*     name;       /**< Human-readable name      */
    const char*     c_type;     /**< C type string            */
    const char*     rust_type;  /**< Rust type string         */
    const char*     python_type;/**< Python ctypes string     */
} hala_ffi_type_desc_t;

/** Get the FFI type descriptor for a given type. Thread-safe. */
HALA_EXPORT const hala_ffi_type_desc_t* hala_ffi_type_info(
    hala_ffi_type_t type);

/** Get the total number of registered FFI types. */
HALA_EXPORT int hala_ffi_type_count(void);

/* ════════════════════════════════════════════════════════════════════
 *  5. Plugin Interface
 *
 *  Plugins are DLLs / shared objects that export a standard entry
 *  point.  The loader validates ABI compatibility before accepting.
 * ════════════════════════════════════════════════════════════════════ */

/** Plugin entry point signature. */
typedef struct {
    const hala_abi_info_t* abi_info;
    const char*            plugin_name;
    const char*            plugin_version;
    int (*init)(void);          /**< Called after load; return 0 = OK */
    void (*shutdown)(void);     /**< Called before unload             */
} hala_plugin_desc_t;

/**
 * Expected export name in plugin DLLs.
 * Plugin must define: HALA_EXPORT hala_plugin_desc_t* hala_plugin_entry(void);
 */
#define HALA_PLUGIN_ENTRY_NAME "hala_plugin_entry"

/** Plugin entry function type. */
typedef hala_plugin_desc_t* (*hala_plugin_entry_fn)(void);

/**
 * Load a plugin from a DLL/SO path.
 * Validates ABI compatibility, calls init().
 * Returns a handle to the loaded plugin.
 */
HALA_EXPORT hala_handle_t hala_plugin_load(const char* path);

/**
 * Unload a plugin.  Calls shutdown(), then unloads the DLL.
 */
HALA_EXPORT void hala_plugin_unload(hala_handle_t* plugin_handle);

/* ════════════════════════════════════════════════════════════════════
 *  6. ABI Subsystem Lifecycle
 * ════════════════════════════════════════════════════════════════════ */

/** Initialize the ABI subsystem. Called by hala_runtime_init(). */
HALA_EXPORT void hala_abi_init(void);

/** Shutdown the ABI subsystem. Called by hala_runtime_shutdown(). */
HALA_EXPORT void hala_abi_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ABI_H */
