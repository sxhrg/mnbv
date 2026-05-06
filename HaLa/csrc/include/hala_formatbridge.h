/**
 * hala_formatbridge.h - Numeric data serialization and text bridges
 *
 * Frozen objects: matrix binary envelope, vector binary envelope,
 * text header block, delimited table buffer contract, the
 * multiprecision result-object pack used by the topic-03 foundation
 * freeze workflow, the interval result-object pack used by the
 * topic-04 foundation freeze workflow, the float-model result-object
 * pack used by the topic-01 foundation freeze workflow, and the
 * error-propagation result/cache packs used by the topic-02 foundation
 * freeze workflow.
 */
#pragma once
#ifndef HALA_FORMATBRIDGE_H
#define HALA_FORMATBRIDGE_H

#include "hala_platform.h"
#include "hala_error_propagation.h"
#include "hala_float_model.h"
#include "hala_interval.h"
#include "hala_multiprecision.h"

#define HALA_FMT_MATRIX_BINARY_HEADER_BYTES 16
#define HALA_FMT_VECTOR_BINARY_HEADER_BYTES 8
#define HALA_FMT_MP_PACK_ID_CAP 64
#define HALA_FMT_MP_VERSION_TAG_CAP 64
#define HALA_FMT_MP_ASSET_BUNDLE_CAP 64
#define HALA_FMT_MP_LABEL_CAP 64
#define HALA_FMT_MP_ENCODING_CAP 16
#define HALA_FMT_MP_UNIT_CAP 32
#define HALA_FMT_MP_ROUTE_CAP 128
#define HALA_FMT_MP_REASON_CAP 96
#define HALA_FMT_IV_PACK_ID_CAP 64
#define HALA_FMT_IV_VERSION_TAG_CAP 64
#define HALA_FMT_IV_ASSET_BUNDLE_CAP 64
#define HALA_FMT_IV_LABEL_CAP 64
#define HALA_FMT_IV_ENCODING_CAP 16
#define HALA_FMT_IV_UNIT_CAP 32
#define HALA_FMT_IV_PRECISION_CAP 16
#define HALA_FMT_IV_ROUTE_CAP 128
#define HALA_FMT_IV_SOURCE_CAP 96
#define HALA_FMT_IV_METHOD_CAP 96
#define HALA_FMT_IV_DESC_CAP 128
#define HALA_FMT_FM_PACK_ID_CAP 64
#define HALA_FMT_FM_VERSION_TAG_CAP 64
#define HALA_FMT_FM_ASSET_BUNDLE_CAP 64
#define HALA_FMT_FM_LABEL_CAP 64
#define HALA_FMT_FM_ENCODING_CAP 16
#define HALA_FMT_FM_UNIT_CAP 32
#define HALA_FMT_FM_NAME_CAP 32
#define HALA_FMT_FM_ROUTE_CAP 128
#define HALA_FMT_FM_LOCATION_CAP 96
#define HALA_FMT_EP_PACK_ID_CAP 64
#define HALA_FMT_EP_VERSION_TAG_CAP 64
#define HALA_FMT_EP_ASSET_BUNDLE_CAP 64
#define HALA_FMT_EP_LABEL_CAP 64
#define HALA_FMT_EP_ENCODING_CAP 16
#define HALA_FMT_EP_UNIT_CAP 32
#define HALA_FMT_EP_ROUTE_CAP 128
#define HALA_FMT_EP_OP_NAME_CAP 96
#define HALA_FMT_EP_CAUSE_CAP 96

