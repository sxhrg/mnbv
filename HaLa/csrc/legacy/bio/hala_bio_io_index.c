#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_bio_io_index.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define HALA_BIO_INDEX_MAGIC             "#HALA-BIO-INDEX\t1"
#define HALA_BIO_SAMPLE_META_MAGIC       "#HALA-BIO-SAMPLE-METADATA\t1"
#define HALA_BIO_QC_REPORT_MAGIC         "#HALA-BIO-QC-REPORT\t1"
#define HALA_BIO_VARIANT_PACKAGE_MAGIC   "#HALA-BIO-VARIANT-PACKAGE\t1"
#define HALA_BIO_FOUNDATION_VERSION      "1.0.0-foundation-freeze"

typedef struct {
    char*  data;
    size_t size;
    size_t capacity;
} hala_bio_text_builder_t;

typedef struct {
    const char* ptr;
    size_t      len;
    int64_t     line_no;
} hala_bio_line_view_t;

typedef struct {
    char id[HALA_BIO_ID_MAX];
    char sample_id[HALA_BIO_ID_MAX];
} hala_bio_sam_read_group_t;

static hala_status_t hala_bio_read_text_file(const char* path, char** out_data, size_t* out_len);
static hala_status_t hala_bio_write_text_file(const char* path, const char* data, size_t len);
static int32_t hala_bio_next_pow2_i32(int32_t value);
static bool hala_bio_next_line(const char* data, size_t len, size_t* offset, int64_t* line_no, hala_bio_line_view_t* line);
static uint32_t hala_bio_read_u32_le(const unsigned char* ptr);
static FILE* hala_bio_fopen_binary(const char* path, const char* mode);
static int64_t hala_bio_sequence_batch_total_bases(const hala_bio_sequence_batch_t* batch);
static hala_bio_format_t hala_bio_sequence_batch_canonical_format(
    const hala_bio_sequence_batch_t* batch);
static hala_status_t hala_bio_sequence_batch_append_record(
    hala_bio_sequence_batch_t* batch,
    const char* record_id,
    const char* description,
    const char* source_name,
    int64_t source_line,
    const char* sequence,
    const char* quality);

static const hala_bio_format_capability_t g_hala_bio_capabilities[] = {
    { HALA_BIO_FORMAT_UNKNOWN,                   "unknown",                   HALA_BIO_SUPPORT_NONE,              HALA_BIO_SUPPORT_NONE,             false, false, false, false },
    { HALA_BIO_FORMAT_FASTA,                     "fasta",                     HALA_BIO_SUPPORT_FORMAL_PUBLIC,     HALA_BIO_SUPPORT_FORMAL_PUBLIC,    true,  false, false, false },
    { HALA_BIO_FORMAT_FASTQ,                     "fastq",                     HALA_BIO_SUPPORT_FORMAL_PUBLIC,     HALA_BIO_SUPPORT_FORMAL_PUBLIC,    true,  false, false, false },
    { HALA_BIO_FORMAT_SAM,                       "sam",                       HALA_BIO_SUPPORT_INTERNAL_VALIDATE, HALA_BIO_SUPPORT_NONE,             false, false, true,  false },
    { HALA_BIO_FORMAT_BAM,                       "bam",                       HALA_BIO_SUPPORT_INTERNAL_VALIDATE, HALA_BIO_SUPPORT_NONE,             false, false, true,  false },
    { HALA_BIO_FORMAT_CRAM,                      "cram",                      HALA_BIO_SUPPORT_INTERNAL_VALIDATE, HALA_BIO_SUPPORT_NONE,             false, false, true,  false },
    { HALA_BIO_FORMAT_VCF,                       "vcf",                       HALA_BIO_SUPPORT_INTERNAL_VALIDATE, HALA_BIO_SUPPORT_NONE,             false, false, false, true  },
    { HALA_BIO_FORMAT_BCF,                       "bcf",                       HALA_BIO_SUPPORT_INTERNAL_VALIDATE, HALA_BIO_SUPPORT_NONE,             false, false, false, true  },
    { HALA_BIO_FORMAT_FASTA_INDEX,               "fasta_index",               HALA_BIO_SUPPORT_INTERNAL_VALIDATE, HALA_BIO_SUPPORT_NONE,             false, true,  false, false },
    { HALA_BIO_FORMAT_GZIP_INDEX,                "gzip_index",                HALA_BIO_SUPPORT_INTERNAL_VALIDATE, HALA_BIO_SUPPORT_NONE,             false, true,  false, false },
    { HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO,       "sequence_index_repo",       HALA_BIO_SUPPORT_FORMAL_PUBLIC,     HALA_BIO_SUPPORT_FORMAL_PUBLIC,    false, true,  false, false },
    { HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY, "sample_metadata_directory", HALA_BIO_SUPPORT_FORMAL_PUBLIC,     HALA_BIO_SUPPORT_FORMAL_PUBLIC,    false, false, false, false },
    { HALA_BIO_FORMAT_QC_REPORT,                 "qc_report",                 HALA_BIO_SUPPORT_FORMAL_PUBLIC,     HALA_BIO_SUPPORT_FORMAL_PUBLIC,    false, false, false, false },
    { HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE,    "variant_result_package",    HALA_BIO_SUPPORT_FORMAL_PUBLIC,     HALA_BIO_SUPPORT_FORMAL_PUBLIC,    false, false, false, true  }
};

#define HALA_BIO_ROUTE_CONTRACT_ENTRY(                                           \
    format_value, route_id_value, object_kind_value, asset_kind_value,           \
    promoted_object_kind_value, promoted_asset_kind_value, commitment_value,     \
    read_level_value, write_level_value, formal_asset_value,                     \
    external_bridge_required_value, lane0, lane1, lane2, lane3, lane_count_value,\
    diagnostic_tag_value, diagnostic_message_value)                              \
    {                                                                            \
        format_value,                                                             \
        route_id_value,                                                           \
        object_kind_value,                                                        \
        asset_kind_value,                                                         \
        promoted_object_kind_value,                                               \
        promoted_asset_kind_value,                                                \
        commitment_value,                                                         \
        read_level_value,                                                         \
        write_level_value,                                                        \
        formal_asset_value,                                                       \
        external_bridge_required_value,                                           \
        { lane0, lane1, lane2, lane3 },                                           \
        lane_count_value,                                                         \
        diagnostic_tag_value,                                                     \
        diagnostic_message_value                                                  \
    }

static const hala_bio_input_route_contract_t g_hala_bio_input_route_contracts[] = {
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_FASTA,
        "route.fasta.sequence_batch",
        HALA_BIO_OBJECT_SEQUENCE_BATCH,
        HALA_BIO_ASSET_SEQUENCE_BATCH,
        HALA_BIO_OBJECT_SEQUENCE_BATCH,
        HALA_BIO_ASSET_SEQUENCE_BATCH,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        true,
        false,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        3,
        NULL,
        NULL),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_FASTQ,
        "route.fastq.sequence_batch",
        HALA_BIO_OBJECT_SEQUENCE_BATCH,
        HALA_BIO_ASSET_SEQUENCE_BATCH,
        HALA_BIO_OBJECT_SEQUENCE_BATCH,
        HALA_BIO_ASSET_SEQUENCE_BATCH,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        true,
        false,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        3,
        NULL,
        NULL),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_SAM,
        "route.sam.alignment_bridge",
        HALA_BIO_OBJECT_RAW_ALIGNMENT,
        HALA_BIO_ASSET_UNKNOWN,
        HALA_BIO_OBJECT_UNKNOWN,
        HALA_BIO_ASSET_UNKNOWN,
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_SUPPORT_INTERNAL_VALIDATE,
        HALA_BIO_SUPPORT_NONE,
        false,
        true,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        NULL,
        2,
        "input.bridge.alignment",
        "raw alignment input must be bridged into a formal workflow asset"),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_BAM,
        "route.bam.alignment_bridge",
        HALA_BIO_OBJECT_RAW_ALIGNMENT,
        HALA_BIO_ASSET_UNKNOWN,
        HALA_BIO_OBJECT_UNKNOWN,
        HALA_BIO_ASSET_UNKNOWN,
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_SUPPORT_INTERNAL_VALIDATE,
        HALA_BIO_SUPPORT_NONE,
        false,
        true,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        NULL,
        2,
        "input.bridge.alignment",
        "raw alignment input must be bridged into a formal workflow asset"),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_CRAM,
        "route.cram.alignment_bridge",
        HALA_BIO_OBJECT_RAW_ALIGNMENT,
        HALA_BIO_ASSET_UNKNOWN,
        HALA_BIO_OBJECT_UNKNOWN,
        HALA_BIO_ASSET_UNKNOWN,
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_SUPPORT_INTERNAL_VALIDATE,
        HALA_BIO_SUPPORT_NONE,
        false,
        true,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        NULL,
        2,
        "input.bridge.alignment",
        "raw alignment input must be bridged into a formal workflow asset"),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_VCF,
        "route.vcf.variant_bridge",
        HALA_BIO_OBJECT_RAW_VARIANT,
        HALA_BIO_ASSET_UNKNOWN,
        HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
        HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE,
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_SUPPORT_INTERNAL_VALIDATE,
        HALA_BIO_SUPPORT_NONE,
        false,
        true,
        "variation_and_expression_analysis",
        NULL,
        NULL,
        NULL,
        1,
        "input.bridge.variant",
        "raw variant input must be promoted into a formal variant result package"),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_BCF,
        "route.bcf.variant_bridge",
        HALA_BIO_OBJECT_RAW_VARIANT,
        HALA_BIO_ASSET_UNKNOWN,
        HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
        HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE,
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_SUPPORT_INTERNAL_VALIDATE,
        HALA_BIO_SUPPORT_NONE,
        false,
        true,
        "variation_and_expression_analysis",
        NULL,
        NULL,
        NULL,
        1,
        "input.bridge.variant",
        "raw variant input must be promoted into a formal variant result package"),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_FASTA_INDEX,
        "route.fasta_index.raw_index_bridge",
        HALA_BIO_OBJECT_RAW_INDEX,
        HALA_BIO_ASSET_INDEX_REPOSITORY,
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        HALA_BIO_ASSET_INDEX_REPOSITORY,
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_SUPPORT_INTERNAL_VALIDATE,
        HALA_BIO_SUPPORT_NONE,
        false,
        true,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        NULL,
        2,
        "input.bridge.index",
        "raw index input must be promoted into a formal sequence index repository"),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_GZIP_INDEX,
        "route.gzip_index.raw_index_bridge",
        HALA_BIO_OBJECT_RAW_INDEX,
        HALA_BIO_ASSET_INDEX_REPOSITORY,
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        HALA_BIO_ASSET_INDEX_REPOSITORY,
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_SUPPORT_INTERNAL_VALIDATE,
        HALA_BIO_SUPPORT_NONE,
        false,
        true,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        NULL,
        2,
        "input.bridge.index",
        "raw index input must be promoted into a formal sequence index repository"),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO,
        "route.sequence_index_repo.formal_asset",
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        HALA_BIO_ASSET_INDEX_REPOSITORY,
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        HALA_BIO_ASSET_INDEX_REPOSITORY,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        true,
        false,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        NULL,
        2,
        NULL,
        NULL),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY,
        "route.sample_metadata_directory.formal_asset",
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        true,
        false,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        NULL,
        NULL,
        2,
        NULL,
        NULL),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_QC_REPORT,
        "route.qc_report.formal_asset",
        HALA_BIO_OBJECT_QC_REPORT,
        HALA_BIO_ASSET_QC_REPORT,
        HALA_BIO_OBJECT_QC_REPORT,
        HALA_BIO_ASSET_QC_REPORT,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        true,
        false,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        NULL,
        2,
        NULL,
        NULL),
    HALA_BIO_ROUTE_CONTRACT_ENTRY(
        HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE,
        "route.variant_result_package.formal_asset",
        HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
        HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE,
        HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
        HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        HALA_BIO_SUPPORT_FORMAL_PUBLIC,
        true,
        false,
        "variation_and_expression_analysis",
        NULL,
        NULL,
        NULL,
        1,
        NULL,
        NULL)
};

#undef HALA_BIO_ROUTE_CONTRACT_ENTRY

static const hala_bio_acceptance_fixture_t g_hala_bio_fixtures[] = {
    { 0, HALA_BIO_SCENARIO_GENOME_VARIANT_ANALYSIS,   HALA_BIO_FORMAT_FASTA, HALA_BIO_MOLECULE_DNA, "genome_reference_fasta",
      ">chrMock sample=HG001\nACGTACGTACGTNNACGTACGT\n>chrMini sample=HG001\nTTGACCGTAACTGGCA\n" },
    { 1, HALA_BIO_SCENARIO_GENOME_VARIANT_ANALYSIS,   HALA_BIO_FORMAT_FASTQ, HALA_BIO_MOLECULE_DNA, "genome_reads_fastq",
      "@read0001 sample=HG001 lane=L001\nACGTACGTACGT\n+\nIIIIIIIIIIII\n@read0002 sample=HG001 lane=L001\nTTGANNACCGTA\n+\nII!!IIIIIIII\n" },
    { 2, HALA_BIO_SCENARIO_TRANSCRIPTOME_SINGLE_CELL, HALA_BIO_FORMAT_FASTQ, HALA_BIO_MOLECULE_RNA, "transcriptome_reads_fastq",
      "@cellA_read1 sample=CellA umi=AAAACCCC\nAUGCUUAGGAUU\n+\nIIIIHHHHFFFF\n@cellB_read1 sample=CellB umi=GGGGTTTT\nAUGGCUUUNAAU\n+\nHHHHHFFF!!!!\n" },
    { 3, HALA_BIO_SCENARIO_PROTEOME_REFERENCE,        HALA_BIO_FORMAT_FASTA, HALA_BIO_MOLECULE_PROTEIN, "protein_reference_fasta",
      ">pepAlpha sample=ProtA type=protein assay=proteome platform=orbitrap run=RUN-PROT-01\nMKWVTFISLLFL\n>pepBeta sample=ProtB type=protein assay=proteome platform=orbitrap run=RUN-PROT-01\nGAVLIPFYWSTNQ\n" },
    { 4, HALA_BIO_SCENARIO_GENOME_VARIANT_ANALYSIS,   HALA_BIO_FORMAT_SAM,   HALA_BIO_MOLECULE_DNA, "raw_sam_alignment_bridge_internal",
      "@HD\tVN:1.6\tSO:coordinate\n@SQ\tSN:chr1\tLN:1000\n@RG\tID:rg_hg001\tSM:HG001\nread0001\t0\tchr1\t7\t60\t12M\t*\t0\t0\tACGTACGTACGT\tIIIIIIIIIIII\tRG:Z:rg_hg001\nread0002\t16\tchr1\t25\t50\t12M\t*\t0\t0\tTTGANNACCGTA\tII!!IIIIIIII\tRG:Z:rg_hg001\n" },
    { 5, HALA_BIO_SCENARIO_GENOME_VARIANT_ANALYSIS,   HALA_BIO_FORMAT_VCF,   HALA_BIO_MOLECULE_DNA, "variant_result_vcf",
      "##fileformat=VCFv4.3\n##source=HaLaBioFixture\n#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\nchrMock\t9\t.\tA\tG\t60\tPASS\tDP=18\n" },
    { 6, HALA_BIO_SCENARIO_GENOME_VARIANT_ANALYSIS,   HALA_BIO_FORMAT_FASTA_INDEX, HALA_BIO_MOLECULE_DNA, "raw_fasta_index_bridge",
      "chrMock\t22\t13\t22\t23\nchrMini\t16\t46\t16\t17\n" },
    { 7, HALA_BIO_SCENARIO_PROTEOME_REFERENCE,        HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY, HALA_BIO_MOLECULE_PROTEIN, "protein_metadata_directory_public",
      "#HALA-BIO-SAMPLE-METADATA\t1\n@asset_id\tsample_metadata_directory.protein_reference_fasta_public\n@asset_version\t1.0.0-foundation-freeze\n@workspace_path\tproject://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public\n@diagnostic\t1700000001000800\t0\tsample_metadata.archive.ready\tsample metadata directory is archived as a formal workspace asset\n@record\tProtA\tProtA\tProtA\t\tproteome\torbitrap\tRUN-PROT-01\tsrc/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json#protein_reference_fasta_public\n@entry\tProtA\texample_record_id\tpepAlpha\n@entry\tProtA\trecord_count\t1\n@entry\tProtA\ttotal_bases\t12\n@entry\tProtA\tambiguous_bases\t0\n@entry\tProtA\tsource_format\tfasta\n@entry\tProtA\tmolecule_scope\tprotein\n@entry\tProtA\tworkflow_lane\tsequence_and_omics_data_ingress\n@record\tProtB\tProtB\tProtB\t\tproteome\torbitrap\tRUN-PROT-01\tsrc/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json#protein_reference_fasta_public\n@entry\tProtB\texample_record_id\tpepBeta\n@entry\tProtB\trecord_count\t1\n@entry\tProtB\ttotal_bases\t13\n@entry\tProtB\tambiguous_bases\t0\n@entry\tProtB\tsource_format\tfasta\n@entry\tProtB\tmolecule_scope\tprotein\n@entry\tProtB\tworkflow_lane\tsequence_and_omics_data_ingress\n" },
    { 8, HALA_BIO_SCENARIO_TRANSCRIPTOME_SINGLE_CELL, HALA_BIO_FORMAT_QC_REPORT, HALA_BIO_MOLECULE_RNA, "transcriptome_qc_report_public",
      "#HALA-BIO-QC-REPORT\t1\n@asset_id\tqc_report.transcriptome_reads_fastq_public\n@asset_version\t1.0.0-foundation-freeze\n@source_asset_id\tsequence_batch.transcriptome_reads_fastq_public\n@source_asset_version\t1.0.0-foundation-freeze\n@source_format\tfastq\n@dominant_molecule\tRNA\n@total_records\t2\n@total_bases\t24\n@min_length\t12\n@max_length\t12\n@mean_length\t12\n@gc_fraction\t0.30434782608695654\n@mean_quality\t32.083333333333336\n@q20_bases\t20\n@q30_bases\t20\n@ambiguous_bases\t1\n@metadata\tworkflow_lane\tquality_control_and_preprocessing\n@metadata\tsource_format\tfastq\n@metadata\tdominant_molecule\tRNA\n@metadata\tsource_uri\tsrc/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json#transcriptome_reads_fastq_public\n@metadata\ttotal_records\t2\n@metadata\ttotal_bases\t24\n@metadata\tmin_length\t12\n@metadata\tmax_length\t12\n@metadata\tmean_length\t12\n@metadata\tgc_fraction\t0.30434782608695654\n@metadata\tmean_quality\t32.083333333333336\n@metadata\tq20_bases\t20\n@metadata\tq30_bases\t20\n@metadata\tambiguous_bases\t1\n@diagnostic\t1700000001000400\t-22\tqc.ambiguous\tambiguous bases were observed in the sequence batch\n" },
    { 9, HALA_BIO_SCENARIO_GENOME_VARIANT_ANALYSIS,   HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO, HALA_BIO_MOLECULE_DNA, "sequence_index_repository_public",
      "#HALA-BIO-INDEX\t1\n@asset_id\tsequence_index_repository.raw_fasta_index_bridge_internal\n@asset_version\t1.0.0-foundation-freeze\n@source_asset_id\traw_index_source.raw_fasta_index_bridge_internal\n@source_asset_version\t1.0.0-foundation-freeze\n@build_trace\tfasta-index-bridge-v1\n@built_at_us\t1700000001000830\n@molecule\tDNA\n@kmer_length\t5\n@sequence_count\t2\n@total_bases\t38\n@total_kmers\t0\n@distinct_kmers\t0\n@bucket_count\t0\n@hit_count\t0\n@metadata\tworkflow_lane\tquality_control_and_preprocessing\n@metadata\tmolecule\tDNA\n@metadata\tkmer_length\t5\n@metadata\tsequence_count\t2\n@metadata\tslot_count\t0\n@metadata\tbucket_count\t0\n@metadata\thit_count\t0\n@metadata\ttotal_bases\t38\n@metadata\ttotal_kmers\t0\n@metadata\tdistinct_kmers\t0\n@metadata\tskipped_kmers\t0\n@metadata\tbuilt_at_us\t1700000001000830\n@metadata\tbuild_trace\tfasta-index-bridge-v1\n@metadata\tsource_format\tfasta_index\n@metadata\tsource_uri\tsrc/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json#raw_fasta_index_bridge_internal\n@metadata\tbridge_source_format\tfasta_index\n@metadata\tbridge_scope\traw_fasta_index_to_sequence_index_repository\n@metadata\tline_bases\t22\n@metadata\tline_width\t23\n@metadata\tlargest_sequence_name\tchrMock\n@metadata\tlargest_sequence_length\t22\n@diagnostic\t1700000001000831\t0\tindex.bridge.completed\traw FASTA index evidence was promoted into a formal sequence index repository\n" },
    { 10, HALA_BIO_SCENARIO_GENOME_VARIANT_ANALYSIS,   HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE, HALA_BIO_MOLECULE_DNA, "variant_result_package_public",
      "#HALA-BIO-VARIANT-PACKAGE\t1\n@asset_id\tvariant_result_package.raw_vcf_bridge_internal\n@asset_version\t1.0.0-foundation-freeze\n@source_format\tvcf\n@package_name\traw_vcf_bridge_internal\n@reference_name\tunspecified\n@schema_version\t1.0.0-foundation-freeze\n@unit_name\tvariant_call\n@encoding_name\tvcf_text\n@precision_name\tphred_qual\n@metadata\tcalling_pipeline\tHaLaBioFixture\n@metadata\tfilter_profile\tunspecified\n@metadata\tsample_scope\tproject\n@metadata\treference_build\tunspecified\n@metadata\tsource_format\tvcf\n@metadata\tschema_version\t1.0.0-foundation-freeze\n@metadata\tunit_name\tvariant_call\n@metadata\tencoding_name\tvcf_text\n@metadata\tprecision_name\tphred_qual\n@metadata\tworkflow_lane\tvariation_and_expression_analysis\n@metadata\tbridge_source_format\tvcf\n@metadata\tbridge_scope\traw_vcf_to_variant_result_package\n@metadata\tvcf_version\tVCFv4.3\n@metadata\tsource_name\tsrc/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json#raw_vcf_bridge_internal\n@metadata\tvariant_record_count\t1\n@metadata\tsample_count\t0\n@metadata\theader_line_count\t3\n@diagnostic\t1700000001000600\t0\tvariant.bridge.completed\traw VCF evidence was promoted into a formal variant result package\n" }
};

static const char g_hala_bio_public_workspace_entry_json[] =
    "{\n"
    "  \"entry_id\": \"workspace_entry.bio_sequence_foundation\",\n"
    "  \"packet_id\": \"P25-BIO-SEQUENCE-FOUNDATION-001\",\n"
    "  \"public_sample_ids\": [\n"
    "    \"genome_reference_fasta_public\",\n"
    "    \"genome_reads_fastq_public\",\n"
    "    \"transcriptome_reads_fastq_public\",\n"
    "    \"protein_reference_fasta_public\",\n"
    "    \"protein_metadata_directory_public\",\n"
    "    \"transcriptome_qc_report_public\",\n"
    "    \"sequence_index_repository_public\",\n"
    "    \"variant_result_package_public\"\n"
    "  ],\n"
    "  \"acceptance_sample_ids\": [\n"
    "    \"genome_reference_fasta_public\",\n"
    "    \"genome_reads_fastq_public\",\n"
    "    \"transcriptome_reads_fastq_public\",\n"
    "    \"protein_reference_fasta_public\"\n"
    "  ],\n"
    "  \"formal_output_inventory\": [\n"
    "    {\n"
    "      \"public_sample_id\": \"genome_reference_fasta_public\",\n"
    "      \"display_name\": \"Genome Reference Sample Metadata Directory\",\n"
    "      \"object_kind\": \"sample_metadata_directory\",\n"
    "      \"template_id\": \"template.sample_metadata_directory.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"sequence_and_omics_data_ingress\",\n"
    "        \"quality_control_and_preprocessing\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"desktop_workspace\",\n"
    "        \"project_space\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"genome_reference_fasta_public\",\n"
    "      \"display_name\": \"Genome Reference QC Report\",\n"
    "      \"object_kind\": \"qc_report\",\n"
    "      \"template_id\": \"template.qc_report.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"visualization\",\n"
    "        \"reporting\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"genome_reference_fasta_public\",\n"
    "      \"display_name\": \"Genome Reference Sequence Index Repository\",\n"
    "      \"object_kind\": \"sequence_index_repository\",\n"
    "      \"template_id\": \"template.sequence_index_repository.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"scheduler\",\n"
    "        \"project_space\",\n"
    "        \"desktop_workspace\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"genome_reads_fastq_public\",\n"
    "      \"display_name\": \"Genome Reads Sample Metadata Directory\",\n"
    "      \"object_kind\": \"sample_metadata_directory\",\n"
    "      \"template_id\": \"template.sample_metadata_directory.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"sequence_and_omics_data_ingress\",\n"
    "        \"quality_control_and_preprocessing\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"desktop_workspace\",\n"
    "        \"project_space\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/genome_variant_analysis/genome_reads_fastq_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"genome_reads_fastq_public\",\n"
    "      \"display_name\": \"Genome Reads QC Report\",\n"
    "      \"object_kind\": \"qc_report\",\n"
    "      \"template_id\": \"template.qc_report.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"visualization\",\n"
    "        \"reporting\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/genome_variant_analysis/genome_reads_fastq_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"genome_reads_fastq_public\",\n"
    "      \"display_name\": \"Genome Reads Sequence Index Repository\",\n"
    "      \"object_kind\": \"sequence_index_repository\",\n"
    "      \"template_id\": \"template.sequence_index_repository.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"scheduler\",\n"
    "        \"project_space\",\n"
    "        \"desktop_workspace\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/genome_variant_analysis/genome_reads_fastq_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"transcriptome_reads_fastq_public\",\n"
    "      \"display_name\": \"Transcriptome Reads Sample Metadata Directory\",\n"
    "      \"object_kind\": \"sample_metadata_directory\",\n"
    "      \"template_id\": \"template.sample_metadata_directory.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"sequence_and_omics_data_ingress\",\n"
    "        \"quality_control_and_preprocessing\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"desktop_workspace\",\n"
    "        \"project_space\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"transcriptome_reads_fastq_public\",\n"
    "      \"display_name\": \"Transcriptome Reads QC Report\",\n"
    "      \"object_kind\": \"qc_report\",\n"
    "      \"template_id\": \"template.qc_report.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"visualization\",\n"
    "        \"reporting\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"transcriptome_reads_fastq_public\",\n"
    "      \"display_name\": \"Transcriptome Reads Sequence Index Repository\",\n"
    "      \"object_kind\": \"sequence_index_repository\",\n"
    "      \"template_id\": \"template.sequence_index_repository.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"scheduler\",\n"
    "        \"project_space\",\n"
    "        \"desktop_workspace\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"protein_reference_fasta_public\",\n"
    "      \"display_name\": \"Protein Reference Sample Metadata Directory\",\n"
    "      \"object_kind\": \"sample_metadata_directory\",\n"
    "      \"template_id\": \"template.sample_metadata_directory.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"sequence_and_omics_data_ingress\",\n"
    "        \"quality_control_and_preprocessing\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"desktop_workspace\",\n"
    "        \"project_space\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"protein_reference_fasta_public\",\n"
    "      \"display_name\": \"Protein Reference QC Report\",\n"
    "      \"object_kind\": \"qc_report\",\n"
    "      \"template_id\": \"template.qc_report.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"visualization\",\n"
    "        \"reporting\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"protein_reference_fasta_public\",\n"
    "      \"display_name\": \"Protein Reference Sequence Index Repository\",\n"
    "      \"object_kind\": \"sequence_index_repository\",\n"
    "      \"template_id\": \"template.sequence_index_repository.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"scheduler\",\n"
    "        \"project_space\",\n"
    "        \"desktop_workspace\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"protein_metadata_directory_public\",\n"
    "      \"display_name\": \"Protein Sample Metadata Directory\",\n"
    "      \"object_kind\": \"sample_metadata_directory\",\n"
    "      \"template_id\": \"template.sample_metadata_directory.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"sequence_and_omics_data_ingress\",\n"
    "        \"quality_control_and_preprocessing\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"desktop_workspace\",\n"
    "        \"project_space\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"transcriptome_qc_report_public\",\n"
    "      \"display_name\": \"Transcriptome QC Report\",\n"
    "      \"object_kind\": \"qc_report\",\n"
    "      \"template_id\": \"template.qc_report.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"visualization\",\n"
    "        \"reporting\",\n"
    "        \"database\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"sequence_index_repository_public\",\n"
    "      \"display_name\": \"Sequence Index Repository\",\n"
    "      \"object_kind\": \"sequence_index_repository\",\n"
    "      \"template_id\": \"template.sequence_index_repository.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"quality_control_and_preprocessing\",\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"scheduler\",\n"
    "        \"project_space\",\n"
    "        \"desktop_workspace\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/genome_variant_analysis/sequence_index_repository_public\"\n"
    "    },\n"
    "    {\n"
    "      \"public_sample_id\": \"variant_result_package_public\",\n"
    "      \"display_name\": \"Variant Result Package\",\n"
    "      \"object_kind\": \"variant_result_package\",\n"
    "      \"template_id\": \"template.variant_result_package.core\",\n"
    "      \"workflow_ids\": [\n"
    "        \"variation_and_expression_analysis\"\n"
    "      ],\n"
    "      \"integration_targets\": [\n"
    "        \"reporting\",\n"
    "        \"database\",\n"
    "        \"desktop_workspace\"\n"
    "      ],\n"
    "      \"archive_scope\": [\n"
    "        \"view\",\n"
    "        \"reuse\",\n"
    "        \"compare\",\n"
    "        \"archive\"\n"
    "      ],\n"
    "      \"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\",\n"
    "      \"workspace_path\": \"project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public\"\n"
    "    }\n"
    "  ],\n"
    "  \"integration_targets\": [\n"
    "    \"desktop_workspace\",\n"
    "    \"scheduler\",\n"
    "    \"project_space\",\n"
    "    \"visualization\",\n"
    "    \"reporting\",\n"
    "    \"database\"\n"
    "  ],\n"
    "  \"asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json\"\n"
    "}\n";

static const char g_hala_bio_public_delivery_coverage_json[] =
    "{\n"
    "  \"functional\": [\n"
    "    \"deliverable.functional.surface\"\n"
    "  ],\n"
    "  \"performance\": [\n"
    "    \"deliverable.performance.gates\"\n"
    "  ],\n"
    "  \"diagnostic\": [\n"
    "    \"deliverable.diagnostic.bridge_plan\"\n"
    "  ],\n"
    "  \"documentation\": [\n"
    "    \"deliverable.documentation.freeze_contract\"\n"
    "  ],\n"
    "  \"template\": [\n"
    "    \"deliverable.templates.workspace\"\n"
    "  ],\n"
    "  \"asset_archive\": [\n"
    "    \"deliverable.asset_archive.formal_outputs\"\n"
    "  ],\n"
    "  \"public_sample\": [\n"
    "    \"deliverable.public_samples\"\n"
    "  ],\n"
    "  \"public_capabilities\": [\n"
    "    \"detect_input_route\",\n"
    "    \"read_fasta_fastq\",\n"
    "    \"write_fasta_fastq\",\n"
    "    \"build_sample_metadata_directory\",\n"
    "    \"reconcile_samples\",\n"
    "    \"build_qc_report\",\n"
    "    \"build_sequence_index_repository\",\n"
    "    \"archive_formal_asset_records\",\n"
    "    \"validate_formal_asset_archive\",\n"
    "    \"serialize_formal_assets\",\n"
    "    \"compare_formal_assets\",\n"
    "    \"ingest_formal_workspace_assets\"\n"
    "  ],\n"
    "  \"internal_validation_capabilities\": [\n"
    "    \"read_sam_bam_cram_headers\",\n"
    "    \"bridge_raw_vcf_bcf_into_variant_package\",\n"
    "    \"bridge_raw_fai_gzi_into_index_repository\",\n"
    "    \"anchor_extension_execution_chain\",\n"
    "    \"batch_effect_correction_planning\"\n"
    "  ]\n"
    "}\n";

static const char g_hala_bio_public_freeze_readiness_report_json[] =
    "{\n"
    "  \"packet_id\": \"P25-BIO-SEQUENCE-FOUNDATION-001\",\n"
    "  \"stage\": \"foundation_freeze\",\n"
    "  \"status\": \"blocked\",\n"
    "  \"public_capability_count\": 12,\n"
    "  \"internal_validation_capability_count\": 5,\n"
    "  \"formal_object_count\": 5,\n"
    "  \"workflow_count\": 3,\n"
    "  \"stage_deliverable_count\": 7,\n"
    "  \"acceptance_sample_count\": 15,\n"
    "  \"public_sample_count\": 8,\n"
    "  \"archive_record_count\": 16,\n"
    "  \"workflow_asset_pack_count\": 4,\n"
    "  \"external_bridge_count\": 3,\n"
    "  \"promotion_rule_count\": 3,\n"
    "  \"shared_foundation_alignment_count\": 8,\n"
    "  \"integration_target_count\": 6,\n"
    "  \"public_capability_coverage_ratio\": 1.0,\n"
    "  \"internal_validation_coverage_ratio\": 1.0,\n"
    "  \"formal_object_coverage_ratio\": 1.0,\n"
    "  \"workflow_coverage_ratio\": 1.0,\n"
    "  \"stage_deliverable_coverage_ratio\": 1.0,\n"
    "  \"acceptance_sample_coverage_ratio\": 1.0,\n"
    "  \"public_sample_coverage_ratio\": 1.0,\n"
    "  \"archive_record_coverage_ratio\": 1.0,\n"
    "  \"workflow_asset_pack_coverage_ratio\": 1.0,\n"
    "  \"bridge_exit_coverage_ratio\": 1.0,\n"
    "  \"shared_foundation_alignment_ratio\": 1.0,\n"
    "  \"integration_target_coverage_ratio\": 1.0,\n"
    "  \"gate_statuses\": {\n"
    "    \"public_capability_coverage\": true,\n"
    "    \"internal_validation_coverage\": true,\n"
    "    \"formal_object_coverage\": true,\n"
    "    \"workflow_coverage\": true,\n"
    "    \"stage_deliverable_coverage\": true,\n"
    "    \"acceptance_sample_coverage\": true,\n"
    "    \"public_sample_coverage\": true,\n"
    "    \"archive_record_coverage\": true,\n"
    "    \"workflow_asset_pack_coverage\": true,\n"
    "    \"bridge_exit_coverage\": true,\n"
    "    \"shared_foundation_alignment\": true,\n"
    "    \"integration_target_coverage\": true,\n"
    "    \"promotion_rules_documented\": true,\n"
    "    \"public_sample_manifest_declared\": true\n"
    "  },\n"
    "  \"blocking_items\": [],\n"
    "  \"promotion_ready\": true\n"
    "}\n";

static const char* g_hala_bio_public_sample_ids[] = {
    "genome_reference_fasta_public",
    "genome_reads_fastq_public",
    "transcriptome_reads_fastq_public",
    "protein_reference_fasta_public",
    "protein_metadata_directory_public",
    "transcriptome_qc_report_public",
    "sequence_index_repository_public",
    "variant_result_package_public"
};

static const char* g_hala_bio_acceptance_sample_ids[] = {
    "genome_reference_fasta_public",
    "genome_reads_fastq_public",
    "transcriptome_reads_fastq_public",
    "protein_reference_fasta_public"
};

static const char* g_hala_bio_public_formal_output_sample_ids[] = {
    "protein_metadata_directory_public",
    "transcriptome_qc_report_public",
    "sequence_index_repository_public",
    "variant_result_package_public"
};

static const char* g_hala_bio_public_capabilities[] = {
    "detect_input_route",
    "read_fasta_fastq",
    "write_fasta_fastq",
    "build_sample_metadata_directory",
    "reconcile_samples",
    "build_qc_report",
    "build_sequence_index_repository",
    "archive_formal_asset_records",
    "validate_formal_asset_archive",
    "serialize_formal_assets",
    "compare_formal_assets",
    "ingest_formal_workspace_assets"
};

static const char* g_hala_bio_internal_validation_capabilities[] = {
    "read_sam_bam_cram_headers",
    "bridge_raw_vcf_bcf_into_variant_package",
    "bridge_raw_fai_gzi_into_index_repository",
    "anchor_extension_execution_chain",
    "batch_effect_correction_planning"
};

static const char* g_hala_bio_public_workspace_integration_targets[] = {
    "desktop_workspace",
    "scheduler",
    "project_space",
    "visualization",
    "reporting",
    "database"
};

static const char* g_hala_bio_public_delivery_coverage_functional[] = {
    "deliverable.functional.surface"
};

static const char* g_hala_bio_public_delivery_coverage_performance[] = {
    "deliverable.performance.gates"
};

static const char* g_hala_bio_public_delivery_coverage_diagnostic[] = {
    "deliverable.diagnostic.bridge_plan"
};

static const char* g_hala_bio_public_delivery_coverage_documentation[] = {
    "deliverable.documentation.freeze_contract"
};

static const char* g_hala_bio_public_delivery_coverage_template_items[] = {
    "deliverable.templates.workspace"
};

static const char* g_hala_bio_public_delivery_coverage_asset_archive[] = {
    "deliverable.asset_archive.formal_outputs"
};

static const char* g_hala_bio_public_delivery_coverage_public_sample[] = {
    "deliverable.public_samples"
};

static const hala_bio_public_delivery_coverage_t g_hala_bio_public_delivery_coverage = {
    g_hala_bio_public_delivery_coverage_functional,
    (int32_t)(
        sizeof(g_hala_bio_public_delivery_coverage_functional) /
        sizeof(g_hala_bio_public_delivery_coverage_functional[0])),
    g_hala_bio_public_delivery_coverage_performance,
    (int32_t)(
        sizeof(g_hala_bio_public_delivery_coverage_performance) /
        sizeof(g_hala_bio_public_delivery_coverage_performance[0])),
    g_hala_bio_public_delivery_coverage_diagnostic,
    (int32_t)(
        sizeof(g_hala_bio_public_delivery_coverage_diagnostic) /
        sizeof(g_hala_bio_public_delivery_coverage_diagnostic[0])),
    g_hala_bio_public_delivery_coverage_documentation,
    (int32_t)(
        sizeof(g_hala_bio_public_delivery_coverage_documentation) /
        sizeof(g_hala_bio_public_delivery_coverage_documentation[0])),
    g_hala_bio_public_delivery_coverage_template_items,
    (int32_t)(
        sizeof(g_hala_bio_public_delivery_coverage_template_items) /
        sizeof(g_hala_bio_public_delivery_coverage_template_items[0])),
    g_hala_bio_public_delivery_coverage_asset_archive,
    (int32_t)(
        sizeof(g_hala_bio_public_delivery_coverage_asset_archive) /
        sizeof(g_hala_bio_public_delivery_coverage_asset_archive[0])),
    g_hala_bio_public_delivery_coverage_public_sample,
    (int32_t)(
        sizeof(g_hala_bio_public_delivery_coverage_public_sample) /
        sizeof(g_hala_bio_public_delivery_coverage_public_sample[0])),
    g_hala_bio_public_capabilities,
    (int32_t)(sizeof(g_hala_bio_public_capabilities) / sizeof(g_hala_bio_public_capabilities[0])),
    g_hala_bio_internal_validation_capabilities,
    (int32_t)(
        sizeof(g_hala_bio_internal_validation_capabilities) /
        sizeof(g_hala_bio_internal_validation_capabilities[0]))
};

static const char* const g_hala_bio_stage_audience_algorithm_and_omics[] = {
    "bioinformatics_algorithm_engineer",
    "omics_data_researcher"
};

static const char* const g_hala_bio_stage_audience_algorithm_and_integrator[] = {
    "bioinformatics_algorithm_engineer",
    "system_integrator"
};

static const char* const g_hala_bio_stage_audience_algorithm_and_platform[] = {
    "bioinformatics_algorithm_engineer",
    "platform_engineer"
};

static const char* const g_hala_bio_stage_audience_workspace_and_platform[] = {
    "omics_data_researcher",
    "platform_engineer"
};

static const char* const g_hala_bio_stage_audience_algorithm_workspace_platform[] = {
    "bioinformatics_algorithm_engineer",
    "omics_data_researcher",
    "platform_engineer"
};

#define HALA_BIO_STAGE_DELIVERABLE_ENTRY(id, category_text, asset, audience_values) \
    {                                                                                \
        id,                                                                          \
        category_text,                                                               \
        asset,                                                                       \
        "foundation_freeze",                                                         \
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,                                           \
        audience_values,                                                             \
        (int32_t)(sizeof(audience_values) / sizeof((audience_values)[0]))            \
    }

static const hala_bio_stage_deliverable_t g_hala_bio_stage_deliverables[] = {
    HALA_BIO_STAGE_DELIVERABLE_ENTRY(
        "deliverable.functional.surface",
        "functional",
        "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json",
        g_hala_bio_stage_audience_algorithm_and_omics),
    HALA_BIO_STAGE_DELIVERABLE_ENTRY(
        "deliverable.performance.gates",
        "performance",
        "src/hala/bioinformatics/assets/bio_sequence_acceptance_gates.json",
        g_hala_bio_stage_audience_algorithm_and_integrator),
    HALA_BIO_STAGE_DELIVERABLE_ENTRY(
        "deliverable.diagnostic.bridge_plan",
        "diagnostic",
        "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json",
        g_hala_bio_stage_audience_algorithm_and_platform),
    HALA_BIO_STAGE_DELIVERABLE_ENTRY(
        "deliverable.documentation.freeze_contract",
        "documentation",
        "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json",
        g_hala_bio_stage_audience_algorithm_workspace_platform),
    HALA_BIO_STAGE_DELIVERABLE_ENTRY(
        "deliverable.templates.workspace",
        "template",
        "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json",
        g_hala_bio_stage_audience_workspace_and_platform),
    HALA_BIO_STAGE_DELIVERABLE_ENTRY(
        "deliverable.asset_archive.formal_outputs",
        "asset_archive",
        "src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json",
        g_hala_bio_stage_audience_algorithm_workspace_platform),
    HALA_BIO_STAGE_DELIVERABLE_ENTRY(
        "deliverable.public_samples",
        "public_sample",
        "src/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json",
        g_hala_bio_stage_audience_algorithm_and_omics)
};

#undef HALA_BIO_STAGE_DELIVERABLE_ENTRY

static const hala_bio_alignment_entry_t g_hala_bio_shared_foundation_alignment[] = {
    {
        "\u7edf\u4e00\u8fd0\u884c\u65f6\u4e0e\u9519\u8bef\u6a21\u578b",
        "reuse hala_runtime status codes, diagnostic tags, and failure semantics"
    },
    {
        "\u7edf\u4e00\u5185\u5b58\u5206\u914d\u4e0e\u5bf9\u8c61\u6c60",
        "reuse hala_alloc, hala_free, hala_pool, and zero-copy text spans"
    },
    {
        "\u6570\u7ec4\u5f20\u91cf\u4e0e\u7a00\u758f\u5bb9\u5668",
        "do not define a second tensor or sparse object family inside the topic"
    },
    {
        "\u6570\u503c\u4e0e\u7279\u6b8a\u51fd\u6570\u6838\u5fc3",
        "statistical estimation, calibration, and special-function-heavy steps must be written back to the shared numeric core"
    },
    {
        "\u4f18\u5316\u4e0e\u81ea\u52a8\u5fae\u5206",
        "optimization or differentiable calibration paths must reuse the shared optimizer and autodiff surface"
    },
    {
        "\u4efb\u52a1\u8c03\u5ea6\u4e0e\u5de5\u4f5c\u7a83\u53d6",
        "batch execution promotion remains under the shared scheduler only"
    },
    {
        "SIMD \u4e0e CPU \u5fae\u5185\u6838",
        "avx2 promotion is gated by user-visible sequence scanning wins"
    },
    {
        "GPU \u540e\u7aef\u4e0e\u8bbe\u5907\u62bd\u8c61",
        "cuda and avx512 remain documented paths with mandatory low-spec fallback"
    }
};

static const hala_bio_public_freeze_gate_status_t g_hala_bio_public_freeze_gate_statuses[] = {
    { "public_capability_coverage", true },
    { "internal_validation_coverage", true },
    { "formal_object_coverage", true },
    { "workflow_coverage", true },
    { "stage_deliverable_coverage", true },
    { "acceptance_sample_coverage", true },
    { "public_sample_coverage", true },
    { "archive_record_coverage", true },
    { "workflow_asset_pack_coverage", true },
    { "bridge_exit_coverage", true },
    { "shared_foundation_alignment", true },
    { "integration_target_coverage", true },
    { "promotion_rules_documented", true },
    { "public_sample_manifest_declared", true }
};

static const char* g_hala_bio_public_freeze_blocking_items[] = {
    NULL
};

static const hala_bio_public_freeze_readiness_report_t g_hala_bio_public_freeze_readiness_report = {
    "P25-BIO-SEQUENCE-FOUNDATION-001",
    "foundation_freeze",
    "ready",
    12,
    5,
    5,
    3,
    (int32_t)(sizeof(g_hala_bio_stage_deliverables) / sizeof(g_hala_bio_stage_deliverables[0])),
    15,
    8,
    16,
    4,
    3,
    3,
    (int32_t)(
        sizeof(g_hala_bio_shared_foundation_alignment) /
        sizeof(g_hala_bio_shared_foundation_alignment[0])),
    6,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    g_hala_bio_public_freeze_gate_statuses,
    (int32_t)(
        sizeof(g_hala_bio_public_freeze_gate_statuses) /
        sizeof(g_hala_bio_public_freeze_gate_statuses[0])),
    NULL,
    0,
    true
};

static const hala_bio_external_bridge_t g_hala_bio_external_bridges[] = {
    {
        "alignment_bridge_sam_bam_cram",
        "SAM/BAM/CRAM alignment inputs",
        "header-level intake and metadata routing only",
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        "replace bridge-only alignment intake with self-owned alignment object and anchor extension chain before public promotion",
        "alignment objects, diagnostics, and benchmark traces are emitted without relying on external parsing runtimes"
    },
    {
        "variant_bridge_vcf_bcf",
        "VCF/BCF raw variant inputs",
        "bridge raw variant files into variant_result_package only",
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        "promote raw variant intake into self-owned variant package generation with unified metadata and filter diagnostics",
        "variant_result_package is generated and compared entirely through HaLa-owned objects"
    },
    {
        "index_bridge_fai_gzi",
        "FAI/GZI raw index inputs",
        "bridge raw index evidence into sequence_index_repository only",
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        "replace raw external index dependence with self-owned k-mer and fast index objects as the first usable baseline",
        "sequence_index_repository builds and round-trips without any external index parser"
    }
};

static const hala_bio_promotion_rule_t g_hala_bio_promotion_rules[] = {
    {
        "kmer_fast_index",
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "first_usable_capabilities",
        "self-owned k-mer counting and index repository round-trip pass all public acceptance samples with traceable metadata"
    },
    {
        "anchor_extension_execution_chain",
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "cross_module_coordination",
        "alignment execution chain emits stable diagnostics, benchmark traces, and failure explanations under the unified runtime"
    },
    {
        "variant_package_generation",
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION,
        HALA_BIO_COMMITMENT_MAINLINE_READY,
        "performance_closure",
        "variant result packages meet metadata, version trace, and shared benchmark thresholds across workflows"
    }
};

#define HALA_BIO_PUBLIC_ARCHIVE_ASSET_PATH "src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json"
#define HALA_BIO_PUBLIC_WORKSPACE_NONE ""
#define HALA_BIO_PUBLIC_WORKSPACE_GENOME_REFERENCE \
    "project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public"
#define HALA_BIO_PUBLIC_WORKSPACE_GENOME_READS \
    "project://bio_sequence_foundation/genome_variant_analysis/genome_reads_fastq_public"
#define HALA_BIO_PUBLIC_WORKSPACE_TRANSCRIPTOME_READS \
    "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public"
#define HALA_BIO_PUBLIC_WORKSPACE_PROTEIN_REFERENCE \
    "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public"
#define HALA_BIO_PUBLIC_WORKSPACE_SEQUENCE_INDEX_REPOSITORY \
    "project://bio_sequence_foundation/genome_variant_analysis/sequence_index_repository_public"
#define HALA_BIO_PUBLIC_WORKSPACE_VARIANT_RESULT_PACKAGE \
    "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public"
#define HALA_BIO_PUBLIC_OUTPUT_ENTRY(sample, display, kind, template, workspace, wf0, wf1, wf_count, tgt0, tgt1, tgt2, tgt_count) \
    {                                                                                                                              \
        sample,                                                                                                                    \
        display,                                                                                                                   \
        kind,                                                                                                                      \
        template,                                                                                                                  \
        { wf0, wf1, NULL, NULL },                                                                                                  \
        wf_count,                                                                                                                  \
        { tgt0, tgt1, tgt2, NULL },                                                                                                \
        tgt_count,                                                                                                                 \
        { "view", "reuse", "compare", "archive" },                                                                                \
        4,                                                                                                                         \
        HALA_BIO_PUBLIC_ARCHIVE_ASSET_PATH,                                                                                        \
        workspace                                                                                                                  \
    }

static const hala_bio_public_formal_output_t g_hala_bio_public_formal_outputs[] = {
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "genome_reference_fasta_public",
        "Genome Reference Sample Metadata Directory",
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        "template.sample_metadata_directory.core",
        HALA_BIO_PUBLIC_WORKSPACE_GENOME_REFERENCE,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        2,
        "desktop_workspace",
        "project_space",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "genome_reference_fasta_public",
        "Genome Reference QC Report",
        HALA_BIO_OBJECT_QC_REPORT,
        "template.qc_report.core",
        HALA_BIO_PUBLIC_WORKSPACE_GENOME_REFERENCE,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "visualization",
        "reporting",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "genome_reference_fasta_public",
        "Genome Reference Sequence Index Repository",
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        "template.sequence_index_repository.core",
        HALA_BIO_PUBLIC_WORKSPACE_GENOME_REFERENCE,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "scheduler",
        "project_space",
        "desktop_workspace",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "genome_reads_fastq_public",
        "Genome Reads Sample Metadata Directory",
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        "template.sample_metadata_directory.core",
        HALA_BIO_PUBLIC_WORKSPACE_GENOME_READS,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        2,
        "desktop_workspace",
        "project_space",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "genome_reads_fastq_public",
        "Genome Reads QC Report",
        HALA_BIO_OBJECT_QC_REPORT,
        "template.qc_report.core",
        HALA_BIO_PUBLIC_WORKSPACE_GENOME_READS,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "visualization",
        "reporting",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "genome_reads_fastq_public",
        "Genome Reads Sequence Index Repository",
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        "template.sequence_index_repository.core",
        HALA_BIO_PUBLIC_WORKSPACE_GENOME_READS,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "scheduler",
        "project_space",
        "desktop_workspace",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "transcriptome_reads_fastq_public",
        "Transcriptome Reads Sample Metadata Directory",
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        "template.sample_metadata_directory.core",
        HALA_BIO_PUBLIC_WORKSPACE_TRANSCRIPTOME_READS,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        2,
        "desktop_workspace",
        "project_space",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "transcriptome_reads_fastq_public",
        "Transcriptome Reads QC Report",
        HALA_BIO_OBJECT_QC_REPORT,
        "template.qc_report.core",
        HALA_BIO_PUBLIC_WORKSPACE_TRANSCRIPTOME_READS,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "visualization",
        "reporting",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "transcriptome_reads_fastq_public",
        "Transcriptome Reads Sequence Index Repository",
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        "template.sequence_index_repository.core",
        HALA_BIO_PUBLIC_WORKSPACE_TRANSCRIPTOME_READS,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "scheduler",
        "project_space",
        "desktop_workspace",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "protein_reference_fasta_public",
        "Protein Reference Sample Metadata Directory",
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        "template.sample_metadata_directory.core",
        HALA_BIO_PUBLIC_WORKSPACE_PROTEIN_REFERENCE,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        2,
        "desktop_workspace",
        "project_space",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "protein_reference_fasta_public",
        "Protein Reference QC Report",
        HALA_BIO_OBJECT_QC_REPORT,
        "template.qc_report.core",
        HALA_BIO_PUBLIC_WORKSPACE_PROTEIN_REFERENCE,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "visualization",
        "reporting",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "protein_reference_fasta_public",
        "Protein Reference Sequence Index Repository",
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        "template.sequence_index_repository.core",
        HALA_BIO_PUBLIC_WORKSPACE_PROTEIN_REFERENCE,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "scheduler",
        "project_space",
        "desktop_workspace",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "protein_metadata_directory_public",
        "Protein Sample Metadata Directory",
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        "template.sample_metadata_directory.core",
        HALA_BIO_PUBLIC_WORKSPACE_PROTEIN_REFERENCE,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        2,
        "desktop_workspace",
        "project_space",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "transcriptome_qc_report_public",
        "Transcriptome QC Report",
        HALA_BIO_OBJECT_QC_REPORT,
        "template.qc_report.core",
        HALA_BIO_PUBLIC_WORKSPACE_TRANSCRIPTOME_READS,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "visualization",
        "reporting",
        "database",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "sequence_index_repository_public",
        "Sequence Index Repository",
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        "template.sequence_index_repository.core",
        HALA_BIO_PUBLIC_WORKSPACE_SEQUENCE_INDEX_REPOSITORY,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        2,
        "scheduler",
        "project_space",
        "desktop_workspace",
        3),
    HALA_BIO_PUBLIC_OUTPUT_ENTRY(
        "variant_result_package_public",
        "Variant Result Package",
        HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
        "template.variant_result_package.core",
        HALA_BIO_PUBLIC_WORKSPACE_VARIANT_RESULT_PACKAGE,
        "variation_and_expression_analysis",
        NULL,
        1,
        "reporting",
        "database",
        "desktop_workspace",
        3)
};

#define HALA_BIO_PUBLIC_OUTPUT_SAMPLE_ENTRY(sample_id_value, title_value, format_value, molecule_value, workflow_role_value, object_kind_value, asset_kind_value, source_archive_record_id_value, expected_record_count_value, expected_total_bases_value, expected_ambiguous_bases_value, expected_bridge_required_value, template_id_value, workspace_path_value, lane0, lane1, lane2, lane3, lane_count_value) \
    {                                                                                                                                                                                                                                                                                                                                                                   \
        sample_id_value,                                                                                                                                                                                                                                                                                                                                                \
        title_value,                                                                                                                                                                                                                                                                                                                                                    \
        format_value,                                                                                                                                                                                                                                                                                                                                                   \
        molecule_value,                                                                                                                                                                                                                                                                                                                                                 \
        workflow_role_value,                                                                                                                                                                                                                                                                                                                                            \
        object_kind_value,                                                                                                                                                                                                                                                                                                                                              \
        asset_kind_value,                                                                                                                                                                                                                                                                                                                                               \
        source_archive_record_id_value,                                                                                                                                                                                                                                                                                                                                 \
        expected_record_count_value,                                                                                                                                                                                                                                                                                                                                    \
        expected_total_bases_value,                                                                                                                                                                                                                                                                                                                                     \
        expected_ambiguous_bases_value,                                                                                                                                                                                                                                                                                                                                 \
        expected_bridge_required_value,                                                                                                                                                                                                                                                                                                                                 \
        template_id_value,                                                                                                                                                                                                                                                                                                                                              \
        workspace_path_value,                                                                                                                                                                                                                                                                                                                                           \
        { lane0, lane1, lane2, lane3 },                                                                                                                                                                                                                                                                                                                                 \
        lane_count_value                                                                                                                                                                                                                                                                                                                                                \
    }

static const hala_bio_public_formal_output_sample_t g_hala_bio_public_formal_output_samples[] = {
    HALA_BIO_PUBLIC_OUTPUT_SAMPLE_ENTRY(
        "protein_metadata_directory_public",
        "Protein Sample Metadata Directory",
        HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_MOLECULE_PROTEIN,
        "sequence_and_omics_data_ingress",
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY,
        "archive.sample_metadata_directory.protein_reference_fasta_public",
        2,
        25,
        0,
        false,
        "template.sample_metadata_directory.core",
        HALA_BIO_PUBLIC_WORKSPACE_PROTEIN_REFERENCE,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        NULL,
        NULL,
        2),
    HALA_BIO_PUBLIC_OUTPUT_SAMPLE_ENTRY(
        "transcriptome_qc_report_public",
        "Transcriptome QC Report",
        HALA_BIO_FORMAT_QC_REPORT,
        HALA_BIO_MOLECULE_RNA,
        "quality_control_and_preprocessing",
        HALA_BIO_OBJECT_QC_REPORT,
        HALA_BIO_ASSET_QC_REPORT,
        "archive.qc_report.transcriptome_reads_fastq_public",
        2,
        24,
        1,
        false,
        "template.qc_report.core",
        HALA_BIO_PUBLIC_WORKSPACE_TRANSCRIPTOME_READS,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        NULL,
        2),
    HALA_BIO_PUBLIC_OUTPUT_SAMPLE_ENTRY(
        "sequence_index_repository_public",
        "Sequence Index Repository",
        HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO,
        HALA_BIO_MOLECULE_DNA,
        "variation_and_expression_analysis",
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        HALA_BIO_ASSET_INDEX_REPOSITORY,
        "archive.sequence_index_repository.raw_fasta_index_bridge_internal",
        2,
        38,
        0,
        false,
        "template.sequence_index_repository.core",
        HALA_BIO_PUBLIC_WORKSPACE_SEQUENCE_INDEX_REPOSITORY,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        NULL,
        2),
    HALA_BIO_PUBLIC_OUTPUT_SAMPLE_ENTRY(
        "variant_result_package_public",
        "Variant Result Package",
        HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE,
        HALA_BIO_MOLECULE_DNA,
        "variation_and_expression_analysis",
        HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
        HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE,
        "archive.variant_result_package.raw_vcf_bridge_internal",
        1,
        0,
        0,
        false,
        "template.variant_result_package.core",
        HALA_BIO_PUBLIC_WORKSPACE_VARIANT_RESULT_PACKAGE,
        "variation_and_expression_analysis",
        NULL,
        NULL,
        NULL,
        1)
};

static const hala_bio_public_workspace_entry_t g_hala_bio_public_workspace_entry = {
    "workspace_entry.bio_sequence_foundation",
    "P25-BIO-SEQUENCE-FOUNDATION-001",
    "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json",
    g_hala_bio_public_sample_ids,
    (int32_t)(sizeof(g_hala_bio_public_sample_ids) / sizeof(g_hala_bio_public_sample_ids[0])),
    g_hala_bio_acceptance_sample_ids,
    (int32_t)(
        sizeof(g_hala_bio_acceptance_sample_ids) /
        sizeof(g_hala_bio_acceptance_sample_ids[0])),
    g_hala_bio_public_formal_outputs,
    (int32_t)(
        sizeof(g_hala_bio_public_formal_outputs) /
        sizeof(g_hala_bio_public_formal_outputs[0])),
    g_hala_bio_public_workspace_integration_targets,
    (int32_t)(
        sizeof(g_hala_bio_public_workspace_integration_targets) /
        sizeof(g_hala_bio_public_workspace_integration_targets[0]))
};

#define HALA_BIO_FORMAL_OBJECT_ENTRY(kind, display, asset, commit, wf0, wf1, wf2, wf_count, tgt0, tgt1, tgt2, tgt_count) \
    {                                                                                                                      \
        kind,                                                                                                              \
        display,                                                                                                           \
        asset,                                                                                                             \
        commit,                                                                                                            \
        { wf0, wf1, wf2, NULL },                                                                                           \
        wf_count,                                                                                                          \
        { tgt0, tgt1, tgt2, NULL },                                                                                        \
        tgt_count                                                                                                          \
    }

static const hala_bio_formal_object_contract_t g_hala_bio_formal_object_contracts[] = {
    HALA_BIO_FORMAL_OBJECT_ENTRY(
        HALA_BIO_OBJECT_SEQUENCE_BATCH,
        "Sequence Batch",
        "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json#template.sequence_batch.core",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        3,
        "desktop_workspace",
        "project_space",
        "scheduler",
        3),
    HALA_BIO_FORMAL_OBJECT_ENTRY(
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        "Sample Metadata Directory",
        "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json#template.sample_metadata_directory.core",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        NULL,
        2,
        "desktop_workspace",
        "project_space",
        "database",
        3),
    HALA_BIO_FORMAL_OBJECT_ENTRY(
        HALA_BIO_OBJECT_QC_REPORT,
        "QC Report",
        "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json#template.qc_report.core",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        2,
        "visualization",
        "reporting",
        "database",
        3),
    HALA_BIO_FORMAL_OBJECT_ENTRY(
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        "Sequence Index Repository",
        "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json#template.sequence_index_repository.core",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "quality_control_and_preprocessing",
        "variation_and_expression_analysis",
        NULL,
        2,
        "scheduler",
        "project_space",
        "desktop_workspace",
        3),
    HALA_BIO_FORMAL_OBJECT_ENTRY(
        HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
        "Variant Result Package",
        "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json#template.variant_result_package.core",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "variation_and_expression_analysis",
        NULL,
        NULL,
        1,
        "reporting",
        "database",
        "desktop_workspace",
        3)
};

#define HALA_BIO_FORMAL_ASSET_PACK_ENTRY(pack, display, asset, commit, wf0, wf1, wf_count, tgt0, tgt1, tgt2, tgt_count) \
    {                                                                                                                      \
        pack,                                                                                                              \
        display,                                                                                                           \
        asset,                                                                                                             \
        commit,                                                                                                            \
        { wf0, wf1, NULL, NULL },                                                                                          \
        wf_count,                                                                                                          \
        { tgt0, tgt1, tgt2, NULL },                                                                                        \
        tgt_count                                                                                                          \
    }

static const hala_bio_formal_asset_pack_t g_hala_bio_formal_asset_packs[] = {
    HALA_BIO_FORMAL_ASSET_PACK_ENTRY(
        "pack.sequence_intake_workspace",
        "Sequence Intake Workspace Pack",
        "src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json#archive.sample_metadata_directory.genome_reads_fastq_public",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "sequence_and_omics_data_ingress",
        NULL,
        1,
        "desktop_workspace",
        "project_space",
        NULL,
        2),
    HALA_BIO_FORMAL_ASSET_PACK_ENTRY(
        "pack.qc_and_index_workspace",
        "QC and Index Workspace Pack",
        "src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json#archive.sequence_index_repository.genome_reads_fastq_public",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "quality_control_and_preprocessing",
        NULL,
        1,
        "scheduler",
        "reporting",
        "desktop_workspace",
        3),
    HALA_BIO_FORMAL_ASSET_PACK_ENTRY(
        "pack.variant_analysis_workspace",
        "Variant Analysis Workspace Pack",
        "src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json#archive.variant_result_package.raw_vcf_bridge_internal",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "variation_and_expression_analysis",
        NULL,
        1,
        "reporting",
        "database",
        "desktop_workspace",
        3),
    HALA_BIO_FORMAL_ASSET_PACK_ENTRY(
        "pack.reference_sequence_workspace",
        "Reference Sequence Workspace Pack",
        "src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json#archive.sequence_index_repository.genome_reference_fasta_public",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        2,
        "desktop_workspace",
        "project_space",
        "scheduler",
        3),
    HALA_BIO_FORMAL_ASSET_PACK_ENTRY(
        "pack.proteome_reference_workspace",
        "Proteome Reference Workspace Pack",
        "src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json#archive.sequence_index_repository.protein_reference_fasta_public",
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE,
        "sequence_and_omics_data_ingress",
        "quality_control_and_preprocessing",
        2,
        "desktop_workspace",
        "project_space",
        "scheduler",
        3)
};

#define HALA_BIO_WORKFLOW_CONTRACT_ENTRY(id, display, req0, req1, req2, req_count, out0, out1, out_count, commit) \
    {                                                                                                               \
        id,                                                                                                         \
        display,                                                                                                    \
        { req0, req1, req2, HALA_BIO_OBJECT_UNKNOWN },                                                             \
        req_count,                                                                                                  \
        { out0, out1, HALA_BIO_OBJECT_UNKNOWN, HALA_BIO_OBJECT_UNKNOWN },                                          \
        out_count,                                                                                                  \
        commit                                                                                                      \
    }

static const hala_bio_workflow_contract_t g_hala_bio_workflow_contracts[] = {
    HALA_BIO_WORKFLOW_CONTRACT_ENTRY(
        "sequence_and_omics_data_ingress",
        "Sequence and Omics Data Ingress",
        HALA_BIO_OBJECT_SEQUENCE_BATCH,
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_OBJECT_UNKNOWN,
        2,
        HALA_BIO_OBJECT_SEQUENCE_BATCH,
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        2,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE),
    HALA_BIO_WORKFLOW_CONTRACT_ENTRY(
        "quality_control_and_preprocessing",
        "Quality Control and Preprocessing",
        HALA_BIO_OBJECT_SEQUENCE_BATCH,
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_OBJECT_UNKNOWN,
        2,
        HALA_BIO_OBJECT_QC_REPORT,
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        2,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE),
    HALA_BIO_WORKFLOW_CONTRACT_ENTRY(
        "variation_and_expression_analysis",
        "Variation and Expression Analysis",
        HALA_BIO_OBJECT_SEQUENCE_BATCH,
        HALA_BIO_OBJECT_QC_REPORT,
        HALA_BIO_OBJECT_INDEX_REPOSITORY,
        3,
        HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
        HALA_BIO_OBJECT_UNKNOWN,
        1,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE)
};

#undef HALA_BIO_PUBLIC_OUTPUT_SAMPLE_ENTRY
#undef HALA_BIO_PUBLIC_OUTPUT_ENTRY
#undef HALA_BIO_PUBLIC_ARCHIVE_ASSET_PATH

static char hala_bio_ascii_upper(char c) {
    if (c >= 'a' && c <= 'z') {
        return (char)(c - ('a' - 'A'));
    }
    return c;
}

static char hala_bio_ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

static bool hala_bio_is_space_char(char c) {
    return (c == ' ') || (c == '\t') || (c == '\r') || (c == '\n') || (c == '\f') || (c == '\v');
}

static void hala_bio_copy_text(char* dst, size_t capacity, const char* src) {
    if (!dst || capacity == 0U) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, capacity, "%s", src);
}

static void hala_bio_copy_span(char* dst, size_t capacity, const char* src, size_t len) {
    if (!dst || capacity == 0U) {
        return;
    }
    if (!src || len == 0U) {
        dst[0] = '\0';
        return;
    }
    if (len >= capacity) {
        len = capacity - 1U;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

/* Avoid copying the larger formal asset structs by value when a caller only
   needs a zeroed object for reuse inside nested intake paths. */
static void hala_bio_input_route_reset_in_place(hala_bio_input_route_t* route) {
    if (!route) {
        return;
    }
    memset(route, 0, sizeof(*route));
}

static void hala_bio_qc_report_reset_in_place(hala_bio_qc_report_t* report) {
    if (!report) {
        return;
    }
    memset(report, 0, sizeof(*report));
}

static void hala_bio_variant_result_package_reset_in_place(
    hala_bio_variant_result_package_t* package_info)
{
    if (!package_info) {
        return;
    }
    memset(package_info, 0, sizeof(*package_info));
}

static void hala_bio_intake_bundle_reset_in_place(hala_bio_intake_bundle_t* bundle) {
    if (!bundle) {
        return;
    }
    memset(bundle, 0, sizeof(*bundle));
}

static bool hala_bio_has_suffix(const char* text, const char* suffix) {
    size_t text_len;
    size_t suffix_len;
    size_t i;

    if (!text || !suffix) {
        return false;
    }
    text_len = strlen(text);
    suffix_len = strlen(suffix);
    if (suffix_len > text_len) {
        return false;
    }
    for (i = 0U; i < suffix_len; ++i) {
        if (hala_bio_ascii_lower(text[text_len - suffix_len + i]) != hala_bio_ascii_lower(suffix[i])) {
            return false;
        }
    }
    return true;
}

static void hala_bio_trim_view(const char** ptr, size_t* len) {
    size_t start = 0U;
    size_t end;

    if (!ptr || !len || !*ptr) {
        return;
    }
    while (start < *len && hala_bio_is_space_char((*ptr)[start])) {
        ++start;
    }
    end = *len;
    while (end > start && hala_bio_is_space_char((*ptr)[end - 1U])) {
        --end;
    }
    *ptr += start;
    *len = end - start;
}

static bool hala_bio_span_equals(const char* ptr, size_t len, const char* text) {
    if (!ptr || !text) {
        return false;
    }
    return (strlen(text) == len) && (memcmp(ptr, text, len) == 0);
}

static bool hala_bio_span_equals_nocase(const char* ptr, size_t len, const char* text) {
    size_t i;
    size_t text_len;

    if (!ptr || !text) {
        return false;
    }
    text_len = strlen(text);
    if (text_len != len) {
        return false;
    }
    for (i = 0U; i < len; ++i) {
        if (hala_bio_ascii_lower(ptr[i]) != hala_bio_ascii_lower(text[i])) {
            return false;
        }
    }
    return true;
}

static bool hala_bio_span_has_prefix_nocase(const char* ptr, size_t len, const char* prefix) {
    size_t i;
    size_t prefix_len;

    if (!ptr || !prefix) {
        return false;
    }
    prefix_len = strlen(prefix);
    if (len < prefix_len) {
        return false;
    }
    for (i = 0U; i < prefix_len; ++i) {
        if (hala_bio_ascii_lower(ptr[i]) != hala_bio_ascii_lower(prefix[i])) {
            return false;
        }
    }
    return true;
}

static bool hala_bio_text_contains_nocase(const char* text, const char* needle) {
    size_t needle_len;
    const char* cursor;

    if (!text || !needle || needle[0] == '\0') {
        return false;
    }
    needle_len = strlen(needle);
    for (cursor = text; *cursor != '\0'; ++cursor) {
        size_t i = 0U;
        while (i < needle_len &&
               cursor[i] != '\0' &&
               hala_bio_ascii_lower(cursor[i]) == hala_bio_ascii_lower(needle[i])) {
            ++i;
        }
        if (i == needle_len) {
            return true;
        }
    }
    return false;
}

static bool hala_bio_is_decimal_span(const char* ptr, size_t len) {
    size_t i;

    if (!ptr || len == 0U) {
        return false;
    }
    for (i = 0U; i < len; ++i) {
        if (ptr[i] < '0' || ptr[i] > '9') {
            return false;
        }
    }
    return true;
}

static bool hala_bio_is_dna_iupac(char c) {
    switch (hala_bio_ascii_upper(c)) {
        case 'A':
        case 'C':
        case 'G':
        case 'T':
        case 'R':
        case 'Y':
        case 'S':
        case 'W':
        case 'K':
        case 'M':
        case 'B':
        case 'D':
        case 'H':
        case 'V':
        case 'N':
            return true;
        default:
            return false;
    }
}

static bool hala_bio_is_rna_iupac(char c) {
    switch (hala_bio_ascii_upper(c)) {
        case 'A':
        case 'C':
        case 'G':
        case 'U':
        case 'R':
        case 'Y':
        case 'S':
        case 'W':
        case 'K':
        case 'M':
        case 'B':
        case 'D':
        case 'H':
        case 'V':
        case 'N':
            return true;
        default:
            return false;
    }
}

static hala_bio_molecule_t hala_bio_molecule_hint_from_text(const char* text) {
    if (!text || text[0] == '\0') {
        return HALA_BIO_MOLECULE_UNKNOWN;
    }
    if (hala_bio_text_contains_nocase(text, "molecule=protein") ||
        hala_bio_text_contains_nocase(text, "molecule:protein") ||
        hala_bio_text_contains_nocase(text, "type=protein") ||
        hala_bio_text_contains_nocase(text, "type:protein") ||
        hala_bio_text_contains_nocase(text, "protein") ||
        hala_bio_text_contains_nocase(text, "peptide") ||
        hala_bio_text_contains_nocase(text, "amino")) {
        return HALA_BIO_MOLECULE_PROTEIN;
    }
    if (hala_bio_text_contains_nocase(text, "molecule=rna") ||
        hala_bio_text_contains_nocase(text, "molecule:rna") ||
        hala_bio_text_contains_nocase(text, "type=rna") ||
        hala_bio_text_contains_nocase(text, "type:rna") ||
        hala_bio_text_contains_nocase(text, " transcript") ||
        hala_bio_text_contains_nocase(text, "mrna") ||
        hala_bio_text_contains_nocase(text, "trna") ||
        hala_bio_text_contains_nocase(text, "rrna")) {
        return HALA_BIO_MOLECULE_RNA;
    }
    if (hala_bio_text_contains_nocase(text, "molecule=dna") ||
        hala_bio_text_contains_nocase(text, "molecule:dna") ||
        hala_bio_text_contains_nocase(text, "type=dna") ||
        hala_bio_text_contains_nocase(text, "type:dna") ||
        hala_bio_text_contains_nocase(text, "genome") ||
        hala_bio_text_contains_nocase(text, "chromosome")) {
        return HALA_BIO_MOLECULE_DNA;
    }
    return HALA_BIO_MOLECULE_UNKNOWN;
}

static hala_bio_molecule_t hala_bio_molecule_hint_from_source_name(const char* source_name) {
    if (!source_name || source_name[0] == '\0') {
        return HALA_BIO_MOLECULE_UNKNOWN;
    }
    if (hala_bio_has_suffix(source_name, ".faa") ||
        hala_bio_has_suffix(source_name, ".pep") ||
        hala_bio_text_contains_nocase(source_name, "protein") ||
        hala_bio_text_contains_nocase(source_name, "peptide")) {
        return HALA_BIO_MOLECULE_PROTEIN;
    }
    if (hala_bio_has_suffix(source_name, ".frn") ||
        hala_bio_text_contains_nocase(source_name, "transcript") ||
        hala_bio_text_contains_nocase(source_name, "rna")) {
        return HALA_BIO_MOLECULE_RNA;
    }
    if (hala_bio_has_suffix(source_name, ".fna") ||
        hala_bio_text_contains_nocase(source_name, "genome") ||
        hala_bio_text_contains_nocase(source_name, "dna")) {
        return HALA_BIO_MOLECULE_DNA;
    }
    return HALA_BIO_MOLECULE_UNKNOWN;
}

static hala_status_t hala_bio_split_tabs(
    const char* ptr,
    size_t len,
    const char** starts,
    size_t* lens,
    int32_t max_fields,
    int32_t* out_count)
{
    int32_t count = 0;
    size_t start = 0U;
    size_t i;

    if (!ptr || !starts || !lens || max_fields <= 0 || !out_count) {
        return HALA_ERR_INVALID_ARG;
    }
    if (len == 0U) {
        *out_count = 0;
        return HALA_OK;
    }
    for (i = 0U; i <= len; ++i) {
        if (i == len || ptr[i] == '\t') {
            if (count >= max_fields) {
                return HALA_ERR_RESOURCE;
            }
            starts[count] = ptr + start;
            lens[count] = i - start;
            ++count;
            start = i + 1U;
        }
    }
    *out_count = count;
    return HALA_OK;
}

static bool hala_bio_is_probable_fasta_index_text(const char* data, size_t len) {
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;

    if (!data || len == 0U) {
        return false;
    }
    while (hala_bio_next_line(data, len, &offset, &line_no, &line)) {
        const char* fields[8];
        size_t field_lens[8];
        int32_t field_count = 0;
        hala_status_t status;

        hala_bio_trim_view(&line.ptr, &line.len);
        if (line.len == 0U) {
            continue;
        }
        status = hala_bio_split_tabs(line.ptr, line.len, fields, field_lens, 8, &field_count);
        if (status != HALA_OK || field_count < 5) {
            return false;
        }
        if (field_lens[0] == 0U) {
            return false;
        }
        if (!hala_bio_is_decimal_span(fields[1], field_lens[1]) ||
            !hala_bio_is_decimal_span(fields[2], field_lens[2]) ||
            !hala_bio_is_decimal_span(fields[3], field_lens[3]) ||
            !hala_bio_is_decimal_span(fields[4], field_lens[4])) {
            return false;
        }
        return true;
    }
    return false;
}

static bool hala_bio_is_probable_sam_header_tag(const char* ptr, size_t len) {
    return hala_bio_span_equals_nocase(ptr, len, "@HD") ||
           hala_bio_span_equals_nocase(ptr, len, "@SQ") ||
           hala_bio_span_equals_nocase(ptr, len, "@RG") ||
           hala_bio_span_equals_nocase(ptr, len, "@PG") ||
           hala_bio_span_equals_nocase(ptr, len, "@CO");
}

static bool hala_bio_is_probable_sam_text(const char* data, size_t len) {
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;

    if (!data || len == 0U) {
        return false;
    }
    while (hala_bio_next_line(data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        const char* fields[32];
        size_t field_lens[32];
        int32_t field_count = 0;
        hala_status_t status;

        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U) {
            continue;
        }
        status = hala_bio_split_tabs(ptr, line_len, fields, field_lens, 32, &field_count);
        if (status != HALA_OK || field_count <= 0) {
            return false;
        }
        if (ptr[0] == '@') {
            return (field_count >= 2) && hala_bio_is_probable_sam_header_tag(fields[0], field_lens[0]);
        }
        if (field_count < 11) {
            return false;
        }
        if (field_lens[0] == 0U) {
            return false;
        }
        return hala_bio_is_decimal_span(fields[1], field_lens[1]) &&
               hala_bio_is_decimal_span(fields[3], field_lens[3]) &&
               hala_bio_is_decimal_span(fields[4], field_lens[4]);
    }
    return false;
}

static bool hala_bio_is_probable_gzip_index_memory(const void* data, size_t len) {
    uint64_t pair_count;

    if (!data || len < 8U) {
        return false;
    }
    memcpy(&pair_count, data, sizeof(pair_count));
    if (pair_count > (uint64_t)((SIZE_MAX - 8U) / 16U)) {
        return false;
    }
    return len == 8U + (size_t)pair_count * 16U;
}

static hala_status_t hala_bio_parse_i32_span(const char* ptr, size_t len, int32_t* out_value) {
    char buffer[64];
    long value;
    char* end = NULL;

    if (!ptr || !out_value || len == 0U || len >= sizeof(buffer)) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_span(buffer, sizeof(buffer), ptr, len);
    value = strtol(buffer, &end, 10);
    if (!end || *end != '\0') {
        return HALA_ERR_FORMAT;
    }
    if (value < INT32_MIN || value > INT32_MAX) {
        return HALA_ERR_OVERFLOW;
    }
    *out_value = (int32_t)value;
    return HALA_OK;
}

static hala_status_t hala_bio_parse_i64_span(const char* ptr, size_t len, int64_t* out_value) {
    char buffer[64];
    long long value;
    char* end = NULL;

    if (!ptr || !out_value || len == 0U || len >= sizeof(buffer)) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_span(buffer, sizeof(buffer), ptr, len);
    value = strtoll(buffer, &end, 10);
    if (!end || *end != '\0') {
        return HALA_ERR_FORMAT;
    }
    *out_value = (int64_t)value;
    return HALA_OK;
}

static hala_status_t hala_bio_parse_u64_span(const char* ptr, size_t len, uint64_t* out_value) {
    char buffer[64];
    unsigned long long value;
    char* end = NULL;

    if (!ptr || !out_value || len == 0U || len >= sizeof(buffer)) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_span(buffer, sizeof(buffer), ptr, len);
    value = strtoull(buffer, &end, 10);
    if (!end || *end != '\0') {
        return HALA_ERR_FORMAT;
    }
    *out_value = (uint64_t)value;
    return HALA_OK;
}

static hala_status_t hala_bio_parse_double_span(const char* ptr, size_t len, double* out_value) {
    char buffer[64];
    char* end = NULL;
    double value;

    if (!ptr || !out_value || len == 0U || len >= sizeof(buffer)) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_span(buffer, sizeof(buffer), ptr, len);
    value = strtod(buffer, &end);
    if (!end || *end != '\0') {
        return HALA_ERR_FORMAT;
    }
    *out_value = value;
    return HALA_OK;
}

static hala_bio_format_t hala_bio_format_from_span(const char* ptr, size_t len) {
    size_t i;

    if (!ptr || len == 0U) {
        return HALA_BIO_FORMAT_UNKNOWN;
    }
    for (i = 0U; i < sizeof(g_hala_bio_capabilities) / sizeof(g_hala_bio_capabilities[0]); ++i) {
        if (hala_bio_span_equals_nocase(ptr, len, g_hala_bio_capabilities[i].name)) {
            return g_hala_bio_capabilities[i].format;
        }
    }
    return HALA_BIO_FORMAT_UNKNOWN;
}

static hala_bio_molecule_t hala_bio_molecule_from_span(const char* ptr, size_t len) {
    if (hala_bio_span_equals_nocase(ptr, len, "DNA")) {
        return HALA_BIO_MOLECULE_DNA;
    }
    if (hala_bio_span_equals_nocase(ptr, len, "RNA")) {
        return HALA_BIO_MOLECULE_RNA;
    }
    if (hala_bio_span_equals_nocase(ptr, len, "PROTEIN")) {
        return HALA_BIO_MOLECULE_PROTEIN;
    }
    return HALA_BIO_MOLECULE_UNKNOWN;
}

static bool hala_bio_next_line(const char* data, size_t len, size_t* offset, int64_t* line_no, hala_bio_line_view_t* line) {
    size_t start;
    size_t end;

    if (!data || !offset || !line_no || !line || *offset >= len) {
        return false;
    }
    start = *offset;
    end = start;
    while (end < len && data[end] != '\n') {
        ++end;
    }
    *offset = (end < len) ? (end + 1U) : end;
    ++(*line_no);
    if (end > start && data[end - 1U] == '\r') {
        --end;
    }
    line->ptr = data + start;
    line->len = end - start;
    line->line_no = *line_no;
    return true;
}

static hala_status_t hala_bio_reserve_array(void** storage, size_t element_size, int32_t* capacity, int32_t used, int32_t need) {
    int32_t new_capacity;
    void* next;

    if (!storage || !capacity || element_size == 0U || used < 0 || need < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (*capacity >= need) {
        return HALA_OK;
    }
    new_capacity = (*capacity > 0) ? *capacity : 8;
    while (new_capacity < need && new_capacity < (INT32_MAX / 2)) {
        new_capacity *= 2;
    }
    if (new_capacity < need) {
        new_capacity = need;
    }
    next = hala_alloc((size_t)new_capacity * element_size);
    if (!next) {
        return HALA_ERR_ALLOC;
    }
    if (*storage && used > 0) {
        memcpy(next, *storage, (size_t)used * element_size);
        hala_free(*storage);
    }
    *storage = next;
    *capacity = new_capacity;
    return HALA_OK;
}

static hala_status_t hala_bio_builder_reserve(hala_bio_text_builder_t* builder, size_t extra) {
    size_t need;
    size_t new_capacity;
    char* next;

    if (!builder) {
        return HALA_ERR_INVALID_ARG;
    }
    need = builder->size + extra + 1U;
    if (builder->capacity >= need) {
        return HALA_OK;
    }
    new_capacity = (builder->capacity > 0U) ? builder->capacity : 256U;
    while (new_capacity < need) {
        new_capacity *= 2U;
    }
    next = (char*)hala_alloc(new_capacity);
    if (!next) {
        return HALA_ERR_ALLOC;
    }
    if (builder->data && builder->size > 0U) {
        memcpy(next, builder->data, builder->size);
    }
    if (builder->data) {
        hala_free(builder->data);
    }
    builder->data = next;
    builder->capacity = new_capacity;
    builder->data[builder->size] = '\0';
    return HALA_OK;
}

static hala_status_t hala_bio_builder_append_mem(hala_bio_text_builder_t* builder, const char* ptr, size_t len) {
    hala_status_t status;

    if (!builder || (!ptr && len > 0U)) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_builder_reserve(builder, len);
    if (status != HALA_OK) {
        return status;
    }
    if (len > 0U) {
        memcpy(builder->data + builder->size, ptr, len);
        builder->size += len;
    }
    builder->data[builder->size] = '\0';
    return HALA_OK;
}

static hala_status_t hala_bio_builder_append_char(hala_bio_text_builder_t* builder, char c) {
    return hala_bio_builder_append_mem(builder, &c, 1U);
}

static hala_status_t hala_bio_builder_append_fmt(hala_bio_text_builder_t* builder, const char* fmt, ...) {
    char stack_buf[512];
    int written;
    va_list args;

    if (!builder || !fmt) {
        return HALA_ERR_INVALID_ARG;
    }
    va_start(args, fmt);
    written = vsnprintf(stack_buf, sizeof(stack_buf), fmt, args);
    va_end(args);
    if (written < 0) {
        return HALA_ERR_FORMAT;
    }
    if ((size_t)written < sizeof(stack_buf)) {
        return hala_bio_builder_append_mem(builder, stack_buf, (size_t)written);
    }
    {
        char* heap_buf = (char*)hala_alloc((size_t)written + 1U);
        hala_status_t status;
        if (!heap_buf) {
            return HALA_ERR_ALLOC;
        }
        va_start(args, fmt);
        vsnprintf(heap_buf, (size_t)written + 1U, fmt, args);
        va_end(args);
        status = hala_bio_builder_append_mem(builder, heap_buf, (size_t)written);
        hala_free(heap_buf);
        return status;
    }
}

static void hala_bio_builder_clear(hala_bio_text_builder_t* builder) {
    if (!builder) {
        return;
    }
    builder->size = 0U;
    if (builder->data) {
        builder->data[0] = '\0';
    }
}

static void hala_bio_builder_free(hala_bio_text_builder_t* builder) {
    if (!builder) {
        return;
    }
    if (builder->data) {
        hala_free(builder->data);
    }
    builder->data = NULL;
    builder->size = 0U;
    builder->capacity = 0U;
}

static void hala_bio_asset_digest_reset(hala_bio_asset_digest_t* digest) {
    if (!digest) {
        return;
    }
    memset(digest, 0, sizeof(*digest));
}

static void hala_bio_asset_compare_result_reset(hala_bio_asset_compare_result_t* result) {
    if (!result) {
        return;
    }
    memset(result, 0, sizeof(*result));
}

static bool hala_bio_text_equal(const char* left, const char* right) {
    const char* lhs = left ? left : "";
    const char* rhs = right ? right : "";
    return strcmp(lhs, rhs) == 0;
}

static const char* hala_bio_static_string_array_get(
    const char* const* values,
    int32_t count,
    int32_t index)
{
    if (!values || index < 0 || index >= count) {
        return NULL;
    }
    return values[index];
}

static const char* hala_bio_static_string_array_find(
    const char* const* values,
    int32_t count,
    const char* value)
{
    int32_t i;

    if (!values || !value || value[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < count; ++i) {
        if (hala_bio_text_equal(values[i], value)) {
            return values[i];
        }
    }
    return NULL;
}

static uint64_t hala_bio_asset_digest_bytes_fnv1a64(const void* data, size_t len) {
    const unsigned char* bytes = (const unsigned char*)data;
    uint64_t hash = UINT64_C(1469598103934665603);
    size_t i;

    if (!data && len > 0U) {
        return 0U;
    }
    for (i = 0U; i < len; ++i) {
        hash ^= (uint64_t)bytes[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static void hala_bio_compare_result_add_difference(hala_bio_asset_compare_result_t* result, bool matches) {
    if (!result || matches) {
        return;
    }
    ++result->difference_count;
}

static void hala_bio_compare_result_finalize(
    hala_bio_asset_compare_result_t* result,
    const char* tag,
    const char* identical_message,
    const char* diverged_message)
{
    if (!result) {
        return;
    }
    hala_bio_copy_text(result->diagnostic_tag, sizeof(result->diagnostic_tag), tag);
    hala_bio_copy_text(
        result->diagnostic_message,
        sizeof(result->diagnostic_message),
        (result->difference_count == 0) ? identical_message : diverged_message);
}

static void hala_bio_asset_digest_fill(
    hala_bio_asset_digest_t* digest,
    hala_bio_asset_kind_t asset_kind,
    hala_bio_format_t format,
    const char* asset_id,
    const char* asset_version,
    const char* source_asset_id,
    const char* source_asset_version,
    const char* build_trace,
    size_t serialized_size,
    uint64_t digest_fnv1a64,
    int32_t item_count,
    int32_t metadata_count,
    int32_t diagnostic_count,
    int64_t total_bases)
{
    if (!digest) {
        return;
    }
    hala_bio_asset_digest_reset(digest);
    digest->asset_kind = asset_kind;
    digest->format = format;
    digest->digest_fnv1a64 = digest_fnv1a64;
    digest->serialized_size = serialized_size;
    digest->item_count = item_count;
    digest->metadata_count = metadata_count;
    digest->diagnostic_count = diagnostic_count;
    digest->total_bases = total_bases;
    hala_bio_copy_text(digest->asset_id, sizeof(digest->asset_id), asset_id);
    hala_bio_copy_text(digest->asset_version, sizeof(digest->asset_version), asset_version);
    hala_bio_copy_text(digest->source_asset_id, sizeof(digest->source_asset_id), source_asset_id);
    hala_bio_copy_text(digest->source_asset_version, sizeof(digest->source_asset_version), source_asset_version);
    hala_bio_copy_text(digest->build_trace, sizeof(digest->build_trace), build_trace);
}

static void hala_bio_asset_compare_payload(
    hala_bio_asset_compare_result_t* result,
    const char* left_data,
    size_t left_len,
    const char* right_data,
    size_t right_len)
{
    if (!result) {
        return;
    }
    result->left_digest_fnv1a64 = hala_bio_asset_digest_bytes_fnv1a64(left_data, left_len);
    result->right_digest_fnv1a64 = hala_bio_asset_digest_bytes_fnv1a64(right_data, right_len);
    result->left_serialized_size = left_len;
    result->right_serialized_size = right_len;
    result->payload_equal =
        (left_len == right_len) &&
        ((left_len == 0U) || (memcmp(left_data, right_data, left_len) == 0));
    hala_bio_compare_result_add_difference(result, result->payload_equal);
}

static hala_status_t hala_bio_metadata_set_impl(
    hala_bio_metadata_entry_t* entries,
    int32_t* count,
    int32_t max_count,
    const char* key,
    const char* value)
{
    int32_t i;

    if (!entries || !count || max_count <= 0 || !key || !value || key[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < *count; ++i) {
        if (strcmp(entries[i].key, key) == 0) {
            hala_bio_copy_text(entries[i].value, sizeof(entries[i].value), value);
            return HALA_OK;
        }
    }
    if (*count >= max_count) {
        return HALA_ERR_RESOURCE;
    }
    hala_bio_copy_text(entries[*count].key, sizeof(entries[*count].key), key);
    hala_bio_copy_text(entries[*count].value, sizeof(entries[*count].value), value);
    ++(*count);
    return HALA_OK;
}

static const char* hala_bio_metadata_get_impl(const hala_bio_metadata_entry_t* entries, int32_t count, const char* key) {
    int32_t i;

    if (!entries || !key) {
        return NULL;
    }
    for (i = 0; i < count; ++i) {
        if (strcmp(entries[i].key, key) == 0) {
            return entries[i].value;
        }
    }
    return NULL;
}

static const hala_bio_metadata_entry_t* hala_bio_metadata_entry_get_impl(
    const hala_bio_metadata_entry_t* entries,
    int32_t count,
    int32_t index)
{
    if (!entries || index < 0 || index >= count) {
        return NULL;
    }
    return &entries[index];
}

static const hala_bio_metadata_entry_t* hala_bio_metadata_entry_find_impl(
    const hala_bio_metadata_entry_t* entries,
    int32_t count,
    const char* key)
{
    int32_t i;

    if (!entries || !key) {
        return NULL;
    }
    for (i = 0; i < count; ++i) {
        if (strcmp(entries[i].key, key) == 0) {
            return &entries[i];
        }
    }
    return NULL;
}

static hala_status_t hala_bio_metadata_set_i32_impl(
    hala_bio_metadata_entry_t* entries,
    int32_t* count,
    int32_t max_count,
    const char* key,
    int32_t value)
{
    char text[64];

    snprintf(text, sizeof(text), "%d", (int)value);
    return hala_bio_metadata_set_impl(entries, count, max_count, key, text);
}

static hala_status_t hala_bio_metadata_set_i64_impl(
    hala_bio_metadata_entry_t* entries,
    int32_t* count,
    int32_t max_count,
    const char* key,
    int64_t value)
{
    char text[64];

    snprintf(text, sizeof(text), "%lld", (long long)value);
    return hala_bio_metadata_set_impl(entries, count, max_count, key, text);
}

static hala_status_t hala_bio_metadata_set_u64_impl(
    hala_bio_metadata_entry_t* entries,
    int32_t* count,
    int32_t max_count,
    const char* key,
    uint64_t value)
{
    char text[64];

    snprintf(text, sizeof(text), "%llu", (unsigned long long)value);
    return hala_bio_metadata_set_impl(entries, count, max_count, key, text);
}

static hala_status_t hala_bio_metadata_set_double_impl(
    hala_bio_metadata_entry_t* entries,
    int32_t* count,
    int32_t max_count,
    const char* key,
    double value)
{
    char text[64];

    snprintf(text, sizeof(text), "%.17g", value);
    return hala_bio_metadata_set_impl(entries, count, max_count, key, text);
}

static hala_status_t hala_bio_diag_add_full_impl(
    hala_bio_diagnostic_entry_t* diagnostics,
    int32_t* count,
    int32_t max_count,
    int64_t timestamp_us,
    hala_status_t status,
    const char* tag,
    const char* message)
{
    if (!diagnostics || !count || max_count <= 0 || !tag || !message) {
        return HALA_ERR_INVALID_ARG;
    }
    if (*count >= max_count) {
        return HALA_ERR_RESOURCE;
    }
    diagnostics[*count].timestamp_us = timestamp_us;
    diagnostics[*count].status = status;
    hala_bio_copy_text(diagnostics[*count].tag, sizeof(diagnostics[*count].tag), tag);
    hala_bio_copy_text(diagnostics[*count].message, sizeof(diagnostics[*count].message), message);
    ++(*count);
    return HALA_OK;
}

static hala_status_t hala_bio_diag_add_impl(
    hala_bio_diagnostic_entry_t* diagnostics,
    int32_t* count,
    int32_t max_count,
    hala_status_t status,
    const char* tag,
    const char* message)
{
    return hala_bio_diag_add_full_impl(diagnostics, count, max_count, hala_time_now_us(), status, tag, message);
}

static const hala_bio_diagnostic_entry_t* hala_bio_diagnostic_entry_get_impl(
    const hala_bio_diagnostic_entry_t* diagnostics,
    int32_t count,
    int32_t index)
{
    if (!diagnostics || index < 0 || index >= count) {
        return NULL;
    }
    return &diagnostics[index];
}

static const hala_bio_diagnostic_entry_t* hala_bio_diagnostic_entry_find_impl(
    const hala_bio_diagnostic_entry_t* diagnostics,
    int32_t count,
    const char* tag)
{
    int32_t i;

    if (!diagnostics || !tag) {
        return NULL;
    }
    for (i = 0; i < count; ++i) {
        if (strcmp(diagnostics[i].tag, tag) == 0) {
            return &diagnostics[i];
        }
    }
    return NULL;
}

static void hala_bio_strip_known_extensions(char* text) {
    static const char* suffixes[] = {
        ".gzi",
        ".fai",
        ".gz",
        ".fasta",
        ".fa",
        ".fna",
        ".ffn",
        ".faa",
        ".frn",
        ".fastq",
        ".fq",
        ".sam",
        ".bam",
        ".cram",
        ".vcf",
        ".bcf",
        ".kdx",
        ".halaidx",
        ".halameta",
        ".halaqc",
        ".halavariant",
        ".halavrp"
    };
    bool stripped = true;
    size_t i;

    if (!text || text[0] == '\0') {
        return;
    }
    while (stripped) {
        stripped = false;
        for (i = 0U; i < sizeof(suffixes) / sizeof(suffixes[0]); ++i) {
            size_t len;
            size_t suffix_len;
            if (!hala_bio_has_suffix(text, suffixes[i])) {
                continue;
            }
            len = strlen(text);
            suffix_len = strlen(suffixes[i]);
            if (len <= suffix_len) {
                break;
            }
            text[len - suffix_len] = '\0';
            stripped = true;
            break;
        }
    }
}

static void hala_bio_sanitize_asset_id(char* text) {
    size_t i;

    if (!text) {
        return;
    }
    for (i = 0U; text[i] != '\0'; ++i) {
        char c = text[i];
        bool safe =
            (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || c == '.';
        if (!safe) {
            text[i] = '_';
        }
    }
}

static void hala_bio_basename_stem(const char* path, char* out, size_t out_cap) {
    const char* start = path;
    const char* cursor;
    const char* fragment;

    if (!out || out_cap == 0U) {
        return;
    }
    out[0] = '\0';
    if (!path || path[0] == '\0') {
        return;
    }
    for (cursor = path; *cursor != '\0'; ++cursor) {
        if (*cursor == '/' || *cursor == '\\') {
            start = cursor + 1;
        }
    }
    fragment = strrchr(start, '#');
    if (fragment && fragment[1] != '\0') {
        start = fragment + 1;
    }
    hala_bio_copy_text(out, out_cap, start);
    hala_bio_strip_known_extensions(out);
    hala_bio_sanitize_asset_id(out);
}

static void hala_bio_fill_child_asset_id(
    char* out,
    size_t out_cap,
    const char* parent_asset_id,
    const char* source_name,
    const char* fallback_name)
{
    char stem[HALA_BIO_ID_MAX];

    if (!out || out_cap == 0U) {
        return;
    }
    if (out[0] != '\0') {
        return;
    }
    if (parent_asset_id && parent_asset_id[0] != '\0') {
        snprintf(out, out_cap, "%s.%s", parent_asset_id, fallback_name);
    } else {
        hala_bio_basename_stem(source_name, stem, sizeof(stem));
        if (stem[0] != '\0') {
            snprintf(out, out_cap, "%s.%s", stem, fallback_name);
        } else {
            hala_bio_copy_text(out, out_cap, fallback_name);
        }
    }
    hala_bio_sanitize_asset_id(out);
}

static void hala_bio_fill_workflow_asset_id(
    char* out,
    size_t out_cap,
    const char* source_name,
    const char* asset_kind)
{
    char stem[HALA_BIO_ID_MAX];

    if (!out || out_cap == 0U || !asset_kind || asset_kind[0] == '\0' || out[0] != '\0') {
        return;
    }
    hala_bio_basename_stem(source_name, stem, sizeof(stem));
    if (stem[0] != '\0') {
        snprintf(out, out_cap, "%s.%s", asset_kind, stem);
    } else {
        hala_bio_copy_text(out, out_cap, asset_kind);
    }
    hala_bio_sanitize_asset_id(out);
}

static bool hala_bio_foundation_sample_id_from_source_name(
    const char* source_name,
    char* out,
    size_t out_cap)
{
    char sample_id[HALA_BIO_ID_MAX];

    if (!out || out_cap == 0U) {
        return false;
    }
    out[0] = '\0';
    hala_bio_basename_stem(source_name, sample_id, sizeof(sample_id));
    if (sample_id[0] == '\0') {
        return false;
    }
    if (!hala_bio_acceptance_sample_id_find(sample_id) &&
        !hala_bio_public_sample_id_find(sample_id)) {
        return false;
    }
    hala_bio_copy_text(out, out_cap, sample_id);
    return out[0] != '\0';
}

static bool hala_bio_fill_foundation_asset_id(
    char* out,
    size_t out_cap,
    const char* source_name,
    const char* asset_kind)
{
    char sample_id[HALA_BIO_ID_MAX];

    if (!out || out_cap == 0U || !asset_kind || asset_kind[0] == '\0' ||
        out[0] != '\0') {
        return false;
    }
    if (!hala_bio_foundation_sample_id_from_source_name(
            source_name,
            sample_id,
            sizeof(sample_id))) {
        return false;
    }
    snprintf(out, out_cap, "%s.%s", asset_kind, sample_id);
    hala_bio_sanitize_asset_id(out);
    return out[0] != '\0';
}

static const char* hala_bio_foundation_workspace_lane(const char* sample_id) {
    if (!sample_id || sample_id[0] == '\0') {
        return NULL;
    }
    if (strcmp(sample_id, "genome_reference_fasta_public") == 0 ||
        strcmp(sample_id, "genome_reads_fastq_public") == 0) {
        return "genome_variant_analysis";
    }
    if (strcmp(sample_id, "transcriptome_reads_fastq_public") == 0) {
        return "transcriptome_single_cell_analysis";
    }
    if (strcmp(sample_id, "protein_reference_fasta_public") == 0) {
        return "proteome_reference_analysis";
    }
    return NULL;
}

static bool hala_bio_fill_foundation_workspace_path(
    char* out,
    size_t out_cap,
    const char* source_name)
{
    char sample_id[HALA_BIO_ID_MAX];
    const char* lane;

    if (!out || out_cap == 0U || out[0] != '\0') {
        return false;
    }
    if (!hala_bio_foundation_sample_id_from_source_name(
            source_name,
            sample_id,
            sizeof(sample_id))) {
        return false;
    }
    lane = hala_bio_foundation_workspace_lane(sample_id);
    if (!lane) {
        return false;
    }
    snprintf(
        out,
        out_cap,
        "project://bio_sequence_foundation/%s/%s",
        lane,
        sample_id);
    return out[0] != '\0';
}

static void hala_bio_fill_default_version(char* out, size_t out_cap, const char* source_version) {
    if (!out || out_cap == 0U || out[0] != '\0') {
        return;
    }
    if (source_version && source_version[0] != '\0') {
        hala_bio_copy_text(out, out_cap, source_version);
        return;
    }
    hala_bio_copy_text(out, out_cap, HALA_BIO_FOUNDATION_VERSION);
}

static char* hala_bio_pool_dup(hala_pool_t* pool, const char* ptr, size_t len) {
    char* dst;

    if (!pool) {
        return NULL;
    }
    dst = (char*)hala_arena_alloc(pool, len + 1U);
    if (!dst) {
        return NULL;
    }
    if (ptr && len > 0U) {
        memcpy(dst, ptr, len);
    }
    dst[len] = '\0';
    return dst;
}

static hala_status_t hala_bio_append_metadata_lines(
    hala_bio_text_builder_t* builder,
    const hala_bio_metadata_entry_t* metadata,
    int32_t metadata_count)
{
    int32_t i;

    if (!builder || (!metadata && metadata_count > 0)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < metadata_count; ++i) {
        hala_status_t status = hala_bio_builder_append_fmt(
            builder,
            "@metadata\t%s\t%s\n",
            metadata[i].key,
            metadata[i].value);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_bio_append_diagnostic_lines(
    hala_bio_text_builder_t* builder,
    const hala_bio_diagnostic_entry_t* diagnostics,
    int32_t diagnostic_count)
{
    int32_t i;

    if (!builder || (!diagnostics && diagnostic_count > 0)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < diagnostic_count; ++i) {
        hala_status_t status = hala_bio_builder_append_fmt(
            builder,
            "@diagnostic\t%lld\t%d\t%s\t%s\n",
            (long long)diagnostics[i].timestamp_us,
            (int)diagnostics[i].status,
            diagnostics[i].tag,
            diagnostics[i].message);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static void hala_bio_sample_metadata_directory_clear_impl(hala_bio_sample_metadata_directory_t* directory) {
    if (!directory) {
        return;
    }
    if (directory->records) {
        hala_free(directory->records);
    }
    memset(directory, 0, sizeof(*directory));
}

static hala_status_t hala_bio_sample_metadata_directory_get_or_add_record(
    hala_bio_sample_metadata_directory_t* directory,
    const char* sample_id,
    hala_bio_sample_metadata_record_t** out_record)
{
    int32_t i;
    hala_status_t status;

    if (!directory || !sample_id || sample_id[0] == '\0' || !out_record) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < directory->record_count; ++i) {
        if (strcmp(directory->records[i].sample_id, sample_id) == 0) {
            *out_record = &directory->records[i];
            return HALA_OK;
        }
    }
    status = hala_bio_reserve_array(
        (void**)&directory->records,
        sizeof(*directory->records),
        &directory->record_capacity,
        directory->record_count,
        directory->record_count + 1);
    if (status != HALA_OK) {
        return status;
    }
    memset(&directory->records[directory->record_count], 0, sizeof(directory->records[directory->record_count]));
    hala_bio_copy_text(directory->records[directory->record_count].sample_id, sizeof(directory->records[directory->record_count].sample_id), sample_id);
    *out_record = &directory->records[directory->record_count];
    ++directory->record_count;
    return HALA_OK;
}

HALA_EXPORT hala_bio_asset_digest_t hala_bio_asset_digest_init(void) {
    hala_bio_asset_digest_t digest;
    memset(&digest, 0, sizeof(digest));
    return digest;
}

HALA_EXPORT hala_bio_asset_compare_result_t hala_bio_asset_compare_result_init(void) {
    hala_bio_asset_compare_result_t result;
    memset(&result, 0, sizeof(result));
    return result;
}

HALA_EXPORT uint64_t hala_bio_asset_digest_memory_fnv1a64(const void* data, size_t len) {
    return hala_bio_asset_digest_bytes_fnv1a64(data, len);
}

HALA_EXPORT const char* hala_bio_molecule_name(hala_bio_molecule_t molecule) {
    switch (molecule) {
        case HALA_BIO_MOLECULE_DNA: return "DNA";
        case HALA_BIO_MOLECULE_RNA: return "RNA";
        case HALA_BIO_MOLECULE_PROTEIN: return "PROTEIN";
        default: return "UNKNOWN";
    }
}

HALA_EXPORT const char* hala_bio_format_name(hala_bio_format_t format) {
    size_t i;

    for (i = 0U; i < sizeof(g_hala_bio_capabilities) / sizeof(g_hala_bio_capabilities[0]); ++i) {
        if (g_hala_bio_capabilities[i].format == format) {
            return g_hala_bio_capabilities[i].name;
        }
    }
    return "unknown";
}

HALA_EXPORT const char* hala_bio_support_level_name(hala_bio_support_level_t level) {
    switch (level) {
        case HALA_BIO_SUPPORT_INTERNAL_VALIDATE: return "internal_validate";
        case HALA_BIO_SUPPORT_FORMAL_PUBLIC: return "formal_public";
        default: return "none";
    }
}

HALA_EXPORT const char* hala_bio_commitment_level_name(hala_bio_commitment_level_t level) {
    switch (level) {
        case HALA_BIO_COMMITMENT_INTERNAL_VALIDATION: return "internal_validation";
        case HALA_BIO_COMMITMENT_PUBLIC_FREEZE: return "public_freeze";
        case HALA_BIO_COMMITMENT_MAINLINE_READY: return "mainline_ready";
        default: return "unknown";
    }
}

HALA_EXPORT const char* hala_bio_asset_kind_name(hala_bio_asset_kind_t kind) {
    switch (kind) {
        case HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY: return "sample_metadata_directory";
        case HALA_BIO_ASSET_QC_REPORT: return "qc_report";
        case HALA_BIO_ASSET_SEQUENCE_BATCH: return "sequence_batch";
        case HALA_BIO_ASSET_INDEX_REPOSITORY: return "sequence_index_repository";
        case HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE: return "variant_result_package";
        default: return "unknown";
    }
}

HALA_EXPORT const char* hala_bio_scenario_name(hala_bio_scenario_t scenario) {
    switch (scenario) {
        case HALA_BIO_SCENARIO_GENOME_VARIANT_ANALYSIS: return "genome_variant_analysis";
        case HALA_BIO_SCENARIO_TRANSCRIPTOME_SINGLE_CELL: return "transcriptome_single_cell";
        case HALA_BIO_SCENARIO_PROTEOME_REFERENCE: return "proteome_reference_analysis";
        default: return "unknown";
    }
}

HALA_EXPORT const char* hala_bio_object_kind_name(hala_bio_object_kind_t kind) {
    switch (kind) {
        case HALA_BIO_OBJECT_SEQUENCE_BATCH: return "sequence_batch";
        case HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY: return "sample_metadata_directory";
        case HALA_BIO_OBJECT_QC_REPORT: return "qc_report";
        case HALA_BIO_OBJECT_INDEX_REPOSITORY: return "sequence_index_repository";
        case HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE: return "variant_result_package";
        case HALA_BIO_OBJECT_RAW_ALIGNMENT: return "raw_alignment";
        case HALA_BIO_OBJECT_RAW_VARIANT: return "raw_variant";
        case HALA_BIO_OBJECT_RAW_INDEX: return "raw_index";
        default: return "unknown";
    }
}

HALA_EXPORT const hala_bio_format_capability_t* hala_bio_format_capability(hala_bio_format_t format) {
    size_t i;

    for (i = 0U; i < sizeof(g_hala_bio_capabilities) / sizeof(g_hala_bio_capabilities[0]); ++i) {
        if (g_hala_bio_capabilities[i].format == format) {
            return &g_hala_bio_capabilities[i];
        }
    }
    return &g_hala_bio_capabilities[0];
}

HALA_EXPORT int32_t hala_bio_input_route_contract_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_input_route_contracts) / sizeof(g_hala_bio_input_route_contracts[0]));
}

HALA_EXPORT const hala_bio_input_route_contract_t* hala_bio_input_route_contract_get(int32_t index) {
    if (index < 0 || index >= hala_bio_input_route_contract_count()) {
        return NULL;
    }
    return &g_hala_bio_input_route_contracts[index];
}

HALA_EXPORT const hala_bio_input_route_contract_t* hala_bio_input_route_contract_find(
    hala_bio_format_t format)
{
    int32_t i;

    for (i = 0; i < hala_bio_input_route_contract_count(); ++i) {
        if (g_hala_bio_input_route_contracts[i].format == format) {
            return &g_hala_bio_input_route_contracts[i];
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_acceptance_fixture_count(void) {
    return (int32_t)(sizeof(g_hala_bio_fixtures) / sizeof(g_hala_bio_fixtures[0]));
}

HALA_EXPORT const hala_bio_acceptance_fixture_t* hala_bio_acceptance_fixture_get(int32_t index) {
    if (index < 0 || index >= hala_bio_acceptance_fixture_count()) {
        return NULL;
    }
    return &g_hala_bio_fixtures[index];
}

HALA_EXPORT int32_t hala_bio_public_capability_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_public_capabilities) / sizeof(g_hala_bio_public_capabilities[0]));
}

HALA_EXPORT const char* hala_bio_public_capability_get(int32_t index) {
    return hala_bio_static_string_array_get(
        g_hala_bio_public_capabilities,
        hala_bio_public_capability_count(),
        index);
}

HALA_EXPORT const char* hala_bio_public_capability_find(const char* capability_id) {
    return hala_bio_static_string_array_find(
        g_hala_bio_public_capabilities,
        hala_bio_public_capability_count(),
        capability_id);
}

HALA_EXPORT int32_t hala_bio_internal_validation_capability_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_internal_validation_capabilities) /
        sizeof(g_hala_bio_internal_validation_capabilities[0]));
}

HALA_EXPORT const char* hala_bio_internal_validation_capability_get(int32_t index) {
    return hala_bio_static_string_array_get(
        g_hala_bio_internal_validation_capabilities,
        hala_bio_internal_validation_capability_count(),
        index);
}

HALA_EXPORT const char* hala_bio_internal_validation_capability_find(const char* capability_id) {
    return hala_bio_static_string_array_find(
        g_hala_bio_internal_validation_capabilities,
        hala_bio_internal_validation_capability_count(),
        capability_id);
}

HALA_EXPORT int32_t hala_bio_public_sample_id_count(void) {
    return (int32_t)(sizeof(g_hala_bio_public_sample_ids) / sizeof(g_hala_bio_public_sample_ids[0]));
}

HALA_EXPORT const char* hala_bio_public_sample_id_get(int32_t index) {
    return hala_bio_static_string_array_get(
        g_hala_bio_public_sample_ids,
        hala_bio_public_sample_id_count(),
        index);
}

HALA_EXPORT const char* hala_bio_public_sample_id_find(const char* sample_id) {
    return hala_bio_static_string_array_find(
        g_hala_bio_public_sample_ids,
        hala_bio_public_sample_id_count(),
        sample_id);
}

HALA_EXPORT int32_t hala_bio_acceptance_sample_id_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_acceptance_sample_ids) / sizeof(g_hala_bio_acceptance_sample_ids[0]));
}

HALA_EXPORT const char* hala_bio_acceptance_sample_id_get(int32_t index) {
    return hala_bio_static_string_array_get(
        g_hala_bio_acceptance_sample_ids,
        hala_bio_acceptance_sample_id_count(),
        index);
}

HALA_EXPORT const char* hala_bio_acceptance_sample_id_find(const char* sample_id) {
    return hala_bio_static_string_array_find(
        g_hala_bio_acceptance_sample_ids,
        hala_bio_acceptance_sample_id_count(),
        sample_id);
}

HALA_EXPORT int32_t hala_bio_external_bridge_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_external_bridges) / sizeof(g_hala_bio_external_bridges[0]));
}

HALA_EXPORT const hala_bio_external_bridge_t* hala_bio_external_bridge_get(int32_t index) {
    if (index < 0 || index >= hala_bio_external_bridge_count()) {
        return NULL;
    }
    return &g_hala_bio_external_bridges[index];
}

HALA_EXPORT const hala_bio_external_bridge_t* hala_bio_external_bridge_find(const char* bridge_id) {
    int32_t i;

    if (!bridge_id || bridge_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < hala_bio_external_bridge_count(); ++i) {
        const hala_bio_external_bridge_t* item = &g_hala_bio_external_bridges[i];
        if (hala_bio_text_equal(item->bridge_id, bridge_id)) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_promotion_rule_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_promotion_rules) / sizeof(g_hala_bio_promotion_rules[0]));
}

HALA_EXPORT const hala_bio_promotion_rule_t* hala_bio_promotion_rule_get(int32_t index) {
    if (index < 0 || index >= hala_bio_promotion_rule_count()) {
        return NULL;
    }
    return &g_hala_bio_promotion_rules[index];
}

HALA_EXPORT const hala_bio_promotion_rule_t* hala_bio_promotion_rule_find(const char* capability_id) {
    int32_t i;

    if (!capability_id || capability_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < hala_bio_promotion_rule_count(); ++i) {
        const hala_bio_promotion_rule_t* item = &g_hala_bio_promotion_rules[i];
        if (hala_bio_text_equal(item->capability_id, capability_id)) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_stage_deliverable_count(void) {
    return (int32_t)(sizeof(g_hala_bio_stage_deliverables) / sizeof(g_hala_bio_stage_deliverables[0]));
}

HALA_EXPORT const hala_bio_stage_deliverable_t* hala_bio_stage_deliverable_get(int32_t index) {
    if (index < 0 || index >= hala_bio_stage_deliverable_count()) {
        return NULL;
    }
    return &g_hala_bio_stage_deliverables[index];
}

HALA_EXPORT const hala_bio_stage_deliverable_t* hala_bio_stage_deliverable_find(
    const char* deliverable_id)
{
    int32_t i;

    if (!deliverable_id || deliverable_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < hala_bio_stage_deliverable_count(); ++i) {
        const hala_bio_stage_deliverable_t* item = &g_hala_bio_stage_deliverables[i];
        if (hala_bio_text_equal(item->deliverable_id, deliverable_id)) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_shared_foundation_alignment_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_shared_foundation_alignment) /
        sizeof(g_hala_bio_shared_foundation_alignment[0]));
}

HALA_EXPORT const hala_bio_alignment_entry_t* hala_bio_shared_foundation_alignment_get(int32_t index) {
    if (index < 0 || index >= hala_bio_shared_foundation_alignment_count()) {
        return NULL;
    }
    return &g_hala_bio_shared_foundation_alignment[index];
}

HALA_EXPORT const hala_bio_alignment_entry_t* hala_bio_shared_foundation_alignment_find(
    const char* key)
{
    int32_t i;

    if (!key || key[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < hala_bio_shared_foundation_alignment_count(); ++i) {
        const hala_bio_alignment_entry_t* item = &g_hala_bio_shared_foundation_alignment[i];
        if (hala_bio_text_equal(item->key, key)) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_public_formal_output_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_public_formal_outputs) / sizeof(g_hala_bio_public_formal_outputs[0]));
}

HALA_EXPORT const hala_bio_public_formal_output_t* hala_bio_public_formal_output_get(int32_t index) {
    if (index < 0 || index >= hala_bio_public_formal_output_count()) {
        return NULL;
    }
    return &g_hala_bio_public_formal_outputs[index];
}

HALA_EXPORT const hala_bio_public_formal_output_t* hala_bio_public_formal_output_find(
    const char* public_sample_id,
    hala_bio_object_kind_t object_kind)
{
    int32_t i;

    if (!public_sample_id || public_sample_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < hala_bio_public_formal_output_count(); ++i) {
        const hala_bio_public_formal_output_t* item = &g_hala_bio_public_formal_outputs[i];
        if (!hala_bio_text_equal(item->public_sample_id, public_sample_id)) {
            continue;
        }
        if (object_kind != HALA_BIO_OBJECT_UNKNOWN && item->object_kind != object_kind) {
            continue;
        }
        return item;
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_public_formal_output_sample_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_public_formal_output_samples) /
        sizeof(g_hala_bio_public_formal_output_samples[0]));
}

HALA_EXPORT const hala_bio_public_formal_output_sample_t* hala_bio_public_formal_output_sample_get(
    int32_t index)
{
    if (index < 0 || index >= hala_bio_public_formal_output_sample_count()) {
        return NULL;
    }
    return &g_hala_bio_public_formal_output_samples[index];
}

HALA_EXPORT const hala_bio_public_formal_output_sample_t* hala_bio_public_formal_output_sample_find(
    const char* sample_id)
{
    int32_t i;

    if (!sample_id || sample_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < hala_bio_public_formal_output_sample_count(); ++i) {
        const hala_bio_public_formal_output_sample_t* item =
            &g_hala_bio_public_formal_output_samples[i];
        if (hala_bio_text_equal(item->sample_id, sample_id)) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_public_formal_output_sample_id_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_public_formal_output_sample_ids) /
        sizeof(g_hala_bio_public_formal_output_sample_ids[0]));
}

HALA_EXPORT const char* hala_bio_public_formal_output_sample_id_get(int32_t index) {
    return hala_bio_static_string_array_get(
        g_hala_bio_public_formal_output_sample_ids,
        hala_bio_public_formal_output_sample_id_count(),
        index);
}

HALA_EXPORT const char* hala_bio_public_formal_output_sample_id_find(const char* sample_id) {
    return hala_bio_static_string_array_find(
        g_hala_bio_public_formal_output_sample_ids,
        hala_bio_public_formal_output_sample_id_count(),
        sample_id);
}

HALA_EXPORT int32_t hala_bio_formal_object_contract_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_formal_object_contracts) / sizeof(g_hala_bio_formal_object_contracts[0]));
}

HALA_EXPORT const hala_bio_formal_object_contract_t* hala_bio_formal_object_contract_get(int32_t index) {
    if (index < 0 || index >= hala_bio_formal_object_contract_count()) {
        return NULL;
    }
    return &g_hala_bio_formal_object_contracts[index];
}

HALA_EXPORT const hala_bio_formal_object_contract_t* hala_bio_formal_object_contract_find(
    hala_bio_object_kind_t object_kind)
{
    int32_t i;

    for (i = 0; i < hala_bio_formal_object_contract_count(); ++i) {
        const hala_bio_formal_object_contract_t* item = &g_hala_bio_formal_object_contracts[i];
        if (item->object_kind == object_kind) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_formal_asset_pack_count(void) {
    return (int32_t)(sizeof(g_hala_bio_formal_asset_packs) / sizeof(g_hala_bio_formal_asset_packs[0]));
}

HALA_EXPORT const hala_bio_formal_asset_pack_t* hala_bio_formal_asset_pack_get(int32_t index) {
    if (index < 0 || index >= hala_bio_formal_asset_pack_count()) {
        return NULL;
    }
    return &g_hala_bio_formal_asset_packs[index];
}

HALA_EXPORT const hala_bio_formal_asset_pack_t* hala_bio_formal_asset_pack_find(const char* pack_id) {
    int32_t i;

    if (!pack_id || pack_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < hala_bio_formal_asset_pack_count(); ++i) {
        const hala_bio_formal_asset_pack_t* item = &g_hala_bio_formal_asset_packs[i];
        if (hala_bio_text_equal(item->pack_id, pack_id)) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_workflow_contract_count(void) {
    return (int32_t)(sizeof(g_hala_bio_workflow_contracts) / sizeof(g_hala_bio_workflow_contracts[0]));
}

HALA_EXPORT const hala_bio_workflow_contract_t* hala_bio_workflow_contract_get(int32_t index) {
    if (index < 0 || index >= hala_bio_workflow_contract_count()) {
        return NULL;
    }
    return &g_hala_bio_workflow_contracts[index];
}

HALA_EXPORT const hala_bio_workflow_contract_t* hala_bio_workflow_contract_find(const char* workflow_id) {
    int32_t i;

    if (!workflow_id || workflow_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < hala_bio_workflow_contract_count(); ++i) {
        const hala_bio_workflow_contract_t* item = &g_hala_bio_workflow_contracts[i];
        if (hala_bio_text_equal(item->workflow_id, workflow_id)) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_public_workspace_integration_target_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_public_workspace_integration_targets) /
        sizeof(g_hala_bio_public_workspace_integration_targets[0]));
}

HALA_EXPORT const char* hala_bio_public_workspace_integration_target_get(int32_t index) {
    return hala_bio_static_string_array_get(
        g_hala_bio_public_workspace_integration_targets,
        hala_bio_public_workspace_integration_target_count(),
        index);
}

HALA_EXPORT const char* hala_bio_public_workspace_integration_target_find(const char* target) {
    return hala_bio_static_string_array_find(
        g_hala_bio_public_workspace_integration_targets,
        hala_bio_public_workspace_integration_target_count(),
        target);
}

HALA_EXPORT const hala_bio_public_delivery_coverage_t* hala_bio_public_delivery_coverage(void) {
    return &g_hala_bio_public_delivery_coverage;
}

HALA_EXPORT const hala_bio_public_freeze_readiness_report_t* hala_bio_public_freeze_readiness_report(
    void)
{
    return &g_hala_bio_public_freeze_readiness_report;
}

HALA_EXPORT int32_t hala_bio_public_freeze_gate_status_count(void) {
    return (int32_t)(
        sizeof(g_hala_bio_public_freeze_gate_statuses) /
        sizeof(g_hala_bio_public_freeze_gate_statuses[0]));
}

HALA_EXPORT const hala_bio_public_freeze_gate_status_t* hala_bio_public_freeze_gate_status_get(
    int32_t index)
{
    if (index < 0 || index >= hala_bio_public_freeze_gate_status_count()) {
        return NULL;
    }
    return &g_hala_bio_public_freeze_gate_statuses[index];
}

HALA_EXPORT const hala_bio_public_freeze_gate_status_t* hala_bio_public_freeze_gate_status_find(
    const char* gate_id)
{
    int32_t i;

    if (!gate_id || gate_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < hala_bio_public_freeze_gate_status_count(); ++i) {
        const hala_bio_public_freeze_gate_status_t* item = &g_hala_bio_public_freeze_gate_statuses[i];
        if (hala_bio_text_equal(item->gate_id, gate_id)) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_public_freeze_blocking_item_count(void) {
    return 0;
}

HALA_EXPORT const char* hala_bio_public_freeze_blocking_item_get(int32_t index) {
    return hala_bio_static_string_array_get(
        g_hala_bio_public_freeze_blocking_items,
        hala_bio_public_freeze_blocking_item_count(),
        index);
}

HALA_EXPORT const char* hala_bio_public_freeze_blocking_item_find(const char* gate_id) {
    return hala_bio_static_string_array_find(
        g_hala_bio_public_freeze_blocking_items,
        hala_bio_public_freeze_blocking_item_count(),
        gate_id);
}

HALA_EXPORT const hala_bio_public_workspace_entry_t* hala_bio_public_workspace_entry(void) {
    return &g_hala_bio_public_workspace_entry;
}

HALA_EXPORT const char* hala_bio_public_workspace_entry_id(void) {
    return g_hala_bio_public_workspace_entry.entry_id;
}

HALA_EXPORT const char* hala_bio_public_workspace_packet_id(void) {
    return g_hala_bio_public_workspace_entry.packet_id;
}

HALA_EXPORT const char* hala_bio_public_workspace_asset_path(void) {
    return g_hala_bio_public_workspace_entry.asset_path;
}

HALA_EXPORT int32_t hala_bio_public_workspace_entry_public_sample_id_count(
    const hala_bio_public_workspace_entry_t* entry)
{
    if (!entry) {
        return 0;
    }
    return entry->public_sample_id_count;
}

HALA_EXPORT const char* hala_bio_public_workspace_entry_public_sample_id_get(
    const hala_bio_public_workspace_entry_t* entry,
    int32_t index)
{
    if (!entry) {
        return NULL;
    }
    return hala_bio_static_string_array_get(
        entry->public_sample_ids,
        entry->public_sample_id_count,
        index);
}

HALA_EXPORT const char* hala_bio_public_workspace_entry_public_sample_id_find(
    const hala_bio_public_workspace_entry_t* entry,
    const char* sample_id)
{
    if (!entry) {
        return NULL;
    }
    return hala_bio_static_string_array_find(
        entry->public_sample_ids,
        entry->public_sample_id_count,
        sample_id);
}

HALA_EXPORT int32_t hala_bio_public_workspace_entry_acceptance_sample_id_count(
    const hala_bio_public_workspace_entry_t* entry)
{
    if (!entry) {
        return 0;
    }
    return entry->acceptance_sample_id_count;
}

HALA_EXPORT const char* hala_bio_public_workspace_entry_acceptance_sample_id_get(
    const hala_bio_public_workspace_entry_t* entry,
    int32_t index)
{
    if (!entry) {
        return NULL;
    }
    return hala_bio_static_string_array_get(
        entry->acceptance_sample_ids,
        entry->acceptance_sample_id_count,
        index);
}

HALA_EXPORT const char* hala_bio_public_workspace_entry_acceptance_sample_id_find(
    const hala_bio_public_workspace_entry_t* entry,
    const char* sample_id)
{
    if (!entry) {
        return NULL;
    }
    return hala_bio_static_string_array_find(
        entry->acceptance_sample_ids,
        entry->acceptance_sample_id_count,
        sample_id);
}

HALA_EXPORT int32_t hala_bio_public_workspace_entry_formal_output_count(
    const hala_bio_public_workspace_entry_t* entry)
{
    if (!entry) {
        return 0;
    }
    return entry->formal_output_inventory_count;
}

HALA_EXPORT const hala_bio_public_formal_output_t* hala_bio_public_workspace_entry_formal_output_get(
    const hala_bio_public_workspace_entry_t* entry,
    int32_t index)
{
    if (!entry || !entry->formal_output_inventory || index < 0 ||
        index >= entry->formal_output_inventory_count) {
        return NULL;
    }
    return &entry->formal_output_inventory[index];
}

HALA_EXPORT const hala_bio_public_formal_output_t* hala_bio_public_workspace_entry_formal_output_find(
    const hala_bio_public_workspace_entry_t* entry,
    const char* public_sample_id,
    hala_bio_object_kind_t object_kind)
{
    int32_t i;

    if (!entry || !entry->formal_output_inventory || !public_sample_id ||
        public_sample_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < entry->formal_output_inventory_count; ++i) {
        const hala_bio_public_formal_output_t* item = &entry->formal_output_inventory[i];
        if (!hala_bio_text_equal(item->public_sample_id, public_sample_id)) {
            continue;
        }
        if (object_kind == HALA_BIO_OBJECT_UNKNOWN || item->object_kind == object_kind) {
            return item;
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_public_workspace_entry_integration_target_count(
    const hala_bio_public_workspace_entry_t* entry)
{
    if (!entry) {
        return 0;
    }
    return entry->integration_target_count;
}

HALA_EXPORT const char* hala_bio_public_workspace_entry_integration_target_get(
    const hala_bio_public_workspace_entry_t* entry,
    int32_t index)
{
    if (!entry) {
        return NULL;
    }
    return hala_bio_static_string_array_get(
        entry->integration_targets,
        entry->integration_target_count,
        index);
}

HALA_EXPORT const char* hala_bio_public_workspace_entry_integration_target_find(
    const hala_bio_public_workspace_entry_t* entry,
    const char* target)
{
    if (!entry) {
        return NULL;
    }
    return hala_bio_static_string_array_find(
        entry->integration_targets,
        entry->integration_target_count,
        target);
}

HALA_EXPORT hala_bio_format_t hala_bio_detect_format_extension(const char* path) {
    if (!path) {
        return HALA_BIO_FORMAT_UNKNOWN;
    }
    if (hala_bio_has_suffix(path, ".fasta") || hala_bio_has_suffix(path, ".fa") ||
        hala_bio_has_suffix(path, ".fna") || hala_bio_has_suffix(path, ".ffn") ||
        hala_bio_has_suffix(path, ".faa") || hala_bio_has_suffix(path, ".frn")) {
        return HALA_BIO_FORMAT_FASTA;
    }
    if (hala_bio_has_suffix(path, ".fastq") || hala_bio_has_suffix(path, ".fq")) {
        return HALA_BIO_FORMAT_FASTQ;
    }
    if (hala_bio_has_suffix(path, ".sam")) {
        return HALA_BIO_FORMAT_SAM;
    }
    if (hala_bio_has_suffix(path, ".bam")) {
        return HALA_BIO_FORMAT_BAM;
    }
    if (hala_bio_has_suffix(path, ".cram")) {
        return HALA_BIO_FORMAT_CRAM;
    }
    if (hala_bio_has_suffix(path, ".vcf")) {
        return HALA_BIO_FORMAT_VCF;
    }
    if (hala_bio_has_suffix(path, ".bcf")) {
        return HALA_BIO_FORMAT_BCF;
    }
    if (hala_bio_has_suffix(path, ".fai")) {
        return HALA_BIO_FORMAT_FASTA_INDEX;
    }
    if (hala_bio_has_suffix(path, ".gzi")) {
        return HALA_BIO_FORMAT_GZIP_INDEX;
    }
    if (hala_bio_has_suffix(path, ".kdx") || hala_bio_has_suffix(path, ".halaidx")) {
        return HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO;
    }
    if (hala_bio_has_suffix(path, ".halameta")) {
        return HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY;
    }
    if (hala_bio_has_suffix(path, ".halaqc")) {
        return HALA_BIO_FORMAT_QC_REPORT;
    }
    if (hala_bio_has_suffix(path, ".halavariant") || hala_bio_has_suffix(path, ".halavrp")) {
        return HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE;
    }
    return HALA_BIO_FORMAT_UNKNOWN;
}

HALA_EXPORT hala_bio_format_t hala_bio_detect_format_memory(const void* data, size_t len) {
    const char* text = (const char*)data;
    size_t i = 0U;

    if (!data || len == 0U) {
        return HALA_BIO_FORMAT_UNKNOWN;
    }
    if (len >= 4U && memcmp(data, "BAM\1", 4U) == 0) {
        return HALA_BIO_FORMAT_BAM;
    }
    if (len >= 4U && memcmp(data, "CRAM", 4U) == 0) {
        return HALA_BIO_FORMAT_CRAM;
    }
    if (len >= 3U && memcmp(data, "BCF", 3U) == 0) {
        return HALA_BIO_FORMAT_BCF;
    }
    while (i < len && hala_bio_is_space_char(text[i])) {
        ++i;
    }
    if (i >= len) {
        return HALA_BIO_FORMAT_UNKNOWN;
    }
    if (text[i] == '>') {
        return HALA_BIO_FORMAT_FASTA;
    }
    if (hala_bio_is_probable_sam_text(text + i, len - i)) {
        return HALA_BIO_FORMAT_SAM;
    }
    if (text[i] == '@') {
        return HALA_BIO_FORMAT_FASTQ;
    }
    if (text[i] == '#') {
        if (len - i >= strlen(HALA_BIO_INDEX_MAGIC) && memcmp(text + i, HALA_BIO_INDEX_MAGIC, strlen(HALA_BIO_INDEX_MAGIC)) == 0) {
            return HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO;
        }
        if (len - i >= strlen(HALA_BIO_SAMPLE_META_MAGIC) && memcmp(text + i, HALA_BIO_SAMPLE_META_MAGIC, strlen(HALA_BIO_SAMPLE_META_MAGIC)) == 0) {
            return HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY;
        }
        if (len - i >= strlen(HALA_BIO_QC_REPORT_MAGIC) && memcmp(text + i, HALA_BIO_QC_REPORT_MAGIC, strlen(HALA_BIO_QC_REPORT_MAGIC)) == 0) {
            return HALA_BIO_FORMAT_QC_REPORT;
        }
        if (len - i >= strlen(HALA_BIO_VARIANT_PACKAGE_MAGIC) && memcmp(text + i, HALA_BIO_VARIANT_PACKAGE_MAGIC, strlen(HALA_BIO_VARIANT_PACKAGE_MAGIC)) == 0) {
            return HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE;
        }
        if (len - i >= 11U && memcmp(text + i, "##fileforma", 11U) == 0) {
            return HALA_BIO_FORMAT_VCF;
        }
        if (len - i >= 6U && memcmp(text + i, "#CHROM", 6U) == 0) {
            return HALA_BIO_FORMAT_VCF;
        }
    }
    if (hala_bio_is_probable_fasta_index_text(text + i, len - i)) {
        return HALA_BIO_FORMAT_FASTA_INDEX;
    }
    if (hala_bio_is_probable_gzip_index_memory(data, len)) {
        return HALA_BIO_FORMAT_GZIP_INDEX;
    }
    return HALA_BIO_FORMAT_UNKNOWN;
}

static void hala_bio_parse_header(
    const char* ptr,
    size_t len,
    char leader,
    char* out_id,
    size_t out_id_cap,
    char* out_desc,
    size_t out_desc_cap)
{
    size_t split = 0U;

    if (!ptr || len == 0U) {
        if (out_id && out_id_cap > 0U) {
            out_id[0] = '\0';
        }
        if (out_desc && out_desc_cap > 0U) {
            out_desc[0] = '\0';
        }
        return;
    }
    if (*ptr == leader) {
        ++ptr;
        --len;
    }
    hala_bio_trim_view(&ptr, &len);
    while (split < len && !hala_bio_is_space_char(ptr[split])) {
        ++split;
    }
    hala_bio_copy_span(out_id, out_id_cap, ptr, split);
    if (split < len) {
        ptr += split;
        len -= split;
        hala_bio_trim_view(&ptr, &len);
        hala_bio_copy_span(out_desc, out_desc_cap, ptr, len);
    } else if (out_desc && out_desc_cap > 0U) {
        out_desc[0] = '\0';
    }
}

static void hala_bio_extract_header_value(
    const char* text,
    const char* const* tokens,
    size_t token_count,
    char* out,
    size_t out_cap)
{
    size_t i;

    if (!out || out_cap == 0U) {
        return;
    }
    out[0] = '\0';
    if (!text || !tokens || token_count == 0U) {
        return;
    }
    for (i = 0U; i < token_count; ++i) {
        const char* token = tokens[i];
        size_t token_len = strlen(token);
        const char* cursor = text;
        while (*cursor) {
            size_t j = 0U;
            while (cursor[j] != '\0' && j < token_len &&
                   hala_bio_ascii_lower(cursor[j]) == hala_bio_ascii_lower(token[j])) {
                ++j;
            }
            if (j == token_len) {
                const char* start = cursor + token_len;
                size_t len = 0U;
                while (start[len] != '\0' &&
                       !hala_bio_is_space_char(start[len]) &&
                       start[len] != ';' &&
                       start[len] != ',' &&
                       start[len] != '|') {
                    ++len;
                }
                if (len > 0U) {
                    hala_bio_copy_span(out, out_cap, start, len);
                    return;
                }
            }
            ++cursor;
        }
    }
}

static void hala_bio_extract_sample_id(const char* text, char* out, size_t out_cap) {
    static const char* tokens[] = { "sample=", "sample:", "sm=", "sm:" };

    hala_bio_extract_header_value(text, tokens, sizeof(tokens) / sizeof(tokens[0]), out, out_cap);
}

typedef struct {
    char sample_id[HALA_BIO_ID_MAX];
    char subject_id[HALA_BIO_ID_MAX];
    char specimen_id[HALA_BIO_ID_MAX];
    char library_id[HALA_BIO_ID_MAX];
    char assay_name[HALA_BIO_TEXT_MAX];
    char platform_name[HALA_BIO_TEXT_MAX];
    char run_id[HALA_BIO_ID_MAX];
} hala_bio_sample_reconcile_hints_t;

static void hala_bio_sequence_record_collect_reconcile_hints(
    const hala_bio_sequence_record_t* record,
    hala_bio_sample_reconcile_hints_t* hints)
{
    static const char* subject_tokens[] = { "subject=", "subject:", "patient=", "patient:" };
    static const char* specimen_tokens[] = { "specimen=", "specimen:", "biospecimen=", "biospecimen:" };
    static const char* library_tokens[] = { "library=", "library:", "lib=", "lib:", "lane=", "lane:" };
    static const char* assay_tokens[] = { "assay=", "assay:", "workflow=", "workflow:" };
    static const char* platform_tokens[] = { "platform=", "platform:", "instrument=", "instrument:" };
    static const char* run_tokens[] = { "run=", "run:", "flowcell=", "flowcell:" };

    if (!hints) {
        return;
    }
    memset(hints, 0, sizeof(*hints));
    if (!record) {
        return;
    }
    if (record->sample_id[0] != '\0') {
        hala_bio_copy_text(hints->sample_id, sizeof(hints->sample_id), record->sample_id);
    }
    hala_bio_extract_sample_id(record->description, hints->sample_id, sizeof(hints->sample_id));
    hala_bio_extract_header_value(
        record->description,
        subject_tokens,
        sizeof(subject_tokens) / sizeof(subject_tokens[0]),
        hints->subject_id,
        sizeof(hints->subject_id));
    hala_bio_extract_header_value(
        record->description,
        specimen_tokens,
        sizeof(specimen_tokens) / sizeof(specimen_tokens[0]),
        hints->specimen_id,
        sizeof(hints->specimen_id));
    hala_bio_extract_header_value(
        record->description,
        library_tokens,
        sizeof(library_tokens) / sizeof(library_tokens[0]),
        hints->library_id,
        sizeof(hints->library_id));
    hala_bio_extract_header_value(
        record->description,
        assay_tokens,
        sizeof(assay_tokens) / sizeof(assay_tokens[0]),
        hints->assay_name,
        sizeof(hints->assay_name));
    hala_bio_extract_header_value(
        record->description,
        platform_tokens,
        sizeof(platform_tokens) / sizeof(platform_tokens[0]),
        hints->platform_name,
        sizeof(hints->platform_name));
    hala_bio_extract_header_value(
        record->description,
        run_tokens,
        sizeof(run_tokens) / sizeof(run_tokens[0]),
        hints->run_id,
        sizeof(hints->run_id));
}

static int32_t hala_bio_sequence_record_reconcile_score(
    const hala_bio_sequence_record_t* record,
    const hala_bio_sample_metadata_record_t* sample_record)
{
    hala_bio_sample_reconcile_hints_t hints;
    const char* example_record_id;
    int32_t score = 0;
    bool saw_hint = false;

    if (!record || !sample_record) {
        return 0;
    }
    hala_bio_sequence_record_collect_reconcile_hints(record, &hints);

    if (hints.sample_id[0] != '\0') {
        saw_hint = true;
        if (!hala_bio_text_equal(hints.sample_id, sample_record->sample_id)) {
            return 0;
        }
        score += 64;
    }
    if (hints.subject_id[0] != '\0') {
        saw_hint = true;
        if (hala_bio_text_equal(hints.subject_id, sample_record->subject_id)) {
            score += 16;
        }
    }
    if (hints.specimen_id[0] != '\0') {
        saw_hint = true;
        if (hala_bio_text_equal(hints.specimen_id, sample_record->specimen_id)) {
            score += 16;
        }
    }
    if (hints.library_id[0] != '\0') {
        saw_hint = true;
        if (hala_bio_text_equal(hints.library_id, sample_record->library_id)) {
            score += 24;
        }
    }
    if (hints.assay_name[0] != '\0') {
        saw_hint = true;
        if (hala_bio_text_equal(hints.assay_name, sample_record->assay_name)) {
            score += 8;
        }
    }
    if (hints.platform_name[0] != '\0') {
        saw_hint = true;
        if (hala_bio_text_equal(hints.platform_name, sample_record->platform_name)) {
            score += 8;
        }
    }
    if (hints.run_id[0] != '\0') {
        saw_hint = true;
        if (hala_bio_text_equal(hints.run_id, sample_record->run_id)) {
            score += 24;
        }
    }
    if (record->record_id[0] != '\0' && sample_record->sample_id[0] != '\0') {
        size_t sample_len = strlen(sample_record->sample_id);
        if (sample_len > 0U && strncmp(record->record_id, sample_record->sample_id, sample_len) == 0) {
            saw_hint = true;
            score += 12;
        }
    }
    example_record_id = hala_bio_metadata_get_impl(
        sample_record->entries,
        sample_record->entry_count,
        "example_record_id");
    if (record->record_id[0] != '\0' && example_record_id && example_record_id[0] != '\0') {
        saw_hint = true;
        if (hala_bio_text_equal(record->record_id, example_record_id)) {
            score += 32;
        }
    }
    return saw_hint ? score : 0;
}

static void hala_bio_sequence_record_extract_sam_hints(
    const hala_bio_sequence_record_t* record,
    char* out_read_group_id,
    size_t out_read_group_id_cap,
    char* out_reference_name,
    size_t out_reference_name_cap,
    char* out_position,
    size_t out_position_cap,
    char* out_mapq,
    size_t out_mapq_cap,
    char* out_cigar,
    size_t out_cigar_cap,
    char* out_flag,
    size_t out_flag_cap)
{
    static const char* read_group_tokens[] = { "rg=", "read_group=" };
    static const char* reference_tokens[] = { "ref=", "rname=", "chrom=", "contig=" };
    static const char* position_tokens[] = { "pos=" };
    static const char* mapq_tokens[] = { "mapq=" };
    static const char* cigar_tokens[] = { "cigar=" };
    static const char* flag_tokens[] = { "flag=" };
    bool has_alignment_hint = false;

    if (out_read_group_id && out_read_group_id_cap > 0U) {
        out_read_group_id[0] = '\0';
    }
    if (out_reference_name && out_reference_name_cap > 0U) {
        out_reference_name[0] = '\0';
    }
    if (out_position && out_position_cap > 0U) {
        out_position[0] = '\0';
    }
    if (out_mapq && out_mapq_cap > 0U) {
        out_mapq[0] = '\0';
    }
    if (out_cigar && out_cigar_cap > 0U) {
        out_cigar[0] = '\0';
    }
    if (out_flag && out_flag_cap > 0U) {
        out_flag[0] = '\0';
    }
    if (!record || record->description[0] == '\0') {
        goto defaults;
    }
    hala_bio_extract_header_value(
        record->description,
        read_group_tokens,
        sizeof(read_group_tokens) / sizeof(read_group_tokens[0]),
        out_read_group_id,
        out_read_group_id_cap);
    hala_bio_extract_header_value(
        record->description,
        reference_tokens,
        sizeof(reference_tokens) / sizeof(reference_tokens[0]),
        out_reference_name,
        out_reference_name_cap);
    hala_bio_extract_header_value(
        record->description,
        position_tokens,
        sizeof(position_tokens) / sizeof(position_tokens[0]),
        out_position,
        out_position_cap);
    hala_bio_extract_header_value(
        record->description,
        mapq_tokens,
        sizeof(mapq_tokens) / sizeof(mapq_tokens[0]),
        out_mapq,
        out_mapq_cap);
    hala_bio_extract_header_value(
        record->description,
        cigar_tokens,
        sizeof(cigar_tokens) / sizeof(cigar_tokens[0]),
        out_cigar,
        out_cigar_cap);
    hala_bio_extract_header_value(
        record->description,
        flag_tokens,
        sizeof(flag_tokens) / sizeof(flag_tokens[0]),
        out_flag,
        out_flag_cap);

defaults:
    if (out_reference_name && out_reference_name[0] != '\0' && strcmp(out_reference_name, "*") != 0) {
        has_alignment_hint = true;
    }
    if (out_position && out_position[0] != '\0') {
        size_t len = strlen(out_position);
        if (hala_bio_is_decimal_span(out_position, len)) {
            if (!(len == 1U && out_position[0] == '0')) {
                has_alignment_hint = true;
            }
        } else {
            out_position[0] = '\0';
        }
    }
    if (out_mapq && out_mapq[0] != '\0') {
        size_t len = strlen(out_mapq);
        if (hala_bio_is_decimal_span(out_mapq, len)) {
            if (!(len == 1U && out_mapq[0] == '0')) {
                has_alignment_hint = true;
            }
        } else {
            out_mapq[0] = '\0';
        }
    }
    if (out_cigar && out_cigar[0] != '\0' && strcmp(out_cigar, "*") != 0) {
        has_alignment_hint = true;
    }
    if (out_flag && out_flag[0] != '\0') {
        size_t len = strlen(out_flag);
        if (!hala_bio_is_decimal_span(out_flag, len)) {
            out_flag[0] = '\0';
        }
    }
    if (out_reference_name && out_reference_name_cap > 0U && out_reference_name[0] == '\0') {
        hala_bio_copy_text(out_reference_name, out_reference_name_cap, "*");
    }
    if (out_position && out_position_cap > 0U && out_position[0] == '\0') {
        hala_bio_copy_text(out_position, out_position_cap, "0");
    }
    if (out_mapq && out_mapq_cap > 0U && out_mapq[0] == '\0') {
        hala_bio_copy_text(out_mapq, out_mapq_cap, "0");
    }
    if (out_cigar && out_cigar_cap > 0U && out_cigar[0] == '\0') {
        hala_bio_copy_text(out_cigar, out_cigar_cap, "*");
    }
    if (out_flag && out_flag_cap > 0U && out_flag[0] == '\0') {
        hala_bio_copy_text(out_flag, out_flag_cap, has_alignment_hint ? "0" : "4");
    }
}

static bool hala_bio_find_prefixed_field(
    const char* const* fields,
    const size_t* field_lens,
    int32_t start_index,
    int32_t field_count,
    const char* prefix,
    const char** out_ptr,
    size_t* out_len)
{
    int32_t i;
    size_t prefix_len;

    if (!fields || !field_lens || !prefix || !out_ptr || !out_len || start_index < 0 || field_count < start_index) {
        return false;
    }
    prefix_len = strlen(prefix);
    for (i = start_index; i < field_count; ++i) {
        if (!hala_bio_span_has_prefix_nocase(fields[i], field_lens[i], prefix)) {
            continue;
        }
        if (field_lens[i] <= prefix_len) {
            continue;
        }
        *out_ptr = fields[i] + prefix_len;
        *out_len = field_lens[i] - prefix_len;
        return true;
    }
    return false;
}

static hala_status_t hala_bio_sam_read_group_set(
    hala_bio_sam_read_group_t** groups,
    int32_t* group_count,
    int32_t* group_capacity,
    const char* id_ptr,
    size_t id_len,
    const char* sample_ptr,
    size_t sample_len)
{
    int32_t i;
    hala_status_t status;

    if (!groups || !group_count || !group_capacity || !id_ptr || id_len == 0U) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < *group_count; ++i) {
        if (strlen((*groups)[i].id) == id_len && memcmp((*groups)[i].id, id_ptr, id_len) == 0) {
            hala_bio_copy_span((*groups)[i].sample_id, sizeof((*groups)[i].sample_id), sample_ptr, sample_len);
            return HALA_OK;
        }
    }
    status = hala_bio_reserve_array(
        (void**)groups,
        sizeof(**groups),
        group_capacity,
        *group_count,
        *group_count + 1);
    if (status != HALA_OK) {
        return status;
    }
    memset(&(*groups)[*group_count], 0, sizeof((*groups)[*group_count]));
    hala_bio_copy_span((*groups)[*group_count].id, sizeof((*groups)[*group_count].id), id_ptr, id_len);
    hala_bio_copy_span((*groups)[*group_count].sample_id, sizeof((*groups)[*group_count].sample_id), sample_ptr, sample_len);
    ++(*group_count);
    return HALA_OK;
}

static const char* hala_bio_sam_read_group_sample(
    const hala_bio_sam_read_group_t* groups,
    int32_t group_count,
    const char* group_id)
{
    int32_t i;

    if (!groups || !group_id || group_id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < group_count; ++i) {
        if (strcmp(groups[i].id, group_id) == 0) {
            return groups[i].sample_id;
        }
    }
    return NULL;
}

static hala_status_t hala_bio_parse_sam_header_text(
    const char* data,
    size_t len,
    hala_bio_sam_read_group_t** groups,
    int32_t* group_count,
    int32_t* group_capacity,
    int32_t* out_header_line_count)
{
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;

    if (!data || !groups || !group_count || !group_capacity) {
        return HALA_ERR_INVALID_ARG;
    }
    if (out_header_line_count) {
        *out_header_line_count = 0;
    }
    while (hala_bio_next_line(data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        const char* fields[32];
        size_t field_lens[32];
        int32_t field_count = 0;
        hala_status_t status;

        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U || ptr[0] != '@') {
            continue;
        }
        status = hala_bio_split_tabs(ptr, line_len, fields, field_lens, 32, &field_count);
        if (status != HALA_OK || field_count <= 0) {
            return HALA_ERR_FORMAT;
        }
        if (!hala_bio_is_probable_sam_header_tag(fields[0], field_lens[0])) {
            continue;
        }
        if (out_header_line_count) {
            ++(*out_header_line_count);
        }
        if (hala_bio_span_equals_nocase(fields[0], field_lens[0], "@RG")) {
            const char* group_id_ptr = NULL;
            size_t group_id_len = 0U;
            const char* sample_ptr = NULL;
            size_t sample_len = 0U;

            if (!hala_bio_find_prefixed_field(
                    fields,
                    field_lens,
                    1,
                    field_count,
                    "ID:",
                    &group_id_ptr,
                    &group_id_len)) {
                continue;
            }
            (void)hala_bio_find_prefixed_field(
                fields,
                field_lens,
                1,
                field_count,
                "SM:",
                &sample_ptr,
                &sample_len);
            status = hala_bio_sam_read_group_set(
                groups,
                group_count,
                group_capacity,
                group_id_ptr,
                group_id_len,
                sample_ptr,
                sample_len);
            if (status != HALA_OK) {
                return status;
            }
        }
    }
    return HALA_OK;
}

static int32_t hala_bio_sam_unique_sample_count(
    const hala_bio_sam_read_group_t* groups,
    int32_t group_count)
{
    int32_t i;
    int32_t sample_count = 0;

    if (!groups || group_count <= 0) {
        return 0;
    }
    for (i = 0; i < group_count; ++i) {
        bool duplicate = false;
        int32_t j;

        if (groups[i].sample_id[0] == '\0') {
            continue;
        }
        for (j = 0; j < i; ++j) {
            if (strcmp(groups[i].sample_id, groups[j].sample_id) == 0) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) {
            ++sample_count;
        }
    }
    return sample_count;
}

static void hala_bio_sam_sample_manifest(
    const hala_bio_sam_read_group_t* groups,
    int32_t group_count,
    char* out_manifest,
    size_t out_manifest_cap,
    bool* out_truncated)
{
    int32_t i;
    size_t used = 0U;

    if (out_truncated) {
        *out_truncated = false;
    }
    if (!out_manifest || out_manifest_cap == 0U) {
        return;
    }
    out_manifest[0] = '\0';
    if (!groups || group_count <= 0) {
        return;
    }
    for (i = 0; i < group_count; ++i) {
        int32_t j;
        const char* sample_id = groups[i].sample_id;
        size_t sample_len;
        bool duplicate = false;

        if (!sample_id || sample_id[0] == '\0') {
            continue;
        }
        for (j = 0; j < i; ++j) {
            if (strcmp(groups[j].sample_id, sample_id) == 0) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            continue;
        }
        sample_len = strlen(sample_id);
        if (sample_len == 0U) {
            continue;
        }
        if (used > 0U) {
            if (used + 1U >= out_manifest_cap) {
                if (out_truncated) {
                    *out_truncated = true;
                }
                break;
            }
            out_manifest[used++] = ',';
            out_manifest[used] = '\0';
        }
        if (used + sample_len >= out_manifest_cap) {
            size_t copy_len = out_manifest_cap - used - 1U;
            if (copy_len > 0U) {
                memcpy(out_manifest + used, sample_id, copy_len);
                used += copy_len;
                out_manifest[used] = '\0';
            }
            if (out_truncated) {
                *out_truncated = true;
            }
            break;
        }
        memcpy(out_manifest + used, sample_id, sample_len);
        used += sample_len;
        out_manifest[used] = '\0';
    }
}

static const char* hala_bio_sam_primary_sample(
    const hala_bio_sam_read_group_t* groups,
    int32_t group_count)
{
    int32_t i;

    if (!groups || group_count <= 0) {
        return NULL;
    }
    for (i = 0; i < group_count; ++i) {
        if (groups[i].sample_id[0] != '\0') {
            return groups[i].sample_id;
        }
    }
    return NULL;
}

static hala_status_t hala_bio_sequence_batch_note_alignment_header(
    hala_bio_sequence_batch_t* batch,
    hala_bio_format_t format,
    const char* version_text,
    int32_t reference_count,
    const hala_bio_sam_read_group_t* read_groups,
    int32_t read_group_count,
    const char* file_id_hex,
    const char* header_mode,
    bool partial_header)
{
    const char* primary_sample;
    int32_t sample_count;
    char sample_manifest[HALA_BIO_TEXT_MAX];
    bool sample_manifest_truncated = false;
    hala_status_t status;

    if (!batch) {
        return HALA_ERR_INVALID_ARG;
    }
    if (header_mode && header_mode[0] != '\0') {
        status = hala_bio_metadata_set_impl(
            batch->metadata,
            &batch->metadata_count,
            HALA_BIO_METADATA_MAX,
            "alignment_header_mode",
            header_mode);
        if (status != HALA_OK) {
            return status;
        }
    }
    status = hala_bio_metadata_set_impl(
        batch->metadata,
        &batch->metadata_count,
        HALA_BIO_METADATA_MAX,
        "alignment_header_format",
        hala_bio_format_name(format));
    if (status != HALA_OK) {
        return status;
    }
    if (version_text && version_text[0] != '\0') {
        status = hala_bio_metadata_set_impl(
            batch->metadata,
            &batch->metadata_count,
            HALA_BIO_METADATA_MAX,
            "alignment_header_version",
            version_text);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (reference_count >= 0) {
        status = hala_bio_metadata_set_i32_impl(
            batch->metadata,
            &batch->metadata_count,
            HALA_BIO_METADATA_MAX,
            "alignment_reference_count",
            reference_count);
        if (status != HALA_OK) {
            return status;
        }
    }
    status = hala_bio_metadata_set_i32_impl(
        batch->metadata,
        &batch->metadata_count,
        HALA_BIO_METADATA_MAX,
        "alignment_read_group_count",
        read_group_count);
    if (status != HALA_OK) {
        return status;
    }
    sample_count = hala_bio_sam_unique_sample_count(read_groups, read_group_count);
    status = hala_bio_metadata_set_i32_impl(
        batch->metadata,
        &batch->metadata_count,
        HALA_BIO_METADATA_MAX,
        "alignment_sample_count",
        sample_count);
    if (status != HALA_OK) {
        return status;
    }
    primary_sample = hala_bio_sam_primary_sample(read_groups, read_group_count);
    if (primary_sample && primary_sample[0] != '\0') {
        status = hala_bio_metadata_set_impl(
            batch->metadata,
            &batch->metadata_count,
            HALA_BIO_METADATA_MAX,
            "alignment_primary_sample",
            primary_sample);
        if (status != HALA_OK) {
            return status;
        }
    }
    hala_bio_sam_sample_manifest(
        read_groups,
        read_group_count,
        sample_manifest,
        sizeof(sample_manifest),
        &sample_manifest_truncated);
    if (sample_manifest[0] != '\0') {
        status = hala_bio_metadata_set_impl(
            batch->metadata,
            &batch->metadata_count,
            HALA_BIO_METADATA_MAX,
            "alignment_sample_manifest",
            sample_manifest);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (file_id_hex && file_id_hex[0] != '\0') {
        status = hala_bio_metadata_set_impl(
            batch->metadata,
            &batch->metadata_count,
            HALA_BIO_METADATA_MAX,
            "alignment_file_id",
            file_id_hex);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (header_mode && strcmp(header_mode, "header_only") == 0) {
        status = hala_bio_sequence_batch_add_diagnostic(
            batch,
            HALA_OK,
            "alignment.header_only",
            "alignment header metadata was loaded without sequence payloads");
        if (status != HALA_OK) {
            return status;
        }
    }
    if (sample_manifest_truncated) {
        status = hala_bio_sequence_batch_add_diagnostic(
            batch,
            HALA_OK,
            "alignment.sample_manifest.truncated",
            "alignment sample manifest was truncated while freezing header-only sample metadata");
        if (status != HALA_OK) {
            return status;
        }
    }
    if (partial_header) {
        status = hala_bio_sequence_batch_add_diagnostic(
            batch,
            HALA_OK,
            "alignment.header.partial",
            "CRAM intake is currently limited to file-definition header metadata during foundation freeze");
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static void hala_bio_bam_reference_names_free(char** reference_names, int32_t reference_count) {
    int32_t i;

    if (!reference_names) {
        return;
    }
    for (i = 0; i < reference_count; ++i) {
        if (reference_names[i]) {
            hala_free(reference_names[i]);
        }
    }
    hala_free(reference_names);
}

static uint16_t hala_bio_read_u16_le_local(const unsigned char* ptr) {
    return (uint16_t)((uint16_t)ptr[0] | ((uint16_t)ptr[1] << 8U));
}

static int32_t hala_bio_read_i32_le_local(const unsigned char* ptr) {
    return (int32_t)hala_bio_read_u32_le(ptr);
}

static hala_status_t hala_bio_parse_bam_header(
    const void* data,
    size_t len,
    hala_bio_sam_read_group_t** out_read_groups,
    int32_t* out_read_group_count,
    int32_t* out_header_line_count,
    int32_t* out_reference_count,
    char*** out_reference_names,
    size_t* out_data_offset)
{
    const unsigned char* bytes = (const unsigned char*)data;
    hala_bio_sam_read_group_t* read_groups = NULL;
    int32_t read_group_count = 0;
    int32_t read_group_capacity = 0;
    int32_t header_line_count = 0;
    int32_t reference_count = 0;
    char** reference_names = NULL;
    size_t header_text_len;
    size_t offset;
    hala_status_t status = HALA_OK;
    int32_t i;

    if (!data ||
        !out_read_groups ||
        !out_read_group_count ||
        !out_header_line_count ||
        !out_reference_count ||
        !out_reference_names ||
        !out_data_offset) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_read_groups = NULL;
    *out_read_group_count = 0;
    *out_header_line_count = 0;
    *out_reference_count = 0;
    *out_reference_names = NULL;
    *out_data_offset = 0U;
    if (len < 12U || memcmp(data, "BAM\1", 4U) != 0) {
        return HALA_ERR_FORMAT;
    }
    header_text_len = (size_t)hala_bio_read_u32_le(bytes + 4U);
    if (header_text_len > len - 8U) {
        return HALA_ERR_FORMAT;
    }
    if (header_text_len > 0U) {
        size_t parse_len = header_text_len;
        const char* header_text = (const char*)bytes + 8U;

        if (header_text[parse_len - 1U] == '\0') {
            --parse_len;
        }
        if (parse_len > 0U) {
            status = hala_bio_parse_sam_header_text(
                header_text,
                parse_len,
                &read_groups,
                &read_group_count,
                &read_group_capacity,
                &header_line_count);
            if (status != HALA_OK) {
                goto cleanup;
            }
        }
    }
    offset = 8U + header_text_len;
    if (offset + 4U > len) {
        status = HALA_ERR_FORMAT;
        goto cleanup;
    }
    reference_count = hala_bio_read_i32_le_local(bytes + offset);
    if (reference_count < 0) {
        status = HALA_ERR_FORMAT;
        goto cleanup;
    }
    offset += 4U;
    if (reference_count > 0) {
        reference_names = (char**)hala_alloc((size_t)reference_count * sizeof(*reference_names));
        if (!reference_names) {
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
        memset(reference_names, 0, (size_t)reference_count * sizeof(*reference_names));
    }
    for (i = 0; i < reference_count; ++i) {
        size_t name_len;
        size_t copy_len;
        char* name_copy;

        if (offset + 8U > len) {
            status = HALA_ERR_FORMAT;
            goto cleanup;
        }
        name_len = (size_t)hala_bio_read_u32_le(bytes + offset);
        offset += 4U;
        if (name_len == 0U || offset + name_len + 4U > len) {
            status = HALA_ERR_FORMAT;
            goto cleanup;
        }
        copy_len = name_len;
        if (bytes[offset + name_len - 1U] == '\0') {
            --copy_len;
        }
        name_copy = (char*)hala_alloc(copy_len + 1U);
        if (!name_copy) {
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
        if (copy_len > 0U) {
            memcpy(name_copy, bytes + offset, copy_len);
        }
        name_copy[copy_len] = '\0';
        reference_names[i] = name_copy;
        offset += name_len + 4U;
    }
    *out_read_groups = read_groups;
    *out_read_group_count = read_group_count;
    *out_header_line_count = header_line_count;
    *out_reference_count = reference_count;
    *out_reference_names = reference_names;
    *out_data_offset = offset;
    return HALA_OK;

cleanup:
    if (read_groups) {
        hala_free(read_groups);
    }
    hala_bio_bam_reference_names_free(reference_names, reference_count);
    return status;
}

static char hala_bio_bam_cigar_op_char(uint32_t op_code) {
    switch (op_code) {
        case 0U: return 'M';
        case 1U: return 'I';
        case 2U: return 'D';
        case 3U: return 'N';
        case 4U: return 'S';
        case 5U: return 'H';
        case 6U: return 'P';
        case 7U: return '=';
        case 8U: return 'X';
        case 9U: return 'B';
        default: return '\0';
    }
}

static hala_status_t hala_bio_bam_decode_cigar(
    hala_bio_text_builder_t* builder,
    const unsigned char* data,
    uint16_t cigar_op_count)
{
    uint16_t i;

    if (!builder || (!data && cigar_op_count > 0U)) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_builder_clear(builder);
    if (cigar_op_count == 0U) {
        return hala_bio_builder_append_char(builder, '*');
    }
    for (i = 0U; i < cigar_op_count; ++i) {
        uint32_t encoded = hala_bio_read_u32_le(data + (size_t)i * 4U);
        char op_char = hala_bio_bam_cigar_op_char(encoded & 0x0FU);
        hala_status_t status;

        if (op_char == '\0') {
            return HALA_ERR_FORMAT;
        }
        status = hala_bio_builder_append_fmt(builder, "%u%c", (unsigned)(encoded >> 4U), op_char);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static char hala_bio_bam_base_char(unsigned char code) {
    switch (code & 0x0FU) {
        case 1U: return 'A';
        case 2U: return 'C';
        case 3U: return 'M';
        case 4U: return 'G';
        case 5U: return 'R';
        case 6U: return 'S';
        case 7U: return 'V';
        case 8U: return 'T';
        case 9U: return 'W';
        case 10U: return 'Y';
        case 11U: return 'H';
        case 12U: return 'K';
        case 13U: return 'D';
        case 14U: return 'B';
        case 15U: return 'N';
        default: return 'N';
    }
}

static hala_status_t hala_bio_bam_decode_sequence(
    hala_bio_text_builder_t* builder,
    const unsigned char* data,
    int32_t sequence_length)
{
    int32_t i;

    if (!builder || (!data && sequence_length > 0)) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_builder_clear(builder);
    for (i = 0; i < sequence_length; ++i) {
        unsigned char packed = data[(size_t)i / 2U];
        unsigned char code = ((i & 1) == 0) ? (unsigned char)(packed >> 4U) : (unsigned char)(packed & 0x0FU);
        hala_status_t status = hala_bio_builder_append_char(builder, hala_bio_bam_base_char(code));
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_bio_bam_decode_quality(
    hala_bio_text_builder_t* builder,
    const unsigned char* data,
    int32_t sequence_length,
    bool* out_missing)
{
    int32_t i;
    bool all_missing = true;

    if (!builder || (!data && sequence_length > 0) || !out_missing) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_builder_clear(builder);
    for (i = 0; i < sequence_length; ++i) {
        if (data[i] != 0xFFU) {
            all_missing = false;
            break;
        }
    }
    if (all_missing) {
        *out_missing = true;
        return HALA_OK;
    }
    for (i = 0; i < sequence_length; ++i) {
        unsigned char quality = data[i];
        hala_status_t status;

        if (quality == 0xFFU || quality > 93U) {
            return HALA_ERR_FORMAT;
        }
        status = hala_bio_builder_append_char(builder, (char)(quality + 33U));
        if (status != HALA_OK) {
            return status;
        }
    }
    *out_missing = false;
    return HALA_OK;
}

static size_t hala_bio_bam_aux_item_size(unsigned char subtype) {
    switch (subtype) {
        case 'A':
        case 'c':
        case 'C':
            return 1U;
        case 's':
        case 'S':
            return 2U;
        case 'i':
        case 'I':
        case 'f':
            return 4U;
        case 'd':
            return 8U;
        default:
            return 0U;
    }
}

static hala_status_t hala_bio_bam_extract_aux_sample_fields(
    const unsigned char* data,
    size_t len,
    char* sample_id,
    size_t sample_id_capacity,
    char* read_group_id,
    size_t read_group_capacity)
{
    size_t offset = 0U;

    if ((!data && len > 0U) ||
        (sample_id_capacity > 0U && !sample_id) ||
        (read_group_capacity > 0U && !read_group_id)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (sample_id && sample_id_capacity > 0U) {
        sample_id[0] = '\0';
    }
    if (read_group_id && read_group_capacity > 0U) {
        read_group_id[0] = '\0';
    }
    while (offset < len) {
        unsigned char tag0;
        unsigned char tag1;
        unsigned char type_code;
        bool capture_sample;
        bool capture_read_group;

        if (len - offset < 3U) {
            return HALA_ERR_FORMAT;
        }
        tag0 = data[offset + 0U];
        tag1 = data[offset + 1U];
        type_code = data[offset + 2U];
        offset += 3U;
        capture_sample = (tag0 == 'S' && tag1 == 'M' && sample_id && sample_id_capacity > 0U);
        capture_read_group = (tag0 == 'R' && tag1 == 'G' && read_group_id && read_group_capacity > 0U);
        switch (type_code) {
            case 'A':
                if (offset + 1U > len) {
                    return HALA_ERR_FORMAT;
                }
                if (capture_sample) {
                    sample_id[0] = (char)data[offset];
                    sample_id[1] = '\0';
                }
                if (capture_read_group) {
                    read_group_id[0] = (char)data[offset];
                    read_group_id[1] = '\0';
                }
                offset += 1U;
                break;
            case 'c':
            case 'C':
                if (offset + 1U > len) {
                    return HALA_ERR_FORMAT;
                }
                offset += 1U;
                break;
            case 's':
            case 'S':
                if (offset + 2U > len) {
                    return HALA_ERR_FORMAT;
                }
                offset += 2U;
                break;
            case 'i':
            case 'I':
            case 'f':
                if (offset + 4U > len) {
                    return HALA_ERR_FORMAT;
                }
                offset += 4U;
                break;
            case 'd':
                if (offset + 8U > len) {
                    return HALA_ERR_FORMAT;
                }
                offset += 8U;
                break;
            case 'Z':
            case 'H': {
                size_t value_start = offset;
                while (offset < len && data[offset] != '\0') {
                    ++offset;
                }
                if (offset >= len) {
                    return HALA_ERR_FORMAT;
                }
                if (capture_sample) {
                    hala_bio_copy_span(sample_id, sample_id_capacity, (const char*)data + value_start, offset - value_start);
                }
                if (capture_read_group) {
                    hala_bio_copy_span(read_group_id, read_group_capacity, (const char*)data + value_start, offset - value_start);
                }
                ++offset;
                break;
            }
            case 'B': {
                size_t item_size;
                uint32_t count;
                uint64_t byte_count;

                if (offset + 5U > len) {
                    return HALA_ERR_FORMAT;
                }
                item_size = hala_bio_bam_aux_item_size(data[offset]);
                if (item_size == 0U) {
                    return HALA_ERR_FORMAT;
                }
                count = hala_bio_read_u32_le(data + offset + 1U);
                byte_count = (uint64_t)item_size * (uint64_t)count;
                if (byte_count > (uint64_t)(len - offset - 5U)) {
                    return HALA_ERR_FORMAT;
                }
                offset += 5U + (size_t)byte_count;
                break;
            }
            default:
                return HALA_ERR_FORMAT;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_bio_parse_bam_header_only(
    hala_bio_sequence_batch_t* batch,
    const void* data,
    size_t len)
{
    hala_bio_sam_read_group_t* read_groups = NULL;
    int32_t read_group_count = 0;
    int32_t header_line_count = 0;
    int32_t reference_count = 0;
    char** reference_names = NULL;
    size_t offset = 0U;
    hala_status_t status;

    if (!batch || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_parse_bam_header(
        data,
        len,
        &read_groups,
        &read_group_count,
        &header_line_count,
        &reference_count,
        &reference_names,
        &offset);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_sequence_batch_note_alignment_header(
        batch,
        HALA_BIO_FORMAT_BAM,
        "BAMv1",
        reference_count,
        read_groups,
        read_group_count,
        NULL,
        "header_only",
        false);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_bio_metadata_set_i32_impl(
        batch->metadata,
        &batch->metadata_count,
        HALA_BIO_METADATA_MAX,
        "alignment_header_line_count",
        header_line_count);

cleanup:
    if (read_groups) {
        hala_free(read_groups);
    }
    hala_bio_bam_reference_names_free(reference_names, reference_count);
    return status;
}

static hala_status_t hala_bio_parse_bam(
    hala_bio_sequence_batch_t* batch,
    const void* data,
    size_t len,
    const char* source_name)
{
    const unsigned char* bytes = (const unsigned char*)data;
    hala_bio_sam_read_group_t* read_groups = NULL;
    int32_t read_group_count = 0;
    int32_t header_line_count = 0;
    int32_t reference_count = 0;
    char** reference_names = NULL;
    hala_bio_text_builder_t seq = { 0 };
    hala_bio_text_builder_t qual = { 0 };
    hala_bio_text_builder_t cigar = { 0 };
    size_t offset = 0U;
    int32_t alignment_count = 0;
    int32_t skipped_sequence_records = 0;
    hala_status_t status;

    if (!batch || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_parse_bam_header(
        data,
        len,
        &read_groups,
        &read_group_count,
        &header_line_count,
        &reference_count,
        &reference_names,
        &offset);
    if (status != HALA_OK) {
        return status;
    }
    if (offset == len) {
        hala_bio_bam_reference_names_free(reference_names, reference_count);
        if (read_groups) {
            hala_free(read_groups);
        }
        return hala_bio_parse_bam_header_only(batch, data, len);
    }
    status = hala_bio_sequence_batch_note_alignment_header(
        batch,
        HALA_BIO_FORMAT_BAM,
        "BAMv1",
        reference_count,
        read_groups,
        read_group_count,
        NULL,
        NULL,
        false);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_bio_metadata_set_i32_impl(
        batch->metadata,
        &batch->metadata_count,
        HALA_BIO_METADATA_MAX,
        "alignment_header_line_count",
        header_line_count);
    if (status != HALA_OK) {
        goto cleanup;
    }
    while (offset < len) {
        size_t record_size;
        size_t record_end;
        size_t cursor;
        size_t read_name_len;
        size_t sequence_byte_count;
        int32_t ref_id;
        int32_t pos_value;
        int32_t sequence_length;
        uint16_t cigar_op_count;
        uint16_t flag_value;
        unsigned char mapq_value;
        const unsigned char* read_name_ptr;
        const unsigned char* cigar_ptr;
        const unsigned char* sequence_ptr;
        const unsigned char* quality_ptr;
        const unsigned char* aux_ptr;
        size_t aux_len;
        bool quality_missing = true;
        const char* quality_text = NULL;
        const char* reference_name = "*";
        const char* mapped_sample = NULL;
        char record_id[HALA_BIO_ID_MAX];
        char sample_id[HALA_BIO_ID_MAX];
        char read_group_id[HALA_BIO_ID_MAX];
        char description[HALA_BIO_DESC_MAX];
        char pos_text[32];
        char mapq_text[32];
        char flag_text[32];

        if (len - offset < 4U) {
            status = HALA_ERR_FORMAT;
            break;
        }
        record_size = (size_t)hala_bio_read_i32_le_local(bytes + offset);
        offset += 4U;
        if (record_size < 32U || record_size > len - offset) {
            status = HALA_ERR_FORMAT;
            break;
        }
        record_end = offset + record_size;
        cursor = offset;
        ref_id = hala_bio_read_i32_le_local(bytes + cursor + 0U);
        pos_value = hala_bio_read_i32_le_local(bytes + cursor + 4U);
        read_name_len = (size_t)bytes[cursor + 8U];
        mapq_value = bytes[cursor + 9U];
        cigar_op_count = hala_bio_read_u16_le_local(bytes + cursor + 12U);
        flag_value = hala_bio_read_u16_le_local(bytes + cursor + 14U);
        sequence_length = hala_bio_read_i32_le_local(bytes + cursor + 16U);
        if (sequence_length < 0 || read_name_len == 0U) {
            status = HALA_ERR_FORMAT;
            break;
        }
        cursor += 32U;
        sequence_byte_count = ((size_t)sequence_length + 1U) / 2U;
        if (cursor + read_name_len + (size_t)cigar_op_count * 4U + sequence_byte_count + (size_t)sequence_length > record_end) {
            status = HALA_ERR_FORMAT;
            break;
        }
        ++alignment_count;
        read_name_ptr = bytes + cursor;
        cursor += read_name_len;
        cigar_ptr = bytes + cursor;
        cursor += (size_t)cigar_op_count * 4U;
        sequence_ptr = bytes + cursor;
        cursor += sequence_byte_count;
        quality_ptr = bytes + cursor;
        cursor += (size_t)sequence_length;
        aux_ptr = bytes + cursor;
        aux_len = record_end - cursor;
        if (read_name_ptr[read_name_len - 1U] != '\0') {
            status = HALA_ERR_FORMAT;
            break;
        }
        if (sequence_length == 0) {
            ++skipped_sequence_records;
            offset = record_end;
            continue;
        }
        status = hala_bio_bam_decode_sequence(&seq, sequence_ptr, sequence_length);
        if (status != HALA_OK) {
            break;
        }
        status = hala_bio_bam_decode_cigar(&cigar, cigar_ptr, cigar_op_count);
        if (status != HALA_OK) {
            break;
        }
        status = hala_bio_bam_decode_quality(&qual, quality_ptr, sequence_length, &quality_missing);
        if (status != HALA_OK) {
            break;
        }
        quality_text = quality_missing ? NULL : (qual.data ? qual.data : "");
        sample_id[0] = '\0';
        read_group_id[0] = '\0';
        status = hala_bio_bam_extract_aux_sample_fields(
            aux_ptr,
            aux_len,
            sample_id,
            sizeof(sample_id),
            read_group_id,
            sizeof(read_group_id));
        if (status != HALA_OK) {
            break;
        }
        if (sample_id[0] == '\0' && read_group_id[0] != '\0') {
            mapped_sample = hala_bio_sam_read_group_sample(read_groups, read_group_count, read_group_id);
            if (mapped_sample && mapped_sample[0] != '\0') {
                hala_bio_copy_text(sample_id, sizeof(sample_id), mapped_sample);
            }
        }
        if (ref_id >= 0 && ref_id < reference_count && reference_names && reference_names[ref_id] && reference_names[ref_id][0] != '\0') {
            reference_name = reference_names[ref_id];
        }
        hala_bio_copy_span(record_id, sizeof(record_id), (const char*)read_name_ptr, read_name_len - 1U);
        if (record_id[0] == '\0') {
            snprintf(record_id, sizeof(record_id), "alignment_%d", (int)alignment_count);
        }
        snprintf(pos_text, sizeof(pos_text), "%d", (pos_value >= 0) ? (int)(pos_value + 1) : 0);
        snprintf(mapq_text, sizeof(mapq_text), "%u", (unsigned)mapq_value);
        snprintf(flag_text, sizeof(flag_text), "%u", (unsigned)flag_value);
        if (sample_id[0] != '\0' && read_group_id[0] != '\0') {
            snprintf(
                description,
                sizeof(description),
                "sample=%s rg=%s ref=%s pos=%s cigar=%s mapq=%s flag=%s",
                sample_id,
                read_group_id,
                reference_name,
                pos_text,
                cigar.data ? cigar.data : "*",
                mapq_text,
                flag_text);
        } else if (sample_id[0] != '\0') {
            snprintf(
                description,
                sizeof(description),
                "sample=%s ref=%s pos=%s cigar=%s mapq=%s flag=%s",
                sample_id,
                reference_name,
                pos_text,
                cigar.data ? cigar.data : "*",
                mapq_text,
                flag_text);
        } else if (read_group_id[0] != '\0') {
            snprintf(
                description,
                sizeof(description),
                "rg=%s ref=%s pos=%s cigar=%s mapq=%s flag=%s",
                read_group_id,
                reference_name,
                pos_text,
                cigar.data ? cigar.data : "*",
                mapq_text,
                flag_text);
        } else {
            snprintf(
                description,
                sizeof(description),
                "ref=%s pos=%s cigar=%s mapq=%s flag=%s",
                reference_name,
                pos_text,
                cigar.data ? cigar.data : "*",
                mapq_text,
                flag_text);
        }
        status = hala_bio_sequence_batch_append_record(
            batch,
            record_id,
            description,
            source_name,
            alignment_count,
            seq.data ? seq.data : "",
            quality_text);
        if (status != HALA_OK) {
            break;
        }
        offset = record_end;
    }
    if (status == HALA_OK && batch->record_count == 0 && alignment_count > 0) {
        status = HALA_ERR_STATE;
    }
    if (status == HALA_OK && skipped_sequence_records > 0) {
        status = hala_bio_sequence_batch_add_diagnostic(
            batch,
            HALA_OK,
            "bam.sequence.skipped",
            "alignment records without sequence payload were skipped during BAM ingestion");
    }

cleanup:
    hala_bio_builder_free(&seq);
    hala_bio_builder_free(&qual);
    hala_bio_builder_free(&cigar);
    if (read_groups) {
        hala_free(read_groups);
    }
    hala_bio_bam_reference_names_free(reference_names, reference_count);
    return status;
}

static hala_status_t hala_bio_parse_cram_header_only(
    hala_bio_sequence_batch_t* batch,
    const void* data,
    size_t len)
{
    const unsigned char* bytes = (const unsigned char*)data;
    char version_text[HALA_BIO_VERSION_MAX];
    char file_id_hex[41];
    size_t i;
    hala_status_t status;

    if (!batch || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    if (len < 26U || memcmp(data, "CRAM", 4U) != 0) {
        return HALA_ERR_FORMAT;
    }
    snprintf(version_text, sizeof(version_text), "CRAMv%u.%u", (unsigned)bytes[4], (unsigned)bytes[5]);
    for (i = 0U; i < 20U; ++i) {
        snprintf(file_id_hex + i * 2U, sizeof(file_id_hex) - i * 2U, "%02X", (unsigned)bytes[6U + i]);
    }
    file_id_hex[40] = '\0';
    status = hala_bio_sequence_batch_note_alignment_header(
        batch,
        HALA_BIO_FORMAT_CRAM,
        version_text,
        -1,
        NULL,
        0,
        file_id_hex,
        "header_only",
        true);
    if (status != HALA_OK) {
        return status;
    }
    return hala_bio_metadata_set_i32_impl(
        batch->metadata,
        &batch->metadata_count,
        HALA_BIO_METADATA_MAX,
        "alignment_header_line_count",
        0);
}

static hala_bio_molecule_t hala_bio_infer_molecule(const char* sequence, size_t length) {
    bool dna_ok = true;
    bool rna_ok = true;
    bool saw_alpha = false;
    bool saw_t = false;
    bool saw_u = false;
    size_t i;

    if (!sequence || length == 0U) {
        return HALA_BIO_MOLECULE_UNKNOWN;
    }
    for (i = 0U; i < length; ++i) {
        char c = hala_bio_ascii_upper(sequence[i]);
        if (c >= 'A' && c <= 'Z') {
            saw_alpha = true;
        }
        if (hala_bio_is_dna_iupac(c)) {
            if (c == 'T') {
                saw_t = true;
                rna_ok = false;
            }
        } else {
            dna_ok = false;
        }
        if (hala_bio_is_rna_iupac(c)) {
            if (c == 'U') {
                saw_u = true;
                dna_ok = false;
            }
        } else {
            rna_ok = false;
        }
        if (c == 'T') {
            saw_t = true;
        } else if (c == 'U') {
            saw_u = true;
        }
    }
    if (dna_ok && !saw_u) {
        return HALA_BIO_MOLECULE_DNA;
    }
    if (rna_ok && !saw_t) {
        return HALA_BIO_MOLECULE_RNA;
    }
    if (saw_u && !saw_t) {
        return HALA_BIO_MOLECULE_RNA;
    }
    if (saw_alpha) {
        return HALA_BIO_MOLECULE_PROTEIN;
    }
    return HALA_BIO_MOLECULE_UNKNOWN;
}

static uint64_t hala_bio_count_ambiguous(const char* sequence, size_t length, hala_bio_molecule_t molecule) {
    uint64_t count = 0U;
    size_t i;

    if (!sequence) {
        return 0U;
    }
    for (i = 0U; i < length; ++i) {
        char c = hala_bio_ascii_upper(sequence[i]);
        switch (molecule) {
            case HALA_BIO_MOLECULE_DNA:
                if (c != 'A' && c != 'C' && c != 'G' && c != 'T') {
                    ++count;
                }
                break;
            case HALA_BIO_MOLECULE_RNA:
                if (c != 'A' && c != 'C' && c != 'G' && c != 'U') {
                    ++count;
                }
                break;
            case HALA_BIO_MOLECULE_PROTEIN:
                if (c < 'A' || c > 'Z') {
                    ++count;
                }
                break;
            default:
                if (c != 'A' && c != 'C' && c != 'G' && c != 'T' && c != 'U') {
                    ++count;
                }
                break;
        }
    }
    return count;
}

static double hala_bio_compute_gc_fraction_for_molecule(
    const char* sequence,
    size_t length,
    hala_bio_molecule_t molecule)
{
    uint64_t gc = 0U;
    uint64_t atgc = 0U;
    size_t i;

    if (!sequence || length == 0U || molecule == HALA_BIO_MOLECULE_PROTEIN) {
        return 0.0;
    }
    for (i = 0U; i < length; ++i) {
        char c = hala_bio_ascii_upper(sequence[i]);
        if (c == 'G' || c == 'C') {
            ++gc;
            ++atgc;
        } else if (c == 'A' || c == 'T' || c == 'U') {
            ++atgc;
        }
    }
    return (atgc > 0U) ? ((double)gc / (double)atgc) : 0.0;
}

static double hala_bio_compute_mean_quality(const char* quality, size_t length, int32_t offset) {
    double sum = 0.0;
    size_t i;

    if (!quality || length == 0U) {
        return 0.0;
    }
    for (i = 0U; i < length; ++i) {
        int value = (int)(unsigned char)quality[i] - offset;
        if (value < 0) {
            value = 0;
        }
        sum += (double)value;
    }
    return sum / (double)length;
}

static void hala_bio_resolve_record_sample_id(
    const hala_bio_sequence_record_t* record,
    char* out_sample_id,
    size_t out_sample_id_cap)
{
    if (!out_sample_id || out_sample_id_cap == 0U) {
        return;
    }
    out_sample_id[0] = '\0';
    if (!record) {
        return;
    }
    if (record->sample_id[0] != '\0') {
        hala_bio_copy_text(out_sample_id, out_sample_id_cap, record->sample_id);
        return;
    }
    hala_bio_extract_sample_id(record->description, out_sample_id, out_sample_id_cap);
    if (out_sample_id[0] == '\0') {
        hala_bio_copy_text(out_sample_id, out_sample_id_cap, record->record_id);
    }
}

static hala_bio_molecule_t hala_bio_dominant_molecule_counts(
    int32_t dna_count,
    int32_t rna_count,
    int32_t protein_count)
{
    if (dna_count >= rna_count && dna_count >= protein_count && dna_count > 0) {
        return HALA_BIO_MOLECULE_DNA;
    }
    if (rna_count >= dna_count && rna_count >= protein_count && rna_count > 0) {
        return HALA_BIO_MOLECULE_RNA;
    }
    if (protein_count > 0) {
        return HALA_BIO_MOLECULE_PROTEIN;
    }
    return HALA_BIO_MOLECULE_UNKNOWN;
}

static hala_status_t hala_bio_sequence_batch_refresh_metadata(hala_bio_sequence_batch_t* batch) {
    int32_t i;
    int32_t dna_count = 0;
    int32_t rna_count = 0;
    int32_t protein_count = 0;
    int32_t sample_count = 0;
    int64_t total_bases = 0;
    uint64_t ambiguous_bases = 0U;
    uint64_t q_sum = 0U;
    uint64_t q_count = 0U;
    uint64_t gc_bases = 0U;
    uint64_t atugc_bases = 0U;
    hala_status_t status = HALA_OK;

    if (!batch) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < batch->record_count; ++i) {
        const hala_bio_sequence_record_t* record = &batch->records[i];
        int32_t j;
        total_bases += (int64_t)record->length;
        ambiguous_bases += record->ambiguous_bases;
        if (record->molecule == HALA_BIO_MOLECULE_DNA) {
            ++dna_count;
        } else if (record->molecule == HALA_BIO_MOLECULE_RNA) {
            ++rna_count;
        } else if (record->molecule == HALA_BIO_MOLECULE_PROTEIN) {
            ++protein_count;
        }
        if (record->quality) {
            size_t k;
            for (k = 0U; k < record->length; ++k) {
                int q = (int)(unsigned char)record->quality[k] - record->quality_offset;
                if (q < 0) {
                    q = 0;
                }
                q_sum += (uint64_t)q;
                ++q_count;
            }
        }
        if (record->sequence && record->molecule != HALA_BIO_MOLECULE_PROTEIN) {
            size_t k;
            for (k = 0U; k < record->length; ++k) {
                char c = hala_bio_ascii_upper(record->sequence[k]);
                if (c == 'G' || c == 'C') {
                    ++gc_bases;
                    ++atugc_bases;
                } else if (c == 'A' || c == 'T' || c == 'U') {
                    ++atugc_bases;
                }
            }
        }
        if (record->sample_id[0] != '\0') {
            bool duplicate = false;
            for (j = 0; j < i; ++j) {
                if (strcmp(batch->records[j].sample_id, record->sample_id) == 0) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) {
                ++sample_count;
            }
        }
    }
    if (sample_count == 0 && batch->record_count == 0) {
        const char* header_mode =
            hala_bio_metadata_get_impl(batch->metadata, batch->metadata_count, "alignment_header_mode");
        if (header_mode && strcmp(header_mode, "header_only") == 0) {
            const char* header_sample_count =
                hala_bio_metadata_get_impl(batch->metadata, batch->metadata_count, "alignment_sample_count");
            if (header_sample_count && header_sample_count[0] != '\0') {
                char* end = NULL;
                long parsed = strtol(header_sample_count, &end, 10);
                if (end && *end == '\0' && parsed > 0L) {
                    sample_count = (parsed > 2147483647L) ? 2147483647 : (int32_t)parsed;
                }
            }
        }
    }
    if (batch->asset_id[0] == '\0') {
        hala_bio_fill_workflow_asset_id(
            batch->asset_id,
            sizeof(batch->asset_id),
            batch->source_uri,
            "sequence_batch");
    }
    hala_bio_fill_default_version(batch->asset_version, sizeof(batch->asset_version), NULL);
    status = hala_bio_metadata_set_impl(batch->metadata, &batch->metadata_count, HALA_BIO_METADATA_MAX, "input_format", hala_bio_format_name(batch->source_format));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(batch->metadata, &batch->metadata_count, HALA_BIO_METADATA_MAX, "source_uri", batch->source_uri);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(batch->metadata, &batch->metadata_count, HALA_BIO_METADATA_MAX, "record_count", batch->record_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(batch->metadata, &batch->metadata_count, HALA_BIO_METADATA_MAX, "sample_count", sample_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i64_impl(batch->metadata, &batch->metadata_count, HALA_BIO_METADATA_MAX, "total_bases", total_bases);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(batch->metadata, &batch->metadata_count, HALA_BIO_METADATA_MAX, "ambiguous_bases", ambiguous_bases);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(batch->metadata, &batch->metadata_count, HALA_BIO_METADATA_MAX, "quality_offset", batch->quality_offset);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(
        batch->metadata,
        &batch->metadata_count,
        HALA_BIO_METADATA_MAX,
        "dominant_molecule",
        hala_bio_molecule_name(hala_bio_dominant_molecule_counts(dna_count, rna_count, protein_count)));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_double_impl(
        batch->metadata,
        &batch->metadata_count,
        HALA_BIO_METADATA_MAX,
        "gc_fraction",
        (atugc_bases > 0U) ? ((double)gc_bases / (double)atugc_bases) : 0.0);
    if (status != HALA_OK) {
        return status;
    }
    return hala_bio_metadata_set_double_impl(
        batch->metadata,
        &batch->metadata_count,
        HALA_BIO_METADATA_MAX,
        "mean_quality",
        (q_count > 0U) ? ((double)q_sum / (double)q_count) : 0.0);
}

static hala_status_t hala_bio_qc_report_refresh_metadata(
    hala_bio_qc_report_t* report,
    const hala_bio_sequence_batch_t* batch)
{
    hala_status_t status;

    if (!report) {
        return HALA_ERR_INVALID_ARG;
    }
    if (report->asset_id[0] == '\0') {
        hala_bio_fill_workflow_asset_id(
            report->asset_id,
            sizeof(report->asset_id),
            batch ? batch->source_uri : NULL,
            "qc_report");
    }
    if (report->asset_id[0] == '\0') {
        hala_bio_fill_child_asset_id(
            report->asset_id,
            sizeof(report->asset_id),
            report->source_asset_id,
            batch ? batch->source_uri : NULL,
            "qc_report");
    }
    hala_bio_fill_default_version(report->asset_version, sizeof(report->asset_version), report->source_asset_version);
    status = hala_bio_metadata_set_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "workflow_lane", "quality_control_and_preprocessing");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "source_format", hala_bio_format_name(report->source_format));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "dominant_molecule", hala_bio_molecule_name(report->dominant_molecule));
    if (status != HALA_OK) {
        return status;
    }
    if (batch) {
        status = hala_bio_metadata_set_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "source_uri", batch->source_uri);
        if (status != HALA_OK) {
            return status;
        }
    }
    status = hala_bio_metadata_set_i32_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "total_records", report->total_records);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i64_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "total_bases", report->total_bases);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i64_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "min_length", report->min_length);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i64_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "max_length", report->max_length);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_double_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "mean_length", report->mean_length);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_double_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "gc_fraction", report->gc_fraction);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_double_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "mean_quality", report->mean_quality);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "q20_bases", report->q20_bases);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "q30_bases", report->q30_bases);
    if (status != HALA_OK) {
        return status;
    }
    return hala_bio_metadata_set_u64_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, "ambiguous_bases", report->ambiguous_bases);
}

static hala_status_t hala_bio_index_repository_refresh_metadata(
    hala_bio_index_repository_t* repository,
    const hala_bio_sequence_batch_t* batch,
    uint64_t skipped_kmers)
{
    hala_status_t status;

    if (!repository) {
        return HALA_ERR_INVALID_ARG;
    }
    if (repository->asset_id[0] == '\0' && batch) {
        hala_bio_fill_foundation_asset_id(
            repository->asset_id,
            sizeof(repository->asset_id),
            batch->source_uri,
            "sequence_index_repository");
    }
    if (repository->asset_id[0] == '\0') {
        hala_bio_fill_child_asset_id(
            repository->asset_id,
            sizeof(repository->asset_id),
            repository->source_asset_id,
            batch ? batch->source_uri : NULL,
            "sequence_index_repository");
    }
    hala_bio_fill_default_version(repository->asset_version, sizeof(repository->asset_version), repository->source_asset_version);
    status = hala_bio_metadata_set_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "workflow_lane", "quality_control_and_preprocessing");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "molecule", hala_bio_molecule_name(repository->molecule));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "kmer_length", repository->kmer_length);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "sequence_count", repository->sequence_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "slot_count", repository->slot_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "bucket_count", repository->bucket_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "hit_count", repository->hit_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i64_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "total_bases", repository->total_bases);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "total_kmers", repository->total_kmers);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "distinct_kmers", repository->distinct_kmers);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "skipped_kmers", skipped_kmers);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i64_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "built_at_us", repository->built_at_us);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "build_trace", repository->build_trace);
    if (status != HALA_OK) {
        return status;
    }
    if (batch) {
        status = hala_bio_metadata_set_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "source_format", hala_bio_format_name(batch->source_format));
        if (status != HALA_OK) {
            return status;
        }
        return hala_bio_metadata_set_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, "source_uri", batch->source_uri);
    }
    return HALA_OK;
}

static hala_status_t hala_bio_index_repository_complete_failed_build(
    hala_bio_index_repository_t* repository,
    const hala_bio_sequence_batch_t* batch,
    uint64_t skipped_kmers,
    hala_status_t failure_status,
    const char* diagnostic_tag,
    const char* diagnostic_message)
{
    hala_status_t diagnostic_status;
    hala_status_t metadata_status;

    if (!repository) {
        return HALA_ERR_INVALID_ARG;
    }
    if (repository->built_at_us == 0) {
        repository->built_at_us = hala_time_now_us();
    }
    if (repository->build_trace[0] == '\0') {
        hala_bio_copy_text(repository->build_trace, sizeof(repository->build_trace), "kmer-build-v1");
    }
    diagnostic_status = hala_bio_index_repository_add_diagnostic(
        repository,
        failure_status,
        diagnostic_tag,
        diagnostic_message);
    metadata_status = hala_bio_index_repository_refresh_metadata(repository, batch, skipped_kmers);
    if (diagnostic_status != HALA_OK) {
        return diagnostic_status;
    }
    if (metadata_status != HALA_OK) {
        return metadata_status;
    }
    return failure_status;
}

static hala_status_t hala_bio_variant_result_package_refresh_metadata(hala_bio_variant_result_package_t* package_info) {
    hala_status_t status;

    if (!package_info) {
        return HALA_ERR_INVALID_ARG;
    }
    if (package_info->asset_id[0] == '\0') {
        hala_bio_fill_child_asset_id(
            package_info->asset_id,
            sizeof(package_info->asset_id),
            NULL,
            package_info->package_name,
            "variant_result_package");
    }
    hala_bio_fill_default_version(package_info->asset_version, sizeof(package_info->asset_version), NULL);
    status = hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, "calling_pipeline", "hala_manual_schema");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, "filter_profile", "unspecified");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, "sample_scope", "project");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(
        package_info->metadata,
        &package_info->metadata_count,
        HALA_BIO_METADATA_MAX,
        "reference_build",
        (package_info->reference_name[0] != '\0') ? package_info->reference_name : "unspecified");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, "source_format", hala_bio_format_name(package_info->source_format));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, "schema_version", package_info->schema_version);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, "unit_name", package_info->unit_name);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, "encoding_name", package_info->encoding_name);
    if (status != HALA_OK) {
        return status;
    }
    return hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, "precision_name", package_info->precision_name);
}

HALA_EXPORT hala_bio_sample_metadata_directory_t* hala_bio_sample_metadata_directory_create(void) {
    return (hala_bio_sample_metadata_directory_t*)hala_calloc(1U, sizeof(hala_bio_sample_metadata_directory_t));
}

HALA_EXPORT void hala_bio_sample_metadata_directory_destroy(hala_bio_sample_metadata_directory_t* directory) {
    if (!directory) {
        return;
    }
    if (directory->records) {
        hala_free(directory->records);
    }
    hala_free(directory);
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_set_asset(
    hala_bio_sample_metadata_directory_t* directory,
    const char* asset_id,
    const char* asset_version,
    const char* workspace_path)
{
    if (!directory) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_text(directory->asset_id, sizeof(directory->asset_id), asset_id);
    hala_bio_copy_text(directory->asset_version, sizeof(directory->asset_version), asset_version);
    hala_bio_copy_text(directory->workspace_path, sizeof(directory->workspace_path), workspace_path);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_add_record(
    hala_bio_sample_metadata_directory_t* directory,
    const hala_bio_sample_metadata_record_t* record)
{
    hala_status_t status;
    int32_t i;

    if (!directory || !record || record->sample_id[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < directory->record_count; ++i) {
        if (strcmp(directory->records[i].sample_id, record->sample_id) == 0) {
            directory->records[i] = *record;
            return HALA_OK;
        }
    }
    status = hala_bio_reserve_array(
        (void**)&directory->records,
        sizeof(*directory->records),
        &directory->record_capacity,
        directory->record_count,
        directory->record_count + 1);
    if (status != HALA_OK) {
        return status;
    }
    directory->records[directory->record_count] = *record;
    ++directory->record_count;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_set_entry(
    hala_bio_sample_metadata_directory_t* directory,
    const char* sample_id,
    const char* key,
    const char* value)
{
    int32_t i;

    if (!directory || !sample_id) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < directory->record_count; ++i) {
        if (strcmp(directory->records[i].sample_id, sample_id) == 0) {
            return hala_bio_metadata_set_impl(
                directory->records[i].entries,
                &directory->records[i].entry_count,
                HALA_BIO_SAMPLE_ENTRY_MAX,
                key,
                value);
        }
    }
    return HALA_ERR_INDEX;
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_add_diagnostic(
    hala_bio_sample_metadata_directory_t* directory,
    hala_status_t status,
    const char* tag,
    const char* message)
{
    if (!directory) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_diag_add_impl(directory->diagnostics, &directory->diagnostic_count, HALA_BIO_DIAGNOSTIC_MAX, status, tag, message);
}

HALA_EXPORT const hala_bio_sample_metadata_record_t* hala_bio_sample_metadata_directory_find(
    const hala_bio_sample_metadata_directory_t* directory,
    const char* sample_id)
{
    int32_t i;

    if (!directory || !sample_id) {
        return NULL;
    }
    for (i = 0; i < directory->record_count; ++i) {
        if (strcmp(directory->records[i].sample_id, sample_id) == 0) {
            return &directory->records[i];
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_sample_metadata_directory_record_count(
    const hala_bio_sample_metadata_directory_t* directory)
{
    return directory ? directory->record_count : 0;
}

HALA_EXPORT const hala_bio_sample_metadata_record_t* hala_bio_sample_metadata_directory_record_get(
    const hala_bio_sample_metadata_directory_t* directory,
    int32_t index)
{
    if (!directory || !directory->records || index < 0 || index >= directory->record_count) {
        return NULL;
    }
    return &directory->records[index];
}

HALA_EXPORT int32_t hala_bio_sample_metadata_record_entry_count(
    const hala_bio_sample_metadata_record_t* record)
{
    return record ? record->entry_count : 0;
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_sample_metadata_record_entry_get(
    const hala_bio_sample_metadata_record_t* record,
    int32_t index)
{
    if (!record) {
        return NULL;
    }
    return hala_bio_metadata_entry_get_impl(record->entries, record->entry_count, index);
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_sample_metadata_record_entry_find(
    const hala_bio_sample_metadata_record_t* record,
    const char* key)
{
    if (!record) {
        return NULL;
    }
    return hala_bio_metadata_entry_find_impl(record->entries, record->entry_count, key);
}

HALA_EXPORT int32_t hala_bio_sample_metadata_directory_diagnostic_count(
    const hala_bio_sample_metadata_directory_t* directory)
{
    return directory ? directory->diagnostic_count : 0;
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_sample_metadata_directory_diagnostic_get(
    const hala_bio_sample_metadata_directory_t* directory,
    int32_t index)
{
    if (!directory) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_get_impl(directory->diagnostics, directory->diagnostic_count, index);
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_sample_metadata_directory_diagnostic_find(
    const hala_bio_sample_metadata_directory_t* directory,
    const char* tag)
{
    if (!directory) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_find_impl(directory->diagnostics, directory->diagnostic_count, tag);
}

static hala_status_t hala_bio_sequence_batch_build_header_only_sample_metadata_directory(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_sample_metadata_directory_t* directory)
{
    const char* header_mode;
    const char* sample_manifest;
    const char* primary_sample;
    const char* file_id;
    const char* source_format;
    const char* platform_name;
    int32_t built_records = 0;
    hala_status_t status = HALA_OK;

    if (!batch || !directory) {
        return HALA_ERR_INVALID_ARG;
    }
    header_mode = hala_bio_metadata_get_impl(batch->metadata, batch->metadata_count, "alignment_header_mode");
    if (!header_mode || strcmp(header_mode, "header_only") != 0) {
        return HALA_ERR_STATE;
    }
    sample_manifest = hala_bio_metadata_get_impl(batch->metadata, batch->metadata_count, "alignment_sample_manifest");
    primary_sample = hala_bio_metadata_get_impl(batch->metadata, batch->metadata_count, "alignment_primary_sample");
    file_id = hala_bio_metadata_get_impl(batch->metadata, batch->metadata_count, "alignment_file_id");
    source_format = hala_bio_format_name(batch->source_format);
    platform_name = hala_bio_metadata_get_impl(batch->metadata, batch->metadata_count, "alignment_header_format");
    if ((!sample_manifest || sample_manifest[0] == '\0') &&
        (!primary_sample || primary_sample[0] == '\0')) {
        return HALA_ERR_STATE;
    }
    if (sample_manifest && sample_manifest[0] != '\0') {
        char manifest_copy[HALA_BIO_TEXT_MAX];
        char* cursor;

        hala_bio_copy_text(manifest_copy, sizeof(manifest_copy), sample_manifest);
        cursor = manifest_copy;
        while (cursor && cursor[0] != '\0') {
            char* next = strchr(cursor, ',');
            hala_bio_sample_metadata_record_t* sample_record = NULL;
            size_t token_len;

            if (next) {
                *next = '\0';
            }
            while (cursor[0] != '\0' && hala_bio_is_space_char(cursor[0])) {
                ++cursor;
            }
            token_len = strlen(cursor);
            while (token_len > 0U && hala_bio_is_space_char(cursor[token_len - 1U])) {
                cursor[token_len - 1U] = '\0';
                --token_len;
            }
            if (cursor[0] != '\0') {
                status = hala_bio_sample_metadata_directory_get_or_add_record(
                    directory,
                    cursor,
                    &sample_record);
                if (status != HALA_OK) {
                    return status;
                }
                if (sample_record->subject_id[0] == '\0') {
                    hala_bio_copy_text(sample_record->subject_id, sizeof(sample_record->subject_id), cursor);
                }
                if (sample_record->specimen_id[0] == '\0') {
                    hala_bio_copy_text(sample_record->specimen_id, sizeof(sample_record->specimen_id), cursor);
                }
                if (sample_record->library_id[0] == '\0') {
                    hala_bio_copy_text(
                        sample_record->library_id,
                        sizeof(sample_record->library_id),
                        (file_id && file_id[0] != '\0') ? file_id : "alignment_header");
                }
                if (sample_record->assay_name[0] == '\0') {
                    hala_bio_copy_text(
                        sample_record->assay_name,
                        sizeof(sample_record->assay_name),
                        "alignment_header_bridge");
                }
                if (sample_record->platform_name[0] == '\0') {
                    hala_bio_copy_text(
                        sample_record->platform_name,
                        sizeof(sample_record->platform_name),
                        (platform_name && platform_name[0] != '\0') ? platform_name : source_format);
                }
                if (sample_record->run_id[0] == '\0') {
                    hala_bio_copy_text(
                        sample_record->run_id,
                        sizeof(sample_record->run_id),
                        (file_id && file_id[0] != '\0') ? file_id : "header_only");
                }
                if (sample_record->source_uri[0] == '\0') {
                    hala_bio_copy_text(sample_record->source_uri, sizeof(sample_record->source_uri), batch->source_uri);
                }
                status = hala_bio_metadata_set_impl(
                    sample_record->entries,
                    &sample_record->entry_count,
                    HALA_BIO_SAMPLE_ENTRY_MAX,
                    "example_record_id",
                    cursor);
                if (status != HALA_OK) {
                    return status;
                }
                status = hala_bio_metadata_set_i32_impl(
                    sample_record->entries,
                    &sample_record->entry_count,
                    HALA_BIO_SAMPLE_ENTRY_MAX,
                    "record_count",
                    0);
                if (status != HALA_OK) {
                    return status;
                }
                status = hala_bio_metadata_set_i64_impl(
                    sample_record->entries,
                    &sample_record->entry_count,
                    HALA_BIO_SAMPLE_ENTRY_MAX,
                    "total_bases",
                    0);
                if (status != HALA_OK) {
                    return status;
                }
                status = hala_bio_metadata_set_u64_impl(
                    sample_record->entries,
                    &sample_record->entry_count,
                    HALA_BIO_SAMPLE_ENTRY_MAX,
                    "ambiguous_bases",
                    0U);
                if (status != HALA_OK) {
                    return status;
                }
                status = hala_bio_metadata_set_impl(
                    sample_record->entries,
                    &sample_record->entry_count,
                    HALA_BIO_SAMPLE_ENTRY_MAX,
                    "source_format",
                    source_format);
                if (status != HALA_OK) {
                    return status;
                }
                status = hala_bio_metadata_set_impl(
                    sample_record->entries,
                    &sample_record->entry_count,
                    HALA_BIO_SAMPLE_ENTRY_MAX,
                    "molecule_scope",
                    hala_bio_molecule_name(HALA_BIO_MOLECULE_UNKNOWN));
                if (status != HALA_OK) {
                    return status;
                }
                status = hala_bio_metadata_set_impl(
                    sample_record->entries,
                    &sample_record->entry_count,
                    HALA_BIO_SAMPLE_ENTRY_MAX,
                    "workflow_lane",
                    "sequence_and_omics_data_ingress");
                if (status != HALA_OK) {
                    return status;
                }
                status = hala_bio_metadata_set_impl(
                    sample_record->entries,
                    &sample_record->entry_count,
                    HALA_BIO_SAMPLE_ENTRY_MAX,
                    "sequence_payload_state",
                    "header_only");
                if (status != HALA_OK) {
                    return status;
                }
                ++built_records;
            }
            cursor = next ? (next + 1) : NULL;
        }
    } else if (primary_sample && primary_sample[0] != '\0') {
        hala_bio_sample_metadata_record_t* sample_record = NULL;

        status = hala_bio_sample_metadata_directory_get_or_add_record(
            directory,
            primary_sample,
            &sample_record);
        if (status != HALA_OK) {
            return status;
        }
        if (sample_record->subject_id[0] == '\0') {
            hala_bio_copy_text(sample_record->subject_id, sizeof(sample_record->subject_id), primary_sample);
        }
        if (sample_record->specimen_id[0] == '\0') {
            hala_bio_copy_text(sample_record->specimen_id, sizeof(sample_record->specimen_id), primary_sample);
        }
        if (sample_record->library_id[0] == '\0') {
            hala_bio_copy_text(
                sample_record->library_id,
                sizeof(sample_record->library_id),
                (file_id && file_id[0] != '\0') ? file_id : "alignment_header");
        }
        if (sample_record->assay_name[0] == '\0') {
            hala_bio_copy_text(
                sample_record->assay_name,
                sizeof(sample_record->assay_name),
                "alignment_header_bridge");
        }
        if (sample_record->platform_name[0] == '\0') {
            hala_bio_copy_text(
                sample_record->platform_name,
                sizeof(sample_record->platform_name),
                (platform_name && platform_name[0] != '\0') ? platform_name : source_format);
        }
        if (sample_record->run_id[0] == '\0') {
            hala_bio_copy_text(
                sample_record->run_id,
                sizeof(sample_record->run_id),
                (file_id && file_id[0] != '\0') ? file_id : "header_only");
        }
        if (sample_record->source_uri[0] == '\0') {
            hala_bio_copy_text(sample_record->source_uri, sizeof(sample_record->source_uri), batch->source_uri);
        }
        status = hala_bio_metadata_set_impl(
            sample_record->entries,
            &sample_record->entry_count,
            HALA_BIO_SAMPLE_ENTRY_MAX,
            "example_record_id",
            primary_sample);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_i32_impl(
            sample_record->entries,
            &sample_record->entry_count,
            HALA_BIO_SAMPLE_ENTRY_MAX,
            "record_count",
            0);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_i64_impl(
            sample_record->entries,
            &sample_record->entry_count,
            HALA_BIO_SAMPLE_ENTRY_MAX,
            "total_bases",
            0);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_u64_impl(
            sample_record->entries,
            &sample_record->entry_count,
            HALA_BIO_SAMPLE_ENTRY_MAX,
            "ambiguous_bases",
            0U);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_impl(
            sample_record->entries,
            &sample_record->entry_count,
            HALA_BIO_SAMPLE_ENTRY_MAX,
            "source_format",
            source_format);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_impl(
            sample_record->entries,
            &sample_record->entry_count,
            HALA_BIO_SAMPLE_ENTRY_MAX,
            "molecule_scope",
            hala_bio_molecule_name(HALA_BIO_MOLECULE_UNKNOWN));
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_impl(
            sample_record->entries,
            &sample_record->entry_count,
            HALA_BIO_SAMPLE_ENTRY_MAX,
            "workflow_lane",
            "sequence_and_omics_data_ingress");
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_impl(
            sample_record->entries,
            &sample_record->entry_count,
            HALA_BIO_SAMPLE_ENTRY_MAX,
            "sequence_payload_state",
            "header_only");
        if (status != HALA_OK) {
            return status;
        }
        ++built_records;
    }
    if (built_records <= 0) {
        return HALA_ERR_STATE;
    }
    return hala_bio_sample_metadata_directory_add_diagnostic(
        directory,
        HALA_OK,
        "sample_metadata.alignment_header_only",
        "sample metadata directory was materialized from alignment header metadata without sequence payloads");
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_build_sample_metadata_directory(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_sample_metadata_directory_t* directory)
{
    char saved_asset_id[HALA_BIO_ID_MAX];
    char saved_asset_version[HALA_BIO_VERSION_MAX];
    char saved_workspace_path[HALA_BIO_PATH_MAX];
    bool foundation_workspace_path = false;
    int32_t i;
    hala_status_t status;

    if (!batch || !directory) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_text(saved_asset_id, sizeof(saved_asset_id), directory->asset_id);
    hala_bio_copy_text(saved_asset_version, sizeof(saved_asset_version), directory->asset_version);
    hala_bio_copy_text(saved_workspace_path, sizeof(saved_workspace_path), directory->workspace_path);
    hala_bio_sample_metadata_directory_clear_impl(directory);
    hala_bio_copy_text(directory->asset_id, sizeof(directory->asset_id), saved_asset_id);
    hala_bio_copy_text(directory->asset_version, sizeof(directory->asset_version), saved_asset_version);
    hala_bio_copy_text(directory->workspace_path, sizeof(directory->workspace_path), saved_workspace_path);
    if (directory->asset_id[0] == '\0') {
        hala_bio_fill_foundation_asset_id(
            directory->asset_id,
            sizeof(directory->asset_id),
            batch->source_uri,
            "sample_metadata_directory");
    }
    if (directory->asset_id[0] == '\0') {
        hala_bio_fill_child_asset_id(
            directory->asset_id,
            sizeof(directory->asset_id),
            batch->asset_id,
            batch->source_uri,
            "sample_metadata_directory");
    }
    hala_bio_fill_default_version(directory->asset_version, sizeof(directory->asset_version), batch->asset_version);
    if (directory->workspace_path[0] == '\0') {
        foundation_workspace_path = hala_bio_fill_foundation_workspace_path(
            directory->workspace_path,
            sizeof(directory->workspace_path),
            batch->source_uri);
        if (!foundation_workspace_path) {
            hala_bio_copy_text(
                directory->workspace_path,
                sizeof(directory->workspace_path),
                batch->source_uri);
        }
    } else if (strncmp(
                   directory->workspace_path,
                   "project://bio_sequence_foundation/",
                   strlen("project://bio_sequence_foundation/")) == 0) {
        foundation_workspace_path = true;
    }
    if (batch->record_count <= 0) {
        return hala_bio_sequence_batch_build_header_only_sample_metadata_directory(batch, directory);
    }
    for (i = 0; i < batch->record_count; ++i) {
        const hala_bio_sequence_record_t* record = &batch->records[i];
        hala_bio_sample_metadata_record_t* sample_record = NULL;
        char sample_id[HALA_BIO_ID_MAX];
        char subject_id[HALA_BIO_ID_MAX];
        char specimen_id[HALA_BIO_ID_MAX];
        char library_id[HALA_BIO_ID_MAX];
        char assay_name[HALA_BIO_TEXT_MAX];
        char platform_name[HALA_BIO_TEXT_MAX];
        char run_id[HALA_BIO_ID_MAX];
        static const char* subject_tokens[] = { "subject=", "subject:", "patient=", "patient:" };
        static const char* specimen_tokens[] = { "specimen=", "specimen:", "biospecimen=", "biospecimen:" };
        static const char* library_tokens[] = { "library=", "library:", "lib=", "lib:", "lane=", "lane:" };
        static const char* assay_tokens[] = { "assay=", "assay:", "workflow=", "workflow:" };
        static const char* platform_tokens[] = { "platform=", "platform:", "instrument=", "instrument:" };
        static const char* run_tokens[] = { "run=", "run:", "flowcell=", "flowcell:" };

        hala_bio_resolve_record_sample_id(record, sample_id, sizeof(sample_id));
        status = hala_bio_sample_metadata_directory_get_or_add_record(directory, sample_id, &sample_record);
        if (status != HALA_OK) {
            return status;
        }
        hala_bio_extract_header_value(record->description, subject_tokens, sizeof(subject_tokens) / sizeof(subject_tokens[0]), subject_id, sizeof(subject_id));
        hala_bio_extract_header_value(record->description, specimen_tokens, sizeof(specimen_tokens) / sizeof(specimen_tokens[0]), specimen_id, sizeof(specimen_id));
        hala_bio_extract_header_value(record->description, library_tokens, sizeof(library_tokens) / sizeof(library_tokens[0]), library_id, sizeof(library_id));
        hala_bio_extract_header_value(record->description, assay_tokens, sizeof(assay_tokens) / sizeof(assay_tokens[0]), assay_name, sizeof(assay_name));
        hala_bio_extract_header_value(record->description, platform_tokens, sizeof(platform_tokens) / sizeof(platform_tokens[0]), platform_name, sizeof(platform_name));
        hala_bio_extract_header_value(record->description, run_tokens, sizeof(run_tokens) / sizeof(run_tokens[0]), run_id, sizeof(run_id));
        if (sample_record->subject_id[0] == '\0') {
            hala_bio_copy_text(sample_record->subject_id, sizeof(sample_record->subject_id), (subject_id[0] != '\0') ? subject_id : sample_id);
        }
        if (sample_record->specimen_id[0] == '\0') {
            hala_bio_copy_text(sample_record->specimen_id, sizeof(sample_record->specimen_id), (specimen_id[0] != '\0') ? specimen_id : sample_id);
        }
        if (sample_record->library_id[0] == '\0') {
            hala_bio_copy_text(sample_record->library_id, sizeof(sample_record->library_id), library_id);
        }
        if (sample_record->assay_name[0] == '\0') {
            hala_bio_copy_text(
                sample_record->assay_name,
                sizeof(sample_record->assay_name),
                (assay_name[0] != '\0') ? assay_name : hala_bio_molecule_name(record->molecule));
        }
        if (sample_record->platform_name[0] == '\0') {
            hala_bio_copy_text(
                sample_record->platform_name,
                sizeof(sample_record->platform_name),
                (platform_name[0] != '\0') ? platform_name : hala_bio_format_name(batch->source_format));
        }
        if (sample_record->run_id[0] == '\0') {
            hala_bio_copy_text(sample_record->run_id, sizeof(sample_record->run_id), run_id);
        }
        if (sample_record->source_uri[0] == '\0') {
            hala_bio_copy_text(
                sample_record->source_uri,
                sizeof(sample_record->source_uri),
                (batch->source_uri[0] != '\0') ? batch->source_uri : record->source_name);
        }
        if (!hala_bio_metadata_get_impl(sample_record->entries, sample_record->entry_count, "example_record_id")) {
            status = hala_bio_metadata_set_impl(sample_record->entries, &sample_record->entry_count, HALA_BIO_SAMPLE_ENTRY_MAX, "example_record_id", record->record_id);
            if (status != HALA_OK) {
                return status;
            }
        }
    }
    for (i = 0; i < directory->record_count; ++i) {
        hala_bio_sample_metadata_record_t* sample_record = &directory->records[i];
        int32_t j;
        int32_t record_count = 0;
        int32_t dna_count = 0;
        int32_t rna_count = 0;
        int32_t protein_count = 0;
        int64_t total_bases = 0;
        uint64_t ambiguous_bases = 0U;
        hala_bio_molecule_t dominant_molecule;
        char sample_scope[HALA_BIO_TEXT_MAX];

        for (j = 0; j < batch->record_count; ++j) {
            char sample_id[HALA_BIO_ID_MAX];
            const hala_bio_sequence_record_t* record = &batch->records[j];

            hala_bio_resolve_record_sample_id(record, sample_id, sizeof(sample_id));
            if (strcmp(sample_id, sample_record->sample_id) != 0) {
                continue;
            }
            ++record_count;
            total_bases += (int64_t)record->length;
            ambiguous_bases += record->ambiguous_bases;
            if (record->molecule == HALA_BIO_MOLECULE_DNA) {
                ++dna_count;
            } else if (record->molecule == HALA_BIO_MOLECULE_RNA) {
                ++rna_count;
            } else if (record->molecule == HALA_BIO_MOLECULE_PROTEIN) {
                ++protein_count;
            }
        }
        dominant_molecule = hala_bio_dominant_molecule_counts(dna_count, rna_count, protein_count);
        if ((dna_count > 0 && (rna_count > 0 || protein_count > 0)) ||
            (rna_count > 0 && protein_count > 0)) {
            hala_bio_copy_text(sample_scope, sizeof(sample_scope), "mixed");
        } else {
            hala_bio_copy_text(sample_scope, sizeof(sample_scope), hala_bio_molecule_name(dominant_molecule));
        }
        status = hala_bio_metadata_set_i32_impl(sample_record->entries, &sample_record->entry_count, HALA_BIO_SAMPLE_ENTRY_MAX, "record_count", record_count);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_i64_impl(sample_record->entries, &sample_record->entry_count, HALA_BIO_SAMPLE_ENTRY_MAX, "total_bases", total_bases);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_u64_impl(sample_record->entries, &sample_record->entry_count, HALA_BIO_SAMPLE_ENTRY_MAX, "ambiguous_bases", ambiguous_bases);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_impl(sample_record->entries, &sample_record->entry_count, HALA_BIO_SAMPLE_ENTRY_MAX, "source_format", hala_bio_format_name(batch->source_format));
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_impl(sample_record->entries, &sample_record->entry_count, HALA_BIO_SAMPLE_ENTRY_MAX, "molecule_scope", sample_scope);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_bio_metadata_set_impl(sample_record->entries, &sample_record->entry_count, HALA_BIO_SAMPLE_ENTRY_MAX, "workflow_lane", "sequence_and_omics_data_ingress");
        if (status != HALA_OK) {
            return status;
        }
    }
    if (foundation_workspace_path) {
        status = hala_bio_sample_metadata_directory_add_diagnostic(
            directory,
            HALA_OK,
            "sample_metadata.archive.ready",
            "sample metadata directory is archived as a formal workspace asset");
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_write_memory(
    const hala_bio_sample_metadata_directory_t* directory,
    char** out_data,
    size_t* out_len)
{
    hala_bio_text_builder_t builder = { 0 };
    hala_status_t status;
    int32_t i;

    if (!directory || !out_data || !out_len) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    *out_len = 0U;
    status = hala_bio_builder_append_fmt(
        &builder,
        "%s\n@asset_id\t%s\n@asset_version\t%s\n@workspace_path\t%s\n",
        HALA_BIO_SAMPLE_META_MAGIC,
        directory->asset_id,
        directory->asset_version,
        directory->workspace_path);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    status = hala_bio_append_diagnostic_lines(&builder, directory->diagnostics, directory->diagnostic_count);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    for (i = 0; i < directory->record_count; ++i) {
        const hala_bio_sample_metadata_record_t* record = &directory->records[i];
        int32_t j;

        status = hala_bio_builder_append_fmt(
            &builder,
            "@record\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n",
            record->sample_id,
            record->subject_id,
            record->specimen_id,
            record->library_id,
            record->assay_name,
            record->platform_name,
            record->run_id,
            record->source_uri);
        if (status != HALA_OK) {
            hala_bio_builder_free(&builder);
            return status;
        }
        for (j = 0; j < record->entry_count; ++j) {
            status = hala_bio_builder_append_fmt(
                &builder,
                "@entry\t%s\t%s\t%s\n",
                record->sample_id,
                record->entries[j].key,
                record->entries[j].value);
            if (status != HALA_OK) {
                hala_bio_builder_free(&builder);
                return status;
            }
        }
    }
    *out_data = builder.data;
    *out_len = builder.size;
    builder.data = NULL;
    builder.size = 0U;
    builder.capacity = 0U;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_write_file(
    const hala_bio_sample_metadata_directory_t* directory,
    const char* path)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status = hala_bio_sample_metadata_directory_write_memory(directory, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_write_text_file(path, data, len);
    hala_free(data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_read_memory(
    hala_bio_sample_metadata_directory_t* directory,
    const void* data,
    size_t len,
    const char* source_name)
{
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;
    bool saw_magic = false;
    hala_status_t status = HALA_OK;

    if (!directory || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_sample_metadata_directory_clear_impl(directory);
    while (hala_bio_next_line((const char*)data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        const char* fields[16];
        size_t field_lens[16];
        int32_t field_count = 0;

        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U) {
            continue;
        }
        if (!saw_magic) {
            if (!hala_bio_span_equals(ptr, line_len, HALA_BIO_SAMPLE_META_MAGIC)) {
                status = HALA_ERR_FORMAT;
                break;
            }
            saw_magic = true;
            continue;
        }
        status = hala_bio_split_tabs(ptr, line_len, fields, field_lens, 16, &field_count);
        if (status != HALA_OK || field_count < 2) {
            status = HALA_ERR_FORMAT;
            break;
        }
        if (hala_bio_span_equals(fields[0], field_lens[0], "@asset_id")) {
            hala_bio_copy_span(directory->asset_id, sizeof(directory->asset_id), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@asset_version")) {
            hala_bio_copy_span(directory->asset_version, sizeof(directory->asset_version), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@workspace_path")) {
            hala_bio_copy_span(directory->workspace_path, sizeof(directory->workspace_path), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@record")) {
            hala_bio_sample_metadata_record_t* record = NULL;
            if (field_count != 9) {
                status = HALA_ERR_FORMAT;
                break;
            }
            {
                char sample_id[HALA_BIO_ID_MAX];
                hala_bio_copy_span(sample_id, sizeof(sample_id), fields[1], field_lens[1]);
                status = hala_bio_sample_metadata_directory_get_or_add_record(directory, sample_id, &record);
            }
            if (status != HALA_OK) {
                break;
            }
            hala_bio_copy_span(record->subject_id, sizeof(record->subject_id), fields[2], field_lens[2]);
            hala_bio_copy_span(record->specimen_id, sizeof(record->specimen_id), fields[3], field_lens[3]);
            hala_bio_copy_span(record->library_id, sizeof(record->library_id), fields[4], field_lens[4]);
            hala_bio_copy_span(record->assay_name, sizeof(record->assay_name), fields[5], field_lens[5]);
            hala_bio_copy_span(record->platform_name, sizeof(record->platform_name), fields[6], field_lens[6]);
            hala_bio_copy_span(record->run_id, sizeof(record->run_id), fields[7], field_lens[7]);
            hala_bio_copy_span(record->source_uri, sizeof(record->source_uri), fields[8], field_lens[8]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@entry")) {
            hala_bio_sample_metadata_record_t* record = NULL;
            char sample_id[HALA_BIO_ID_MAX];
            char key[HALA_BIO_ID_MAX];
            char value[HALA_BIO_TEXT_MAX];
            if (field_count != 4) {
                status = HALA_ERR_FORMAT;
                break;
            }
            hala_bio_copy_span(sample_id, sizeof(sample_id), fields[1], field_lens[1]);
            hala_bio_copy_span(key, sizeof(key), fields[2], field_lens[2]);
            hala_bio_copy_span(value, sizeof(value), fields[3], field_lens[3]);
            status = hala_bio_sample_metadata_directory_get_or_add_record(directory, sample_id, &record);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_metadata_set_impl(record->entries, &record->entry_count, HALA_BIO_SAMPLE_ENTRY_MAX, key, value);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@diagnostic")) {
            int64_t timestamp_us = 0;
            int32_t parsed_status = 0;
            char tag[HALA_BIO_ID_MAX];
            char message[HALA_BIO_TEXT_MAX];
            if (field_count != 5) {
                status = HALA_ERR_FORMAT;
                break;
            }
            status = hala_bio_parse_i64_span(fields[1], field_lens[1], &timestamp_us);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_parse_i32_span(fields[2], field_lens[2], &parsed_status);
            if (status != HALA_OK) {
                break;
            }
            hala_bio_copy_span(tag, sizeof(tag), fields[3], field_lens[3]);
            hala_bio_copy_span(message, sizeof(message), fields[4], field_lens[4]);
            status = hala_bio_diag_add_full_impl(
                directory->diagnostics,
                &directory->diagnostic_count,
                HALA_BIO_DIAGNOSTIC_MAX,
                timestamp_us,
                (hala_status_t)parsed_status,
                tag,
                message);
            if (status != HALA_OK) {
                break;
            }
        } else {
            status = HALA_ERR_FORMAT;
            break;
        }
    }
    if (status != HALA_OK) {
        hala_bio_diag_add_impl(directory->diagnostics, &directory->diagnostic_count, HALA_BIO_DIAGNOSTIC_MAX, status, "sample_metadata.parse", "sample metadata directory parsing failed");
        return status;
    }
    if (!saw_magic) {
        return HALA_ERR_FORMAT;
    }
    if (directory->workspace_path[0] == '\0') {
        hala_bio_copy_text(directory->workspace_path, sizeof(directory->workspace_path), source_name);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_read_file(
    hala_bio_sample_metadata_directory_t* directory,
    const char* path)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;

    if (!directory || !path) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_read_text_file(path, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_sample_metadata_directory_read_memory(directory, data, len, path);
    hala_free(data);
    return status;
}

static hala_status_t hala_bio_append_sequence_chars(hala_bio_text_builder_t* builder, const char* ptr, size_t len) {
    size_t i;
    hala_status_t status;

    if (!builder || (!ptr && len > 0U)) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0U; i < len; ++i) {
        char c = ptr[i];
        if (hala_bio_is_space_char(c)) {
            continue;
        }
        c = hala_bio_ascii_upper(c);
        status = hala_bio_builder_append_char(builder, c);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_bio_append_quality_chars(hala_bio_text_builder_t* builder, const char* ptr, size_t len) {
    if (!builder || (!ptr && len > 0U)) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_builder_append_mem(builder, ptr, len);
}

static hala_status_t hala_bio_sequence_batch_append_record(
    hala_bio_sequence_batch_t* batch,
    const char* record_id,
    const char* description,
    const char* source_name,
    int64_t source_line,
    const char* sequence,
    const char* quality)
{
    hala_status_t status;
    hala_bio_sequence_record_t* record;
    size_t sequence_len;
    size_t quality_len = quality ? strlen(quality) : 0U;
    hala_bio_molecule_t hinted_molecule;
    hala_bio_molecule_t inferred_molecule;

    if (!batch || !record_id || !sequence) {
        return HALA_ERR_INVALID_ARG;
    }
    sequence_len = strlen(sequence);
    if (quality && quality_len != sequence_len) {
        return HALA_ERR_FORMAT;
    }
    status = hala_bio_reserve_array(
        (void**)&batch->records,
        sizeof(*batch->records),
        &batch->record_capacity,
        batch->record_count,
        batch->record_count + 1);
    if (status != HALA_OK) {
        return status;
    }
    record = &batch->records[batch->record_count];
    memset(record, 0, sizeof(*record));
    hala_bio_copy_text(record->record_id, sizeof(record->record_id), record_id);
    hala_bio_copy_text(record->description, sizeof(record->description), description);
    hala_bio_copy_text(record->source_name, sizeof(record->source_name), source_name);
    hala_bio_extract_sample_id(description, record->sample_id, sizeof(record->sample_id));
    record->source_line = source_line;
    record->ordinal = batch->record_count;
    record->length = sequence_len;
    record->quality_offset = batch->quality_offset;
    record->sequence = hala_bio_pool_dup(batch->pool, sequence, sequence_len);
    if (!record->sequence) {
        return HALA_ERR_ALLOC;
    }
    if (quality) {
        record->quality = hala_bio_pool_dup(batch->pool, quality, quality_len);
        if (!record->quality) {
            return HALA_ERR_ALLOC;
        }
    }
    hinted_molecule = hala_bio_molecule_hint_from_text(description);
    if (hinted_molecule == HALA_BIO_MOLECULE_UNKNOWN) {
        hinted_molecule = hala_bio_molecule_hint_from_source_name(source_name);
    }
    inferred_molecule = hala_bio_infer_molecule(record->sequence, record->length);
    record->molecule =
        (hinted_molecule != HALA_BIO_MOLECULE_UNKNOWN) ? hinted_molecule : inferred_molecule;
    if (hinted_molecule != HALA_BIO_MOLECULE_UNKNOWN &&
        inferred_molecule != HALA_BIO_MOLECULE_UNKNOWN &&
        hinted_molecule != inferred_molecule) {
        hala_bio_diag_add_impl(
            batch->diagnostics,
            &batch->diagnostic_count,
            HALA_BIO_DIAGNOSTIC_MAX,
            HALA_ERR_FORMAT,
            "molecule.hint_override",
            "molecule hint overrides sequence alphabet inference");
    }
    record->gc_fraction = hala_bio_compute_gc_fraction_for_molecule(record->sequence, record->length, record->molecule);
    record->mean_quality = hala_bio_compute_mean_quality(record->quality, record->length, record->quality_offset);
    record->ambiguous_bases = hala_bio_count_ambiguous(record->sequence, record->length, record->molecule);
    ++batch->record_count;
    return HALA_OK;
}

static hala_status_t hala_bio_parse_fasta(
    hala_bio_sequence_batch_t* batch,
    const char* data,
    size_t len,
    const char* source_name)
{
    hala_bio_text_builder_t seq = { 0 };
    hala_bio_line_view_t line;
    char record_id[HALA_BIO_ID_MAX];
    char description[HALA_BIO_DESC_MAX];
    size_t offset = 0U;
    int64_t line_no = 0;
    int64_t record_line = 0;
    bool have_header = false;
    hala_status_t status = HALA_OK;

    record_id[0] = '\0';
    description[0] = '\0';
    while (hala_bio_next_line(data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U || ptr[0] == '#' || ptr[0] == ';') {
            continue;
        }
        if (ptr[0] == '>') {
            if (have_header) {
                status = hala_bio_sequence_batch_append_record(batch, record_id, description, source_name, record_line, seq.data ? seq.data : "", NULL);
                if (status != HALA_OK) {
                    break;
                }
            }
            hala_bio_parse_header(ptr, line_len, '>', record_id, sizeof(record_id), description, sizeof(description));
            if (record_id[0] == '\0') {
                status = HALA_ERR_FORMAT;
                break;
            }
            hala_bio_builder_clear(&seq);
            have_header = true;
            record_line = line.line_no;
            continue;
        }
        if (!have_header) {
            status = HALA_ERR_FORMAT;
            break;
        }
        status = hala_bio_append_sequence_chars(&seq, ptr, line_len);
        if (status != HALA_OK) {
            break;
        }
    }
    if (status == HALA_OK) {
        if (!have_header) {
            status = HALA_ERR_FORMAT;
        } else {
            status = hala_bio_sequence_batch_append_record(batch, record_id, description, source_name, record_line, seq.data ? seq.data : "", NULL);
        }
    }
    hala_bio_builder_free(&seq);
    return status;
}

static hala_status_t hala_bio_parse_fastq(
    hala_bio_sequence_batch_t* batch,
    const char* data,
    size_t len,
    const char* source_name)
{
    hala_bio_text_builder_t seq = { 0 };
    hala_bio_text_builder_t qual = { 0 };
    hala_bio_line_view_t line;
    char record_id[HALA_BIO_ID_MAX];
    char description[HALA_BIO_DESC_MAX];
    size_t offset = 0U;
    int64_t line_no = 0;
    int64_t record_line = 0;
    int state = 0;
    hala_status_t status = HALA_OK;

    record_id[0] = '\0';
    description[0] = '\0';
    while (hala_bio_next_line(data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;

        if (state == 0) {
            hala_bio_trim_view(&ptr, &line_len);
            if (line_len == 0U) {
                continue;
            }
            if (ptr[0] != '@') {
                status = HALA_ERR_FORMAT;
                break;
            }
            hala_bio_parse_header(ptr, line_len, '@', record_id, sizeof(record_id), description, sizeof(description));
            hala_bio_builder_clear(&seq);
            hala_bio_builder_clear(&qual);
            record_line = line.line_no;
            state = 1;
            continue;
        }
        if (state == 1) {
            hala_bio_trim_view(&ptr, &line_len);
            if (line_len > 0U && ptr[0] == '+') {
                state = 2;
                continue;
            }
            status = hala_bio_append_sequence_chars(&seq, ptr, line_len);
            if (status != HALA_OK) {
                break;
            }
            continue;
        }
        status = hala_bio_append_quality_chars(&qual, ptr, line_len);
        if (status != HALA_OK) {
            break;
        }
        if (qual.size == seq.size) {
            status = hala_bio_sequence_batch_append_record(batch, record_id, description, source_name, record_line, seq.data ? seq.data : "", qual.data ? qual.data : "");
            if (status != HALA_OK) {
                break;
            }
            state = 0;
        } else if (qual.size > seq.size) {
            status = HALA_ERR_FORMAT;
            break;
        }
    }
    if (status == HALA_OK && state != 0) {
        status = HALA_ERR_FORMAT;
    }
    hala_bio_builder_free(&seq);
    hala_bio_builder_free(&qual);
    return status;
}

static hala_status_t hala_bio_parse_sam(
    hala_bio_sequence_batch_t* batch,
    const char* data,
    size_t len,
    const char* source_name)
{
    hala_bio_line_view_t line;
    hala_bio_text_builder_t seq = { 0 };
    hala_bio_text_builder_t qual = { 0 };
    hala_bio_sam_read_group_t* read_groups = NULL;
    int32_t read_group_count = 0;
    int32_t read_group_capacity = 0;
    size_t offset = 0U;
    int64_t line_no = 0;
    int32_t skipped_sequence_records = 0;
    hala_status_t status = HALA_OK;

    while (hala_bio_next_line(data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        const char* fields[32];
        size_t field_lens[32];
        int32_t field_count = 0;

        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U) {
            continue;
        }
        status = hala_bio_split_tabs(ptr, line_len, fields, field_lens, 32, &field_count);
        if (status != HALA_OK || field_count <= 0) {
            status = HALA_ERR_FORMAT;
            break;
        }
        if (ptr[0] == '@') {
            if (hala_bio_span_equals_nocase(fields[0], field_lens[0], "@RG")) {
                const char* group_id_ptr = NULL;
                size_t group_id_len = 0U;
                const char* sample_ptr = NULL;
                size_t sample_len = 0U;

                if (!hala_bio_find_prefixed_field(
                        fields,
                        field_lens,
                        1,
                        field_count,
                        "ID:",
                        &group_id_ptr,
                        &group_id_len)) {
                    continue;
                }
                (void)hala_bio_find_prefixed_field(
                    fields,
                    field_lens,
                    1,
                    field_count,
                    "SM:",
                    &sample_ptr,
                    &sample_len);
                status = hala_bio_sam_read_group_set(
                    &read_groups,
                    &read_group_count,
                    &read_group_capacity,
                    group_id_ptr,
                    group_id_len,
                    sample_ptr,
                    sample_len);
                if (status != HALA_OK) {
                    break;
                }
            }
            continue;
        }
        if (field_count < 11) {
            status = HALA_ERR_FORMAT;
            break;
        }
        {
            int32_t flag_value = 0;
            int32_t pos_value = 0;
            int32_t mapq_value = 0;
            const char* sample_ptr = NULL;
            size_t sample_len = 0U;
            const char* read_group_ptr = NULL;
            size_t read_group_len = 0U;
            char record_id[HALA_BIO_ID_MAX];
            char description[HALA_BIO_DESC_MAX];
            char sample_id[HALA_BIO_ID_MAX];
            char read_group_id[HALA_BIO_ID_MAX];
            char rname[HALA_BIO_TEXT_MAX];
            char pos_text[32];
            char mapq_text[32];
            char cigar[HALA_BIO_TEXT_MAX];
            char flag_text[32];
            const char* quality_text = NULL;

            status = hala_bio_parse_i32_span(fields[1], field_lens[1], &flag_value);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_parse_i32_span(fields[3], field_lens[3], &pos_value);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_parse_i32_span(fields[4], field_lens[4], &mapq_value);
            if (status != HALA_OK) {
                break;
            }
            if (field_lens[9] == 1U && fields[9][0] == '*') {
                ++skipped_sequence_records;
                continue;
            }
            hala_bio_builder_clear(&seq);
            hala_bio_builder_clear(&qual);
            status = hala_bio_append_sequence_chars(&seq, fields[9], field_lens[9]);
            if (status != HALA_OK) {
                break;
            }
            if (!(field_lens[10] == 1U && fields[10][0] == '*')) {
                status = hala_bio_append_quality_chars(&qual, fields[10], field_lens[10]);
                if (status != HALA_OK) {
                    break;
                }
                if (qual.size != seq.size) {
                    status = HALA_ERR_FORMAT;
                    break;
                }
                quality_text = qual.data ? qual.data : "";
            }
            if (field_lens[0] == 1U && fields[0][0] == '*') {
                snprintf(record_id, sizeof(record_id), "alignment_%d", (int)(batch->record_count + 1));
            } else {
                hala_bio_copy_span(record_id, sizeof(record_id), fields[0], field_lens[0]);
            }
            sample_id[0] = '\0';
            read_group_id[0] = '\0';
            if (hala_bio_find_prefixed_field(fields, field_lens, 11, field_count, "SM:Z:", &sample_ptr, &sample_len)) {
                hala_bio_copy_span(sample_id, sizeof(sample_id), sample_ptr, sample_len);
            }
            if (hala_bio_find_prefixed_field(fields, field_lens, 11, field_count, "RG:Z:", &read_group_ptr, &read_group_len)) {
                const char* mapped_sample;

                hala_bio_copy_span(read_group_id, sizeof(read_group_id), read_group_ptr, read_group_len);
                if (sample_id[0] == '\0') {
                    mapped_sample = hala_bio_sam_read_group_sample(read_groups, read_group_count, read_group_id);
                    if (mapped_sample && mapped_sample[0] != '\0') {
                        hala_bio_copy_text(sample_id, sizeof(sample_id), mapped_sample);
                    }
                }
            }
            hala_bio_copy_span(rname, sizeof(rname), fields[2], field_lens[2]);
            hala_bio_copy_span(pos_text, sizeof(pos_text), fields[3], field_lens[3]);
            hala_bio_copy_span(mapq_text, sizeof(mapq_text), fields[4], field_lens[4]);
            hala_bio_copy_span(cigar, sizeof(cigar), fields[5], field_lens[5]);
            snprintf(flag_text, sizeof(flag_text), "%d", (int)flag_value);
            if (sample_id[0] != '\0' && read_group_id[0] != '\0') {
                snprintf(
                    description,
                    sizeof(description),
                    "sample=%s rg=%s ref=%s pos=%s cigar=%s mapq=%s flag=%s",
                    sample_id,
                    read_group_id,
                    rname,
                    pos_text,
                    cigar,
                    mapq_text,
                    flag_text);
            } else if (sample_id[0] != '\0') {
                snprintf(
                    description,
                    sizeof(description),
                    "sample=%s ref=%s pos=%s cigar=%s mapq=%s flag=%s",
                    sample_id,
                    rname,
                    pos_text,
                    cigar,
                    mapq_text,
                    flag_text);
            } else if (read_group_id[0] != '\0') {
                snprintf(
                    description,
                    sizeof(description),
                    "rg=%s ref=%s pos=%s cigar=%s mapq=%s flag=%s",
                    read_group_id,
                    rname,
                    pos_text,
                    cigar,
                    mapq_text,
                    flag_text);
            } else {
                snprintf(
                    description,
                    sizeof(description),
                    "ref=%s pos=%s cigar=%s mapq=%s flag=%s",
                    rname,
                    pos_text,
                    cigar,
                    mapq_text,
                    flag_text);
            }
            status = hala_bio_sequence_batch_append_record(
                batch,
                record_id,
                description,
                source_name,
                line.line_no,
                seq.data ? seq.data : "",
                quality_text);
            if (status != HALA_OK) {
                break;
            }
        }
    }
    if (status == HALA_OK && batch->record_count == 0) {
        status = (skipped_sequence_records > 0) ? HALA_ERR_STATE : HALA_ERR_FORMAT;
    }
    if (status == HALA_OK && skipped_sequence_records > 0) {
        hala_bio_sequence_batch_add_diagnostic(
            batch,
            HALA_OK,
            "sam.sequence.skipped",
            "alignment records without sequence payload were skipped during SAM ingestion");
    }
    hala_bio_builder_free(&seq);
    hala_bio_builder_free(&qual);
    if (read_groups) {
        hala_free(read_groups);
    }
    return status;
}

static FILE* hala_bio_fopen_binary(const char* path, const char* mode) {
    if (!path || !mode) {
        return NULL;
    }
#if defined(_MSC_VER)
    {
        FILE* file = NULL;
        if (fopen_s(&file, path, mode) != 0) {
            return NULL;
        }
        return file;
    }
#else
    return fopen(path, mode);
#endif
}

static hala_status_t hala_bio_read_text_file(const char* path, char** out_data, size_t* out_len) {
    FILE* file;
    long file_size;
    char* buffer;
    size_t read_size;

    if (!path || !out_data || !out_len) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    *out_len = 0U;
    file = hala_bio_fopen_binary(path, "rb");
    if (!file) {
        return HALA_ERR_IO;
    }
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return HALA_ERR_IO;
    }
    file_size = ftell(file);
    if (file_size < 0L) {
        fclose(file);
        return HALA_ERR_IO;
    }
    if (fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return HALA_ERR_IO;
    }
    buffer = (char*)hala_alloc((size_t)file_size + 1U);
    if (!buffer) {
        fclose(file);
        return HALA_ERR_ALLOC;
    }
    read_size = fread(buffer, 1U, (size_t)file_size, file);
    fclose(file);
    if (read_size != (size_t)file_size) {
        hala_free(buffer);
        return HALA_ERR_IO;
    }
    buffer[read_size] = '\0';
    *out_data = buffer;
    *out_len = read_size;
    return HALA_OK;
}

static hala_status_t hala_bio_write_text_file(const char* path, const char* data, size_t len) {
    FILE* file;
    size_t written;

    if (!path || (!data && len > 0U)) {
        return HALA_ERR_INVALID_ARG;
    }
    file = hala_bio_fopen_binary(path, "wb");
    if (!file) {
        return HALA_ERR_IO;
    }
    written = fwrite(data, 1U, len, file);
    fclose(file);
    return (written == len) ? HALA_OK : HALA_ERR_IO;
}

HALA_EXPORT hala_bio_sequence_batch_t* hala_bio_sequence_batch_create(void) {
    hala_bio_sequence_batch_t* batch = (hala_bio_sequence_batch_t*)hala_calloc(1U, sizeof(hala_bio_sequence_batch_t));
    if (!batch) {
        return NULL;
    }
    batch->quality_offset = 33;
    batch->pool = hala_arena_create(0U);
    if (!batch->pool) {
        hala_free(batch);
        return NULL;
    }
    return batch;
}

HALA_EXPORT void hala_bio_sequence_batch_destroy(hala_bio_sequence_batch_t* batch) {
    if (!batch) {
        return;
    }
    if (batch->records) {
        hala_free(batch->records);
    }
    if (batch->pool) {
        hala_arena_destroy(batch->pool);
    }
    hala_free(batch);
}

HALA_EXPORT void hala_bio_sequence_batch_clear(hala_bio_sequence_batch_t* batch) {
    char asset_id[HALA_BIO_ID_MAX];
    char asset_version[HALA_BIO_VERSION_MAX];
    char source_uri[HALA_BIO_PATH_MAX];
    int32_t quality_offset;

    if (!batch) {
        return;
    }
    hala_bio_copy_text(asset_id, sizeof(asset_id), batch->asset_id);
    hala_bio_copy_text(asset_version, sizeof(asset_version), batch->asset_version);
    hala_bio_copy_text(source_uri, sizeof(source_uri), batch->source_uri);
    quality_offset = (batch->quality_offset > 0) ? batch->quality_offset : 33;
    if (batch->records) {
        hala_free(batch->records);
    }
    if (batch->pool) {
        hala_arena_destroy(batch->pool);
    }
    memset(batch, 0, sizeof(*batch));
    batch->quality_offset = quality_offset;
    batch->pool = hala_arena_create(0U);
    hala_bio_copy_text(batch->asset_id, sizeof(batch->asset_id), asset_id);
    hala_bio_copy_text(batch->asset_version, sizeof(batch->asset_version), asset_version);
    hala_bio_copy_text(batch->source_uri, sizeof(batch->source_uri), source_uri);
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_set_asset(
    hala_bio_sequence_batch_t* batch,
    const char* asset_id,
    const char* asset_version,
    const char* source_uri)
{
    if (!batch) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_text(batch->asset_id, sizeof(batch->asset_id), asset_id);
    hala_bio_copy_text(batch->asset_version, sizeof(batch->asset_version), asset_version);
    hala_bio_copy_text(batch->source_uri, sizeof(batch->source_uri), source_uri);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_set_metadata(
    hala_bio_sequence_batch_t* batch,
    const char* key,
    const char* value)
{
    if (!batch) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_metadata_set_impl(batch->metadata, &batch->metadata_count, HALA_BIO_METADATA_MAX, key, value);
}

HALA_EXPORT const char* hala_bio_sequence_batch_get_metadata(
    const hala_bio_sequence_batch_t* batch,
    const char* key)
{
    if (!batch) {
        return NULL;
    }
    return hala_bio_metadata_get_impl(batch->metadata, batch->metadata_count, key);
}

HALA_EXPORT int32_t hala_bio_sequence_batch_record_count(
    const hala_bio_sequence_batch_t* batch)
{
    return batch ? batch->record_count : 0;
}

HALA_EXPORT const hala_bio_sequence_record_t* hala_bio_sequence_batch_record_get(
    const hala_bio_sequence_batch_t* batch,
    int32_t index)
{
    if (!batch || !batch->records || index < 0 || index >= batch->record_count) {
        return NULL;
    }
    return &batch->records[index];
}

HALA_EXPORT const hala_bio_sequence_record_t* hala_bio_sequence_batch_record_find(
    const hala_bio_sequence_batch_t* batch,
    const char* record_id)
{
    int32_t i;

    if (!batch || !record_id) {
        return NULL;
    }
    for (i = 0; i < batch->record_count; ++i) {
        if (strcmp(batch->records[i].record_id, record_id) == 0) {
            return &batch->records[i];
        }
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_sequence_batch_metadata_count(
    const hala_bio_sequence_batch_t* batch)
{
    return batch ? batch->metadata_count : 0;
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_sequence_batch_metadata_get(
    const hala_bio_sequence_batch_t* batch,
    int32_t index)
{
    if (!batch) {
        return NULL;
    }
    return hala_bio_metadata_entry_get_impl(batch->metadata, batch->metadata_count, index);
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_sequence_batch_metadata_find(
    const hala_bio_sequence_batch_t* batch,
    const char* key)
{
    if (!batch) {
        return NULL;
    }
    return hala_bio_metadata_entry_find_impl(batch->metadata, batch->metadata_count, key);
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_add_diagnostic(
    hala_bio_sequence_batch_t* batch,
    hala_status_t status,
    const char* tag,
    const char* message)
{
    if (!batch) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_diag_add_impl(batch->diagnostics, &batch->diagnostic_count, HALA_BIO_DIAGNOSTIC_MAX, status, tag, message);
}

HALA_EXPORT int32_t hala_bio_sequence_batch_diagnostic_count(
    const hala_bio_sequence_batch_t* batch)
{
    return batch ? batch->diagnostic_count : 0;
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_sequence_batch_diagnostic_get(
    const hala_bio_sequence_batch_t* batch,
    int32_t index)
{
    if (!batch) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_get_impl(batch->diagnostics, batch->diagnostic_count, index);
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_sequence_batch_diagnostic_find(
    const hala_bio_sequence_batch_t* batch,
    const char* tag)
{
    if (!batch) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_find_impl(batch->diagnostics, batch->diagnostic_count, tag);
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_read_memory(
    hala_bio_sequence_batch_t* batch,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name)
{
    hala_bio_format_t format;
    hala_status_t status;

    if (!batch || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_sequence_batch_clear(batch);
    hala_bio_copy_text(batch->source_uri, sizeof(batch->source_uri), source_name);
    format = (format_hint != HALA_BIO_FORMAT_UNKNOWN) ? format_hint : hala_bio_detect_format_memory(data, len);
    batch->source_format = format;
    if (format == HALA_BIO_FORMAT_FASTA) {
        status = hala_bio_parse_fasta(batch, (const char*)data, len, source_name);
    } else if (format == HALA_BIO_FORMAT_FASTQ) {
        status = hala_bio_parse_fastq(batch, (const char*)data, len, source_name);
    } else if (format == HALA_BIO_FORMAT_SAM) {
        status = hala_bio_parse_sam(batch, (const char*)data, len, source_name);
    } else if (format == HALA_BIO_FORMAT_BAM) {
        status = hala_bio_parse_bam(batch, data, len, source_name);
    } else if (format == HALA_BIO_FORMAT_CRAM) {
        status = hala_bio_parse_cram_header_only(batch, data, len);
    } else {
        hala_bio_sequence_batch_add_diagnostic(batch, HALA_ERR_NOT_IMPLEMENTED, "format.unsupported", "format is not implemented for sequence batch parsing");
        return HALA_ERR_NOT_IMPLEMENTED;
    }
    if (status == HALA_OK) {
        status = hala_bio_sequence_batch_refresh_metadata(batch);
        if (status != HALA_OK) {
            hala_bio_sequence_batch_add_diagnostic(batch, status, "metadata.refresh", "sequence batch metadata refresh failed");
        }
    } else {
        hala_bio_sequence_batch_add_diagnostic(batch, status, "parse.failed", "sequence batch parsing failed");
    }
    return status;
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_read_file(
    hala_bio_sequence_batch_t* batch,
    const char* path,
    hala_bio_format_t format_hint)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;
    hala_bio_format_t detected = format_hint;

    if (!batch || !path) {
        return HALA_ERR_INVALID_ARG;
    }
    if (detected == HALA_BIO_FORMAT_UNKNOWN) {
        detected = hala_bio_detect_format_extension(path);
    }
    status = hala_bio_read_text_file(path, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_sequence_batch_read_memory(batch, data, len, detected, path);
    hala_free(data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_write_memory(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_format_t format,
    char** out_data,
    size_t* out_len)
{
    hala_bio_text_builder_t builder = { 0 };
    int32_t i;
    hala_status_t status = HALA_OK;

    if (!batch || !out_data || !out_len) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    *out_len = 0U;
    if (format == HALA_BIO_FORMAT_SAM) {
        status = hala_bio_builder_append_mem(&builder, "@HD\tVN:1.6\tSO:unknown\n", strlen("@HD\tVN:1.6\tSO:unknown\n"));
        if (status != HALA_OK) {
            hala_bio_builder_free(&builder);
            return status;
        }
    }
    for (i = 0; i < batch->record_count; ++i) {
        const hala_bio_sequence_record_t* record = &batch->records[i];
        if (format == HALA_BIO_FORMAT_FASTA) {
            size_t pos = 0U;
            status = hala_bio_builder_append_fmt(&builder, ">%s%s%s\n", record->record_id, (record->description[0] != '\0') ? " " : "", record->description);
            if (status != HALA_OK) {
                break;
            }
            while (pos < record->length) {
                size_t chunk = record->length - pos;
                if (chunk > 80U) {
                    chunk = 80U;
                }
                status = hala_bio_builder_append_mem(&builder, record->sequence + pos, chunk);
                if (status != HALA_OK) {
                    break;
                }
                status = hala_bio_builder_append_char(&builder, '\n');
                if (status != HALA_OK) {
                    break;
                }
                pos += chunk;
            }
        } else if (format == HALA_BIO_FORMAT_FASTQ) {
            if (!record->quality) {
                status = HALA_ERR_FORMAT;
                break;
            }
            status = hala_bio_builder_append_fmt(
                &builder,
                "@%s%s%s\n%s\n+\n%s\n",
                record->record_id,
                (record->description[0] != '\0') ? " " : "",
                record->description,
                record->sequence ? record->sequence : "",
                record->quality);
        } else if (format == HALA_BIO_FORMAT_SAM) {
            const char* record_id = (record->record_id[0] != '\0') ? record->record_id : "record";
            const char* sequence = (record->sequence && record->sequence[0] != '\0') ? record->sequence : "*";
            const char* quality = (record->quality && record->quality[0] != '\0') ? record->quality : "*";
            char read_group_id[HALA_BIO_ID_MAX];
            char reference_name[HALA_BIO_TEXT_MAX];
            char position_text[32];
            char mapq_text[32];
            char cigar_text[HALA_BIO_TEXT_MAX];
            char flag_text[32];

            hala_bio_sequence_record_extract_sam_hints(
                record,
                read_group_id,
                sizeof(read_group_id),
                reference_name,
                sizeof(reference_name),
                position_text,
                sizeof(position_text),
                mapq_text,
                sizeof(mapq_text),
                cigar_text,
                sizeof(cigar_text),
                flag_text,
                sizeof(flag_text));

            status = hala_bio_builder_append_fmt(
                &builder,
                "%s\t%s\t%s\t%s\t%s\t%s\t*\t0\t0\t%s\t%s",
                record_id,
                flag_text,
                reference_name,
                position_text,
                mapq_text,
                cigar_text,
                sequence,
                quality);
            if (status == HALA_OK && read_group_id[0] != '\0') {
                status = hala_bio_builder_append_fmt(&builder, "\tRG:Z:%s", read_group_id);
            }
            if (status == HALA_OK && record->sample_id[0] != '\0') {
                status = hala_bio_builder_append_fmt(&builder, "\tSM:Z:%s", record->sample_id);
            }
            if (status == HALA_OK && record->description[0] != '\0') {
                status = hala_bio_builder_append_fmt(&builder, "\tDS:Z:%s", record->description);
            }
            if (status == HALA_OK) {
                status = hala_bio_builder_append_char(&builder, '\n');
            }
        } else {
            status = HALA_ERR_NOT_IMPLEMENTED;
        }
        if (status != HALA_OK) {
            break;
        }
    }
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    *out_data = builder.data;
    *out_len = builder.size;
    builder.data = NULL;
    builder.size = 0U;
    builder.capacity = 0U;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_write_file(
    const hala_bio_sequence_batch_t* batch,
    const char* path,
    hala_bio_format_t format)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status = hala_bio_sequence_batch_write_memory(batch, format, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_write_text_file(path, data, len);
    hala_free(data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_reconcile_samples(
    hala_bio_sequence_batch_t* batch,
    const hala_bio_sample_metadata_directory_t* directory)
{
    int32_t i;
    int32_t ambiguous_records = 0;
    int32_t unresolved = 0;
    hala_status_t status;

    if (!batch || !directory) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < batch->record_count; ++i) {
        hala_bio_sequence_record_t* record = &batch->records[i];
        bool ambiguous = false;
        const char* matched_sample_id = NULL;
        int32_t best_score = 0;
        int32_t j;
        if (record->sample_id[0] != '\0') {
            continue;
        }
        if (directory->record_count == 1) {
            hala_bio_copy_text(record->sample_id, sizeof(record->sample_id), directory->records[0].sample_id);
            continue;
        }
        for (j = 0; j < directory->record_count; ++j) {
            int32_t score =
                hala_bio_sequence_record_reconcile_score(record, &directory->records[j]);
            if (score > best_score) {
                best_score = score;
                matched_sample_id = directory->records[j].sample_id;
                ambiguous = false;
            } else if (score > 0 && score == best_score &&
                       matched_sample_id &&
                       !hala_bio_text_equal(matched_sample_id, directory->records[j].sample_id)) {
                ambiguous = true;
            }
        }
        if (best_score > 0 && matched_sample_id && !ambiguous) {
            hala_bio_copy_text(record->sample_id, sizeof(record->sample_id), matched_sample_id);
        } else if (ambiguous) {
            ++ambiguous_records;
        }
        if (record->sample_id[0] == '\0') {
            ++unresolved;
        }
    }
    if (unresolved > 0) {
        char message[HALA_BIO_TEXT_MAX];

        snprintf(
            message,
            sizeof(message),
            ambiguous_records > 0
                ? "some records could not be mapped to sample metadata because the available hints were ambiguous"
                : "some records could not be mapped to sample metadata");
        hala_bio_sequence_batch_add_diagnostic(batch, HALA_ERR_STATE, "sample.reconcile", message);
        return HALA_ERR_STATE;
    }
    status = hala_bio_sequence_batch_refresh_metadata(batch);
    if (status != HALA_OK) {
        hala_bio_sequence_batch_add_diagnostic(batch, status, "metadata.refresh", "sequence batch metadata refresh failed");
    }
    return status;
}

HALA_EXPORT hala_bio_qc_report_t hala_bio_qc_report_init(void) {
    hala_bio_qc_report_t report;
    hala_bio_qc_report_reset_in_place(&report);
    return report;
}

HALA_EXPORT hala_status_t hala_bio_qc_report_set_asset(
    hala_bio_qc_report_t* report,
    const char* asset_id,
    const char* asset_version,
    const char* source_asset_id,
    const char* source_asset_version)
{
    if (!report) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_text(report->asset_id, sizeof(report->asset_id), asset_id);
    hala_bio_copy_text(report->asset_version, sizeof(report->asset_version), asset_version);
    hala_bio_copy_text(report->source_asset_id, sizeof(report->source_asset_id), source_asset_id);
    hala_bio_copy_text(report->source_asset_version, sizeof(report->source_asset_version), source_asset_version);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_qc_report_set_metadata(
    hala_bio_qc_report_t* report,
    const char* key,
    const char* value)
{
    if (!report) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_metadata_set_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, key, value);
}

HALA_EXPORT const char* hala_bio_qc_report_get_metadata(
    const hala_bio_qc_report_t* report,
    const char* key)
{
    if (!report) {
        return NULL;
    }
    return hala_bio_metadata_get_impl(report->metadata, report->metadata_count, key);
}

HALA_EXPORT int32_t hala_bio_qc_report_metadata_count(
    const hala_bio_qc_report_t* report)
{
    return report ? report->metadata_count : 0;
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_qc_report_metadata_get(
    const hala_bio_qc_report_t* report,
    int32_t index)
{
    if (!report) {
        return NULL;
    }
    return hala_bio_metadata_entry_get_impl(report->metadata, report->metadata_count, index);
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_qc_report_metadata_find(
    const hala_bio_qc_report_t* report,
    const char* key)
{
    if (!report) {
        return NULL;
    }
    return hala_bio_metadata_entry_find_impl(report->metadata, report->metadata_count, key);
}

HALA_EXPORT hala_status_t hala_bio_qc_report_add_diagnostic(
    hala_bio_qc_report_t* report,
    hala_status_t status,
    const char* tag,
    const char* message)
{
    if (!report) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_diag_add_impl(report->diagnostics, &report->diagnostic_count, HALA_BIO_DIAGNOSTIC_MAX, status, tag, message);
}

HALA_EXPORT int32_t hala_bio_qc_report_diagnostic_count(
    const hala_bio_qc_report_t* report)
{
    return report ? report->diagnostic_count : 0;
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_qc_report_diagnostic_get(
    const hala_bio_qc_report_t* report,
    int32_t index)
{
    if (!report) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_get_impl(report->diagnostics, report->diagnostic_count, index);
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_qc_report_diagnostic_find(
    const hala_bio_qc_report_t* report,
    const char* tag)
{
    if (!report) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_find_impl(report->diagnostics, report->diagnostic_count, tag);
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_build_qc_report(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_qc_report_t* report)
{
    int32_t i;
    uint64_t gc_bases = 0U;
    uint64_t atgc_bases = 0U;
    uint64_t q_sum = 0U;
    uint64_t q_count = 0U;
    int32_t dna_count = 0;
    int32_t rna_count = 0;
    int32_t protein_count = 0;

    if (!batch || !report) {
        return HALA_ERR_INVALID_ARG;
    }
    report->source_format = batch->source_format;
    report->total_records = batch->record_count;
    report->total_bases = 0;
    report->min_length = 0;
    report->max_length = 0;
    report->mean_length = 0.0;
    report->gc_fraction = 0.0;
    report->mean_quality = 0.0;
    report->q20_bases = 0U;
    report->q30_bases = 0U;
    report->ambiguous_bases = 0U;
    report->diagnostic_count = 0;
    if (batch->record_count == 0) {
        hala_bio_qc_report_add_diagnostic(report, HALA_ERR_STATE, "qc.empty", "sequence batch contains no records");
        return HALA_ERR_STATE;
    }
    if (report->source_asset_id[0] == '\0') {
        hala_bio_copy_text(report->source_asset_id, sizeof(report->source_asset_id), batch->asset_id);
        hala_bio_copy_text(report->source_asset_version, sizeof(report->source_asset_version), batch->asset_version);
    }
    for (i = 0; i < batch->record_count; ++i) {
        const hala_bio_sequence_record_t* record = &batch->records[i];
        size_t j;
        report->total_bases += (int64_t)record->length;
        if (i == 0 || (int64_t)record->length < report->min_length) {
            report->min_length = (int64_t)record->length;
        }
        if ((int64_t)record->length > report->max_length) {
            report->max_length = (int64_t)record->length;
        }
        report->ambiguous_bases += record->ambiguous_bases;
        if (record->molecule == HALA_BIO_MOLECULE_DNA) {
            ++dna_count;
        } else if (record->molecule == HALA_BIO_MOLECULE_RNA) {
            ++rna_count;
        } else if (record->molecule == HALA_BIO_MOLECULE_PROTEIN) {
            ++protein_count;
        }
        for (j = 0U; j < record->length; ++j) {
            if (record->molecule != HALA_BIO_MOLECULE_PROTEIN) {
                char c = hala_bio_ascii_upper(record->sequence[j]);
                if (c == 'G' || c == 'C') {
                    ++gc_bases;
                    ++atgc_bases;
                } else if (c == 'A' || c == 'T' || c == 'U') {
                    ++atgc_bases;
                }
            }
            if (record->quality) {
                int q = (int)(unsigned char)record->quality[j] - record->quality_offset;
                if (q < 0) {
                    q = 0;
                }
                q_sum += (uint64_t)q;
                ++q_count;
                if (q >= 20) {
                    ++report->q20_bases;
                }
                if (q >= 30) {
                    ++report->q30_bases;
                }
            }
        }
    }
    report->mean_length = (double)report->total_bases / (double)batch->record_count;
    report->gc_fraction = (atgc_bases > 0U) ? ((double)gc_bases / (double)atgc_bases) : 0.0;
    report->mean_quality = (q_count > 0U) ? ((double)q_sum / (double)q_count) : 0.0;
    report->dominant_molecule = hala_bio_dominant_molecule_counts(dna_count, rna_count, protein_count);
    if (report->ambiguous_bases > 0U) {
        hala_bio_qc_report_add_diagnostic(report, HALA_ERR_FORMAT, "qc.ambiguous", "ambiguous bases were observed in the sequence batch");
    }
    if (q_count > 0U && report->mean_quality < 20.0) {
        hala_bio_qc_report_add_diagnostic(report, HALA_ERR_NUMERICAL, "qc.quality", "mean base quality is below workflow threshold");
    }
    return hala_bio_qc_report_refresh_metadata(report, batch);
}

HALA_EXPORT hala_status_t hala_bio_qc_report_write_memory(
    const hala_bio_qc_report_t* report,
    char** out_data,
    size_t* out_len)
{
    hala_bio_text_builder_t builder = { 0 };
    hala_status_t status;

    if (!report || !out_data || !out_len) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    *out_len = 0U;
    status = hala_bio_builder_append_fmt(
        &builder,
        "%s\n@asset_id\t%s\n@asset_version\t%s\n@source_asset_id\t%s\n@source_asset_version\t%s\n@source_format\t%s\n@dominant_molecule\t%s\n@total_records\t%d\n@total_bases\t%lld\n@min_length\t%lld\n@max_length\t%lld\n@mean_length\t%.17g\n@gc_fraction\t%.17g\n@mean_quality\t%.17g\n@q20_bases\t%llu\n@q30_bases\t%llu\n@ambiguous_bases\t%llu\n",
        HALA_BIO_QC_REPORT_MAGIC,
        report->asset_id,
        report->asset_version,
        report->source_asset_id,
        report->source_asset_version,
        hala_bio_format_name(report->source_format),
        hala_bio_molecule_name(report->dominant_molecule),
        report->total_records,
        (long long)report->total_bases,
        (long long)report->min_length,
        (long long)report->max_length,
        report->mean_length,
        report->gc_fraction,
        report->mean_quality,
        (unsigned long long)report->q20_bases,
        (unsigned long long)report->q30_bases,
        (unsigned long long)report->ambiguous_bases);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    status = hala_bio_append_metadata_lines(&builder, report->metadata, report->metadata_count);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    status = hala_bio_append_diagnostic_lines(&builder, report->diagnostics, report->diagnostic_count);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    *out_data = builder.data;
    *out_len = builder.size;
    builder.data = NULL;
    builder.size = 0U;
    builder.capacity = 0U;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_qc_report_write_file(
    const hala_bio_qc_report_t* report,
    const char* path)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status = hala_bio_qc_report_write_memory(report, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_write_text_file(path, data, len);
    hala_free(data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_qc_report_read_memory(
    hala_bio_qc_report_t* report,
    const void* data,
    size_t len,
    const char* source_name)
{
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;
    bool saw_magic = false;
    hala_status_t status = HALA_OK;

    (void)source_name;
    if (!report || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_qc_report_reset_in_place(report);
    while (hala_bio_next_line((const char*)data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        const char* fields[16];
        size_t field_lens[16];
        int32_t field_count = 0;

        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U) {
            continue;
        }
        if (!saw_magic) {
            if (!hala_bio_span_equals(ptr, line_len, HALA_BIO_QC_REPORT_MAGIC)) {
                status = HALA_ERR_FORMAT;
                break;
            }
            saw_magic = true;
            continue;
        }
        status = hala_bio_split_tabs(ptr, line_len, fields, field_lens, 16, &field_count);
        if (status != HALA_OK || field_count < 2) {
            status = HALA_ERR_FORMAT;
            break;
        }
        if (hala_bio_span_equals(fields[0], field_lens[0], "@asset_id")) {
            hala_bio_copy_span(report->asset_id, sizeof(report->asset_id), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@asset_version")) {
            hala_bio_copy_span(report->asset_version, sizeof(report->asset_version), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@source_asset_id")) {
            hala_bio_copy_span(report->source_asset_id, sizeof(report->source_asset_id), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@source_asset_version")) {
            hala_bio_copy_span(report->source_asset_version, sizeof(report->source_asset_version), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@source_format")) {
            report->source_format = hala_bio_format_from_span(fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@dominant_molecule")) {
            report->dominant_molecule = hala_bio_molecule_from_span(fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@total_records")) {
            status = hala_bio_parse_i32_span(fields[1], field_lens[1], &report->total_records);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@total_bases")) {
            status = hala_bio_parse_i64_span(fields[1], field_lens[1], &report->total_bases);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@min_length")) {
            status = hala_bio_parse_i64_span(fields[1], field_lens[1], &report->min_length);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@max_length")) {
            status = hala_bio_parse_i64_span(fields[1], field_lens[1], &report->max_length);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@mean_length")) {
            status = hala_bio_parse_double_span(fields[1], field_lens[1], &report->mean_length);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@gc_fraction")) {
            status = hala_bio_parse_double_span(fields[1], field_lens[1], &report->gc_fraction);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@mean_quality")) {
            status = hala_bio_parse_double_span(fields[1], field_lens[1], &report->mean_quality);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@q20_bases")) {
            status = hala_bio_parse_u64_span(fields[1], field_lens[1], &report->q20_bases);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@q30_bases")) {
            status = hala_bio_parse_u64_span(fields[1], field_lens[1], &report->q30_bases);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@ambiguous_bases")) {
            status = hala_bio_parse_u64_span(fields[1], field_lens[1], &report->ambiguous_bases);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@metadata")) {
            char key[HALA_BIO_ID_MAX];
            char value[HALA_BIO_TEXT_MAX];
            if (field_count != 3) {
                status = HALA_ERR_FORMAT;
                break;
            }
            hala_bio_copy_span(key, sizeof(key), fields[1], field_lens[1]);
            hala_bio_copy_span(value, sizeof(value), fields[2], field_lens[2]);
            status = hala_bio_metadata_set_impl(report->metadata, &report->metadata_count, HALA_BIO_METADATA_MAX, key, value);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@diagnostic")) {
            int64_t timestamp_us = 0;
            int32_t parsed_status = 0;
            char tag[HALA_BIO_ID_MAX];
            char message[HALA_BIO_TEXT_MAX];
            if (field_count != 5) {
                status = HALA_ERR_FORMAT;
                break;
            }
            status = hala_bio_parse_i64_span(fields[1], field_lens[1], &timestamp_us);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_parse_i32_span(fields[2], field_lens[2], &parsed_status);
            if (status != HALA_OK) {
                break;
            }
            hala_bio_copy_span(tag, sizeof(tag), fields[3], field_lens[3]);
            hala_bio_copy_span(message, sizeof(message), fields[4], field_lens[4]);
            status = hala_bio_diag_add_full_impl(
                report->diagnostics,
                &report->diagnostic_count,
                HALA_BIO_DIAGNOSTIC_MAX,
                timestamp_us,
                (hala_status_t)parsed_status,
                tag,
                message);
            if (status != HALA_OK) {
                break;
            }
        } else {
            status = HALA_ERR_FORMAT;
            break;
        }
    }
    if (status != HALA_OK) {
        hala_bio_diag_add_impl(report->diagnostics, &report->diagnostic_count, HALA_BIO_DIAGNOSTIC_MAX, status, "qc.parse", "qc report parsing failed");
        return status;
    }
    if (!saw_magic) {
        return HALA_ERR_FORMAT;
    }
    return hala_bio_qc_report_refresh_metadata(report, NULL);
}

HALA_EXPORT hala_status_t hala_bio_qc_report_read_file(
    hala_bio_qc_report_t* report,
    const char* path)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;

    if (!report || !path) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_read_text_file(path, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_qc_report_read_memory(report, data, len, path);
    hala_free(data);
    return status;
}

static int32_t hala_bio_next_pow2_i32(int32_t value) {
    int32_t n = 1;
    if (value <= 1) {
        return 1;
    }
    while (n < value && n < (INT32_MAX / 2)) {
        n <<= 1;
    }
    return n;
}

static uint64_t hala_bio_hash_bytes(const char* data, size_t len) {
    uint64_t hash = 1469598103934665603ULL;
    size_t i;

    for (i = 0U; i < len; ++i) {
        hash ^= (uint64_t)(unsigned char)data[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}

static bool hala_bio_normalize_kmer(const char* sequence, int32_t kmer_length, hala_bio_molecule_t molecule, char* out_kmer) {
    int32_t i;

    if (!sequence || !out_kmer || kmer_length <= 0 || kmer_length > HALA_BIO_KMER_MAX) {
        return false;
    }
    for (i = 0; i < kmer_length; ++i) {
        char c = hala_bio_ascii_upper(sequence[i]);
        if (molecule == HALA_BIO_MOLECULE_DNA || molecule == HALA_BIO_MOLECULE_UNKNOWN) {
            if (c == 'U') {
                c = 'T';
            }
            if (c != 'A' && c != 'C' && c != 'G' && c != 'T') {
                return false;
            }
        } else if (molecule == HALA_BIO_MOLECULE_RNA) {
            if (c == 'T') {
                c = 'U';
            }
            if (c != 'A' && c != 'C' && c != 'G' && c != 'U') {
                return false;
            }
        } else {
            if (c < 'A' || c > 'Z') {
                return false;
            }
        }
        out_kmer[i] = c;
    }
    out_kmer[kmer_length] = '\0';
    return true;
}

static hala_status_t hala_bio_index_repository_append_bucket(
    hala_bio_index_repository_t* repository,
    const char* kmer,
    uint64_t hash,
    int32_t* out_bucket)
{
    hala_status_t status;
    hala_bio_kmer_bucket_t* bucket;

    if (!repository || !kmer || !out_bucket) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_reserve_array(
        (void**)&repository->buckets,
        sizeof(*repository->buckets),
        &repository->bucket_capacity,
        repository->bucket_count,
        repository->bucket_count + 1);
    if (status != HALA_OK) {
        return status;
    }
    bucket = &repository->buckets[repository->bucket_count];
    memset(bucket, 0, sizeof(*bucket));
    bucket->kmer = hala_bio_pool_dup(repository->pool, kmer, strlen(kmer));
    if (!bucket->kmer) {
        return HALA_ERR_ALLOC;
    }
    bucket->hash = hash;
    bucket->first_hit = -1;
    bucket->last_hit = -1;
    *out_bucket = repository->bucket_count;
    ++repository->bucket_count;
    return HALA_OK;
}

static hala_status_t hala_bio_index_repository_append_hit(
    hala_bio_index_repository_t* repository,
    int32_t bucket_index,
    int32_t record_index,
    int32_t offset)
{
    hala_status_t status;
    hala_bio_kmer_bucket_t* bucket;
    hala_bio_kmer_hit_t* hit;

    if (!repository || bucket_index < 0 || bucket_index >= repository->bucket_count) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_reserve_array(
        (void**)&repository->hits,
        sizeof(*repository->hits),
        &repository->hit_capacity,
        repository->hit_count,
        repository->hit_count + 1);
    if (status != HALA_OK) {
        return status;
    }
    hit = &repository->hits[repository->hit_count];
    hit->record_index = record_index;
    hit->offset = offset;
    hit->next_hit = -1;
    bucket = &repository->buckets[bucket_index];
    if (bucket->first_hit < 0) {
        bucket->first_hit = repository->hit_count;
    } else {
        repository->hits[bucket->last_hit].next_hit = repository->hit_count;
    }
    bucket->last_hit = repository->hit_count;
    ++bucket->count;
    ++repository->hit_count;
    return HALA_OK;
}

static hala_status_t hala_bio_index_repository_rebuild_slots(hala_bio_index_repository_t* repository) {
    int32_t i;

    if (!repository) {
        return HALA_ERR_INVALID_ARG;
    }
    if (repository->slots) {
        hala_free(repository->slots);
        repository->slots = NULL;
        repository->slot_count = 0;
    }
    if (repository->bucket_count <= 0) {
        return HALA_OK;
    }
    repository->slot_count = hala_bio_next_pow2_i32(repository->bucket_count * 2);
    repository->slots = (int32_t*)hala_alloc((size_t)repository->slot_count * sizeof(int32_t));
    if (!repository->slots) {
        repository->slot_count = 0;
        return HALA_ERR_ALLOC;
    }
    for (i = 0; i < repository->slot_count; ++i) {
        repository->slots[i] = -1;
    }
    for (i = 0; i < repository->bucket_count; ++i) {
        int32_t slot = (int32_t)(repository->buckets[i].hash & (uint64_t)(repository->slot_count - 1));
        while (repository->slots[slot] >= 0) {
            slot = (slot + 1) & (repository->slot_count - 1);
        }
        repository->slots[slot] = i;
    }
    return HALA_OK;
}

HALA_EXPORT hala_bio_index_repository_t* hala_bio_index_repository_create(int32_t kmer_length) {
    hala_bio_index_repository_t* repository;

    if (kmer_length <= 0 || kmer_length > HALA_BIO_KMER_MAX) {
        return NULL;
    }
    repository = (hala_bio_index_repository_t*)hala_calloc(1U, sizeof(hala_bio_index_repository_t));
    if (!repository) {
        return NULL;
    }
    repository->kmer_length = kmer_length;
    repository->pool = hala_arena_create(0U);
    if (!repository->pool) {
        hala_free(repository);
        return NULL;
    }
    return repository;
}

HALA_EXPORT void hala_bio_index_repository_destroy(hala_bio_index_repository_t* repository) {
    if (!repository) {
        return;
    }
    if (repository->slots) {
        hala_free(repository->slots);
    }
    if (repository->buckets) {
        hala_free(repository->buckets);
    }
    if (repository->hits) {
        hala_free(repository->hits);
    }
    if (repository->pool) {
        hala_arena_destroy(repository->pool);
    }
    hala_free(repository);
}

HALA_EXPORT void hala_bio_index_repository_clear(hala_bio_index_repository_t* repository) {
    char asset_id[HALA_BIO_ID_MAX];
    char asset_version[HALA_BIO_VERSION_MAX];
    char source_asset_id[HALA_BIO_ID_MAX];
    char source_asset_version[HALA_BIO_VERSION_MAX];
    char build_trace[HALA_BIO_TEXT_MAX];
    int32_t kmer_length;

    if (!repository) {
        return;
    }
    hala_bio_copy_text(asset_id, sizeof(asset_id), repository->asset_id);
    hala_bio_copy_text(asset_version, sizeof(asset_version), repository->asset_version);
    hala_bio_copy_text(source_asset_id, sizeof(source_asset_id), repository->source_asset_id);
    hala_bio_copy_text(source_asset_version, sizeof(source_asset_version), repository->source_asset_version);
    hala_bio_copy_text(build_trace, sizeof(build_trace), repository->build_trace);
    kmer_length = repository->kmer_length;
    if (repository->slots) {
        hala_free(repository->slots);
    }
    if (repository->buckets) {
        hala_free(repository->buckets);
    }
    if (repository->hits) {
        hala_free(repository->hits);
    }
    if (repository->pool) {
        hala_arena_destroy(repository->pool);
    }
    memset(repository, 0, sizeof(*repository));
    repository->kmer_length = kmer_length;
    repository->pool = hala_arena_create(0U);
    hala_bio_copy_text(repository->asset_id, sizeof(repository->asset_id), asset_id);
    hala_bio_copy_text(repository->asset_version, sizeof(repository->asset_version), asset_version);
    hala_bio_copy_text(repository->source_asset_id, sizeof(repository->source_asset_id), source_asset_id);
    hala_bio_copy_text(repository->source_asset_version, sizeof(repository->source_asset_version), source_asset_version);
    hala_bio_copy_text(repository->build_trace, sizeof(repository->build_trace), build_trace);
}

HALA_EXPORT hala_status_t hala_bio_index_repository_set_asset(
    hala_bio_index_repository_t* repository,
    const char* asset_id,
    const char* asset_version,
    const char* source_asset_id,
    const char* source_asset_version,
    const char* build_trace)
{
    if (!repository) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_text(repository->asset_id, sizeof(repository->asset_id), asset_id);
    hala_bio_copy_text(repository->asset_version, sizeof(repository->asset_version), asset_version);
    hala_bio_copy_text(repository->source_asset_id, sizeof(repository->source_asset_id), source_asset_id);
    hala_bio_copy_text(repository->source_asset_version, sizeof(repository->source_asset_version), source_asset_version);
    hala_bio_copy_text(repository->build_trace, sizeof(repository->build_trace), build_trace);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_index_repository_set_metadata(
    hala_bio_index_repository_t* repository,
    const char* key,
    const char* value)
{
    if (!repository) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_metadata_set_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, key, value);
}

HALA_EXPORT const char* hala_bio_index_repository_get_metadata(
    const hala_bio_index_repository_t* repository,
    const char* key)
{
    if (!repository) {
        return NULL;
    }
    return hala_bio_metadata_get_impl(repository->metadata, repository->metadata_count, key);
}

HALA_EXPORT int32_t hala_bio_index_repository_metadata_count(
    const hala_bio_index_repository_t* repository)
{
    return repository ? repository->metadata_count : 0;
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_index_repository_metadata_get(
    const hala_bio_index_repository_t* repository,
    int32_t index)
{
    if (!repository || index < 0 || index >= repository->metadata_count) {
        return NULL;
    }
    return &repository->metadata[index];
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_index_repository_metadata_find(
    const hala_bio_index_repository_t* repository,
    const char* key)
{
    int32_t i;

    if (!repository || !key) {
        return NULL;
    }
    for (i = 0; i < repository->metadata_count; ++i) {
        if (strcmp(repository->metadata[i].key, key) == 0) {
            return &repository->metadata[i];
        }
    }
    return NULL;
}

HALA_EXPORT hala_status_t hala_bio_index_repository_add_diagnostic(
    hala_bio_index_repository_t* repository,
    hala_status_t status,
    const char* tag,
    const char* message)
{
    if (!repository) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_diag_add_impl(repository->diagnostics, &repository->diagnostic_count, HALA_BIO_DIAGNOSTIC_MAX, status, tag, message);
}

HALA_EXPORT int32_t hala_bio_index_repository_diagnostic_count(
    const hala_bio_index_repository_t* repository)
{
    return repository ? repository->diagnostic_count : 0;
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_index_repository_diagnostic_get(
    const hala_bio_index_repository_t* repository,
    int32_t index)
{
    if (!repository || index < 0 || index >= repository->diagnostic_count) {
        return NULL;
    }
    return &repository->diagnostics[index];
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_index_repository_diagnostic_find(
    const hala_bio_index_repository_t* repository,
    const char* tag)
{
    int32_t i;

    if (!repository || !tag) {
        return NULL;
    }
    for (i = 0; i < repository->diagnostic_count; ++i) {
        if (strcmp(repository->diagnostics[i].tag, tag) == 0) {
            return &repository->diagnostics[i];
        }
    }
    return NULL;
}

HALA_EXPORT hala_status_t hala_bio_index_repository_build(
    hala_bio_index_repository_t* repository,
    const hala_bio_sequence_batch_t* batch)
{
    int32_t i;
    int32_t total_candidates = 0;
    uint64_t skipped = 0U;
    hala_status_t status;

    if (!repository || !batch) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_index_repository_clear(repository);
    repository->sequence_count = batch->record_count;
    if (repository->source_asset_id[0] == '\0') {
        hala_bio_copy_text(repository->source_asset_id, sizeof(repository->source_asset_id), batch->asset_id);
        hala_bio_copy_text(repository->source_asset_version, sizeof(repository->source_asset_version), batch->asset_version);
    }
    if (batch->record_count == 0) {
        return hala_bio_index_repository_complete_failed_build(
            repository,
            batch,
            0U,
            HALA_ERR_STATE,
            "index.empty",
            "cannot build k-mer index from an empty sequence batch");
    }
    for (i = 0; i < batch->record_count; ++i) {
        const hala_bio_sequence_record_t* record = &batch->records[i];
        repository->total_bases += (int64_t)record->length;
        if (repository->molecule == HALA_BIO_MOLECULE_UNKNOWN && record->molecule != HALA_BIO_MOLECULE_UNKNOWN) {
            repository->molecule = record->molecule;
        }
        if ((int32_t)record->length >= repository->kmer_length) {
            total_candidates += (int32_t)record->length - repository->kmer_length + 1;
        }
    }
    if (total_candidates <= 0) {
        return hala_bio_index_repository_complete_failed_build(
            repository,
            batch,
            0U,
            HALA_ERR_STATE,
            "index.short_sequences",
            "no record is long enough for the requested k-mer length");
    }
    repository->slot_count = hala_bio_next_pow2_i32(total_candidates * 2);
    repository->slots = (int32_t*)hala_alloc((size_t)repository->slot_count * sizeof(int32_t));
    if (!repository->slots) {
        return HALA_ERR_ALLOC;
    }
    for (i = 0; i < repository->slot_count; ++i) {
        repository->slots[i] = -1;
    }
    for (i = 0; i < batch->record_count; ++i) {
        const hala_bio_sequence_record_t* record = &batch->records[i];
        int32_t pos;
        if ((int32_t)record->length < repository->kmer_length) {
            continue;
        }
        for (pos = 0; pos <= (int32_t)record->length - repository->kmer_length; ++pos) {
            char normalized[HALA_BIO_KMER_MAX + 1];
            uint64_t hash;
            int32_t slot;
            int32_t bucket_index = -1;

            if (!hala_bio_normalize_kmer(record->sequence + pos, repository->kmer_length, repository->molecule, normalized)) {
                ++skipped;
                continue;
            }
            hash = hala_bio_hash_bytes(normalized, (size_t)repository->kmer_length);
            slot = (int32_t)(hash & (uint64_t)(repository->slot_count - 1));
            while (repository->slots[slot] >= 0) {
                int32_t existing = repository->slots[slot];
                if (repository->buckets[existing].hash == hash &&
                    strcmp(repository->buckets[existing].kmer, normalized) == 0) {
                    bucket_index = existing;
                    break;
                }
                slot = (slot + 1) & (repository->slot_count - 1);
            }
            if (bucket_index < 0) {
                hala_status_t status = hala_bio_index_repository_append_bucket(repository, normalized, hash, &bucket_index);
                if (status != HALA_OK) {
                    return status;
                }
                repository->slots[slot] = bucket_index;
            }
            {
                hala_status_t status = hala_bio_index_repository_append_hit(repository, bucket_index, i, pos);
                if (status != HALA_OK) {
                    return status;
                }
            }
            ++repository->total_kmers;
        }
    }
    repository->distinct_kmers = (uint64_t)repository->bucket_count;
    repository->built_at_us = hala_time_now_us();
    if (repository->build_trace[0] == '\0') {
        hala_bio_copy_text(repository->build_trace, sizeof(repository->build_trace), "kmer-build-v1");
    }
    if (skipped > 0U) {
        hala_bio_index_repository_add_diagnostic(repository, HALA_ERR_FORMAT, "index.skipped_kmers", "non-canonical k-mers were skipped during index construction");
    }
    if (repository->total_kmers == 0U) {
        return hala_bio_index_repository_complete_failed_build(
            repository,
            batch,
            skipped,
            HALA_ERR_STATE,
            "index.no_canonical_kmers",
            "all candidate k-mers were non-canonical and skipped during index construction");
    }
    status = hala_bio_index_repository_add_diagnostic(
        repository,
        HALA_OK,
        "index.build.completed",
        "sequence batch was materialized into a searchable k-mer index repository");
    if (status != HALA_OK) {
        return status;
    }
    return hala_bio_index_repository_refresh_metadata(repository, batch, skipped);
}

HALA_EXPORT int32_t hala_bio_index_repository_bucket_count(
    const hala_bio_index_repository_t* repository)
{
    return repository ? repository->bucket_count : 0;
}

HALA_EXPORT const hala_bio_kmer_bucket_t* hala_bio_index_repository_bucket_get(
    const hala_bio_index_repository_t* repository,
    int32_t index)
{
    if (!repository || !repository->buckets || index < 0 || index >= repository->bucket_count) {
        return NULL;
    }
    return &repository->buckets[index];
}

HALA_EXPORT const hala_bio_kmer_bucket_t* hala_bio_index_repository_bucket_find(
    const hala_bio_index_repository_t* repository,
    const char* kmer)
{
    char normalized[HALA_BIO_KMER_MAX + 1];
    uint64_t hash;
    int32_t slot;

    if (!repository || !kmer || repository->kmer_length <= 0 ||
        repository->kmer_length > HALA_BIO_KMER_MAX ||
        strlen(kmer) != (size_t)repository->kmer_length ||
        !repository->slots || !repository->buckets || repository->slot_count <= 0) {
        return NULL;
    }
    if (!hala_bio_normalize_kmer(kmer, repository->kmer_length, repository->molecule, normalized)) {
        return NULL;
    }
    hash = hala_bio_hash_bytes(normalized, (size_t)repository->kmer_length);
    slot = (int32_t)(hash & (uint64_t)(repository->slot_count - 1));
    while (repository->slots[slot] >= 0) {
        int32_t bucket_index = repository->slots[slot];
        if (repository->buckets[bucket_index].hash == hash &&
            strcmp(repository->buckets[bucket_index].kmer, normalized) == 0) {
            return &repository->buckets[bucket_index];
        }
        slot = (slot + 1) & (repository->slot_count - 1);
    }
    return NULL;
}

HALA_EXPORT int32_t hala_bio_index_repository_hit_count(
    const hala_bio_index_repository_t* repository)
{
    return repository ? repository->hit_count : 0;
}

HALA_EXPORT const hala_bio_kmer_hit_t* hala_bio_index_repository_hit_get(
    const hala_bio_index_repository_t* repository,
    int32_t index)
{
    if (!repository || !repository->hits || index < 0 || index >= repository->hit_count) {
        return NULL;
    }
    return &repository->hits[index];
}

HALA_EXPORT const hala_bio_kmer_hit_t* hala_bio_index_repository_bucket_hit_get(
    const hala_bio_index_repository_t* repository,
    const hala_bio_kmer_bucket_t* bucket,
    int32_t hit_index)
{
    int32_t i;
    int32_t current;

    if (!repository || !repository->buckets || !repository->hits || !bucket || hit_index < 0) {
        return NULL;
    }
    for (i = 0; i < repository->bucket_count; ++i) {
        if (&repository->buckets[i] == bucket) {
            break;
        }
    }
    if (i >= repository->bucket_count || hit_index >= (int32_t)bucket->count) {
        return NULL;
    }
    current = bucket->first_hit;
    for (i = 0; i < hit_index && current >= 0; ++i) {
        current = repository->hits[current].next_hit;
    }
    if (current < 0 || current >= repository->hit_count) {
        return NULL;
    }
    return &repository->hits[current];
}

HALA_EXPORT hala_status_t hala_bio_index_repository_find(
    const hala_bio_index_repository_t* repository,
    const char* kmer,
    uint32_t* out_count,
    hala_bio_kmer_match_t* out_matches,
    int32_t match_capacity,
    int32_t* out_written)
{
    char normalized[HALA_BIO_KMER_MAX + 1];
    uint64_t hash;
    int32_t slot;
    int32_t written = 0;

    if (!repository || !kmer) {
        return HALA_ERR_INVALID_ARG;
    }
    if (repository->kmer_length <= 0 || repository->kmer_length > HALA_BIO_KMER_MAX) {
        return HALA_ERR_STATE;
    }
    if (out_matches && match_capacity < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (out_count) {
        *out_count = 0U;
    }
    if (out_written) {
        *out_written = 0;
    }
    if (strlen(kmer) != (size_t)repository->kmer_length) {
        return HALA_ERR_FORMAT;
    }
    if (!hala_bio_normalize_kmer(kmer, repository->kmer_length, repository->molecule, normalized)) {
        return HALA_ERR_FORMAT;
    }
    if (!repository->slots || repository->slot_count <= 0) {
        return HALA_OK;
    }
    hash = hala_bio_hash_bytes(normalized, (size_t)repository->kmer_length);
    slot = (int32_t)(hash & (uint64_t)(repository->slot_count - 1));
    while (repository->slots[slot] >= 0) {
        int32_t bucket_index = repository->slots[slot];
        if (repository->buckets[bucket_index].hash == hash &&
            strcmp(repository->buckets[bucket_index].kmer, normalized) == 0) {
            int32_t hit_index = repository->buckets[bucket_index].first_hit;
            if (out_count) {
                *out_count = repository->buckets[bucket_index].count;
            }
            while (hit_index >= 0) {
                if (out_matches && written < match_capacity) {
                    out_matches[written].record_index = repository->hits[hit_index].record_index;
                    out_matches[written].offset = repository->hits[hit_index].offset;
                }
                ++written;
                hit_index = repository->hits[hit_index].next_hit;
            }
            if (out_written) {
                *out_written = (written < match_capacity || !out_matches) ? written : match_capacity;
            }
            return HALA_OK;
        }
        slot = (slot + 1) & (repository->slot_count - 1);
    }
    return HALA_OK;
}

static int32_t hala_bio_sequence_batch_select_kmer_length(
    const hala_bio_sequence_batch_t* batch,
    int32_t requested_kmer_length)
{
    int32_t min_length = 0;
    int32_t i;

    if (!batch || batch->record_count <= 0) {
        return 1;
    }
    for (i = 0; i < batch->record_count; ++i) {
        int32_t record_length = (int32_t)batch->records[i].length;
        if (record_length <= 0) {
            continue;
        }
        if (min_length == 0 || record_length < min_length) {
            min_length = record_length;
        }
    }
    if (min_length <= 0) {
        return 1;
    }
    if (requested_kmer_length > 0) {
        if (requested_kmer_length > HALA_BIO_KMER_MAX) {
            requested_kmer_length = HALA_BIO_KMER_MAX;
        }
        if (requested_kmer_length > min_length) {
            requested_kmer_length = min_length;
        }
        return (requested_kmer_length > 0) ? requested_kmer_length : 1;
    }
    if (min_length >= 15) {
        return 15;
    }
    if (min_length >= 5) {
        return 5;
    }
    return min_length;
}

static uint64_t hala_bio_read_le64(const unsigned char* bytes) {
    return ((uint64_t)bytes[0]) |
        ((uint64_t)bytes[1] << 8U) |
        ((uint64_t)bytes[2] << 16U) |
        ((uint64_t)bytes[3] << 24U) |
        ((uint64_t)bytes[4] << 32U) |
        ((uint64_t)bytes[5] << 40U) |
        ((uint64_t)bytes[6] << 48U) |
        ((uint64_t)bytes[7] << 56U);
}

static hala_status_t hala_bio_index_repository_bridge_fasta_index(
    hala_bio_index_repository_t* repository,
    const char* data,
    size_t len,
    const char* source_name)
{
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;
    uint64_t longest_length = 0U;
    char longest_name[HALA_BIO_ID_MAX];
    hala_status_t status = HALA_OK;

    if (!repository || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    longest_name[0] = '\0';
    hala_bio_index_repository_clear(repository);
    repository->built_at_us = hala_time_now_us();
    hala_bio_copy_text(repository->build_trace, sizeof(repository->build_trace), "fasta-index-bridge-v1");
    repository->molecule = hala_bio_molecule_hint_from_source_name(source_name);
    if (repository->source_asset_id[0] == '\0') {
        hala_bio_fill_child_asset_id(
            repository->source_asset_id,
            sizeof(repository->source_asset_id),
            NULL,
            source_name,
            "raw_index_source");
        hala_bio_fill_default_version(
            repository->source_asset_version,
            sizeof(repository->source_asset_version),
            NULL);
    }
    while (hala_bio_next_line(data, len, &offset, &line_no, &line)) {
        const char* fields[8];
        size_t field_lens[8];
        int32_t field_count = 0;
        uint64_t sequence_length = 0U;
        uint64_t line_bases = 0U;
        uint64_t line_width = 0U;
        hala_status_t line_status;

        hala_bio_trim_view(&line.ptr, &line.len);
        if (line.len == 0U) {
            continue;
        }
        line_status = hala_bio_split_tabs(line.ptr, line.len, fields, field_lens, 8, &field_count);
        if (line_status != HALA_OK || field_count < 5) {
            hala_bio_index_repository_add_diagnostic(
                repository,
                HALA_ERR_FORMAT,
                "index.bridge.fai",
                "raw FASTA index bridge encountered an invalid line");
            return HALA_ERR_FORMAT;
        }
        line_status = hala_bio_parse_u64_span(fields[1], field_lens[1], &sequence_length);
        if (line_status != HALA_OK) {
            return line_status;
        }
        line_status = hala_bio_parse_u64_span(fields[3], field_lens[3], &line_bases);
        if (line_status != HALA_OK) {
            return line_status;
        }
        line_status = hala_bio_parse_u64_span(fields[4], field_lens[4], &line_width);
        if (line_status != HALA_OK) {
            return line_status;
        }
        ++repository->sequence_count;
        repository->total_bases += (int64_t)sequence_length;
        if (sequence_length > longest_length) {
            longest_length = sequence_length;
            hala_bio_copy_span(longest_name, sizeof(longest_name), fields[0], field_lens[0]);
        }
        if (repository->sequence_count == 1) {
            hala_bio_metadata_set_u64_impl(
                repository->metadata,
                &repository->metadata_count,
                HALA_BIO_METADATA_MAX,
                "line_bases",
                line_bases);
            hala_bio_metadata_set_u64_impl(
                repository->metadata,
                &repository->metadata_count,
                HALA_BIO_METADATA_MAX,
                "line_width",
                line_width);
        }
    }
    if (repository->sequence_count <= 0) {
        hala_bio_index_repository_add_diagnostic(
            repository,
            HALA_ERR_STATE,
            "index.bridge.empty",
            "raw FASTA index bridge did not contain any entries");
        return HALA_ERR_STATE;
    }
    status = hala_bio_metadata_set_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "source_format",
        hala_bio_format_name(HALA_BIO_FORMAT_FASTA_INDEX));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "source_uri",
        source_name ? source_name : "");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "bridge_source_format",
        hala_bio_format_name(HALA_BIO_FORMAT_FASTA_INDEX));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "bridge_scope",
        "raw_fasta_index_to_sequence_index_repository");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "largest_sequence_name",
        longest_name);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "largest_sequence_length",
        longest_length);
    if (status != HALA_OK) {
        return status;
    }
    hala_bio_index_repository_add_diagnostic(
        repository,
        HALA_OK,
        "index.bridge.completed",
        "raw FASTA index evidence was promoted into a formal sequence index repository");
    return hala_bio_index_repository_refresh_metadata(repository, NULL, 0U);
}

static hala_status_t hala_bio_index_repository_bridge_gzip_index(
    hala_bio_index_repository_t* repository,
    const void* data,
    size_t len,
    const char* source_name)
{
    const unsigned char* bytes = (const unsigned char*)data;
    uint64_t pair_count;
    uint64_t last_compressed = 0U;
    uint64_t last_uncompressed = 0U;
    size_t i;
    hala_status_t status = HALA_OK;

    if (!repository || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!hala_bio_is_probable_gzip_index_memory(data, len)) {
        hala_bio_index_repository_add_diagnostic(
            repository,
            HALA_ERR_FORMAT,
            "index.bridge.gzi",
            "raw gzip index bridge requires a valid .gzi payload");
        return HALA_ERR_FORMAT;
    }
    hala_bio_index_repository_clear(repository);
    repository->built_at_us = hala_time_now_us();
    hala_bio_copy_text(repository->build_trace, sizeof(repository->build_trace), "gzip-index-bridge-v1");
    repository->molecule = hala_bio_molecule_hint_from_source_name(source_name);
    if (repository->source_asset_id[0] == '\0') {
        hala_bio_fill_child_asset_id(
            repository->source_asset_id,
            sizeof(repository->source_asset_id),
            NULL,
            source_name,
            "raw_index_source");
        hala_bio_fill_default_version(
            repository->source_asset_version,
            sizeof(repository->source_asset_version),
            NULL);
    }
    pair_count = hala_bio_read_le64(bytes);
    for (i = 0U; i < (size_t)pair_count; ++i) {
        size_t base = 8U + i * 16U;
        last_compressed = hala_bio_read_le64(bytes + base);
        last_uncompressed = hala_bio_read_le64(bytes + base + 8U);
    }
    status = hala_bio_metadata_set_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "source_format",
        hala_bio_format_name(HALA_BIO_FORMAT_GZIP_INDEX));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "source_uri",
        source_name ? source_name : "");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "bridge_source_format",
        hala_bio_format_name(HALA_BIO_FORMAT_GZIP_INDEX));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "bridge_scope",
        "raw_gzip_index_to_sequence_index_repository");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "gzip_pair_count",
        pair_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "last_compressed_offset",
        last_compressed);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_u64_impl(
        repository->metadata,
        &repository->metadata_count,
        HALA_BIO_METADATA_MAX,
        "last_uncompressed_offset",
        last_uncompressed);
    if (status != HALA_OK) {
        return status;
    }
    hala_bio_index_repository_add_diagnostic(
        repository,
        HALA_OK,
        "index.bridge.completed",
        "raw gzip index evidence was promoted into a formal sequence index repository");
    return hala_bio_index_repository_refresh_metadata(repository, NULL, 0U);
}

HALA_EXPORT hala_status_t hala_bio_index_repository_bridge_memory(
    hala_bio_index_repository_t* repository,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name)
{
    hala_bio_format_t format;

    if (!repository || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    format = (format_hint != HALA_BIO_FORMAT_UNKNOWN) ? format_hint : hala_bio_detect_format_memory(data, len);
    if (format == HALA_BIO_FORMAT_FASTA_INDEX) {
        return hala_bio_index_repository_bridge_fasta_index(repository, (const char*)data, len, source_name);
    }
    if (format == HALA_BIO_FORMAT_GZIP_INDEX) {
        return hala_bio_index_repository_bridge_gzip_index(repository, data, len, source_name);
    }
    hala_bio_index_repository_add_diagnostic(
        repository,
        HALA_ERR_NOT_IMPLEMENTED,
        "index.bridge.unsupported",
        "raw index bridge only supports FASTA index and gzip index inputs");
    return HALA_ERR_NOT_IMPLEMENTED;
}

HALA_EXPORT hala_status_t hala_bio_index_repository_bridge_file(
    hala_bio_index_repository_t* repository,
    const char* path,
    hala_bio_format_t format_hint)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;
    hala_bio_format_t detected = format_hint;

    if (!repository || !path) {
        return HALA_ERR_INVALID_ARG;
    }
    if (detected == HALA_BIO_FORMAT_UNKNOWN) {
        detected = hala_bio_detect_format_extension(path);
    }
    status = hala_bio_read_text_file(path, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_index_repository_bridge_memory(repository, data, len, detected, path);
    hala_free(data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_index_repository_write_memory(
    const hala_bio_index_repository_t* repository,
    char** out_data,
    size_t* out_len)
{
    hala_bio_text_builder_t builder = { 0 };
    int32_t i;
    hala_status_t status;

    if (!repository || !out_data || !out_len) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    *out_len = 0U;
    status = hala_bio_builder_append_fmt(
        &builder,
        "%s\n@asset_id\t%s\n@asset_version\t%s\n@source_asset_id\t%s\n@source_asset_version\t%s\n@build_trace\t%s\n@built_at_us\t%lld\n@molecule\t%s\n@kmer_length\t%d\n@sequence_count\t%d\n@total_bases\t%lld\n@total_kmers\t%llu\n@distinct_kmers\t%llu\n@bucket_count\t%d\n@hit_count\t%d\n",
        HALA_BIO_INDEX_MAGIC,
        repository->asset_id,
        repository->asset_version,
        repository->source_asset_id,
        repository->source_asset_version,
        repository->build_trace,
        (long long)repository->built_at_us,
        hala_bio_molecule_name(repository->molecule),
        repository->kmer_length,
        repository->sequence_count,
        (long long)repository->total_bases,
        (unsigned long long)repository->total_kmers,
        (unsigned long long)repository->distinct_kmers,
        repository->bucket_count,
        repository->hit_count);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    status = hala_bio_append_metadata_lines(&builder, repository->metadata, repository->metadata_count);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    status = hala_bio_append_diagnostic_lines(&builder, repository->diagnostics, repository->diagnostic_count);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    for (i = 0; i < repository->bucket_count; ++i) {
        const hala_bio_kmer_bucket_t* bucket = &repository->buckets[i];
        int32_t hit_index = bucket->first_hit;
        uint32_t written_hits = 0U;

        status = hala_bio_builder_append_fmt(
            &builder,
            "@bucket\t%s\t%llu\t%u\n",
            bucket->kmer ? bucket->kmer : "",
            (unsigned long long)bucket->hash,
            bucket->count);
        if (status != HALA_OK) {
            hala_bio_builder_free(&builder);
            return status;
        }
        while (hit_index >= 0) {
            status = hala_bio_builder_append_fmt(
                &builder,
                "@hit\t%d\t%d\n",
                repository->hits[hit_index].record_index,
                repository->hits[hit_index].offset);
            if (status != HALA_OK) {
                hala_bio_builder_free(&builder);
                return status;
            }
            ++written_hits;
            hit_index = repository->hits[hit_index].next_hit;
        }
        if (written_hits != bucket->count) {
            hala_bio_builder_free(&builder);
            return HALA_ERR_STATE;
        }
    }
    *out_data = builder.data;
    *out_len = builder.size;
    builder.data = NULL;
    builder.size = 0U;
    builder.capacity = 0U;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_index_repository_write_file(
    const hala_bio_index_repository_t* repository,
    const char* path)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status = hala_bio_index_repository_write_memory(repository, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_write_text_file(path, data, len);
    hala_free(data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_index_repository_read_memory(
    hala_bio_index_repository_t* repository,
    const void* data,
    size_t len,
    const char* source_name)
{
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;
    bool saw_magic = false;
    uint64_t preserved_skipped_kmers = 0U;
    hala_status_t status = HALA_OK;
    int32_t pending_bucket = -1;
    int32_t pending_hits_remaining = 0;
    int32_t declared_bucket_count = -1;
    int32_t declared_hit_count = -1;

    (void)source_name;
    if (!repository || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_index_repository_clear(repository);
    while (hala_bio_next_line((const char*)data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        const char* fields[16];
        size_t field_lens[16];
        int32_t field_count = 0;

        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U) {
            continue;
        }
        if (!saw_magic) {
            if (!hala_bio_span_equals(ptr, line_len, HALA_BIO_INDEX_MAGIC)) {
                status = HALA_ERR_FORMAT;
                break;
            }
            saw_magic = true;
            continue;
        }
        status = hala_bio_split_tabs(ptr, line_len, fields, field_lens, 16, &field_count);
        if (status != HALA_OK || field_count < 2) {
            status = HALA_ERR_FORMAT;
            break;
        }
        if (hala_bio_span_equals(fields[0], field_lens[0], "@asset_id")) {
            hala_bio_copy_span(repository->asset_id, sizeof(repository->asset_id), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@asset_version")) {
            hala_bio_copy_span(repository->asset_version, sizeof(repository->asset_version), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@source_asset_id")) {
            hala_bio_copy_span(repository->source_asset_id, sizeof(repository->source_asset_id), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@source_asset_version")) {
            hala_bio_copy_span(repository->source_asset_version, sizeof(repository->source_asset_version), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@build_trace")) {
            hala_bio_copy_span(repository->build_trace, sizeof(repository->build_trace), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@built_at_us")) {
            status = hala_bio_parse_i64_span(fields[1], field_lens[1], &repository->built_at_us);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@molecule")) {
            repository->molecule = hala_bio_molecule_from_span(fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@kmer_length")) {
            status = hala_bio_parse_i32_span(fields[1], field_lens[1], &repository->kmer_length);
            if (status != HALA_OK || repository->kmer_length <= 0 || repository->kmer_length > HALA_BIO_KMER_MAX) {
                status = HALA_ERR_FORMAT;
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@sequence_count")) {
            status = hala_bio_parse_i32_span(fields[1], field_lens[1], &repository->sequence_count);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@total_bases")) {
            status = hala_bio_parse_i64_span(fields[1], field_lens[1], &repository->total_bases);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@total_kmers")) {
            status = hala_bio_parse_u64_span(fields[1], field_lens[1], &repository->total_kmers);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@distinct_kmers")) {
            status = hala_bio_parse_u64_span(fields[1], field_lens[1], &repository->distinct_kmers);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@bucket_count")) {
            status = hala_bio_parse_i32_span(fields[1], field_lens[1], &declared_bucket_count);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@hit_count")) {
            status = hala_bio_parse_i32_span(fields[1], field_lens[1], &declared_hit_count);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@metadata")) {
            char key[HALA_BIO_ID_MAX];
            char value[HALA_BIO_TEXT_MAX];
            if (field_count != 3) {
                status = HALA_ERR_FORMAT;
                break;
            }
            hala_bio_copy_span(key, sizeof(key), fields[1], field_lens[1]);
            hala_bio_copy_span(value, sizeof(value), fields[2], field_lens[2]);
            status = hala_bio_metadata_set_impl(repository->metadata, &repository->metadata_count, HALA_BIO_METADATA_MAX, key, value);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@diagnostic")) {
            int64_t timestamp_us = 0;
            int32_t parsed_status = 0;
            char tag[HALA_BIO_ID_MAX];
            char message[HALA_BIO_TEXT_MAX];
            if (field_count != 5) {
                status = HALA_ERR_FORMAT;
                break;
            }
            status = hala_bio_parse_i64_span(fields[1], field_lens[1], &timestamp_us);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_parse_i32_span(fields[2], field_lens[2], &parsed_status);
            if (status != HALA_OK) {
                break;
            }
            hala_bio_copy_span(tag, sizeof(tag), fields[3], field_lens[3]);
            hala_bio_copy_span(message, sizeof(message), fields[4], field_lens[4]);
            status = hala_bio_diag_add_full_impl(
                repository->diagnostics,
                &repository->diagnostic_count,
                HALA_BIO_DIAGNOSTIC_MAX,
                timestamp_us,
                (hala_status_t)parsed_status,
                tag,
                message);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@bucket")) {
            char kmer[HALA_BIO_KMER_MAX + 1];
            uint64_t hash = 0U;
            uint64_t raw_count = 0U;

            if (field_count != 4 || pending_hits_remaining != 0 || repository->kmer_length <= 0) {
                status = HALA_ERR_FORMAT;
                break;
            }
            hala_bio_copy_span(kmer, sizeof(kmer), fields[1], field_lens[1]);
            status = hala_bio_parse_u64_span(fields[2], field_lens[2], &hash);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_parse_u64_span(fields[3], field_lens[3], &raw_count);
            if (status != HALA_OK || raw_count > (uint64_t)INT32_MAX) {
                status = HALA_ERR_FORMAT;
                break;
            }
            if ((int32_t)strlen(kmer) != repository->kmer_length) {
                status = HALA_ERR_FORMAT;
                break;
            }
            status = hala_bio_index_repository_append_bucket(repository, kmer, hash, &pending_bucket);
            if (status != HALA_OK) {
                break;
            }
            pending_hits_remaining = (int32_t)raw_count;
            if (pending_hits_remaining == 0) {
                pending_bucket = -1;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@hit")) {
            int32_t record_index = 0;
            int32_t hit_offset = 0;

            if (field_count != 3 || pending_bucket < 0 || pending_hits_remaining <= 0) {
                status = HALA_ERR_FORMAT;
                break;
            }
            status = hala_bio_parse_i32_span(fields[1], field_lens[1], &record_index);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_parse_i32_span(fields[2], field_lens[2], &hit_offset);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_index_repository_append_hit(repository, pending_bucket, record_index, hit_offset);
            if (status != HALA_OK) {
                break;
            }
            --pending_hits_remaining;
            if (pending_hits_remaining == 0) {
                pending_bucket = -1;
            }
        } else {
            status = HALA_ERR_FORMAT;
            break;
        }
    }
    if (status != HALA_OK || !saw_magic || pending_hits_remaining != 0) {
        hala_bio_index_repository_add_diagnostic(repository, (status != HALA_OK) ? status : HALA_ERR_FORMAT, "index.parse", "index repository parsing failed");
        return (status != HALA_OK) ? status : HALA_ERR_FORMAT;
    }
    if (declared_bucket_count >= 0 && declared_bucket_count != repository->bucket_count) {
        hala_bio_index_repository_add_diagnostic(repository, HALA_ERR_FORMAT, "index.parse.bucket_count", "index repository bucket count mismatch");
        return HALA_ERR_FORMAT;
    }
    if (declared_hit_count >= 0 && declared_hit_count != repository->hit_count) {
        hala_bio_index_repository_add_diagnostic(repository, HALA_ERR_FORMAT, "index.parse.hit_count", "index repository hit count mismatch");
        return HALA_ERR_FORMAT;
    }
    if (repository->total_kmers == 0U) {
        repository->total_kmers = (uint64_t)repository->hit_count;
    } else if (repository->total_kmers != (uint64_t)repository->hit_count) {
        hala_bio_index_repository_add_diagnostic(repository, HALA_ERR_FORMAT, "index.parse.total_kmers", "index repository total k-mer count mismatch");
        return HALA_ERR_FORMAT;
    }
    if (repository->distinct_kmers == 0U) {
        repository->distinct_kmers = (uint64_t)repository->bucket_count;
    } else if (repository->distinct_kmers != (uint64_t)repository->bucket_count) {
        hala_bio_index_repository_add_diagnostic(repository, HALA_ERR_FORMAT, "index.parse.distinct_kmers", "index repository distinct k-mer count mismatch");
        return HALA_ERR_FORMAT;
    }
    status = hala_bio_index_repository_rebuild_slots(repository);
    if (status != HALA_OK) {
        return status;
    }
    {
        const char* skipped_kmers = hala_bio_metadata_get_impl(
            repository->metadata,
            repository->metadata_count,
            "skipped_kmers");
        if (skipped_kmers && skipped_kmers[0] != '\0') {
            (void)hala_bio_parse_u64_span(
                skipped_kmers,
                strlen(skipped_kmers),
                &preserved_skipped_kmers);
        }
    }
    return hala_bio_index_repository_refresh_metadata(
        repository,
        NULL,
        preserved_skipped_kmers);
}

HALA_EXPORT hala_status_t hala_bio_index_repository_read_file(
    hala_bio_index_repository_t* repository,
    const char* path)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;

    if (!repository || !path) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_read_text_file(path, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_index_repository_read_memory(repository, data, len, path);
    hala_free(data);
    return status;
}

HALA_EXPORT hala_bio_variant_result_package_t hala_bio_variant_result_package_init(void) {
    hala_bio_variant_result_package_t package_info;
    hala_bio_variant_result_package_reset_in_place(&package_info);
    return package_info;
}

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
    const char* precision_name)
{
    if (!package_info) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_copy_text(package_info->asset_id, sizeof(package_info->asset_id), asset_id);
    hala_bio_copy_text(package_info->asset_version, sizeof(package_info->asset_version), asset_version);
    package_info->source_format = source_format;
    hala_bio_copy_text(package_info->package_name, sizeof(package_info->package_name), package_name);
    hala_bio_copy_text(package_info->reference_name, sizeof(package_info->reference_name), reference_name);
    hala_bio_copy_text(package_info->schema_version, sizeof(package_info->schema_version), schema_version);
    hala_bio_copy_text(package_info->unit_name, sizeof(package_info->unit_name), unit_name);
    hala_bio_copy_text(package_info->encoding_name, sizeof(package_info->encoding_name), encoding_name);
    hala_bio_copy_text(package_info->precision_name, sizeof(package_info->precision_name), precision_name);
    return hala_bio_variant_result_package_refresh_metadata(package_info);
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_set_metadata(
    hala_bio_variant_result_package_t* package_info,
    const char* key,
    const char* value)
{
    if (!package_info) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, key, value);
}

HALA_EXPORT const char* hala_bio_variant_result_package_get_metadata(
    const hala_bio_variant_result_package_t* package_info,
    const char* key)
{
    if (!package_info) {
        return NULL;
    }
    return hala_bio_metadata_get_impl(package_info->metadata, package_info->metadata_count, key);
}

HALA_EXPORT int32_t hala_bio_variant_result_package_metadata_count(
    const hala_bio_variant_result_package_t* package_info)
{
    return package_info ? package_info->metadata_count : 0;
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_variant_result_package_metadata_get(
    const hala_bio_variant_result_package_t* package_info,
    int32_t index)
{
    if (!package_info) {
        return NULL;
    }
    return hala_bio_metadata_entry_get_impl(package_info->metadata, package_info->metadata_count, index);
}

HALA_EXPORT const hala_bio_metadata_entry_t* hala_bio_variant_result_package_metadata_find(
    const hala_bio_variant_result_package_t* package_info,
    const char* key)
{
    if (!package_info) {
        return NULL;
    }
    return hala_bio_metadata_entry_find_impl(package_info->metadata, package_info->metadata_count, key);
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_add_diagnostic(
    hala_bio_variant_result_package_t* package_info,
    hala_status_t status,
    const char* tag,
    const char* message)
{
    if (!package_info) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_diag_add_impl(package_info->diagnostics, &package_info->diagnostic_count, HALA_BIO_DIAGNOSTIC_MAX, status, tag, message);
}

HALA_EXPORT int32_t hala_bio_variant_result_package_diagnostic_count(
    const hala_bio_variant_result_package_t* package_info)
{
    return package_info ? package_info->diagnostic_count : 0;
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_variant_result_package_diagnostic_get(
    const hala_bio_variant_result_package_t* package_info,
    int32_t index)
{
    if (!package_info) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_get_impl(package_info->diagnostics, package_info->diagnostic_count, index);
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_variant_result_package_diagnostic_find(
    const hala_bio_variant_result_package_t* package_info,
    const char* tag)
{
    if (!package_info) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_find_impl(package_info->diagnostics, package_info->diagnostic_count, tag);
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_write_memory(
    const hala_bio_variant_result_package_t* package_info,
    char** out_data,
    size_t* out_len)
{
    hala_bio_text_builder_t builder = { 0 };
    hala_status_t status;

    if (!package_info || !out_data || !out_len) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    *out_len = 0U;
    status = hala_bio_builder_append_fmt(
        &builder,
        "%s\n@asset_id\t%s\n@asset_version\t%s\n@source_format\t%s\n@package_name\t%s\n@reference_name\t%s\n@schema_version\t%s\n@unit_name\t%s\n@encoding_name\t%s\n@precision_name\t%s\n",
        HALA_BIO_VARIANT_PACKAGE_MAGIC,
        package_info->asset_id,
        package_info->asset_version,
        hala_bio_format_name(package_info->source_format),
        package_info->package_name,
        package_info->reference_name,
        package_info->schema_version,
        package_info->unit_name,
        package_info->encoding_name,
        package_info->precision_name);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    status = hala_bio_append_metadata_lines(&builder, package_info->metadata, package_info->metadata_count);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    status = hala_bio_append_diagnostic_lines(&builder, package_info->diagnostics, package_info->diagnostic_count);
    if (status != HALA_OK) {
        hala_bio_builder_free(&builder);
        return status;
    }
    *out_data = builder.data;
    *out_len = builder.size;
    builder.data = NULL;
    builder.size = 0U;
    builder.capacity = 0U;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_write_file(
    const hala_bio_variant_result_package_t* package_info,
    const char* path)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status = hala_bio_variant_result_package_write_memory(package_info, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_write_text_file(path, data, len);
    hala_free(data);
    return status;
}

typedef struct {
    int32_t sample_count;
    int32_t header_line_count;
    bool    saw_header;
    char    reference_name[HALA_BIO_TEXT_MAX];
    char    format_version[HALA_BIO_VERSION_MAX];
    char    source_label[HALA_BIO_TEXT_MAX];
} hala_bio_variant_header_summary_t;

static hala_bio_variant_header_summary_t hala_bio_variant_header_summary_init(const char* default_version) {
    hala_bio_variant_header_summary_t summary;

    memset(&summary, 0, sizeof(summary));
    hala_bio_copy_text(summary.reference_name, sizeof(summary.reference_name), "unspecified");
    hala_bio_copy_text(summary.format_version, sizeof(summary.format_version), default_version);
    return summary;
}

static hala_status_t hala_bio_variant_parse_header_line(
    const char* ptr,
    size_t line_len,
    hala_bio_variant_header_summary_t* summary,
    bool* consumed)
{
    if (!ptr || !summary || !consumed) {
        return HALA_ERR_INVALID_ARG;
    }
    *consumed = false;
    if (line_len == 0U) {
        return HALA_OK;
    }
    if (line_len > 13U && memcmp(ptr, "##fileformat=", 13U) == 0) {
        hala_bio_copy_span(summary->format_version, sizeof(summary->format_version), ptr + 13U, line_len - 13U);
        ++summary->header_line_count;
        *consumed = true;
        return HALA_OK;
    }
    if (line_len > 9U && memcmp(ptr, "##source=", 9U) == 0) {
        hala_bio_copy_span(summary->source_label, sizeof(summary->source_label), ptr + 9U, line_len - 9U);
        ++summary->header_line_count;
        *consumed = true;
        return HALA_OK;
    }
    if (line_len > 12U && memcmp(ptr, "##reference=", 12U) == 0) {
        hala_bio_copy_span(summary->reference_name, sizeof(summary->reference_name), ptr + 12U, line_len - 12U);
        ++summary->header_line_count;
        *consumed = true;
        return HALA_OK;
    }
    if (line_len >= 6U && memcmp(ptr, "#CHROM", 6U) == 0) {
        const char* fields[32];
        size_t field_lens[32];
        int32_t field_count = 0;
        hala_status_t status = hala_bio_split_tabs(ptr, line_len, fields, field_lens, 32, &field_count);

        if (status != HALA_OK || field_count < 8) {
            return HALA_ERR_FORMAT;
        }
        summary->sample_count = (field_count > 9) ? (field_count - 9) : 0;
        summary->saw_header = true;
        ++summary->header_line_count;
        *consumed = true;
        return HALA_OK;
    }
    if (ptr[0] == '#') {
        ++summary->header_line_count;
        *consumed = true;
    }
    return HALA_OK;
}

static hala_status_t hala_bio_variant_parse_header_text(
    const char* data,
    size_t len,
    hala_bio_variant_header_summary_t* summary)
{
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;

    if (!data || !summary) {
        return HALA_ERR_INVALID_ARG;
    }
    while (hala_bio_next_line(data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        bool consumed = false;
        hala_status_t status;

        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U) {
            continue;
        }
        status = hala_bio_variant_parse_header_line(ptr, line_len, summary, &consumed);
        if (status != HALA_OK) {
            return status;
        }
        if (!consumed) {
            return HALA_ERR_FORMAT;
        }
    }
    return HALA_OK;
}

static uint32_t hala_bio_read_u32_le(const unsigned char* ptr) {
    if (!ptr) {
        return 0U;
    }
    return ((uint32_t)ptr[0]) |
           ((uint32_t)ptr[1] << 8U) |
           ((uint32_t)ptr[2] << 16U) |
           ((uint32_t)ptr[3] << 24U);
}

static hala_status_t hala_bio_variant_result_package_bridge_vcf(
    hala_bio_variant_result_package_t* package_info,
    const char* data,
    size_t len,
    const char* source_name)
{
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;
    int32_t record_count = 0;
    char package_name[HALA_BIO_TEXT_MAX];
    hala_bio_variant_header_summary_t header = hala_bio_variant_header_summary_init("VCFv4.x");
    hala_status_t status;

    if (!package_info || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_variant_result_package_reset_in_place(package_info);
    hala_bio_basename_stem(source_name, package_name, sizeof(package_name));
    if (package_name[0] == '\0') {
        hala_bio_copy_text(package_name, sizeof(package_name), "vcf_bridge_package");
    }
    while (hala_bio_next_line(data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        bool consumed = false;

        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U) {
            continue;
        }
        status = hala_bio_variant_parse_header_line(ptr, line_len, &header, &consumed);
        if (status != HALA_OK) {
            return status;
        }
        if (consumed) {
            continue;
        }
        ++record_count;
    }
    if (!header.saw_header || record_count <= 0) {
        hala_bio_variant_result_package_add_diagnostic(
            package_info,
            HALA_ERR_FORMAT,
            "variant.bridge.vcf",
            "raw VCF bridge requires a valid #CHROM header and at least one variant record");
        return HALA_ERR_FORMAT;
    }
    status = hala_bio_variant_result_package_set_schema(
        package_info,
        NULL,
        NULL,
        HALA_BIO_FORMAT_VCF,
        package_name,
        header.reference_name,
        HALA_BIO_FOUNDATION_VERSION,
        "variant_call",
        "vcf_text",
        "phred_qual");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_set_metadata(package_info, "workflow_lane", "variation_and_expression_analysis");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_set_metadata(package_info, "bridge_source_format", hala_bio_format_name(HALA_BIO_FORMAT_VCF));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_set_metadata(package_info, "bridge_scope", "raw_vcf_to_variant_result_package");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_set_metadata(package_info, "vcf_version", header.format_version);
    if (status != HALA_OK) {
        return status;
    }
    if (header.source_label[0] != '\0') {
        status = hala_bio_variant_result_package_set_metadata(package_info, "calling_pipeline", header.source_label);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (source_name && source_name[0] != '\0') {
        status = hala_bio_variant_result_package_set_metadata(package_info, "source_name", source_name);
        if (status != HALA_OK) {
            return status;
        }
    }
    status = hala_bio_metadata_set_i32_impl(
        package_info->metadata,
        &package_info->metadata_count,
        HALA_BIO_METADATA_MAX,
        "variant_record_count",
        record_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(
        package_info->metadata,
        &package_info->metadata_count,
        HALA_BIO_METADATA_MAX,
        "sample_count",
        header.sample_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(
        package_info->metadata,
        &package_info->metadata_count,
        HALA_BIO_METADATA_MAX,
        "header_line_count",
        header.header_line_count);
    if (status != HALA_OK) {
        return status;
    }
    return hala_bio_variant_result_package_add_diagnostic(
        package_info,
        HALA_OK,
        "variant.bridge.completed",
        "raw VCF evidence was promoted into a formal variant result package");
}

static hala_status_t hala_bio_variant_result_package_bridge_bcf(
    hala_bio_variant_result_package_t* package_info,
    const void* data,
    size_t len,
    const char* source_name)
{
    const unsigned char* bytes = (const unsigned char*)data;
    hala_bio_variant_header_summary_t header = hala_bio_variant_header_summary_init("VCFv4.x");
    size_t header_text_len;
    size_t offset;
    int32_t record_count = 0;
    char package_name[HALA_BIO_TEXT_MAX];
    char bcf_version[HALA_BIO_VERSION_MAX];
    hala_status_t status;

    if (!package_info || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_variant_result_package_reset_in_place(package_info);
    if (len < 9U || memcmp(data, "BCF", 3U) != 0) {
        hala_bio_variant_result_package_add_diagnostic(
            package_info,
            HALA_ERR_FORMAT,
            "variant.bridge.bcf",
            "raw BCF bridge requires a valid BCF magic header");
        return HALA_ERR_FORMAT;
    }
    header_text_len = (size_t)hala_bio_read_u32_le(bytes + 5U);
    if (header_text_len == 0U || header_text_len > (len - 9U)) {
        hala_bio_variant_result_package_add_diagnostic(
            package_info,
            HALA_ERR_FORMAT,
            "variant.bridge.bcf",
            "raw BCF bridge requires a valid header text block");
        return HALA_ERR_FORMAT;
    }
    hala_bio_basename_stem(source_name, package_name, sizeof(package_name));
    if (package_name[0] == '\0') {
        hala_bio_copy_text(package_name, sizeof(package_name), "bcf_bridge_package");
    }
    if (header_text_len > 0U) {
        size_t parse_len = header_text_len;

        if (((const char*)bytes)[9U + parse_len - 1U] == '\0') {
            --parse_len;
        }
        status = hala_bio_variant_parse_header_text((const char*)bytes + 9U, parse_len, &header);
        if (status != HALA_OK) {
            hala_bio_variant_result_package_add_diagnostic(
                package_info,
                status,
                "variant.bridge.bcf",
                "raw BCF bridge could not parse the embedded VCF header text");
            return status;
        }
    }
    offset = 9U + header_text_len;
    while (offset < len) {
        uint32_t shared_len;
        uint32_t indiv_len;
        size_t block_len;

        if ((len - offset) < 8U) {
            hala_bio_variant_result_package_add_diagnostic(
                package_info,
                HALA_ERR_FORMAT,
                "variant.bridge.bcf",
                "raw BCF bridge encountered a truncated variant record header");
            return HALA_ERR_FORMAT;
        }
        shared_len = hala_bio_read_u32_le(bytes + offset);
        indiv_len = hala_bio_read_u32_le(bytes + offset + 4U);
        block_len = (size_t)shared_len + (size_t)indiv_len;
        if (block_len < (size_t)shared_len || block_len > (len - offset - 8U)) {
            hala_bio_variant_result_package_add_diagnostic(
                package_info,
                HALA_ERR_FORMAT,
                "variant.bridge.bcf",
                "raw BCF bridge encountered a truncated variant record payload");
            return HALA_ERR_FORMAT;
        }
        if (record_count == 0x7fffffff) {
            hala_bio_variant_result_package_add_diagnostic(
                package_info,
                HALA_ERR_OVERFLOW,
                "variant.bridge.bcf",
                "raw BCF bridge record count overflowed the package metadata limits");
            return HALA_ERR_OVERFLOW;
        }
        offset += 8U + block_len;
        ++record_count;
    }
    if (!header.saw_header || record_count <= 0) {
        hala_bio_variant_result_package_add_diagnostic(
            package_info,
            HALA_ERR_FORMAT,
            "variant.bridge.bcf",
            "raw BCF bridge requires an embedded #CHROM header and at least one variant record");
        return HALA_ERR_FORMAT;
    }
    snprintf(
        bcf_version,
        sizeof(bcf_version),
        "BCFv%u.%u",
        (unsigned int)bytes[3],
        (unsigned int)bytes[4]);
    status = hala_bio_variant_result_package_set_schema(
        package_info,
        NULL,
        NULL,
        HALA_BIO_FORMAT_BCF,
        package_name,
        header.reference_name,
        HALA_BIO_FOUNDATION_VERSION,
        "variant_call",
        "bcf_binary",
        "phred_qual");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_set_metadata(package_info, "workflow_lane", "variation_and_expression_analysis");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_set_metadata(package_info, "bridge_source_format", hala_bio_format_name(HALA_BIO_FORMAT_BCF));
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_set_metadata(package_info, "bridge_scope", "raw_bcf_to_variant_result_package");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_set_metadata(package_info, "vcf_version", header.format_version);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_set_metadata(package_info, "bcf_version", bcf_version);
    if (status != HALA_OK) {
        return status;
    }
    if (header.source_label[0] != '\0') {
        status = hala_bio_variant_result_package_set_metadata(package_info, "calling_pipeline", header.source_label);
        if (status != HALA_OK) {
            return status;
        }
    }
    if (source_name && source_name[0] != '\0') {
        status = hala_bio_variant_result_package_set_metadata(package_info, "source_name", source_name);
        if (status != HALA_OK) {
            return status;
        }
    }
    status = hala_bio_metadata_set_i32_impl(
        package_info->metadata,
        &package_info->metadata_count,
        HALA_BIO_METADATA_MAX,
        "variant_record_count",
        record_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(
        package_info->metadata,
        &package_info->metadata_count,
        HALA_BIO_METADATA_MAX,
        "sample_count",
        header.sample_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_metadata_set_i32_impl(
        package_info->metadata,
        &package_info->metadata_count,
        HALA_BIO_METADATA_MAX,
        "header_line_count",
        header.header_line_count);
    if (status != HALA_OK) {
        return status;
    }
    return hala_bio_variant_result_package_add_diagnostic(
        package_info,
        HALA_OK,
        "variant.bridge.completed",
        "raw BCF evidence was promoted into a formal variant result package");
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_bridge_memory(
    hala_bio_variant_result_package_t* package_info,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name)
{
    hala_bio_format_t format;

    if (!package_info || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    format = (format_hint != HALA_BIO_FORMAT_UNKNOWN) ? format_hint : hala_bio_detect_format_memory(data, len);
    if (format == HALA_BIO_FORMAT_VCF) {
        return hala_bio_variant_result_package_bridge_vcf(package_info, (const char*)data, len, source_name);
    }
    if (format == HALA_BIO_FORMAT_BCF) {
        return hala_bio_variant_result_package_bridge_bcf(package_info, data, len, source_name);
    }
    hala_bio_variant_result_package_reset_in_place(package_info);
    hala_bio_variant_result_package_add_diagnostic(
        package_info,
        HALA_ERR_NOT_IMPLEMENTED,
        "variant.bridge.unsupported",
        "raw variant bridge only supports VCF and BCF inputs during foundation freeze");
    return HALA_ERR_NOT_IMPLEMENTED;
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_bridge_file(
    hala_bio_variant_result_package_t* package_info,
    const char* path,
    hala_bio_format_t format_hint)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;
    hala_bio_format_t detected = format_hint;

    if (!package_info || !path) {
        return HALA_ERR_INVALID_ARG;
    }
    if (detected == HALA_BIO_FORMAT_UNKNOWN) {
        detected = hala_bio_detect_format_extension(path);
    }
    status = hala_bio_read_text_file(path, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_bridge_memory(package_info, data, len, detected, path);
    hala_free(data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_read_memory(
    hala_bio_variant_result_package_t* package_info,
    const void* data,
    size_t len,
    const char* source_name)
{
    hala_bio_line_view_t line;
    size_t offset = 0U;
    int64_t line_no = 0;
    bool saw_magic = false;
    hala_status_t status = HALA_OK;

    (void)source_name;
    if (!package_info || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_variant_result_package_reset_in_place(package_info);
    while (hala_bio_next_line((const char*)data, len, &offset, &line_no, &line)) {
        const char* ptr = line.ptr;
        size_t line_len = line.len;
        const char* fields[16];
        size_t field_lens[16];
        int32_t field_count = 0;

        hala_bio_trim_view(&ptr, &line_len);
        if (line_len == 0U) {
            continue;
        }
        if (!saw_magic) {
            if (!hala_bio_span_equals(ptr, line_len, HALA_BIO_VARIANT_PACKAGE_MAGIC)) {
                status = HALA_ERR_FORMAT;
                break;
            }
            saw_magic = true;
            continue;
        }
        status = hala_bio_split_tabs(ptr, line_len, fields, field_lens, 16, &field_count);
        if (status != HALA_OK || field_count < 2) {
            status = HALA_ERR_FORMAT;
            break;
        }
        if (hala_bio_span_equals(fields[0], field_lens[0], "@asset_id")) {
            hala_bio_copy_span(package_info->asset_id, sizeof(package_info->asset_id), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@asset_version")) {
            hala_bio_copy_span(package_info->asset_version, sizeof(package_info->asset_version), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@source_format")) {
            package_info->source_format = hala_bio_format_from_span(fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@package_name")) {
            hala_bio_copy_span(package_info->package_name, sizeof(package_info->package_name), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@reference_name")) {
            hala_bio_copy_span(package_info->reference_name, sizeof(package_info->reference_name), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@schema_version")) {
            hala_bio_copy_span(package_info->schema_version, sizeof(package_info->schema_version), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@unit_name")) {
            hala_bio_copy_span(package_info->unit_name, sizeof(package_info->unit_name), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@encoding_name")) {
            hala_bio_copy_span(package_info->encoding_name, sizeof(package_info->encoding_name), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@precision_name")) {
            hala_bio_copy_span(package_info->precision_name, sizeof(package_info->precision_name), fields[1], field_lens[1]);
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@metadata")) {
            char key[HALA_BIO_ID_MAX];
            char value[HALA_BIO_TEXT_MAX];
            if (field_count != 3) {
                status = HALA_ERR_FORMAT;
                break;
            }
            hala_bio_copy_span(key, sizeof(key), fields[1], field_lens[1]);
            hala_bio_copy_span(value, sizeof(value), fields[2], field_lens[2]);
            status = hala_bio_metadata_set_impl(package_info->metadata, &package_info->metadata_count, HALA_BIO_METADATA_MAX, key, value);
            if (status != HALA_OK) {
                break;
            }
        } else if (hala_bio_span_equals(fields[0], field_lens[0], "@diagnostic")) {
            int64_t timestamp_us = 0;
            int32_t parsed_status = 0;
            char tag[HALA_BIO_ID_MAX];
            char message[HALA_BIO_TEXT_MAX];
            if (field_count != 5) {
                status = HALA_ERR_FORMAT;
                break;
            }
            status = hala_bio_parse_i64_span(fields[1], field_lens[1], &timestamp_us);
            if (status != HALA_OK) {
                break;
            }
            status = hala_bio_parse_i32_span(fields[2], field_lens[2], &parsed_status);
            if (status != HALA_OK) {
                break;
            }
            hala_bio_copy_span(tag, sizeof(tag), fields[3], field_lens[3]);
            hala_bio_copy_span(message, sizeof(message), fields[4], field_lens[4]);
            status = hala_bio_diag_add_full_impl(
                package_info->diagnostics,
                &package_info->diagnostic_count,
                HALA_BIO_DIAGNOSTIC_MAX,
                timestamp_us,
                (hala_status_t)parsed_status,
                tag,
                message);
            if (status != HALA_OK) {
                break;
            }
        } else {
            status = HALA_ERR_FORMAT;
            break;
        }
    }
    if (status != HALA_OK) {
        hala_bio_diag_add_impl(package_info->diagnostics, &package_info->diagnostic_count, HALA_BIO_DIAGNOSTIC_MAX, status, "variant_package.parse", "variant result package parsing failed");
        return status;
    }
    if (!saw_magic) {
        return HALA_ERR_FORMAT;
    }
    return hala_bio_variant_result_package_refresh_metadata(package_info);
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_read_file(
    hala_bio_variant_result_package_t* package_info,
    const char* path)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;

    if (!package_info || !path) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_read_text_file(path, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_read_memory(package_info, data, len, path);
    hala_free(data);
    return status;
}

static void hala_bio_input_route_fill_defaults(hala_bio_input_route_t* route, hala_bio_format_t format) {
    const hala_bio_format_capability_t* capability = hala_bio_format_capability(format);
    const hala_bio_input_route_contract_t* contract = hala_bio_input_route_contract_find(format);
    int32_t i;

    route->format = format;
    route->read_level = capability->read_level;
    route->write_level = capability->write_level;
    route->molecule = HALA_BIO_MOLECULE_UNKNOWN;
    if (!contract) {
        return;
    }
    route->read_level = contract->read_level;
    route->write_level = contract->write_level;
    route->object_kind = contract->object_kind;
    route->asset_kind = contract->asset_kind;
    route->promoted_object_kind = contract->promoted_object_kind;
    route->promoted_asset_kind = contract->promoted_asset_kind;
    route->commitment = contract->commitment;
    route->formal_asset = contract->formal_asset;
    route->external_bridge_required = contract->external_bridge_required;
    route->workflow_lane_count = contract->workflow_lane_count;
    if (contract->route_id) {
        hala_bio_copy_text(route->route_id, sizeof(route->route_id), contract->route_id);
    }
    for (i = 0; i < contract->workflow_lane_count && i < HALA_BIO_WORKFLOW_ID_MAX; ++i) {
        route->workflow_lanes[i] = contract->workflow_lanes[i];
    }
    if (contract->diagnostic_tag) {
        hala_bio_copy_text(route->diagnostic_tag, sizeof(route->diagnostic_tag), contract->diagnostic_tag);
    }
    if (contract->diagnostic_message) {
        hala_bio_copy_text(
            route->diagnostic_message,
            sizeof(route->diagnostic_message),
            contract->diagnostic_message);
    }
}

HALA_EXPORT hala_bio_input_route_t hala_bio_input_route_init(void) {
    hala_bio_input_route_t route;
    hala_bio_input_route_reset_in_place(&route);
    return route;
}

HALA_EXPORT hala_status_t hala_bio_input_route_memory(
    hala_bio_input_route_t* route,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name)
{
    hala_bio_format_t format;

    if (!route || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_input_route_reset_in_place(route);
    hala_bio_copy_text(route->source_name, sizeof(route->source_name), source_name);
    format = (format_hint != HALA_BIO_FORMAT_UNKNOWN) ? format_hint : hala_bio_detect_format_memory(data, len);
    if (format == HALA_BIO_FORMAT_UNKNOWN) {
        hala_bio_copy_text(route->diagnostic_tag, sizeof(route->diagnostic_tag), "input.detect");
        hala_bio_copy_text(route->diagnostic_message, sizeof(route->diagnostic_message), "bio input format could not be detected");
        return HALA_ERR_FORMAT;
    }
    hala_bio_input_route_fill_defaults(route, format);
    if (format == HALA_BIO_FORMAT_FASTA || format == HALA_BIO_FORMAT_FASTQ) {
        hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
        hala_status_t status;
        int32_t i;
        if (!batch) {
            return HALA_ERR_ALLOC;
        }
        status = hala_bio_sequence_batch_read_memory(batch, data, len, format, source_name);
        if (status == HALA_OK) {
            hala_bio_copy_text(route->asset_id, sizeof(route->asset_id), batch->asset_id);
            hala_bio_copy_text(route->asset_version, sizeof(route->asset_version), batch->asset_version);
            for (i = 0; i < batch->record_count; ++i) {
                if (batch->records[i].molecule != HALA_BIO_MOLECULE_UNKNOWN) {
                    route->molecule = batch->records[i].molecule;
                    break;
                }
            }
        }
        hala_bio_sequence_batch_destroy(batch);
        return status;
    }
    if (format == HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO) {
        hala_bio_index_repository_t* repository = hala_bio_index_repository_create(1);
        hala_status_t status;
        if (!repository) {
            return HALA_ERR_ALLOC;
        }
        status = hala_bio_index_repository_read_memory(repository, data, len, source_name);
        if (status == HALA_OK) {
            hala_bio_copy_text(route->asset_id, sizeof(route->asset_id), repository->asset_id);
            hala_bio_copy_text(route->asset_version, sizeof(route->asset_version), repository->asset_version);
            hala_bio_copy_text(route->source_asset_id, sizeof(route->source_asset_id), repository->source_asset_id);
            hala_bio_copy_text(route->source_asset_version, sizeof(route->source_asset_version), repository->source_asset_version);
            route->molecule = repository->molecule;
        }
        hala_bio_index_repository_destroy(repository);
        return status;
    }
    if (format == HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY) {
        hala_bio_sample_metadata_directory_t* directory = hala_bio_sample_metadata_directory_create();
        hala_status_t status;
        if (!directory) {
            return HALA_ERR_ALLOC;
        }
        status = hala_bio_sample_metadata_directory_read_memory(directory, data, len, source_name);
        if (status == HALA_OK) {
            hala_bio_copy_text(route->asset_id, sizeof(route->asset_id), directory->asset_id);
            hala_bio_copy_text(route->asset_version, sizeof(route->asset_version), directory->asset_version);
        }
        hala_bio_sample_metadata_directory_destroy(directory);
        return status;
    }
    if (format == HALA_BIO_FORMAT_QC_REPORT) {
        hala_bio_qc_report_t report;
        hala_bio_qc_report_reset_in_place(&report);
        hala_status_t status = hala_bio_qc_report_read_memory(&report, data, len, source_name);
        if (status == HALA_OK) {
            hala_bio_copy_text(route->asset_id, sizeof(route->asset_id), report.asset_id);
            hala_bio_copy_text(route->asset_version, sizeof(route->asset_version), report.asset_version);
            hala_bio_copy_text(route->source_asset_id, sizeof(route->source_asset_id), report.source_asset_id);
            hala_bio_copy_text(route->source_asset_version, sizeof(route->source_asset_version), report.source_asset_version);
            route->molecule = report.dominant_molecule;
        }
        return status;
    }
    if (format == HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE) {
        hala_bio_variant_result_package_t package_info;
        hala_bio_variant_result_package_reset_in_place(&package_info);
        hala_status_t status = hala_bio_variant_result_package_read_memory(&package_info, data, len, source_name);
        if (status == HALA_OK) {
            hala_bio_copy_text(route->asset_id, sizeof(route->asset_id), package_info.asset_id);
            hala_bio_copy_text(route->asset_version, sizeof(route->asset_version), package_info.asset_version);
        }
        return status;
    }
    if (format == HALA_BIO_FORMAT_FASTA_INDEX || format == HALA_BIO_FORMAT_GZIP_INDEX) {
        hala_bio_index_repository_t* repository = hala_bio_index_repository_create(5);
        hala_status_t status;
        if (!repository) {
            return HALA_ERR_ALLOC;
        }
        status = hala_bio_index_repository_bridge_memory(repository, data, len, format, source_name);
        if (status == HALA_OK) {
            hala_bio_copy_text(route->asset_id, sizeof(route->asset_id), repository->asset_id);
            hala_bio_copy_text(route->asset_version, sizeof(route->asset_version), repository->asset_version);
            hala_bio_copy_text(route->source_asset_id, sizeof(route->source_asset_id), repository->source_asset_id);
            hala_bio_copy_text(route->source_asset_version, sizeof(route->source_asset_version), repository->source_asset_version);
            route->molecule = repository->molecule;
        }
        hala_bio_index_repository_destroy(repository);
        return status;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_input_route_file(
    hala_bio_input_route_t* route,
    const char* path,
    hala_bio_format_t format_hint)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;
    hala_bio_format_t detected = format_hint;

    if (!route || !path) {
        return HALA_ERR_INVALID_ARG;
    }
    if (detected == HALA_BIO_FORMAT_UNKNOWN) {
        detected = hala_bio_detect_format_extension(path);
    }
    status = hala_bio_read_text_file(path, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_input_route_memory(route, data, len, detected, path);
    hala_free(data);
    return status;
}

HALA_EXPORT hala_bio_intake_bundle_t hala_bio_intake_bundle_init(void) {
    hala_bio_intake_bundle_t bundle;

    hala_bio_intake_bundle_reset_in_place(&bundle);
    return bundle;
}

HALA_EXPORT hala_bio_intake_asset_status_t hala_bio_intake_asset_status_init(void) {
    hala_bio_intake_asset_status_t status;

    memset(&status, 0, sizeof(status));
    status.status = HALA_ERR_STATE;
    return status;
}

HALA_EXPORT hala_status_t hala_bio_sequence_public_delivery_coverage_write_memory(
    char** out_data,
    size_t* out_len)
{
    size_t len;
    char* text;

    if (!out_data || !out_len) {
        return HALA_ERR_INVALID_ARG;
    }
    len = strlen(g_hala_bio_public_delivery_coverage_json);
    text = (char*)hala_alloc(len + 1U);
    if (!text) {
        *out_data = NULL;
        *out_len = 0U;
        return HALA_ERR_ALLOC;
    }
    memcpy(text, g_hala_bio_public_delivery_coverage_json, len + 1U);
    *out_data = text;
    *out_len = len;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sequence_public_delivery_coverage_write_file(
    const char* path)
{
    return hala_bio_write_text_file(
        path,
        g_hala_bio_public_delivery_coverage_json,
        strlen(g_hala_bio_public_delivery_coverage_json));
}

HALA_EXPORT hala_status_t hala_bio_sequence_public_freeze_readiness_report_write_memory(
    char** out_data,
    size_t* out_len)
{
    size_t len;
    char* text;

    if (!out_data || !out_len) {
        return HALA_ERR_INVALID_ARG;
    }
    len = strlen(g_hala_bio_public_freeze_readiness_report_json);
    text = (char*)hala_alloc(len + 1U);
    if (!text) {
        *out_data = NULL;
        *out_len = 0U;
        return HALA_ERR_ALLOC;
    }
    memcpy(text, g_hala_bio_public_freeze_readiness_report_json, len + 1U);
    *out_data = text;
    *out_len = len;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sequence_public_freeze_readiness_report_write_file(
    const char* path)
{
    return hala_bio_write_text_file(
        path,
        g_hala_bio_public_freeze_readiness_report_json,
        strlen(g_hala_bio_public_freeze_readiness_report_json));
}

HALA_EXPORT hala_status_t hala_bio_sequence_public_workspace_entry_write_memory(
    char** out_data,
    size_t* out_len)
{
    size_t len;
    char* text;

    if (!out_data || !out_len) {
        return HALA_ERR_INVALID_ARG;
    }
    len = strlen(g_hala_bio_public_workspace_entry_json);
    text = (char*)hala_alloc(len + 1U);
    if (!text) {
        *out_data = NULL;
        *out_len = 0U;
        return HALA_ERR_ALLOC;
    }
    memcpy(text, g_hala_bio_public_workspace_entry_json, len + 1U);
    *out_data = text;
    *out_len = len;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sequence_public_workspace_entry_write_file(
    const char* path)
{
    return hala_bio_write_text_file(
        path,
        g_hala_bio_public_workspace_entry_json,
        strlen(g_hala_bio_public_workspace_entry_json));
}

HALA_EXPORT void hala_bio_intake_bundle_clear(hala_bio_intake_bundle_t* bundle) {
    if (!bundle) {
        return;
    }
    if (bundle->sequence_batch) {
        hala_bio_sequence_batch_destroy(bundle->sequence_batch);
    }
    if (bundle->sample_metadata_directory) {
        hala_bio_sample_metadata_directory_destroy(bundle->sample_metadata_directory);
    }
    if (bundle->index_repository) {
        hala_bio_index_repository_destroy(bundle->index_repository);
    }
    hala_bio_intake_bundle_reset_in_place(bundle);
}

HALA_EXPORT hala_status_t hala_bio_intake_bundle_add_diagnostic(
    hala_bio_intake_bundle_t* bundle,
    hala_status_t status,
    const char* tag,
    const char* message)
{
    if (!bundle) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_bio_diag_add_impl(bundle->diagnostics, &bundle->diagnostic_count, HALA_BIO_DIAGNOSTIC_MAX, status, tag, message);
}

HALA_EXPORT int32_t hala_bio_intake_bundle_diagnostic_count(
    const hala_bio_intake_bundle_t* bundle)
{
    return bundle ? bundle->diagnostic_count : 0;
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_intake_bundle_diagnostic_get(
    const hala_bio_intake_bundle_t* bundle,
    int32_t index)
{
    if (!bundle) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_get_impl(bundle->diagnostics, bundle->diagnostic_count, index);
}

HALA_EXPORT const hala_bio_diagnostic_entry_t* hala_bio_intake_bundle_diagnostic_find(
    const hala_bio_intake_bundle_t* bundle,
    const char* tag)
{
    if (!bundle) {
        return NULL;
    }
    return hala_bio_diagnostic_entry_find_impl(bundle->diagnostics, bundle->diagnostic_count, tag);
}

static void hala_bio_intake_asset_status_set_missing(
    hala_bio_intake_asset_status_t* status,
    hala_bio_object_kind_t object_kind,
    hala_bio_asset_kind_t asset_kind,
    hala_bio_format_t format,
    const char* tag,
    const char* message)
{
    const hala_bio_formal_object_contract_t* contract;

    if (!status) {
        return;
    }
    *status = hala_bio_intake_asset_status_init();
    status->object_kind = object_kind;
    status->asset_kind = asset_kind;
    status->format = format;
    status->formal_asset = true;
    contract = hala_bio_formal_object_contract_find(object_kind);
    status->commitment = contract ? contract->commitment : HALA_BIO_COMMITMENT_PUBLIC_FREEZE;
    hala_bio_copy_text(status->diagnostic_tag, sizeof(status->diagnostic_tag), tag);
    hala_bio_copy_text(status->diagnostic_message, sizeof(status->diagnostic_message), message);
}

static void hala_bio_intake_asset_status_fill_sequence_batch(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_intake_asset_status_t* status)
{
    if (!batch) {
        hala_bio_intake_asset_status_set_missing(
            status,
            HALA_BIO_OBJECT_SEQUENCE_BATCH,
            HALA_BIO_ASSET_SEQUENCE_BATCH,
            HALA_BIO_FORMAT_UNKNOWN,
            "intake.asset.sequence_batch.missing",
            "sequence batch is not materialized in this intake bundle");
        return;
    }
    *status = hala_bio_intake_asset_status_init();
    status->object_kind = HALA_BIO_OBJECT_SEQUENCE_BATCH;
    status->asset_kind = HALA_BIO_ASSET_SEQUENCE_BATCH;
    status->format = hala_bio_sequence_batch_canonical_format(batch);
    status->commitment = HALA_BIO_COMMITMENT_PUBLIC_FREEZE;
    status->ready = true;
    status->formal_asset = true;
    status->status = HALA_OK;
    status->item_count = batch->record_count;
    status->total_bases = hala_bio_sequence_batch_total_bases(batch);
    status->metadata_count = batch->metadata_count;
    status->diagnostic_count = batch->diagnostic_count;
    hala_bio_copy_text(status->asset_id, sizeof(status->asset_id), batch->asset_id);
    hala_bio_copy_text(status->asset_version, sizeof(status->asset_version), batch->asset_version);
    hala_bio_copy_text(status->workspace_path, sizeof(status->workspace_path), batch->source_uri);
    hala_bio_copy_text(status->diagnostic_tag, sizeof(status->diagnostic_tag), "intake.asset.sequence_batch.ready");
    hala_bio_copy_text(
        status->diagnostic_message,
        sizeof(status->diagnostic_message),
        "sequence batch is materialized as a formal intake asset");
}

static void hala_bio_intake_asset_status_fill_sample_metadata(
    const hala_bio_sample_metadata_directory_t* directory,
    hala_bio_intake_asset_status_t* status)
{
    int32_t i;
    int32_t entry_count = 0;

    if (!directory) {
        hala_bio_intake_asset_status_set_missing(
            status,
            HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
            HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY,
            HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY,
            "intake.asset.sample_metadata.missing",
            "sample metadata directory is not materialized in this intake bundle");
        return;
    }
    *status = hala_bio_intake_asset_status_init();
    status->object_kind = HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY;
    status->asset_kind = HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY;
    status->format = HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY;
    status->commitment = HALA_BIO_COMMITMENT_PUBLIC_FREEZE;
    status->ready = true;
    status->formal_asset = true;
    status->status = HALA_OK;
    status->item_count = directory->record_count;
    for (i = 0; i < directory->record_count; ++i) {
        entry_count += directory->records[i].entry_count;
    }
    status->metadata_count = entry_count;
    status->diagnostic_count = directory->diagnostic_count;
    hala_bio_copy_text(status->asset_id, sizeof(status->asset_id), directory->asset_id);
    hala_bio_copy_text(status->asset_version, sizeof(status->asset_version), directory->asset_version);
    hala_bio_copy_text(status->workspace_path, sizeof(status->workspace_path), directory->workspace_path);
    hala_bio_copy_text(status->diagnostic_tag, sizeof(status->diagnostic_tag), "intake.asset.sample_metadata.ready");
    hala_bio_copy_text(
        status->diagnostic_message,
        sizeof(status->diagnostic_message),
        "sample metadata directory is materialized as a formal intake asset");
}

static void hala_bio_intake_asset_status_fill_qc_report(
    const hala_bio_intake_bundle_t* bundle,
    hala_bio_intake_asset_status_t* status)
{
    const hala_bio_qc_report_t* report;

    if (!bundle || !bundle->qc_report_ready) {
        hala_bio_intake_asset_status_set_missing(
            status,
            HALA_BIO_OBJECT_QC_REPORT,
            HALA_BIO_ASSET_QC_REPORT,
            HALA_BIO_FORMAT_QC_REPORT,
            "intake.asset.qc_report.missing",
            "QC report is not materialized in this intake bundle");
        return;
    }
    report = &bundle->qc_report;
    *status = hala_bio_intake_asset_status_init();
    status->object_kind = HALA_BIO_OBJECT_QC_REPORT;
    status->asset_kind = HALA_BIO_ASSET_QC_REPORT;
    status->format = HALA_BIO_FORMAT_QC_REPORT;
    status->commitment = HALA_BIO_COMMITMENT_PUBLIC_FREEZE;
    status->ready = true;
    status->formal_asset = true;
    status->status = HALA_OK;
    status->item_count = report->total_records;
    status->total_bases = report->total_bases;
    status->metadata_count = report->metadata_count;
    status->diagnostic_count = report->diagnostic_count;
    hala_bio_copy_text(status->asset_id, sizeof(status->asset_id), report->asset_id);
    hala_bio_copy_text(status->asset_version, sizeof(status->asset_version), report->asset_version);
    hala_bio_copy_text(status->source_asset_id, sizeof(status->source_asset_id), report->source_asset_id);
    hala_bio_copy_text(status->source_asset_version, sizeof(status->source_asset_version), report->source_asset_version);
    hala_bio_copy_text(status->diagnostic_tag, sizeof(status->diagnostic_tag), "intake.asset.qc_report.ready");
    hala_bio_copy_text(
        status->diagnostic_message,
        sizeof(status->diagnostic_message),
        "QC report is materialized as a formal intake asset");
}

static void hala_bio_intake_asset_status_fill_index_repository(
    const hala_bio_index_repository_t* repository,
    hala_bio_intake_asset_status_t* status)
{
    if (!repository) {
        hala_bio_intake_asset_status_set_missing(
            status,
            HALA_BIO_OBJECT_INDEX_REPOSITORY,
            HALA_BIO_ASSET_INDEX_REPOSITORY,
            HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO,
            "intake.asset.index_repository.missing",
            "sequence index repository is not materialized in this intake bundle");
        return;
    }
    *status = hala_bio_intake_asset_status_init();
    status->object_kind = HALA_BIO_OBJECT_INDEX_REPOSITORY;
    status->asset_kind = HALA_BIO_ASSET_INDEX_REPOSITORY;
    status->format = HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO;
    status->commitment = HALA_BIO_COMMITMENT_PUBLIC_FREEZE;
    status->ready = true;
    status->formal_asset = true;
    status->status = HALA_OK;
    status->item_count = repository->bucket_count;
    status->total_bases = repository->total_bases;
    status->metadata_count = repository->metadata_count;
    status->diagnostic_count = repository->diagnostic_count;
    hala_bio_copy_text(status->asset_id, sizeof(status->asset_id), repository->asset_id);
    hala_bio_copy_text(status->asset_version, sizeof(status->asset_version), repository->asset_version);
    hala_bio_copy_text(status->source_asset_id, sizeof(status->source_asset_id), repository->source_asset_id);
    hala_bio_copy_text(status->source_asset_version, sizeof(status->source_asset_version), repository->source_asset_version);
    hala_bio_copy_text(status->build_trace, sizeof(status->build_trace), repository->build_trace);
    hala_bio_copy_text(status->diagnostic_tag, sizeof(status->diagnostic_tag), "intake.asset.index_repository.ready");
    hala_bio_copy_text(
        status->diagnostic_message,
        sizeof(status->diagnostic_message),
        "sequence index repository is materialized as a formal intake asset");
}

static void hala_bio_intake_asset_status_fill_variant_package(
    const hala_bio_intake_bundle_t* bundle,
    hala_bio_intake_asset_status_t* status)
{
    const hala_bio_variant_result_package_t* package_info;

    if (!bundle || !bundle->variant_result_package_ready) {
        hala_bio_intake_asset_status_set_missing(
            status,
            HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
            HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE,
            HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE,
            "intake.asset.variant_package.missing",
            "variant result package is not materialized in this intake bundle");
        return;
    }
    package_info = &bundle->variant_result_package;
    *status = hala_bio_intake_asset_status_init();
    status->object_kind = HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE;
    status->asset_kind = HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE;
    status->format = HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE;
    status->commitment = HALA_BIO_COMMITMENT_PUBLIC_FREEZE;
    status->ready = true;
    status->formal_asset = true;
    status->status = HALA_OK;
    status->metadata_count = package_info->metadata_count;
    status->diagnostic_count = package_info->diagnostic_count;
    hala_bio_copy_text(status->asset_id, sizeof(status->asset_id), package_info->asset_id);
    hala_bio_copy_text(status->asset_version, sizeof(status->asset_version), package_info->asset_version);
    hala_bio_copy_text(status->source_asset_id, sizeof(status->source_asset_id), package_info->package_name);
    hala_bio_copy_text(status->source_asset_version, sizeof(status->source_asset_version), package_info->schema_version);
    hala_bio_copy_text(status->diagnostic_tag, sizeof(status->diagnostic_tag), "intake.asset.variant_package.ready");
    hala_bio_copy_text(
        status->diagnostic_message,
        sizeof(status->diagnostic_message),
        "variant result package is materialized as a formal intake asset");
}

HALA_EXPORT int32_t hala_bio_intake_bundle_asset_status_count(
    const hala_bio_intake_bundle_t* bundle)
{
    (void)bundle;
    return 5;
}

HALA_EXPORT hala_status_t hala_bio_intake_bundle_asset_status_get(
    const hala_bio_intake_bundle_t* bundle,
    int32_t index,
    hala_bio_intake_asset_status_t* out_status)
{
    if (!bundle || !out_status) {
        return HALA_ERR_INVALID_ARG;
    }
    switch (index) {
        case 0:
            hala_bio_intake_asset_status_fill_sequence_batch(bundle->sequence_batch, out_status);
            return HALA_OK;
        case 1:
            hala_bio_intake_asset_status_fill_sample_metadata(bundle->sample_metadata_directory, out_status);
            return HALA_OK;
        case 2:
            hala_bio_intake_asset_status_fill_qc_report(bundle, out_status);
            return HALA_OK;
        case 3:
            hala_bio_intake_asset_status_fill_index_repository(bundle->index_repository, out_status);
            return HALA_OK;
        case 4:
            hala_bio_intake_asset_status_fill_variant_package(bundle, out_status);
            return HALA_OK;
        default:
            *out_status = hala_bio_intake_asset_status_init();
            return HALA_ERR_INDEX;
    }
}

HALA_EXPORT hala_status_t hala_bio_intake_bundle_asset_status_find(
    const hala_bio_intake_bundle_t* bundle,
    hala_bio_object_kind_t object_kind,
    hala_bio_intake_asset_status_t* out_status)
{
    int32_t i;

    if (!bundle || !out_status) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < hala_bio_intake_bundle_asset_status_count(bundle); ++i) {
        hala_status_t status = hala_bio_intake_bundle_asset_status_get(bundle, i, out_status);
        if (status != HALA_OK) {
            return status;
        }
        if (out_status->object_kind == object_kind) {
            return HALA_OK;
        }
    }
    *out_status = hala_bio_intake_asset_status_init();
    return HALA_ERR_INDEX;
}

HALA_EXPORT hala_status_t hala_bio_intake_bundle_require_asset(
    const hala_bio_intake_bundle_t* bundle,
    hala_bio_object_kind_t object_kind,
    hala_bio_intake_asset_status_t* out_status)
{
    hala_bio_intake_asset_status_t local_status;
    hala_status_t status;

    if (!out_status) {
        out_status = &local_status;
    }
    status = hala_bio_intake_bundle_asset_status_find(bundle, object_kind, out_status);
    if (status != HALA_OK) {
        return status;
    }
    return out_status->ready ? HALA_OK : HALA_ERR_STATE;
}

HALA_EXPORT hala_status_t hala_bio_intake_bundle_ingest_memory(
    hala_bio_intake_bundle_t* bundle,
    const void* data,
    size_t len,
    hala_bio_format_t format_hint,
    const char* source_name,
    int32_t requested_kmer_length)
{
    hala_status_t status;

    if (!bundle || !data) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_intake_bundle_clear(bundle);
    status = hala_bio_input_route_memory(&bundle->route, data, len, format_hint, source_name);
    if (bundle->route.diagnostic_tag[0] != '\0') {
        hala_bio_intake_bundle_add_diagnostic(
            bundle,
            status,
            bundle->route.diagnostic_tag,
            bundle->route.diagnostic_message);
    }
    if (status != HALA_OK) {
        return status;
    }
    switch (bundle->route.format) {
        case HALA_BIO_FORMAT_FASTA:
        case HALA_BIO_FORMAT_FASTQ:
        case HALA_BIO_FORMAT_SAM:
        case HALA_BIO_FORMAT_BAM:
        case HALA_BIO_FORMAT_CRAM: {
            const char* alignment_header_mode;
            int32_t selected_kmer_length;
            bool is_alignment_bridge =
                (bundle->route.format == HALA_BIO_FORMAT_SAM ||
                 bundle->route.format == HALA_BIO_FORMAT_BAM ||
                 bundle->route.format == HALA_BIO_FORMAT_CRAM);

            bundle->sequence_batch = hala_bio_sequence_batch_create();
            if (!bundle->sequence_batch) {
                return HALA_ERR_ALLOC;
            }
            status = hala_bio_sequence_batch_read_memory(
                bundle->sequence_batch,
                data,
                len,
                bundle->route.format,
                source_name);
            if (status != HALA_OK) {
                return status;
            }
            alignment_header_mode = hala_bio_sequence_batch_get_metadata(
                bundle->sequence_batch,
                "alignment_header_mode");
            if (alignment_header_mode &&
                strcmp(alignment_header_mode, "header_only") == 0) {
                status = hala_bio_intake_bundle_add_diagnostic(
                    bundle,
                    HALA_OK,
                    "intake.alignment.header_only",
                    "raw BAM/CRAM intake was limited to header metadata; downstream sample, QC, and index assets require full sequence payload materialization");
                if (status != HALA_OK) {
                    return status;
                }
                bundle->sample_metadata_directory = hala_bio_sample_metadata_directory_create();
                if (!bundle->sample_metadata_directory) {
                    return HALA_ERR_ALLOC;
                }
                status = hala_bio_sequence_batch_build_sample_metadata_directory(
                    bundle->sequence_batch,
                    bundle->sample_metadata_directory);
                if (status == HALA_ERR_STATE) {
                    hala_bio_sample_metadata_directory_destroy(bundle->sample_metadata_directory);
                    bundle->sample_metadata_directory = NULL;
                } else if (status != HALA_OK) {
                    return status;
                } else {
                    status = hala_bio_intake_bundle_add_diagnostic(
                        bundle,
                        HALA_OK,
                        "intake.sample_metadata.header_only",
                        "alignment header metadata was promoted into a formal sample metadata directory");
                    if (status != HALA_OK) {
                        return status;
                    }
                }
                return hala_bio_intake_bundle_add_diagnostic(
                    bundle,
                    HALA_OK,
                    "intake.alignment.bridge_completed",
                    "raw alignment input was bridged into a header-only sequence batch with alignment metadata");
            }
            bundle->sample_metadata_directory = hala_bio_sample_metadata_directory_create();
            if (!bundle->sample_metadata_directory) {
                return HALA_ERR_ALLOC;
            }
            status = hala_bio_sequence_batch_build_sample_metadata_directory(
                bundle->sequence_batch,
                bundle->sample_metadata_directory);
            if (status != HALA_OK) {
                return status;
            }
            hala_bio_qc_report_reset_in_place(&bundle->qc_report);
            status = hala_bio_sequence_batch_build_qc_report(bundle->sequence_batch, &bundle->qc_report);
            if (status != HALA_OK) {
                return status;
            }
            bundle->qc_report_ready = true;
            selected_kmer_length = hala_bio_sequence_batch_select_kmer_length(
                bundle->sequence_batch,
                requested_kmer_length);
            if (requested_kmer_length > 0 && selected_kmer_length != requested_kmer_length) {
                hala_bio_intake_bundle_add_diagnostic(
                    bundle,
                    HALA_OK,
                    "index.kmer_clamped",
                    "requested k-mer length was clamped to fit the available sequence length");
            }
            bundle->index_repository = hala_bio_index_repository_create(selected_kmer_length);
            if (!bundle->index_repository) {
                return HALA_ERR_ALLOC;
            }
            status = hala_bio_index_repository_build(bundle->index_repository, bundle->sequence_batch);
            if (status != HALA_OK) {
                return status;
            }
            status = hala_bio_intake_bundle_add_diagnostic(
                bundle,
                HALA_OK,
                is_alignment_bridge ? "intake.alignment.bridge_completed" : "intake.sequence.completed",
                is_alignment_bridge
                    ? "raw alignment input was bridged into sequence batch, sample metadata, QC report, and index repository assets"
                    : "sequence input was promoted into sequence batch, sample metadata, QC report, and index repository assets");
            if (status != HALA_OK) {
                return status;
            }
            return HALA_OK;
        }
        case HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY:
            bundle->sample_metadata_directory = hala_bio_sample_metadata_directory_create();
            if (!bundle->sample_metadata_directory) {
                return HALA_ERR_ALLOC;
            }
            status = hala_bio_sample_metadata_directory_read_memory(
                bundle->sample_metadata_directory,
                data,
                len,
                source_name);
            if (status != HALA_OK) {
                return status;
            }
            return hala_bio_intake_bundle_add_diagnostic(
                bundle,
                HALA_OK,
                "intake.sample_metadata.completed",
                "formal sample metadata directory was loaded into the intake bundle");
        case HALA_BIO_FORMAT_QC_REPORT:
            hala_bio_qc_report_reset_in_place(&bundle->qc_report);
            status = hala_bio_qc_report_read_memory(&bundle->qc_report, data, len, source_name);
            if (status != HALA_OK) {
                return status;
            }
            bundle->qc_report_ready = true;
            return hala_bio_intake_bundle_add_diagnostic(
                bundle,
                HALA_OK,
                "intake.qc.completed",
                "formal QC report was loaded into the intake bundle");
        case HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO:
            bundle->index_repository = hala_bio_index_repository_create(1);
            if (!bundle->index_repository) {
                return HALA_ERR_ALLOC;
            }
            status = hala_bio_index_repository_read_memory(bundle->index_repository, data, len, source_name);
            if (status != HALA_OK) {
                return status;
            }
            return hala_bio_intake_bundle_add_diagnostic(
                bundle,
                HALA_OK,
                "intake.index.completed",
                "formal sequence index repository was loaded into the intake bundle");
        case HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE:
            hala_bio_variant_result_package_reset_in_place(&bundle->variant_result_package);
            status = hala_bio_variant_result_package_read_memory(&bundle->variant_result_package, data, len, source_name);
            if (status != HALA_OK) {
                return status;
            }
            bundle->variant_result_package_ready = true;
            return hala_bio_intake_bundle_add_diagnostic(
                bundle,
                HALA_OK,
                "intake.variant.completed",
                "formal variant result package was loaded into the intake bundle");
        case HALA_BIO_FORMAT_VCF:
        case HALA_BIO_FORMAT_BCF:
            hala_bio_variant_result_package_reset_in_place(&bundle->variant_result_package);
            status = hala_bio_variant_result_package_bridge_memory(
                &bundle->variant_result_package,
                data,
                len,
                bundle->route.format,
                source_name);
            if (status != HALA_OK) {
                return status;
            }
            bundle->variant_result_package_ready = true;
            return hala_bio_intake_bundle_add_diagnostic(
                bundle,
                HALA_OK,
                "intake.variant.bridge_completed",
                "raw variant input was bridged into a formal variant result package");
        case HALA_BIO_FORMAT_FASTA_INDEX:
        case HALA_BIO_FORMAT_GZIP_INDEX:
            bundle->index_repository = hala_bio_index_repository_create(1);
            if (!bundle->index_repository) {
                return HALA_ERR_ALLOC;
            }
            status = hala_bio_index_repository_bridge_memory(
                bundle->index_repository,
                data,
                len,
                bundle->route.format,
                source_name);
            if (status != HALA_OK) {
                return status;
            }
            return hala_bio_intake_bundle_add_diagnostic(
                bundle,
                HALA_OK,
                "intake.index.bridge_completed",
                "raw index input was bridged into a formal sequence index repository");
        default:
            hala_bio_intake_bundle_add_diagnostic(
                bundle,
                HALA_ERR_NOT_IMPLEMENTED,
                "intake.unsupported",
                "input format is detected but not materialized by the bio intake bundle");
            return HALA_ERR_NOT_IMPLEMENTED;
    }
}

HALA_EXPORT hala_status_t hala_bio_intake_bundle_ingest_file(
    hala_bio_intake_bundle_t* bundle,
    const char* path,
    hala_bio_format_t format_hint,
    int32_t requested_kmer_length)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;
    hala_bio_format_t detected = format_hint;

    if (!bundle || !path) {
        return HALA_ERR_INVALID_ARG;
    }
    if (detected == HALA_BIO_FORMAT_UNKNOWN) {
        detected = hala_bio_detect_format_extension(path);
    }
    status = hala_bio_read_text_file(path, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_intake_bundle_ingest_memory(
        bundle,
        data,
        len,
        detected,
        path,
        requested_kmer_length);
    hala_free(data);
    return status;
}

static int64_t hala_bio_sequence_batch_total_bases(const hala_bio_sequence_batch_t* batch) {
    int32_t i;
    int64_t total_bases = 0;

    if (!batch) {
        return 0;
    }
    for (i = 0; i < batch->record_count; ++i) {
        total_bases += (int64_t)batch->records[i].length;
    }
    return total_bases;
}

static hala_bio_format_t hala_bio_sequence_batch_canonical_format(
    const hala_bio_sequence_batch_t* batch)
{
    if (!batch) {
        return HALA_BIO_FORMAT_UNKNOWN;
    }
    switch (batch->source_format) {
        case HALA_BIO_FORMAT_BAM:
        case HALA_BIO_FORMAT_CRAM:
            return HALA_BIO_FORMAT_SAM;
        default:
            return batch->source_format;
    }
}

static hala_status_t hala_bio_compare_serialized_assets(
    hala_bio_asset_compare_result_t* result,
    hala_bio_asset_kind_t asset_kind,
    hala_bio_format_t format,
    const char* left_asset_id,
    const char* left_asset_version,
    const char* left_source_asset_id,
    const char* left_source_asset_version,
    const char* left_data,
    size_t left_len,
    const char* right_asset_id,
    const char* right_asset_version,
    const char* right_source_asset_id,
    const char* right_source_asset_version,
    const char* right_data,
    size_t right_len,
    const char* tag,
    const char* identical_message,
    const char* diverged_message)
{
    if (!result) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_bio_asset_compare_result_reset(result);
    result->asset_kind = asset_kind;
    result->format = format;
    result->asset_id_equal = hala_bio_text_equal(left_asset_id, right_asset_id);
    hala_bio_compare_result_add_difference(result, result->asset_id_equal);
    result->asset_version_equal = hala_bio_text_equal(left_asset_version, right_asset_version);
    hala_bio_compare_result_add_difference(result, result->asset_version_equal);
    result->source_asset_id_equal = hala_bio_text_equal(left_source_asset_id, right_source_asset_id);
    hala_bio_compare_result_add_difference(result, result->source_asset_id_equal);
    result->source_asset_version_equal = hala_bio_text_equal(left_source_asset_version, right_source_asset_version);
    hala_bio_compare_result_add_difference(result, result->source_asset_version_equal);
    hala_bio_asset_compare_payload(result, left_data, left_len, right_data, right_len);
    hala_bio_compare_result_finalize(result, tag, identical_message, diverged_message);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_digest(
    const hala_bio_sample_metadata_directory_t* directory,
    hala_bio_asset_digest_t* out_digest)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;

    if (!directory || !out_digest) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_sample_metadata_directory_write_memory(directory, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    hala_bio_asset_digest_fill(
        out_digest,
        HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY,
        directory->asset_id,
        directory->asset_version,
        NULL,
        NULL,
        NULL,
        len,
        hala_bio_asset_digest_bytes_fnv1a64(data, len),
        directory->record_count,
        0,
        directory->diagnostic_count,
        0);
    hala_free(data);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sample_metadata_directory_compare(
    const hala_bio_sample_metadata_directory_t* left,
    const hala_bio_sample_metadata_directory_t* right,
    hala_bio_asset_compare_result_t* out_result)
{
    char* left_data = NULL;
    char* right_data = NULL;
    size_t left_len = 0U;
    size_t right_len = 0U;
    hala_status_t status;

    if (!left || !right || !out_result) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_sample_metadata_directory_write_memory(left, &left_data, &left_len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_sample_metadata_directory_write_memory(right, &right_data, &right_len);
    if (status != HALA_OK) {
        hala_free(left_data);
        return status;
    }
    status = hala_bio_compare_serialized_assets(
        out_result,
        HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY,
        HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY,
        left->asset_id,
        left->asset_version,
        NULL,
        NULL,
        left_data,
        left_len,
        right->asset_id,
        right->asset_version,
        NULL,
        NULL,
        right_data,
        right_len,
        "sample_metadata.compare",
        "sample metadata directories are identical",
        "sample metadata directories diverged");
    hala_free(left_data);
    hala_free(right_data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_digest(
    const hala_bio_sequence_batch_t* batch,
    hala_bio_asset_digest_t* out_digest)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;
    hala_bio_format_t canonical_format;

    if (!batch || !out_digest) {
        return HALA_ERR_INVALID_ARG;
    }
    canonical_format = hala_bio_sequence_batch_canonical_format(batch);
    status = hala_bio_sequence_batch_write_memory(batch, canonical_format, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    hala_bio_asset_digest_fill(
        out_digest,
        HALA_BIO_ASSET_SEQUENCE_BATCH,
        canonical_format,
        batch->asset_id,
        batch->asset_version,
        NULL,
        NULL,
        NULL,
        len,
        hala_bio_asset_digest_bytes_fnv1a64(data, len),
        batch->record_count,
        batch->metadata_count,
        batch->diagnostic_count,
        hala_bio_sequence_batch_total_bases(batch));
    hala_free(data);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_sequence_batch_compare(
    const hala_bio_sequence_batch_t* left,
    const hala_bio_sequence_batch_t* right,
    hala_bio_asset_compare_result_t* out_result)
{
    char* left_data = NULL;
    char* right_data = NULL;
    size_t left_len = 0U;
    size_t right_len = 0U;
    hala_status_t status;
    hala_bio_format_t left_format;
    hala_bio_format_t right_format;

    if (!left || !right || !out_result) {
        return HALA_ERR_INVALID_ARG;
    }
    left_format = hala_bio_sequence_batch_canonical_format(left);
    right_format = hala_bio_sequence_batch_canonical_format(right);
    status = hala_bio_sequence_batch_write_memory(left, left_format, &left_data, &left_len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_sequence_batch_write_memory(right, right_format, &right_data, &right_len);
    if (status != HALA_OK) {
        hala_free(left_data);
        return status;
    }
    status = hala_bio_compare_serialized_assets(
        out_result,
        HALA_BIO_ASSET_SEQUENCE_BATCH,
        left_format,
        left->asset_id,
        left->asset_version,
        NULL,
        NULL,
        left_data,
        left_len,
        right->asset_id,
        right->asset_version,
        NULL,
        NULL,
        right_data,
        right_len,
        "sequence_batch.compare",
        "sequence batches are identical",
        "sequence batches diverged");
    hala_free(left_data);
    hala_free(right_data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_qc_report_digest(
    const hala_bio_qc_report_t* report,
    hala_bio_asset_digest_t* out_digest)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;

    if (!report || !out_digest) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_qc_report_write_memory(report, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    hala_bio_asset_digest_fill(
        out_digest,
        HALA_BIO_ASSET_QC_REPORT,
        HALA_BIO_FORMAT_QC_REPORT,
        report->asset_id,
        report->asset_version,
        report->source_asset_id,
        report->source_asset_version,
        NULL,
        len,
        hala_bio_asset_digest_bytes_fnv1a64(data, len),
        report->total_records,
        report->metadata_count,
        report->diagnostic_count,
        report->total_bases);
    hala_free(data);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_qc_report_compare(
    const hala_bio_qc_report_t* left,
    const hala_bio_qc_report_t* right,
    hala_bio_asset_compare_result_t* out_result)
{
    char* left_data = NULL;
    char* right_data = NULL;
    size_t left_len = 0U;
    size_t right_len = 0U;
    hala_status_t status;

    if (!left || !right || !out_result) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_qc_report_write_memory(left, &left_data, &left_len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_qc_report_write_memory(right, &right_data, &right_len);
    if (status != HALA_OK) {
        hala_free(left_data);
        return status;
    }
    status = hala_bio_compare_serialized_assets(
        out_result,
        HALA_BIO_ASSET_QC_REPORT,
        HALA_BIO_FORMAT_QC_REPORT,
        left->asset_id,
        left->asset_version,
        left->source_asset_id,
        left->source_asset_version,
        left_data,
        left_len,
        right->asset_id,
        right->asset_version,
        right->source_asset_id,
        right->source_asset_version,
        right_data,
        right_len,
        "qc_report.compare",
        "qc reports are identical",
        "qc reports diverged");
    hala_free(left_data);
    hala_free(right_data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_index_repository_digest(
    const hala_bio_index_repository_t* repository,
    hala_bio_asset_digest_t* out_digest)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;

    if (!repository || !out_digest) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_index_repository_write_memory(repository, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    hala_bio_asset_digest_fill(
        out_digest,
        HALA_BIO_ASSET_INDEX_REPOSITORY,
        HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO,
        repository->asset_id,
        repository->asset_version,
        repository->source_asset_id,
        repository->source_asset_version,
        repository->build_trace,
        len,
        hala_bio_asset_digest_bytes_fnv1a64(data, len),
        repository->sequence_count,
        repository->metadata_count,
        repository->diagnostic_count,
        repository->total_bases);
    hala_free(data);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_index_repository_compare(
    const hala_bio_index_repository_t* left,
    const hala_bio_index_repository_t* right,
    hala_bio_asset_compare_result_t* out_result)
{
    char* left_data = NULL;
    char* right_data = NULL;
    size_t left_len = 0U;
    size_t right_len = 0U;
    hala_status_t status;

    if (!left || !right || !out_result) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_index_repository_write_memory(left, &left_data, &left_len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_index_repository_write_memory(right, &right_data, &right_len);
    if (status != HALA_OK) {
        hala_free(left_data);
        return status;
    }
    status = hala_bio_compare_serialized_assets(
        out_result,
        HALA_BIO_ASSET_INDEX_REPOSITORY,
        HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO,
        left->asset_id,
        left->asset_version,
        left->source_asset_id,
        left->source_asset_version,
        left_data,
        left_len,
        right->asset_id,
        right->asset_version,
        right->source_asset_id,
        right->source_asset_version,
        right_data,
        right_len,
        "index_repository.compare",
        "sequence index repositories are identical",
        "sequence index repositories diverged");
    hala_free(left_data);
    hala_free(right_data);
    return status;
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_digest(
    const hala_bio_variant_result_package_t* package_info,
    hala_bio_asset_digest_t* out_digest)
{
    char* data = NULL;
    size_t len = 0U;
    hala_status_t status;

    if (!package_info || !out_digest) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_variant_result_package_write_memory(package_info, &data, &len);
    if (status != HALA_OK) {
        return status;
    }
    hala_bio_asset_digest_fill(
        out_digest,
        HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE,
        HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE,
        package_info->asset_id,
        package_info->asset_version,
        NULL,
        NULL,
        NULL,
        len,
        hala_bio_asset_digest_bytes_fnv1a64(data, len),
        0,
        package_info->metadata_count,
        package_info->diagnostic_count,
        0);
    hala_free(data);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_bio_variant_result_package_compare(
    const hala_bio_variant_result_package_t* left,
    const hala_bio_variant_result_package_t* right,
    hala_bio_asset_compare_result_t* out_result)
{
    char* left_data = NULL;
    char* right_data = NULL;
    size_t left_len = 0U;
    size_t right_len = 0U;
    hala_status_t status;

    if (!left || !right || !out_result) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_bio_variant_result_package_write_memory(left, &left_data, &left_len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_bio_variant_result_package_write_memory(right, &right_data, &right_len);
    if (status != HALA_OK) {
        hala_free(left_data);
        return status;
    }
    status = hala_bio_compare_serialized_assets(
        out_result,
        HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE,
        HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE,
        left->asset_id,
        left->asset_version,
        NULL,
        NULL,
        left_data,
        left_len,
        right->asset_id,
        right->asset_version,
        NULL,
        NULL,
        right_data,
        right_len,
        "variant_package.compare",
        "variant result packages are identical",
        "variant result packages diverged");
    hala_free(left_data);
    hala_free(right_data);
    return status;
}
