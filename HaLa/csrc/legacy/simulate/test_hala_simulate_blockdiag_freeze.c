#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_simulate.h"

#include "../../include/hala_memory.h"
#include "../../tests/hala_test.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

static int simulate_blockdiag_test_mkdir_single(const char* path) {
#if defined(_WIN32)
    return _mkdir(path);
#else
    return mkdir(path, 0777);
#endif
}

static int simulate_blockdiag_test_rmdir_single(const char* path) {
#if defined(_WIN32)
    return _rmdir(path);
#else
    return rmdir(path);
#endif
}

static int simulate_blockdiag_test_join_path(
    char* buffer,
    size_t buffer_size,
    const char* prefix,
    const char* suffix) {
    size_t prefix_len = 0u;
    int needs_separator = 0;
    int written = 0;

    if (buffer == NULL || buffer_size == 0u || prefix == NULL || suffix == NULL) {
        return 0;
    }

    prefix_len = strlen(prefix);
    needs_separator =
        prefix_len > 0u &&
        prefix[prefix_len - 1u] != '/' &&
        prefix[prefix_len - 1u] != '\\';
    written = snprintf(
        buffer,
        buffer_size,
        needs_separator ? "%s/%s" : "%s%s",
        prefix,
        suffix);
    return written > 0 && (size_t)written < buffer_size;
}

static FILE* simulate_blockdiag_test_open_file(const char* path, const char* mode) {
    FILE* file = NULL;

    if (path == NULL || mode == NULL) {
        return NULL;
    }

#if defined(_WIN32)
    if (fopen_s(&file, path, mode) != 0) {
        return NULL;
    }
#else
    file = fopen(path, mode);
#endif
    return file;
}

static char* simulate_blockdiag_test_dup_env_value(const char* name) {
    char* copy = NULL;
    size_t value_len = 0u;
    const char* value = NULL;

    if (name == NULL || name[0] == '\0') {
        return NULL;
    }

#if defined(_WIN32) && defined(_MSC_VER)
    {
        char* owned_value = NULL;
        size_t owned_len = 0u;

        if (_dupenv_s(&owned_value, &owned_len, name) != 0 ||
            owned_value == NULL ||
            owned_value[0] == '\0') {
            free(owned_value);
            return NULL;
        }
        value = owned_value;
        value_len = strlen(value);
        copy = (char*)hala_alloc(value_len + 1u);
        if (copy != NULL) {
            memcpy(copy, value, value_len + 1u);
        }
        free(owned_value);
        return copy;
    }
#else
    value = getenv(name);
    if (value == NULL || value[0] == '\0') {
        return NULL;
    }
    value_len = strlen(value);
    copy = (char*)hala_alloc(value_len + 1u);
    if (copy != NULL) {
        memcpy(copy, value, value_len + 1u);
    }
    return copy;
#endif
}

static int simulate_blockdiag_test_create_temp_dir(char* buffer, size_t buffer_size) {
    char* owned_base = NULL;
    const char* base = NULL;
    uint32_t attempt = 0u;
    int created = 0;

    owned_base = simulate_blockdiag_test_dup_env_value("TEMP");
    if (owned_base == NULL || owned_base[0] == '\0') {
        hala_free(owned_base);
        owned_base = simulate_blockdiag_test_dup_env_value("TMP");
    }
    base = (owned_base != NULL && owned_base[0] != '\0') ? owned_base : ".";
    if (base == NULL || base[0] == '\0') {
        base = ".";
    }

    for (attempt = 0u; attempt < 64u; ++attempt) {
        char suffix[96];
        unsigned long seed =
            ((unsigned long)time(NULL) ^ (unsigned long)clock()) +
            ((unsigned long)attempt * 2654435761ul);
        int name_len = snprintf(
            suffix,
            sizeof(suffix),
            "hala_simulate_blockdiag_test_%lu_%u",
            seed,
            attempt);
        if (name_len <= 0 || (size_t)name_len >= sizeof(suffix)) {
            goto cleanup;
        }
        if (!simulate_blockdiag_test_join_path(buffer, buffer_size, base, suffix)) {
            goto cleanup;
        }
        if (simulate_blockdiag_test_mkdir_single(buffer) == 0) {
            created = 1;
            goto cleanup;
        }
        if (errno != EEXIST) {
            goto cleanup;
        }
    }

cleanup:
    hala_free(owned_base);
    return created;
}

static int simulate_blockdiag_test_read_text_file(
    const char* path,
    char** out_text,
    size_t* out_size) {
    FILE* file = NULL;
    long file_size = 0L;
    char* buffer = NULL;
    size_t read_size = 0u;

    if (path == NULL || out_text == NULL || out_size == NULL) {
        return 0;
    }

    *out_text = NULL;
    *out_size = 0u;

    file = simulate_blockdiag_test_open_file(path, "rb");
    if (file == NULL) {
        return 0;
    }
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }
    file_size = ftell(file);
    if (file_size < 0L) {
        fclose(file);
        return 0;
    }
    if (fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }

    buffer = (char*)hala_alloc((size_t)file_size + 1u);
    if (buffer == NULL) {
        fclose(file);
        return 0;
    }

    read_size = fread(buffer, 1u, (size_t)file_size, file);
    fclose(file);
    if (read_size != (size_t)file_size) {
        hala_free(buffer);
        return 0;
    }

    buffer[read_size] = '\0';
    *out_text = buffer;
    *out_size = read_size;
    return 1;
}

static int simulate_blockdiag_test_write_text_file(
    const char* path,
    const char* text,
    size_t size) {
    FILE* file = NULL;
    size_t written = 0u;

    if (path == NULL || text == NULL) {
        return 0;
    }

    file = simulate_blockdiag_test_open_file(path, "wb");
    if (file == NULL) {
        return 0;
    }

    written = fwrite(text, 1u, size, file);
    fclose(file);
    return written == size;
}

static int simulate_blockdiag_test_replace_once(
    const char* text,
    const char* needle,
    const char* replacement,
    char** out_text,
    size_t* out_size) {
    const char* match = NULL;
    size_t prefix_len = 0u;
    size_t needle_len = 0u;
    size_t replacement_len = 0u;
    size_t source_len = 0u;
    size_t result_len = 0u;
    char* buffer = NULL;

    if (text == NULL || needle == NULL || replacement == NULL ||
        out_text == NULL || out_size == NULL) {
        return 0;
    }

    *out_text = NULL;
    *out_size = 0u;
    match = strstr(text, needle);
    if (match == NULL) {
        return 0;
    }

    prefix_len = (size_t)(match - text);
    needle_len = strlen(needle);
    replacement_len = strlen(replacement);
    source_len = strlen(text);
    result_len = source_len - needle_len + replacement_len;

    buffer = (char*)hala_alloc(result_len + 1u);
    if (buffer == NULL) {
        return 0;
    }

    if (prefix_len > 0u) {
        memcpy(buffer, text, prefix_len);
    }
    if (replacement_len > 0u) {
        memcpy(buffer + prefix_len, replacement, replacement_len);
    }
    memcpy(
        buffer + prefix_len + replacement_len,
        match + needle_len,
        source_len - prefix_len - needle_len);
    buffer[result_len] = '\0';

    *out_text = buffer;
    *out_size = result_len;
    return 1;
}

static int simulate_blockdiag_test_json_minify(
    const char* text,
    size_t size,
    char** out_text,
    size_t* out_size) {
    char* buffer = NULL;
    size_t read_index = 0u;
    size_t write_index = 0u;
    int in_string = 0;
    int escape_next = 0;

    if (text == NULL || out_text == NULL || out_size == NULL) {
        return 0;
    }

    *out_text = NULL;
    *out_size = 0u;

    buffer = (char*)hala_alloc(size + 1u);
    if (buffer == NULL) {
        return 0;
    }

    for (read_index = 0u; read_index < size; ++read_index) {
        char value = text[read_index];

        if (in_string) {
            buffer[write_index++] = value;
            if (escape_next) {
                escape_next = 0;
            } else if (value == '\\') {
                escape_next = 1;
            } else if (value == '"') {
                in_string = 0;
            }
            continue;
        }

        if (value == ' ' || value == '\t' || value == '\r' || value == '\n') {
            continue;
        }
        buffer[write_index++] = value;
        if (value == '"') {
            in_string = 1;
        }
    }

    buffer[write_index] = '\0';
    *out_text = buffer;
    *out_size = write_index;
    return 1;
}

static void simulate_blockdiag_test_cleanup_materialized_repo_root(const char* root_path) {
    static const char* const k_relative_assets[] = {
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json"
    };
    char path[1024];
    size_t index = 0u;

    if (root_path == NULL || root_path[0] == '\0') {
        return;
    }

    for (index = 0u; index < sizeof(k_relative_assets) / sizeof(k_relative_assets[0]); ++index) {
        if (simulate_blockdiag_test_join_path(
                path,
                sizeof(path),
                root_path,
                k_relative_assets[index])) {
            (void)remove(path);
        }
    }

    if (simulate_blockdiag_test_join_path(
            path,
            sizeof(path),
            root_path,
            "rsrc/hala-simulate/freeze-stage")) {
        (void)simulate_blockdiag_test_rmdir_single(path);
    }
    if (simulate_blockdiag_test_join_path(
            path,
            sizeof(path),
            root_path,
            "rsrc/hala-simulate")) {
        (void)simulate_blockdiag_test_rmdir_single(path);
    }
    if (simulate_blockdiag_test_join_path(path, sizeof(path), root_path, "rsrc")) {
        (void)simulate_blockdiag_test_rmdir_single(path);
    }
    (void)simulate_blockdiag_test_rmdir_single(root_path);
}

static int simulate_blockdiag_test_report_contains(
    const hala_simulate_blockdiag_acceptance_report_t* report,
    const char* needle) {
    uint32_t index = 0u;

    if (report == NULL || needle == NULL) {
        return 0;
    }

    for (index = 0u; index < report->failure_count; ++index) {
        if (strstr(report->messages[index], needle) != NULL) {
            return 1;
        }
    }
    return 0;
}

static int simulate_blockdiag_test_warning_contains(
    const hala_warning_set_t* warnings,
    const char* needle) {
    int32_t index = 0;
    int32_t stored_count = 0;

    if (warnings == NULL || needle == NULL) {
        return 0;
    }

    stored_count = hala_warning_set_stored_count(warnings);
    for (index = 0; index < stored_count; ++index) {
        const hala_warning_entry_t* entry = hala_warning_set_get(warnings, index);
        if (entry != NULL && strstr(entry->message, needle) != NULL) {
            return 1;
        }
    }
    return 0;
}

static const char* const k_surface_packet_expected_operations[] = {
    "hala_blockdiagram_foundation_packet",
    "hala_blockdiagram_acceptance_suite",
    "hala_blockdiagram_run_acceptance_case",
    "hala_blockdiagram_native_self_check",
    "hala_blockdiagram_teaching_sample_package",
    "hala_blockdiagram_research_sample_package",
    "hala_blockdiagram_load_foundation_freeze",
    "hala_blockdiagram_load_foundation_packet",
    "hala_blockdiagram_load_foundation_boundary",
    "hala_blockdiagram_load_foundation_workspace_entry",
    "hala_blockdiagram_load_acceptance_evaluation",
    "hala_blockdiagram_load_package",
    "hala_blockdiagram_load_block_diagram",
    "hala_blockdiagram_load_formal_object",
    "hala_blockdiagram_load_block_diagram_object",
    "hala_blockdiagram_load_connection_topology_table",
    "hala_blockdiagram_load_layout_record",
    "hala_blockdiagram_load_semantic_card"
};

