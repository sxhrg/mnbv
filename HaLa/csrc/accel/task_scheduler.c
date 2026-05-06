#ifndef HALA_BUILDING
#define HALA_BUILDING 1
#endif

#include "task_scheduler.h"
#include "../include/hala_memory.h"

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#define HALA_SCHED_ARRAY_COUNT(values) (sizeof(values) / sizeof((values)[0]))

typedef struct hala_sched_text_builder {
    char*  buffer;
    size_t capacity;
    size_t used;
} hala_sched_text_builder_t;

typedef struct hala_sched_static_asset_definition {
    const char* asset_name;
    const char* file_name;
    const char* source_path;
} hala_sched_static_asset_definition_t;

static void hala_sched_copy_string(char* dst, size_t dst_size, const char* src);
static hala_status_t hala_sched_workflow_runtime_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);
static hala_status_t hala_sched_format_dynamic_text(
    hala_status_t (*formatter)(const void* object, char* buffer, int32_t buffer_size, int32_t* written),
    const void* object,
    char** out_text);
static bool hala_sched_text_contains_section(
    const char* text,
    const char* section_name);
static bool hala_sched_text_section_is_explicitly_absent(
    const char* text,
    const char* section_name);
static hala_status_t hala_sched_text_builder_append_section_lines(
    hala_sched_text_builder_t* builder,
    const char* entry_prefix,
    const char* runtime_text,
    const char* section_name);
static hala_status_t hala_sched_text_builder_append_workspace_route(
    hala_sched_text_builder_t* builder,
    const char* route_label,
    const hala_sched_workspace_route_t* route);
static hala_status_t hala_sched_text_builder_append_capability_commitment(
    hala_sched_text_builder_t* builder,
    const char* commitment_label,
    const hala_sched_capability_commitment_t* commitment);
static hala_status_t hala_sched_text_builder_append_external_bridge(
    hala_sched_text_builder_t* builder,
    const char* bridge_label,
    const hala_sched_external_bridge_t* bridge);
static hala_status_t hala_sched_text_builder_append_coordination_contract(
    hala_sched_text_builder_t* builder,
    const char* contract_label,
    const hala_sched_coordination_contract_t* contract);
static hala_status_t hala_sched_text_builder_append_shared_foundation_recovery_point(
    hala_sched_text_builder_t* builder,
    const char* recovery_label,
    const hala_sched_shared_foundation_recovery_point_t* recovery_point);
static const char* hala_sched_runtime_archive_object_type(
    const char* archive_name);

