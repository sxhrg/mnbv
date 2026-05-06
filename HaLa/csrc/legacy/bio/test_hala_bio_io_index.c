#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_bio.h"
#include "../../include/hala_memory.h"

#include "../../tests/hala_test.h"

#include <stdio.h>
#include <stdint.h>
#include <string.h>

static const char g_bio_unit_sam[] =
    "@HD\tVN:1.6\tSO:coordinate\n"
    "@SQ\tSN:chr1\tLN:1000\n"
    "@RG\tID:rg_hg001\tSM:HG001\n"
    "read0001\t0\tchr1\t7\t60\t12M\t*\t0\t0\tACGTACGTACGT\tIIIIIIIIIIII\tRG:Z:rg_hg001\n"
    "read0002\t16\tchr1\t25\t50\t12M\t*\t0\t0\tTTGANNACCGTA\tII!!IIIIIIII\tRG:Z:rg_hg001\n";

static const char g_bio_unit_bam_header[] =
    "@HD\tVN:1.6\tSO:coordinate\n"
    "@SQ\tSN:chr1\tLN:1000\n"
    "@RG\tID:rg_hg002\tSM:HG002\n";

static bool hala_bio_batch_has_diagnostic(const hala_bio_sequence_batch_t* batch, const char* tag) {
    int32_t i;

    if (!batch || !tag) {
        return false;
    }
    for (i = 0; i < batch->diagnostic_count; ++i) {
        if (strcmp(batch->diagnostics[i].tag, tag) == 0) {
            return true;
        }
    }
    return false;
}

static const hala_bio_acceptance_fixture_t* hala_bio_fixture_by_name(const char* name) {
    int32_t fixture_count;
    int32_t i;

    if (!name) {
        return NULL;
    }
    fixture_count = hala_bio_acceptance_fixture_count();
    for (i = 0; i < fixture_count; ++i) {
        const hala_bio_acceptance_fixture_t* fixture = hala_bio_acceptance_fixture_get(i);
        if (fixture && fixture->name && strcmp(fixture->name, name) == 0) {
            return fixture;
        }
    }
    return NULL;
}

static bool hala_bio_bundle_has_diagnostic(const hala_bio_intake_bundle_t* bundle, const char* tag) {
    int32_t i;

    if (!bundle || !tag) {
        return false;
    }
    for (i = 0; i < bundle->diagnostic_count; ++i) {
        if (strcmp(bundle->diagnostics[i].tag, tag) == 0) {
            return true;
        }
    }
    return false;
}

static bool hala_bio_diagnostics_have_tag(
    const hala_bio_diagnostic_entry_t* diagnostics,
    int32_t diagnostic_count,
    const char* tag)
{
    int32_t i;

    if ((!diagnostics && diagnostic_count > 0) || !tag) {
        return false;
    }
    for (i = 0; i < diagnostic_count; ++i) {
        if (strcmp(diagnostics[i].tag, tag) == 0) {
            return true;
        }
    }
    return false;
}

static bool hala_bio_directory_has_diagnostic(
    const hala_bio_sample_metadata_directory_t* directory,
    const char* tag)
{
    if (!directory) {
        return false;
    }
    return hala_bio_diagnostics_have_tag(directory->diagnostics, directory->diagnostic_count, tag);
}

static bool hala_bio_report_has_diagnostic(const hala_bio_qc_report_t* report, const char* tag) {
    if (!report) {
        return false;
    }
    return hala_bio_diagnostics_have_tag(report->diagnostics, report->diagnostic_count, tag);
}

static bool hala_bio_index_has_diagnostic(
    const hala_bio_index_repository_t* repository,
    const char* tag)
{
    if (!repository) {
        return false;
    }
    return hala_bio_diagnostics_have_tag(repository->diagnostics, repository->diagnostic_count, tag);
}

static bool hala_bio_package_has_diagnostic(
    const hala_bio_variant_result_package_t* package_info,
    const char* tag)
{
    if (!package_info) {
        return false;
    }
    return hala_bio_diagnostics_have_tag(package_info->diagnostics, package_info->diagnostic_count, tag);
}

static int32_t hala_bio_count_substring(const char* text, const char* needle) {
    int32_t count = 0;
    const char* cursor;
    size_t needle_len;

    if (!text || !needle || needle[0] == '\0') {
        return 0;
    }
    needle_len = strlen(needle);
    cursor = text;
    while ((cursor = strstr(cursor, needle)) != NULL) {
        ++count;
        cursor += needle_len;
    }
    return count;
}

typedef hala_status_t (*hala_bio_public_json_memory_writer_t)(char** out_data, size_t* out_len);
typedef hala_status_t (*hala_bio_public_json_file_writer_t)(const char* path);

static char* hala_bio_test_read_file(const char* path, size_t* out_len) {
    FILE* file;
    long file_size;
    size_t read_size;
    char* data;

    if (!path || !out_len) {
        return NULL;
    }
    *out_len = 0U;
    file = fopen(path, "rb");
    if (!file) {
        return NULL;
    }
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    file_size = ftell(file);
    if (file_size < 0L || fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    data = (char*)hala_alloc((size_t)file_size + 1U);
    if (!data) {
        fclose(file);
        return NULL;
    }
    read_size = fread(data, 1U, (size_t)file_size, file);
    fclose(file);
    if (read_size != (size_t)file_size) {
        hala_free(data);
        return NULL;
    }
    data[read_size] = '\0';
    *out_len = read_size;
    return data;
}

static bool hala_bio_public_json_file_writer_matches_memory(
    const char* path,
    hala_bio_public_json_memory_writer_t write_memory,
    hala_bio_public_json_file_writer_t write_file,
    const char* required_needle)
{
    char* expected = NULL;
    char* actual = NULL;
    size_t expected_len = 0U;
    size_t actual_len = 0U;
    bool matches = false;

    if (!path || !write_memory || !write_file) {
        return false;
    }
    remove(path);
    if (write_file(NULL) != HALA_ERR_INVALID_ARG) {
        goto done;
    }
    if (write_memory(&expected, &expected_len) != HALA_OK) {
        goto done;
    }
    if (write_file(path) != HALA_OK) {
        goto done;
    }
    actual = hala_bio_test_read_file(path, &actual_len);
    if (!actual) {
        goto done;
    }
    if (actual_len != expected_len || memcmp(actual, expected, expected_len) != 0) {
        goto done;
    }
    if (required_needle && !strstr(actual, required_needle)) {
        goto done;
    }
    matches = true;

done:
    hala_free(expected);
    hala_free(actual);
    remove(path);
    return matches;
}

static const char* hala_bio_record_entry_value(
    const hala_bio_sample_metadata_record_t* record,
    const char* key)
{
    int32_t i;

    if (!record || !key) {
        return NULL;
    }
    for (i = 0; i < record->entry_count; ++i) {
        if (strcmp(record->entries[i].key, key) == 0) {
            return record->entries[i].value;
        }
    }
    return NULL;
}

static size_t hala_bio_write_u32_le(unsigned char* dst, size_t offset, uint32_t value) {
    dst[offset + 0U] = (unsigned char)(value & 0xffU);
    dst[offset + 1U] = (unsigned char)((value >> 8U) & 0xffU);
    dst[offset + 2U] = (unsigned char)((value >> 16U) & 0xffU);
    dst[offset + 3U] = (unsigned char)((value >> 24U) & 0xffU);
    return offset + 4U;
}

static size_t hala_bio_write_u16_le(unsigned char* dst, size_t offset, uint16_t value) {
    dst[offset + 0U] = (unsigned char)(value & 0xffU);
    dst[offset + 1U] = (unsigned char)((value >> 8U) & 0xffU);
    return offset + 2U;
}

static size_t hala_bio_write_i32_le(unsigned char* dst, size_t offset, int32_t value) {
    return hala_bio_write_u32_le(dst, offset, (uint32_t)value);
}

static size_t hala_bio_write_u64_le(unsigned char* dst, size_t offset, uint64_t value) {
    dst[offset + 0U] = (unsigned char)(value & 0xffU);
    dst[offset + 1U] = (unsigned char)((value >> 8U) & 0xffU);
    dst[offset + 2U] = (unsigned char)((value >> 16U) & 0xffU);
    dst[offset + 3U] = (unsigned char)((value >> 24U) & 0xffU);
    dst[offset + 4U] = (unsigned char)((value >> 32U) & 0xffU);
    dst[offset + 5U] = (unsigned char)((value >> 40U) & 0xffU);
    dst[offset + 6U] = (unsigned char)((value >> 48U) & 0xffU);
    dst[offset + 7U] = (unsigned char)((value >> 56U) & 0xffU);
    return offset + 8U;
}

static unsigned char hala_bio_bam_base_code(char base) {
    switch (base) {
        case 'A': case 'a': return 1U;
        case 'C': case 'c': return 2U;
        case 'G': case 'g': return 4U;
        case 'T': case 't': return 8U;
        case 'N': case 'n': return 15U;
        default: return 15U;
    }
}

static size_t hala_bio_write_bam_sequence(unsigned char* dst, size_t offset, const char* sequence) {
    size_t i;
    size_t length = strlen(sequence);
    size_t byte_count = (length + 1U) / 2U;

    memset(dst + offset, 0, byte_count);
    for (i = 0U; i < length; ++i) {
        unsigned char code = hala_bio_bam_base_code(sequence[i]);
        size_t byte_index = offset + (i / 2U);
        if ((i & 1U) == 0U) {
            dst[byte_index] = (unsigned char)(code << 4U);
        } else {
            dst[byte_index] = (unsigned char)(dst[byte_index] | code);
        }
    }
    return offset + byte_count;
}

TEST(bio_acceptance_fixtures_are_public) {
    int32_t fixture_count = hala_bio_acceptance_fixture_count();
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_acceptance_fixture_get(0);

    ASSERT_TRUE(fixture_count >= 3);
    ASSERT_NOT_NULL(fixture);
    ASSERT_NOT_NULL(fixture->name);
    ASSERT_NOT_NULL(fixture->text);
    PASS();
}

TEST(bio_index_repository_builds_from_public_header) {
    const char fasta[] = ">seq1\nACGTACGT\n>seq2\nTTACGTAA\n";
    hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
    hala_bio_index_repository_t* repository = hala_bio_index_repository_create(3);
    hala_bio_kmer_match_t matches[8];
    uint32_t count = 0;
    int32_t written = 0;

    ASSERT_NOT_NULL(batch);
    ASSERT_NOT_NULL(repository);
    ASSERT_EQ(
        hala_bio_sequence_batch_set_asset(
            batch,
            "bio.batch.unit",
            "1",
            "memory://bio.unit.fa"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            fasta,
            strlen(fasta),
            HALA_BIO_FORMAT_FASTA,
            "memory://bio.unit.fa"),
        HALA_OK);
    ASSERT_EQ(batch->record_count, 2);
    ASSERT_EQ(
        hala_bio_index_repository_set_asset(
            repository,
            "bio.index.unit",
            "1",
            batch->asset_id,
            batch->asset_version,
            "unit-build"),
        HALA_OK);
    ASSERT_EQ(hala_bio_index_repository_build(repository, batch), HALA_OK);
    ASSERT_TRUE(repository->distinct_kmers > 0U);
    ASSERT_TRUE(hala_bio_index_has_diagnostic(repository, "index.build.completed"));
    ASSERT_EQ(
        hala_bio_index_repository_find(
            repository,
            "ACG",
            &count,
            matches,
            8,
            &written),
        HALA_OK);
    ASSERT_TRUE(count >= 2U);
    ASSERT_TRUE(written >= 2);
    ASSERT_TRUE(matches[0].offset >= 0);
    ASSERT_EQ(
        hala_bio_index_repository_find(
            repository,
            "AC",
            &count,
            matches,
            8,
            &written),
        HALA_ERR_FORMAT);
    ASSERT_EQ(count, 0U);
    ASSERT_EQ(written, 0);
    hala_bio_index_repository_destroy(repository);
    hala_bio_sequence_batch_destroy(batch);
    PASS();
}

TEST(bio_index_repository_introspection_helpers_expose_materialized_index) {
    const char fasta[] = ">seq1\nACGTACGT\n>seq2\nTTACGTAA\n";
    hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
    hala_bio_index_repository_t* repository = hala_bio_index_repository_create(3);
    const hala_bio_metadata_entry_t* bucket_count_metadata;
    const hala_bio_diagnostic_entry_t* completed;
    const hala_bio_kmer_bucket_t* bucket;
    const hala_bio_kmer_hit_t* first_hit;
    const hala_bio_kmer_hit_t* last_bucket_hit;

    ASSERT_NOT_NULL(batch);
    ASSERT_NOT_NULL(repository);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            fasta,
            strlen(fasta),
            HALA_BIO_FORMAT_FASTA,
            "memory://bio.introspection.fa"),
        HALA_OK);
    ASSERT_EQ(hala_bio_index_repository_build(repository, batch), HALA_OK);

    ASSERT_EQ(hala_bio_index_repository_metadata_count(repository), repository->metadata_count);
    ASSERT_TRUE(hala_bio_index_repository_metadata_get(repository, 0) == &repository->metadata[0]);
    bucket_count_metadata = hala_bio_index_repository_metadata_find(repository, "bucket_count");
    ASSERT_NOT_NULL(bucket_count_metadata);
    ASSERT_TRUE(
        strcmp(
            bucket_count_metadata->value,
            hala_bio_index_repository_get_metadata(repository, "bucket_count")) == 0);
    ASSERT_TRUE(hala_bio_index_repository_metadata_get(repository, -1) == NULL);
    ASSERT_TRUE(hala_bio_index_repository_metadata_find(repository, "missing_key") == NULL);
    ASSERT_EQ(hala_bio_index_repository_metadata_count(NULL), 0);
    ASSERT_TRUE(hala_bio_index_repository_metadata_find(NULL, "bucket_count") == NULL);

    ASSERT_EQ(hala_bio_index_repository_diagnostic_count(repository), repository->diagnostic_count);
    completed = hala_bio_index_repository_diagnostic_find(repository, "index.build.completed");
    ASSERT_NOT_NULL(completed);
    ASSERT_EQ(completed->status, HALA_OK);
    ASSERT_TRUE(hala_bio_index_repository_diagnostic_get(repository, 0) == &repository->diagnostics[0]);
    ASSERT_TRUE(hala_bio_index_repository_diagnostic_get(repository, -1) == NULL);
    ASSERT_TRUE(hala_bio_index_repository_diagnostic_find(repository, "missing.diagnostic") == NULL);
    ASSERT_EQ(hala_bio_index_repository_diagnostic_count(NULL), 0);
    ASSERT_TRUE(hala_bio_index_repository_diagnostic_find(NULL, "index.build.completed") == NULL);

    ASSERT_EQ(hala_bio_index_repository_bucket_count(repository), repository->bucket_count);
    bucket = hala_bio_index_repository_bucket_find(repository, "ACG");
    ASSERT_NOT_NULL(bucket);
    ASSERT_TRUE(bucket == hala_bio_index_repository_bucket_find(repository, "acg"));
    ASSERT_TRUE(bucket == hala_bio_index_repository_bucket_get(repository, 0));
    ASSERT_TRUE(bucket->count >= 2U);
    ASSERT_TRUE(hala_bio_index_repository_bucket_get(repository, -1) == NULL);
    ASSERT_TRUE(hala_bio_index_repository_bucket_get(repository, repository->bucket_count) == NULL);
    ASSERT_TRUE(hala_bio_index_repository_bucket_find(repository, "AC") == NULL);
    ASSERT_TRUE(hala_bio_index_repository_bucket_find(repository, "CCC") == NULL);
    ASSERT_EQ(hala_bio_index_repository_bucket_count(NULL), 0);
    ASSERT_TRUE(hala_bio_index_repository_bucket_find(NULL, "ACG") == NULL);

    ASSERT_EQ(hala_bio_index_repository_hit_count(repository), repository->hit_count);
    first_hit = hala_bio_index_repository_hit_get(repository, bucket->first_hit);
    ASSERT_NOT_NULL(first_hit);
    ASSERT_TRUE(first_hit == hala_bio_index_repository_bucket_hit_get(repository, bucket, 0));
    ASSERT_TRUE(first_hit->record_index >= 0);
    ASSERT_TRUE(first_hit->offset >= 0);
    last_bucket_hit =
        hala_bio_index_repository_bucket_hit_get(repository, bucket, (int32_t)bucket->count - 1);
    ASSERT_NOT_NULL(last_bucket_hit);
    ASSERT_TRUE(hala_bio_index_repository_hit_get(repository, -1) == NULL);
    ASSERT_TRUE(hala_bio_index_repository_hit_get(repository, repository->hit_count) == NULL);
    ASSERT_TRUE(hala_bio_index_repository_bucket_hit_get(repository, bucket, (int32_t)bucket->count) == NULL);
    ASSERT_TRUE(hala_bio_index_repository_bucket_hit_get(repository, NULL, 0) == NULL);
    ASSERT_EQ(hala_bio_index_repository_hit_count(NULL), 0);

    hala_bio_index_repository_destroy(repository);
    hala_bio_sequence_batch_destroy(batch);
    PASS();
}

TEST(bio_index_repository_runtime_flows_through_shared_memory_stats) {
    const char fasta[] = ">seq1\nACGTACGT\n>seq2\nTTACGTAA\n";
    hala_bio_sequence_batch_t* batch = NULL;
    hala_bio_index_repository_t* repository = NULL;
    char* serialized = NULL;
    size_t serialized_len = 0U;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    batch = hala_bio_sequence_batch_create();
    repository = hala_bio_index_repository_create(3);
    ASSERT_NOT_NULL(batch);
    ASSERT_NOT_NULL(repository);

    ASSERT_EQ(
        hala_bio_sequence_batch_set_asset(
            batch,
            "bio.batch.topic03",
            "1",
            "memory://bio.topic03.fa"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            fasta,
            strlen(fasta),
            HALA_BIO_FORMAT_FASTA,
            "memory://bio.topic03.fa"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_index_repository_set_asset(
            repository,
            "bio.index.topic03",
            "1",
            batch->asset_id,
            batch->asset_version,
            "topic03-runtime"),
        HALA_OK);
    ASSERT_EQ(hala_bio_index_repository_build(repository, batch), HALA_OK);
    ASSERT_EQ(
        hala_bio_index_repository_write_memory(
            repository,
            &serialized,
            &serialized_len),
        HALA_OK);
    ASSERT_TRUE(serialized_len > 0U);
    ASSERT_NOT_NULL(strstr(serialized, "#HALA-BIO-INDEX\t1"));

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_free(serialized);
    hala_bio_index_repository_destroy(repository);
    hala_bio_sequence_batch_destroy(batch);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.free_count > before.free_count);
    PASS();
}

