#include "hala_text_intake.h"

#include "../../include/hala_memory.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *buffer;
    size_t capacity;
    size_t size;
    hala_text_normalization_report *report;
    int last_was_cr;
    int emitted_data;
} hala_text__utf8_builder;

#define HALA_TEXT__MAX_SUBWORD_VOCAB 256U

typedef struct {
    char items[HALA_TEXT__MAX_SUBWORD_VOCAB][HALA_TEXT_MAX_LABEL];
    size_t count;
} hala_text__subword_vocabulary;

typedef struct {
    char document_id[HALA_TEXT_MAX_ID];
    char asset_path[HALA_TEXT_MAX_PATH];
    char workflow_lane[HALA_TEXT_MAX_WORKFLOW];
    size_t document_length;
    size_t unique_term_count;
    size_t matched_query_term_count;
    double score;
} hala_text__bm25_document_state;

typedef struct {
    char term[HALA_TEXT_MAX_LABEL];
    size_t document_frequency;
    size_t collection_frequency;
    double inverse_document_frequency;
} hala_text__bm25_term_state;

typedef struct {
    size_t term_index;
    size_t document_index;
    size_t term_frequency;
} hala_text__bm25_posting_state;

typedef struct {
    size_t term_index;
    size_t term_frequency;
} hala_text__bm25_local_term_count;

typedef struct {
    const hala_text_term_alias_record *term;
    char match_rule_id[HALA_TEXT_MAX_LABEL];
    size_t start_word_pos;
    size_t end_word_pos;
    size_t start_token_index;
    size_t end_token_index;
} hala_text__relation_entity_state;

static int hala_text__csv_contains_span(const char *csv,
                                        const char *begin,
                                        size_t length);
static int hala_text__token_matches(const char *value, size_t length, const char *expected);
static int hala_text__token_is_known(const char *value,
                                     size_t length,
                                     const char *const *known_values,
                                     size_t known_count);
static const hala_text_corpus_catalog_entry *hala_text__find_catalog_entry_by_id(
    const char *corpus_id);

static void hala_text__copy_string(char *dst, size_t capacity, const char *src) {
    size_t index = 0;

    if (dst == NULL || capacity == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    while (src[index] != '\0' && index + 1 < capacity) {
        dst[index] = src[index];
        index += 1;
    }
    dst[index] = '\0';
}

static int hala_text__is_absolute_path(const char *asset_path) {
    size_t length;

    if (asset_path == NULL || asset_path[0] == '\0') {
        return 0;
    }
    if (asset_path[0] == '/' || asset_path[0] == '\\') {
        return 1;
    }
    length = strlen(asset_path);
    return length >= 3U &&
           isalpha((unsigned char)asset_path[0]) != 0 &&
           asset_path[1] == ':' &&
           (asset_path[2] == '/' || asset_path[2] == '\\');
}

static FILE *hala_text__try_open_binary_read(const char *asset_path) {
#if defined(_MSC_VER)
    FILE *handle = NULL;
    if (fopen_s(&handle, asset_path, "rb") != 0) {
        return NULL;
    }
    return handle;
#else
    return fopen(asset_path, "rb");
#endif
}

static FILE *hala_text__open_binary_read(const char *asset_path) {
    static const char *const search_prefixes[] = {
        "",
        "../",
        "../../",
        "../../../",
        "../../../../",
        "../../../../../"
    };
    char candidate[HALA_TEXT_MAX_PATH * 2];
    size_t index;

    if (asset_path == NULL) {
        return NULL;
    }
    if (hala_text__is_absolute_path(asset_path)) {
        return hala_text__try_open_binary_read(asset_path);
    }
    for (index = 0U; index < sizeof(search_prefixes) / sizeof(search_prefixes[0]); ++index) {
        int written = snprintf(
            candidate,
            sizeof(candidate),
            "%s%s",
            search_prefixes[index],
            asset_path);
        if (written <= 0 || (size_t)written >= sizeof(candidate)) {
            continue;
        }
        {
            FILE *handle = hala_text__try_open_binary_read(candidate);
            if (handle != NULL) {
                return handle;
            }
        }
    }
    return NULL;
}

static int hala_text__asset_path_exists(const char *asset_path) {
    FILE *handle = hala_text__open_binary_read(asset_path);

    if (handle == NULL) {
        return 0;
    }
    fclose(handle);
    return 1;
}

static int hala_text__append_csv_value(char *dst, size_t capacity, const char *value) {
    size_t dst_len;
    size_t value_len;

    if (dst == NULL || capacity == 0 || value == NULL || value[0] == '\0') {
        return 0;
    }
    dst_len = strlen(dst);
    value_len = strlen(value);
    if (dst_len > 0) {
        if (dst_len + value_len + 2 > capacity) {
            return 0;
        }
        dst[dst_len] = ',';
        memcpy(dst + dst_len + 1, value, value_len);
        dst[dst_len + value_len + 1] = '\0';
        return 1;
    }
    if (value_len + 1 > capacity) {
        return 0;
    }
    memcpy(dst, value, value_len);
    dst[value_len] = '\0';
    return 1;
}

static int hala_text__append_key_value(char *dst,
                                       size_t capacity,
                                       const char *key,
                                       const char *value) {
    char item[HALA_TEXT_MAX_LIST];
    size_t index = 0;
    size_t key_index = 0;
    size_t value_index = 0;

    if (dst == NULL || capacity == 0 || key == NULL || value == NULL ||
        key[0] == '\0' || value[0] == '\0') {
        return 0;
    }
    while (key[key_index] != '\0' && index + 1 < sizeof(item)) {
        item[index] = key[key_index];
        key_index += 1;
        index += 1;
    }
    if (index + 1 >= sizeof(item)) {
        return 0;
    }
    item[index] = '=';
    index += 1;
    while (value[value_index] != '\0' && index + 1 < sizeof(item)) {
        item[index] = value[value_index];
        value_index += 1;
        index += 1;
    }
    item[index] = '\0';
    return hala_text__append_csv_value(dst, capacity, item);
}

static int hala_text__append_csv_span(char *dst,
                                      size_t capacity,
                                      const char *begin,
                                      size_t length) {
    char value[HALA_TEXT_MAX_LABEL];
    size_t copy_length = 0U;

    if (dst == NULL || capacity == 0U || begin == NULL || length == 0U) {
        return 0;
    }
    copy_length = length < sizeof(value) - 1U ? length : sizeof(value) - 1U;
    memcpy(value, begin, copy_length);
    value[copy_length] = '\0';
    return hala_text__append_csv_value(dst, capacity, value);
}

static int hala_text__append_csv_value_unique(char *dst,
                                              size_t capacity,
                                              const char *value) {
    if (dst == NULL || capacity == 0U || value == NULL || value[0] == '\0') {
        return 0;
    }
    if (hala_text__csv_contains_span(dst, value, strlen(value))) {
        return 1;
    }
    return hala_text__append_csv_value(dst, capacity, value);
}

static int hala_text__next_csv_token(const char **cursor,
                                     const char **begin,
                                     const char **end) {
    const char *token_begin;
    const char *token_end;
    const char *raw_end;

    if (cursor == NULL || *cursor == NULL || begin == NULL || end == NULL) {
        return 0;
    }

    token_begin = *cursor;
    while (*token_begin == ',' || isspace((unsigned char) *token_begin)) {
        token_begin += 1;
    }
    if (*token_begin == '\0') {
        *cursor = token_begin;
        return 0;
    }

    raw_end = token_begin;
    while (*raw_end != '\0' && *raw_end != ',') {
        raw_end += 1;
    }
    token_end = raw_end;
    while (token_end > token_begin && isspace((unsigned char) token_end[-1])) {
        token_end -= 1;
    }

    *begin = token_begin;
    *end = token_end;
    *cursor = (*raw_end == ',') ? raw_end + 1 : raw_end;
    return token_end > token_begin;
}

static int hala_text__csv_contains_span(const char *csv,
                                        const char *begin,
                                        size_t length) {
    const char *cursor = csv;
    const char *item_begin = NULL;
    const char *item_end = NULL;

    if (csv == NULL || begin == NULL || length == 0U) {
        return 0;
    }
    while (hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
        size_t item_length = (size_t) (item_end - item_begin);
        if (item_length == length && memcmp(item_begin, begin, length) == 0) {
            return 1;
        }
    }
    return 0;
}

static size_t hala_text__csv_collect_difference(const char *expected_csv,
                                                const char *observed_csv,
                                                char *out_values,
                                                size_t out_capacity) {
    const char *cursor = expected_csv;
    const char *item_begin = NULL;
    const char *item_end = NULL;
    size_t difference_count = 0U;

    if (out_values != NULL && out_capacity > 0U) {
        out_values[0] = '\0';
    }
    if (expected_csv == NULL || observed_csv == NULL) {
        return 0U;
    }

    while (hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
        size_t item_length = (size_t) (item_end - item_begin);
        if (item_length == 0U) {
            continue;
        }
        if (!hala_text__csv_contains_span(observed_csv, item_begin, item_length) &&
            (out_values == NULL ||
             !hala_text__csv_contains_span(out_values, item_begin, item_length))) {
            if (out_values != NULL &&
                !hala_text__append_csv_span(out_values, out_capacity, item_begin, item_length)) {
                continue;
            }
            difference_count += 1U;
        }
    }
    return difference_count;
}

static int hala_text__csv_sequence_matches(const char *expected_csv,
                                           const char *observed_csv) {
    const char *expected_cursor = expected_csv;
    const char *observed_cursor = observed_csv;
    const char *expected_begin = NULL;
    const char *expected_end = NULL;
    const char *observed_begin = NULL;
    const char *observed_end = NULL;
    int has_expected;
    int has_observed;
    size_t expected_length;

    if (expected_csv == NULL || observed_csv == NULL) {
        return 0;
    }

    for (;;) {
        has_expected = hala_text__next_csv_token(&expected_cursor, &expected_begin, &expected_end);
        has_observed = hala_text__next_csv_token(&observed_cursor, &observed_begin, &observed_end);

        if (!has_expected || !has_observed) {
            return has_expected == has_observed;
        }

        expected_length = (size_t) (expected_end - expected_begin);
        if (expected_length != (size_t) (observed_end - observed_begin) ||
            memcmp(expected_begin, observed_begin, expected_length) != 0) {
            return 0;
        }
    }
}

static int hala_text__csv_set_matches(const char *expected_csv,
                                      const char *observed_csv) {
    char missing_expected[HALA_TEXT_MAX_LIST];
    char missing_observed[HALA_TEXT_MAX_LIST];

    if (expected_csv == NULL || observed_csv == NULL) {
        return 0;
    }

    memset(missing_expected, 0, sizeof(missing_expected));
    memset(missing_observed, 0, sizeof(missing_observed));
    return hala_text__csv_collect_difference(expected_csv,
                                             observed_csv,
                                             missing_expected,
                                             sizeof(missing_expected)) == 0U &&
           hala_text__csv_collect_difference(observed_csv,
                                             expected_csv,
                                             missing_observed,
                                             sizeof(missing_observed)) == 0U;
}

static int hala_text__append_csv_list_unique(char *dst,
                                             size_t capacity,
                                             const char *csv) {
    const char *cursor = csv;
    const char *item_begin = NULL;
    const char *item_end = NULL;
    int appended = 1;

    if (dst == NULL || capacity == 0U || csv == NULL) {
        return 0;
    }
    while (hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
        size_t item_length = (size_t) (item_end - item_begin);

        if (item_length == 0U || hala_text__csv_contains_span(dst, item_begin, item_length)) {
            continue;
        }
        if (!hala_text__append_csv_span(dst, capacity, item_begin, item_length)) {
            appended = 0;
        }
    }
    return appended;
}

static void hala_text__copy_trimmed_range(char *dst,
                                          size_t capacity,
                                          const char *begin,
                                          const char *end) {
    size_t index = 0;

    if (dst == NULL || capacity == 0) {
        return;
    }
    dst[0] = '\0';
    if (begin == NULL || end == NULL || begin >= end) {
        return;
    }
    while (begin < end && isspace((unsigned char) *begin)) {
        begin += 1;
    }
    while (end > begin && isspace((unsigned char) end[-1])) {
        end -= 1;
    }
    while (begin < end && index + 1 < capacity) {
        dst[index] = *begin;
        begin += 1;
        index += 1;
    }
    dst[index] = '\0';
}

static void hala_text__normalize_field_name(const char *src, char *dst, size_t capacity) {
    size_t read_index = 0;
    size_t write_index = 0;
    int wrote_separator = 0;

    if (dst == NULL || capacity == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    while (src[read_index] != '\0' && write_index + 1 < capacity) {
        unsigned char ch = (unsigned char) src[read_index];
        if (isalnum(ch)) {
            dst[write_index] = (char) tolower(ch);
            write_index += 1;
            wrote_separator = 0;
        } else if (!wrote_separator && write_index > 0) {
            dst[write_index] = '_';
            write_index += 1;
            wrote_separator = 1;
        }
        read_index += 1;
    }
    if (write_index > 0 && dst[write_index - 1] == '_') {
        write_index -= 1;
    }
    dst[write_index] = '\0';
}

static int hala_text__extract_between(const char *text,
                                      const char *begin_token,
                                      const char *end_token,
                                      char *out,
                                      size_t out_capacity) {
    const char *begin;
    const char *end;

    if (text == NULL || begin_token == NULL || end_token == NULL ||
        out == NULL || out_capacity == 0) {
        return 0;
    }
    begin = strstr(text, begin_token);
    if (begin == NULL) {
        return 0;
    }
    begin += strlen(begin_token);
    end = strstr(begin, end_token);
    if (end == NULL || end <= begin) {
        return 0;
    }
    hala_text__copy_trimmed_range(out, out_capacity, begin, end);
    return out[0] != '\0';
}

static int hala_text__extract_attribute_after(const char *text,
                                              const char *marker,
                                              const char *attribute,
                                              char *out,
                                              size_t out_capacity) {
    const char *start;
    const char *tag_end;
    const char *attr;
    char pattern[HALA_TEXT_MAX_LABEL];
    size_t pattern_len = 0;

    if (text == NULL || marker == NULL || attribute == NULL || out == NULL || out_capacity == 0) {
        return 0;
    }
    out[0] = '\0';
    start = strstr(text, marker);
    if (start == NULL) {
        return 0;
    }
    tag_end = strchr(start, '>');
    if (tag_end == NULL) {
        return 0;
    }
    while (attribute[pattern_len] != '\0' && pattern_len + 2 < sizeof(pattern)) {
        pattern[pattern_len] = attribute[pattern_len];
        pattern_len += 1;
    }
    if (pattern_len + 2 >= sizeof(pattern)) {
        return 0;
    }
    pattern[pattern_len] = '=';
    pattern[pattern_len + 1] = '\"';
    pattern[pattern_len + 2] = '\0';
    attr = strstr(start, pattern);
    if (attr == NULL || attr >= tag_end) {
        return 0;
    }
    attr += pattern_len + 2;
    return hala_text__extract_between(attr, "", "\"", out, out_capacity);
}

static void hala_text__record_metadata_value(hala_text_metadata *metadata,
                                             const char *field_name,
                                             const char *field_value) {
    if (metadata == NULL || field_name == NULL || field_value == NULL ||
        field_name[0] == '\0' || field_value[0] == '\0') {
        return;
    }
    hala_text__append_csv_value(metadata->metadata_fields,
                                sizeof(metadata->metadata_fields),
                                field_name);
    hala_text__append_key_value(metadata->declaration_digest,
                                sizeof(metadata->declaration_digest),
                                field_name,
                                field_value);
}

static hala_text_format_kind hala_text__refine_xml_format(const char *utf8_text,
                                                          hala_text_format_kind format_kind) {
    if (utf8_text == NULL || format_kind != HALA_TEXT_FORMAT_XML) {
        return format_kind;
    }
    if (strstr(utf8_text, "<TEI") != NULL || strstr(utf8_text, "<teiHeader") != NULL) {
        return HALA_TEXT_FORMAT_TEI;
    }
    if (strstr(utf8_text, "<article") != NULL &&
        (strstr(utf8_text, "<journal-meta") != NULL || strstr(utf8_text, "<article-meta") != NULL)) {
        return HALA_TEXT_FORMAT_JATS;
    }
    return format_kind;
}

static int hala_text__equals_ignore_case(char lhs, char rhs) {
    return tolower((unsigned char) lhs) == tolower((unsigned char) rhs);
}

static int hala_text__has_suffix_casefold(const char *path, const char *suffix) {
    size_t path_len;
    size_t suffix_len;
    size_t index;

    if (path == NULL || suffix == NULL) {
        return 0;
    }
    path_len = strlen(path);
    suffix_len = strlen(suffix);
    if (suffix_len > path_len) {
        return 0;
    }
    for (index = 0; index < suffix_len; ++index) {
        if (!hala_text__equals_ignore_case(path[path_len - suffix_len + index], suffix[index])) {
            return 0;
        }
    }
    return 1;
}

static void hala_text__derive_document_id(const char *asset_path,
                                          char *out_id,
                                          size_t out_capacity) {
    const char *begin;
    const char *end;

    if (out_id == NULL || out_capacity == 0U) {
        return;
    }
    out_id[0] = '\0';
    if (asset_path == NULL || asset_path[0] == '\0') {
        hala_text__copy_string(out_id, out_capacity, "text_document");
        return;
    }
    begin = strrchr(asset_path, '/');
    if (begin == NULL) {
        begin = strrchr(asset_path, '\\');
    }
    begin = begin != NULL ? begin + 1 : asset_path;
    end = strrchr(begin, '.');
    if (end == NULL || end <= begin) {
        end = begin + strlen(begin);
    }
    hala_text__copy_trimmed_range(out_id, out_capacity, begin, end);
    if (out_id[0] == '\0') {
        hala_text__copy_string(out_id, out_capacity, "text_document");
    }
}

static void hala_text__reset_probe(hala_text_encoding_probe *probe) {
    if (probe == NULL) {
        return;
    }
    memset(probe, 0, sizeof(*probe));
    probe->detected_encoding = HALA_TEXT_ENCODING_UNKNOWN;
}

static void hala_text__reset_report(hala_text_normalization_report *report) {
    if (report == NULL) {
        return;
    }
    memset(report, 0, sizeof(*report));
}

static void hala_text__push_diag(hala_text_diagnostic *diagnostics,
                                 size_t *count,
                                 size_t max_count,
                                 const char *code,
                                 hala_text_severity severity,
                                 const char *message,
                                 const char *context_key,
                                 const char *context_value) {
    hala_text_diagnostic *item;

    if (diagnostics == NULL || count == NULL || *count >= max_count) {
        return;
    }
    item = diagnostics + *count;
    memset(item, 0, sizeof(*item));
    hala_text__copy_string(item->code, sizeof(item->code), code);
    item->severity = severity;
    hala_text__copy_string(item->message, sizeof(item->message), message);
    hala_text__copy_string(item->context_key, sizeof(item->context_key), context_key);
    hala_text__copy_string(item->context_value, sizeof(item->context_value), context_value);
    *count += 1;
}

static void hala_text__append_diags(hala_text_diagnostic *diagnostics,
                                    size_t *count,
                                    size_t max_count,
                                    const hala_text_diagnostic *items,
                                    size_t item_count) {
    size_t index;

    if (diagnostics == NULL || count == NULL || items == NULL) {
        return;
    }
    for (index = 0; index < item_count && *count < max_count; ++index) {
        diagnostics[*count] = items[index];
        *count += 1U;
    }
}

#define HALA_TEXT_VALIDATE_APPEND_DIAGS(result_var, validator_fn, entry_ptr, diagnostics_ptr, diagnostic_count_ptr, max_diagnostics_value) \
    do { \
        size_t hala_text__base_diag_count = 0U; \
        size_t hala_text__available_diag_count = 0U; \
        size_t hala_text__local_diag_count = 0U; \
        hala_text_diagnostic *hala_text__local_diags = NULL; \
        if ((diagnostic_count_ptr) != NULL) { \
            hala_text__base_diag_count = *(diagnostic_count_ptr); \
            if ((diagnostics_ptr) != NULL && hala_text__base_diag_count < (max_diagnostics_value)) { \
                hala_text__available_diag_count = (max_diagnostics_value) - hala_text__base_diag_count; \
                hala_text__local_diags = (diagnostics_ptr) + hala_text__base_diag_count; \
            } \
        } \
        (result_var) = (validator_fn)((entry_ptr), \
                                      hala_text__local_diags, \
                                      &hala_text__local_diag_count, \
                                      hala_text__available_diag_count); \
        if ((diagnostic_count_ptr) != NULL) { \
            if (hala_text__local_diag_count > hala_text__available_diag_count) { \
                hala_text__local_diag_count = hala_text__available_diag_count; \
            } \
            *(diagnostic_count_ptr) = hala_text__base_diag_count + hala_text__local_diag_count; \
        } \
    } while (0)

static int hala_text__is_cp1252_special(unsigned char byte) {
    return byte == 0x80 || byte == 0x82 || byte == 0x83 || byte == 0x84 ||
           byte == 0x85 || byte == 0x86 || byte == 0x87 || byte == 0x88 ||
           byte == 0x89 || byte == 0x8A || byte == 0x8B || byte == 0x8C ||
           byte == 0x8E || byte == 0x91 || byte == 0x92 || byte == 0x93 ||
           byte == 0x94 || byte == 0x95 || byte == 0x96 || byte == 0x97 ||
           byte == 0x98 || byte == 0x99 || byte == 0x9A || byte == 0x9B ||
           byte == 0x9C || byte == 0x9E || byte == 0x9F;
}

static uint32_t hala_text__cp1252_codepoint(unsigned char byte) {
    switch (byte) {
        case 0x80: return 0x20ACU;
        case 0x82: return 0x201AU;
        case 0x83: return 0x0192U;
        case 0x84: return 0x201EU;
        case 0x85: return 0x2026U;
        case 0x86: return 0x2020U;
        case 0x87: return 0x2021U;
        case 0x88: return 0x02C6U;
        case 0x89: return 0x2030U;
        case 0x8A: return 0x0160U;
        case 0x8B: return 0x2039U;
        case 0x8C: return 0x0152U;
        case 0x8E: return 0x017DU;
        case 0x91: return 0x2018U;
        case 0x92: return 0x2019U;
        case 0x93: return 0x201CU;
        case 0x94: return 0x201DU;
        case 0x95: return 0x2022U;
        case 0x96: return 0x2013U;
        case 0x97: return 0x2014U;
        case 0x98: return 0x02DCU;
        case 0x99: return 0x2122U;
        case 0x9A: return 0x0161U;
        case 0x9B: return 0x203AU;
        case 0x9C: return 0x0153U;
        case 0x9E: return 0x017EU;
        case 0x9F: return 0x0178U;
        default: return (uint32_t) byte;
    }
}

static int hala_text__append_utf8_codepoint(hala_text__utf8_builder *builder, uint32_t codepoint) {
    char bytes[4];
    size_t needed = 0;

    if (builder == NULL || builder->buffer == NULL || builder->capacity == 0) {
        return 0;
    }
    if ((codepoint >= 0xD800U && codepoint <= 0xDFFFU) || codepoint > 0x10FFFFU) {
        return 0;
    }
    if (codepoint <= 0x7FU) {
        bytes[0] = (char) codepoint;
        needed = 1;
    } else if (codepoint <= 0x7FFU) {
        bytes[0] = (char) (0xC0U | (codepoint >> 6));
        bytes[1] = (char) (0x80U | (codepoint & 0x3FU));
        needed = 2;
    } else if (codepoint <= 0xFFFFU) {
        bytes[0] = (char) (0xE0U | (codepoint >> 12));
        bytes[1] = (char) (0x80U | ((codepoint >> 6) & 0x3FU));
        bytes[2] = (char) (0x80U | (codepoint & 0x3FU));
        needed = 3;
    } else if (codepoint <= 0x10FFFFU) {
        bytes[0] = (char) (0xF0U | (codepoint >> 18));
        bytes[1] = (char) (0x80U | ((codepoint >> 12) & 0x3FU));
        bytes[2] = (char) (0x80U | ((codepoint >> 6) & 0x3FU));
        bytes[3] = (char) (0x80U | (codepoint & 0x3FU));
        needed = 4;
    } else {
        return 0;
    }
    if (builder->size + needed + 1 > builder->capacity) {
        return 0;
    }
    memcpy(builder->buffer + builder->size, bytes, needed);
    builder->size += needed;
    builder->buffer[builder->size] = '\0';
    if (builder->report != NULL) {
        builder->report->codepoint_count += 1;
    }
    if (codepoint != '\n') {
        builder->emitted_data = 1;
    }
    return 1;
}

static int hala_text__emit_normalized_codepoint(hala_text__utf8_builder *builder, uint32_t codepoint) {
    hala_text_normalization_report *report;

    if (builder == NULL) {
        return 0;
    }
    report = builder->report;

    if (builder->last_was_cr) {
        if (codepoint == '\n') {
            builder->last_was_cr = 0;
            return 1;
        }
        builder->last_was_cr = 0;
    }
    if ((codepoint >= 0xD800U && codepoint <= 0xDFFFU) || codepoint > 0x10FFFFU) {
        if (report != NULL) {
            report->repaired_units += 1;
        }
        codepoint = 0xFFFDU;
    }
    if (codepoint == 0xFEFFU && builder->size == 0) {
        if (report != NULL) {
            report->stripped_bom += 1;
        }
        return 1;
    }
    if (codepoint == '\r') {
        if (report != NULL) {
            report->normalized_newlines += 1;
        }
        builder->last_was_cr = 1;
        return hala_text__append_utf8_codepoint(builder, (uint32_t) '\n');
    }
    if (codepoint == '\n' || codepoint == '\t') {
        return hala_text__append_utf8_codepoint(builder, codepoint);
    }
    if ((codepoint < 0x20U) || codepoint == 0x7FU) {
        if (report != NULL) {
            report->dropped_controls += 1;
            report->repaired_units += 1;
        }
        return 1;
    }
    return hala_text__append_utf8_codepoint(builder, codepoint);
}

static void hala_text__finalize_report(hala_text_normalization_report *report,
                                       const char *utf8,
                                       hala_text_format_kind format_kind) {
    size_t lines = 0;
    size_t records = 0;
    size_t nonempty_line_chars = 0;
    size_t csv_nonempty_lines = 0;
    size_t jsonl_nonempty_lines = 0;
    size_t index = 0;
    int saw_text = 0;

    if (report == NULL || utf8 == NULL) {
        return;
    }
    while (utf8[index] != '\0') {
        char ch = utf8[index];
        if (ch == '\n') {
            lines += 1;
            if (nonempty_line_chars > 0) {
                csv_nonempty_lines += 1;
                jsonl_nonempty_lines += 1;
                nonempty_line_chars = 0;
            }
        } else if (!isspace((unsigned char) ch)) {
            saw_text = 1;
            nonempty_line_chars += 1;
        }
        index += 1;
    }
    if (index > 0 && utf8[index - 1] != '\n') {
        lines += 1;
        if (nonempty_line_chars > 0) {
            csv_nonempty_lines += 1;
            jsonl_nonempty_lines += 1;
        }
    }
    if (!saw_text && report->codepoint_count == 0) {
        lines = 0;
    }
    switch (format_kind) {
        case HALA_TEXT_FORMAT_CSV:
            records = csv_nonempty_lines > 0 ? csv_nonempty_lines - 1 : 0;
            break;
        case HALA_TEXT_FORMAT_JSONL:
            records = jsonl_nonempty_lines;
            break;
        default:
            records = report->codepoint_count > 0 ? 1 : 0;
            break;
    }
    report->line_count = lines;
    report->record_count = records;
    report->utf8_size = strlen(utf8);
}

static size_t hala_text__utf8_codepoint_span(const unsigned char *bytes, size_t remaining) {
    if (bytes == NULL || remaining == 0U) {
        return 1U;
    }
    if ((bytes[0] & 0x80U) == 0U) {
        return 1U;
    }
    if (remaining >= 2U &&
        (bytes[0] & 0xE0U) == 0xC0U &&
        (bytes[1] & 0xC0U) == 0x80U) {
        return 2U;
    }
    if (remaining >= 3U &&
        (bytes[0] & 0xF0U) == 0xE0U &&
        (bytes[1] & 0xC0U) == 0x80U &&
        (bytes[2] & 0xC0U) == 0x80U) {
        return 3U;
    }
    if (remaining >= 4U &&
        (bytes[0] & 0xF8U) == 0xF0U &&
        (bytes[1] & 0xC0U) == 0x80U &&
        (bytes[2] & 0xC0U) == 0x80U &&
        (bytes[3] & 0xC0U) == 0x80U) {
        return 4U;
    }
    return 1U;
}

static int hala_text__is_ascii_word(unsigned char byte) {
    return isalpha(byte) || byte == '_' || byte == '\'';
}

static int hala_text__is_ascii_word_continuation(unsigned char byte) {
    return isalnum(byte) || byte == '_' || byte == '\'' || byte == '-' || byte == '/';
}

static int hala_text__is_ascii_punctuation(unsigned char byte) {
    return strchr(".,;:!?()[]{}\"", (int) byte) != NULL;
}

static void hala_text__copy_surface_bytes(char *dst,
                                          size_t capacity,
                                          const unsigned char *src,
                                          size_t byte_length) {
    size_t index = 0U;
    size_t copy_length = 0U;

    if (dst == NULL || capacity == 0U) {
        return;
    }
    dst[0] = '\0';
    if (src == NULL || byte_length == 0U) {
        return;
    }
    while (copy_length < byte_length && copy_length + 1U < capacity) {
        size_t span = hala_text__utf8_codepoint_span(src + copy_length,
                                                     byte_length - copy_length);
        if (copy_length + span + 1U > capacity) {
            break;
        }
        for (index = 0U; index < span; ++index) {
            dst[copy_length + index] = (char) src[copy_length + index];
        }
        copy_length += span;
    }
    dst[copy_length] = '\0';
}

static void hala_text__record_lexical_rule(hala_text_lexical_trace *trace, const char *rule_id) {
    if (trace == NULL || rule_id == NULL || rule_id[0] == '\0') {
        return;
    }
    hala_text__append_csv_value(trace->rules_seen, sizeof(trace->rules_seen), rule_id);
}

static void hala_text__record_lexical_diag(hala_text_lexical_trace *trace,
                                           const char *code,
                                           hala_text_severity severity,
                                           const char *message,
                                           const char *context_key,
                                           const char *context_value) {
    if (trace == NULL) {
        return;
    }
    hala_text__push_diag(trace->diagnostics,
                         &trace->diagnostics_count,
                         HALA_TEXT_MAX_DIAGNOSTICS,
                         code,
                         severity,
                         message,
                         context_key,
                         context_value);
}

static int hala_text__subword_is_delimiter(unsigned char byte) {
    return byte == '-' || byte == '_' || byte == '/' || byte == '\'';
}

static int hala_text__surface_has_non_ascii(const char *surface) {
    const unsigned char *bytes = (const unsigned char *) surface;
    size_t index = 0U;

    if (surface == NULL) {
        return 0;
    }
    while (bytes[index] != '\0') {
        if ((bytes[index] & 0x80U) != 0U) {
            return 1;
        }
        index += 1U;
    }
    return 0;
}

static int hala_text__subword_piece_exists(const hala_text__subword_vocabulary *vocab,
                                           const char *piece) {
    size_t index = 0U;

    if (vocab == NULL || piece == NULL || piece[0] == '\0') {
        return 0;
    }
    for (index = 0U; index < vocab->count; ++index) {
        if (strcmp(vocab->items[index], piece) == 0) {
            return 1;
        }
    }
    return 0;
}

static void hala_text__subword_vocab_add_piece(hala_text__subword_vocabulary *vocab,
                                               const char *piece) {
    size_t length = 0U;

    if (vocab == NULL || piece == NULL || piece[0] == '\0') {
        return;
    }
    if (vocab->count >= HALA_TEXT__MAX_SUBWORD_VOCAB ||
        hala_text__subword_piece_exists(vocab, piece)) {
        return;
    }
    length = strlen(piece);
    if (length == 0U || length >= HALA_TEXT_MAX_LABEL) {
        return;
    }
    hala_text__copy_string(vocab->items[vocab->count],
                           sizeof(vocab->items[vocab->count]),
                           piece);
    vocab->count += 1U;
}

static void hala_text__subword_vocab_add_token(hala_text__subword_vocabulary *vocab,
                                               const char *token) {
    char piece[HALA_TEXT_MAX_LABEL];
    size_t length = 0U;
    size_t piece_length = 0U;

    if (vocab == NULL || token == NULL || token[0] == '\0') {
        return;
    }
    length = strlen(token);
    if (length == 0U || length >= sizeof(piece)) {
        return;
    }
    hala_text__subword_vocab_add_piece(vocab, token);
    if (length <= 4U) {
        return;
    }
    for (piece_length = 3U; piece_length <= 6U && piece_length < length; ++piece_length) {
        memcpy(piece, token, piece_length);
        piece[piece_length] = '\0';
        hala_text__subword_vocab_add_piece(vocab, piece);

        memcpy(piece, token + (length - piece_length), piece_length);
        piece[piece_length] = '\0';
        hala_text__subword_vocab_add_piece(vocab, piece);
    }
}

static void hala_text__subword_vocab_collect_text(hala_text__subword_vocabulary *vocab,
                                                  const char *text) {
    char token[HALA_TEXT_MAX_LABEL];
    size_t index = 0U;
    size_t length = 0U;

    if (vocab == NULL || text == NULL) {
        return;
    }
    memset(token, 0, sizeof(token));
    while (text[index] != '\0') {
        unsigned char byte = (unsigned char) text[index];

        if (isalnum(byte)) {
            if (length + 1U < sizeof(token)) {
                token[length] = (char) tolower(byte);
                length += 1U;
                token[length] = '\0';
            }
        } else if (hala_text__subword_is_delimiter(byte) && length > 0U) {
            /* Compact common identifier delimiters so BM-25 and BM25 reuse the same seed. */
        } else {
            if (length > 0U) {
                hala_text__subword_vocab_add_token(vocab, token);
                length = 0U;
                token[0] = '\0';
            }
        }
        index += 1U;
    }
    if (length > 0U) {
        hala_text__subword_vocab_add_token(vocab, token);
    }
}

static void hala_text__subword_vocab_collect_csv(hala_text__subword_vocabulary *vocab,
                                                 const char *csv) {
    const char *cursor = csv;
    const char *item_begin = NULL;
    const char *item_end = NULL;
    char value[HALA_TEXT_MAX_LIST];

    if (vocab == NULL || csv == NULL || csv[0] == '\0') {
        return;
    }
    while (hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
        hala_text__copy_trimmed_range(value, sizeof(value), item_begin, item_end);
        hala_text__subword_vocab_collect_text(vocab, value);
    }
}

static void hala_text__build_subword_vocabulary(hala_text__subword_vocabulary *vocab) {
    size_t index = 0U;
    size_t task_count = 0U;
    size_t term_count = 0U;
    const hala_text_task_sheet_entry *tasks = hala_text_task_sheet_entries(&task_count);
    const hala_text_term_alias_record *terms = hala_text_term_alias_records(&term_count);

    if (vocab == NULL) {
        return;
    }
    memset(vocab, 0, sizeof(*vocab));

    for (index = 0U; index < term_count; ++index) {
        hala_text__subword_vocab_collect_text(vocab, terms[index].canonical_name);
        hala_text__subword_vocab_collect_text(vocab, terms[index].primary_alias);
        hala_text__subword_vocab_collect_text(vocab, terms[index].domain);
    }
    for (index = 0U; index < task_count; ++index) {
        hala_text__subword_vocab_collect_text(vocab, tasks[index].title);
        hala_text__subword_vocab_collect_text(vocab, tasks[index].input_object);
        hala_text__subword_vocab_collect_text(vocab, tasks[index].output_object);
        hala_text__subword_vocab_collect_csv(vocab, tasks[index].required_outputs);
    }
}

static size_t hala_text__normalize_subword_surface(const char *surface,
                                                   char *normalized,
                                                   size_t capacity,
                                                   size_t *normalized_to_original) {
    size_t source_index = 0U;
    size_t normalized_index = 0U;

    if (surface == NULL || normalized == NULL || capacity == 0U) {
        return 0U;
    }
    normalized[0] = '\0';
    while (surface[source_index] != '\0' && normalized_index + 1U < capacity) {
        unsigned char byte = (unsigned char) surface[source_index];

        if ((byte & 0x80U) != 0U) {
            return 0U;
        }
        if (isalnum(byte)) {
            normalized[normalized_index] = (char) tolower(byte);
            if (normalized_to_original != NULL) {
                normalized_to_original[normalized_index] = source_index;
            }
            normalized_index += 1U;
        } else if (!hala_text__subword_is_delimiter(byte)) {
            /* Subword matching ignores punctuation emitted by lexical tracing. */
        }
        source_index += 1U;
    }
    normalized[normalized_index] = '\0';
    return normalized_index;
}

static int hala_text__subword_vocab_has(const hala_text__subword_vocabulary *vocab,
                                        const char *normalized) {
    return hala_text__subword_piece_exists(vocab, normalized);
}

static size_t hala_text__subword_longest_match(const hala_text__subword_vocabulary *vocab,
                                               const char *normalized,
                                               size_t start) {
    size_t index = 0U;
    size_t normalized_length = 0U;
    size_t best_length = 0U;

    if (vocab == NULL || normalized == NULL) {
        return 0U;
    }
    normalized_length = strlen(normalized);
    if (start >= normalized_length) {
        return 0U;
    }
    for (index = 0U; index < vocab->count; ++index) {
        size_t piece_length = strlen(vocab->items[index]);

        if (piece_length == 0U || start + piece_length > normalized_length) {
            continue;
        }
        if (piece_length <= best_length) {
            continue;
        }
        if (memcmp(normalized + start, vocab->items[index], piece_length) == 0) {
            best_length = piece_length;
        }
    }
    return best_length;
}

static void hala_text__record_subword_rule(hala_text_subword_tokenization *tokenization,
                                           const char *rule_id) {
    if (tokenization == NULL || rule_id == NULL || rule_id[0] == '\0') {
        return;
    }
    hala_text__append_csv_value(tokenization->rules_seen,
                                sizeof(tokenization->rules_seen),
                                rule_id);
}

static void hala_text__record_subword_diag(hala_text_subword_tokenization *tokenization,
                                           const char *code,
                                           hala_text_severity severity,
                                           const char *message,
                                           const char *context_key,
                                           const char *context_value) {
    if (tokenization == NULL) {
        return;
    }
    hala_text__push_diag(tokenization->diagnostics,
                         &tokenization->diagnostics_count,
                         HALA_TEXT_MAX_DIAGNOSTICS,
                         code,
                         severity,
                         message,
                         context_key,
                         context_value);
}

static void hala_text__subword_emit_piece(hala_text_subword_piece *pieces,
                                          size_t max_pieces,
                                          size_t *piece_ordinal,
                                          int *overflow_recorded,
                                          uint32_t lexical_ordinal,
                                          hala_text_subword_piece_kind kind,
                                          const char *rule_id,
                                          const char *surface,
                                          size_t original_start,
                                          size_t original_end,
                                          uint64_t token_base_offset,
                                          hala_text_subword_tokenization *tokenization) {
    size_t ordinal = 0U;
    size_t span = 0U;
    const unsigned char *bytes = (const unsigned char *) surface;

    if (piece_ordinal == NULL || tokenization == NULL || surface == NULL ||
        original_end <= original_start) {
        return;
    }

    ordinal = *piece_ordinal;
    span = original_end - original_start;
    if (span > tokenization->max_subword_bytes) {
        tokenization->max_subword_bytes = span;
    }
    hala_text__record_subword_rule(tokenization, rule_id);

    if (pieces != NULL && ordinal < max_pieces) {
        hala_text_subword_piece *piece = &pieces[ordinal];

        memset(piece, 0, sizeof(*piece));
        piece->ordinal = (uint32_t) ordinal;
        piece->lexical_ordinal = lexical_ordinal;
        piece->kind = kind;
        piece->byte_offset = token_base_offset + (uint64_t) original_start;
        piece->byte_length = (uint64_t) span;
        hala_text__copy_string(piece->rule_id, sizeof(piece->rule_id), rule_id);
        hala_text__copy_surface_bytes(piece->surface,
                                      sizeof(piece->surface),
                                      bytes + original_start,
                                      span);
    } else if (pieces != NULL && overflow_recorded != NULL && !*overflow_recorded) {
        *overflow_recorded = 1;
        hala_text__record_subword_diag(tokenization,
                                       "HALA_TEXT_SUBWORD_TOKEN_CAPACITY",
                                       HALA_TEXT_SEVERITY_WARNING,
                                       "Subword chain filled the caller token buffer before the benchmark ended",
                                       "document_id",
                                       tokenization->document_id);
    }

    *piece_ordinal = ordinal + 1U;
}

static size_t hala_text__subword_emit_fallback_utf8(const hala_text_lexical_token *token,
                                                    hala_text_subword_piece *pieces,
                                                    size_t max_pieces,
                                                    size_t *piece_ordinal,
                                                    int *overflow_recorded,
                                                    hala_text_subword_tokenization *tokenization) {
    const unsigned char *bytes;
    size_t index = 0U;
    size_t byte_length = 0U;
    size_t local_piece_count = 0U;

    if (token == NULL || tokenization == NULL) {
        return 0U;
    }
    bytes = (const unsigned char *) token->surface;
    byte_length = strlen(token->surface);
    while (index < byte_length) {
        size_t span = hala_text__utf8_codepoint_span(bytes + index, byte_length - index);

        hala_text__subword_emit_piece(pieces,
                                      max_pieces,
                                      piece_ordinal,
                                      overflow_recorded,
                                      token->ordinal,
                                      HALA_TEXT_SUBWORD_PIECE_FALLBACK,
                                      "subword.codepoint_fallback",
                                      token->surface,
                                      index,
                                      index + span,
                                      token->byte_offset,
                                      tokenization);
        index += span;
        local_piece_count += 1U;
    }
    return local_piece_count;
}

static size_t hala_text__subword_emit_ascii_segments(const hala_text__subword_vocabulary *vocab,
                                                     const hala_text_lexical_token *token,
                                                     hala_text_subword_piece *pieces,
                                                     size_t max_pieces,
                                                     size_t *piece_ordinal,
                                                     int *overflow_recorded,
                                                     hala_text_subword_tokenization *tokenization,
                                                     int *used_fallback) {
    char normalized[HALA_TEXT_MAX_MESSAGE];
    size_t normalized_to_original[HALA_TEXT_MAX_MESSAGE];
    size_t normalized_length = 0U;
    size_t start = 0U;
    size_t local_piece_count = 0U;

    if (token == NULL || tokenization == NULL) {
        return 0U;
    }

    normalized_length = hala_text__normalize_subword_surface(token->surface,
                                                             normalized,
                                                             sizeof(normalized),
                                                             normalized_to_original);
    if (normalized_length == 0U) {
        if (used_fallback != NULL) {
            *used_fallback = 1;
        }
        return hala_text__subword_emit_fallback_utf8(token,
                                                     pieces,
                                                     max_pieces,
                                                     piece_ordinal,
                                                     overflow_recorded,
                                                     tokenization);
    }

    if (hala_text__subword_vocab_has(vocab, normalized)) {
        hala_text__subword_emit_piece(pieces,
                                      max_pieces,
                                      piece_ordinal,
                                      overflow_recorded,
                                      token->ordinal,
                                      HALA_TEXT_SUBWORD_PIECE_WHOLE,
                                      "subword.whole",
                                      token->surface,
                                      0U,
                                      strlen(token->surface),
                                      token->byte_offset,
                                      tokenization);
        return 1U;
    }

    while (start < normalized_length) {
        size_t match_length = hala_text__subword_longest_match(vocab, normalized, start);
        size_t original_start = normalized_to_original[start];
        size_t original_end = 0U;
        hala_text_subword_piece_kind kind = HALA_TEXT_SUBWORD_PIECE_FALLBACK;
        const char *rule_id = "subword.codepoint_fallback";

        if (match_length > 0U) {
            original_end = normalized_to_original[start + match_length - 1U] + 1U;
            if (start == 0U) {
                kind = HALA_TEXT_SUBWORD_PIECE_PREFIX;
                rule_id = "subword.prefix";
            } else if (start + match_length == normalized_length) {
                kind = HALA_TEXT_SUBWORD_PIECE_SUFFIX;
                rule_id = "subword.suffix";
            } else {
                kind = HALA_TEXT_SUBWORD_PIECE_INFIX;
                rule_id = "subword.infix";
            }
            hala_text__subword_emit_piece(pieces,
                                          max_pieces,
                                          piece_ordinal,
                                          overflow_recorded,
                                          token->ordinal,
                                          kind,
                                          rule_id,
                                          token->surface,
                                          original_start,
                                          original_end,
                                          token->byte_offset,
                                          tokenization);
            start += match_length;
        } else {
            if (used_fallback != NULL) {
                *used_fallback = 1;
            }
            hala_text__subword_emit_piece(pieces,
                                          max_pieces,
                                          piece_ordinal,
                                          overflow_recorded,
                                          token->ordinal,
                                          HALA_TEXT_SUBWORD_PIECE_FALLBACK,
                                          "subword.codepoint_fallback",
                                          token->surface,
                                          original_start,
                                          original_start + 1U,
                                          token->byte_offset,
                                          tokenization);
            start += 1U;
        }
        local_piece_count += 1U;
    }
    return local_piece_count;
}

static void hala_text__record_bm25_rule(hala_text_bm25_alignment *alignment,
                                        const char *rule_id) {
    if (alignment == NULL || rule_id == NULL || rule_id[0] == '\0') {
        return;
    }
    hala_text__append_csv_value_unique(alignment->rules_seen,
                                       sizeof(alignment->rules_seen),
                                       rule_id);
}

static void hala_text__record_bm25_diag(hala_text_bm25_alignment *alignment,
                                        const char *code,
                                        hala_text_severity severity,
                                        const char *message,
                                        const char *context_key,
                                        const char *context_value) {
    if (alignment == NULL) {
        return;
    }
    hala_text__push_diag(alignment->diagnostics,
                         &alignment->diagnostics_count,
                         HALA_TEXT_MAX_DIAGNOSTICS,
                         code,
                         severity,
                         message,
                         context_key,
                         context_value);
}

static size_t hala_text__normalize_bm25_surface(const char *surface,
                                                char *normalized,
                                                size_t capacity) {
    size_t source_index = 0U;
    size_t normalized_index = 0U;

    if (surface == NULL || normalized == NULL || capacity == 0U) {
        return 0U;
    }
    normalized[0] = '\0';
    while (surface[source_index] != '\0' && normalized_index + 1U < capacity) {
        unsigned char byte = (unsigned char) surface[source_index];

        if ((byte & 0x80U) != 0U) {
            normalized[normalized_index] = (char) byte;
            normalized_index += 1U;
        } else if (isalnum(byte) || byte == '_' || byte == '\'' || byte == '-' || byte == '/') {
            normalized[normalized_index] = (char) tolower(byte);
            normalized_index += 1U;
        }
        source_index += 1U;
    }
    normalized[normalized_index] = '\0';
    return normalized_index;
}

static size_t hala_text__bm25_find_term(const hala_text__bm25_term_state *terms,
                                        size_t term_count,
                                        const char *term) {
    size_t index = 0U;

    if (terms == NULL || term == NULL) {
        return SIZE_MAX;
    }
    for (index = 0U; index < term_count; ++index) {
        if (strcmp(terms[index].term, term) == 0) {
            return index;
        }
    }
    return SIZE_MAX;
}

static int hala_text__bm25_ensure_term(hala_text__bm25_term_state **terms,
                                       size_t *term_count,
                                       const char *term,
                                       size_t *out_index) {
    size_t existing_index;
    hala_text__bm25_term_state *next_terms;

    if (terms == NULL || term_count == NULL || term == NULL || term[0] == '\0' ||
        out_index == NULL) {
        return 0;
    }
    existing_index = hala_text__bm25_find_term(*terms, *term_count, term);
    if (existing_index != SIZE_MAX) {
        *out_index = existing_index;
        return 1;
    }
    if (*term_count > (SIZE_MAX / sizeof(**terms)) - 1U) {
        return 0;
    }
    next_terms = (hala_text__bm25_term_state *) hala_realloc(
        *terms,
        (*term_count + 1U) * sizeof(**terms));
    if (next_terms == NULL) {
        return 0;
    }
    *terms = next_terms;
    memset(&(*terms)[*term_count], 0, sizeof(**terms));
    hala_text__copy_string((*terms)[*term_count].term,
                           sizeof((*terms)[*term_count].term),
                           term);
    *out_index = *term_count;
    *term_count += 1U;
    return 1;
}

static size_t hala_text__bm25_find_local_term(const hala_text__bm25_local_term_count *local_terms,
                                              size_t local_term_count,
                                              size_t term_index) {
    size_t index = 0U;

    if (local_terms == NULL) {
        return SIZE_MAX;
    }
    for (index = 0U; index < local_term_count; ++index) {
        if (local_terms[index].term_index == term_index) {
            return index;
        }
    }
    return SIZE_MAX;
}

static int hala_text__bm25_record_local_term(hala_text__bm25_local_term_count **local_terms,
                                             size_t *local_term_count,
                                             size_t term_index) {
    size_t local_index;
    hala_text__bm25_local_term_count *next_local_terms;

    if (local_terms == NULL || local_term_count == NULL) {
        return 0;
    }
    local_index = hala_text__bm25_find_local_term(*local_terms, *local_term_count, term_index);
    if (local_index != SIZE_MAX) {
        (*local_terms)[local_index].term_frequency += 1U;
        return 1;
    }
    if (*local_term_count > (SIZE_MAX / sizeof(**local_terms)) - 1U) {
        return 0;
    }
    next_local_terms = (hala_text__bm25_local_term_count *) hala_realloc(
        *local_terms,
        (*local_term_count + 1U) * sizeof(**local_terms));
    if (next_local_terms == NULL) {
        return 0;
    }
    *local_terms = next_local_terms;
    (*local_terms)[*local_term_count].term_index = term_index;
    (*local_terms)[*local_term_count].term_frequency = 1U;
    *local_term_count += 1U;
    return 1;
}

static int hala_text__bm25_push_posting(hala_text__bm25_posting_state **postings,
                                        size_t *posting_count,
                                        size_t term_index,
                                        size_t document_index,
                                        size_t term_frequency) {
    hala_text__bm25_posting_state *next_postings;

    if (postings == NULL || posting_count == NULL) {
        return 0;
    }
    if (*posting_count > (SIZE_MAX / sizeof(**postings)) - 1U) {
        return 0;
    }
    next_postings = (hala_text__bm25_posting_state *) hala_realloc(
        *postings,
        (*posting_count + 1U) * sizeof(**postings));
    if (next_postings == NULL) {
        return 0;
    }
    *postings = next_postings;
    (*postings)[*posting_count].term_index = term_index;
    (*postings)[*posting_count].document_index = document_index;
    (*postings)[*posting_count].term_frequency = term_frequency;
    *posting_count += 1U;
    return 1;
}

static int hala_text__bm25_query_contains(char (*query_terms)[HALA_TEXT_MAX_LABEL],
                                          size_t query_term_count,
                                          const char *term) {
    size_t index = 0U;

    if (query_terms == NULL || term == NULL) {
        return 0;
    }
    for (index = 0U; index < query_term_count; ++index) {
        if (strcmp(query_terms[index], term) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_text__bm25_add_query_term(char (**query_terms)[HALA_TEXT_MAX_LABEL],
                                          size_t *query_term_count,
                                          const char *term) {
    char (*next_terms)[HALA_TEXT_MAX_LABEL];

    if (query_terms == NULL || query_term_count == NULL || term == NULL || term[0] == '\0') {
        return 0;
    }
    if (hala_text__bm25_query_contains(*query_terms, *query_term_count, term)) {
        return 1;
    }
    if (*query_term_count > (SIZE_MAX / sizeof(**query_terms)) - 1U) {
        return 0;
    }
    next_terms = (char (*)[HALA_TEXT_MAX_LABEL]) hala_realloc(
        *query_terms,
        (*query_term_count + 1U) * sizeof(**query_terms));
    if (next_terms == NULL) {
        return 0;
    }
    *query_terms = next_terms;
    hala_text__copy_string((*query_terms)[*query_term_count],
                           sizeof((*query_terms)[*query_term_count]),
                           term);
    *query_term_count += 1U;
    return 1;
}

static int hala_text__bm25_hit_compare_desc(const void *lhs, const void *rhs) {
    const hala_text_bm25_hit *left = (const hala_text_bm25_hit *) lhs;
    const hala_text_bm25_hit *right = (const hala_text_bm25_hit *) rhs;

    if (left->score < right->score) {
        return 1;
    }
    if (left->score > right->score) {
        return -1;
    }
    return strcmp(left->document_id, right->document_id);
}

const char *hala_text_encoding_name(hala_text_encoding_kind kind) {
    switch (kind) {
        case HALA_TEXT_ENCODING_ASCII: return "ascii";
        case HALA_TEXT_ENCODING_UTF8: return "utf-8";
        case HALA_TEXT_ENCODING_UTF8_BOM: return "utf-8-sig";
        case HALA_TEXT_ENCODING_UTF16_LE: return "utf-16-le";
        case HALA_TEXT_ENCODING_UTF16_BE: return "utf-16-be";
        case HALA_TEXT_ENCODING_LATIN1: return "latin-1";
        case HALA_TEXT_ENCODING_CP1252: return "cp1252";
        default: return "unknown";
    }
}

const char *hala_text_format_name(hala_text_format_kind kind) {
    switch (kind) {
        case HALA_TEXT_FORMAT_TXT: return "txt";
        case HALA_TEXT_FORMAT_CSV: return "csv";
        case HALA_TEXT_FORMAT_JSONL: return "jsonl";
        case HALA_TEXT_FORMAT_XML: return "xml";
        case HALA_TEXT_FORMAT_JATS: return "jats";
        case HALA_TEXT_FORMAT_TEI: return "tei";
        default: return "unknown";
    }
}

const char *hala_text_lexical_token_kind_name(hala_text_lexical_token_kind kind) {
    switch (kind) {
        case HALA_TEXT_LEXICAL_TOKEN_WORD: return "word";
        case HALA_TEXT_LEXICAL_TOKEN_NUMBER: return "number";
        case HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION: return "punctuation";
        case HALA_TEXT_LEXICAL_TOKEN_SYMBOL: return "symbol";
        case HALA_TEXT_LEXICAL_TOKEN_SEPARATOR: return "separator";
        default: return "unknown";
    }
}

const char *hala_text_subword_piece_kind_name(hala_text_subword_piece_kind kind) {
    switch (kind) {
        case HALA_TEXT_SUBWORD_PIECE_WHOLE: return "whole";
        case HALA_TEXT_SUBWORD_PIECE_PREFIX: return "prefix";
        case HALA_TEXT_SUBWORD_PIECE_INFIX: return "infix";
        case HALA_TEXT_SUBWORD_PIECE_SUFFIX: return "suffix";
        case HALA_TEXT_SUBWORD_PIECE_NUMBER: return "number";
        case HALA_TEXT_SUBWORD_PIECE_FALLBACK: return "fallback";
        default: return "unknown";
    }
}

hala_text_format_kind hala_text_format_from_path(const char *path) {
    if (hala_text__has_suffix_casefold(path, ".jsonl")) {
        return HALA_TEXT_FORMAT_JSONL;
    }
    if (hala_text__has_suffix_casefold(path, ".csv")) {
        return HALA_TEXT_FORMAT_CSV;
    }
    if (hala_text__has_suffix_casefold(path, ".jats.xml")) {
        return HALA_TEXT_FORMAT_JATS;
    }
    if (hala_text__has_suffix_casefold(path, ".tei.xml")) {
        return HALA_TEXT_FORMAT_TEI;
    }
    if (hala_text__has_suffix_casefold(path, ".xml")) {
        return HALA_TEXT_FORMAT_XML;
    }
    if (hala_text__has_suffix_casefold(path, ".txt")) {
        return HALA_TEXT_FORMAT_TXT;
    }
    return HALA_TEXT_FORMAT_UNKNOWN;
}

void hala_text_init_metadata(hala_text_metadata *metadata) {
    if (metadata == NULL) {
        return;
    }
    memset(metadata, 0, sizeof(*metadata));
    metadata->schema_version = HALA_TEXT_SCHEMA_VERSION;
    metadata->format_kind = HALA_TEXT_FORMAT_UNKNOWN;
    metadata->source_encoding = HALA_TEXT_ENCODING_UNKNOWN;
    hala_text__copy_string(metadata->version_tag, sizeof(metadata->version_tag), HALA_TEXT_FOUNDATION_VERSION);
    hala_text__copy_string(metadata->workspace_object_kind,
                           sizeof(metadata->workspace_object_kind),
                           "text_intake_report");
    hala_text__copy_string(metadata->scheduler_lane,
                           sizeof(metadata->scheduler_lane),
                           "text_intake_and_encoding_governance");
    hala_text__copy_string(metadata->project_space_family,
                           sizeof(metadata->project_space_family),
                           "hala_text");
    hala_text__copy_string(metadata->structure_profile,
                           sizeof(metadata->structure_profile),
                           "unstructured_text");
}

void hala_text_init_intake_report(hala_text_intake_report *report) {
    if (report == NULL) {
        return;
    }
    memset(report, 0, sizeof(*report));
    report->schema_version = HALA_TEXT_SCHEMA_VERSION;
    report->format_kind = HALA_TEXT_FORMAT_UNKNOWN;
    report->source_encoding = HALA_TEXT_ENCODING_UNKNOWN;
    report->normalized_encoding = HALA_TEXT_ENCODING_UNKNOWN;
    hala_text__copy_string(report->version_tag,
                           sizeof(report->version_tag),
                           HALA_TEXT_FOUNDATION_VERSION);
    hala_text__copy_string(report->workspace_object_kind,
                           sizeof(report->workspace_object_kind),
                           "text_intake_report");
    hala_text__copy_string(report->workflow_lane,
                           sizeof(report->workflow_lane),
                           "text_intake_and_encoding_governance");
    hala_text__copy_string(report->project_space_family,
                           sizeof(report->project_space_family),
                           "hala_text");
    hala_text__copy_string(report->structure_profile,
                           sizeof(report->structure_profile),
                           "unstructured_text");
    hala_text__copy_string(report->integration_targets,
                           sizeof(report->integration_targets),
                           "desktop_shell.workspace,task_scheduler,project_space");
}

void hala_text_init_lexical_trace(hala_text_lexical_trace *trace) {
    if (trace == NULL) {
        return;
    }
    memset(trace, 0, sizeof(*trace));
    trace->schema_version = HALA_TEXT_SCHEMA_VERSION;
    hala_text__copy_string(trace->version_tag, sizeof(trace->version_tag), HALA_TEXT_FOUNDATION_VERSION);
    hala_text__copy_string(trace->workflow_lane,
                           sizeof(trace->workflow_lane),
                           "terminology_and_structure_parsing");
    hala_text__copy_string(trace->benchmark_label,
                           sizeof(trace->benchmark_label),
                           "stable_rule_chain_and_trace");
    hala_text__copy_string(trace->promotion_target,
                           sizeof(trace->promotion_target),
                           "first_usable_capability");
}

void hala_text_init_subword_tokenization(hala_text_subword_tokenization *tokenization) {
    if (tokenization == NULL) {
        return;
    }
    memset(tokenization, 0, sizeof(*tokenization));
    tokenization->schema_version = HALA_TEXT_SCHEMA_VERSION;
    hala_text__copy_string(tokenization->version_tag,
                           sizeof(tokenization->version_tag),
                           HALA_TEXT_FOUNDATION_VERSION);
    hala_text__copy_string(tokenization->workflow_lane,
                           sizeof(tokenization->workflow_lane),
                           "terminology_and_structure_parsing");
    hala_text__copy_string(tokenization->benchmark_label,
                           sizeof(tokenization->benchmark_label),
                           "stable_subword_chain_and_coverage");
    hala_text__copy_string(tokenization->promotion_target,
                           sizeof(tokenization->promotion_target),
                           "first_usable_capability");
    hala_text__copy_string(tokenization->vocabulary_source,
                           sizeof(tokenization->vocabulary_source),
                           "frozen_task_and_term_seed");
}

void hala_text_init_bm25_alignment(hala_text_bm25_alignment *alignment) {
    if (alignment == NULL) {
        return;
    }
    memset(alignment, 0, sizeof(*alignment));
    alignment->schema_version = HALA_TEXT_SCHEMA_VERSION;
    alignment->bm25_k1 = 1.2;
    alignment->bm25_b = 0.75;
    hala_text__copy_string(alignment->version_tag,
                           sizeof(alignment->version_tag),
                           HALA_TEXT_FOUNDATION_VERSION);
    hala_text__copy_string(alignment->alignment_id,
                           sizeof(alignment->alignment_id),
                           "alignment.inverted_index_bm25");
    hala_text__copy_string(alignment->query_id,
                           sizeof(alignment->query_id),
                           "query.bm25");
    hala_text__copy_string(alignment->workflow_lane,
                           sizeof(alignment->workflow_lane),
                           "semantic_modeling_and_knowledge_extraction");
    hala_text__copy_string(alignment->benchmark_label,
                           sizeof(alignment->benchmark_label),
                           "stable_inverted_index_and_bm25_alignment");
    hala_text__copy_string(alignment->promotion_target,
                           sizeof(alignment->promotion_target),
                           "cross_module_coordination");
    hala_text__copy_string(alignment->vocabulary_source,
                           sizeof(alignment->vocabulary_source),
                           "lexical_trace_and_formal_assets");
}

void hala_text_init_relation_seeding(hala_text_relation_seeding *seeding) {
    if (seeding == NULL) {
        return;
    }
    memset(seeding, 0, sizeof(*seeding));
    seeding->schema_version = HALA_TEXT_SCHEMA_VERSION;
    hala_text__copy_string(seeding->version_tag,
                           sizeof(seeding->version_tag),
                           HALA_TEXT_FOUNDATION_VERSION);
    hala_text__copy_string(seeding->seeding_id,
                           sizeof(seeding->seeding_id),
                           "relation_seed.glossary_connector");
    hala_text__copy_string(seeding->workflow_lane,
                           sizeof(seeding->workflow_lane),
                           "semantic_modeling_and_knowledge_extraction");
    hala_text__copy_string(seeding->benchmark_label,
                           sizeof(seeding->benchmark_label),
                           "stable_relation_seed_and_connector_trace");
    hala_text__copy_string(seeding->promotion_target,
                           sizeof(seeding->promotion_target),
                           "cross_module_coordination");
    hala_text__copy_string(seeding->vocabulary_source,
                           sizeof(seeding->vocabulary_source),
                           "frozen_term_alias_glossary_and_lexical_trace");
}

void hala_text_init_foundation_workspace_entry(hala_text_foundation_workspace_entry *entry) {
    if (entry == NULL) {
        return;
    }
    memset(entry, 0, sizeof(*entry));
    entry->schema_version = HALA_TEXT_SCHEMA_VERSION;
    hala_text__copy_string(entry->version_tag,
                           sizeof(entry->version_tag),
                           HALA_TEXT_FOUNDATION_VERSION);
    hala_text__copy_string(entry->entry_id,
                           sizeof(entry->entry_id),
                           "workspace_entry.text_foundation");
    hala_text__copy_string(entry->workspace_object_kind,
                           sizeof(entry->workspace_object_kind),
                           "workspace_entry");
}

uint64_t hala_text_fnv1a64(const unsigned char *data, size_t size) {
    uint64_t hash = 1469598103934665603ULL;
    size_t index;

    if (data == NULL) {
        return hash;
    }
    for (index = 0; index < size; ++index) {
        hash ^= (uint64_t) data[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

int hala_text_encoding_is_compatible(hala_text_encoding_kind expected,
                                     hala_text_encoding_kind observed) {
    if (expected == observed) {
        return 1;
    }
    if (expected == HALA_TEXT_ENCODING_UTF8 && observed == HALA_TEXT_ENCODING_ASCII) {
        return 1;
    }
    return 0;
}

double hala_text_normalized_bytes_per_character(const hala_text_normalization_report *report) {
    if (report == NULL || report->codepoint_count == 0U) {
        return 0.0;
    }
    return (double) report->utf8_size / (double) report->codepoint_count;
}

static uint64_t hala_text__count_metadata_slots(const hala_text_metadata *metadata) {
    uint64_t count = 0U;

    if (metadata == NULL) {
        return 0U;
    }
    if (metadata->version_tag[0] != '\0') {
        count += 1U;
    }
    if (metadata->document_id[0] != '\0') {
        count += 1U;
    }
    if (metadata->asset_path[0] != '\0') {
        count += 1U;
    }
    if (metadata->format_kind != HALA_TEXT_FORMAT_UNKNOWN) {
        count += 1U;
    }
    if (metadata->source_encoding != HALA_TEXT_ENCODING_UNKNOWN) {
        count += 1U;
    }
    if (metadata->media_type[0] != '\0') {
        count += 1U;
    }
    if (metadata->language_hint[0] != '\0') {
        count += 1U;
    }
    if (metadata->declared_encoding[0] != '\0') {
        count += 1U;
    }
    if (metadata->structure_profile[0] != '\0') {
        count += 1U;
    }
    if (metadata->metadata_fields[0] != '\0') {
        count += 1U;
    }
    if (metadata->declaration_digest[0] != '\0') {
        count += 1U;
    }
    if (metadata->normalization_actions[0] != '\0') {
        count += 1U;
    }
    if (metadata->byte_count > 0U) {
        count += 1U;
    }
    if (metadata->codepoint_count > 0U) {
        count += 1U;
    }
    if (metadata->line_count > 0U) {
        count += 1U;
    }
    if (metadata->record_count > 0U) {
        count += 1U;
    }
    if (metadata->content_hash_fnv1a != 0U) {
        count += 1U;
    }
    if (metadata->repair_count > 0U) {
        count += 1U;
    }
    if (metadata->workspace_object_kind[0] != '\0') {
        count += 1U;
    }
    if (metadata->scheduler_lane[0] != '\0') {
        count += 1U;
    }
    if (metadata->project_space_family[0] != '\0') {
        count += 1U;
    }
    return count;
}

double hala_text_metadata_overhead_ratio(const hala_text_metadata *metadata) {
    uint64_t slots;
    double baseline;

    if (metadata == NULL) {
        return 0.0;
    }
    slots = hala_text__count_metadata_slots(metadata);
    baseline = metadata->codepoint_count > 0U
        ? (double) metadata->codepoint_count
        : (metadata->byte_count > 0U ? (double) metadata->byte_count : 1.0);
    return (double) slots / baseline;
}

void hala_text_file_buffer_init(hala_text_file_buffer *buffer) {
    if (buffer == NULL) {
        return;
    }
    buffer->data = NULL;
    buffer->size = 0U;
    buffer->capacity = 0U;
}

void hala_text_file_buffer_reset(hala_text_file_buffer *buffer) {
    if (buffer == NULL) {
        return;
    }
    hala_free(buffer->data);
    buffer->data = NULL;
    buffer->size = 0U;
    buffer->capacity = 0U;
}

int hala_text_file_buffer_reserve(hala_text_file_buffer *buffer, size_t capacity) {
    unsigned char *next;

    if (buffer == NULL) {
        return 0;
    }
    if (capacity <= buffer->capacity) {
        if (buffer->data != NULL) {
            buffer->data[buffer->size] = '\0';
        }
        return 1;
    }
    next = (unsigned char *) hala_realloc(buffer->data, capacity + 1U);
    if (next == NULL) {
        return 0;
    }
    buffer->data = next;
    buffer->capacity = capacity;
    buffer->data[buffer->size] = '\0';
    return 1;
}

int hala_text_read_file(const char *asset_path,
                        hala_text_file_buffer *buffer,
                        hala_text_diagnostic *diagnostics,
                        size_t *diagnostic_count,
                        size_t max_diagnostics) {
    FILE *handle;
    size_t read_count;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (asset_path == NULL || asset_path[0] == '\0' || buffer == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FILE_READ_ARGUMENT",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Text file read requires a non-empty asset path and buffer",
                             "asset_path",
                             asset_path != NULL ? asset_path : "");
        return 0;
    }

    handle = hala_text__open_binary_read(asset_path);
    if (handle == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FILE_OPEN_FAILED",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Unable to open text asset for intake",
                             "asset_path",
                             asset_path);
        return 0;
    }

    buffer->size = 0U;
    if (!hala_text_file_buffer_reserve(buffer, buffer->capacity > 0U ? buffer->capacity : 4096U)) {
        fclose(handle);
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FILE_BUFFER_RESERVE",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Unable to reserve the reusable file buffer",
                             "asset_path",
                             asset_path);
        return 0;
    }

    for (;;) {
        size_t writable = buffer->capacity - buffer->size;

        if (writable == 0U) {
            size_t next_capacity = buffer->capacity < 4096U ? 4096U : buffer->capacity * 2U;
            if (next_capacity <= buffer->capacity ||
                !hala_text_file_buffer_reserve(buffer, next_capacity)) {
                fclose(handle);
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_FILE_BUFFER_GROW",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Unable to grow the reusable file buffer",
                                     "asset_path",
                                     asset_path);
                return 0;
            }
            writable = buffer->capacity - buffer->size;
        }

        read_count = fread(buffer->data + buffer->size, 1U, writable, handle);
        buffer->size += read_count;

        if (read_count < writable) {
            if (ferror(handle)) {
                fclose(handle);
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_FILE_READ_FAILED",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Unable to read the full text asset",
                                     "asset_path",
                                     asset_path);
                return 0;
            }
            break;
        }
    }

    fclose(handle);
    buffer->data[buffer->size] = '\0';
    return 1;
}

static int hala_text__format_is_compatible(hala_text_format_kind expected,
                                           hala_text_format_kind observed) {
    if (expected == observed) {
        return 1;
    }
    if (expected == HALA_TEXT_FORMAT_XML &&
        (observed == HALA_TEXT_FORMAT_JATS || observed == HALA_TEXT_FORMAT_TEI)) {
        return 1;
    }
    return 0;
}

static double hala_text__decoded_character_ratio(const hala_text_encoding_probe *probe,
                                                 const hala_text_normalization_report *report) {
    double baseline;
    double repairs;

    (void) probe;
    if (report == NULL) {
        return 0.0;
    }
    baseline = report->codepoint_count > 0U ? (double) report->codepoint_count : 1.0;
    repairs = (double) report->repaired_units;
    if (repairs <= 0.0) {
        return 1.0;
    }
    if (repairs >= baseline) {
        return 0.0;
    }
    return 1.0 - repairs / baseline;
}

static uint64_t hala_text__control_code_residue(const char *utf8_text) {
    uint64_t residue = 0U;
    size_t index = 0U;

    if (utf8_text == NULL) {
        return 0U;
    }
    while (utf8_text[index] != '\0') {
        unsigned char byte = (unsigned char) utf8_text[index];
        if ((byte < 0x20U && byte != '\n' && byte != '\t') || byte == 0x7FU) {
            residue += 1U;
        }
        index += 1U;
    }
    return residue;
}

static void hala_text__append_normalization_action(hala_text_metadata *metadata,
                                                   const char *action) {
    if (metadata == NULL || action == NULL || action[0] == '\0') {
        return;
    }
    hala_text__append_csv_value(metadata->normalization_actions,
                                sizeof(metadata->normalization_actions),
                                action);
}

static void hala_text__set_structure_profile(hala_text_metadata *metadata,
                                             hala_text_format_kind format_kind) {
    const char *profile = "unstructured_text";

    if (metadata == NULL) {
        return;
    }
    switch (format_kind) {
        case HALA_TEXT_FORMAT_CSV:
            profile = "tabular_csv_header";
            break;
        case HALA_TEXT_FORMAT_JSONL:
            profile = "jsonl_object_stream";
            break;
        case HALA_TEXT_FORMAT_JATS:
            profile = "jats_article";
            break;
        case HALA_TEXT_FORMAT_TEI:
            profile = "tei_document";
            break;
        case HALA_TEXT_FORMAT_XML:
            profile = "xml_document";
            break;
        case HALA_TEXT_FORMAT_TXT:
            profile = "plain_text_header_block";
            break;
        default:
            break;
    }
    hala_text__copy_string(metadata->structure_profile,
                           sizeof(metadata->structure_profile),
                           profile);
}

static size_t hala_text__extract_txt_headers(const char *utf8_text,
                                             hala_text_metadata *metadata) {
    const char *cursor = utf8_text;
    size_t extracted = 0U;

    if (utf8_text == NULL || metadata == NULL) {
        return 0U;
    }
    while (*cursor != '\0') {
        const char *line_end = strchr(cursor, '\n');
        const char *colon = NULL;
        char field_name[HALA_TEXT_MAX_LABEL];
        char field_value[HALA_TEXT_MAX_CONTEXT_VALUE];
        const char *scan;

        if (line_end == NULL) {
            line_end = cursor + strlen(cursor);
        }
        if (line_end == cursor) {
            break;
        }
        for (scan = cursor; scan < line_end; ++scan) {
            if (*scan == ':') {
                colon = scan;
                break;
            }
        }
        if (colon == NULL) {
            break;
        }
        hala_text__copy_trimmed_range(field_name, sizeof(field_name), cursor, colon);
        hala_text__normalize_field_name(field_name, field_name, sizeof(field_name));
        hala_text__copy_trimmed_range(field_value, sizeof(field_value), colon + 1, line_end);
        if (field_name[0] != '\0' && field_value[0] != '\0') {
            hala_text__record_metadata_value(metadata, field_name, field_value);
            extracted += 1U;
        }
        cursor = *line_end == '\0' ? line_end : line_end + 1;
    }
    return extracted;
}

static size_t hala_text__extract_csv_header(const char *utf8_text,
                                            hala_text_metadata *metadata) {
    const char *line_end;
    const char *cursor;
    size_t extracted = 0U;
    char columns_value[HALA_TEXT_MAX_LIST];

    if (utf8_text == NULL || metadata == NULL) {
        return 0U;
    }
    columns_value[0] = '\0';
    line_end = strchr(utf8_text, '\n');
    if (line_end == NULL) {
        line_end = utf8_text + strlen(utf8_text);
    }
    cursor = utf8_text;
    while (cursor < line_end) {
        const char *item_end = cursor;
        char field_name[HALA_TEXT_MAX_LABEL];

        while (item_end < line_end && *item_end != ',') {
            item_end += 1;
        }
        hala_text__copy_trimmed_range(field_name, sizeof(field_name), cursor, item_end);
        hala_text__normalize_field_name(field_name, field_name, sizeof(field_name));
        if (field_name[0] != '\0') {
            hala_text__append_csv_value(columns_value, sizeof(columns_value), field_name);
            hala_text__append_csv_value(metadata->metadata_fields,
                                        sizeof(metadata->metadata_fields),
                                        field_name);
            extracted += 1U;
        }
        cursor = item_end < line_end ? item_end + 1 : item_end;
    }
    if (columns_value[0] != '\0') {
        hala_text__append_key_value(metadata->declaration_digest,
                                    sizeof(metadata->declaration_digest),
                                    "columns",
                                    columns_value);
    }
    return extracted;
}

static size_t hala_text__extract_jsonl_keys(const char *utf8_text,
                                            hala_text_metadata *metadata) {
    const char *line_begin;
    char key_set[HALA_TEXT_MAX_LIST];
    size_t extracted = 0U;

    if (utf8_text == NULL || metadata == NULL) {
        return 0U;
    }
    key_set[0] = '\0';

    line_begin = utf8_text;
    while (line_begin != NULL && *line_begin != '\0') {
        const char *line_end = strchr(line_begin, '\n');
        const char *cursor;
        const char *key_begin = NULL;
        int depth = 0;
        int in_string = 0;
        int escape = 0;

        if (line_end == NULL) {
            line_end = line_begin + strlen(line_begin);
        }

        cursor = line_begin;
        while (cursor < line_end) {
            char ch = *cursor;
            if (escape) {
                escape = 0;
                cursor += 1;
                continue;
            }
            if (in_string) {
                if (ch == '\\') {
                    escape = 1;
                } else if (ch == '\"') {
                    const char *after = cursor + 1;
                    if (depth == 1) {
                        while (after < line_end && isspace((unsigned char) *after)) {
                            after += 1;
                        }
                        if (after < line_end && *after == ':') {
                            char field_name[HALA_TEXT_MAX_LABEL];
                            hala_text__copy_trimmed_range(field_name,
                                                          sizeof(field_name),
                                                          key_begin,
                                                          cursor);
                            hala_text__normalize_field_name(field_name,
                                                            field_name,
                                                            sizeof(field_name));
                            if (field_name[0] != '\0' &&
                                !hala_text__csv_contains_span(key_set,
                                                              field_name,
                                                              strlen(field_name))) {
                                hala_text__append_csv_value(key_set, sizeof(key_set), field_name);
                                hala_text__append_csv_value_unique(metadata->metadata_fields,
                                                                   sizeof(metadata->metadata_fields),
                                                                   field_name);
                                extracted += 1U;
                            }
                        }
                    }
                    in_string = 0;
                }
            } else if (ch == '{') {
                depth += 1;
            } else if (ch == '}') {
                if (depth > 0) {
                    depth -= 1;
                }
            } else if (ch == '\"' && depth == 1) {
                in_string = 1;
                key_begin = cursor + 1;
            }
            cursor += 1;
        }

        if (*line_end == '\0') {
            break;
        }
        line_begin = line_end + 1;
    }
    if (key_set[0] != '\0') {
        hala_text__append_key_value(metadata->declaration_digest,
                                    sizeof(metadata->declaration_digest),
                                    "stream_keys",
                                    key_set);
    }
    return extracted;
}

static size_t hala_text__extract_xml_metadata(const char *utf8_text,
                                              hala_text_format_kind format_kind,
                                              hala_text_metadata *metadata) {
    char value[HALA_TEXT_MAX_CONTEXT_VALUE];
    size_t extracted = 0U;

    if (utf8_text == NULL || metadata == NULL) {
        return 0U;
    }

    if (hala_text__extract_attribute_after(utf8_text,
                                           "<?xml",
                                           "version",
                                           value,
                                           sizeof(value))) {
        hala_text__record_metadata_value(metadata, "xml_version", value);
        extracted += 1U;
    }
    if (hala_text__extract_attribute_after(utf8_text,
                                           "<?xml",
                                           "encoding",
                                           value,
                                           sizeof(value))) {
        hala_text__copy_string(metadata->declared_encoding,
                               sizeof(metadata->declared_encoding),
                               value);
        hala_text__record_metadata_value(metadata, "declared_encoding", value);
        extracted += 1U;
    }
    if (format_kind == HALA_TEXT_FORMAT_JATS) {
        hala_text__record_metadata_value(metadata, "root_tag", "article");
        extracted += 1U;
    } else if (format_kind == HALA_TEXT_FORMAT_TEI) {
        hala_text__record_metadata_value(metadata, "root_tag", "TEI");
        extracted += 1U;
    }
    if (format_kind == HALA_TEXT_FORMAT_JATS) {
        if (hala_text__extract_attribute_after(utf8_text,
                                               "<article",
                                               "article-type",
                                               value,
                                               sizeof(value))) {
            hala_text__record_metadata_value(metadata, "article_type", value);
            extracted += 1U;
        }
        if (hala_text__extract_attribute_after(utf8_text,
                                               "<article",
                                               "dtd-version",
                                               value,
                                               sizeof(value))) {
            hala_text__record_metadata_value(metadata, "dtd_version", value);
            extracted += 1U;
        }
    } else if (format_kind == HALA_TEXT_FORMAT_TEI) {
        if (hala_text__extract_attribute_after(utf8_text,
                                               "<TEI",
                                               "version",
                                               value,
                                               sizeof(value))) {
            hala_text__record_metadata_value(metadata, "tei_version", value);
            extracted += 1U;
        }
        if (hala_text__extract_attribute_after(utf8_text,
                                               "<TEI",
                                               "xml:id",
                                               value,
                                               sizeof(value))) {
            hala_text__record_metadata_value(metadata, "tei_xml_id", value);
            extracted += 1U;
        }
    }
    if ((format_kind == HALA_TEXT_FORMAT_JATS &&
         hala_text__extract_attribute_after(utf8_text,
                                            "<article",
                                            "xml:lang",
                                            value,
                                            sizeof(value))) ||
        (format_kind == HALA_TEXT_FORMAT_TEI &&
         hala_text__extract_attribute_after(utf8_text,
                                            "<TEI",
                                            "xml:lang",
                                            value,
                                            sizeof(value)))) {
        hala_text__copy_string(metadata->language_hint,
                               sizeof(metadata->language_hint),
                               value);
        hala_text__record_metadata_value(metadata, "language_hint", value);
        extracted += 1U;
    }
    if (hala_text__extract_between(utf8_text,
                                   "<article-id",
                                   "</article-id>",
                                   value,
                                   sizeof(value))) {
        const char *gt = strchr(value, '>');
        if (gt != NULL) {
            memmove(value, gt + 1, strlen(gt + 1) + 1);
        }
        if (value[0] != '\0') {
            hala_text__record_metadata_value(metadata, "article_id", value);
            extracted += 1U;
        }
    }
    if (hala_text__extract_between(utf8_text,
                                   "<journal-title>",
                                   "</journal-title>",
                                   value,
                                   sizeof(value))) {
        hala_text__record_metadata_value(metadata, "journal_title", value);
        extracted += 1U;
    }
    if (hala_text__extract_between(utf8_text,
                                   "<article-title>",
                                   "</article-title>",
                                   value,
                                   sizeof(value))) {
        hala_text__record_metadata_value(metadata, "article_title", value);
        extracted += 1U;
    }
    if (format_kind == HALA_TEXT_FORMAT_TEI) {
        if (hala_text__extract_between(utf8_text,
                                       "<title>",
                                       "</title>",
                                       value,
                                       sizeof(value))) {
            hala_text__record_metadata_value(metadata, "tei_title", value);
            extracted += 1U;
        }
        if (hala_text__extract_between(utf8_text,
                                       "<author>",
                                       "</author>",
                                       value,
                                       sizeof(value))) {
            hala_text__record_metadata_value(metadata, "tei_author", value);
            extracted += 1U;
        }
        if (hala_text__extract_between(utf8_text,
                                       "<idno",
                                       "</idno>",
                                       value,
                                       sizeof(value))) {
            const char *gt = strchr(value, '>');
            if (gt != NULL) {
                memmove(value, gt + 1, strlen(gt + 1) + 1);
            }
            if (value[0] != '\0') {
                hala_text__record_metadata_value(metadata, "tei_document_id", value);
                extracted += 1U;
            }
        }
        if (hala_text__extract_between(utf8_text,
                                       "<note type=\"unit-declaration\">",
                                       "</note>",
                                       value,
                                       sizeof(value))) {
            hala_text__record_metadata_value(metadata, "unit_declaration", value);
            extracted += 1U;
        }
        if (hala_text__extract_between(utf8_text,
                                       "<note type=\"precision-declaration\">",
                                       "</note>",
                                       value,
                                       sizeof(value))) {
            hala_text__record_metadata_value(metadata, "precision_declaration", value);
            extracted += 1U;
        }
        return extracted;
    }
    if (hala_text__extract_between(utf8_text,
                                   "<meta-name>unit-declaration</meta-name>",
                                   "</meta-value>",
                                   value,
                                   sizeof(value))) {
        const char *gt = strchr(value, '>');
        if (gt != NULL) {
            memmove(value, gt + 1, strlen(gt + 1) + 1);
        }
        if (value[0] != '\0') {
            hala_text__record_metadata_value(metadata, "unit_declaration", value);
            extracted += 1U;
        }
    }
    if (hala_text__extract_between(utf8_text,
                                   "<meta-name>precision-declaration</meta-name>",
                                   "</meta-value>",
                                   value,
                                   sizeof(value))) {
        const char *gt = strchr(value, '>');
        if (gt != NULL) {
            memmove(value, gt + 1, strlen(gt + 1) + 1);
        }
        if (value[0] != '\0') {
            hala_text__record_metadata_value(metadata, "precision_declaration", value);
            extracted += 1U;
        }
    }
    return extracted;
}

int hala_text_extract_metadata_declarations(const char *utf8_text,
                                            hala_text_format_kind format_kind,
                                            hala_text_metadata *metadata,
                                            hala_text_diagnostic *diagnostics,
                                            size_t *diagnostic_count,
                                            size_t max_diagnostics) {
    size_t extracted = 0U;

    if (utf8_text == NULL || metadata == NULL) {
        return 0;
    }

    hala_text__set_structure_profile(metadata, format_kind);
    switch (format_kind) {
        case HALA_TEXT_FORMAT_TXT:
            extracted = hala_text__extract_txt_headers(utf8_text, metadata);
            break;
        case HALA_TEXT_FORMAT_CSV:
            extracted = hala_text__extract_csv_header(utf8_text, metadata);
            break;
        case HALA_TEXT_FORMAT_JSONL:
            extracted = hala_text__extract_jsonl_keys(utf8_text, metadata);
            break;
        case HALA_TEXT_FORMAT_XML:
        case HALA_TEXT_FORMAT_JATS:
        case HALA_TEXT_FORMAT_TEI:
            extracted = hala_text__extract_xml_metadata(utf8_text, format_kind, metadata);
            break;
        default:
            break;
    }

    if (extracted > 0U) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_METADATA_CAPTURED",
                             HALA_TEXT_SEVERITY_INFO,
                             "Structured metadata declarations were captured into the formal intake object",
                             "format",
                             hala_text_format_name(format_kind));
    }
    if ((format_kind == HALA_TEXT_FORMAT_XML ||
         format_kind == HALA_TEXT_FORMAT_JATS ||
         format_kind == HALA_TEXT_FORMAT_TEI) &&
        metadata->declared_encoding[0] == '\0') {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_DECLARED_ENCODING_MISSING",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Structured XML intake should carry an explicit declared encoding",
                             "format",
                             hala_text_format_name(format_kind));
    }
    return 1;
}

static void hala_text__init_acceptance_evaluation(hala_text_acceptance_evaluation *evaluation) {
    if (evaluation == NULL) {
        return;
    }
    memset(evaluation, 0, sizeof(*evaluation));
    evaluation->schema_version = HALA_TEXT_SCHEMA_VERSION;
    hala_text__copy_string(evaluation->version_tag,
                           sizeof(evaluation->version_tag),
                           HALA_TEXT_FOUNDATION_VERSION);
    evaluation->passed = 1;
}

static void hala_text__init_acceptance_suite_evaluation(
    hala_text_acceptance_suite_evaluation *evaluation,
    int public_only) {
    if (evaluation == NULL) {
        return;
    }
    memset(evaluation, 0, sizeof(*evaluation));
    evaluation->schema_version = HALA_TEXT_SCHEMA_VERSION;
    hala_text__copy_string(evaluation->version_tag,
                           sizeof(evaluation->version_tag),
                           HALA_TEXT_FOUNDATION_VERSION);
    evaluation->public_only = public_only ? 1 : 0;
    evaluation->passed = 1;
}

static void hala_text__init_acceptance_gate_report(
    hala_text_acceptance_gate_report *report,
    const hala_text_acceptance_gate *gate) {
    if (report == NULL) {
        return;
    }
    memset(report, 0, sizeof(*report));
    report->measured_value = NAN;
    if (gate == NULL) {
        return;
    }
    hala_text__copy_string(report->gate_id, sizeof(report->gate_id), gate->gate_id);
    report->dimension = gate->dimension;
    hala_text__copy_string(report->metric_id, sizeof(report->metric_id), gate->metric_id);
    hala_text__copy_string(report->comparator, sizeof(report->comparator), gate->comparator);
    report->threshold = gate->threshold;
    hala_text__copy_string(report->unit, sizeof(report->unit), gate->unit);
    hala_text__copy_string(report->evidence_assets,
                           sizeof(report->evidence_assets),
                           gate->evidence_assets);
}

static int hala_text__append_acceptance_gate_report(
    hala_text_acceptance_suite_evaluation *evaluation,
    const hala_text_acceptance_gate *gate,
    int has_measured_value,
    double measured_value,
    int passed) {
    hala_text_acceptance_gate_report *report;

    if (evaluation == NULL || gate == NULL ||
        evaluation->gate_report_count >= HALA_TEXT_MAX_ACCEPTANCE_GATE_REPORTS) {
        return 0;
    }

    report = &evaluation->gate_reports[evaluation->gate_report_count];
    hala_text__init_acceptance_gate_report(report, gate);
    if (has_measured_value) {
        report->measured_value = measured_value;
    }
    report->passed = passed ? 1 : 0;
    evaluation->gate_report_count += 1U;
    return 1;
}

static int hala_text__validate_utf8_sequence(const unsigned char *bytes,
                                             size_t size,
                                             size_t *lead_bytes,
                                             size_t *suspicious_bytes) {
    size_t index = 0;

    if (lead_bytes != NULL) {
        *lead_bytes = 0;
    }
    if (suspicious_bytes != NULL) {
        *suspicious_bytes = 0;
    }

    while (index < size) {
        unsigned char byte = bytes[index];
        size_t need = 0;

        if (byte <= 0x7FU) {
            index += 1;
            continue;
        }
        if (lead_bytes != NULL) {
            *lead_bytes += 1;
        }
        if (byte >= 0xC2U && byte <= 0xDFU) {
            need = 1;
        } else if (byte == 0xE0U) {
            need = 2;
            if (index + 2 >= size || bytes[index + 1] < 0xA0U || bytes[index + 1] > 0xBFU) {
                need = 0;
            }
        } else if ((byte >= 0xE1U && byte <= 0xECU) || byte == 0xEEU || byte == 0xEFU) {
            need = 2;
        } else if (byte == 0xEDU) {
            need = 2;
            if (index + 2 >= size || bytes[index + 1] < 0x80U || bytes[index + 1] > 0x9FU) {
                need = 0;
            }
        } else if (byte == 0xF0U) {
            need = 3;
            if (index + 3 >= size || bytes[index + 1] < 0x90U || bytes[index + 1] > 0xBFU) {
                need = 0;
            }
        } else if (byte >= 0xF1U && byte <= 0xF3U) {
            need = 3;
        } else if (byte == 0xF4U) {
            need = 3;
            if (index + 3 >= size || bytes[index + 1] < 0x80U || bytes[index + 1] > 0x8FU) {
                need = 0;
            }
        }

        if (need == 0 || index + need >= size) {
            if (suspicious_bytes != NULL) {
                *suspicious_bytes += 1;
            }
            index += 1;
            continue;
        }
        while (need > 0) {
            unsigned char continuation = bytes[index + need];
            if ((continuation & 0xC0U) != 0x80U) {
                if (suspicious_bytes != NULL) {
                    *suspicious_bytes += 1;
                }
                break;
            }
            need -= 1;
        }
        if (need > 0) {
            index += 1;
            continue;
        }
        if (byte >= 0xC2U && byte <= 0xDFU) {
            index += 2;
        } else if (byte <= 0xEFU) {
            index += 3;
        } else {
            index += 4;
        }
    }
    return suspicious_bytes == NULL || *suspicious_bytes == 0;
}

static int hala_text__decode_utf8_next(const unsigned char *bytes,
                                       size_t size,
                                       size_t offset,
                                       uint32_t *codepoint,
                                       size_t *consumed) {
    unsigned char byte;

    if (offset >= size || codepoint == NULL || consumed == NULL) {
        return 0;
    }
    byte = bytes[offset];
    if (byte <= 0x7FU) {
        *codepoint = (uint32_t) byte;
        *consumed = 1;
        return 1;
    }
    if (byte >= 0xC2U && byte <= 0xDFU &&
        offset + 1 < size &&
        (bytes[offset + 1] & 0xC0U) == 0x80U) {
        *codepoint = ((uint32_t) (byte & 0x1FU) << 6) |
                     (uint32_t) (bytes[offset + 1] & 0x3FU);
        *consumed = 2;
        return 1;
    }
    if (byte >= 0xE0U && byte <= 0xEFU &&
        offset + 2 < size &&
        (bytes[offset + 1] & 0xC0U) == 0x80U &&
        (bytes[offset + 2] & 0xC0U) == 0x80U) {
        uint32_t value = ((uint32_t) (byte & 0x0FU) << 12) |
                         ((uint32_t) (bytes[offset + 1] & 0x3FU) << 6) |
                         (uint32_t) (bytes[offset + 2] & 0x3FU);
        if ((byte == 0xE0U && bytes[offset + 1] < 0xA0U) ||
            (byte == 0xEDU && bytes[offset + 1] > 0x9FU) ||
            value < 0x800U ||
            (value >= 0xD800U && value <= 0xDFFFU)) {
            return 0;
        }
        *codepoint = value;
        *consumed = 3;
        return 1;
    }
    if (byte >= 0xF0U && byte <= 0xF4U &&
        offset + 3 < size &&
        (bytes[offset + 1] & 0xC0U) == 0x80U &&
        (bytes[offset + 2] & 0xC0U) == 0x80U &&
        (bytes[offset + 3] & 0xC0U) == 0x80U) {
        uint32_t value = ((uint32_t) (byte & 0x07U) << 18) |
                         ((uint32_t) (bytes[offset + 1] & 0x3FU) << 12) |
                         ((uint32_t) (bytes[offset + 2] & 0x3FU) << 6) |
                         (uint32_t) (bytes[offset + 3] & 0x3FU);
        if ((byte == 0xF0U && bytes[offset + 1] < 0x90U) ||
            (byte == 0xF4U && bytes[offset + 1] > 0x8FU) ||
            value < 0x10000U ||
            value > 0x10FFFFU) {
            return 0;
        }
        *codepoint = value;
        *consumed = 4;
        return 1;
    }
    return 0;
}

static size_t hala_text__invalid_utf8_sequence_length(const unsigned char *bytes,
                                                      size_t size,
                                                      size_t offset) {
    unsigned char byte;
    size_t expected = 0U;
    size_t index;

    if (bytes == NULL || offset >= size) {
        return 1U;
    }
    byte = bytes[offset];
    if (byte >= 0xC2U && byte <= 0xDFU) {
        expected = 2U;
    } else if (byte >= 0xE0U && byte <= 0xEFU) {
        expected = 3U;
    } else if (byte >= 0xF0U && byte <= 0xF4U) {
        expected = 4U;
    } else {
        return 1U;
    }
    if (offset + expected > size) {
        return 1U;
    }
    for (index = 1U; index < expected; ++index) {
        if ((bytes[offset + index] & 0xC0U) != 0x80U) {
            return 1U;
        }
    }
    return expected;
}

static int hala_text__decode_utf16(const unsigned char *bytes,
                                   size_t size,
                                   size_t offset,
                                   int big_endian,
                                   uint32_t *codepoint,
                                   size_t *consumed) {
    uint16_t first;
    uint16_t second;

    if (offset + 1 >= size || codepoint == NULL || consumed == NULL) {
        return 0;
    }
    if (big_endian) {
        first = (uint16_t) (((uint16_t) bytes[offset] << 8) | bytes[offset + 1]);
    } else {
        first = (uint16_t) (((uint16_t) bytes[offset + 1] << 8) | bytes[offset]);
    }
    if (first >= 0xD800U && first <= 0xDBFFU) {
        if (offset + 3 >= size) {
            return 0;
        }
        if (big_endian) {
            second = (uint16_t) (((uint16_t) bytes[offset + 2] << 8) | bytes[offset + 3]);
        } else {
            second = (uint16_t) (((uint16_t) bytes[offset + 3] << 8) | bytes[offset + 2]);
        }
        if (second < 0xDC00U || second > 0xDFFFU) {
            return 0;
        }
        *codepoint = 0x10000U + (((uint32_t) (first - 0xD800U)) << 10) +
                     (uint32_t) (second - 0xDC00U);
        *consumed = 4;
        return 1;
    }
    if (first >= 0xDC00U && first <= 0xDFFFU) {
        return 0;
    }
    *codepoint = (uint32_t) first;
    *consumed = 2;
    return 1;
}

static int hala_text__utf16_heuristic_codepoint_is_text(uint32_t codepoint) {
    if (codepoint == '\t' || codepoint == '\n' || codepoint == '\r') {
        return 1;
    }
    if (codepoint < 0x20U || codepoint == 0x7FU ||
        (codepoint >= 0x80U && codepoint <= 0x9FU)) {
        return 0;
    }
    if (codepoint >= 0xD800U && codepoint <= 0xDFFFU) {
        return 0;
    }
    if (codepoint > 0x10FFFFU) {
        return 0;
    }
    if (codepoint >= 0xFDD0U && codepoint <= 0xFDEFU) {
        return 0;
    }
    if ((codepoint & 0xFFFFU) == 0xFFFEU || (codepoint & 0xFFFFU) == 0xFFFFU) {
        return 0;
    }
    return 1;
}

static int hala_text__utf16_heuristic_text_side_is_plausible(const unsigned char *bytes,
                                                             size_t byte_count,
                                                             int big_endian) {
    size_t offset = 0U;
    size_t codepoint_count = 0U;

    if (bytes == NULL || byte_count < 4U || (byte_count & 1U) != 0U) {
        return 0;
    }
    while (offset < byte_count) {
        uint32_t codepoint = 0U;
        size_t consumed = 0U;

        if (!hala_text__decode_utf16(bytes,
                                     byte_count,
                                     offset,
                                     big_endian,
                                     &codepoint,
                                     &consumed) ||
            consumed == 0U ||
            !hala_text__utf16_heuristic_codepoint_is_text(codepoint)) {
            return 0;
        }
        offset += consumed;
        codepoint_count += 1U;
    }
    return codepoint_count >= 2U;
}

int hala_text_detect_encoding(const unsigned char *bytes,
                              size_t byte_count,
                              hala_text_encoding_probe *out_probe) {
    size_t index;
    size_t even_nulls = 0;
    size_t odd_nulls = 0;
    size_t cp1252_bytes = 0;
    int all_ascii = 1;

    if (bytes == NULL || out_probe == NULL) {
        return 0;
    }

    hala_text__reset_probe(out_probe);

    if (byte_count >= 3 && bytes[0] == 0xEFU && bytes[1] == 0xBBU && bytes[2] == 0xBFU) {
        int valid_tail = 1;

        out_probe->detected_encoding = HALA_TEXT_ENCODING_UTF8_BOM;
        out_probe->confidence = 1.0;
        out_probe->has_bom = 1;
        if (byte_count > 3U) {
            valid_tail = hala_text__validate_utf8_sequence(bytes + 3U,
                                                           byte_count - 3U,
                                                           &out_probe->lead_bytes,
                                                           &out_probe->suspicious_bytes);
        }
        out_probe->valid_utf8 = valid_tail;
        hala_text__push_diag(out_probe->diagnostics,
                             &out_probe->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_UTF8_BOM",
                             HALA_TEXT_SEVERITY_INFO,
                             "UTF-8 BOM detected and scheduled for stripping",
                             "encoding",
                             "utf-8-sig");
        if (!valid_tail) {
            hala_text__push_diag(out_probe->diagnostics,
                                 &out_probe->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_UTF8_BOM_INVALID_TAIL",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "UTF-8 BOM was present but the trailing byte stream requires repair",
                                 "encoding",
                                 "utf-8-sig");
        }
        return 1;
    }
    if (byte_count >= 2 && bytes[0] == 0xFFU && bytes[1] == 0xFEU) {
        out_probe->detected_encoding = HALA_TEXT_ENCODING_UTF16_LE;
        out_probe->confidence = 1.0;
        out_probe->has_bom = 1;
        out_probe->probable_utf16 = 1;
        hala_text__push_diag(out_probe->diagnostics,
                             &out_probe->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_UTF16_LE_BOM",
                             HALA_TEXT_SEVERITY_INFO,
                             "UTF-16LE BOM detected",
                             "encoding",
                             "utf-16-le");
        return 1;
    }
    if (byte_count >= 2 && bytes[0] == 0xFEU && bytes[1] == 0xFFU) {
        out_probe->detected_encoding = HALA_TEXT_ENCODING_UTF16_BE;
        out_probe->confidence = 1.0;
        out_probe->has_bom = 1;
        out_probe->probable_utf16 = 1;
        hala_text__push_diag(out_probe->diagnostics,
                             &out_probe->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_UTF16_BE_BOM",
                             HALA_TEXT_SEVERITY_INFO,
                             "UTF-16BE BOM detected",
                             "encoding",
                             "utf-16-be");
        return 1;
    }

    for (index = 0; index < byte_count; ++index) {
        unsigned char byte = bytes[index];
        if (byte == 0x00U) {
            out_probe->null_bytes += 1;
            if ((index & 1U) == 0U) {
                even_nulls += 1;
            } else {
                odd_nulls += 1;
            }
        }
        if ((byte < 0x20U && byte != '\n' && byte != '\r' && byte != '\t') || byte == 0x7FU) {
            out_probe->control_bytes += 1;
        }
        if (byte >= 0x80U) {
            all_ascii = 0;
        }
        if (hala_text__is_cp1252_special(byte)) {
            cp1252_bytes += 1;
        }
    }

    if (out_probe->null_bytes >= (byte_count + 1U) / 2U && out_probe->null_bytes > 0U) {
        hala_text_encoding_kind utf16_candidate = HALA_TEXT_ENCODING_UNKNOWN;

        if (odd_nulls >= even_nulls * 2U) {
            utf16_candidate = HALA_TEXT_ENCODING_UTF16_LE;
        } else if (even_nulls >= odd_nulls * 2U) {
            utf16_candidate = HALA_TEXT_ENCODING_UTF16_BE;
        }
        if (utf16_candidate != HALA_TEXT_ENCODING_UNKNOWN &&
            hala_text__utf16_heuristic_text_side_is_plausible(
                bytes,
                byte_count,
                utf16_candidate == HALA_TEXT_ENCODING_UTF16_BE)) {
            out_probe->probable_utf16 = 1;
            out_probe->detected_encoding = utf16_candidate;
            out_probe->confidence = 0.86;
            hala_text__push_diag(out_probe->diagnostics,
                                 &out_probe->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_UTF16_HEURISTIC",
                                 HALA_TEXT_SEVERITY_INFO,
                                 "UTF-16 was inferred from alternating NUL bytes",
                                 "encoding",
                                 hala_text_encoding_name(out_probe->detected_encoding));
            return 1;
        }
    }

    if (all_ascii) {
        out_probe->detected_encoding = HALA_TEXT_ENCODING_ASCII;
        out_probe->confidence = 0.99;
        out_probe->valid_utf8 = 1;
        return 1;
    }

    out_probe->valid_utf8 = hala_text__validate_utf8_sequence(bytes,
                                                              byte_count,
                                                              &out_probe->lead_bytes,
                                                              &out_probe->suspicious_bytes);
    if (out_probe->valid_utf8) {
        out_probe->detected_encoding = HALA_TEXT_ENCODING_UTF8;
        out_probe->confidence = out_probe->lead_bytes > 0 ? 0.98 : 0.90;
        return 1;
    }

    if (cp1252_bytes > 0U) {
        out_probe->detected_encoding = HALA_TEXT_ENCODING_CP1252;
        out_probe->confidence = 0.68;
        hala_text__push_diag(out_probe->diagnostics,
                             &out_probe->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_CP1252_FALLBACK",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Byte stream is not valid UTF-8; CP1252 fallback was selected",
                             "encoding",
                             "cp1252");
        return 1;
    }

    out_probe->detected_encoding = HALA_TEXT_ENCODING_LATIN1;
    out_probe->confidence = 0.55;
    hala_text__push_diag(out_probe->diagnostics,
                         &out_probe->diagnostics_count,
                         HALA_TEXT_MAX_DIAGNOSTICS,
                         "HALA_TEXT_LATIN1_FALLBACK",
                         HALA_TEXT_SEVERITY_WARNING,
                         "Byte stream is not valid UTF-8; Latin-1 fallback was selected",
                         "encoding",
                         "latin-1");
    return 1;
}

int hala_text_normalize_utf8(const unsigned char *bytes,
                             size_t byte_count,
                             hala_text_encoding_kind encoding,
                             hala_text_format_kind format_kind,
                             char *out_utf8,
                             size_t out_capacity,
                             hala_text_normalization_report *out_report) {
    hala_text__utf8_builder builder;
    size_t index = 0;

    if (bytes == NULL || out_utf8 == NULL || out_capacity == 0 || out_report == NULL) {
        return 0;
    }

    hala_text__reset_report(out_report);
    memset(out_utf8, 0, out_capacity);
    builder.buffer = out_utf8;
    builder.capacity = out_capacity;
    builder.size = 0;
    builder.report = out_report;
    builder.last_was_cr = 0;
    builder.emitted_data = 0;

    if (encoding == HALA_TEXT_ENCODING_UTF8_BOM && byte_count >= 3U) {
        index = 3U;
        out_report->stripped_bom += 1U;
    } else if ((encoding == HALA_TEXT_ENCODING_UTF16_LE ||
                encoding == HALA_TEXT_ENCODING_UTF16_BE) &&
               byte_count >= 2U &&
               ((bytes[0] == 0xFFU && bytes[1] == 0xFEU) ||
                (bytes[0] == 0xFEU && bytes[1] == 0xFFU))) {
        index = 2U;
        out_report->stripped_bom += 1U;
    }

    switch (encoding) {
        case HALA_TEXT_ENCODING_ASCII:
        case HALA_TEXT_ENCODING_LATIN1:
        case HALA_TEXT_ENCODING_CP1252:
            while (index < byte_count) {
                uint32_t codepoint = encoding == HALA_TEXT_ENCODING_CP1252
                    ? hala_text__cp1252_codepoint(bytes[index])
                    : (uint32_t) bytes[index];
                if (!hala_text__emit_normalized_codepoint(&builder, codepoint)) {
                    return 0;
                }
                index += 1;
            }
            break;
        case HALA_TEXT_ENCODING_UTF8:
        case HALA_TEXT_ENCODING_UTF8_BOM:
            while (index < byte_count) {
                uint32_t codepoint = 0;
                size_t consumed = 0;
                if (!hala_text__decode_utf8_next(bytes, byte_count, index, &codepoint, &consumed)) {
                    consumed = hala_text__invalid_utf8_sequence_length(bytes, byte_count, index);
                    out_report->repaired_units += 1U;
                    codepoint = 0xFFFDU;
                    hala_text__push_diag(out_report->diagnostics,
                                         &out_report->diagnostics_count,
                                         HALA_TEXT_MAX_DIAGNOSTICS,
                                         "HALA_TEXT_UTF8_REPAIR",
                                         HALA_TEXT_SEVERITY_WARNING,
                                         "Invalid UTF-8 byte sequence was repaired with a replacement character",
                                         "encoding",
                                         "utf-8");
                }
                if (!hala_text__emit_normalized_codepoint(&builder, codepoint)) {
                    return 0;
                }
                index += consumed;
            }
            break;
        case HALA_TEXT_ENCODING_UTF16_LE:
        case HALA_TEXT_ENCODING_UTF16_BE:
            while (index < byte_count) {
                uint32_t codepoint = 0;
                size_t consumed = 0;
                if (!hala_text__decode_utf16(bytes,
                                             byte_count,
                                             index,
                                             encoding == HALA_TEXT_ENCODING_UTF16_BE,
                                             &codepoint,
                                             &consumed)) {
                    out_report->repaired_units += 1U;
                    codepoint = 0xFFFDU;
                    consumed = index + 1U < byte_count ? 2U : 1U;
                    hala_text__push_diag(out_report->diagnostics,
                                         &out_report->diagnostics_count,
                                         HALA_TEXT_MAX_DIAGNOSTICS,
                                         "HALA_TEXT_UTF16_REPAIR",
                                         HALA_TEXT_SEVERITY_WARNING,
                                         "Invalid UTF-16 code unit was repaired",
                                         "encoding",
                                         hala_text_encoding_name(encoding));
                }
                if (!hala_text__emit_normalized_codepoint(&builder, codepoint)) {
                    return 0;
                }
                index += consumed;
            }
            break;
        default:
            return 0;
    }

    if (builder.last_was_cr) {
        builder.last_was_cr = 0;
    }
    out_utf8[builder.size] = '\0';
    hala_text__finalize_report(out_report, out_utf8, format_kind);
    return 1;
}

int hala_text_scan_document_buffer(const unsigned char *bytes,
                                   size_t byte_count,
                                   const char *document_id,
                                   const char *asset_path,
                                   hala_text_metadata *out_metadata,
                                   hala_text_encoding_probe *out_probe,
                                   hala_text_normalization_report *out_report,
                                   char *out_utf8,
                                   size_t out_capacity) {
    hala_text_format_kind format_kind;
    char detection_action[HALA_TEXT_MAX_LABEL];

    if (bytes == NULL || out_metadata == NULL || out_probe == NULL ||
        out_report == NULL || out_utf8 == NULL) {
        return 0;
    }

    hala_text_init_metadata(out_metadata);
    if (!hala_text_detect_encoding(bytes, byte_count, out_probe)) {
        return 0;
    }

    format_kind = hala_text_format_from_path(asset_path);
    if (!hala_text_normalize_utf8(bytes,
                                  byte_count,
                                  out_probe->detected_encoding,
                                  format_kind,
                                  out_utf8,
                                  out_capacity,
                                  out_report)) {
        return 0;
    }

    format_kind = hala_text__refine_xml_format(out_utf8, format_kind);
    out_metadata->format_kind = format_kind;
    out_metadata->source_encoding = out_probe->detected_encoding;
    out_metadata->byte_count = (uint64_t) byte_count;
    out_metadata->codepoint_count = (uint64_t) out_report->codepoint_count;
    out_metadata->line_count = (uint64_t) out_report->line_count;
    out_metadata->record_count = (uint64_t) out_report->record_count;
    out_metadata->content_hash_fnv1a = hala_text_fnv1a64((const unsigned char *) out_utf8,
                                                         out_report->utf8_size);
    out_metadata->repair_count = (uint64_t) (out_report->repaired_units + out_report->dropped_controls);
    out_metadata->normalized_to_utf8 = 1;
    out_metadata->had_repair = out_report->repaired_units > 0U || out_report->dropped_controls > 0U;
    hala_text__copy_string(out_metadata->document_id,
                           sizeof(out_metadata->document_id),
                           document_id != NULL ? document_id : "text_document");
    hala_text__copy_string(out_metadata->asset_path,
                           sizeof(out_metadata->asset_path),
                           asset_path != NULL ? asset_path : "");
    hala_text__copy_string(out_metadata->corpus_id,
                           sizeof(out_metadata->corpus_id),
                           document_id != NULL ? document_id : "text_document");
    hala_text__copy_string(out_metadata->source_uri,
                           sizeof(out_metadata->source_uri),
                           asset_path != NULL ? asset_path : "");
    hala_text__copy_string(out_metadata->language_hint,
                           sizeof(out_metadata->language_hint),
                           "und");
    hala_text__append_normalization_action(out_metadata, "normalize:utf8");
    snprintf(detection_action,
             sizeof(detection_action),
             "detect:%s",
             hala_text_encoding_name(out_probe->detected_encoding));
    hala_text__append_normalization_action(out_metadata, detection_action);
    if (out_report->stripped_bom > 0U) {
        hala_text__append_normalization_action(out_metadata, "strip:bom");
    }
    if (out_report->normalized_newlines > 0U) {
        hala_text__append_normalization_action(out_metadata, "normalize:newlines");
    }
    if (out_report->dropped_controls > 0U) {
        hala_text__append_normalization_action(out_metadata, "drop:controls");
    }
    if (out_report->repaired_units > 0U) {
        hala_text__append_normalization_action(out_metadata, "repair:code_units");
    }
    if (format_kind == HALA_TEXT_FORMAT_CSV) {
        hala_text__copy_string(out_metadata->media_type, sizeof(out_metadata->media_type), "text/csv");
    } else if (format_kind == HALA_TEXT_FORMAT_JSONL) {
        hala_text__copy_string(out_metadata->media_type,
                               sizeof(out_metadata->media_type),
                               "application/x-ndjson");
    } else if (format_kind == HALA_TEXT_FORMAT_XML ||
               format_kind == HALA_TEXT_FORMAT_JATS ||
               format_kind == HALA_TEXT_FORMAT_TEI) {
        hala_text__copy_string(out_metadata->media_type,
                               sizeof(out_metadata->media_type),
                               "application/xml");
        hala_text__copy_string(out_metadata->workspace_object_kind,
                               sizeof(out_metadata->workspace_object_kind),
                               "structured_text_intake_report");
    } else {
        hala_text__copy_string(out_metadata->media_type, sizeof(out_metadata->media_type), "text/plain");
    }
    if (!hala_text_extract_metadata_declarations(out_utf8,
                                                 format_kind,
                                                 out_metadata,
                                                 out_report->diagnostics,
                                                 &out_report->diagnostics_count,
                                                 HALA_TEXT_MAX_DIAGNOSTICS)) {
        return 0;
    }
    if (format_kind == HALA_TEXT_FORMAT_JATS ||
        format_kind == HALA_TEXT_FORMAT_TEI ||
        format_kind == HALA_TEXT_FORMAT_XML) {
        hala_text__append_normalization_action(out_metadata, "extract:xml_declarations");
    } else if (format_kind == HALA_TEXT_FORMAT_CSV) {
        hala_text__append_normalization_action(out_metadata, "extract:csv_header");
    } else if (format_kind == HALA_TEXT_FORMAT_JSONL) {
        hala_text__append_normalization_action(out_metadata, "extract:jsonl_keys");
    } else if (format_kind == HALA_TEXT_FORMAT_TXT) {
        hala_text__append_normalization_action(out_metadata, "extract:txt_headers");
    }
    return 1;
}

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
                                 size_t max_diagnostics) {
    char derived_document_id[HALA_TEXT_MAX_ID];
    const char *resolved_document_id = document_id;
    size_t file_diagnostic_count = 0U;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (asset_path == NULL || buffer == NULL || out_metadata == NULL || out_probe == NULL ||
        out_report == NULL || out_utf8 == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_SCAN_FILE_ARGUMENT",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Document file scan requires path, reusable buffer, metadata, probe, report, and UTF-8 output",
                             "asset_path",
                             asset_path != NULL ? asset_path : "");
        return 0;
    }

    if (!hala_text_read_file(asset_path,
                             buffer,
                             diagnostics,
                             &file_diagnostic_count,
                             max_diagnostics)) {
        if (diagnostic_count != NULL) {
            *diagnostic_count = file_diagnostic_count;
        }
        return 0;
    }
    if (diagnostic_count != NULL) {
        *diagnostic_count = file_diagnostic_count;
    }

    if (resolved_document_id == NULL || resolved_document_id[0] == '\0') {
        hala_text__derive_document_id(asset_path,
                                      derived_document_id,
                                      sizeof(derived_document_id));
        resolved_document_id = derived_document_id;
    }

    if (!hala_text_scan_document_buffer(buffer->data,
                                        buffer->size,
                                        resolved_document_id,
                                        asset_path,
                                        out_metadata,
                                        out_probe,
                                        out_report,
                                        out_utf8,
                                        out_capacity)) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_SCAN_FILE_FAILED",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Document file could not be normalized into the frozen text intake object",
                             "asset_path",
                             asset_path);
        return 0;
    }

    hala_text__append_diags(diagnostics,
                            diagnostic_count,
                            max_diagnostics,
                            out_probe->diagnostics,
                            out_probe->diagnostics_count);
    hala_text__append_diags(diagnostics,
                            diagnostic_count,
                            max_diagnostics,
                            out_report->diagnostics,
                            out_report->diagnostics_count);
    return 1;
}

int hala_text_build_intake_report(const hala_text_metadata *metadata,
                                  const hala_text_encoding_probe *probe,
                                  const hala_text_normalization_report *normalization,
                                  const char *normalized_text,
                                  hala_text_intake_report *out_report) {
    if (metadata == NULL || probe == NULL || normalization == NULL || out_report == NULL) {
        return 0;
    }

    hala_text_init_intake_report(out_report);
    hala_text__copy_string(out_report->version_tag,
                           sizeof(out_report->version_tag),
                           metadata->version_tag);
    hala_text__copy_string(out_report->document_id,
                           sizeof(out_report->document_id),
                           metadata->document_id);
    hala_text__copy_string(out_report->asset_path,
                           sizeof(out_report->asset_path),
                           metadata->asset_path);
    out_report->format_kind = metadata->format_kind;
    out_report->source_encoding = metadata->source_encoding;
    out_report->normalized_encoding =
        metadata->normalized_to_utf8 ? HALA_TEXT_ENCODING_UTF8 : HALA_TEXT_ENCODING_UNKNOWN;
    hala_text__copy_string(out_report->declared_encoding,
                           sizeof(out_report->declared_encoding),
                           metadata->declared_encoding);
    out_report->byte_count = metadata->byte_count;
    out_report->character_count = metadata->codepoint_count;
    out_report->line_count = metadata->line_count;
    out_report->record_count = metadata->record_count;
    out_report->content_hash_fnv1a = metadata->content_hash_fnv1a;
    out_report->repair_count = metadata->repair_count;
    hala_text__copy_string(out_report->structure_profile,
                           sizeof(out_report->structure_profile),
                           metadata->structure_profile);
    hala_text__copy_string(out_report->metadata_fields,
                           sizeof(out_report->metadata_fields),
                           metadata->metadata_fields);
    hala_text__copy_string(out_report->metadata_declarations,
                           sizeof(out_report->metadata_declarations),
                           metadata->declaration_digest);
    hala_text__copy_string(out_report->normalization_actions,
                           sizeof(out_report->normalization_actions),
                           metadata->normalization_actions);
    hala_text__copy_string(out_report->workspace_object_kind,
                           sizeof(out_report->workspace_object_kind),
                           metadata->workspace_object_kind);
    hala_text__copy_string(out_report->workflow_lane,
                           sizeof(out_report->workflow_lane),
                           metadata->scheduler_lane);
    hala_text__copy_string(out_report->project_space_family,
                           sizeof(out_report->project_space_family),
                           metadata->project_space_family);
    out_report->normalized_text = normalized_text != NULL ? normalized_text : "";
    out_report->normalized_text_size = normalization->utf8_size;

    hala_text__append_diags(out_report->diagnostics,
                            &out_report->diagnostics_count,
                            HALA_TEXT_MAX_DIAGNOSTICS,
                            probe->diagnostics,
                            probe->diagnostics_count);
    hala_text__append_diags(out_report->diagnostics,
                            &out_report->diagnostics_count,
                            HALA_TEXT_MAX_DIAGNOSTICS,
                            normalization->diagnostics,
                            normalization->diagnostics_count);
    hala_text__push_diag(out_report->diagnostics,
                         &out_report->diagnostics_count,
                         HALA_TEXT_MAX_DIAGNOSTICS,
                         "HALA_TEXT_INTAKE_REPORT_READY",
                         HALA_TEXT_SEVERITY_INFO,
                         "Frozen text intake report was materialized from scan outputs",
                         "document_id",
                         out_report->document_id);
    return 1;
}

int hala_text_scan_intake_report_file(const char *asset_path,
                                      const char *document_id,
                                      hala_text_file_buffer *buffer,
                                      hala_text_intake_report *out_report,
                                      char *out_utf8,
                                      size_t out_capacity,
                                      hala_text_diagnostic *diagnostics,
                                      size_t *diagnostic_count,
                                      size_t max_diagnostics) {
    hala_text_metadata metadata;
    hala_text_encoding_probe probe;
    hala_text_normalization_report normalization;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (asset_path == NULL || buffer == NULL || out_report == NULL || out_utf8 == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_INTAKE_REPORT_ARGUMENT",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Frozen intake report scan requires path, reusable buffer, report, and UTF-8 output",
                             "asset_path",
                             asset_path != NULL ? asset_path : "");
        return 0;
    }

    memset(&metadata, 0, sizeof(metadata));
    memset(&probe, 0, sizeof(probe));
    memset(&normalization, 0, sizeof(normalization));
    if (!hala_text_scan_document_file(asset_path,
                                      document_id,
                                      buffer,
                                      &metadata,
                                      &probe,
                                      &normalization,
                                      out_utf8,
                                      out_capacity,
                                      diagnostics,
                                      diagnostic_count,
                                      max_diagnostics)) {
        return 0;
    }
    if (!hala_text_build_intake_report(&metadata,
                                       &probe,
                                       &normalization,
                                       out_utf8,
                                       out_report)) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_INTAKE_REPORT_BUILD_FAILED",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Document scan outputs could not be mapped into the frozen text intake report",
                             "asset_path",
                             asset_path);
        return 0;
    }
    return 1;
}

int hala_text_scan_corpus_catalog_entry_intake_report(
    const hala_text_corpus_catalog_entry *entry,
    hala_text_file_buffer *buffer,
    hala_text_intake_report *out_report,
    char *out_utf8,
    size_t out_capacity,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics) {
    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_INTAKE_REPORT_CATALOG_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Frozen intake report scan requires a corpus catalog entry",
                             "object",
                             "text_corpus_catalog_entry");
        return 0;
    }

    return hala_text_scan_intake_report_file(entry->asset_path,
                                             entry->corpus_id,
                                             buffer,
                                             out_report,
                                             out_utf8,
                                             out_capacity,
                                             diagnostics,
                                             diagnostic_count,
                                             max_diagnostics);
}

int hala_text_scan_corpus_id_intake_report(const char *corpus_id,
                                           hala_text_file_buffer *buffer,
                                           hala_text_intake_report *out_report,
                                           char *out_utf8,
                                           size_t out_capacity,
                                           hala_text_diagnostic *diagnostics,
                                           size_t *diagnostic_count,
                                           size_t max_diagnostics) {
    const hala_text_corpus_catalog_entry *entry = NULL;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (corpus_id == NULL || corpus_id[0] == '\0') {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_INTAKE_REPORT_CATALOG_ID_ARGUMENT",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Frozen intake report scan requires a non-empty corpus id",
                             "corpus_id",
                             corpus_id != NULL ? corpus_id : "");
        return 0;
    }

    entry = hala_text__find_catalog_entry_by_id(corpus_id);
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_INTAKE_REPORT_CATALOG_MISSING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Corpus catalog entry could not be resolved for intake report scan",
                             "corpus_id",
                             corpus_id);
        return 0;
    }

    return hala_text_scan_corpus_catalog_entry_intake_report(entry,
                                                             buffer,
                                                             out_report,
                                                             out_utf8,
                                                             out_capacity,
                                                             diagnostics,
                                                             diagnostic_count,
                                                             max_diagnostics);
}

int hala_text_scan_corpus_catalog_entry(const hala_text_corpus_catalog_entry *entry,
                                        hala_text_file_buffer *buffer,
                                        hala_text_metadata *out_metadata,
                                        hala_text_encoding_probe *out_probe,
                                        hala_text_normalization_report *out_report,
                                        char *out_utf8,
                                        size_t out_capacity,
                                        hala_text_diagnostic *diagnostics,
                                        size_t *diagnostic_count,
                                        size_t max_diagnostics) {
    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_SCAN_CATALOG_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Corpus catalog entry pointer is null",
                             "object",
                             "text_corpus_catalog_entry");
        return 0;
    }
    if (!hala_text_scan_document_file(entry->asset_path,
                                      entry->corpus_id,
                                      buffer,
                                      out_metadata,
                                      out_probe,
                                      out_report,
                                      out_utf8,
                                      out_capacity,
                                      diagnostics,
                                      diagnostic_count,
                                      max_diagnostics)) {
        return 0;
    }
    if (entry->format_hint != HALA_TEXT_FORMAT_UNKNOWN &&
        !hala_text__format_is_compatible(entry->format_hint, out_metadata->format_kind)) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CATALOG_FORMAT_MISMATCH",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Corpus catalog format hint does not match observed intake format",
                             "corpus_id",
                             entry->corpus_id);
    }
    if (entry->encoding_hint != HALA_TEXT_ENCODING_UNKNOWN &&
        !hala_text_encoding_is_compatible(entry->encoding_hint, out_metadata->source_encoding)) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CATALOG_ENCODING_MISMATCH",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Corpus catalog encoding hint does not match observed intake encoding",
                             "corpus_id",
                             entry->corpus_id);
    }
    if (entry->metadata_fields[0] != '\0') {
        char missing_fields[HALA_TEXT_MAX_CONTEXT_VALUE];
        char unexpected_fields[HALA_TEXT_MAX_CONTEXT_VALUE];
        size_t missing_count;
        size_t unexpected_count;

        memset(missing_fields, 0, sizeof(missing_fields));
        memset(unexpected_fields, 0, sizeof(unexpected_fields));

        missing_count = hala_text__csv_collect_difference(entry->metadata_fields,
                                                          out_metadata->metadata_fields,
                                                          missing_fields,
                                                          sizeof(missing_fields));
        unexpected_count = hala_text__csv_collect_difference(out_metadata->metadata_fields,
                                                             entry->metadata_fields,
                                                             unexpected_fields,
                                                             sizeof(unexpected_fields));

        if (missing_count > 0U) {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_METADATA_MISSING",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Corpus catalog metadata fields are not fully materialized in the observed intake report",
                                 "missing_fields",
                                 missing_fields);
        }
        if (missing_count == 0U &&
            unexpected_count == 0U &&
            out_metadata->metadata_fields[0] != '\0' &&
            !hala_text__csv_sequence_matches(entry->metadata_fields, out_metadata->metadata_fields)) {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_METADATA_ORDER_DRIFT",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Corpus catalog metadata field order does not match the observed intake report order",
                                 "corpus_id",
                                 entry->corpus_id);
        }
        if (strcmp(entry->status, "public") == 0 && unexpected_count > 0U) {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_METADATA_DRIFT",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Public corpus intake report exposes metadata fields outside the frozen catalog entry",
                                 "unexpected_fields",
                                 unexpected_fields);
        }
    }
    if (entry->project_space_family[0] != '\0' &&
        strcmp(entry->project_space_family, out_metadata->project_space_family) != 0) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CATALOG_PROJECT_SPACE_MISMATCH",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Corpus catalog project-space family does not match the observed intake report",
                             "corpus_id",
                             entry->corpus_id);
    }
    return 1;
}

static int hala_text__catalog_scan_has_blocking_diagnostic(const hala_text_diagnostic *diagnostics,
                                                           size_t diagnostic_count) {
    size_t index = 0U;

    if (diagnostics == NULL) {
        return 0;
    }
    for (index = 0U; index < diagnostic_count; ++index) {
        if (diagnostics[index].severity >= HALA_TEXT_SEVERITY_ERROR) {
            return 1;
        }
        if (strncmp(diagnostics[index].code, "HALA_TEXT_CATALOG_", 18U) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_text__audit_workspace_catalog_entries(hala_text_file_buffer *buffer,
                                                      hala_text_diagnostic *diagnostics,
                                                      size_t *diagnostic_count,
                                                      size_t max_diagnostics) {
    const hala_text_corpus_catalog_entry *entries = NULL;
    hala_text_file_buffer local_buffer;
    hala_text_file_buffer utf8_buffer;
    hala_text_file_buffer *scan_buffer = buffer;
    size_t catalog_count = 0U;
    size_t scanned_count = 0U;
    size_t failing_count = 0U;
    size_t index = 0U;
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }

    entries = hala_text_corpus_catalog_entries(&catalog_count);
    if (entries == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKSPACE_CATALOG_TABLE_MISSING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Workspace audit could not access the frozen text corpus catalog",
                             "object",
                             "text_corpus_catalog");
        return 0;
    }

    hala_text_file_buffer_init(&utf8_buffer);
    if (scan_buffer == NULL) {
        hala_text_file_buffer_init(&local_buffer);
        scan_buffer = &local_buffer;
    }

    for (index = 0U; index < catalog_count; ++index) {
        const hala_text_corpus_catalog_entry *entry = &entries[index];
        hala_text_metadata metadata;
        hala_text_encoding_probe probe;
        hala_text_normalization_report report;
        hala_text_diagnostic entry_diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
        size_t entry_diagnostic_count = 0U;
        size_t utf8_capacity = 0U;

        memset(&metadata, 0, sizeof(metadata));
        memset(&probe, 0, sizeof(probe));
        memset(&report, 0, sizeof(report));
        memset(entry_diagnostics, 0, sizeof(entry_diagnostics));

        if (!hala_text_read_file(entry->asset_path,
                                 scan_buffer,
                                 entry_diagnostics,
                                 &entry_diagnostic_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS)) {
            ok = 0;
            failing_count += 1U;
            hala_text__append_diags(diagnostics,
                                    diagnostic_count,
                                    max_diagnostics,
                                    entry_diagnostics,
                                    entry_diagnostic_count);
            continue;
        }

        utf8_capacity = scan_buffer->size > 0U ? (scan_buffer->size * 4U) + 1U : 256U;
        if (utf8_capacity < 256U) {
            utf8_capacity = 256U;
        }
        if (!hala_text_file_buffer_reserve(&utf8_buffer, utf8_capacity)) {
            ok = 0;
            failing_count += 1U;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKSPACE_CATALOG_BUFFER_ALLOC",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Workspace audit could not reserve UTF-8 staging space for a catalog scan",
                                 "corpus_id",
                                 entry->corpus_id);
            continue;
        }

        entry_diagnostic_count = 0U;
        memset(entry_diagnostics, 0, sizeof(entry_diagnostics));

        if (!hala_text_scan_corpus_catalog_entry(entry,
                                                 scan_buffer,
                                                 &metadata,
                                                 &probe,
                                                 &report,
                                                 (char *) utf8_buffer.data,
                                                 utf8_buffer.capacity,
                                                 entry_diagnostics,
                                                 &entry_diagnostic_count,
                                                 HALA_TEXT_MAX_DIAGNOSTICS) ||
            hala_text__catalog_scan_has_blocking_diagnostic(entry_diagnostics,
                                                            entry_diagnostic_count)) {
            ok = 0;
            failing_count += 1U;
            hala_text__append_diags(diagnostics,
                                    diagnostic_count,
                                    max_diagnostics,
                                    entry_diagnostics,
                                    entry_diagnostic_count);
            continue;
        }

        scanned_count += 1U;
    }

    if (ok) {
        char count_buffer[32];

        snprintf(count_buffer, sizeof(count_buffer), "%zu", scanned_count);
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKSPACE_CATALOG_SCANNED",
                             HALA_TEXT_SEVERITY_INFO,
                             "Workspace audit scanned every frozen corpus catalog asset without drift",
                             "catalog_count",
                             count_buffer);
    } else {
        char count_buffer[32];

        snprintf(count_buffer, sizeof(count_buffer), "%zu", failing_count);
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKSPACE_CATALOG_SCAN_FAILED",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Workspace audit found one or more corpus catalog scans with missing assets or drift",
                             "failing_entries",
                             count_buffer);
    }

    hala_text_file_buffer_reset(&utf8_buffer);
    if (scan_buffer == &local_buffer) {
        hala_text_file_buffer_reset(&local_buffer);
    }
    return ok;
}

static int hala_text__validate_required_string(const char *value) {
    return value != NULL && value[0] != '\0';
}

static int hala_text__validate_version_tag(const char *version_tag) {
    return hala_text__validate_required_string(version_tag) &&
           strstr(version_tag, ".v1") != NULL;
}

static const char *const hala_text__frozen_object_ids[] = {
    "text_intake_report",
    "text_corpus_catalog",
    "literature_parsing_task_sheet",
    "term_alias_glossary",
    "entity_relation_sample_set"
};

static const char *const hala_text__workflow_ids[] = {
    "text_intake_and_encoding_governance",
    "terminology_and_structure_parsing",
    "semantic_modeling_and_knowledge_extraction"
};

static const char *const hala_text__gate_ids[] = {
    "gate.text.public_case_pass_ratio",
    "gate.text.public_encoding_variants",
    "gate.text.decoded_character_ratio",
    "gate.text.control_code_residue",
    "gate.text.term_fields",
    "gate.text.relation_fields",
    "gate.text.task_sheet_fields",
    "gate.text.lexical_trace_fields",
    "gate.text.bytes_per_character",
    "gate.text.metadata_overhead"
};

static const char *const hala_text__workspace_view_ids[] = {
    "catalog_view",
    "workspace_preview",
    "workspace_compare",
    "workspace_archive"
};

static const char *const hala_text__template_ids[] = {
    "template.review.txt",
    "template.review.latin1.txt",
    "template.enterprise.csv",
    "template.enterprise.cp1252.csv",
    "template.sections.jsonl",
    "template.sections.utf16.jsonl",
    "template.jats.xml",
    "template.tei.xml"
};

static const char *const hala_text__acceptance_case_ids[] = {
    "txt_research_review_utf8",
    "txt_research_review_latin1",
    "csv_enterprise_knowledge_rows",
    "csv_enterprise_knowledge_cp1252_rows",
    "jsonl_paper_sections_stream",
    "jsonl_paper_sections_utf16_stream",
    "xml_jats_metadata_probe",
    "xml_tei_metadata_probe"
};

static const char *const hala_text__corpus_ids[] = {
    "corpus.research.review.v1",
    "corpus.research.review.latin1.v1",
    "corpus.enterprise.kb.v1",
    "corpus.enterprise.kb.cp1252.v1",
    "corpus.paper.sections.v1",
    "corpus.paper.sections.utf16.v1",
    "corpus.jats.metadata.v1",
    "corpus.tei.metadata.v1"
};

static const char *const hala_text__lexical_trace_ids[] = {
    "corpus.research.review.v1.lexical_trace",
    "corpus.enterprise.kb.v1.lexical_trace",
    "corpus.paper.sections.v1.lexical_trace",
    "corpus.jats.metadata.v1.lexical_trace",
    "corpus.tei.metadata.v1.lexical_trace"
};

static const char *const hala_text__packet_lexical_trace_ids[] = {
    "corpus.research.review.v1.lexical_trace",
    "corpus.enterprise.kb.v1.lexical_trace",
    "corpus.paper.sections.v1.lexical_trace",
    "corpus.jats.metadata.v1.lexical_trace"
};

static const char *const hala_text__supplemental_lexical_trace_ids[] = {
    "corpus.tei.metadata.v1.lexical_trace"
};

static const char *const hala_text__lexical_rule_ids[] = {
    "word.ascii",
    "word.utf8",
    "number.ascii",
    "punct.ascii",
    "symbol.ascii",
    "symbol.utf8",
    "symbol.invalid_utf8",
    "separator.space",
    "separator.newline"
};

static const char *const hala_text__lexical_trace_statuses[] = {
    "public",
    "internal_validation"
};

static const char *const hala_text__term_ids[] = {
    "term.bm25",
    "term.jats",
    "term.text_intake_report",
    "term.entity_relation_sample_set",
    "term.tei"
};

static const char *const hala_text__runtime_binding_ids[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "task_scheduler"
};

static const char *const hala_text__public_capabilities[] = {
    "text_intake_report",
    "encoding_probe",
    "encoding_normalization",
    "encoding_detection_and_repair",
    "text_cleaning_and_utf8_normalization",
    "corpus_metadata_backbone",
    "text_corpus_catalog",
    "literature_parsing_task_sheet",
    "term_alias_glossary",
    "entity_relation_sample_set",
    "text_acceptance_evaluation",
    "workspace_entry",
    "txt_csv_jsonl_formal_interop"
};

static const char *const hala_text__internal_validation_capabilities[] = {
    "pdf_bridge_import",
    "epub_bridge_import",
    "office_bridge_import",
    "pdf_epub_office_bridge_import",
    "tei_structure_probe",
    "jats_structure_probe",
    "rule_lexical_analysis",
    "subword_tokenization_and_benchmarking",
    "entity_relation_seeding",
    "inverted_index_and_bm25_alignment",
    "avx2_byte_clean_lane",
    "avx512_vector_match_lane",
    "gpu_encoder_retrieval_lane",
    "external_bridge_exit_plan"
};

static const char *const hala_text__packet_acceptance_case_ids[] = {
    "txt_research_review_utf8",
    "txt_research_review_latin1",
    "csv_enterprise_knowledge_cp1252_rows",
    "jsonl_paper_sections_utf16_stream"
};

static const char *const hala_text__supplemental_acceptance_case_ids[] = {
    "csv_enterprise_knowledge_rows",
    "jsonl_paper_sections_stream",
    "xml_jats_metadata_probe",
    "xml_tei_metadata_probe"
};

static const char *const hala_text__packet_acceptance_gate_ids[] = {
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

static const char *const hala_text__supplemental_acceptance_gate_ids[] = {
    "gate.text.lexical_trace_fields"
};

static const char *const hala_text__hardware_evaluation_lanes[] = {
    "avx2_byte_clean_lane",
    "avx512_vector_match_lane",
    "gpu_encoder_retrieval_lane"
};

static const char *const hala_text__runtime_alignment[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "task_scheduler"
};

static const char *const hala_text__integration_targets[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space"
};

static const char *const hala_text__reference_profiles[] = {
    "huggingface_workflow_reference",
    "grobid_object_model_baseline",
    "elasticsearch_interop_threshold"
};

static const char *const hala_text__shared_foundation_alignment_ids[] = {
    "runtime_error_model",
    "allocator_and_object_pool",
    "array_tensor_sparse_container",
    "numeric_special_core",
    "task_scheduler"
};

static const char *const hala_text__shared_layer_ids[] = {
    "unified_runtime_and_error_model",
    "allocator_and_object_pool",
    "array_tensor_sparse_container",
    "task_scheduler"
};

static const char *const hala_text__asset_paths[] = {
    "rsrc/hala-text/assets/text_foundation_freeze.json",
    "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
    "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
    "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
    "rsrc/hala-text/assets/entity_relation_samples.jsonl",
    "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
    "rsrc/hala-text/corpora/research_review_utf8.txt",
    "rsrc/hala-text/corpora/research_review_latin1.txt",
    "rsrc/hala-text/corpora/enterprise_kb.csv",
    "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
    "rsrc/hala-text/corpora/paper_sections.jsonl",
    "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
    "rsrc/hala-text/corpora/jats_metadata.xml",
    "rsrc/hala-text/corpora/tei_metadata.tei.xml"
};

static const hala_text_corpus_catalog_entry hala_text__corpus_catalog_entries[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-corpus-catalog.v1",
        .corpus_id = "corpus.research.review.v1",
        .display_name = "Research Review UTF-8 TXT",
        .asset_path = "rsrc/hala-text/corpora/research_review_utf8.txt",
        .format_hint = HALA_TEXT_FORMAT_TXT,
        .encoding_hint = HALA_TEXT_ENCODING_UTF8,
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workspace_object_kind = "text_corpus_catalog_entry",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "txt_research_review_utf8",
        .source_type = "formal_public_sample",
        .project_space_family = "hala_text",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .acceptance_case_ids = "txt_research_review_utf8",
        .metadata_fields = "title,corpus_id,stage",
        .status = "public",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space",
        .workspace_views = "catalog_view,workspace_preview,workspace_compare,workspace_archive",
        .reuse_targets = "text_intake_report,literature_parsing_task_sheet,term_alias_glossary,entity_relation_sample_set",
        .comparison_group = "research_review_text_encodings",
        .archive_policy = "project_space_snapshot",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-corpus-catalog.v1",
        .corpus_id = "corpus.research.review.latin1.v1",
        .display_name = "Research Review Latin-1 TXT",
        .asset_path = "rsrc/hala-text/corpora/research_review_latin1.txt",
        .format_hint = HALA_TEXT_FORMAT_TXT,
        .encoding_hint = HALA_TEXT_ENCODING_LATIN1,
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workspace_object_kind = "text_corpus_catalog_entry",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "txt_research_review_latin1",
        .source_type = "formal_public_sample",
        .project_space_family = "hala_text",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .acceptance_case_ids = "txt_research_review_latin1",
        .metadata_fields = "title,corpus_id,stage",
        .status = "public",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space",
        .workspace_views = "catalog_view,workspace_preview,workspace_compare,workspace_archive",
        .reuse_targets = "text_intake_report,literature_parsing_task_sheet,term_alias_glossary,entity_relation_sample_set",
        .comparison_group = "research_review_text_encodings",
        .archive_policy = "project_space_snapshot",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-corpus-catalog.v1",
        .corpus_id = "corpus.enterprise.kb.v1",
        .display_name = "Enterprise Knowledge UTF-8 CSV",
        .asset_path = "rsrc/hala-text/corpora/enterprise_kb.csv",
        .format_hint = HALA_TEXT_FORMAT_CSV,
        .encoding_hint = HALA_TEXT_ENCODING_UTF8,
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .scenario = "enterprise_knowledge_base_construction",
        .workspace_object_kind = "text_corpus_catalog_entry",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "csv_enterprise_knowledge_rows",
        .source_type = "formal_public_sample",
        .project_space_family = "hala_text",
        .workflow_lanes = "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        .acceptance_case_ids = "csv_enterprise_knowledge_rows",
        .metadata_fields = "doc_id,title,term,alias,department",
        .status = "public",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space",
        .workspace_views = "catalog_view,workspace_preview,workspace_compare,workspace_archive",
        .reuse_targets = "text_intake_report,literature_parsing_task_sheet,term_alias_glossary,entity_relation_sample_set",
        .comparison_group = "enterprise_kb_table_encodings",
        .archive_policy = "project_space_snapshot",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-corpus-catalog.v1",
        .corpus_id = "corpus.enterprise.kb.cp1252.v1",
        .display_name = "Enterprise Knowledge CP1252 CSV",
        .asset_path = "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
        .format_hint = HALA_TEXT_FORMAT_CSV,
        .encoding_hint = HALA_TEXT_ENCODING_CP1252,
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .scenario = "enterprise_knowledge_base_construction",
        .workspace_object_kind = "text_corpus_catalog_entry",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "csv_enterprise_knowledge_cp1252_rows",
        .source_type = "formal_public_sample",
        .project_space_family = "hala_text",
        .workflow_lanes = "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        .acceptance_case_ids = "csv_enterprise_knowledge_cp1252_rows",
        .metadata_fields = "doc_id,title,term,alias,department",
        .status = "public",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space",
        .workspace_views = "catalog_view,workspace_preview,workspace_compare,workspace_archive",
        .reuse_targets = "text_intake_report,literature_parsing_task_sheet,term_alias_glossary,entity_relation_sample_set",
        .comparison_group = "enterprise_kb_table_encodings",
        .archive_policy = "project_space_snapshot",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-corpus-catalog.v1",
        .corpus_id = "corpus.paper.sections.v1",
        .display_name = "Paper Sections UTF-8 JSONL",
        .asset_path = "rsrc/hala-text/corpora/paper_sections.jsonl",
        .format_hint = HALA_TEXT_FORMAT_JSONL,
        .encoding_hint = HALA_TEXT_ENCODING_UTF8,
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workspace_object_kind = "text_corpus_catalog_entry",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "jsonl_paper_sections_stream",
        .source_type = "formal_public_sample",
        .project_space_family = "hala_text",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        .acceptance_case_ids = "jsonl_paper_sections_stream",
        .metadata_fields = "paper_id,section,text",
        .status = "public",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space",
        .workspace_views = "catalog_view,workspace_preview,workspace_compare,workspace_archive",
        .reuse_targets = "text_intake_report,literature_parsing_task_sheet,term_alias_glossary,entity_relation_sample_set",
        .comparison_group = "paper_sections_stream_encodings",
        .archive_policy = "project_space_snapshot",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-corpus-catalog.v1",
        .corpus_id = "corpus.paper.sections.utf16.v1",
        .display_name = "Paper Sections UTF-16 JSONL",
        .asset_path = "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        .format_hint = HALA_TEXT_FORMAT_JSONL,
        .encoding_hint = HALA_TEXT_ENCODING_UTF16_LE,
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workspace_object_kind = "text_corpus_catalog_entry",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "jsonl_paper_sections_utf16_stream",
        .source_type = "formal_public_sample",
        .project_space_family = "hala_text",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        .acceptance_case_ids = "jsonl_paper_sections_utf16_stream",
        .metadata_fields = "paper_id,section,text",
        .status = "public",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space",
        .workspace_views = "catalog_view,workspace_preview,workspace_compare,workspace_archive",
        .reuse_targets = "text_intake_report,literature_parsing_task_sheet,term_alias_glossary,entity_relation_sample_set",
        .comparison_group = "paper_sections_stream_encodings",
        .archive_policy = "project_space_snapshot",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-corpus-catalog.v1",
        .corpus_id = "corpus.jats.metadata.v1",
        .display_name = "JATS Metadata XML",
        .asset_path = "rsrc/hala-text/corpora/jats_metadata.xml",
        .format_hint = HALA_TEXT_FORMAT_JATS,
        .encoding_hint = HALA_TEXT_ENCODING_UTF8,
        .commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workspace_object_kind = "text_corpus_catalog_entry",
        .workflow_id = "terminology_and_structure_parsing",
        .acceptance_case_id = "xml_jats_metadata_probe",
        .source_type = "internal_validation_sample",
        .project_space_family = "hala_text",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .acceptance_case_ids = "xml_jats_metadata_probe",
        .metadata_fields = "xml_version,declared_encoding,root_tag,article_type,dtd_version,language_hint,article_id,journal_title,article_title,unit_declaration,precision_declaration",
        .status = "internal_validation",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space",
        .workspace_views = "catalog_view,workspace_preview,workspace_compare,workspace_archive",
        .reuse_targets = "text_intake_report,text_corpus_catalog,literature_parsing_task_sheet,term_alias_glossary",
        .comparison_group = "scholarly_xml_structure_bridges",
        .archive_policy = "project_space_snapshot_internal_validation",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-corpus-catalog.v1",
        .corpus_id = "corpus.tei.metadata.v1",
        .display_name = "TEI Metadata XML",
        .asset_path = "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        .format_hint = HALA_TEXT_FORMAT_TEI,
        .encoding_hint = HALA_TEXT_ENCODING_UTF8,
        .commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workspace_object_kind = "text_corpus_catalog_entry",
        .workflow_id = "terminology_and_structure_parsing",
        .acceptance_case_id = "xml_tei_metadata_probe",
        .source_type = "internal_validation_sample",
        .project_space_family = "hala_text",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .acceptance_case_ids = "xml_tei_metadata_probe",
        .metadata_fields = "xml_version,declared_encoding,root_tag,tei_version,tei_xml_id,language_hint,tei_title,tei_author,tei_document_id,unit_declaration,precision_declaration",
        .status = "internal_validation",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space",
        .workspace_views = "catalog_view,workspace_preview,workspace_compare,workspace_archive",
        .reuse_targets = "text_intake_report,text_corpus_catalog,literature_parsing_task_sheet,term_alias_glossary",
        .comparison_group = "scholarly_xml_structure_bridges",
        .archive_policy = "project_space_snapshot_internal_validation",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U
    }
};

static const hala_text_task_sheet_entry hala_text__task_sheet_entries[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "literature-parsing-task-sheet.v1",
        .task_id = "task.review.intake.001",
        .title = "Research Review Intake And Citation Clue Prep",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .primary_role = "scientific_literature_computing_researcher",
        .input_object = "text_corpus_catalog",
        .output_object = "entity_relation_sample_set",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "txt_research_review_utf8",
        .asset_path = "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        .workspace_object_kind = "literature_parsing_task_sheet",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .input_corpus_ids = "corpus.research.review.v1,corpus.paper.sections.v1",
        .required_outputs = "text_intake_report,term_alias_glossary,entity_relation_sample_set",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .scheduler_lane = "task_scheduler",
        .downstream_workflows = "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        .template_ids = "template.review.txt,template.sections.jsonl",
        .required_bridge_ids = "",
        .acceptance_case_ids = "txt_research_review_utf8,jsonl_paper_sections_stream",
        .status = "public",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "literature-parsing-task-sheet.v1",
        .task_id = "task.review.encoding.repair.001",
        .title = "Legacy Review Encoding Repair",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .primary_role = "scientific_literature_computing_researcher",
        .input_object = "text_corpus_catalog",
        .output_object = "term_alias_glossary",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "txt_research_review_latin1",
        .asset_path = "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        .workspace_object_kind = "literature_parsing_task_sheet",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .input_corpus_ids = "corpus.research.review.latin1.v1,corpus.paper.sections.utf16.v1",
        .required_outputs = "text_intake_report,text_corpus_catalog,term_alias_glossary",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .scheduler_lane = "task_scheduler",
        .downstream_workflows = "terminology_and_structure_parsing",
        .template_ids = "template.review.latin1.txt,template.sections.utf16.jsonl",
        .required_bridge_ids = "",
        .acceptance_case_ids = "txt_research_review_latin1,jsonl_paper_sections_utf16_stream",
        .status = "public",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "literature-parsing-task-sheet.v1",
        .task_id = "task.enterprise.kb.001",
        .title = "Enterprise Glossary And Relation Seeding",
        .scenario = "enterprise_knowledge_base_construction",
        .primary_role = "nlp_algorithm_engineer",
        .input_object = "text_corpus_catalog",
        .output_object = "entity_relation_sample_set",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "csv_enterprise_knowledge_rows",
        .asset_path = "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        .workspace_object_kind = "literature_parsing_task_sheet",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .input_corpus_ids = "corpus.enterprise.kb.v1",
        .required_outputs = "text_intake_report,term_alias_glossary,entity_relation_sample_set",
        .workflow_lanes = "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        .scheduler_lane = "task_scheduler",
        .downstream_workflows = "semantic_modeling_and_knowledge_extraction",
        .template_ids = "template.enterprise.csv",
        .required_bridge_ids = "",
        .acceptance_case_ids = "csv_enterprise_knowledge_rows",
        .status = "public",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "literature-parsing-task-sheet.v1",
        .task_id = "task.enterprise.encoding.repair.001",
        .title = "Enterprise CP1252 Intake Repair",
        .scenario = "enterprise_knowledge_base_construction",
        .primary_role = "nlp_algorithm_engineer",
        .input_object = "text_corpus_catalog",
        .output_object = "entity_relation_sample_set",
        .workflow_id = "text_intake_and_encoding_governance",
        .acceptance_case_id = "csv_enterprise_knowledge_cp1252_rows",
        .asset_path = "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        .workspace_object_kind = "literature_parsing_task_sheet",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .input_corpus_ids = "corpus.enterprise.kb.cp1252.v1",
        .required_outputs = "text_intake_report,term_alias_glossary,entity_relation_sample_set",
        .workflow_lanes = "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        .scheduler_lane = "task_scheduler",
        .downstream_workflows = "semantic_modeling_and_knowledge_extraction",
        .template_ids = "template.enterprise.cp1252.csv",
        .required_bridge_ids = "",
        .acceptance_case_ids = "csv_enterprise_knowledge_cp1252_rows",
        .status = "public",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "literature-parsing-task-sheet.v1",
        .task_id = "task.review.jats.validation.001",
        .title = "JATS Declaration Freeze Validation",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .primary_role = "scientific_literature_computing_researcher",
        .input_object = "text_corpus_catalog",
        .output_object = "literature_parsing_task_sheet",
        .workflow_id = "terminology_and_structure_parsing",
        .acceptance_case_id = "xml_jats_metadata_probe",
        .asset_path = "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        .workspace_object_kind = "literature_parsing_task_sheet",
        .commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        .input_corpus_ids = "corpus.jats.metadata.v1",
        .required_outputs = "text_intake_report,text_corpus_catalog,literature_parsing_task_sheet",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .scheduler_lane = "task_scheduler",
        .downstream_workflows = "terminology_and_structure_parsing",
        .template_ids = "template.jats.xml",
        .required_bridge_ids = "bridge.xml_structure_probe",
        .acceptance_case_ids = "xml_jats_metadata_probe",
        .status = "internal_validation",
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "literature-parsing-task-sheet.v1",
        .task_id = "task.review.tei.validation.001",
        .title = "TEI Declaration Freeze Validation",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .primary_role = "scientific_literature_computing_researcher",
        .input_object = "text_corpus_catalog",
        .output_object = "literature_parsing_task_sheet",
        .workflow_id = "terminology_and_structure_parsing",
        .acceptance_case_id = "xml_tei_metadata_probe",
        .asset_path = "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        .workspace_object_kind = "literature_parsing_task_sheet",
        .commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        .input_corpus_ids = "corpus.tei.metadata.v1",
        .required_outputs = "text_intake_report,text_corpus_catalog,literature_parsing_task_sheet,term_alias_glossary",
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .scheduler_lane = "task_scheduler",
        .downstream_workflows = "terminology_and_structure_parsing",
        .template_ids = "template.tei.xml",
        .required_bridge_ids = "bridge.xml_structure_probe",
        .acceptance_case_ids = "xml_tei_metadata_probe",
        .status = "internal_validation",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U
    }
};

static const hala_text_term_alias_record hala_text__term_alias_records[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "term-alias-glossary.v1",
        .term_id = "term.bm25",
        .canonical_name = "BM25",
        .primary_alias = "Okapi BM25",
        .domain = "retrieval",
        .definition = "Probabilistic ranking function used as the lexical baseline for text retrieval.",
        .provenance = "formal_public_asset",
        .asset_path = "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
        .revision = "bm25.r2",
        .alias_descriptors = "Okapi BM25|en|research_review,BM-25|en|enterprise_kb",
        .owner_workflows = "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        .lineage_tags = "foundation_freeze,retrieval,formal_glossary",
        .diagnostic_labels = "HALA_TEXT_TERM_TRACE,term.bm25.revision",
        .workspace_object_kind = "term_alias_glossary",
        .status = "public",
        .alias_count = 2U,
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "term-alias-glossary.v1",
        .term_id = "term.jats",
        .canonical_name = "JATS",
        .primary_alias = "Journal Article Tag Suite",
        .domain = "document_structure",
        .definition = "Journal Article Tag Suite XML vocabulary used for scholarly document structure exchange.",
        .provenance = "formal_public_asset",
        .asset_path = "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
        .revision = "jats.r2",
        .alias_descriptors = "Journal Article Tag Suite|en|jats_sample,JATS XML|en|research_review",
        .owner_workflows = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .lineage_tags = "foundation_freeze,document_structure,xml_bridge",
        .diagnostic_labels = "HALA_TEXT_TERM_TRACE,term.jats.revision",
        .workspace_object_kind = "term_alias_glossary",
        .status = "public",
        .alias_count = 2U,
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "term-alias-glossary.v1",
        .term_id = "term.text_intake_report",
        .canonical_name = "Text Intake Report",
        .primary_alias = "ingest report",
        .domain = "object_model",
        .definition = "Formal object that records source encoding, normalized text, diagnostics, and integration targets.",
        .provenance = "formal_public_asset",
        .asset_path = "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
        .revision = "intake-report.r2",
        .alias_descriptors = "ingest report|en|workspace,text ingress record|en|design_review",
        .owner_workflows = "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        .lineage_tags = "foundation_freeze,object_model,workspace_object",
        .diagnostic_labels = "HALA_TEXT_TERM_TRACE,term.text_intake_report.revision",
        .workspace_object_kind = "term_alias_glossary",
        .status = "public",
        .alias_count = 2U,
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "term-alias-glossary.v1",
        .term_id = "term.entity_relation_sample_set",
        .canonical_name = "Entity Relation Sample Set",
        .primary_alias = "relation seed set",
        .domain = "object_model",
        .definition = "Formal object family for relation extraction examples with entity spans, relation labels, and evidence text.",
        .provenance = "formal_public_asset",
        .asset_path = "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
        .revision = "entity-relation-set.r2",
        .alias_descriptors = "relation seed set|en|enterprise_kb,entity relation examples|en|workspace",
        .owner_workflows = "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        .lineage_tags = "foundation_freeze,object_model,relation_examples",
        .diagnostic_labels = "HALA_TEXT_TERM_TRACE,term.entity_relation_sample_set.revision",
        .workspace_object_kind = "term_alias_glossary",
        .status = "public",
        .alias_count = 2U,
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "term-alias-glossary.v1",
        .term_id = "term.tei",
        .canonical_name = "TEI",
        .primary_alias = "Text Encoding Initiative",
        .domain = "document_structure",
        .definition = "Text Encoding Initiative XML vocabulary used for structured scholarly text exchange and annotation.",
        .provenance = "formal_public_asset",
        .asset_path = "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
        .revision = "tei.r1",
        .alias_descriptors = "Text Encoding Initiative|en|tei_sample,TEI XML|en|research_review",
        .owner_workflows = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .lineage_tags = "foundation_freeze,document_structure,xml_bridge",
        .diagnostic_labels = "HALA_TEXT_TERM_TRACE,term.tei.revision",
        .workspace_object_kind = "term_alias_glossary",
        .status = "public",
        .alias_count = 2U,
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U
    }
};

static const hala_text_entity_relation_sample hala_text__entity_relation_samples[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "entity-relation-samples.v1",
        .sample_id = "sample.review.001",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .source_corpus_id = "corpus.research.review.v1",
        .sample_text = "BM25 supports citation candidate retrieval after JATS metadata normalization.",
        .head_term_id = "term.bm25",
        .tail_term_id = "term.jats",
        .relation_type = "supports_after",
        .evidence_text = "supports citation candidate retrieval after",
        .asset_path = "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        .consumer_workflows = "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        .entity_ids = "e1,e2",
        .relation_ids = "r1",
        .entity_count = 2U,
        .relation_count = 1U,
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "entity-relation-samples.v1",
        .sample_id = "sample.enterprise.001",
        .scenario = "enterprise_knowledge_base_construction",
        .source_corpus_id = "corpus.enterprise.kb.v1",
        .sample_text = "The relation seed set links BM25 to Search Governance for enterprise retrieval setup.",
        .head_term_id = "term.entity_relation_sample_set",
        .tail_term_id = "term.bm25",
        .relation_type = "links",
        .evidence_text = "links BM25",
        .asset_path = "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        .consumer_workflows = "semantic_modeling_and_knowledge_extraction",
        .entity_ids = "e1,e2,e3",
        .relation_ids = "r1,r2",
        .entity_count = 3U,
        .relation_count = 2U,
        .version_trace_count = 2U,
        .diagnostic_trace_count = 1U
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "entity-relation-samples.v1",
        .sample_id = "sample.tei.001",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .source_corpus_id = "corpus.tei.metadata.v1",
        .sample_text = "TEI declaration capture feeds the text intake report before terminology review.",
        .head_term_id = "term.tei",
        .tail_term_id = "term.text_intake_report",
        .relation_type = "feeds",
        .evidence_text = "feeds the text intake report",
        .asset_path = "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        .consumer_workflows = "terminology_and_structure_parsing",
        .entity_ids = "e1,e2",
        .relation_ids = "r1",
        .entity_count = 2U,
        .relation_count = 1U,
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U
    }
};

static const hala_text_lexical_token hala_text__corpus_research_review_v1_lexical_trace_tokens[] = {
    { .ordinal = 0U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 0U, .byte_length = 5U, .line = 1U, .column = 1U, .rule_id = "word.ascii", .surface = "Title" },
    { .ordinal = 1U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 5U, .byte_length = 1U, .line = 1U, .column = 6U, .rule_id = "punct.ascii", .surface = ":" },
    { .ordinal = 2U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 6U, .byte_length = 1U, .line = 1U, .column = 7U, .rule_id = "separator.space", .surface = " " },
    { .ordinal = 3U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 7U, .byte_length = 9U, .line = 1U, .column = 8U, .rule_id = "word.ascii", .surface = "Retrieval" },
    { .ordinal = 4U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 16U, .byte_length = 1U, .line = 1U, .column = 17U, .rule_id = "separator.space", .surface = " " },
    { .ordinal = 5U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 17U, .byte_length = 9U, .line = 1U, .column = 18U, .rule_id = "word.ascii", .surface = "Baselines" },
    { .ordinal = 6U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 26U, .byte_length = 1U, .line = 1U, .column = 27U, .rule_id = "separator.space", .surface = " " },
    { .ordinal = 7U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 27U, .byte_length = 3U, .line = 1U, .column = 28U, .rule_id = "word.ascii", .surface = "For" },
    { .ordinal = 8U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 30U, .byte_length = 1U, .line = 1U, .column = 31U, .rule_id = "separator.space", .surface = " " },
    { .ordinal = 9U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 31U, .byte_length = 10U, .line = 1U, .column = 32U, .rule_id = "word.ascii", .surface = "Structured" },
    { .ordinal = 10U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 41U, .byte_length = 1U, .line = 1U, .column = 42U, .rule_id = "separator.space", .surface = " " },
    { .ordinal = 11U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 42U, .byte_length = 10U, .line = 1U, .column = 43U, .rule_id = "word.ascii", .surface = "Literature" }
};

static const hala_text_lexical_token hala_text__corpus_enterprise_kb_v1_lexical_trace_tokens[] = {
    { .ordinal = 0U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 0U, .byte_length = 6U, .line = 1U, .column = 1U, .rule_id = "word.ascii", .surface = "doc_id" },
    { .ordinal = 1U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 6U, .byte_length = 1U, .line = 1U, .column = 7U, .rule_id = "punct.ascii", .surface = "," },
    { .ordinal = 2U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 7U, .byte_length = 5U, .line = 1U, .column = 8U, .rule_id = "word.ascii", .surface = "title" },
    { .ordinal = 3U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 12U, .byte_length = 1U, .line = 1U, .column = 13U, .rule_id = "punct.ascii", .surface = "," },
    { .ordinal = 4U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 13U, .byte_length = 4U, .line = 1U, .column = 14U, .rule_id = "word.ascii", .surface = "term" },
    { .ordinal = 5U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 17U, .byte_length = 1U, .line = 1U, .column = 18U, .rule_id = "punct.ascii", .surface = "," },
    { .ordinal = 6U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 18U, .byte_length = 5U, .line = 1U, .column = 19U, .rule_id = "word.ascii", .surface = "alias" },
    { .ordinal = 7U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 23U, .byte_length = 1U, .line = 1U, .column = 24U, .rule_id = "punct.ascii", .surface = "," },
    { .ordinal = 8U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 24U, .byte_length = 10U, .line = 1U, .column = 25U, .rule_id = "word.ascii", .surface = "department" },
    { .ordinal = 9U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 34U, .byte_length = 1U, .line = 1U, .column = 35U, .rule_id = "separator.newline", .surface = "\n" },
    { .ordinal = 10U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 35U, .byte_length = 6U, .line = 2U, .column = 1U, .rule_id = "word.ascii", .surface = "kb-001" },
    { .ordinal = 11U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 41U, .byte_length = 1U, .line = 2U, .column = 7U, .rule_id = "punct.ascii", .surface = "," }
};

static const hala_text_lexical_token hala_text__corpus_paper_sections_v1_lexical_trace_tokens[] = {
    { .ordinal = 0U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 0U, .byte_length = 1U, .line = 1U, .column = 1U, .rule_id = "punct.ascii", .surface = "{" },
    { .ordinal = 1U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 1U, .byte_length = 1U, .line = 1U, .column = 2U, .rule_id = "punct.ascii", .surface = "\"" },
    { .ordinal = 2U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 2U, .byte_length = 8U, .line = 1U, .column = 3U, .rule_id = "word.ascii", .surface = "paper_id" },
    { .ordinal = 3U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 10U, .byte_length = 1U, .line = 1U, .column = 11U, .rule_id = "punct.ascii", .surface = "\"" },
    { .ordinal = 4U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 11U, .byte_length = 1U, .line = 1U, .column = 12U, .rule_id = "punct.ascii", .surface = ":" },
    { .ordinal = 5U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 12U, .byte_length = 1U, .line = 1U, .column = 13U, .rule_id = "punct.ascii", .surface = "\"" },
    { .ordinal = 6U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 13U, .byte_length = 9U, .line = 1U, .column = 14U, .rule_id = "word.ascii", .surface = "paper-001" },
    { .ordinal = 7U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 22U, .byte_length = 1U, .line = 1U, .column = 23U, .rule_id = "punct.ascii", .surface = "\"" },
    { .ordinal = 8U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 23U, .byte_length = 1U, .line = 1U, .column = 24U, .rule_id = "punct.ascii", .surface = "," },
    { .ordinal = 9U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 24U, .byte_length = 1U, .line = 1U, .column = 25U, .rule_id = "punct.ascii", .surface = "\"" },
    { .ordinal = 10U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 25U, .byte_length = 7U, .line = 1U, .column = 26U, .rule_id = "word.ascii", .surface = "section" },
    { .ordinal = 11U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 32U, .byte_length = 1U, .line = 1U, .column = 33U, .rule_id = "punct.ascii", .surface = "\"" }
};

static const hala_text_lexical_token hala_text__corpus_jats_metadata_v1_lexical_trace_tokens[] = {
    { .ordinal = 0U, .kind = HALA_TEXT_LEXICAL_TOKEN_SYMBOL, .byte_offset = 0U, .byte_length = 1U, .line = 1U, .column = 1U, .rule_id = "symbol.ascii", .surface = "<" },
    { .ordinal = 1U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 1U, .byte_length = 1U, .line = 1U, .column = 2U, .rule_id = "punct.ascii", .surface = "?" },
    { .ordinal = 2U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 2U, .byte_length = 3U, .line = 1U, .column = 3U, .rule_id = "word.ascii", .surface = "xml" },
    { .ordinal = 3U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 5U, .byte_length = 1U, .line = 1U, .column = 6U, .rule_id = "separator.space", .surface = " " },
    { .ordinal = 4U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 6U, .byte_length = 7U, .line = 1U, .column = 7U, .rule_id = "word.ascii", .surface = "version" },
    { .ordinal = 5U, .kind = HALA_TEXT_LEXICAL_TOKEN_SYMBOL, .byte_offset = 13U, .byte_length = 1U, .line = 1U, .column = 14U, .rule_id = "symbol.ascii", .surface = "=" },
    { .ordinal = 6U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 14U, .byte_length = 1U, .line = 1U, .column = 15U, .rule_id = "punct.ascii", .surface = "\"" },
    { .ordinal = 7U, .kind = HALA_TEXT_LEXICAL_TOKEN_NUMBER, .byte_offset = 15U, .byte_length = 3U, .line = 1U, .column = 16U, .rule_id = "number.ascii", .surface = "1.0" },
    { .ordinal = 8U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 18U, .byte_length = 1U, .line = 1U, .column = 19U, .rule_id = "punct.ascii", .surface = "\"" },
    { .ordinal = 9U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 19U, .byte_length = 1U, .line = 1U, .column = 20U, .rule_id = "separator.space", .surface = " " },
    { .ordinal = 10U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 20U, .byte_length = 8U, .line = 1U, .column = 21U, .rule_id = "word.ascii", .surface = "encoding" },
    { .ordinal = 11U, .kind = HALA_TEXT_LEXICAL_TOKEN_SYMBOL, .byte_offset = 28U, .byte_length = 1U, .line = 1U, .column = 29U, .rule_id = "symbol.ascii", .surface = "=" }
};

static const hala_text_lexical_token hala_text__corpus_tei_metadata_v1_lexical_trace_tokens[] = {
    { .ordinal = 0U, .kind = HALA_TEXT_LEXICAL_TOKEN_SYMBOL, .byte_offset = 0U, .byte_length = 1U, .line = 1U, .column = 1U, .rule_id = "symbol.ascii", .surface = "<" },
    { .ordinal = 1U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 1U, .byte_length = 1U, .line = 1U, .column = 2U, .rule_id = "punct.ascii", .surface = "?" },
    { .ordinal = 2U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 2U, .byte_length = 3U, .line = 1U, .column = 3U, .rule_id = "word.ascii", .surface = "xml" },
    { .ordinal = 3U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 5U, .byte_length = 1U, .line = 1U, .column = 6U, .rule_id = "separator.space", .surface = " " },
    { .ordinal = 4U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 6U, .byte_length = 7U, .line = 1U, .column = 7U, .rule_id = "word.ascii", .surface = "version" },
    { .ordinal = 5U, .kind = HALA_TEXT_LEXICAL_TOKEN_SYMBOL, .byte_offset = 13U, .byte_length = 1U, .line = 1U, .column = 14U, .rule_id = "symbol.ascii", .surface = "=" },
    { .ordinal = 6U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 14U, .byte_length = 1U, .line = 1U, .column = 15U, .rule_id = "punct.ascii", .surface = "\"" },
    { .ordinal = 7U, .kind = HALA_TEXT_LEXICAL_TOKEN_NUMBER, .byte_offset = 15U, .byte_length = 3U, .line = 1U, .column = 16U, .rule_id = "number.ascii", .surface = "1.0" },
    { .ordinal = 8U, .kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION, .byte_offset = 18U, .byte_length = 1U, .line = 1U, .column = 19U, .rule_id = "punct.ascii", .surface = "\"" },
    { .ordinal = 9U, .kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR, .byte_offset = 19U, .byte_length = 1U, .line = 1U, .column = 20U, .rule_id = "separator.space", .surface = " " },
    { .ordinal = 10U, .kind = HALA_TEXT_LEXICAL_TOKEN_WORD, .byte_offset = 20U, .byte_length = 8U, .line = 1U, .column = 21U, .rule_id = "word.ascii", .surface = "encoding" },
    { .ordinal = 11U, .kind = HALA_TEXT_LEXICAL_TOKEN_SYMBOL, .byte_offset = 28U, .byte_length = 1U, .line = 1U, .column = 29U, .rule_id = "symbol.ascii", .surface = "=" }
};

static const hala_text_lexical_trace_sample_entry hala_text__lexical_trace_samples[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-lexical-trace.v1",
        .trace_id = "corpus.research.review.v1.lexical_trace",
        .document_id = "corpus.research.review.v1",
        .asset_path = "rsrc/hala-text/corpora/research_review_utf8.txt",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_lane = "terminology_and_structure_parsing",
        .benchmark_label = "stable_rule_chain_and_trace",
        .promotion_target = "first_usable_capability",
        .rules_seen = "word.ascii,punct.ascii,separator.space,separator.newline",
        .tokens = hala_text__corpus_research_review_v1_lexical_trace_tokens,
        .token_preview_count = sizeof(hala_text__corpus_research_review_v1_lexical_trace_tokens) / sizeof(hala_text__corpus_research_review_v1_lexical_trace_tokens[0]),
        .token_count = 143U,
        .word_count = 67U,
        .number_count = 0U,
        .punctuation_count = 11U,
        .symbol_count = 0U,
        .separator_count = 65U,
        .line_count = 7U,
        .max_token_bytes = 17U,
        .status = "public",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U,
        .diagnostics_count = 1U,
        .diagnostics = {
            {
                .code = "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
                .severity = HALA_TEXT_SEVERITY_INFO,
                .message = "Rule lexical trace sample is frozen for promotion review and benchmark comparison",
                .context_key = "document_id",
                .context_value = "corpus.research.review.v1"
            }
        }
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-lexical-trace.v1",
        .trace_id = "corpus.enterprise.kb.v1.lexical_trace",
        .document_id = "corpus.enterprise.kb.v1",
        .asset_path = "rsrc/hala-text/corpora/enterprise_kb.csv",
        .scenario = "enterprise_knowledge_base_construction",
        .workflow_lane = "semantic_modeling_and_knowledge_extraction",
        .benchmark_label = "stable_rule_chain_and_trace",
        .promotion_target = "first_usable_capability",
        .rules_seen = "word.ascii,punct.ascii,separator.newline,separator.space",
        .tokens = hala_text__corpus_enterprise_kb_v1_lexical_trace_tokens,
        .token_preview_count = sizeof(hala_text__corpus_enterprise_kb_v1_lexical_trace_tokens) / sizeof(hala_text__corpus_enterprise_kb_v1_lexical_trace_tokens[0]),
        .token_count = 64U,
        .word_count = 32U,
        .number_count = 0U,
        .punctuation_count = 16U,
        .symbol_count = 0U,
        .separator_count = 16U,
        .line_count = 4U,
        .max_token_bytes = 13U,
        .status = "public",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U,
        .diagnostics_count = 1U,
        .diagnostics = {
            {
                .code = "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
                .severity = HALA_TEXT_SEVERITY_INFO,
                .message = "Rule lexical trace sample is frozen for promotion review and benchmark comparison",
                .context_key = "document_id",
                .context_value = "corpus.enterprise.kb.v1"
            }
        }
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-lexical-trace.v1",
        .trace_id = "corpus.paper.sections.v1.lexical_trace",
        .document_id = "corpus.paper.sections.v1",
        .asset_path = "rsrc/hala-text/corpora/paper_sections.jsonl",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_lane = "semantic_modeling_and_knowledge_extraction",
        .benchmark_label = "stable_rule_chain_and_trace",
        .promotion_target = "first_usable_capability",
        .rules_seen = "punct.ascii,word.ascii,separator.space,separator.newline",
        .tokens = hala_text__corpus_paper_sections_v1_lexical_trace_tokens,
        .token_preview_count = sizeof(hala_text__corpus_paper_sections_v1_lexical_trace_tokens) / sizeof(hala_text__corpus_paper_sections_v1_lexical_trace_tokens[0]),
        .token_count = 148U,
        .word_count = 50U,
        .number_count = 0U,
        .punctuation_count = 63U,
        .symbol_count = 0U,
        .separator_count = 35U,
        .line_count = 3U,
        .max_token_bytes = 13U,
        .status = "public",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U,
        .diagnostics_count = 1U,
        .diagnostics = {
            {
                .code = "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
                .severity = HALA_TEXT_SEVERITY_INFO,
                .message = "Rule lexical trace sample is frozen for promotion review and benchmark comparison",
                .context_key = "document_id",
                .context_value = "corpus.paper.sections.v1"
            }
        }
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-lexical-trace.v1",
        .trace_id = "corpus.jats.metadata.v1.lexical_trace",
        .document_id = "corpus.jats.metadata.v1",
        .asset_path = "rsrc/hala-text/corpora/jats_metadata.xml",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_lane = "terminology_and_structure_parsing",
        .benchmark_label = "stable_rule_chain_and_trace",
        .promotion_target = "first_usable_capability",
        .rules_seen = "symbol.ascii,punct.ascii,word.ascii,separator.space,number.ascii,separator.newline",
        .tokens = hala_text__corpus_jats_metadata_v1_lexical_trace_tokens,
        .token_preview_count = sizeof(hala_text__corpus_jats_metadata_v1_lexical_trace_tokens) / sizeof(hala_text__corpus_jats_metadata_v1_lexical_trace_tokens[0]),
        .token_count = 295U,
        .word_count = 85U,
        .number_count = 4U,
        .punctuation_count = 18U,
        .symbol_count = 102U,
        .separator_count = 86U,
        .line_count = 29U,
        .max_token_bytes = 21U,
        .status = "internal_validation",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U,
        .diagnostics_count = 1U,
        .diagnostics = {
            {
                .code = "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
                .severity = HALA_TEXT_SEVERITY_WARNING,
                .message = "Rule lexical trace sample is frozen for promotion review and benchmark comparison",
                .context_key = "document_id",
                .context_value = "corpus.jats.metadata.v1"
            }
        }
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-lexical-trace.v1",
        .trace_id = "corpus.tei.metadata.v1.lexical_trace",
        .document_id = "corpus.tei.metadata.v1",
        .asset_path = "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_lane = "terminology_and_structure_parsing",
        .benchmark_label = "stable_rule_chain_and_trace",
        .promotion_target = "first_usable_capability",
        .rules_seen = "symbol.ascii,punct.ascii,word.ascii,separator.space,number.ascii,separator.newline",
        .tokens = hala_text__corpus_tei_metadata_v1_lexical_trace_tokens,
        .token_preview_count = sizeof(hala_text__corpus_tei_metadata_v1_lexical_trace_tokens) / sizeof(hala_text__corpus_tei_metadata_v1_lexical_trace_tokens[0]),
        .token_count = 307U,
        .word_count = 93U,
        .number_count = 5U,
        .punctuation_count = 25U,
        .symbol_count = 94U,
        .separator_count = 90U,
        .line_count = 26U,
        .max_token_bytes = 21U,
        .status = "internal_validation",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U,
        .diagnostics_count = 1U,
        .diagnostics = {
            {
                .code = "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
                .severity = HALA_TEXT_SEVERITY_WARNING,
                .message = "Rule lexical trace sample is frozen for promotion review and benchmark comparison",
                .context_key = "document_id",
                .context_value = "corpus.tei.metadata.v1"
            }
        }
    }
};

static const hala_text_lexical_trace_sample_entry hala_text__packet_lexical_trace_samples[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-lexical-trace.v1",
        .trace_id = "corpus.research.review.v1.lexical_trace",
        .document_id = "corpus.research.review.v1",
        .asset_path = "rsrc/hala-text/corpora/research_review_utf8.txt",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_lane = "terminology_and_structure_parsing",
        .benchmark_label = "stable_rule_chain_and_trace",
        .promotion_target = "first_usable_capability",
        .rules_seen = "word.ascii,punct.ascii,separator.space,separator.newline",
        .tokens = hala_text__corpus_research_review_v1_lexical_trace_tokens,
        .token_preview_count = sizeof(hala_text__corpus_research_review_v1_lexical_trace_tokens) / sizeof(hala_text__corpus_research_review_v1_lexical_trace_tokens[0]),
        .token_count = 143U,
        .word_count = 67U,
        .number_count = 0U,
        .punctuation_count = 11U,
        .symbol_count = 0U,
        .separator_count = 65U,
        .line_count = 7U,
        .max_token_bytes = 17U,
        .status = "public",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U,
        .diagnostics_count = 1U,
        .diagnostics = {
            {
                .code = "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
                .severity = HALA_TEXT_SEVERITY_INFO,
                .message = "Rule lexical trace sample is frozen for promotion review and benchmark comparison",
                .context_key = "document_id",
                .context_value = "corpus.research.review.v1"
            }
        }
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-lexical-trace.v1",
        .trace_id = "corpus.enterprise.kb.v1.lexical_trace",
        .document_id = "corpus.enterprise.kb.v1",
        .asset_path = "rsrc/hala-text/corpora/enterprise_kb.csv",
        .scenario = "enterprise_knowledge_base_construction",
        .workflow_lane = "semantic_modeling_and_knowledge_extraction",
        .benchmark_label = "stable_rule_chain_and_trace",
        .promotion_target = "first_usable_capability",
        .rules_seen = "word.ascii,punct.ascii,separator.newline,separator.space",
        .tokens = hala_text__corpus_enterprise_kb_v1_lexical_trace_tokens,
        .token_preview_count = sizeof(hala_text__corpus_enterprise_kb_v1_lexical_trace_tokens) / sizeof(hala_text__corpus_enterprise_kb_v1_lexical_trace_tokens[0]),
        .token_count = 64U,
        .word_count = 32U,
        .number_count = 0U,
        .punctuation_count = 16U,
        .symbol_count = 0U,
        .separator_count = 16U,
        .line_count = 4U,
        .max_token_bytes = 13U,
        .status = "public",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U,
        .diagnostics_count = 1U,
        .diagnostics = {
            {
                .code = "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
                .severity = HALA_TEXT_SEVERITY_INFO,
                .message = "Rule lexical trace sample is frozen for promotion review and benchmark comparison",
                .context_key = "document_id",
                .context_value = "corpus.enterprise.kb.v1"
            }
        }
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-lexical-trace.v1",
        .trace_id = "corpus.paper.sections.v1.lexical_trace",
        .document_id = "corpus.paper.sections.v1",
        .asset_path = "rsrc/hala-text/corpora/paper_sections.jsonl",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_lane = "semantic_modeling_and_knowledge_extraction",
        .benchmark_label = "stable_rule_chain_and_trace",
        .promotion_target = "first_usable_capability",
        .rules_seen = "punct.ascii,word.ascii,separator.space,separator.newline",
        .tokens = hala_text__corpus_paper_sections_v1_lexical_trace_tokens,
        .token_preview_count = sizeof(hala_text__corpus_paper_sections_v1_lexical_trace_tokens) / sizeof(hala_text__corpus_paper_sections_v1_lexical_trace_tokens[0]),
        .token_count = 148U,
        .word_count = 50U,
        .number_count = 0U,
        .punctuation_count = 63U,
        .symbol_count = 0U,
        .separator_count = 35U,
        .line_count = 3U,
        .max_token_bytes = 13U,
        .status = "public",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U,
        .diagnostics_count = 1U,
        .diagnostics = {
            {
                .code = "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
                .severity = HALA_TEXT_SEVERITY_INFO,
                .message = "Rule lexical trace sample is frozen for promotion review and benchmark comparison",
                .context_key = "document_id",
                .context_value = "corpus.paper.sections.v1"
            }
        }
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = "text-lexical-trace.v1",
        .trace_id = "corpus.jats.metadata.v1.lexical_trace",
        .document_id = "corpus.jats.metadata.v1",
        .asset_path = "rsrc/hala-text/corpora/jats_metadata.xml",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_lane = "terminology_and_structure_parsing",
        .benchmark_label = "stable_rule_chain_and_trace",
        .promotion_target = "first_usable_capability",
        .rules_seen = "symbol.ascii,punct.ascii,word.ascii,separator.space,number.ascii,separator.newline",
        .tokens = hala_text__corpus_jats_metadata_v1_lexical_trace_tokens,
        .token_preview_count = sizeof(hala_text__corpus_jats_metadata_v1_lexical_trace_tokens) / sizeof(hala_text__corpus_jats_metadata_v1_lexical_trace_tokens[0]),
        .token_count = 295U,
        .word_count = 85U,
        .number_count = 4U,
        .punctuation_count = 18U,
        .symbol_count = 102U,
        .separator_count = 86U,
        .line_count = 29U,
        .max_token_bytes = 21U,
        .status = "internal_validation",
        .version_trace_count = 1U,
        .diagnostic_trace_count = 1U,
        .diagnostics_count = 1U,
        .diagnostics = {
            {
                .code = "HALA_TEXT_LEXICAL_TRACE_SAMPLE",
                .severity = HALA_TEXT_SEVERITY_WARNING,
                .message = "Rule lexical trace sample is frozen for promotion review and benchmark comparison",
                .context_key = "document_id",
                .context_value = "corpus.jats.metadata.v1"
            }
        }
    }
};

static const hala_text_acceptance_case_entry hala_text__acceptance_cases[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .case_id = "txt_research_review_utf8",
        .stage = "foundation_freeze",
        .scenario = "scientific literature review baseline intake",
        .asset_path = "rsrc/hala-text/corpora/research_review_utf8.txt",
        .format_kind = HALA_TEXT_FORMAT_TXT,
        .expected_encoding = HALA_TEXT_ENCODING_UTF8,
        .expected_record_count = 1U,
        .min_character_count = 180U,
        .min_decoded_character_ratio = 1.0,
        .max_normalized_bytes_per_character = 4.0,
        .max_metadata_overhead_ratio = 0.2,
        .max_control_code_residue = 0U,
        .public_case = 1,
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .thresholds = "min_character_count=180,min_decoded_character_ratio=1,max_normalized_bytes_per_character=4,max_metadata_overhead_ratio=0.2,max_control_code_residue=0"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .case_id = "txt_research_review_latin1",
        .stage = "foundation_freeze",
        .scenario = "scientific literature review legacy latin-1 intake",
        .asset_path = "rsrc/hala-text/corpora/research_review_latin1.txt",
        .format_kind = HALA_TEXT_FORMAT_TXT,
        .expected_encoding = HALA_TEXT_ENCODING_LATIN1,
        .expected_record_count = 1U,
        .min_character_count = 180U,
        .min_decoded_character_ratio = 1.0,
        .max_normalized_bytes_per_character = 4.0,
        .max_metadata_overhead_ratio = 0.2,
        .max_control_code_residue = 0U,
        .public_case = 1,
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .thresholds = "min_character_count=180,min_decoded_character_ratio=1,max_normalized_bytes_per_character=4,max_metadata_overhead_ratio=0.2,max_control_code_residue=0"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .case_id = "csv_enterprise_knowledge_rows",
        .stage = "foundation_freeze",
        .scenario = "enterprise knowledge base row intake",
        .asset_path = "rsrc/hala-text/corpora/enterprise_kb.csv",
        .format_kind = HALA_TEXT_FORMAT_CSV,
        .expected_encoding = HALA_TEXT_ENCODING_UTF8,
        .expected_record_count = 3U,
        .min_character_count = 1U,
        .min_decoded_character_ratio = 1.0,
        .max_normalized_bytes_per_character = 4.0,
        .max_metadata_overhead_ratio = 0.2,
        .max_control_code_residue = 0U,
        .public_case = 1,
        .workflow_lanes = "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        .thresholds = "min_record_count=3,min_decoded_character_ratio=1,max_normalized_bytes_per_character=4,max_metadata_overhead_ratio=0.2,max_control_code_residue=0"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .case_id = "csv_enterprise_knowledge_cp1252_rows",
        .stage = "foundation_freeze",
        .scenario = "enterprise knowledge base cp1252 row intake",
        .asset_path = "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
        .format_kind = HALA_TEXT_FORMAT_CSV,
        .expected_encoding = HALA_TEXT_ENCODING_CP1252,
        .expected_record_count = 3U,
        .min_character_count = 1U,
        .min_decoded_character_ratio = 1.0,
        .max_normalized_bytes_per_character = 4.0,
        .max_metadata_overhead_ratio = 0.2,
        .max_control_code_residue = 0U,
        .public_case = 1,
        .workflow_lanes = "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        .thresholds = "min_record_count=3,min_decoded_character_ratio=1,max_normalized_bytes_per_character=4,max_metadata_overhead_ratio=0.2,max_control_code_residue=0"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .case_id = "jsonl_paper_sections_stream",
        .stage = "foundation_freeze",
        .scenario = "JSONL paper section stream for structured parsing",
        .asset_path = "rsrc/hala-text/corpora/paper_sections.jsonl",
        .format_kind = HALA_TEXT_FORMAT_JSONL,
        .expected_encoding = HALA_TEXT_ENCODING_UTF8,
        .expected_record_count = 3U,
        .min_character_count = 1U,
        .min_decoded_character_ratio = 1.0,
        .max_normalized_bytes_per_character = 4.0,
        .max_metadata_overhead_ratio = 0.2,
        .max_control_code_residue = 0U,
        .public_case = 1,
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        .thresholds = "min_record_count=3,min_decoded_character_ratio=1,max_normalized_bytes_per_character=4,max_metadata_overhead_ratio=0.2,max_control_code_residue=0"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .case_id = "jsonl_paper_sections_utf16_stream",
        .stage = "foundation_freeze",
        .scenario = "UTF-16 JSONL paper section stream for structured parsing",
        .asset_path = "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        .format_kind = HALA_TEXT_FORMAT_JSONL,
        .expected_encoding = HALA_TEXT_ENCODING_UTF16_LE,
        .expected_record_count = 3U,
        .min_character_count = 1U,
        .min_decoded_character_ratio = 1.0,
        .max_normalized_bytes_per_character = 4.0,
        .max_metadata_overhead_ratio = 0.2,
        .max_control_code_residue = 0U,
        .public_case = 1,
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        .thresholds = "min_record_count=3,min_decoded_character_ratio=1,max_normalized_bytes_per_character=4,max_metadata_overhead_ratio=0.2,max_control_code_residue=0"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .case_id = "xml_jats_metadata_probe",
        .stage = "foundation_freeze",
        .scenario = "JATS metadata probe kept for internal validation only",
        .asset_path = "rsrc/hala-text/corpora/jats_metadata.xml",
        .format_kind = HALA_TEXT_FORMAT_JATS,
        .expected_encoding = HALA_TEXT_ENCODING_UTF8,
        .expected_record_count = 1U,
        .min_character_count = 120U,
        .min_decoded_character_ratio = 1.0,
        .max_normalized_bytes_per_character = 4.0,
        .max_metadata_overhead_ratio = 0.2,
        .max_control_code_residue = 0U,
        .public_case = 0,
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .thresholds = "min_character_count=120,min_decoded_character_ratio=1,max_normalized_bytes_per_character=4,max_metadata_overhead_ratio=0.2,max_control_code_residue=0"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .case_id = "xml_tei_metadata_probe",
        .stage = "foundation_freeze",
        .scenario = "TEI metadata probe kept for internal validation only",
        .asset_path = "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        .format_kind = HALA_TEXT_FORMAT_TEI,
        .expected_encoding = HALA_TEXT_ENCODING_UTF8,
        .expected_record_count = 1U,
        .min_character_count = 120U,
        .min_decoded_character_ratio = 1.0,
        .max_normalized_bytes_per_character = 4.0,
        .max_metadata_overhead_ratio = 0.2,
        .max_control_code_residue = 0U,
        .public_case = 0,
        .workflow_lanes = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .thresholds = "min_character_count=120,min_decoded_character_ratio=1,max_normalized_bytes_per_character=4,max_metadata_overhead_ratio=0.2,max_control_code_residue=0"
    }
};

static const hala_text_formal_object hala_text__formal_objects[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "text_intake_report",
        .display_name = "Text Intake Report",
        .asset_path = "rsrc/hala-text/assets/text_foundation_freeze.json",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .required_by_workflows = "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "text_corpus_catalog",
        .display_name = "Text Corpus Catalog",
        .asset_path = "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .required_by_workflows = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "literature_parsing_task_sheet",
        .display_name = "Literature Parsing Task Sheet",
        .asset_path = "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .required_by_workflows = "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "term_alias_glossary",
        .display_name = "Term Alias Glossary",
        .asset_path = "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .required_by_workflows = "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "entity_relation_sample_set",
        .display_name = "Entity Relation Sample Set",
        .asset_path = "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .required_by_workflows = "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        .integration_targets = "desktop_shell.workspace,task_scheduler,project_space"
    }
};

static const hala_text_object_semantic_contract hala_text__object_semantic_contracts[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "text_intake_report",
        .record_kind = "text_intake_report",
        .asset_path = "rsrc/hala-text/assets/text_foundation_freeze.json",
        .primary_key = "document_id",
        .field_names = "version_tag,document_id,asset_path,format_kind,source_encoding,normalized_encoding,declared_encoding,byte_count,character_count,line_count,record_count,content_hash_fnv1a,repair_count,structure_profile,metadata_fields,metadata_declarations,normalization_actions,workspace_object_kind,workflow_lane,project_space_family,integration_targets,normalized_text,diagnostics",
        .integration_fields = "document_id,asset_path,workspace_object_kind,workflow_lane,project_space_family,integration_targets",
        .trace_fields = "version_tag,metadata_fields,metadata_declarations,normalization_actions,diagnostics",
        .notes = "Generated runtime report that freezes intake routing and diagnostic semantics."
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "text_corpus_catalog",
        .record_kind = "text_corpus_catalog_entry",
        .asset_path = "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
        .primary_key = "corpus_id",
        .field_names = "corpus_id,display_name,asset_path,format_kind,encoding,commitment,language_hint,scenario,source_type,workspace_object_kind,workflow_id,acceptance_case_id,project_space_family,workflow_lanes,acceptance_case_ids,metadata_fields,status,integration_targets,workspace_views,reuse_targets,comparison_group,archive_policy,version_tag,version_trace,version_trace_count,diagnostic_trace_count,diagnostics",
        .integration_fields = "asset_path,workspace_object_kind,workflow_id,workflow_lanes,acceptance_case_id,acceptance_case_ids,project_space_family,integration_targets,workspace_views,reuse_targets",
        .trace_fields = "metadata_fields,version_tag,version_trace,version_trace_count,diagnostic_trace_count,diagnostics",
        .notes = "Workspace-facing corpus directory entry for view, reuse, compare, and archive."
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "literature_parsing_task_sheet",
        .record_kind = "literature_parsing_task_sheet",
        .asset_path = "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        .primary_key = "task_id",
        .field_names = "task_id,title,scenario,primary_role,input_object,output_object,workflow_id,acceptance_case_id,asset_path,workspace_object_kind,commitment,input_corpus_ids,required_outputs,workflow_lanes,scheduler_lane,downstream_workflows,template_ids,required_bridge_ids,acceptance_case_ids,status,version_tag,version_trace,version_trace_count,diagnostic_trace_count,diagnostics",
        .integration_fields = "asset_path,workspace_object_kind,workflow_id,workflow_lanes,scheduler_lane,downstream_workflows,template_ids,required_bridge_ids,input_object,output_object",
        .trace_fields = "acceptance_case_id,acceptance_case_ids,version_tag,version_trace,version_trace_count,diagnostic_trace_count,diagnostics",
        .notes = "Formal task object that anchors real workflows onto frozen scheduler and template lanes."
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "term_alias_glossary",
        .record_kind = "term_alias_glossary",
        .asset_path = "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
        .primary_key = "term_id",
        .field_names = "term_id,canonical_name,primary_alias,domain,definition,aliases,alias_descriptors,workspace_object_kind,provenance,asset_path,revision,owner_workflows,lineage_tags,diagnostic_labels,metadata,status,alias_count,version_tag,version_trace,version_trace_count,diagnostic_trace_count,diagnostics",
        .integration_fields = "workspace_object_kind,provenance,asset_path,owner_workflows,metadata",
        .trace_fields = "revision,lineage_tags,diagnostic_labels,version_tag,version_trace,version_trace_count,diagnostic_trace_count,diagnostics",
        .notes = "Traceable terminology asset with explicit alias provenance and revision history."
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .object_id = "entity_relation_sample_set",
        .record_kind = "entity_relation_sample_set",
        .asset_path = "rsrc/hala-text/assets/entity_relation_samples.jsonl",
        .primary_key = "sample_id",
        .field_names = "sample_id,scenario,source_corpus_id,text,head_term_id,tail_term_id,relation_type,evidence_text,asset_path,workspace_object_kind,consumer_workflows,entities,relations,entity_ids,relation_ids,entity_count,relation_count,version_tag,version_trace,version_trace_count,diagnostic_trace_count,diagnostics",
        .integration_fields = "asset_path,workspace_object_kind,source_corpus_id,consumer_workflows",
        .trace_fields = "entity_ids,relation_ids,version_tag,version_trace,version_trace_count,diagnostic_trace_count,diagnostics",
        .notes = "Formal relation example object used without downstream renaming."
    }
};

static const hala_text_workflow_contract hala_text__workflow_contracts[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .workflow_id = "text_intake_and_encoding_governance",
        .display_name = "Text Intake And Encoding Governance",
        .required_objects = "text_intake_report,text_corpus_catalog",
        .outputs = "text_intake_report,text_corpus_catalog",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .workflow_id = "terminology_and_structure_parsing",
        .display_name = "Terminology And Structure Parsing",
        .required_objects = "text_corpus_catalog,literature_parsing_task_sheet,term_alias_glossary",
        .outputs = "term_alias_glossary,entity_relation_sample_set",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .workflow_id = "semantic_modeling_and_knowledge_extraction",
        .display_name = "Semantic Modeling And Knowledge Extraction",
        .required_objects = "text_intake_report,term_alias_glossary,entity_relation_sample_set",
        .outputs = "entity_relation_sample_set",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE
    }
};

static const hala_text_acceptance_gate hala_text__acceptance_gates[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.public_case_pass_ratio",
        .dimension = HALA_TEXT_GATE_DIMENSION_PARSING_CORRECTNESS,
        .metric_id = "public_case_pass_ratio",
        .comparator = ">=",
        .threshold = 1.0,
        .unit = "ratio",
        .evidence_assets = "rsrc/hala-text/corpora/research_review_utf8.txt,rsrc/hala-text/corpora/research_review_latin1.txt,rsrc/hala-text/corpora/enterprise_kb.csv,rsrc/hala-text/corpora/enterprise_kb_cp1252.csv,rsrc/hala-text/corpora/paper_sections.jsonl,rsrc/hala-text/corpora/paper_sections_utf16.jsonl"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.public_encoding_variants",
        .dimension = HALA_TEXT_GATE_DIMENSION_PARSING_CORRECTNESS,
        .metric_id = "public_encoding_variant_count",
        .comparator = ">=",
        .threshold = 4.0,
        .unit = "count",
        .evidence_assets = "rsrc/hala-text/corpora/research_review_utf8.txt,rsrc/hala-text/corpora/research_review_latin1.txt,rsrc/hala-text/corpora/enterprise_kb.csv,rsrc/hala-text/corpora/enterprise_kb_cp1252.csv,rsrc/hala-text/corpora/paper_sections.jsonl,rsrc/hala-text/corpora/paper_sections_utf16.jsonl"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.decoded_character_ratio",
        .dimension = HALA_TEXT_GATE_DIMENSION_PARSING_CORRECTNESS,
        .metric_id = "min_decoded_character_ratio",
        .comparator = ">=",
        .threshold = 1.0,
        .unit = "ratio",
        .evidence_assets = "rsrc/hala-text/corpora/research_review_utf8.txt,rsrc/hala-text/corpora/research_review_latin1.txt,rsrc/hala-text/corpora/enterprise_kb.csv,rsrc/hala-text/corpora/enterprise_kb_cp1252.csv,rsrc/hala-text/corpora/paper_sections.jsonl,rsrc/hala-text/corpora/paper_sections_utf16.jsonl"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.control_code_residue",
        .dimension = HALA_TEXT_GATE_DIMENSION_PARSING_CORRECTNESS,
        .metric_id = "max_control_code_residue",
        .comparator = "<=",
        .threshold = 0.0,
        .unit = "count",
        .evidence_assets = "rsrc/hala-text/corpora/research_review_utf8.txt,rsrc/hala-text/corpora/research_review_latin1.txt,rsrc/hala-text/corpora/enterprise_kb.csv,rsrc/hala-text/corpora/enterprise_kb_cp1252.csv,rsrc/hala-text/corpora/paper_sections.jsonl,rsrc/hala-text/corpora/paper_sections_utf16.jsonl"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.term_fields",
        .dimension = HALA_TEXT_GATE_DIMENSION_RETRIEVAL_AND_EXTRACTION,
        .metric_id = "term_alias_field_completion",
        .comparator = ">=",
        .threshold = 1.0,
        .unit = "ratio",
        .evidence_assets = "rsrc/hala-text/assets/term_glossary_aliases.jsonl"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.relation_fields",
        .dimension = HALA_TEXT_GATE_DIMENSION_RETRIEVAL_AND_EXTRACTION,
        .metric_id = "relation_sample_field_completion",
        .comparator = ">=",
        .threshold = 1.0,
        .unit = "ratio",
        .evidence_assets = "rsrc/hala-text/assets/entity_relation_samples.jsonl"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.task_sheet_fields",
        .dimension = HALA_TEXT_GATE_DIMENSION_RETRIEVAL_AND_EXTRACTION,
        .metric_id = "task_sheet_field_completion",
        .comparator = ">=",
        .threshold = 1.0,
        .unit = "ratio",
        .evidence_assets = "rsrc/hala-text/assets/literature_parsing_tasks.jsonl"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.lexical_trace_fields",
        .dimension = HALA_TEXT_GATE_DIMENSION_RETRIEVAL_AND_EXTRACTION,
        .metric_id = "lexical_trace_field_completion",
        .comparator = ">=",
        .threshold = 1.0,
        .unit = "ratio",
        .evidence_assets = "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.bytes_per_character",
        .dimension = HALA_TEXT_GATE_DIMENSION_THROUGHPUT_AND_MEMORY,
        .metric_id = "max_normalized_bytes_per_character",
        .comparator = "<=",
        .threshold = 4.0,
        .unit = "ratio",
        .evidence_assets = "rsrc/hala-text/corpora/research_review_utf8.txt,rsrc/hala-text/corpora/research_review_latin1.txt,rsrc/hala-text/corpora/enterprise_kb.csv,rsrc/hala-text/corpora/enterprise_kb_cp1252.csv,rsrc/hala-text/corpora/paper_sections.jsonl,rsrc/hala-text/corpora/paper_sections_utf16.jsonl"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .gate_id = "gate.text.metadata_overhead",
        .dimension = HALA_TEXT_GATE_DIMENSION_THROUGHPUT_AND_MEMORY,
        .metric_id = "max_metadata_overhead_ratio",
        .comparator = "<=",
        .threshold = 0.2,
        .unit = "ratio",
        .evidence_assets = "rsrc/hala-text/corpora/research_review_utf8.txt,rsrc/hala-text/corpora/research_review_latin1.txt,rsrc/hala-text/corpora/enterprise_kb.csv,rsrc/hala-text/corpora/enterprise_kb_cp1252.csv,rsrc/hala-text/corpora/paper_sections.jsonl,rsrc/hala-text/corpora/paper_sections_utf16.jsonl"
    }
};

static const hala_text_template_asset hala_text__template_assets[] = {
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .template_id = "template.review.txt",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_id = "text_intake_and_encoding_governance",
        .asset_path = "rsrc/hala-text/corpora/research_review_utf8.txt",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .reference_profile = "grobid_object_model_baseline"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .template_id = "template.review.latin1.txt",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_id = "text_intake_and_encoding_governance",
        .asset_path = "rsrc/hala-text/corpora/research_review_latin1.txt",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .reference_profile = "grobid_object_model_baseline"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .template_id = "template.enterprise.csv",
        .scenario = "enterprise_knowledge_base_construction",
        .workflow_id = "text_intake_and_encoding_governance",
        .asset_path = "rsrc/hala-text/corpora/enterprise_kb.csv",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .reference_profile = "elasticsearch_interop_threshold"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .template_id = "template.enterprise.cp1252.csv",
        .scenario = "enterprise_knowledge_base_construction",
        .workflow_id = "text_intake_and_encoding_governance",
        .asset_path = "rsrc/hala-text/corpora/enterprise_kb_cp1252.csv",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .reference_profile = "elasticsearch_interop_threshold"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .template_id = "template.sections.jsonl",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_id = "terminology_and_structure_parsing",
        .asset_path = "rsrc/hala-text/corpora/paper_sections.jsonl",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .reference_profile = "huggingface_workflow_reference"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .template_id = "template.sections.utf16.jsonl",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_id = "terminology_and_structure_parsing",
        .asset_path = "rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        .commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        .reference_profile = "huggingface_workflow_reference"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .template_id = "template.jats.xml",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_id = "terminology_and_structure_parsing",
        .asset_path = "rsrc/hala-text/corpora/jats_metadata.xml",
        .commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        .reference_profile = "grobid_object_model_baseline"
    },
    {
        .schema_version = HALA_TEXT_SCHEMA_VERSION,
        .version_tag = HALA_TEXT_FOUNDATION_VERSION,
        .template_id = "template.tei.xml",
        .scenario = "scientific_literature_review_and_citation_analysis",
        .workflow_id = "terminology_and_structure_parsing",
        .asset_path = "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        .commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        .reference_profile = "grobid_object_model_baseline"
    }
};

static const hala_text_runtime_binding hala_text__runtime_bindings[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "runtime.error_model",
        "unified_runtime_and_error_model",
        "hala.core.foundation.DiagnosticRecord",
        "required",
        "runtime.error_model",
        "Text diagnostics reuse the shared runtime error object."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "runtime.diagnostic_tags",
        "unified_runtime_and_error_model",
        "hala.core.foundation.DiagnosticSeverity",
        "required",
        "runtime.diagnostic_tags",
        "Text diagnostics stay on the shared diagnostic tag vocabulary."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "memory.object_pool",
        "allocator_and_object_pool",
        "csrc/legacy/text/hala_text_intake.h reusable buffer contract",
        "required",
        "memory.object_pool",
        "Normalization buffers reuse the shared reusable buffer contract."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "array.tensor_sparse_container",
        "array_tensor_sparse_container",
        "shared array and sparse container lane",
        "required",
        "array.tensor_sparse_container",
        "Term staging and inverted-index preparation avoid private containers."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "task_scheduler",
        "task_scheduler",
        "unified scheduler lanes",
        "required",
        "task_scheduler",
        "Batch intake and bridge tasks remain on the unified scheduler lanes."
    }
};

static const hala_text_workflow_service hala_text__workflow_services[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "text_intake_and_encoding_governance",
        "public",
        "text_intake_report,text_corpus_catalog"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "terminology_and_structure_parsing",
        "public",
        "literature_parsing_task_sheet,term_alias_glossary"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "semantic_modeling_and_knowledge_extraction",
        "public",
        "text_intake_report,term_alias_glossary,entity_relation_sample_set"
    }
};

static const hala_text_foundation_alignment_entry hala_text__shared_foundation_entries[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "runtime_error_model",
        "hala.core.foundation.DiagnosticRecord"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "allocator_and_object_pool",
        "csrc/legacy/text/hala_text_intake.h reusable buffer contract"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "array_tensor_sparse_container",
        "record counting and inverted index staging must reuse shared containers"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "numeric_special_core",
        "statistical estimation beyond heuristics must be upstreamed before expansion"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "task_scheduler",
        "batch intake and encoding governance must stay on the unified scheduler lanes"
    }
};

static const hala_text_acceptance_threshold_entry hala_text__acceptance_threshold_entries[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "parsing_correctness",
        "required_public_formats",
        "string_list",
        "contains_all",
        3.0,
        "set",
        "txt,csv,jsonl"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "parsing_correctness",
        "required_public_encodings",
        "string_list",
        "contains_all",
        4.0,
        "set",
        "utf-8,latin-1,cp1252,utf-16-le"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "parsing_correctness",
        "min_public_encoding_variant_count",
        "numeric",
        ">=",
        4.0,
        "count",
        ""
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "parsing_correctness",
        "max_control_code_residue",
        "numeric",
        "<=",
        0.0,
        "count",
        ""
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "parsing_correctness",
        "min_decoded_character_ratio",
        "numeric",
        ">=",
        1.0,
        "ratio",
        ""
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "retrieval_and_extraction_effect",
        "min_term_alias_field_completion",
        "numeric",
        ">=",
        1.0,
        "ratio",
        ""
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "retrieval_and_extraction_effect",
        "min_relation_sample_field_completion",
        "numeric",
        ">=",
        1.0,
        "ratio",
        ""
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "retrieval_and_extraction_effect",
        "min_task_sheet_field_completion",
        "numeric",
        ">=",
        1.0,
        "ratio",
        ""
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "retrieval_and_extraction_effect",
        "min_lexical_trace_field_completion",
        "numeric",
        ">=",
        1.0,
        "ratio",
        ""
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "throughput_and_memory_efficiency",
        "max_normalized_bytes_per_character",
        "numeric",
        "<=",
        4.0,
        "ratio",
        ""
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "throughput_and_memory_efficiency",
        "max_metadata_overhead_ratio",
        "numeric",
        "<=",
        0.2,
        "ratio",
        ""
    }
};

static const hala_text_bridge_policy_entry hala_text__bridge_policy_entries[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "temporary_bridges_must_declare_scope",
        "Any PDF, EPUB, Office, or XML bridge must declare replacement scope inside the formal packet."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "replacement_plan_required",
        "External bridge usage must carry an in-repo exit plan before first usable capability stage."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "core_encoding_detection_stays_in_house",
        "Encoding detection and repair remain first-party implementations."
    }
};

static const hala_text_capability_commitment hala_text__capability_commitments[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "encoding_detection_and_repair",
        "Encoding Detection And Repair",
        HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        "foundation_freeze",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "text_intake_report,text_corpus_catalog",
        "gate.text.public_case_pass_ratio,gate.text.public_encoding_variants,gate.text.decoded_character_ratio,gate.text.control_code_residue",
        "runtime.error_model,runtime.diagnostic_tags",
        "frozen_public_mainline"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "text_cleaning_and_utf8_normalization",
        "Text Cleaning And UTF-8 Normalization",
        HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        "foundation_freeze",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "text_intake_report,text_corpus_catalog",
        "gate.text.public_case_pass_ratio,gate.text.bytes_per_character,gate.text.metadata_overhead",
        "runtime.error_model,runtime.diagnostic_tags",
        "frozen_public_mainline"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "corpus_metadata_backbone",
        "Corpus Metadata Backbone",
        HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE,
        "foundation_freeze",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "text_corpus_catalog,literature_parsing_task_sheet,term_alias_glossary,entity_relation_sample_set",
        "gate.text.term_fields,gate.text.relation_fields,gate.text.task_sheet_fields,gate.text.metadata_overhead",
        "runtime.error_model,runtime.diagnostic_tags",
        "frozen_public_mainline"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "rule_lexical_analysis",
        "Rule Lexical Analysis",
        HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        "foundation_freeze",
        "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "term_alias_glossary,entity_relation_sample_set",
        "gate.text.lexical_trace_fields,gate.text.term_fields,gate.text.relation_fields",
        "runtime.error_model,runtime.diagnostic_tags",
        "first_usable_capability"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "subword_tokenization_and_benchmarking",
        "Subword Tokenization And Benchmarking",
        HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        "foundation_freeze",
        "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "text_intake_report,literature_parsing_task_sheet,term_alias_glossary",
        "gate.text.lexical_trace_fields,gate.text.task_sheet_fields",
        "runtime.error_model,runtime.diagnostic_tags",
        "first_usable_capability"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "entity_relation_seeding",
        "Entity Relation Seeding",
        HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        "foundation_freeze",
        "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "term_alias_glossary,entity_relation_sample_set",
        "gate.text.lexical_trace_fields,gate.text.term_fields,gate.text.relation_fields",
        "runtime.error_model,runtime.diagnostic_tags",
        "cross_module_coordination"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "inverted_index_and_bm25_alignment",
        "Inverted Index And BM25 Alignment",
        HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        "foundation_freeze",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "text_intake_report,text_corpus_catalog,term_alias_glossary,entity_relation_sample_set",
        "gate.text.public_case_pass_ratio,gate.text.term_fields,gate.text.relation_fields,gate.text.task_sheet_fields",
        "runtime.error_model,runtime.diagnostic_tags",
        "cross_module_coordination"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "pdf_epub_office_bridge_import",
        "PDF EPUB Office Bridge Import",
        HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        "foundation_freeze",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        "text_intake_report,text_corpus_catalog",
        "gate.text.public_case_pass_ratio",
        "runtime.error_model,runtime.diagnostic_tags",
        "first_party_replacement_required"
    }
};

static const hala_text_promotion_milestone hala_text__promotion_milestones[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "promote.encoding_detection_and_repair.mainline",
        "encoding_detection_and_repair",
        "foundation_freeze",
        "foundation_freeze",
        "text_intake_and_encoding_governance",
        "gate.text.public_case_pass_ratio,gate.text.public_encoding_variants,gate.text.decoded_character_ratio,gate.text.control_code_residue",
        "rsrc/hala-text/corpora/research_review_utf8.txt,rsrc/hala-text/corpora/research_review_latin1.txt,rsrc/hala-text/corpora/enterprise_kb.csv,rsrc/hala-text/corpora/enterprise_kb_cp1252.csv,rsrc/hala-text/corpora/paper_sections.jsonl,rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        "stable_utf8_latin1_cp1252_utf16_public_cases,unified_runtime_diagnostics_and_formal_reports"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "promote.rule_lexical_analysis.mainline",
        "rule_lexical_analysis",
        "foundation_freeze",
        "first_usable_capability",
        "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "gate.text.lexical_trace_fields,gate.text.term_fields,gate.text.relation_fields",
        "rsrc/hala-text/assets/term_glossary_aliases.jsonl,rsrc/hala-text/assets/entity_relation_samples.jsonl,rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl,rsrc/hala-text/corpora/tei_metadata.tei.xml",
        "stable_diagnostic_steps,traceable_rule_identifiers,shared_error_vocabulary,benchmark_reproducibility"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "promote.subword_tokenization_and_benchmarking.mainline",
        "subword_tokenization_and_benchmarking",
        "foundation_freeze",
        "first_usable_capability",
        "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "gate.text.lexical_trace_fields,gate.text.task_sheet_fields",
        "rsrc/hala-text/assets/literature_parsing_tasks.jsonl,rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl,rsrc/hala-text/corpora/paper_sections_utf16.jsonl",
        "shared_error_vocabulary,stable_benchmark_labels,tokenizer_failure_language_unified"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "promote.entity_relation_seeding.coord",
        "entity_relation_seeding",
        "foundation_freeze",
        "cross_module_coordination",
        "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "gate.text.lexical_trace_fields,gate.text.term_fields,gate.text.relation_fields",
        "rsrc/hala-text/assets/term_glossary_aliases.jsonl,rsrc/hala-text/assets/entity_relation_samples.jsonl,rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
        "glossary_alias_matches_reproducible,connector_relation_rules_traceable,evidence_text_and_formal_term_ids_preserved"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "promote.inverted_index_and_bm25_alignment.coord",
        "inverted_index_and_bm25_alignment",
        "foundation_freeze",
        "cross_module_coordination",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "gate.text.public_case_pass_ratio,gate.text.term_fields,gate.text.relation_fields,gate.text.task_sheet_fields",
        "rsrc/hala-text/assets/text_corpus_catalog.jsonl,rsrc/hala-text/assets/literature_parsing_tasks.jsonl,rsrc/hala-text/assets/term_glossary_aliases.jsonl,rsrc/hala-text/assets/entity_relation_samples.jsonl",
        "bm25_workflow_attached_to_formal_assets,no_format_specific_temp_scripts"
    }
};

static const hala_text_external_bridge_plan hala_text__external_bridge_plans[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "bridge.pdf_import",
        "pdf",
        "text_intake_report,text_corpus_catalog",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        "Metadata extraction and line recovery only.",
        "Replace with first-party PDF intake before public promotion.",
        "Unified intake report and visualization work without external parser dependence.",
        "Keep PDF bridge off public mainline and emit scoped diagnostics.",
        "HALA_TEXT_BRIDGE_SCOPE_PDF"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "bridge.epub_import",
        "epub",
        "text_intake_report,text_corpus_catalog",
        "text_intake_and_encoding_governance",
        HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        "Validation-only packaged text extraction.",
        "Replace with first-party EPUB intake before public promotion.",
        "EPUB chapter streams enter unified intake and project objects.",
        "Disable public export for bridge-only EPUB runs.",
        "HALA_TEXT_BRIDGE_SCOPE_EPUB"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "bridge.office_import",
        "office",
        "text_intake_report,text_corpus_catalog",
        "text_intake_and_encoding_governance",
        HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        "DOCX and PPTX extraction for validation only.",
        "Replace with first-party Office intake after metadata parity.",
        "Office-derived text feeds unified reports and database consumers.",
        "Prevent bridge path from becoming a silent default.",
        "HALA_TEXT_BRIDGE_SCOPE_OFFICE"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "bridge.xml_structure_probe",
        "xml",
        "text_intake_report,text_corpus_catalog,term_alias_glossary",
        "terminology_and_structure_parsing",
        HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION,
        "XML JATS and TEI probing during foundation freeze only.",
        "Promote first-party XML walkers before public XML commitment.",
        "Structured metadata lands in formal objects without hidden bridge assumptions.",
        "Keep XML bridge scoped to internal validation.",
        "HALA_TEXT_BRIDGE_SCOPE_XML"
    }
};

static const hala_text_formal_asset_return_path hala_text__formal_asset_return_paths[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "text_intake_report",
        "text_intake_report",
        "text_intake_and_encoding_governance,semantic_modeling_and_knowledge_extraction",
        "foundation_freeze"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "text_corpus_catalog",
        "text_corpus_catalog",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        "foundation_freeze"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "literature_parsing_task_sheet",
        "literature_parsing_task_sheet",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        "foundation_freeze"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "term_alias_glossary",
        "term_alias_glossary",
        "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "foundation_freeze"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "entity_relation_sample_set",
        "entity_relation_sample_set",
        "terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "foundation_freeze"
    }
};

static const hala_text_dependency_alignment hala_text__dependency_alignments[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "relation.workflow.text_intake",
        "text_intake_and_encoding_governance",
        "Text Intake And Encoding Governance",
        "workflow",
        "serves_workflow",
        "frozen",
        "Encoding detection, normalization, and formal intake reports are public inputs to the text intake lane.",
        "rsrc/hala-text/assets/text_foundation_freeze.json,rsrc/hala-text/assets/text_corpus_catalog.jsonl",
        "Owns the public TXT/CSV/JSONL intake promise."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "relation.workflow.terminology",
        "terminology_and_structure_parsing",
        "Terminology And Structure Parsing",
        "workflow",
        "serves_workflow",
        "frozen",
        "Task sheets, glossary assets, lexical traces, and XML probes feed terminology and structure parsing.",
        "rsrc/hala-text/assets/literature_parsing_tasks.jsonl,rsrc/hala-text/assets/term_glossary_aliases.jsonl,rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
        "Rule lexical analysis stays internal validation until first usable capability."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "relation.workflow.semantic_modeling",
        "semantic_modeling_and_knowledge_extraction",
        "Semantic Modeling And Knowledge Extraction",
        "workflow",
        "serves_workflow",
        "frozen",
        "Normalized intake reports, glossary records, and relation examples are the frozen handoff into semantic modeling.",
        "rsrc/hala-text/assets/text_corpus_catalog.jsonl,rsrc/hala-text/assets/term_glossary_aliases.jsonl,rsrc/hala-text/assets/entity_relation_samples.jsonl",
        "Keeps BM25 and relation seeding attached to formal text assets."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "relation.foundation.runtime",
        "unified_runtime_and_error_model",
        "Unified Runtime And Error Model",
        "shared_layer",
        "shared_foundation_dependency",
        "frozen",
        "Text intake, acceptance, and lexical diagnostics reuse the shared runtime diagnostic object and tag vocabulary.",
        "rsrc/hala-text/assets/text_foundation_freeze.json",
        "No second exception language is allowed for text failures."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "relation.reference.huggingface",
        "huggingface_workflow_reference",
        "Hugging Face Transformers",
        "reference_profile",
        "workflow_reference_only",
        "frozen",
        "Workflow organization is a reference only; tokenization and failure semantics remain first-party.",
        "rsrc/hala-text/assets/text_foundation_freeze.json,rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
        "Reference only, not a shipping dependency."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "relation.reference.grobid",
        "grobid_object_model_baseline",
        "GROBID",
        "reference_profile",
        "object_model_reference_only",
        "frozen",
        "GROBID informs scholarly object modeling and template design while XML output remains first-party.",
        "rsrc/hala-text/corpora/jats_metadata.xml,rsrc/hala-text/assets/literature_parsing_tasks.jsonl,rsrc/hala-text/corpora/tei_metadata.tei.xml",
        "Reference only, not a shipping dependency."
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "relation.reference.elasticsearch",
        "elasticsearch_interop_threshold",
        "Elasticsearch",
        "reference_profile",
        "capability_threshold_reference",
        "frozen",
        "Elasticsearch defines the interoperability floor for enterprise retrieval fields and template compatibility.",
        "rsrc/hala-text/corpora/enterprise_kb.csv,rsrc/hala-text/assets/entity_relation_samples.jsonl",
        "Reference threshold only, not a runtime dependency."
    }
};

static const hala_text_documentation_asset hala_text__documentation_assets[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "doc.text.foundation.freeze.packet",
        "Text Foundation Freeze Packet",
        "rsrc/hala-text/assets/text_foundation_freeze.json",
        "functionality,performance,diagnostics,documentation,templates,public_samples",
        "module_integrator",
        "frozen"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "doc.text.corpus.catalog",
        "Text Corpus Catalog Asset",
        "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
        "documentation,public_samples",
        "workspace_user",
        "frozen"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "doc.text.literature.tasks",
        "Literature Parsing Task Sheet Asset",
        "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
        "functionality,documentation",
        "scientific_literature_computing_researcher",
        "frozen"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "doc.text.lexical.trace.samples",
        "Rule Lexical Trace Sample Asset",
        "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
        "diagnostics,templates",
        "nlp_algorithm_engineer",
        "frozen"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "doc.text.acceptance.samples",
        "Frozen Public Acceptance Sample Set",
        "rsrc/hala-text/corpora/paper_sections.jsonl",
        "performance,public_samples",
        "release_reviewer",
        "frozen"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "doc.text.tei.validation.sample",
        "TEI Metadata XML Validation Sample",
        "rsrc/hala-text/corpora/tei_metadata.tei.xml",
        "documentation,templates",
        "scientific_literature_computing_researcher",
        "frozen"
    }
};

static const hala_text_stage_checklist_item hala_text__stage_checklist[] = {
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "freeze.object_semantics",
        "object_semantics",
        "Freeze formal object semantics before capability expansion.",
        "object_semantic_contracts,text_intake_report,text_corpus_catalog,literature_parsing_task_sheet,term_alias_glossary,entity_relation_sample_set",
        "Formal object names, semantic contract fields, metadata fields, and return paths match across packet, workspace entry, and native tables.",
        "frozen",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "rsrc/hala-text/assets/text_foundation_freeze.json,rsrc/hala-text/assets/text_corpus_catalog.jsonl,rsrc/hala-text/assets/literature_parsing_tasks.jsonl,rsrc/hala-text/assets/term_glossary_aliases.jsonl,rsrc/hala-text/assets/entity_relation_samples.jsonl"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "freeze.shared_foundation_bindings",
        "shared_foundation",
        "Declare shared runtime, memory, container, and scheduler reuse points in the frozen packet.",
        "runtime_bindings,capability_commitments,dependency_alignments",
        "Diagnostics, reusable buffers, and scheduler lanes point to shared foundations instead of private forks.",
        "frozen",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing",
        "rsrc/hala-text/assets/text_foundation_freeze.json"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "freeze.acceptance_samples",
        "acceptance_samples",
        "Freeze correctness, retrieval, and performance evidence on public sample corpora before first usable capability work.",
        "acceptance_cases,acceptance_gates,text_corpus_catalog,rule_lexical_trace_samples",
        "Public TXT, CSV, JSONL cases and internal XML probes produce reproducible diagnostics and thresholds.",
        "frozen",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "rsrc/hala-text/corpora/research_review_utf8.txt,rsrc/hala-text/corpora/enterprise_kb.csv,rsrc/hala-text/corpora/paper_sections.jsonl,rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl,rsrc/hala-text/corpora/tei_metadata.tei.xml"
    },
    {
        HALA_TEXT_SCHEMA_VERSION,
        HALA_TEXT_FOUNDATION_VERSION,
        "freeze.promotion_and_bridge_boundary",
        "promotion_boundaries",
        "Freeze public versus internal capability boundaries and bridge exit criteria.",
        "capability_commitments,promotion_milestones,external_bridge_plans,formal_asset_return_paths",
        "Encoding repair stays public, rule lexical analysis stays internal validation, and every bridge declares scope and exit criteria.",
        "frozen",
        "text_intake_and_encoding_governance,terminology_and_structure_parsing,semantic_modeling_and_knowledge_extraction",
        "rsrc/hala-text/assets/text_foundation_freeze.json,rsrc/hala-text/assets/literature_parsing_tasks.jsonl,rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl,rsrc/hala-text/corpora/tei_metadata.tei.xml"
    }
};

static const char *const hala_text__required_documentation_coverage_tags[] = {
    "functionality",
    "performance",
    "diagnostics",
    "documentation",
    "templates",
    "public_samples"
};

static const char *const hala_text__required_stage_checklist_areas[] = {
    "object_semantics",
    "shared_foundation",
    "acceptance_samples",
    "promotion_boundaries"
};

static const char *const hala_text__known_stage_deliverables[] = {
    "object_semantic_contracts",
    "text_intake_report",
    "text_corpus_catalog",
    "literature_parsing_task_sheet",
    "term_alias_glossary",
    "entity_relation_sample_set",
    "runtime_bindings",
    "capability_commitments",
    "dependency_alignments",
    "acceptance_cases",
    "acceptance_gates",
    "rule_lexical_trace_samples",
    "promotion_milestones",
    "external_bridge_plans",
    "formal_asset_return_paths"
};

static int hala_text__stage_deliverable_materialized(const char *value, size_t length) {
    if (hala_text__token_is_known(value,
                                  length,
                                  hala_text__frozen_object_ids,
                                  sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0]))) {
        return 1;
    }
    if (hala_text__token_matches(value, length, "object_semantic_contracts")) {
        return sizeof(hala_text__object_semantic_contracts) /
                   sizeof(hala_text__object_semantic_contracts[0]) > 0U;
    }
    if (hala_text__token_matches(value, length, "runtime_bindings")) {
        return sizeof(hala_text__runtime_bindings) /
                   sizeof(hala_text__runtime_bindings[0]) > 0U;
    }
    if (hala_text__token_matches(value, length, "capability_commitments")) {
        return sizeof(hala_text__capability_commitments) /
                   sizeof(hala_text__capability_commitments[0]) > 0U;
    }
    if (hala_text__token_matches(value, length, "dependency_alignments")) {
        return sizeof(hala_text__dependency_alignments) /
                   sizeof(hala_text__dependency_alignments[0]) > 0U;
    }
    if (hala_text__token_matches(value, length, "acceptance_cases")) {
        return sizeof(hala_text__acceptance_cases) /
                   sizeof(hala_text__acceptance_cases[0]) > 0U;
    }
    if (hala_text__token_matches(value, length, "acceptance_gates")) {
        return sizeof(hala_text__acceptance_gates) /
                   sizeof(hala_text__acceptance_gates[0]) > 0U;
    }
    if (hala_text__token_matches(value, length, "rule_lexical_trace_samples")) {
        return sizeof(hala_text__lexical_trace_samples) /
                   sizeof(hala_text__lexical_trace_samples[0]) > 0U;
    }
    if (hala_text__token_matches(value, length, "promotion_milestones")) {
        return sizeof(hala_text__promotion_milestones) /
                   sizeof(hala_text__promotion_milestones[0]) > 0U;
    }
    if (hala_text__token_matches(value, length, "external_bridge_plans")) {
        return sizeof(hala_text__external_bridge_plans) /
                   sizeof(hala_text__external_bridge_plans[0]) > 0U;
    }
    if (hala_text__token_matches(value, length, "formal_asset_return_paths")) {
        return sizeof(hala_text__formal_asset_return_paths) /
                   sizeof(hala_text__formal_asset_return_paths[0]) > 0U;
    }
    return 0;
}

static const hala_text_foundation_packet_manifest hala_text__foundation_packet_manifest = {
    .schema_version = HALA_TEXT_SCHEMA_VERSION,
    .version_tag = HALA_TEXT_FOUNDATION_VERSION,
    .packet_id = HALA_TEXT_FOUNDATION_PACKET,
    .stage = "foundation_freeze",
    .frozen_objects = {
        hala_text__frozen_object_ids,
        sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0])
    },
    .public_capabilities = {
        hala_text__public_capabilities,
        sizeof(hala_text__public_capabilities) / sizeof(hala_text__public_capabilities[0])
    },
    .internal_validation_capabilities = {
        hala_text__internal_validation_capabilities,
        sizeof(hala_text__internal_validation_capabilities) / sizeof(hala_text__internal_validation_capabilities[0])
    },
    .packet_acceptance_case_ids = {
        hala_text__packet_acceptance_case_ids,
        sizeof(hala_text__packet_acceptance_case_ids) / sizeof(hala_text__packet_acceptance_case_ids[0])
    },
    .supplemental_acceptance_case_ids = {
        hala_text__supplemental_acceptance_case_ids,
        sizeof(hala_text__supplemental_acceptance_case_ids) /
            sizeof(hala_text__supplemental_acceptance_case_ids[0])
    },
    .packet_acceptance_gate_ids = {
        hala_text__packet_acceptance_gate_ids,
        sizeof(hala_text__packet_acceptance_gate_ids) / sizeof(hala_text__packet_acceptance_gate_ids[0])
    },
    .supplemental_acceptance_gate_ids = {
        hala_text__supplemental_acceptance_gate_ids,
        sizeof(hala_text__supplemental_acceptance_gate_ids) /
            sizeof(hala_text__supplemental_acceptance_gate_ids[0])
    },
    .packet_lexical_trace_ids = {
        hala_text__packet_lexical_trace_ids,
        sizeof(hala_text__packet_lexical_trace_ids) / sizeof(hala_text__packet_lexical_trace_ids[0])
    },
    .supplemental_lexical_trace_ids = {
        hala_text__supplemental_lexical_trace_ids,
        sizeof(hala_text__supplemental_lexical_trace_ids) /
            sizeof(hala_text__supplemental_lexical_trace_ids[0])
    },
    .hardware_evaluation_lanes = {
        hala_text__hardware_evaluation_lanes,
        sizeof(hala_text__hardware_evaluation_lanes) / sizeof(hala_text__hardware_evaluation_lanes[0])
    },
    .workflow_services = hala_text__workflow_services,
    .workflow_service_count = sizeof(hala_text__workflow_services) / sizeof(hala_text__workflow_services[0]),
    .shared_foundation_entries = hala_text__shared_foundation_entries,
    .shared_foundation_entry_count = sizeof(hala_text__shared_foundation_entries) / sizeof(hala_text__shared_foundation_entries[0]),
    .acceptance_threshold_entries = hala_text__acceptance_threshold_entries,
    .acceptance_threshold_entry_count = sizeof(hala_text__acceptance_threshold_entries) / sizeof(hala_text__acceptance_threshold_entries[0]),
    .external_bridge_policy_entries = hala_text__bridge_policy_entries,
    .external_bridge_policy_entry_count = sizeof(hala_text__bridge_policy_entries) / sizeof(hala_text__bridge_policy_entries[0]),
    .formal_objects = hala_text__formal_objects,
    .formal_object_count = sizeof(hala_text__formal_objects) / sizeof(hala_text__formal_objects[0]),
    .object_semantic_contracts = hala_text__object_semantic_contracts,
    .object_semantic_contract_count = sizeof(hala_text__object_semantic_contracts) / sizeof(hala_text__object_semantic_contracts[0]),
    .workflows = hala_text__workflow_contracts,
    .workflow_count = sizeof(hala_text__workflow_contracts) / sizeof(hala_text__workflow_contracts[0]),
    .acceptance_gates = hala_text__acceptance_gates,
    .acceptance_gate_count = sizeof(hala_text__acceptance_gates) / sizeof(hala_text__acceptance_gates[0]),
    .template_assets = hala_text__template_assets,
    .template_asset_count = sizeof(hala_text__template_assets) / sizeof(hala_text__template_assets[0]),
    .runtime_bindings = hala_text__runtime_bindings,
    .runtime_binding_count = sizeof(hala_text__runtime_bindings) / sizeof(hala_text__runtime_bindings[0]),
    .capability_commitments = hala_text__capability_commitments,
    .capability_commitment_count = sizeof(hala_text__capability_commitments) / sizeof(hala_text__capability_commitments[0]),
    .promotion_milestones = hala_text__promotion_milestones,
    .promotion_milestone_count = sizeof(hala_text__promotion_milestones) / sizeof(hala_text__promotion_milestones[0]),
    .external_bridge_plans = hala_text__external_bridge_plans,
    .external_bridge_plan_count = sizeof(hala_text__external_bridge_plans) / sizeof(hala_text__external_bridge_plans[0]),
    .formal_asset_return_paths = hala_text__formal_asset_return_paths,
    .formal_asset_return_path_count = sizeof(hala_text__formal_asset_return_paths) / sizeof(hala_text__formal_asset_return_paths[0]),
    .dependency_alignments = hala_text__dependency_alignments,
    .dependency_alignment_count = sizeof(hala_text__dependency_alignments) / sizeof(hala_text__dependency_alignments[0]),
    .documentation_assets = hala_text__documentation_assets,
    .documentation_asset_count = sizeof(hala_text__documentation_assets) / sizeof(hala_text__documentation_assets[0]),
    .stage_checklist = hala_text__stage_checklist,
    .stage_checklist_count = sizeof(hala_text__stage_checklist) / sizeof(hala_text__stage_checklist[0]),
    .lexical_trace_samples = hala_text__packet_lexical_trace_samples,
    .lexical_trace_sample_count = sizeof(hala_text__packet_lexical_trace_samples) / sizeof(hala_text__packet_lexical_trace_samples[0]),
    .all_lexical_trace_samples = hala_text__lexical_trace_samples,
    .all_lexical_trace_sample_count =
        sizeof(hala_text__lexical_trace_samples) / sizeof(hala_text__lexical_trace_samples[0]),
    .runtime_alignment = {
        hala_text__runtime_alignment,
        sizeof(hala_text__runtime_alignment) / sizeof(hala_text__runtime_alignment[0])
    },
    .integration_targets = {
        hala_text__integration_targets,
        sizeof(hala_text__integration_targets) / sizeof(hala_text__integration_targets[0])
    },
    .reference_profiles = {
        hala_text__reference_profiles,
        sizeof(hala_text__reference_profiles) / sizeof(hala_text__reference_profiles[0])
    },
    .asset_paths = {
        hala_text__asset_paths,
        sizeof(hala_text__asset_paths) / sizeof(hala_text__asset_paths[0])
    }
};

static int hala_text__token_matches(const char *value, size_t length, const char *expected) {
    size_t expected_length;

    if (value == NULL || expected == NULL) {
        return 0;
    }
    expected_length = strlen(expected);
    return length == expected_length && strncmp(value, expected, length) == 0;
}

static int hala_text__token_is_known(const char *value,
                                     size_t length,
                                     const char *const *known_values,
                                     size_t known_count) {
    size_t index;

    for (index = 0; index < known_count; ++index) {
        if (hala_text__token_matches(value, length, known_values[index])) {
            return 1;
        }
    }
    return 0;
}

static int hala_text__csv_values_are_known(const char *csv,
                                           const char *const *known_values,
                                           size_t known_count) {
    const char *cursor;

    if (!hala_text__validate_required_string(csv)) {
        return 0;
    }
    cursor = csv;
    while (*cursor != '\0') {
        const char *begin;
        const char *end;

        while (*cursor == ' ' || *cursor == ',') {
            cursor += 1;
        }
        if (*cursor == '\0') {
            break;
        }
        begin = cursor;
        while (*cursor != '\0' && *cursor != ',') {
            cursor += 1;
        }
        end = cursor;
        while (end > begin && end[-1] == ' ') {
            end -= 1;
        }
        if (end == begin ||
            !hala_text__token_is_known(begin, (size_t) (end - begin), known_values, known_count)) {
            return 0;
        }
    }
    return 1;
}

static int hala_text__metric_passes(const char *comparator, double actual, double threshold) {
    if (comparator == NULL) {
        return 0;
    }
    if (strcmp(comparator, ">=") == 0) {
        return actual >= threshold;
    }
    if (strcmp(comparator, "<=") == 0) {
        return actual <= threshold;
    }
    if (strcmp(comparator, "==") == 0) {
        return actual == threshold;
    }
    return 0;
}

static int hala_text__acceptance_case_selected(const hala_text_acceptance_case_entry *entry,
                                               int public_only) {
    if (entry == NULL) {
        return 0;
    }
    if (!public_only) {
        return 1;
    }
    if (sizeof(hala_text__packet_acceptance_case_ids) /
            sizeof(hala_text__packet_acceptance_case_ids[0]) >
        0U) {
        return hala_text__token_is_known(entry->case_id,
                                         strlen(entry->case_id),
                                         hala_text__packet_acceptance_case_ids,
                                         sizeof(hala_text__packet_acceptance_case_ids) /
                                             sizeof(hala_text__packet_acceptance_case_ids[0]));
    }
    return entry->public_case != 0;
}

static int hala_text__acceptance_gate_selected(const hala_text_acceptance_gate *entry,
                                               int public_only) {
    if (entry == NULL) {
        return 0;
    }
    if (!public_only) {
        return 1;
    }
    if (sizeof(hala_text__packet_acceptance_gate_ids) /
            sizeof(hala_text__packet_acceptance_gate_ids[0]) >
        0U) {
        return hala_text__token_is_known(entry->gate_id,
                                         strlen(entry->gate_id),
                                         hala_text__packet_acceptance_gate_ids,
                                         sizeof(hala_text__packet_acceptance_gate_ids) /
                                             sizeof(hala_text__packet_acceptance_gate_ids[0]));
    }
    return 0;
}

static double hala_text__validated_task_sheet_completion(void) {
    size_t total = sizeof(hala_text__task_sheet_entries) / sizeof(hala_text__task_sheet_entries[0]);
    size_t satisfied = 0U;
    size_t index;

    if (total == 0U) {
        return 0.0;
    }
    for (index = 0U; index < total; ++index) {
        hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
        size_t diagnostic_count = 0U;

        if (hala_text_validate_task_sheet_entry(&hala_text__task_sheet_entries[index],
                                                diagnostics,
                                                &diagnostic_count,
                                                HALA_TEXT_MAX_DIAGNOSTICS)) {
            satisfied += 1U;
        }
    }
    return (double) satisfied / (double) total;
}

static double hala_text__validated_term_alias_completion(void) {
    size_t total = sizeof(hala_text__term_alias_records) / sizeof(hala_text__term_alias_records[0]);
    size_t satisfied = 0U;
    size_t index;

    if (total == 0U) {
        return 0.0;
    }
    for (index = 0U; index < total; ++index) {
        hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
        size_t diagnostic_count = 0U;

        if (hala_text_validate_term_alias_record(&hala_text__term_alias_records[index],
                                                 diagnostics,
                                                 &diagnostic_count,
                                                 HALA_TEXT_MAX_DIAGNOSTICS)) {
            satisfied += 1U;
        }
    }
    return (double) satisfied / (double) total;
}

static double hala_text__validated_relation_sample_completion(void) {
    size_t total =
        sizeof(hala_text__entity_relation_samples) / sizeof(hala_text__entity_relation_samples[0]);
    size_t satisfied = 0U;
    size_t index;

    if (total == 0U) {
        return 0.0;
    }
    for (index = 0U; index < total; ++index) {
        hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
        size_t diagnostic_count = 0U;

        if (hala_text_validate_entity_relation_sample(&hala_text__entity_relation_samples[index],
                                                      diagnostics,
                                                      &diagnostic_count,
                                                      HALA_TEXT_MAX_DIAGNOSTICS)) {
            satisfied += 1U;
        }
    }
    return (double) satisfied / (double) total;
}

static double hala_text__validated_lexical_trace_completion(void) {
    size_t total = sizeof(hala_text__lexical_trace_samples) / sizeof(hala_text__lexical_trace_samples[0]);
    size_t satisfied = 0U;
    size_t index;

    if (total == 0U) {
        return 0.0;
    }
    for (index = 0U; index < total; ++index) {
        hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
        size_t diagnostic_count = 0U;

        if (hala_text_validate_lexical_trace_sample(&hala_text__lexical_trace_samples[index],
                                                    diagnostics,
                                                    &diagnostic_count,
                                                    HALA_TEXT_MAX_DIAGNOSTICS)) {
            satisfied += 1U;
        }
    }
    return (double) satisfied / (double) total;
}

static int hala_text__acceptance_metric_value(
    const hala_text_acceptance_suite_evaluation *evaluation,
    const char *metric_id,
    double *out_value) {
    if (evaluation == NULL || metric_id == NULL || out_value == NULL) {
        return 0;
    }
    if (strcmp(metric_id, "public_case_pass_ratio") == 0) {
        *out_value = evaluation->public_case_pass_ratio;
        return 1;
    }
    if (strcmp(metric_id, "public_encoding_variant_count") == 0) {
        *out_value = evaluation->public_encoding_variant_count;
        return 1;
    }
    if (strcmp(metric_id, "min_decoded_character_ratio") == 0) {
        *out_value = evaluation->min_decoded_character_ratio;
        return 1;
    }
    if (strcmp(metric_id, "max_control_code_residue") == 0) {
        *out_value = (double) evaluation->max_control_code_residue;
        return 1;
    }
    if (strcmp(metric_id, "term_alias_field_completion") == 0) {
        *out_value = evaluation->term_alias_field_completion;
        return 1;
    }
    if (strcmp(metric_id, "relation_sample_field_completion") == 0) {
        *out_value = evaluation->relation_sample_field_completion;
        return 1;
    }
    if (strcmp(metric_id, "task_sheet_field_completion") == 0) {
        *out_value = evaluation->task_sheet_field_completion;
        return 1;
    }
    if (strcmp(metric_id, "lexical_trace_field_completion") == 0) {
        *out_value = evaluation->lexical_trace_field_completion;
        return 1;
    }
    if (strcmp(metric_id, "max_normalized_bytes_per_character") == 0) {
        *out_value = evaluation->max_normalized_bytes_per_character;
        return 1;
    }
    if (strcmp(metric_id, "max_metadata_overhead_ratio") == 0) {
        *out_value = evaluation->max_metadata_overhead_ratio;
        return 1;
    }
    return 0;
}

const hala_text_runtime_binding *hala_text_runtime_bindings(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__runtime_bindings) / sizeof(hala_text__runtime_bindings[0]);
    }
    return hala_text__runtime_bindings;
}

const hala_text_capability_commitment *hala_text_capability_commitments(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__capability_commitments) / sizeof(hala_text__capability_commitments[0]);
    }
    return hala_text__capability_commitments;
}

const hala_text_promotion_milestone *hala_text_promotion_milestones(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__promotion_milestones) / sizeof(hala_text__promotion_milestones[0]);
    }
    return hala_text__promotion_milestones;
}

const hala_text_external_bridge_plan *hala_text_external_bridge_plans(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__external_bridge_plans) / sizeof(hala_text__external_bridge_plans[0]);
    }
    return hala_text__external_bridge_plans;
}

const hala_text_formal_asset_return_path *hala_text_formal_asset_return_paths(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__formal_asset_return_paths) / sizeof(hala_text__formal_asset_return_paths[0]);
    }
    return hala_text__formal_asset_return_paths;
}

const hala_text_dependency_alignment *hala_text_dependency_alignments(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__dependency_alignments) / sizeof(hala_text__dependency_alignments[0]);
    }
    return hala_text__dependency_alignments;
}

const hala_text_documentation_asset *hala_text_documentation_assets(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__documentation_assets) / sizeof(hala_text__documentation_assets[0]);
    }
    return hala_text__documentation_assets;
}

const hala_text_stage_checklist_item *hala_text_stage_checklist(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__stage_checklist) / sizeof(hala_text__stage_checklist[0]);
    }
    return hala_text__stage_checklist;
}

const hala_text_workflow_service *hala_text_workflow_services(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__workflow_services) / sizeof(hala_text__workflow_services[0]);
    }
    return hala_text__workflow_services;
}

const hala_text_foundation_alignment_entry *hala_text_shared_foundation_entries(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__shared_foundation_entries) / sizeof(hala_text__shared_foundation_entries[0]);
    }
    return hala_text__shared_foundation_entries;
}

const hala_text_acceptance_threshold_entry *hala_text_acceptance_threshold_entries(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__acceptance_threshold_entries) / sizeof(hala_text__acceptance_threshold_entries[0]);
    }
    return hala_text__acceptance_threshold_entries;
}

const hala_text_bridge_policy_entry *hala_text_external_bridge_policy_entries(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__bridge_policy_entries) / sizeof(hala_text__bridge_policy_entries[0]);
    }
    return hala_text__bridge_policy_entries;
}

const hala_text_corpus_catalog_entry *hala_text_corpus_catalog_entries(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__corpus_catalog_entries) / sizeof(hala_text__corpus_catalog_entries[0]);
    }
    return hala_text__corpus_catalog_entries;
}

const hala_text_task_sheet_entry *hala_text_task_sheet_entries(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__task_sheet_entries) / sizeof(hala_text__task_sheet_entries[0]);
    }
    return hala_text__task_sheet_entries;
}

const hala_text_term_alias_record *hala_text_term_alias_records(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__term_alias_records) / sizeof(hala_text__term_alias_records[0]);
    }
    return hala_text__term_alias_records;
}

const hala_text_entity_relation_sample *hala_text_entity_relation_samples(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__entity_relation_samples) / sizeof(hala_text__entity_relation_samples[0]);
    }
    return hala_text__entity_relation_samples;
}

const hala_text_lexical_trace_sample_entry *hala_text_rule_lexical_trace_samples(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__lexical_trace_samples) / sizeof(hala_text__lexical_trace_samples[0]);
    }
    return hala_text__lexical_trace_samples;
}

const hala_text_acceptance_case_entry *hala_text_acceptance_cases(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__acceptance_cases) / sizeof(hala_text__acceptance_cases[0]);
    }
    return hala_text__acceptance_cases;
}

const hala_text_formal_object *hala_text_formal_objects(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__formal_objects) / sizeof(hala_text__formal_objects[0]);
    }
    return hala_text__formal_objects;
}

const hala_text_object_semantic_contract *hala_text_object_semantic_contracts(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__object_semantic_contracts) / sizeof(hala_text__object_semantic_contracts[0]);
    }
    return hala_text__object_semantic_contracts;
}

const hala_text_workflow_contract *hala_text_workflow_contracts(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__workflow_contracts) / sizeof(hala_text__workflow_contracts[0]);
    }
    return hala_text__workflow_contracts;
}

const hala_text_acceptance_gate *hala_text_acceptance_gates(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__acceptance_gates) / sizeof(hala_text__acceptance_gates[0]);
    }
    return hala_text__acceptance_gates;
}

const hala_text_template_asset *hala_text_template_assets(size_t *count) {
    if (count != NULL) {
        *count = sizeof(hala_text__template_assets) / sizeof(hala_text__template_assets[0]);
    }
    return hala_text__template_assets;
}

const hala_text_foundation_packet_manifest *hala_text_foundation_packet(void) {
    return &hala_text__foundation_packet_manifest;
}

static const hala_text_template_asset *hala_text__find_template_asset(
    const char *template_id) {
    const hala_text_template_asset *assets = NULL;
    size_t count = 0U;
    size_t index = 0U;

    if (template_id == NULL || template_id[0] == '\0') {
        return NULL;
    }
    assets = hala_text_template_assets(&count);
    for (index = 0U; index < count; ++index) {
        if (strcmp(assets[index].template_id, template_id) == 0) {
            return &assets[index];
        }
    }
    return NULL;
}

static const hala_text_external_bridge_plan *hala_text__find_external_bridge_plan(
    const char *bridge_id) {
    const hala_text_external_bridge_plan *plans = NULL;
    size_t count = 0U;
    size_t index = 0U;

    if (bridge_id == NULL || bridge_id[0] == '\0') {
        return NULL;
    }
    plans = hala_text_external_bridge_plans(&count);
    for (index = 0U; index < count; ++index) {
        if (strcmp(plans[index].bridge_id, bridge_id) == 0) {
            return &plans[index];
        }
    }
    return NULL;
}

static const hala_text_corpus_catalog_entry *hala_text__find_catalog_entry(
    const hala_text_corpus_catalog_entry *entries,
    size_t entry_count,
    const char *corpus_id) {
    size_t index = 0U;

    if (entries == NULL || corpus_id == NULL || corpus_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].corpus_id, corpus_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_task_sheet_entry *hala_text__find_task_sheet_entry(
    const hala_text_task_sheet_entry *entries,
    size_t entry_count,
    const char *task_id) {
    size_t index = 0U;

    if (entries == NULL || task_id == NULL || task_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].task_id, task_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_term_alias_record *hala_text__find_term_alias_record(
    const hala_text_term_alias_record *entries,
    size_t entry_count,
    const char *term_id) {
    size_t index = 0U;

    if (entries == NULL || term_id == NULL || term_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].term_id, term_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_entity_relation_sample *hala_text__find_relation_sample_entry(
    const hala_text_entity_relation_sample *entries,
    size_t entry_count,
    const char *sample_id) {
    size_t index = 0U;

    if (entries == NULL || sample_id == NULL || sample_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].sample_id, sample_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_template_asset *hala_text__find_template_asset_entry(
    const hala_text_template_asset *entries,
    size_t entry_count,
    const char *template_id) {
    size_t index = 0U;

    if (entries == NULL || template_id == NULL || template_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].template_id, template_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_runtime_binding *hala_text__find_runtime_binding_entry(
    const hala_text_runtime_binding *entries,
    size_t entry_count,
    const char *binding_id) {
    size_t index = 0U;

    if (entries == NULL || binding_id == NULL) {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].binding_id, binding_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_capability_commitment *
hala_text__find_capability_commitment_entry(
    const hala_text_capability_commitment *entries,
    size_t entry_count,
    const char *capability_id) {
    size_t index = 0U;

    if (entries == NULL || capability_id == NULL) {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].capability_id, capability_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_promotion_milestone *
hala_text__find_promotion_milestone_entry(
    const hala_text_promotion_milestone *entries,
    size_t entry_count,
    const char *milestone_id) {
    size_t index = 0U;

    if (entries == NULL || milestone_id == NULL) {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].milestone_id, milestone_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_dependency_alignment *
hala_text__find_dependency_alignment_entry(
    const hala_text_dependency_alignment *entries,
    size_t entry_count,
    const char *relation_id) {
    size_t index = 0U;

    if (entries == NULL || relation_id == NULL) {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].relation_id, relation_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_documentation_asset *hala_text__find_documentation_asset_entry(
    const hala_text_documentation_asset *entries,
    size_t entry_count,
    const char *document_id) {
    size_t index = 0U;

    if (entries == NULL || document_id == NULL || document_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].document_id, document_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_external_bridge_plan *hala_text__find_external_bridge_plan_entry(
    const hala_text_external_bridge_plan *entries,
    size_t entry_count,
    const char *bridge_id) {
    size_t index = 0U;

    if (entries == NULL || bridge_id == NULL || bridge_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].bridge_id, bridge_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_formal_asset_return_path *hala_text__find_formal_asset_return_path_entry(
    const hala_text_formal_asset_return_path *entries,
    size_t entry_count,
    const char *asset_id) {
    size_t index = 0U;

    if (entries == NULL || asset_id == NULL || asset_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].asset_id, asset_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_stage_checklist_item *hala_text__find_stage_checklist_item_entry(
    const hala_text_stage_checklist_item *entries,
    size_t entry_count,
    const char *checklist_id) {
    size_t index = 0U;

    if (entries == NULL || checklist_id == NULL || checklist_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].checklist_id, checklist_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_lexical_trace_sample_entry *hala_text__find_lexical_trace_sample_entry(
    const hala_text_lexical_trace_sample_entry *entries,
    size_t entry_count,
    const char *trace_id) {
    size_t index = 0U;

    if (entries == NULL || trace_id == NULL || trace_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].trace_id, trace_id) == 0) {
            return &entries[index];
        }
    }
    return NULL;
}

static const hala_text_acceptance_evaluation *hala_text__find_acceptance_case_report(
    const hala_text_acceptance_evaluation *reports,
    size_t report_count,
    const char *case_id) {
    size_t index = 0U;

    if (reports == NULL || case_id == NULL || case_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < report_count; ++index) {
        if (strcmp(reports[index].case_id, case_id) == 0) {
            return &reports[index];
        }
    }
    return NULL;
}

static const hala_text_acceptance_gate_report *hala_text__find_acceptance_gate_report(
    const hala_text_acceptance_gate_report *reports,
    size_t report_count,
    const char *gate_id) {
    size_t index = 0U;

    if (reports == NULL || gate_id == NULL || gate_id[0] == '\0') {
        return NULL;
    }
    for (index = 0U; index < report_count; ++index) {
        if (strcmp(reports[index].gate_id, gate_id) == 0) {
            return &reports[index];
        }
    }
    return NULL;
}

static const hala_text_corpus_catalog_entry *hala_text__find_catalog_entry_by_id(
    const char *corpus_id) {
    const hala_text_corpus_catalog_entry *entries = NULL;
    size_t count = 0U;

    if (corpus_id == NULL || corpus_id[0] == '\0') {
        return NULL;
    }
    entries = hala_text_corpus_catalog_entries(&count);
    return hala_text__find_catalog_entry(entries, count, corpus_id);
}

static int hala_text__bridge_matches_catalog_entry(
    const hala_text_external_bridge_plan *bridge_plan,
    const hala_text_corpus_catalog_entry *entry) {
    if (bridge_plan == NULL || entry == NULL) {
        return 0;
    }
    if (strcmp(bridge_plan->source_family, "xml") == 0) {
        return entry->format_hint == HALA_TEXT_FORMAT_XML ||
               entry->format_hint == HALA_TEXT_FORMAT_JATS ||
               entry->format_hint == HALA_TEXT_FORMAT_TEI;
    }
    return 0;
}

static int hala_text__task_uses_bridge_source_family(
    const hala_text_task_sheet_entry *entry,
    const hala_text_external_bridge_plan *bridge_plan) {
    const char *cursor = NULL;
    const char *item_begin = NULL;
    const char *item_end = NULL;
    char corpus_id[HALA_TEXT_MAX_ID];

    if (entry == NULL || bridge_plan == NULL ||
        !hala_text__validate_required_string(entry->input_corpus_ids)) {
        return 0;
    }
    cursor = entry->input_corpus_ids;
    while (hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
        const hala_text_corpus_catalog_entry *catalog_entry = NULL;

        hala_text__copy_trimmed_range(corpus_id,
                                      sizeof(corpus_id),
                                      item_begin,
                                      item_end);
        catalog_entry = hala_text__find_catalog_entry_by_id(corpus_id);
        if (hala_text__bridge_matches_catalog_entry(bridge_plan, catalog_entry)) {
            return 1;
        }
    }
    return 0;
}

int hala_text_validate_catalog_entry(const hala_text_corpus_catalog_entry *entry,
                                     hala_text_diagnostic *diagnostics,
                                     size_t *diagnostic_count,
                                     size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CATALOG_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Catalog entry pointer is null",
                             "object",
                             "text_corpus_catalog_entry");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->corpus_id)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CATALOG_MISSING_ID",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Corpus catalog entry requires corpus_id",
                             "field",
                             "corpus_id");
    }
    if (entry->format_hint == HALA_TEXT_FORMAT_UNKNOWN) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CATALOG_MISSING_FORMAT",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Corpus catalog entry requires an explicit format",
                             "field",
                             "format_hint");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CATALOG_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Corpus catalog entry must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    if (!hala_text__validate_required_string(entry->workspace_views) ||
        !hala_text__validate_required_string(entry->reuse_targets) ||
        !hala_text__validate_required_string(entry->comparison_group) ||
        !hala_text__validate_required_string(entry->archive_policy)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CATALOG_WORKSPACE_SEMANTICS_MISSING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Corpus catalog entry must freeze workspace view, reuse, compare, and archive semantics",
                             "field",
                             "workspace_views,reuse_targets,comparison_group,archive_policy");
    }
    if (entry->diagnostic_trace_count == 0U) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CATALOG_TRACE_RECOMMENDED",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Corpus catalog entry should carry diagnostic trace records",
                             "field",
                             "diagnostic_trace_count");
    }
    return ok;
}

int hala_text_validate_task_sheet_entry(const hala_text_task_sheet_entry *entry,
                                        hala_text_diagnostic *diagnostics,
                                        size_t *diagnostic_count,
                                        size_t max_diagnostics) {
    const hala_text_external_bridge_plan *bridge_plans = NULL;
    size_t bridge_count = 0U;
    size_t bridge_index = 0U;
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TASK_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Task sheet entry pointer is null",
                             "object",
                             "literature_parsing_task_sheet");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->task_id) ||
        !hala_text__validate_required_string(entry->workflow_id)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TASK_MISSING_CORE_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Task sheet entry requires task_id and workflow_id",
                             "field",
                             "task_id,workflow_id");
    }
    if (!hala_text__validate_required_string(entry->primary_role)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TASK_MISSING_ROLE",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Task sheet entry requires a serving role",
                             "field",
                             "primary_role");
    }
    if (!hala_text__validate_required_string(entry->scheduler_lane) ||
        !hala_text__validate_required_string(entry->downstream_workflows) ||
        !hala_text__validate_required_string(entry->template_ids)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TASK_ROUTING_FIELDS_MISSING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Task sheet entry requires scheduler lane, downstream workflows, and template references",
                             "field",
                             "scheduler_lane,downstream_workflows,template_ids");
    }
    if (!hala_text__validate_required_string(entry->workspace_object_kind)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TASK_OBJECT_KIND_MISSING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Task sheet entry requires a frozen workspace object kind marker",
                             "field",
                             "workspace_object_kind");
    }
    if (entry->diagnostic_trace_count == 0U) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TASK_TRACE_RECOMMENDED",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Task sheet entry should carry diagnostic trace records",
                             "field",
                             "diagnostic_trace_count");
    }
    bridge_plans = hala_text_external_bridge_plans(&bridge_count);
    {
        char missing_bridge_ids[HALA_TEXT_MAX_LIST];

        memset(missing_bridge_ids, 0, sizeof(missing_bridge_ids));
        for (bridge_index = 0U; bridge_index < bridge_count; ++bridge_index) {
            const hala_text_external_bridge_plan *bridge_plan = &bridge_plans[bridge_index];

            if (!hala_text__task_uses_bridge_source_family(entry, bridge_plan) ||
                hala_text__csv_contains_span(entry->required_bridge_ids,
                                             bridge_plan->bridge_id,
                                             strlen(bridge_plan->bridge_id))) {
                continue;
            }
            ok = 0;
            hala_text__append_csv_value_unique(missing_bridge_ids,
                                               sizeof(missing_bridge_ids),
                                               bridge_plan->bridge_id);
        }
        if (missing_bridge_ids[0] != '\0') {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TASK_BRIDGE_DECLARATION_MISSING",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Task sheet consumes bridge-only corpus inputs without declaring the required bridge plan",
                                 "missing_bridge_ids",
                                 missing_bridge_ids);
        }
    }
    if (hala_text__validate_required_string(entry->required_bridge_ids)) {
        const char *cursor = entry->required_bridge_ids;
        const char *item_begin = NULL;
        const char *item_end = NULL;
        char bridge_id[HALA_TEXT_MAX_ID];

        while (hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
            const hala_text_external_bridge_plan *bridge_plan = NULL;

            hala_text__copy_trimmed_range(bridge_id,
                                          sizeof(bridge_id),
                                          item_begin,
                                          item_end);
            bridge_plan = hala_text__find_external_bridge_plan(bridge_id);
            if (bridge_plan == NULL) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_TASK_BRIDGE_REFERENCE_UNKNOWN",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Task sheet references an unknown external bridge plan",
                                     "bridge_id",
                                     bridge_id);
                continue;
            }
            if (!hala_text__csv_contains_span(bridge_plan->workflow_lanes,
                                              entry->workflow_id,
                                              strlen(entry->workflow_id))) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_TASK_BRIDGE_WORKFLOW_MISMATCH",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Task sheet bridge declaration is not routed through the task primary workflow",
                                     "bridge_id",
                                     bridge_id);
            }
            if (!hala_text__task_uses_bridge_source_family(entry, bridge_plan)) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_TASK_BRIDGE_SOURCE_MISMATCH",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Task sheet bridge declaration does not match any declared input corpus family",
                                     "bridge_id",
                                     bridge_id);
            }
        }
    }
    return ok;
}

int hala_text_validate_term_alias_record(const hala_text_term_alias_record *record,
                                         hala_text_diagnostic *diagnostics,
                                         size_t *diagnostic_count,
                                         size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0;
    }
    if (record == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TERM_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Term alias record pointer is null",
                             "object",
                             "term_alias_glossary");
        return 0;
    }
    if (!hala_text__validate_required_string(record->term_id) ||
        !hala_text__validate_required_string(record->canonical_name) ||
        !hala_text__validate_required_string(record->primary_alias)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TERM_MISSING_CORE_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Term alias record requires term_id, canonical_name and primary_alias",
                             "field",
                             "term_id,canonical_name,primary_alias");
    }
    if (!hala_text__validate_required_string(record->revision)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TERM_MISSING_REVISION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Term alias record requires an explicit revision label",
                             "field",
                             "revision");
    }
    if (!hala_text__validate_required_string(record->owner_workflows) ||
        !hala_text__validate_required_string(record->lineage_tags) ||
        !hala_text__validate_required_string(record->diagnostic_labels)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TERM_TRACE_FIELDS_MISSING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Term alias record requires owner workflows, lineage tags, and diagnostic labels",
                             "field",
                             "owner_workflows,lineage_tags,diagnostic_labels");
    }
    if (record->diagnostic_trace_count == 0U) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TERM_TRACE_RECOMMENDED",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Term alias record should carry diagnostic trace records",
                             "field",
                             "diagnostic_trace_count");
    }
    return ok;
}

int hala_text_validate_entity_relation_sample(
    const hala_text_entity_relation_sample *sample,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0;
    }
    if (sample == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RELATION_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Entity relation sample pointer is null",
                             "object",
                             "entity_relation_sample_set");
        return 0;
    }
    if (!hala_text__validate_required_string(sample->sample_id) ||
        !hala_text__validate_required_string(sample->head_term_id) ||
        !hala_text__validate_required_string(sample->tail_term_id) ||
        !hala_text__validate_required_string(sample->relation_type)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RELATION_MISSING_CORE_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Entity relation sample requires identifiers and relation_type",
                             "field",
                             "sample_id,head_term_id,tail_term_id,relation_type");
    }
    if (!hala_text__validate_required_string(sample->evidence_text)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RELATION_MISSING_EVIDENCE",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Entity relation sample requires evidence_text",
                             "field",
                             "evidence_text");
    }
    if (!hala_text__validate_required_string(sample->consumer_workflows)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RELATION_CONSUMER_WORKFLOWS_MISSING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Entity relation sample requires consumer workflow routing metadata",
                             "field",
                             "consumer_workflows");
    }
    if (sample->diagnostic_trace_count == 0U) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RELATION_TRACE_RECOMMENDED",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Entity relation sample should carry diagnostic trace records",
                             "field",
                             "diagnostic_trace_count");
    }
    return ok;
}

int hala_text_validate_lexical_trace_sample(
    const hala_text_lexical_trace_sample_entry *entry,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics) {
    int ok = 1;
    size_t index;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_LEXICAL_TRACE_SAMPLE_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Lexical trace sample pointer is null",
                             "object",
                             "rule_lexical_trace_sample");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->trace_id) ||
        !hala_text__validate_required_string(entry->document_id) ||
        !hala_text__validate_required_string(entry->asset_path) ||
        !hala_text__validate_required_string(entry->scenario) ||
        !hala_text__validate_required_string(entry->workflow_lane) ||
        !hala_text__validate_required_string(entry->benchmark_label) ||
        !hala_text__validate_required_string(entry->promotion_target) ||
        !hala_text__validate_required_string(entry->rules_seen) ||
        !hala_text__validate_required_string(entry->status)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_LEXICAL_TRACE_SAMPLE_FIELDS_MISSING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Lexical trace sample requires trace identity, workflow routing, benchmark label, and frozen status",
                             "trace_id",
                             entry->trace_id);
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_LEXICAL_TRACE_SAMPLE_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Lexical trace sample must carry a frozen version tag",
                             "trace_id",
                             entry->trace_id);
    }
    if (!hala_text__csv_values_are_known(entry->rules_seen,
                                         hala_text__lexical_rule_ids,
                                         sizeof(hala_text__lexical_rule_ids) / sizeof(hala_text__lexical_rule_ids[0]))) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_LEXICAL_TRACE_SAMPLE_RULE_UNKNOWN",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Lexical trace sample uses rule identifiers outside the frozen lexical rule set",
                             "trace_id",
                             entry->trace_id);
    }
    if (!hala_text__token_is_known(entry->status,
                                   strlen(entry->status),
                                   hala_text__lexical_trace_statuses,
                                   sizeof(hala_text__lexical_trace_statuses) / sizeof(hala_text__lexical_trace_statuses[0]))) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_LEXICAL_TRACE_SAMPLE_STATUS_UNKNOWN",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Lexical trace sample status must stay within the frozen packet statuses",
                             "trace_id",
                             entry->trace_id);
    }
    if (entry->tokens == NULL || entry->token_preview_count == 0U ||
        entry->token_preview_count > entry->token_count) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_LEXICAL_TRACE_SAMPLE_PREVIEW_INVALID",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Lexical trace sample must expose a bounded preview token slice",
                             "trace_id",
                             entry->trace_id);
    }
    if (entry->token_count == 0U || entry->line_count == 0U || entry->max_token_bytes == 0U) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_LEXICAL_TRACE_SAMPLE_COUNTS_INVALID",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Lexical trace sample must expose non-zero token, line, and width counts",
                             "trace_id",
                             entry->trace_id);
    }
    if (entry->word_count + entry->number_count + entry->punctuation_count +
            entry->symbol_count + entry->separator_count >
        entry->token_count) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_LEXICAL_TRACE_SAMPLE_TOTALS_INVALID",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Lexical trace sample category totals exceed the frozen token count",
                             "trace_id",
                             entry->trace_id);
    }
    if (entry->diagnostic_trace_count == 0U || entry->diagnostics_count == 0U) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_LEXICAL_TRACE_SAMPLE_DIAGNOSTICS_MISSING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Lexical trace sample must carry frozen diagnostic coverage for promotion review",
                             "trace_id",
                             entry->trace_id);
    }
    if (entry->tokens != NULL && entry->token_preview_count > 0U) {
        uint32_t expected_ordinal = entry->tokens[0].ordinal;
        uint64_t previous_offset = 0U;

        for (index = 0U; index < entry->token_preview_count; ++index) {
            const hala_text_lexical_token *token = &entry->tokens[index];
            if (index == 0U) {
                expected_ordinal = token->ordinal;
            }
            if (token->kind == HALA_TEXT_LEXICAL_TOKEN_UNKNOWN ||
                token->byte_length == 0U || token->line == 0U || token->column == 0U ||
                !hala_text__validate_required_string(token->rule_id) ||
                !hala_text__validate_required_string(token->surface)) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_LEXICAL_TRACE_SAMPLE_TOKEN_INVALID",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Lexical trace sample preview token is missing kind, span, or surface fields",
                                     "trace_id",
                                     entry->trace_id);
                break;
            }
            if (!hala_text__token_is_known(token->rule_id,
                                           strlen(token->rule_id),
                                           hala_text__lexical_rule_ids,
                                           sizeof(hala_text__lexical_rule_ids) / sizeof(hala_text__lexical_rule_ids[0]))) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_LEXICAL_TRACE_SAMPLE_TOKEN_RULE_UNKNOWN",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Lexical trace sample preview token references an unknown rule identifier",
                                     "trace_id",
                                     entry->trace_id);
                break;
            }
            if (token->ordinal != expected_ordinal) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_LEXICAL_TRACE_SAMPLE_TOKEN_ORDINAL",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Lexical trace sample preview token ordinals must be contiguous",
                                     "trace_id",
                                     entry->trace_id);
                break;
            }
            if (index > 0U && token->byte_offset < previous_offset) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_LEXICAL_TRACE_SAMPLE_TOKEN_OFFSET",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Lexical trace sample preview token offsets must be monotonic",
                                     "trace_id",
                                     entry->trace_id);
                break;
            }
            previous_offset = token->byte_offset;
            expected_ordinal += 1U;
        }
    }
    return ok;
}

int hala_text_validate_acceptance_case(const hala_text_acceptance_case_entry *entry,
                                       hala_text_diagnostic *diagnostics,
                                       size_t *diagnostic_count,
                                       size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance case pointer is null",
                             "object",
                             "text_acceptance_case");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->case_id)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_MISSING_ID",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance case requires case_id",
                             "field",
                             "case_id");
    }
    if (entry->format_kind == HALA_TEXT_FORMAT_UNKNOWN) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_MISSING_FORMAT",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance case requires an explicit format kind",
                             "field",
                             "format_kind");
    }
    if (entry->expected_encoding == HALA_TEXT_ENCODING_UNKNOWN) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_MISSING_ENCODING",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance case requires an explicit expected encoding",
                             "field",
                             "expected_encoding");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance case must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_formal_object(const hala_text_formal_object *entry,
                                     hala_text_diagnostic *diagnostics,
                                     size_t *diagnostic_count,
                                     size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FORMAL_OBJECT_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Formal object pointer is null",
                             "object",
                             "text_formal_object");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->object_id) ||
        !hala_text__validate_required_string(entry->display_name) ||
        !hala_text__validate_required_string(entry->asset_path) ||
        !hala_text__validate_required_string(entry->required_by_workflows) ||
        !hala_text__validate_required_string(entry->integration_targets)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FORMAL_OBJECT_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Formal object requires identifiers, asset path, workflows, and integration targets",
                             "field",
                             "object_id,asset_path,required_by_workflows,integration_targets");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FORMAL_OBJECT_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Formal object must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_object_semantic_contract(const hala_text_object_semantic_contract *entry,
                                                hala_text_diagnostic *diagnostics,
                                                size_t *diagnostic_count,
                                                size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_OBJECT_SEMANTIC_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Object semantic contract pointer is null",
                             "object",
                             "text_object_semantic_contract");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->object_id) ||
        !hala_text__validate_required_string(entry->record_kind) ||
        !hala_text__validate_required_string(entry->asset_path) ||
        !hala_text__validate_required_string(entry->primary_key) ||
        !hala_text__validate_required_string(entry->field_names) ||
        !hala_text__validate_required_string(entry->integration_fields) ||
        !hala_text__validate_required_string(entry->trace_fields)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_OBJECT_SEMANTIC_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Object semantic contract requires object_id, record_kind, asset_path, primary_key, field_names, integration_fields, and trace_fields",
                             "field",
                             "object_id,record_kind,asset_path,primary_key,field_names,integration_fields,trace_fields");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_OBJECT_SEMANTIC_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Object semantic contract must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_workflow_contract(const hala_text_workflow_contract *entry,
                                         hala_text_diagnostic *diagnostics,
                                         size_t *diagnostic_count,
                                         size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKFLOW_CONTRACT_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Workflow contract pointer is null",
                             "object",
                             "text_workflow_contract");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->workflow_id) ||
        !hala_text__validate_required_string(entry->display_name) ||
        !hala_text__validate_required_string(entry->required_objects) ||
        !hala_text__validate_required_string(entry->outputs)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKFLOW_CONTRACT_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Workflow contract requires identifiers, required objects, and outputs",
                             "field",
                             "workflow_id,required_objects,outputs");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKFLOW_CONTRACT_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Workflow contract must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_acceptance_gate(const hala_text_acceptance_gate *entry,
                                       hala_text_diagnostic *diagnostics,
                                       size_t *diagnostic_count,
                                       size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_GATE_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance gate pointer is null",
                             "object",
                             "text_acceptance_gate");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->gate_id) ||
        !hala_text__validate_required_string(entry->metric_id) ||
        !hala_text__validate_required_string(entry->comparator) ||
        !hala_text__validate_required_string(entry->unit) ||
        !hala_text__validate_required_string(entry->evidence_assets)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_GATE_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance gate requires identifiers, comparator, unit, and evidence assets",
                             "field",
                             "gate_id,metric_id,comparator,unit,evidence_assets");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_GATE_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance gate must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_template_asset(const hala_text_template_asset *entry,
                                      hala_text_diagnostic *diagnostics,
                                      size_t *diagnostic_count,
                                      size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TEMPLATE_ASSET_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Template asset pointer is null",
                             "object",
                             "text_template_asset");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->template_id) ||
        !hala_text__validate_required_string(entry->scenario) ||
        !hala_text__validate_required_string(entry->workflow_id) ||
        !hala_text__validate_required_string(entry->asset_path) ||
        !hala_text__validate_required_string(entry->reference_profile)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TEMPLATE_ASSET_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Template asset requires identifiers, workflow_id, asset_path, and reference_profile",
                             "field",
                             "template_id,workflow_id,asset_path,reference_profile");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_TEMPLATE_ASSET_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Template asset must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

static int hala_text__task_declares_bridge_for_catalog(
    const hala_text_task_sheet_entry *entry,
    const hala_text_corpus_catalog_entry *catalog_entry,
    const hala_text_external_bridge_plan *bridge_plan) {
    if (entry == NULL || catalog_entry == NULL || bridge_plan == NULL ||
        !hala_text__validate_required_string(catalog_entry->corpus_id) ||
        !hala_text__validate_required_string(bridge_plan->bridge_id)) {
        return 0;
    }
    return hala_text__csv_contains_span(entry->input_corpus_ids,
                                        catalog_entry->corpus_id,
                                        strlen(catalog_entry->corpus_id)) &&
           hala_text__csv_contains_span(entry->required_bridge_ids,
                                        bridge_plan->bridge_id,
                                        strlen(bridge_plan->bridge_id)) &&
           hala_text__task_uses_bridge_source_family(entry, bridge_plan);
}

int hala_text_audit_foundation_bridge_bindings(
    const hala_text_corpus_catalog_entry *catalog_entries,
    size_t catalog_count,
    const hala_text_task_sheet_entry *task_entries,
    size_t task_count,
    const hala_text_external_bridge_plan *bridge_entries,
    size_t bridge_count,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics) {
    size_t catalog_index = 0U;
    size_t bridge_index = 0U;
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if ((catalog_count > 0U && catalog_entries == NULL) ||
        (task_count > 0U && task_entries == NULL) ||
        (bridge_count > 0U && bridge_entries == NULL)) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_BRIDGE_BINDING_AUDIT_ARGUMENT",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Foundation bridge binding audit requires non-null catalog, task, and bridge tables for non-empty inputs",
                             "table",
                             "catalog_entries,task_entries,bridge_entries");
        return 0;
    }

    for (catalog_index = 0U; catalog_index < catalog_count; ++catalog_index) {
        const hala_text_corpus_catalog_entry *catalog_entry = &catalog_entries[catalog_index];
        char matching_bridge_ids[HALA_TEXT_MAX_LIST];
        size_t task_index = 0U;
        int has_task_binding = 0;

        memset(matching_bridge_ids, 0, sizeof(matching_bridge_ids));
        for (bridge_index = 0U; bridge_index < bridge_count; ++bridge_index) {
            const hala_text_external_bridge_plan *bridge_plan = &bridge_entries[bridge_index];

            if (!hala_text__bridge_matches_catalog_entry(bridge_plan, catalog_entry)) {
                continue;
            }
            hala_text__append_csv_value_unique(matching_bridge_ids,
                                               sizeof(matching_bridge_ids),
                                               bridge_plan->bridge_id);
            for (task_index = 0U; task_index < task_count; ++task_index) {
                if (hala_text__task_declares_bridge_for_catalog(&task_entries[task_index],
                                                                catalog_entry,
                                                                bridge_plan)) {
                    has_task_binding = 1;
                    break;
                }
            }
        }
        if (matching_bridge_ids[0] != '\0' && !has_task_binding) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_BRIDGE_TASK_GAP",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Bridge-backed corpus catalog entry is not covered by any task sheet declaration",
                                 "corpus_id",
                                 catalog_entry->corpus_id);
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_BRIDGE_TASK_GAP",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Bridge-backed corpus catalog entry is not covered by any task sheet declaration",
                                 "matching_bridge_ids",
                                 matching_bridge_ids);
        }
    }

    for (bridge_index = 0U; bridge_index < bridge_count; ++bridge_index) {
        const hala_text_external_bridge_plan *bridge_plan = &bridge_entries[bridge_index];
        char matching_corpus_ids[HALA_TEXT_MAX_LIST];
        int has_task_binding = 0;

        memset(matching_corpus_ids, 0, sizeof(matching_corpus_ids));
        for (catalog_index = 0U; catalog_index < catalog_count; ++catalog_index) {
            const hala_text_corpus_catalog_entry *catalog_entry = &catalog_entries[catalog_index];
            size_t task_index = 0U;

            if (!hala_text__bridge_matches_catalog_entry(bridge_plan, catalog_entry)) {
                continue;
            }
            hala_text__append_csv_value_unique(matching_corpus_ids,
                                               sizeof(matching_corpus_ids),
                                               catalog_entry->corpus_id);
            for (task_index = 0U; task_index < task_count; ++task_index) {
                if (hala_text__task_declares_bridge_for_catalog(&task_entries[task_index],
                                                                catalog_entry,
                                                                bridge_plan)) {
                    has_task_binding = 1;
                    break;
                }
            }
        }
        if (matching_corpus_ids[0] != '\0' && !has_task_binding) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_BRIDGE_TASK_BINDING_GAP",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "External bridge plan matches frozen corpus entries but is not declared by any task sheet binding",
                                 "bridge_id",
                                 bridge_plan->bridge_id);
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_BRIDGE_TASK_BINDING_GAP",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "External bridge plan matches frozen corpus entries but is not declared by any task sheet binding",
                                 "matching_corpus_ids",
                                 matching_corpus_ids);
        }
    }
    return ok;
}

int hala_text_validate_runtime_binding(const hala_text_runtime_binding *entry,
                                       hala_text_diagnostic *diagnostics,
                                       size_t *diagnostic_count,
                                       size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RUNTIME_BINDING_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Runtime binding pointer is null",
                             "object",
                             "text_runtime_binding");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->binding_id) ||
        !hala_text__validate_required_string(entry->shared_layer) ||
        !hala_text__validate_required_string(entry->target)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RUNTIME_BINDING_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Runtime binding requires binding_id, shared_layer, and target",
                             "field",
                             "binding_id,shared_layer,target");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RUNTIME_BINDING_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Runtime binding must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_workflow_service(const hala_text_workflow_service *entry,
                                        hala_text_diagnostic *diagnostics,
                                        size_t *diagnostic_count,
                                        size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKFLOW_SERVICE_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Workflow service pointer is null",
                             "object",
                             "text_workflow_service");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->workflow_id) ||
        !hala_text__validate_required_string(entry->status) ||
        !hala_text__validate_required_string(entry->entrypoints)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKFLOW_SERVICE_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Workflow service requires workflow_id, status, and entrypoints",
                             "field",
                             "workflow_id,status,entrypoints");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKFLOW_SERVICE_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Workflow service must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_foundation_alignment_entry(
    const hala_text_foundation_alignment_entry *entry,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FOUNDATION_ALIGNMENT_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Foundation alignment entry pointer is null",
                             "object",
                             "text_foundation_alignment_entry");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->alignment_id) ||
        !hala_text__validate_required_string(entry->summary)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FOUNDATION_ALIGNMENT_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Foundation alignment entry requires alignment_id and summary",
                             "field",
                             "alignment_id,summary");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FOUNDATION_ALIGNMENT_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Foundation alignment entry must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_acceptance_threshold_entry(
    const hala_text_acceptance_threshold_entry *entry,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_THRESHOLD_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance threshold entry pointer is null",
                             "object",
                             "text_acceptance_threshold_entry");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->profile_id) ||
        !hala_text__validate_required_string(entry->metric_id) ||
        !hala_text__validate_required_string(entry->value_type) ||
        !hala_text__validate_required_string(entry->comparator) ||
        !hala_text__validate_required_string(entry->unit)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_THRESHOLD_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance threshold entry requires profile_id, metric_id, value_type, comparator, and unit",
                             "field",
                             "profile_id,metric_id,value_type,comparator,unit");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_THRESHOLD_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance threshold entry must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    if (strcmp(entry->value_type, "numeric") != 0 &&
        strcmp(entry->value_type, "string_list") != 0) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_ACCEPTANCE_THRESHOLD_TYPE_UNKNOWN",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance threshold entry has an unknown value_type",
                             "metric_id",
                             entry->metric_id);
    }
    return ok;
}

int hala_text_validate_bridge_policy_entry(const hala_text_bridge_policy_entry *entry,
                                           hala_text_diagnostic *diagnostics,
                                           size_t *diagnostic_count,
                                           size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_BRIDGE_POLICY_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Bridge policy entry pointer is null",
                             "object",
                             "text_bridge_policy_entry");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->policy_id) ||
        !hala_text__validate_required_string(entry->statement)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_BRIDGE_POLICY_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Bridge policy entry requires policy_id and statement",
                             "field",
                             "policy_id,statement");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_BRIDGE_POLICY_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Bridge policy entry must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

static int hala_text__expected_capability_boundary(const char *capability_id,
                                                   hala_text_commitment_level *expected_commitment,
                                                   const char **expected_stage,
                                                   const char **expected_promotion_target) {
    if (capability_id == NULL ||
        expected_commitment == NULL ||
        expected_stage == NULL ||
        expected_promotion_target == NULL) {
        return 0;
    }
    if (strcmp(capability_id, "encoding_detection_and_repair") == 0) {
        *expected_commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE;
        *expected_stage = "foundation_freeze";
        *expected_promotion_target = "frozen_public_mainline";
        return 1;
    }
    if (strcmp(capability_id, "rule_lexical_analysis") == 0) {
        *expected_commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION;
        *expected_stage = "foundation_freeze";
        *expected_promotion_target = "first_usable_capability";
        return 1;
    }
    if (strcmp(capability_id, "subword_tokenization_and_benchmarking") == 0) {
        *expected_commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION;
        *expected_stage = "foundation_freeze";
        *expected_promotion_target = "first_usable_capability";
        return 1;
    }
    if (strcmp(capability_id, "entity_relation_seeding") == 0) {
        *expected_commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION;
        *expected_stage = "foundation_freeze";
        *expected_promotion_target = "cross_module_coordination";
        return 1;
    }
    if (strcmp(capability_id, "inverted_index_and_bm25_alignment") == 0) {
        *expected_commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION;
        *expected_stage = "foundation_freeze";
        *expected_promotion_target = "cross_module_coordination";
        return 1;
    }
    if (strcmp(capability_id, "pdf_epub_office_bridge_import") == 0) {
        *expected_commitment = HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION;
        *expected_stage = "foundation_freeze";
        *expected_promotion_target = "first_party_replacement_required";
        return 1;
    }
    return 0;
}

static int hala_text__expected_promotion_boundary(const char *capability_id,
                                                  const char **expected_current_stage,
                                                  const char **expected_target_stage) {
    if (capability_id == NULL ||
        expected_current_stage == NULL ||
        expected_target_stage == NULL) {
        return 0;
    }
    if (strcmp(capability_id, "encoding_detection_and_repair") == 0) {
        *expected_current_stage = "foundation_freeze";
        *expected_target_stage = "foundation_freeze";
        return 1;
    }
    if (strcmp(capability_id, "rule_lexical_analysis") == 0) {
        *expected_current_stage = "foundation_freeze";
        *expected_target_stage = "first_usable_capability";
        return 1;
    }
    if (strcmp(capability_id, "subword_tokenization_and_benchmarking") == 0) {
        *expected_current_stage = "foundation_freeze";
        *expected_target_stage = "first_usable_capability";
        return 1;
    }
    if (strcmp(capability_id, "entity_relation_seeding") == 0) {
        *expected_current_stage = "foundation_freeze";
        *expected_target_stage = "cross_module_coordination";
        return 1;
    }
    if (strcmp(capability_id, "inverted_index_and_bm25_alignment") == 0) {
        *expected_current_stage = "foundation_freeze";
        *expected_target_stage = "cross_module_coordination";
        return 1;
    }
    return 0;
}

int hala_text_validate_capability_commitment(const hala_text_capability_commitment *entry,
                                             hala_text_diagnostic *diagnostics,
                                             size_t *diagnostic_count,
                                             size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CAPABILITY_COMMITMENT_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Capability commitment pointer is null",
                             "object",
                             "text_capability_commitment");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->capability_id) ||
        !hala_text__validate_required_string(entry->display_name) ||
        !hala_text__validate_required_string(entry->stage) ||
        !hala_text__validate_required_string(entry->workflow_lanes) ||
        !hala_text__validate_required_string(entry->formal_objects) ||
        !hala_text__validate_required_string(entry->acceptance_gate_ids) ||
        !hala_text__validate_required_string(entry->diagnostic_tags) ||
        !hala_text__validate_required_string(entry->promotion_target)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CAPABILITY_COMMITMENT_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Capability commitment requires ids, stage, object links, diagnostic tags, and promotion target",
                             "field",
                             "capability_id,stage,workflow_lanes,formal_objects,acceptance_gate_ids,diagnostic_tags,promotion_target");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_CAPABILITY_COMMITMENT_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Capability commitment must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    if (hala_text__validate_required_string(entry->capability_id) &&
        hala_text__validate_required_string(entry->stage) &&
        hala_text__validate_required_string(entry->promotion_target)) {
        hala_text_commitment_level expected_commitment = HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE;
        const char *expected_stage = NULL;
        const char *expected_promotion_target = NULL;

        if (hala_text__expected_capability_boundary(entry->capability_id,
                                                    &expected_commitment,
                                                    &expected_stage,
                                                    &expected_promotion_target) &&
            (entry->commitment != expected_commitment ||
             strcmp(entry->stage, expected_stage) != 0 ||
             strcmp(entry->promotion_target, expected_promotion_target) != 0)) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CAPABILITY_BOUNDARY_DRIFT",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Capability commitment drifted from the frozen foundation-stage boundary",
                                 "capability_id",
                                 entry->capability_id);
        }
    }
    return ok;
}

int hala_text_validate_promotion_milestone(const hala_text_promotion_milestone *entry,
                                           hala_text_diagnostic *diagnostics,
                                           size_t *diagnostic_count,
                                           size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_PROMOTION_MILESTONE_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Promotion milestone pointer is null",
                             "object",
                             "text_promotion_milestone");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->milestone_id) ||
        !hala_text__validate_required_string(entry->capability_id) ||
        !hala_text__validate_required_string(entry->current_stage) ||
        !hala_text__validate_required_string(entry->target_stage) ||
        !hala_text__validate_required_string(entry->owner_workflows) ||
        !hala_text__validate_required_string(entry->required_gate_ids) ||
        !hala_text__validate_required_string(entry->evidence_assets)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_PROMOTION_MILESTONE_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Promotion milestone requires capability, stages, workflows, gates, and evidence assets",
                             "field",
                             "capability_id,current_stage,target_stage,owner_workflows,required_gate_ids,evidence_assets");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_PROMOTION_MILESTONE_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Promotion milestone must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    if (hala_text__validate_required_string(entry->capability_id) &&
        hala_text__validate_required_string(entry->current_stage) &&
        hala_text__validate_required_string(entry->target_stage)) {
        const char *expected_current_stage = NULL;
        const char *expected_target_stage = NULL;

        if (hala_text__expected_promotion_boundary(entry->capability_id,
                                                   &expected_current_stage,
                                                   &expected_target_stage) &&
            (strcmp(entry->current_stage, expected_current_stage) != 0 ||
             strcmp(entry->target_stage, expected_target_stage) != 0)) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PROMOTION_TARGET_STAGE_DRIFT",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Promotion milestone drifted from the frozen foundation-stage target boundary",
                                 "milestone_id",
                                 entry->milestone_id);
        }
    }
    return ok;
}

int hala_text_validate_external_bridge_plan(const hala_text_external_bridge_plan *entry,
                                            hala_text_diagnostic *diagnostics,
                                            size_t *diagnostic_count,
                                            size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_EXTERNAL_BRIDGE_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "External bridge plan pointer is null",
                             "object",
                             "text_external_bridge_plan");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->bridge_id) ||
        !hala_text__validate_required_string(entry->source_family) ||
        !hala_text__validate_required_string(entry->target_objects) ||
        !hala_text__validate_required_string(entry->workflow_lanes) ||
        !hala_text__validate_required_string(entry->diagnostic_code)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_EXTERNAL_BRIDGE_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "External bridge plan requires identifiers, targets, workflows, and diagnostic code",
                             "field",
                             "bridge_id,source_family,target_objects,workflow_lanes,diagnostic_code");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_EXTERNAL_BRIDGE_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "External bridge plan must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    if (entry->commitment != HALA_TEXT_COMMITMENT_INTERNAL_VALIDATION) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_BRIDGE_COMMITMENT_DRIFT",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Temporary bridge escaped the internal-validation-only commitment during foundation freeze",
                             "bridge_id",
                             entry->bridge_id);
    }
    {
        char missing_fields[HALA_TEXT_MAX_LIST];

        memset(missing_fields, 0, sizeof(missing_fields));
        if (!hala_text__validate_required_string(entry->scope)) {
            (void) hala_text__append_csv_value(missing_fields,
                                               sizeof(missing_fields),
                                               "scope");
        }
        if (!hala_text__validate_required_string(entry->replacement_plan)) {
            (void) hala_text__append_csv_value(missing_fields,
                                               sizeof(missing_fields),
                                               "replacement_plan");
        }
        if (!hala_text__validate_required_string(entry->fallback_path)) {
            (void) hala_text__append_csv_value(missing_fields,
                                               sizeof(missing_fields),
                                               "fallback_path");
        }
        if (!hala_text__validate_required_string(entry->exit_condition)) {
            (void) hala_text__append_csv_value(missing_fields,
                                               sizeof(missing_fields),
                                               "exit_condition");
        }
        if (missing_fields[0] != '\0') {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_BRIDGE_EXIT_PLAN_INCOMPLETE",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Temporary bridge is missing required scope, replacement, fallback, or exit-plan fields",
                                 "missing_fields",
                                 missing_fields);
        }
    }
    return ok;
}

int hala_text_validate_formal_asset_return_path(const hala_text_formal_asset_return_path *entry,
                                                hala_text_diagnostic *diagnostics,
                                                size_t *diagnostic_count,
                                                size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RETURN_PATH_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Formal asset return path pointer is null",
                             "object",
                             "text_formal_asset_return_path");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->asset_id) ||
        !hala_text__validate_required_string(entry->return_target) ||
        !hala_text__validate_required_string(entry->source_workflows) ||
        !hala_text__validate_required_string(entry->required_stage)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RETURN_PATH_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Formal asset return path requires asset_id, return_target, source_workflows, and required_stage",
                             "field",
                             "asset_id,return_target,source_workflows,required_stage");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RETURN_PATH_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Formal asset return path must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

static const hala_text_formal_asset_return_path *
hala_text__find_formal_asset_return_path_by_asset_id(
    const hala_text_formal_asset_return_path *entries,
    size_t entry_count,
    const char *asset_id,
    size_t *out_index) {
    size_t index = 0U;

    if (out_index != NULL) {
        *out_index = entry_count;
    }
    if (entries == NULL || asset_id == NULL) {
        return NULL;
    }
    for (index = 0U; index < entry_count; ++index) {
        if (strcmp(entries[index].asset_id, asset_id) == 0) {
            if (out_index != NULL) {
                *out_index = index;
            }
            return &entries[index];
        }
    }
    return NULL;
}

int hala_text_validate_dependency_alignment(const hala_text_dependency_alignment *entry,
                                            hala_text_diagnostic *diagnostics,
                                            size_t *diagnostic_count,
                                            size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_DEPENDENCY_ALIGNMENT_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Dependency alignment pointer is null",
                             "object",
                             "text_dependency_alignment");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->relation_id) ||
        !hala_text__validate_required_string(entry->target_id) ||
        !hala_text__validate_required_string(entry->target_type) ||
        !hala_text__validate_required_string(entry->relation_kind) ||
        !hala_text__validate_required_string(entry->contract_summary) ||
        !hala_text__validate_required_string(entry->evidence_assets)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_DEPENDENCY_ALIGNMENT_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Dependency alignment requires relation_id, target_id, target_type, relation_kind, contract_summary, and evidence_assets",
                             "field",
                             "relation_id,target_id,target_type,relation_kind,contract_summary,evidence_assets");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_DEPENDENCY_ALIGNMENT_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Dependency alignment must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_documentation_asset(const hala_text_documentation_asset *entry,
                                           hala_text_diagnostic *diagnostics,
                                           size_t *diagnostic_count,
                                           size_t max_diagnostics) {
    int ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_DOCUMENTATION_ASSET_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Documentation asset pointer is null",
                             "object",
                             "text_documentation_asset");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->document_id) ||
        !hala_text__validate_required_string(entry->title) ||
        !hala_text__validate_required_string(entry->asset_path) ||
        !hala_text__validate_required_string(entry->coverage_tags) ||
        !hala_text__validate_required_string(entry->primary_audience)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_DOCUMENTATION_ASSET_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Documentation asset requires identifiers, asset_path, coverage_tags, and primary_audience",
                             "field",
                             "document_id,title,asset_path,coverage_tags,primary_audience");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_DOCUMENTATION_ASSET_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Documentation asset must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    return ok;
}

int hala_text_validate_stage_checklist_item(const hala_text_stage_checklist_item *entry,
                                            hala_text_diagnostic *diagnostics,
                                            size_t *diagnostic_count,
                                            size_t max_diagnostics) {
    int ok = 1;
    const char *cursor = NULL;
    const char *item_begin = NULL;
    const char *item_end = NULL;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_STAGE_CHECKLIST_NULL",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Stage checklist item pointer is null",
                             "object",
                             "text_stage_checklist_item");
        return 0;
    }
    if (!hala_text__validate_required_string(entry->checklist_id) ||
        !hala_text__validate_required_string(entry->area) ||
        !hala_text__validate_required_string(entry->objective) ||
        !hala_text__validate_required_string(entry->deliverables) ||
        !hala_text__validate_required_string(entry->completion_signal) ||
        !hala_text__validate_required_string(entry->owner_workflows) ||
        !hala_text__validate_required_string(entry->evidence_assets)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_STAGE_CHECKLIST_MISSING_FIELDS",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Stage checklist item requires identifiers, area, deliverables, completion_signal, owner_workflows, and evidence_assets",
                             "field",
                             "checklist_id,area,deliverables,completion_signal,owner_workflows,evidence_assets");
    }
    if (!hala_text__validate_version_tag(entry->version_tag)) {
        ok = 0;
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_STAGE_CHECKLIST_VERSION",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Stage checklist item must carry a frozen version tag",
                             "field",
                             "version_tag");
    }
    if (hala_text__validate_required_string(entry->evidence_assets)) {
        char asset_path[HALA_TEXT_MAX_PATH];

        cursor = entry->evidence_assets;
        while (hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
            hala_text__copy_trimmed_range(asset_path,
                                          sizeof(asset_path),
                                          item_begin,
                                          item_end);
            if (asset_path[0] == '\0' || hala_text__asset_path_exists(asset_path)) {
                continue;
            }
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_STAGE_CHECKLIST_EVIDENCE_MISSING",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Stage checklist references a missing evidence asset",
                                 "asset_path",
                                 asset_path);
        }
    }
    return ok;
}

int hala_text_audit_foundation_tables(hala_text_diagnostic *diagnostics,
                                      size_t *diagnostic_count,
                                      size_t max_diagnostics) {
    size_t index;
    int ok = 1;
    int validator_ok = 1;
    int bridge_binding_ok = 1;
    int documentation_coverage_ok = 1;
    int stage_checklist_ok = 1;
    char documented_coverage[HALA_TEXT_MAX_LIST];
    char checklist_areas[HALA_TEXT_MAX_LIST];

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    memset(documented_coverage, 0, sizeof(documented_coverage));
    memset(checklist_areas, 0, sizeof(checklist_areas));

    for (index = 0; index < sizeof(hala_text__corpus_catalog_entries) / sizeof(hala_text__corpus_catalog_entries[0]); ++index) {
        const hala_text_corpus_catalog_entry *entry = &hala_text__corpus_catalog_entries[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_catalog_entry,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (!hala_text__token_is_known(entry->workflow_id,
                                       strlen(entry->workflow_id),
                                       hala_text__workflow_ids,
                                       sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_WORKFLOW_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Corpus catalog entry references an unknown workflow",
                                 "corpus_id",
                                 entry->corpus_id);
        }
        if (!hala_text__token_is_known(entry->acceptance_case_id,
                                       strlen(entry->acceptance_case_id),
                                       hala_text__acceptance_case_ids,
                                       sizeof(hala_text__acceptance_case_ids) / sizeof(hala_text__acceptance_case_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_CASE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Corpus catalog entry references an unknown acceptance case",
                                 "corpus_id",
                                 entry->corpus_id);
        }
        if (!hala_text__csv_values_are_known(entry->workflow_lanes,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0])) ||
            !hala_text__csv_values_are_known(entry->acceptance_case_ids,
                                             hala_text__acceptance_case_ids,
                                             sizeof(hala_text__acceptance_case_ids) / sizeof(hala_text__acceptance_case_ids[0])) ||
            !hala_text__csv_values_are_known(entry->reuse_targets,
                                             hala_text__frozen_object_ids,
                                             sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0])) ||
            !hala_text__csv_values_are_known(entry->workspace_views,
                                             hala_text__workspace_view_ids,
                                             sizeof(hala_text__workspace_view_ids) / sizeof(hala_text__workspace_view_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_SEMANTIC_REFERENCE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Corpus catalog entry contains unknown workflow, case, reuse target, or workspace view identifiers",
                                 "corpus_id",
                                 entry->corpus_id);
        }
        if (!hala_text__csv_contains_span(entry->workflow_lanes,
                                          entry->workflow_id,
                                          strlen(entry->workflow_id))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_WORKFLOW_LANE_MISMATCH",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Corpus catalog primary workflow is not included in its declared workflow lanes",
                                 "corpus_id",
                                 entry->corpus_id);
        }
        if (!hala_text__csv_contains_span(entry->acceptance_case_ids,
                                          entry->acceptance_case_id,
                                          strlen(entry->acceptance_case_id))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CATALOG_CASESET_MISMATCH",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Corpus catalog primary acceptance case is not included in its declared acceptance case set",
                                 "corpus_id",
                                 entry->corpus_id);
        }
    }

    for (index = 0; index < sizeof(hala_text__task_sheet_entries) / sizeof(hala_text__task_sheet_entries[0]); ++index) {
        const hala_text_task_sheet_entry *entry = &hala_text__task_sheet_entries[index];
        const char *cursor = NULL;
        const char *item_begin = NULL;
        const char *item_end = NULL;
        char template_id[HALA_TEXT_MAX_ID];

        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_task_sheet_entry,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (strcmp(entry->workspace_object_kind, "literature_parsing_task_sheet") != 0) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TASK_OBJECT_KIND_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Task sheet entry must expose the frozen workspace object kind",
                                 "task_id",
                                 entry->task_id);
        }
        if (!hala_text__asset_path_exists(entry->asset_path)) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TASK_ASSET_MISSING",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Task sheet references a missing backing asset",
                                 "task_id",
                                 entry->task_id);
        }
        if (!hala_text__token_is_known(entry->workflow_id,
                                       strlen(entry->workflow_id),
                                       hala_text__workflow_ids,
                                       sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0])) ||
            !hala_text__token_is_known(entry->acceptance_case_id,
                                       strlen(entry->acceptance_case_id),
                                       hala_text__acceptance_case_ids,
                                       sizeof(hala_text__acceptance_case_ids) / sizeof(hala_text__acceptance_case_ids[0])) ||
            !hala_text__csv_values_are_known(entry->input_corpus_ids,
                                             hala_text__corpus_ids,
                                             sizeof(hala_text__corpus_ids) / sizeof(hala_text__corpus_ids[0])) ||
            !hala_text__csv_values_are_known(entry->required_outputs,
                                             hala_text__frozen_object_ids,
                                             sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0])) ||
            !hala_text__csv_values_are_known(entry->workflow_lanes,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0])) ||
            !hala_text__csv_values_are_known(entry->downstream_workflows,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0])) ||
            !hala_text__csv_values_are_known(entry->template_ids,
                                             hala_text__template_ids,
                                             sizeof(hala_text__template_ids) / sizeof(hala_text__template_ids[0])) ||
            !hala_text__csv_values_are_known(entry->acceptance_case_ids,
                                             hala_text__acceptance_case_ids,
                                             sizeof(hala_text__acceptance_case_ids) / sizeof(hala_text__acceptance_case_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TASK_SEMANTIC_REFERENCE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Task sheet entry contains unknown workflow, corpus, template, output, or case identifiers",
                                 "task_id",
                                 entry->task_id);
        }
        if (!hala_text__token_is_known(entry->input_object,
                                       strlen(entry->input_object),
                                       hala_text__frozen_object_ids,
                                       sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TASK_INPUT_OBJECT_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Task sheet input object is not frozen as a formal object",
                                 "task_id",
                                 entry->task_id);
        }
        if (!hala_text__token_is_known(entry->output_object,
                                       strlen(entry->output_object),
                                       hala_text__frozen_object_ids,
                                       sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TASK_OUTPUT_OBJECT_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Task sheet primary output object is not frozen as a formal object",
                                 "task_id",
                                 entry->task_id);
        }
        if (strcmp(entry->scheduler_lane, "task_scheduler") != 0) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TASK_SCHEDULER_LANE_MISMATCH",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Task sheet should stay on the unified task scheduler lane during foundation freeze",
                                 "task_id",
                                 entry->task_id);
        }
        if (!hala_text__csv_contains_span(entry->workflow_lanes,
                                          entry->workflow_id,
                                          strlen(entry->workflow_id))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TASK_WORKFLOW_LANE_MISMATCH",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Task sheet primary workflow is not included in its declared workflow lanes",
                                 "task_id",
                                 entry->task_id);
        }
        if (!hala_text__csv_contains_span(entry->acceptance_case_ids,
                                          entry->acceptance_case_id,
                                          strlen(entry->acceptance_case_id))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TASK_CASESET_MISMATCH",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Task sheet primary acceptance case is not included in its declared acceptance case set",
                                 "task_id",
                                 entry->task_id);
        }
        cursor = entry->template_ids;
        while (hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
            const hala_text_template_asset *template_asset = NULL;

            hala_text__copy_trimmed_range(template_id,
                                          sizeof(template_id),
                                          item_begin,
                                          item_end);
            template_asset = hala_text__find_template_asset(template_id);
            if (template_asset == NULL) {
                continue;
            }
            if (strcmp(template_asset->scenario, entry->scenario) != 0) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_TASK_TEMPLATE_SCENARIO_MISMATCH",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Task sheet template asset scenario does not match the task scenario",
                                     "task_id",
                                     entry->task_id);
            }
            if (!hala_text__csv_contains_span(entry->workflow_lanes,
                                              template_asset->workflow_id,
                                              strlen(template_asset->workflow_id))) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_TASK_TEMPLATE_WORKFLOW_MISMATCH",
                                     HALA_TEXT_SEVERITY_ERROR,
                                     "Task sheet template asset is not routed through one of the task workflow lanes",
                                     "task_id",
                                     entry->task_id);
            }
        }
    }

    for (index = 0; index < sizeof(hala_text__term_alias_records) / sizeof(hala_text__term_alias_records[0]); ++index) {
        const hala_text_term_alias_record *entry = &hala_text__term_alias_records[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_term_alias_record,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (!hala_text__csv_values_are_known(entry->owner_workflows,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_TERM_OWNER_WORKFLOW_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Term alias record references an unknown owner workflow",
                                 "term_id",
                                 entry->term_id);
        }
    }

    for (index = 0; index < sizeof(hala_text__entity_relation_samples) / sizeof(hala_text__entity_relation_samples[0]); ++index) {
        const hala_text_entity_relation_sample *entry = &hala_text__entity_relation_samples[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_entity_relation_sample,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (!hala_text__token_is_known(entry->source_corpus_id,
                                       strlen(entry->source_corpus_id),
                                       hala_text__corpus_ids,
                                       sizeof(hala_text__corpus_ids) / sizeof(hala_text__corpus_ids[0])) ||
            !hala_text__token_is_known(entry->head_term_id,
                                       strlen(entry->head_term_id),
                                       hala_text__term_ids,
                                       sizeof(hala_text__term_ids) / sizeof(hala_text__term_ids[0])) ||
            !hala_text__token_is_known(entry->tail_term_id,
                                       strlen(entry->tail_term_id),
                                       hala_text__term_ids,
                                       sizeof(hala_text__term_ids) / sizeof(hala_text__term_ids[0])) ||
            !hala_text__csv_values_are_known(entry->consumer_workflows,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_RELATION_SEMANTIC_REFERENCE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Entity relation sample contains unknown corpus, term, or workflow identifiers",
                                 "sample_id",
                                 entry->sample_id);
        }
    }

    for (index = 0; index < sizeof(hala_text__lexical_trace_samples) / sizeof(hala_text__lexical_trace_samples[0]); ++index) {
        const hala_text_lexical_trace_sample_entry *entry = &hala_text__lexical_trace_samples[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_lexical_trace_sample,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (!hala_text__token_is_known(entry->trace_id,
                                       strlen(entry->trace_id),
                                       hala_text__lexical_trace_ids,
                                       sizeof(hala_text__lexical_trace_ids) / sizeof(hala_text__lexical_trace_ids[0])) ||
            !hala_text__token_is_known(entry->document_id,
                                       strlen(entry->document_id),
                                       hala_text__corpus_ids,
                                       sizeof(hala_text__corpus_ids) / sizeof(hala_text__corpus_ids[0])) ||
            !hala_text__token_is_known(entry->workflow_lane,
                                       strlen(entry->workflow_lane),
                                       hala_text__workflow_ids,
                                       sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_LEXICAL_TRACE_SAMPLE_REFERENCE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Lexical trace sample references an unknown trace id, corpus id, or workflow lane",
                                 "trace_id",
                                 entry->trace_id);
        }
    }

    for (index = 0; index < sizeof(hala_text__packet_lexical_trace_samples) / sizeof(hala_text__packet_lexical_trace_samples[0]); ++index) {
        const hala_text_lexical_trace_sample_entry *entry = &hala_text__packet_lexical_trace_samples[index];
        if (!hala_text__token_is_known(entry->trace_id,
                                       strlen(entry->trace_id),
                                       hala_text__packet_lexical_trace_ids,
                                       sizeof(hala_text__packet_lexical_trace_ids) / sizeof(hala_text__packet_lexical_trace_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PACKET_LEXICAL_TRACE_ID_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Foundation packet lexical trace surface references a non-packet trace id",
                                 "trace_id",
                                 entry->trace_id);
        }
    }

    for (index = 0; index < sizeof(hala_text__acceptance_cases) / sizeof(hala_text__acceptance_cases[0]); ++index) {
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_acceptance_case,
                                        &hala_text__acceptance_cases[index],
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
    }
    for (index = 0; index < sizeof(hala_text__formal_objects) / sizeof(hala_text__formal_objects[0]); ++index) {
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_formal_object,
                                        &hala_text__formal_objects[index],
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
    }
    for (index = 0; index < sizeof(hala_text__object_semantic_contracts) / sizeof(hala_text__object_semantic_contracts[0]); ++index) {
        const hala_text_object_semantic_contract *entry = &hala_text__object_semantic_contracts[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_object_semantic_contract,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (!hala_text__token_is_known(entry->object_id,
                                       strlen(entry->object_id),
                                       hala_text__frozen_object_ids,
                                       sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_OBJECT_SEMANTIC_OBJECT_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Object semantic contract references an unknown frozen object",
                                 "object_id",
                                 entry->object_id);
        }
    }
    for (index = 0; index < sizeof(hala_text__workflow_contracts) / sizeof(hala_text__workflow_contracts[0]); ++index) {
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_workflow_contract,
                                        &hala_text__workflow_contracts[index],
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
    }
    for (index = 0; index < sizeof(hala_text__acceptance_gates) / sizeof(hala_text__acceptance_gates[0]); ++index) {
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_acceptance_gate,
                                        &hala_text__acceptance_gates[index],
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
    }
    for (index = 0; index < sizeof(hala_text__template_assets) / sizeof(hala_text__template_assets[0]); ++index) {
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_template_asset,
                                        &hala_text__template_assets[index],
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
    }

    for (index = 0; index < sizeof(hala_text__runtime_bindings) / sizeof(hala_text__runtime_bindings[0]); ++index) {
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_runtime_binding,
                                        &hala_text__runtime_bindings[index],
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
    }
    for (index = 0; index < sizeof(hala_text__workflow_services) / sizeof(hala_text__workflow_services[0]); ++index) {
        const hala_text_workflow_service *entry = &hala_text__workflow_services[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_workflow_service,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (!hala_text__token_is_known(entry->workflow_id,
                                       strlen(entry->workflow_id),
                                       hala_text__workflow_ids,
                                       sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKFLOW_SERVICE_WORKFLOW_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Workflow service references an unknown workflow",
                                 "workflow_id",
                                 entry->workflow_id);
        }
        if (!hala_text__csv_values_are_known(entry->entrypoints,
                                             hala_text__public_capabilities,
                                             sizeof(hala_text__public_capabilities) / sizeof(hala_text__public_capabilities[0])) &&
            !hala_text__csv_values_are_known(entry->entrypoints,
                                             hala_text__frozen_object_ids,
                                             sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKFLOW_SERVICE_ENTRYPOINT_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Workflow service references entrypoints outside the frozen public packet surface",
                                 "workflow_id",
                                 entry->workflow_id);
        }
    }
    for (index = 0; index < sizeof(hala_text__shared_foundation_entries) / sizeof(hala_text__shared_foundation_entries[0]); ++index) {
        const hala_text_foundation_alignment_entry *entry = &hala_text__shared_foundation_entries[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_foundation_alignment_entry,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (!hala_text__token_is_known(entry->alignment_id,
                                       strlen(entry->alignment_id),
                                       hala_text__shared_foundation_alignment_ids,
                                       sizeof(hala_text__shared_foundation_alignment_ids) / sizeof(hala_text__shared_foundation_alignment_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_FOUNDATION_ALIGNMENT_ID_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Foundation alignment entry uses an unknown alignment_id",
                                 "alignment_id",
                                 entry->alignment_id);
        }
    }
    for (index = 0; index < sizeof(hala_text__acceptance_threshold_entries) / sizeof(hala_text__acceptance_threshold_entries[0]); ++index) {
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_acceptance_threshold_entry,
                                        &hala_text__acceptance_threshold_entries[index],
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
    }
    for (index = 0; index < sizeof(hala_text__bridge_policy_entries) / sizeof(hala_text__bridge_policy_entries[0]); ++index) {
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_bridge_policy_entry,
                                        &hala_text__bridge_policy_entries[index],
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
    }
    for (index = 0; index < sizeof(hala_text__packet_acceptance_case_ids) / sizeof(hala_text__packet_acceptance_case_ids[0]); ++index) {
        if (!hala_text__token_is_known(hala_text__packet_acceptance_case_ids[index],
                                       strlen(hala_text__packet_acceptance_case_ids[index]),
                                       hala_text__acceptance_case_ids,
                                       sizeof(hala_text__acceptance_case_ids) / sizeof(hala_text__acceptance_case_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PACKET_CASE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Frozen packet acceptance case boundary references an unknown case",
                                 "case_id",
                                 hala_text__packet_acceptance_case_ids[index]);
        }
    }
    for (index = 0; index < sizeof(hala_text__packet_acceptance_gate_ids) / sizeof(hala_text__packet_acceptance_gate_ids[0]); ++index) {
        if (!hala_text__token_is_known(hala_text__packet_acceptance_gate_ids[index],
                                       strlen(hala_text__packet_acceptance_gate_ids[index]),
                                       hala_text__gate_ids,
                                       sizeof(hala_text__gate_ids) / sizeof(hala_text__gate_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PACKET_GATE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Frozen packet acceptance gate boundary references an unknown gate",
                                 "gate_id",
                                 hala_text__packet_acceptance_gate_ids[index]);
        }
    }
    for (index = 0; index < sizeof(hala_text__supplemental_acceptance_case_ids) /
                               sizeof(hala_text__supplemental_acceptance_case_ids[0]);
         ++index) {
        if (!hala_text__token_is_known(hala_text__supplemental_acceptance_case_ids[index],
                                       strlen(hala_text__supplemental_acceptance_case_ids[index]),
                                       hala_text__acceptance_case_ids,
                                       sizeof(hala_text__acceptance_case_ids) /
                                           sizeof(hala_text__acceptance_case_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_SUPPLEMENTAL_CASE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Supplemental acceptance case boundary references an unknown case",
                                 "case_id",
                                 hala_text__supplemental_acceptance_case_ids[index]);
        }
        if (hala_text__token_is_known(hala_text__supplemental_acceptance_case_ids[index],
                                      strlen(hala_text__supplemental_acceptance_case_ids[index]),
                                      hala_text__packet_acceptance_case_ids,
                                      sizeof(hala_text__packet_acceptance_case_ids) /
                                          sizeof(hala_text__packet_acceptance_case_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PACKET_CASE_BOUNDARY_OVERLAP",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Supplemental acceptance case boundary overlaps with the packet case boundary",
                                 "case_id",
                                 hala_text__supplemental_acceptance_case_ids[index]);
        }
    }
    for (index = 0; index < sizeof(hala_text__supplemental_acceptance_gate_ids) /
                               sizeof(hala_text__supplemental_acceptance_gate_ids[0]);
         ++index) {
        if (!hala_text__token_is_known(hala_text__supplemental_acceptance_gate_ids[index],
                                       strlen(hala_text__supplemental_acceptance_gate_ids[index]),
                                       hala_text__gate_ids,
                                       sizeof(hala_text__gate_ids) / sizeof(hala_text__gate_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_SUPPLEMENTAL_GATE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Supplemental acceptance gate boundary references an unknown gate",
                                 "gate_id",
                                 hala_text__supplemental_acceptance_gate_ids[index]);
        }
        if (hala_text__token_is_known(hala_text__supplemental_acceptance_gate_ids[index],
                                      strlen(hala_text__supplemental_acceptance_gate_ids[index]),
                                      hala_text__packet_acceptance_gate_ids,
                                      sizeof(hala_text__packet_acceptance_gate_ids) /
                                          sizeof(hala_text__packet_acceptance_gate_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PACKET_GATE_BOUNDARY_OVERLAP",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Supplemental acceptance gate boundary overlaps with the packet gate boundary",
                                 "gate_id",
                                 hala_text__supplemental_acceptance_gate_ids[index]);
        }
    }
    for (index = 0; index < sizeof(hala_text__packet_lexical_trace_ids) /
                               sizeof(hala_text__packet_lexical_trace_ids[0]);
         ++index) {
        if (!hala_text__token_is_known(hala_text__packet_lexical_trace_ids[index],
                                       strlen(hala_text__packet_lexical_trace_ids[index]),
                                       hala_text__lexical_trace_ids,
                                       sizeof(hala_text__lexical_trace_ids) /
                                           sizeof(hala_text__lexical_trace_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PACKET_LEXICAL_TRACE_ID_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Frozen packet lexical trace boundary references an unknown trace id",
                                 "trace_id",
                                 hala_text__packet_lexical_trace_ids[index]);
        }
    }
    for (index = 0; index < sizeof(hala_text__supplemental_lexical_trace_ids) /
                               sizeof(hala_text__supplemental_lexical_trace_ids[0]);
         ++index) {
        if (!hala_text__token_is_known(hala_text__supplemental_lexical_trace_ids[index],
                                       strlen(hala_text__supplemental_lexical_trace_ids[index]),
                                       hala_text__lexical_trace_ids,
                                       sizeof(hala_text__lexical_trace_ids) /
                                           sizeof(hala_text__lexical_trace_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_SUPPLEMENTAL_LEXICAL_TRACE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Supplemental lexical trace boundary references an unknown trace id",
                                 "trace_id",
                                 hala_text__supplemental_lexical_trace_ids[index]);
        }
        if (hala_text__token_is_known(hala_text__supplemental_lexical_trace_ids[index],
                                      strlen(hala_text__supplemental_lexical_trace_ids[index]),
                                      hala_text__packet_lexical_trace_ids,
                                      sizeof(hala_text__packet_lexical_trace_ids) /
                                          sizeof(hala_text__packet_lexical_trace_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PACKET_LEXICAL_TRACE_BOUNDARY_OVERLAP",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Supplemental lexical trace boundary overlaps with the packet lexical trace boundary",
                                 "trace_id",
                                 hala_text__supplemental_lexical_trace_ids[index]);
        }
    }
    for (index = 0; index < sizeof(hala_text__capability_commitments) / sizeof(hala_text__capability_commitments[0]); ++index) {
        const hala_text_capability_commitment *entry = &hala_text__capability_commitments[index];
        const char *const *expected_capability_surface = hala_text__internal_validation_capabilities;
        size_t expected_capability_surface_count =
            sizeof(hala_text__internal_validation_capabilities) /
            sizeof(hala_text__internal_validation_capabilities[0]);
        const char *boundary_code = "HALA_TEXT_CAPABILITY_INTERNAL_SURFACE_MISSING";
        const char *boundary_message =
            "Internal-validation capability commitment is missing from the top-level internal capability surface";
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_capability_commitment,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (entry->commitment == HALA_TEXT_COMMITMENT_PUBLIC_MAINLINE) {
            expected_capability_surface = hala_text__public_capabilities;
            expected_capability_surface_count =
                sizeof(hala_text__public_capabilities) /
                sizeof(hala_text__public_capabilities[0]);
            boundary_code = "HALA_TEXT_CAPABILITY_PUBLIC_SURFACE_MISSING";
            boundary_message =
                "Public capability commitment is missing from the top-level public capability surface";
        }
        if (!hala_text__token_is_known(entry->capability_id,
                                       strlen(entry->capability_id),
                                       expected_capability_surface,
                                       expected_capability_surface_count)) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 boundary_code,
                                 HALA_TEXT_SEVERITY_ERROR,
                                 boundary_message,
                                 "capability_id",
                                 entry->capability_id);
        }
        if (!hala_text__csv_values_are_known(entry->workflow_lanes,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CAPABILITY_WORKFLOW_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Capability commitment references an unknown workflow",
                                 "capability_id",
                                 entry->capability_id);
        }
        if (!hala_text__csv_values_are_known(entry->formal_objects,
                                             hala_text__frozen_object_ids,
                                             sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CAPABILITY_OBJECT_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Capability commitment references an unknown formal object",
                                 "capability_id",
                                 entry->capability_id);
        }
        if (!hala_text__csv_values_are_known(entry->acceptance_gate_ids,
                                             hala_text__gate_ids,
                                             sizeof(hala_text__gate_ids) / sizeof(hala_text__gate_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CAPABILITY_GATE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Capability commitment references an unknown acceptance gate",
                                 "capability_id",
                                 entry->capability_id);
        }
        if (!hala_text__csv_values_are_known(entry->diagnostic_tags,
                                             hala_text__runtime_binding_ids,
                                             sizeof(hala_text__runtime_binding_ids) / sizeof(hala_text__runtime_binding_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_CAPABILITY_TAG_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Capability commitment references an unknown diagnostic tag",
                                 "capability_id",
                                 entry->capability_id);
        }
    }
    for (index = 0; index < sizeof(hala_text__promotion_milestones) / sizeof(hala_text__promotion_milestones[0]); ++index) {
        const hala_text_promotion_milestone *entry = &hala_text__promotion_milestones[index];
        size_t capability_index;
        int capability_found = 0;
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_promotion_milestone,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        for (capability_index = 0; capability_index < sizeof(hala_text__capability_commitments) / sizeof(hala_text__capability_commitments[0]); ++capability_index) {
            if (strcmp(entry->capability_id, hala_text__capability_commitments[capability_index].capability_id) == 0) {
                capability_found = 1;
                break;
            }
        }
        if (!capability_found) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PROMOTION_CAPABILITY_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Promotion milestone references an unknown capability",
                                 "milestone_id",
                                 entry->milestone_id);
        }
        if (!hala_text__csv_values_are_known(entry->owner_workflows,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PROMOTION_WORKFLOW_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Promotion milestone references an unknown workflow",
                                 "milestone_id",
                                 entry->milestone_id);
        }
        if (!hala_text__csv_values_are_known(entry->required_gate_ids,
                                             hala_text__gate_ids,
                                             sizeof(hala_text__gate_ids) / sizeof(hala_text__gate_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_PROMOTION_GATE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Promotion milestone references an unknown acceptance gate",
                                 "milestone_id",
                                 entry->milestone_id);
        }
    }
    for (index = 0; index < sizeof(hala_text__external_bridge_plans) / sizeof(hala_text__external_bridge_plans[0]); ++index) {
        const hala_text_external_bridge_plan *entry = &hala_text__external_bridge_plans[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_external_bridge_plan,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (!hala_text__csv_values_are_known(entry->workflow_lanes,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_BRIDGE_WORKFLOW_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "External bridge plan references an unknown workflow",
                                 "bridge_id",
                                 entry->bridge_id);
        }
        if (!hala_text__csv_values_are_known(entry->target_objects,
                                             hala_text__frozen_object_ids,
                                             sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_BRIDGE_OBJECT_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "External bridge plan references an unknown formal object",
                                 "bridge_id",
                                 entry->bridge_id);
        }
    }
    {
        size_t base_diag_count = 0U;
        size_t available_diag_count = 0U;
        size_t local_diag_count = 0U;
        hala_text_diagnostic *local_diags = NULL;

        if (diagnostic_count != NULL) {
            base_diag_count = *diagnostic_count;
            if (diagnostics != NULL && base_diag_count < max_diagnostics) {
                available_diag_count = max_diagnostics - base_diag_count;
                local_diags = diagnostics + base_diag_count;
            }
        }
        bridge_binding_ok =
            hala_text_audit_foundation_bridge_bindings(
                hala_text__corpus_catalog_entries,
                sizeof(hala_text__corpus_catalog_entries) / sizeof(hala_text__corpus_catalog_entries[0]),
                hala_text__task_sheet_entries,
                sizeof(hala_text__task_sheet_entries) / sizeof(hala_text__task_sheet_entries[0]),
                hala_text__external_bridge_plans,
                sizeof(hala_text__external_bridge_plans) / sizeof(hala_text__external_bridge_plans[0]),
                local_diags,
                &local_diag_count,
                available_diag_count);
        if (diagnostic_count != NULL) {
            if (local_diag_count > available_diag_count) {
                local_diag_count = available_diag_count;
            }
            *diagnostic_count = base_diag_count + local_diag_count;
        }
        if (!bridge_binding_ok) {
            ok = 0;
        }
    }
    for (index = 0; index < sizeof(hala_text__formal_asset_return_paths) / sizeof(hala_text__formal_asset_return_paths[0]); ++index) {
        const hala_text_formal_asset_return_path *entry = &hala_text__formal_asset_return_paths[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_formal_asset_return_path,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (!hala_text__token_is_known(entry->return_target,
                                       strlen(entry->return_target),
                                       hala_text__frozen_object_ids,
                                       sizeof(hala_text__frozen_object_ids) / sizeof(hala_text__frozen_object_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_RETURN_TARGET_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Formal asset return path references an unknown return target",
                                 "asset_id",
                                 entry->asset_id);
        }
        if (!hala_text__csv_values_are_known(entry->source_workflows,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_RETURN_WORKFLOW_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Formal asset return path references an unknown workflow",
                                 "asset_id",
                                 entry->asset_id);
        }
    }
    for (index = 0; index < sizeof(hala_text__dependency_alignments) / sizeof(hala_text__dependency_alignments[0]); ++index) {
        const hala_text_dependency_alignment *entry = &hala_text__dependency_alignments[index];
        int target_ok = 0;
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_dependency_alignment,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }
        if (strcmp(entry->target_type, "workflow") == 0) {
            target_ok = hala_text__token_is_known(entry->target_id,
                                                  strlen(entry->target_id),
                                                  hala_text__workflow_ids,
                                                  sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]));
        } else if (strcmp(entry->target_type, "shared_layer") == 0) {
            target_ok = hala_text__token_is_known(entry->target_id,
                                                  strlen(entry->target_id),
                                                  hala_text__shared_layer_ids,
                                                  sizeof(hala_text__shared_layer_ids) / sizeof(hala_text__shared_layer_ids[0]));
        } else if (strcmp(entry->target_type, "reference_profile") == 0) {
            target_ok = hala_text__token_is_known(entry->target_id,
                                                  strlen(entry->target_id),
                                                  hala_text__reference_profiles,
                                                  sizeof(hala_text__reference_profiles) / sizeof(hala_text__reference_profiles[0]));
        }
        if (!target_ok) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_DEPENDENCY_TARGET_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Dependency alignment references an unknown target",
                                 "relation_id",
                                 entry->relation_id);
        }
    }
    for (index = 0; index < sizeof(hala_text__documentation_assets) / sizeof(hala_text__documentation_assets[0]); ++index) {
        const hala_text_documentation_asset *entry = &hala_text__documentation_assets[index];
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_documentation_asset,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
            documentation_coverage_ok = 0;
        }
        if (!hala_text__csv_values_are_known(entry->coverage_tags,
                                             hala_text__required_documentation_coverage_tags,
                                             sizeof(hala_text__required_documentation_coverage_tags) / sizeof(hala_text__required_documentation_coverage_tags[0]))) {
            ok = 0;
            documentation_coverage_ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_DOCUMENTATION_COVERAGE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Documentation asset carries an unknown coverage tag",
                                 "document_id",
                                 entry->document_id);
        }
        hala_text__append_csv_list_unique(documented_coverage,
                                          sizeof(documented_coverage),
                                          entry->coverage_tags);
    }
    {
        char missing_coverage[HALA_TEXT_MAX_LIST];

        memset(missing_coverage, 0, sizeof(missing_coverage));
        for (index = 0; index < sizeof(hala_text__required_documentation_coverage_tags) /
                                    sizeof(hala_text__required_documentation_coverage_tags[0]);
             ++index) {
            const char *required_tag = hala_text__required_documentation_coverage_tags[index];

            if (!hala_text__csv_contains_span(documented_coverage,
                                              required_tag,
                                              strlen(required_tag))) {
                documentation_coverage_ok = 0;
                ok = 0;
                hala_text__append_csv_value(missing_coverage,
                                            sizeof(missing_coverage),
                                            required_tag);
            }
        }
        if (missing_coverage[0] != '\0') {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_DOCUMENTATION_COVERAGE_GAP",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Documentation assets do not cover every freeze-stage delivery surface",
                                 "missing_coverage",
                                 missing_coverage);
        } else if (documentation_coverage_ok) {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_DOCUMENTATION_COVERAGE_READY",
                                 HALA_TEXT_SEVERITY_INFO,
                                 "Documentation assets cover the frozen functionality, diagnostics, template, and sample surfaces",
                                 "coverage",
                                 documented_coverage);
        }
    }
    for (index = 0; index < sizeof(hala_text__stage_checklist) / sizeof(hala_text__stage_checklist[0]); ++index) {
        const hala_text_stage_checklist_item *entry = &hala_text__stage_checklist[index];
        const char *cursor = NULL;
        const char *item_begin = NULL;
        const char *item_end = NULL;
        char unknown_deliverables[HALA_TEXT_MAX_LIST];
        char missing_deliverables[HALA_TEXT_MAX_LIST];

        memset(unknown_deliverables, 0, sizeof(unknown_deliverables));
        memset(missing_deliverables, 0, sizeof(missing_deliverables));
        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_stage_checklist_item,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
            stage_checklist_ok = 0;
        }
        if (!hala_text__token_is_known(entry->area,
                                       strlen(entry->area),
                                       hala_text__required_stage_checklist_areas,
                                       sizeof(hala_text__required_stage_checklist_areas) / sizeof(hala_text__required_stage_checklist_areas[0]))) {
            ok = 0;
            stage_checklist_ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_STAGE_CHECKLIST_AREA_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Stage checklist references an unknown control area",
                                 "checklist_id",
                                 entry->checklist_id);
        }
        if (!hala_text__csv_values_are_known(entry->owner_workflows,
                                             hala_text__workflow_ids,
                                             sizeof(hala_text__workflow_ids) / sizeof(hala_text__workflow_ids[0]))) {
            ok = 0;
            stage_checklist_ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_STAGE_CHECKLIST_WORKFLOW_UNKNOWN",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Stage checklist references an unknown workflow",
                                 "checklist_id",
                                 entry->checklist_id);
        }
        hala_text__append_csv_value_unique(checklist_areas,
                                           sizeof(checklist_areas),
                                           entry->area);
        if (!hala_text__validate_required_string(entry->deliverables)) {
            ok = 0;
            stage_checklist_ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_STAGE_CHECKLIST_DELIVERABLES_MISSING",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Stage checklist is missing its frozen deliverable inventory",
                                 "checklist_id",
                                 entry->checklist_id);
            continue;
        }
        cursor = entry->deliverables;
        while (hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
            size_t item_length = (size_t) (item_end - item_begin);

            if (!hala_text__token_is_known(item_begin,
                                           item_length,
                                           hala_text__known_stage_deliverables,
                                           sizeof(hala_text__known_stage_deliverables) / sizeof(hala_text__known_stage_deliverables[0]))) {
                stage_checklist_ok = 0;
                ok = 0;
                hala_text__append_csv_span(unknown_deliverables,
                                           sizeof(unknown_deliverables),
                                           item_begin,
                                           item_length);
                continue;
            }
            if (!hala_text__stage_deliverable_materialized(item_begin, item_length)) {
                stage_checklist_ok = 0;
                ok = 0;
                hala_text__append_csv_span(missing_deliverables,
                                           sizeof(missing_deliverables),
                                           item_begin,
                                           item_length);
            }
        }
        if (unknown_deliverables[0] != '\0') {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_STAGE_CHECKLIST_DELIVERABLE_UNKNOWN",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Stage checklist references an unknown frozen deliverable surface",
                                 "deliverables",
                                 unknown_deliverables);
        }
        if (missing_deliverables[0] != '\0') {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_STAGE_CHECKLIST_DELIVERABLE_GAP",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Stage checklist deliverables are not fully materialized in the frozen packet inventory",
                                 "missing_deliverables",
                                 missing_deliverables);
        }
    }
    {
        char missing_areas[HALA_TEXT_MAX_LIST];

        memset(missing_areas, 0, sizeof(missing_areas));
        for (index = 0; index < sizeof(hala_text__required_stage_checklist_areas) /
                                    sizeof(hala_text__required_stage_checklist_areas[0]);
             ++index) {
            const char *required_area = hala_text__required_stage_checklist_areas[index];

            if (!hala_text__csv_contains_span(checklist_areas,
                                              required_area,
                                              strlen(required_area))) {
                stage_checklist_ok = 0;
                ok = 0;
                hala_text__append_csv_value(missing_areas,
                                            sizeof(missing_areas),
                                            required_area);
            }
        }
        if (missing_areas[0] != '\0') {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_STAGE_CHECKLIST_GAP",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Stage checklist does not cover every required freeze-stage control area",
                                 "missing_areas",
                                 missing_areas);
        } else if (stage_checklist_ok) {
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_STAGE_CHECKLIST_READY",
                                 HALA_TEXT_SEVERITY_INFO,
                                 "Stage checklist covers the frozen control areas and deliverable inventory",
                                 "areas",
                                 checklist_areas);
        }
    }
    if (ok) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_FOUNDATION_TABLES_OK",
                             HALA_TEXT_SEVERITY_INFO,
                             "Foundation tables passed cross-reference audit",
                             "packet",
                             HALA_TEXT_FOUNDATION_PACKET);
    }
    return ok;
}

int hala_text_evaluate_acceptance_case(const hala_text_acceptance_case_entry *entry,
                                       const hala_text_metadata *metadata,
                                       const hala_text_encoding_probe *probe,
                                       const hala_text_normalization_report *report,
                                       const char *utf8_text,
                                       hala_text_acceptance_evaluation *out_evaluation) {
    if (entry == NULL || metadata == NULL || report == NULL || out_evaluation == NULL) {
        return 0;
    }

    hala_text__init_acceptance_evaluation(out_evaluation);
    hala_text__copy_string(out_evaluation->case_id,
                           sizeof(out_evaluation->case_id),
                           entry->case_id);
    out_evaluation->format_match = hala_text__format_is_compatible(entry->format_kind,
                                                                   metadata->format_kind);
    out_evaluation->encoding_match = hala_text_encoding_is_compatible(entry->expected_encoding,
                                                                      metadata->source_encoding);
    out_evaluation->record_count_match = metadata->record_count == entry->expected_record_count;
    out_evaluation->decoded_character_ratio = hala_text__decoded_character_ratio(probe, report);
    out_evaluation->normalized_bytes_per_character =
        hala_text_normalized_bytes_per_character(report);
    out_evaluation->metadata_overhead_ratio = hala_text_metadata_overhead_ratio(metadata);
    out_evaluation->control_code_residue = hala_text__control_code_residue(utf8_text);

    if (!out_evaluation->format_match) {
        out_evaluation->passed = 0;
        hala_text__push_diag(out_evaluation->diagnostics,
                             &out_evaluation->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_ACCEPTANCE_FORMAT_MISMATCH",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Observed format does not match the frozen acceptance case",
                             "case_id",
                             entry->case_id);
    }
    if (!out_evaluation->encoding_match) {
        out_evaluation->passed = 0;
        hala_text__push_diag(out_evaluation->diagnostics,
                             &out_evaluation->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_ACCEPTANCE_ENCODING_MISMATCH",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Observed encoding does not match the frozen acceptance case",
                             "case_id",
                             entry->case_id);
    }
    if (!out_evaluation->record_count_match) {
        out_evaluation->passed = 0;
        hala_text__push_diag(out_evaluation->diagnostics,
                             &out_evaluation->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_ACCEPTANCE_RECORD_MISMATCH",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Observed record count does not match the frozen acceptance case",
                             "case_id",
                             entry->case_id);
    }
    if (metadata->codepoint_count < entry->min_character_count) {
        out_evaluation->passed = 0;
        hala_text__push_diag(out_evaluation->diagnostics,
                             &out_evaluation->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_ACCEPTANCE_MIN_CHARACTER_COUNT",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Observed character count is below the frozen threshold",
                             "case_id",
                             entry->case_id);
    }
    if (out_evaluation->decoded_character_ratio < entry->min_decoded_character_ratio) {
        out_evaluation->passed = 0;
        hala_text__push_diag(out_evaluation->diagnostics,
                             &out_evaluation->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_ACCEPTANCE_DECODE_RATIO",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Decoded character ratio is below the frozen threshold",
                             "case_id",
                             entry->case_id);
    }
    if (out_evaluation->normalized_bytes_per_character >
        entry->max_normalized_bytes_per_character) {
        out_evaluation->passed = 0;
        hala_text__push_diag(out_evaluation->diagnostics,
                             &out_evaluation->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_ACCEPTANCE_BYTES_PER_CHARACTER",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Normalized bytes per character exceeds the frozen threshold",
                             "case_id",
                             entry->case_id);
    }
    if (out_evaluation->metadata_overhead_ratio > entry->max_metadata_overhead_ratio) {
        out_evaluation->passed = 0;
        hala_text__push_diag(out_evaluation->diagnostics,
                             &out_evaluation->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_ACCEPTANCE_METADATA_OVERHEAD",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Metadata overhead ratio exceeds the frozen threshold",
                             "case_id",
                             entry->case_id);
    }
    if (out_evaluation->control_code_residue > entry->max_control_code_residue) {
        out_evaluation->passed = 0;
        hala_text__push_diag(out_evaluation->diagnostics,
                             &out_evaluation->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_ACCEPTANCE_CONTROL_RESIDUE",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Control code residue exceeds the frozen threshold",
                             "case_id",
                             entry->case_id);
    }
    if (out_evaluation->passed) {
        hala_text__push_diag(out_evaluation->diagnostics,
                             &out_evaluation->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_ACCEPTANCE_CASE_PASSED",
                             HALA_TEXT_SEVERITY_INFO,
                             "Acceptance case satisfied the frozen thresholds",
                             "case_id",
                             entry->case_id);
    }
    return 1;
}

int hala_text_evaluate_acceptance_suite(int public_only,
                                        hala_text_file_buffer *buffer,
                                        hala_text_acceptance_evaluation *case_reports,
                                        size_t *case_report_count,
                                        size_t max_case_reports,
                                        hala_text_acceptance_suite_evaluation *out_evaluation) {
    hala_text_file_buffer local_buffer;
    hala_text_file_buffer utf8_buffer;
    hala_text_file_buffer *scan_buffer = buffer;
    size_t index;
    uint32_t encoding_mask = 0U;
    int first_case = 1;
    int truncated_reports = 0;
    int truncated_gate_reports = 0;
    int ok = 1;

    if (case_report_count != NULL) {
        *case_report_count = 0U;
    }
    if (out_evaluation == NULL) {
        return 0;
    }

    hala_text__init_acceptance_suite_evaluation(out_evaluation, public_only);
    out_evaluation->term_alias_field_completion = hala_text__validated_term_alias_completion();
    out_evaluation->relation_sample_field_completion = hala_text__validated_relation_sample_completion();
    out_evaluation->task_sheet_field_completion = hala_text__validated_task_sheet_completion();
    out_evaluation->lexical_trace_field_completion = hala_text__validated_lexical_trace_completion();
    hala_text_file_buffer_init(&utf8_buffer);

    if (scan_buffer == NULL) {
        hala_text_file_buffer_init(&local_buffer);
        scan_buffer = &local_buffer;
    }

    for (index = 0U; index < sizeof(hala_text__acceptance_cases) / sizeof(hala_text__acceptance_cases[0]);
         ++index) {
        const hala_text_acceptance_case_entry *entry = &hala_text__acceptance_cases[index];
        hala_text_metadata metadata;
        hala_text_encoding_probe probe;
        hala_text_normalization_report report;
        hala_text_acceptance_evaluation case_evaluation;
        hala_text_diagnostic diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
        size_t diagnostic_count = 0U;
        size_t utf8_capacity = 0U;

        if (!hala_text__acceptance_case_selected(entry, public_only)) {
            continue;
        }
        memset(&metadata, 0, sizeof(metadata));
        memset(&probe, 0, sizeof(probe));
        memset(&report, 0, sizeof(report));
        memset(&case_evaluation, 0, sizeof(case_evaluation));

        if (!hala_text_read_file(entry->asset_path,
                                 scan_buffer,
                                 diagnostics,
                                 &diagnostic_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS)) {
            hala_text__push_diag(out_evaluation->diagnostics,
                                 &out_evaluation->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_ACCEPTANCE_CASE_EXECUTION_FAILED",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Acceptance suite could not execute one of the frozen text cases",
                                 "case_id",
                                 entry->case_id);
            out_evaluation->passed = 0;
            ok = 0;
            break;
        }
        if (scan_buffer->size > (SIZE_MAX - 4U) / 4U) {
            hala_text__push_diag(out_evaluation->diagnostics,
                                 &out_evaluation->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_ACCEPTANCE_CASE_TOO_LARGE",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Acceptance suite input is too large to reserve a UTF-8 scratch buffer",
                                 "case_id",
                                 entry->case_id);
            out_evaluation->passed = 0;
            ok = 0;
            break;
        }
        utf8_capacity = scan_buffer->size * 4U + 4U;
        if (!hala_text_file_buffer_reserve(&utf8_buffer, utf8_capacity) ||
            utf8_buffer.data == NULL) {
            hala_text__push_diag(out_evaluation->diagnostics,
                                 &out_evaluation->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_ACCEPTANCE_UTF8_BUFFER",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Acceptance suite could not reserve a UTF-8 scratch buffer",
                                 "case_id",
                                 entry->case_id);
            out_evaluation->passed = 0;
            ok = 0;
            break;
        }
        ((char *) utf8_buffer.data)[0] = '\0';
        if (!hala_text_scan_document_buffer(scan_buffer->data,
                                            scan_buffer->size,
                                            entry->case_id,
                                            entry->asset_path,
                                            &metadata,
                                            &probe,
                                            &report,
                                            (char *) utf8_buffer.data,
                                            utf8_buffer.capacity) ||
            !hala_text_evaluate_acceptance_case(entry,
                                                &metadata,
                                                &probe,
                                                &report,
                                                (const char *) utf8_buffer.data,
                                                &case_evaluation)) {
            hala_text__push_diag(out_evaluation->diagnostics,
                                 &out_evaluation->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_ACCEPTANCE_CASE_EXECUTION_FAILED",
                                 HALA_TEXT_SEVERITY_ERROR,
                                 "Acceptance suite could not execute one of the frozen text cases",
                                 "case_id",
                                 entry->case_id);
            out_evaluation->passed = 0;
            ok = 0;
            break;
        }

        if (case_reports != NULL) {
            if (out_evaluation->selected_case_count < max_case_reports) {
                case_reports[out_evaluation->selected_case_count] = case_evaluation;
            } else {
                truncated_reports = 1;
            }
        }

        out_evaluation->selected_case_count += 1U;
        if (case_evaluation.passed) {
            out_evaluation->passed_case_count += 1U;
        }
        if (entry->public_case && case_evaluation.encoding_match &&
            metadata.source_encoding >= HALA_TEXT_ENCODING_ASCII &&
            metadata.source_encoding <= HALA_TEXT_ENCODING_CP1252) {
            encoding_mask |= (uint32_t) 1U << (uint32_t) metadata.source_encoding;
        }
        if (first_case) {
            out_evaluation->min_decoded_character_ratio = case_evaluation.decoded_character_ratio;
            out_evaluation->max_control_code_residue = case_evaluation.control_code_residue;
            out_evaluation->max_normalized_bytes_per_character =
                case_evaluation.normalized_bytes_per_character;
            out_evaluation->max_metadata_overhead_ratio = case_evaluation.metadata_overhead_ratio;
            first_case = 0;
        } else {
            if (case_evaluation.decoded_character_ratio < out_evaluation->min_decoded_character_ratio) {
                out_evaluation->min_decoded_character_ratio = case_evaluation.decoded_character_ratio;
            }
            if (case_evaluation.control_code_residue > out_evaluation->max_control_code_residue) {
                out_evaluation->max_control_code_residue = case_evaluation.control_code_residue;
            }
            if (case_evaluation.normalized_bytes_per_character >
                out_evaluation->max_normalized_bytes_per_character) {
                out_evaluation->max_normalized_bytes_per_character =
                    case_evaluation.normalized_bytes_per_character;
            }
            if (case_evaluation.metadata_overhead_ratio >
                out_evaluation->max_metadata_overhead_ratio) {
                out_evaluation->max_metadata_overhead_ratio =
                    case_evaluation.metadata_overhead_ratio;
            }
        }
    }

    if (ok) {
        size_t gate_index;
        double actual = 0.0;
        char count_buffer[32];

        if (case_report_count != NULL) {
            *case_report_count = out_evaluation->selected_case_count;
        }
        if (out_evaluation->selected_case_count > 0U) {
            out_evaluation->public_case_pass_ratio =
                (double) out_evaluation->passed_case_count /
                (double) out_evaluation->selected_case_count;
        }
        for (index = 0U; index <= HALA_TEXT_ENCODING_CP1252; ++index) {
            if ((encoding_mask & ((uint32_t) 1U << (uint32_t) index)) != 0U) {
                out_evaluation->public_encoding_variant_count += 1.0;
            }
        }
        if (truncated_reports) {
            snprintf(count_buffer,
                     sizeof(count_buffer),
                     "%zu",
                     out_evaluation->selected_case_count);
            hala_text__push_diag(out_evaluation->diagnostics,
                                 &out_evaluation->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_ACCEPTANCE_REPORT_CAPACITY",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Acceptance suite filled the caller report buffer before every case could be copied",
                                 "selected_cases",
                                 count_buffer);
        }

        for (gate_index = 0U;
             gate_index < sizeof(hala_text__acceptance_gates) / sizeof(hala_text__acceptance_gates[0]);
             ++gate_index) {
            const hala_text_acceptance_gate *gate = &hala_text__acceptance_gates[gate_index];
            int has_metric = 0;
            int gate_passed = 0;

            if (!hala_text__acceptance_gate_selected(gate, public_only)) {
                continue;
            }
            out_evaluation->selected_gate_count += 1U;
            has_metric = hala_text__acceptance_metric_value(out_evaluation, gate->metric_id, &actual);
            if (has_metric) {
                gate_passed = hala_text__metric_passes(gate->comparator, actual, gate->threshold);
            }
            if (!hala_text__append_acceptance_gate_report(out_evaluation,
                                                          gate,
                                                          has_metric,
                                                          actual,
                                                          gate_passed)) {
                truncated_gate_reports = 1;
            }
            if (!has_metric) {
                out_evaluation->passed = 0;
                out_evaluation->failing_gate_count += 1U;
                hala_text__append_csv_value(out_evaluation->failing_gate_ids,
                                            sizeof(out_evaluation->failing_gate_ids),
                                            gate->gate_id);
                hala_text__push_diag(out_evaluation->diagnostics,
                                     &out_evaluation->diagnostics_count,
                                     HALA_TEXT_MAX_DIAGNOSTICS,
                                     "HALA_TEXT_ACCEPTANCE_METRIC_MISSING",
                                     HALA_TEXT_SEVERITY_WARNING,
                                     "Acceptance suite is missing a metric required by the frozen gate set",
                                     "gate_id",
                                     gate->gate_id);
                continue;
            }
            if (!gate_passed) {
                out_evaluation->passed = 0;
                out_evaluation->failing_gate_count += 1U;
                hala_text__append_csv_value(out_evaluation->failing_gate_ids,
                                            sizeof(out_evaluation->failing_gate_ids),
                                            gate->gate_id);
                hala_text__push_diag(out_evaluation->diagnostics,
                                     &out_evaluation->diagnostics_count,
                                     HALA_TEXT_MAX_DIAGNOSTICS,
                                     "HALA_TEXT_ACCEPTANCE_GATE_FAILED",
                                     HALA_TEXT_SEVERITY_WARNING,
                                     "Text foundation acceptance gate failed during suite evaluation",
                                     "gate_id",
                                     gate->gate_id);
            }
        }
        if (truncated_gate_reports) {
            snprintf(count_buffer,
                     sizeof(count_buffer),
                     "%zu",
                     out_evaluation->selected_gate_count);
            hala_text__push_diag(out_evaluation->diagnostics,
                                 &out_evaluation->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_ACCEPTANCE_GATE_REPORT_CAPACITY",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Acceptance suite filled the gate report array before every selected gate could be copied",
                                 "selected_gates",
                                 count_buffer);
        }
        if (out_evaluation->passed) {
            snprintf(count_buffer,
                     sizeof(count_buffer),
                     "%zu",
                     out_evaluation->selected_gate_count);
            hala_text__push_diag(out_evaluation->diagnostics,
                                 &out_evaluation->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_ACCEPTANCE_GATE_PASSED",
                                 HALA_TEXT_SEVERITY_INFO,
                                 "Text foundation acceptance gates satisfied for the selected suite",
                                 "gate_count",
                                 count_buffer);
        }
    }

    hala_text_file_buffer_reset(&utf8_buffer);
    if (scan_buffer == &local_buffer) {
        hala_text_file_buffer_reset(&local_buffer);
    }
    return ok;
}

static int hala_text__workspace_acceptance_gate_selected(const char *gate_id) {
    if (gate_id == NULL || gate_id[0] == '\0') {
        return 0;
    }
    if (hala_text__token_is_known(gate_id,
                                  strlen(gate_id),
                                  hala_text__packet_acceptance_gate_ids,
                                  sizeof(hala_text__packet_acceptance_gate_ids) /
                                      sizeof(hala_text__packet_acceptance_gate_ids[0]))) {
        return 1;
    }
    return hala_text__token_is_known(gate_id,
                                     strlen(gate_id),
                                     hala_text__supplemental_acceptance_gate_ids,
                                     sizeof(hala_text__supplemental_acceptance_gate_ids) /
                                         sizeof(hala_text__supplemental_acceptance_gate_ids[0]));
}

static int hala_text__workspace_acceptance_has_gate_report(
    const hala_text_acceptance_suite_evaluation *evaluation,
    const char *gate_id) {
    size_t index = 0U;

    if (evaluation == NULL || gate_id == NULL || gate_id[0] == '\0') {
        return 0;
    }
    for (index = 0U; index < evaluation->gate_report_count; ++index) {
        if (strcmp(evaluation->gate_reports[index].gate_id, gate_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_text__augment_workspace_acceptance_evaluation(
    hala_text_acceptance_suite_evaluation *evaluation) {
    const hala_text_acceptance_gate *gates = NULL;
    size_t gate_count = 0U;
    size_t index = 0U;
    int ok = 1;

    if (evaluation == NULL) {
        return 0;
    }

    gates = hala_text_acceptance_gates(&gate_count);
    for (index = 0U; index < gate_count; ++index) {
        const hala_text_acceptance_gate *gate = &gates[index];
        double actual = 0.0;
        int has_metric = 0;
        int gate_passed = 0;

        if (!hala_text__workspace_acceptance_gate_selected(gate->gate_id) ||
            hala_text__workspace_acceptance_has_gate_report(evaluation, gate->gate_id)) {
            continue;
        }

        evaluation->selected_gate_count += 1U;
        has_metric = hala_text__acceptance_metric_value(evaluation, gate->metric_id, &actual);
        if (has_metric) {
            gate_passed = hala_text__metric_passes(gate->comparator, actual, gate->threshold);
        }
        if (!hala_text__append_acceptance_gate_report(evaluation,
                                                      gate,
                                                      has_metric,
                                                      actual,
                                                      gate_passed)) {
            ok = 0;
            continue;
        }
        if (!has_metric) {
            evaluation->passed = 0;
            evaluation->failing_gate_count += 1U;
            hala_text__append_csv_value_unique(evaluation->failing_gate_ids,
                                               sizeof(evaluation->failing_gate_ids),
                                               gate->gate_id);
            hala_text__push_diag(evaluation->diagnostics,
                                 &evaluation->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_ACCEPTANCE_METRIC_MISSING",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Acceptance suite is missing a metric required by the frozen gate set",
                                 "gate_id",
                                 gate->gate_id);
            continue;
        }
        if (!gate_passed) {
            evaluation->passed = 0;
            evaluation->failing_gate_count += 1U;
            hala_text__append_csv_value_unique(evaluation->failing_gate_ids,
                                               sizeof(evaluation->failing_gate_ids),
                                               gate->gate_id);
            hala_text__push_diag(evaluation->diagnostics,
                                 &evaluation->diagnostics_count,
                                 HALA_TEXT_MAX_DIAGNOSTICS,
                                 "HALA_TEXT_ACCEPTANCE_GATE_FAILED",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Text foundation acceptance gate failed during suite evaluation",
                                 "gate_id",
                                 gate->gate_id);
        }
    }

    return ok;
}

int hala_text_audit_workspace_formal_asset_return_paths(
    const hala_text_formal_asset_return_path *entries,
    size_t entry_count,
    hala_text_diagnostic *diagnostics,
    size_t *diagnostic_count,
    size_t max_diagnostics) {
    const hala_text_formal_asset_return_path *expected_entries = NULL;
    size_t expected_count = 0U;
    size_t index = 0U;
    int ok = 1;
    int validator_ok = 1;

    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }

    expected_entries = hala_text_formal_asset_return_paths(&expected_count);
    if (entries == NULL) {
        if (expected_count > 0U) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Formal asset return path inventory does not match the frozen workspace return surfaces",
                                 "entry_id",
                                 "workspace_entry.text_foundation");
        }
        return ok;
    }

    if (entry_count != expected_count) {
        char count_buffer[32];

        ok = 0;
        snprintf(count_buffer,
                 sizeof(count_buffer),
                 "%zu/%zu",
                 entry_count,
                 expected_count);
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Formal asset return path inventory does not match the frozen workspace return surfaces",
                             "return_path_count",
                             count_buffer);
    }

    for (index = 0U; index < entry_count; ++index) {
        const hala_text_formal_asset_return_path *entry = &entries[index];
        const hala_text_formal_asset_return_path *expected_entry = NULL;
        size_t prior_index = 0U;
        const char *workflow_cursor = NULL;
        const char *workflow_begin = NULL;
        const char *workflow_end = NULL;

        HALA_TEXT_VALIDATE_APPEND_DIAGS(validator_ok,
                                        hala_text_validate_formal_asset_return_path,
                                        entry,
                                        diagnostics,
                                        diagnostic_count,
                                        max_diagnostics);
        if (!validator_ok) {
            ok = 0;
        }

        if (!hala_text__token_is_known(entry->asset_id,
                                       strlen(entry->asset_id),
                                       hala_text__frozen_object_ids,
                                       sizeof(hala_text__frozen_object_ids) /
                                           sizeof(hala_text__frozen_object_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKSPACE_RETURN_ASSET_MISSING",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Formal asset return path references an unknown frozen asset identifier",
                                 "asset_id",
                                 entry->asset_id);
        }

        expected_entry =
            hala_text__find_formal_asset_return_path_by_asset_id(expected_entries,
                                                                 expected_count,
                                                                 entry->asset_id,
                                                                 NULL);
        if (expected_entry == NULL) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Formal asset return path inventory does not match the frozen workspace return surfaces",
                                 "asset_id",
                                 entry->asset_id);
            continue;
        }

        for (prior_index = 0U; prior_index < index; ++prior_index) {
            if (strcmp(entries[prior_index].asset_id, entry->asset_id) == 0) {
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH",
                                     HALA_TEXT_SEVERITY_WARNING,
                                     "Formal asset return path inventory does not match the frozen workspace return surfaces",
                                     "asset_id",
                                     entry->asset_id);
                break;
            }
        }

        if (!hala_text__token_is_known(entry->return_target,
                                       strlen(entry->return_target),
                                       hala_text__frozen_object_ids,
                                       sizeof(hala_text__frozen_object_ids) /
                                           sizeof(hala_text__frozen_object_ids[0]))) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKSPACE_RETURN_TARGET_MISSING",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Formal asset return path references an unknown return target",
                                 "return_target",
                                 entry->return_target);
        }
        if (strcmp(entry->return_target, expected_entry->return_target) != 0) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKSPACE_RETURN_TARGET_CONTRACT_MISMATCH",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Formal asset return path return target does not match the owning frozen asset contract",
                                 "asset_id",
                                 entry->asset_id);
        }

        workflow_cursor = entry->source_workflows;
        while (hala_text__next_csv_token(&workflow_cursor, &workflow_begin, &workflow_end)) {
            size_t workflow_length = (size_t) (workflow_end - workflow_begin);

            if (!hala_text__token_is_known(workflow_begin,
                                           workflow_length,
                                           hala_text__workflow_ids,
                                           sizeof(hala_text__workflow_ids) /
                                               sizeof(hala_text__workflow_ids[0]))) {
                char workflow_id[HALA_TEXT_MAX_LABEL];

                hala_text__copy_trimmed_range(workflow_id,
                                              sizeof(workflow_id),
                                              workflow_begin,
                                              workflow_end);
                ok = 0;
                hala_text__push_diag(diagnostics,
                                     diagnostic_count,
                                     max_diagnostics,
                                     "HALA_TEXT_WORKSPACE_RETURN_WORKFLOW_MISSING",
                                     HALA_TEXT_SEVERITY_WARNING,
                                     "Formal asset return path references an unknown source workflow",
                                     "workflow_id",
                                     workflow_id);
            }
        }

        if (!hala_text__csv_set_matches(entry->source_workflows,
                                        expected_entry->source_workflows)) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKSPACE_RETURN_WORKFLOW_CONTRACT_MISMATCH",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Formal asset return path source workflows do not match the owning formal object workflow contract",
                                 "asset_id",
                                 entry->asset_id);
        }
        if (strcmp(entry->required_stage, expected_entry->required_stage) != 0) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKSPACE_RETURN_STAGE_MISMATCH",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Formal asset return path declares a stage outside the frozen workspace entry stage",
                                 "required_stage",
                                 entry->required_stage);
        }
    }

    for (index = 0U; index < expected_count; ++index) {
        if (hala_text__find_formal_asset_return_path_by_asset_id(entries,
                                                                 entry_count,
                                                                 expected_entries[index].asset_id,
                                                                 NULL) == NULL) {
            ok = 0;
            hala_text__push_diag(diagnostics,
                                 diagnostic_count,
                                 max_diagnostics,
                                 "HALA_TEXT_WORKSPACE_RETURN_INVENTORY_MISMATCH",
                                 HALA_TEXT_SEVERITY_WARNING,
                                 "Formal asset return path inventory does not match the frozen workspace return surfaces",
                                 "asset_id",
                                 expected_entries[index].asset_id);
        }
    }

    if (ok) {
        char count_buffer[32];

        snprintf(count_buffer, sizeof(count_buffer), "%zu", entry_count);
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_WORKSPACE_RETURN_PATHS_READY",
                             HALA_TEXT_SEVERITY_INFO,
                             "Workspace entry return-path inventory matches the frozen asset boundary",
                             "return_path_count",
                             count_buffer);
    }

    return ok;
}

int hala_text_build_foundation_workspace_entry(
    hala_text_file_buffer *buffer,
    hala_text_acceptance_evaluation *case_reports,
    size_t *case_report_count,
    size_t max_case_reports,
    hala_text_foundation_workspace_entry *out_entry) {
    size_t corpus_catalog_count = 0U;
    size_t literature_task_count = 0U;
    size_t term_glossary_count = 0U;
    size_t relation_sample_count = 0U;
    size_t acceptance_case_count = 0U;
    size_t audit_diagnostic_count = 0U;
    size_t catalog_audit_diagnostic_count = 0U;
    size_t return_path_audit_diagnostic_count = 0U;
    int table_audit_passed = 0;
    int catalog_audit_passed = 0;
    int return_path_audit_passed = 0;
    hala_text_diagnostic audit_diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_diagnostic catalog_audit_diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];
    hala_text_diagnostic return_path_audit_diagnostics[HALA_TEXT_MAX_DIAGNOSTICS];

    if (case_report_count != NULL) {
        *case_report_count = 0U;
    }
    if (out_entry == NULL) {
        return 0;
    }

    hala_text_init_foundation_workspace_entry(out_entry);
    memset(audit_diagnostics, 0, sizeof(audit_diagnostics));
    memset(catalog_audit_diagnostics, 0, sizeof(catalog_audit_diagnostics));
    memset(return_path_audit_diagnostics, 0, sizeof(return_path_audit_diagnostics));

    out_entry->foundation_packet = hala_text_foundation_packet();
    out_entry->corpus_catalog = hala_text_corpus_catalog_entries(&corpus_catalog_count);
    out_entry->corpus_catalog_count = corpus_catalog_count;
    out_entry->literature_tasks = hala_text_task_sheet_entries(&literature_task_count);
    out_entry->literature_task_count = literature_task_count;
    out_entry->term_glossary = hala_text_term_alias_records(&term_glossary_count);
    out_entry->term_glossary_count = term_glossary_count;
    out_entry->relation_samples = hala_text_entity_relation_samples(&relation_sample_count);
    out_entry->relation_sample_count = relation_sample_count;
    if (out_entry->foundation_packet != NULL) {
        out_entry->frozen_objects = out_entry->foundation_packet->frozen_objects;
        out_entry->public_capabilities = out_entry->foundation_packet->public_capabilities;
        out_entry->internal_validation_capabilities =
            out_entry->foundation_packet->internal_validation_capabilities;
        out_entry->packet_acceptance_case_ids =
            out_entry->foundation_packet->packet_acceptance_case_ids;
        out_entry->supplemental_acceptance_case_ids =
            out_entry->foundation_packet->supplemental_acceptance_case_ids;
        out_entry->packet_acceptance_gate_ids =
            out_entry->foundation_packet->packet_acceptance_gate_ids;
        out_entry->supplemental_acceptance_gate_ids =
            out_entry->foundation_packet->supplemental_acceptance_gate_ids;
        out_entry->packet_lexical_trace_ids =
            out_entry->foundation_packet->packet_lexical_trace_ids;
        out_entry->supplemental_lexical_trace_ids =
            out_entry->foundation_packet->supplemental_lexical_trace_ids;
        out_entry->hardware_evaluation_lanes =
            out_entry->foundation_packet->hardware_evaluation_lanes;
        out_entry->workflow_services = out_entry->foundation_packet->workflow_services;
        out_entry->workflow_service_count =
            out_entry->foundation_packet->workflow_service_count;
        out_entry->shared_foundation_entries =
            out_entry->foundation_packet->shared_foundation_entries;
        out_entry->shared_foundation_entry_count =
            out_entry->foundation_packet->shared_foundation_entry_count;
        out_entry->acceptance_threshold_entries =
            out_entry->foundation_packet->acceptance_threshold_entries;
        out_entry->acceptance_threshold_entry_count =
            out_entry->foundation_packet->acceptance_threshold_entry_count;
        out_entry->external_bridge_policy_entries =
            out_entry->foundation_packet->external_bridge_policy_entries;
        out_entry->external_bridge_policy_entry_count =
            out_entry->foundation_packet->external_bridge_policy_entry_count;
        out_entry->formal_objects = out_entry->foundation_packet->formal_objects;
        out_entry->formal_object_count = out_entry->foundation_packet->formal_object_count;
        out_entry->object_semantic_contracts =
            out_entry->foundation_packet->object_semantic_contracts;
        out_entry->object_semantic_contract_count =
            out_entry->foundation_packet->object_semantic_contract_count;
        out_entry->workflows = out_entry->foundation_packet->workflows;
        out_entry->workflow_count = out_entry->foundation_packet->workflow_count;
        out_entry->acceptance_gates = out_entry->foundation_packet->acceptance_gates;
        out_entry->acceptance_gate_count = out_entry->foundation_packet->acceptance_gate_count;
        out_entry->template_assets = out_entry->foundation_packet->template_assets;
        out_entry->template_asset_count = out_entry->foundation_packet->template_asset_count;
        out_entry->runtime_bindings = out_entry->foundation_packet->runtime_bindings;
        out_entry->runtime_binding_count = out_entry->foundation_packet->runtime_binding_count;
        out_entry->capability_commitments =
            out_entry->foundation_packet->capability_commitments;
        out_entry->capability_commitment_count =
            out_entry->foundation_packet->capability_commitment_count;
        out_entry->promotion_milestones =
            out_entry->foundation_packet->promotion_milestones;
        out_entry->promotion_milestone_count =
            out_entry->foundation_packet->promotion_milestone_count;
        out_entry->external_bridge_plans =
            out_entry->foundation_packet->external_bridge_plans;
        out_entry->external_bridge_plan_count =
            out_entry->foundation_packet->external_bridge_plan_count;
        out_entry->documentation_assets = out_entry->foundation_packet->documentation_assets;
        out_entry->documentation_asset_count = out_entry->foundation_packet->documentation_asset_count;
        out_entry->stage_checklist = out_entry->foundation_packet->stage_checklist;
        out_entry->stage_checklist_count = out_entry->foundation_packet->stage_checklist_count;
        out_entry->formal_asset_return_paths =
            out_entry->foundation_packet->formal_asset_return_paths;
        out_entry->formal_asset_return_path_count =
            out_entry->foundation_packet->formal_asset_return_path_count;
        out_entry->dependency_alignments =
            out_entry->foundation_packet->dependency_alignments;
        out_entry->dependency_alignment_count =
            out_entry->foundation_packet->dependency_alignment_count;
        out_entry->lexical_trace_samples = out_entry->foundation_packet->lexical_trace_samples;
        out_entry->lexical_trace_sample_count =
            out_entry->foundation_packet->lexical_trace_sample_count;
        out_entry->runtime_alignment = out_entry->foundation_packet->runtime_alignment;
        out_entry->integration_targets = out_entry->foundation_packet->integration_targets;
        out_entry->reference_profiles = out_entry->foundation_packet->reference_profiles;
        out_entry->asset_paths = out_entry->foundation_packet->asset_paths;
    }

    table_audit_passed =
        hala_text_audit_foundation_tables(audit_diagnostics,
                                          &audit_diagnostic_count,
                                          HALA_TEXT_MAX_DIAGNOSTICS);
    return_path_audit_passed =
        hala_text_audit_workspace_formal_asset_return_paths(
            out_entry->formal_asset_return_paths,
            out_entry->formal_asset_return_path_count,
            return_path_audit_diagnostics,
            &return_path_audit_diagnostic_count,
            HALA_TEXT_MAX_DIAGNOSTICS);
    catalog_audit_passed =
        hala_text__audit_workspace_catalog_entries(buffer,
                                                   catalog_audit_diagnostics,
                                                   &catalog_audit_diagnostic_count,
                                                   HALA_TEXT_MAX_DIAGNOSTICS);
    out_entry->audit_passed =
        table_audit_passed && catalog_audit_passed && return_path_audit_passed;
    hala_text__append_diags(out_entry->diagnostics,
                            &out_entry->diagnostics_count,
                            HALA_TEXT_MAX_DIAGNOSTICS,
                            audit_diagnostics,
                            audit_diagnostic_count);
    hala_text__append_diags(out_entry->diagnostics,
                            &out_entry->diagnostics_count,
                            HALA_TEXT_MAX_DIAGNOSTICS,
                            return_path_audit_diagnostics,
                            return_path_audit_diagnostic_count);
    hala_text__append_diags(out_entry->diagnostics,
                            &out_entry->diagnostics_count,
                            HALA_TEXT_MAX_DIAGNOSTICS,
                            catalog_audit_diagnostics,
                            catalog_audit_diagnostic_count);

    /* Keep a stable full acceptance snapshot on the workspace entry itself. */
    if (!hala_text_evaluate_acceptance_suite(1,
                                             buffer,
                                             out_entry->acceptance_case_report_storage,
                                             &acceptance_case_count,
                                             HALA_TEXT_MAX_ACCEPTANCE_CASE_REPORTS,
                                             &out_entry->acceptance_evaluation)) {
        hala_text__push_diag(out_entry->diagnostics,
                             &out_entry->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_WORKSPACE_ACCEPTANCE_EXECUTION_FAILED",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Workspace entry could not complete the public acceptance suite",
                             "entry_id",
                             out_entry->entry_id);
        return 0;
    }
    if (!hala_text__augment_workspace_acceptance_evaluation(&out_entry->acceptance_evaluation)) {
        hala_text__push_diag(out_entry->diagnostics,
                             &out_entry->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_WORKSPACE_ACCEPTANCE_GATE_REPORT_TRUNCATED",
                             HALA_TEXT_SEVERITY_WARNING,
                             "Workspace entry could not append every frozen gate report to the public acceptance view",
                             "entry_id",
                             out_entry->entry_id);
    }

    out_entry->acceptance_case_report_count =
        acceptance_case_count < HALA_TEXT_MAX_ACCEPTANCE_CASE_REPORTS
            ? acceptance_case_count
            : HALA_TEXT_MAX_ACCEPTANCE_CASE_REPORTS;
    out_entry->acceptance_case_reports =
        out_entry->acceptance_case_report_count > 0U
            ? out_entry->acceptance_case_report_storage
            : NULL;
    if (case_reports != NULL && max_case_reports > 0U && out_entry->acceptance_case_report_count > 0U) {
        size_t copied_case_report_count = out_entry->acceptance_case_report_count;

        if (copied_case_report_count > max_case_reports) {
            copied_case_report_count = max_case_reports;
        }
        memcpy(case_reports,
               out_entry->acceptance_case_report_storage,
               copied_case_report_count * sizeof(out_entry->acceptance_case_report_storage[0]));
    }
    out_entry->acceptance_gate_reports = out_entry->acceptance_evaluation.gate_reports;
    out_entry->acceptance_gate_report_count = out_entry->acceptance_evaluation.gate_report_count;
    hala_text__copy_string(out_entry->failing_gate_ids,
                           sizeof(out_entry->failing_gate_ids),
                           out_entry->acceptance_evaluation.failing_gate_ids);
    hala_text__append_diags(out_entry->diagnostics,
                            &out_entry->diagnostics_count,
                            HALA_TEXT_MAX_DIAGNOSTICS,
                            out_entry->acceptance_evaluation.diagnostics,
                            out_entry->acceptance_evaluation.diagnostics_count);
    out_entry->passed = out_entry->audit_passed && out_entry->acceptance_evaluation.passed;

    if (out_entry->passed) {
        hala_text__push_diag(out_entry->diagnostics,
                             &out_entry->diagnostics_count,
                             HALA_TEXT_MAX_DIAGNOSTICS,
                             "HALA_TEXT_WORKSPACE_ENTRY_READY",
                             HALA_TEXT_SEVERITY_INFO,
                             "Workspace entry aggregates the public text packet with passing audit and acceptance evidence",
                             "entry_id",
                             out_entry->entry_id);
    }
    if (case_report_count != NULL) {
        *case_report_count = acceptance_case_count;
    }
    return 1;
}

const hala_text_corpus_catalog_entry *
hala_text_foundation_workspace_entry_catalog_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *corpus_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_catalog_entry(entry->corpus_catalog,
                                         entry->corpus_catalog_count,
                                         corpus_id);
}

const hala_text_task_sheet_entry *
hala_text_foundation_workspace_entry_task_sheet_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *task_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_task_sheet_entry(entry->literature_tasks,
                                            entry->literature_task_count,
                                            task_id);
}

const hala_text_term_alias_record *
hala_text_foundation_workspace_entry_term_alias_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *term_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_term_alias_record(entry->term_glossary,
                                             entry->term_glossary_count,
                                             term_id);
}

const hala_text_entity_relation_sample *
hala_text_foundation_workspace_entry_relation_sample_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *sample_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_relation_sample_entry(entry->relation_samples,
                                                 entry->relation_sample_count,
                                                 sample_id);
}

const hala_text_template_asset *
hala_text_foundation_workspace_entry_template_asset_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *template_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_template_asset_entry(entry->template_assets,
                                                entry->template_asset_count,
                                                template_id);
}

const hala_text_runtime_binding *
hala_text_foundation_workspace_entry_runtime_binding_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *binding_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_runtime_binding_entry(entry->runtime_bindings,
                                                 entry->runtime_binding_count,
                                                 binding_id);
}

const hala_text_capability_commitment *
hala_text_foundation_workspace_entry_capability_commitment_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *capability_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_capability_commitment_entry(
        entry->capability_commitments,
        entry->capability_commitment_count,
        capability_id);
}

const hala_text_promotion_milestone *
hala_text_foundation_workspace_entry_promotion_milestone_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *milestone_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_promotion_milestone_entry(entry->promotion_milestones,
                                                     entry->promotion_milestone_count,
                                                     milestone_id);
}

const hala_text_dependency_alignment *
hala_text_foundation_workspace_entry_dependency_alignment_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *relation_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_dependency_alignment_entry(entry->dependency_alignments,
                                                      entry->dependency_alignment_count,
                                                      relation_id);
}

const hala_text_documentation_asset *
hala_text_foundation_workspace_entry_documentation_asset_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *document_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_documentation_asset_entry(entry->documentation_assets,
                                                     entry->documentation_asset_count,
                                                     document_id);
}

const hala_text_external_bridge_plan *
hala_text_foundation_workspace_entry_external_bridge_plan_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *bridge_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_external_bridge_plan_entry(entry->external_bridge_plans,
                                                      entry->external_bridge_plan_count,
                                                      bridge_id);
}

const hala_text_formal_asset_return_path *
hala_text_foundation_workspace_entry_formal_asset_return_path_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *asset_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_formal_asset_return_path_entry(entry->formal_asset_return_paths,
                                                          entry->formal_asset_return_path_count,
                                                          asset_id);
}

const hala_text_stage_checklist_item *
hala_text_foundation_workspace_entry_stage_checklist_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *checklist_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_stage_checklist_item_entry(entry->stage_checklist,
                                                      entry->stage_checklist_count,
                                                      checklist_id);
}

const hala_text_lexical_trace_sample_entry *
hala_text_foundation_workspace_entry_lexical_trace_sample_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *trace_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_lexical_trace_sample_entry(entry->lexical_trace_samples,
                                                      entry->lexical_trace_sample_count,
                                                      trace_id);
}

const hala_text_acceptance_evaluation *
hala_text_foundation_workspace_entry_acceptance_case_report_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *case_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_acceptance_case_report(entry->acceptance_case_reports,
                                                  entry->acceptance_case_report_count,
                                                  case_id);
}

const hala_text_acceptance_gate_report *
hala_text_foundation_workspace_entry_acceptance_gate_report_find(
    const hala_text_foundation_workspace_entry *entry,
    const char *gate_id) {
    if (entry == NULL) {
        return NULL;
    }
    return hala_text__find_acceptance_gate_report(entry->acceptance_gate_reports,
                                                  entry->acceptance_gate_report_count,
                                                  gate_id);
}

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
                                  size_t max_diagnostics) {
    if (diagnostic_count != NULL) {
        *diagnostic_count = 0U;
    }
    if (entry == NULL || buffer == NULL || out_metadata == NULL || out_probe == NULL ||
        out_report == NULL || out_utf8 == NULL || out_evaluation == NULL) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RUN_ACCEPTANCE_ARGUMENT",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance execution requires entry, reusable buffer, intake outputs, and evaluation",
                             "case_id",
                             entry != NULL ? entry->case_id : "");
        return 0;
    }
    if (!hala_text_scan_document_file(entry->asset_path,
                                      entry->case_id,
                                      buffer,
                                      out_metadata,
                                      out_probe,
                                      out_report,
                                      out_utf8,
                                      out_capacity,
                                      diagnostics,
                                      diagnostic_count,
                                      max_diagnostics)) {
        return 0;
    }
    if (!hala_text_evaluate_acceptance_case(entry,
                                            out_metadata,
                                            out_probe,
                                            out_report,
                                            out_utf8,
                                            out_evaluation)) {
        hala_text__push_diag(diagnostics,
                             diagnostic_count,
                             max_diagnostics,
                             "HALA_TEXT_RUN_ACCEPTANCE_FAILED",
                             HALA_TEXT_SEVERITY_ERROR,
                             "Acceptance case evaluation could not be completed",
                             "case_id",
                             entry->case_id);
        return 0;
    }
    hala_text__append_diags(diagnostics,
                            diagnostic_count,
                            max_diagnostics,
                            out_evaluation->diagnostics,
                            out_evaluation->diagnostics_count);
    return 1;
}

int hala_text_rule_lexical_trace_utf8(const char *utf8_text,
                                      const char *document_id,
                                      hala_text_lexical_token *tokens,
                                      size_t *token_count,
                                      size_t max_tokens,
                                      hala_text_lexical_trace *out_trace) {
    const unsigned char *bytes;
    size_t input_length = 0U;
    size_t index = 0U;
    size_t ordinal = 0U;
    size_t line = 1U;
    size_t column = 1U;
    int overflow_recorded = 0;

    if (token_count != NULL) {
        *token_count = 0U;
    }
    if (utf8_text == NULL || out_trace == NULL) {
        return 0;
    }

    hala_text_init_lexical_trace(out_trace);
    hala_text__copy_string(out_trace->document_id,
                           sizeof(out_trace->document_id),
                           (document_id != NULL && document_id[0] != '\0') ? document_id : "text_document");
    (void) snprintf(out_trace->trace_id,
                    sizeof(out_trace->trace_id),
                    "%s.lexical_trace",
                    out_trace->document_id);

    bytes = (const unsigned char *) utf8_text;
    input_length = strlen(utf8_text);

    while (index < input_length) {
        hala_text_lexical_token_kind kind = HALA_TEXT_LEXICAL_TOKEN_UNKNOWN;
        const char *rule_id = "unknown";
        size_t start = index;
        size_t start_line = line;
        size_t start_column = column;
        size_t span = 1U;
        unsigned char byte = bytes[index];

        if (byte == '\n') {
            kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR;
            rule_id = "separator.newline";
            index += 1U;
            line += 1U;
            column = 1U;
            out_trace->separator_count += 1U;
        } else if (byte == ' ' || byte == '\t' || byte == '\v' || byte == '\f') {
            kind = HALA_TEXT_LEXICAL_TOKEN_SEPARATOR;
            rule_id = "separator.space";
            while (index < input_length) {
                byte = bytes[index];
                if (!(byte == ' ' || byte == '\t' || byte == '\v' || byte == '\f')) {
                    break;
                }
                index += 1U;
                column += 1U;
            }
            out_trace->separator_count += 1U;
        } else if (isdigit(byte)) {
            int saw_dot = 0;
            kind = HALA_TEXT_LEXICAL_TOKEN_NUMBER;
            rule_id = "number.ascii";
            while (index < input_length) {
                byte = bytes[index];
                if (isdigit(byte)) {
                    index += 1U;
                    column += 1U;
                    continue;
                }
                if (!saw_dot &&
                    byte == '.' &&
                    index + 1U < input_length &&
                    isdigit(bytes[index + 1U])) {
                    saw_dot = 1;
                    index += 1U;
                    column += 1U;
                    continue;
                }
                break;
            }
            out_trace->number_count += 1U;
        } else if (hala_text__is_ascii_word(byte) || (byte & 0x80U) != 0U) {
            kind = HALA_TEXT_LEXICAL_TOKEN_WORD;
            rule_id = (byte & 0x80U) != 0U ? "word.utf8" : "word.ascii";
            while (index < input_length) {
                byte = bytes[index];
                if ((byte & 0x80U) != 0U) {
                    span = hala_text__utf8_codepoint_span(bytes + index,
                                                         input_length - index);
                    if (span == 1U) {
                        hala_text__record_lexical_diag(out_trace,
                                                       "HALA_TEXT_LEXICAL_INVALID_UTF8",
                                                       HALA_TEXT_SEVERITY_WARNING,
                                                       "Rule lexical chain observed a non-stable UTF-8 unit",
                                                       "document_id",
                                                       out_trace->document_id);
                        if (index == start) {
                            kind = HALA_TEXT_LEXICAL_TOKEN_SYMBOL;
                            rule_id = "symbol.invalid_utf8";
                            index += 1U;
                            column += 1U;
                        }
                        break;
                    }
                    index += span;
                    column += 1U;
                    continue;
                }
                if (!hala_text__is_ascii_word_continuation(byte)) {
                    break;
                }
                index += 1U;
                column += 1U;
            }
            if (kind == HALA_TEXT_LEXICAL_TOKEN_WORD) {
                out_trace->word_count += 1U;
            } else {
                out_trace->symbol_count += 1U;
            }
        } else if (hala_text__is_ascii_punctuation(byte)) {
            kind = HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION;
            rule_id = "punct.ascii";
            index += 1U;
            column += 1U;
            out_trace->punctuation_count += 1U;
        } else {
            kind = HALA_TEXT_LEXICAL_TOKEN_SYMBOL;
            rule_id = (byte & 0x80U) != 0U ? "symbol.utf8" : "symbol.ascii";
            span = ((byte & 0x80U) != 0U)
                       ? hala_text__utf8_codepoint_span(bytes + index, input_length - index)
                       : 1U;
            if ((byte & 0x80U) != 0U && span == 1U) {
                rule_id = "symbol.invalid_utf8";
                hala_text__record_lexical_diag(out_trace,
                                               "HALA_TEXT_LEXICAL_INVALID_UTF8",
                                               HALA_TEXT_SEVERITY_WARNING,
                                               "Rule lexical chain observed a non-stable UTF-8 unit",
                                               "document_id",
                                               out_trace->document_id);
            }
            index += span;
            column += 1U;
            out_trace->symbol_count += 1U;
        }

        span = index - start;
        if (span > out_trace->max_token_bytes) {
            out_trace->max_token_bytes = span;
        }
        hala_text__record_lexical_rule(out_trace, rule_id);

        if (tokens != NULL && ordinal < max_tokens) {
            hala_text_lexical_token *token = &tokens[ordinal];
            memset(token, 0, sizeof(*token));
            token->ordinal = (uint32_t) ordinal;
            token->kind = kind;
            token->byte_offset = (uint64_t) start;
            token->byte_length = (uint64_t) span;
            token->line = (uint64_t) start_line;
            token->column = (uint64_t) start_column;
            hala_text__copy_string(token->rule_id, sizeof(token->rule_id), rule_id);
            hala_text__copy_surface_bytes(token->surface,
                                          sizeof(token->surface),
                                          bytes + start,
                                          span);
        } else if (tokens != NULL && !overflow_recorded) {
            overflow_recorded = 1;
            hala_text__record_lexical_diag(out_trace,
                                           "HALA_TEXT_LEXICAL_TOKEN_CAPACITY",
                                           HALA_TEXT_SEVERITY_WARNING,
                                           "Rule lexical chain filled the caller token buffer before the trace ended",
                                           "document_id",
                                           out_trace->document_id);
        }
        ordinal += 1U;
    }

    out_trace->token_count = ordinal;
    out_trace->line_count = input_length == 0U ? 0U : line;
    if (token_count != NULL) {
        *token_count = ordinal;
    }

    hala_text__record_lexical_diag(out_trace,
                                   "HALA_TEXT_LEXICAL_TRACE_READY",
                                   HALA_TEXT_SEVERITY_INFO,
                                   "Rule lexical trace is ready for internal validation and benchmark comparison",
                                   "document_id",
                                   out_trace->document_id);
    return 1;
}

int hala_text_subword_tokenize_utf8(const char *utf8_text,
                                    const char *document_id,
                                    hala_text_subword_piece *pieces,
                                    size_t *piece_count,
                                    size_t max_pieces,
                                    hala_text_subword_tokenization *out_tokenization) {
    hala_text__subword_vocabulary vocab;
    hala_text_lexical_trace lexical_trace;
    hala_text_lexical_token *lexical_tokens = NULL;
    size_t lexical_token_count = 0U;
    size_t piece_ordinal = 0U;
    size_t index = 0U;
    int overflow_recorded = 0;

    if (piece_count != NULL) {
        *piece_count = 0U;
    }
    if (utf8_text == NULL || out_tokenization == NULL) {
        return 0;
    }

    hala_text_init_subword_tokenization(out_tokenization);
    hala_text__copy_string(out_tokenization->document_id,
                           sizeof(out_tokenization->document_id),
                           (document_id != NULL && document_id[0] != '\0') ? document_id : "text_document");
    (void) snprintf(out_tokenization->benchmark_id,
                    sizeof(out_tokenization->benchmark_id),
                    "%s.subword_benchmark",
                    out_tokenization->document_id);

    if (!hala_text_rule_lexical_trace_utf8(utf8_text,
                                           out_tokenization->document_id,
                                           NULL,
                                           &lexical_token_count,
                                           0U,
                                           &lexical_trace)) {
        hala_text__record_subword_diag(out_tokenization,
                                       "HALA_TEXT_SUBWORD_LEXICAL_TRACE_FAILED",
                                       HALA_TEXT_SEVERITY_ERROR,
                                       "Subword benchmarking requires a stable lexical trace",
                                       "document_id",
                                       out_tokenization->document_id);
        return 0;
    }
    out_tokenization->lexical_token_count = lexical_trace.token_count;

    if (lexical_token_count > 0U) {
        if (lexical_token_count > SIZE_MAX / sizeof(*lexical_tokens)) {
            hala_text__record_subword_diag(out_tokenization,
                                           "HALA_TEXT_SUBWORD_LEXICAL_CAPACITY",
                                           HALA_TEXT_SEVERITY_ERROR,
                                           "Lexical token inventory exceeds addressable memory",
                                           "document_id",
                                           out_tokenization->document_id);
            return 0;
        }
        lexical_tokens = (hala_text_lexical_token *) hala_calloc(lexical_token_count, sizeof(*lexical_tokens));
        if (lexical_tokens == NULL) {
            hala_text__record_subword_diag(out_tokenization,
                                           "HALA_TEXT_SUBWORD_OOM",
                                           HALA_TEXT_SEVERITY_ERROR,
                                           "Subword benchmarking could not allocate lexical token storage",
                                           "document_id",
                                           out_tokenization->document_id);
            return 0;
        }
        if (!hala_text_rule_lexical_trace_utf8(utf8_text,
                                               out_tokenization->document_id,
                                               lexical_tokens,
                                               &lexical_token_count,
                                               lexical_token_count,
                                               &lexical_trace)) {
            hala_free(lexical_tokens);
            hala_text__record_subword_diag(out_tokenization,
                                           "HALA_TEXT_SUBWORD_LEXICAL_TRACE_FAILED",
                                           HALA_TEXT_SEVERITY_ERROR,
                                           "Subword benchmarking could not populate lexical tokens",
                                           "document_id",
                                           out_tokenization->document_id);
            return 0;
        }
        out_tokenization->lexical_token_count = lexical_trace.token_count;
    }

    hala_text__build_subword_vocabulary(&vocab);
    out_tokenization->vocabulary_size = vocab.count;

    for (index = 0U; index < lexical_token_count; ++index) {
        const hala_text_lexical_token *token = &lexical_tokens[index];
        size_t local_piece_count = 0U;
        int used_fallback = 0;

        if (token->kind != HALA_TEXT_LEXICAL_TOKEN_WORD &&
            token->kind != HALA_TEXT_LEXICAL_TOKEN_NUMBER) {
            continue;
        }

        out_tokenization->eligible_token_count += 1U;
        if (token->kind == HALA_TEXT_LEXICAL_TOKEN_NUMBER) {
            hala_text__subword_emit_piece(pieces,
                                          max_pieces,
                                          &piece_ordinal,
                                          &overflow_recorded,
                                          token->ordinal,
                                          HALA_TEXT_SUBWORD_PIECE_NUMBER,
                                          "subword.number",
                                          token->surface,
                                          0U,
                                          strlen(token->surface),
                                          token->byte_offset,
                                          out_tokenization);
            local_piece_count = 1U;
        } else if (hala_text__surface_has_non_ascii(token->surface)) {
            used_fallback = 1;
            local_piece_count = hala_text__subword_emit_fallback_utf8(token,
                                                                      pieces,
                                                                      max_pieces,
                                                                      &piece_ordinal,
                                                                      &overflow_recorded,
                                                                      out_tokenization);
        } else {
            local_piece_count = hala_text__subword_emit_ascii_segments(&vocab,
                                                                       token,
                                                                       pieces,
                                                                       max_pieces,
                                                                       &piece_ordinal,
                                                                       &overflow_recorded,
                                                                       out_tokenization,
                                                                       &used_fallback);
        }

        if (local_piece_count == 1U && !used_fallback) {
            out_tokenization->whole_token_count += 1U;
        } else if (local_piece_count > 1U) {
            out_tokenization->split_token_count += 1U;
        }
        if (used_fallback) {
            out_tokenization->fallback_token_count += 1U;
        }
    }

    out_tokenization->subword_count = piece_ordinal;
    if (out_tokenization->eligible_token_count > 0U) {
        out_tokenization->mean_subwords_per_token =
            (double) out_tokenization->subword_count /
            (double) out_tokenization->eligible_token_count;
        out_tokenization->coverage_ratio =
            (double) (out_tokenization->eligible_token_count - out_tokenization->fallback_token_count) /
            (double) out_tokenization->eligible_token_count;
    } else {
        hala_text__record_subword_diag(out_tokenization,
                                       "HALA_TEXT_SUBWORD_NO_ELIGIBLE_TOKENS",
                                       HALA_TEXT_SEVERITY_WARNING,
                                       "Subword benchmark found no lexical word or number tokens",
                                       "document_id",
                                       out_tokenization->document_id);
    }

    if (out_tokenization->fallback_token_count > 0U) {
        hala_text__record_subword_diag(out_tokenization,
                                       "HALA_TEXT_SUBWORD_FALLBACK_USED",
                                       HALA_TEXT_SEVERITY_WARNING,
                                       "Subword benchmark used codepoint fallback for uncovered lexical tokens",
                                       "document_id",
                                       out_tokenization->document_id);
    }
    hala_text__record_subword_diag(out_tokenization,
                                   "HALA_TEXT_SUBWORD_READY",
                                   HALA_TEXT_SEVERITY_INFO,
                                   "Subword tokenization benchmark is ready for promotion review",
                                   "document_id",
                                   out_tokenization->document_id);

    if (piece_count != NULL) {
        *piece_count = piece_ordinal;
    }
    hala_free(lexical_tokens);
    return 1;
}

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
                                    hala_text_bm25_alignment *out_alignment) {
    hala_text__bm25_document_state *document_states = NULL;
    hala_text__bm25_term_state *term_states = NULL;
    hala_text__bm25_posting_state *posting_states = NULL;
    char (*query_terms_local)[HALA_TEXT_MAX_LABEL] = NULL;
    size_t internal_term_count = 0U;
    size_t internal_posting_count = 0U;
    size_t internal_query_term_count = 0U;
    size_t document_index = 0U;
    size_t matched_hit_count = 0U;
    int mixed_lane_recorded = 0;
    int term_capacity_recorded = 0;
    int posting_capacity_recorded = 0;
    int hit_capacity_recorded = 0;
    int result = 0;

    if (term_count != NULL) {
        *term_count = 0U;
    }
    if (posting_count != NULL) {
        *posting_count = 0U;
    }
    if (hit_count != NULL) {
        *hit_count = 0U;
    }
    if (out_alignment == NULL) {
        return 0;
    }

    hala_text_init_bm25_alignment(out_alignment);

    if (documents == NULL || document_count == 0U || query_utf8 == NULL) {
        hala_text__record_bm25_diag(out_alignment,
                                    "HALA_TEXT_BM25_ARGUMENT",
                                    HALA_TEXT_SEVERITY_ERROR,
                                    "BM25 alignment requires document inputs, a non-empty collection, and a UTF-8 query",
                                    "alignment_id",
                                    out_alignment->alignment_id);
        goto cleanup;
    }
    if (document_count > SIZE_MAX / sizeof(*document_states)) {
        hala_text__record_bm25_diag(out_alignment,
                                    "HALA_TEXT_BM25_COLLECTION_CAPACITY",
                                    HALA_TEXT_SEVERITY_ERROR,
                                    "Document collection exceeds addressable BM25 state capacity",
                                    "alignment_id",
                                    out_alignment->alignment_id);
        goto cleanup;
    }

    document_states = (hala_text__bm25_document_state *) hala_calloc(document_count, sizeof(*document_states));
    if (document_states == NULL) {
        hala_text__record_bm25_diag(out_alignment,
                                    "HALA_TEXT_BM25_OOM",
                                    HALA_TEXT_SEVERITY_ERROR,
                                    "BM25 alignment could not allocate document state storage",
                                    "alignment_id",
                                    out_alignment->alignment_id);
        goto cleanup;
    }

    out_alignment->document_count = document_count;
    hala_text__record_bm25_rule(out_alignment, "bm25.index");

    for (document_index = 0U; document_index < document_count; ++document_index) {
        const hala_text_retrieval_document_input *document = &documents[document_index];
        hala_text_lexical_trace lexical_trace;
        hala_text_lexical_token *lexical_tokens = NULL;
        hala_text__bm25_local_term_count *local_terms = NULL;
        size_t lexical_token_count = 0U;
        size_t local_term_count = 0U;
        size_t token_index = 0U;
        const char *workflow_lane = NULL;

        if (document->utf8_text == NULL) {
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_DOCUMENT_TEXT_MISSING",
                                        HALA_TEXT_SEVERITY_ERROR,
                                        "BM25 alignment requires UTF-8 text for every indexed document",
                                        "document_id",
                                        document->document_id != NULL ? document->document_id : "");
            hala_free(local_terms);
            hala_free(lexical_tokens);
            goto cleanup;
        }

        if (document->document_id != NULL && document->document_id[0] != '\0') {
            hala_text__copy_string(document_states[document_index].document_id,
                                   sizeof(document_states[document_index].document_id),
                                   document->document_id);
        } else {
            (void) snprintf(document_states[document_index].document_id,
                            sizeof(document_states[document_index].document_id),
                            "document_%u",
                            (unsigned) (document_index + 1U));
        }
        hala_text__copy_string(document_states[document_index].asset_path,
                               sizeof(document_states[document_index].asset_path),
                               document->asset_path);
        workflow_lane = (document->workflow_lane != NULL && document->workflow_lane[0] != '\0')
                            ? document->workflow_lane
                            : out_alignment->workflow_lane;
        hala_text__copy_string(document_states[document_index].workflow_lane,
                               sizeof(document_states[document_index].workflow_lane),
                               workflow_lane);
        hala_text__append_csv_value_unique(out_alignment->indexed_document_ids,
                                           sizeof(out_alignment->indexed_document_ids),
                                           document_states[document_index].document_id);
        if (document_index == 0U) {
            hala_text__copy_string(out_alignment->workflow_lane,
                                   sizeof(out_alignment->workflow_lane),
                                   workflow_lane);
        } else if (!mixed_lane_recorded &&
                   strcmp(out_alignment->workflow_lane, workflow_lane) != 0) {
            mixed_lane_recorded = 1;
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_MIXED_WORKFLOW_LANES",
                                        HALA_TEXT_SEVERITY_WARNING,
                                        "BM25 alignment is indexing documents from multiple workflow lanes",
                                        "document_id",
                                        document_states[document_index].document_id);
        }

        if (!hala_text_rule_lexical_trace_utf8(document->utf8_text,
                                               document_states[document_index].document_id,
                                               NULL,
                                               &lexical_token_count,
                                               0U,
                                               &lexical_trace)) {
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_LEXICAL_TRACE_FAILED",
                                        HALA_TEXT_SEVERITY_ERROR,
                                        "BM25 alignment requires a stable lexical trace for every indexed document",
                                        "document_id",
                                        document_states[document_index].document_id);
            hala_free(local_terms);
            hala_free(lexical_tokens);
            goto cleanup;
        }
        hala_text__append_csv_list_unique(out_alignment->rules_seen,
                                          sizeof(out_alignment->rules_seen),
                                          lexical_trace.rules_seen);

        if (lexical_token_count > 0U) {
            if (lexical_token_count > SIZE_MAX / sizeof(*lexical_tokens)) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_TOKEN_CAPACITY",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "Lexical token inventory exceeds addressable BM25 buffer capacity",
                                            "document_id",
                                            document_states[document_index].document_id);
                hala_free(local_terms);
                goto cleanup;
            }
            lexical_tokens = (hala_text_lexical_token *) hala_calloc(lexical_token_count, sizeof(*lexical_tokens));
            if (lexical_tokens == NULL) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_OOM",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "BM25 alignment could not allocate lexical token storage",
                                            "document_id",
                                            document_states[document_index].document_id);
                hala_free(local_terms);
                goto cleanup;
            }
            if (!hala_text_rule_lexical_trace_utf8(document->utf8_text,
                                                   document_states[document_index].document_id,
                                                   lexical_tokens,
                                                   &lexical_token_count,
                                                   lexical_token_count,
                                                   &lexical_trace)) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_LEXICAL_TRACE_FAILED",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "BM25 alignment could not populate lexical tokens for an indexed document",
                                            "document_id",
                                            document_states[document_index].document_id);
                hala_free(local_terms);
                hala_free(lexical_tokens);
                goto cleanup;
            }
            hala_text__append_csv_list_unique(out_alignment->rules_seen,
                                              sizeof(out_alignment->rules_seen),
                                              lexical_trace.rules_seen);
        }

        for (token_index = 0U; token_index < lexical_token_count; ++token_index) {
            const hala_text_lexical_token *token = &lexical_tokens[token_index];
            char normalized_term[HALA_TEXT_MAX_LABEL];
            size_t term_index;

            if (token->kind != HALA_TEXT_LEXICAL_TOKEN_WORD &&
                token->kind != HALA_TEXT_LEXICAL_TOKEN_NUMBER) {
                continue;
            }
            if (hala_text__normalize_bm25_surface(token->surface,
                                                  normalized_term,
                                                  sizeof(normalized_term)) == 0U) {
                continue;
            }
            if (!hala_text__bm25_ensure_term(&term_states,
                                             &internal_term_count,
                                             normalized_term,
                                             &term_index)) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_OOM",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "BM25 alignment could not grow the inverted-index vocabulary",
                                            "document_id",
                                            document_states[document_index].document_id);
                hala_free(local_terms);
                hala_free(lexical_tokens);
                goto cleanup;
            }
            term_states[term_index].collection_frequency += 1U;
            if (!hala_text__bm25_record_local_term(&local_terms, &local_term_count, term_index)) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_OOM",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "BM25 alignment could not record document-local term frequencies",
                                            "document_id",
                                            document_states[document_index].document_id);
                hala_free(local_terms);
                hala_free(lexical_tokens);
                goto cleanup;
            }
            document_states[document_index].document_length += 1U;
        }

        document_states[document_index].unique_term_count = local_term_count;
        out_alignment->indexed_token_count += document_states[document_index].document_length;
        if (document_states[document_index].document_length == 0U) {
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_EMPTY_DOCUMENT",
                                        HALA_TEXT_SEVERITY_WARNING,
                                        "Indexed document produced no lexical word or number tokens for BM25",
                                        "document_id",
                                        document_states[document_index].document_id);
        }

        for (token_index = 0U; token_index < local_term_count; ++token_index) {
            size_t term_index = local_terms[token_index].term_index;

            term_states[term_index].document_frequency += 1U;
            if (!hala_text__bm25_push_posting(&posting_states,
                                              &internal_posting_count,
                                              term_index,
                                              document_index,
                                              local_terms[token_index].term_frequency)) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_OOM",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "BM25 alignment could not grow the posting inventory",
                                            "document_id",
                                            document_states[document_index].document_id);
                hala_free(local_terms);
                hala_free(lexical_tokens);
                goto cleanup;
            }
        }

        hala_free(local_terms);
        hala_free(lexical_tokens);
    }

    out_alignment->vocabulary_size = internal_term_count;
    out_alignment->posting_count = internal_posting_count;
    if (document_count > 0U) {
        out_alignment->average_document_length =
            (double) out_alignment->indexed_token_count / (double) document_count;
    }
    if (out_alignment->average_document_length <= 0.0) {
        out_alignment->average_document_length = 1.0;
    }

    for (document_index = 0U; document_index < internal_term_count; ++document_index) {
        double document_frequency = (double) term_states[document_index].document_frequency;

        if (document_frequency <= 0.0) {
            continue;
        }
        term_states[document_index].inverse_document_frequency =
            log(1.0 + (((double) document_count - document_frequency + 0.5) /
                       (document_frequency + 0.5)));
    }
    if (internal_term_count > 0U) {
        hala_text__record_bm25_rule(out_alignment, "bm25.idf");
    }

    {
        hala_text_lexical_trace lexical_trace;
        hala_text_lexical_token *query_tokens = NULL;
        size_t lexical_token_count = 0U;
        size_t token_index = 0U;

        if (!hala_text_rule_lexical_trace_utf8(query_utf8,
                                               out_alignment->query_id,
                                               NULL,
                                               &lexical_token_count,
                                               0U,
                                               &lexical_trace)) {
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_QUERY_TRACE_FAILED",
                                        HALA_TEXT_SEVERITY_ERROR,
                                        "BM25 alignment requires a stable lexical trace for the query",
                                        "query_id",
                                        out_alignment->query_id);
            goto cleanup;
        }
        hala_text__append_csv_list_unique(out_alignment->rules_seen,
                                          sizeof(out_alignment->rules_seen),
                                          lexical_trace.rules_seen);

        if (lexical_token_count > 0U) {
            if (lexical_token_count > SIZE_MAX / sizeof(*query_tokens)) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_QUERY_CAPACITY",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "Query lexical token inventory exceeds addressable capacity",
                                            "query_id",
                                            out_alignment->query_id);
                goto cleanup;
            }
            query_tokens = (hala_text_lexical_token *) hala_calloc(lexical_token_count, sizeof(*query_tokens));
            if (query_tokens == NULL) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_OOM",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "BM25 alignment could not allocate query lexical tokens",
                                            "query_id",
                                            out_alignment->query_id);
                goto cleanup;
            }
            if (!hala_text_rule_lexical_trace_utf8(query_utf8,
                                                   out_alignment->query_id,
                                                   query_tokens,
                                                   &lexical_token_count,
                                                   lexical_token_count,
                                                   &lexical_trace)) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_QUERY_TRACE_FAILED",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "BM25 alignment could not populate query lexical tokens",
                                            "query_id",
                                            out_alignment->query_id);
                hala_free(query_tokens);
                goto cleanup;
            }
            hala_text__append_csv_list_unique(out_alignment->rules_seen,
                                              sizeof(out_alignment->rules_seen),
                                              lexical_trace.rules_seen);
        }

        for (token_index = 0U; token_index < lexical_token_count; ++token_index) {
            const hala_text_lexical_token *token = &query_tokens[token_index];
            char normalized_term[HALA_TEXT_MAX_LABEL];

            if (token->kind != HALA_TEXT_LEXICAL_TOKEN_WORD &&
                token->kind != HALA_TEXT_LEXICAL_TOKEN_NUMBER) {
                continue;
            }
            if (hala_text__normalize_bm25_surface(token->surface,
                                                  normalized_term,
                                                  sizeof(normalized_term)) == 0U) {
                continue;
            }
            if (!hala_text__bm25_add_query_term(&query_terms_local,
                                                &internal_query_term_count,
                                                normalized_term)) {
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_OOM",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "BM25 alignment could not grow the normalized query term set",
                                            "query_id",
                                            out_alignment->query_id);
                hala_free(query_tokens);
                goto cleanup;
            }
            hala_text__append_csv_value_unique(out_alignment->query_terms,
                                               sizeof(out_alignment->query_terms),
                                               normalized_term);
        }
        hala_free(query_tokens);
    }

    out_alignment->query_term_count = internal_query_term_count;
    if (internal_query_term_count == 0U) {
        hala_text__record_bm25_diag(out_alignment,
                                    "HALA_TEXT_BM25_QUERY_EMPTY",
                                    HALA_TEXT_SEVERITY_ERROR,
                                    "BM25 alignment query produced no lexical word or number terms",
                                    "query_id",
                                    out_alignment->query_id);
        goto cleanup;
    }

    hala_text__record_bm25_rule(out_alignment, "bm25.query");
    for (document_index = 0U; document_index < internal_query_term_count; ++document_index) {
        size_t term_index = hala_text__bm25_find_term(term_states,
                                                      internal_term_count,
                                                      query_terms_local[document_index]);
        size_t posting_index = 0U;

        if (term_index == SIZE_MAX) {
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_QUERY_OOV",
                                        HALA_TEXT_SEVERITY_WARNING,
                                        "BM25 alignment query term is not present in the indexed collection",
                                        "term",
                                        query_terms_local[document_index]);
            continue;
        }

        for (posting_index = 0U; posting_index < internal_posting_count; ++posting_index) {
            const hala_text__bm25_posting_state *posting = &posting_states[posting_index];
            hala_text__bm25_document_state *document = NULL;
            double document_length;
            double numerator;
            double denominator;

            if (posting->term_index != term_index) {
                continue;
            }
            document = &document_states[posting->document_index];
            document_length = (double) document->document_length;
            numerator = (double) posting->term_frequency * (out_alignment->bm25_k1 + 1.0);
            denominator = (double) posting->term_frequency +
                          out_alignment->bm25_k1 *
                              (1.0 - out_alignment->bm25_b +
                               out_alignment->bm25_b *
                                   (document_length / out_alignment->average_document_length));
            if (denominator <= 0.0) {
                continue;
            }
            document->score += term_states[term_index].inverse_document_frequency *
                               (numerator / denominator);
            document->matched_query_term_count += 1U;
        }
    }

    hala_text__record_bm25_rule(out_alignment, "bm25.score");

    for (document_index = 0U; document_index < document_count; ++document_index) {
        if (document_states[document_index].score > 0.0) {
            matched_hit_count += 1U;
        }
    }
    out_alignment->matched_document_count = matched_hit_count;

    if (terms != NULL) {
        size_t copy_count = internal_term_count < max_terms ? internal_term_count : max_terms;

        for (document_index = 0U; document_index < copy_count; ++document_index) {
            memset(&terms[document_index], 0, sizeof(terms[document_index]));
            terms[document_index].ordinal = (uint32_t) document_index;
            hala_text__copy_string(terms[document_index].term,
                                   sizeof(terms[document_index].term),
                                   term_states[document_index].term);
            terms[document_index].document_frequency = term_states[document_index].document_frequency;
            terms[document_index].collection_frequency = term_states[document_index].collection_frequency;
            terms[document_index].inverse_document_frequency =
                term_states[document_index].inverse_document_frequency;
        }
        if (copy_count < internal_term_count && !term_capacity_recorded) {
            term_capacity_recorded = 1;
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_TERM_CAPACITY",
                                        HALA_TEXT_SEVERITY_WARNING,
                                        "Caller term buffer is smaller than the full inverted-index vocabulary",
                                        "alignment_id",
                                        out_alignment->alignment_id);
        }
    }
    if (term_count != NULL) {
        *term_count = internal_term_count;
    }

    if (postings != NULL) {
        size_t copy_count = internal_posting_count < max_postings ? internal_posting_count : max_postings;

        for (document_index = 0U; document_index < copy_count; ++document_index) {
            const hala_text__bm25_posting_state *posting = &posting_states[document_index];

            memset(&postings[document_index], 0, sizeof(postings[document_index]));
            postings[document_index].ordinal = (uint32_t) document_index;
            postings[document_index].term_ordinal = (uint32_t) posting->term_index;
            postings[document_index].document_ordinal = (uint32_t) posting->document_index;
            hala_text__copy_string(postings[document_index].term,
                                   sizeof(postings[document_index].term),
                                   term_states[posting->term_index].term);
            hala_text__copy_string(postings[document_index].document_id,
                                   sizeof(postings[document_index].document_id),
                                   document_states[posting->document_index].document_id);
            postings[document_index].term_frequency = posting->term_frequency;
        }
        if (copy_count < internal_posting_count && !posting_capacity_recorded) {
            posting_capacity_recorded = 1;
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_POSTING_CAPACITY",
                                        HALA_TEXT_SEVERITY_WARNING,
                                        "Caller posting buffer is smaller than the full inverted-index posting inventory",
                                        "alignment_id",
                                        out_alignment->alignment_id);
        }
    }
    if (posting_count != NULL) {
        *posting_count = internal_posting_count;
    }

    if (matched_hit_count > 0U) {
        hala_text_bm25_hit *sorted_hits = NULL;
        size_t hit_index = 0U;

        if (matched_hit_count > SIZE_MAX / sizeof(*sorted_hits)) {
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_HIT_CAPACITY",
                                        HALA_TEXT_SEVERITY_ERROR,
                                        "Matched hit inventory exceeds addressable capacity",
                                        "alignment_id",
                                        out_alignment->alignment_id);
            goto cleanup;
        }
        sorted_hits = (hala_text_bm25_hit *) hala_calloc(matched_hit_count, sizeof(*sorted_hits));
        if (sorted_hits == NULL) {
            hala_text__record_bm25_diag(out_alignment,
                                        "HALA_TEXT_BM25_OOM",
                                        HALA_TEXT_SEVERITY_ERROR,
                                        "BM25 alignment could not allocate ranked hit storage",
                                        "alignment_id",
                                        out_alignment->alignment_id);
            goto cleanup;
        }

        for (document_index = 0U; document_index < document_count; ++document_index) {
            if (document_states[document_index].score <= 0.0) {
                continue;
            }
            sorted_hits[hit_index].ordinal = (uint32_t) hit_index;
            sorted_hits[hit_index].document_ordinal = (uint32_t) document_index;
            hala_text__copy_string(sorted_hits[hit_index].document_id,
                                   sizeof(sorted_hits[hit_index].document_id),
                                   document_states[document_index].document_id);
            hala_text__copy_string(sorted_hits[hit_index].asset_path,
                                   sizeof(sorted_hits[hit_index].asset_path),
                                   document_states[document_index].asset_path);
            hala_text__copy_string(sorted_hits[hit_index].workflow_lane,
                                   sizeof(sorted_hits[hit_index].workflow_lane),
                                   document_states[document_index].workflow_lane);
            sorted_hits[hit_index].document_length = document_states[document_index].document_length;
            sorted_hits[hit_index].matched_query_term_count =
                document_states[document_index].matched_query_term_count;
            sorted_hits[hit_index].score = document_states[document_index].score;
            hit_index += 1U;
        }

        qsort(sorted_hits,
              matched_hit_count,
              sizeof(*sorted_hits),
              hala_text__bm25_hit_compare_desc);

        out_alignment->best_score = sorted_hits[0].score;
        if (hits != NULL) {
            size_t copy_count = matched_hit_count < max_hits ? matched_hit_count : max_hits;

            for (document_index = 0U; document_index < copy_count; ++document_index) {
                hits[document_index] = sorted_hits[document_index];
                hits[document_index].ordinal = (uint32_t) document_index;
            }
            if (copy_count < matched_hit_count && !hit_capacity_recorded) {
                hit_capacity_recorded = 1;
                hala_text__record_bm25_diag(out_alignment,
                                            "HALA_TEXT_BM25_HIT_CAPACITY",
                                            HALA_TEXT_SEVERITY_WARNING,
                                            "Caller hit buffer is smaller than the full ranked hit list",
                                            "alignment_id",
                                            out_alignment->alignment_id);
            }
        }
        if (hit_count != NULL) {
            *hit_count = matched_hit_count;
        }
        hala_free(sorted_hits);
    } else {
        hala_text__record_bm25_diag(out_alignment,
                                    "HALA_TEXT_BM25_NO_MATCHES",
                                    HALA_TEXT_SEVERITY_WARNING,
                                    "BM25 alignment query did not match any indexed documents",
                                    "query_id",
                                    out_alignment->query_id);
    }

    hala_text__record_bm25_diag(out_alignment,
                                "HALA_TEXT_BM25_READY",
                                HALA_TEXT_SEVERITY_INFO,
                                "Inverted index and BM25 alignment are ready for cross-module coordination review",
                                "alignment_id",
                                out_alignment->alignment_id);
    result = 1;

cleanup:
    hala_free(query_terms_local);
    hala_free(posting_states);
    hala_free(term_states);
    hala_free(document_states);
    return result;
}

static void hala_text__record_relation_rule(hala_text_relation_seeding *seeding,
                                            const char *rule_id) {
    if (seeding == NULL || rule_id == NULL || rule_id[0] == '\0') {
        return;
    }
    hala_text__append_csv_value_unique(seeding->rules_seen,
                                       sizeof(seeding->rules_seen),
                                       rule_id);
}

static void hala_text__record_relation_diag(hala_text_relation_seeding *seeding,
                                            const char *code,
                                            hala_text_severity severity,
                                            const char *message,
                                            const char *context_key,
                                            const char *context_value) {
    if (seeding == NULL) {
        return;
    }
    hala_text__push_diag(seeding->diagnostics,
                         &seeding->diagnostics_count,
                         HALA_TEXT_MAX_DIAGNOSTICS,
                         code,
                         severity,
                         message,
                         context_key,
                         context_value);
}

static void hala_text__copy_trimmed_surface_bytes(char *dst,
                                                  size_t capacity,
                                                  const unsigned char *src,
                                                  size_t byte_length) {
    char scratch[HALA_TEXT_MAX_MESSAGE];

    memset(scratch, 0, sizeof(scratch));
    hala_text__copy_surface_bytes(scratch, sizeof(scratch), src, byte_length);
    hala_text__copy_trimmed_range(dst,
                                  capacity,
                                  scratch,
                                  scratch + strlen(scratch));
}

static size_t hala_text__normalize_relation_phrase(const char *surface,
                                                   char *normalized,
                                                   size_t capacity) {
    return hala_text__normalize_subword_surface(surface,
                                                normalized,
                                                capacity,
                                                NULL);
}

static int hala_text__relation_normalized_matches_tokens(
    const char *normalized_phrase,
    size_t normalized_length,
    const hala_text_lexical_token *tokens,
    const size_t *word_token_indices,
    size_t word_token_count,
    size_t start_word_pos,
    size_t *out_end_word_pos,
    size_t *out_consumed_token_count) {
    size_t phrase_offset = 0U;
    size_t word_pos = start_word_pos;

    if (normalized_phrase == NULL || normalized_length == 0U || tokens == NULL ||
        word_token_indices == NULL || start_word_pos >= word_token_count) {
        return 0;
    }

    while (phrase_offset < normalized_length) {
        char token_normalized[HALA_TEXT_MAX_LABEL];
        size_t token_index = 0U;
        size_t token_length = 0U;

        if (word_pos >= word_token_count) {
            return 0;
        }
        token_index = word_token_indices[word_pos];
        token_length = hala_text__normalize_relation_phrase(tokens[token_index].surface,
                                                            token_normalized,
                                                            sizeof(token_normalized));
        if (token_length == 0U ||
            phrase_offset + token_length > normalized_length ||
            memcmp(normalized_phrase + phrase_offset, token_normalized, token_length) != 0) {
            return 0;
        }
        phrase_offset += token_length;
        word_pos += 1U;
    }

    if (out_end_word_pos != NULL) {
        *out_end_word_pos = word_pos - 1U;
    }
    if (out_consumed_token_count != NULL) {
        *out_consumed_token_count = word_pos - start_word_pos;
    }
    return 1;
}

static void hala_text__consider_relation_phrase(
    const char *phrase,
    const char *rule_id,
    const hala_text_term_alias_record *term,
    const hala_text_lexical_token *tokens,
    const size_t *word_token_indices,
    size_t word_token_count,
    size_t start_word_pos,
    const hala_text_term_alias_record **best_term,
    char *best_rule_id,
    size_t best_rule_capacity,
    size_t *best_end_word_pos,
    size_t *best_token_span,
    size_t *best_phrase_length) {
    char normalized_phrase[HALA_TEXT_MAX_MESSAGE];
    size_t normalized_length = 0U;
    size_t end_word_pos = 0U;
    size_t token_span = 0U;

    if (phrase == NULL || phrase[0] == '\0' || term == NULL || tokens == NULL ||
        word_token_indices == NULL || best_term == NULL || best_rule_id == NULL ||
        best_end_word_pos == NULL || best_token_span == NULL || best_phrase_length == NULL) {
        return;
    }

    normalized_length = hala_text__normalize_relation_phrase(phrase,
                                                             normalized_phrase,
                                                             sizeof(normalized_phrase));
    if (normalized_length == 0U) {
        return;
    }
    if (!hala_text__relation_normalized_matches_tokens(normalized_phrase,
                                                       normalized_length,
                                                       tokens,
                                                       word_token_indices,
                                                       word_token_count,
                                                       start_word_pos,
                                                       &end_word_pos,
                                                       &token_span)) {
        return;
    }

    if (*best_term == NULL ||
        token_span > *best_token_span ||
        (token_span == *best_token_span && normalized_length > *best_phrase_length)) {
        *best_term = term;
        hala_text__copy_string(best_rule_id, best_rule_capacity, rule_id);
        *best_end_word_pos = end_word_pos;
        *best_token_span = token_span;
        *best_phrase_length = normalized_length;
    }
}

static int hala_text__find_best_relation_entity(
    const hala_text_lexical_token *tokens,
    const size_t *word_token_indices,
    size_t word_token_count,
    size_t start_word_pos,
    hala_text__relation_entity_state *out_state) {
    const hala_text_term_alias_record *terms = NULL;
    const hala_text_term_alias_record *best_term = NULL;
    size_t term_count = 0U;
    size_t term_index = 0U;
    size_t best_end_word_pos = 0U;
    size_t best_token_span = 0U;
    size_t best_phrase_length = 0U;
    char best_rule_id[HALA_TEXT_MAX_LABEL];

    if (out_state == NULL || tokens == NULL || word_token_indices == NULL ||
        start_word_pos >= word_token_count) {
        return 0;
    }

    memset(out_state, 0, sizeof(*out_state));
    memset(best_rule_id, 0, sizeof(best_rule_id));
    terms = hala_text_term_alias_records(&term_count);
    if (terms == NULL || term_count == 0U) {
        return 0;
    }

    for (term_index = 0U; term_index < term_count; ++term_index) {
        char alias_phrase[HALA_TEXT_MAX_MESSAGE];
        const hala_text_term_alias_record *term = &terms[term_index];
        const char *cursor = term->alias_descriptors;
        const char *item_begin = NULL;
        const char *item_end = NULL;

        hala_text__consider_relation_phrase(term->canonical_name,
                                            "entity.canonical_name",
                                            term,
                                            tokens,
                                            word_token_indices,
                                            word_token_count,
                                            start_word_pos,
                                            &best_term,
                                            best_rule_id,
                                            sizeof(best_rule_id),
                                            &best_end_word_pos,
                                            &best_token_span,
                                            &best_phrase_length);
        hala_text__consider_relation_phrase(term->primary_alias,
                                            "entity.primary_alias",
                                            term,
                                            tokens,
                                            word_token_indices,
                                            word_token_count,
                                            start_word_pos,
                                            &best_term,
                                            best_rule_id,
                                            sizeof(best_rule_id),
                                            &best_end_word_pos,
                                            &best_token_span,
                                            &best_phrase_length);

        while (cursor != NULL &&
               hala_text__next_csv_token(&cursor, &item_begin, &item_end)) {
            const char *pipe = (const char *) memchr(item_begin,
                                                     '|',
                                                     (size_t) (item_end - item_begin));
            const char *alias_end = pipe != NULL ? pipe : item_end;

            memset(alias_phrase, 0, sizeof(alias_phrase));
            hala_text__copy_trimmed_range(alias_phrase,
                                          sizeof(alias_phrase),
                                          item_begin,
                                          alias_end);
            hala_text__consider_relation_phrase(alias_phrase,
                                                "entity.alias_descriptor",
                                                term,
                                                tokens,
                                                word_token_indices,
                                                word_token_count,
                                                start_word_pos,
                                                &best_term,
                                                best_rule_id,
                                                sizeof(best_rule_id),
                                                &best_end_word_pos,
                                                &best_token_span,
                                                &best_phrase_length);
        }
    }

    if (best_term == NULL || best_token_span == 0U) {
        return 0;
    }

    out_state->term = best_term;
    hala_text__copy_string(out_state->match_rule_id,
                           sizeof(out_state->match_rule_id),
                           best_rule_id);
    out_state->start_word_pos = start_word_pos;
    out_state->end_word_pos = best_end_word_pos;
    out_state->start_token_index = word_token_indices[start_word_pos];
    out_state->end_token_index = word_token_indices[best_end_word_pos];
    return 1;
}

static int hala_text__relation_has_sentence_break(const hala_text_lexical_token *tokens,
                                                  size_t head_end_token_index,
                                                  size_t tail_start_token_index) {
    size_t token_index = 0U;

    if (tokens == NULL || head_end_token_index >= tail_start_token_index) {
        return 0;
    }
    for (token_index = head_end_token_index + 1U;
         token_index < tail_start_token_index;
         ++token_index) {
        if (tokens[token_index].kind == HALA_TEXT_LEXICAL_TOKEN_PUNCTUATION &&
            (strcmp(tokens[token_index].surface, ".") == 0 ||
             strcmp(tokens[token_index].surface, "!") == 0 ||
             strcmp(tokens[token_index].surface, "?") == 0)) {
            return 1;
        }
    }
    return 0;
}

static int hala_text__classify_relation_between_entities(
    const hala_text_lexical_token *tokens,
    size_t head_end_token_index,
    size_t tail_start_token_index,
    char *out_relation_type,
    size_t relation_capacity,
    char *out_rule_id,
    size_t rule_capacity) {
    size_t token_index = 0U;
    int has_support = 0;
    int has_after = 0;
    int has_feeds = 0;
    int has_links = 0;
    int has_serves = 0;
    int has_before = 0;

    if (tokens == NULL || out_relation_type == NULL || relation_capacity == 0U ||
        out_rule_id == NULL || rule_capacity == 0U ||
        head_end_token_index >= tail_start_token_index) {
        return 0;
    }

    out_relation_type[0] = '\0';
    out_rule_id[0] = '\0';
    if (hala_text__relation_has_sentence_break(tokens,
                                               head_end_token_index,
                                               tail_start_token_index)) {
        return 0;
    }

    for (token_index = head_end_token_index + 1U;
         token_index < tail_start_token_index;
         ++token_index) {
        char normalized[HALA_TEXT_MAX_LABEL];

        if (tokens[token_index].kind != HALA_TEXT_LEXICAL_TOKEN_WORD &&
            tokens[token_index].kind != HALA_TEXT_LEXICAL_TOKEN_NUMBER) {
            continue;
        }
        if (hala_text__normalize_relation_phrase(tokens[token_index].surface,
                                                 normalized,
                                                 sizeof(normalized)) == 0U) {
            continue;
        }
        if (strcmp(normalized, "supports") == 0 || strcmp(normalized, "support") == 0) {
            has_support = 1;
        } else if (strcmp(normalized, "after") == 0) {
            has_after = 1;
        } else if (strcmp(normalized, "feeds") == 0 || strcmp(normalized, "feed") == 0) {
            has_feeds = 1;
        } else if (strcmp(normalized, "links") == 0 || strcmp(normalized, "link") == 0) {
            has_links = 1;
        } else if (strcmp(normalized, "serves") == 0 || strcmp(normalized, "serve") == 0) {
            has_serves = 1;
        } else if (strcmp(normalized, "before") == 0) {
            has_before = 1;
        }
    }

    if (has_support && has_after) {
        hala_text__copy_string(out_relation_type, relation_capacity, "supports_after");
        hala_text__copy_string(out_rule_id, rule_capacity, "relation.supports_after");
        return 1;
    }
    if (has_feeds) {
        hala_text__copy_string(out_relation_type, relation_capacity, "feeds");
        hala_text__copy_string(out_rule_id, rule_capacity, "relation.feeds");
        return 1;
    }
    if (has_links) {
        hala_text__copy_string(out_relation_type, relation_capacity, "links");
        hala_text__copy_string(out_rule_id, rule_capacity, "relation.links");
        return 1;
    }
    if (has_support) {
        hala_text__copy_string(out_relation_type, relation_capacity, "supports");
        hala_text__copy_string(out_rule_id, rule_capacity, "relation.supports");
        return 1;
    }
    if (has_serves) {
        hala_text__copy_string(out_relation_type, relation_capacity, "serves");
        hala_text__copy_string(out_rule_id, rule_capacity, "relation.serves");
        return 1;
    }
    if (has_before) {
        hala_text__copy_string(out_relation_type, relation_capacity, "before");
        hala_text__copy_string(out_rule_id, rule_capacity, "relation.before");
        return 1;
    }
    if (has_after) {
        hala_text__copy_string(out_relation_type, relation_capacity, "after");
        hala_text__copy_string(out_rule_id, rule_capacity, "relation.after");
        return 1;
    }
    return 0;
}

int hala_text_seed_entity_relations_utf8(const char *utf8_text,
                                         const char *document_id,
                                         hala_text_relation_seed_entity *entities,
                                         size_t *entity_count,
                                         size_t max_entities,
                                         hala_text_relation_seed *relations,
                                         size_t *relation_count,
                                         size_t max_relations,
                                         hala_text_relation_seeding *out_seeding) {
    hala_text_lexical_trace lexical_trace;
    hala_text_lexical_token *lexical_tokens = NULL;
    size_t lexical_token_count = 0U;
    size_t *word_token_indices = NULL;
    size_t word_token_count = 0U;
    hala_text__relation_entity_state *entity_states = NULL;
    size_t entity_state_count = 0U;
    size_t covered_token_count = 0U;
    size_t index = 0U;
    int relation_capacity_recorded = 0;
    int result = 0;

    if (entity_count != NULL) {
        *entity_count = 0U;
    }
    if (relation_count != NULL) {
        *relation_count = 0U;
    }
    if (utf8_text == NULL || out_seeding == NULL) {
        return 0;
    }

    hala_text_init_relation_seeding(out_seeding);
    hala_text__copy_string(out_seeding->document_id,
                           sizeof(out_seeding->document_id),
                           (document_id != NULL && document_id[0] != '\0') ? document_id : "text_document");
    (void) snprintf(out_seeding->seeding_id,
                    sizeof(out_seeding->seeding_id),
                    "%s.relation_seeding",
                    out_seeding->document_id);

    if (!hala_text_rule_lexical_trace_utf8(utf8_text,
                                           out_seeding->document_id,
                                           NULL,
                                           &lexical_token_count,
                                           0U,
                                           &lexical_trace)) {
        hala_text__record_relation_diag(out_seeding,
                                        "HALA_TEXT_RELATION_SEED_LEXICAL_TRACE_FAILED",
                                        HALA_TEXT_SEVERITY_ERROR,
                                        "Relation seeding requires a stable lexical trace",
                                        "document_id",
                                        out_seeding->document_id);
        return 0;
    }
    out_seeding->lexical_token_count = lexical_trace.token_count;

    if (lexical_token_count > 0U) {
        if (lexical_token_count > SIZE_MAX / sizeof(*lexical_tokens) ||
            lexical_token_count > SIZE_MAX / sizeof(*word_token_indices) ||
            lexical_token_count > SIZE_MAX / sizeof(*entity_states)) {
            hala_text__record_relation_diag(out_seeding,
                                            "HALA_TEXT_RELATION_SEED_CAPACITY",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "Relation seeding token inventory exceeds addressable memory",
                                            "document_id",
                                            out_seeding->document_id);
            return 0;
        }

        lexical_tokens = (hala_text_lexical_token *) hala_calloc(lexical_token_count, sizeof(*lexical_tokens));
        word_token_indices = (size_t *) hala_calloc(lexical_token_count, sizeof(*word_token_indices));
        entity_states = (hala_text__relation_entity_state *) hala_calloc(lexical_token_count,
                                                                    sizeof(*entity_states));
        if (lexical_tokens == NULL || word_token_indices == NULL || entity_states == NULL) {
            hala_text__record_relation_diag(out_seeding,
                                            "HALA_TEXT_RELATION_SEED_OOM",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "Relation seeding could not allocate lexical staging buffers",
                                            "document_id",
                                            out_seeding->document_id);
            goto cleanup;
        }

        if (!hala_text_rule_lexical_trace_utf8(utf8_text,
                                               out_seeding->document_id,
                                               lexical_tokens,
                                               &lexical_token_count,
                                               lexical_token_count,
                                               &lexical_trace)) {
            hala_text__record_relation_diag(out_seeding,
                                            "HALA_TEXT_RELATION_SEED_LEXICAL_TRACE_FAILED",
                                            HALA_TEXT_SEVERITY_ERROR,
                                            "Relation seeding could not populate lexical tokens",
                                            "document_id",
                                            out_seeding->document_id);
            goto cleanup;
        }
        out_seeding->lexical_token_count = lexical_trace.token_count;
    }

    hala_text__append_csv_list_unique(out_seeding->rules_seen,
                                      sizeof(out_seeding->rules_seen),
                                      lexical_trace.rules_seen);

    for (index = 0U; index < lexical_token_count; ++index) {
        if (lexical_tokens[index].kind == HALA_TEXT_LEXICAL_TOKEN_WORD ||
            lexical_tokens[index].kind == HALA_TEXT_LEXICAL_TOKEN_NUMBER) {
            word_token_indices[word_token_count] = index;
            word_token_count += 1U;
        }
    }
    out_seeding->candidate_token_count = word_token_count;

    if (word_token_count == 0U) {
        hala_text__record_relation_diag(out_seeding,
                                        "HALA_TEXT_RELATION_SEED_NO_TOKENS",
                                        HALA_TEXT_SEVERITY_WARNING,
                                        "Relation seeding found no lexical word or number tokens",
                                        "document_id",
                                        out_seeding->document_id);
    }

    /* Greedy longest-match keeps multi-token glossary aliases stable. */
    index = 0U;
    while (index < word_token_count) {
        hala_text__relation_entity_state state;

        if (!hala_text__find_best_relation_entity(lexical_tokens,
                                                  word_token_indices,
                                                  word_token_count,
                                                  index,
                                                  &state)) {
            index += 1U;
            continue;
        }

        entity_states[entity_state_count] = state;
        entity_state_count += 1U;
        covered_token_count += state.end_word_pos - state.start_word_pos + 1U;
        hala_text__append_csv_value_unique(out_seeding->matched_term_ids,
                                           sizeof(out_seeding->matched_term_ids),
                                           state.term->term_id);
        hala_text__record_relation_rule(out_seeding, state.match_rule_id);
        index = state.end_word_pos + 1U;
    }

    out_seeding->matched_entity_count = entity_state_count;
    if (entity_count != NULL) {
        *entity_count = entity_state_count;
    }
    if (word_token_count > 0U) {
        out_seeding->glossary_coverage_ratio =
            (double) covered_token_count / (double) word_token_count;
    }

    if (entities != NULL) {
        size_t copy_count = entity_state_count < max_entities ? entity_state_count : max_entities;

        for (index = 0U; index < copy_count; ++index) {
            const hala_text__relation_entity_state *state = &entity_states[index];
            const hala_text_lexical_token *start_token = &lexical_tokens[state->start_token_index];
            const hala_text_lexical_token *end_token = &lexical_tokens[state->end_token_index];
            hala_text_relation_seed_entity *entity = &entities[index];
            uint64_t byte_end = end_token->byte_offset + end_token->byte_length;

            memset(entity, 0, sizeof(*entity));
            entity->ordinal = (uint32_t) index;
            entity->lexical_start_ordinal = start_token->ordinal;
            entity->lexical_end_ordinal = end_token->ordinal;
            entity->byte_offset = start_token->byte_offset;
            entity->byte_length = byte_end - start_token->byte_offset;
            hala_text__copy_string(entity->term_id,
                                   sizeof(entity->term_id),
                                   state->term->term_id);
            hala_text__copy_string(entity->term_domain,
                                   sizeof(entity->term_domain),
                                   state->term->domain);
            hala_text__copy_string(entity->rule_id,
                                   sizeof(entity->rule_id),
                                   state->match_rule_id);
            hala_text__copy_surface_bytes(entity->surface,
                                          sizeof(entity->surface),
                                          (const unsigned char *) utf8_text + entity->byte_offset,
                                          (size_t) entity->byte_length);
        }
        if (copy_count < entity_state_count) {
            hala_text__record_relation_diag(out_seeding,
                                            "HALA_TEXT_RELATION_SEED_ENTITY_CAPACITY",
                                            HALA_TEXT_SEVERITY_WARNING,
                                            "Caller entity buffer is smaller than the full glossary match inventory",
                                            "document_id",
                                            out_seeding->document_id);
        }
    }

    if (entity_state_count == 0U) {
        hala_text__record_relation_diag(out_seeding,
                                        "HALA_TEXT_RELATION_SEED_NO_MATCHES",
                                        HALA_TEXT_SEVERITY_WARNING,
                                        "Relation seeding found no glossary-backed entity matches",
                                        "document_id",
                                        out_seeding->document_id);
    } else {
        for (index = 0U; index + 1U < entity_state_count; ++index) {
            const hala_text__relation_entity_state *head = &entity_states[index];
            const hala_text__relation_entity_state *tail = &entity_states[index + 1U];
            char relation_type[HALA_TEXT_MAX_LABEL];
            char relation_rule_id[HALA_TEXT_MAX_LABEL];
            size_t relation_ordinal = out_seeding->seeded_relation_count;

            memset(relation_type, 0, sizeof(relation_type));
            memset(relation_rule_id, 0, sizeof(relation_rule_id));
            if (!hala_text__classify_relation_between_entities(lexical_tokens,
                                                               head->end_token_index,
                                                               tail->start_token_index,
                                                               relation_type,
                                                               sizeof(relation_type),
                                                               relation_rule_id,
                                                               sizeof(relation_rule_id))) {
                continue;
            }

            if (relations != NULL && relation_ordinal < max_relations) {
                const hala_text_lexical_token *head_token = &lexical_tokens[head->end_token_index];
                const hala_text_lexical_token *tail_token = &lexical_tokens[tail->start_token_index];
                hala_text_relation_seed *relation = &relations[relation_ordinal];
                uint64_t byte_start = head_token->byte_offset + head_token->byte_length;
                uint64_t byte_end = tail_token->byte_offset;

                memset(relation, 0, sizeof(*relation));
                relation->ordinal = (uint32_t) relation_ordinal;
                relation->head_entity_ordinal = (uint32_t) index;
                relation->tail_entity_ordinal = (uint32_t) (index + 1U);
                relation->byte_offset = byte_start;
                relation->byte_length = byte_end > byte_start ? byte_end - byte_start : 0U;
                hala_text__copy_string(relation->relation_type,
                                       sizeof(relation->relation_type),
                                       relation_type);
                hala_text__copy_string(relation->rule_id,
                                       sizeof(relation->rule_id),
                                       relation_rule_id);
                hala_text__copy_trimmed_surface_bytes(relation->evidence_text,
                                                      sizeof(relation->evidence_text),
                                                      (const unsigned char *) utf8_text + byte_start,
                                                      (size_t) relation->byte_length);
            } else if (relations != NULL && !relation_capacity_recorded) {
                relation_capacity_recorded = 1;
                hala_text__record_relation_diag(out_seeding,
                                                "HALA_TEXT_RELATION_SEED_RELATION_CAPACITY",
                                                HALA_TEXT_SEVERITY_WARNING,
                                                "Caller relation buffer is smaller than the full connector relation inventory",
                                                "document_id",
                                                out_seeding->document_id);
            }

            out_seeding->seeded_relation_count += 1U;
            out_seeding->connector_relation_count += 1U;
            hala_text__record_relation_rule(out_seeding, relation_rule_id);
        }
    }

    if (relation_count != NULL) {
        *relation_count = out_seeding->seeded_relation_count;
    }

    if (out_seeding->matched_entity_count > 0U &&
        out_seeding->seeded_relation_count == 0U) {
        hala_text__record_relation_diag(out_seeding,
                                        "HALA_TEXT_RELATION_SEED_NO_CONNECTOR",
                                        HALA_TEXT_SEVERITY_WARNING,
                                        "Glossary matches were found but no connector-based relation seed was emitted",
                                        "document_id",
                                        out_seeding->document_id);
    }

    hala_text__record_relation_diag(out_seeding,
                                    "HALA_TEXT_RELATION_SEED_READY",
                                    HALA_TEXT_SEVERITY_INFO,
                                    "Glossary-backed relation seeding is ready for semantic modeling handoff review",
                                    "document_id",
                                    out_seeding->document_id);
    result = 1;

cleanup:
    hala_free(entity_states);
    hala_free(word_token_indices);
    hala_free(lexical_tokens);
    return result;
}