static hala_status_t hala_sched_text_builder_init(
    hala_sched_text_builder_t* builder,
    char* buffer,
    int32_t buffer_size)
{
    if (builder == NULL || buffer == NULL || buffer_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    builder->buffer = buffer;
    builder->capacity = (size_t)buffer_size;
    builder->used = 0u;
    builder->buffer[0] = '\0';
    return HALA_OK;
}

static hala_status_t hala_sched_text_builder_appendf(
    hala_sched_text_builder_t* builder,
    const char* format,
    ...)
{
    int count;
    va_list args;

    if (builder == NULL || builder->buffer == NULL || format == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    if (builder->used >= builder->capacity) {
        return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
    }

    va_start(args, format);
    count = vsnprintf(
        builder->buffer + builder->used,
        builder->capacity - builder->used,
        format,
        args);
    va_end(args);
    if (count < 0 || (size_t)count >= (builder->capacity - builder->used)) {
        builder->buffer[builder->capacity - 1u] = '\0';
        return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
    }

    builder->used += (size_t)count;
    return HALA_OK;
}

static void hala_sched_text_builder_finish(
    const hala_sched_text_builder_t* builder,
    int32_t* written)
{
    if (written == NULL || builder == NULL) {
        return;
    }
    *written = (builder->used >= (size_t)INT32_MAX) ? INT32_MAX : (int32_t)builder->used;
}

static const char* hala_sched_bool_name(bool value) {
    return value ? "true" : "false";
}

static const char* hala_sched_optional_u32_string(
    uint32_t value,
    char* buffer,
    size_t buffer_size)
{
    if (buffer == NULL || buffer_size == 0u) {
        return "";
    }
    if (value == UINT32_MAX) {
        hala_sched_copy_string(buffer, buffer_size, "unset");
        return buffer;
    }

    (void)snprintf(buffer, buffer_size, "%u", value);
    return buffer;
}

static const char* hala_sched_optional_i32_string(
    int32_t value,
    char* buffer,
    size_t buffer_size)
{
    if (buffer == NULL || buffer_size == 0u) {
        return "";
    }
    if (value < 0) {
        hala_sched_copy_string(buffer, buffer_size, "unset");
        return buffer;
    }

    (void)snprintf(buffer, buffer_size, "%d", value);
    return buffer;
}

static hala_status_t hala_sched_text_builder_append_u64_array(
    hala_sched_text_builder_t* builder,
    const char* label,
    const uint64_t* values,
    size_t count)
{
    size_t index;
    hala_status_t status;

    if (builder == NULL || label == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    if (count > 0u && values == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_appendf(builder, "%s=", label);
    if (status != HALA_OK) {
        return status;
    }
    for (index = 0u; index < count; ++index) {
        status = hala_sched_text_builder_appendf(
            builder,
            "%s%llu",
            (index == 0u) ? "" : ",",
            (unsigned long long)values[index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    return hala_sched_text_builder_appendf(builder, "\n");
}

static hala_status_t hala_sched_text_builder_append_string_entries(
    hala_sched_text_builder_t* builder,
    const char* label,
    const char* const* values,
    size_t count)
{
    size_t index;

    if (builder == NULL || label == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    if (count > 0u && values == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    for (index = 0u; index < count; ++index) {
        hala_status_t status = hala_sched_text_builder_appendf(
            builder,
            "%s[%zu]=%s\n",
            label,
            index,
            values[index] ? values[index] : "");
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static void hala_sched_copy_string(char* dst, size_t dst_size, const char* src) {
    size_t index;

    if (dst == NULL || dst_size == 0u) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    for (index = 0u; index + 1u < dst_size && src[index] != '\0'; ++index) {
        dst[index] = src[index];
    }
    dst[index] = '\0';
}

static bool hala_sched_string_equals(const char* lhs, const char* rhs) {
    if (lhs == rhs) {
        return true;
    }
    if (lhs == NULL || rhs == NULL) {
        return false;
    }
    return strcmp(lhs, rhs) == 0;
}

static bool hala_sched_string_starts_with(const char* text, const char* prefix) {
    size_t prefix_length;

    if (text == NULL || prefix == NULL) {
        return false;
    }

    prefix_length = strlen(prefix);
    return strncmp(text, prefix, prefix_length) == 0;
}

static uint32_t hala_sched_sha256_rotr32(uint32_t value, uint32_t shift) {
    return (value >> shift) | (value << (32u - shift));
}

static void hala_sched_sha256_hex(
    const unsigned char* data,
    size_t data_size,
    char output[HALA_SCHED_SHA256_HEX_MAX])
{
    static const uint32_t s_k[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
        0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
        0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
        0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
        0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
        0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
        0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
        0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
        0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
    };
    uint32_t state[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
    };
    unsigned char* padded;
    size_t padded_size;
    size_t offset;
    size_t index;

    if (output == NULL) {
        return;
    }

    padded_size = data_size + 1u + 8u;
    while ((padded_size % 64u) != 0u) {
        padded_size += 1u;
    }

    padded = (unsigned char*)hala_calloc(padded_size, sizeof(unsigned char));
    if (padded == NULL) {
        output[0] = '\0';
        return;
    }

    if (data_size > 0u && data != NULL) {
        memcpy(padded, data, data_size);
    }
    padded[data_size] = 0x80u;
    {
        uint64_t bit_length = (uint64_t)data_size * 8u;
        for (index = 0u; index < 8u; ++index) {
            padded[padded_size - 1u - index] = (unsigned char)(bit_length >> (index * 8u));
        }
    }

    for (offset = 0u; offset < padded_size; offset += 64u) {
        uint32_t words[64];
        uint32_t a;
        uint32_t b;
        uint32_t c;
        uint32_t d;
        uint32_t e;
        uint32_t f;
        uint32_t g;
        uint32_t h;

        for (index = 0u; index < 16u; ++index) {
            size_t base = offset + (index * 4u);
            words[index] =
                ((uint32_t)padded[base] << 24u) |
                ((uint32_t)padded[base + 1u] << 16u) |
                ((uint32_t)padded[base + 2u] << 8u) |
                ((uint32_t)padded[base + 3u]);
        }
        for (index = 16u; index < 64u; ++index) {
            uint32_t s0 =
                hala_sched_sha256_rotr32(words[index - 15u], 7u) ^
                hala_sched_sha256_rotr32(words[index - 15u], 18u) ^
                (words[index - 15u] >> 3u);
            uint32_t s1 =
                hala_sched_sha256_rotr32(words[index - 2u], 17u) ^
                hala_sched_sha256_rotr32(words[index - 2u], 19u) ^
                (words[index - 2u] >> 10u);
            words[index] = words[index - 16u] + s0 + words[index - 7u] + s1;
        }

        a = state[0];
        b = state[1];
        c = state[2];
        d = state[3];
        e = state[4];
        f = state[5];
        g = state[6];
        h = state[7];

        for (index = 0u; index < 64u; ++index) {
            uint32_t sum1 =
                hala_sched_sha256_rotr32(e, 6u) ^
                hala_sched_sha256_rotr32(e, 11u) ^
                hala_sched_sha256_rotr32(e, 25u);
            uint32_t choose = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + sum1 + choose + s_k[index] + words[index];
            uint32_t sum0 =
                hala_sched_sha256_rotr32(a, 2u) ^
                hala_sched_sha256_rotr32(a, 13u) ^
                hala_sched_sha256_rotr32(a, 22u);
            uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = sum0 + majority;

            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

    hala_free(padded);
    for (index = 0u; index < 8u; ++index) {
        (void)snprintf(
            output + (index * 8u),
            HALA_SCHED_SHA256_HEX_MAX - (index * 8u),
            "%08x",
            state[index]);
    }
    output[64] = '\0';
}

static int hala_sched_is_path_sep(char ch) {
    return ch == '/' || ch == '\\';
}

static void hala_sched_copy_native_path(
    char* dst,
    size_t capacity,
    const char* src)
{
    size_t index;

    if (dst == NULL || capacity == 0u) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }

    for (index = 0u; index + 1u < capacity && src[index] != '\0'; ++index) {
#if defined(_WIN32)
        dst[index] = (src[index] == '/') ? '\\' : src[index];
#else
        dst[index] = src[index];
#endif
    }
    dst[index] = '\0';
}

static FILE* hala_sched_open_file(const char* path, const char* mode) {
    char native_path[HALA_SCHED_PATH_MAX];

    if (path == NULL || mode == NULL) {
        return NULL;
    }

    hala_sched_copy_native_path(native_path, sizeof(native_path), path);
    return fopen(native_path, mode);
}

static hala_status_t hala_sched_resolve_source_path(
    const char* relative_path,
    char* resolved_path,
    size_t resolved_capacity)
{
    static const char* const search_prefixes[] = {
        "",
        "./",
        "../",
        "../../",
        "../../../",
        "../../../../",
        "../../../../../",
        "../../../../../../",
    };
    size_t prefix_index;
    size_t path_length;
    bool is_absolute;

    if (relative_path == NULL || resolved_path == NULL || resolved_capacity == 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    path_length = strlen(relative_path);
    is_absolute =
        (path_length > 0u && hala_sched_is_path_sep(relative_path[0])) ||
        (path_length >= 3u &&
         isalpha((unsigned char)relative_path[0]) != 0 &&
         relative_path[1] == ':' &&
         hala_sched_is_path_sep(relative_path[2]));
#if defined(_WIN32)
    if (!is_absolute &&
        path_length >= 2u &&
        relative_path[0] == '\\' &&
        relative_path[1] == '\\') {
        is_absolute = true;
    }
#endif

    for (prefix_index = 0u; prefix_index < HALA_SCHED_ARRAY_COUNT(search_prefixes); ++prefix_index) {
        char candidate[HALA_SCHED_PATH_MAX];
        FILE* file;
        int written;

        if (prefix_index > 0u && is_absolute) {
            break;
        }

        if (prefix_index == 0u) {
            written = snprintf(candidate, sizeof(candidate), "%s", relative_path);
        } else {
            written = snprintf(
                candidate,
                sizeof(candidate),
                "%s%s",
                search_prefixes[prefix_index],
                relative_path);
        }
        if (written < 0 || (size_t)written >= sizeof(candidate)) {
            continue;
        }

        file = hala_sched_open_file(candidate, "rb");
        if (file != NULL) {
            fclose(file);
            hala_sched_copy_string(resolved_path, resolved_capacity, candidate);
            return HALA_OK;
        }
    }

    resolved_path[0] = '\0';
    return (hala_status_t)HALA_ERR_IO;
}

static hala_status_t hala_sched_read_text_file(
    const char* path,
    char* buffer,
    size_t buffer_size,
    size_t* out_text_size)
{
    FILE* file;
    long file_size;
    size_t read_count;

    if (out_text_size != NULL) {
        *out_text_size = 0u;
    }
    if (path == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if ((buffer == NULL && buffer_size != 0u) ||
        (buffer != NULL && buffer_size == 0u)) {
        return HALA_ERR_INVALID_ARG;
    }

    file = hala_sched_open_file(path, "rb");
    if (file == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    file_size = ftell(file);
    if (file_size < 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    if ((unsigned long long)file_size > (unsigned long long)SIZE_MAX) {
        fclose(file);
        return (hala_status_t)HALA_ERR_OVERFLOW;
    }
    if (out_text_size != NULL) {
        *out_text_size = (size_t)file_size;
    }
    if (buffer == NULL) {
        fclose(file);
        return HALA_OK;
    }
    if (buffer_size <= (size_t)file_size) {
        buffer[0] = '\0';
        fclose(file);
        return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        buffer[0] = '\0';
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    read_count = fread(buffer, 1u, (size_t)file_size, file);
    if (read_count != (size_t)file_size) {
        buffer[0] = '\0';
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    buffer[file_size] = '\0';
    fclose(file);
    return HALA_OK;
}

static int hala_sched_create_directory(const char* path) {
    char native_path[HALA_SCHED_PATH_MAX];

    if (path == NULL || path[0] == '\0') {
        return 0;
    }

    hala_sched_copy_native_path(native_path, sizeof(native_path), path);
#if defined(_WIN32)
    if (_mkdir(native_path) == 0 || errno == EEXIST) {
        return 1;
    }
    return 0;
#else
    if (mkdir(native_path, 0777) == 0 || errno == EEXIST) {
        return 1;
    }
    return 0;
#endif
}

static hala_status_t hala_sched_ensure_directory(const char* path) {
    char partial[HALA_SCHED_PATH_MAX];
    size_t length;
    size_t index;

    if (path == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    length = strlen(path);
    if (length == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (length >= sizeof(partial)) {
        return (hala_status_t)HALA_ERR_RESOURCE;
    }

    memcpy(partial, path, length + 1u);
    for (index = 0u; index < length; ++index) {
        if (!hala_sched_is_path_sep(partial[index])) {
            continue;
        }
        if (index == 0u) {
            continue;
        }
        if (index == 2u && partial[1] == ':') {
            continue;
        }
        partial[index] = '\0';
        if (partial[0] != '\0' && !hala_sched_create_directory(partial)) {
            return (hala_status_t)HALA_ERR_IO;
        }
        partial[index] = path[index];
    }

    if (!hala_sched_create_directory(partial)) {
        return (hala_status_t)HALA_ERR_IO;
    }
    return HALA_OK;
}

static hala_status_t hala_sched_join_path(
    char* path,
    size_t capacity,
    const char* root_path,
    const char* leaf_name)
{
    size_t root_length;
    int written;

    if (path == NULL || capacity == 0u || root_path == NULL || leaf_name == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    root_length = strlen(root_path);
    while (root_length > 0u && hala_sched_is_path_sep(root_path[root_length - 1u])) {
        if (root_length == 1u) {
            break;
        }
        if (root_length == 3u &&
            root_path[1] == ':' &&
            hala_sched_is_path_sep(root_path[2])) {
            break;
        }
        --root_length;
    }
    if (root_length == 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    written = snprintf(
        path,
        capacity,
        hala_sched_is_path_sep(root_path[root_length - 1u]) ? "%.*s%s" : "%.*s/%s",
        (int)root_length,
        root_path,
        leaf_name);
    if (written < 0 || (size_t)written >= capacity) {
        path[0] = '\0';
        return (hala_status_t)HALA_ERR_RESOURCE;
    }
    return HALA_OK;
}

static hala_status_t hala_sched_copy_file(
    const char* source_path,
    const char* archived_path)
{
    FILE* input;
    FILE* output;
    unsigned char chunk[4096];
    size_t read_count;
    hala_status_t status = HALA_OK;

    if (source_path == NULL || archived_path == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    input = hala_sched_open_file(source_path, "rb");
    if (input == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    output = hala_sched_open_file(archived_path, "wb");
    if (output == NULL) {
        fclose(input);
        return (hala_status_t)HALA_ERR_IO;
    }

    while ((read_count = fread(chunk, 1u, sizeof(chunk), input)) > 0u) {
        if (fwrite(chunk, 1u, read_count, output) != read_count) {
            status = (hala_status_t)HALA_ERR_IO;
            break;
        }
    }
    if (status == HALA_OK && ferror(input) != 0) {
        status = (hala_status_t)HALA_ERR_IO;
    }

    fclose(output);
    fclose(input);
    if (status != HALA_OK) {
        (void)remove(archived_path);
    }
    return status;
}

static void hala_sched_asset_comparison_reset(
    hala_sched_asset_comparison_t* comparison)
{
    if (comparison == NULL) {
        return;
    }
    memset(comparison, 0, sizeof(*comparison));
}

static int32_t hala_sched_named_asset_index(
    const hala_sched_named_asset_t* assets,
    size_t count,
    const char* asset_name)
{
    size_t index;

    if (assets == NULL || asset_name == NULL) {
        return -1;
    }
    for (index = 0u; index < count; ++index) {
        if (hala_sched_string_equals(assets[index].asset_name, asset_name)) {
            return (int32_t)index;
        }
    }
    return -1;
}

static hala_status_t hala_sched_validate_named_assets(
    const hala_sched_named_asset_t* assets,
    size_t count)
{
    size_t left_index;
    size_t right_index;

    if (count > 0u && assets == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    for (left_index = 0u; left_index < count; ++left_index) {
        if (assets[left_index].asset_name == NULL ||
            assets[left_index].asset_name[0] == '\0' ||
            assets[left_index].asset_text == NULL) {
            return HALA_ERR_INVALID_ARG;
        }
        for (right_index = left_index + 1u; right_index < count; ++right_index) {
            if (hala_sched_string_equals(
                    assets[left_index].asset_name,
                    assets[right_index].asset_name)) {
                return HALA_SCHED_STATUS_DUPLICATE_ID;
            }
        }
    }
    return HALA_OK;
}

static void hala_sched_sort_name_rows(
    char items[][HALA_SCHED_NAME_MAX],
    size_t count)
{
    size_t index;

    for (index = 1u; index < count; ++index) {
        char current[HALA_SCHED_NAME_MAX];
        size_t cursor = index;

        memcpy(current, items[index], sizeof(current));
        while (cursor > 0u && strcmp(items[cursor - 1u], current) > 0) {
            memcpy(items[cursor], items[cursor - 1u], sizeof(items[cursor]));
            --cursor;
        }
        memcpy(items[cursor], current, sizeof(items[cursor]));
    }
}

static void hala_sched_sort_diff_entries(
    hala_sched_asset_diff_entry_t* entries,
    size_t count)
{
    size_t index;

    for (index = 1u; index < count; ++index) {
        hala_sched_asset_diff_entry_t current = entries[index];
        size_t cursor = index;

        while (cursor > 0u &&
               strcmp(entries[cursor - 1u].asset_name, current.asset_name) > 0) {
            entries[cursor] = entries[cursor - 1u];
            --cursor;
        }
        entries[cursor] = current;
    }
}

static bool hala_sched_dependency_flags_valid(uint32_t flags) {
    const uint32_t known_flags =
        HALA_SCHED_EDGE_FLAG_DATA |
        HALA_SCHED_EDGE_FLAG_CONTROL |
        HALA_SCHED_EDGE_FLAG_DEVICE_FENCE |
        HALA_SCHED_EDGE_FLAG_RETRY_GATE;

    if (flags == 0u || (flags & ~known_flags) != 0u) {
        return false;
    }
    return (flags & (flags - 1u)) == 0u;
}

static bool hala_sched_numa_policy_valid(hala_sched_numa_policy_t policy) {
    return policy >= HALA_SCHED_NUMA_NONE && policy <= HALA_SCHED_NUMA_STRICT;
}

static uint64_t hala_sched_default_ticket_id(uint64_t graph_id, uint64_t task_id) {
    return (graph_id * 1000u) + task_id;
}

static uint64_t hala_sched_memory_hint_bytes(const hala_sched_task_descriptor_t* task) {
    if (task == NULL || task->memory_bytes_hint <= 0.0) {
        return 0u;
    }
    if (task->memory_bytes_hint >= (double)UINT64_MAX) {
        return UINT64_MAX;
    }
    return (uint64_t)task->memory_bytes_hint;
}

static uint32_t hala_sched_kind_rank(hala_sched_task_kind_t kind) {
    switch (kind) {
        case HALA_SCHED_TASK_KIND_CPU:
            return 0u;
        case HALA_SCHED_TASK_KIND_GPU:
            return 1u;
        case HALA_SCHED_TASK_KIND_IO:
            return 2u;
        case HALA_SCHED_TASK_KIND_BACKGROUND:
            return 3u;
        default:
            return 4u;
    }
}

static bool hala_sched_executor_matches(
    hala_sched_task_kind_t kind,
    hala_sched_executor_kind_t executor)
{
    switch (kind) {
        case HALA_SCHED_TASK_KIND_CPU:
            return executor == HALA_SCHED_EXECUTOR_INLINE ||
                   executor == HALA_SCHED_EXECUTOR_THREAD_POOL;
        case HALA_SCHED_TASK_KIND_GPU:
            return executor == HALA_SCHED_EXECUTOR_GPU_QUEUE;
        case HALA_SCHED_TASK_KIND_IO:
            return executor == HALA_SCHED_EXECUTOR_IO_QUEUE ||
                   executor == HALA_SCHED_EXECUTOR_THREAD_POOL;
        case HALA_SCHED_TASK_KIND_BACKGROUND:
            return executor == HALA_SCHED_EXECUTOR_BACKGROUND ||
                   executor == HALA_SCHED_EXECUTOR_THREAD_POOL;
        default:
            return false;
    }
}

static uint32_t hala_sched_default_lane_count(
    hala_sched_task_kind_t kind,
    hala_sched_executor_kind_t executor)
{
    switch (executor) {
        case HALA_SCHED_EXECUTOR_GPU_QUEUE:
            return 2u;
        case HALA_SCHED_EXECUTOR_IO_QUEUE:
            return 2u;
        case HALA_SCHED_EXECUTOR_BACKGROUND:
            return 1u;
        case HALA_SCHED_EXECUTOR_INLINE:
            return 1u;
        case HALA_SCHED_EXECUTOR_THREAD_POOL:
        default:
            if (kind == HALA_SCHED_TASK_KIND_BACKGROUND) {
                return 2u;
            }
            return 4u;
    }
}

static int hala_sched_compare_ready(
    const hala_sched_graph_spec_t* graph,
    size_t lhs,
    size_t rhs,
    const uint32_t* depth)
{
    const hala_sched_task_descriptor_t* left = &graph->tasks[lhs];
    const hala_sched_task_descriptor_t* right = &graph->tasks[rhs];
    uint32_t left_rank;
    uint32_t right_rank;

    if (left->priority != right->priority) {
        return (left->priority > right->priority) ? -1 : 1;
    }
    if (depth[lhs] != depth[rhs]) {
        return (depth[lhs] < depth[rhs]) ? -1 : 1;
    }

    left_rank = hala_sched_kind_rank(left->kind);
    right_rank = hala_sched_kind_rank(right->kind);
    if (left_rank != right_rank) {
        return (left_rank < right_rank) ? -1 : 1;
    }
    if (left->task_id != right->task_id) {
        return (left->task_id < right->task_id) ? -1 : 1;
    }
    return (lhs < rhs) ? -1 : 1;
}

typedef struct hala_sched_acceptance_expectation {
    uint64_t graph_id;
    uint32_t task_count;
    uint32_t dependency_count;
    uint32_t max_dependency_depth;
    uint32_t expected_trace_record_count;
    double   critical_path_cost_us;
    uint64_t topology_order[8];
    size_t   topology_order_count;
} hala_sched_acceptance_expectation_t;

static uint32_t hala_sched_size_to_u32(size_t value) {
    return (value >= (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)value;
}

static bool hala_sched_double_equal(double lhs, double rhs) {
    double delta = (lhs >= rhs) ? (lhs - rhs) : (rhs - lhs);
    return delta <= 0.000001;
}

static size_t hala_sched_acceptance_order_match_count(
    const uint64_t* expected_order,
    size_t expected_count,
    const hala_sched_topology_entry_t* entries,
    size_t entry_count)
{
    size_t match_count = 0u;
    size_t index;
    size_t compare_count = (expected_count < entry_count) ? expected_count : entry_count;

    if (expected_order == NULL || (entries == NULL && compare_count > 0u)) {
        return 0u;
    }

    for (index = 0u; index < compare_count; ++index) {
        if (expected_order[index] == entries[index].task_id) {
            match_count += 1u;
        }
    }
    return match_count;
}

static hala_status_t hala_sched_acceptance_expectation_load(
    const char* sample_name,
    hala_sched_acceptance_expectation_t* expectation)
{
    if (sample_name == NULL || expectation == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(expectation, 0, sizeof(*expectation));
    if (hala_sched_string_equals(sample_name, "desktop_research_batch")) {
        expectation->graph_id = 2001u;
        expectation->task_count = 4u;
        expectation->dependency_count = 3u;
        expectation->max_dependency_depth = 3u;
        expectation->expected_trace_record_count = 24u;
        expectation->critical_path_cost_us = 26400.0;
        expectation->topology_order[0] = 1u;
        expectation->topology_order[1] = 2u;
        expectation->topology_order[2] = 3u;
        expectation->topology_order[3] = 4u;
        expectation->topology_order_count = 4u;
        return HALA_OK;
    }
    if (hala_sched_string_equals(sample_name, "interactive_realtime_analysis")) {
        expectation->graph_id = 2002u;
        expectation->task_count = 3u;
        expectation->dependency_count = 2u;
        expectation->max_dependency_depth = 2u;
        expectation->expected_trace_record_count = 17u;
        expectation->critical_path_cost_us = 9200.0;
        expectation->topology_order[0] = 11u;
        expectation->topology_order[1] = 12u;
        expectation->topology_order[2] = 13u;
        expectation->topology_order_count = 3u;
        return HALA_OK;
    }
    if (hala_sched_string_equals(sample_name, "gpu_submission_recovery")) {
        expectation->graph_id = 2003u;
        expectation->task_count = 3u;
        expectation->dependency_count = 2u;
        expectation->max_dependency_depth = 2u;
        expectation->expected_trace_record_count = 20u;
        expectation->critical_path_cost_us = 13600.0;
        expectation->topology_order[0] = 21u;
        expectation->topology_order[1] = 22u;
        expectation->topology_order[2] = 23u;
        expectation->topology_order_count = 3u;
        return HALA_OK;
    }
    return HALA_ERR_INVALID_ARG;
}

static void hala_sched_snapshot_reset(
    hala_sched_graph_snapshot_t* snapshot,
    const hala_sched_graph_spec_t* graph)
{
    if (snapshot == NULL) {
        return;
    }

    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->schema_version = HALA_SCHED_SCHEMA_VERSION;
    snapshot->freeze_stage = HALA_SCHED_STAGE_FOUNDATION_FREEZE;
    hala_sched_copy_string(snapshot->object_type, sizeof(snapshot->object_type), "hala.task_graph_snapshot");
    hala_sched_copy_string(snapshot->trace_object_type, sizeof(snapshot->trace_object_type), "hala.schedule_log");
    hala_sched_copy_string(snapshot->version_trace, sizeof(snapshot->version_trace), "freeze.1");
    if (graph != NULL) {
        snapshot->graph_id = graph->graph_id;
        hala_sched_copy_string(snapshot->graph_name, sizeof(snapshot->graph_name), graph->graph_name);
        hala_sched_copy_string(snapshot->runtime_contract, sizeof(snapshot->runtime_contract), graph->runtime_contract);
        hala_sched_copy_string(snapshot->error_contract, sizeof(snapshot->error_contract), graph->error_contract);
    }
}

static void hala_sched_snapshot_track_task(
    hala_sched_graph_snapshot_t* snapshot,
    const hala_sched_task_descriptor_t* task)
{
    if (snapshot == NULL || task == NULL) {
        return;
    }

    snapshot->task_count += 1u;
    snapshot->total_estimated_cost_us += task->estimated_cost_us;

    switch (task->kind) {
        case HALA_SCHED_TASK_KIND_CPU:
            snapshot->cpu_task_count += 1u;
            break;
        case HALA_SCHED_TASK_KIND_GPU:
            snapshot->gpu_task_count += 1u;
            snapshot->diagnostic_flags |= HALA_SCHED_DIAG_HAS_GPU_BRIDGE;
            break;
        case HALA_SCHED_TASK_KIND_IO:
            snapshot->io_task_count += 1u;
            break;
        case HALA_SCHED_TASK_KIND_BACKGROUND:
            snapshot->background_task_count += 1u;
            break;
        default:
            break;
    }

    if ((task->flags & HALA_SCHED_TASK_FLAG_REALTIME) != 0u) {
        snapshot->diagnostic_flags |= HALA_SCHED_DIAG_HAS_REALTIME;
    }
    if ((task->flags & HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE) != 0u) {
        snapshot->diagnostic_flags |= HALA_SCHED_DIAG_HAS_DEGRADE;
    }
    if ((task->flags & HALA_SCHED_TASK_FLAG_INTERNAL_ONLY) != 0u) {
        snapshot->diagnostic_flags |= HALA_SCHED_DIAG_HAS_INTERNAL_ONLY;
    }
}

static int32_t hala_sched_compute_lane(
    const hala_sched_task_descriptor_t* task,
    uint32_t* lane_cursor)
{
    uint32_t rank;
    uint32_t lanes;
    uint32_t slot;

    if (task->queue_hint != UINT32_MAX) {
        return (int32_t)task->queue_hint;
    }

    rank = hala_sched_kind_rank(task->kind);
    lanes = hala_sched_default_lane_count(task->kind, task->executor);
    if (lanes == 0u) {
        lanes = 1u;
    }

    slot = lane_cursor[rank] % lanes;
    lane_cursor[rank] += 1u;
    return (int32_t)slot;
}

static int32_t hala_sched_compute_steal_domain(
    const hala_sched_task_descriptor_t* task,
    int32_t suggested_lane)
{
    if (task->executor != HALA_SCHED_EXECUTOR_THREAD_POOL) {
        return -1;
    }
    if ((task->flags & (HALA_SCHED_TASK_FLAG_REALTIME | HALA_SCHED_TASK_FLAG_DETERMINISTIC)) != 0u) {
        return -1;
    }
    if (task->affinity_group != UINT32_MAX) {
        return (int32_t)task->affinity_group;
    }
    if (task->kind == HALA_SCHED_TASK_KIND_CPU || task->kind == HALA_SCHED_TASK_KIND_BACKGROUND) {
        return (suggested_lane >= 0) ? (suggested_lane % 2) : 0;
    }
    return -1;
}

static bool hala_sched_acceptance_profile_compute_passes(
    const hala_sched_acceptance_profile_t* profile)
{
    uint32_t index;

    if (profile == NULL || profile->gate_count > HALA_SCHED_ACCEPTANCE_GATE_COUNT) {
        return false;
    }

    for (index = 0u; index < profile->gate_count; ++index) {
        if (profile->gates[index].observed_value < profile->gates[index].minimum_pass) {
            return false;
        }
    }
    return true;
}

static void hala_sched_thread_pool_template_set_degradation_steps(
    hala_sched_thread_pool_template_t* template_out,
    uint32_t io_submitters,
    uint32_t background_max_workers,
    bool allow_cross_node_steal,
    const char* gpu_fallback,
    const char* step0,
    const char* step1,
    const char* step2)
{
    if (template_out == NULL) {
        return;
    }

    template_out->io_submitters = io_submitters;
    template_out->background_max_workers = background_max_workers;
    template_out->allow_cross_node_steal = allow_cross_node_steal;
    template_out->degradation_step_count = 0u;
    hala_sched_copy_string(
        template_out->gpu_fallback,
        sizeof(template_out->gpu_fallback),
        gpu_fallback);

    memset(template_out->degradation_steps, 0, sizeof(template_out->degradation_steps));
    if (step0 != NULL && step0[0] != '\0') {
        hala_sched_copy_string(
            template_out->degradation_steps[template_out->degradation_step_count],
            sizeof(template_out->degradation_steps[template_out->degradation_step_count]),
            step0);
        template_out->degradation_step_count += 1u;
    }
    if (step1 != NULL && step1[0] != '\0') {
        hala_sched_copy_string(
            template_out->degradation_steps[template_out->degradation_step_count],
            sizeof(template_out->degradation_steps[template_out->degradation_step_count]),
            step1);
        template_out->degradation_step_count += 1u;
    }
    if (step2 != NULL && step2[0] != '\0') {
        hala_sched_copy_string(
            template_out->degradation_steps[template_out->degradation_step_count],
            sizeof(template_out->degradation_steps[template_out->degradation_step_count]),
            step2);
        template_out->degradation_step_count += 1u;
    }
}

static hala_status_t hala_sched_write_text(
    char* buffer,
    int32_t buffer_size,
    int32_t* written,
    const char* format,
    ...)
{
    int count;
    va_list args;

    if (buffer == NULL || buffer_size <= 0 || format == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    va_start(args, format);
    count = vsnprintf(buffer, (size_t)buffer_size, format, args);
    va_end(args);
    if (count < 0 || count >= buffer_size) {
        return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
    }
    if (written != NULL) {
        *written = count;
    }
    return HALA_OK;
}

static void hala_sched_join_const_strings(
    const char* const* values,
    size_t count,
    char* buffer,
    size_t buffer_size)
{
    size_t index;
    size_t used = 0u;

    if (buffer == NULL || buffer_size == 0u) {
        return;
    }

    buffer[0] = '\0';
    if (values == NULL) {
        return;
    }

    for (index = 0u; index < count; ++index) {
        const char* value = (values[index] != NULL) ? values[index] : "";
        int append_count = snprintf(
            buffer + used,
            buffer_size - used,
            "%s%s",
            (used == 0u) ? "" : ",",
            value);
        if (append_count < 0) {
            buffer[0] = '\0';
            return;
        }
        if ((size_t)append_count >= (buffer_size - used)) {
            buffer[buffer_size - 1u] = '\0';
            return;
        }
        used += (size_t)append_count;
    }
}

static void hala_sched_join_issue_strings(
    const hala_sched_foundation_integrity_report_t* report,
    char* buffer,
    size_t buffer_size)
{
    size_t index;
    size_t used = 0u;

    if (buffer == NULL || buffer_size == 0u) {
        return;
    }

    buffer[0] = '\0';
    if (report == NULL) {
        return;
    }

    for (index = 0u; index < report->issue_count; ++index) {
        int append_count = snprintf(
            buffer + used,
            buffer_size - used,
            "%s%s",
            (used == 0u) ? "" : ",",
            report->issues[index]);
        if (append_count < 0) {
            buffer[0] = '\0';
            return;
        }
        if ((size_t)append_count >= (buffer_size - used)) {
            buffer[buffer_size - 1u] = '\0';
            return;
        }
        used += (size_t)append_count;
    }
}

static void hala_sched_foundation_integrity_push_issue(
    hala_sched_foundation_integrity_report_t* report,
    const char* message)
{
    if (report == NULL || message == NULL) {
        return;
    }

    report->passes = false;
    if (report->issue_count >= HALA_SCHED_ISSUE_COUNT_MAX) {
        return;
    }

    hala_sched_copy_string(
        report->issues[report->issue_count],
        sizeof(report->issues[report->issue_count]),
        message);
    report->issue_count += 1u;
}

static const char* const s_hala_sched_checked_workflows[] = {
    "desktop_research_batch",
    "interactive_realtime_analysis",
    "gpu_submission_recovery",
};

static const char* const s_hala_sched_required_static_objects[] = {
    "operator_promotion_list",
    "scheduler_workspace_entry",
    "scheduler_foundation_freeze_manifest",
    "scheduler_foundation_packet",
};

static const char* const s_hala_sched_required_runtime_objects[] = {
    "task_graph_snapshot",
    "schedule_log",
    "scheduler_topology_chain",
    "device_capability_catalog",
    "device_topology_snapshot",
    "gpu_job_ticket",
    "scheduler_acceptance_profile",
    "scheduler_acceptance_evidence",
};

static const char* const s_hala_sched_required_delivery_categories[] = {
    "function",
    "performance",
    "diagnostic",
    "document",
    "template",
    "public_sample",
    "integration",
};

static const char* const s_hala_sched_public_capabilities[] = {
    "formal task graph definition spec with unified cpu gpu io and background semantics",
    "formal task descriptors and topology chains carry numa and memory affinity hints for reproducible tuning",
    "formal thread pool templates tied to desktop batch interactive analysis and gpu recovery workflows",
    "formal device capability catalog with metadata diagnostics per device version traces and probe sources",
    "formal device topology snapshot with metadata units encoding precision and version traces",
    "formal gpu job ticket object carried through workflow bundles and workspace archives",
    "formal workspace entry freezes route names compare surfaces and archive surfaces for desktop shell unified scheduler and project space",
    "stable topological execution chain with deterministic ordering diagnostic lanes and formal topology chain archives",
    "formal acceptance profile and evidence archives with quantified correctness performance ceiling and degradation stability results",
    "direct export path for task graph snapshots schedule logs topology chains and workflow bundles",
    "workspace compare and archive support for all scheduler foundation assets",
};

static const char* const s_hala_sched_internal_validation_capabilities[] = {
    "victim selection heuristic experiments for work stealing",
    "cross queue preemption experiments outside the frozen object surface",
    "avx512 and multi gpu promotion lanes with explicit degradation paths",
    "lock free queue and buffer pool microbenchmark lane",
    "numa auto binding search lane before cross module coordination",
    "external reference wording and threshold comparison only",
};

static const char* const s_hala_sched_stage_deliverable_audience_dual[] = {
    "runtime_and_performance_architect",
    "parallel_algorithm_engineer",
};

static const char* const s_hala_sched_stage_deliverable_audience_architect[] = {
    "runtime_and_performance_architect",
};

static const hala_sched_stage_deliverable_t s_hala_sched_stage_deliverables[] = {
    {
        "scheduler_formal_objects",
        "function",
        "workflow_runtime",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
    {
        "scheduler_acceptance_suite",
        "diagnostic",
        "assets/scheduler_acceptance_samples.json",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
    {
        "scheduler_performance_baseline",
        "performance",
        "assets/scheduler_acceptance_gates.json",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_architect,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_architect),
    },
    {
        "scheduler_foundation_packet",
        "document",
        "assets/scheduler_foundation_packet.json",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
    {
        "scheduler_foundation_manifest",
        "document",
        "assets/scheduler_foundation_freeze_manifest.json",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
    {
        "scheduler_template_assets",
        "template",
        "assets/thread_pool_config_templates.json",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
    {
        "scheduler_foundation_integrity_report",
        "diagnostic",
        "foundation_integrity_report.json",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
    {
        "scheduler_first_usable_readiness_report",
        "diagnostic",
        "first_usable_readiness_report.json",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
    {
        "scheduler_public_workflow_bundles",
        "public_sample",
        "workflow_bundles",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
    {
        "scheduler_workspace_entry",
        "integration",
        "assets/scheduler_workspace_entry.json",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
    {
        "scheduler_operator_promotion_inventory",
        "document",
        "assets/operator_promotion_list.json",
        "foundation_freeze",
        "public_mainline",
        s_hala_sched_stage_deliverable_audience_dual,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverable_audience_dual),
    },
};

static const char* const s_hala_sched_integration_targets[] = {
    "desktop_shell.workspace",
    "unified_task_scheduler",
    "project_space",
};

static const char* const s_hala_sched_role_targets[] = {
    "runtime_and_performance_architect",
    "parallel_algorithm_engineer",
};

static const char* const s_hala_sched_reference_profiles[] = {
    "scheduler_workflow_bundle_baseline",
    "scheduler_gpu_job_ticket_schema_baseline",
    "scheduler_device_capability_floor_baseline",
};

static const char* const s_hala_sched_hardware_evaluation_lanes[] = {
    "avx2_baseline",
    "avx512_degradation_lane",
    "gpu_submission_recovery_lane",
    "numa_affinity_lane",
};

static const hala_sched_phase_progression_step_t s_hala_sched_phase_progression[] = {
    {
        "foundation_freeze",
        "freeze object semantics acceptance samples shared foundation recovery points and integration interfaces",
    },
    {
        "first_usable_capabilities",
        "promote work stealing scheduler and topology chain into the first public capability set",
    },
    {
        "cross_module_coordination",
        "close coupling with task graph modeling thread pool tuning gpu backend and workspace ingestion",
    },
    {
        "performance_closure",
        "finalize hardware promotion baseline degradation paths and benchmark closure",
    },
};

static const char* const s_hala_sched_pending_promotion_capability_ids[] = {
    "topological_sort_mainline",
    "work_stealing_scheduler",
};

static const char* const s_hala_sched_capability_related_objects_task_semantics[] = {
    "task_graph_definition_spec",
    "task_graph_snapshot",
    "schedule_log",
    "scheduler_topology_chain",
};

static const char* const s_hala_sched_capability_related_objects_thread_pool[] = {
    "thread_pool_config_templates",
    "thread_pool_template.desktop_research_batch",
    "thread_pool_template.interactive_realtime_analysis",
    "thread_pool_template.gpu_submission_recovery",
};

static const char* const s_hala_sched_capability_related_objects_device_catalog[] = {
    "device_capability_catalog",
    "device_topology_snapshot",
    "gpu_job_ticket",
};

static const char* const s_hala_sched_capability_related_objects_operator_promotion[] = {
    "operator_promotion_list",
    "gpu_job_ticket_template",
    "thread_pool_config_templates",
};

static const char* const s_hala_sched_capability_related_objects_acceptance_workspace[] = {
    "scheduler_workspace_entry",
    "scheduler_acceptance_profile",
    "scheduler_acceptance_evidence",
    "scheduler_foundation_freeze_manifest",
    "scheduler_foundation_packet",
};

static const char* const s_hala_sched_capability_related_objects_work_stealing[] = {
    "scheduler_topology_chain",
    "thread_pool_config_templates",
    "scheduler_acceptance_profile",
    "scheduler_acceptance_evidence",
};

static const char* const s_hala_sched_capability_entry_criteria_work_stealing[] = {
    "cpu heavy graph shows positive tail latency improvement",
    "steal trace produces deterministic diagnostics on failure",
    "degradation path remains stable on low core machines",
};

static const char* const s_hala_sched_capability_related_objects_topological_sort[] = {
    "task_graph_snapshot",
    "schedule_log",
    "scheduler_topology_chain",
    "scheduler_acceptance_profile",
};

static const char* const s_hala_sched_capability_entry_criteria_topological_sort[] = {
    "all formal acceptance samples replay with identical order",
    "snapshot and schedule log remain schema compatible",
    "critical path metrics are preserved across releases",
};

static const hala_sched_capability_commitment_t s_hala_sched_capability_commitments[] = {
    {
        "task_semantics_and_formal_exports",
        "public_mainline",
        "foundation_freeze",
        NULL,
        s_hala_sched_capability_related_objects_task_semantics,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_related_objects_task_semantics),
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        NULL,
        0u,
    },
    {
        "workflow_bound_thread_pool_templates",
        "public_mainline",
        "foundation_freeze",
        NULL,
        s_hala_sched_capability_related_objects_thread_pool,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_related_objects_thread_pool),
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        NULL,
        0u,
    },
    {
        "device_catalog_and_gpu_ticket_assets",
        "public_mainline",
        "foundation_freeze",
        NULL,
        s_hala_sched_capability_related_objects_device_catalog,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_related_objects_device_catalog),
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        NULL,
        0u,
    },
    {
        "operator_promotion_inventory",
        "public_mainline",
        "foundation_freeze",
        NULL,
        s_hala_sched_capability_related_objects_operator_promotion,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_related_objects_operator_promotion),
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        NULL,
        0u,
    },
    {
        "acceptance_profiles_and_workspace_ingestion",
        "public_mainline",
        "foundation_freeze",
        NULL,
        s_hala_sched_capability_related_objects_acceptance_workspace,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_related_objects_acceptance_workspace),
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        NULL,
        0u,
    },
    {
        "work_stealing_scheduler",
        "internal_validation",
        "foundation_freeze",
        "first_usable_capabilities",
        s_hala_sched_capability_related_objects_work_stealing,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_related_objects_work_stealing),
        NULL,
        0u,
        s_hala_sched_capability_entry_criteria_work_stealing,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_entry_criteria_work_stealing),
    },
    {
        "topological_sort_mainline",
        "internal_validation",
        "foundation_freeze",
        "first_usable_capabilities",
        s_hala_sched_capability_related_objects_topological_sort,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_related_objects_topological_sort),
        NULL,
        0u,
        s_hala_sched_capability_entry_criteria_topological_sort,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_entry_criteria_topological_sort),
    },
};

static const char* const s_hala_sched_coordination_assets_task_graph[] = {
    "task_graph_definition_spec",
    "scheduler_acceptance_samples",
    "scheduler_acceptance_gates",
    "scheduler_topology_chain",
};

static const char* const s_hala_sched_coordination_assets_thread_pool[] = {
    "thread_pool_config_templates",
    "operator_promotion_list",
    "scheduler_acceptance_samples",
    "scheduler_acceptance_profile",
    "scheduler_acceptance_evidence",
};

static const char* const s_hala_sched_coordination_assets_baseline_pack[] = {
    "scheduler_acceptance_samples",
    "device_capability_catalog_template",
    "gpu_job_ticket_template",
    "operator_promotion_list",
    "scheduler_foundation_freeze_manifest",
    "scheduler_foundation_packet",
};

static const char* const s_hala_sched_coordination_assets_runtime_error[] = {
    "task_graph_definition_spec",
    "device_capability_catalog_template",
    "device_topology_snapshot_template",
    "scheduler_foundation_packet",
};

static const hala_sched_coordination_contract_t s_hala_sched_coordination_contracts[] = {
    {
        "task_graph_execution_alignment",
        "task graph modeling and execution",
        "formal task graph definition spec snapshots schedule logs and topology chains are the shared handoff objects",
        s_hala_sched_coordination_assets_task_graph,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_coordination_assets_task_graph),
        "workflow bundles replay graph semantics without renaming or temporary post-processing scripts",
    },
    {
        "thread_pool_work_stealing_alignment",
        "thread pool and work stealing tuning",
        "workflow-bound thread pool templates and topology diagnostics define the tuning entry point before scheduler promotion",
        s_hala_sched_coordination_assets_thread_pool,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_coordination_assets_thread_pool),
        "work stealing promotion consumes frozen template names diagnostics and degradation paths without redefining them",
    },
    {
        "scheduler_baseline_pack_alignment",
        "self owned scheduler baseline packs",
        "workflow bundles gpu job ticket schema and device capability floor baselines are frozen as self owned scheduler promotion inputs",
        s_hala_sched_coordination_assets_baseline_pack,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_coordination_assets_baseline_pack),
        "workflow bundles gpu job tickets and capability floor evidence remain complete without external reference text",
    },
    {
        "runtime_error_model_alignment",
        "uniform runtime and error model",
        "all formal scheduler objects carry shared runtime and error contracts instead of a second scheduler-local exception model",
        s_hala_sched_coordination_assets_runtime_error,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_coordination_assets_runtime_error),
        "scheduler object exports and diagnostics remain aligned to hala.runtime.v1 and hala.error.v1",
    },
};

static const hala_sched_shared_foundation_recovery_point_t
s_hala_sched_shared_foundation_recovery_points[] = {
    {
        "runtime_and_error_model",
        "hala.runtime.v1",
        "reuse the shared runtime contract and diagnostic tags directly",
        "no scheduler-local exception taxonomy escapes the frozen object surface",
    },
    {
        "allocator_and_intermediate_buffers",
        "shared allocator and object pool policy",
        "reuse shared allocation semantics for task buffers scratch storage and intermediate caches",
        "buffer pool failures are reported through the shared failure language",
    },
    {
        "array_and_tensor_interop",
        "shared array and tensor object conventions",
        "freeze scheduler object metadata so task payloads can move through common containers without conversion folklore",
        "task graph snapshots and gpu job tickets remain consumable by shared runtime objects",
    },
    {
        "hardware_promotion_and_degradation",
        "task scheduling work stealing simd cpu microkernels and gpu backend abstraction",
        "describe avx2 avx512 gpu and numa promotion paths in shared-facing assets instead of topic-local notes",
        "promotion lanes and degradation paths stay traceable across modules and releases",
    },
};

static const char* const s_hala_sched_workspace_view_assets[] = {
    "assets/task_graph_definition_spec.json",
    "assets/thread_pool_config_templates.json",
    "assets/device_capability_catalog_template.json",
    "assets/device_topology_snapshot_template.json",
    "assets/gpu_job_ticket_template.json",
    "assets/operator_promotion_list.json",
    "assets/scheduler_acceptance_gates.json",
    "assets/scheduler_acceptance_samples.json",
    "assets/scheduler_foundation_freeze_manifest.json",
    "assets/scheduler_foundation_packet.json",
    "assets/scheduler_workspace_entry.json",
    "workflow_runtime/task_graph_snapshot.json",
    "workflow_runtime/schedule_log.json",
    "workflow_runtime/scheduler_topology_chain.json",
    "workflow_runtime/device_capability_catalog.json",
    "workflow_runtime/device_topology_snapshot.json",
    "workflow_runtime/gpu_job_ticket.json",
    "workflow_runtime/scheduler_acceptance_profile.json",
    "workflow_runtime/scheduler_acceptance_evidence.json",
};

static const char* const s_hala_sched_workspace_compare_assets[] = {
    "assets/task_graph_definition_spec.json",
    "assets/thread_pool_config_templates.json",
    "assets/device_capability_catalog_template.json",
    "assets/device_topology_snapshot_template.json",
    "assets/gpu_job_ticket_template.json",
    "assets/operator_promotion_list.json",
    "assets/scheduler_acceptance_gates.json",
    "assets/scheduler_acceptance_samples.json",
    "assets/scheduler_foundation_freeze_manifest.json",
    "assets/scheduler_foundation_packet.json",
    "assets/scheduler_workspace_entry.json",
    "workflow_runtime/task_graph_snapshot.json",
    "workflow_runtime/schedule_log.json",
    "workflow_runtime/scheduler_topology_chain.json",
    "workflow_runtime/device_capability_catalog.json",
    "workflow_runtime/device_topology_snapshot.json",
    "workflow_runtime/gpu_job_ticket.json",
    "workflow_runtime/scheduler_acceptance_profile.json",
    "workflow_runtime/scheduler_acceptance_evidence.json",
};

static const char* const s_hala_sched_workspace_archive_assets[] = {
    "assets",
    "asset_manifest.json",
    "formal_objects.json",
    "workspace_entry.json",
    "foundation_integrity_report.json",
    "first_usable_readiness_report.json",
    "workflow_runtime",
    "workflow_bundles",
};

static const char* const s_hala_sched_workspace_route_desktop_object_types[] = {
    "hala.scheduler_workspace_entry",
    "hala.task_graph_definition_spec",
    "hala.thread_pool_config_template_set",
    "hala.thread_pool_config_template",
    "hala.operator_promotion_list",
    "hala.scheduler_acceptance_gates",
    "hala.scheduler_acceptance_sample_set",
    "hala.scheduler_foundation_freeze_manifest",
    "hala.scheduler_foundation_packet",
    "hala.task_graph_snapshot",
    "hala.schedule_log",
    "hala.scheduler_topology_chain",
    "hala.device_capability_catalog",
    "hala.device_topology_snapshot",
    "hala.gpu_job_ticket",
    "hala.scheduler_acceptance_profile",
    "hala.scheduler_acceptance_evidence",
};

static const char* const s_hala_sched_workspace_route_runtime_object_types[] = {
    "hala.task_graph_snapshot",
    "hala.schedule_log",
    "hala.scheduler_topology_chain",
    "hala.device_capability_catalog",
    "hala.device_topology_snapshot",
    "hala.gpu_job_ticket",
    "hala.scheduler_acceptance_profile",
    "hala.scheduler_acceptance_evidence",
};

static const char* const s_hala_sched_workspace_route_project_object_types[] = {
    "hala.scheduler_workspace_entry",
    "hala.task_graph_definition_spec",
    "hala.thread_pool_config_template_set",
    "hala.thread_pool_config_template",
    "hala.operator_promotion_list",
    "hala.scheduler_acceptance_gates",
    "hala.scheduler_acceptance_sample_set",
    "hala.scheduler_foundation_freeze_manifest",
    "hala.scheduler_foundation_packet",
    "hala.task_graph_snapshot",
    "hala.schedule_log",
    "hala.scheduler_topology_chain",
    "hala.device_capability_catalog",
    "hala.device_topology_snapshot",
    "hala.gpu_job_ticket",
    "hala.scheduler_acceptance_profile",
    "hala.scheduler_acceptance_evidence",
};

static const hala_sched_workspace_route_t s_hala_sched_workspace_routes[] = {
    {
        "hala.scheduler.foundation.desktop_workspace",
        "desktop_shell.workspace",
        "workflow_bundles",
        s_hala_sched_workspace_route_desktop_object_types,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_workspace_route_desktop_object_types),
    },
    {
        "hala.scheduler.foundation.unified_scheduler",
        "unified_task_scheduler",
        "workflow_runtime",
        s_hala_sched_workspace_route_runtime_object_types,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_workspace_route_runtime_object_types),
    },
    {
        "hala.scheduler.foundation.project_space",
        "project_space",
        "workflow_bundles",
        s_hala_sched_workspace_route_project_object_types,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_workspace_route_project_object_types),
    },
};

static const hala_sched_foundation_packet_t s_hala_sched_foundation_packet = {
    "hala.scheduler_foundation_packet",
    "1.0.0-foundation-freeze",
    "P1-SCHED-FOUNDATION-001",
    "foundation_freeze",
    s_hala_sched_public_capabilities,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_public_capabilities),
    s_hala_sched_internal_validation_capabilities,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_internal_validation_capabilities),
    s_hala_sched_capability_commitments,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_capability_commitments),
    s_hala_sched_coordination_contracts,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_coordination_contracts),
    s_hala_sched_shared_foundation_recovery_points,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_shared_foundation_recovery_points),
    s_hala_sched_stage_deliverables,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverables),
    NULL,
    0u,
    s_hala_sched_integration_targets,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
    s_hala_sched_role_targets,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_role_targets),
    s_hala_sched_reference_profiles,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_reference_profiles),
    s_hala_sched_hardware_evaluation_lanes,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_hardware_evaluation_lanes),
    s_hala_sched_phase_progression,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_phase_progression),
    s_hala_sched_pending_promotion_capability_ids,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_pending_promotion_capability_ids),
};

static const hala_sched_workspace_entry_t s_hala_sched_workspace_entry = {
    "hala.scheduler_workspace_entry",
    "1.0.0-foundation-freeze",
    "workspace_entry.task_scheduler_foundation",
    "Task Scheduler Foundation Workspace",
    "foundation_freeze",
    s_hala_sched_integration_targets,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
    s_hala_sched_workspace_view_assets,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_workspace_view_assets),
    s_hala_sched_workspace_compare_assets,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_workspace_compare_assets),
    s_hala_sched_workspace_archive_assets,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_workspace_archive_assets),
    s_hala_sched_workspace_routes,
    HALA_SCHED_ARRAY_COUNT(s_hala_sched_workspace_routes),
};

static const char* const s_hala_sched_required_by_desktop_batch[] = {
    "desktop_research_batch",
};

static const char* const s_hala_sched_required_by_interactive_analysis[] = {
    "interactive_realtime_analysis",
};

static const char* const s_hala_sched_required_by_gpu_submission[] = {
    "gpu_submission_recovery",
};

static const char* const s_hala_sched_runtime_archive_names[] = {
    "task_graph_snapshot",
    "schedule_log",
    "scheduler_topology_chain",
    "device_capability_catalog",
    "device_topology_snapshot",
    "gpu_job_ticket",
    "scheduler_acceptance_profile",
    "scheduler_acceptance_evidence",
};

static const hala_sched_static_asset_definition_t s_hala_sched_static_assets[] = {
    {
        "task_graph_definition_spec",
        "task_graph_definition_spec.json",
        "src/hala/parallel/assets/task_graph_definition_spec.json",
    },
    {
        "thread_pool_config_templates",
        "thread_pool_config_templates.json",
        "src/hala/parallel/assets/thread_pool_config_templates.json",
    },
    {
        "device_capability_catalog_template",
        "device_capability_catalog_template.json",
        "src/hala/parallel/assets/device_capability_catalog_template.json",
    },
    {
        "device_topology_snapshot_template",
        "device_topology_snapshot_template.json",
        "src/hala/parallel/assets/device_topology_snapshot_template.json",
    },
    {
        "gpu_job_ticket_template",
        "gpu_job_ticket_template.json",
        "src/hala/parallel/assets/gpu_job_ticket_template.json",
    },
    {
        "operator_promotion_list",
        "operator_promotion_list.json",
        "src/hala/parallel/assets/operator_promotion_list.json",
    },
    {
        "scheduler_workspace_entry",
        "scheduler_workspace_entry.json",
        "src/hala/parallel/assets/scheduler_workspace_entry.json",
    },
    {
        "scheduler_acceptance_gates",
        "scheduler_acceptance_gates.json",
        "src/hala/parallel/assets/scheduler_acceptance_gates.json",
    },
    {
        "scheduler_acceptance_samples",
        "scheduler_acceptance_samples.json",
        "src/hala/parallel/assets/scheduler_acceptance_samples.json",
    },
    {
        "scheduler_foundation_freeze_manifest",
        "scheduler_foundation_freeze_manifest.json",
        "src/hala/parallel/assets/scheduler_foundation_freeze_manifest.json",
    },
    {
        "scheduler_foundation_packet",
        "scheduler_foundation_packet.json",
        "src/hala/parallel/assets/scheduler_foundation_packet.json",
    },
};

static const hala_sched_static_asset_definition_t* hala_sched_asset_definition(
    const char* asset_name)
{
    size_t index;

    if (asset_name == NULL) {
        return NULL;
    }

    for (index = 0u; index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_static_assets); ++index) {
        if (hala_sched_string_equals(s_hala_sched_static_assets[index].asset_name, asset_name)) {
            return &s_hala_sched_static_assets[index];
        }
    }
    return NULL;
}

static const hala_sched_asset_manifest_entry_t s_hala_sched_asset_manifest[] = {
    {
        "task_graph_definition_spec",
        "1.0.0-foundation-freeze",
        "673a6d44fd190205069e6dd9a7dfb2527ae0cd79b6d969fc8bcaf91ad1f28423",
    },
    {
        "thread_pool_config_templates",
        "1.0.0-foundation-freeze",
        "053e5bccde2bd67f78149e501e78270aa5d01f833aac15c9e297269e9f582152",
    },
    {
        "device_capability_catalog_template",
        "1.0.0-foundation-freeze",
        "c77415a0d6c5492a772ba27d8506258405aae04ceab83ec30172d5ad27bbfde4",
    },
    {
        "device_topology_snapshot_template",
        "1.0.0-foundation-freeze",
        "3b97dc17244340333d55cc5a331e941ff799d1d2a1ed911eb23d17ace4791bbf",
    },
    {
        "gpu_job_ticket_template",
        "1.0.0-foundation-freeze",
        "24f27a1a91e1f677d16624635c243138d275f0f4af3a2aa43fe0818f1f272593",
    },
    {
        "operator_promotion_list",
        "1.0.0-foundation-freeze",
        "eb5512d68ead31e46faaf83e992466054f3d1c593d4c7091db5a6e2fd66fada7",
    },
    {
        "scheduler_workspace_entry",
        "1.0.0-foundation-freeze",
        "473c07803fd524d8788b6c80a91d5b328adb29bef3db211bd0ee981e183cb9fc",
    },
    {
        "scheduler_acceptance_gates",
        "1.0.0-foundation-freeze",
        "b45e3eb9558280b5594d5101b8c35433da75d411f580a1c9722e32f36b56082e",
    },
    {
        "scheduler_acceptance_samples",
        "1.0.0-foundation-freeze",
        "e878d5fc3ab7b181e56e3aba9877a05b7bec0a2ab30158435f36eeed4125608d",
    },
    {
        "scheduler_foundation_freeze_manifest",
        "1.0.0-foundation-freeze",
        "6a903bb66bbf0fa52a6171b18dfa98785aea3c4483f94bbac782587aaeb13dfd",
    },
    {
        "scheduler_foundation_packet",
        "1.0.0-foundation-freeze",
        "a8c5ebf917a2ef37c2e2b5edd6955104ffe97bb08e1a4cddce06470a5663235f",
    },
};

static const hala_sched_asset_manifest_entry_t* hala_sched_asset_manifest_find(
    const char* asset_name)
{
    size_t index;

    if (asset_name == NULL) {
        return NULL;
    }

    for (index = 0u; index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_asset_manifest); ++index) {
        if (hala_sched_string_equals(
                s_hala_sched_asset_manifest[index].asset_name,
                asset_name)) {
            return &s_hala_sched_asset_manifest[index];
        }
    }
    return NULL;
}

static const hala_sched_formal_object_t s_hala_sched_formal_objects[] = {
    {
        "task_graph_definition_spec",
        "hala.task_graph_definition_spec",
        "task_graph_definition_spec",
        "assets/task_graph_definition_spec.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "673a6d44fd190205069e6dd9a7dfb2527ae0cd79b6d969fc8bcaf91ad1f28423",
    },
    {
        "thread_pool_config_templates",
        "hala.thread_pool_config_template_set",
        "thread_pool_config_templates",
        "assets/thread_pool_config_templates.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "053e5bccde2bd67f78149e501e78270aa5d01f833aac15c9e297269e9f582152",
    },
    {
        "thread_pool_template.desktop_research_batch",
        "hala.thread_pool_config_template",
        "thread_pool_config_templates",
        "assets/thread_pool_config_templates.json#/templates/desktop_research_batch",
        "public_mainline",
        s_hala_sched_required_by_desktop_batch,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_required_by_desktop_batch),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "053e5bccde2bd67f78149e501e78270aa5d01f833aac15c9e297269e9f582152",
    },
    {
        "thread_pool_template.interactive_realtime_analysis",
        "hala.thread_pool_config_template",
        "thread_pool_config_templates",
        "assets/thread_pool_config_templates.json#/templates/interactive_realtime_analysis",
        "public_mainline",
        s_hala_sched_required_by_interactive_analysis,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_required_by_interactive_analysis),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "053e5bccde2bd67f78149e501e78270aa5d01f833aac15c9e297269e9f582152",
    },
    {
        "thread_pool_template.gpu_submission_recovery",
        "hala.thread_pool_config_template",
        "thread_pool_config_templates",
        "assets/thread_pool_config_templates.json#/templates/gpu_submission_recovery",
        "public_mainline",
        s_hala_sched_required_by_gpu_submission,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_required_by_gpu_submission),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "053e5bccde2bd67f78149e501e78270aa5d01f833aac15c9e297269e9f582152",
    },
    {
        "device_capability_catalog_template",
        "hala.device_capability_catalog",
        "device_capability_catalog_template",
        "assets/device_capability_catalog_template.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "c77415a0d6c5492a772ba27d8506258405aae04ceab83ec30172d5ad27bbfde4",
    },
    {
        "device_topology_snapshot_template",
        "hala.device_topology_snapshot",
        "device_topology_snapshot_template",
        "assets/device_topology_snapshot_template.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "3b97dc17244340333d55cc5a331e941ff799d1d2a1ed911eb23d17ace4791bbf",
    },
    {
        "gpu_job_ticket_template",
        "hala.gpu_job_ticket",
        "gpu_job_ticket_template",
        "assets/gpu_job_ticket_template.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "24f27a1a91e1f677d16624635c243138d275f0f4af3a2aa43fe0818f1f272593",
    },
    {
        "operator_promotion_list",
        "hala.operator_promotion_list",
        "operator_promotion_list",
        "assets/operator_promotion_list.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "eb5512d68ead31e46faaf83e992466054f3d1c593d4c7091db5a6e2fd66fada7",
    },
    {
        "scheduler_workspace_entry",
        "hala.scheduler_workspace_entry",
        "scheduler_workspace_entry",
        "assets/scheduler_workspace_entry.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "473c07803fd524d8788b6c80a91d5b328adb29bef3db211bd0ee981e183cb9fc",
    },
    {
        "scheduler_acceptance_gates",
        "hala.scheduler_acceptance_gates",
        "scheduler_acceptance_gates",
        "assets/scheduler_acceptance_gates.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "b45e3eb9558280b5594d5101b8c35433da75d411f580a1c9722e32f36b56082e",
    },
    {
        "scheduler_acceptance_samples",
        "hala.scheduler_acceptance_sample_set",
        "scheduler_acceptance_samples",
        "assets/scheduler_acceptance_samples.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "e878d5fc3ab7b181e56e3aba9877a05b7bec0a2ab30158435f36eeed4125608d",
    },
    {
        "scheduler_foundation_freeze_manifest",
        "hala.scheduler_foundation_freeze_manifest",
        "scheduler_foundation_freeze_manifest",
        "assets/scheduler_foundation_freeze_manifest.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "6a903bb66bbf0fa52a6171b18dfa98785aea3c4483f94bbac782587aaeb13dfd",
    },
    {
        "scheduler_foundation_packet",
        "hala.scheduler_foundation_packet",
        "scheduler_foundation_packet",
        "assets/scheduler_foundation_packet.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "a8c5ebf917a2ef37c2e2b5edd6955104ffe97bb08e1a4cddce06470a5663235f",
    },
    {
        "task_graph_snapshot",
        "hala.task_graph_snapshot",
        "generated.task_graph_snapshot",
        "workflow_runtime/task_graph_snapshot.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "c020684ce5b0894241d9249ecaf471fd7edecc1df8c68c853edcc6a6110904a0",
    },
    {
        "schedule_log",
        "hala.schedule_log",
        "generated.schedule_log",
        "workflow_runtime/schedule_log.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "922db766a1476f9ceec70f56d0763e5f0144c3b311e100003b80b24280a11979",
    },
    {
        "scheduler_topology_chain",
        "hala.scheduler_topology_chain",
        "generated.scheduler_topology_chain",
        "workflow_runtime/scheduler_topology_chain.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "3b97eec21ee664553c4dab471c1eb321b69006bf69e534dbc0939eab4610d53b",
    },
    {
        "device_capability_catalog",
        "hala.device_capability_catalog",
        "generated.device_capability_catalog",
        "workflow_runtime/device_capability_catalog.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "d95f76634cbebe90476fa8254de89774841a344047f3740520b3376c92bf2580",
    },
    {
        "device_topology_snapshot",
        "hala.device_topology_snapshot",
        "generated.device_topology_snapshot",
        "workflow_runtime/device_topology_snapshot.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "544e6687bac24cd0847352303a1d7ac71682b3c5a79878fdcf2ec96abba0cc9e",
    },
    {
        "gpu_job_ticket",
        "hala.gpu_job_ticket",
        "generated.gpu_job_ticket",
        "workflow_runtime/gpu_job_ticket.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "99ddeb1f3a4bef7feceb793ee6535418573a84d51f4f7ec51b0fd87919edb6ee",
    },
    {
        "scheduler_acceptance_profile",
        "hala.scheduler_acceptance_profile",
        "generated.scheduler_acceptance_profile",
        "workflow_runtime/scheduler_acceptance_profile.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "79bc113fc11eb8f2409e92e107e7f9656b4037152185defecef8fc125d247564",
    },
    {
        "scheduler_acceptance_evidence",
        "hala.scheduler_acceptance_evidence",
        "generated.scheduler_acceptance_evidence",
        "workflow_runtime/scheduler_acceptance_evidence.json",
        "public_mainline",
        s_hala_sched_checked_workflows,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        s_hala_sched_integration_targets,
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_integration_targets),
        "1.0.0-foundation-freeze",
        "765ba1d90123afdc7ad236ee86609d2127a6371ae9799096d347a21d06335dc3",
    },
};

