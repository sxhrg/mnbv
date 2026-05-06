/**
 * hala_signal_object.h - Discrete signal object model for HaLa
 *
 * Defines the four core signal types:
 *   hala_sample_spec_t  - sampling specification
 *   hala_time_axis_t    - time axis descriptor
 *   hala_unit_card_t    - physical unit annotation
 *   hala_signal_t       - top-level signal object
 *
 * C11 compatible. All public API uses HALA_EXPORT with extern "C" linkage.
 */

#pragma once

#ifndef HALA_SIGNAL_OBJECT_H
#define HALA_SIGNAL_OBJECT_H

#include "../include/hala_runtime.h"
#include "../include/hala_dtype.h"
#include "../include/hala_array.h"
#include "../include/hala_memory.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_SIGNAL_OBJECT_SCHEMA_VERSION 1u
#define HALA_SIGNAL_OBJECT_WIRE_VERSION   2u
#define HALA_SIGNAL_OBJECT_VERSION_TAG    "hala.signal.representation.v1"
#define HALA_SIGNAL_FOUNDATION_PACKET     "P1-SIGNAL-FOUNDATION-001"

#define HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE    "signal_link_result_object_pack/discrete_signal_object"
#define HALA_SIGNAL_SPECTRUM_CACHE_PACK_ROUTE   "spectrum_timefreq_cache_pack/discrete_signal_object"
#define HALA_SIGNAL_AUDIO_REGRESSION_PACK_ROUTE "audio_communication_regression_pack/bpsk_frame_baseline"
#define HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE     "regression_samples/signal_acceptance_report"
#define HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE   "performance_profiles/discrete_signal_serialization_baseline"
#define HALA_SIGNAL_FOUNDATION_MANIFEST_ROUTE   "foundation_stage_manifest/discrete_signal_representation"
#define HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE       "desktop_shell.workspace/discrete_signal_workspace_entry"
#define HALA_SIGNAL_TASK_SCHEDULER_ROUTE        "task_scheduler/discrete_signal_workflow_dispatch"
#define HALA_SIGNAL_PROJECT_SPACE_ROUTE         "project_space/discrete_signal_artifact_entry"

/* ═══════════════════════════════════════════════════════════════════
 * Enumerations
 * ═══════════════════════════════════════════════════════════════════ */

/** Signal domain: where the signal lives in transform space */
typedef enum {
    HALA_DOMAIN_TIME        = 0,  /* time-domain samples          */
    HALA_DOMAIN_FREQUENCY   = 1,  /* frequency-domain (DFT/FFT)   */
    HALA_DOMAIN_CEPSTRAL    = 2,  /* cepstral domain              */
    HALA_DOMAIN_WAVELET     = 3,  /* wavelet / time-frequency     */
    HALA_DOMAIN_UNKNOWN     = 255
} hala_signal_domain_t;

/** Channel layout for multi-channel signals */
typedef enum {
    HALA_LAYOUT_MONO        = 0,  /* 1 ch                         */
    HALA_LAYOUT_STEREO      = 1,  /* 2 ch: L, R                   */
    HALA_LAYOUT_2_1         = 2,  /* 3 ch: L, R, LFE              */
    HALA_LAYOUT_QUAD        = 3,  /* 4 ch: FL, FR, BL, BR         */
    HALA_LAYOUT_5_1         = 4,  /* 6 ch surround                */
    HALA_LAYOUT_7_1         = 5,  /* 8 ch surround                */
    HALA_LAYOUT_CUSTOM      = 6,  /* user-defined ordering        */
    HALA_LAYOUT_PLANAR      = 7,  /* non-interleaved (ch-first)   */
    HALA_LAYOUT_INTERLEAVED = 8   /* sample-interleaved           */
} hala_channel_layout_t;

/** Byte order of raw sample data */
typedef enum {
    HALA_ENDIAN_LITTLE = 0,
    HALA_ENDIAN_BIG    = 1,
    HALA_ENDIAN_NATIVE = 2
} hala_endian_t;

/** Time reference base */
typedef enum {
    HALA_TIMEBASE_RELATIVE  = 0,  /* t=0 is start of signal       */
    HALA_TIMEBASE_ABSOLUTE  = 1,  /* t is POSIX epoch seconds     */
    HALA_TIMEBASE_CUSTOM    = 2   /* user-defined epoch           */
} hala_timebase_t;

/** Amplitude unit */
typedef enum {
    HALA_UNIT_AMP_NORMALIZED = 0, /* dimensionless [-1, 1]        */
    HALA_UNIT_AMP_VOLT       = 1, /* Volts                        */
    HALA_UNIT_AMP_PASCAL     = 2, /* Pascals (acoustic pressure)  */
    HALA_UNIT_AMP_DB         = 3, /* decibels (power ratio)       */
    HALA_UNIT_AMP_DBFS       = 4, /* dBFS (full-scale reference)  */
    HALA_UNIT_AMP_DBSPL      = 5, /* dB SPL (20 µPa reference)    */
    HALA_UNIT_AMP_AMPERE     = 6, /* Amperes                      */
    HALA_UNIT_AMP_CUSTOM     = 7
} hala_amp_unit_t;

/** Time unit */
typedef enum {
    HALA_UNIT_TIME_SECOND      = 0,
    HALA_UNIT_TIME_MILLISECOND = 1,
    HALA_UNIT_TIME_MICROSECOND = 2,
    HALA_UNIT_TIME_SAMPLE      = 3  /* integer sample index         */
} hala_time_unit_t;