static int simulate_blockdiag_test_surface_packet_matches_expected(
    const hala_simulate_blockdiag_surface_packet_t* surface_packet) {
    uint32_t index = 0u;

    if (surface_packet == NULL ||
        surface_packet->abi_version != HALA_SIMULATE_BLOCKDIAG_ABI_V1 ||
        strcmp(surface_packet->surface, "simulate_blockdiagram") != 0 ||
        strcmp(surface_packet->selected_backend, "c_ctypes") != 0 ||
        strcmp(surface_packet->fallback_backend, "python") != 0 ||
        surface_packet->native_library_loaded == 0u ||
        surface_packet->c_ctypes_available == 0u ||
        surface_packet->c_pybind_available == 0u ||
        surface_packet->rust_available != 0u ||
        surface_packet->zig_available != 0u ||
        surface_packet->operation_count !=
            (uint32_t)(sizeof(k_surface_packet_expected_operations) /
                       sizeof(k_surface_packet_expected_operations[0])) ||
        surface_packet->diagnostic_count != 1u) {
        return 0;
    }

    for (index = 0u; index < surface_packet->operation_count; ++index) {
        if (strcmp(surface_packet->operations[index], k_surface_packet_expected_operations[index]) != 0) {
            return 0;
        }
    }

    return 1;
}

static int simulate_blockdiag_test_surface_packets_match(
    const hala_simulate_blockdiag_surface_packet_t* lhs,
    const hala_simulate_blockdiag_surface_packet_t* rhs) {
    uint32_t index = 0u;

    if (lhs == NULL || rhs == NULL ||
        lhs->abi_version != rhs->abi_version ||
        strcmp(lhs->surface, rhs->surface) != 0 ||
        strcmp(lhs->selected_backend, rhs->selected_backend) != 0 ||
        strcmp(lhs->fallback_backend, rhs->fallback_backend) != 0 ||
        lhs->native_library_loaded != rhs->native_library_loaded ||
        lhs->c_ctypes_available != rhs->c_ctypes_available ||
        lhs->c_pybind_available != rhs->c_pybind_available ||
        lhs->rust_available != rhs->rust_available ||
        lhs->zig_available != rhs->zig_available ||
        lhs->operation_count != rhs->operation_count ||
        lhs->diagnostic_count != rhs->diagnostic_count) {
        return 0;
    }

    for (index = 0u; index < lhs->operation_count; ++index) {
        if (strcmp(lhs->operations[index], rhs->operations[index]) != 0) {
            return 0;
        }
    }

    return 1;
}

TEST(simulate_blockdiag_teaching_sample_builds_via_public_header) {
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(hala_simulate_blockdiag_build_teaching_sample(&bundle), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(strcmp(bundle.object.object_id, "blockdiagram_teaching_sample"), 0);
    ASSERT_EQ(bundle.object.block_count, 3u);
    ASSERT_EQ(bundle.topology.connection_count, 2u);
    ASSERT_EQ(bundle.layout.node_count, 3u);
    ASSERT_EQ(bundle.layout.wire_count, 2u);
    ASSERT_TRUE(bundle.semantic_card.public_promise_count >= 1u);
    ASSERT_EQ(bundle.semantic_card.boundary_output_count, 1u);
    ASSERT_EQ(strcmp(bundle.workspace_entry, "hala.workspace.blockdiagram"), 0);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    PASS();
}

TEST(simulate_blockdiag_semantic_card_formal_declarations_are_idempotent_and_unique) {
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;
    uint32_t public_promise_count = 0u;
    uint32_t note_count = 0u;
    uint32_t workflow_count = 0u;
    uint32_t integration_target_count = 0u;
    uint32_t asset_path_count = 0u;
    uint32_t reference_count = 0u;
    uint32_t promotion_step_count = 0u;
    uint32_t solver_profile_count = 0u;
    uint32_t boundary_output_count = 0u;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(hala_simulate_blockdiag_build_teaching_sample(&bundle), HALA_OK);

    public_promise_count = bundle.semantic_card.public_promise_count;
    note_count = bundle.semantic_card.note_count;
    workflow_count = bundle.semantic_card.workflow_count;
    integration_target_count = bundle.semantic_card.integration_target_count;
    asset_path_count = bundle.semantic_card.asset_path_count;
    reference_count = bundle.semantic_card.reference_count;
    promotion_step_count = bundle.semantic_card.promotion_step_count;
    solver_profile_count = bundle.semantic_card.solver_profile_count;
    boundary_output_count = bundle.semantic_card.boundary_output_count;

    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_add_public_promise(
            &bundle.semantic_card,
            bundle.semantic_card.public_promises[0]),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_add_note(
            &bundle.semantic_card,
            bundle.semantic_card.notes[0]),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_add_workflow(
            &bundle.semantic_card,
            bundle.semantic_card.workflows[0]),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_add_integration_target(
            &bundle.semantic_card,
            bundle.semantic_card.integration_targets[0]),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_add_asset_path(
            &bundle.semantic_card,
            bundle.semantic_card.asset_paths[0]),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_add_reference_profile(
            &bundle.semantic_card,
            bundle.semantic_card.reference_profiles[0]),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_add_promotion_step(
            &bundle.semantic_card,
            bundle.semantic_card.promotion_steps[0]),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_add_solver_profile(
            &bundle.semantic_card,
            bundle.semantic_card.solver_profiles[0]),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_add_boundary_output(
            &bundle.semantic_card,
            bundle.semantic_card.boundary_outputs[0]),
        HALA_OK);

    ASSERT_EQ(bundle.semantic_card.public_promise_count, public_promise_count);
    ASSERT_EQ(bundle.semantic_card.note_count, note_count);
    ASSERT_EQ(bundle.semantic_card.workflow_count, workflow_count);
    ASSERT_EQ(bundle.semantic_card.integration_target_count, integration_target_count);
    ASSERT_EQ(bundle.semantic_card.asset_path_count, asset_path_count);
    ASSERT_EQ(bundle.semantic_card.reference_count, reference_count);
    ASSERT_EQ(bundle.semantic_card.promotion_step_count, promotion_step_count);
    ASSERT_EQ(bundle.semantic_card.solver_profile_count, solver_profile_count);
    ASSERT_EQ(bundle.semantic_card.boundary_output_count, boundary_output_count);
    ASSERT_EQ(hala_simulate_blockdiag_semantic_card_validate(&bundle.semantic_card), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);

    memset(&report, 0, sizeof(report));
    ASSERT_TRUE(boundary_output_count == 1u);
    ASSERT_TRUE(
        snprintf(
            bundle.semantic_card.boundary_outputs[boundary_output_count],
            HALA_SIMULATE_BLOCKDIAG_TEXT_MAX,
            "%s",
            bundle.semantic_card.boundary_outputs[0]) > 0);
    bundle.semantic_card.boundary_output_count = boundary_output_count + 1u;

    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_validate(&bundle.semantic_card),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted == 0u);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "semantic card is missing frozen workflows targets package paths references or shared-foundation notes") != 0);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    PASS();
}

TEST(simulate_blockdiag_missing_internal_validation_capabilities_rejects_bundle) {
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(hala_simulate_blockdiag_build_teaching_sample(&bundle), HALA_OK);
    ASSERT_TRUE(bundle.semantic_card.internal_only_count > 0u);

    bundle.semantic_card.internal_only_count = 0u;

    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_validate(&bundle.semantic_card),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted == 0u);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "semantic card is missing frozen workflows targets package paths references or shared-foundation notes") != 0);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    PASS();
}

TEST(simulate_blockdiag_nonfinite_signal_budget_is_enforced_in_bundle_validation) {
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;
    uint32_t message_index = 0u;
    int found_nonfinite_message = 0;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(hala_simulate_blockdiag_build_teaching_sample(&bundle), HALA_OK);
    ASSERT_TRUE(bundle.object.block_count >= 3u);
    ASSERT_TRUE(bundle.object.blocks[2].parameter_count >= 1u);

    bundle.acceptance.functional_threshold = 0.0;
    bundle.acceptance.numerical_threshold = 0.0;
    bundle.acceptance.performance_threshold = 0.0;
    bundle.object.blocks[2].parameter_values[0] = NAN;

    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_EQ(report.nonfinite_signal_count, 1u);
    ASSERT_TRUE(report.accepted == 0u);
    for (message_index = 0u; message_index < report.failure_count; ++message_index) {
        if (strstr(report.messages[message_index], "non-finite signal count exceeds") != NULL) {
            found_nonfinite_message = 1;
            break;
        }
    }
    ASSERT_TRUE(found_nonfinite_message != 0);

    memset(&report, 0, sizeof(report));
    bundle.acceptance.max_nonfinite_signals = 1u;
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_EQ(report.nonfinite_signal_count, 1u);
    ASSERT_TRUE(report.accepted != 0u);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    PASS();
}

