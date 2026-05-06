#pragma once

#include "hala_memory.h"
#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_BIO_ID_MAX                 128
#define HALA_BIO_DESC_MAX               256
#define HALA_BIO_TEXT_MAX               256
#define HALA_BIO_PATH_MAX               512
#define HALA_BIO_VERSION_MAX            64
#define HALA_BIO_UNIT_MAX               32
#define HALA_BIO_ENCODING_MAX           64
#define HALA_BIO_PRECISION_MAX          32
#define HALA_BIO_METADATA_MAX           64
#define HALA_BIO_DIAGNOSTIC_MAX         64
#define HALA_BIO_SAMPLE_ENTRY_MAX       32
#define HALA_BIO_KMER_MAX               64
#define HALA_BIO_WORKFLOW_ID_MAX        4
#define HALA_BIO_INTEGRATION_TARGET_MAX 4
#define HALA_BIO_ARCHIVE_SCOPE_MAX      4
#define HALA_BIO_WORKFLOW_OBJECT_MAX    4

typedef enum {
    HALA_BIO_MOLECULE_UNKNOWN = 0,
    HALA_BIO_MOLECULE_DNA     = 1,
    HALA_BIO_MOLECULE_RNA     = 2,
    HALA_BIO_MOLECULE_PROTEIN = 3
} hala_bio_molecule_t;

typedef enum {
    HALA_BIO_FORMAT_UNKNOWN                  = 0,
    HALA_BIO_FORMAT_FASTA                    = 1,
    HALA_BIO_FORMAT_FASTQ                    = 2,
    HALA_BIO_FORMAT_SAM                      = 3,
    HALA_BIO_FORMAT_BAM                      = 4,
    HALA_BIO_FORMAT_CRAM                     = 5,
    HALA_BIO_FORMAT_VCF                      = 6,
    HALA_BIO_FORMAT_BCF                      = 7,
    HALA_BIO_FORMAT_FASTA_INDEX              = 8,
    HALA_BIO_FORMAT_GZIP_INDEX               = 9,
    HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO      = 10,
    HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY = 11,
    HALA_BIO_FORMAT_QC_REPORT                 = 12,
    HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE    = 13
} hala_bio_format_t;

typedef enum {
    HALA_BIO_SUPPORT_NONE               = 0,
    HALA_BIO_SUPPORT_INTERNAL_VALIDATE  = 1,
    HALA_BIO_SUPPORT_FORMAL_PUBLIC      = 2
} hala_bio_support_level_t;

typedef enum {
    HALA_BIO_COMMITMENT_UNKNOWN             = 0,
    HALA_BIO_COMMITMENT_INTERNAL_VALIDATION = 1,
    HALA_BIO_COMMITMENT_PUBLIC_FREEZE       = 2,
    HALA_BIO_COMMITMENT_MAINLINE_READY      = 3
} hala_bio_commitment_level_t;

typedef enum {
    HALA_BIO_ASSET_UNKNOWN                    = 0,
    HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY  = 1,
    HALA_BIO_ASSET_QC_REPORT                  = 2,
    HALA_BIO_ASSET_SEQUENCE_BATCH             = 3,
    HALA_BIO_ASSET_INDEX_REPOSITORY           = 4,
    HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE     = 5
} hala_bio_asset_kind_t;

typedef enum {
    HALA_BIO_SCENARIO_UNKNOWN                   = 0,
    HALA_BIO_SCENARIO_GENOME_VARIANT_ANALYSIS   = 1,
    HALA_BIO_SCENARIO_TRANSCRIPTOME_SINGLE_CELL = 2,
    HALA_BIO_SCENARIO_PROTEOME_REFERENCE        = 3
} hala_bio_scenario_t;

typedef enum {
    HALA_BIO_OBJECT_UNKNOWN                    = 0,
    HALA_BIO_OBJECT_SEQUENCE_BATCH             = 1,
    HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY  = 2,
    HALA_BIO_OBJECT_QC_REPORT                  = 3,
    HALA_BIO_OBJECT_INDEX_REPOSITORY           = 4,
    HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE     = 5,
    HALA_BIO_OBJECT_RAW_ALIGNMENT              = 6,
    HALA_BIO_OBJECT_RAW_VARIANT                = 7,
    HALA_BIO_OBJECT_RAW_INDEX                  = 8
} hala_bio_object_kind_t;

typedef struct {
    char key[HALA_BIO_ID_MAX];
    char value[HALA_BIO_TEXT_MAX];
} hala_bio_metadata_entry_t;

typedef struct {
    int64_t       timestamp_us;
    hala_status_t status;
    char          tag[HALA_BIO_ID_MAX];
    char          message[HALA_BIO_TEXT_MAX];
} hala_bio_diagnostic_entry_t;

typedef struct {
    hala_bio_format_t         format;
    const char*               name;
    hala_bio_support_level_t  read_level;
    hala_bio_support_level_t  write_level;
    bool                      sequence_payload;
    bool                      index_payload;
    bool                      alignment_payload;
    bool                      variant_payload;
} hala_bio_format_capability_t;

typedef struct {
    int32_t             index;
    hala_bio_scenario_t scenario;
    hala_bio_format_t   format;
    hala_bio_molecule_t molecule;
    const char*         name;
    const char*         text;
} hala_bio_acceptance_fixture_t;

typedef struct {
    hala_bio_object_kind_t    object_kind;
    hala_bio_asset_kind_t     asset_kind;
    hala_bio_format_t         format;
    hala_bio_object_kind_t    promoted_object_kind;
    hala_bio_asset_kind_t     promoted_asset_kind;
    hala_bio_support_level_t  read_level;
    hala_bio_support_level_t  write_level;
    hala_bio_molecule_t       molecule;
    hala_bio_commitment_level_t commitment;
    bool                      formal_asset;
    bool                      external_bridge_required;
    int32_t                   workflow_lane_count;
    const char*               workflow_lanes[HALA_BIO_WORKFLOW_ID_MAX];
    char                      route_id[HALA_BIO_ID_MAX];
    char                      source_name[HALA_BIO_PATH_MAX];
    char                      asset_id[HALA_BIO_ID_MAX];
    char                      asset_version[HALA_BIO_VERSION_MAX];
    char                      source_asset_id[HALA_BIO_ID_MAX];
    char                      source_asset_version[HALA_BIO_VERSION_MAX];
    char                      diagnostic_tag[HALA_BIO_ID_MAX];
    char                      diagnostic_message[HALA_BIO_TEXT_MAX];
} hala_bio_input_route_t;

