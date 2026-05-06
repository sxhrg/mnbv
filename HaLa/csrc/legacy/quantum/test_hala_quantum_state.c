#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_quantum.h"
#include "../../include/hala_memory.h"

#include "../../tests/hala_test.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static hala_quantum_metadata_t quantum_test_metadata(
    hala_quantum_asset_kind_t asset_kind,
    hala_quantum_storage_kind_t storage_kind,
    const char* asset_id,
    const char* display_name,
    const char* workflow_tag,
    const char* scenario_tag,
    const char* diagnostic_tag) {
    hala_quantum_metadata_t metadata;

    memset(&metadata, 0, sizeof(metadata));
    hala_quantum_metadata_init(&metadata, asset_kind, storage_kind, asset_id, display_name);
    if (workflow_tag) {
        strncpy(metadata.workflow_tag, workflow_tag, sizeof(metadata.workflow_tag) - 1u);
    }
    if (scenario_tag) {
        strncpy(metadata.scenario_tag, scenario_tag, sizeof(metadata.scenario_tag) - 1u);
    }
    if (diagnostic_tag) {
        strncpy(metadata.diagnostic_tag, diagnostic_tag, sizeof(metadata.diagnostic_tag) - 1u);
    }
    return metadata;
}

static hala_complex128_t quantum_test_complex(double real, double imag) {
    hala_complex128_t value;

    value.real = real;
    value.imag = imag;
    return value;
}

static int quantum_test_file_exists(const char* path) {
    FILE* file;

    if (!path) {
        return 0;
    }
    file = fopen(path, "rb");
    if (!file) {
        return 0;
    }
    fclose(file);
    return 1;
}