TEST(simulate_blockdiag_asset_exports_are_sized_and_canonical) {
    char *json = NULL;
    size_t required_size = 0u;

    ASSERT_EQ(
        hala_simulate_blockdiag_export_asset_json("foundation_packet", NULL, 0u, &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 64u);

    json = (char *)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(
        hala_simulate_blockdiag_export_asset_json(
            "foundation_packet",
            json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"packet\": \"P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001\""));
    ASSERT_NOT_NULL(strstr(json, "\"stage\": \"foundation_freeze\""));
    hala_free(json);
    json = NULL;
    required_size = 0u;

    ASSERT_EQ(
        hala_simulate_blockdiag_export_asset_json("foundation_boundary", NULL, 0u, &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 64u);

    json = (char *)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(
        hala_simulate_blockdiag_export_asset_json(
            "foundation_boundary",
            json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"public_mainline\""));
    ASSERT_NOT_NULL(strstr(json, "\"stage\": \"foundation_freeze\""));
    hala_free(json);
    json = NULL;
    required_size = 0u;

    ASSERT_EQ(
        hala_simulate_blockdiag_export_asset_json("acceptance_evaluation", NULL, 0u, &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 64u);

    json = (char *)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(
        hala_simulate_blockdiag_export_asset_json(
            "acceptance_evaluation",
            json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"passed\": true"));
    hala_free(json);
    PASS();
}

TEST(simulate_blockdiag_frozen_asset_descriptors_are_public_and_stable) {
    hala_simulate_blockdiag_frozen_asset_descriptor_t descriptor;
    int32_t asset_index = 0;

    memset(&descriptor, 0, sizeof(descriptor));

    ASSERT_EQ(hala_simulate_blockdiag_frozen_asset_count(), 9);
    ASSERT_TRUE(hala_simulate_blockdiag_frozen_asset_name(-1) == NULL);
    ASSERT_TRUE(hala_simulate_blockdiag_frozen_asset_path_at(-1) == NULL);
    ASSERT_TRUE(
        hala_simulate_blockdiag_frozen_asset_name(
            hala_simulate_blockdiag_frozen_asset_count()) == NULL);
    ASSERT_TRUE(
        hala_simulate_blockdiag_frozen_asset_path_at(
            hala_simulate_blockdiag_frozen_asset_count()) == NULL);

    ASSERT_EQ(
        hala_simulate_blockdiag_frozen_asset_descriptor_find(
            "blockdiagram_hardware_promotion_evaluation.json",
            &descriptor),
        HALA_OK);
    ASSERT_EQ(strcmp(descriptor.asset_id, "hardware_promotion_evaluation"), 0);
    ASSERT_EQ(
        strcmp(
            descriptor.template_id,
            "blockdiagram_hardware_promotion_evaluation"),
        0);
    ASSERT_EQ(
        descriptor.commitment,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_EQ(
        strcmp(
            descriptor.file_asset,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json"),
        0);

    ASSERT_EQ(
        hala_simulate_blockdiag_frozen_asset_descriptor_find(
            "freeze-stage/blockdiagram_foundation_boundary.json",
            &descriptor),
        HALA_OK);
    ASSERT_EQ(strcmp(descriptor.asset_id, "foundation_boundary"), 0);
    ASSERT_TRUE(descriptor.template_id[0] == '\0');
    ASSERT_EQ(
        descriptor.commitment,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(strcmp(descriptor.file_name, "blockdiagram_foundation_boundary.json"), 0);

    for (asset_index = 0;
         asset_index < hala_simulate_blockdiag_frozen_asset_count();
         ++asset_index) {
        const char* asset_name = hala_simulate_blockdiag_frozen_asset_name(asset_index);
        const char* asset_path = hala_simulate_blockdiag_frozen_asset_path_at(asset_index);

        ASSERT_NOT_NULL(asset_name);
        ASSERT_TRUE(asset_name[0] != '\0');
        ASSERT_NOT_NULL(asset_path);
        ASSERT_TRUE(asset_path[0] != '\0');
        ASSERT_EQ(
            hala_simulate_blockdiag_frozen_asset_descriptor_get(asset_index, &descriptor),
            HALA_OK);
        ASSERT_EQ(strcmp(descriptor.asset_id, asset_name), 0);
        ASSERT_EQ(strcmp(descriptor.file_asset, asset_path), 0);
        if (strcmp(asset_name, "hardware_promotion_evaluation") == 0) {
            ASSERT_EQ(
                descriptor.commitment,
                HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION);
        } else {
            ASSERT_EQ(
                descriptor.commitment,
                HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE);
        }
    }

    PASS();
}

TEST(simulate_blockdiag_descriptor_lookup_from_text_matches_frozen_assets) {
    hala_simulate_blockdiag_frozen_asset_descriptor_t descriptor;
    char *boundary_json = NULL;
    char *teaching_json = NULL;
    char *minified_boundary_json = NULL;
    char *minified_teaching_json = NULL;
    size_t boundary_size = 0u;
    size_t teaching_size = 0u;
    size_t minified_boundary_size = 0u;
    size_t minified_teaching_size = 0u;

    memset(&descriptor, 0, sizeof(descriptor));

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json",
            &boundary_json,
            &boundary_size) != 0);
    ASSERT_TRUE(boundary_size > 64u);
    ASSERT_TRUE(
        simulate_blockdiag_test_json_minify(
            boundary_json,
            boundary_size,
            &minified_boundary_json,
            &minified_boundary_size) != 0);
    ASSERT_TRUE(minified_boundary_size < boundary_size);

    ASSERT_EQ(
        hala_simulate_blockdiag_frozen_asset_descriptor_from_text(
            minified_boundary_json,
            &descriptor),
        HALA_OK);
    ASSERT_EQ(strcmp(descriptor.asset_id, "foundation_boundary"), 0);
    ASSERT_TRUE(descriptor.template_id[0] == '\0');
    ASSERT_EQ(
        descriptor.commitment,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(
        hala_simulate_blockdiag_sample_descriptor_from_text(
            minified_boundary_json,
            &descriptor),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(descriptor.asset_id[0] == '\0');

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json",
            &teaching_json,
            &teaching_size) != 0);
    ASSERT_TRUE(teaching_size > 128u);
    ASSERT_TRUE(
        simulate_blockdiag_test_json_minify(
            teaching_json,
            teaching_size,
            &minified_teaching_json,
            &minified_teaching_size) != 0);
    ASSERT_TRUE(minified_teaching_size < teaching_size);

    ASSERT_EQ(
        hala_simulate_blockdiag_frozen_asset_descriptor_from_text(
            minified_teaching_json,
            &descriptor),
        HALA_OK);
    ASSERT_EQ(strcmp(descriptor.asset_id, "teaching_sample"), 0);
    ASSERT_EQ(strcmp(descriptor.template_id, "blockdiagram_teaching_sample"), 0);
    ASSERT_EQ(
        descriptor.commitment,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(
        hala_simulate_blockdiag_sample_descriptor_from_text(
            minified_teaching_json,
            &descriptor),
        HALA_OK);
    ASSERT_EQ(strcmp(descriptor.asset_id, "teaching_sample"), 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_frozen_asset_descriptor_from_text(
            "{\"asset_id\":\"missing\"}",
            &descriptor),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_simulate_blockdiag_sample_descriptor_from_text(
            "{\"asset_id\":\"missing\"}",
            &descriptor),
        HALA_ERR_INVALID_ARG);

    hala_free(boundary_json);
    hala_free(teaching_json);
    hala_free(minified_boundary_json);
    hala_free(minified_teaching_json);
    PASS();
}

TEST(simulate_blockdiag_foundation_freeze_loads_from_alias_copy) {
    char temp_root[1024];
    char alias_path[1024];
    char *freeze_json = NULL;
    size_t freeze_size = 0u;
    hala_simulate_blockdiag_foundation_freeze_t foundation_freeze;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&foundation_freeze, 0, sizeof(foundation_freeze));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "foundation-freeze.alias.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json",
            &freeze_json,
            &freeze_size) != 0);
    ASSERT_TRUE(freeze_size > 1024u);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            freeze_json,
            freeze_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_freeze(alias_path, &foundation_freeze),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_foundation_freeze_validate(&foundation_freeze),
        HALA_OK);
    ASSERT_EQ(strcmp(foundation_freeze.packet_id, "P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001"), 0);
    ASSERT_EQ(strcmp(foundation_freeze.stage_name, "foundation_freeze"), 0);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.workspace_entry_id,
            "workspace_entry.simulate.blockdiagram.foundation"),
        0);
    ASSERT_EQ(foundation_freeze.formal_object_count, 4u);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.formal_objects[1].object_id,
            "connection_topology_table"),
        0);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.formal_objects[1].asset_path,
            "component_and_solver_cache_package/connection_topology_table"),
        0);
    ASSERT_EQ(foundation_freeze.route_contract_count, 3u);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.route_contracts[0].target,
            "unified_desktop_shell_workspace"),
        0);
    ASSERT_EQ(foundation_freeze.required_integration_target_count, 3u);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.required_integration_targets[2],
            "unified_project_engineering_space"),
        0);
    ASSERT_EQ(foundation_freeze.asset_path_count, 9u);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.asset_paths[0],
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json"),
        0);
    ASSERT_EQ(foundation_freeze.bridge_plan_count, 1u);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.bridge_plans[0].bridge_id,
            "temporary_fmi_import_bridge"),
        0);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.native_bridge_policy.required_stage,
            "first_usable_capability"),
        0);
    ASSERT_EQ(foundation_freeze.native_bridge_policy.source_contract_asset_count, 2u);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.native_bridge_policy.source_contract_assets[1],
            "csrc/legacy/simulate/hala_simulate_blockdiag_freeze.c"),
        0);
    ASSERT_TRUE(foundation_freeze.native_bridge_policy.required_source_marker_count >= 8u);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.external_bridge_policy.fmi_import,
            "temporary_bridge_with_exit_plan"),
        0);

    hala_free(freeze_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_freeze_loads_from_inline_json_text) {
    char *freeze_json = NULL;
    size_t freeze_size = 0u;
    hala_simulate_blockdiag_foundation_freeze_t foundation_freeze;

    memset(&foundation_freeze, 0, sizeof(foundation_freeze));

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json",
            &freeze_json,
            &freeze_size) != 0);
    ASSERT_TRUE(freeze_size > 1024u);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_freeze(freeze_json, &foundation_freeze),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_foundation_freeze_validate(&foundation_freeze),
        HALA_OK);
    ASSERT_EQ(foundation_freeze.formal_object_count, 4u);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.formal_objects[0].display_name,
            "Block Diagram Object"),
        0);
    ASSERT_EQ(
        strcmp(
            foundation_freeze.formal_objects[0].integration_targets[1],
            "unified_task_scheduler"),
        0);

    hala_free(freeze_json);
    PASS();
}

TEST(simulate_blockdiag_foundation_freeze_rejects_contract_drift) {
    char temp_root[1024];
    char alias_path[1024];
    char *freeze_json = NULL;
    char *drifted_json = NULL;
    size_t freeze_size = 0u;
    size_t drifted_size = 0u;
    hala_simulate_blockdiag_foundation_freeze_t foundation_freeze;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&foundation_freeze, 0, sizeof(foundation_freeze));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "foundation-freeze.drift.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json",
            &freeze_json,
            &freeze_size) != 0);
    ASSERT_TRUE(freeze_size > 1024u);
    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            freeze_json,
            "\"target\": \"unified_desktop_shell_workspace\"",
            "\"target\": \"private_scheduler_lane\"",
            &drifted_json,
            &drifted_size) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            drifted_json,
            drifted_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_freeze(alias_path, &foundation_freeze),
        HALA_ERR_STATE);

    hala_free(freeze_json);
    hala_free(drifted_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_freeze_formal_objects_publish_required_integration_targets) {
    hala_simulate_blockdiag_foundation_freeze_t foundation_freeze;
    uint32_t object_index = 0u;
    uint32_t target_index = 0u;

    memset(&foundation_freeze, 0, sizeof(foundation_freeze));

    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_freeze(
            "foundation_freeze",
            &foundation_freeze),
        HALA_OK);
    ASSERT_EQ(foundation_freeze.required_integration_target_count, 3u);
    ASSERT_EQ(foundation_freeze.formal_object_count, 4u);

    for (object_index = 0u; object_index < foundation_freeze.formal_object_count; ++object_index) {
        const hala_simulate_blockdiag_foundation_formal_object_t* formal_object =
            &foundation_freeze.formal_objects[object_index];
        ASSERT_EQ(
            formal_object->integration_target_count,
            foundation_freeze.required_integration_target_count);
        for (target_index = 0u;
             target_index < foundation_freeze.required_integration_target_count;
             ++target_index) {
            ASSERT_EQ(
                strcmp(
                    formal_object->integration_targets[target_index],
                    foundation_freeze.required_integration_targets[target_index]),
                0);
        }
    }

    PASS();
}

