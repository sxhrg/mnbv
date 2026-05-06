#ifndef HALA_SPECTRAL_SIGNAL_BRIDGE_INC
#define HALA_SPECTRAL_SIGNAL_BRIDGE_INC

/*
 * Signal object bridge shim.
 *
 * The current hala_signal target only compiles a narrow slice of the signal
 * sources. Until the dedicated signal object translation unit is wired into
 * this target, keep the object/result-pack ABI surface that the Python bridge
 * needs here so the native stream loader and roundtrip path remain available.
 */

#define HALA_SIGNAL_STATUS(code) ((hala_status_t)(code))

#define HALA_SIGNAL_BRIDGE_SER_MAGIC           0x48414C53u
#define HALA_SIGNAL_BRIDGE_SER_VERSION_CURRENT HALA_SIGNAL_OBJECT_WIRE_VERSION
#define HALA_SIGNAL_BRIDGE_SER_FLAG_NONUNIFORM 0x00000001u

#ifndef HALA_ERR_OOM
#define HALA_ERR_OOM HALA_ERR_ALLOC
#endif

#ifndef HALA_ERR_RANGE
#define HALA_ERR_RANGE HALA_ERR_INVALID_ARG
#endif

typedef struct {
    const char* case_id;
    const char* scenario;
    double sample_rate;
    int64_t sample_count;
    double samples[16];
    int32_t timestamp_count;
    double timestamps[8];
    const char* domain;
    const char* channel_layout;
    int32_t num_channels;
    const char* amplitude_unit;
    const char* timebase;
    int32_t expected_tag_count;
    const char* expected_tags[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX];
    int32_t workflow_lane_count;
    const char* workflow_lanes[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX];
    double roundtrip_relative_error_threshold;
    double time_axis_duration_error_threshold;
    bool public_case;
} s_signal_bridge_acceptance_case_t;

typedef struct {
    uint16_t       format_tag;
    uint16_t       channels;
    uint32_t       sample_rate;
    uint16_t       block_align;
    uint16_t       bits_per_sample;
    uint16_t       valid_bits_per_sample;
    uint32_t       channel_mask;
    const uint8_t* data;
    size_t         data_size;
} s_signal_bridge_wave_format_t;

typedef struct {
    uint8_t* buf;
    size_t   size;
    size_t   pos;
} s_signal_bridge_buffer_writer_t;

typedef struct {
    const uint8_t* buf;
    size_t         size;
    size_t         pos;
} s_signal_bridge_buffer_reader_t;

static const char* s_signal_bridge_public_capabilities[] = {
    "signal_object",
    "sampling_spec_table",
    "time_axis_archive",
    "unit_explanation_card",
    "signal_result_object_pack",
    "signal_spectrum_cache_pack",
    "foundation_stage_deliverables",
    "signal_modeling_workflow_bundle",
    "signal_ingestion_workflow_bundle",
    "signal_algorithm_workflow_bundle",
    "signal_acceptance_suite",
    "signal_acceptance_report",
    "signal_foundation_packet",
    "signal_workspace_entry"
};

static const char* s_signal_bridge_internal_validation_capabilities[] = {
    "matlab_signal_processing_workflow_reference",
    "communications_toolbox_result_interpretation_reference",
    "gnuradio_stream_template_reference",
    "avx2_fir_iir_batch_evaluation",
    "avx512_fft_array_batch_evaluation",
    "cuda_spectrum_radar_batch_evaluation",
    "signal_external_bridge_plan",
    "external_format_bridge_exit_plan"
};

static const char* s_signal_bridge_integration_targets[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space"
};

static const char* s_signal_bridge_hardware_lanes[] = {
    "avx2_fir_iir_batch_evaluation",
    "avx512_fft_array_batch_evaluation",
    "cuda_spectrum_radar_batch_evaluation"
};

static const char* s_signal_bridge_asset_paths[] = {
    "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
    "rsrc/hala-signal/foundation_freeze.json",
    "rsrc/hala-signal/foundation_stage_manifest.json",
    "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
    "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
    "rsrc/hala-signal/regression_samples/sampling_boundary_confirmation.json",
    "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
    "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
    "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
    "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json"
};

static const char* s_signal_bridge_reference_profiles[] = {
    "communications_toolbox_result_interpretation_reference",
    "gnuradio_stream_template_reference",
    "matlab_signal_processing_workflow_reference"
};

static const s_signal_bridge_acceptance_case_t s_signal_bridge_acceptance_cases[] = {
    {
        "signal_teaching_sine_8k",
        "discrete signal representation teaching sample",
        8000.0,
        8,
        { 0.0, 0.7071067811865476, 1.0, 0.7071067811865476, 0.0, -0.7071067811865476, -1.0, -0.7071067811865476 },
        0,
        { 0.0 },
        "time",
        "mono",
        1,
        "normalized",
        "relative",
        3,
        { "time_domain", "uniform_sampling", "teaching_sample", NULL },
        2,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "algorithm_selection_and_chain_configuration",
            NULL
        },
        1e-12,
        0.0,
        true
    },
    {
        "signal_research_multitone_fft",
        "FFT and spectrum analysis research reproduction sample",
        16000.0,
        16,
        {
            0.0, 0.8446231986207332, 0.8535533905932737, 0.19134171618254495,
            0.0, -0.19134171618254484, -0.8535533905932737, -0.8446231986207332,
            -2.4492935982947064e-16, 0.844623198620733, 0.8535533905932738, 0.19134171618254545,
            3.6739403974420594e-16, -0.19134171618254456, -0.8535533905932735, -0.8446231986207333
        },
        0,
        { 0.0 },
        "time",
        "mono",
        1,
        "volt",
        "relative",
        3,
        { "fft_reproduction", "spectrum_cache_entry", "research_sample", NULL },
        2,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "algorithm_selection_and_chain_configuration",
            NULL
        },
        1e-12,
        1e-12,
        true
    },
    {
        "signal_nonuniform_sensor_jitter",
        "sampling boundary confirmation for nonuniform acquisition",
        12000.0,
        8,
        { 0.0, 0.15, 0.29, 0.46, 0.51, 0.44, 0.18, -0.05 },
        8,
        { 0.0, 8.1e-05, 0.000166, 0.000252, 0.000339, 0.000428, 0.000516, 0.000608 },
        "time",
        "mono",
        1,
        "volt",
        "relative",
        3,
        { "sampling_boundary_confirmation", "nonuniform_sampling", "time_axis_archive", NULL },
        1,
        { "signal_object_modeling_and_sampling_boundary_confirmation", NULL, NULL },
        1e-12,
        1e-12,
        false
    },
    {
        "signal_audio_comm_bpsk_burst",
        "audio communication regression pack baseline",
        48000.0,
        16,
        { 1.0, 1.0, -1.0, -1.0, 1.0, 1.0, -1.0, -1.0, -1.0, -1.0, 1.0, 1.0, -1.0, -1.0, 1.0, 1.0 },
        0,
        { 0.0 },
        "time",
        "mono",
        1,
        "normalized",
        "relative",
        3,
        { "audio_comm_regression", "result_object_pack", "stream_loader", NULL },
        2,
        {
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
            NULL
        },
        1e-12,
        0.0,
        true
    }
};

static void s_signal_bridge_copy_text(char* dst, const char* src, size_t cap)
{
    s_strncpy_safe(dst, cap, src);
}

static bool s_signal_bridge_f64_valid(double value)
{
    return std::isfinite(value) != 0;
}

static bool s_signal_bridge_domain_valid(hala_signal_domain_t domain)
{
    return domain == HALA_DOMAIN_TIME ||
           domain == HALA_DOMAIN_FREQUENCY ||
           domain == HALA_DOMAIN_CEPSTRAL ||
           domain == HALA_DOMAIN_WAVELET ||
           domain == HALA_DOMAIN_UNKNOWN;
}

static bool s_signal_bridge_layout_valid(hala_channel_layout_t layout)
{
    return layout >= HALA_LAYOUT_MONO && layout <= HALA_LAYOUT_INTERLEAVED;
}

static bool s_signal_bridge_endian_valid(hala_endian_t endian)
{
    return endian >= HALA_ENDIAN_LITTLE && endian <= HALA_ENDIAN_NATIVE;
}

static bool s_signal_bridge_timebase_valid(hala_timebase_t timebase)
{
    return timebase >= HALA_TIMEBASE_RELATIVE && timebase <= HALA_TIMEBASE_CUSTOM;
}

static bool s_signal_bridge_amp_unit_valid(hala_amp_unit_t unit)
{
    return unit >= HALA_UNIT_AMP_NORMALIZED && unit <= HALA_UNIT_AMP_CUSTOM;
}

static bool s_signal_bridge_time_unit_valid(hala_time_unit_t unit)
{
    return unit >= HALA_UNIT_TIME_SECOND && unit <= HALA_UNIT_TIME_SAMPLE;
}

static bool s_signal_bridge_freq_unit_valid(hala_freq_unit_t unit)
{
    return unit >= HALA_UNIT_FREQ_HZ && unit <= HALA_UNIT_FREQ_RADS;
}

static bool s_signal_bridge_string_terminated(const char* text, size_t cap)
{
    size_t index;

    if (!text) return false;
    for (index = 0; index < cap; ++index) {
        if (text[index] == '\0') return true;
    }
    return false;
}

