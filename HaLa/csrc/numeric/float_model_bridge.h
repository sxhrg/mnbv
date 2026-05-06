#ifndef HALA_NUMERIC_FLOAT_MODEL_BRIDGE_H
#define HALA_NUMERIC_FLOAT_MODEL_BRIDGE_H

#include <stddef.h>
#include "../include/hala_float_model.h"
#include "../include/hala_multiprecision.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Local Topic 01 bridge contract for native wide-precision metadata.
 * The shared public float-model header is still frozen around the four formal
 * objects, so these declarations stay scoped to csrc/numeric for now.
 */
typedef struct {
    const char*         name;
    int32_t             total_bits;
    int32_t             mantissa_bits;
    int32_t             exponent_bits;
    int32_t             exponent_bias;
    int32_t             radix;
    hala_mp_precision_t backing_precision;
    int32_t             native_roundtrip_ready;
    int32_t             surface_range_proxy;
    int32_t             min_subnormal_exp2;
    int32_t             min_normal_exp2;
    int32_t             max_finite_exp2;
    hala_mp_dd_t        epsilon_dd;
} hala_fp_native_wide_precision_desc_t;

typedef struct {
    uint32_t            batch_size;
    uint32_t            passed_count;
    int64_t             worst_ulp_error;
    uint32_t            formal_object_batch_size;
} hala_fp_reference_compare_batch_probe_t;

typedef struct {
    double              c0;
    double              c1;
    double              c2;
    double              c3;
} hala_fp_qd_t;

typedef struct {
    const char*         object_id;
    const char*         result_object_route;
    const char*         diagnostic_cache_route;
    const char*         desktop_workspace_route;
    const char*         task_scheduler_route;
    const char*         project_space_route;
} hala_fp_formal_object_carrier_route_t;

typedef struct {
    const char*         packet_id;
    const char*         stage;
    const char*         freeze_status;
    const char*         version_tag;
    const char*         result_object_pack_id;
    const char*         diagnostic_cache_pack_id;
    const char*         workspace_entry_id;
    const char*         diagnostic_tags[3];
    const hala_fp_formal_object_carrier_route_t* formal_object_routes;
    uint32_t            formal_object_count;
} hala_fp_foundation_carrier_t;

HALA_EXPORT hala_status_t hala_fp_get_native_wide_family_f80(
    hala_fp_native_wide_precision_desc_t* out
);

HALA_EXPORT hala_status_t hala_fp_get_native_wide_family_f128(
    hala_fp_native_wide_precision_desc_t* out
);

/*
 * Foundation-freeze performance gate probe.
 * Keeps the round-snapshot latency budget on the formal float-model bridge
 * so numeric callers do not need ad-hoc extern declarations.
 */
HALA_EXPORT hala_status_t hala_fp_benchmark_round_snapshot(
    uint32_t iterations,
    uint64_t* out_average_ns
);

HALA_EXPORT hala_status_t hala_fp_replay_exception_batch(
    uint32_t iterations,
    hala_fp_exception_flags_t* out_flags
);

HALA_EXPORT hala_status_t hala_fp_probe_reference_compare_batch(
    uint32_t iterations,
    hala_fp_reference_compare_batch_probe_t* out_probe
);

HALA_EXPORT hala_status_t hala_fp_reference_compare_f80_dd(
    hala_mp_dd_t computed,
    hala_mp_dd_t reference,
    double tol_abs,
    double tol_rel,
    int64_t tol_ulp,
    hala_fp_reference_compare_t* out
);

HALA_EXPORT hala_status_t hala_fp_reference_compare_f128_qd(
    hala_fp_qd_t computed,
    hala_fp_qd_t reference,
    double tol_abs,
    double tol_rel,
    int64_t tol_ulp,
    hala_fp_reference_compare_t* out
);

/*
 * Foundation-freeze object export bridge.
 * Keeps JSON serialization local to csrc/numeric until the shared float-model
 * header grows a formal export surface.
 */
HALA_EXPORT hala_status_t hala_fp_export_precision_family_json(
    const hala_fp_precision_family_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length
);

HALA_EXPORT hala_status_t hala_fp_export_round_snapshot_json(
    const hala_fp_round_snapshot_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length
);

HALA_EXPORT hala_status_t hala_fp_export_exception_flags_json(
    const hala_fp_exception_flags_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length
);

HALA_EXPORT hala_status_t hala_fp_export_reference_compare_json(
    const hala_fp_reference_compare_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length
);

HALA_EXPORT hala_status_t hala_fp_get_foundation_carrier(
    hala_fp_foundation_carrier_t* out
);

HALA_EXPORT hala_status_t hala_fp_export_foundation_carrier_json(
    const hala_fp_foundation_carrier_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NUMERIC_FLOAT_MODEL_BRIDGE_H */