TEST(simulate_blockdiag_foundation_packet_loads_from_alias_copy) {
    char temp_root[1024];
    char alias_path[1024];
    char *packet_json = NULL;
    size_t packet_size = 0u;
    hala_simulate_blockdiag_foundation_packet_t packet;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&packet, 0, sizeof(packet));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "foundation-packet.alias.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json",
            &packet_json,
            &packet_size) != 0);
    ASSERT_TRUE(packet_size > 512u);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            packet_json,
            packet_size) != 0);

    ASSERT_EQ(hala_simulate_blockdiag_load_foundation_packet(alias_path, &packet), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_foundation_packet_validate(&packet), HALA_OK);
    ASSERT_EQ(strcmp(packet.packet_id, "P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001"), 0);
    ASSERT_EQ(strcmp(packet.stage_name, "foundation_freeze"), 0);
    ASSERT_EQ(
        strcmp(
            packet.workspace_entry_id,
            "workspace_entry.simulate.blockdiagram.foundation"),
        0);
    ASSERT_EQ(packet.frozen_object_count, 4u);
    ASSERT_EQ(packet.public_capability_count, 11u);
    ASSERT_EQ(packet.internal_validation_capability_count, 7u);
    ASSERT_EQ(packet.route_contract_count, 3u);
    ASSERT_EQ(packet.public_sample_package_count, 2u);
    ASSERT_EQ(packet.integration_target_count, 6u);
    ASSERT_EQ(packet.asset_path_count, 9u);
    ASSERT_EQ(packet.hardware_evaluation_lane_count, 3u);
    ASSERT_EQ(strcmp(packet.frozen_objects[0], "block_diagram_object"), 0);
    ASSERT_EQ(strcmp(packet.public_capabilities[0], "formal_block_diagram_object"), 0);
    ASSERT_EQ(
        strcmp(
            packet.internal_validation_capabilities[0],
            "Simulink_workflow_reference"),
        0);
    ASSERT_EQ(packet.route_contracts[0].required_object_count, 3u);
    ASSERT_EQ(strcmp(packet.route_contracts[0].required_objects[1], "layout_record"), 0);
    ASSERT_EQ(packet.route_contracts[1].workflow_id_count, 2u);
    ASSERT_EQ(
        strcmp(
            packet.route_contracts[1].workflow_ids[1],
            "solver_strategy_and_experiment_configuration"),
        0);
    ASSERT_EQ(packet.route_contracts[2].package_kind_count, 3u);
    ASSERT_EQ(
        strcmp(
            packet.route_contracts[2].package_kinds[2],
            "industry_model_and_regression_sample_package"),
        0);
    ASSERT_EQ(strcmp(packet.route_contracts[2].workspace_entry, "hala.workspace.blockdiagram"), 0);
    ASSERT_EQ(strcmp(packet.route_contracts[2].scheduler_entry, "hala.scheduler.blockdiagram"), 0);
    ASSERT_EQ(strcmp(packet.route_contracts[2].project_entry, "hala.project.blockdiagram"), 0);
    ASSERT_TRUE(packet.route_contracts[2].public_entry != 0u);
    ASSERT_EQ(
        strcmp(
            packet.public_sample_packages[0].template_id,
            "blockdiagram_teaching_sample"),
        0);
    ASSERT_EQ(packet.public_sample_packages[1].commitment, HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(
        strcmp(
            packet.public_sample_packages[1].scenario,
            "Multi-domain component library research reproduction"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.public_sample_packages[0].result_package,
            "model_and_simulation_result_object_package"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.public_sample_packages[0].cache_package,
            "component_and_solver_cache_package"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.public_sample_packages[0].regression_package,
            "industry_model_and_regression_sample_package"),
        0);
    ASSERT_EQ(packet.public_sample_packages[0].entry_target_count, 3u);
    ASSERT_EQ(
        strcmp(
            packet.public_sample_packages[0].entry_targets[2],
            "unified_project_engineering_space"),
        0);
    ASSERT_EQ(packet.public_sample_packages[0].workflow_id_count, 3u);
    ASSERT_EQ(
        strcmp(
            packet.public_sample_packages[0].workflow_ids[2],
            "solver_strategy_and_experiment_configuration"),
        0);
    ASSERT_EQ(packet.public_sample_packages[0].diagnostic_count, 0u);
    ASSERT_EQ(
        strcmp(
            packet.integration_targets[0],
            "model_and_simulation_result_object_package"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.integration_targets[3],
            "unified_desktop_shell_workspace"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.asset_paths[0],
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.asset_paths[2],
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.asset_paths[8],
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.bridge_scope,
            "temporary_fmi_import_bridge_for_internal_validation"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.bridge_replacement_plan,
            "replace bridge with native asset loading before first_usable_capability"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.bridge_exit_condition,
            "no public workflow depends on external bridge after foundation_freeze"),
        0);
    ASSERT_EQ(
        strcmp(
            packet.external_bridge_fmi_import,
            "temporary_bridge_with_exit_plan"),
        0);
    ASSERT_TRUE(packet.acceptance_passed != 0u);

    hala_free(packet_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_packet_rejects_contract_drift) {
    char temp_root[1024];
    char alias_path[1024];
    char *packet_json = NULL;
    char *drifted_json = NULL;
    size_t packet_size = 0u;
    size_t drifted_size = 0u;
    hala_simulate_blockdiag_foundation_packet_t packet;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&packet, 0, sizeof(packet));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "foundation-packet.drift.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json",
            &packet_json,
            &packet_size) != 0);
    ASSERT_TRUE(packet_size > 512u);
    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            packet_json,
            "\"route_id\": \"route.blockdiagram.desktop_shell\",\r\n      \"target\": \"unified_desktop_shell_workspace\"",
            "\"route_id\": \"route.blockdiagram.desktop_shell\",\r\n      \"target\": \"private_scheduler_lane\"",
            &drifted_json,
            &drifted_size) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            drifted_json,
            drifted_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_packet(alias_path, &packet),
        HALA_ERR_STATE);

    hala_free(packet_json);
    hala_free(drifted_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_boundary_loads_from_alias_copy) {
    char temp_root[1024];
    char alias_path[1024];
    char *boundary_json = NULL;
    size_t boundary_size = 0u;
    hala_simulate_blockdiag_foundation_boundary_t boundary;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&boundary, 0, sizeof(boundary));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "foundation-boundary.alias.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json",
            &boundary_json,
            &boundary_size) != 0);
    ASSERT_TRUE(boundary_size > 512u);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            boundary_json,
            boundary_size) != 0);

    ASSERT_EQ(hala_simulate_blockdiag_load_foundation_boundary(alias_path, &boundary), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_foundation_boundary_validate(&boundary), HALA_OK);
    ASSERT_EQ(strcmp(boundary.stage_name, "foundation_freeze"), 0);
    ASSERT_EQ(boundary.frozen_object_count, 4u);
    ASSERT_EQ(strcmp(boundary.frozen_objects[3], "semantic_card"), 0);
    ASSERT_EQ(
        boundary.public_mainline.commitment,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(boundary.public_mainline.capability_count, 11u);
    ASSERT_EQ(strcmp(boundary.public_mainline.capabilities[5], "builtin_block_package_loading"), 0);
    ASSERT_EQ(boundary.public_mainline.formal_object_count, 4u);
    ASSERT_EQ(strcmp(boundary.public_mainline.formal_objects[1], "connection_topology_table"), 0);
    ASSERT_EQ(boundary.public_mainline.workflow_count, 3u);
    ASSERT_EQ(
        strcmp(
            boundary.public_mainline.workflows[2],
            "solver_strategy_and_experiment_configuration"),
        0);
    ASSERT_EQ(boundary.public_mainline.template_asset_count, 2u);
    ASSERT_EQ(boundary.public_mainline.acceptance_case_count, 2u);
    ASSERT_EQ(boundary.public_mainline.sample_package_count, 2u);
    ASSERT_EQ(
        strcmp(
            boundary.public_mainline.sample_packages[1].template_id,
            "blockdiagram_research_sample"),
        0);
    ASSERT_EQ(boundary.public_mainline.stage_deliverable_count, 9u);
    ASSERT_EQ(boundary.public_mainline.route_contract_count, 3u);
    ASSERT_EQ(
        strcmp(
            boundary.public_mainline.route_contracts[0].target,
            "unified_desktop_shell_workspace"),
        0);
    ASSERT_EQ(
        boundary.internal_validation.commitment,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_EQ(boundary.internal_validation.capability_count, 7u);
    ASSERT_EQ(
        strcmp(
            boundary.internal_validation.capabilities[0],
            "Simulink_workflow_reference"),
        0);
    ASSERT_EQ(boundary.internal_validation.formal_object_count, 0u);
    ASSERT_EQ(boundary.internal_validation.workflow_count, 0u);
    ASSERT_EQ(boundary.internal_validation.template_asset_count, 1u);
    ASSERT_EQ(boundary.internal_validation.acceptance_case_count, 1u);
    ASSERT_EQ(boundary.internal_validation.sample_package_count, 1u);
    ASSERT_EQ(
        strcmp(
            boundary.internal_validation.sample_packages[0].template_id,
            "blockdiagram_hardware_promotion_evaluation"),
        0);
    ASSERT_EQ(boundary.internal_validation.stage_deliverable_count, 1u);
    ASSERT_EQ(boundary.internal_validation.route_contract_count, 0u);
    ASSERT_EQ(boundary.internal_validation.promotion_rule_count, 4u);
    ASSERT_EQ(
        strcmp(
            boundary.internal_validation.promotion_rule_capabilities[3],
            "cuda_parameter_scan_evaluation"),
        0);
    ASSERT_EQ(boundary.bridge_plan_count, 1u);
    ASSERT_EQ(strcmp(boundary.bridge_plans[0].bridge_id, "temporary_fmi_import_bridge"), 0);
    ASSERT_EQ(boundary.hardware_evaluation_lane_count, 3u);
    ASSERT_EQ(
        strcmp(
            boundary.hardware_evaluation_lanes[1],
            "avx512_batch_simulation_evaluation"),
        0);
    ASSERT_EQ(
        strcmp(
            boundary.external_bridge_policy.simulink,
            "workflow_reference_only"),
        0);
    ASSERT_EQ(
        strcmp(
            boundary.external_bridge_policy.openmodelica,
            "capability_threshold_and_template_reference_only"),
        0);
    ASSERT_EQ(
        strcmp(
            boundary.external_bridge_policy.fmi_import,
            "temporary_bridge_with_exit_plan"),
        0);
    ASSERT_EQ(boundary.integration_target_count, 6u);
    ASSERT_EQ(
        strcmp(
            boundary.integration_targets[4],
            "unified_task_scheduler"),
        0);
    ASSERT_EQ(boundary.asset_path_count, 9u);
    ASSERT_EQ(
        strcmp(
            boundary.asset_paths[8],
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json"),
        0);

    hala_free(boundary_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_boundary_rejects_contract_drift) {
    char temp_root[1024];
    char alias_path[1024];
    char *boundary_json = NULL;
    char *drifted_json = NULL;
    size_t boundary_size = 0u;
    size_t drifted_size = 0u;
    hala_simulate_blockdiag_foundation_boundary_t boundary;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&boundary, 0, sizeof(boundary));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "foundation-boundary.drift.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json",
            &boundary_json,
            &boundary_size) != 0);
    ASSERT_TRUE(boundary_size > 512u);
    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            boundary_json,
            "\"fmi_import\": \"temporary_bridge_with_exit_plan\"",
            "\"fmi_import\": \"permanent_bridge_without_exit\"",
            &drifted_json,
            &drifted_size) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            drifted_json,
            drifted_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_boundary(alias_path, &boundary),
        HALA_ERR_STATE);

    hala_free(boundary_json);
    hala_free(drifted_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_acceptance_evaluation_loads_from_alias_copy) {
    char temp_root[1024];
    char alias_path[1024];
    char *evaluation_json = NULL;
    size_t evaluation_size = 0u;
    hala_simulate_blockdiag_acceptance_evaluation_t evaluation;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&evaluation, 0, sizeof(evaluation));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "acceptance-evaluation.alias.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json",
            &evaluation_json,
            &evaluation_size) != 0);
    ASSERT_TRUE(evaluation_size > 256u);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            evaluation_json,
            evaluation_size) != 0);

    ASSERT_EQ(hala_simulate_blockdiag_load_acceptance_evaluation(alias_path, &evaluation), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_acceptance_evaluation_validate(&evaluation), HALA_OK);
    ASSERT_EQ(evaluation.metric_count, 18u);
    ASSERT_EQ(evaluation.case_report_count, 2u);
    ASSERT_EQ(evaluation.diagnostic_count, 3u);
    ASSERT_TRUE(evaluation.passed != 0u);
    ASSERT_EQ(strcmp(evaluation.metrics[0].metric_id, "formal_object_coverage_ratio"), 0);
    ASSERT_EQ(evaluation.metrics[0].value, 1.0);
    ASSERT_EQ(
        strcmp(
            evaluation.case_reports[0].diagram_name,
            "BlockDiagramTeachingSample"),
        0);
    ASSERT_EQ(
        strcmp(
            evaluation.case_reports[1].diagram_name,
            "MultiDomainResearchReproSample"),
        0);
    ASSERT_TRUE(evaluation.case_reports[0].report.accepted != 0u);
    ASSERT_EQ(evaluation.case_reports[1].report.functional_score, 0.96);
    ASSERT_EQ(evaluation.case_reports[1].thresholds.max_compile_seconds, 0.75);

    hala_free(evaluation_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_acceptance_evaluation_rejects_contract_drift) {
    char temp_root[1024];
    char alias_path[1024];
    char *evaluation_json = NULL;
    char *drifted_json = NULL;
    size_t evaluation_size = 0u;
    size_t drifted_size = 0u;
    hala_simulate_blockdiag_acceptance_evaluation_t evaluation;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&evaluation, 0, sizeof(evaluation));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "acceptance-evaluation.drift.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json",
            &evaluation_json,
            &evaluation_size) != 0);
    ASSERT_TRUE(evaluation_size > 256u);
    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            evaluation_json,
            "\"native_self_check_pass_ratio\": 0.0",
            "\"native_self_check_pass_ratio\": 0.25",
            &drifted_json,
            &drifted_size) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            drifted_json,
            drifted_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_acceptance_evaluation(alias_path, &evaluation),
        HALA_ERR_STATE);

    hala_free(evaluation_json);
    hala_free(drifted_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_workspace_entry_loads_from_alias_copy) {
    char temp_root[1024];
    char alias_path[1024];
    char *workspace_json = NULL;
    size_t workspace_size = 0u;
    hala_simulate_blockdiag_foundation_workspace_entry_t entry;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&entry, 0, sizeof(entry));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "workspace-entry.alias.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json",
            &workspace_json,
            &workspace_size) != 0);
    ASSERT_TRUE(workspace_size > 256u);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            workspace_json,
            workspace_size) != 0);

    ASSERT_EQ(hala_simulate_blockdiag_load_foundation_workspace_entry(alias_path, &entry), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_foundation_workspace_entry_validate(&entry), HALA_OK);
    ASSERT_EQ(
        strcmp(entry.entry_id, "workspace_entry.simulate.blockdiagram.foundation"),
        0);
    ASSERT_EQ(entry.route_contract_count, 3u);
    ASSERT_EQ(
        strcmp(
            entry.route_contracts[0].target,
            "unified_desktop_shell_workspace"),
        0);
    ASSERT_EQ(entry.route_contracts[0].required_object_count, 3u);
    ASSERT_EQ(strcmp(entry.route_contracts[0].required_objects[2], "semantic_card"), 0);
    ASSERT_EQ(entry.route_contracts[1].workflow_id_count, 2u);
    ASSERT_EQ(
        strcmp(
            entry.route_contracts[1].workflow_ids[0],
            "asset_loading_and_component_configuration"),
        0);
    ASSERT_EQ(entry.route_contracts[2].package_kind_count, 3u);
    ASSERT_EQ(strcmp(entry.route_contracts[2].package_kinds[1], "component_and_solver_cache_package"), 0);
    ASSERT_EQ(strcmp(entry.route_contracts[2].workspace_entry, "hala.workspace.blockdiagram"), 0);
    ASSERT_EQ(strcmp(entry.route_contracts[2].scheduler_entry, "hala.scheduler.blockdiagram"), 0);
    ASSERT_EQ(strcmp(entry.route_contracts[2].project_entry, "hala.project.blockdiagram"), 0);
    ASSERT_TRUE(entry.route_contracts[2].public_entry != 0u);
    ASSERT_EQ(entry.public_sample_package_count, 2u);
    ASSERT_EQ(
        strcmp(
            entry.public_sample_packages[0].sample_id,
            "blockdiagram_teaching_sample"),
        0);
    ASSERT_EQ(
        strcmp(
            entry.public_sample_packages[0].template_id,
            "blockdiagram_teaching_sample"),
        0);
    ASSERT_EQ(entry.public_sample_packages[0].commitment, HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(
        strcmp(
            entry.public_sample_packages[1].scenario,
            "Multi-domain component library research reproduction"),
        0);
    ASSERT_EQ(
        strcmp(
            entry.public_sample_packages[0].result_package,
            "model_and_simulation_result_object_package"),
        0);
    ASSERT_EQ(entry.public_sample_packages[0].entry_target_count, 3u);
    ASSERT_EQ(
        strcmp(
            entry.public_sample_packages[0].entry_targets[1],
            "unified_task_scheduler"),
        0);
    ASSERT_EQ(entry.public_sample_packages[0].workflow_id_count, 3u);
    ASSERT_EQ(
        strcmp(
            entry.public_sample_packages[0].workflow_ids[0],
            "model_object_modeling_and_system_boundary_confirmation"),
        0);
    ASSERT_EQ(entry.public_sample_packages[0].diagnostic_count, 0u);
    ASSERT_TRUE(entry.acceptance_passed != 0u);

    hala_free(workspace_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_workspace_entry_rejects_contract_drift) {
    char temp_root[1024];
    char alias_path[1024];
    char *workspace_json = NULL;
    char *drifted_json = NULL;
    size_t workspace_size = 0u;
    size_t drifted_size = 0u;
    hala_simulate_blockdiag_foundation_workspace_entry_t entry;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&entry, 0, sizeof(entry));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "workspace-entry.drift.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json",
            &workspace_json,
            &workspace_size) != 0);
    ASSERT_TRUE(workspace_size > 256u);
    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            workspace_json,
            "\"route_id\": \"route.blockdiagram.desktop_shell\",\r\n      \"target\": \"unified_desktop_shell_workspace\"",
            "\"route_id\": \"route.blockdiagram.desktop_shell\",\r\n      \"target\": \"private_scheduler_lane\"",
            &drifted_json,
            &drifted_size) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            drifted_json,
            drifted_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_workspace_entry(alias_path, &entry),
        HALA_ERR_STATE);

    hala_free(workspace_json);
    hala_free(drifted_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_manifest_loads_from_alias_copy) {
    char temp_root[1024];
    char alias_path[1024];
    char *manifest_json = NULL;
    size_t manifest_size = 0u;
    hala_simulate_blockdiag_foundation_manifest_t manifest;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&manifest, 0, sizeof(manifest));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "foundation-manifest.alias.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json",
            &manifest_json,
            &manifest_size) != 0);
    ASSERT_TRUE(manifest_size > 512u);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            manifest_json,
            manifest_size) != 0);

    ASSERT_EQ(hala_simulate_blockdiag_load_foundation_manifest(alias_path, &manifest), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_foundation_manifest_validate(&manifest), HALA_OK);
    ASSERT_EQ(strcmp(manifest.packet_id, "P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001"), 0);
    ASSERT_EQ(
        strcmp(
            manifest.workspace_entry_id,
            "workspace_entry.simulate.blockdiagram.foundation"),
        0);
    ASSERT_EQ(manifest.route_contract_count, 3u);
    ASSERT_EQ(manifest.public_sample_package_count, 2u);
    ASSERT_EQ(manifest.internal_validation_package_count, 1u);
    ASSERT_EQ(
        strcmp(
            manifest.internal_validation_packages[0].sample_id,
            "blockdiagram_hardware_promotion_evaluation"),
        0);
    ASSERT_EQ(manifest.route_contracts[0].required_object_count, 3u);
    ASSERT_EQ(
        strcmp(
            manifest.route_contracts[0].required_objects[0],
            "block_diagram_object"),
        0);
    ASSERT_EQ(manifest.route_contracts[2].workflow_id_count, 3u);
    ASSERT_EQ(
        strcmp(
            manifest.route_contracts[2].workflow_ids[2],
            "solver_strategy_and_experiment_configuration"),
        0);
    ASSERT_EQ(manifest.route_contracts[2].package_kind_count, 3u);
    ASSERT_EQ(
        strcmp(
            manifest.route_contracts[2].package_kinds[0],
            "model_and_simulation_result_object_package"),
        0);
    ASSERT_EQ(
        strcmp(
            manifest.public_sample_packages[1].template_id,
            "blockdiagram_research_sample"),
        0);
    ASSERT_EQ(manifest.public_sample_packages[1].workflow_id_count, 3u);
    ASSERT_EQ(
        strcmp(
            manifest.public_sample_packages[1].workflow_ids[1],
            "asset_loading_and_component_configuration"),
        0);
    ASSERT_EQ(
        strcmp(
            manifest.internal_validation_packages[0].template_id,
            "blockdiagram_hardware_promotion_evaluation"),
        0);
    ASSERT_EQ(
        strcmp(
            manifest.internal_validation_packages[0].scenario,
            "AVX2 AVX-512 CUDA promotion evaluation"),
        0);
    ASSERT_EQ(
        manifest.internal_validation_packages[0].commitment,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_EQ(
        strcmp(
            manifest.internal_validation_packages[0].cache_package,
            "component_and_solver_cache_package"),
        0);
    ASSERT_EQ(manifest.internal_validation_packages[0].entry_target_count, 3u);
    ASSERT_EQ(manifest.internal_validation_packages[0].workflow_id_count, 3u);
    ASSERT_EQ(manifest.internal_validation_packages[0].diagnostic_count, 0u);
    ASSERT_EQ(manifest.asset_path_count, 3u);
    ASSERT_EQ(
        strcmp(
            manifest.asset_paths[0],
            "model_and_simulation_result_object_package"),
        0);
    ASSERT_TRUE(manifest.acceptance_passed != 0u);

    hala_free(manifest_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_manifest_rejects_contract_drift) {
    char temp_root[1024];
    char alias_path[1024];
    char *manifest_json = NULL;
    char *drifted_json = NULL;
    size_t manifest_size = 0u;
    size_t drifted_size = 0u;
    hala_simulate_blockdiag_foundation_manifest_t manifest;

    memset(temp_root, 0, sizeof(temp_root));
    memset(alias_path, 0, sizeof(alias_path));
    memset(&manifest, 0, sizeof(manifest));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "foundation-manifest.drift.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json",
            &manifest_json,
            &manifest_size) != 0);
    ASSERT_TRUE(manifest_size > 512u);
    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            manifest_json,
            "\"route_id\": \"route.blockdiagram.desktop_shell\",\r\n      \"target\": \"unified_desktop_shell_workspace\"",
            "\"route_id\": \"route.blockdiagram.desktop_shell\",\r\n      \"target\": \"private_scheduler_lane\"",
            &drifted_json,
            &drifted_size) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            drifted_json,
            drifted_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_manifest(alias_path, &manifest),
        HALA_ERR_STATE);

    hala_free(manifest_json);
    hala_free(drifted_json);
    (void)remove(alias_path);
    ASSERT_EQ(simulate_blockdiag_test_rmdir_single(temp_root), 0);
    PASS();
}