typedef struct {
    hala_bio_format_t           format;
    const char*                 route_id;
    hala_bio_object_kind_t      object_kind;
    hala_bio_asset_kind_t       asset_kind;
    hala_bio_object_kind_t      promoted_object_kind;
    hala_bio_asset_kind_t       promoted_asset_kind;
    hala_bio_commitment_level_t commitment;
    hala_bio_support_level_t    read_level;
    hala_bio_support_level_t    write_level;
    bool                        formal_asset;
    bool                        external_bridge_required;
    const char*                 workflow_lanes[HALA_BIO_WORKFLOW_ID_MAX];
    int32_t                     workflow_lane_count;
    const char*                 diagnostic_tag;
    const char*                 diagnostic_message;
} hala_bio_input_route_contract_t;

typedef struct {
    char                      sample_id[HALA_BIO_ID_MAX];
    char                      subject_id[HALA_BIO_ID_MAX];
    char                      specimen_id[HALA_BIO_ID_MAX];
    char                      library_id[HALA_BIO_ID_MAX];
    char                      assay_name[HALA_BIO_TEXT_MAX];
    char                      platform_name[HALA_BIO_TEXT_MAX];
    char                      run_id[HALA_BIO_ID_MAX];
    char                      source_uri[HALA_BIO_PATH_MAX];
    hala_bio_metadata_entry_t entries[HALA_BIO_SAMPLE_ENTRY_MAX];
    int32_t                   entry_count;
} hala_bio_sample_metadata_record_t;

typedef struct {
    char                          asset_id[HALA_BIO_ID_MAX];
    char                          asset_version[HALA_BIO_VERSION_MAX];
    char                          workspace_path[HALA_BIO_PATH_MAX];
    hala_bio_sample_metadata_record_t* records;
    int32_t                       record_count;
    int32_t                       record_capacity;
    hala_bio_diagnostic_entry_t   diagnostics[HALA_BIO_DIAGNOSTIC_MAX];
    int32_t                       diagnostic_count;
} hala_bio_sample_metadata_directory_t;

typedef struct {
    char                record_id[HALA_BIO_ID_MAX];
    char                sample_id[HALA_BIO_ID_MAX];
    char                description[HALA_BIO_DESC_MAX];
    char                source_name[HALA_BIO_PATH_MAX];
    int64_t             source_line;
    int64_t             ordinal;
    hala_bio_molecule_t molecule;
    size_t              length;
    const char*         sequence;
    const char*         quality;
    int32_t             quality_offset;
    double              gc_fraction;
    double              mean_quality;
    uint64_t            ambiguous_bases;
} hala_bio_sequence_record_t;

typedef struct {
    hala_pool_t*                pool;
    char                        asset_id[HALA_BIO_ID_MAX];
    char                        asset_version[HALA_BIO_VERSION_MAX];
    char                        source_uri[HALA_BIO_PATH_MAX];
    hala_bio_format_t           source_format;
    int32_t                     quality_offset;
    hala_bio_sequence_record_t* records;
    int32_t                     record_count;
    int32_t                     record_capacity;
    hala_bio_metadata_entry_t   metadata[HALA_BIO_METADATA_MAX];
    int32_t                     metadata_count;
    hala_bio_diagnostic_entry_t diagnostics[HALA_BIO_DIAGNOSTIC_MAX];
    int32_t                     diagnostic_count;
} hala_bio_sequence_batch_t;

typedef struct {
    char                        asset_id[HALA_BIO_ID_MAX];
    char                        asset_version[HALA_BIO_VERSION_MAX];
    char                        source_asset_id[HALA_BIO_ID_MAX];
    char                        source_asset_version[HALA_BIO_VERSION_MAX];
    hala_bio_format_t           source_format;
    hala_bio_molecule_t         dominant_molecule;
    int32_t                     total_records;
    int64_t                     total_bases;
    int64_t                     min_length;
    int64_t                     max_length;
    double                      mean_length;
    double                      gc_fraction;
    double                      mean_quality;
    uint64_t                    q20_bases;
    uint64_t                    q30_bases;
    uint64_t                    ambiguous_bases;
    hala_bio_metadata_entry_t   metadata[HALA_BIO_METADATA_MAX];
    int32_t                     metadata_count;
    hala_bio_diagnostic_entry_t diagnostics[HALA_BIO_DIAGNOSTIC_MAX];
    int32_t                     diagnostic_count;
} hala_bio_qc_report_t;

typedef struct {
    int32_t record_index;
    int32_t offset;
} hala_bio_kmer_match_t;

typedef struct {
    int32_t record_index;
    int32_t offset;
    int32_t next_hit;
} hala_bio_kmer_hit_t;

typedef struct {
    uint64_t hash;
    const char* kmer;
    uint32_t count;
    int32_t  first_hit;
    int32_t  last_hit;
} hala_bio_kmer_bucket_t;

typedef struct {
    hala_pool_t*                pool;
    char                        asset_id[HALA_BIO_ID_MAX];
    char                        asset_version[HALA_BIO_VERSION_MAX];
    char                        source_asset_id[HALA_BIO_ID_MAX];
    char                        source_asset_version[HALA_BIO_VERSION_MAX];
    char                        build_trace[HALA_BIO_TEXT_MAX];
    int64_t                     built_at_us;
    hala_bio_molecule_t         molecule;
    int32_t                     kmer_length;
    int32_t                     sequence_count;
    int64_t                     total_bases;
    uint64_t                    total_kmers;
    uint64_t                    distinct_kmers;
    int32_t*                    slots;
    int32_t                     slot_count;
    hala_bio_kmer_bucket_t*     buckets;
    int32_t                     bucket_count;
    int32_t                     bucket_capacity;
    hala_bio_kmer_hit_t*        hits;
    int32_t                     hit_count;
    int32_t                     hit_capacity;
    hala_bio_metadata_entry_t   metadata[HALA_BIO_METADATA_MAX];
    int32_t                     metadata_count;
    hala_bio_diagnostic_entry_t diagnostics[HALA_BIO_DIAGNOSTIC_MAX];
    int32_t                     diagnostic_count;
} hala_bio_index_repository_t;