TEST(bio_sequence_batch_reads_sam_alignment_bridge) {
    hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
    char* serialized = NULL;
    size_t serialized_len = 0U;

    ASSERT_NOT_NULL(batch);
    ASSERT_EQ(
        hala_bio_detect_format_memory(g_bio_unit_sam, strlen(g_bio_unit_sam)),
        HALA_BIO_FORMAT_SAM);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            g_bio_unit_sam,
            strlen(g_bio_unit_sam),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.sam"),
        HALA_OK);
    ASSERT_EQ(batch->source_format, HALA_BIO_FORMAT_SAM);
    ASSERT_EQ(batch->record_count, 2);
    ASSERT_TRUE(strcmp(batch->records[0].sample_id, "HG001") == 0);
    ASSERT_TRUE(strcmp(batch->records[1].sample_id, "HG001") == 0);
    ASSERT_TRUE(batch->records[1].quality != NULL);
    ASSERT_TRUE(strstr(batch->records[1].description, "sample=HG001") != NULL);
    ASSERT_NOT_NULL(hala_bio_sequence_batch_get_metadata(batch, "input_format"));
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "input_format"), "sam") == 0);
    ASSERT_EQ(
        hala_bio_sequence_batch_write_memory(
            batch,
            HALA_BIO_FORMAT_SAM,
            &serialized,
            &serialized_len),
        HALA_OK);
    ASSERT_TRUE(serialized_len > 0U);
    ASSERT_TRUE(strstr(serialized, "@HD\tVN:1.6\tSO:unknown") != NULL);
    ASSERT_TRUE(strstr(serialized, "read0001\t0\tchr1\t7\t60\t12M") != NULL);
    ASSERT_TRUE(strstr(serialized, "read0002\t16\tchr1\t25\t50\t12M") != NULL);
    ASSERT_TRUE(strstr(serialized, "RG:Z:rg_hg001") != NULL);
    ASSERT_TRUE(strstr(serialized, "SM:Z:HG001") != NULL);
    hala_free(serialized);
    hala_bio_sequence_batch_destroy(batch);
    PASS();
}

TEST(bio_sequence_batch_reads_bam_header_bridge) {
    unsigned char bam[256];
    size_t offset = 0U;
    hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
    hala_bio_sample_metadata_directory_t* directory = hala_bio_sample_metadata_directory_create();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    ASSERT_NOT_NULL(batch);
    ASSERT_NOT_NULL(directory);
    memset(bam, 0, sizeof(bam));
    bam[offset++] = 'B';
    bam[offset++] = 'A';
    bam[offset++] = 'M';
    bam[offset++] = 1U;
    offset = hala_bio_write_u32_le(bam, offset, (uint32_t)sizeof(g_bio_unit_bam_header));
    memcpy(bam + offset, g_bio_unit_bam_header, sizeof(g_bio_unit_bam_header));
    offset += sizeof(g_bio_unit_bam_header);
    offset = hala_bio_write_u32_le(bam, offset, 1U);
    offset = hala_bio_write_u32_le(bam, offset, 5U);
    memcpy(bam + offset, "chr1", 4U);
    bam[offset + 4U] = '\0';
    offset += 5U;
    offset = hala_bio_write_u32_le(bam, offset, 1000U);

    ASSERT_EQ(
        hala_bio_detect_format_memory(bam, offset),
        HALA_BIO_FORMAT_BAM);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            bam,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.bam"),
        HALA_OK);
    ASSERT_EQ(batch->source_format, HALA_BIO_FORMAT_BAM);
    ASSERT_EQ(batch->record_count, 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "input_format"), "bam") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_header_mode"), "header_only") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_header_format"), "bam") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_header_version"), "BAMv1") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_reference_count"), "1") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_read_group_count"), "1") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_sample_count"), "1") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_primary_sample"), "HG002") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_sample_manifest"), "HG002") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "sample_count"), "1") == 0);
    ASSERT_TRUE(hala_bio_batch_has_diagnostic(batch, "alignment.header_only"));
    ASSERT_EQ(
        hala_bio_sequence_batch_build_sample_metadata_directory(batch, directory),
        HALA_OK);
    ASSERT_EQ(directory->record_count, 1);
    ASSERT_TRUE(strcmp(directory->records[0].sample_id, "HG002") == 0);
    ASSERT_TRUE(strcmp(directory->records[0].subject_id, "HG002") == 0);
    ASSERT_TRUE(strcmp(directory->records[0].specimen_id, "HG002") == 0);
    ASSERT_TRUE(strcmp(directory->records[0].assay_name, "alignment_header_bridge") == 0);
    ASSERT_TRUE(strcmp(directory->records[0].platform_name, "bam") == 0);
    ASSERT_TRUE(strcmp(hala_bio_record_entry_value(&directory->records[0], "example_record_id"), "HG002") == 0);
    ASSERT_TRUE(strcmp(hala_bio_record_entry_value(&directory->records[0], "record_count"), "0") == 0);
    ASSERT_TRUE(strcmp(hala_bio_record_entry_value(&directory->records[0], "total_bases"), "0") == 0);
    ASSERT_TRUE(strcmp(hala_bio_record_entry_value(&directory->records[0], "source_format"), "bam") == 0);
    ASSERT_TRUE(strcmp(hala_bio_record_entry_value(&directory->records[0], "molecule_scope"), "UNKNOWN") == 0);
    ASSERT_TRUE(strcmp(hala_bio_record_entry_value(&directory->records[0], "sequence_payload_state"), "header_only") == 0);
    ASSERT_TRUE(hala_bio_directory_has_diagnostic(directory, "sample_metadata.alignment_header_only"));
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            bam,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.bam",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_BAM);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_RAW_ALIGNMENT);
    ASSERT_TRUE(bundle.route.external_bridge_required);
    ASSERT_NOT_NULL(bundle.sequence_batch);
    ASSERT_NOT_NULL(bundle.sample_metadata_directory);
    ASSERT_EQ(bundle.sample_metadata_directory->record_count, 1);
    ASSERT_TRUE(strcmp(bundle.sample_metadata_directory->records[0].sample_id, "HG002") == 0);
    ASSERT_FALSE(bundle.qc_report_ready);
    ASSERT_TRUE(bundle.index_repository == NULL);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "input.bridge.alignment"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.alignment.header_only"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.sample_metadata.header_only"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.alignment.bridge_completed"));
    hala_bio_intake_bundle_clear(&bundle);
    hala_bio_sample_metadata_directory_destroy(directory);
    hala_bio_sequence_batch_destroy(batch);
    PASS();
}

TEST(bio_sequence_batch_reads_bam_alignment_bridge) {
    static const char g_bio_unit_bam_sequence[] = "ACGTACGTACGT";
    unsigned char bam[512];
    size_t offset = 0U;
    size_t block_size_offset;
    size_t record_start;
    char* serialized = NULL;
    size_t serialized_len = 0U;
    hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    ASSERT_NOT_NULL(batch);
    memset(bam, 0, sizeof(bam));
    bam[offset++] = 'B';
    bam[offset++] = 'A';
    bam[offset++] = 'M';
    bam[offset++] = 1U;
    offset = hala_bio_write_u32_le(bam, offset, (uint32_t)sizeof(g_bio_unit_bam_header));
    memcpy(bam + offset, g_bio_unit_bam_header, sizeof(g_bio_unit_bam_header));
    offset += sizeof(g_bio_unit_bam_header);
    offset = hala_bio_write_u32_le(bam, offset, 1U);
    offset = hala_bio_write_u32_le(bam, offset, 5U);
    memcpy(bam + offset, "chr1", 4U);
    bam[offset + 4U] = '\0';
    offset += 5U;
    offset = hala_bio_write_u32_le(bam, offset, 1000U);

    block_size_offset = offset;
    offset += 4U;
    record_start = offset;
    offset = hala_bio_write_i32_le(bam, offset, 0);
    offset = hala_bio_write_i32_le(bam, offset, 6);
    bam[offset++] = 9U;
    bam[offset++] = 60U;
    offset = hala_bio_write_u16_le(bam, offset, 0U);
    offset = hala_bio_write_u16_le(bam, offset, 1U);
    offset = hala_bio_write_u16_le(bam, offset, 0U);
    offset = hala_bio_write_i32_le(bam, offset, 12);
    offset = hala_bio_write_i32_le(bam, offset, -1);
    offset = hala_bio_write_i32_le(bam, offset, -1);
    offset = hala_bio_write_i32_le(bam, offset, 0);
    memcpy(bam + offset, "read0001", 8U);
    bam[offset + 8U] = '\0';
    offset += 9U;
    offset = hala_bio_write_u32_le(bam, offset, 12U << 4U);
    offset = hala_bio_write_bam_sequence(bam, offset, g_bio_unit_bam_sequence);
    memset(bam + offset, 40, 12U);
    offset += 12U;
    bam[offset++] = 'R';
    bam[offset++] = 'G';
    bam[offset++] = 'Z';
    memcpy(bam + offset, "rg_hg002", 8U);
    bam[offset + 8U] = '\0';
    offset += 9U;
    (void)hala_bio_write_u32_le(bam, block_size_offset, (uint32_t)(offset - record_start));

    ASSERT_EQ(
        hala_bio_detect_format_memory(bam, offset),
        HALA_BIO_FORMAT_BAM);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            bam,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.full.bam"),
        HALA_OK);
    ASSERT_EQ(batch->source_format, HALA_BIO_FORMAT_BAM);
    ASSERT_EQ(batch->record_count, 1);
    ASSERT_TRUE(strcmp(batch->records[0].record_id, "read0001") == 0);
    ASSERT_TRUE(strcmp(batch->records[0].sample_id, "HG002") == 0);
    ASSERT_TRUE(strcmp(batch->records[0].sequence, g_bio_unit_bam_sequence) == 0);
    ASSERT_TRUE(strcmp(batch->records[0].quality, "IIIIIIIIIIII") == 0);
    ASSERT_TRUE(strstr(batch->records[0].description, "rg=rg_hg002") != NULL);
    ASSERT_TRUE(strstr(batch->records[0].description, "ref=chr1") != NULL);
    ASSERT_TRUE(strstr(batch->records[0].description, "pos=7") != NULL);
    ASSERT_TRUE(strstr(batch->records[0].description, "cigar=12M") != NULL);
    ASSERT_TRUE(strstr(batch->records[0].description, "mapq=60") != NULL);
    ASSERT_TRUE(strstr(batch->records[0].description, "flag=0") != NULL);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "input_format"), "bam") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_header_format"), "bam") == 0);
    ASSERT_TRUE(hala_bio_sequence_batch_get_metadata(batch, "alignment_header_mode") == NULL);
    ASSERT_FALSE(hala_bio_batch_has_diagnostic(batch, "alignment.header_only"));
    ASSERT_EQ(
        hala_bio_sequence_batch_write_memory(
            batch,
            HALA_BIO_FORMAT_SAM,
            &serialized,
            &serialized_len),
        HALA_OK);
    ASSERT_TRUE(serialized_len > 0U);
    ASSERT_TRUE(strstr(serialized, "read0001\t0\tchr1\t7\t60\t12M\t*\t0\t0\tACGTACGTACGT\tIIIIIIIIIIII") != NULL);
    ASSERT_TRUE(strstr(serialized, "RG:Z:rg_hg002") != NULL);
    ASSERT_TRUE(strstr(serialized, "SM:Z:HG002") != NULL);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            bam,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.full.bam",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_BAM);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_RAW_ALIGNMENT);
    ASSERT_TRUE(bundle.route.external_bridge_required);
    ASSERT_NOT_NULL(bundle.sequence_batch);
    ASSERT_EQ(bundle.sequence_batch->record_count, 1);
    ASSERT_NOT_NULL(bundle.sample_metadata_directory);
    ASSERT_EQ(bundle.sample_metadata_directory->record_count, 1);
    ASSERT_TRUE(strcmp(bundle.sample_metadata_directory->records[0].sample_id, "HG002") == 0);
    ASSERT_TRUE(bundle.qc_report_ready);
    ASSERT_EQ(bundle.qc_report.total_records, 1);
    ASSERT_NOT_NULL(bundle.index_repository);
    ASSERT_TRUE(bundle.index_repository->distinct_kmers > 0U);
    ASSERT_FALSE(hala_bio_bundle_has_diagnostic(&bundle, "intake.alignment.header_only"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "input.bridge.alignment"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.alignment.bridge_completed"));
    hala_bio_intake_bundle_clear(&bundle);
    hala_free(serialized);
    hala_bio_sequence_batch_destroy(batch);
    PASS();
}

TEST(bio_sequence_batch_canonical_digest_compare_from_bam) {
    static const char g_bio_unit_bam_sequence[] = "ACGTACGTACGT";
    unsigned char bam[512];
    size_t offset = 0U;
    size_t block_size_offset;
    size_t record_start;
    hala_bio_sequence_batch_t* left = hala_bio_sequence_batch_create();
    hala_bio_sequence_batch_t* right = hala_bio_sequence_batch_create();
    hala_bio_asset_digest_t left_digest = hala_bio_asset_digest_init();
    hala_bio_asset_digest_t right_digest = hala_bio_asset_digest_init();
    hala_bio_asset_compare_result_t compare = hala_bio_asset_compare_result_init();

    ASSERT_NOT_NULL(left);
    ASSERT_NOT_NULL(right);
    memset(bam, 0, sizeof(bam));
    bam[offset++] = 'B';
    bam[offset++] = 'A';
    bam[offset++] = 'M';
    bam[offset++] = 1U;
    offset = hala_bio_write_u32_le(bam, offset, (uint32_t)sizeof(g_bio_unit_bam_header));
    memcpy(bam + offset, g_bio_unit_bam_header, sizeof(g_bio_unit_bam_header));
    offset += sizeof(g_bio_unit_bam_header);
    offset = hala_bio_write_u32_le(bam, offset, 1U);
    offset = hala_bio_write_u32_le(bam, offset, 5U);
    memcpy(bam + offset, "chr1", 4U);
    bam[offset + 4U] = '\0';
    offset += 5U;
    offset = hala_bio_write_u32_le(bam, offset, 1000U);

    block_size_offset = offset;
    offset += 4U;
    record_start = offset;
    offset = hala_bio_write_i32_le(bam, offset, 0);
    offset = hala_bio_write_i32_le(bam, offset, 6);
    bam[offset++] = 9U;
    bam[offset++] = 60U;
    offset = hala_bio_write_u16_le(bam, offset, 0U);
    offset = hala_bio_write_u16_le(bam, offset, 1U);
    offset = hala_bio_write_u16_le(bam, offset, 0U);
    offset = hala_bio_write_i32_le(bam, offset, 12);
    offset = hala_bio_write_i32_le(bam, offset, -1);
    offset = hala_bio_write_i32_le(bam, offset, -1);
    offset = hala_bio_write_i32_le(bam, offset, 0);
    memcpy(bam + offset, "read0001", 8U);
    bam[offset + 8U] = '\0';
    offset += 9U;
    offset = hala_bio_write_u32_le(bam, offset, 12U << 4U);
    offset = hala_bio_write_bam_sequence(bam, offset, g_bio_unit_bam_sequence);
    memset(bam + offset, 40, 12U);
    offset += 12U;
    bam[offset++] = 'R';
    bam[offset++] = 'G';
    bam[offset++] = 'Z';
    memcpy(bam + offset, "rg_hg002", 8U);
    bam[offset + 8U] = '\0';
    offset += 9U;
    (void)hala_bio_write_u32_le(bam, block_size_offset, (uint32_t)(offset - record_start));

    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            left,
            bam,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.full.left.bam"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            right,
            bam,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.full.right.bam"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_sequence_batch_set_asset(
            left,
            "sequence_batch.alignment_internal",
            "1.0.0-foundation-freeze",
            "memory://bio.unit.full.left.bam"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_sequence_batch_set_asset(
            right,
            "sequence_batch.alignment_internal",
            "1.0.0-foundation-freeze",
            "memory://bio.unit.full.right.bam"),
        HALA_OK);

    ASSERT_EQ(hala_bio_sequence_batch_digest(left, &left_digest), HALA_OK);
    ASSERT_EQ(hala_bio_sequence_batch_digest(right, &right_digest), HALA_OK);
    ASSERT_EQ(left_digest.asset_kind, HALA_BIO_ASSET_SEQUENCE_BATCH);
    ASSERT_EQ(left_digest.format, HALA_BIO_FORMAT_SAM);
    ASSERT_TRUE(left_digest.serialized_size > 0U);
    ASSERT_TRUE(left_digest.digest_fnv1a64 == right_digest.digest_fnv1a64);

    ASSERT_EQ(hala_bio_sequence_batch_compare(left, right, &compare), HALA_OK);
    ASSERT_EQ(compare.asset_kind, HALA_BIO_ASSET_SEQUENCE_BATCH);
    ASSERT_EQ(compare.format, HALA_BIO_FORMAT_SAM);
    ASSERT_TRUE(compare.payload_equal);
    ASSERT_EQ(compare.difference_count, 0);
    ASSERT_TRUE(compare.left_digest_fnv1a64 == compare.right_digest_fnv1a64);

    hala_bio_sequence_batch_destroy(right);
    hala_bio_sequence_batch_destroy(left);
    PASS();
}

TEST(bio_sequence_batch_reads_cram_header_bridge) {
    static const char g_bio_unit_cram_file_id[] = "ABABABABABABABABABABABABABABABABABABABAB";
    unsigned char cram[32];
    size_t offset = 0U;
    hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    ASSERT_NOT_NULL(batch);
    memset(cram, 0, sizeof(cram));
    cram[offset++] = 'C';
    cram[offset++] = 'R';
    cram[offset++] = 'A';
    cram[offset++] = 'M';
    cram[offset++] = 3U;
    cram[offset++] = 0U;
    memset(cram + offset, 0xAB, 20U);
    offset += 20U;
    ASSERT_EQ(offset, 26U);

    ASSERT_EQ(
        hala_bio_detect_format_memory(cram, offset),
        HALA_BIO_FORMAT_CRAM);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            cram,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.cram"),
        HALA_OK);
    ASSERT_EQ(batch->source_format, HALA_BIO_FORMAT_CRAM);
    ASSERT_EQ(batch->record_count, 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "input_format"), "cram") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_header_mode"), "header_only") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_header_format"), "cram") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_header_version"), "CRAMv3.0") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_file_id"), g_bio_unit_cram_file_id) == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "alignment_read_group_count"), "0") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "sample_count"), "0") == 0);
    ASSERT_TRUE(hala_bio_batch_has_diagnostic(batch, "alignment.header_only"));
    ASSERT_TRUE(hala_bio_batch_has_diagnostic(batch, "alignment.header.partial"));
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            cram,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.cram",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_CRAM);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_RAW_ALIGNMENT);
    ASSERT_TRUE(bundle.route.external_bridge_required);
    ASSERT_NOT_NULL(bundle.sequence_batch);
    ASSERT_TRUE(bundle.sample_metadata_directory == NULL);
    ASSERT_FALSE(bundle.qc_report_ready);
    ASSERT_TRUE(bundle.index_repository == NULL);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "input.bridge.alignment"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.alignment.header_only"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.alignment.bridge_completed"));
    hala_bio_intake_bundle_clear(&bundle);
    hala_bio_sequence_batch_destroy(batch);
    PASS();
}