TEST(simulate_blockdiag_foundation_assets_load_from_inline_json_text) {
    char *packet_json = NULL;
    char *boundary_json = NULL;
    char *evaluation_json = NULL;
    char *workspace_json = NULL;
    char *manifest_json = NULL;
    size_t packet_size = 0u;
    size_t boundary_size = 0u;
    size_t evaluation_size = 0u;
    size_t workspace_size = 0u;
    size_t manifest_size = 0u;
    hala_simulate_blockdiag_foundation_packet_t packet;
    hala_simulate_blockdiag_foundation_boundary_t boundary;
    hala_simulate_blockdiag_acceptance_evaluation_t evaluation;
    hala_simulate_blockdiag_foundation_workspace_entry_t entry;
    hala_simulate_blockdiag_foundation_manifest_t manifest;

    memset(&packet, 0, sizeof(packet));
    memset(&boundary, 0, sizeof(boundary));
    memset(&evaluation, 0, sizeof(evaluation));
    memset(&entry, 0, sizeof(entry));
    memset(&manifest, 0, sizeof(manifest));

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json",
            &packet_json,
            &packet_size) != 0);
    ASSERT_TRUE(packet_size > 512u);
    ASSERT_EQ(hala_simulate_blockdiag_load_foundation_packet(packet_json, &packet), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_foundation_packet_validate(&packet), HALA_OK);
    ASSERT_EQ(strcmp(packet.packet_id, "P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001"), 0);
    ASSERT_EQ(packet.route_contract_count, 3u);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json",
            &boundary_json,
            &boundary_size) != 0);
    ASSERT_TRUE(boundary_size > 512u);
    ASSERT_EQ(hala_simulate_blockdiag_load_foundation_boundary(boundary_json, &boundary), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_foundation_boundary_validate(&boundary), HALA_OK);
    ASSERT_EQ(boundary.public_mainline.route_contract_count, 3u);
    ASSERT_EQ(boundary.internal_validation.sample_package_count, 1u);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json",
            &evaluation_json,
            &evaluation_size) != 0);
    ASSERT_TRUE(evaluation_size > 256u);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_acceptance_evaluation(evaluation_json, &evaluation),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_acceptance_evaluation_validate(&evaluation), HALA_OK);
    ASSERT_EQ(evaluation.case_report_count, 2u);
    ASSERT_TRUE(evaluation.passed != 0u);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json",
            &workspace_json,
            &workspace_size) != 0);
    ASSERT_TRUE(workspace_size > 256u);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_workspace_entry(workspace_json, &entry),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_foundation_workspace_entry_validate(&entry), HALA_OK);
    ASSERT_EQ(entry.public_sample_package_count, 2u);
    ASSERT_TRUE(entry.acceptance_passed != 0u);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json",
            &manifest_json,
            &manifest_size) != 0);
    ASSERT_TRUE(manifest_size > 512u);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_manifest(manifest_json, &manifest),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_foundation_manifest_validate(&manifest), HALA_OK);
    ASSERT_EQ(manifest.internal_validation_package_count, 1u);
    ASSERT_TRUE(manifest.acceptance_passed != 0u);

    hala_free(packet_json);
    hala_free(boundary_json);
    hala_free(evaluation_json);
    hala_free(workspace_json);
    hala_free(manifest_json);
    PASS();
}

