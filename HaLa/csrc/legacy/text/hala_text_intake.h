#pragma once

#include <stddef.h>
#include <stdint.h>

#define HALA_TEXT_SCHEMA_VERSION 1U
#define HALA_TEXT_FOUNDATION_PACKET "P1-TEXT-FOUNDATION-001"
#define HALA_TEXT_FOUNDATION_VERSION "text.foundation.v1"

#define HALA_TEXT_MAX_DIAGNOSTICS 32
#define HALA_TEXT_MAX_CODE 80
#define HALA_TEXT_MAX_MESSAGE 160
#define HALA_TEXT_MAX_CONTEXT_KEY 48
#define HALA_TEXT_MAX_CONTEXT_VALUE 128
#define HALA_TEXT_MAX_ID 64
#define HALA_TEXT_MAX_LABEL 64
#define HALA_TEXT_MAX_PATH 260
#define HALA_TEXT_MAX_URI 320
#define HALA_TEXT_MAX_VERSION 48
#define HALA_TEXT_MAX_WORKFLOW 64
#define HALA_TEXT_MAX_LIST 512
#define HALA_TEXT_MAX_ACCEPTANCE_CASE_REPORTS 16
#define HALA_TEXT_MAX_ACCEPTANCE_GATE_REPORTS 16

typedef enum {
    HALA_TEXT_SEVERITY_INFO = 0,
    HALA_TEXT_SEVERITY_WARNING = 1,
    HALA_TEXT_SEVERITY_ERROR = 2
} hala_text_severity;

typedef enum {
    HALA_TEXT_ENCODING_UNKNOWN = 0,
    HALA_TEXT_ENCODING_ASCII = 1,
    HALA_TEXT_ENCODING_UTF8 = 2,
    HALA_TEXT_ENCODING_UTF8_BOM = 3,
    HALA_TEXT_ENCODING_UTF16_LE = 4,
    HALA_TEXT_ENCODING_UTF16_BE = 5,
    HALA_TEXT_ENCODING_LATIN1 = 6,
    HALA_TEXT_ENCODING_CP1252 = 7
} hala_text_encoding_kind;

typedef enum {
    HALA_TEXT_FORMAT_UNKNOWN = 0,
    HALA_TEXT_FORMAT_TXT = 1,
    HALA_TEXT_FORMAT_CSV = 2,
    HALA_TEXT_FORMAT_JSONL = 3,
    HALA_TEXT_FORMAT_XML = 4,
    HALA_TEXT_FORMAT_JATS = 5,
    HALA_TEXT_FORMAT_TEI = 6
} hala_text_format_kind;

typedef enum {
    HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION = 1
} hala_text_commitment_level;

typedef enum {
    HALA_TEXT_GATE_DIMENSION_PARSING_CORRECTNESS = 0,
    HALA_TEXT_GATE_DIMENSION_RETRIEVAL_AND_EXTRACTION = 1,
    HALA_TEXT_GATE_DIMENSION_THROUGHPUT_AND_MEMORY = 2
} hala_text_gate_dimension;

typedef enum {
    HALA_TEXT_LEXICAL_TOKEN_UNKNOWN = 0,
    HALA_TEXT_LEXICAL_TOKEN_WORD = 1,
    HALA_TEXT_LEXICAL_TOKEN_NUMBER = 2,
    HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION = 3,
    HALA_TEXT_LEXICAL_TOKEN_SYMBOL = 4,
    HALA_TEXT_LEXICAL_TOKEN_SEPARATOR = 5
} hala_text_lexical_token_kind;

typedef enum {
    HALA_TEXT_SUBWORD_PIECE_UNKNOWN = 0,
    HALA_TEXT_SUBWORD_PIECE_WHOLE = 1,
    HALA_TEXT_SUBWORD_PIECE_PREFIX = 2,
    HALA_TEXT_SUBWORD_PIECE_INFIX = 3,
    HALA_TEXT_SUBWORD_PIECE_SUFFIX = 4,
    HALA_TEXT_SUBWORD_PIECE_NUMBER = 5,
    HALA_TEXT_SUBWORD_PIECE_FALLBACK = 6
} hala_text_subword_piece_kind;

typedef struct {
    const char *const *values;
    size_t count;
} hala_text_string_list;

typedef struct {
    char code[HALA_TEXT_MAX_CODE];
    hala_text_severity severity;
    char message[HALA_TEXT_MAX_MESSAGE];
    char context_key[HALA_TEXT_MAX_CONTEXT_KEY];
    char context_value[HALA_TEXT_MAX_CONTEXT_VALUE];
} hala_text_diagnostic;