/** Frequency unit */
typedef enum {
    HALA_UNIT_FREQ_HZ    = 0,
    HALA_UNIT_FREQ_KHZ   = 1,
    HALA_UNIT_FREQ_MHZ   = 2,
    HALA_UNIT_FREQ_RADS  = 3  /* radians per second           */
} hala_freq_unit_t;

/* ═══════════════════════════════════════════════════════════════════
 * 1. hala_sample_spec_t  –  Sampling specification
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Complete description of how a signal was sampled.
 * nyquist_freq and sample_period are derived fields; call
 * hala_sample_spec_update() after modifying sample_rate.
 */
typedef struct {
    double               sample_rate;     /* Hz, must be > 0              */
    int32_t              bit_depth;       /* bits per sample (0 = float)  */
    hala_dtype_t         dtype;           /* element data type            */
    int32_t              num_channels;    /* >= 1                         */
    hala_channel_layout_t channel_layout;
    hala_endian_t        endian;

    /* Derived (read-only; set by hala_sample_spec_update) */
    double               nyquist_freq;    /* sample_rate / 2              */
    double               sample_period;  /* 1.0 / sample_rate            */
} hala_sample_spec_t;

/** Recompute derived fields after changing sample_rate. */
HALA_INLINE void hala_sample_spec_update(hala_sample_spec_t* spec) {
    if (spec && spec->sample_rate > 0.0) {
        spec->nyquist_freq  = spec->sample_rate * 0.5;
        spec->sample_period = 1.0 / spec->sample_rate;
    }
}

/** Initialise a spec with sensible defaults (44100 Hz, F32, mono). */
HALA_INLINE void hala_sample_spec_init(hala_sample_spec_t* spec) {
    spec->sample_rate    = 44100.0;
    spec->bit_depth      = 0;
    spec->dtype          = HALA_F32;
    spec->num_channels   = 1;
    spec->channel_layout = HALA_LAYOUT_MONO;
    spec->endian         = HALA_ENDIAN_NATIVE;
    hala_sample_spec_update(spec);
}

/** Return non-zero if the spec is internally consistent. */
HALA_EXPORT int hala_sample_spec_valid(const hala_sample_spec_t* spec);

/** Validate the sampling specification using the shared runtime status model. */
HALA_EXPORT hala_status_t hala_signal_sample_spec_validate(const hala_sample_spec_t* spec);

/* ═══════════════════════════════════════════════════════════════════
 * 2. hala_time_axis_t  –  Time axis descriptor
 * ═══════════════════════════════════════════════════════════════════ */

/** Maximum length of a custom unit label string. */
#define HALA_UNIT_LABEL_MAX 32

/**
 * Describes the temporal extent and reference frame of a signal.
 * For uniformly-sampled signals set nonuniform_timestamps = NULL.
 * For non-uniform sampling, provide an array of num_samples doubles
 * (in seconds relative to start_time) via nonuniform_timestamps.
 */
typedef struct {
    double           start_time;           /* seconds in chosen timebase  */
    double           duration;             /* seconds, >= 0               */
    int64_t          num_samples;          /* total sample count          */
    hala_timebase_t  timebase;
    double           timestamp_precision;  /* smallest resolvable dt (s)  */
    bool             is_nonuniform;        /* true → timestamps array set */

    /**
     * Optional: array of num_samples timestamps (seconds from start_time).
     * Owned externally; hala_signal_t does NOT free this pointer.
     * Set to NULL for uniform sampling.
     */
    const double*    nonuniform_timestamps;
} hala_time_axis_t;

/** Initialise a time axis for uniform sampling starting at t=0. */
HALA_INLINE void hala_time_axis_init(hala_time_axis_t* ax) {
    ax->start_time             = 0.0;
    ax->duration               = 0.0;
    ax->num_samples            = 0;
    ax->timebase               = HALA_TIMEBASE_RELATIVE;
    ax->timestamp_precision    = 1e-9;   /* 1 ns default                 */
    ax->is_nonuniform          = false;
    ax->nonuniform_timestamps  = NULL;
}

/** Compute duration from sample count and sample rate. */
HALA_INLINE void hala_time_axis_set_from_spec(
        hala_time_axis_t*        ax,
        const hala_sample_spec_t* spec,
        int64_t                  num_samples)
{
    ax->num_samples = num_samples;
    if (spec->sample_rate > 0.0)
        ax->duration = (double)num_samples / spec->sample_rate;
}

/** Validate the time axis descriptor using the shared runtime status model. */
HALA_EXPORT hala_status_t hala_signal_time_axis_validate(
    const hala_time_axis_t*   ax,
    const hala_sample_spec_t* spec);

/* ═══════════════════════════════════════════════════════════════════
 * 3. hala_unit_card_t  –  Physical unit annotation
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Annotates the physical meaning of signal amplitude, time, and
 * frequency axes.  custom_amp_label / custom_time_label /
 * custom_freq_label are used when the corresponding unit is
 * HALA_UNIT_*_CUSTOM.
 */
typedef struct {
    hala_amp_unit_t  amp_unit;
    hala_time_unit_t time_unit;
    hala_freq_unit_t freq_unit;

    /* Conversion factors: multiply raw value to get SI unit */
    double           amp_scale;   /* e.g. 1e-3 for mV → V            */
    double           amp_offset;  /* additive offset after scaling    */
    double           time_scale;  /* e.g. 1e-3 for ms → s            */
    double           freq_scale;  /* e.g. 1e3  for kHz → Hz          */

    /* Custom label strings (null-terminated, UTF-8) */
    char             custom_amp_label [HALA_UNIT_LABEL_MAX];
    char             custom_time_label[HALA_UNIT_LABEL_MAX];
    char             custom_freq_label[HALA_UNIT_LABEL_MAX];
} hala_unit_card_t;

