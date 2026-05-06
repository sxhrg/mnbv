#pragma once
#ifndef HALA_LEGACY_QUANTUM_STATE_H
#define HALA_LEGACY_QUANTUM_STATE_H

#include <stddef.h>
#include <stdint.h>

#include "../../include/hala_container.h"
#include "../../include/hala_memory.h"
#include "../../include/hala_mempool.h"
#include "../../include/hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_QUANTUM_SCHEMA_MAJOR 1
#define HALA_QUANTUM_SCHEMA_MINOR 0
#define HALA_QUANTUM_SCHEMA_PATCH 0
#define HALA_QUANTUM_FOUNDATION_PACKET_ID "P1-QUANTUM-STATE-FOUNDATION-001"
#define HALA_QUANTUM_FOUNDATION_VERSION_TAG "quantum-state.foundation.v1"

#define HALA_QUANTUM_ID_MAX 64
#define HALA_QUANTUM_NAME_MAX 96
#define HALA_QUANTUM_PATH_MAX 160
#define HALA_QUANTUM_TAG_MAX 64
#define HALA_QUANTUM_WORKFLOW_LANES_MAX 192
#define HALA_QUANTUM_NOTE_MAX 160
#define HALA_QUANTUM_HEADER_MAX 2048
#define HALA_QUANTUM_FILE_PATH_MAX 1024
#define HALA_QUANTUM_DIGEST_HEX_MAX 65

#define HALA_QUANTUM_ERR_STORAGE_MISMATCH HALA_STATUS_MAKE(HALA_DOMAIN_QUANTUM, 1)
#define HALA_QUANTUM_ERR_METADATA HALA_STATUS_MAKE(HALA_DOMAIN_QUANTUM, 2)
#define HALA_QUANTUM_ERR_CAPACITY HALA_STATUS_MAKE(HALA_DOMAIN_QUANTUM, 3)
#define HALA_QUANTUM_ERR_VALIDATION HALA_STATUS_MAKE(HALA_DOMAIN_QUANTUM, 4)
#define HALA_QUANTUM_ERR_UNSUPPORTED_STORAGE HALA_STATUS_MAKE(HALA_DOMAIN_QUANTUM, 5)
#define HALA_QUANTUM_ERR_OUT_OF_RANGE HALA_STATUS_MAKE(HALA_DOMAIN_QUANTUM, 6)

#define HALA_QUANTUM_STATE_FLAG_ACCEPTANCE_LOCKED  (1u << 0)
#define HALA_QUANTUM_STATE_FLAG_BRIDGED_EXTERNAL   (1u << 1)
#define HALA_QUANTUM_STATE_FLAG_NOISE_AWARE        (1u << 2)
#define HALA_QUANTUM_STATE_FLAG_SNAPSHOT_READY     (1u << 3)
#define HALA_QUANTUM_STATE_FLAG_MEASUREMENT_READY  (1u << 4)
#define HALA_QUANTUM_STATE_FLAG_VARIATIONAL_READY  (1u << 5)

#define HALA_QUANTUM_VALIDATE_SHAPE        (1u << 0)
#define HALA_QUANTUM_VALIDATE_NORMALIZATION (1u << 1)
#define HALA_QUANTUM_VALIDATE_TRACE        (1u << 2)
#define HALA_QUANTUM_VALIDATE_INDEX_RANGE  (1u << 3)
#define HALA_QUANTUM_VALIDATE_ACCEPTANCE   (1u << 4)
#define HALA_QUANTUM_VALIDATE_ALL          0xFFFFFFFFu

#define HALA_QUANTUM_CIRCUIT_INTEROP_OPENQASM3  (1u << 0)
#define HALA_QUANTUM_CIRCUIT_INTEROP_QIR        (1u << 1)
#define HALA_QUANTUM_CIRCUIT_INTEROP_QISKIT     (1u << 2)
#define HALA_QUANTUM_CIRCUIT_INTEROP_CIRQ       (1u << 3)
#define HALA_QUANTUM_CIRCUIT_INTEROP_QUTIP      (1u << 4)

#define HALA_QUANTUM_CIRCUIT_INTEGRATION_WORKSPACE     (1u << 16)
#define HALA_QUANTUM_CIRCUIT_INTEGRATION_VISUALIZATION (1u << 17)
#define HALA_QUANTUM_CIRCUIT_INTEGRATION_REPORTING     (1u << 18)
#define HALA_QUANTUM_CIRCUIT_INTEGRATION_DATABASE      (1u << 19)

typedef enum {
    HALA_QUANTUM_ASSET_STATE = 0,
    HALA_QUANTUM_ASSET_SNAPSHOT = 1,
    HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE = 2,
    HALA_QUANTUM_ASSET_NOISE_TEMPLATE = 3,
    HALA_QUANTUM_ASSET_VARIATIONAL_RECORD = 4,
    HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE = 5
} hala_quantum_asset_kind_t;

typedef enum {
    HALA_QUANTUM_STORAGE_STATE_VECTOR = 0,
    HALA_QUANTUM_STORAGE_DENSITY_MATRIX = 1,
    HALA_QUANTUM_STORAGE_STABILIZER = 2,
    HALA_QUANTUM_STORAGE_SPARSE_STATE = 3
} hala_quantum_storage_kind_t;

#define HALA_QUANTUM_STORAGE_MASK_STATE_VECTOR   (1u << 0)
#define HALA_QUANTUM_STORAGE_MASK_DENSITY_MATRIX (1u << 1)
#define HALA_QUANTUM_STORAGE_MASK_STABILIZER     (1u << 2)
#define HALA_QUANTUM_STORAGE_MASK_SPARSE_STATE   (1u << 3)
#define HALA_QUANTUM_STORAGE_MASK_ALL_STATES \
    (HALA_QUANTUM_STORAGE_MASK_STATE_VECTOR | HALA_QUANTUM_STORAGE_MASK_DENSITY_MATRIX | \
     HALA_QUANTUM_STORAGE_MASK_STABILIZER | HALA_QUANTUM_STORAGE_MASK_SPARSE_STATE)

typedef enum {
    HALA_QUANTUM_ENCODING_AMPLITUDE = 0,
    HALA_QUANTUM_ENCODING_DENSITY_ROW_MAJOR = 1,
    HALA_QUANTUM_ENCODING_STABILIZER_BINARY = 2,
    HALA_QUANTUM_ENCODING_SPARSE_COO = 3
} hala_quantum_encoding_kind_t;

typedef enum {
    HALA_QUANTUM_INTEROP_NONE = 0,
    HALA_QUANTUM_INTEROP_OPENQASM3 = 1,
    HALA_QUANTUM_INTEROP_QIR = 2,
    HALA_QUANTUM_INTEROP_QISKIT = 3,
    HALA_QUANTUM_INTEROP_CIRQ = 4,
    HALA_QUANTUM_INTEROP_QUTIP = 5
} hala_quantum_interop_format_t;

typedef enum {
    HALA_QUANTUM_UNIT_DIMENSIONLESS = 0,
    HALA_QUANTUM_UNIT_PROBABILITY = 1,
    HALA_QUANTUM_UNIT_RADIANS = 2,
    HALA_QUANTUM_UNIT_COUNTS = 3
} hala_quantum_unit_kind_t;