static bool s_signal_bridge_shape_matches_layout(const hala_signal_t* signal)
{
    if (!signal || !signal->data) return false;
    if (signal->data->ndim == 1) return signal->spec.num_channels == 1;
    if (signal->data->ndim != 2) return false;

    if (signal->spec.channel_layout == HALA_LAYOUT_PLANAR)
        return signal->data->shape[0] == (int64_t)signal->spec.num_channels;
    if (signal->spec.channel_layout == HALA_LAYOUT_INTERLEAVED)
        return signal->data->shape[1] == (int64_t)signal->spec.num_channels;

    return signal->data->shape[0] == (int64_t)signal->spec.num_channels ||
           signal->data->shape[1] == (int64_t)signal->spec.num_channels;
}

static int64_t s_signal_bridge_samples_per_channel(const hala_array_t* arr, int32_t num_channels)
{
    if (!arr) return 0;
    if (arr->ndim == 1) return arr->shape[0];
    if (arr->ndim != 2) return 0;

    if (num_channels <= 1) {
        if (arr->shape[0] == 1) return arr->shape[1];
        if (arr->shape[1] == 1) return arr->shape[0];
        return arr->shape[0];
    }
    if (arr->shape[0] == (int64_t)num_channels) return arr->shape[1];
    if (arr->shape[1] == (int64_t)num_channels) return arr->shape[0];
    return 0;
}

static hala_status_t s_signal_bridge_validate_nonuniform_axis(const hala_time_axis_t* axis)
{
    int64_t index;
    double last_value;

    if (!axis) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (!axis->is_nonuniform) {
        return (axis->nonuniform_timestamps == NULL) ? HALA_OK : HALA_SIGNAL_STATUS(HALA_ERR_STATE);
    }
    if (axis->num_samples < 0) return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);
    if (axis->num_samples > 0 && !axis->nonuniform_timestamps) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (axis->num_samples <= 1) return HALA_OK;

    last_value = axis->nonuniform_timestamps[0];
    if (!s_signal_bridge_f64_valid(last_value)) return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);

    for (index = 1; index < axis->num_samples; ++index) {
        double current = axis->nonuniform_timestamps[index];
        if (!s_signal_bridge_f64_valid(current)) return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
        if (current <= last_value) return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
        last_value = current;
    }
    if (axis->duration + axis->timestamp_precision < last_value)
        return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);
    return HALA_OK;
}

static const s_signal_bridge_acceptance_case_t* s_signal_bridge_find_case(
    const char* case_id,
    int32_t*    out_index)
{
    int32_t index;

    if (out_index) *out_index = -1;
    if (!case_id || case_id[0] == '\0') return NULL;

    for (index = 0; index < (int32_t)(sizeof(s_signal_bridge_acceptance_cases) / sizeof(s_signal_bridge_acceptance_cases[0])); ++index) {
        if (std::strcmp(s_signal_bridge_acceptance_cases[index].case_id, case_id) == 0) {
            if (out_index) *out_index = index;
            return &s_signal_bridge_acceptance_cases[index];
        }
    }
    return NULL;
}

HALA_EXPORT hala_status_t hala_signal_sample_spec_validate(const hala_sample_spec_t* spec)
{
    double expected_nyquist;
    double expected_period;

    if (!spec) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (!s_signal_bridge_f64_valid(spec->sample_rate) || spec->sample_rate <= 0.0) return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);
    if (spec->bit_depth < 0) return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);
    if ((int)spec->dtype < 0 || spec->dtype >= HALA_DTYPE_COUNT) return HALA_SIGNAL_STATUS(HALA_ERR_DTYPE);
    if (spec->num_channels < 1) return HALA_SIGNAL_STATUS(HALA_ERR_SHAPE);
    if (!s_signal_bridge_layout_valid(spec->channel_layout)) return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);
    if (!s_signal_bridge_endian_valid(spec->endian)) return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);

    expected_nyquist = spec->sample_rate * 0.5;
    expected_period = 1.0 / spec->sample_rate;
    if (!s_signal_bridge_f64_valid(spec->nyquist_freq) || !s_signal_bridge_f64_valid(spec->sample_period))
        return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
    if (std::fabs(spec->nyquist_freq - expected_nyquist) > 1e-12 * std::fmax(1.0, std::fabs(expected_nyquist)))
        return HALA_SIGNAL_STATUS(HALA_ERR_STATE);
    if (std::fabs(spec->sample_period - expected_period) > 1e-12 * std::fmax(1.0, std::fabs(expected_period)))
        return HALA_SIGNAL_STATUS(HALA_ERR_STATE);
    return HALA_OK;
}

HALA_EXPORT int hala_sample_spec_valid(const hala_sample_spec_t* spec)
{
    return hala_signal_sample_spec_validate(spec) == HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_time_axis_validate(
    const hala_time_axis_t*   axis,
    const hala_sample_spec_t* spec)
{
    hala_status_t status;
    double expected_duration;

    if (!axis || !spec) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    status = hala_signal_sample_spec_validate(spec);
    if (status != HALA_OK) return status;

    if (!s_signal_bridge_f64_valid(axis->start_time) ||
        !s_signal_bridge_f64_valid(axis->duration) ||
        !s_signal_bridge_f64_valid(axis->timestamp_precision))
    {
        return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
    }
    if (axis->num_samples < 0) return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);
    if (!s_signal_bridge_timebase_valid(axis->timebase)) return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);
    if (axis->timestamp_precision < 0.0 || axis->duration < 0.0) return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);

    status = s_signal_bridge_validate_nonuniform_axis(axis);
    if (status != HALA_OK) return status;

    if (!axis->is_nonuniform) {
        expected_duration = (axis->num_samples > 0) ? ((double)axis->num_samples / spec->sample_rate) : 0.0;
        if (std::fabs(axis->duration - expected_duration) >
            std::fmax(axis->timestamp_precision, 1e-12 * std::fmax(1.0, std::fabs(expected_duration))))
        {
            return HALA_SIGNAL_STATUS(HALA_ERR_STATE);
        }
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_unit_card_validate(const hala_unit_card_t* units)
{
    if (!units) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (!s_signal_bridge_amp_unit_valid(units->amp_unit) ||
        !s_signal_bridge_time_unit_valid(units->time_unit) ||
        !s_signal_bridge_freq_unit_valid(units->freq_unit))
    {
        return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);
    }
    if (!s_signal_bridge_f64_valid(units->amp_scale) ||
        !s_signal_bridge_f64_valid(units->amp_offset) ||
        !s_signal_bridge_f64_valid(units->time_scale) ||
        !s_signal_bridge_f64_valid(units->freq_scale))
    {
        return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
    }
    if (!s_signal_bridge_string_terminated(units->custom_amp_label, HALA_UNIT_LABEL_MAX) ||
        !s_signal_bridge_string_terminated(units->custom_time_label, HALA_UNIT_LABEL_MAX) ||
        !s_signal_bridge_string_terminated(units->custom_freq_label, HALA_UNIT_LABEL_MAX))
    {
        return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);
    }
    return HALA_OK;
}

HALA_EXPORT uint32_t hala_signal_schema_version(void)
{
    return HALA_SIGNAL_OBJECT_SCHEMA_VERSION;
}

HALA_EXPORT uint32_t hala_signal_wire_version(void)
{
    return HALA_SIGNAL_OBJECT_WIRE_VERSION;
}

HALA_EXPORT const char* hala_signal_version_tag(void)
{
    return HALA_SIGNAL_OBJECT_VERSION_TAG;
}

HALA_EXPORT const char* hala_signal_result_object_pack_route(void)
{
    return HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE;
}

HALA_EXPORT const char* hala_signal_spectrum_cache_pack_route(void)
{
    return HALA_SIGNAL_SPECTRUM_CACHE_PACK_ROUTE;
}

HALA_EXPORT const char* hala_signal_audio_regression_pack_route(void)
{
    return HALA_SIGNAL_AUDIO_REGRESSION_PACK_ROUTE;
}

HALA_EXPORT const char* hala_signal_acceptance_report_route(void)
{
    return HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE;
}

HALA_EXPORT const char* hala_signal_performance_profile_route(void)
{
    return HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE;
}

HALA_EXPORT const char* hala_signal_foundation_manifest_route(void)
{
    return HALA_SIGNAL_FOUNDATION_MANIFEST_ROUTE;
}

HALA_EXPORT const char* hala_signal_workspace_entry_route(void)
{
    return HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE;
}

HALA_EXPORT hala_signal_stage_t hala_signal_foundation_stage(void)
{
    return HALA_SIGNAL_STAGE_FOUNDATION_FREEZE;
}

HALA_EXPORT int32_t hala_signal_public_capability_count(void)
{
    return (int32_t)(sizeof(s_signal_bridge_public_capabilities) / sizeof(s_signal_bridge_public_capabilities[0]));
}

HALA_EXPORT const char* hala_signal_public_capability(int32_t index)
{
    if (index < 0 || index >= hala_signal_public_capability_count()) return NULL;
    return s_signal_bridge_public_capabilities[index];
}

HALA_EXPORT int32_t hala_signal_internal_validation_capability_count(void)
{
    return (int32_t)(sizeof(s_signal_bridge_internal_validation_capabilities) / sizeof(s_signal_bridge_internal_validation_capabilities[0]));
}

HALA_EXPORT const char* hala_signal_internal_validation_capability(int32_t index)
{
    if (index < 0 || index >= hala_signal_internal_validation_capability_count()) return NULL;
    return s_signal_bridge_internal_validation_capabilities[index];
}

HALA_EXPORT int32_t hala_signal_integration_target_count(void)
{
    return (int32_t)(sizeof(s_signal_bridge_integration_targets) / sizeof(s_signal_bridge_integration_targets[0]));
}

HALA_EXPORT const char* hala_signal_integration_target(int32_t index)
{
    if (index < 0 || index >= hala_signal_integration_target_count()) return NULL;
    return s_signal_bridge_integration_targets[index];
}