typedef struct {
    hala_text_encoding_kind detected_encoding;
    double confidence;
    int has_bom;
    int valid_utf8;
    int probable_utf16;
    size_t null_bytes;
    size_t control_bytes;
    size_t suspicious_bytes;
    size_t lead_bytes;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_encoding_probe;

typedef struct {
    size_t utf8_size;
    size_t codepoint_count;
    size_t line_count;
    size_t record_count;
    size_t stripped_bom;
    size_t normalized_newlines;
    size_t repaired_units;
    size_t dropped_controls;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_normalization_report;

typedef struct {
    unsigned char *data;
    size_t size;
    size_t capacity;
} hala_text_file_buffer;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char document_id[HALA_TEXT_MAX_ID];
    char corpus_id[HALA_TEXT_MAX_ID];
    hala_text_format_kind format_kind;
    hala_text_encoding_kind source_encoding;
    char media_type[HALA_TEXT_MAX_LABEL];
    char language_hint[HALA_TEXT_MAX_LABEL];
    char asset_path[HALA_TEXT_MAX_PATH];
    char source_uri[HALA_TEXT_MAX_URI];
    char workspace_object_kind[HALA_TEXT_MAX_LABEL];
    char scheduler_lane[HALA_TEXT_MAX_WORKFLOW];
    char project_space_family[HALA_TEXT_MAX_LABEL];
    char declared_encoding[HALA_TEXT_MAX_LABEL];
    char structure_profile[HALA_TEXT_MAX_LABEL];
    char metadata_fields[HALA_TEXT_MAX_LIST];
    char declaration_digest[HALA_TEXT_MAX_LIST];
    char normalization_actions[HALA_TEXT_MAX_LIST];
    uint64_t byte_count;
    uint64_t codepoint_count;
    uint64_t line_count;
    uint64_t record_count;
    uint64_t content_hash_fnv1a;
    uint64_t repair_count;
    int normalized_to_utf8;
    int had_repair;
} hala_text_metadata;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char document_id[HALA_TEXT_MAX_ID];
    char asset_path[HALA_TEXT_MAX_PATH];
    hala_text_format_kind format_kind;
    hala_text_encoding_kind source_encoding;
    hala_text_encoding_kind normalized_encoding;
    char declared_encoding[HALA_TEXT_MAX_LABEL];
    uint64_t byte_count;
    uint64_t character_count;
    uint64_t line_count;
    uint64_t record_count;
    uint64_t content_hash_fnv1a;
    uint64_t repair_count;
    char structure_profile[HALA_TEXT_MAX_LABEL];
    char metadata_fields[HALA_TEXT_MAX_LIST];
    char metadata_declarations[HALA_TEXT_MAX_LIST];
    char normalization_actions[HALA_TEXT_MAX_LIST];
    char workspace_object_kind[HALA_TEXT_MAX_LABEL];
    char workflow_lane[HALA_TEXT_MAX_WORKFLOW];
    char project_space_family[HALA_TEXT_MAX_LABEL];
    char integration_targets[HALA_TEXT_MAX_LIST];
    const char *normalized_text;
    size_t normalized_text_size;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_intake_report;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char corpus_id[HALA_TEXT_MAX_ID];
    char display_name[HALA_TEXT_MAX_LABEL];
    char asset_path[HALA_TEXT_MAX_PATH];
    hala_text_format_kind format_hint;
    hala_text_encoding_kind encoding_hint;
    hala_text_commitment_level commitment;
    char scenario[HALA_TEXT_MAX_LABEL];
    char workspace_object_kind[HALA_TEXT_MAX_LABEL];
    char workflow_id[HALA_TEXT_MAX_WORKFLOW];
    char acceptance_case_id[HALA_TEXT_MAX_ID];
    char source_type[HALA_TEXT_MAX_LABEL];
    char project_space_family[HALA_TEXT_MAX_LABEL];
    char workflow_lanes[HALA_TEXT_MAX_LIST];
    char acceptance_case_ids[HALA_TEXT_MAX_LIST];
    char metadata_fields[HALA_TEXT_MAX_LIST];
    char status[HALA_TEXT_MAX_LABEL];
    char integration_targets[HALA_TEXT_MAX_LIST];
    char workspace_views[HALA_TEXT_MAX_LIST];
    char reuse_targets[HALA_TEXT_MAX_LIST];
    char comparison_group[HALA_TEXT_MAX_LABEL];
    char archive_policy[HALA_TEXT_MAX_LABEL];
    size_t version_trace_count;
    size_t diagnostic_trace_count;
} hala_text_corpus_catalog_entry;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char task_id[HALA_TEXT_MAX_ID];
    char title[HALA_TEXT_MAX_LABEL];
    char scenario[HALA_TEXT_MAX_LABEL];
    char primary_role[HALA_TEXT_MAX_LABEL];
    char input_object[HALA_TEXT_MAX_LABEL];
    char output_object[HALA_TEXT_MAX_LABEL];
    char workflow_id[HALA_TEXT_MAX_WORKFLOW];
    char acceptance_case_id[HALA_TEXT_MAX_ID];
    char asset_path[HALA_TEXT_MAX_PATH];
    char workspace_object_kind[HALA_TEXT_MAX_LABEL];
    hala_text_commitment_level commitment;
    char input_corpus_ids[HALA_TEXT_MAX_LIST];
    char required_outputs[HALA_TEXT_MAX_LIST];
    char workflow_lanes[HALA_TEXT_MAX_LIST];
    char scheduler_lane[HALA_TEXT_MAX_LABEL];
    char downstream_workflows[HALA_TEXT_MAX_LIST];
    char template_ids[HALA_TEXT_MAX_LIST];
    char required_bridge_ids[HALA_TEXT_MAX_LIST];
    char acceptance_case_ids[HALA_TEXT_MAX_LIST];
    char status[HALA_TEXT_MAX_LABEL];
    size_t version_trace_count;
    size_t diagnostic_trace_count;
} hala_text_task_sheet_entry;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char term_id[HALA_TEXT_MAX_ID];
    char canonical_name[HALA_TEXT_MAX_LABEL];
    char primary_alias[HALA_TEXT_MAX_LABEL];
    char domain[HALA_TEXT_MAX_LABEL];
    char definition[HALA_TEXT_MAX_MESSAGE];
    char provenance[HALA_TEXT_MAX_LABEL];
    char asset_path[HALA_TEXT_MAX_PATH];
    char revision[HALA_TEXT_MAX_LABEL];
    char alias_descriptors[HALA_TEXT_MAX_LIST];
    char owner_workflows[HALA_TEXT_MAX_LIST];
    char lineage_tags[HALA_TEXT_MAX_LIST];
    char diagnostic_labels[HALA_TEXT_MAX_LIST];
    char workspace_object_kind[HALA_TEXT_MAX_LABEL];
    char status[HALA_TEXT_MAX_LABEL];
    size_t alias_count;
    size_t version_trace_count;
    size_t diagnostic_trace_count;
} hala_text_term_alias_record;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char sample_id[HALA_TEXT_MAX_ID];
    char scenario[HALA_TEXT_MAX_LABEL];
    char source_corpus_id[HALA_TEXT_MAX_ID];
    char sample_text[HALA_TEXT_MAX_MESSAGE];
    char head_term_id[HALA_TEXT_MAX_ID];
    char tail_term_id[HALA_TEXT_MAX_ID];
    char relation_type[HALA_TEXT_MAX_LABEL];
    char evidence_text[HALA_TEXT_MAX_MESSAGE];
    char asset_path[HALA_TEXT_MAX_PATH];
    char consumer_workflows[HALA_TEXT_MAX_LIST];
    char entity_ids[HALA_TEXT_MAX_LIST];
    char relation_ids[HALA_TEXT_MAX_LIST];
    size_t entity_count;
    size_t relation_count;
    size_t version_trace_count;
    size_t diagnostic_trace_count;
} hala_text_entity_relation_sample;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char binding_id[HALA_TEXT_MAX_LABEL];
    char shared_layer[HALA_TEXT_MAX_LABEL];
    char target[HALA_TEXT_MAX_URI];
    char status[HALA_TEXT_MAX_LABEL];
    char diagnostic_label[HALA_TEXT_MAX_LABEL];
    char notes[HALA_TEXT_MAX_MESSAGE];
} hala_text_runtime_binding;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char workflow_id[HALA_TEXT_MAX_WORKFLOW];
    char status[HALA_TEXT_MAX_LABEL];
    char entrypoints[HALA_TEXT_MAX_LIST];
} hala_text_workflow_service;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char alignment_id[HALA_TEXT_MAX_LABEL];
    char summary[HALA_TEXT_MAX_MESSAGE];
} hala_text_foundation_alignment_entry;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char profile_id[HALA_TEXT_MAX_LABEL];
    char metric_id[HALA_TEXT_MAX_LABEL];
    char value_type[HALA_TEXT_MAX_LABEL];
    char comparator[16];
    double threshold;
    char unit[HALA_TEXT_MAX_LABEL];
    char values[HALA_TEXT_MAX_LIST];
} hala_text_acceptance_threshold_entry;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char policy_id[HALA_TEXT_MAX_LABEL];
    char statement[HALA_TEXT_MAX_MESSAGE];
} hala_text_bridge_policy_entry;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char capability_id[HALA_TEXT_MAX_ID];
    char display_name[HALA_TEXT_MAX_LABEL];
    hala_text_commitment_level commitment;
    char stage[HALA_TEXT_MAX_LABEL];
    char workflow_lanes[HALA_TEXT_MAX_LIST];
    char formal_objects[HALA_TEXT_MAX_LIST];
    char acceptance_gate_ids[HALA_TEXT_MAX_LIST];
    char diagnostic_tags[HALA_TEXT_MAX_LIST];
    char promotion_target[HALA_TEXT_MAX_LABEL];
} hala_text_capability_commitment;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char milestone_id[HALA_TEXT_MAX_ID];
    char capability_id[HALA_TEXT_MAX_ID];
    char current_stage[HALA_TEXT_MAX_LABEL];
    char target_stage[HALA_TEXT_MAX_LABEL];
    char owner_workflows[HALA_TEXT_MAX_LIST];
    char required_gate_ids[HALA_TEXT_MAX_LIST];
    char evidence_assets[HALA_TEXT_MAX_LIST];
    char exit_criteria[HALA_TEXT_MAX_LIST];
} hala_text_promotion_milestone;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char bridge_id[HALA_TEXT_MAX_ID];
    char source_family[HALA_TEXT_MAX_LABEL];
    char target_objects[HALA_TEXT_MAX_LIST];
    char workflow_lanes[HALA_TEXT_MAX_LIST];
    hala_text_commitment_level commitment;
    char scope[HALA_TEXT_MAX_MESSAGE];
    char replacement_plan[HALA_TEXT_MAX_MESSAGE];
    char exit_condition[HALA_TEXT_MAX_MESSAGE];
    char fallback_path[HALA_TEXT_MAX_MESSAGE];
    char diagnostic_code[HALA_TEXT_MAX_CODE];
} hala_text_external_bridge_plan;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char asset_id[HALA_TEXT_MAX_ID];
    char return_target[HALA_TEXT_MAX_ID];
    char source_workflows[HALA_TEXT_MAX_LIST];
    char required_stage[HALA_TEXT_MAX_LABEL];
} hala_text_formal_asset_return_path;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char relation_id[HALA_TEXT_MAX_ID];
    char target_id[HALA_TEXT_MAX_ID];
    char target_label[HALA_TEXT_MAX_LABEL];
    char target_type[HALA_TEXT_MAX_LABEL];
    char relation_kind[HALA_TEXT_MAX_LABEL];
    char status[HALA_TEXT_MAX_LABEL];
    char contract_summary[HALA_TEXT_MAX_MESSAGE];
    char evidence_assets[HALA_TEXT_MAX_LIST];
    char notes[HALA_TEXT_MAX_MESSAGE];
} hala_text_dependency_alignment;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char document_id[HALA_TEXT_MAX_ID];
    char title[HALA_TEXT_MAX_LABEL];
    char asset_path[HALA_TEXT_MAX_PATH];
    char coverage_tags[HALA_TEXT_MAX_LIST];
    char primary_audience[HALA_TEXT_MAX_LABEL];
    char status[HALA_TEXT_MAX_LABEL];
} hala_text_documentation_asset;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char checklist_id[HALA_TEXT_MAX_ID];
    char area[HALA_TEXT_MAX_LABEL];
    char objective[HALA_TEXT_MAX_MESSAGE];
    char deliverables[HALA_TEXT_MAX_LIST];
    char completion_signal[HALA_TEXT_MAX_MESSAGE];
    char status[HALA_TEXT_MAX_LABEL];
    char owner_workflows[HALA_TEXT_MAX_LIST];
    char evidence_assets[HALA_TEXT_MAX_LIST];
} hala_text_stage_checklist_item;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char case_id[HALA_TEXT_MAX_ID];
    char stage[HALA_TEXT_MAX_LABEL];
    char scenario[HALA_TEXT_MAX_LABEL];
    char asset_path[HALA_TEXT_MAX_PATH];
    hala_text_format_kind format_kind;
    hala_text_encoding_kind expected_encoding;
    uint64_t expected_record_count;
    uint64_t min_character_count;
    double min_decoded_character_ratio;
    double max_normalized_bytes_per_character;
    double max_metadata_overhead_ratio;
    uint64_t max_control_code_residue;
    int public_case;
    char workflow_lanes[HALA_TEXT_MAX_LIST];
    char thresholds[HALA_TEXT_MAX_LIST];
} hala_text_acceptance_case_entry;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char case_id[HALA_TEXT_MAX_ID];
    int passed;
    int format_match;
    int encoding_match;
    int record_count_match;
    double decoded_character_ratio;
    double normalized_bytes_per_character;
    double metadata_overhead_ratio;
    uint64_t control_code_residue;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_acceptance_evaluation;