TEST(bio_intake_bundle_bridges_sam_alignment_input) {
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();
    bool saw_bridge_completion = false;
    int32_t i;

    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            g_bio_unit_sam,
            strlen(g_bio_unit_sam),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://bio.unit.sam",
            4),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_SAM);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_RAW_ALIGNMENT);
    ASSERT_TRUE(bundle.route.external_bridge_required);
    ASSERT_NOT_NULL(bundle.sequence_batch);
    ASSERT_NOT_NULL(bundle.sample_metadata_directory);
    ASSERT_NOT_NULL(bundle.index_repository);
    ASSERT_TRUE(bundle.qc_report_ready);
    ASSERT_EQ(bundle.sequence_batch->record_count, 2);
    ASSERT_EQ(bundle.sample_metadata_directory->record_count, 1);
    ASSERT_TRUE(strcmp(bundle.sample_metadata_directory->records[0].sample_id, "HG001") == 0);
    ASSERT_TRUE(bundle.index_repository->distinct_kmers > 0U);
    for (i = 0; i < bundle.diagnostic_count; ++i) {
        if (strcmp(bundle.diagnostics[i].tag, "intake.alignment.bridge_completed") == 0) {
            saw_bridge_completion = true;
            break;
        }
    }
    ASSERT_TRUE(saw_bridge_completion);
    hala_bio_intake_bundle_clear(&bundle);
    PASS();
}

TEST(bio_alignment_bridge_fixture_routes_internal_scope) {
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_fixture_by_name("raw_sam_alignment_bridge_internal");
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    ASSERT_NOT_NULL(fixture);
    ASSERT_EQ(fixture->format, HALA_BIO_FORMAT_SAM);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            fixture->text,
            strlen(fixture->text),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://raw_sam_alignment_bridge_internal.sam",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_SAM);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_RAW_ALIGNMENT);
    ASSERT_EQ(bundle.route.asset_kind, HALA_BIO_ASSET_UNKNOWN);
    ASSERT_TRUE(bundle.route.external_bridge_required);
    ASSERT_NOT_NULL(bundle.sequence_batch);
    ASSERT_EQ(bundle.sequence_batch->record_count, 2);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(bundle.sequence_batch, "input_format"), "sam") == 0);
    ASSERT_NOT_NULL(bundle.sample_metadata_directory);
    ASSERT_TRUE(bundle.qc_report_ready);
    ASSERT_NOT_NULL(bundle.index_repository);
    ASSERT_EQ(bundle.index_repository->kmer_length, 5);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "input.bridge.alignment"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.alignment.bridge_completed"));
    hala_bio_intake_bundle_clear(&bundle);
    PASS();
}

TEST(bio_variant_result_package_bridges_vcf_fixture) {
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_fixture_by_name("variant_result_vcf");
    hala_bio_variant_result_package_t package_info = hala_bio_variant_result_package_init();
    char* serialized = NULL;
    size_t serialized_len = 0U;

    ASSERT_NOT_NULL(fixture);
    ASSERT_EQ(fixture->format, HALA_BIO_FORMAT_VCF);
    ASSERT_EQ(
        hala_bio_detect_format_memory(fixture->text, strlen(fixture->text)),
        HALA_BIO_FORMAT_VCF);
    ASSERT_EQ(
        hala_bio_variant_result_package_bridge_memory(
            &package_info,
            fixture->text,
            strlen(fixture->text),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://variant_result_vcf.vcf"),
        HALA_OK);
    ASSERT_EQ(package_info.source_format, HALA_BIO_FORMAT_VCF);
    ASSERT_TRUE(strcmp(package_info.package_name, "variant_result_vcf") == 0);
    ASSERT_TRUE(strcmp(package_info.schema_version, "1.0.0-foundation-freeze") == 0);
    ASSERT_TRUE(strcmp(package_info.encoding_name, "vcf_text") == 0);
    ASSERT_TRUE(strcmp(package_info.precision_name, "phred_qual") == 0);
    ASSERT_NOT_NULL(hala_bio_variant_result_package_get_metadata(&package_info, "bridge_source_format"));
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&package_info, "bridge_source_format"), "vcf") == 0);
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&package_info, "bridge_scope"), "raw_vcf_to_variant_result_package") == 0);
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&package_info, "vcf_version"), "VCFv4.3") == 0);
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&package_info, "variant_record_count"), "1") == 0);
    ASSERT_EQ(
        hala_bio_variant_result_package_write_memory(
            &package_info,
            &serialized,
            &serialized_len),
        HALA_OK);
    ASSERT_TRUE(serialized_len > 0U);
    ASSERT_TRUE(strstr(serialized, "#HALA-BIO-VARIANT-PACKAGE\t1") != NULL);
    ASSERT_TRUE(strstr(serialized, "@source_format\tvcf") != NULL);
    ASSERT_TRUE(strstr(serialized, "variant.bridge.completed") != NULL);
    hala_free(serialized);
    PASS();
}

TEST(bio_intake_bundle_bridges_vcf_input) {
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_fixture_by_name("variant_result_vcf");
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    ASSERT_NOT_NULL(fixture);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            fixture->text,
            strlen(fixture->text),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://variant_result_vcf.vcf",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_VCF);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_RAW_VARIANT);
    ASSERT_TRUE(bundle.route.external_bridge_required);
    ASSERT_TRUE(bundle.variant_result_package_ready);
    ASSERT_TRUE(bundle.sequence_batch == NULL);
    ASSERT_TRUE(bundle.sample_metadata_directory == NULL);
    ASSERT_TRUE(bundle.index_repository == NULL);
    ASSERT_TRUE(strcmp(bundle.variant_result_package.package_name, "variant_result_vcf") == 0);
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&bundle.variant_result_package, "variant_record_count"), "1") == 0);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "input.bridge.variant"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.variant.bridge_completed"));
    hala_bio_intake_bundle_clear(&bundle);
    PASS();
}

TEST(bio_variant_result_package_bridges_bcf_memory) {
    static const char g_bio_unit_bcf_header[] =
        "##fileformat=VCFv4.3\n"
        "##source=HaLaBioUnit\n"
        "#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\n";
    unsigned char bcf[160];
    size_t offset = 0U;
    hala_bio_variant_result_package_t package_info = hala_bio_variant_result_package_init();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    memset(bcf, 0, sizeof(bcf));
    bcf[offset++] = 'B';
    bcf[offset++] = 'C';
    bcf[offset++] = 'F';
    bcf[offset++] = 2U;
    bcf[offset++] = 2U;
    offset = hala_bio_write_u32_le(bcf, offset, (uint32_t)sizeof(g_bio_unit_bcf_header));
    memcpy(bcf + offset, g_bio_unit_bcf_header, sizeof(g_bio_unit_bcf_header));
    offset += sizeof(g_bio_unit_bcf_header);
    offset = hala_bio_write_u32_le(bcf, offset, 0U);
    offset = hala_bio_write_u32_le(bcf, offset, 0U);

    ASSERT_EQ(
        hala_bio_detect_format_memory(bcf, offset),
        HALA_BIO_FORMAT_BCF);
    ASSERT_EQ(
        hala_bio_variant_result_package_bridge_memory(
            &package_info,
            bcf,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://unit_variants.bcf"),
        HALA_OK);
    ASSERT_EQ(package_info.source_format, HALA_BIO_FORMAT_BCF);
    ASSERT_TRUE(strcmp(package_info.package_name, "unit_variants") == 0);
    ASSERT_TRUE(strcmp(package_info.encoding_name, "bcf_binary") == 0);
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&package_info, "bridge_source_format"), "bcf") == 0);
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&package_info, "bridge_scope"), "raw_bcf_to_variant_result_package") == 0);
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&package_info, "bcf_version"), "BCFv2.2") == 0);
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&package_info, "vcf_version"), "VCFv4.3") == 0);
    ASSERT_TRUE(strcmp(hala_bio_variant_result_package_get_metadata(&package_info, "variant_record_count"), "1") == 0);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            bcf,
            offset,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://unit_variants.bcf",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_BCF);
    ASSERT_TRUE(bundle.variant_result_package_ready);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "input.bridge.variant"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.variant.bridge_completed"));
    hala_bio_intake_bundle_clear(&bundle);
    PASS();
}

TEST(bio_index_repository_bridges_fasta_index_fixture) {
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_fixture_by_name("raw_fasta_index_bridge");
    hala_bio_index_repository_t* repository = hala_bio_index_repository_create(5);
    hala_bio_input_route_t route = hala_bio_input_route_init();
    char* serialized = NULL;
    size_t serialized_len = 0U;

    ASSERT_NOT_NULL(fixture);
    ASSERT_NOT_NULL(repository);
    ASSERT_EQ(fixture->format, HALA_BIO_FORMAT_FASTA_INDEX);
    ASSERT_EQ(
        hala_bio_detect_format_memory(fixture->text, strlen(fixture->text)),
        HALA_BIO_FORMAT_FASTA_INDEX);
    ASSERT_EQ(
        hala_bio_index_repository_bridge_memory(
            repository,
            fixture->text,
            strlen(fixture->text),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://genome_reference.fasta.fai"),
        HALA_OK);
    ASSERT_EQ(repository->kmer_length, 5);
    ASSERT_EQ(repository->sequence_count, 2);
    ASSERT_EQ_I64(repository->total_bases, 38);
    ASSERT_EQ(repository->total_kmers, 0U);
    ASSERT_EQ(repository->distinct_kmers, 0U);
    ASSERT_TRUE(strcmp(repository->build_trace, "fasta-index-bridge-v1") == 0);
    ASSERT_TRUE(strcmp(repository->asset_id, "genome_reference.raw_index_source.sequence_index_repository") == 0);
    ASSERT_TRUE(strcmp(repository->source_asset_id, "genome_reference.raw_index_source") == 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "bridge_source_format"), "fasta_index") == 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "bridge_scope"), "raw_fasta_index_to_sequence_index_repository") == 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "largest_sequence_name"), "chrMock") == 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "largest_sequence_length"), "22") == 0);
    ASSERT_EQ(
        hala_bio_input_route_memory(
            &route,
            fixture->text,
            strlen(fixture->text),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://genome_reference.fasta.fai"),
        HALA_OK);
    ASSERT_EQ(route.format, HALA_BIO_FORMAT_FASTA_INDEX);
    ASSERT_EQ(route.object_kind, HALA_BIO_OBJECT_RAW_INDEX);
    ASSERT_EQ(route.asset_kind, HALA_BIO_ASSET_INDEX_REPOSITORY);
    ASSERT_TRUE(strcmp(route.route_id, "route.fasta_index.raw_index_bridge") == 0);
    ASSERT_EQ(route.promoted_object_kind, HALA_BIO_OBJECT_INDEX_REPOSITORY);
    ASSERT_EQ(route.promoted_asset_kind, HALA_BIO_ASSET_INDEX_REPOSITORY);
    ASSERT_EQ(route.commitment, HALA_BIO_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_TRUE(route.external_bridge_required);
    ASSERT_EQ(route.workflow_lane_count, 2);
    ASSERT_TRUE(strcmp(route.workflow_lanes[0], "quality_control_and_preprocessing") == 0);
    ASSERT_TRUE(strcmp(route.workflow_lanes[1], "variation_and_expression_analysis") == 0);
    ASSERT_EQ(route.molecule, HALA_BIO_MOLECULE_DNA);
    ASSERT_TRUE(strcmp(route.asset_id, "genome_reference.raw_index_source.sequence_index_repository") == 0);
    ASSERT_TRUE(strcmp(route.asset_version, "1.0.0-foundation-freeze") == 0);
    ASSERT_TRUE(strcmp(route.source_asset_id, "genome_reference.raw_index_source") == 0);
    ASSERT_TRUE(strcmp(route.source_asset_version, "1.0.0-foundation-freeze") == 0);
    ASSERT_EQ(
        hala_bio_index_repository_write_memory(
            repository,
            &serialized,
            &serialized_len),
        HALA_OK);
    ASSERT_TRUE(serialized_len > 0U);
    ASSERT_TRUE(strstr(serialized, "#HALA-BIO-INDEX\t1") != NULL);
    ASSERT_TRUE(strstr(serialized, "@metadata\tbridge_scope\traw_fasta_index_to_sequence_index_repository") != NULL);
    ASSERT_TRUE(strstr(serialized, "index.bridge.completed") != NULL);
    hala_free(serialized);
    hala_bio_index_repository_destroy(repository);
    PASS();
}

TEST(bio_index_repository_bridges_gzip_index_memory) {
    unsigned char gzi[24];
    size_t offset = 0U;
    hala_bio_index_repository_t* repository = hala_bio_index_repository_create(5);
    hala_bio_input_route_t route = hala_bio_input_route_init();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    ASSERT_NOT_NULL(repository);
    memset(gzi, 0, sizeof(gzi));
    offset = hala_bio_write_u64_le(gzi, offset, 1U);
    offset = hala_bio_write_u64_le(gzi, offset, 123U);
    offset = hala_bio_write_u64_le(gzi, offset, 456U);
    ASSERT_EQ(offset, sizeof(gzi));
    ASSERT_EQ(
        hala_bio_detect_format_memory(gzi, sizeof(gzi)),
        HALA_BIO_FORMAT_GZIP_INDEX);
    ASSERT_EQ(
        hala_bio_index_repository_bridge_memory(
            repository,
            gzi,
            sizeof(gzi),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://genome_reads.fastq.gz.gzi"),
        HALA_OK);
    ASSERT_EQ(repository->kmer_length, 5);
    ASSERT_EQ(repository->sequence_count, 0);
    ASSERT_EQ_I64(repository->total_bases, 0);
    ASSERT_TRUE(strcmp(repository->build_trace, "gzip-index-bridge-v1") == 0);
    ASSERT_TRUE(strcmp(repository->asset_id, "genome_reads.raw_index_source.sequence_index_repository") == 0);
    ASSERT_TRUE(strcmp(repository->source_asset_id, "genome_reads.raw_index_source") == 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "bridge_source_format"), "gzip_index") == 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "bridge_scope"), "raw_gzip_index_to_sequence_index_repository") == 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "gzip_pair_count"), "1") == 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "last_compressed_offset"), "123") == 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "last_uncompressed_offset"), "456") == 0);
    ASSERT_EQ(
        hala_bio_input_route_memory(
            &route,
            gzi,
            sizeof(gzi),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://genome_reads.fastq.gz.gzi"),
        HALA_OK);
    ASSERT_TRUE(strcmp(route.asset_id, "genome_reads.raw_index_source.sequence_index_repository") == 0);
    ASSERT_TRUE(strcmp(route.source_asset_id, "genome_reads.raw_index_source") == 0);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            gzi,
            sizeof(gzi),
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://genome_reads.fastq.gz.gzi",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_GZIP_INDEX);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_RAW_INDEX);
    ASSERT_TRUE(bundle.route.external_bridge_required);
    ASSERT_NOT_NULL(bundle.index_repository);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "input.bridge.index"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.index.bridge_completed"));
    hala_bio_intake_bundle_clear(&bundle);
    hala_bio_index_repository_destroy(repository);
    PASS();
}