HALA_EXPORT int32_t hala_signal_hardware_lane_count(void)
{
    return (int32_t)(sizeof(s_signal_bridge_hardware_lanes) / sizeof(s_signal_bridge_hardware_lanes[0]));
}

HALA_EXPORT const char* hala_signal_hardware_lane(int32_t index)
{
    if (index < 0 || index >= hala_signal_hardware_lane_count()) return NULL;
    return s_signal_bridge_hardware_lanes[index];
}

HALA_EXPORT int32_t hala_signal_asset_path_count(void)
{
    return (int32_t)(sizeof(s_signal_bridge_asset_paths) / sizeof(s_signal_bridge_asset_paths[0]));
}

HALA_EXPORT const char* hala_signal_asset_path(int32_t index)
{
    if (index < 0 || index >= hala_signal_asset_path_count()) return NULL;
    return s_signal_bridge_asset_paths[index];
}

HALA_EXPORT int32_t hala_signal_reference_profile_count(void)
{
    return (int32_t)(sizeof(s_signal_bridge_reference_profiles) / sizeof(s_signal_bridge_reference_profiles[0]));
}

HALA_EXPORT const char* hala_signal_reference_profile(int32_t index)
{
    if (index < 0 || index >= hala_signal_reference_profile_count()) return NULL;
    return s_signal_bridge_reference_profiles[index];
}

HALA_EXPORT hala_status_t hala_signal_acceptance_threshold_profile_get(
    hala_signal_acceptance_threshold_profile_t* out_profile)
{
    int32_t index;

    if (!out_profile) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    std::memset(out_profile, 0, sizeof(*out_profile));
    out_profile->required_formal_objects = 4;
    out_profile->required_workflows = 3;
    out_profile->required_asset_routes = 10;
    out_profile->roundtrip_relative_error = 1e-12;
    out_profile->time_axis_duration_error_seconds = 1e-12;
    out_profile->unit_scale_error = 1e-12;
    out_profile->serialization_throughput_mb_s = 64.0;
    out_profile->metadata_build_ns = 1000000.0;
    out_profile->max_serialized_metadata_bytes = 32768.0;
    out_profile->hardware_evaluation_lane_count = hala_signal_hardware_lane_count();
    for (index = 0; index < out_profile->hardware_evaluation_lane_count && index < HALA_SIGNAL_CONTRACT_SCOPE_MAX; ++index) {
        s_signal_bridge_copy_text(
            out_profile->hardware_evaluation_lanes[index],
            s_signal_bridge_hardware_lanes[index],
            sizeof(out_profile->hardware_evaluation_lanes[index]));
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_external_bridge_plan_get(
    hala_signal_external_bridge_plan_t* out_plan)
{
    if (!out_plan) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    std::memset(out_plan, 0, sizeof(*out_plan));
    s_signal_bridge_copy_text(out_plan->bridge_id, "signal_external_format_bridge", sizeof(out_plan->bridge_id));
    s_signal_bridge_copy_text(out_plan->active_bridge, "matlab mat import bridge for validation assets only", sizeof(out_plan->active_bridge));
    out_plan->scope_count = 1;
    s_signal_bridge_copy_text(out_plan->scope[0], "matlab_mat_bridge", sizeof(out_plan->scope[0]));
    out_plan->replacement_stage = HALA_SIGNAL_STAGE_FIRST_USABLE;
    s_signal_bridge_copy_text(out_plan->replacement_plan, "promote native signal result object and stream loader before first usable capability", sizeof(out_plan->replacement_plan));
    s_signal_bridge_copy_text(out_plan->exit_condition, "all public acceptance assets roundtrip through native signal object packages only", sizeof(out_plan->exit_condition));
    out_plan->commitment = HALA_SIGNAL_COMMITMENT_INTERNAL_VALIDATION;
    return HALA_OK;
}

HALA_EXPORT int32_t hala_signal_acceptance_case_count(void)
{
    return (int32_t)(sizeof(s_signal_bridge_acceptance_cases) / sizeof(s_signal_bridge_acceptance_cases[0]));
}

HALA_EXPORT hala_status_t hala_signal_acceptance_case_get(
    int32_t                                  index,
    hala_signal_acceptance_case_contract_t* out_contract)
{
    int32_t item;
    const s_signal_bridge_acceptance_case_t* entry;

    if (!out_contract) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (index < 0 || index >= hala_signal_acceptance_case_count()) return HALA_SIGNAL_STATUS(HALA_ERR_RANGE);

    entry = &s_signal_bridge_acceptance_cases[index];
    std::memset(out_contract, 0, sizeof(*out_contract));
    s_signal_bridge_copy_text(out_contract->case_id, entry->case_id, sizeof(out_contract->case_id));
    s_signal_bridge_copy_text(out_contract->scenario, entry->scenario, sizeof(out_contract->scenario));
    out_contract->sample_rate = entry->sample_rate;
    out_contract->sample_count = entry->sample_count;
    std::memcpy(out_contract->samples, entry->samples, sizeof(out_contract->samples));
    out_contract->timestamp_count = entry->timestamp_count;
    std::memcpy(out_contract->timestamps, entry->timestamps, sizeof(out_contract->timestamps));
    s_signal_bridge_copy_text(out_contract->domain, entry->domain, sizeof(out_contract->domain));
    s_signal_bridge_copy_text(out_contract->channel_layout, entry->channel_layout, sizeof(out_contract->channel_layout));
    out_contract->num_channels = entry->num_channels;
    s_signal_bridge_copy_text(out_contract->amplitude_unit, entry->amplitude_unit, sizeof(out_contract->amplitude_unit));
    s_signal_bridge_copy_text(out_contract->timebase, entry->timebase, sizeof(out_contract->timebase));
    out_contract->expected_tag_count = entry->expected_tag_count;
    for (item = 0; item < entry->expected_tag_count && item < HALA_SIGNAL_CONTRACT_EVIDENCE_MAX; ++item) {
        s_signal_bridge_copy_text(
            out_contract->expected_tags[item],
            entry->expected_tags[item],
            sizeof(out_contract->expected_tags[item]));
    }
    out_contract->workflow_lane_count = entry->workflow_lane_count;
    for (item = 0; item < entry->workflow_lane_count && item < HALA_SIGNAL_CONTRACT_WORKFLOW_MAX; ++item) {
        s_signal_bridge_copy_text(
            out_contract->workflow_lanes[item],
            entry->workflow_lanes[item],
            sizeof(out_contract->workflow_lanes[item]));
    }
    out_contract->roundtrip_relative_error_threshold = entry->roundtrip_relative_error_threshold;
    out_contract->time_axis_duration_error_threshold = entry->time_axis_duration_error_threshold;
    out_contract->public_case = entry->public_case;
    return HALA_OK;
}

HALA_EXPORT hala_signal_t* hala_signal_create(void)
{
    hala_signal_t* signal = (hala_signal_t*)hala_calloc(1, sizeof(hala_signal_t));
    if (!signal) return NULL;

    hala_sample_spec_init(&signal->spec);
    hala_time_axis_init(&signal->time_axis);
    hala_unit_card_init(&signal->units);

    signal->domain = HALA_DOMAIN_TIME;
    signal->created_at = s_now_posix();
    signal->version = 0;
    signal->refcount = 1;
    signal->data = NULL;
    signal->owned_timestamps = NULL;
    signal->name[0] = '\0';
    return signal;
}

HALA_EXPORT void hala_signal_destroy(hala_signal_t* signal)
{
    if (!signal) return;

    if (HALA_ATOMIC_DEC(&signal->refcount) > 0) return;

    if (signal->data) {
        hala_array_decref(signal->data);
        signal->data = NULL;
    }
    if (signal->owned_timestamps) {
        hala_free(signal->owned_timestamps);
        signal->owned_timestamps = NULL;
    }
    hala_free(signal);
}

HALA_EXPORT hala_signal_t* hala_signal_incref(hala_signal_t* signal)
{
    if (!signal) return NULL;
    HALA_ATOMIC_INC(&signal->refcount);
    return signal;
}

HALA_EXPORT int32_t hala_signal_decref(hala_signal_t* signal)
{
    if (!signal) return 0;
    return (int32_t)HALA_ATOMIC_DEC(&signal->refcount);
}

HALA_EXPORT hala_signal_t* hala_signal_from_raw(
    const void*               raw_data,
    int64_t                   num_samples,
    const hala_sample_spec_t* spec,
    hala_signal_domain_t      domain)
{
    hala_array_t* array = NULL;
    hala_signal_t* signal;

    if (!raw_data || !spec) return NULL;
    if (!hala_sample_spec_valid(spec) || !s_signal_bridge_domain_valid(domain)) return NULL;
    if (num_samples <= 0) return NULL;

    if (spec->num_channels == 1) {
        int64_t shape[1] = { num_samples };
        array = hala_array_from_data(raw_data, 1, shape, spec->dtype);
    } else {
        int64_t shape[2] = { num_samples, (int64_t)spec->num_channels };
        array = hala_array_from_data(raw_data, 2, shape, spec->dtype);
    }
    if (!array) return NULL;

    signal = hala_signal_create();
    if (!signal) {
        hala_array_decref(array);
        return NULL;
    }

    signal->data = array;
    signal->spec = *spec;
    signal->domain = domain;
    hala_sample_spec_update(&signal->spec);
    hala_time_axis_set_from_spec(&signal->time_axis, spec, num_samples);
    signal->time_axis.is_nonuniform = false;
    signal->time_axis.nonuniform_timestamps = NULL;
    return signal;
}

HALA_EXPORT hala_signal_t* hala_signal_from_array(
    hala_array_t*             array,
    const hala_sample_spec_t* spec,
    hala_signal_domain_t      domain)
{
    hala_signal_t shadow;
    int64_t sample_count;
    hala_signal_t* signal;

    if (!array || !spec) return NULL;
    if (!hala_sample_spec_valid(spec) || !s_signal_bridge_domain_valid(domain)) return NULL;
    if (array->ndim < 1 || array->ndim > 2) return NULL;

    std::memset(&shadow, 0, sizeof(shadow));
    shadow.data = array;
    shadow.spec = *spec;
    if (!s_signal_bridge_shape_matches_layout(&shadow)) return NULL;

    sample_count = s_signal_bridge_samples_per_channel(array, spec->num_channels);
    if (sample_count <= 0) return NULL;

    signal = hala_signal_create();
    if (!signal) return NULL;

    hala_array_incref(array);
    signal->data = array;
    signal->spec = *spec;
    signal->domain = domain;
    hala_sample_spec_update(&signal->spec);
    hala_time_axis_set_from_spec(&signal->time_axis, spec, sample_count);
    signal->time_axis.is_nonuniform = false;
    signal->time_axis.nonuniform_timestamps = NULL;
    return signal;
}

HALA_EXPORT hala_status_t hala_signal_validate(const hala_signal_t* signal)
{
    hala_status_t status;
    int64_t expected_samples;

    if (!signal) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (!signal->data) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (!s_signal_bridge_domain_valid(signal->domain)) return HALA_SIGNAL_STATUS(HALA_ERR_INVALID_ARG);
    if (!s_signal_bridge_string_terminated(signal->name, HALA_SIGNAL_NAME_MAX))
        return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);

    status = hala_signal_sample_spec_validate(&signal->spec);
    if (status != HALA_OK) return status;
    status = hala_signal_time_axis_validate(&signal->time_axis, &signal->spec);
    if (status != HALA_OK) return status;
    status = hala_signal_unit_card_validate(&signal->units);
    if (status != HALA_OK) return status;

    if (signal->data->ndim < 1 || signal->data->ndim > 2) return HALA_SIGNAL_STATUS(HALA_ERR_SHAPE);
    if ((int)signal->data->dtype < 0 || signal->data->dtype >= HALA_DTYPE_COUNT) return HALA_SIGNAL_STATUS(HALA_ERR_DTYPE);
    if (!s_signal_bridge_shape_matches_layout(signal)) return HALA_SIGNAL_STATUS(HALA_ERR_SHAPE);

    expected_samples = s_signal_bridge_samples_per_channel(signal->data, signal->spec.num_channels);
    if (expected_samples <= 0 || expected_samples != signal->time_axis.num_samples)
        return HALA_SIGNAL_STATUS(HALA_ERR_STATE);

    if (signal->time_axis.is_nonuniform && signal->owned_timestamps &&
        signal->time_axis.nonuniform_timestamps != signal->owned_timestamps)
    {
        return HALA_SIGNAL_STATUS(HALA_ERR_STATE);
    }
    return HALA_OK;
}

static hala_signal_t* s_signal_bridge_build_case(const s_signal_bridge_acceptance_case_t* entry)
{
    hala_sample_spec_t spec;
    hala_signal_t* signal;

    if (!entry) return NULL;

    hala_sample_spec_init(&spec);
    spec.sample_rate = entry->sample_rate;
    spec.dtype = HALA_F64;
    spec.num_channels = entry->num_channels;
    spec.channel_layout = (entry->num_channels == 1) ? HALA_LAYOUT_MONO : HALA_LAYOUT_INTERLEAVED;
    spec.bit_depth = 0;
    spec.endian = HALA_ENDIAN_NATIVE;
    hala_sample_spec_update(&spec);

    signal = hala_signal_from_raw(entry->samples, entry->sample_count, &spec, HALA_DOMAIN_TIME);
    if (!signal) return NULL;

    s_signal_bridge_copy_text(signal->name, entry->case_id, sizeof(signal->name));
    signal->units.amp_unit = (std::strcmp(entry->amplitude_unit, "volt") == 0)
        ? HALA_UNIT_AMP_VOLT
        : HALA_UNIT_AMP_NORMALIZED;
    signal->time_axis.timebase = HALA_TIMEBASE_RELATIVE;

    if (entry->timestamp_count > 0) {
        size_t bytes = (size_t)entry->timestamp_count * sizeof(double);
        signal->owned_timestamps = (double*)hala_alloc(bytes);
        if (!signal->owned_timestamps) {
            hala_signal_destroy(signal);
            return NULL;
        }
        std::memcpy(signal->owned_timestamps, entry->timestamps, bytes);
        signal->time_axis.is_nonuniform = true;
        signal->time_axis.nonuniform_timestamps = signal->owned_timestamps;
        signal->time_axis.num_samples = entry->sample_count;
        signal->time_axis.duration = entry->timestamps[entry->timestamp_count - 1];
    }

    signal->version = 1;
    if (hala_signal_validate(signal) != HALA_OK) {
        hala_signal_destroy(signal);
        return NULL;
    }
    return signal;
}

HALA_EXPORT hala_signal_t* hala_signal_acceptance_case_build(int32_t index)
{
    if (index < 0 || index >= hala_signal_acceptance_case_count()) return NULL;
    return s_signal_bridge_build_case(&s_signal_bridge_acceptance_cases[index]);
}

HALA_EXPORT hala_signal_t* hala_signal_acceptance_case_build_by_id(const char* case_id)
{
    return s_signal_bridge_build_case(s_signal_bridge_find_case(case_id, NULL));
}

static uint16_t s_signal_bridge_read_u16le(const uint8_t* src)
{
    return (uint16_t)src[0] | ((uint16_t)src[1] << 8);
}

static uint32_t s_signal_bridge_read_u24le(const uint8_t* src)
{
    return (uint32_t)src[0] |
           ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16);
}