typedef enum {
    HALA_QUANTUM_NOISE_IDENTITY = 0,
    HALA_QUANTUM_NOISE_DEPOLARIZING = 1,
    HALA_QUANTUM_NOISE_AMPLITUDE_DAMPING = 2,
    HALA_QUANTUM_NOISE_PHASE_DAMPING = 3,
    HALA_QUANTUM_NOISE_READOUT = 4,
    HALA_QUANTUM_NOISE_KRAUS_TEMPLATE = 5
} hala_quantum_noise_channel_t;

typedef enum {
    HALA_QUANTUM_STAGE_FOUNDATION_FREEZE = 0,
    HALA_QUANTUM_STAGE_FIRST_USABLE = 1,
    HALA_QUANTUM_STAGE_CROSS_MODULE = 2,
    HALA_QUANTUM_STAGE_PERFORMANCE_CLOSURE = 3,
    HALA_QUANTUM_STAGE_INDUSTRY_TEMPLATE = 4,
    HALA_QUANTUM_STAGE_LONG_TERM_MAINTENANCE = 5
} hala_quantum_stage_t;

typedef enum {
    HALA_QUANTUM_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_QUANTUM_COMMITMENT_INTERNAL_VALIDATION = 1
} hala_quantum_commitment_t;

typedef enum {
    HALA_QUANTUM_GATE_CORRECTNESS = 0,
    HALA_QUANTUM_GATE_SCALE = 1,
    HALA_QUANTUM_GATE_NOISE_AND_SAMPLING = 2,
    HALA_QUANTUM_GATE_PERFORMANCE = 3
} hala_quantum_gate_dimension_t;

typedef struct {
    uint16_t major;
    uint16_t minor;
    uint16_t patch;
    uint16_t reserved;
    uint32_t revision;
} hala_quantum_version_t;

typedef struct {
    hala_pool_t* arena;
    hala_obj_pool_t* object_pool;
} hala_quantum_allocator_t;

HALA_EXPORT hala_obj_pool_config_t hala_quantum_allocator_object_pool_config(void);
HALA_EXPORT size_t hala_quantum_allocator_recommended_arena_block_size(
    hala_quantum_storage_kind_t storage_kind,
    int32_t qubit_count,
    int64_t basis_size);
HALA_EXPORT hala_status_t hala_quantum_allocator_capture_frag_stats(
    const hala_quantum_allocator_t* allocator,
    hala_frag_stats_t* out_stats);

typedef struct {
    char package_id[HALA_QUANTUM_ID_MAX];
    char workspace_path[HALA_QUANTUM_PATH_MAX];
    char qasm_entry[HALA_QUANTUM_PATH_MAX];
    char qir_entry[HALA_QUANTUM_PATH_MAX];
    char rewrite_chain_id[HALA_QUANTUM_ID_MAX];
    hala_quantum_version_t version;
} hala_quantum_circuit_package_ref_t;

typedef struct {
    hala_quantum_version_t schema_version;
    hala_quantum_version_t payload_version;
    int64_t created_at_us;
    int64_t updated_at_us;
    char parent_asset_id[HALA_QUANTUM_ID_MAX];
    char version_note[HALA_QUANTUM_NOTE_MAX];
} hala_quantum_version_trace_t;

typedef struct {
    hala_diagnostic_snapshot_t runtime_snapshot;
    hala_status_t last_status;
    int32_t warning_count;
    int32_t reserved;
    double norm_error;
    double trace_error;
    double sampling_confidence;
    double noise_score;
    char diagnostic_tag[HALA_QUANTUM_TAG_MAX];
    char message[HALA_QUANTUM_NOTE_MAX];
} hala_quantum_diagnostic_record_t;

typedef struct {
    hala_quantum_asset_kind_t asset_kind;
    hala_quantum_storage_kind_t storage_kind;
    hala_quantum_encoding_kind_t encoding;
    hala_quantum_interop_format_t source_format;
    hala_quantum_interop_format_t target_format;
    hala_quantum_unit_kind_t unit_kind;
    hala_scalar_type_t scalar_type;
    char object_family[HALA_QUANTUM_TAG_MAX];
    char object_role[HALA_QUANTUM_TAG_MAX];
    char asset_id[HALA_QUANTUM_ID_MAX];
    char display_name[HALA_QUANTUM_NAME_MAX];
    char workspace_path[HALA_QUANTUM_PATH_MAX];
    char producer[HALA_QUANTUM_TAG_MAX];
    char scenario_tag[HALA_QUANTUM_TAG_MAX];
    char workflow_tag[HALA_QUANTUM_TAG_MAX];
    char workflow_lanes_csv[HALA_QUANTUM_WORKFLOW_LANES_MAX];
    char diagnostic_tag[HALA_QUANTUM_TAG_MAX];
    hala_quantum_version_trace_t version_trace;
    hala_quantum_circuit_package_ref_t circuit_package;
} hala_quantum_metadata_t;

typedef struct {
    double min_state_fidelity;
    double max_norm_error;
    double max_trace_error;
    double min_sampling_confidence;
    int32_t min_dense_qubit_capacity;
    int32_t min_sparse_terms;
    int64_t min_measurement_shots;
    int32_t require_noise_diagnostics;
} hala_quantum_acceptance_gate_t;

typedef struct {
    int32_t qubit_count;
    int32_t reserved;
    int64_t basis_size;
    int64_t logical_terms;
    uint64_t storage_bytes;
    double norm_l2_sq;
    double trace_real;
    double purity_hint;
} hala_quantum_state_summary_t;

typedef struct {
    hala_quantum_storage_kind_t storage_kind;
    hala_quantum_encoding_kind_t encoding;
    hala_scalar_type_t scalar_type;
    uint32_t validation_flags;
    uint32_t required_state_flags;
    int32_t dense_rank;
    int32_t index_rank;
    int32_t requires_complex_scalar;
    int32_t supports_dense_descriptor;
    int32_t supports_sparse_descriptor;
    int32_t supports_gate_update;
    int32_t supports_noise_template;
    const char* object_role;
    const char* diagnostic_tag;
    const char* workflow_lanes_csv;
    const char* shared_foundations_csv;
} hala_quantum_state_storage_contract_t;

typedef struct {
    hala_dense_desc_t descriptor;
} hala_quantum_dense_storage_t;

typedef struct {
    int32_t generator_count;
    int32_t word_count_per_generator;
    uint8_t* phases;
    uint64_t* x_words;
    uint64_t* z_words;
} hala_quantum_stabilizer_storage_t;

typedef struct {
    int64_t nnz;
    int64_t* basis_indices;
    int64_t* column_indices;
    hala_sparse_desc_t descriptor;
} hala_quantum_sparse_storage_t;

typedef struct {
    hala_quantum_metadata_t metadata;
    hala_quantum_acceptance_gate_t acceptance;
    hala_quantum_allocator_t allocator;
    int32_t qubit_count;
    uint32_t flags;
} hala_quantum_state_config_t;

typedef struct hala_quantum_state {
    volatile int32_t refcount;
    uint32_t flags;
    hala_quantum_allocator_t allocator;
    hala_quantum_metadata_t metadata;
    hala_quantum_acceptance_gate_t acceptance;
    hala_quantum_state_summary_t summary;
    hala_quantum_diagnostic_record_t diagnostics;
    union {
        hala_quantum_dense_storage_t dense;
        hala_quantum_stabilizer_storage_t stabilizer;
        hala_quantum_sparse_storage_t sparse;
    } storage;
} hala_quantum_state_t;