TEST(bio_sample_metadata_directory_reads_public_fixture) {
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_fixture_by_name("protein_metadata_directory_public");
    size_t fixture_len;
    hala_bio_sample_metadata_directory_t* directory = hala_bio_sample_metadata_directory_create();
    hala_bio_sample_metadata_directory_t* directory_copy = hala_bio_sample_metadata_directory_create();
    hala_bio_asset_digest_t digest = hala_bio_asset_digest_init();
    hala_bio_asset_compare_result_t compare = hala_bio_asset_compare_result_init();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();
    const hala_bio_sample_metadata_record_t* prot_a;
    const hala_bio_sample_metadata_record_t* prot_b;

    ASSERT_NOT_NULL(fixture);
    ASSERT_NOT_NULL(directory);
    ASSERT_NOT_NULL(directory_copy);
    fixture_len = strlen(fixture->text);
    ASSERT_EQ(fixture->format, HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(
        hala_bio_detect_format_memory(fixture->text, fixture_len),
        HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(
        hala_bio_sample_metadata_directory_read_memory(
            directory,
            fixture->text,
            fixture_len,
            "memory://protein_metadata_directory_public.bio"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_sample_metadata_directory_read_memory(
            directory_copy,
            fixture->text,
            fixture_len,
            "memory://protein_metadata_directory_public_copy.bio"),
        HALA_OK);
    ASSERT_TRUE(
        strcmp(
            directory->asset_id,
            "sample_metadata_directory.protein_reference_fasta_public") == 0);
    ASSERT_TRUE(strcmp(directory->asset_version, "1.0.0-foundation-freeze") == 0);
    ASSERT_TRUE(
        strcmp(
            directory->workspace_path,
            "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public") == 0);
    ASSERT_EQ(directory->record_count, 2);
    ASSERT_TRUE(hala_bio_directory_has_diagnostic(directory, "sample_metadata.archive.ready"));
    prot_a = hala_bio_sample_metadata_directory_find(directory, "ProtA");
    prot_b = hala_bio_sample_metadata_directory_find(directory, "ProtB");
    ASSERT_NOT_NULL(prot_a);
    ASSERT_NOT_NULL(prot_b);
    ASSERT_TRUE(strcmp(prot_a->platform_name, "orbitrap") == 0);
    ASSERT_TRUE(strcmp(prot_b->run_id, "RUN-PROT-01") == 0);
    ASSERT_TRUE(strcmp(hala_bio_record_entry_value(prot_a, "example_record_id"), "pepAlpha") == 0);
    ASSERT_TRUE(strcmp(hala_bio_record_entry_value(prot_b, "record_count"), "1") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_record_entry_value(prot_b, "workflow_lane"),
            "sequence_and_omics_data_ingress") == 0);
    ASSERT_EQ(hala_bio_sample_metadata_directory_digest(directory, &digest), HALA_OK);
    ASSERT_EQ(digest.asset_kind, HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(digest.format, HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_TRUE(digest.serialized_size > 0U);
    ASSERT_EQ(
        hala_bio_sample_metadata_directory_compare(directory, directory_copy, &compare),
        HALA_OK);
    ASSERT_TRUE(compare.payload_equal);
    ASSERT_EQ(compare.difference_count, 0);
    ASSERT_TRUE(compare.asset_id_equal);
    ASSERT_TRUE(compare.asset_version_equal);
    ASSERT_TRUE(compare.left_digest_fnv1a64 == compare.right_digest_fnv1a64);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            fixture->text,
            fixture_len,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://protein_metadata_directory_public.bio",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(bundle.route.asset_kind, HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY);
    ASSERT_TRUE(bundle.route.formal_asset);
    ASSERT_FALSE(bundle.route.external_bridge_required);
    ASSERT_NOT_NULL(bundle.sample_metadata_directory);
    ASSERT_TRUE(bundle.index_repository == NULL);
    ASSERT_FALSE(bundle.qc_report_ready);
    ASSERT_FALSE(bundle.variant_result_package_ready);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.sample_metadata.completed"));
    hala_bio_intake_bundle_clear(&bundle);
    hala_bio_sample_metadata_directory_destroy(directory_copy);
    hala_bio_sample_metadata_directory_destroy(directory);
    PASS();
}

TEST(bio_sequence_batch_reconciles_samples_from_metadata_directory_hints) {
    const char fastq[] =
        "@readA library=LIB-A run=RUN-A platform=novaseq\n"
        "ACGT\n"
        "+\n"
        "IIII\n"
        "@readB library=LIB-B run=RUN-B platform=nextseq\n"
        "TTAA\n"
        "+\n"
        "IIII\n";
    hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
    hala_bio_sample_metadata_directory_t* directory = hala_bio_sample_metadata_directory_create();
    hala_bio_sample_metadata_directory_t* rebuilt = hala_bio_sample_metadata_directory_create();
    hala_bio_sample_metadata_record_t record_a;
    hala_bio_sample_metadata_record_t record_b;

    ASSERT_NOT_NULL(batch);
    ASSERT_NOT_NULL(directory);
    ASSERT_NOT_NULL(rebuilt);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            fastq,
            strlen(fastq),
            HALA_BIO_FORMAT_FASTQ,
            "memory://bio.reconcile.fastq"),
        HALA_OK);
    ASSERT_TRUE(batch->records[0].sample_id[0] == '\0');
    ASSERT_TRUE(batch->records[1].sample_id[0] == '\0');
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "sample_count"), "0") == 0);

    memset(&record_a, 0, sizeof(record_a));
    memset(&record_b, 0, sizeof(record_b));
    strcpy(record_a.sample_id, "SampleA");
    strcpy(record_a.subject_id, "SubjectA");
    strcpy(record_a.specimen_id, "SpecimenA");
    strcpy(record_a.library_id, "LIB-A");
    strcpy(record_a.assay_name, "dna");
    strcpy(record_a.platform_name, "novaseq");
    strcpy(record_a.run_id, "RUN-A");
    strcpy(record_a.source_uri, "project://bio/reconcile/SampleA");
    strcpy(record_b.sample_id, "SampleB");
    strcpy(record_b.subject_id, "SubjectB");
    strcpy(record_b.specimen_id, "SpecimenB");
    strcpy(record_b.library_id, "LIB-B");
    strcpy(record_b.assay_name, "dna");
    strcpy(record_b.platform_name, "nextseq");
    strcpy(record_b.run_id, "RUN-B");
    strcpy(record_b.source_uri, "project://bio/reconcile/SampleB");

    ASSERT_EQ(hala_bio_sample_metadata_directory_add_record(directory, &record_a), HALA_OK);
    ASSERT_EQ(hala_bio_sample_metadata_directory_add_record(directory, &record_b), HALA_OK);
    ASSERT_EQ(hala_bio_sequence_batch_reconcile_samples(batch, directory), HALA_OK);
    ASSERT_TRUE(strcmp(batch->records[0].sample_id, "SampleA") == 0);
    ASSERT_TRUE(strcmp(batch->records[1].sample_id, "SampleB") == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(batch, "sample_count"), "2") == 0);
    ASSERT_EQ(
        hala_bio_sequence_batch_build_sample_metadata_directory(batch, rebuilt),
        HALA_OK);
    ASSERT_EQ(rebuilt->record_count, 2);
    ASSERT_TRUE(strcmp(rebuilt->records[0].sample_id, "SampleA") == 0);
    ASSERT_TRUE(strcmp(rebuilt->records[1].sample_id, "SampleB") == 0);

    hala_bio_sample_metadata_directory_destroy(rebuilt);
    hala_bio_sample_metadata_directory_destroy(directory);
    hala_bio_sequence_batch_destroy(batch);
    PASS();
}

TEST(bio_sequence_batch_reconcile_samples_rejects_ambiguous_hints) {
    const char fastq[] =
        "@readA run=RUN-SHARED platform=novaseq\n"
        "ACGT\n"
        "+\n"
        "IIII\n";
    hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
    hala_bio_sample_metadata_directory_t* directory = hala_bio_sample_metadata_directory_create();
    hala_bio_sample_metadata_record_t record_a;
    hala_bio_sample_metadata_record_t record_b;

    ASSERT_NOT_NULL(batch);
    ASSERT_NOT_NULL(directory);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            fastq,
            strlen(fastq),
            HALA_BIO_FORMAT_FASTQ,
            "memory://bio.reconcile.ambiguous.fastq"),
        HALA_OK);

    memset(&record_a, 0, sizeof(record_a));
    memset(&record_b, 0, sizeof(record_b));
    strcpy(record_a.sample_id, "SampleA");
    strcpy(record_a.platform_name, "novaseq");
    strcpy(record_a.run_id, "RUN-SHARED");
    strcpy(record_b.sample_id, "SampleB");
    strcpy(record_b.platform_name, "novaseq");
    strcpy(record_b.run_id, "RUN-SHARED");

    ASSERT_EQ(hala_bio_sample_metadata_directory_add_record(directory, &record_a), HALA_OK);
    ASSERT_EQ(hala_bio_sample_metadata_directory_add_record(directory, &record_b), HALA_OK);
    ASSERT_EQ(hala_bio_sequence_batch_reconcile_samples(batch, directory), HALA_ERR_STATE);
    ASSERT_TRUE(batch->records[0].sample_id[0] == '\0');
    ASSERT_TRUE(hala_bio_batch_has_diagnostic(batch, "sample.reconcile"));

    hala_bio_sample_metadata_directory_destroy(directory);
    hala_bio_sequence_batch_destroy(batch);
    PASS();
}

TEST(bio_public_transcriptome_fastq_materializes_formal_qc_report) {
    static const char g_public_fastq_source_uri[] =
        "src/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json#transcriptome_reads_fastq_public";
    const hala_bio_acceptance_fixture_t* raw_fixture = hala_bio_acceptance_fixture_get(2);
    const hala_bio_acceptance_fixture_t* qc_fixture = hala_bio_fixture_by_name("transcriptome_qc_report_public");
    size_t raw_len;
    size_t qc_len;
    hala_bio_qc_report_t expected_report = hala_bio_qc_report_init();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();
    hala_bio_intake_asset_status_t asset_status = hala_bio_intake_asset_status_init();

    ASSERT_NOT_NULL(raw_fixture);
    ASSERT_NOT_NULL(qc_fixture);
    raw_len = strlen(raw_fixture->text);
    qc_len = strlen(qc_fixture->text);
    ASSERT_EQ(raw_fixture->scenario, HALA_BIO_SCENARIO_TRANSCRIPTOME_SINGLE_CELL);
    ASSERT_EQ(raw_fixture->format, HALA_BIO_FORMAT_FASTQ);
    ASSERT_EQ(raw_fixture->molecule, HALA_BIO_MOLECULE_RNA);
    ASSERT_TRUE(strstr(raw_fixture->text, "@cellA_read1 sample=CellA") != NULL);
    ASSERT_EQ(
        hala_bio_detect_format_memory(raw_fixture->text, raw_len),
        HALA_BIO_FORMAT_FASTQ);
    ASSERT_EQ(qc_fixture->format, HALA_BIO_FORMAT_QC_REPORT);
    ASSERT_EQ(
        hala_bio_qc_report_read_memory(
            &expected_report,
            qc_fixture->text,
            qc_len,
            "memory://transcriptome_qc_report_public.bio"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            raw_fixture->text,
            raw_len,
            HALA_BIO_FORMAT_UNKNOWN,
            g_public_fastq_source_uri,
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_FASTQ);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_SEQUENCE_BATCH);
    ASSERT_EQ(bundle.route.asset_kind, HALA_BIO_ASSET_SEQUENCE_BATCH);
    ASSERT_TRUE(strcmp(bundle.route.route_id, "route.fastq.sequence_batch") == 0);
    ASSERT_EQ(bundle.route.promoted_object_kind, HALA_BIO_OBJECT_SEQUENCE_BATCH);
    ASSERT_EQ(bundle.route.promoted_asset_kind, HALA_BIO_ASSET_SEQUENCE_BATCH);
    ASSERT_EQ(bundle.route.commitment, HALA_BIO_COMMITMENT_PUBLIC_FREEZE);
    ASSERT_TRUE(bundle.route.formal_asset);
    ASSERT_FALSE(bundle.route.external_bridge_required);
    ASSERT_EQ(bundle.route.workflow_lane_count, 3);
    ASSERT_TRUE(strcmp(bundle.route.workflow_lanes[0], "sequence_and_omics_data_ingress") == 0);
    ASSERT_TRUE(strcmp(bundle.route.workflow_lanes[2], "variation_and_expression_analysis") == 0);
    ASSERT_TRUE(strcmp(bundle.route.asset_id, "sequence_batch.transcriptome_reads_fastq_public") == 0);
    ASSERT_NOT_NULL(bundle.sequence_batch);
    ASSERT_NOT_NULL(bundle.sample_metadata_directory);
    ASSERT_TRUE(bundle.qc_report_ready);
    ASSERT_NOT_NULL(bundle.index_repository);
    ASSERT_FALSE(bundle.variant_result_package_ready);
    ASSERT_EQ(bundle.sequence_batch->record_count, 2);
    ASSERT_EQ(bundle.sample_metadata_directory->record_count, 2);
    ASSERT_TRUE(strcmp(bundle.sequence_batch->asset_id, bundle.route.asset_id) == 0);
    ASSERT_TRUE(strcmp(bundle.sequence_batch->asset_version, bundle.route.asset_version) == 0);
    ASSERT_TRUE(strcmp(hala_bio_sequence_batch_get_metadata(bundle.sequence_batch, "input_format"), "fastq") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_sequence_batch_get_metadata(bundle.sequence_batch, "source_uri"),
            g_public_fastq_source_uri) == 0);
    ASSERT_TRUE(strcmp(bundle.qc_report.source_asset_id, bundle.sequence_batch->asset_id) == 0);
    ASSERT_TRUE(strcmp(bundle.qc_report.source_asset_version, bundle.sequence_batch->asset_version) == 0);
    ASSERT_TRUE(strcmp(bundle.qc_report.asset_id, expected_report.asset_id) == 0);
    ASSERT_TRUE(strcmp(bundle.qc_report.asset_version, expected_report.asset_version) == 0);
    ASSERT_TRUE(strcmp(bundle.qc_report.source_asset_id, expected_report.source_asset_id) == 0);
    ASSERT_TRUE(strcmp(bundle.qc_report.source_asset_version, expected_report.source_asset_version) == 0);
    ASSERT_EQ(bundle.qc_report.source_format, expected_report.source_format);
    ASSERT_EQ(bundle.qc_report.dominant_molecule, expected_report.dominant_molecule);
    ASSERT_EQ(bundle.qc_report.total_records, expected_report.total_records);
    ASSERT_EQ(bundle.qc_report.total_bases, expected_report.total_bases);
    ASSERT_EQ(bundle.qc_report.min_length, expected_report.min_length);
    ASSERT_EQ(bundle.qc_report.max_length, expected_report.max_length);
    ASSERT_NEAR(bundle.qc_report.mean_length, expected_report.mean_length, 1e-12);
    ASSERT_NEAR(bundle.qc_report.gc_fraction, expected_report.gc_fraction, 1e-12);
    ASSERT_NEAR(bundle.qc_report.mean_quality, expected_report.mean_quality, 1e-12);
    ASSERT_EQ(bundle.qc_report.q20_bases, expected_report.q20_bases);
    ASSERT_EQ(bundle.qc_report.q30_bases, expected_report.q30_bases);
    ASSERT_EQ(bundle.qc_report.ambiguous_bases, expected_report.ambiguous_bases);
    ASSERT_EQ(bundle.qc_report.metadata_count, expected_report.metadata_count);
    ASSERT_EQ(bundle.qc_report.diagnostic_count, expected_report.diagnostic_count);
    ASSERT_TRUE(
        strcmp(
            hala_bio_qc_report_get_metadata(&bundle.qc_report, "workflow_lane"),
            hala_bio_qc_report_get_metadata(&expected_report, "workflow_lane")) == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_qc_report_get_metadata(&bundle.qc_report, "source_format"),
            hala_bio_qc_report_get_metadata(&expected_report, "source_format")) == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_qc_report_get_metadata(&bundle.qc_report, "dominant_molecule"),
            hala_bio_qc_report_get_metadata(&expected_report, "dominant_molecule")) == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_qc_report_get_metadata(&bundle.qc_report, "source_uri"),
            hala_bio_qc_report_get_metadata(&expected_report, "source_uri")) == 0);
    ASSERT_TRUE(hala_bio_report_has_diagnostic(&bundle.qc_report, "qc.ambiguous"));
    ASSERT_TRUE(hala_bio_report_has_diagnostic(&expected_report, "qc.ambiguous"));
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.sequence.completed"));
    ASSERT_EQ(hala_bio_intake_bundle_diagnostic_count(&bundle), bundle.diagnostic_count);
    ASSERT_NOT_NULL(hala_bio_intake_bundle_diagnostic_find(&bundle, "intake.sequence.completed"));
    ASSERT_EQ(hala_bio_intake_bundle_asset_status_count(&bundle), 5);
    ASSERT_EQ(
        hala_bio_intake_bundle_require_asset(
            &bundle,
            HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY,
            &asset_status),
        HALA_OK);
    ASSERT_TRUE(asset_status.ready);
    ASSERT_EQ(asset_status.object_kind, HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(asset_status.asset_kind, HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(asset_status.item_count, 2);
    ASSERT_TRUE(strcmp(asset_status.asset_id, "sample_metadata_directory.transcriptome_reads_fastq_public") == 0);
    ASSERT_TRUE(strcmp(asset_status.diagnostic_tag, "intake.asset.sample_metadata.ready") == 0);
    ASSERT_EQ(
        hala_bio_intake_bundle_require_asset(
            &bundle,
            HALA_BIO_OBJECT_QC_REPORT,
            &asset_status),
        HALA_OK);
    ASSERT_TRUE(asset_status.ready);
    ASSERT_EQ(asset_status.total_bases, 24);
    ASSERT_TRUE(strcmp(asset_status.source_asset_id, bundle.sequence_batch->asset_id) == 0);
    ASSERT_EQ(
        hala_bio_intake_bundle_require_asset(
            &bundle,
            HALA_BIO_OBJECT_INDEX_REPOSITORY,
            &asset_status),
        HALA_OK);
    ASSERT_TRUE(asset_status.ready);
    ASSERT_TRUE(asset_status.item_count > 0);
    ASSERT_TRUE(strcmp(asset_status.build_trace, "kmer-build-v1") == 0);
    ASSERT_EQ(
        hala_bio_intake_bundle_require_asset(
            &bundle,
            HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE,
            &asset_status),
        HALA_ERR_STATE);
    ASSERT_FALSE(asset_status.ready);
    ASSERT_EQ(asset_status.object_kind, HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);
    ASSERT_TRUE(strcmp(asset_status.diagnostic_tag, "intake.asset.variant_package.missing") == 0);
    hala_bio_intake_bundle_clear(&bundle);
    PASS();
}

TEST(bio_public_sequence_inputs_materialize_foundation_named_workspace_assets) {
    typedef struct {
        const char* fixture_name;
        const char* source_uri;
        const char* expected_sample_metadata_asset_id;
        const char* expected_workspace_path;
        const char* expected_index_asset_id;
        const char* expected_sequence_asset_id;
    } hala_bio_public_sequence_case_t;

    static const hala_bio_public_sequence_case_t cases[] = {
        {
            "genome_reference_fasta",
            "src/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json#genome_reference_fasta_public",
            "sample_metadata_directory.genome_reference_fasta_public",
            "project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public",
            "sequence_index_repository.genome_reference_fasta_public",
            "sequence_batch.genome_reference_fasta_public"
        },
        {
            "transcriptome_reads_fastq",
            "src/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json#transcriptome_reads_fastq_public",
            "sample_metadata_directory.transcriptome_reads_fastq_public",
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public",
            "sequence_index_repository.transcriptome_reads_fastq_public",
            "sequence_batch.transcriptome_reads_fastq_public"
        },
        {
            "protein_reference_fasta",
            "src/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json#protein_reference_fasta_public",
            "sample_metadata_directory.protein_reference_fasta_public",
            "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public",
            "sequence_index_repository.protein_reference_fasta_public",
            "sequence_batch.protein_reference_fasta_public"
        }
    };
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();
    size_t i;

    for (i = 0U; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const hala_bio_public_sequence_case_t* test_case = &cases[i];
        const hala_bio_acceptance_fixture_t* fixture =
            hala_bio_fixture_by_name(test_case->fixture_name);

        ASSERT_NOT_NULL(fixture);
        ASSERT_EQ(
            hala_bio_intake_bundle_ingest_memory(
                &bundle,
                fixture->text,
                strlen(fixture->text),
                HALA_BIO_FORMAT_UNKNOWN,
                test_case->source_uri,
                5),
            HALA_OK);
        ASSERT_NOT_NULL(bundle.sequence_batch);
        ASSERT_NOT_NULL(bundle.sample_metadata_directory);
        ASSERT_TRUE(bundle.qc_report_ready);
        ASSERT_NOT_NULL(bundle.index_repository);
        ASSERT_TRUE(
            strcmp(bundle.sequence_batch->asset_id, test_case->expected_sequence_asset_id) == 0);
        ASSERT_TRUE(
            strcmp(
                bundle.sample_metadata_directory->asset_id,
                test_case->expected_sample_metadata_asset_id) == 0);
        ASSERT_TRUE(
            strcmp(
                bundle.sample_metadata_directory->workspace_path,
                test_case->expected_workspace_path) == 0);
        ASSERT_TRUE(
            hala_bio_directory_has_diagnostic(
                bundle.sample_metadata_directory,
                "sample_metadata.archive.ready"));
        ASSERT_TRUE(
            strcmp(bundle.qc_report.source_asset_id, bundle.sequence_batch->asset_id) == 0);
        ASSERT_TRUE(
            strcmp(bundle.qc_report.source_asset_version, bundle.sequence_batch->asset_version) == 0);
        ASSERT_TRUE(
            strcmp(
                hala_bio_qc_report_get_metadata(&bundle.qc_report, "source_uri"),
                test_case->source_uri) == 0);
        ASSERT_TRUE(
            strcmp(
                hala_bio_qc_report_get_metadata(&bundle.qc_report, "source_format"),
                hala_bio_format_name(fixture->format)) == 0);
        ASSERT_TRUE(
            strcmp(
                hala_bio_qc_report_get_metadata(&bundle.qc_report, "workflow_lane"),
                "quality_control_and_preprocessing") == 0);
        ASSERT_TRUE(
            strcmp(bundle.index_repository->asset_id, test_case->expected_index_asset_id) == 0);
        ASSERT_TRUE(
            strcmp(
                bundle.index_repository->source_asset_id,
                test_case->expected_sequence_asset_id) == 0);
        ASSERT_TRUE(
            strcmp(
                bundle.index_repository->source_asset_version,
                bundle.sequence_batch->asset_version) == 0);
        ASSERT_TRUE(
            strcmp(
                hala_bio_index_repository_get_metadata(bundle.index_repository, "source_uri"),
                test_case->source_uri) == 0);
        ASSERT_TRUE(
            strcmp(
                hala_bio_index_repository_get_metadata(bundle.index_repository, "source_format"),
                hala_bio_format_name(fixture->format)) == 0);
        ASSERT_TRUE(
            strcmp(
                hala_bio_index_repository_get_metadata(bundle.index_repository, "workflow_lane"),
                "quality_control_and_preprocessing") == 0);
        hala_bio_intake_bundle_clear(&bundle);
    }
    PASS();
}

TEST(bio_qc_report_reads_public_fixture) {
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_fixture_by_name("transcriptome_qc_report_public");
    size_t fixture_len;
    hala_bio_qc_report_t report = hala_bio_qc_report_init();
    hala_bio_qc_report_t report_copy = hala_bio_qc_report_init();
    hala_bio_asset_digest_t digest = hala_bio_asset_digest_init();
    hala_bio_asset_compare_result_t compare = hala_bio_asset_compare_result_init();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    ASSERT_NOT_NULL(fixture);
    fixture_len = strlen(fixture->text);
    ASSERT_EQ(fixture->format, HALA_BIO_FORMAT_QC_REPORT);
    ASSERT_EQ(
        hala_bio_detect_format_memory(fixture->text, fixture_len),
        HALA_BIO_FORMAT_QC_REPORT);
    ASSERT_EQ(
        hala_bio_qc_report_read_memory(
            &report,
            fixture->text,
            fixture_len,
            "memory://transcriptome_qc_report_public.bio"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_qc_report_read_memory(
            &report_copy,
            fixture->text,
            fixture_len,
            "memory://transcriptome_qc_report_public_copy.bio"),
        HALA_OK);
    ASSERT_TRUE(strcmp(report.asset_id, "qc_report.transcriptome_reads_fastq_public") == 0);
    ASSERT_EQ(report.source_format, HALA_BIO_FORMAT_FASTQ);
    ASSERT_EQ(report.dominant_molecule, HALA_BIO_MOLECULE_RNA);
    ASSERT_EQ(report.total_records, 2);
    ASSERT_EQ(report.total_bases, 24);
    ASSERT_EQ(report.q20_bases, 20U);
    ASSERT_EQ(report.q30_bases, 20U);
    ASSERT_EQ(report.ambiguous_bases, 1U);
    ASSERT_TRUE(strcmp(hala_bio_qc_report_get_metadata(&report, "source_format"), "fastq") == 0);
    ASSERT_TRUE(strcmp(hala_bio_qc_report_get_metadata(&report, "dominant_molecule"), "RNA") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_qc_report_get_metadata(&report, "workflow_lane"),
            "quality_control_and_preprocessing") == 0);
    ASSERT_TRUE(hala_bio_report_has_diagnostic(&report, "qc.ambiguous"));
    ASSERT_EQ(hala_bio_qc_report_digest(&report, &digest), HALA_OK);
    ASSERT_EQ(digest.asset_kind, HALA_BIO_ASSET_QC_REPORT);
    ASSERT_EQ(digest.format, HALA_BIO_FORMAT_QC_REPORT);
    ASSERT_TRUE(digest.serialized_size > 0U);
    ASSERT_EQ(hala_bio_qc_report_compare(&report, &report_copy, &compare), HALA_OK);
    ASSERT_TRUE(compare.payload_equal);
    ASSERT_EQ(compare.difference_count, 0);
    ASSERT_TRUE(compare.asset_id_equal);
    ASSERT_TRUE(compare.asset_version_equal);
    ASSERT_TRUE(compare.left_digest_fnv1a64 == compare.right_digest_fnv1a64);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            fixture->text,
            fixture_len,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://transcriptome_qc_report_public.bio",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_QC_REPORT);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_QC_REPORT);
    ASSERT_EQ(bundle.route.asset_kind, HALA_BIO_ASSET_QC_REPORT);
    ASSERT_TRUE(strcmp(bundle.route.route_id, "route.qc_report.formal_asset") == 0);
    ASSERT_EQ(bundle.route.promoted_object_kind, HALA_BIO_OBJECT_QC_REPORT);
    ASSERT_EQ(bundle.route.promoted_asset_kind, HALA_BIO_ASSET_QC_REPORT);
    ASSERT_EQ(bundle.route.commitment, HALA_BIO_COMMITMENT_PUBLIC_FREEZE);
    ASSERT_TRUE(bundle.route.formal_asset);
    ASSERT_FALSE(bundle.route.external_bridge_required);
    ASSERT_EQ(bundle.route.workflow_lane_count, 1);
    ASSERT_TRUE(strcmp(bundle.route.workflow_lanes[0], "quality_control_and_preprocessing") == 0);
    ASSERT_TRUE(bundle.qc_report_ready);
    ASSERT_TRUE(bundle.sample_metadata_directory == NULL);
    ASSERT_TRUE(bundle.index_repository == NULL);
    ASSERT_FALSE(bundle.variant_result_package_ready);
    ASSERT_EQ(bundle.qc_report.total_records, 2);
    ASSERT_TRUE(strcmp(bundle.qc_report.asset_id, report.asset_id) == 0);
    ASSERT_TRUE(strcmp(bundle.route.asset_id, report.asset_id) == 0);
    ASSERT_EQ(hala_bio_qc_report_compare(&report, &bundle.qc_report, &compare), HALA_OK);
    ASSERT_TRUE(compare.payload_equal);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            fixture->text,
            fixture_len,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://transcriptome_qc_report_public_reingest.bio",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_QC_REPORT);
    ASSERT_TRUE(bundle.qc_report_ready);
    ASSERT_EQ(bundle.diagnostic_count, 1);
    ASSERT_TRUE(strcmp(bundle.qc_report.asset_id, report.asset_id) == 0);
    ASSERT_EQ(hala_bio_qc_report_compare(&report, &bundle.qc_report, &compare), HALA_OK);
    ASSERT_TRUE(compare.payload_equal);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.qc.completed"));
    hala_bio_intake_bundle_clear(&bundle);
    PASS();
}

TEST(bio_index_repository_reads_public_fixture) {
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_fixture_by_name("sequence_index_repository_public");
    size_t fixture_len;
    hala_bio_index_repository_t* repository = hala_bio_index_repository_create(1);
    hala_bio_index_repository_t* repository_copy = hala_bio_index_repository_create(1);
    hala_bio_asset_digest_t digest = hala_bio_asset_digest_init();
    hala_bio_asset_compare_result_t compare = hala_bio_asset_compare_result_init();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    ASSERT_NOT_NULL(fixture);
    ASSERT_NOT_NULL(repository);
    ASSERT_NOT_NULL(repository_copy);
    fixture_len = strlen(fixture->text);
    ASSERT_EQ(fixture->format, HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO);
    ASSERT_EQ(
        hala_bio_detect_format_memory(fixture->text, fixture_len),
        HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO);
    ASSERT_EQ(
        hala_bio_index_repository_read_memory(
            repository,
            fixture->text,
            fixture_len,
            "memory://sequence_index_repository_public.bio"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_index_repository_read_memory(
            repository_copy,
            fixture->text,
            fixture_len,
            "memory://sequence_index_repository_public_copy.bio"),
        HALA_OK);
    ASSERT_TRUE(
        strcmp(
            repository->asset_id,
            "sequence_index_repository.raw_fasta_index_bridge_internal") == 0);
    ASSERT_TRUE(strcmp(repository->build_trace, "fasta-index-bridge-v1") == 0);
    ASSERT_EQ(repository->molecule, HALA_BIO_MOLECULE_DNA);
    ASSERT_EQ(repository->kmer_length, 5);
    ASSERT_EQ(repository->sequence_count, 2);
    ASSERT_EQ(repository->total_bases, 38);
    ASSERT_EQ(repository->total_kmers, 0U);
    ASSERT_EQ(repository->distinct_kmers, 0U);
    ASSERT_EQ(repository->bucket_count, 0);
    ASSERT_EQ(repository->hit_count, 0);
    ASSERT_TRUE(strcmp(hala_bio_index_repository_get_metadata(repository, "bridge_source_format"), "fasta_index") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_index_repository_get_metadata(repository, "bridge_scope"),
            "raw_fasta_index_to_sequence_index_repository") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_index_repository_get_metadata(repository, "largest_sequence_name"),
            "chrMock") == 0);
    ASSERT_TRUE(hala_bio_index_has_diagnostic(repository, "index.bridge.completed"));
    ASSERT_EQ(hala_bio_index_repository_digest(repository, &digest), HALA_OK);
    ASSERT_EQ(digest.asset_kind, HALA_BIO_ASSET_INDEX_REPOSITORY);
    ASSERT_EQ(digest.format, HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO);
    ASSERT_TRUE(digest.serialized_size > 0U);
    ASSERT_EQ(
        hala_bio_index_repository_compare(repository, repository_copy, &compare),
        HALA_OK);
    ASSERT_TRUE(compare.payload_equal);
    ASSERT_EQ(compare.difference_count, 0);
    ASSERT_TRUE(compare.asset_id_equal);
    ASSERT_TRUE(compare.asset_version_equal);
    ASSERT_TRUE(compare.left_digest_fnv1a64 == compare.right_digest_fnv1a64);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            fixture->text,
            fixture_len,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://sequence_index_repository_public.bio",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_INDEX_REPOSITORY);
    ASSERT_EQ(bundle.route.asset_kind, HALA_BIO_ASSET_INDEX_REPOSITORY);
    ASSERT_TRUE(bundle.route.formal_asset);
    ASSERT_FALSE(bundle.route.external_bridge_required);
    ASSERT_NOT_NULL(bundle.index_repository);
    ASSERT_TRUE(bundle.sample_metadata_directory == NULL);
    ASSERT_FALSE(bundle.qc_report_ready);
    ASSERT_FALSE(bundle.variant_result_package_ready);
    ASSERT_EQ(bundle.index_repository->bucket_count, 0);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.index.completed"));
    hala_bio_intake_bundle_clear(&bundle);
    hala_bio_index_repository_destroy(repository_copy);
    hala_bio_index_repository_destroy(repository);
    PASS();
}