static uint32_t s_signal_bridge_read_u32le(const uint8_t* src)
{
    return (uint32_t)src[0] |
           ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) |
           ((uint32_t)src[3] << 24);
}

static uint64_t s_signal_bridge_read_u64le(const uint8_t* src)
{
    return (uint64_t)s_signal_bridge_read_u32le(src) |
           ((uint64_t)s_signal_bridge_read_u32le(src + 4) << 32);
}

static int32_t s_signal_bridge_read_i32le(const uint8_t* src)
{
    return (int32_t)s_signal_bridge_read_u32le(src);
}

static int64_t s_signal_bridge_read_i64le(const uint8_t* src)
{
    return (int64_t)s_signal_bridge_read_u64le(src);
}

static void s_signal_bridge_write_u32le(uint8_t* dst, uint32_t value)
{
    dst[0] = (uint8_t)(value & 0xffu);
    dst[1] = (uint8_t)((value >> 8) & 0xffu);
    dst[2] = (uint8_t)((value >> 16) & 0xffu);
    dst[3] = (uint8_t)((value >> 24) & 0xffu);
}

static void s_signal_bridge_write_i32le(uint8_t* dst, int32_t value)
{
    s_signal_bridge_write_u32le(dst, (uint32_t)value);
}

static void s_signal_bridge_write_i64le(uint8_t* dst, int64_t value)
{
    uint64_t bits = (uint64_t)value;
    s_signal_bridge_write_u32le(dst, (uint32_t)(bits & 0xffffffffu));
    s_signal_bridge_write_u32le(dst + 4, (uint32_t)(bits >> 32));
}

static void s_signal_bridge_write_f64le(uint8_t* dst, double value)
{
    uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    s_signal_bridge_write_i64le(dst, (int64_t)bits);
}

static double s_signal_bridge_read_f64le(const uint8_t* src)
{
    uint64_t bits = s_signal_bridge_read_u64le(src);
    double value = 0.0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

static float s_signal_bridge_read_f32le(const uint8_t* src)
{
    uint32_t bits = s_signal_bridge_read_u32le(src);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

static int32_t s_signal_bridge_sign_extend_32(uint32_t value, int bits)
{
    uint32_t shift = (uint32_t)(32 - bits);
    return (int32_t)(value << shift) >> shift;
}

static int s_signal_bridge_chunk_id_equal(const uint8_t* chunk_id, const char* literal_id)
{
    return chunk_id && literal_id && std::memcmp(chunk_id, literal_id, 4) == 0;
}

static const char* s_signal_bridge_path_basename(const char* path)
{
    const char* base = path;

    if (!path) return NULL;
    while (*path != '\0') {
        if (*path == '/' || *path == '\\') base = path + 1;
        ++path;
    }
    return base;
}

static int s_signal_bridge_ascii_char_equal_ignore_case(char lhs, char rhs)
{
    return std::tolower((unsigned char)lhs) == std::tolower((unsigned char)rhs);
}

static int s_signal_bridge_ascii_suffix_equal_ignore_case(const char* text, const char* suffix)
{
    size_t text_len;
    size_t suffix_len;
    size_t index;

    if (!text || !suffix) return 0;
    text_len = std::strlen(text);
    suffix_len = std::strlen(suffix);
    if (suffix_len > text_len) return 0;

    text += text_len - suffix_len;
    for (index = 0; index < suffix_len; ++index) {
        if (!s_signal_bridge_ascii_char_equal_ignore_case(text[index], suffix[index])) return 0;
    }
    return 1;
}

static int s_signal_bridge_path_is_wav(const char* path)
{
    return s_signal_bridge_ascii_suffix_equal_ignore_case(path, ".wav") ||
           s_signal_bridge_ascii_suffix_equal_ignore_case(path, ".wave");
}

static int s_signal_bridge_path_is_json(const char* path)
{
    return s_signal_bridge_ascii_suffix_equal_ignore_case(path, ".json");
}

#ifdef HALA_WINDOWS
static wchar_t* s_signal_bridge_utf8_to_wide(const char* text)
{
    int needed;
    wchar_t* wide;

    if (!text) return NULL;

    needed = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0);
    if (needed <= 0) return NULL;

    wide = (wchar_t*)hala_alloc((size_t)needed * sizeof(wchar_t));
    if (!wide) return NULL;

    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, wide, needed) <= 0) {
        hala_free(wide);
        return NULL;
    }
    return wide;
}
#endif