static char* quantum_test_read_text_file(const char* path) {
    FILE* file;
    long size;
    char* text;

    if (!path) {
        return NULL;
    }
    file = fopen(path, "rb");
    if (!file) {
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    size = ftell(file);
    if (size < 0) {
        fclose(file);
        return NULL;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    text = (char*)hala_alloc((size_t)size + 1u);
    if (!text) {
        fclose(file);
        return NULL;
    }
    if ((size_t)size > 0u && fread(text, 1u, (size_t)size, file) != (size_t)size) {
        fclose(file);
        hala_free(text);
        return NULL;
    }
    text[size] = '\0';
    fclose(file);
    return text;
}

static size_t quantum_test_count_occurrences(const char* text, const char* needle) {
    const char* cursor;
    size_t count = 0u;

    if (!text || !needle || !needle[0]) {
        return 0u;
    }
    cursor = text;
    while ((cursor = strstr(cursor, needle)) != NULL) {
        count += 1u;
        cursor += strlen(needle);
    }
    return count;
}

static int quantum_test_json_has_string_field(const char* text,
                                              const char* field,
                                              const char* value) {
    char needle[HALA_QUANTUM_FILE_PATH_MAX + HALA_QUANTUM_NAME_MAX];
    int written;

    if (!text || !field || !value) {
        return 0;
    }
    written = snprintf(needle, sizeof(needle), "\"%s\": \"%s\"", field, value);
    if (written < 0 || written >= (int)sizeof(needle)) {
        return 0;
    }
    return strstr(text, needle) != NULL;
}

TEST(quantum_foundation_packet_is_public_and_quantified) {
    const hala_quantum_foundation_packet_t* packet = hala_quantum_foundation_packet_get();

    ASSERT_NOT_NULL(packet);
    ASSERT_EQ(strcmp(packet->packet_id, HALA_QUANTUM_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(packet->stage, HALA_QUANTUM_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(packet->public_capability_count >= 5u);
    ASSERT_TRUE(packet->acceptance_case_count >= 4u);
    ASSERT_TRUE(packet->public_example_count >= 2u);
    ASSERT_TRUE(packet->workspace_entry_count >= 1u);
    PASS();
}

TEST(quantum_foundation_workspace_assets_and_routes_are_public) {
    const hala_quantum_workspace_entry_t* workspace = hala_quantum_workspace_entry_get();
    hala_quantum_workspace_asset_t asset;

    memset(&asset, 0, sizeof(asset));
    ASSERT_NOT_NULL(workspace);
    ASSERT_EQ(strcmp(workspace->packet_id, HALA_QUANTUM_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(
        strcmp(workspace->entry_id, "workspace.quantum.state_representation.foundation"),
        0);
    ASSERT_NOT_NULL(strstr(workspace->integration_targets_csv, "task_scheduler"));
    ASSERT_EQ(hala_quantum_workspace_asset_lookup("unified_quantum_state", &asset), HALA_OK);
    ASSERT_EQ(strcmp(asset.object_id, "unified_quantum_state"), 0);
    ASSERT_EQ(strcmp(asset.asset_path, "workspace/quantum/formal_objects/unified_quantum_state"), 0);
    ASSERT_NOT_NULL(strstr(asset.integration_targets_csv, "project_engineering_space"));
    PASS();
}

TEST(quantum_foundation_readiness_report_is_green) {
    hala_quantum_freeze_readiness_report_t report;

    memset(&report, 0, sizeof(report));
    ASSERT_EQ(hala_quantum_freeze_readiness_report_get(&report), HALA_OK);
    ASSERT_EQ(strcmp(report.packet_id, HALA_QUANTUM_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(report.stage, HALA_QUANTUM_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(report.ready);
    ASSERT_TRUE(report.acceptance_all_passed);
    ASSERT_TRUE(report.workspace_asset_count >= 1u);
    ASSERT_EQ(report.failed_acceptance_gate_count, 0u);
    ASSERT_EQ(report.missing_workspace_entry_public_example_count, 0u);
    ASSERT_EQ(report.missing_workspace_entry_acceptance_case_count, 0u);
    PASS();
}

TEST(quantum_foundation_contracts_have_stable_text_surfaces) {
    const hala_quantum_formal_object_t* object =
        hala_quantum_formal_object_find("unified_quantum_state");
    const hala_quantum_workflow_contract_t* workflow =
        hala_quantum_workflow_find("circuit_modeling_validation");
    const hala_quantum_capability_promotion_t* promotion =
        hala_quantum_promotion_track_find("complex_gate_matrix_update_core");
    const hala_quantum_module_relation_t* relation =
        hala_quantum_module_relation_find("circuit_modeling_validation_relation");
    char buffer[2048];
    int32_t written = 0;

    ASSERT_NOT_NULL(object);
    ASSERT_NOT_NULL(workflow);
    ASSERT_NOT_NULL(promotion);
    ASSERT_NOT_NULL(relation);

    memset(buffer, 0, sizeof(buffer));
    ASSERT_EQ(hala_quantum_formal_object_format(object,
                                                buffer,
                                                (int32_t)sizeof(buffer),
                                                &written),
              HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_NOT_NULL(strstr(buffer, "object_id=unified_quantum_state"));
    ASSERT_NOT_NULL(strstr(buffer, "storage_mask="));
    ASSERT_NOT_NULL(strstr(buffer, "integration_targets="));

    memset(buffer, 0, sizeof(buffer));
    ASSERT_EQ(hala_quantum_workflow_contract_format(workflow,
                                                    buffer,
                                                    (int32_t)sizeof(buffer),
                                                    &written),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "workflow_id=circuit_modeling_validation"));
    ASSERT_NOT_NULL(strstr(buffer, "required_objects="));
    ASSERT_NOT_NULL(strstr(buffer, "outputs="));

    memset(buffer, 0, sizeof(buffer));
    ASSERT_EQ(hala_quantum_capability_promotion_format(promotion,
                                                       buffer,
                                                       (int32_t)sizeof(buffer),
                                                       &written),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "capability_id=complex_gate_matrix_update_core"));
    ASSERT_NOT_NULL(strstr(buffer, "promotion_stage=first_usable"));
    ASSERT_NOT_NULL(strstr(buffer, "shared_foundations="));

    memset(buffer, 0, sizeof(buffer));
    ASSERT_EQ(hala_quantum_module_relation_format(relation,
                                                  buffer,
                                                  (int32_t)sizeof(buffer),
                                                  &written),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "relation_id=circuit_modeling_validation_relation"));
    ASSERT_NOT_NULL(strstr(buffer, "peer=circuit_modeling_validation"));
    ASSERT_NOT_NULL(strstr(buffer, "required_assets="));
    PASS();
}

TEST(quantum_state_storage_contracts_freeze_representation_semantics) {
    const hala_quantum_state_storage_contract_t* state_vector =
        hala_quantum_state_storage_contract_get(HALA_QUANTUM_STORAGE_STATE_VECTOR);
    const hala_quantum_state_storage_contract_t* density_matrix =
        hala_quantum_state_storage_contract_get(HALA_QUANTUM_STORAGE_DENSITY_MATRIX);
    const hala_quantum_state_storage_contract_t* stabilizer =
        hala_quantum_state_storage_contract_get(HALA_QUANTUM_STORAGE_STABILIZER);
    const hala_quantum_state_storage_contract_t* sparse_state =
        hala_quantum_state_storage_contract_get(HALA_QUANTUM_STORAGE_SPARSE_STATE);
    hala_quantum_metadata_t metadata;
    hala_quantum_diagnostic_record_t diagnostics;

    memset(&metadata, 0, sizeof(metadata));
    memset(&diagnostics, 0, sizeof(diagnostics));

    ASSERT_NOT_NULL(state_vector);
    ASSERT_NOT_NULL(density_matrix);
    ASSERT_NOT_NULL(stabilizer);
    ASSERT_NOT_NULL(sparse_state);

    ASSERT_EQ(state_vector->encoding, HALA_QUANTUM_ENCODING_AMPLITUDE);
    ASSERT_EQ(state_vector->scalar_type, HALA_SCALAR_C128);
    ASSERT_EQ(state_vector->dense_rank, 1);
    ASSERT_TRUE(state_vector->supports_dense_descriptor);
    ASSERT_TRUE(state_vector->supports_gate_update);
    ASSERT_FALSE(state_vector->supports_noise_template);
    ASSERT_NOT_NULL(strstr(state_vector->workflow_lanes_csv, "circuit_modeling_validation"));
    ASSERT_NOT_NULL(strstr(state_vector->shared_foundations_csv, "runtime.error_model"));

    ASSERT_EQ(density_matrix->encoding, HALA_QUANTUM_ENCODING_DENSITY_ROW_MAJOR);
    ASSERT_EQ(density_matrix->dense_rank, 2);
    ASSERT_TRUE((density_matrix->validation_flags & HALA_QUANTUM_VALIDATE_TRACE) != 0u);
    ASSERT_TRUE(density_matrix->supports_dense_descriptor);
    ASSERT_TRUE(density_matrix->supports_gate_update);
    ASSERT_TRUE(density_matrix->supports_noise_template);
    ASSERT_NOT_NULL(strstr(density_matrix->workflow_lanes_csv, "gate_noise_simulation"));

    ASSERT_EQ(stabilizer->encoding, HALA_QUANTUM_ENCODING_STABILIZER_BINARY);
    ASSERT_EQ(stabilizer->scalar_type, HALA_SCALAR_U8);
    ASSERT_EQ(stabilizer->index_rank, 2);
    ASSERT_FALSE(stabilizer->requires_complex_scalar);
    ASSERT_FALSE(stabilizer->supports_dense_descriptor);
    ASSERT_FALSE(stabilizer->supports_sparse_descriptor);
    ASSERT_NOT_NULL(strstr(stabilizer->workflow_lanes_csv, "circuit_modeling_validation"));

    ASSERT_EQ(sparse_state->encoding, HALA_QUANTUM_ENCODING_SPARSE_COO);
    ASSERT_EQ(sparse_state->index_rank, 1);
    ASSERT_TRUE((sparse_state->validation_flags & HALA_QUANTUM_VALIDATE_INDEX_RANGE) != 0u);
    ASSERT_TRUE(sparse_state->supports_sparse_descriptor);
    ASSERT_FALSE(sparse_state->supports_dense_descriptor);
    ASSERT_NOT_NULL(strstr(sparse_state->workflow_lanes_csv, "variational_algorithm_experiment"));

    metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                     HALA_QUANTUM_STORAGE_SPARSE_STATE,
                                     "state.contract.sparse.v1",
                                     "contract_sparse",
                                     "variational_algorithm_experiment",
                                     "contract",
                                     "quantum.sparse.contract");
    ASSERT_EQ(hala_quantum_state_storage_contract_validate_metadata(&metadata, &diagnostics),
              HALA_OK);
    ASSERT_EQ(diagnostics.last_status, HALA_OK);
    ASSERT_NOT_NULL(strstr(diagnostics.message, "frozen contract"));

    metadata.encoding = HALA_QUANTUM_ENCODING_AMPLITUDE;
    ASSERT_EQ(hala_quantum_state_storage_contract_validate_metadata(&metadata, &diagnostics),
              HALA_QUANTUM_ERR_STORAGE_MISMATCH);
    ASSERT_EQ(diagnostics.last_status, HALA_QUANTUM_ERR_STORAGE_MISMATCH);
    ASSERT_NOT_NULL(strstr(diagnostics.message, "encoding"));

    metadata.encoding = HALA_QUANTUM_ENCODING_SPARSE_COO;
    metadata.asset_kind = HALA_QUANTUM_ASSET_SNAPSHOT;
    ASSERT_EQ(hala_quantum_state_storage_contract_validate_metadata(&metadata, &diagnostics),
              HALA_QUANTUM_ERR_METADATA);
    ASSERT_NOT_NULL(strstr(diagnostics.message, "state assets"));
    PASS();
}

TEST(quantum_first_usable_progression_and_readiness_are_traceable) {
    hala_quantum_first_usable_readiness_report_t report;
    const hala_quantum_phase_progression_step_t* phase;
    const hala_quantum_capability_promotion_t* promotion;
    const hala_quantum_external_bridge_t* bridge;
    char buffer[2048];
    int32_t written = 0;

    memset(&report, 0, sizeof(report));
    memset(buffer, 0, sizeof(buffer));

    ASSERT_TRUE(hala_quantum_phase_progression_count() >= 6u);
    phase = hala_quantum_phase_progression_find(HALA_QUANTUM_STAGE_FIRST_USABLE);
    ASSERT_NOT_NULL(phase);
    ASSERT_EQ(phase->stage, HALA_QUANTUM_STAGE_FIRST_USABLE);
    ASSERT_NOT_NULL(strstr(phase->focus, "HaLa-owned"));

    ASSERT_EQ(hala_quantum_first_usable_promotion_count(), 0u);
    promotion = hala_quantum_promotion_track_find("complex_gate_matrix_update_core");
    ASSERT_NOT_NULL(promotion);
    ASSERT_EQ(promotion->current_stage, HALA_QUANTUM_STAGE_FIRST_USABLE);
    ASSERT_EQ(promotion->promotion_stage, HALA_QUANTUM_STAGE_FIRST_USABLE);
    ASSERT_EQ(strcmp(promotion->capability_id, "complex_gate_matrix_update_core"), 0);

    ASSERT_EQ(hala_quantum_first_usable_blocking_bridge_count(), 0u);
    bridge = hala_quantum_first_usable_blocking_bridge_at(0u);
    ASSERT_TRUE(bridge == NULL);

    ASSERT_EQ(hala_quantum_first_usable_readiness_report_get(&report), HALA_OK);
    ASSERT_EQ(strcmp(report.packet_id, HALA_QUANTUM_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(report.current_stage, HALA_QUANTUM_STAGE_FIRST_USABLE);
    ASSERT_EQ(report.target_stage, HALA_QUANTUM_STAGE_FIRST_USABLE);
    ASSERT_TRUE(report.foundation_ready);
    ASSERT_TRUE(report.acceptance_all_passed);
    ASSERT_TRUE(report.ready);
    ASSERT_EQ(report.pending_promotion_count, 0u);
    ASSERT_EQ(report.blocking_bridge_count, 0u);
    ASSERT_EQ(report.blocking_reason_count, 0u);
    ASSERT_EQ(
        hala_quantum_first_usable_readiness_report_format(&report,
                                                          buffer,
                                                          (int32_t)sizeof(buffer),
                                                          &written),
        HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_NOT_NULL(strstr(buffer, "current_stage=first_usable"));
    ASSERT_NOT_NULL(strstr(buffer, "target_stage=first_usable"));
    ASSERT_NOT_NULL(strstr(buffer, "status=ready"));
    PASS();
}

TEST(quantum_cross_module_progression_and_readiness_are_traceable) {
    hala_quantum_cross_module_readiness_report_t report;
    const hala_quantum_phase_progression_step_t* phase;
    const hala_quantum_capability_promotion_t* promotion;
    char buffer[2048];
    int32_t written = 0;

    memset(&report, 0, sizeof(report));
    memset(buffer, 0, sizeof(buffer));

    phase = hala_quantum_phase_progression_find(HALA_QUANTUM_STAGE_CROSS_MODULE);
    ASSERT_NOT_NULL(phase);
    ASSERT_EQ(phase->stage, HALA_QUANTUM_STAGE_CROSS_MODULE);
    ASSERT_NOT_NULL(strstr(phase->focus, "Bind"));

    promotion = hala_quantum_promotion_track_find("density_matrix_noise_propagation_preflight");
    ASSERT_NOT_NULL(promotion);
    ASSERT_EQ(promotion->current_stage, HALA_QUANTUM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(promotion->promotion_stage, HALA_QUANTUM_STAGE_CROSS_MODULE);
    ASSERT_EQ(strcmp(promotion->capability_id, "density_matrix_noise_propagation_preflight"), 0);

    ASSERT_EQ(hala_quantum_cross_module_readiness_report_get(&report), HALA_OK);
    ASSERT_EQ(strcmp(report.packet_id, HALA_QUANTUM_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(report.current_stage, HALA_QUANTUM_STAGE_FIRST_USABLE);
    ASSERT_EQ(report.target_stage, HALA_QUANTUM_STAGE_CROSS_MODULE);
    ASSERT_TRUE(report.foundation_ready);
    ASSERT_TRUE(report.first_usable_ready);
    ASSERT_TRUE(report.acceptance_all_passed);
    ASSERT_FALSE(report.ready);
    ASSERT_EQ(report.pending_promotion_count, 1u);
    ASSERT_EQ(report.missing_required_module_relation_count, 0u);
    ASSERT_EQ(report.blocking_reason_count, 1u);
    ASSERT_EQ(
        hala_quantum_cross_module_readiness_report_format(&report,
                                                          buffer,
                                                          (int32_t)sizeof(buffer),
                                                          &written),
        HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_NOT_NULL(strstr(buffer, "current_stage=first_usable"));
    ASSERT_NOT_NULL(strstr(buffer, "target_stage=cross_module"));
    ASSERT_NOT_NULL(strstr(buffer, "status=blocked"));
    PASS();
}

TEST(quantum_foundation_public_examples_and_acceptance_cases_are_queryable) {
    const hala_quantum_public_example_t* example =
        hala_quantum_public_example_find("example.teaching.bell");
    const hala_quantum_acceptance_case_t* acceptance =
        hala_quantum_acceptance_case_find("bell_state_vector");

    ASSERT_NOT_NULL(example);
    ASSERT_NOT_NULL(acceptance);
    ASSERT_EQ(strcmp(example->circuit_package_id, "package.teaching.bell.v1"), 0);
    ASSERT_EQ(strcmp(acceptance->asset_path,
                     "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector"),
              0);
    ASSERT_EQ(acceptance->storage_kind, HALA_QUANTUM_STORAGE_STATE_VECTOR);
    PASS();
}

TEST(quantum_workflow_lane_queries_filter_examples_and_acceptance_cases) {
    const hala_quantum_public_example_t* teaching_example =
        hala_quantum_public_example_workflow_at("circuit_modeling_validation", 0u);
    const hala_quantum_public_example_t* vqe_example =
        hala_quantum_public_example_workflow_at("gate_noise_simulation", 0u);
    const hala_quantum_acceptance_case_t* first_circuit_case =
        hala_quantum_acceptance_case_workflow_at("circuit_modeling_validation", 0u);
    const hala_quantum_acceptance_case_t* second_circuit_case =
        hala_quantum_acceptance_case_workflow_at("circuit_modeling_validation", 1u);
    const hala_quantum_acceptance_case_t* noise_case =
        hala_quantum_acceptance_case_workflow_at("gate_noise_simulation", 0u);

    ASSERT_EQ(hala_quantum_public_example_workflow_count("circuit_modeling_validation"), 1u);
    ASSERT_EQ(hala_quantum_public_example_workflow_count("gate_noise_simulation"), 1u);
    ASSERT_EQ(hala_quantum_public_example_workflow_count("measurement_sampling"), 0u);
    ASSERT_EQ(hala_quantum_public_example_workflow_count(NULL), 0u);
    ASSERT_NOT_NULL(teaching_example);
    ASSERT_NOT_NULL(vqe_example);
    ASSERT_EQ(strcmp(teaching_example->example_id, "example.teaching.bell"), 0);
    ASSERT_EQ(strcmp(vqe_example->example_id, "example.vqe.h2"), 0);
    ASSERT_TRUE(hala_quantum_public_example_workflow_at("measurement_sampling", 0u) == NULL);

    ASSERT_EQ(hala_quantum_acceptance_case_workflow_count("circuit_modeling_validation"), 2u);
    ASSERT_EQ(hala_quantum_acceptance_case_workflow_count("gate_noise_simulation"), 2u);
    ASSERT_EQ(hala_quantum_acceptance_case_workflow_count("measurement_sampling"), 0u);
    ASSERT_EQ(hala_quantum_acceptance_case_workflow_count(NULL), 0u);
    ASSERT_NOT_NULL(first_circuit_case);
    ASSERT_NOT_NULL(second_circuit_case);
    ASSERT_NOT_NULL(noise_case);
    ASSERT_EQ(strcmp(first_circuit_case->case_id, "bell_state_vector"), 0);
    ASSERT_EQ(strcmp(second_circuit_case->case_id, "ghz_stabilizer"), 0);
    ASSERT_EQ(strcmp(noise_case->case_id, "bell_density_with_noise"), 0);
    ASSERT_TRUE(hala_quantum_acceptance_case_workflow_at("measurement_sampling", 0u) == NULL);
    PASS();
}

TEST(quantum_asset_manifest_entries_are_public_and_resolved) {
    const char* expected_assets[] = {
        "quantum_foundation_freeze_manifest",
        "quantum_acceptance_samples",
        "quantum_noise_model_templates",
        "quantum_circuit_engineering_package_template",
        "quantum_public_examples",
    };
    size_t index;

    ASSERT_EQ(hala_quantum_asset_count(), 5u);

    for (index = 0u; index < sizeof(expected_assets) / sizeof(expected_assets[0]); ++index) {
        const hala_quantum_asset_manifest_entry_t* entry =
            hala_quantum_asset_manifest_entry_find(expected_assets[index]);
        const char* asset_path = hala_quantum_asset_path(expected_assets[index]);
        const char* version = hala_quantum_asset_version(expected_assets[index]);
        const char* digest = hala_quantum_asset_digest(expected_assets[index]);

        ASSERT_NOT_NULL(entry);
        ASSERT_NOT_NULL(asset_path);
        ASSERT_NOT_NULL(version);
        ASSERT_NOT_NULL(digest);
        ASSERT_EQ(strcmp(hala_quantum_asset_name_at(index), expected_assets[index]), 0);
        ASSERT_EQ(strcmp(entry->asset_name, expected_assets[index]), 0);
        ASSERT_EQ(strcmp(asset_path, entry->asset_path), 0);
        ASSERT_EQ(strcmp(version, entry->version), 0);
        ASSERT_EQ(strcmp(digest, entry->digest), 0);
        ASSERT_TRUE(strstr(asset_path, ".json") != NULL);
        ASSERT_TRUE(strlen(digest) == 64u);
    }

    ASSERT_NOT_NULL(hala_quantum_asset_manifest_entry_get(0u));
    ASSERT_TRUE(hala_quantum_asset_manifest_entry_get(hala_quantum_asset_count()) == NULL);
    ASSERT_TRUE(hala_quantum_asset_path("quantum_missing_asset") == NULL);
    PASS();
}

TEST(quantum_shared_json_assets_match_c_static_catalogs) {
    const char* public_examples_path = hala_quantum_asset_path("quantum_public_examples");
    const char* acceptance_path = hala_quantum_asset_path("quantum_acceptance_samples");
    const char* noise_templates_path = hala_quantum_asset_path("quantum_noise_model_templates");
    char* public_examples_text;
    char* acceptance_text;
    char* noise_templates_text;
    size_t index;

    ASSERT_NOT_NULL(public_examples_path);
    ASSERT_NOT_NULL(acceptance_path);
    ASSERT_NOT_NULL(noise_templates_path);

    public_examples_text = quantum_test_read_text_file(public_examples_path);
    acceptance_text = quantum_test_read_text_file(acceptance_path);
    noise_templates_text = quantum_test_read_text_file(noise_templates_path);

    ASSERT_NOT_NULL(public_examples_text);
    ASSERT_NOT_NULL(acceptance_text);
    ASSERT_NOT_NULL(noise_templates_text);

    ASSERT_EQ(quantum_test_count_occurrences(public_examples_text, "\"example_id\""),
              hala_quantum_public_example_count());
    ASSERT_EQ(quantum_test_count_occurrences(acceptance_text, "\"case_id\""),
              hala_quantum_acceptance_case_count());
    ASSERT_TRUE(quantum_test_count_occurrences(noise_templates_text, "\"template_id\"") >= 2u);

    for (index = 0u; index < hala_quantum_public_example_count(); ++index) {
        const hala_quantum_public_example_t* example = hala_quantum_public_example_at(index);

        ASSERT_NOT_NULL(example);
        ASSERT_TRUE(
            quantum_test_json_has_string_field(public_examples_text, "example_id", example->example_id));
        ASSERT_TRUE(quantum_test_json_has_string_field(
            public_examples_text, "circuit_package_id", example->circuit_package_id));
        ASSERT_TRUE(quantum_test_json_has_string_field(
            public_examples_text, "state_asset_id", example->state_asset_id));
        ASSERT_TRUE(quantum_test_json_has_string_field(
            public_examples_text, "snapshot_asset_id", example->snapshot_asset_id));
        ASSERT_TRUE(quantum_test_json_has_string_field(
            public_examples_text, "measurement_archive_id", example->measurement_archive_id));
        ASSERT_TRUE(quantum_test_json_has_string_field(
            public_examples_text, "noise_template_id", example->noise_template_id));
        ASSERT_TRUE(quantum_test_json_has_string_field(
            public_examples_text, "variational_record_id", example->variational_record_id));
        ASSERT_TRUE(quantum_test_json_has_string_field(
            noise_templates_text, "template_id", example->noise_template_id));
    }

    for (index = 0u; index < hala_quantum_acceptance_case_count(); ++index) {
        const hala_quantum_acceptance_case_t* acceptance = hala_quantum_acceptance_case_at(index);

        ASSERT_NOT_NULL(acceptance);
        ASSERT_TRUE(
            quantum_test_json_has_string_field(acceptance_text, "case_id", acceptance->case_id));
        ASSERT_TRUE(quantum_test_json_has_string_field(acceptance_text,
                                                       "storage_kind",
                                                       hala_quantum_storage_kind_name(
                                                           acceptance->storage_kind)));
    }

    for (index = 0u; index < hala_quantum_workspace_artifact_count(); ++index) {
        hala_quantum_workspace_artifact_t artifact;
        const char* asset_text = NULL;
        const char* source_text = NULL;
        const char* id_field = "asset_id";
        const char* source_field = "example_id";

        memset(&artifact, 0, sizeof(artifact));
        ASSERT_EQ(hala_quantum_workspace_artifact_get(index, &artifact), HALA_OK);

        if (artifact.asset_kind == HALA_QUANTUM_ASSET_NOISE_TEMPLATE) {
            asset_text = noise_templates_text;
            id_field = "template_id";
        }
        if (strcmp(artifact.source_kind, "acceptance_case") == 0) {
            source_text = acceptance_text;
            source_field = "case_id";
        } else {
            source_text = public_examples_text;
        }
        if (!asset_text) {
            if (strcmp(artifact.source_kind, "acceptance_case") == 0) {
                asset_text = acceptance_text;
            } else {
                asset_text = public_examples_text;
            }
        }
        if (strcmp(artifact.source_kind, "acceptance_case") == 0) {
            asset_text = acceptance_text;
        }

        ASSERT_TRUE(quantum_test_json_has_string_field(asset_text, id_field, artifact.asset_id));
        ASSERT_TRUE(
            quantum_test_json_has_string_field(asset_text, "workspace_path", artifact.workspace_path));
        ASSERT_TRUE(quantum_test_json_has_string_field(asset_text,
                                                       "display_name",
                                                       artifact.display_name));
        ASSERT_TRUE(
            quantum_test_json_has_string_field(source_text, source_field, artifact.source_id));
    }

    hala_free(noise_templates_text);
    hala_free(acceptance_text);
    hala_free(public_examples_text);
    PASS();
}

TEST(quantum_foundation_workspace_artifacts_cover_public_bundles) {
    hala_quantum_workspace_artifact_t artifact;
    size_t bundle_artifact_count = 0u;

    memset(&artifact, 0, sizeof(artifact));
    ASSERT_TRUE(hala_quantum_workspace_artifact_count() >= 16u);
    ASSERT_EQ(
        hala_quantum_workspace_bundle_artifact_count("example.teaching.bell", &bundle_artifact_count),
        HALA_OK);
    ASSERT_EQ(bundle_artifact_count, 6u);
    ASSERT_EQ(
        hala_quantum_workspace_bundle_artifact_get("example.teaching.bell", 3u, &artifact),
        HALA_OK);
    ASSERT_EQ(strcmp(artifact.asset_id, "measurement.teaching.bell.v1"), 0);
    ASSERT_EQ(artifact.asset_kind, HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE);
    ASSERT_EQ(artifact.storage_kind, HALA_QUANTUM_STORAGE_STATE_VECTOR);
    ASSERT_EQ(strcmp(artifact.object_family, "measurement_archive_asset"), 0);
    ASSERT_EQ(strcmp(artifact.object_role, "measurement_archive"), 0);
    ASSERT_NOT_NULL(strstr(artifact.workflow_ids_csv, "measurement_sampling"));
    ASSERT_EQ(strcmp(artifact.source_kind, "public_example"), 0);
    ASSERT_TRUE(artifact.public_sample);
    PASS();
}

TEST(quantum_foundation_workspace_artifacts_cover_acceptance_cases) {
    hala_quantum_workspace_artifact_t artifact;
    char buffer[2048];
    int32_t written = 0;

    memset(&artifact, 0, sizeof(artifact));
    memset(buffer, 0, sizeof(buffer));
    ASSERT_EQ(
        hala_quantum_workspace_artifact_lookup("state.ghz_stabilizer.v1", &artifact),
        HALA_OK);
    ASSERT_EQ(artifact.asset_kind, HALA_QUANTUM_ASSET_STATE);
    ASSERT_EQ(artifact.storage_kind, HALA_QUANTUM_STORAGE_STABILIZER);
    ASSERT_EQ(strcmp(artifact.source_id, "ghz_stabilizer"), 0);
    ASSERT_EQ(strcmp(artifact.source_kind, "acceptance_case"), 0);
    ASSERT_FALSE(artifact.public_sample);
    ASSERT_EQ(
        hala_quantum_workspace_artifact_format(&artifact, buffer, (int32_t)sizeof(buffer), &written),
        HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_NOT_NULL(strstr(buffer, "object_family=unified_quantum_state"));
    ASSERT_NOT_NULL(strstr(buffer, "object_role=stabilizer"));
    ASSERT_NOT_NULL(strstr(buffer, "storage_kind=stabilizer"));
    ASSERT_NOT_NULL(strstr(buffer, "source_kind=acceptance_case"));
    PASS();
}

TEST(quantum_integration_target_routes_filter_workspace_assets_and_artifacts) {
    hala_quantum_workspace_asset_t asset;
    hala_quantum_workspace_artifact_t artifact;
    char buffer[2048];
    int32_t written = 0;
    size_t asset_count = 0u;
    size_t artifact_count = 0u;

    memset(&asset, 0, sizeof(asset));
    memset(&artifact, 0, sizeof(artifact));
    memset(buffer, 0, sizeof(buffer));

    ASSERT_EQ(hala_quantum_integration_target_asset_count("task_scheduler", &asset_count), HALA_OK);
    ASSERT_EQ(asset_count, 2u);
    ASSERT_EQ(
        hala_quantum_integration_target_asset_get("task_scheduler", 1u, &asset),
        HALA_OK);
    ASSERT_EQ(strcmp(asset.object_id, "circuit_engineering_package_asset"), 0);
    ASSERT_NOT_NULL(strstr(asset.integration_targets_csv, "task_scheduler"));

    ASSERT_EQ(
        hala_quantum_integration_target_artifact_count("unified_visualization", &artifact_count),
        HALA_OK);
    ASSERT_EQ(artifact_count, 2u);
    ASSERT_EQ(
        hala_quantum_integration_target_artifact_get(
            "unified_visualization",
            1u,
            &artifact),
        HALA_OK);
    ASSERT_EQ(strcmp(artifact.asset_id, "package.vqe.h2.v1"), 0);
    ASSERT_NOT_NULL(strstr(artifact.integration_targets_csv, "unified_visualization"));
    ASSERT_EQ(
        hala_quantum_workspace_artifact_format(
            &artifact,
            buffer,
            (int32_t)sizeof(buffer),
            &written),
        HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_NOT_NULL(strstr(buffer, "integration_targets="));
    ASSERT_NOT_NULL(strstr(buffer, "unified_visualization"));

    ASSERT_EQ(
        hala_quantum_integration_target_asset_count("integration_target.missing", &asset_count),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_quantum_integration_target_artifact_count(
            "integration_target.missing",
            &artifact_count),
        HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(quantum_workspace_artifacts_support_semantic_comparison) {
    hala_quantum_workspace_artifact_compare_report_t report;
    char buffer[2048];
    int32_t written = 0;

    memset(&report, 0, sizeof(report));
    memset(buffer, 0, sizeof(buffer));
    ASSERT_EQ(
        hala_quantum_workspace_artifact_compare("measurement.teaching.bell.v1",
                                               "measurement.vqe.h2.iter12.v1",
                                               &report),
        HALA_OK);
    ASSERT_TRUE(report.comparable);
    ASSERT_TRUE(report.same_asset_kind);
    ASSERT_FALSE(report.same_storage_kind);
    ASSERT_FALSE(report.same_scenario);
    ASSERT_TRUE(report.same_source_kind);
    ASSERT_FALSE(report.same_workflow_ids);
    ASSERT_EQ(report.shared_workflow_count, 1u);
    ASSERT_FALSE(report.same_compare_anchor);
    ASSERT_FALSE(report.same_archive_scope);
    ASSERT_TRUE(report.same_diagnostic_tags);
    ASSERT_FALSE(report.same_trace_anchor);
    ASSERT_TRUE(report.same_public_sample);
    ASSERT_EQ(report.difference_count, 6u);
    ASSERT_EQ(hala_quantum_workspace_artifact_compare_report_format(&report,
                                                                    buffer,
                                                                    (int32_t)sizeof(buffer),
                                                                    &written),
              HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_NOT_NULL(strstr(buffer, "comparable=1"));
    ASSERT_NOT_NULL(strstr(buffer, "same_storage_kind=0"));
    ASSERT_NOT_NULL(strstr(buffer, "shared_workflow_count=1"));
    PASS();
}

TEST(quantum_report_json_exports_are_sized_and_canonical) {
    const hala_quantum_metric_observation_t* observations =
        hala_quantum_acceptance_baseline_observation_at(0u);
    hala_quantum_acceptance_report_t acceptance_report;
    hala_quantum_delivery_coverage_t delivery_coverage;
    hala_quantum_freeze_readiness_report_t readiness_report;
    hala_quantum_first_usable_readiness_report_t first_usable_report;
    hala_quantum_cross_module_readiness_report_t cross_module_report;
    char* manifest_json = NULL;
    char* public_example_catalog_json = NULL;
    char* workspace_entry_json = NULL;
    char* workspace_artifacts_json = NULL;
    char* archive_records_json = NULL;
    char* compare_reports_json = NULL;
    char* json = NULL;
    size_t required_size = 0u;

    memset(&acceptance_report, 0, sizeof(acceptance_report));
    memset(&delivery_coverage, 0, sizeof(delivery_coverage));
    memset(&readiness_report, 0, sizeof(readiness_report));
    memset(&first_usable_report, 0, sizeof(first_usable_report));
    memset(&cross_module_report, 0, sizeof(cross_module_report));

    ASSERT_NOT_NULL(observations);
    ASSERT_EQ(hala_quantum_acceptance_report_evaluate(
                  observations,
                  hala_quantum_acceptance_baseline_observation_count(),
                  &acceptance_report),
              HALA_OK);
    ASSERT_EQ(hala_quantum_delivery_coverage_get(&delivery_coverage), HALA_OK);
    ASSERT_EQ(hala_quantum_freeze_readiness_report_get(&readiness_report), HALA_OK);
    ASSERT_EQ(hala_quantum_first_usable_readiness_report_get(&first_usable_report), HALA_OK);
    ASSERT_EQ(hala_quantum_cross_module_readiness_report_get(&cross_module_report), HALA_OK);

    ASSERT_EQ(hala_quantum_asset_manifest_format_json(NULL, 0u, &required_size), HALA_OK);
    ASSERT_TRUE(required_size > 64u);
    manifest_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(manifest_json);
    ASSERT_EQ(
        hala_quantum_asset_manifest_format_json(manifest_json, required_size, &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(manifest_json, "\"asset_name\": \"quantum_public_examples\""));
    ASSERT_NOT_NULL(
        strstr(manifest_json, "\"asset_path\": \"src/hala/quantum/assets/quantum_public_examples.json\""));
    hala_free(manifest_json);
    manifest_json = NULL;
    required_size = 0u;

    ASSERT_EQ(hala_quantum_public_example_catalog_format_json(NULL, 0u, &required_size), HALA_OK);
    ASSERT_TRUE(required_size > 128u);
    public_example_catalog_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(public_example_catalog_json);
    ASSERT_EQ(
        hala_quantum_public_example_catalog_format_json(
            public_example_catalog_json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(public_example_catalog_json, "\"example_id\": \"example.teaching.bell\""));
    ASSERT_NOT_NULL(
        strstr(public_example_catalog_json, "\"scenario\": \"teaching_visualization\""));
    hala_free(public_example_catalog_json);
    public_example_catalog_json = NULL;
    required_size = 0u;

    ASSERT_EQ(hala_quantum_workspace_entry_format_json(NULL, 0u, &required_size), HALA_OK);
    ASSERT_TRUE(required_size > 64u);
    workspace_entry_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(workspace_entry_json);
    ASSERT_EQ(
        hala_quantum_workspace_entry_format_json(
            workspace_entry_json, required_size, &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(
        workspace_entry_json,
        "\"entry_id\": \"workspace.quantum.state_representation.foundation\""));
    ASSERT_NOT_NULL(
        strstr(workspace_entry_json, "\"packet_id\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    hala_free(workspace_entry_json);
    workspace_entry_json = NULL;
    required_size = 0u;

    ASSERT_EQ(hala_quantum_workspace_artifacts_format_json(NULL, 0u, &required_size), HALA_OK);
    ASSERT_TRUE(required_size > 256u);
    workspace_artifacts_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(workspace_artifacts_json);
    ASSERT_EQ(
        hala_quantum_workspace_artifacts_format_json(
            workspace_artifacts_json, required_size, &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(workspace_artifacts_json, "\"asset_id\": \"measurement.teaching.bell.v1\""));
    ASSERT_NOT_NULL(strstr(workspace_artifacts_json, "\"object_family\": \"measurement_archive_asset\""));
    ASSERT_NOT_NULL(strstr(workspace_artifacts_json, "\"object_role\": \"measurement_archive\""));
    ASSERT_NOT_NULL(strstr(workspace_artifacts_json, "\"source_kind\": \"public_example\""));
    hala_free(workspace_artifacts_json);
    workspace_artifacts_json = NULL;
    required_size = 0u;

    ASSERT_EQ(hala_quantum_archive_records_format_json(NULL, 0u, &required_size), HALA_OK);
    ASSERT_TRUE(required_size > 256u);
    archive_records_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(archive_records_json);
    ASSERT_EQ(
        hala_quantum_archive_records_format_json(
            archive_records_json, required_size, &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(archive_records_json, "\"object_id\": \"measurement_archive_asset\""));
    ASSERT_NOT_NULL(strstr(archive_records_json, "\"integration_targets\": ["));
    ASSERT_NOT_NULL(strstr(archive_records_json, "\"archive_scope\": ["));
    hala_free(archive_records_json);
    archive_records_json = NULL;
    required_size = 0u;

    ASSERT_EQ(
        hala_quantum_workspace_artifact_compare_reports_format_json(
            NULL, 0u, &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 256u);
    compare_reports_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(compare_reports_json);
    ASSERT_EQ(
        hala_quantum_workspace_artifact_compare_reports_format_json(
            compare_reports_json, required_size, &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(compare_reports_json, "\"left_asset_id\": \"measurement.teaching.bell.v1\""));
    ASSERT_NOT_NULL(
        strstr(compare_reports_json, "\"right_asset_id\": \"measurement.vqe.h2.iter12.v1\""));
    ASSERT_NOT_NULL(strstr(compare_reports_json, "\"same_source_kind\": true"));
    hala_free(compare_reports_json);
    compare_reports_json = NULL;
    required_size = 0u;

    ASSERT_EQ(
        hala_quantum_acceptance_report_format_json(&acceptance_report, NULL, 0u, &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 64u);
    json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(hala_quantum_acceptance_report_format_json(
                  &acceptance_report, json, required_size, &required_size),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    ASSERT_TRUE(strstr(json, "\"packet_id\"") == NULL);
    ASSERT_NOT_NULL(strstr(json, "\"all_passed\": true"));
    hala_free(json);
    json = NULL;
    required_size = 0u;

    ASSERT_EQ(
        hala_quantum_delivery_coverage_format_json(&delivery_coverage, NULL, 0u, &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 64u);
    json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(hala_quantum_delivery_coverage_format_json(
                  &delivery_coverage, json, required_size, &required_size),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"function_count\":"));
    ASSERT_NOT_NULL(strstr(json, "\"public_sample_count\":"));
    hala_free(json);
    json = NULL;
    required_size = 0u;

    ASSERT_EQ(hala_quantum_freeze_readiness_report_format_json(
                  &readiness_report, NULL, 0u, &required_size),
              HALA_OK);
    ASSERT_TRUE(required_size > 128u);
    json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(hala_quantum_freeze_readiness_report_format_json(
                  &readiness_report, json, required_size, &required_size),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    ASSERT_TRUE(strstr(json, "\"packet_id\"") == NULL);
    ASSERT_NOT_NULL(strstr(json, "\"ready\": true"));
    ASSERT_NOT_NULL(strstr(json, "\"pending_first_usable_promotion_count\":"));
    hala_free(json);
    json = NULL;
    required_size = 0u;

    ASSERT_EQ(hala_quantum_first_usable_readiness_report_format_json(
                  &first_usable_report, NULL, 0u, &required_size),
              HALA_OK);
    ASSERT_TRUE(required_size > 192u);
    json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(hala_quantum_first_usable_readiness_report_format_json(
                  &first_usable_report, json, required_size, &required_size),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    ASSERT_TRUE(strstr(json, "\"packet_id\"") == NULL);
    ASSERT_NOT_NULL(strstr(json, "\"target_stage\": \"first_usable\""));
    ASSERT_NOT_NULL(strstr(json, "\"pending_promotion_capability_ids\": ["));
    ASSERT_NOT_NULL(strstr(json, "\"blocking_bridge_ids\": ["));
    ASSERT_NOT_NULL(strstr(json, "\"blocking_reasons\": ["));
    hala_free(json);
    json = NULL;
    required_size = 0u;

    ASSERT_EQ(hala_quantum_cross_module_readiness_report_format_json(
                  &cross_module_report, NULL, 0u, &required_size),
              HALA_OK);
    ASSERT_TRUE(required_size > 192u);
    json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(hala_quantum_cross_module_readiness_report_format_json(
                  &cross_module_report, json, required_size, &required_size),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    ASSERT_TRUE(strstr(json, "\"packet_id\"") == NULL);
    ASSERT_NOT_NULL(strstr(json, "\"target_stage\": \"cross_module\""));
    ASSERT_NOT_NULL(strstr(json, "\"first_usable_ready\": true"));
    ASSERT_NOT_NULL(strstr(json, "\"pending_promotion_capability_ids\": ["));
    ASSERT_NOT_NULL(strstr(json, "\"missing_required_module_relations\": ["));
    ASSERT_NOT_NULL(strstr(json, "\"blocking_reasons\": ["));
    hala_free(json);
    PASS();
}

TEST(quantum_filtered_artifact_json_exports_follow_workflow_bundle_and_target_scope) {
    char* workflow_artifacts_json = NULL;
    char* target_artifacts_json = NULL;
    char* bundle_artifacts_json = NULL;
    char* workflow_compare_reports_json = NULL;
    char* target_compare_reports_json = NULL;
    char* bundle_compare_reports_json = NULL;
    size_t required_size = 0u;

    ASSERT_EQ(
        hala_quantum_workflow_artifacts_format_json(
            "variational_algorithm_experiment",
            NULL,
            0u,
            &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 256u);
    workflow_artifacts_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(workflow_artifacts_json);
    ASSERT_EQ(
        hala_quantum_workflow_artifacts_format_json(
            "variational_algorithm_experiment",
            workflow_artifacts_json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(workflow_artifacts_json, "\"asset_id\": \"variational.teaching.bell.v1\""));
    ASSERT_NOT_NULL(
        strstr(workflow_artifacts_json, "\"asset_id\": \"variational.vqe.h2.v1\""));
    ASSERT_TRUE(strstr(workflow_artifacts_json, "\"asset_id\": \"measurement.teaching.bell.v1\"") == NULL);
    hala_free(workflow_artifacts_json);
    workflow_artifacts_json = NULL;
    required_size = 0u;

    ASSERT_EQ(
        hala_quantum_workspace_bundle_artifacts_format_json(
            "example.teaching.bell",
            NULL,
            0u,
            &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 256u);
    bundle_artifacts_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(bundle_artifacts_json);
    ASSERT_EQ(
        hala_quantum_workspace_bundle_artifacts_format_json(
            "example.teaching.bell",
            bundle_artifacts_json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(bundle_artifacts_json, "\"asset_id\": \"measurement.teaching.bell.v1\""));
    ASSERT_TRUE(strstr(bundle_artifacts_json, "\"asset_id\": \"package.vqe.h2.v1\"") == NULL);
    hala_free(bundle_artifacts_json);
    bundle_artifacts_json = NULL;
    required_size = 0u;

    ASSERT_EQ(
        hala_quantum_integration_target_artifacts_format_json(
            "unified_visualization",
            NULL,
            0u,
            &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 128u);
    target_artifacts_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(target_artifacts_json);
    ASSERT_EQ(
        hala_quantum_integration_target_artifacts_format_json(
            "unified_visualization",
            target_artifacts_json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(target_artifacts_json, "\"asset_id\": \"package.teaching.bell.v1\""));
    ASSERT_NOT_NULL(
        strstr(target_artifacts_json, "\"asset_id\": \"package.vqe.h2.v1\""));
    ASSERT_TRUE(strstr(target_artifacts_json, "\"asset_id\": \"measurement.teaching.bell.v1\"") == NULL);
    hala_free(target_artifacts_json);
    target_artifacts_json = NULL;
    required_size = 0u;

    ASSERT_EQ(
        hala_quantum_workflow_artifact_compare_reports_format_json(
            "variational_algorithm_experiment",
            NULL,
            0u,
            &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 64u);
    workflow_compare_reports_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(workflow_compare_reports_json);
    ASSERT_EQ(
        hala_quantum_workflow_artifact_compare_reports_format_json(
            "variational_algorithm_experiment",
            workflow_compare_reports_json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(workflow_compare_reports_json, "\"left_asset_id\": \"variational.teaching.bell.v1\""));
    ASSERT_NOT_NULL(
        strstr(workflow_compare_reports_json, "\"right_asset_id\": \"variational.vqe.h2.v1\""));
    hala_free(workflow_compare_reports_json);
    workflow_compare_reports_json = NULL;
    required_size = 0u;

    ASSERT_EQ(
        hala_quantum_workspace_bundle_artifact_compare_reports_format_json(
            "example.teaching.bell",
            NULL,
            0u,
            &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 64u);
    bundle_compare_reports_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(bundle_compare_reports_json);
    ASSERT_EQ(
        hala_quantum_workspace_bundle_artifact_compare_reports_format_json(
            "example.teaching.bell",
            bundle_compare_reports_json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(bundle_compare_reports_json, "\"left_asset_id\": \"measurement.teaching.bell.v1\""));
    ASSERT_NOT_NULL(
        strstr(bundle_compare_reports_json, "\"right_asset_id\": \"measurement.vqe.h2.iter12.v1\""));
    hala_free(bundle_compare_reports_json);
    bundle_compare_reports_json = NULL;

    required_size = 0u;
    ASSERT_EQ(
        hala_quantum_integration_target_artifact_compare_reports_format_json(
            "unified_visualization",
            NULL,
            0u,
            &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 64u);
    target_compare_reports_json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(target_compare_reports_json);
    ASSERT_EQ(
        hala_quantum_integration_target_artifact_compare_reports_format_json(
            "unified_visualization",
            target_compare_reports_json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(
        strstr(target_compare_reports_json, "\"left_asset_id\": \"package.teaching.bell.v1\""));
    ASSERT_NOT_NULL(
        strstr(target_compare_reports_json, "\"right_asset_id\": \"package.vqe.h2.v1\""));
    ASSERT_TRUE(
        strstr(target_compare_reports_json, "\"left_asset_id\": \"measurement.teaching.bell.v1\"") == NULL);
    hala_free(target_compare_reports_json);

    required_size = 0u;
    ASSERT_EQ(
        hala_quantum_workflow_artifacts_format_json("workflow.missing", NULL, 0u, &required_size),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_quantum_workspace_bundle_artifacts_format_json(
            "example.missing",
            NULL,
            0u,
            &required_size),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_quantum_integration_target_artifacts_format_json(
            "integration_target.missing",
            NULL,
            0u,
            &required_size),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_quantum_integration_target_artifact_compare_reports_format_json(
            "integration_target.missing",
            NULL,
            0u,
            &required_size),
        HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(quantum_foundation_packet_json_embeds_inventory_and_reports) {
    char* json = NULL;
    size_t required_size = 0u;

    ASSERT_EQ(hala_quantum_foundation_packet_format_json(NULL, 0u, &required_size), HALA_OK);
    ASSERT_TRUE(required_size > 512u);
    json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(hala_quantum_foundation_packet_format_json(json, required_size, &required_size),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    ASSERT_NOT_NULL(strstr(json, "\"version_semantics\": \"quantum-state.foundation.v1\""));
    ASSERT_NOT_NULL(strstr(json, "\"frozen_objects\": ["));
    ASSERT_NOT_NULL(strstr(json, "\"acceptance_report\": {"));
    ASSERT_NOT_NULL(strstr(json, "\"delivery_coverage\": {"));
    ASSERT_NOT_NULL(strstr(json, "\"freeze_readiness_report\": {"));
    ASSERT_NOT_NULL(strstr(json, "\"first_usable_readiness_report\": {"));
    ASSERT_NOT_NULL(strstr(json, "\"cross_module_readiness_report\": {"));
    ASSERT_NOT_NULL(strstr(json, "\"workspace_entry\": {"));
    ASSERT_TRUE(strstr(json, "\"packet_id\"") == NULL);
    hala_free(json);
    PASS();
}

TEST(quantum_workspace_bundle_json_embeds_example_and_artifact_inventory) {
    char* json = NULL;
    size_t required_size = 0u;

    ASSERT_EQ(hala_quantum_workspace_bundle_format_json(
                  "example.teaching.bell",
                  NULL,
                  0u,
                  &required_size),
              HALA_OK);
    ASSERT_TRUE(required_size > 512u);
    json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(hala_quantum_workspace_bundle_format_json(
                  "example.teaching.bell",
                  json,
                  required_size,
                  &required_size),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"foundation_packet\": {"));
    ASSERT_NOT_NULL(strstr(json, "\"public_example_reference\": {"));
    ASSERT_NOT_NULL(strstr(json, "\"example_id\": \"example.teaching.bell\""));
    ASSERT_NOT_NULL(strstr(json, "\"workspace_bundle_artifacts\": ["));
    ASSERT_NOT_NULL(strstr(json, "\"workspace_artifact_compare_reports\": ["));
    ASSERT_NOT_NULL(strstr(json, "\"asset_id\": \"measurement.teaching.bell.v1\""));
    ASSERT_TRUE(strstr(json, "\"packet_id\"") == NULL);
    ASSERT_NOT_NULL(strstr(json, "\"left_asset_id\": \"measurement.teaching.bell.v1\""));
    ASSERT_NOT_NULL(strstr(json, "\"right_asset_id\": \"measurement.vqe.h2.iter12.v1\""));
    ASSERT_NOT_NULL(strstr(json, "\"shared_workflow_count\": 1"));
    ASSERT_NOT_NULL(strstr(json, "\"source_kind\": \"public_example\""));
    ASSERT_NOT_NULL(strstr(json, "\"artifact_kind\": \"workspace_bundle\""));
    ASSERT_NOT_NULL(strstr(json, "\"version_tag\": \"quantum-state.foundation.v1\""));
    ASSERT_NOT_NULL(strstr(json, "\"artifact_ids\": ["));
    ASSERT_NOT_NULL(strstr(json, "\"cross_module_readiness_report\": {"));
    hala_free(json);

    required_size = 0u;
    ASSERT_EQ(hala_quantum_workspace_bundle_format_json(
                  "example.missing",
                  NULL,
                  0u,
                  &required_size),
              HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(quantum_archive_workspace_writes_catalog_and_bundle_exports) {
    const char* root_path = ".tmp/quantum_archive_workspace";
    const char* expected_files[] = {
        ".tmp/quantum_archive_workspace/asset_manifest.json",
        ".tmp/quantum_archive_workspace/foundation_packet.json",
        ".tmp/quantum_archive_workspace/acceptance_baseline_observations.json",
        ".tmp/quantum_archive_workspace/acceptance_report.json",
        ".tmp/quantum_archive_workspace/delivery_coverage.json",
        ".tmp/quantum_archive_workspace/freeze_readiness_report.json",
        ".tmp/quantum_archive_workspace/phase_progression.json",
        ".tmp/quantum_archive_workspace/first_usable_readiness_report.json",
        ".tmp/quantum_archive_workspace/cross_module_readiness_report.json",
        ".tmp/quantum_archive_workspace/public_example_catalog.json",
        ".tmp/quantum_archive_workspace/workspace_entry.json",
        ".tmp/quantum_archive_workspace/workspace_assets.json",
        ".tmp/quantum_archive_workspace/workspace_artifacts.json",
        ".tmp/quantum_archive_workspace/archive_records.json",
        ".tmp/quantum_archive_workspace/workspace_artifact_compare_reports.json",
        ".tmp/quantum_archive_workspace/assets/quantum_foundation_freeze_manifest.json",
        ".tmp/quantum_archive_workspace/assets/quantum_acceptance_samples.json",
        ".tmp/quantum_archive_workspace/assets/quantum_noise_model_templates.json",
        ".tmp/quantum_archive_workspace/assets/quantum_circuit_engineering_package_template.json",
        ".tmp/quantum_archive_workspace/assets/quantum_public_examples.json",
        ".tmp/quantum_archive_workspace/workspace_bundles/example.teaching.bell.json",
        ".tmp/quantum_archive_workspace/workspace_bundles/example.vqe.h2.json",
    };
    char* manifest_json = NULL;
    char* foundation_json = NULL;
    char* public_example_catalog_json = NULL;
    char* artifact_inventory_json = NULL;
    char* compare_reports_json = NULL;
    char* bundle_json = NULL;
    size_t index;

    ASSERT_EQ(hala_quantum_archive_workspace(root_path), HALA_OK);

    for (index = 0u; index < sizeof(expected_files) / sizeof(expected_files[0]); ++index) {
        ASSERT_TRUE(quantum_test_file_exists(expected_files[index]));
    }

    manifest_json = quantum_test_read_text_file(".tmp/quantum_archive_workspace/asset_manifest.json");
    foundation_json = quantum_test_read_text_file(".tmp/quantum_archive_workspace/foundation_packet.json");
    public_example_catalog_json =
        quantum_test_read_text_file(".tmp/quantum_archive_workspace/public_example_catalog.json");
    artifact_inventory_json =
        quantum_test_read_text_file(".tmp/quantum_archive_workspace/workspace_artifacts.json");
    compare_reports_json = quantum_test_read_text_file(
        ".tmp/quantum_archive_workspace/workspace_artifact_compare_reports.json");
    bundle_json =
        quantum_test_read_text_file(".tmp/quantum_archive_workspace/workspace_bundles/example.teaching.bell.json");
    ASSERT_NOT_NULL(manifest_json);
    ASSERT_NOT_NULL(foundation_json);
    ASSERT_NOT_NULL(public_example_catalog_json);
    ASSERT_NOT_NULL(artifact_inventory_json);
    ASSERT_NOT_NULL(compare_reports_json);
    ASSERT_NOT_NULL(bundle_json);
    ASSERT_NOT_NULL(strstr(manifest_json, "\"asset_name\": \"quantum_public_examples\""));
    ASSERT_NOT_NULL(strstr(manifest_json, "\"sha256\": \""));
    ASSERT_NOT_NULL(strstr(foundation_json, "\"workspace_entry\": {"));
    ASSERT_NOT_NULL(strstr(foundation_json, "\"freeze_readiness_report\": {"));
    ASSERT_NOT_NULL(strstr(foundation_json, "\"cross_module_readiness_report\": {"));
    ASSERT_NOT_NULL(
        strstr(public_example_catalog_json, "\"example_id\": \"example.teaching.bell\""));
    ASSERT_NOT_NULL(
        strstr(public_example_catalog_json, "\"scenario\": \"variational_quantum_chemistry\""));
    ASSERT_NOT_NULL(strstr(artifact_inventory_json, "\"asset_id\": \"measurement.teaching.bell.v1\""));
    ASSERT_NOT_NULL(strstr(artifact_inventory_json, "\"source_kind\": \"public_example\""));
    ASSERT_NOT_NULL(strstr(compare_reports_json, "\"left_asset_id\": \"measurement.teaching.bell.v1\""));
    ASSERT_NOT_NULL(strstr(compare_reports_json, "\"right_asset_id\": \"measurement.vqe.h2.iter12.v1\""));
    ASSERT_NOT_NULL(strstr(compare_reports_json, "\"same_source_kind\": true"));
    ASSERT_NOT_NULL(strstr(bundle_json, "\"workspace_artifact_compare_reports\": ["));
    ASSERT_NOT_NULL(strstr(bundle_json, "\"right_asset_id\": \"measurement.vqe.h2.iter12.v1\""));
    hala_free(manifest_json);
    hala_free(foundation_json);
    hala_free(public_example_catalog_json);
    hala_free(artifact_inventory_json);
    hala_free(compare_reports_json);
    hala_free(bundle_json);
    PASS();
}

TEST(quantum_archive_workspace_flows_through_shared_memory_stats) {
    const char* root_path = ".tmp/quantum_archive_workspace_stats";
    hala_mem_stats_t before;
    hala_mem_stats_t after;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(hala_quantum_archive_workspace(root_path), HALA_OK);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.alloc_count > before.alloc_count);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes > 0);
    ASSERT_TRUE(after.peak_bytes >= after.bytes_allocated);
    PASS();
}

TEST(quantum_density_matrix_noise_template_propagates_amplitude_damping) {
    hala_quantum_state_config_t state_config;
    hala_quantum_noise_template_config_t noise_config;
    hala_quantum_state_t* state = NULL;
    hala_quantum_noise_template_t* noise_template = NULL;
    hala_quantum_noise_propagation_report_t report;
    hala_dense_desc_t dense;
    hala_complex128_t matrix[4];
    hala_complex128_t* values;
    char buffer[1024];
    int32_t target_qubits[1] = {0};
    int32_t written = 0;

    memset(&state_config, 0, sizeof(state_config));
    memset(&noise_config, 0, sizeof(noise_config));
    memset(&report, 0, sizeof(report));
    memset(&dense, 0, sizeof(dense));
    memset(matrix, 0, sizeof(matrix));
    memset(buffer, 0, sizeof(buffer));

    matrix[3] = quantum_test_complex(1.0, 0.0);
    state_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                                  HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
                                                  "state.runtime.amplitude_density.v1",
                                                  "runtime_amplitude_density_state",
                                                  "gate_noise_simulation",
                                                  "gate_noise_simulation",
                                                  "quantum.noise.runtime");
    state_config.qubit_count = 1;
    state = hala_quantum_density_matrix_create(&state_config, matrix, 2, 2);
    ASSERT_NOT_NULL(state);

    noise_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_NOISE_TEMPLATE,
                                                  HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
                                                  "noise.runtime.amplitude.v1",
                                                  "runtime_amplitude_damping",
                                                  "gate_noise_simulation",
                                                  "gate_noise_simulation",
                                                  "quantum.noise.runtime");
    noise_config.channel = HALA_QUANTUM_NOISE_AMPLITUDE_DAMPING;
    noise_config.qubit_arity = 1;
    noise_config.parameter_capacity = 1;
    noise_config.diagnostic_capacity = 2;
    noise_template = hala_quantum_noise_template_create(&noise_config);
    ASSERT_NOT_NULL(noise_template);
    ASSERT_EQ(hala_quantum_noise_template_set_parameter(
                  noise_template, 0, "gamma", 0.25, 0.0, 1.0),
              HALA_OK);
    ASSERT_EQ(hala_quantum_noise_template_append_diagnostic(noise_template,
                                                            "amplitude.gamma",
                                                            HALA_OK,
                                                            0.25,
                                                            "amplitude damping configured"),
              HALA_OK);

    ASSERT_EQ(hala_quantum_state_apply_noise_template(
                  state, target_qubits, 1, noise_template, &report),
              HALA_OK);
    ASSERT_EQ(report.status, HALA_OK);
    ASSERT_EQ(report.channel, HALA_QUANTUM_NOISE_AMPLITUDE_DAMPING);
    ASSERT_EQ(report.kraus_term_count, 2);
    ASSERT_NEAR(report.input_trace_real, 1.0, 1.0e-12);
    ASSERT_NEAR(report.output_trace_real, 1.0, 1.0e-12);
    ASSERT_NEAR(report.output_purity_hint, 0.625, 1.0e-12);
    ASSERT_TRUE((state->flags & HALA_QUANTUM_STATE_FLAG_NOISE_AWARE) != 0u);

    ASSERT_EQ(hala_quantum_state_get_dense_desc(state, &dense), HALA_OK);
    values = (hala_complex128_t*)dense.data;
    ASSERT_NEAR(values[0].real, 0.25, 1.0e-12);
    ASSERT_NEAR(values[0].imag, 0.0, 1.0e-12);
    ASSERT_NEAR(values[1].real, 0.0, 1.0e-12);
    ASSERT_NEAR(values[1].imag, 0.0, 1.0e-12);
    ASSERT_NEAR(values[2].real, 0.0, 1.0e-12);
    ASSERT_NEAR(values[2].imag, 0.0, 1.0e-12);
    ASSERT_NEAR(values[3].real, 0.75, 1.0e-12);
    ASSERT_NEAR(values[3].imag, 0.0, 1.0e-12);

    ASSERT_EQ(hala_quantum_noise_propagation_report_format(
                  &report, buffer, (int32_t)sizeof(buffer), &written),
              HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_NOT_NULL(strstr(buffer, "channel=amplitude_damping"));
    ASSERT_NOT_NULL(strstr(buffer, "noise_template_id=noise.runtime.amplitude.v1"));

    hala_quantum_noise_template_release(noise_template);
    hala_quantum_state_release(state);
    PASS();
}

TEST(quantum_density_matrix_noise_template_rejects_readout_channel) {
    hala_quantum_state_config_t state_config;
    hala_quantum_noise_template_config_t noise_config;
    hala_quantum_state_t* state = NULL;
    hala_quantum_noise_template_t* noise_template = NULL;
    hala_quantum_noise_propagation_report_t report;
    hala_dense_desc_t dense;
    hala_complex128_t matrix[16];
    hala_complex128_t* values;
    int32_t target_qubits[2] = {0, 1};

    memset(&state_config, 0, sizeof(state_config));
    memset(&noise_config, 0, sizeof(noise_config));
    memset(&report, 0, sizeof(report));
    memset(&dense, 0, sizeof(dense));
    memset(matrix, 0, sizeof(matrix));

    matrix[0] = quantum_test_complex(1.0, 0.0);
    state_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                                  HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
                                                  "state.runtime.readout_density.v1",
                                                  "runtime_readout_density_state",
                                                  "gate_noise_simulation",
                                                  "measurement_sampling",
                                                  "quantum.noise.runtime");
    state_config.qubit_count = 2;
    state = hala_quantum_density_matrix_create(&state_config, matrix, 4, 4);
    ASSERT_NOT_NULL(state);

    noise_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_NOISE_TEMPLATE,
                                                  HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
                                                  "noise.runtime.readout.v1",
                                                  "runtime_readout_noise",
                                                  "gate_noise_simulation",
                                                  "measurement_sampling",
                                                  "quantum.noise.runtime");
    noise_config.channel = HALA_QUANTUM_NOISE_READOUT;
    noise_config.qubit_arity = 2;
    noise_config.parameter_capacity = 2;
    noise_config.diagnostic_capacity = 1;
    noise_template = hala_quantum_noise_template_create(&noise_config);
    ASSERT_NOT_NULL(noise_template);
    ASSERT_EQ(hala_quantum_noise_template_set_parameter(
                  noise_template, 0, "p01", 0.01, 0.0, 1.0),
              HALA_OK);
    ASSERT_EQ(hala_quantum_noise_template_set_parameter(
                  noise_template, 1, "p10", 0.015, 0.0, 1.0),
              HALA_OK);

    ASSERT_EQ(hala_quantum_state_apply_noise_template(
                  state, target_qubits, 2, noise_template, &report),
              (hala_status_t)HALA_ERR_UNSUPPORTED);
    ASSERT_EQ(report.status, (hala_status_t)HALA_ERR_UNSUPPORTED);
    ASSERT_NOT_NULL(strstr(report.message, "measurement synthesis"));
    ASSERT_TRUE((state->flags & HALA_QUANTUM_STATE_FLAG_NOISE_AWARE) == 0u);

    ASSERT_EQ(hala_quantum_state_get_dense_desc(state, &dense), HALA_OK);
    values = (hala_complex128_t*)dense.data;
    ASSERT_NEAR(values[0].real, 1.0, 1.0e-12);
    ASSERT_NEAR(values[0].imag, 0.0, 1.0e-12);
    ASSERT_NEAR(values[15].real, 0.0, 1.0e-12);
    ASSERT_NEAR(values[15].imag, 0.0, 1.0e-12);

    hala_quantum_noise_template_release(noise_template);
    hala_quantum_state_release(state);
    PASS();
}

TEST(quantum_density_matrix_validation_rejects_non_hermitian_and_negative_diagonal) {
    hala_quantum_state_config_t state_config;
    hala_quantum_state_summary_t summary;
    hala_quantum_diagnostic_record_t diagnostics;
    hala_quantum_state_t* state = NULL;
    hala_complex128_t matrix[4];

    memset(&state_config, 0, sizeof(state_config));
    memset(&summary, 0, sizeof(summary));
    memset(&diagnostics, 0, sizeof(diagnostics));
    memset(matrix, 0, sizeof(matrix));

    state_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                                  HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
                                                  "state.runtime.invalid_density.hermitian.v1",
                                                  "runtime_invalid_density_hermitian",
                                                  "gate_noise_simulation",
                                                  "gate_noise_simulation",
                                                  "quantum.noise.runtime");
    state_config.qubit_count = 1;

    matrix[0] = quantum_test_complex(1.0, 0.0);
    matrix[1] = quantum_test_complex(0.25, 0.5);
    matrix[2] = quantum_test_complex(0.25, 0.5);
    matrix[3] = quantum_test_complex(0.0, 0.0);
    state = hala_quantum_density_matrix_create(&state_config, matrix, 2, 2);
    ASSERT_NOT_NULL(state);
    ASSERT_EQ(hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &summary, &diagnostics),
              HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_EQ(diagnostics.last_status, HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_NOT_NULL(strstr(diagnostics.message, "Hermitian"));
    hala_quantum_state_release(state);

    memset(&summary, 0, sizeof(summary));
    memset(&diagnostics, 0, sizeof(diagnostics));
    memset(matrix, 0, sizeof(matrix));

    matrix[0] = quantum_test_complex(1.1, 0.0);
    matrix[3] = quantum_test_complex(-0.1, 0.0);
    state = hala_quantum_density_matrix_create(&state_config, matrix, 2, 2);
    ASSERT_NOT_NULL(state);
    ASSERT_EQ(hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &summary, &diagnostics),
              HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_EQ(diagnostics.last_status, HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_NOT_NULL(strstr(diagnostics.message, "nonnegative"));
    hala_quantum_state_release(state);
    PASS();
}

TEST(quantum_sparse_state_validation_rejects_duplicate_unsorted_and_zero_terms) {
    hala_quantum_state_config_t state_config;
    hala_quantum_state_summary_t summary;
    hala_quantum_diagnostic_record_t diagnostics;
    hala_quantum_state_t* state = NULL;
    int64_t duplicate_indices[2] = {1, 1};
    int64_t unsorted_indices[2] = {2, 1};
    int64_t zero_index[1] = {1};
    hala_complex128_t nonzero_amplitudes[2];
    hala_complex128_t zero_amplitude[1];

    memset(&state_config, 0, sizeof(state_config));
    memset(&summary, 0, sizeof(summary));
    memset(&diagnostics, 0, sizeof(diagnostics));
    memset(nonzero_amplitudes, 0, sizeof(nonzero_amplitudes));
    memset(zero_amplitude, 0, sizeof(zero_amplitude));

    state_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                                  HALA_QUANTUM_STORAGE_SPARSE_STATE,
                                                  "state.runtime.invalid_sparse.v1",
                                                  "runtime_invalid_sparse",
                                                  "variational_algorithm_experiment",
                                                  "variational_algorithm_experiment",
                                                  "quantum.sparse.runtime");
    state_config.qubit_count = 2;

    nonzero_amplitudes[0] = quantum_test_complex(0.0, 1.0);
    nonzero_amplitudes[1] = quantum_test_complex(1.0, 0.0);

    state = hala_quantum_sparse_state_create(&state_config, duplicate_indices, nonzero_amplitudes, 2);
    ASSERT_NOT_NULL(state);
    ASSERT_EQ(hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &summary, &diagnostics),
              HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_EQ(diagnostics.last_status, HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_NOT_NULL(strstr(diagnostics.message, "duplicate"));
    hala_quantum_state_release(state);

    memset(&summary, 0, sizeof(summary));
    memset(&diagnostics, 0, sizeof(diagnostics));

    state = hala_quantum_sparse_state_create(&state_config, unsorted_indices, nonzero_amplitudes, 2);
    ASSERT_NOT_NULL(state);
    ASSERT_EQ(hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &summary, &diagnostics),
              HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_EQ(diagnostics.last_status, HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_NOT_NULL(strstr(diagnostics.message, "strictly increasing"));
    hala_quantum_state_release(state);

    memset(&summary, 0, sizeof(summary));
    memset(&diagnostics, 0, sizeof(diagnostics));

    state = hala_quantum_sparse_state_create(&state_config, zero_index, zero_amplitude, 1);
    ASSERT_NOT_NULL(state);
    ASSERT_EQ(hala_quantum_state_validate(state, HALA_QUANTUM_VALIDATE_ALL, &summary, &diagnostics),
              HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_EQ(diagnostics.last_status, HALA_QUANTUM_ERR_VALIDATION);
    ASSERT_NOT_NULL(strstr(diagnostics.message, "zero-amplitude"));
    hala_quantum_state_release(state);
    PASS();
}

TEST(quantum_measurement_archive_preserves_snapshot_parent_and_rejects_out_of_range_outcomes) {
    hala_quantum_state_config_t state_config;
    hala_quantum_measurement_archive_config_t archive_config;
    hala_quantum_state_t* state = NULL;
    hala_quantum_snapshot_t* snapshot = NULL;
    hala_quantum_measurement_archive_t* archive = NULL;
    hala_complex128_t amplitudes[4];

    memset(&state_config, 0, sizeof(state_config));
    memset(&archive_config, 0, sizeof(archive_config));
    memset(amplitudes, 0, sizeof(amplitudes));

    amplitudes[0] = quantum_test_complex(1.0, 0.0);
    state_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                                  HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                  "state.runtime.measurement_bounds.v1",
                                                  "measurement_bounds_state",
                                                  "circuit_modeling_validation",
                                                  "measurement_contract",
                                                  "quantum.measurement.runtime");
    state_config.qubit_count = 2;
    state = hala_quantum_state_vector_create(&state_config, amplitudes, 4);
    ASSERT_NOT_NULL(state);

    snapshot = hala_quantum_snapshot_create(state,
                                            "snapshot.runtime.measurement_bounds.step1.v1",
                                            1,
                                            0,
                                            NULL);
    ASSERT_NOT_NULL(snapshot);

    archive_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE,
                                                    HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                    "measurement.runtime.measurement_bounds.v1",
                                                    "measurement_bounds_archive",
                                                    "measurement_sampling",
                                                    "measurement_contract",
                                                    "quantum.measurement.runtime");
    archive_config.qubit_count = 2;
    archive_config.capacity = 4;
    archive = hala_quantum_measurement_archive_create(&archive_config);
    ASSERT_NOT_NULL(archive);
    ASSERT_EQ(
        hala_quantum_measurement_archive_bind_snapshot(archive, snapshot, "computational"),
        HALA_OK);
    ASSERT_EQ(strcmp(archive->source_state_id, "state.runtime.measurement_bounds.v1"), 0);
    ASSERT_EQ(hala_quantum_measurement_archive_add(archive, 4u, 1024, 0.0),
              HALA_QUANTUM_ERR_OUT_OF_RANGE);
    ASSERT_EQ(archive->diagnostics.last_status, HALA_QUANTUM_ERR_OUT_OF_RANGE);
    ASSERT_NOT_NULL(strstr(archive->diagnostics.message, "out of range"));
    ASSERT_EQ(hala_quantum_measurement_archive_add(archive, 0u, 1024, 1.0), HALA_OK);
    ASSERT_EQ(hala_quantum_measurement_archive_add(archive, 3u, 1024, -1.0), HALA_OK);
    ASSERT_EQ(hala_quantum_measurement_archive_finalize(archive, state), HALA_OK);
    ASSERT_EQ(strcmp(archive->source_state_id, "state.runtime.measurement_bounds.v1"), 0);
    ASSERT_EQ(strcmp(archive->metadata.version_trace.parent_asset_id,
                     "snapshot.runtime.measurement_bounds.step1.v1"),
              0);

    hala_quantum_measurement_archive_release(archive);
    hala_quantum_snapshot_release(snapshot);
    hala_quantum_state_release(state);
    PASS();
}

TEST(quantum_measurement_archive_rejects_source_state_lineage_mismatch_after_snapshot_bind) {
    hala_quantum_state_config_t primary_config;
    hala_quantum_state_config_t alternate_config;
    hala_quantum_measurement_archive_config_t archive_config;
    hala_quantum_state_t* primary_state = NULL;
    hala_quantum_state_t* alternate_state = NULL;
    hala_quantum_snapshot_t* snapshot = NULL;
    hala_quantum_measurement_archive_t* archive = NULL;
    hala_complex128_t amplitudes[4];

    memset(&primary_config, 0, sizeof(primary_config));
    memset(&alternate_config, 0, sizeof(alternate_config));
    memset(&archive_config, 0, sizeof(archive_config));
    memset(amplitudes, 0, sizeof(amplitudes));

    amplitudes[0] = quantum_test_complex(1.0, 0.0);
    primary_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                                    HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                    "state.runtime.measurement_lineage.primary.v1",
                                                    "measurement_lineage_primary_state",
                                                    "circuit_modeling_validation",
                                                    "measurement_contract",
                                                    "quantum.measurement.runtime");
    primary_config.qubit_count = 2;
    primary_state = hala_quantum_state_vector_create(&primary_config, amplitudes, 4);
    ASSERT_NOT_NULL(primary_state);

    amplitudes[0] = quantum_test_complex(0.0, 0.0);
    amplitudes[1] = quantum_test_complex(1.0, 0.0);
    alternate_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                                      HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                      "state.runtime.measurement_lineage.alternate.v1",
                                                      "measurement_lineage_alternate_state",
                                                      "circuit_modeling_validation",
                                                      "measurement_contract",
                                                      "quantum.measurement.runtime");
    alternate_config.qubit_count = 2;
    alternate_state = hala_quantum_state_vector_create(&alternate_config, amplitudes, 4);
    ASSERT_NOT_NULL(alternate_state);

    snapshot = hala_quantum_snapshot_create(primary_state,
                                            "snapshot.runtime.measurement_lineage.step1.v1",
                                            1,
                                            0,
                                            NULL);
    ASSERT_NOT_NULL(snapshot);

    archive_config.metadata = quantum_test_metadata(
        HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE,
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        "measurement.runtime.measurement_lineage.v1",
        "measurement_lineage_archive",
        "measurement_sampling",
        "measurement_contract",
        "quantum.measurement.runtime");
    archive_config.qubit_count = 2;
    archive_config.capacity = 4;
    archive = hala_quantum_measurement_archive_create(&archive_config);
    ASSERT_NOT_NULL(archive);
    ASSERT_EQ(
        hala_quantum_measurement_archive_bind_snapshot(archive, snapshot, "computational"),
        HALA_OK);
    ASSERT_EQ(strcmp(archive->source_state_id, primary_state->metadata.asset_id), 0);
    ASSERT_EQ(hala_quantum_measurement_archive_add(archive, 0u, 512, 1.0), HALA_OK);
    ASSERT_EQ(hala_quantum_measurement_archive_add(archive, 3u, 512, -1.0), HALA_OK);
    ASSERT_EQ(hala_quantum_measurement_archive_finalize(archive, alternate_state),
              HALA_QUANTUM_ERR_STORAGE_MISMATCH);
    ASSERT_EQ(archive->diagnostics.last_status, HALA_QUANTUM_ERR_STORAGE_MISMATCH);
    ASSERT_NOT_NULL(strstr(archive->diagnostics.message, "source state mismatch"));
    ASSERT_EQ(strcmp(archive->source_state_id, primary_state->metadata.asset_id), 0);
    ASSERT_EQ(strcmp(archive->metadata.version_trace.parent_asset_id,
                     "snapshot.runtime.measurement_lineage.step1.v1"),
              0);

    hala_quantum_measurement_archive_release(archive);
    hala_quantum_snapshot_release(snapshot);
    hala_quantum_state_release(alternate_state);
    hala_quantum_state_release(primary_state);
    PASS();
}

TEST(quantum_runtime_chain_builds_traceable_bell_bundle) {
    hala_quantum_state_config_t state_config;
    hala_quantum_circuit_package_config_t package_config;
    hala_quantum_measurement_archive_config_t archive_config;
    hala_quantum_noise_template_config_t noise_config;
    hala_quantum_variational_record_config_t variational_config;
    hala_quantum_state_t* state;
    hala_quantum_snapshot_t* snapshot;
    hala_quantum_measurement_archive_t* archive;
    hala_quantum_noise_template_t* noise_template;
    hala_quantum_variational_record_t* record;
    hala_quantum_circuit_package_t* package;
    hala_quantum_metadata_t parsed_metadata;
    hala_quantum_gate_update_report_t gate_report;
    hala_quantum_rewrite_stage_trace_t trace;
    hala_dense_desc_t dense;
    hala_complex128_t amplitudes[4];
    hala_complex128_t hadamard[4];
    hala_complex128_t cnot_lsb_control[16];
    double initial_parameters[2] = {0.0, 0.1};
    double candidate_parameters[2] = {0.25, -0.5};
    double inv_sqrt2 = 1.0 / sqrt(2.0);
    int32_t h_targets[1] = {0};
    int32_t cx_targets[2] = {0, 1};
    char header[8192];
    char format_buffer[4096];
    int32_t written = 0;
    const hala_complex128_t* values;

    memset(&state_config, 0, sizeof(state_config));
    memset(&package_config, 0, sizeof(package_config));
    memset(&archive_config, 0, sizeof(archive_config));
    memset(&noise_config, 0, sizeof(noise_config));
    memset(&variational_config, 0, sizeof(variational_config));
    memset(&parsed_metadata, 0, sizeof(parsed_metadata));
    memset(&gate_report, 0, sizeof(gate_report));
    memset(&trace, 0, sizeof(trace));
    memset(&dense, 0, sizeof(dense));
    memset(amplitudes, 0, sizeof(amplitudes));
    memset(hadamard, 0, sizeof(hadamard));
    memset(cnot_lsb_control, 0, sizeof(cnot_lsb_control));
    memset(header, 0, sizeof(header));
    memset(format_buffer, 0, sizeof(format_buffer));

    amplitudes[0] = quantum_test_complex(1.0, 0.0);
    hadamard[0] = quantum_test_complex(inv_sqrt2, 0.0);
    hadamard[1] = quantum_test_complex(inv_sqrt2, 0.0);
    hadamard[2] = quantum_test_complex(inv_sqrt2, 0.0);
    hadamard[3] = quantum_test_complex(-inv_sqrt2, 0.0);
    cnot_lsb_control[0] = quantum_test_complex(1.0, 0.0);
    cnot_lsb_control[7] = quantum_test_complex(1.0, 0.0);
    cnot_lsb_control[10] = quantum_test_complex(1.0, 0.0);
    cnot_lsb_control[13] = quantum_test_complex(1.0, 0.0);

    state_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                                  HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                  "state.runtime.bell.v1",
                                                  "runtime_bell_state",
                                                  "circuit_modeling_validation",
                                                  "runtime_chain",
                                                  "quantum.state.runtime");
    state_config.qubit_count = 2;
    state = hala_quantum_state_vector_create(&state_config, amplitudes, 4);
    ASSERT_NOT_NULL(state);
    ASSERT_EQ_I64(state->summary.basis_size, 4);
    ASSERT_NEAR(state->summary.norm_l2_sq, 1.0, 1.0e-12);
    ASSERT_EQ(strcmp(state->metadata.workflow_lanes_csv, "circuit_modeling_validation"), 0);

    package_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_CIRCUIT_PACKAGE,
                                                    HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                    "package.runtime.bell.v1",
                                                    "runtime_bell_package",
                                                    "circuit_modeling_validation",
                                                    "runtime_chain",
                                                    "quantum.circuit.runtime");
    package_config.qubit_count = 2;
    package_config.operation_count = 0;
    package_config.rewrite_stage_count = 2;
    package_config.interop_flags =
        HALA_QUANTUM_CIRCUIT_INTEROP_OPENQASM3 | HALA_QUANTUM_CIRCUIT_INTEROP_QIR;
    package_config.integration_flags =
        HALA_QUANTUM_CIRCUIT_INTEGRATION_WORKSPACE |
        HALA_QUANTUM_CIRCUIT_INTEGRATION_REPORTING;
    package = hala_quantum_circuit_package_create(&package_config);
    ASSERT_NOT_NULL(package);
    ASSERT_EQ(
        hala_quantum_circuit_package_set_entries(package,
                                                 "workspace/quantum/tests/runtime_bell",
                                                 "runtime_bell.qasm",
                                                 "runtime_bell.qir",
                                                 "rewrite.runtime.bell"),
        HALA_OK);
    ASSERT_EQ(hala_quantum_circuit_package_bind_state(package, state), HALA_OK);
    ASSERT_EQ(strcmp(state->metadata.circuit_package.package_id, "package.runtime.bell.v1"), 0);
    ASSERT_EQ(strcmp(package->state_asset_id, "state.runtime.bell.v1"), 0);

    ASSERT_EQ(hala_quantum_state_apply_dense_gate(state,
                                                  h_targets,
                                                  1,
                                                  hadamard,
                                                  HALA_SCALAR_C128,
                                                  4,
                                                  "h_layer",
                                                  &gate_report),
              HALA_OK);
    ASSERT_EQ(gate_report.status, HALA_OK);
    ASSERT_EQ(gate_report.target_count, 1);
    ASSERT_EQ(gate_report.used_fallback, 1);
    ASSERT_NEAR(gate_report.output_norm_l2_sq, 1.0, 1.0e-12);
    ASSERT_EQ(
        hala_quantum_circuit_package_append_rewrite_stage(package,
                                                          "h_layer",
                                                          "prepare superposition",
                                                          1,
                                                          &gate_report),
        HALA_OK);

    ASSERT_EQ(hala_quantum_state_apply_dense_gate(state,
                                                  cx_targets,
                                                  2,
                                                  cnot_lsb_control,
                                                  HALA_SCALAR_C128,
                                                  16,
                                                  "cx_layer",
                                                  &gate_report),
              HALA_OK);
    ASSERT_EQ(gate_report.status, HALA_OK);
    ASSERT_EQ(gate_report.target_count, 2);
    ASSERT_TRUE(gate_report.multiply_accumulate_count > 0);
    ASSERT_EQ(
        hala_quantum_circuit_package_append_rewrite_stage(package,
                                                          "cx_layer",
                                                          "entangle pair",
                                                          2,
                                                          &gate_report),
        HALA_OK);
    ASSERT_TRUE(hala_quantum_circuit_package_rewrite_trace_count(package) == 2u);

    ASSERT_EQ(hala_quantum_state_get_dense_desc(state, &dense), HALA_OK);
    values = (const hala_complex128_t*)dense.data;
    ASSERT_NEAR(values[0].real, inv_sqrt2, 1.0e-12);
    ASSERT_NEAR(values[0].imag, 0.0, 1.0e-12);
    ASSERT_NEAR(values[1].real, 0.0, 1.0e-12);
    ASSERT_NEAR(values[1].imag, 0.0, 1.0e-12);
    ASSERT_NEAR(values[2].real, 0.0, 1.0e-12);
    ASSERT_NEAR(values[2].imag, 0.0, 1.0e-12);
    ASSERT_NEAR(values[3].real, inv_sqrt2, 1.0e-12);
    ASSERT_NEAR(values[3].imag, 0.0, 1.0e-12);
    ASSERT_NEAR(state->summary.norm_l2_sq, 1.0, 1.0e-12);

    ASSERT_EQ(hala_quantum_circuit_package_rewrite_trace_get(package, 1u, &trace), HALA_OK);
    ASSERT_EQ_I64(trace.stage_index, 1);
    ASSERT_EQ_I64(trace.operation_count_before, 1);
    ASSERT_EQ_I64(trace.operation_count_after, 2);
    ASSERT_EQ(trace.target_count, 2);
    ASSERT_EQ(trace.used_fallback, 1);
    ASSERT_EQ(strcmp(trace.stage_id, "cx_layer"), 0);
    ASSERT_EQ(hala_quantum_rewrite_stage_trace_format(&trace,
                                                      format_buffer,
                                                      (int32_t)sizeof(format_buffer),
                                                      &written),
              HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_NOT_NULL(strstr(format_buffer, "stage_id=cx_layer"));
    ASSERT_EQ(hala_quantum_gate_update_report_format(&gate_report,
                                                     format_buffer,
                                                     (int32_t)sizeof(format_buffer),
                                                     &written),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(format_buffer, "rewrite_stage_id=cx_layer"));

    snapshot = hala_quantum_snapshot_create(state,
                                            "snapshot.runtime.bell.step2.v1",
                                            2,
                                            17,
                                            NULL);
    ASSERT_NOT_NULL(snapshot);
    ASSERT_EQ(hala_quantum_snapshot_bind_circuit_package(snapshot, package), HALA_OK);
    ASSERT_EQ(strcmp(snapshot->source_state_id, "state.runtime.bell.v1"), 0);
    ASSERT_EQ(strcmp(snapshot->metadata.circuit_package.package_id, "package.runtime.bell.v1"), 0);
    ASSERT_EQ(hala_quantum_snapshot_write_header(snapshot,
                                                 header,
                                                 (int32_t)sizeof(header),
                                                 &written),
              HALA_OK);
    ASSERT_TRUE(written > 0);
    ASSERT_NOT_NULL(strstr(header, "source_state_id=state.runtime.bell.v1"));
    ASSERT_NOT_NULL(strstr(header, "circuit_package_id=package.runtime.bell.v1"));
    ASSERT_NOT_NULL(strstr(header, "workflow_lanes=circuit_modeling_validation"));

    archive_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE,
                                                    HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                    "measurement.runtime.bell.v1",
                                                    "runtime_bell_measurements",
                                                    "measurement_sampling",
                                                    "runtime_chain",
                                                    "quantum.measurement.runtime");
    archive_config.qubit_count = 2;
    archive_config.capacity = 4;
    archive = hala_quantum_measurement_archive_create(&archive_config);
    ASSERT_NOT_NULL(archive);
    ASSERT_EQ(
        hala_quantum_measurement_archive_bind_snapshot(archive, snapshot, "computational"),
        HALA_OK);
    ASSERT_EQ(strcmp(archive->metadata.workflow_tag, "measurement_sampling"), 0);
    ASSERT_EQ(strcmp(archive->source_state_id, "state.runtime.bell.v1"), 0);
    ASSERT_NOT_NULL(strstr(archive->metadata.workflow_lanes_csv, "measurement_sampling"));
    ASSERT_NOT_NULL(strstr(archive->metadata.workflow_lanes_csv, "circuit_modeling_validation"));
    ASSERT_EQ(hala_quantum_measurement_archive_add(archive, 0u, 1024, 1.0), HALA_OK);
    ASSERT_EQ(hala_quantum_measurement_archive_add(archive, 3u, 1024, -1.0), HALA_OK);
    ASSERT_EQ(hala_quantum_measurement_archive_finalize(archive, state), HALA_OK);
    ASSERT_EQ_I64(archive->shot_count, 2048);
    ASSERT_NEAR(archive->bins[0].probability, 0.5, 1.0e-12);
    ASSERT_NEAR(archive->bins[1].probability, 0.5, 1.0e-12);
    ASSERT_TRUE(archive->diagnostics.sampling_confidence > 0.95);
    ASSERT_EQ(hala_quantum_measurement_archive_write_header(archive,
                                                            header,
                                                            (int32_t)sizeof(header),
                                                            &written),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(header, "basis_tag=computational"));
    ASSERT_NOT_NULL(strstr(header, "shot_count=2048"));
    ASSERT_NOT_NULL(strstr(header, "source_state_id=state.runtime.bell.v1"));
    ASSERT_NOT_NULL(strstr(header, "workflow_tag=measurement_sampling"));
    ASSERT_NOT_NULL(
        strstr(header, "workflow_lanes=measurement_sampling,circuit_modeling_validation"));

    noise_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_NOISE_TEMPLATE,
                                                  HALA_QUANTUM_STORAGE_DENSITY_MATRIX,
                                                  "noise.runtime.readout.v1",
                                                  "runtime_readout_noise",
                                                  "gate_noise_simulation",
                                                  "runtime_chain",
                                                  "quantum.noise.runtime");
    noise_config.channel = HALA_QUANTUM_NOISE_READOUT;
    noise_config.qubit_arity = 2;
    noise_config.parameter_capacity = 2;
    noise_config.diagnostic_capacity = 2;
    noise_template = hala_quantum_noise_template_create(&noise_config);
    ASSERT_NOT_NULL(noise_template);
    ASSERT_EQ(hala_quantum_noise_template_set_parameter(
                  noise_template,
                  0,
                  "readout_error",
                  0.01,
                  0.0,
                  0.05),
              HALA_OK);
    ASSERT_EQ(hala_quantum_noise_template_append_diagnostic(
                  noise_template,
                  "readout.bias",
                  HALA_OK,
                  0.01,
                  "readout bias within tolerance"),
              HALA_OK);
    ASSERT_EQ(hala_quantum_noise_template_set_bridge_policy(
                  noise_template,
                  "qiskit cross-check only",
                  "retire external noise bridge before first usable",
                  "HaLa noise diagnostics cover public workflows"),
              HALA_OK);
    ASSERT_EQ(noise_template->parameter_count, 1);
    ASSERT_EQ(noise_template->diagnostic_count, 1);
    ASSERT_EQ(hala_quantum_noise_template_write_header(noise_template,
                                                       header,
                                                       (int32_t)sizeof(header),
                                                       &written),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(header, "parameter_count=1"));
    ASSERT_NOT_NULL(strstr(header, "bridge_scope=qiskit cross-check only"));

    variational_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_VARIATIONAL_RECORD,
                                                        HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                        "variational.runtime.bell.v1",
                                                        "runtime_bell_variational",
                                                        "variational_algorithm_experiment",
                                                        "runtime_chain",
                                                        "quantum.variational.runtime");
    variational_config.parameter_count = 2;
    variational_config.iteration_capacity = 4;
    record = hala_quantum_variational_record_create(&variational_config, initial_parameters);
    ASSERT_NOT_NULL(record);
    ASSERT_EQ(hala_quantum_variational_record_append(record,
                                                     0.125,
                                                     0.05,
                                                     candidate_parameters,
                                                     2048.0),
              HALA_OK);
    ASSERT_EQ(hala_quantum_variational_record_bind_snapshot(record,
                                                            snapshot->metadata.asset_id),
              HALA_OK);
    ASSERT_EQ(hala_quantum_variational_record_bind_measurement_archive(record, archive),
              HALA_OK);
    ASSERT_EQ(
        hala_quantum_variational_record_bind_circuit_package(record, package, "cobyla"),
        HALA_OK);
    ASSERT_EQ(hala_quantum_circuit_package_bind_variational_record(package, record), HALA_OK);
    ASSERT_NEAR(record->best_objective, 0.125, 1.0e-12);
    ASSERT_EQ_I64(record->best_iteration, 0);
    ASSERT_EQ(strcmp(record->best_snapshot_id, "snapshot.runtime.bell.step2.v1"), 0);
    ASSERT_EQ(strcmp(record->measurement_archive_id, "measurement.runtime.bell.v1"), 0);
    ASSERT_EQ(strcmp(record->optimizer_tag, "cobyla"), 0);
    ASSERT_NOT_NULL(strstr(record->metadata.workflow_lanes_csv,
                           "variational_algorithm_experiment"));
    ASSERT_NOT_NULL(strstr(record->metadata.workflow_lanes_csv, "measurement_sampling"));
    ASSERT_NOT_NULL(strstr(record->metadata.workflow_lanes_csv, "circuit_modeling_validation"));
    ASSERT_EQ(hala_quantum_variational_record_write_header(record,
                                                           header,
                                                           (int32_t)sizeof(header),
                                                           &written),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(header, "optimizer_tag=cobyla"));

    ASSERT_EQ(hala_quantum_circuit_package_bind_noise_template(package, noise_template), HALA_OK);
    ASSERT_EQ(hala_quantum_circuit_package_bind_measurement_archive(package, archive), HALA_OK);
    ASSERT_EQ(strcmp(package->noise_template_id, "noise.runtime.readout.v1"), 0);
    ASSERT_EQ(strcmp(package->measurement_archive_id, "measurement.runtime.bell.v1"), 0);
    ASSERT_EQ(strcmp(package->variational_record_id, "variational.runtime.bell.v1"), 0);
    ASSERT_EQ(hala_quantum_circuit_package_write_header(package,
                                                        header,
                                                        (int32_t)sizeof(header),
                                                        &written),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(header, "last_rewrite_stage_id=cx_layer"));
    ASSERT_NOT_NULL(strstr(header, "noise_template_id=noise.runtime.readout.v1"));
    ASSERT_NOT_NULL(strstr(header, "variational_record_id=variational.runtime.bell.v1"));
    ASSERT_NOT_NULL(strstr(package->metadata.workflow_lanes_csv, "circuit_modeling_validation"));
    ASSERT_NOT_NULL(strstr(package->metadata.workflow_lanes_csv, "measurement_sampling"));
    ASSERT_NOT_NULL(strstr(package->metadata.workflow_lanes_csv, "variational_algorithm_experiment"));

    ASSERT_EQ(hala_quantum_metadata_write_header(&state->metadata,
                                                 header,
                                                 (int32_t)sizeof(header),
                                                 &written),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(header, "workflow_lanes=circuit_modeling_validation"));
    ASSERT_NOT_NULL(strstr(header, "object_family=unified_quantum_state"));
    ASSERT_NOT_NULL(strstr(header, "object_role=state_vector"));
    ASSERT_EQ(hala_quantum_metadata_parse_header(header, &parsed_metadata), HALA_OK);
    ASSERT_EQ(parsed_metadata.asset_kind, HALA_QUANTUM_ASSET_STATE);
    ASSERT_EQ(parsed_metadata.storage_kind, HALA_QUANTUM_STORAGE_STATE_VECTOR);
    ASSERT_EQ(strcmp(parsed_metadata.object_family, "unified_quantum_state"), 0);
    ASSERT_EQ(strcmp(parsed_metadata.object_role, "state_vector"), 0);
    ASSERT_EQ(strcmp(parsed_metadata.asset_id, "state.runtime.bell.v1"), 0);
    ASSERT_EQ(strcmp(parsed_metadata.circuit_package.package_id, "package.runtime.bell.v1"), 0);
    ASSERT_EQ(strcmp(parsed_metadata.workflow_lanes_csv, "circuit_modeling_validation"), 0);

    hala_quantum_variational_record_release(record);
    hala_quantum_noise_template_release(noise_template);
    hala_quantum_measurement_archive_release(archive);
    hala_quantum_snapshot_release(snapshot);
    hala_quantum_circuit_package_release(package);
    hala_quantum_state_release(state);
    PASS();
}

TEST(quantum_allocator_helpers_support_topic03_pooling) {
    hala_obj_pool_config_t pool_config;
    hala_obj_pool_t* object_pool = NULL;
    hala_pool_t* arena = NULL;
    hala_quantum_allocator_t allocator;
    hala_quantum_state_config_t state_config;
    hala_quantum_measurement_archive_config_t archive_config;
    hala_quantum_state_t* state = NULL;
    hala_quantum_snapshot_t* snapshot = NULL;
    hala_quantum_measurement_archive_t* archive = NULL;
    hala_frag_stats_t stats;
    hala_complex128_t amplitudes[2];
    size_t arena_bytes;

    memset(&allocator, 0, sizeof(allocator));
    memset(&state_config, 0, sizeof(state_config));
    memset(&archive_config, 0, sizeof(archive_config));
    memset(&stats, 0, sizeof(stats));
    memset(amplitudes, 0, sizeof(amplitudes));

    pool_config = hala_quantum_allocator_object_pool_config();
    ASSERT_TRUE(pool_config.object_size >= sizeof(hala_quantum_state_t));
    ASSERT_TRUE(pool_config.object_size >= sizeof(hala_quantum_snapshot_t));
    ASSERT_TRUE(pool_config.object_size >= sizeof(hala_quantum_measurement_archive_t));
    ASSERT_EQ(pool_config.alignment, HALA_ALIGNMENT);

    arena_bytes = hala_quantum_allocator_recommended_arena_block_size(
        HALA_QUANTUM_STORAGE_STATE_VECTOR,
        1,
        2);
    ASSERT_TRUE(arena_bytes >= 64u * 1024u);

    object_pool = hala_obj_pool_create(&pool_config);
    arena = hala_arena_create(arena_bytes);
    ASSERT_NOT_NULL(object_pool);
    ASSERT_NOT_NULL(arena);

    allocator.object_pool = object_pool;
    allocator.arena = arena;

    amplitudes[0] = quantum_test_complex(1.0, 0.0);

    state_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_STATE,
                                                  HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                  "state.runtime.allocator.v1",
                                                  "allocator_state",
                                                  "circuit_modeling_validation",
                                                  "allocator_chain",
                                                  "quantum.allocator.runtime");
    state_config.qubit_count = 1;
    state_config.allocator = allocator;
    state = hala_quantum_state_vector_create(&state_config, amplitudes, 2);
    ASSERT_NOT_NULL(state);
    ASSERT_TRUE(state->allocator.object_pool == object_pool);
    ASSERT_TRUE(state->allocator.arena == arena);
    ASSERT_EQ((int)hala_obj_pool_active_count(object_pool), 1);
    ASSERT_TRUE(arena->total_used > 0u);

    snapshot = hala_quantum_snapshot_create(state,
                                            "snapshot.runtime.allocator.step1.v1",
                                            1,
                                            1,
                                            &allocator);
    ASSERT_NOT_NULL(snapshot);
    ASSERT_TRUE(snapshot->allocator.object_pool == object_pool);
    ASSERT_EQ((int)hala_obj_pool_active_count(object_pool), 2);

    archive_config.metadata = quantum_test_metadata(HALA_QUANTUM_ASSET_MEASUREMENT_ARCHIVE,
                                                    HALA_QUANTUM_STORAGE_STATE_VECTOR,
                                                    "measurement.runtime.allocator.v1",
                                                    "allocator_measurements",
                                                    "measurement_sampling",
                                                    "allocator_chain",
                                                    "quantum.measurement.allocator");
    archive_config.qubit_count = 1;
    archive_config.capacity = 2;
    archive_config.allocator = allocator;
    archive = hala_quantum_measurement_archive_create(&archive_config);
    ASSERT_NOT_NULL(archive);
    ASSERT_TRUE(archive->allocator.object_pool == object_pool);
    ASSERT_TRUE(archive->allocator.arena == arena);
    ASSERT_EQ((int)hala_obj_pool_active_count(object_pool), 3);

    ASSERT_EQ(hala_quantum_allocator_capture_frag_stats(&allocator, &stats), HALA_OK);
    ASSERT_EQ_I64((int64_t)stats.obj_pool_count, 1);
    ASSERT_EQ_I64((int64_t)stats.obj_pool_active_objects, 3);
    ASSERT_TRUE(stats.obj_pool_total_objects >= stats.obj_pool_active_objects);
    ASSERT_TRUE(stats.global_peak_bytes >= stats.global_bytes_current);

    hala_quantum_measurement_archive_release(archive);
    hala_quantum_snapshot_release(snapshot);
    hala_quantum_state_release(state);
    ASSERT_EQ((int)hala_obj_pool_active_count(object_pool), 0);

    hala_arena_destroy(arena);
    hala_obj_pool_destroy(object_pool);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_quantum_state");
    RUN_TEST(quantum_foundation_packet_is_public_and_quantified);
    RUN_TEST(quantum_foundation_workspace_assets_and_routes_are_public);
    RUN_TEST(quantum_foundation_readiness_report_is_green);
    RUN_TEST(quantum_foundation_contracts_have_stable_text_surfaces);
    RUN_TEST(quantum_state_storage_contracts_freeze_representation_semantics);
    RUN_TEST(quantum_first_usable_progression_and_readiness_are_traceable);
    RUN_TEST(quantum_cross_module_progression_and_readiness_are_traceable);
    RUN_TEST(quantum_foundation_public_examples_and_acceptance_cases_are_queryable);
    RUN_TEST(quantum_workflow_lane_queries_filter_examples_and_acceptance_cases);
    RUN_TEST(quantum_asset_manifest_entries_are_public_and_resolved);
    RUN_TEST(quantum_shared_json_assets_match_c_static_catalogs);
    RUN_TEST(quantum_foundation_workspace_artifacts_cover_public_bundles);
    RUN_TEST(quantum_foundation_workspace_artifacts_cover_acceptance_cases);
    RUN_TEST(quantum_integration_target_routes_filter_workspace_assets_and_artifacts);
    RUN_TEST(quantum_workspace_artifacts_support_semantic_comparison);
    RUN_TEST(quantum_report_json_exports_are_sized_and_canonical);
    RUN_TEST(quantum_filtered_artifact_json_exports_follow_workflow_bundle_and_target_scope);
    RUN_TEST(quantum_foundation_packet_json_embeds_inventory_and_reports);
    RUN_TEST(quantum_workspace_bundle_json_embeds_example_and_artifact_inventory);
    RUN_TEST(quantum_archive_workspace_writes_catalog_and_bundle_exports);
    RUN_TEST(quantum_archive_workspace_flows_through_shared_memory_stats);
    RUN_TEST(quantum_density_matrix_noise_template_propagates_amplitude_damping);
    RUN_TEST(quantum_density_matrix_noise_template_rejects_readout_channel);
    RUN_TEST(quantum_density_matrix_validation_rejects_non_hermitian_and_negative_diagonal);
    RUN_TEST(quantum_sparse_state_validation_rejects_duplicate_unsorted_and_zero_terms);
    RUN_TEST(quantum_measurement_archive_preserves_snapshot_parent_and_rejects_out_of_range_outcomes);
    RUN_TEST(quantum_measurement_archive_rejects_source_state_lineage_mismatch_after_snapshot_bind);
    RUN_TEST(quantum_runtime_chain_builds_traceable_bell_bundle);
    RUN_TEST(quantum_allocator_helpers_support_topic03_pooling);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