typedef struct {
    char gate_id[HALA_TEXT_MAX_ID];
    hala_text_gate_dimension dimension;
    char metric_id[HALA_TEXT_MAX_LABEL];
    char comparator[8];
    double threshold;
    double measured_value;
    char unit[HALA_TEXT_MAX_LABEL];
    int passed;
    char evidence_assets[HALA_TEXT_MAX_LIST];
} hala_text_acceptance_gate_report;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    int public_only;
    int passed;
    size_t selected_case_count;
    size_t selected_gate_count;
    size_t passed_case_count;
    size_t failing_gate_count;
    double public_case_pass_ratio;
    double public_encoding_variant_count;
    double min_decoded_character_ratio;
    uint64_t max_control_code_residue;
    double term_alias_field_completion;
    double relation_sample_field_completion;
    double task_sheet_field_completion;
    double lexical_trace_field_completion;
    double max_normalized_bytes_per_character;
    double max_metadata_overhead_ratio;
    hala_text_acceptance_gate_report gate_reports[HALA_TEXT_MAX_ACCEPTANCE_GATE_REPORTS];
    size_t gate_report_count;
    char failing_gate_ids[HALA_TEXT_MAX_LIST];
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_acceptance_suite_evaluation;

typedef struct {
    uint32_t ordinal;
    hala_text_lexical_token_kind kind;
    uint64_t byte_offset;
    uint64_t byte_length;
    uint64_t line;
    uint64_t column;
    char rule_id[HALA_TEXT_MAX_LABEL];
    char surface[HALA_TEXT_MAX_MESSAGE];
} hala_text_lexical_token;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char trace_id[HALA_TEXT_MAX_ID];
    char document_id[HALA_TEXT_MAX_ID];
    char workflow_lane[HALA_TEXT_MAX_WORKFLOW];
    char benchmark_label[HALA_TEXT_MAX_LABEL];
    char promotion_target[HALA_TEXT_MAX_LABEL];
    char rules_seen[HALA_TEXT_MAX_LIST];
    size_t token_count;
    size_t word_count;
    size_t number_count;
    size_t punctuation_count;
    size_t symbol_count;
    size_t separator_count;
    size_t line_count;
    size_t max_token_bytes;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_lexical_trace;