static FILE* s_signal_bridge_open_file(const char* filename, const char* mode)
{
#ifdef HALA_WINDOWS
    wchar_t* wide_filename;
    wchar_t* wide_mode;
    FILE* fp = NULL;

    if (!filename || !mode) return NULL;

    wide_filename = s_signal_bridge_utf8_to_wide(filename);
    wide_mode = s_signal_bridge_utf8_to_wide(mode);
    if (wide_filename && wide_mode) {
        fp = _wfopen(wide_filename, wide_mode);
        hala_free(wide_filename);
        hala_free(wide_mode);
        if (fp) return fp;
    } else {
        hala_free(wide_filename);
        hala_free(wide_mode);
    }
#endif
    return (!filename || !mode) ? NULL : std::fopen(filename, mode);
}

static hala_status_t s_signal_bridge_read_file_bytes(const char* path, uint8_t** out_buf, size_t* out_size)
{
    FILE* fp;
    uint8_t* buf;
    size_t got;

    if (!path || !out_buf || !out_size) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);

    *out_buf = NULL;
    *out_size = 0;

    fp = s_signal_bridge_open_file(path, "rb");
    if (!fp) return HALA_SIGNAL_STATUS(HALA_ERR_IO);

#ifdef HALA_WINDOWS
    {
        __int64 file_size = 0;

        if (_fseeki64(fp, 0, SEEK_END) != 0) {
            std::fclose(fp);
            return HALA_SIGNAL_STATUS(HALA_ERR_IO);
        }
        file_size = _ftelli64(fp);
        if (file_size <= 0 || (uint64_t)file_size > (uint64_t)SIZE_MAX) {
            std::fclose(fp);
            return HALA_SIGNAL_STATUS((file_size == 0) ? HALA_ERR_FORMAT : HALA_ERR_IO);
        }
        if (_fseeki64(fp, 0, SEEK_SET) != 0) {
            std::fclose(fp);
            return HALA_SIGNAL_STATUS(HALA_ERR_IO);
        }

        buf = (uint8_t*)hala_alloc((size_t)file_size);
        if (!buf) {
            std::fclose(fp);
            return HALA_SIGNAL_STATUS(HALA_ERR_OOM);
        }
        got = std::fread(buf, 1, (size_t)file_size, fp);
        if (got != (size_t)file_size || std::fclose(fp) != 0) {
            hala_free(buf);
            return HALA_SIGNAL_STATUS(HALA_ERR_IO);
        }

        *out_buf = buf;
        *out_size = (size_t)file_size;
        return HALA_OK;
    }
#else
    {
        long file_size = 0;

        if (std::fseek(fp, 0, SEEK_END) != 0) {
            std::fclose(fp);
            return HALA_SIGNAL_STATUS(HALA_ERR_IO);
        }
        file_size = std::ftell(fp);
        if (file_size <= 0) {
            std::fclose(fp);
            return (file_size == 0) ? HALA_ERR_FORMAT : HALA_ERR_IO;
        }
        if (std::fseek(fp, 0, SEEK_SET) != 0) {
            std::fclose(fp);
            return HALA_SIGNAL_STATUS(HALA_ERR_IO);
        }

        buf = (uint8_t*)hala_alloc((size_t)file_size);
        if (!buf) {
            std::fclose(fp);
            return HALA_SIGNAL_STATUS(HALA_ERR_OOM);
        }
        got = std::fread(buf, 1, (size_t)file_size, fp);
        if (got != (size_t)file_size || std::fclose(fp) != 0) {
            hala_free(buf);
            return HALA_SIGNAL_STATUS(HALA_ERR_IO);
        }

        *out_buf = buf;
        *out_size = (size_t)file_size;
        return HALA_OK;
    }
#endif
}

static size_t s_signal_bridge_json_key_occurrence_count(
    const uint8_t* json_bytes,
    size_t         json_size,
    const char*    key)
{
    char pattern[64];
    size_t key_len;
    size_t pattern_len;
    size_t count = 0;
    size_t pos;

    if (!json_bytes || !key) return 0;

    key_len = std::strlen(key);
    if (key_len == 0 || key_len + 2 >= sizeof(pattern)) return 0;

    pattern[0] = '"';
    std::memcpy(pattern + 1, key, key_len);
    pattern[key_len + 1] = '"';
    pattern_len = key_len + 2;

    for (pos = 0; pos + pattern_len <= json_size; ++pos) {
        if (std::memcmp(json_bytes + pos, pattern, pattern_len) == 0) ++count;
    }
    return count;
}

static int s_signal_bridge_json_has_key(
    const uint8_t* json_bytes,
    size_t         json_size,
    const char*    key)
{
    return s_signal_bridge_json_key_occurrence_count(json_bytes, json_size, key) > 0;
}

static int s_signal_bridge_json_extract_string_field(
    const uint8_t* json_bytes,
    size_t         json_size,
    const char*    key,
    char*          out_value,
    size_t         out_value_size)
{
    char pattern[64];
    size_t key_len;
    size_t pattern_len;
    size_t pos;

    if (!json_bytes || !key || !out_value || out_value_size == 0) return 0;
    out_value[0] = '\0';

    key_len = std::strlen(key);
    if (key_len == 0 || key_len + 2 >= sizeof(pattern)) return 0;

    pattern[0] = '"';
    std::memcpy(pattern + 1, key, key_len);
    pattern[key_len + 1] = '"';
    pattern_len = key_len + 2;

    for (pos = 0; pos + pattern_len <= json_size; ++pos) {
        size_t cursor;
        size_t out_len = 0;

        if (std::memcmp(json_bytes + pos, pattern, pattern_len) != 0) continue;

        cursor = pos + pattern_len;
        while (cursor < json_size &&
               (json_bytes[cursor] == ' ' || json_bytes[cursor] == '\t' ||
                json_bytes[cursor] == '\r' || json_bytes[cursor] == '\n'))
        {
            ++cursor;
        }
        if (cursor >= json_size || json_bytes[cursor] != ':') continue;
        ++cursor;
        while (cursor < json_size &&
               (json_bytes[cursor] == ' ' || json_bytes[cursor] == '\t' ||
                json_bytes[cursor] == '\r' || json_bytes[cursor] == '\n'))
        {
            ++cursor;
        }
        if (cursor >= json_size || json_bytes[cursor] != '"') return 0;
        ++cursor;

        while (cursor < json_size) {
            uint8_t ch = json_bytes[cursor++];
            if (ch == '"') {
                out_value[out_len] = '\0';
                return 1;
            }
            if (ch == '\\') {
                if (cursor >= json_size) return 0;
                ch = json_bytes[cursor++];
                switch (ch) {
                    case '"':
                    case '\\':
                    case '/':
                        break;
                    case 'b':
                        ch = '\b';
                        break;
                    case 'f':
                        ch = '\f';
                        break;
                    case 'n':
                        ch = '\n';
                        break;
                    case 'r':
                        ch = '\r';
                        break;
                    case 't':
                        ch = '\t';
                        break;
                    default:
                        return 0;
                }
            }
            if (out_len + 1 >= out_value_size) return 0;
            out_value[out_len++] = (char)ch;
        }
        return 0;
    }

    return 0;
}

static int s_signal_bridge_json_is_sample_asset(const uint8_t* json_bytes, size_t json_size)
{
    return s_signal_bridge_json_key_occurrence_count(json_bytes, json_size, "sample_pack_id") == 1u &&
           s_signal_bridge_json_has_key(json_bytes, json_size, "signal_summary") &&
           s_signal_bridge_json_has_key(json_bytes, json_size, "formal_object_routes") &&
           s_signal_bridge_json_has_key(json_bytes, json_size, "result_object_pack_route");
}