TEST(simulate_blockdiag_foundation_surface_packet_restore_contract_is_consistent) {
    hala_simulate_blockdiag_foundation_packet_t packet;
    hala_simulate_blockdiag_foundation_workspace_entry_t entry;
    hala_simulate_blockdiag_foundation_manifest_t manifest;

    memset(&packet, 0, sizeof(packet));
    memset(&entry, 0, sizeof(entry));
    memset(&manifest, 0, sizeof(manifest));

    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_packet("foundation_packet", &packet),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_workspace_entry(
            "foundation_workspace_entry",
            &entry),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_foundation_manifest("foundation_manifest", &manifest),
        HALA_OK);

    ASSERT_TRUE(simulate_blockdiag_test_surface_packet_matches_expected(&packet.surface_packet) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_surface_packet_matches_expected(
            &entry.foundation_packet.surface_packet) != 0);
    ASSERT_TRUE(simulate_blockdiag_test_surface_packet_matches_expected(&manifest.surface_packet) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_surface_packets_match(
            &packet.surface_packet,
            &entry.foundation_packet.surface_packet) != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_surface_packets_match(
            &packet.surface_packet,
            &manifest.surface_packet) != 0);
    ASSERT_EQ(strcmp(entry.foundation_packet.packet_id, packet.packet_id), 0);
    ASSERT_EQ(strcmp(entry.foundation_packet.workspace_entry_id, entry.workspace_entry_id), 0);
    ASSERT_EQ(strcmp(manifest.packet_id, packet.packet_id), 0);
    PASS();
}

TEST(simulate_blockdiag_frozen_bundle_asset_loads_from_inline_json_text) {
    char *research_json = NULL;
    char *minified_research_json = NULL;
    size_t research_size = 0u;
    size_t minified_research_size = 0u;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json",
            &research_json,
            &research_size) != 0);
    ASSERT_TRUE(research_size > 128u);
    ASSERT_TRUE(
        simulate_blockdiag_test_json_minify(
            research_json,
            research_size,
            &minified_research_json,
            &minified_research_size) != 0);
    ASSERT_TRUE(minified_research_size < research_size);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(minified_research_json, &bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(strcmp(bundle.object.object_id, "MultiDomainResearchReproSample_object"), 0);
    ASSERT_EQ(bundle.object.freeze_contract_failure_count, 0u);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    hala_free(research_json);
    hala_free(minified_research_json);
    PASS();
}