typedef struct {
    uint32_t ordinal;
    uint32_t lexical_ordinal;
    hala_text_subword_piece_kind kind;
    uint64_t byte_offset;
    uint64_t byte_length;
    char rule_id[HALA_TEXT_MAX_LABEL];
    char surface[HALA_TEXT_MAX_MESSAGE];
} hala_text_subword_piece;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char benchmark_id[HALA_TEXT_MAX_ID];
    char document_id[HALA_TEXT_MAX_ID];
    char workflow_lane[HALA_TEXT_MAX_WORKFLOW];
    char benchmark_label[HALA_TEXT_MAX_LABEL];
    char promotion_target[HALA_TEXT_MAX_LABEL];
    char vocabulary_source[HALA_TEXT_MAX_LABEL];
    char rules_seen[HALA_TEXT_MAX_LIST];
    size_t vocabulary_size;
    size_t lexical_token_count;
    size_t eligible_token_count;
    size_t whole_token_count;
    size_t split_token_count;
    size_t fallback_token_count;
    size_t subword_count;
    size_t max_subword_bytes;
    double mean_subwords_per_token;
    double coverage_ratio;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_subword_tokenization;

typedef struct {
    const char *document_id;
    const char *asset_path;
    const char *workflow_lane;
    const char *utf8_text;
} hala_text_retrieval_document_input;

typedef struct {
    uint32_t ordinal;
    char term[HALA_TEXT_MAX_LABEL];
    size_t document_frequency;
    size_t collection_frequency;
    double inverse_document_frequency;
} hala_text_inverted_index_term;

typedef struct {
    uint32_t ordinal;
    uint32_t term_ordinal;
    uint32_t document_ordinal;
    char term[HALA_TEXT_MAX_LABEL];
    char document_id[HALA_TEXT_MAX_ID];
    size_t term_frequency;
} hala_text_inverted_index_posting;

typedef struct {
    uint32_t ordinal;
    uint32_t document_ordinal;
    char document_id[HALA_TEXT_MAX_ID];
    char asset_path[HALA_TEXT_MAX_PATH];
    char workflow_lane[HALA_TEXT_MAX_WORKFLOW];
    size_t document_length;
    size_t matched_query_term_count;
    double score;
} hala_text_bm25_hit;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char alignment_id[HALA_TEXT_MAX_ID];
    char query_id[HALA_TEXT_MAX_ID];
    char workflow_lane[HALA_TEXT_MAX_WORKFLOW];
    char benchmark_label[HALA_TEXT_MAX_LABEL];
    char promotion_target[HALA_TEXT_MAX_LABEL];
    char vocabulary_source[HALA_TEXT_MAX_LABEL];
    char indexed_document_ids[HALA_TEXT_MAX_LIST];
    char query_terms[HALA_TEXT_MAX_LIST];
    char rules_seen[HALA_TEXT_MAX_LIST];
    size_t document_count;
    size_t indexed_token_count;
    size_t vocabulary_size;
    size_t posting_count;
    size_t query_term_count;
    size_t matched_document_count;
    double average_document_length;
    double bm25_k1;
    double bm25_b;
    double best_score;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_bm25_alignment;

typedef struct {
    uint32_t ordinal;
    uint32_t lexical_start_ordinal;
    uint32_t lexical_end_ordinal;
    uint64_t byte_offset;
    uint64_t byte_length;
    char term_id[HALA_TEXT_MAX_ID];
    char term_domain[HALA_TEXT_MAX_LABEL];
    char rule_id[HALA_TEXT_MAX_LABEL];
    char surface[HALA_TEXT_MAX_MESSAGE];
} hala_text_relation_seed_entity;