static hala_status_t s_signal_bridge_wave_parse_format(
    const uint8_t*                wav_bytes,
    size_t                        wav_size,
    s_signal_bridge_wave_format_t* out_fmt)
{
    size_t pos = 12;
    bool format_found = false;
    bool data_found = false;

    if (!wav_bytes || !out_fmt) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    std::memset(out_fmt, 0, sizeof(*out_fmt));

    if (wav_size < 12) return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);
    if (s_signal_bridge_chunk_id_equal(wav_bytes, "RIFX")) return HALA_SIGNAL_STATUS(HALA_ERR_UNSUPPORTED);
    if (!s_signal_bridge_chunk_id_equal(wav_bytes, "RIFF")) return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);
    if (!s_signal_bridge_chunk_id_equal(wav_bytes + 8, "WAVE")) return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);

    while (pos + 8 <= wav_size) {
        const uint8_t* chunk_id = wav_bytes + pos;
        uint32_t chunk_size = s_signal_bridge_read_u32le(wav_bytes + pos + 4);
        size_t chunk_offset = pos + 8;
        uint16_t base_tag;
        uint16_t actual_tag;

        if (chunk_offset > wav_size || (size_t)chunk_size > wav_size - chunk_offset)
            return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);

        if (!format_found && s_signal_bridge_chunk_id_equal(chunk_id, "fmt ")) {
            uint16_t ext_size = 0;
            if (chunk_size < 16u) return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);

            base_tag = s_signal_bridge_read_u16le(wav_bytes + chunk_offset);
            out_fmt->channels = s_signal_bridge_read_u16le(wav_bytes + chunk_offset + 2);
            out_fmt->sample_rate = s_signal_bridge_read_u32le(wav_bytes + chunk_offset + 4);
            out_fmt->block_align = s_signal_bridge_read_u16le(wav_bytes + chunk_offset + 12);
            out_fmt->bits_per_sample = s_signal_bridge_read_u16le(wav_bytes + chunk_offset + 14);
            out_fmt->valid_bits_per_sample = out_fmt->bits_per_sample;
            out_fmt->channel_mask = 0u;
            actual_tag = base_tag;

            if (chunk_size >= 18u) {
                ext_size = s_signal_bridge_read_u16le(wav_bytes + chunk_offset + 16);
            }
            if (base_tag == 0xfffeu) {
                if (chunk_size < 40u || ext_size < 22u) return HALA_SIGNAL_STATUS(HALA_ERR_UNSUPPORTED);
                out_fmt->valid_bits_per_sample = s_signal_bridge_read_u16le(wav_bytes + chunk_offset + 18);
                out_fmt->channel_mask = s_signal_bridge_read_u32le(wav_bytes + chunk_offset + 20);
                actual_tag = s_signal_bridge_read_u16le(wav_bytes + chunk_offset + 24);
            }

            if (out_fmt->channels == 0u || out_fmt->sample_rate == 0u || out_fmt->block_align == 0u)
                return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);
            if ((actual_tag == 1u && out_fmt->bits_per_sample != 8u &&
                 out_fmt->bits_per_sample != 16u && out_fmt->bits_per_sample != 24u &&
                 out_fmt->bits_per_sample != 32u) ||
                (actual_tag == 3u && out_fmt->bits_per_sample != 32u &&
                 out_fmt->bits_per_sample != 64u))
            {
                return HALA_SIGNAL_STATUS(HALA_ERR_UNSUPPORTED);
            }
            out_fmt->format_tag = actual_tag;
            format_found = true;
        } else if (!data_found && s_signal_bridge_chunk_id_equal(chunk_id, "data")) {
            out_fmt->data = wav_bytes + chunk_offset;
            out_fmt->data_size = chunk_size;
            data_found = true;
        }

        pos = chunk_offset + chunk_size;
        if ((chunk_size & 1u) != 0u && pos < wav_size) ++pos;
    }

    if (!format_found || !data_found) return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);
    if (out_fmt->data_size < (size_t)out_fmt->block_align) return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);
    return HALA_OK;
}

static double s_signal_bridge_wave_decode_pcm_sample(
    const s_signal_bridge_wave_format_t* format,
    const uint8_t*                       src)
{
    uint32_t raw = 0u;
    uint16_t sig_bits = format->valid_bits_per_sample ? format->valid_bits_per_sample : format->bits_per_sample;
    int32_t sample_value;
    double scale;

    switch (format->bits_per_sample) {
        case 8u:
            return (((double)src[0]) - 128.0) / 128.0;
        case 16u:
            raw = (uint32_t)s_signal_bridge_read_u16le(src);
            break;
        case 24u:
            raw = s_signal_bridge_read_u24le(src);
            break;
        case 32u:
            raw = s_signal_bridge_read_u32le(src);
            break;
        default:
            return 0.0;
    }

    if (sig_bits == 0u || sig_bits > format->bits_per_sample || sig_bits > 32u)
        sig_bits = format->bits_per_sample;
    sample_value = s_signal_bridge_sign_extend_32(raw, (int)sig_bits);
    scale = (sig_bits <= 1u) ? 1.0 : (double)((uint64_t)1u << (sig_bits - 1u));
    return (double)sample_value / scale;
}

static double s_signal_bridge_wave_decode_sample(
    const s_signal_bridge_wave_format_t* format,
    const uint8_t*                       src)
{
    if (format->format_tag == 1u) return s_signal_bridge_wave_decode_pcm_sample(format, src);
    if (format->bits_per_sample == 32u) return (double)s_signal_bridge_read_f32le(src);
    return s_signal_bridge_read_f64le(src);
}

static hala_channel_layout_t s_signal_bridge_wave_channel_layout(const s_signal_bridge_wave_format_t* format)
{
    return (format && format->channels == 1u) ? HALA_LAYOUT_MONO : HALA_LAYOUT_INTERLEAVED;
}

static hala_signal_t* s_signal_bridge_wave_build_signal(
    const s_signal_bridge_wave_format_t* format,
    const char*                          signal_name)
{
    size_t bytes_per_sample;
    size_t frame_count;
    size_t total_values;
    size_t frame_index;
    size_t channel_index;
    double* samples;
    hala_sample_spec_t spec;
    hala_signal_t* signal;

    if (!format || !format->data || format->channels == 0u) return NULL;

    bytes_per_sample = (size_t)format->bits_per_sample / 8u;
    frame_count = format->data_size / (size_t)format->block_align;
    if (frame_count == 0u || frame_count > (size_t)INT64_MAX) return NULL;
    if (frame_count > SIZE_MAX / (size_t)format->channels) return NULL;

    total_values = frame_count * (size_t)format->channels;
    if (total_values > SIZE_MAX / sizeof(double)) return NULL;

    samples = (double*)hala_alloc(total_values * sizeof(double));
    if (!samples) return NULL;

    for (frame_index = 0; frame_index < frame_count; ++frame_index) {
        const uint8_t* frame_ptr = format->data + frame_index * (size_t)format->block_align;
        for (channel_index = 0; channel_index < (size_t)format->channels; ++channel_index) {
            const uint8_t* sample_ptr = frame_ptr + channel_index * bytes_per_sample;
            samples[frame_index * (size_t)format->channels + channel_index] =
                s_signal_bridge_wave_decode_sample(format, sample_ptr);
        }
    }

    hala_sample_spec_init(&spec);
    spec.sample_rate = (double)format->sample_rate;
    spec.bit_depth = (int32_t)format->bits_per_sample;
    spec.dtype = HALA_F64;
    spec.num_channels = (int32_t)format->channels;
    spec.channel_layout = s_signal_bridge_wave_channel_layout(format);
    spec.endian = HALA_ENDIAN_NATIVE;
    hala_sample_spec_update(&spec);

    signal = hala_signal_from_raw(samples, (int64_t)frame_count, &spec, HALA_DOMAIN_TIME);
    hala_free(samples);
    if (!signal) return NULL;

    hala_unit_card_init(&signal->units);
    if (signal_name && signal_name[0] != '\0') {
        s_signal_bridge_copy_text(signal->name, signal_name, sizeof(signal->name));
    }
    return signal;
}

static hala_signal_t* s_signal_bridge_load_wav_memory_named(
    const uint8_t* wav_bytes,
    size_t         wav_size,
    const char*    signal_name)
{
    s_signal_bridge_wave_format_t format;
    hala_status_t status = s_signal_bridge_wave_parse_format(wav_bytes, wav_size, &format);
    if (status != HALA_OK) return NULL;
    return s_signal_bridge_wave_build_signal(&format, signal_name);
}

static hala_signal_t* s_signal_bridge_load_json_sample_asset_file(const char* path)
{
    uint8_t* signal_bytes = NULL;
    size_t signal_size = 0;
    hala_status_t status;
    char case_id[HALA_SIGNAL_NAME_MAX];
    hala_signal_t* signal;

    if (!path || path[0] == '\0') return NULL;

    status = s_signal_bridge_read_file_bytes(path, &signal_bytes, &signal_size);
    if (status != HALA_OK) return NULL;

    if (!s_signal_bridge_json_is_sample_asset(signal_bytes, signal_size) ||
        !s_signal_bridge_json_extract_string_field(
            signal_bytes,
            signal_size,
            "sample_pack_id",
            case_id,
            sizeof(case_id)))
    {
        hala_free(signal_bytes);
        return NULL;
    }

    signal = hala_signal_acceptance_case_build_by_id(case_id);
    hala_free(signal_bytes);
    return signal;
}

HALA_EXPORT hala_signal_t* hala_signal_load_wav_memory(
    const uint8_t* wav_bytes,
    size_t         wav_size)
{
    return s_signal_bridge_load_wav_memory_named(wav_bytes, wav_size, "wav_stream");
}

HALA_EXPORT hala_signal_t* hala_signal_load_wav_file(const char* path)
{
    uint8_t* wav_bytes = NULL;
    size_t wav_size = 0;
    hala_status_t status;
    const char* signal_name;
    hala_signal_t* signal;

    if (!path || path[0] == '\0') return NULL;

    status = s_signal_bridge_read_file_bytes(path, &wav_bytes, &wav_size);
    if (status != HALA_OK) return NULL;

    signal_name = s_signal_bridge_path_basename(path);
    if (!signal_name || signal_name[0] == '\0') signal_name = "wav_stream";
    signal = s_signal_bridge_load_wav_memory_named(wav_bytes, wav_size, signal_name);
    hala_free(wav_bytes);
    return signal;
}

HALA_EXPORT hala_signal_t* hala_signal_stream_load_file(const char* path)
{
    if (!path || path[0] == '\0') return NULL;
    if (s_signal_bridge_path_is_wav(path)) return hala_signal_load_wav_file(path);
    if (s_signal_bridge_path_is_json(path)) return s_signal_bridge_load_json_sample_asset_file(path);
    return NULL;
}

static hala_status_t s_signal_bridge_writer_put_bytes(
    s_signal_bridge_buffer_writer_t* writer,
    const void*                      src,
    size_t                           bytes)
{
    if (!writer) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (bytes == 0) return HALA_OK;
    if (!src) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (writer->pos > writer->size || bytes > writer->size - writer->pos)
        return HALA_SIGNAL_STATUS(HALA_ERR_OVERFLOW);
    std::memcpy(writer->buf + writer->pos, src, bytes);
    writer->pos += bytes;
    return HALA_OK;
}