typedef struct {
    char                        asset_id[HALA_BIO_ID_MAX];
    char                        asset_version[HALA_BIO_VERSION_MAX];
    hala_bio_format_t           source_format;
    char                        package_name[HALA_BIO_TEXT_MAX];
    char                        reference_name[HALA_BIO_TEXT_MAX];
    char                        schema_version[HALA_BIO_VERSION_MAX];
    char                        unit_name[HALA_BIO_UNIT_MAX];
    char                        encoding_name[HALA_BIO_ENCODING_MAX];
    char                        precision_name[HALA_BIO_PRECISION_MAX];
    hala_bio_metadata_entry_t   metadata[HALA_BIO_METADATA_MAX];
    int32_t                     metadata_count;
    hala_bio_diagnostic_entry_t diagnostics[HALA_BIO_DIAGNOSTIC_MAX];
    int32_t                     diagnostic_count;
} hala_bio_variant_result_package_t;

typedef struct {
    hala_bio_asset_kind_t asset_kind;
    hala_bio_format_t     format;
    uint64_t              digest_fnv1a64;
    size_t                serialized_size;
    int32_t               item_count;
    int32_t               metadata_count;
    int32_t               diagnostic_count;
    int64_t               total_bases;
    char                  asset_id[HALA_BIO_ID_MAX];
    char                  asset_version[HALA_BIO_VERSION_MAX];
    char                  source_asset_id[HALA_BIO_ID_MAX];
    char                  source_asset_version[HALA_BIO_VERSION_MAX];
    char                  build_trace[HALA_BIO_TEXT_MAX];
} hala_bio_asset_digest_t;

typedef struct {
    hala_bio_asset_kind_t asset_kind;
    hala_bio_format_t     format;
    uint64_t              left_digest_fnv1a64;
    uint64_t              right_digest_fnv1a64;
    size_t                left_serialized_size;
    size_t                right_serialized_size;
    int32_t               difference_count;
    bool                  asset_id_equal;
    bool                  asset_version_equal;
    bool                  source_asset_id_equal;
    bool                  source_asset_version_equal;
    bool                  payload_equal;
    char                  diagnostic_tag[HALA_BIO_ID_MAX];
    char                  diagnostic_message[HALA_BIO_TEXT_MAX];
} hala_bio_asset_compare_result_t;

typedef struct {
    hala_bio_input_route_t                route;
    hala_bio_sequence_batch_t*            sequence_batch;
    hala_bio_sample_metadata_directory_t* sample_metadata_directory;
    hala_bio_qc_report_t                  qc_report;
    bool                                  qc_report_ready;
    hala_bio_index_repository_t*          index_repository;
    hala_bio_variant_result_package_t     variant_result_package;
    bool                                  variant_result_package_ready;
    hala_bio_diagnostic_entry_t           diagnostics[HALA_BIO_DIAGNOSTIC_MAX];
    int32_t                               diagnostic_count;
} hala_bio_intake_bundle_t;

typedef struct {
    hala_bio_object_kind_t      object_kind;
    hala_bio_asset_kind_t       asset_kind;
    hala_bio_format_t           format;
    hala_bio_commitment_level_t commitment;
    bool                        ready;
    bool                        formal_asset;
    hala_status_t               status;
    int32_t                     item_count;
    int64_t                     total_bases;
    int32_t                     metadata_count;
    int32_t                     diagnostic_count;
    char                        asset_id[HALA_BIO_ID_MAX];
    char                        asset_version[HALA_BIO_VERSION_MAX];
    char                        source_asset_id[HALA_BIO_ID_MAX];
    char                        source_asset_version[HALA_BIO_VERSION_MAX];
    char                        workspace_path[HALA_BIO_PATH_MAX];
    char                        build_trace[HALA_BIO_TEXT_MAX];
    char                        diagnostic_tag[HALA_BIO_ID_MAX];
    char                        diagnostic_message[HALA_BIO_TEXT_MAX];
} hala_bio_intake_asset_status_t;

typedef struct {
    const char*            public_sample_id;
    const char*            display_name;
    hala_bio_object_kind_t object_kind;
    const char*            template_id;
    const char*            workflow_ids[HALA_BIO_WORKFLOW_ID_MAX];
    int32_t                workflow_count;
    const char*            integration_targets[HALA_BIO_INTEGRATION_TARGET_MAX];
    int32_t                integration_target_count;
    const char*            archive_scope[HALA_BIO_ARCHIVE_SCOPE_MAX];
    int32_t                archive_scope_count;
    const char*            archive_asset_path;
    const char*            workspace_path;
} hala_bio_public_formal_output_t;

typedef struct {
    const char*            sample_id;
    const char*            title;
    hala_bio_format_t      format;
    hala_bio_molecule_t    molecule;
    const char*            workflow_role;
    hala_bio_object_kind_t expected_object_kind;
    hala_bio_asset_kind_t  expected_asset_kind;
    const char*            source_archive_record_id;
    int32_t                expected_record_count;
    int64_t                expected_total_bases;
    uint64_t               expected_ambiguous_bases;
    bool                   expected_bridge_required;
    const char*            template_id;
    const char*            workspace_path;
    const char*            workflow_lanes[HALA_BIO_WORKFLOW_ID_MAX];
    int32_t                workflow_lane_count;
} hala_bio_public_formal_output_sample_t;

typedef struct {
    const char* entry_id;
    const char* packet_id;
    const char* asset_path;
    const char* const*                   public_sample_ids;
    int32_t                              public_sample_id_count;
    const char* const*                   acceptance_sample_ids;
    int32_t                              acceptance_sample_id_count;
    const hala_bio_public_formal_output_t* formal_output_inventory;
    int32_t                              formal_output_inventory_count;
    const char* const*                   integration_targets;
    int32_t                              integration_target_count;
} hala_bio_public_workspace_entry_t;

typedef struct {
    const char* const* functional;
    int32_t            functional_count;
    const char* const* performance;
    int32_t            performance_count;
    const char* const* diagnostic;
    int32_t            diagnostic_count;
    const char* const* documentation;
    int32_t            documentation_count;
    const char* const* template_items;
    int32_t            template_item_count;
    const char* const* asset_archive;
    int32_t            asset_archive_count;
    const char* const* public_sample;
    int32_t            public_sample_count;
    const char* const* public_capabilities;
    int32_t            public_capability_count;
    const char* const* internal_validation_capabilities;
    int32_t            internal_validation_capability_count;
} hala_bio_public_delivery_coverage_t;

typedef struct {
    const char* gate_id;
    bool        passed;
} hala_bio_public_freeze_gate_status_t;