typedef struct {
    uint32_t ordinal;
    uint32_t head_entity_ordinal;
    uint32_t tail_entity_ordinal;
    uint64_t byte_offset;
    uint64_t byte_length;
    char relation_type[HALA_TEXT_MAX_LABEL];
    char rule_id[HALA_TEXT_MAX_LABEL];
    char evidence_text[HALA_TEXT_MAX_MESSAGE];
} hala_text_relation_seed;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char seeding_id[HALA_TEXT_MAX_ID];
    char document_id[HALA_TEXT_MAX_ID];
    char workflow_lane[HALA_TEXT_MAX_WORKFLOW];
    char benchmark_label[HALA_TEXT_MAX_LABEL];
    char promotion_target[HALA_TEXT_MAX_LABEL];
    char vocabulary_source[HALA_TEXT_MAX_LABEL];
    char matched_term_ids[HALA_TEXT_MAX_LIST];
    char rules_seen[HALA_TEXT_MAX_LIST];
    size_t lexical_token_count;
    size_t candidate_token_count;
    size_t matched_entity_count;
    size_t seeded_relation_count;
    size_t connector_relation_count;
    double glossary_coverage_ratio;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_relation_seeding;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char trace_id[HALA_TEXT_MAX_ID];
    char document_id[HALA_TEXT_MAX_ID];
    char asset_path[HALA_TEXT_MAX_PATH];
    char scenario[HALA_TEXT_MAX_LABEL];
    char workflow_lane[HALA_TEXT_MAX_WORKFLOW];
    char benchmark_label[HALA_TEXT_MAX_LABEL];
    char promotion_target[HALA_TEXT_MAX_LABEL];
    char rules_seen[HALA_TEXT_MAX_LIST];
    const hala_text_lexical_token *tokens;
    size_t token_preview_count;
    size_t token_count;
    size_t word_count;
    size_t number_count;
    size_t punctuation_count;
    size_t symbol_count;
    size_t separator_count;
    size_t line_count;
    size_t max_token_bytes;
    char status[HALA_TEXT_MAX_LABEL];
    size_t version_trace_count;
    size_t diagnostic_trace_count;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_lexical_trace_sample_entry;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char object_id[HALA_TEXT_MAX_ID];
    char display_name[HALA_TEXT_MAX_LABEL];
    char asset_path[HALA_TEXT_MAX_PATH];
    hala_text_commitment_level commitment;
    char required_by_workflows[HALA_TEXT_MAX_LIST];
    char integration_targets[HALA_TEXT_MAX_LIST];
} hala_text_formal_object;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char object_id[HALA_TEXT_MAX_ID];
    char record_kind[HALA_TEXT_MAX_LABEL];
    char asset_path[HALA_TEXT_MAX_PATH];
    char primary_key[HALA_TEXT_MAX_LABEL];
    char field_names[HALA_TEXT_MAX_LIST];
    char integration_fields[HALA_TEXT_MAX_LIST];
    char trace_fields[HALA_TEXT_MAX_LIST];
    char notes[HALA_TEXT_MAX_MESSAGE];
} hala_text_object_semantic_contract;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char workflow_id[HALA_TEXT_MAX_WORKFLOW];
    char display_name[HALA_TEXT_MAX_LABEL];
    char required_objects[HALA_TEXT_MAX_LIST];
    char outputs[HALA_TEXT_MAX_LIST];
    hala_text_commitment_level commitment;
} hala_text_workflow_contract;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char gate_id[HALA_TEXT_MAX_ID];
    hala_text_gate_dimension dimension;
    char metric_id[HALA_TEXT_MAX_LABEL];
    char comparator[8];
    double threshold;
    char unit[HALA_TEXT_MAX_LABEL];
    char evidence_assets[HALA_TEXT_MAX_LIST];
} hala_text_acceptance_gate;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char template_id[HALA_TEXT_MAX_ID];
    char scenario[HALA_TEXT_MAX_LABEL];
    char workflow_id[HALA_TEXT_MAX_WORKFLOW];
    char asset_path[HALA_TEXT_MAX_PATH];
    hala_text_commitment_level commitment;
    char reference_profile[HALA_TEXT_MAX_LABEL];
} hala_text_template_asset;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char packet_id[HALA_TEXT_MAX_ID];
    char stage[HALA_TEXT_MAX_LABEL];
    hala_text_string_list frozen_objects;
    hala_text_string_list public_capabilities;
    hala_text_string_list internal_validation_capabilities;
    hala_text_string_list packet_acceptance_case_ids;
    hala_text_string_list supplemental_acceptance_case_ids;
    hala_text_string_list packet_acceptance_gate_ids;
    hala_text_string_list supplemental_acceptance_gate_ids;
    hala_text_string_list packet_lexical_trace_ids;
    hala_text_string_list supplemental_lexical_trace_ids;
    hala_text_string_list hardware_evaluation_lanes;
    const hala_text_workflow_service *workflow_services;
    size_t workflow_service_count;
    const hala_text_foundation_alignment_entry *shared_foundation_entries;
    size_t shared_foundation_entry_count;
    const hala_text_acceptance_threshold_entry *acceptance_threshold_entries;
    size_t acceptance_threshold_entry_count;
    const hala_text_bridge_policy_entry *external_bridge_policy_entries;
    size_t external_bridge_policy_entry_count;
    const hala_text_formal_object *formal_objects;
    size_t formal_object_count;
    const hala_text_object_semantic_contract *object_semantic_contracts;
    size_t object_semantic_contract_count;
    const hala_text_workflow_contract *workflows;
    size_t workflow_count;
    const hala_text_acceptance_gate *acceptance_gates;
    size_t acceptance_gate_count;
    const hala_text_template_asset *template_assets;
    size_t template_asset_count;
    const hala_text_runtime_binding *runtime_bindings;
    size_t runtime_binding_count;
    const hala_text_capability_commitment *capability_commitments;
    size_t capability_commitment_count;
    const hala_text_promotion_milestone *promotion_milestones;
    size_t promotion_milestone_count;
    const hala_text_external_bridge_plan *external_bridge_plans;
    size_t external_bridge_plan_count;
    const hala_text_formal_asset_return_path *formal_asset_return_paths;
    size_t formal_asset_return_path_count;
    const hala_text_dependency_alignment *dependency_alignments;
    size_t dependency_alignment_count;
    const hala_text_documentation_asset *documentation_assets;
    size_t documentation_asset_count;
    const hala_text_stage_checklist_item *stage_checklist;
    size_t stage_checklist_count;
    const hala_text_lexical_trace_sample_entry *lexical_trace_samples;
    size_t lexical_trace_sample_count;
    const hala_text_lexical_trace_sample_entry *all_lexical_trace_samples;
    size_t all_lexical_trace_sample_count;
    hala_text_string_list runtime_alignment;
    hala_text_string_list integration_targets;
    hala_text_string_list reference_profiles;
    hala_text_string_list asset_paths;
} hala_text_foundation_packet_manifest;