typedef struct {
    volatile int32_t refcount;
    hala_quantum_allocator_t allocator;
    hala_quantum_metadata_t metadata;
    hala_quantum_state_summary_t source_summary;
    hala_quantum_diagnostic_record_t diagnostics;
    int64_t circuit_step;
    int64_t measurement_epoch;
    char source_state_id[HALA_QUANTUM_ID_MAX];
    char workflow_phase[HALA_QUANTUM_TAG_MAX];
} hala_quantum_snapshot_t;

typedef struct {
    uint64_t outcome_bits;
    int64_t shots;
    double probability;
    double expectation;
} hala_quantum_measurement_bin_t;

typedef struct {
    hala_quantum_metadata_t metadata;
    hala_quantum_allocator_t allocator;
    int32_t qubit_count;
    int64_t capacity;
} hala_quantum_measurement_archive_config_t;

typedef struct hala_quantum_measurement_archive {
    volatile int32_t refcount;
    hala_quantum_allocator_t allocator;
    hala_quantum_metadata_t metadata;
    hala_quantum_state_summary_t source_summary;
    hala_quantum_diagnostic_record_t diagnostics;
    int32_t qubit_count;
    int64_t shot_count;
    int64_t count;
    int64_t capacity;
    char source_snapshot_id[HALA_QUANTUM_ID_MAX];
    char source_state_id[HALA_QUANTUM_ID_MAX];
    char basis_tag[HALA_QUANTUM_TAG_MAX];
    hala_quantum_measurement_bin_t* bins;
} hala_quantum_measurement_archive_t;

typedef struct {
    char name[HALA_QUANTUM_TAG_MAX];
    double value;
    double min_value;
    double max_value;
} hala_quantum_noise_parameter_t;

typedef struct {
    char code[HALA_QUANTUM_TAG_MAX];
    hala_status_t status;
    double severity;
    char message[HALA_QUANTUM_NOTE_MAX];
} hala_quantum_noise_diagnostic_t;

typedef struct {
    hala_quantum_metadata_t metadata;
    hala_quantum_allocator_t allocator;
    hala_quantum_noise_channel_t channel;
    int32_t qubit_arity;
    int32_t parameter_capacity;
    int32_t diagnostic_capacity;
} hala_quantum_noise_template_config_t;

typedef struct hala_quantum_noise_template {
    volatile int32_t refcount;
    hala_quantum_allocator_t allocator;
    hala_quantum_metadata_t metadata;
    hala_quantum_diagnostic_record_t diagnostics;
    hala_quantum_noise_channel_t channel;
    int32_t qubit_arity;
    int32_t parameter_count;
    int32_t parameter_capacity;
    int32_t diagnostic_count;
    int32_t diagnostic_capacity;
    char bridge_scope[HALA_QUANTUM_TAG_MAX];
    char replacement_plan[HALA_QUANTUM_NOTE_MAX];
    char exit_condition[HALA_QUANTUM_NOTE_MAX];
    hala_quantum_noise_parameter_t* parameters;
    hala_quantum_noise_diagnostic_t* diagnostic_log;
} hala_quantum_noise_template_t;

typedef struct {
    int64_t iteration;
    double objective;
    double gradient_norm;
    double parameter_norm;
    double shot_budget;
} hala_quantum_variational_iteration_t;

typedef struct {
    hala_quantum_metadata_t metadata;
    hala_quantum_allocator_t allocator;
    int32_t parameter_count;
    int64_t iteration_capacity;
} hala_quantum_variational_record_config_t;

typedef struct hala_quantum_variational_record {
    volatile int32_t refcount;
    hala_quantum_allocator_t allocator;
    hala_quantum_metadata_t metadata;
    hala_quantum_diagnostic_record_t diagnostics;
    int32_t parameter_count;
    int64_t iteration_count;
    int64_t iteration_capacity;
    double best_objective;
    int64_t best_iteration;
    char best_snapshot_id[HALA_QUANTUM_ID_MAX];
    char circuit_package_id[HALA_QUANTUM_ID_MAX];
    char measurement_archive_id[HALA_QUANTUM_ID_MAX];
    char optimizer_tag[HALA_QUANTUM_TAG_MAX];
    double* initial_parameters;
    double* best_parameters;
    hala_quantum_variational_iteration_t* iterations;
} hala_quantum_variational_record_t;

typedef struct {
    hala_quantum_metadata_t metadata;
    hala_quantum_allocator_t allocator;
    int32_t qubit_count;
    int64_t operation_count;
    int64_t rewrite_stage_count;
    uint32_t interop_flags;
    uint32_t integration_flags;
} hala_quantum_circuit_package_config_t;

typedef struct hala_quantum_circuit_package {
    volatile int32_t refcount;
    hala_quantum_allocator_t allocator;
    hala_quantum_metadata_t metadata;
    hala_quantum_diagnostic_record_t diagnostics;
    int32_t qubit_count;
    int64_t operation_count;
    int64_t rewrite_stage_count;
    int64_t rewrite_stage_capacity;
    int64_t rewrite_trace_count;
    uint32_t interop_flags;
    uint32_t integration_flags;
    char state_asset_id[HALA_QUANTUM_ID_MAX];
    char noise_template_id[HALA_QUANTUM_ID_MAX];
    char measurement_archive_id[HALA_QUANTUM_ID_MAX];
    char variational_record_id[HALA_QUANTUM_ID_MAX];
    struct hala_quantum_rewrite_stage_trace* rewrite_traces;
} hala_quantum_circuit_package_t;

typedef struct hala_quantum_gate_update_report {
    hala_status_t status;
    int32_t target_count;
    int32_t used_fallback;
    int64_t basis_size;
    int64_t matrix_order;
    int64_t updated_group_count;
    int64_t gate_application_count;
    int64_t multiply_accumulate_count;
    double input_norm_l2_sq;
    double output_norm_l2_sq;
    double input_trace_real;
    double output_trace_real;
    double fidelity_hint;
    char diagnostic_tag[HALA_QUANTUM_TAG_MAX];
    char rewrite_stage_id[HALA_QUANTUM_TAG_MAX];
    char message[HALA_QUANTUM_NOTE_MAX];
} hala_quantum_gate_update_report_t;

typedef struct hala_quantum_noise_propagation_report {
    hala_status_t status;
    hala_quantum_noise_channel_t channel;
    int32_t target_count;
    int32_t parameter_count;
    int64_t basis_size;
    int64_t matrix_order;
    int64_t kraus_term_count;
    int64_t updated_group_count;
    int64_t multiply_accumulate_count;
    double input_norm_l2_sq;
    double output_norm_l2_sq;
    double input_trace_real;
    double output_trace_real;
    double input_purity_hint;
    double output_purity_hint;
    double noise_score;
    char diagnostic_tag[HALA_QUANTUM_TAG_MAX];
    char noise_template_id[HALA_QUANTUM_ID_MAX];
    char message[HALA_QUANTUM_NOTE_MAX];
} hala_quantum_noise_propagation_report_t;

