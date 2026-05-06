#include "hala_simulate_blockdiag_freeze.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#include <direct.h>
#include <sys/stat.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#if defined(HALA_SIMULATE_BLOCKDIAG_STANDALONE_SIDECAR)
static void* hala_simulate_blockdiag_runtime_calloc(size_t count, size_t elem_size)
{
    return calloc(count, elem_size);
}

static void hala_simulate_blockdiag_runtime_free(void* ptr)
{
    free(ptr);
}

static void* hala_simulate_blockdiag_runtime_pool_alloc(hala_pool_t* pool, size_t bytes)
{
    (void)pool;
    return bytes > 0u ? calloc(1u, bytes) : NULL;
}

static hala_warning_set_t* hala_simulate_blockdiag_runtime_warning_set_create(void)
{
    hala_warning_set_t* warnings =
        (hala_warning_set_t*)hala_simulate_blockdiag_runtime_calloc(1u, sizeof(*warnings));
    if (warnings != NULL) {
        warnings->min_level = HALA_WARN_INFO;
    }
    return warnings;
}

static void hala_simulate_blockdiag_runtime_warning_set_destroy(hala_warning_set_t* warnings)
{
    hala_simulate_blockdiag_runtime_free(warnings);
}

static void hala_simulate_blockdiag_runtime_warning_set_push(
    hala_warning_set_t* warnings,
    hala_warning_level_t level,
    hala_error_domain_t domain,
    int32_t code,
    const char* message,
    const char* file,
    int line)
{
    hala_warning_entry_t* entry = NULL;
    int32_t slot = 0;

    if (warnings == NULL || level < warnings->min_level) {
        return;
    }

    slot = warnings->head % HALA_WARNING_SET_CAPACITY;
    entry = &warnings->entries[slot];
    memset(entry, 0, sizeof(*entry));
    entry->level = level;
    entry->domain = domain;
    entry->code = code;
    entry->file = file;
    entry->line = line;
    if (message != NULL) {
        (void)snprintf(entry->message, sizeof(entry->message), "%s", message);
    }

    warnings->head = (warnings->head + 1) % HALA_WARNING_SET_CAPACITY;
    if (warnings->count < HALA_WARNING_SET_CAPACITY) {
        ++warnings->count;
    } else {
        ++warnings->overflow_count;
    }
}

static void hala_simulate_blockdiag_runtime_diagnostic_snapshot_capture(
    hala_diagnostic_snapshot_t* snapshot)
{
    if (snapshot != NULL) {
        memset(snapshot, 0, sizeof(*snapshot));
    }
}
#else
static void* hala_simulate_blockdiag_runtime_calloc(size_t count, size_t elem_size)
{
    return hala_calloc(count, elem_size);
}

static void hala_simulate_blockdiag_runtime_free(void* ptr)
{
    hala_free(ptr);
}

static void* hala_simulate_blockdiag_runtime_pool_alloc(hala_pool_t* pool, size_t bytes)
{
    return hala_arena_alloc(pool, bytes);
}

static hala_warning_set_t* hala_simulate_blockdiag_runtime_warning_set_create(void)
{
    return hala_warning_set_create();
}

static void hala_simulate_blockdiag_runtime_warning_set_destroy(hala_warning_set_t* warnings)
{
    hala_warning_set_destroy(warnings);
}

static void hala_simulate_blockdiag_runtime_warning_set_push(
    hala_warning_set_t* warnings,
    hala_warning_level_t level,
    hala_error_domain_t domain,
    int32_t code,
    const char* message,
    const char* file,
    int line)
{
    hala_warning_set_push(warnings, level, domain, code, message, file, line);
}

static void hala_simulate_blockdiag_runtime_diagnostic_snapshot_capture(
    hala_diagnostic_snapshot_t* snapshot)
{
    hala_diagnostic_snapshot_capture(snapshot);
}
#endif

#define HALA_SIMULATE_BLOCKDIAG_STATUS(code) ((hala_status_t)(code))

static void* hala_simulate_blockdiag_alloc_block(hala_pool_t* pool, size_t count, size_t elem_size)
{
    size_t bytes = count * elem_size;
    void* ptr = NULL;
    if (bytes == 0u) {
        return NULL;
    }
    if (pool != NULL) {
        ptr = hala_simulate_blockdiag_runtime_pool_alloc(pool, bytes);
        if (ptr != NULL) {
            memset(ptr, 0, bytes);
        }
        return ptr;
    }
    return hala_simulate_blockdiag_runtime_calloc(count, elem_size);
}

static void hala_simulate_blockdiag_free_block(hala_pool_t* pool, void* ptr)
{
    if (pool == NULL && ptr != NULL) {
        hala_simulate_blockdiag_runtime_free(ptr);
    }
}

static void hala_simulate_blockdiag_copy_text(char* dst, size_t dst_size, const char* src)
{
    size_t n = 0u;
    if (dst == NULL || dst_size == 0u) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    n = strlen(src);
    if (n >= dst_size) {
        n = dst_size - 1u;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static int hala_simulate_blockdiag_text_empty(const char* text)
{
    return text == NULL || text[0] == '\0';
}

static FILE* hala_simulate_blockdiag_open_file(const char* path, const char* mode)
{
    FILE* file = NULL;

    if (hala_simulate_blockdiag_text_empty(path) ||
        hala_simulate_blockdiag_text_empty(mode)) {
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

static char* hala_simulate_blockdiag_dup_env_value(const char* name)
{
    char* copy = NULL;
    size_t value_len = 0u;
    const char* value = NULL;

    if (hala_simulate_blockdiag_text_empty(name)) {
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
        copy = (char*)hala_simulate_blockdiag_runtime_calloc(value_len + 1u, sizeof(char));
        if (copy != NULL) {
            memcpy(copy, value, value_len + 1u);
        }
        free(owned_value);
        return copy;
    }
#else
    value = getenv(name);
    if (hala_simulate_blockdiag_text_empty(value)) {
        return NULL;
    }
    value_len = strlen(value);
    copy = (char*)hala_simulate_blockdiag_runtime_calloc(value_len + 1u, sizeof(char));
    if (copy != NULL) {
        memcpy(copy, value, value_len + 1u);
    }
    return copy;
#endif
}

static int hala_simulate_blockdiag_has_text_entry(
    const char items[][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX],
    uint32_t count,
    const char* value)
{
    uint32_t i = 0u;
    if (value == NULL) {
        return 0;
    }
    for (i = 0u; i < count; ++i) {
        if (strcmp(items[i], value) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_simulate_blockdiag_has_long_text_entry(
    const char items[][HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX],
    uint32_t count,
    const char* value)
{
    uint32_t i = 0u;
    if (value == NULL) {
        return 0;
    }
    for (i = 0u; i < count; ++i) {
        if (strcmp(items[i], value) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_simulate_blockdiag_text_entries_are_unique(
    const char items[][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX],
    uint32_t count)
{
    uint32_t i = 0u;
    uint32_t j = 0u;

    for (i = 0u; i < count; ++i) {
        for (j = i + 1u; j < count; ++j) {
            if (strcmp(items[i], items[j]) == 0) {
                return 0;
            }
        }
    }
    return 1;
}

static int hala_simulate_blockdiag_long_text_entries_are_unique(
    const char items[][HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX],
    uint32_t count)
{
    uint32_t i = 0u;
    uint32_t j = 0u;

    for (i = 0u; i < count; ++i) {
        for (j = i + 1u; j < count; ++j) {
            if (strcmp(items[i], items[j]) == 0) {
                return 0;
            }
        }
    }
    return 1;
}

static hala_status_t hala_simulate_blockdiag_append_unique_text_entry(
    char items[][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX],
    uint32_t* count,
    uint32_t max_count,
    const char* value)
{
    HALA_CHECK_PTR(items);
    HALA_CHECK_PTR(count);
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(value));
    if (hala_simulate_blockdiag_has_text_entry(items, *count, value)) {
        return HALA_OK;
    }
    HALA_CHECK_ARG(*count < max_count);
    hala_simulate_blockdiag_copy_text(
        items[(*count)++],
        HALA_SIMULATE_BLOCKDIAG_TEXT_MAX,
        value);
    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_append_unique_long_text_entry(
    char items[][HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX],
    uint32_t* count,
    uint32_t max_count,
    const char* value)
{
    HALA_CHECK_PTR(items);
    HALA_CHECK_PTR(count);
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(value));
    if (hala_simulate_blockdiag_has_long_text_entry(items, *count, value)) {
        return HALA_OK;
    }
    HALA_CHECK_ARG(*count < max_count);
    hala_simulate_blockdiag_copy_text(
        items[(*count)++],
        HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX,
        value);
    return HALA_OK;
}

static int hala_simulate_blockdiag_has_boundary_port_entry(
    const hala_simulate_blockdiag_object_t* object,
    const char* port_id,
    hala_simulate_blockdiag_boundary_role_t boundary_role,
    const char* direction_tag)
{
    uint32_t i = 0u;
    size_t direction_len = 0u;
    if (object == NULL || hala_simulate_blockdiag_text_empty(port_id) || direction_tag == NULL) {
        return 0;
    }
    direction_len = strlen(direction_tag);
    for (i = 0u; i < object->block_count; ++i) {
        const hala_simulate_blockdiag_block_record_t* block = &object->blocks[i];
        size_t block_len = 0u;
        const char* index_text = NULL;
        char* end_ptr = NULL;
        unsigned long port_index = 0ul;
        uint32_t port_limit = 0u;
        if (block->boundary_role != boundary_role) {
            continue;
        }
        block_len = strlen(block->block_id);
        if (strncmp(port_id, block->block_id, block_len) != 0) {
            continue;
        }
        if (strncmp(port_id + block_len, direction_tag, direction_len) != 0) {
            continue;
        }
        index_text = port_id + block_len + direction_len;
        port_index = strtoul(index_text, &end_ptr, 10);
        if (end_ptr == index_text || end_ptr == NULL || *end_ptr != ']' || end_ptr[1] != '\0') {
            continue;
        }
        port_limit = boundary_role == HALA_SIMULATE_BLOCKDIAG_BOUNDARY_OUTPUT
            ? block->output_count
            : block->input_count;
        if (port_index < (unsigned long)port_limit) {
            return 1;
        }
    }
    return 0;
}

static void hala_simulate_blockdiag_init_dense_view(
    hala_dense_desc_t* desc,
    double* data,
    int64_t count)
{
    if (desc == NULL) {
        return;
    }
    memset(desc, 0, sizeof(*desc));
    desc->data = data;
    desc->ndim = 1;
    desc->shape[0] = count;
    desc->strides[0] = (int64_t)sizeof(double);
    desc->scalar_type = HALA_SCALAR_F64;
    desc->elem_size = (uint32_t)sizeof(double);
    desc->layout = HALA_LAYOUT_ROW_MAJOR;
    desc->device_kind = HALA_DEVICE_CPU;
    desc->device_id = -1;
    desc->flags = HALA_TFLAG_CONTIGUOUS | HALA_TFLAG_WRITEABLE;
    desc->numel = count;
    desc->byte_offset = 0;
}

static int hala_simulate_blockdiag_find_parameter(
    const hala_simulate_blockdiag_block_record_t* block,
    const char* key)
{
    uint32_t i = 0u;
    if (block == NULL || key == NULL) {
        return -1;
    }
    for (i = 0u; i < block->parameter_count; ++i) {
        if (strcmp(block->parameter_keys[i], key) == 0) {
            return (int)i;
        }
    }
    return -1;
}

typedef struct {
    uint32_t failure_count;
    char messages[HALA_SIMULATE_BLOCKDIAG_NOTE_MAX][HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
} hala_simulate_blockdiag_contract_probe_report_t;

static void hala_simulate_blockdiag_acceptance_push_message(
    hala_simulate_blockdiag_acceptance_report_t* report,
    const char* message)
{
    if (report == NULL || report->failure_count >= HALA_SIMULATE_BLOCKDIAG_NOTE_MAX) {
        return;
    }
    hala_simulate_blockdiag_copy_text(
        report->messages[report->failure_count],
        HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX,
        message);
    ++report->failure_count;
}

static void hala_simulate_blockdiag_contract_probe_pushf(
    hala_simulate_blockdiag_contract_probe_report_t* report,
    const char* format,
    ...)
{
    va_list args;
    char buffer[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];

    if (report == NULL || format == NULL ||
        report->failure_count >= HALA_SIMULATE_BLOCKDIAG_NOTE_MAX) {
        return;
    }

    va_start(args, format);
    (void)vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    hala_simulate_blockdiag_copy_text(
        report->messages[report->failure_count],
        HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX,
        buffer);
    ++report->failure_count;
}

static void hala_simulate_blockdiag_object_clear_freeze_contract_failures(
    hala_simulate_blockdiag_object_t* object)
{
    if (object == NULL) {
        return;
    }
    object->freeze_contract_failure_count = 0u;
    memset(object->freeze_contract_failures, 0, sizeof(object->freeze_contract_failures));
}

static void hala_simulate_blockdiag_object_add_freeze_contract_failure(
    hala_simulate_blockdiag_object_t* object,
    const char* message)
{
    if (object == NULL || message == NULL ||
        object->freeze_contract_failure_count >= HALA_SIMULATE_BLOCKDIAG_NOTE_MAX) {
        return;
    }
    hala_simulate_blockdiag_copy_text(
        object->freeze_contract_failures[object->freeze_contract_failure_count],
        HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX,
        message);
    ++object->freeze_contract_failure_count;
}

static void hala_simulate_blockdiag_object_apply_freeze_contract_report(
    hala_simulate_blockdiag_object_t* object,
    const hala_simulate_blockdiag_contract_probe_report_t* report)
{
    uint32_t index = 0u;

    if (object == NULL) {
        return;
    }

    hala_simulate_blockdiag_object_clear_freeze_contract_failures(object);
    if (report == NULL) {
        return;
    }

    for (index = 0u; index < report->failure_count; ++index) {
        hala_simulate_blockdiag_object_add_freeze_contract_failure(
            object,
            report->messages[index]);
    }
}

#define HALA_SIMULATE_BLOCKDIAG_OBJECT_VERSION_TEXT "HALA_BLOCK_DIAGRAM_OBJECT_V1"
#define HALA_SIMULATE_BLOCKDIAG_TOPOLOGY_VERSION_TEXT "HALA_CONNECTION_TOPOLOGY_TABLE_V1"
#define HALA_SIMULATE_BLOCKDIAG_LAYOUT_VERSION_TEXT "HALA_LAYOUT_RECORD_V1"
#define HALA_SIMULATE_BLOCKDIAG_SEMANTIC_VERSION_TEXT "HALA_SEMANTIC_CARD_V1"
#define HALA_SIMULATE_BLOCKDIAG_PACKAGE_VERSION_TEXT "HALA_BLOCK_DIAGRAM_PACKAGE_V1"

typedef struct {
    const char* asset_id;
    const char* template_id;
    hala_simulate_blockdiag_commitment_t commitment;
    const char* file_name;
    const char* file_asset;
} hala_simulate_blockdiag_asset_descriptor_t;

static const hala_simulate_blockdiag_asset_descriptor_t HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[] = {
    {
        "foundation_freeze",
        NULL,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
        "blockdiagram_foundation_freeze.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json"
    },
    {
        "foundation_packet",
        NULL,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
        "blockdiagram_foundation_packet.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json"
    },
    {
        "foundation_boundary",
        NULL,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
        "blockdiagram_foundation_boundary.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json"
    },
    {
        "foundation_manifest",
        NULL,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
        "blockdiagram_foundation_manifest.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json"
    },
    {
        "foundation_workspace_entry",
        NULL,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
        "blockdiagram_foundation_workspace_entry.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json"
    },
    {
        "acceptance_evaluation",
        NULL,
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
        "blockdiagram_acceptance_evaluation.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json"
    },
    {
        "teaching_sample",
        "blockdiagram_teaching_sample",
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
        "blockdiagram_teaching_sample.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json"
    },
    {
        "research_sample",
        "blockdiagram_research_sample",
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
        "blockdiagram_research_sample.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json"
    },
    {
        "hardware_promotion_evaluation",
        "blockdiagram_hardware_promotion_evaluation",
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION,
        "blockdiagram_hardware_promotion_evaluation.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json"
    }
};

#define HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(values) \
    ((uint32_t)(sizeof(values) / sizeof((values)[0])))

static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID =
    "workspace_entry.simulate.blockdiagram.foundation";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PACKET_ID =
    "P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_VERSION_SEMANTICS =
    "hala.simulate.blockdiagram.foundation.v1";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_STAGE_NAME =
    "foundation_freeze";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY =
    "hala.workspace.blockdiagram";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SCHEDULER_ENTRY =
    "hala.scheduler.blockdiagram";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PROJECT_ENTRY =
    "hala.project.blockdiagram";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ID =
    "temporary_fmi_import_bridge";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_SCOPE =
    "temporary_fmi_import_bridge_for_internal_validation";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ALLOWED_STAGE =
    "foundation_freeze";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_REPLACEMENT_PLAN =
    "replace bridge with native asset loading before first_usable_capability";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_EXIT_CONDITION =
    "no public workflow depends on external bridge after foundation_freeze";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_VALIDATION_REFERENCE =
    "OpenModelica_capability_threshold_reference";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_BRIDGE_FMI_IMPORT =
    "temporary_bridge_with_exit_plan";
static const char* HALA_SIMULATE_BLOCKDIAG_SURFACE_NAME =
    "simulate_blockdiagram";
static const char* HALA_SIMULATE_BLOCKDIAG_SURFACE_SELECTED_BACKEND =
    "c_ctypes";
static const char* HALA_SIMULATE_BLOCKDIAG_SURFACE_FALLBACK_BACKEND =
    "python";
static const char* const HALA_SIMULATE_BLOCKDIAG_SURFACE_OPERATIONS[] = {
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

typedef struct {
    const char* route_id;
    const char* target;
    const char* const* required_objects;
    uint32_t required_object_count;
    const char* const* workflow_ids;
    uint32_t workflow_id_count;
    const char* const* package_kinds;
    uint32_t package_kind_count;
    const char* workspace_entry;
    const char* scheduler_entry;
    const char* project_entry;
    uint32_t public_entry;
} hala_simulate_blockdiag_workspace_route_spec_t;

typedef struct {
    const char* sample_id;
    const char* template_id;
    const char* scenario;
    const char* package_asset;
    hala_simulate_blockdiag_commitment_t commitment;
    const char* result_package;
    const char* cache_package;
    const char* regression_package;
    const char* const* entry_targets;
    uint32_t entry_target_count;
    const char* const* workflow_ids;
    uint32_t workflow_id_count;
    uint32_t diagnostic_count;
} hala_simulate_blockdiag_public_sample_spec_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    hala_simulate_blockdiag_commitment_t commitment;
    const char* const* required_workflows;
    uint32_t required_workflow_count;
} hala_simulate_blockdiag_foundation_formal_object_spec_t;

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_DESKTOP_REQUIRED_OBJECTS[] = {
    "block_diagram_object",
    "layout_record",
    "semantic_card"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_DESKTOP_WORKFLOW_IDS[] = {
    "model_object_modeling_and_system_boundary_confirmation",
    "asset_loading_and_component_configuration"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_DESKTOP_PACKAGE_KINDS[] = {
    "model_and_simulation_result_object_package"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_SCHEDULER_REQUIRED_OBJECTS[] = {
    "block_diagram_object",
    "connection_topology_table",
    "semantic_card"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_SCHEDULER_WORKFLOW_IDS[] = {
    "asset_loading_and_component_configuration",
    "solver_strategy_and_experiment_configuration"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_SCHEDULER_PACKAGE_KINDS[] = {
    "model_and_simulation_result_object_package",
    "component_and_solver_cache_package"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_PROJECT_REQUIRED_OBJECTS[] = {
    "block_diagram_object",
    "connection_topology_table",
    "layout_record",
    "semantic_card"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_PROJECT_WORKFLOW_IDS[] = {
    "model_object_modeling_and_system_boundary_confirmation",
    "asset_loading_and_component_configuration",
    "solver_strategy_and_experiment_configuration"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_PROJECT_PACKAGE_KINDS[] = {
    "model_and_simulation_result_object_package",
    "component_and_solver_cache_package",
    "industry_model_and_regression_sample_package"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_ENTRY_TARGETS[] = {
    "unified_desktop_shell_workspace",
    "unified_task_scheduler",
    "unified_project_engineering_space"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_WORKFLOW_IDS[] = {
    "model_object_modeling_and_system_boundary_confirmation",
    "asset_loading_and_component_configuration",
    "solver_strategy_and_experiment_configuration"
};

static const hala_simulate_blockdiag_workspace_route_spec_t
    HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS[] = {
        {
            "route.blockdiagram.desktop_shell",
            "unified_desktop_shell_workspace",
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_DESKTOP_REQUIRED_OBJECTS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_DESKTOP_REQUIRED_OBJECTS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_DESKTOP_WORKFLOW_IDS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_DESKTOP_WORKFLOW_IDS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_DESKTOP_PACKAGE_KINDS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_DESKTOP_PACKAGE_KINDS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SCHEDULER_ENTRY,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PROJECT_ENTRY,
            1u
        },
        {
            "route.blockdiagram.task_scheduler",
            "unified_task_scheduler",
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_SCHEDULER_REQUIRED_OBJECTS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_SCHEDULER_REQUIRED_OBJECTS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_SCHEDULER_WORKFLOW_IDS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_SCHEDULER_WORKFLOW_IDS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_SCHEDULER_PACKAGE_KINDS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_SCHEDULER_PACKAGE_KINDS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SCHEDULER_ENTRY,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PROJECT_ENTRY,
            1u
        },
        {
            "route.blockdiagram.project_space",
            "unified_project_engineering_space",
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_PROJECT_REQUIRED_OBJECTS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_PROJECT_REQUIRED_OBJECTS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_PROJECT_WORKFLOW_IDS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_PROJECT_WORKFLOW_IDS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_PROJECT_PACKAGE_KINDS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ROUTE_PROJECT_PACKAGE_KINDS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SCHEDULER_ENTRY,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PROJECT_ENTRY,
            1u
        }
    };

static const hala_simulate_blockdiag_public_sample_spec_t
    HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS[] = {
        {
            "blockdiagram_teaching_sample",
            "blockdiagram_teaching_sample",
            "Block-diagram teaching sample",
            "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json",
            HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
            "model_and_simulation_result_object_package",
            "component_and_solver_cache_package",
            "industry_model_and_regression_sample_package",
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_ENTRY_TARGETS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_ENTRY_TARGETS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_WORKFLOW_IDS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_WORKFLOW_IDS),
            0u
        },
        {
            "blockdiagram_research_sample",
            "blockdiagram_research_sample",
            "Multi-domain component library research reproduction",
            "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json",
            HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
            "model_and_simulation_result_object_package",
            "component_and_solver_cache_package",
            "industry_model_and_regression_sample_package",
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_ENTRY_TARGETS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_ENTRY_TARGETS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_WORKFLOW_IDS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_WORKFLOW_IDS),
            0u
        }
    };

static const hala_simulate_blockdiag_public_sample_spec_t
    HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_SAMPLE_SPECS[] = {
        {
            "blockdiagram_hardware_promotion_evaluation",
            "blockdiagram_hardware_promotion_evaluation",
            "AVX2 AVX-512 CUDA promotion evaluation",
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json",
            HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION,
            "model_and_simulation_result_object_package",
            "component_and_solver_cache_package",
            "industry_model_and_regression_sample_package",
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_ENTRY_TARGETS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_ENTRY_TARGETS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_WORKFLOW_IDS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SAMPLE_WORKFLOW_IDS),
            0u
        }
    };

typedef struct {
    const char* key;
    double value;
    const char* unit;
} hala_simulate_blockdiag_parameter_spec_t;

typedef struct {
    const char* block_id;
    const char* display_name;
    const char* kind;
    uint32_t input_count;
    uint32_t output_count;
    uint32_t direct_feedthrough;
    hala_simulate_blockdiag_boundary_role_t boundary_role;
    const hala_simulate_blockdiag_parameter_spec_t* parameters;
    uint32_t parameter_count;
} hala_simulate_blockdiag_block_spec_t;

typedef struct {
    const char* connection_id;
    const char* source_block_id;
    uint32_t source_port_index;
    const char* target_block_id;
    uint32_t target_port_index;
    double gain;
    double delay_s;
} hala_simulate_blockdiag_connection_spec_t;

typedef struct {
    const char* block_id;
    double x;
    double y;
    double width;
    double height;
    uint32_t layer;
} hala_simulate_blockdiag_layout_node_spec_t;

typedef struct {
    const char* source_id;
    const char* target_id;
    double x0;
    double y0;
    double x1;
    double y1;
} hala_simulate_blockdiag_layout_wire_spec_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    const hala_simulate_blockdiag_block_spec_t* blocks;
    uint32_t block_count;
    const char* topology_id;
    const hala_simulate_blockdiag_connection_spec_t* connections;
    uint32_t connection_count;
    const char* layout_id;
    const char* canvas_name;
    double viewport_width;
    double viewport_height;
    const hala_simulate_blockdiag_layout_node_spec_t* nodes;
    uint32_t node_count;
    const hala_simulate_blockdiag_layout_wire_spec_t* wires;
    uint32_t wire_count;
    const char* card_id;
    const char* card_title;
    const char* card_summary;
    const char* const* public_promises;
    uint32_t public_promise_count;
    const char* const* internal_only;
    uint32_t internal_only_count;
    const char* const* promotion_steps;
    uint32_t promotion_step_count;
    const char* const* solver_profiles;
    uint32_t solver_profile_count;
    const char* const* boundary_inputs;
    uint32_t boundary_input_count;
    const char* const* boundary_outputs;
    uint32_t boundary_output_count;
    const char* external_bridge_scope;
    const char* replacement_plan;
    const char* exit_condition;
    double functional_threshold;
    double numerical_threshold;
    double performance_threshold;
    double min_samples_per_second;
    double max_compile_seconds;
    double max_simulation_seconds;
    uint32_t max_nonfinite_signals;
} hala_simulate_blockdiag_bundle_spec_t;

typedef hala_status_t (*hala_simulate_blockdiag_semantic_text_adder_t)(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* text);

static const char* const HALA_SIMULATE_BLOCKDIAG_SHARED_WORKFLOWS[] = {
    "model_object_modeling_and_system_boundary_confirmation",
    "asset_loading_and_component_configuration",
    "solver_strategy_and_experiment_configuration"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS[] = {
    "unified_desktop_shell_workspace",
    "unified_task_scheduler",
    "unified_project_engineering_space"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS[] = {
    "model_and_simulation_result_object_package",
    "component_and_solver_cache_package",
    "industry_model_and_regression_sample_package"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_SHARED_REFERENCE_PROFILES[] = {
    "Simulink_workflow_reference",
    "OpenModelica_capability_threshold_reference",
    "Modelica_result_interpretation_reference"
};

typedef struct {
    const char* metric_id;
    double value;
} hala_simulate_blockdiag_acceptance_metric_spec_t;

typedef struct {
    const char* version;
    const char* diagram_name;
    double functional_completeness;
    double numerical_stability;
    double performance_ceiling;
    double compile_seconds;
    double simulation_seconds;
    double samples_per_second;
    uint32_t nonfinite_signal_count;
    double functional_threshold;
    double numerical_threshold;
    double performance_threshold;
    double min_samples_per_second;
    double max_compile_seconds;
    double max_simulation_seconds;
    uint32_t max_nonfinite_signals;
    uint32_t diagnostic_count;
} hala_simulate_blockdiag_acceptance_case_report_spec_t;

static const hala_simulate_blockdiag_acceptance_metric_spec_t
    HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_METRICS[] = {
        { "formal_object_coverage_ratio", 1.0 },
        { "required_workflow_coverage_ratio", 1.0 },
        { "capability_contract_coverage_ratio", 1.0 },
        { "module_relationship_coverage_ratio", 1.0 },
        { "stage_deliverable_coverage_ratio", 1.0 },
        { "bridge_plan_coverage_ratio", 1.0 },
        { "promotion_rule_coverage_ratio", 1.0 },
        { "workflow_acceptance_case_coverage_ratio", 1.0 },
        { "frozen_sample_reproducibility_ratio", 1.0 },
        { "whole_machine_route_coverage_ratio", 1.0 },
        { "finite_signal_ratio_and_nonfinite_count", 1.0 },
        { "normalized_samples_per_second_ratio", 1.0 },
        { "acceptance_pass_ratio", 1.0 },
        { "native_self_check_available_ratio", 0.0 },
        { "native_self_check_pass_ratio", 0.0 },
        { "native_self_check_freeze_readiness_ratio", 1.0 },
        { "native_self_check_source_contract_ratio", 1.0 },
        { "native_source_contract_marker_coverage_ratio", 1.0 }
    };

static const hala_simulate_blockdiag_acceptance_case_report_spec_t
    HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_REPORT_SPECS[] = {
        {
            "HALA_BLOCK_DIAGRAM_ACCEPTANCE_V1",
            "BlockDiagramTeachingSample",
            1.0,
            1.0,
            1.0,
            3.779999997277628e-05,
            0.0052083000000493485,
            288577.8468954859,
            0u,
            0.95,
            1.0,
            1.0,
            1500.0,
            0.5,
            1.0,
            0u,
            0u
        },
        {
            "HALA_BLOCK_DIAGRAM_ACCEPTANCE_V1",
            "MultiDomainResearchReproSample",
            0.96,
            1.0,
            1.0,
            6.660000008196221e-05,
            0.28114259999983915,
            12474.096775095652,
            0u,
            0.95,
            1.0,
            1.0,
            1500.0,
            0.75,
            1.25,
            0u,
            0u
        }
    };

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS[] = {
    "block_diagram_object",
    "connection_topology_table",
    "layout_record",
    "semantic_card"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_CAPABILITIES[] = {
    "formal_block_diagram_object",
    "formal_connection_topology_table",
    "formal_layout_record",
    "formal_semantic_card",
    "formal_parameter_units_and_boundary_roles",
    "builtin_block_package_loading",
    "workflow_model_object_modeling_and_system_boundary_confirmation",
    "workflow_asset_loading_and_component_configuration",
    "workflow_solver_strategy_and_experiment_configuration",
    "blockdiagram_foundation_packet",
    "blockdiagram_acceptance_suite"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_CAPABILITIES[] = {
    "Simulink_workflow_reference",
    "OpenModelica_capability_threshold_reference",
    "Modelica_result_interpretation_reference",
    "format_bridge_exit_plan",
    "avx2_realtime_component_evaluation",
    "avx512_batch_simulation_evaluation",
    "cuda_parameter_scan_evaluation"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_BLOCK_DIAGRAM[] = {
    "model_object_modeling_and_system_boundary_confirmation",
    "asset_loading_and_component_configuration",
    "solver_strategy_and_experiment_configuration"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_TOPOLOGY[] = {
    "asset_loading_and_component_configuration",
    "solver_strategy_and_experiment_configuration"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_LAYOUT[] = {
    "model_object_modeling_and_system_boundary_confirmation",
    "asset_loading_and_component_configuration"
};

static const hala_simulate_blockdiag_foundation_formal_object_spec_t
    HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FORMAL_OBJECT_SPECS[] = {
        {
            "block_diagram_object",
            "Block Diagram Object",
            "model_and_simulation_result_object_package/block_diagram_object",
            HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
            HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_BLOCK_DIAGRAM,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_BLOCK_DIAGRAM)
        },
        {
            "connection_topology_table",
            "Connection Topology Table",
            "component_and_solver_cache_package/connection_topology_table",
            HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
            HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_TOPOLOGY,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_TOPOLOGY)
        },
        {
            "layout_record",
            "Layout Record",
            "model_and_simulation_result_object_package/layout_record",
            HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
            HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_LAYOUT,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_LAYOUT)
        },
        {
            "semantic_card",
            "Semantic Card",
            "model_and_simulation_result_object_package/semantic_card",
            HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
            HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_BLOCK_DIAGRAM,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_WORKFLOWS_BLOCK_DIAGRAM)
        }
    };

static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_REQUIRED_STAGE =
    "first_usable_capability";

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_SOURCE_CONTRACT_ASSETS[] = {
    "csrc/legacy/simulate/hala_simulate_blockdiag_freeze.h",
    "csrc/legacy/simulate/hala_simulate_blockdiag_freeze.c"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_REQUIRED_SOURCE_MARKERS[] = {
    "parameter_schema_version",
    "promotion_steps",
    "solver_profiles",
    "boundary_inputs",
    "boundary_outputs",
    "min_samples_per_second",
    "max_compile_seconds",
    "max_simulation_seconds",
    "max_nonfinite_signals",
    "hala_simulate_blockdiag_semantic_card_add_promotion_step",
    "hala_simulate_blockdiag_semantic_card_add_solver_profile",
    "hala_simulate_blockdiag_semantic_card_add_boundary_input",
    "hala_simulate_blockdiag_semantic_card_add_boundary_output",
    "hala_simulate_blockdiag_acceptance_configure",
    "aligned with shared numeric special-function core",
    "aligned with frozen parameter schema and boundary role semantics"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_RUNTIME_ALIGNMENT[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_HARDWARE_EVALUATION_LANES[] = {
    "avx2_realtime_component_evaluation",
    "avx512_batch_simulation_evaluation",
    "cuda_parameter_scan_evaluation"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_PROMOTION_RULE_CAPABILITIES[] = {
    "format_bridge_exit_plan",
    "avx2_realtime_component_evaluation",
    "avx512_batch_simulation_evaluation",
    "cuda_parameter_scan_evaluation"
};

static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_SIMULINK =
    "workflow_reference_only";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_OPENMODELICA =
    "capability_threshold_and_template_reference_only";
static const char* HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_MODELICA_RESULT =
    "reference_only";

static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_GATE_COUNT = 10u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_TEMPLATE_ASSET_COUNT = 3u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_STAGE_DELIVERABLE_COUNT = 10u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_COUNT = 2u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_METRIC_COUNT = 18u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_DIAGNOSTIC_COUNT = 3u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_TEMPLATE_ASSET_COUNT = 2u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_TEMPLATE_ASSET_COUNT = 1u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_STAGE_DELIVERABLE_COUNT = 9u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_STAGE_DELIVERABLE_COUNT = 1u;
static const uint32_t HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_ACCEPTANCE_CASE_COUNT = 1u;

static const char* const HALA_SIMULATE_BLOCKDIAG_SHARED_NOTES[] = {
    "aligned with hala_runtime error and diagnostic semantics",
    "aligned with hala_memory pool-backed object and cache allocation",
    "aligned with hala_container dense and sparse descriptor payloads",
    "aligned with shared numeric special-function core",
    "aligned with frozen parameter schema and boundary role semantics"
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_TEACHING_STEP_PARAMS[] = {
    { "step_time", 0.5, "s" },
    { "initial_value", 0.0, "" },
    { "final_value", 1.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_TEACHING_INTEGRATOR_PARAMS[] = {
    { "initial_value", 0.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_TEACHING_GAIN_PARAMS[] = {
    { "K", 2.0, "" }
};

static const hala_simulate_blockdiag_block_spec_t HALA_SIMULATE_BLOCKDIAG_TEACHING_BLOCKS[] = {
    {
        "step",
        "step",
        "Step",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        HALA_SIMULATE_BLOCKDIAG_TEACHING_STEP_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_STEP_PARAMS)
    },
    {
        "integrator",
        "integrator",
        "Integrator",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_OUTPUT,
        HALA_SIMULATE_BLOCKDIAG_TEACHING_INTEGRATOR_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_INTEGRATOR_PARAMS)
    },
    {
        "gain",
        "gain",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_TEACHING_GAIN_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_GAIN_PARAMS)
    }
};

static const hala_simulate_blockdiag_connection_spec_t HALA_SIMULATE_BLOCKDIAG_TEACHING_CONNECTIONS[] = {
    { "step_to_gain", "step", 0u, "gain", 0u, 1.0, 0.0 },
    { "gain_to_integrator", "gain", 0u, "integrator", 0u, 1.0, 0.0 }
};

static const hala_simulate_blockdiag_layout_node_spec_t HALA_SIMULATE_BLOCKDIAG_TEACHING_NODES[] = {
    { "step", 40.0, 40.0, 180.0, 88.0, 0u },
    { "gain", 280.0, 40.0, 180.0, 88.0, 1u },
    { "integrator", 520.0, 40.0, 180.0, 88.0, 2u }
};

static const hala_simulate_blockdiag_layout_wire_spec_t HALA_SIMULATE_BLOCKDIAG_TEACHING_WIRES[] = {
    { "step", "gain", 220.0, 84.0, 280.0, 84.0 },
    { "gain", "integrator", 460.0, 84.0, 520.0, 84.0 }
};

static const char* const HALA_SIMULATE_BLOCKDIAG_TEACHING_PUBLIC_PROMISES[] = {
    "teaching_sample_freeze",
    "builtin_block_package_loading",
    "public_asset_package_export",
    "acceptance_baseline_run"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_TEACHING_INTERNAL_ONLY[] = {
    "sim_reference_migration_check"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_TEACHING_PROMOTION_STEPS[] = {
    "freeze_semantics",
    "publish_sample",
    "reuse_in_courseware_and_regression"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_TEACHING_SOLVER_PROFILES[] = {
    "fixed_step_euler"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_TEACHING_BOUNDARY_OUTPUTS[] = {
    "integrator.out[0]"
};

static const hala_simulate_blockdiag_bundle_spec_t HALA_SIMULATE_BLOCKDIAG_TEACHING_BUNDLE_SPEC = {
    "BlockDiagramTeachingSample_object",
    "BlockDiagramTeachingSample",
    HALA_SIMULATE_BLOCKDIAG_TEACHING_BLOCKS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_BLOCKS),
    "BlockDiagramTeachingSample_topology",
    HALA_SIMULATE_BLOCKDIAG_TEACHING_CONNECTIONS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_CONNECTIONS),
    "BlockDiagramTeachingSample_layout",
    "BlockDiagramTeachingSample_canvas",
    1280.0,
    720.0,
    HALA_SIMULATE_BLOCKDIAG_TEACHING_NODES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_NODES),
    HALA_SIMULATE_BLOCKDIAG_TEACHING_WIRES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_WIRES),
    "BlockDiagramTeachingSample_semantic_card",
    "BlockDiagramTeachingSample",
    "Teaching sample for formal block-diagram modeling freeze.",
    HALA_SIMULATE_BLOCKDIAG_TEACHING_PUBLIC_PROMISES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_PUBLIC_PROMISES),
    HALA_SIMULATE_BLOCKDIAG_TEACHING_INTERNAL_ONLY,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_INTERNAL_ONLY),
    HALA_SIMULATE_BLOCKDIAG_TEACHING_PROMOTION_STEPS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_PROMOTION_STEPS),
    HALA_SIMULATE_BLOCKDIAG_TEACHING_SOLVER_PROFILES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_SOLVER_PROFILES),
    NULL,
    0u,
    HALA_SIMULATE_BLOCKDIAG_TEACHING_BOUNDARY_OUTPUTS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_TEACHING_BOUNDARY_OUTPUTS),
    "",
    "",
    "",
    0.95,
    1.0,
    1.0,
    1500.0,
    0.50,
    1.00,
    0u
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_REFERENCE_PARAMS[] = {
    { "value", 1.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_DISTURBANCE_PARAMS[] = {
    { "value", 0.1, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_TRANSPORT_PARAMS[] = {
    { "steps", 1.0, "samples" },
    { "initial_value", 0.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_PLANT_STATE_PARAMS[] = {
    { "initial_value", 0.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_PLANT_INPUT_PARAMS[] = {
    { "weight_0", 1.0, "" },
    { "weight_1", 1.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_ERROR_SUM_PARAMS[] = {
    { "weight_0", 1.0, "" },
    { "weight_1", -1.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_CONTROLLER_PARAMS[] = {
    { "K", 0.8, "" }
};

static const hala_simulate_blockdiag_block_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_BLOCKS[] = {
    {
        "reference",
        "reference",
        "Constant",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        HALA_SIMULATE_BLOCKDIAG_RESEARCH_REFERENCE_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_REFERENCE_PARAMS)
    },
    {
        "disturbance",
        "disturbance",
        "Constant",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        HALA_SIMULATE_BLOCKDIAG_RESEARCH_DISTURBANCE_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_DISTURBANCE_PARAMS)
    },
    {
        "transport",
        "transport",
        "Delay",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_RESEARCH_TRANSPORT_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_TRANSPORT_PARAMS)
    },
    {
        "plant_state",
        "plant_state",
        "Integrator",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_RESEARCH_PLANT_STATE_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_PLANT_STATE_PARAMS)
    },
    {
        "plant_input",
        "plant_input",
        "Sum",
        2u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_RESEARCH_PLANT_INPUT_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_PLANT_INPUT_PARAMS)
    },
    {
        "error_sum",
        "error_sum",
        "Sum",
        2u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_RESEARCH_ERROR_SUM_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_ERROR_SUM_PARAMS)
    },
    {
        "controller",
        "controller",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_RESEARCH_CONTROLLER_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_CONTROLLER_PARAMS)
    }
};

static const hala_simulate_blockdiag_connection_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_CONNECTIONS[] = {
    { "reference_to_error_sum", "reference", 0u, "error_sum", 0u, 1.0, 0.0 },
    { "plant_state_to_error_sum", "plant_state", 0u, "error_sum", 1u, 1.0, 0.0 },
    { "error_sum_to_controller", "error_sum", 0u, "controller", 0u, 1.0, 0.0 },
    { "controller_to_transport", "controller", 0u, "transport", 0u, 1.0, 0.0 },
    { "transport_to_plant_input", "transport", 0u, "plant_input", 0u, 1.0, 0.0 },
    { "disturbance_to_plant_input", "disturbance", 0u, "plant_input", 1u, 1.0, 0.0 },
    { "plant_input_to_plant_state", "plant_input", 0u, "plant_state", 0u, 1.0, 0.0 }
};

static const hala_simulate_blockdiag_layout_node_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_NODES[] = {
    { "reference", 40.0, 40.0, 180.0, 88.0, 0u },
    { "disturbance", 40.0, 180.0, 180.0, 88.0, 0u },
    { "transport", 40.0, 320.0, 180.0, 88.0, 0u },
    { "plant_state", 40.0, 460.0, 180.0, 88.0, 0u },
    { "plant_input", 280.0, 40.0, 180.0, 88.0, 1u },
    { "error_sum", 280.0, 180.0, 180.0, 88.0, 1u },
    { "controller", 520.0, 40.0, 180.0, 88.0, 2u }
};

static const hala_simulate_blockdiag_layout_wire_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_WIRES[] = {
    { "reference", "error_sum", 220.0, 84.0, 280.0, 224.0 },
    { "plant_state", "error_sum", 220.0, 504.0, 280.0, 224.0 },
    { "error_sum", "controller", 460.0, 224.0, 520.0, 84.0 },
    { "controller", "transport", 700.0, 84.0, 40.0, 364.0 },
    { "transport", "plant_input", 220.0, 364.0, 280.0, 84.0 },
    { "disturbance", "plant_input", 220.0, 224.0, 280.0, 84.0 },
    { "plant_input", "plant_state", 460.0, 84.0, 40.0, 504.0 }
};

static const char* const HALA_SIMULATE_BLOCKDIAG_RESEARCH_PUBLIC_PROMISES[] = {
    "research_sample_freeze",
    "builtin_block_package_loading",
    "topology_and_layout_export",
    "formal_acceptance_regression"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_RESEARCH_INTERNAL_ONLY[] = {
    "hardware_path_roi_review",
    "format_bridge_exit_plan"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_RESEARCH_PROMOTION_STEPS[] = {
    "freeze_acceptance_sample",
    "promote_public_research_workflow",
    "close_cross_module_coupling",
    "promote_hardware_benchmarks_if_roi_positive"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_RESEARCH_SOLVER_PROFILES[] = {
    "fixed_step_euler",
    "fixed_step_rk4"
};

static const hala_simulate_blockdiag_bundle_spec_t HALA_SIMULATE_BLOCKDIAG_RESEARCH_BUNDLE_SPEC = {
    "MultiDomainResearchReproSample_object",
    "MultiDomainResearchReproSample",
    HALA_SIMULATE_BLOCKDIAG_RESEARCH_BLOCKS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_BLOCKS),
    "MultiDomainResearchReproSample_topology",
    HALA_SIMULATE_BLOCKDIAG_RESEARCH_CONNECTIONS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_CONNECTIONS),
    "MultiDomainResearchReproSample_layout",
    "MultiDomainResearchReproSample_canvas",
    1280.0,
    720.0,
    HALA_SIMULATE_BLOCKDIAG_RESEARCH_NODES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_NODES),
    HALA_SIMULATE_BLOCKDIAG_RESEARCH_WIRES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_WIRES),
    "MultiDomainResearchReproSample_semantic_card",
    "MultiDomainResearchReproSample",
    "Research reproduction sample for multi-domain component libraries and formal acceptance regression.",
    HALA_SIMULATE_BLOCKDIAG_RESEARCH_PUBLIC_PROMISES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_PUBLIC_PROMISES),
    HALA_SIMULATE_BLOCKDIAG_RESEARCH_INTERNAL_ONLY,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_INTERNAL_ONLY),
    HALA_SIMULATE_BLOCKDIAG_RESEARCH_PROMOTION_STEPS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_PROMOTION_STEPS),
    HALA_SIMULATE_BLOCKDIAG_RESEARCH_SOLVER_PROFILES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_RESEARCH_SOLVER_PROFILES),
    NULL,
    0u,
    NULL,
    0u,
    "temporary_fmi_import_bridge_for_internal_validation",
    "replace bridge with native asset loading before first_usable_capability",
    "no public workflow depends on external bridge after foundation_freeze",
    0.95,
    1.0,
    1.0,
    1500.0,
    0.75,
    1.25,
    0u
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_REALTIME_REFERENCE_PARAMS[] = {
    { "step_time", 0.25, "s" },
    { "initial_value", 0.0, "" },
    { "final_value", 1.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_BATCH_REFERENCE_PARAMS[] = {
    { "value", 4.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_BATCH_WINDOW_PARAMS[] = {
    { "steps", 2.0, "samples" },
    { "initial_value", 4.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_SCAN_REFERENCE_PARAMS[] = {
    { "value", 2.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_SCAN_QUEUE_PARAMS[] = {
    { "steps", 1.0, "samples" },
    { "initial_value", 2.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_ROI_ACCUMULATOR_PARAMS[] = {
    { "initial_value", 0.0, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_AVX2_PARAMS[] = {
    { "K", 1.15, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_AVX512_PARAMS[] = {
    { "K", 0.35, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_CUDA_PARAMS[] = {
    { "K", 0.55, "" }
};

static const hala_simulate_blockdiag_parameter_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_SUM_PARAMS[] = {
    { "weight_0", 1.0, "" },
    { "weight_1", 1.0, "" },
    { "weight_2", 1.0, "" }
};

static const hala_simulate_blockdiag_block_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_BLOCKS[] = {
    {
        "realtime_reference",
        "realtime_reference",
        "Step",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_REALTIME_REFERENCE_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_REALTIME_REFERENCE_PARAMS)
    },
    {
        "batch_reference",
        "batch_reference",
        "Constant",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_BATCH_REFERENCE_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_BATCH_REFERENCE_PARAMS)
    },
    {
        "batch_window",
        "batch_window",
        "Delay",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_BATCH_WINDOW_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_BATCH_WINDOW_PARAMS)
    },
    {
        "scan_reference",
        "scan_reference",
        "Constant",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_SCAN_REFERENCE_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_SCAN_REFERENCE_PARAMS)
    },
    {
        "scan_queue",
        "scan_queue",
        "Delay",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_SCAN_QUEUE_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_SCAN_QUEUE_PARAMS)
    },
    {
        "roi_accumulator",
        "roi_accumulator",
        "Integrator",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_OUTPUT,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_ROI_ACCUMULATOR_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_ROI_ACCUMULATOR_PARAMS)
    },
    {
        "avx2_realtime_lane",
        "avx2_realtime_lane",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_AVX2_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_AVX2_PARAMS)
    },
    {
        "avx512_batch_lane",
        "avx512_batch_lane",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_AVX512_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_AVX512_PARAMS)
    },
    {
        "cuda_scan_lane",
        "cuda_scan_lane",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_CUDA_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_CUDA_PARAMS)
    },
    {
        "hardware_roi_sum",
        "hardware_roi_sum",
        "Sum",
        3u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        HALA_SIMULATE_BLOCKDIAG_HARDWARE_SUM_PARAMS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_SUM_PARAMS)
    }
};

static const hala_simulate_blockdiag_connection_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_CONNECTIONS[] = {
    { "realtime_reference_to_avx2_lane", "realtime_reference", 0u, "avx2_realtime_lane", 0u, 1.0, 0.0 },
    { "avx2_lane_to_hardware_roi_sum", "avx2_realtime_lane", 0u, "hardware_roi_sum", 0u, 1.0, 0.0 },
    { "batch_reference_to_batch_window", "batch_reference", 0u, "batch_window", 0u, 1.0, 0.0 },
    { "batch_window_to_avx512_lane", "batch_window", 0u, "avx512_batch_lane", 0u, 1.0, 0.0 },
    { "avx512_lane_to_hardware_roi_sum", "avx512_batch_lane", 0u, "hardware_roi_sum", 1u, 1.0, 0.0 },
    { "scan_reference_to_scan_queue", "scan_reference", 0u, "scan_queue", 0u, 1.0, 0.0 },
    { "scan_queue_to_cuda_lane", "scan_queue", 0u, "cuda_scan_lane", 0u, 1.0, 0.0 },
    { "cuda_lane_to_hardware_roi_sum", "cuda_scan_lane", 0u, "hardware_roi_sum", 2u, 1.0, 0.0 },
    { "hardware_roi_sum_to_roi_accumulator", "hardware_roi_sum", 0u, "roi_accumulator", 0u, 1.0, 0.0 }
};

static const hala_simulate_blockdiag_layout_node_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_NODES[] = {
    { "realtime_reference", 40.0, 60.0, 200.0, 88.0, 0u },
    { "batch_reference", 40.0, 220.0, 200.0, 88.0, 0u },
    { "scan_reference", 40.0, 380.0, 200.0, 88.0, 0u },
    { "avx2_realtime_lane", 320.0, 60.0, 200.0, 88.0, 1u },
    { "batch_window", 320.0, 220.0, 200.0, 88.0, 1u },
    { "scan_queue", 320.0, 380.0, 200.0, 88.0, 1u },
    { "avx512_batch_lane", 600.0, 220.0, 220.0, 88.0, 2u },
    { "cuda_scan_lane", 600.0, 380.0, 220.0, 88.0, 2u },
    { "hardware_roi_sum", 900.0, 220.0, 220.0, 88.0, 3u },
    { "roi_accumulator", 1180.0, 220.0, 220.0, 88.0, 4u }
};

static const hala_simulate_blockdiag_layout_wire_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_WIRES[] = {
    { "realtime_reference", "avx2_realtime_lane", 240.0, 104.0, 320.0, 104.0 },
    { "avx2_realtime_lane", "hardware_roi_sum", 520.0, 104.0, 900.0, 264.0 },
    { "batch_reference", "batch_window", 240.0, 264.0, 320.0, 264.0 },
    { "batch_window", "avx512_batch_lane", 520.0, 264.0, 600.0, 264.0 },
    { "avx512_batch_lane", "hardware_roi_sum", 820.0, 264.0, 900.0, 264.0 },
    { "scan_reference", "scan_queue", 240.0, 424.0, 320.0, 424.0 },
    { "scan_queue", "cuda_scan_lane", 520.0, 424.0, 600.0, 424.0 },
    { "cuda_scan_lane", "hardware_roi_sum", 820.0, 424.0, 900.0, 264.0 },
    { "hardware_roi_sum", "roi_accumulator", 1120.0, 264.0, 1180.0, 264.0 }
};

static const char* const HALA_SIMULATE_BLOCKDIAG_HARDWARE_PUBLIC_PROMISES[] = {
    "hardware_promotion_lane_freeze",
    "performance_profile_export",
    "roi_regression_capture"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_HARDWARE_INTERNAL_ONLY[] = {
    "format_bridge_exit_plan",
    "avx2_realtime_component_evaluation",
    "avx512_batch_simulation_evaluation",
    "cuda_parameter_scan_evaluation"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_HARDWARE_PROMOTION_STEPS[] = {
    "freeze_internal_performance_lane",
    "validate_realtime_component_roi",
    "validate_batch_simulation_roi",
    "validate_parameter_scan_roi",
    "promote_selected_hardware_path"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_HARDWARE_SOLVER_PROFILES[] = {
    "fixed_step_euler",
    "fixed_step_rk4"
};

static const char* const HALA_SIMULATE_BLOCKDIAG_HARDWARE_BOUNDARY_OUTPUTS[] = {
    "roi_accumulator.out[0]"
};

static const hala_simulate_blockdiag_bundle_spec_t HALA_SIMULATE_BLOCKDIAG_HARDWARE_BUNDLE_SPEC = {
    "BlockDiagramHardwarePromotionEvaluation_object",
    "BlockDiagramHardwarePromotionEvaluation",
    HALA_SIMULATE_BLOCKDIAG_HARDWARE_BLOCKS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_BLOCKS),
    "BlockDiagramHardwarePromotionEvaluation_topology",
    HALA_SIMULATE_BLOCKDIAG_HARDWARE_CONNECTIONS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_CONNECTIONS),
    "BlockDiagramHardwarePromotionEvaluation_layout",
    "BlockDiagramHardwarePromotionEvaluation_canvas",
    1440.0,
    900.0,
    HALA_SIMULATE_BLOCKDIAG_HARDWARE_NODES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_NODES),
    HALA_SIMULATE_BLOCKDIAG_HARDWARE_WIRES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_WIRES),
    "BlockDiagramHardwarePromotionEvaluation_semantic_card",
    "BlockDiagramHardwarePromotionEvaluation",
    "Internal hardware-promotion evaluation lane for staged AVX2, AVX-512, and CUDA ROI validation.",
    HALA_SIMULATE_BLOCKDIAG_HARDWARE_PUBLIC_PROMISES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_PUBLIC_PROMISES),
    HALA_SIMULATE_BLOCKDIAG_HARDWARE_INTERNAL_ONLY,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_INTERNAL_ONLY),
    HALA_SIMULATE_BLOCKDIAG_HARDWARE_PROMOTION_STEPS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_PROMOTION_STEPS),
    HALA_SIMULATE_BLOCKDIAG_HARDWARE_SOLVER_PROFILES,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_SOLVER_PROFILES),
    NULL,
    0u,
    HALA_SIMULATE_BLOCKDIAG_HARDWARE_BOUNDARY_OUTPUTS,
    HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_HARDWARE_BOUNDARY_OUTPUTS),
    "temporary_fmi_import_bridge_for_internal_validation",
    "replace bridge with native asset loading before first_usable_capability",
    "no public workflow depends on external bridge after foundation_freeze",
    0.95,
    1.0,
    1.0,
    1500.0,
    0.75,
    1.25,
    0u
};

static int hala_simulate_blockdiag_is_path_separator(char value)
{
    return value == '/' || value == '\\';
}

static const char* hala_simulate_blockdiag_path_file_name(const char* path)
{
    const char* cursor = NULL;
    const char* file_name = path;
    if (path == NULL) {
        return NULL;
    }
    cursor = path;
    while (*cursor != '\0') {
        if (hala_simulate_blockdiag_is_path_separator(*cursor)) {
            file_name = cursor + 1;
        }
        ++cursor;
    }
    return file_name;
}

static char hala_simulate_blockdiag_ascii_lower(char value)
{
    if (value >= 'A' && value <= 'Z') {
        value = (char)(value + ('a' - 'A'));
    }
    return value;
}

static int hala_simulate_blockdiag_text_has_json_extension(const char* path)
{
    const char* file_name = hala_simulate_blockdiag_path_file_name(path);
    size_t length = 0u;

    if (hala_simulate_blockdiag_text_empty(file_name)) {
        return 0;
    }
    length = strlen(file_name);
    if (length < 5u) {
        return 0;
    }
    return file_name[length - 5u] == '.' &&
           hala_simulate_blockdiag_ascii_lower(file_name[length - 4u]) == 'j' &&
           hala_simulate_blockdiag_ascii_lower(file_name[length - 3u]) == 's' &&
           hala_simulate_blockdiag_ascii_lower(file_name[length - 2u]) == 'o' &&
           hala_simulate_blockdiag_ascii_lower(file_name[length - 1u]) == 'n';
}

static int hala_simulate_blockdiag_path_is_explicit(const char* path)
{
    const char* cursor = NULL;

    if (hala_simulate_blockdiag_text_empty(path)) {
        return 0;
    }
#if defined(_WIN32)
    if (((path[0] >= 'A' && path[0] <= 'Z') ||
         (path[0] >= 'a' && path[0] <= 'z')) &&
        path[1] == ':') {
        return 1;
    }
#endif
    cursor = path;
    while (*cursor != '\0') {
        if (hala_simulate_blockdiag_is_path_separator(*cursor)) {
            return 1;
        }
        ++cursor;
    }
    return 0;
}

static int hala_simulate_blockdiag_is_json_space(char value)
{
    return value == ' ' || value == '\t' || value == '\r' || value == '\n';
}

static int hala_simulate_blockdiag_next_json_compare_char(
    const char* text,
    size_t text_len,
    size_t* index,
    int* in_string,
    int* escape_next)
{
    while (*index < text_len) {
        unsigned char value = (unsigned char)text[*index];
        *index += 1u;

        if (*in_string) {
            if (*escape_next) {
                *escape_next = 0;
                return (int)value;
            }
            if (value == '\\') {
                *escape_next = 1;
                return (int)value;
            }
            if (value == '"') {
                *in_string = 0;
            }
            return (int)value;
        }

        if (hala_simulate_blockdiag_is_json_space((char)value)) {
            continue;
        }
        if (value == '"') {
            *in_string = 1;
        }
        return (int)value;
    }

    return -1;
}

static int hala_simulate_blockdiag_text_matches_asset_payload(
    const char* lhs,
    size_t lhs_len,
    const char* rhs,
    size_t rhs_len)
{
    size_t lhs_index = 0u;
    size_t rhs_index = 0u;
    int lhs_in_string = 0;
    int rhs_in_string = 0;
    int lhs_escape_next = 0;
    int rhs_escape_next = 0;

    if (lhs == NULL || rhs == NULL) {
        return 0;
    }

    for (;;) {
        int lhs_value = hala_simulate_blockdiag_next_json_compare_char(
            lhs,
            lhs_len,
            &lhs_index,
            &lhs_in_string,
            &lhs_escape_next);
        int rhs_value = hala_simulate_blockdiag_next_json_compare_char(
            rhs,
            rhs_len,
            &rhs_index,
            &rhs_in_string,
            &rhs_escape_next);

        if (lhs_value != rhs_value) {
            return 0;
        }
        if (lhs_value < 0) {
            break;
        }
    }

    return lhs_in_string == 0 &&
           rhs_in_string == 0 &&
           lhs_escape_next == 0 &&
           rhs_escape_next == 0;
}

static int hala_simulate_blockdiag_text_looks_like_json_payload(const char* text)
{
    const unsigned char* cursor = (const unsigned char*)text;
    size_t length = 0u;

    if (text == NULL) {
        return 0;
    }

    length = strlen(text);
    if (length >= 3u &&
        cursor[0] == 0xEFu &&
        cursor[1] == 0xBBu &&
        cursor[2] == 0xBFu) {
        cursor += 3u;
    }

    while (*cursor != '\0') {
        if (hala_simulate_blockdiag_is_json_space((char)*cursor)) {
            ++cursor;
            continue;
        }
        return *cursor == '{' || *cursor == '[';
    }

    return 0;
}

static hala_status_t hala_simulate_blockdiag_json_minify_text(
    const char* text,
    size_t text_len,
    char** out_text,
    size_t* out_len)
{
    char* buffer = NULL;
    size_t read_index = 0u;
    size_t write_index = 0u;
    int in_string = 0;
    int escape_next = 0;

    HALA_CHECK_PTR(text);
    HALA_CHECK_PTR(out_text);
    HALA_CHECK_PTR(out_len);

    *out_text = NULL;
    *out_len = 0u;

    buffer = (char*)hala_simulate_blockdiag_runtime_calloc(text_len + 1u, sizeof(char));
    HALA_CHECK_ALLOC(buffer);

    for (read_index = 0u; read_index < text_len; ++read_index) {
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

        if (hala_simulate_blockdiag_is_json_space(value)) {
            continue;
        }
        buffer[write_index++] = value;
        if (value == '"') {
            in_string = 1;
        }
    }

    buffer[write_index] = '\0';
    *out_text = buffer;
    *out_len = write_index;
    return HALA_OK;
}

static int hala_simulate_blockdiag_extract_json_string_after_anchor(
    const char* text,
    const char* anchor,
    const char* key,
    char* out_value,
    size_t out_value_size)
{
    const char* scope = NULL;
    const char* value = NULL;
    const char* end = NULL;
    int escape_next = 0;
    size_t value_len = 0u;

    if (text == NULL || key == NULL || out_value == NULL || out_value_size == 0u) {
        return 0;
    }

    scope = anchor != NULL ? strstr(text, anchor) : text;
    if (scope == NULL) {
        return 0;
    }

    value = strstr(scope, key);
    if (value == NULL) {
        return 0;
    }
    value += strlen(key);

    for (end = value; *end != '\0'; ++end) {
        if (escape_next) {
            escape_next = 0;
            continue;
        }
        if (*end == '\\') {
            escape_next = 1;
            continue;
        }
        if (*end == '"') {
            break;
        }
    }

    if (*end != '"') {
        return 0;
    }

    value_len = (size_t)(end - value);
    if (value_len >= out_value_size) {
        value_len = out_value_size - 1u;
    }
    memcpy(out_value, value, value_len);
    out_value[value_len] = '\0';
    return 1;
}

static void hala_simulate_blockdiag_trim_trailing_separators(char* path)
{
    size_t length = 0u;

    if (path == NULL) {
        return;
    }

    length = strlen(path);
    while (length > 0u && hala_simulate_blockdiag_is_path_separator(path[length - 1u])) {
        if (length == 1u) {
            break;
        }
#if defined(_WIN32)
        if (length == 3u && path[1] == ':') {
            break;
        }
#endif
        path[length - 1u] = '\0';
        --length;
    }
}

static hala_status_t hala_simulate_blockdiag_duplicate_text(
    const char* text,
    char** out_text)
{
    size_t length = 0u;
    char* copy = NULL;

    HALA_CHECK_PTR(out_text);
    *out_text = NULL;

    if (text == NULL) {
        text = "";
    }

    length = strlen(text);
    copy = (char*)hala_simulate_blockdiag_runtime_calloc(length + 1u, sizeof(char));
    HALA_CHECK_ALLOC(copy);
    if (length > 0u) {
        memcpy(copy, text, length);
    }
    copy[length] = '\0';
    *out_text = copy;
    return HALA_OK;
}

static const char* hala_simulate_blockdiag_relative_file_asset_path(const char* file_asset)
{
    static const char k_prefix[] = "rsrc/hala-simulate/";
    size_t prefix_len = sizeof(k_prefix) - 1u;

    if (file_asset == NULL) {
        return NULL;
    }
    if (strncmp(file_asset, k_prefix, prefix_len) == 0) {
        return file_asset + prefix_len;
    }
    return file_asset;
}

static int hala_simulate_blockdiag_directory_exists(const char* path)
{
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
#if defined(_WIN32)
    {
        struct _stat info;
        if (_stat(path, &info) == 0) {
            return (info.st_mode & _S_IFDIR) != 0;
        }
    }
#else
    {
        struct stat info;
        if (stat(path, &info) == 0) {
            return S_ISDIR(info.st_mode) != 0;
        }
    }
#endif
    return 0;
}

static int hala_simulate_blockdiag_mkdir_single(const char* path)
{
#if defined(_WIN32)
    return _mkdir(path);
#else
    return mkdir(path, 0777);
#endif
}

static int hala_simulate_blockdiag_rmdir_single(const char* path)
{
#if defined(_WIN32)
    return _rmdir(path);
#else
    return rmdir(path);
#endif
}

static hala_status_t hala_simulate_blockdiag_ensure_directory_recursive(const char* path)
{
    char* buffer = NULL;
    size_t length = 0u;
    size_t index = 0u;

    HALA_CHECK_PTR(path);
    if (path[0] == '\0') {
        return HALA_OK;
    }
    if (hala_simulate_blockdiag_directory_exists(path)) {
        return HALA_OK;
    }

    HALA_CHECK(hala_simulate_blockdiag_duplicate_text(path, &buffer));
    hala_simulate_blockdiag_trim_trailing_separators(buffer);
    length = strlen(buffer);

    for (index = 0u; index < length; ++index) {
        int mkdir_status = 0;
        char saved = '\0';

        if (!hala_simulate_blockdiag_is_path_separator(buffer[index])) {
            continue;
        }
        if (index == 0u) {
            continue;
        }
#if defined(_WIN32)
        if (index == 2u && buffer[1] == ':') {
            continue;
        }
#endif
        saved = buffer[index];
        buffer[index] = '\0';
        if (buffer[0] != '\0' && !hala_simulate_blockdiag_directory_exists(buffer)) {
            mkdir_status = hala_simulate_blockdiag_mkdir_single(buffer);
            if (mkdir_status != 0 && errno != EEXIST) {
                hala_simulate_blockdiag_runtime_free(buffer);
                return (hala_status_t)HALA_ERR_IO;
            }
        }
        buffer[index] = saved;
    }

    if (buffer[0] != '\0' && !hala_simulate_blockdiag_directory_exists(buffer)) {
        int mkdir_status = hala_simulate_blockdiag_mkdir_single(buffer);
        if (mkdir_status != 0 && errno != EEXIST) {
            hala_simulate_blockdiag_runtime_free(buffer);
            return (hala_status_t)HALA_ERR_IO;
        }
    }

    hala_simulate_blockdiag_runtime_free(buffer);
    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_ensure_parent_directory(const char* file_path)
{
    char* parent = NULL;
    char* last_separator = NULL;
    hala_status_t status = HALA_OK;

    HALA_CHECK_PTR(file_path);

    HALA_CHECK(hala_simulate_blockdiag_duplicate_text(file_path, &parent));
    last_separator = strrchr(parent, '/');
    if (last_separator == NULL) {
        last_separator = strrchr(parent, '\\');
    }
    if (last_separator == NULL) {
        hala_simulate_blockdiag_runtime_free(parent);
        return HALA_OK;
    }

    *last_separator = '\0';
    if (parent[0] != '\0') {
        status = hala_simulate_blockdiag_ensure_directory_recursive(parent);
    }
    hala_simulate_blockdiag_runtime_free(parent);
    return status;
}

static hala_status_t hala_simulate_blockdiag_write_text_file(
    const char* path,
    const char* text,
    size_t length)
{
    FILE* file = NULL;

    HALA_CHECK_PTR(path);
    if (text == NULL && length > 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    HALA_CHECK(hala_simulate_blockdiag_ensure_parent_directory(path));

    file = hala_simulate_blockdiag_open_file(path, "wb");
    if (file == NULL) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);
    }
    if (length > 0u && fwrite(text, 1u, length, file) != length) {
        fclose(file);
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);
    }
    if (fflush(file) != 0) {
        fclose(file);
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);
    }
    if (fclose(file) != 0) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);
    }
    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_join_paths(
    const char* prefix,
    const char* suffix,
    char** out_path)
{
    size_t prefix_len = 0u;
    size_t suffix_len = 0u;
    size_t separator_len = 0u;
    char* path = NULL;

    HALA_CHECK_PTR(suffix);
    HALA_CHECK_PTR(out_path);
    *out_path = NULL;

    if (prefix != NULL) {
        prefix_len = strlen(prefix);
    }
    suffix_len = strlen(suffix);
    if (prefix_len > 0u && suffix_len > 0u &&
        !hala_simulate_blockdiag_is_path_separator(prefix[prefix_len - 1u])) {
        separator_len = 1u;
    }

    path = (char*)hala_simulate_blockdiag_runtime_calloc(
        prefix_len + separator_len + suffix_len + 1u,
        sizeof(char));
    HALA_CHECK_ALLOC(path);
    if (prefix_len > 0u) {
        memcpy(path, prefix, prefix_len);
    }
    if (separator_len > 0u) {
        path[prefix_len] = '/';
    }
    memcpy(path + prefix_len + separator_len, suffix, suffix_len);
    path[prefix_len + separator_len + suffix_len] = '\0';
    *out_path = path;
    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_repo_root_from_source(char** out_root)
{
    const char* source_path = __FILE__;
    size_t source_len = 0u;
    size_t index = 0u;
    size_t root_len = 0u;
    uint32_t separator_count = 0u;
    char* root = NULL;

    HALA_CHECK_PTR(out_root);
    *out_root = NULL;

    source_len = strlen(source_path);
    index = source_len;
    while (index > 0u) {
        --index;
        if (!hala_simulate_blockdiag_is_path_separator(source_path[index])) {
            continue;
        }
        ++separator_count;
        if (separator_count == 4u) {
            root_len = index;
            break;
        }
    }

    root = (char*)hala_simulate_blockdiag_runtime_calloc(root_len + 1u, sizeof(char));
    HALA_CHECK_ALLOC(root);
    if (root_len > 0u) {
        memcpy(root, source_path, root_len);
    }
    root[root_len] = '\0';
    *out_root = root;
    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_read_text_file(
    const char* path,
    char** out_data,
    size_t* out_len)
{
    FILE* file = NULL;
    long file_size = 0L;
    size_t read_size = 0u;
    char* buffer = NULL;

    HALA_CHECK_PTR(path);
    HALA_CHECK_PTR(out_data);
    HALA_CHECK_PTR(out_len);

    *out_data = NULL;
    *out_len = 0u;

    file = hala_simulate_blockdiag_open_file(path, "rb");
    if (file == NULL) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);
    }
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);
    }
    file_size = ftell(file);
    if (file_size < 0L) {
        fclose(file);
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);
    }
    if (fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);
    }

    buffer = (char*)hala_simulate_blockdiag_runtime_calloc((size_t)file_size + 1u, sizeof(char));
    HALA_CHECK_ALLOC(buffer);

    read_size = fread(buffer, 1u, (size_t)file_size, file);
    fclose(file);
    if (read_size != (size_t)file_size) {
        hala_simulate_blockdiag_runtime_free(buffer);
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);
    }

    buffer[read_size] = '\0';
    *out_data = buffer;
    *out_len = read_size;
    return HALA_OK;
}

static const hala_simulate_blockdiag_asset_descriptor_t* hala_simulate_blockdiag_find_asset_descriptor(
    const char* asset_id)
{
    size_t i = 0u;
    const char* file_name = hala_simulate_blockdiag_path_file_name(asset_id);
    if (hala_simulate_blockdiag_text_empty(asset_id)) {
        return NULL;
    }
    for (i = 0u; i < sizeof(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS) /
        sizeof(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[0]); ++i) {
        const hala_simulate_blockdiag_asset_descriptor_t* descriptor =
            &HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[i];
        if (strcmp(asset_id, descriptor->asset_id) == 0 ||
            strcmp(asset_id, descriptor->file_name) == 0 ||
            strcmp(asset_id, descriptor->file_asset) == 0) {
            return descriptor;
        }
        if (descriptor->template_id != NULL && strcmp(asset_id, descriptor->template_id) == 0) {
            return descriptor;
        }
        if (file_name != NULL && strcmp(file_name, descriptor->file_name) == 0) {
            return descriptor;
        }
    }
    return NULL;
}

static int hala_simulate_blockdiag_input_matches_descriptor_id(
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor,
    const char* asset_id_or_path)
{
    if (descriptor == NULL || hala_simulate_blockdiag_text_empty(asset_id_or_path)) {
        return 0;
    }
    if (strcmp(asset_id_or_path, descriptor->asset_id) == 0 ||
        strcmp(asset_id_or_path, descriptor->file_name) == 0 ||
        strcmp(asset_id_or_path, descriptor->file_asset) == 0) {
        return 1;
    }
    return descriptor->template_id != NULL &&
           strcmp(asset_id_or_path, descriptor->template_id) == 0;
}

static void hala_simulate_blockdiag_copy_frozen_asset_descriptor(
    hala_simulate_blockdiag_frozen_asset_descriptor_t* out_descriptor,
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor)
{
    if (out_descriptor == NULL) {
        return;
    }
    memset(out_descriptor, 0, sizeof(*out_descriptor));
    if (descriptor == NULL) {
        return;
    }
    hala_simulate_blockdiag_copy_text(
        out_descriptor->asset_id,
        sizeof(out_descriptor->asset_id),
        descriptor->asset_id);
    hala_simulate_blockdiag_copy_text(
        out_descriptor->template_id,
        sizeof(out_descriptor->template_id),
        descriptor->template_id);
    out_descriptor->commitment = descriptor->commitment;
    hala_simulate_blockdiag_copy_text(
        out_descriptor->file_name,
        sizeof(out_descriptor->file_name),
        descriptor->file_name);
    hala_simulate_blockdiag_copy_text(
        out_descriptor->file_asset,
        sizeof(out_descriptor->file_asset),
        descriptor->file_asset);
}

static hala_status_t hala_simulate_blockdiag_load_asset_text(
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor,
    char** out_data,
    size_t* out_len)
{
    hala_status_t status = HALA_OK;
    char* repo_root = NULL;
    char* repo_asset_path = NULL;

    HALA_CHECK_PTR(descriptor);
    HALA_CHECK_PTR(out_data);
    HALA_CHECK_PTR(out_len);

    *out_data = NULL;
    *out_len = 0u;

    status = hala_simulate_blockdiag_repo_root_from_source(&repo_root);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_simulate_blockdiag_join_paths(repo_root, descriptor->file_asset, &repo_asset_path);
    if (status != HALA_OK) {
        hala_simulate_blockdiag_runtime_free(repo_root);
        return status;
    }

    status = hala_simulate_blockdiag_read_text_file(repo_asset_path, out_data, out_len);
    if (status != HALA_OK && strcmp(repo_asset_path, descriptor->file_asset) != 0) {
        status = hala_simulate_blockdiag_read_text_file(descriptor->file_asset, out_data, out_len);
    }

    hala_simulate_blockdiag_runtime_free(repo_asset_path);
    hala_simulate_blockdiag_runtime_free(repo_root);
    return status;
}

static hala_status_t hala_simulate_blockdiag_load_canonical_asset_payload(
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor,
    char** out_data,
    size_t* out_len)
{
    hala_status_t status = HALA_OK;
    size_t required_size = 0u;
    char* buffer = NULL;

    HALA_CHECK_PTR(descriptor);
    HALA_CHECK_PTR(out_data);
    HALA_CHECK_PTR(out_len);

    *out_data = NULL;
    *out_len = 0u;

    status = hala_simulate_blockdiag_load_asset_text(descriptor, out_data, out_len);
    if (status == HALA_OK) {
        return HALA_OK;
    }

    status = hala_simulate_blockdiag_export_asset_json(
        descriptor->asset_id,
        NULL,
        0u,
        &required_size);
    if (status != HALA_OK || required_size == 0u) {
        return status != HALA_OK ? status : HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }

    buffer = (char*)hala_simulate_blockdiag_runtime_calloc(required_size, sizeof(char));
    HALA_CHECK_ALLOC(buffer);

    status = hala_simulate_blockdiag_export_asset_json(
        descriptor->asset_id,
        buffer,
        required_size,
        &required_size);
    if (status != HALA_OK) {
        hala_simulate_blockdiag_runtime_free(buffer);
        return status;
    }

    *out_len = strlen(buffer);
    *out_data = buffer;
    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_load_asset_text_or_inline_json(
    const char* asset_id_or_path,
    const char* expected_asset_id,
    char** out_data,
    size_t* out_len)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;

    HALA_CHECK_PTR(asset_id_or_path);
    HALA_CHECK_PTR(expected_asset_id);
    HALA_CHECK_PTR(out_data);
    HALA_CHECK_PTR(out_len);

    *out_data = NULL;
    *out_len = 0u;

    descriptor = hala_simulate_blockdiag_find_asset_descriptor(asset_id_or_path);
    if (descriptor != NULL) {
        if (strcmp(descriptor->asset_id, expected_asset_id) != 0) {
            return HALA_ERR_INVALID_ARG;
        }
        return hala_simulate_blockdiag_load_canonical_asset_payload(descriptor, out_data, out_len);
    }

    if (hala_simulate_blockdiag_text_looks_like_json_payload(asset_id_or_path)) {
        HALA_CHECK(hala_simulate_blockdiag_duplicate_text(asset_id_or_path, out_data));
        *out_len = strlen(*out_data);
        return HALA_OK;
    }

    return hala_simulate_blockdiag_read_text_file(asset_id_or_path, out_data, out_len);
}

static void hala_simulate_blockdiag_build_foundation_packet(
    hala_simulate_blockdiag_foundation_packet_t* packet);

static void hala_simulate_blockdiag_build_surface_packet(
    hala_simulate_blockdiag_surface_packet_t* surface_packet)
{
    uint32_t index = 0u;

    if (surface_packet == NULL) {
        return;
    }

    memset(surface_packet, 0, sizeof(*surface_packet));
    surface_packet->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    hala_simulate_blockdiag_copy_text(
        surface_packet->surface,
        sizeof(surface_packet->surface),
        HALA_SIMULATE_BLOCKDIAG_SURFACE_NAME);
    hala_simulate_blockdiag_copy_text(
        surface_packet->selected_backend,
        sizeof(surface_packet->selected_backend),
        HALA_SIMULATE_BLOCKDIAG_SURFACE_SELECTED_BACKEND);
    hala_simulate_blockdiag_copy_text(
        surface_packet->fallback_backend,
        sizeof(surface_packet->fallback_backend),
        HALA_SIMULATE_BLOCKDIAG_SURFACE_FALLBACK_BACKEND);
    surface_packet->native_library_loaded = 1u;
    surface_packet->c_ctypes_available = 1u;
    surface_packet->c_pybind_available = 1u;
    surface_packet->rust_available = 0u;
    surface_packet->zig_available = 0u;
    surface_packet->operation_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SURFACE_OPERATIONS);
    surface_packet->diagnostic_count = 1u;

    for (index = 0u; index < surface_packet->operation_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            surface_packet->operations[index],
            sizeof(surface_packet->operations[index]),
            HALA_SIMULATE_BLOCKDIAG_SURFACE_OPERATIONS[index]);
    }
}

static void hala_simulate_blockdiag_build_foundation_workspace_entry(
    hala_simulate_blockdiag_foundation_workspace_entry_t* entry)
{
    uint32_t index = 0u;
    hala_simulate_blockdiag_foundation_packet_t foundation_packet;

    if (entry == NULL) {
        return;
    }

    memset(&foundation_packet, 0, sizeof(foundation_packet));
    hala_simulate_blockdiag_build_foundation_packet(&foundation_packet);

    memset(entry, 0, sizeof(*entry));
    entry->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    hala_simulate_blockdiag_copy_text(
        entry->entry_id,
        sizeof(entry->entry_id),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID);
    hala_simulate_blockdiag_copy_text(
        entry->workspace_entry_id,
        sizeof(entry->workspace_entry_id),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID);
    hala_simulate_blockdiag_copy_text(
        entry->workspace_entry,
        sizeof(entry->workspace_entry),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY);
    hala_simulate_blockdiag_copy_text(
        entry->scheduler_entry,
        sizeof(entry->scheduler_entry),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SCHEDULER_ENTRY);
    hala_simulate_blockdiag_copy_text(
        entry->project_entry,
        sizeof(entry->project_entry),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PROJECT_ENTRY);
    entry->foundation_packet = foundation_packet;
    entry->route_contract_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS);
    entry->public_sample_package_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS);
    entry->acceptance_passed = 1u;

    for (index = 0u; index < entry->route_contract_count; ++index) {
        hala_simulate_blockdiag_workspace_route_contract_t* route =
            &entry->route_contracts[index];
        const hala_simulate_blockdiag_workspace_route_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS[index];
        uint32_t required_index = 0u;
        uint32_t workflow_index = 0u;
        uint32_t package_index = 0u;

        memset(route, 0, sizeof(*route));
        hala_simulate_blockdiag_copy_text(
            route->route_id,
            sizeof(route->route_id),
            spec->route_id);
        hala_simulate_blockdiag_copy_text(
            route->target,
            sizeof(route->target),
            spec->target);
        route->required_object_count = spec->required_object_count;
        for (required_index = 0u; required_index < route->required_object_count; ++required_index) {
            hala_simulate_blockdiag_copy_text(
                route->required_objects[required_index],
                sizeof(route->required_objects[required_index]),
                spec->required_objects[required_index]);
        }
        route->workflow_id_count = spec->workflow_id_count;
        for (workflow_index = 0u; workflow_index < route->workflow_id_count; ++workflow_index) {
            hala_simulate_blockdiag_copy_text(
                route->workflow_ids[workflow_index],
                sizeof(route->workflow_ids[workflow_index]),
                spec->workflow_ids[workflow_index]);
        }
        route->package_kind_count = spec->package_kind_count;
        for (package_index = 0u; package_index < route->package_kind_count; ++package_index) {
            hala_simulate_blockdiag_copy_text(
                route->package_kinds[package_index],
                sizeof(route->package_kinds[package_index]),
                spec->package_kinds[package_index]);
        }
        hala_simulate_blockdiag_copy_text(
            route->workspace_entry,
            sizeof(route->workspace_entry),
            spec->workspace_entry);
        hala_simulate_blockdiag_copy_text(
            route->scheduler_entry,
            sizeof(route->scheduler_entry),
            spec->scheduler_entry);
        hala_simulate_blockdiag_copy_text(
            route->project_entry,
            sizeof(route->project_entry),
            spec->project_entry);
        route->public_entry = spec->public_entry;
    }

    for (index = 0u; index < entry->public_sample_package_count; ++index) {
        hala_simulate_blockdiag_public_sample_package_t* package =
            &entry->public_sample_packages[index];
        const hala_simulate_blockdiag_public_sample_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS[index];
        uint32_t target_index = 0u;
        uint32_t workflow_index = 0u;

        memset(package, 0, sizeof(*package));
        hala_simulate_blockdiag_copy_text(
            package->sample_id,
            sizeof(package->sample_id),
            spec->sample_id);
        hala_simulate_blockdiag_copy_text(
            package->template_id,
            sizeof(package->template_id),
            spec->template_id);
        hala_simulate_blockdiag_copy_text(
            package->scenario,
            sizeof(package->scenario),
            spec->scenario);
        hala_simulate_blockdiag_copy_text(
            package->package_asset,
            sizeof(package->package_asset),
            spec->package_asset);
        package->commitment = spec->commitment;
        hala_simulate_blockdiag_copy_text(
            package->result_package,
            sizeof(package->result_package),
            spec->result_package);
        hala_simulate_blockdiag_copy_text(
            package->cache_package,
            sizeof(package->cache_package),
            spec->cache_package);
        hala_simulate_blockdiag_copy_text(
            package->regression_package,
            sizeof(package->regression_package),
            spec->regression_package);
        package->entry_target_count = spec->entry_target_count;
        for (target_index = 0u; target_index < package->entry_target_count; ++target_index) {
            hala_simulate_blockdiag_copy_text(
                package->entry_targets[target_index],
                sizeof(package->entry_targets[target_index]),
                spec->entry_targets[target_index]);
        }
        package->workflow_id_count = spec->workflow_id_count;
        for (workflow_index = 0u; workflow_index < package->workflow_id_count; ++workflow_index) {
            hala_simulate_blockdiag_copy_text(
                package->workflow_ids[workflow_index],
                sizeof(package->workflow_ids[workflow_index]),
                spec->workflow_ids[workflow_index]);
        }
        package->diagnostic_count = spec->diagnostic_count;
    }
}

static void hala_simulate_blockdiag_build_foundation_packet(
    hala_simulate_blockdiag_foundation_packet_t* packet)
{
    uint32_t index = 0u;
    uint32_t target_index = 0u;

    if (packet == NULL) {
        return;
    }

    memset(packet, 0, sizeof(*packet));
    packet->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    hala_simulate_blockdiag_copy_text(
        packet->packet_id,
        sizeof(packet->packet_id),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PACKET_ID);
    hala_simulate_blockdiag_copy_text(
        packet->version_semantics,
        sizeof(packet->version_semantics),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_VERSION_SEMANTICS);
    hala_simulate_blockdiag_copy_text(
        packet->stage_name,
        sizeof(packet->stage_name),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_STAGE_NAME);
    hala_simulate_blockdiag_copy_text(
        packet->workspace_entry_id,
        sizeof(packet->workspace_entry_id),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID);
    hala_simulate_blockdiag_build_surface_packet(&packet->surface_packet);
    packet->frozen_object_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS);
    packet->public_capability_count = HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_CAPABILITIES);
    packet->internal_validation_capability_count = HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_CAPABILITIES);
    packet->workflow_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_WORKFLOWS);
    packet->bridge_plan_count = 1u;
    packet->reference_profile_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_REFERENCE_PROFILES);
    packet->runtime_alignment_count = HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_RUNTIME_ALIGNMENT);
    packet->acceptance_gate_count = HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_GATE_COUNT;
    packet->template_asset_count = HALA_SIMULATE_BLOCKDIAG_FOUNDATION_TEMPLATE_ASSET_COUNT;
    packet->stage_deliverable_count = HALA_SIMULATE_BLOCKDIAG_FOUNDATION_STAGE_DELIVERABLE_COUNT;
    packet->acceptance_case_count = HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_COUNT;
    packet->public_sample_package_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS);
    packet->route_contract_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS);
    packet->integration_target_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS) +
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS);
    packet->asset_path_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS);
    packet->hardware_evaluation_lane_count = HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_HARDWARE_EVALUATION_LANES);
    packet->acceptance_passed = 1u;

    for (index = 0u; index < packet->frozen_object_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->frozen_objects[index],
            sizeof(packet->frozen_objects[index]),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS[index]);
    }

    for (index = 0u; index < packet->public_capability_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->public_capabilities[index],
            sizeof(packet->public_capabilities[index]),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_CAPABILITIES[index]);
    }

    for (index = 0u; index < packet->internal_validation_capability_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->internal_validation_capabilities[index],
            sizeof(packet->internal_validation_capabilities[index]),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_CAPABILITIES[index]);
    }

    for (index = 0u; index < packet->workflow_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->workflows[index],
            sizeof(packet->workflows[index]),
            HALA_SIMULATE_BLOCKDIAG_SHARED_WORKFLOWS[index]);
    }

    for (index = 0u; index < packet->route_contract_count; ++index) {
        hala_simulate_blockdiag_workspace_route_contract_t* route =
            &packet->route_contracts[index];
        const hala_simulate_blockdiag_workspace_route_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS[index];
        uint32_t required_index = 0u;
        uint32_t workflow_index = 0u;
        uint32_t package_index = 0u;

        memset(route, 0, sizeof(*route));
        hala_simulate_blockdiag_copy_text(route->route_id, sizeof(route->route_id), spec->route_id);
        hala_simulate_blockdiag_copy_text(route->target, sizeof(route->target), spec->target);
        route->required_object_count = spec->required_object_count;
        for (required_index = 0u; required_index < route->required_object_count; ++required_index) {
            hala_simulate_blockdiag_copy_text(
                route->required_objects[required_index],
                sizeof(route->required_objects[required_index]),
                spec->required_objects[required_index]);
        }
        route->workflow_id_count = spec->workflow_id_count;
        for (workflow_index = 0u; workflow_index < route->workflow_id_count; ++workflow_index) {
            hala_simulate_blockdiag_copy_text(
                route->workflow_ids[workflow_index],
                sizeof(route->workflow_ids[workflow_index]),
                spec->workflow_ids[workflow_index]);
        }
        route->package_kind_count = spec->package_kind_count;
        for (package_index = 0u; package_index < route->package_kind_count; ++package_index) {
            hala_simulate_blockdiag_copy_text(
                route->package_kinds[package_index],
                sizeof(route->package_kinds[package_index]),
                spec->package_kinds[package_index]);
        }
        hala_simulate_blockdiag_copy_text(
            route->workspace_entry,
            sizeof(route->workspace_entry),
            spec->workspace_entry);
        hala_simulate_blockdiag_copy_text(
            route->scheduler_entry,
            sizeof(route->scheduler_entry),
            spec->scheduler_entry);
        hala_simulate_blockdiag_copy_text(
            route->project_entry,
            sizeof(route->project_entry),
            spec->project_entry);
        route->public_entry = spec->public_entry;
    }

    for (index = 0u; index < packet->public_sample_package_count; ++index) {
        hala_simulate_blockdiag_public_sample_package_t* package =
            &packet->public_sample_packages[index];
        const hala_simulate_blockdiag_public_sample_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS[index];
        uint32_t target_index = 0u;
        uint32_t workflow_index = 0u;

        memset(package, 0, sizeof(*package));
        hala_simulate_blockdiag_copy_text(package->sample_id, sizeof(package->sample_id), spec->sample_id);
        hala_simulate_blockdiag_copy_text(
            package->template_id,
            sizeof(package->template_id),
            spec->template_id);
        hala_simulate_blockdiag_copy_text(
            package->scenario,
            sizeof(package->scenario),
            spec->scenario);
        hala_simulate_blockdiag_copy_text(
            package->package_asset,
            sizeof(package->package_asset),
            spec->package_asset);
        package->commitment = spec->commitment;
        hala_simulate_blockdiag_copy_text(
            package->result_package,
            sizeof(package->result_package),
            spec->result_package);
        hala_simulate_blockdiag_copy_text(
            package->cache_package,
            sizeof(package->cache_package),
            spec->cache_package);
        hala_simulate_blockdiag_copy_text(
            package->regression_package,
            sizeof(package->regression_package),
            spec->regression_package);
        package->entry_target_count = spec->entry_target_count;
        for (target_index = 0u; target_index < package->entry_target_count; ++target_index) {
            hala_simulate_blockdiag_copy_text(
                package->entry_targets[target_index],
                sizeof(package->entry_targets[target_index]),
                spec->entry_targets[target_index]);
        }
        package->workflow_id_count = spec->workflow_id_count;
        for (workflow_index = 0u; workflow_index < package->workflow_id_count; ++workflow_index) {
            hala_simulate_blockdiag_copy_text(
                package->workflow_ids[workflow_index],
                sizeof(package->workflow_ids[workflow_index]),
                spec->workflow_ids[workflow_index]);
        }
        package->diagnostic_count = spec->diagnostic_count;
    }

    for (index = 0u; index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
             HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS); ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->integration_targets[target_index],
            sizeof(packet->integration_targets[target_index]),
            HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS[index]);
        ++target_index;
    }
    for (index = 0u; index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
             HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS); ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->integration_targets[target_index],
            sizeof(packet->integration_targets[target_index]),
            HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS[index]);
        ++target_index;
    }

    for (index = 0u; index < packet->asset_path_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->asset_paths[index],
            sizeof(packet->asset_paths[index]),
            HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index].file_asset);
    }

    for (index = 0u; index < packet->reference_profile_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->reference_profiles[index],
            sizeof(packet->reference_profiles[index]),
            HALA_SIMULATE_BLOCKDIAG_SHARED_REFERENCE_PROFILES[index]);
    }

    for (index = 0u; index < packet->runtime_alignment_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->runtime_alignment[index],
            sizeof(packet->runtime_alignment[index]),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_RUNTIME_ALIGNMENT[index]);
    }

    for (index = 0u; index < packet->hardware_evaluation_lane_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            packet->hardware_evaluation_lanes[index],
            sizeof(packet->hardware_evaluation_lanes[index]),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_HARDWARE_EVALUATION_LANES[index]);
    }

    hala_simulate_blockdiag_copy_text(
        packet->bridge_id,
        sizeof(packet->bridge_id),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ID);
    hala_simulate_blockdiag_copy_text(
        packet->bridge_scope,
        sizeof(packet->bridge_scope),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_SCOPE);
    hala_simulate_blockdiag_copy_text(
        packet->bridge_allowed_stage,
        sizeof(packet->bridge_allowed_stage),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ALLOWED_STAGE);
    hala_simulate_blockdiag_copy_text(
        packet->bridge_replacement_plan,
        sizeof(packet->bridge_replacement_plan),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_REPLACEMENT_PLAN);
    hala_simulate_blockdiag_copy_text(
        packet->bridge_exit_condition,
        sizeof(packet->bridge_exit_condition),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_EXIT_CONDITION);
    hala_simulate_blockdiag_copy_text(
        packet->bridge_validation_reference,
        sizeof(packet->bridge_validation_reference),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_VALIDATION_REFERENCE);
    hala_simulate_blockdiag_copy_text(
        packet->external_bridge_fmi_import,
        sizeof(packet->external_bridge_fmi_import),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_BRIDGE_FMI_IMPORT);
}

static void hala_simulate_blockdiag_build_foundation_boundary(
    hala_simulate_blockdiag_foundation_boundary_t* boundary)
{
    hala_simulate_blockdiag_foundation_packet_t packet;
    uint32_t index = 0u;

    if (boundary == NULL) {
        return;
    }

    memset(&packet, 0, sizeof(packet));
    hala_simulate_blockdiag_build_foundation_packet(&packet);

    memset(boundary, 0, sizeof(*boundary));
    boundary->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    hala_simulate_blockdiag_copy_text(
        boundary->stage_name,
        sizeof(boundary->stage_name),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_STAGE_NAME);
    boundary->frozen_object_count = packet.frozen_object_count;
    for (index = 0u; index < boundary->frozen_object_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            boundary->frozen_objects[index],
            sizeof(boundary->frozen_objects[index]),
            packet.frozen_objects[index]);
    }

    boundary->public_mainline.abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    boundary->public_mainline.commitment = HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE;
    boundary->public_mainline.capability_count = packet.public_capability_count;
    for (index = 0u; index < boundary->public_mainline.capability_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            boundary->public_mainline.capabilities[index],
            sizeof(boundary->public_mainline.capabilities[index]),
            packet.public_capabilities[index]);
    }
    boundary->public_mainline.formal_object_count = boundary->frozen_object_count;
    for (index = 0u; index < boundary->public_mainline.formal_object_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            boundary->public_mainline.formal_objects[index],
            sizeof(boundary->public_mainline.formal_objects[index]),
            boundary->frozen_objects[index]);
    }
    boundary->public_mainline.workflow_count = packet.workflow_count;
    for (index = 0u; index < boundary->public_mainline.workflow_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            boundary->public_mainline.workflows[index],
            sizeof(boundary->public_mainline.workflows[index]),
            packet.workflows[index]);
    }
    boundary->public_mainline.template_asset_count =
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_TEMPLATE_ASSET_COUNT;
    boundary->public_mainline.acceptance_case_count =
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_COUNT;
    boundary->public_mainline.sample_package_count = packet.public_sample_package_count;
    for (index = 0u; index < boundary->public_mainline.sample_package_count; ++index) {
        boundary->public_mainline.sample_packages[index] = packet.public_sample_packages[index];
    }
    boundary->public_mainline.stage_deliverable_count =
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_STAGE_DELIVERABLE_COUNT;
    boundary->public_mainline.route_contract_count = packet.route_contract_count;
    for (index = 0u; index < boundary->public_mainline.route_contract_count; ++index) {
        boundary->public_mainline.route_contracts[index] = packet.route_contracts[index];
    }

    boundary->internal_validation.abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    boundary->internal_validation.commitment =
        HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION;
    boundary->internal_validation.capability_count =
        packet.internal_validation_capability_count;
    for (index = 0u; index < boundary->internal_validation.capability_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            boundary->internal_validation.capabilities[index],
            sizeof(boundary->internal_validation.capabilities[index]),
            packet.internal_validation_capabilities[index]);
    }
    boundary->internal_validation.template_asset_count =
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_TEMPLATE_ASSET_COUNT;
    boundary->internal_validation.acceptance_case_count =
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_ACCEPTANCE_CASE_COUNT;
    boundary->internal_validation.sample_package_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_SAMPLE_SPECS);
    boundary->internal_validation.stage_deliverable_count =
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_STAGE_DELIVERABLE_COUNT;
    boundary->internal_validation.promotion_rule_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_PROMOTION_RULE_CAPABILITIES);

    for (index = 0u; index < boundary->internal_validation.sample_package_count; ++index) {
        hala_simulate_blockdiag_public_sample_package_t* package =
            &boundary->internal_validation.sample_packages[index];
        const hala_simulate_blockdiag_public_sample_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_SAMPLE_SPECS[index];
        uint32_t target_index = 0u;
        uint32_t workflow_index = 0u;

        memset(package, 0, sizeof(*package));
        hala_simulate_blockdiag_copy_text(
            package->sample_id,
            sizeof(package->sample_id),
            spec->sample_id);
        hala_simulate_blockdiag_copy_text(
            package->template_id,
            sizeof(package->template_id),
            spec->template_id);
        hala_simulate_blockdiag_copy_text(
            package->scenario,
            sizeof(package->scenario),
            spec->scenario);
        hala_simulate_blockdiag_copy_text(
            package->package_asset,
            sizeof(package->package_asset),
            spec->package_asset);
        package->commitment = spec->commitment;
        hala_simulate_blockdiag_copy_text(
            package->result_package,
            sizeof(package->result_package),
            spec->result_package);
        hala_simulate_blockdiag_copy_text(
            package->cache_package,
            sizeof(package->cache_package),
            spec->cache_package);
        hala_simulate_blockdiag_copy_text(
            package->regression_package,
            sizeof(package->regression_package),
            spec->regression_package);
        package->entry_target_count = spec->entry_target_count;
        for (target_index = 0u; target_index < package->entry_target_count; ++target_index) {
            hala_simulate_blockdiag_copy_text(
                package->entry_targets[target_index],
                sizeof(package->entry_targets[target_index]),
                spec->entry_targets[target_index]);
        }
        package->workflow_id_count = spec->workflow_id_count;
        for (workflow_index = 0u; workflow_index < package->workflow_id_count; ++workflow_index) {
            hala_simulate_blockdiag_copy_text(
                package->workflow_ids[workflow_index],
                sizeof(package->workflow_ids[workflow_index]),
                spec->workflow_ids[workflow_index]);
        }
        package->diagnostic_count = spec->diagnostic_count;
    }

    for (index = 0u; index < boundary->internal_validation.promotion_rule_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            boundary->internal_validation.promotion_rule_capabilities[index],
            sizeof(boundary->internal_validation.promotion_rule_capabilities[index]),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_PROMOTION_RULE_CAPABILITIES[index]);
    }

    boundary->bridge_plan_count = 1u;
    hala_simulate_blockdiag_copy_text(
        boundary->bridge_plans[0].bridge_id,
        sizeof(boundary->bridge_plans[0].bridge_id),
        packet.bridge_id);
    hala_simulate_blockdiag_copy_text(
        boundary->bridge_plans[0].scope,
        sizeof(boundary->bridge_plans[0].scope),
        packet.bridge_scope);
    hala_simulate_blockdiag_copy_text(
        boundary->bridge_plans[0].allowed_stage,
        sizeof(boundary->bridge_plans[0].allowed_stage),
        packet.bridge_allowed_stage);
    hala_simulate_blockdiag_copy_text(
        boundary->bridge_plans[0].replacement_plan,
        sizeof(boundary->bridge_plans[0].replacement_plan),
        packet.bridge_replacement_plan);
    hala_simulate_blockdiag_copy_text(
        boundary->bridge_plans[0].exit_condition,
        sizeof(boundary->bridge_plans[0].exit_condition),
        packet.bridge_exit_condition);
    hala_simulate_blockdiag_copy_text(
        boundary->bridge_plans[0].validation_reference,
        sizeof(boundary->bridge_plans[0].validation_reference),
        packet.bridge_validation_reference);

    boundary->hardware_evaluation_lane_count = packet.hardware_evaluation_lane_count;
    for (index = 0u; index < boundary->hardware_evaluation_lane_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            boundary->hardware_evaluation_lanes[index],
            sizeof(boundary->hardware_evaluation_lanes[index]),
            packet.hardware_evaluation_lanes[index]);
    }

    hala_simulate_blockdiag_copy_text(
        boundary->external_bridge_policy.simulink,
        sizeof(boundary->external_bridge_policy.simulink),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_SIMULINK);
    hala_simulate_blockdiag_copy_text(
        boundary->external_bridge_policy.openmodelica,
        sizeof(boundary->external_bridge_policy.openmodelica),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_OPENMODELICA);
    hala_simulate_blockdiag_copy_text(
        boundary->external_bridge_policy.modelica_result_interpretation,
        sizeof(boundary->external_bridge_policy.modelica_result_interpretation),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_MODELICA_RESULT);
    hala_simulate_blockdiag_copy_text(
        boundary->external_bridge_policy.fmi_import,
        sizeof(boundary->external_bridge_policy.fmi_import),
        packet.external_bridge_fmi_import);

    boundary->integration_target_count = packet.integration_target_count;
    for (index = 0u; index < boundary->integration_target_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            boundary->integration_targets[index],
            sizeof(boundary->integration_targets[index]),
            packet.integration_targets[index]);
    }

    boundary->asset_path_count = packet.asset_path_count;
    for (index = 0u; index < boundary->asset_path_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            boundary->asset_paths[index],
            sizeof(boundary->asset_paths[index]),
            packet.asset_paths[index]);
    }
}

static void hala_simulate_blockdiag_build_foundation_manifest(
    hala_simulate_blockdiag_foundation_manifest_t* manifest)
{
    uint32_t index = 0u;
    hala_simulate_blockdiag_surface_packet_t surface_packet;

    if (manifest == NULL) {
        return;
    }

    memset(&surface_packet, 0, sizeof(surface_packet));
    hala_simulate_blockdiag_build_surface_packet(&surface_packet);

    memset(manifest, 0, sizeof(*manifest));
    manifest->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    hala_simulate_blockdiag_copy_text(
        manifest->packet_id,
        sizeof(manifest->packet_id),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PACKET_ID);
    hala_simulate_blockdiag_copy_text(
        manifest->version_semantics,
        sizeof(manifest->version_semantics),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_VERSION_SEMANTICS);
    hala_simulate_blockdiag_copy_text(
        manifest->workspace_entry_id,
        sizeof(manifest->workspace_entry_id),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID);
    manifest->surface_packet = surface_packet;
    manifest->route_contract_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS);
    manifest->public_sample_package_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS);
    manifest->internal_validation_package_count = HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_SAMPLE_SPECS);
    manifest->asset_path_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS);
    manifest->acceptance_passed = 1u;

    for (index = 0u; index < manifest->route_contract_count; ++index) {
        hala_simulate_blockdiag_workspace_route_contract_t* route =
            &manifest->route_contracts[index];
        const hala_simulate_blockdiag_workspace_route_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS[index];
        uint32_t required_index = 0u;
        uint32_t workflow_index = 0u;
        uint32_t package_index = 0u;

        memset(route, 0, sizeof(*route));
        hala_simulate_blockdiag_copy_text(route->route_id, sizeof(route->route_id), spec->route_id);
        hala_simulate_blockdiag_copy_text(route->target, sizeof(route->target), spec->target);
        route->required_object_count = spec->required_object_count;
        for (required_index = 0u; required_index < route->required_object_count; ++required_index) {
            hala_simulate_blockdiag_copy_text(
                route->required_objects[required_index],
                sizeof(route->required_objects[required_index]),
                spec->required_objects[required_index]);
        }
        route->workflow_id_count = spec->workflow_id_count;
        for (workflow_index = 0u; workflow_index < route->workflow_id_count; ++workflow_index) {
            hala_simulate_blockdiag_copy_text(
                route->workflow_ids[workflow_index],
                sizeof(route->workflow_ids[workflow_index]),
                spec->workflow_ids[workflow_index]);
        }
        route->package_kind_count = spec->package_kind_count;
        for (package_index = 0u; package_index < route->package_kind_count; ++package_index) {
            hala_simulate_blockdiag_copy_text(
                route->package_kinds[package_index],
                sizeof(route->package_kinds[package_index]),
                spec->package_kinds[package_index]);
        }
        hala_simulate_blockdiag_copy_text(
            route->workspace_entry,
            sizeof(route->workspace_entry),
            spec->workspace_entry);
        hala_simulate_blockdiag_copy_text(
            route->scheduler_entry,
            sizeof(route->scheduler_entry),
            spec->scheduler_entry);
        hala_simulate_blockdiag_copy_text(
            route->project_entry,
            sizeof(route->project_entry),
            spec->project_entry);
        route->public_entry = spec->public_entry;
    }

    for (index = 0u; index < manifest->public_sample_package_count; ++index) {
        hala_simulate_blockdiag_public_sample_package_t* package =
            &manifest->public_sample_packages[index];
        const hala_simulate_blockdiag_public_sample_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS[index];
        uint32_t target_index = 0u;
        uint32_t workflow_index = 0u;

        memset(package, 0, sizeof(*package));
        hala_simulate_blockdiag_copy_text(package->sample_id, sizeof(package->sample_id), spec->sample_id);
        hala_simulate_blockdiag_copy_text(
            package->template_id,
            sizeof(package->template_id),
            spec->template_id);
        hala_simulate_blockdiag_copy_text(
            package->scenario,
            sizeof(package->scenario),
            spec->scenario);
        hala_simulate_blockdiag_copy_text(
            package->package_asset,
            sizeof(package->package_asset),
            spec->package_asset);
        package->commitment = spec->commitment;
        hala_simulate_blockdiag_copy_text(
            package->result_package,
            sizeof(package->result_package),
            spec->result_package);
        hala_simulate_blockdiag_copy_text(
            package->cache_package,
            sizeof(package->cache_package),
            spec->cache_package);
        hala_simulate_blockdiag_copy_text(
            package->regression_package,
            sizeof(package->regression_package),
            spec->regression_package);
        package->entry_target_count = spec->entry_target_count;
        for (target_index = 0u; target_index < package->entry_target_count; ++target_index) {
            hala_simulate_blockdiag_copy_text(
                package->entry_targets[target_index],
                sizeof(package->entry_targets[target_index]),
                spec->entry_targets[target_index]);
        }
        package->workflow_id_count = spec->workflow_id_count;
        for (workflow_index = 0u; workflow_index < package->workflow_id_count; ++workflow_index) {
            hala_simulate_blockdiag_copy_text(
                package->workflow_ids[workflow_index],
                sizeof(package->workflow_ids[workflow_index]),
                spec->workflow_ids[workflow_index]);
        }
        package->diagnostic_count = spec->diagnostic_count;
    }

    for (index = 0u; index < manifest->internal_validation_package_count; ++index) {
        hala_simulate_blockdiag_public_sample_package_t* package =
            &manifest->internal_validation_packages[index];
        const hala_simulate_blockdiag_public_sample_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_SAMPLE_SPECS[index];
        uint32_t target_index = 0u;
        uint32_t workflow_index = 0u;

        memset(package, 0, sizeof(*package));
        hala_simulate_blockdiag_copy_text(package->sample_id, sizeof(package->sample_id), spec->sample_id);
        hala_simulate_blockdiag_copy_text(
            package->template_id,
            sizeof(package->template_id),
            spec->template_id);
        hala_simulate_blockdiag_copy_text(
            package->scenario,
            sizeof(package->scenario),
            spec->scenario);
        hala_simulate_blockdiag_copy_text(
            package->package_asset,
            sizeof(package->package_asset),
            spec->package_asset);
        package->commitment = spec->commitment;
        hala_simulate_blockdiag_copy_text(
            package->result_package,
            sizeof(package->result_package),
            spec->result_package);
        hala_simulate_blockdiag_copy_text(
            package->cache_package,
            sizeof(package->cache_package),
            spec->cache_package);
        hala_simulate_blockdiag_copy_text(
            package->regression_package,
            sizeof(package->regression_package),
            spec->regression_package);
        package->entry_target_count = spec->entry_target_count;
        for (target_index = 0u; target_index < package->entry_target_count; ++target_index) {
            hala_simulate_blockdiag_copy_text(
                package->entry_targets[target_index],
                sizeof(package->entry_targets[target_index]),
                spec->entry_targets[target_index]);
        }
        package->workflow_id_count = spec->workflow_id_count;
        for (workflow_index = 0u; workflow_index < package->workflow_id_count; ++workflow_index) {
            hala_simulate_blockdiag_copy_text(
                package->workflow_ids[workflow_index],
                sizeof(package->workflow_ids[workflow_index]),
                spec->workflow_ids[workflow_index]);
        }
        package->diagnostic_count = spec->diagnostic_count;
    }

    for (index = 0u; index < manifest->asset_path_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            manifest->asset_paths[index],
            sizeof(manifest->asset_paths[index]),
            HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS[index]);
    }
}

static void hala_simulate_blockdiag_build_acceptance_evaluation(
    hala_simulate_blockdiag_acceptance_evaluation_t* evaluation)
{
    uint32_t index = 0u;

    if (evaluation == NULL) {
        return;
    }

    memset(evaluation, 0, sizeof(*evaluation));
    evaluation->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    evaluation->metric_count = HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_METRICS);
    evaluation->case_report_count = HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_REPORT_SPECS);
    evaluation->diagnostic_count = HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_DIAGNOSTIC_COUNT;
    evaluation->passed = 1u;

    for (index = 0u; index < evaluation->metric_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            evaluation->metrics[index].metric_id,
            sizeof(evaluation->metrics[index].metric_id),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_METRICS[index].metric_id);
        evaluation->metrics[index].value =
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_METRICS[index].value;
    }

    for (index = 0u; index < evaluation->case_report_count; ++index) {
        const hala_simulate_blockdiag_acceptance_case_report_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_REPORT_SPECS[index];
        hala_simulate_blockdiag_acceptance_case_report_t* report =
            &evaluation->case_reports[index];
        report->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
        hala_simulate_blockdiag_copy_text(
            report->version,
            sizeof(report->version),
            spec->version);
        hala_simulate_blockdiag_copy_text(
            report->diagram_name,
            sizeof(report->diagram_name),
            spec->diagram_name);
        report->thresholds.functional_threshold = spec->functional_threshold;
        report->thresholds.numerical_threshold = spec->numerical_threshold;
        report->thresholds.performance_threshold = spec->performance_threshold;
        report->thresholds.min_samples_per_second = spec->min_samples_per_second;
        report->thresholds.max_compile_seconds = spec->max_compile_seconds;
        report->thresholds.max_simulation_seconds = spec->max_simulation_seconds;
        report->thresholds.max_nonfinite_signals = spec->max_nonfinite_signals;
        report->thresholds.functional_score = spec->functional_completeness;
        report->thresholds.numerical_score = spec->numerical_stability;
        report->thresholds.performance_score = spec->performance_ceiling;
        report->thresholds.accepted = 1u;
        report->report.functional_score = spec->functional_completeness;
        report->report.numerical_score = spec->numerical_stability;
        report->report.performance_score = spec->performance_ceiling;
        report->report.compile_seconds = spec->compile_seconds;
        report->report.simulation_seconds = spec->simulation_seconds;
        report->report.samples_per_second = spec->samples_per_second;
        report->report.nonfinite_signal_count = spec->nonfinite_signal_count;
        report->report.accepted = 1u;
        report->diagnostic_count = spec->diagnostic_count;
    }
}

static void hala_simulate_blockdiag_build_foundation_freeze(
    hala_simulate_blockdiag_foundation_freeze_t* foundation_freeze)
{
    hala_simulate_blockdiag_foundation_packet_t packet;
    hala_simulate_blockdiag_foundation_boundary_t boundary;
    uint32_t index = 0u;

    if (foundation_freeze == NULL) {
        return;
    }

    memset(&packet, 0, sizeof(packet));
    memset(&boundary, 0, sizeof(boundary));
    hala_simulate_blockdiag_build_foundation_packet(&packet);
    hala_simulate_blockdiag_build_foundation_boundary(&boundary);

    memset(foundation_freeze, 0, sizeof(*foundation_freeze));
    foundation_freeze->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    hala_simulate_blockdiag_copy_text(
        foundation_freeze->packet_id,
        sizeof(foundation_freeze->packet_id),
        packet.packet_id);
    hala_simulate_blockdiag_copy_text(
        foundation_freeze->version_semantics,
        sizeof(foundation_freeze->version_semantics),
        packet.version_semantics);
    hala_simulate_blockdiag_copy_text(
        foundation_freeze->stage_name,
        sizeof(foundation_freeze->stage_name),
        packet.stage_name);
    hala_simulate_blockdiag_copy_text(
        foundation_freeze->workspace_entry_id,
        sizeof(foundation_freeze->workspace_entry_id),
        packet.workspace_entry_id);

    foundation_freeze->frozen_object_count = packet.frozen_object_count;
    for (index = 0u; index < foundation_freeze->frozen_object_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            foundation_freeze->frozen_objects[index],
            sizeof(foundation_freeze->frozen_objects[index]),
            packet.frozen_objects[index]);
    }

    foundation_freeze->public_capability_count = packet.public_capability_count;
    for (index = 0u; index < foundation_freeze->public_capability_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            foundation_freeze->public_capabilities[index],
            sizeof(foundation_freeze->public_capabilities[index]),
            packet.public_capabilities[index]);
    }

    foundation_freeze->internal_validation_capability_count =
        packet.internal_validation_capability_count;
    for (index = 0u; index < foundation_freeze->internal_validation_capability_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            foundation_freeze->internal_validation_capabilities[index],
            sizeof(foundation_freeze->internal_validation_capabilities[index]),
            packet.internal_validation_capabilities[index]);
    }

    foundation_freeze->formal_object_count = HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FORMAL_OBJECT_SPECS);
    for (index = 0u; index < foundation_freeze->formal_object_count; ++index) {
        hala_simulate_blockdiag_foundation_formal_object_t* formal_object =
            &foundation_freeze->formal_objects[index];
        const hala_simulate_blockdiag_foundation_formal_object_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FORMAL_OBJECT_SPECS[index];
        uint32_t workflow_index = 0u;
        uint32_t target_index = 0u;

        memset(formal_object, 0, sizeof(*formal_object));
        hala_simulate_blockdiag_copy_text(
            formal_object->object_id,
            sizeof(formal_object->object_id),
            spec->object_id);
        hala_simulate_blockdiag_copy_text(
            formal_object->display_name,
            sizeof(formal_object->display_name),
            spec->display_name);
        hala_simulate_blockdiag_copy_text(
            formal_object->asset_path,
            sizeof(formal_object->asset_path),
            spec->asset_path);
        formal_object->commitment = spec->commitment;
        formal_object->required_workflow_count = spec->required_workflow_count;
        for (workflow_index = 0u; workflow_index < formal_object->required_workflow_count;
             ++workflow_index) {
            hala_simulate_blockdiag_copy_text(
                formal_object->required_workflows[workflow_index],
                sizeof(formal_object->required_workflows[workflow_index]),
                spec->required_workflows[workflow_index]);
        }
        formal_object->integration_target_count =
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS);
        for (target_index = 0u; target_index < formal_object->integration_target_count;
             ++target_index) {
            hala_simulate_blockdiag_copy_text(
                formal_object->integration_targets[target_index],
                sizeof(formal_object->integration_targets[target_index]),
                HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS[target_index]);
        }
    }

    foundation_freeze->bridge_plan_count = boundary.bridge_plan_count;
    for (index = 0u; index < foundation_freeze->bridge_plan_count; ++index) {
        foundation_freeze->bridge_plans[index] = boundary.bridge_plans[index];
    }

    foundation_freeze->route_contract_count = packet.route_contract_count;
    for (index = 0u; index < foundation_freeze->route_contract_count; ++index) {
        foundation_freeze->route_contracts[index] = packet.route_contracts[index];
    }

    foundation_freeze->required_integration_target_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS);
    for (index = 0u; index < foundation_freeze->required_integration_target_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            foundation_freeze->required_integration_targets[index],
            sizeof(foundation_freeze->required_integration_targets[index]),
            HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS[index]);
    }

    foundation_freeze->asset_path_count = packet.asset_path_count;
    for (index = 0u; index < foundation_freeze->asset_path_count; ++index) {
        hala_simulate_blockdiag_copy_text(
            foundation_freeze->asset_paths[index],
            sizeof(foundation_freeze->asset_paths[index]),
            packet.asset_paths[index]);
    }

    foundation_freeze->external_bridge_policy = boundary.external_bridge_policy;
    hala_simulate_blockdiag_copy_text(
        foundation_freeze->native_bridge_policy.required_stage,
        sizeof(foundation_freeze->native_bridge_policy.required_stage),
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_REQUIRED_STAGE);
    foundation_freeze->native_bridge_policy.foundation_freeze_blocking = 0u;
    foundation_freeze->native_bridge_policy.source_contract_asset_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_SOURCE_CONTRACT_ASSETS);
    for (index = 0u; index < foundation_freeze->native_bridge_policy.source_contract_asset_count;
         ++index) {
        hala_simulate_blockdiag_copy_text(
            foundation_freeze->native_bridge_policy.source_contract_assets[index],
            sizeof(foundation_freeze->native_bridge_policy.source_contract_assets[index]),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_SOURCE_CONTRACT_ASSETS[index]);
    }
    foundation_freeze->native_bridge_policy.required_source_marker_count =
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_REQUIRED_SOURCE_MARKERS);
    for (index = 0u; index < foundation_freeze->native_bridge_policy.required_source_marker_count;
         ++index) {
        hala_simulate_blockdiag_copy_text(
            foundation_freeze->native_bridge_policy.required_source_markers[index],
            sizeof(foundation_freeze->native_bridge_policy.required_source_markers[index]),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_REQUIRED_SOURCE_MARKERS[index]);
    }
}

static hala_status_t hala_simulate_blockdiag_load_foundation_packet_text(
    const char* asset_id_or_path,
    char** out_data,
    size_t* out_len)
{
    return hala_simulate_blockdiag_load_asset_text_or_inline_json(
        asset_id_or_path,
        "foundation_packet",
        out_data,
        out_len);
}

static hala_status_t hala_simulate_blockdiag_load_foundation_freeze_text(
    const char* asset_id_or_path,
    char** out_data,
    size_t* out_len)
{
    return hala_simulate_blockdiag_load_asset_text_or_inline_json(
        asset_id_or_path,
        "foundation_freeze",
        out_data,
        out_len);
}

static hala_status_t hala_simulate_blockdiag_load_foundation_boundary_text(
    const char* asset_id_or_path,
    char** out_data,
    size_t* out_len)
{
    return hala_simulate_blockdiag_load_asset_text_or_inline_json(
        asset_id_or_path,
        "foundation_boundary",
        out_data,
        out_len);
}

static hala_status_t hala_simulate_blockdiag_load_acceptance_evaluation_text(
    const char* asset_id_or_path,
    char** out_data,
    size_t* out_len)
{
    return hala_simulate_blockdiag_load_asset_text_or_inline_json(
        asset_id_or_path,
        "acceptance_evaluation",
        out_data,
        out_len);
}

static hala_status_t hala_simulate_blockdiag_load_foundation_workspace_entry_text(
    const char* asset_id_or_path,
    char** out_data,
    size_t* out_len)
{
    return hala_simulate_blockdiag_load_asset_text_or_inline_json(
        asset_id_or_path,
        "foundation_workspace_entry",
        out_data,
        out_len);
}

static hala_status_t hala_simulate_blockdiag_load_foundation_manifest_text(
    const char* asset_id_or_path,
    char** out_data,
    size_t* out_len)
{
    return hala_simulate_blockdiag_load_asset_text_or_inline_json(
        asset_id_or_path,
        "foundation_manifest",
        out_data,
        out_len);
}

static const hala_simulate_blockdiag_asset_descriptor_t*
hala_simulate_blockdiag_match_asset_descriptor_by_text(
    const char* asset_text,
    size_t asset_len)
{
    uint32_t index = 0u;

    if (asset_text == NULL) {
        return NULL;
    }

    for (index = 0u;
         index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS);
         ++index) {
        const hala_simulate_blockdiag_asset_descriptor_t* descriptor =
            &HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index];
        char* canonical_text = NULL;
        size_t canonical_len = 0u;
        hala_status_t status = hala_simulate_blockdiag_load_canonical_asset_payload(
            descriptor,
            &canonical_text,
            &canonical_len);
        if (status != HALA_OK) {
            hala_simulate_blockdiag_runtime_free(canonical_text);
            continue;
        }
        if (hala_simulate_blockdiag_text_matches_asset_payload(
                asset_text,
                asset_len,
                canonical_text,
                canonical_len)) {
            hala_simulate_blockdiag_runtime_free(canonical_text);
            return descriptor;
        }
        hala_simulate_blockdiag_runtime_free(canonical_text);
    }
    return NULL;
}

static hala_status_t hala_simulate_blockdiag_resolve_output_asset_root(
    const char* root_path,
    char** out_root,
    int* out_is_freeze_stage_root)
{
    hala_status_t status = HALA_OK;
    char* normalized_root = NULL;
    char* repo_root = NULL;
    char* candidate = NULL;
    char* resolved_root = NULL;
    const char* file_name = NULL;

    HALA_CHECK_PTR(out_root);
    HALA_CHECK_PTR(out_is_freeze_stage_root);
    *out_root = NULL;
    *out_is_freeze_stage_root = 0;

    if (hala_simulate_blockdiag_text_empty(root_path)) {
        status = hala_simulate_blockdiag_repo_root_from_source(&repo_root);
        if (status != HALA_OK) {
            goto cleanup;
        }
        status = hala_simulate_blockdiag_join_paths(
            repo_root,
            "rsrc/hala-simulate",
            &resolved_root);
        if (status != HALA_OK) {
            goto cleanup;
        }
        goto success;
    }

    status = hala_simulate_blockdiag_duplicate_text(root_path, &normalized_root);
    if (status != HALA_OK) {
        goto cleanup;
    }
    hala_simulate_blockdiag_trim_trailing_separators(normalized_root);
    file_name = hala_simulate_blockdiag_path_file_name(normalized_root);

    if (file_name != NULL && strcmp(file_name, "freeze-stage") == 0) {
        status = hala_simulate_blockdiag_duplicate_text(normalized_root, &resolved_root);
        if (status != HALA_OK) {
            goto cleanup;
        }
        *out_is_freeze_stage_root = 1;
        goto success;
    }

    if (file_name != NULL && strcmp(file_name, "hala-simulate") == 0) {
        status = hala_simulate_blockdiag_duplicate_text(normalized_root, &resolved_root);
        if (status != HALA_OK) {
            goto cleanup;
        }
        goto success;
    }

    status = hala_simulate_blockdiag_join_paths(normalized_root, "freeze-stage", &candidate);
    if (status != HALA_OK) {
        goto cleanup;
    }
    if (hala_simulate_blockdiag_directory_exists(candidate)) {
        hala_simulate_blockdiag_runtime_free(candidate);
        candidate = NULL;
        status = hala_simulate_blockdiag_duplicate_text(normalized_root, &resolved_root);
        if (status != HALA_OK) {
            goto cleanup;
        }
        goto success;
    }
    hala_simulate_blockdiag_runtime_free(candidate);
    candidate = NULL;

    status = hala_simulate_blockdiag_join_paths(
        normalized_root,
        "rsrc/hala-simulate",
        &resolved_root);
    if (status != HALA_OK) {
        goto cleanup;
    }

success:
    *out_root = resolved_root;
    resolved_root = NULL;

cleanup:
    hala_simulate_blockdiag_runtime_free(resolved_root);
    hala_simulate_blockdiag_runtime_free(candidate);
    hala_simulate_blockdiag_runtime_free(repo_root);
    hala_simulate_blockdiag_runtime_free(normalized_root);
    return status;
}

static hala_status_t hala_simulate_blockdiag_resolve_output_asset_path(
    const char* output_root,
    int is_freeze_stage_root,
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor,
    char** out_path)
{
    const char* relative_path = NULL;

    HALA_CHECK_PTR(output_root);
    HALA_CHECK_PTR(descriptor);
    HALA_CHECK_PTR(out_path);

    relative_path = is_freeze_stage_root
        ? descriptor->file_name
        : hala_simulate_blockdiag_relative_file_asset_path(descriptor->file_asset);
    HALA_CHECK_PTR(relative_path);
    return hala_simulate_blockdiag_join_paths(output_root, relative_path, out_path);
}

static hala_status_t hala_simulate_blockdiag_export_text_payload(
    const char* payload,
    size_t payload_len,
    char* buffer,
    size_t buffer_size,
    size_t* required_size)
{
    size_t writable = 0u;

    if (payload == NULL && payload_len > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (buffer == NULL && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (required_size != NULL) {
        *required_size = payload_len + 1u;
    }
    if (buffer == NULL || buffer_size == 0u) {
        return HALA_OK;
    }

    writable = buffer_size - 1u;
    if (writable > payload_len) {
        writable = payload_len;
    }
    if (writable > 0u && payload != NULL) {
        memcpy(buffer, payload, writable);
    }
    buffer[writable] = '\0';
    if (payload_len >= buffer_size) {
        return HALA_ERR_OUT_OF_MEMORY;
    }
    return HALA_OK;
}

static void hala_simulate_blockdiag_prepare_bundle(
    hala_simulate_blockdiag_bundle_t* bundle);

static hala_status_t hala_simulate_blockdiag_finalize_bundle(
    hala_simulate_blockdiag_bundle_t* bundle);

static hala_status_t hala_simulate_blockdiag_load_builtin_sample_bundle(
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor,
    hala_simulate_blockdiag_bundle_t* bundle);

static const char* hala_simulate_blockdiag_boundary_role_name(
    hala_simulate_blockdiag_boundary_role_t role);

typedef struct {
    const char* asset_id;
    const char* sample_label;
} hala_simulate_blockdiag_materialized_contract_target_t;

static const hala_simulate_blockdiag_materialized_contract_target_t
    HALA_SIMULATE_BLOCKDIAG_MATERIALIZED_CONTRACT_TARGETS[] = {
        { "teaching_sample", "teaching sample" },
        { "research_sample", "research sample" },
        { "hardware_promotion_evaluation", "hardware promotion evaluation" }
    };

static int hala_simulate_blockdiag_materialized_contract_matches_target(
    const char* minified,
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor_hint,
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor,
    const hala_simulate_blockdiag_bundle_t* canonical_bundle)
{
    char actual_value[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];

    if (descriptor_hint != NULL &&
        descriptor != NULL &&
        strcmp(descriptor_hint->asset_id, descriptor->asset_id) == 0) {
        return 1;
    }

    if (minified == NULL || canonical_bundle == NULL) {
        return 0;
    }

    memset(actual_value, 0, sizeof(actual_value));
    if (hala_simulate_blockdiag_extract_json_string_after_anchor(
            minified,
            "\"block_diagram_object\":{",
            "\"object_id\":\"",
            actual_value,
            sizeof(actual_value)) &&
        strcmp(actual_value, canonical_bundle->object.object_id) == 0) {
        return 1;
    }

    memset(actual_value, 0, sizeof(actual_value));
    if (hala_simulate_blockdiag_extract_json_string_after_anchor(
            minified,
            "\"block_diagram_object\":{",
            "\"diagram_name\":\"",
            actual_value,
            sizeof(actual_value)) &&
        strcmp(actual_value, canonical_bundle->object.display_name) == 0) {
        return 1;
    }

    memset(actual_value, 0, sizeof(actual_value));
    if (hala_simulate_blockdiag_extract_json_string_after_anchor(
            minified,
            "\"block_diagram_object\":{",
            "\"display_name\":\"",
            actual_value,
            sizeof(actual_value)) &&
        strcmp(actual_value, canonical_bundle->object.display_name) == 0) {
        return 1;
    }

    return 0;
}

static void hala_simulate_blockdiag_probe_materialized_string_contract(
    const char* minified,
    const char* sample_label,
    const char* anchor,
    const char* key,
    const char* label,
    const char* expected_value,
    hala_simulate_blockdiag_contract_probe_report_t* report)
{
    char actual_value[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];

    if (minified == NULL || sample_label == NULL || key == NULL ||
        label == NULL || expected_value == NULL || report == NULL) {
        return;
    }

    memset(actual_value, 0, sizeof(actual_value));
    if (!hala_simulate_blockdiag_extract_json_string_after_anchor(
            minified,
            anchor,
            key,
            actual_value,
            sizeof(actual_value)) ||
        strcmp(actual_value, expected_value) != 0) {
        hala_simulate_blockdiag_contract_probe_pushf(
            report,
            "materialized %s %s mismatch: expected %s, got %s",
            sample_label,
            label,
            expected_value,
            actual_value[0] != '\0' ? actual_value : "<missing>");
    }
}

static int hala_simulate_blockdiag_extract_materialized_block_field(
    const char* minified,
    const char* block_id,
    const char* key,
    char* out_value,
    size_t out_value_size)
{
    char anchor[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX * 2u];
    int written = 0;

    if (minified == NULL || block_id == NULL || key == NULL ||
        out_value == NULL || out_value_size == 0u) {
        return 0;
    }

    written = snprintf(
        anchor,
        sizeof(anchor),
        "\"block_name\":\"%s\"",
        block_id);
    if (written <= 0 || (size_t)written >= sizeof(anchor)) {
        return 0;
    }

    return hala_simulate_blockdiag_extract_json_string_after_anchor(
        minified,
        anchor,
        key,
        out_value,
        out_value_size);
}

/* Minimal contract probe for materialized freeze-stage bundle JSON.
   This intentionally extracts only contract fields and does not deserialize
   arbitrary payloads into runtime objects. */
static hala_status_t hala_simulate_blockdiag_probe_materialized_contract_target(
    const char* minified,
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor_hint,
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor,
    const char* sample_label,
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_bundle_t canonical_bundle;
    hala_simulate_blockdiag_contract_probe_report_t probe_report;
    char actual_value[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    const char* expected_diagram_name = NULL;
    uint32_t block_index = 0u;

    HALA_CHECK_PTR(minified);
    HALA_CHECK_PTR(descriptor);
    HALA_CHECK_PTR(sample_label);
    HALA_CHECK_PTR(bundle);

    memset(&canonical_bundle, 0, sizeof(canonical_bundle));
    memset(&probe_report, 0, sizeof(probe_report));
    memset(actual_value, 0, sizeof(actual_value));

    status = hala_simulate_blockdiag_load_builtin_sample_bundle(
        descriptor,
        &canonical_bundle);
    if (status != HALA_OK) {
        return status;
    }

    if (!hala_simulate_blockdiag_materialized_contract_matches_target(
            minified,
            descriptor_hint,
            descriptor,
            &canonical_bundle)) {
        hala_simulate_blockdiag_bundle_destroy(&canonical_bundle);
        return HALA_ERR_INVALID_ARG;
    }

    expected_diagram_name = canonical_bundle.object.display_name;
    hala_simulate_blockdiag_probe_materialized_string_contract(
        minified,
        sample_label,
        NULL,
        "\"version\":\"",
        "version",
        HALA_SIMULATE_BLOCKDIAG_PACKAGE_VERSION_TEXT,
        &probe_report);
    hala_simulate_blockdiag_probe_materialized_string_contract(
        minified,
        sample_label,
        "\"block_diagram_object\":{",
        "\"schema_version\":\"",
        "block_diagram_object.schema_version",
        canonical_bundle.object.schema_version,
        &probe_report);
    hala_simulate_blockdiag_probe_materialized_string_contract(
        minified,
        sample_label,
        "\"block_diagram_object\":{",
        "\"diagram_name\":\"",
        "block_diagram_object.diagram_name",
        expected_diagram_name,
        &probe_report);
    hala_simulate_blockdiag_probe_materialized_string_contract(
        minified,
        sample_label,
        "\"connection_topology_table\":{",
        "\"diagram_name\":\"",
        "connection_topology_table.diagram_name",
        expected_diagram_name,
        &probe_report);
    hala_simulate_blockdiag_probe_materialized_string_contract(
        minified,
        sample_label,
        "\"layout_record\":{",
        "\"diagram_name\":\"",
        "layout_record.diagram_name",
        expected_diagram_name,
        &probe_report);
    hala_simulate_blockdiag_probe_materialized_string_contract(
        minified,
        sample_label,
        "\"semantic_card\":{",
        "\"diagram_name\":\"",
        "semantic_card.diagram_name",
        expected_diagram_name,
        &probe_report);

    for (block_index = 0u; block_index < canonical_bundle.object.block_count; ++block_index) {
        const hala_simulate_blockdiag_block_record_t* block =
            &canonical_bundle.object.blocks[block_index];

        memset(actual_value, 0, sizeof(actual_value));
        if (!hala_simulate_blockdiag_extract_materialized_block_field(
                minified,
                block->block_id,
                "\"parameter_schema_version\":\"",
                actual_value,
                sizeof(actual_value)) ||
            strcmp(actual_value, block->parameter_schema_version) != 0) {
            hala_simulate_blockdiag_contract_probe_pushf(
                &probe_report,
                "materialized %s block %s parameter_schema_version mismatch: expected %s, got %s",
                sample_label,
                block->block_id,
                block->parameter_schema_version,
                actual_value[0] != '\0' ? actual_value : "<missing>");
        }

        memset(actual_value, 0, sizeof(actual_value));
        if (!hala_simulate_blockdiag_extract_materialized_block_field(
                minified,
                block->block_id,
                "\"boundary_role\":\"",
                actual_value,
                sizeof(actual_value))) {
            hala_simulate_blockdiag_contract_probe_pushf(
                &probe_report,
                "materialized %s block %s boundary_role mismatch: expected %s, got <missing>",
                sample_label,
                block->block_id,
                hala_simulate_blockdiag_boundary_role_name(block->boundary_role));
            continue;
        }

        if (strcmp(actual_value, "input") != 0 &&
            strcmp(actual_value, "output") != 0 &&
            strcmp(actual_value, "internal") != 0) {
            hala_simulate_blockdiag_contract_probe_pushf(
                &probe_report,
                "materialized %s block %s boundary_role is invalid: got %s",
                sample_label,
                block->block_id,
                actual_value);
            continue;
        }

        if (strcmp(actual_value, hala_simulate_blockdiag_boundary_role_name(block->boundary_role)) != 0) {
            hala_simulate_blockdiag_contract_probe_pushf(
                &probe_report,
                "materialized %s block %s boundary_role mismatch: expected %s, got %s",
                sample_label,
                block->block_id,
                hala_simulate_blockdiag_boundary_role_name(block->boundary_role),
                actual_value);
        }
    }

    if (probe_report.failure_count == 0u) {
        *bundle = canonical_bundle;
        memset(&canonical_bundle, 0, sizeof(canonical_bundle));
        hala_simulate_blockdiag_bundle_destroy(&canonical_bundle);
        return HALA_OK;
    }

    *bundle = canonical_bundle;
    memset(&canonical_bundle, 0, sizeof(canonical_bundle));
    hala_simulate_blockdiag_object_apply_freeze_contract_report(&bundle->object, &probe_report);
    status = hala_simulate_blockdiag_finalize_bundle(bundle);

    hala_simulate_blockdiag_bundle_destroy(&canonical_bundle);
    return status != HALA_OK ? status : HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
}

static hala_status_t hala_simulate_blockdiag_probe_materialized_contract(
    const char* payload,
    size_t payload_len,
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor_hint,
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_ERR_INVALID_ARG;
    char* minified = NULL;
    size_t minified_len = 0u;
    uint32_t target_index = 0u;

    HALA_CHECK_PTR(payload);
    HALA_CHECK_PTR(bundle);

    status = hala_simulate_blockdiag_json_minify_text(
        payload,
        payload_len,
        &minified,
        &minified_len);
    if (status != HALA_OK) {
        return status;
    }
    (void)minified_len;

    status = HALA_ERR_INVALID_ARG;
    for (target_index = 0u;
         target_index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
             HALA_SIMULATE_BLOCKDIAG_MATERIALIZED_CONTRACT_TARGETS);
         ++target_index) {
        const hala_simulate_blockdiag_materialized_contract_target_t* target =
            &HALA_SIMULATE_BLOCKDIAG_MATERIALIZED_CONTRACT_TARGETS[target_index];
        const hala_simulate_blockdiag_asset_descriptor_t* descriptor =
            hala_simulate_blockdiag_find_asset_descriptor(target->asset_id);

        if (descriptor == NULL) {
            continue;
        }

        status = hala_simulate_blockdiag_probe_materialized_contract_target(
            minified,
            descriptor_hint,
            descriptor,
            target->sample_label,
            bundle);
        if (status != HALA_ERR_INVALID_ARG) {
            break;
        }
    }

    hala_simulate_blockdiag_runtime_free(minified);
    return status;
}

static hala_status_t hala_simulate_blockdiag_add_semantic_texts(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* const* items,
    uint32_t count,
    hala_simulate_blockdiag_semantic_text_adder_t adder)
{
    uint32_t index = 0u;

    HALA_CHECK_PTR(card);
    HALA_CHECK_PTR(adder);
    if (items == NULL) {
        HALA_CHECK_ARG(count == 0u);
        return HALA_OK;
    }

    for (index = 0u; index < count; ++index) {
        hala_status_t status = adder(card, items[index]);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_build_bundle_from_spec(
    const hala_simulate_blockdiag_bundle_spec_t* spec,
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_OK;
    uint32_t block_index = 0u;
    uint32_t connection_index = 0u;
    uint32_t node_index = 0u;
    uint32_t wire_index = 0u;

    HALA_CHECK_PTR(spec);
    HALA_CHECK_PTR(bundle);

    hala_simulate_blockdiag_prepare_bundle(bundle);
    hala_simulate_blockdiag_acceptance_configure(
        &bundle->acceptance,
        spec->functional_threshold,
        spec->numerical_threshold,
        spec->performance_threshold,
        spec->min_samples_per_second,
        spec->max_compile_seconds,
        spec->max_simulation_seconds,
        spec->max_nonfinite_signals);

    status = hala_simulate_blockdiag_object_init(
        &bundle->object,
        NULL,
        spec->object_id,
        spec->display_name,
        spec->block_count);
    if (status != HALA_OK) {
        goto fail;
    }

    for (block_index = 0u; block_index < spec->block_count; ++block_index) {
        const hala_simulate_blockdiag_block_spec_t* block_spec = &spec->blocks[block_index];
        uint32_t runtime_block_index = 0u;
        uint32_t parameter_index = 0u;

        status = hala_simulate_blockdiag_object_add_block(
            &bundle->object,
            block_spec->block_id,
            block_spec->display_name,
            block_spec->kind,
            block_spec->input_count,
            block_spec->output_count,
            block_spec->direct_feedthrough,
            block_spec->boundary_role,
            &runtime_block_index);
        if (status != HALA_OK) {
            goto fail;
        }

        for (parameter_index = 0u; parameter_index < block_spec->parameter_count; ++parameter_index) {
            const hala_simulate_blockdiag_parameter_spec_t* parameter =
                &block_spec->parameters[parameter_index];
            status = hala_simulate_blockdiag_block_set_parameter(
                &bundle->object,
                runtime_block_index,
                parameter->key,
                parameter->value,
                parameter->unit);
            if (status != HALA_OK) {
                goto fail;
            }
        }
    }

    status = hala_simulate_blockdiag_topology_init(
        &bundle->topology,
        NULL,
        spec->topology_id,
        spec->block_count,
        spec->connection_count);
    if (status != HALA_OK) {
        goto fail;
    }

    for (connection_index = 0u; connection_index < spec->connection_count; ++connection_index) {
        const hala_simulate_blockdiag_connection_spec_t* connection_spec =
            &spec->connections[connection_index];
        int32_t source_block_index = hala_simulate_blockdiag_object_find_block(
            &bundle->object,
            connection_spec->source_block_id);
        int32_t target_block_index = hala_simulate_blockdiag_object_find_block(
            &bundle->object,
            connection_spec->target_block_id);

        if (source_block_index < 0 || target_block_index < 0) {
            status = HALA_ERR_INVALID_ARG;
            goto fail;
        }

        status = hala_simulate_blockdiag_topology_add_connection(
            &bundle->topology,
            connection_spec->connection_id,
            (uint32_t)source_block_index,
            connection_spec->source_port_index,
            (uint32_t)target_block_index,
            connection_spec->target_port_index,
            connection_spec->gain,
            connection_spec->delay_s);
        if (status != HALA_OK) {
            goto fail;
        }
    }

    status = hala_simulate_blockdiag_topology_finalize(&bundle->object, &bundle->topology);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_layout_init(
        &bundle->layout,
        NULL,
        spec->layout_id,
        spec->canvas_name,
        spec->viewport_width,
        spec->viewport_height,
        spec->node_count,
        spec->wire_count);
    if (status != HALA_OK) {
        goto fail;
    }

    for (node_index = 0u; node_index < spec->node_count; ++node_index) {
        const hala_simulate_blockdiag_layout_node_spec_t* node_spec = &spec->nodes[node_index];
        status = hala_simulate_blockdiag_layout_add_node(
            &bundle->layout,
            node_spec->block_id,
            node_spec->x,
            node_spec->y,
            node_spec->width,
            node_spec->height,
            node_spec->layer);
        if (status != HALA_OK) {
            goto fail;
        }
    }

    for (wire_index = 0u; wire_index < spec->wire_count; ++wire_index) {
        const hala_simulate_blockdiag_layout_wire_spec_t* wire_spec = &spec->wires[wire_index];
        status = hala_simulate_blockdiag_layout_add_wire(
            &bundle->layout,
            wire_spec->source_id,
            wire_spec->target_id,
            wire_spec->x0,
            wire_spec->y0,
            wire_spec->x1,
            wire_spec->y1);
        if (status != HALA_OK) {
            goto fail;
        }
    }

    hala_simulate_blockdiag_semantic_card_init(
        &bundle->semantic_card,
        spec->card_id,
        spec->card_title,
        spec->card_summary);

    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        HALA_SIMULATE_BLOCKDIAG_SHARED_WORKFLOWS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_WORKFLOWS),
        hala_simulate_blockdiag_semantic_card_add_workflow);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        spec->public_promises,
        spec->public_promise_count,
        hala_simulate_blockdiag_semantic_card_add_public_promise);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        spec->internal_only,
        spec->internal_only_count,
        hala_simulate_blockdiag_semantic_card_add_internal_only);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        spec->promotion_steps,
        spec->promotion_step_count,
        hala_simulate_blockdiag_semantic_card_add_promotion_step);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS),
        hala_simulate_blockdiag_semantic_card_add_asset_path);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        HALA_SIMULATE_BLOCKDIAG_SHARED_REFERENCE_PROFILES,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_REFERENCE_PROFILES),
        hala_simulate_blockdiag_semantic_card_add_reference_profile);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS),
        hala_simulate_blockdiag_semantic_card_add_integration_target);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        spec->solver_profiles,
        spec->solver_profile_count,
        hala_simulate_blockdiag_semantic_card_add_solver_profile);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        spec->boundary_inputs,
        spec->boundary_input_count,
        hala_simulate_blockdiag_semantic_card_add_boundary_input);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        spec->boundary_outputs,
        spec->boundary_output_count,
        hala_simulate_blockdiag_semantic_card_add_boundary_output);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_add_semantic_texts(
        &bundle->semantic_card,
        HALA_SIMULATE_BLOCKDIAG_SHARED_NOTES,
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_NOTES),
        hala_simulate_blockdiag_semantic_card_add_note);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_semantic_card_set_external_bridge_policy(
        &bundle->semantic_card,
        spec->external_bridge_scope,
        spec->replacement_plan,
        spec->exit_condition);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_finalize_bundle(bundle);
    if (status != HALA_OK) {
        goto fail;
    }
    return HALA_OK;

fail:
    hala_simulate_blockdiag_bundle_destroy(bundle);
    return status;
}

static hala_status_t hala_simulate_blockdiag_load_builtin_sample_bundle(
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor,
    hala_simulate_blockdiag_bundle_t* bundle)
{
    HALA_CHECK_PTR(descriptor);
    HALA_CHECK_PTR(bundle);

    if (strcmp(descriptor->asset_id, "teaching_sample") == 0) {
        return hala_simulate_blockdiag_build_bundle_from_spec(
            &HALA_SIMULATE_BLOCKDIAG_TEACHING_BUNDLE_SPEC,
            bundle);
    }
    if (strcmp(descriptor->asset_id, "research_sample") == 0) {
        return hala_simulate_blockdiag_build_bundle_from_spec(
            &HALA_SIMULATE_BLOCKDIAG_RESEARCH_BUNDLE_SPEC,
            bundle);
    }
    if (strcmp(descriptor->asset_id, "hardware_promotion_evaluation") == 0) {
        return hala_simulate_blockdiag_build_bundle_from_spec(
            &HALA_SIMULATE_BLOCKDIAG_HARDWARE_BUNDLE_SPEC,
            bundle);
    }
    return HALA_ERR_INVALID_ARG;
}

static hala_status_t hala_simulate_blockdiag_export_descriptor_asset_json(
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor,
    char* buffer,
    size_t buffer_size,
    size_t* required_size)
{
    hala_status_t status = HALA_OK;
    char* payload = NULL;
    size_t payload_len = 0u;

    HALA_CHECK_PTR(descriptor);

    status = hala_simulate_blockdiag_load_asset_text(descriptor, &payload, &payload_len);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_simulate_blockdiag_export_text_payload(
        payload,
        payload_len,
        buffer,
        buffer_size,
        required_size);
    hala_simulate_blockdiag_runtime_free(payload);
    return status;
}

typedef struct {
    char* buffer;
    size_t capacity;
    size_t length;
} hala_simulate_blockdiag_json_writer_t;

static void hala_simulate_blockdiag_json_writer_init(
    hala_simulate_blockdiag_json_writer_t* writer,
    char* buffer,
    size_t capacity)
{
    if (writer == NULL) {
        return;
    }
    writer->buffer = buffer;
    writer->capacity = capacity;
    writer->length = 0u;
    if (buffer != NULL && capacity > 0u) {
        buffer[0] = '\0';
    }
}

static void hala_simulate_blockdiag_json_writer_append_raw(
    hala_simulate_blockdiag_json_writer_t* writer,
    const char* text,
    size_t length)
{
    size_t writable = 0u;
    if (writer == NULL || text == NULL || length == 0u) {
        return;
    }
    if (writer->buffer != NULL && writer->capacity > 0u && writer->length < writer->capacity - 1u) {
        writable = writer->capacity - 1u - writer->length;
        if (writable > length) {
            writable = length;
        }
        memcpy(writer->buffer + writer->length, text, writable);
    }
    writer->length += length;
}

static void hala_simulate_blockdiag_json_writer_append_text(
    hala_simulate_blockdiag_json_writer_t* writer,
    const char* text)
{
    if (text == NULL) {
        return;
    }
    hala_simulate_blockdiag_json_writer_append_raw(writer, text, strlen(text));
}

static void hala_simulate_blockdiag_json_writer_append_char(
    hala_simulate_blockdiag_json_writer_t* writer,
    char value)
{
    hala_simulate_blockdiag_json_writer_append_raw(writer, &value, 1u);
}

static void hala_simulate_blockdiag_json_writer_append_u32(
    hala_simulate_blockdiag_json_writer_t* writer,
    uint32_t value)
{
    char buffer[32];
    int written = snprintf(buffer, sizeof(buffer), "%u", value);
    if (written > 0) {
        hala_simulate_blockdiag_json_writer_append_raw(writer, buffer, (size_t)written);
    }
}

static void hala_simulate_blockdiag_json_writer_append_double(
    hala_simulate_blockdiag_json_writer_t* writer,
    double value)
{
    char buffer[64];
    int written = 0;
    if (!isfinite(value)) {
        value = 0.0;
    }
    written = snprintf(buffer, sizeof(buffer), "%.17g", value);
    if (written > 0) {
        hala_simulate_blockdiag_json_writer_append_raw(writer, buffer, (size_t)written);
    }
}

static void hala_simulate_blockdiag_json_writer_append_json_string(
    hala_simulate_blockdiag_json_writer_t* writer,
    const char* text)
{
    const unsigned char* cursor = (const unsigned char*)text;
    hala_simulate_blockdiag_json_writer_append_char(writer, '"');
    if (cursor != NULL) {
        while (*cursor != '\0') {
            char escaped[7];
            switch (*cursor) {
                case '\\':
                    hala_simulate_blockdiag_json_writer_append_text(writer, "\\\\");
                    break;
                case '"':
                    hala_simulate_blockdiag_json_writer_append_text(writer, "\\\"");
                    break;
                case '\b':
                    hala_simulate_blockdiag_json_writer_append_text(writer, "\\b");
                    break;
                case '\f':
                    hala_simulate_blockdiag_json_writer_append_text(writer, "\\f");
                    break;
                case '\n':
                    hala_simulate_blockdiag_json_writer_append_text(writer, "\\n");
                    break;
                case '\r':
                    hala_simulate_blockdiag_json_writer_append_text(writer, "\\r");
                    break;
                case '\t':
                    hala_simulate_blockdiag_json_writer_append_text(writer, "\\t");
                    break;
                default:
                    if (*cursor < 0x20u) {
                        int written = snprintf(escaped, sizeof(escaped), "\\u%04x", (unsigned int)*cursor);
                        if (written > 0) {
                            hala_simulate_blockdiag_json_writer_append_raw(
                                writer,
                                escaped,
                                (size_t)written);
                        }
                    } else {
                        char value = (char)*cursor;
                        hala_simulate_blockdiag_json_writer_append_raw(writer, &value, 1u);
                    }
                    break;
            }
            ++cursor;
        }
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, '"');
}

static hala_status_t hala_simulate_blockdiag_json_writer_finish(
    hala_simulate_blockdiag_json_writer_t* writer,
    size_t* required_size)
{
    if (writer == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (required_size != NULL) {
        *required_size = writer->length + 1u;
    }
    if (writer->buffer != NULL && writer->capacity > 0u) {
        if (writer->length < writer->capacity) {
            writer->buffer[writer->length] = '\0';
        } else {
            writer->buffer[writer->capacity - 1u] = '\0';
        }
    }
    if (writer->buffer != NULL && (writer->capacity == 0u || writer->length >= writer->capacity)) {
        return HALA_ERR_OUT_OF_MEMORY;
    }
    return HALA_OK;
}

static const char* hala_simulate_blockdiag_boundary_role_name(
    hala_simulate_blockdiag_boundary_role_t role)
{
    switch (role) {
        case HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT:
            return "input";
        case HALA_SIMULATE_BLOCKDIAG_BOUNDARY_OUTPUT:
            return "output";
        case HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL:
        default:
            return "internal";
    }
}

static const char* hala_simulate_blockdiag_bundle_diagram_name(
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    if (bundle == NULL) {
        return "";
    }
    if (!hala_simulate_blockdiag_text_empty(bundle->object.object_id)) {
        return bundle->object.object_id;
    }
    if (!hala_simulate_blockdiag_text_empty(bundle->object.display_name)) {
        return bundle->object.display_name;
    }
    return "blockdiagram";
}

static const char* hala_simulate_blockdiag_block_name_at(
    const hala_simulate_blockdiag_object_t* object,
    uint32_t block_index)
{
    if (object == NULL || object->blocks == NULL || block_index >= object->block_count) {
        return "";
    }
    return object->blocks[block_index].block_id;
}

static uint32_t hala_simulate_blockdiag_indegree_at(
    const hala_simulate_blockdiag_topology_table_t* topology,
    uint32_t block_index)
{
    if (topology == NULL || topology->indegree == NULL || block_index >= topology->block_count) {
        return 0u;
    }
    return topology->indegree[block_index];
}

static uint32_t hala_simulate_blockdiag_outdegree_at(
    const hala_simulate_blockdiag_topology_table_t* topology,
    uint32_t block_index)
{
    if (topology == NULL || topology->outdegree == NULL || block_index >= topology->block_count) {
        return 0u;
    }
    return topology->outdegree[block_index];
}

static void hala_simulate_blockdiag_json_append_text_array64(
    hala_simulate_blockdiag_json_writer_t* writer,
    const char items[][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX],
    uint32_t count)
{
    uint32_t i = 0u;
    hala_simulate_blockdiag_json_writer_append_char(writer, '[');
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        }
        hala_simulate_blockdiag_json_writer_append_json_string(writer, items[i]);
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, ']');
}

static void hala_simulate_blockdiag_json_append_boundary_role_array(
    hala_simulate_blockdiag_json_writer_t* writer,
    const hala_simulate_blockdiag_object_t* object,
    hala_simulate_blockdiag_boundary_role_t role)
{
    uint32_t i = 0u;
    int first = 1;
    hala_simulate_blockdiag_json_writer_append_char(writer, '[');
    if (object != NULL && object->blocks != NULL) {
        for (i = 0u; i < object->block_count; ++i) {
            if (object->blocks[i].boundary_role != role) {
                continue;
            }
            if (!first) {
                hala_simulate_blockdiag_json_writer_append_char(writer, ',');
            }
            first = 0;
            hala_simulate_blockdiag_json_writer_append_json_string(writer, object->blocks[i].block_id);
        }
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, ']');
}

static void hala_simulate_blockdiag_json_append_execution_order(
    hala_simulate_blockdiag_json_writer_t* writer,
    const hala_simulate_blockdiag_object_t* object)
{
    uint32_t i = 0u;
    hala_simulate_blockdiag_json_writer_append_char(writer, '[');
    if (object != NULL && object->blocks != NULL) {
        for (i = 0u; i < object->block_count; ++i) {
            if (i > 0u) {
                hala_simulate_blockdiag_json_writer_append_char(writer, ',');
            }
            hala_simulate_blockdiag_json_writer_append_json_string(writer, object->blocks[i].block_id);
        }
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, ']');
}

static void hala_simulate_blockdiag_json_append_block_record(
    hala_simulate_blockdiag_json_writer_t* writer,
    const hala_simulate_blockdiag_block_record_t* block)
{
    uint32_t i = 0u;
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');

    hala_simulate_blockdiag_json_writer_append_json_string(writer, "block_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, block != NULL ? block->block_id : "");

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "display_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(
        writer,
        (block != NULL && !hala_simulate_blockdiag_text_empty(block->display_name))
            ? block->display_name
            : (block != NULL ? block->block_id : ""));

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "block_kind");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, block != NULL ? block->kind : "");

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "n_inputs");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_u32(writer, block != NULL ? block->input_count : 0u);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "n_outputs");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_u32(writer, block != NULL ? block->output_count : 0u);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "direct_feedthrough");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_text(
        writer,
        (block != NULL && block->direct_feedthrough != 0u) ? "true" : "false");

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "parameters");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');
    if (block != NULL) {
        for (i = 0u; i < block->parameter_count; ++i) {
            if (i > 0u) {
                hala_simulate_blockdiag_json_writer_append_char(writer, ',');
            }
            hala_simulate_blockdiag_json_writer_append_json_string(writer, block->parameter_keys[i]);
            hala_simulate_blockdiag_json_writer_append_char(writer, ':');
            hala_simulate_blockdiag_json_writer_append_double(writer, block->parameter_values[i]);
        }
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, '}');

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "parameter_units");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');
    if (block != NULL) {
        for (i = 0u; i < block->parameter_count; ++i) {
            if (i > 0u) {
                hala_simulate_blockdiag_json_writer_append_char(writer, ',');
            }
            hala_simulate_blockdiag_json_writer_append_json_string(writer, block->parameter_keys[i]);
            hala_simulate_blockdiag_json_writer_append_char(writer, ':');
            hala_simulate_blockdiag_json_writer_append_json_string(writer, block->parameter_units[i]);
        }
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, '}');

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "parameter_schema_version");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(
        writer,
        (block != NULL && !hala_simulate_blockdiag_text_empty(block->parameter_schema_version))
            ? block->parameter_schema_version
            : "");

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "boundary_role");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(
        writer,
        block != NULL ? hala_simulate_blockdiag_boundary_role_name(block->boundary_role) : "internal");

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagnostics");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_text(writer, "[]");

    hala_simulate_blockdiag_json_writer_append_char(writer, '}');
}

static void hala_simulate_blockdiag_json_append_object(
    hala_simulate_blockdiag_json_writer_t* writer,
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    uint32_t i = 0u;
    const char* diagram_name = hala_simulate_blockdiag_bundle_diagram_name(bundle);
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');

    hala_simulate_blockdiag_json_writer_append_json_string(writer, "version");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, HALA_SIMULATE_BLOCKDIAG_OBJECT_VERSION_TEXT);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "object_id");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->object.object_id);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagram_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, diagram_name);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "display_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(
        writer,
        !hala_simulate_blockdiag_text_empty(bundle->object.display_name)
            ? bundle->object.display_name
            : diagram_name);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "schema_version");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->object.schema_version);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "stage_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->object.stage_name);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "workspace_entry");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->workspace_entry);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "scheduler_entry");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->scheduler_entry);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "project_entry");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->project_entry);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "result_package");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->object.result_package);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "cache_package");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->object.cache_package);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "regression_package");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->object.regression_package);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "revision");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_u32(writer, bundle->object.revision);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "blocks");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_char(writer, '[');
    for (i = 0u; i < bundle->object.block_count; ++i) {
        if (i > 0u) {
            hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        }
        hala_simulate_blockdiag_json_append_block_record(writer, &bundle->object.blocks[i]);
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, ']');

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "entry_blocks");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_boundary_role_array(
        writer,
        &bundle->object,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "exit_blocks");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_boundary_role_array(
        writer,
        &bundle->object,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_OUTPUT);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "boundary_inputs");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(
        writer,
        bundle->semantic_card.boundary_inputs,
        bundle->semantic_card.boundary_input_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "boundary_outputs");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(
        writer,
        bundle->semantic_card.boundary_outputs,
        bundle->semantic_card.boundary_output_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "execution_order");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_execution_order(writer, &bundle->object);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagnostics");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_text(writer, "[]");

    hala_simulate_blockdiag_json_writer_append_char(writer, '}');
}

static void hala_simulate_blockdiag_json_append_connection_endpoint(
    hala_simulate_blockdiag_json_writer_t* writer,
    const char* block_name,
    uint32_t port_index,
    const char* direction)
{
    char key_buffer[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX * 2u + 16u];
    int key_written = 0;
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');

    hala_simulate_blockdiag_json_writer_append_json_string(writer, "block_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, block_name);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "port_index");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_u32(writer, port_index);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "direction");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, direction);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "label");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "");

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "unit");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "");

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "signal_kind");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "scalar");

    key_written = snprintf(
        key_buffer,
        sizeof(key_buffer),
        "%s.%s[%u]",
        block_name != NULL ? block_name : "",
        direction != NULL ? direction : "",
        port_index);
    if (key_written < 0) {
        key_buffer[0] = '\0';
    } else if ((size_t)key_written >= sizeof(key_buffer)) {
        key_buffer[sizeof(key_buffer) - 1u] = '\0';
    }

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "key");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, key_buffer);

    hala_simulate_blockdiag_json_writer_append_char(writer, '}');
}

static void hala_simulate_blockdiag_json_append_topology(
    hala_simulate_blockdiag_json_writer_t* writer,
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    uint32_t i = 0u;
    const char* diagram_name = hala_simulate_blockdiag_bundle_diagram_name(bundle);
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');

    hala_simulate_blockdiag_json_writer_append_json_string(writer, "version");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, HALA_SIMULATE_BLOCKDIAG_TOPOLOGY_VERSION_TEXT);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "topology_id");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->topology.topology_id);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagram_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, diagram_name);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "block_count");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_u32(writer, bundle->topology.block_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "connection_count");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_u32(writer, bundle->topology.connection_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "connections");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_char(writer, '[');
    for (i = 0u; i < bundle->topology.connection_count; ++i) {
        const hala_simulate_blockdiag_connection_record_t* connection = &bundle->topology.connections[i];
        if (i > 0u) {
            hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        }
        hala_simulate_blockdiag_json_writer_append_char(writer, '{');

        hala_simulate_blockdiag_json_writer_append_json_string(writer, "source");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_append_connection_endpoint(
            writer,
            hala_simulate_blockdiag_block_name_at(&bundle->object, connection->source_block_index),
            connection->source_port_index,
            "out");

        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "target");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_append_connection_endpoint(
            writer,
            hala_simulate_blockdiag_block_name_at(&bundle->object, connection->target_block_index),
            connection->target_port_index,
            "in");

        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "gain");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_double(writer, connection->gain);

        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "delay");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_double(writer, connection->delay_s);

        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "label");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "");

        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "metadata");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_text(writer, "{}");

        hala_simulate_blockdiag_json_writer_append_char(writer, '}');
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, ']');

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "fan_in");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');
    for (i = 0u; i < bundle->object.block_count; ++i) {
        if (i > 0u) {
            hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        }
        hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->object.blocks[i].block_id);
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_u32(writer, hala_simulate_blockdiag_indegree_at(&bundle->topology, i));
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, '}');

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "fan_out");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');
    for (i = 0u; i < bundle->object.block_count; ++i) {
        if (i > 0u) {
            hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        }
        hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->object.blocks[i].block_id);
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_u32(writer, hala_simulate_blockdiag_outdegree_at(&bundle->topology, i));
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, '}');

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "delayed_edges");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_u32(writer, bundle->topology.delayed_edge_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagnostics");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_text(writer, "[]");

    hala_simulate_blockdiag_json_writer_append_char(writer, '}');
}

static const hala_simulate_blockdiag_connection_record_t* hala_simulate_blockdiag_find_wire_connection(
    const hala_simulate_blockdiag_bundle_t* bundle,
    const hala_simulate_blockdiag_layout_wire_t* wire,
    uint32_t preferred_index)
{
    uint32_t i = 0u;
    const hala_simulate_blockdiag_connection_record_t* candidate = NULL;
    if (bundle == NULL || wire == NULL || bundle->topology.connections == NULL) {
        return NULL;
    }
    if (preferred_index < bundle->topology.connection_count) {
        candidate = &bundle->topology.connections[preferred_index];
        if (strcmp(
                hala_simulate_blockdiag_block_name_at(&bundle->object, candidate->source_block_index),
                wire->source_id) == 0 &&
            strcmp(
                hala_simulate_blockdiag_block_name_at(&bundle->object, candidate->target_block_index),
                wire->target_id) == 0) {
            return candidate;
        }
    }
    for (i = 0u; i < bundle->topology.connection_count; ++i) {
        candidate = &bundle->topology.connections[i];
        if (strcmp(
                hala_simulate_blockdiag_block_name_at(&bundle->object, candidate->source_block_index),
                wire->source_id) == 0 &&
            strcmp(
                hala_simulate_blockdiag_block_name_at(&bundle->object, candidate->target_block_index),
                wire->target_id) == 0) {
            return candidate;
        }
    }
    return NULL;
}

static void hala_simulate_blockdiag_json_append_layout(
    hala_simulate_blockdiag_json_writer_t* writer,
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    uint32_t i = 0u;
    const char* diagram_name = hala_simulate_blockdiag_bundle_diagram_name(bundle);
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');

    hala_simulate_blockdiag_json_writer_append_json_string(writer, "version");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, HALA_SIMULATE_BLOCKDIAG_LAYOUT_VERSION_TEXT);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "layout_id");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->layout.layout_id);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagram_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, diagram_name);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "canvas_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->layout.canvas_name);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "nodes");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_char(writer, '[');
    for (i = 0u; i < bundle->layout.node_count; ++i) {
        const hala_simulate_blockdiag_layout_node_t* node = &bundle->layout.nodes[i];
        if (i > 0u) {
            hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        }
        hala_simulate_blockdiag_json_writer_append_char(writer, '{');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "block_name");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, node->block_id);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "x");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_double(writer, node->x);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "y");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_double(writer, node->y);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "width");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_double(writer, node->width);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "height");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_double(writer, node->height);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "layer");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_u32(writer, node->layer);
        hala_simulate_blockdiag_json_writer_append_char(writer, '}');
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, ']');

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "wires");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_char(writer, '[');
    for (i = 0u; i < bundle->layout.wire_count; ++i) {
        char source_key[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
        char target_key[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
        double mid_x = 0.0;
        const hala_simulate_blockdiag_layout_wire_t* wire = &bundle->layout.wires[i];
        const hala_simulate_blockdiag_connection_record_t* connection =
            hala_simulate_blockdiag_find_wire_connection(bundle, wire, i);
        const char* source_block = wire->source_id;
        const char* target_block = wire->target_id;
        uint32_t source_port_index = 0u;
        uint32_t target_port_index = 0u;
        if (connection != NULL) {
            source_block = hala_simulate_blockdiag_block_name_at(
                &bundle->object,
                connection->source_block_index);
            target_block = hala_simulate_blockdiag_block_name_at(
                &bundle->object,
                connection->target_block_index);
            source_port_index = connection->source_port_index;
            target_port_index = connection->target_port_index;
        }
        mid_x = 0.5 * (wire->x0 + wire->x1);
        (void)snprintf(source_key, sizeof(source_key), "%s.out[%u]", source_block, source_port_index);
        (void)snprintf(target_key, sizeof(target_key), "%s.in[%u]", target_block, target_port_index);
        if (i > 0u) {
            hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        }
        hala_simulate_blockdiag_json_writer_append_char(writer, '{');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "source_key");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, source_key);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "target_key");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, target_key);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_json_string(writer, "vertices");
        hala_simulate_blockdiag_json_writer_append_char(writer, ':');
        hala_simulate_blockdiag_json_writer_append_char(writer, '[');
        hala_simulate_blockdiag_json_writer_append_char(writer, '[');
        hala_simulate_blockdiag_json_writer_append_double(writer, wire->x0);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_double(writer, wire->y0);
        hala_simulate_blockdiag_json_writer_append_text(writer, "],[");
        hala_simulate_blockdiag_json_writer_append_double(writer, mid_x);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_double(writer, wire->y0);
        hala_simulate_blockdiag_json_writer_append_text(writer, "],[");
        hala_simulate_blockdiag_json_writer_append_double(writer, mid_x);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_double(writer, wire->y1);
        hala_simulate_blockdiag_json_writer_append_text(writer, "],[");
        hala_simulate_blockdiag_json_writer_append_double(writer, wire->x1);
        hala_simulate_blockdiag_json_writer_append_char(writer, ',');
        hala_simulate_blockdiag_json_writer_append_double(writer, wire->y1);
        hala_simulate_blockdiag_json_writer_append_text(writer, "]]");
        hala_simulate_blockdiag_json_writer_append_char(writer, '}');
    }
    hala_simulate_blockdiag_json_writer_append_char(writer, ']');

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "viewport");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "width");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, bundle->layout.viewport_width);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "height");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, bundle->layout.viewport_height);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "zoom");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, bundle->layout.viewport_zoom);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "center_x");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, bundle->layout.center_x);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "center_y");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, bundle->layout.center_y);
    hala_simulate_blockdiag_json_writer_append_char(writer, '}');

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagnostics");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_text(writer, "[]");

    hala_simulate_blockdiag_json_writer_append_char(writer, '}');
}

static void hala_simulate_blockdiag_json_append_acceptance_thresholds(
    hala_simulate_blockdiag_json_writer_t* writer,
    const hala_simulate_blockdiag_acceptance_gate_t* acceptance)
{
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "functional_completeness_min");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, acceptance != NULL ? acceptance->functional_threshold : 0.95);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "numerical_stability_min");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, acceptance != NULL ? acceptance->numerical_threshold : 1.0);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "performance_ceiling_min");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, acceptance != NULL ? acceptance->performance_threshold : 1.0);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "min_samples_per_second");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, acceptance != NULL ? acceptance->min_samples_per_second : 1500.0);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "max_compile_seconds");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, acceptance != NULL ? acceptance->max_compile_seconds : 0.75);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "max_simulation_seconds");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_double(writer, acceptance != NULL ? acceptance->max_simulation_seconds : 1.25);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "max_nonfinite_signals");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_u32(writer, acceptance != NULL ? acceptance->max_nonfinite_signals : 0u);
    hala_simulate_blockdiag_json_writer_append_char(writer, '}');
}

static void hala_simulate_blockdiag_json_append_semantic_card(
    hala_simulate_blockdiag_json_writer_t* writer,
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    const char* diagram_name = hala_simulate_blockdiag_bundle_diagram_name(bundle);
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');

    hala_simulate_blockdiag_json_writer_append_json_string(writer, "version");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, HALA_SIMULATE_BLOCKDIAG_SEMANTIC_VERSION_TEXT);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "card_id");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->semantic_card.card_id);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagram_name");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, diagram_name);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "title");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->semantic_card.title);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "summary");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->semantic_card.summary);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "workflow_bindings");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.workflows, bundle->semantic_card.workflow_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "public_capabilities");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.public_promises, bundle->semantic_card.public_promise_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "internal_validation_capabilities");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.internal_only, bundle->semantic_card.internal_only_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "promotion_path");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.promotion_steps, bundle->semantic_card.promotion_step_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "asset_paths");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.asset_paths, bundle->semantic_card.asset_path_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "reference_systems");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.reference_profiles, bundle->semantic_card.reference_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "integration_targets");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.integration_targets, bundle->semantic_card.integration_target_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "solver_profiles");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.solver_profiles, bundle->semantic_card.solver_profile_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "boundary_inputs");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.boundary_inputs, bundle->semantic_card.boundary_input_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "boundary_outputs");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_text_array64(writer, bundle->semantic_card.boundary_outputs, bundle->semantic_card.boundary_output_count);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "external_bridge_scope");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->semantic_card.external_bridge_scope);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "replacement_plan");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->semantic_card.replacement_plan);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "exit_condition");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, bundle->semantic_card.exit_condition);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "acceptance_thresholds");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_acceptance_thresholds(writer, &bundle->acceptance);

    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagnostics");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_text(writer, "[]");

    hala_simulate_blockdiag_json_writer_append_char(writer, '}');
}

static void hala_simulate_blockdiag_json_append_bundle(
    hala_simulate_blockdiag_json_writer_t* writer,
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_simulate_blockdiag_json_writer_append_char(writer, '{');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "version");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, HALA_SIMULATE_BLOCKDIAG_PACKAGE_VERSION_TEXT);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "block_diagram_object");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_object(writer, bundle);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "connection_topology_table");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_topology(writer, bundle);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "layout_record");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_layout(writer, bundle);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "semantic_card");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_append_semantic_card(writer, bundle);
    hala_simulate_blockdiag_json_writer_append_char(writer, ',');
    hala_simulate_blockdiag_json_writer_append_json_string(writer, "diagnostics");
    hala_simulate_blockdiag_json_writer_append_char(writer, ':');
    hala_simulate_blockdiag_json_writer_append_text(writer, "[]");
    hala_simulate_blockdiag_json_writer_append_char(writer, '}');
}

static hala_status_t hala_simulate_blockdiag_build_sample_by_id(
    const char* sample_id,
    hala_simulate_blockdiag_bundle_t* bundle)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;
    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_PTR(bundle);
    descriptor = hala_simulate_blockdiag_find_asset_descriptor(sample_id);
    if (descriptor != NULL && descriptor->template_id != NULL) {
        sample_id = descriptor->template_id;
    }
    if (strcmp(sample_id, "blockdiagram_teaching_sample") == 0) {
        return hala_simulate_blockdiag_build_teaching_sample(bundle);
    }
    if (strcmp(sample_id, "blockdiagram_research_sample") == 0) {
        return hala_simulate_blockdiag_build_research_sample(bundle);
    }
    if (strcmp(sample_id, "blockdiagram_hardware_promotion_evaluation") == 0) {
        return hala_simulate_blockdiag_build_hardware_promotion_evaluation(bundle);
    }
    return HALA_ERR_INVALID_ARG;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_sample_bundle(
    const char* sample_id,
    hala_simulate_blockdiag_bundle_t* bundle)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;

    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_PTR(bundle);
    descriptor = hala_simulate_blockdiag_find_asset_descriptor(sample_id);
    if (descriptor != NULL && descriptor->template_id != NULL) {
        return hala_simulate_blockdiag_load_builtin_sample_bundle(descriptor, bundle);
    }
    return hala_simulate_blockdiag_build_sample_by_id(sample_id, bundle);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_frozen_asset_bundle(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_bundle_t* bundle)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor_hint = NULL;
    hala_status_t read_status = HALA_OK;
    char* payload = NULL;
    size_t payload_len = 0u;
    int explicit_path = 0;
    int json_name = 0;
    int inline_json = 0;

    HALA_CHECK_PTR(asset_id_or_path);
    HALA_CHECK_PTR(bundle);

    descriptor = hala_simulate_blockdiag_find_asset_descriptor(asset_id_or_path);
    descriptor_hint = descriptor;
    explicit_path = hala_simulate_blockdiag_path_is_explicit(asset_id_or_path);
    json_name = hala_simulate_blockdiag_text_has_json_extension(asset_id_or_path);
    inline_json =
        descriptor == NULL &&
        !explicit_path &&
        !json_name &&
        hala_simulate_blockdiag_text_looks_like_json_payload(asset_id_or_path);

    if (inline_json) {
        read_status = hala_simulate_blockdiag_duplicate_text(asset_id_or_path, &payload);
        if (read_status != HALA_OK) {
            return read_status;
        }
        payload_len = strlen(payload);
        descriptor = hala_simulate_blockdiag_match_asset_descriptor_by_text(payload, payload_len);
        if (descriptor == NULL) {
            hala_status_t probe_status =
                hala_simulate_blockdiag_probe_materialized_contract(
                    payload,
                    payload_len,
                    descriptor_hint,
                    bundle);
            hala_simulate_blockdiag_runtime_free(payload);
            if (probe_status != HALA_ERR_INVALID_ARG) {
                return probe_status;
            }
            return HALA_ERR_INVALID_ARG;
        }
        hala_simulate_blockdiag_runtime_free(payload);
        payload = NULL;
    } else if (explicit_path || json_name || descriptor == NULL) {
        read_status = hala_simulate_blockdiag_read_text_file(
            asset_id_or_path,
            &payload,
            &payload_len);
        if (read_status == HALA_OK) {
            descriptor = hala_simulate_blockdiag_match_asset_descriptor_by_text(payload, payload_len);
            if (descriptor == NULL) {
                hala_status_t probe_status =
                    hala_simulate_blockdiag_probe_materialized_contract(
                        payload,
                        payload_len,
                        descriptor_hint,
                        bundle);
                hala_simulate_blockdiag_runtime_free(payload);
                payload = NULL;
                if (probe_status != HALA_ERR_INVALID_ARG) {
                    return probe_status;
                }
                return HALA_ERR_INVALID_ARG;
            }
            hala_simulate_blockdiag_runtime_free(payload);
            payload = NULL;
        } else if (explicit_path &&
                   !hala_simulate_blockdiag_input_matches_descriptor_id(
                       descriptor,
                       asset_id_or_path)) {
            return read_status;
        } else if (descriptor == NULL && json_name) {
            return read_status;
        }
    }

    hala_simulate_blockdiag_runtime_free(payload);

    if (descriptor == NULL || descriptor->template_id == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_simulate_blockdiag_load_builtin_sample_bundle(descriptor, bundle);
}

static hala_status_t hala_simulate_blockdiag_load_restored_bundle(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_bundle_t* out_bundle)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_acceptance_report_t report;

    HALA_CHECK_PTR(asset_id_or_path);
    HALA_CHECK_PTR(out_bundle);

    memset(&report, 0, sizeof(report));
    hala_simulate_blockdiag_bundle_init(out_bundle);
    status = hala_simulate_blockdiag_load_frozen_asset_bundle(asset_id_or_path, out_bundle);
    if (status == HALA_OK) {
        status = hala_simulate_blockdiag_bundle_validate(out_bundle, &report);
    }
    if (status == HALA_OK && report.accepted == 0u) {
        status = HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }
    if (status != HALA_OK) {
        hala_simulate_blockdiag_bundle_destroy(out_bundle);
        hala_simulate_blockdiag_bundle_init(out_bundle);
    }

    return status;
}

static hala_status_t hala_simulate_blockdiag_formal_object_kind_from_text(
    const char* object_id,
    hala_simulate_blockdiag_formal_object_kind_t* out_kind)
{
    HALA_CHECK_PTR(object_id);
    HALA_CHECK_PTR(out_kind);

    *out_kind = HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_NONE;
    if (strcmp(object_id, "block_diagram_object") == 0) {
        *out_kind = HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_BLOCK_DIAGRAM_OBJECT;
        return HALA_OK;
    }
    if (strcmp(object_id, "connection_topology_table") == 0) {
        *out_kind = HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_CONNECTION_TOPOLOGY_TABLE;
        return HALA_OK;
    }
    if (strcmp(object_id, "layout_record") == 0) {
        *out_kind = HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_LAYOUT_RECORD;
        return HALA_OK;
    }
    if (strcmp(object_id, "semantic_card") == 0) {
        *out_kind = HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_SEMANTIC_CARD;
        return HALA_OK;
    }

    return HALA_ERR_INVALID_ARG;
}

static void hala_simulate_blockdiag_bundle_detach_object(
    hala_simulate_blockdiag_bundle_t* bundle,
    hala_simulate_blockdiag_object_t* out_object)
{
    if (bundle == NULL || out_object == NULL) {
        return;
    }
    *out_object = bundle->object;
    memset(&bundle->object, 0, sizeof(bundle->object));
}

static void hala_simulate_blockdiag_bundle_detach_topology(
    hala_simulate_blockdiag_bundle_t* bundle,
    hala_simulate_blockdiag_topology_table_t* out_topology)
{
    if (bundle == NULL || out_topology == NULL) {
        return;
    }
    *out_topology = bundle->topology;
    memset(&bundle->topology, 0, sizeof(bundle->topology));
}

static void hala_simulate_blockdiag_bundle_detach_layout(
    hala_simulate_blockdiag_bundle_t* bundle,
    hala_simulate_blockdiag_layout_record_t* out_layout)
{
    if (bundle == NULL || out_layout == NULL) {
        return;
    }
    *out_layout = bundle->layout;
    memset(&bundle->layout, 0, sizeof(bundle->layout));
}

static void hala_simulate_blockdiag_bundle_detach_semantic_card(
    hala_simulate_blockdiag_bundle_t* bundle,
    hala_simulate_blockdiag_semantic_card_t* out_card)
{
    if (bundle == NULL || out_card == NULL) {
        return;
    }
    *out_card = bundle->semantic_card;
    memset(&bundle->semantic_card, 0, sizeof(bundle->semantic_card));
}

static int hala_simulate_blockdiag_semantic_matches_object(
    const hala_simulate_blockdiag_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_package(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_bundle_t* out_bundle)
{
    return hala_simulate_blockdiag_load_restored_bundle(asset_id_or_path, out_bundle);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_block_diagram(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_bundle_t* out_bundle)
{
    return hala_simulate_blockdiag_load_restored_bundle(asset_id_or_path, out_bundle);
}

HALA_EXPORT void hala_simulate_blockdiag_formal_object_payload_init(
    hala_simulate_blockdiag_formal_object_payload_t* formal_object)
{
    if (formal_object == NULL) {
        return;
    }

    memset(formal_object, 0, sizeof(*formal_object));
    formal_object->kind = HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_NONE;
}

HALA_EXPORT void hala_simulate_blockdiag_formal_object_payload_destroy(
    hala_simulate_blockdiag_formal_object_payload_t* formal_object)
{
    if (formal_object == NULL) {
        return;
    }

    switch (formal_object->kind) {
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_BLOCK_DIAGRAM_OBJECT:
        hala_simulate_blockdiag_object_destroy(&formal_object->value.block_diagram_object);
        break;
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_CONNECTION_TOPOLOGY_TABLE:
        hala_simulate_blockdiag_topology_destroy(
            &formal_object->value.connection_topology_table);
        break;
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_LAYOUT_RECORD:
        hala_simulate_blockdiag_layout_destroy(&formal_object->value.layout_record);
        break;
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_SEMANTIC_CARD:
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_NONE:
    default:
        break;
    }

    memset(formal_object, 0, sizeof(*formal_object));
    formal_object->kind = HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_NONE;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_formal_object(
    const char* object_id,
    const char* asset_id_or_path,
    hala_simulate_blockdiag_formal_object_payload_t* out_formal_object)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_formal_object_kind_t kind =
        HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_NONE;

    HALA_CHECK_PTR(object_id);
    HALA_CHECK_PTR(asset_id_or_path);
    HALA_CHECK_PTR(out_formal_object);

    memset(&bundle, 0, sizeof(bundle));
    hala_simulate_blockdiag_formal_object_payload_init(out_formal_object);
    status = hala_simulate_blockdiag_formal_object_kind_from_text(object_id, &kind);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_simulate_blockdiag_load_restored_bundle(asset_id_or_path, &bundle);
    if (status != HALA_OK) {
        goto cleanup;
    }

    switch (kind) {
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_BLOCK_DIAGRAM_OBJECT:
        status = hala_simulate_blockdiag_object_validate(&bundle.object);
        if (status == HALA_OK) {
            hala_simulate_blockdiag_bundle_detach_object(
                &bundle,
                &out_formal_object->value.block_diagram_object);
        }
        break;
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_CONNECTION_TOPOLOGY_TABLE:
        status = hala_simulate_blockdiag_topology_validate(&bundle.object, &bundle.topology);
        if (status == HALA_OK) {
            hala_simulate_blockdiag_bundle_detach_topology(
                &bundle,
                &out_formal_object->value.connection_topology_table);
        }
        break;
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_LAYOUT_RECORD:
        status = hala_simulate_blockdiag_layout_validate(&bundle.object, &bundle.layout);
        if (status == HALA_OK) {
            hala_simulate_blockdiag_bundle_detach_layout(
                &bundle,
                &out_formal_object->value.layout_record);
        }
        break;
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_SEMANTIC_CARD:
        status = hala_simulate_blockdiag_semantic_card_validate(&bundle.semantic_card);
        if (status == HALA_OK && !hala_simulate_blockdiag_semantic_matches_object(&bundle)) {
            status = HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
        }
        if (status == HALA_OK) {
            hala_simulate_blockdiag_bundle_detach_semantic_card(
                &bundle,
                &out_formal_object->value.semantic_card);
        }
        break;
    case HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_NONE:
    default:
        status = HALA_ERR_INVALID_ARG;
        break;
    }

    if (status == HALA_OK) {
        out_formal_object->kind = kind;
    } else {
        hala_simulate_blockdiag_formal_object_payload_destroy(out_formal_object);
    }

cleanup:
    hala_simulate_blockdiag_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_block_diagram_object(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_object_t* out_object)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_bundle_t bundle;

    HALA_CHECK_PTR(asset_id_or_path);
    HALA_CHECK_PTR(out_object);

    memset(out_object, 0, sizeof(*out_object));
    memset(&bundle, 0, sizeof(bundle));

    status = hala_simulate_blockdiag_load_frozen_asset_bundle(asset_id_or_path, &bundle);
    if (status == HALA_OK) {
        status = hala_simulate_blockdiag_object_validate(&bundle.object);
    }
    if (status == HALA_OK) {
        hala_simulate_blockdiag_bundle_detach_object(&bundle, out_object);
    }

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_connection_topology_table(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_topology_table_t* out_topology)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_bundle_t bundle;

    HALA_CHECK_PTR(asset_id_or_path);
    HALA_CHECK_PTR(out_topology);

    memset(out_topology, 0, sizeof(*out_topology));
    memset(&bundle, 0, sizeof(bundle));

    status = hala_simulate_blockdiag_load_frozen_asset_bundle(asset_id_or_path, &bundle);
    if (status == HALA_OK) {
        status = hala_simulate_blockdiag_topology_validate(&bundle.object, &bundle.topology);
    }
    if (status == HALA_OK) {
        hala_simulate_blockdiag_bundle_detach_topology(&bundle, out_topology);
    }

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_layout_record(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_layout_record_t* out_layout)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_bundle_t bundle;

    HALA_CHECK_PTR(asset_id_or_path);
    HALA_CHECK_PTR(out_layout);

    memset(out_layout, 0, sizeof(*out_layout));
    memset(&bundle, 0, sizeof(bundle));

    status = hala_simulate_blockdiag_load_frozen_asset_bundle(asset_id_or_path, &bundle);
    if (status == HALA_OK) {
        status = hala_simulate_blockdiag_layout_validate(&bundle.object, &bundle.layout);
    }
    if (status == HALA_OK) {
        hala_simulate_blockdiag_bundle_detach_layout(&bundle, out_layout);
    }

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_semantic_card(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_semantic_card_t* out_card)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_bundle_t bundle;

    HALA_CHECK_PTR(asset_id_or_path);
    HALA_CHECK_PTR(out_card);

    memset(out_card, 0, sizeof(*out_card));
    memset(&bundle, 0, sizeof(bundle));

    status = hala_simulate_blockdiag_load_frozen_asset_bundle(asset_id_or_path, &bundle);
    if (status == HALA_OK) {
        status = hala_simulate_blockdiag_semantic_card_validate(&bundle.semantic_card);
    }
    if (status == HALA_OK && !hala_simulate_blockdiag_semantic_matches_object(&bundle)) {
        status = HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }
    if (status == HALA_OK) {
        hala_simulate_blockdiag_bundle_detach_semantic_card(&bundle, out_card);
    }

    hala_simulate_blockdiag_bundle_destroy(&bundle);
    return status;
}

static hala_status_t hala_simulate_blockdiag_export_bundle_json(
    const char* sample_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_bundle_t bundle;
    hala_simulate_blockdiag_json_writer_t writer;

    HALA_CHECK_PTR(sample_id);
    if (buffer == NULL && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(&bundle, 0, sizeof(bundle));
    status = hala_simulate_blockdiag_build_sample_by_id(sample_id, &bundle);
    if (status != HALA_OK) {
        return status;
    }

    hala_simulate_blockdiag_json_writer_init(&writer, NULL, 0u);
    hala_simulate_blockdiag_json_append_bundle(&writer, &bundle);
    status = hala_simulate_blockdiag_json_writer_finish(&writer, required_size);
    if (status != HALA_OK) {
        hala_simulate_blockdiag_bundle_destroy(&bundle);
        return status;
    }
    if (buffer == NULL || buffer_size == 0u) {
        hala_simulate_blockdiag_bundle_destroy(&bundle);
        return HALA_OK;
    }

    hala_simulate_blockdiag_json_writer_init(&writer, buffer, buffer_size);
    hala_simulate_blockdiag_json_append_bundle(&writer, &bundle);
    status = hala_simulate_blockdiag_json_writer_finish(&writer, NULL);
    hala_simulate_blockdiag_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_object_init(
    hala_simulate_blockdiag_object_t* object,
    hala_pool_t* pool,
    const char* object_id,
    const char* display_name,
    uint32_t block_capacity)
{
    HALA_CHECK_PTR(object);
    memset(object, 0, sizeof(*object));
    object->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    object->pool = pool;
    object->block_capacity = block_capacity;
    hala_simulate_blockdiag_copy_text(object->object_id, sizeof(object->object_id), object_id);
    hala_simulate_blockdiag_copy_text(object->display_name, sizeof(object->display_name), display_name);
    hala_simulate_blockdiag_copy_text(object->schema_version, sizeof(object->schema_version), "hala.simulate.blockdiagram.object.v1");
    hala_simulate_blockdiag_copy_text(object->stage_name, sizeof(object->stage_name), "foundation_freeze");
    hala_simulate_blockdiag_copy_text(object->workspace_entry, sizeof(object->workspace_entry), "hala.workspace.blockdiagram");
    hala_simulate_blockdiag_copy_text(object->scheduler_entry, sizeof(object->scheduler_entry), "hala.scheduler.blockdiagram");
    hala_simulate_blockdiag_copy_text(object->project_entry, sizeof(object->project_entry), "hala.project.blockdiagram");
    hala_simulate_blockdiag_copy_text(object->result_package, sizeof(object->result_package), "model_and_simulation_result_object_package");
    hala_simulate_blockdiag_copy_text(object->cache_package, sizeof(object->cache_package), "component_and_solver_cache_package");
    hala_simulate_blockdiag_copy_text(object->regression_package, sizeof(object->regression_package), "industry_model_and_regression_sample_package");
    object->revision = 1u;
    if (block_capacity > 0u) {
        object->blocks = (hala_simulate_blockdiag_block_record_t*)hala_simulate_blockdiag_alloc_block(
            pool, block_capacity, sizeof(*object->blocks));
        HALA_CHECK_ALLOC(object->blocks);
    }
    object->warnings = hala_simulate_blockdiag_runtime_warning_set_create();
    hala_simulate_blockdiag_runtime_diagnostic_snapshot_capture(&object->diagnostic_snapshot);
    return HALA_OK;
}

HALA_EXPORT void hala_simulate_blockdiag_object_destroy(
    hala_simulate_blockdiag_object_t* object)
{
    if (object == NULL) {
        return;
    }
    if (object->warnings != NULL) {
        hala_simulate_blockdiag_runtime_warning_set_destroy(object->warnings);
        object->warnings = NULL;
    }
    hala_simulate_blockdiag_free_block(object->pool, object->blocks);
    memset(object, 0, sizeof(*object));
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_object_add_block(
    hala_simulate_blockdiag_object_t* object,
    const char* block_id,
    const char* display_name,
    const char* kind,
    uint32_t input_count,
    uint32_t output_count,
    uint32_t direct_feedthrough,
    hala_simulate_blockdiag_boundary_role_t boundary_role,
    uint32_t* out_block_index)
{
    hala_simulate_blockdiag_block_record_t* block = NULL;
    HALA_CHECK_PTR(object);
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(block_id));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(kind));
    HALA_CHECK_ARG(object->block_count < object->block_capacity);
    HALA_CHECK_ARG(hala_simulate_blockdiag_object_find_block(object, block_id) < 0);

    block = &object->blocks[object->block_count];
    memset(block, 0, sizeof(*block));
    hala_simulate_blockdiag_copy_text(block->block_id, sizeof(block->block_id), block_id);
    hala_simulate_blockdiag_copy_text(
        block->display_name,
        sizeof(block->display_name),
        display_name != NULL ? display_name : block_id);
    hala_simulate_blockdiag_copy_text(block->kind, sizeof(block->kind), kind);
    hala_simulate_blockdiag_copy_text(
        block->parameter_schema_version,
        sizeof(block->parameter_schema_version),
        "hala.simulate.blockdiagram.parameters.v1");
    block->input_count = input_count;
    block->output_count = output_count;
    block->direct_feedthrough = direct_feedthrough ? 1u : 0u;
    block->boundary_role = boundary_role;
    hala_simulate_blockdiag_init_dense_view(
        &block->parameter_view,
        block->parameter_values,
        HALA_SIMULATE_BLOCKDIAG_PARAMETER_MAX);

    if (out_block_index != NULL) {
        *out_block_index = object->block_count;
    }
    ++object->block_count;
    hala_simulate_blockdiag_runtime_diagnostic_snapshot_capture(&object->diagnostic_snapshot);
    return HALA_OK;
}

HALA_EXPORT int32_t hala_simulate_blockdiag_object_find_block(
    const hala_simulate_blockdiag_object_t* object,
    const char* block_id)
{
    uint32_t i = 0u;
    if (object == NULL || block_id == NULL) {
        return -1;
    }
    for (i = 0u; i < object->block_count; ++i) {
        if (strcmp(object->blocks[i].block_id, block_id) == 0) {
            return (int32_t)i;
        }
    }
    return -1;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_block_set_parameter(
    hala_simulate_blockdiag_object_t* object,
    uint32_t block_index,
    const char* key,
    double value,
    const char* unit)
{
    hala_simulate_blockdiag_block_record_t* block = NULL;
    int slot = -1;
    HALA_CHECK_PTR(object);
    HALA_CHECK_ARG(block_index < object->block_count);
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(key));
    HALA_CHECK_ARG(isfinite(value));

    block = &object->blocks[block_index];
    slot = hala_simulate_blockdiag_find_parameter(block, key);
    if (slot < 0) {
        HALA_CHECK_ARG(block->parameter_count < HALA_SIMULATE_BLOCKDIAG_PARAMETER_MAX);
        slot = (int)block->parameter_count++;
    }
    hala_simulate_blockdiag_copy_text(
        block->parameter_keys[slot],
        HALA_SIMULATE_BLOCKDIAG_TEXT_MAX,
        key);
    hala_simulate_blockdiag_copy_text(
        block->parameter_units[slot],
        HALA_SIMULATE_BLOCKDIAG_TEXT_MAX,
        unit);
    block->parameter_values[slot] = value;
    hala_simulate_blockdiag_init_dense_view(
        &block->parameter_view,
        block->parameter_values,
        (int64_t)block->parameter_count);
    hala_simulate_blockdiag_runtime_diagnostic_snapshot_capture(&object->diagnostic_snapshot);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_object_validate(
    const hala_simulate_blockdiag_object_t* object)
{
    uint32_t i = 0u;
    HALA_CHECK_PTR(object);
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->object_id));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->display_name));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->schema_version));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->stage_name));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->workspace_entry));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->scheduler_entry));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->project_entry));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->result_package));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->cache_package));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(object->regression_package));
    HALA_CHECK_ARG(object->block_count > 0u);
    HALA_CHECK_ARG(object->freeze_contract_failure_count <= HALA_SIMULATE_BLOCKDIAG_NOTE_MAX);
    for (i = 0u; i < object->block_count; ++i) {
        const hala_simulate_blockdiag_block_record_t* block = &object->blocks[i];
        uint32_t param = 0u;
        HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(block->block_id));
        HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(block->kind));
        HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(block->parameter_schema_version));
        HALA_CHECK_ARG(block->parameter_count <= HALA_SIMULATE_BLOCKDIAG_PARAMETER_MAX);
        HALA_CHECK_ARG(block->input_count + block->output_count > 0u);
        for (param = 0u; param < block->parameter_count; ++param) {
            HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(block->parameter_keys[param]));
            HALA_CHECK_ARG(isfinite(block->parameter_values[param]));
        }
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_topology_init(
    hala_simulate_blockdiag_topology_table_t* topology,
    hala_pool_t* pool,
    const char* topology_id,
    uint32_t block_count,
    uint32_t connection_capacity)
{
    HALA_CHECK_PTR(topology);
    memset(topology, 0, sizeof(*topology));
    topology->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    topology->pool = pool;
    topology->block_count = block_count;
    topology->connection_capacity = connection_capacity;
    hala_simulate_blockdiag_copy_text(topology->topology_id, sizeof(topology->topology_id), topology_id);
    if (connection_capacity > 0u) {
        topology->connections = (hala_simulate_blockdiag_connection_record_t*)hala_simulate_blockdiag_alloc_block(
            pool, connection_capacity, sizeof(*topology->connections));
        HALA_CHECK_ALLOC(topology->connections);
    }
    hala_simulate_blockdiag_runtime_diagnostic_snapshot_capture(&topology->diagnostic_snapshot);
    return HALA_OK;
}

HALA_EXPORT void hala_simulate_blockdiag_topology_destroy(
    hala_simulate_blockdiag_topology_table_t* topology)
{
    if (topology == NULL) {
        return;
    }
    hala_simulate_blockdiag_free_block(topology->pool, topology->connections);
    hala_simulate_blockdiag_free_block(topology->pool, topology->indegree);
    hala_simulate_blockdiag_free_block(topology->pool, topology->outdegree);
    hala_simulate_blockdiag_free_block(topology->pool, topology->row_ptrs);
    hala_simulate_blockdiag_free_block(topology->pool, topology->col_indices);
    hala_simulate_blockdiag_free_block(topology->pool, topology->weights);
    memset(topology, 0, sizeof(*topology));
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_topology_add_connection(
    hala_simulate_blockdiag_topology_table_t* topology,
    const char* connection_id,
    uint32_t source_block_index,
    uint32_t source_port_index,
    uint32_t target_block_index,
    uint32_t target_port_index,
    double gain,
    double delay_s)
{
    hala_simulate_blockdiag_connection_record_t* connection = NULL;
    HALA_CHECK_PTR(topology);
    HALA_CHECK_ARG(topology->connection_count < topology->connection_capacity);
    HALA_CHECK_ARG(isfinite(gain));
    HALA_CHECK_ARG(isfinite(delay_s));
    HALA_CHECK_ARG(delay_s >= 0.0);

    connection = &topology->connections[topology->connection_count];
    memset(connection, 0, sizeof(*connection));
    if (hala_simulate_blockdiag_text_empty(connection_id)) {
        (void)snprintf(
            connection->connection_id,
            sizeof(connection->connection_id),
            "edge_%u",
            topology->connection_count);
    } else {
        hala_simulate_blockdiag_copy_text(
            connection->connection_id,
            sizeof(connection->connection_id),
            connection_id);
    }
    connection->source_block_index = source_block_index;
    connection->source_port_index = source_port_index;
    connection->target_block_index = target_block_index;
    connection->target_port_index = target_port_index;
    connection->gain = gain;
    connection->delay_s = delay_s;
    if (delay_s > 0.0) {
        ++topology->delayed_edge_count;
    }
    ++topology->connection_count;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_topology_finalize(
    const hala_simulate_blockdiag_object_t* object,
    hala_simulate_blockdiag_topology_table_t* topology)
{
    uint32_t i = 0u;
    uint32_t row = 0u;
    int64_t* cursor = NULL;
    int sorted = 1;
    HALA_CHECK_PTR(object);
    HALA_CHECK_PTR(topology);
    HALA_CHECK(hala_simulate_blockdiag_object_validate(object));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(topology->topology_id));
    HALA_CHECK_ARG(topology->block_count == object->block_count);
    HALA_CHECK_ARG(topology->connection_count <= topology->connection_capacity);

    hala_simulate_blockdiag_free_block(topology->pool, topology->indegree);
    hala_simulate_blockdiag_free_block(topology->pool, topology->outdegree);
    hala_simulate_blockdiag_free_block(topology->pool, topology->row_ptrs);
    hala_simulate_blockdiag_free_block(topology->pool, topology->col_indices);
    hala_simulate_blockdiag_free_block(topology->pool, topology->weights);
    topology->indegree = NULL;
    topology->outdegree = NULL;
    topology->row_ptrs = NULL;
    topology->col_indices = NULL;
    topology->weights = NULL;
    memset(&topology->adjacency_desc, 0, sizeof(topology->adjacency_desc));

    topology->indegree = (uint32_t*)hala_simulate_blockdiag_alloc_block(
        topology->pool, topology->block_count, sizeof(*topology->indegree));
    HALA_CHECK_ALLOC(topology->indegree);
    topology->outdegree = (uint32_t*)hala_simulate_blockdiag_alloc_block(
        topology->pool, topology->block_count, sizeof(*topology->outdegree));
    HALA_CHECK_ALLOC(topology->outdegree);
    topology->row_ptrs = (int64_t*)hala_simulate_blockdiag_alloc_block(
        topology->pool, (size_t)topology->block_count + 1u, sizeof(*topology->row_ptrs));
    HALA_CHECK_ALLOC(topology->row_ptrs);
    if (topology->connection_count > 0u) {
        topology->col_indices = (int64_t*)hala_simulate_blockdiag_alloc_block(
            topology->pool, topology->connection_count, sizeof(*topology->col_indices));
        HALA_CHECK_ALLOC(topology->col_indices);
        topology->weights = (double*)hala_simulate_blockdiag_alloc_block(
            topology->pool, topology->connection_count, sizeof(*topology->weights));
        HALA_CHECK_ALLOC(topology->weights);
    }

    for (i = 0u; i < topology->connection_count; ++i) {
        const hala_simulate_blockdiag_connection_record_t* connection = &topology->connections[i];
        HALA_CHECK_ARG(connection->source_block_index < object->block_count);
        HALA_CHECK_ARG(connection->target_block_index < object->block_count);
        HALA_CHECK_ARG(connection->source_port_index < object->blocks[connection->source_block_index].output_count);
        HALA_CHECK_ARG(connection->target_port_index < object->blocks[connection->target_block_index].input_count);
        HALA_CHECK_ARG(isfinite(connection->gain));
        HALA_CHECK_ARG(isfinite(connection->delay_s));
        topology->outdegree[connection->source_block_index] += 1u;
        topology->indegree[connection->target_block_index] += 1u;
    }

    topology->row_ptrs[0] = 0;
    for (i = 0u; i < topology->block_count; ++i) {
        topology->row_ptrs[i + 1u] = topology->row_ptrs[i] + (int64_t)topology->outdegree[i];
    }

    if (topology->connection_count > 0u) {
        cursor = (int64_t*)hala_simulate_blockdiag_runtime_calloc(
            topology->block_count,
            sizeof(*cursor));
        HALA_CHECK_ALLOC(cursor);
        for (i = 0u; i < topology->block_count; ++i) {
            cursor[i] = topology->row_ptrs[i];
        }
        for (i = 0u; i < topology->connection_count; ++i) {
            const hala_simulate_blockdiag_connection_record_t* connection = &topology->connections[i];
            int64_t slot = cursor[connection->source_block_index]++;
            topology->col_indices[slot] = (int64_t)connection->target_block_index;
            topology->weights[slot] = connection->gain;
        }
        hala_simulate_blockdiag_runtime_free(cursor);
    }

    topology->adjacency_desc.nrows = (int64_t)topology->block_count;
    topology->adjacency_desc.ncols = (int64_t)topology->block_count;
    topology->adjacency_desc.nnz = (int64_t)topology->connection_count;
    topology->adjacency_desc.format = HALA_SPARSE_CSR;
    topology->adjacency_desc.scalar_type = HALA_SCALAR_F64;
    topology->adjacency_desc.elem_size = (uint32_t)sizeof(double);
    topology->adjacency_desc.index_type = HALA_SCALAR_IDX64;
    topology->adjacency_desc.index_size = (uint32_t)sizeof(int64_t);
    topology->adjacency_desc.values = topology->weights;
    topology->adjacency_desc.idx.csr.row_ptrs = topology->row_ptrs;
    topology->adjacency_desc.idx.csr.col_indices = topology->col_indices;
    topology->adjacency_desc.device_kind = HALA_DEVICE_CPU;
    topology->adjacency_desc.device_id = -1;
    for (row = 0u; row < topology->block_count; ++row) {
        int64_t slot = 0;
        int64_t row_begin = topology->row_ptrs[row];
        int64_t row_end = topology->row_ptrs[row + 1u];
        for (slot = row_begin + 1; slot < row_end; ++slot) {
            if (topology->col_indices[slot - 1] > topology->col_indices[slot]) {
                sorted = 0;
                break;
            }
        }
        if (!sorted) {
            break;
        }
    }
    topology->adjacency_desc.flags = sorted ? HALA_SFLAG_SORTED : 0u;
    hala_simulate_blockdiag_runtime_diagnostic_snapshot_capture(&topology->diagnostic_snapshot);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_topology_validate(
    const hala_simulate_blockdiag_object_t* object,
    const hala_simulate_blockdiag_topology_table_t* topology)
{
    hala_status_t status = HALA_OK;
    uint32_t i = 0u;
    uint32_t delayed_edge_count = 0u;
    uint32_t* expected_indegree = NULL;
    uint32_t* expected_outdegree = NULL;
    int64_t* expected_row_ptrs = NULL;
    int64_t* cursor = NULL;
    int rows_sorted = 1;

    HALA_CHECK_PTR_GOTO(object, cleanup);
    HALA_CHECK_PTR_GOTO(topology, cleanup);
    HALA_CHECK_GOTO(hala_simulate_blockdiag_object_validate(object), cleanup);
    HALA_CHECK_ARG_GOTO(topology->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1, cleanup);
    HALA_CHECK_ARG_GOTO(!hala_simulate_blockdiag_text_empty(topology->topology_id), cleanup);
    HALA_CHECK_ARG_GOTO(topology->block_count == object->block_count, cleanup);
    HALA_CHECK_ARG_GOTO(topology->connection_count <= topology->connection_capacity, cleanup);
    HALA_CHECK_ARG_GOTO(
        topology->connection_capacity == 0u || topology->connections != NULL,
        cleanup);
    HALA_CHECK_ARG_GOTO(topology->indegree != NULL, cleanup);
    HALA_CHECK_ARG_GOTO(topology->outdegree != NULL, cleanup);
    HALA_CHECK_ARG_GOTO(topology->row_ptrs != NULL, cleanup);
    HALA_CHECK_ARG_GOTO(
        topology->connection_count == 0u ||
            (topology->col_indices != NULL && topology->weights != NULL),
        cleanup);
    HALA_CHECK_ARG_GOTO(
        topology->adjacency_desc.nrows == (int64_t)topology->block_count,
        cleanup);
    HALA_CHECK_ARG_GOTO(
        topology->adjacency_desc.ncols == (int64_t)topology->block_count,
        cleanup);
    HALA_CHECK_ARG_GOTO(
        topology->adjacency_desc.nnz == (int64_t)topology->connection_count,
        cleanup);
    HALA_CHECK_ARG_GOTO(topology->adjacency_desc.format == HALA_SPARSE_CSR, cleanup);
    HALA_CHECK_ARG_GOTO(topology->adjacency_desc.scalar_type == HALA_SCALAR_F64, cleanup);
    HALA_CHECK_ARG_GOTO(topology->adjacency_desc.elem_size == (uint32_t)sizeof(double), cleanup);
    HALA_CHECK_ARG_GOTO(topology->adjacency_desc.index_type == HALA_SCALAR_IDX64, cleanup);
    HALA_CHECK_ARG_GOTO(topology->adjacency_desc.index_size == (uint32_t)sizeof(int64_t), cleanup);
    HALA_CHECK_ARG_GOTO(topology->adjacency_desc.values == topology->weights, cleanup);
    HALA_CHECK_ARG_GOTO(
        topology->adjacency_desc.idx.csr.row_ptrs == topology->row_ptrs,
        cleanup);
    HALA_CHECK_ARG_GOTO(
        topology->adjacency_desc.idx.csr.col_indices == topology->col_indices,
        cleanup);
    HALA_CHECK_ARG_GOTO(topology->adjacency_desc.device_kind == HALA_DEVICE_CPU, cleanup);
    HALA_CHECK_ARG_GOTO(topology->adjacency_desc.device_id == -1, cleanup);

    expected_indegree = (uint32_t*)hala_simulate_blockdiag_runtime_calloc(
        topology->block_count,
        sizeof(*expected_indegree));
    HALA_CHECK_ALLOC_GOTO(expected_indegree, cleanup);
    expected_outdegree = (uint32_t*)hala_simulate_blockdiag_runtime_calloc(
        topology->block_count,
        sizeof(*expected_outdegree));
    HALA_CHECK_ALLOC_GOTO(expected_outdegree, cleanup);
    expected_row_ptrs = (int64_t*)hala_simulate_blockdiag_runtime_calloc(
        (size_t)topology->block_count + 1u,
        sizeof(*expected_row_ptrs));
    HALA_CHECK_ALLOC_GOTO(expected_row_ptrs, cleanup);
    if (topology->connection_count > 0u) {
        cursor = (int64_t*)hala_simulate_blockdiag_runtime_calloc(
            topology->block_count,
            sizeof(*cursor));
        HALA_CHECK_ALLOC_GOTO(cursor, cleanup);
    }

    for (i = 0u; i < topology->connection_count; ++i) {
        const hala_simulate_blockdiag_connection_record_t* connection = &topology->connections[i];
        HALA_CHECK_ARG_GOTO(
            !hala_simulate_blockdiag_text_empty(connection->connection_id),
            cleanup);
        HALA_CHECK_ARG_GOTO(connection->source_block_index < object->block_count, cleanup);
        HALA_CHECK_ARG_GOTO(connection->target_block_index < object->block_count, cleanup);
        HALA_CHECK_ARG_GOTO(
            connection->source_port_index <
                object->blocks[connection->source_block_index].output_count,
            cleanup);
        HALA_CHECK_ARG_GOTO(
            connection->target_port_index <
                object->blocks[connection->target_block_index].input_count,
            cleanup);
        HALA_CHECK_ARG_GOTO(isfinite(connection->gain), cleanup);
        HALA_CHECK_ARG_GOTO(isfinite(connection->delay_s), cleanup);
        HALA_CHECK_ARG_GOTO(connection->delay_s >= 0.0, cleanup);
        expected_outdegree[connection->source_block_index] += 1u;
        expected_indegree[connection->target_block_index] += 1u;
        if (connection->delay_s > 0.0) {
            ++delayed_edge_count;
        }
    }

    HALA_CHECK_ARG_GOTO(topology->delayed_edge_count == delayed_edge_count, cleanup);
    HALA_CHECK_ARG_GOTO(topology->row_ptrs[0] == 0, cleanup);
    expected_row_ptrs[0] = 0;
    for (i = 0u; i < topology->block_count; ++i) {
        expected_row_ptrs[i + 1u] = expected_row_ptrs[i] + (int64_t)expected_outdegree[i];
        HALA_CHECK_ARG_GOTO(topology->indegree[i] == expected_indegree[i], cleanup);
        HALA_CHECK_ARG_GOTO(topology->outdegree[i] == expected_outdegree[i], cleanup);
        HALA_CHECK_ARG_GOTO(topology->row_ptrs[i] == expected_row_ptrs[i], cleanup);
    }
    HALA_CHECK_ARG_GOTO(
        topology->row_ptrs[topology->block_count] == expected_row_ptrs[topology->block_count],
        cleanup);

    if (topology->connection_count > 0u) {
        for (i = 0u; i < topology->block_count; ++i) {
            cursor[i] = expected_row_ptrs[i];
        }
        for (i = 0u; i < topology->connection_count; ++i) {
            const hala_simulate_blockdiag_connection_record_t* connection = &topology->connections[i];
            int64_t slot = cursor[connection->source_block_index]++;
            HALA_CHECK_ARG_GOTO(slot >= 0 && slot < (int64_t)topology->connection_count, cleanup);
            HALA_CHECK_ARG_GOTO(
                topology->col_indices[slot] == (int64_t)connection->target_block_index,
                cleanup);
            HALA_CHECK_ARG_GOTO(topology->weights[slot] == connection->gain, cleanup);
        }
    }

    for (i = 0u; i < topology->block_count; ++i) {
        int64_t slot = 0;
        int64_t row_begin = topology->row_ptrs[i];
        int64_t row_end = topology->row_ptrs[i + 1u];
        for (slot = row_begin + 1; slot < row_end; ++slot) {
            if (topology->col_indices[slot - 1] > topology->col_indices[slot]) {
                rows_sorted = 0;
                break;
            }
        }
        if (!rows_sorted) {
            break;
        }
    }
    HALA_CHECK_ARG_GOTO(
        ((topology->adjacency_desc.flags & HALA_SFLAG_SORTED) != 0u) == rows_sorted,
        cleanup);

cleanup:
    hala_simulate_blockdiag_runtime_free(expected_indegree);
    hala_simulate_blockdiag_runtime_free(expected_outdegree);
    hala_simulate_blockdiag_runtime_free(expected_row_ptrs);
    hala_simulate_blockdiag_runtime_free(cursor);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_layout_init(
    hala_simulate_blockdiag_layout_record_t* layout,
    hala_pool_t* pool,
    const char* layout_id,
    const char* canvas_name,
    double viewport_width,
    double viewport_height,
    uint32_t node_capacity,
    uint32_t wire_capacity)
{
    HALA_CHECK_PTR(layout);
    HALA_CHECK_ARG(viewport_width > 0.0);
    HALA_CHECK_ARG(viewport_height > 0.0);
    memset(layout, 0, sizeof(*layout));
    layout->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    layout->pool = pool;
    hala_simulate_blockdiag_copy_text(layout->layout_id, sizeof(layout->layout_id), layout_id);
    hala_simulate_blockdiag_copy_text(layout->canvas_name, sizeof(layout->canvas_name), canvas_name);
    layout->viewport_width = viewport_width;
    layout->viewport_height = viewport_height;
    layout->viewport_zoom = 1.0;
    layout->center_x = viewport_width * 0.5;
    layout->center_y = viewport_height * 0.5;
    layout->node_capacity = node_capacity;
    layout->wire_capacity = wire_capacity;
    if (node_capacity > 0u) {
        layout->nodes = (hala_simulate_blockdiag_layout_node_t*)hala_simulate_blockdiag_alloc_block(
            pool, node_capacity, sizeof(*layout->nodes));
        HALA_CHECK_ALLOC(layout->nodes);
    }
    if (wire_capacity > 0u) {
        layout->wires = (hala_simulate_blockdiag_layout_wire_t*)hala_simulate_blockdiag_alloc_block(
            pool, wire_capacity, sizeof(*layout->wires));
        HALA_CHECK_ALLOC(layout->wires);
    }
    return HALA_OK;
}

HALA_EXPORT void hala_simulate_blockdiag_layout_destroy(
    hala_simulate_blockdiag_layout_record_t* layout)
{
    if (layout == NULL) {
        return;
    }
    hala_simulate_blockdiag_free_block(layout->pool, layout->nodes);
    hala_simulate_blockdiag_free_block(layout->pool, layout->wires);
    memset(layout, 0, sizeof(*layout));
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_layout_add_node(
    hala_simulate_blockdiag_layout_record_t* layout,
    const char* block_id,
    double x,
    double y,
    double width,
    double height,
    uint32_t layer)
{
    hala_simulate_blockdiag_layout_node_t* node = NULL;
    HALA_CHECK_PTR(layout);
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(block_id));
    HALA_CHECK_ARG(layout->node_count < layout->node_capacity);
    HALA_CHECK_ARG(isfinite(x) && isfinite(y) && isfinite(width) && isfinite(height));
    HALA_CHECK_ARG(width > 0.0 && height > 0.0);

    node = &layout->nodes[layout->node_count++];
    hala_simulate_blockdiag_copy_text(node->block_id, sizeof(node->block_id), block_id);
    node->x = x;
    node->y = y;
    node->width = width;
    node->height = height;
    node->layer = layer;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_layout_add_wire(
    hala_simulate_blockdiag_layout_record_t* layout,
    const char* source_id,
    const char* target_id,
    double x0,
    double y0,
    double x1,
    double y1)
{
    hala_simulate_blockdiag_layout_wire_t* wire = NULL;
    HALA_CHECK_PTR(layout);
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(source_id));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(target_id));
    HALA_CHECK_ARG(layout->wire_count < layout->wire_capacity);
    HALA_CHECK_ARG(isfinite(x0) && isfinite(y0) && isfinite(x1) && isfinite(y1));

    wire = &layout->wires[layout->wire_count++];
    hala_simulate_blockdiag_copy_text(wire->source_id, sizeof(wire->source_id), source_id);
    hala_simulate_blockdiag_copy_text(wire->target_id, sizeof(wire->target_id), target_id);
    wire->x0 = x0;
    wire->y0 = y0;
    wire->x1 = x1;
    wire->y1 = y1;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_layout_validate(
    const hala_simulate_blockdiag_object_t* object,
    const hala_simulate_blockdiag_layout_record_t* layout)
{
    uint32_t i = 0u;
    uint32_t j = 0u;
    HALA_CHECK_PTR(object);
    HALA_CHECK_PTR(layout);
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(layout->layout_id));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(layout->canvas_name));
    HALA_CHECK_ARG(layout->viewport_width > 0.0 && layout->viewport_height > 0.0);
    HALA_CHECK_ARG(layout->node_count <= layout->node_capacity);
    HALA_CHECK_ARG(layout->wire_count <= layout->wire_capacity);
    HALA_CHECK(hala_simulate_blockdiag_object_validate(object));
    HALA_CHECK_ARG(layout->node_count == object->block_count);
    for (i = 0u; i < layout->node_count; ++i) {
        HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(layout->nodes[i].block_id));
        HALA_CHECK_ARG(hala_simulate_blockdiag_object_find_block(object, layout->nodes[i].block_id) >= 0);
        HALA_CHECK_ARG(isfinite(layout->nodes[i].x) && isfinite(layout->nodes[i].y));
        HALA_CHECK_ARG(layout->nodes[i].width > 0.0 && layout->nodes[i].height > 0.0);
        for (j = i + 1u; j < layout->node_count; ++j) {
            HALA_CHECK_ARG(strcmp(layout->nodes[i].block_id, layout->nodes[j].block_id) != 0);
        }
    }
    for (i = 0u; i < layout->wire_count; ++i) {
        HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(layout->wires[i].source_id));
        HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(layout->wires[i].target_id));
        HALA_CHECK_ARG(hala_simulate_blockdiag_object_find_block(object, layout->wires[i].source_id) >= 0);
        HALA_CHECK_ARG(hala_simulate_blockdiag_object_find_block(object, layout->wires[i].target_id) >= 0);
        HALA_CHECK_ARG(isfinite(layout->wires[i].x0) && isfinite(layout->wires[i].y0));
        HALA_CHECK_ARG(isfinite(layout->wires[i].x1) && isfinite(layout->wires[i].y1));
    }
    return HALA_OK;
}

HALA_EXPORT void hala_simulate_blockdiag_semantic_card_init(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* card_id,
    const char* title,
    const char* summary)
{
    if (card == NULL) {
        return;
    }
    memset(card, 0, sizeof(*card));
    card->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
    hala_simulate_blockdiag_copy_text(card->card_id, sizeof(card->card_id), card_id);
    hala_simulate_blockdiag_copy_text(card->title, sizeof(card->title), title);
    hala_simulate_blockdiag_copy_text(card->summary, sizeof(card->summary), summary);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_public_promise(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* text)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->public_promises,
        &card->public_promise_count,
        HALA_SIMULATE_BLOCKDIAG_PROMISE_MAX,
        text);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_internal_only(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* text)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->internal_only,
        &card->internal_only_count,
        HALA_SIMULATE_BLOCKDIAG_PROMISE_MAX,
        text);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_note(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* text)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_long_text_entry(
        card->notes,
        &card->note_count,
        HALA_SIMULATE_BLOCKDIAG_NOTE_MAX,
        text);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_workflow(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* workflow)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->workflows,
        &card->workflow_count,
        HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX,
        workflow);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_integration_target(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* target)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->integration_targets,
        &card->integration_target_count,
        HALA_SIMULATE_BLOCKDIAG_TARGET_MAX,
        target);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_asset_path(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* asset_path)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->asset_paths,
        &card->asset_path_count,
        HALA_SIMULATE_BLOCKDIAG_TARGET_MAX,
        asset_path);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_reference_profile(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* reference_profile)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->reference_profiles,
        &card->reference_count,
        HALA_SIMULATE_BLOCKDIAG_REFERENCE_MAX,
        reference_profile);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_promotion_step(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* promotion_step)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->promotion_steps,
        &card->promotion_step_count,
        HALA_SIMULATE_BLOCKDIAG_PROMOTION_MAX,
        promotion_step);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_solver_profile(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* solver_profile)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->solver_profiles,
        &card->solver_profile_count,
        HALA_SIMULATE_BLOCKDIAG_PROFILE_MAX,
        solver_profile);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_boundary_input(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* boundary_input)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->boundary_inputs,
        &card->boundary_input_count,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_PORT_MAX,
        boundary_input);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_boundary_output(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* boundary_output)
{
    HALA_CHECK_PTR(card);
    return hala_simulate_blockdiag_append_unique_text_entry(
        card->boundary_outputs,
        &card->boundary_output_count,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_PORT_MAX,
        boundary_output);
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_set_external_bridge_policy(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* scope,
    const char* replacement_plan,
    const char* exit_condition)
{
    HALA_CHECK_PTR(card);
    if (hala_simulate_blockdiag_text_empty(scope)) {
        card->external_bridge_scope[0] = '\0';
        card->replacement_plan[0] = '\0';
        card->exit_condition[0] = '\0';
        return HALA_OK;
    }
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(replacement_plan));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(exit_condition));
    hala_simulate_blockdiag_copy_text(
        card->external_bridge_scope,
        HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX,
        scope);
    hala_simulate_blockdiag_copy_text(
        card->replacement_plan,
        HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX,
        replacement_plan);
    hala_simulate_blockdiag_copy_text(
        card->exit_condition,
        HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX,
        exit_condition);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_validate(
    const hala_simulate_blockdiag_semantic_card_t* card)
{
    HALA_CHECK_PTR(card);
    HALA_CHECK_ARG(card->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(card->card_id));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(card->title));
    HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(card->summary));
    HALA_CHECK_ARG(card->public_promise_count > 0u);
    HALA_CHECK_ARG(card->internal_only_count > 0u);
    HALA_CHECK_ARG(card->public_promise_count <= HALA_SIMULATE_BLOCKDIAG_PROMISE_MAX);
    HALA_CHECK_ARG(card->internal_only_count <= HALA_SIMULATE_BLOCKDIAG_PROMISE_MAX);
    HALA_CHECK_ARG(card->note_count <= HALA_SIMULATE_BLOCKDIAG_NOTE_MAX);
    HALA_CHECK_ARG(card->workflow_count <= HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX);
    HALA_CHECK_ARG(card->integration_target_count <= HALA_SIMULATE_BLOCKDIAG_TARGET_MAX);
    HALA_CHECK_ARG(card->asset_path_count <= HALA_SIMULATE_BLOCKDIAG_TARGET_MAX);
    HALA_CHECK_ARG(card->reference_count <= HALA_SIMULATE_BLOCKDIAG_REFERENCE_MAX);
    HALA_CHECK_ARG(card->promotion_step_count <= HALA_SIMULATE_BLOCKDIAG_PROMOTION_MAX);
    HALA_CHECK_ARG(card->solver_profile_count <= HALA_SIMULATE_BLOCKDIAG_PROFILE_MAX);
    HALA_CHECK_ARG(card->boundary_input_count <= HALA_SIMULATE_BLOCKDIAG_BOUNDARY_PORT_MAX);
    HALA_CHECK_ARG(card->boundary_output_count <= HALA_SIMULATE_BLOCKDIAG_BOUNDARY_PORT_MAX);
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->public_promises,
        card->public_promise_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->internal_only,
        card->internal_only_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_long_text_entries_are_unique(
        card->notes,
        card->note_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->workflows,
        card->workflow_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->integration_targets,
        card->integration_target_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->asset_paths,
        card->asset_path_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->reference_profiles,
        card->reference_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->promotion_steps,
        card->promotion_step_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->solver_profiles,
        card->solver_profile_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->boundary_inputs,
        card->boundary_input_count));
    HALA_CHECK_ARG(hala_simulate_blockdiag_text_entries_are_unique(
        card->boundary_outputs,
        card->boundary_output_count));
    HALA_CHECK_ARG(card->promotion_step_count > 0u);
    HALA_CHECK_ARG(card->solver_profile_count > 0u);

    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->workflows,
        card->workflow_count,
        "model_object_modeling_and_system_boundary_confirmation"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->workflows,
        card->workflow_count,
        "asset_loading_and_component_configuration"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->workflows,
        card->workflow_count,
        "solver_strategy_and_experiment_configuration"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->integration_targets,
        card->integration_target_count,
        "unified_desktop_shell_workspace"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->integration_targets,
        card->integration_target_count,
        "unified_task_scheduler"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->integration_targets,
        card->integration_target_count,
        "unified_project_engineering_space"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->asset_paths,
        card->asset_path_count,
        "model_and_simulation_result_object_package"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->asset_paths,
        card->asset_path_count,
        "component_and_solver_cache_package"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->asset_paths,
        card->asset_path_count,
        "industry_model_and_regression_sample_package"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->reference_profiles,
        card->reference_count,
        "Simulink_workflow_reference"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->reference_profiles,
        card->reference_count,
        "OpenModelica_capability_threshold_reference"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->reference_profiles,
        card->reference_count,
        "Modelica_result_interpretation_reference"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_text_entry(
        card->solver_profiles,
        card->solver_profile_count,
        "fixed_step_euler"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_long_text_entry(
        card->notes,
        card->note_count,
        "aligned with hala_runtime error and diagnostic semantics"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_long_text_entry(
        card->notes,
        card->note_count,
        "aligned with hala_memory pool-backed object and cache allocation"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_long_text_entry(
        card->notes,
        card->note_count,
        "aligned with hala_container dense and sparse descriptor payloads"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_long_text_entry(
        card->notes,
        card->note_count,
        "aligned with shared numeric special-function core"));
    HALA_CHECK_ARG(hala_simulate_blockdiag_has_long_text_entry(
        card->notes,
        card->note_count,
        "aligned with frozen parameter schema and boundary role semantics"));
    if (!hala_simulate_blockdiag_text_empty(card->external_bridge_scope)) {
        HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(card->replacement_plan));
        HALA_CHECK_ARG(!hala_simulate_blockdiag_text_empty(card->exit_condition));
    }
    return HALA_OK;
}

HALA_EXPORT void hala_simulate_blockdiag_acceptance_configure(
    hala_simulate_blockdiag_acceptance_gate_t* acceptance,
    double functional_threshold,
    double numerical_threshold,
    double performance_threshold,
    double min_samples_per_second,
    double max_compile_seconds,
    double max_simulation_seconds,
    uint32_t max_nonfinite_signals)
{
    if (acceptance == NULL) {
        return;
    }
    acceptance->functional_threshold = functional_threshold;
    acceptance->numerical_threshold = numerical_threshold;
    acceptance->performance_threshold = performance_threshold;
    acceptance->min_samples_per_second = min_samples_per_second;
    acceptance->max_compile_seconds = max_compile_seconds;
    acceptance->max_simulation_seconds = max_simulation_seconds;
    acceptance->max_nonfinite_signals = max_nonfinite_signals;
}

static double hala_simulate_blockdiag_ratio_u32(
    uint32_t numerator,
    uint32_t denominator,
    double empty_value)
{
    if (denominator == 0u) {
        return empty_value;
    }
    return (double)numerator / (double)denominator;
}

static void hala_simulate_blockdiag_bundle_sync_entries(
    hala_simulate_blockdiag_bundle_t* bundle)
{
    if (bundle == NULL) {
        return;
    }
    hala_simulate_blockdiag_copy_text(
        bundle->workspace_entry,
        sizeof(bundle->workspace_entry),
        bundle->object.workspace_entry);
    hala_simulate_blockdiag_copy_text(
        bundle->scheduler_entry,
        sizeof(bundle->scheduler_entry),
        bundle->object.scheduler_entry);
    hala_simulate_blockdiag_copy_text(
        bundle->project_entry,
        sizeof(bundle->project_entry),
        bundle->object.project_entry);
}

static int hala_simulate_blockdiag_bundle_entries_ready(
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    if (bundle == NULL) {
        return 0;
    }
    return !hala_simulate_blockdiag_text_empty(bundle->object.result_package) &&
           !hala_simulate_blockdiag_text_empty(bundle->object.cache_package) &&
           !hala_simulate_blockdiag_text_empty(bundle->object.regression_package) &&
           !hala_simulate_blockdiag_text_empty(bundle->workspace_entry) &&
           !hala_simulate_blockdiag_text_empty(bundle->scheduler_entry) &&
           !hala_simulate_blockdiag_text_empty(bundle->project_entry);
}

static int hala_simulate_blockdiag_bundle_entries_match(
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    if (bundle == NULL) {
        return 0;
    }
    return strcmp(bundle->workspace_entry, bundle->object.workspace_entry) == 0 &&
           strcmp(bundle->scheduler_entry, bundle->object.scheduler_entry) == 0 &&
           strcmp(bundle->project_entry, bundle->object.project_entry) == 0;
}

static int hala_simulate_blockdiag_topology_ready(
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    if (bundle == NULL) {
        return 0;
    }
    return hala_simulate_blockdiag_topology_validate(&bundle->object, &bundle->topology) == HALA_OK;
}

static int hala_simulate_blockdiag_semantic_ready(
    const hala_simulate_blockdiag_semantic_card_t* card)
{
    return hala_simulate_blockdiag_semantic_card_validate(card) == HALA_OK;
}

static int hala_simulate_blockdiag_semantic_matches_object(
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    const hala_simulate_blockdiag_semantic_card_t* card = NULL;
    const hala_simulate_blockdiag_object_t* object = NULL;
    uint32_t i = 0u;
    if (bundle == NULL) {
        return 0;
    }
    card = &bundle->semantic_card;
    object = &bundle->object;
    if (!hala_simulate_blockdiag_has_text_entry(
               card->asset_paths,
               card->asset_path_count,
               object->result_package) ||
        !hala_simulate_blockdiag_has_text_entry(
               card->asset_paths,
               card->asset_path_count,
               object->cache_package) ||
        !hala_simulate_blockdiag_has_text_entry(
               card->asset_paths,
               card->asset_path_count,
               object->regression_package)) {
        return 0;
    }
    for (i = 0u; i < card->boundary_input_count; ++i) {
        if (!hala_simulate_blockdiag_has_boundary_port_entry(
                object,
                card->boundary_inputs[i],
                HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
                ".in[")) {
            return 0;
        }
    }
    for (i = 0u; i < card->boundary_output_count; ++i) {
        if (!hala_simulate_blockdiag_has_boundary_port_entry(
                object,
                card->boundary_outputs[i],
                HALA_SIMULATE_BLOCKDIAG_BOUNDARY_OUTPUT,
                ".out[")) {
            return 0;
        }
    }
    return 1;
}

static int hala_simulate_blockdiag_has_zero_delay_direct_cycle(
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    uint32_t i = 0u;
    uint32_t active_count = 0u;
    uint32_t visited = 0u;
    uint32_t head = 0u;
    uint32_t tail = 0u;
    uint32_t n = 0u;
    uint8_t* active = NULL;
    uint32_t* indegree = NULL;
    uint32_t* queue = NULL;
    int has_cycle = 0;

    if (bundle == NULL || bundle->object.block_count == 0u) {
        return 0;
    }

    n = bundle->object.block_count;
    active = (uint8_t*)hala_simulate_blockdiag_runtime_calloc(n, sizeof(*active));
    indegree = (uint32_t*)hala_simulate_blockdiag_runtime_calloc(n, sizeof(*indegree));
    queue = (uint32_t*)hala_simulate_blockdiag_runtime_calloc(n, sizeof(*queue));
    if (active == NULL || indegree == NULL || queue == NULL) {
        has_cycle = 1;
        goto cleanup;
    }

    for (i = 0u; i < n; ++i) {
        const hala_simulate_blockdiag_block_record_t* block = &bundle->object.blocks[i];
        if (block->direct_feedthrough != 0u &&
            block->input_count > 0u &&
            block->output_count > 0u) {
            active[i] = 1u;
            ++active_count;
        }
    }
    if (active_count == 0u) {
        goto cleanup;
    }

    for (i = 0u; i < bundle->topology.connection_count; ++i) {
        const hala_simulate_blockdiag_connection_record_t* connection = &bundle->topology.connections[i];
        if (connection->delay_s > 0.0) {
            continue;
        }
        if (connection->source_block_index >= n || connection->target_block_index >= n) {
            has_cycle = 1;
            goto cleanup;
        }
        if (active[connection->source_block_index] != 0u &&
            active[connection->target_block_index] != 0u) {
            indegree[connection->target_block_index] += 1u;
        }
    }

    for (i = 0u; i < n; ++i) {
        if (active[i] != 0u && indegree[i] == 0u) {
            queue[tail++] = i;
        }
    }

    while (head < tail) {
        uint32_t node = queue[head++];
        ++visited;
        for (i = 0u; i < bundle->topology.connection_count; ++i) {
            const hala_simulate_blockdiag_connection_record_t* connection = &bundle->topology.connections[i];
            if (connection->delay_s > 0.0 ||
                connection->source_block_index != node ||
                connection->target_block_index >= n ||
                active[connection->target_block_index] == 0u) {
                continue;
            }
            if (indegree[connection->target_block_index] > 0u) {
                indegree[connection->target_block_index] -= 1u;
                if (indegree[connection->target_block_index] == 0u) {
                    queue[tail++] = connection->target_block_index;
                }
            }
        }
    }

    has_cycle = visited < active_count;

cleanup:
    hala_simulate_blockdiag_runtime_free(active);
    hala_simulate_blockdiag_runtime_free(indegree);
    hala_simulate_blockdiag_runtime_free(queue);
    return has_cycle;
}

static int hala_simulate_blockdiag_layout_matches_topology(
    const hala_simulate_blockdiag_bundle_t* bundle)
{
    uint32_t connection_index = 0u;
    uint8_t* matched = NULL;
    int is_match = 0;

    if (bundle == NULL) {
        return 0;
    }
    if (hala_simulate_blockdiag_layout_validate(&bundle->object, &bundle->layout) != HALA_OK) {
        return 0;
    }
    if (bundle->topology.block_count != bundle->object.block_count ||
        bundle->topology.connection_count > bundle->topology.connection_capacity ||
        bundle->layout.wire_count != bundle->topology.connection_count) {
        return 0;
    }
    if (bundle->topology.connection_count == 0u) {
        return 1;
    }

    matched = (uint8_t*)hala_simulate_blockdiag_runtime_calloc(
        bundle->layout.wire_count,
        sizeof(*matched));
    if (matched == NULL) {
        return 0;
    }
    is_match = 1;

    for (connection_index = 0u; connection_index < bundle->topology.connection_count; ++connection_index) {
        const hala_simulate_blockdiag_connection_record_t* connection =
            &bundle->topology.connections[connection_index];
        const char* source_id = NULL;
        const char* target_id = NULL;
        uint32_t wire_index = 0u;
        int found = 0;

        if (connection->source_block_index >= bundle->object.block_count ||
            connection->target_block_index >= bundle->object.block_count) {
            is_match = 0;
            break;
        }
        source_id = bundle->object.blocks[connection->source_block_index].block_id;
        target_id = bundle->object.blocks[connection->target_block_index].block_id;
        for (wire_index = 0u; wire_index < bundle->layout.wire_count; ++wire_index) {
            const hala_simulate_blockdiag_layout_wire_t* wire = &bundle->layout.wires[wire_index];
            if (matched[wire_index] != 0u) {
                continue;
            }
            if (strcmp(wire->source_id, source_id) == 0 &&
                strcmp(wire->target_id, target_id) == 0) {
                matched[wire_index] = 1u;
                found = 1;
                break;
            }
        }
        if (!found) {
            is_match = 0;
            break;
        }
    }

    if (is_match != 0) {
        for (connection_index = 0u; connection_index < bundle->layout.wire_count; ++connection_index) {
            if (matched[connection_index] == 0u) {
                is_match = 0;
                break;
            }
        }
    }

    hala_simulate_blockdiag_runtime_free(matched);
    return is_match;
}

static hala_status_t hala_simulate_blockdiag_add_default_semantics(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* public_promise_a,
    const char* public_promise_b,
    const char* public_promise_c,
    const char* internal_only_a,
    const char* internal_only_b,
    const char* note)
{
    HALA_CHECK_PTR(card);
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_workflow(
        card,
        "model_object_modeling_and_system_boundary_confirmation"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_workflow(
        card,
        "asset_loading_and_component_configuration"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_workflow(
        card,
        "solver_strategy_and_experiment_configuration"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_integration_target(
        card,
        "unified_desktop_shell_workspace"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_integration_target(
        card,
        "unified_task_scheduler"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_integration_target(
        card,
        "unified_project_engineering_space"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_asset_path(
        card,
        "model_and_simulation_result_object_package"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_asset_path(
        card,
        "component_and_solver_cache_package"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_asset_path(
        card,
        "industry_model_and_regression_sample_package"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_reference_profile(
        card,
        "Simulink_workflow_reference"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_reference_profile(
        card,
        "OpenModelica_capability_threshold_reference"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_reference_profile(
        card,
        "Modelica_result_interpretation_reference"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_promotion_step(
        card,
        "freeze_object_semantics_and_acceptance_samples"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_promotion_step(
        card,
        "promote_first_public_capabilities"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_promotion_step(
        card,
        "resolve_cross_module_coupling"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_promotion_step(
        card,
        "close_performance_path"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_solver_profile(
        card,
        "fixed_step_euler"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_public_promise(card, public_promise_a));
    if (!hala_simulate_blockdiag_text_empty(public_promise_b)) {
        HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_public_promise(card, public_promise_b));
    }
    if (!hala_simulate_blockdiag_text_empty(public_promise_c)) {
        HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_public_promise(card, public_promise_c));
    }
    if (!hala_simulate_blockdiag_text_empty(internal_only_a)) {
        HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_internal_only(card, internal_only_a));
    }
    if (!hala_simulate_blockdiag_text_empty(internal_only_b)) {
        HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_internal_only(card, internal_only_b));
    }
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_note(
        card,
        "aligned with hala_runtime error and diagnostic semantics"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_note(
        card,
        "aligned with hala_memory pool-backed object and cache allocation"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_note(
        card,
        "aligned with hala_container dense and sparse descriptor payloads"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_note(
        card,
        "aligned with shared numeric special-function core"));
    HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_note(
        card,
        "aligned with frozen parameter schema and boundary role semantics"));
    if (!hala_simulate_blockdiag_text_empty(note)) {
        HALA_CHECK(hala_simulate_blockdiag_semantic_card_add_note(card, note));
    }
    return HALA_OK;
}

HALA_EXPORT void hala_simulate_blockdiag_bundle_init(
    hala_simulate_blockdiag_bundle_t* bundle)
{
    if (bundle == NULL) {
        return;
    }
    memset(bundle, 0, sizeof(*bundle));
    hala_simulate_blockdiag_acceptance_configure(
        &bundle->acceptance,
        0.95,
        1.0,
        1.0,
        1500.0,
        0.75,
        1.25,
        0u);
    hala_simulate_blockdiag_copy_text(
        bundle->workspace_entry,
        sizeof(bundle->workspace_entry),
        "hala.workspace.blockdiagram");
    hala_simulate_blockdiag_copy_text(
        bundle->scheduler_entry,
        sizeof(bundle->scheduler_entry),
        "hala.scheduler.blockdiagram");
    hala_simulate_blockdiag_copy_text(
        bundle->project_entry,
        sizeof(bundle->project_entry),
        "hala.project.blockdiagram");
}

HALA_EXPORT void hala_simulate_blockdiag_bundle_destroy(
    hala_simulate_blockdiag_bundle_t* bundle)
{
    if (bundle == NULL) {
        return;
    }
    hala_simulate_blockdiag_layout_destroy(&bundle->layout);
    hala_simulate_blockdiag_topology_destroy(&bundle->topology);
    hala_simulate_blockdiag_object_destroy(&bundle->object);
    memset(bundle, 0, sizeof(*bundle));
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_bundle_validate(
    const hala_simulate_blockdiag_bundle_t* bundle,
    hala_simulate_blockdiag_acceptance_report_t* report)
{
    uint32_t i = 0u;
    uint32_t total_parameters = 0u;
    uint32_t finite_parameters = 0u;
    uint32_t finite_connections = 0u;
    uint32_t nonfinite_signal_count = 0u;
    int topology_ready = 0;
    int layout_ready = 0;
    int layout_topology_match = 0;
    int semantic_ready = 0;
    int entries_ready = 0;
    int entries_match = 0;
    double functional_score = 0.0;
    double numerical_score = 0.0;
    double performance_score = 0.0;
    double parameter_ratio = 1.0;
    double connection_ratio = 0.0;
    double delay_ratio = 1.0;
    double cycle_ratio = 1.0;
    double node_ratio = 0.0;
    double wire_ratio = 0.0;
    double entry_ratio = 0.0;
    double adjacency_ratio = 0.0;
    int freeze_contract_ready = 1;

    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(report);
    memset(report, 0, sizeof(*report));
    report->compile_seconds = bundle->acceptance.max_compile_seconds;
    report->simulation_seconds = bundle->acceptance.max_simulation_seconds;
    report->samples_per_second = bundle->acceptance.min_samples_per_second;
    report->nonfinite_signal_count = 0u;
    freeze_contract_ready = bundle->object.freeze_contract_failure_count == 0u;

    if (!freeze_contract_ready) {
        for (i = 0u; i < bundle->object.freeze_contract_failure_count; ++i) {
            hala_simulate_blockdiag_acceptance_push_message(
                report,
                bundle->object.freeze_contract_failures[i]);
        }
        hala_simulate_blockdiag_acceptance_push_message(
            report,
            "frozen package contract contains one or more version, naming, parameter-schema, or boundary-role mismatches");
    }

    topology_ready = hala_simulate_blockdiag_topology_ready(bundle);
    layout_ready = hala_simulate_blockdiag_layout_validate(&bundle->object, &bundle->layout) == HALA_OK;
    layout_topology_match = layout_ready && hala_simulate_blockdiag_layout_matches_topology(bundle);
    semantic_ready = hala_simulate_blockdiag_semantic_ready(&bundle->semantic_card) &&
                     hala_simulate_blockdiag_semantic_matches_object(bundle);
    entries_ready = hala_simulate_blockdiag_bundle_entries_ready(bundle);
    entries_match = entries_ready && hala_simulate_blockdiag_bundle_entries_match(bundle);

    if (hala_simulate_blockdiag_object_validate(&bundle->object) == HALA_OK) {
        functional_score += 0.30;
    } else {
        hala_simulate_blockdiag_acceptance_push_message(report, "block diagram object is incomplete");
    }
    if (topology_ready) {
        functional_score += 0.20;
    } else {
        hala_simulate_blockdiag_acceptance_push_message(report, "connection topology table is missing or mismatched");
    }
    if (layout_ready && layout_topology_match) {
        functional_score += 0.15;
    } else if (!layout_ready) {
        hala_simulate_blockdiag_acceptance_push_message(report, "layout record is incomplete");
    } else {
        hala_simulate_blockdiag_acceptance_push_message(report, "layout record does not cover the topology connections");
    }
    if (semantic_ready) {
        functional_score += 0.20;
    } else {
        hala_simulate_blockdiag_acceptance_push_message(
            report,
            "semantic card is missing frozen workflows targets package paths references or shared-foundation notes");
    }
    if (entries_match) {
        functional_score += 0.15;
    } else {
        hala_simulate_blockdiag_acceptance_push_message(report, "workspace scheduler or project entries are missing");
    }

    for (i = 0u; i < bundle->object.block_count; ++i) {
        const hala_simulate_blockdiag_block_record_t* block = &bundle->object.blocks[i];
        uint32_t parameter_index = 0u;
        for (parameter_index = 0u; parameter_index < block->parameter_count; ++parameter_index) {
            ++total_parameters;
            if (isfinite(block->parameter_values[parameter_index])) {
                ++finite_parameters;
            } else {
                ++nonfinite_signal_count;
            }
        }
    }
    for (i = 0u; i < bundle->topology.connection_count; ++i) {
        const hala_simulate_blockdiag_connection_record_t* connection = &bundle->topology.connections[i];
        if (connection->source_block_index < bundle->object.block_count &&
            connection->target_block_index < bundle->object.block_count &&
            connection->source_port_index <
                bundle->object.blocks[connection->source_block_index].output_count &&
            connection->target_port_index <
                bundle->object.blocks[connection->target_block_index].input_count &&
            isfinite(connection->gain) &&
            isfinite(connection->delay_s) &&
            connection->delay_s >= 0.0) {
            ++finite_connections;
        } else if (!isfinite(connection->gain) || !isfinite(connection->delay_s)) {
            ++nonfinite_signal_count;
        }
    }

    if (bundle->topology.delayed_edge_count > bundle->topology.connection_count) {
        delay_ratio = 0.0;
    }
    if (hala_simulate_blockdiag_has_zero_delay_direct_cycle(bundle)) {
        cycle_ratio = 0.0;
        hala_simulate_blockdiag_acceptance_push_message(report, "zero-delay direct-feedthrough cycle detected");
    }

    parameter_ratio = hala_simulate_blockdiag_ratio_u32(finite_parameters, total_parameters, 1.0);
    connection_ratio = hala_simulate_blockdiag_ratio_u32(
        finite_connections,
        bundle->topology.connection_count,
        1.0);
    numerical_score =
        0.35 * parameter_ratio +
        0.35 * connection_ratio +
        0.15 * delay_ratio +
        0.15 * cycle_ratio;

    node_ratio = hala_simulate_blockdiag_ratio_u32(
        bundle->layout.node_count,
        bundle->object.block_count,
        0.0);
    if (node_ratio > 1.0) {
        node_ratio = 1.0;
    }
    wire_ratio = hala_simulate_blockdiag_ratio_u32(
        bundle->layout.wire_count,
        bundle->topology.connection_count,
        1.0);
    if (wire_ratio > 1.0) {
        wire_ratio = 1.0;
    }
    if (!layout_topology_match && !(bundle->topology.connection_count == 0u && bundle->layout.wire_count == 0u)) {
        wire_ratio = 0.0;
    }
    entry_ratio = entries_match ? 1.0 : 0.0;
    adjacency_ratio = topology_ready ? 1.0 : 0.0;
    performance_score =
        0.30 * entry_ratio +
        0.30 * adjacency_ratio +
        0.20 * node_ratio +
        0.20 * wire_ratio;

    if (functional_score < bundle->acceptance.functional_threshold) {
        hala_simulate_blockdiag_acceptance_push_message(
            report,
            "functional completeness is below the frozen threshold");
    }
    if (numerical_score < bundle->acceptance.numerical_threshold) {
        hala_simulate_blockdiag_acceptance_push_message(
            report,
            "numerical stability is below the frozen threshold");
    }
    if (performance_score < bundle->acceptance.performance_threshold) {
        hala_simulate_blockdiag_acceptance_push_message(
            report,
            "performance ceiling is below the frozen threshold");
    }
    report->nonfinite_signal_count = nonfinite_signal_count;
    if (report->nonfinite_signal_count > bundle->acceptance.max_nonfinite_signals) {
        hala_simulate_blockdiag_acceptance_push_message(
            report,
            "non-finite signal count exceeds the frozen threshold");
    }

    report->functional_score = functional_score;
    report->numerical_score = numerical_score;
    report->performance_score = performance_score;
    report->accepted =
        functional_score >= bundle->acceptance.functional_threshold &&
        numerical_score >= bundle->acceptance.numerical_threshold &&
        performance_score >= bundle->acceptance.performance_threshold &&
        report->nonfinite_signal_count <= bundle->acceptance.max_nonfinite_signals &&
        freeze_contract_ready;
    return HALA_OK;
}

static void hala_simulate_blockdiag_prepare_bundle(
    hala_simulate_blockdiag_bundle_t* bundle)
{
    if (bundle == NULL) {
        return;
    }
    memset(bundle, 0, sizeof(*bundle));
    hala_simulate_blockdiag_bundle_init(bundle);
}

static void hala_simulate_blockdiag_record_acceptance_warnings(
    hala_simulate_blockdiag_bundle_t* bundle,
    const hala_simulate_blockdiag_acceptance_report_t* report)
{
    uint32_t i = 0u;
    if (bundle == NULL || report == NULL || bundle->object.warnings == NULL) {
        return;
    }
    for (i = 0u; i < report->failure_count; ++i) {
        hala_simulate_blockdiag_runtime_warning_set_push(
            bundle->object.warnings,
            HALA_WARN_HIGH,
            HALA_DOMAIN_ODE,
            0,
            report->messages[i],
            __FILE__,
            __LINE__);
    }
}

static hala_status_t hala_simulate_blockdiag_finalize_bundle(
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_acceptance_report_t report;

    if (bundle == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    hala_simulate_blockdiag_bundle_sync_entries(bundle);
    status = hala_simulate_blockdiag_bundle_validate(bundle, &report);
    if (status != HALA_OK) {
        return status;
    }
    if (report.accepted == 0u) {
        hala_simulate_blockdiag_record_acceptance_warnings(bundle, &report);
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_build_teaching_sample(
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_OK;
    uint32_t step_index = 0u;
    uint32_t gain_index = 0u;
    uint32_t integrator_index = 0u;

    HALA_CHECK_PTR(bundle);
    hala_simulate_blockdiag_prepare_bundle(bundle);
    hala_simulate_blockdiag_acceptance_configure(
        &bundle->acceptance,
        0.95,
        1.0,
        1.0,
        1500.0,
        0.50,
        1.00,
        0u);

    status = hala_simulate_blockdiag_object_init(
        &bundle->object,
        NULL,
        "blockdiagram_teaching_sample",
        "Block Diagram Teaching Sample",
        3u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "step",
        "Step",
        "Step",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        &step_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "gain",
        "Gain",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &gain_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "integrator",
        "Integrator",
        "Integrator",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_OUTPUT,
        &integrator_index);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        step_index,
        "step_time",
        0.5,
        "s");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        step_index,
        "initial_value",
        0.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        step_index,
        "final_value",
        1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        gain_index,
        "K",
        2.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        integrator_index,
        "initial_value",
        0.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_topology_init(
        &bundle->topology,
        NULL,
        "blockdiagram_teaching_sample_topology",
        3u,
        2u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "step_to_gain",
        step_index,
        0u,
        gain_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "gain_to_integrator",
        gain_index,
        0u,
        integrator_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_finalize(&bundle->object, &bundle->topology);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_layout_init(
        &bundle->layout,
        NULL,
        "blockdiagram_teaching_sample_layout",
        "teaching_sample_canvas",
        1280.0,
        720.0,
        3u,
        2u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "step",
        40.0,
        40.0,
        180.0,
        88.0,
        0u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "gain",
        280.0,
        40.0,
        180.0,
        88.0,
        1u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "integrator",
        520.0,
        40.0,
        180.0,
        88.0,
        2u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "step",
        "gain",
        220.0,
        84.0,
        280.0,
        84.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "gain",
        "integrator",
        460.0,
        84.0,
        520.0,
        84.0);
    if (status != HALA_OK) {
        goto fail;
    }

    hala_simulate_blockdiag_semantic_card_init(
        &bundle->semantic_card,
        "blockdiagram_teaching_sample_semantic_card",
        "Block Diagram Teaching Sample",
        "Teaching sample for formal block-diagram modeling freeze.");
    status = hala_simulate_blockdiag_add_default_semantics(
        &bundle->semantic_card,
        "teaching_sample_freeze",
        "public_asset_package_export",
        "acceptance_baseline_run",
        "sim_reference_migration_check",
        NULL,
        "teaching sample freezes object semantics for workflow reuse");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_semantic_card_add_boundary_output(
        &bundle->semantic_card,
        "integrator.out[0]");
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_finalize_bundle(bundle);
    if (status != HALA_OK) {
        goto fail;
    }
    return HALA_OK;

fail:
    hala_simulate_blockdiag_bundle_destroy(bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_build_research_sample(
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_OK;
    uint32_t reference_index = 0u;
    uint32_t disturbance_index = 0u;
    uint32_t error_sum_index = 0u;
    uint32_t controller_index = 0u;
    uint32_t transport_index = 0u;
    uint32_t plant_input_index = 0u;
    uint32_t plant_state_index = 0u;

    HALA_CHECK_PTR(bundle);
    hala_simulate_blockdiag_prepare_bundle(bundle);
    hala_simulate_blockdiag_acceptance_configure(
        &bundle->acceptance,
        0.95,
        1.0,
        1.0,
        1500.0,
        0.75,
        1.25,
        0u);

    status = hala_simulate_blockdiag_object_init(
        &bundle->object,
        NULL,
        "blockdiagram_research_sample",
        "Multi-Domain Research Reproduction Sample",
        7u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "reference",
        "Reference",
        "Constant",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        &reference_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "disturbance",
        "Disturbance",
        "Constant",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        &disturbance_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "error_sum",
        "Error Sum",
        "Sum",
        2u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &error_sum_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "controller",
        "Controller",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &controller_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "transport",
        "Transport Delay",
        "Delay",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &transport_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "plant_input",
        "Plant Input",
        "Sum",
        2u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &plant_input_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "plant_state",
        "Plant State",
        "Integrator",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &plant_state_index);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        reference_index,
        "value",
        1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        disturbance_index,
        "value",
        0.1,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        error_sum_index,
        "weight_0",
        1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        error_sum_index,
        "weight_1",
        -1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        controller_index,
        "K",
        0.8,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        transport_index,
        "steps",
        1.0,
        "samples");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        transport_index,
        "initial_value",
        0.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        plant_input_index,
        "weight_0",
        1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        plant_input_index,
        "weight_1",
        1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        plant_state_index,
        "initial_value",
        0.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_topology_init(
        &bundle->topology,
        NULL,
        "blockdiagram_research_sample_topology",
        7u,
        7u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "reference_to_error_sum",
        reference_index,
        0u,
        error_sum_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "plant_state_to_error_sum",
        plant_state_index,
        0u,
        error_sum_index,
        1u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "error_sum_to_controller",
        error_sum_index,
        0u,
        controller_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "controller_to_transport",
        controller_index,
        0u,
        transport_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "transport_to_plant_input",
        transport_index,
        0u,
        plant_input_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "disturbance_to_plant_input",
        disturbance_index,
        0u,
        plant_input_index,
        1u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "plant_input_to_plant_state",
        plant_input_index,
        0u,
        plant_state_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_finalize(&bundle->object, &bundle->topology);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_layout_init(
        &bundle->layout,
        NULL,
        "blockdiagram_research_sample_layout",
        "research_sample_canvas",
        1280.0,
        720.0,
        7u,
        7u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "reference",
        40.0,
        40.0,
        180.0,
        88.0,
        0u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "disturbance",
        40.0,
        180.0,
        180.0,
        88.0,
        0u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "transport",
        40.0,
        320.0,
        180.0,
        88.0,
        0u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "plant_state",
        40.0,
        460.0,
        180.0,
        88.0,
        0u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "plant_input",
        280.0,
        40.0,
        180.0,
        88.0,
        1u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "error_sum",
        280.0,
        180.0,
        180.0,
        88.0,
        1u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "controller",
        520.0,
        40.0,
        180.0,
        88.0,
        2u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "reference",
        "error_sum",
        220.0,
        84.0,
        280.0,
        224.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "plant_state",
        "error_sum",
        220.0,
        504.0,
        280.0,
        224.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "error_sum",
        "controller",
        460.0,
        224.0,
        520.0,
        84.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "controller",
        "transport",
        700.0,
        84.0,
        40.0,
        364.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "transport",
        "plant_input",
        220.0,
        364.0,
        280.0,
        84.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "disturbance",
        "plant_input",
        220.0,
        224.0,
        280.0,
        84.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "plant_input",
        "plant_state",
        460.0,
        84.0,
        40.0,
        504.0);
    if (status != HALA_OK) {
        goto fail;
    }

    hala_simulate_blockdiag_semantic_card_init(
        &bundle->semantic_card,
        "blockdiagram_research_sample_semantic_card",
        "Multi-Domain Research Reproduction Sample",
        "Research reproduction sample for multi-domain component libraries and formal acceptance regression.");
    status = hala_simulate_blockdiag_add_default_semantics(
        &bundle->semantic_card,
        "research_sample_freeze",
        "topology_and_layout_export",
        "formal_acceptance_regression",
        "hardware_path_roi_review",
        "format_bridge_exit_plan",
        "research sample freezes reusable acceptance evidence for multi-domain component studies");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_semantic_card_add_solver_profile(
        &bundle->semantic_card,
        "fixed_step_rk4");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_semantic_card_set_external_bridge_policy(
        &bundle->semantic_card,
        "temporary_fmi_import_bridge_for_internal_validation",
        "replace bridge with native asset loading before first_usable_capability",
        "no public workflow depends on external bridge after foundation_freeze");
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_finalize_bundle(bundle);
    if (status != HALA_OK) {
        goto fail;
    }
    return HALA_OK;

fail:
    hala_simulate_blockdiag_bundle_destroy(bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_build_hardware_promotion_evaluation(
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_OK;
    uint32_t realtime_reference_index = 0u;
    uint32_t avx2_lane_index = 0u;
    uint32_t batch_reference_index = 0u;
    uint32_t batch_window_index = 0u;
    uint32_t avx512_lane_index = 0u;
    uint32_t scan_reference_index = 0u;
    uint32_t scan_queue_index = 0u;
    uint32_t cuda_lane_index = 0u;
    uint32_t hardware_roi_sum_index = 0u;
    uint32_t roi_accumulator_index = 0u;

    HALA_CHECK_PTR(bundle);
    hala_simulate_blockdiag_prepare_bundle(bundle);
    hala_simulate_blockdiag_acceptance_configure(
        &bundle->acceptance,
        0.95,
        1.0,
        1.0,
        1500.0,
        0.75,
        1.25,
        0u);

    status = hala_simulate_blockdiag_object_init(
        &bundle->object,
        NULL,
        "blockdiagram_hardware_promotion_evaluation",
        "Block Diagram Hardware Promotion Evaluation",
        10u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "realtime_reference",
        "Realtime Reference",
        "Step",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        &realtime_reference_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "avx2_realtime_lane",
        "AVX2 Realtime Lane",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &avx2_lane_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "batch_reference",
        "Batch Reference",
        "Constant",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        &batch_reference_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "batch_window",
        "Batch Window",
        "Delay",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &batch_window_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "avx512_batch_lane",
        "AVX-512 Batch Lane",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &avx512_lane_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "scan_reference",
        "Scan Reference",
        "Constant",
        0u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT,
        &scan_reference_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "scan_queue",
        "Scan Queue",
        "Delay",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &scan_queue_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "cuda_scan_lane",
        "CUDA Scan Lane",
        "Gain",
        1u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &cuda_lane_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "hardware_roi_sum",
        "Hardware ROI Sum",
        "Sum",
        3u,
        1u,
        1u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL,
        &hardware_roi_sum_index);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_object_add_block(
        &bundle->object,
        "roi_accumulator",
        "ROI Accumulator",
        "Integrator",
        1u,
        1u,
        0u,
        HALA_SIMULATE_BLOCKDIAG_BOUNDARY_OUTPUT,
        &roi_accumulator_index);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        realtime_reference_index,
        "step_time",
        0.25,
        "s");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        realtime_reference_index,
        "initial_value",
        0.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        realtime_reference_index,
        "final_value",
        1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        avx2_lane_index,
        "K",
        1.15,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        batch_reference_index,
        "value",
        4.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        batch_window_index,
        "steps",
        2.0,
        "samples");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        batch_window_index,
        "initial_value",
        4.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        avx512_lane_index,
        "K",
        0.35,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        scan_reference_index,
        "value",
        2.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        scan_queue_index,
        "steps",
        1.0,
        "samples");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        scan_queue_index,
        "initial_value",
        2.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        cuda_lane_index,
        "K",
        0.55,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        hardware_roi_sum_index,
        "weight_0",
        1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        hardware_roi_sum_index,
        "weight_1",
        1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        hardware_roi_sum_index,
        "weight_2",
        1.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_block_set_parameter(
        &bundle->object,
        roi_accumulator_index,
        "initial_value",
        0.0,
        NULL);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_topology_init(
        &bundle->topology,
        NULL,
        "blockdiagram_hardware_promotion_evaluation_topology",
        10u,
        9u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "realtime_reference_to_avx2_lane",
        realtime_reference_index,
        0u,
        avx2_lane_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "avx2_lane_to_hardware_roi_sum",
        avx2_lane_index,
        0u,
        hardware_roi_sum_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "batch_reference_to_batch_window",
        batch_reference_index,
        0u,
        batch_window_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "batch_window_to_avx512_lane",
        batch_window_index,
        0u,
        avx512_lane_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "avx512_lane_to_hardware_roi_sum",
        avx512_lane_index,
        0u,
        hardware_roi_sum_index,
        1u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "scan_reference_to_scan_queue",
        scan_reference_index,
        0u,
        scan_queue_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "scan_queue_to_cuda_lane",
        scan_queue_index,
        0u,
        cuda_lane_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "cuda_lane_to_hardware_roi_sum",
        cuda_lane_index,
        0u,
        hardware_roi_sum_index,
        2u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_add_connection(
        &bundle->topology,
        "hardware_roi_sum_to_roi_accumulator",
        hardware_roi_sum_index,
        0u,
        roi_accumulator_index,
        0u,
        1.0,
        0.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_topology_finalize(&bundle->object, &bundle->topology);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_layout_init(
        &bundle->layout,
        NULL,
        "blockdiagram_hardware_promotion_evaluation_layout",
        "hardware_promotion_canvas",
        1440.0,
        900.0,
        10u,
        9u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "realtime_reference",
        40.0,
        60.0,
        200.0,
        88.0,
        0u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "batch_reference",
        40.0,
        220.0,
        200.0,
        88.0,
        0u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "scan_reference",
        40.0,
        380.0,
        200.0,
        88.0,
        0u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "avx2_realtime_lane",
        320.0,
        60.0,
        200.0,
        88.0,
        1u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "batch_window",
        320.0,
        220.0,
        200.0,
        88.0,
        1u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "scan_queue",
        320.0,
        380.0,
        200.0,
        88.0,
        1u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "avx512_batch_lane",
        600.0,
        220.0,
        220.0,
        88.0,
        2u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "cuda_scan_lane",
        600.0,
        380.0,
        220.0,
        88.0,
        2u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "hardware_roi_sum",
        900.0,
        220.0,
        220.0,
        88.0,
        3u);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_node(
        &bundle->layout,
        "roi_accumulator",
        1180.0,
        220.0,
        220.0,
        88.0,
        4u);
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "realtime_reference",
        "avx2_realtime_lane",
        240.0,
        104.0,
        320.0,
        104.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "avx2_realtime_lane",
        "hardware_roi_sum",
        520.0,
        104.0,
        900.0,
        264.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "batch_reference",
        "batch_window",
        240.0,
        264.0,
        320.0,
        264.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "batch_window",
        "avx512_batch_lane",
        520.0,
        264.0,
        600.0,
        264.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "avx512_batch_lane",
        "hardware_roi_sum",
        820.0,
        264.0,
        900.0,
        264.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "scan_reference",
        "scan_queue",
        240.0,
        424.0,
        320.0,
        424.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "scan_queue",
        "cuda_scan_lane",
        520.0,
        424.0,
        600.0,
        424.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "cuda_scan_lane",
        "hardware_roi_sum",
        820.0,
        424.0,
        900.0,
        264.0);
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_layout_add_wire(
        &bundle->layout,
        "hardware_roi_sum",
        "roi_accumulator",
        1120.0,
        264.0,
        1180.0,
        264.0);
    if (status != HALA_OK) {
        goto fail;
    }

    hala_simulate_blockdiag_semantic_card_init(
        &bundle->semantic_card,
        "blockdiagram_hardware_promotion_evaluation_semantic_card",
        "Block Diagram Hardware Promotion Evaluation",
        "Internal hardware-promotion evaluation lane for staged AVX2, AVX-512, and CUDA ROI validation.");
    status = hala_simulate_blockdiag_add_default_semantics(
        &bundle->semantic_card,
        "hardware_promotion_lane_freeze",
        "performance_profile_export",
        "roi_regression_capture",
        "format_bridge_exit_plan",
        "avx2_realtime_component_evaluation",
        "hardware promotion evaluation freezes structured ROI evidence for staged performance closure");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_semantic_card_add_internal_only(
        &bundle->semantic_card,
        "avx512_batch_simulation_evaluation");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_semantic_card_add_internal_only(
        &bundle->semantic_card,
        "cuda_parameter_scan_evaluation");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_semantic_card_add_solver_profile(
        &bundle->semantic_card,
        "fixed_step_rk4");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_semantic_card_add_boundary_output(
        &bundle->semantic_card,
        "roi_accumulator.out[0]");
    if (status != HALA_OK) {
        goto fail;
    }
    status = hala_simulate_blockdiag_semantic_card_set_external_bridge_policy(
        &bundle->semantic_card,
        "temporary_fmi_import_bridge_for_internal_validation",
        "replace bridge with native asset loading before first_usable_capability",
        "no public workflow depends on external bridge after foundation_freeze");
    if (status != HALA_OK) {
        goto fail;
    }

    status = hala_simulate_blockdiag_finalize_bundle(bundle);
    if (status != HALA_OK) {
        goto fail;
    }
    return HALA_OK;

fail:
    hala_simulate_blockdiag_bundle_destroy(bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_export_sample_json(
    const char* sample_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;

    HALA_CHECK_PTR(sample_id);
    if (buffer == NULL && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_find_asset_descriptor(sample_id);
    if (descriptor != NULL && descriptor->template_id != NULL) {
        hala_status_t status = hala_simulate_blockdiag_export_descriptor_asset_json(
            descriptor,
            buffer,
            buffer_size,
            required_size);
        if (status == HALA_OK) {
            return status;
        }
    }
    return hala_simulate_blockdiag_export_bundle_json(
        sample_id,
        buffer,
        buffer_size,
        required_size);
}

HALA_EXPORT int32_t hala_simulate_blockdiag_frozen_asset_count(void)
{
    return (int32_t)HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS);
}

HALA_EXPORT const char* hala_simulate_blockdiag_frozen_asset_name(int32_t index)
{
    if (index < 0 || index >= hala_simulate_blockdiag_frozen_asset_count()) {
        return NULL;
    }
    return HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index].asset_id;
}

HALA_EXPORT const char* hala_simulate_blockdiag_frozen_asset_path_at(int32_t index)
{
    if (index < 0 || index >= hala_simulate_blockdiag_frozen_asset_count()) {
        return NULL;
    }
    return HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index].file_asset;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_frozen_asset_descriptor_get(
    int32_t index,
    hala_simulate_blockdiag_frozen_asset_descriptor_t* out_descriptor)
{
    HALA_CHECK_PTR(out_descriptor);
    hala_simulate_blockdiag_copy_frozen_asset_descriptor(out_descriptor, NULL);
    if (index < 0 || index >= hala_simulate_blockdiag_frozen_asset_count()) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_simulate_blockdiag_copy_frozen_asset_descriptor(
        out_descriptor,
        &HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index]);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_frozen_asset_descriptor_find(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_frozen_asset_descriptor_t* out_descriptor)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;

    HALA_CHECK_PTR(out_descriptor);
    hala_simulate_blockdiag_copy_frozen_asset_descriptor(out_descriptor, NULL);
    HALA_CHECK_PTR(asset_id_or_path);
    if (asset_id_or_path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_find_asset_descriptor(asset_id_or_path);
    if (descriptor == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    hala_simulate_blockdiag_copy_frozen_asset_descriptor(out_descriptor, descriptor);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_frozen_asset_descriptor_from_text(
    const char* asset_text,
    hala_simulate_blockdiag_frozen_asset_descriptor_t* out_descriptor)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;

    HALA_CHECK_PTR(out_descriptor);
    hala_simulate_blockdiag_copy_frozen_asset_descriptor(out_descriptor, NULL);
    HALA_CHECK_PTR(asset_text);
    if (asset_text[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_match_asset_descriptor_by_text(
        asset_text,
        strlen(asset_text));
    if (descriptor == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_simulate_blockdiag_copy_frozen_asset_descriptor(out_descriptor, descriptor);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_sample_descriptor_from_text(
    const char* asset_text,
    hala_simulate_blockdiag_frozen_asset_descriptor_t* out_descriptor)
{
    hala_status_t status = HALA_OK;

    status = hala_simulate_blockdiag_frozen_asset_descriptor_from_text(asset_text, out_descriptor);
    if (status != HALA_OK) {
        return status;
    }
    if (hala_simulate_blockdiag_text_empty(out_descriptor->template_id)) {
        hala_simulate_blockdiag_copy_frozen_asset_descriptor(out_descriptor, NULL);
        return HALA_ERR_INVALID_ARG;
    }

    return HALA_OK;
}

HALA_EXPORT void hala_simulate_blockdiag_foundation_packet_init(
    hala_simulate_blockdiag_foundation_packet_t* packet)
{
    if (packet == NULL) {
        return;
    }
    memset(packet, 0, sizeof(*packet));
    packet->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
}

static hala_status_t hala_simulate_blockdiag_validate_text_item_list(
    const char values[][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX],
    uint32_t value_count,
    uint32_t value_capacity,
    const char* const* expected_values,
    uint32_t expected_count)
{
    uint32_t index = 0u;

    HALA_CHECK_PTR(values);
    HALA_CHECK_PTR(expected_values);
    HALA_CHECK_ARG(value_count == expected_count);
    HALA_CHECK_ARG(value_count <= value_capacity);

    for (index = 0u; index < value_count; ++index) {
        HALA_CHECK_ARG(strcmp(values[index], expected_values[index]) == 0);
    }

    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_validate_workspace_route_contract(
    const hala_simulate_blockdiag_workspace_route_contract_t* route,
    const hala_simulate_blockdiag_workspace_route_spec_t* spec)
{
    HALA_CHECK_PTR(route);
    HALA_CHECK_PTR(spec);

    HALA_CHECK_ARG(strcmp(route->route_id, spec->route_id) == 0);
    HALA_CHECK_ARG(strcmp(route->target, spec->target) == 0);
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            route->required_objects,
            route->required_object_count,
            HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX,
            spec->required_objects,
            spec->required_object_count));
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            route->workflow_ids,
            route->workflow_id_count,
            HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX,
            spec->workflow_ids,
            spec->workflow_id_count));
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            route->package_kinds,
            route->package_kind_count,
            HALA_SIMULATE_BLOCKDIAG_TARGET_MAX,
            spec->package_kinds,
            spec->package_kind_count));
    HALA_CHECK_ARG(strcmp(route->workspace_entry, spec->workspace_entry) == 0);
    HALA_CHECK_ARG(strcmp(route->scheduler_entry, spec->scheduler_entry) == 0);
    HALA_CHECK_ARG(strcmp(route->project_entry, spec->project_entry) == 0);
    HALA_CHECK_ARG(route->public_entry == spec->public_entry);

    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_validate_public_sample_package(
    const hala_simulate_blockdiag_public_sample_package_t* package,
    const hala_simulate_blockdiag_public_sample_spec_t* spec)
{
    HALA_CHECK_PTR(package);
    HALA_CHECK_PTR(spec);

    HALA_CHECK_ARG(strcmp(package->sample_id, spec->sample_id) == 0);
    HALA_CHECK_ARG(strcmp(package->template_id, spec->template_id) == 0);
    HALA_CHECK_ARG(strcmp(package->scenario, spec->scenario) == 0);
    HALA_CHECK_ARG(strcmp(package->package_asset, spec->package_asset) == 0);
    HALA_CHECK_ARG(package->commitment == spec->commitment);
    HALA_CHECK_ARG(strcmp(package->result_package, spec->result_package) == 0);
    HALA_CHECK_ARG(strcmp(package->cache_package, spec->cache_package) == 0);
    HALA_CHECK_ARG(strcmp(package->regression_package, spec->regression_package) == 0);
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            package->entry_targets,
            package->entry_target_count,
            HALA_SIMULATE_BLOCKDIAG_TARGET_MAX,
            spec->entry_targets,
            spec->entry_target_count));
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            package->workflow_ids,
            package->workflow_id_count,
            HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX,
            spec->workflow_ids,
            spec->workflow_id_count));
    HALA_CHECK_ARG(package->diagnostic_count == spec->diagnostic_count);

    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_validate_surface_packet(
    const hala_simulate_blockdiag_surface_packet_t* surface_packet)
{
    HALA_CHECK_PTR(surface_packet);
    HALA_CHECK_ARG(surface_packet->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
    HALA_CHECK_ARG(
        strcmp(surface_packet->surface, HALA_SIMULATE_BLOCKDIAG_SURFACE_NAME) == 0);
    HALA_CHECK_ARG(
        strcmp(
            surface_packet->selected_backend,
            HALA_SIMULATE_BLOCKDIAG_SURFACE_SELECTED_BACKEND) == 0);
    HALA_CHECK_ARG(
        strcmp(
            surface_packet->fallback_backend,
            HALA_SIMULATE_BLOCKDIAG_SURFACE_FALLBACK_BACKEND) == 0);
    HALA_CHECK_ARG(surface_packet->native_library_loaded != 0u);
    HALA_CHECK_ARG(surface_packet->c_ctypes_available != 0u);
    HALA_CHECK_ARG(surface_packet->c_pybind_available != 0u);
    HALA_CHECK_ARG(surface_packet->rust_available == 0u);
    HALA_CHECK_ARG(surface_packet->zig_available == 0u);
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            surface_packet->operations,
            surface_packet->operation_count,
            HALA_SIMULATE_BLOCKDIAG_OPERATION_MAX,
            HALA_SIMULATE_BLOCKDIAG_SURFACE_OPERATIONS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SURFACE_OPERATIONS)));
    HALA_CHECK_ARG(surface_packet->diagnostic_count == 1u);

    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_validate_foundation_lane_boundary(
    const hala_simulate_blockdiag_foundation_lane_boundary_t* lane,
    hala_simulate_blockdiag_commitment_t expected_commitment,
    const char* const* expected_capabilities,
    uint32_t expected_capability_count,
    const char* const* expected_formal_objects,
    uint32_t expected_formal_object_count,
    const char* const* expected_workflows,
    uint32_t expected_workflow_count,
    uint32_t expected_template_asset_count,
    uint32_t expected_acceptance_case_count,
    const hala_simulate_blockdiag_public_sample_spec_t* expected_sample_specs,
    uint32_t expected_sample_count,
    uint32_t expected_stage_deliverable_count,
    const hala_simulate_blockdiag_workspace_route_spec_t* expected_route_specs,
    uint32_t expected_route_count,
    const char* const* expected_promotion_rule_capabilities,
    uint32_t expected_promotion_rule_count)
{
    uint32_t index = 0u;

    HALA_CHECK_PTR(lane);
    HALA_CHECK_ARG(lane->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
    HALA_CHECK_ARG(lane->commitment == expected_commitment);

    if (expected_capability_count > 0u) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_text_item_list(
                lane->capabilities,
                lane->capability_count,
                HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX,
                expected_capabilities,
                expected_capability_count));
    } else {
        HALA_CHECK_ARG(lane->capability_count == 0u);
    }

    if (expected_formal_object_count > 0u) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_text_item_list(
                lane->formal_objects,
                lane->formal_object_count,
                HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX,
                expected_formal_objects,
                expected_formal_object_count));
    } else {
        HALA_CHECK_ARG(lane->formal_object_count == 0u);
    }

    if (expected_workflow_count > 0u) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_text_item_list(
                lane->workflows,
                lane->workflow_count,
                HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX,
                expected_workflows,
                expected_workflow_count));
    } else {
        HALA_CHECK_ARG(lane->workflow_count == 0u);
    }

    HALA_CHECK_ARG(lane->template_asset_count == expected_template_asset_count);
    HALA_CHECK_ARG(lane->acceptance_case_count == expected_acceptance_case_count);
    HALA_CHECK_ARG(lane->sample_package_count == expected_sample_count);
    for (index = 0u; index < lane->sample_package_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_public_sample_package(
                &lane->sample_packages[index],
                &expected_sample_specs[index]));
    }

    HALA_CHECK_ARG(lane->stage_deliverable_count == expected_stage_deliverable_count);
    HALA_CHECK_ARG(lane->route_contract_count == expected_route_count);
    for (index = 0u; index < lane->route_contract_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_workspace_route_contract(
                &lane->route_contracts[index],
                &expected_route_specs[index]));
    }

    if (expected_promotion_rule_count > 0u) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_text_item_list(
                lane->promotion_rule_capabilities,
                lane->promotion_rule_count,
                HALA_SIMULATE_BLOCKDIAG_PROMOTION_MAX,
                expected_promotion_rule_capabilities,
                expected_promotion_rule_count));
    } else {
        HALA_CHECK_ARG(lane->promotion_rule_count == 0u);
    }

    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_validate_foundation_formal_object(
    const hala_simulate_blockdiag_foundation_formal_object_t* formal_object,
    const hala_simulate_blockdiag_foundation_formal_object_spec_t* spec)
{
    HALA_CHECK_PTR(formal_object);
    HALA_CHECK_PTR(spec);

    HALA_CHECK_ARG(strcmp(formal_object->object_id, spec->object_id) == 0);
    HALA_CHECK_ARG(strcmp(formal_object->display_name, spec->display_name) == 0);
    HALA_CHECK_ARG(strcmp(formal_object->asset_path, spec->asset_path) == 0);
    HALA_CHECK_ARG(formal_object->commitment == spec->commitment);
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            formal_object->required_workflows,
            formal_object->required_workflow_count,
            HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX,
            spec->required_workflows,
            spec->required_workflow_count));
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            formal_object->integration_targets,
            formal_object->integration_target_count,
            HALA_SIMULATE_BLOCKDIAG_TARGET_MAX,
            HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS)));
    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_validate_native_bridge_policy(
    const hala_simulate_blockdiag_native_bridge_policy_t* policy)
{
    HALA_CHECK_PTR(policy);

    HALA_CHECK_ARG(
        strcmp(
            policy->required_stage,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_REQUIRED_STAGE) == 0);
    HALA_CHECK_ARG(policy->foundation_freeze_blocking == 0u);
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            policy->source_contract_assets,
            policy->source_contract_asset_count,
            HALA_SIMULATE_BLOCKDIAG_ASSET_PATH_MAX,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_SOURCE_CONTRACT_ASSETS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_SOURCE_CONTRACT_ASSETS)));
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            policy->required_source_markers,
            policy->required_source_marker_count,
            HALA_SIMULATE_BLOCKDIAG_NATIVE_SOURCE_MARKER_MAX,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_REQUIRED_SOURCE_MARKERS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_NATIVE_REQUIRED_SOURCE_MARKERS)));
    return HALA_OK;
}

HALA_EXPORT void hala_simulate_blockdiag_foundation_freeze_init(
    hala_simulate_blockdiag_foundation_freeze_t* foundation_freeze)
{
    if (foundation_freeze == NULL) {
        return;
    }
    memset(foundation_freeze, 0, sizeof(*foundation_freeze));
    foundation_freeze->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_freeze_validate(
    const hala_simulate_blockdiag_foundation_freeze_t* foundation_freeze)
{
    uint32_t index = 0u;

    HALA_CHECK_PTR(foundation_freeze);
    HALA_CHECK_ARG(foundation_freeze->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->packet_id,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PACKET_ID) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->version_semantics,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_VERSION_SEMANTICS) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->stage_name,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_STAGE_NAME) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->workspace_entry_id,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID) == 0);
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            foundation_freeze->frozen_objects,
            foundation_freeze->frozen_object_count,
            HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS)));
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            foundation_freeze->public_capabilities,
            foundation_freeze->public_capability_count,
            HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_CAPABILITIES,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_CAPABILITIES)));
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            foundation_freeze->internal_validation_capabilities,
            foundation_freeze->internal_validation_capability_count,
            HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_CAPABILITIES,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_CAPABILITIES)));
    HALA_CHECK_ARG(
        foundation_freeze->formal_object_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FORMAL_OBJECT_SPECS));
    for (index = 0u; index < foundation_freeze->formal_object_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_foundation_formal_object(
                &foundation_freeze->formal_objects[index],
                &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FORMAL_OBJECT_SPECS[index]));
    }
    HALA_CHECK_ARG(foundation_freeze->bridge_plan_count == 1u);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->bridge_plans[0].bridge_id,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ID) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->bridge_plans[0].scope,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_SCOPE) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->bridge_plans[0].allowed_stage,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ALLOWED_STAGE) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->bridge_plans[0].replacement_plan,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_REPLACEMENT_PLAN) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->bridge_plans[0].exit_condition,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_EXIT_CONDITION) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->bridge_plans[0].validation_reference,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_VALIDATION_REFERENCE) == 0);
    HALA_CHECK_ARG(
        foundation_freeze->route_contract_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS));
    for (index = 0u; index < foundation_freeze->route_contract_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_workspace_route_contract(
                &foundation_freeze->route_contracts[index],
                &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS[index]));
    }
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            foundation_freeze->required_integration_targets,
            foundation_freeze->required_integration_target_count,
            HALA_SIMULATE_BLOCKDIAG_TARGET_MAX,
            HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS)));
    HALA_CHECK_ARG(
        foundation_freeze->asset_path_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS));
    for (index = 0u; index < foundation_freeze->asset_path_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                foundation_freeze->asset_paths[index],
                HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index].file_asset) == 0);
    }
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->external_bridge_policy.simulink,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_SIMULINK) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->external_bridge_policy.openmodelica,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_OPENMODELICA) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->external_bridge_policy.modelica_result_interpretation,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_MODELICA_RESULT) == 0);
    HALA_CHECK_ARG(
        strcmp(
            foundation_freeze->external_bridge_policy.fmi_import,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_BRIDGE_FMI_IMPORT) == 0);
    HALA_CHECK(
        hala_simulate_blockdiag_validate_native_bridge_policy(
            &foundation_freeze->native_bridge_policy));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_freeze(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_freeze_t* out_foundation_freeze)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;
    hala_status_t status = HALA_OK;
    char* candidate_text = NULL;
    size_t candidate_len = 0u;
    char* canonical_text = NULL;
    size_t canonical_len = 0u;
    hala_simulate_blockdiag_foundation_freeze_t foundation_freeze;

    HALA_CHECK_PTR(out_foundation_freeze);
    hala_simulate_blockdiag_foundation_freeze_init(out_foundation_freeze);
    HALA_CHECK_PTR(asset_id_or_path);
    if (asset_id_or_path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_find_asset_descriptor("foundation_freeze");
    HALA_CHECK_PTR(descriptor);

    status = hala_simulate_blockdiag_load_foundation_freeze_text(
        asset_id_or_path,
        &candidate_text,
        &candidate_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_canonical_asset_payload(
        descriptor,
        &canonical_text,
        &canonical_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    if (!hala_simulate_blockdiag_text_matches_asset_payload(
            candidate_text,
            candidate_len,
            canonical_text,
            canonical_len)) {
        status = HALA_ERR_STATE;
        goto cleanup;
    }

    hala_simulate_blockdiag_build_foundation_freeze(&foundation_freeze);
    status = hala_simulate_blockdiag_foundation_freeze_validate(&foundation_freeze);
    if (status == HALA_OK) {
        *out_foundation_freeze = foundation_freeze;
    }

cleanup:
    hala_simulate_blockdiag_runtime_free(canonical_text);
    hala_simulate_blockdiag_runtime_free(candidate_text);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_packet_validate(
    const hala_simulate_blockdiag_foundation_packet_t* packet)
{
    uint32_t index = 0u;
    uint32_t target_index = 0u;

    HALA_CHECK_PTR(packet);
    HALA_CHECK_ARG(packet->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
    HALA_CHECK_ARG(
        strcmp(packet->packet_id, HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PACKET_ID) == 0);
    HALA_CHECK_ARG(
        strcmp(
            packet->version_semantics,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_VERSION_SEMANTICS) == 0);
    HALA_CHECK_ARG(
        strcmp(packet->stage_name, HALA_SIMULATE_BLOCKDIAG_FOUNDATION_STAGE_NAME) == 0);
    HALA_CHECK_ARG(
        strcmp(
            packet->workspace_entry_id,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID) == 0);
    HALA_CHECK(hala_simulate_blockdiag_validate_surface_packet(&packet->surface_packet));
    HALA_CHECK_ARG(
        packet->frozen_object_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS));
    HALA_CHECK_ARG(
        packet->public_capability_count == HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_CAPABILITIES));
    HALA_CHECK_ARG(
        packet->internal_validation_capability_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_CAPABILITIES));
    HALA_CHECK_ARG(
        packet->workflow_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_WORKFLOWS));
    HALA_CHECK_ARG(packet->bridge_plan_count == 1u);
    HALA_CHECK_ARG(
        packet->reference_profile_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_REFERENCE_PROFILES));
    HALA_CHECK_ARG(
        packet->runtime_alignment_count == HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_RUNTIME_ALIGNMENT));
    HALA_CHECK_ARG(
        packet->acceptance_gate_count == HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_GATE_COUNT);
    HALA_CHECK_ARG(
        packet->template_asset_count == HALA_SIMULATE_BLOCKDIAG_FOUNDATION_TEMPLATE_ASSET_COUNT);
    HALA_CHECK_ARG(
        packet->stage_deliverable_count ==
        HALA_SIMULATE_BLOCKDIAG_FOUNDATION_STAGE_DELIVERABLE_COUNT);
    HALA_CHECK_ARG(
        packet->acceptance_case_count == HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_COUNT);
    HALA_CHECK_ARG(
        packet->public_sample_package_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS));
    HALA_CHECK_ARG(
        packet->route_contract_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS));
    HALA_CHECK_ARG(
        packet->integration_target_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS) +
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS));
    HALA_CHECK_ARG(
        packet->asset_path_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS));
    HALA_CHECK_ARG(
        packet->hardware_evaluation_lane_count == HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_HARDWARE_EVALUATION_LANES));
    HALA_CHECK_ARG(packet->acceptance_passed != 0u);
    HALA_CHECK_ARG(
        strcmp(packet->bridge_id, HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ID) == 0);
    HALA_CHECK_ARG(
        strcmp(packet->bridge_scope, HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_SCOPE) == 0);
    HALA_CHECK_ARG(
        strcmp(
            packet->bridge_allowed_stage,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ALLOWED_STAGE) == 0);
    HALA_CHECK_ARG(
        strcmp(
            packet->bridge_replacement_plan,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_REPLACEMENT_PLAN) == 0);
    HALA_CHECK_ARG(
        strcmp(
            packet->bridge_exit_condition,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_EXIT_CONDITION) == 0);
    HALA_CHECK_ARG(
        strcmp(
            packet->bridge_validation_reference,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_VALIDATION_REFERENCE) == 0);
    HALA_CHECK_ARG(
        strcmp(
            packet->external_bridge_fmi_import,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_BRIDGE_FMI_IMPORT) == 0);

    for (index = 0u; index < packet->frozen_object_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->frozen_objects[index],
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS[index]) == 0);
    }

    for (index = 0u; index < packet->public_capability_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->public_capabilities[index],
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_CAPABILITIES[index]) == 0);
    }

    for (index = 0u; index < packet->internal_validation_capability_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->internal_validation_capabilities[index],
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_CAPABILITIES[index]) == 0);
    }

    for (index = 0u; index < packet->workflow_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->workflows[index],
                HALA_SIMULATE_BLOCKDIAG_SHARED_WORKFLOWS[index]) == 0);
    }

    for (index = 0u; index < packet->route_contract_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_workspace_route_contract(
                &packet->route_contracts[index],
                &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS[index]));
    }

    for (index = 0u; index < packet->public_sample_package_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_public_sample_package(
                &packet->public_sample_packages[index],
                &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS[index]));
    }

    for (index = 0u; index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
             HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS); ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->integration_targets[target_index],
                HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS[index]) == 0);
        ++target_index;
    }
    for (index = 0u; index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
             HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS); ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->integration_targets[target_index],
                HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS[index]) == 0);
        ++target_index;
    }

    for (index = 0u; index < packet->asset_path_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->asset_paths[index],
                HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index].file_asset) == 0);
    }

    for (index = 0u; index < packet->reference_profile_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->reference_profiles[index],
                HALA_SIMULATE_BLOCKDIAG_SHARED_REFERENCE_PROFILES[index]) == 0);
    }

    for (index = 0u; index < packet->runtime_alignment_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->runtime_alignment[index],
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_RUNTIME_ALIGNMENT[index]) == 0);
    }

    for (index = 0u; index < packet->hardware_evaluation_lane_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                packet->hardware_evaluation_lanes[index],
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_HARDWARE_EVALUATION_LANES[index]) == 0);
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_packet(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_packet_t* out_packet)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;
    hala_status_t status = HALA_OK;
    char* candidate_text = NULL;
    size_t candidate_len = 0u;
    char* canonical_text = NULL;
    size_t canonical_len = 0u;
    hala_simulate_blockdiag_foundation_packet_t packet;

    HALA_CHECK_PTR(out_packet);
    hala_simulate_blockdiag_foundation_packet_init(out_packet);
    HALA_CHECK_PTR(asset_id_or_path);
    if (asset_id_or_path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_find_asset_descriptor("foundation_packet");
    HALA_CHECK_PTR(descriptor);

    status = hala_simulate_blockdiag_load_foundation_packet_text(
        asset_id_or_path,
        &candidate_text,
        &candidate_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_canonical_asset_payload(
        descriptor,
        &canonical_text,
        &canonical_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    if (!hala_simulate_blockdiag_text_matches_asset_payload(
            candidate_text,
            candidate_len,
            canonical_text,
            canonical_len)) {
        status = HALA_ERR_STATE;
        goto cleanup;
    }

    hala_simulate_blockdiag_build_foundation_packet(&packet);
    status = hala_simulate_blockdiag_foundation_packet_validate(&packet);
    if (status == HALA_OK) {
        *out_packet = packet;
    }

cleanup:
    hala_simulate_blockdiag_runtime_free(canonical_text);
    hala_simulate_blockdiag_runtime_free(candidate_text);
    return status;
}

HALA_EXPORT void hala_simulate_blockdiag_foundation_boundary_init(
    hala_simulate_blockdiag_foundation_boundary_t* boundary)
{
    if (boundary == NULL) {
        return;
    }
    memset(boundary, 0, sizeof(*boundary));
    boundary->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_boundary_validate(
    const hala_simulate_blockdiag_foundation_boundary_t* boundary)
{
    uint32_t index = 0u;
    uint32_t target_index = 0u;

    HALA_CHECK_PTR(boundary);
    HALA_CHECK_ARG(boundary->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
    HALA_CHECK_ARG(
        strcmp(boundary->stage_name, HALA_SIMULATE_BLOCKDIAG_FOUNDATION_STAGE_NAME) == 0);
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            boundary->frozen_objects,
            boundary->frozen_object_count,
            HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS)));
    HALA_CHECK(
        hala_simulate_blockdiag_validate_foundation_lane_boundary(
            &boundary->public_mainline,
            HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_CAPABILITIES,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_CAPABILITIES),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_FROZEN_OBJECTS),
            HALA_SIMULATE_BLOCKDIAG_SHARED_WORKFLOWS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_WORKFLOWS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_TEMPLATE_ASSET_COUNT,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_COUNT,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_STAGE_DELIVERABLE_COUNT,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS),
            NULL,
            0u));
    HALA_CHECK(
        hala_simulate_blockdiag_validate_foundation_lane_boundary(
            &boundary->internal_validation,
            HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_CAPABILITIES,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_CAPABILITIES),
            NULL,
            0u,
            NULL,
            0u,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_TEMPLATE_ASSET_COUNT,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_ACCEPTANCE_CASE_COUNT,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_SAMPLE_SPECS,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_SAMPLE_SPECS),
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_STAGE_DELIVERABLE_COUNT,
            NULL,
            0u,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_PROMOTION_RULE_CAPABILITIES,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_PROMOTION_RULE_CAPABILITIES)));
    HALA_CHECK_ARG(boundary->bridge_plan_count == 1u);
    HALA_CHECK_ARG(
        strcmp(boundary->bridge_plans[0].bridge_id, HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ID) == 0);
    HALA_CHECK_ARG(
        strcmp(boundary->bridge_plans[0].scope, HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_SCOPE) == 0);
    HALA_CHECK_ARG(
        strcmp(
            boundary->bridge_plans[0].allowed_stage,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_ALLOWED_STAGE) == 0);
    HALA_CHECK_ARG(
        strcmp(
            boundary->bridge_plans[0].replacement_plan,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_REPLACEMENT_PLAN) == 0);
    HALA_CHECK_ARG(
        strcmp(
            boundary->bridge_plans[0].exit_condition,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_EXIT_CONDITION) == 0);
    HALA_CHECK_ARG(
        strcmp(
            boundary->bridge_plans[0].validation_reference,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_BRIDGE_VALIDATION_REFERENCE) == 0);
    HALA_CHECK(
        hala_simulate_blockdiag_validate_text_item_list(
            boundary->hardware_evaluation_lanes,
            boundary->hardware_evaluation_lane_count,
            HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_HARDWARE_EVALUATION_LANES,
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_HARDWARE_EVALUATION_LANES)));
    HALA_CHECK_ARG(
        strcmp(
            boundary->external_bridge_policy.simulink,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_SIMULINK) == 0);
    HALA_CHECK_ARG(
        strcmp(
            boundary->external_bridge_policy.openmodelica,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_OPENMODELICA) == 0);
    HALA_CHECK_ARG(
        strcmp(
            boundary->external_bridge_policy.modelica_result_interpretation,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_POLICY_MODELICA_RESULT) == 0);
    HALA_CHECK_ARG(
        strcmp(
            boundary->external_bridge_policy.fmi_import,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_EXTERNAL_BRIDGE_FMI_IMPORT) == 0);
    HALA_CHECK_ARG(
        boundary->integration_target_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS) +
            HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
                HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS));
    for (index = 0u; index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
             HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS); ++index) {
        HALA_CHECK_ARG(
            strcmp(
                boundary->integration_targets[target_index],
                HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS[index]) == 0);
        ++target_index;
    }
    for (index = 0u; index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
             HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS); ++index) {
        HALA_CHECK_ARG(
            strcmp(
                boundary->integration_targets[target_index],
                HALA_SIMULATE_BLOCKDIAG_SHARED_INTEGRATION_TARGETS[index]) == 0);
        ++target_index;
    }
    HALA_CHECK_ARG(
        boundary->asset_path_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS));
    for (index = 0u; index < boundary->asset_path_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                boundary->asset_paths[index],
                HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index].file_asset) == 0);
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_boundary(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_boundary_t* out_boundary)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;
    hala_status_t status = HALA_OK;
    char* candidate_text = NULL;
    size_t candidate_len = 0u;
    char* canonical_text = NULL;
    size_t canonical_len = 0u;
    hala_simulate_blockdiag_foundation_boundary_t boundary;

    HALA_CHECK_PTR(out_boundary);
    hala_simulate_blockdiag_foundation_boundary_init(out_boundary);
    HALA_CHECK_PTR(asset_id_or_path);
    if (asset_id_or_path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_find_asset_descriptor("foundation_boundary");
    HALA_CHECK_PTR(descriptor);

    status = hala_simulate_blockdiag_load_foundation_boundary_text(
        asset_id_or_path,
        &candidate_text,
        &candidate_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_canonical_asset_payload(
        descriptor,
        &canonical_text,
        &canonical_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    if (!hala_simulate_blockdiag_text_matches_asset_payload(
            candidate_text,
            candidate_len,
            canonical_text,
            canonical_len)) {
        status = HALA_ERR_STATE;
        goto cleanup;
    }

    hala_simulate_blockdiag_build_foundation_boundary(&boundary);
    status = hala_simulate_blockdiag_foundation_boundary_validate(&boundary);
    if (status == HALA_OK) {
        *out_boundary = boundary;
    }

cleanup:
    hala_simulate_blockdiag_runtime_free(canonical_text);
    hala_simulate_blockdiag_runtime_free(candidate_text);
    return status;
}

HALA_EXPORT void hala_simulate_blockdiag_foundation_workspace_entry_init(
    hala_simulate_blockdiag_foundation_workspace_entry_t* entry)
{
    if (entry == NULL) {
        return;
    }
    memset(entry, 0, sizeof(*entry));
    entry->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_workspace_entry_validate(
    const hala_simulate_blockdiag_foundation_workspace_entry_t* entry)
{
    uint32_t index = 0u;

    HALA_CHECK_PTR(entry);
    HALA_CHECK_ARG(entry->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
    HALA_CHECK_ARG(
        strcmp(entry->entry_id, HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID) == 0);
    HALA_CHECK_ARG(
        strcmp(
            entry->workspace_entry_id,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID) == 0);
    HALA_CHECK_ARG(
        strcmp(
            entry->workspace_entry,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY) == 0);
    HALA_CHECK_ARG(
        strcmp(
            entry->scheduler_entry,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_SCHEDULER_ENTRY) == 0);
    HALA_CHECK_ARG(
        strcmp(
            entry->project_entry,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PROJECT_ENTRY) == 0);
    HALA_CHECK(
        hala_simulate_blockdiag_foundation_packet_validate(&entry->foundation_packet));
    HALA_CHECK_ARG(
        strcmp(
            entry->foundation_packet.workspace_entry_id,
            entry->workspace_entry_id) == 0);
    HALA_CHECK_ARG(
        entry->route_contract_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS));
    HALA_CHECK_ARG(
        entry->public_sample_package_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS));
    HALA_CHECK_ARG(entry->acceptance_passed != 0u);

    for (index = 0u; index < entry->route_contract_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_workspace_route_contract(
                &entry->route_contracts[index],
                &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS[index]));
    }

    for (index = 0u; index < entry->public_sample_package_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_public_sample_package(
                &entry->public_sample_packages[index],
                &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS[index]));
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_workspace_entry(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_workspace_entry_t* out_entry)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;
    hala_status_t status = HALA_OK;
    char* candidate_text = NULL;
    size_t candidate_len = 0u;
    char* canonical_text = NULL;
    size_t canonical_len = 0u;
    hala_simulate_blockdiag_foundation_workspace_entry_t entry;

    HALA_CHECK_PTR(out_entry);
    hala_simulate_blockdiag_foundation_workspace_entry_init(out_entry);
    HALA_CHECK_PTR(asset_id_or_path);
    if (asset_id_or_path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_find_asset_descriptor("foundation_workspace_entry");
    HALA_CHECK_PTR(descriptor);

    status = hala_simulate_blockdiag_load_foundation_workspace_entry_text(
        asset_id_or_path,
        &candidate_text,
        &candidate_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_canonical_asset_payload(
        descriptor,
        &canonical_text,
        &canonical_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    if (!hala_simulate_blockdiag_text_matches_asset_payload(
            candidate_text,
            candidate_len,
            canonical_text,
            canonical_len)) {
        status = HALA_ERR_STATE;
        goto cleanup;
    }

    hala_simulate_blockdiag_build_foundation_workspace_entry(&entry);
    status = hala_simulate_blockdiag_foundation_workspace_entry_validate(&entry);
    if (status == HALA_OK) {
        *out_entry = entry;
    }

cleanup:
    hala_simulate_blockdiag_runtime_free(canonical_text);
    hala_simulate_blockdiag_runtime_free(candidate_text);
    return status;
}

HALA_EXPORT void hala_simulate_blockdiag_foundation_manifest_init(
    hala_simulate_blockdiag_foundation_manifest_t* manifest)
{
    if (manifest == NULL) {
        return;
    }
    memset(manifest, 0, sizeof(*manifest));
    manifest->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_manifest_validate(
    const hala_simulate_blockdiag_foundation_manifest_t* manifest)
{
    uint32_t index = 0u;

    HALA_CHECK_PTR(manifest);
    HALA_CHECK_ARG(manifest->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
    HALA_CHECK_ARG(
        strcmp(manifest->packet_id, HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PACKET_ID) == 0);
    HALA_CHECK_ARG(
        strcmp(
            manifest->version_semantics,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_VERSION_SEMANTICS) == 0);
    HALA_CHECK_ARG(
        strcmp(
            manifest->workspace_entry_id,
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ENTRY_ID) == 0);
    HALA_CHECK(hala_simulate_blockdiag_validate_surface_packet(&manifest->surface_packet));
    HALA_CHECK_ARG(
        manifest->route_contract_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS));
    HALA_CHECK_ARG(
        manifest->public_sample_package_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS));
    HALA_CHECK_ARG(
        manifest->internal_validation_package_count == HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_SAMPLE_SPECS));
    HALA_CHECK_ARG(
        manifest->asset_path_count ==
        HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS));
    HALA_CHECK_ARG(manifest->acceptance_passed != 0u);

    for (index = 0u; index < manifest->route_contract_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_workspace_route_contract(
                &manifest->route_contracts[index],
                &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_WORKSPACE_ROUTE_SPECS[index]));
    }

    for (index = 0u; index < manifest->public_sample_package_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_public_sample_package(
                &manifest->public_sample_packages[index],
                &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_PUBLIC_SAMPLE_SPECS[index]));
    }

    for (index = 0u; index < manifest->internal_validation_package_count; ++index) {
        HALA_CHECK(
            hala_simulate_blockdiag_validate_public_sample_package(
                &manifest->internal_validation_packages[index],
                &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_INTERNAL_VALIDATION_SAMPLE_SPECS[index]));
    }

    for (index = 0u; index < manifest->asset_path_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                manifest->asset_paths[index],
                HALA_SIMULATE_BLOCKDIAG_SHARED_ASSET_PATHS[index]) == 0);
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_manifest(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_manifest_t* out_manifest)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;
    hala_status_t status = HALA_OK;
    char* candidate_text = NULL;
    size_t candidate_len = 0u;
    char* canonical_text = NULL;
    size_t canonical_len = 0u;
    hala_simulate_blockdiag_foundation_manifest_t manifest;

    HALA_CHECK_PTR(out_manifest);
    hala_simulate_blockdiag_foundation_manifest_init(out_manifest);
    HALA_CHECK_PTR(asset_id_or_path);
    if (asset_id_or_path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_find_asset_descriptor("foundation_manifest");
    HALA_CHECK_PTR(descriptor);

    status = hala_simulate_blockdiag_load_foundation_manifest_text(
        asset_id_or_path,
        &candidate_text,
        &candidate_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_canonical_asset_payload(
        descriptor,
        &canonical_text,
        &canonical_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    if (!hala_simulate_blockdiag_text_matches_asset_payload(
            candidate_text,
            candidate_len,
            canonical_text,
            canonical_len)) {
        status = HALA_ERR_STATE;
        goto cleanup;
    }

    hala_simulate_blockdiag_build_foundation_manifest(&manifest);
    status = hala_simulate_blockdiag_foundation_manifest_validate(&manifest);
    if (status == HALA_OK) {
        *out_manifest = manifest;
    }

cleanup:
    hala_simulate_blockdiag_runtime_free(canonical_text);
    hala_simulate_blockdiag_runtime_free(candidate_text);
    return status;
}

HALA_EXPORT void hala_simulate_blockdiag_acceptance_evaluation_init(
    hala_simulate_blockdiag_acceptance_evaluation_t* evaluation)
{
    if (evaluation == NULL) {
        return;
    }
    memset(evaluation, 0, sizeof(*evaluation));
    evaluation->abi_version = HALA_SIMULATE_BLOCKDIAG_ABI_V1;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_acceptance_evaluation_validate(
    const hala_simulate_blockdiag_acceptance_evaluation_t* evaluation)
{
    uint32_t index = 0u;

    HALA_CHECK_PTR(evaluation);
    HALA_CHECK_ARG(evaluation->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
    HALA_CHECK_ARG(
        evaluation->metric_count == HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_METRIC_COUNT);
    HALA_CHECK_ARG(
        evaluation->case_report_count == HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_COUNT);
    HALA_CHECK_ARG(evaluation->failing_gate_count == 0u);
    HALA_CHECK_ARG(
        evaluation->diagnostic_count == HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_DIAGNOSTIC_COUNT);
    HALA_CHECK_ARG(evaluation->passed != 0u);

    for (index = 0u; index < evaluation->metric_count; ++index) {
        HALA_CHECK_ARG(
            strcmp(
                evaluation->metrics[index].metric_id,
                HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_METRICS[index].metric_id) == 0);
        HALA_CHECK_ARG(
            evaluation->metrics[index].value ==
            HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_METRICS[index].value);
    }

    for (index = 0u; index < evaluation->case_report_count; ++index) {
        const hala_simulate_blockdiag_acceptance_case_report_t* report =
            &evaluation->case_reports[index];
        const hala_simulate_blockdiag_acceptance_case_report_spec_t* spec =
            &HALA_SIMULATE_BLOCKDIAG_FOUNDATION_ACCEPTANCE_CASE_REPORT_SPECS[index];
        HALA_CHECK_ARG(report->abi_version == HALA_SIMULATE_BLOCKDIAG_ABI_V1);
        HALA_CHECK_ARG(strcmp(report->version, spec->version) == 0);
        HALA_CHECK_ARG(strcmp(report->diagram_name, spec->diagram_name) == 0);
        HALA_CHECK_ARG(report->report.accepted != 0u);
        HALA_CHECK_ARG(report->report.failure_count == 0u);
        HALA_CHECK_ARG(report->report.functional_score == spec->functional_completeness);
        HALA_CHECK_ARG(report->report.numerical_score == spec->numerical_stability);
        HALA_CHECK_ARG(report->report.performance_score == spec->performance_ceiling);
        HALA_CHECK_ARG(report->report.compile_seconds == spec->compile_seconds);
        HALA_CHECK_ARG(report->report.simulation_seconds == spec->simulation_seconds);
        HALA_CHECK_ARG(report->report.samples_per_second == spec->samples_per_second);
        HALA_CHECK_ARG(report->report.nonfinite_signal_count == spec->nonfinite_signal_count);
        HALA_CHECK_ARG(report->thresholds.functional_threshold == spec->functional_threshold);
        HALA_CHECK_ARG(report->thresholds.numerical_threshold == spec->numerical_threshold);
        HALA_CHECK_ARG(report->thresholds.performance_threshold == spec->performance_threshold);
        HALA_CHECK_ARG(report->thresholds.min_samples_per_second == spec->min_samples_per_second);
        HALA_CHECK_ARG(report->thresholds.max_compile_seconds == spec->max_compile_seconds);
        HALA_CHECK_ARG(report->thresholds.max_simulation_seconds == spec->max_simulation_seconds);
        HALA_CHECK_ARG(report->thresholds.max_nonfinite_signals == spec->max_nonfinite_signals);
        HALA_CHECK_ARG(report->thresholds.accepted != 0u);
        HALA_CHECK_ARG(report->diagnostic_count == spec->diagnostic_count);
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_acceptance_evaluation(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_acceptance_evaluation_t* out_evaluation)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;
    hala_status_t status = HALA_OK;
    char* candidate_text = NULL;
    size_t candidate_len = 0u;
    char* canonical_text = NULL;
    size_t canonical_len = 0u;
    hala_simulate_blockdiag_acceptance_evaluation_t evaluation;

    HALA_CHECK_PTR(out_evaluation);
    hala_simulate_blockdiag_acceptance_evaluation_init(out_evaluation);
    HALA_CHECK_PTR(asset_id_or_path);
    if (asset_id_or_path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_find_asset_descriptor("acceptance_evaluation");
    HALA_CHECK_PTR(descriptor);

    status = hala_simulate_blockdiag_load_acceptance_evaluation_text(
        asset_id_or_path,
        &candidate_text,
        &candidate_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_canonical_asset_payload(
        descriptor,
        &canonical_text,
        &canonical_len);
    if (status != HALA_OK) {
        goto cleanup;
    }

    if (!hala_simulate_blockdiag_text_matches_asset_payload(
            candidate_text,
            candidate_len,
            canonical_text,
            canonical_len)) {
        status = HALA_ERR_STATE;
        goto cleanup;
    }

    hala_simulate_blockdiag_build_acceptance_evaluation(&evaluation);
    status = hala_simulate_blockdiag_acceptance_evaluation_validate(&evaluation);
    if (status == HALA_OK) {
        *out_evaluation = evaluation;
    }

cleanup:
    hala_simulate_blockdiag_runtime_free(canonical_text);
    hala_simulate_blockdiag_runtime_free(candidate_text);
    return status;
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_export_asset_json(
    const char* asset_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size)
{
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;

    HALA_CHECK_PTR(asset_id);
    if (buffer == NULL && buffer_size > 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    descriptor = hala_simulate_blockdiag_find_asset_descriptor(asset_id);
    if (descriptor == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    {
        hala_status_t status = hala_simulate_blockdiag_export_descriptor_asset_json(
            descriptor,
            buffer,
            buffer_size,
            required_size);
        if (status == HALA_OK) {
            return status;
        }
        if (descriptor->template_id != NULL) {
            return hala_simulate_blockdiag_export_bundle_json(
                descriptor->template_id,
                buffer,
                buffer_size,
                required_size);
        }
        return status;
    }
}

HALA_EXPORT hala_status_t hala_simulate_blockdiag_write_freeze_stage_assets(
    const char* root_path,
    uint32_t* out_written_count)
{
    hala_status_t status = HALA_OK;
    char* output_root = NULL;
    int is_freeze_stage_root = 0;
    uint32_t written_count = 0u;
    uint32_t index = 0u;

    if (out_written_count != NULL) {
        *out_written_count = 0u;
    }

    status = hala_simulate_blockdiag_resolve_output_asset_root(
        root_path,
        &output_root,
        &is_freeze_stage_root);
    if (status != HALA_OK) {
        return status;
    }

    for (index = 0u;
         index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS);
         ++index) {
        const hala_simulate_blockdiag_asset_descriptor_t* descriptor =
            &HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index];
        size_t required_size = 0u;
        char* payload = NULL;
        char* output_path = NULL;

        status = hala_simulate_blockdiag_export_asset_json(
            descriptor->asset_id,
            NULL,
            0u,
            &required_size);
        if (status != HALA_OK || required_size == 0u) {
            status = (status == HALA_OK) ? (hala_status_t)HALA_ERR_STATE : status;
            hala_simulate_blockdiag_runtime_free(output_path);
            hala_simulate_blockdiag_runtime_free(payload);
            break;
        }

        payload = (char*)hala_simulate_blockdiag_runtime_calloc(required_size, sizeof(char));
        if (payload == NULL) {
            status = HALA_ERR_OUT_OF_MEMORY;
            hala_simulate_blockdiag_runtime_free(output_path);
            break;
        }

        status = hala_simulate_blockdiag_export_asset_json(
            descriptor->asset_id,
            payload,
            required_size,
            &required_size);
        if (status != HALA_OK) {
            hala_simulate_blockdiag_runtime_free(payload);
            break;
        }

        status = hala_simulate_blockdiag_resolve_output_asset_path(
            output_root,
            is_freeze_stage_root,
            descriptor,
            &output_path);
        if (status != HALA_OK) {
            hala_simulate_blockdiag_runtime_free(payload);
            break;
        }

        status = hala_simulate_blockdiag_write_text_file(
            output_path,
            payload,
            required_size > 0u ? required_size - 1u : 0u);
        hala_simulate_blockdiag_runtime_free(output_path);
        hala_simulate_blockdiag_runtime_free(payload);
        if (status != HALA_OK) {
            break;
        }

        ++written_count;
    }

    hala_simulate_blockdiag_runtime_free(output_root);
    if (status == HALA_OK && out_written_count != NULL) {
        *out_written_count = written_count;
    }
    return status;
}

static hala_status_t hala_simulate_blockdiag_make_temp_freeze_stage_root(char** out_root)
{
    hala_status_t status = HALA_OK;
    const char* base = NULL;
    char* owned_base = NULL;
    uint32_t attempt = 0u;

    HALA_CHECK_PTR(out_root);
    *out_root = NULL;

    owned_base = hala_simulate_blockdiag_dup_env_value("TEMP");
    if (hala_simulate_blockdiag_text_empty(owned_base)) {
        hala_simulate_blockdiag_runtime_free(owned_base);
        owned_base = hala_simulate_blockdiag_dup_env_value("TMP");
    }
    base = hala_simulate_blockdiag_text_empty(owned_base) ? "." : owned_base;
    if (hala_simulate_blockdiag_text_empty(base)) {
        base = ".";
    }

    for (attempt = 0u; attempt < 64u; ++attempt) {
        char suffix[96];
        unsigned long seed =
            ((unsigned long)time(NULL) ^ (unsigned long)clock()) +
            ((unsigned long)attempt * 2654435761ul);
        char* candidate_parent = NULL;
        char* candidate_root = NULL;
        int exists = 0;
        int name_len = snprintf(
            suffix,
            sizeof(suffix),
            "hala_simulate_blockdiag_freeze_stage_%lu_%u",
            seed,
            attempt);
        if (name_len <= 0 || (size_t)name_len >= sizeof(suffix)) {
            status = HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_OVERFLOW);
            goto cleanup;
        }
        HALA_CHECK_GOTO(
            hala_simulate_blockdiag_join_paths(base, suffix, &candidate_parent),
            cleanup);
        exists = hala_simulate_blockdiag_directory_exists(candidate_parent);
        if (!exists) {
            HALA_CHECK_GOTO(
                hala_simulate_blockdiag_join_paths(
                    candidate_parent,
                    "freeze-stage",
                    &candidate_root),
                cleanup);
            hala_simulate_blockdiag_runtime_free(candidate_parent);
            *out_root = candidate_root;
            status = HALA_OK;
            goto cleanup;
        }
        hala_simulate_blockdiag_runtime_free(candidate_parent);
    }

    status = HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_IO);

cleanup:
    hala_simulate_blockdiag_runtime_free(owned_base);
    return status;
}

static void hala_simulate_blockdiag_cleanup_materialized_assets(const char* freeze_stage_root)
{
    char* parent_root = NULL;
    char* last_separator = NULL;
    uint32_t index = 0u;

    if (freeze_stage_root == NULL || freeze_stage_root[0] == '\0') {
        return;
    }

    for (index = 0u;
         index < HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS);
         ++index) {
        char* output_path = NULL;
        if (hala_simulate_blockdiag_resolve_output_asset_path(
                freeze_stage_root,
                1,
                &HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS[index],
                &output_path) == HALA_OK) {
            (void)remove(output_path);
        }
        hala_simulate_blockdiag_runtime_free(output_path);
    }

    (void)hala_simulate_blockdiag_rmdir_single(freeze_stage_root);

    if (hala_simulate_blockdiag_duplicate_text(freeze_stage_root, &parent_root) != HALA_OK) {
        return;
    }
    last_separator = strrchr(parent_root, '/');
    if (last_separator == NULL) {
        last_separator = strrchr(parent_root, '\\');
    }
    if (last_separator != NULL) {
        *last_separator = '\0';
        if (parent_root[0] != '\0') {
            (void)hala_simulate_blockdiag_rmdir_single(parent_root);
        }
    }
    hala_simulate_blockdiag_runtime_free(parent_root);
}

static hala_status_t hala_simulate_blockdiag_self_check_bundle(
    hala_status_t (*builder)(hala_simulate_blockdiag_bundle_t*),
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_acceptance_report_t report;

    HALA_CHECK_PTR(builder);
    HALA_CHECK_PTR(bundle);

    hala_simulate_blockdiag_bundle_destroy(bundle);
    memset(bundle, 0, sizeof(*bundle));
    memset(&report, 0, sizeof(report));

    status = builder(bundle);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_simulate_blockdiag_bundle_validate(bundle, &report);
    if (status != HALA_OK) {
        return status;
    }

    if (report.accepted == 0u) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }

    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_self_check_loaded_sample(
    const char* sample_id,
    const char* expected_display_name,
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_acceptance_report_t report;

    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_PTR(bundle);

    hala_simulate_blockdiag_bundle_destroy(bundle);
    memset(bundle, 0, sizeof(*bundle));
    memset(&report, 0, sizeof(report));

    status = hala_simulate_blockdiag_load_sample_bundle(sample_id, bundle);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_simulate_blockdiag_bundle_validate(bundle, &report);
    if (status != HALA_OK) {
        return status;
    }

    if (report.accepted == 0u) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }

    if (expected_display_name != NULL &&
        strcmp(bundle->object.display_name, expected_display_name) != 0) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }

    return HALA_OK;
}

static hala_status_t hala_simulate_blockdiag_self_check_loaded_materialized_asset(
    const char* asset_id,
    const char* expected_display_name,
    hala_simulate_blockdiag_bundle_t* bundle)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_acceptance_report_t report;
    const hala_simulate_blockdiag_asset_descriptor_t* descriptor = NULL;
    char* freeze_stage_root = NULL;
    char* asset_path = NULL;
    uint32_t written_count = 0u;

    HALA_CHECK_PTR(asset_id);
    HALA_CHECK_PTR(bundle);

    descriptor = hala_simulate_blockdiag_find_asset_descriptor(asset_id);
    HALA_CHECK_ARG(descriptor != NULL);
    HALA_CHECK_ARG(descriptor->template_id != NULL);

    status = hala_simulate_blockdiag_make_temp_freeze_stage_root(&freeze_stage_root);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_simulate_blockdiag_write_freeze_stage_assets(
        freeze_stage_root,
        &written_count);
    if (status != HALA_OK) {
        goto cleanup;
    }
    if (written_count != HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS)) {
        status = (hala_status_t)HALA_ERR_STATE;
        goto cleanup;
    }

    status = hala_simulate_blockdiag_resolve_output_asset_path(
        freeze_stage_root,
        1,
        descriptor,
        &asset_path);
    if (status != HALA_OK) {
        goto cleanup;
    }

    hala_simulate_blockdiag_bundle_destroy(bundle);
    memset(bundle, 0, sizeof(*bundle));
    memset(&report, 0, sizeof(report));

    status = hala_simulate_blockdiag_load_frozen_asset_bundle(asset_path, bundle);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_simulate_blockdiag_bundle_validate(bundle, &report);
    if (status != HALA_OK) {
        goto cleanup;
    }
    if (report.accepted == 0u) {
        status = (hala_status_t)HALA_ERR_STATE;
        goto cleanup;
    }
    if (expected_display_name != NULL &&
        strcmp(bundle->object.display_name, expected_display_name) != 0) {
        status = (hala_status_t)HALA_ERR_STATE;
        goto cleanup;
    }

cleanup:
    hala_simulate_blockdiag_runtime_free(asset_path);
    hala_simulate_blockdiag_cleanup_materialized_assets(freeze_stage_root);
    hala_simulate_blockdiag_runtime_free(freeze_stage_root);
    return status;
}

static hala_status_t hala_simulate_blockdiag_self_check_formal_object_loaders(void)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_object_t object;
    hala_simulate_blockdiag_topology_table_t topology;
    hala_simulate_blockdiag_layout_record_t layout;
    hala_simulate_blockdiag_semantic_card_t card;

    memset(&object, 0, sizeof(object));
    memset(&topology, 0, sizeof(topology));
    memset(&layout, 0, sizeof(layout));
    memset(&card, 0, sizeof(card));

    status = hala_simulate_blockdiag_load_block_diagram_object("research_sample", &object);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_connection_topology_table(
        "research_sample",
        &topology);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_layout_record("research_sample", &layout);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_semantic_card("research_sample", &card);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_object_validate(&object);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_topology_validate(&object, &topology);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_layout_validate(&object, &layout);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_semantic_card_validate(&card);

cleanup:
    hala_simulate_blockdiag_object_destroy(&object);
    hala_simulate_blockdiag_topology_destroy(&topology);
    hala_simulate_blockdiag_layout_destroy(&layout);
    return status;
}

static hala_status_t hala_simulate_blockdiag_self_check_exported_asset(
    const char* asset_id,
    const char* required_text)
{
    hala_status_t status = HALA_OK;
    size_t required_size = 0u;
    char* buffer = NULL;

    HALA_CHECK_PTR(asset_id);

    status = hala_simulate_blockdiag_export_asset_json(asset_id, NULL, 0u, &required_size);
    if (status != HALA_OK || required_size == 0u) {
        return status != HALA_OK ? status : HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }

    buffer = (char*)hala_simulate_blockdiag_runtime_calloc(required_size, sizeof(char));
    HALA_CHECK_ALLOC(buffer);

    status = hala_simulate_blockdiag_export_asset_json(asset_id, buffer, required_size, &required_size);
    if (status == HALA_OK && required_text != NULL && strstr(buffer, required_text) == NULL) {
        status = HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }

    hala_simulate_blockdiag_runtime_free(buffer);
    return status;
}

static hala_status_t hala_simulate_blockdiag_self_check_materialized_assets(void)
{
    hala_status_t status = HALA_OK;
    char* freeze_stage_root = NULL;
    char* foundation_packet_path = NULL;
    char* hardware_path = NULL;
    char* payload = NULL;
    size_t payload_len = 0u;
    uint32_t written_count = 0u;

    status = hala_simulate_blockdiag_make_temp_freeze_stage_root(&freeze_stage_root);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_simulate_blockdiag_write_freeze_stage_assets(
        freeze_stage_root,
        &written_count);
    if (status != HALA_OK) {
        goto cleanup;
    }
    if (written_count != HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS)) {
        status = (hala_status_t)HALA_ERR_STATE;
        goto cleanup;
    }

    status = hala_simulate_blockdiag_resolve_output_asset_path(
        freeze_stage_root,
        1,
        hala_simulate_blockdiag_find_asset_descriptor("foundation_packet"),
        &foundation_packet_path);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_simulate_blockdiag_read_text_file(
        foundation_packet_path,
        &payload,
        &payload_len);
    if (status != HALA_OK || payload_len == 0u ||
        strstr(payload, "\"packet\": \"P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001\"") == NULL) {
        status = (status == HALA_OK) ? (hala_status_t)HALA_ERR_STATE : status;
        goto cleanup;
    }
    hala_simulate_blockdiag_runtime_free(payload);
    payload = NULL;

    status = hala_simulate_blockdiag_resolve_output_asset_path(
        freeze_stage_root,
        1,
        hala_simulate_blockdiag_find_asset_descriptor("hardware_promotion_evaluation"),
        &hardware_path);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_simulate_blockdiag_read_text_file(hardware_path, &payload, &payload_len);
    if (status != HALA_OK || payload_len == 0u ||
        strstr(payload, "\"BlockDiagramHardwarePromotionEvaluation\"") == NULL) {
        status = (status == HALA_OK) ? (hala_status_t)HALA_ERR_STATE : status;
        goto cleanup;
    }

cleanup:
    hala_simulate_blockdiag_runtime_free(payload);
    hala_simulate_blockdiag_runtime_free(hardware_path);
    hala_simulate_blockdiag_runtime_free(foundation_packet_path);
    hala_simulate_blockdiag_cleanup_materialized_assets(freeze_stage_root);
    hala_simulate_blockdiag_runtime_free(freeze_stage_root);
    return status;
}

static hala_status_t hala_simulate_blockdiag_self_check_frozen_assets(void)
{
    hala_simulate_blockdiag_frozen_asset_descriptor_t descriptor;
    int32_t asset_count = 0;
    int32_t index = 0;

    memset(&descriptor, 0, sizeof(descriptor));
    asset_count = hala_simulate_blockdiag_frozen_asset_count();
    if (asset_count != (int32_t)HALA_SIMULATE_BLOCKDIAG_ARRAY_COUNT(
            HALA_SIMULATE_BLOCKDIAG_ASSET_DESCRIPTORS)) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }
    if (hala_simulate_blockdiag_frozen_asset_name(-1) != NULL ||
        hala_simulate_blockdiag_frozen_asset_path_at(-1) != NULL ||
        hala_simulate_blockdiag_frozen_asset_name(asset_count) != NULL ||
        hala_simulate_blockdiag_frozen_asset_path_at(asset_count) != NULL) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }
    if (hala_simulate_blockdiag_frozen_asset_descriptor_find(
            "blockdiagram_hardware_promotion_evaluation",
            &descriptor) != HALA_OK) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }
    if (strcmp(descriptor.asset_id, "hardware_promotion_evaluation") != 0 ||
        strcmp(descriptor.template_id, "blockdiagram_hardware_promotion_evaluation") != 0 ||
        descriptor.commitment != HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION) {
        return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
    }

    for (index = 0; index < asset_count; ++index) {
        const char* asset_name = hala_simulate_blockdiag_frozen_asset_name(index);
        const char* asset_path = hala_simulate_blockdiag_frozen_asset_path_at(index);
        if (asset_name == NULL || asset_path == NULL) {
            return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
        }
        if (hala_simulate_blockdiag_frozen_asset_descriptor_get(index, &descriptor) != HALA_OK) {
            return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
        }
        if (strcmp(descriptor.asset_id, asset_name) != 0 ||
            strcmp(descriptor.file_asset, asset_path) != 0) {
            return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
        }
        if ((strcmp(asset_name, "hardware_promotion_evaluation") == 0 &&
             descriptor.commitment != HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION) ||
            (strcmp(asset_name, "hardware_promotion_evaluation") != 0 &&
             descriptor.commitment != HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE)) {
            return HALA_SIMULATE_BLOCKDIAG_STATUS(HALA_ERR_STATE);
        }
    }

    return HALA_OK;
}

HALA_EXPORT int hala_simulate_blockdiag_run_self_check(void)
{
    hala_status_t status = HALA_OK;
    hala_simulate_blockdiag_acceptance_evaluation_t acceptance_evaluation;
    hala_simulate_blockdiag_foundation_boundary_t foundation_boundary;
    hala_simulate_blockdiag_foundation_freeze_t foundation_freeze;
    hala_simulate_blockdiag_foundation_packet_t foundation_packet;
    hala_simulate_blockdiag_bundle_t teaching_bundle;
    hala_simulate_blockdiag_bundle_t research_bundle;
    hala_simulate_blockdiag_bundle_t hardware_bundle;

    memset(&acceptance_evaluation, 0, sizeof(acceptance_evaluation));
    memset(&foundation_boundary, 0, sizeof(foundation_boundary));
    memset(&foundation_freeze, 0, sizeof(foundation_freeze));
    memset(&foundation_packet, 0, sizeof(foundation_packet));
    memset(&teaching_bundle, 0, sizeof(teaching_bundle));
    memset(&research_bundle, 0, sizeof(research_bundle));
    memset(&hardware_bundle, 0, sizeof(hardware_bundle));

    status = hala_simulate_blockdiag_self_check_bundle(
        hala_simulate_blockdiag_build_teaching_sample,
        &teaching_bundle);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_bundle(
        hala_simulate_blockdiag_build_research_sample,
        &research_bundle);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_bundle(
        hala_simulate_blockdiag_build_hardware_promotion_evaluation,
        &hardware_bundle);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_foundation_freeze(
        "foundation_freeze",
        &foundation_freeze);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_foundation_freeze_validate(&foundation_freeze);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_foundation_packet(
        "foundation_packet",
        &foundation_packet);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_foundation_boundary(
        "foundation_boundary",
        &foundation_boundary);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_load_acceptance_evaluation(
        "acceptance_evaluation",
        &acceptance_evaluation);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_acceptance_evaluation_validate(&acceptance_evaluation);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_exported_asset(
        "foundation_packet",
        "\"route_contracts\"");
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_exported_asset(
        "foundation_boundary",
        "\"public_mainline\"");
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_exported_asset(
        "acceptance_evaluation",
        "\"case_reports\"");
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_exported_asset(
        "foundation_manifest",
        "\"external_bridge_policy\"");
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_exported_asset(
        "foundation_workspace_entry",
        "\"route_contracts\"");
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_exported_asset(
        "teaching_sample",
        "\"BlockDiagramTeachingSample\"");
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_exported_asset(
        "research_sample",
        "\"MultiDomainResearchReproSample\"");
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_exported_asset(
        "hardware_promotion_evaluation",
        "\"BlockDiagramHardwarePromotionEvaluation\"");
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_materialized_assets();
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_frozen_assets();
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_loaded_sample(
        "teaching_sample",
        "BlockDiagramTeachingSample",
        &teaching_bundle);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_loaded_sample(
        "blockdiagram_research_sample",
        "MultiDomainResearchReproSample",
        &research_bundle);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_loaded_sample(
        "blockdiagram_hardware_promotion_evaluation.json",
        "BlockDiagramHardwarePromotionEvaluation",
        &hardware_bundle);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_loaded_materialized_asset(
        "research_sample",
        "MultiDomainResearchReproSample",
        &research_bundle);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_simulate_blockdiag_self_check_formal_object_loaders();
    if (status != HALA_OK) {
        goto cleanup;
    }

cleanup:
    hala_simulate_blockdiag_bundle_destroy(&teaching_bundle);
    hala_simulate_blockdiag_bundle_destroy(&research_bundle);
    hala_simulate_blockdiag_bundle_destroy(&hardware_bundle);
    return status == HALA_OK ? 0 : (int)status;
}