TEST(bio_index_repository_round_trip_preserves_skipped_kmers_metadata) {
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_fixture_by_name("genome_reference_fasta");
    hala_bio_sequence_batch_t* batch = hala_bio_sequence_batch_create();
    hala_bio_index_repository_t* repository = hala_bio_index_repository_create(5);
    hala_bio_index_repository_t* round_trip = hala_bio_index_repository_create(1);
    hala_bio_asset_compare_result_t compare = hala_bio_asset_compare_result_init();
    char* serialized = NULL;
    size_t serialized_len = 0U;
    const char* skipped_kmers;

    ASSERT_NOT_NULL(fixture);
    ASSERT_NOT_NULL(batch);
    ASSERT_NOT_NULL(repository);
    ASSERT_NOT_NULL(round_trip);
    ASSERT_EQ(
        hala_bio_sequence_batch_set_asset(
            batch,
            "sequence_batch.genome_reference_fasta_public",
            "1.0.0-foundation-freeze",
            "memory://bio.genome_reference_fasta.fa"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_sequence_batch_read_memory(
            batch,
            fixture->text,
            strlen(fixture->text),
            fixture->format,
            "memory://bio.genome_reference_fasta.fa"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_index_repository_set_asset(
            repository,
            "sequence_index_repository.genome_reference_fasta_public",
            "1.0.0-foundation-freeze",
            batch->asset_id,
            batch->asset_version,
            "roundtrip-skipped-kmers"),
        HALA_OK);
    ASSERT_EQ(hala_bio_index_repository_build(repository, batch), HALA_OK);
    skipped_kmers = hala_bio_index_repository_get_metadata(repository, "skipped_kmers");
    ASSERT_NOT_NULL(skipped_kmers);
    ASSERT_TRUE(strcmp(skipped_kmers, "0") != 0);
    ASSERT_EQ(
        hala_bio_index_repository_write_memory(repository, &serialized, &serialized_len),
        HALA_OK);
    ASSERT_TRUE(serialized_len > 0U);
    ASSERT_EQ(
        hala_bio_index_repository_read_memory(
            round_trip,
            serialized,
            serialized_len,
            "memory://bio.index.roundtrip.bio"),
        HALA_OK);
    ASSERT_TRUE(
        strcmp(
            hala_bio_index_repository_get_metadata(round_trip, "skipped_kmers"),
            skipped_kmers) == 0);
    ASSERT_TRUE(strcmp(round_trip->build_trace, "roundtrip-skipped-kmers") == 0);
    ASSERT_EQ(round_trip->built_at_us, repository->built_at_us);
    ASSERT_EQ(
        hala_bio_index_repository_compare(repository, round_trip, &compare),
        HALA_OK);
    ASSERT_TRUE(compare.payload_equal);

    hala_free(serialized);
    hala_bio_index_repository_destroy(round_trip);
    hala_bio_index_repository_destroy(repository);
    hala_bio_sequence_batch_destroy(batch);
    PASS();
}

TEST(bio_variant_result_package_reads_public_fixture) {
    const hala_bio_acceptance_fixture_t* fixture = hala_bio_fixture_by_name("variant_result_package_public");
    size_t fixture_len;
    hala_bio_variant_result_package_t package_info = hala_bio_variant_result_package_init();
    hala_bio_variant_result_package_t package_copy = hala_bio_variant_result_package_init();
    hala_bio_asset_digest_t digest = hala_bio_asset_digest_init();
    hala_bio_asset_compare_result_t compare = hala_bio_asset_compare_result_init();
    hala_bio_intake_bundle_t bundle = hala_bio_intake_bundle_init();

    ASSERT_NOT_NULL(fixture);
    fixture_len = strlen(fixture->text);
    ASSERT_EQ(fixture->format, HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE);
    ASSERT_EQ(
        hala_bio_detect_format_memory(fixture->text, fixture_len),
        HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE);
    ASSERT_EQ(
        hala_bio_variant_result_package_read_memory(
            &package_info,
            fixture->text,
            fixture_len,
            "memory://variant_result_package_public.bio"),
        HALA_OK);
    ASSERT_EQ(
        hala_bio_variant_result_package_read_memory(
            &package_copy,
            fixture->text,
            fixture_len,
            "memory://variant_result_package_public_copy.bio"),
        HALA_OK);
    ASSERT_TRUE(
        strcmp(
            package_info.asset_id,
            "variant_result_package.raw_vcf_bridge_internal") == 0);
    ASSERT_EQ(package_info.source_format, HALA_BIO_FORMAT_VCF);
    ASSERT_TRUE(strcmp(package_info.package_name, "raw_vcf_bridge_internal") == 0);
    ASSERT_TRUE(strcmp(package_info.schema_version, "1.0.0-foundation-freeze") == 0);
    ASSERT_TRUE(strcmp(package_info.encoding_name, "vcf_text") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_variant_result_package_get_metadata(&package_info, "bridge_source_format"),
            "vcf") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_variant_result_package_get_metadata(&package_info, "bridge_scope"),
            "raw_vcf_to_variant_result_package") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_variant_result_package_get_metadata(&package_info, "vcf_version"),
            "VCFv4.3") == 0);
    ASSERT_TRUE(hala_bio_package_has_diagnostic(&package_info, "variant.bridge.completed"));
    ASSERT_EQ(hala_bio_variant_result_package_digest(&package_info, &digest), HALA_OK);
    ASSERT_EQ(digest.asset_kind, HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE);
    ASSERT_EQ(digest.format, HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE);
    ASSERT_TRUE(digest.serialized_size > 0U);
    ASSERT_EQ(
        hala_bio_variant_result_package_compare(
            &package_info,
            &package_copy,
            &compare),
        HALA_OK);
    ASSERT_TRUE(compare.payload_equal);
    ASSERT_EQ(compare.difference_count, 0);
    ASSERT_TRUE(compare.asset_id_equal);
    ASSERT_TRUE(compare.asset_version_equal);
    ASSERT_TRUE(compare.left_digest_fnv1a64 == compare.right_digest_fnv1a64);
    ASSERT_EQ(
        hala_bio_intake_bundle_ingest_memory(
            &bundle,
            fixture->text,
            fixture_len,
            HALA_BIO_FORMAT_UNKNOWN,
            "memory://variant_result_package_public.bio",
            5),
        HALA_OK);
    ASSERT_EQ(bundle.route.format, HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE);
    ASSERT_EQ(bundle.route.object_kind, HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);
    ASSERT_EQ(bundle.route.asset_kind, HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE);
    ASSERT_TRUE(bundle.route.formal_asset);
    ASSERT_FALSE(bundle.route.external_bridge_required);
    ASSERT_FALSE(bundle.qc_report_ready);
    ASSERT_TRUE(bundle.sample_metadata_directory == NULL);
    ASSERT_TRUE(bundle.index_repository == NULL);
    ASSERT_TRUE(bundle.variant_result_package_ready);
    ASSERT_TRUE(
        strcmp(
            bundle.variant_result_package.package_name,
            "raw_vcf_bridge_internal") == 0);
    ASSERT_TRUE(hala_bio_bundle_has_diagnostic(&bundle, "intake.variant.completed"));
    hala_bio_intake_bundle_clear(&bundle);
    PASS();
}

TEST(bio_foundation_capability_accessors_align_with_freeze_contract) {
    ASSERT_EQ(hala_bio_public_capability_count(), 12);
    ASSERT_TRUE(strcmp(hala_bio_public_capability_get(0), "detect_input_route") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_capability_get(11),
            "ingest_formal_workspace_assets") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_capability_find("build_sequence_index_repository"),
            "build_sequence_index_repository") == 0);
    ASSERT_TRUE(
        hala_bio_public_capability_find(
            "bridge_raw_vcf_bcf_into_variant_package") == NULL);
    ASSERT_TRUE(hala_bio_public_capability_get(12) == NULL);
    ASSERT_TRUE(hala_bio_public_capability_find(NULL) == NULL);

    ASSERT_EQ(hala_bio_internal_validation_capability_count(), 5);
    ASSERT_TRUE(
        strcmp(
            hala_bio_internal_validation_capability_get(0),
            "read_sam_bam_cram_headers") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_internal_validation_capability_get(4),
            "batch_effect_correction_planning") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_internal_validation_capability_find(
                "bridge_raw_fai_gzi_into_index_repository"),
            "bridge_raw_fai_gzi_into_index_repository") == 0);
    ASSERT_TRUE(
        hala_bio_internal_validation_capability_find("build_qc_report") == NULL);
    ASSERT_TRUE(hala_bio_internal_validation_capability_get(5) == NULL);
    ASSERT_TRUE(hala_bio_internal_validation_capability_find("") == NULL);
    PASS();
}