typedef struct {
    const char*                                  packet_id;
    const char*                                  stage;
    const char*                                  status;
    int32_t                                      public_capability_count;
    int32_t                                      internal_validation_capability_count;
    int32_t                                      formal_object_count;
    int32_t                                      workflow_count;
    int32_t                                      stage_deliverable_count;
    int32_t                                      acceptance_sample_count;
    int32_t                                      public_sample_count;
    int32_t                                      archive_record_count;
    int32_t                                      workflow_asset_pack_count;
    int32_t                                      external_bridge_count;
    int32_t                                      promotion_rule_count;
    int32_t                                      shared_foundation_alignment_count;
    int32_t                                      integration_target_count;
    double                                       public_capability_coverage_ratio;
    double                                       internal_validation_coverage_ratio;
    double                                       formal_object_coverage_ratio;
    double                                       workflow_coverage_ratio;
    double                                       stage_deliverable_coverage_ratio;
    double                                       acceptance_sample_coverage_ratio;
    double                                       public_sample_coverage_ratio;
    double                                       archive_record_coverage_ratio;
    double                                       workflow_asset_pack_coverage_ratio;
    double                                       bridge_exit_coverage_ratio;
    double                                       shared_foundation_alignment_ratio;
    double                                       integration_target_coverage_ratio;
    const hala_bio_public_freeze_gate_status_t* gate_statuses;
    int32_t                                      gate_status_count;
    const char* const*                          blocking_items;
    int32_t                                      blocking_item_count;
    bool                                         promotion_ready;
} hala_bio_public_freeze_readiness_report_t;

typedef struct {
    hala_bio_object_kind_t object_kind;
    const char*            display_name;
    const char*            asset_path;
    hala_bio_commitment_level_t commitment;
    const char*            required_by_workflows[HALA_BIO_WORKFLOW_ID_MAX];
    int32_t                required_workflow_count;
    const char*            integration_targets[HALA_BIO_INTEGRATION_TARGET_MAX];
    int32_t                integration_target_count;
} hala_bio_formal_object_contract_t;

typedef struct {
    const char*            pack_id;
    const char*            display_name;
    const char*            asset_path;
    hala_bio_commitment_level_t commitment;
    const char*            required_by_workflows[HALA_BIO_WORKFLOW_ID_MAX];
    int32_t                required_workflow_count;
    const char*            integration_targets[HALA_BIO_INTEGRATION_TARGET_MAX];
    int32_t                integration_target_count;
} hala_bio_formal_asset_pack_t;

typedef struct {
    const char*              workflow_id;
    const char*              display_name;
    hala_bio_object_kind_t   required_objects[HALA_BIO_WORKFLOW_OBJECT_MAX];
    int32_t                  required_object_count;
    hala_bio_object_kind_t   outputs[HALA_BIO_WORKFLOW_OBJECT_MAX];
    int32_t                  output_count;
    hala_bio_commitment_level_t commitment;
} hala_bio_workflow_contract_t;

typedef struct {
    const char*                   bridge_id;
    const char*                   upstream;
    const char*                   scope;
    hala_bio_commitment_level_t   commitment;
    const char*                   replacement_plan;
    const char*                   exit_condition;
} hala_bio_external_bridge_t;

typedef struct {
    const char*                   capability_id;
    hala_bio_commitment_level_t   current_commitment;
    hala_bio_commitment_level_t   target_commitment;
    const char*                   target_stage;
    const char*                   condition;
} hala_bio_promotion_rule_t;

typedef struct {
    const char*                   deliverable_id;
    const char*                   category;
    const char*                   asset_path;
    const char*                   stage;
    hala_bio_commitment_level_t   commitment;
    const char* const*            audience;
    int32_t                       audience_count;
} hala_bio_stage_deliverable_t;

typedef struct {
    const char* key;
    const char* value;
} hala_bio_alignment_entry_t;

HALA_EXPORT const char* hala_bio_molecule_name(hala_bio_molecule_t molecule);
HALA_EXPORT const char* hala_bio_format_name(hala_bio_format_t format);
HALA_EXPORT const char* hala_bio_support_level_name(hala_bio_support_level_t level);
HALA_EXPORT const char* hala_bio_commitment_level_name(hala_bio_commitment_level_t level);
HALA_EXPORT const char* hala_bio_asset_kind_name(hala_bio_asset_kind_t kind);
HALA_EXPORT const char* hala_bio_scenario_name(hala_bio_scenario_t scenario);
HALA_EXPORT const char* hala_bio_object_kind_name(hala_bio_object_kind_t kind);
HALA_EXPORT const hala_bio_format_capability_t* hala_bio_format_capability(hala_bio_format_t format);
HALA_EXPORT int32_t hala_bio_input_route_contract_count(void);
HALA_EXPORT const hala_bio_input_route_contract_t* hala_bio_input_route_contract_get(int32_t index);
HALA_EXPORT const hala_bio_input_route_contract_t* hala_bio_input_route_contract_find(
    hala_bio_format_t format);
HALA_EXPORT int32_t hala_bio_acceptance_fixture_count(void);
HALA_EXPORT const hala_bio_acceptance_fixture_t* hala_bio_acceptance_fixture_get(int32_t index);
HALA_EXPORT int32_t hala_bio_public_capability_count(void);
HALA_EXPORT const char* hala_bio_public_capability_get(int32_t index);
HALA_EXPORT const char* hala_bio_public_capability_find(const char* capability_id);
HALA_EXPORT int32_t hala_bio_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_bio_internal_validation_capability_get(int32_t index);
HALA_EXPORT const char* hala_bio_internal_validation_capability_find(const char* capability_id);
HALA_EXPORT int32_t hala_bio_public_sample_id_count(void);
HALA_EXPORT const char* hala_bio_public_sample_id_get(int32_t index);
HALA_EXPORT const char* hala_bio_public_sample_id_find(const char* sample_id);
HALA_EXPORT int32_t hala_bio_acceptance_sample_id_count(void);
HALA_EXPORT const char* hala_bio_acceptance_sample_id_get(int32_t index);
HALA_EXPORT const char* hala_bio_acceptance_sample_id_find(const char* sample_id);
HALA_EXPORT int32_t hala_bio_external_bridge_count(void);
HALA_EXPORT const hala_bio_external_bridge_t* hala_bio_external_bridge_get(int32_t index);
HALA_EXPORT const hala_bio_external_bridge_t* hala_bio_external_bridge_find(const char* bridge_id);
HALA_EXPORT int32_t hala_bio_promotion_rule_count(void);
HALA_EXPORT const hala_bio_promotion_rule_t* hala_bio_promotion_rule_get(int32_t index);
HALA_EXPORT const hala_bio_promotion_rule_t* hala_bio_promotion_rule_find(const char* capability_id);
HALA_EXPORT int32_t hala_bio_stage_deliverable_count(void);
HALA_EXPORT const hala_bio_stage_deliverable_t* hala_bio_stage_deliverable_get(int32_t index);
HALA_EXPORT const hala_bio_stage_deliverable_t* hala_bio_stage_deliverable_find(
    const char* deliverable_id);