typedef struct hala_quantum_rewrite_stage_trace {
    int64_t stage_index;
    int64_t operation_count_before;
    int64_t operation_count_after;
    int64_t gate_application_count;
    int64_t multiply_accumulate_count;
    double output_norm_l2_sq;
    double output_trace_real;
    int32_t target_count;
    int32_t used_fallback;
    char stage_id[HALA_QUANTUM_TAG_MAX];
    char diagnostic_tag[HALA_QUANTUM_TAG_MAX];
    char note[HALA_QUANTUM_NOTE_MAX];
} hala_quantum_rewrite_stage_trace_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    hala_quantum_asset_kind_t asset_kind;
    uint32_t storage_mask;
    hala_quantum_commitment_t commitment;
    const char* required_workflows_csv;
    const char* integration_targets_csv;
    const char* diagnostic_tags_csv;
} hala_quantum_formal_object_t;

typedef struct {
    const char* workflow_id;
    const char* display_name;
    const char* required_objects_csv;
    const char* outputs_csv;
    hala_quantum_commitment_t commitment;
} hala_quantum_workflow_contract_t;

typedef struct {
    const char* gate_id;
    hala_quantum_gate_dimension_t dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    const char* unit;
    const char* evidence_assets_csv;
} hala_quantum_acceptance_gate_contract_t;

typedef struct {
    const char* template_id;
    const char* scenario;
    const char* workflow_id;
    const char* asset_path;
    hala_quantum_commitment_t commitment;
    const char* reference_profile;
} hala_quantum_template_asset_t;

typedef struct {
    const char* deliverable_id;
    const char* category;
    const char* asset_path;
    hala_quantum_stage_t stage;
    hala_quantum_commitment_t commitment;
    const char* audience_csv;
} hala_quantum_stage_deliverable_t;

typedef struct {
    const char* bridge_id;
    const char* upstream;
    const char* scope;
    hala_quantum_commitment_t commitment;
    const char* replacement_plan;
    const char* exit_condition;
} hala_quantum_external_bridge_t;

typedef struct {
    const char* capability_id;
    hala_quantum_commitment_t current_commitment;
    hala_quantum_stage_t current_stage;
    hala_quantum_stage_t promotion_stage;
    const char* promotion_target;
    const char* required_gate_ids_csv;
    const char* shared_foundations_csv;
    const char* deliverables_csv;
    const char* exit_condition;
} hala_quantum_capability_promotion_t;

typedef struct {
    const char* relation_id;
    const char* peer;
    const char* scope;
    const char* contract;
    const char* shared_foundations_csv;
    const char* required_assets_csv;
} hala_quantum_module_relation_t;

typedef struct {
    const char* case_id;
    const char* scenario;
    const char* workflow_ids_csv;
    hala_quantum_storage_kind_t storage_kind;
    int32_t public_sample;
    const char* metric_focus_csv;
    const char* asset_path;
} hala_quantum_acceptance_case_t;

typedef struct {
    const char* example_id;
    const char* scenario;
    const char* workflow_ids_csv;
    const char* circuit_package_id;
    const char* state_asset_id;
    const char* snapshot_asset_id;
    const char* measurement_archive_id;
    const char* noise_template_id;
    const char* variational_record_id;
    const char* asset_path;
    int32_t public_sample;
} hala_quantum_public_example_t;

typedef struct {
    const char* entry_id;
    const char* packet_id;
    const char* public_example_ids_csv;
    const char* acceptance_case_ids_csv;
    const char* integration_targets_csv;
    const char* asset_path;
} hala_quantum_workspace_entry_t;

typedef struct {
    const char* packet_id;
    hala_quantum_stage_t stage;
    uint32_t schema_major;
    uint32_t schema_minor;
    uint32_t schema_patch;
    const char* version_tag;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
    size_t runtime_alignment_count;
    size_t integration_target_count;
    size_t reference_profile_count;
    size_t hardware_lane_count;
    size_t formal_object_count;
    size_t workflow_count;
    size_t acceptance_gate_count;
    size_t template_asset_count;
    size_t stage_deliverable_count;
    size_t external_bridge_count;
    size_t promotion_track_count;
    size_t module_relation_count;
    size_t public_example_count;
    size_t acceptance_case_count;
    size_t acceptance_baseline_observation_count;
    size_t workspace_entry_count;
} hala_quantum_foundation_packet_t;

typedef struct {
    const char* object_id;
    hala_quantum_asset_kind_t asset_kind;
    uint32_t storage_mask;
    const char* display_name;
    const char* asset_path;
    hala_quantum_commitment_t commitment;
    const char* workflow_ids_csv;
    const char* integration_targets_csv;
    const char* diagnostic_tags_csv;
    const char* compare_anchor;
    const char* archive_scope;
    const char* trace_anchor;
} hala_quantum_workspace_asset_t;

typedef struct {
    const char* asset_id;
    hala_quantum_asset_kind_t asset_kind;
    hala_quantum_storage_kind_t storage_kind;
    hala_quantum_encoding_kind_t encoding;
    hala_quantum_interop_format_t source_format;
    hala_quantum_interop_format_t target_format;
    hala_quantum_unit_kind_t unit_kind;
    hala_scalar_type_t scalar_type;
    hala_quantum_version_t payload_version;
    const char* display_name;
    const char* workspace_path;
    const char* scenario;
    const char* workflow_ids_csv;
    const char* source_id;
    const char* source_kind;
    const char* compare_anchor;
    const char* archive_scope_csv;
    const char* diagnostic_tags_csv;
    const char* trace_anchor_csv;
    int32_t public_sample;
    const char* integration_targets_csv;
    const char* object_family;
    const char* object_role;
} hala_quantum_workspace_artifact_t;

typedef struct {
    const char* left_asset_id;
    const char* right_asset_id;
    hala_quantum_asset_kind_t left_asset_kind;
    hala_quantum_asset_kind_t right_asset_kind;
    hala_quantum_storage_kind_t left_storage_kind;
    hala_quantum_storage_kind_t right_storage_kind;
    hala_quantum_encoding_kind_t left_encoding;
    hala_quantum_encoding_kind_t right_encoding;
    hala_quantum_interop_format_t left_source_format;
    hala_quantum_interop_format_t right_source_format;
    hala_quantum_interop_format_t left_target_format;
    hala_quantum_interop_format_t right_target_format;
    hala_quantum_unit_kind_t left_unit_kind;
    hala_quantum_unit_kind_t right_unit_kind;
    hala_scalar_type_t left_scalar_type;
    hala_scalar_type_t right_scalar_type;
    hala_quantum_version_t left_payload_version;
    hala_quantum_version_t right_payload_version;
    size_t shared_workflow_count;
    size_t difference_count;
    int32_t comparable;
    int32_t same_asset_kind;
    int32_t same_storage_kind;
    int32_t same_encoding;
    int32_t same_source_format;
    int32_t same_target_format;
    int32_t same_unit_kind;
    int32_t same_scalar_type;
    int32_t same_payload_version;
    int32_t same_scenario;
    int32_t same_source_kind;
    int32_t same_workflow_ids;
    int32_t same_compare_anchor;
    int32_t same_archive_scope;
    int32_t same_diagnostic_tags;
    int32_t same_trace_anchor;
    int32_t same_public_sample;
} hala_quantum_workspace_artifact_compare_report_t;

typedef struct {
    const char* object_id;
    hala_quantum_asset_kind_t asset_kind;
    uint32_t storage_mask;
    const char* display_name;
    const char* workflow_ids_csv;
    const char* asset_path;
    const char* version_tag;
    hala_quantum_commitment_t commitment;
    const char* integration_targets_csv;
    const char* archive_scope;
    const char* trace_anchor;
} hala_quantum_archive_record_t;