static hala_status_t s_signal_bridge_writer_put_u32(s_signal_bridge_buffer_writer_t* writer, uint32_t value)
{
    uint8_t tmp[4];
    s_signal_bridge_write_u32le(tmp, value);
    return s_signal_bridge_writer_put_bytes(writer, tmp, sizeof(tmp));
}

static hala_status_t s_signal_bridge_writer_put_i32(s_signal_bridge_buffer_writer_t* writer, int32_t value)
{
    uint8_t tmp[4];
    s_signal_bridge_write_i32le(tmp, value);
    return s_signal_bridge_writer_put_bytes(writer, tmp, sizeof(tmp));
}

static hala_status_t s_signal_bridge_writer_put_i64(s_signal_bridge_buffer_writer_t* writer, int64_t value)
{
    uint8_t tmp[8];
    s_signal_bridge_write_i64le(tmp, value);
    return s_signal_bridge_writer_put_bytes(writer, tmp, sizeof(tmp));
}

static hala_status_t s_signal_bridge_writer_put_f64(s_signal_bridge_buffer_writer_t* writer, double value)
{
    uint8_t tmp[8];
    s_signal_bridge_write_f64le(tmp, value);
    return s_signal_bridge_writer_put_bytes(writer, tmp, sizeof(tmp));
}

static hala_status_t s_signal_bridge_reader_get_bytes(
    s_signal_bridge_buffer_reader_t* reader,
    void*                            dst,
    size_t                           bytes)
{
    if (!reader) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (bytes == 0) return HALA_OK;
    if (!dst) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    if (reader->pos > reader->size || bytes > reader->size - reader->pos)
        return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);
    std::memcpy(dst, reader->buf + reader->pos, bytes);
    reader->pos += bytes;
    return HALA_OK;
}

static hala_status_t s_signal_bridge_reader_get_u32(
    s_signal_bridge_buffer_reader_t* reader,
    uint32_t*                        value)
{
    uint8_t tmp[4];
    hala_status_t status = s_signal_bridge_reader_get_bytes(reader, tmp, sizeof(tmp));
    if (status != HALA_OK) return status;
    *value = s_signal_bridge_read_u32le(tmp);
    return HALA_OK;
}

static hala_status_t s_signal_bridge_reader_get_i32(
    s_signal_bridge_buffer_reader_t* reader,
    int32_t*                         value)
{
    uint8_t tmp[4];
    hala_status_t status = s_signal_bridge_reader_get_bytes(reader, tmp, sizeof(tmp));
    if (status != HALA_OK) return status;
    *value = s_signal_bridge_read_i32le(tmp);
    return HALA_OK;
}

static hala_status_t s_signal_bridge_reader_get_i64(
    s_signal_bridge_buffer_reader_t* reader,
    int64_t*                         value)
{
    uint8_t tmp[8];
    hala_status_t status = s_signal_bridge_reader_get_bytes(reader, tmp, sizeof(tmp));
    if (status != HALA_OK) return status;
    *value = s_signal_bridge_read_i64le(tmp);
    return HALA_OK;
}

static hala_status_t s_signal_bridge_reader_get_f64(
    s_signal_bridge_buffer_reader_t* reader,
    double*                          value)
{
    uint8_t tmp[8];
    hala_status_t status = s_signal_bridge_reader_get_bytes(reader, tmp, sizeof(tmp));
    if (status != HALA_OK) return status;
    *value = s_signal_bridge_read_f64le(tmp);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_serialize(
    const hala_signal_t* signal,
    uint8_t**            out_buf,
    size_t*              out_size)
{
    hala_status_t status;
    hala_array_t* contiguous;
    s_signal_bridge_buffer_writer_t writer;
    size_t elem_size;
    size_t timestamp_bytes = 0u;
    size_t data_bytes;
    size_t total_size = 0u;
    uint32_t flags;

    if (!signal || !out_buf || !out_size) return HALA_SIGNAL_STATUS(HALA_ERR_NULL_PTR);
    *out_buf = NULL;
    *out_size = 0;

    status = hala_signal_validate(signal);
    if (status != HALA_OK) return status;

    contiguous = hala_array_contiguous(signal->data);
    if (!contiguous) return HALA_SIGNAL_STATUS(HALA_ERR_ALLOC);

    elem_size = hala_dtype_size(signal->data->dtype);
    if (elem_size == 0) {
        if (contiguous != signal->data) hala_array_decref(contiguous);
        return HALA_SIGNAL_STATUS(HALA_ERR_DTYPE);
    }
    if ((size_t)signal->data->size > SIZE_MAX / elem_size) {
        if (contiguous != signal->data) hala_array_decref(contiguous);
        return HALA_SIGNAL_STATUS(HALA_ERR_OVERFLOW);
    }
    data_bytes = (size_t)signal->data->size * elem_size;

    if (signal->time_axis.is_nonuniform && signal->time_axis.num_samples > 0) {
        if ((size_t)signal->time_axis.num_samples > SIZE_MAX / sizeof(double)) {
            if (contiguous != signal->data) hala_array_decref(contiguous);
            return HALA_SIGNAL_STATUS(HALA_ERR_OVERFLOW);
        }
        timestamp_bytes = (size_t)signal->time_axis.num_samples * sizeof(double);
    }

    total_size += 4u + 4u + 4u + 4u;
    total_size += 8u + 8u + 8u;
    total_size += 11u * 4u;
    total_size += 10u * 8u;
    total_size += 8u + 4u + 4u;
    total_size += 8u + 8u;
    total_size += HALA_SIGNAL_NAME_MAX;
    total_size += 3u * HALA_UNIT_LABEL_MAX;
    if (timestamp_bytes > SIZE_MAX - total_size || data_bytes > SIZE_MAX - total_size - timestamp_bytes) {
        if (contiguous != signal->data) hala_array_decref(contiguous);
        return HALA_SIGNAL_STATUS(HALA_ERR_OVERFLOW);
    }
    total_size += timestamp_bytes + data_bytes;

    writer.buf = (uint8_t*)hala_alloc(total_size);
    if (!writer.buf) {
        if (contiguous != signal->data) hala_array_decref(contiguous);
        return HALA_SIGNAL_STATUS(HALA_ERR_ALLOC);
    }
    std::memset(writer.buf, 0, total_size);
    writer.size = total_size;
    writer.pos = 0;

    flags = signal->time_axis.is_nonuniform ? HALA_SIGNAL_BRIDGE_SER_FLAG_NONUNIFORM : 0u;
    status = s_signal_bridge_writer_put_u32(&writer, HALA_SIGNAL_BRIDGE_SER_MAGIC);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_u32(&writer, HALA_SIGNAL_BRIDGE_SER_VERSION_CURRENT);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_u32(&writer, flags);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_u32(&writer, 0u);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i64(&writer, signal->time_axis.num_samples);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i64(&writer, signal->data->size);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i64(&writer, signal->time_axis.num_samples);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, signal->data->ndim);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, signal->spec.num_channels);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, (int32_t)signal->spec.dtype);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, (int32_t)signal->domain);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, signal->spec.bit_depth);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, (int32_t)signal->spec.channel_layout);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, (int32_t)signal->spec.endian);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, (int32_t)signal->time_axis.timebase);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, (int32_t)signal->units.amp_unit);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, (int32_t)signal->units.time_unit);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i32(&writer, (int32_t)signal->units.freq_unit);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->spec.sample_rate);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->spec.nyquist_freq);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->spec.sample_period);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->time_axis.start_time);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->time_axis.duration);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->time_axis.timestamp_precision);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->units.amp_scale);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->units.amp_offset);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->units.time_scale);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_f64(&writer, signal->units.freq_scale);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i64(&writer, signal->created_at);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_u32(&writer, signal->version);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_u32(&writer, 0u);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i64(&writer, signal->data->shape[0]);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_i64(&writer, signal->data->ndim > 1 ? signal->data->shape[1] : 0);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_bytes(&writer, signal->name, HALA_SIGNAL_NAME_MAX);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_bytes(&writer, signal->units.custom_amp_label, HALA_UNIT_LABEL_MAX);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_bytes(&writer, signal->units.custom_time_label, HALA_UNIT_LABEL_MAX);
    if (status == HALA_OK) status = s_signal_bridge_writer_put_bytes(&writer, signal->units.custom_freq_label, HALA_UNIT_LABEL_MAX);
    if (status == HALA_OK && timestamp_bytes > 0u)
        status = s_signal_bridge_writer_put_bytes(&writer, signal->time_axis.nonuniform_timestamps, timestamp_bytes);
    if (status == HALA_OK)
        status = s_signal_bridge_writer_put_bytes(&writer, contiguous->data, data_bytes);

    if (contiguous != signal->data) hala_array_decref(contiguous);
    if (status != HALA_OK || writer.pos != total_size) {
        hala_free(writer.buf);
        return (status != HALA_OK) ? status : HALA_SIGNAL_STATUS(HALA_ERR_INTERNAL);
    }

    *out_buf = writer.buf;
    *out_size = total_size;
    return HALA_OK;
}