typedef struct {
    uint32_t schema_version;
    char version_tag[HALA_TEXT_MAX_VERSION];
    char entry_id[HALA_TEXT_MAX_ID];
    char workspace_object_kind[HALA_TEXT_MAX_LABEL];
    const hala_text_foundation_packet_manifest *foundation_packet;
    hala_text_string_list frozen_objects;
    hala_text_string_list public_capabilities;
    hala_text_string_list internal_validation_capabilities;
    hala_text_string_list packet_acceptance_case_ids;
    hala_text_string_list supplemental_acceptance_case_ids;
    hala_text_string_list packet_acceptance_gate_ids;
    hala_text_string_list supplemental_acceptance_gate_ids;
    hala_text_string_list packet_lexical_trace_ids;
    hala_text_string_list supplemental_lexical_trace_ids;
    hala_text_string_list hardware_evaluation_lanes;
    const hala_text_workflow_service *workflow_services;
    size_t workflow_service_count;
    const hala_text_foundation_alignment_entry *shared_foundation_entries;
    size_t shared_foundation_entry_count;
    const hala_text_acceptance_threshold_entry *acceptance_threshold_entries;
    size_t acceptance_threshold_entry_count;
    const hala_text_bridge_policy_entry *external_bridge_policy_entries;
    size_t external_bridge_policy_entry_count;
    const hala_text_formal_object *formal_objects;
    size_t formal_object_count;
    const hala_text_object_semantic_contract *object_semantic_contracts;
    size_t object_semantic_contract_count;
    const hala_text_workflow_contract *workflows;
    size_t workflow_count;
    const hala_text_acceptance_gate *acceptance_gates;
    size_t acceptance_gate_count;
    const hala_text_runtime_binding *runtime_bindings;
    size_t runtime_binding_count;
    const hala_text_capability_commitment *capability_commitments;
    size_t capability_commitment_count;
    const hala_text_promotion_milestone *promotion_milestones;
    size_t promotion_milestone_count;
    const hala_text_external_bridge_plan *external_bridge_plans;
    size_t external_bridge_plan_count;
    const hala_text_dependency_alignment *dependency_alignments;
    size_t dependency_alignment_count;
    const hala_text_corpus_catalog_entry *corpus_catalog;
    size_t corpus_catalog_count;
    const hala_text_task_sheet_entry *literature_tasks;
    size_t literature_task_count;
    const hala_text_term_alias_record *term_glossary;
    size_t term_glossary_count;
    const hala_text_entity_relation_sample *relation_samples;
    size_t relation_sample_count;
    const hala_text_template_asset *template_assets;
    size_t template_asset_count;
    const hala_text_documentation_asset *documentation_assets;
    size_t documentation_asset_count;
    const hala_text_stage_checklist_item *stage_checklist;
    size_t stage_checklist_count;
    const hala_text_formal_asset_return_path *formal_asset_return_paths;
    size_t formal_asset_return_path_count;
    const hala_text_lexical_trace_sample_entry *lexical_trace_samples;
    size_t lexical_trace_sample_count;
    const hala_text_acceptance_evaluation *acceptance_case_reports;
    size_t acceptance_case_report_count;
    hala_text_acceptance_evaluation acceptance_case_report_storage[HALA_TEXT_MAX_ACCEPTANCE_CASE_REPORTS];
    const hala_text_acceptance_gate_report *acceptance_gate_reports;
    size_t acceptance_gate_report_count;
    hala_text_acceptance_suite_evaluation acceptance_evaluation;
    char failing_gate_ids[HALA_TEXT_MAX_LIST];
    hala_text_string_list runtime_alignment;
    hala_text_string_list reference_profiles;
    hala_text_string_list asset_paths;
    hala_text_string_list integration_targets;
    int audit_passed;
    int passed;
    size_t diagnostics_count;
    hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
} hala_text_foundation_workspace_entry;

const char *hala_text_encoding_name(hala_text_encoding_kind kind);
const char *hala_text_format_name(hala_text_format_kind kind);
const char *hala_text_lexical_token_kind_name(hala_text_lexical_token_kind kind);
const char *hala_text_subword_piece_kind_name(hala_text_subword_piece_kind kind);
hala_text_format_kind hala_text_format_from_path(const char *path);

void hala_text_init_metadata(hala_text_metadata *metadata);
void hala_text_init_intake_report(hala_text_intake_report *report);
void hala_text_init_lexical_trace(hala_text_lexical_trace *trace);
void hala_text_init_subword_tokenization(hala_text_subword_tokenization *tokenization);
void hala_text_init_bm25_alignment(hala_text_bm25_alignment *alignment);
void hala_text_init_relation_seeding(hala_text_relation_seeding *seeding);
uint64_t hala_text_fnv1a64(const unsigned char *data, size_t size);
int hala_text_encoding_is_compatible(hala_text_encoding_kind expected,
                                     hala_text_encoding_kind observed);
double hala_text_normalized_bytes_per_character(const hala_text_normalization_report *report);
double hala_text_metadata_overhead_ratio(const hala_text_metadata *metadata);
void hala_text_file_buffer_init(hala_text_file_buffer *buffer);
void hala_text_file_buffer_reset(hala_text_file_buffer *buffer);
int hala_text_file_buffer_reserve(hala_text_file_buffer *buffer, size_t capacity);

int hala_text_read_file(const char *asset_path,
                        hala_text_file_buffer *buffer,
                        hala_text_diagnostic *diagnostics,
                        size_t *diagnostic_count,
                        size_t max_diagnostics);

int hala_text_detect_encoding(const unsigned char *bytes,
                              size_t byte_count,
                              hala_text_encoding_probe *out_probe);

int hala_text_normalize_utf8(const unsigned char *bytes,
                             size_t byte_count,
                             hala_text_encoding_kind encoding,
                             hala_text_format_kind format_kind,
                             char *out_utf8,
                             size_t out_capacity,
                             hala_text_normalization_report *out_report);

int hala_text_scan_document_buffer(const unsigned char *bytes,
                                   size_t byte_count,
                                   const char *document_id,
                                   const char *asset_path,
                                   hala_text_metadata *out_metadata,
                                   hala_text_encoding_probe *out_probe,
                                   hala_text_normalization_report *out_report,
                                   char *out_utf8,
                                   size_t out_capacity);

int hala_text_scan_document_file(const char *asset_path,
                                 const char *document_id,
                                 hala_text_file_buffer *buffer,
                                 hala_text_metadata *out_metadata,
                                 hala_text_encoding_probe *out_probe,
                                 hala_text_normalization_report *out_report,
                                 char *out_utf8,
                                 size_t out_capacity,
                                 hala_text_diagnostic *diagnostics,
                                 size_t *diagnostic_count,
                                 size_t max_diagnostics);

int hala_text_build_intake_report(const hala_text_metadata *metadata,
                                  const hala_text_encoding_probe *probe,
                                  const hala_text_normalization_report *normalization,
                                  const char *normalized_text,
                                  hala_text_intake_report *out_report);

int hala_text_scan_intake_report_file(const char *asset_path,
                                      const char *document_id,
                                      hala_text_file_buffer *buffer,
                                      hala_text_intake_report *out_report,
                                      char *out_utf8,
                                      size_t out_capacity,
                                      hala_text_diagnostic *diagnostics,
                                      size_t *diagnostic_count,
                                      size_t max_diagnostics);
int hala_text_scan_corpus_catalog_entry_intake_report(
    const hala_text_corpus_catalog_entry *entry,
    hala_text_file_buffer *buffer,
    hala_text_intake_report *out_report,
    char *out_utf8,
    size_t out_capacity,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics);
int hala_text_scan_corpus_id_intake_report(const char *corpus_id,
                                           hala_text_file_buffer *buffer,
                                           hala_text_intake_report *out_report,
                                           char *out_utf8,
                                           size_t out_capacity,
                                           hala_text_diagnostic *diagnostics,
                                           size_t *diagnostic_count,
                                           size_t max_diagnostics);