/** Initialise a unit card for normalised, relative-time, Hz signal. */
HALA_INLINE void hala_unit_card_init(hala_unit_card_t* uc) {
    uc->amp_unit   = HALA_UNIT_AMP_NORMALIZED;
    uc->time_unit  = HALA_UNIT_TIME_SECOND;
    uc->freq_unit  = HALA_UNIT_FREQ_HZ;
    uc->amp_scale  = 1.0;
    uc->amp_offset = 0.0;
    uc->time_scale = 1.0;
    uc->freq_scale = 1.0;
    uc->custom_amp_label [0] = '\0';
    uc->custom_time_label[0] = '\0';
    uc->custom_freq_label[0] = '\0';
}

/** Validate the physical unit annotation using the shared runtime status model. */
HALA_EXPORT hala_status_t hala_signal_unit_card_validate(const hala_unit_card_t* uc);

HALA_EXPORT hala_unit_card_t hala_unit_card_default(void);
HALA_EXPORT hala_unit_card_t hala_unit_card_create(
    hala_amp_unit_t  amp,
    hala_time_unit_t time_u,
    hala_freq_unit_t freq_u);
HALA_EXPORT double hala_db_to_linear(double db);
HALA_EXPORT double hala_linear_to_db(double linear);
HALA_EXPORT double hala_db_to_power(double db);
HALA_EXPORT double hala_power_to_db(double power);
HALA_EXPORT double hala_dbfs(double value);
HALA_EXPORT double hala_dbspl(double pascal_value);
HALA_EXPORT double hala_unit_convert_amplitude(
    double          value,
    hala_amp_unit_t from,
    hala_amp_unit_t to);
HALA_EXPORT double hala_unit_convert_time(
    double           value,
    hala_time_unit_t from,
    hala_time_unit_t to,
    double           sample_rate);
HALA_EXPORT double hala_unit_convert_freq(
    double           value,
    hala_freq_unit_t from,
    hala_freq_unit_t to);
HALA_EXPORT const char* hala_unit_amp_name(hala_amp_unit_t unit);
HALA_EXPORT const char* hala_unit_time_name(hala_time_unit_t unit);
HALA_EXPORT const char* hala_unit_freq_name(hala_freq_unit_t unit);
HALA_EXPORT hala_amp_unit_t hala_unit_amp_from_string(const char* str);
HALA_EXPORT hala_time_unit_t hala_unit_time_from_string(const char* str);
HALA_EXPORT hala_freq_unit_t hala_unit_freq_from_string(const char* str);

/* ═══════════════════════════════════════════════════════════════════
 * 4. hala_signal_t  –  Top-level signal object
 * ═══════════════════════════════════════════════════════════════════ */

/** Maximum length of the signal name string. */
#define HALA_SIGNAL_NAME_MAX 128

/**
 * The canonical discrete signal object.
 *
 * Layout of data array:
 *   - 1-D signal (single channel): shape = [num_samples]
 *   - Multi-channel interleaved:   shape = [num_samples, num_channels]
 *   - Multi-channel planar:        shape = [num_channels, num_samples]
 *
 * Ownership: hala_signal_t holds one reference to data via
 * hala_array_incref.  Destroying the signal calls hala_array_decref.
 */
typedef struct hala_signal {
    /* ── Core payload ─────────────────────────────────────────── */
    hala_array_t*        data;          /* sample data (owned ref)      */
    hala_sample_spec_t   spec;          /* sampling specification       */
    hala_time_axis_t     time_axis;     /* temporal descriptor          */
    hala_unit_card_t     units;         /* physical unit annotation     */

    /* ── Domain tag ───────────────────────────────────────────── */
    hala_signal_domain_t domain;

    /* ── Metadata ─────────────────────────────────────────────── */
    char                 name[HALA_SIGNAL_NAME_MAX];
    int64_t              created_at;    /* POSIX timestamp (seconds)    */
    uint32_t             version;       /* incremented on each mutation */
    double*              owned_timestamps; /* optional owned copy for nonuniform axes */

    /* ── Reference counting ───────────────────────────────────── */
    int32_t              refcount;      /* atomic; managed by API       */
} hala_signal_t;

HALA_EXPORT uint32_t hala_signal_schema_version(void);
HALA_EXPORT uint32_t hala_signal_wire_version(void);
HALA_EXPORT const char* hala_signal_version_tag(void);
HALA_EXPORT const char* hala_signal_result_object_pack_route(void);
HALA_EXPORT const char* hala_signal_spectrum_cache_pack_route(void);
HALA_EXPORT const char* hala_signal_audio_regression_pack_route(void);
HALA_EXPORT const char* hala_signal_acceptance_report_route(void);
HALA_EXPORT const char* hala_signal_performance_profile_route(void);
HALA_EXPORT const char* hala_signal_foundation_manifest_route(void);
HALA_EXPORT const char* hala_signal_workspace_entry_route(void);
HALA_EXPORT const char* hala_signal_task_scheduler_route(void);
HALA_EXPORT const char* hala_signal_project_space_route(void);
 