HALA_EXPORT int32_t hala_bio_shared_foundation_alignment_count(void);
HALA_EXPORT const hala_bio_alignment_entry_t* hala_bio_shared_foundation_alignment_get(int32_t index);
HALA_EXPORT const hala_bio_alignment_entry_t* hala_bio_shared_foundation_alignment_find(
    const char* key);
HALA_EXPORT int32_t hala_bio_public_formal_output_count(void);
HALA_EXPORT const hala_bio_public_formal_output_t* hala_bio_public_formal_output_get(int32_t index);
HALA_EXPORT const hala_bio_public_formal_output_t* hala_bio_public_formal_output_find(
    const char* public_sample_id,
    hala_bio_object_kind_t object_kind);
HALA_EXPORT int32_t hala_bio_public_formal_output_sample_count(void);
HALA_EXPORT const hala_bio_public_formal_output_sample_t* hala_bio_public_formal_output_sample_get(
    int32_t index);
HALA_EXPORT const hala_bio_public_formal_output_sample_t* hala_bio_public_formal_output_sample_find(
    const char* sample_id);
HALA_EXPORT int32_t hala_bio_public_formal_output_sample_id_count(void);
HALA_EXPORT const char* hala_bio_public_formal_output_sample_id_get(int32_t index);
HALA_EXPORT const char* hala_bio_public_formal_output_sample_id_find(const char* sample_id);
HALA_EXPORT int32_t hala_bio_formal_object_contract_count(void);
HALA_EXPORT const hala_bio_formal_object_contract_t* hala_bio_formal_object_contract_get(int32_t index);
HALA_EXPORT const hala_bio_formal_object_contract_t* hala_bio_formal_object_contract_find(
    hala_bio_object_kind_t object_kind);
HALA_EXPORT int32_t hala_bio_formal_asset_pack_count(void);
HALA_EXPORT const hala_bio_formal_asset_pack_t* hala_bio_formal_asset_pack_get(int32_t index);
HALA_EXPORT const hala_bio_formal_asset_pack_t* hala_bio_formal_asset_pack_find(const char* pack_id);
HALA_EXPORT int32_t hala_bio_workflow_contract_count(void);
HALA_EXPORT const hala_bio_workflow_contract_t* hala_bio_workflow_contract_get(int32_t index);
HALA_EXPORT const hala_bio_workflow_contract_t* hala_bio_workflow_contract_find(const char* workflow_id);
HALA_EXPORT int32_t hala_bio_public_workspace_integration_target_count(void);
HALA_EXPORT const char* hala_bio_public_workspace_integration_target_get(int32_t index);
HALA_EXPORT const char* hala_bio_public_workspace_integration_target_find(const char* target);
HALA_EXPORT const hala_bio_public_delivery_coverage_t* hala_bio_public_delivery_coverage(void);
HALA_EXPORT const hala_bio_public_freeze_readiness_report_t* hala_bio_public_freeze_readiness_report(
    void);
HALA_EXPORT int32_t hala_bio_public_freeze_gate_status_count(void);
HALA_EXPORT const hala_bio_public_freeze_gate_status_t* hala_bio_public_freeze_gate_status_get(
    int32_t index);
HALA_EXPORT const hala_bio_public_freeze_gate_status_t* hala_bio_public_freeze_gate_status_find(
    const char* gate_id);
HALA_EXPORT int32_t hala_bio_public_freeze_blocking_item_count(void);
HALA_EXPORT const char* hala_bio_public_freeze_blocking_item_get(int32_t index);
HALA_EXPORT const char* hala_bio_public_freeze_blocking_item_find(const char* gate_id);
HALA_EXPORT const hala_bio_public_workspace_entry_t* hala_bio_public_workspace_entry(void);
HALA_EXPORT const char* hala_bio_public_workspace_entry_id(void);
HALA_EXPORT const char* hala_bio_public_workspace_packet_id(void);
HALA_EXPORT const char* hala_bio_public_workspace_asset_path(void);
HALA_EXPORT int32_t hala_bio_public_workspace_entry_public_sample_id_count(
    const hala_bio_public_workspace_entry_t* entry);
HALA_EXPORT const char* hala_bio_public_workspace_entry_public_sample_id_get(
    const hala_bio_public_workspace_entry_t* entry,
    int32_t index);
HALA_EXPORT const char* hala_bio_public_workspace_entry_public_sample_id_find(
    const hala_bio_public_workspace_entry_t* entry,
    const char* sample_id);
HALA_EXPORT int32_t hala_bio_public_workspace_entry_acceptance_sample_id_count(
    const hala_bio_public_workspace_entry_t* entry);
HALA_EXPORT const char* hala_bio_public_workspace_entry_acceptance_sample_id_get(
    const hala_bio_public_workspace_entry_t* entry,
    int32_t index);
HALA_EXPORT const char* hala_bio_public_workspace_entry_acceptance_sample_id_find(
    const hala_bio_public_workspace_entry_t* entry,
    const char* sample_id);
HALA_EXPORT int32_t hala_bio_public_workspace_entry_formal_output_count(
    const hala_bio_public_workspace_entry_t* entry);
HALA_EXPORT const hala_bio_public_formal_output_t* hala_bio_public_workspace_entry_formal_output_get(
    const hala_bio_public_workspace_entry_t* entry,
    int32_t index);
HALA_EXPORT const hala_bio_public_formal_output_t* hala_bio_public_workspace_entry_formal_output_find(
    const hala_bio_public_workspace_entry_t* entry,
    const char* public_sample_id,
    hala_bio_object_kind_t object_kind);
HALA_EXPORT int32_t hala_bio_public_workspace_entry_integration_target_count(
    const hala_bio_public_workspace_entry_t* entry);
HALA_EXPORT const char* hala_bio_public_workspace_entry_integration_target_get(
    const hala_bio_public_workspace_entry_t* entry,
    int32_t index);
HALA_EXPORT const char* hala_bio_public_workspace_entry_integration_target_find(
    const hala_bio_public_workspace_entry_t* entry,
    const char* target);