HALA_EXPORT hala_signal_t* hala_signal_deserialize(
    const uint8_t* buf,
    size_t         size)
{
    s_signal_bridge_buffer_reader_t reader;
    hala_status_t status;
    uint32_t magic;
    uint32_t version;
    uint32_t flags;
    uint32_t reserved_u32;
    int64_t sample_count;
    int64_t total_samples;
    int64_t axis_num_samples;
    int32_t ndim;
    int32_t num_channels;
    int32_t dtype_i;
    int32_t domain_i;
    int32_t bit_depth;
    int32_t layout_i;
    int32_t endian_i;
    int32_t timebase_i;
    int32_t amp_unit_i;
    int32_t time_unit_i;
    int32_t freq_unit_i;
    double sample_rate;
    double nyquist_freq;
    double sample_period;
    double start_time;
    double duration;
    double timestamp_precision;
    double amp_scale;
    double amp_offset;
    double time_scale;
    double freq_scale;
    int64_t created_at;
    uint32_t signal_version;
    int64_t shape0;
    int64_t shape1;
    char name[HALA_SIGNAL_NAME_MAX];
    char custom_amp[HALA_UNIT_LABEL_MAX];
    char custom_time[HALA_UNIT_LABEL_MAX];
    char custom_freq[HALA_UNIT_LABEL_MAX];
    size_t elem_size;
    size_t timestamp_bytes;
    size_t data_bytes;
    int64_t shape[2];
    hala_array_t* array;
    hala_signal_t* signal;
    hala_sample_spec_t spec;

    if (!buf || size < 8u) return NULL;

    reader.buf = buf;
    reader.size = size;
    reader.pos = 0;

    status = s_signal_bridge_reader_get_u32(&reader, &magic);
    if (status != HALA_OK || magic != HALA_SIGNAL_BRIDGE_SER_MAGIC) return NULL;
    status = s_signal_bridge_reader_get_u32(&reader, &version);
    if (status != HALA_OK || version != HALA_SIGNAL_BRIDGE_SER_VERSION_CURRENT) return NULL;
    status = s_signal_bridge_reader_get_u32(&reader, &flags);
    if (status != HALA_OK || (flags & ~HALA_SIGNAL_BRIDGE_SER_FLAG_NONUNIFORM) != 0u) return NULL;
    status = s_signal_bridge_reader_get_u32(&reader, &reserved_u32);
    if (status != HALA_OK) return NULL;
    (void)reserved_u32;

    status = s_signal_bridge_reader_get_i64(&reader, &sample_count);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i64(&reader, &total_samples);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i64(&reader, &axis_num_samples);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &ndim);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &num_channels);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &dtype_i);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &domain_i);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &bit_depth);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &layout_i);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &endian_i);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &timebase_i);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &amp_unit_i);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &time_unit_i);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i32(&reader, &freq_unit_i);
    if (status != HALA_OK) return NULL;

    status = s_signal_bridge_reader_get_f64(&reader, &sample_rate);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_f64(&reader, &nyquist_freq);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_f64(&reader, &sample_period);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_f64(&reader, &start_time);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_f64(&reader, &duration);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_f64(&reader, &timestamp_precision);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_f64(&reader, &amp_scale);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_f64(&reader, &amp_offset);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_f64(&reader, &time_scale);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_f64(&reader, &freq_scale);
    if (status != HALA_OK) return NULL;

    status = s_signal_bridge_reader_get_i64(&reader, &created_at);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_u32(&reader, &signal_version);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_u32(&reader, &reserved_u32);
    if (status != HALA_OK) return NULL;
    (void)reserved_u32;
    status = s_signal_bridge_reader_get_i64(&reader, &shape0);
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_i64(&reader, &shape1);
    if (status != HALA_OK) return NULL;

    status = s_signal_bridge_reader_get_bytes(&reader, name, sizeof(name));
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_bytes(&reader, custom_amp, sizeof(custom_amp));
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_bytes(&reader, custom_time, sizeof(custom_time));
    if (status != HALA_OK) return NULL;
    status = s_signal_bridge_reader_get_bytes(&reader, custom_freq, sizeof(custom_freq));
    if (status != HALA_OK) return NULL;

    name[HALA_SIGNAL_NAME_MAX - 1] = '\0';
    custom_amp[HALA_UNIT_LABEL_MAX - 1] = '\0';
    custom_time[HALA_UNIT_LABEL_MAX - 1] = '\0';
    custom_freq[HALA_UNIT_LABEL_MAX - 1] = '\0';

    if (sample_count <= 0 || total_samples <= 0 || axis_num_samples != sample_count) return NULL;
    if (num_channels < 1 || bit_depth < 0) return NULL;
    if (ndim < 1 || ndim > 2) return NULL;
    if (shape0 <= 0) return NULL;
    if (ndim == 1) {
        if (shape1 != 0 || shape0 != total_samples) return NULL;
    } else {
        if (shape1 <= 0 || shape0 > INT64_MAX / shape1 || shape0 * shape1 != total_samples) return NULL;
    }
    if ((int)dtype_i < 0 || dtype_i >= HALA_DTYPE_COUNT) return NULL;
    if (!s_signal_bridge_domain_valid((hala_signal_domain_t)domain_i)) return NULL;
    if (!s_signal_bridge_layout_valid((hala_channel_layout_t)layout_i)) return NULL;
    if (!s_signal_bridge_endian_valid((hala_endian_t)endian_i)) return NULL;
    if (!s_signal_bridge_timebase_valid((hala_timebase_t)timebase_i)) return NULL;
    if (!s_signal_bridge_amp_unit_valid((hala_amp_unit_t)amp_unit_i)) return NULL;
    if (!s_signal_bridge_time_unit_valid((hala_time_unit_t)time_unit_i)) return NULL;
    if (!s_signal_bridge_freq_unit_valid((hala_freq_unit_t)freq_unit_i)) return NULL;
    if (!s_signal_bridge_f64_valid(sample_rate) || sample_rate <= 0.0 ||
        !s_signal_bridge_f64_valid(nyquist_freq) || !s_signal_bridge_f64_valid(sample_period) ||
        !s_signal_bridge_f64_valid(start_time) || !s_signal_bridge_f64_valid(duration) ||
        !s_signal_bridge_f64_valid(timestamp_precision) || !s_signal_bridge_f64_valid(amp_scale) ||
        !s_signal_bridge_f64_valid(amp_offset) || !s_signal_bridge_f64_valid(time_scale) ||
        !s_signal_bridge_f64_valid(freq_scale))
    {
        return NULL;
    }

    elem_size = hala_dtype_size((hala_dtype_t)dtype_i);
    if (elem_size == 0) return NULL;
    if ((size_t)total_samples > SIZE_MAX / elem_size) return NULL;
    data_bytes = (size_t)total_samples * elem_size;
    timestamp_bytes = (flags & HALA_SIGNAL_BRIDGE_SER_FLAG_NONUNIFORM)
        ? ((size_t)axis_num_samples * sizeof(double))
        : 0u;
    if (reader.pos > reader.size || timestamp_bytes > reader.size - reader.pos) return NULL;
    if (data_bytes > reader.size - reader.pos - timestamp_bytes) return NULL;

    hala_sample_spec_init(&spec);
    spec.sample_rate = sample_rate;
    spec.bit_depth = bit_depth;
    spec.dtype = (hala_dtype_t)dtype_i;
    spec.num_channels = num_channels;
    spec.channel_layout = (hala_channel_layout_t)layout_i;
    spec.endian = (hala_endian_t)endian_i;
    spec.nyquist_freq = nyquist_freq;
    spec.sample_period = sample_period;
    status = hala_signal_sample_spec_validate(&spec);
    if (status != HALA_OK) return NULL;

    shape[0] = shape0;
    if (ndim == 2) shape[1] = shape1;
    array = hala_array_from_data(reader.buf + reader.pos + timestamp_bytes, ndim, shape, spec.dtype);
    if (!array) return NULL;

    signal = hala_signal_create();
    if (!signal) {
        hala_array_decref(array);
        return NULL;
    }

    signal->data = array;
    signal->spec = spec;
    signal->domain = (hala_signal_domain_t)domain_i;
    s_signal_bridge_copy_text(signal->name, name, HALA_SIGNAL_NAME_MAX);
    signal->created_at = created_at;
    signal->version = signal_version;
    signal->time_axis.start_time = start_time;
    signal->time_axis.duration = duration;
    signal->time_axis.num_samples = axis_num_samples;
    signal->time_axis.timebase = (hala_timebase_t)timebase_i;
    signal->time_axis.timestamp_precision = timestamp_precision;
    signal->time_axis.is_nonuniform = (flags & HALA_SIGNAL_BRIDGE_SER_FLAG_NONUNIFORM) != 0u;
    signal->time_axis.nonuniform_timestamps = NULL;
    signal->units.amp_unit = (hala_amp_unit_t)amp_unit_i;
    signal->units.time_unit = (hala_time_unit_t)time_unit_i;
    signal->units.freq_unit = (hala_freq_unit_t)freq_unit_i;
    signal->units.amp_scale = amp_scale;
    signal->units.amp_offset = amp_offset;
    signal->units.time_scale = time_scale;
    signal->units.freq_scale = freq_scale;
    s_signal_bridge_copy_text(signal->units.custom_amp_label, custom_amp, HALA_UNIT_LABEL_MAX);
    s_signal_bridge_copy_text(signal->units.custom_time_label, custom_time, HALA_UNIT_LABEL_MAX);
    s_signal_bridge_copy_text(signal->units.custom_freq_label, custom_freq, HALA_UNIT_LABEL_MAX);

    if (signal->time_axis.is_nonuniform && axis_num_samples > 0) {
        signal->owned_timestamps = (double*)hala_alloc(timestamp_bytes);
        if (!signal->owned_timestamps) {
            hala_signal_destroy(signal);
            return NULL;
        }
        std::memcpy(signal->owned_timestamps, reader.buf + reader.pos, timestamp_bytes);
        signal->time_axis.nonuniform_timestamps = signal->owned_timestamps;
    }

    if (hala_signal_validate(signal) != HALA_OK) {
        hala_signal_destroy(signal);
        return NULL;
    }
    return signal;
}

#endif