TEST(bio_foundation_input_route_contracts_freeze_intake_semantics) {
    const hala_bio_input_route_contract_t* fastq =
        hala_bio_input_route_contract_find(HALA_BIO_FORMAT_FASTQ);
    const hala_bio_input_route_contract_t* fasta_index =
        hala_bio_input_route_contract_find(HALA_BIO_FORMAT_FASTA_INDEX);
    const hala_bio_input_route_contract_t* variant_bridge =
        hala_bio_input_route_contract_find(HALA_BIO_FORMAT_VCF);
    const hala_bio_input_route_contract_t* variant_package =
        hala_bio_input_route_contract_find(HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE);

    ASSERT_EQ(hala_bio_input_route_contract_count(), 13);
    ASSERT_NOT_NULL(fastq);
    ASSERT_TRUE(strcmp(fastq->route_id, "route.fastq.sequence_batch") == 0);
    ASSERT_EQ(fastq->object_kind, HALA_BIO_OBJECT_SEQUENCE_BATCH);
    ASSERT_EQ(fastq->asset_kind, HALA_BIO_ASSET_SEQUENCE_BATCH);
    ASSERT_EQ(fastq->promoted_object_kind, HALA_BIO_OBJECT_SEQUENCE_BATCH);
    ASSERT_EQ(fastq->promoted_asset_kind, HALA_BIO_ASSET_SEQUENCE_BATCH);
    ASSERT_EQ(fastq->commitment, HALA_BIO_COMMITMENT_PUBLIC_FREEZE);
    ASSERT_EQ(fastq->read_level, HALA_BIO_SUPPORT_FORMAL_PUBLIC);
    ASSERT_EQ(fastq->write_level, HALA_BIO_SUPPORT_FORMAL_PUBLIC);
    ASSERT_TRUE(fastq->formal_asset);
    ASSERT_FALSE(fastq->external_bridge_required);
    ASSERT_EQ(fastq->workflow_lane_count, 3);
    ASSERT_TRUE(strcmp(fastq->workflow_lanes[0], "sequence_and_omics_data_ingress") == 0);
    ASSERT_TRUE(strcmp(fastq->workflow_lanes[2], "variation_and_expression_analysis") == 0);

    ASSERT_NOT_NULL(fasta_index);
    ASSERT_TRUE(strcmp(fasta_index->route_id, "route.fasta_index.raw_index_bridge") == 0);
    ASSERT_EQ(fasta_index->object_kind, HALA_BIO_OBJECT_RAW_INDEX);
    ASSERT_EQ(fasta_index->asset_kind, HALA_BIO_ASSET_INDEX_REPOSITORY);
    ASSERT_EQ(fasta_index->promoted_object_kind, HALA_BIO_OBJECT_INDEX_REPOSITORY);
    ASSERT_EQ(fasta_index->promoted_asset_kind, HALA_BIO_ASSET_INDEX_REPOSITORY);
    ASSERT_EQ(fasta_index->commitment, HALA_BIO_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_TRUE(fasta_index->external_bridge_required);
    ASSERT_TRUE(strcmp(fasta_index->diagnostic_tag, "input.bridge.index") == 0);
    ASSERT_NOT_NULL(strstr(fasta_index->diagnostic_message, "formal sequence index repository"));

    ASSERT_NOT_NULL(variant_bridge);
    ASSERT_EQ(variant_bridge->object_kind, HALA_BIO_OBJECT_RAW_VARIANT);
    ASSERT_EQ(variant_bridge->promoted_object_kind, HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);
    ASSERT_EQ(variant_bridge->promoted_asset_kind, HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE);
    ASSERT_TRUE(strcmp(variant_bridge->diagnostic_tag, "input.bridge.variant") == 0);
    ASSERT_EQ(variant_bridge->workflow_lane_count, 1);
    ASSERT_TRUE(strcmp(variant_bridge->workflow_lanes[0], "variation_and_expression_analysis") == 0);

    ASSERT_NOT_NULL(variant_package);
    ASSERT_EQ(variant_package->object_kind, HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);
    ASSERT_EQ(variant_package->promoted_object_kind, HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);
    ASSERT_TRUE(variant_package->formal_asset);
    ASSERT_FALSE(variant_package->external_bridge_required);
    ASSERT_TRUE(hala_bio_input_route_contract_find(HALA_BIO_FORMAT_UNKNOWN) == NULL);
    ASSERT_TRUE(hala_bio_input_route_contract_get(13) == NULL);
    PASS();
}

TEST(bio_foundation_external_bridge_contracts_are_queryable) {
    const hala_bio_external_bridge_t* alignment_bridge = hala_bio_external_bridge_get(0);
    const hala_bio_external_bridge_t* index_bridge =
        hala_bio_external_bridge_find("index_bridge_fai_gzi");

    ASSERT_EQ(hala_bio_external_bridge_count(), 3);
    ASSERT_NOT_NULL(alignment_bridge);
    ASSERT_TRUE(strcmp(alignment_bridge->bridge_id, "alignment_bridge_sam_bam_cram") == 0);
    ASSERT_TRUE(strcmp(alignment_bridge->upstream, "SAM/BAM/CRAM alignment inputs") == 0);
    ASSERT_TRUE(
        strcmp(
            alignment_bridge->scope,
            "header-level intake and metadata routing only") == 0);
    ASSERT_EQ(
        alignment_bridge->commitment,
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_TRUE(
        strcmp(
            hala_bio_commitment_level_name(alignment_bridge->commitment),
            "internal_validation") == 0);
    ASSERT_NOT_NULL(strstr(alignment_bridge->replacement_plan, "anchor extension chain"));
    ASSERT_NOT_NULL(strstr(alignment_bridge->exit_condition, "benchmark traces"));

    ASSERT_NOT_NULL(index_bridge);
    ASSERT_TRUE(strcmp(index_bridge->bridge_id, "index_bridge_fai_gzi") == 0);
    ASSERT_NOT_NULL(strstr(index_bridge->scope, "sequence_index_repository"));
    ASSERT_NOT_NULL(strstr(index_bridge->replacement_plan, "self-owned k-mer"));
    ASSERT_NOT_NULL(strstr(index_bridge->exit_condition, "round-trips"));
    ASSERT_TRUE(hala_bio_external_bridge_get(3) == NULL);
    ASSERT_TRUE(hala_bio_external_bridge_find("missing_bridge") == NULL);
    ASSERT_TRUE(hala_bio_external_bridge_find(NULL) == NULL);
    PASS();
}

TEST(bio_foundation_promotion_rules_are_queryable) {
    const hala_bio_promotion_rule_t* kmer_rule =
        hala_bio_promotion_rule_find("kmer_fast_index");
    const hala_bio_promotion_rule_t* variant_rule =
        hala_bio_promotion_rule_find("variant_package_generation");

    ASSERT_EQ(hala_bio_promotion_rule_count(), 3);
    ASSERT_NOT_NULL(kmer_rule);
    ASSERT_TRUE(strcmp(kmer_rule->capability_id, "kmer_fast_index") == 0);
    ASSERT_EQ(
        kmer_rule->current_commitment,
        HALA_BIO_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_EQ(
        kmer_rule->target_commitment,
        HALA_BIO_COMMITMENT_PUBLIC_FREEZE);
    ASSERT_TRUE(strcmp(kmer_rule->target_stage, "first_usable_capabilities") == 0);
    ASSERT_NOT_NULL(strstr(kmer_rule->condition, "traceable metadata"));
    ASSERT_TRUE(
        strcmp(
            hala_bio_commitment_level_name(kmer_rule->target_commitment),
            "public_freeze") == 0);

    ASSERT_NOT_NULL(variant_rule);
    ASSERT_EQ(
        variant_rule->target_commitment,
        HALA_BIO_COMMITMENT_MAINLINE_READY);
    ASSERT_TRUE(strcmp(variant_rule->target_stage, "performance_closure") == 0);
    ASSERT_NOT_NULL(strstr(variant_rule->condition, "shared benchmark thresholds"));
    ASSERT_TRUE(
        strcmp(
            hala_bio_commitment_level_name(variant_rule->target_commitment),
            "mainline_ready") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_commitment_level_name(HALA_BIO_COMMITMENT_UNKNOWN),
            "unknown") == 0);
    ASSERT_TRUE(hala_bio_promotion_rule_get(3) == NULL);
    ASSERT_TRUE(hala_bio_promotion_rule_find("missing_capability") == NULL);
    ASSERT_TRUE(hala_bio_promotion_rule_find("") == NULL);
    PASS();
}

TEST(bio_foundation_stage_deliverables_are_queryable) {
    const hala_bio_stage_deliverable_t* functional = hala_bio_stage_deliverable_get(0);
    const hala_bio_stage_deliverable_t* template =
        hala_bio_stage_deliverable_find("deliverable.templates.workspace");

    ASSERT_EQ(hala_bio_stage_deliverable_count(), 7);
    ASSERT_NOT_NULL(functional);
    ASSERT_TRUE(strcmp(functional->deliverable_id, "deliverable.functional.surface") == 0);
    ASSERT_TRUE(strcmp(functional->category, "functional") == 0);
    ASSERT_TRUE(
        strcmp(
            functional->asset_path,
            "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json") == 0);
    ASSERT_TRUE(strcmp(functional->stage, "foundation_freeze") == 0);
    ASSERT_EQ(functional->commitment, HALA_BIO_COMMITMENT_PUBLIC_FREEZE);
    ASSERT_EQ(functional->audience_count, 2);
    ASSERT_TRUE(strcmp(functional->audience[0], "bioinformatics_algorithm_engineer") == 0);
    ASSERT_TRUE(strcmp(functional->audience[1], "omics_data_researcher") == 0);

    ASSERT_NOT_NULL(template);
    ASSERT_TRUE(strcmp(template->category, "template") == 0);
    ASSERT_TRUE(
        strcmp(
            template->asset_path,
            "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json") == 0);
    ASSERT_EQ(template->audience_count, 2);
    ASSERT_TRUE(strcmp(template->audience[0], "omics_data_researcher") == 0);
    ASSERT_TRUE(strcmp(template->audience[1], "platform_engineer") == 0);
    ASSERT_TRUE(hala_bio_stage_deliverable_get(7) == NULL);
    ASSERT_TRUE(hala_bio_stage_deliverable_find("missing.deliverable") == NULL);
    ASSERT_TRUE(hala_bio_stage_deliverable_find(NULL) == NULL);
    PASS();
}

TEST(bio_foundation_shared_foundation_alignment_is_queryable) {
    const hala_bio_alignment_entry_t* runtime =
        hala_bio_shared_foundation_alignment_get(0);
    const hala_bio_alignment_entry_t* gpu =
        hala_bio_shared_foundation_alignment_find(
            "GPU \u540e\u7aef\u4e0e\u8bbe\u5907\u62bd\u8c61");

    ASSERT_EQ(hala_bio_shared_foundation_alignment_count(), 8);
    ASSERT_NOT_NULL(runtime);
    ASSERT_TRUE(
        strcmp(
            runtime->key,
            "\u7edf\u4e00\u8fd0\u884c\u65f6\u4e0e\u9519\u8bef\u6a21\u578b") == 0);
    ASSERT_NOT_NULL(strstr(runtime->value, "hala_runtime"));

    ASSERT_NOT_NULL(gpu);
    ASSERT_NOT_NULL(strstr(gpu->value, "low-spec fallback"));
    ASSERT_TRUE(hala_bio_shared_foundation_alignment_get(8) == NULL);
    ASSERT_TRUE(hala_bio_shared_foundation_alignment_find("missing_alignment") == NULL);
    ASSERT_TRUE(hala_bio_shared_foundation_alignment_find(NULL) == NULL);
    PASS();
}

TEST(bio_public_workspace_entry_stays_on_public_contract) {
    char* serialized = NULL;
    size_t serialized_len = 0U;

    ASSERT_EQ(
        hala_bio_sequence_public_workspace_entry_write_memory(&serialized, &serialized_len),
        HALA_OK);
    ASSERT_NOT_NULL(serialized);
    ASSERT_TRUE(serialized_len > 0U);
    ASSERT_NOT_NULL(strstr(serialized, "\"entry_id\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"packet_id\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"public_sample_ids\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"acceptance_sample_ids\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"formal_output_inventory\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"integration_targets\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"asset_path\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"genome_reference_fasta_public\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"transcriptome_reads_fastq_public\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"protein_reference_fasta_public\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"public_sample_id\": \"sequence_index_repository_public\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"object_kind\": \"sequence_index_repository\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"public_sample_id\": \"variant_result_package_public\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"object_kind\": \"variant_result_package\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"public_sample_id\": \"transcriptome_qc_report_public\""));
    ASSERT_EQ(hala_bio_count_substring(serialized, "\"public_sample_id\":"), 16);
    ASSERT_EQ(hala_bio_count_substring(serialized, "\"workspace_path\":"), 16);
    ASSERT_EQ(
        hala_bio_count_substring(
            serialized,
            "\"archive_asset_path\": \"src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json\""),
        16);
    ASSERT_EQ(
        hala_bio_count_substring(
            serialized,
            "\"workspace_path\": \"project://bio_sequence_foundation/"),
        5);
    ASSERT_NOT_NULL(
        strstr(
            serialized,
            "\"workspace_path\": \"project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public\""));
    ASSERT_TRUE(strstr(serialized, "raw_sam_alignment_bridge_internal") == NULL);
    ASSERT_TRUE(strstr(serialized, "raw_vcf_bridge_internal") == NULL);
    hala_free(serialized);
    PASS();
}

TEST(bio_public_delivery_coverage_stays_on_public_contract) {
    char* serialized = NULL;
    size_t serialized_len = 0U;

    ASSERT_EQ(
        hala_bio_sequence_public_delivery_coverage_write_memory(NULL, &serialized_len),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_bio_sequence_public_delivery_coverage_write_memory(&serialized, NULL),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_bio_sequence_public_delivery_coverage_write_memory(&serialized, &serialized_len),
        HALA_OK);
    ASSERT_NOT_NULL(serialized);
    ASSERT_TRUE(serialized_len > 0U);
    ASSERT_NOT_NULL(strstr(serialized, "\"functional\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"performance\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"diagnostic\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"documentation\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"template\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"asset_archive\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"public_sample\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"public_capabilities\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"internal_validation_capabilities\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"deliverable.public_samples\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"detect_input_route\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"ingest_formal_workspace_assets\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"read_sam_bam_cram_headers\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"batch_effect_correction_planning\""));
    ASSERT_EQ(hala_bio_count_substring(serialized, "\"deliverable."), 7);
    ASSERT_TRUE(strstr(serialized, "\"internal_validation_only_capabilities\"") == NULL);
    ASSERT_TRUE(strstr(serialized, "\"promotion_ready\"") == NULL);
    hala_free(serialized);
    PASS();
}

TEST(bio_public_freeze_readiness_report_stays_on_public_contract) {
    char* serialized = NULL;
    size_t serialized_len = 0U;

    ASSERT_EQ(
        hala_bio_sequence_public_freeze_readiness_report_write_memory(NULL, &serialized_len),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_bio_sequence_public_freeze_readiness_report_write_memory(&serialized, NULL),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_bio_sequence_public_freeze_readiness_report_write_memory(
            &serialized,
            &serialized_len),
        HALA_OK);
    ASSERT_NOT_NULL(serialized);
    ASSERT_TRUE(serialized_len > 0U);
    ASSERT_NOT_NULL(strstr(serialized, "\"packet_id\": \"P25-BIO-SEQUENCE-FOUNDATION-001\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"stage\": \"foundation_freeze\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"status\": \"ready\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"public_capability_count\": 12"));
    ASSERT_NOT_NULL(strstr(serialized, "\"internal_validation_capability_count\": 5"));
    ASSERT_NOT_NULL(strstr(serialized, "\"promotion_rule_count\": 3"));
    ASSERT_NOT_NULL(strstr(serialized, "\"integration_target_count\": 6"));
    ASSERT_NOT_NULL(strstr(serialized, "\"gate_statuses\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"promotion_rules_documented\": true"));
    ASSERT_NOT_NULL(strstr(serialized, "\"public_sample_manifest_declared\": true"));
    ASSERT_NOT_NULL(strstr(serialized, "\"blocking_items\""));
    ASSERT_NOT_NULL(strstr(serialized, "\"promotion_ready\": true"));
    ASSERT_EQ(hala_bio_count_substring(serialized, "\"_coverage_ratio\": 1.0"), 11);
    ASSERT_TRUE(strstr(serialized, "raw_sam_alignment_bridge_internal") == NULL);
    ASSERT_TRUE(strstr(serialized, "\"public_capabilities\": [") == NULL);
    hala_free(serialized);
    PASS();
}

TEST(bio_public_json_file_writers_match_memory_contracts) {
    ASSERT_TRUE(
        hala_bio_public_json_file_writer_matches_memory(
            "hala_bio_public_delivery_coverage_test.json",
            hala_bio_sequence_public_delivery_coverage_write_memory,
            hala_bio_sequence_public_delivery_coverage_write_file,
            "\"deliverable.public_samples\""));
    ASSERT_TRUE(
        hala_bio_public_json_file_writer_matches_memory(
            "hala_bio_public_freeze_readiness_report_test.json",
            hala_bio_sequence_public_freeze_readiness_report_write_memory,
            hala_bio_sequence_public_freeze_readiness_report_write_file,
            "\"promotion_ready\": true"));
    ASSERT_TRUE(
        hala_bio_public_json_file_writer_matches_memory(
            "hala_bio_public_workspace_entry_test.json",
            hala_bio_sequence_public_workspace_entry_write_memory,
            hala_bio_sequence_public_workspace_entry_write_file,
            "\"formal_output_inventory\""));
    PASS();
}

TEST(bio_public_delivery_coverage_accessors_align_with_public_contract) {
    const hala_bio_public_delivery_coverage_t* coverage = hala_bio_public_delivery_coverage();

    ASSERT_NOT_NULL(coverage);
    ASSERT_EQ(coverage->functional_count, 1);
    ASSERT_TRUE(strcmp(coverage->functional[0], "deliverable.functional.surface") == 0);
    ASSERT_EQ(coverage->performance_count, 1);
    ASSERT_TRUE(strcmp(coverage->performance[0], "deliverable.performance.gates") == 0);
    ASSERT_EQ(coverage->diagnostic_count, 1);
    ASSERT_TRUE(strcmp(coverage->diagnostic[0], "deliverable.diagnostic.bridge_plan") == 0);
    ASSERT_EQ(coverage->documentation_count, 1);
    ASSERT_TRUE(strcmp(coverage->documentation[0], "deliverable.documentation.freeze_contract") == 0);
    ASSERT_EQ(coverage->template_item_count, 1);
    ASSERT_TRUE(strcmp(coverage->template_items[0], "deliverable.templates.workspace") == 0);
    ASSERT_EQ(coverage->asset_archive_count, 1);
    ASSERT_TRUE(strcmp(coverage->asset_archive[0], "deliverable.asset_archive.formal_outputs") == 0);
    ASSERT_EQ(coverage->public_sample_count, 1);
    ASSERT_TRUE(strcmp(coverage->public_sample[0], "deliverable.public_samples") == 0);
    ASSERT_EQ(coverage->public_capability_count, hala_bio_public_capability_count());
    ASSERT_TRUE(strcmp(coverage->public_capabilities[0], "detect_input_route") == 0);
    ASSERT_TRUE(
        strcmp(
            coverage->public_capabilities[coverage->public_capability_count - 1],
            "ingest_formal_workspace_assets") == 0);
    ASSERT_EQ(
        coverage->internal_validation_capability_count,
        hala_bio_internal_validation_capability_count());
    ASSERT_TRUE(
        strcmp(
            coverage->internal_validation_capabilities[0],
            "read_sam_bam_cram_headers") == 0);
    ASSERT_TRUE(
        strcmp(
            coverage->internal_validation_capabilities
                [coverage->internal_validation_capability_count - 1],
            "batch_effect_correction_planning") == 0);
    PASS();
}

TEST(bio_public_freeze_readiness_accessors_align_with_public_contract) {
    const hala_bio_public_freeze_readiness_report_t* report =
        hala_bio_public_freeze_readiness_report();
    const hala_bio_public_freeze_gate_status_t* documented =
        hala_bio_public_freeze_gate_status_find("promotion_rules_documented");
    const hala_bio_public_freeze_gate_status_t* missing_manifest =
        hala_bio_public_freeze_gate_status_find("public_sample_manifest_declared");

    ASSERT_NOT_NULL(report);
    ASSERT_TRUE(strcmp(report->packet_id, "P25-BIO-SEQUENCE-FOUNDATION-001") == 0);
    ASSERT_TRUE(strcmp(report->stage, "foundation_freeze") == 0);
    ASSERT_TRUE(strcmp(report->status, "ready") == 0);
    ASSERT_EQ(report->public_capability_count, 12);
    ASSERT_EQ(report->stage_deliverable_count, hala_bio_stage_deliverable_count());
    ASSERT_EQ(
        report->shared_foundation_alignment_count,
        hala_bio_shared_foundation_alignment_count());
    ASSERT_EQ(report->integration_target_count, 6);
    ASSERT_EQ(report->gate_status_count, hala_bio_public_freeze_gate_status_count());
    ASSERT_EQ(report->blocking_item_count, hala_bio_public_freeze_blocking_item_count());
    ASSERT_EQ(hala_bio_public_freeze_gate_status_count(), 14);
    ASSERT_NOT_NULL(documented);
    ASSERT_TRUE(documented->passed);
    ASSERT_NOT_NULL(missing_manifest);
    ASSERT_TRUE(missing_manifest->passed);
    ASSERT_EQ(report->public_sample_count, 8);
    ASSERT_EQ(hala_bio_public_freeze_blocking_item_count(), 0);
    ASSERT_TRUE(report->blocking_items == NULL);
    ASSERT_TRUE(hala_bio_public_freeze_blocking_item_get(0) == NULL);
    ASSERT_TRUE(
        hala_bio_public_freeze_blocking_item_find("public_sample_manifest_declared") == NULL);
    ASSERT_TRUE(hala_bio_public_freeze_gate_status_get(14) == NULL);
    ASSERT_TRUE(hala_bio_public_freeze_gate_status_find("") == NULL);
    ASSERT_TRUE(hala_bio_public_freeze_blocking_item_find("missing_blocker") == NULL);
    ASSERT_TRUE(report->promotion_ready);
    PASS();
}

TEST(bio_public_workspace_entry_accessors_align_with_public_contract) {
    const hala_bio_public_workspace_entry_t* entry = hala_bio_public_workspace_entry();
    const hala_bio_public_formal_output_t* first_formal_output = hala_bio_public_formal_output_get(0);
    const hala_bio_public_formal_output_t* last_formal_output =
        hala_bio_public_formal_output_get(hala_bio_public_formal_output_count() - 1);

    ASSERT_NOT_NULL(entry);
    ASSERT_TRUE(strcmp(entry->entry_id, "workspace_entry.bio_sequence_foundation") == 0);
    ASSERT_TRUE(strcmp(entry->packet_id, "P25-BIO-SEQUENCE-FOUNDATION-001") == 0);
    ASSERT_TRUE(
        strcmp(
            entry->asset_path,
            "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json") == 0);
    ASSERT_NOT_NULL(entry->public_sample_ids);
    ASSERT_EQ(entry->public_sample_id_count, hala_bio_public_sample_id_count());
    ASSERT_TRUE(strcmp(entry->public_sample_ids[0], hala_bio_public_sample_id_get(0)) == 0);
    ASSERT_TRUE(
        strcmp(
            entry->public_sample_ids[entry->public_sample_id_count - 1],
            hala_bio_public_sample_id_get(hala_bio_public_sample_id_count() - 1)) == 0);
    ASSERT_NOT_NULL(entry->acceptance_sample_ids);
    ASSERT_EQ(entry->acceptance_sample_id_count, hala_bio_acceptance_sample_id_count());
    ASSERT_TRUE(strcmp(entry->acceptance_sample_ids[0], hala_bio_acceptance_sample_id_get(0)) == 0);
    ASSERT_TRUE(
        strcmp(
            entry->acceptance_sample_ids[entry->acceptance_sample_id_count - 1],
            hala_bio_acceptance_sample_id_get(hala_bio_acceptance_sample_id_count() - 1)) == 0);
    ASSERT_NOT_NULL(entry->formal_output_inventory);
    ASSERT_EQ(entry->formal_output_inventory_count, hala_bio_public_formal_output_count());
    ASSERT_NOT_NULL(first_formal_output);
    ASSERT_NOT_NULL(last_formal_output);
    ASSERT_TRUE(
        strcmp(
            entry->formal_output_inventory[0].public_sample_id,
            first_formal_output->public_sample_id) == 0);
    ASSERT_TRUE(
        strcmp(
            entry->formal_output_inventory[0].display_name,
            first_formal_output->display_name) == 0);
    ASSERT_TRUE(
        strcmp(
            entry->formal_output_inventory[0].workspace_path,
            first_formal_output->workspace_path) == 0);
    ASSERT_TRUE(
        strcmp(
            entry->formal_output_inventory[entry->formal_output_inventory_count - 1].public_sample_id,
            last_formal_output->public_sample_id) == 0);
    ASSERT_TRUE(
        strcmp(
            entry->formal_output_inventory[entry->formal_output_inventory_count - 1].display_name,
            last_formal_output->display_name) == 0);
    ASSERT_TRUE(
        strcmp(
            first_formal_output->workspace_path,
            "project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public") == 0);
    ASSERT_TRUE(
        strcmp(
            last_formal_output->workspace_path,
            "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public") == 0);
    ASSERT_NOT_NULL(entry->integration_targets);
    ASSERT_EQ(entry->integration_target_count, hala_bio_public_workspace_integration_target_count());
    ASSERT_TRUE(
        strcmp(
            entry->integration_targets[0],
            hala_bio_public_workspace_integration_target_get(0)) == 0);
    ASSERT_TRUE(
        strcmp(
            entry->integration_targets[entry->integration_target_count - 1],
            hala_bio_public_workspace_integration_target_get(
                hala_bio_public_workspace_integration_target_count() - 1)) == 0);
    ASSERT_TRUE(strcmp(hala_bio_public_workspace_entry_id(), entry->entry_id) == 0);
    ASSERT_TRUE(strcmp(hala_bio_public_workspace_packet_id(), entry->packet_id) == 0);
    ASSERT_TRUE(strcmp(hala_bio_public_workspace_asset_path(), entry->asset_path) == 0);
    PASS();
}

TEST(bio_public_workspace_entry_scoped_helpers_align_with_embedded_lists) {
    const hala_bio_public_workspace_entry_t* entry = hala_bio_public_workspace_entry();
    const hala_bio_public_formal_output_t* genome_metadata;
    const hala_bio_public_formal_output_t* qc_report;
    const hala_bio_public_formal_output_t* variant_package;

    ASSERT_NOT_NULL(entry);
    ASSERT_EQ(
        hala_bio_public_workspace_entry_public_sample_id_count(entry),
        entry->public_sample_id_count);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_workspace_entry_public_sample_id_get(entry, 0),
            entry->public_sample_ids[0]) == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_workspace_entry_public_sample_id_find(
                entry,
                "protein_reference_fasta_public"),
            "protein_reference_fasta_public") == 0);
    ASSERT_TRUE(hala_bio_public_workspace_entry_public_sample_id_get(entry, -1) == NULL);
    ASSERT_TRUE(hala_bio_public_workspace_entry_public_sample_id_find(entry, "missing_sample") == NULL);
    ASSERT_EQ(hala_bio_public_workspace_entry_public_sample_id_count(NULL), 0);
    ASSERT_TRUE(hala_bio_public_workspace_entry_public_sample_id_get(NULL, 0) == NULL);
    ASSERT_TRUE(hala_bio_public_workspace_entry_public_sample_id_find(NULL, "sample") == NULL);

    ASSERT_EQ(
        hala_bio_public_workspace_entry_acceptance_sample_id_count(entry),
        entry->acceptance_sample_id_count);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_workspace_entry_acceptance_sample_id_get(entry, 0),
            entry->acceptance_sample_ids[0]) == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_workspace_entry_acceptance_sample_id_find(
                entry,
                "protein_metadata_directory_public"),
            "protein_metadata_directory_public") == 0);
    ASSERT_TRUE(hala_bio_public_workspace_entry_acceptance_sample_id_get(entry, -1) == NULL);
    ASSERT_TRUE(
        hala_bio_public_workspace_entry_acceptance_sample_id_find(entry, "missing_acceptance") == NULL);
    ASSERT_EQ(hala_bio_public_workspace_entry_acceptance_sample_id_count(NULL), 0);
    ASSERT_TRUE(hala_bio_public_workspace_entry_acceptance_sample_id_get(NULL, 0) == NULL);
    ASSERT_TRUE(hala_bio_public_workspace_entry_acceptance_sample_id_find(NULL, "sample") == NULL);

    ASSERT_EQ(
        hala_bio_public_workspace_entry_formal_output_count(entry),
        entry->formal_output_inventory_count);
    ASSERT_TRUE(
        hala_bio_public_workspace_entry_formal_output_get(entry, 0) ==
        &entry->formal_output_inventory[0]);
    genome_metadata = hala_bio_public_workspace_entry_formal_output_find(
        entry,
        "genome_reference_fasta_public",
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_NOT_NULL(genome_metadata);
    ASSERT_TRUE(
        strcmp(
            genome_metadata->workspace_path,
            "project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public") == 0);
    qc_report = hala_bio_public_workspace_entry_formal_output_find(
        entry,
        "transcriptome_qc_report_public",
        HALA_BIO_OBJECT_QC_REPORT);
    ASSERT_NOT_NULL(qc_report);
    ASSERT_TRUE(strcmp(qc_report->display_name, "Transcriptome QC Report") == 0);
    ASSERT_TRUE(
        strcmp(
            qc_report->workspace_path,
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public") == 0);
    variant_package = hala_bio_public_workspace_entry_formal_output_find(
        entry,
        "variant_result_package_public",
        HALA_BIO_OBJECT_UNKNOWN);
    ASSERT_NOT_NULL(variant_package);
    ASSERT_EQ(variant_package->object_kind, HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);
    ASSERT_TRUE(
        strcmp(
            variant_package->workspace_path,
            "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public") == 0);
    ASSERT_TRUE(hala_bio_public_workspace_entry_formal_output_get(entry, -1) == NULL);
    ASSERT_TRUE(
        hala_bio_public_workspace_entry_formal_output_find(
            entry,
            "transcriptome_qc_report_public",
            HALA_BIO_OBJECT_SEQUENCE_BATCH) == NULL);
    ASSERT_TRUE(
        hala_bio_public_workspace_entry_formal_output_find(
            NULL,
            "transcriptome_qc_report_public",
            HALA_BIO_OBJECT_QC_REPORT) == NULL);
    ASSERT_EQ(hala_bio_public_workspace_entry_formal_output_count(NULL), 0);

    ASSERT_EQ(
        hala_bio_public_workspace_entry_integration_target_count(entry),
        entry->integration_target_count);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_workspace_entry_integration_target_get(entry, 0),
            entry->integration_targets[0]) == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_workspace_entry_integration_target_find(entry, "reporting"),
            "reporting") == 0);
    ASSERT_TRUE(hala_bio_public_workspace_entry_integration_target_get(entry, -1) == NULL);
    ASSERT_TRUE(
        hala_bio_public_workspace_entry_integration_target_find(entry, "missing_target") == NULL);
    ASSERT_EQ(hala_bio_public_workspace_entry_integration_target_count(NULL), 0);
    ASSERT_TRUE(hala_bio_public_workspace_entry_integration_target_get(NULL, 0) == NULL);
    ASSERT_TRUE(hala_bio_public_workspace_entry_integration_target_find(NULL, "reporting") == NULL);
    PASS();
}