#define HALA_SIGNAL_CONTRACT_ID_MAX 96
#define HALA_SIGNAL_CONTRACT_NAME_MAX 128
#define HALA_SIGNAL_CONTRACT_PATH_MAX 160
#define HALA_SIGNAL_CONTRACT_UNIT_MAX 32
#define HALA_SIGNAL_CONTRACT_SCOPE_MAX 3
#define HALA_SIGNAL_CONTRACT_EVIDENCE_MAX 4
#define HALA_SIGNAL_CONTRACT_WORKFLOW_MAX 3
#define HALA_SIGNAL_CONTRACT_OBJECT_MAX 4
#define HALA_SIGNAL_CONTRACT_OUTPUT_MAX 3
#define HALA_SIGNAL_CONTRACT_ALIGNMENT_MAX 4
#define HALA_SIGNAL_CONTRACT_CAPABILITY_REF_MAX 4
#define HALA_SIGNAL_CONTRACT_AUDIENCE_MAX 2
#define HALA_SIGNAL_CONTRACT_EXPORT_MAX 64
#define HALA_SIGNAL_CONTRACT_SECTION_MAX 24
#define HALA_SIGNAL_CONTRACT_SOURCE_FILE_MAX 4
#define HALA_SIGNAL_CONTRACT_ASSET_ROUTE_MAX 12
#define HALA_SIGNAL_CONTRACT_DELIVERY_CATEGORY_MAX 8
#define HALA_SIGNAL_CONTRACT_BLOCKING_REASON_MAX 8
#define HALA_SIGNAL_CONTRACT_RELATIONSHIP_MAX 4
#define HALA_SIGNAL_CONTRACT_SUMMARY_MAX 192
#define HALA_SIGNAL_ACCEPTANCE_SAMPLE_MAX 32

typedef enum {
    HALA_SIGNAL_STAGE_FOUNDATION_FREEZE = 0,
    HALA_SIGNAL_STAGE_FIRST_USABLE = 1,
    HALA_SIGNAL_STAGE_CROSS_MODULE = 2,
    HALA_SIGNAL_STAGE_PERFORMANCE_CLOSURE = 3
} hala_signal_stage_t;

typedef enum {
    HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_SIGNAL_COMMITMENT_INTERNAL_VALIDATION = 1
} hala_signal_commitment_level_t;

typedef enum {
    HALA_SIGNAL_GATE_FUNCTIONAL_COMPLETENESS = 0,
    HALA_SIGNAL_GATE_NUMERICAL_STABILITY = 1,
    HALA_SIGNAL_GATE_PERFORMANCE_CEILING = 2
} hala_signal_gate_dimension_t;

typedef enum {
    HALA_SIGNAL_RELATIONSHIP_DIRECT_WORKFLOW_SERVICE = 0,
    HALA_SIGNAL_RELATIONSHIP_REFERENCE_ONLY = 1,
    HALA_SIGNAL_RELATIONSHIP_SHARED_FOUNDATION_DEPENDENCY = 2
} hala_signal_relationship_type_t;

typedef enum {
    HALA_SIGNAL_DELIVERY_FUNCTIONALITY = 0,
    HALA_SIGNAL_DELIVERY_PERFORMANCE = 1,
    HALA_SIGNAL_DELIVERY_DIAGNOSTICS = 2,
    HALA_SIGNAL_DELIVERY_DOCUMENTATION = 3,
    HALA_SIGNAL_DELIVERY_TEMPLATES = 4,
    HALA_SIGNAL_DELIVERY_PUBLIC_SAMPLES = 5
} hala_signal_delivery_category_t;

typedef enum {
    HALA_SIGNAL_CAPABILITY_FROZEN_PUBLIC = 0,
    HALA_SIGNAL_CAPABILITY_REVIEW_FOR_PUBLIC_MAINLINE = 1,
    HALA_SIGNAL_CAPABILITY_VALIDATION_ONLY_REPLACE_OR_RETIRE = 2
} hala_signal_capability_disposition_t;

typedef enum {
    HALA_SIGNAL_USER_ROLE_CONTRACT_AUTHORING = 0,
    HALA_SIGNAL_USER_ROLE_WORKFLOW_ORIENTED = 1
} hala_signal_user_role_mode_t;