int hala_text_scan_corpus_catalog_entry(const hala_text_corpus_catalog_entry *entry,
                                        hala_text_file_buffer *buffer,
                                        hala_text_metadata *out_metadata,
                                        hala_text_encoding_probe *out_probe,
                                        hala_text_normalization_report *out_report,
                                        char *out_utf8,
                                        size_t out_capacity,
                                        hala_text_diagnostic *diagnostics,
                                        size_t *diagnostic_count,
                                        size_t max_diagnostics);

int hala_text_extract_metadata_declarations(const char *utf8_text,
                                            hala_text_format_kind format_kind,
                                            hala_text_metadata *metadata,
                                            hala_text_diagnostic *diagnostics,
                                            size_t *diagnostic_count,
                                            size_t max_diagnostics);

int hala_text_validate_catalog_entry(const hala_text_corpus_catalog_entry *entry,
                                     hala_text_diagnostic *diagnostics,
                                     size_t *diagnostic_count,
                                     size_t max_diagnostics);

int hala_text_validate_task_sheet_entry(const hala_text_task_sheet_entry *entry,
                                        hala_text_diagnostic *diagnostics,
                                        size_t *diagnostic_count,
                                        size_t max_diagnostics);

int hala_text_validate_term_alias_record(const hala_text_term_alias_record *record,
                                         hala_text_diagnostic *diagnostics,
                                         size_t *diagnostic_count,
                                         size_t max_diagnostics);

int hala_text_validate_entity_relation_sample(
    const hala_text_entity_relation_sample *sample,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics);
int hala_text_validate_lexical_trace_sample(
    const hala_text_lexical_trace_sample_entry *entry,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics);

int hala_text_validate_acceptance_case(const hala_text_acceptance_case_entry *entry,
                                       hala_text_diagnostic *diagnostics,
                                       size_t *diagnostic_count,
                                       size_t max_diagnostics);

int hala_text_validate_formal_object(const hala_text_formal_object *entry,
                                     hala_text_diagnostic *diagnostics,
                                     size_t *diagnostic_count,
                                     size_t max_diagnostics);

int hala_text_validate_object_semantic_contract(const hala_text_object_semantic_contract *entry,
                                                hala_text_diagnostic *diagnostics,
                                                size_t *diagnostic_count,
                                                size_t max_diagnostics);

int hala_text_validate_workflow_contract(const hala_text_workflow_contract *entry,
                                         hala_text_diagnostic *diagnostics,
                                         size_t *diagnostic_count,
                                         size_t max_diagnostics);

int hala_text_validate_acceptance_gate(const hala_text_acceptance_gate *entry,
                                       hala_text_diagnostic *diagnostics,
                                       size_t *diagnostic_count,
                                       size_t max_diagnostics);

int hala_text_validate_template_asset(const hala_text_template_asset *entry,
                                      hala_text_diagnostic *diagnostics,
                                      size_t *diagnostic_count,
                                      size_t max_diagnostics);

const hala_text_corpus_catalog_entry *hala_text_corpus_catalog_entries(size_t *count);
const hala_text_task_sheet_entry *hala_text_task_sheet_entries(size_t *count);
const hala_text_term_alias_record *hala_text_term_alias_records(size_t *count);
const hala_text_entity_relation_sample *hala_text_entity_relation_samples(size_t *count);
const hala_text_lexical_trace_sample_entry *hala_text_rule_lexical_trace_samples(size_t *count);
const hala_text_acceptance_case_entry *hala_text_acceptance_cases(size_t *count);
const hala_text_formal_object *hala_text_formal_objects(size_t *count);
const hala_text_object_semantic_contract *hala_text_object_semantic_contracts(size_t *count);
const hala_text_workflow_contract *hala_text_workflow_contracts(size_t *count);
const hala_text_acceptance_gate *hala_text_acceptance_gates(size_t *count);
const hala_text_template_asset *hala_text_template_assets(size_t *count);
const hala_text_foundation_packet_manifest *hala_text_foundation_packet(void);
const hala_text_workflow_service *hala_text_workflow_services(size_t *count);
const hala_text_foundation_alignment_entry *hala_text_shared_foundation_entries(size_t *count);
const hala_text_acceptance_threshold_entry *hala_text_acceptance_threshold_entries(size_t *count);
const hala_text_bridge_policy_entry *hala_text_external_bridge_policy_entries(size_t *count);

const hala_text_runtime_binding *hala_text_runtime_bindings(size_t *count);
const hala_text_capability_commitment *hala_text_capability_commitments(size_t *count);
const hala_text_promotion_milestone *hala_text_promotion_milestones(size_t *count);
const hala_text_external_bridge_plan *hala_text_external_bridge_plans(size_t *count);
const hala_text_formal_asset_return_path *hala_text_formal_asset_return_paths(size_t *count);
const hala_text_dependency_alignment *hala_text_dependency_alignments(size_t *count);
const hala_text_documentation_asset *hala_text_documentation_assets(size_t *count);
const hala_text_stage_checklist_item *hala_text_stage_checklist(size_t *count);
void hala_text_init_foundation_workspace_entry(hala_text_foundation_workspace_entry *entry);

int hala_text_validate_runtime_binding(const hala_text_runtime_binding *entry,
                                       hala_text_diagnostic *diagnostics,
                                       size_t *diagnostic_count,
                                       size_t max_diagnostics);
int hala_text_validate_workflow_service(const hala_text_workflow_service *entry,
                                        hala_text_diagnostic *diagnostics,
                                        size_t *diagnostic_count,
                                        size_t max_diagnostics);
int hala_text_validate_foundation_alignment_entry(
    const hala_text_foundation_alignment_entry *entry,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics);
int hala_text_validate_acceptance_threshold_entry(
    const hala_text_acceptance_threshold_entry *entry,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics);
int hala_text_validate_bridge_policy_entry(const hala_text_bridge_policy_entry *entry,
                                           hala_text_diagnostic *diagnostics,
                                           size_t *diagnostic_count,
                                           size_t max_diagnostics);

int hala_text_validate_capability_commitment(const hala_text_capability_commitment *entry,
                                             hala_text_diagnostic *diagnostics,
                                             size_t *diagnostic_count,
                                             size_t max_diagnostics);

int hala_text_validate_promotion_milestone(const hala_text_promotion_milestone *entry,
                                           hala_text_diagnostic *diagnostics,
                                           size_t *diagnostic_count,
                                           size_t max_diagnostics);