TEST(bio_public_formal_output_lookup_supports_precise_workspace_queries) {
    const hala_bio_public_formal_output_t* first_item = hala_bio_public_formal_output_get(0);
    const hala_bio_public_formal_output_t* report =
        hala_bio_public_formal_output_find(
            "transcriptome_qc_report_public",
            HALA_BIO_OBJECT_UNKNOWN);
    const hala_bio_public_formal_output_t* index_repository =
        hala_bio_public_formal_output_find(
            "genome_reads_fastq_public",
            HALA_BIO_OBJECT_INDEX_REPOSITORY);
    const hala_bio_public_formal_output_t* variant_package =
        hala_bio_public_formal_output_find(
            "variant_result_package_public",
            HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);

    ASSERT_EQ(hala_bio_public_formal_output_count(), 16);
    ASSERT_NOT_NULL(first_item);
    ASSERT_TRUE(strcmp(first_item->public_sample_id, "genome_reference_fasta_public") == 0);
    ASSERT_TRUE(
        strcmp(
            first_item->workspace_path,
            "project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public") == 0);
    ASSERT_NOT_NULL(report);
    ASSERT_TRUE(strcmp(report->display_name, "Transcriptome QC Report") == 0);
    ASSERT_EQ(report->object_kind, HALA_BIO_OBJECT_QC_REPORT);
    ASSERT_TRUE(strcmp(report->template_id, "template.qc_report.core") == 0);
    ASSERT_EQ(report->workflow_count, 2);
    ASSERT_EQ(report->integration_target_count, 3);
    ASSERT_EQ(report->archive_scope_count, 4);
    ASSERT_TRUE(strcmp(report->archive_scope[0], "view") == 0);
    ASSERT_TRUE(strcmp(report->archive_asset_path, "src/hala/bioinformatics/assets/bio_sequence_formal_asset_archive.json") == 0);
    ASSERT_TRUE(
        strcmp(
            report->workspace_path,
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public") == 0);
    ASSERT_NOT_NULL(index_repository);
    ASSERT_EQ(index_repository->object_kind, HALA_BIO_OBJECT_INDEX_REPOSITORY);
    ASSERT_TRUE(strcmp(index_repository->template_id, "template.sequence_index_repository.core") == 0);
    ASSERT_TRUE(strcmp(index_repository->integration_targets[0], "scheduler") == 0);
    ASSERT_TRUE(
        strcmp(
            index_repository->workspace_path,
            "project://bio_sequence_foundation/genome_variant_analysis/genome_reads_fastq_public") == 0);
    ASSERT_NOT_NULL(variant_package);
    ASSERT_EQ(variant_package->workflow_count, 1);
    ASSERT_TRUE(strcmp(variant_package->workflow_ids[0], "variation_and_expression_analysis") == 0);
    ASSERT_TRUE(
        strcmp(
            variant_package->workspace_path,
            "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public") == 0);
    ASSERT_TRUE(hala_bio_public_formal_output_find("genome_reads_fastq_public", HALA_BIO_OBJECT_RAW_ALIGNMENT) == NULL);
    ASSERT_TRUE(hala_bio_public_formal_output_find("missing_public_sample", HALA_BIO_OBJECT_UNKNOWN) == NULL);
    ASSERT_TRUE(hala_bio_public_formal_output_get(16) == NULL);
    PASS();
}

TEST(bio_public_formal_output_sample_helpers_freeze_public_output_cases) {
    const char* first_sample_id = hala_bio_public_formal_output_sample_id_get(0);
    const hala_bio_public_formal_output_sample_t* protein_metadata =
        hala_bio_public_formal_output_sample_find("protein_metadata_directory_public");
    const hala_bio_public_formal_output_sample_t* transcriptome_report =
        hala_bio_public_formal_output_sample_find("transcriptome_qc_report_public");
    const hala_bio_public_formal_output_sample_t* sequence_index =
        hala_bio_public_formal_output_sample_find("sequence_index_repository_public");
    const hala_bio_public_formal_output_sample_t* variant_package =
        hala_bio_public_formal_output_sample_find("variant_result_package_public");
    const hala_bio_public_formal_output_t* protein_metadata_record =
        hala_bio_public_formal_output_find(
            "protein_metadata_directory_public",
            HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY);
    const hala_bio_public_formal_output_t* transcriptome_report_record =
        hala_bio_public_formal_output_find(
            "transcriptome_qc_report_public",
            HALA_BIO_OBJECT_QC_REPORT);
    const hala_bio_public_formal_output_t* sequence_index_record =
        hala_bio_public_formal_output_find(
            "sequence_index_repository_public",
            HALA_BIO_OBJECT_INDEX_REPOSITORY);
    const hala_bio_public_formal_output_t* variant_package_record =
        hala_bio_public_formal_output_find(
            "variant_result_package_public",
            HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);

    ASSERT_EQ(hala_bio_public_formal_output_sample_count(), 4);
    ASSERT_EQ(
        hala_bio_public_formal_output_sample_id_count(),
        hala_bio_public_formal_output_sample_count());
    ASSERT_NOT_NULL(first_sample_id);
    ASSERT_TRUE(strcmp(first_sample_id, "protein_metadata_directory_public") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_formal_output_sample_id_get(1),
            "transcriptome_qc_report_public") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_formal_output_sample_id_get(2),
            "sequence_index_repository_public") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_formal_output_sample_id_get(3),
            "variant_result_package_public") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_formal_output_sample_id_find("sequence_index_repository_public"),
            "sequence_index_repository_public") == 0);
    ASSERT_TRUE(hala_bio_public_formal_output_sample_id_find("missing_public_output") == NULL);
    ASSERT_TRUE(hala_bio_public_formal_output_sample_id_find(NULL) == NULL);
    ASSERT_TRUE(hala_bio_public_formal_output_sample_id_get(-1) == NULL);
    ASSERT_TRUE(hala_bio_public_formal_output_sample_id_get(4) == NULL);

    ASSERT_NOT_NULL(protein_metadata);
    ASSERT_NOT_NULL(transcriptome_report);
    ASSERT_NOT_NULL(sequence_index);
    ASSERT_NOT_NULL(variant_package);
    ASSERT_NOT_NULL(protein_metadata_record);
    ASSERT_NOT_NULL(transcriptome_report_record);
    ASSERT_NOT_NULL(sequence_index_record);
    ASSERT_NOT_NULL(variant_package_record);
    ASSERT_TRUE(hala_bio_public_formal_output_sample_get(4) == NULL);
    ASSERT_TRUE(hala_bio_public_formal_output_sample_find("missing_public_output") == NULL);
    ASSERT_TRUE(hala_bio_public_formal_output_sample_find(NULL) == NULL);

    ASSERT_TRUE(strcmp(protein_metadata->title, "Protein Sample Metadata Directory") == 0);
    ASSERT_EQ(protein_metadata->format, HALA_BIO_FORMAT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(protein_metadata->molecule, HALA_BIO_MOLECULE_PROTEIN);
    ASSERT_EQ(
        protein_metadata->expected_object_kind,
        HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(
        protein_metadata->expected_asset_kind,
        HALA_BIO_ASSET_SAMPLE_METADATA_DIRECTORY);
    ASSERT_TRUE(strcmp(protein_metadata->template_id, "template.sample_metadata_directory.core") == 0);
    ASSERT_EQ(protein_metadata->expected_record_count, 2);
    ASSERT_EQ_I64(protein_metadata->expected_total_bases, 25);
    ASSERT_EQ(protein_metadata->expected_ambiguous_bases, 0U);
    ASSERT_FALSE(protein_metadata->expected_bridge_required);
    ASSERT_TRUE(
        strcmp(
            protein_metadata->workspace_path,
            "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public") == 0);
    ASSERT_TRUE(
        strcmp(protein_metadata->workspace_path, protein_metadata_record->workspace_path) == 0);
    ASSERT_EQ(protein_metadata->workflow_lane_count, 2);
    ASSERT_TRUE(strcmp(protein_metadata->workflow_lanes[0], "sequence_and_omics_data_ingress") == 0);

    ASSERT_TRUE(strcmp(transcriptome_report->title, "Transcriptome QC Report") == 0);
    ASSERT_EQ(transcriptome_report->format, HALA_BIO_FORMAT_QC_REPORT);
    ASSERT_EQ(transcriptome_report->molecule, HALA_BIO_MOLECULE_RNA);
    ASSERT_EQ(transcriptome_report->expected_object_kind, HALA_BIO_OBJECT_QC_REPORT);
    ASSERT_TRUE(strcmp(transcriptome_report->template_id, "template.qc_report.core") == 0);
    ASSERT_EQ(transcriptome_report->expected_record_count, 2);
    ASSERT_EQ_I64(transcriptome_report->expected_total_bases, 24);
    ASSERT_EQ(transcriptome_report->expected_ambiguous_bases, 1U);
    ASSERT_TRUE(
        strcmp(
            transcriptome_report->workspace_path,
            "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public") == 0);
    ASSERT_TRUE(
        strcmp(transcriptome_report->workspace_path, transcriptome_report_record->workspace_path) == 0);

    ASSERT_TRUE(strcmp(sequence_index->title, "Sequence Index Repository") == 0);
    ASSERT_EQ(sequence_index->format, HALA_BIO_FORMAT_SEQUENCE_INDEX_REPO);
    ASSERT_EQ(sequence_index->molecule, HALA_BIO_MOLECULE_DNA);
    ASSERT_EQ(sequence_index->expected_object_kind, HALA_BIO_OBJECT_INDEX_REPOSITORY);
    ASSERT_EQ(sequence_index->expected_asset_kind, HALA_BIO_ASSET_INDEX_REPOSITORY);
    ASSERT_TRUE(strcmp(sequence_index->template_id, "template.sequence_index_repository.core") == 0);
    ASSERT_TRUE(
        strcmp(
            sequence_index->source_archive_record_id,
            "archive.sequence_index_repository.raw_fasta_index_bridge_internal") == 0);
    ASSERT_TRUE(
        strcmp(
            sequence_index->workspace_path,
            "project://bio_sequence_foundation/genome_variant_analysis/sequence_index_repository_public") == 0);
    ASSERT_TRUE(strcmp(sequence_index->workspace_path, sequence_index_record->workspace_path) == 0);
    ASSERT_EQ(sequence_index->workflow_lane_count, 2);

    ASSERT_TRUE(strcmp(variant_package->title, "Variant Result Package") == 0);
    ASSERT_EQ(variant_package->format, HALA_BIO_FORMAT_VARIANT_RESULT_PACKAGE);
    ASSERT_EQ(
        variant_package->expected_object_kind,
        HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);
    ASSERT_EQ(
        variant_package->expected_asset_kind,
        HALA_BIO_ASSET_VARIANT_RESULT_PACKAGE);
    ASSERT_TRUE(strcmp(variant_package->template_id, "template.variant_result_package.core") == 0);
    ASSERT_EQ(variant_package->expected_record_count, 1);
    ASSERT_TRUE(
        strcmp(
            variant_package->workspace_path,
            "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public") == 0);
    ASSERT_TRUE(
        strcmp(variant_package->workspace_path, variant_package_record->workspace_path) == 0);
    ASSERT_EQ(variant_package->workflow_lane_count, 1);
    ASSERT_TRUE(strcmp(variant_package->workflow_lanes[0], "variation_and_expression_analysis") == 0);

    ASSERT_TRUE(
        strcmp(
            hala_bio_public_sample_id_find("protein_metadata_directory_public"),
            "protein_metadata_directory_public") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_sample_id_find("transcriptome_qc_report_public"),
            "transcriptome_qc_report_public") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_sample_id_find("sequence_index_repository_public"),
            "sequence_index_repository_public") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_sample_id_find("variant_result_package_public"),
            "variant_result_package_public") == 0);
    PASS();
}