TEST(simulate_blockdiag_sample_package_exports_and_loads_match_canonical_assets) {
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;
    char *json = NULL;
    size_t required_size = 0u;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(
        hala_simulate_blockdiag_export_sample_json("teaching_sample", NULL, 0u, &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 128u);

    json = (char *)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(
        hala_simulate_blockdiag_export_sample_json(
            "blockdiagram_teaching_sample",
            json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"object_id\": \"BlockDiagramTeachingSample_object\""));
    ASSERT_NOT_NULL(strstr(json, "\"display_name\": \"BlockDiagramTeachingSample\""));
    ASSERT_NOT_NULL(strstr(json, "\"canvas_name\": \"BlockDiagramTeachingSample_canvas\""));
    hala_free(json);
    json = NULL;

    ASSERT_EQ(
        hala_simulate_blockdiag_load_sample_bundle("blockdiagram_teaching_sample.json", &bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(strcmp(bundle.object.object_id, "BlockDiagramTeachingSample_object"), 0);
    ASSERT_EQ(strcmp(bundle.object.display_name, "BlockDiagramTeachingSample"), 0);
    ASSERT_EQ(strcmp(bundle.layout.canvas_name, "BlockDiagramTeachingSample_canvas"), 0);
    ASSERT_EQ(strcmp(bundle.semantic_card.title, "BlockDiagramTeachingSample"), 0);
    ASSERT_EQ(strcmp(bundle.object.blocks[0].block_id, "step"), 0);
    ASSERT_EQ(strcmp(bundle.object.blocks[1].block_id, "integrator"), 0);
    ASSERT_EQ(strcmp(bundle.object.blocks[2].block_id, "gain"), 0);
    hala_simulate_blockdiag_bundle_destroy(&bundle);

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));
    ASSERT_EQ(hala_simulate_blockdiag_load_sample_bundle("research_sample", &bundle), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(strcmp(bundle.object.object_id, "MultiDomainResearchReproSample_object"), 0);
    ASSERT_EQ(strcmp(bundle.object.display_name, "MultiDomainResearchReproSample"), 0);
    ASSERT_EQ(strcmp(bundle.object.blocks[2].block_id, "transport"), 0);
    ASSERT_EQ(strcmp(bundle.semantic_card.title, "MultiDomainResearchReproSample"), 0);
    hala_simulate_blockdiag_bundle_destroy(&bundle);

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));
    ASSERT_EQ(
        hala_simulate_blockdiag_load_sample_bundle(
            "blockdiagram_hardware_promotion_evaluation",
            &bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(
        strcmp(bundle.object.object_id, "BlockDiagramHardwarePromotionEvaluation_object"),
        0);
    ASSERT_EQ(
        strcmp(bundle.object.display_name, "BlockDiagramHardwarePromotionEvaluation"),
        0);
    ASSERT_EQ(strcmp(bundle.object.blocks[5].block_id, "roi_accumulator"), 0);
    ASSERT_EQ(
        strcmp(bundle.semantic_card.title, "BlockDiagramHardwarePromotionEvaluation"),
        0);
    hala_simulate_blockdiag_bundle_destroy(&bundle);
    PASS();
}

TEST(simulate_blockdiag_freeze_stage_assets_materialize_under_repo_root) {
    char temp_root[1024];
    char foundation_packet_path[1024];
    char hardware_path[1024];
    char *foundation_json = NULL;
    char *hardware_json = NULL;
    size_t foundation_size = 0u;
    size_t hardware_size = 0u;
    uint32_t written_count = 0u;

    memset(temp_root, 0, sizeof(temp_root));
    memset(foundation_packet_path, 0, sizeof(foundation_packet_path));
    memset(hardware_path, 0, sizeof(hardware_path));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);

    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            foundation_packet_path,
            sizeof(foundation_packet_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            hardware_path,
            sizeof(hardware_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json") != 0);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            foundation_packet_path,
            &foundation_json,
            &foundation_size) != 0);
    ASSERT_TRUE(foundation_size > 64u);
    ASSERT_NOT_NULL(strstr(
        foundation_json,
        "\"packet\": \"P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001\""));

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            hardware_path,
            &hardware_json,
            &hardware_size) != 0);
    ASSERT_TRUE(hardware_size > 64u);
    ASSERT_NOT_NULL(strstr(
        hardware_json,
        "\"BlockDiagramHardwarePromotionEvaluation\""));

    hala_free(foundation_json);
    hala_free(hardware_json);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_export_and_materialization_flow_through_shared_memory_stats) {
    char temp_root[1024];
    hala_mem_stats_t before;
    hala_mem_stats_t after_export;
    hala_mem_stats_t after_materialize;
    size_t required_size = 0u;
    char* json = NULL;
    uint32_t written_count = 0u;

    memset(temp_root, 0, sizeof(temp_root));
    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_export_asset_json(
            "foundation_packet",
            NULL,
            0u,
            &required_size),
        HALA_OK);
    ASSERT_TRUE(required_size > 64u);

    json = (char*)hala_alloc(required_size);
    ASSERT_NOT_NULL(json);
    ASSERT_EQ(
        hala_simulate_blockdiag_export_asset_json(
            "foundation_packet",
            json,
            required_size,
            &required_size),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(json, "\"packet\": \"P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001\""));
    hala_free(json);
    json = NULL;

    after_export = hala_mem_get_stats();
    ASSERT_EQ_I64(after_export.bytes_allocated, 0);
    ASSERT_TRUE(after_export.alloc_count > before.alloc_count);
    ASSERT_TRUE(after_export.free_count > before.free_count);
    ASSERT_TRUE(after_export.peak_bytes > 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);

    after_materialize = hala_mem_get_stats();
    ASSERT_EQ_I64(after_materialize.bytes_allocated, 0);
    ASSERT_TRUE(after_materialize.alloc_count > after_export.alloc_count);
    ASSERT_TRUE(after_materialize.free_count > after_export.free_count);
    ASSERT_TRUE(after_materialize.peak_bytes >= after_materialize.bytes_allocated);

    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_canonical_materialized_teaching_sample_passes_contract_probe) {
    char temp_root[1024];
    char teaching_path[1024];
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(temp_root, 0, sizeof(temp_root));
    memset(teaching_path, 0, sizeof(teaching_path));
    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            teaching_path,
            sizeof(teaching_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json") != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(teaching_path, &bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(bundle.object.freeze_contract_failure_count, 0u);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_tampered_materialized_teaching_sample_is_rejected_with_contract_diagnostics) {
    char temp_root[1024];
    char teaching_path[1024];
    char tampered_path[1024];
    char* teaching_json = NULL;
    char* mutated_json = NULL;
    char* next_json = NULL;
    size_t teaching_size = 0u;
    size_t mutated_size = 0u;
    size_t next_size = 0u;
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(temp_root, 0, sizeof(temp_root));
    memset(teaching_path, 0, sizeof(teaching_path));
    memset(tampered_path, 0, sizeof(tampered_path));
    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            teaching_path,
            sizeof(teaching_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            tampered_path,
            sizeof(tampered_path),
            temp_root,
            "tampered_teaching_sample.json") != 0);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            teaching_path,
            &teaching_json,
            &teaching_size) != 0);
    ASSERT_TRUE(teaching_size > 128u);

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            teaching_json,
            "\"version\": \"HALA_BLOCK_DIAGRAM_PACKAGE_V1\"",
            "\"version\": \"hala.package.legacy.v0\"",
            &mutated_json,
            &mutated_size) != 0);
    hala_free(teaching_json);
    teaching_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"schema_version\": \"hala.simulate.blockdiagram.object.v1\"",
            "\"schema_version\": \"hala.simulate.blockdiagram.object.v0\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"diagram_name\": \"BlockDiagramTeachingSample\"",
            "\"diagram_name\": \"LegacyTeachingSample\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"parameter_schema_version\": \"hala.simulate.blockdiagram.parameters.v1\"",
            "\"parameter_schema_version\": \"hala.simulate.blockdiagram.parameters.v0\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"boundary_role\": \"input\"",
            "\"boundary_role\": \"external\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"boundary_role\": \"internal\"",
            "\"boundary_role\": \"output\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            tampered_path,
            mutated_json,
            mutated_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(tampered_path, &bundle),
        HALA_ERR_STATE);
    ASSERT_TRUE(bundle.object.freeze_contract_failure_count > 0u);
    ASSERT_TRUE(bundle.object.warnings != NULL);
    ASSERT_TRUE(hala_warning_set_stored_count(bundle.object.warnings) > 0);

    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted == 0u);
    ASSERT_TRUE(simulate_blockdiag_test_report_contains(&report, "version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "block_diagram_object.schema_version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "block_diagram_object.diagram_name mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "parameter_schema_version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "boundary_role is invalid") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "boundary_role mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_warning_contains(
            bundle.object.warnings,
            "version mismatch") != 0);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    hala_free(mutated_json);
    (void)remove(tampered_path);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_canonical_materialized_research_sample_passes_contract_probe) {
    char temp_root[1024];
    char research_path[1024];
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(temp_root, 0, sizeof(temp_root));
    memset(research_path, 0, sizeof(research_path));
    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            research_path,
            sizeof(research_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json") != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(research_path, &bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(bundle.object.freeze_contract_failure_count, 0u);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_research_materialized_contract_fallback_accepts_non_contract_drift) {
    char temp_root[1024];
    char research_path[1024];
    char* research_json = NULL;
    char* drifted_json = NULL;
    size_t research_size = 0u;
    size_t drifted_size = 0u;
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(temp_root, 0, sizeof(temp_root));
    memset(research_path, 0, sizeof(research_path));
    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            research_path,
            sizeof(research_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json") != 0);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            research_path,
            &research_json,
            &research_size) != 0);
    ASSERT_TRUE(research_size > 128u);
    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            research_json,
            "\"diagnostics\": []",
            "\"diagnostics\": [\"non_contract_drift\"]",
            &drifted_json,
            &drifted_size) != 0);
    hala_free(research_json);
    research_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            research_path,
            drifted_json,
            drifted_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(research_path, &bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(bundle.object.freeze_contract_failure_count, 0u);
    ASSERT_EQ(strcmp(bundle.object.object_id, "MultiDomainResearchReproSample_object"), 0);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    hala_free(drifted_json);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_tampered_materialized_research_sample_is_rejected_with_contract_diagnostics) {
    char temp_root[1024];
    char research_path[1024];
    char* research_json = NULL;
    char* mutated_json = NULL;
    char* next_json = NULL;
    size_t research_size = 0u;
    size_t mutated_size = 0u;
    size_t next_size = 0u;
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(temp_root, 0, sizeof(temp_root));
    memset(research_path, 0, sizeof(research_path));
    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            research_path,
            sizeof(research_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json") != 0);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            research_path,
            &research_json,
            &research_size) != 0);
    ASSERT_TRUE(research_size > 128u);

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            research_json,
            "\"version\": \"HALA_BLOCK_DIAGRAM_PACKAGE_V1\"",
            "\"version\": \"hala.package.legacy.v0\"",
            &mutated_json,
            &mutated_size) != 0);
    hala_free(research_json);
    research_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"schema_version\": \"hala.simulate.blockdiagram.object.v1\"",
            "\"schema_version\": \"hala.simulate.blockdiagram.object.v0\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"diagram_name\": \"MultiDomainResearchReproSample\"",
            "\"diagram_name\": \"LegacyResearchSample\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"diagram_name\": \"MultiDomainResearchReproSample\"",
            "\"diagram_name\": \"LegacyResearchSample\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"diagram_name\": \"MultiDomainResearchReproSample\"",
            "\"diagram_name\": \"LegacyResearchSample\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"parameter_schema_version\": \"hala.simulate.blockdiagram.parameters.v1\"",
            "\"parameter_schema_version\": \"hala.simulate.blockdiagram.parameters.v0\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"boundary_role\": \"input\"",
            "\"boundary_role\": \"external\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"boundary_role\": \"internal\"",
            "\"boundary_role\": \"output\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            research_path,
            mutated_json,
            mutated_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(research_path, &bundle),
        HALA_ERR_STATE);
    ASSERT_TRUE(bundle.object.freeze_contract_failure_count > 0u);
    ASSERT_TRUE(bundle.object.warnings != NULL);
    ASSERT_TRUE(hala_warning_set_stored_count(bundle.object.warnings) > 0);

    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted == 0u);
    ASSERT_TRUE(simulate_blockdiag_test_report_contains(&report, "version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "block_diagram_object.schema_version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "block_diagram_object.diagram_name mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "connection_topology_table.diagram_name mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "layout_record.diagram_name mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "parameter_schema_version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "boundary_role is invalid") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "boundary_role mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_warning_contains(
            bundle.object.warnings,
            "version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_warning_contains(
            bundle.object.warnings,
            "diagram_name mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_warning_contains(
            bundle.object.warnings,
            "parameter_schema_version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_warning_contains(
            bundle.object.warnings,
            "boundary_role is invalid") != 0);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    hala_free(mutated_json);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_hardware_materialized_contract_fallback_accepts_non_contract_drift) {
    char temp_root[1024];
    char hardware_path[1024];
    char* hardware_json = NULL;
    char* drifted_json = NULL;
    size_t hardware_size = 0u;
    size_t drifted_size = 0u;
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(temp_root, 0, sizeof(temp_root));
    memset(hardware_path, 0, sizeof(hardware_path));
    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            hardware_path,
            sizeof(hardware_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json") != 0);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            hardware_path,
            &hardware_json,
            &hardware_size) != 0);
    ASSERT_TRUE(hardware_size > 128u);
    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            hardware_json,
            "\"diagnostics\": []",
            "\"diagnostics\": [\"non_contract_drift\"]",
            &drifted_json,
            &drifted_size) != 0);
    hala_free(hardware_json);
    hardware_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            hardware_path,
            drifted_json,
            drifted_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(hardware_path, &bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(bundle.object.freeze_contract_failure_count, 0u);
    ASSERT_EQ(
        strcmp(bundle.object.display_name, "BlockDiagramHardwarePromotionEvaluation"),
        0);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    hala_free(drifted_json);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_tampered_materialized_hardware_sample_is_rejected_with_contract_diagnostics) {
    char temp_root[1024];
    char hardware_path[1024];
    char* hardware_json = NULL;
    char* mutated_json = NULL;
    char* next_json = NULL;
    size_t hardware_size = 0u;
    size_t mutated_size = 0u;
    size_t next_size = 0u;
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(temp_root, 0, sizeof(temp_root));
    memset(hardware_path, 0, sizeof(hardware_path));
    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            hardware_path,
            sizeof(hardware_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json") != 0);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            hardware_path,
            &hardware_json,
            &hardware_size) != 0);
    ASSERT_TRUE(hardware_size > 128u);

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            hardware_json,
            "\"version\": \"HALA_BLOCK_DIAGRAM_PACKAGE_V1\"",
            "\"version\": \"hala.package.legacy.v0\"",
            &mutated_json,
            &mutated_size) != 0);
    hala_free(hardware_json);
    hardware_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"schema_version\": \"hala.simulate.blockdiagram.object.v1\"",
            "\"schema_version\": \"hala.simulate.blockdiagram.object.v0\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"diagram_name\": \"BlockDiagramHardwarePromotionEvaluation\"",
            "\"diagram_name\": \"LegacyHardwarePromotionEvaluation\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"diagram_name\": \"BlockDiagramHardwarePromotionEvaluation\"",
            "\"diagram_name\": \"LegacyHardwarePromotionEvaluation\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"diagram_name\": \"BlockDiagramHardwarePromotionEvaluation\"",
            "\"diagram_name\": \"LegacyHardwarePromotionEvaluation\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"parameter_schema_version\": \"hala.simulate.blockdiagram.parameters.v1\"",
            "\"parameter_schema_version\": \"hala.simulate.blockdiagram.parameters.v0\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"boundary_role\": \"input\"",
            "\"boundary_role\": \"external\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_replace_once(
            mutated_json,
            "\"boundary_role\": \"output\"",
            "\"boundary_role\": \"internal\"",
            &next_json,
            &next_size) != 0);
    hala_free(mutated_json);
    mutated_json = next_json;
    mutated_size = next_size;
    next_json = NULL;

    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            hardware_path,
            mutated_json,
            mutated_size) != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(hardware_path, &bundle),
        HALA_ERR_STATE);
    ASSERT_TRUE(bundle.object.freeze_contract_failure_count > 0u);
    ASSERT_TRUE(bundle.object.warnings != NULL);
    ASSERT_TRUE(hala_warning_set_stored_count(bundle.object.warnings) > 0);

    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted == 0u);
    ASSERT_TRUE(simulate_blockdiag_test_report_contains(&report, "version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "block_diagram_object.schema_version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "block_diagram_object.diagram_name mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "connection_topology_table.diagram_name mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "layout_record.diagram_name mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "parameter_schema_version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "boundary_role is invalid") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_report_contains(
            &report,
            "boundary_role mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_warning_contains(
            bundle.object.warnings,
            "version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_warning_contains(
            bundle.object.warnings,
            "diagram_name mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_warning_contains(
            bundle.object.warnings,
            "parameter_schema_version mismatch") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_warning_contains(
            bundle.object.warnings,
            "boundary_role is invalid") != 0);

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    hala_free(mutated_json);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_frozen_bundle_assets_load_from_materialized_paths) {
    char temp_root[1024];
    char teaching_path[1024];
    char alias_path[1024];
    char foundation_packet_path[1024];
    char *teaching_json = NULL;
    char *minified_teaching_json = NULL;
    size_t teaching_size = 0u;
    size_t minified_teaching_size = 0u;
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(temp_root, 0, sizeof(temp_root));
    memset(teaching_path, 0, sizeof(teaching_path));
    memset(alias_path, 0, sizeof(alias_path));
    memset(foundation_packet_path, 0, sizeof(foundation_packet_path));
    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);

    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            teaching_path,
            sizeof(teaching_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            foundation_packet_path,
            sizeof(foundation_packet_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json") != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(teaching_path, &bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(strcmp(bundle.object.display_name, "BlockDiagramTeachingSample"), 0);
    hala_simulate_blockdiag_bundle_destroy(&bundle);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            teaching_path,
            &teaching_json,
            &teaching_size) != 0);
    ASSERT_TRUE(teaching_size > 128u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            alias_path,
            sizeof(alias_path),
            temp_root,
            "minified_teaching_copy.json") != 0);
    ASSERT_TRUE(
        simulate_blockdiag_test_json_minify(
            teaching_json,
            teaching_size,
            &minified_teaching_json,
            &minified_teaching_size) != 0);
    ASSERT_TRUE(minified_teaching_size < teaching_size);
    ASSERT_TRUE(
        simulate_blockdiag_test_write_text_file(
            alias_path,
            minified_teaching_json,
            minified_teaching_size) != 0);

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));
    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(alias_path, &bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(strcmp(bundle.object.display_name, "BlockDiagramTeachingSample"), 0);
    hala_simulate_blockdiag_bundle_destroy(&bundle);

    memset(&bundle, 0, sizeof(bundle));
    ASSERT_EQ(
        hala_simulate_blockdiag_load_frozen_asset_bundle(foundation_packet_path, &bundle),
        HALA_ERR_INVALID_ARG);

    hala_free(teaching_json);
    hala_free(minified_teaching_json);
    (void)remove(alias_path);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_generic_restore_bundle_loaders_accept_sample_aliases_and_inline_json) {
    char temp_root[1024];
    char research_path[1024];
    char* research_json = NULL;
    size_t research_size = 0u;
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_bundle_t package_bundle;
    hala_simulate_blockdiag_bundle_t diagram_bundle;
    hala_simulate_blockdiag_bundle_t inline_bundle;
    hala_simulate_blockdiag_acceptance_report_t report;

    memset(temp_root, 0, sizeof(temp_root));
    memset(research_path, 0, sizeof(research_path));
    memset(&package_bundle, 0, sizeof(package_bundle));
    memset(&diagram_bundle, 0, sizeof(diagram_bundle));
    memset(&inline_bundle, 0, sizeof(inline_bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            research_path,
            sizeof(research_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json") != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_package("teaching_sample", &package_bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&package_bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(strcmp(package_bundle.object.display_name, "BlockDiagramTeachingSample"), 0);
    hala_simulate_blockdiag_bundle_destroy(&package_bundle);

    memset(&report, 0, sizeof(report));
    ASSERT_EQ(
        hala_simulate_blockdiag_load_block_diagram(research_path, &diagram_bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&diagram_bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(
        strcmp(diagram_bundle.object.object_id, "MultiDomainResearchReproSample_object"),
        0);
    ASSERT_EQ(
        strcmp(diagram_bundle.semantic_card.title, "MultiDomainResearchReproSample"),
        0);
    hala_simulate_blockdiag_bundle_destroy(&diagram_bundle);

    ASSERT_TRUE(
        simulate_blockdiag_test_read_text_file(
            research_path,
            &research_json,
            &research_size) != 0);
    ASSERT_TRUE(research_size > 128u);

    memset(&report, 0, sizeof(report));
    ASSERT_EQ(
        hala_simulate_blockdiag_load_package(research_json, &inline_bundle),
        HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_bundle_validate(&inline_bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted != 0u);
    ASSERT_EQ(strcmp(inline_bundle.object.display_name, "MultiDomainResearchReproSample"), 0);

    hala_simulate_blockdiag_bundle_destroy(&inline_bundle);
    hala_free(research_json);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_generic_formal_object_loader_extracts_research_sample_sections) {
    char temp_root[1024];
    char research_path[1024];
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_formal_object_payload_t formal_object;

    memset(temp_root, 0, sizeof(temp_root));
    memset(research_path, 0, sizeof(research_path));
    memset(&formal_object, 0, sizeof(formal_object));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            research_path,
            sizeof(research_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json") != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "block_diagram_object",
            research_path,
            &formal_object),
        HALA_OK);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_BLOCK_DIAGRAM_OBJECT);
    ASSERT_EQ(
        hala_simulate_blockdiag_object_validate(&formal_object.value.block_diagram_object),
        HALA_OK);
    ASSERT_EQ(
        strcmp(
            formal_object.value.block_diagram_object.display_name,
            "MultiDomainResearchReproSample"),
        0);
    hala_simulate_blockdiag_formal_object_payload_destroy(&formal_object);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "connection_topology_table",
            "research_sample",
            &formal_object),
        HALA_OK);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_CONNECTION_TOPOLOGY_TABLE);
    ASSERT_EQ(formal_object.value.connection_topology_table.connection_count, 7u);
    hala_simulate_blockdiag_formal_object_payload_destroy(&formal_object);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "layout_record",
            "blockdiagram_research_sample",
            &formal_object),
        HALA_OK);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_LAYOUT_RECORD);
    ASSERT_EQ(formal_object.value.layout_record.node_count, 7u);
    ASSERT_EQ(formal_object.value.layout_record.wire_count, 7u);
    hala_simulate_blockdiag_formal_object_payload_destroy(&formal_object);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "semantic_card",
            research_path,
            &formal_object),
        HALA_OK);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_SEMANTIC_CARD);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_validate(&formal_object.value.semantic_card),
        HALA_OK);
    ASSERT_TRUE(formal_object.value.semantic_card.reference_count >= 3u);
    hala_simulate_blockdiag_formal_object_payload_destroy(&formal_object);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "workspace_entry",
            "research_sample",
            &formal_object),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_NONE);

    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_formal_object_loaders_extract_research_sample_objects) {
    char temp_root[1024];
    char research_path[1024];
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_object_t object;
    hala_simulate_blockdiag_topology_table_t topology;
    hala_simulate_blockdiag_layout_record_t layout;
    hala_simulate_blockdiag_semantic_card_t card;

    memset(temp_root, 0, sizeof(temp_root));
    memset(research_path, 0, sizeof(research_path));
    memset(&object, 0, sizeof(object));
    memset(&topology, 0, sizeof(topology));
    memset(&layout, 0, sizeof(layout));
    memset(&card, 0, sizeof(card));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            research_path,
            sizeof(research_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json") != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_block_diagram_object(research_path, &object),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_connection_topology_table(research_path, &topology),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_layout_record("research_sample", &layout),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_semantic_card("blockdiagram_research_sample", &card),
        HALA_OK);

    ASSERT_EQ(hala_simulate_blockdiag_object_validate(&object), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_topology_validate(&object, &topology), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_layout_validate(&object, &layout), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_semantic_card_validate(&card), HALA_OK);
    ASSERT_EQ(strcmp(object.object_id, "blockdiagram_research_sample"), 0);
    ASSERT_EQ(object.block_count, 7u);
    ASSERT_EQ(topology.connection_count, 7u);
    ASSERT_EQ(layout.node_count, 7u);
    ASSERT_EQ(layout.wire_count, 7u);
    ASSERT_TRUE(card.workflow_count >= 3u);
    ASSERT_TRUE(card.reference_count >= 3u);

    hala_simulate_blockdiag_object_destroy(&object);
    hala_simulate_blockdiag_topology_destroy(&topology);
    hala_simulate_blockdiag_layout_destroy(&layout);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_generic_formal_object_loader_extracts_hardware_sample_sections) {
    char temp_root[1024];
    char hardware_path[1024];
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_formal_object_payload_t formal_object;

    memset(temp_root, 0, sizeof(temp_root));
    memset(hardware_path, 0, sizeof(hardware_path));
    memset(&formal_object, 0, sizeof(formal_object));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            hardware_path,
            sizeof(hardware_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json") != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "block_diagram_object",
            hardware_path,
            &formal_object),
        HALA_OK);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_BLOCK_DIAGRAM_OBJECT);
    ASSERT_EQ(
        hala_simulate_blockdiag_object_validate(&formal_object.value.block_diagram_object),
        HALA_OK);
    ASSERT_EQ(
        strcmp(
            formal_object.value.block_diagram_object.display_name,
            "BlockDiagramHardwarePromotionEvaluation"),
        0);
    hala_simulate_blockdiag_formal_object_payload_destroy(&formal_object);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "connection_topology_table",
            "hardware_promotion_evaluation",
            &formal_object),
        HALA_OK);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_CONNECTION_TOPOLOGY_TABLE);
    ASSERT_EQ(formal_object.value.connection_topology_table.connection_count, 9u);
    hala_simulate_blockdiag_formal_object_payload_destroy(&formal_object);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "layout_record",
            "blockdiagram_hardware_promotion_evaluation",
            &formal_object),
        HALA_OK);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_LAYOUT_RECORD);
    ASSERT_EQ(formal_object.value.layout_record.node_count, 10u);
    ASSERT_EQ(formal_object.value.layout_record.wire_count, 9u);
    hala_simulate_blockdiag_formal_object_payload_destroy(&formal_object);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "semantic_card",
            hardware_path,
            &formal_object),
        HALA_OK);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_SEMANTIC_CARD);
    ASSERT_EQ(
        hala_simulate_blockdiag_semantic_card_validate(&formal_object.value.semantic_card),
        HALA_OK);
    ASSERT_TRUE(formal_object.value.semantic_card.internal_only_count >= 4u);
    ASSERT_TRUE(formal_object.value.semantic_card.promotion_step_count >= 5u);
    hala_simulate_blockdiag_formal_object_payload_destroy(&formal_object);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_formal_object(
            "workspace_entry",
            "hardware_promotion_evaluation",
            &formal_object),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        formal_object.kind,
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_NONE);

    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_formal_object_loaders_extract_hardware_sample_objects) {
    char temp_root[1024];
    char hardware_path[1024];
    uint32_t written_count = 0u;
    hala_simulate_blockdiag_object_t object;
    hala_simulate_blockdiag_topology_table_t topology;
    hala_simulate_blockdiag_layout_record_t layout;
    hala_simulate_blockdiag_semantic_card_t card;

    memset(temp_root, 0, sizeof(temp_root));
    memset(hardware_path, 0, sizeof(hardware_path));
    memset(&object, 0, sizeof(object));
    memset(&topology, 0, sizeof(topology));
    memset(&layout, 0, sizeof(layout));
    memset(&card, 0, sizeof(card));

    ASSERT_TRUE(simulate_blockdiag_test_create_temp_dir(temp_root, sizeof(temp_root)) != 0);
    ASSERT_EQ(
        hala_simulate_blockdiag_write_freeze_stage_assets(temp_root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, 9u);
    ASSERT_TRUE(
        simulate_blockdiag_test_join_path(
            hardware_path,
            sizeof(hardware_path),
            temp_root,
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json") != 0);

    ASSERT_EQ(
        hala_simulate_blockdiag_load_block_diagram_object(hardware_path, &object),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_connection_topology_table(hardware_path, &topology),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_layout_record("hardware_promotion_evaluation", &layout),
        HALA_OK);
    ASSERT_EQ(
        hala_simulate_blockdiag_load_semantic_card(
            "blockdiagram_hardware_promotion_evaluation",
            &card),
        HALA_OK);

    ASSERT_EQ(hala_simulate_blockdiag_object_validate(&object), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_topology_validate(&object, &topology), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_layout_validate(&object, &layout), HALA_OK);
    ASSERT_EQ(hala_simulate_blockdiag_semantic_card_validate(&card), HALA_OK);
    ASSERT_EQ(strcmp(object.display_name, "BlockDiagramHardwarePromotionEvaluation"), 0);
    ASSERT_EQ(object.block_count, 10u);
    ASSERT_EQ(topology.connection_count, 9u);
    ASSERT_EQ(layout.node_count, 10u);
    ASSERT_EQ(layout.wire_count, 9u);
    ASSERT_TRUE(card.internal_only_count >= 4u);
    ASSERT_TRUE(card.solver_profile_count >= 2u);

    hala_simulate_blockdiag_object_destroy(&object);
    hala_simulate_blockdiag_topology_destroy(&topology);
    hala_simulate_blockdiag_layout_destroy(&layout);
    simulate_blockdiag_test_cleanup_materialized_repo_root(temp_root);
    PASS();
}

TEST(simulate_blockdiag_self_check_passes_via_public_header) {
    ASSERT_EQ(hala_simulate_blockdiag_run_self_check(), 0);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_simulate_blockdiag_freeze");
    RUN_TEST(simulate_blockdiag_teaching_sample_builds_via_public_header);
    RUN_TEST(simulate_blockdiag_semantic_card_formal_declarations_are_idempotent_and_unique);
    RUN_TEST(simulate_blockdiag_nonfinite_signal_budget_is_enforced_in_bundle_validation);
    RUN_TEST(simulate_blockdiag_asset_exports_are_sized_and_canonical);
    RUN_TEST(simulate_blockdiag_frozen_asset_descriptors_are_public_and_stable);
    RUN_TEST(simulate_blockdiag_descriptor_lookup_from_text_matches_frozen_assets);
    RUN_TEST(simulate_blockdiag_foundation_freeze_loads_from_alias_copy);
    RUN_TEST(simulate_blockdiag_foundation_freeze_loads_from_inline_json_text);
    RUN_TEST(simulate_blockdiag_foundation_freeze_rejects_contract_drift);
    RUN_TEST(simulate_blockdiag_foundation_freeze_formal_objects_publish_required_integration_targets);
    RUN_TEST(simulate_blockdiag_foundation_packet_loads_from_alias_copy);
    RUN_TEST(simulate_blockdiag_foundation_packet_rejects_contract_drift);
    RUN_TEST(simulate_blockdiag_foundation_boundary_loads_from_alias_copy);
    RUN_TEST(simulate_blockdiag_foundation_boundary_rejects_contract_drift);
    RUN_TEST(simulate_blockdiag_acceptance_evaluation_loads_from_alias_copy);
    RUN_TEST(simulate_blockdiag_acceptance_evaluation_rejects_contract_drift);
    RUN_TEST(simulate_blockdiag_foundation_workspace_entry_loads_from_alias_copy);
    RUN_TEST(simulate_blockdiag_foundation_workspace_entry_rejects_contract_drift);
    RUN_TEST(simulate_blockdiag_foundation_manifest_loads_from_alias_copy);
    RUN_TEST(simulate_blockdiag_foundation_manifest_rejects_contract_drift);
    RUN_TEST(simulate_blockdiag_foundation_assets_load_from_inline_json_text);
    RUN_TEST(simulate_blockdiag_foundation_surface_packet_restore_contract_is_consistent);
    RUN_TEST(simulate_blockdiag_frozen_bundle_asset_loads_from_inline_json_text);
    RUN_TEST(simulate_blockdiag_sample_package_exports_and_loads_match_canonical_assets);
    RUN_TEST(simulate_blockdiag_generic_restore_bundle_loaders_accept_sample_aliases_and_inline_json);
    RUN_TEST(simulate_blockdiag_generic_formal_object_loader_extracts_research_sample_sections);
    RUN_TEST(simulate_blockdiag_freeze_stage_assets_materialize_under_repo_root);
    RUN_TEST(simulate_blockdiag_export_and_materialization_flow_through_shared_memory_stats);
    RUN_TEST(simulate_blockdiag_canonical_materialized_teaching_sample_passes_contract_probe);
    RUN_TEST(simulate_blockdiag_tampered_materialized_teaching_sample_is_rejected_with_contract_diagnostics);
    RUN_TEST(simulate_blockdiag_canonical_materialized_research_sample_passes_contract_probe);
    RUN_TEST(simulate_blockdiag_research_materialized_contract_fallback_accepts_non_contract_drift);
    RUN_TEST(simulate_blockdiag_tampered_materialized_research_sample_is_rejected_with_contract_diagnostics);
    RUN_TEST(simulate_blockdiag_hardware_materialized_contract_fallback_accepts_non_contract_drift);
    RUN_TEST(simulate_blockdiag_tampered_materialized_hardware_sample_is_rejected_with_contract_diagnostics);
    RUN_TEST(simulate_blockdiag_frozen_bundle_assets_load_from_materialized_paths);
    RUN_TEST(simulate_blockdiag_formal_object_loaders_extract_research_sample_objects);
    RUN_TEST(simulate_blockdiag_generic_formal_object_loader_extracts_hardware_sample_sections);
    RUN_TEST(simulate_blockdiag_formal_object_loaders_extract_hardware_sample_objects);
    RUN_TEST(simulate_blockdiag_self_check_passes_via_public_header);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