int hala_text_validate_external_bridge_plan(const hala_text_external_bridge_plan *entry,
                                            hala_text_diagnostic *diagnostics,
                                            size_t *diagnostic_count,
                                            size_t max_diagnostics);

int hala_text_validate_formal_asset_return_path(const hala_text_formal_asset_return_path *entry,
                                                hala_text_diagnostic *diagnostics,
                                                size_t *diagnostic_count,
                                                size_t max_diagnostics);

int hala_text_audit_workspace_formal_asset_return_paths(
    const hala_text_formal_asset_return_path *entries,
    size_t entry_count,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics);

int hala_text_audit_foundation_bridge_bindings(
    const hala_text_corpus_catalog_entry *catalog_entries,
    size_t catalog_count,
    const hala_text_task_sheet_entry *task_entries,
    size_t task_count,
    const hala_text_external_bridge_plan *bridge_entries,
    size_t bridge_count,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics);

int hala_text_validate_dependency_alignment(const hala_text_dependency_alignment *entry,
                                            hala_text_diagnostic *diagnostics,
                                            size_t *diagnostic_count,
                                            size_t max_diagnostics);

int hala_text_validate_documentation_asset(const hala_text_documentation_asset *entry,
                                           hala_text_diagnostic *diagnostics,
                                           size_t *diagnostic_count,
                                           size_t max_diagnostics);

int hala_text_validate_stage_checklist_item(const hala_text_stage_checklist_item *entry,
                                            hala_text_diagnostic *diagnostics,
                                            size_t *diagnostic_count,
                                            size_t max_diagnostics);

int hala_text_audit_foundation_tables(hala_text_diagnostic *diagnostics,
                                      size_t *diagnostic_count,
                                      size_t max_diagnostics);

int hala_text_evaluate_acceptance_case(const hala_text_acceptance_case_entry *entry,
                                       const hala_text_metadata *metadata,
                                       const hala_text_encoding_probe *probe,
                                       const hala_text_normalization_report *report,
                                       const char *utf8_text,
                                       hala_text_acceptance_evaluation *out_evaluation);

int hala_text_evaluate_acceptance_suite(int public_only,
                                        hala_text_file_buffer *buffer,
                                        hala_text_acceptance_evaluation *case_reports,
                                        size_t *case_report_count,
                                        size_t max_case_reports,
                                        hala_text_acceptance_suite_evaluation *out_evaluation);

int hala_text_build_foundation_workspace_entry(
    hala_text_file_buffer *buffer,
    hala_text_acceptance_evaluation *case_reports,
    size_t *case_report_count,
    size_t max_case_reports,
    hala_text_foundation_workspace_entry *out_entry);

const hala_text_corpus_catalog_entry *
hala_text_foundation_workspace_entry_catalog_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *corpus_id);
const hala_text_task_sheet_entry *
hala_text_foundation_workspace_entry_task_sheet_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *task_id);
const hala_text_term_alias_record *
hala_text_foundation_workspace_entry_term_alias_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *term_id);
const hala_text_entity_relation_sample *
hala_text_foundation_workspace_entry_relation_sample_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *sample_id);
const hala_text_template_asset *
hala_text_foundation_workspace_entry_template_asset_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *template_id);
const hala_text_runtime_binding *
hala_text_foundation_workspace_entry_runtime_binding_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *binding_id);
const hala_text_capability_commitment *
hala_text_foundation_workspace_entry_capability_commitment_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *capability_id);
const hala_text_promotion_milestone *
hala_text_foundation_workspace_entry_promotion_milestone_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *milestone_id);
const hala_text_dependency_alignment *
hala_text_foundation_workspace_entry_dependency_alignment_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *relation_id);
const hala_text_documentation_asset *
hala_text_foundation_workspace_entry_documentation_asset_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *document_id);
const hala_text_external_bridge_plan *
hala_text_foundation_workspace_entry_external_bridge_plan_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *bridge_id);
const hala_text_formal_asset_return_path *
hala_text_foundation_workspace_entry_formal_asset_return_path_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *asset_id);
const hala_text_stage_checklist_item *
hala_text_foundation_workspace_entry_stage_checklist_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *checklist_id);
const hala_text_lexical_trace_sample_entry *
hala_text_foundation_workspace_entry_lexical_trace_sample_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *trace_id);
const hala_text_acceptance_evaluation *
hala_text_foundation_workspace_entry_acceptance_case_report_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *case_id);
const hala_text_acceptance_gate_report *
hala_text_foundation_workspace_entry_acceptance_gate_report_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *gate_id);

int hala_text_run_acceptance_case(const hala_text_acceptance_case_entry *entry,
                                  hala_text_file_buffer *buffer,
                                  hala_text_metadata *out_metadata,
                                  hala_text_encoding_probe *out_probe,
                                  hala_text_normalization_report *out_report,
                                  char *out_utf8,
                                  size_t out_capacity,
                                  hala_text_acceptance_evaluation *out_evaluation,
                                  hala_text_diagnostic *diagnostics,
                                  size_t *diagnostic_count,
                                  size_t max_diagnostics);

int hala_text_rule_lexical_trace_utf8(const char *utf8_text,
                                      const char *document_id,
                                      hala_text_lexical_token *tokens,
                                      size_t *token_count,
                                      size_t max_tokens,
                                      hala_text_lexical_trace *out_trace);

int hala_text_subword_tokenize_utf8(const char *utf8_text,
                                    const char *document_id,
                                    hala_text_subword_piece *pieces,
                                    size_t *piece_count,
                                    size_t max_pieces,
                                    hala_text_subword_tokenization *out_tokenization);

int hala_text_align_bm25_query_utf8(const hala_text_retrieval_document_input *documents,
                                    size_t document_count,
                                    const char *query_utf8,
                                    hala_text_inverted_index_term *terms,
                                    size_t *term_count,
                                    size_t max_terms,
                                    hala_text_inverted_index_posting *postings,
                                    size_t *posting_count,
                                    size_t max_postings,
                                    hala_text_bm25_hit *hits,
                                    size_t *hit_count,
                                    size_t max_hits,
                                    hala_text_bm25_alignment *out_alignment);

int hala_text_seed_entity_relations_utf8(const char *utf8_text,
                                         const char *document_id,
                                         hala_text_relation_seed_entity *entities,
                                         size_t *entity_count,
                                         size_t max_entities,
                                         hala_text_relation_seed *relations,
                                         size_t *relation_count,
                                         size_t max_relations,
                                         hala_text_relation_seeding *out_seeding);
