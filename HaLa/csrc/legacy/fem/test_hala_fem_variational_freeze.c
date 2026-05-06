#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_fem.h"
#include "../../include/hala_memory.h"

#include "../../tests/hala_test.h"

#include <stdio.h>
#include <string.h>

#ifdef HALA_WINDOWS
#include <direct.h>
#define HALA_TEST_GETCWD _getcwd
#else
#include <sys/stat.h>
#include <unistd.h>
#define HALA_TEST_GETCWD getcwd
#endif

static bool hala_test_csv_has_token(const char* csv, const char* token) {
    const size_t token_length = (token != NULL) ? strlen(token) : 0u;
    const char* cursor = csv;
    if (csv == NULL || token == NULL || token_length == 0u) {
        return false;
    }
    while (*cursor != '\0') {
        const char* start = cursor;
        const char* end;
        while (*start == ',' || *start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') {
            ++start;
        }
        end = start;
        while (*end != '\0' && *end != ',') {
            ++end;
        }
        while (end > start
            && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) {
            --end;
        }
        if ((size_t)(end - start) == token_length && strncmp(start, token, token_length) == 0) {
            return true;
        }
        cursor = end;
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return false;
}

static bool hala_test_file_exists(const char* path) {
    FILE* file;
    if (path == NULL) {
        return false;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    fclose(file);
    return true;
}

static bool hala_test_formal_asset_catalog_has(const char* entry) {
    size_t index;
    if (entry == NULL || entry[0] == '\0') {
        return false;
    }
    for (index = 0u; index < hala_fem_formal_asset_catalog_count(); ++index) {
        const char* candidate = hala_fem_formal_asset_catalog_at(index);
        if (candidate != NULL && strcmp(candidate, entry) == 0) {
            return true;
        }
    }
    return false;
}

static bool hala_test_join_path(
    char* out_path,
    size_t out_path_size,
    const char* root,
    const char* tail)
{
    int written;
    if (out_path == NULL || out_path_size == 0u || tail == NULL || tail[0] == '\0') {
        return false;
    }
    if (root == NULL || root[0] == '\0') {
        written = snprintf(out_path, out_path_size, "%s", tail);
    } else {
        written = snprintf(out_path, out_path_size, "%s/%s", root, tail);
    }
    return written >= 0 && (size_t)written < out_path_size;
}

static bool hala_test_store_string(char* out_text, size_t out_text_size, const char* text) {
    int written;
    if (out_text == NULL || out_text_size == 0u || text == NULL) {
        return false;
    }
    written = snprintf(out_text, out_text_size, "%s", text);
    return written >= 0 && (size_t)written < out_text_size;
}

static bool hala_test_is_path_separator(char ch) {
    return ch == '/' || ch == '\\';
}

static void hala_test_normalize_path_separators(char* path) {
    if (path == NULL) {
        return;
    }
    while (*path != '\0') {
        if (*path == '\\') {
            *path = '/';
        }
        ++path;
    }
}

static bool hala_test_trim_to_parent_directory(char* path) {
    size_t length;
    if (path == NULL || path[0] == '\0') {
        return false;
    }
    length = strlen(path);
    while (length > 0u && hala_test_is_path_separator(path[length - 1u])) {
        path[--length] = '\0';
    }
    while (length > 0u && !hala_test_is_path_separator(path[length - 1u])) {
        --length;
    }
    while (length > 0u && hala_test_is_path_separator(path[length - 1u])) {
        --length;
    }
    path[length] = '\0';
    return length > 0u;
}

static bool hala_test_has_shipped_foundation_assets(const char* root) {
    char foundation_path[1024];
    char task_sheet_path[1024];
    char workspace_path[1024];
    if (root == NULL || root[0] == '\0') {
        return false;
    }
    return hala_test_join_path(
            foundation_path,
            sizeof(foundation_path),
            root,
            HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET)
        && hala_test_join_path(
            task_sheet_path,
            sizeof(task_sheet_path),
            root,
            HALA_FEM_TASK_SHEET_FILE_ASSET)
        && hala_test_join_path(
            workspace_path,
            sizeof(workspace_path),
            root,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET)
        && hala_test_file_exists(foundation_path)
        && hala_test_file_exists(task_sheet_path)
        && hala_test_file_exists(workspace_path);
}

static bool hala_test_locate_repo_root(char* out_root, size_t out_root_size) {
    static const char* const relative_candidates[] = {
        ".",
        "..",
        "../..",
        "../../..",
        "../../../..",
        "../../../../..",
        "../../../../../..",
        "../../../../../../.."
    };
    char cwd[1024];
    char source_path[1024];
    size_t index;
    if (out_root == NULL || out_root_size == 0u) {
        return false;
    }
    if (hala_test_store_string(source_path, sizeof(source_path), __FILE__)) {
        hala_test_normalize_path_separators(source_path);
        if (hala_test_trim_to_parent_directory(source_path)) {
            do {
                if (hala_test_has_shipped_foundation_assets(source_path)) {
                    return hala_test_store_string(out_root, out_root_size, source_path);
                }
            } while (hala_test_trim_to_parent_directory(source_path));
        }
    }
    if (HALA_TEST_GETCWD(cwd, sizeof(cwd)) != NULL) {
        hala_test_normalize_path_separators(cwd);
        for (index = 0u; index < sizeof(relative_candidates) / sizeof(relative_candidates[0]); ++index) {
            char candidate[1024];
            if (!hala_test_join_path(
                    candidate,
                    sizeof(candidate),
                    cwd,
                    relative_candidates[index])) {
                continue;
            }
            if (hala_test_has_shipped_foundation_assets(candidate)) {
                return hala_test_store_string(out_root, out_root_size, candidate);
            }
        }
    }
    for (index = 0u; index < sizeof(relative_candidates) / sizeof(relative_candidates[0]); ++index) {
        if (hala_test_has_shipped_foundation_assets(relative_candidates[index])) {
            return hala_test_store_string(out_root, out_root_size, relative_candidates[index]);
        }
    }
    return false;
}

static bool hala_test_write_text_file(const char* path, const char* text) {
    FILE* file;
    const size_t length = (text != NULL) ? strlen(text) : 0u;
    if (path == NULL || text == NULL) {
        return false;
    }
    file = fopen(path, "wb");
    if (file == NULL) {
        return false;
    }
    if (length > 0u && fwrite(text, 1u, length, file) != length) {
        fclose(file);
        return false;
    }
    fclose(file);
    return true;
}

static bool hala_test_write_text_with_crlf(const char* path, const char* text) {
    FILE* file;
    const char* cursor;
    if (path == NULL || text == NULL) {
        return false;
    }
    file = fopen(path, "wb");
    if (file == NULL) {
        return false;
    }
    for (cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == '\n') {
            if (fwrite("\r\n", 1u, 2u, file) != 2u) {
                fclose(file);
                return false;
            }
        } else if (fwrite(cursor, 1u, 1u, file) != 1u) {
            fclose(file);
            return false;
        }
    }
    fclose(file);
    return true;
}

static void hala_test_remove_file_if_exists(const char* path) {
    if (path == NULL) {
        return;
    }
    (void)remove(path);
}

static void hala_test_remove_directory_if_exists(const char* path) {
    if (path == NULL) {
        return;
    }
#ifdef HALA_WINDOWS
    (void)_rmdir(path);
#endif
#ifndef HALA_WINDOWS
    (void)rmdir(path);
#endif
}

static void hala_test_cleanup_public_workflow_root(const char* root) {
    char path[512];
    if (root == NULL || root[0] == '\0') {
        return;
    }
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/workspace_entry/%s",
        root,
        HALA_FEM_WORKSPACE_ENTRY_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_FIRST_USABLE_READINESS_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_PERFORMANCE_BASELINE_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_TASK_SHEET_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(
        path,
        sizeof(path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_FOUNDATION_MANIFEST_ASSET
    );
    hala_test_remove_file_if_exists(path);
    (void)snprintf(path, sizeof(path), "%s/rsrc/hala-fem/workspace_entry", root);
    hala_test_remove_directory_if_exists(path);
    (void)snprintf(path, sizeof(path), "%s/rsrc/hala-fem/assets", root);
    hala_test_remove_directory_if_exists(path);
    (void)snprintf(path, sizeof(path), "%s/rsrc/hala-fem", root);
    hala_test_remove_directory_if_exists(path);
    (void)snprintf(path, sizeof(path), "%s/rsrc", root);
    hala_test_remove_directory_if_exists(path);
    hala_test_remove_directory_if_exists(root);
}

TEST(fem_foundation_packet_is_public_and_quantified) {
    const hala_fem_foundation_packet_t* packet = hala_fem_foundation_packet_get();
    const hala_fem_workspace_entry_t* workspace = hala_fem_workspace_entry_get();
    const hala_fem_acceptance_report_t* report = hala_fem_acceptance_report_get();

    ASSERT_NOT_NULL(packet);
    ASSERT_NOT_NULL(workspace);
    ASSERT_NOT_NULL(report);
    ASSERT_EQ(strcmp(packet->packet_id, HALA_FEM_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(packet->stage, HALA_FEM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(packet->schema_version, HALA_FEM_VARIATIONAL_SCHEMA_VERSION);
    ASSERT_EQ(strcmp(packet->version_semantics, HALA_FEM_FOUNDATION_VERSION_SEMANTICS), 0);
    ASSERT_TRUE(packet->formal_object_count >= 4u);
    ASSERT_TRUE(packet->workflow_count >= 3u);
    ASSERT_TRUE(packet->acceptance_gate_count >= 8u);
    ASSERT_TRUE(packet->regression_sample_count >= 2u);
    ASSERT_TRUE(hala_fem_foundation_freeze_ready());
    ASSERT_TRUE(report->accepted);
    ASSERT_EQ(strcmp(workspace->entry_id, "workspace_entry.weak_form_variational_framework"), 0);
    ASSERT_EQ(workspace->regression_sample_count, 2u);
    PASS();
}

TEST(fem_capability_contract_views_split_public_and_internal_boundaries) {
    size_t index;

    ASSERT_TRUE(hala_fem_public_capability_count() > 0u);
    ASSERT_TRUE(hala_fem_internal_validation_capability_count() > 0u);

    for (index = 0u; index < hala_fem_public_capability_count(); ++index) {
        const char* capability_id = hala_fem_public_capability_at(index);
        const hala_fem_capability_contract_t* contract =
            hala_fem_public_capability_contract_at(index);

        ASSERT_NOT_NULL(capability_id);
        ASSERT_NOT_NULL(contract);
        ASSERT_EQ(strcmp(contract->capability_id, capability_id), 0);
        ASSERT_EQ(contract->commitment, HALA_FEM_COMMITMENT_PUBLIC_MAINLINE);
    }

    for (index = 0u; index < hala_fem_internal_validation_capability_count(); ++index) {
        const char* capability_id = hala_fem_internal_validation_capability_at(index);
        const hala_fem_capability_contract_t* contract =
            hala_fem_internal_validation_capability_contract_at(index);

        ASSERT_NOT_NULL(capability_id);
        ASSERT_NOT_NULL(contract);
        ASSERT_EQ(strcmp(contract->capability_id, capability_id), 0);
        ASSERT_EQ(contract->commitment, HALA_FEM_COMMITMENT_INTERNAL_VALIDATION);
        ASSERT_NOT_NULL(contract->promotion_rule_ref);
        ASSERT_TRUE(contract->promotion_rule_ref[0] != '\0');
    }

    ASSERT_TRUE(
        hala_fem_public_capability_contract_at(hala_fem_public_capability_count()) == NULL);
    ASSERT_TRUE(
        hala_fem_internal_validation_capability_contract_at(
            hala_fem_internal_validation_capability_count()) == NULL);
    PASS();
}

TEST(fem_embedded_formal_asset_payloads_are_exposed) {
    const char* foundation = hala_fem_foundation_json();
    const char* task_sheet = hala_fem_task_sheet_jsonl();
    const char* workspace = hala_fem_workspace_entry_json();
    const char* diagnostic = hala_fem_diagnostic_contract_json();
    const char* performance = hala_fem_performance_baseline_json();
    const char* public_guide = hala_fem_public_workflow_guide_json();
    const char* reference_guide = hala_fem_reference_workflow_guide_json();
    const char* hardware = hala_fem_hardware_promotion_plan_json();
    const char* bridge = hala_fem_external_bridge_exit_plan_json();

    ASSERT_NOT_NULL(foundation);
    ASSERT_NOT_NULL(task_sheet);
    ASSERT_NOT_NULL(workspace);
    ASSERT_NOT_NULL(diagnostic);
    ASSERT_NOT_NULL(performance);
    ASSERT_NOT_NULL(public_guide);
    ASSERT_NOT_NULL(reference_guide);
    ASSERT_NOT_NULL(hardware);
    ASSERT_NOT_NULL(bridge);
    ASSERT_TRUE(strstr(foundation, "\"formal_asset_packs\"") != NULL);
    ASSERT_TRUE(strstr(foundation, "\"result_object_pack\"") != NULL);
    ASSERT_TRUE(strstr(foundation, "\"shared_foundation_reuse_points\"") != NULL);
    ASSERT_TRUE(strstr(task_sheet, "\"task_id\"") != NULL);
    ASSERT_TRUE(strstr(workspace, "\"entry_id\"") != NULL);
    ASSERT_TRUE(strstr(diagnostic, "\"category\": \"diagnostic_contract\"") != NULL);
    ASSERT_TRUE(strstr(performance, "\"category\": \"performance_baseline\"") != NULL);
    ASSERT_TRUE(strstr(public_guide, "\"public_commitments\"") != NULL);
    ASSERT_TRUE(strstr(reference_guide, "\"reference_boundaries\"") != NULL);
    ASSERT_TRUE(strstr(hardware, "\"candidate_lanes\"") != NULL);
    ASSERT_TRUE(strstr(bridge, "\"exit_checklist\"") != NULL);
    ASSERT_TRUE(
        strcmp(hala_fem_formal_file_asset_payload("foundation_manifest"), foundation) == 0);
    ASSERT_TRUE(
        strcmp(
            hala_fem_formal_file_asset_payload(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET),
            workspace) == 0);
    ASSERT_TRUE(hala_fem_formal_file_asset_payload("missing_formal_asset") == NULL);
    PASS();
}

TEST(fem_formal_asset_pack_members_are_stable_without_csv_parsing) {
    const hala_fem_formal_asset_pack_t* result_pack =
        hala_fem_formal_asset_pack_find("pde_fem_result_object_pack");
    const hala_fem_formal_asset_pack_t* cache_pack =
        hala_fem_formal_asset_pack_find("assembly_and_solver_cache_pack");
    const hala_fem_formal_asset_pack_t* regression_pack =
        hala_fem_formal_asset_pack_find("multiphysics_regression_sample_pack");

    ASSERT_NOT_NULL(result_pack);
    ASSERT_NOT_NULL(cache_pack);
    ASSERT_NOT_NULL(regression_pack);

    ASSERT_EQ(hala_fem_formal_asset_pack_member_count(result_pack->pack_id), 4u);
    ASSERT_EQ(
        strcmp(
            hala_fem_formal_asset_pack_member_at(result_pack->pack_id, 0u),
            "pde_fem_result_object_pack/weak_form_object"),
        0);
    ASSERT_EQ(
        strcmp(
            hala_fem_formal_asset_pack_member_at(result_pack->pack_id, 3u),
            "pde_fem_result_object_pack/result_object_pack"),
        0);
    ASSERT_TRUE(hala_fem_formal_asset_pack_member_at(result_pack->pack_id, 4u) == NULL);

    ASSERT_EQ(hala_fem_formal_asset_pack_member_count(cache_pack->pack_id), 2u);
    ASSERT_EQ(
        strcmp(
            hala_fem_formal_asset_pack_member_at(cache_pack->pack_id, 0u),
            "assembly_and_solver_cache_pack/variational_formulation_archive"),
        0);
    ASSERT_EQ(
        strcmp(
            hala_fem_formal_asset_pack_member_at(cache_pack->pack_id, 1u),
            "assembly_and_solver_cache_pack/assembly_solve_cache_pack"),
        0);

    ASSERT_EQ(hala_fem_formal_asset_pack_member_count(regression_pack->pack_id), 3u);
    ASSERT_EQ(
        strcmp(
            hala_fem_formal_asset_pack_member_at(regression_pack->pack_id, 0u),
            "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example"),
        0);
    ASSERT_EQ(
        strcmp(
            hala_fem_formal_asset_pack_member_at(regression_pack->pack_id, 2u),
            "multiphysics_regression_sample_pack/acceptance_report"),
        0);

    ASSERT_EQ(hala_fem_formal_asset_pack_member_count("missing_formal_pack"), 0u);
    ASSERT_TRUE(hala_fem_formal_asset_pack_member_at("missing_formal_pack", 0u) == NULL);
    PASS();
}

TEST(fem_formal_asset_catalog_exposes_relative_and_filename_aliases) {
    ASSERT_TRUE(hala_test_formal_asset_catalog_has(HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET));
    ASSERT_TRUE(hala_test_formal_asset_catalog_has(HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET));
    ASSERT_TRUE(hala_test_formal_asset_catalog_has(HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET));
    ASSERT_TRUE(hala_test_formal_asset_catalog_has("assets/" HALA_FEM_FOUNDATION_MANIFEST_ASSET));
    ASSERT_TRUE(hala_test_formal_asset_catalog_has("workspace_entry/" HALA_FEM_WORKSPACE_ENTRY_ASSET));
    ASSERT_TRUE(hala_test_formal_asset_catalog_has("assets/" HALA_FEM_FIRST_USABLE_READINESS_ASSET));
    ASSERT_TRUE(hala_test_formal_asset_catalog_has(HALA_FEM_FOUNDATION_MANIFEST_ASSET));
    ASSERT_TRUE(hala_test_formal_asset_catalog_has(HALA_FEM_WORKSPACE_ENTRY_ASSET));
    ASSERT_TRUE(hala_test_formal_asset_catalog_has(HALA_FEM_FIRST_USABLE_READINESS_ASSET));
    ASSERT_TRUE(hala_test_formal_asset_catalog_has(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET));
    ASSERT_TRUE(!hala_test_formal_asset_catalog_has("missing.catalog.asset"));
    PASS();
}

TEST(fem_first_usable_readiness_report_tracks_stage_promotion) {
    const hala_fem_first_usable_readiness_report_t* report =
        hala_fem_first_usable_readiness_report_get();
    const hala_fem_formal_asset_descriptor_t* descriptor =
        hala_fem_formal_file_asset_find(HALA_FEM_FIRST_USABLE_READINESS_ASSET);
    const char* payload = hala_fem_first_usable_readiness_json();

    ASSERT_NOT_NULL(report);
    ASSERT_NOT_NULL(descriptor);
    ASSERT_NOT_NULL(payload);
    ASSERT_EQ(strcmp(descriptor->asset_id, "first_usable_readiness_report"), 0);
    ASSERT_EQ(strcmp(descriptor->file_asset, HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET), 0);
    ASSERT_EQ(
        strcmp(hala_fem_formal_file_asset_payload(HALA_FEM_FIRST_USABLE_READINESS_ASSET), payload),
        0);
    ASSERT_TRUE(strstr(payload, "\"report_id\": \"fem_first_usable_readiness_report\"") != NULL);
    ASSERT_EQ(strcmp(report->report_id, "fem_first_usable_readiness_report"), 0);
    ASSERT_EQ(report->current_stage, HALA_FEM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(report->target_stage, HALA_FEM_STAGE_FIRST_USABLE);
    ASSERT_EQ(
        strcmp(
            report->target_stage_focus,
            "replace_with_self_developed_weak_form_entry_before_first_usable_stage"),
        0);
    ASSERT_EQ(strcmp(report->status, "ready"), 0);
    ASSERT_TRUE(report->foundation_ready);
    ASSERT_TRUE(report->acceptance_all_passed);
    ASSERT_TRUE(report->formal_object_coverage_ratio == 1.0);
    ASSERT_TRUE(report->workflow_coverage_ratio == 1.0);
    ASSERT_TRUE(report->public_acceptance_case_pass_ratio == 1.0);
    ASSERT_EQ(report->public_workflow_count, 2u);
    ASSERT_EQ(report->ready_public_workflow_count, 2u);
    ASSERT_EQ(report->bridge_free_public_workflow_count, 2u);
    ASSERT_EQ(report->public_capability_count, 15u);
    ASSERT_EQ(report->internal_validation_capability_count, 7u);
    ASSERT_EQ(report->deliverable_count, 10u);
    ASSERT_EQ(report->integration_target_count, 3u);
    ASSERT_EQ(report->reference_profile_count, 3u);
    ASSERT_EQ(report->hardware_lane_count, 4u);
    ASSERT_EQ(report->pending_promotion_capability_count, 0u);
    ASSERT_EQ(report->blocking_bridge_count, 0u);
    ASSERT_EQ(report->blocking_reason_count, 0u);
    ASSERT_EQ(strcmp(report->pending_promotion_capability_ids_csv, ""), 0);
    ASSERT_EQ(strcmp(report->blocking_bridge_ids_csv, ""), 0);
    ASSERT_EQ(strcmp(report->blocking_reasons_csv, ""), 0);
    PASS();
}

TEST(fem_first_usable_readiness_helpers_accept_stage_and_asset_aliases) {
    const char* root = "csrc/legacy/fem/.tmp_first_usable_readiness";
    const hala_fem_first_usable_readiness_report_t* direct =
        hala_fem_first_usable_readiness_report_get();
    const hala_fem_first_usable_readiness_report_t* stage_alias =
        hala_fem_first_usable_readiness_report_find("first_usable");
    const hala_fem_first_usable_readiness_report_t* asset_id_alias =
        hala_fem_first_usable_readiness_report_find("first_usable_readiness_report");
    const hala_fem_first_usable_readiness_report_t* asset_alias =
        hala_fem_first_usable_readiness_report_find(HALA_FEM_FIRST_USABLE_READINESS_ASSET);
    const hala_fem_first_usable_readiness_report_t* file_alias =
        hala_fem_first_usable_readiness_report_find(HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET);
    const hala_fem_first_usable_readiness_report_t* loaded = NULL;

    ASSERT_NOT_NULL(direct);
    ASSERT_TRUE(stage_alias == direct);
    ASSERT_TRUE(asset_id_alias == direct);
    ASSERT_TRUE(asset_alias == direct);
    ASSERT_TRUE(file_alias == direct);
    ASSERT_TRUE(hala_fem_first_usable_readiness_report_find(direct->report_id) == direct);
    ASSERT_TRUE(hala_fem_first_usable_readiness_report_find("missing.readiness.report") == NULL);

    hala_test_cleanup_public_workflow_root(root);
    ASSERT_EQ(hala_fem_write_foundation_assets(root, NULL), HALA_OK);
    ASSERT_EQ(
        hala_fem_load_first_usable_readiness_report(direct->report_id, root, &loaded),
        HALA_OK);
    ASSERT_NOT_NULL(loaded);
    ASSERT_TRUE(loaded == direct);
    loaded = NULL;
    ASSERT_EQ(
        hala_fem_load_first_usable_readiness_report("first_usable", root, &loaded),
        HALA_OK);
    ASSERT_NOT_NULL(loaded);
    ASSERT_TRUE(loaded == direct);
    loaded = NULL;
    ASSERT_EQ(
        hala_fem_load_first_usable_readiness_report(
            HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
            root,
            &loaded),
        HALA_OK);
    ASSERT_NOT_NULL(loaded);
    ASSERT_TRUE(loaded == direct);
    loaded = NULL;
    ASSERT_EQ(
        hala_fem_load_first_usable_readiness_report("missing.readiness.report", root, &loaded),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(loaded == NULL);
    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_capability_promotion_statuses_explain_ready_and_blocked_rules) {
    const hala_fem_capability_promotion_status_t* comsol =
        hala_fem_capability_promotion_status_find("comsol_workflow_migration_reference");
    const hala_fem_capability_promotion_status_t* bridge_exit =
        hala_fem_capability_promotion_status_find("external_bridge_exit_plan");
    const hala_fem_capability_promotion_status_t* avx2 =
        hala_fem_capability_promotion_status_find("avx2_element_integration_batch_evaluation");

    ASSERT_EQ(
        hala_fem_capability_promotion_status_count(),
        hala_fem_capability_promotion_rule_count());
    ASSERT_NOT_NULL(hala_fem_capability_promotion_status_at(0u));
    ASSERT_TRUE(
        hala_fem_capability_promotion_status_at(
            hala_fem_capability_promotion_status_count()) == NULL);
    ASSERT_TRUE(hala_fem_capability_promotion_status_find("missing_capability") == NULL);

    ASSERT_NOT_NULL(comsol);
    ASSERT_NOT_NULL(comsol->capability_contract);
    ASSERT_NOT_NULL(comsol->promotion_rule);
    ASSERT_EQ(strcmp(comsol->status, "ready"), 0);
    ASSERT_TRUE(comsol->ready_for_promotion);
    ASSERT_EQ(comsol->missing_evidence_asset_count, 0u);
    ASSERT_EQ(comsol->blocking_reason_count, 0u);

    ASSERT_NOT_NULL(bridge_exit);
    ASSERT_NOT_NULL(bridge_exit->capability_contract);
    ASSERT_NOT_NULL(bridge_exit->promotion_rule);
    ASSERT_EQ(strcmp(bridge_exit->status, "ready"), 0);
    ASSERT_TRUE(bridge_exit->ready_for_promotion);
    ASSERT_EQ(bridge_exit->promotion_rule->target_stage, HALA_FEM_STAGE_FIRST_USABLE);
    ASSERT_EQ(
        bridge_exit->promotion_rule->target_outcome,
        HALA_FEM_PROMOTION_RETIRE_AND_REPLACE);
    ASSERT_TRUE(bridge_exit->evidence_asset_count >= 3u);
    ASSERT_EQ(bridge_exit->missing_evidence_asset_count, 0u);
    ASSERT_EQ(strcmp(bridge_exit->missing_evidence_assets_csv, ""), 0);
    ASSERT_EQ(bridge_exit->blocking_bridge_count, 0u);
    ASSERT_EQ(strcmp(bridge_exit->blocking_bridge_ids_csv, ""), 0);
    ASSERT_EQ(bridge_exit->blocking_reason_count, 0u);
    ASSERT_EQ(strcmp(bridge_exit->blocking_reasons_csv, ""), 0);

    ASSERT_NOT_NULL(avx2);
    ASSERT_NOT_NULL(avx2->capability_contract);
    ASSERT_NOT_NULL(avx2->promotion_rule);
    ASSERT_EQ(strcmp(avx2->status, "blocked"), 0);
    ASSERT_TRUE(!avx2->ready_for_promotion);
    ASSERT_TRUE(avx2->evidence_asset_count >= 2u);
    ASSERT_EQ(avx2->missing_evidence_asset_count, 0u);
    ASSERT_EQ(avx2->blocking_bridge_count, 0u);
    ASSERT_EQ(strcmp(avx2->blocking_bridge_ids_csv, ""), 0);
    ASSERT_TRUE(avx2->blocking_reason_count >= 1u);
    ASSERT_TRUE(hala_test_csv_has_token(avx2->blocking_reasons_csv, "hardware_lane_adoption"));
    PASS();
}

TEST(fem_stage_deliverables_resolve_back_to_formal_assets) {
    const hala_fem_formal_asset_descriptor_t* function_contracts =
        hala_fem_stage_deliverable_asset_descriptor_find("foundation_function_contracts");
    const hala_fem_formal_asset_descriptor_t* diagnostics =
        hala_fem_stage_deliverable_asset_descriptor_find("foundation_diagnostic_contracts");
    const hala_fem_formal_asset_descriptor_t* documentation =
        hala_fem_stage_deliverable_asset_descriptor_find("foundation_reference_documentation");
    const hala_fem_formal_asset_descriptor_t* samples =
        hala_fem_stage_deliverable_asset_descriptor_find("foundation_public_samples");
    const hala_fem_formal_asset_descriptor_t* bridge_exit =
        hala_fem_stage_deliverable_asset_descriptor_find("foundation_bridge_exit_checklist");
    const hala_fem_formal_asset_descriptor_t* workspace =
        hala_fem_stage_deliverable_asset_descriptor_find("foundation_workspace_entry");

    ASSERT_NOT_NULL(function_contracts);
    ASSERT_NOT_NULL(diagnostics);
    ASSERT_NOT_NULL(documentation);
    ASSERT_NOT_NULL(samples);
    ASSERT_NOT_NULL(bridge_exit);
    ASSERT_NOT_NULL(workspace);

    ASSERT_EQ(strcmp(function_contracts->asset_id, "pde_fem_result_object_pack"), 0);
    ASSERT_EQ(function_contracts->commitment, HALA_FEM_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(strcmp(diagnostics->asset_id, "diagnostic_contract"), 0);
    ASSERT_EQ(diagnostics->commitment, HALA_FEM_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(strcmp(documentation->asset_id, "public_workflow_guide"), 0);
    ASSERT_EQ(documentation->commitment, HALA_FEM_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(
        strcmp(
            samples->asset_id,
            "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction"),
        0);
    ASSERT_TRUE(samples->public_asset);
    ASSERT_TRUE(samples->has_public_flag);
    ASSERT_EQ(strcmp(bridge_exit->asset_id, "external_bridge_exit_plan"), 0);
    ASSERT_EQ(bridge_exit->commitment, HALA_FEM_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_EQ(strcmp(workspace->asset_id, "workspace_entry"), 0);
    ASSERT_EQ(strcmp(workspace->logical_asset, HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET), 0);
    ASSERT_EQ(strcmp(workspace->entry_id, "workspace_entry.weak_form_variational_framework"), 0);

    ASSERT_TRUE(
        hala_fem_stage_deliverable_asset_descriptor_find("missing_stage_deliverable") == NULL);
    PASS();
}

TEST(fem_foundation_stage_bundle_freezes_formal_entrypoints) {
    const hala_fem_foundation_stage_bundle_t* bundle = hala_fem_foundation_stage_bundle_at(0u);

    ASSERT_EQ(hala_fem_foundation_stage_bundle_count(), 1u);
    ASSERT_NOT_NULL(bundle);
    ASSERT_EQ(strcmp(bundle->bundle_id, HALA_FEM_FOUNDATION_STAGE_BUNDLE_ID), 0);
    ASSERT_EQ(bundle->stage, HALA_FEM_STAGE_FOUNDATION_FREEZE);
    ASSERT_NOT_NULL(bundle->foundation_packet);
    ASSERT_EQ(strcmp(bundle->foundation_packet->packet_id, HALA_FEM_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(bundle->stage_deliverable_count, hala_fem_stage_deliverable_count());
    ASSERT_EQ(bundle->task_sheet_count, hala_fem_task_sheet_count());
    ASSERT_EQ(bundle->regression_sample_count, hala_fem_regression_sample_count());
    ASSERT_EQ(bundle->result_object_pack_count, hala_fem_result_object_pack_count());
    ASSERT_EQ(bundle->assembly_solve_cache_pack_count, hala_fem_assembly_solve_cache_pack_count());
    ASSERT_NOT_NULL(bundle->acceptance_report);
    ASSERT_TRUE(bundle->acceptance_report->accepted);
    ASSERT_NOT_NULL(bundle->workspace_entry);
    ASSERT_EQ(strcmp(bundle->workspace_entry->entry_id, "workspace_entry.weak_form_variational_framework"), 0);
    ASSERT_NOT_NULL(bundle->first_usable_readiness_report);
    ASSERT_EQ(strcmp(bundle->first_usable_readiness_report->status, "ready"), 0);
    ASSERT_NOT_NULL(bundle->formal_file_assets);
    ASSERT_EQ(bundle->formal_file_asset_count, hala_fem_formal_file_asset_count());
    ASSERT_NOT_NULL(bundle->formal_file_assets[bundle->formal_file_asset_count - 1u]);
    ASSERT_EQ(
        strcmp(bundle->formal_file_assets[bundle->formal_file_asset_count - 1u]->asset_id,
               "first_usable_readiness_report"),
        0);
    PASS();
}

TEST(fem_foundation_stage_bundle_aliases_and_loader_validate_materialized_assets) {
    const char* root = "csrc/legacy/fem/.tmp_foundation_stage_bundle";
    const hala_fem_foundation_stage_bundle_t* direct =
        hala_fem_foundation_stage_bundle_find(HALA_FEM_FOUNDATION_STAGE_BUNDLE_ID);
    const hala_fem_foundation_stage_bundle_t* stage_alias =
        hala_fem_foundation_stage_bundle_find("foundation_freeze");
    const hala_fem_foundation_stage_bundle_t* workspace_alias =
        hala_fem_foundation_stage_bundle_find(HALA_FEM_WORKSPACE_ENTRY_ASSET);
    const hala_fem_foundation_stage_bundle_t* readiness_alias =
        hala_fem_foundation_stage_bundle_find(HALA_FEM_FIRST_USABLE_READINESS_ASSET);
    const hala_fem_foundation_stage_bundle_t* readiness_report_alias =
        hala_fem_foundation_stage_bundle_find("fem_first_usable_readiness_report");
    const hala_fem_foundation_stage_bundle_t* loaded = NULL;

    ASSERT_NOT_NULL(direct);
    ASSERT_TRUE(stage_alias == direct);
    ASSERT_TRUE(workspace_alias == direct);
    ASSERT_TRUE(readiness_alias == direct);
    ASSERT_TRUE(readiness_report_alias == direct);
    ASSERT_TRUE(hala_fem_foundation_stage_bundle_find("missing.foundation.bundle") == NULL);

    hala_test_cleanup_public_workflow_root(root);
    ASSERT_EQ(hala_fem_write_foundation_assets(root, NULL), HALA_OK);
    ASSERT_EQ(
        hala_fem_load_foundation_stage_bundle(HALA_FEM_WORKSPACE_ENTRY_ASSET, root, &loaded),
        HALA_OK);
    ASSERT_NOT_NULL(loaded);
    ASSERT_EQ(strcmp(loaded->bundle_id, direct->bundle_id), 0);
    ASSERT_EQ(strcmp(loaded->workspace_entry->entry_id, direct->workspace_entry->entry_id), 0);
    ASSERT_EQ(
        strcmp(
            loaded->first_usable_readiness_report->report_id,
            direct->first_usable_readiness_report->report_id),
        0);
    ASSERT_EQ(loaded->formal_file_asset_count, direct->formal_file_asset_count);
    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_workspace_entry_helpers_accept_entry_and_asset_aliases) {
    const hala_fem_workspace_entry_t* entry = hala_fem_workspace_entry_get();

    ASSERT_NOT_NULL(entry);
    ASSERT_TRUE(hala_fem_workspace_entry_find("workspace_entry") == entry);
    ASSERT_TRUE(hala_fem_workspace_entry_find(entry->entry_id) == entry);
    ASSERT_TRUE(hala_fem_workspace_entry_find(entry->asset_path) == entry);
    ASSERT_TRUE(hala_fem_workspace_entry_find(HALA_FEM_WORKSPACE_ENTRY_ASSET) == entry);
    ASSERT_TRUE(hala_fem_workspace_entry_find(HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET) == entry);
    ASSERT_TRUE(hala_fem_workspace_entry_find(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET) == entry);
    ASSERT_TRUE(hala_fem_workspace_entry_find("missing.workspace.entry") == NULL);
    PASS();
}

TEST(fem_regression_sample_aliases_resolve_public_workflows) {
    const hala_fem_regression_sample_t* teaching =
        hala_fem_regression_sample_find("variational_sample_pack.teaching_example");
    const hala_fem_regression_sample_t* research =
        hala_fem_regression_sample_find(
            "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction");
    const hala_fem_public_workflow_entry_t* teaching_entry =
        hala_fem_public_workflow_entry_find("variational_sample_pack.teaching_example");
    const hala_fem_public_workflow_entry_t* research_entry =
        hala_fem_public_workflow_entry_find(
            "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction");
    hala_fem_public_workflow_run_t* run = NULL;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(research);
    ASSERT_EQ(strcmp(teaching->sample_id, "fem_variational_teaching_example"), 0);
    ASSERT_EQ(strcmp(teaching->pack_id, "variational_sample_pack.teaching_example"), 0);
    ASSERT_EQ(
        strcmp(
            teaching->asset_path,
            "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example"),
        0);
    ASSERT_EQ(strcmp(research->sample_id, "fem_variational_research_patch_test"), 0);
    ASSERT_EQ(strcmp(research->pack_id, "variational_sample_pack.research_reproduction"), 0);
    ASSERT_EQ(
        strcmp(
            research->asset_path,
            "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction"),
        0);

    ASSERT_NOT_NULL(teaching_entry);
    ASSERT_NOT_NULL(research_entry);
    ASSERT_EQ(strcmp(teaching_entry->task_sheet_entry->task_id, "task.fem.weak_form.teaching.001"), 0);
    ASSERT_EQ(strcmp(research_entry->task_sheet_entry->task_id, "task.fem.mesh_research.001"), 0);

    ASSERT_EQ(
        hala_fem_execute_public_workflow(
            "variational_sample_pack.teaching_example",
            NULL,
            false,
            &run),
        HALA_OK);
    ASSERT_NOT_NULL(run);
    ASSERT_EQ(strcmp(run->workflow_entry->entry_id, teaching_entry->entry_id), 0);
    hala_fem_public_workflow_run_free(run);
    PASS();
}

TEST(fem_public_workflow_ready_for_first_usable_accepts_existing_aliases) {
    const hala_fem_public_workflow_entry_t* entry =
        hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001");

    ASSERT_NOT_NULL(entry);
    ASSERT_TRUE(
        hala_fem_public_workflow_ready_for_first_usable(entry->task_sheet_entry->task_id)
        == entry->ready_for_first_usable);
    ASSERT_TRUE(
        hala_fem_public_workflow_ready_for_first_usable(entry->result_object_pack->sample_id)
        == entry->ready_for_first_usable);
    ASSERT_TRUE(
        hala_fem_public_workflow_ready_for_first_usable(entry->cache_pack->sample_id)
        == entry->ready_for_first_usable);
    ASSERT_TRUE(!hala_fem_public_workflow_ready_for_first_usable("missing.public.workflow"));
    PASS();
}

TEST(fem_public_workflow_loader_reopens_from_sample_and_packet_aliases) {
    const char* root = "csrc/legacy/fem/.tmp_public_workflow_loader";
    const hala_fem_public_workflow_entry_t* direct =
        hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001");
    const hala_fem_public_workflow_entry_t* loaded = NULL;
    char workspace_path[512];

    ASSERT_NOT_NULL(direct);
    hala_test_cleanup_public_workflow_root(root);
    ASSERT_EQ(hala_fem_write_foundation_assets(root, NULL), HALA_OK);

    ASSERT_EQ(
        hala_fem_load_public_workflow_entry(direct->entry_id, root, &loaded),
        HALA_OK);
    ASSERT_TRUE(loaded == direct);
    ASSERT_EQ(
        hala_fem_load_public_workflow_entry(direct->regression_sample->pack_id, root, &loaded),
        HALA_OK);
    ASSERT_TRUE(loaded == direct);
    ASSERT_EQ(
        hala_fem_load_public_workflow_entry(direct->result_object_pack->pack_id, root, &loaded),
        HALA_OK);
    ASSERT_TRUE(loaded == direct);
    ASSERT_EQ(
        hala_fem_load_public_workflow_entry(direct->cache_pack->pack_id, root, &loaded),
        HALA_OK);
    ASSERT_TRUE(loaded == direct);
    ASSERT_EQ(
        hala_fem_load_public_workflow_entry(
            direct->regression_sample->asset_path,
            root,
            &loaded),
        HALA_OK);
    ASSERT_TRUE(loaded == direct);

    loaded = NULL;
    ASSERT_EQ(
        hala_fem_load_public_workflow_entry("missing.public.workflow", root, &loaded),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(loaded == NULL);

    ASSERT_TRUE(hala_test_join_path(
        workspace_path,
        sizeof(workspace_path),
        root,
        HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
    ));
    ASSERT_TRUE(hala_test_write_text_file(workspace_path, "{\"entry_id\":\"workspace_entry.invalid\"}\n"));
    ASSERT_EQ(
        hala_fem_load_public_workflow_entry(direct->entry_id, root, &loaded),
        (hala_status_t)HALA_ERR_FORMAT);
    ASSERT_TRUE(loaded == NULL);

    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_formal_object_loaders_reopen_from_sample_and_workflow_aliases) {
    const char* root = "csrc/legacy/fem/.tmp_formal_object_loaders";
    const hala_fem_regression_sample_t* sample = NULL;
    const hala_fem_result_object_pack_t* result_pack = NULL;
    const hala_fem_assembly_solve_cache_pack_t* cache_pack = NULL;
    const hala_fem_weak_form_object_t* weak_form = NULL;
    const hala_fem_variational_formulation_archive_t* archive = NULL;
    const hala_fem_constraint_record_t* records = NULL;
    const hala_fem_constraint_record_t* record = NULL;
    const hala_fem_interpretation_report_t* report = NULL;
    size_t record_count = 0u;

    hala_test_cleanup_public_workflow_root(root);
    ASSERT_EQ(hala_fem_write_foundation_assets(root, NULL), HALA_OK);

    ASSERT_EQ(
        hala_fem_load_regression_sample_pack("task.fem.weak_form.teaching.001", root, &sample),
        HALA_OK);
    ASSERT_NOT_NULL(sample);
    ASSERT_EQ(strcmp(sample->sample_id, "fem_variational_teaching_example"), 0);

    ASSERT_EQ(hala_fem_load_result_object_pack(sample->asset_path, root, &result_pack), HALA_OK);
    ASSERT_NOT_NULL(result_pack);
    ASSERT_EQ(strcmp(result_pack->sample_id, sample->sample_id), 0);
    ASSERT_TRUE(hala_fem_result_object_pack_find(result_pack->asset_path) == result_pack);

    ASSERT_EQ(
        hala_fem_load_assembly_solve_cache_pack(
            "task.fem.weak_form.teaching.001",
            root,
            &cache_pack),
        HALA_OK);
    ASSERT_NOT_NULL(cache_pack);
    ASSERT_EQ(strcmp(cache_pack->sample_id, sample->sample_id), 0);
    ASSERT_TRUE(hala_fem_assembly_solve_cache_pack_find(cache_pack->asset_path) == cache_pack);

    ASSERT_EQ(hala_fem_load_weak_form_object(sample->asset_path, root, &weak_form), HALA_OK);
    ASSERT_NOT_NULL(weak_form);
    ASSERT_TRUE(weak_form == result_pack->weak_form_object);
    ASSERT_TRUE(hala_fem_weak_form_object_find(sample->pack_id) == weak_form);

    ASSERT_EQ(
        hala_fem_load_variational_formulation_archive(cache_pack->pack_id, root, &archive),
        HALA_OK);
    ASSERT_NOT_NULL(archive);
    ASSERT_TRUE(archive == result_pack->formulation_archive);
    ASSERT_TRUE(hala_fem_variational_formulation_archive_find(sample->asset_path) == archive);

    ASSERT_EQ(
        hala_fem_load_constraint_records_for_sample(sample->pack_id, root, &records, &record_count),
        HALA_OK);
    ASSERT_NOT_NULL(records);
    ASSERT_TRUE(records == result_pack->constraint_records);
    ASSERT_EQ(record_count, result_pack->constraint_record_count);
    ASSERT_TRUE(record_count > 0u);

    ASSERT_EQ(
        hala_fem_load_constraint_record(records[0].record_id, root, &record),
        HALA_OK);
    ASSERT_NOT_NULL(record);
    ASSERT_TRUE(record == &records[0]);

    ASSERT_EQ(
        hala_fem_load_interpretation_report("task.fem.weak_form.teaching.001", root, &report),
        HALA_OK);
    ASSERT_NOT_NULL(report);
    ASSERT_TRUE(report == result_pack->interpretation_report);
    ASSERT_TRUE(hala_fem_interpretation_report_find(cache_pack->pack_id) == report);

    sample = NULL;
    result_pack = NULL;
    cache_pack = NULL;
    weak_form = NULL;
    archive = NULL;
    record = NULL;
    report = NULL;
    records = NULL;
    ASSERT_EQ(
        hala_fem_load_result_object_pack("missing.result.pack", root, &result_pack),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(result_pack == NULL);
    ASSERT_EQ(
        hala_fem_load_weak_form_object("missing.weak.form.object", root, &weak_form),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(weak_form == NULL);
    ASSERT_EQ(
        hala_fem_load_constraint_records_for_sample(
            "missing.sample.pack",
            root,
            &records,
            &record_count),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(records == NULL);

    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_public_workflow_entrypoints_materialize_promoted_packets) {
    const hala_fem_task_sheet_entry_t* task =
        hala_fem_task_sheet_find("task.fem.weak_form.teaching.001");
    const hala_fem_public_workflow_entry_t* entry =
        hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001");
    const hala_fem_result_object_pack_t* result_pack =
        hala_fem_result_object_pack_find("fem_variational_teaching_example");
    hala_fem_public_workflow_run_t* run = NULL;

    ASSERT_NOT_NULL(task);
    ASSERT_NOT_NULL(entry);
    ASSERT_NOT_NULL(result_pack);
    ASSERT_EQ(
        hala_fem_execute_public_workflow(
            "task.fem.weak_form.teaching.001",
            NULL,
            false,
            &run),
        HALA_OK);
    ASSERT_NOT_NULL(run);
    ASSERT_TRUE(entry->bridge_free);
    ASSERT_TRUE(entry->ready_for_first_usable);
    ASSERT_NOT_NULL(entry->workspace_entry);
    ASSERT_EQ(strcmp(entry->workspace_entry->entry_id, "workspace_entry.weak_form_variational_framework"), 0);
    ASSERT_EQ(strcmp(result_pack->sample_id, "fem_variational_teaching_example"), 0);
    ASSERT_TRUE(run->bridge_free);
    ASSERT_TRUE(run->ready_for_first_usable);
    ASSERT_NOT_NULL(run->workflow_entry);
    ASSERT_NOT_NULL(run->request_id);
    ASSERT_NOT_NULL(strstr(run->request_id, "task.fem.weak_form.teaching.001"));
    ASSERT_TRUE(run->written_assets == NULL);
    ASSERT_TRUE(run->written_asset_count == 0u);
    ASSERT_TRUE(run->materialized_root == NULL);
    ASSERT_NOT_NULL(run->diagnostic_tags_csv);
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "diagnostic_tag_reuse"));
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "boundary_confirmation"));
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "weak_boundary_confirmation"));
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "teaching_example"));
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "public_sample"));
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "acceptance_passed"));
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "bridge_free_route"));
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "first_usable_ready"));
    ASSERT_TRUE(!hala_test_csv_has_token(run->diagnostic_tags_csv, "foundation_assets_materialized"));
    hala_fem_public_workflow_run_free(run);
    run = NULL;

    ASSERT_EQ(
        hala_fem_execute_public_workflow("missing_public_workflow", NULL, false, &run),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(run == NULL);
    PASS();
}

TEST(fem_weak_boundary_confirmation_reuses_frozen_constraint_semantics) {
    const hala_fem_public_workflow_entry_t* entry =
        hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001");
    hala_fem_weak_boundary_confirmation_t confirmation;

    ASSERT_NOT_NULL(entry);
    memset(&confirmation, 0, sizeof(confirmation));
    ASSERT_EQ(
        hala_fem_confirm_weak_boundaries(entry->result_object_pack->pack_id, &confirmation),
        HALA_OK);
    ASSERT_TRUE(confirmation.result_object_pack == entry->result_object_pack);
    ASSERT_TRUE(confirmation.weak_form_object == entry->result_object_pack->weak_form_object);
    ASSERT_TRUE(confirmation.constraint_records == entry->result_object_pack->constraint_records);
    ASSERT_EQ(confirmation.constraint_record_count, entry->result_object_pack->constraint_record_count);
    ASSERT_TRUE(confirmation.constraint_channels_declared);
    ASSERT_TRUE(confirmation.constraint_fields_resolve);
    ASSERT_TRUE(confirmation.constraint_workflows_resolve);
    ASSERT_TRUE(confirmation.constraint_weak_form_ids_match);
    ASSERT_TRUE(confirmation.runtime_diagnostic_reuse);
    ASSERT_TRUE(confirmation.weak_boundary_diagnostic_reuse);
    ASSERT_TRUE(confirmation.passed);
    ASSERT_NOT_NULL(confirmation.diagnostic_tags_csv);
    ASSERT_TRUE(hala_test_csv_has_token(confirmation.diagnostic_tags_csv, "shared_runtime_error_model"));
    ASSERT_TRUE(hala_fem_weak_boundaries_confirmed(entry->task_sheet_entry->task_id));
    ASSERT_TRUE(!hala_fem_weak_boundaries_confirmed("missing_weak_boundary_confirmation"));
    ASSERT_EQ(
        hala_fem_confirm_weak_boundaries("missing_weak_boundary_confirmation", &confirmation),
        HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(fem_formal_file_assets_roundtrip_from_embedded_payloads) {
    const char* root = "csrc/legacy/fem/.tmp_formal_file_asset_roundtrip";
    const char* workspace_payload = hala_fem_workspace_entry_json();
    char workspace_path[512];
    char* workspace_data = NULL;
    char* reread = NULL;
    size_t workspace_len = 0u;
    size_t reread_len = 0u;

    hala_test_cleanup_public_workflow_root(root);
    ASSERT_NOT_NULL(workspace_payload);
    ASSERT_EQ(
        hala_fem_formal_file_asset_read(HALA_FEM_WORKSPACE_ENTRY_ASSET, NULL, &workspace_data, &workspace_len),
        HALA_OK);
    ASSERT_NOT_NULL(workspace_data);
    ASSERT_EQ(strcmp(workspace_data, workspace_payload), 0);
    ASSERT_EQ(workspace_len, strlen(workspace_payload));

    ASSERT_EQ(
        hala_fem_formal_file_asset_write(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET, root),
        HALA_OK);
    (void)snprintf(
        workspace_path,
        sizeof(workspace_path),
        "%s/rsrc/hala-fem/workspace_entry/%s",
        root,
        HALA_FEM_WORKSPACE_ENTRY_ASSET
    );
    ASSERT_TRUE(hala_test_file_exists(workspace_path));
    ASSERT_EQ(
        hala_fem_formal_file_asset_read(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET, root, &reread, &reread_len),
        HALA_OK);
    ASSERT_NOT_NULL(reread);
    ASSERT_EQ(strcmp(reread, workspace_payload), 0);
    ASSERT_EQ(reread_len, strlen(workspace_payload));

    hala_fem_formal_file_asset_free(workspace_data);
    hala_fem_formal_file_asset_free(reread);
    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_checked_in_formal_assets_stay_semantically_aligned_with_embedded_materialization) {
    const char* materialized_root = "csrc/legacy/fem/.tmp_checked_in_formal_asset_drift";
    char repo_root[1024];
    size_t written_count = 0u;
    size_t index;

    hala_test_cleanup_public_workflow_root(materialized_root);
    ASSERT_TRUE(hala_test_locate_repo_root(repo_root, sizeof(repo_root)));
    ASSERT_EQ(hala_fem_write_foundation_assets(materialized_root, &written_count), HALA_OK);
    ASSERT_EQ(written_count, hala_fem_formal_file_asset_count());

    for (index = 0u; index < hala_fem_formal_file_asset_count(); ++index) {
        const hala_fem_formal_asset_descriptor_t* descriptor = hala_fem_formal_file_asset_at(index);
        char shipped_path[1024];
        char materialized_path[1024];

        ASSERT_NOT_NULL(descriptor);
        ASSERT_NOT_NULL(descriptor->asset_id);
        ASSERT_NOT_NULL(descriptor->file_asset);
        ASSERT_TRUE(hala_test_join_path(
            shipped_path,
            sizeof(shipped_path),
            repo_root,
            descriptor->file_asset));
        ASSERT_TRUE(hala_test_join_path(
            materialized_path,
            sizeof(materialized_path),
            materialized_root,
            descriptor->file_asset));
        ASSERT_TRUE(hala_test_file_exists(shipped_path));
        ASSERT_TRUE(hala_test_file_exists(materialized_path));
        ASSERT_EQ(hala_fem_formal_file_asset_validate(descriptor->asset_id, repo_root), HALA_OK);
        ASSERT_EQ(hala_fem_formal_file_asset_validate(descriptor->asset_id, materialized_root), HALA_OK);
    }

    hala_test_cleanup_public_workflow_root(materialized_root);
    PASS();
}

TEST(fem_foundation_asset_status_reports_missing_synced_and_drifted_assets) {
    const char* root = "csrc/legacy/fem/.tmp_foundation_asset_status";
    hala_fem_foundation_asset_status_t status = {0};
    char expected_path[512];

    hala_test_cleanup_public_workflow_root(root);
    (void)snprintf(
        expected_path,
        sizeof(expected_path),
        "%s/%s",
        root,
        HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
    );

    ASSERT_EQ_I64(
        hala_fem_foundation_asset_status("missing_asset", root, &status),
        HALA_ERR_INVALID_ARG
    );

    ASSERT_EQ(hala_fem_foundation_asset_status("workspace_entry", root, &status), HALA_OK);
    ASSERT_NOT_NULL(status.asset_path);
    ASSERT_NOT_NULL(status.resolved_path);
    ASSERT_EQ(strcmp(status.asset_path, HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET), 0);
    ASSERT_EQ(strcmp(status.resolved_path, expected_path), 0);
    ASSERT_TRUE(!status.exists);
    ASSERT_TRUE(!status.in_sync);
    hala_fem_foundation_asset_status_dispose(&status);

    ASSERT_EQ(
        hala_fem_formal_file_asset_write(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET, root),
        HALA_OK
    );
    ASSERT_EQ(
        hala_fem_foundation_asset_status(HALA_FEM_WORKSPACE_ENTRY_ASSET, root, &status),
        HALA_OK
    );
    ASSERT_NOT_NULL(status.resolved_path);
    ASSERT_TRUE(status.exists);
    ASSERT_TRUE(status.in_sync);
    ASSERT_TRUE(hala_test_file_exists(status.resolved_path));
    hala_fem_foundation_asset_status_dispose(&status);

    ASSERT_TRUE(hala_test_write_text_file(expected_path, "{\"entry_id\":\"workspace_entry.invalid\"}\n"));
    ASSERT_EQ(
        hala_fem_foundation_asset_status(HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET, root, &status),
        HALA_OK
    );
    ASSERT_NOT_NULL(status.resolved_path);
    ASSERT_TRUE(status.exists);
    ASSERT_TRUE(!status.in_sync);
    ASSERT_TRUE(hala_test_file_exists(status.resolved_path));

    hala_fem_foundation_asset_status_dispose(&status);
    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_foundation_asset_status_batch_tracks_materialized_and_drifted_sets) {
    const char* root = "csrc/legacy/fem/.tmp_foundation_asset_status_batch";
    bool in_sync = true;
    bool saw_workspace_drift = false;
    char workspace_path[512];
    size_t index;

    hala_test_cleanup_public_workflow_root(root);
    ASSERT_EQ(hala_fem_foundation_asset_status_count(), hala_fem_formal_file_asset_count());
    ASSERT_EQ_I64(
        hala_fem_foundation_asset_status_at(
            hala_fem_foundation_asset_status_count(),
            root,
            NULL
        ),
        HALA_ERR_INVALID_ARG
    );
    ASSERT_EQ_I64(hala_fem_foundation_assets_in_sync(root, NULL), HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_fem_foundation_assets_in_sync(root, &in_sync), HALA_OK);
    ASSERT_TRUE(!in_sync);
    for (index = 0u; index < hala_fem_foundation_asset_status_count(); ++index) {
        const hala_fem_formal_asset_descriptor_t* descriptor = hala_fem_formal_file_asset_at(index);
        hala_fem_foundation_asset_status_t status = {0};
        ASSERT_NOT_NULL(descriptor);
        ASSERT_EQ(hala_fem_foundation_asset_status_at(index, root, &status), HALA_OK);
        ASSERT_NOT_NULL(status.asset_path);
        ASSERT_NOT_NULL(status.resolved_path);
        ASSERT_EQ(strcmp(status.asset_path, descriptor->file_asset), 0);
        ASSERT_TRUE(!status.exists);
        ASSERT_TRUE(!status.in_sync);
        hala_fem_foundation_asset_status_dispose(&status);
    }

    ASSERT_EQ(hala_fem_write_foundation_assets(root, NULL), HALA_OK);
    ASSERT_EQ(hala_fem_foundation_assets_in_sync(root, &in_sync), HALA_OK);
    ASSERT_TRUE(in_sync);
    for (index = 0u; index < hala_fem_foundation_asset_status_count(); ++index) {
        hala_fem_foundation_asset_status_t status = {0};
        ASSERT_EQ(hala_fem_foundation_asset_status_at(index, root, &status), HALA_OK);
        ASSERT_TRUE(status.exists);
        ASSERT_TRUE(status.in_sync);
        hala_fem_foundation_asset_status_dispose(&status);
    }

    (void)snprintf(
        workspace_path,
        sizeof(workspace_path),
        "%s/%s",
        root,
        HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
    );
    ASSERT_TRUE(hala_test_write_text_file(workspace_path, "{\"entry_id\":\"workspace_entry.invalid\"}\n"));
    ASSERT_EQ(hala_fem_foundation_assets_in_sync(root, &in_sync), HALA_OK);
    ASSERT_TRUE(!in_sync);
    for (index = 0u; index < hala_fem_foundation_asset_status_count(); ++index) {
        hala_fem_foundation_asset_status_t status = {0};
        ASSERT_EQ(hala_fem_foundation_asset_status_at(index, root, &status), HALA_OK);
        if (strcmp(status.asset_path, HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET) == 0) {
            saw_workspace_drift = status.exists && !status.in_sync;
        }
        hala_fem_foundation_asset_status_dispose(&status);
    }
    ASSERT_TRUE(saw_workspace_drift);

    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_validated_loaders_reopen_frozen_assets_from_disk) {
    const char* root = "csrc/legacy/fem/.tmp_validated_foundation_load";
    const char* foundation_payload = hala_fem_foundation_json();
    const char* workspace_payload = hala_fem_workspace_entry_json();
    const hala_fem_foundation_packet_t* packet = NULL;
    const hala_fem_foundation_freeze_snapshot_t* snapshot = NULL;
    const hala_fem_task_sheet_entry_t* task_sheet = NULL;
    const hala_fem_workspace_entry_t* workspace = NULL;
    const hala_fem_workspace_entry_t* deliverable_workspace = NULL;
    hala_status_t foundation_status = HALA_OK;
    char* foundation_data = NULL;
    size_t foundation_len = 0u;
    char foundation_path[512];
    char workspace_path[512];
    size_t task_count = 0u;

    hala_test_cleanup_public_workflow_root(root);
    ASSERT_EQ(hala_fem_write_foundation_assets(root, NULL), HALA_OK);
    ASSERT_NOT_NULL(foundation_payload);
    (void)snprintf(
        foundation_path,
        sizeof(foundation_path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_FOUNDATION_MANIFEST_ASSET
    );
    ASSERT_TRUE(hala_test_file_exists(foundation_path));
    foundation_status = hala_fem_formal_file_asset_read(
        HALA_FEM_FOUNDATION_MANIFEST_ASSET,
        root,
        &foundation_data,
        &foundation_len
    );
    ASSERT_EQ_I64(foundation_status, HALA_OK);
    ASSERT_NOT_NULL(foundation_data);
    ASSERT_EQ(strcmp(foundation_data, foundation_payload), 0);
    ASSERT_EQ(foundation_len, strlen(foundation_payload));
    hala_fem_formal_file_asset_free(foundation_data);
    foundation_data = NULL;
    foundation_status = hala_fem_formal_file_asset_validate(HALA_FEM_FOUNDATION_MANIFEST_ASSET, root);
    ASSERT_EQ_I64(foundation_status, HALA_OK);
    (void)snprintf(
        workspace_path,
        sizeof(workspace_path),
        "%s/rsrc/hala-fem/workspace_entry/%s",
        root,
        HALA_FEM_WORKSPACE_ENTRY_ASSET
    );
    ASSERT_TRUE(hala_test_file_exists(workspace_path));
    ASSERT_TRUE(hala_test_write_text_file(workspace_path, workspace_payload));

    ASSERT_EQ(hala_fem_load_foundation_manifest(root, &packet, &snapshot), HALA_OK);
    ASSERT_NOT_NULL(packet);
    ASSERT_NOT_NULL(snapshot);
    ASSERT_EQ(strcmp(packet->packet_id, HALA_FEM_FOUNDATION_PACKET_ID), 0);
    ASSERT_TRUE(snapshot->foundation_ready);
    ASSERT_EQ(
        snapshot->formal_asset_descriptor_count,
        hala_fem_formal_asset_descriptor_count());

    ASSERT_EQ(hala_fem_load_task_sheet(root, &task_sheet, &task_count), HALA_OK);
    ASSERT_NOT_NULL(task_sheet);
    ASSERT_EQ(task_count, hala_fem_task_sheet_count());
    ASSERT_EQ(strcmp(task_sheet[0].task_id, "task.fem.weak_form.teaching.001"), 0);

    ASSERT_EQ(hala_fem_load_workspace_entry(root, &workspace), HALA_OK);
    ASSERT_NOT_NULL(workspace);
    ASSERT_TRUE(workspace == hala_fem_workspace_entry_get());
    ASSERT_EQ(strcmp(workspace->entry_id, "workspace_entry.weak_form_variational_framework"), 0);
    ASSERT_EQ(
        hala_fem_load_workspace_entry_for_deliverable(
            "foundation_workspace_entry",
            root,
            &deliverable_workspace),
        HALA_OK);
    ASSERT_NOT_NULL(deliverable_workspace);
    ASSERT_TRUE(deliverable_workspace == hala_fem_workspace_entry_get());
    ASSERT_EQ(
        strcmp(deliverable_workspace->entry_id, "workspace_entry.weak_form_variational_framework"),
        0);
    deliverable_workspace = NULL;
    ASSERT_EQ(
        hala_fem_load_workspace_entry_for_deliverable(
            "foundation_function_contracts",
            root,
            &deliverable_workspace),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(deliverable_workspace == NULL);

    ASSERT_TRUE(hala_test_write_text_file(workspace_path, "{\"entry_id\":\"workspace_entry.invalid\"}\n"));
    workspace = NULL;
    ASSERT_EQ(hala_fem_load_workspace_entry(root, &workspace), (hala_status_t)HALA_ERR_FORMAT);
    ASSERT_TRUE(workspace == NULL);
    ASSERT_EQ(
        hala_fem_load_workspace_entry_for_deliverable(
            "foundation_workspace_entry",
            root,
            &deliverable_workspace),
        (hala_status_t)HALA_ERR_FORMAT);
    ASSERT_TRUE(deliverable_workspace == NULL);

    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_generic_formal_asset_validation_reuses_backing_file_assets) {
    const char* root = "csrc/legacy/fem/.tmp_validated_formal_asset";
    char foundation_path[512];

    hala_test_cleanup_public_workflow_root(root);
    ASSERT_EQ(hala_fem_write_foundation_assets(root, NULL), HALA_OK);
    ASSERT_EQ(hala_fem_validate_formal_asset("foundation_manifest", root), HALA_OK);
    ASSERT_EQ(hala_fem_validate_formal_asset("foundation_packet", root), HALA_OK);
    ASSERT_EQ(
        hala_fem_validate_formal_asset(
            "pde_fem_result_object_pack/result_object_pack/teaching_example",
            root),
        HALA_OK);
    ASSERT_EQ(
        hala_fem_validate_formal_asset(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET, root),
        HALA_OK);

    (void)snprintf(
        foundation_path,
        sizeof(foundation_path),
        "%s/rsrc/hala-fem/assets/%s",
        root,
        HALA_FEM_FOUNDATION_MANIFEST_ASSET
    );
    ASSERT_TRUE(hala_test_write_text_file(
        foundation_path,
        "{\"packet_id\":\"P1-FEM-VARIATIONAL-999\"}\n"));
    ASSERT_EQ(
        hala_fem_validate_formal_asset("foundation_packet", root),
        (hala_status_t)HALA_ERR_FORMAT);
    ASSERT_EQ(
        hala_fem_validate_formal_asset("missing_formal_asset", root),
        HALA_ERR_INVALID_ARG);

    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_public_workflow_can_materialize_foundation_assets_to_scratch_root) {
    const char* root = "csrc/legacy/fem/.tmp_public_workflow_assets";
    hala_fem_public_workflow_run_t* run = NULL;
    size_t index;

    hala_test_cleanup_public_workflow_root(root);
    ASSERT_EQ(
        hala_fem_execute_public_workflow(
            "task.fem.mesh_research.001",
            root,
            true,
            &run),
        HALA_OK);
    ASSERT_NOT_NULL(run);
    ASSERT_NOT_NULL(run->materialized_root);
    ASSERT_NOT_NULL(run->diagnostic_tags_csv);
    ASSERT_TRUE(run->written_asset_count == hala_fem_formal_file_asset_count());
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "research_reproduction"));
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "foundation_assets_materialized"));
    ASSERT_TRUE(hala_test_csv_has_token(run->diagnostic_tags_csv, "acceptance_passed"));
    for (index = 0u; index < run->written_asset_count; ++index) {
        ASSERT_NOT_NULL(run->written_assets[index]);
        ASSERT_TRUE(hala_test_file_exists(run->written_assets[index]));
        ASSERT_NOT_NULL(strstr(run->written_assets[index], run->materialized_root));
    }

    hala_fem_public_workflow_run_free(run);
    run = NULL;
    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

TEST(fem_public_workflow_materialization_uses_shared_memory_stats) {
    const char* root = "csrc/legacy/fem/.tmp_public_workflow_assets_stats";
    hala_fem_public_workflow_run_t* run = NULL;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    hala_test_cleanup_public_workflow_root(root);
    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(
        hala_fem_execute_public_workflow(
            "task.fem.mesh_research.001",
            root,
            true,
            &run),
        HALA_OK);
    ASSERT_NOT_NULL(run);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_fem_public_workflow_run_free(run);
    run = NULL;

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.free_count > before.free_count);

    hala_test_cleanup_public_workflow_root(root);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_fem_variational_freeze");
    RUN_TEST(fem_foundation_packet_is_public_and_quantified);
    RUN_TEST(fem_capability_contract_views_split_public_and_internal_boundaries);
    RUN_TEST(fem_embedded_formal_asset_payloads_are_exposed);
    RUN_TEST(fem_formal_asset_pack_members_are_stable_without_csv_parsing);
    RUN_TEST(fem_formal_asset_catalog_exposes_relative_and_filename_aliases);
    RUN_TEST(fem_first_usable_readiness_report_tracks_stage_promotion);
    RUN_TEST(fem_first_usable_readiness_helpers_accept_stage_and_asset_aliases);
    RUN_TEST(fem_capability_promotion_statuses_explain_ready_and_blocked_rules);
    RUN_TEST(fem_stage_deliverables_resolve_back_to_formal_assets);
    RUN_TEST(fem_foundation_stage_bundle_freezes_formal_entrypoints);
    RUN_TEST(fem_foundation_stage_bundle_aliases_and_loader_validate_materialized_assets);
    RUN_TEST(fem_workspace_entry_helpers_accept_entry_and_asset_aliases);
    RUN_TEST(fem_regression_sample_aliases_resolve_public_workflows);
    RUN_TEST(fem_public_workflow_ready_for_first_usable_accepts_existing_aliases);
    RUN_TEST(fem_public_workflow_loader_reopens_from_sample_and_packet_aliases);
    RUN_TEST(fem_formal_object_loaders_reopen_from_sample_and_workflow_aliases);
    RUN_TEST(fem_public_workflow_entrypoints_materialize_promoted_packets);
    RUN_TEST(fem_weak_boundary_confirmation_reuses_frozen_constraint_semantics);
    RUN_TEST(fem_formal_file_assets_roundtrip_from_embedded_payloads);
    RUN_TEST(fem_checked_in_formal_assets_stay_semantically_aligned_with_embedded_materialization);
    RUN_TEST(fem_foundation_asset_status_reports_missing_synced_and_drifted_assets);
    RUN_TEST(fem_foundation_asset_status_batch_tracks_materialized_and_drifted_sets);
    RUN_TEST(fem_validated_loaders_reopen_frozen_assets_from_disk);
    RUN_TEST(fem_generic_formal_asset_validation_reuses_backing_file_assets);
    RUN_TEST(fem_public_workflow_can_materialize_foundation_assets_to_scratch_root);
    RUN_TEST(fem_public_workflow_materialization_uses_shared_memory_stats);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