#ifdef __cplusplus
extern "C" {
#endif

/* Query binary payload sizes. Returns -1 on invalid shape. */
HALA_EXPORT int32_t hala_fmt_matrix_binary_size(int32_t rows, int32_t cols);
HALA_EXPORT int32_t hala_fmt_vector_binary_size(int32_t n);

/* Text output into caller-owned buffers. */
HALA_EXPORT hala_status_t hala_fmt_write_csv(const double* data, int32_t rows, int32_t cols,
                                             char* buf, int32_t buf_size, int32_t* written);
HALA_EXPORT hala_status_t hala_fmt_write_tsv(const double* data, int32_t rows, int32_t cols,
                                             char* buf, int32_t buf_size, int32_t* written);
HALA_EXPORT hala_status_t hala_fmt_write_header(int32_t rows, int32_t cols, const char* label,
                                                char* buf, int32_t buf_size, int32_t* written);

/* Text input and metadata parsing. Comment lines beginning with '#' and blank
 * lines are ignored. CSV/TSV readers require an exact shape match.
 */
HALA_EXPORT hala_status_t hala_fmt_probe_csv_shape(const char* text,
                                                   int32_t* rows,
                                                   int32_t* cols);
HALA_EXPORT hala_status_t hala_fmt_probe_tsv_shape(const char* text,
                                                   int32_t* rows,
                                                   int32_t* cols);
HALA_EXPORT hala_status_t hala_fmt_read_csv(const char* text,
                                            double* data,
                                            int32_t rows,
                                            int32_t cols);
HALA_EXPORT hala_status_t hala_fmt_read_tsv(const char* text,
                                            double* data,
                                            int32_t rows,
                                            int32_t cols);
HALA_EXPORT hala_status_t hala_fmt_parse_header(const char* text,
                                                int32_t* rows,
                                                int32_t* cols,
                                                char* label,
                                                int32_t label_size);

/* Binary envelopes:
 * matrix = [uint64 rows][uint64 cols][rows*cols doubles]
 * vector = [uint64 count][count doubles]
 */
HALA_EXPORT hala_status_t hala_fmt_write_binary(const double* data, int32_t rows, int32_t cols,
                                                uint8_t* buf, int32_t buf_size, int32_t* written);
HALA_EXPORT hala_status_t hala_fmt_read_binary(const uint8_t* buf, int32_t buf_size,
                                               double* data, int32_t* rows, int32_t* cols);
HALA_EXPORT hala_status_t hala_fmt_write_vec(const double* data, int32_t n,
                                             uint8_t* buf, int32_t buf_size, int32_t* written);
HALA_EXPORT hala_status_t hala_fmt_read_vec(const uint8_t* buf, int32_t buf_size,
                                            double* data, int32_t* n);

typedef struct {
    int32_t schema_version;
    char pack_id[HALA_FMT_MP_PACK_ID_CAP];
    char version_tag[HALA_FMT_MP_VERSION_TAG_CAP];
    char asset_bundle[HALA_FMT_MP_ASSET_BUNDLE_CAP];
    char label[HALA_FMT_MP_LABEL_CAP];
    char encoding[HALA_FMT_MP_ENCODING_CAP];
    char unit[HALA_FMT_MP_UNIT_CAP];
    uint64_t package_timestamp_ns;
    hala_mp_precision_t declared_precision;
    char session_route[HALA_FMT_MP_ROUTE_CAP];
    char trace_route[HALA_FMT_MP_ROUTE_CAP];
    char promotion_route[HALA_FMT_MP_ROUTE_CAP];
    char trusted_route[HALA_FMT_MP_ROUTE_CAP];
    hala_mp_session_t session;
    hala_mp_trusted_result_t trusted;
    char trace_reason_storage[HALA_MP_MAX_SWITCHES][HALA_FMT_MP_REASON_CAP];
} hala_fmt_multiprecision_pack_t;

HALA_EXPORT hala_status_t hala_fmt_multiprecision_pack_init(
    hala_fmt_multiprecision_pack_t* pack);
HALA_EXPORT hala_status_t hala_fmt_multiprecision_pack_from_parts(
    hala_fmt_multiprecision_pack_t* pack,
    const hala_mp_session_t* session,
    const hala_mp_trusted_result_t* trusted,
    const char* label);
HALA_EXPORT hala_status_t hala_fmt_write_multiprecision_pack(
    const hala_fmt_multiprecision_pack_t* pack,
    char* buf,
    int32_t buf_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_fmt_read_multiprecision_pack(
    const char* text,
    hala_fmt_multiprecision_pack_t* pack);

typedef struct {
    int32_t schema_version;
    char pack_id[HALA_FMT_IV_PACK_ID_CAP];
    char version_tag[HALA_FMT_IV_VERSION_TAG_CAP];
    char asset_bundle[HALA_FMT_IV_ASSET_BUNDLE_CAP];
    char label[HALA_FMT_IV_LABEL_CAP];
    char encoding[HALA_FMT_IV_ENCODING_CAP];
    char unit[HALA_FMT_IV_UNIT_CAP];
    char declared_precision[HALA_FMT_IV_PRECISION_CAP];
    uint64_t package_timestamp_ns;
    char interval_route[HALA_FMT_IV_ROUTE_CAP];
    char evidence_route[HALA_FMT_IV_ROUTE_CAP];
    char contraction_route[HALA_FMT_IV_ROUTE_CAP];
    char assertion_route[HALA_FMT_IV_ROUTE_CAP];
    hala_iv_t interval;
    hala_iv_class_t interval_class;
    hala_iv_bound_evidence_t evidence;
    hala_iv_contraction_log_t contraction_log;
    hala_iv_assertion_t assertion;
    char evidence_source_storage[HALA_FMT_IV_SOURCE_CAP];
    char contraction_method_storage[HALA_IV_MAX_CONTRACTIONS][HALA_FMT_IV_METHOD_CAP];
    char assertion_desc_storage[HALA_FMT_IV_DESC_CAP];
} hala_fmt_interval_pack_t;

HALA_EXPORT hala_status_t hala_fmt_interval_pack_init(
    hala_fmt_interval_pack_t* pack);
HALA_EXPORT hala_status_t hala_fmt_interval_pack_from_parts(
    hala_fmt_interval_pack_t* pack,
    const hala_iv_t* interval,
    const hala_iv_bound_evidence_t* evidence,
    const hala_iv_contraction_log_t* log,
    const hala_iv_assertion_t* assertion,
    const char* label);
HALA_EXPORT hala_status_t hala_fmt_write_interval_pack(
    const hala_fmt_interval_pack_t* pack,
    char* buf,
    int32_t buf_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_fmt_read_interval_pack(
    const char* text,
    hala_fmt_interval_pack_t* pack);

typedef struct {
    int32_t schema_version;
    char pack_id[HALA_FMT_FM_PACK_ID_CAP];
    char version_tag[HALA_FMT_FM_VERSION_TAG_CAP];
    char asset_bundle[HALA_FMT_FM_ASSET_BUNDLE_CAP];
    char label[HALA_FMT_FM_LABEL_CAP];
    char encoding[HALA_FMT_FM_ENCODING_CAP];
    char unit[HALA_FMT_FM_UNIT_CAP];
    uint64_t package_timestamp_ns;
    char precision_route[HALA_FMT_FM_ROUTE_CAP];
    char rounding_route[HALA_FMT_FM_ROUTE_CAP];
    char exception_route[HALA_FMT_FM_ROUTE_CAP];
    char comparison_route[HALA_FMT_FM_ROUTE_CAP];
    hala_fp_precision_family_t precision_family;
    hala_fp_round_snapshot_t rounding_snapshot;
    hala_fp_exception_flags_t exception_flags;
    hala_fp_reference_compare_t reference_compare;
    char precision_name_storage[HALA_FMT_FM_NAME_CAP];
    char invalid_location_storage[HALA_FMT_FM_LOCATION_CAP];
    char divzero_location_storage[HALA_FMT_FM_LOCATION_CAP];
    char overflow_location_storage[HALA_FMT_FM_LOCATION_CAP];
    char underflow_location_storage[HALA_FMT_FM_LOCATION_CAP];
    char inexact_location_storage[HALA_FMT_FM_LOCATION_CAP];
} hala_fmt_float_model_pack_t;

HALA_EXPORT hala_status_t hala_fmt_float_model_pack_init(
    hala_fmt_float_model_pack_t* pack);
HALA_EXPORT hala_status_t hala_fmt_float_model_pack_from_parts(
    hala_fmt_float_model_pack_t* pack,
    const hala_fp_precision_family_t* family,
    const hala_fp_round_snapshot_t* rounding,
    const hala_fp_exception_flags_t* exceptions,
    const hala_fp_reference_compare_t* compare,
    const char* label);
HALA_EXPORT hala_status_t hala_fmt_write_float_model_pack(
    const hala_fmt_float_model_pack_t* pack,
    char* buf,
    int32_t buf_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_fmt_read_float_model_pack(
    const char* text,
    hala_fmt_float_model_pack_t* pack);

typedef struct {
    int32_t schema_version;
    char pack_id[HALA_FMT_EP_PACK_ID_CAP];
    char version_tag[HALA_FMT_EP_VERSION_TAG_CAP];
    char asset_bundle[HALA_FMT_EP_ASSET_BUNDLE_CAP];
    char label[HALA_FMT_EP_LABEL_CAP];
    char encoding[HALA_FMT_EP_ENCODING_CAP];
    char unit[HALA_FMT_EP_UNIT_CAP];
    uint64_t package_timestamp_ns;
    char budget_route[HALA_FMT_EP_ROUTE_CAP];
    char condition_route[HALA_FMT_EP_ROUTE_CAP];
    char stability_route[HALA_FMT_EP_ROUTE_CAP];
    hala_ep_error_budget_t budget;
    hala_ep_condition_record_t condition;
    hala_ep_stability_card_t stability;
    char condition_operation_name_storage[HALA_FMT_EP_OP_NAME_CAP];
} hala_fmt_error_propagation_result_pack_t;

HALA_EXPORT hala_status_t hala_fmt_error_propagation_result_pack_init(
    hala_fmt_error_propagation_result_pack_t* pack);
HALA_EXPORT hala_status_t hala_fmt_error_propagation_result_pack_from_parts(
    hala_fmt_error_propagation_result_pack_t* pack,
    const hala_ep_error_budget_t* budget,
    const hala_ep_condition_record_t* condition,
    const hala_ep_stability_card_t* stability,
    const char* label);
HALA_EXPORT hala_status_t hala_fmt_write_error_propagation_result_pack(
    const hala_fmt_error_propagation_result_pack_t* pack,
    char* buf,
    int32_t buf_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_fmt_read_error_propagation_result_pack(
    const char* text,
    hala_fmt_error_propagation_result_pack_t* pack);

typedef struct {
    int32_t schema_version;
    char pack_id[HALA_FMT_EP_PACK_ID_CAP];
    char version_tag[HALA_FMT_EP_VERSION_TAG_CAP];
    char asset_bundle[HALA_FMT_EP_ASSET_BUNDLE_CAP];
    char label[HALA_FMT_EP_LABEL_CAP];
    char encoding[HALA_FMT_EP_ENCODING_CAP];
    char unit[HALA_FMT_EP_UNIT_CAP];
    uint64_t package_timestamp_ns;
    char distortion_route[HALA_FMT_EP_ROUTE_CAP];
    char tracker_route[HALA_FMT_EP_ROUTE_CAP];
    hala_ep_distortion_pack_t distortion_pack;
    hala_ep_tracker_t tracker;
    char distortion_cause_storage[HALA_EP_MAX_EVIDENCE][HALA_FMT_EP_CAUSE_CAP];
    char tracker_condition_operation_storage[HALA_FMT_EP_OP_NAME_CAP];
} hala_fmt_error_propagation_diagnostic_pack_t;

HALA_EXPORT hala_status_t hala_fmt_error_propagation_diagnostic_pack_init(
    hala_fmt_error_propagation_diagnostic_pack_t* pack);
HALA_EXPORT hala_status_t hala_fmt_error_propagation_diagnostic_pack_from_parts(
    hala_fmt_error_propagation_diagnostic_pack_t* pack,
    const hala_ep_distortion_pack_t* distortion_pack,
    const hala_ep_tracker_t* tracker,
    const char* label);
HALA_EXPORT hala_status_t hala_fmt_write_error_propagation_diagnostic_pack(
    const hala_fmt_error_propagation_diagnostic_pack_t* pack,
    char* buf,
    int32_t buf_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_fmt_read_error_propagation_diagnostic_pack(
    const char* text,
    hala_fmt_error_propagation_diagnostic_pack_t* pack);

#ifdef __cplusplus
}
#endif

#endif /* HALA_FORMATBRIDGE_H */