static size_t hala_sched_delivery_coverage_count(
    const hala_sched_delivery_coverage_t* coverage,
    const char* category)
{
    if (coverage == NULL || category == NULL) {
        return 0u;
    }
    if (hala_sched_string_equals(category, "function")) {
        return coverage->function_count;
    }
    if (hala_sched_string_equals(category, "performance")) {
        return coverage->performance_count;
    }
    if (hala_sched_string_equals(category, "diagnostic")) {
        return coverage->diagnostic_count;
    }
    if (hala_sched_string_equals(category, "document")) {
        return coverage->document_count;
    }
    if (hala_sched_string_equals(category, "template")) {
        return coverage->template_count;
    }
    if (hala_sched_string_equals(category, "public_sample")) {
        return coverage->public_sample_count;
    }
    if (hala_sched_string_equals(category, "integration")) {
        return coverage->integration_count;
    }
    return 0u;
}

static const char* hala_sched_phase_progression_focus(const char* stage) {
    size_t index;

    if (stage == NULL) {
        return "";
    }
    for (index = 0u; index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_phase_progression); ++index) {
        if (hala_sched_string_equals(s_hala_sched_phase_progression[index].stage, stage)) {
            return s_hala_sched_phase_progression[index].focus;
        }
    }
    return "";
}

const char* hala_sched_task_kind_name(hala_sched_task_kind_t kind) {
    switch (kind) {
        case HALA_SCHED_TASK_KIND_CPU:
            return "cpu";
        case HALA_SCHED_TASK_KIND_GPU:
            return "gpu";
        case HALA_SCHED_TASK_KIND_IO:
            return "io";
        case HALA_SCHED_TASK_KIND_BACKGROUND:
            return "background";
        default:
            return "unknown";
    }
}

const char* hala_sched_executor_kind_name(hala_sched_executor_kind_t executor) {
    switch (executor) {
        case HALA_SCHED_EXECUTOR_INLINE:
            return "inline";
        case HALA_SCHED_EXECUTOR_THREAD_POOL:
            return "thread_pool";
        case HALA_SCHED_EXECUTOR_GPU_QUEUE:
            return "gpu_queue";
        case HALA_SCHED_EXECUTOR_IO_QUEUE:
            return "io_queue";
        case HALA_SCHED_EXECUTOR_BACKGROUND:
            return "background";
        default:
            return "unknown";
    }
}

const char* hala_sched_task_state_name(hala_sched_task_state_t state) {
    switch (state) {
        case HALA_SCHED_TASK_STATE_DECLARED:
            return "declared";
        case HALA_SCHED_TASK_STATE_READY:
            return "ready";
        case HALA_SCHED_TASK_STATE_DISPATCHED:
            return "dispatched";
        case HALA_SCHED_TASK_STATE_RUNNING:
            return "running";
        case HALA_SCHED_TASK_STATE_COMPLETED:
            return "completed";
        case HALA_SCHED_TASK_STATE_FAILED:
            return "failed";
        case HALA_SCHED_TASK_STATE_CANCELLED:
            return "cancelled";
        case HALA_SCHED_TASK_STATE_SKIPPED:
            return "skipped";
        default:
            return "unknown";
    }
}

const char* hala_sched_trace_event_name(hala_sched_trace_event_t event) {
    switch (event) {
        case HALA_SCHED_TRACE_SUBMITTED:
            return "submitted";
        case HALA_SCHED_TRACE_READY:
            return "ready";
        case HALA_SCHED_TRACE_DISPATCHED:
            return "dispatched";
        case HALA_SCHED_TRACE_STEAL_ATTEMPT:
            return "steal_attempt";
        case HALA_SCHED_TRACE_STEAL_SUCCESS:
            return "steal_success";
        case HALA_SCHED_TRACE_GPU_ENQUEUED:
            return "gpu_enqueued";
        case HALA_SCHED_TRACE_STARTED:
            return "started";
        case HALA_SCHED_TRACE_COMPLETED:
            return "completed";
        case HALA_SCHED_TRACE_FAILED:
            return "failed";
        case HALA_SCHED_TRACE_DEGRADED:
            return "degraded";
        default:
            return "unknown";
    }
}

const char* hala_sched_numa_policy_name(hala_sched_numa_policy_t policy) {
    switch (policy) {
        case HALA_SCHED_NUMA_NONE:
            return "none";
        case HALA_SCHED_NUMA_PREFER_LOCAL:
            return "prefer_local";
        case HALA_SCHED_NUMA_INTERLEAVE:
            return "interleave";
        case HALA_SCHED_NUMA_STRICT:
            return "strict";
        default:
            return "unknown";
    }
}

const char* hala_sched_device_class_name(hala_sched_device_class_t device_class) {
    switch (device_class) {
        case HALA_SCHED_DEVICE_CPU:
            return "cpu";
        case HALA_SCHED_DEVICE_GPU:
            return "gpu";
        case HALA_SCHED_DEVICE_STORAGE:
            return "storage";
        case HALA_SCHED_DEVICE_BACKGROUND:
            return "background";
        default:
            return "unknown";
    }
}

const char* hala_sched_device_link_kind_name(hala_sched_device_link_kind_t kind) {
    switch (kind) {
        case HALA_SCHED_DEVICE_LINK_NUMA:
            return "numa";
        case HALA_SCHED_DEVICE_LINK_PCIE:
            return "pcie";
        case HALA_SCHED_DEVICE_LINK_STORAGE_FABRIC:
            return "storage_fabric";
        case HALA_SCHED_DEVICE_LINK_SOFTWARE_QUEUE:
            return "software_queue";
        default:
            return "unknown";
    }
}

const char* hala_sched_benchmark_axis_name(hala_sched_benchmark_axis_t axis) {
    switch (axis) {
        case HALA_SCHED_BENCHMARK_CORRECTNESS:
            return "correctness";
        case HALA_SCHED_BENCHMARK_PERFORMANCE_CEILING:
            return "performance_ceiling";
        case HALA_SCHED_BENCHMARK_DEGRADATION_STABILITY:
            return "degradation_stability";
        default:
            return "unknown";
    }
}

static hala_status_t hala_sched_add_sample_task(
    hala_sched_graph_spec_t* graph,
    uint64_t task_id,
    const char* name,
    hala_sched_task_kind_t kind,
    hala_sched_executor_kind_t executor,
    uint32_t priority,
    uint32_t flags,
    uint32_t queue_hint,
    uint32_t affinity_group,
    int32_t preferred_numa_node,
    hala_sched_numa_policy_t memory_affinity_policy,
    double estimated_cost_us,
    double memory_bytes_hint,
    const char* diagnostic_tag,
    const char* user_tag,
    size_t* out_index)
{
    hala_sched_task_descriptor_t task;

    hala_sched_task_descriptor_init(&task, task_id, name, kind, executor);
    task.priority = priority;
    task.flags = flags;
    task.queue_hint = queue_hint;
    task.affinity_group = affinity_group;
    task.preferred_numa_node = preferred_numa_node;
    task.memory_affinity_policy = memory_affinity_policy;
    task.estimated_cost_us = estimated_cost_us;
    task.memory_bytes_hint = memory_bytes_hint;
    hala_sched_copy_string(task.diagnostic_tag, sizeof(task.diagnostic_tag), diagnostic_tag);
    hala_sched_copy_string(task.user_tag, sizeof(task.user_tag), user_tag);
    return hala_sched_graph_add_task(graph, &task, out_index);
}

static hala_status_t hala_sched_append_trace_named(
    hala_sched_trace_buffer_t* trace,
    uint64_t task_id,
    uint64_t related_ticket_id,
    hala_sched_trace_event_t event,
    hala_status_t status,
    int32_t worker_lane,
    int32_t device_slot,
    double value,
    const char* phase,
    const char* task_name)
{
    char message[HALA_SCHED_TRACE_MESSAGE_MAX];

    if (task_name == NULL || task_name[0] == '\0') {
        hala_sched_copy_string(message, sizeof(message), phase);
    } else {
        (void)snprintf(message, sizeof(message), "%s:%s", phase, task_name);
    }

    return hala_sched_trace_append(
        trace,
        task_id,
        related_ticket_id,
        event,
        status,
        worker_lane,
        device_slot,
        value,
        message);
}

static bool hala_sched_task_allows_degrade(const hala_sched_task_descriptor_t* task) {
    if (task == NULL) {
        return false;
    }
    return (task->flags & HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE) != 0u;
}

static bool hala_sched_task_has_retry_gate_dependency(
    const hala_sched_graph_spec_t* graph,
    size_t task_index)
{
    size_t dependency_index;

    if (graph == NULL) {
        return false;
    }
    for (dependency_index = 0u; dependency_index < graph->dependency_count; ++dependency_index) {
        const hala_sched_dependency_t* dependency = &graph->dependencies[dependency_index];

        if (dependency->parent_index == task_index &&
            (dependency->flags & HALA_SCHED_EDGE_FLAG_RETRY_GATE) != 0u) {
            return true;
        }
    }
    return false;
}

void hala_sched_task_descriptor_init(
    hala_sched_task_descriptor_t* task,
    uint64_t task_id,
    const char* name,
    hala_sched_task_kind_t kind,
    hala_sched_executor_kind_t executor)
{
    if (task == NULL) {
        return;
    }

    memset(task, 0, sizeof(*task));
    task->task_id = task_id;
    task->kind = kind;
    task->executor = executor;
    task->state = HALA_SCHED_TASK_STATE_DECLARED;
    task->queue_hint = UINT32_MAX;
    task->affinity_group = UINT32_MAX;
    task->preferred_numa_node = -1;
    task->retry_budget = 1u;
    task->memory_affinity_policy = HALA_SCHED_NUMA_NONE;
    hala_sched_copy_string(task->name, sizeof(task->name), name);
    hala_sched_copy_string(task->object_type, sizeof(task->object_type), "hala.task_descriptor");
    hala_sched_copy_string(task->diagnostic_tag, sizeof(task->diagnostic_tag), "foundation-freeze");
}

void hala_sched_dependency_init(
    hala_sched_dependency_t* dependency,
    uint64_t dependency_id,
    uint32_t parent_index,
    uint32_t child_index,
    uint32_t flags,
    const char* label)
{
    if (dependency == NULL) {
        return;
    }

    memset(dependency, 0, sizeof(*dependency));
    dependency->dependency_id = dependency_id;
    dependency->parent_index = parent_index;
    dependency->child_index = child_index;
    dependency->flags = flags;
    hala_sched_copy_string(dependency->label, sizeof(dependency->label), label);
}