HALA_EXPORT hala_bio_format_t hala_bio_detect_format_extension(const char* path);
HALA_EXPORT hala_bio_format_t hala_bio_detect_format_memory(const void* data, size_t len);
HALA_EXPORT hala_bio_input_route_t hala_bio_input_route_init(void);
HALA_EXPORT hala_bio_asset_digest_t hala_bio_asset_digest_init(void);
HALA_EXPORT hala_bio_asset_compare_result_t hala_bio_asset_compare_result_init(void);
HALA_EXPORT uint64_t hala_bio_asset_digest_memory_fnv1a64(const void* data, size_t len);
HALA_EXPORT hala_status_t hala_bio_input_route_memory(
    hala_bio_input_route_t* route,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name);
HALA_EXPORT hala_status_t hala_bio_input_route_file(
    hala_bio_input_route_t* route,
    const char* path,
    hala_bio_format_t format_hint);

HALA_EXPORT hala_bio_sample_metadata_directory_t* hala_bio_sample_metadata_directory_create(void);
HALA_EXPORT void hala_bio_sample_metadata_directory_destroy(hala_bio_sample_metadata_directory_t* directory);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_set_asset(
    hala_bio_sample_metadata_directory_t* directory,
    const char* asset_id,
    const char* asset_version,
    const char* workspace_path);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_add_record(
    hala_bio_sample_metadata_directory_t* directory,
    const hala_bio_sample_metadata_record_t* record);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_set_entry(
    hala_bio_sample_metadata_directory_t* directory,
    const char* sample_id,
    const char* key,
    const char* value);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_add_diagnostic(
    hala_bio_sample_metadata_directory_t* directory,
    hala_status_t status,
    const char* tag,
    const char* message);
HALA_EXPORT const hala_bio_sample_metadata_record_t* hala_bio_sample_metadata_directory_find(
    const hala_bio_sample_metadata_directory_t* directory,
    const char* sample_id);
HALA_EXPORT int32_t hala_bio_sample_metadata_directory_record_count(
    const hala_bio_sample_metadata_directory_t* directory);
HALA_EXPORT const hala_bio_sample_metadata_record_t* hala_bio_sample_metadata_directory_record_get(
    const hala_bio_sample_metadata_directory_t* directory,
    int32_t index);
HALA_EXPORT int32_t hala_bio_sample_metadata_record_entry_count(
    const hala_bio_sample_metadata_record_t* record);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_sample_metadata_record_entry_get(
    const hala_bio_sample_metadata_record_t* record,
    int32_t index);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_sample_metadata_record_entry_find(
    const hala_bio_sample_metadata_record_t* record,
    const char* key);
HALA_EXPORT int32_t hala_bio_sample_metadata_directory_diagnostic_count(
    const hala_bio_sample_metadata_directory_t* directory);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_sample_metadata_directory_diagnostic_get(
    const hala_bio_sample_metadata_directory_t* directory,
    int32_t index);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_sample_metadata_directory_diagnostic_find(
    const hala_bio_sample_metadata_directory_t* directory,
    const char* tag);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_write_memory(
    const hala_bio_sample_metadata_directory_t* directory,
    char** out_data,
    size_t* out_len);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_write_file(
    const hala_bio_sample_metadata_directory_t* directory,
    const char* path);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_read_memory(
    hala_bio_sample_metadata_directory_t* directory,
    const void* data,
    size_t len,
    const char* source_name);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_read_file(
    hala_bio_sample_metadata_directory_t* directory,
    const char* path);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_digest(
    const hala_bio_sample_metadata_directory_t* directory,
    hala_bio_asset_digest_t* out_digest);
HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_compare(
    const hala_bio_sample_metadata_directory_t* left,
    const hala_bio_sample_metadata_directory_t* right,
    hala_bio_asset_compare_result_t* out_result);

HALA_EXPORT hala_bio_sequence_batch_t* hala_bio_sequence_batch_create(void);
HALA_EXPORT void hala_bio_sequence_batch_destroy(hala_bio_sequence_batch_t* batch);
HALA_EXPORT void hala_bio_sequence_batch_clear(hala_bio_sequence_batch_t* batch);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_set_asset(
    hala_bio_sequence_batch_t* batch,
    const char* asset_id,
    const char* asset_version,
    const char* source_uri);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_set_metadata(
    hala_bio_sequence_batch_t* batch,
    const char* key,
    const char* value);
HALA_EXPORT const char* hala_bio_sequence_batch_get_metadata(
    const hala_bio_sequence_batch_t* batch,
    const char* key);
HALA_EXPORT int32_t hala_bio_sequence_batch_record_count(
    const hala_bio_sequence_batch_t* batch);
HALA_EXPORT const hala_bio_sequence_record_t* hala_bio_sequence_batch_record_get(
    const hala_bio_sequence_batch_t* batch,
    int32_t index);
HALA_EXPORT const hala_bio_sequence_record_t* hala_bio_sequence_batch_record_find(
    const hala_bio_sequence_batch_t* batch,
    const char* record_id);
HALA_EXPORT int32_t hala_bio_sequence_batch_metadata_count(
    const hala_bio_sequence_batch_t* batch);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_sequence_batch_metadata_get(
    const hala_bio_sequence_batch_t* batch,
    int32_t index);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_sequence_batch_metadata_find(
    const hala_bio_sequence_batch_t* batch,
    const char* key);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_add_diagnostic(
    hala_bio_sequence_batch_t* batch,
    hala_status_t status,
    const char* tag,
    const char* message);
