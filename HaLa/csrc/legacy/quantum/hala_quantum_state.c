#define HALA_BUILDING
#include "hala_quantum_state.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#define HALA_QUANTUM_ARRAY_COUNT(values) (sizeof(values) / sizeof((values)[0]))
#define HALA_QUANTUM_UNIQUE_DIAGNOSTIC_TAG_MAX 32u
#define HALA_QUANTUM_VERSION_LITERAL(major, minor, patch, revision) \
    { (uint16_t)(major), (uint16_t)(minor), (uint16_t)(patch), 0u, (uint32_t)(revision) }

typedef struct {
    const char* asset_name;
    const char* file_name;
} hala_quantum_archive_asset_info_t;

static void hala_quantum_copy_string(char* dst, size_t dst_size, const char* src) {
    size_t i;
    if (!dst || dst_size == 0) {
        return;
    }
    dst[0] = '\0';
    if (!src) {
        return;
    }
    for (i = 0; i + 1 < dst_size && src[i] != '\0'; ++i) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

static int hala_quantum_string_empty(const char* text) {
    return !text || text[0] == '\0';
}

static int hala_quantum_strings_equal(const char* left, const char* right) {
    if (left == right) {
        return 1;
    }
    if (!left || !right) {
        return 0;
    }
    return strcmp(left, right) == 0;
}

static int hala_quantum_is_complex_scalar(hala_scalar_type_t scalar_type) {
    return scalar_type == HALA_SCALAR_C64 || scalar_type == HALA_SCALAR_C128;
}

static size_t hala_quantum_scalar_size(hala_scalar_type_t scalar_type) {
    switch (scalar_type) {
        case HALA_SCALAR_C64:
            return sizeof(hala_complex64_t);
        case HALA_SCALAR_C128:
            return sizeof(hala_complex128_t);
        case HALA_SCALAR_F64:
            return sizeof(double);
        case HALA_SCALAR_U8:
        case HALA_SCALAR_BOOL:
            return sizeof(uint8_t);
        default:
            return 0;
    }
}

static hala_quantum_encoding_kind_t hala_quantum_default_encoding(hala_quantum_storage_kind_t kind) {
    switch (kind) {
        case HALA_QUANTUM_STORAGE_DENSITY_MATRIX:
            return HALA_QUANTUM_ENCODING_DENSITY_ROW_MAJOR;
        case HALA_QUANTUM_STORAGE_STABILIZER:
            return HALA_QUANTUM_ENCODING_STABILIZER_BINARY;
        case HALA_QUANTUM_STORAGE_SPARSE_STATE:
            return HALA_QUANTUM_ENCODING_SPARSE_COO;
        case HALA_QUANTUM_STORAGE_STATE_VECTOR:
        default:
            return HALA_QUANTUM_ENCODING_AMPLITUDE;
    }
}

static hala_scalar_type_t hala_quantum_default_scalar(hala_quantum_storage_kind_t kind) {
    return kind == HALA_QUANTUM_STORAGE_STABILIZER ? HALA_SCALAR_U8 : HALA_SCALAR_C128;
}

static const hala_quantum_state_storage_contract_t g_hala_quantum_state_storage_contracts[] = {
    {
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        HALA_QUANTUM_ENCODING_AMPLITUDE,
        HALA_SCALAR_C128,
        HALA_QUANTUM_VALIDATE_SHAPE | HALA_QUANTUM_VALIDATE_NORMALIZATION |
            HALA_QUANTUM_VALIDATE_ACCEPTANCE,
        HALA_QUANTUM_STATE_FLAG_SNAPSHOT_READY | HALA_QUANTUM_STATE_FLAG_MEASUREMENT_READY,
        1,
        0,
        1,
        1,
        0,
        1,
        0,
        "state_vector",
        "quantum.state_vector.foundation",
        "circuit_modeling_validation,teaching_visualization,measurement_sampling",
        "runtime.error_model,memory.object_pool,array_tensor_sparse_container"
    },
    {
        HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
        HALA_QUANTUM_ENCODING_DENSITY_ROW_MAJOR,
        HALA_SCALAR_C128,
        HALA_QUANTUM_VALIDATE_SHAPE | HALA_QUANTUM_VALIDATE_TRACE |
            HALA_QUANTUM_VALIDATE_ACCEPTANCE,
        HALA_QUANTUM_STATE_FLAG_NOISE_AWARE | HALA_QUANTUM_STATE_FLAG_MEASUREMENT_READY,
        2,
        0,
        1,
        1,
        0,
        1,
        1,
        "density_matrix",
        "quantum.density_matrix.foundation",
        "gate_noise_simulation,measurement_sampling,circuit_modeling_validation",
        "runtime.error_model,memory.object_pool,array_tensor_sparse_container"
    },
    {
        HALA_QUANTUM_STORAGE_STABILIZER,
        HALA_QUANTUM_ENCODING_STABILIZER_BINARY,
        HALA_SCALAR_U8,
        HALA_QUANTUM_VALIDATE_SHAPE | HALA_QUANTUM_VALIDATE_NORMALIZATION |
            HALA_QUANTUM_VALIDATE_ACCEPTANCE,
        HALA_QUANTUM_STATE_FLAG_SNAPSHOT_READY,
        0,
        2,
        0,
        0,
        0,
        0,
        0,
        "stabilizer",
        "quantum.stabilizer.foundation",
        "circuit_modeling_validation,gate_noise_simulation",
        "runtime.error_model,memory.object_pool,array_tensor_sparse_container"
    },
    {
        HALA_QUANTUM_STORAGE_SPARSE_STATE,
        HALA_QUANTUM_ENCODING_SPARSE_COO,
        HALA_SCALAR_C128,
        HALA_QUANTUM_VALIDATE_SHAPE | HALA_QUANTUM_VALIDATE_NORMALIZATION |
            HALA_QUANTUM_VALIDATE_INDEX_RANGE | HALA_QUANTUM_VALIDATE_ACCEPTANCE,
        HALA_QUANTUM_STATE_FLAG_VARIATIONAL_READY | HALA_QUANTUM_STATE_FLAG_SNAPSHOT_READY,
        0,
        1,
        1,
        0,
        1,
        0,
        0,
        "sparse_state",
        "quantum.sparse_state.foundation",
        "variational_algorithm_experiment,gate_noise_simulation",
        "runtime.error_model,memory.object_pool,array_tensor_sparse_container"
    }
};

static size_t hala_quantum_saturating_mul_size(size_t lhs, size_t rhs) {
    if (lhs == 0u || rhs == 0u) {
        return 0u;
    }
    if (lhs > ((size_t)-1) / rhs) {
        return (size_t)-1;
    }
    return lhs * rhs;
}

HALA_EXPORT hala_obj_pool_config_t hala_quantum_allocator_object_pool_config(void) {
    hala_obj_pool_config_t config;
    size_t object_size = sizeof(hala_quantum_state_t);

    if (sizeof(hala_quantum_snapshot_t) > object_size) {
        object_size = sizeof(hala_quantum_snapshot_t);
    }
    if (sizeof(hala_quantum_measurement_archive_t) > object_size) {
        object_size = sizeof(hala_quantum_measurement_archive_t);
    }
    if (sizeof(hala_quantum_noise_template_t) > object_size) {
        object_size = sizeof(hala_quantum_noise_template_t);
    }
    if (sizeof(hala_quantum_variational_record_t) > object_size) {
        object_size = sizeof(hala_quantum_variational_record_t);
    }
    if (sizeof(hala_quantum_circuit_package_t) > object_size) {
        object_size = sizeof(hala_quantum_circuit_package_t);
    }

    memset(&config, 0, sizeof(config));
    config.object_size = object_size;
    config.alignment = HALA_ALIGNMENT;
    config.slab_capacity = 32u;
    config.max_slabs = 0u;
    config.zero_on_alloc = true;
    config.name = "quantum.formal_object_pool";
    return config;
}

HALA_EXPORT size_t hala_quantum_allocator_recommended_arena_block_size(
    hala_quantum_storage_kind_t storage_kind,
    int32_t qubit_count,
    int64_t basis_size) {
    size_t logical_basis = 0u;
    size_t payload_bytes = 0u;
    size_t scalar_bytes = hala_quantum_scalar_size(hala_quantum_default_scalar(storage_kind));
    size_t base_bytes = 64u * 1024u;

    if (basis_size > 0) {
        logical_basis = (size_t)basis_size;
    } else if (qubit_count > 0 && qubit_count < 30) {
        logical_basis = (size_t)1u << qubit_count;
    }

    if (logical_basis == 0u) {
        logical_basis = 1u;
    }
    if (scalar_bytes == 0u) {
        scalar_bytes = sizeof(hala_complex128_t);
    }

    switch (storage_kind) {
        case HALA_QUANTUM_STORAGE_DENSITY_MATRIX:
            payload_bytes = hala_quantum_saturating_mul_size(logical_basis, logical_basis);
            payload_bytes = hala_quantum_saturating_mul_size(payload_bytes, scalar_bytes);
            break;
        case HALA_QUANTUM_STORAGE_STABILIZER:
            payload_bytes = hala_quantum_saturating_mul_size((size_t)HALA_MAX(qubit_count, 1), sizeof(uint64_t) * 2u);
            payload_bytes += (size_t)HALA_MAX(qubit_count, 1) * sizeof(uint8_t);
            break;
        case HALA_QUANTUM_STORAGE_SPARSE_STATE:
            payload_bytes = hala_quantum_saturating_mul_size(logical_basis, scalar_bytes + sizeof(int64_t) * 2u);
            break;
        case HALA_QUANTUM_STORAGE_STATE_VECTOR:
        default:
            payload_bytes = hala_quantum_saturating_mul_size(logical_basis, scalar_bytes);
            break;
    }

    if (payload_bytes == (size_t)-1) {
        return 64u * 1024u * 1024u;
    }

    payload_bytes = hala_quantum_saturating_mul_size(payload_bytes, 2u);
    if (payload_bytes < base_bytes) {
        payload_bytes = base_bytes;
    }
    if (payload_bytes > 64u * 1024u * 1024u) {
        payload_bytes = 64u * 1024u * 1024u;
    }
    return payload_bytes;
}

HALA_EXPORT hala_status_t hala_quantum_allocator_capture_frag_stats(
    const hala_quantum_allocator_t* allocator,
    hala_frag_stats_t* out_stats) {
    const hala_obj_pool_t* pools[1];
    const hala_obj_pool_t** pool_view = NULL;
    size_t pool_count = 0u;
    size_t arena_total = 0u;
    size_t arena_used = 0u;
    double previous_fragmentation = 0.0;
    size_t contributors = 0u;

    if (out_stats == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    if (allocator != NULL && allocator->object_pool != NULL) {
        pools[0] = allocator->object_pool;
        pool_view = pools;
        pool_count = 1u;
    }

    hala_frag_stats_capture(out_stats, NULL, pool_view, pool_count, NULL, NULL);

    if (allocator != NULL && allocator->arena != NULL) {
        arena_total = allocator->arena->total_alloc;
        arena_used = allocator->arena->total_used;
        if (arena_total > 0u) {
            /* Quantum still uses the legacy arena for large payload blocks.
             * Surface it through the page-pool slot so Topic 03 diagnostics
             * can report backing-store pressure until the allocator migrates
             * fully onto hala_page_pool_t. */
            out_stats->page_pool_total_pages = 1u;
            out_stats->page_pool_active_pages = arena_used > 0u ? 1u : 0u;
            out_stats->page_pool_cached_pages = arena_used < arena_total ? 1u : 0u;
            out_stats->page_pool_total_bytes = arena_total;
        }
    }

    if (out_stats->page_pool_total_bytes > 0u) {
        contributors++;
        previous_fragmentation = 1.0 -
            ((double)arena_used / (double)out_stats->page_pool_total_bytes);
        if (previous_fragmentation < 0.0) previous_fragmentation = 0.0;
        if (previous_fragmentation > 1.0) previous_fragmentation = 1.0;
    }
    if (out_stats->obj_pool_total_objects > 0u) {
        contributors++;
        previous_fragmentation += 1.0 - out_stats->obj_pool_utilization;
    }
    if (contributors > 0u) {
        out_stats->fragmentation_ratio = previous_fragmentation / (double)contributors;
        if (out_stats->fragmentation_ratio < 0.0) out_stats->fragmentation_ratio = 0.0;
        if (out_stats->fragmentation_ratio > 1.0) out_stats->fragmentation_ratio = 1.0;
    }
    return HALA_OK;
}

static void* hala_quantum_alloc_bytes(size_t bytes, hala_pool_t* arena) {
    void* ptr;
    if (bytes == 0) {
        return NULL;
    }
    if (arena) {
        ptr = hala_arena_alloc(arena, bytes);
        if (ptr) {
            memset(ptr, 0, bytes);
        }
        return ptr;
    }
    return hala_calloc(1, bytes);
}

static void hala_quantum_free_bytes(void* ptr, hala_pool_t* arena) {
    if (ptr && !arena) {
        hala_free(ptr);
    }
}

static void* hala_quantum_alloc_object(size_t bytes, hala_obj_pool_t* pool) {
    size_t pool_bytes = pool ? hala_obj_pool_object_size(pool) : 0;
    void* ptr;
    if (pool && pool_bytes >= bytes) {
        ptr = hala_obj_pool_alloc(pool);
        if (ptr) {
            memset(ptr, 0, bytes);
        }
        return ptr;
    }
    return hala_calloc(1, bytes);
}

static void hala_quantum_free_object(void* ptr, size_t bytes, hala_obj_pool_t* pool) {
    size_t pool_bytes = pool ? hala_obj_pool_object_size(pool) : 0;
    if (!ptr) {
        return;
    }
    if (pool && pool_bytes >= bytes) {
        hala_obj_pool_free(pool, ptr);
        return;
    }
    hala_free(ptr);
}

static void hala_quantum_set_runtime_diag(hala_quantum_diagnostic_record_t* diag,
                                          const char* tag,
                                          hala_status_t status,
                                          const char* message) {
    if (!diag) {
        return;
    }
    memset(diag, 0, sizeof(*diag));
    hala_diagnostic_snapshot_capture(&diag->runtime_snapshot);
    diag->last_status = status;
    hala_quantum_copy_string(diag->diagnostic_tag, sizeof(diag->diagnostic_tag), tag);
    hala_quantum_copy_string(diag->message, sizeof(diag->message), message);
}

static void hala_quantum_circuit_package_ref_from_asset(
    const hala_quantum_circuit_package_t* package,
    hala_quantum_circuit_package_ref_t* ref) {
    if (!ref) {
        return;
    }
    hala_quantum_circuit_package_ref_clear(ref);
    if (!package) {
        return;
    }
    hala_quantum_copy_string(ref->package_id, sizeof(ref->package_id), package->metadata.asset_id);
    hala_quantum_copy_string(ref->workspace_path,
                             sizeof(ref->workspace_path),
                             package->metadata.circuit_package.workspace_path);
    hala_quantum_copy_string(ref->qasm_entry,
                             sizeof(ref->qasm_entry),
                             package->metadata.circuit_package.qasm_entry);
    hala_quantum_copy_string(ref->qir_entry,
                             sizeof(ref->qir_entry),
                             package->metadata.circuit_package.qir_entry);
    hala_quantum_copy_string(ref->rewrite_chain_id,
                             sizeof(ref->rewrite_chain_id),
                             package->metadata.circuit_package.rewrite_chain_id);
    ref->version = package->metadata.circuit_package.version;
    if (ref->version.major == 0 && ref->version.minor == 0 && ref->version.patch == 0) {
        ref->version = package->metadata.version_trace.payload_version;
    }
}

static void hala_quantum_metadata_bind_circuit_package(hala_quantum_metadata_t* metadata,
                                                       const hala_quantum_circuit_package_t* package) {
    if (!metadata) {
        return;
    }
    hala_quantum_circuit_package_ref_from_asset(package, &metadata->circuit_package);
}

static hala_status_t hala_quantum_write_asset_header(const hala_quantum_metadata_t* metadata,
                                                     const char* extra_header,
                                                     char* buffer,
                                                     int32_t buffer_size,
                                                     int32_t* written) {
    char metadata_header[HALA_QUANTUM_HEADER_MAX];
    int32_t metadata_written = 0;
    int count;
    hala_status_t status;
    if (!metadata || !buffer || buffer_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_quantum_metadata_write_header(metadata,
                                                metadata_header,
                                                (int32_t)sizeof(metadata_header),
                                                &metadata_written);
    if (status != HALA_OK) {
        return status;
    }
    count = snprintf(buffer,
                     (size_t)buffer_size,
                     "%s%s",
                     metadata_header,
                     extra_header ? extra_header : "");
    if (count < 0 || count >= buffer_size) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    if (written) {
        *written = count;
    }
    return HALA_OK;
}

static char* hala_quantum_trim(char* text) {
    char* end;
    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') {
        ++text;
    }
    end = text + strlen(text);
    while (end > text &&
           (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) {
        --end;
    }
    *end = '\0';
    return text;
}

static void hala_quantum_dense_desc_init(hala_dense_desc_t* desc,
                                         void* data,
                                         hala_scalar_type_t scalar_type,
                                         int32_t ndim,
                                         const int64_t* shape) {
    int32_t i;
    int64_t stride;
    memset(desc, 0, sizeof(*desc));
    desc->data = data;
    desc->ndim = ndim;
    desc->scalar_type = scalar_type;
    desc->elem_size = (uint32_t)hala_quantum_scalar_size(scalar_type);
    desc->layout = HALA_LAYOUT_ROW_MAJOR;
    desc->device_kind = HALA_DEVICE_CPU;
    desc->device_id = -1;
    desc->flags = HALA_TFLAG_CONTIGUOUS | HALA_TFLAG_WRITEABLE | HALA_TFLAG_OWNS_DATA;
    desc->numel = 1;
    for (i = 0; i < ndim; ++i) {
        desc->shape[i] = shape[i];
        desc->numel *= shape[i];
    }
    stride = (int64_t)desc->elem_size;
    for (i = ndim - 1; i >= 0; --i) {
        desc->strides[i] = stride;
        stride *= desc->shape[i];
    }
}

static void hala_quantum_sparse_desc_init(hala_sparse_desc_t* desc,
                                          void* values,
                                          int64_t* rows,
                                          int64_t* cols,
                                          hala_scalar_type_t scalar_type,
                                          int64_t basis_size,
                                          int64_t nnz) {
    memset(desc, 0, sizeof(*desc));
    desc->nrows = basis_size;
    desc->ncols = 1;
    desc->nnz = nnz;
    desc->format = HALA_SPARSE_COO;
    desc->scalar_type = scalar_type;
    desc->elem_size = (uint32_t)hala_quantum_scalar_size(scalar_type);
    desc->index_type = HALA_SCALAR_IDX64;
    desc->index_size = sizeof(int64_t);
    desc->values = values;
    desc->idx.coo.row_indices = rows;
    desc->idx.coo.col_indices = cols;
    desc->device_kind = HALA_DEVICE_CPU;
    desc->device_id = -1;
    desc->flags = HALA_SFLAG_OWNS_DATA;
}

static double hala_quantum_complex_norm_sq(const void* data,
                                           hala_scalar_type_t scalar_type,
                                           int64_t index) {
    if (scalar_type == HALA_SCALAR_C64) {
        const hala_complex64_t* values = (const hala_complex64_t*)data;
        double real = (double)values[index].real;
        double imag = (double)values[index].imag;
        return real * real + imag * imag;
    }
    if (scalar_type == HALA_SCALAR_C128) {
        const hala_complex128_t* values = (const hala_complex128_t*)data;
        double real = values[index].real;
        double imag = values[index].imag;
        return real * real + imag * imag;
    }
    return 0.0;
}

static double hala_quantum_complex_real(const void* data,
                                        hala_scalar_type_t scalar_type,
                                        int64_t index) {
    if (scalar_type == HALA_SCALAR_C64) {
        const hala_complex64_t* values = (const hala_complex64_t*)data;
        return (double)values[index].real;
    }
    if (scalar_type == HALA_SCALAR_C128) {
        const hala_complex128_t* values = (const hala_complex128_t*)data;
        return values[index].real;
    }
    return 0.0;
}

static void hala_quantum_complex_load(const void* data,
                                      hala_scalar_type_t scalar_type,
                                      int64_t index,
                                      double* out_real,
                                      double* out_imag) {
    if (out_real) {
        *out_real = 0.0;
    }
    if (out_imag) {
        *out_imag = 0.0;
    }
    if (!data || !out_real || !out_imag) {
        return;
    }
    if (scalar_type == HALA_SCALAR_C64) {
        const hala_complex64_t* values = (const hala_complex64_t*)data;
        *out_real = (double)values[index].real;
        *out_imag = (double)values[index].imag;
    } else if (scalar_type == HALA_SCALAR_C128) {
        const hala_complex128_t* values = (const hala_complex128_t*)data;
        *out_real = values[index].real;
        *out_imag = values[index].imag;
    }
}

static void hala_quantum_complex_store(void* data,
                                       hala_scalar_type_t scalar_type,
                                       int64_t index,
                                       double real,
                                       double imag) {
    if (!data) {
        return;
    }
    if (scalar_type == HALA_SCALAR_C64) {
        hala_complex64_t* values = (hala_complex64_t*)data;
        values[index].real = (float)real;
        values[index].imag = (float)imag;
    } else if (scalar_type == HALA_SCALAR_C128) {
        hala_complex128_t* values = (hala_complex128_t*)data;
        values[index].real = real;
        values[index].imag = imag;
    }
}

static void hala_quantum_complex_accumulate(double* acc_real,
                                            double* acc_imag,
                                            double lhs_real,
                                            double lhs_imag,
                                            double rhs_real,
                                            double rhs_imag) {
    double real = lhs_real * rhs_real - lhs_imag * rhs_imag;
    double imag = lhs_real * rhs_imag + lhs_imag * rhs_real;
    *acc_real += real;
    *acc_imag += imag;
}

static double hala_quantum_fidelity_hint(double norm_l2_sq, double trace_real, int density_matrix) {
    double error = density_matrix ? fabs(trace_real - 1.0) : fabs(norm_l2_sq - 1.0);
    double hint = 1.0 - error;
    if (hint < 0.0) {
        return 0.0;
    }
    if (hint > 1.0) {
        return 1.0;
    }
    return hint;
}

static const hala_quantum_noise_parameter_t* hala_quantum_noise_template_parameter_find(
    const hala_quantum_noise_template_t* noise_template,
    const char* name) {
    int32_t index;
    if (!noise_template || !name) {
        return NULL;
    }
    for (index = 0; index < noise_template->parameter_count; ++index) {
        const hala_quantum_noise_parameter_t* parameter = &noise_template->parameters[index];
        if (strcmp(parameter->name, name) == 0) {
            return parameter;
        }
    }
    return NULL;
}

static double hala_quantum_noise_template_score(const hala_quantum_noise_template_t* noise_template) {
    double max_score = 0.0;
    int32_t index;
    if (!noise_template) {
        return 0.0;
    }
    max_score = noise_template->diagnostics.noise_score;
    for (index = 0; index < noise_template->diagnostic_count; ++index) {
        if (noise_template->diagnostic_log[index].severity > max_score) {
            max_score = noise_template->diagnostic_log[index].severity;
        }
    }
    return max_score;
}

static hala_status_t hala_quantum_noise_template_probability(
    const hala_quantum_noise_template_t* noise_template,
    const char* primary_name,
    const char* secondary_name,
    double* out_value) {
    const hala_quantum_noise_parameter_t* parameter =
        hala_quantum_noise_template_parameter_find(noise_template, primary_name);
    if (!parameter && secondary_name) {
        parameter = hala_quantum_noise_template_parameter_find(noise_template, secondary_name);
    }
    if (!parameter) {
        return HALA_QUANTUM_ERR_METADATA;
    }
    if (parameter->value < 0.0 || parameter->value > 1.0) {
        return HALA_QUANTUM_ERR_VALIDATION;
    }
    if (out_value) {
        *out_value = parameter->value;
    }
    return HALA_OK;
}

static void hala_quantum_identity_operator(hala_complex128_t* matrix,
                                           int64_t matrix_order,
                                           double scale) {
    int64_t index;
    memset(matrix, 0, (size_t)(matrix_order * matrix_order) * sizeof(*matrix));
    for (index = 0; index < matrix_order; ++index) {
        matrix[index * matrix_order + index].real = scale;
        matrix[index * matrix_order + index].imag = 0.0;
    }
}

static void hala_quantum_pauli_operator_from_code(const uint8_t* pauli_codes,
                                                  int32_t target_count,
                                                  double scale,
                                                  hala_complex128_t* matrix) {
    uint64_t order = 1ull << target_count;
    uint64_t column;
    memset(matrix, 0, (size_t)(order * order) * sizeof(*matrix));
    for (column = 0u; column < order; ++column) {
        uint64_t row = column;
        double real = scale;
        double imag = 0.0;
        int32_t qubit;
        for (qubit = 0; qubit < target_count; ++qubit) {
            uint64_t bit = (column >> qubit) & 1ull;
            switch (pauli_codes[qubit]) {
                case 1u:
                    row ^= 1ull << qubit;
                    break;
                case 2u: {
                    double next_real;
                    double next_imag;
                    row ^= 1ull << qubit;
                    if (bit == 0u) {
                        next_real = -imag;
                        next_imag = real;
                    } else {
                        next_real = imag;
                        next_imag = -real;
                    }
                    real = next_real;
                    imag = next_imag;
                    break;
                }
                case 3u:
                    if (bit != 0u) {
                        real = -real;
                        imag = -imag;
                    }
                    break;
                default:
                    break;
            }
        }
        matrix[row * order + column].real = real;
        matrix[row * order + column].imag = imag;
    }
}

static hala_status_t hala_quantum_noise_build_kraus_operators(
    const hala_quantum_noise_template_t* noise_template,
    int32_t target_count,
    hala_complex128_t** out_operators,
    int32_t* out_operator_count,
    int64_t* out_matrix_order) {
    hala_complex128_t* operators = NULL;
    uint64_t matrix_order_u64;
    uint64_t operator_count_u64 = 0u;
    size_t total_complex_count = 0u;
    size_t bytes = 0u;
    hala_status_t status = HALA_OK;
    double probability = 0.0;
    if (!noise_template || !out_operators || !out_operator_count || !out_matrix_order ||
        target_count <= 0 || target_count >= 31) {
        return HALA_ERR_INVALID_ARG;
    }

    matrix_order_u64 = 1ull << target_count;
    switch (noise_template->channel) {
        case HALA_QUANTUM_NOISE_IDENTITY:
            operator_count_u64 = 1u;
            break;
        case HALA_QUANTUM_NOISE_DEPOLARIZING:
            if (target_count > 2) {
                return (hala_status_t)HALA_ERR_UNSUPPORTED;
            }
            status = hala_quantum_noise_template_probability(
                noise_template,
                "probability",
                NULL,
                &probability);
            if (status != HALA_OK) {
                return status;
            }
            operator_count_u64 = 1ull << (2 * target_count);
            break;
        case HALA_QUANTUM_NOISE_AMPLITUDE_DAMPING:
        case HALA_QUANTUM_NOISE_PHASE_DAMPING:
            if (target_count != 1) {
                return (hala_status_t)HALA_ERR_UNSUPPORTED;
            }
            status = hala_quantum_noise_template_probability(
                noise_template,
                "gamma",
                "probability",
                &probability);
            if (status != HALA_OK) {
                return status;
            }
            operator_count_u64 =
                noise_template->channel == HALA_QUANTUM_NOISE_PHASE_DAMPING ? 3u : 2u;
            break;
        case HALA_QUANTUM_NOISE_READOUT:
        case HALA_QUANTUM_NOISE_KRAUS_TEMPLATE:
            return (hala_status_t)HALA_ERR_UNSUPPORTED;
        default:
            return HALA_ERR_INVALID_ARG;
    }

    if (matrix_order_u64 > ((uint64_t)SIZE_MAX / (uint64_t)matrix_order_u64)) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    total_complex_count = (size_t)(matrix_order_u64 * matrix_order_u64);
    if (operator_count_u64 > ((uint64_t)SIZE_MAX / total_complex_count)) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    total_complex_count *= (size_t)operator_count_u64;
    if (total_complex_count > (SIZE_MAX / sizeof(*operators))) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    bytes = total_complex_count * sizeof(*operators);
    operators = (hala_complex128_t*)hala_quantum_alloc_bytes(bytes, NULL);
    if (!operators) {
        return HALA_ERR_OUT_OF_MEMORY;
    }

    switch (noise_template->channel) {
        case HALA_QUANTUM_NOISE_IDENTITY:
            hala_quantum_identity_operator(operators, (int64_t)matrix_order_u64, 1.0);
            break;
        case HALA_QUANTUM_NOISE_DEPOLARIZING: {
            uint64_t pauli_count = operator_count_u64;
            uint8_t pauli_codes[2] = {0u, 0u};
            double identity_scale = sqrt(1.0 - probability);
            double noise_scale = pauli_count > 1u ? sqrt(probability / (double)(pauli_count - 1u))
                                                  : 0.0;
            uint64_t code;
            for (code = 0u; code < pauli_count; ++code) {
                uint64_t cursor = code;
                int32_t qubit;
                for (qubit = 0; qubit < target_count; ++qubit) {
                    pauli_codes[qubit] = (uint8_t)(cursor & 0x3u);
                    cursor >>= 2;
                }
                hala_quantum_pauli_operator_from_code(
                    pauli_codes,
                    target_count,
                    code == 0u ? identity_scale : noise_scale,
                    operators + (size_t)code * (size_t)(matrix_order_u64 * matrix_order_u64));
            }
            break;
        }
        case HALA_QUANTUM_NOISE_AMPLITUDE_DAMPING: {
            double keep = sqrt(1.0 - probability);
            double decay = sqrt(probability);
            operators[0].real = 1.0;
            operators[3].real = keep;
            operators[5].real = decay;
            break;
        }
        case HALA_QUANTUM_NOISE_PHASE_DAMPING: {
            double keep = sqrt(1.0 - probability);
            double decay = sqrt(probability);
            hala_quantum_identity_operator(operators, 2, keep);
            operators[4].real = decay;
            operators[11].real = decay;
            break;
        }
        default:
            hala_quantum_free_bytes(operators, NULL);
            return HALA_ERR_INVALID_ARG;
    }

    *out_operators = operators;
    *out_operator_count = (int32_t)operator_count_u64;
    *out_matrix_order = (int64_t)matrix_order_u64;
    return HALA_OK;
}

static const char* hala_quantum_noise_error_message(hala_quantum_noise_channel_t channel,
                                                    hala_status_t status) {
    if (status == HALA_QUANTUM_ERR_STORAGE_MISMATCH) {
        return "noise propagation requires density matrix storage";
    }
    if (status == HALA_QUANTUM_ERR_METADATA) {
        return "noise template is missing required channel parameters";
    }
    if (status == HALA_QUANTUM_ERR_VALIDATION) {
        return "noise template parameter is outside the supported probability range";
    }
    if (status == (hala_status_t)HALA_ERR_UNSUPPORTED) {
        switch (channel) {
            case HALA_QUANTUM_NOISE_READOUT:
                return "readout noise applies during measurement synthesis, not density-matrix propagation";
            case HALA_QUANTUM_NOISE_KRAUS_TEMPLATE:
                return "generic kraus templates require explicit operator payloads";
            case HALA_QUANTUM_NOISE_DEPOLARIZING:
                return "multi-qubit depolarizing propagation is currently limited to two targets";
            case HALA_QUANTUM_NOISE_AMPLITUDE_DAMPING:
            case HALA_QUANTUM_NOISE_PHASE_DAMPING:
                return "selected noise channel currently supports single-qubit propagation only";
            default:
                return "noise channel unsupported for the requested target set";
        }
    }
    return "noise template propagation failed";
}

static hala_status_t hala_quantum_validate_target_qubits(int32_t qubit_count,
                                                         const int32_t* target_qubits,
                                                         int32_t target_count,
                                                         uint64_t* out_mask_union) {
    uint64_t mask_union = 0u;
    int32_t i;
    if (!target_qubits || target_count <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < target_count; ++i) {
        uint64_t bit;
        if (target_qubits[i] < 0 || target_qubits[i] >= qubit_count) {
            return HALA_QUANTUM_ERR_OUT_OF_RANGE;
        }
        bit = 1ull << target_qubits[i];
        if ((mask_union & bit) != 0u) {
            return HALA_ERR_INVALID_ARG;
        }
        mask_union |= bit;
    }
    if (out_mask_union) {
        *out_mask_union = mask_union;
    }
    return HALA_OK;
}

static uint64_t hala_quantum_lane_index(uint64_t base_index,
                                        const int32_t* target_qubits,
                                        int32_t target_count,
                                        uint64_t lane_bits) {
    int32_t i;
    uint64_t index = base_index;
    for (i = 0; i < target_count; ++i) {
        if ((lane_bits & (1ull << i)) != 0u) {
            index |= 1ull << target_qubits[i];
        }
    }
    return index;
}

static hala_status_t hala_quantum_write_text(char* buffer,
                                             int32_t buffer_size,
                                             int32_t* written,
                                             const char* format,
                                             ...) {
    int count;
    va_list args;
    if (!buffer || buffer_size <= 0 || !format) {
        return HALA_ERR_INVALID_ARG;
    }
    va_start(args, format);
    count = vsnprintf(buffer, (size_t)buffer_size, format, args);
    va_end(args);
    if (count < 0 || count >= buffer_size) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    if (written) {
        *written = count;
    }
    return HALA_OK;
}

typedef struct {
    char* buffer;
    size_t capacity;
    size_t length;
} hala_quantum_json_writer_t;

static void hala_quantum_json_writer_init(hala_quantum_json_writer_t* writer,
                                          char* buffer,
                                          size_t capacity) {
    if (!writer) {
        return;
    }
    writer->buffer = buffer;
    writer->capacity = capacity;
    writer->length = 0u;
    if (buffer && capacity > 0u) {
        buffer[0] = '\0';
    }
}

static void hala_quantum_json_writer_append_raw(hala_quantum_json_writer_t* writer,
                                                const char* text,
                                                size_t length) {
    size_t writable = 0u;
    if (!writer || !text || length == 0u) {
        return;
    }
    if (writer->buffer && writer->capacity > 0u && writer->length < writer->capacity - 1u) {
        writable = writer->capacity - 1u - writer->length;
        if (writable > length) {
            writable = length;
        }
        memcpy(writer->buffer + writer->length, text, writable);
    }
    writer->length += length;
}

static void hala_quantum_json_writer_append_text(hala_quantum_json_writer_t* writer,
                                                 const char* text) {
    if (!text) {
        return;
    }
    hala_quantum_json_writer_append_raw(writer, text, strlen(text));
}

static void hala_quantum_json_writer_append_char(hala_quantum_json_writer_t* writer,
                                                 char value) {
    hala_quantum_json_writer_append_raw(writer, &value, 1u);
}

static void hala_quantum_json_writer_append_indent(hala_quantum_json_writer_t* writer,
                                                   unsigned indent_level) {
    unsigned index;
    for (index = 0u; index < indent_level; ++index) {
        hala_quantum_json_writer_append_text(writer, "  ");
    }
}

static void hala_quantum_json_writer_append_key(hala_quantum_json_writer_t* writer,
                                                unsigned indent_level,
                                                const char* key) {
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '"');
    hala_quantum_json_writer_append_text(writer, key ? key : "");
    hala_quantum_json_writer_append_text(writer, "\": ");
}

static void hala_quantum_json_writer_append_size(hala_quantum_json_writer_t* writer,
                                                 size_t value) {
    char buffer[32];
    int written = snprintf(buffer, sizeof(buffer), "%zu", value);
    if (written > 0) {
        hala_quantum_json_writer_append_raw(writer, buffer, (size_t)written);
    }
}

static void hala_quantum_json_writer_append_i64(hala_quantum_json_writer_t* writer,
                                                int64_t value) {
    char buffer[32];
    int written = snprintf(buffer, sizeof(buffer), "%lld", (long long)value);
    if (written > 0) {
        hala_quantum_json_writer_append_raw(writer, buffer, (size_t)written);
    }
}

static void hala_quantum_json_writer_append_double(hala_quantum_json_writer_t* writer,
                                                   double value) {
    char buffer[64];
    int written;
    if (!isfinite(value)) {
        value = 0.0;
    }
    written = snprintf(buffer, sizeof(buffer), "%.17g", value);
    if (written > 0) {
        hala_quantum_json_writer_append_raw(writer, buffer, (size_t)written);
    }
}

static void hala_quantum_json_writer_append_bool(hala_quantum_json_writer_t* writer,
                                                 int value) {
    hala_quantum_json_writer_append_text(writer, value ? "true" : "false");
}

static void hala_quantum_json_writer_append_json_string(hala_quantum_json_writer_t* writer,
                                                        const char* text) {
    const unsigned char* cursor = (const unsigned char*)text;
    hala_quantum_json_writer_append_char(writer, '"');
    if (cursor) {
        while (*cursor != '\0') {
            char escaped[7];
            switch (*cursor) {
                case '\\':
                    hala_quantum_json_writer_append_text(writer, "\\\\");
                    break;
                case '"':
                    hala_quantum_json_writer_append_text(writer, "\\\"");
                    break;
                case '\b':
                    hala_quantum_json_writer_append_text(writer, "\\b");
                    break;
                case '\f':
                    hala_quantum_json_writer_append_text(writer, "\\f");
                    break;
                case '\n':
                    hala_quantum_json_writer_append_text(writer, "\\n");
                    break;
                case '\r':
                    hala_quantum_json_writer_append_text(writer, "\\r");
                    break;
                case '\t':
                    hala_quantum_json_writer_append_text(writer, "\\t");
                    break;
                default:
                    if (*cursor < 0x20u) {
                        int written =
                            snprintf(escaped, sizeof(escaped), "\\u%04x", (unsigned int)*cursor);
                        if (written > 0) {
                            hala_quantum_json_writer_append_raw(writer,
                                                                escaped,
                                                                (size_t)written);
                        }
                    } else {
                        char value = (char)*cursor;
                        hala_quantum_json_writer_append_raw(writer, &value, 1u);
                    }
                    break;
            }
            ++cursor;
        }
    }
    hala_quantum_json_writer_append_char(writer, '"');
}

static hala_status_t hala_quantum_json_writer_finish(hala_quantum_json_writer_t* writer,
                                                     size_t* required_size) {
    if (!writer) {
        return HALA_ERR_NULL_PTR;
    }
    if (required_size) {
        *required_size = writer->length + 1u;
    }
    if (writer->buffer && writer->capacity > 0u) {
        if (writer->length < writer->capacity) {
            writer->buffer[writer->length] = '\0';
        } else {
            writer->buffer[writer->capacity - 1u] = '\0';
        }
    }
    if (writer->buffer && (writer->capacity == 0u || writer->length >= writer->capacity)) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    return HALA_OK;
}

typedef const char* (*hala_quantum_string_at_fn_t)(size_t index);

static void hala_quantum_json_append_string_array(hala_quantum_json_writer_t* writer,
                                                  size_t count,
                                                  hala_quantum_string_at_fn_t at_fn,
                                                  unsigned indent_level) {
    size_t index;
    if (count == 0u || !at_fn) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return;
    }
    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_writer_append_json_string(writer, at_fn(index));
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
}

static void hala_quantum_json_append_const_string_array(hala_quantum_json_writer_t* writer,
                                                        const char* const* items,
                                                        size_t count,
                                                        unsigned indent_level) {
    size_t index;
    if (count == 0u || !items) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return;
    }
    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_writer_append_json_string(writer, items[index]);
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
}

static int hala_quantum_csv_contains_token(const char* csv, const char* token) {
    const char* cursor;
    size_t token_len;
    if (!csv || !token || token[0] == '\0') {
        return 0;
    }
    token_len = strlen(token);
    cursor = csv;
    while (*cursor != '\0') {
        const char* start;
        const char* end;
        while (*cursor == ' ' || *cursor == '\t' || *cursor == ',') {
            ++cursor;
        }
        start = cursor;
        while (*cursor != '\0' && *cursor != ',') {
            ++cursor;
        }
        end = cursor;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            --end;
        }
        if ((size_t)(end - start) == token_len && strncmp(start, token, token_len) == 0) {
            return 1;
        }
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return 0;
}

static size_t hala_quantum_csv_shared_token_count(const char* left_csv, const char* right_csv) {
    const char* cursor;
    size_t shared = 0u;
    if (!left_csv || !right_csv || left_csv[0] == '\0' || right_csv[0] == '\0') {
        return 0u;
    }
    cursor = left_csv;
    while (*cursor != '\0') {
        const char* start;
        const char* end;
        size_t token_len;
        char token[HALA_QUANTUM_TAG_MAX];
        while (*cursor == ' ' || *cursor == '\t' || *cursor == ',') {
            ++cursor;
        }
        start = cursor;
        while (*cursor != '\0' && *cursor != ',') {
            ++cursor;
        }
        end = cursor;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            --end;
        }
        token_len = (size_t)(end - start);
        if (token_len > 0u && token_len < sizeof(token)) {
            memcpy(token, start, token_len);
            token[token_len] = '\0';
            if (hala_quantum_csv_contains_token(right_csv, token)) {
                ++shared;
            }
        }
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return shared;
}

static int hala_quantum_csv_append_unique_token(char* csv, size_t capacity, const char* token) {
    size_t current_len;
    size_t token_len;

    if (!csv || capacity == 0u || !token || token[0] == '\0') {
        return 0;
    }
    if (hala_quantum_csv_contains_token(csv, token)) {
        return 1;
    }

    current_len = strlen(csv);
    token_len = strlen(token);
    if (token_len == 0u) {
        return 0;
    }
    if (current_len == 0u) {
        if (token_len >= capacity) {
            return 0;
        }
        memcpy(csv, token, token_len + 1u);
        return 1;
    }
    if (current_len + 1u + token_len >= capacity) {
        return 0;
    }
    csv[current_len] = ',';
    memcpy(csv + current_len + 1u, token, token_len + 1u);
    return 1;
}

static void hala_quantum_csv_copy_first_token(char* buffer,
                                              size_t capacity,
                                              const char* csv) {
    const char* cursor;
    const char* start;
    const char* end;
    size_t token_len;

    if (!buffer || capacity == 0u) {
        return;
    }
    buffer[0] = '\0';
    if (!csv || csv[0] == '\0') {
        return;
    }

    cursor = csv;
    while (*cursor == ' ' || *cursor == '\t' || *cursor == ',') {
        ++cursor;
    }
    start = cursor;
    while (*cursor != '\0' && *cursor != ',') {
        ++cursor;
    }
    end = cursor;
    while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
        --end;
    }
    token_len = (size_t)(end - start);
    if (token_len == 0u) {
        return;
    }
    if (token_len >= capacity) {
        token_len = capacity - 1u;
    }
    memcpy(buffer, start, token_len);
    buffer[token_len] = '\0';
}

static void hala_quantum_csv_append_unique_csv(char* csv,
                                               size_t capacity,
                                               const char* incoming_csv) {
    const char* cursor;

    if (!csv || capacity == 0u || !incoming_csv || incoming_csv[0] == '\0') {
        return;
    }
    cursor = incoming_csv;
    while (*cursor != '\0') {
        const char* start;
        const char* end;
        char token[HALA_QUANTUM_TAG_MAX];
        size_t token_len;

        while (*cursor == ',' || *cursor == ' ' || *cursor == '\t') {
            ++cursor;
        }
        if (*cursor == '\0') {
            break;
        }
        start = cursor;
        while (*cursor != '\0' && *cursor != ',') {
            ++cursor;
        }
        end = cursor;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            --end;
        }
        token_len = (size_t)(end - start);
        if (token_len > 0u && token_len < sizeof(token)) {
            memcpy(token, start, token_len);
            token[token_len] = '\0';
            hala_quantum_csv_append_unique_token(csv, capacity, token);
        }
        if (*cursor == ',') {
            ++cursor;
        }
    }
}

static void hala_quantum_metadata_normalize_workflow(hala_quantum_metadata_t* metadata) {
    char primary_lane[HALA_QUANTUM_TAG_MAX];

    if (!metadata) {
        return;
    }

    if (!hala_quantum_string_empty(metadata->workflow_lanes_csv)) {
        hala_quantum_csv_copy_first_token(primary_lane,
                                          sizeof(primary_lane),
                                          metadata->workflow_lanes_csv);
        if (hala_quantum_string_empty(metadata->workflow_tag)) {
            hala_quantum_copy_string(metadata->workflow_tag,
                                     sizeof(metadata->workflow_tag),
                                     primary_lane);
        }
    }
    if (!hala_quantum_string_empty(metadata->workflow_tag)) {
        hala_quantum_csv_append_unique_token(metadata->workflow_lanes_csv,
                                             sizeof(metadata->workflow_lanes_csv),
                                             metadata->workflow_tag);
    } else if (!hala_quantum_string_empty(metadata->workflow_lanes_csv)) {
        hala_quantum_csv_copy_first_token(metadata->workflow_tag,
                                          sizeof(metadata->workflow_tag),
                                          metadata->workflow_lanes_csv);
    }
}

static void hala_quantum_metadata_inherit_workflow(hala_quantum_metadata_t* metadata,
                                                   const hala_quantum_metadata_t* inherited) {
    hala_quantum_metadata_t normalized_inherited;

    if (!metadata || !inherited) {
        return;
    }

    normalized_inherited = *inherited;
    hala_quantum_metadata_normalize_workflow(metadata);
    hala_quantum_metadata_normalize_workflow(&normalized_inherited);
    hala_quantum_csv_append_unique_csv(metadata->workflow_lanes_csv,
                                       sizeof(metadata->workflow_lanes_csv),
                                       normalized_inherited.workflow_lanes_csv);
    hala_quantum_csv_append_unique_token(metadata->workflow_lanes_csv,
                                         sizeof(metadata->workflow_lanes_csv),
                                         normalized_inherited.workflow_tag);
    if (hala_quantum_string_empty(metadata->workflow_tag)) {
        hala_quantum_copy_string(metadata->workflow_tag,
                                 sizeof(metadata->workflow_tag),
                                 normalized_inherited.workflow_tag);
    }
    hala_quantum_metadata_normalize_workflow(metadata);
}

static const char* hala_quantum_acceptance_diagnostic_tag(hala_quantum_gate_dimension_t dimension) {
    switch (dimension) {
        case HALA_QUANTUM_GATE_SCALE:
            return "quantum.acceptance.scale";
        case HALA_QUANTUM_GATE_NOISE_AND_SAMPLING:
            return "quantum.acceptance.noise_sampling";
        case HALA_QUANTUM_GATE_PERFORMANCE:
            return "quantum.acceptance.performance";
        case HALA_QUANTUM_GATE_CORRECTNESS:
        default:
            return "quantum.acceptance.correctness";
    }
}

static int hala_quantum_comparator_passes(const char* comparator,
                                          double observed_value,
                                          double threshold) {
    if (!comparator) {
        return 0;
    }
    if (strcmp(comparator, ">=") == 0) {
        return observed_value >= threshold;
    }
    if (strcmp(comparator, "<=") == 0) {
        return observed_value <= threshold;
    }
    if (strcmp(comparator, ">") == 0) {
        return observed_value > threshold;
    }
    if (strcmp(comparator, "<") == 0) {
        return observed_value < threshold;
    }
    if (strcmp(comparator, "==") == 0) {
        return observed_value == threshold;
    }
    return 0;
}

const char* hala_quantum_asset_kind_name(hala_quantum_asset_kind_t kind) {
    switch (kind) {
        case HALA_QUANTUM_ASSET_SNAPSHOT:
            return "snapshot";
        case HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE:
            return "measurement_archive";
        case HALA_QUANTUM_ASSET_NOISE_TEMPLATE:
            return "noise_template";
        case HALA_QUANTUM_ASSET_VARIATIONAL_RECORD:
            return "variational_record";
        case HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE:
            return "circuit_package";
        case HALA_QUANTUM_ASSET_STATE:
        default:
            return "state";
    }
}

const char* hala_quantum_storage_kind_name(hala_quantum_storage_kind_t kind) {
    switch (kind) {
        case HALA_QUANTUM_STORAGE_DENSITY_MATRIX:
            return "density_matrix";
        case HALA_QUANTUM_STORAGE_STABILIZER:
            return "stabilizer";
        case HALA_QUANTUM_STORAGE_SPARSE_STATE:
            return "sparse_state";
        case HALA_QUANTUM_STORAGE_STATE_VECTOR:
        default:
            return "state_vector";
    }
}

static const char* hala_quantum_object_family_name(hala_quantum_asset_kind_t kind) {
    switch (kind) {
        case HALA_QUANTUM_ASSET_SNAPSHOT:
            return "state_snapshot_asset";
        case HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE:
            return "measurement_archive_asset";
        case HALA_QUANTUM_ASSET_NOISE_TEMPLATE:
            return "noise_model_template_asset";
        case HALA_QUANTUM_ASSET_VARIATIONAL_RECORD:
            return "variational_experiment_record_asset";
        case HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE:
            return "circuit_engineering_package_asset";
        case HALA_QUANTUM_ASSET_STATE:
        default:
            return "unified_quantum_state";
    }
}

static const char* hala_quantum_object_role_name(hala_quantum_asset_kind_t asset_kind,
                                                 hala_quantum_storage_kind_t storage_kind) {
    switch (asset_kind) {
        case HALA_QUANTUM_ASSET_SNAPSHOT:
            return "snapshot";
        case HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE:
            return "measurement_archive";
        case HALA_QUANTUM_ASSET_NOISE_TEMPLATE:
            return "noise_template";
        case HALA_QUANTUM_ASSET_VARIATIONAL_RECORD:
            return "variational_record";
        case HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE:
            return "circuit_package";
        case HALA_QUANTUM_ASSET_STATE:
        default:
            return hala_quantum_storage_kind_name(storage_kind);
    }
}

const char* hala_quantum_encoding_kind_name(hala_quantum_encoding_kind_t kind) {
    switch (kind) {
        case HALA_QUANTUM_ENCODING_DENSITY_ROW_MAJOR:
            return "density_row_major";
        case HALA_QUANTUM_ENCODING_STABILIZER_BINARY:
            return "stabilizer_binary";
        case HALA_QUANTUM_ENCODING_SPARSE_COO:
            return "sparse_coo";
        case HALA_QUANTUM_ENCODING_AMPLITUDE:
        default:
            return "amplitude";
    }
}

const char* hala_quantum_interop_format_name(hala_quantum_interop_format_t kind) {
    switch (kind) {
        case HALA_QUANTUM_INTEROP_OPENQASM3:
            return "openqasm3";
        case HALA_QUANTUM_INTEROP_QIR:
            return "qir";
        case HALA_QUANTUM_INTEROP_QISKIT:
            return "qiskit";
        case HALA_QUANTUM_INTEROP_CIRQ:
            return "cirq";
        case HALA_QUANTUM_INTEROP_QUTIP:
            return "qutip";
        case HALA_QUANTUM_INTEROP_NONE:
        default:
            return "none";
    }
}

const char* hala_quantum_unit_kind_name(hala_quantum_unit_kind_t kind) {
    switch (kind) {
        case HALA_QUANTUM_UNIT_PROBABILITY:
            return "probability";
        case HALA_QUANTUM_UNIT_RADIANS:
            return "radians";
        case HALA_QUANTUM_UNIT_COUNTS:
            return "counts";
        case HALA_QUANTUM_UNIT_DIMENSIONLESS:
        default:
            return "dimensionless";
    }
}

const char* hala_quantum_noise_channel_name(hala_quantum_noise_channel_t kind) {
    switch (kind) {
        case HALA_QUANTUM_NOISE_DEPOLARIZING:
            return "depolarizing";
        case HALA_QUANTUM_NOISE_AMPLITUDE_DAMPING:
            return "amplitude_damping";
        case HALA_QUANTUM_NOISE_PHASE_DAMPING:
            return "phase_damping";
        case HALA_QUANTUM_NOISE_READOUT:
            return "readout";
        case HALA_QUANTUM_NOISE_KRAUS_TEMPLATE:
            return "kraus_template";
        case HALA_QUANTUM_NOISE_IDENTITY:
        default:
            return "identity";
    }
}

const char* hala_quantum_stage_name(hala_quantum_stage_t stage) {
    switch (stage) {
        case HALA_QUANTUM_STAGE_FIRST_USABLE:
            return "first_usable";
        case HALA_QUANTUM_STAGE_CROSS_MODULE:
            return "cross_module";
        case HALA_QUANTUM_STAGE_PERFORMANCE_CLOSURE:
            return "performance_closure";
        case HALA_QUANTUM_STAGE_INDUSTRY_TEMPLATE:
            return "industry_template";
        case HALA_QUANTUM_STAGE_LONG_TERM_MAINTENANCE:
            return "long_term_maintenance";
        case HALA_QUANTUM_STAGE_FOUNDATION_FREEZE:
        default:
            return "foundation_freeze";
    }
}

const char* hala_quantum_commitment_name(hala_quantum_commitment_t commitment) {
    switch (commitment) {
        case HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION:
            return "internal_validation";
        case HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE:
        default:
            return "public_mainline";
    }
}

const char* hala_quantum_gate_dimension_name(hala_quantum_gate_dimension_t dimension) {
    switch (dimension) {
        case HALA_QUANTUM_GATE_SCALE:
            return "scale";
        case HALA_QUANTUM_GATE_NOISE_AND_SAMPLING:
            return "noise_and_sampling";
        case HALA_QUANTUM_GATE_PERFORMANCE:
            return "performance";
        case HALA_QUANTUM_GATE_CORRECTNESS:
        default:
            return "correctness";
    }
}

hala_quantum_version_t hala_quantum_version_make(uint16_t major,
                                                 uint16_t minor,
                                                 uint16_t patch,
                                                 uint32_t revision) {
    hala_quantum_version_t version;
    version.major = major;
    version.minor = minor;
    version.patch = patch;
    version.reserved = 0;
    version.revision = revision;
    return version;
}

hala_quantum_acceptance_gate_t hala_quantum_acceptance_gate_default(void) {
    hala_quantum_acceptance_gate_t gate;
    gate.min_state_fidelity = 0.999999;
    gate.max_norm_error = 1.0e-9;
    gate.max_trace_error = 1.0e-9;
    gate.min_sampling_confidence = 0.95;
    gate.min_dense_qubit_capacity = 8;
    gate.min_sparse_terms = 1;
    gate.min_measurement_shots = 1024;
    gate.require_noise_diagnostics = 1;
    return gate;
}

void hala_quantum_circuit_package_ref_clear(hala_quantum_circuit_package_ref_t* ref) {
    if (ref) {
        memset(ref, 0, sizeof(*ref));
    }
}

static void hala_quantum_fill_metadata_defaults(hala_quantum_metadata_t* metadata,
                                                hala_quantum_asset_kind_t asset_kind,
                                                hala_quantum_storage_kind_t storage_kind) {
    int64_t now_us = hala_time_now_us();
    metadata->asset_kind = asset_kind;
    metadata->storage_kind = storage_kind;
    if (metadata->source_format > HALA_QUANTUM_INTEROP_QUTIP) {
        metadata->source_format = HALA_QUANTUM_INTEROP_NONE;
    }
    if (metadata->target_format > HALA_QUANTUM_INTEROP_QUTIP) {
        metadata->target_format = HALA_QUANTUM_INTEROP_NONE;
    }
    if (metadata->unit_kind > HALA_QUANTUM_UNIT_COUNTS) {
        metadata->unit_kind = HALA_QUANTUM_UNIT_DIMENSIONLESS;
    }
    if (hala_quantum_string_empty(metadata->object_family)) {
        hala_quantum_copy_string(metadata->object_family,
                                 sizeof(metadata->object_family),
                                 hala_quantum_object_family_name(asset_kind));
    }
    if (hala_quantum_string_empty(metadata->object_role)) {
        hala_quantum_copy_string(metadata->object_role,
                                 sizeof(metadata->object_role),
                                 hala_quantum_object_role_name(asset_kind, storage_kind));
    }
    if (hala_quantum_string_empty(metadata->producer)) {
        hala_quantum_copy_string(metadata->producer, sizeof(metadata->producer), "hala_quantum");
    }
    if (hala_quantum_string_empty(metadata->diagnostic_tag)) {
        hala_quantum_copy_string(metadata->diagnostic_tag,
                                 sizeof(metadata->diagnostic_tag),
                                 "quantum.state");
    }
    if (metadata->version_trace.schema_version.major == 0 &&
        metadata->version_trace.schema_version.minor == 0 &&
        metadata->version_trace.schema_version.patch == 0) {
        metadata->version_trace.schema_version =
            hala_quantum_version_make(HALA_QUANTUM_SCHEMA_MAJOR,
                                      HALA_QUANTUM_SCHEMA_MINOR,
                                      HALA_QUANTUM_SCHEMA_PATCH,
                                      0);
    }
    if (metadata->version_trace.payload_version.major == 0 &&
        metadata->version_trace.payload_version.minor == 0 &&
        metadata->version_trace.payload_version.patch == 0) {
        metadata->version_trace.payload_version = hala_quantum_version_make(1, 0, 0, 0);
    }
    if (metadata->version_trace.created_at_us == 0) {
        metadata->version_trace.created_at_us = now_us;
    }
    if (metadata->version_trace.updated_at_us == 0) {
        metadata->version_trace.updated_at_us = now_us;
    }
    if (!hala_quantum_string_empty(metadata->circuit_package.package_id) &&
        metadata->circuit_package.version.major == 0 &&
        metadata->circuit_package.version.minor == 0 &&
        metadata->circuit_package.version.patch == 0) {
        metadata->circuit_package.version = metadata->version_trace.payload_version;
    }
    hala_quantum_metadata_normalize_workflow(metadata);
}

hala_status_t hala_quantum_metadata_init(hala_quantum_metadata_t* metadata,
                                         hala_quantum_asset_kind_t asset_kind,
                                         hala_quantum_storage_kind_t storage_kind,
                                         const char* asset_id,
                                         const char* display_name) {
    if (!metadata) {
        return HALA_ERR_NULL_PTR;
    }
    memset(metadata, 0, sizeof(*metadata));
    metadata->unit_kind = HALA_QUANTUM_UNIT_DIMENSIONLESS;
    metadata->scalar_type = hala_quantum_default_scalar(storage_kind);
    metadata->encoding = hala_quantum_default_encoding(storage_kind);
    hala_quantum_fill_metadata_defaults(metadata, asset_kind, storage_kind);
    hala_quantum_copy_string(metadata->asset_id, sizeof(metadata->asset_id), asset_id);
    hala_quantum_copy_string(metadata->display_name, sizeof(metadata->display_name), display_name);
    return HALA_OK;
}

void hala_quantum_metadata_touch(hala_quantum_metadata_t* metadata,
                                 const char* version_note) {
    if (!metadata) {
        return;
    }
    metadata->version_trace.updated_at_us = hala_time_now_us();
    if (version_note) {
        hala_quantum_copy_string(metadata->version_trace.version_note,
                                 sizeof(metadata->version_trace.version_note),
                                 version_note);
    }
}

hala_status_t hala_quantum_basis_size(int32_t qubit_count,
                                      int64_t* out_basis_size) {
    if (!out_basis_size) {
        return HALA_ERR_NULL_PTR;
    }
    if (qubit_count < 0 || qubit_count >= 62) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_basis_size = (int64_t)1 << qubit_count;
    return HALA_OK;
}

int32_t hala_quantum_stabilizer_word_count(int32_t qubit_count) {
    if (qubit_count <= 0) {
        return 0;
    }
    return (qubit_count + 63) / 64;
}

const hala_quantum_state_storage_contract_t* hala_quantum_state_storage_contract_get(
    hala_quantum_storage_kind_t storage_kind) {
    size_t index;
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_state_storage_contracts);
         ++index) {
        if (g_hala_quantum_state_storage_contracts[index].storage_kind == storage_kind) {
            return &g_hala_quantum_state_storage_contracts[index];
        }
    }
    return NULL;
}

hala_status_t hala_quantum_state_storage_contract_validate_metadata(
    const hala_quantum_metadata_t* metadata,
    hala_quantum_diagnostic_record_t* out_diagnostics) {
    const hala_quantum_state_storage_contract_t* contract;
    hala_quantum_diagnostic_record_t diag;

    if (!metadata) {
        return HALA_ERR_NULL_PTR;
    }

    contract = hala_quantum_state_storage_contract_get(metadata->storage_kind);
    hala_quantum_set_runtime_diag(&diag,
                                  metadata->diagnostic_tag,
                                  HALA_OK,
                                  "state storage metadata matches frozen contract");

    if (!contract) {
        diag.last_status = HALA_QUANTUM_ERR_UNSUPPORTED_STORAGE;
        hala_quantum_copy_string(diag.message,
                                 sizeof(diag.message),
                                 "state storage kind is not part of the frozen contract");
        if (out_diagnostics) {
            *out_diagnostics = diag;
        }
        return HALA_QUANTUM_ERR_UNSUPPORTED_STORAGE;
    }
    if (metadata->asset_kind != HALA_QUANTUM_ASSET_STATE) {
        diag.last_status = HALA_QUANTUM_ERR_METADATA;
        hala_quantum_copy_string(diag.message,
                                 sizeof(diag.message),
                                 "state storage contract only applies to state assets");
        if (out_diagnostics) {
            *out_diagnostics = diag;
        }
        return HALA_QUANTUM_ERR_METADATA;
    }
    if (metadata->encoding != contract->encoding) {
        diag.last_status = HALA_QUANTUM_ERR_STORAGE_MISMATCH;
        hala_quantum_copy_string(diag.message,
                                 sizeof(diag.message),
                                 "state storage encoding differs from frozen contract");
        if (out_diagnostics) {
            *out_diagnostics = diag;
        }
        return HALA_QUANTUM_ERR_STORAGE_MISMATCH;
    }
    if (contract->requires_complex_scalar &&
        !hala_quantum_is_complex_scalar(metadata->scalar_type)) {
        diag.last_status = HALA_ERR_INVALID_ARG;
        hala_quantum_copy_string(diag.message,
                                 sizeof(diag.message),
                                 "state storage contract requires complex scalar payloads");
        if (out_diagnostics) {
            *out_diagnostics = diag;
        }
        return HALA_ERR_INVALID_ARG;
    }
    if (!contract->requires_complex_scalar && metadata->scalar_type != contract->scalar_type) {
        diag.last_status = HALA_ERR_INVALID_ARG;
        hala_quantum_copy_string(diag.message,
                                 sizeof(diag.message),
                                 "state storage scalar type differs from frozen contract");
        if (out_diagnostics) {
            *out_diagnostics = diag;
        }
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_quantum_string_empty(metadata->object_family) &&
        strcmp(metadata->object_family, "unified_quantum_state") != 0) {
        diag.last_status = HALA_QUANTUM_ERR_METADATA;
        hala_quantum_copy_string(diag.message,
                                 sizeof(diag.message),
                                 "state storage contract requires unified_quantum_state family");
        if (out_diagnostics) {
            *out_diagnostics = diag;
        }
        return HALA_QUANTUM_ERR_METADATA;
    }
    if (!hala_quantum_string_empty(metadata->object_role) &&
        strcmp(metadata->object_role, contract->object_role) != 0) {
        diag.last_status = HALA_QUANTUM_ERR_METADATA;
        hala_quantum_copy_string(diag.message,
                                 sizeof(diag.message),
                                 "state storage object role differs from frozen contract");
        if (out_diagnostics) {
            *out_diagnostics = diag;
        }
        return HALA_QUANTUM_ERR_METADATA;
    }
    if (!hala_quantum_string_empty(metadata->workflow_lanes_csv) &&
        !hala_quantum_string_empty(metadata->workflow_tag) &&
        !hala_quantum_csv_contains_token(metadata->workflow_lanes_csv, metadata->workflow_tag)) {
        diag.last_status = HALA_QUANTUM_ERR_METADATA;
        hala_quantum_copy_string(diag.message,
                                 sizeof(diag.message),
                                 "primary workflow tag is missing from workflow lanes");
        if (out_diagnostics) {
            *out_diagnostics = diag;
        }
        return HALA_QUANTUM_ERR_METADATA;
    }

    if (out_diagnostics) {
        *out_diagnostics = diag;
    }
    return HALA_OK;
}

static const char* hala_quantum_scalar_type_name(hala_scalar_type_t scalar_type) {
    switch (scalar_type) {
        case HALA_SCALAR_C64:
            return "c64";
        case HALA_SCALAR_C128:
            return "c128";
        case HALA_SCALAR_F64:
            return "f64";
        case HALA_SCALAR_U8:
            return "u8";
        case HALA_SCALAR_BOOL:
            return "bool";
        default:
            return "unknown";
    }
}

static int hala_quantum_version_equal(const hala_quantum_version_t* left,
                                      const hala_quantum_version_t* right) {
    if (!left || !right) {
        return left == right;
    }
    return left->major == right->major && left->minor == right->minor &&
           left->patch == right->patch && left->revision == right->revision;
}

static void hala_quantum_version_string(hala_quantum_version_t version,
                                        char* buffer,
                                        size_t buffer_size) {
    if (!buffer || buffer_size == 0u) {
        return;
    }
    snprintf(buffer,
             buffer_size,
             "%u.%u.%u+r%u",
             (unsigned)version.major,
             (unsigned)version.minor,
             (unsigned)version.patch,
             (unsigned)version.revision);
}

static hala_scalar_type_t hala_quantum_scalar_type_from_name(const char* text) {
    if (!text) {
        return HALA_SCALAR_C128;
    }
    if (strcmp(text, "c64") == 0) {
        return HALA_SCALAR_C64;
    }
    if (strcmp(text, "f64") == 0) {
        return HALA_SCALAR_F64;
    }
    if (strcmp(text, "u8") == 0) {
        return HALA_SCALAR_U8;
    }
    if (strcmp(text, "bool") == 0) {
        return HALA_SCALAR_BOOL;
    }
    return HALA_SCALAR_C128;
}

static hala_quantum_asset_kind_t hala_quantum_asset_kind_from_name(const char* text) {
    if (!text) {
        return HALA_QUANTUM_ASSET_STATE;
    }
    if (strcmp(text, "snapshot") == 0) {
        return HALA_QUANTUM_ASSET_SNAPSHOT;
    }
    if (strcmp(text, "measurement_archive") == 0) {
        return HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE;
    }
    if (strcmp(text, "noise_template") == 0) {
        return HALA_QUANTUM_ASSET_NOISE_TEMPLATE;
    }
    if (strcmp(text, "variational_record") == 0) {
        return HALA_QUANTUM_ASSET_VARIATIONAL_RECORD;
    }
    if (strcmp(text, "circuit_package") == 0) {
        return HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE;
    }
    return HALA_QUANTUM_ASSET_STATE;
}

static hala_quantum_storage_kind_t hala_quantum_storage_kind_from_name(const char* text) {
    if (!text) {
        return HALA_QUANTUM_STORAGE_STATE_VECTOR;
    }
    if (strcmp(text, "density_matrix") == 0) {
        return HALA_QUANTUM_STORAGE_DENSITY_MATRIX;
    }
    if (strcmp(text, "stabilizer") == 0) {
        return HALA_QUANTUM_STORAGE_STABILIZER;
    }
    if (strcmp(text, "sparse_state") == 0) {
        return HALA_QUANTUM_STORAGE_SPARSE_STATE;
    }
    return HALA_QUANTUM_STORAGE_STATE_VECTOR;
}

static hala_quantum_encoding_kind_t hala_quantum_encoding_from_name(const char* text) {
    if (!text) {
        return HALA_QUANTUM_ENCODING_AMPLITUDE;
    }
    if (strcmp(text, "density_row_major") == 0) {
        return HALA_QUANTUM_ENCODING_DENSITY_ROW_MAJOR;
    }
    if (strcmp(text, "stabilizer_binary") == 0) {
        return HALA_QUANTUM_ENCODING_STABILIZER_BINARY;
    }
    if (strcmp(text, "sparse_coo") == 0) {
        return HALA_QUANTUM_ENCODING_SPARSE_COO;
    }
    return HALA_QUANTUM_ENCODING_AMPLITUDE;
}

static hala_quantum_interop_format_t hala_quantum_interop_from_name(const char* text) {
    if (!text || strcmp(text, "none") == 0) {
        return HALA_QUANTUM_INTEROP_NONE;
    }
    if (strcmp(text, "openqasm3") == 0) {
        return HALA_QUANTUM_INTEROP_OPENQASM3;
    }
    if (strcmp(text, "qir") == 0) {
        return HALA_QUANTUM_INTEROP_QIR;
    }
    if (strcmp(text, "qiskit") == 0) {
        return HALA_QUANTUM_INTEROP_QISKIT;
    }
    if (strcmp(text, "cirq") == 0) {
        return HALA_QUANTUM_INTEROP_CIRQ;
    }
    if (strcmp(text, "qutip") == 0) {
        return HALA_QUANTUM_INTEROP_QUTIP;
    }
    return HALA_QUANTUM_INTEROP_NONE;
}

static hala_quantum_unit_kind_t hala_quantum_unit_from_name(const char* text) {
    if (!text) {
        return HALA_QUANTUM_UNIT_DIMENSIONLESS;
    }
    if (strcmp(text, "probability") == 0) {
        return HALA_QUANTUM_UNIT_PROBABILITY;
    }
    if (strcmp(text, "radians") == 0) {
        return HALA_QUANTUM_UNIT_RADIANS;
    }
    if (strcmp(text, "counts") == 0) {
        return HALA_QUANTUM_UNIT_COUNTS;
    }
    return HALA_QUANTUM_UNIT_DIMENSIONLESS;
}

hala_status_t hala_quantum_metadata_write_header(const hala_quantum_metadata_t* metadata,
                                                 char* buffer,
                                                 int32_t buffer_size,
                                                 int32_t* written) {
    int count;
    const char* unit_name;
    hala_quantum_metadata_t normalized;
    if (!metadata || !buffer || buffer_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    normalized = *metadata;
    hala_quantum_metadata_normalize_workflow(&normalized);
    unit_name = metadata->unit_kind == HALA_QUANTUM_UNIT_PROBABILITY ? "probability" :
                metadata->unit_kind == HALA_QUANTUM_UNIT_RADIANS ? "radians" :
                metadata->unit_kind == HALA_QUANTUM_UNIT_COUNTS ? "counts" :
                "dimensionless";
    count = snprintf(
        buffer,
        (size_t)buffer_size,
        "asset_kind=%s\n"
        "storage_kind=%s\n"
        "encoding=%s\n"
        "source_format=%s\n"
        "target_format=%s\n"
        "unit=%s\n"
        "scalar_type=%s\n"
        "object_family=%s\n"
        "object_role=%s\n"
        "asset_id=%s\n"
        "display_name=%s\n"
        "workspace_path=%s\n"
        "producer=%s\n"
        "scenario_tag=%s\n"
        "workflow_lanes=%s\n"
        "workflow_tag=%s\n"
        "diagnostic_tag=%s\n"
        "schema_version_major=%u\n"
        "schema_version_minor=%u\n"
        "schema_version_patch=%u\n"
        "schema_revision=%u\n"
        "payload_version_major=%u\n"
        "payload_version_minor=%u\n"
        "payload_version_patch=%u\n"
        "payload_revision=%u\n"
        "created_at_us=%lld\n"
        "updated_at_us=%lld\n"
        "parent_asset_id=%s\n"
        "version_note=%s\n"
        "circuit_package_id=%s\n"
        "circuit_workspace_path=%s\n"
        "qasm_entry=%s\n"
        "qir_entry=%s\n"
        "circuit_version_major=%u\n"
        "circuit_version_minor=%u\n"
        "circuit_version_patch=%u\n"
        "circuit_revision=%u\n"
        "rewrite_chain_id=%s\n",
        hala_quantum_asset_kind_name(normalized.asset_kind),
        hala_quantum_storage_kind_name(normalized.storage_kind),
        hala_quantum_encoding_kind_name(normalized.encoding),
        hala_quantum_interop_format_name(normalized.source_format),
        hala_quantum_interop_format_name(normalized.target_format),
        unit_name,
        hala_quantum_scalar_type_name(normalized.scalar_type),
        normalized.object_family,
        normalized.object_role,
        normalized.asset_id,
        normalized.display_name,
        normalized.workspace_path,
        normalized.producer,
        normalized.scenario_tag,
        normalized.workflow_lanes_csv,
        normalized.workflow_tag,
        normalized.diagnostic_tag,
        (unsigned)normalized.version_trace.schema_version.major,
        (unsigned)normalized.version_trace.schema_version.minor,
        (unsigned)normalized.version_trace.schema_version.patch,
        (unsigned)normalized.version_trace.schema_version.revision,
        (unsigned)normalized.version_trace.payload_version.major,
        (unsigned)normalized.version_trace.payload_version.minor,
        (unsigned)normalized.version_trace.payload_version.patch,
        (unsigned)normalized.version_trace.payload_version.revision,
        (long long)normalized.version_trace.created_at_us,
        (long long)normalized.version_trace.updated_at_us,
        normalized.version_trace.parent_asset_id,
        normalized.version_trace.version_note,
        normalized.circuit_package.package_id,
        normalized.circuit_package.workspace_path,
        normalized.circuit_package.qasm_entry,
        normalized.circuit_package.qir_entry,
        (unsigned)normalized.circuit_package.version.major,
        (unsigned)normalized.circuit_package.version.minor,
        (unsigned)normalized.circuit_package.version.patch,
        (unsigned)normalized.circuit_package.version.revision,
        normalized.circuit_package.rewrite_chain_id);
    if (count < 0 || count >= buffer_size) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    if (written) {
        *written = count;
    }
    return HALA_OK;
}

hala_status_t hala_quantum_metadata_parse_header(const char* header_text,
                                                 hala_quantum_metadata_t* metadata) {
    char* local;
    char* cursor;
    if (!header_text || !metadata) {
        return HALA_ERR_NULL_PTR;
    }
    local = (char*)hala_alloc(strlen(header_text) + 1);
    if (!local) {
        return HALA_ERR_ALLOC;
    }
    strcpy(local, header_text);
    hala_quantum_metadata_init(metadata,
                               HALA_QUANTUM_ASSET_STATE,
                               HALA_QUANTUM_STORAGE_STATE_VECTOR,
                               "",
                               "");
    cursor = local;
    while (*cursor != '\0') {
        char* line = cursor;
        char* eol = strchr(cursor, '\n');
        char* eq;
        char* key;
        char* value;
        if (eol) {
            *eol = '\0';
            cursor = eol + 1;
        } else {
            cursor += strlen(cursor);
        }
        line = hala_quantum_trim(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        eq = strchr(line, '=');
        if (!eq) {
            continue;
        }
        *eq = '\0';
        key = hala_quantum_trim(line);
        value = hala_quantum_trim(eq + 1);
        if (strcmp(key, "asset_kind") == 0) {
            metadata->asset_kind = hala_quantum_asset_kind_from_name(value);
        } else if (strcmp(key, "storage_kind") == 0) {
            metadata->storage_kind = hala_quantum_storage_kind_from_name(value);
        } else if (strcmp(key, "encoding") == 0) {
            metadata->encoding = hala_quantum_encoding_from_name(value);
        } else if (strcmp(key, "source_format") == 0) {
            metadata->source_format = hala_quantum_interop_from_name(value);
        } else if (strcmp(key, "target_format") == 0) {
            metadata->target_format = hala_quantum_interop_from_name(value);
        } else if (strcmp(key, "unit") == 0) {
            metadata->unit_kind = hala_quantum_unit_from_name(value);
        } else if (strcmp(key, "scalar_type") == 0) {
            metadata->scalar_type = hala_quantum_scalar_type_from_name(value);
        } else if (strcmp(key, "object_family") == 0) {
            hala_quantum_copy_string(metadata->object_family,
                                     sizeof(metadata->object_family),
                                     value);
        } else if (strcmp(key, "object_role") == 0) {
            hala_quantum_copy_string(metadata->object_role,
                                     sizeof(metadata->object_role),
                                     value);
        } else if (strcmp(key, "asset_id") == 0) {
            hala_quantum_copy_string(metadata->asset_id, sizeof(metadata->asset_id), value);
        } else if (strcmp(key, "display_name") == 0) {
            hala_quantum_copy_string(metadata->display_name, sizeof(metadata->display_name), value);
        } else if (strcmp(key, "workspace_path") == 0) {
            hala_quantum_copy_string(metadata->workspace_path,
                                     sizeof(metadata->workspace_path),
                                     value);
        } else if (strcmp(key, "producer") == 0) {
            hala_quantum_copy_string(metadata->producer, sizeof(metadata->producer), value);
        } else if (strcmp(key, "scenario_tag") == 0) {
            hala_quantum_copy_string(metadata->scenario_tag,
                                     sizeof(metadata->scenario_tag),
                                     value);
        } else if (strcmp(key, "workflow_lanes") == 0) {
            hala_quantum_copy_string(metadata->workflow_lanes_csv,
                                     sizeof(metadata->workflow_lanes_csv),
                                     value);
        } else if (strcmp(key, "workflow_tag") == 0) {
            hala_quantum_copy_string(metadata->workflow_tag,
                                     sizeof(metadata->workflow_tag),
                                     value);
        } else if (strcmp(key, "diagnostic_tag") == 0) {
            hala_quantum_copy_string(metadata->diagnostic_tag,
                                     sizeof(metadata->diagnostic_tag),
                                     value);
        } else if (strcmp(key, "schema_version_major") == 0) {
            metadata->version_trace.schema_version.major = (uint16_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "schema_version_minor") == 0) {
            metadata->version_trace.schema_version.minor = (uint16_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "schema_version_patch") == 0) {
            metadata->version_trace.schema_version.patch = (uint16_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "schema_revision") == 0) {
            metadata->version_trace.schema_version.revision = (uint32_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "payload_version_major") == 0) {
            metadata->version_trace.payload_version.major = (uint16_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "payload_version_minor") == 0) {
            metadata->version_trace.payload_version.minor = (uint16_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "payload_version_patch") == 0) {
            metadata->version_trace.payload_version.patch = (uint16_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "payload_revision") == 0) {
            metadata->version_trace.payload_version.revision = (uint32_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "created_at_us") == 0) {
            metadata->version_trace.created_at_us = (int64_t)strtoll(value, NULL, 10);
        } else if (strcmp(key, "updated_at_us") == 0) {
            metadata->version_trace.updated_at_us = (int64_t)strtoll(value, NULL, 10);
        } else if (strcmp(key, "parent_asset_id") == 0) {
            hala_quantum_copy_string(metadata->version_trace.parent_asset_id,
                                     sizeof(metadata->version_trace.parent_asset_id),
                                     value);
        } else if (strcmp(key, "version_note") == 0) {
            hala_quantum_copy_string(metadata->version_trace.version_note,
                                     sizeof(metadata->version_trace.version_note),
                                     value);
        } else if (strcmp(key, "circuit_package_id") == 0) {
            hala_quantum_copy_string(metadata->circuit_package.package_id,
                                     sizeof(metadata->circuit_package.package_id),
                                     value);
        } else if (strcmp(key, "circuit_workspace_path") == 0) {
            hala_quantum_copy_string(metadata->circuit_package.workspace_path,
                                     sizeof(metadata->circuit_package.workspace_path),
                                     value);
        } else if (strcmp(key, "qasm_entry") == 0) {
            hala_quantum_copy_string(metadata->circuit_package.qasm_entry,
                                     sizeof(metadata->circuit_package.qasm_entry),
                                     value);
        } else if (strcmp(key, "qir_entry") == 0) {
            hala_quantum_copy_string(metadata->circuit_package.qir_entry,
                                     sizeof(metadata->circuit_package.qir_entry),
                                     value);
        } else if (strcmp(key, "circuit_version_major") == 0) {
            metadata->circuit_package.version.major = (uint16_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "circuit_version_minor") == 0) {
            metadata->circuit_package.version.minor = (uint16_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "circuit_version_patch") == 0) {
            metadata->circuit_package.version.patch = (uint16_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "circuit_revision") == 0) {
            metadata->circuit_package.version.revision = (uint32_t)strtoul(value, NULL, 10);
        } else if (strcmp(key, "rewrite_chain_id") == 0) {
            hala_quantum_copy_string(metadata->circuit_package.rewrite_chain_id,
                                     sizeof(metadata->circuit_package.rewrite_chain_id),
                                     value);
        }
    }
    hala_free(local);
    hala_quantum_fill_metadata_defaults(metadata,
                                        metadata->asset_kind,
                                        metadata->storage_kind);
    return HALA_OK;
}

static hala_quantum_acceptance_gate_t hala_quantum_pick_acceptance(
    const hala_quantum_acceptance_gate_t* configured) {
    hala_quantum_acceptance_gate_t gate = hala_quantum_acceptance_gate_default();
    if (!configured) {
        return gate;
    }
    if (configured->min_state_fidelity > 0.0) gate.min_state_fidelity = configured->min_state_fidelity;
    if (configured->max_norm_error > 0.0) gate.max_norm_error = configured->max_norm_error;
    if (configured->max_trace_error > 0.0) gate.max_trace_error = configured->max_trace_error;
    if (configured->min_sampling_confidence > 0.0) gate.min_sampling_confidence = configured->min_sampling_confidence;
    if (configured->min_dense_qubit_capacity > 0) gate.min_dense_qubit_capacity = configured->min_dense_qubit_capacity;
    if (configured->min_sparse_terms > 0) gate.min_sparse_terms = configured->min_sparse_terms;
    if (configured->min_measurement_shots > 0) gate.min_measurement_shots = configured->min_measurement_shots;
    gate.require_noise_diagnostics = configured->require_noise_diagnostics;
    return gate;
}

static hala_quantum_state_t* hala_quantum_state_allocate(const hala_quantum_state_config_t* config,
                                                         hala_quantum_storage_kind_t kind) {
    hala_quantum_state_t* state;
    state = (hala_quantum_state_t*)hala_quantum_alloc_object(sizeof(*state),
                                                             config->allocator.object_pool);
    if (!state) {
        return NULL;
    }
    state->refcount = 1;
    state->flags = config->flags;
    state->allocator = config->allocator;
    state->metadata = config->metadata;
    hala_quantum_fill_metadata_defaults(&state->metadata, HALA_QUANTUM_ASSET_STATE, kind);
    state->metadata.encoding = hala_quantum_default_encoding(kind);
    if (state->metadata.scalar_type == 0 || (!hala_quantum_is_complex_scalar(state->metadata.scalar_type) &&
        kind != HALA_QUANTUM_STORAGE_STABILIZER)) {
        state->metadata.scalar_type = hala_quantum_default_scalar(kind);
    }
    if (kind == HALA_QUANTUM_STORAGE_STABILIZER &&
        state->metadata.scalar_type != HALA_SCALAR_U8) {
        state->metadata.scalar_type = HALA_SCALAR_U8;
    }
    if (hala_quantum_state_storage_contract_validate_metadata(&state->metadata,
                                                              &state->diagnostics) != HALA_OK) {
        hala_quantum_free_object(state, sizeof(*state), state->allocator.object_pool);
        return NULL;
    }
    state->acceptance = hala_quantum_pick_acceptance(&config->acceptance);
    state->summary.qubit_count = config->qubit_count;
    hala_quantum_set_runtime_diag(&state->diagnostics,
                                  state->metadata.diagnostic_tag,
                                  HALA_OK,
                                  "state allocated");
    return state;
}

static hala_status_t hala_quantum_validate_dense_shape(const hala_quantum_state_t* state,
                                                       int64_t basis_size) {
    const hala_dense_desc_t* desc = &state->storage.dense.descriptor;
    if (state->metadata.storage_kind == HALA_QUANTUM_STORAGE_STATE_VECTOR) {
        return (desc->ndim == 1 && desc->shape[0] == basis_size) ? HALA_OK : HALA_QUANTUM_ERR_STORAGE_MISMATCH;
    }
    if (state->metadata.storage_kind == HALA_QUANTUM_STORAGE_DENSITY_MATRIX) {
        return (desc->ndim == 2 && desc->shape[0] == basis_size && desc->shape[1] == basis_size)
            ? HALA_OK
            : HALA_QUANTUM_ERR_STORAGE_MISMATCH;
    }
    return HALA_QUANTUM_ERR_UNSUPPORTED_STORAGE;
}

static hala_status_t hala_quantum_validate_sparse_terms(const hala_quantum_state_t* state,
                                                        int64_t basis_size,
                                                        hala_quantum_diagnostic_record_t* diag) {
    int64_t i;
    int64_t previous_index = -1;
    double tolerance = state->acceptance.max_norm_error > 0.0
                           ? state->acceptance.max_norm_error
                           : 1.0e-9;
    double tolerance_sq = tolerance * tolerance;
    for (i = 0; i < state->storage.sparse.nnz; ++i) {
        int64_t basis_index = state->storage.sparse.basis_indices[i];
        if (basis_index < 0 || basis_index >= basis_size) {
            if (diag) {
                diag->last_status = HALA_QUANTUM_ERR_OUT_OF_RANGE;
                hala_quantum_copy_string(diag->message,
                                         sizeof(diag->message),
                                         "sparse index out of range");
            }
            return HALA_QUANTUM_ERR_OUT_OF_RANGE;
        }
        if (i > 0 && basis_index <= previous_index) {
            if (diag) {
                diag->last_status = HALA_QUANTUM_ERR_VALIDATION;
                hala_quantum_copy_string(diag->message,
                                         sizeof(diag->message),
                                         basis_index == previous_index
                                             ? "sparse duplicate basis index"
                                             : "sparse basis indices must be strictly increasing");
            }
            return HALA_QUANTUM_ERR_VALIDATION;
        }
        if (hala_quantum_complex_norm_sq(state->storage.sparse.descriptor.values,
                                         state->storage.sparse.descriptor.scalar_type,
                                         i) <= tolerance_sq) {
            if (diag) {
                diag->last_status = HALA_QUANTUM_ERR_VALIDATION;
                hala_quantum_copy_string(diag->message,
                                         sizeof(diag->message),
                                         "sparse zero-amplitude terms are not allowed");
            }
            return HALA_QUANTUM_ERR_VALIDATION;
        }
        previous_index = basis_index;
    }
    return HALA_OK;
}

static hala_status_t hala_quantum_validate_density_matrix_semantics(
    const hala_quantum_state_t* state,
    int64_t basis_size,
    hala_quantum_diagnostic_record_t* diag) {
    const hala_dense_desc_t* desc = &state->storage.dense.descriptor;
    const double tolerance = state->acceptance.max_trace_error > 0.0
                                 ? state->acceptance.max_trace_error
                                 : 1.0e-9;
    int64_t row;
    int64_t col;

    for (row = 0; row < basis_size; ++row) {
        double diagonal_real = 0.0;
        double diagonal_imag = 0.0;

        hala_quantum_complex_load(
            desc->data, desc->scalar_type, row * basis_size + row, &diagonal_real, &diagonal_imag);
        if (fabs(diagonal_imag) > tolerance) {
            if (diag) {
                diag->last_status = HALA_QUANTUM_ERR_VALIDATION;
                hala_quantum_copy_string(diag->message,
                                         sizeof(diag->message),
                                         "density matrix diagonal must stay real");
            }
            return HALA_QUANTUM_ERR_VALIDATION;
        }
        if (diagonal_real < -tolerance) {
            if (diag) {
                diag->last_status = HALA_QUANTUM_ERR_VALIDATION;
                hala_quantum_copy_string(diag->message,
                                         sizeof(diag->message),
                                         "density matrix diagonal must stay nonnegative");
            }
            return HALA_QUANTUM_ERR_VALIDATION;
        }
        for (col = row + 1; col < basis_size; ++col) {
            double forward_real = 0.0;
            double forward_imag = 0.0;
            double backward_real = 0.0;
            double backward_imag = 0.0;

            hala_quantum_complex_load(desc->data,
                                      desc->scalar_type,
                                      row * basis_size + col,
                                      &forward_real,
                                      &forward_imag);
            hala_quantum_complex_load(desc->data,
                                      desc->scalar_type,
                                      col * basis_size + row,
                                      &backward_real,
                                      &backward_imag);
            if (fabs(forward_real - backward_real) > tolerance ||
                fabs(forward_imag + backward_imag) > tolerance) {
                if (diag) {
                    diag->last_status = HALA_QUANTUM_ERR_VALIDATION;
                    hala_quantum_copy_string(diag->message,
                                             sizeof(diag->message),
                                             "density matrix must stay Hermitian");
                }
                return HALA_QUANTUM_ERR_VALIDATION;
            }
        }
    }

    return HALA_OK;
}

static hala_status_t hala_quantum_fill_state_summary(const hala_quantum_state_t* state,
                                                     hala_quantum_state_summary_t* summary,
                                                     hala_quantum_diagnostic_record_t* diag) {
    int64_t basis_size = 0;
    int64_t i;
    hala_status_t status;
    memset(summary, 0, sizeof(*summary));
    summary->qubit_count = state->summary.qubit_count;
    status = hala_quantum_basis_size(state->summary.qubit_count, &basis_size);
    if (status != HALA_OK) {
        return status;
    }
    summary->basis_size = basis_size;
    switch (state->metadata.storage_kind) {
        case HALA_QUANTUM_STORAGE_STATE_VECTOR: {
            const hala_dense_desc_t* desc = &state->storage.dense.descriptor;
            summary->logical_terms = desc->numel;
            summary->storage_bytes = (uint64_t)(desc->numel * (int64_t)desc->elem_size);
            summary->trace_real = 1.0;
            summary->purity_hint = 1.0;
            for (i = 0; i < desc->numel; ++i) {
                summary->norm_l2_sq += hala_quantum_complex_norm_sq(desc->data,
                                                                    desc->scalar_type,
                                                                    i);
            }
            break;
        }
        case HALA_QUANTUM_STORAGE_DENSITY_MATRIX: {
            const hala_dense_desc_t* desc = &state->storage.dense.descriptor;
            int64_t stride = summary->basis_size;
            summary->logical_terms = desc->numel;
            summary->storage_bytes = (uint64_t)(desc->numel * (int64_t)desc->elem_size);
            for (i = 0; i < desc->numel; ++i) {
                summary->norm_l2_sq += hala_quantum_complex_norm_sq(desc->data,
                                                                    desc->scalar_type,
                                                                    i);
            }
            for (i = 0; i < summary->basis_size; ++i) {
                summary->trace_real += hala_quantum_complex_real(desc->data,
                                                                 desc->scalar_type,
                                                                 i * stride + i);
            }
            summary->purity_hint = summary->norm_l2_sq;
            break;
        }
        case HALA_QUANTUM_STORAGE_STABILIZER:
            summary->logical_terms = state->storage.stabilizer.generator_count;
            summary->storage_bytes =
                (uint64_t)state->storage.stabilizer.generator_count *
                (uint64_t)(2 * state->storage.stabilizer.word_count_per_generator * (int32_t)sizeof(uint64_t) +
                           (int32_t)sizeof(uint8_t));
            summary->norm_l2_sq = 1.0;
            summary->trace_real = 1.0;
            summary->purity_hint = 1.0;
            break;
        case HALA_QUANTUM_STORAGE_SPARSE_STATE: {
            const hala_quantum_sparse_storage_t* sparse = &state->storage.sparse;
            summary->logical_terms = sparse->nnz;
            summary->storage_bytes =
                (uint64_t)sparse->nnz *
                (uint64_t)(sparse->descriptor.elem_size + 2 * sparse->descriptor.index_size);
            summary->trace_real = 1.0;
            summary->purity_hint = 1.0;
            for (i = 0; i < sparse->nnz; ++i) {
                summary->norm_l2_sq += hala_quantum_complex_norm_sq(sparse->descriptor.values,
                                                                    sparse->descriptor.scalar_type,
                                                                    i);
            }
            break;
        }
        default:
            return HALA_QUANTUM_ERR_UNSUPPORTED_STORAGE;
    }
    if (diag) {
        diag->norm_error = state->metadata.storage_kind == HALA_QUANTUM_STORAGE_DENSITY_MATRIX
                               ? 0.0
                               : fabs(summary->norm_l2_sq - 1.0);
        diag->trace_error = state->metadata.storage_kind == HALA_QUANTUM_STORAGE_DENSITY_MATRIX
                                ? fabs(summary->trace_real - 1.0)
                                : 0.0;
    }
    return HALA_OK;
}

static hala_status_t hala_quantum_check_acceptance(const hala_quantum_state_t* state,
                                                   const hala_quantum_state_summary_t* summary,
                                                   hala_quantum_diagnostic_record_t* diag) {
    const int enforce_scale_floor =
        (state->flags & HALA_QUANTUM_STATE_FLAG_ACCEPTANCE_LOCKED) != 0u;
    const int check_norm = state->metadata.storage_kind != HALA_QUANTUM_STORAGE_DENSITY_MATRIX;
    const int check_trace = state->metadata.storage_kind == HALA_QUANTUM_STORAGE_DENSITY_MATRIX;
    const int check_fidelity =
        state->metadata.storage_kind == HALA_QUANTUM_STORAGE_STATE_VECTOR ||
        state->metadata.storage_kind == HALA_QUANTUM_STORAGE_STABILIZER ||
        state->metadata.storage_kind == HALA_QUANTUM_STORAGE_SPARSE_STATE;
    const double norm_error = fabs(summary->norm_l2_sq - 1.0);
    const double trace_error = fabs(summary->trace_real - 1.0);
    double effective_fidelity =
        1.0 - (check_trace ? trace_error : norm_error);
    if (effective_fidelity < 0.0) {
        effective_fidelity = 0.0;
    }
    if (enforce_scale_floor &&
        state->metadata.storage_kind != HALA_QUANTUM_STORAGE_SPARSE_STATE &&
        summary->qubit_count < state->acceptance.min_dense_qubit_capacity) {
        if (diag) {
            diag->last_status = HALA_QUANTUM_ERR_VALIDATION;
            hala_quantum_copy_string(diag->message,
                                     sizeof(diag->message),
                                     "dense capacity below frozen threshold");
        }
        return HALA_QUANTUM_ERR_VALIDATION;
    }
    if (enforce_scale_floor &&
        state->metadata.storage_kind == HALA_QUANTUM_STORAGE_SPARSE_STATE &&
        summary->logical_terms < state->acceptance.min_sparse_terms) {
        if (diag) {
            diag->last_status = HALA_QUANTUM_ERR_VALIDATION;
            hala_quantum_copy_string(diag->message,
                                     sizeof(diag->message),
                                     "sparse support below frozen threshold");
        }
        return HALA_QUANTUM_ERR_VALIDATION;
    }
    if ((check_norm && norm_error > state->acceptance.max_norm_error) ||
        (check_trace && trace_error > state->acceptance.max_trace_error) ||
        (check_fidelity && effective_fidelity < state->acceptance.min_state_fidelity)) {
        if (diag) {
            diag->last_status = HALA_QUANTUM_ERR_VALIDATION;
            hala_quantum_copy_string(diag->message, sizeof(diag->message), "acceptance gate failed");
        }
        return HALA_QUANTUM_ERR_VALIDATION;
    }
    return HALA_OK;
}

hala_quantum_state_t* hala_quantum_state_vector_create(const hala_quantum_state_config_t* config,
                                                       const void* amplitudes,
                                                       int64_t amplitude_count) {
    hala_quantum_state_t* state;
    int64_t basis_size = 0;
    int64_t shape[1];
    size_t bytes;
    if (!config || hala_quantum_basis_size(config->qubit_count, &basis_size) != HALA_OK ||
        amplitude_count != basis_size) {
        return NULL;
    }
    state = hala_quantum_state_allocate(config, HALA_QUANTUM_STORAGE_STATE_VECTOR);
    if (!state) {
        return NULL;
    }
    bytes = (size_t)amplitude_count * hala_quantum_scalar_size(state->metadata.scalar_type);
    state->storage.dense.descriptor.data = hala_quantum_alloc_bytes(bytes, state->allocator.arena);
    if (!state->storage.dense.descriptor.data) {
        hala_quantum_state_release(state);
        return NULL;
    }
    if (amplitudes) {
        memcpy(state->storage.dense.descriptor.data, amplitudes, bytes);
    }
    shape[0] = basis_size;
    hala_quantum_dense_desc_init(&state->storage.dense.descriptor,
                                 state->storage.dense.descriptor.data,
                                 state->metadata.scalar_type,
                                 1,
                                 shape);
    hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &state->summary, &state->diagnostics);
    return state;
}

hala_quantum_state_t* hala_quantum_density_matrix_create(const hala_quantum_state_config_t* config,
                                                         const void* matrix_data,
                                                         int64_t rows,
                                                         int64_t cols) {
    hala_quantum_state_t* state;
    int64_t basis_size = 0;
    int64_t shape[2];
    size_t bytes;
    if (!config || hala_quantum_basis_size(config->qubit_count, &basis_size) != HALA_OK ||
        rows != basis_size || cols != basis_size) {
        return NULL;
    }
    state = hala_quantum_state_allocate(config, HALA_QUANTUM_STORAGE_DENSITY_MATRIX);
    if (!state) {
        return NULL;
    }
    bytes = (size_t)(rows * cols) * hala_quantum_scalar_size(state->metadata.scalar_type);
    state->storage.dense.descriptor.data = hala_quantum_alloc_bytes(bytes, state->allocator.arena);
    if (!state->storage.dense.descriptor.data) {
        hala_quantum_state_release(state);
        return NULL;
    }
    if (matrix_data) {
        memcpy(state->storage.dense.descriptor.data, matrix_data, bytes);
    }
    shape[0] = rows;
    shape[1] = cols;
    hala_quantum_dense_desc_init(&state->storage.dense.descriptor,
                                 state->storage.dense.descriptor.data,
                                 state->metadata.scalar_type,
                                 2,
                                 shape);
    hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &state->summary, &state->diagnostics);
    return state;
}

hala_quantum_state_t* hala_quantum_stabilizer_state_create(const hala_quantum_state_config_t* config,
                                                           int32_t generator_count,
                                                           const uint64_t* x_words,
                                                           const uint64_t* z_words,
                                                           const uint8_t* phases,
                                                           int32_t word_count_per_generator) {
    hala_quantum_state_t* state;
    int32_t expected_words;
    size_t word_bytes;
    size_t phase_bytes;
    if (!config || generator_count < 0) {
        return NULL;
    }
    expected_words = hala_quantum_stabilizer_word_count(config->qubit_count);
    if (word_count_per_generator != expected_words || generator_count > config->qubit_count) {
        return NULL;
    }
    state = hala_quantum_state_allocate(config, HALA_QUANTUM_STORAGE_STABILIZER);
    if (!state) {
        return NULL;
    }
    word_bytes = (size_t)generator_count * (size_t)word_count_per_generator * sizeof(uint64_t);
    phase_bytes = (size_t)generator_count * sizeof(uint8_t);
    state->storage.stabilizer.generator_count = generator_count;
    state->storage.stabilizer.word_count_per_generator = word_count_per_generator;
    state->storage.stabilizer.x_words = (uint64_t*)hala_quantum_alloc_bytes(word_bytes, state->allocator.arena);
    state->storage.stabilizer.z_words = (uint64_t*)hala_quantum_alloc_bytes(word_bytes, state->allocator.arena);
    state->storage.stabilizer.phases = (uint8_t*)hala_quantum_alloc_bytes(phase_bytes, state->allocator.arena);
    if (!state->storage.stabilizer.x_words ||
        !state->storage.stabilizer.z_words ||
        !state->storage.stabilizer.phases) {
        hala_quantum_state_release(state);
        return NULL;
    }
    if (x_words) memcpy(state->storage.stabilizer.x_words, x_words, word_bytes);
    if (z_words) memcpy(state->storage.stabilizer.z_words, z_words, word_bytes);
    if (phases) memcpy(state->storage.stabilizer.phases, phases, phase_bytes);
    hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &state->summary, &state->diagnostics);
    return state;
}

hala_quantum_state_t* hala_quantum_sparse_state_create(const hala_quantum_state_config_t* config,
                                                       const int64_t* basis_indices,
                                                       const void* amplitudes,
                                                       int64_t nnz) {
    hala_quantum_state_t* state;
    int64_t basis_size = 0;
    int64_t i;
    size_t value_bytes;
    size_t index_bytes;
    if (!config || nnz < 0 || hala_quantum_basis_size(config->qubit_count, &basis_size) != HALA_OK ||
        nnz > basis_size) {
        return NULL;
    }
    state = hala_quantum_state_allocate(config, HALA_QUANTUM_STORAGE_SPARSE_STATE);
    if (!state) {
        return NULL;
    }
    value_bytes = (size_t)nnz * hala_quantum_scalar_size(state->metadata.scalar_type);
    index_bytes = (size_t)nnz * sizeof(int64_t);
    state->storage.sparse.nnz = nnz;
    state->storage.sparse.basis_indices = (int64_t*)hala_quantum_alloc_bytes(index_bytes, state->allocator.arena);
    state->storage.sparse.column_indices = (int64_t*)hala_quantum_alloc_bytes(index_bytes, state->allocator.arena);
    state->storage.sparse.descriptor.values = hala_quantum_alloc_bytes(value_bytes, state->allocator.arena);
    if (!state->storage.sparse.basis_indices ||
        !state->storage.sparse.column_indices ||
        !state->storage.sparse.descriptor.values) {
        hala_quantum_state_release(state);
        return NULL;
    }
    if (basis_indices) memcpy(state->storage.sparse.basis_indices, basis_indices, index_bytes);
    if (amplitudes) memcpy(state->storage.sparse.descriptor.values, amplitudes, value_bytes);
    for (i = 0; i < nnz; ++i) state->storage.sparse.column_indices[i] = 0;
    hala_quantum_sparse_desc_init(&state->storage.sparse.descriptor,
                                  state->storage.sparse.descriptor.values,
                                  state->storage.sparse.basis_indices,
                                  state->storage.sparse.column_indices,
                                  state->metadata.scalar_type,
                                  basis_size,
                                  nnz);
    hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &state->summary, &state->diagnostics);
    return state;
}

void hala_quantum_state_retain(hala_quantum_state_t* state) {
    if (state) {
        HALA_ATOMIC_INC((int32_t*)&state->refcount);
    }
}

void hala_quantum_state_release(hala_quantum_state_t* state) {
    if (!state) {
        return;
    }
    if (HALA_ATOMIC_DEC((int32_t*)&state->refcount) != 0) {
        return;
    }
    if (state->metadata.storage_kind == HALA_QUANTUM_STORAGE_STATE_VECTOR ||
        state->metadata.storage_kind == HALA_QUANTUM_STORAGE_DENSITY_MATRIX) {
        hala_quantum_free_bytes(state->storage.dense.descriptor.data, state->allocator.arena);
    } else if (state->metadata.storage_kind == HALA_QUANTUM_STORAGE_STABILIZER) {
        hala_quantum_free_bytes(state->storage.stabilizer.phases, state->allocator.arena);
        hala_quantum_free_bytes(state->storage.stabilizer.x_words, state->allocator.arena);
        hala_quantum_free_bytes(state->storage.stabilizer.z_words, state->allocator.arena);
    } else if (state->metadata.storage_kind == HALA_QUANTUM_STORAGE_SPARSE_STATE) {
        hala_quantum_free_bytes(state->storage.sparse.basis_indices, state->allocator.arena);
        hala_quantum_free_bytes(state->storage.sparse.column_indices, state->allocator.arena);
        hala_quantum_free_bytes(state->storage.sparse.descriptor.values, state->allocator.arena);
    }
    hala_quantum_free_object(state, sizeof(*state), state->allocator.object_pool);
}

hala_status_t hala_quantum_state_get_dense_desc(const hala_quantum_state_t* state,
                                                hala_dense_desc_t* out_desc) {
    if (!state || !out_desc) {
        return HALA_ERR_NULL_PTR;
    }
    if (state->metadata.storage_kind != HALA_QUANTUM_STORAGE_STATE_VECTOR &&
        state->metadata.storage_kind != HALA_QUANTUM_STORAGE_DENSITY_MATRIX) {
        return HALA_QUANTUM_ERR_STORAGE_MISMATCH;
    }
    *out_desc = state->storage.dense.descriptor;
    return HALA_OK;
}

hala_status_t hala_quantum_state_get_sparse_desc(const hala_quantum_state_t* state,
                                                 hala_sparse_desc_t* out_desc) {
    if (!state || !out_desc) {
        return HALA_ERR_NULL_PTR;
    }
    if (state->metadata.storage_kind != HALA_QUANTUM_STORAGE_SPARSE_STATE) {
        return HALA_QUANTUM_ERR_STORAGE_MISMATCH;
    }
    *out_desc = state->storage.sparse.descriptor;
    return HALA_OK;
}

hala_status_t hala_quantum_state_validate(const hala_quantum_state_t* state,
                                          uint32_t validation_flags,
                                          hala_quantum_state_summary_t* out_summary,
                                          hala_quantum_diagnostic_record_t* out_diagnostics) {
    hala_quantum_state_summary_t summary;
    hala_quantum_diagnostic_record_t diag;
    int64_t basis_size = 0;
    hala_status_t status;
    if (!state) {
        return HALA_ERR_NULL_PTR;
    }
    hala_quantum_set_runtime_diag(&diag, state->metadata.diagnostic_tag, HALA_OK, "state validated");
    status = hala_quantum_basis_size(state->summary.qubit_count, &basis_size);
    if (status != HALA_OK) {
        diag.last_status = status;
        if (out_diagnostics) *out_diagnostics = diag;
        return status;
    }
    if ((validation_flags & HALA_QUANTUM_VALIDATE_SHAPE) &&
        (state->metadata.storage_kind == HALA_QUANTUM_STORAGE_STATE_VECTOR ||
         state->metadata.storage_kind == HALA_QUANTUM_STORAGE_DENSITY_MATRIX)) {
        status = hala_quantum_validate_dense_shape(state, basis_size);
        if (status != HALA_OK) {
            diag.last_status = status;
            hala_quantum_copy_string(diag.message, sizeof(diag.message), "dense shape mismatch");
            if (out_diagnostics) *out_diagnostics = diag;
            return status;
        }
    }
    if ((validation_flags & HALA_QUANTUM_VALIDATE_SHAPE) &&
        state->metadata.storage_kind == HALA_QUANTUM_STORAGE_STABILIZER &&
        (state->storage.stabilizer.generator_count > state->summary.qubit_count ||
         state->storage.stabilizer.word_count_per_generator !=
             hala_quantum_stabilizer_word_count(state->summary.qubit_count))) {
        diag.last_status = HALA_QUANTUM_ERR_STORAGE_MISMATCH;
        hala_quantum_copy_string(diag.message, sizeof(diag.message), "stabilizer layout mismatch");
        if (out_diagnostics) *out_diagnostics = diag;
        return HALA_QUANTUM_ERR_STORAGE_MISMATCH;
    }
    if ((validation_flags & HALA_QUANTUM_VALIDATE_INDEX_RANGE) &&
        state->metadata.storage_kind == HALA_QUANTUM_STORAGE_SPARSE_STATE) {
        status = hala_quantum_validate_sparse_terms(state, basis_size, &diag);
        if (status != HALA_OK) {
            if (out_diagnostics) *out_diagnostics = diag;
            return status;
        }
    }
    status = hala_quantum_fill_state_summary(state, &summary, &diag);
    if (status != HALA_OK) {
        if (out_diagnostics) *out_diagnostics = diag;
        return status;
    }
    if ((validation_flags & HALA_QUANTUM_VALIDATE_TRACE) &&
        state->metadata.storage_kind == HALA_QUANTUM_STORAGE_DENSITY_MATRIX) {
        status = hala_quantum_validate_density_matrix_semantics(state, basis_size, &diag);
        if (status != HALA_OK) {
            if (out_summary) *out_summary = summary;
            if (out_diagnostics) *out_diagnostics = diag;
            return status;
        }
    }
    if (!(validation_flags & HALA_QUANTUM_VALIDATE_NORMALIZATION)) diag.norm_error = 0.0;
    if (!(validation_flags & HALA_QUANTUM_VALIDATE_TRACE)) diag.trace_error = 0.0;
    if (validation_flags & HALA_QUANTUM_VALIDATE_ACCEPTANCE) {
        status = hala_quantum_check_acceptance(state, &summary, &diag);
    } else {
        status = HALA_OK;
    }
    if (out_summary) *out_summary = summary;
    if (out_diagnostics) *out_diagnostics = diag;
    return status;
}

static hala_status_t hala_quantum_density_matrix_apply_kraus_operators(
    hala_quantum_state_t* state,
    const int32_t* target_qubits,
    int32_t target_count,
    const hala_complex128_t* operators,
    int32_t operator_count,
    int64_t matrix_order,
    hala_quantum_noise_propagation_report_t* report) {
    hala_complex128_t* temp = NULL;
    hala_complex128_t* dst = NULL;
    hala_complex128_t* lane_in = NULL;
    hala_complex128_t* lane_out = NULL;
    uint64_t target_mask_union = 0u;
    uint64_t basis_size_u64;
    uint64_t matrix_order_u64;
    uint64_t matrix_numel_u64;
    int64_t basis_size = 0;
    size_t matrix_bytes;
    size_t lane_bytes;
    int32_t op_index;
    hala_status_t status;
    if (!state || !target_qubits || !operators || operator_count <= 0 || matrix_order <= 0 ||
        !report) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_quantum_basis_size(state->summary.qubit_count, &basis_size);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_validate_target_qubits(
        state->summary.qubit_count,
        target_qubits,
        target_count,
        &target_mask_union);
    if (status != HALA_OK) {
        return status;
    }

    basis_size_u64 = (uint64_t)basis_size;
    matrix_order_u64 = (uint64_t)matrix_order;
    if (basis_size_u64 > UINT64_MAX / basis_size_u64) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    matrix_numel_u64 = basis_size_u64 * basis_size_u64;
    if (matrix_numel_u64 > (uint64_t)(SIZE_MAX / sizeof(*temp)) ||
        matrix_order_u64 > (uint64_t)(SIZE_MAX / sizeof(*lane_in))) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }

    matrix_bytes = (size_t)matrix_numel_u64 * sizeof(*temp);
    lane_bytes = (size_t)matrix_order_u64 * sizeof(*lane_in);
    temp = (hala_complex128_t*)hala_quantum_alloc_bytes(matrix_bytes, NULL);
    dst = (hala_complex128_t*)hala_quantum_alloc_bytes(matrix_bytes, NULL);
    lane_in = (hala_complex128_t*)hala_quantum_alloc_bytes(lane_bytes, NULL);
    lane_out = (hala_complex128_t*)hala_quantum_alloc_bytes(lane_bytes, NULL);
    if (!temp || !dst || !lane_in || !lane_out) {
        status = HALA_ERR_OUT_OF_MEMORY;
        goto cleanup;
    }

    memset(dst, 0, matrix_bytes);
    for (op_index = 0; op_index < operator_count; ++op_index) {
        const hala_complex128_t* op =
            operators + (size_t)op_index * (size_t)(matrix_order_u64 * matrix_order_u64);
        uint64_t column_index;
        uint64_t row_index;
        for (column_index = 0u; column_index < basis_size_u64; ++column_index) {
            uint64_t base_index;
            for (base_index = 0u; base_index < basis_size_u64; ++base_index) {
                uint64_t lane;
                if ((base_index & target_mask_union) != 0u) {
                    continue;
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t dense_index =
                        hala_quantum_lane_index(base_index, target_qubits, target_count, lane) *
                            basis_size_u64 +
                        column_index;
                    hala_quantum_complex_load(state->storage.dense.descriptor.data,
                                              state->metadata.scalar_type,
                                              (int64_t)dense_index,
                                              &lane_in[lane].real,
                                              &lane_in[lane].imag);
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t inner;
                    double acc_real = 0.0;
                    double acc_imag = 0.0;
                    for (inner = 0u; inner < matrix_order_u64; ++inner) {
                        hala_quantum_complex_accumulate(
                            &acc_real,
                            &acc_imag,
                            op[lane * matrix_order_u64 + inner].real,
                            op[lane * matrix_order_u64 + inner].imag,
                            lane_in[inner].real,
                            lane_in[inner].imag);
                        report->multiply_accumulate_count += 1;
                    }
                    lane_out[lane].real = acc_real;
                    lane_out[lane].imag = acc_imag;
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t dense_index =
                        hala_quantum_lane_index(base_index, target_qubits, target_count, lane) *
                            basis_size_u64 +
                        column_index;
                    temp[dense_index] = lane_out[lane];
                }
                report->updated_group_count += 1;
            }
        }
        for (row_index = 0u; row_index < basis_size_u64; ++row_index) {
            uint64_t base_index;
            for (base_index = 0u; base_index < basis_size_u64; ++base_index) {
                uint64_t lane;
                if ((base_index & target_mask_union) != 0u) {
                    continue;
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t dense_index =
                        row_index * basis_size_u64 +
                        hala_quantum_lane_index(base_index, target_qubits, target_count, lane);
                    lane_in[lane] = temp[dense_index];
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t inner;
                    double acc_real = 0.0;
                    double acc_imag = 0.0;
                    for (inner = 0u; inner < matrix_order_u64; ++inner) {
                        hala_quantum_complex_accumulate(
                            &acc_real,
                            &acc_imag,
                            lane_in[inner].real,
                            lane_in[inner].imag,
                            op[lane * matrix_order_u64 + inner].real,
                            -op[lane * matrix_order_u64 + inner].imag);
                        report->multiply_accumulate_count += 1;
                    }
                    lane_out[lane].real = acc_real;
                    lane_out[lane].imag = acc_imag;
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t dense_index =
                        row_index * basis_size_u64 +
                        hala_quantum_lane_index(base_index, target_qubits, target_count, lane);
                    dst[dense_index].real += lane_out[lane].real;
                    dst[dense_index].imag += lane_out[lane].imag;
                }
                report->updated_group_count += 1;
            }
        }
    }

    for (matrix_numel_u64 = 0u; matrix_numel_u64 < basis_size_u64 * basis_size_u64;
         ++matrix_numel_u64) {
        hala_quantum_complex_store(state->storage.dense.descriptor.data,
                                   state->metadata.scalar_type,
                                   (int64_t)matrix_numel_u64,
                                   dst[matrix_numel_u64].real,
                                   dst[matrix_numel_u64].imag);
    }

    status = HALA_OK;

cleanup:
    hala_quantum_free_bytes(temp, NULL);
    hala_quantum_free_bytes(dst, NULL);
    hala_quantum_free_bytes(lane_in, NULL);
    hala_quantum_free_bytes(lane_out, NULL);
    return status;
}

hala_status_t hala_quantum_state_apply_dense_gate(
    hala_quantum_state_t* state,
    const int32_t* target_qubits,
    int32_t target_count,
    const void* matrix_data,
    hala_scalar_type_t matrix_scalar_type,
    int64_t matrix_numel,
    const char* rewrite_stage_id,
    hala_quantum_gate_update_report_t* out_report) {
    hala_quantum_gate_update_report_t report;
    hala_quantum_state_summary_t before_summary;
    hala_quantum_state_summary_t after_summary;
    hala_quantum_diagnostic_record_t diag;
    hala_complex128_t* gate = NULL;
    hala_complex128_t* lane_in = NULL;
    hala_complex128_t* lane_out = NULL;
    uint64_t target_mask_union = 0u;
    uint64_t matrix_order_u64;
    int64_t basis_size = 0;
    size_t gate_bytes;
    size_t lane_bytes;
    int64_t i;
    hala_status_t status;
    memset(&report, 0, sizeof(report));
    if (!state || !matrix_data || !out_report) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_quantum_is_complex_scalar(matrix_scalar_type) ||
        !hala_quantum_is_complex_scalar(state->metadata.scalar_type)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (state->metadata.storage_kind != HALA_QUANTUM_STORAGE_STATE_VECTOR &&
        state->metadata.storage_kind != HALA_QUANTUM_STORAGE_DENSITY_MATRIX) {
        return HALA_QUANTUM_ERR_STORAGE_MISMATCH;
    }
    if (target_count <= 0 || target_count >= 31) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_quantum_validate_target_qubits(state->summary.qubit_count,
                                                 target_qubits,
                                                 target_count,
                                                 &target_mask_union);
    if (status != HALA_OK) {
        return status;
    }
    matrix_order_u64 = 1ull << target_count;
    if ((uint64_t)matrix_numel != matrix_order_u64 * matrix_order_u64) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_quantum_basis_size(state->summary.qubit_count, &basis_size);
    if (status != HALA_OK) {
        return status;
    }
    if ((int64_t)matrix_order_u64 > basis_size) {
        return HALA_QUANTUM_ERR_OUT_OF_RANGE;
    }
    if ((uint64_t)matrix_numel > ((uint64_t)SIZE_MAX / sizeof(hala_complex128_t)) ||
        matrix_order_u64 > ((uint64_t)SIZE_MAX / sizeof(hala_complex128_t))) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    gate_bytes = (size_t)matrix_numel * sizeof(hala_complex128_t);
    lane_bytes = (size_t)matrix_order_u64 * sizeof(hala_complex128_t);
    gate = (hala_complex128_t*)hala_quantum_alloc_bytes(gate_bytes, NULL);
    lane_in = (hala_complex128_t*)hala_quantum_alloc_bytes(lane_bytes, NULL);
    lane_out = (hala_complex128_t*)hala_quantum_alloc_bytes(lane_bytes, NULL);
    if (!gate || !lane_in || !lane_out) {
        status = HALA_ERR_OUT_OF_MEMORY;
        goto cleanup;
    }
    for (i = 0; i < matrix_numel; ++i) {
        hala_quantum_complex_load(matrix_data,
                                  matrix_scalar_type,
                                  i,
                                  &gate[i].real,
                                  &gate[i].imag);
    }
    status = hala_quantum_fill_state_summary(state, &before_summary, NULL);
    if (status != HALA_OK) {
        goto cleanup;
    }

    report.status = HALA_OK;
    report.target_count = target_count;
    report.used_fallback = 1;
    report.basis_size = basis_size;
    report.matrix_order = (int64_t)matrix_order_u64;
    report.gate_application_count = 1;
    report.input_norm_l2_sq = before_summary.norm_l2_sq;
    report.input_trace_real = before_summary.trace_real;
    hala_quantum_copy_string(report.diagnostic_tag,
                             sizeof(report.diagnostic_tag),
                             state->metadata.diagnostic_tag);
    hala_quantum_copy_string(report.rewrite_stage_id,
                             sizeof(report.rewrite_stage_id),
                             rewrite_stage_id);

    if (state->metadata.storage_kind == HALA_QUANTUM_STORAGE_STATE_VECTOR) {
        uint64_t base_index;
        for (base_index = 0u; base_index < (uint64_t)basis_size; ++base_index) {
            uint64_t lane;
            if ((base_index & target_mask_union) != 0u) {
                continue;
            }
            for (lane = 0u; lane < matrix_order_u64; ++lane) {
                uint64_t index =
                    hala_quantum_lane_index(base_index, target_qubits, target_count, lane);
                hala_quantum_complex_load(state->storage.dense.descriptor.data,
                                          state->metadata.scalar_type,
                                          (int64_t)index,
                                          &lane_in[lane].real,
                                          &lane_in[lane].imag);
            }
            for (lane = 0u; lane < matrix_order_u64; ++lane) {
                uint64_t inner;
                double acc_real = 0.0;
                double acc_imag = 0.0;
                for (inner = 0u; inner < matrix_order_u64; ++inner) {
                    hala_quantum_complex_accumulate(&acc_real,
                                                    &acc_imag,
                                                    gate[lane * matrix_order_u64 + inner].real,
                                                    gate[lane * matrix_order_u64 + inner].imag,
                                                    lane_in[inner].real,
                                                    lane_in[inner].imag);
                    report.multiply_accumulate_count += 1;
                }
                lane_out[lane].real = acc_real;
                lane_out[lane].imag = acc_imag;
            }
            for (lane = 0u; lane < matrix_order_u64; ++lane) {
                uint64_t index =
                    hala_quantum_lane_index(base_index, target_qubits, target_count, lane);
                hala_quantum_complex_store(state->storage.dense.descriptor.data,
                                           state->metadata.scalar_type,
                                           (int64_t)index,
                                           lane_out[lane].real,
                                           lane_out[lane].imag);
            }
            report.updated_group_count += 1;
        }
    } else {
        uint64_t stride = (uint64_t)basis_size;
        uint64_t column_index;
        uint64_t row_index;
        for (column_index = 0u; column_index < (uint64_t)basis_size; ++column_index) {
            uint64_t base_index;
            for (base_index = 0u; base_index < (uint64_t)basis_size; ++base_index) {
                uint64_t lane;
                if ((base_index & target_mask_union) != 0u) {
                    continue;
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t dense_index =
                        hala_quantum_lane_index(base_index, target_qubits, target_count, lane) *
                            stride +
                        column_index;
                    hala_quantum_complex_load(state->storage.dense.descriptor.data,
                                              state->metadata.scalar_type,
                                              (int64_t)dense_index,
                                              &lane_in[lane].real,
                                              &lane_in[lane].imag);
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t inner;
                    double acc_real = 0.0;
                    double acc_imag = 0.0;
                    for (inner = 0u; inner < matrix_order_u64; ++inner) {
                        hala_quantum_complex_accumulate(&acc_real,
                                                        &acc_imag,
                                                        gate[lane * matrix_order_u64 + inner].real,
                                                        gate[lane * matrix_order_u64 + inner].imag,
                                                        lane_in[inner].real,
                                                        lane_in[inner].imag);
                        report.multiply_accumulate_count += 1;
                    }
                    lane_out[lane].real = acc_real;
                    lane_out[lane].imag = acc_imag;
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t dense_index =
                        hala_quantum_lane_index(base_index, target_qubits, target_count, lane) *
                            stride +
                        column_index;
                    hala_quantum_complex_store(state->storage.dense.descriptor.data,
                                               state->metadata.scalar_type,
                                               (int64_t)dense_index,
                                               lane_out[lane].real,
                                               lane_out[lane].imag);
                }
                report.updated_group_count += 1;
            }
        }
        for (row_index = 0u; row_index < (uint64_t)basis_size; ++row_index) {
            uint64_t base_index;
            for (base_index = 0u; base_index < (uint64_t)basis_size; ++base_index) {
                uint64_t lane;
                if ((base_index & target_mask_union) != 0u) {
                    continue;
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t dense_index =
                        row_index * stride +
                        hala_quantum_lane_index(base_index, target_qubits, target_count, lane);
                    hala_quantum_complex_load(state->storage.dense.descriptor.data,
                                              state->metadata.scalar_type,
                                              (int64_t)dense_index,
                                              &lane_in[lane].real,
                                              &lane_in[lane].imag);
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t inner;
                    double acc_real = 0.0;
                    double acc_imag = 0.0;
                    for (inner = 0u; inner < matrix_order_u64; ++inner) {
                        hala_quantum_complex_accumulate(&acc_real,
                                                        &acc_imag,
                                                        lane_in[inner].real,
                                                        lane_in[inner].imag,
                                                        gate[lane * matrix_order_u64 + inner].real,
                                                        -gate[lane * matrix_order_u64 + inner].imag);
                        report.multiply_accumulate_count += 1;
                    }
                    lane_out[lane].real = acc_real;
                    lane_out[lane].imag = acc_imag;
                }
                for (lane = 0u; lane < matrix_order_u64; ++lane) {
                    uint64_t dense_index =
                        row_index * stride +
                        hala_quantum_lane_index(base_index, target_qubits, target_count, lane);
                    hala_quantum_complex_store(state->storage.dense.descriptor.data,
                                               state->metadata.scalar_type,
                                               (int64_t)dense_index,
                                               lane_out[lane].real,
                                               lane_out[lane].imag);
                }
                report.updated_group_count += 1;
            }
        }
    }

    status = hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &after_summary, &diag);
    state->summary = after_summary;
    state->diagnostics = diag;
    report.status = status;
    report.output_norm_l2_sq = after_summary.norm_l2_sq;
    report.output_trace_real = after_summary.trace_real;
    report.fidelity_hint =
        hala_quantum_fidelity_hint(after_summary.norm_l2_sq,
                                   after_summary.trace_real,
                                   state->metadata.storage_kind ==
                                       HALA_QUANTUM_STORAGE_DENSITY_MATRIX);
    if (status == HALA_OK) {
        hala_quantum_copy_string(report.message,
                                 sizeof(report.message),
                                 "dense gate update applied");
        hala_quantum_metadata_touch(&state->metadata, "dense_gate_update");
    } else {
        hala_quantum_copy_string(report.message, sizeof(report.message), diag.message);
    }

cleanup:
    hala_quantum_free_bytes(gate, NULL);
    hala_quantum_free_bytes(lane_in, NULL);
    hala_quantum_free_bytes(lane_out, NULL);
    if (out_report) {
        *out_report = report;
    }
    return status;
}

hala_status_t hala_quantum_gate_update_report_format(
    const hala_quantum_gate_update_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "status=%d\n"
                                   "target_count=%d\n"
                                   "used_fallback=%d\n"
                                   "basis_size=%lld\n"
                                   "matrix_order=%lld\n"
                                   "updated_group_count=%lld\n"
                                   "gate_application_count=%lld\n"
                                   "multiply_accumulate_count=%lld\n"
                                   "input_norm_l2_sq=%.17g\n"
                                   "output_norm_l2_sq=%.17g\n"
                                   "input_trace_real=%.17g\n"
                                   "output_trace_real=%.17g\n"
                                   "fidelity_hint=%.17g\n"
                                   "diagnostic_tag=%s\n"
                                   "rewrite_stage_id=%s\n"
                                   "message=%s\n",
                                   (int)report->status,
                                   report->target_count,
                                   report->used_fallback,
                                   (long long)report->basis_size,
                                   (long long)report->matrix_order,
                                   (long long)report->updated_group_count,
                                   (long long)report->gate_application_count,
                                   (long long)report->multiply_accumulate_count,
                                   report->input_norm_l2_sq,
                                   report->output_norm_l2_sq,
                                   report->input_trace_real,
                                   report->output_trace_real,
                                   report->fidelity_hint,
                                   report->diagnostic_tag,
                                   report->rewrite_stage_id,
                                   report->message);
}

hala_status_t hala_quantum_state_apply_noise_template(
    hala_quantum_state_t* state,
    const int32_t* target_qubits,
    int32_t target_count,
    const hala_quantum_noise_template_t* noise_template,
    hala_quantum_noise_propagation_report_t* out_report) {
    hala_quantum_noise_propagation_report_t report;
    hala_quantum_state_summary_t before_summary;
    hala_quantum_state_summary_t after_summary;
    hala_quantum_diagnostic_record_t diag;
    hala_complex128_t* operators = NULL;
    int32_t operator_count = 0;
    int64_t matrix_order = 0;
    hala_status_t status = HALA_OK;
    int32_t index;
    memset(&report, 0, sizeof(report));
    if (!state || !target_qubits || !noise_template || !out_report) {
        return HALA_ERR_INVALID_ARG;
    }

    report.channel = noise_template->channel;
    report.target_count = target_count;
    report.parameter_count = noise_template->parameter_count;
    report.noise_score = hala_quantum_noise_template_score(noise_template);
    hala_quantum_copy_string(report.diagnostic_tag,
                             sizeof(report.diagnostic_tag),
                             state->metadata.diagnostic_tag);
    hala_quantum_copy_string(report.noise_template_id,
                             sizeof(report.noise_template_id),
                             noise_template->metadata.asset_id);

    if (target_count <= 0) {
        status = HALA_ERR_INVALID_ARG;
        hala_quantum_copy_string(report.message,
                                 sizeof(report.message),
                                 "noise propagation requires one or more target qubits");
        goto cleanup;
    }
    if (state->metadata.storage_kind != HALA_QUANTUM_STORAGE_DENSITY_MATRIX) {
        status = HALA_QUANTUM_ERR_STORAGE_MISMATCH;
        hala_quantum_copy_string(report.message,
                                 sizeof(report.message),
                                 hala_quantum_noise_error_message(report.channel, status));
        goto cleanup;
    }
    if (!hala_quantum_is_complex_scalar(state->metadata.scalar_type)) {
        status = HALA_ERR_INVALID_ARG;
        hala_quantum_copy_string(report.message,
                                 sizeof(report.message),
                                 "density matrix propagation requires a complex scalar type");
        goto cleanup;
    }
    status = hala_quantum_validate_target_qubits(
        state->summary.qubit_count,
        target_qubits,
        target_count,
        NULL);
    if (status != HALA_OK) {
        hala_quantum_copy_string(report.message,
                                 sizeof(report.message),
                                 "noise target selection is invalid");
        goto cleanup;
    }
    status = hala_quantum_fill_state_summary(state, &before_summary, NULL);
    if (status != HALA_OK) {
        hala_quantum_copy_string(report.message,
                                 sizeof(report.message),
                                 "density matrix summary is unavailable");
        goto cleanup;
    }

    report.basis_size = before_summary.basis_size;
    report.input_norm_l2_sq = before_summary.norm_l2_sq;
    report.input_trace_real = before_summary.trace_real;
    report.input_purity_hint = before_summary.purity_hint;

    if (noise_template->qubit_arity <= 0) {
        status = HALA_ERR_INVALID_ARG;
        hala_quantum_copy_string(report.message,
                                 sizeof(report.message),
                                 "noise template arity must be positive");
        goto cleanup;
    }

    if (noise_template->qubit_arity == 1 && target_count > 1) {
        status = hala_quantum_noise_build_kraus_operators(
            noise_template,
            1,
            &operators,
            &operator_count,
            &matrix_order);
        if (status != HALA_OK) {
            hala_quantum_copy_string(report.message,
                                     sizeof(report.message),
                                     hala_quantum_noise_error_message(report.channel, status));
            goto cleanup;
        }
        report.matrix_order = matrix_order;
        report.kraus_term_count = (int64_t)operator_count * target_count;
        for (index = 0; index < target_count; ++index) {
            status = hala_quantum_density_matrix_apply_kraus_operators(state,
                                                                       &target_qubits[index],
                                                                       1,
                                                                       operators,
                                                                       operator_count,
                                                                       matrix_order,
                                                                       &report);
            if (status != HALA_OK) {
                hala_quantum_copy_string(report.message,
                                         sizeof(report.message),
                                         hala_quantum_noise_error_message(report.channel, status));
                goto cleanup;
            }
        }
    } else {
        if (noise_template->qubit_arity != target_count) {
            status = HALA_ERR_INVALID_ARG;
            hala_quantum_copy_string(report.message,
                                     sizeof(report.message),
                                     "noise template arity does not match target selection");
            goto cleanup;
        }
        status = hala_quantum_noise_build_kraus_operators(noise_template,
                                                          target_count,
                                                          &operators,
                                                          &operator_count,
                                                          &matrix_order);
        if (status != HALA_OK) {
            hala_quantum_copy_string(report.message,
                                     sizeof(report.message),
                                     hala_quantum_noise_error_message(report.channel, status));
            goto cleanup;
        }
        report.matrix_order = matrix_order;
        report.kraus_term_count = operator_count;
        status = hala_quantum_density_matrix_apply_kraus_operators(state,
                                                                   target_qubits,
                                                                   target_count,
                                                                   operators,
                                                                   operator_count,
                                                                   matrix_order,
                                                                   &report);
        if (status != HALA_OK) {
            hala_quantum_copy_string(report.message,
                                     sizeof(report.message),
                                     hala_quantum_noise_error_message(report.channel, status));
            goto cleanup;
        }
    }

    status = hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &after_summary, &diag);
    state->summary = after_summary;
    state->diagnostics = diag;
    state->diagnostics.noise_score = report.noise_score;
    report.output_norm_l2_sq = after_summary.norm_l2_sq;
    report.output_trace_real = after_summary.trace_real;
    report.output_purity_hint = after_summary.purity_hint;
    if (status == HALA_OK) {
        state->flags |= HALA_QUANTUM_STATE_FLAG_NOISE_AWARE;
        hala_quantum_copy_string(report.message,
                                 sizeof(report.message),
                                 "noise template propagated through density matrix");
        hala_quantum_copy_string(state->diagnostics.message,
                                 sizeof(state->diagnostics.message),
                                 report.message);
        state->diagnostics.last_status = HALA_OK;
        hala_quantum_metadata_touch(&state->metadata, "noise_template_propagation");
    } else if (diag.message[0] != '\0') {
        hala_quantum_copy_string(report.message, sizeof(report.message), diag.message);
    } else if (report.message[0] == '\0') {
        hala_quantum_copy_string(report.message,
                                 sizeof(report.message),
                                 hala_quantum_noise_error_message(report.channel, status));
    }

cleanup:
    report.status = status;
    hala_quantum_free_bytes(operators, NULL);
    *out_report = report;
    return status;
}

hala_status_t hala_quantum_noise_propagation_report_format(
    const hala_quantum_noise_propagation_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "status=%d\n"
                                   "channel=%s\n"
                                   "target_count=%d\n"
                                   "parameter_count=%d\n"
                                   "basis_size=%lld\n"
                                   "matrix_order=%lld\n"
                                   "kraus_term_count=%lld\n"
                                   "updated_group_count=%lld\n"
                                   "multiply_accumulate_count=%lld\n"
                                   "input_norm_l2_sq=%.17g\n"
                                   "output_norm_l2_sq=%.17g\n"
                                   "input_trace_real=%.17g\n"
                                   "output_trace_real=%.17g\n"
                                   "input_purity_hint=%.17g\n"
                                   "output_purity_hint=%.17g\n"
                                   "noise_score=%.17g\n"
                                   "diagnostic_tag=%s\n"
                                   "noise_template_id=%s\n"
                                   "message=%s\n",
                                   (int)report->status,
                                   hala_quantum_noise_channel_name(report->channel),
                                   report->target_count,
                                   report->parameter_count,
                                   (long long)report->basis_size,
                                   (long long)report->matrix_order,
                                   (long long)report->kraus_term_count,
                                   (long long)report->updated_group_count,
                                   (long long)report->multiply_accumulate_count,
                                   report->input_norm_l2_sq,
                                   report->output_norm_l2_sq,
                                   report->input_trace_real,
                                   report->output_trace_real,
                                   report->input_purity_hint,
                                   report->output_purity_hint,
                                   report->noise_score,
                                   report->diagnostic_tag,
                                   report->noise_template_id,
                                   report->message);
}

hala_quantum_snapshot_t* hala_quantum_snapshot_create(const hala_quantum_state_t* state,
                                                      const char* snapshot_id,
                                                      int64_t circuit_step,
                                                      int64_t measurement_epoch,
                                                      const hala_quantum_allocator_t* allocator) {
    hala_quantum_snapshot_t* snapshot;
    hala_quantum_allocator_t resolved_allocator;
    if (!state) {
        return NULL;
    }
    resolved_allocator = allocator ? *allocator : state->allocator;
    snapshot = (hala_quantum_snapshot_t*)hala_quantum_alloc_object(sizeof(*snapshot),
                                                                   resolved_allocator.object_pool);
    if (!snapshot) {
        return NULL;
    }
    snapshot->refcount = 1;
    snapshot->allocator = resolved_allocator;
    snapshot->metadata = state->metadata;
    snapshot->metadata.asset_kind = HALA_QUANTUM_ASSET_SNAPSHOT;
    hala_quantum_copy_string(snapshot->metadata.version_trace.parent_asset_id,
                             sizeof(snapshot->metadata.version_trace.parent_asset_id),
                             state->metadata.asset_id);
    if (snapshot_id) {
        hala_quantum_copy_string(snapshot->metadata.asset_id,
                                 sizeof(snapshot->metadata.asset_id),
                                 snapshot_id);
    }
    snapshot->source_summary = state->summary;
    snapshot->diagnostics = state->diagnostics;
    snapshot->circuit_step = circuit_step;
    snapshot->measurement_epoch = measurement_epoch;
    hala_quantum_copy_string(snapshot->source_state_id,
                             sizeof(snapshot->source_state_id),
                             state->metadata.asset_id);
    hala_quantum_copy_string(snapshot->workflow_phase,
                             sizeof(snapshot->workflow_phase),
                             state->metadata.workflow_tag);
    hala_quantum_metadata_touch(&snapshot->metadata, "snapshot");
    return snapshot;
}

void hala_quantum_snapshot_retain(hala_quantum_snapshot_t* snapshot) {
    if (snapshot) {
        HALA_ATOMIC_INC((int32_t*)&snapshot->refcount);
    }
}

void hala_quantum_snapshot_release(hala_quantum_snapshot_t* snapshot) {
    if (!snapshot) {
        return;
    }
    if (HALA_ATOMIC_DEC((int32_t*)&snapshot->refcount) != 0) {
        return;
    }
    hala_quantum_free_object(snapshot, sizeof(*snapshot), snapshot->allocator.object_pool);
}

hala_status_t hala_quantum_snapshot_bind_circuit_package(
    hala_quantum_snapshot_t* snapshot,
    const hala_quantum_circuit_package_t* package) {
    if (!snapshot || !package) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_metadata_bind_circuit_package(&snapshot->metadata, package);
    hala_quantum_metadata_inherit_workflow(&snapshot->metadata, &package->metadata);
    if (hala_quantum_string_empty(snapshot->workflow_phase)) {
        hala_quantum_copy_string(snapshot->workflow_phase,
                                 sizeof(snapshot->workflow_phase),
                                 package->metadata.workflow_tag);
    }
    hala_quantum_metadata_touch(&snapshot->metadata, "snapshot_circuit_package");
    return HALA_OK;
}

hala_status_t hala_quantum_snapshot_write_header(const hala_quantum_snapshot_t* snapshot,
                                                 char* buffer,
                                                 int32_t buffer_size,
                                                 int32_t* written) {
    char extra_header[512];
    int extra_count;
    if (!snapshot) {
        return HALA_ERR_NULL_PTR;
    }
    extra_count = snprintf(extra_header,
                           sizeof(extra_header),
                           "source_state_id=%s\n"
                           "workflow_phase=%s\n"
                           "circuit_step=%lld\n"
                           "measurement_epoch=%lld\n",
                           snapshot->source_state_id,
                           snapshot->workflow_phase,
                           (long long)snapshot->circuit_step,
                           (long long)snapshot->measurement_epoch);
    if (extra_count < 0 || extra_count >= (int)sizeof(extra_header)) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    return hala_quantum_write_asset_header(&snapshot->metadata,
                                           extra_header,
                                           buffer,
                                           buffer_size,
                                           written);
}

hala_quantum_measurement_archive_t* hala_quantum_measurement_archive_create(
    const hala_quantum_measurement_archive_config_t* config) {
    hala_quantum_measurement_archive_t* archive;
    size_t bytes;
    if (!config || config->capacity <= 0 || config->qubit_count < 0 || config->qubit_count > 64) {
        return NULL;
    }
    archive = (hala_quantum_measurement_archive_t*)hala_quantum_alloc_object(
        sizeof(*archive),
        config->allocator.object_pool);
    if (!archive) {
        return NULL;
    }
    archive->refcount = 1;
    archive->allocator = config->allocator;
    archive->metadata = config->metadata;
    hala_quantum_fill_metadata_defaults(&archive->metadata,
                                        HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE,
                                        archive->metadata.storage_kind);
    archive->metadata.asset_kind = HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE;
    archive->qubit_count = config->qubit_count;
    archive->capacity = config->capacity;
    bytes = (size_t)config->capacity * sizeof(hala_quantum_measurement_bin_t);
    archive->bins = (hala_quantum_measurement_bin_t*)hala_quantum_alloc_bytes(bytes,
                                                                              archive->allocator.arena);
    if (!archive->bins) {
        hala_quantum_measurement_archive_release(archive);
        return NULL;
    }
    hala_quantum_set_runtime_diag(&archive->diagnostics,
                                  archive->metadata.diagnostic_tag,
                                  HALA_OK,
                                  "measurement archive allocated");
    return archive;
}

void hala_quantum_measurement_archive_retain(hala_quantum_measurement_archive_t* archive) {
    if (archive) {
        HALA_ATOMIC_INC((int32_t*)&archive->refcount);
    }
}

void hala_quantum_measurement_archive_release(hala_quantum_measurement_archive_t* archive) {
    if (!archive) {
        return;
    }
    if (HALA_ATOMIC_DEC((int32_t*)&archive->refcount) != 0) {
        return;
    }
    hala_quantum_free_bytes(archive->bins, archive->allocator.arena);
    hala_quantum_free_object(archive, sizeof(*archive), archive->allocator.object_pool);
}

static hala_status_t hala_quantum_measurement_archive_validate_outcome_bits(
    const hala_quantum_measurement_archive_t* archive,
    uint64_t outcome_bits) {
    if (!archive) {
        return HALA_ERR_NULL_PTR;
    }
    if (archive->qubit_count < 0 || archive->qubit_count > 64) {
        return HALA_QUANTUM_ERR_OUT_OF_RANGE;
    }
    if (archive->qubit_count == 64) {
        return HALA_OK;
    }
    if (archive->qubit_count == 0) {
        return outcome_bits == 0u ? HALA_OK : HALA_QUANTUM_ERR_OUT_OF_RANGE;
    }
    if (outcome_bits >= (1ULL << archive->qubit_count)) {
        return HALA_QUANTUM_ERR_OUT_OF_RANGE;
    }
    return HALA_OK;
}

hala_status_t hala_quantum_measurement_archive_add(hala_quantum_measurement_archive_t* archive,
                                                   uint64_t outcome_bits,
                                                   int64_t shots,
                                                   double expectation) {
    int64_t i;
    hala_status_t status;
    if (!archive || shots <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_quantum_measurement_archive_validate_outcome_bits(archive, outcome_bits);
    if (status != HALA_OK) {
        archive->diagnostics.last_status = status;
        hala_quantum_copy_string(archive->diagnostics.message,
                                 sizeof(archive->diagnostics.message),
                                 "measurement outcome out of range");
        return status;
    }
    for (i = 0; i < archive->count; ++i) {
        if (archive->bins[i].outcome_bits == outcome_bits) {
            double weighted = archive->bins[i].expectation * (double)archive->bins[i].shots +
                              expectation * (double)shots;
            archive->bins[i].shots += shots;
            archive->bins[i].expectation = weighted / (double)archive->bins[i].shots;
            archive->shot_count += shots;
            return HALA_OK;
        }
    }
    if (archive->count >= archive->capacity) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    archive->bins[archive->count].outcome_bits = outcome_bits;
    archive->bins[archive->count].shots = shots;
    archive->bins[archive->count].expectation = expectation;
    archive->count += 1;
    archive->shot_count += shots;
    return HALA_OK;
}

hala_status_t hala_quantum_measurement_archive_bind_snapshot(
    hala_quantum_measurement_archive_t* archive,
    const hala_quantum_snapshot_t* snapshot,
    const char* basis_tag) {
    char primary_workflow_tag[HALA_QUANTUM_TAG_MAX];

    if (!archive || !snapshot) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_copy_string(archive->source_snapshot_id,
                             sizeof(archive->source_snapshot_id),
                             snapshot->metadata.asset_id);
    hala_quantum_copy_string(archive->source_state_id,
                             sizeof(archive->source_state_id),
                             snapshot->source_state_id);
    hala_quantum_copy_string(archive->basis_tag,
                             sizeof(archive->basis_tag),
                             basis_tag);
    archive->source_summary = snapshot->source_summary;
    archive->qubit_count = snapshot->source_summary.qubit_count;
    archive->diagnostics = snapshot->diagnostics;
    archive->metadata.storage_kind = snapshot->metadata.storage_kind;
    archive->metadata.encoding = snapshot->metadata.encoding;
    archive->metadata.source_format = snapshot->metadata.source_format;
    archive->metadata.target_format = snapshot->metadata.target_format;
    archive->metadata.scalar_type = snapshot->metadata.scalar_type;
    hala_quantum_copy_string(primary_workflow_tag,
                             sizeof(primary_workflow_tag),
                             archive->metadata.workflow_tag);
    hala_quantum_metadata_inherit_workflow(&archive->metadata, &snapshot->metadata);
    if (!hala_quantum_string_empty(primary_workflow_tag)) {
        hala_quantum_copy_string(archive->metadata.workflow_tag,
                                 sizeof(archive->metadata.workflow_tag),
                                 primary_workflow_tag);
    } else {
        hala_quantum_copy_string(archive->metadata.workflow_tag,
                                 sizeof(archive->metadata.workflow_tag),
                                 snapshot->workflow_phase);
    }
    hala_quantum_csv_append_unique_token(archive->metadata.workflow_lanes_csv,
                                         sizeof(archive->metadata.workflow_lanes_csv),
                                         snapshot->workflow_phase);
    hala_quantum_metadata_normalize_workflow(&archive->metadata);
    hala_quantum_metadata_bind_circuit_package(&archive->metadata,
                                               NULL);
    archive->metadata.circuit_package = snapshot->metadata.circuit_package;
    hala_quantum_copy_string(archive->metadata.version_trace.parent_asset_id,
                             sizeof(archive->metadata.version_trace.parent_asset_id),
                             snapshot->metadata.asset_id);
    hala_quantum_metadata_touch(&archive->metadata, "measurement_snapshot_bind");
    return HALA_OK;
}

hala_status_t hala_quantum_measurement_archive_finalize(hala_quantum_measurement_archive_t* archive,
                                                        const hala_quantum_state_t* source_state) {
    int64_t i;
    double inv_shots;
    hala_status_t status;
    if (!archive || archive->shot_count <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (source_state && archive->qubit_count != source_state->summary.qubit_count) {
        archive->diagnostics.last_status = HALA_QUANTUM_ERR_STORAGE_MISMATCH;
        hala_quantum_copy_string(archive->diagnostics.message,
                                 sizeof(archive->diagnostics.message),
                                 "measurement archive qubit count mismatch");
        return HALA_QUANTUM_ERR_STORAGE_MISMATCH;
    }
    if (source_state && !hala_quantum_string_empty(archive->source_state_id) &&
        strcmp(archive->source_state_id, source_state->metadata.asset_id) != 0) {
        archive->diagnostics.last_status = HALA_QUANTUM_ERR_STORAGE_MISMATCH;
        hala_quantum_copy_string(archive->diagnostics.message,
                                 sizeof(archive->diagnostics.message),
                                 "measurement archive source state mismatch");
        return HALA_QUANTUM_ERR_STORAGE_MISMATCH;
    }
    for (i = 0; i < archive->count; ++i) {
        status = hala_quantum_measurement_archive_validate_outcome_bits(
            archive,
            archive->bins[i].outcome_bits);
        if (status != HALA_OK) {
            archive->diagnostics.last_status = status;
            hala_quantum_copy_string(archive->diagnostics.message,
                                     sizeof(archive->diagnostics.message),
                                     "measurement outcome out of range");
            return status;
        }
    }
    inv_shots = 1.0 / (double)archive->shot_count;
    for (i = 0; i < archive->count; ++i) {
        archive->bins[i].probability = (double)archive->bins[i].shots * inv_shots;
    }
    archive->diagnostics.sampling_confidence = 1.0 - 1.0 / sqrt((double)archive->shot_count);
    archive->diagnostics.last_status =
        archive->diagnostics.sampling_confidence >=
                hala_quantum_acceptance_gate_default().min_sampling_confidence
            ? HALA_OK
            : HALA_QUANTUM_ERR_VALIDATION;
    if (source_state) {
        hala_quantum_copy_string(archive->source_state_id,
                                 sizeof(archive->source_state_id),
                                 source_state->metadata.asset_id);
        archive->source_summary = source_state->summary;
        archive->metadata.storage_kind = source_state->metadata.storage_kind;
        archive->metadata.encoding = source_state->metadata.encoding;
        archive->metadata.circuit_package = source_state->metadata.circuit_package;
        hala_quantum_metadata_inherit_workflow(&archive->metadata, &source_state->metadata);
        if (hala_quantum_string_empty(archive->metadata.version_trace.parent_asset_id)) {
            hala_quantum_copy_string(archive->metadata.version_trace.parent_asset_id,
                                     sizeof(archive->metadata.version_trace.parent_asset_id),
                                     source_state->metadata.asset_id);
        }
    }
    hala_quantum_metadata_touch(&archive->metadata, "measurement_finalize");
    return archive->diagnostics.last_status;
}

hala_status_t hala_quantum_measurement_archive_write_header(
    const hala_quantum_measurement_archive_t* archive,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    char extra_header[512];
    int extra_count;
    if (!archive) {
        return HALA_ERR_NULL_PTR;
    }
    extra_count = snprintf(extra_header,
                           sizeof(extra_header),
                           "qubit_count=%d\n"
                           "shot_count=%lld\n"
                           "bin_count=%lld\n"
                           "source_snapshot_id=%s\n"
                           "source_state_id=%s\n"
                           "basis_tag=%s\n"
                           "sampling_confidence=%.17g\n",
                           archive->qubit_count,
                           (long long)archive->shot_count,
                           (long long)archive->count,
                           archive->source_snapshot_id,
                           archive->source_state_id,
                           archive->basis_tag,
                           archive->diagnostics.sampling_confidence);
    if (extra_count < 0 || extra_count >= (int)sizeof(extra_header)) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    return hala_quantum_write_asset_header(&archive->metadata,
                                           extra_header,
                                           buffer,
                                           buffer_size,
                                           written);
}

hala_quantum_noise_template_t* hala_quantum_noise_template_create(
    const hala_quantum_noise_template_config_t* config) {
    hala_quantum_noise_template_t* noise_template;
    size_t parameter_bytes;
    size_t diagnostic_bytes;
    if (!config || config->parameter_capacity < 0 || config->diagnostic_capacity < 0) {
        return NULL;
    }
    noise_template = (hala_quantum_noise_template_t*)hala_quantum_alloc_object(
        sizeof(*noise_template),
        config->allocator.object_pool);
    if (!noise_template) {
        return NULL;
    }
    noise_template->refcount = 1;
    noise_template->allocator = config->allocator;
    noise_template->metadata = config->metadata;
    hala_quantum_fill_metadata_defaults(&noise_template->metadata,
                                        HALA_QUANTUM_ASSET_NOISE_TEMPLATE,
                                        HALA_QUANTUM_STORAGE_DENSITY_MATRIX);
    noise_template->metadata.asset_kind = HALA_QUANTUM_ASSET_NOISE_TEMPLATE;
    noise_template->metadata.encoding =
        hala_quantum_default_encoding(HALA_QUANTUM_STORAGE_DENSITY_MATRIX);
    noise_template->metadata.scalar_type = HALA_SCALAR_F64;
    noise_template->channel = config->channel;
    noise_template->qubit_arity = config->qubit_arity;
    noise_template->parameter_capacity = config->parameter_capacity;
    noise_template->diagnostic_capacity = config->diagnostic_capacity;
    parameter_bytes = (size_t)config->parameter_capacity * sizeof(hala_quantum_noise_parameter_t);
    diagnostic_bytes =
        (size_t)config->diagnostic_capacity * sizeof(hala_quantum_noise_diagnostic_t);
    if (parameter_bytes > 0) {
        noise_template->parameters = (hala_quantum_noise_parameter_t*)hala_quantum_alloc_bytes(
            parameter_bytes,
            noise_template->allocator.arena);
    }
    if (diagnostic_bytes > 0) {
        noise_template->diagnostic_log = (hala_quantum_noise_diagnostic_t*)hala_quantum_alloc_bytes(
            diagnostic_bytes,
            noise_template->allocator.arena);
    }
    if ((parameter_bytes > 0 && !noise_template->parameters) ||
        (diagnostic_bytes > 0 && !noise_template->diagnostic_log)) {
        hala_quantum_noise_template_release(noise_template);
        return NULL;
    }
    hala_quantum_set_runtime_diag(&noise_template->diagnostics,
                                  noise_template->metadata.diagnostic_tag,
                                  HALA_OK,
                                  "noise template allocated");
    return noise_template;
}

void hala_quantum_noise_template_retain(hala_quantum_noise_template_t* noise_template) {
    if (noise_template) {
        HALA_ATOMIC_INC((int32_t*)&noise_template->refcount);
    }
}

void hala_quantum_noise_template_release(hala_quantum_noise_template_t* noise_template) {
    if (!noise_template) {
        return;
    }
    if (HALA_ATOMIC_DEC((int32_t*)&noise_template->refcount) != 0) {
        return;
    }
    hala_quantum_free_bytes(noise_template->parameters, noise_template->allocator.arena);
    hala_quantum_free_bytes(noise_template->diagnostic_log, noise_template->allocator.arena);
    hala_quantum_free_object(noise_template,
                             sizeof(*noise_template),
                             noise_template->allocator.object_pool);
}

hala_status_t hala_quantum_noise_template_set_parameter(hala_quantum_noise_template_t* noise_template,
                                                        int32_t index,
                                                        const char* name,
                                                        double value,
                                                        double min_value,
                                                        double max_value) {
    if (!noise_template || index < 0 || index >= noise_template->parameter_capacity) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_copy_string(noise_template->parameters[index].name,
                             sizeof(noise_template->parameters[index].name),
                             name);
    noise_template->parameters[index].value = value;
    noise_template->parameters[index].min_value = min_value;
    noise_template->parameters[index].max_value = max_value;
    if (index >= noise_template->parameter_count) {
        noise_template->parameter_count = index + 1;
    }
    hala_quantum_metadata_touch(&noise_template->metadata, "noise_parameter");
    return HALA_OK;
}

hala_status_t hala_quantum_noise_template_append_diagnostic(
    hala_quantum_noise_template_t* noise_template,
    const char* code,
    hala_status_t status,
    double severity,
    const char* message) {
    hala_quantum_noise_diagnostic_t* dst;
    if (!noise_template || noise_template->diagnostic_count >= noise_template->diagnostic_capacity) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    dst = &noise_template->diagnostic_log[noise_template->diagnostic_count++];
    memset(dst, 0, sizeof(*dst));
    hala_quantum_copy_string(dst->code, sizeof(dst->code), code);
    dst->status = status;
    dst->severity = severity;
    hala_quantum_copy_string(dst->message, sizeof(dst->message), message);
    noise_template->diagnostics.noise_score = severity;
    noise_template->diagnostics.last_status = status;
    hala_quantum_metadata_touch(&noise_template->metadata, "noise_diagnostic");
    return HALA_OK;
}

hala_status_t hala_quantum_noise_template_set_bridge_policy(
    hala_quantum_noise_template_t* noise_template,
    const char* bridge_scope,
    const char* replacement_plan,
    const char* exit_condition) {
    if (!noise_template) {
        return HALA_ERR_NULL_PTR;
    }
    hala_quantum_copy_string(noise_template->bridge_scope,
                             sizeof(noise_template->bridge_scope),
                             bridge_scope);
    hala_quantum_copy_string(noise_template->replacement_plan,
                             sizeof(noise_template->replacement_plan),
                             replacement_plan);
    hala_quantum_copy_string(noise_template->exit_condition,
                             sizeof(noise_template->exit_condition),
                             exit_condition);
    hala_quantum_metadata_touch(&noise_template->metadata, "noise_bridge_policy");
    return HALA_OK;
}

hala_status_t hala_quantum_noise_template_write_header(
    const hala_quantum_noise_template_t* noise_template,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    char extra_header[640];
    int extra_count;
    if (!noise_template) {
        return HALA_ERR_NULL_PTR;
    }
    extra_count = snprintf(extra_header,
                           sizeof(extra_header),
                           "channel=%s\n"
                           "qubit_arity=%d\n"
                           "parameter_count=%d\n"
                           "diagnostic_count=%d\n"
                           "bridge_scope=%s\n"
                           "replacement_plan=%s\n"
                           "exit_condition=%s\n",
                           hala_quantum_noise_channel_name(noise_template->channel),
                           noise_template->qubit_arity,
                           noise_template->parameter_count,
                           noise_template->diagnostic_count,
                           noise_template->bridge_scope,
                           noise_template->replacement_plan,
                           noise_template->exit_condition);
    if (extra_count < 0 || extra_count >= (int)sizeof(extra_header)) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    return hala_quantum_write_asset_header(&noise_template->metadata,
                                           extra_header,
                                           buffer,
                                           buffer_size,
                                           written);
}

hala_quantum_variational_record_t* hala_quantum_variational_record_create(
    const hala_quantum_variational_record_config_t* config,
    const double* initial_parameters) {
    hala_quantum_variational_record_t* record;
    size_t parameter_bytes;
    size_t iteration_bytes;
    if (!config || config->parameter_count < 0 || config->iteration_capacity < 0) {
        return NULL;
    }
    record = (hala_quantum_variational_record_t*)hala_quantum_alloc_object(
        sizeof(*record),
        config->allocator.object_pool);
    if (!record) {
        return NULL;
    }
    record->refcount = 1;
    record->allocator = config->allocator;
    record->metadata = config->metadata;
    hala_quantum_fill_metadata_defaults(&record->metadata,
                                        HALA_QUANTUM_ASSET_VARIATIONAL_RECORD,
                                        HALA_QUANTUM_STORAGE_STATE_VECTOR);
    record->metadata.asset_kind = HALA_QUANTUM_ASSET_VARIATIONAL_RECORD;
    record->metadata.encoding = hala_quantum_default_encoding(HALA_QUANTUM_STORAGE_STATE_VECTOR);
    record->metadata.scalar_type = HALA_SCALAR_F64;
    record->parameter_count = config->parameter_count;
    record->iteration_capacity = config->iteration_capacity;
    record->best_objective = HUGE_VAL;
    record->best_iteration = -1;
    parameter_bytes = (size_t)config->parameter_count * sizeof(double);
    iteration_bytes =
        (size_t)config->iteration_capacity * sizeof(hala_quantum_variational_iteration_t);
    if (parameter_bytes > 0) {
        record->initial_parameters = (double*)hala_quantum_alloc_bytes(parameter_bytes,
                                                                       record->allocator.arena);
        record->best_parameters = (double*)hala_quantum_alloc_bytes(parameter_bytes,
                                                                    record->allocator.arena);
        if (!record->initial_parameters || !record->best_parameters) {
            hala_quantum_variational_record_release(record);
            return NULL;
        }
        if (initial_parameters) {
            memcpy(record->initial_parameters, initial_parameters, parameter_bytes);
            memcpy(record->best_parameters, initial_parameters, parameter_bytes);
        }
    }
    if (iteration_bytes > 0) {
        record->iterations = (hala_quantum_variational_iteration_t*)hala_quantum_alloc_bytes(
            iteration_bytes,
            record->allocator.arena);
        if (!record->iterations) {
            hala_quantum_variational_record_release(record);
            return NULL;
        }
    }
    hala_quantum_set_runtime_diag(&record->diagnostics,
                                  record->metadata.diagnostic_tag,
                                  HALA_OK,
                                  "variational record allocated");
    return record;
}

void hala_quantum_variational_record_retain(hala_quantum_variational_record_t* record) {
    if (record) {
        HALA_ATOMIC_INC((int32_t*)&record->refcount);
    }
}

void hala_quantum_variational_record_release(hala_quantum_variational_record_t* record) {
    if (!record) {
        return;
    }
    if (HALA_ATOMIC_DEC((int32_t*)&record->refcount) != 0) {
        return;
    }
    hala_quantum_free_bytes(record->initial_parameters, record->allocator.arena);
    hala_quantum_free_bytes(record->best_parameters, record->allocator.arena);
    hala_quantum_free_bytes(record->iterations, record->allocator.arena);
    hala_quantum_free_object(record, sizeof(*record), record->allocator.object_pool);
}

hala_status_t hala_quantum_variational_record_append(hala_quantum_variational_record_t* record,
                                                     double objective,
                                                     double gradient_norm,
                                                     const double* parameters,
                                                     double shot_budget) {
    double parameter_norm = 0.0;
    int32_t i;
    hala_quantum_variational_iteration_t* iter;
    if (!record || record->iteration_count >= record->iteration_capacity) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    if (record->parameter_count > 0 && !parameters) {
        return HALA_ERR_NULL_PTR;
    }
    for (i = 0; i < record->parameter_count; ++i) {
        parameter_norm += parameters[i] * parameters[i];
    }
    parameter_norm = sqrt(parameter_norm);
    iter = &record->iterations[record->iteration_count];
    iter->iteration = record->iteration_count;
    iter->objective = objective;
    iter->gradient_norm = gradient_norm;
    iter->parameter_norm = parameter_norm;
    iter->shot_budget = shot_budget;
    if (objective < record->best_objective) {
        record->best_objective = objective;
        record->best_iteration = record->iteration_count;
        if (record->best_parameters) {
            memcpy(record->best_parameters,
                   parameters,
                   (size_t)record->parameter_count * sizeof(double));
        }
    }
    record->iteration_count += 1;
    record->diagnostics.last_status = HALA_OK;
    record->diagnostics.sampling_confidence = shot_budget > 0.0 ? 1.0 - 1.0 / sqrt(shot_budget) : 0.0;
    hala_quantum_metadata_touch(&record->metadata, "variational_append");
    return HALA_OK;
}

hala_status_t hala_quantum_variational_record_bind_snapshot(hala_quantum_variational_record_t* record,
                                                            const char* snapshot_id) {
    if (!record || !snapshot_id) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_copy_string(record->best_snapshot_id,
                             sizeof(record->best_snapshot_id),
                             snapshot_id);
    hala_quantum_metadata_touch(&record->metadata, "variational_snapshot");
    return HALA_OK;
}

hala_status_t hala_quantum_variational_record_bind_circuit_package(
    hala_quantum_variational_record_t* record,
    const hala_quantum_circuit_package_t* package,
    const char* optimizer_tag) {
    if (!record || !package) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_copy_string(record->circuit_package_id,
                             sizeof(record->circuit_package_id),
                             package->metadata.asset_id);
    if (optimizer_tag) {
        hala_quantum_copy_string(record->optimizer_tag,
                                 sizeof(record->optimizer_tag),
                                 optimizer_tag);
    }
    hala_quantum_metadata_bind_circuit_package(&record->metadata, package);
    hala_quantum_metadata_inherit_workflow(&record->metadata, &package->metadata);
    hala_quantum_metadata_touch(&record->metadata, "variational_circuit_package");
    return HALA_OK;
}

hala_status_t hala_quantum_variational_record_bind_measurement_archive(
    hala_quantum_variational_record_t* record,
    const hala_quantum_measurement_archive_t* archive) {
    if (!record || !archive) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_copy_string(record->measurement_archive_id,
                             sizeof(record->measurement_archive_id),
                             archive->metadata.asset_id);
    if (record->metadata.circuit_package.package_id[0] == '\0') {
        record->metadata.circuit_package = archive->metadata.circuit_package;
    }
    hala_quantum_metadata_inherit_workflow(&record->metadata, &archive->metadata);
    hala_quantum_metadata_touch(&record->metadata, "variational_measurement_archive");
    return HALA_OK;
}

hala_status_t hala_quantum_variational_record_write_header(
    const hala_quantum_variational_record_t* record,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    char extra_header[640];
    int extra_count;
    if (!record) {
        return HALA_ERR_NULL_PTR;
    }
    extra_count = snprintf(extra_header,
                           sizeof(extra_header),
                           "parameter_count=%d\n"
                           "iteration_count=%lld\n"
                           "best_objective=%.17g\n"
                           "best_iteration=%lld\n"
                           "best_snapshot_id=%s\n"
                           "circuit_package_id=%s\n"
                           "measurement_archive_id=%s\n"
                           "optimizer_tag=%s\n",
                           record->parameter_count,
                           (long long)record->iteration_count,
                           record->best_objective,
                           (long long)record->best_iteration,
                           record->best_snapshot_id,
                           record->circuit_package_id,
                           record->measurement_archive_id,
                           record->optimizer_tag);
    if (extra_count < 0 || extra_count >= (int)sizeof(extra_header)) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    return hala_quantum_write_asset_header(&record->metadata,
                                           extra_header,
                                           buffer,
                                           buffer_size,
                                           written);
}

hala_quantum_circuit_package_t* hala_quantum_circuit_package_create(
    const hala_quantum_circuit_package_config_t* config) {
    hala_quantum_circuit_package_t* package;
    size_t rewrite_trace_bytes;
    if (!config || config->qubit_count < 0 || config->operation_count < 0 ||
        config->rewrite_stage_count < 0) {
        return NULL;
    }
    package = (hala_quantum_circuit_package_t*)hala_quantum_alloc_object(
        sizeof(*package),
        config->allocator.object_pool);
    if (!package) {
        return NULL;
    }
    package->refcount = 1;
    package->allocator = config->allocator;
    package->metadata = config->metadata;
    hala_quantum_fill_metadata_defaults(&package->metadata,
                                        HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE,
                                        package->metadata.storage_kind);
    package->metadata.asset_kind = HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE;
    if (hala_quantum_string_empty(package->metadata.asset_id)) {
        hala_quantum_copy_string(package->metadata.asset_id,
                                 sizeof(package->metadata.asset_id),
                                 "quantum_circuit_package");
    }
    package->qubit_count = config->qubit_count;
    package->operation_count = config->operation_count;
    package->rewrite_stage_count = config->rewrite_stage_count;
    package->rewrite_stage_capacity = config->rewrite_stage_count;
    package->interop_flags = config->interop_flags;
    package->integration_flags = config->integration_flags;
    if (package->rewrite_stage_capacity > 0) {
        rewrite_trace_bytes =
            (size_t)package->rewrite_stage_capacity * sizeof(hala_quantum_rewrite_stage_trace_t);
        package->rewrite_traces =
            (hala_quantum_rewrite_stage_trace_t*)hala_quantum_alloc_bytes(rewrite_trace_bytes,
                                                                          package->allocator.arena);
        if (!package->rewrite_traces) {
            hala_quantum_circuit_package_release(package);
            return NULL;
        }
    }
    hala_quantum_copy_string(package->metadata.circuit_package.package_id,
                             sizeof(package->metadata.circuit_package.package_id),
                             package->metadata.asset_id);
    if (package->metadata.circuit_package.version.major == 0 &&
        package->metadata.circuit_package.version.minor == 0 &&
        package->metadata.circuit_package.version.patch == 0) {
        package->metadata.circuit_package.version = package->metadata.version_trace.payload_version;
    }
    hala_quantum_set_runtime_diag(&package->diagnostics,
                                  package->metadata.diagnostic_tag,
                                  HALA_OK,
                                  "circuit package allocated");
    return package;
}

void hala_quantum_circuit_package_retain(hala_quantum_circuit_package_t* package) {
    if (package) {
        HALA_ATOMIC_INC((int32_t*)&package->refcount);
    }
}

void hala_quantum_circuit_package_release(hala_quantum_circuit_package_t* package) {
    if (!package) {
        return;
    }
    if (HALA_ATOMIC_DEC((int32_t*)&package->refcount) != 0) {
        return;
    }
    hala_quantum_free_bytes(package->rewrite_traces, package->allocator.arena);
    hala_quantum_free_object(package, sizeof(*package), package->allocator.object_pool);
}

hala_status_t hala_quantum_circuit_package_set_entries(
    hala_quantum_circuit_package_t* package,
    const char* workspace_path,
    const char* qasm_entry,
    const char* qir_entry,
    const char* rewrite_chain_id) {
    if (!package) {
        return HALA_ERR_NULL_PTR;
    }
    hala_quantum_copy_string(package->metadata.workspace_path,
                             sizeof(package->metadata.workspace_path),
                             workspace_path);
    hala_quantum_copy_string(package->metadata.circuit_package.workspace_path,
                             sizeof(package->metadata.circuit_package.workspace_path),
                             workspace_path);
    hala_quantum_copy_string(package->metadata.circuit_package.qasm_entry,
                             sizeof(package->metadata.circuit_package.qasm_entry),
                             qasm_entry);
    hala_quantum_copy_string(package->metadata.circuit_package.qir_entry,
                             sizeof(package->metadata.circuit_package.qir_entry),
                             qir_entry);
    hala_quantum_copy_string(package->metadata.circuit_package.rewrite_chain_id,
                             sizeof(package->metadata.circuit_package.rewrite_chain_id),
                             rewrite_chain_id);
    hala_quantum_metadata_touch(&package->metadata, "circuit_package_entries");
    return HALA_OK;
}

hala_status_t hala_quantum_circuit_package_bind_state(hala_quantum_circuit_package_t* package,
                                                      hala_quantum_state_t* state) {
    if (!package || !state) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_copy_string(package->state_asset_id,
                             sizeof(package->state_asset_id),
                             state->metadata.asset_id);
    package->metadata.storage_kind = state->metadata.storage_kind;
    package->metadata.encoding = state->metadata.encoding;
    package->metadata.scalar_type = state->metadata.scalar_type;
    hala_quantum_metadata_inherit_workflow(&package->metadata, &state->metadata);
    hala_quantum_metadata_bind_circuit_package(&state->metadata, package);
    hala_quantum_metadata_inherit_workflow(&state->metadata, &package->metadata);
    hala_quantum_metadata_touch(&state->metadata, "state_circuit_package");
    hala_quantum_metadata_touch(&package->metadata, "circuit_package_state");
    return HALA_OK;
}

hala_status_t hala_quantum_circuit_package_bind_noise_template(
    hala_quantum_circuit_package_t* package,
    const hala_quantum_noise_template_t* noise_template) {
    if (!package || !noise_template) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_copy_string(package->noise_template_id,
                             sizeof(package->noise_template_id),
                             noise_template->metadata.asset_id);
    package->diagnostics.noise_score = noise_template->diagnostics.noise_score;
    hala_quantum_metadata_inherit_workflow(&package->metadata, &noise_template->metadata);
    hala_quantum_metadata_touch(&package->metadata, "circuit_package_noise");
    return HALA_OK;
}

hala_status_t hala_quantum_circuit_package_bind_measurement_archive(
    hala_quantum_circuit_package_t* package,
    const hala_quantum_measurement_archive_t* archive) {
    if (!package || !archive) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_copy_string(package->measurement_archive_id,
                             sizeof(package->measurement_archive_id),
                             archive->metadata.asset_id);
    hala_quantum_metadata_inherit_workflow(&package->metadata, &archive->metadata);
    hala_quantum_metadata_touch(&package->metadata, "circuit_package_measurement");
    return HALA_OK;
}

hala_status_t hala_quantum_circuit_package_bind_variational_record(
    hala_quantum_circuit_package_t* package,
    hala_quantum_variational_record_t* record) {
    if (!package || !record) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_copy_string(package->variational_record_id,
                             sizeof(package->variational_record_id),
                             record->metadata.asset_id);
    hala_quantum_copy_string(record->circuit_package_id,
                             sizeof(record->circuit_package_id),
                             package->metadata.asset_id);
    if (record->metadata.circuit_package.package_id[0] == '\0') {
        hala_quantum_metadata_bind_circuit_package(&record->metadata, package);
    }
    hala_quantum_metadata_inherit_workflow(&package->metadata, &record->metadata);
    hala_quantum_metadata_inherit_workflow(&record->metadata, &package->metadata);
    hala_quantum_metadata_touch(&record->metadata, "variational_circuit_package");
    hala_quantum_metadata_touch(&package->metadata, "circuit_package_variational");
    return HALA_OK;
}

hala_status_t hala_quantum_circuit_package_write_header(
    const hala_quantum_circuit_package_t* package,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    char extra_header[960];
    int extra_count;
    const char* last_stage_id = "";
    if (!package) {
        return HALA_ERR_NULL_PTR;
    }
    if (package->rewrite_trace_count > 0 && package->rewrite_traces) {
        last_stage_id = package->rewrite_traces[package->rewrite_trace_count - 1].stage_id;
    }
    extra_count = snprintf(extra_header,
                           sizeof(extra_header),
                           "qubit_count=%d\n"
                           "operation_count=%lld\n"
                           "rewrite_stage_count=%lld\n"
                           "rewrite_trace_count=%lld\n"
                           "interop_flags=%u\n"
                           "integration_flags=%u\n"
                           "state_asset_id=%s\n"
                           "noise_template_id=%s\n"
                           "measurement_archive_id=%s\n"
                           "variational_record_id=%s\n"
                           "last_rewrite_stage_id=%s\n",
                           package->qubit_count,
                           (long long)package->operation_count,
                           (long long)package->rewrite_stage_count,
                           (long long)package->rewrite_trace_count,
                           (unsigned)package->interop_flags,
                           (unsigned)package->integration_flags,
                           package->state_asset_id,
                           package->noise_template_id,
                           package->measurement_archive_id,
                           package->variational_record_id,
                           last_stage_id);
    if (extra_count < 0 || extra_count >= (int)sizeof(extra_header)) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    return hala_quantum_write_asset_header(&package->metadata,
                                           extra_header,
                                           buffer,
                                           buffer_size,
                                           written);
}

size_t hala_quantum_circuit_package_rewrite_trace_count(
    const hala_quantum_circuit_package_t* package) {
    return package ? (size_t)package->rewrite_trace_count : 0u;
}

hala_status_t hala_quantum_circuit_package_rewrite_trace_get(
    const hala_quantum_circuit_package_t* package,
    size_t index,
    hala_quantum_rewrite_stage_trace_t* trace) {
    if (!package || !trace) {
        return HALA_ERR_NULL_PTR;
    }
    if (!package->rewrite_traces || index >= (size_t)package->rewrite_trace_count) {
        return HALA_QUANTUM_ERR_OUT_OF_RANGE;
    }
    *trace = package->rewrite_traces[index];
    return HALA_OK;
}

hala_status_t hala_quantum_circuit_package_append_rewrite_stage(
    hala_quantum_circuit_package_t* package,
    const char* stage_id,
    const char* note,
    int64_t operation_count_after,
    const hala_quantum_gate_update_report_t* gate_report) {
    hala_quantum_rewrite_stage_trace_t* trace;
    if (!package || hala_quantum_string_empty(stage_id)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!package->rewrite_traces || package->rewrite_trace_count >= package->rewrite_stage_capacity) {
        return HALA_QUANTUM_ERR_CAPACITY;
    }
    trace = &package->rewrite_traces[package->rewrite_trace_count];
    memset(trace, 0, sizeof(*trace));
    trace->stage_index = package->rewrite_trace_count;
    trace->operation_count_before = package->operation_count;
    trace->operation_count_after =
        operation_count_after >= 0 ? operation_count_after : package->operation_count;
    trace->gate_application_count = gate_report ? gate_report->gate_application_count : 0;
    trace->multiply_accumulate_count = gate_report ? gate_report->multiply_accumulate_count : 0;
    trace->output_norm_l2_sq = gate_report ? gate_report->output_norm_l2_sq : 0.0;
    trace->output_trace_real = gate_report ? gate_report->output_trace_real : 0.0;
    trace->target_count = gate_report ? gate_report->target_count : 0;
    trace->used_fallback = gate_report ? gate_report->used_fallback : 0;
    hala_quantum_copy_string(trace->stage_id, sizeof(trace->stage_id), stage_id);
    hala_quantum_copy_string(trace->diagnostic_tag,
                             sizeof(trace->diagnostic_tag),
                             gate_report ? gate_report->diagnostic_tag : package->metadata.diagnostic_tag);
    hala_quantum_copy_string(trace->note, sizeof(trace->note), note);
    package->operation_count = trace->operation_count_after;
    package->rewrite_trace_count += 1;
    hala_quantum_metadata_touch(&package->metadata, stage_id);
    hala_quantum_copy_string(package->diagnostics.message,
                             sizeof(package->diagnostics.message),
                             "rewrite stage trace appended");
    package->diagnostics.last_status = HALA_OK;
    return HALA_OK;
}

hala_status_t hala_quantum_rewrite_stage_trace_format(
    const hala_quantum_rewrite_stage_trace_t* trace,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    if (!trace) {
        return HALA_ERR_NULL_PTR;
    }
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "stage_index=%lld\n"
                                   "operation_count_before=%lld\n"
                                   "operation_count_after=%lld\n"
                                   "gate_application_count=%lld\n"
                                   "multiply_accumulate_count=%lld\n"
                                   "output_norm_l2_sq=%.17g\n"
                                   "output_trace_real=%.17g\n"
                                   "target_count=%d\n"
                                   "used_fallback=%d\n"
                                   "stage_id=%s\n"
                                   "diagnostic_tag=%s\n"
                                   "note=%s\n",
                                   (long long)trace->stage_index,
                                   (long long)trace->operation_count_before,
                                   (long long)trace->operation_count_after,
                                   (long long)trace->gate_application_count,
                                   (long long)trace->multiply_accumulate_count,
                                   trace->output_norm_l2_sq,
                                   trace->output_trace_real,
                                   trace->target_count,
                                   trace->used_fallback,
                                   trace->stage_id,
                                   trace->diagnostic_tag,
                                   trace->note);
}

static const char* const g_hala_quantum_public_capabilities[] = {
    "state_vector_object",
    "density_matrix_object",
    "stabilizer_state_object",
    "sparse_state_object",
    "state_snapshot_object",
    "circuit_engineering_package_object",
    "formal_metadata_header",
    "formal_workspace_record",
    "measurement_archive_object",
    "noise_model_template_object",
    "variational_experiment_record_object",
    "openqasm3_boundary",
    "qir_boundary"
};

static const char* const g_hala_quantum_required_public_capabilities[] = {
    "state_vector_object",
    "density_matrix_object",
    "stabilizer_state_object",
    "sparse_state_object",
    "state_snapshot_object",
    "circuit_engineering_package_object",
    "formal_metadata_header",
    "formal_workspace_record",
    "measurement_archive_object",
    "noise_model_template_object",
    "variational_experiment_record_object",
    "openqasm3_boundary",
    "qir_boundary"
};

static const char* const g_hala_quantum_internal_validation_capabilities[] = {
    "complex_gate_matrix_update_core",
    "circuit_rewrite_execution_chain",
    "density_matrix_noise_propagation_preflight",
    "avx2_complex_gate_assessment",
    "avx512_batch_evolution_assessment",
    "gpu_state_update_assessment"
};

static const char* const g_hala_quantum_required_delivery_categories[] = {
    "function",
    "performance",
    "diagnostic",
    "documentation",
    "template",
    "public_sample"
};

static const char* const g_hala_quantum_required_promotion_tracks[] = {
    "complex_gate_matrix_update_core",
    "circuit_rewrite_execution_chain"
};

static const char* const g_hala_quantum_required_module_relation_peers[] = {
    "circuit_modeling_validation",
    "gate_noise_simulation",
    "qiskit",
    "runtime.error_model"
};

static const char* const g_hala_quantum_docs_required[] = {
    "formal_object_semantics",
    "acceptance_samples",
    "template_assets",
    "public_examples",
    "hardware_evaluation_plan",
    "external_bridge_exit_plan"
};

static const char* const g_hala_quantum_runtime_alignment[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
    "optim.autodiff_escalation",
    "scheduler.simd_gpu_promotion"
};

static const char* const g_hala_quantum_integration_targets[] = {
    "desktop_shell_workspace",
    "task_scheduler",
    "project_engineering_space",
    "unified_visualization",
    "unified_reporting",
    "unified_database_consumers"
};

static const char* const g_hala_quantum_reference_profiles[] = {
    "qiskit_workflow_reference",
    "cirq_object_model_reference",
    "qutip_capability_threshold"
};

static const char* const g_hala_quantum_hardware_lanes[] = {
    "avx2_complex_gate_update",
    "avx512_batch_circuit_evolution",
    "gpu_state_vector_update",
    "low_end_cpu_fallback"
};

static const hala_quantum_formal_object_t g_hala_quantum_formal_objects[] = {
    {
        "unified_quantum_state",
        "Unified Quantum State",
        "workspace/quantum/formal_objects/unified_quantum_state",
        HALA_QUANTUM_ASSET_STATE,
        HALA_QUANTUM_STORAGE_MASK_ALL_STATES,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "circuit_modeling_validation,gate_noise_simulation,variational_algorithm_experiment",
        "desktop_shell_workspace,task_scheduler,project_engineering_space",
        "quantum.state,quantum.acceptance"
    },
    {
        "state_snapshot_asset",
        "State Snapshot Asset",
        "workspace/quantum/formal_objects/state_snapshot_asset",
        HALA_QUANTUM_ASSET_SNAPSHOT,
        HALA_QUANTUM_STORAGE_MASK_ALL_STATES,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "circuit_modeling_validation,gate_noise_simulation,variational_algorithm_experiment",
        "desktop_shell_workspace,project_engineering_space,unified_reporting",
        "quantum.snapshot,quantum.state"
    },
    {
        "measurement_archive_asset",
        "Measurement Archive Asset",
        "workspace/quantum/formal_objects/measurement_archive_asset",
        HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE,
        HALA_QUANTUM_STORAGE_MASK_ALL_STATES,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "gate_noise_simulation,variational_algorithm_experiment,circuit_modeling_validation",
        "desktop_shell_workspace,unified_reporting,unified_database_consumers",
        "quantum.measurement,quantum.state"
    },
    {
        "noise_model_template_asset",
        "Noise Model Template Asset",
        "src/hala/quantum/assets/quantum_noise_model_templates.json",
        HALA_QUANTUM_ASSET_NOISE_TEMPLATE,
        HALA_QUANTUM_STORAGE_MASK_DENSITY_MATRIX | HALA_QUANTUM_STORAGE_MASK_STATE_VECTOR,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "gate_noise_simulation,variational_algorithm_experiment",
        "project_engineering_space,unified_reporting,unified_database_consumers",
        "quantum.noise.template,quantum.measurement"
    },
    {
        "variational_experiment_record_asset",
        "Variational Experiment Record Asset",
        "workspace/quantum/formal_objects/variational_experiment_record_asset",
        HALA_QUANTUM_ASSET_VARIATIONAL_RECORD,
        HALA_QUANTUM_STORAGE_MASK_SPARSE_STATE | HALA_QUANTUM_STORAGE_MASK_STATE_VECTOR,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "variational_algorithm_experiment",
        "desktop_shell_workspace,project_engineering_space,unified_database_consumers",
        "quantum.variational,quantum.measurement"
    },
    {
        "circuit_engineering_package_asset",
        "Circuit Engineering Package Asset",
        "src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
        HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE,
        HALA_QUANTUM_STORAGE_MASK_ALL_STATES,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "circuit_modeling_validation,gate_noise_simulation,variational_algorithm_experiment",
        "desktop_shell_workspace,task_scheduler,project_engineering_space,unified_visualization,unified_reporting,unified_database_consumers",
        "quantum.circuit.package,quantum.state"
    }
};

static const hala_quantum_workflow_contract_t g_hala_quantum_workflows[] = {
    {
        "circuit_modeling_validation",
        "Circuit Modeling Validation",
        "circuit_engineering_package_asset,unified_quantum_state,state_snapshot_asset",
        "state_snapshot_asset,measurement_archive_asset",
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "gate_noise_simulation",
        "Gate Noise Simulation",
        "circuit_engineering_package_asset,unified_quantum_state,noise_model_template_asset,measurement_archive_asset",
        "measurement_archive_asset,noise_model_template_asset",
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "variational_algorithm_experiment",
        "Variational Algorithm Experiment",
        "circuit_engineering_package_asset,unified_quantum_state,measurement_archive_asset,variational_experiment_record_asset",
        "state_snapshot_asset,measurement_archive_asset,variational_experiment_record_asset",
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE
    }
};

static const hala_quantum_acceptance_gate_contract_t g_hala_quantum_acceptance_gates[] = {
    {
        "state_fidelity_correctness",
        HALA_QUANTUM_GATE_CORRECTNESS,
        "state_fidelity",
        ">=",
        0.999999,
        "ratio",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector"
    },
    {
        "norm_error_correctness",
        HALA_QUANTUM_GATE_CORRECTNESS,
        "norm_error",
        "<=",
        1.0e-9,
        "l2_error",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector,src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz"
    },
    {
        "trace_error_correctness",
        HALA_QUANTUM_GATE_CORRECTNESS,
        "trace_error",
        "<=",
        1.0e-9,
        "trace_error",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_density_with_noise"
    },
    {
        "dense_scale_floor",
        HALA_QUANTUM_GATE_SCALE,
        "dense_qubit_capacity",
        ">=",
        8.0,
        "qubits",
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"
    },
    {
        "sparse_scale_floor",
        HALA_QUANTUM_GATE_SCALE,
        "sparse_terms",
        ">=",
        1.0,
        "terms",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz"
    },
    {
        "sampling_confidence",
        HALA_QUANTUM_GATE_NOISE_AND_SAMPLING,
        "sampling_confidence",
        ">=",
        0.95,
        "ratio",
        "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell,src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2"
    },
    {
        "measurement_shots",
        HALA_QUANTUM_GATE_NOISE_AND_SAMPLING,
        "measurement_shots",
        ">=",
        1024.0,
        "shots",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector,src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2"
    },
    {
        "avx2_promotion_target",
        HALA_QUANTUM_GATE_PERFORMANCE,
        "avx2_gate_update_speedup",
        ">=",
        1.15,
        "speedup",
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"
    },
    {
        "low_end_fallback_regression",
        HALA_QUANTUM_GATE_PERFORMANCE,
        "low_end_fallback_regression",
        "<=",
        0.05,
        "ratio",
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"
    }
};

static const hala_quantum_template_asset_t g_hala_quantum_template_assets[] = {
    {
        "quantum_circuit_engineering_package_template",
        "baseline_workspace_asset",
        "circuit_modeling_validation",
        "src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "qiskit_workflow_reference"
    },
    {
        "quantum_noise_model_templates",
        "noise_diagnostics_traceable",
        "gate_noise_simulation",
        "src/hala/quantum/assets/quantum_noise_model_templates.json",
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "qutip_capability_threshold"
    },
    {
        "quantum_acceptance_samples",
        "foundation_acceptance_suite",
        "circuit_modeling_validation",
        "src/hala/quantum/assets/quantum_acceptance_samples.json",
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "qutip_capability_threshold"
    },
    {
        "quantum_public_examples",
        "official_workspace_examples",
        "variational_algorithm_experiment",
        "src/hala/quantum/assets/quantum_public_examples.json",
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "cirq_object_model_reference"
    },
    {
        "external_bridge_exit_plan",
        "bridge_exit",
        "gate_noise_simulation",
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        "qiskit_workflow_reference"
    },
    {
        "hardware_promotion_plan",
        "hardware_assessment",
        "gate_noise_simulation",
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        "qutip_capability_threshold"
    }
};

static const hala_quantum_stage_deliverable_t g_hala_quantum_stage_deliverables[] = {
    {
        "foundation_function_contracts",
        "function",
        "workspace/quantum/formal_objects",
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "quantum_algorithm_researcher,quantum_simulation_engineer"
    },
    {
        "foundation_performance_baseline",
        "performance",
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "quantum_simulation_engineer"
    },
    {
        "foundation_diagnostic_contracts",
        "diagnostics",
        "workspace/quantum/formal_objects/diagnostic_contracts",
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "quantum_algorithm_researcher,quantum_simulation_engineer"
    },
    {
        "foundation_reference_documentation",
        "documentation",
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "quantum_algorithm_researcher,quantum_simulation_engineer"
    },
    {
        "foundation_template_assets",
        "templates",
        "src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "quantum_algorithm_researcher,quantum_simulation_engineer"
    },
    {
        "foundation_public_samples",
        "public_samples",
        "src/hala/quantum/assets/quantum_public_examples.json",
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE,
        "quantum_algorithm_researcher,quantum_simulation_engineer"
    }
};

static const hala_quantum_external_bridge_t g_hala_quantum_external_bridges[] = {
    {
        "qiskit_workflow_bridge",
        "Qiskit",
        "workflow organization, import_export compatibility, and acceptance crosscheck only",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        "promote HaLa-owned circuit package, state, snapshot, and measurement assets before first_usable",
        "no production workflow depends on Qiskit runtime objects after foundation_freeze"
    },
    {
        "cirq_object_model_bridge",
        "Cirq",
        "object model wording, template ergonomics, and user prompt comparison only",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        "keep Cirq as a migration reference while formal HaLa object names stay authoritative",
        "public workspace bundles no longer require Cirq-side naming or packaging references"
    },
    {
        "qutip_capability_bridge",
        "QuTiP",
        "capability threshold, test corpus, and format compatibility reference only",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        "retain only acceptance thresholds after HaLa-owned density-matrix and sparse-state baselines are complete",
        "capability validation and interoperability evidence are produced only from HaLa-owned assets"
    }
};

static const hala_quantum_capability_promotion_t g_hala_quantum_promotion_tracks[] = {
    {
        "complex_gate_matrix_update_core",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_QUANTUM_STAGE_FIRST_USABLE,
        HALA_QUANTUM_STAGE_FIRST_USABLE,
        "hala_owned_complex_gate_matrix_update",
        "state_fidelity_correctness,dense_scale_floor,avx2_promotion_target,low_end_fallback_regression",
        "numeric.special_function_core,scheduler.simd_gpu_promotion,runtime.error_model",
        "complex_gate_kernel_benchmark,diagnostic_trace_contract,circuit_package_rewrite_evidence",
        "HaLa-owned complex gate kernels must become the default execution path with low-end fallback intact."
    },
    {
        "circuit_rewrite_execution_chain",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_QUANTUM_STAGE_FIRST_USABLE,
        HALA_QUANTUM_STAGE_FIRST_USABLE,
        "stable_quantum_circuit_rewrite_chain",
        "state_fidelity_correctness,sampling_confidence",
        "runtime.diagnostic_tags,project_engineering_space,unified_reporting",
        "rewrite_chain_trace,workspace_compare_anchor,reporting_artifacts",
        "Each rewrite stage must be preserved as a diagnosable chain inside the circuit engineering package."
    },
    {
        "density_matrix_noise_propagation_preflight",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_STAGE_CROSS_MODULE,
        "density_matrix_noise_propagation_mainline",
        "trace_error_correctness,sampling_confidence",
        "runtime.error_model,project_engineering_space,unified_database_consumers",
        "noise_template_trace,density_matrix_regression_pack,cross_module_validation_report",
        "Noise propagation must be bound to circuit modeling and gate-noise simulation workflows with traceable assets."
    },
    {
        "avx2_complex_gate_assessment",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_STAGE_PERFORMANCE_CLOSURE,
        "avx2_complex_gate_update",
        "avx2_promotion_target,low_end_fallback_regression",
        "scheduler.simd_gpu_promotion,runtime.error_model",
        "avx2_benchmark_sheet,cpu_fallback_regression_report",
        "AVX2 enters the mainline only when user-visible speedup exceeds the frozen target without breaking fallback behavior."
    },
    {
        "avx512_batch_evolution_assessment",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_STAGE_PERFORMANCE_CLOSURE,
        "avx512_batch_circuit_evolution",
        "low_end_fallback_regression",
        "scheduler.simd_gpu_promotion,project_engineering_space",
        "high_end_batch_lane_report,degradation_path_spec",
        "High-end AVX-512 batching must ship with an explicit stable downgrade path on non-AVX-512 machines."
    },
    {
        "gpu_state_update_assessment",
        HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        HALA_QUANTUM_STAGE_PERFORMANCE_CLOSURE,
        "gpu_state_vector_update",
        "low_end_fallback_regression",
        "scheduler.simd_gpu_promotion,project_engineering_space,unified_reporting",
        "gpu_lane_benchmark,device_fallback_contract",
        "GPU promotion must publish both the acceleration lane and the low-configuration fallback contract."
    }
};

static const hala_quantum_module_relation_t g_hala_quantum_module_relations[] = {
    {
        "circuit_modeling_validation_relation",
        "circuit_modeling_validation",
        "circuit package, state snapshot, and acceptance sample reuse",
        "quantum state representation emits formal state and snapshot assets consumable by circuit modeling and validation",
        "runtime.error_model,project_engineering_space,unified_visualization",
        "quantum_circuit_engineering_package_template,quantum_acceptance_samples,quantum_public_examples"
    },
    {
        "gate_noise_simulation_relation",
        "gate_noise_simulation",
        "density matrix propagation, measurement archives, and noise templates",
        "noise-ready state objects, measurement archives, and noise templates are formal outputs of the same engineering workspace",
        "runtime.error_model,unified_reporting,unified_database_consumers",
        "quantum_noise_model_templates,quantum_public_examples,quantum_acceptance_samples"
    },
    {
        "qiskit_reference_relation",
        "qiskit",
        "workflow cross-check, migration reference, and import-export comparison only",
        "Qiskit remains an acceptance and migration reference and is not allowed to become a production runtime dependency",
        "external_bridge_exit_plan,project_engineering_space",
        "quantum_circuit_engineering_package_template,quantum_foundation_freeze_manifest"
    },
    {
        "runtime_error_model_relation",
        "runtime.error_model",
        "status families, diagnostic tags, and failure explanations",
        "quantum objects reuse the unified runtime and error model instead of creating a parallel exception language",
        "runtime.error_model,runtime.diagnostic_tags,memory.object_pool",
        "quantum_foundation_freeze_manifest,quantum_public_examples"
    }
};

static const hala_quantum_public_example_t g_hala_quantum_public_examples[] = {
    {
        "example.teaching.bell",
        "teaching_visualization",
        "circuit_modeling_validation,teaching_visualization",
        "package.teaching.bell.v1",
        "state.teaching.bell.v1",
        "snapshot.teaching.bell.step3.v1",
        "measurement.teaching.bell.v1",
        "noise.readout.2q.v1",
        "variational.teaching.bell.v1",
        "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
        1
    },
    {
        "example.vqe.h2",
        "variational_quantum_chemistry",
        "variational_algorithm_experiment,gate_noise_simulation",
        "package.vqe.h2.v1",
        "state.vqe.h2.sparse.v1",
        "snapshot.vqe.h2.iter12.v1",
        "measurement.vqe.h2.iter12.v1",
        "noise.amplitude_damping.1q.v1",
        "variational.vqe.h2.v1",
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        1
    }
};

static const hala_quantum_acceptance_case_t g_hala_quantum_acceptance_cases[] = {
    {
        "bell_state_vector",
        "teaching_visualization",
        "circuit_modeling_validation,teaching_visualization",
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        1,
        "state_fidelity,norm_error",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector"
    },
    {
        "bell_density_with_noise",
        "gate_noise_simulation",
        "gate_noise_simulation",
        HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
        1,
        "trace_error,sampling_confidence",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_density_with_noise"
    },
    {
        "ghz_stabilizer",
        "circuit_modeling_validation",
        "circuit_modeling_validation,gate_noise_simulation",
        HALA_QUANTUM_STORAGE_STABILIZER,
        0,
        "norm_error,diagnostic_traceability",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#ghz_stabilizer"
    },
    {
        "vqe_sparse_ansatz",
        "variational_algorithm_experiment",
        "variational_algorithm_experiment",
        HALA_QUANTUM_STORAGE_SPARSE_STATE,
        1,
        "norm_error,measurement_shots",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz"
    }
};

static const hala_quantum_workspace_entry_t g_hala_quantum_workspace_entry = {
    "workspace.quantum.state_representation.foundation",
    HALA_QUANTUM_FOUNDATION_PACKET_ID,
    "example.teaching.bell,example.vqe.h2",
    "bell_state_vector,bell_density_with_noise,ghz_stabilizer,vqe_sparse_ansatz",
    "desktop_shell_workspace,task_scheduler,project_engineering_space,unified_visualization,unified_reporting,unified_database_consumers",
    "workspace/quantum/foundation_bundle"
};

static const hala_quantum_workspace_artifact_t g_hala_quantum_workspace_artifacts[] = {
    {
        "package.teaching.bell.v1",
        HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE,
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        "teaching_bell_package",
        "workspace/quantum/examples/teaching_bell",
        "teaching_visualization",
        "circuit_modeling_validation,teaching_visualization",
        "example.teaching.bell",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
        "circuit_modeling_validation,teaching_visualization",
        "quantum.circuit.package",
        "example.teaching.bell,quantum.circuit.package",
        1
    },
    {
        "state.teaching.bell.v1",
        HALA_QUANTUM_ASSET_STATE,
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        "bell_state",
        "workspace/quantum/examples/teaching_bell/state.json",
        "teaching_visualization",
        "circuit_modeling_validation,teaching_visualization",
        "example.teaching.bell",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
        "circuit_modeling_validation,teaching_visualization",
        "quantum.state",
        "example.teaching.bell,quantum.state",
        1
    },
    {
        "snapshot.teaching.bell.step3.v1",
        HALA_QUANTUM_ASSET_SNAPSHOT,
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        "bell_after_entangler",
        "workspace/quantum/examples/teaching_bell/snapshot.json",
        "teaching_visualization",
        "circuit_modeling_validation,teaching_visualization",
        "example.teaching.bell",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
        "circuit_modeling_validation,teaching_visualization",
        "quantum.snapshot",
        "example.teaching.bell,state.teaching.bell.v1,quantum.snapshot",
        1
    },
    {
        "measurement.teaching.bell.v1",
        HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE,
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        "bell_measurements",
        "workspace/quantum/examples/teaching_bell/measurements.json",
        "teaching_visualization",
        "circuit_modeling_validation,teaching_visualization,measurement_sampling",
        "example.teaching.bell",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
        "circuit_modeling_validation,teaching_visualization,measurement_sampling",
        "quantum.measurement",
        "example.teaching.bell,snapshot.teaching.bell.step3.v1,quantum.measurement",
        1
    },
    {
        "noise.readout.2q.v1",
        HALA_QUANTUM_ASSET_NOISE_TEMPLATE,
        HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
        "two_qubit_readout_bias",
        "workspace/quantum/noise/readout_2q.json",
        "measurement_sampling",
        "circuit_modeling_validation,teaching_visualization,gate_noise_simulation",
        "example.teaching.bell",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
        "circuit_modeling_validation,teaching_visualization,gate_noise_simulation",
        "quantum.noise.template",
        "example.teaching.bell,quantum.noise.template",
        1
    },
    {
        "variational.teaching.bell.v1",
        HALA_QUANTUM_ASSET_VARIATIONAL_RECORD,
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        "teaching_reference_record",
        "workspace/quantum/examples/teaching_bell/variational.json",
        "teaching_visualization",
        "circuit_modeling_validation,teaching_visualization,variational_algorithm_experiment",
        "example.teaching.bell",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
        "circuit_modeling_validation,teaching_visualization,variational_algorithm_experiment",
        "quantum.variational",
        "example.teaching.bell,package.teaching.bell.v1,quantum.variational",
        1
    },
    {
        "package.vqe.h2.v1",
        HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE,
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        "vqe_h2_package",
        "workspace/quantum/examples/vqe_h2",
        "variational_quantum_chemistry",
        "variational_algorithm_experiment,gate_noise_simulation",
        "example.vqe.h2",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        "variational_algorithm_experiment,gate_noise_simulation",
        "quantum.circuit.package",
        "example.vqe.h2,quantum.circuit.package",
        1
    },
    {
        "state.vqe.h2.sparse.v1",
        HALA_QUANTUM_ASSET_STATE,
        HALA_QUANTUM_STORAGE_SPARSE_STATE,
        "h2_sparse_ansatz",
        "workspace/quantum/examples/vqe_h2/state.json",
        "variational_quantum_chemistry",
        "variational_algorithm_experiment,gate_noise_simulation",
        "example.vqe.h2",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        "variational_algorithm_experiment,gate_noise_simulation",
        "quantum.state",
        "example.vqe.h2,quantum.state",
        1
    },
    {
        "snapshot.vqe.h2.iter12.v1",
        HALA_QUANTUM_ASSET_SNAPSHOT,
        HALA_QUANTUM_STORAGE_SPARSE_STATE,
        "h2_iter12_state",
        "workspace/quantum/examples/vqe_h2/snapshot.json",
        "variational_quantum_chemistry",
        "variational_algorithm_experiment,gate_noise_simulation",
        "example.vqe.h2",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        "variational_algorithm_experiment,gate_noise_simulation",
        "quantum.snapshot",
        "example.vqe.h2,state.vqe.h2.sparse.v1,quantum.snapshot",
        1
    },
    {
        "measurement.vqe.h2.iter12.v1",
        HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE,
        HALA_QUANTUM_STORAGE_SPARSE_STATE,
        "h2_iter12_measurements",
        "workspace/quantum/examples/vqe_h2/measurements.json",
        "variational_quantum_chemistry",
        "variational_algorithm_experiment,gate_noise_simulation,measurement_sampling",
        "example.vqe.h2",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        "variational_algorithm_experiment,gate_noise_simulation,measurement_sampling",
        "quantum.measurement",
        "example.vqe.h2,snapshot.vqe.h2.iter12.v1,quantum.measurement",
        1
    },
    {
        "noise.amplitude_damping.1q.v1",
        HALA_QUANTUM_ASSET_NOISE_TEMPLATE,
        HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
        "single_qubit_amplitude_damping",
        "workspace/quantum/noise/amplitude_damping_1q.json",
        "gate_noise_simulation",
        "variational_algorithm_experiment,gate_noise_simulation",
        "example.vqe.h2",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        "variational_algorithm_experiment,gate_noise_simulation",
        "quantum.noise.template",
        "example.vqe.h2,quantum.noise.template",
        1
    },
    {
        "variational.vqe.h2.v1",
        HALA_QUANTUM_ASSET_VARIATIONAL_RECORD,
        HALA_QUANTUM_STORAGE_SPARSE_STATE,
        "h2_vqe_record",
        "workspace/quantum/examples/vqe_h2/variational.json",
        "variational_quantum_chemistry",
        "variational_algorithm_experiment,gate_noise_simulation",
        "example.vqe.h2",
        "public_example",
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        "variational_algorithm_experiment,gate_noise_simulation",
        "quantum.variational",
        "example.vqe.h2,package.vqe.h2.v1,quantum.variational",
        1
    },
    {
        "state.bell.v1",
        HALA_QUANTUM_ASSET_STATE,
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        "bell_state",
        "workspace/quantum/acceptance/bell_state_vector.json",
        "teaching_visualization",
        "circuit_modeling_validation,teaching_visualization",
        "bell_state_vector",
        "acceptance_case",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector",
        "circuit_modeling_validation,teaching_visualization",
        "quantum.state",
        "bell_state_vector,quantum.state",
        1
    },
    {
        "state.bell_density.v1",
        HALA_QUANTUM_ASSET_STATE,
        HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
        "bell_density_matrix",
        "workspace/quantum/acceptance/bell_density_with_noise.json",
        "gate_noise_simulation",
        "gate_noise_simulation",
        "bell_density_with_noise",
        "acceptance_case",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_density_with_noise",
        "gate_noise_simulation",
        "quantum.state",
        "bell_density_with_noise,quantum.state",
        1
    },
    {
        "state.ghz_stabilizer.v1",
        HALA_QUANTUM_ASSET_STATE,
        HALA_QUANTUM_STORAGE_STABILIZER,
        "ghz_stabilizer",
        "workspace/quantum/acceptance/ghz_stabilizer.json",
        "circuit_modeling_validation",
        "circuit_modeling_validation,gate_noise_simulation",
        "ghz_stabilizer",
        "acceptance_case",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#ghz_stabilizer",
        "circuit_modeling_validation,gate_noise_simulation",
        "quantum.state",
        "ghz_stabilizer,quantum.state",
        0
    },
    {
        "state.vqe_sparse.v1",
        HALA_QUANTUM_ASSET_STATE,
        HALA_QUANTUM_STORAGE_SPARSE_STATE,
        "vqe_sparse_ansatz",
        "workspace/quantum/acceptance/vqe_sparse_ansatz.json",
        "variational_algorithm_experiment",
        "variational_algorithm_experiment",
        "vqe_sparse_ansatz",
        "acceptance_case",
        "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz",
        "variational_algorithm_experiment",
        "quantum.state",
        "vqe_sparse_ansatz,quantum.state",
        1
    }
};

static const hala_quantum_metric_observation_t g_hala_quantum_acceptance_baseline_observations[] = {
    {
        "state_fidelity",
        1.0,
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector"
    },
    {
        "norm_error",
        0.0,
        "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz"
    },
    {
        "trace_error",
        0.0,
        "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_density_with_noise"
    },
    {
        "dense_qubit_capacity",
        8.0,
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"
    },
    {
        "sparse_terms",
        3.0,
        "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz"
    },
    {
        "sampling_confidence",
        0.984375,
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2"
    },
    {
        "measurement_shots",
        4096.0,
        "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2"
    },
    {
        "avx2_gate_update_speedup",
        1.15,
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"
    },
    {
        "low_end_fallback_regression",
        0.03,
        "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"
    }
};

static const hala_quantum_archive_asset_info_t g_hala_quantum_archive_assets[] = {
    {
        "quantum_foundation_freeze_manifest",
        "quantum_foundation_freeze_manifest.json"
    },
    {
        "quantum_acceptance_samples",
        "quantum_acceptance_samples.json"
    },
    {
        "quantum_noise_model_templates",
        "quantum_noise_model_templates.json"
    },
    {
        "quantum_circuit_engineering_package_template",
        "quantum_circuit_engineering_package_template.json"
    },
    {
        "quantum_public_examples",
        "quantum_public_examples.json"
    }
};

static hala_quantum_asset_manifest_entry_t
    s_hala_quantum_asset_manifest[HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_archive_assets)];
static int s_hala_quantum_asset_manifest_ready = 0;

static const hala_quantum_foundation_packet_t g_hala_quantum_foundation_packet = {
    HALA_QUANTUM_FOUNDATION_PACKET_ID,
    HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
    HALA_QUANTUM_SCHEMA_MAJOR,
    HALA_QUANTUM_SCHEMA_MINOR,
    HALA_QUANTUM_SCHEMA_PATCH,
    HALA_QUANTUM_FOUNDATION_VERSION_TAG,
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_capabilities),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_internal_validation_capabilities),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_runtime_alignment),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_integration_targets),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_reference_profiles),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_hardware_lanes),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workflows),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_gates),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_template_assets),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_stage_deliverables),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_external_bridges),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_promotion_tracks),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_module_relations),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_examples),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_cases),
    HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_baseline_observations),
    1u
};

static const hala_quantum_phase_progression_step_t g_hala_quantum_phase_progression[] = {
    {
        HALA_QUANTUM_STAGE_FOUNDATION_FREEZE,
        "Freeze the formal state, measurement, noise, and workspace bundle contracts."
    },
    {
        HALA_QUANTUM_STAGE_FIRST_USABLE,
        "Promote HaLa-owned gate execution and rewrite-chain paths into stable public workflows."
    },
    {
        HALA_QUANTUM_STAGE_CROSS_MODULE,
        "Bind noise propagation and archived evidence into cross-module reporting and data consumers."
    },
    {
        HALA_QUANTUM_STAGE_PERFORMANCE_CLOSURE,
        "Graduate SIMD and GPU lanes with explicit fallback guarantees and user-visible speedup evidence."
    },
    {
        HALA_QUANTUM_STAGE_INDUSTRY_TEMPLATE,
        "Package repeatable domain templates around the stabilized runtime and bundle surfaces."
    },
    {
        HALA_QUANTUM_STAGE_LONG_TERM_MAINTENANCE,
        "Sustain compatibility, regression archives, and bridge retirement without reopening the frozen contract."
    }
};

static const char* hala_quantum_foundation_string_at(const char* const* values,
                                                     size_t count,
                                                     size_t index) {
    if (index >= count) {
        return NULL;
    }
    return values[index];
}

static const void* hala_quantum_foundation_struct_at(const void* values,
                                                     size_t stride,
                                                     size_t count,
                                                     size_t index) {
    if (index >= count) {
        return NULL;
    }
    return (const uint8_t*)values + (stride * index);
}

static int hala_quantum_mkdir_single(const char* path) {
#if defined(_WIN32)
    return _mkdir(path);
#else
    return mkdir(path, 0777);
#endif
}

static hala_status_t hala_quantum_ensure_directory_recursive(const char* path) {
    char temp[HALA_QUANTUM_FILE_PATH_MAX];
    size_t index;
    size_t length;

    if (!path || path[0] == '\0') {
        return HALA_OK;
    }

    length = strlen(path);
    if (length >= sizeof(temp)) {
        return HALA_ERR_OVERFLOW;
    }
    memcpy(temp, path, length + 1u);
    for (index = 0u; index < length; ++index) {
        if (temp[index] != '/' && temp[index] != '\\') {
            continue;
        }
        if (index == 0u || (index == 2u && temp[1] == ':')) {
            continue;
        }
        temp[index] = '\0';
        if (temp[0] != '\0') {
            int status = hala_quantum_mkdir_single(temp);
            if (status != 0 && errno != EEXIST) {
                return HALA_ERR_IO;
            }
        }
        temp[index] = '/';
    }
    if (temp[0] != '\0') {
        int status = hala_quantum_mkdir_single(temp);
        if (status != 0 && errno != EEXIST) {
            return HALA_ERR_IO;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_quantum_ensure_parent_directory(const char* file_path) {
    char temp[HALA_QUANTUM_FILE_PATH_MAX];
    char* last_separator;
    size_t length;

    if (!file_path) {
        return HALA_ERR_NULL_PTR;
    }
    length = strlen(file_path);
    if (length >= sizeof(temp)) {
        return HALA_ERR_OVERFLOW;
    }
    memcpy(temp, file_path, length + 1u);

    last_separator = strrchr(temp, '/');
    if (!last_separator) {
        last_separator = strrchr(temp, '\\');
    }
    if (!last_separator) {
        return HALA_OK;
    }
    *last_separator = '\0';
    return hala_quantum_ensure_directory_recursive(temp);
}

static hala_status_t hala_quantum_open_text_file(const char* path, FILE** out_file) {
    FILE* file;

    if (!path || !out_file) {
        return HALA_ERR_NULL_PTR;
    }
    if (hala_quantum_ensure_parent_directory(path) != HALA_OK) {
        return HALA_ERR_IO;
    }
    file = fopen(path, "wb");
    if (!file) {
        return HALA_ERR_IO;
    }
    *out_file = file;
    return HALA_OK;
}

static hala_status_t hala_quantum_close_file(FILE* file, hala_status_t status) {
    if (file && fclose(file) != 0 && status == HALA_OK) {
        return HALA_ERR_IO;
    }
    return status;
}

static hala_status_t hala_quantum_write_text_file(const char* path,
                                                  const void* data,
                                                  size_t size) {
    FILE* file = NULL;
    hala_status_t status;

    if (!path || (size > 0u && !data)) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_quantum_open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    if (size > 0u && fwrite(data, 1u, size, file) != size) {
        status = HALA_ERR_IO;
    }
    return hala_quantum_close_file(file, status);
}

static int hala_quantum_path_exists(const char* path) {
    FILE* file;

    if (!path || path[0] == '\0') {
        return 0;
    }
    file = fopen(path, "rb");
    if (!file) {
        return 0;
    }
    fclose(file);
    return 1;
}

static hala_status_t hala_quantum_join_path(char* buffer,
                                            size_t capacity,
                                            const char* lhs,
                                            const char* rhs) {
    int count;
    const char* separator = "";
    size_t lhs_length;

    if (!buffer || !lhs || !rhs) {
        return HALA_ERR_NULL_PTR;
    }
    lhs_length = strlen(lhs);
    if (lhs_length > 0u && lhs[lhs_length - 1u] != '/' && lhs[lhs_length - 1u] != '\\') {
        separator = "/";
    }
    count = snprintf(buffer, capacity, "%s%s%s", lhs, separator, rhs);
    if (count < 0 || (size_t)count >= capacity) {
        return HALA_ERR_OVERFLOW;
    }
    return HALA_OK;
}

static hala_status_t hala_quantum_get_current_directory(char* buffer, size_t capacity) {
    if (!buffer || capacity == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
#if defined(_WIN32)
    if (_getcwd(buffer, (int)capacity) == NULL) {
        return HALA_ERR_IO;
    }
#else
    if (getcwd(buffer, capacity) == NULL) {
        return HALA_ERR_IO;
    }
#endif
    return HALA_OK;
}

static int hala_quantum_trim_path_to_parent(char* path) {
    char* last_forward;
    char* last_backward;
    char* last_separator;
    size_t length;

    if (!path || path[0] == '\0') {
        return 0;
    }

    length = strlen(path);
    while (length > 0u && (path[length - 1u] == '/' || path[length - 1u] == '\\')) {
        if (length == 1u || (length == 3u && path[1] == ':')) {
            return 0;
        }
        path[length - 1u] = '\0';
        length -= 1u;
    }

    last_forward = strrchr(path, '/');
    last_backward = strrchr(path, '\\');
    last_separator =
        (last_forward != NULL && (last_backward == NULL || last_forward > last_backward))
            ? last_forward
            : last_backward;
    if (!last_separator) {
        return 0;
    }
    if (last_separator == path) {
        path[1] = '\0';
        return 1;
    }
    if (last_separator == path + 2 && path[1] == ':') {
        path[3] = '\0';
        return 1;
    }
    *last_separator = '\0';
    return 1;
}

static hala_status_t hala_quantum_resolve_asset_root_from_base(char* base_path,
                                                               char* out_asset_root,
                                                               size_t out_capacity) {
    char candidate[HALA_QUANTUM_FILE_PATH_MAX];
    char probe[HALA_QUANTUM_FILE_PATH_MAX];

    if (!base_path || !out_asset_root || out_capacity == 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    while (base_path[0] != '\0') {
        if (hala_quantum_join_path(candidate,
                                   sizeof(candidate),
                                   base_path,
                                   "src/hala/quantum/assets") == HALA_OK &&
            hala_quantum_join_path(probe,
                                   sizeof(probe),
                                   candidate,
                                   g_hala_quantum_archive_assets[0].file_name) == HALA_OK &&
            hala_quantum_path_exists(probe)) {
            hala_quantum_copy_string(out_asset_root, out_capacity, candidate);
            return HALA_OK;
        }
        if (!hala_quantum_trim_path_to_parent(base_path)) {
            break;
        }
    }
    return HALA_ERR_IO;
}

static hala_status_t hala_quantum_locate_asset_root(char* out_asset_root, size_t out_capacity) {
    char cwd[HALA_QUANTUM_FILE_PATH_MAX];
    char probe[HALA_QUANTUM_FILE_PATH_MAX];
    const char* env_asset_root = getenv("HALA_QUANTUM_ASSET_ROOT");

    if (!out_asset_root || out_capacity == 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    if (env_asset_root != NULL && env_asset_root[0] != '\0') {
        if (hala_quantum_join_path(probe,
                                   sizeof(probe),
                                   env_asset_root,
                                   g_hala_quantum_archive_assets[0].file_name) == HALA_OK &&
            hala_quantum_path_exists(probe)) {
            hala_quantum_copy_string(out_asset_root, out_capacity, env_asset_root);
            return HALA_OK;
        }
    }

    if (hala_quantum_get_current_directory(cwd, sizeof(cwd)) != HALA_OK) {
        return HALA_ERR_IO;
    }
    return hala_quantum_resolve_asset_root_from_base(cwd, out_asset_root, out_capacity);
}

static uint32_t hala_quantum_sha256_rotr32(uint32_t value, uint32_t shift) {
    return (value >> shift) | (value << (32u - shift));
}

static void hala_quantum_sha256_hex(const void* data,
                                    size_t size,
                                    char digest_hex[HALA_QUANTUM_DIGEST_HEX_MAX]) {
    static const uint32_t initial_state[8] = {
        UINT32_C(0x6a09e667), UINT32_C(0xbb67ae85), UINT32_C(0x3c6ef372), UINT32_C(0xa54ff53a),
        UINT32_C(0x510e527f), UINT32_C(0x9b05688c), UINT32_C(0x1f83d9ab), UINT32_C(0x5be0cd19)
    };
    static const uint32_t round_constants[64] = {
        UINT32_C(0x428a2f98), UINT32_C(0x71374491), UINT32_C(0xb5c0fbcf), UINT32_C(0xe9b5dba5),
        UINT32_C(0x3956c25b), UINT32_C(0x59f111f1), UINT32_C(0x923f82a4), UINT32_C(0xab1c5ed5),
        UINT32_C(0xd807aa98), UINT32_C(0x12835b01), UINT32_C(0x243185be), UINT32_C(0x550c7dc3),
        UINT32_C(0x72be5d74), UINT32_C(0x80deb1fe), UINT32_C(0x9bdc06a7), UINT32_C(0xc19bf174),
        UINT32_C(0xe49b69c1), UINT32_C(0xefbe4786), UINT32_C(0x0fc19dc6), UINT32_C(0x240ca1cc),
        UINT32_C(0x2de92c6f), UINT32_C(0x4a7484aa), UINT32_C(0x5cb0a9dc), UINT32_C(0x76f988da),
        UINT32_C(0x983e5152), UINT32_C(0xa831c66d), UINT32_C(0xb00327c8), UINT32_C(0xbf597fc7),
        UINT32_C(0xc6e00bf3), UINT32_C(0xd5a79147), UINT32_C(0x06ca6351), UINT32_C(0x14292967),
        UINT32_C(0x27b70a85), UINT32_C(0x2e1b2138), UINT32_C(0x4d2c6dfc), UINT32_C(0x53380d13),
        UINT32_C(0x650a7354), UINT32_C(0x766a0abb), UINT32_C(0x81c2c92e), UINT32_C(0x92722c85),
        UINT32_C(0xa2bfe8a1), UINT32_C(0xa81a664b), UINT32_C(0xc24b8b70), UINT32_C(0xc76c51a3),
        UINT32_C(0xd192e819), UINT32_C(0xd6990624), UINT32_C(0xf40e3585), UINT32_C(0x106aa070),
        UINT32_C(0x19a4c116), UINT32_C(0x1e376c08), UINT32_C(0x2748774c), UINT32_C(0x34b0bcb5),
        UINT32_C(0x391c0cb3), UINT32_C(0x4ed8aa4a), UINT32_C(0x5b9cca4f), UINT32_C(0x682e6ff3),
        UINT32_C(0x748f82ee), UINT32_C(0x78a5636f), UINT32_C(0x84c87814), UINT32_C(0x8cc70208),
        UINT32_C(0x90befffa), UINT32_C(0xa4506ceb), UINT32_C(0xbef9a3f7), UINT32_C(0xc67178f2)
    };
    static const char hex_digits[] = "0123456789abcdef";
    const uint8_t* bytes = (const uint8_t*)data;
    uint32_t state[8];
    uint64_t bit_length;
    uint32_t total_blocks;
    uint32_t block_index;
    uint32_t output_index;

    if (!digest_hex) {
        return;
    }

    for (output_index = 0u; output_index < 8u; ++output_index) {
        state[output_index] = initial_state[output_index];
    }

    bit_length = ((uint64_t)size) * UINT64_C(8);
    total_blocks = (uint32_t)(((size + 9u) + 63u) / 64u);

    for (block_index = 0u; block_index < total_blocks; ++block_index) {
        uint8_t chunk[64];
        uint32_t words[64];
        uint32_t index;
        uint32_t a;
        uint32_t b;
        uint32_t c;
        uint32_t d;
        uint32_t e;
        uint32_t f;
        uint32_t g;
        uint32_t h;
        size_t block_offset = (size_t)block_index * 64u;

        memset(chunk, 0, sizeof(chunk));
        for (index = 0u; index < 64u; ++index) {
            size_t src_index = block_offset + (size_t)index;
            if (src_index < size) {
                chunk[index] = bytes[src_index];
            } else if (src_index == size) {
                chunk[index] = 0x80u;
            }
        }
        if (block_index == (total_blocks - 1u)) {
            chunk[56] = (uint8_t)(bit_length >> 56);
            chunk[57] = (uint8_t)(bit_length >> 48);
            chunk[58] = (uint8_t)(bit_length >> 40);
            chunk[59] = (uint8_t)(bit_length >> 32);
            chunk[60] = (uint8_t)(bit_length >> 24);
            chunk[61] = (uint8_t)(bit_length >> 16);
            chunk[62] = (uint8_t)(bit_length >> 8);
            chunk[63] = (uint8_t)bit_length;
        }

        for (index = 0u; index < 16u; ++index) {
            words[index] = ((uint32_t)chunk[index * 4u] << 24) |
                           ((uint32_t)chunk[index * 4u + 1u] << 16) |
                           ((uint32_t)chunk[index * 4u + 2u] << 8) |
                           (uint32_t)chunk[index * 4u + 3u];
        }
        for (index = 16u; index < 64u; ++index) {
            uint32_t s0 =
                hala_quantum_sha256_rotr32(words[index - 15u], 7u) ^
                hala_quantum_sha256_rotr32(words[index - 15u], 18u) ^
                (words[index - 15u] >> 3u);
            uint32_t s1 =
                hala_quantum_sha256_rotr32(words[index - 2u], 17u) ^
                hala_quantum_sha256_rotr32(words[index - 2u], 19u) ^
                (words[index - 2u] >> 10u);
            words[index] = words[index - 16u] + s0 + words[index - 7u] + s1;
        }

        a = state[0];
        b = state[1];
        c = state[2];
        d = state[3];
        e = state[4];
        f = state[5];
        g = state[6];
        h = state[7];

        for (index = 0u; index < 64u; ++index) {
            uint32_t s1 = hala_quantum_sha256_rotr32(e, 6u) ^
                          hala_quantum_sha256_rotr32(e, 11u) ^
                          hala_quantum_sha256_rotr32(e, 25u);
            uint32_t choice = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + s1 + choice + round_constants[index] + words[index];
            uint32_t s0 = hala_quantum_sha256_rotr32(a, 2u) ^
                          hala_quantum_sha256_rotr32(a, 13u) ^
                          hala_quantum_sha256_rotr32(a, 22u);
            uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = s0 + majority;

            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

    for (output_index = 0u; output_index < 8u; ++output_index) {
        uint32_t value = state[output_index];
        digest_hex[output_index * 8u + 0u] = hex_digits[(value >> 28) & 0x0fu];
        digest_hex[output_index * 8u + 1u] = hex_digits[(value >> 24) & 0x0fu];
        digest_hex[output_index * 8u + 2u] = hex_digits[(value >> 20) & 0x0fu];
        digest_hex[output_index * 8u + 3u] = hex_digits[(value >> 16) & 0x0fu];
        digest_hex[output_index * 8u + 4u] = hex_digits[(value >> 12) & 0x0fu];
        digest_hex[output_index * 8u + 5u] = hex_digits[(value >> 8) & 0x0fu];
        digest_hex[output_index * 8u + 6u] = hex_digits[(value >> 4) & 0x0fu];
        digest_hex[output_index * 8u + 7u] = hex_digits[value & 0x0fu];
    }
    digest_hex[64] = '\0';
}

static hala_status_t hala_quantum_read_text_file(const char* path,
                                                 char** out_text,
                                                 size_t* out_size) {
    FILE* file = NULL;
    long file_size;
    char* text = NULL;
    size_t read_size = 0u;

    if (!path || !out_text || !out_size) {
        return HALA_ERR_NULL_PTR;
    }

    file = fopen(path, "rb");
    if (!file) {
        return HALA_ERR_IO;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return HALA_ERR_IO;
    }
    file_size = ftell(file);
    if (file_size < 0) {
        fclose(file);
        return HALA_ERR_IO;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return HALA_ERR_IO;
    }

    text = (char*)hala_alloc((size_t)file_size + 1u);
    if (!text) {
        fclose(file);
        return HALA_ERR_ALLOC;
    }
    if ((size_t)file_size > 0u) {
        read_size = fread(text, 1u, (size_t)file_size, file);
        if (read_size != (size_t)file_size) {
            fclose(file);
            hala_free(text);
            return HALA_ERR_IO;
        }
    }
    text[read_size] = '\0';
    fclose(file);

    *out_text = text;
    *out_size = read_size;
    return HALA_OK;
}

static hala_status_t hala_quantum_extract_json_string_field(const char* text,
                                                            const char* field,
                                                            char* out_value,
                                                            size_t out_capacity) {
    char needle[HALA_QUANTUM_NAME_MAX];
    const char* cursor;
    const char* start;
    const char* end;
    size_t length;
    int written;

    if (!text || !field || !out_value || out_capacity == 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    written = snprintf(needle, sizeof(needle), "\"%s\"", field);
    if (written < 0 || (size_t)written >= sizeof(needle)) {
        return HALA_ERR_OVERFLOW;
    }
    cursor = strstr(text, needle);
    if (!cursor) {
        return HALA_ERR_INVALID_ARG;
    }
    cursor = strchr(cursor + strlen(needle), ':');
    if (!cursor) {
        return HALA_ERR_INVALID_ARG;
    }
    start = strchr(cursor, '"');
    if (!start) {
        return HALA_ERR_INVALID_ARG;
    }
    start += 1;
    end = strchr(start, '"');
    if (!end) {
        return HALA_ERR_INVALID_ARG;
    }
    length = (size_t)(end - start);
    if (length >= out_capacity) {
        return HALA_ERR_OVERFLOW;
    }
    memcpy(out_value, start, length);
    out_value[length] = '\0';
    return HALA_OK;
}

static hala_status_t hala_quantum_asset_manifest_entry_fill(
    const char* asset_root,
    const hala_quantum_archive_asset_info_t* info,
    hala_quantum_asset_manifest_entry_t* entry) {
    char source_path[HALA_QUANTUM_FILE_PATH_MAX];
    char* asset_text = NULL;
    size_t asset_size = 0u;
    hala_status_t status;

    if (!asset_root || !info || !entry) {
        return HALA_ERR_NULL_PTR;
    }

    memset(entry, 0, sizeof(*entry));
    hala_quantum_copy_string(entry->asset_name, sizeof(entry->asset_name), info->asset_name);
    status = hala_quantum_join_path(source_path, sizeof(source_path), asset_root, info->file_name);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_read_text_file(source_path, &asset_text, &asset_size);
    if (status != HALA_OK) {
        return status;
    }

    hala_quantum_copy_string(entry->asset_path, sizeof(entry->asset_path), source_path);
    if (hala_quantum_extract_json_string_field(asset_text,
                                               "version_semantics",
                                               entry->version,
                                               sizeof(entry->version)) != HALA_OK &&
        hala_quantum_extract_json_string_field(asset_text,
                                               "version",
                                               entry->version,
                                               sizeof(entry->version)) != HALA_OK &&
        hala_quantum_extract_json_string_field(asset_text,
                                               "version_tag",
                                               entry->version,
                                               sizeof(entry->version)) != HALA_OK) {
        hala_quantum_copy_string(entry->version, sizeof(entry->version), HALA_QUANTUM_FOUNDATION_VERSION_TAG);
    }
    hala_quantum_sha256_hex(asset_text, asset_size, entry->digest);
    hala_free(asset_text);
    return HALA_OK;
}

static hala_status_t hala_quantum_asset_manifest_prepare(void) {
    char asset_root[HALA_QUANTUM_FILE_PATH_MAX];
    hala_status_t status;
    size_t index;

    if (s_hala_quantum_asset_manifest_ready) {
        return HALA_OK;
    }

    status = hala_quantum_locate_asset_root(asset_root, sizeof(asset_root));
    if (status != HALA_OK) {
        return status;
    }

    memset(s_hala_quantum_asset_manifest, 0, sizeof(s_hala_quantum_asset_manifest));
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_archive_assets); ++index) {
        status = hala_quantum_asset_manifest_entry_fill(asset_root,
                                                        &g_hala_quantum_archive_assets[index],
                                                        &s_hala_quantum_asset_manifest[index]);
        if (status != HALA_OK) {
            memset(s_hala_quantum_asset_manifest, 0, sizeof(s_hala_quantum_asset_manifest));
            return status;
        }
    }

    s_hala_quantum_asset_manifest_ready = 1;
    return HALA_OK;
}

static const hala_quantum_asset_manifest_entry_t* hala_quantum_asset_manifest_entry_find_internal(
    const char* asset_name) {
    size_t index;

    if (!asset_name || hala_quantum_asset_manifest_prepare() != HALA_OK) {
        return NULL;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_archive_assets); ++index) {
        if (strcmp(s_hala_quantum_asset_manifest[index].asset_name, asset_name) == 0) {
            return &s_hala_quantum_asset_manifest[index];
        }
    }
    return NULL;
}

static const hala_quantum_acceptance_gate_contract_t* hala_quantum_acceptance_gate_find_by_id(
    const char* gate_id) {
    size_t index;
    if (!gate_id) {
        return NULL;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_gates); ++index) {
        if (strcmp(g_hala_quantum_acceptance_gates[index].gate_id, gate_id) == 0) {
            return &g_hala_quantum_acceptance_gates[index];
        }
    }
    return NULL;
}

static const hala_quantum_metric_observation_t* hala_quantum_metric_observation_find(
    const hala_quantum_metric_observation_t* observations,
    size_t observation_count,
    const char* metric_id) {
    size_t index;
    if (!observations || !metric_id) {
        return NULL;
    }
    for (index = 0u; index < observation_count; ++index) {
        if (observations[index].metric_id &&
            strcmp(observations[index].metric_id, metric_id) == 0) {
            return &observations[index];
        }
    }
    return NULL;
}

static const hala_quantum_phase_progression_step_t* hala_quantum_phase_progression_find_internal(
    hala_quantum_stage_t stage) {
    size_t index;
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_phase_progression); ++index) {
        if (g_hala_quantum_phase_progression[index].stage == stage) {
            return &g_hala_quantum_phase_progression[index];
        }
    }
    return NULL;
}

static int hala_quantum_string_array_contains(const char* const* values,
                                              size_t count,
                                              const char* needle) {
    size_t index;
    if (!values || !needle) {
        return 0;
    }
    for (index = 0u; index < count; ++index) {
        if (values[index] && strcmp(values[index], needle) == 0) {
            return 1;
        }
    }
    return 0;
}

static size_t hala_quantum_stage_deliverable_category_count(const char* category) {
    size_t index;
    size_t count = 0u;
    if (!category) {
        return 0u;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_stage_deliverables); ++index) {
        if (g_hala_quantum_stage_deliverables[index].category &&
            strcmp(g_hala_quantum_stage_deliverables[index].category, category) == 0) {
            ++count;
        }
    }
    return count;
}

static size_t hala_quantum_unique_template_asset_count(void) {
    const char* seen[HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_template_assets)];
    size_t index;
    size_t seen_count = 0u;
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_template_assets); ++index) {
        const char* asset_path = g_hala_quantum_template_assets[index].asset_path;
        if (!hala_quantum_string_array_contains(seen, seen_count, asset_path)) {
            seen[seen_count++] = asset_path;
        }
    }
    return seen_count;
}

static size_t hala_quantum_unique_documentation_count(void) {
    const char* seen[HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_stage_deliverables) +
                     HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_docs_required)];
    size_t index;
    size_t seen_count = 0u;
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_stage_deliverables); ++index) {
        const hala_quantum_stage_deliverable_t* deliverable = &g_hala_quantum_stage_deliverables[index];
        if (!deliverable->category || strcmp(deliverable->category, "documentation") != 0) {
            continue;
        }
        if (!hala_quantum_string_array_contains(seen, seen_count, deliverable->asset_path)) {
            seen[seen_count++] = deliverable->asset_path;
        }
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_docs_required); ++index) {
        if (!hala_quantum_string_array_contains(
                seen,
                seen_count,
                g_hala_quantum_docs_required[index])) {
            seen[seen_count++] = g_hala_quantum_docs_required[index];
        }
    }
    return seen_count;
}

static int hala_quantum_seen_tag_contains(
    const char seen[][HALA_QUANTUM_TAG_MAX],
    size_t count,
    const char* token) {
    size_t index;
    if (!token) {
        return 0;
    }
    for (index = 0u; index < count; ++index) {
        if (strcmp(seen[index], token) == 0) {
            return 1;
        }
    }
    return 0;
}

static size_t hala_quantum_unique_diagnostic_tag_count(void) {
    char seen[HALA_QUANTUM_UNIQUE_DIAGNOSTIC_TAG_MAX][HALA_QUANTUM_TAG_MAX];
    size_t object_index;
    size_t seen_count = 0u;
    memset(seen, 0, sizeof(seen));
    for (object_index = 0u; object_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
         ++object_index) {
        const char* cursor = g_hala_quantum_formal_objects[object_index].diagnostic_tags_csv;
        while (cursor && *cursor != '\0') {
            const char* start;
            const char* end;
            char token[HALA_QUANTUM_TAG_MAX];
            size_t len;
            while (*cursor == ' ' || *cursor == '\t' || *cursor == ',') {
                ++cursor;
            }
            start = cursor;
            while (*cursor != '\0' && *cursor != ',') {
                ++cursor;
            }
            end = cursor;
            while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
                --end;
            }
            len = (size_t)(end - start);
            if (len > 0u) {
                if (len >= sizeof(token)) {
                    len = sizeof(token) - 1u;
                }
                memcpy(token, start, len);
                token[len] = '\0';
                if (!hala_quantum_seen_tag_contains(seen, seen_count, token) &&
                    seen_count < HALA_QUANTUM_UNIQUE_DIAGNOSTIC_TAG_MAX) {
                    hala_quantum_copy_string(seen[seen_count], sizeof(seen[seen_count]), token);
                    ++seen_count;
                }
            }
            if (*cursor == ',') {
                ++cursor;
            }
        }
    }
    return seen_count;
}

static size_t hala_quantum_public_acceptance_case_count(void) {
    size_t index;
    size_t count = 0u;
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_cases); ++index) {
        if (g_hala_quantum_acceptance_cases[index].public_sample) {
            ++count;
        }
    }
    return count;
}

static size_t hala_quantum_count_missing_workspace_public_examples(void) {
    const char* cursor = g_hala_quantum_workspace_entry.public_example_ids_csv;
    size_t missing = 0u;
    while (cursor && *cursor != '\0') {
        const char* start;
        const char* end;
        char token[HALA_QUANTUM_ID_MAX];
        size_t len;
        while (*cursor == ' ' || *cursor == '\t' || *cursor == ',') {
            ++cursor;
        }
        start = cursor;
        while (*cursor != '\0' && *cursor != ',') {
            ++cursor;
        }
        end = cursor;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            --end;
        }
        len = (size_t)(end - start);
        if (len > 0u) {
            if (len >= sizeof(token)) {
                len = sizeof(token) - 1u;
            }
            memcpy(token, start, len);
            token[len] = '\0';
            if (!hala_quantum_public_example_find(token)) {
                ++missing;
            }
        }
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return missing;
}

static size_t hala_quantum_count_missing_workspace_acceptance_cases(void) {
    const char* cursor = g_hala_quantum_workspace_entry.acceptance_case_ids_csv;
    size_t missing = 0u;
    while (cursor && *cursor != '\0') {
        const char* start;
        const char* end;
        char token[HALA_QUANTUM_ID_MAX];
        size_t len;
        while (*cursor == ' ' || *cursor == '\t' || *cursor == ',') {
            ++cursor;
        }
        start = cursor;
        while (*cursor != '\0' && *cursor != ',') {
            ++cursor;
        }
        end = cursor;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            --end;
        }
        len = (size_t)(end - start);
        if (len > 0u) {
            if (len >= sizeof(token)) {
                len = sizeof(token) - 1u;
            }
            memcpy(token, start, len);
            token[len] = '\0';
            if (!hala_quantum_acceptance_case_find(token)) {
                ++missing;
            }
        }
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return missing;
}

static size_t hala_quantum_missing_required_public_capability_count(void) {
    size_t index;
    size_t missing = 0u;
    for (index = 0u;
         index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_required_public_capabilities);
         ++index) {
        if (!hala_quantum_string_array_contains(g_hala_quantum_public_capabilities,
                                                HALA_QUANTUM_ARRAY_COUNT(
                                                    g_hala_quantum_public_capabilities),
                                                g_hala_quantum_required_public_capabilities[index])) {
            ++missing;
        }
    }
    return missing;
}

static size_t hala_quantum_missing_required_promotion_track_count(void) {
    size_t index;
    size_t missing = 0u;
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_required_promotion_tracks); ++index) {
        if (!hala_quantum_promotion_track_find(g_hala_quantum_required_promotion_tracks[index])) {
            ++missing;
        }
    }
    return missing;
}

static size_t hala_quantum_missing_required_module_relation_count(void) {
    size_t required_index;
    size_t missing = 0u;
    for (required_index = 0u;
         required_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_required_module_relation_peers);
         ++required_index) {
        size_t relation_index;
        int found = 0;
        for (relation_index = 0u;
             relation_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_module_relations);
             ++relation_index) {
            if (strcmp(g_hala_quantum_module_relations[relation_index].peer,
                       g_hala_quantum_required_module_relation_peers[required_index]) == 0) {
                found = 1;
                break;
            }
        }
        if (!found) {
            ++missing;
        }
    }
    return missing;
}

static size_t hala_quantum_collect_missing_required_module_relations(
    const char** items,
    size_t capacity) {
    size_t required_index;
    size_t count = 0u;
    for (required_index = 0u;
         required_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_required_module_relation_peers);
         ++required_index) {
        size_t relation_index;
        int found = 0;
        for (relation_index = 0u;
             relation_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_module_relations);
             ++relation_index) {
            if (strcmp(g_hala_quantum_module_relations[relation_index].peer,
                       g_hala_quantum_required_module_relation_peers[required_index]) == 0) {
                found = 1;
                break;
            }
        }
        if (!found) {
            if (items && count < capacity) {
                items[count] = g_hala_quantum_required_module_relation_peers[required_index];
            }
            ++count;
        }
    }
    return count;
}

static size_t hala_quantum_pending_promotion_count_for_stage(hala_quantum_stage_t target_stage) {
    size_t index;
    size_t count = 0u;
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_promotion_tracks); ++index) {
        if (g_hala_quantum_promotion_tracks[index].promotion_stage == target_stage &&
            g_hala_quantum_promotion_tracks[index].current_stage < target_stage) {
            ++count;
        }
    }
    return count;
}

static const hala_quantum_capability_promotion_t* hala_quantum_pending_promotion_at_for_stage(
    hala_quantum_stage_t target_stage,
    size_t index) {
    size_t match_index = 0u;
    size_t cursor;
    for (cursor = 0u; cursor < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_promotion_tracks);
         ++cursor) {
        const hala_quantum_capability_promotion_t* promotion =
            &g_hala_quantum_promotion_tracks[cursor];
        if (promotion->promotion_stage != target_stage || promotion->current_stage >= target_stage) {
            continue;
        }
        if (match_index == index) {
            return promotion;
        }
        ++match_index;
    }
    return NULL;
}

static size_t hala_quantum_pending_first_usable_promotion_count(void) {
    return hala_quantum_pending_promotion_count_for_stage(HALA_QUANTUM_STAGE_FIRST_USABLE);
}

static const hala_quantum_capability_promotion_t* hala_quantum_pending_first_usable_promotion_at(
    size_t index) {
    return hala_quantum_pending_promotion_at_for_stage(HALA_QUANTUM_STAGE_FIRST_USABLE, index);
}

static size_t hala_quantum_pending_cross_module_promotion_count(void) {
    return hala_quantum_pending_promotion_count_for_stage(HALA_QUANTUM_STAGE_CROSS_MODULE);
}

static const hala_quantum_capability_promotion_t* hala_quantum_pending_cross_module_promotion_at(
    size_t index) {
    return hala_quantum_pending_promotion_at_for_stage(HALA_QUANTUM_STAGE_CROSS_MODULE, index);
}

static int hala_quantum_promotion_track_is_promoted(const char* capability_id) {
    size_t index;
    if (hala_quantum_string_empty(capability_id)) {
        return 0;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_promotion_tracks); ++index) {
        const hala_quantum_capability_promotion_t* promotion =
            &g_hala_quantum_promotion_tracks[index];
        if (strcmp(promotion->capability_id, capability_id) != 0) {
            continue;
        }
        return promotion->current_stage >= promotion->promotion_stage;
    }
    return 0;
}

static int hala_quantum_bridge_blocks_first_usable(
    const hala_quantum_external_bridge_t* bridge) {
    if (!bridge || hala_quantum_string_empty(bridge->bridge_id)) {
        return 0;
    }
    if (strcmp(bridge->bridge_id, "qiskit_workflow_bridge") == 0) {
        return !hala_quantum_promotion_track_is_promoted("complex_gate_matrix_update_core") ||
               !hala_quantum_promotion_track_is_promoted("circuit_rewrite_execution_chain");
    }
    return 0;
}

static size_t hala_quantum_first_usable_blocking_bridge_count_internal(void) {
    size_t index;
    size_t count = 0u;
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_external_bridges); ++index) {
        if (hala_quantum_bridge_blocks_first_usable(&g_hala_quantum_external_bridges[index])) {
            ++count;
        }
    }
    return count;
}

static const hala_quantum_external_bridge_t* hala_quantum_first_usable_blocking_bridge_at_internal(
    size_t index) {
    size_t match_index = 0u;
    size_t cursor;
    for (cursor = 0u; cursor < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_external_bridges);
         ++cursor) {
        const hala_quantum_external_bridge_t* bridge = &g_hala_quantum_external_bridges[cursor];
        if (!hala_quantum_bridge_blocks_first_usable(bridge)) {
            continue;
        }
        if (match_index == index) {
            return bridge;
        }
        ++match_index;
    }
    return NULL;
}

static hala_status_t hala_quantum_delivery_coverage_fill(hala_quantum_delivery_coverage_t* coverage) {
    if (!coverage) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(coverage, 0, sizeof(*coverage));
    coverage->function_count = HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
    coverage->performance_count =
        hala_quantum_stage_deliverable_category_count("performance") +
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_hardware_lanes);
    coverage->diagnostic_count =
        hala_quantum_stage_deliverable_category_count("diagnostics") +
        hala_quantum_unique_diagnostic_tag_count();
    coverage->documentation_count = hala_quantum_unique_documentation_count();
    coverage->template_count = hala_quantum_unique_template_asset_count();
    coverage->public_sample_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_examples) +
        hala_quantum_public_acceptance_case_count();
    coverage->public_capability_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_capabilities);
    coverage->internal_validation_capability_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_internal_validation_capabilities);
    return HALA_OK;
}

static hala_status_t hala_quantum_freeze_readiness_report_fill(
    hala_quantum_freeze_readiness_report_t* report) {
    hala_quantum_delivery_coverage_t coverage;
    hala_quantum_acceptance_report_t acceptance_report;
    hala_status_t status;
    int32_t ready = 1;
    if (!report) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_quantum_delivery_coverage_fill(&coverage);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_acceptance_report_evaluate(
        g_hala_quantum_acceptance_baseline_observations,
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_baseline_observations),
        &acceptance_report);
    if (status != HALA_OK) {
        return status;
    }
    memset(report, 0, sizeof(*report));
    report->packet_id = HALA_QUANTUM_FOUNDATION_PACKET_ID;
    report->stage = HALA_QUANTUM_STAGE_FOUNDATION_FREEZE;
    report->acceptance_all_passed = acceptance_report.all_passed;
    report->function_count = coverage.function_count;
    report->performance_count = coverage.performance_count;
    report->diagnostic_count = coverage.diagnostic_count;
    report->documentation_count = coverage.documentation_count;
    report->template_count = coverage.template_count;
    report->public_sample_count = coverage.public_sample_count;
    report->public_capability_count = coverage.public_capability_count;
    report->internal_validation_capability_count =
        coverage.internal_validation_capability_count;
    report->frozen_object_count = HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
    report->workflow_count = HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workflows);
    report->stage_deliverable_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_stage_deliverables);
    report->acceptance_case_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_cases);
    report->public_example_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_examples);
    report->workspace_asset_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
    report->archive_record_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
    report->promotion_track_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_promotion_tracks);
    report->external_bridge_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_external_bridges);
    {
        size_t index;
        for (index = 0u;
             index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_required_delivery_categories);
             ++index) {
            const char* category = g_hala_quantum_required_delivery_categories[index];
            size_t count = 0u;
            if (strcmp(category, "function") == 0) {
                count = coverage.function_count;
            } else if (strcmp(category, "performance") == 0) {
                count = coverage.performance_count;
            } else if (strcmp(category, "diagnostic") == 0) {
                count = coverage.diagnostic_count;
            } else if (strcmp(category, "documentation") == 0) {
                count = coverage.documentation_count;
            } else if (strcmp(category, "template") == 0) {
                count = coverage.template_count;
            } else if (strcmp(category, "public_sample") == 0) {
                count = coverage.public_sample_count;
            }
            if (count == 0u) {
                ++report->missing_delivery_category_count;
            }
        }
    }
    report->missing_required_public_capability_count =
        hala_quantum_missing_required_public_capability_count();
    report->missing_required_promotion_track_count =
        hala_quantum_missing_required_promotion_track_count();
    report->missing_required_module_relation_count =
        hala_quantum_missing_required_module_relation_count();
    report->missing_workspace_entry_public_example_count =
        hala_quantum_count_missing_workspace_public_examples();
    report->missing_workspace_entry_acceptance_case_count =
        hala_quantum_count_missing_workspace_acceptance_cases();
    report->failed_acceptance_gate_count =
        (size_t)acceptance_report.failed_gate_count;
    report->pending_first_usable_promotion_count =
        hala_quantum_pending_first_usable_promotion_count();
    if (!report->acceptance_all_passed ||
        report->missing_delivery_category_count > 0u ||
        report->missing_required_public_capability_count > 0u ||
        report->missing_required_promotion_track_count > 0u ||
        report->missing_required_module_relation_count > 0u ||
        report->missing_workspace_entry_public_example_count > 0u ||
        report->missing_workspace_entry_acceptance_case_count > 0u ||
        report->workspace_asset_count == 0u ||
        report->archive_record_count == 0u) {
        ready = 0;
    }
    report->ready = ready;
    return HALA_OK;
}

static hala_status_t hala_quantum_first_usable_readiness_report_fill(
    hala_quantum_first_usable_readiness_report_t* report) {
    hala_quantum_freeze_readiness_report_t freeze_report;
    const hala_quantum_phase_progression_step_t* phase;
    hala_status_t status;
    size_t blocking_reason_count = 0u;

    if (!report) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_quantum_freeze_readiness_report_fill(&freeze_report);
    if (status != HALA_OK) {
        return status;
    }

    phase = hala_quantum_phase_progression_find_internal(HALA_QUANTUM_STAGE_FIRST_USABLE);
    memset(report, 0, sizeof(*report));
    report->packet_id = HALA_QUANTUM_FOUNDATION_PACKET_ID;
    report->target_stage = HALA_QUANTUM_STAGE_FIRST_USABLE;
    report->target_stage_focus = phase ? phase->focus : "";
    report->foundation_ready = freeze_report.ready;
    report->acceptance_all_passed = freeze_report.acceptance_all_passed;
    report->public_capability_count = freeze_report.public_capability_count;
    report->internal_validation_capability_count =
        freeze_report.internal_validation_capability_count;
    report->deliverable_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_stage_deliverables);
    report->runtime_alignment_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_runtime_alignment);
    report->integration_target_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_integration_targets);
    report->reference_profile_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_reference_profiles);
    report->hardware_lane_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_hardware_lanes);
    report->external_bridge_count =
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_external_bridges);
    report->pending_promotion_count = hala_quantum_pending_first_usable_promotion_count();
    report->blocking_bridge_count = hala_quantum_first_usable_blocking_bridge_count_internal();
    report->missing_delivery_category_count =
        freeze_report.missing_delivery_category_count;

    if (!report->foundation_ready) {
        ++blocking_reason_count;
    }
    if (report->pending_promotion_count > 0u) {
        ++blocking_reason_count;
    }
    if (report->blocking_bridge_count > 0u) {
        ++blocking_reason_count;
    }

    report->blocking_reason_count = blocking_reason_count;
    report->ready = (blocking_reason_count == 0u) ? 1 : 0;
    report->current_stage = report->ready ? HALA_QUANTUM_STAGE_FIRST_USABLE
                                          : HALA_QUANTUM_STAGE_FOUNDATION_FREEZE;
    return HALA_OK;
}

static hala_status_t hala_quantum_cross_module_readiness_report_fill(
    hala_quantum_cross_module_readiness_report_t* report) {
    hala_quantum_freeze_readiness_report_t freeze_report;
    hala_quantum_first_usable_readiness_report_t first_usable_report;
    const hala_quantum_phase_progression_step_t* phase;
    hala_status_t status;
    size_t blocking_reason_count = 0u;

    if (!report) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_quantum_freeze_readiness_report_fill(&freeze_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_first_usable_readiness_report_fill(&first_usable_report);
    if (status != HALA_OK) {
        return status;
    }

    phase = hala_quantum_phase_progression_find_internal(HALA_QUANTUM_STAGE_CROSS_MODULE);
    memset(report, 0, sizeof(*report));
    report->packet_id = HALA_QUANTUM_FOUNDATION_PACKET_ID;
    report->target_stage = HALA_QUANTUM_STAGE_CROSS_MODULE;
    report->target_stage_focus = phase ? phase->focus : "";
    report->foundation_ready = freeze_report.ready;
    report->first_usable_ready = first_usable_report.ready;
    report->acceptance_all_passed = freeze_report.acceptance_all_passed;
    report->deliverable_count = HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_stage_deliverables);
    report->workflow_count = HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workflows);
    report->module_relation_count = HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_module_relations);
    report->integration_target_count = HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_integration_targets);
    report->workspace_asset_count = HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
    report->archive_record_count = HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
    report->pending_promotion_count = hala_quantum_pending_cross_module_promotion_count();
    report->missing_required_module_relation_count =
        hala_quantum_missing_required_module_relation_count();

    if (!report->foundation_ready) {
        ++blocking_reason_count;
    } else if (!report->first_usable_ready) {
        ++blocking_reason_count;
    }
    if (report->pending_promotion_count > 0u) {
        ++blocking_reason_count;
    }
    if (report->missing_required_module_relation_count > 0u) {
        ++blocking_reason_count;
    }

    report->blocking_reason_count = blocking_reason_count;
    report->ready = (blocking_reason_count == 0u) ? 1 : 0;
    report->current_stage = report->ready ? HALA_QUANTUM_STAGE_CROSS_MODULE
                                          : first_usable_report.current_stage;
    return HALA_OK;
}

static hala_status_t hala_quantum_workspace_asset_init_from_formal_object(
    const hala_quantum_formal_object_t* formal_object,
    hala_quantum_workspace_asset_t* asset) {
    if (!formal_object || !asset) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(asset, 0, sizeof(*asset));
    asset->object_id = formal_object->object_id;
    asset->asset_kind = formal_object->asset_kind;
    asset->storage_mask = formal_object->storage_mask;
    asset->display_name = formal_object->display_name;
    asset->asset_path = formal_object->asset_path;
    asset->commitment = formal_object->commitment;
    asset->workflow_ids_csv = formal_object->required_workflows_csv;
    asset->integration_targets_csv = formal_object->integration_targets_csv;
    asset->diagnostic_tags_csv = formal_object->diagnostic_tags_csv;
    asset->compare_anchor = formal_object->asset_path;
    asset->archive_scope = formal_object->required_workflows_csv;
    asset->trace_anchor = formal_object->diagnostic_tags_csv;
    return HALA_OK;
}

static hala_status_t hala_quantum_archive_record_init_from_formal_object(
    const hala_quantum_formal_object_t* formal_object,
    hala_quantum_archive_record_t* record) {
    if (!formal_object || !record) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(record, 0, sizeof(*record));
    record->object_id = formal_object->object_id;
    record->asset_kind = formal_object->asset_kind;
    record->storage_mask = formal_object->storage_mask;
    record->display_name = formal_object->display_name;
    record->workflow_ids_csv = formal_object->required_workflows_csv;
    record->asset_path = formal_object->asset_path;
    record->version_tag = HALA_QUANTUM_FOUNDATION_VERSION_TAG;
    record->commitment = formal_object->commitment;
    record->integration_targets_csv = formal_object->integration_targets_csv;
    record->archive_scope = formal_object->required_workflows_csv;
    record->trace_anchor = formal_object->diagnostic_tags_csv;
    return HALA_OK;
}

static const hala_quantum_workspace_artifact_t* hala_quantum_workspace_artifact_find_by_id(
    const char* asset_id) {
    size_t index;
    if (!asset_id) {
        return NULL;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts); ++index) {
        if (strcmp(g_hala_quantum_workspace_artifacts[index].asset_id, asset_id) == 0) {
            return &g_hala_quantum_workspace_artifacts[index];
        }
    }
    return NULL;
}

static const char* hala_quantum_workspace_artifact_integration_targets_for_kind(
    hala_quantum_asset_kind_t asset_kind) {
    const char* formal_object_id = NULL;
    const hala_quantum_formal_object_t* formal_object;

    switch (asset_kind) {
        case HALA_QUANTUM_ASSET_STATE:
            formal_object_id = "unified_quantum_state";
            break;
        case HALA_QUANTUM_ASSET_SNAPSHOT:
            formal_object_id = "state_snapshot_asset";
            break;
        case HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE:
            formal_object_id = "measurement_archive_asset";
            break;
        case HALA_QUANTUM_ASSET_NOISE_TEMPLATE:
            formal_object_id = "noise_model_template_asset";
            break;
        case HALA_QUANTUM_ASSET_VARIATIONAL_RECORD:
            formal_object_id = "variational_experiment_record_asset";
            break;
        case HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE:
            formal_object_id = "circuit_engineering_package_asset";
            break;
        default:
            return "";
    }

    formal_object = hala_quantum_formal_object_find(formal_object_id);
    if (!formal_object || !formal_object->integration_targets_csv) {
        return "";
    }
    return formal_object->integration_targets_csv;
}

static const char* hala_quantum_workspace_artifact_integration_targets_csv(
    const hala_quantum_workspace_artifact_t* artifact) {
    if (!artifact) {
        return "";
    }
    if (artifact->integration_targets_csv && artifact->integration_targets_csv[0] != '\0') {
        return artifact->integration_targets_csv;
    }
    return hala_quantum_workspace_artifact_integration_targets_for_kind(artifact->asset_kind);
}

static const char* hala_quantum_workspace_artifact_object_family(
    const hala_quantum_workspace_artifact_t* artifact) {
    if (!artifact) {
        return "";
    }
    if (artifact->object_family && artifact->object_family[0] != '\0') {
        return artifact->object_family;
    }
    return hala_quantum_object_family_name(artifact->asset_kind);
}

static const char* hala_quantum_workspace_artifact_object_role(
    const hala_quantum_workspace_artifact_t* artifact) {
    if (!artifact) {
        return "";
    }
    if (artifact->object_role && artifact->object_role[0] != '\0') {
        return artifact->object_role;
    }
    return hala_quantum_object_role_name(artifact->asset_kind, artifact->storage_kind);
}

static void hala_quantum_workspace_artifact_apply_object_identity(
    hala_quantum_workspace_artifact_t* artifact) {
    if (!artifact) {
        return;
    }
    artifact->object_family = hala_quantum_workspace_artifact_object_family(artifact);
    artifact->object_role = hala_quantum_workspace_artifact_object_role(artifact);
}

static int hala_quantum_integration_target_supported(const char* integration_target) {
    size_t index;
    if (!integration_target || integration_target[0] == '\0') {
        return 0;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_integration_targets); ++index) {
        if (strcmp(g_hala_quantum_integration_targets[index], integration_target) == 0) {
            return 1;
        }
    }
    return 0;
}

static const hala_quantum_workspace_artifact_t* hala_quantum_workspace_bundle_artifact_at_internal(
    const char* example_id,
    size_t index) {
    size_t artifact_index;
    size_t match_index = 0u;
    if (!example_id || !hala_quantum_public_example_find(example_id)) {
        return NULL;
    }
    for (artifact_index = 0u;
         artifact_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++artifact_index) {
        const hala_quantum_workspace_artifact_t* artifact =
            &g_hala_quantum_workspace_artifacts[artifact_index];
        if (strcmp(artifact->source_kind, "public_example") != 0) {
            continue;
        }
        if (strcmp(artifact->source_id, example_id) != 0) {
            continue;
        }
        if (match_index == index) {
            return artifact;
        }
        ++match_index;
    }
    return NULL;
}

static int hala_quantum_workspace_artifact_has_workflow_id(
    const hala_quantum_workspace_artifact_t* artifact,
    const char* workflow_id) {
    return artifact && workflow_id && workflow_id[0] != '\0' &&
           hala_quantum_csv_contains_token(artifact->workflow_ids_csv, workflow_id);
}

static const hala_quantum_workspace_artifact_t* hala_quantum_workflow_artifact_at_internal(
    const char* workflow_id,
    size_t index) {
    size_t artifact_index;
    size_t match_index = 0u;
    if (!workflow_id || !hala_quantum_workflow_find(workflow_id)) {
        return NULL;
    }
    for (artifact_index = 0u;
         artifact_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++artifact_index) {
        const hala_quantum_workspace_artifact_t* artifact =
            &g_hala_quantum_workspace_artifacts[artifact_index];
        if (!hala_quantum_workspace_artifact_has_workflow_id(artifact, workflow_id)) {
            continue;
        }
        if (match_index == index) {
            return artifact;
        }
        ++match_index;
    }
    return NULL;
}

const hala_quantum_foundation_packet_t* hala_quantum_foundation_packet_get(void) {
    return &g_hala_quantum_foundation_packet;
}

size_t hala_quantum_asset_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_archive_assets);
}

const char* hala_quantum_asset_name_at(size_t index) {
    if (index >= hala_quantum_asset_count()) {
        return NULL;
    }
    return g_hala_quantum_archive_assets[index].asset_name;
}

const char* hala_quantum_asset_path(const char* asset_name) {
    const hala_quantum_asset_manifest_entry_t* entry =
        hala_quantum_asset_manifest_entry_find_internal(asset_name);
    return entry ? entry->asset_path : NULL;
}

const char* hala_quantum_asset_version(const char* asset_name) {
    const hala_quantum_asset_manifest_entry_t* entry =
        hala_quantum_asset_manifest_entry_find_internal(asset_name);
    return entry ? entry->version : NULL;
}

const char* hala_quantum_asset_digest(const char* asset_name) {
    const hala_quantum_asset_manifest_entry_t* entry =
        hala_quantum_asset_manifest_entry_find_internal(asset_name);
    return entry ? entry->digest : NULL;
}

const hala_quantum_asset_manifest_entry_t* hala_quantum_asset_manifest_entry_get(size_t index) {
    if (index >= hala_quantum_asset_count() || hala_quantum_asset_manifest_prepare() != HALA_OK) {
        return NULL;
    }
    return &s_hala_quantum_asset_manifest[index];
}

const hala_quantum_asset_manifest_entry_t* hala_quantum_asset_manifest_entry_find(
    const char* asset_name) {
    return hala_quantum_asset_manifest_entry_find_internal(asset_name);
}

size_t hala_quantum_public_capability_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_capabilities);
}

const char* hala_quantum_public_capability_at(size_t index) {
    return hala_quantum_foundation_string_at(g_hala_quantum_public_capabilities,
                                             HALA_QUANTUM_ARRAY_COUNT(
                                                 g_hala_quantum_public_capabilities),
                                             index);
}

size_t hala_quantum_internal_validation_capability_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_internal_validation_capabilities);
}

const char* hala_quantum_internal_validation_capability_at(size_t index) {
    return hala_quantum_foundation_string_at(
        g_hala_quantum_internal_validation_capabilities,
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_internal_validation_capabilities),
        index);
}

size_t hala_quantum_runtime_alignment_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_runtime_alignment);
}

const char* hala_quantum_runtime_alignment_at(size_t index) {
    return hala_quantum_foundation_string_at(g_hala_quantum_runtime_alignment,
                                             HALA_QUANTUM_ARRAY_COUNT(
                                                 g_hala_quantum_runtime_alignment),
                                             index);
}

size_t hala_quantum_integration_target_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_integration_targets);
}

const char* hala_quantum_integration_target_at(size_t index) {
    return hala_quantum_foundation_string_at(g_hala_quantum_integration_targets,
                                             HALA_QUANTUM_ARRAY_COUNT(
                                                 g_hala_quantum_integration_targets),
                                             index);
}

size_t hala_quantum_reference_profile_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_reference_profiles);
}

const char* hala_quantum_reference_profile_at(size_t index) {
    return hala_quantum_foundation_string_at(g_hala_quantum_reference_profiles,
                                             HALA_QUANTUM_ARRAY_COUNT(
                                                 g_hala_quantum_reference_profiles),
                                             index);
}

size_t hala_quantum_hardware_lane_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_hardware_lanes);
}

const char* hala_quantum_hardware_lane_at(size_t index) {
    return hala_quantum_foundation_string_at(g_hala_quantum_hardware_lanes,
                                             HALA_QUANTUM_ARRAY_COUNT(
                                                 g_hala_quantum_hardware_lanes),
                                             index);
}

size_t hala_quantum_formal_object_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
}

const hala_quantum_formal_object_t* hala_quantum_formal_object_at(size_t index) {
    return (const hala_quantum_formal_object_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_formal_objects,
        sizeof(g_hala_quantum_formal_objects[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects),
        index);
}

const hala_quantum_formal_object_t* hala_quantum_formal_object_find(const char* object_id) {
    size_t index;
    if (!object_id) {
        return NULL;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects); ++index) {
        if (strcmp(g_hala_quantum_formal_objects[index].object_id, object_id) == 0) {
            return &g_hala_quantum_formal_objects[index];
        }
    }
    return NULL;
}

hala_status_t hala_quantum_formal_object_format(
    const hala_quantum_formal_object_t* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* kind_name;
    const char* commitment_name;
    if (!object) {
        return HALA_ERR_NULL_PTR;
    }
    kind_name = hala_quantum_asset_kind_name(object->asset_kind);
    commitment_name = hala_quantum_commitment_name(object->commitment);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "object_id=%s\n"
                                   "display_name=%s\n"
                                   "asset_kind=%s\n"
                                   "storage_mask=%u\n"
                                   "asset_path=%s\n"
                                   "commitment=%s\n"
                                   "required_workflows=%s\n"
                                   "integration_targets=%s\n"
                                   "diagnostic_tags=%s\n",
                                   object->object_id ? object->object_id : "",
                                   object->display_name ? object->display_name : "",
                                   kind_name ? kind_name : "state",
                                   object->storage_mask,
                                   object->asset_path ? object->asset_path : "",
                                   commitment_name ? commitment_name : "public_mainline",
                                   object->required_workflows_csv ? object->required_workflows_csv : "",
                                   object->integration_targets_csv ? object->integration_targets_csv : "",
                                   object->diagnostic_tags_csv ? object->diagnostic_tags_csv : "");
}

size_t hala_quantum_workflow_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workflows);
}

const hala_quantum_workflow_contract_t* hala_quantum_workflow_at(size_t index) {
    return (const hala_quantum_workflow_contract_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_workflows,
        sizeof(g_hala_quantum_workflows[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workflows),
        index);
}

const hala_quantum_workflow_contract_t* hala_quantum_workflow_find(const char* workflow_id) {
    size_t index;
    if (!workflow_id) {
        return NULL;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workflows); ++index) {
        if (strcmp(g_hala_quantum_workflows[index].workflow_id, workflow_id) == 0) {
            return &g_hala_quantum_workflows[index];
        }
    }
    return NULL;
}

hala_status_t hala_quantum_workflow_contract_format(
    const hala_quantum_workflow_contract_t* workflow,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* commitment_name;
    if (!workflow) {
        return HALA_ERR_NULL_PTR;
    }
    commitment_name = hala_quantum_commitment_name(workflow->commitment);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "workflow_id=%s\n"
                                   "display_name=%s\n"
                                   "required_objects=%s\n"
                                   "outputs=%s\n"
                                   "commitment=%s\n",
                                   workflow->workflow_id ? workflow->workflow_id : "",
                                   workflow->display_name ? workflow->display_name : "",
                                   workflow->required_objects_csv ? workflow->required_objects_csv : "",
                                   workflow->outputs_csv ? workflow->outputs_csv : "",
                                   commitment_name ? commitment_name : "public_mainline");
}

size_t hala_quantum_acceptance_gate_contract_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_gates);
}

const hala_quantum_acceptance_gate_contract_t* hala_quantum_acceptance_gate_contract_at(
    size_t index) {
    return (const hala_quantum_acceptance_gate_contract_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_acceptance_gates,
        sizeof(g_hala_quantum_acceptance_gates[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_gates),
        index);
}

size_t hala_quantum_template_asset_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_template_assets);
}

const hala_quantum_template_asset_t* hala_quantum_template_asset_at(size_t index) {
    return (const hala_quantum_template_asset_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_template_assets,
        sizeof(g_hala_quantum_template_assets[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_template_assets),
        index);
}

size_t hala_quantum_stage_deliverable_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_stage_deliverables);
}

const hala_quantum_stage_deliverable_t* hala_quantum_stage_deliverable_at(size_t index) {
    return (const hala_quantum_stage_deliverable_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_stage_deliverables,
        sizeof(g_hala_quantum_stage_deliverables[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_stage_deliverables),
        index);
}

size_t hala_quantum_external_bridge_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_external_bridges);
}

const hala_quantum_external_bridge_t* hala_quantum_external_bridge_at(size_t index) {
    return (const hala_quantum_external_bridge_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_external_bridges,
        sizeof(g_hala_quantum_external_bridges[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_external_bridges),
        index);
}

size_t hala_quantum_promotion_track_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_promotion_tracks);
}

const hala_quantum_capability_promotion_t* hala_quantum_promotion_track_at(size_t index) {
    return (const hala_quantum_capability_promotion_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_promotion_tracks,
        sizeof(g_hala_quantum_promotion_tracks[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_promotion_tracks),
        index);
}

const hala_quantum_capability_promotion_t* hala_quantum_promotion_track_find(
    const char* capability_id) {
    size_t index;
    if (!capability_id) {
        return NULL;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_promotion_tracks); ++index) {
        if (strcmp(g_hala_quantum_promotion_tracks[index].capability_id, capability_id) == 0) {
            return &g_hala_quantum_promotion_tracks[index];
        }
    }
    return NULL;
}

hala_status_t hala_quantum_capability_promotion_format(
    const hala_quantum_capability_promotion_t* promotion,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* commitment_name;
    const char* current_stage_name;
    const char* promotion_stage_name;
    if (!promotion) {
        return HALA_ERR_NULL_PTR;
    }
    commitment_name = hala_quantum_commitment_name(promotion->current_commitment);
    current_stage_name = hala_quantum_stage_name(promotion->current_stage);
    promotion_stage_name = hala_quantum_stage_name(promotion->promotion_stage);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "capability_id=%s\n"
                                   "current_commitment=%s\n"
                                   "current_stage=%s\n"
                                   "promotion_stage=%s\n"
                                   "promotion_target=%s\n"
                                   "required_gate_ids=%s\n"
                                   "shared_foundations=%s\n"
                                   "deliverables=%s\n"
                                   "exit_condition=%s\n",
                                   promotion->capability_id ? promotion->capability_id : "",
                                   commitment_name ? commitment_name : "internal_validation",
                                   current_stage_name ? current_stage_name : "foundation_freeze",
                                   promotion_stage_name ? promotion_stage_name : "foundation_freeze",
                                   promotion->promotion_target ? promotion->promotion_target : "",
                                   promotion->required_gate_ids_csv ? promotion->required_gate_ids_csv : "",
                                   promotion->shared_foundations_csv ? promotion->shared_foundations_csv : "",
                                   promotion->deliverables_csv ? promotion->deliverables_csv : "",
                                   promotion->exit_condition ? promotion->exit_condition : "");
}

size_t hala_quantum_phase_progression_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_phase_progression);
}

const hala_quantum_phase_progression_step_t* hala_quantum_phase_progression_at(size_t index) {
    return (const hala_quantum_phase_progression_step_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_phase_progression,
        sizeof(g_hala_quantum_phase_progression[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_phase_progression),
        index);
}

const hala_quantum_phase_progression_step_t* hala_quantum_phase_progression_find(
    hala_quantum_stage_t stage) {
    return hala_quantum_phase_progression_find_internal(stage);
}

size_t hala_quantum_first_usable_promotion_count(void) {
    return hala_quantum_pending_first_usable_promotion_count();
}

const hala_quantum_capability_promotion_t* hala_quantum_first_usable_promotion_at(
    size_t index) {
    return hala_quantum_pending_first_usable_promotion_at(index);
}

size_t hala_quantum_first_usable_blocking_bridge_count(void) {
    return hala_quantum_first_usable_blocking_bridge_count_internal();
}

const hala_quantum_external_bridge_t* hala_quantum_first_usable_blocking_bridge_at(
    size_t index) {
    return hala_quantum_first_usable_blocking_bridge_at_internal(index);
}

size_t hala_quantum_module_relation_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_module_relations);
}

const hala_quantum_module_relation_t* hala_quantum_module_relation_at(size_t index) {
    return (const hala_quantum_module_relation_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_module_relations,
        sizeof(g_hala_quantum_module_relations[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_module_relations),
        index);
}

const hala_quantum_module_relation_t* hala_quantum_module_relation_find(const char* relation_id) {
    size_t index;
    if (!relation_id) {
        return NULL;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_module_relations); ++index) {
        if (strcmp(g_hala_quantum_module_relations[index].relation_id, relation_id) == 0) {
            return &g_hala_quantum_module_relations[index];
        }
    }
    return NULL;
}

hala_status_t hala_quantum_module_relation_format(
    const hala_quantum_module_relation_t* relation,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    if (!relation) {
        return HALA_ERR_NULL_PTR;
    }
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "relation_id=%s\n"
                                   "peer=%s\n"
                                   "scope=%s\n"
                                   "contract=%s\n"
                                   "shared_foundations=%s\n"
                                   "required_assets=%s\n",
                                   relation->relation_id ? relation->relation_id : "",
                                   relation->peer ? relation->peer : "",
                                   relation->scope ? relation->scope : "",
                                   relation->contract ? relation->contract : "",
                                   relation->shared_foundations_csv ? relation->shared_foundations_csv : "",
                                   relation->required_assets_csv ? relation->required_assets_csv : "");
}

size_t hala_quantum_public_example_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_examples);
}

size_t hala_quantum_public_example_workflow_count(const char* workflow_id) {
    size_t index;
    size_t count = 0u;
    if (!workflow_id || workflow_id[0] == '\0') {
        return 0u;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_examples); ++index) {
        if (hala_quantum_csv_contains_token(g_hala_quantum_public_examples[index].workflow_ids_csv,
                                            workflow_id)) {
            ++count;
        }
    }
    return count;
}

const hala_quantum_public_example_t* hala_quantum_public_example_at(size_t index) {
    return (const hala_quantum_public_example_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_public_examples,
        sizeof(g_hala_quantum_public_examples[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_examples),
        index);
}

const hala_quantum_public_example_t* hala_quantum_public_example_workflow_at(
    const char* workflow_id,
    size_t index) {
    size_t public_index;
    size_t match_index = 0u;
    if (!workflow_id || workflow_id[0] == '\0') {
        return NULL;
    }
    for (public_index = 0u; public_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_examples);
         ++public_index) {
        if (!hala_quantum_csv_contains_token(g_hala_quantum_public_examples[public_index].workflow_ids_csv,
                                             workflow_id)) {
            continue;
        }
        if (match_index == index) {
            return &g_hala_quantum_public_examples[public_index];
        }
        ++match_index;
    }
    return NULL;
}

const hala_quantum_public_example_t* hala_quantum_public_example_find(const char* example_id) {
    size_t index;
    if (!example_id) {
        return NULL;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_public_examples); ++index) {
        if (strcmp(g_hala_quantum_public_examples[index].example_id, example_id) == 0) {
            return &g_hala_quantum_public_examples[index];
        }
    }
    return NULL;
}

size_t hala_quantum_acceptance_case_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_cases);
}

size_t hala_quantum_acceptance_case_workflow_count(const char* workflow_id) {
    size_t index;
    size_t count = 0u;
    if (!workflow_id || workflow_id[0] == '\0') {
        return 0u;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_cases); ++index) {
        if (hala_quantum_csv_contains_token(g_hala_quantum_acceptance_cases[index].workflow_ids_csv,
                                            workflow_id)) {
            ++count;
        }
    }
    return count;
}

const hala_quantum_acceptance_case_t* hala_quantum_acceptance_case_at(size_t index) {
    return (const hala_quantum_acceptance_case_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_acceptance_cases,
        sizeof(g_hala_quantum_acceptance_cases[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_cases),
        index);
}

const hala_quantum_acceptance_case_t* hala_quantum_acceptance_case_workflow_at(
    const char* workflow_id,
    size_t index) {
    size_t case_index;
    size_t match_index = 0u;
    if (!workflow_id || workflow_id[0] == '\0') {
        return NULL;
    }
    for (case_index = 0u; case_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_cases);
         ++case_index) {
        if (!hala_quantum_csv_contains_token(g_hala_quantum_acceptance_cases[case_index].workflow_ids_csv,
                                             workflow_id)) {
            continue;
        }
        if (match_index == index) {
            return &g_hala_quantum_acceptance_cases[case_index];
        }
        ++match_index;
    }
    return NULL;
}

const hala_quantum_acceptance_case_t* hala_quantum_acceptance_case_find(const char* case_id) {
    size_t index;
    if (!case_id) {
        return NULL;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_cases); ++index) {
        if (strcmp(g_hala_quantum_acceptance_cases[index].case_id, case_id) == 0) {
            return &g_hala_quantum_acceptance_cases[index];
        }
    }
    return NULL;
}

const hala_quantum_workspace_entry_t* hala_quantum_workspace_entry_get(void) {
    return &g_hala_quantum_workspace_entry;
}

size_t hala_quantum_acceptance_baseline_observation_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_baseline_observations);
}

const hala_quantum_metric_observation_t* hala_quantum_acceptance_baseline_observation_at(
    size_t index) {
    return (const hala_quantum_metric_observation_t*)hala_quantum_foundation_struct_at(
        g_hala_quantum_acceptance_baseline_observations,
        sizeof(g_hala_quantum_acceptance_baseline_observations[0]),
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_baseline_observations),
        index);
}

const hala_quantum_metric_observation_t* hala_quantum_acceptance_baseline_observation_find(
    const char* metric_id) {
    return hala_quantum_metric_observation_find(
        g_hala_quantum_acceptance_baseline_observations,
        HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_baseline_observations),
        metric_id);
}

size_t hala_quantum_archive_record_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
}

hala_status_t hala_quantum_archive_record_get(size_t index,
                                              hala_quantum_archive_record_t* record) {
    const hala_quantum_formal_object_t* formal_object;
    formal_object = hala_quantum_formal_object_at(index);
    if (!formal_object) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_archive_record_init_from_formal_object(formal_object, record);
}

hala_status_t hala_quantum_archive_record_lookup(const char* object_id,
                                                 hala_quantum_archive_record_t* record) {
    const hala_quantum_formal_object_t* formal_object = hala_quantum_formal_object_find(object_id);
    if (!formal_object) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_archive_record_init_from_formal_object(formal_object, record);
}

hala_status_t hala_quantum_archive_record_format(const hala_quantum_archive_record_t* record,
                                                 char* buffer,
                                                 int32_t buffer_size,
                                                 int32_t* written) {
    const char* kind_name;
    const char* commitment_name;
    if (!record) {
        return HALA_ERR_NULL_PTR;
    }
    kind_name = hala_quantum_asset_kind_name(record->asset_kind);
    commitment_name = hala_quantum_commitment_name(record->commitment);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "object_id=%s\n"
                                   "asset_kind=%s\n"
                                   "storage_mask=%u\n"
                                   "display_name=%s\n"
                                   "workflow_ids=%s\n"
                                   "asset_path=%s\n"
                                   "version_tag=%s\n"
                                   "commitment=%s\n"
                                   "integration_targets=%s\n"
                                   "archive_scope=%s\n"
                                   "trace_anchor=%s\n",
                                   record->object_id ? record->object_id : "",
                                   kind_name ? kind_name : "state",
                                   (unsigned)record->storage_mask,
                                   record->display_name ? record->display_name : "",
                                   record->workflow_ids_csv ? record->workflow_ids_csv : "",
                                   record->asset_path ? record->asset_path : "",
                                   record->version_tag ? record->version_tag : "",
                                   commitment_name ? commitment_name : "public_mainline",
                                   record->integration_targets_csv ? record->integration_targets_csv : "",
                                   record->archive_scope ? record->archive_scope : "",
                                   record->trace_anchor ? record->trace_anchor : "");
}

size_t hala_quantum_workspace_asset_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
}

hala_status_t hala_quantum_workspace_asset_get(size_t index,
                                               hala_quantum_workspace_asset_t* asset) {
    const hala_quantum_formal_object_t* formal_object;
    formal_object = hala_quantum_formal_object_at(index);
    if (!formal_object) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_workspace_asset_init_from_formal_object(formal_object, asset);
}

hala_status_t hala_quantum_workspace_asset_lookup(const char* object_id,
                                                  hala_quantum_workspace_asset_t* asset) {
    const hala_quantum_formal_object_t* formal_object = hala_quantum_formal_object_find(object_id);
    if (!formal_object) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_workspace_asset_init_from_formal_object(formal_object, asset);
}

hala_status_t hala_quantum_integration_target_asset_count(
    const char* integration_target,
    size_t* count) {
    size_t index;
    size_t matches = 0u;
    if (!integration_target || !count) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_quantum_integration_target_supported(integration_target)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects); ++index) {
        if (hala_quantum_csv_contains_token(
                g_hala_quantum_formal_objects[index].integration_targets_csv,
                integration_target)) {
            ++matches;
        }
    }
    *count = matches;
    return HALA_OK;
}

hala_status_t hala_quantum_integration_target_asset_get(
    const char* integration_target,
    size_t index,
    hala_quantum_workspace_asset_t* asset) {
    size_t match_index = 0u;
    size_t object_index;
    if (!integration_target || !asset) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_quantum_integration_target_supported(integration_target)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (object_index = 0u;
         object_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
         ++object_index) {
        const hala_quantum_formal_object_t* formal_object = &g_hala_quantum_formal_objects[object_index];
        if (!hala_quantum_csv_contains_token(
                formal_object->integration_targets_csv,
                integration_target)) {
            continue;
        }
        if (match_index == index) {
            return hala_quantum_workspace_asset_init_from_formal_object(formal_object, asset);
        }
        ++match_index;
    }
    return HALA_ERR_INVALID_ARG;
}

hala_status_t hala_quantum_workflow_asset_count(const char* workflow_id,
                                                size_t* count) {
    size_t index;
    size_t matches = 0u;
    if (!workflow_id || !count) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_quantum_workflow_find(workflow_id)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects); ++index) {
        if (hala_quantum_csv_contains_token(
                g_hala_quantum_formal_objects[index].required_workflows_csv,
                workflow_id)) {
            ++matches;
        }
    }
    *count = matches;
    return HALA_OK;
}

hala_status_t hala_quantum_workflow_asset_get(const char* workflow_id,
                                              size_t index,
                                              hala_quantum_workspace_asset_t* asset) {
    size_t match_index = 0u;
    size_t object_index;
    if (!workflow_id || !asset) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_quantum_workflow_find(workflow_id)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (object_index = 0u;
         object_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_formal_objects);
         ++object_index) {
        const hala_quantum_formal_object_t* formal_object = &g_hala_quantum_formal_objects[object_index];
        if (!hala_quantum_csv_contains_token(formal_object->required_workflows_csv, workflow_id)) {
            continue;
        }
        if (match_index == index) {
            return hala_quantum_workspace_asset_init_from_formal_object(formal_object, asset);
        }
        ++match_index;
    }
    return HALA_ERR_INVALID_ARG;
}

hala_status_t hala_quantum_workspace_asset_format(const hala_quantum_workspace_asset_t* asset,
                                                  char* buffer,
                                                  int32_t buffer_size,
                                                  int32_t* written) {
    const char* kind_name;
    const char* commitment_name;
    if (!asset) {
        return HALA_ERR_NULL_PTR;
    }
    kind_name = hala_quantum_asset_kind_name(asset->asset_kind);
    commitment_name = hala_quantum_commitment_name(asset->commitment);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "object_id=%s\n"
                                   "asset_kind=%s\n"
                                   "storage_mask=%u\n"
                                   "display_name=%s\n"
                                   "asset_path=%s\n"
                                   "commitment=%s\n"
                                   "workflow_ids=%s\n"
                                   "integration_targets=%s\n"
                                   "diagnostic_tags=%s\n"
                                   "compare_anchor=%s\n"
                                   "archive_scope=%s\n"
                                   "trace_anchor=%s\n",
                                   asset->object_id ? asset->object_id : "",
                                   kind_name ? kind_name : "state",
                                   (unsigned)asset->storage_mask,
                                   asset->display_name ? asset->display_name : "",
                                   asset->asset_path ? asset->asset_path : "",
                                   commitment_name ? commitment_name : "public_mainline",
                                   asset->workflow_ids_csv ? asset->workflow_ids_csv : "",
                                   asset->integration_targets_csv ? asset->integration_targets_csv : "",
                                   asset->diagnostic_tags_csv ? asset->diagnostic_tags_csv : "",
                                   asset->compare_anchor ? asset->compare_anchor : "",
                                   asset->archive_scope ? asset->archive_scope : "",
                                   asset->trace_anchor ? asset->trace_anchor : "");
}

size_t hala_quantum_workspace_artifact_count(void) {
    return HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
}

hala_status_t hala_quantum_workspace_artifact_get(size_t index,
                                                  hala_quantum_workspace_artifact_t* artifact) {
    const hala_quantum_workspace_artifact_t* source =
        (const hala_quantum_workspace_artifact_t*)hala_quantum_foundation_struct_at(
            g_hala_quantum_workspace_artifacts,
            sizeof(g_hala_quantum_workspace_artifacts[0]),
            HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts),
            index);
    if (!source || !artifact) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(artifact, 0, sizeof(*artifact));
    *artifact = *source;
    artifact->integration_targets_csv = hala_quantum_workspace_artifact_integration_targets_csv(source);
    hala_quantum_workspace_artifact_apply_object_identity(artifact);
    return HALA_OK;
}

hala_status_t hala_quantum_workspace_artifact_lookup(const char* asset_id,
                                                     hala_quantum_workspace_artifact_t* artifact) {
    const hala_quantum_workspace_artifact_t* source =
        hala_quantum_workspace_artifact_find_by_id(asset_id);
    if (!source || !artifact) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(artifact, 0, sizeof(*artifact));
    *artifact = *source;
    artifact->integration_targets_csv = hala_quantum_workspace_artifact_integration_targets_csv(source);
    hala_quantum_workspace_artifact_apply_object_identity(artifact);
    return HALA_OK;
}

hala_status_t hala_quantum_workspace_bundle_artifact_count(const char* example_id,
                                                           size_t* count) {
    size_t index;
    size_t matches = 0u;
    if (!example_id || !count) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_quantum_public_example_find(example_id)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts); ++index) {
        const hala_quantum_workspace_artifact_t* artifact = &g_hala_quantum_workspace_artifacts[index];
        if (strcmp(artifact->source_kind, "public_example") != 0) {
            continue;
        }
        if (strcmp(artifact->source_id, example_id) == 0) {
            ++matches;
        }
    }
    *count = matches;
    return HALA_OK;
}

hala_status_t hala_quantum_workspace_bundle_artifact_get(
    const char* example_id,
    size_t index,
    hala_quantum_workspace_artifact_t* artifact) {
    const hala_quantum_workspace_artifact_t* source =
        hala_quantum_workspace_bundle_artifact_at_internal(example_id, index);
    if (!source || !artifact) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(artifact, 0, sizeof(*artifact));
    *artifact = *source;
    artifact->integration_targets_csv = hala_quantum_workspace_artifact_integration_targets_csv(source);
    hala_quantum_workspace_artifact_apply_object_identity(artifact);
    return HALA_OK;
}

hala_status_t hala_quantum_integration_target_artifact_count(
    const char* integration_target,
    size_t* count) {
    size_t index;
    size_t matches = 0u;
    if (!integration_target || !count) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_quantum_integration_target_supported(integration_target)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts); ++index) {
        const hala_quantum_workspace_artifact_t* artifact = &g_hala_quantum_workspace_artifacts[index];
        if (hala_quantum_csv_contains_token(
                hala_quantum_workspace_artifact_integration_targets_csv(artifact),
                integration_target)) {
            ++matches;
        }
    }
    *count = matches;
    return HALA_OK;
}

hala_status_t hala_quantum_integration_target_artifact_get(
    const char* integration_target,
    size_t index,
    hala_quantum_workspace_artifact_t* artifact) {
    size_t match_index = 0u;
    size_t artifact_index;
    if (!integration_target || !artifact) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_quantum_integration_target_supported(integration_target)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (artifact_index = 0u;
         artifact_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++artifact_index) {
        const hala_quantum_workspace_artifact_t* source =
            &g_hala_quantum_workspace_artifacts[artifact_index];
        if (!hala_quantum_csv_contains_token(
                hala_quantum_workspace_artifact_integration_targets_csv(source),
                integration_target)) {
            continue;
        }
        if (match_index == index) {
            memset(artifact, 0, sizeof(*artifact));
            *artifact = *source;
            artifact->integration_targets_csv =
                hala_quantum_workspace_artifact_integration_targets_csv(source);
            hala_quantum_workspace_artifact_apply_object_identity(artifact);
            return HALA_OK;
        }
        ++match_index;
    }
    return HALA_ERR_INVALID_ARG;
}

hala_status_t hala_quantum_workspace_artifact_format(
    const hala_quantum_workspace_artifact_t* artifact,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* kind_name;
    const char* storage_name;
    if (!artifact) {
        return HALA_ERR_NULL_PTR;
    }
    kind_name = hala_quantum_asset_kind_name(artifact->asset_kind);
    storage_name = hala_quantum_storage_kind_name(artifact->storage_kind);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "asset_id=%s\n"
                                   "asset_kind=%s\n"
                                   "storage_kind=%s\n"
                                   "object_family=%s\n"
                                   "object_role=%s\n"
                                   "display_name=%s\n"
                                   "workspace_path=%s\n"
                                   "scenario=%s\n"
                                   "workflow_ids=%s\n"
                                   "integration_targets=%s\n"
                                   "source_id=%s\n"
                                   "source_kind=%s\n"
                                   "compare_anchor=%s\n"
                                   "archive_scope=%s\n"
                                   "diagnostic_tags=%s\n"
                                   "trace_anchor=%s\n"
                                   "public_sample=%d\n",
                                   artifact->asset_id ? artifact->asset_id : "",
                                   kind_name ? kind_name : "state",
                                   storage_name ? storage_name : "state_vector",
                                   hala_quantum_workspace_artifact_object_family(artifact),
                                   hala_quantum_workspace_artifact_object_role(artifact),
                                   artifact->display_name ? artifact->display_name : "",
                                   artifact->workspace_path ? artifact->workspace_path : "",
                                   artifact->scenario ? artifact->scenario : "",
                                   artifact->workflow_ids_csv ? artifact->workflow_ids_csv : "",
                                   hala_quantum_workspace_artifact_integration_targets_csv(artifact),
                                   artifact->source_id ? artifact->source_id : "",
                                   artifact->source_kind ? artifact->source_kind : "",
                                   artifact->compare_anchor ? artifact->compare_anchor : "",
                                   artifact->archive_scope_csv ? artifact->archive_scope_csv : "",
                                   artifact->diagnostic_tags_csv ? artifact->diagnostic_tags_csv : "",
                                   artifact->trace_anchor_csv ? artifact->trace_anchor_csv : "",
                                   artifact->public_sample);
}

hala_status_t hala_quantum_workspace_artifact_compare(
    const char* left_asset_id,
    const char* right_asset_id,
    hala_quantum_workspace_artifact_compare_report_t* report) {
    const hala_quantum_workspace_artifact_t* left;
    const hala_quantum_workspace_artifact_t* right;
    if (!left_asset_id || !right_asset_id || !report) {
        return HALA_ERR_INVALID_ARG;
    }
    left = hala_quantum_workspace_artifact_find_by_id(left_asset_id);
    right = hala_quantum_workspace_artifact_find_by_id(right_asset_id);
    if (!left || !right) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(report, 0, sizeof(*report));
    report->left_asset_id = left->asset_id;
    report->right_asset_id = right->asset_id;
    report->left_asset_kind = left->asset_kind;
    report->right_asset_kind = right->asset_kind;
    report->left_storage_kind = left->storage_kind;
    report->right_storage_kind = right->storage_kind;
    report->shared_workflow_count = hala_quantum_csv_shared_token_count(
        left->workflow_ids_csv,
        right->workflow_ids_csv);
    report->same_asset_kind = left->asset_kind == right->asset_kind;
    report->same_storage_kind = left->storage_kind == right->storage_kind;
    report->same_scenario = hala_quantum_strings_equal(left->scenario, right->scenario);
    report->same_source_kind = hala_quantum_strings_equal(left->source_kind, right->source_kind);
    report->same_workflow_ids =
        hala_quantum_strings_equal(left->workflow_ids_csv, right->workflow_ids_csv);
    report->same_compare_anchor =
        hala_quantum_strings_equal(left->compare_anchor, right->compare_anchor);
    report->same_archive_scope =
        hala_quantum_strings_equal(left->archive_scope_csv, right->archive_scope_csv);
    report->same_diagnostic_tags =
        hala_quantum_strings_equal(left->diagnostic_tags_csv, right->diagnostic_tags_csv);
    report->same_trace_anchor =
        hala_quantum_strings_equal(left->trace_anchor_csv, right->trace_anchor_csv);
    report->same_public_sample = left->public_sample == right->public_sample;
    report->comparable = report->same_asset_kind;
    report->difference_count += report->same_asset_kind ? 0u : 1u;
    report->difference_count += report->same_storage_kind ? 0u : 1u;
    report->difference_count += report->same_scenario ? 0u : 1u;
    report->difference_count += report->same_source_kind ? 0u : 1u;
    report->difference_count += report->same_workflow_ids ? 0u : 1u;
    report->difference_count += report->same_compare_anchor ? 0u : 1u;
    report->difference_count += report->same_archive_scope ? 0u : 1u;
    report->difference_count += report->same_diagnostic_tags ? 0u : 1u;
    report->difference_count += report->same_trace_anchor ? 0u : 1u;
    report->difference_count += report->same_public_sample ? 0u : 1u;
    return HALA_OK;
}

hala_status_t hala_quantum_workspace_artifact_compare_report_format(
    const hala_quantum_workspace_artifact_compare_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* left_kind_name;
    const char* right_kind_name;
    const char* left_storage_name;
    const char* right_storage_name;
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    left_kind_name = hala_quantum_asset_kind_name(report->left_asset_kind);
    right_kind_name = hala_quantum_asset_kind_name(report->right_asset_kind);
    left_storage_name = hala_quantum_storage_kind_name(report->left_storage_kind);
    right_storage_name = hala_quantum_storage_kind_name(report->right_storage_kind);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "left_asset_id=%s\n"
                                   "right_asset_id=%s\n"
                                   "left_asset_kind=%s\n"
                                   "right_asset_kind=%s\n"
                                   "left_storage_kind=%s\n"
                                   "right_storage_kind=%s\n"
                                   "comparable=%d\n"
                                   "same_asset_kind=%d\n"
                                   "same_storage_kind=%d\n"
                                   "same_scenario=%d\n"
                                   "same_source_kind=%d\n"
                                   "same_workflow_ids=%d\n"
                                   "same_compare_anchor=%d\n"
                                   "same_archive_scope=%d\n"
                                   "same_diagnostic_tags=%d\n"
                                   "same_trace_anchor=%d\n"
                                   "same_public_sample=%d\n"
                                   "shared_workflow_count=%zu\n"
                                   "difference_count=%zu\n",
                                   report->left_asset_id ? report->left_asset_id : "",
                                   report->right_asset_id ? report->right_asset_id : "",
                                   left_kind_name ? left_kind_name : "state",
                                   right_kind_name ? right_kind_name : "state",
                                   left_storage_name ? left_storage_name : "state_vector",
                                   right_storage_name ? right_storage_name : "state_vector",
                                   report->comparable,
                                   report->same_asset_kind,
                                   report->same_storage_kind,
                                   report->same_scenario,
                                   report->same_source_kind,
                                   report->same_workflow_ids,
                                   report->same_compare_anchor,
                                   report->same_archive_scope,
                                   report->same_diagnostic_tags,
                                   report->same_trace_anchor,
                                   report->same_public_sample,
                                   report->shared_workflow_count,
                                   report->difference_count);
}

hala_status_t hala_quantum_acceptance_gate_evaluate(
    const char* gate_id,
    double observed_value,
    hala_quantum_gate_evaluation_t* evaluation) {
    const hala_quantum_acceptance_gate_contract_t* gate;
    if (!gate_id || !evaluation) {
        return HALA_ERR_INVALID_ARG;
    }
    gate = hala_quantum_acceptance_gate_find_by_id(gate_id);
    if (!gate) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(evaluation, 0, sizeof(*evaluation));
    evaluation->gate_id = gate->gate_id;
    evaluation->dimension = gate->dimension;
    evaluation->metric_id = gate->metric_id;
    evaluation->comparator = gate->comparator;
    evaluation->threshold = gate->threshold;
    evaluation->observed_value = observed_value;
    evaluation->unit = gate->unit;
    evaluation->evidence_assets_csv = gate->evidence_assets_csv;
    evaluation->diagnostic_tag = hala_quantum_acceptance_diagnostic_tag(gate->dimension);
    evaluation->passed =
        hala_quantum_comparator_passes(gate->comparator, observed_value, gate->threshold);
    return HALA_OK;
}

hala_status_t hala_quantum_acceptance_report_gate_get(
    const hala_quantum_metric_observation_t* observations,
    size_t observation_count,
    size_t index,
    hala_quantum_gate_evaluation_t* evaluation) {
    const hala_quantum_acceptance_gate_contract_t* gate;
    const hala_quantum_metric_observation_t* observation;
    gate = hala_quantum_acceptance_gate_contract_at(index);
    if (!gate || !evaluation || !observations || observation_count == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    observation = hala_quantum_metric_observation_find(observations,
                                                       observation_count,
                                                       gate->metric_id);
    if (!observation) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_acceptance_gate_evaluate(gate->gate_id, observation->value, evaluation);
}

hala_status_t hala_quantum_acceptance_report_evaluate(
    const hala_quantum_metric_observation_t* observations,
    size_t observation_count,
    hala_quantum_acceptance_report_t* report) {
    size_t index;
    int32_t passed = 0;
    if (!observations || observation_count == 0u || !report) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(report, 0, sizeof(*report));
    report->packet_id = HALA_QUANTUM_FOUNDATION_PACKET_ID;
    report->stage = HALA_QUANTUM_STAGE_FOUNDATION_FREEZE;
    report->gate_count = (int32_t)HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_gates);
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_acceptance_gates); ++index) {
        hala_quantum_gate_evaluation_t evaluation;
        hala_status_t status =
            hala_quantum_acceptance_report_gate_get(observations, observation_count, index, &evaluation);
        if (status != HALA_OK) {
            return status;
        }
        if (evaluation.passed) {
            ++passed;
        }
    }
    report->passed_gate_count = passed;
    report->failed_gate_count = report->gate_count - passed;
    report->all_passed = report->failed_gate_count == 0 ? 1 : 0;
    report->pass_ratio = report->gate_count > 0
                             ? (double)report->passed_gate_count / (double)report->gate_count
                             : 1.0;
    return HALA_OK;
}

hala_status_t hala_quantum_metric_observation_format(
    const hala_quantum_metric_observation_t* observation,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    if (!observation) {
        return HALA_ERR_NULL_PTR;
    }
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "metric_id=%s\n"
                                   "value=%.12g\n"
                                   "evidence_asset=%s\n",
                                   observation->metric_id ? observation->metric_id : "",
                                   observation->value,
                                   observation->evidence_asset ? observation->evidence_asset : "");
}

hala_status_t hala_quantum_gate_evaluation_format(
    const hala_quantum_gate_evaluation_t* evaluation,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* dimension_name;
    if (!evaluation) {
        return HALA_ERR_NULL_PTR;
    }
    dimension_name = hala_quantum_gate_dimension_name(evaluation->dimension);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "gate_id=%s\n"
                                   "dimension=%s\n"
                                   "metric_id=%s\n"
                                   "comparator=%s\n"
                                   "threshold=%.12g\n"
                                   "observed_value=%.12g\n"
                                   "unit=%s\n"
                                   "passed=%d\n"
                                   "evidence_assets=%s\n"
                                   "diagnostic_tag=%s\n",
                                   evaluation->gate_id ? evaluation->gate_id : "",
                                   dimension_name ? dimension_name : "correctness",
                                   evaluation->metric_id ? evaluation->metric_id : "",
                                   evaluation->comparator ? evaluation->comparator : "",
                                   evaluation->threshold,
                                   evaluation->observed_value,
                                   evaluation->unit ? evaluation->unit : "",
                                   evaluation->passed,
                                   evaluation->evidence_assets_csv ? evaluation->evidence_assets_csv : "",
                                   evaluation->diagnostic_tag ? evaluation->diagnostic_tag : "");
}

hala_status_t hala_quantum_acceptance_report_format(
    const hala_quantum_acceptance_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* stage_name;
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    stage_name = hala_quantum_stage_name(report->stage);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "packet_id=%s\n"
                                   "stage=%s\n"
                                   "gate_count=%d\n"
                                   "passed_gate_count=%d\n"
                                   "failed_gate_count=%d\n"
                                   "pass_ratio=%.6f\n"
                                   "all_passed=%d\n",
                                   report->packet_id ? report->packet_id : "",
                                   stage_name ? stage_name : "foundation_freeze",
                                   report->gate_count,
                                   report->passed_gate_count,
                                    report->failed_gate_count,
                                    report->pass_ratio,
                                    report->all_passed);
}

hala_status_t hala_quantum_delivery_coverage_get(
    hala_quantum_delivery_coverage_t* coverage) {
    return hala_quantum_delivery_coverage_fill(coverage);
}

hala_status_t hala_quantum_delivery_coverage_format(
    const hala_quantum_delivery_coverage_t* coverage,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    if (!coverage) {
        return HALA_ERR_NULL_PTR;
    }
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "function_count=%zu\n"
                                   "performance_count=%zu\n"
                                   "diagnostic_count=%zu\n"
                                   "documentation_count=%zu\n"
                                   "template_count=%zu\n"
                                   "public_sample_count=%zu\n"
                                   "public_capability_count=%zu\n"
                                   "internal_validation_capability_count=%zu\n",
                                   coverage->function_count,
                                   coverage->performance_count,
                                   coverage->diagnostic_count,
                                   coverage->documentation_count,
                                   coverage->template_count,
                                   coverage->public_sample_count,
                                   coverage->public_capability_count,
                                   coverage->internal_validation_capability_count);
}

hala_status_t hala_quantum_first_usable_readiness_report_get(
    hala_quantum_first_usable_readiness_report_t* report) {
    return hala_quantum_first_usable_readiness_report_fill(report);
}

hala_status_t hala_quantum_first_usable_readiness_report_format(
    const hala_quantum_first_usable_readiness_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* current_stage_name;
    const char* target_stage_name;
    const char* status_name;
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    current_stage_name = hala_quantum_stage_name(report->current_stage);
    target_stage_name = hala_quantum_stage_name(report->target_stage);
    status_name = report->ready ? "ready" : "blocked";
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "packet_id=%s\n"
                                   "current_stage=%s\n"
                                   "target_stage=%s\n"
                                   "target_stage_focus=%s\n"
                                   "status=%s\n"
                                   "foundation_ready=%d\n"
                                   "acceptance_all_passed=%d\n"
                                   "public_capability_count=%zu\n"
                                   "internal_validation_capability_count=%zu\n"
                                   "deliverable_count=%zu\n"
                                   "runtime_alignment_count=%zu\n"
                                   "integration_target_count=%zu\n"
                                   "reference_profile_count=%zu\n"
                                   "hardware_lane_count=%zu\n"
                                   "external_bridge_count=%zu\n"
                                   "pending_promotion_count=%zu\n"
                                   "blocking_bridge_count=%zu\n"
                                   "missing_delivery_category_count=%zu\n"
                                   "blocking_reason_count=%zu\n",
                                   report->packet_id ? report->packet_id : "",
                                   current_stage_name ? current_stage_name : "foundation_freeze",
                                   target_stage_name ? target_stage_name : "first_usable",
                                   report->target_stage_focus ? report->target_stage_focus : "",
                                   status_name,
                                   report->foundation_ready,
                                   report->acceptance_all_passed,
                                   report->public_capability_count,
                                   report->internal_validation_capability_count,
                                   report->deliverable_count,
                                   report->runtime_alignment_count,
                                   report->integration_target_count,
                                   report->reference_profile_count,
                                   report->hardware_lane_count,
                                   report->external_bridge_count,
                                   report->pending_promotion_count,
                                   report->blocking_bridge_count,
                                   report->missing_delivery_category_count,
                                   report->blocking_reason_count);
}

static hala_status_t hala_quantum_json_append_first_usable_readiness_report_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_first_usable_readiness_report_t* report,
    unsigned indent_level);

hala_status_t hala_quantum_first_usable_readiness_report_format_json(
    const hala_quantum_first_usable_readiness_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    if (!report || !required_size) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_first_usable_readiness_report_object(
        &writer,
        report,
        0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

hala_status_t hala_quantum_cross_module_readiness_report_get(
    hala_quantum_cross_module_readiness_report_t* report) {
    return hala_quantum_cross_module_readiness_report_fill(report);
}

hala_status_t hala_quantum_cross_module_readiness_report_format(
    const hala_quantum_cross_module_readiness_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* current_stage_name;
    const char* target_stage_name;
    const char* status_name;
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    current_stage_name = hala_quantum_stage_name(report->current_stage);
    target_stage_name = hala_quantum_stage_name(report->target_stage);
    status_name = report->ready ? "ready" : "blocked";
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "packet_id=%s\n"
                                   "current_stage=%s\n"
                                   "target_stage=%s\n"
                                   "target_stage_focus=%s\n"
                                   "status=%s\n"
                                   "foundation_ready=%d\n"
                                   "first_usable_ready=%d\n"
                                   "acceptance_all_passed=%d\n"
                                   "deliverable_count=%zu\n"
                                   "workflow_count=%zu\n"
                                   "module_relation_count=%zu\n"
                                   "integration_target_count=%zu\n"
                                   "workspace_asset_count=%zu\n"
                                   "archive_record_count=%zu\n"
                                   "pending_promotion_count=%zu\n"
                                   "missing_required_module_relation_count=%zu\n"
                                   "blocking_reason_count=%zu\n",
                                   report->packet_id ? report->packet_id : "",
                                   current_stage_name ? current_stage_name : "first_usable",
                                   target_stage_name ? target_stage_name : "cross_module",
                                   report->target_stage_focus ? report->target_stage_focus : "",
                                   status_name,
                                   report->foundation_ready,
                                   report->first_usable_ready,
                                   report->acceptance_all_passed,
                                   report->deliverable_count,
                                   report->workflow_count,
                                   report->module_relation_count,
                                   report->integration_target_count,
                                   report->workspace_asset_count,
                                   report->archive_record_count,
                                   report->pending_promotion_count,
                                   report->missing_required_module_relation_count,
                                   report->blocking_reason_count);
}

static hala_status_t hala_quantum_json_append_cross_module_readiness_report_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_cross_module_readiness_report_t* report,
    unsigned indent_level);

hala_status_t hala_quantum_cross_module_readiness_report_format_json(
    const hala_quantum_cross_module_readiness_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    if (!report || !required_size) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_cross_module_readiness_report_object(
        &writer,
        report,
        0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

hala_status_t hala_quantum_freeze_readiness_report_get(
    hala_quantum_freeze_readiness_report_t* report) {
    return hala_quantum_freeze_readiness_report_fill(report);
}

hala_status_t hala_quantum_freeze_readiness_report_format(
    const hala_quantum_freeze_readiness_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written) {
    const char* stage_name;
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    stage_name = hala_quantum_stage_name(report->stage);
    return hala_quantum_write_text(buffer,
                                   buffer_size,
                                   written,
                                   "packet_id=%s\n"
                                   "stage=%s\n"
                                   "ready=%d\n"
                                   "acceptance_all_passed=%d\n"
                                   "function_count=%zu\n"
                                   "performance_count=%zu\n"
                                   "diagnostic_count=%zu\n"
                                   "documentation_count=%zu\n"
                                   "template_count=%zu\n"
                                   "public_sample_count=%zu\n"
                                   "public_capability_count=%zu\n"
                                   "internal_validation_capability_count=%zu\n"
                                   "frozen_object_count=%zu\n"
                                   "workflow_count=%zu\n"
                                   "stage_deliverable_count=%zu\n"
                                   "acceptance_case_count=%zu\n"
                                   "public_example_count=%zu\n"
                                   "workspace_asset_count=%zu\n"
                                   "archive_record_count=%zu\n"
                                   "promotion_track_count=%zu\n"
                                   "external_bridge_count=%zu\n"
                                   "missing_delivery_category_count=%zu\n"
                                   "missing_required_public_capability_count=%zu\n"
                                   "missing_required_promotion_track_count=%zu\n"
                                   "missing_required_module_relation_count=%zu\n"
                                   "missing_workspace_entry_public_example_count=%zu\n"
                                   "missing_workspace_entry_acceptance_case_count=%zu\n"
                                   "failed_acceptance_gate_count=%zu\n"
                                   "pending_first_usable_promotion_count=%zu\n",
                                   report->packet_id ? report->packet_id : "",
                                   stage_name ? stage_name : "foundation_freeze",
                                   report->ready,
                                   report->acceptance_all_passed,
                                   report->function_count,
                                   report->performance_count,
                                   report->diagnostic_count,
                                   report->documentation_count,
                                   report->template_count,
                                   report->public_sample_count,
                                   report->public_capability_count,
                                   report->internal_validation_capability_count,
                                   report->frozen_object_count,
                                   report->workflow_count,
                                   report->stage_deliverable_count,
                                   report->acceptance_case_count,
                                   report->public_example_count,
                                   report->workspace_asset_count,
                                   report->archive_record_count,
                                   report->promotion_track_count,
                                   report->external_bridge_count,
                                   report->missing_delivery_category_count,
                                   report->missing_required_public_capability_count,
                                   report->missing_required_promotion_track_count,
                                   report->missing_required_module_relation_count,
                                   report->missing_workspace_entry_public_example_count,
                                   report->missing_workspace_entry_acceptance_case_count,
                                   report->failed_acceptance_gate_count,
                                   report->pending_first_usable_promotion_count);
}

static const char* hala_quantum_formal_object_id_at_json(size_t index) {
    const hala_quantum_formal_object_t* item = hala_quantum_formal_object_at(index);
    return item ? item->object_id : NULL;
}

static const char* hala_quantum_workflow_id_at_json(size_t index) {
    const hala_quantum_workflow_contract_t* item = hala_quantum_workflow_at(index);
    return item ? item->workflow_id : NULL;
}

static const char* hala_quantum_acceptance_gate_id_at_json(size_t index) {
    const hala_quantum_acceptance_gate_contract_t* item =
        hala_quantum_acceptance_gate_contract_at(index);
    return item ? item->gate_id : NULL;
}

static const char* hala_quantum_template_asset_id_at_json(size_t index) {
    const hala_quantum_template_asset_t* item = hala_quantum_template_asset_at(index);
    return item ? item->template_id : NULL;
}

static const char* hala_quantum_stage_deliverable_id_at_json(size_t index) {
    const hala_quantum_stage_deliverable_t* item = hala_quantum_stage_deliverable_at(index);
    return item ? item->deliverable_id : NULL;
}

static const char* hala_quantum_external_bridge_id_at_json(size_t index) {
    const hala_quantum_external_bridge_t* item = hala_quantum_external_bridge_at(index);
    return item ? item->bridge_id : NULL;
}

static const char* hala_quantum_promotion_track_id_at_json(size_t index) {
    const hala_quantum_capability_promotion_t* item = hala_quantum_promotion_track_at(index);
    return item ? item->capability_id : NULL;
}

static const char* hala_quantum_module_relation_id_at_json(size_t index) {
    const hala_quantum_module_relation_t* item = hala_quantum_module_relation_at(index);
    return item ? item->relation_id : NULL;
}

static const char* hala_quantum_first_usable_promotion_id_at_json(size_t index) {
    const hala_quantum_capability_promotion_t* item =
        hala_quantum_first_usable_promotion_at(index);
    return item ? item->capability_id : NULL;
}

static const char* hala_quantum_first_usable_blocking_bridge_id_at_json(size_t index) {
    const hala_quantum_external_bridge_t* item =
        hala_quantum_first_usable_blocking_bridge_at(index);
    return item ? item->bridge_id : NULL;
}

static const char* hala_quantum_cross_module_promotion_id_at_json(size_t index) {
    const hala_quantum_capability_promotion_t* item =
        hala_quantum_pending_cross_module_promotion_at(index);
    return item ? item->capability_id : NULL;
}

static const char* hala_quantum_public_example_id_at_json(size_t index) {
    const hala_quantum_public_example_t* item = hala_quantum_public_example_at(index);
    return item ? item->example_id : NULL;
}

static const char* hala_quantum_acceptance_case_id_at_json(size_t index) {
    const hala_quantum_acceptance_case_t* item = hala_quantum_acceptance_case_at(index);
    return item ? item->case_id : NULL;
}

static size_t hala_quantum_delivery_coverage_count_for_category(
    const hala_quantum_delivery_coverage_t* coverage,
    const char* category) {
    if (!coverage || !category) {
        return 0u;
    }
    if (strcmp(category, "function") == 0) {
        return coverage->function_count;
    }
    if (strcmp(category, "performance") == 0) {
        return coverage->performance_count;
    }
    if (strcmp(category, "diagnostic") == 0) {
        return coverage->diagnostic_count;
    }
    if (strcmp(category, "documentation") == 0) {
        return coverage->documentation_count;
    }
    if (strcmp(category, "template") == 0) {
        return coverage->template_count;
    }
    if (strcmp(category, "public_sample") == 0) {
        return coverage->public_sample_count;
    }
    return 0u;
}

static size_t hala_quantum_collect_missing_delivery_categories(
    const hala_quantum_delivery_coverage_t* coverage,
    const char** items,
    size_t capacity) {
    size_t count = 0u;
    size_t index;
    if (!coverage) {
        return 0u;
    }
    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_required_delivery_categories);
         ++index) {
        const char* category = g_hala_quantum_required_delivery_categories[index];
        if (hala_quantum_delivery_coverage_count_for_category(coverage, category) == 0u) {
            if (items && count < capacity) {
                items[count] = category;
            }
            ++count;
        }
    }
    return count;
}

static size_t hala_quantum_collect_first_usable_blocking_reasons(
    const hala_quantum_first_usable_readiness_report_t* report,
    const char** items,
    size_t capacity) {
    size_t count = 0u;
    if (!report) {
        return 0u;
    }
    if (!report->foundation_ready) {
        if (items && count < capacity) {
            items[count] = "foundation_freeze";
        }
        ++count;
    }
    if (report->pending_promotion_count > 0u) {
        if (items && count < capacity) {
            items[count] = "promotion_candidates";
        }
        ++count;
    }
    if (report->blocking_bridge_count > 0u) {
        if (items && count < capacity) {
            items[count] = "external_bridges";
        }
        ++count;
    }
    return count;
}

static size_t hala_quantum_collect_cross_module_blocking_reasons(
    const hala_quantum_cross_module_readiness_report_t* report,
    const char** items,
    size_t capacity) {
    size_t count = 0u;
    if (!report) {
        return 0u;
    }
    if (!report->foundation_ready) {
        if (items && count < capacity) {
            items[count] = "foundation_freeze";
        }
        ++count;
    } else if (!report->first_usable_ready) {
        if (items && count < capacity) {
            items[count] = "first_usable";
        }
        ++count;
    }
    if (report->pending_promotion_count > 0u) {
        if (items && count < capacity) {
            items[count] = "promotion_candidates";
        }
        ++count;
    }
    if (report->missing_required_module_relation_count > 0u) {
        if (items && count < capacity) {
            items[count] = "module_relations";
        }
        ++count;
    }
    return count;
}

static void hala_quantum_json_append_acceptance_report_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_acceptance_report_t* report,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "packet");
    hala_quantum_json_writer_append_json_string(writer, report->packet_id);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "stage");
    hala_quantum_json_writer_append_json_string(writer, hala_quantum_stage_name(report->stage));
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "gate_count");
    hala_quantum_json_writer_append_i64(writer, report->gate_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "passed_gate_count");
    hala_quantum_json_writer_append_i64(writer, report->passed_gate_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "failed_gate_count");
    hala_quantum_json_writer_append_i64(writer, report->failed_gate_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "pass_ratio");
    hala_quantum_json_writer_append_double(writer, report->pass_ratio);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "all_passed");
    hala_quantum_json_writer_append_bool(writer, report->all_passed != 0);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static void hala_quantum_json_append_delivery_coverage_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_delivery_coverage_t* coverage,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "function_count");
    hala_quantum_json_writer_append_size(writer, coverage->function_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "performance_count");
    hala_quantum_json_writer_append_size(writer, coverage->performance_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "diagnostic_count");
    hala_quantum_json_writer_append_size(writer, coverage->diagnostic_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "documentation_count");
    hala_quantum_json_writer_append_size(writer, coverage->documentation_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "template_count");
    hala_quantum_json_writer_append_size(writer, coverage->template_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "public_sample_count");
    hala_quantum_json_writer_append_size(writer, coverage->public_sample_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "public_capability_count");
    hala_quantum_json_writer_append_size(writer, coverage->public_capability_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "internal_validation_capability_count");
    hala_quantum_json_writer_append_size(writer, coverage->internal_validation_capability_count);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static hala_status_t hala_quantum_json_append_first_usable_readiness_report_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_first_usable_readiness_report_t* report,
    unsigned indent_level) {
    hala_quantum_delivery_coverage_t coverage;
    const char* missing_delivery_categories
        [HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_required_delivery_categories)];
    const char* blocking_reasons[3];
    size_t missing_delivery_count;
    size_t blocking_reason_count;
    hala_status_t status;

    if (!writer || !report) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_quantum_delivery_coverage_fill(&coverage);
    if (status != HALA_OK) {
        return status;
    }
    missing_delivery_count = hala_quantum_collect_missing_delivery_categories(
        &coverage,
        missing_delivery_categories,
        HALA_QUANTUM_ARRAY_COUNT(missing_delivery_categories));
    blocking_reason_count = hala_quantum_collect_first_usable_blocking_reasons(
        report,
        blocking_reasons,
        HALA_QUANTUM_ARRAY_COUNT(blocking_reasons));

    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "packet");
    hala_quantum_json_writer_append_json_string(writer, report->packet_id);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "current_stage");
    hala_quantum_json_writer_append_json_string(
        writer,
        hala_quantum_stage_name(report->current_stage));
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "target_stage");
    hala_quantum_json_writer_append_json_string(
        writer,
        hala_quantum_stage_name(report->target_stage));
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "target_stage_focus");
    hala_quantum_json_writer_append_json_string(writer, report->target_stage_focus);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "status");
    hala_quantum_json_writer_append_json_string(writer, report->ready ? "ready" : "blocked");
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "foundation_ready");
    hala_quantum_json_writer_append_bool(writer, report->foundation_ready != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "acceptance_all_passed");
    hala_quantum_json_writer_append_bool(writer, report->acceptance_all_passed != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "public_capability_count");
    hala_quantum_json_writer_append_size(writer, report->public_capability_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "internal_validation_capability_count");
    hala_quantum_json_writer_append_size(writer, report->internal_validation_capability_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "deliverable_count");
    hala_quantum_json_writer_append_size(writer, report->deliverable_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "runtime_alignment_count");
    hala_quantum_json_writer_append_size(writer, report->runtime_alignment_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "integration_target_count");
    hala_quantum_json_writer_append_size(writer, report->integration_target_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "reference_profile_count");
    hala_quantum_json_writer_append_size(writer, report->reference_profile_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "hardware_lane_count");
    hala_quantum_json_writer_append_size(writer, report->hardware_lane_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "external_bridge_count");
    hala_quantum_json_writer_append_size(writer, report->external_bridge_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "pending_promotion_count");
    hala_quantum_json_writer_append_size(writer, report->pending_promotion_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "blocking_bridge_count");
    hala_quantum_json_writer_append_size(writer, report->blocking_bridge_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "missing_delivery_category_count");
    hala_quantum_json_writer_append_size(writer, report->missing_delivery_category_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "blocking_reason_count");
    hala_quantum_json_writer_append_size(writer, report->blocking_reason_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "pending_promotion_capability_ids");
    hala_quantum_json_append_string_array(writer,
                                          report->pending_promotion_count,
                                          hala_quantum_first_usable_promotion_id_at_json,
                                          indent_level + 1u);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "blocking_bridge_ids");
    hala_quantum_json_append_string_array(writer,
                                          report->blocking_bridge_count,
                                          hala_quantum_first_usable_blocking_bridge_id_at_json,
                                          indent_level + 1u);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "missing_delivery_categories");
    hala_quantum_json_append_const_string_array(writer,
                                                missing_delivery_categories,
                                                missing_delivery_count,
                                                indent_level + 1u);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "blocking_reasons");
    hala_quantum_json_append_const_string_array(writer,
                                                blocking_reasons,
                                                blocking_reason_count,
                                                indent_level + 1u);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
    return HALA_OK;
}

static hala_status_t hala_quantum_json_append_cross_module_readiness_report_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_cross_module_readiness_report_t* report,
    unsigned indent_level) {
    const char* missing_required_module_relations
        [HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_required_module_relation_peers)];
    const char* blocking_reasons[4];
    size_t missing_relation_count;
    size_t blocking_reason_count;

    if (!writer || !report) {
        return HALA_ERR_INVALID_ARG;
    }

    missing_relation_count = hala_quantum_collect_missing_required_module_relations(
        missing_required_module_relations,
        HALA_QUANTUM_ARRAY_COUNT(missing_required_module_relations));
    blocking_reason_count = hala_quantum_collect_cross_module_blocking_reasons(
        report,
        blocking_reasons,
        HALA_QUANTUM_ARRAY_COUNT(blocking_reasons));

    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "packet");
    hala_quantum_json_writer_append_json_string(writer, report->packet_id);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "current_stage");
    hala_quantum_json_writer_append_json_string(
        writer,
        hala_quantum_stage_name(report->current_stage));
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "target_stage");
    hala_quantum_json_writer_append_json_string(
        writer,
        hala_quantum_stage_name(report->target_stage));
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "target_stage_focus");
    hala_quantum_json_writer_append_json_string(writer, report->target_stage_focus);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "status");
    hala_quantum_json_writer_append_json_string(writer, report->ready ? "ready" : "blocked");
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "foundation_ready");
    hala_quantum_json_writer_append_bool(writer, report->foundation_ready != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "first_usable_ready");
    hala_quantum_json_writer_append_bool(writer, report->first_usable_ready != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "acceptance_all_passed");
    hala_quantum_json_writer_append_bool(writer, report->acceptance_all_passed != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "deliverable_count");
    hala_quantum_json_writer_append_size(writer, report->deliverable_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workflow_count");
    hala_quantum_json_writer_append_size(writer, report->workflow_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "module_relation_count");
    hala_quantum_json_writer_append_size(writer, report->module_relation_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "integration_target_count");
    hala_quantum_json_writer_append_size(writer, report->integration_target_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workspace_asset_count");
    hala_quantum_json_writer_append_size(writer, report->workspace_asset_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "archive_record_count");
    hala_quantum_json_writer_append_size(writer, report->archive_record_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "pending_promotion_count");
    hala_quantum_json_writer_append_size(writer, report->pending_promotion_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "missing_required_module_relation_count");
    hala_quantum_json_writer_append_size(writer, report->missing_required_module_relation_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "blocking_reason_count");
    hala_quantum_json_writer_append_size(writer, report->blocking_reason_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "pending_promotion_capability_ids");
    hala_quantum_json_append_string_array(writer,
                                          report->pending_promotion_count,
                                          hala_quantum_cross_module_promotion_id_at_json,
                                          indent_level + 1u);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "missing_required_module_relations");
    hala_quantum_json_append_const_string_array(writer,
                                                missing_required_module_relations,
                                                missing_relation_count,
                                                indent_level + 1u);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "blocking_reasons");
    hala_quantum_json_append_const_string_array(writer,
                                                blocking_reasons,
                                                blocking_reason_count,
                                                indent_level + 1u);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
    return HALA_OK;
}

static void hala_quantum_json_append_freeze_readiness_report_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_freeze_readiness_report_t* report,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "packet");
    hala_quantum_json_writer_append_json_string(writer, report->packet_id);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "stage");
    hala_quantum_json_writer_append_json_string(writer, hala_quantum_stage_name(report->stage));
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "ready");
    hala_quantum_json_writer_append_bool(writer, report->ready != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "acceptance_all_passed");
    hala_quantum_json_writer_append_bool(writer, report->acceptance_all_passed != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "function_count");
    hala_quantum_json_writer_append_size(writer, report->function_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "performance_count");
    hala_quantum_json_writer_append_size(writer, report->performance_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "diagnostic_count");
    hala_quantum_json_writer_append_size(writer, report->diagnostic_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "documentation_count");
    hala_quantum_json_writer_append_size(writer, report->documentation_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "template_count");
    hala_quantum_json_writer_append_size(writer, report->template_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "public_sample_count");
    hala_quantum_json_writer_append_size(writer, report->public_sample_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "public_capability_count");
    hala_quantum_json_writer_append_size(writer, report->public_capability_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "internal_validation_capability_count");
    hala_quantum_json_writer_append_size(writer, report->internal_validation_capability_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "frozen_object_count");
    hala_quantum_json_writer_append_size(writer, report->frozen_object_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workflow_count");
    hala_quantum_json_writer_append_size(writer, report->workflow_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "stage_deliverable_count");
    hala_quantum_json_writer_append_size(writer, report->stage_deliverable_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "acceptance_case_count");
    hala_quantum_json_writer_append_size(writer, report->acceptance_case_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "public_example_count");
    hala_quantum_json_writer_append_size(writer, report->public_example_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workspace_asset_count");
    hala_quantum_json_writer_append_size(writer, report->workspace_asset_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "archive_record_count");
    hala_quantum_json_writer_append_size(writer, report->archive_record_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "promotion_track_count");
    hala_quantum_json_writer_append_size(writer, report->promotion_track_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "external_bridge_count");
    hala_quantum_json_writer_append_size(writer, report->external_bridge_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "missing_delivery_category_count");
    hala_quantum_json_writer_append_size(writer, report->missing_delivery_category_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "missing_required_public_capability_count");
    hala_quantum_json_writer_append_size(writer,
                                         report->missing_required_public_capability_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "missing_required_promotion_track_count");
    hala_quantum_json_writer_append_size(writer,
                                         report->missing_required_promotion_track_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "missing_required_module_relation_count");
    hala_quantum_json_writer_append_size(writer,
                                         report->missing_required_module_relation_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "missing_workspace_entry_public_example_count");
    hala_quantum_json_writer_append_size(writer,
                                         report->missing_workspace_entry_public_example_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "missing_workspace_entry_acceptance_case_count");
    hala_quantum_json_writer_append_size(writer,
                                         report->missing_workspace_entry_acceptance_case_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "failed_acceptance_gate_count");
    hala_quantum_json_writer_append_size(writer, report->failed_acceptance_gate_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer,
                                        indent_level + 1u,
                                        "pending_first_usable_promotion_count");
    hala_quantum_json_writer_append_size(writer, report->pending_first_usable_promotion_count);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static void hala_quantum_json_append_workspace_entry_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_workspace_entry_t* entry,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "entry_id");
    hala_quantum_json_writer_append_json_string(writer, entry->entry_id);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "packet_id");
    hala_quantum_json_writer_append_json_string(writer, entry->packet_id);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "public_example_ids");
    hala_quantum_json_writer_append_json_string(writer, entry->public_example_ids_csv);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "acceptance_case_ids");
    hala_quantum_json_writer_append_json_string(writer, entry->acceptance_case_ids_csv);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "integration_targets");
    hala_quantum_json_writer_append_json_string(writer, entry->integration_targets_csv);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_path");
    hala_quantum_json_writer_append_json_string(writer, entry->asset_path);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static void hala_quantum_json_append_public_example_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_public_example_t* example,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "example_id");
    hala_quantum_json_writer_append_json_string(writer, example ? example->example_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "scenario");
    hala_quantum_json_writer_append_json_string(writer, example ? example->scenario : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workflow_ids");
    hala_quantum_json_writer_append_json_string(
        writer,
        example ? example->workflow_ids_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "circuit_package_id");
    hala_quantum_json_writer_append_json_string(
        writer,
        example ? example->circuit_package_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "state_asset_id");
    hala_quantum_json_writer_append_json_string(
        writer,
        example ? example->state_asset_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "snapshot_asset_id");
    hala_quantum_json_writer_append_json_string(
        writer,
        example ? example->snapshot_asset_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "measurement_archive_id");
    hala_quantum_json_writer_append_json_string(
        writer,
        example ? example->measurement_archive_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "noise_template_id");
    hala_quantum_json_writer_append_json_string(
        writer,
        example ? example->noise_template_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "variational_record_id");
    hala_quantum_json_writer_append_json_string(
        writer,
        example ? example->variational_record_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_path");
    hala_quantum_json_writer_append_json_string(writer, example ? example->asset_path : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "public_sample");
    hala_quantum_json_writer_append_bool(writer, example && example->public_sample != 0);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static hala_status_t hala_quantum_json_append_public_example_array(
    hala_quantum_json_writer_t* writer,
    unsigned indent_level) {
    size_t count;
    size_t index;

    if (!writer) {
        return HALA_ERR_INVALID_ARG;
    }

    count = hala_quantum_public_example_count();
    hala_quantum_json_writer_append_char(writer, '[');
    if (count > 0u) {
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    for (index = 0u; index < count; ++index) {
        const hala_quantum_public_example_t* example = hala_quantum_public_example_at(index);
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_append_public_example_object(writer, example, indent_level + 1u);
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    if (count > 0u) {
        hala_quantum_json_writer_append_indent(writer, indent_level);
    }
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static void hala_quantum_json_append_workspace_artifact_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_workspace_artifact_t* artifact,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_id");
    hala_quantum_json_writer_append_json_string(writer, artifact ? artifact->asset_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_kind");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? hala_quantum_asset_kind_name(artifact->asset_kind) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "storage_kind");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? hala_quantum_storage_kind_name(artifact->storage_kind) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "object_family");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? hala_quantum_workspace_artifact_object_family(artifact) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "object_role");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? hala_quantum_workspace_artifact_object_role(artifact) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "display_name");
    hala_quantum_json_writer_append_json_string(writer, artifact ? artifact->display_name : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workspace_path");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? artifact->workspace_path : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "scenario");
    hala_quantum_json_writer_append_json_string(writer, artifact ? artifact->scenario : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workflow_ids");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? artifact->workflow_ids_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "integration_targets");
    hala_quantum_json_writer_append_json_string(
        writer,
        hala_quantum_workspace_artifact_integration_targets_csv(artifact));
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "source_id");
    hala_quantum_json_writer_append_json_string(writer, artifact ? artifact->source_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "source_kind");
    hala_quantum_json_writer_append_json_string(writer, artifact ? artifact->source_kind : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "compare_anchor");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? artifact->compare_anchor : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "archive_scope");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? artifact->archive_scope_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "diagnostic_tags");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? artifact->diagnostic_tags_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "trace_anchor");
    hala_quantum_json_writer_append_json_string(
        writer,
        artifact ? artifact->trace_anchor_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "public_sample");
    hala_quantum_json_writer_append_bool(writer, artifact && artifact->public_sample != 0);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static hala_status_t hala_quantum_json_append_workspace_artifact_array(
    hala_quantum_json_writer_t* writer,
    unsigned indent_level) {
    size_t count;
    size_t index;

    if (!writer) {
        return HALA_ERR_INVALID_ARG;
    }

    count = hala_quantum_workspace_artifact_count();
    if (count == 0u) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return HALA_OK;
    }

    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        hala_quantum_workspace_artifact_t artifact;
        hala_status_t status = hala_quantum_workspace_artifact_get(index, &artifact);
        if (status != HALA_OK) {
            return status;
        }
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_append_workspace_artifact_object(writer, &artifact, indent_level + 1u);
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static hala_status_t hala_quantum_json_append_workflow_artifact_array(
    hala_quantum_json_writer_t* writer,
    const char* workflow_id,
    unsigned indent_level) {
    size_t count = 0u;
    size_t index;

    if (!writer || !workflow_id || !hala_quantum_workflow_find(workflow_id)) {
        return HALA_ERR_INVALID_ARG;
    }

    for (index = 0u; index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts); ++index) {
        if (hala_quantum_workspace_artifact_has_workflow_id(
                &g_hala_quantum_workspace_artifacts[index],
                workflow_id)) {
            ++count;
        }
    }
    if (count == 0u) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return HALA_OK;
    }

    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        const hala_quantum_workspace_artifact_t* artifact =
            hala_quantum_workflow_artifact_at_internal(workflow_id, index);
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_append_workspace_artifact_object(writer, artifact, indent_level + 1u);
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static hala_status_t hala_quantum_json_append_integration_target_artifact_array(
    hala_quantum_json_writer_t* writer,
    const char* integration_target,
    unsigned indent_level) {
    size_t count = 0u;
    size_t index;

    if (!writer || !integration_target ||
        !hala_quantum_integration_target_supported(integration_target)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_quantum_integration_target_artifact_count(integration_target, &count) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }

    if (count == 0u) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return HALA_OK;
    }

    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        hala_quantum_workspace_artifact_t artifact;
        hala_status_t status =
            hala_quantum_integration_target_artifact_get(integration_target, index, &artifact);
        if (status != HALA_OK) {
            return status;
        }
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_append_workspace_artifact_object(writer, &artifact, indent_level + 1u);
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static void hala_quantum_json_append_phase_progression_step_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_phase_progression_step_t* step,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "stage");
    hala_quantum_json_writer_append_json_string(
        writer,
        step ? hala_quantum_stage_name(step->stage) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "focus");
    hala_quantum_json_writer_append_json_string(writer, step ? step->focus : NULL);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static hala_status_t hala_quantum_json_append_phase_progression_array(
    hala_quantum_json_writer_t* writer,
    unsigned indent_level) {
    size_t count;
    size_t index;

    if (!writer) {
        return HALA_ERR_INVALID_ARG;
    }

    count = hala_quantum_phase_progression_count();
    if (count == 0u) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return HALA_OK;
    }

    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        const hala_quantum_phase_progression_step_t* step =
            hala_quantum_phase_progression_at(index);
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_append_phase_progression_step_object(writer, step, indent_level + 1u);
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static void hala_quantum_json_append_workspace_asset_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_workspace_asset_t* asset,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "object_id");
    hala_quantum_json_writer_append_json_string(writer, asset ? asset->object_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_kind");
    hala_quantum_json_writer_append_json_string(
        writer,
        asset ? hala_quantum_asset_kind_name(asset->asset_kind) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "storage_mask");
    hala_quantum_json_writer_append_size(writer, asset ? asset->storage_mask : 0u);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "display_name");
    hala_quantum_json_writer_append_json_string(writer, asset ? asset->display_name : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_path");
    hala_quantum_json_writer_append_json_string(writer, asset ? asset->asset_path : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "commitment");
    hala_quantum_json_writer_append_json_string(
        writer,
        asset ? hala_quantum_commitment_name(asset->commitment) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workflow_ids");
    hala_quantum_json_writer_append_json_string(writer, asset ? asset->workflow_ids_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "integration_targets");
    hala_quantum_json_writer_append_json_string(
        writer,
        asset ? asset->integration_targets_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "diagnostic_tags");
    hala_quantum_json_writer_append_json_string(
        writer,
        asset ? asset->diagnostic_tags_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "compare_anchor");
    hala_quantum_json_writer_append_json_string(writer, asset ? asset->compare_anchor : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "archive_scope");
    hala_quantum_json_writer_append_json_string(writer, asset ? asset->archive_scope : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "trace_anchor");
    hala_quantum_json_writer_append_json_string(writer, asset ? asset->trace_anchor : NULL);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static hala_status_t hala_quantum_json_append_workspace_asset_array(
    hala_quantum_json_writer_t* writer,
    unsigned indent_level) {
    size_t count;
    size_t index;

    if (!writer) {
        return HALA_ERR_INVALID_ARG;
    }

    count = hala_quantum_workspace_asset_count();
    if (count == 0u) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return HALA_OK;
    }

    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        hala_quantum_workspace_asset_t asset;
        hala_status_t status = hala_quantum_workspace_asset_get(index, &asset);
        if (status != HALA_OK) {
            return status;
        }
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_append_workspace_asset_object(writer, &asset, indent_level + 1u);
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static void hala_quantum_json_append_archive_record_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_archive_record_t* record,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "object_id");
    hala_quantum_json_writer_append_json_string(writer, record ? record->object_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_kind");
    hala_quantum_json_writer_append_json_string(
        writer,
        record ? hala_quantum_asset_kind_name(record->asset_kind) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "storage_mask");
    hala_quantum_json_writer_append_size(writer, record ? record->storage_mask : 0u);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "display_name");
    hala_quantum_json_writer_append_json_string(writer, record ? record->display_name : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workflow_ids");
    hala_quantum_json_writer_append_json_string(writer, record ? record->workflow_ids_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_path");
    hala_quantum_json_writer_append_json_string(writer, record ? record->asset_path : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "version_tag");
    hala_quantum_json_writer_append_json_string(writer, record ? record->version_tag : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "commitment");
    hala_quantum_json_writer_append_json_string(
        writer,
        record ? hala_quantum_commitment_name(record->commitment) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "integration_targets");
    hala_quantum_json_writer_append_json_string(
        writer,
        record ? record->integration_targets_csv : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "archive_scope");
    hala_quantum_json_writer_append_json_string(writer, record ? record->archive_scope : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "trace_anchor");
    hala_quantum_json_writer_append_json_string(writer, record ? record->trace_anchor : NULL);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static hala_status_t hala_quantum_json_append_archive_record_array(
    hala_quantum_json_writer_t* writer,
    unsigned indent_level) {
    size_t count;
    size_t index;

    if (!writer) {
        return HALA_ERR_INVALID_ARG;
    }

    count = hala_quantum_archive_record_count();
    if (count == 0u) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return HALA_OK;
    }

    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        hala_quantum_archive_record_t record;
        hala_status_t status = hala_quantum_archive_record_get(index, &record);
        if (status != HALA_OK) {
            return status;
        }
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_append_archive_record_object(writer, &record, indent_level + 1u);
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static hala_status_t hala_quantum_json_append_workspace_bundle_artifact_array(
    hala_quantum_json_writer_t* writer,
    const char* example_id,
    unsigned indent_level,
    size_t* artifact_count) {
    size_t count = 0u;
    size_t index;
    hala_status_t status = hala_quantum_workspace_bundle_artifact_count(example_id, &count);
    if (status != HALA_OK) {
        return status;
    }
    if (artifact_count) {
        *artifact_count = count;
    }
    if (count == 0u) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return HALA_OK;
    }
    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        const hala_quantum_workspace_artifact_t* artifact =
            hala_quantum_workspace_bundle_artifact_at_internal(example_id, index);
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_append_workspace_artifact_object(writer, artifact, indent_level + 1u);
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static void hala_quantum_json_append_workspace_artifact_compare_report_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_workspace_artifact_compare_report_t* report,
    unsigned indent_level) {
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "left_asset_id");
    hala_quantum_json_writer_append_json_string(writer, report ? report->left_asset_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "right_asset_id");
    hala_quantum_json_writer_append_json_string(writer, report ? report->right_asset_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "left_asset_kind");
    hala_quantum_json_writer_append_json_string(
        writer,
        report ? hala_quantum_asset_kind_name(report->left_asset_kind) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "right_asset_kind");
    hala_quantum_json_writer_append_json_string(
        writer,
        report ? hala_quantum_asset_kind_name(report->right_asset_kind) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "left_storage_kind");
    hala_quantum_json_writer_append_json_string(
        writer,
        report ? hala_quantum_storage_kind_name(report->left_storage_kind) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "right_storage_kind");
    hala_quantum_json_writer_append_json_string(
        writer,
        report ? hala_quantum_storage_kind_name(report->right_storage_kind) : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "comparable");
    hala_quantum_json_writer_append_bool(writer, report && report->comparable != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_asset_kind");
    hala_quantum_json_writer_append_bool(writer, report && report->same_asset_kind != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_storage_kind");
    hala_quantum_json_writer_append_bool(writer, report && report->same_storage_kind != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_scenario");
    hala_quantum_json_writer_append_bool(writer, report && report->same_scenario != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_source_kind");
    hala_quantum_json_writer_append_bool(writer, report && report->same_source_kind != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_workflow_ids");
    hala_quantum_json_writer_append_bool(writer, report && report->same_workflow_ids != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_compare_anchor");
    hala_quantum_json_writer_append_bool(writer, report && report->same_compare_anchor != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_archive_scope");
    hala_quantum_json_writer_append_bool(writer, report && report->same_archive_scope != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_diagnostic_tags");
    hala_quantum_json_writer_append_bool(writer, report && report->same_diagnostic_tags != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_trace_anchor");
    hala_quantum_json_writer_append_bool(writer, report && report->same_trace_anchor != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "same_public_sample");
    hala_quantum_json_writer_append_bool(writer, report && report->same_public_sample != 0);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "shared_workflow_count");
    hala_quantum_json_writer_append_size(writer, report ? report->shared_workflow_count : 0u);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "difference_count");
    hala_quantum_json_writer_append_size(writer, report ? report->difference_count : 0u);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static int hala_quantum_workspace_bundle_contains_artifact_id(
    const char* example_id,
    const char* asset_id) {
    size_t index;
    if (!example_id || !asset_id) {
        return 0;
    }
    if (!hala_quantum_public_example_find(example_id)) {
        return 0;
    }
    for (index = 0u;
         index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++index) {
        const hala_quantum_workspace_artifact_t* artifact =
            &g_hala_quantum_workspace_artifacts[index];
        if (strcmp(artifact->source_kind, "public_example") != 0) {
            continue;
        }
        if (strcmp(artifact->source_id, example_id) != 0) {
            continue;
        }
        if (strcmp(artifact->asset_id, asset_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_quantum_workflow_contains_artifact_id(
    const char* workflow_id,
    const char* asset_id) {
    size_t index;
    if (!workflow_id || !asset_id) {
        return 0;
    }
    if (!hala_quantum_workflow_find(workflow_id)) {
        return 0;
    }
    for (index = 0u;
         index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++index) {
        const hala_quantum_workspace_artifact_t* artifact =
            &g_hala_quantum_workspace_artifacts[index];
        if (!hala_quantum_workspace_artifact_has_workflow_id(artifact, workflow_id)) {
            continue;
        }
        if (strcmp(artifact->asset_id, asset_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_quantum_integration_target_contains_artifact_id(
    const char* integration_target,
    const char* asset_id) {
    size_t index;
    if (!integration_target || !asset_id) {
        return 0;
    }
    if (!hala_quantum_integration_target_supported(integration_target)) {
        return 0;
    }
    for (index = 0u;
         index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++index) {
        const hala_quantum_workspace_artifact_t* artifact =
            &g_hala_quantum_workspace_artifacts[index];
        if (!hala_quantum_csv_contains_token(
                hala_quantum_workspace_artifact_integration_targets_csv(artifact),
                integration_target)) {
            continue;
        }
        if (strcmp(artifact->asset_id, asset_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static hala_status_t hala_quantum_json_append_workspace_bundle_artifact_compare_report_array(
    hala_quantum_json_writer_t* writer,
    const char* example_id,
    unsigned indent_level) {
    size_t left_index;
    size_t right_index;
    size_t emitted = 0u;

    if (!writer || !example_id || !hala_quantum_public_example_find(example_id)) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_quantum_json_writer_append_text(writer, "[");
    for (left_index = 0u;
         left_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++left_index) {
        const hala_quantum_workspace_artifact_t* left =
            &g_hala_quantum_workspace_artifacts[left_index];
        for (right_index = left_index + 1u;
             right_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
             ++right_index) {
            const hala_quantum_workspace_artifact_t* right =
                &g_hala_quantum_workspace_artifacts[right_index];
            hala_quantum_workspace_artifact_compare_report_t report;
            hala_status_t status;

            if (left->asset_kind != right->asset_kind) {
                continue;
            }
            if (!hala_quantum_workspace_bundle_contains_artifact_id(example_id, left->asset_id) &&
                !hala_quantum_workspace_bundle_contains_artifact_id(example_id, right->asset_id)) {
                continue;
            }

            status = hala_quantum_workspace_artifact_compare(
                left->asset_id,
                right->asset_id,
                &report);
            if (status != HALA_OK) {
                return status;
            }

            if (emitted == 0u) {
                hala_quantum_json_writer_append_char(writer, '\n');
            } else {
                hala_quantum_json_writer_append_text(writer, ",\n");
            }
            hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
            hala_quantum_json_append_workspace_artifact_compare_report_object(
                writer,
                &report,
                indent_level + 1u);
            ++emitted;
        }
    }
    if (emitted != 0u) {
        hala_quantum_json_writer_append_char(writer, '\n');
        hala_quantum_json_writer_append_indent(writer, indent_level);
    }
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static hala_status_t hala_quantum_json_append_workflow_artifact_compare_report_array(
    hala_quantum_json_writer_t* writer,
    const char* workflow_id,
    unsigned indent_level) {
    size_t left_index;
    size_t right_index;
    size_t emitted = 0u;

    if (!writer || !workflow_id || !hala_quantum_workflow_find(workflow_id)) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_quantum_json_writer_append_text(writer, "[");
    for (left_index = 0u;
         left_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++left_index) {
        const hala_quantum_workspace_artifact_t* left =
            &g_hala_quantum_workspace_artifacts[left_index];
        for (right_index = left_index + 1u;
             right_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
             ++right_index) {
            const hala_quantum_workspace_artifact_t* right =
                &g_hala_quantum_workspace_artifacts[right_index];
            hala_quantum_workspace_artifact_compare_report_t report;
            hala_status_t status;

            if (left->asset_kind != right->asset_kind) {
                continue;
            }
            if (!hala_quantum_workflow_contains_artifact_id(workflow_id, left->asset_id) ||
                !hala_quantum_workflow_contains_artifact_id(workflow_id, right->asset_id)) {
                continue;
            }

            status = hala_quantum_workspace_artifact_compare(
                left->asset_id,
                right->asset_id,
                &report);
            if (status != HALA_OK) {
                return status;
            }

            if (emitted == 0u) {
                hala_quantum_json_writer_append_char(writer, '\n');
            } else {
                hala_quantum_json_writer_append_text(writer, ",\n");
            }
            hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
            hala_quantum_json_append_workspace_artifact_compare_report_object(
                writer,
                &report,
                indent_level + 1u);
            ++emitted;
        }
    }
    if (emitted != 0u) {
        hala_quantum_json_writer_append_char(writer, '\n');
        hala_quantum_json_writer_append_indent(writer, indent_level);
    }
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static hala_status_t hala_quantum_json_append_integration_target_artifact_compare_report_array(
    hala_quantum_json_writer_t* writer,
    const char* integration_target,
    unsigned indent_level) {
    size_t left_index;
    size_t right_index;
    size_t emitted = 0u;

    if (!writer || !integration_target ||
        !hala_quantum_integration_target_supported(integration_target)) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_quantum_json_writer_append_text(writer, "[");
    for (left_index = 0u;
         left_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++left_index) {
        const hala_quantum_workspace_artifact_t* left =
            &g_hala_quantum_workspace_artifacts[left_index];
        for (right_index = left_index + 1u;
             right_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
             ++right_index) {
            const hala_quantum_workspace_artifact_t* right =
                &g_hala_quantum_workspace_artifacts[right_index];
            hala_quantum_workspace_artifact_compare_report_t report;
            hala_status_t status;

            if (left->asset_kind != right->asset_kind) {
                continue;
            }
            if (!hala_quantum_integration_target_contains_artifact_id(
                    integration_target,
                    left->asset_id) ||
                !hala_quantum_integration_target_contains_artifact_id(
                    integration_target,
                    right->asset_id)) {
                continue;
            }

            status = hala_quantum_workspace_artifact_compare(
                left->asset_id,
                right->asset_id,
                &report);
            if (status != HALA_OK) {
                return status;
            }

            if (emitted == 0u) {
                hala_quantum_json_writer_append_char(writer, '\n');
            } else {
                hala_quantum_json_writer_append_text(writer, ",\n");
            }
            hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
            hala_quantum_json_append_workspace_artifact_compare_report_object(
                writer,
                &report,
                indent_level + 1u);
            ++emitted;
        }
    }
    if (emitted != 0u) {
        hala_quantum_json_writer_append_char(writer, '\n');
        hala_quantum_json_writer_append_indent(writer, indent_level);
    }
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static hala_status_t hala_quantum_json_append_workspace_artifact_compare_report_array(
    hala_quantum_json_writer_t* writer,
    unsigned indent_level) {
    size_t left_index;
    size_t right_index;
    size_t emitted = 0u;

    if (!writer) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_quantum_json_writer_append_text(writer, "[");
    for (left_index = 0u;
         left_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
         ++left_index) {
        const hala_quantum_workspace_artifact_t* left =
            &g_hala_quantum_workspace_artifacts[left_index];
        for (right_index = left_index + 1u;
             right_index < HALA_QUANTUM_ARRAY_COUNT(g_hala_quantum_workspace_artifacts);
             ++right_index) {
            const hala_quantum_workspace_artifact_t* right =
                &g_hala_quantum_workspace_artifacts[right_index];
            hala_quantum_workspace_artifact_compare_report_t report;
            hala_status_t status;

            if (left->asset_kind != right->asset_kind) {
                continue;
            }

            status = hala_quantum_workspace_artifact_compare(
                left->asset_id,
                right->asset_id,
                &report);
            if (status != HALA_OK) {
                return status;
            }

            if (emitted == 0u) {
                hala_quantum_json_writer_append_char(writer, '\n');
            } else {
                hala_quantum_json_writer_append_text(writer, ",\n");
            }
            hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
            hala_quantum_json_append_workspace_artifact_compare_report_object(
                writer,
                &report,
                indent_level + 1u);
            ++emitted;
        }
    }
    if (emitted != 0u) {
        hala_quantum_json_writer_append_char(writer, '\n');
        hala_quantum_json_writer_append_indent(writer, indent_level);
    }
    hala_quantum_json_writer_append_char(writer, ']');
    return HALA_OK;
}

static void hala_quantum_json_append_workspace_bundle_payload_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_workspace_entry_t* workspace_entry,
    const hala_quantum_public_example_t* example,
    unsigned indent_level,
    size_t artifact_count) {
    size_t index;
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "workspace_entry_id");
    hala_quantum_json_writer_append_json_string(
        writer,
        workspace_entry ? workspace_entry->entry_id : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "bundle");
    hala_quantum_json_append_public_example_object(writer, example, indent_level + 1u);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "artifact_count");
    hala_quantum_json_writer_append_size(writer, artifact_count);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "artifact_ids");
    if (artifact_count == 0u) {
        hala_quantum_json_writer_append_text(writer, "[]");
    } else {
        hala_quantum_json_writer_append_text(writer, "[\n");
        for (index = 0u; index < artifact_count; ++index) {
            const hala_quantum_workspace_artifact_t* artifact =
                hala_quantum_workspace_bundle_artifact_at_internal(
                    example ? example->example_id : NULL,
                    index);
            hala_quantum_json_writer_append_indent(writer, indent_level + 2u);
            hala_quantum_json_writer_append_json_string(
                writer,
                artifact ? artifact->asset_id : NULL);
            if (index + 1u < artifact_count) {
                hala_quantum_json_writer_append_char(writer, ',');
            }
            hala_quantum_json_writer_append_char(writer, '\n');
        }
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_writer_append_char(writer, ']');
    }
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static void hala_quantum_json_append_metric_observation_array(
    hala_quantum_json_writer_t* writer,
    unsigned indent_level) {
    size_t count = hala_quantum_acceptance_baseline_observation_count();
    size_t index;
    if (count == 0u) {
        hala_quantum_json_writer_append_text(writer, "[]");
        return;
    }
    hala_quantum_json_writer_append_text(writer, "[\n");
    for (index = 0u; index < count; ++index) {
        const hala_quantum_metric_observation_t* item =
            hala_quantum_acceptance_baseline_observation_at(index);
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_writer_append_text(writer, "{\n");
        hala_quantum_json_writer_append_key(writer, indent_level + 2u, "metric_id");
        hala_quantum_json_writer_append_json_string(writer, item ? item->metric_id : NULL);
        hala_quantum_json_writer_append_text(writer, ",\n");
        hala_quantum_json_writer_append_key(writer, indent_level + 2u, "value");
        hala_quantum_json_writer_append_double(writer, item ? item->value : 0.0);
        hala_quantum_json_writer_append_text(writer, ",\n");
        hala_quantum_json_writer_append_key(writer, indent_level + 2u, "evidence_asset");
        hala_quantum_json_writer_append_json_string(writer, item ? item->evidence_asset : NULL);
        hala_quantum_json_writer_append_char(writer, '\n');
        hala_quantum_json_writer_append_indent(writer, indent_level + 1u);
        hala_quantum_json_writer_append_char(writer, '}');
        if (index + 1u < count) {
            hala_quantum_json_writer_append_char(writer, ',');
        }
        hala_quantum_json_writer_append_char(writer, '\n');
    }
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, ']');
}

typedef hala_status_t (*hala_quantum_json_format_callback_t)(void* context,
                                                             char* buffer,
                                                             size_t buffer_size,
                                                             size_t* required_size);

static void hala_quantum_json_append_asset_manifest_entry_object(
    hala_quantum_json_writer_t* writer,
    const hala_quantum_asset_manifest_entry_t* entry,
    size_t indent_level) {
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_text(writer, "{\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_name");
    hala_quantum_json_writer_append_json_string(writer, entry ? entry->asset_name : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "version");
    hala_quantum_json_writer_append_json_string(writer, entry ? entry->version : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "sha256");
    hala_quantum_json_writer_append_json_string(writer, entry ? entry->digest : NULL);
    hala_quantum_json_writer_append_text(writer, ",\n");
    hala_quantum_json_writer_append_key(writer, indent_level + 1u, "asset_path");
    hala_quantum_json_writer_append_json_string(writer, entry ? entry->asset_path : NULL);
    hala_quantum_json_writer_append_char(writer, '\n');
    hala_quantum_json_writer_append_indent(writer, indent_level);
    hala_quantum_json_writer_append_char(writer, '}');
}

static hala_status_t hala_quantum_asset_manifest_format_json_internal(char* buffer,
                                                                      size_t buffer_size,
                                                                      size_t* required_size) {
    hala_quantum_json_writer_t writer;
    size_t index;
    hala_status_t status;

    status = hala_quantum_asset_manifest_prepare();
    if (status != HALA_OK) {
        return status;
    }

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    hala_quantum_json_writer_append_text(&writer, "[\n");
    for (index = 0u; index < hala_quantum_asset_count(); ++index) {
        const hala_quantum_asset_manifest_entry_t* entry =
            hala_quantum_asset_manifest_entry_get(index);
        hala_quantum_json_append_asset_manifest_entry_object(&writer, entry, 1u);
        if (index + 1u < hala_quantum_asset_count()) {
            hala_quantum_json_writer_append_char(&writer, ',');
        }
        hala_quantum_json_writer_append_char(&writer, '\n');
    }
    hala_quantum_json_writer_append_char(&writer, ']');
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_public_example_catalog_format_json_internal(
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_public_example_array(&writer, 0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_workspace_entry_format_json_internal(char* buffer,
                                                                       size_t buffer_size,
                                                                       size_t* required_size) {
    hala_quantum_json_writer_t writer;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    hala_quantum_json_append_workspace_entry_object(&writer, hala_quantum_workspace_entry_get(), 0u);
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_workflow_artifacts_format_json_internal(const char* workflow_id,
                                                                          char* buffer,
                                                                          size_t buffer_size,
                                                                          size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_workflow_artifact_array(&writer, workflow_id, 0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_integration_target_artifacts_format_json_internal(
    const char* integration_target,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_integration_target_artifact_array(
        &writer,
        integration_target,
        0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_workspace_bundle_artifacts_format_json_internal(
    const char* example_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_workspace_bundle_artifact_array(
        &writer,
        example_id,
        0u,
        NULL);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_workflow_artifact_compare_reports_format_json_internal(
    const char* workflow_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_workflow_artifact_compare_report_array(
        &writer,
        workflow_id,
        0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_integration_target_artifact_compare_reports_format_json_internal(
    const char* integration_target,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_integration_target_artifact_compare_report_array(
        &writer,
        integration_target,
        0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_workspace_bundle_artifact_compare_reports_format_json_internal(
    const char* example_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_workspace_bundle_artifact_compare_report_array(
        &writer,
        example_id,
        0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_phase_progression_format_json_internal(char* buffer,
                                                                         size_t buffer_size,
                                                                         size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_phase_progression_array(&writer, 0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_workspace_assets_format_json_internal(char* buffer,
                                                                        size_t buffer_size,
                                                                        size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_workspace_asset_array(&writer, 0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_workspace_artifacts_format_json_internal(char* buffer,
                                                                           size_t buffer_size,
                                                                           size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_workspace_artifact_array(&writer, 0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_archive_records_format_json_internal(char* buffer,
                                                                       size_t buffer_size,
                                                                       size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_archive_record_array(&writer, 0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_acceptance_baseline_format_json_internal(char* buffer,
                                                                           size_t buffer_size,
                                                                           size_t* required_size) {
    hala_quantum_json_writer_t writer;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    hala_quantum_json_append_metric_observation_array(&writer, 0u);
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_workspace_artifact_compare_reports_format_json_internal(
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    hala_status_t status;

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    status = hala_quantum_json_append_workspace_artifact_compare_report_array(&writer, 0u);
    if (status != HALA_OK) {
        return status;
    }
    return hala_quantum_json_writer_finish(&writer, required_size);
}

static hala_status_t hala_quantum_asset_manifest_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_asset_manifest_format_json_internal(buffer, buffer_size, required_size);
}

static hala_status_t hala_quantum_public_example_catalog_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_public_example_catalog_format_json_internal(
        buffer,
        buffer_size,
        required_size);
}

static hala_status_t hala_quantum_workspace_entry_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_workspace_entry_format_json_internal(buffer, buffer_size, required_size);
}

static hala_status_t hala_quantum_phase_progression_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_phase_progression_format_json_internal(buffer, buffer_size, required_size);
}

static hala_status_t hala_quantum_workspace_assets_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_workspace_assets_format_json_internal(buffer, buffer_size, required_size);
}

static hala_status_t hala_quantum_workspace_artifacts_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_workspace_artifacts_format_json_internal(buffer, buffer_size, required_size);
}

static hala_status_t hala_quantum_archive_records_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_archive_records_format_json_internal(buffer, buffer_size, required_size);
}

static hala_status_t hala_quantum_acceptance_baseline_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_acceptance_baseline_format_json_internal(buffer, buffer_size, required_size);
}

static hala_status_t hala_quantum_workspace_artifact_compare_reports_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_workspace_artifact_compare_reports_format_json_internal(
        buffer,
        buffer_size,
        required_size);
}

static hala_status_t hala_quantum_foundation_packet_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    (void)context;
    return hala_quantum_foundation_packet_format_json(buffer, buffer_size, required_size);
}

static hala_status_t hala_quantum_acceptance_report_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    return hala_quantum_acceptance_report_format_json(
        (const hala_quantum_acceptance_report_t*)context,
        buffer,
        buffer_size,
        required_size);
}

static hala_status_t hala_quantum_delivery_coverage_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    return hala_quantum_delivery_coverage_format_json(
        (const hala_quantum_delivery_coverage_t*)context,
        buffer,
        buffer_size,
        required_size);
}

static hala_status_t hala_quantum_freeze_readiness_report_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    return hala_quantum_freeze_readiness_report_format_json(
        (const hala_quantum_freeze_readiness_report_t*)context,
        buffer,
        buffer_size,
        required_size);
}

static hala_status_t hala_quantum_first_usable_readiness_report_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    return hala_quantum_first_usable_readiness_report_format_json(
        (const hala_quantum_first_usable_readiness_report_t*)context,
        buffer,
        buffer_size,
        required_size);
}

static hala_status_t hala_quantum_cross_module_readiness_report_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    return hala_quantum_cross_module_readiness_report_format_json(
        (const hala_quantum_cross_module_readiness_report_t*)context,
        buffer,
        buffer_size,
        required_size);
}

static hala_status_t hala_quantum_workspace_bundle_format_json_callback(
    void* context,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    return hala_quantum_workspace_bundle_format_json((const char*)context,
                                                     buffer,
                                                     buffer_size,
                                                     required_size);
}

static hala_status_t hala_quantum_format_and_write_json_file(
    const char* path,
    hala_quantum_json_format_callback_t formatter,
    void* context) {
    char* buffer = NULL;
    size_t required_size = 0u;
    hala_status_t status;

    if (!path || !formatter) {
        return HALA_ERR_INVALID_ARG;
    }

    status = formatter(context, NULL, 0u, &required_size);
    if (status != HALA_OK) {
        return status;
    }
    buffer = (char*)hala_alloc(required_size);
    if (!buffer) {
        return HALA_ERR_ALLOC;
    }
    status = formatter(context, buffer, required_size, &required_size);
    if (status == HALA_OK) {
        status = hala_quantum_write_text_file(path,
                                              buffer,
                                              required_size > 0u ? required_size - 1u : 0u);
    }
    hala_free(buffer);
    return status;
}

static hala_status_t hala_quantum_copy_archive_assets_to_root(const char* root_path) {
    char output_asset_root[HALA_QUANTUM_FILE_PATH_MAX];
    hala_status_t status;
    size_t index;

    if (!root_path) {
        return HALA_ERR_NULL_PTR;
    }
    status = hala_quantum_asset_manifest_prepare();
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_join_path(output_asset_root, sizeof(output_asset_root), root_path, "assets");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_ensure_directory_recursive(output_asset_root);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < hala_quantum_asset_count(); ++index) {
        const hala_quantum_asset_manifest_entry_t* entry = hala_quantum_asset_manifest_entry_get(index);
        char target_path[HALA_QUANTUM_FILE_PATH_MAX];
        char* asset_text = NULL;
        size_t asset_size = 0u;

        if (!entry) {
            return HALA_ERR_IO;
        }
        status = hala_quantum_join_path(target_path,
                                        sizeof(target_path),
                                        output_asset_root,
                                        g_hala_quantum_archive_assets[index].file_name);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_quantum_read_text_file(entry->asset_path, &asset_text, &asset_size);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_quantum_write_text_file(target_path, asset_text, asset_size);
        hala_free(asset_text);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

hala_status_t hala_quantum_acceptance_report_format_json(
    const hala_quantum_acceptance_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    hala_quantum_json_append_acceptance_report_object(&writer, report, 0u);
    return hala_quantum_json_writer_finish(&writer, required_size);
}

hala_status_t hala_quantum_asset_manifest_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_asset_manifest_format_json_internal(buffer, buffer_size, required_size);
}

hala_status_t hala_quantum_public_example_catalog_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_public_example_catalog_format_json_internal(
        buffer,
        buffer_size,
        required_size);
}

hala_status_t hala_quantum_workspace_entry_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_workspace_entry_format_json_internal(buffer, buffer_size, required_size);
}

hala_status_t hala_quantum_workspace_artifacts_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_workspace_artifacts_format_json_internal(buffer,
                                                                 buffer_size,
                                                                 required_size);
}

hala_status_t hala_quantum_workflow_artifacts_format_json(
    const char* workflow_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_workflow_artifacts_format_json_internal(
        workflow_id,
        buffer,
        buffer_size,
        required_size);
}

hala_status_t hala_quantum_integration_target_artifacts_format_json(
    const char* integration_target,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_integration_target_artifacts_format_json_internal(
        integration_target,
        buffer,
        buffer_size,
        required_size);
}

hala_status_t hala_quantum_workspace_bundle_artifacts_format_json(
    const char* example_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_workspace_bundle_artifacts_format_json_internal(
        example_id,
        buffer,
        buffer_size,
        required_size);
}

hala_status_t hala_quantum_archive_records_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_archive_records_format_json_internal(buffer, buffer_size, required_size);
}

hala_status_t hala_quantum_workspace_artifact_compare_reports_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_workspace_artifact_compare_reports_format_json_internal(buffer,
                                                                                buffer_size,
                                                                                required_size);
}

hala_status_t hala_quantum_workflow_artifact_compare_reports_format_json(
    const char* workflow_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_workflow_artifact_compare_reports_format_json_internal(
        workflow_id,
        buffer,
        buffer_size,
        required_size);
}

hala_status_t hala_quantum_integration_target_artifact_compare_reports_format_json(
    const char* integration_target,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_integration_target_artifact_compare_reports_format_json_internal(
        integration_target,
        buffer,
        buffer_size,
        required_size);
}

hala_status_t hala_quantum_workspace_bundle_artifact_compare_reports_format_json(
    const char* example_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_quantum_workspace_bundle_artifact_compare_reports_format_json_internal(
        example_id,
        buffer,
        buffer_size,
        required_size);
}

hala_status_t hala_quantum_delivery_coverage_format_json(
    const hala_quantum_delivery_coverage_t* coverage,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    if (!coverage) {
        return HALA_ERR_NULL_PTR;
    }
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    hala_quantum_json_append_delivery_coverage_object(&writer, coverage, 0u);
    return hala_quantum_json_writer_finish(&writer, required_size);
}

hala_status_t hala_quantum_freeze_readiness_report_format_json(
    const hala_quantum_freeze_readiness_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    if (!report) {
        return HALA_ERR_NULL_PTR;
    }
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    hala_quantum_json_append_freeze_readiness_report_object(&writer, report, 0u);
    return hala_quantum_json_writer_finish(&writer, required_size);
}

hala_status_t hala_quantum_foundation_packet_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    const hala_quantum_foundation_packet_t* packet = hala_quantum_foundation_packet_get();
    const hala_quantum_workspace_entry_t* workspace_entry = hala_quantum_workspace_entry_get();
    const hala_quantum_metric_observation_t* baseline =
        hala_quantum_acceptance_baseline_observation_at(0u);
    hala_quantum_acceptance_report_t acceptance_report;
    hala_quantum_delivery_coverage_t coverage;
    hala_quantum_freeze_readiness_report_t readiness_report;
    hala_quantum_first_usable_readiness_report_t first_usable_report;
    hala_quantum_cross_module_readiness_report_t cross_module_report;
    hala_status_t status;
    char schema_version[32];

    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!packet || !workspace_entry || !baseline) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    status = hala_quantum_acceptance_report_evaluate(
        baseline,
        hala_quantum_acceptance_baseline_observation_count(),
        &acceptance_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_delivery_coverage_get(&coverage);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_freeze_readiness_report_get(&readiness_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_first_usable_readiness_report_get(&first_usable_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_cross_module_readiness_report_get(&cross_module_report);
    if (status != HALA_OK) {
        return status;
    }
    snprintf(schema_version,
             sizeof(schema_version),
             "%u.%u.%u",
             (unsigned)packet->schema_major,
             (unsigned)packet->schema_minor,
             (unsigned)packet->schema_patch);

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    hala_quantum_json_writer_append_text(&writer, "{\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "packet");
    hala_quantum_json_writer_append_json_string(&writer, packet->packet_id);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "stage");
    hala_quantum_json_writer_append_json_string(&writer, hala_quantum_stage_name(packet->stage));
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "version_semantics");
    hala_quantum_json_writer_append_json_string(&writer, packet->version_tag);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "schema_version");
    hala_quantum_json_writer_append_json_string(&writer, schema_version);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "public_capability_count");
    hala_quantum_json_writer_append_size(&writer, packet->public_capability_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "internal_validation_capability_count");
    hala_quantum_json_writer_append_size(&writer, packet->internal_validation_capability_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "runtime_alignment_count");
    hala_quantum_json_writer_append_size(&writer, packet->runtime_alignment_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "integration_target_count");
    hala_quantum_json_writer_append_size(&writer, packet->integration_target_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "reference_profile_count");
    hala_quantum_json_writer_append_size(&writer, packet->reference_profile_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "hardware_lane_count");
    hala_quantum_json_writer_append_size(&writer, packet->hardware_lane_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "formal_object_count");
    hala_quantum_json_writer_append_size(&writer, packet->formal_object_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workflow_count");
    hala_quantum_json_writer_append_size(&writer, packet->workflow_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "acceptance_gate_count");
    hala_quantum_json_writer_append_size(&writer, packet->acceptance_gate_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "template_asset_count");
    hala_quantum_json_writer_append_size(&writer, packet->template_asset_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "stage_deliverable_count");
    hala_quantum_json_writer_append_size(&writer, packet->stage_deliverable_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "external_bridge_count");
    hala_quantum_json_writer_append_size(&writer, packet->external_bridge_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "promotion_track_count");
    hala_quantum_json_writer_append_size(&writer, packet->promotion_track_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "module_relation_count");
    hala_quantum_json_writer_append_size(&writer, packet->module_relation_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "public_example_count");
    hala_quantum_json_writer_append_size(&writer, packet->public_example_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "acceptance_case_count");
    hala_quantum_json_writer_append_size(&writer, packet->acceptance_case_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "acceptance_baseline_observation_count");
    hala_quantum_json_writer_append_size(&writer, packet->acceptance_baseline_observation_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workspace_entry_count");
    hala_quantum_json_writer_append_size(&writer, packet->workspace_entry_count);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "public_capabilities");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_public_capability_count(),
                                          hala_quantum_public_capability_at,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "internal_validation_only_capabilities");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_internal_validation_capability_count(),
                                          hala_quantum_internal_validation_capability_at,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "runtime_alignment");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_runtime_alignment_count(),
                                          hala_quantum_runtime_alignment_at,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "integration_targets");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_integration_target_count(),
                                          hala_quantum_integration_target_at,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "reference_profiles");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_reference_profile_count(),
                                          hala_quantum_reference_profile_at,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "hardware_evaluation_lanes");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_hardware_lane_count(),
                                          hala_quantum_hardware_lane_at,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "frozen_objects");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_formal_object_count(),
                                          hala_quantum_formal_object_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workflows_served");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_workflow_count(),
                                          hala_quantum_workflow_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "acceptance_gate_ids");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_acceptance_gate_contract_count(),
                                          hala_quantum_acceptance_gate_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "template_assets");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_template_asset_count(),
                                          hala_quantum_template_asset_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "stage_deliverables");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_stage_deliverable_count(),
                                          hala_quantum_stage_deliverable_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "external_bridges");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_external_bridge_count(),
                                          hala_quantum_external_bridge_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "promotion_tracks");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_promotion_track_count(),
                                          hala_quantum_promotion_track_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "module_relations");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_module_relation_count(),
                                          hala_quantum_module_relation_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "public_examples");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_public_example_count(),
                                          hala_quantum_public_example_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "acceptance_cases");
    hala_quantum_json_append_string_array(&writer,
                                          hala_quantum_acceptance_case_count(),
                                          hala_quantum_acceptance_case_id_at_json,
                                          1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "acceptance_baseline_observations");
    hala_quantum_json_append_metric_observation_array(&writer, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "acceptance_report");
    hala_quantum_json_append_acceptance_report_object(&writer, &acceptance_report, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "delivery_coverage");
    hala_quantum_json_append_delivery_coverage_object(&writer, &coverage, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "freeze_readiness_report");
    hala_quantum_json_append_freeze_readiness_report_object(&writer, &readiness_report, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "phase_progression");
    status = hala_quantum_json_append_phase_progression_array(&writer, 1u);
    if (status != HALA_OK) {
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "first_usable_readiness_report");
    status = hala_quantum_json_append_first_usable_readiness_report_object(
        &writer,
        &first_usable_report,
        1u);
    if (status != HALA_OK) {
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "cross_module_readiness_report");
    status = hala_quantum_json_append_cross_module_readiness_report_object(
        &writer,
        &cross_module_report,
        1u);
    if (status != HALA_OK) {
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workspace_assets");
    status = hala_quantum_json_append_workspace_asset_array(&writer, 1u);
    if (status != HALA_OK) {
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "archive_records");
    status = hala_quantum_json_append_archive_record_array(&writer, 1u);
    if (status != HALA_OK) {
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workspace_entry");
    hala_quantum_json_append_workspace_entry_object(&writer, workspace_entry, 1u);
    hala_quantum_json_writer_append_char(&writer, '\n');
    hala_quantum_json_writer_append_char(&writer, '}');
    return hala_quantum_json_writer_finish(&writer, required_size);
}

hala_status_t hala_quantum_workspace_bundle_format_json(
    const char* example_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size) {
    hala_quantum_json_writer_t writer;
    const hala_quantum_workspace_entry_t* workspace_entry = hala_quantum_workspace_entry_get();
    const hala_quantum_public_example_t* example = hala_quantum_public_example_find(example_id);
    const hala_quantum_metric_observation_t* baseline =
        hala_quantum_acceptance_baseline_observation_at(0u);
    hala_quantum_acceptance_report_t acceptance_report;
    hala_quantum_delivery_coverage_t coverage;
    hala_quantum_freeze_readiness_report_t readiness_report;
    hala_quantum_first_usable_readiness_report_t first_usable_report;
    hala_quantum_cross_module_readiness_report_t cross_module_report;
    hala_status_t status = HALA_OK;
    char* foundation_json = NULL;
    size_t foundation_required = 0u;
    size_t artifact_count = 0u;

    if (!example_id || !example) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!buffer && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!workspace_entry || !baseline) {
        return (hala_status_t)HALA_ERR_STATE;
    }

    status = hala_quantum_acceptance_report_evaluate(
        baseline,
        hala_quantum_acceptance_baseline_observation_count(),
        &acceptance_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_delivery_coverage_get(&coverage);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_freeze_readiness_report_get(&readiness_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_first_usable_readiness_report_get(&first_usable_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_cross_module_readiness_report_get(&cross_module_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_foundation_packet_format_json(NULL, 0u, &foundation_required);
    if (status != HALA_OK) {
        return status;
    }
    foundation_json = (char*)hala_calloc(foundation_required, sizeof(char));
    if (!foundation_json) {
        return HALA_ERR_ALLOC;
    }
    status = hala_quantum_foundation_packet_format_json(
        foundation_json,
        foundation_required,
        &foundation_required);
    if (status != HALA_OK) {
        hala_free(foundation_json);
        return status;
    }

    hala_quantum_json_writer_init(&writer, buffer, buffer_size);
    hala_quantum_json_writer_append_text(&writer, "{\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workspace_entry");
    hala_quantum_json_append_workspace_entry_object(&writer, workspace_entry, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "foundation_packet");
    hala_quantum_json_writer_append_raw(&writer, foundation_json, foundation_required - 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "public_example_reference");
    hala_quantum_json_append_public_example_object(&writer, example, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workspace_assets");
    status = hala_quantum_json_append_workspace_asset_array(&writer, 1u);
    if (status != HALA_OK) {
        hala_free(foundation_json);
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "archive_records");
    status = hala_quantum_json_append_archive_record_array(&writer, 1u);
    if (status != HALA_OK) {
        hala_free(foundation_json);
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "acceptance_baseline_observations");
    hala_quantum_json_append_metric_observation_array(&writer, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workspace_bundle_artifacts");
    status = hala_quantum_json_append_workspace_bundle_artifact_array(
        &writer,
        example_id,
        1u,
        &artifact_count);
    if (status != HALA_OK) {
        hala_free(foundation_json);
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workspace_artifact_compare_reports");
    status = hala_quantum_json_append_workspace_bundle_artifact_compare_report_array(
        &writer,
        example_id,
        1u);
    if (status != HALA_OK) {
        hala_free(foundation_json);
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "acceptance_report");
    hala_quantum_json_append_acceptance_report_object(&writer, &acceptance_report, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "delivery_coverage");
    hala_quantum_json_append_delivery_coverage_object(&writer, &coverage, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "freeze_readiness_report");
    hala_quantum_json_append_freeze_readiness_report_object(&writer, &readiness_report, 1u);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "phase_progression");
    status = hala_quantum_json_append_phase_progression_array(&writer, 1u);
    if (status != HALA_OK) {
        hala_free(foundation_json);
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "first_usable_readiness_report");
    status = hala_quantum_json_append_first_usable_readiness_report_object(
        &writer,
        &first_usable_report,
        1u);
    if (status != HALA_OK) {
        hala_free(foundation_json);
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "cross_module_readiness_report");
    status = hala_quantum_json_append_cross_module_readiness_report_object(
        &writer,
        &cross_module_report,
        1u);
    if (status != HALA_OK) {
        hala_free(foundation_json);
        return status;
    }
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 1u, "workspace_bundle");
    hala_quantum_json_writer_append_text(&writer, "{\n");
    hala_quantum_json_writer_append_key(&writer, 2u, "artifact_family");
    hala_quantum_json_writer_append_json_string(&writer, "quantum");
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 2u, "artifact_kind");
    hala_quantum_json_writer_append_json_string(&writer, "workspace_bundle");
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 2u, "version_tag");
    hala_quantum_json_writer_append_json_string(&writer, HALA_QUANTUM_FOUNDATION_VERSION_TAG);
    hala_quantum_json_writer_append_text(&writer, ",\n");
    hala_quantum_json_writer_append_key(&writer, 2u, "payload");
    hala_quantum_json_append_workspace_bundle_payload_object(
        &writer,
        workspace_entry,
        example,
        2u,
        artifact_count);
    hala_quantum_json_writer_append_char(&writer, '\n');
    hala_quantum_json_writer_append_indent(&writer, 1u);
    hala_quantum_json_writer_append_char(&writer, '}');
    hala_quantum_json_writer_append_char(&writer, '\n');
    hala_quantum_json_writer_append_char(&writer, '}');
    status = hala_quantum_json_writer_finish(&writer, required_size);
    hala_free(foundation_json);
    return status;
}

hala_status_t hala_quantum_archive_workspace(const char* root_path) {
    char path[HALA_QUANTUM_FILE_PATH_MAX];
    char bundle_root[HALA_QUANTUM_FILE_PATH_MAX];
    hala_quantum_acceptance_report_t acceptance_report;
    hala_quantum_delivery_coverage_t delivery_coverage;
    hala_quantum_freeze_readiness_report_t freeze_readiness;
    hala_quantum_first_usable_readiness_report_t first_usable_readiness;
    hala_quantum_cross_module_readiness_report_t cross_module_readiness;
    const hala_quantum_metric_observation_t* baseline;
    hala_status_t status;
    size_t index;

    if (!root_path) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_quantum_ensure_directory_recursive(root_path);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_copy_archive_assets_to_root(root_path);
    if (status != HALA_OK) {
        return status;
    }

    baseline = hala_quantum_acceptance_baseline_observation_at(0u);
    if (!baseline) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    status = hala_quantum_acceptance_report_evaluate(
        baseline,
        hala_quantum_acceptance_baseline_observation_count(),
        &acceptance_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_delivery_coverage_get(&delivery_coverage);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_freeze_readiness_report_get(&freeze_readiness);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_first_usable_readiness_report_get(&first_usable_readiness);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_cross_module_readiness_report_get(&cross_module_readiness);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "asset_manifest.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_asset_manifest_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "foundation_packet.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_foundation_packet_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path,
                                    sizeof(path),
                                    root_path,
                                    "acceptance_baseline_observations.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_acceptance_baseline_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "acceptance_report.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_acceptance_report_format_json_callback,
        &acceptance_report);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "delivery_coverage.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_delivery_coverage_format_json_callback,
        &delivery_coverage);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "freeze_readiness_report.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_freeze_readiness_report_format_json_callback,
        &freeze_readiness);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "phase_progression.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_phase_progression_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path,
                                    sizeof(path),
                                    root_path,
                                    "first_usable_readiness_report.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_first_usable_readiness_report_format_json_callback,
        &first_usable_readiness);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "cross_module_readiness_report.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_cross_module_readiness_report_format_json_callback,
        &cross_module_readiness);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "public_example_catalog.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_public_example_catalog_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "workspace_entry.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_workspace_entry_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "workspace_assets.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_workspace_assets_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "workspace_artifacts.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_workspace_artifacts_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(path, sizeof(path), root_path, "archive_records.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_archive_records_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(
        path,
        sizeof(path),
        root_path,
        "workspace_artifact_compare_reports.json");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_format_and_write_json_file(
        path,
        hala_quantum_workspace_artifact_compare_reports_format_json_callback,
        NULL);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_quantum_join_path(bundle_root, sizeof(bundle_root), root_path, "workspace_bundles");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_quantum_ensure_directory_recursive(bundle_root);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < hala_quantum_public_example_count(); ++index) {
        const hala_quantum_public_example_t* example = hala_quantum_public_example_at(index);
        char file_name[HALA_QUANTUM_FILE_PATH_MAX];
        int written;

        if (!example) {
            return HALA_ERR_IO;
        }
        written = snprintf(file_name, sizeof(file_name), "%s.json", example->example_id);
        if (written < 0 || (size_t)written >= sizeof(file_name)) {
            return HALA_ERR_OVERFLOW;
        }
        status = hala_quantum_join_path(path, sizeof(path), bundle_root, file_name);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_quantum_format_and_write_json_file(
            path,
            hala_quantum_workspace_bundle_format_json_callback,
            (void*)example->example_id);
        if (status != HALA_OK) {
            return status;
        }
    }

    return HALA_OK;
}