typedef struct {
    char                            object_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char                            display_name[HALA_SIGNAL_CONTRACT_NAME_MAX];
    char                            asset_path[HALA_SIGNAL_CONTRACT_PATH_MAX];
    hala_signal_commitment_level_t  commitment;
    int32_t                         required_workflow_count;
    char                            required_workflows[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t                         integration_target_count;
    char                            integration_targets[HALA_SIGNAL_CONTRACT_SCOPE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
} hala_signal_formal_object_contract_t;

typedef struct {
    char                            workflow_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char                            display_name[HALA_SIGNAL_CONTRACT_NAME_MAX];
    int32_t                         required_object_count;
    char                            required_objects[HALA_SIGNAL_CONTRACT_OBJECT_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t                         output_count;
    char                            outputs[HALA_SIGNAL_CONTRACT_OUTPUT_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    hala_signal_commitment_level_t  commitment;
    char                            reference_profile[HALA_SIGNAL_CONTRACT_ID_MAX];
} hala_signal_workflow_contract_t;

typedef struct {
    char                         gate_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    hala_signal_gate_dimension_t dimension;
    char                         metric_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char                         comparator[4];
    double                       threshold;
    char                         unit[HALA_SIGNAL_CONTRACT_UNIT_MAX];
    int32_t                      evidence_asset_count;
    char                         evidence_assets[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX][HALA_SIGNAL_CONTRACT_PATH_MAX];
} hala_signal_acceptance_gate_contract_t;

typedef struct {
    char      case_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char      scenario[HALA_SIGNAL_CONTRACT_NAME_MAX];
    double    sample_rate;
    int32_t   sample_count;
    double    samples[HALA_SIGNAL_ACCEPTANCE_SAMPLE_MAX];
    int32_t   timestamp_count;
    double    timestamps[HALA_SIGNAL_ACCEPTANCE_SAMPLE_MAX];
    char      domain[HALA_SIGNAL_CONTRACT_UNIT_MAX];
    char      channel_layout[HALA_SIGNAL_CONTRACT_UNIT_MAX];
    int32_t   num_channels;
    char      amplitude_unit[HALA_SIGNAL_CONTRACT_UNIT_MAX];
    char      timebase[HALA_SIGNAL_CONTRACT_UNIT_MAX];
    int32_t   expected_tag_count;
    char      expected_tags[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t   workflow_lane_count;
    char      workflow_lanes[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    double    roundtrip_relative_error_threshold;
    double    time_axis_duration_error_threshold;
    bool      public_case;
} hala_signal_acceptance_case_contract_t;

typedef struct {
    char                            template_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char                            scenario[HALA_SIGNAL_CONTRACT_NAME_MAX];
    char                            workflow_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char                            asset_path[HALA_SIGNAL_CONTRACT_PATH_MAX];
    hala_signal_commitment_level_t  commitment;
    char                            reference_profile[HALA_SIGNAL_CONTRACT_ID_MAX];
} hala_signal_template_asset_contract_t;

typedef struct {
    char                            bridge_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char                            active_bridge[HALA_SIGNAL_CONTRACT_PATH_MAX];
    int32_t                         scope_count;
    char                            scope[HALA_SIGNAL_CONTRACT_SCOPE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    bool                            blocks_first_usable;
    hala_signal_stage_t             replacement_stage;
    char                            replacement_plan[HALA_SIGNAL_CONTRACT_PATH_MAX];
    char                            exit_condition[HALA_SIGNAL_CONTRACT_PATH_MAX];
    hala_signal_commitment_level_t  commitment;
} hala_signal_external_bridge_plan_t;

typedef struct {
    char    contract_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t required_export_count;
    char    required_exports[HALA_SIGNAL_CONTRACT_EXPORT_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t parity_section_count;
    char    parity_sections[HALA_SIGNAL_CONTRACT_SECTION_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t source_contract_file_count;
    char    source_contract_files[HALA_SIGNAL_CONTRACT_SOURCE_FILE_MAX][HALA_SIGNAL_CONTRACT_PATH_MAX];
    bool    rebuild_required_when_missing;
    char    version_tag[HALA_SIGNAL_CONTRACT_ID_MAX];
} hala_signal_native_contract_surface_t;

typedef struct {
    char    report_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    bool    passes;
    int32_t checked_workflow_count;
    char    checked_workflows[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t checked_native_contract_export_count;
    char    checked_native_contract_exports[HALA_SIGNAL_CONTRACT_EXPORT_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t checked_native_parity_section_count;
    char    checked_native_parity_sections[HALA_SIGNAL_CONTRACT_SECTION_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t checked_shared_foundation_alignment_key_count;
    char    checked_shared_foundation_alignment_keys[HALA_SIGNAL_CONTRACT_ALIGNMENT_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t checked_relationship_count;
    char    checked_relationship_ids[HALA_SIGNAL_CONTRACT_RELATIONSHIP_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t checked_reference_profile_count;
    char    checked_reference_profiles[HALA_SIGNAL_CONTRACT_SCOPE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t checked_delivery_category_count;
    char    checked_delivery_categories[HALA_SIGNAL_CONTRACT_DELIVERY_CATEGORY_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t checked_external_bridge_scope_count;
    char    checked_external_bridge_scope[HALA_SIGNAL_CONTRACT_SCOPE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t checked_external_bridge_exit_condition_count;
    char    checked_external_bridge_exit_conditions[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX][HALA_SIGNAL_CONTRACT_PATH_MAX];
    int32_t checked_template_count;
    int32_t required_formal_object_id_count;
    char    required_formal_object_ids[HALA_SIGNAL_CONTRACT_OBJECT_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t required_asset_route_count;
    char    required_asset_routes[HALA_SIGNAL_CONTRACT_ASSET_ROUTE_MAX][HALA_SIGNAL_CONTRACT_PATH_MAX];
    int32_t public_sample_case_id_count;
    char    public_sample_case_ids[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t delivery_count;
    int32_t stage_deliverable_count;
    int32_t reference_profile_count;
    int32_t integration_target_count;
    char    version_tag[HALA_SIGNAL_CONTRACT_ID_MAX];
} hala_signal_foundation_integrity_report_t;

typedef struct {
    char                report_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    hala_signal_stage_t current_stage;
    hala_signal_stage_t target_stage;
    char                target_stage_focus[HALA_SIGNAL_CONTRACT_PATH_MAX];
    char                status[HALA_SIGNAL_CONTRACT_NAME_MAX];
    bool                foundation_integrity_passes;
    bool                acceptance_all_passed;
    int32_t             public_capability_count;
    int32_t             internal_validation_capability_count;
    int32_t             deliverable_count;
    int32_t             integration_target_count;
    int32_t             reference_profile_count;
    int32_t             hardware_evaluation_lane_count;
    int32_t             pending_promotion_capability_id_count;
    char                pending_promotion_capability_ids[HALA_SIGNAL_CONTRACT_CAPABILITY_REF_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t             blocking_bridge_id_count;
    char                blocking_bridge_ids[HALA_SIGNAL_CONTRACT_SCOPE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t             missing_delivery_category_count;
    char                missing_delivery_categories[HALA_SIGNAL_CONTRACT_DELIVERY_CATEGORY_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t             blocking_reason_count;
    char                blocking_reasons[HALA_SIGNAL_CONTRACT_BLOCKING_REASON_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    char                version_tag[HALA_SIGNAL_CONTRACT_ID_MAX];
} hala_signal_first_usable_readiness_report_t;

typedef struct {
    char alignment_key[HALA_SIGNAL_CONTRACT_ID_MAX];
    char alignment_value[HALA_SIGNAL_CONTRACT_PATH_MAX];
} hala_signal_shared_foundation_alignment_t;

typedef struct {
    char                               capability_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char                               display_name[HALA_SIGNAL_CONTRACT_NAME_MAX];
    hala_signal_commitment_level_t     commitment;
    hala_signal_stage_t                current_stage;
    hala_signal_stage_t                mainline_decision_stage;
    hala_signal_capability_disposition_t disposition;
    int32_t                            workflow_count;
    char                               workflows[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t                            evidence_asset_count;
    char                               evidence_assets[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX][HALA_SIGNAL_CONTRACT_PATH_MAX];
    int32_t                            integration_target_count;
    char                               integration_targets[HALA_SIGNAL_CONTRACT_SCOPE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
} hala_signal_capability_contract_t;

typedef struct {
    char                           relationship_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char                           counterpart_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    hala_signal_relationship_type_t relationship_type;
    char                           summary[HALA_SIGNAL_CONTRACT_SUMMARY_MAX];
    int32_t                        evidence_asset_count;
    char                           evidence_assets[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX][HALA_SIGNAL_CONTRACT_PATH_MAX];
} hala_signal_relationship_contract_t;

typedef struct {
    char                           delivery_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    hala_signal_delivery_category_t category;
    hala_signal_commitment_level_t commitment;
    int32_t                        asset_count;
    char                           asset_paths[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX][HALA_SIGNAL_CONTRACT_PATH_MAX];
    int32_t                        acceptance_gate_count;
    char                           acceptance_gates[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    bool                           ready;
    char                           summary[HALA_SIGNAL_CONTRACT_SUMMARY_MAX];
} hala_signal_delivery_contract_t;

typedef struct {
    char                        role_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    char                        display_name[HALA_SIGNAL_CONTRACT_NAME_MAX];
    hala_signal_user_role_mode_t working_mode;
    int32_t                     workflow_count;
    char                        workflows[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t                     capability_count;
    char                        required_capabilities[HALA_SIGNAL_CONTRACT_CAPABILITY_REF_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
    int32_t                     evidence_asset_count;
    char                        evidence_assets[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX][HALA_SIGNAL_CONTRACT_PATH_MAX];
    char                        summary[HALA_SIGNAL_CONTRACT_SUMMARY_MAX];
} hala_signal_user_role_contract_t;

typedef struct {
    char                           deliverable_id[HALA_SIGNAL_CONTRACT_ID_MAX];
    hala_signal_delivery_category_t category;
    char                           asset_path[HALA_SIGNAL_CONTRACT_PATH_MAX];
    hala_signal_stage_t            stage;
    hala_signal_commitment_level_t commitment;
    int32_t                        audience_count;
    char                           audience[HALA_SIGNAL_CONTRACT_AUDIENCE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
} hala_signal_stage_deliverable_contract_t;

typedef struct {
    int32_t required_formal_objects;
    int32_t required_workflows;
    int32_t required_asset_routes;
    double  roundtrip_relative_error;
    double  time_axis_duration_error_seconds;
    double  unit_scale_error;
    double  serialization_throughput_mb_s;
    double  metadata_build_ns;
    double  max_serialized_metadata_bytes;
    int32_t hardware_evaluation_lane_count;
    char    hardware_evaluation_lanes[HALA_SIGNAL_CONTRACT_SCOPE_MAX][HALA_SIGNAL_CONTRACT_ID_MAX];
} hala_signal_acceptance_threshold_profile_t;

HALA_EXPORT hala_signal_stage_t hala_signal_foundation_stage(void);
HALA_EXPORT int32_t hala_signal_public_capability_count(void);
HALA_EXPORT const char* hala_signal_public_capability(int32_t index);
HALA_EXPORT int32_t hala_signal_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_signal_internal_validation_capability(int32_t index);
HALA_EXPORT int32_t hala_signal_integration_target_count(void);
HALA_EXPORT const char* hala_signal_integration_target(int32_t index);
HALA_EXPORT int32_t hala_signal_hardware_lane_count(void);
HALA_EXPORT const char* hala_signal_hardware_lane(int32_t index);
HALA_EXPORT int32_t hala_signal_asset_path_count(void);
HALA_EXPORT const char* hala_signal_asset_path(int32_t index);
HALA_EXPORT int32_t hala_signal_reference_profile_count(void);
HALA_EXPORT const char* hala_signal_reference_profile(int32_t index);
HALA_EXPORT int32_t hala_signal_shared_foundation_alignment_count(void);
HALA_EXPORT hala_status_t hala_signal_shared_foundation_alignment_get(
    int32_t                                  index,
    hala_signal_shared_foundation_alignment_t* out_alignment);
HALA_EXPORT int32_t hala_signal_capability_contract_count(void);
HALA_EXPORT hala_status_t hala_signal_capability_contract_get(
    int32_t                             index,
    hala_signal_capability_contract_t* out_contract);
HALA_EXPORT hala_status_t hala_signal_capability_contract_find(
    const char*                         capability_id,
    hala_signal_capability_contract_t* out_contract);
HALA_EXPORT int32_t hala_signal_relationship_contract_count(void);
HALA_EXPORT hala_status_t hala_signal_relationship_contract_get(
    int32_t                               index,
    hala_signal_relationship_contract_t* out_contract);
HALA_EXPORT hala_status_t hala_signal_relationship_contract_find(
    const char*                           relationship_id,
    hala_signal_relationship_contract_t* out_contract);
HALA_EXPORT int32_t hala_signal_delivery_contract_count(void);
HALA_EXPORT hala_status_t hala_signal_delivery_contract_get(
    int32_t                           index,
    hala_signal_delivery_contract_t* out_contract);
HALA_EXPORT hala_status_t hala_signal_delivery_contract_find(
    const char*                       delivery_id,
    hala_signal_delivery_contract_t* out_contract);
HALA_EXPORT int32_t hala_signal_user_role_contract_count(void);
HALA_EXPORT hala_status_t hala_signal_user_role_contract_get(
    int32_t                            index,
    hala_signal_user_role_contract_t* out_contract);
HALA_EXPORT hala_status_t hala_signal_user_role_contract_find(
    const char*                        role_id,
    hala_signal_user_role_contract_t* out_contract);
HALA_EXPORT int32_t hala_signal_formal_object_count(void);
HALA_EXPORT hala_status_t hala_signal_formal_object_get(
    int32_t                              index,
    hala_signal_formal_object_contract_t* out_contract);
HALA_EXPORT int32_t hala_signal_workflow_contract_count(void);
HALA_EXPORT hala_status_t hala_signal_workflow_contract_get(
    int32_t                          index,
    hala_signal_workflow_contract_t* out_contract);
HALA_EXPORT int32_t hala_signal_acceptance_gate_count(void);
HALA_EXPORT hala_status_t hala_signal_acceptance_gate_get(
    int32_t                                 index,
    hala_signal_acceptance_gate_contract_t* out_contract);
HALA_EXPORT int32_t hala_signal_acceptance_case_count(void);
HALA_EXPORT hala_status_t hala_signal_acceptance_case_get(
    int32_t                                 index,
    hala_signal_acceptance_case_contract_t* out_contract);
HALA_EXPORT int32_t hala_signal_template_asset_count(void);
HALA_EXPORT hala_status_t hala_signal_template_asset_get(
    int32_t                               index,
    hala_signal_template_asset_contract_t* out_contract);
HALA_EXPORT int32_t hala_signal_stage_deliverable_count(void);
HALA_EXPORT hala_status_t hala_signal_stage_deliverable_get(
    int32_t                                  index,
    hala_signal_stage_deliverable_contract_t* out_contract);
HALA_EXPORT hala_status_t hala_signal_acceptance_threshold_profile_get(
    hala_signal_acceptance_threshold_profile_t* out_profile);
HALA_EXPORT hala_status_t hala_signal_external_bridge_plan_get(
    hala_signal_external_bridge_plan_t* out_plan);
HALA_EXPORT hala_status_t hala_signal_native_contract_surface_get(
    hala_signal_native_contract_surface_t* out_surface);
HALA_EXPORT hala_status_t hala_signal_foundation_integrity_report_get(
    hala_signal_foundation_integrity_report_t* out_report);
HALA_EXPORT hala_status_t hala_signal_first_usable_readiness_report_get(
    hala_signal_first_usable_readiness_report_t* out_report);
HALA_EXPORT hala_signal_t* hala_signal_acceptance_case_build(int32_t index);
HALA_EXPORT hala_signal_t* hala_signal_acceptance_case_build_by_id(const char* case_id);
/**
 * Load a RIFF/WAVE stream from memory and return it as a native signal object.
 * Supports PCM (8/16/24/32-bit) and IEEE float (32/64-bit) payloads.
 * Multi-channel WAV content is exposed as an interleaved rank-2 signal.
 */
HALA_EXPORT hala_signal_t* hala_signal_load_wav_memory(
    const uint8_t* wav_bytes,
    size_t         wav_size
);
/**
 * Load a RIFF/WAVE stream from a UTF-8 path on disk and return it as a
 * native signal object. On Windows the path is opened through `_wfopen`
 * after UTF-8 to UTF-16 conversion.
 */
HALA_EXPORT hala_signal_t* hala_signal_load_wav_file(const char* path);
/**
 * Generic native stream-loader entry point. The current implementation
 * supports `.wav` / `.wave` files plus the frozen signal sample `.json`
 * assets that carry a single `sample_pack_id`. Returns NULL for unsupported
 * or unrecognized formats.
 */
HALA_EXPORT hala_signal_t* hala_signal_stream_load_file(const char* path);

/* ═══════════════════════════════════════════════════════════════════
 * Lifecycle API
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Allocate and initialise a signal object.
 * The caller must populate spec, time_axis, and units before use,
 * or use one of the convenience constructors below.
 * Returns NULL on allocation failure.
 */
HALA_EXPORT hala_signal_t* hala_signal_create(void);

/**
 * Decrement refcount; free all resources when it reaches zero.
 * Safe to call with NULL.
 */
HALA_EXPORT void hala_signal_destroy(hala_signal_t* sig);

/**
 * Increment reference count.  Returns sig for convenience.
 * Safe to call with NULL (returns NULL).
 */
HALA_EXPORT hala_signal_t* hala_signal_incref(hala_signal_t* sig);

/**
 * Decrement reference count without freeing (use hala_signal_destroy
 * for the final release).  Returns new refcount.
 */
HALA_EXPORT int32_t hala_signal_decref(hala_signal_t* sig);

/**
 * Deep copy: allocates a new signal with independent data storage.
 * Returns NULL on failure.
 */
HALA_EXPORT hala_signal_t* hala_signal_copy(const hala_signal_t* src);

/* ── Convenience constructors ─────────────────────────────────────── */

/**
 * Create a signal from a raw interleaved sample buffer.
 *
 * @param raw_data      pointer to sample data (copied internally)
 * @param num_samples   samples per channel
 * @param spec          sampling specification (num_channels used)
 * @param domain        signal domain tag
 * @return new signal, or NULL on failure
 */
HALA_EXPORT hala_signal_t* hala_signal_from_raw(
    const void*               raw_data,
    int64_t                   num_samples,
    const hala_sample_spec_t* spec,
    hala_signal_domain_t      domain
);

/**
 * Create a signal by taking ownership of (or referencing) an existing
 * hala_array_t.  The signal increments the array's refcount.
 *
 * @param arr     pre-allocated array (1-D or 2-D)
 * @param spec    sampling specification
 * @param domain  signal domain tag
 * @return new signal, or NULL on failure
 */
HALA_EXPORT hala_signal_t* hala_signal_from_array(
    hala_array_t*             arr,
    const hala_sample_spec_t* spec,
    hala_signal_domain_t      domain
);

/**
 * Create a zero-filled signal of given length.
 *
 * @param num_samples  samples per channel
 * @param spec         sampling specification
 * @param domain       signal domain tag
 * @return new signal, or NULL on failure
 */
HALA_EXPORT hala_signal_t* hala_signal_zeros(
    int64_t                   num_samples,
    const hala_sample_spec_t* spec,
    hala_signal_domain_t      domain
);

/* ── Property queries ─────────────────────────────────────────────── */

/** Return total number of samples (all channels combined). */
HALA_EXPORT int64_t hala_signal_total_samples(const hala_signal_t* sig);

/** Return samples per channel. */
HALA_EXPORT int64_t hala_signal_num_samples(const hala_signal_t* sig);

/** Return number of channels. */
HALA_EXPORT int32_t hala_signal_num_channels(const hala_signal_t* sig);

/** Return sample rate in Hz. */
HALA_EXPORT double hala_signal_sample_rate(const hala_signal_t* sig);

/** Return duration in seconds. */
HALA_EXPORT double hala_signal_duration(const hala_signal_t* sig);

/** Return true if the signal carries complex-valued samples. */
HALA_EXPORT bool hala_signal_is_complex(const hala_signal_t* sig);

/** Return true if the signal is multi-channel. */
HALA_EXPORT bool hala_signal_is_multichannel(const hala_signal_t* sig);

/** Return the data type of the underlying array. */
HALA_EXPORT hala_dtype_t hala_signal_dtype(const hala_signal_t* sig);

/* ── Mutation helpers ─────────────────────────────────────────────── */

/**
 * Set the signal name (truncated to HALA_SIGNAL_NAME_MAX-1 chars).
 * Increments version.
 */
HALA_EXPORT hala_status_t hala_signal_set_name(
    hala_signal_t* sig,
    const char*    name
);

/**
 * Replace the underlying data array.
 * Decrefs the old array, increfs the new one.
 * Increments version.
 */
HALA_EXPORT hala_status_t hala_signal_set_data(
    hala_signal_t* sig,
    hala_array_t*  arr
);

/**
 * Mark a signal as uniformly sampled and recompute the frozen time axis
 * archive from the signal's sample count and sampling specification.
 * Clears any owned nonuniform timestamp buffer.
 */
HALA_EXPORT hala_status_t hala_signal_set_uniform_time_axis(
    hala_signal_t*  sig,
    double          start_time,
    hala_timebase_t timebase
);

/**
 * Copy a nonuniform timestamp archive into the signal object.
 *
 * Timestamps are seconds relative to start_time, must be strictly
 * increasing, and count must match hala_signal_num_samples(sig).
 * The copied buffer is owned by hala_signal_t and released through
 * the shared allocator when the signal is destroyed or reset.
 */
HALA_EXPORT hala_status_t hala_signal_set_nonuniform_time_axis(
    hala_signal_t*  sig,
    const double*   timestamps,
    int64_t         count,
    double          start_time,
    double          timestamp_precision,
    hala_timebase_t timebase
);

/* ── Validation ───────────────────────────────────────────────────── */

/**
 * Check internal consistency of the signal object.
 * Returns HALA_OK if valid, or a negative error code describing the
 * first inconsistency found.
 *
 * Checks performed:
 *   - data pointer non-NULL
 *   - spec.sample_rate > 0, spec.num_channels >= 1
 *   - array shape consistent with spec.num_channels
 *   - time_axis.num_samples matches array length
 *   - dtype matches spec.dtype
 */
HALA_EXPORT hala_status_t hala_signal_validate(const hala_signal_t* sig);

/* ── Serialisation interface (declarations only) ──────────────────── */

/**
 * Opaque serialisation context.  Implementations live in
 * hala_signal_io.c / hala_signal_io.h.
 */
typedef struct hala_signal_writer hala_signal_writer_t;
typedef struct hala_signal_reader hala_signal_reader_t;

/**
 * Serialise a signal to a byte buffer.
 * On success *out_buf is set to a hala_alloc'd buffer of *out_size
 * bytes; the caller must hala_free it.
 */
HALA_EXPORT hala_status_t hala_signal_serialize(
    const hala_signal_t* sig,
    uint8_t**            out_buf,
    size_t*              out_size
);

/**
 * Deserialise a signal from a byte buffer produced by
 * hala_signal_serialize.  Returns a new signal (refcount=1) or NULL.
 */
HALA_EXPORT hala_signal_t* hala_signal_deserialize(
    const uint8_t* buf,
    size_t         size
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SIGNAL_OBJECT_H */