HALA_EXPORT int32_t hala_bio_sequence_batch_diagnostic_count(
    const hala_bio_sequence_batch_t* batch);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_sequence_batch_diagnostic_get(
    const hala_bio_sequence_batch_t* batch,
    int32_t index);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_sequence_batch_diagnostic_find(
    const hala_bio_sequence_batch_t* batch,
    const char* tag);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_read_memory(
    hala_bio_sequence_batch_t* batch,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_read_file(
    hala_bio_sequence_batch_t* batch,
    const char* path,
    hala_bio_format_t format_hint);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_write_memory(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_format_t format,
    char** out_data,
    size_t* out_len);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_write_file(
    const hala_bio_sequence_batch_t* batch,
    const char* path,
    hala_bio_format_t format);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_digest(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_asset_digest_t* out_digest);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_compare(
    const hala_bio_sequence_batch_t* left,
    const hala_bio_sequence_batch_t* right,
    hala_bio_asset_compare_result_t* out_result);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_reconcile_samples(
    hala_bio_sequence_batch_t* batch,
    const hala_bio_sample_metadata_directory_t* directory);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_build_sample_metadata_directory(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_sample_metadata_directory_t* directory);

HALA_EXPORT hala_bio_qc_report_t hala_bio_qc_report_init(void);
HALA_EXPORT hala_status_t hala_bio_qc_report_set_asset(
    hala_bio_qc_report_t* report,
    const char* asset_id,
    const char* asset_version,
    const char* source_asset_id,
    const char* source_asset_version);
HALA_EXPORT hala_status_t hala_bio_qc_report_set_metadata(
    hala_bio_qc_report_t* report,
    const char* key,
    const char* value);
HALA_EXPORT const char* hala_bio_qc_report_get_metadata(
    const hala_bio_qc_report_t* report,
    const char* key);
HALA_EXPORT int32_t hala_bio_qc_report_metadata_count(
    const hala_bio_qc_report_t* report);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_qc_report_metadata_get(
    const hala_bio_qc_report_t* report,
    int32_t index);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_qc_report_metadata_find(
    const hala_bio_qc_report_t* report,
    const char* key);
HALA_EXPORT hala_status_t hala_bio_qc_report_add_diagnostic(
    hala_bio_qc_report_t* report,
    hala_status_t status,
    const char* tag,
    const char* message);
HALA_EXPORT int32_t hala_bio_qc_report_diagnostic_count(
    const hala_bio_qc_report_t* report);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_qc_report_diagnostic_get(
    const hala_bio_qc_report_t* report,
    int32_t index);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_qc_report_diagnostic_find(
    const hala_bio_qc_report_t* report,
    const char* tag);
HALA_EXPORT hala_status_t hala_bio_sequence_batch_build_qc_report(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_qc_report_t* report);
HALA_EXPORT hala_status_t hala_bio_qc_report_write_memory(
    const hala_bio_qc_report_t* report,
    char** out_data,
    size_t* out_len);
HALA_EXPORT hala_status_t hala_bio_qc_report_write_file(
    const hala_bio_qc_report_t* report,
    const char* path);
HALA_EXPORT hala_status_t hala_bio_qc_report_read_memory(
    hala_bio_qc_report_t* report,
    const void* data,
    size_t len,
    const char* source_name);
HALA_EXPORT hala_status_t hala_bio_qc_report_read_file(
    hala_bio_qc_report_t* report,
    const char* path);
HALA_EXPORT hala_status_t hala_bio_qc_report_digest(
    const hala_bio_qc_report_t* report,
    hala_bio_asset_digest_t* out_digest);
HALA_EXPORT hala_status_t hala_bio_qc_report_compare(
    const hala_bio_qc_report_t* left,
    const hala_bio_qc_report_t* right,
    hala_bio_asset_compare_result_t* out_result);

HALA_EXPORT hala_bio_index_repository_t* hala_bio_index_repository_create(int32_t kmer_length);
HALA_EXPORT void hala_bio_index_repository_destroy(hala_bio_index_repository_t* repository);
HALA_EXPORT void hala_bio_index_repository_clear(hala_bio_index_repository_t* repository);
HALA_EXPORT hala_status_t hala_bio_index_repository_set_asset(
    hala_bio_index_repository_t* repository,
    const char* asset_id,
    const char* asset_version,
    const char* source_asset_id,
    const char* source_asset_version,
    const char* build_trace);
HALA_EXPORT hala_status_t hala_bio_index_repository_set_metadata(
    hala_bio_index_repository_t* repository,
    const char* key,
    const char* value);
HALA_EXPORT const char* hala_bio_index_repository_get_metadata(
    const hala_bio_index_repository_t* repository,
    const char* key);
HALA_EXPORT int32_t hala_bio_index_repository_metadata_count(
    const hala_bio_index_repository_t* repository);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_index_repository_metadata_get(
    const hala_bio_index_repository_t* repository,
    int32_t index);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_index_repository_metadata_find(
    const hala_bio_index_repository_t* repository,
    const char* key);
HALA_EXPORT hala_status_t hala_bio_index_repository_add_diagnostic(
    hala_bio_index_repository_t* repository,
    hala_status_t status,
    const char* tag,
    const char* message);
HALA_EXPORT int32_t hala_bio_index_repository_diagnostic_count(
    const hala_bio_index_repository_t* repository);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_index_repository_diagnostic_get(
    const hala_bio_index_repository_t* repository,
    int32_t index);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_index_repository_diagnostic_find(
    const hala_bio_index_repository_t* repository,
    const char* tag);
HALA_EXPORT hala_status_t hala_bio_index_repository_build(
    hala_bio_index_repository_t* repository,
    const hala_bio_sequence_batch_t* batch);
HALA_EXPORT int32_t hala_bio_index_repository_bucket_count(
    const hala_bio_index_repository_t* repository);
HALA_EXPORT const hala_bio_kmer_bucket_t* hala_bio_index_repository_bucket_get(
    const hala_bio_index_repository_t* repository,
    int32_t index);
HALA_EXPORT const hala_bio_kmer_bucket_t* hala_bio_index_repository_bucket_find(
    const hala_bio_index_repository_t* repository,
    const char* kmer);
HALA_EXPORT int32_t hala_bio_index_repository_hit_count(
    const hala_bio_index_repository_t* repository);
HALA_EXPORT const hala_bio_kmer_hit_t* hala_bio_index_repository_hit_get(
    const hala_bio_index_repository_t* repository,
    int32_t index);
HALA_EXPORT const hala_bio_kmer_hit_t* hala_bio_index_repository_bucket_hit_get(
    const hala_bio_index_repository_t* repository,
    const hala_bio_kmer_bucket_t* bucket,
    int32_t hit_index);
HALA_EXPORT hala_status_t hala_bio_index_repository_find(
    const hala_bio_index_repository_t* repository,
    const char* kmer,
    uint32_t* out_count,
    hala_bio_kmer_match_t* out_matches,
    int32_t match_capacity,
    int32_t* out_written);
HALA_EXPORT hala_status_t hala_bio_index_repository_write_memory(
    const hala_bio_index_repository_t* repository,
    char** out_data,
    size_t* out_len);
HALA_EXPORT hala_status_t hala_bio_index_repository_write_file(
    const hala_bio_index_repository_t* repository,
    const char* path);
HALA_EXPORT hala_status_t hala_bio_index_repository_bridge_memory(
    hala_bio_index_repository_t* repository,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name);
HALA_EXPORT hala_status_t hala_bio_index_repository_bridge_file(
    hala_bio_index_repository_t* repository,
    const char* path,
    hala_bio_format_t format_hint);
HALA_EXPORT hala_status_t hala_bio_index_repository_read_memory(
    hala_bio_index_repository_t* repository,
    const void* data,
    size_t len,
    const char* source_name);
HALA_EXPORT hala_status_t hala_bio_index_repository_read_file(
    hala_bio_index_repository_t* repository,
    const char* path);
HALA_EXPORT hala_status_t hala_bio_index_repository_digest(
    const hala_bio_index_repository_t* repository,
    hala_bio_asset_digest_t* out_digest);
HALA_EXPORT hala_status_t hala_bio_index_repository_compare(
    const hala_bio_index_repository_t* left,
    const hala_bio_index_repository_t* right,
    hala_bio_asset_compare_result_t* out_result);

HALA_EXPORT hala_bio_variant_result_package_t hala_bio_variant_result_package_init(void);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_set_schema(
    hala_bio_variant_result_package_t* package_info,
    const char* asset_id,
    const char* asset_version,
    hala_bio_format_t source_format,
    const char* package_name,
    const char* reference_name,
    const char* schema_version,
    const char* unit_name,
    const char* encoding_name,
    const char* precision_name);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_set_metadata(
    hala_bio_variant_result_package_t* package_info,
    const char* key,
    const char* value);
HALA_EXPORT const char* hala_bio_variant_result_package_get_metadata(
    const hala_bio_variant_result_package_t* package_info,
    const char* key);
HALA_EXPORT int32_t hala_bio_variant_result_package_metadata_count(
    const hala_bio_variant_result_package_t* package_info);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_variant_result_package_metadata_get(
    const hala_bio_variant_result_package_t* package_info,
    int32_t index);
HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_variant_result_package_metadata_find(
    const hala_bio_variant_result_package_t* package_info,
    const char* key);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_add_diagnostic(
    hala_bio_variant_result_package_t* package_info,
    hala_status_t status,
    const char* tag,
    const char* message);
HALA_EXPORT int32_t hala_bio_variant_result_package_diagnostic_count(
    const hala_bio_variant_result_package_t* package_info);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_variant_result_package_diagnostic_get(
    const hala_bio_variant_result_package_t* package_info,
    int32_t index);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_variant_result_package_diagnostic_find(
    const hala_bio_variant_result_package_t* package_info,
    const char* tag);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_write_memory(
    const hala_bio_variant_result_package_t* package_info,
    char** out_data,
    size_t* out_len);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_write_file(
    const hala_bio_variant_result_package_t* package_info,
    const char* path);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_bridge_memory(
    hala_bio_variant_result_package_t* package_info,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_bridge_file(
    hala_bio_variant_result_package_t* package_info,
    const char* path,
    hala_bio_format_t format_hint);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_read_memory(
    hala_bio_variant_result_package_t* package_info,
    const void* data,
    size_t len,
    const char* source_name);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_read_file(
    hala_bio_variant_result_package_t* package_info,
    const char* path);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_digest(
    const hala_bio_variant_result_package_t* package_info,
    hala_bio_asset_digest_t* out_digest);
HALA_EXPORT hala_status_t hala_bio_variant_result_package_compare(
    const hala_bio_variant_result_package_t* left,
    const hala_bio_variant_result_package_t* right,
    hala_bio_asset_compare_result_t* out_result);

HALA_EXPORT hala_bio_intake_bundle_t hala_bio_intake_bundle_init(void);
HALA_EXPORT hala_bio_intake_asset_status_t hala_bio_intake_asset_status_init(void);
HALA_EXPORT void hala_bio_intake_bundle_clear(hala_bio_intake_bundle_t* bundle);
HALA_EXPORT hala_status_t hala_bio_intake_bundle_add_diagnostic(
    hala_bio_intake_bundle_t* bundle,
    hala_status_t status,
    const char* tag,
    const char* message);
HALA_EXPORT int32_t hala_bio_intake_bundle_diagnostic_count(
    const hala_bio_intake_bundle_t* bundle);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_intake_bundle_diagnostic_get(
    const hala_bio_intake_bundle_t* bundle,
    int32_t index);
HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_intake_bundle_diagnostic_find(
    const hala_bio_intake_bundle_t* bundle,
    const char* tag);
HALA_EXPORT int32_t hala_bio_intake_bundle_asset_status_count(
    const hala_bio_intake_bundle_t* bundle);
HALA_EXPORT hala_status_t hala_bio_intake_bundle_asset_status_get(
    const hala_bio_intake_bundle_t* bundle,
    int32_t index,
    hala_bio_intake_asset_status_t* out_status);
HALA_EXPORT hala_status_t hala_bio_intake_bundle_asset_status_find(
    const hala_bio_intake_bundle_t* bundle,
    hala_bio_object_kind_t object_kind,
    hala_bio_intake_asset_status_t* out_status);
HALA_EXPORT hala_status_t hala_bio_intake_bundle_require_asset(
    const hala_bio_intake_bundle_t* bundle,
    hala_bio_object_kind_t object_kind,
    hala_bio_intake_asset_status_t* out_status);
HALA_EXPORT hala_status_t hala_bio_sequence_public_delivery_coverage_write_memory(
    char** out_data,
    size_t* out_len);
HALA_EXPORT hala_status_t hala_bio_sequence_public_delivery_coverage_write_file(
    const char* path);
HALA_EXPORT hala_status_t hala_bio_sequence_public_freeze_readiness_report_write_memory(
    char** out_data,
    size_t* out_len);
HALA_EXPORT hala_status_t hala_bio_sequence_public_freeze_readiness_report_write_file(
    const char* path);
HALA_EXPORT hala_status_t hala_bio_sequence_public_workspace_entry_write_memory(
    char** out_data,
    size_t* out_len);
HALA_EXPORT hala_status_t hala_bio_sequence_public_workspace_entry_write_file(
    const char* path);
HALA_EXPORT hala_status_t hala_bio_intake_bundle_ingest_memory(
    hala_bio_intake_bundle_t* bundle,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name,
    int32_t requested_kmer_length);
HALA_EXPORT hala_status_t hala_bio_intake_bundle_ingest_file(
    hala_bio_intake_bundle_t* bundle,
    const char* path,
    hala_bio_format_t format_hint,
    int32_t requested_kmer_length);

#ifdef __cplusplus
}
#endif