TEST(bio_formal_object_contracts_align_with_freeze_manifest) {
    const hala_bio_formal_object_contract_t* sequence_batch =
        hala_bio_formal_object_contract_find(HALA_BIO_OBJECT_SEQUENCE_BATCH);
    const hala_bio_formal_object_contract_t* variant_package =
        hala_bio_formal_object_contract_find(HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);

    ASSERT_EQ(hala_bio_formal_object_contract_count(), 5);
    ASSERT_NOT_NULL(sequence_batch);
    ASSERT_TRUE(strcmp(sequence_batch->display_name, "Sequence Batch") == 0);
    ASSERT_TRUE(
        strcmp(
            sequence_batch->asset_path,
            "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json#template.sequence_batch.core") == 0);
    ASSERT_EQ(sequence_batch->commitment, HALA_BIO_COMMITMENT_PUBLIC_FREEZE);
    ASSERT_EQ(sequence_batch->required_workflow_count, 3);
    ASSERT_TRUE(strcmp(sequence_batch->required_by_workflows[2], "variation_and_expression_analysis") == 0);
    ASSERT_EQ(sequence_batch->integration_target_count, 3);
    ASSERT_TRUE(strcmp(sequence_batch->integration_targets[2], "scheduler") == 0);

    ASSERT_NOT_NULL(variant_package);
    ASSERT_EQ(variant_package->object_kind, HALA_BIO_OBJECT_VARIANT_RESULT_PACKAGE);
    ASSERT_TRUE(strcmp(hala_bio_object_kind_name(variant_package->object_kind), "variant_result_package") == 0);
    ASSERT_EQ(variant_package->required_workflow_count, 1);
    ASSERT_TRUE(strcmp(variant_package->required_by_workflows[0], "variation_and_expression_analysis") == 0);
    ASSERT_TRUE(strcmp(variant_package->integration_targets[0], "reporting") == 0);
    ASSERT_TRUE(hala_bio_formal_object_contract_find(HALA_BIO_OBJECT_RAW_ALIGNMENT) == NULL);
    ASSERT_TRUE(hala_bio_formal_object_contract_get(5) == NULL);
    PASS();
}

TEST(bio_formal_asset_packs_align_with_freeze_manifest) {
    const hala_bio_formal_asset_pack_t* intake_pack = hala_bio_formal_asset_pack_get(0);
    const hala_bio_formal_asset_pack_t* variant_pack =
        hala_bio_formal_asset_pack_find("pack.variant_analysis_workspace");

    ASSERT_EQ(hala_bio_formal_asset_pack_count(), 5);
    ASSERT_NOT_NULL(intake_pack);
    ASSERT_TRUE(strcmp(intake_pack->pack_id, "pack.sequence_intake_workspace") == 0);
    ASSERT_TRUE(strcmp(intake_pack->display_name, "Sequence Intake Workspace Pack") == 0);
    ASSERT_EQ(intake_pack->required_workflow_count, 1);
    ASSERT_TRUE(strcmp(intake_pack->required_by_workflows[0], "sequence_and_omics_data_ingress") == 0);
    ASSERT_EQ(intake_pack->integration_target_count, 2);
    ASSERT_TRUE(strcmp(intake_pack->integration_targets[1], "project_space") == 0);

    ASSERT_NOT_NULL(variant_pack);
    ASSERT_EQ(variant_pack->commitment, HALA_BIO_COMMITMENT_PUBLIC_FREEZE);
    ASSERT_NOT_NULL(strstr(variant_pack->asset_path, "archive.variant_result_package.raw_vcf_bridge_internal"));
    ASSERT_TRUE(strcmp(variant_pack->integration_targets[0], "reporting") == 0);
    ASSERT_TRUE(hala_bio_formal_asset_pack_find("missing_pack") == NULL);
    ASSERT_TRUE(hala_bio_formal_asset_pack_find(NULL) == NULL);
    ASSERT_TRUE(hala_bio_formal_asset_pack_get(5) == NULL);
    PASS();
}

TEST(bio_workflow_contracts_align_with_freeze_manifest) {
    const hala_bio_workflow_contract_t* qc_workflow =
        hala_bio_workflow_contract_find("quality_control_and_preprocessing");
    const hala_bio_workflow_contract_t* variant_workflow =
        hala_bio_workflow_contract_find("variation_and_expression_analysis");

    ASSERT_EQ(hala_bio_workflow_contract_count(), 3);
    ASSERT_NOT_NULL(qc_workflow);
    ASSERT_TRUE(strcmp(qc_workflow->display_name, "Quality Control and Preprocessing") == 0);
    ASSERT_EQ(qc_workflow->required_object_count, 2);
    ASSERT_EQ(qc_workflow->required_objects[0], HALA_BIO_OBJECT_SEQUENCE_BATCH);
    ASSERT_EQ(qc_workflow->required_objects[1], HALA_BIO_OBJECT_SAMPLE_METADATA_DIRECTORY);
    ASSERT_EQ(qc_workflow->output_count, 2);
    ASSERT_EQ(qc_workflow->outputs[0], HALA_BIO_OBJECT_QC_REPORT);
    ASSERT_EQ(qc_workflow->outputs[1], HALA_BIO_OBJECT_INDEX_REPOSITORY);
    ASSERT_EQ(qc_workflow->commitment, HALA_BIO_COMMITMENT_PUBLIC_FREEZE);

    ASSERT_NOT_NULL(variant_workflow);
    ASSERT_EQ(variant_workflow->required_object_count, 3);
    ASSERT_EQ(variant_workflow->required_objects[2], HALA_BIO_OBJECT_INDEX_REPOSITORY);
    ASSERT_EQ(variant_workflow->output_count, 1);
    ASSERT_TRUE(
        strcmp(
            hala_bio_object_kind_name(variant_workflow->outputs[0]),
            "variant_result_package") == 0);
    ASSERT_TRUE(hala_bio_workflow_contract_find("") == NULL);
    ASSERT_TRUE(hala_bio_workflow_contract_find(NULL) == NULL);
    ASSERT_TRUE(hala_bio_workflow_contract_get(3) == NULL);
    PASS();
}

TEST(bio_public_workspace_string_accessors_align_with_public_contract) {
    const char* first_public = hala_bio_public_sample_id_get(0);
    const char* middle_public = hala_bio_public_sample_id_find("genome_reads_fastq_public");
    const char* protein_acceptance =
        hala_bio_acceptance_sample_id_find("protein_reference_fasta_public");
    const char* reporting =
        hala_bio_public_workspace_integration_target_find("reporting");

    ASSERT_EQ(hala_bio_public_sample_id_count(), 8);
    ASSERT_NOT_NULL(first_public);
    ASSERT_TRUE(strcmp(first_public, "genome_reference_fasta_public") == 0);
    ASSERT_NOT_NULL(middle_public);
    ASSERT_TRUE(strcmp(middle_public, "genome_reads_fastq_public") == 0);
    ASSERT_TRUE(strcmp(hala_bio_public_sample_id_get(2), "transcriptome_reads_fastq_public") == 0);
    ASSERT_TRUE(strcmp(hala_bio_public_sample_id_get(3), "protein_reference_fasta_public") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_sample_id_find("protein_reference_fasta_public"),
            "protein_reference_fasta_public") == 0);
    ASSERT_TRUE(
        strcmp(
            hala_bio_public_sample_id_find("variant_result_package_public"),
            "variant_result_package_public") == 0);
    ASSERT_TRUE(hala_bio_public_sample_id_find(NULL) == NULL);
    ASSERT_TRUE(hala_bio_public_sample_id_get(8) == NULL);

    ASSERT_EQ(hala_bio_acceptance_sample_id_count(), 4);
    ASSERT_NOT_NULL(protein_acceptance);
    ASSERT_TRUE(strcmp(protein_acceptance, "protein_reference_fasta_public") == 0);
    ASSERT_TRUE(strcmp(hala_bio_acceptance_sample_id_get(0), "genome_reference_fasta_public") == 0);
    ASSERT_TRUE(hala_bio_acceptance_sample_id_find("missing_acceptance_sample") == NULL);
    ASSERT_TRUE(hala_bio_acceptance_sample_id_get(-1) == NULL);

    ASSERT_EQ(hala_bio_public_workspace_integration_target_count(), 6);
    ASSERT_TRUE(strcmp(hala_bio_public_workspace_integration_target_get(0), "desktop_workspace") == 0);
    ASSERT_NOT_NULL(reporting);
    ASSERT_TRUE(strcmp(reporting, "reporting") == 0);
    ASSERT_TRUE(strcmp(hala_bio_public_workspace_integration_target_get(5), "database") == 0);
    ASSERT_TRUE(hala_bio_public_workspace_integration_target_find("unknown_target") == NULL);
    ASSERT_TRUE(hala_bio_public_workspace_integration_target_find("") == NULL);
    ASSERT_TRUE(hala_bio_public_workspace_integration_target_get(6) == NULL);
    PASS();
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    TEST_SUITE_BEGIN("hala_bio_io_index");
    RUN_TEST(bio_acceptance_fixtures_are_public);
    RUN_TEST(bio_index_repository_builds_from_public_header);
    RUN_TEST(bio_index_repository_introspection_helpers_expose_materialized_index);
    RUN_TEST(bio_index_repository_runtime_flows_through_shared_memory_stats);
    RUN_TEST(bio_sequence_batch_reads_sam_alignment_bridge);
    RUN_TEST(bio_sequence_batch_reads_bam_header_bridge);
    RUN_TEST(bio_sequence_batch_reads_bam_alignment_bridge);
    RUN_TEST(bio_sequence_batch_canonical_digest_compare_from_bam);
    RUN_TEST(bio_sequence_batch_reads_cram_header_bridge);
    RUN_TEST(bio_intake_bundle_bridges_sam_alignment_input);
    RUN_TEST(bio_alignment_bridge_fixture_routes_internal_scope);
    RUN_TEST(bio_variant_result_package_bridges_vcf_fixture);
    RUN_TEST(bio_intake_bundle_bridges_vcf_input);
    RUN_TEST(bio_variant_result_package_bridges_bcf_memory);
    RUN_TEST(bio_index_repository_bridges_fasta_index_fixture);
    RUN_TEST(bio_index_repository_bridges_gzip_index_memory);
    RUN_TEST(bio_sample_metadata_directory_reads_public_fixture);
    RUN_TEST(bio_sequence_batch_reconciles_samples_from_metadata_directory_hints);
    RUN_TEST(bio_sequence_batch_reconcile_samples_rejects_ambiguous_hints);
    RUN_TEST(bio_public_transcriptome_fastq_materializes_formal_qc_report);
    RUN_TEST(bio_public_sequence_inputs_materialize_foundation_named_workspace_assets);
    RUN_TEST(bio_qc_report_reads_public_fixture);
    RUN_TEST(bio_index_repository_reads_public_fixture);
    RUN_TEST(bio_index_repository_round_trip_preserves_skipped_kmers_metadata);
    RUN_TEST(bio_variant_result_package_reads_public_fixture);
    RUN_TEST(bio_foundation_capability_accessors_align_with_freeze_contract);
    RUN_TEST(bio_foundation_input_route_contracts_freeze_intake_semantics);
    RUN_TEST(bio_foundation_external_bridge_contracts_are_queryable);
    RUN_TEST(bio_foundation_promotion_rules_are_queryable);
    RUN_TEST(bio_foundation_stage_deliverables_are_queryable);
    RUN_TEST(bio_foundation_shared_foundation_alignment_is_queryable);
    RUN_TEST(bio_public_workspace_entry_stays_on_public_contract);
    RUN_TEST(bio_public_delivery_coverage_stays_on_public_contract);
    RUN_TEST(bio_public_freeze_readiness_report_stays_on_public_contract);
    RUN_TEST(bio_public_json_file_writers_match_memory_contracts);
    RUN_TEST(bio_public_delivery_coverage_accessors_align_with_public_contract);
    RUN_TEST(bio_public_freeze_readiness_accessors_align_with_public_contract);
    RUN_TEST(bio_public_workspace_entry_accessors_align_with_public_contract);
    RUN_TEST(bio_public_workspace_entry_scoped_helpers_align_with_embedded_lists);
    RUN_TEST(bio_public_formal_output_lookup_supports_precise_workspace_queries);
    RUN_TEST(bio_public_formal_output_sample_helpers_freeze_public_output_cases);
    RUN_TEST(bio_formal_object_contracts_align_with_freeze_manifest);
    RUN_TEST(bio_formal_asset_packs_align_with_freeze_manifest);
    RUN_TEST(bio_workflow_contracts_align_with_freeze_manifest);
    RUN_TEST(bio_public_workspace_string_accessors_align_with_public_contract);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
