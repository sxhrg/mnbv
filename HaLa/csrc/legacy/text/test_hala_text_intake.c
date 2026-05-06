#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_text.h"

#include "../../include/hala_memory.h"
#include "../../tests/hala_test.h"

#include <string.h>

static int hala_text_test__near_double(double lhs, double rhs) {
    double diff = lhs - rhs;

    if (diff < 0.0) {
        diff = -diff;
    }
    return diff < 1e-9;
}

static int hala_text_test__has_diag_code(const hala_text_diagnostic* diagnostics,
                                         size_t diagnostic_count,
                                         const char* code) {
    size_t index = 0;

    if (diagnostics == NULL || code == NULL) {
        return 0;
    }
    for (index = 0; index < diagnostic_count; ++index) {
        if (strcmp(diagnostics[index].code, code) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_text_test__has_diag_context(const hala_text_diagnostic* diagnostics,
                                            size_t diagnostic_count,
                                            const char* code,
                                            const char* context_key,
                                            const char* context_value) {
    size_t index = 0;

    if (diagnostics == NULL || code == NULL || context_key == NULL || context_value == NULL) {
        return 0;
    }
    for (index = 0; index < diagnostic_count; ++index) {
        if (strcmp(diagnostics[index].code, code) == 0 &&
            strcmp(diagnostics[index].context_key, context_key) == 0 &&
            strcmp(diagnostics[index].context_value, context_value) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_text_test__string_list_contains(hala_text_string_list list, const char* value) {
    size_t index = 0;

    if (list.values == NULL || value == NULL) {
        return 0;
    }
    for (index = 0; index < list.count; ++index) {
        if (strcmp(list.values[index], value) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_text_test__string_list_matches(hala_text_string_list list,
                                               const char* const* expected_values,
                                               size_t expected_count) {
    size_t index = 0;

    if (list.values == NULL || expected_values == NULL || list.count != expected_count) {
        return 0;
    }
    for (index = 0; index < expected_count; ++index) {
        if (strcmp(list.values[index], expected_values[index]) != 0) {
            return 0;
        }
    }
    return 1;
}

static const hala_text_corpus_catalog_entry* hala_text_test__find_catalog_entry(
    const hala_text_corpus_catalog_entry* entries,
    size_t entry_count,
    const char* corpus_id) {
    size_t index = 0;

    if (entries == NULL || corpus_id == NULL) {
        return NULL;
    }
    for (index = 0; index < entry_count; ++index) {
        if (strcmp(entries[index].corpus_id, corpus_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_task_sheet_entry* hala_text_test__find_task_entry(
    const hala_text_task_sheet_entry* entries,
    size_t entry_count,
    const char* task_id) {
    size_t index = 0;

    if (entries == NULL || task_id == NULL) {
        return NULL;
    }
    for (index = 0; index < entry_count; ++index) {
        if (strcmp(entries[index].task_id, task_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_entity_relation_sample* hala_text_test__find_relation_sample(
    const hala_text_entity_relation_sample* entries,
    size_t entry_count,
    const char* sample_id) {
    size_t index = 0;

    if (entries == NULL || sample_id == NULL) {
        return NULL;
    }
    for (index = 0; index < entry_count; ++index) {
        if (strcmp(entries[index].sample_id, sample_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_capability_commitment* hala_text_test__find_capability_commitment(
    const hala_text_capability_commitment* entries,
    size_t entry_count,
    const char* capability_id) {
    size_t index = 0;

    if (entries == NULL || capability_id == NULL) {
        return NULL;
    }
    for (index = 0; index < entry_count; ++index) {
        if (strcmp(entries[index].capability_id, capability_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_promotion_milestone* hala_text_test__find_promotion_milestone(
    const hala_text_promotion_milestone* entries,
    size_t entry_count,
    const char* milestone_id) {
    size_t index = 0;

    if (entries == NULL || milestone_id == NULL) {
        return NULL;
    }
    for (index = 0; index < entry_count; ++index) {
        if (strcmp(entries[index].milestone_id, milestone_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_external_bridge_plan* hala_text_test__find_bridge_plan(
    const hala_text_external_bridge_plan* entries,
    size_t entry_count,
    const char* bridge_id) {
    size_t index = 0;

    if (entries == NULL || bridge_id == NULL) {
        return NULL;
    }
    for (index = 0; index < entry_count; ++index) {
        if (strcmp(entries[index].bridge_id, bridge_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

TEST(text_foundation_packet_is_public_and_quantified) {
    const hala_text_foundation_packet_manifest* packet = hala_text_foundation_packet();
    size_t acceptance_case_count = 0;
    const hala_text_acceptance_case_entry* acceptance_cases =
        hala_text_acceptance_cases(&acceptance_case_count);

    ASSERT_NOT_NULL(packet);
    ASSERT_EQ(strcmp(packet->packet_id, HALA_TEXT_FOUNDATION_PACKET), 0);
    ASSERT_EQ(strcmp(packet->version_tag, HALA_TEXT_FOUNDATION_VERSION), 0);
    ASSERT_TRUE(packet->formal_object_count >= 4);
    ASSERT_TRUE(packet->workflow_count >= 3);
    ASSERT_TRUE(packet->acceptance_gate_count >= 3);
    ASSERT_NOT_NULL(acceptance_cases);
    ASSERT_TRUE(acceptance_case_count >= 2);
    PASS();
}

TEST(text_foundation_packet_exposes_explicit_boundary_inventory) {
    const hala_text_foundation_packet_manifest* packet = hala_text_foundation_packet();
    static const char* const expected_packet_gate_ids[] = {
        "gate.text.public_case_pass_ratio",
        "gate.text.public_encoding_variants",
        "gate.text.decoded_character_ratio",
        "gate.text.control_code_residue",
        "gate.text.term_fields",
        "gate.text.relation_fields",
        "gate.text.task_sheet_fields",
        "gate.text.bytes_per_character",
        "gate.text.metadata_overhead"
    };
    static const char* const expected_supplemental_gate_ids[] = {
        "gate.text.lexical_trace_fields"
    };

    ASSERT_NOT_NULL(packet);
    ASSERT_TRUE(packet->packet_acceptance_case_ids.count == 4U);
    ASSERT_TRUE(packet->supplemental_acceptance_case_ids.count == 4U);
    ASSERT_TRUE(packet->packet_acceptance_gate_ids.count == 9U);
    ASSERT_TRUE(packet->supplemental_acceptance_gate_ids.count == 1U);
    ASSERT_TRUE(packet->packet_lexical_trace_ids.count == 4U);
    ASSERT_TRUE(packet->supplemental_lexical_trace_ids.count == 1U);
    ASSERT_TRUE(packet->lexical_trace_sample_count == 4U);
    ASSERT_TRUE(packet->all_lexical_trace_sample_count == 5U);
    ASSERT_TRUE(
        hala_text_test__string_list_matches(packet->packet_acceptance_gate_ids,
                                            expected_packet_gate_ids,
                                            sizeof(expected_packet_gate_ids) /
                                                sizeof(expected_packet_gate_ids[0])));
    ASSERT_TRUE(
        hala_text_test__string_list_matches(packet->supplemental_acceptance_gate_ids,
                                            expected_supplemental_gate_ids,
                                            sizeof(expected_supplemental_gate_ids) /
                                                sizeof(expected_supplemental_gate_ids[0])));
    ASSERT_TRUE(strcmp(packet->supplemental_acceptance_case_ids.values[3], "xml_tei_metadata_probe") == 0);
    ASSERT_TRUE(strcmp(packet->supplemental_lexical_trace_ids.values[0], "corpus.tei.metadata.v1.lexical_trace") == 0);
    ASSERT_TRUE(strcmp(packet->lexical_trace_samples[3].trace_id, "corpus.jats.metadata.v1.lexical_trace") == 0);
    ASSERT_TRUE(strcmp(packet->all_lexical_trace_samples[4].trace_id, "corpus.tei.metadata.v1.lexical_trace") == 0);
    PASS();
}

TEST(text_foundation_packet_exposes_governance_surface) {
    const hala_text_foundation_packet_manifest* packet = hala_text_foundation_packet();
    const hala_text_capability_commitment* bridge_import_capability = NULL;
    const hala_text_external_bridge_plan* pdf_bridge_plan = NULL;
    const hala_text_external_bridge_plan* epub_bridge_plan = NULL;
    const hala_text_external_bridge_plan* office_bridge_plan = NULL;
    size_t index = 0;
    int has_workflow_service = 0;
    int has_shared_alignment = 0;
    int has_acceptance_threshold = 0;
    int has_bridge_policy = 0;
    int has_object_semantic_contract = 0;
    int has_capability_commitment = 0;
    int has_relation_capability_commitment = 0;
    int has_promotion_milestone = 0;
    int has_relation_promotion_milestone = 0;
    int has_external_bridge_plan = 0;
    int has_formal_asset_return_path = 0;
    int has_dependency_alignment = 0;
    int has_documentation_asset = 0;
    int has_stage_checklist = 0;

    ASSERT_NOT_NULL(packet);
    ASSERT_TRUE(packet->workflow_count >= 3U);
    ASSERT_TRUE(packet->workflow_service_count >= 3U);
    ASSERT_TRUE(packet->shared_foundation_entry_count >= 5U);
    ASSERT_TRUE(packet->acceptance_threshold_entry_count >= 9U);
    ASSERT_TRUE(packet->external_bridge_policy_entry_count >= 3U);
    ASSERT_TRUE(packet->runtime_binding_count >= 5U);
    ASSERT_TRUE(packet->object_semantic_contract_count >= 5U);
    ASSERT_TRUE(packet->capability_commitment_count >= 8U);
    ASSERT_TRUE(packet->promotion_milestone_count >= 5U);
    ASSERT_TRUE(packet->external_bridge_plan_count >= 4U);
    ASSERT_TRUE(packet->formal_asset_return_path_count >= 4U);
    ASSERT_TRUE(packet->dependency_alignment_count >= 7U);
    ASSERT_TRUE(packet->documentation_asset_count >= 6U);
    ASSERT_TRUE(packet->stage_checklist_count == 4U);
    ASSERT_TRUE(packet->hardware_evaluation_lanes.count == 3U);
    ASSERT_TRUE(packet->reference_profiles.count == 3U);
    ASSERT_TRUE(packet->asset_paths.count >= 6U);
    bridge_import_capability =
        hala_text_test__find_capability_commitment(packet->capability_commitments,
                                                   packet->capability_commitment_count,
                                                   "pdf_epub_office_bridge_import");
    pdf_bridge_plan =
        hala_text_test__find_bridge_plan(packet->external_bridge_plans,
                                         packet->external_bridge_plan_count,
                                         "bridge.pdf_import");
    epub_bridge_plan =
        hala_text_test__find_bridge_plan(packet->external_bridge_plans,
                                         packet->external_bridge_plan_count,
                                         "bridge.epub_import");
    office_bridge_plan =
        hala_text_test__find_bridge_plan(packet->external_bridge_plans,
                                         packet->external_bridge_plan_count,
                                         "bridge.office_import");

    ASSERT_TRUE(hala_text_test__string_list_contains(packet->hardware_evaluation_lanes,
                                                     "gpu_encoder_retrieval_lane"));
    ASSERT_TRUE(hala_text_test__string_list_contains(packet->reference_profiles,
                                                     "huggingface_workflow_reference"));
    ASSERT_TRUE(hala_text_test__string_list_contains(packet->public_capabilities,
                                                     "encoding_detection_and_repair"));
    ASSERT_TRUE(hala_text_test__string_list_contains(packet->public_capabilities,
                                                     "text_cleaning_and_utf8_normalization"));
    ASSERT_TRUE(hala_text_test__string_list_contains(packet->public_capabilities,
                                                     "corpus_metadata_backbone"));
    ASSERT_TRUE(hala_text_test__string_list_contains(packet->internal_validation_capabilities,
                                                     "rule_lexical_analysis"));
    ASSERT_TRUE(hala_text_test__string_list_contains(packet->internal_validation_capabilities,
                                                     "pdf_epub_office_bridge_import"));
    ASSERT_TRUE(hala_text_test__string_list_contains(packet->internal_validation_capabilities,
                                                     "entity_relation_seeding"));
    ASSERT_NOT_NULL(bridge_import_capability);
    ASSERT_TRUE(strcmp(bridge_import_capability->promotion_target,
                       "first_party_replacement_required") == 0);
    ASSERT_NOT_NULL(pdf_bridge_plan);
    ASSERT_TRUE(strcmp(pdf_bridge_plan->source_family, "pdf") == 0);
    ASSERT_NOT_NULL(epub_bridge_plan);
    ASSERT_TRUE(strcmp(epub_bridge_plan->source_family, "epub") == 0);
    ASSERT_NOT_NULL(office_bridge_plan);
    ASSERT_TRUE(strcmp(office_bridge_plan->source_family, "office") == 0);

    for (index = 0; index < packet->workflow_service_count; ++index) {
        if (strcmp(packet->workflow_services[index].workflow_id,
                   "terminology_and_structure_parsing") == 0) {
            has_workflow_service = 1;
        }
    }
    for (index = 0; index < packet->shared_foundation_entry_count; ++index) {
        if (strcmp(packet->shared_foundation_entries[index].alignment_id,
                   "numeric_special_core") == 0) {
            has_shared_alignment = 1;
        }
    }
    for (index = 0; index < packet->acceptance_threshold_entry_count; ++index) {
        if (strcmp(packet->acceptance_threshold_entries[index].metric_id,
                   "required_public_encodings") == 0) {
            has_acceptance_threshold = 1;
        }
    }
    for (index = 0; index < packet->external_bridge_policy_entry_count; ++index) {
        if (strcmp(packet->external_bridge_policy_entries[index].policy_id,
                   "replacement_plan_required") == 0) {
            has_bridge_policy = 1;
        }
    }
    for (index = 0; index < packet->object_semantic_contract_count; ++index) {
        if (strcmp(packet->object_semantic_contracts[index].object_id,
                   "literature_parsing_task_sheet") == 0 &&
            strcmp(packet->object_semantic_contracts[index].record_kind,
                   "literature_parsing_task_sheet") == 0) {
            has_object_semantic_contract = 1;
        }
    }
    for (index = 0; index < packet->capability_commitment_count; ++index) {
        if (strcmp(packet->capability_commitments[index].capability_id,
                   "rule_lexical_analysis") == 0) {
            has_capability_commitment = 1;
        }
        if (strcmp(packet->capability_commitments[index].capability_id,
                   "entity_relation_seeding") == 0) {
            has_relation_capability_commitment = 1;
        }
    }
    for (index = 0; index < packet->promotion_milestone_count; ++index) {
        if (strcmp(packet->promotion_milestones[index].milestone_id,
                   "promote.rule_lexical_analysis.mainline") == 0) {
            has_promotion_milestone = 1;
        }
        if (strcmp(packet->promotion_milestones[index].milestone_id,
                   "promote.entity_relation_seeding.coord") == 0) {
            has_relation_promotion_milestone = 1;
        }
    }
    for (index = 0; index < packet->external_bridge_plan_count; ++index) {
        if (strcmp(packet->external_bridge_plans[index].bridge_id,
                   "bridge.xml_structure_probe") == 0) {
            has_external_bridge_plan = 1;
        }
    }
    for (index = 0; index < packet->formal_asset_return_path_count; ++index) {
        if (strcmp(packet->formal_asset_return_paths[index].return_target,
                   "entity_relation_sample_set") == 0) {
            has_formal_asset_return_path = 1;
        }
    }
    for (index = 0; index < packet->dependency_alignment_count; ++index) {
        if (strcmp(packet->dependency_alignments[index].target_id,
                   "huggingface_workflow_reference") == 0) {
            has_dependency_alignment = 1;
        }
    }
    for (index = 0; index < packet->documentation_asset_count; ++index) {
        if (strstr(packet->documentation_assets[index].coverage_tags,
                   "public_samples") != NULL) {
            has_documentation_asset = 1;
        }
    }
    for (index = 0; index < packet->stage_checklist_count; ++index) {
        if (strcmp(packet->stage_checklist[index].area, "shared_foundation") == 0) {
            has_stage_checklist = 1;
        }
    }

    ASSERT_TRUE(has_workflow_service);
    ASSERT_TRUE(has_shared_alignment);
    ASSERT_TRUE(has_acceptance_threshold);
    ASSERT_TRUE(has_bridge_policy);
    ASSERT_TRUE(has_object_semantic_contract);
    ASSERT_TRUE(has_capability_commitment);
    ASSERT_TRUE(has_relation_capability_commitment);
    ASSERT_TRUE(has_promotion_milestone);
    ASSERT_TRUE(has_relation_promotion_milestone);
    ASSERT_TRUE(has_external_bridge_plan);
    ASSERT_TRUE(has_formal_asset_return_path);
    ASSERT_TRUE(has_dependency_alignment);
    ASSERT_TRUE(has_documentation_asset);
    ASSERT_TRUE(has_stage_checklist);
    PASS();
}

TEST(text_document_scan_roundtrip_uses_public_header) {
    const unsigned char bytes[] = "title: Review\nlanguage: en\n\nHello, world.\n";
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    char utf8[256];

    hala_text_init_metadata(&metadata);
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_scan_document_buffer(
            bytes,
            sizeof(bytes) - 1,
            "doc.unit.review",
            "memory://doc.review.txt",
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8)));
    ASSERT_TRUE(metadata.byte_count == (uint64_t)(sizeof(bytes) - 1));
    ASSERT_TRUE(metadata.codepoint_count > 0);
    ASSERT_TRUE(probe.valid_utf8);
    ASSERT_TRUE(report.codepoint_count > 0);
    ASSERT_TRUE(strstr(metadata.declaration_digest, "title=Review") != NULL);
    ASSERT_EQ(utf8[0], 't');
    PASS();
}

TEST(text_intake_report_scan_materializes_frozen_contract_object) {
    hala_text_file_buffer buffer;
    hala_text_intake_report report;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t diagnostic_count = 0U;
    char utf8[4096];

    hala_text_file_buffer_init(&buffer);
    memset(&report, 0, sizeof(report));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_scan_intake_report_file(
            "rsrc/hala-text/corpora/research_review_utf8.txt",
            "txt_research_review_utf8",
            &buffer,
            &report,
            utf8,
            sizeof(utf8),
            diagnostics,
            &diagnostic_count,
            HALA_TEXT_MAX_DIAGNOSTICS));
    ASSERT_TRUE(report.schema_version == HALA_TEXT_SCHEMA_VERSION);
    ASSERT_EQ(strcmp(report.version_tag, HALA_TEXT_FOUNDATION_VERSION), 0);
    ASSERT_EQ(strcmp(report.document_id, "txt_research_review_utf8"), 0);
    ASSERT_EQ(strcmp(report.asset_path, "rsrc/hala-text/corpora/research_review_utf8.txt"), 0);
    ASSERT_EQ(report.format_kind, HALA_TEXT_FORMAT_TXT);
    ASSERT_TRUE(hala_text_encoding_is_compatible(HALA_TEXT_ENCODING_UTF8,
                                                 report.source_encoding));
    ASSERT_EQ(report.normalized_encoding, HALA_TEXT_ENCODING_UTF8);
    ASSERT_TRUE(report.byte_count > 0U);
    ASSERT_TRUE(report.character_count > 0U);
    ASSERT_TRUE(report.content_hash_fnv1a != 0U);
    ASSERT_EQ(strcmp(report.workspace_object_kind, "text_intake_report"), 0);
    ASSERT_EQ(strcmp(report.workflow_lane, "text_intake_and_encoding_governance"), 0);
    ASSERT_EQ(strcmp(report.project_space_family, "hala_text"), 0);
    ASSERT_TRUE(strstr(report.integration_targets, "desktop_shell.workspace") != NULL);
    ASSERT_TRUE(strstr(report.integration_targets, "task_scheduler") != NULL);
    ASSERT_TRUE(strstr(report.integration_targets, "project_space") != NULL);
    ASSERT_TRUE(strstr(report.metadata_fields, "title") != NULL);
    ASSERT_TRUE(strstr(report.metadata_declarations, "title=Retrieval Baselines For Structured Literature Parsing") != NULL);
    ASSERT_TRUE(strstr(report.normalization_actions, "normalize:utf8") != NULL);
    ASSERT_TRUE(strstr(report.normalization_actions, "extract:txt_headers") != NULL);
    ASSERT_TRUE(report.normalized_text == utf8);
    ASSERT_TRUE(report.normalized_text_size == strlen(utf8));
    ASSERT_TRUE(strstr(report.normalized_text, "BM25 remains the lexical baseline") != NULL);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            report.diagnostics,
            report.diagnostics_count,
            "HALA_TEXT_INTAKE_REPORT_READY"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_scan_corpus_catalog_entry_materializes_structured_intake_report) {
    hala_text_file_buffer buffer;
    hala_text_intake_report report;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    char utf8[8192];
    size_t catalog_count = 0U;
    size_t diagnostic_count = 0U;
    const hala_text_corpus_catalog_entry *catalog_entries =
        hala_text_corpus_catalog_entries(&catalog_count);
    const hala_text_corpus_catalog_entry *jats_entry =
        hala_text_test__find_catalog_entry(
            catalog_entries,
            catalog_count,
            "corpus.jats.metadata.v1");

    ASSERT_NOT_NULL(catalog_entries);
    ASSERT_NOT_NULL(jats_entry);

    hala_text_file_buffer_init(&buffer);
    memset(&report, 0, sizeof(report));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_scan_corpus_catalog_entry_intake_report(
            jats_entry,
            &buffer,
            &report,
            utf8,
            sizeof(utf8),
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_EQ(strcmp(report.document_id, "corpus.jats.metadata.v1"), 0);
    ASSERT_EQ(strcmp(report.asset_path, jats_entry->asset_path), 0);
    ASSERT_EQ(report.format_kind, HALA_TEXT_FORMAT_JATS);
    ASSERT_EQ(strcmp(report.workspace_object_kind, "structured_text_intake_report"), 0);
    ASSERT_EQ(strcmp(report.structure_profile, "jats_article"), 0);
    ASSERT_TRUE(strcmp(report.metadata_fields, jats_entry->metadata_fields) == 0);
    ASSERT_TRUE(strstr(report.metadata_declarations, "article_id=") != NULL);
    ASSERT_TRUE(strstr(report.metadata_declarations, "journal_title=") != NULL);
    ASSERT_TRUE(strstr(report.normalization_actions, "extract:xml_declarations") != NULL);
    ASSERT_TRUE(strstr(report.integration_targets, "desktop_shell.workspace") != NULL);
    ASSERT_TRUE(report.normalized_text == utf8);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            report.diagnostics,
            report.diagnostics_count,
            "HALA_TEXT_INTAKE_REPORT_READY"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_scan_corpus_id_materializes_tei_intake_report) {
    hala_text_file_buffer buffer;
    hala_text_intake_report report;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    char utf8[8192];
    size_t diagnostic_count = 0U;

    hala_text_file_buffer_init(&buffer);
    memset(&report, 0, sizeof(report));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_scan_corpus_id_intake_report(
            "corpus.tei.metadata.v1",
            &buffer,
            &report,
            utf8,
            sizeof(utf8),
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_EQ(strcmp(report.document_id, "corpus.tei.metadata.v1"), 0);
    ASSERT_EQ(strcmp(report.asset_path, "rsrc/hala-text/corpora/tei_metadata.tei.xml"), 0);
    ASSERT_EQ(report.format_kind, HALA_TEXT_FORMAT_TEI);
    ASSERT_EQ(strcmp(report.workspace_object_kind, "structured_text_intake_report"), 0);
    ASSERT_EQ(strcmp(report.structure_profile, "tei_document"), 0);
    ASSERT_TRUE(strstr(report.metadata_fields, "tei_document_id") != NULL);
    ASSERT_TRUE(strstr(report.metadata_declarations, "tei_document_id=") != NULL);
    ASSERT_TRUE(strstr(report.normalization_actions, "extract:xml_declarations") != NULL);
    ASSERT_TRUE(strstr(report.normalized_text, "<TEI") != NULL);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            report.diagnostics,
            report.diagnostics_count,
            "HALA_TEXT_INTAKE_REPORT_READY"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_scan_corpus_id_intake_report_reports_unknown_catalog_entry) {
    hala_text_file_buffer buffer;
    hala_text_intake_report report;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    char utf8[256];
    size_t diagnostic_count = 0U;

    hala_text_file_buffer_init(&buffer);
    memset(&report, 0, sizeof(report));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        !hala_text_scan_corpus_id_intake_report(
            "corpus.missing.v1",
            &buffer,
            &report,
            utf8,
            sizeof(utf8),
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_INTAKE_REPORT_CATALOG_MISSING"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_INTAKE_REPORT_CATALOG_MISSING",
            "corpus_id",
            "corpus.missing.v1"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_csv_scan_extracts_normalized_header_fields) {
    const unsigned char bytes[] =
        "Doc ID,Title,Term Alias,Department\n"
        "kb-001,Search Governance,Okapi BM25,platform\n";
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    char utf8[256];

    hala_text_init_metadata(&metadata);
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_scan_document_buffer(
            bytes,
            sizeof(bytes) - 1,
            "doc.unit.csv",
            "memory://enterprise_kb.csv",
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8)));
    ASSERT_EQ(metadata.format_kind, HALA_TEXT_FORMAT_CSV);
    ASSERT_TRUE(strstr(metadata.metadata_fields, "doc_id") != NULL);
    ASSERT_TRUE(strstr(metadata.metadata_fields, "term_alias") != NULL);
    ASSERT_TRUE(strstr(metadata.declaration_digest, "columns=doc_id,title,term_alias,department") != NULL);
    ASSERT_TRUE(strstr(metadata.normalization_actions, "extract:csv_header") != NULL);
    PASS();
}

TEST(text_jsonl_scan_extracts_normalized_stream_keys) {
    const unsigned char bytes[] =
        "{\"Paper ID\":\"paper-001\",\"Section Name\":\"title\",\"Text\":\"Shared workspace intake\"}\n";
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    char utf8[256];

    hala_text_init_metadata(&metadata);
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_scan_document_buffer(
            bytes,
            sizeof(bytes) - 1,
            "doc.unit.jsonl",
            "memory://paper_sections.jsonl",
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8)));
    ASSERT_EQ(metadata.format_kind, HALA_TEXT_FORMAT_JSONL);
    ASSERT_TRUE(strstr(metadata.metadata_fields, "paper_id") != NULL);
    ASSERT_TRUE(strstr(metadata.metadata_fields, "section_name") != NULL);
    ASSERT_TRUE(strstr(metadata.declaration_digest, "stream_keys=paper_id,section_name,text") != NULL);
    ASSERT_TRUE(strstr(metadata.normalization_actions, "extract:jsonl_keys") != NULL);
    PASS();
}

TEST(text_jsonl_scan_aggregates_sparse_stream_keys_across_rows) {
    const unsigned char bytes[] =
        "{\"Paper ID\":\"paper-001\",\"Section Name\":\"title\"}\n"
        "{\"Paper ID\":\"paper-001\",\"Text\":\"Shared workspace intake\",\"Confidence Score\":0.98}\n";
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    char utf8[256];

    hala_text_init_metadata(&metadata);
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_scan_document_buffer(
            bytes,
            sizeof(bytes) - 1,
            "doc.unit.sparse.jsonl",
            "memory://paper_sections_sparse.jsonl",
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8)));
    ASSERT_EQ(metadata.format_kind, HALA_TEXT_FORMAT_JSONL);
    ASSERT_TRUE(strstr(metadata.metadata_fields, "paper_id") != NULL);
    ASSERT_TRUE(strstr(metadata.metadata_fields, "section_name") != NULL);
    ASSERT_TRUE(strstr(metadata.metadata_fields, "text") != NULL);
    ASSERT_TRUE(strstr(metadata.metadata_fields, "confidence_score") != NULL);
    ASSERT_TRUE(strstr(metadata.declaration_digest,
                       "stream_keys=paper_id,section_name,text,confidence_score") != NULL);
    PASS();
}

TEST(text_utf8_bom_scan_repairs_invalid_tail_sequences) {
    const unsigned char bytes[] = {
        0xEFU, 0xBBU, 0xBFU, 0xEDU, 0xA0U, 0x80U, 'A', '\n'
    };
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    char utf8[64];

    hala_text_init_metadata(&metadata);
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_scan_document_buffer(
            bytes,
            sizeof(bytes),
            "doc.invalid_utf8_bom",
            "memory://invalid_utf8_bom.txt",
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8)));
    ASSERT_EQ(metadata.source_encoding, HALA_TEXT_ENCODING_UTF8_BOM);
    ASSERT_TRUE(!probe.valid_utf8);
    ASSERT_TRUE(probe.suspicious_bytes > 0U);
    ASSERT_TRUE(report.stripped_bom == 1U);
    ASSERT_TRUE(report.repaired_units == 1U);
    ASSERT_TRUE(metadata.had_repair);
    ASSERT_TRUE(strcmp(utf8, "\xEF\xBF\xBD" "A\n") == 0);
    ASSERT_TRUE(strstr(metadata.normalization_actions, "repair:code_units") != NULL);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            probe.diagnostics,
            probe.diagnostics_count,
            "HALA_TEXT_UTF8_BOM_INVALID_TAIL"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            report.diagnostics,
            report.diagnostics_count,
            "HALA_TEXT_UTF8_REPAIR"));
    PASS();
}

TEST(text_normalize_utf8_repairs_declared_invalid_surrogate_sequence) {
    const unsigned char bytes[] = { 0xEDU, 0xA0U, 0x80U, 'A' };
    hala_text_normalization_report report;
    char utf8[32];

    memset(&report, 0, sizeof(report));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_normalize_utf8(
            bytes,
            sizeof(bytes),
            HALA_TEXT_ENCODING_UTF8,
            HALA_TEXT_FORMAT_TXT,
            utf8,
            sizeof(utf8),
            &report));
    ASSERT_TRUE(strcmp(utf8, "\xEF\xBF\xBD" "A") == 0);
    ASSERT_TRUE(report.repaired_units == 1U);
    ASSERT_TRUE(report.codepoint_count == 2U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            report.diagnostics,
            report.diagnostics_count,
            "HALA_TEXT_UTF8_REPAIR"));
    PASS();
}

TEST(text_detect_encoding_prefers_bomless_utf16_heuristic_before_ascii) {
    const unsigned char utf16_le_bytes[] = { 'A', 0x00U, '\n', 0x00U };
    const unsigned char utf16_be_bytes[] = { 0x00U, 'A', 0x00U, '\n' };
    hala_text_encoding_probe probe;

    memset(&probe, 0, sizeof(probe));
    ASSERT_TRUE(
        hala_text_detect_encoding(
            utf16_le_bytes,
            sizeof(utf16_le_bytes),
            &probe));
    ASSERT_EQ(probe.detected_encoding, HALA_TEXT_ENCODING_UTF16_LE);
    ASSERT_TRUE(probe.probable_utf16);
    ASSERT_TRUE(!probe.valid_utf8);
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            probe.diagnostics,
            probe.diagnostics_count,
            "HALA_TEXT_UTF16_HEURISTIC",
            "encoding",
            "utf-16-le"));

    memset(&probe, 0, sizeof(probe));
    ASSERT_TRUE(
        hala_text_detect_encoding(
            utf16_be_bytes,
            sizeof(utf16_be_bytes),
            &probe));
    ASSERT_EQ(probe.detected_encoding, HALA_TEXT_ENCODING_UTF16_BE);
    ASSERT_TRUE(probe.probable_utf16);
    ASSERT_TRUE(!probe.valid_utf8);
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            probe.diagnostics,
            probe.diagnostics_count,
            "HALA_TEXT_UTF16_HEURISTIC",
            "encoding",
            "utf-16-be"));
    PASS();
}

TEST(text_detect_encoding_does_not_promote_isolated_nul_to_utf16) {
    const unsigned char bytes[] = { 'A', 0x00U, 'B', 'C' };
    hala_text_encoding_probe probe;

    memset(&probe, 0, sizeof(probe));

    ASSERT_TRUE(
        hala_text_detect_encoding(
            bytes,
            sizeof(bytes),
            &probe));
    ASSERT_EQ(probe.detected_encoding, HALA_TEXT_ENCODING_ASCII);
    ASSERT_TRUE(!probe.probable_utf16);
    ASSERT_TRUE(probe.valid_utf8);
    ASSERT_TRUE(probe.null_bytes == 1U);
    ASSERT_TRUE(probe.control_bytes == 1U);
    ASSERT_TRUE(!hala_text_test__has_diag_code(
        probe.diagnostics,
        probe.diagnostics_count,
        "HALA_TEXT_UTF16_HEURISTIC"));
    PASS();
}

TEST(text_detect_encoding_rejects_bomless_utf16_binary_shape) {
    const unsigned char le_binary_shape[] = {
        0x01U, 0x00U, 0x02U, 0x00U, 0x7FU, 0x00U, 0x1FU, 0x00U
    };
    const unsigned char be_binary_shape[] = {
        0x00U, 0x01U, 0x00U, 0x02U, 0x00U, 0x7FU, 0x00U, 0x1FU
    };
    hala_text_encoding_probe probe;

    memset(&probe, 0, sizeof(probe));
    ASSERT_TRUE(
        hala_text_detect_encoding(
            le_binary_shape,
            sizeof(le_binary_shape),
            &probe));
    ASSERT_TRUE(probe.detected_encoding != HALA_TEXT_ENCODING_UTF16_LE);
    ASSERT_TRUE(!probe.probable_utf16);
    ASSERT_TRUE(probe.null_bytes == sizeof(le_binary_shape) / 2U);
    ASSERT_TRUE(!hala_text_test__has_diag_code(
        probe.diagnostics,
        probe.diagnostics_count,
        "HALA_TEXT_UTF16_HEURISTIC"));

    memset(&probe, 0, sizeof(probe));
    ASSERT_TRUE(
        hala_text_detect_encoding(
            be_binary_shape,
            sizeof(be_binary_shape),
            &probe));
    ASSERT_TRUE(probe.detected_encoding != HALA_TEXT_ENCODING_UTF16_BE);
    ASSERT_TRUE(!probe.probable_utf16);
    ASSERT_TRUE(probe.null_bytes == sizeof(be_binary_shape) / 2U);
    ASSERT_TRUE(!hala_text_test__has_diag_code(
        probe.diagnostics,
        probe.diagnostics_count,
        "HALA_TEXT_UTF16_HEURISTIC"));
    PASS();
}

TEST(text_foundation_table_audit_passes_cross_reference_checks) {
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t diagnostic_count = 0;

    memset(diagnostics, 0, sizeof(diagnostics));

    ASSERT_TRUE(
        hala_text_audit_foundation_tables(
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_FOUNDATION_TABLES_OK"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_DOCUMENTATION_COVERAGE_READY"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_STAGE_CHECKLIST_READY"));
    PASS();
}

TEST(text_stage_checklist_validation_reports_missing_evidence_asset) {
    const hala_text_stage_checklist_item entry = {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "freeze.acceptance_samples",
        "acceptance_samples",
        "Freeze correctness, retrieval, and performance evidence on public sample corpora before first usable capability work.",
        "acceptance_cases,acceptance_gates,text_corpus_catalog,rule_lexical_trace_samples",
        "Public TXT, CSV, JSONL cases and internal XML probes produce reproducible diagnostics and thresholds.",
        "frozen",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "rsrc/hala-text/assets/does_not_exist.jsonl"
    };
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t diagnostic_count = 0;

    memset(diagnostics, 0, sizeof(diagnostics));

    ASSERT_TRUE(
        !hala_text_validate_stage_checklist_item(
            &entry,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_STAGE_CHECKLIST_EVIDENCE_MISSING"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_STAGE_CHECKLIST_EVIDENCE_MISSING",
            "asset_path",
            "rsrc/hala-text/assets/does_not_exist.jsonl"));
    PASS();
}

TEST(text_task_sheet_validation_reports_missing_xml_bridge_declaration) {
    hala_text_task_sheet_entry entry;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t task_count = 0U;
    size_t diagnostic_count = 0U;
    const hala_text_task_sheet_entry* tasks = hala_text_task_sheet_entries(&task_count);
    const hala_text_task_sheet_entry* original =
        hala_text_test__find_task_entry(tasks,
                                        task_count,
                                        "task.review.jats.validation.001");

    ASSERT_NOT_NULL(original);
    memset(&entry, 0, sizeof(entry));
    memset(diagnostics, 0, sizeof(diagnostics));
    entry = *original;
    entry.required_bridge_ids[0] = '\0';

    ASSERT_TRUE(
        !hala_text_validate_task_sheet_entry(
            &entry,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_TASK_BRIDGE_DECLARATION_MISSING"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_TASK_BRIDGE_DECLARATION_MISSING",
            "missing_bridge_ids",
            "bridge.xml_structure_probe"));
    PASS();
}

TEST(text_task_sheet_validation_reports_bridge_workflow_mismatch) {
    hala_text_task_sheet_entry entry;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t task_count = 0U;
    size_t diagnostic_count = 0U;
    const hala_text_task_sheet_entry* tasks = hala_text_task_sheet_entries(&task_count);
    const hala_text_task_sheet_entry* original =
        hala_text_test__find_task_entry(tasks,
                                        task_count,
                                        "task.review.jats.validation.001");

    ASSERT_NOT_NULL(original);
    memset(&entry, 0, sizeof(entry));
    memset(diagnostics, 0, sizeof(diagnostics));
    entry = *original;
    (void) snprintf(entry.required_bridge_ids,
                    sizeof(entry.required_bridge_ids),
                    "%s",
                    "bridge.epub_import");

    ASSERT_TRUE(
        !hala_text_validate_task_sheet_entry(
            &entry,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_TASK_BRIDGE_WORKFLOW_MISMATCH"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_TASK_BRIDGE_WORKFLOW_MISMATCH",
            "bridge_id",
            "bridge.epub_import"));
    PASS();
}

TEST(text_foundation_bridge_binding_audit_reports_missing_xml_task_closure) {
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_task_sheet_entry mutated_tasks[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t catalog_count = 0U;
    size_t task_count = 0U;
    size_t bridge_count = 0U;
    size_t diagnostic_count = 0U;
    size_t index = 0U;
    int cleared_jats = 0;
    int cleared_tei = 0;
    const hala_text_corpus_catalog_entry *catalog_entries =
        hala_text_corpus_catalog_entries(&catalog_count);
    const hala_text_task_sheet_entry *task_entries =
        hala_text_task_sheet_entries(&task_count);
    const hala_text_external_bridge_plan *bridge_entries =
        hala_text_external_bridge_plans(&bridge_count);

    ASSERT_NOT_NULL(catalog_entries);
    ASSERT_NOT_NULL(task_entries);
    ASSERT_NOT_NULL(bridge_entries);
    ASSERT_TRUE(task_count <= HALA_TEXT_MAX_DIAGNOSTICS);
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(mutated_tasks, 0, sizeof(mutated_tasks));
    memcpy(mutated_tasks,
           task_entries,
           task_count * sizeof(mutated_tasks[0]));

    for (index = 0U; index < task_count; ++index) {
        if (strcmp(mutated_tasks[index].task_id,
                   "task.review.jats.validation.001") == 0) {
            mutated_tasks[index].required_bridge_ids[0] = '\0';
            cleared_jats = 1;
        } else if (strcmp(mutated_tasks[index].task_id,
                          "task.review.tei.validation.001") == 0) {
            mutated_tasks[index].required_bridge_ids[0] = '\0';
            cleared_tei = 1;
        }
    }
    ASSERT_TRUE(cleared_jats);
    ASSERT_TRUE(cleared_tei);

    ASSERT_TRUE(
        !hala_text_audit_foundation_bridge_bindings(
            catalog_entries,
            catalog_count,
            mutated_tasks,
            task_count,
            bridge_entries,
            bridge_count,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_BRIDGE_TASK_GAP"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_BRIDGE_TASK_GAP",
            "corpus_id",
            "corpus.jats.metadata.v1"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_BRIDGE_TASK_GAP",
            "corpus_id",
            "corpus.tei.metadata.v1"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_BRIDGE_TASK_BINDING_GAP"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_BRIDGE_TASK_BINDING_GAP",
            "bridge_id",
            "bridge.xml_structure_probe"));
    PASS();
}

TEST(text_foundation_bridge_binding_audit_reports_uncovered_xml_catalog_entry) {
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_task_sheet_entry mutated_tasks[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t catalog_count = 0U;
    size_t task_count = 0U;
    size_t bridge_count = 0U;
    size_t diagnostic_count = 0U;
    size_t index = 0U;
    int rewired_tei = 0;
    const hala_text_corpus_catalog_entry *catalog_entries =
        hala_text_corpus_catalog_entries(&catalog_count);
    const hala_text_task_sheet_entry *task_entries =
        hala_text_task_sheet_entries(&task_count);
    const hala_text_external_bridge_plan *bridge_entries =
        hala_text_external_bridge_plans(&bridge_count);

    ASSERT_NOT_NULL(catalog_entries);
    ASSERT_NOT_NULL(task_entries);
    ASSERT_NOT_NULL(bridge_entries);
    ASSERT_TRUE(task_count <= HALA_TEXT_MAX_DIAGNOSTICS);
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(mutated_tasks, 0, sizeof(mutated_tasks));
    memcpy(mutated_tasks,
           task_entries,
           task_count * sizeof(mutated_tasks[0]));

    for (index = 0U; index < task_count; ++index) {
        if (strcmp(mutated_tasks[index].task_id,
                   "task.review.tei.validation.001") == 0) {
            (void) snprintf(mutated_tasks[index].input_corpus_ids,
                            sizeof(mutated_tasks[index].input_corpus_ids),
                            "%s",
                            "corpus.paper.sections.v1");
            rewired_tei = 1;
            break;
        }
    }
    ASSERT_TRUE(rewired_tei);

    ASSERT_TRUE(
        !hala_text_audit_foundation_bridge_bindings(
            catalog_entries,
            catalog_count,
            mutated_tasks,
            task_count,
            bridge_entries,
            bridge_count,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_BRIDGE_TASK_GAP",
            "corpus_id",
            "corpus.tei.metadata.v1"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_BRIDGE_TASK_GAP",
            "matching_bridge_ids",
            "bridge.xml_structure_probe"));
    PASS();
}

TEST(text_capability_commitment_validation_reports_frozen_boundary_drift) {
    hala_text_capability_commitment entry;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t commitment_count = 0U;
    size_t diagnostic_count = 0U;
    const hala_text_capability_commitment* commitments =
        hala_text_capability_commitments(&commitment_count);
    const hala_text_capability_commitment* original =
        hala_text_test__find_capability_commitment(commitments,
                                                   commitment_count,
                                                   "encoding_detection_and_repair");

    ASSERT_NOT_NULL(original);
    memset(&entry, 0, sizeof(entry));
    memset(diagnostics, 0, sizeof(diagnostics));
    entry = *original;
    entry.commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION;

    ASSERT_TRUE(
        !hala_text_validate_capability_commitment(
            &entry,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CAPABILITY_BOUNDARY_DRIFT"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CAPABILITY_BOUNDARY_DRIFT",
            "capability_id",
            "encoding_detection_and_repair"));
    PASS();
}

TEST(text_promotion_milestone_validation_reports_target_stage_drift) {
    hala_text_promotion_milestone entry;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t milestone_count = 0U;
    size_t diagnostic_count = 0U;
    const hala_text_promotion_milestone* milestones =
        hala_text_promotion_milestones(&milestone_count);
    const hala_text_promotion_milestone* original =
        hala_text_test__find_promotion_milestone(milestones,
                                                 milestone_count,
                                                 "promote.rule_lexical_analysis.mainline");

    ASSERT_NOT_NULL(original);
    memset(&entry, 0, sizeof(entry));
    memset(diagnostics, 0, sizeof(diagnostics));
    entry = *original;
    (void) snprintf(entry.target_stage,
                    sizeof(entry.target_stage),
                    "%s",
                    "foundation_freeze");

    ASSERT_TRUE(
        !hala_text_validate_promotion_milestone(
            &entry,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_PROMOTION_TARGET_STAGE_DRIFT"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_PROMOTION_TARGET_STAGE_DRIFT",
            "milestone_id",
            "promote.rule_lexical_analysis.mainline"));
    PASS();
}

TEST(text_capability_commitment_validation_reports_adjacent_native_boundary_drifts) {
    static const struct {
        const char* capability_id;
        int drift_kind;
        const char* replacement;
    } cases[] = {
        { "subword_tokenization_and_benchmarking", 0, NULL },
        { "entity_relation_seeding", 1, "cross_module_coordination" },
        { "inverted_index_and_bm25_alignment", 2, "first_usable_capability" },
        { "pdf_epub_office_bridge_import", 2, "cross_module_coordination" }
    };
    hala_text_capability_commitment entry;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t commitment_count = 0U;
    size_t index = 0U;
    const hala_text_capability_commitment* commitments =
        hala_text_capability_commitments(&commitment_count);

    ASSERT_NOT_NULL(commitments);

    for (index = 0U; index < sizeof(cases) / sizeof(cases[0]); ++index) {
        size_t diagnostic_count = 0U;
        const hala_text_capability_commitment* original =
            hala_text_test__find_capability_commitment(
                commitments,
                commitment_count,
                cases[index].capability_id);

        ASSERT_NOT_NULL(original);
        memset(&entry, 0, sizeof(entry));
        memset(diagnostics, 0, sizeof(diagnostics));
        entry = *original;
        if (cases[index].drift_kind == 0) {
            entry.commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE;
        } else if (cases[index].drift_kind == 1) {
            (void) snprintf(entry.stage,
                            sizeof(entry.stage),
                            "%s",
                            cases[index].replacement);
        } else {
            (void) snprintf(entry.promotion_target,
                            sizeof(entry.promotion_target),
                            "%s",
                            cases[index].replacement);
        }

        ASSERT_TRUE(
            !hala_text_validate_capability_commitment(
                &entry,
                diagnostics,
                &diagnostic_count,
                sizeof(diagnostics) / sizeof(diagnostics[0])));
        ASSERT_TRUE(diagnostic_count > 0U);
        ASSERT_TRUE(
            hala_text_test__has_diag_code(
                diagnostics,
                diagnostic_count,
                "HALA_TEXT_CAPABILITY_BOUNDARY_DRIFT"));
        ASSERT_TRUE(
            hala_text_test__has_diag_context(
                diagnostics,
                diagnostic_count,
                "HALA_TEXT_CAPABILITY_BOUNDARY_DRIFT",
                "capability_id",
                cases[index].capability_id));
    }
    PASS();
}

TEST(text_promotion_milestone_validation_reports_adjacent_native_stage_drifts) {
    static const struct {
        const char* milestone_id;
        int drift_kind;
        const char* replacement;
    } cases[] = {
        { "promote.subword_tokenization_and_benchmarking.mainline", 0, "first_usable_capability" },
        { "promote.entity_relation_seeding.coord", 1, "first_usable_capability" },
        { "promote.inverted_index_and_bm25_alignment.coord", 0, "cross_module_coordination" }
    };
    hala_text_promotion_milestone entry;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t milestone_count = 0U;
    size_t index = 0U;
    const hala_text_promotion_milestone* milestones =
        hala_text_promotion_milestones(&milestone_count);

    ASSERT_NOT_NULL(milestones);

    for (index = 0U; index < sizeof(cases) / sizeof(cases[0]); ++index) {
        size_t diagnostic_count = 0U;
        const hala_text_promotion_milestone* original =
            hala_text_test__find_promotion_milestone(
                milestones,
                milestone_count,
                cases[index].milestone_id);

        ASSERT_NOT_NULL(original);
        memset(&entry, 0, sizeof(entry));
        memset(diagnostics, 0, sizeof(diagnostics));
        entry = *original;
        if (cases[index].drift_kind == 0) {
            (void) snprintf(entry.current_stage,
                            sizeof(entry.current_stage),
                            "%s",
                            cases[index].replacement);
        } else {
            (void) snprintf(entry.target_stage,
                            sizeof(entry.target_stage),
                            "%s",
                            cases[index].replacement);
        }

        ASSERT_TRUE(
            !hala_text_validate_promotion_milestone(
                &entry,
                diagnostics,
                &diagnostic_count,
                sizeof(diagnostics) / sizeof(diagnostics[0])));
        ASSERT_TRUE(diagnostic_count > 0U);
        ASSERT_TRUE(
            hala_text_test__has_diag_code(
                diagnostics,
                diagnostic_count,
                "HALA_TEXT_PROMOTION_TARGET_STAGE_DRIFT"));
        ASSERT_TRUE(
            hala_text_test__has_diag_context(
                diagnostics,
                diagnostic_count,
                "HALA_TEXT_PROMOTION_TARGET_STAGE_DRIFT",
                "milestone_id",
                cases[index].milestone_id));
    }
    PASS();
}

TEST(text_external_bridge_validation_reports_commitment_drift) {
    hala_text_external_bridge_plan entry;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t bridge_count = 0U;
    size_t diagnostic_count = 0U;
    const hala_text_external_bridge_plan* bridges =
        hala_text_external_bridge_plans(&bridge_count);
    const hala_text_external_bridge_plan* original =
        hala_text_test__find_bridge_plan(bridges,
                                         bridge_count,
                                         "bridge.xml_structure_probe");

    ASSERT_NOT_NULL(original);
    memset(&entry, 0, sizeof(entry));
    memset(diagnostics, 0, sizeof(diagnostics));
    entry = *original;
    entry.commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE;

    ASSERT_TRUE(
        !hala_text_validate_external_bridge_plan(
            &entry,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_BRIDGE_COMMITMENT_DRIFT"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_BRIDGE_COMMITMENT_DRIFT",
            "bridge_id",
            "bridge.xml_structure_probe"));
    PASS();
}

TEST(text_external_bridge_validation_reports_missing_fallback_path) {
    hala_text_external_bridge_plan entry;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    size_t bridge_count = 0U;
    size_t diagnostic_count = 0U;
    const hala_text_external_bridge_plan* bridges =
        hala_text_external_bridge_plans(&bridge_count);
    const hala_text_external_bridge_plan* original =
        hala_text_test__find_bridge_plan(bridges,
                                         bridge_count,
                                         "bridge.xml_structure_probe");

    ASSERT_NOT_NULL(original);
    memset(&entry, 0, sizeof(entry));
    memset(diagnostics, 0, sizeof(diagnostics));
    entry = *original;
    entry.fallback_path[0] = '\0';

    ASSERT_TRUE(
        !hala_text_validate_external_bridge_plan(
            &entry,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_BRIDGE_EXIT_PLAN_INCOMPLETE"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_BRIDGE_EXIT_PLAN_INCOMPLETE",
            "missing_fields",
            "fallback_path"));
    PASS();
}

TEST(text_run_acceptance_case_executes_frozen_public_asset) {
    hala_text_file_buffer buffer;
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    hala_text_acceptance_evaluation evaluation;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    char utf8[8192];
    size_t acceptance_case_count = 0;
    size_t diagnostic_count = 0;
    const hala_text_acceptance_case_entry* acceptance_cases =
        hala_text_acceptance_cases(&acceptance_case_count);

    hala_text_file_buffer_init(&buffer);
    memset(&metadata, 0, sizeof(metadata));
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(&evaluation, 0, sizeof(evaluation));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_NOT_NULL(acceptance_cases);
    ASSERT_TRUE(acceptance_case_count >= 1U);
    ASSERT_TRUE(
        hala_text_run_acceptance_case(
            &acceptance_cases[0],
            &buffer,
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8),
            &evaluation,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(evaluation.passed);
    ASSERT_TRUE(strcmp(evaluation.case_id, "txt_research_review_utf8") == 0);
    ASSERT_EQ(metadata.format_kind, HALA_TEXT_FORMAT_TXT);
    ASSERT_TRUE(metadata.record_count == acceptance_cases[0].expected_record_count);
    ASSERT_TRUE(report.codepoint_count >= metadata.codepoint_count);
    ASSERT_TRUE(utf8[0] != '\0');
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_ACCEPTANCE_CASE_PASSED"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_scan_corpus_catalog_entry_detects_metadata_drift) {
    hala_text_file_buffer buffer;
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_corpus_catalog_entry entry;
    char utf8[8192];
    size_t corpus_catalog_count = 0;
    size_t diagnostic_count = 0;
    const hala_text_corpus_catalog_entry* catalog =
        hala_text_corpus_catalog_entries(&corpus_catalog_count);

    ASSERT_NOT_NULL(catalog);
    ASSERT_TRUE(corpus_catalog_count >= 1U);

    hala_text_file_buffer_init(&buffer);
    memset(&metadata, 0, sizeof(metadata));
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(&entry, 0, sizeof(entry));
    memset(utf8, 0, sizeof(utf8));

    entry = catalog[0];
    (void) snprintf(entry.metadata_fields,
                    sizeof(entry.metadata_fields),
                    "%s",
                    "title,language,unexpected_field");

    ASSERT_TRUE(
        hala_text_scan_corpus_catalog_entry(
            &entry,
            &buffer,
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8),
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_METADATA_MISSING"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_METADATA_DRIFT"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_jats_catalog_scan_preserves_frozen_metadata_field_order) {
    static const char* expected_metadata_fields =
        "xml_version,declared_encoding,root_tag,article_type,dtd_version,language_hint,"
        "article_id,journal_title,article_title,unit_declaration,precision_declaration";
    hala_text_file_buffer buffer;
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    char utf8[8192];
    size_t catalog_count = 0;
    const hala_text_corpus_catalog_entry* catalog_entries =
        hala_text_corpus_catalog_entries(&catalog_count);
    const hala_text_corpus_catalog_entry* jats_entry =
        hala_text_test__find_catalog_entry(
            catalog_entries,
            catalog_count,
            "corpus.jats.metadata.v1");

    ASSERT_NOT_NULL(catalog_entries);
    ASSERT_NOT_NULL(jats_entry);

    hala_text_file_buffer_init(&buffer);
    memset(&metadata, 0, sizeof(metadata));
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(strcmp(jats_entry->asset_path, "rsrc/hala-text/corpora/jats_metadata.xml") == 0);
    ASSERT_EQ(jats_entry->format_hint, HALA_TEXT_FORMAT_JATS);
    ASSERT_TRUE(strcmp(jats_entry->metadata_fields, expected_metadata_fields) == 0);
    ASSERT_TRUE(
        hala_text_scan_corpus_catalog_entry(
            jats_entry,
            &buffer,
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8),
            NULL,
            NULL,
            0U));
    ASSERT_EQ(metadata.format_kind, HALA_TEXT_FORMAT_JATS);
    ASSERT_TRUE(strcmp(metadata.metadata_fields, expected_metadata_fields) == 0);
    ASSERT_TRUE(strcmp(metadata.metadata_fields, jats_entry->metadata_fields) == 0);

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_scan_corpus_catalog_entry_detects_metadata_order_drift) {
    hala_text_file_buffer buffer;
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_corpus_catalog_entry entry;
    char utf8[8192];
    size_t catalog_count = 0;
    size_t diagnostic_count = 0;
    const hala_text_corpus_catalog_entry* catalog_entries =
        hala_text_corpus_catalog_entries(&catalog_count);
    const hala_text_corpus_catalog_entry* jats_entry =
        hala_text_test__find_catalog_entry(
            catalog_entries,
            catalog_count,
            "corpus.jats.metadata.v1");

    ASSERT_NOT_NULL(catalog_entries);
    ASSERT_NOT_NULL(jats_entry);

    hala_text_file_buffer_init(&buffer);
    memset(&metadata, 0, sizeof(metadata));
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(&entry, 0, sizeof(entry));
    memset(utf8, 0, sizeof(utf8));

    entry = *jats_entry;
    (void) snprintf(entry.metadata_fields,
                    sizeof(entry.metadata_fields),
                    "%s",
                    "xml_version,declared_encoding,root_tag,article_type,dtd_version,language_hint,"
                    "article_title,article_id,journal_title,unit_declaration,precision_declaration");

    ASSERT_TRUE(
        hala_text_scan_corpus_catalog_entry(
            &entry,
            &buffer,
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8),
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(strcmp(metadata.metadata_fields, jats_entry->metadata_fields) == 0);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_METADATA_ORDER_DRIFT"));
    ASSERT_TRUE(
        !hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_METADATA_MISSING"));
    ASSERT_TRUE(
        !hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_CATALOG_METADATA_DRIFT"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_rule_lexical_trace_utf8_emits_stable_token_inventory) {
    const char* utf8_text = "Alpha 42,\nBeta";
    hala_text_lexical_token tokens[8];
    hala_text_lexical_trace trace;
    size_t token_count = 0;

    memset(tokens, 0, sizeof(tokens));
    memset(&trace, 0, sizeof(trace));

    ASSERT_TRUE(
        hala_text_rule_lexical_trace_utf8(
            utf8_text,
            "doc.lexical",
            tokens,
            &token_count,
            sizeof(tokens) / sizeof(tokens[0]),
            &trace));
    ASSERT_TRUE(token_count == 6U);
    ASSERT_TRUE(trace.token_count == 6U);
    ASSERT_TRUE(trace.word_count == 2U);
    ASSERT_TRUE(trace.number_count == 1U);
    ASSERT_TRUE(trace.punctuation_count == 1U);
    ASSERT_TRUE(trace.symbol_count == 0U);
    ASSERT_TRUE(trace.separator_count == 2U);
    ASSERT_TRUE(trace.line_count == 2U);
    ASSERT_TRUE(strcmp(trace.trace_id, "doc.lexical.lexical_trace") == 0);
    ASSERT_TRUE(strcmp(trace.benchmark_label, "stable_rule_chain_and_trace") == 0);
    ASSERT_TRUE(strcmp(trace.promotion_target, "first_usable_capability") == 0);
    ASSERT_TRUE(strcmp(tokens[0].surface, "Alpha") == 0);
    ASSERT_EQ(tokens[2].kind, HALA_TEXT_LEXICAL_TOKEN_NUMBER);
    ASSERT_TRUE(strcmp(tokens[2].surface, "42") == 0);
    ASSERT_TRUE(tokens[5].line == 2U);
    ASSERT_TRUE(tokens[5].column == 1U);
    ASSERT_TRUE(strstr(trace.rules_seen, "word.ascii") != NULL);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            trace.diagnostics,
            trace.diagnostics_count,
            "HALA_TEXT_LEXICAL_TRACE_READY"));
    PASS();
}

TEST(text_subword_tokenize_utf8_uses_frozen_vocabulary) {
    const char* utf8_text = "Okapi BM25 repair";
    hala_text_subword_piece pieces[8];
    hala_text_subword_tokenization tokenization;
    size_t piece_count = 0;

    memset(pieces, 0, sizeof(pieces));
    memset(&tokenization, 0, sizeof(tokenization));

    ASSERT_TRUE(
        hala_text_subword_tokenize_utf8(
            utf8_text,
            "doc.subword.vocab",
            pieces,
            &piece_count,
            sizeof(pieces) / sizeof(pieces[0]),
            &tokenization));
    ASSERT_TRUE(piece_count == 3U);
    ASSERT_TRUE(tokenization.eligible_token_count == 3U);
    ASSERT_TRUE(tokenization.whole_token_count == 3U);
    ASSERT_TRUE(tokenization.split_token_count == 0U);
    ASSERT_TRUE(tokenization.fallback_token_count == 0U);
    ASSERT_TRUE(tokenization.vocabulary_size >= 20U);
    ASSERT_TRUE(hala_text_test__near_double(tokenization.coverage_ratio, 1.0));
    ASSERT_TRUE(hala_text_test__near_double(tokenization.mean_subwords_per_token, 1.0));
    ASSERT_TRUE(strcmp(tokenization.benchmark_label, "stable_subword_chain_and_coverage") == 0);
    ASSERT_TRUE(strcmp(tokenization.promotion_target, "first_usable_capability") == 0);
    ASSERT_TRUE(strcmp(pieces[0].surface, "Okapi") == 0);
    ASSERT_TRUE(strcmp(pieces[1].surface, "BM25") == 0);
    ASSERT_EQ(pieces[1].kind, HALA_TEXT_SUBWORD_PIECE_WHOLE);
    ASSERT_TRUE(strstr(tokenization.rules_seen, "subword.whole") != NULL);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            tokenization.diagnostics,
            tokenization.diagnostics_count,
            "HALA_TEXT_SUBWORD_READY"));
    PASS();
}

TEST(text_subword_tokenize_utf8_reports_fallback_and_number_coverage) {
    const char* utf8_text = "Qxz 2048";
    hala_text_subword_piece pieces[8];
    hala_text_subword_tokenization tokenization;
    size_t piece_count = 0;

    memset(pieces, 0, sizeof(pieces));
    memset(&tokenization, 0, sizeof(tokenization));

    ASSERT_TRUE(
        hala_text_subword_tokenize_utf8(
            utf8_text,
            "doc.subword.fallback",
            pieces,
            &piece_count,
            sizeof(pieces) / sizeof(pieces[0]),
            &tokenization));
    ASSERT_TRUE(piece_count == 4U);
    ASSERT_TRUE(tokenization.eligible_token_count == 2U);
    ASSERT_TRUE(tokenization.whole_token_count == 1U);
    ASSERT_TRUE(tokenization.split_token_count == 1U);
    ASSERT_TRUE(tokenization.fallback_token_count == 1U);
    ASSERT_TRUE(hala_text_test__near_double(tokenization.coverage_ratio, 0.5));
    ASSERT_TRUE(strcmp(pieces[0].surface, "Q") == 0);
    ASSERT_EQ(pieces[0].kind, HALA_TEXT_SUBWORD_PIECE_FALLBACK);
    ASSERT_EQ(pieces[3].kind, HALA_TEXT_SUBWORD_PIECE_NUMBER);
    ASSERT_TRUE(strstr(tokenization.rules_seen, "subword.codepoint_fallback") != NULL);
    ASSERT_TRUE(strstr(tokenization.rules_seen, "subword.number") != NULL);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            tokenization.diagnostics,
            tokenization.diagnostics_count,
            "HALA_TEXT_SUBWORD_FALLBACK_USED"));
    PASS();
}

TEST(text_subword_tokenization_flows_through_shared_memory_stats) {
    hala_text_subword_piece pieces[8];
    hala_text_subword_tokenization tokenization;
    hala_mem_stats_t before;
    hala_mem_stats_t after;
    size_t piece_count = 0;

    memset(pieces, 0, sizeof(pieces));
    memset(&tokenization, 0, sizeof(tokenization));

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_TRUE(
        hala_text_subword_tokenize_utf8(
            "Qxz 2048",
            "doc.subword.memory",
            pieces,
            &piece_count,
            sizeof(pieces) / sizeof(pieces[0]),
            &tokenization));
    ASSERT_TRUE(piece_count == 4U);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.alloc_count > before.alloc_count);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes > 0);
    ASSERT_TRUE(after.peak_bytes >= after.bytes_allocated);
    PASS();
}

TEST(text_subword_tokenize_acceptance_asset_runs_end_to_end) {
    hala_text_file_buffer buffer;
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    hala_text_subword_piece pieces[512];
    hala_text_subword_tokenization tokenization;
    char utf8[8192];
    size_t acceptance_case_count = 0;
    size_t piece_count = 0;
    const hala_text_acceptance_case_entry* acceptance_cases =
        hala_text_acceptance_cases(&acceptance_case_count);

    ASSERT_NOT_NULL(acceptance_cases);
    ASSERT_TRUE(acceptance_case_count >= 1U);

    hala_text_file_buffer_init(&buffer);
    memset(&metadata, 0, sizeof(metadata));
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(pieces, 0, sizeof(pieces));
    memset(&tokenization, 0, sizeof(tokenization));
    memset(utf8, 0, sizeof(utf8));

    ASSERT_TRUE(
        hala_text_scan_document_file(
            acceptance_cases[0].asset_path,
            "doc.subword.asset",
            &buffer,
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8),
            NULL,
            NULL,
            0U));
    ASSERT_TRUE(
        hala_text_subword_tokenize_utf8(
            utf8,
            metadata.document_id,
            pieces,
            &piece_count,
            sizeof(pieces) / sizeof(pieces[0]),
            &tokenization));
    ASSERT_TRUE(piece_count > 0U);
    ASSERT_TRUE(tokenization.vocabulary_size >= 20U);
    ASSERT_TRUE(tokenization.eligible_token_count > 0U);
    ASSERT_TRUE(tokenization.subword_count == piece_count);
    ASSERT_TRUE(strcmp(tokenization.document_id, "doc.subword.asset") == 0);
    ASSERT_TRUE(strcmp(tokenization.workflow_lane, "terminology_and_structure_parsing") == 0);
    ASSERT_TRUE(strcmp(tokenization.vocabulary_source, "frozen_task_and_term_seed") == 0);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            tokenization.diagnostics,
            tokenization.diagnostics_count,
            "HALA_TEXT_SUBWORD_READY"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_bm25_alignment_ranks_documents_and_emits_postings) {
    const hala_text_retrieval_document_input documents[] = {
        {
            "doc.review",
            "memory://review",
            "semantic_modeling_and_knowledge_extraction",
            "BM25 retrieval ranking improves metadata search for citation review."
        },
        {
            "doc.metadata",
            "memory://metadata",
            "semantic_modeling_and_knowledge_extraction",
            "Metadata pipelines normalize article records before search export."
        },
        {
            "doc.glossary",
            "memory://glossary",
            "terminology_and_structure_parsing",
            "Alias governance and glossary review keep terminology stable."
        }
    };
    hala_text_inverted_index_term terms[32];
    hala_text_inverted_index_posting postings[64];
    hala_text_bm25_hit hits[8];
    hala_text_bm25_alignment alignment;
    size_t term_count = 0;
    size_t posting_count = 0;
    size_t hit_count = 0;

    memset(terms, 0, sizeof(terms));
    memset(postings, 0, sizeof(postings));
    memset(hits, 0, sizeof(hits));
    memset(&alignment, 0, sizeof(alignment));

    ASSERT_TRUE(
        hala_text_align_bm25_query_utf8(
            documents,
            sizeof(documents) / sizeof(documents[0]),
            "BM25 metadata retrieval",
            terms,
            &term_count,
            sizeof(terms) / sizeof(terms[0]),
            postings,
            &posting_count,
            sizeof(postings) / sizeof(postings[0]),
            hits,
            &hit_count,
            sizeof(hits) / sizeof(hits[0]),
            &alignment));
    ASSERT_TRUE(alignment.document_count == 3U);
    ASSERT_TRUE(alignment.query_term_count == 3U);
    ASSERT_TRUE(alignment.vocabulary_size == term_count);
    ASSERT_TRUE(alignment.posting_count == posting_count);
    ASSERT_TRUE(alignment.matched_document_count == 2U);
    ASSERT_TRUE(strcmp(alignment.benchmark_label, "stable_inverted_index_and_bm25_alignment") == 0);
    ASSERT_TRUE(strcmp(alignment.promotion_target, "cross_module_coordination") == 0);
    ASSERT_TRUE(hit_count == 2U);
    ASSERT_TRUE(strcmp(hits[0].document_id, "doc.review") == 0);
    ASSERT_TRUE(hits[0].matched_query_term_count == 3U);
    ASSERT_TRUE(hits[0].score > hits[1].score);
    ASSERT_TRUE(strcmp(postings[0].document_id, "doc.review") == 0);
    ASSERT_TRUE(strcmp(terms[0].term, "bm25") == 0);
    ASSERT_TRUE(strstr(alignment.rules_seen, "word.ascii") != NULL);
    ASSERT_TRUE(strstr(alignment.rules_seen, "bm25.idf") != NULL);
    ASSERT_TRUE(strstr(alignment.rules_seen, "bm25.score") != NULL);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            alignment.diagnostics,
            alignment.diagnostics_count,
            "HALA_TEXT_BM25_MIXED_WORKFLOW_LANES"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            alignment.diagnostics,
            alignment.diagnostics_count,
            "HALA_TEXT_BM25_READY"));
    PASS();
}

TEST(text_bm25_alignment_scans_frozen_assets_end_to_end) {
    hala_text_file_buffer buffer;
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    hala_text_bm25_hit hits[8];
    hala_text_bm25_alignment alignment;
    char review_utf8[16384];
    char enterprise_utf8[16384];
    char sections_utf8[16384];
    size_t catalog_count = 0;
    size_t hit_count = 0;
    const hala_text_corpus_catalog_entry* catalog_entries =
        hala_text_corpus_catalog_entries(&catalog_count);
    const hala_text_corpus_catalog_entry* review_entry =
        hala_text_test__find_catalog_entry(
            catalog_entries,
            catalog_count,
            "corpus.research.review.v1");
    const hala_text_corpus_catalog_entry* enterprise_entry =
        hala_text_test__find_catalog_entry(
            catalog_entries,
            catalog_count,
            "corpus.enterprise.kb.v1");
    const hala_text_corpus_catalog_entry* sections_entry =
        hala_text_test__find_catalog_entry(
            catalog_entries,
            catalog_count,
            "corpus.paper.sections.v1");
    hala_text_retrieval_document_input documents[3];

    ASSERT_NOT_NULL(catalog_entries);
    ASSERT_NOT_NULL(review_entry);
    ASSERT_NOT_NULL(enterprise_entry);
    ASSERT_NOT_NULL(sections_entry);

    hala_text_file_buffer_init(&buffer);
    memset(&metadata, 0, sizeof(metadata));
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(hits, 0, sizeof(hits));
    memset(&alignment, 0, sizeof(alignment));
    memset(review_utf8, 0, sizeof(review_utf8));
    memset(enterprise_utf8, 0, sizeof(enterprise_utf8));
    memset(sections_utf8, 0, sizeof(sections_utf8));
    memset(documents, 0, sizeof(documents));

    ASSERT_TRUE(
        hala_text_scan_corpus_catalog_entry(
            review_entry,
            &buffer,
            &metadata,
            &probe,
            &report,
            review_utf8,
            sizeof(review_utf8),
            NULL,
            NULL,
            0U));
    ASSERT_TRUE(
        hala_text_scan_corpus_catalog_entry(
            enterprise_entry,
            &buffer,
            &metadata,
            &probe,
            &report,
            enterprise_utf8,
            sizeof(enterprise_utf8),
            NULL,
            NULL,
            0U));
    ASSERT_TRUE(
        hala_text_scan_corpus_catalog_entry(
            sections_entry,
            &buffer,
            &metadata,
            &probe,
            &report,
            sections_utf8,
            sizeof(sections_utf8),
            NULL,
            NULL,
            0U));

    documents[0].document_id = review_entry->corpus_id;
    documents[0].asset_path = review_entry->asset_path;
    documents[0].workflow_lane = review_entry->workflow_id;
    documents[0].utf8_text = review_utf8;
    documents[1].document_id = enterprise_entry->corpus_id;
    documents[1].asset_path = enterprise_entry->asset_path;
    documents[1].workflow_lane = enterprise_entry->workflow_id;
    documents[1].utf8_text = enterprise_utf8;
    documents[2].document_id = sections_entry->corpus_id;
    documents[2].asset_path = sections_entry->asset_path;
    documents[2].workflow_lane = sections_entry->workflow_id;
    documents[2].utf8_text = sections_utf8;

    ASSERT_TRUE(
        hala_text_align_bm25_query_utf8(
            documents,
            sizeof(documents) / sizeof(documents[0]),
            "citation retrieval",
            NULL,
            NULL,
            0U,
            NULL,
            NULL,
            0U,
            hits,
            &hit_count,
            sizeof(hits) / sizeof(hits[0]),
            &alignment));
    ASSERT_TRUE(alignment.document_count == 3U);
    ASSERT_TRUE(alignment.query_term_count == 2U);
    ASSERT_TRUE(strcmp(alignment.workflow_lane, "text_intake_and_encoding_governance") == 0);
    ASSERT_TRUE(hit_count >= 1U);
    ASSERT_TRUE(alignment.matched_document_count == hit_count);
    ASSERT_TRUE(strcmp(hits[0].document_id, "corpus.research.review.v1") == 0);
    ASSERT_TRUE(hits[0].matched_query_term_count == 2U);
    ASSERT_TRUE(hits[0].score > 0.0);
    ASSERT_TRUE(strstr(alignment.indexed_document_ids, "corpus.paper.sections.v1") != NULL);
    ASSERT_TRUE(strstr(alignment.query_terms, "citation") != NULL);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            alignment.diagnostics,
            alignment.diagnostics_count,
            "HALA_TEXT_BM25_READY"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_bm25_alignment_flows_through_shared_memory_stats) {
    const hala_text_retrieval_document_input documents[] = {
        {
            "doc.review",
            "memory://review",
            "semantic_modeling_and_knowledge_extraction",
            "BM25 retrieval ranking improves metadata search for citation review."
        },
        {
            "doc.metadata",
            "memory://metadata",
            "semantic_modeling_and_knowledge_extraction",
            "Metadata pipelines normalize article records before search export."
        },
        {
            "doc.glossary",
            "memory://glossary",
            "terminology_and_structure_parsing",
            "Alias governance and glossary review keep terminology stable."
        }
    };
    hala_text_inverted_index_term terms[32];
    hala_text_inverted_index_posting postings[64];
    hala_text_bm25_hit hits[8];
    hala_text_bm25_alignment alignment;
    hala_mem_stats_t before;
    hala_mem_stats_t after;
    size_t term_count = 0;
    size_t posting_count = 0;
    size_t hit_count = 0;

    memset(terms, 0, sizeof(terms));
    memset(postings, 0, sizeof(postings));
    memset(hits, 0, sizeof(hits));
    memset(&alignment, 0, sizeof(alignment));

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_TRUE(
        hala_text_align_bm25_query_utf8(
            documents,
            sizeof(documents) / sizeof(documents[0]),
            "BM25 metadata retrieval",
            terms,
            &term_count,
            sizeof(terms) / sizeof(terms[0]),
            postings,
            &posting_count,
            sizeof(postings) / sizeof(postings[0]),
            hits,
            &hit_count,
            sizeof(hits) / sizeof(hits[0]),
            &alignment));
    ASSERT_TRUE(hit_count == 2U);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.alloc_count > before.alloc_count);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes > 0);
    ASSERT_TRUE(after.peak_bytes >= after.bytes_allocated);
    PASS();
}

TEST(text_relation_seeding_reproduces_review_connector_sample) {
    hala_text_relation_seed_entity entities[4];
    hala_text_relation_seed relations[2];
    hala_text_relation_seeding seeding;
    size_t sample_count = 0;
    size_t entity_count = 0;
    size_t relation_count = 0;
    const hala_text_entity_relation_sample* samples =
        hala_text_entity_relation_samples(&sample_count);
    const hala_text_entity_relation_sample* sample =
        hala_text_test__find_relation_sample(
            samples,
            sample_count,
            "sample.review.001");

    ASSERT_NOT_NULL(sample);

    memset(entities, 0, sizeof(entities));
    memset(relations, 0, sizeof(relations));
    memset(&seeding, 0, sizeof(seeding));

    ASSERT_TRUE(
        hala_text_seed_entity_relations_utf8(
            sample->sample_text,
            sample->sample_id,
            entities,
            &entity_count,
            sizeof(entities) / sizeof(entities[0]),
            relations,
            &relation_count,
            sizeof(relations) / sizeof(relations[0]),
            &seeding));
    ASSERT_TRUE(entity_count == 2U);
    ASSERT_TRUE(relation_count == 1U);
    ASSERT_TRUE(strcmp(entities[0].term_id, sample->head_term_id) == 0);
    ASSERT_TRUE(strcmp(entities[1].term_id, sample->tail_term_id) == 0);
    ASSERT_TRUE(strcmp(relations[0].relation_type, sample->relation_type) == 0);
    ASSERT_TRUE(strcmp(relations[0].evidence_text, sample->evidence_text) == 0);
    ASSERT_TRUE(strcmp(seeding.document_id, "sample.review.001") == 0);
    ASSERT_TRUE(strcmp(seeding.benchmark_label, "stable_relation_seed_and_connector_trace") == 0);
    ASSERT_TRUE(strcmp(seeding.promotion_target, "cross_module_coordination") == 0);
    ASSERT_TRUE(strstr(seeding.matched_term_ids, "term.bm25") != NULL);
    ASSERT_TRUE(strstr(seeding.rules_seen, "entity.canonical_name") != NULL);
    ASSERT_TRUE(strstr(seeding.rules_seen, "relation.supports_after") != NULL);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            seeding.diagnostics,
            seeding.diagnostics_count,
            "HALA_TEXT_RELATION_SEED_READY"));
    PASS();
}

TEST(text_relation_seeding_handles_multi_token_primary_alias_sample) {
    hala_text_relation_seed_entity entities[4];
    hala_text_relation_seed relations[2];
    hala_text_relation_seeding seeding;
    size_t sample_count = 0;
    size_t entity_count = 0;
    size_t relation_count = 0;
    const hala_text_entity_relation_sample* samples =
        hala_text_entity_relation_samples(&sample_count);
    const hala_text_entity_relation_sample* sample =
        hala_text_test__find_relation_sample(
            samples,
            sample_count,
            "sample.enterprise.001");

    ASSERT_NOT_NULL(sample);

    memset(entities, 0, sizeof(entities));
    memset(relations, 0, sizeof(relations));
    memset(&seeding, 0, sizeof(seeding));

    ASSERT_TRUE(
        hala_text_seed_entity_relations_utf8(
            sample->sample_text,
            sample->sample_id,
            entities,
            &entity_count,
            sizeof(entities) / sizeof(entities[0]),
            relations,
            &relation_count,
            sizeof(relations) / sizeof(relations[0]),
            &seeding));
    ASSERT_TRUE(entity_count == 2U);
    ASSERT_TRUE(relation_count == 1U);
    ASSERT_TRUE(strcmp(entities[0].term_id, "term.entity_relation_sample_set") == 0);
    ASSERT_TRUE(strcmp(entities[0].surface, "relation seed set") == 0);
    ASSERT_TRUE(strcmp(entities[0].rule_id, "entity.primary_alias") == 0);
    ASSERT_TRUE(strcmp(entities[1].term_id, "term.bm25") == 0);
    ASSERT_TRUE(strcmp(relations[0].relation_type, "links") == 0);
    ASSERT_TRUE(strcmp(relations[0].evidence_text, "links") == 0);
    ASSERT_TRUE(strstr(seeding.matched_term_ids, "term.entity_relation_sample_set") != NULL);
    ASSERT_TRUE(seeding.glossary_coverage_ratio > 0.25);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            seeding.diagnostics,
            seeding.diagnostics_count,
            "HALA_TEXT_RELATION_SEED_READY"));
    PASS();
}

TEST(text_relation_seeding_matches_multi_token_canonical_name_sample) {
    hala_text_relation_seed_entity entities[4];
    hala_text_relation_seed relations[2];
    hala_text_relation_seeding seeding;
    size_t sample_count = 0;
    size_t entity_count = 0;
    size_t relation_count = 0;
    const hala_text_entity_relation_sample* samples =
        hala_text_entity_relation_samples(&sample_count);
    const hala_text_entity_relation_sample* sample =
        hala_text_test__find_relation_sample(
            samples,
            sample_count,
            "sample.tei.001");

    ASSERT_NOT_NULL(sample);

    memset(entities, 0, sizeof(entities));
    memset(relations, 0, sizeof(relations));
    memset(&seeding, 0, sizeof(seeding));

    ASSERT_TRUE(
        hala_text_seed_entity_relations_utf8(
            sample->sample_text,
            sample->sample_id,
            entities,
            &entity_count,
            sizeof(entities) / sizeof(entities[0]),
            relations,
            &relation_count,
            sizeof(relations) / sizeof(relations[0]),
            &seeding));
    ASSERT_TRUE(entity_count == 2U);
    ASSERT_TRUE(relation_count == 1U);
    ASSERT_TRUE(strcmp(entities[0].term_id, sample->head_term_id) == 0);
    ASSERT_TRUE(strcmp(entities[1].term_id, sample->tail_term_id) == 0);
    ASSERT_TRUE(strcmp(entities[1].surface, "text intake report") == 0);
    ASSERT_TRUE(strcmp(entities[1].rule_id, "entity.canonical_name") == 0);
    ASSERT_TRUE(strcmp(relations[0].relation_type, "feeds") == 0);
    ASSERT_TRUE(strcmp(relations[0].evidence_text, "declaration capture feeds the") == 0);
    ASSERT_TRUE(seeding.connector_relation_count == 1U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            seeding.diagnostics,
            seeding.diagnostics_count,
            "HALA_TEXT_RELATION_SEED_READY"));
    PASS();
}

TEST(text_scan_and_relation_seeding_flow_through_shared_memory_stats) {
    hala_text_file_buffer buffer;
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report report;
    hala_text_relation_seed_entity entities[4];
    hala_text_relation_seed relations[2];
    hala_text_relation_seeding seeding;
    hala_mem_stats_t before;
    hala_mem_stats_t after_scan;
    hala_mem_stats_t after_reset;
    hala_mem_stats_t after_relation;
    char utf8[16384];
    size_t catalog_count = 0;
    size_t sample_count = 0;
    size_t entity_count = 0;
    size_t relation_count = 0;
    const hala_text_corpus_catalog_entry* catalog_entries =
        hala_text_corpus_catalog_entries(&catalog_count);
    const hala_text_corpus_catalog_entry* review_entry =
        hala_text_test__find_catalog_entry(
            catalog_entries,
            catalog_count,
            "corpus.research.review.v1");
    const hala_text_entity_relation_sample* samples =
        hala_text_entity_relation_samples(&sample_count);
    const hala_text_entity_relation_sample* sample =
        hala_text_test__find_relation_sample(
            samples,
            sample_count,
            "sample.review.001");

    ASSERT_NOT_NULL(review_entry);
    ASSERT_NOT_NULL(sample);

    hala_text_file_buffer_init(&buffer);
    memset(&metadata, 0, sizeof(metadata));
    memset(&probe, 0, sizeof(probe));
    memset(&report, 0, sizeof(report));
    memset(entities, 0, sizeof(entities));
    memset(relations, 0, sizeof(relations));
    memset(&seeding, 0, sizeof(seeding));
    memset(utf8, 0, sizeof(utf8));

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_TRUE(
        hala_text_scan_corpus_catalog_entry(
            review_entry,
            &buffer,
            &metadata,
            &probe,
            &report,
            utf8,
            sizeof(utf8),
            NULL,
            NULL,
            0U));
    after_scan = hala_mem_get_stats();
    ASSERT_TRUE(after_scan.alloc_count > before.alloc_count);
    ASSERT_TRUE(after_scan.bytes_allocated > 0);
    ASSERT_TRUE(after_scan.peak_bytes >= after_scan.bytes_allocated);

    hala_text_file_buffer_reset(&buffer);
    after_reset = hala_mem_get_stats();
    ASSERT_EQ_I64(after_reset.bytes_allocated, 0);
    ASSERT_TRUE(after_reset.free_count > before.free_count);

    ASSERT_TRUE(
        hala_text_seed_entity_relations_utf8(
            sample->sample_text,
            sample->sample_id,
            entities,
            &entity_count,
            sizeof(entities) / sizeof(entities[0]),
            relations,
            &relation_count,
            sizeof(relations) / sizeof(relations[0]),
            &seeding));
    ASSERT_TRUE(entity_count == 2U);
    ASSERT_TRUE(relation_count == 1U);

    after_relation = hala_mem_get_stats();
    ASSERT_EQ_I64(after_relation.bytes_allocated, 0);
    ASSERT_TRUE(after_relation.alloc_count > after_reset.alloc_count);
    ASSERT_TRUE(after_relation.free_count > after_reset.free_count);
    ASSERT_TRUE(after_relation.peak_bytes > 0);
    ASSERT_TRUE(after_relation.peak_bytes >= after_relation.bytes_allocated);
    PASS();
}

TEST(text_acceptance_suite_packet_subset_passes) {
    hala_text_acceptance_evaluation case_reports[8];
    hala_text_acceptance_suite_evaluation evaluation;
    const hala_text_acceptance_gate_report* first_gate = NULL;
    const hala_text_acceptance_gate_report* last_gate = NULL;
    size_t case_report_count = 0;

    memset(case_reports, 0, sizeof(case_reports));
    memset(&evaluation, 0, sizeof(evaluation));

    ASSERT_TRUE(
        hala_text_evaluate_acceptance_suite(
            1,
            NULL,
            case_reports,
            &case_report_count,
            sizeof(case_reports) / sizeof(case_reports[0]),
            &evaluation));
    first_gate = &evaluation.gate_reports[0];
    last_gate = &evaluation.gate_reports[evaluation.gate_report_count - 1U];
    ASSERT_TRUE(evaluation.public_only);
    ASSERT_TRUE(evaluation.passed);
    ASSERT_TRUE(evaluation.selected_case_count == 4U);
    ASSERT_TRUE(evaluation.selected_gate_count == 9U);
    ASSERT_TRUE(evaluation.gate_report_count == 9U);
    ASSERT_TRUE(evaluation.passed_case_count == 4U);
    ASSERT_TRUE(evaluation.failing_gate_count == 0U);
    ASSERT_TRUE(case_report_count == 4U);
    ASSERT_TRUE(evaluation.selected_gate_count == evaluation.gate_report_count);
    ASSERT_TRUE(evaluation.failing_gate_ids[0] == '\0');
    ASSERT_TRUE(hala_text_test__near_double(evaluation.public_case_pass_ratio, 1.0));
    ASSERT_TRUE(hala_text_test__near_double(evaluation.public_encoding_variant_count, 4.0));
    ASSERT_TRUE(evaluation.max_control_code_residue == 0U);
    ASSERT_TRUE(strcmp(first_gate->gate_id, "gate.text.public_case_pass_ratio") == 0);
    ASSERT_TRUE(first_gate->passed);
    ASSERT_TRUE(strcmp(first_gate->comparator, ">=") == 0);
    ASSERT_TRUE(hala_text_test__near_double(first_gate->threshold, 1.0));
    ASSERT_TRUE(hala_text_test__near_double(first_gate->measured_value,
                                            evaluation.public_case_pass_ratio));
    ASSERT_TRUE(strstr(first_gate->evidence_assets, "research_review_utf8.txt") != NULL);
    ASSERT_TRUE(strstr(first_gate->evidence_assets, "paper_sections_utf16.jsonl") != NULL);
    ASSERT_TRUE(strcmp(last_gate->gate_id, "gate.text.metadata_overhead") == 0);
    ASSERT_TRUE(last_gate->passed);
    ASSERT_TRUE(strcmp(last_gate->comparator, "<=") == 0);
    ASSERT_TRUE(hala_text_test__near_double(last_gate->threshold, 0.2));
    ASSERT_TRUE(hala_text_test__near_double(last_gate->measured_value,
                                            evaluation.max_metadata_overhead_ratio));
    ASSERT_TRUE(strstr(last_gate->evidence_assets, "enterprise_kb_cp1252.csv") != NULL);
    ASSERT_TRUE(strcmp(case_reports[0].case_id, "txt_research_review_utf8") == 0);
    ASSERT_TRUE(strcmp(case_reports[3].case_id, "jsonl_paper_sections_utf16_stream") == 0);
    ASSERT_TRUE(evaluation.diagnostics_count > 0U);
    PASS();
}

TEST(text_acceptance_suite_full_metrics_cover_internal_cases) {
    hala_text_file_buffer buffer;
    hala_text_acceptance_evaluation case_reports[8];
    hala_text_acceptance_suite_evaluation evaluation;
    const hala_text_acceptance_gate_report* first_gate = NULL;
    const hala_text_acceptance_gate_report* encoding_gate = NULL;
    const hala_text_acceptance_gate_report* last_gate = NULL;
    size_t case_report_count = 0;

    hala_text_file_buffer_init(&buffer);
    memset(case_reports, 0, sizeof(case_reports));
    memset(&evaluation, 0, sizeof(evaluation));

    ASSERT_TRUE(
        hala_text_evaluate_acceptance_suite(
            0,
            &buffer,
            case_reports,
            &case_report_count,
            sizeof(case_reports) / sizeof(case_reports[0]),
            &evaluation));
    first_gate = &evaluation.gate_reports[0];
    encoding_gate = &evaluation.gate_reports[1];
    last_gate = &evaluation.gate_reports[evaluation.gate_report_count - 1U];
    ASSERT_TRUE(!evaluation.public_only);
    ASSERT_TRUE(evaluation.passed);
    ASSERT_TRUE(evaluation.selected_case_count == 8U);
    ASSERT_TRUE(evaluation.selected_gate_count == 10U);
    ASSERT_TRUE(evaluation.gate_report_count == 10U);
    ASSERT_TRUE(evaluation.passed_case_count == 8U);
    ASSERT_TRUE(evaluation.failing_gate_count == 0U);
    ASSERT_TRUE(case_report_count == 8U);
    ASSERT_TRUE(evaluation.selected_gate_count == evaluation.gate_report_count);
    ASSERT_TRUE(evaluation.failing_gate_ids[0] == '\0');
    ASSERT_TRUE(hala_text_test__near_double(evaluation.term_alias_field_completion, 1.0));
    ASSERT_TRUE(hala_text_test__near_double(evaluation.relation_sample_field_completion, 1.0));
    ASSERT_TRUE(hala_text_test__near_double(evaluation.task_sheet_field_completion, 1.0));
    ASSERT_TRUE(hala_text_test__near_double(evaluation.lexical_trace_field_completion, 1.0));
    ASSERT_TRUE(strcmp(first_gate->gate_id, "gate.text.public_case_pass_ratio") == 0);
    ASSERT_TRUE(first_gate->passed);
    ASSERT_TRUE(strcmp(first_gate->comparator, ">=") == 0);
    ASSERT_TRUE(hala_text_test__near_double(first_gate->threshold, 1.0));
    ASSERT_TRUE(hala_text_test__near_double(first_gate->measured_value,
                                            evaluation.public_case_pass_ratio));
    ASSERT_TRUE(strstr(first_gate->evidence_assets, "research_review_utf8.txt") != NULL);
    ASSERT_TRUE(strcmp(encoding_gate->gate_id, "gate.text.public_encoding_variants") == 0);
    ASSERT_TRUE(encoding_gate->passed);
    ASSERT_TRUE(strcmp(encoding_gate->comparator, ">=") == 0);
    ASSERT_TRUE(hala_text_test__near_double(encoding_gate->threshold, 4.0));
    ASSERT_TRUE(hala_text_test__near_double(encoding_gate->measured_value,
                                            evaluation.public_encoding_variant_count));
    ASSERT_TRUE(strstr(encoding_gate->evidence_assets, "paper_sections_utf16.jsonl") != NULL);
    ASSERT_TRUE(strcmp(last_gate->gate_id, "gate.text.metadata_overhead") == 0);
    ASSERT_TRUE(last_gate->passed);
    ASSERT_TRUE(strcmp(last_gate->comparator, "<=") == 0);
    ASSERT_TRUE(hala_text_test__near_double(last_gate->threshold, 0.2));
    ASSERT_TRUE(hala_text_test__near_double(last_gate->measured_value,
                                            evaluation.max_metadata_overhead_ratio));
    ASSERT_TRUE(strstr(last_gate->evidence_assets, "enterprise_kb_cp1252.csv") != NULL);
    ASSERT_TRUE(strcmp(case_reports[6].case_id, "xml_jats_metadata_probe") == 0);
    ASSERT_TRUE(strcmp(case_reports[7].case_id, "xml_tei_metadata_probe") == 0);
    ASSERT_TRUE(evaluation.diagnostics_count > 0U);

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_workspace_return_path_audit_reports_target_contract_drift) {
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_formal_asset_return_path mutated_paths[8];
    size_t return_path_count = 0U;
    size_t diagnostic_count = 0U;
    size_t index = 0U;
    int mutated = 0;
    const hala_text_formal_asset_return_path *return_paths =
        hala_text_formal_asset_return_paths(&return_path_count);

    ASSERT_NOT_NULL(return_paths);
    ASSERT_TRUE(return_path_count <= sizeof(mutated_paths) / sizeof(mutated_paths[0]));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(mutated_paths, 0, sizeof(mutated_paths));
    memcpy(mutated_paths,
           return_paths,
           return_path_count * sizeof(mutated_paths[0]));

    for (index = 0U; index < return_path_count; ++index) {
        if (strcmp(mutated_paths[index].asset_id, "text_intake_report") == 0) {
            (void) snprintf(mutated_paths[index].return_target,
                            sizeof(mutated_paths[index].return_target),
                            "%s",
                            "term_alias_glossary");
            mutated = 1;
            break;
        }
    }
    ASSERT_TRUE(mutated);

    ASSERT_TRUE(
        !hala_text_audit_workspace_formal_asset_return_paths(
            mutated_paths,
            return_path_count,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_WORKSPACE_RETURN_TARGET_CONTRACT_MISMATCH"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_WORKSPACE_RETURN_TARGET_CONTRACT_MISMATCH",
            "asset_id",
            "text_intake_report"));
    PASS();
}

TEST(text_workspace_return_path_audit_reports_workflow_contract_drift) {
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_formal_asset_return_path mutated_paths[8];
    size_t return_path_count = 0U;
    size_t diagnostic_count = 0U;
    size_t index = 0U;
    int mutated = 0;
    const hala_text_formal_asset_return_path *return_paths =
        hala_text_formal_asset_return_paths(&return_path_count);

    ASSERT_NOT_NULL(return_paths);
    ASSERT_TRUE(return_path_count <= sizeof(mutated_paths) / sizeof(mutated_paths[0]));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(mutated_paths, 0, sizeof(mutated_paths));
    memcpy(mutated_paths,
           return_paths,
           return_path_count * sizeof(mutated_paths[0]));

    for (index = 0U; index < return_path_count; ++index) {
        if (strcmp(mutated_paths[index].asset_id, "text_intake_report") == 0) {
            (void) snprintf(mutated_paths[index].source_workflows,
                            sizeof(mutated_paths[index].source_workflows),
                            "%s",
                            "semantic_modeling_and_knowledge_extraction");
            mutated = 1;
            break;
        }
    }
    ASSERT_TRUE(mutated);

    ASSERT_TRUE(
        !hala_text_audit_workspace_formal_asset_return_paths(
            mutated_paths,
            return_path_count,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_WORKSPACE_RETURN_WORKFLOW_CONTRACT_MISMATCH"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_WORKSPACE_RETURN_WORKFLOW_CONTRACT_MISMATCH",
            "asset_id",
            "text_intake_report"));
    PASS();
}

TEST(text_workspace_return_path_audit_reports_stage_mismatch) {
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_formal_asset_return_path mutated_paths[8];
    size_t return_path_count = 0U;
    size_t diagnostic_count = 0U;
    size_t index = 0U;
    int mutated = 0;
    const hala_text_formal_asset_return_path *return_paths =
        hala_text_formal_asset_return_paths(&return_path_count);

    ASSERT_NOT_NULL(return_paths);
    ASSERT_TRUE(return_path_count <= sizeof(mutated_paths) / sizeof(mutated_paths[0]));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(mutated_paths, 0, sizeof(mutated_paths));
    memcpy(mutated_paths,
           return_paths,
           return_path_count * sizeof(mutated_paths[0]));

    for (index = 0U; index < return_path_count; ++index) {
        if (strcmp(mutated_paths[index].asset_id, "text_intake_report") == 0) {
            (void) snprintf(mutated_paths[index].required_stage,
                            sizeof(mutated_paths[index].required_stage),
                            "%s",
                            "promotion_readiness");
            mutated = 1;
            break;
        }
    }
    ASSERT_TRUE(mutated);

    ASSERT_TRUE(
        !hala_text_audit_workspace_formal_asset_return_paths(
            mutated_paths,
            return_path_count,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_WORKSPACE_RETURN_STAGE_MISMATCH"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_WORKSPACE_RETURN_STAGE_MISMATCH",
            "required_stage",
            "promotion_readiness"));
    PASS();
}

TEST(text_workspace_return_path_audit_reports_missing_inventory_member) {
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_formal_asset_return_path mutated_paths[8];
    size_t return_path_count = 0U;
    size_t diagnostic_count = 0U;
    const hala_text_formal_asset_return_path *return_paths =
        hala_text_formal_asset_return_paths(&return_path_count);

    ASSERT_NOT_NULL(return_paths);
    ASSERT_TRUE(return_path_count <= sizeof(mutated_paths) / sizeof(mutated_paths[0]));
    ASSERT_TRUE(return_path_count > 1U);
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(mutated_paths, 0, sizeof(mutated_paths));
    memcpy(mutated_paths,
           return_paths,
           return_path_count * sizeof(mutated_paths[0]));

    ASSERT_TRUE(
        !hala_text_audit_workspace_formal_asset_return_paths(
            mutated_paths + 1U,
            return_path_count - 1U,
            diagnostics,
            &diagnostic_count,
            sizeof(diagnostics) / sizeof(diagnostics[0])));
    ASSERT_TRUE(diagnostic_count > 0U);
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH"));
    ASSERT_TRUE(
        hala_text_test__has_diag_context(
            diagnostics,
            diagnostic_count,
            "HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH",
            "asset_id",
            "text_intake_report"));
    PASS();
}

TEST(text_foundation_workspace_entry_aggregates_public_packet_surface) {
    hala_text_file_buffer buffer;
    hala_text_acceptance_evaluation case_reports[4];
    hala_text_foundation_workspace_entry entry;
    const hala_text_corpus_catalog_entry* jats_catalog = NULL;
    const hala_text_task_sheet_entry* jats_task = NULL;
    const hala_text_acceptance_evaluation* review_case = NULL;
    const hala_text_acceptance_gate_report* metadata_gate = NULL;
    size_t case_report_count = 0;

    hala_text_file_buffer_init(&buffer);
    memset(case_reports, 0, sizeof(case_reports));
    memset(&entry, 0, sizeof(entry));

    ASSERT_TRUE(
        hala_text_build_foundation_workspace_entry(
            &buffer,
            case_reports,
            &case_report_count,
            sizeof(case_reports) / sizeof(case_reports[0]),
            &entry));
    ASSERT_TRUE(entry.audit_passed);
    ASSERT_TRUE(entry.passed);
    ASSERT_NOT_NULL(entry.foundation_packet);
    ASSERT_TRUE(strcmp(entry.entry_id, "workspace_entry.text_foundation") == 0);
    ASSERT_TRUE(strcmp(entry.workspace_object_kind, "workspace_entry") == 0);
    ASSERT_TRUE(entry.frozen_objects.count == entry.foundation_packet->frozen_objects.count);
    ASSERT_TRUE(entry.public_capabilities.count == entry.foundation_packet->public_capabilities.count);
    ASSERT_TRUE(entry.internal_validation_capabilities.count ==
                entry.foundation_packet->internal_validation_capabilities.count);
    ASSERT_TRUE(entry.packet_acceptance_case_ids.count ==
                entry.foundation_packet->packet_acceptance_case_ids.count);
    ASSERT_TRUE(entry.packet_acceptance_gate_ids.count ==
                entry.foundation_packet->packet_acceptance_gate_ids.count);
    ASSERT_TRUE(entry.packet_lexical_trace_ids.count ==
                entry.foundation_packet->packet_lexical_trace_ids.count);
    ASSERT_TRUE(entry.workflow_service_count == entry.foundation_packet->workflow_service_count);
    ASSERT_TRUE(entry.shared_foundation_entry_count ==
                entry.foundation_packet->shared_foundation_entry_count);
    ASSERT_TRUE(entry.acceptance_threshold_entry_count ==
                entry.foundation_packet->acceptance_threshold_entry_count);
    ASSERT_TRUE(entry.external_bridge_policy_entry_count ==
                entry.foundation_packet->external_bridge_policy_entry_count);
    ASSERT_TRUE(entry.formal_object_count == entry.foundation_packet->formal_object_count);
    ASSERT_TRUE(entry.object_semantic_contract_count ==
                entry.foundation_packet->object_semantic_contract_count);
    ASSERT_TRUE(entry.workflow_count == entry.foundation_packet->workflow_count);
    ASSERT_TRUE(entry.acceptance_gate_count == entry.foundation_packet->acceptance_gate_count);
    ASSERT_TRUE(entry.runtime_binding_count == entry.foundation_packet->runtime_binding_count);
    ASSERT_TRUE(entry.capability_commitment_count ==
                entry.foundation_packet->capability_commitment_count);
    ASSERT_TRUE(entry.promotion_milestone_count ==
                entry.foundation_packet->promotion_milestone_count);
    ASSERT_TRUE(entry.external_bridge_plan_count ==
                entry.foundation_packet->external_bridge_plan_count);
    ASSERT_TRUE(entry.dependency_alignment_count ==
                entry.foundation_packet->dependency_alignment_count);
    ASSERT_TRUE(case_report_count == 4U);
    ASSERT_TRUE(entry.acceptance_case_report_count == 4U);
    ASSERT_TRUE(entry.acceptance_gate_report_count == 10U);
    ASSERT_TRUE(entry.acceptance_evaluation.public_only);
    ASSERT_TRUE(entry.acceptance_evaluation.passed);
    ASSERT_TRUE(entry.acceptance_evaluation.selected_gate_count == 10U);
    ASSERT_TRUE(entry.acceptance_evaluation.gate_report_count == 10U);
    ASSERT_TRUE(entry.corpus_catalog_count > 0U);
    ASSERT_TRUE(entry.literature_task_count > 0U);
    ASSERT_TRUE(entry.term_glossary_count > 0U);
    ASSERT_TRUE(entry.relation_sample_count > 0U);
    ASSERT_TRUE(entry.template_asset_count == 8U);
    ASSERT_TRUE(entry.documentation_asset_count == 6U);
    ASSERT_TRUE(entry.stage_checklist_count == 4U);
    ASSERT_TRUE(entry.formal_asset_return_path_count == 5U);
    ASSERT_TRUE(entry.workflow_services == entry.foundation_packet->workflow_services);
    ASSERT_TRUE(entry.shared_foundation_entries ==
                entry.foundation_packet->shared_foundation_entries);
    ASSERT_TRUE(entry.acceptance_threshold_entries ==
                entry.foundation_packet->acceptance_threshold_entries);
    ASSERT_TRUE(entry.external_bridge_policy_entries ==
                entry.foundation_packet->external_bridge_policy_entries);
    ASSERT_TRUE(entry.formal_objects == entry.foundation_packet->formal_objects);
    ASSERT_TRUE(entry.object_semantic_contracts ==
                entry.foundation_packet->object_semantic_contracts);
    ASSERT_TRUE(entry.workflows == entry.foundation_packet->workflows);
    ASSERT_TRUE(entry.acceptance_gates == entry.foundation_packet->acceptance_gates);
    ASSERT_TRUE(entry.template_asset_count == entry.foundation_packet->template_asset_count);
    ASSERT_TRUE(entry.runtime_bindings == entry.foundation_packet->runtime_bindings);
    ASSERT_TRUE(entry.capability_commitments ==
                entry.foundation_packet->capability_commitments);
    ASSERT_TRUE(entry.promotion_milestones ==
                entry.foundation_packet->promotion_milestones);
    ASSERT_TRUE(entry.external_bridge_plans ==
                entry.foundation_packet->external_bridge_plans);
    ASSERT_TRUE(entry.documentation_asset_count == entry.foundation_packet->documentation_asset_count);
    ASSERT_TRUE(entry.stage_checklist_count == entry.foundation_packet->stage_checklist_count);
    ASSERT_TRUE(entry.formal_asset_return_path_count ==
                entry.foundation_packet->formal_asset_return_path_count);
    ASSERT_TRUE(entry.dependency_alignments ==
                entry.foundation_packet->dependency_alignments);
    ASSERT_TRUE(entry.lexical_trace_sample_count == 4U);
    ASSERT_TRUE(entry.lexical_trace_sample_count == entry.foundation_packet->lexical_trace_sample_count);
    ASSERT_TRUE(entry.runtime_alignment.count == entry.foundation_packet->runtime_alignment.count);
    ASSERT_TRUE(entry.reference_profiles.count == entry.foundation_packet->reference_profiles.count);
    ASSERT_TRUE(entry.asset_paths.count == entry.foundation_packet->asset_paths.count);
    ASSERT_TRUE(entry.integration_targets.count == 3U);
    ASSERT_TRUE(entry.template_assets == entry.foundation_packet->template_assets);
    ASSERT_TRUE(entry.documentation_assets == entry.foundation_packet->documentation_assets);
    ASSERT_TRUE(entry.stage_checklist == entry.foundation_packet->stage_checklist);
    ASSERT_TRUE(entry.formal_asset_return_paths == entry.foundation_packet->formal_asset_return_paths);
    ASSERT_TRUE(strcmp(entry.template_assets[4].template_id, "template.sections.jsonl") == 0);
    ASSERT_TRUE(strcmp(entry.documentation_assets[0].document_id,
                       "doc.text.foundation.freeze.packet") == 0);
    ASSERT_TRUE(strcmp(entry.stage_checklist[2].checklist_id, "freeze.acceptance_samples") == 0);
    ASSERT_TRUE(strcmp(entry.formal_asset_return_paths[0].return_target, "text_intake_report") == 0);
    ASSERT_TRUE(strcmp(entry.formal_asset_return_paths[4].return_target, "entity_relation_sample_set") == 0);
    ASSERT_TRUE(entry.acceptance_case_reports != case_reports);
    ASSERT_TRUE(strcmp(entry.acceptance_case_reports[0].case_id, "txt_research_review_utf8") == 0);
    ASSERT_TRUE(strcmp(case_reports[0].case_id, "txt_research_review_utf8") == 0);
    ASSERT_TRUE(strcmp(entry.workflows[0].workflow_id, "text_intake_and_encoding_governance") == 0);
    ASSERT_TRUE(strcmp(entry.capability_commitments[0].capability_id, "encoding_detection_and_repair") == 0);
    ASSERT_TRUE(strcmp(entry.external_bridge_plans[0].bridge_id, "bridge.pdf_import") == 0);
    ASSERT_TRUE(entry.acceptance_gate_reports == entry.acceptance_evaluation.gate_reports);
    ASSERT_TRUE(entry.acceptance_gate_report_count == entry.acceptance_evaluation.gate_report_count);
    ASSERT_TRUE(strcmp(entry.acceptance_gate_reports[0].gate_id, "gate.text.public_case_pass_ratio") == 0);
    ASSERT_TRUE(strcmp(entry.acceptance_gate_reports[8].gate_id, "gate.text.metadata_overhead") == 0);
    ASSERT_TRUE(strcmp(entry.acceptance_gate_reports[9].gate_id, "gate.text.lexical_trace_fields") == 0);
    jats_catalog = hala_text_foundation_workspace_entry_catalog_find(
        &entry,
        "corpus.jats.metadata.v1");
    jats_task = hala_text_foundation_workspace_entry_task_sheet_find(
        &entry,
        "task.review.jats.validation.001");
    review_case = hala_text_foundation_workspace_entry_acceptance_case_report_find(
        &entry,
        "txt_research_review_utf8");
    metadata_gate = hala_text_foundation_workspace_entry_acceptance_gate_report_find(
        &entry,
        "gate.text.metadata_overhead");
    ASSERT_NOT_NULL(jats_catalog);
    ASSERT_NOT_NULL(jats_task);
    ASSERT_NOT_NULL(review_case);
    ASSERT_NOT_NULL(metadata_gate);
    ASSERT_TRUE(strcmp(jats_catalog->corpus_id, "corpus.jats.metadata.v1") == 0);
    ASSERT_TRUE(strcmp(jats_task->task_id, "task.review.jats.validation.001") == 0);
    ASSERT_TRUE(strcmp(review_case->case_id, "txt_research_review_utf8") == 0);
    ASSERT_TRUE(strcmp(metadata_gate->gate_id, "gate.text.metadata_overhead") == 0);
    ASSERT_TRUE(strcmp(entry.failing_gate_ids, entry.acceptance_evaluation.failing_gate_ids) == 0);
    ASSERT_TRUE(entry.failing_gate_ids[0] == '\0');
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            entry.diagnostics,
            entry.diagnostics_count,
            "HALA_TEXT_FOUNDATION_TABLES_OK"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            entry.diagnostics,
            entry.diagnostics_count,
            "HALA_TEXT_WORKSPACE_CATALOG_SCANNED"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            entry.diagnostics,
            entry.diagnostics_count,
            "HALA_TEXT_DOCUMENTATION_COVERAGE_READY"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            entry.diagnostics,
            entry.diagnostics_count,
            "HALA_TEXT_STAGE_CHECKLIST_READY"));
    ASSERT_TRUE(
        hala_text_test__has_diag_code(
            entry.diagnostics,
            entry.diagnostics_count,
            "HALA_TEXT_WORKSPACE_ENTRY_READY"));

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

TEST(text_foundation_workspace_entry_find_helpers_cover_embedded_views) {
    hala_text_file_buffer buffer;
    hala_text_acceptance_evaluation case_reports[4];
    hala_text_foundation_workspace_entry entry;

    hala_text_file_buffer_init(&buffer);
    memset(case_reports, 0, sizeof(case_reports));
    memset(&entry, 0, sizeof(entry));

    ASSERT_TRUE(
        hala_text_build_foundation_workspace_entry(
            &buffer,
            case_reports,
            NULL,
            sizeof(case_reports) / sizeof(case_reports[0]),
            &entry));
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_catalog_find(
            &entry,
            "corpus.jats.metadata.v1") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_task_sheet_find(
            &entry,
            "task.review.jats.validation.001") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_term_alias_find(
            &entry,
            "term.text_intake_report") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_relation_sample_find(
            &entry,
            "sample.review.001") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_template_asset_find(
            &entry,
            "template.sections.jsonl") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_runtime_binding_find(
            &entry,
            "runtime.error_model") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_capability_commitment_find(
            &entry,
            "encoding_detection_and_repair") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_promotion_milestone_find(
            &entry,
            "promote.rule_lexical_analysis.mainline") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_dependency_alignment_find(
            &entry,
            "relation.reference.huggingface") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_documentation_asset_find(
            &entry,
            "doc.text.foundation.freeze.packet") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_external_bridge_plan_find(
            &entry,
            "bridge.xml_structure_probe") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_formal_asset_return_path_find(
            &entry,
            "text_intake_report") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_stage_checklist_find(
            &entry,
            "freeze.acceptance_samples") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_lexical_trace_sample_find(
            &entry,
            "corpus.jats.metadata.v1.lexical_trace") != NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_acceptance_case_report_find(
            &entry,
            "txt_research_review_utf8") == entry.acceptance_case_reports);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_acceptance_gate_report_find(
            &entry,
            "gate.text.public_case_pass_ratio") == entry.acceptance_gate_reports);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_catalog_find(
            &entry,
            "missing.corpus") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_task_sheet_find(
            &entry,
            "missing.task") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_term_alias_find(
            &entry,
            "missing.term") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_relation_sample_find(
            &entry,
            "missing.sample") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_template_asset_find(
            &entry,
            "missing.template") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_runtime_binding_find(
            &entry,
            "missing.binding") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_capability_commitment_find(
            &entry,
            "missing.capability") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_promotion_milestone_find(
            &entry,
            "missing.milestone") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_dependency_alignment_find(
            &entry,
            "missing.relation") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_documentation_asset_find(
            &entry,
            "missing.doc") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_external_bridge_plan_find(
            &entry,
            "missing.bridge") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_formal_asset_return_path_find(
            &entry,
            "missing.asset") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_stage_checklist_find(
            &entry,
            "missing.checklist") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_lexical_trace_sample_find(
            &entry,
            "missing.trace") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_acceptance_case_report_find(
            &entry,
            "missing.case") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_acceptance_gate_report_find(
            &entry,
            "missing.gate") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_catalog_find(
            NULL,
            "corpus.jats.metadata.v1") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_task_sheet_find(
            NULL,
            "task.review.jats.validation.001") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_term_alias_find(
            NULL,
            "term.text_intake_report") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_relation_sample_find(
            NULL,
            "sample.review.001") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_template_asset_find(
            NULL,
            "template.sections.jsonl") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_runtime_binding_find(
            NULL,
            "runtime.error_model") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_capability_commitment_find(
            NULL,
            "encoding_detection_and_repair") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_promotion_milestone_find(
            NULL,
            "promote.rule_lexical_analysis.mainline") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_dependency_alignment_find(
            NULL,
            "relation.reference.huggingface") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_documentation_asset_find(
            NULL,
            "doc.text.foundation.freeze.packet") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_external_bridge_plan_find(
            NULL,
            "bridge.xml_structure_probe") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_formal_asset_return_path_find(
            NULL,
            "text_intake_report") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_stage_checklist_find(
            NULL,
            "freeze.acceptance_samples") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_lexical_trace_sample_find(
            NULL,
            "corpus.jats.metadata.v1.lexical_trace") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_acceptance_case_report_find(
            NULL,
            "txt_research_review_utf8") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_acceptance_gate_report_find(
            NULL,
            "gate.text.public_case_pass_ratio") == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_catalog_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_task_sheet_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_term_alias_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_relation_sample_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_template_asset_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_runtime_binding_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_capability_commitment_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_promotion_milestone_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_dependency_alignment_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_documentation_asset_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_external_bridge_plan_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_formal_asset_return_path_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_stage_checklist_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_lexical_trace_sample_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_acceptance_case_report_find(
            &entry,
            NULL) == NULL);
    ASSERT_TRUE(
        hala_text_foundation_workspace_entry_acceptance_gate_report_find(
            &entry,
            NULL) == NULL);

    hala_text_file_buffer_reset(&buffer);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_text_intake");
    RUN_TEST(text_foundation_packet_is_public_and_quantified);
    RUN_TEST(text_foundation_packet_exposes_explicit_boundary_inventory);
    RUN_TEST(text_foundation_packet_exposes_governance_surface);
    RUN_TEST(text_document_scan_roundtrip_uses_public_header);
    RUN_TEST(text_intake_report_scan_materializes_frozen_contract_object);
    RUN_TEST(text_scan_corpus_catalog_entry_materializes_structured_intake_report);
    RUN_TEST(text_scan_corpus_id_materializes_tei_intake_report);
    RUN_TEST(text_scan_corpus_id_intake_report_reports_unknown_catalog_entry);
    RUN_TEST(text_csv_scan_extracts_normalized_header_fields);
    RUN_TEST(text_jsonl_scan_extracts_normalized_stream_keys);
    RUN_TEST(text_jsonl_scan_aggregates_sparse_stream_keys_across_rows);
    RUN_TEST(text_utf8_bom_scan_repairs_invalid_tail_sequences);
    RUN_TEST(text_normalize_utf8_repairs_declared_invalid_surrogate_sequence);
    RUN_TEST(text_detect_encoding_prefers_bomless_utf16_heuristic_before_ascii);
    RUN_TEST(text_detect_encoding_does_not_promote_isolated_nul_to_utf16);
    RUN_TEST(text_detect_encoding_rejects_bomless_utf16_binary_shape);
    RUN_TEST(text_foundation_table_audit_passes_cross_reference_checks);
    RUN_TEST(text_stage_checklist_validation_reports_missing_evidence_asset);
    RUN_TEST(text_task_sheet_validation_reports_missing_xml_bridge_declaration);
    RUN_TEST(text_task_sheet_validation_reports_bridge_workflow_mismatch);
    RUN_TEST(text_foundation_bridge_binding_audit_reports_missing_xml_task_closure);
    RUN_TEST(text_foundation_bridge_binding_audit_reports_uncovered_xml_catalog_entry);
    RUN_TEST(text_capability_commitment_validation_reports_frozen_boundary_drift);
    RUN_TEST(text_promotion_milestone_validation_reports_target_stage_drift);
    RUN_TEST(text_capability_commitment_validation_reports_adjacent_native_boundary_drifts);
    RUN_TEST(text_promotion_milestone_validation_reports_adjacent_native_stage_drifts);
    RUN_TEST(text_external_bridge_validation_reports_commitment_drift);
    RUN_TEST(text_external_bridge_validation_reports_missing_fallback_path);
    RUN_TEST(text_run_acceptance_case_executes_frozen_public_asset);
    RUN_TEST(text_workspace_return_path_audit_reports_target_contract_drift);
    RUN_TEST(text_workspace_return_path_audit_reports_workflow_contract_drift);
    RUN_TEST(text_workspace_return_path_audit_reports_stage_mismatch);
    RUN_TEST(text_workspace_return_path_audit_reports_missing_inventory_member);
    RUN_TEST(text_scan_corpus_catalog_entry_detects_metadata_drift);
    RUN_TEST(text_jats_catalog_scan_preserves_frozen_metadata_field_order);
    RUN_TEST(text_scan_corpus_catalog_entry_detects_metadata_order_drift);
    RUN_TEST(text_rule_lexical_trace_utf8_emits_stable_token_inventory);
    RUN_TEST(text_subword_tokenize_utf8_uses_frozen_vocabulary);
    RUN_TEST(text_subword_tokenize_utf8_reports_fallback_and_number_coverage);
    RUN_TEST(text_subword_tokenization_flows_through_shared_memory_stats);
    RUN_TEST(text_subword_tokenize_acceptance_asset_runs_end_to_end);
    RUN_TEST(text_bm25_alignment_ranks_documents_and_emits_postings);
    RUN_TEST(text_bm25_alignment_scans_frozen_assets_end_to_end);
    RUN_TEST(text_bm25_alignment_flows_through_shared_memory_stats);
    RUN_TEST(text_relation_seeding_reproduces_review_connector_sample);
    RUN_TEST(text_relation_seeding_handles_multi_token_primary_alias_sample);
    RUN_TEST(text_relation_seeding_matches_multi_token_canonical_name_sample);
    RUN_TEST(text_scan_and_relation_seeding_flow_through_shared_memory_stats);
    RUN_TEST(text_acceptance_suite_packet_subset_passes);
    RUN_TEST(text_acceptance_suite_full_metrics_cover_internal_cases);
    RUN_TEST(text_foundation_workspace_entry_aggregates_public_packet_surface);
    RUN_TEST(text_foundation_workspace_entry_find_helpers_cover_embedded_views);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