typedef struct {
    const char* metric_id;
    double value;
    const char* evidence_asset;
} hala_quantum_metric_observation_t;

typedef struct {
    const char* gate_id;
    hala_quantum_gate_dimension_t dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    double observed_value;
    const char* unit;
    const char* evidence_assets_csv;
    const char* diagnostic_tag;
    int32_t passed;
} hala_quantum_gate_evaluation_t;

typedef struct {
    const char* packet_id;
    hala_quantum_stage_t stage;
    int32_t gate_count;
    int32_t passed_gate_count;
    int32_t failed_gate_count;
    int32_t all_passed;
    double pass_ratio;
} hala_quantum_acceptance_report_t;

typedef struct {
    size_t function_count;
    size_t performance_count;
    size_t diagnostic_count;
    size_t documentation_count;
    size_t template_count;
    size_t public_sample_count;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
} hala_quantum_delivery_coverage_t;

typedef struct {
    hala_quantum_stage_t stage;
    const char* focus;
} hala_quantum_phase_progression_step_t;

typedef struct {
    const char* packet_id;
    hala_quantum_stage_t stage;
    int32_t ready;
    int32_t acceptance_all_passed;
    size_t function_count;
    size_t performance_count;
    size_t diagnostic_count;
    size_t documentation_count;
    size_t template_count;
    size_t public_sample_count;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
    size_t frozen_object_count;
    size_t workflow_count;
    size_t stage_deliverable_count;
    size_t acceptance_case_count;
    size_t public_example_count;
    size_t workspace_asset_count;
    size_t archive_record_count;
    size_t promotion_track_count;
    size_t external_bridge_count;
    size_t missing_delivery_category_count;
    size_t missing_required_public_capability_count;
    size_t missing_required_promotion_track_count;
    size_t missing_required_module_relation_count;
    size_t missing_workspace_entry_public_example_count;
    size_t missing_workspace_entry_acceptance_case_count;
    size_t failed_acceptance_gate_count;
    size_t pending_first_usable_promotion_count;
} hala_quantum_freeze_readiness_report_t;

typedef struct {
    const char* packet_id;
    hala_quantum_stage_t current_stage;
    hala_quantum_stage_t target_stage;
    const char* target_stage_focus;
    int32_t ready;
    int32_t foundation_ready;
    int32_t acceptance_all_passed;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
    size_t deliverable_count;
    size_t runtime_alignment_count;
    size_t integration_target_count;
    size_t reference_profile_count;
    size_t hardware_lane_count;
    size_t external_bridge_count;
    size_t pending_promotion_count;
    size_t blocking_bridge_count;
    size_t missing_delivery_category_count;
    size_t blocking_reason_count;
} hala_quantum_first_usable_readiness_report_t;

typedef struct {
    const char* packet_id;
    hala_quantum_stage_t current_stage;
    hala_quantum_stage_t target_stage;
    const char* target_stage_focus;
    int32_t ready;
    int32_t foundation_ready;
    int32_t first_usable_ready;
    int32_t acceptance_all_passed;
    size_t deliverable_count;
    size_t workflow_count;
    size_t module_relation_count;
    size_t integration_target_count;
    size_t workspace_asset_count;
    size_t archive_record_count;
    size_t pending_promotion_count;
    size_t missing_required_module_relation_count;
    size_t blocking_reason_count;
} hala_quantum_cross_module_readiness_report_t;

typedef struct {
    char asset_name[HALA_QUANTUM_NAME_MAX];
    char version[HALA_QUANTUM_NAME_MAX];
    char asset_path[HALA_QUANTUM_FILE_PATH_MAX];
    char digest[HALA_QUANTUM_DIGEST_HEX_MAX];
} hala_quantum_asset_manifest_entry_t;

HALA_EXPORT const char* hala_quantum_asset_kind_name(hala_quantum_asset_kind_t kind);
HALA_EXPORT const char* hala_quantum_storage_kind_name(hala_quantum_storage_kind_t kind);
HALA_EXPORT const char* hala_quantum_encoding_kind_name(hala_quantum_encoding_kind_t kind);
HALA_EXPORT const char* hala_quantum_interop_format_name(hala_quantum_interop_format_t kind);
HALA_EXPORT const char* hala_quantum_unit_kind_name(hala_quantum_unit_kind_t kind);
HALA_EXPORT const char* hala_quantum_noise_channel_name(hala_quantum_noise_channel_t kind);
HALA_EXPORT const char* hala_quantum_stage_name(hala_quantum_stage_t stage);
HALA_EXPORT const char* hala_quantum_commitment_name(hala_quantum_commitment_t commitment);
HALA_EXPORT const char* hala_quantum_gate_dimension_name(hala_quantum_gate_dimension_t dimension);
HALA_EXPORT const hala_quantum_foundation_packet_t* hala_quantum_foundation_packet_get(void);
HALA_EXPORT size_t hala_quantum_asset_count(void);
HALA_EXPORT const char* hala_quantum_asset_name_at(size_t index);
HALA_EXPORT const char* hala_quantum_asset_path(const char* asset_name);
HALA_EXPORT const char* hala_quantum_asset_version(const char* asset_name);
HALA_EXPORT const char* hala_quantum_asset_digest(const char* asset_name);
HALA_EXPORT const hala_quantum_asset_manifest_entry_t* hala_quantum_asset_manifest_entry_get(
    size_t index);
HALA_EXPORT const hala_quantum_asset_manifest_entry_t* hala_quantum_asset_manifest_entry_find(
    const char* asset_name);
HALA_EXPORT size_t hala_quantum_public_capability_count(void);
HALA_EXPORT const char* hala_quantum_public_capability_at(size_t index);
HALA_EXPORT size_t hala_quantum_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_quantum_internal_validation_capability_at(size_t index);
HALA_EXPORT size_t hala_quantum_runtime_alignment_count(void);
HALA_EXPORT const char* hala_quantum_runtime_alignment_at(size_t index);
HALA_EXPORT size_t hala_quantum_integration_target_count(void);
HALA_EXPORT const char* hala_quantum_integration_target_at(size_t index);
HALA_EXPORT size_t hala_quantum_reference_profile_count(void);
HALA_EXPORT const char* hala_quantum_reference_profile_at(size_t index);
HALA_EXPORT size_t hala_quantum_hardware_lane_count(void);
HALA_EXPORT const char* hala_quantum_hardware_lane_at(size_t index);
HALA_EXPORT size_t hala_quantum_formal_object_count(void);
HALA_EXPORT const hala_quantum_formal_object_t* hala_quantum_formal_object_at(size_t index);
HALA_EXPORT const hala_quantum_formal_object_t* hala_quantum_formal_object_find(
    const char* object_id);