hala_status_t hala_sched_graph_spec_init(
    hala_sched_graph_spec_t* graph,
    hala_sched_task_descriptor_t* tasks,
    size_t task_capacity,
    hala_sched_dependency_t* dependencies,
    size_t dependency_capacity,
    uint64_t graph_id,
    const char* graph_name)
{
    if (graph == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (task_capacity > 0u && tasks == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (dependency_capacity > 0u && dependencies == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(graph, 0, sizeof(*graph));
    graph->schema_version = HALA_SCHED_SCHEMA_VERSION;
    graph->freeze_stage = HALA_SCHED_STAGE_FOUNDATION_FREEZE;
    graph->graph_id = graph_id;
    graph->tasks = tasks;
    graph->task_capacity = task_capacity;
    graph->dependencies = dependencies;
    graph->dependency_capacity = dependency_capacity;
    hala_sched_copy_string(graph->object_type, sizeof(graph->object_type), "hala.task_graph_spec");
    hala_sched_copy_string(graph->graph_name, sizeof(graph->graph_name), graph_name);
    hala_sched_copy_string(graph->runtime_contract, sizeof(graph->runtime_contract), "hala.runtime.v1");
    hala_sched_copy_string(graph->error_contract, sizeof(graph->error_contract), "hala.error.v1");
    return HALA_OK;
}

void hala_sched_graph_spec_reset(hala_sched_graph_spec_t* graph) {
    if (graph == NULL) {
        return;
    }
    graph->task_count = 0u;
    graph->dependency_count = 0u;
}

hala_status_t hala_sched_graph_add_task(
    hala_sched_graph_spec_t* graph,
    const hala_sched_task_descriptor_t* task,
    size_t* out_index)
{
    hala_sched_task_descriptor_t copy;
    size_t index;

    if (out_index != NULL) {
        *out_index = 0u;
    }
    if (graph == NULL || task == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (graph->task_count >= graph->task_capacity) {
        return HALA_SCHED_STATUS_CAPACITY_EXCEEDED;
    }

    copy = *task;
    if (copy.task_id == 0u) {
        copy.task_id = (uint64_t)(graph->task_count + 1u);
    }
    for (index = 0u; index < graph->task_count; ++index) {
        if (graph->tasks[index].task_id == copy.task_id) {
            return HALA_SCHED_STATUS_DUPLICATE_ID;
        }
    }
    if (copy.name[0] == '\0') {
        (void)snprintf(copy.name, sizeof(copy.name), "task_%llu", (unsigned long long)copy.task_id);
    }
    if (copy.object_type[0] == '\0') {
        hala_sched_copy_string(copy.object_type, sizeof(copy.object_type), "hala.task_descriptor");
    }
    if (copy.diagnostic_tag[0] == '\0') {
        hala_sched_copy_string(copy.diagnostic_tag, sizeof(copy.diagnostic_tag), "foundation-freeze");
    }
    if (copy.user_tag[0] == '\0') {
        hala_sched_copy_string(copy.user_tag, sizeof(copy.user_tag), graph->graph_name);
    }
    if (copy.retry_budget == 0u) {
        copy.retry_budget = 1u;
    }

    graph->tasks[graph->task_count] = copy;
    if (out_index != NULL) {
        *out_index = graph->task_count;
    }
    graph->task_count += 1u;
    return HALA_OK;
}

hala_status_t hala_sched_graph_add_dependency(
    hala_sched_graph_spec_t* graph,
    uint32_t parent_index,
    uint32_t child_index,
    uint32_t flags,
    const char* label,
    size_t* out_index)
{
    hala_sched_dependency_t dependency;
    size_t index;

    if (out_index != NULL) {
        *out_index = 0u;
    }
    if (graph == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (graph->dependency_count >= graph->dependency_capacity) {
        return HALA_SCHED_STATUS_CAPACITY_EXCEEDED;
    }
    if (parent_index >= graph->task_count || child_index >= graph->task_count || parent_index == child_index) {
        return HALA_SCHED_STATUS_INVALID_EDGE;
    }
    if (!hala_sched_dependency_flags_valid(flags)) {
        return HALA_SCHED_STATUS_INVALID_EDGE;
    }
    for (index = 0u; index < graph->dependency_count; ++index) {
        if (graph->dependencies[index].parent_index == parent_index &&
            graph->dependencies[index].child_index == child_index) {
            return HALA_SCHED_STATUS_INVALID_EDGE;
        }
    }

    hala_sched_dependency_init(
        &dependency,
        (uint64_t)(graph->dependency_count + 1u),
        parent_index,
        child_index,
        flags,
        label);
    if (dependency.label[0] == '\0') {
        hala_sched_copy_string(dependency.label, sizeof(dependency.label), "depends_on");
    }

    graph->dependencies[graph->dependency_count] = dependency;
    if (out_index != NULL) {
        *out_index = graph->dependency_count;
    }
    graph->dependency_count += 1u;
    return HALA_OK;
}

int32_t hala_sched_graph_find_task(
    const hala_sched_graph_spec_t* graph,
    uint64_t task_id)
{
    size_t index;

    if (graph == NULL) {
        return -1;
    }
    for (index = 0u; index < graph->task_count; ++index) {
        if (graph->tasks[index].task_id == task_id) {
            return (int32_t)index;
        }
    }
    return -1;
}

hala_status_t hala_sched_graph_validate(
    const hala_sched_graph_spec_t* graph,
    hala_sched_graph_snapshot_t* snapshot)
{
    size_t task_index;
    size_t other_task_index;
    size_t dependency_index;
    size_t other_dependency_index;

    if (graph == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (graph->schema_version != HALA_SCHED_SCHEMA_VERSION ||
        graph->freeze_stage != HALA_SCHED_STAGE_FOUNDATION_FREEZE ||
        graph->object_type[0] == '\0' ||
        graph->graph_name[0] == '\0' ||
        graph->runtime_contract[0] == '\0' ||
        graph->error_contract[0] == '\0') {
        return HALA_SCHED_STATUS_INVALID_GRAPH;
    }
    if (graph->task_count > graph->task_capacity || graph->dependency_count > graph->dependency_capacity) {
        return HALA_SCHED_STATUS_INVALID_GRAPH;
    }
    if (graph->task_count > 0u && graph->tasks == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (graph->dependency_count > 0u && graph->dependencies == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    hala_sched_snapshot_reset(snapshot, graph);
    if (snapshot != NULL) {
        snapshot->dependency_count = (uint32_t)graph->dependency_count;
    }

    for (task_index = 0u; task_index < graph->task_count; ++task_index) {
        const hala_sched_task_descriptor_t* task = &graph->tasks[task_index];
        if (task->task_id == 0u || task->name[0] == '\0' ||
            task->estimated_cost_us <= 0.0 ||
            task->diagnostic_tag[0] == '\0') {
            return HALA_SCHED_STATUS_INVALID_GRAPH;
        }
        if (task->preferred_numa_node < -1 ||
            !hala_sched_numa_policy_valid(task->memory_affinity_policy) ||
            (task->memory_affinity_policy == HALA_SCHED_NUMA_STRICT &&
             task->preferred_numa_node < 0)) {
            return HALA_SCHED_STATUS_INVALID_GRAPH;
        }
        if (!hala_sched_executor_matches(task->kind, task->executor)) {
            return HALA_SCHED_STATUS_INVALID_GRAPH;
        }

        for (other_task_index = task_index + 1u; other_task_index < graph->task_count; ++other_task_index) {
            if (task->task_id == graph->tasks[other_task_index].task_id) {
                return HALA_SCHED_STATUS_DUPLICATE_ID;
            }
        }

        hala_sched_snapshot_track_task(snapshot, task);
    }

    for (dependency_index = 0u; dependency_index < graph->dependency_count; ++dependency_index) {
        const hala_sched_dependency_t* dependency = &graph->dependencies[dependency_index];
        if (dependency->parent_index >= graph->task_count ||
            dependency->child_index >= graph->task_count ||
            dependency->parent_index == dependency->child_index ||
            !hala_sched_dependency_flags_valid(dependency->flags)) {
            return HALA_SCHED_STATUS_INVALID_EDGE;
        }

        for (other_dependency_index = dependency_index + 1u;
             other_dependency_index < graph->dependency_count;
             ++other_dependency_index) {
            const hala_sched_dependency_t* other = &graph->dependencies[other_dependency_index];
            if (dependency->parent_index == other->parent_index &&
                dependency->child_index == other->child_index) {
                return HALA_SCHED_STATUS_INVALID_EDGE;
            }
        }
    }

    if (snapshot != NULL) {
        if ((snapshot->cpu_task_count > 0u && snapshot->gpu_task_count > 0u) ||
            (snapshot->cpu_task_count > 0u && snapshot->io_task_count > 0u) ||
            (snapshot->gpu_task_count > 0u && snapshot->io_task_count > 0u) ||
            (snapshot->background_task_count > 0u && snapshot->cpu_task_count > 0u)) {
            snapshot->diagnostic_flags |= HALA_SCHED_DIAG_MIXED_EXECUTION;
        }
        if (snapshot->gpu_task_count > 0u &&
            (snapshot->cpu_task_count > 0u || snapshot->io_task_count > 0u || snapshot->background_task_count > 0u)) {
            snapshot->diagnostic_flags |= HALA_SCHED_DIAG_HAS_CROSS_DEVICE;
        }
    }

    return HALA_OK;
}

hala_status_t hala_sched_graph_snapshot_build(
    const hala_sched_graph_spec_t* graph,
    hala_sched_graph_snapshot_t* snapshot)
{
    return hala_sched_graph_topology_build(graph, NULL, 0u, NULL, snapshot);
}

hala_status_t hala_sched_graph_load_acceptance_sample(
    hala_sched_graph_spec_t* graph,
    const char* sample_name)
{
    hala_status_t status;
    const char* workflow_name;

    if (graph == NULL || sample_name == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    hala_sched_graph_spec_reset(graph);
    graph->schema_version = HALA_SCHED_SCHEMA_VERSION;
    graph->freeze_stage = HALA_SCHED_STAGE_FOUNDATION_FREEZE;
    hala_sched_copy_string(graph->object_type, sizeof(graph->object_type), "hala.task_graph_spec");
    hala_sched_copy_string(graph->runtime_contract, sizeof(graph->runtime_contract), "hala.runtime.v1");
    hala_sched_copy_string(graph->error_contract, sizeof(graph->error_contract), "hala.error.v1");

    if (hala_sched_string_equals(sample_name, "desktop_research_batch")) {
        graph->graph_id = 2001u;
        workflow_name = "desktop_research_batch";
        hala_sched_copy_string(graph->graph_name, sizeof(graph->graph_name), workflow_name);

        status = hala_sched_add_sample_task(
            graph, 1u, "load_snapshot",
            HALA_SCHED_TASK_KIND_IO, HALA_SCHED_EXECUTOR_IO_QUEUE,
            7u, HALA_SCHED_TASK_FLAG_DETERMINISTIC,
            UINT32_MAX, UINT32_MAX, 0, HALA_SCHED_NUMA_PREFER_LOCAL,
            1800.0, 16777216.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_add_sample_task(
            graph, 2u, "prepare_cpu_tiles",
            HALA_SCHED_TASK_KIND_CPU, HALA_SCHED_EXECUTOR_THREAD_POOL,
            6u, 0u,
            UINT32_MAX, 0u, 0, HALA_SCHED_NUMA_PREFER_LOCAL,
            9200.0, 33554432.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_add_sample_task(
            graph, 3u, "submit_gpu_batch",
            HALA_SCHED_TASK_KIND_GPU, HALA_SCHED_EXECUTOR_GPU_QUEUE,
            8u, HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE,
            0u, UINT32_MAX, 1, HALA_SCHED_NUMA_INTERLEAVE,
            13000.0, 25165824.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_add_sample_task(
            graph, 4u, "write_report",
            HALA_SCHED_TASK_KIND_BACKGROUND, HALA_SCHED_EXECUTOR_BACKGROUND,
            3u, HALA_SCHED_TASK_FLAG_LONG_RUNNING,
            UINT32_MAX, UINT32_MAX, -1, HALA_SCHED_NUMA_NONE,
            2400.0, 2097152.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_graph_add_dependency(graph, 0u, 1u, HALA_SCHED_EDGE_FLAG_DATA, "load_to_cpu", NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_graph_add_dependency(graph, 1u, 2u, HALA_SCHED_EDGE_FLAG_DATA, "cpu_to_gpu", NULL);
        if (status != HALA_OK) {
            return status;
        }
        return hala_sched_graph_add_dependency(graph, 2u, 3u, HALA_SCHED_EDGE_FLAG_CONTROL, "gpu_to_report", NULL);
    }

    if (hala_sched_string_equals(sample_name, "interactive_realtime_analysis")) {
        graph->graph_id = 2002u;
        workflow_name = "interactive_realtime_analysis";
        hala_sched_copy_string(graph->graph_name, sizeof(graph->graph_name), workflow_name);

        status = hala_sched_add_sample_task(
            graph, 11u, "read_viewport",
            HALA_SCHED_TASK_KIND_IO, HALA_SCHED_EXECUTOR_IO_QUEUE,
            8u, HALA_SCHED_TASK_FLAG_REALTIME | HALA_SCHED_TASK_FLAG_DETERMINISTIC,
            UINT32_MAX, UINT32_MAX, 0, HALA_SCHED_NUMA_PREFER_LOCAL,
            600.0, 4194304.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_add_sample_task(
            graph, 12u, "compute_preview",
            HALA_SCHED_TASK_KIND_CPU, HALA_SCHED_EXECUTOR_THREAD_POOL,
            9u, HALA_SCHED_TASK_FLAG_REALTIME | HALA_SCHED_TASK_FLAG_DETERMINISTIC,
            UINT32_MAX, 0u, 0, HALA_SCHED_NUMA_STRICT,
            3400.0, 12582912.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_add_sample_task(
            graph, 13u, "submit_preview_gpu",
            HALA_SCHED_TASK_KIND_GPU, HALA_SCHED_EXECUTOR_GPU_QUEUE,
            10u, HALA_SCHED_TASK_FLAG_REALTIME | HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE,
            1u, UINT32_MAX, 0, HALA_SCHED_NUMA_PREFER_LOCAL,
            5200.0, 8388608.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_graph_add_dependency(graph, 0u, 1u, HALA_SCHED_EDGE_FLAG_DATA, "viewport_to_preview", NULL);
        if (status != HALA_OK) {
            return status;
        }
        return hala_sched_graph_add_dependency(
            graph, 1u, 2u, HALA_SCHED_EDGE_FLAG_DEVICE_FENCE, "preview_to_gpu", NULL);
    }

    if (hala_sched_string_equals(sample_name, "gpu_submission_recovery")) {
        graph->graph_id = 2003u;
        workflow_name = "gpu_submission_recovery";
        hala_sched_copy_string(graph->graph_name, sizeof(graph->graph_name), workflow_name);

        status = hala_sched_add_sample_task(
            graph, 21u, "drain_gpu_queue",
            HALA_SCHED_TASK_KIND_GPU, HALA_SCHED_EXECUTOR_GPU_QUEUE,
            10u, HALA_SCHED_TASK_FLAG_DETERMINISTIC,
            0u, UINT32_MAX, 1, HALA_SCHED_NUMA_PREFER_LOCAL,
            4100.0, 8388608.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_add_sample_task(
            graph, 22u, "rebuild_cpu_replay",
            HALA_SCHED_TASK_KIND_CPU, HALA_SCHED_EXECUTOR_THREAD_POOL,
            9u, HALA_SCHED_TASK_FLAG_ALLOW_DEGRADE | HALA_SCHED_TASK_FLAG_LONG_RUNNING,
            UINT32_MAX, 1u, 1, HALA_SCHED_NUMA_STRICT,
            7800.0, 16777216.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_add_sample_task(
            graph, 23u, "archive_recovery_log",
            HALA_SCHED_TASK_KIND_BACKGROUND, HALA_SCHED_EXECUTOR_BACKGROUND,
            4u, 0u,
            UINT32_MAX, UINT32_MAX, -1, HALA_SCHED_NUMA_NONE,
            1700.0, 2097152.0,
            "foundation-freeze", workflow_name, NULL);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_graph_add_dependency(graph, 0u, 1u, HALA_SCHED_EDGE_FLAG_RETRY_GATE, "gpu_to_replay", NULL);
        if (status != HALA_OK) {
            return status;
        }
        return hala_sched_graph_add_dependency(graph, 1u, 2u, HALA_SCHED_EDGE_FLAG_CONTROL, "replay_to_archive", NULL);
    }

    return HALA_ERR_INVALID_ARG;
}

hala_status_t hala_sched_graph_topology_build(
    const hala_sched_graph_spec_t* graph,
    hala_sched_topology_entry_t* entries,
    size_t entry_capacity,
    size_t* out_entry_count,
    hala_sched_graph_snapshot_t* snapshot)
{
    hala_sched_graph_snapshot_t local_snapshot;
    hala_sched_graph_snapshot_t* active_snapshot;
    uint32_t* indegree;
    uint32_t* original_indegree;
    uint32_t* fanout;
    uint32_t* depth;
    uint32_t* layer_widths;
    uint32_t lane_cursor[4];
    double* critical_cost;
    bool* scheduled;
    size_t task_count;
    size_t dependency_index;
    size_t order_index;
    hala_status_t status;

    if (out_entry_count != NULL) {
        *out_entry_count = 0u;
    }
    if (graph == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    active_snapshot = (snapshot != NULL) ? snapshot : &local_snapshot;
    status = hala_sched_graph_validate(graph, active_snapshot);
    if (status != HALA_OK) {
        return status;
    }

    task_count = graph->task_count;
    if (task_count == 0u) {
        return HALA_OK;
    }
    if (entries != NULL && entry_capacity < task_count) {
        return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
    }

    indegree = (uint32_t*)hala_calloc(task_count, sizeof(*indegree));
    original_indegree = (uint32_t*)hala_calloc(task_count, sizeof(*original_indegree));
    fanout = (uint32_t*)hala_calloc(task_count, sizeof(*fanout));
    depth = (uint32_t*)hala_calloc(task_count, sizeof(*depth));
    layer_widths = (uint32_t*)hala_calloc(task_count, sizeof(*layer_widths));
    critical_cost = (double*)hala_calloc(task_count, sizeof(*critical_cost));
    scheduled = (bool*)hala_calloc(task_count, sizeof(*scheduled));
    if (indegree == NULL || original_indegree == NULL || fanout == NULL ||
        depth == NULL || layer_widths == NULL || critical_cost == NULL || scheduled == NULL) {
        hala_free(indegree);
        hala_free(original_indegree);
        hala_free(fanout);
        hala_free(depth);
        hala_free(layer_widths);
        hala_free(critical_cost);
        hala_free(scheduled);
        return HALA_ERR_ALLOC;
    }

    for (dependency_index = 0u; dependency_index < graph->dependency_count; ++dependency_index) {
        const hala_sched_dependency_t* dependency = &graph->dependencies[dependency_index];
        indegree[dependency->child_index] += 1u;
        original_indegree[dependency->child_index] += 1u;
        fanout[dependency->parent_index] += 1u;
    }
    for (order_index = 0u; order_index < task_count; ++order_index) {
        critical_cost[order_index] = graph->tasks[order_index].estimated_cost_us;
    }
    memset(lane_cursor, 0, sizeof(lane_cursor));

    for (order_index = 0u; order_index < task_count; ++order_index) {
        size_t best_index = (size_t)(-1);
        size_t task_index;

        for (task_index = 0u; task_index < task_count; ++task_index) {
            if (scheduled[task_index] || indegree[task_index] != 0u) {
                continue;
            }
            if (best_index == (size_t)(-1) ||
                hala_sched_compare_ready(graph, task_index, best_index, depth) < 0) {
                best_index = task_index;
            }
        }

        if (best_index == (size_t)(-1)) {
            hala_free(indegree);
            hala_free(original_indegree);
            hala_free(fanout);
            hala_free(depth);
            hala_free(layer_widths);
            hala_free(critical_cost);
            hala_free(scheduled);
            return HALA_SCHED_STATUS_CYCLE_DETECTED;
        }

        scheduled[best_index] = true;
        layer_widths[depth[best_index]] += 1u;
        if (layer_widths[depth[best_index]] > active_snapshot->max_layer_width) {
            active_snapshot->max_layer_width = layer_widths[depth[best_index]];
        }
        if (depth[best_index] > active_snapshot->max_dependency_depth) {
            active_snapshot->max_dependency_depth = depth[best_index];
        }
        if (critical_cost[best_index] > active_snapshot->critical_path_cost_us) {
            active_snapshot->critical_path_cost_us = critical_cost[best_index];
        }

        if (entries != NULL) {
            const hala_sched_task_descriptor_t* task = &graph->tasks[best_index];
            int32_t lane = hala_sched_compute_lane(task, lane_cursor);

            memset(&entries[order_index], 0, sizeof(entries[order_index]));
            entries[order_index].task_id = task->task_id;
            entries[order_index].task_index = (uint32_t)best_index;
            entries[order_index].order_index = (uint32_t)order_index;
            entries[order_index].layer_index = depth[best_index];
            entries[order_index].dependency_count = original_indegree[best_index];
            entries[order_index].fanout_count = fanout[best_index];
            entries[order_index].suggested_lane = lane;
            entries[order_index].steal_domain = hala_sched_compute_steal_domain(task, lane);
            entries[order_index].preferred_numa_node = task->preferred_numa_node;
            entries[order_index].kind = task->kind;
            entries[order_index].executor = task->executor;
            entries[order_index].memory_affinity_policy = task->memory_affinity_policy;
            entries[order_index].priority = task->priority;
            entries[order_index].estimated_cost_us = task->estimated_cost_us;
            entries[order_index].critical_chain_cost_us = critical_cost[best_index];
            hala_sched_copy_string(entries[order_index].task_name, sizeof(entries[order_index].task_name), task->name);
        }

        for (dependency_index = 0u; dependency_index < graph->dependency_count; ++dependency_index) {
            const hala_sched_dependency_t* dependency = &graph->dependencies[dependency_index];
            if (dependency->parent_index == best_index) {
                const hala_sched_task_descriptor_t* child = &graph->tasks[dependency->child_index];
                double next_critical = critical_cost[best_index] + child->estimated_cost_us;

                if (depth[best_index] + 1u > depth[dependency->child_index]) {
                    depth[dependency->child_index] = depth[best_index] + 1u;
                }
                if (next_critical > critical_cost[dependency->child_index]) {
                    critical_cost[dependency->child_index] = next_critical;
                }
                if (indegree[dependency->child_index] > 0u) {
                    indegree[dependency->child_index] -= 1u;
                }
            }
        }
    }

    if (out_entry_count != NULL) {
        *out_entry_count = task_count;
    }

    hala_free(indegree);
    hala_free(original_indegree);
    hala_free(fanout);
    hala_free(depth);
    hala_free(layer_widths);
    hala_free(critical_cost);
    hala_free(scheduled);
    return HALA_OK;
}

void hala_sched_topology_chain_init(
    hala_sched_topology_chain_t* chain,
    hala_sched_topology_entry_t* entries,
    size_t entry_capacity,
    uint64_t graph_id,
    const char* graph_name)
{
    if (chain == NULL) {
        return;
    }

    memset(chain, 0, sizeof(*chain));
    chain->schema_version = HALA_SCHED_SCHEMA_VERSION;
    chain->freeze_stage = HALA_SCHED_STAGE_FOUNDATION_FREEZE;
    chain->graph_id = graph_id;
    chain->entries = entries;
    chain->entry_capacity = entry_capacity;
    hala_sched_copy_string(chain->object_type, sizeof(chain->object_type), "hala.scheduler_topology_chain");
    hala_sched_copy_string(chain->graph_name, sizeof(chain->graph_name), graph_name);
    hala_sched_copy_string(chain->version_trace, sizeof(chain->version_trace), "freeze.1");
    hala_sched_copy_string(chain->runtime_contract, sizeof(chain->runtime_contract), "hala.runtime.v1");
    hala_sched_copy_string(chain->error_contract, sizeof(chain->error_contract), "hala.error.v1");
}

void hala_sched_topology_chain_reset(hala_sched_topology_chain_t* chain) {
    if (chain == NULL) {
        return;
    }
    chain->entry_count = 0u;
}

hala_status_t hala_sched_graph_topology_chain_build(
    const hala_sched_graph_spec_t* graph,
    hala_sched_topology_chain_t* chain,
    hala_sched_graph_snapshot_t* snapshot)
{
    hala_sched_topology_entry_t* entries;
    size_t entry_capacity;
    size_t entry_count = 0u;
    hala_status_t status;

    if (graph == NULL || chain == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (chain->entry_capacity > 0u && chain->entries == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    entries = chain->entries;
    entry_capacity = chain->entry_capacity;
    hala_sched_topology_chain_init(chain, entries, entry_capacity, graph->graph_id, graph->graph_name);
    hala_sched_copy_string(chain->runtime_contract, sizeof(chain->runtime_contract), graph->runtime_contract);
    hala_sched_copy_string(chain->error_contract, sizeof(chain->error_contract), graph->error_contract);

    status = hala_sched_graph_topology_build(
        graph,
        chain->entries,
        chain->entry_capacity,
        &entry_count,
        snapshot);
    if (status != HALA_OK) {
        return status;
    }

    chain->entry_count = entry_count;
    return HALA_OK;
}

void hala_sched_thread_pool_template_init(
    hala_sched_thread_pool_template_t* template_out,
    const char* template_name,
    const char* workflow_name)
{
    if (template_out == NULL) {
        return;
    }

    memset(template_out, 0, sizeof(*template_out));
    template_out->schema_version = HALA_SCHED_SCHEMA_VERSION;
    template_out->min_threads = 1u;
    template_out->target_threads = 4u;
    template_out->max_threads = 8u;
    template_out->cpu_queue_capacity = 256u;
    template_out->io_queue_capacity = 64u;
    template_out->background_queue_capacity = 64u;
    template_out->io_submitters = 1u;
    template_out->background_max_workers = 1u;
    template_out->steal_batch_size = 4u;
    template_out->spin_limit = 2048u;
    template_out->numa_node_count = 1u;
    template_out->reserved_gpu_submitters = 1u;
    template_out->degradation_step_count = 0u;
    template_out->realtime_budget_us = 5000u;
    template_out->allow_cross_node_steal = false;
    template_out->numa_policy = HALA_SCHED_NUMA_PREFER_LOCAL;
    hala_sched_copy_string(template_out->object_type, sizeof(template_out->object_type), "hala.thread_pool_config_template");
    hala_sched_copy_string(template_out->template_name, sizeof(template_out->template_name), template_name);
    hala_sched_copy_string(template_out->workflow_name, sizeof(template_out->workflow_name), workflow_name);
    hala_sched_copy_string(template_out->degradation_policy, sizeof(template_out->degradation_policy), "drop_to_cpu_then_reduce_parallelism");
    hala_sched_copy_string(template_out->gpu_fallback, sizeof(template_out->gpu_fallback), "cpu_replay");
    hala_sched_copy_string(template_out->version_trace, sizeof(template_out->version_trace), "freeze.1");
    hala_sched_thread_pool_template_set_degradation_steps(
        template_out,
        template_out->io_submitters,
        template_out->background_max_workers,
        template_out->allow_cross_node_steal,
        template_out->gpu_fallback,
        "keep graph correctness",
        "reduce worker lanes",
        "fallback gpu work to cpu replay");
}

void hala_sched_thread_pool_template_desktop_batch(
    hala_sched_thread_pool_template_t* template_out)
{
    hala_sched_thread_pool_template_init(template_out, "desktop_research_batch", "desktop_research_batch");
    if (template_out == NULL) {
        return;
    }
    template_out->min_threads = 4u;
    template_out->target_threads = 12u;
    template_out->max_threads = 24u;
    template_out->cpu_queue_capacity = 2048u;
    template_out->io_queue_capacity = 256u;
    template_out->background_queue_capacity = 128u;
    template_out->steal_batch_size = 16u;
    template_out->spin_limit = 4096u;
    template_out->numa_node_count = 2u;
    template_out->reserved_gpu_submitters = 2u;
    template_out->realtime_budget_us = 25000u;
    template_out->numa_policy = HALA_SCHED_NUMA_PREFER_LOCAL;
    hala_sched_copy_string(template_out->degradation_policy, sizeof(template_out->degradation_policy), "prefer_cpu_batch_fallback_then_reduce_lane_width");
    hala_sched_thread_pool_template_set_degradation_steps(
        template_out,
        2u,
        4u,
        true,
        "cpu_replay",
        "keep batch graph correctness",
        "reduce cpu lane width",
        "fallback gpu work to cpu replay");
}

void hala_sched_thread_pool_template_interactive_analysis(
    hala_sched_thread_pool_template_t* template_out)
{
    hala_sched_thread_pool_template_init(template_out, "interactive_realtime_analysis", "interactive_realtime_analysis");
    if (template_out == NULL) {
        return;
    }
    template_out->min_threads = 2u;
    template_out->target_threads = 6u;
    template_out->max_threads = 12u;
    template_out->cpu_queue_capacity = 512u;
    template_out->io_queue_capacity = 96u;
    template_out->background_queue_capacity = 48u;
    template_out->steal_batch_size = 2u;
    template_out->spin_limit = 1024u;
    template_out->numa_node_count = 1u;
    template_out->reserved_gpu_submitters = 1u;
    template_out->realtime_budget_us = 8000u;
    template_out->numa_policy = HALA_SCHED_NUMA_PREFER_LOCAL;
    hala_sched_copy_string(template_out->degradation_policy, sizeof(template_out->degradation_policy), "disable_cross_socket_steal_then_run_inline_for_realtime_path");
    hala_sched_thread_pool_template_set_degradation_steps(
        template_out,
        1u,
        2u,
        false,
        "inline_preview_then_cpu_replay",
        "disable cross socket steal",
        "keep realtime tasks local",
        "run preview path inline");
}

void hala_sched_thread_pool_template_gpu_submission(
    hala_sched_thread_pool_template_t* template_out)
{
    hala_sched_thread_pool_template_init(template_out, "gpu_submission_recovery", "gpu_submission_recovery");
    if (template_out == NULL) {
        return;
    }
    template_out->min_threads = 3u;
    template_out->target_threads = 8u;
    template_out->max_threads = 16u;
    template_out->cpu_queue_capacity = 768u;
    template_out->io_queue_capacity = 128u;
    template_out->background_queue_capacity = 64u;
    template_out->steal_batch_size = 8u;
    template_out->spin_limit = 3072u;
    template_out->numa_node_count = 2u;
    template_out->reserved_gpu_submitters = 3u;
    template_out->realtime_budget_us = 12000u;
    template_out->numa_policy = HALA_SCHED_NUMA_INTERLEAVE;
    hala_sched_copy_string(template_out->degradation_policy, sizeof(template_out->degradation_policy), "keep_gpu_submitters_alive_then_fallback_to_cpu_replay");
    hala_sched_thread_pool_template_set_degradation_steps(
        template_out,
        2u,
        3u,
        true,
        "keep_submitters_alive_then_cpu_replay",
        "preserve recovery ordering",
        "keep gpu diagnostics complete",
        "drop to cpu replay only after queue drain");
}

hala_status_t hala_sched_thread_pool_template_from_workflow(
    hala_sched_thread_pool_template_t* template_out,
    const char* workflow_name)
{
    if (template_out == NULL || workflow_name == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (hala_sched_string_equals(workflow_name, "desktop_research_batch")) {
        hala_sched_thread_pool_template_desktop_batch(template_out);
        return HALA_OK;
    }
    if (hala_sched_string_equals(workflow_name, "interactive_realtime_analysis")) {
        hala_sched_thread_pool_template_interactive_analysis(template_out);
        return HALA_OK;
    }
    if (hala_sched_string_equals(workflow_name, "gpu_submission_recovery")) {
        hala_sched_thread_pool_template_gpu_submission(template_out);
        return HALA_OK;
    }
    return HALA_ERR_INVALID_ARG;
}

void hala_sched_device_capability_init(
    hala_sched_device_capability_t* capability,
    uint64_t capability_id,
    hala_sched_device_class_t device_class,
    const char* device_name,
    const char* backend_name)
{
    if (capability == NULL) {
        return;
    }

    memset(capability, 0, sizeof(*capability));
    capability->capability_id = capability_id;
    capability->device_class = device_class;
    capability->revision = 1u;
    capability->numa_node = -1;
    capability->queue_slots = 1u;
    capability->compute_units = 1u;
    capability->last_status = HALA_OK;
    capability->last_failure_code = HALA_OK;
    hala_sched_copy_string(capability->device_name, sizeof(capability->device_name), device_name);
    hala_sched_copy_string(capability->backend_name, sizeof(capability->backend_name), backend_name);
    hala_sched_copy_string(capability->driver_version, sizeof(capability->driver_version), "frozen");
    hala_sched_copy_string(capability->capability_version, sizeof(capability->capability_version), "1.0.0");
    hala_sched_copy_string(capability->version_trace, sizeof(capability->version_trace), "freeze.1");
    hala_sched_copy_string(capability->probe_source, sizeof(capability->probe_source), "foundation-freeze");
    hala_sched_copy_string(capability->diagnostic_record, sizeof(capability->diagnostic_record), "foundation-freeze");
    hala_sched_copy_string(capability->last_failure_message, sizeof(capability->last_failure_message), "none");
}

hala_status_t hala_sched_device_catalog_init(
    hala_sched_device_catalog_t* catalog,
    hala_sched_device_capability_t* devices,
    size_t device_capacity,
    const char* catalog_name)
{
    if (catalog == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (device_capacity > 0u && devices == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(catalog, 0, sizeof(*catalog));
    catalog->schema_version = HALA_SCHED_SCHEMA_VERSION;
    catalog->catalog_revision = 1u;
    catalog->devices = devices;
    catalog->device_capacity = device_capacity;
    hala_sched_copy_string(catalog->object_type, sizeof(catalog->object_type), "hala.device_capability_catalog");
    hala_sched_copy_string(catalog->catalog_name, sizeof(catalog->catalog_name), catalog_name);
    hala_sched_copy_string(catalog->metadata_version, sizeof(catalog->metadata_version), "1.0.0");
    hala_sched_copy_string(catalog->diagnostic_session, sizeof(catalog->diagnostic_session), "foundation-freeze");
    hala_sched_copy_string(catalog->version_trace, sizeof(catalog->version_trace), "freeze.1");
    hala_sched_copy_string(catalog->catalog_trace_id, sizeof(catalog->catalog_trace_id), "sched.device.catalog.freeze.1");
    hala_sched_copy_string(catalog->provenance, sizeof(catalog->provenance), "hala.parallel.scheduler.foundation");
    hala_sched_copy_string(catalog->runtime_contract, sizeof(catalog->runtime_contract), "hala.runtime.v1");
    hala_sched_copy_string(catalog->error_contract, sizeof(catalog->error_contract), "hala.error.v1");
    return HALA_OK;
}

void hala_sched_device_catalog_reset(hala_sched_device_catalog_t* catalog) {
    if (catalog == NULL) {
        return;
    }
    catalog->device_count = 0u;
    catalog->catalog_revision += 1u;
}

hala_status_t hala_sched_device_catalog_add(
    hala_sched_device_catalog_t* catalog,
    const hala_sched_device_capability_t* capability,
    size_t* out_index)
{
    size_t index;

    if (out_index != NULL) {
        *out_index = 0u;
    }
    if (catalog == NULL || capability == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (capability->capability_id == 0u ||
        capability->device_name[0] == '\0' ||
        capability->backend_name[0] == '\0' ||
        capability->capability_version[0] == '\0' ||
        capability->version_trace[0] == '\0' ||
        capability->probe_source[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (catalog->device_count >= catalog->device_capacity) {
        return HALA_SCHED_STATUS_CAPACITY_EXCEEDED;
    }

    for (index = 0u; index < catalog->device_count; ++index) {
        if (catalog->devices[index].capability_id == capability->capability_id) {
            return HALA_SCHED_STATUS_DUPLICATE_ID;
        }
    }

    catalog->devices[catalog->device_count] = *capability;
    if (out_index != NULL) {
        *out_index = catalog->device_count;
    }
    catalog->device_count += 1u;
    catalog->catalog_revision += 1u;
    return HALA_OK;
}

int32_t hala_sched_device_catalog_find(
    const hala_sched_device_catalog_t* catalog,
    uint64_t capability_id)
{
    size_t index;

    if (catalog == NULL) {
        return -1;
    }
    for (index = 0u; index < catalog->device_count; ++index) {
        if (catalog->devices[index].capability_id == capability_id) {
            return (int32_t)index;
        }
    }
    return -1;
}

hala_status_t hala_sched_device_catalog_seed_foundation(
    hala_sched_device_catalog_t* catalog)
{
    hala_sched_device_capability_t capability;
    hala_status_t status;

    if (catalog == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    hala_sched_device_catalog_reset(catalog);

    hala_sched_device_capability_init(&capability, 1u, HALA_SCHED_DEVICE_CPU, "host-cpu-0", "native");
    capability.revision = 1u;
    capability.numa_node = 0;
    capability.queue_slots = 12u;
    capability.compute_units = 12u;
    capability.memory_bytes = 34359738368u;
    capability.last_probe_unix_us = 0u;
    hala_sched_copy_string(capability.driver_version, sizeof(capability.driver_version), "os");
    hala_sched_copy_string(capability.probe_source, sizeof(capability.probe_source), "native.cpu_isa");
    hala_sched_copy_string(capability.diagnostic_record, sizeof(capability.diagnostic_record), "avx2 baseline ready");
    hala_sched_copy_string(capability.last_failure_message, sizeof(capability.last_failure_message), "none");
    status = hala_sched_device_catalog_add(catalog, &capability, NULL);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_device_capability_init(&capability, 2u, HALA_SCHED_DEVICE_GPU, "gpu-0", "hala-gpu");
    capability.revision = 1u;
    capability.numa_node = -1;
    capability.queue_slots = 2u;
    capability.compute_units = 80u;
    capability.memory_bytes = 25769803776u;
    capability.last_probe_unix_us = 0u;
    hala_sched_copy_string(capability.driver_version, sizeof(capability.driver_version), "frozen");
    hala_sched_copy_string(capability.probe_source, sizeof(capability.probe_source), "gpu.queue.discovery");
    hala_sched_copy_string(capability.diagnostic_record, sizeof(capability.diagnostic_record), "submission queue available");
    hala_sched_copy_string(capability.last_failure_message, sizeof(capability.last_failure_message), "none");
    status = hala_sched_device_catalog_add(catalog, &capability, NULL);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_device_capability_init(&capability, 3u, HALA_SCHED_DEVICE_STORAGE, "nvme-0", "hala-io");
    capability.revision = 1u;
    capability.numa_node = 0;
    capability.queue_slots = 4u;
    capability.compute_units = 1u;
    capability.memory_bytes = 1099511627776u;
    capability.last_probe_unix_us = 0u;
    hala_sched_copy_string(capability.driver_version, sizeof(capability.driver_version), "os");
    hala_sched_copy_string(capability.probe_source, sizeof(capability.probe_source), "io.queue.discovery");
    hala_sched_copy_string(capability.diagnostic_record, sizeof(capability.diagnostic_record), "pinned io queue available");
    hala_sched_copy_string(capability.last_failure_message, sizeof(capability.last_failure_message), "none");
    status = hala_sched_device_catalog_add(catalog, &capability, NULL);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_device_capability_init(
        &capability,
        4u,
        HALA_SCHED_DEVICE_BACKGROUND,
        "background-workers",
        "hala-background");
    capability.revision = 1u;
    capability.numa_node = -1;
    capability.queue_slots = 4u;
    capability.compute_units = 4u;
    capability.memory_bytes = 4294967296u;
    capability.last_probe_unix_us = 0u;
    hala_sched_copy_string(capability.driver_version, sizeof(capability.driver_version), "frozen");
    hala_sched_copy_string(capability.probe_source, sizeof(capability.probe_source), "background.queue.discovery");
    hala_sched_copy_string(capability.diagnostic_record, sizeof(capability.diagnostic_record), "background archive lane ready");
    hala_sched_copy_string(capability.last_failure_message, sizeof(capability.last_failure_message), "none");
    return hala_sched_device_catalog_add(catalog, &capability, NULL);
}

void hala_sched_device_topology_snapshot_init(
    hala_sched_device_topology_snapshot_t* snapshot,
    hala_sched_device_capability_t* nodes,
    size_t node_capacity,
    hala_sched_device_topology_link_t* links,
    size_t link_capacity,
    const char* snapshot_name)
{
    if (snapshot == NULL) {
        return;
    }

    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->schema_version = HALA_SCHED_SCHEMA_VERSION;
    snapshot->snapshot_revision = 1u;
    snapshot->nodes = nodes;
    snapshot->node_capacity = node_capacity;
    snapshot->links = links;
    snapshot->link_capacity = link_capacity;
    hala_sched_copy_string(snapshot->object_type, sizeof(snapshot->object_type), "hala.device_topology_snapshot");
    hala_sched_copy_string(snapshot->snapshot_name, sizeof(snapshot->snapshot_name), snapshot_name);
    hala_sched_copy_string(snapshot->metadata_version, sizeof(snapshot->metadata_version), "1.0.0");
    hala_sched_copy_string(snapshot->diagnostic_session, sizeof(snapshot->diagnostic_session), "foundation-freeze");
    hala_sched_copy_string(snapshot->version_trace, sizeof(snapshot->version_trace), "freeze.1");
    hala_sched_copy_string(snapshot->encoding, sizeof(snapshot->encoding), "utf-8");
    hala_sched_copy_string(snapshot->node_index_unit, sizeof(snapshot->node_index_unit), "numa_node_index");
    hala_sched_copy_string(snapshot->bandwidth_unit, sizeof(snapshot->bandwidth_unit), "gbps");
    hala_sched_copy_string(snapshot->latency_unit, sizeof(snapshot->latency_unit), "ns");
    hala_sched_copy_string(snapshot->numeric_precision, sizeof(snapshot->numeric_precision), "float64");
    hala_sched_copy_string(snapshot->runtime_contract, sizeof(snapshot->runtime_contract), "hala.runtime.v1");
    hala_sched_copy_string(snapshot->error_contract, sizeof(snapshot->error_contract), "hala.error.v1");
}

void hala_sched_device_topology_snapshot_reset(
    hala_sched_device_topology_snapshot_t* snapshot)
{
    if (snapshot == NULL) {
        return;
    }
    snapshot->node_count = 0u;
    snapshot->link_count = 0u;
}

hala_status_t hala_sched_device_topology_snapshot_build(
    const hala_sched_device_catalog_t* catalog,
    hala_sched_device_topology_snapshot_t* snapshot)
{
    hala_sched_device_capability_t* nodes;
    size_t node_capacity;
    hala_sched_device_topology_link_t* links;
    size_t link_capacity;
    size_t anchor_index = 0u;
    size_t node_index;
    size_t link_index = 0u;
    size_t required_links;

    if (catalog == NULL || snapshot == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (catalog->catalog_name[0] == '\0' ||
        catalog->metadata_version[0] == '\0' ||
        catalog->diagnostic_session[0] == '\0' ||
        catalog->version_trace[0] == '\0' ||
        catalog->catalog_trace_id[0] == '\0' ||
        catalog->provenance[0] == '\0' ||
        catalog->runtime_contract[0] == '\0' ||
        catalog->error_contract[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (snapshot->node_capacity > 0u && snapshot->nodes == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (snapshot->link_capacity > 0u && snapshot->links == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    nodes = snapshot->nodes;
    node_capacity = snapshot->node_capacity;
    links = snapshot->links;
    link_capacity = snapshot->link_capacity;
    hala_sched_device_topology_snapshot_init(
        snapshot,
        nodes,
        node_capacity,
        links,
        link_capacity,
        "foundation_freeze_device_topology");

    required_links = (catalog->device_count > 0u) ? (catalog->device_count - 1u) : 0u;
    if (snapshot->nodes != NULL && snapshot->node_capacity < catalog->device_count) {
        return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
    }
    if (snapshot->links != NULL && snapshot->link_capacity < required_links) {
        return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
    }

    hala_sched_device_topology_snapshot_reset(snapshot);
    snapshot->snapshot_revision = catalog->catalog_revision + 1u;
    hala_sched_copy_string(snapshot->runtime_contract, sizeof(snapshot->runtime_contract), catalog->runtime_contract);
    hala_sched_copy_string(snapshot->error_contract, sizeof(snapshot->error_contract), catalog->error_contract);

    for (node_index = 0u; node_index < catalog->device_count; ++node_index) {
        if (catalog->devices[node_index].device_class == HALA_SCHED_DEVICE_CPU) {
            anchor_index = node_index;
            break;
        }
    }

    if (snapshot->nodes != NULL) {
        for (node_index = 0u; node_index < catalog->device_count; ++node_index) {
            snapshot->nodes[node_index] = catalog->devices[node_index];
        }
    }
    snapshot->node_count = catalog->device_count;

    if (catalog->device_count <= 1u) {
        return HALA_OK;
    }

    for (node_index = 0u; node_index < catalog->device_count; ++node_index) {
        const hala_sched_device_capability_t* target;
        hala_sched_device_topology_link_t* link;

        if (node_index == anchor_index) {
            continue;
        }

        target = &catalog->devices[node_index];
        if (snapshot->links != NULL) {
            link = &snapshot->links[link_index];
            memset(link, 0, sizeof(*link));
            link->link_id = (uint64_t)(link_index + 1u);
            link->from_capability_id = catalog->devices[anchor_index].capability_id;
            link->to_capability_id = target->capability_id;
            link->duplex = true;
            link->numa_hops =
                (catalog->devices[anchor_index].numa_node >= 0 &&
                 target->numa_node >= 0 &&
                 catalog->devices[anchor_index].numa_node != target->numa_node)
                    ? 1u
                    : 0u;

            switch (target->device_class) {
                case HALA_SCHED_DEVICE_GPU:
                    link->kind = HALA_SCHED_DEVICE_LINK_PCIE;
                    link->bandwidth_value = 24.0;
                    link->latency_value = 250.0;
                    hala_sched_copy_string(
                        link->diagnostic_record,
                        sizeof(link->diagnostic_record),
                        "cpu to gpu submission bridge");
                    break;
                case HALA_SCHED_DEVICE_STORAGE:
                    link->kind = HALA_SCHED_DEVICE_LINK_STORAGE_FABRIC;
                    link->bandwidth_value = 7.0;
                    link->latency_value = 85000.0;
                    hala_sched_copy_string(
                        link->diagnostic_record,
                        sizeof(link->diagnostic_record),
                        "cpu to nvme snapshot ingest");
                    break;
                case HALA_SCHED_DEVICE_BACKGROUND:
                    link->kind = HALA_SCHED_DEVICE_LINK_SOFTWARE_QUEUE;
                    link->bandwidth_value = 12.0;
                    link->latency_value = 1500.0;
                    hala_sched_copy_string(
                        link->diagnostic_record,
                        sizeof(link->diagnostic_record),
                        "cpu to background archive bridge");
                    break;
                case HALA_SCHED_DEVICE_CPU:
                default:
                    link->kind = HALA_SCHED_DEVICE_LINK_NUMA;
                    link->bandwidth_value = 100.0;
                    link->latency_value = 120.0;
                    hala_sched_copy_string(
                        link->diagnostic_record,
                        sizeof(link->diagnostic_record),
                        "cpu to cpu numa bridge");
                    break;
            }
        }

        link_index += 1u;
    }

    snapshot->link_count = link_index;
    return HALA_OK;
}

void hala_sched_gpu_job_ticket_init(
    hala_sched_gpu_job_ticket_t* ticket,
    uint64_t ticket_id,
    uint64_t graph_id,
    uint64_t task_id,
    const char* queue_name,
    const char* kernel_name)
{
    if (ticket == NULL) {
        return;
    }

    memset(ticket, 0, sizeof(*ticket));
    ticket->schema_version = HALA_SCHED_SCHEMA_VERSION;
    ticket->ticket_id = ticket_id;
    ticket->graph_id = graph_id;
    ticket->task_id = task_id;
    ticket->state = HALA_SCHED_TASK_STATE_READY;
    hala_sched_copy_string(ticket->object_type, sizeof(ticket->object_type), "hala.gpu_job_ticket");
    hala_sched_copy_string(ticket->queue_name, sizeof(ticket->queue_name), queue_name);
    hala_sched_copy_string(ticket->kernel_name, sizeof(ticket->kernel_name), kernel_name);
    hala_sched_copy_string(ticket->diagnostic_tag, sizeof(ticket->diagnostic_tag), "foundation-freeze");
    hala_sched_copy_string(ticket->version_trace, sizeof(ticket->version_trace), "freeze.1");
    hala_sched_copy_string(ticket->runtime_contract, sizeof(ticket->runtime_contract), "hala.runtime.v1");
    hala_sched_copy_string(ticket->error_contract, sizeof(ticket->error_contract), "hala.error.v1");
}

hala_status_t hala_sched_gpu_job_ticket_from_topology_entry(
    const hala_sched_graph_spec_t* graph,
    const hala_sched_topology_entry_t* entry,
    uint64_t ticket_id,
    uint64_t submission_ordinal,
    uint64_t capability_revision,
    hala_sched_gpu_job_ticket_t* ticket)
{
    const hala_sched_task_descriptor_t* task;
    char queue_name[HALA_SCHED_NAME_MAX];
    uint64_t memory_bytes;

    if (graph == NULL || entry == NULL || ticket == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (entry->kind != HALA_SCHED_TASK_KIND_GPU || entry->task_index >= graph->task_count) {
        return HALA_ERR_INVALID_ARG;
    }

    task = &graph->tasks[entry->task_index];
    if (ticket_id == 0u) {
        ticket_id = hala_sched_default_ticket_id(graph->graph_id, entry->task_id);
    }
    if (submission_ordinal == 0u) {
        submission_ordinal = (uint64_t)entry->order_index + 1u;
    }
    if (capability_revision == 0u) {
        capability_revision = 1u;
    }

    (void)snprintf(queue_name, sizeof(queue_name), "gpu-main-%d", entry->suggested_lane >= 0 ? entry->suggested_lane : 0);
    hala_sched_gpu_job_ticket_init(ticket, ticket_id, graph->graph_id, entry->task_id, queue_name, task->name);
    ticket->correlation_id = hala_sched_default_ticket_id(graph->graph_id + 100u, entry->task_id);
    ticket->capability_revision = capability_revision;
    ticket->submission_ordinal = submission_ordinal;
    ticket->dependency_count = entry->dependency_count;
    ticket->retry_budget = task->retry_budget;
    memory_bytes = hala_sched_memory_hint_bytes(task);
    ticket->input_bytes = memory_bytes;
    ticket->output_bytes = memory_bytes;
    ticket->scratch_bytes = memory_bytes / 8u;
    hala_sched_copy_string(ticket->diagnostic_tag, sizeof(ticket->diagnostic_tag), task->diagnostic_tag);
    hala_sched_copy_string(ticket->runtime_contract, sizeof(ticket->runtime_contract), graph->runtime_contract);
    hala_sched_copy_string(ticket->error_contract, sizeof(ticket->error_contract), graph->error_contract);
    return HALA_OK;
}

hala_status_t hala_sched_trace_buffer_init(
    hala_sched_trace_buffer_t* trace,
    hala_sched_trace_record_t* records,
    size_t record_capacity,
    uint64_t graph_id,
    const char* stream_name)
{
    if (trace == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (record_capacity > 0u && records == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(trace, 0, sizeof(*trace));
    trace->schema_version = HALA_SCHED_SCHEMA_VERSION;
    trace->graph_id = graph_id;
    trace->next_sequence_id = 1u;
    trace->records = records;
    trace->record_capacity = record_capacity;
    hala_sched_copy_string(trace->object_type, sizeof(trace->object_type), "hala.schedule_log");
    hala_sched_copy_string(trace->stream_name, sizeof(trace->stream_name), stream_name);
    hala_sched_copy_string(trace->diagnostic_tag, sizeof(trace->diagnostic_tag), "foundation-freeze");
    hala_sched_copy_string(trace->version_trace, sizeof(trace->version_trace), "freeze.1");
    hala_sched_copy_string(trace->runtime_contract, sizeof(trace->runtime_contract), "hala.runtime.v1");
    hala_sched_copy_string(trace->error_contract, sizeof(trace->error_contract), "hala.error.v1");
    return HALA_OK;
}

void hala_sched_trace_buffer_reset(hala_sched_trace_buffer_t* trace) {
    if (trace == NULL) {
        return;
    }
    trace->record_count = 0u;
    trace->next_sequence_id = 1u;
}

hala_status_t hala_sched_trace_append(
    hala_sched_trace_buffer_t* trace,
    uint64_t task_id,
    uint64_t related_ticket_id,
    hala_sched_trace_event_t event,
    hala_status_t status,
    int32_t worker_lane,
    int32_t device_slot,
    double value,
    const char* message)
{
    hala_sched_trace_record_t* record;

    if (trace == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (trace->record_count >= trace->record_capacity) {
        return HALA_SCHED_STATUS_CAPACITY_EXCEEDED;
    }

    record = &trace->records[trace->record_count];
    memset(record, 0, sizeof(*record));
    record->sequence_id = trace->next_sequence_id++;
    record->task_id = task_id;
    record->related_ticket_id = related_ticket_id;
    record->event = event;
    record->status = status;
    record->worker_lane = worker_lane;
    record->device_slot = device_slot;
    record->value = value;
    hala_sched_copy_string(record->message, sizeof(record->message), message);

    trace->record_count += 1u;
    return HALA_OK;
}

hala_status_t hala_sched_trace_capture_topology(
    const hala_sched_graph_spec_t* graph,
    hala_sched_trace_buffer_t* trace)
{
    hala_sched_topology_entry_t* entries;
    size_t entry_count = 0u;
    size_t index;
    size_t required_records = 0u;
    hala_status_t status;

    if (graph == NULL || trace == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    hala_sched_copy_string(trace->diagnostic_tag, sizeof(trace->diagnostic_tag), "foundation-freeze");
    hala_sched_copy_string(trace->runtime_contract, sizeof(trace->runtime_contract), graph->runtime_contract);
    hala_sched_copy_string(trace->error_contract, sizeof(trace->error_contract), graph->error_contract);

    entries = NULL;
    if (graph->task_count > 0u) {
        entries = (hala_sched_topology_entry_t*)hala_calloc(graph->task_count, sizeof(*entries));
        if (entries == NULL) {
            return HALA_ERR_ALLOC;
        }
    }

    status = hala_sched_graph_topology_build(graph, entries, graph->task_count, &entry_count, NULL);
    if (status != HALA_OK) {
        hala_free(entries);
        return status;
    }

    for (index = 0u; index < entry_count; ++index) {
        const hala_sched_task_descriptor_t* task = &graph->tasks[entries[index].task_index];

        required_records += 5u;
        if (entries[index].steal_domain >= 0) {
            required_records += 2u;
        }
        if (entries[index].kind == HALA_SCHED_TASK_KIND_GPU) {
            required_records += 1u;
        }
        if (hala_sched_task_has_retry_gate_dependency(graph, entries[index].task_index)) {
            required_records += 1u;
        }
        if (hala_sched_task_allows_degrade(task)) {
            required_records += 1u;
        }
    }
    if (trace->record_capacity < required_records) {
        hala_free(entries);
        return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
    }

    trace->graph_id = graph->graph_id;
    hala_sched_trace_buffer_reset(trace);

    for (index = 0u; index < entry_count; ++index) {
        const hala_sched_task_descriptor_t* task = &graph->tasks[entries[index].task_index];
        uint64_t related_ticket_id = 0u;
        int32_t worker_lane = entries[index].suggested_lane;
        int32_t device_slot = -1;

        if (entries[index].kind == HALA_SCHED_TASK_KIND_GPU) {
            hala_sched_gpu_job_ticket_t ticket;
            status = hala_sched_gpu_job_ticket_from_topology_entry(
                graph,
                &entries[index],
                0u,
                (uint64_t)entries[index].order_index + 1u,
                1u,
                &ticket);
            if (status != HALA_OK) {
                hala_free(entries);
                return status;
            }
            related_ticket_id = ticket.ticket_id;
            device_slot = entries[index].suggested_lane;
        }

        status = hala_sched_append_trace_named(
            trace,
            entries[index].task_id,
            related_ticket_id,
            HALA_SCHED_TRACE_SUBMITTED,
            HALA_OK,
            worker_lane,
            device_slot,
            entries[index].estimated_cost_us,
            "submitted",
            entries[index].task_name);
        if (status != HALA_OK) {
            hala_free(entries);
            return status;
        }
        status = hala_sched_append_trace_named(
            trace,
            entries[index].task_id,
            related_ticket_id,
            HALA_SCHED_TRACE_READY,
            HALA_OK,
            worker_lane,
            device_slot,
            entries[index].critical_chain_cost_us,
            "ready",
            entries[index].task_name);
        if (status != HALA_OK) {
            hala_free(entries);
            return status;
        }
        if (entries[index].steal_domain >= 0) {
            status = hala_sched_append_trace_named(
                trace,
                entries[index].task_id,
                related_ticket_id,
                HALA_SCHED_TRACE_STEAL_ATTEMPT,
                HALA_OK,
                worker_lane,
                -1,
                (double)entries[index].steal_domain,
                "steal_attempt",
                entries[index].task_name);
            if (status != HALA_OK) {
                hala_free(entries);
                return status;
            }
            status = hala_sched_append_trace_named(
                trace,
                entries[index].task_id,
                related_ticket_id,
                HALA_SCHED_TRACE_STEAL_SUCCESS,
                HALA_OK,
                worker_lane,
                -1,
                (double)entries[index].steal_domain,
                "steal_success",
                entries[index].task_name);
            if (status != HALA_OK) {
                hala_free(entries);
                return status;
            }
        }
        status = hala_sched_append_trace_named(
            trace,
            entries[index].task_id,
            related_ticket_id,
            HALA_SCHED_TRACE_DISPATCHED,
            HALA_OK,
            worker_lane,
            device_slot,
            (double)entries[index].priority,
            "dispatched",
            entries[index].task_name);
        if (status != HALA_OK) {
            hala_free(entries);
            return status;
        }
        if (entries[index].kind == HALA_SCHED_TASK_KIND_GPU) {
            status = hala_sched_append_trace_named(
                trace,
                entries[index].task_id,
                related_ticket_id,
                HALA_SCHED_TRACE_GPU_ENQUEUED,
                HALA_OK,
                worker_lane,
                device_slot,
                (double)((uint64_t)entries[index].order_index + 1u),
                "gpu_enqueued",
                entries[index].task_name);
            if (status != HALA_OK) {
                hala_free(entries);
                return status;
            }
        }
        status = hala_sched_append_trace_named(
            trace,
            entries[index].task_id,
            related_ticket_id,
            HALA_SCHED_TRACE_STARTED,
            HALA_OK,
            worker_lane,
            device_slot,
            entries[index].estimated_cost_us,
            "started",
            entries[index].task_name);
        if (status != HALA_OK) {
            hala_free(entries);
            return status;
        }
        if (hala_sched_task_has_retry_gate_dependency(graph, entries[index].task_index)) {
            status = hala_sched_append_trace_named(
                trace,
                entries[index].task_id,
                related_ticket_id,
                HALA_SCHED_TRACE_FAILED,
                HALA_ERR_DEVICE,
                worker_lane,
                device_slot,
                (double)task->retry_budget,
                "failed",
                entries[index].task_name);
            if (status != HALA_OK) {
                hala_free(entries);
                return status;
            }
        }
        if (hala_sched_task_allows_degrade(task)) {
            status = hala_sched_append_trace_named(
                trace,
                entries[index].task_id,
                related_ticket_id,
                HALA_SCHED_TRACE_DEGRADED,
                HALA_OK,
                worker_lane,
                device_slot,
                (double)task->retry_budget,
                "degraded",
                entries[index].task_name);
            if (status != HALA_OK) {
                hala_free(entries);
                return status;
            }
        }
        status = hala_sched_append_trace_named(
            trace,
            entries[index].task_id,
            related_ticket_id,
            HALA_SCHED_TRACE_COMPLETED,
            HALA_OK,
            worker_lane,
            device_slot,
            entries[index].critical_chain_cost_us,
            "completed",
            entries[index].task_name);
        if (status != HALA_OK) {
            hala_free(entries);
            return status;
        }
    }

    hala_free(entries);
    return HALA_OK;
}

void hala_sched_acceptance_profile_foundation(
    hala_sched_acceptance_profile_t* profile)
{
    if (profile == NULL) {
        return;
    }

    memset(profile, 0, sizeof(*profile));
    profile->schema_version = HALA_SCHED_SCHEMA_VERSION;
    profile->gate_count = HALA_SCHED_ACCEPTANCE_GATE_COUNT;
    profile->passes = false;
    hala_sched_copy_string(profile->object_type, sizeof(profile->object_type), "hala.scheduler_acceptance_profile");
    hala_sched_copy_string(profile->stage_name, sizeof(profile->stage_name), "foundation_freeze");
    hala_sched_copy_string(profile->diagnostic_tag, sizeof(profile->diagnostic_tag), "foundation-freeze");
    hala_sched_copy_string(profile->version_trace, sizeof(profile->version_trace), "freeze.1");
    hala_sched_copy_string(profile->runtime_contract, sizeof(profile->runtime_contract), "hala.runtime.v1");
    hala_sched_copy_string(profile->error_contract, sizeof(profile->error_contract), "hala.error.v1");

    profile->gates[0].axis = HALA_SCHED_BENCHMARK_CORRECTNESS;
    profile->gates[0].minimum_pass = 1.0;
    profile->gates[0].stretch_goal = 1.0;
    hala_sched_copy_string(profile->gates[0].label, sizeof(profile->gates[0].label), "dag_replay_match_rate");
    hala_sched_copy_string(profile->gates[0].unit, sizeof(profile->gates[0].unit), "ratio");

    profile->gates[1].axis = HALA_SCHED_BENCHMARK_PERFORMANCE_CEILING;
    profile->gates[1].minimum_pass = 0.88;
    profile->gates[1].stretch_goal = 0.95;
    hala_sched_copy_string(profile->gates[1].label, sizeof(profile->gates[1].label), "useful_work_share");
    hala_sched_copy_string(profile->gates[1].unit, sizeof(profile->gates[1].unit), "ratio");

    profile->gates[2].axis = HALA_SCHED_BENCHMARK_DEGRADATION_STABILITY;
    profile->gates[2].minimum_pass = 0.99;
    profile->gates[2].stretch_goal = 0.995;
    hala_sched_copy_string(profile->gates[2].label, sizeof(profile->gates[2].label), "fallback_success_rate");
    hala_sched_copy_string(profile->gates[2].unit, sizeof(profile->gates[2].unit), "ratio");
}

hala_status_t hala_sched_acceptance_profile_record(
    hala_sched_acceptance_profile_t* profile,
    hala_sched_benchmark_axis_t axis,
    double observed_value)
{
    uint32_t index;

    if (profile == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (profile->gate_count > HALA_SCHED_ACCEPTANCE_GATE_COUNT) {
        return HALA_ERR_INVALID_ARG;
    }

    for (index = 0u; index < profile->gate_count; ++index) {
        if (profile->gates[index].axis == axis) {
            profile->gates[index].observed_value = observed_value;
            profile->passes = hala_sched_acceptance_profile_compute_passes(profile);
            return HALA_OK;
        }
    }
    return HALA_ERR_INVALID_ARG;
}

void hala_sched_acceptance_evidence_init(
    hala_sched_acceptance_evidence_t* evidence,
    uint64_t* expected_topology_order,
    uint64_t* actual_topology_order,
    size_t topology_order_capacity,
    uint64_t graph_id,
    const char* workflow_name)
{
    if (evidence == NULL) {
        return;
    }

    memset(evidence, 0, sizeof(*evidence));
    evidence->schema_version = HALA_SCHED_SCHEMA_VERSION;
    evidence->graph_id = graph_id;
    evidence->expected_topology_order = expected_topology_order;
    evidence->actual_topology_order = actual_topology_order;
    evidence->topology_order_capacity = topology_order_capacity;
    hala_sched_copy_string(evidence->object_type, sizeof(evidence->object_type), "hala.scheduler_acceptance_evidence");
    hala_sched_copy_string(evidence->workflow_name, sizeof(evidence->workflow_name), workflow_name);
    hala_sched_copy_string(evidence->version_trace, sizeof(evidence->version_trace), "freeze.1");
    hala_sched_copy_string(evidence->runtime_contract, sizeof(evidence->runtime_contract), "hala.runtime.v1");
    hala_sched_copy_string(evidence->error_contract, sizeof(evidence->error_contract), "hala.error.v1");
}

void hala_sched_acceptance_evidence_reset(
    hala_sched_acceptance_evidence_t* evidence)
{
    if (evidence == NULL) {
        return;
    }

    evidence->topology_order_count = 0u;
    evidence->expected_task_count = 0u;
    evidence->actual_task_count = 0u;
    evidence->expected_dependency_count = 0u;
    evidence->actual_dependency_count = 0u;
    evidence->expected_max_dependency_depth = 0u;
    evidence->actual_max_dependency_depth = 0u;
    evidence->expected_trace_record_count = 0u;
    evidence->actual_trace_record_count = 0u;
    evidence->expected_critical_path_cost_us = 0.0;
    evidence->actual_critical_path_cost_us = 0.0;
    evidence->task_count_matches = false;
    evidence->dependency_count_matches = false;
    evidence->depth_matches = false;
    evidence->critical_path_matches = false;
    evidence->snapshot_passes = false;
    evidence->topology_passes = false;
    evidence->trace_passes = false;

    if (evidence->expected_topology_order != NULL && evidence->topology_order_capacity > 0u) {
        memset(
            evidence->expected_topology_order,
            0,
            evidence->topology_order_capacity * sizeof(*evidence->expected_topology_order));
    }
    if (evidence->actual_topology_order != NULL && evidence->topology_order_capacity > 0u) {
        memset(
            evidence->actual_topology_order,
            0,
            evidence->topology_order_capacity * sizeof(*evidence->actual_topology_order));
    }
}

hala_status_t hala_sched_acceptance_evidence_build(
    const char* sample_name,
    const hala_sched_graph_snapshot_t* snapshot,
    const hala_sched_topology_entry_t* entries,
    size_t entry_count,
    const hala_sched_trace_buffer_t* trace,
    hala_sched_acceptance_evidence_t* evidence)
{
    hala_sched_acceptance_expectation_t expectation;
    hala_status_t status;
    size_t index;
    size_t required_order_capacity;
    bool topology_matches;
    size_t compare_count;

    if (sample_name == NULL || snapshot == NULL || trace == NULL || evidence == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (entry_count > 0u && entries == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_acceptance_expectation_load(sample_name, &expectation);
    if (status != HALA_OK) {
        return status;
    }

    if (evidence->object_type[0] == '\0') {
        hala_sched_copy_string(evidence->object_type, sizeof(evidence->object_type), "hala.scheduler_acceptance_evidence");
    }
    if (evidence->workflow_name[0] == '\0') {
        hala_sched_copy_string(evidence->workflow_name, sizeof(evidence->workflow_name), sample_name);
    }
    if (evidence->version_trace[0] == '\0') {
        hala_sched_copy_string(evidence->version_trace, sizeof(evidence->version_trace), "freeze.1");
    }
    if (evidence->runtime_contract[0] == '\0') {
        hala_sched_copy_string(evidence->runtime_contract, sizeof(evidence->runtime_contract), "hala.runtime.v1");
    }
    if (evidence->error_contract[0] == '\0') {
        hala_sched_copy_string(evidence->error_contract, sizeof(evidence->error_contract), "hala.error.v1");
    }

    required_order_capacity = expectation.topology_order_count;
    if (entry_count > required_order_capacity) {
        required_order_capacity = entry_count;
    }
    if (evidence->topology_order_capacity > 0u) {
        if (evidence->expected_topology_order == NULL || evidence->actual_topology_order == NULL) {
            return HALA_ERR_NULL_PTR;
        }
        if (required_order_capacity > evidence->topology_order_capacity) {
            return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
        }
    }

    hala_sched_acceptance_evidence_reset(evidence);
    evidence->schema_version = HALA_SCHED_SCHEMA_VERSION;
    evidence->graph_id = snapshot->graph_id;
    hala_sched_copy_string(evidence->workflow_name, sizeof(evidence->workflow_name), sample_name);
    hala_sched_copy_string(evidence->runtime_contract, sizeof(evidence->runtime_contract), snapshot->runtime_contract);
    hala_sched_copy_string(evidence->error_contract, sizeof(evidence->error_contract), snapshot->error_contract);
    evidence->expected_task_count = expectation.task_count;
    evidence->actual_task_count = snapshot->task_count;
    evidence->expected_dependency_count = expectation.dependency_count;
    evidence->actual_dependency_count = snapshot->dependency_count;
    evidence->expected_max_dependency_depth = expectation.max_dependency_depth;
    evidence->actual_max_dependency_depth = snapshot->max_dependency_depth;
    evidence->expected_trace_record_count = expectation.expected_trace_record_count;
    evidence->actual_trace_record_count = hala_sched_size_to_u32(trace->record_count);
    evidence->expected_critical_path_cost_us = expectation.critical_path_cost_us;
    evidence->actual_critical_path_cost_us = snapshot->critical_path_cost_us;
    evidence->task_count_matches = snapshot->task_count == expectation.task_count;
    evidence->dependency_count_matches = snapshot->dependency_count == expectation.dependency_count;
    evidence->depth_matches = snapshot->max_dependency_depth == expectation.max_dependency_depth;
    evidence->critical_path_matches =
        hala_sched_double_equal(snapshot->critical_path_cost_us, expectation.critical_path_cost_us);
    evidence->snapshot_passes =
        evidence->task_count_matches &&
        evidence->dependency_count_matches &&
        evidence->depth_matches &&
        evidence->critical_path_matches;
    evidence->trace_passes = evidence->actual_trace_record_count == expectation.expected_trace_record_count;
    evidence->topology_order_count = required_order_capacity;

    compare_count = expectation.topology_order_count;
    if (entry_count < compare_count) {
        compare_count = entry_count;
    }
    topology_matches = entry_count == expectation.topology_order_count;
    for (index = 0u; index < compare_count; ++index) {
        if (expectation.topology_order[index] != entries[index].task_id) {
            topology_matches = false;
        }
    }
    evidence->topology_passes = topology_matches;

    if (evidence->topology_order_capacity > 0u) {
        for (index = 0u; index < expectation.topology_order_count; ++index) {
            evidence->expected_topology_order[index] = expectation.topology_order[index];
        }
        for (index = 0u; index < entry_count; ++index) {
            evidence->actual_topology_order[index] = entries[index].task_id;
        }
    }

    return HALA_OK;
}

hala_status_t hala_sched_acceptance_profile_evaluate_sample(
    const char* sample_name,
    const hala_sched_graph_snapshot_t* snapshot,
    const hala_sched_topology_entry_t* entries,
    size_t entry_count,
    const hala_sched_trace_buffer_t* trace,
    hala_sched_acceptance_profile_t* profile,
    hala_sched_acceptance_evidence_t* evidence)
{
    hala_sched_acceptance_expectation_t expectation;
    hala_sched_acceptance_evidence_t local_evidence;
    hala_sched_acceptance_evidence_t* active_evidence = evidence;
    uint64_t local_expected_order[8];
    uint64_t local_actual_order[8];
    size_t match_count;
    double correctness;
    double performance;
    double degradation;
    hala_status_t status;

    if (sample_name == NULL || snapshot == NULL || trace == NULL || profile == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (entry_count > 0u && entries == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_acceptance_expectation_load(sample_name, &expectation);
    if (status != HALA_OK) {
        return status;
    }

    if (active_evidence == NULL) {
        hala_sched_acceptance_evidence_init(
            &local_evidence,
            local_expected_order,
            local_actual_order,
            sizeof(local_expected_order) / sizeof(local_expected_order[0]),
            snapshot->graph_id,
            sample_name);
        active_evidence = &local_evidence;
    }

    status = hala_sched_acceptance_evidence_build(
        sample_name,
        snapshot,
        entries,
        entry_count,
        trace,
        active_evidence);
    if (status != HALA_OK) {
        return status;
    }

    match_count = hala_sched_acceptance_order_match_count(
        expectation.topology_order,
        expectation.topology_order_count,
        entries,
        entry_count);
    correctness = (expectation.topology_order_count == 0u)
        ? 1.0
        : ((double)match_count / (double)expectation.topology_order_count);
    performance = (snapshot->total_estimated_cost_us > 0.0)
        ? (snapshot->critical_path_cost_us / snapshot->total_estimated_cost_us)
        : 0.0;
    degradation = active_evidence->trace_passes ? 1.0 : 0.0;

    hala_sched_acceptance_profile_foundation(profile);
    status = hala_sched_acceptance_profile_record(
        profile,
        HALA_SCHED_BENCHMARK_CORRECTNESS,
        correctness);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_acceptance_profile_record(
        profile,
        HALA_SCHED_BENCHMARK_PERFORMANCE_CEILING,
        performance);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_acceptance_profile_record(
        profile,
        HALA_SCHED_BENCHMARK_DEGRADATION_STABILITY,
        degradation);
    if (status != HALA_OK) {
        return status;
    }
    profile->passes = hala_sched_acceptance_profile_compute_passes(profile);
    return HALA_OK;
}

bool hala_sched_acceptance_profile_passes(
    const hala_sched_acceptance_profile_t* profile)
{
    return hala_sched_acceptance_profile_compute_passes(profile);
}

static hala_status_t hala_sched_delivery_coverage_fill(
    hala_sched_delivery_coverage_t* coverage)
{
    size_t index;

    if (coverage == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(coverage, 0, sizeof(*coverage));
    for (index = 0u; index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_stage_deliverables); ++index) {
        const char* category = s_hala_sched_stage_deliverables[index].category;

        if (hala_sched_string_equals(category, "function")) {
            coverage->function_count += 1u;
        } else if (hala_sched_string_equals(category, "performance")) {
            coverage->performance_count += 1u;
        } else if (hala_sched_string_equals(category, "diagnostic")) {
            coverage->diagnostic_count += 1u;
        } else if (hala_sched_string_equals(category, "document")) {
            coverage->document_count += 1u;
        } else if (hala_sched_string_equals(category, "template")) {
            coverage->template_count += 1u;
        } else if (hala_sched_string_equals(category, "public_sample")) {
            coverage->public_sample_count += 1u;
        } else if (hala_sched_string_equals(category, "integration")) {
            coverage->integration_count += 1u;
        }
    }

    coverage->public_capability_count =
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_public_capabilities);
    coverage->internal_validation_capability_count =
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_internal_validation_capabilities);
    return HALA_OK;
}

static hala_status_t hala_sched_foundation_integrity_report_fill(
    hala_sched_foundation_integrity_report_t* report)
{
    hala_sched_delivery_coverage_t coverage;
    hala_sched_device_capability_t devices[8];
    hala_sched_device_catalog_t catalog;
    hala_sched_device_capability_t topology_nodes[8];
    hala_sched_device_topology_link_t topology_links[16];
    hala_sched_device_topology_snapshot_t topology_snapshot;
    size_t workflow_index;
    hala_status_t status;

    if (report == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(report, 0, sizeof(*report));
    report->passes = true;
    report->checked_workflow_count =
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows);
    if (report->checked_workflow_count > HALA_SCHED_WORKFLOW_COUNT_MAX) {
        report->checked_workflow_count = HALA_SCHED_WORKFLOW_COUNT_MAX;
    }
    for (workflow_index = 0u;
         workflow_index < report->checked_workflow_count &&
         workflow_index < HALA_SCHED_WORKFLOW_COUNT_MAX;
         ++workflow_index) {
        report->checked_workflows[workflow_index] =
            s_hala_sched_checked_workflows[workflow_index];
    }
    report->checked_template_count =
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows);
    report->required_static_object_count =
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_required_static_objects);
    if (report->required_static_object_count > HALA_SCHED_REQUIRED_STATIC_OBJECT_COUNT) {
        report->required_static_object_count = HALA_SCHED_REQUIRED_STATIC_OBJECT_COUNT;
    }
    for (workflow_index = 0u;
         workflow_index < report->required_static_object_count;
         ++workflow_index) {
        report->required_static_objects[workflow_index] =
            s_hala_sched_required_static_objects[workflow_index];
    }
    report->required_runtime_object_count =
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_required_runtime_objects);
    if (report->required_runtime_object_count > HALA_SCHED_REQUIRED_RUNTIME_OBJECT_COUNT) {
        report->required_runtime_object_count = HALA_SCHED_REQUIRED_RUNTIME_OBJECT_COUNT;
    }
    for (workflow_index = 0u;
         workflow_index < report->required_runtime_object_count;
         ++workflow_index) {
        report->required_runtime_objects[workflow_index] =
            s_hala_sched_required_runtime_objects[workflow_index];
    }
    report->formal_object_count = hala_sched_formal_object_count();
    report->runtime_archive_count =
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_runtime_archive_names);

    status = hala_sched_delivery_coverage_fill(&coverage);
    if (status != HALA_OK) {
        hala_sched_foundation_integrity_push_issue(
            report,
            "delivery coverage evaluation failed");
    } else {
        for (workflow_index = 0u;
             workflow_index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_required_delivery_categories);
             ++workflow_index) {
            const char* category = s_hala_sched_required_delivery_categories[workflow_index];
            char message[HALA_SCHED_TRACE_MESSAGE_MAX];

            if (hala_sched_delivery_coverage_count(&coverage, category) != 0u) {
                continue;
            }

            (void)snprintf(
                message,
                sizeof(message),
                "missing delivery category: %s",
                category);
            hala_sched_foundation_integrity_push_issue(report, message);
        }
    }

    if (HALA_SCHED_ARRAY_COUNT(s_hala_sched_asset_manifest) !=
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_static_assets)) {
        hala_sched_foundation_integrity_push_issue(
            report,
            "scheduler asset manifest drifted from scheduler asset registry");
    }
    for (workflow_index = 0u;
         workflow_index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_static_assets);
         ++workflow_index) {
        const hala_sched_static_asset_definition_t* asset =
            &s_hala_sched_static_assets[workflow_index];
        const hala_sched_asset_manifest_entry_t* manifest_entry =
            hala_sched_asset_manifest_find(asset->asset_name);

        if (manifest_entry == NULL) {
            char message[HALA_SCHED_TRACE_MESSAGE_MAX];
            (void)snprintf(
                message,
                sizeof(message),
                "asset manifest missing digest entry: %s",
                asset->asset_name);
            hala_sched_foundation_integrity_push_issue(report, message);
            continue;
        }
        if (manifest_entry->version == NULL || manifest_entry->version[0] == '\0') {
            char message[HALA_SCHED_TRACE_MESSAGE_MAX];
            (void)snprintf(
                message,
                sizeof(message),
                "asset manifest version drift: %s",
                asset->asset_name);
            hala_sched_foundation_integrity_push_issue(report, message);
        }
        if (manifest_entry->sha256 == NULL || manifest_entry->sha256[0] == '\0') {
            char message[HALA_SCHED_TRACE_MESSAGE_MAX];
            (void)snprintf(
                message,
                sizeof(message),
                "asset manifest digest drift: %s",
                asset->asset_name);
            hala_sched_foundation_integrity_push_issue(report, message);
        }
    }

    status = hala_sched_device_catalog_init(
        &catalog,
        devices,
        HALA_SCHED_ARRAY_COUNT(devices),
        "foundation_freeze_device_catalog");
    if (status != HALA_OK) {
        hala_sched_foundation_integrity_push_issue(
            report,
            "device catalog init failed");
    } else {
        status = hala_sched_device_catalog_seed_foundation(&catalog);
        if (status != HALA_OK) {
            hala_sched_foundation_integrity_push_issue(
                report,
                "device catalog seed failed");
        } else {
            report->checked_device_capability_count = catalog.device_count;
            if (catalog.device_count != 4u) {
                hala_sched_foundation_integrity_push_issue(
                    report,
                    "device catalog count mismatch");
            }

            hala_sched_device_topology_snapshot_init(
                &topology_snapshot,
                topology_nodes,
                HALA_SCHED_ARRAY_COUNT(topology_nodes),
                topology_links,
                HALA_SCHED_ARRAY_COUNT(topology_links),
                "foundation_freeze_device_topology");
            status = hala_sched_device_topology_snapshot_build(
                &catalog,
                &topology_snapshot);
            if (status != HALA_OK) {
                hala_sched_foundation_integrity_push_issue(
                    report,
                    "device topology snapshot build failed");
            } else if (topology_snapshot.node_count != catalog.device_count) {
                hala_sched_foundation_integrity_push_issue(
                    report,
                    "device topology node count mismatch");
            }
        }
    }

    for (workflow_index = 0u;
         workflow_index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows);
         ++workflow_index) {
        const char* workflow_name = s_hala_sched_checked_workflows[workflow_index];
        hala_sched_task_descriptor_t tasks[8];
        hala_sched_dependency_t dependencies[8];
        hala_sched_graph_spec_t graph;
        hala_sched_topology_entry_t entries[8];
        hala_sched_graph_snapshot_t snapshot;
        hala_sched_trace_record_t trace_records[32];
        hala_sched_trace_buffer_t trace;
        hala_sched_acceptance_profile_t profile;
        hala_sched_acceptance_evidence_t evidence;
        uint64_t expected_topology_order[8];
        uint64_t actual_topology_order[8];
        hala_sched_thread_pool_template_t template_out;
        size_t entry_count = 0u;
        char message[HALA_SCHED_TRACE_MESSAGE_MAX];

        status = hala_sched_graph_spec_init(
            &graph,
            tasks,
            HALA_SCHED_ARRAY_COUNT(tasks),
            dependencies,
            HALA_SCHED_ARRAY_COUNT(dependencies),
            0u,
            workflow_name);
        if (status != HALA_OK) {
            (void)snprintf(
                message,
                sizeof(message),
                "graph init failed for workflow: %s",
                workflow_name);
            hala_sched_foundation_integrity_push_issue(report, message);
            continue;
        }

        status = hala_sched_thread_pool_template_from_workflow(
            &template_out,
            workflow_name);
        if (status != HALA_OK) {
            (void)snprintf(
                message,
                sizeof(message),
                "thread pool template missing for workflow: %s",
                workflow_name);
            hala_sched_foundation_integrity_push_issue(report, message);
        }

        status = hala_sched_graph_load_acceptance_sample(&graph, workflow_name);
        if (status != HALA_OK) {
            (void)snprintf(
                message,
                sizeof(message),
                "acceptance sample load failed for workflow: %s",
                workflow_name);
            hala_sched_foundation_integrity_push_issue(report, message);
            continue;
        }

        status = hala_sched_graph_topology_build(
            &graph,
            entries,
            HALA_SCHED_ARRAY_COUNT(entries),
            &entry_count,
            &snapshot);
        if (status != HALA_OK) {
            (void)snprintf(
                message,
                sizeof(message),
                "topology build failed for workflow: %s",
                workflow_name);
            hala_sched_foundation_integrity_push_issue(report, message);
            continue;
        }

        status = hala_sched_trace_buffer_init(
            &trace,
            trace_records,
            HALA_SCHED_ARRAY_COUNT(trace_records),
            graph.graph_id,
            workflow_name);
        if (status != HALA_OK) {
            (void)snprintf(
                message,
                sizeof(message),
                "trace buffer init failed for workflow: %s",
                workflow_name);
            hala_sched_foundation_integrity_push_issue(report, message);
            continue;
        }

        status = hala_sched_trace_capture_topology(&graph, &trace);
        if (status != HALA_OK) {
            (void)snprintf(
                message,
                sizeof(message),
                "trace capture failed for workflow: %s",
                workflow_name);
            hala_sched_foundation_integrity_push_issue(report, message);
            continue;
        }

        hala_sched_acceptance_evidence_init(
            &evidence,
            expected_topology_order,
            actual_topology_order,
            HALA_SCHED_ARRAY_COUNT(expected_topology_order),
            graph.graph_id,
            workflow_name);
        status = hala_sched_acceptance_profile_evaluate_sample(
            workflow_name,
            &snapshot,
            entries,
            entry_count,
            &trace,
            &profile,
            &evidence);
        if (status != HALA_OK) {
            (void)snprintf(
                message,
                sizeof(message),
                "acceptance evaluation failed for workflow: %s",
                workflow_name);
            hala_sched_foundation_integrity_push_issue(report, message);
            continue;
        }

        if (!profile.passes) {
            (void)snprintf(
                message,
                sizeof(message),
                "acceptance profile failed for workflow: %s",
                workflow_name);
            hala_sched_foundation_integrity_push_issue(report, message);
        }
        if (!evidence.snapshot_passes ||
            !evidence.topology_passes ||
            !evidence.trace_passes) {
            (void)snprintf(
                message,
                sizeof(message),
                "acceptance evidence failed for workflow: %s",
                workflow_name);
            hala_sched_foundation_integrity_push_issue(report, message);
        }
    }

    for (workflow_index = 0u;
         workflow_index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_required_runtime_objects);
         ++workflow_index) {
        char archive_buffer[32768];
        int32_t archive_written = 0;
        const char* archive_name = s_hala_sched_required_runtime_objects[workflow_index];

        status = hala_sched_runtime_archive_format(
            archive_name,
            archive_buffer,
            (int32_t)sizeof(archive_buffer),
            &archive_written);
        if (status != HALA_OK || archive_written <= 0) {
            char message[HALA_SCHED_TRACE_MESSAGE_MAX];
            (void)snprintf(
                message,
                sizeof(message),
                "missing runtime archive: %s",
                archive_name);
            hala_sched_foundation_integrity_push_issue(report, message);
        }
    }

    report->passes = (report->issue_count == 0u);
    return HALA_OK;
}

static hala_status_t hala_sched_first_usable_readiness_report_fill(
    hala_sched_first_usable_readiness_report_t* report)
{
    const hala_sched_foundation_packet_t* packet = hala_sched_foundation_packet_get();
    const hala_sched_workspace_entry_t* workspace = hala_sched_workspace_entry_get();
    hala_sched_foundation_integrity_report_t integrity;
    hala_sched_delivery_coverage_t coverage;
    size_t index;
    hala_status_t status;

    if (report == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(report, 0, sizeof(*report));
    report->packet_id = (packet != NULL) ? packet->packet_id : "P1-SCHED-FOUNDATION-001";
    report->current_stage =
        (workspace != NULL && workspace->stage != NULL)
            ? workspace->stage
            : ((packet != NULL && packet->stage != NULL) ? packet->stage : "foundation_freeze");
    report->target_stage = "first_usable_capabilities";
    report->target_stage_focus =
        hala_sched_phase_progression_focus(report->target_stage);

    status = hala_sched_foundation_integrity_report_fill(&integrity);
    if (status != HALA_OK) {
        return status;
    }
    report->foundation_integrity_passes = integrity.passes;
    report->acceptance_all_passed = integrity.passes;

    status = hala_sched_delivery_coverage_fill(&coverage);
    if (status != HALA_OK) {
        return status;
    }

    report->public_capability_count =
        (packet != NULL) ? packet->public_capability_count : 0u;
    report->internal_validation_capability_count =
        (packet != NULL) ? packet->internal_validation_capability_count : 0u;
    report->deliverable_count =
        (packet != NULL) ? packet->stage_deliverable_count : 0u;
    report->external_bridge_count =
        (packet != NULL) ? packet->external_bridge_count : 0u;
    report->integration_target_count =
        (packet != NULL) ? packet->integration_target_count : 0u;
    report->reference_profile_count =
        (packet != NULL) ? packet->reference_profile_count : 0u;
    report->hardware_evaluation_lane_count =
        (packet != NULL) ? packet->hardware_evaluation_lane_count : 0u;
    report->pending_promotion_capability_count =
        (packet != NULL) ? packet->pending_promotion_capability_count : 0u;
    if (report->pending_promotion_capability_count > HALA_SCHED_PENDING_PROMOTION_COUNT_MAX) {
        report->pending_promotion_capability_count = HALA_SCHED_PENDING_PROMOTION_COUNT_MAX;
    }
    for (index = 0u;
         index < report->pending_promotion_capability_count &&
         index < HALA_SCHED_PENDING_PROMOTION_COUNT_MAX;
         ++index) {
        report->pending_promotion_capability_ids[index] =
            packet->pending_promotion_capability_ids[index];
    }
    report->blocking_bridge_count =
        (packet != NULL) ? packet->external_bridge_count : 0u;
    if (report->blocking_bridge_count > HALA_SCHED_EXTERNAL_BRIDGE_COUNT_MAX) {
        report->blocking_bridge_count = HALA_SCHED_EXTERNAL_BRIDGE_COUNT_MAX;
    }
    for (index = 0u;
         index < report->blocking_bridge_count &&
         index < HALA_SCHED_EXTERNAL_BRIDGE_COUNT_MAX &&
         packet != NULL &&
         packet->external_bridges != NULL;
         ++index) {
        report->blocking_bridge_ids[index] = packet->external_bridges[index].bridge_id;
    }

    for (index = 0u;
         index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_required_delivery_categories);
         ++index) {
        const char* category = s_hala_sched_required_delivery_categories[index];

        if (hala_sched_delivery_coverage_count(&coverage, category) != 0u) {
            continue;
        }
        if (report->missing_delivery_category_count >= HALA_SCHED_REQUIRED_DELIVERY_CATEGORY_COUNT) {
            break;
        }
        report->missing_delivery_categories[report->missing_delivery_category_count] = category;
        report->missing_delivery_category_count += 1u;
    }

    if (!report->foundation_integrity_passes &&
        report->blocking_reason_count < HALA_SCHED_BLOCKING_REASON_COUNT_MAX) {
        report->blocking_reasons[report->blocking_reason_count] =
            "foundation_integrity";
        report->blocking_reason_count += 1u;
    }
    if (report->missing_delivery_category_count > 0u &&
        report->blocking_reason_count < HALA_SCHED_BLOCKING_REASON_COUNT_MAX) {
        report->blocking_reasons[report->blocking_reason_count] =
            "delivery_coverage";
        report->blocking_reason_count += 1u;
    }
    if (report->pending_promotion_capability_count == 0u &&
        report->blocking_reason_count < HALA_SCHED_BLOCKING_REASON_COUNT_MAX) {
        report->blocking_reasons[report->blocking_reason_count] =
            "promotion_candidates";
        report->blocking_reason_count += 1u;
    }
    if (report->external_bridge_count > 0u &&
        report->blocking_reason_count < HALA_SCHED_BLOCKING_REASON_COUNT_MAX) {
        report->blocking_reasons[report->blocking_reason_count] =
            "external_bridges";
        report->blocking_reason_count += 1u;
    }

    report->status = (report->blocking_reason_count == 0u) ? "ready" : "blocked";
    return HALA_OK;
}

static hala_status_t hala_sched_text_builder_append_task_descriptor(
    hala_sched_text_builder_t* builder,
    size_t index,
    const hala_sched_task_descriptor_t* task)
{
    char queue_hint[16];
    char affinity_group[16];
    char preferred_numa[16];

    if (builder == NULL || task == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "task[%zu].task_id=%llu\n"
        "task[%zu].kind=%s\n"
        "task[%zu].executor=%s\n"
        "task[%zu].state=%s\n"
        "task[%zu].priority=%u\n"
        "task[%zu].flags=0x%08x\n"
        "task[%zu].queue_hint=%s\n"
        "task[%zu].affinity_group=%s\n"
        "task[%zu].preferred_numa_node=%s\n"
        "task[%zu].retry_budget=%u\n"
        "task[%zu].estimated_cost_us=%.6f\n"
        "task[%zu].memory_bytes_hint=%.6f\n"
        "task[%zu].memory_affinity_policy=%s\n"
        "task[%zu].name=%s\n"
        "task[%zu].object_type=%s\n"
        "task[%zu].diagnostic_tag=%s\n"
        "task[%zu].user_tag=%s\n",
        index, (unsigned long long)task->task_id,
        index, hala_sched_task_kind_name(task->kind),
        index, hala_sched_executor_kind_name(task->executor),
        index, hala_sched_task_state_name(task->state),
        index, task->priority,
        index, task->flags,
        index, hala_sched_optional_u32_string(task->queue_hint, queue_hint, sizeof(queue_hint)),
        index, hala_sched_optional_u32_string(task->affinity_group, affinity_group, sizeof(affinity_group)),
        index, hala_sched_optional_i32_string(task->preferred_numa_node, preferred_numa, sizeof(preferred_numa)),
        index, task->retry_budget,
        index, task->estimated_cost_us,
        index, task->memory_bytes_hint,
        index, hala_sched_numa_policy_name(task->memory_affinity_policy),
        index, task->name,
        index, task->object_type,
        index, task->diagnostic_tag,
        index, task->user_tag);
}

static hala_status_t hala_sched_text_builder_append_dependency(
    hala_sched_text_builder_t* builder,
    size_t index,
    const hala_sched_dependency_t* dependency)
{
    if (builder == NULL || dependency == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "dependency[%zu].dependency_id=%llu\n"
        "dependency[%zu].parent_index=%u\n"
        "dependency[%zu].child_index=%u\n"
        "dependency[%zu].flags=0x%08x\n"
        "dependency[%zu].label=%s\n",
        index, (unsigned long long)dependency->dependency_id,
        index, dependency->parent_index,
        index, dependency->child_index,
        index, dependency->flags,
        index, dependency->label);
}

static hala_status_t hala_sched_text_builder_append_topology_entry(
    hala_sched_text_builder_t* builder,
    size_t index,
    const hala_sched_topology_entry_t* entry)
{
    char suggested_lane[16];
    char steal_domain[16];
    char preferred_numa[16];

    if (builder == NULL || entry == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "entry[%zu].task_id=%llu\n"
        "entry[%zu].task_index=%u\n"
        "entry[%zu].order_index=%u\n"
        "entry[%zu].layer_index=%u\n"
        "entry[%zu].dependency_count=%u\n"
        "entry[%zu].fanout_count=%u\n"
        "entry[%zu].suggested_lane=%s\n"
        "entry[%zu].steal_domain=%s\n"
        "entry[%zu].preferred_numa_node=%s\n"
        "entry[%zu].kind=%s\n"
        "entry[%zu].executor=%s\n"
        "entry[%zu].memory_affinity_policy=%s\n"
        "entry[%zu].priority=%u\n"
        "entry[%zu].estimated_cost_us=%.6f\n"
        "entry[%zu].critical_chain_cost_us=%.6f\n"
        "entry[%zu].task_name=%s\n",
        index, (unsigned long long)entry->task_id,
        index, entry->task_index,
        index, entry->order_index,
        index, entry->layer_index,
        index, entry->dependency_count,
        index, entry->fanout_count,
        index, hala_sched_optional_i32_string(entry->suggested_lane, suggested_lane, sizeof(suggested_lane)),
        index, hala_sched_optional_i32_string(entry->steal_domain, steal_domain, sizeof(steal_domain)),
        index, hala_sched_optional_i32_string(entry->preferred_numa_node, preferred_numa, sizeof(preferred_numa)),
        index, hala_sched_task_kind_name(entry->kind),
        index, hala_sched_executor_kind_name(entry->executor),
        index, hala_sched_numa_policy_name(entry->memory_affinity_policy),
        index, entry->priority,
        index, entry->estimated_cost_us,
        index, entry->critical_chain_cost_us,
        index, entry->task_name);
}

static hala_status_t hala_sched_text_builder_append_device_capability(
    hala_sched_text_builder_t* builder,
    const char* prefix,
    size_t index,
    const hala_sched_device_capability_t* capability)
{
    char numa_node[16];

    if (builder == NULL || prefix == NULL || capability == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "%s[%zu].capability_id=%llu\n"
        "%s[%zu].device_class=%s\n"
        "%s[%zu].revision=%u\n"
        "%s[%zu].numa_node=%s\n"
        "%s[%zu].queue_slots=%u\n"
        "%s[%zu].compute_units=%u\n"
        "%s[%zu].memory_bytes=%llu\n"
        "%s[%zu].last_probe_unix_us=%llu\n"
        "%s[%zu].last_status=%d\n"
        "%s[%zu].last_failure_code=%d\n"
        "%s[%zu].device_name=%s\n"
        "%s[%zu].backend_name=%s\n"
        "%s[%zu].driver_version=%s\n"
        "%s[%zu].capability_version=%s\n"
        "%s[%zu].version_trace=%s\n"
        "%s[%zu].probe_source=%s\n"
        "%s[%zu].diagnostic_record=%s\n"
        "%s[%zu].last_failure_message=%s\n",
        prefix, index, (unsigned long long)capability->capability_id,
        prefix, index, hala_sched_device_class_name(capability->device_class),
        prefix, index, capability->revision,
        prefix, index, hala_sched_optional_i32_string(capability->numa_node, numa_node, sizeof(numa_node)),
        prefix, index, capability->queue_slots,
        prefix, index, capability->compute_units,
        prefix, index, (unsigned long long)capability->memory_bytes,
        prefix, index, (unsigned long long)capability->last_probe_unix_us,
        prefix, index, capability->last_status,
        prefix, index, capability->last_failure_code,
        prefix, index, capability->device_name,
        prefix, index, capability->backend_name,
        prefix, index, capability->driver_version,
        prefix, index, capability->capability_version,
        prefix, index, capability->version_trace,
        prefix, index, capability->probe_source,
        prefix, index, capability->diagnostic_record,
        prefix, index, capability->last_failure_message);
}

static hala_status_t hala_sched_text_builder_append_device_link(
    hala_sched_text_builder_t* builder,
    size_t index,
    const hala_sched_device_topology_link_t* link)
{
    if (builder == NULL || link == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "link[%zu].link_id=%llu\n"
        "link[%zu].from_capability_id=%llu\n"
        "link[%zu].to_capability_id=%llu\n"
        "link[%zu].kind=%s\n"
        "link[%zu].bandwidth_value=%.6f\n"
        "link[%zu].latency_value=%.6f\n"
        "link[%zu].numa_hops=%u\n"
        "link[%zu].duplex=%s\n"
        "link[%zu].diagnostic_record=%s\n",
        index, (unsigned long long)link->link_id,
        index, (unsigned long long)link->from_capability_id,
        index, (unsigned long long)link->to_capability_id,
        index, hala_sched_device_link_kind_name(link->kind),
        index, link->bandwidth_value,
        index, link->latency_value,
        index, link->numa_hops,
        index, hala_sched_bool_name(link->duplex),
        index, link->diagnostic_record);
}

static hala_status_t hala_sched_text_builder_append_trace_record(
    hala_sched_text_builder_t* builder,
    size_t index,
    const hala_sched_trace_record_t* record)
{
    char worker_lane[16];
    char device_slot[16];

    if (builder == NULL || record == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "record[%zu].sequence_id=%llu\n"
        "record[%zu].task_id=%llu\n"
        "record[%zu].related_ticket_id=%llu\n"
        "record[%zu].event=%s\n"
        "record[%zu].status=%d\n"
        "record[%zu].worker_lane=%s\n"
        "record[%zu].device_slot=%s\n"
        "record[%zu].value=%.6f\n"
        "record[%zu].message=%s\n",
        index, (unsigned long long)record->sequence_id,
        index, (unsigned long long)record->task_id,
        index, (unsigned long long)record->related_ticket_id,
        index, hala_sched_trace_event_name(record->event),
        index, record->status,
        index, hala_sched_optional_i32_string(record->worker_lane, worker_lane, sizeof(worker_lane)),
        index, hala_sched_optional_i32_string(record->device_slot, device_slot, sizeof(device_slot)),
        index, record->value,
        index, record->message);
}

static hala_status_t hala_sched_text_builder_append_acceptance_gate(
    hala_sched_text_builder_t* builder,
    size_t index,
    const hala_sched_acceptance_gate_t* gate)
{
    if (builder == NULL || gate == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "gate[%zu].axis=%s\n"
        "gate[%zu].minimum_pass=%.6f\n"
        "gate[%zu].stretch_goal=%.6f\n"
        "gate[%zu].observed_value=%.6f\n"
        "gate[%zu].label=%s\n"
        "gate[%zu].unit=%s\n",
        index, hala_sched_benchmark_axis_name(gate->axis),
        index, gate->minimum_pass,
        index, gate->stretch_goal,
        index, gate->observed_value,
        index, gate->label,
        index, gate->unit);
}

static hala_status_t hala_sched_text_builder_append_asset_manifest_entry(
    hala_sched_text_builder_t* builder,
    const hala_sched_asset_manifest_entry_t* entry)
{
    if (builder == NULL || entry == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "asset_name=%s\n"
        "version=%s\n"
        "sha256=%s\n",
        entry->asset_name ? entry->asset_name : "",
        entry->version ? entry->version : "",
        entry->sha256 ? entry->sha256 : "");
}

static hala_status_t hala_sched_text_builder_append_formal_object(
    hala_sched_text_builder_t* builder,
    const hala_sched_formal_object_t* object)
{
    hala_status_t status;

    if (builder == NULL || object == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_appendf(
        builder,
        "object_name=%s\n"
        "object_type=%s\n"
        "asset_name=%s\n"
        "asset_path=%s\n"
        "commitment=%s\n"
        "required_by_workflow_count=%zu\n"
        "integration_target_count=%zu\n"
        "version=%s\n"
        "digest=%s\n",
        object->object_name ? object->object_name : "",
        object->object_type ? object->object_type : "",
        object->asset_name ? object->asset_name : "",
        object->asset_path ? object->asset_path : "",
        object->commitment ? object->commitment : "",
        object->required_by_workflow_count,
        object->integration_target_count,
        object->version ? object->version : "",
        object->digest ? object->digest : "");
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_string_entries(
        builder,
        "required_by_workflow",
        object->required_by_workflows,
        object->required_by_workflow_count);
    if (status != HALA_OK) {
        return status;
    }

    return hala_sched_text_builder_append_string_entries(
        builder,
        "integration_target",
        object->integration_targets,
        object->integration_target_count);
}

static hala_status_t hala_sched_text_builder_append_workspace_route(
    hala_sched_text_builder_t* builder,
    const char* route_label,
    const hala_sched_workspace_route_t* route)
{
    const char* label = route_label ? route_label : "";
    const char* separator = (label[0] != '\0') ? "." : "";
    hala_status_t status;
    size_t object_type_index;

    if (builder == NULL || route == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_appendf(
        builder,
        "%s%sroute_id=%s\n"
        "%s%starget=%s\n"
        "%s%ssource=%s\n"
        "%s%sobject_type_count=%zu\n",
        label,
        separator,
        route->route_id ? route->route_id : "",
        label,
        separator,
        route->target ? route->target : "",
        label,
        separator,
        route->source ? route->source : "",
        label,
        separator,
        route->object_type_count);
    if (status != HALA_OK) {
        return status;
    }

    for (object_type_index = 0u; object_type_index < route->object_type_count; ++object_type_index) {
        status = hala_sched_text_builder_appendf(
            builder,
            "%s%sobject_type[%zu]=%s\n",
            label,
            separator,
            object_type_index,
            (route->object_types != NULL && route->object_types[object_type_index] != NULL)
                ? route->object_types[object_type_index]
                : "");
        if (status != HALA_OK) {
            return status;
        }
    }

    return HALA_OK;
}

static hala_status_t hala_sched_text_builder_append_capability_commitment(
    hala_sched_text_builder_t* builder,
    const char* commitment_label,
    const hala_sched_capability_commitment_t* commitment)
{
    const char* label = commitment_label ? commitment_label : "";
    const char* separator = (label[0] != '\0') ? "." : "";
    hala_status_t status;
    size_t index;

    if (builder == NULL || commitment == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_appendf(
        builder,
        "%s%scapability_id=%s\n"
        "%s%scommitment=%s\n"
        "%s%sstage=%s\n"
        "%s%spromotion_stage=%s\n"
        "%s%srelated_object_count=%zu\n"
        "%s%srelated_workflow_count=%zu\n"
        "%s%sentry_criteria_count=%zu\n",
        label,
        separator,
        commitment->capability_id ? commitment->capability_id : "",
        label,
        separator,
        commitment->commitment ? commitment->commitment : "",
        label,
        separator,
        commitment->stage ? commitment->stage : "",
        label,
        separator,
        commitment->promotion_stage ? commitment->promotion_stage : "",
        label,
        separator,
        commitment->related_object_count,
        label,
        separator,
        commitment->related_workflow_count,
        label,
        separator,
        commitment->entry_criteria_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < commitment->related_object_count; ++index) {
        status = hala_sched_text_builder_appendf(
            builder,
            "%s%srelated_object[%zu]=%s\n",
            label,
            separator,
            index,
            (commitment->related_objects != NULL &&
             commitment->related_objects[index] != NULL)
                ? commitment->related_objects[index]
                : "");
        if (status != HALA_OK) {
            return status;
        }
    }

    for (index = 0u; index < commitment->related_workflow_count; ++index) {
        status = hala_sched_text_builder_appendf(
            builder,
            "%s%srelated_workflow[%zu]=%s\n",
            label,
            separator,
            index,
            (commitment->related_workflows != NULL &&
             commitment->related_workflows[index] != NULL)
                ? commitment->related_workflows[index]
                : "");
        if (status != HALA_OK) {
            return status;
        }
    }

    for (index = 0u; index < commitment->entry_criteria_count; ++index) {
        status = hala_sched_text_builder_appendf(
            builder,
            "%s%sentry_criteria[%zu]=%s\n",
            label,
            separator,
            index,
            (commitment->entry_criteria != NULL &&
             commitment->entry_criteria[index] != NULL)
                ? commitment->entry_criteria[index]
                : "");
        if (status != HALA_OK) {
            return status;
        }
    }

    return HALA_OK;
}

static hala_status_t hala_sched_text_builder_append_external_bridge(
    hala_sched_text_builder_t* builder,
    const char* bridge_label,
    const hala_sched_external_bridge_t* bridge)
{
    const char* label = bridge_label ? bridge_label : "";
    const char* separator = (label[0] != '\0') ? "." : "";

    if (builder == NULL || bridge == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "%s%sbridge_id=%s\n"
        "%s%supstream=%s\n"
        "%s%sscope=%s\n"
        "%s%scommitment=%s\n"
        "%s%sreplacement_plan=%s\n"
        "%s%sexit_condition=%s\n",
        label,
        separator,
        bridge->bridge_id ? bridge->bridge_id : "",
        label,
        separator,
        bridge->upstream ? bridge->upstream : "",
        label,
        separator,
        bridge->scope ? bridge->scope : "",
        label,
        separator,
        bridge->commitment ? bridge->commitment : "",
        label,
        separator,
        bridge->replacement_plan ? bridge->replacement_plan : "",
        label,
        separator,
        bridge->exit_condition ? bridge->exit_condition : "");
}

static hala_status_t hala_sched_text_builder_append_coordination_contract(
    hala_sched_text_builder_t* builder,
    const char* contract_label,
    const hala_sched_coordination_contract_t* contract)
{
    const char* label = contract_label ? contract_label : "";
    const char* separator = (label[0] != '\0') ? "." : "";
    hala_status_t status;
    size_t index;

    if (builder == NULL || contract == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_appendf(
        builder,
        "%s%scontract_id=%s\n"
        "%s%scounterpart=%s\n"
        "%s%srelationship=%s\n"
        "%s%sfrozen_asset_count=%zu\n"
        "%s%sexit_condition=%s\n",
        label,
        separator,
        contract->contract_id ? contract->contract_id : "",
        label,
        separator,
        contract->counterpart ? contract->counterpart : "",
        label,
        separator,
        contract->relationship ? contract->relationship : "",
        label,
        separator,
        contract->frozen_asset_count,
        label,
        separator,
        contract->exit_condition ? contract->exit_condition : "");
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < contract->frozen_asset_count; ++index) {
        status = hala_sched_text_builder_appendf(
            builder,
            "%s%sfrozen_asset[%zu]=%s\n",
            label,
            separator,
            index,
            (contract->frozen_assets != NULL && contract->frozen_assets[index] != NULL)
                ? contract->frozen_assets[index]
                : "");
        if (status != HALA_OK) {
            return status;
        }
    }

    return HALA_OK;
}

static hala_status_t hala_sched_text_builder_append_shared_foundation_recovery_point(
    hala_sched_text_builder_t* builder,
    const char* recovery_label,
    const hala_sched_shared_foundation_recovery_point_t* recovery_point)
{
    const char* label = recovery_label ? recovery_label : "";
    const char* separator = (label[0] != '\0') ? "." : "";

    if (builder == NULL || recovery_point == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_text_builder_appendf(
        builder,
        "%s%sscheduler_surface=%s\n"
        "%s%sshared_foundation=%s\n"
        "%s%sfreeze_rule=%s\n"
        "%s%sexit_condition=%s\n",
        label,
        separator,
        recovery_point->scheduler_surface ? recovery_point->scheduler_surface : "",
        label,
        separator,
        recovery_point->shared_foundation ? recovery_point->shared_foundation : "",
        label,
        separator,
        recovery_point->freeze_rule ? recovery_point->freeze_rule : "",
        label,
        separator,
        recovery_point->exit_condition ? recovery_point->exit_condition : "");
}

hala_status_t hala_sched_graph_spec_format(
    const hala_sched_graph_spec_t* graph,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    size_t index;
    hala_status_t status;

    if (graph == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if ((graph->task_count > 0u && graph->tasks == NULL) ||
        (graph->dependency_count > 0u && graph->dependencies == NULL)) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "freeze_stage=%u\n"
        "graph_id=%llu\n"
        "graph_name=%s\n"
        "runtime_contract=%s\n"
        "error_contract=%s\n"
        "task_count=%zu\n"
        "dependency_count=%zu\n",
        graph->object_type,
        graph->schema_version,
        graph->freeze_stage,
        (unsigned long long)graph->graph_id,
        graph->graph_name,
        graph->runtime_contract,
        graph->error_contract,
        graph->task_count,
        graph->dependency_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < graph->task_count; ++index) {
        status = hala_sched_text_builder_append_task_descriptor(&builder, index, &graph->tasks[index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    for (index = 0u; index < graph->dependency_count; ++index) {
        status = hala_sched_text_builder_append_dependency(&builder, index, &graph->dependencies[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_graph_snapshot_format(
    const hala_sched_graph_snapshot_t* snapshot,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (snapshot == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "freeze_stage=%u\n"
        "graph_id=%llu\n"
        "graph_name=%s\n"
        "trace_object_type=%s\n"
        "version_trace=%s\n"
        "runtime_contract=%s\n"
        "error_contract=%s\n"
        "task_count=%u\n"
        "dependency_count=%u\n"
        "cpu_task_count=%u\n"
        "gpu_task_count=%u\n"
        "io_task_count=%u\n"
        "background_task_count=%u\n"
        "max_layer_width=%u\n"
        "max_dependency_depth=%u\n"
        "diagnostic_flags=0x%08x\n"
        "total_estimated_cost_us=%.6f\n"
        "critical_path_cost_us=%.6f\n",
        snapshot->object_type,
        snapshot->schema_version,
        snapshot->freeze_stage,
        (unsigned long long)snapshot->graph_id,
        snapshot->graph_name,
        snapshot->trace_object_type,
        snapshot->version_trace,
        snapshot->runtime_contract,
        snapshot->error_contract,
        snapshot->task_count,
        snapshot->dependency_count,
        snapshot->cpu_task_count,
        snapshot->gpu_task_count,
        snapshot->io_task_count,
        snapshot->background_task_count,
        snapshot->max_layer_width,
        snapshot->max_dependency_depth,
        snapshot->diagnostic_flags,
        snapshot->total_estimated_cost_us,
        snapshot->critical_path_cost_us);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_topology_chain_format(
    const hala_sched_topology_chain_t* chain,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    size_t index;
    hala_status_t status;

    if (chain == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (chain->entry_count > 0u && chain->entries == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "freeze_stage=%u\n"
        "graph_id=%llu\n"
        "graph_name=%s\n"
        "version_trace=%s\n"
        "runtime_contract=%s\n"
        "error_contract=%s\n"
        "entry_count=%zu\n",
        chain->object_type,
        chain->schema_version,
        chain->freeze_stage,
        (unsigned long long)chain->graph_id,
        chain->graph_name,
        chain->version_trace,
        chain->runtime_contract,
        chain->error_contract,
        chain->entry_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < chain->entry_count; ++index) {
        status = hala_sched_text_builder_append_topology_entry(&builder, index, &chain->entries[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_thread_pool_template_format(
    const hala_sched_thread_pool_template_t* template_out,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    size_t index;
    hala_status_t status;

    if (template_out == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "template_name=%s\n"
        "workflow_name=%s\n"
        "version_trace=%s\n"
        "min_threads=%u\n"
        "target_threads=%u\n"
        "max_threads=%u\n"
        "cpu_queue_capacity=%u\n"
        "io_queue_capacity=%u\n"
        "background_queue_capacity=%u\n"
        "io_submitters=%u\n"
        "background_max_workers=%u\n"
        "steal_batch_size=%u\n"
        "spin_limit=%u\n"
        "numa_node_count=%u\n"
        "reserved_gpu_submitters=%u\n"
        "degradation_step_count=%u\n"
        "realtime_budget_us=%llu\n"
        "allow_cross_node_steal=%s\n"
        "numa_policy=%s\n"
        "degradation_policy=%s\n"
        "gpu_fallback=%s\n",
        template_out->object_type,
        template_out->schema_version,
        template_out->template_name,
        template_out->workflow_name,
        template_out->version_trace,
        template_out->min_threads,
        template_out->target_threads,
        template_out->max_threads,
        template_out->cpu_queue_capacity,
        template_out->io_queue_capacity,
        template_out->background_queue_capacity,
        template_out->io_submitters,
        template_out->background_max_workers,
        template_out->steal_batch_size,
        template_out->spin_limit,
        template_out->numa_node_count,
        template_out->reserved_gpu_submitters,
        template_out->degradation_step_count,
        (unsigned long long)template_out->realtime_budget_us,
        hala_sched_bool_name(template_out->allow_cross_node_steal),
        hala_sched_numa_policy_name(template_out->numa_policy),
        template_out->degradation_policy,
        template_out->gpu_fallback);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < template_out->degradation_step_count &&
                    index < HALA_SCHED_DEGRADATION_STEP_COUNT_MAX;
         ++index) {
        status = hala_sched_text_builder_appendf(
            &builder,
            "degradation_step[%zu]=%s\n",
            index,
            template_out->degradation_steps[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_device_catalog_format(
    const hala_sched_device_catalog_t* catalog,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    size_t index;
    hala_status_t status;

    if (catalog == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (catalog->device_count > 0u && catalog->devices == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "catalog_revision=%llu\n"
        "catalog_name=%s\n"
        "metadata_version=%s\n"
        "diagnostic_session=%s\n"
        "version_trace=%s\n"
        "catalog_trace_id=%s\n"
        "provenance=%s\n"
        "runtime_contract=%s\n"
        "error_contract=%s\n"
        "device_count=%zu\n",
        catalog->object_type,
        catalog->schema_version,
        (unsigned long long)catalog->catalog_revision,
        catalog->catalog_name,
        catalog->metadata_version,
        catalog->diagnostic_session,
        catalog->version_trace,
        catalog->catalog_trace_id,
        catalog->provenance,
        catalog->runtime_contract,
        catalog->error_contract,
        catalog->device_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < catalog->device_count; ++index) {
        status = hala_sched_text_builder_append_device_capability(
            &builder,
            "device",
            index,
            &catalog->devices[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_device_topology_snapshot_format(
    const hala_sched_device_topology_snapshot_t* snapshot,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    size_t index;
    hala_status_t status;

    if (snapshot == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if ((snapshot->node_count > 0u && snapshot->nodes == NULL) ||
        (snapshot->link_count > 0u && snapshot->links == NULL)) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "snapshot_revision=%llu\n"
        "snapshot_name=%s\n"
        "metadata_version=%s\n"
        "diagnostic_session=%s\n"
        "version_trace=%s\n"
        "encoding=%s\n"
        "node_index_unit=%s\n"
        "bandwidth_unit=%s\n"
        "latency_unit=%s\n"
        "numeric_precision=%s\n"
        "runtime_contract=%s\n"
        "error_contract=%s\n"
        "node_count=%zu\n"
        "link_count=%zu\n",
        snapshot->object_type,
        snapshot->schema_version,
        (unsigned long long)snapshot->snapshot_revision,
        snapshot->snapshot_name,
        snapshot->metadata_version,
        snapshot->diagnostic_session,
        snapshot->version_trace,
        snapshot->encoding,
        snapshot->node_index_unit,
        snapshot->bandwidth_unit,
        snapshot->latency_unit,
        snapshot->numeric_precision,
        snapshot->runtime_contract,
        snapshot->error_contract,
        snapshot->node_count,
        snapshot->link_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < snapshot->node_count; ++index) {
        status = hala_sched_text_builder_append_device_capability(
            &builder,
            "node",
            index,
            &snapshot->nodes[index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    for (index = 0u; index < snapshot->link_count; ++index) {
        status = hala_sched_text_builder_append_device_link(&builder, index, &snapshot->links[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_gpu_job_ticket_format(
    const hala_sched_gpu_job_ticket_t* ticket,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (ticket == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "ticket_id=%llu\n"
        "graph_id=%llu\n"
        "task_id=%llu\n"
        "correlation_id=%llu\n"
        "capability_revision=%llu\n"
        "submission_ordinal=%llu\n"
        "input_bytes=%llu\n"
        "output_bytes=%llu\n"
        "scratch_bytes=%llu\n"
        "dependency_count=%u\n"
        "retry_budget=%u\n"
        "state=%s\n"
        "queue_name=%s\n"
        "kernel_name=%s\n"
        "diagnostic_tag=%s\n"
        "version_trace=%s\n"
        "runtime_contract=%s\n"
        "error_contract=%s\n",
        ticket->object_type,
        ticket->schema_version,
        (unsigned long long)ticket->ticket_id,
        (unsigned long long)ticket->graph_id,
        (unsigned long long)ticket->task_id,
        (unsigned long long)ticket->correlation_id,
        (unsigned long long)ticket->capability_revision,
        (unsigned long long)ticket->submission_ordinal,
        (unsigned long long)ticket->input_bytes,
        (unsigned long long)ticket->output_bytes,
        (unsigned long long)ticket->scratch_bytes,
        ticket->dependency_count,
        ticket->retry_budget,
        hala_sched_task_state_name(ticket->state),
        ticket->queue_name,
        ticket->kernel_name,
        ticket->diagnostic_tag,
        ticket->version_trace,
        ticket->runtime_contract,
        ticket->error_contract);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_trace_buffer_format(
    const hala_sched_trace_buffer_t* trace,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    size_t index;
    hala_status_t status;

    if (trace == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (trace->record_count > 0u && trace->records == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "graph_id=%llu\n"
        "next_sequence_id=%llu\n"
        "stream_name=%s\n"
        "diagnostic_tag=%s\n"
        "version_trace=%s\n"
        "runtime_contract=%s\n"
        "error_contract=%s\n"
        "record_count=%zu\n",
        trace->object_type,
        trace->schema_version,
        (unsigned long long)trace->graph_id,
        (unsigned long long)trace->next_sequence_id,
        trace->stream_name,
        trace->diagnostic_tag,
        trace->version_trace,
        trace->runtime_contract,
        trace->error_contract,
        trace->record_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < trace->record_count; ++index) {
        status = hala_sched_text_builder_append_trace_record(&builder, index, &trace->records[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_acceptance_profile_format(
    const hala_sched_acceptance_profile_t* profile,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    size_t index;
    hala_status_t status;

    if (profile == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "gate_count=%u\n"
        "passes=%s\n"
        "stage_name=%s\n"
        "diagnostic_tag=%s\n"
        "version_trace=%s\n"
        "runtime_contract=%s\n"
        "error_contract=%s\n",
        profile->object_type,
        profile->schema_version,
        profile->gate_count,
        hala_sched_bool_name(profile->passes),
        profile->stage_name,
        profile->diagnostic_tag,
        profile->version_trace,
        profile->runtime_contract,
        profile->error_contract);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < profile->gate_count && index < HALA_SCHED_ACCEPTANCE_GATE_COUNT; ++index) {
        status = hala_sched_text_builder_append_acceptance_gate(&builder, index, &profile->gates[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_acceptance_evidence_format(
    const hala_sched_acceptance_evidence_t* evidence,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (evidence == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (evidence->topology_order_count > 0u &&
        (evidence->expected_topology_order == NULL || evidence->actual_topology_order == NULL)) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "schema_version=%u\n"
        "graph_id=%llu\n"
        "workflow_name=%s\n"
        "version_trace=%s\n"
        "runtime_contract=%s\n"
        "error_contract=%s\n"
        "topology_order_count=%zu\n"
        "expected_task_count=%u\n"
        "actual_task_count=%u\n"
        "expected_dependency_count=%u\n"
        "actual_dependency_count=%u\n"
        "expected_max_dependency_depth=%u\n"
        "actual_max_dependency_depth=%u\n"
        "expected_trace_record_count=%u\n"
        "actual_trace_record_count=%u\n"
        "expected_critical_path_cost_us=%.6f\n"
        "actual_critical_path_cost_us=%.6f\n"
        "task_count_matches=%s\n"
        "dependency_count_matches=%s\n"
        "depth_matches=%s\n"
        "critical_path_matches=%s\n"
        "snapshot_passes=%s\n"
        "topology_passes=%s\n"
        "trace_passes=%s\n",
        evidence->object_type,
        evidence->schema_version,
        (unsigned long long)evidence->graph_id,
        evidence->workflow_name,
        evidence->version_trace,
        evidence->runtime_contract,
        evidence->error_contract,
        evidence->topology_order_count,
        evidence->expected_task_count,
        evidence->actual_task_count,
        evidence->expected_dependency_count,
        evidence->actual_dependency_count,
        evidence->expected_max_dependency_depth,
        evidence->actual_max_dependency_depth,
        evidence->expected_trace_record_count,
        evidence->actual_trace_record_count,
        evidence->expected_critical_path_cost_us,
        evidence->actual_critical_path_cost_us,
        hala_sched_bool_name(evidence->task_count_matches),
        hala_sched_bool_name(evidence->dependency_count_matches),
        hala_sched_bool_name(evidence->depth_matches),
        hala_sched_bool_name(evidence->critical_path_matches),
        hala_sched_bool_name(evidence->snapshot_passes),
        hala_sched_bool_name(evidence->topology_passes),
        hala_sched_bool_name(evidence->trace_passes));
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_u64_array(
        &builder,
        "expected_topology_order",
        evidence->expected_topology_order,
        evidence->topology_order_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_u64_array(
        &builder,
        "actual_topology_order",
        evidence->actual_topology_order,
        evidence->topology_order_count);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

const hala_sched_foundation_packet_t* hala_sched_foundation_packet_get(void) {
    return &s_hala_sched_foundation_packet;
}

hala_status_t hala_sched_stage_deliverable_format(
    const hala_sched_stage_deliverable_t* deliverable,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (deliverable == NULL || buffer == NULL || buffer_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "deliverable_id=%s\n"
        "category=%s\n"
        "asset_path=%s\n"
        "stage=%s\n"
        "commitment=%s\n",
        deliverable->deliverable_id ? deliverable->deliverable_id : "",
        deliverable->category ? deliverable->category : "",
        deliverable->asset_path ? deliverable->asset_path : "",
        deliverable->stage ? deliverable->stage : "",
        deliverable->commitment ? deliverable->commitment : "");
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "audience",
        deliverable->audience,
        deliverable->audience_count);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_foundation_packet_format(
    const hala_sched_foundation_packet_t* packet,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;
    size_t index;

    if (packet == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "version=%s\n"
        "packet_id=%s\n"
        "stage=%s\n"
        "public_capability_count=%zu\n"
        "internal_validation_capability_count=%zu\n"
        "capability_commitment_count=%zu\n"
        "coordination_contract_count=%zu\n"
        "shared_foundation_recovery_point_count=%zu\n"
        "stage_deliverable_count=%zu\n"
        "external_bridge_count=%zu\n"
        "integration_target_count=%zu\n"
        "role_target_count=%zu\n"
        "reference_profile_count=%zu\n"
        "hardware_evaluation_lane_count=%zu\n"
        "phase_progression_count=%zu\n"
        "pending_promotion_capability_count=%zu\n",
        packet->object_type ? packet->object_type : "",
        packet->version ? packet->version : "",
        packet->packet_id ? packet->packet_id : "",
        packet->stage ? packet->stage : "",
        packet->public_capability_count,
        packet->internal_validation_capability_count,
        packet->capability_commitment_count,
        packet->coordination_contract_count,
        packet->shared_foundation_recovery_point_count,
        packet->stage_deliverable_count,
        packet->external_bridge_count,
        packet->integration_target_count,
        packet->role_target_count,
        packet->reference_profile_count,
        packet->hardware_evaluation_lane_count,
        packet->phase_progression_count,
        packet->pending_promotion_capability_count);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "public_capability",
        packet->public_capabilities,
        packet->public_capability_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "internal_validation_capability",
        packet->internal_validation_capabilities,
        packet->internal_validation_capability_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "integration_target",
        packet->integration_targets,
        packet->integration_target_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "role_target",
        packet->role_targets,
        packet->role_target_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "reference_profile",
        packet->reference_profiles,
        packet->reference_profile_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "hardware_evaluation_lane",
        packet->hardware_evaluation_lanes,
        packet->hardware_evaluation_lane_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "pending_promotion_capability_id",
        packet->pending_promotion_capability_ids,
        packet->pending_promotion_capability_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < packet->stage_deliverable_count; ++index) {
        size_t audience_index;
        const hala_sched_stage_deliverable_t* deliverable = &packet->stage_deliverables[index];

        status = hala_sched_text_builder_appendf(
            &builder,
            "stage_deliverable[%zu].deliverable_id=%s\n"
            "stage_deliverable[%zu].category=%s\n"
            "stage_deliverable[%zu].asset_path=%s\n"
            "stage_deliverable[%zu].stage=%s\n"
            "stage_deliverable[%zu].commitment=%s\n",
            index,
            deliverable->deliverable_id ? deliverable->deliverable_id : "",
            index,
            deliverable->category ? deliverable->category : "",
            index,
            deliverable->asset_path ? deliverable->asset_path : "",
            index,
            deliverable->stage ? deliverable->stage : "",
            index,
            deliverable->commitment ? deliverable->commitment : "");
        if (status != HALA_OK) {
            return status;
        }
        for (audience_index = 0u; audience_index < deliverable->audience_count; ++audience_index) {
            status = hala_sched_text_builder_appendf(
                &builder,
                "stage_deliverable[%zu].audience[%zu]=%s\n",
                index,
                audience_index,
                (deliverable->audience != NULL && deliverable->audience[audience_index] != NULL)
                    ? deliverable->audience[audience_index]
                    : "");
            if (status != HALA_OK) {
                return status;
            }
        }
    }

    for (index = 0u; index < packet->capability_commitment_count; ++index) {
        char prefix[56];
        const hala_sched_capability_commitment_t* commitment =
            &packet->capability_commitments[index];

        (void)snprintf(prefix, sizeof(prefix), "capability_commitment[%zu]", index);
        status = hala_sched_text_builder_append_capability_commitment(
            &builder,
            prefix,
            commitment);
        if (status != HALA_OK) {
            return status;
        }
    }

    for (index = 0u; index < packet->coordination_contract_count; ++index) {
        char prefix[56];
        const hala_sched_coordination_contract_t* contract =
            &packet->coordination_contracts[index];

        (void)snprintf(prefix, sizeof(prefix), "coordination_contract[%zu]", index);
        status = hala_sched_text_builder_append_coordination_contract(
            &builder,
            prefix,
            contract);
        if (status != HALA_OK) {
            return status;
        }
    }

    for (index = 0u; index < packet->shared_foundation_recovery_point_count; ++index) {
        char prefix[72];
        const hala_sched_shared_foundation_recovery_point_t* recovery_point =
            &packet->shared_foundation_recovery_points[index];

        (void)snprintf(
            prefix,
            sizeof(prefix),
            "shared_foundation_recovery_point[%zu]",
            index);
        status = hala_sched_text_builder_append_shared_foundation_recovery_point(
            &builder,
            prefix,
            recovery_point);
        if (status != HALA_OK) {
            return status;
        }
    }

    for (index = 0u; index < packet->external_bridge_count; ++index) {
        char prefix[48];
        const hala_sched_external_bridge_t* bridge = &packet->external_bridges[index];

        (void)snprintf(prefix, sizeof(prefix), "external_bridge[%zu]", index);
        status = hala_sched_text_builder_append_external_bridge(&builder, prefix, bridge);
        if (status != HALA_OK) {
            return status;
        }
    }

    for (index = 0u; index < packet->phase_progression_count; ++index) {
        const hala_sched_phase_progression_step_t* step = &packet->phase_progression[index];

        status = hala_sched_text_builder_appendf(
            &builder,
            "phase_progression[%zu].stage=%s\n"
            "phase_progression[%zu].focus=%s\n",
            index,
            step->stage ? step->stage : "",
            index,
            step->focus ? step->focus : "");
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

const hala_sched_workspace_entry_t* hala_sched_workspace_entry_get(void) {
    return &s_hala_sched_workspace_entry;
}

size_t hala_sched_workspace_route_count(void) {
    return s_hala_sched_workspace_entry.route_count;
}

const hala_sched_workspace_route_t* hala_sched_workspace_route_at(size_t index) {
    if (index >= hala_sched_workspace_route_count()) {
        return NULL;
    }
    return &s_hala_sched_workspace_entry.routes[index];
}

const hala_sched_workspace_route_t* hala_sched_workspace_route_find(
    const char* route_id)
{
    size_t index;

    if (route_id == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_workspace_route_count(); ++index) {
        const hala_sched_workspace_route_t* route = hala_sched_workspace_route_at(index);

        if (route != NULL && hala_sched_string_equals(route->route_id, route_id)) {
            return route;
        }
    }
    return NULL;
}

hala_status_t hala_sched_workspace_route_format(
    const hala_sched_workspace_route_t* route,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (route == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_workspace_route(&builder, NULL, route);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_workspace_entry_format(
    const hala_sched_workspace_entry_t* entry,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;
    size_t index;

    if (entry == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "object_type=%s\n"
        "version=%s\n"
        "entry_id=%s\n"
        "display_name=%s\n"
        "stage=%s\n"
        "integration_target_count=%zu\n"
        "view_asset_count=%zu\n"
        "compare_asset_count=%zu\n"
        "archive_asset_count=%zu\n"
        "route_count=%zu\n",
        entry->object_type ? entry->object_type : "",
        entry->version ? entry->version : "",
        entry->entry_id ? entry->entry_id : "",
        entry->display_name ? entry->display_name : "",
        entry->stage ? entry->stage : "",
        entry->integration_target_count,
        entry->view_asset_count,
        entry->compare_asset_count,
        entry->archive_asset_count,
        entry->route_count);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "integration_target",
        entry->integration_targets,
        entry->integration_target_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "view_asset",
        entry->view_assets,
        entry->view_asset_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "compare_asset",
        entry->compare_assets,
        entry->compare_asset_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_text_builder_append_string_entries(
        &builder,
        "archive_asset",
        entry->archive_assets,
        entry->archive_asset_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < entry->route_count; ++index) {
        char route_label[32];

        (void)snprintf(route_label, sizeof(route_label), "route[%zu]", index);
        status = hala_sched_text_builder_append_workspace_route(
            &builder,
            route_label,
            &entry->routes[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

size_t hala_sched_asset_manifest_count(void) {
    return HALA_SCHED_ARRAY_COUNT(s_hala_sched_asset_manifest);
}

const hala_sched_asset_manifest_entry_t* hala_sched_asset_manifest_at(size_t index) {
    if (index >= hala_sched_asset_manifest_count()) {
        return NULL;
    }
    return &s_hala_sched_asset_manifest[index];
}

hala_status_t hala_sched_asset_manifest_entry_format(
    const hala_sched_asset_manifest_entry_t* entry,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (entry == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_asset_manifest_entry(&builder, entry);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

size_t hala_sched_asset_count(void) {
    return HALA_SCHED_ARRAY_COUNT(s_hala_sched_static_assets);
}

const char* hala_sched_asset_name_at(size_t index) {
    if (index >= hala_sched_asset_count()) {
        return NULL;
    }
    return s_hala_sched_static_assets[index].asset_name;
}

const char* hala_sched_asset_find(const char* asset_name) {
    size_t index;

    if (asset_name == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_asset_count(); ++index) {
        const char* candidate = hala_sched_asset_name_at(index);
        if (candidate != NULL && hala_sched_string_equals(candidate, asset_name)) {
            return candidate;
        }
    }

    return NULL;
}

const char* hala_sched_asset_file_name(const char* asset_name) {
    const hala_sched_static_asset_definition_t* definition =
        hala_sched_asset_definition(asset_name);

    return (definition != NULL) ? definition->file_name : NULL;
}

const char* hala_sched_asset_source_path(const char* asset_name) {
    const hala_sched_static_asset_definition_t* definition =
        hala_sched_asset_definition(asset_name);

    return (definition != NULL) ? definition->source_path : NULL;
}

hala_status_t hala_sched_load_asset_text(
    const char* asset_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    const hala_sched_static_asset_definition_t* definition;
    char resolved_path[HALA_SCHED_PATH_MAX];
    size_t text_size = 0u;
    hala_status_t status;

    if (written != NULL) {
        *written = 0;
    }
    if (asset_name == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if ((buffer == NULL && buffer_size != 0) ||
        (buffer != NULL && buffer_size <= 0)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (buffer == NULL && written == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    definition = hala_sched_asset_definition(asset_name);
    if (definition == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_sched_resolve_source_path(
        definition->source_path,
        resolved_path,
        sizeof(resolved_path));
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_read_text_file(
        resolved_path,
        buffer,
        (buffer != NULL) ? (size_t)buffer_size : 0u,
        &text_size);
    if (written != NULL) {
        *written = (text_size >= (size_t)INT32_MAX) ? INT32_MAX : (int32_t)text_size;
    }
    return status;
}

hala_status_t hala_sched_asset_format(
    const char* asset_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_load_asset_text(asset_name, buffer, buffer_size, written);
}

hala_status_t hala_sched_compare_assets(
    const hala_sched_named_asset_t* left_assets,
    size_t left_count,
    const hala_sched_named_asset_t* right_assets,
    size_t right_count,
    hala_sched_asset_comparison_t* comparison)
{
    hala_status_t status;
    size_t index;

    if (comparison == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    hala_sched_asset_comparison_reset(comparison);

    status = hala_sched_validate_named_assets(left_assets, left_count);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_validate_named_assets(right_assets, right_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < left_count; ++index) {
        int32_t right_index = hala_sched_named_asset_index(
            right_assets,
            right_count,
            left_assets[index].asset_name);

        if (right_index < 0) {
            if (comparison->removed_count >= HALA_SCHED_ASSET_COMPARE_ENTRY_COUNT_MAX) {
                return HALA_SCHED_STATUS_CAPACITY_EXCEEDED;
            }
            hala_sched_copy_string(
                comparison->removed[comparison->removed_count],
                sizeof(comparison->removed[comparison->removed_count]),
                left_assets[index].asset_name);
            comparison->removed_count += 1u;
            continue;
        }

        if (!hala_sched_string_equals(
                left_assets[index].asset_text,
                right_assets[right_index].asset_text)) {
            hala_sched_asset_diff_entry_t* diff;

            if (comparison->changed_count >= HALA_SCHED_ASSET_COMPARE_ENTRY_COUNT_MAX) {
                return HALA_SCHED_STATUS_CAPACITY_EXCEEDED;
            }
            diff = &comparison->changed[comparison->changed_count];
            memset(diff, 0, sizeof(*diff));
            hala_sched_copy_string(
                diff->asset_name,
                sizeof(diff->asset_name),
                left_assets[index].asset_name);
            hala_sched_sha256_hex(
                (const unsigned char*)left_assets[index].asset_text,
                strlen(left_assets[index].asset_text),
                diff->left_digest);
            hala_sched_sha256_hex(
                (const unsigned char*)right_assets[right_index].asset_text,
                strlen(right_assets[right_index].asset_text),
                diff->right_digest);
            comparison->changed_count += 1u;
        }
    }

    for (index = 0u; index < right_count; ++index) {
        if (hala_sched_named_asset_index(
                left_assets,
                left_count,
                right_assets[index].asset_name) >= 0) {
            continue;
        }
        if (comparison->added_count >= HALA_SCHED_ASSET_COMPARE_ENTRY_COUNT_MAX) {
            return HALA_SCHED_STATUS_CAPACITY_EXCEEDED;
        }
        hala_sched_copy_string(
            comparison->added[comparison->added_count],
            sizeof(comparison->added[comparison->added_count]),
            right_assets[index].asset_name);
        comparison->added_count += 1u;
    }

    hala_sched_sort_name_rows(comparison->added, comparison->added_count);
    hala_sched_sort_name_rows(comparison->removed, comparison->removed_count);
    hala_sched_sort_diff_entries(comparison->changed, comparison->changed_count);
    return HALA_OK;
}

hala_status_t hala_sched_asset_comparison_format(
    const hala_sched_asset_comparison_t* comparison,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;
    size_t index;

    if (comparison == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "added_count=%zu\n"
        "removed_count=%zu\n"
        "changed_count=%zu\n",
        comparison->added_count,
        comparison->removed_count,
        comparison->changed_count);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < comparison->added_count; ++index) {
        status = hala_sched_text_builder_appendf(
            &builder,
            "added[%zu]=%s\n",
            index,
            comparison->added[index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    for (index = 0u; index < comparison->removed_count; ++index) {
        status = hala_sched_text_builder_appendf(
            &builder,
            "removed[%zu]=%s\n",
            index,
            comparison->removed[index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    for (index = 0u; index < comparison->changed_count; ++index) {
        status = hala_sched_text_builder_appendf(
            &builder,
            "changed[%zu].asset_name=%s\n"
            "changed[%zu].left_digest=%s\n"
            "changed[%zu].right_digest=%s\n",
            index,
            comparison->changed[index].asset_name,
            index,
            comparison->changed[index].left_digest,
            index,
            comparison->changed[index].right_digest);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_archive_assets(
    const char* root_path,
    hala_sched_archived_asset_t* archived_assets,
    size_t archived_capacity,
    size_t* archived_count)
{
    size_t index;
    const size_t asset_count = HALA_SCHED_ARRAY_COUNT(s_hala_sched_static_assets);
    hala_status_t status;

    if (archived_count != NULL) {
        *archived_count = asset_count;
    }
    if (root_path == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (root_path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (archived_assets == NULL && archived_capacity != 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (archived_assets != NULL && archived_capacity < asset_count) {
        return (hala_status_t)HALA_ERR_RESOURCE;
    }

    status = hala_sched_ensure_directory(root_path);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < asset_count; ++index) {
        char resolved_path[HALA_SCHED_PATH_MAX];
        char archived_path[HALA_SCHED_PATH_MAX];

        status = hala_sched_resolve_source_path(
            s_hala_sched_static_assets[index].source_path,
            resolved_path,
            sizeof(resolved_path));
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_join_path(
            archived_path,
            sizeof(archived_path),
            root_path,
            s_hala_sched_static_assets[index].file_name);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_copy_file(resolved_path, archived_path);
        if (status != HALA_OK) {
            return status;
        }

        if (archived_assets != NULL) {
            memset(&archived_assets[index], 0, sizeof(archived_assets[index]));
            hala_sched_copy_string(
                archived_assets[index].asset_name,
                sizeof(archived_assets[index].asset_name),
                s_hala_sched_static_assets[index].asset_name);
            hala_sched_copy_string(
                archived_assets[index].source_path,
                sizeof(archived_assets[index].source_path),
                resolved_path);
            hala_sched_copy_string(
                archived_assets[index].archived_path,
                sizeof(archived_assets[index].archived_path),
                archived_path);
        }
    }

    return HALA_OK;
}

size_t hala_sched_formal_object_count(void) {
    return HALA_SCHED_ARRAY_COUNT(s_hala_sched_formal_objects);
}

const hala_sched_formal_object_t* hala_sched_formal_object_at(size_t index) {
    if (index >= hala_sched_formal_object_count()) {
        return NULL;
    }
    return &s_hala_sched_formal_objects[index];
}

const hala_sched_formal_object_t* hala_sched_formal_object_find(
    const char* object_name)
{
    size_t index;

    if (object_name == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_formal_object_count(); ++index) {
        if (hala_sched_string_equals(
                s_hala_sched_formal_objects[index].object_name,
                object_name)) {
            return &s_hala_sched_formal_objects[index];
        }
    }

    return NULL;
}

hala_status_t hala_sched_formal_object_format(
    const hala_sched_formal_object_t* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (object == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_formal_object(&builder, object);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_formal_object_payload_format(
    const char* object_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    static const char* const s_template_prefix = "thread_pool_template.";
    const hala_sched_formal_object_t* object;

    if (object_name == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    object = hala_sched_formal_object_find(object_name);
    if (object == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    if (hala_sched_string_starts_with(object_name, s_template_prefix)) {
        hala_sched_thread_pool_template_t template_out;
        const char* workflow_name = object_name + strlen(s_template_prefix);
        hala_status_t status;

        if (*workflow_name == '\0') {
            return HALA_ERR_INVALID_ARG;
        }

        status = hala_sched_thread_pool_template_from_workflow(
            &template_out,
            workflow_name);
        if (status != HALA_OK) {
            return status;
        }
        return hala_sched_thread_pool_template_format(
            &template_out,
            buffer,
            buffer_size,
            written);
    }

    if (hala_sched_runtime_archive_object_type(object_name) != NULL) {
        return hala_sched_runtime_archive_format(
            object_name,
            buffer,
            buffer_size,
            written);
    }

    if (object->asset_name != NULL &&
        hala_sched_asset_definition(object->asset_name) != NULL) {
        return hala_sched_load_asset_text(
            object->asset_name,
            buffer,
            buffer_size,
            written);
    }

    return HALA_ERR_INVALID_ARG;
}

size_t hala_sched_runtime_archive_count(void) {
    return HALA_SCHED_ARRAY_COUNT(s_hala_sched_runtime_archive_names);
}

const char* hala_sched_runtime_archive_name_at(size_t index) {
    if (index >= hala_sched_runtime_archive_count()) {
        return NULL;
    }
    return s_hala_sched_runtime_archive_names[index];
}

const char* hala_sched_runtime_archive_find(
    const char* archive_name)
{
    size_t index;

    if (archive_name == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_runtime_archive_count(); ++index) {
        const char* candidate = hala_sched_runtime_archive_name_at(index);
        if (candidate != NULL &&
            hala_sched_string_equals(candidate, archive_name)) {
            return candidate;
        }
    }

    return NULL;
}

hala_status_t hala_sched_runtime_archive_format(
    const char* archive_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    const char* archive_object_type;
    hala_sched_text_builder_t builder;
    hala_status_t status;
    size_t index;

    if (archive_name == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    archive_object_type = hala_sched_runtime_archive_object_type(archive_name);
    if (archive_object_type == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "schema_version=%u\n"
        "freeze_stage=%u\n"
        "object_type=%s\n"
        "version=%s\n"
        "diagnostic_tag=foundation-freeze\n"
        "version_trace=freeze.1\n"
        "runtime_contract=hala.runtime.v1\n"
        "error_contract=hala.error.v1\n"
        "workflow_count=%zu\n"
        "entry_count=%zu\n",
        HALA_SCHED_SCHEMA_VERSION,
        HALA_SCHED_STAGE_FOUNDATION_FREEZE,
        archive_object_type,
        s_hala_sched_foundation_packet.version ?
            s_hala_sched_foundation_packet.version :
            "",
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows),
        HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows));
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows); ++index) {
        char* runtime_text = NULL;
        char entry_prefix[64];
        bool has_payload;

        status = hala_sched_format_dynamic_text(
            hala_sched_workflow_runtime_format_bridge,
            s_hala_sched_checked_workflows[index],
            &runtime_text);
        if (status != HALA_OK) {
            return status;
        }

        has_payload = hala_sched_text_contains_section(runtime_text, archive_name);
        if (has_payload &&
            hala_sched_string_equals(archive_name, "gpu_job_ticket") &&
            hala_sched_text_section_is_explicitly_absent(runtime_text, archive_name)) {
            has_payload = false;
        }
        if (!has_payload &&
            !hala_sched_string_equals(archive_name, "gpu_job_ticket")) {
            hala_free(runtime_text);
            return HALA_ERR_INTERNAL;
        }

        status = hala_sched_text_builder_appendf(
            &builder,
            "entry[%zu].workflow_id=%s\n"
            "entry[%zu].payload.present=%d\n",
            index,
            s_hala_sched_checked_workflows[index],
            index,
            has_payload ? 1 : 0);
        if (status == HALA_OK && has_payload) {
            (void)snprintf(entry_prefix, sizeof(entry_prefix), "entry[%zu].payload", index);
            status = hala_sched_text_builder_append_section_lines(
                &builder,
                entry_prefix,
                runtime_text,
                archive_name);
        }

        hala_free(runtime_text);
        if (status != HALA_OK) {
            return status;
        }
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_task_graph_snapshot_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_runtime_archive_format(
        "task_graph_snapshot",
        buffer,
        buffer_size,
        written);
}

hala_status_t hala_sched_schedule_log_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_runtime_archive_format(
        "schedule_log",
        buffer,
        buffer_size,
        written);
}

hala_status_t hala_sched_scheduler_topology_chain_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_runtime_archive_format(
        "scheduler_topology_chain",
        buffer,
        buffer_size,
        written);
}

hala_status_t hala_sched_device_capability_catalog_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_runtime_archive_format(
        "device_capability_catalog",
        buffer,
        buffer_size,
        written);
}

hala_status_t hala_sched_device_topology_snapshot_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_runtime_archive_format(
        "device_topology_snapshot",
        buffer,
        buffer_size,
        written);
}

hala_status_t hala_sched_gpu_job_ticket_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_runtime_archive_format(
        "gpu_job_ticket",
        buffer,
        buffer_size,
        written);
}

hala_status_t hala_sched_scheduler_acceptance_profile_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_runtime_archive_format(
        "scheduler_acceptance_profile",
        buffer,
        buffer_size,
        written);
}

hala_status_t hala_sched_scheduler_acceptance_evidence_archive_format(
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_runtime_archive_format(
        "scheduler_acceptance_evidence",
        buffer,
        buffer_size,
        written);
}

size_t hala_sched_public_capability_count(void) {
    return s_hala_sched_foundation_packet.public_capability_count;
}

const char* hala_sched_public_capability_at(size_t index) {
    if (index >= hala_sched_public_capability_count()) {
        return NULL;
    }
    return s_hala_sched_public_capabilities[index];
}

size_t hala_sched_internal_validation_capability_count(void) {
    return s_hala_sched_foundation_packet.internal_validation_capability_count;
}

const char* hala_sched_internal_validation_capability_at(size_t index) {
    if (index >= hala_sched_internal_validation_capability_count()) {
        return NULL;
    }
    return s_hala_sched_internal_validation_capabilities[index];
}

size_t hala_sched_capability_commitment_count(void) {
    return s_hala_sched_foundation_packet.capability_commitment_count;
}

const hala_sched_capability_commitment_t* hala_sched_capability_commitment_at(size_t index) {
    if (index >= hala_sched_capability_commitment_count()) {
        return NULL;
    }
    return &s_hala_sched_capability_commitments[index];
}

const hala_sched_capability_commitment_t* hala_sched_capability_commitment_find(
    const char* capability_id)
{
    size_t index;

    if (capability_id == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_capability_commitment_count(); ++index) {
        const hala_sched_capability_commitment_t* commitment =
            hala_sched_capability_commitment_at(index);

        if (commitment != NULL &&
            hala_sched_string_equals(commitment->capability_id, capability_id)) {
            return commitment;
        }
    }
    return NULL;
}

hala_status_t hala_sched_capability_commitment_format(
    const hala_sched_capability_commitment_t* commitment,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (commitment == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_capability_commitment(
        &builder,
        NULL,
        commitment);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

size_t hala_sched_stage_deliverable_count(void) {
    return s_hala_sched_foundation_packet.stage_deliverable_count;
}

const hala_sched_stage_deliverable_t* hala_sched_stage_deliverable_at(size_t index) {
    if (index >= hala_sched_stage_deliverable_count()) {
        return NULL;
    }
    return &s_hala_sched_stage_deliverables[index];
}

const hala_sched_stage_deliverable_t* hala_sched_stage_deliverable_find(
    const char* deliverable_id)
{
    size_t index;

    if (deliverable_id == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_stage_deliverable_count(); ++index) {
        if (hala_sched_string_equals(
                s_hala_sched_stage_deliverables[index].deliverable_id,
                deliverable_id)) {
            return &s_hala_sched_stage_deliverables[index];
        }
    }
    return NULL;
}

size_t hala_sched_external_bridge_count(void) {
    return s_hala_sched_foundation_packet.external_bridge_count;
}

const hala_sched_external_bridge_t* hala_sched_external_bridge_at(size_t index) {
    if (index >= hala_sched_external_bridge_count()) {
        return NULL;
    }
    return &s_hala_sched_foundation_packet.external_bridges[index];
}

const hala_sched_external_bridge_t* hala_sched_external_bridge_find(
    const char* bridge_id)
{
    size_t index;

    if (bridge_id == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_external_bridge_count(); ++index) {
        const hala_sched_external_bridge_t* bridge = hala_sched_external_bridge_at(index);

        if (bridge != NULL && hala_sched_string_equals(bridge->bridge_id, bridge_id)) {
            return bridge;
        }
    }
    return NULL;
}

hala_status_t hala_sched_external_bridge_format(
    const hala_sched_external_bridge_t* bridge,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (bridge == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_external_bridge(&builder, NULL, bridge);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

size_t hala_sched_coordination_contract_count(void) {
    return s_hala_sched_foundation_packet.coordination_contract_count;
}

const hala_sched_coordination_contract_t* hala_sched_coordination_contract_at(size_t index) {
    if (index >= hala_sched_coordination_contract_count()) {
        return NULL;
    }
    return &s_hala_sched_coordination_contracts[index];
}

const hala_sched_coordination_contract_t* hala_sched_coordination_contract_find(
    const char* contract_id)
{
    size_t index;

    if (contract_id == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_coordination_contract_count(); ++index) {
        const hala_sched_coordination_contract_t* contract =
            hala_sched_coordination_contract_at(index);

        if (contract != NULL && hala_sched_string_equals(contract->contract_id, contract_id)) {
            return contract;
        }
    }
    return NULL;
}

hala_status_t hala_sched_coordination_contract_format(
    const hala_sched_coordination_contract_t* contract,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (contract == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_coordination_contract(&builder, NULL, contract);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

size_t hala_sched_shared_foundation_recovery_point_count(void) {
    return s_hala_sched_foundation_packet.shared_foundation_recovery_point_count;
}

const hala_sched_shared_foundation_recovery_point_t*
hala_sched_shared_foundation_recovery_point_at(size_t index)
{
    if (index >= hala_sched_shared_foundation_recovery_point_count()) {
        return NULL;
    }
    return &s_hala_sched_shared_foundation_recovery_points[index];
}

const hala_sched_shared_foundation_recovery_point_t*
hala_sched_shared_foundation_recovery_point_find(const char* scheduler_surface)
{
    size_t index;

    if (scheduler_surface == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_shared_foundation_recovery_point_count(); ++index) {
        const hala_sched_shared_foundation_recovery_point_t* recovery_point =
            hala_sched_shared_foundation_recovery_point_at(index);

        if (recovery_point != NULL &&
            hala_sched_string_equals(recovery_point->scheduler_surface, scheduler_surface)) {
            return recovery_point;
        }
    }
    return NULL;
}

hala_status_t hala_sched_shared_foundation_recovery_point_format(
    const hala_sched_shared_foundation_recovery_point_t* recovery_point,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_status_t status;

    if (recovery_point == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_append_shared_foundation_recovery_point(
        &builder,
        NULL,
        recovery_point);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

size_t hala_sched_integration_target_count(void) {
    return s_hala_sched_foundation_packet.integration_target_count;
}

const char* hala_sched_integration_target_at(size_t index) {
    if (index >= hala_sched_integration_target_count()) {
        return NULL;
    }
    return s_hala_sched_integration_targets[index];
}

size_t hala_sched_role_target_count(void) {
    return s_hala_sched_foundation_packet.role_target_count;
}

const char* hala_sched_role_target_at(size_t index) {
    if (index >= hala_sched_role_target_count()) {
        return NULL;
    }
    return s_hala_sched_role_targets[index];
}

size_t hala_sched_reference_profile_count(void) {
    return s_hala_sched_foundation_packet.reference_profile_count;
}

const char* hala_sched_reference_profile_at(size_t index) {
    if (index >= hala_sched_reference_profile_count()) {
        return NULL;
    }
    return s_hala_sched_reference_profiles[index];
}

size_t hala_sched_hardware_evaluation_lane_count(void) {
    return s_hala_sched_foundation_packet.hardware_evaluation_lane_count;
}

const char* hala_sched_hardware_evaluation_lane_at(size_t index) {
    if (index >= hala_sched_hardware_evaluation_lane_count()) {
        return NULL;
    }
    return s_hala_sched_hardware_evaluation_lanes[index];
}

size_t hala_sched_phase_progression_count(void) {
    return s_hala_sched_foundation_packet.phase_progression_count;
}

const hala_sched_phase_progression_step_t* hala_sched_phase_progression_at(size_t index) {
    if (index >= hala_sched_phase_progression_count()) {
        return NULL;
    }
    return &s_hala_sched_phase_progression[index];
}

size_t hala_sched_pending_promotion_capability_count(void) {
    return s_hala_sched_foundation_packet.pending_promotion_capability_count;
}

const char* hala_sched_pending_promotion_capability_at(size_t index) {
    if (index >= hala_sched_pending_promotion_capability_count()) {
        return NULL;
    }
    return s_hala_sched_pending_promotion_capability_ids[index];
}

size_t hala_sched_first_usable_blocking_bridge_count(void) {
    hala_sched_first_usable_readiness_report_t report;
    if (hala_sched_first_usable_readiness_report_fill(&report) != HALA_OK) {
        return 0u;
    }
    return report.blocking_bridge_count;
}

const char* hala_sched_first_usable_blocking_bridge_at(size_t index) {
    hala_sched_first_usable_readiness_report_t report;
    if (hala_sched_first_usable_readiness_report_fill(&report) != HALA_OK ||
        index >= report.blocking_bridge_count) {
        return NULL;
    }
    return report.blocking_bridge_ids[index];
}

size_t hala_sched_first_usable_missing_delivery_category_count(void) {
    hala_sched_first_usable_readiness_report_t report;
    if (hala_sched_first_usable_readiness_report_fill(&report) != HALA_OK) {
        return 0u;
    }
    return report.missing_delivery_category_count;
}

const char* hala_sched_first_usable_missing_delivery_category_at(size_t index) {
    hala_sched_first_usable_readiness_report_t report;
    if (hala_sched_first_usable_readiness_report_fill(&report) != HALA_OK ||
        index >= report.missing_delivery_category_count) {
        return NULL;
    }
    return report.missing_delivery_categories[index];
}

size_t hala_sched_first_usable_blocking_reason_count(void) {
    hala_sched_first_usable_readiness_report_t report;
    if (hala_sched_first_usable_readiness_report_fill(&report) != HALA_OK) {
        return 0u;
    }
    return report.blocking_reason_count;
}

const char* hala_sched_first_usable_blocking_reason_at(size_t index) {
    hala_sched_first_usable_readiness_report_t report;
    if (hala_sched_first_usable_readiness_report_fill(&report) != HALA_OK ||
        index >= report.blocking_reason_count) {
        return NULL;
    }
    return report.blocking_reasons[index];
}

hala_status_t hala_sched_delivery_coverage_get(
    hala_sched_delivery_coverage_t* coverage)
{
    return hala_sched_delivery_coverage_fill(coverage);
}

hala_status_t hala_sched_delivery_coverage_format(
    const hala_sched_delivery_coverage_t* coverage,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    if (coverage == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    return hala_sched_write_text(
        buffer,
        buffer_size,
        written,
        "function_count=%zu\n"
        "performance_count=%zu\n"
        "diagnostic_count=%zu\n"
        "document_count=%zu\n"
        "template_count=%zu\n"
        "public_sample_count=%zu\n"
        "integration_count=%zu\n"
        "public_capability_count=%zu\n"
        "internal_validation_capability_count=%zu\n",
        coverage->function_count,
        coverage->performance_count,
        coverage->diagnostic_count,
        coverage->document_count,
        coverage->template_count,
        coverage->public_sample_count,
        coverage->integration_count,
        coverage->public_capability_count,
        coverage->internal_validation_capability_count);
}

hala_status_t hala_sched_foundation_integrity_report_get(
    hala_sched_foundation_integrity_report_t* report)
{
    return hala_sched_foundation_integrity_report_fill(report);
}

hala_status_t hala_sched_foundation_integrity_report_format(
    const hala_sched_foundation_integrity_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    char issues_csv[HALA_SCHED_ISSUE_COUNT_MAX * HALA_SCHED_TRACE_MESSAGE_MAX];
    char workflows_csv[256];
    char required_static_csv[256];
    char required_runtime_csv[256];

    if (report == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    hala_sched_join_issue_strings(report, issues_csv, sizeof(issues_csv));
    hala_sched_join_const_strings(
        report->checked_workflows,
        report->checked_workflow_count,
        workflows_csv,
        sizeof(workflows_csv));
    hala_sched_join_const_strings(
        report->required_static_objects,
        report->required_static_object_count,
        required_static_csv,
        sizeof(required_static_csv));
    hala_sched_join_const_strings(
        report->required_runtime_objects,
        report->required_runtime_object_count,
        required_runtime_csv,
        sizeof(required_runtime_csv));

    return hala_sched_write_text(
        buffer,
        buffer_size,
        written,
        "passes=%d\n"
        "issue_count=%zu\n"
        "issues=%s\n"
        "checked_workflows=%s\n"
        "checked_template_count=%zu\n"
        "checked_device_capability_count=%zu\n"
        "required_static_objects=%s\n"
        "required_runtime_objects=%s\n"
        "formal_object_count=%zu\n"
        "runtime_archive_count=%zu\n",
        report->passes ? 1 : 0,
        report->issue_count,
        issues_csv,
        workflows_csv,
        report->checked_template_count,
        report->checked_device_capability_count,
        required_static_csv,
        required_runtime_csv,
        report->formal_object_count,
        report->runtime_archive_count);
}

bool hala_sched_foundation_is_consistent(void) {
    hala_sched_foundation_integrity_report_t report;

    if (hala_sched_foundation_integrity_report_fill(&report) != HALA_OK) {
        return false;
    }
    return report.passes;
}

hala_status_t hala_sched_first_usable_readiness_report_get(
    hala_sched_first_usable_readiness_report_t* report)
{
    return hala_sched_first_usable_readiness_report_fill(report);
}

hala_status_t hala_sched_first_usable_readiness_report_format(
    const hala_sched_first_usable_readiness_report_t* report,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    char pending_csv[256];
    char bridge_csv[256];
    char missing_csv[256];
    char blocking_csv[256];

    if (report == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    hala_sched_join_const_strings(
        report->pending_promotion_capability_ids,
        report->pending_promotion_capability_count,
        pending_csv,
        sizeof(pending_csv));
    hala_sched_join_const_strings(
        report->blocking_bridge_ids,
        report->blocking_bridge_count,
        bridge_csv,
        sizeof(bridge_csv));
    hala_sched_join_const_strings(
        report->missing_delivery_categories,
        report->missing_delivery_category_count,
        missing_csv,
        sizeof(missing_csv));
    hala_sched_join_const_strings(
        report->blocking_reasons,
        report->blocking_reason_count,
        blocking_csv,
        sizeof(blocking_csv));

    return hala_sched_write_text(
        buffer,
        buffer_size,
        written,
        "packet_id=%s\n"
        "current_stage=%s\n"
        "target_stage=%s\n"
        "target_stage_focus=%s\n"
        "status=%s\n"
        "foundation_integrity_passes=%d\n"
        "acceptance_all_passed=%d\n"
        "public_capability_count=%zu\n"
        "internal_validation_capability_count=%zu\n"
        "deliverable_count=%zu\n"
        "external_bridge_count=%zu\n"
        "integration_target_count=%zu\n"
        "reference_profile_count=%zu\n"
        "hardware_evaluation_lane_count=%zu\n"
        "pending_promotion_capability_ids=%s\n"
        "blocking_bridge_ids=%s\n"
        "missing_delivery_categories=%s\n"
        "blocking_reasons=%s\n",
        report->packet_id ? report->packet_id : "",
        report->current_stage ? report->current_stage : "",
        report->target_stage ? report->target_stage : "",
        report->target_stage_focus ? report->target_stage_focus : "",
        report->status ? report->status : "",
        report->foundation_integrity_passes ? 1 : 0,
        report->acceptance_all_passed ? 1 : 0,
        report->public_capability_count,
        report->internal_validation_capability_count,
        report->deliverable_count,
        report->external_bridge_count,
        report->integration_target_count,
        report->reference_profile_count,
        report->hardware_evaluation_lane_count,
        pending_csv,
        bridge_csv,
        missing_csv,
        blocking_csv);
}

typedef hala_status_t (*hala_sched_formatter_fn_t)(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written);

static hala_status_t hala_sched_text_builder_append_prefixed_text(
    hala_sched_text_builder_t* builder,
    const char* prefix,
    const char* text)
{
    const char* cursor;

    if (builder == NULL || prefix == NULL || text == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (text[0] == '\0') {
        return hala_sched_text_builder_appendf(builder, "%s=\n", prefix);
    }

    cursor = text;
    while (*cursor != '\0') {
        const char* line_end = cursor;
        hala_status_t status;
        int line_length;

        while (*line_end != '\0' && *line_end != '\n') {
            ++line_end;
        }
        line_length = (int)(line_end - cursor);
        if (line_length > 0) {
            status = hala_sched_text_builder_appendf(
                builder,
                "%s.%.*s\n",
                prefix,
                line_length,
                cursor);
            if (status != HALA_OK) {
                return status;
            }
        }
        if (*line_end == '\0') {
            break;
        }
        cursor = line_end + 1;
    }

    return HALA_OK;
}

static hala_status_t hala_sched_append_formatted_section(
    hala_sched_text_builder_t* builder,
    const char* prefix,
    hala_sched_formatter_fn_t formatter,
    const void* object)
{
    size_t capacity = 2048u;
    hala_status_t status = HALA_OK;
    char* scratch = NULL;

    if (builder == NULL || prefix == NULL || formatter == NULL || object == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    while (capacity <= 262144u) {
        int32_t written = 0;

        scratch = (char*)hala_alloc(capacity);
        if (scratch == NULL) {
            return HALA_ERR_ALLOC;
        }

        status = formatter(object, scratch, (int32_t)capacity, &written);
        if (status == HALA_OK) {
            break;
        }

        hala_free(scratch);
        scratch = NULL;
        if (status != HALA_SCHED_STATUS_BUFFER_TOO_SMALL) {
            return status;
        }
        capacity *= 2u;
    }

    if (scratch == NULL) {
        return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
    }

    status = hala_sched_text_builder_append_prefixed_text(builder, prefix, scratch);
    hala_free(scratch);
    return status;
}

static hala_status_t hala_sched_append_asset_text_section(
    hala_sched_text_builder_t* builder,
    const char* prefix,
    const char* asset_name)
{
    int32_t written = 0;
    char* scratch;
    hala_status_t status;

    if (builder == NULL || prefix == NULL || asset_name == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    status = hala_sched_load_asset_text(asset_name, NULL, 0, &written);
    if (status != HALA_OK) {
        return status;
    }
    if (written < 0) {
        return HALA_ERR_OVERFLOW;
    }

    scratch = (char*)hala_alloc((size_t)written + 1u);
    if (scratch == NULL) {
        return HALA_ERR_ALLOC;
    }

    status = hala_sched_load_asset_text(asset_name, scratch, written + 1, &written);
    if (status != HALA_OK) {
        hala_free(scratch);
        return status;
    }

    status = hala_sched_text_builder_append_prefixed_text(builder, prefix, scratch);
    hala_free(scratch);
    return status;
}

static hala_status_t hala_sched_format_dynamic_text(
    hala_sched_formatter_fn_t formatter,
    const void* object,
    char** out_text)
{
    size_t capacity = 2048u;

    if (out_text != NULL) {
        *out_text = NULL;
    }
    if (formatter == NULL || object == NULL || out_text == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    while (capacity <= 262144u) {
        int32_t written = 0;
        char* scratch = (char*)hala_alloc(capacity);
        hala_status_t status;

        if (scratch == NULL) {
            return HALA_ERR_ALLOC;
        }

        status = formatter(object, scratch, (int32_t)capacity, &written);
        if (status == HALA_OK) {
            *out_text = scratch;
            return HALA_OK;
        }

        hala_free(scratch);
        if (status != HALA_SCHED_STATUS_BUFFER_TOO_SMALL) {
            return status;
        }
        capacity *= 2u;
    }

    return HALA_SCHED_STATUS_BUFFER_TOO_SMALL;
}

static bool hala_sched_text_contains_section(
    const char* text,
    const char* section_name)
{
    size_t section_length;
    const char* cursor;

    if (text == NULL || section_name == NULL) {
        return false;
    }

    section_length = strlen(section_name);
    cursor = text;
    while (*cursor != '\0') {
        const char* line_end = cursor;

        while (*line_end != '\0' && *line_end != '\n') {
            ++line_end;
        }

        if ((size_t)(line_end - cursor) > (section_length + 1u) &&
            strncmp(cursor, section_name, section_length) == 0 &&
            cursor[section_length] == '.') {
            return true;
        }

        if (*line_end == '\0') {
            break;
        }
        cursor = line_end + 1;
    }

    return false;
}

static bool hala_sched_text_section_is_explicitly_absent(
    const char* text,
    const char* section_name)
{
    size_t section_length;
    const char* cursor;

    if (text == NULL || section_name == NULL) {
        return false;
    }

    section_length = strlen(section_name);
    cursor = text;
    while (*cursor != '\0') {
        const char* line_end = cursor;
        static const char* const s_absent_suffix = ".present=false";
        size_t line_length;

        while (*line_end != '\0' && *line_end != '\n') {
            ++line_end;
        }

        line_length = (size_t)(line_end - cursor);
        if (line_length == (section_length + strlen(s_absent_suffix)) &&
            strncmp(cursor, section_name, section_length) == 0 &&
            strncmp(cursor + section_length, s_absent_suffix, strlen(s_absent_suffix)) == 0) {
            return true;
        }

        if (*line_end == '\0') {
            break;
        }
        cursor = line_end + 1;
    }

    return false;
}

static hala_status_t hala_sched_text_builder_append_section_lines(
    hala_sched_text_builder_t* builder,
    const char* entry_prefix,
    const char* runtime_text,
    const char* section_name)
{
    size_t section_length;
    const char* cursor;

    if (builder == NULL || entry_prefix == NULL || runtime_text == NULL || section_name == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    section_length = strlen(section_name);
    cursor = runtime_text;
    while (*cursor != '\0') {
        const char* line_end = cursor;

        while (*line_end != '\0' && *line_end != '\n') {
            ++line_end;
        }

        if ((size_t)(line_end - cursor) > (section_length + 1u) &&
            strncmp(cursor, section_name, section_length) == 0 &&
            cursor[section_length] == '.') {
            int suffix_length = (int)((size_t)(line_end - cursor) - section_length - 1u);
            hala_status_t status = hala_sched_text_builder_appendf(
                builder,
                "%s.%.*s\n",
                entry_prefix,
                suffix_length,
                cursor + section_length + 1u);
            if (status != HALA_OK) {
                return status;
            }
        }

        if (*line_end == '\0') {
            break;
        }
        cursor = line_end + 1;
    }

    return HALA_OK;
}

static const char* hala_sched_runtime_archive_object_type(
    const char* archive_name)
{
    if (hala_sched_string_equals(archive_name, "task_graph_snapshot")) {
        return "hala.task_graph_snapshot_archive";
    }
    if (hala_sched_string_equals(archive_name, "schedule_log")) {
        return "hala.schedule_log_archive";
    }
    if (hala_sched_string_equals(archive_name, "scheduler_topology_chain")) {
        return "hala.scheduler_topology_chain_archive";
    }
    if (hala_sched_string_equals(archive_name, "device_capability_catalog")) {
        return "hala.device_capability_catalog_archive";
    }
    if (hala_sched_string_equals(archive_name, "device_topology_snapshot")) {
        return "hala.device_topology_snapshot_archive";
    }
    if (hala_sched_string_equals(archive_name, "gpu_job_ticket")) {
        return "hala.gpu_job_ticket_archive";
    }
    if (hala_sched_string_equals(archive_name, "scheduler_acceptance_profile")) {
        return "hala.scheduler_acceptance_profile_archive";
    }
    if (hala_sched_string_equals(archive_name, "scheduler_acceptance_evidence")) {
        return "hala.scheduler_acceptance_evidence_archive";
    }
    return NULL;
}

static const hala_sched_topology_entry_t* hala_sched_find_gpu_topology_entry(
    const hala_sched_topology_entry_t* entries,
    size_t entry_count)
{
    size_t index;

    if (entries == NULL) {
        return NULL;
    }
    for (index = 0u; index < entry_count; ++index) {
        if (entries[index].kind == HALA_SCHED_TASK_KIND_GPU) {
            return &entries[index];
        }
    }
    return NULL;
}

static hala_status_t hala_sched_graph_spec_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_graph_spec_format(
        (const hala_sched_graph_spec_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_thread_pool_template_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_thread_pool_template_format(
        (const hala_sched_thread_pool_template_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_workspace_entry_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_workspace_entry_format(
        (const hala_sched_workspace_entry_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_foundation_packet_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_foundation_packet_format(
        (const hala_sched_foundation_packet_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_asset_manifest_entry_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_asset_manifest_entry_format(
        (const hala_sched_asset_manifest_entry_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_formal_object_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_formal_object_format(
        (const hala_sched_formal_object_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_foundation_integrity_report_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_foundation_integrity_report_format(
        (const hala_sched_foundation_integrity_report_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_first_usable_readiness_report_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_first_usable_readiness_report_format(
        (const hala_sched_first_usable_readiness_report_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_graph_snapshot_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_graph_snapshot_format(
        (const hala_sched_graph_snapshot_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_topology_chain_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_topology_chain_format(
        (const hala_sched_topology_chain_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_device_catalog_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_device_catalog_format(
        (const hala_sched_device_catalog_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_device_topology_snapshot_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_device_topology_snapshot_format(
        (const hala_sched_device_topology_snapshot_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_gpu_job_ticket_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_gpu_job_ticket_format(
        (const hala_sched_gpu_job_ticket_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_trace_buffer_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_trace_buffer_format(
        (const hala_sched_trace_buffer_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_acceptance_profile_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_acceptance_profile_format(
        (const hala_sched_acceptance_profile_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_acceptance_evidence_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_acceptance_evidence_format(
        (const hala_sched_acceptance_evidence_t*)object,
        buffer,
        buffer_size,
        written);
}

static hala_status_t hala_sched_workflow_runtime_format_bridge(
    const void* object,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    return hala_sched_workflow_runtime_format(
        (const char*)object,
        buffer,
        buffer_size,
        written);
}

size_t hala_sched_workflow_runtime_count(void) {
    return HALA_SCHED_ARRAY_COUNT(s_hala_sched_checked_workflows);
}

const char* hala_sched_workflow_runtime_name_at(size_t index) {
    if (index >= hala_sched_workflow_runtime_count()) {
        return NULL;
    }
    return s_hala_sched_checked_workflows[index];
}

const char* hala_sched_workflow_runtime_find(
    const char* workflow_name)
{
    size_t index;

    if (workflow_name == NULL) {
        return NULL;
    }

    for (index = 0u; index < hala_sched_workflow_runtime_count(); ++index) {
        const char* candidate = hala_sched_workflow_runtime_name_at(index);
        if (candidate != NULL &&
            hala_sched_string_equals(candidate, workflow_name)) {
            return candidate;
        }
    }

    return NULL;
}

size_t hala_sched_workflow_bundle_count(void) {
    return hala_sched_workflow_runtime_count();
}

const char* hala_sched_workflow_bundle_name_at(size_t index) {
    return hala_sched_workflow_runtime_name_at(index);
}

const char* hala_sched_workflow_bundle_find(
    const char* workflow_name)
{
    return hala_sched_workflow_runtime_find(workflow_name);
}

hala_status_t hala_sched_workflow_runtime_format(
    const char* workflow_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_sched_task_descriptor_t tasks[8];
    hala_sched_dependency_t dependencies[8];
    hala_sched_graph_spec_t graph;
    hala_sched_topology_entry_t chain_entries[8];
    hala_sched_topology_chain_t topology_chain;
    hala_sched_graph_snapshot_t graph_snapshot;
    hala_sched_device_capability_t devices[8];
    hala_sched_device_catalog_t device_catalog;
    hala_sched_device_capability_t topology_nodes[8];
    hala_sched_device_topology_link_t topology_links[16];
    hala_sched_device_topology_snapshot_t device_topology;
    hala_sched_gpu_job_ticket_t gpu_job_ticket;
    hala_sched_trace_record_t trace_records[32];
    hala_sched_trace_buffer_t trace;
    hala_sched_acceptance_profile_t profile;
    hala_sched_acceptance_evidence_t evidence;
    uint64_t expected_topology_order[8];
    uint64_t actual_topology_order[8];
    const hala_sched_topology_entry_t* gpu_entry;
    hala_status_t status;
    size_t index;

    if (workflow_name == NULL || buffer == NULL || buffer_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_graph_spec_init(
        &graph,
        tasks,
        HALA_SCHED_ARRAY_COUNT(tasks),
        dependencies,
        HALA_SCHED_ARRAY_COUNT(dependencies),
        0u,
        workflow_name);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_graph_load_acceptance_sample(&graph, workflow_name);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_topology_chain_init(
        &topology_chain,
        chain_entries,
        HALA_SCHED_ARRAY_COUNT(chain_entries),
        graph.graph_id,
        workflow_name);
    status = hala_sched_graph_topology_chain_build(&graph, &topology_chain, &graph_snapshot);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_device_catalog_init(
        &device_catalog,
        devices,
        HALA_SCHED_ARRAY_COUNT(devices),
        workflow_name);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_device_catalog_seed_foundation(&device_catalog);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_device_topology_snapshot_init(
        &device_topology,
        topology_nodes,
        HALA_SCHED_ARRAY_COUNT(topology_nodes),
        topology_links,
        HALA_SCHED_ARRAY_COUNT(topology_links),
        workflow_name);
    status = hala_sched_device_topology_snapshot_build(&device_catalog, &device_topology);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_trace_buffer_init(
        &trace,
        trace_records,
        HALA_SCHED_ARRAY_COUNT(trace_records),
        graph.graph_id,
        workflow_name);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_trace_capture_topology(&graph, &trace);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_acceptance_evidence_init(
        &evidence,
        expected_topology_order,
        actual_topology_order,
        HALA_SCHED_ARRAY_COUNT(expected_topology_order),
        graph.graph_id,
        workflow_name);
    status = hala_sched_acceptance_profile_evaluate_sample(
        workflow_name,
        &graph_snapshot,
        topology_chain.entries,
        topology_chain.entry_count,
        &trace,
        &profile,
        &evidence);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "workflow_id=%s\n"
        "runtime_archive_count=%zu\n",
        workflow_name,
        hala_sched_runtime_archive_count());
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < hala_sched_runtime_archive_count(); ++index) {
        status = hala_sched_text_builder_appendf(
            &builder,
            "runtime_archive[%zu]=%s\n",
            index,
            s_hala_sched_runtime_archive_names[index]);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_sched_append_formatted_section(
        &builder,
        "task_graph_snapshot",
        hala_sched_graph_snapshot_format_bridge,
        &graph_snapshot);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "schedule_log",
        hala_sched_trace_buffer_format_bridge,
        &trace);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "scheduler_topology_chain",
        hala_sched_topology_chain_format_bridge,
        &topology_chain);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "device_capability_catalog",
        hala_sched_device_catalog_format_bridge,
        &device_catalog);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "device_topology_snapshot",
        hala_sched_device_topology_snapshot_format_bridge,
        &device_topology);
    if (status != HALA_OK) {
        return status;
    }

    gpu_entry = hala_sched_find_gpu_topology_entry(topology_chain.entries, topology_chain.entry_count);
    if (gpu_entry != NULL) {
        status = hala_sched_gpu_job_ticket_from_topology_entry(
            &graph,
            gpu_entry,
            0u,
            0u,
            0u,
            &gpu_job_ticket);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_sched_append_formatted_section(
            &builder,
            "gpu_job_ticket",
            hala_sched_gpu_job_ticket_format_bridge,
            &gpu_job_ticket);
        if (status != HALA_OK) {
            return status;
        }
    } else {
        status = hala_sched_text_builder_appendf(
            &builder,
            "gpu_job_ticket.present=false\n");
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_sched_append_formatted_section(
        &builder,
        "scheduler_acceptance_profile",
        hala_sched_acceptance_profile_format_bridge,
        &profile);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "scheduler_acceptance_evidence",
        hala_sched_acceptance_evidence_format_bridge,
        &evidence);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}

hala_status_t hala_sched_workflow_bundle_format(
    const char* workflow_name,
    char* buffer,
    int32_t buffer_size,
    int32_t* written)
{
    hala_sched_text_builder_t builder;
    hala_sched_task_descriptor_t tasks[8];
    hala_sched_dependency_t dependencies[8];
    hala_sched_graph_spec_t graph;
    hala_sched_thread_pool_template_t template_out;
    hala_sched_foundation_integrity_report_t integrity_report;
    hala_sched_first_usable_readiness_report_t readiness_report;
    hala_status_t status;
    size_t index;

    if (workflow_name == NULL || buffer == NULL || buffer_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_sched_text_builder_init(&builder, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_graph_spec_init(
        &graph,
        tasks,
        HALA_SCHED_ARRAY_COUNT(tasks),
        dependencies,
        HALA_SCHED_ARRAY_COUNT(dependencies),
        0u,
        workflow_name);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_graph_load_acceptance_sample(&graph, workflow_name);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_thread_pool_template_from_workflow(&template_out, workflow_name);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_foundation_integrity_report_fill(&integrity_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_first_usable_readiness_report_fill(&readiness_report);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_sched_text_builder_appendf(
        &builder,
        "workflow_id=%s\n"
        "asset_manifest_count=%zu\n"
        "formal_object_count=%zu\n"
        "workflow_bundle_count=%zu\n",
        workflow_name,
        hala_sched_asset_manifest_count(),
        hala_sched_formal_object_count(),
        hala_sched_workflow_bundle_count());
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u; index < hala_sched_asset_manifest_count(); ++index) {
        char prefix[48];
        const hala_sched_asset_manifest_entry_t* entry = hala_sched_asset_manifest_at(index);

        if (entry == NULL) {
            return HALA_ERR_INVALID_ARG;
        }
        (void)snprintf(prefix, sizeof(prefix), "asset_manifest[%zu]", index);
        status = hala_sched_append_formatted_section(
            &builder,
            prefix,
            hala_sched_asset_manifest_entry_format_bridge,
            entry);
        if (status != HALA_OK) {
            return status;
        }
    }

    for (index = 0u; index < hala_sched_formal_object_count(); ++index) {
        char prefix[48];
        const hala_sched_formal_object_t* object = hala_sched_formal_object_at(index);

        if (object == NULL) {
            return HALA_ERR_INVALID_ARG;
        }
        (void)snprintf(prefix, sizeof(prefix), "formal_object[%zu]", index);
        status = hala_sched_append_formatted_section(
            &builder,
            prefix,
            hala_sched_formal_object_format_bridge,
            object);
        if (status != HALA_OK) {
            return status;
        }
    }

    status = hala_sched_append_asset_text_section(
        &builder,
        "task_graph_definition_spec",
        "task_graph_definition_spec");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "thread_pool_template",
        hala_sched_thread_pool_template_format_bridge,
        &template_out);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_asset_text_section(
        &builder,
        "device_capability_catalog_template",
        "device_capability_catalog_template");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_asset_text_section(
        &builder,
        "device_topology_snapshot_template",
        "device_topology_snapshot_template");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_asset_text_section(
        &builder,
        "gpu_job_ticket_template",
        "gpu_job_ticket_template");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_asset_text_section(
        &builder,
        "operator_promotion_list",
        "operator_promotion_list");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "workspace_entry",
        hala_sched_workspace_entry_format_bridge,
        hala_sched_workspace_entry_get());
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_asset_text_section(
        &builder,
        "acceptance_gates",
        "scheduler_acceptance_gates");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "acceptance_sample",
        hala_sched_graph_spec_format_bridge,
        &graph);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_asset_text_section(
        &builder,
        "foundation_manifest",
        "scheduler_foundation_freeze_manifest");
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "foundation_packet",
        hala_sched_foundation_packet_format_bridge,
        hala_sched_foundation_packet_get());
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "foundation_integrity_report",
        hala_sched_foundation_integrity_report_format_bridge,
        &integrity_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "first_usable_readiness_report",
        hala_sched_first_usable_readiness_report_format_bridge,
        &readiness_report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_sched_append_formatted_section(
        &builder,
        "workflow_runtime",
        hala_sched_workflow_runtime_format_bridge,
        workflow_name);
    if (status != HALA_OK) {
        return status;
    }

    hala_sched_text_builder_finish(&builder, written);
    return HALA_OK;
}