HALA_EXPORT hala_status_t hala_quantum_formal_object_format(
    const hala_quantum_formal_object_t* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT size_t hala_quantum_workflow_count(void);
HALA_EXPORT const hala_quantum_workflow_contract_t* hala_quantum_workflow_at(size_t index);
HALA_EXPORT const hala_quantum_workflow_contract_t* hala_quantum_workflow_find(
    const char* workflow_id);
HALA_EXPORT hala_status_t hala_quantum_workflow_contract_format(
    const hala_quantum_workflow_contract_t* workflow,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT size_t hala_quantum_acceptance_gate_contract_count(void);
HALA_EXPORT const hala_quantum_acceptance_gate_contract_t* hala_quantum_acceptance_gate_contract_at(
    size_t index);
HALA_EXPORT size_t hala_quantum_template_asset_count(void);
HALA_EXPORT const hala_quantum_template_asset_t* hala_quantum_template_asset_at(size_t index);
HALA_EXPORT size_t hala_quantum_stage_deliverable_count(void);
HALA_EXPORT const hala_quantum_stage_deliverable_t* hala_quantum_stage_deliverable_at(
    size_t index);
HALA_EXPORT size_t hala_quantum_external_bridge_count(void);
HALA_EXPORT const hala_quantum_external_bridge_t* hala_quantum_external_bridge_at(size_t index);
HALA_EXPORT size_t hala_quantum_promotion_track_count(void);
HALA_EXPORT const hala_quantum_capability_promotion_t* hala_quantum_promotion_track_at(
    size_t index);
HALA_EXPORT const hala_quantum_capability_promotion_t* hala_quantum_promotion_track_find(
    const char* capability_id);
HALA_EXPORT hala_status_t hala_quantum_capability_promotion_format(
    const hala_quantum_capability_promotion_t* promotion,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT size_t hala_quantum_phase_progression_count(void);
HALA_EXPORT const hala_quantum_phase_progression_step_t* hala_quantum_phase_progression_at(
    size_t index);
HALA_EXPORT const hala_quantum_phase_progression_step_t* hala_quantum_phase_progression_find(
    hala_quantum_stage_t stage);
HALA_EXPORT size_t hala_quantum_first_usable_promotion_count(void);
HALA_EXPORT const hala_quantum_capability_promotion_t* hala_quantum_first_usable_promotion_at(
    size_t index);
HALA_EXPORT size_t hala_quantum_first_usable_blocking_bridge_count(void);
HALA_EXPORT const hala_quantum_external_bridge_t* hala_quantum_first_usable_blocking_bridge_at(
    size_t index);
HALA_EXPORT size_t hala_quantum_module_relation_count(void);
HALA_EXPORT const hala_quantum_module_relation_t* hala_quantum_module_relation_at(size_t index);
HALA_EXPORT const hala_quantum_module_relation_t* hala_quantum_module_relation_find(
    const char* relation_id);
HALA_EXPORT hala_status_t hala_quantum_module_relation_format(
    const hala_quantum_module_relation_t* relation,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT size_t hala_quantum_public_example_count(void);
HALA_EXPORT const hala_quantum_public_example_t* hala_quantum_public_example_at(size_t index);
HALA_EXPORT const hala_quantum_public_example_t* hala_quantum_public_example_find(
    const char* example_id);
HALA_EXPORT size_t hala_quantum_public_example_workflow_count(const char* workflow_id);
HALA_EXPORT const hala_quantum_public_example_t* hala_quantum_public_example_workflow_at(
    const char* workflow_id,
    size_t index);
HALA_EXPORT size_t hala_quantum_acceptance_case_count(void);
HALA_EXPORT const hala_quantum_acceptance_case_t* hala_quantum_acceptance_case_at(size_t index);
HALA_EXPORT const hala_quantum_acceptance_case_t* hala_quantum_acceptance_case_find(
    const char* case_id);
HALA_EXPORT size_t hala_quantum_acceptance_case_workflow_count(const char* workflow_id);
HALA_EXPORT const hala_quantum_acceptance_case_t* hala_quantum_acceptance_case_workflow_at(
    const char* workflow_id,
    size_t index);
HALA_EXPORT const hala_quantum_workspace_entry_t* hala_quantum_workspace_entry_get(void);
HALA_EXPORT size_t hala_quantum_acceptance_baseline_observation_count(void);
HALA_EXPORT const hala_quantum_metric_observation_t* hala_quantum_acceptance_baseline_observation_at(
    size_t index);
HALA_EXPORT const hala_quantum_metric_observation_t* hala_quantum_acceptance_baseline_observation_find(
    const char* metric_id);
HALA_EXPORT size_t hala_quantum_archive_record_count(void);
HALA_EXPORT hala_status_t hala_quantum_archive_record_get(size_t index,
                                                          hala_quantum_archive_record_t* record);
HALA_EXPORT hala_status_t hala_quantum_archive_record_lookup(const char* object_id,
                                                             hala_quantum_archive_record_t* record);
HALA_EXPORT hala_status_t hala_quantum_archive_record_format(
    const hala_quantum_archive_record_t* record,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT size_t hala_quantum_workspace_asset_count(void);
HALA_EXPORT hala_status_t hala_quantum_workspace_asset_get(size_t index,
                                                           hala_quantum_workspace_asset_t* asset);
HALA_EXPORT hala_status_t hala_quantum_workspace_asset_lookup(const char* object_id,
                                                              hala_quantum_workspace_asset_t* asset);
HALA_EXPORT hala_status_t hala_quantum_workflow_asset_count(const char* workflow_id,
                                                            size_t* count);
HALA_EXPORT hala_status_t hala_quantum_workflow_asset_get(const char* workflow_id,
                                                          size_t index,
                                                          hala_quantum_workspace_asset_t* asset);
HALA_EXPORT hala_status_t hala_quantum_integration_target_asset_count(
    const char* integration_target,
    size_t* count);
HALA_EXPORT hala_status_t hala_quantum_integration_target_asset_get(
    const char* integration_target,
    size_t index,
    hala_quantum_workspace_asset_t* asset);
HALA_EXPORT hala_status_t hala_quantum_workspace_asset_format(
    const hala_quantum_workspace_asset_t* asset,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT size_t hala_quantum_workspace_artifact_count(void);
HALA_EXPORT hala_status_t hala_quantum_workspace_artifact_get(
    size_t index,
    hala_quantum_workspace_artifact_t* artifact);
HALA_EXPORT hala_status_t hala_quantum_workspace_artifact_lookup(
    const char* asset_id,
    hala_quantum_workspace_artifact_t* artifact);
HALA_EXPORT hala_status_t hala_quantum_workflow_artifact_count(
    const char* workflow_id,
    size_t* count);
HALA_EXPORT hala_status_t hala_quantum_workflow_artifact_get(
    const char* workflow_id,
    size_t index,
    hala_quantum_workspace_artifact_t* artifact);
HALA_EXPORT hala_status_t hala_quantum_workspace_bundle_artifact_count(
    const char* example_id,
    size_t* count);
HALA_EXPORT hala_status_t hala_quantum_workspace_bundle_artifact_get(
    const char* example_id,
    size_t index,
    hala_quantum_workspace_artifact_t* artifact);
HALA_EXPORT hala_status_t hala_quantum_integration_target_artifact_count(
    const char* integration_target,
    size_t* count);
HALA_EXPORT hala_status_t hala_quantum_integration_target_artifact_get(
    const char* integration_target,
    size_t index,
    hala_quantum_workspace_artifact_t* artifact);
HALA_EXPORT hala_status_t hala_quantum_workspace_artifact_format(
    const hala_quantum_workspace_artifact_t* artifact,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_workspace_artifact_compare(
    const char* left_asset_id,
    const char* right_asset_id,
    hala_quantum_workspace_artifact_compare_report_t* report);
HALA_EXPORT hala_status_t hala_quantum_workspace_artifact_compare_report_format(
    const hala_quantum_workspace_artifact_compare_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_acceptance_gate_evaluate(
    const char* gate_id,
    double observed_value,
    hala_quantum_gate_evaluation_t* evaluation);
HALA_EXPORT hala_status_t hala_quantum_acceptance_report_gate_get(
    const hala_quantum_metric_observation_t* observations,
    size_t observation_count,
    size_t index,
    hala_quantum_gate_evaluation_t* evaluation);
HALA_EXPORT hala_status_t hala_quantum_acceptance_report_evaluate(
    const hala_quantum_metric_observation_t* observations,
    size_t observation_count,
    hala_quantum_acceptance_report_t* report);
HALA_EXPORT hala_status_t hala_quantum_metric_observation_format(
    const hala_quantum_metric_observation_t* observation,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_gate_evaluation_format(
    const hala_quantum_gate_evaluation_t* evaluation,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_acceptance_report_format(
    const hala_quantum_acceptance_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_asset_manifest_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_public_example_catalog_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_workspace_entry_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_workspace_artifacts_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_workflow_artifacts_format_json(
    const char* workflow_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_integration_target_artifacts_format_json(
    const char* integration_target,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_workspace_bundle_artifacts_format_json(
    const char* example_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_archive_records_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_workspace_artifact_compare_reports_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_workflow_artifact_compare_reports_format_json(
    const char* workflow_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_integration_target_artifact_compare_reports_format_json(
    const char* integration_target,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_workspace_bundle_artifact_compare_reports_format_json(
    const char* example_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_acceptance_report_format_json(
    const hala_quantum_acceptance_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_delivery_coverage_get(
    hala_quantum_delivery_coverage_t* coverage);
HALA_EXPORT hala_status_t hala_quantum_delivery_coverage_format(
    const hala_quantum_delivery_coverage_t* coverage,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_delivery_coverage_format_json(
    const hala_quantum_delivery_coverage_t* coverage,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_first_usable_readiness_report_get(
    hala_quantum_first_usable_readiness_report_t* report);
HALA_EXPORT hala_status_t hala_quantum_first_usable_readiness_report_format(
    const hala_quantum_first_usable_readiness_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_first_usable_readiness_report_format_json(
    const hala_quantum_first_usable_readiness_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_cross_module_readiness_report_get(
    hala_quantum_cross_module_readiness_report_t* report);
HALA_EXPORT hala_status_t hala_quantum_cross_module_readiness_report_format(
    const hala_quantum_cross_module_readiness_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_cross_module_readiness_report_format_json(
    const hala_quantum_cross_module_readiness_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_freeze_readiness_report_get(
    hala_quantum_freeze_readiness_report_t* report);
HALA_EXPORT hala_status_t hala_quantum_freeze_readiness_report_format(
    const hala_quantum_freeze_readiness_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_freeze_readiness_report_format_json(
    const hala_quantum_freeze_readiness_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_foundation_packet_format_json(
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_workspace_bundle_format_json(
    const char* example_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);
HALA_EXPORT hala_status_t hala_quantum_archive_workspace(const char* root_path);

HALA_EXPORT hala_quantum_version_t hala_quantum_version_make(uint16_t major,
                                                             uint16_t minor,
                                                             uint16_t patch,
                                                             uint32_t revision);
HALA_EXPORT hala_quantum_acceptance_gate_t hala_quantum_acceptance_gate_default(void);
HALA_EXPORT void hala_quantum_circuit_package_ref_clear(hala_quantum_circuit_package_ref_t* ref);
HALA_EXPORT hala_status_t hala_quantum_metadata_init(hala_quantum_metadata_t* metadata,
                                                     hala_quantum_asset_kind_t asset_kind,
                                                     hala_quantum_storage_kind_t storage_kind,
                                                     const char* asset_id,
                                                     const char* display_name);
HALA_EXPORT void hala_quantum_metadata_touch(hala_quantum_metadata_t* metadata,
                                             const char* version_note);
HALA_EXPORT hala_status_t hala_quantum_metadata_write_header(const hala_quantum_metadata_t* metadata,
                                                             char* buffer,
                                                             int32_t buffer_size,
                                                             int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_metadata_parse_header(const char* header_text,
                                                             hala_quantum_metadata_t* metadata);

HALA_EXPORT hala_status_t hala_quantum_basis_size(int32_t qubit_count,
                                                  int64_t* out_basis_size);
HALA_EXPORT int32_t hala_quantum_stabilizer_word_count(int32_t qubit_count);
HALA_EXPORT const hala_quantum_state_storage_contract_t* hala_quantum_state_storage_contract_get(
    hala_quantum_storage_kind_t storage_kind);
HALA_EXPORT hala_status_t hala_quantum_state_storage_contract_validate_metadata(
    const hala_quantum_metadata_t* metadata,
    hala_quantum_diagnostic_record_t* out_diagnostics);

HALA_EXPORT hala_quantum_state_t* hala_quantum_state_vector_create(const hala_quantum_state_config_t* config,
                                                                   const void* amplitudes,
                                                                   int64_t amplitude_count);
HALA_EXPORT hala_quantum_state_t* hala_quantum_density_matrix_create(const hala_quantum_state_config_t* config,
                                                                     const void* matrix_data,
                                                                     int64_t rows,
                                                                     int64_t cols);
HALA_EXPORT hala_quantum_state_t* hala_quantum_stabilizer_state_create(const hala_quantum_state_config_t* config,
                                                                       int32_t generator_count,
                                                                       const uint64_t* x_words,
                                                                       const uint64_t* z_words,
                                                                       const uint8_t* phases,
                                                                       int32_t word_count_per_generator);
HALA_EXPORT hala_quantum_state_t* hala_quantum_sparse_state_create(const hala_quantum_state_config_t* config,
                                                                   const int64_t* basis_indices,
                                                                   const void* amplitudes,
                                                                   int64_t nnz);
HALA_EXPORT void hala_quantum_state_retain(hala_quantum_state_t* state);
HALA_EXPORT void hala_quantum_state_release(hala_quantum_state_t* state);
HALA_EXPORT hala_status_t hala_quantum_state_get_dense_desc(const hala_quantum_state_t* state,
                                                            hala_dense_desc_t* out_desc);
HALA_EXPORT hala_status_t hala_quantum_state_get_sparse_desc(const hala_quantum_state_t* state,
                                                             hala_sparse_desc_t* out_desc);
HALA_EXPORT hala_status_t hala_quantum_state_validate(const hala_quantum_state_t* state,
                                                      uint32_t validation_flags,
                                                      hala_quantum_state_summary_t* out_summary,
                                                      hala_quantum_diagnostic_record_t* out_diagnostics);

HALA_EXPORT hala_quantum_snapshot_t* hala_quantum_snapshot_create(const hala_quantum_state_t* state,
                                                                  const char* snapshot_id,
                                                                  int64_t circuit_step,
                                                                  int64_t measurement_epoch,
                                                                  const hala_quantum_allocator_t* allocator);
HALA_EXPORT void hala_quantum_snapshot_retain(hala_quantum_snapshot_t* snapshot);
HALA_EXPORT void hala_quantum_snapshot_release(hala_quantum_snapshot_t* snapshot);
HALA_EXPORT hala_status_t hala_quantum_snapshot_bind_circuit_package(
    hala_quantum_snapshot_t* snapshot,
    const hala_quantum_circuit_package_t* package);
HALA_EXPORT hala_status_t hala_quantum_snapshot_write_header(const hala_quantum_snapshot_t* snapshot,
                                                             char* buffer,
                                                             int32_t buffer_size,
                                                             int32_t* written);

HALA_EXPORT hala_quantum_measurement_archive_t* hala_quantum_measurement_archive_create(
    const hala_quantum_measurement_archive_config_t* config);
HALA_EXPORT void hala_quantum_measurement_archive_retain(hala_quantum_measurement_archive_t* archive);
HALA_EXPORT void hala_quantum_measurement_archive_release(hala_quantum_measurement_archive_t* archive);
HALA_EXPORT hala_status_t hala_quantum_measurement_archive_add(hala_quantum_measurement_archive_t* archive,
                                                               uint64_t outcome_bits,
                                                               int64_t shots,
                                                               double expectation);
HALA_EXPORT hala_status_t hala_quantum_measurement_archive_bind_snapshot(
    hala_quantum_measurement_archive_t* archive,
    const hala_quantum_snapshot_t* snapshot,
    const char* basis_tag);
HALA_EXPORT hala_status_t hala_quantum_measurement_archive_finalize(hala_quantum_measurement_archive_t* archive,
                                                                    const hala_quantum_state_t* source_state);
HALA_EXPORT hala_status_t hala_quantum_measurement_archive_write_header(
    const hala_quantum_measurement_archive_t* archive,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_quantum_noise_template_t* hala_quantum_noise_template_create(
    const hala_quantum_noise_template_config_t* config);
HALA_EXPORT void hala_quantum_noise_template_retain(hala_quantum_noise_template_t* noise_template);
HALA_EXPORT void hala_quantum_noise_template_release(hala_quantum_noise_template_t* noise_template);
HALA_EXPORT hala_status_t hala_quantum_noise_template_set_parameter(hala_quantum_noise_template_t* noise_template,
                                                                    int32_t index,
                                                                    const char* name,
                                                                    double value,
                                                                    double min_value,
                                                                    double max_value);
HALA_EXPORT hala_status_t hala_quantum_noise_template_append_diagnostic(
    hala_quantum_noise_template_t* noise_template,
    const char* code,
    hala_status_t status,
    double severity,
    const char* message);
HALA_EXPORT hala_status_t hala_quantum_noise_template_set_bridge_policy(
    hala_quantum_noise_template_t* noise_template,
    const char* bridge_scope,
    const char* replacement_plan,
    const char* exit_condition);
HALA_EXPORT hala_status_t hala_quantum_noise_template_write_header(
    const hala_quantum_noise_template_t* noise_template,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_quantum_variational_record_t* hala_quantum_variational_record_create(
    const hala_quantum_variational_record_config_t* config,
    const double* initial_parameters);
HALA_EXPORT void hala_quantum_variational_record_retain(hala_quantum_variational_record_t* record);
HALA_EXPORT void hala_quantum_variational_record_release(hala_quantum_variational_record_t* record);
HALA_EXPORT hala_status_t hala_quantum_variational_record_append(hala_quantum_variational_record_t* record,
                                                                 double objective,
                                                                 double gradient_norm,
                                                                 const double* parameters,
                                                                 double shot_budget);
HALA_EXPORT hala_status_t hala_quantum_variational_record_bind_snapshot(hala_quantum_variational_record_t* record,
                                                                        const char* snapshot_id);
HALA_EXPORT hala_status_t hala_quantum_variational_record_bind_circuit_package(
    hala_quantum_variational_record_t* record,
    const hala_quantum_circuit_package_t* package,
    const char* optimizer_tag);
HALA_EXPORT hala_status_t hala_quantum_variational_record_bind_measurement_archive(
    hala_quantum_variational_record_t* record,
    const hala_quantum_measurement_archive_t* archive);
HALA_EXPORT hala_status_t hala_quantum_variational_record_write_header(
    const hala_quantum_variational_record_t* record,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

HALA_EXPORT hala_quantum_circuit_package_t* hala_quantum_circuit_package_create(
    const hala_quantum_circuit_package_config_t* config);
HALA_EXPORT void hala_quantum_circuit_package_retain(hala_quantum_circuit_package_t* package);
HALA_EXPORT void hala_quantum_circuit_package_release(hala_quantum_circuit_package_t* package);
HALA_EXPORT hala_status_t hala_quantum_circuit_package_set_entries(
    hala_quantum_circuit_package_t* package,
    const char* workspace_path,
    const char* qasm_entry,
    const char* qir_entry,
    const char* rewrite_chain_id);
HALA_EXPORT hala_status_t hala_quantum_circuit_package_bind_state(
    hala_quantum_circuit_package_t* package,
    hala_quantum_state_t* state);
HALA_EXPORT hala_status_t hala_quantum_circuit_package_bind_noise_template(
    hala_quantum_circuit_package_t* package,
    const hala_quantum_noise_template_t* noise_template);
HALA_EXPORT hala_status_t hala_quantum_circuit_package_bind_measurement_archive(
    hala_quantum_circuit_package_t* package,
    const hala_quantum_measurement_archive_t* archive);
HALA_EXPORT hala_status_t hala_quantum_circuit_package_bind_variational_record(
    hala_quantum_circuit_package_t* package,
    hala_quantum_variational_record_t* record);
HALA_EXPORT hala_status_t hala_quantum_circuit_package_write_header(
    const hala_quantum_circuit_package_t* package,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT size_t hala_quantum_circuit_package_rewrite_trace_count(
    const hala_quantum_circuit_package_t* package);
HALA_EXPORT hala_status_t hala_quantum_circuit_package_rewrite_trace_get(
    const hala_quantum_circuit_package_t* package,
    size_t index,
    hala_quantum_rewrite_stage_trace_t* trace);
HALA_EXPORT hala_status_t hala_quantum_circuit_package_append_rewrite_stage(
    hala_quantum_circuit_package_t* package,
    const char* stage_id,
    const char* note,
    int64_t operation_count_after,
    const hala_quantum_gate_update_report_t* gate_report);
HALA_EXPORT hala_status_t hala_quantum_rewrite_stage_trace_format(
    const hala_quantum_rewrite_stage_trace_t* trace,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_state_apply_dense_gate(
    hala_quantum_state_t* state,
    const int32_t* target_qubits,
    int32_t target_count,
    const void* matrix_data,
    hala_scalar_type_t matrix_scalar_type,
    int64_t matrix_numel,
    const char* rewrite_stage_id,
    hala_quantum_gate_update_report_t* out_report);
HALA_EXPORT hala_status_t hala_quantum_gate_update_report_format(
    const hala_quantum_gate_update_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
HALA_EXPORT hala_status_t hala_quantum_state_apply_noise_template(
    hala_quantum_state_t* state,
    const int32_t* target_qubits,
    int32_t target_count,
    const hala_quantum_noise_template_t* noise_template,
    hala_quantum_noise_propagation_report_t* out_report);
HALA_EXPORT hala_status_t hala_quantum_noise_propagation_report_format(
    const hala_quantum_noise_propagation_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

#ifdef __cplusplus
}
#endif

#endif /* HALA_LEGACY_QUANTUM_STATE_H */
