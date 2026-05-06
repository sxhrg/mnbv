#include "hala_circuit_schematic.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

static void* hala_circuit_alloc_block(hala_pool_t* pool, size_t count, size_t elem_size) {
    size_t bytes = count * elem_size;
    if (bytes == 0u) {
        return NULL;
    }
    if (pool != NULL) {
        return hala_arena_alloc(pool, bytes);
    }
    return hala_calloc(count, elem_size);
}

static void* hala_circuit_alloc_zero_block(hala_pool_t* pool, size_t count, size_t elem_size) {
    size_t bytes = count * elem_size;
    void* ptr = hala_circuit_alloc_block(pool, count, elem_size);
    if (ptr != NULL && bytes > 0u) {
        memset(ptr, 0, bytes);
    }
    return ptr;
}

static void hala_circuit_free_block(hala_pool_t* pool, void* ptr) {
    if (pool == NULL && ptr != NULL) {
        hala_free(ptr);
    }
}

static void hala_circuit_copy_text(char* dst, size_t dst_size, const char* src) {
    size_t n;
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

static int hala_circuit_text_empty(const char* text) {
    return text == NULL || text[0] == '\0';
}

static int hala_circuit_schematic_find_net(
    const hala_circuit_schematic_object_t* object,
    const char* net_name) {
    uint32_t i;
    if (object == NULL || net_name == NULL) {
        return -1;
    }
    for (i = 0u; i < object->net_count; ++i) {
        if (strcmp(object->nets[i].name, net_name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int hala_circuit_schematic_find_component(
    const hala_circuit_schematic_object_t* object,
    const char* refdes) {
    uint32_t i;
    if (object == NULL || refdes == NULL) {
        return -1;
    }
    for (i = 0u; i < object->component_count; ++i) {
        if (strcmp(object->components[i].refdes, refdes) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int hala_circuit_schematic_find_boundary_port(
    const hala_circuit_schematic_object_t* object,
    const char* port_name) {
    uint32_t i;
    if (object == NULL || port_name == NULL) {
        return -1;
    }
    for (i = 0u; i < object->boundary_port_count; ++i) {
        if (strcmp(object->boundary_ports[i].name, port_name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int hala_circuit_component_has_finite_parameters(
    const hala_circuit_component_record_t* component) {
    uint32_t i;
    if (component == NULL) {
        return 0;
    }
    for (i = 0u; i < component->parameter_count; ++i) {
        if (!isfinite(component->parameters[i].value)) {
            return 0;
        }
    }
    return 1;
}

static int hala_circuit_component_has_parameter_key(
    const hala_circuit_component_record_t* component,
    const char* key) {
    uint32_t i;
    if (component == NULL || hala_circuit_text_empty(key)) {
        return 0;
    }
    for (i = 0u; i < component->parameter_count; ++i) {
        if (strcmp(component->parameters[i].key, key) == 0) {
            return 1;
        }
    }
    return 0;
}

static const char* hala_circuit_component_required_primary_parameter(
    const char* kind) {
    if (hala_circuit_text_empty(kind)) {
        return NULL;
    }
    if (strcmp(kind, "resistor") == 0) {
        return "resistance";
    }
    if (strcmp(kind, "capacitor") == 0) {
        return "capacitance";
    }
    if (strcmp(kind, "inductor") == 0) {
        return "inductance";
    }
    if (strcmp(kind, "voltagesource") == 0) {
        return "voltage";
    }
    if (strcmp(kind, "currentsource") == 0) {
        return "current";
    }
    return NULL;
}

static int hala_circuit_component_has_frozen_primary_parameter(
    const hala_circuit_component_record_t* component) {
    const char* required_key;
    if (component == NULL) {
        return 0;
    }
    required_key = hala_circuit_component_required_primary_parameter(component->kind);
    if (required_key == NULL) {
        return 1;
    }
    return hala_circuit_component_has_parameter_key(component, required_key);
}

typedef struct {
    const char* sample_id;
    const char* scenario;
    const char* workflow_id;
    const char* bundle_name;
    const char* asset_path;
    double functional_threshold;
    double numerical_threshold;
    double performance_threshold;
} hala_circuit_workspace_acceptance_case_descriptor_t;

typedef struct {
    double functional_score;
    double numerical_score;
    double performance_score;
    uint32_t accepted;
    uint32_t failure_count;
    uint32_t build_failed;
    uint32_t validation_failed;
    uint32_t functional_threshold_failed;
    uint32_t numerical_threshold_failed;
    uint32_t performance_threshold_failed;
    uint32_t bridge_stage_mismatch;
    uint32_t validation_message_count;
    char validation_messages[8][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_workspace_case_report_t;

typedef struct {
    double formal_object_coverage_ratio;
    double required_workflow_coverage_ratio;
    double public_workflow_service_coverage_ratio;
    double public_workflow_acceptance_coverage_ratio;
    double formal_carrier_coverage_ratio;
    double min_builtin_numerical_score;
    double min_builtin_performance_score;
    uint32_t passed;
    const char* failing_gate_ids[7];
    uint32_t failing_gate_count;
    uint32_t case_count;
    uint32_t missing_asset_count;
} hala_circuit_workspace_acceptance_summary_t;

typedef struct {
    const char* asset_path;
    uint32_t exists;
    size_t size_bytes;
    char sha256[65];
} hala_circuit_workspace_asset_status_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    const char* commitment;
    uint32_t schema_version;
    const char* version_tag;
} hala_circuit_workspace_formal_object_descriptor_t;

typedef struct {
    const char* workflow_id;
    const char* display_name;
    const char* const* required_objects;
    uint32_t required_object_count;
    const char* const* outputs;
    uint32_t output_count;
    const char* const* derived_outputs;
    uint32_t derived_output_count;
    const char* commitment;
} hala_circuit_workspace_workflow_descriptor_t;

typedef struct {
    const char* pack_id;
    const char* asset_path;
    const char* const* contained_assets;
    uint32_t contained_asset_count;
    const char* const* carrier_objects;
    uint32_t carrier_object_count;
    const char* const* reuse_workflows;
    uint32_t reuse_workflow_count;
    const char* commitment;
} hala_circuit_workspace_formal_asset_pack_descriptor_t;

typedef struct hala_circuit_json_writer_t {
    char* buffer;
    size_t capacity;
    size_t used;
    int overflow;
} hala_circuit_json_writer_t;

typedef hala_status_t (*hala_circuit_bundle_asset_emit_fn)(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report);

static const hala_circuit_asset_entry_t s_hala_circuit_asset_index[10] = {
    {
        "foundation_packet",
        "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
        "foundation_packet",
        1u,
    },
    {
        "foundation_workspace_entry",
        "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        "workspace_entry",
        1u,
    },
    {
        "teaching_voltage_divider",
        "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        "public_sample",
        1u,
    },
    {
        "device_library_rc_filter_repro",
        "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        "public_sample",
        1u,
    },
    {
        "solver_condition_lc_startup",
        "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        "public_sample",
        1u,
    },
    {
        "schematic_boundary_confirmation_contract",
        "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        "template",
        1u,
    },
    {
        "device_library_loading_contract",
        "rsrc/hala-circuit/templates/device_library_loading_contract.json",
        "template",
        1u,
    },
    {
        "solver_condition_setup_contract",
        "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
        "template",
        1u,
    },
    {
        "external_reference_exit",
        "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
        "bridge_plan",
        1u,
    },
    {
        "hardware_promotion_evaluation",
        "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
        "performance_profile",
        1u,
    },
};

static const char* const s_hala_circuit_workspace_required_objects[4] = {
    "schematic_object",
    "connection_topology_table",
    "layout_record",
    "explanation_card",
};

static const char* const s_hala_circuit_public_workflows[3] = {
    "circuit_object_modeling_and_system_boundary_confirmation",
    "device_and_netlist_asset_loading",
    "solver_strategy_and_operating_condition_configuration",
};

static const char* const s_hala_circuit_public_targets[3] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
};

static const hala_circuit_workspace_formal_object_descriptor_t
    s_hala_circuit_workspace_formal_objects[4] = {
        {
            "schematic_object",
            "Schematic Object",
            "circuit_result_object_package/schematic_object",
            "public_mainline",
            1u,
            "hala.circuit.foundation.v1",
        },
        {
            "connection_topology_table",
            "Connection Topology Table",
            "netlist_solver_cache_package/connection_topology_table",
            "public_mainline",
            1u,
            "hala.circuit.foundation.v1",
        },
        {
            "layout_record",
            "Layout Record",
            "circuit_result_object_package/layout_record",
            "public_mainline",
            1u,
            "hala.circuit.foundation.v1",
        },
        {
            "explanation_card",
            "Explanation Card",
            "circuit_result_object_package/explanation_card",
            "public_mainline",
            1u,
            "hala.circuit.foundation.v1",
        },
    };

static const char* const s_hala_circuit_solver_condition_derived_outputs[1] = {
    "netlist_solver_cache_package/solver_condition_snapshot",
};

static const hala_circuit_workspace_workflow_descriptor_t
    s_hala_circuit_workspace_workflows[3] = {
        {
            "circuit_object_modeling_and_system_boundary_confirmation",
            "Circuit Object Modeling And System Boundary Confirmation",
            s_hala_circuit_workspace_required_objects,
            4u,
            s_hala_circuit_workspace_required_objects,
            4u,
            NULL,
            0u,
            "public_mainline",
        },
        {
            "device_and_netlist_asset_loading",
            "Device And Netlist Asset Loading",
            s_hala_circuit_workspace_required_objects,
            4u,
            s_hala_circuit_workspace_required_objects,
            4u,
            NULL,
            0u,
            "public_mainline",
        },
        {
            "solver_strategy_and_operating_condition_configuration",
            "Solver Strategy And Operating Condition Configuration",
            s_hala_circuit_workspace_required_objects,
            4u,
            s_hala_circuit_workspace_required_objects,
            4u,
            s_hala_circuit_solver_condition_derived_outputs,
            1u,
            "public_mainline",
        },
    };

static const char* const s_hala_circuit_result_object_pack_assets[4] = {
    "circuit_result_object_package/schematic_object",
    "netlist_solver_cache_package/connection_topology_table",
    "circuit_result_object_package/layout_record",
    "circuit_result_object_package/explanation_card",
};

static const char* const s_hala_circuit_netlist_solver_cache_pack_assets[5] = {
    "circuit_result_object_package/schematic_object",
    "netlist_solver_cache_package/connection_topology_table",
    "circuit_result_object_package/layout_record",
    "circuit_result_object_package/explanation_card",
    "netlist_solver_cache_package/solver_condition_snapshot",
};

static const char* const s_hala_circuit_regression_pack_assets[3] = {
    "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
    "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
    "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
};

static const hala_circuit_workspace_formal_asset_pack_descriptor_t
    s_hala_circuit_workspace_formal_asset_packs[3] = {
        {
            "circuit_result_object_package",
            "circuit_result_object_package",
            s_hala_circuit_result_object_pack_assets,
            4u,
            s_hala_circuit_workspace_required_objects,
            4u,
            s_hala_circuit_public_workflows,
            3u,
            "public_mainline",
        },
        {
            "netlist_solver_cache_package",
            "netlist_solver_cache_package",
            s_hala_circuit_netlist_solver_cache_pack_assets,
            5u,
            s_hala_circuit_workspace_required_objects,
            4u,
            s_hala_circuit_public_workflows,
            3u,
            "public_mainline",
        },
        {
            "industry_case_regression_sample_package",
            "industry_case_regression_sample_package",
            s_hala_circuit_regression_pack_assets,
            3u,
            s_hala_circuit_workspace_required_objects,
            4u,
            s_hala_circuit_public_workflows,
            3u,
            "public_mainline",
        },
    };

static const hala_circuit_workspace_acceptance_case_descriptor_t
    s_hala_circuit_workspace_acceptance_cases[3] = {
        {
            "teaching_voltage_divider_bundle",
            "schematic modeling teaching sample",
            "circuit_object_modeling_and_system_boundary_confirmation",
            "teaching_voltage_divider",
            "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
            0.9,
            0.99,
            0.6,
        },
        {
            "device_library_rc_filter_repro_bundle",
            "device library research reproduction sample",
            "device_and_netlist_asset_loading",
            "device_library_rc_filter_repro",
            "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
            0.9,
            0.99,
            0.6,
        },
        {
            "solver_condition_lc_startup_bundle",
            "solver strategy and operating condition sample",
            "solver_strategy_and_operating_condition_configuration",
            "solver_condition_lc_startup",
            "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
            0.9,
            0.99,
            0.6,
        },
    };

static const char* const s_hala_circuit_boundary_confirmation_rules[3] = {
    "every boundary port must bind to an existing net",
    "every net must have a stable boundary role",
    "every component refdes must be unique",
};

static const char* const s_hala_circuit_device_library_required_assets[3] = {
    "circuit_result_object_package/layout_record",
    "netlist_solver_cache_package/connection_topology_table",
    "circuit_result_object_package/explanation_card",
};

static const char* const s_hala_circuit_device_library_bridge_fields[3] = {
    "external_bridge_provider",
    "replacement_phase",
    "exit_condition",
};

static const char* const s_hala_circuit_solver_condition_required_outputs[2] = {
    "netlist_solver_cache_package/solver_condition_snapshot",
    "netlist_solver_cache_package/connection_topology_table",
};

static const char* const s_hala_circuit_solver_condition_required_diagnostics[2] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
};

static const char* const s_hala_circuit_solver_condition_promotion_candidates[3] = {
    "avx2_transient_small_signal_evaluation",
    "avx512_parameter_scan_and_monte_carlo_evaluation",
    "cuda_parameter_scan_and_waveform_postprocess_evaluation",
};

static int hala_circuit_bundle_entries_ready(const hala_circuit_bundle_t* bundle);
static int hala_circuit_bundle_entries_match(const hala_circuit_bundle_t* bundle);
static int hala_circuit_workspace_object_known(const char* object_id);
static int hala_circuit_workflow_known(const char* workflow_id);
static int hala_circuit_integration_target_known(const char* target);
static int hala_circuit_reference_profile_known(const char* reference_profile);
static void hala_circuit_workspace_route_add_tag(
    hala_circuit_workspace_route_t* route,
    const char* diagnostic_tag);
static int hala_circuit_workspace_route_complete(
    const hala_circuit_workspace_route_t* route);
static int hala_circuit_workspace_entry_find_route_contract(
    const hala_circuit_workspace_entry_t* entry,
    const char* route_id);
static int hala_circuit_workspace_entry_find_public_sample_package(
    const hala_circuit_workspace_entry_t* entry,
    const char* sample_id);
static int hala_circuit_workspace_entry_find_template_asset(
    const hala_circuit_workspace_entry_t* entry,
    const char* template_id);
static int hala_circuit_workspace_entry_find_integration_target(
    const hala_circuit_workspace_entry_t* entry,
    const char* target);
static int hala_circuit_public_sample_package_complete(
    const hala_circuit_public_sample_package_t* package);
static int hala_circuit_template_asset_complete(
    const hala_circuit_template_asset_t* asset);
static int hala_circuit_template_required_entries_complete(
    const hala_circuit_template_required_entries_t* entries);
static int hala_circuit_template_bridge_policy_complete(
    const hala_circuit_template_bridge_policy_t* policy);
static int hala_circuit_template_hardware_policy_complete(
    const hala_circuit_template_hardware_policy_t* policy);
static int hala_circuit_schematic_boundary_confirmation_contract_complete(
    const hala_circuit_schematic_boundary_confirmation_contract_t* contract);
static int hala_circuit_device_library_loading_contract_complete(
    const hala_circuit_device_library_loading_contract_t* contract);
static int hala_circuit_solver_condition_setup_contract_complete(
    const hala_circuit_solver_condition_setup_contract_t* contract);
static void hala_circuit_semantic_push_text(
    char items[][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* text);
static void hala_circuit_semantic_push_text_list(
    char items[][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* const* values,
    uint32_t value_count);
static void hala_circuit_semantic_push_long_text(
    char items[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* text);
static void hala_circuit_semantic_push_long_text_list(
    char items[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* const* values,
    uint32_t value_count);
static int hala_circuit_text_in_list(
    const char items[][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX],
    uint32_t count,
    const char* text);
static int hala_circuit_long_text_in_list(
    const char items[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t count,
    const char* text);
static int hala_circuit_stage_rank(const char* stage_name);
static int hala_circuit_commitment_level_known(const char* commitment);
static int hala_circuit_object_semantic_complete(
    const hala_circuit_formal_object_semantic_t* semantic);
static int hala_circuit_parameter_semantic_complete(
    const hala_circuit_parameter_semantic_t* semantic);
static int hala_circuit_result_rule_complete(
    const hala_circuit_result_interpretation_rule_t* rule);
static int hala_circuit_capability_commitment_complete(
    const hala_circuit_capability_commitment_t* commitment);
static int hala_circuit_alignment_entry_complete(
    const hala_circuit_alignment_entry_t* entry);
static int hala_circuit_shared_foundation_reuse_point_complete(
    const hala_circuit_shared_foundation_reuse_point_t* reuse_point);
static int hala_circuit_foundation_external_bridge_complete(
    const hala_circuit_foundation_external_bridge_t* bridge);
static int hala_circuit_find_alignment_entry(
    const hala_circuit_alignment_entry_t* entries,
    uint32_t count,
    const char* key);
static const hala_circuit_shared_foundation_reuse_point_t*
hala_circuit_find_shared_foundation_reuse_point(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* reuse_id);
static int hala_circuit_find_foundation_external_bridge(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* bridge_id);
static const hala_circuit_formal_object_semantic_t* hala_circuit_find_object_semantic(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* object_id);
static const hala_circuit_parameter_semantic_t* hala_circuit_find_parameter_semantic(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* family_id);
static const hala_circuit_result_interpretation_rule_t*
hala_circuit_find_result_rule(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* rule_id);
static const hala_circuit_capability_commitment_t* hala_circuit_find_capability_commitment(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* capability_id);
static hala_circuit_capability_commitment_t* hala_circuit_append_capability_commitment(
    hala_circuit_foundation_manifest_t* manifest,
    const char* capability_id,
    const char* summary,
    const char* commitment,
    const char* current_stage,
    const char* promotion_stage,
    const char* promotion_condition);
static hala_circuit_shared_foundation_reuse_point_t*
hala_circuit_append_shared_foundation_reuse_point(
    hala_circuit_foundation_manifest_t* manifest,
    const char* reuse_id,
    const char* foundation_owner,
    const char* alignment_key,
    const char* summary,
    const char* written_back_to);
static void hala_circuit_alignment_push(
    hala_circuit_alignment_entry_t* entries,
    uint32_t* count,
    uint32_t capacity,
    const char* key,
    const char* value);
static hala_status_t hala_circuit_build_foundation_alignment_contracts(
    hala_circuit_foundation_manifest_t* manifest);
static int hala_circuit_explanation_ready(const hala_circuit_explanation_card_t* card);
static int hala_circuit_external_reference_bridge_complete(
    const hala_circuit_external_reference_bridge_t* bridge);
static int hala_circuit_external_reference_exit_plan_find_bridge(
    const hala_circuit_external_reference_exit_plan_t* plan,
    const char* bridge_id);
static int hala_circuit_hardware_promotion_lane_complete(
    const hala_circuit_hardware_promotion_lane_t* lane);
static int hala_circuit_hardware_promotion_evaluation_find_lane(
    const hala_circuit_hardware_promotion_evaluation_t* evaluation,
    const char* lane_id);
static hala_status_t hala_circuit_emit_schematic_object_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report);
static hala_status_t hala_circuit_emit_topology_table_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report);
static hala_status_t hala_circuit_emit_layout_record_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report);
static hala_status_t hala_circuit_emit_explanation_card_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report);
static hala_status_t hala_circuit_emit_solver_condition_snapshot_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report);
static hala_status_t hala_circuit_emit_workspace_entry_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report);
static hala_status_t hala_circuit_emit_bundle_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report);
static hala_status_t hala_circuit_write_bundle_asset_document(
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report,
    const char* root_path,
    const char* asset_path,
    hala_circuit_bundle_asset_emit_fn emit_asset);
static hala_status_t hala_circuit_format_bundle_asset_document_json(
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report,
    hala_circuit_bundle_asset_emit_fn emit_asset,
    char** out_json,
    size_t* out_size);
static hala_status_t hala_circuit_bundle_export_precheck(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size);
static void hala_circuit_bundle_collect_acceptance_report(
    const hala_circuit_bundle_t* bundle,
    hala_circuit_acceptance_report_t* report);
static hala_status_t hala_circuit_format_regression_sample_asset_path(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size);
static hala_status_t hala_circuit_get_expected_bridge_replacement_phase(
    char* buffer,
    size_t buffer_size);
static hala_status_t hala_circuit_build_teaching_voltage_divider_sample_internal(
    hala_circuit_bundle_t* bundle);
static hala_status_t hala_circuit_build_device_library_rc_filter_repro_sample_internal(
    hala_circuit_bundle_t* bundle);
static hala_status_t hala_circuit_build_solver_condition_lc_startup_sample_internal(
    hala_circuit_bundle_t* bundle);
static hala_status_t hala_circuit_build_public_sample_by_id(
    const char* sample_id,
    hala_circuit_bundle_t* bundle);
static hala_status_t hala_circuit_get_current_directory(char* buffer, size_t capacity);
static int hala_circuit_trim_path_to_parent(char* path);
static hala_status_t hala_circuit_join_path(
    char* out_path,
    size_t out_capacity,
    const char* left,
    const char* right);
static int hala_circuit_path_exists(const char* path);
static hala_status_t hala_circuit_resolve_project_root_from_base(
    char* base_path,
    char* out_root,
    size_t out_capacity);
static hala_status_t hala_circuit_locate_project_root(
    char* out_root,
    size_t out_capacity);
static uint32_t hala_circuit_sha256_rotr32(uint32_t value, uint32_t shift);
static void hala_circuit_sha256_hex(
    const void* data,
    size_t size,
    char digest_hex[65]);
static hala_status_t hala_circuit_read_binary_file(
    const char* path,
    uint8_t** out_bytes,
    size_t* out_size);
static const hala_circuit_asset_entry_t* hala_circuit_find_asset_entry(
    const char* asset_name);
static hala_status_t hala_circuit_resolve_runtime_asset_path(
    const char* asset_path,
    char* out_path,
    size_t out_capacity);
static hala_status_t hala_circuit_resolve_asset_path_from_root(
    const char* root_path,
    const char* asset_path,
    char* out_path,
    size_t out_capacity);
static hala_status_t hala_circuit_create_directory(const char* path);
static hala_status_t hala_circuit_ensure_directory_tree(const char* path);
static void hala_circuit_json_writer_init(
    hala_circuit_json_writer_t* writer,
    char* buffer,
    size_t capacity);
static void hala_circuit_json_append_text(
    hala_circuit_json_writer_t* writer,
    const char* text);
static void hala_circuit_json_append_char(
    hala_circuit_json_writer_t* writer,
    char value);
static void hala_circuit_json_append_indent(
    hala_circuit_json_writer_t* writer,
    uint32_t indent_level);
static void hala_circuit_json_append_json_string(
    hala_circuit_json_writer_t* writer,
    const char* text);
static void hala_circuit_json_append_key(
    hala_circuit_json_writer_t* writer,
    uint32_t indent_level,
    const char* key);
static hala_status_t hala_circuit_json_finalize(
    hala_circuit_json_writer_t* writer,
    size_t* out_size);
static void hala_circuit_json_write_text_list(
    hala_circuit_json_writer_t* writer,
    const char items[][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX],
    uint32_t count,
    uint32_t indent_level);
static void hala_circuit_json_write_long_text_list(
    hala_circuit_json_writer_t* writer,
    const char items[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t count,
    uint32_t indent_level);
static hala_status_t hala_circuit_json_write_file_bytes(
    const char* path,
    const char* text,
    size_t length);
static int hala_circuit_workspace_route_carries_required_objects(
    const hala_circuit_workspace_route_t* route);
static const hala_circuit_workspace_route_t* hala_circuit_workspace_find_route_by_target(
    const hala_circuit_workspace_entry_t* entry,
    const char* target);
static int hala_circuit_workspace_has_public_sample_for_workflow(
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id);
static int hala_circuit_workspace_has_public_template_for_workflow(
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id);
static uint32_t hala_circuit_workspace_sample_count_for_workflow(
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id);
static uint32_t hala_circuit_workspace_template_count_for_workflow(
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id);
static uint32_t hala_circuit_workspace_acceptance_case_count_for_workflow(
    const char* workflow_id);
static int hala_circuit_workspace_workflow_derived_output_has_deliverable(
    const char* workflow_id,
    const char* asset_path);
static uint32_t hala_circuit_workspace_workflow_derived_output_deliverable_count(
    const hala_circuit_workspace_workflow_descriptor_t* workflow);
static hala_status_t hala_circuit_workspace_collect_asset_inventory(
    hala_circuit_workspace_asset_status_t* statuses,
    uint32_t capacity,
    uint32_t* out_missing_asset_count);
static void hala_circuit_foundation_asset_status_add_drift_field(
    hala_circuit_foundation_asset_status_t* status,
    const char* drift_field);
static void hala_circuit_foundation_asset_sync_report_add_path(
    char entries[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* path);
static void hala_circuit_foundation_asset_sync_report_add_diagnostic(
    hala_circuit_foundation_asset_sync_report_t* report,
    const char* code,
    const char* severity,
    const char* message);
static hala_status_t hala_circuit_export_workspace_entry_asset_json(
    char* buffer,
    size_t buffer_size,
    size_t* out_size);
static hala_status_t hala_circuit_copy_text_without_cr(
    const char* source,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);
static hala_status_t hala_circuit_strip_workspace_self_inventory_entry(
    const char* source,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);
static int hala_circuit_foundation_asset_text_matches_expected(
    const char* asset_name,
    const char* expected_text,
    const char* actual_text);
static hala_status_t hala_circuit_workspace_prepare_acceptance_evaluation(
    const hala_circuit_workspace_entry_t* entry,
    hala_circuit_workspace_case_report_t* case_reports,
    uint32_t case_report_capacity,
    hala_circuit_workspace_acceptance_summary_t* summary);
static void hala_circuit_foundation_freeze_gate_report_add_failure(
    hala_circuit_foundation_freeze_gate_report_t* report,
    const char* gate_id);
static void hala_circuit_foundation_freeze_gate_report_add_diagnostic(
    hala_circuit_foundation_freeze_gate_report_t* report,
    const char* code,
    const char* severity,
    const char* message);

HALA_EXPORT hala_status_t hala_circuit_schematic_object_init(
    hala_circuit_schematic_object_t* object,
    hala_pool_t* pool,
    const char* object_id,
    const char* display_name,
    uint32_t component_capacity,
    uint32_t net_capacity,
    uint32_t boundary_port_capacity) {
    HALA_CHECK_PTR(object);
    memset(object, 0, sizeof(*object));
    object->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
    object->pool = pool;
    object->component_capacity = component_capacity;
    object->net_capacity = net_capacity;
    object->boundary_port_capacity = boundary_port_capacity;
    hala_circuit_copy_text(object->object_id, sizeof(object->object_id), object_id);
    hala_circuit_copy_text(object->display_name, sizeof(object->display_name), display_name);
    hala_circuit_copy_text(object->schema_version, sizeof(object->schema_version), "hala.circuit.schematic.v1");
    hala_circuit_copy_text(object->stage_name, sizeof(object->stage_name), "foundation_frozen");
    hala_circuit_copy_text(object->source_format, sizeof(object->source_format), "hala.circuit.Circuit");
    hala_circuit_copy_text(object->workspace_entry, sizeof(object->workspace_entry), "hala.workspace.schematic");
    hala_circuit_copy_text(object->project_entry, sizeof(object->project_entry), "hala.project.circuit");
    hala_circuit_copy_text(object->solver_entry, sizeof(object->solver_entry), "hala.circuit.solver.config");
    object->revision = 1u;

    if (component_capacity > 0u) {
        object->components = (hala_circuit_component_record_t*)hala_circuit_alloc_block(
            pool, component_capacity, sizeof(*object->components));
        HALA_CHECK_ALLOC(object->components);
    }
    if (net_capacity > 0u) {
        object->nets = (hala_circuit_net_record_t*)hala_circuit_alloc_block(
            pool, net_capacity, sizeof(*object->nets));
        HALA_CHECK_ALLOC(object->nets);
    }
    if (boundary_port_capacity > 0u) {
        object->boundary_ports = (hala_circuit_boundary_port_t*)hala_circuit_alloc_block(
            pool, boundary_port_capacity, sizeof(*object->boundary_ports));
        HALA_CHECK_ALLOC(object->boundary_ports);
    }
    return HALA_OK;
}

HALA_EXPORT void hala_circuit_schematic_object_destroy(
    hala_circuit_schematic_object_t* object) {
    if (object == NULL) {
        return;
    }
    hala_circuit_free_block(object->pool, object->components);
    hala_circuit_free_block(object->pool, object->nets);
    hala_circuit_free_block(object->pool, object->boundary_ports);
    memset(object, 0, sizeof(*object));
}

HALA_EXPORT hala_status_t hala_circuit_schematic_object_add_net(
    hala_circuit_schematic_object_t* object,
    const char* name,
    const char* kind,
    const char* boundary_role) {
    hala_circuit_net_record_t* net;
    HALA_CHECK_PTR(object);
    HALA_CHECK_ARG(!hala_circuit_text_empty(name));
    HALA_CHECK_ARG(object->net_count < object->net_capacity);
    HALA_CHECK_ARG(hala_circuit_schematic_find_net(object, name) < 0);
    net = &object->nets[object->net_count++];
    hala_circuit_copy_text(net->name, sizeof(net->name), name);
    hala_circuit_copy_text(net->kind, sizeof(net->kind), kind != NULL ? kind : "signal");
    hala_circuit_copy_text(
        net->boundary_role,
        sizeof(net->boundary_role),
        boundary_role != NULL ? boundary_role : "internal");
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_schematic_object_add_component(
    hala_circuit_schematic_object_t* object,
    const char* refdes,
    const char* kind,
    const char* model_card,
    const char* const* net_names,
    uint32_t terminal_count,
    uint32_t flags,
    uint32_t* out_component_index) {
    hala_circuit_component_record_t* component;
    uint32_t terminal;
    HALA_CHECK_PTR(object);
    HALA_CHECK_PTR(net_names);
    HALA_CHECK_ARG(!hala_circuit_text_empty(refdes));
    HALA_CHECK_ARG(!hala_circuit_text_empty(kind));
    HALA_CHECK_ARG(terminal_count > 0u);
    HALA_CHECK_ARG(terminal_count <= HALA_CIRCUIT_SCHEMATIC_TERMINAL_MAX);
    HALA_CHECK_ARG(object->component_count < object->component_capacity);
    HALA_CHECK_ARG(hala_circuit_schematic_find_component(object, refdes) < 0);

    component = &object->components[object->component_count];
    memset(component, 0, sizeof(*component));
    hala_circuit_copy_text(component->refdes, sizeof(component->refdes), refdes);
    hala_circuit_copy_text(component->kind, sizeof(component->kind), kind);
    hala_circuit_copy_text(component->model_card, sizeof(component->model_card), model_card);
    component->terminal_count = terminal_count;
    component->flags = flags;
    for (terminal = 0u; terminal < terminal_count; ++terminal) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(net_names[terminal]));
        hala_circuit_copy_text(
            component->net_names[terminal],
            sizeof(component->net_names[terminal]),
            net_names[terminal]);
    }

    if (out_component_index != NULL) {
        *out_component_index = object->component_count;
    }
    ++object->component_count;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_schematic_object_add_parameter(
    hala_circuit_schematic_object_t* object,
    uint32_t component_index,
    const char* key,
    double value,
    const char* unit) {
    hala_circuit_component_record_t* component;
    hala_circuit_parameter_t* parameter;
    HALA_CHECK_PTR(object);
    HALA_CHECK_ARG(component_index < object->component_count);
    HALA_CHECK_ARG(!hala_circuit_text_empty(key));
    HALA_CHECK_ARG(isfinite(value));
    component = &object->components[component_index];
    HALA_CHECK_ARG(component->parameter_count < HALA_CIRCUIT_SCHEMATIC_PARAMETER_MAX);
    parameter = &component->parameters[component->parameter_count++];
    hala_circuit_copy_text(parameter->key, sizeof(parameter->key), key);
    hala_circuit_copy_text(parameter->unit, sizeof(parameter->unit), unit);
    parameter->value = value;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_schematic_object_add_boundary_port(
    hala_circuit_schematic_object_t* object,
    const char* name,
    const char* net_name,
    const char* role,
    hala_circuit_port_direction_t direction) {
    hala_circuit_boundary_port_t* port;
    HALA_CHECK_PTR(object);
    HALA_CHECK_ARG(!hala_circuit_text_empty(name));
    HALA_CHECK_ARG(!hala_circuit_text_empty(net_name));
    HALA_CHECK_ARG(object->boundary_port_count < object->boundary_port_capacity);
    HALA_CHECK_ARG(hala_circuit_schematic_find_boundary_port(object, name) < 0);
    port = &object->boundary_ports[object->boundary_port_count++];
    hala_circuit_copy_text(port->name, sizeof(port->name), name);
    hala_circuit_copy_text(port->net_name, sizeof(port->net_name), net_name);
    hala_circuit_copy_text(port->role, sizeof(port->role), role != NULL ? role : "system_boundary");
    port->direction = direction;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_schematic_object_validate(
    const hala_circuit_schematic_object_t* object) {
    uint32_t i;
    HALA_CHECK_PTR(object);
    HALA_CHECK_ARG(!hala_circuit_text_empty(object->object_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(object->display_name));
    HALA_CHECK_ARG(!hala_circuit_text_empty(object->schema_version));
    HALA_CHECK_ARG(!hala_circuit_text_empty(object->stage_name));
    HALA_CHECK_ARG(!hala_circuit_text_empty(object->source_format));
    HALA_CHECK_ARG(!hala_circuit_text_empty(object->workspace_entry));
    HALA_CHECK_ARG(!hala_circuit_text_empty(object->project_entry));
    HALA_CHECK_ARG(!hala_circuit_text_empty(object->solver_entry));
    HALA_CHECK_ARG(object->component_count > 0u);
    HALA_CHECK_ARG(object->net_count > 0u);
    HALA_CHECK_ARG(object->boundary_port_count > 0u);
    for (i = 0u; i < object->net_count; ++i) {
        uint32_t j;
        HALA_CHECK_ARG(!hala_circuit_text_empty(object->nets[i].name));
        HALA_CHECK_ARG(!hala_circuit_text_empty(object->nets[i].kind));
        HALA_CHECK_ARG(!hala_circuit_text_empty(object->nets[i].boundary_role));
        for (j = i + 1u; j < object->net_count; ++j) {
            HALA_CHECK_ARG(strcmp(object->nets[i].name, object->nets[j].name) != 0);
        }
    }
    for (i = 0u; i < object->component_count; ++i) {
        uint32_t terminal;
        uint32_t j;
        const hala_circuit_component_record_t* component = &object->components[i];
        HALA_CHECK_ARG(!hala_circuit_text_empty(component->refdes));
        HALA_CHECK_ARG(!hala_circuit_text_empty(component->kind));
        HALA_CHECK_ARG(component->terminal_count > 0u);
        HALA_CHECK_ARG(hala_circuit_component_has_finite_parameters(component));
        HALA_CHECK_ARG(hala_circuit_component_has_frozen_primary_parameter(component));
        for (j = i + 1u; j < object->component_count; ++j) {
            HALA_CHECK_ARG(strcmp(component->refdes, object->components[j].refdes) != 0);
        }
        for (terminal = 0u; terminal < component->terminal_count; ++terminal) {
            HALA_CHECK_ARG(hala_circuit_schematic_find_net(object, component->net_names[terminal]) >= 0);
        }
    }
    for (i = 0u; i < object->boundary_port_count; ++i) {
        uint32_t j;
        HALA_CHECK_ARG(!hala_circuit_text_empty(object->boundary_ports[i].name));
        HALA_CHECK_ARG(!hala_circuit_text_empty(object->boundary_ports[i].role));
        for (j = i + 1u; j < object->boundary_port_count; ++j) {
            HALA_CHECK_ARG(strcmp(object->boundary_ports[i].name, object->boundary_ports[j].name) != 0);
        }
        HALA_CHECK_ARG(hala_circuit_schematic_find_net(object, object->boundary_ports[i].net_name) >= 0);
    }
    return HALA_OK;
}

static hala_status_t hala_circuit_copy_node_names(
    const hala_circuit_schematic_object_t* object,
    hala_circuit_topology_table_t* topology) {
    uint32_t i;
    topology->node_names = (char (*)[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX])hala_circuit_alloc_block(
        topology->pool, object->net_count, sizeof(*topology->node_names));
    HALA_CHECK_ALLOC(topology->node_names);
    for (i = 0u; i < object->net_count; ++i) {
        hala_circuit_copy_text(
            topology->node_names[i],
            HALA_CIRCUIT_SCHEMATIC_TEXT_MAX,
            object->nets[i].name);
    }
    return HALA_OK;
}

static hala_status_t hala_circuit_build_branches(
    const hala_circuit_schematic_object_t* object,
    hala_circuit_topology_table_t* topology,
    uint32_t branch_capacity) {
    uint32_t i;
    uint32_t branch_index = 0u;
    topology->branches = (hala_circuit_topology_branch_t*)hala_circuit_alloc_block(
        topology->pool, branch_capacity, sizeof(*topology->branches));
    HALA_CHECK_ALLOC(topology->branches);

    for (i = 0u; i < object->component_count; ++i) {
        const hala_circuit_component_record_t* component = &object->components[i];
        uint32_t terminal;
        uint32_t branch_count = component->terminal_count > 1u ? component->terminal_count - 1u : 1u;
        int source_index = hala_circuit_schematic_find_net(object, component->net_names[0]);
        if (source_index < 0) {
            return HALA_ERR_INDEX;
        }
        for (terminal = 0u; terminal < branch_count; ++terminal) {
            int target_index;
            hala_circuit_topology_branch_t* branch = &topology->branches[branch_index];
            uint32_t target_terminal = component->terminal_count > 1u ? terminal + 1u : 0u;
            target_index = hala_circuit_schematic_find_net(object, component->net_names[target_terminal]);
            if (target_index < 0) {
                return HALA_ERR_INDEX;
            }
            snprintf(branch->branch_id, HALA_CIRCUIT_SCHEMATIC_TEXT_MAX, "%s_%u",
                     component->refdes, terminal);
            hala_circuit_copy_text(branch->component_ref, sizeof(branch->component_ref), component->refdes);
            branch->source_node_index = (uint32_t)source_index;
            branch->target_node_index = (uint32_t)target_index;
            branch->nominal_weight = 1.0;
            if (component->parameter_count > 0u && isfinite(component->parameters[0].value)) {
                branch->nominal_weight = fabs(component->parameters[0].value);
            }
            ++branch_index;
        }
    }
    topology->branch_count = branch_index;
    return HALA_OK;
}

static hala_status_t hala_circuit_build_adjacency(
    hala_circuit_topology_table_t* topology) {
    uint32_t i;
    uint32_t total_adjacency = topology->branch_count * 2u;
    uint32_t filled_edges = 0u;
    uint32_t* degrees;

    topology->adjacency_offsets = (uint32_t*)hala_circuit_alloc_block(
        topology->pool, topology->node_count + 1u, sizeof(*topology->adjacency_offsets));
    HALA_CHECK_ALLOC(topology->adjacency_offsets);
    topology->adjacency_indices = (uint32_t*)hala_circuit_alloc_block(
        topology->pool, total_adjacency, sizeof(*topology->adjacency_indices));
    HALA_CHECK_ALLOC(topology->adjacency_indices);
    topology->adjacency_branch_indices = (uint32_t*)hala_circuit_alloc_block(
        topology->pool, total_adjacency, sizeof(*topology->adjacency_branch_indices));
    HALA_CHECK_ALLOC(topology->adjacency_branch_indices);

    degrees = (uint32_t*)hala_circuit_alloc_zero_block(topology->pool, topology->node_count, sizeof(*degrees));
    HALA_CHECK_ALLOC(degrees);

    for (i = 0u; i < topology->branch_count; ++i) {
        const hala_circuit_topology_branch_t* branch = &topology->branches[i];
        ++degrees[branch->source_node_index];
        ++degrees[branch->target_node_index];
    }

    topology->adjacency_offsets[0] = 0u;
    for (i = 0u; i < topology->node_count; ++i) {
        topology->adjacency_offsets[i + 1u] = topology->adjacency_offsets[i] + degrees[i];
        degrees[i] = topology->adjacency_offsets[i];
    }

    for (i = 0u; i < topology->branch_count; ++i) {
        const hala_circuit_topology_branch_t* branch = &topology->branches[i];
        uint32_t source_slot = degrees[branch->source_node_index]++;
        uint32_t target_slot = degrees[branch->target_node_index]++;
        topology->adjacency_indices[source_slot] = branch->target_node_index;
        topology->adjacency_branch_indices[source_slot] = i;
        topology->adjacency_indices[target_slot] = branch->source_node_index;
        topology->adjacency_branch_indices[target_slot] = i;
        filled_edges += 2u;
    }

    hala_circuit_free_block(topology->pool, degrees);
    return filled_edges == total_adjacency ? HALA_OK : HALA_ERR_INTERNAL;
}

static uint32_t hala_circuit_count_connected_groups(
    const hala_circuit_topology_table_t* topology) {
    uint32_t i;
    uint32_t groups = 0u;
    uint32_t* queue;
    uint8_t* visited;

    if (topology->node_count == 0u) {
        return 0u;
    }

    queue = (uint32_t*)hala_circuit_alloc_zero_block(topology->pool, topology->node_count, sizeof(*queue));
    visited = (uint8_t*)hala_circuit_alloc_zero_block(topology->pool, topology->node_count, sizeof(*visited));
    if (queue == NULL || visited == NULL) {
        hala_circuit_free_block(topology->pool, queue);
        hala_circuit_free_block(topology->pool, visited);
        return topology->node_count;
    }

    for (i = 0u; i < topology->node_count; ++i) {
        if (visited[i] != 0u) {
            continue;
        }
        {
            uint32_t head = 0u;
            uint32_t tail = 0u;
            visited[i] = 1u;
            queue[tail++] = i;
            ++groups;
            while (head < tail) {
                uint32_t node = queue[head++];
                uint32_t edge;
                for (edge = topology->adjacency_offsets[node];
                     edge < topology->adjacency_offsets[node + 1u];
                     ++edge) {
                    uint32_t next = topology->adjacency_indices[edge];
                    if (visited[next] == 0u) {
                        visited[next] = 1u;
                        queue[tail++] = next;
                    }
                }
            }
        }
    }

    hala_circuit_free_block(topology->pool, queue);
    hala_circuit_free_block(topology->pool, visited);
    return groups;
}

HALA_EXPORT hala_status_t hala_circuit_topology_table_build(
    const hala_circuit_schematic_object_t* object,
    hala_pool_t* pool,
    hala_circuit_topology_table_t* topology) {
    uint32_t i;
    uint32_t branch_capacity = 0u;
    HALA_CHECK_PTR(object);
    HALA_CHECK_PTR(topology);
    HALA_CHECK(hala_circuit_schematic_object_validate(object));
    memset(topology, 0, sizeof(*topology));
    topology->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
    topology->pool = pool;
    hala_circuit_copy_text(
        topology->schema_version,
        sizeof(topology->schema_version),
        "hala.circuit.schematic.v1");
    topology->node_count = object->net_count;
    for (i = 0u; i < object->component_count; ++i) {
        const hala_circuit_component_record_t* component = &object->components[i];
        branch_capacity += component->terminal_count > 1u ? component->terminal_count - 1u : 1u;
    }
    HALA_CHECK(hala_circuit_copy_node_names(object, topology));
    HALA_CHECK(hala_circuit_build_branches(object, topology, branch_capacity));
    HALA_CHECK(hala_circuit_build_adjacency(topology));
    topology->connected_group_count = hala_circuit_count_connected_groups(topology);
    return HALA_OK;
}

HALA_EXPORT void hala_circuit_topology_table_destroy(
    hala_circuit_topology_table_t* topology) {
    if (topology == NULL) {
        return;
    }
    hala_circuit_free_block(topology->pool, topology->node_names);
    hala_circuit_free_block(topology->pool, topology->branches);
    hala_circuit_free_block(topology->pool, topology->adjacency_offsets);
    hala_circuit_free_block(topology->pool, topology->adjacency_indices);
    hala_circuit_free_block(topology->pool, topology->adjacency_branch_indices);
    memset(topology, 0, sizeof(*topology));
}

HALA_EXPORT hala_status_t hala_circuit_layout_record_init(
    hala_circuit_layout_record_t* layout,
    hala_pool_t* pool,
    const char* layout_id,
    const char* sheet_name,
    double sheet_width_mm,
    double sheet_height_mm,
    double grid_x_mm,
    double grid_y_mm,
    uint32_t placement_capacity,
    uint32_t wire_capacity,
    uint32_t annotation_capacity) {
    HALA_CHECK_PTR(layout);
    HALA_CHECK_ARG(sheet_width_mm > 0.0);
    HALA_CHECK_ARG(sheet_height_mm > 0.0);
    HALA_CHECK_ARG(grid_x_mm > 0.0);
    HALA_CHECK_ARG(grid_y_mm > 0.0);
    memset(layout, 0, sizeof(*layout));
    layout->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
    layout->pool = pool;
    hala_circuit_copy_text(layout->layout_id, sizeof(layout->layout_id), layout_id);
    hala_circuit_copy_text(
        layout->schema_version,
        sizeof(layout->schema_version),
        "hala.circuit.schematic.v1");
    hala_circuit_copy_text(layout->sheet_name, sizeof(layout->sheet_name), sheet_name);
    layout->sheet_width_mm = sheet_width_mm;
    layout->sheet_height_mm = sheet_height_mm;
    layout->grid_x_mm = grid_x_mm;
    layout->grid_y_mm = grid_y_mm;
    layout->placement_capacity = placement_capacity;
    layout->wire_capacity = wire_capacity;
    layout->annotation_capacity = annotation_capacity;
    if (placement_capacity > 0u) {
        layout->placements = (hala_circuit_layout_placement_t*)hala_circuit_alloc_block(
            pool, placement_capacity, sizeof(*layout->placements));
        HALA_CHECK_ALLOC(layout->placements);
    }
    if (wire_capacity > 0u) {
        layout->wires = (hala_circuit_layout_wire_t*)hala_circuit_alloc_block(
            pool, wire_capacity, sizeof(*layout->wires));
        HALA_CHECK_ALLOC(layout->wires);
    }
    if (annotation_capacity > 0u) {
        layout->annotations = (hala_circuit_layout_annotation_t*)hala_circuit_alloc_block(
            pool, annotation_capacity, sizeof(*layout->annotations));
        HALA_CHECK_ALLOC(layout->annotations);
    }
    return HALA_OK;
}

HALA_EXPORT void hala_circuit_layout_record_destroy(
    hala_circuit_layout_record_t* layout) {
    if (layout == NULL) {
        return;
    }
    hala_circuit_free_block(layout->pool, layout->placements);
    hala_circuit_free_block(layout->pool, layout->wires);
    hala_circuit_free_block(layout->pool, layout->annotations);
    memset(layout, 0, sizeof(*layout));
}

HALA_EXPORT hala_status_t hala_circuit_layout_record_add_placement(
    hala_circuit_layout_record_t* layout,
    const char* refdes,
    const char* symbol_name,
    double x_mm,
    double y_mm,
    double rotation_deg,
    uint32_t mirrored) {
    hala_circuit_layout_placement_t* placement;
    HALA_CHECK_PTR(layout);
    HALA_CHECK_ARG(!hala_circuit_text_empty(refdes));
    HALA_CHECK_ARG(!hala_circuit_text_empty(symbol_name));
    HALA_CHECK_ARG(layout->placement_count < layout->placement_capacity);
    placement = &layout->placements[layout->placement_count++];
    hala_circuit_copy_text(placement->refdes, sizeof(placement->refdes), refdes);
    hala_circuit_copy_text(placement->symbol_name, sizeof(placement->symbol_name), symbol_name);
    hala_circuit_copy_text(placement->sheet_name, sizeof(placement->sheet_name), layout->sheet_name);
    placement->x_mm = x_mm;
    placement->y_mm = y_mm;
    placement->rotation_deg = rotation_deg;
    placement->mirrored = mirrored;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_layout_record_add_wire(
    hala_circuit_layout_record_t* layout,
    const char* net_name,
    double x0_mm,
    double y0_mm,
    double x1_mm,
    double y1_mm) {
    hala_circuit_layout_wire_t* wire;
    HALA_CHECK_PTR(layout);
    HALA_CHECK_ARG(!hala_circuit_text_empty(net_name));
    HALA_CHECK_ARG(layout->wire_count < layout->wire_capacity);
    wire = &layout->wires[layout->wire_count++];
    hala_circuit_copy_text(wire->net_name, sizeof(wire->net_name), net_name);
    hala_circuit_copy_text(wire->sheet_name, sizeof(wire->sheet_name), layout->sheet_name);
    wire->x0_mm = x0_mm;
    wire->y0_mm = y0_mm;
    wire->x1_mm = x1_mm;
    wire->y1_mm = y1_mm;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_layout_record_add_annotation(
    hala_circuit_layout_record_t* layout,
    const char* label,
    double x_mm,
    double y_mm) {
    hala_circuit_layout_annotation_t* annotation;
    HALA_CHECK_PTR(layout);
    HALA_CHECK_ARG(!hala_circuit_text_empty(label));
    HALA_CHECK_ARG(layout->annotation_count < layout->annotation_capacity);
    annotation = &layout->annotations[layout->annotation_count++];
    hala_circuit_copy_text(annotation->label, sizeof(annotation->label), label);
    hala_circuit_copy_text(annotation->sheet_name, sizeof(annotation->sheet_name), layout->sheet_name);
    annotation->x_mm = x_mm;
    annotation->y_mm = y_mm;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_layout_record_validate(
    const hala_circuit_schematic_object_t* object,
    const hala_circuit_layout_record_t* layout) {
    uint32_t i;
    HALA_CHECK_PTR(object);
    HALA_CHECK_PTR(layout);
    HALA_CHECK_ARG(!hala_circuit_text_empty(layout->schema_version));
    HALA_CHECK_ARG(strcmp(layout->schema_version, object->schema_version) == 0);
    HALA_CHECK_ARG(!hala_circuit_text_empty(layout->layout_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(layout->sheet_name));
    HALA_CHECK_ARG(layout->sheet_width_mm > 0.0);
    HALA_CHECK_ARG(layout->sheet_height_mm > 0.0);
    HALA_CHECK_ARG(layout->grid_x_mm > 0.0);
    HALA_CHECK_ARG(layout->grid_y_mm > 0.0);
    HALA_CHECK_ARG(layout->placement_count > 0u);
    HALA_CHECK_ARG(layout->wire_count > 0u);
    HALA_CHECK_ARG(layout->placement_count == object->component_count);
    for (i = 0u; i < layout->placement_count; ++i) {
        uint32_t component_index;
        int found = 0;
        for (component_index = 0u; component_index < object->component_count; ++component_index) {
            if (strcmp(layout->placements[i].refdes, object->components[component_index].refdes) == 0) {
                found = 1;
                break;
            }
        }
        HALA_CHECK_ARG(found);
    }
    for (i = 0u; i < layout->wire_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_schematic_find_net(object, layout->wires[i].net_name) >= 0);
    }
    for (i = 0u; i < object->net_count; ++i) {
        uint32_t wire_index;
        int found = 0;
        for (wire_index = 0u; wire_index < layout->wire_count; ++wire_index) {
            if (strcmp(object->nets[i].name, layout->wires[wire_index].net_name) == 0) {
                found = 1;
                break;
            }
        }
        HALA_CHECK_ARG(found);
    }
    return HALA_OK;
}

HALA_EXPORT void hala_circuit_explanation_card_init(
    hala_circuit_explanation_card_t* card,
    const char* card_id,
    const char* title,
    const char* summary) {
    if (card == NULL) {
        return;
    }
    memset(card, 0, sizeof(*card));
    card->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
    hala_circuit_copy_text(card->card_id, sizeof(card->card_id), card_id);
    hala_circuit_copy_text(
        card->schema_version,
        sizeof(card->schema_version),
        "hala.circuit.schematic.v1");
    hala_circuit_copy_text(card->title, sizeof(card->title), title);
    hala_circuit_copy_text(card->summary, sizeof(card->summary), summary);
    hala_circuit_copy_text(card->migration_reference, sizeof(card->migration_reference), "LTspice");
    hala_circuit_copy_text(card->benchmark_reference_a, sizeof(card->benchmark_reference_a), "PSpice");
    hala_circuit_copy_text(card->benchmark_reference_b, sizeof(card->benchmark_reference_b), "MATLAB Simscape Electrical");
}

HALA_EXPORT hala_status_t hala_circuit_explanation_card_add_public_promise(
    hala_circuit_explanation_card_t* card,
    const char* text) {
    HALA_CHECK_PTR(card);
    HALA_CHECK_ARG(!hala_circuit_text_empty(text));
    HALA_CHECK_ARG(card->public_promise_count < HALA_CIRCUIT_EXPLANATION_PROMISE_MAX);
    hala_circuit_copy_text(
        card->public_promises[card->public_promise_count++],
        HALA_CIRCUIT_SCHEMATIC_TEXT_MAX,
        text);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_explanation_card_add_internal_only(
    hala_circuit_explanation_card_t* card,
    const char* text) {
    HALA_CHECK_PTR(card);
    HALA_CHECK_ARG(!hala_circuit_text_empty(text));
    HALA_CHECK_ARG(card->internal_only_count < HALA_CIRCUIT_EXPLANATION_PROMISE_MAX);
    hala_circuit_copy_text(
        card->internal_only[card->internal_only_count++],
        HALA_CIRCUIT_SCHEMATIC_TEXT_MAX,
        text);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_explanation_card_add_note(
    hala_circuit_explanation_card_t* card,
    const char* text) {
    HALA_CHECK_PTR(card);
    HALA_CHECK_ARG(!hala_circuit_text_empty(text));
    HALA_CHECK_ARG(card->note_count < HALA_CIRCUIT_EXPLANATION_NOTE_MAX);
    hala_circuit_copy_text(
        card->notes[card->note_count++],
        HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX,
        text);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_explanation_card_validate(
    const hala_circuit_explanation_card_t* card) {
    uint32_t i;
    int has_pspice = 0;
    int has_simscape = 0;
    char expected_bridge_phase[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];

    HALA_CHECK_PTR(card);
    memset(expected_bridge_phase, 0, sizeof(expected_bridge_phase));
    HALA_CHECK_ARG(!hala_circuit_text_empty(card->card_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(card->schema_version));
    HALA_CHECK_ARG(!hala_circuit_text_empty(card->title));
    HALA_CHECK_ARG(!hala_circuit_text_empty(card->summary));
    HALA_CHECK_ARG(!hala_circuit_text_empty(card->migration_reference));
    HALA_CHECK_ARG(card->public_promise_count > 0u &&
                   card->public_promise_count <= HALA_CIRCUIT_EXPLANATION_PROMISE_MAX);
    HALA_CHECK_ARG(card->internal_only_count <= HALA_CIRCUIT_EXPLANATION_PROMISE_MAX);
    HALA_CHECK_ARG(card->note_count <= HALA_CIRCUIT_EXPLANATION_NOTE_MAX);

    for (i = 0u; i < card->public_promise_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(card->public_promises[i]));
    }
    for (i = 0u; i < card->internal_only_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(card->internal_only[i]));
    }
    for (i = 0u; i < card->note_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(card->notes[i]));
    }

    has_pspice =
        strcmp(card->benchmark_reference_a, "PSpice") == 0 ||
        strcmp(card->benchmark_reference_b, "PSpice") == 0;
    has_simscape =
        strcmp(card->benchmark_reference_a, "MATLAB Simscape Electrical") == 0 ||
        strcmp(card->benchmark_reference_b, "MATLAB Simscape Electrical") == 0;
    HALA_CHECK_ARG(has_pspice);
    HALA_CHECK_ARG(has_simscape);

    if (!hala_circuit_text_empty(card->external_bridge_provider)) {
        HALA_CHECK(hala_circuit_get_expected_bridge_replacement_phase(
            expected_bridge_phase,
            sizeof(expected_bridge_phase)));
        HALA_CHECK_ARG(!hala_circuit_text_empty(expected_bridge_phase));
        HALA_CHECK_ARG(hala_circuit_stage_rank(card->replacement_phase) >= 0);
        HALA_CHECK_ARG(strcmp(card->replacement_phase, expected_bridge_phase) == 0);
        HALA_CHECK_ARG(!hala_circuit_text_empty(card->exit_condition));
    } else {
        HALA_CHECK_ARG(hala_circuit_text_empty(card->replacement_phase));
        HALA_CHECK_ARG(hala_circuit_text_empty(card->exit_condition));
    }
    return HALA_OK;
}

HALA_EXPORT void hala_circuit_bundle_init(
    hala_circuit_bundle_t* bundle) {
    if (bundle == NULL) {
        return;
    }
    memset(bundle, 0, sizeof(*bundle));
    hala_circuit_copy_text(
        bundle->result_object_package,
        sizeof(bundle->result_object_package),
        "circuit_result_object_package");
    hala_circuit_copy_text(
        bundle->netlist_cache_package,
        sizeof(bundle->netlist_cache_package),
        "netlist_solver_cache_package");
    hala_circuit_copy_text(
        bundle->regression_sample_package,
        sizeof(bundle->regression_sample_package),
        "industry_case_regression_sample_package");
    hala_circuit_copy_text(
        bundle->workspace_entry,
        sizeof(bundle->workspace_entry),
        "hala.workspace.schematic");
    hala_circuit_copy_text(
        bundle->scheduler_entry,
        sizeof(bundle->scheduler_entry),
        "hala.scheduler.circuit");
    hala_circuit_copy_text(
        bundle->project_entry,
        sizeof(bundle->project_entry),
        "hala.project.circuit");
    bundle->acceptance.functional_threshold = 0.90;
    bundle->acceptance.numerical_threshold = 0.99;
    bundle->acceptance.performance_threshold = 0.60;
}

HALA_EXPORT void hala_circuit_bundle_destroy(
    hala_circuit_bundle_t* bundle) {
    if (bundle == NULL) {
        return;
    }
    hala_circuit_layout_record_destroy(&bundle->layout);
    hala_circuit_topology_table_destroy(&bundle->topology);
    hala_circuit_schematic_object_destroy(&bundle->schematic);
    memset(bundle, 0, sizeof(*bundle));
}

static hala_status_t hala_circuit_build_teaching_voltage_divider_sample_internal(
    hala_circuit_bundle_t* bundle) {
    hala_status_t status = HALA_OK;
    const char* nets_r1[] = {"vin", "vout"};
    const char* nets_r2[] = {"vout", "0"};
    uint32_t r1_index = 0u;
    uint32_t r2_index = 0u;

    HALA_CHECK_PTR(bundle);
    hala_circuit_bundle_destroy(bundle);
    hala_circuit_bundle_init(bundle);

    status = hala_circuit_schematic_object_init(
        &bundle->schematic,
        NULL,
        "teaching_voltage_divider_schematic",
        "Teaching Voltage Divider",
        2u,
        3u,
        2u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_net(
        &bundle->schematic, "0", "ground", "boundary");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_net(
        &bundle->schematic, "vin", "signal", "boundary");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_net(
        &bundle->schematic, "vout", "signal", "internal");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_component(
        &bundle->schematic,
        "R1",
        "resistor",
        "builtin",
        nets_r1,
        2u,
        0u,
        &r1_index);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_component(
        &bundle->schematic,
        "R2",
        "resistor",
        "builtin",
        nets_r2,
        2u,
        0u,
        &r2_index);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, r1_index, "resistance", 1000.0, "ohm");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, r2_index, "resistance", 1000.0, "ohm");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_boundary_port(
        &bundle->schematic,
        "VIN",
        "vin",
        "system_boundary",
        HALA_CIRCUIT_PORT_INPUT);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_boundary_port(
        &bundle->schematic,
        "GND",
        "0",
        "system_boundary",
        HALA_CIRCUIT_PORT_GROUND);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_topology_table_build(
        &bundle->schematic, NULL, &bundle->topology);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_init(
        &bundle->layout,
        NULL,
        "teaching_voltage_divider_layout",
        "sheet-1",
        210.0,
        148.0,
        2.5,
        2.5,
        2u,
        3u,
        1u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_placement(
        &bundle->layout, "R1", "resistor", 25.0, 45.0, 0.0, 0u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_placement(
        &bundle->layout, "R2", "resistor", 60.0, 45.0, 0.0, 0u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_wire(
        &bundle->layout, "vin", 10.0, 30.0, 25.0, 30.0);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_wire(
        &bundle->layout, "vout", 40.0, 45.0, 60.0, 45.0);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_wire(
        &bundle->layout, "0", 60.0, 60.0, 60.0, 80.0);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_annotation(
        &bundle->layout, "teaching sample", 10.0, 10.0);
    if (status != HALA_OK) {
        goto cleanup;
    }

    hala_circuit_explanation_card_init(
        &bundle->explanation,
        "teaching_voltage_divider_card",
        "Teaching Voltage Divider",
        "Frozen teaching sample covering formal schematic object, topology table, layout record and explanation card.");
    status = hala_circuit_explanation_card_add_public_promise(
        &bundle->explanation,
        "formal schematic object enters workspace and scheduler");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_public_promise(
        &bundle->explanation,
        "formal topology table serves netlist and solver configuration");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_public_promise(
        &bundle->explanation,
        "formal layout record stays stable for teaching samples");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_internal_only(
        &bundle->explanation,
        "external import bridge remains optional during frozen stage");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_note(
        &bundle->explanation,
        "workflow organization may absorb LTspice habits while staying self-developed");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_note(
        &bundle->explanation,
        "PSpice and MATLAB Simscape Electrical remain acceptance references");
    if (status != HALA_OK) {
        goto cleanup;
    }

    return HALA_OK;

cleanup:
    hala_circuit_bundle_destroy(bundle);
    return status;
}

static hala_status_t hala_circuit_build_device_library_rc_filter_repro_sample_internal(
    hala_circuit_bundle_t* bundle) {
    hala_status_t status = HALA_OK;
    const char* nets_vin[] = {"in", "0"};
    const char* nets_r1[] = {"in", "out"};
    const char* nets_c1[] = {"out", "0"};
    uint32_t vin_index = 0u;
    uint32_t r1_index = 0u;
    uint32_t c1_index = 0u;

    HALA_CHECK_PTR(bundle);
    hala_circuit_bundle_destroy(bundle);
    hala_circuit_bundle_init(bundle);

    status = hala_circuit_schematic_object_init(
        &bundle->schematic,
        NULL,
        "device_library_rc_filter_repro_schematic",
        "Device Library RC Filter Reproduction",
        3u,
        3u,
        3u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_net(
        &bundle->schematic, "0", "ground", "boundary");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_net(
        &bundle->schematic, "in", "signal", "boundary");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_net(
        &bundle->schematic, "out", "signal", "boundary");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_component(
        &bundle->schematic,
        "VIN",
        "voltagesource",
        "sin",
        nets_vin,
        2u,
        0u,
        &vin_index);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_component(
        &bundle->schematic,
        "R1",
        "resistor",
        "builtin",
        nets_r1,
        2u,
        0u,
        &r1_index);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_component(
        &bundle->schematic,
        "C1",
        "capacitor",
        "builtin",
        nets_c1,
        2u,
        0u,
        &c1_index);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, vin_index, "ac_magnitude", 1.0, "V");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, vin_index, "frequency", 1000.0, "Hz");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, vin_index, "voltage", 0.0, "V");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, r1_index, "resistance", 1000.0, "ohm");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, c1_index, "capacitance", 1.0e-6, "F");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_boundary_port(
        &bundle->schematic,
        "IN",
        "in",
        "system_boundary",
        HALA_CIRCUIT_PORT_INPUT);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_boundary_port(
        &bundle->schematic,
        "OUT",
        "out",
        "system_boundary",
        HALA_CIRCUIT_PORT_OUTPUT);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_boundary_port(
        &bundle->schematic,
        "GND",
        "0",
        "system_boundary",
        HALA_CIRCUIT_PORT_GROUND);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_topology_table_build(
        &bundle->schematic, NULL, &bundle->topology);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_init(
        &bundle->layout,
        NULL,
        "device_library_rc_filter_repro_layout",
        "sheet-1",
        210.0,
        148.0,
        2.5,
        2.5,
        3u,
        3u,
        1u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_placement(
        &bundle->layout, "VIN", "voltagesource", 20.0, 45.0, 0.0, 0u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_placement(
        &bundle->layout, "R1", "resistor", 55.0, 45.0, 0.0, 0u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_placement(
        &bundle->layout, "C1", "capacitor", 90.0, 55.0, 90.0, 0u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_wire(
        &bundle->layout, "in", 20.0, 45.0, 55.0, 45.0);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_wire(
        &bundle->layout, "out", 70.0, 45.0, 90.0, 45.0);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_wire(
        &bundle->layout, "0", 90.0, 55.0, 90.0, 80.0);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_annotation(
        &bundle->layout, "device library reproducibility sample", 10.0, 10.0);
    if (status != HALA_OK) {
        goto cleanup;
    }

    hala_circuit_explanation_card_init(
        &bundle->explanation,
        "device_library_rc_filter_repro_card",
        "Device Library RC Filter Reproduction",
        "Frozen research sample for device and netlist asset loading, solver configuration, and explanation traceability.");
    status = hala_circuit_explanation_card_add_public_promise(
        &bundle->explanation,
        "formal schematic object carries model-library parameters");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_public_promise(
        &bundle->explanation,
        "formal topology table feeds netlist cache and solver setup");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_public_promise(
        &bundle->explanation,
        "formal layout record anchors reproducibility samples");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_internal_only(
        &bundle->explanation,
        "temporary model-card bridge must exit before public capability");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_note(
        &bundle->explanation,
        "LTspice is a migration reference for workflow shape only");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_note(
        &bundle->explanation,
        "PSpice and MATLAB Simscape Electrical define threshold references");
    if (status != HALA_OK) {
        goto cleanup;
    }
    hala_circuit_copy_text(
        bundle->explanation.external_bridge_provider,
        sizeof(bundle->explanation.external_bridge_provider),
        "temporary_model_card_bridge");
    hala_circuit_copy_text(
        bundle->explanation.replacement_phase,
        sizeof(bundle->explanation.replacement_phase),
        "first_usable_capability");
    hala_circuit_copy_text(
        bundle->explanation.exit_condition,
        sizeof(bundle->explanation.exit_condition),
        "all model parameters are represented by self-developed formal objects and loaders");

    return HALA_OK;

cleanup:
    hala_circuit_bundle_destroy(bundle);
    return status;
}

static hala_status_t hala_circuit_build_solver_condition_lc_startup_sample_internal(
    hala_circuit_bundle_t* bundle) {
    hala_status_t status = HALA_OK;
    const char* nets_vstep[] = {"drive", "0"};
    const char* nets_l1[] = {"drive", "sense"};
    const char* nets_c1[] = {"sense", "0"};
    uint32_t vstep_index = 0u;
    uint32_t l1_index = 0u;
    uint32_t c1_index = 0u;

    HALA_CHECK_PTR(bundle);
    hala_circuit_bundle_destroy(bundle);
    hala_circuit_bundle_init(bundle);

    status = hala_circuit_schematic_object_init(
        &bundle->schematic,
        NULL,
        "solver_condition_lc_startup_schematic",
        "Solver Condition LC Startup",
        3u,
        3u,
        3u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_net(
        &bundle->schematic, "0", "ground", "boundary");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_net(
        &bundle->schematic, "drive", "signal", "boundary");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_net(
        &bundle->schematic, "sense", "signal", "boundary");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_component(
        &bundle->schematic,
        "VSTEP",
        "voltagesource",
        "pulse",
        nets_vstep,
        2u,
        0u,
        &vstep_index);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_component(
        &bundle->schematic,
        "L1",
        "inductor",
        "builtin",
        nets_l1,
        2u,
        0u,
        &l1_index);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_component(
        &bundle->schematic,
        "C1",
        "capacitor",
        "builtin",
        nets_c1,
        2u,
        0u,
        &c1_index);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, vstep_index, "voltage", 5.0, "V");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, vstep_index, "ac_magnitude", 1.0, "V");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, vstep_index, "frequency", 10000.0, "Hz");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, l1_index, "inductance", 0.002, "H");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, l1_index, "initial_current", 0.15, "A");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, c1_index, "capacitance", 2.0e-6, "F");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_parameter(
        &bundle->schematic, c1_index, "initial_voltage", 1.2, "V");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_boundary_port(
        &bundle->schematic,
        "IN",
        "drive",
        "system_boundary",
        HALA_CIRCUIT_PORT_INPUT);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_boundary_port(
        &bundle->schematic,
        "OUT",
        "sense",
        "system_boundary",
        HALA_CIRCUIT_PORT_OUTPUT);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_schematic_object_add_boundary_port(
        &bundle->schematic,
        "GND",
        "0",
        "system_boundary",
        HALA_CIRCUIT_PORT_GROUND);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_topology_table_build(
        &bundle->schematic, NULL, &bundle->topology);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_init(
        &bundle->layout,
        NULL,
        "solver_condition_lc_startup_layout",
        "sheet-1",
        210.0,
        148.0,
        2.5,
        2.5,
        3u,
        3u,
        1u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_placement(
        &bundle->layout, "VSTEP", "voltagesource", 20.0, 45.0, 0.0, 0u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_placement(
        &bundle->layout, "L1", "inductor", 55.0, 45.0, 0.0, 0u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_placement(
        &bundle->layout, "C1", "capacitor", 90.0, 55.0, 90.0, 0u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_wire(
        &bundle->layout, "drive", 20.0, 45.0, 55.0, 45.0);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_wire(
        &bundle->layout, "sense", 70.0, 45.0, 90.0, 45.0);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_wire(
        &bundle->layout, "0", 90.0, 55.0, 90.0, 80.0);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_layout_record_add_annotation(
        &bundle->layout, "solver operating-condition sample", 10.0, 10.0);
    if (status != HALA_OK) {
        goto cleanup;
    }

    hala_circuit_explanation_card_init(
        &bundle->explanation,
        "solver_condition_lc_startup_card",
        "Solver Condition LC Startup",
        "Frozen operating-condition sample showing how the formal schematic object, topology table, layout record, and explanation card drive solver strategy configuration.");
    status = hala_circuit_explanation_card_add_public_promise(
        &bundle->explanation,
        "formal schematic object freezes source bias and initial state");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_public_promise(
        &bundle->explanation,
        "formal topology table feeds solver preparation and scheduler reuse");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_public_promise(
        &bundle->explanation,
        "formal layout and explanation keep solver interpretation stable");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_internal_only(
        &bundle->explanation,
        "hardware promotion lanes stay internal until clear user gains");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_note(
        &bundle->explanation,
        "LTspice is used only as a workflow-organization migration reference");
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_explanation_card_add_note(
        &bundle->explanation,
        "PSpice and MATLAB Simscape Electrical remain threshold references");
    if (status != HALA_OK) {
        goto cleanup;
    }

    return HALA_OK;

cleanup:
    hala_circuit_bundle_destroy(bundle);
    return status;
}

static hala_status_t hala_circuit_build_public_sample_by_id(
    const char* sample_id,
    hala_circuit_bundle_t* bundle) {
    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_PTR(bundle);
    if (strcmp(sample_id, "teaching_voltage_divider") == 0 ||
        strcmp(sample_id, "teaching_voltage_divider_bundle") == 0) {
        return hala_circuit_build_teaching_voltage_divider_sample_internal(bundle);
    }
    if (strcmp(sample_id, "device_library_rc_filter_repro") == 0 ||
        strcmp(sample_id, "device_library_rc_filter_repro_bundle") == 0) {
        return hala_circuit_build_device_library_rc_filter_repro_sample_internal(bundle);
    }
    if (strcmp(sample_id, "solver_condition_lc_startup") == 0 ||
        strcmp(sample_id, "solver_condition_lc_startup_bundle") == 0) {
        return hala_circuit_build_solver_condition_lc_startup_sample_internal(bundle);
    }
    return HALA_ERR_INVALID_ARG;
}

HALA_EXPORT hala_status_t hala_circuit_build_public_sample(
    const char* sample_id,
    hala_circuit_bundle_t* bundle) {
    return hala_circuit_build_public_sample_by_id(sample_id, bundle);
}

HALA_EXPORT void hala_circuit_workspace_entry_init(
    hala_circuit_workspace_entry_t* entry) {
    if (entry == NULL) {
        return;
    }
    memset(entry, 0, sizeof(*entry));
    entry->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
    hala_circuit_copy_text(
        entry->entry_id,
        sizeof(entry->entry_id),
        "workspace_entry.circuit_schematic_modeling_foundation");
    hala_circuit_copy_text(
        entry->foundation_packet_asset,
        sizeof(entry->foundation_packet_asset),
        "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json");
    hala_circuit_copy_text(
        entry->workspace_entry,
        sizeof(entry->workspace_entry),
        "hala.workspace.schematic");
    hala_circuit_copy_text(
        entry->scheduler_entry,
        sizeof(entry->scheduler_entry),
        "hala.scheduler.circuit");
    hala_circuit_copy_text(
        entry->project_entry,
        sizeof(entry->project_entry),
        "hala.project.circuit");
}

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_add_route(
    hala_circuit_workspace_entry_t* entry,
    const char* route_id,
    const char* target,
    const char* entry_target,
    const char* package_id,
    const char* const* required_objects,
    uint32_t required_object_count) {
    hala_circuit_workspace_route_t* route;
    uint32_t i;
    HALA_CHECK_PTR(entry);
    HALA_CHECK_PTR(required_objects);
    HALA_CHECK_ARG(!hala_circuit_text_empty(route_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(target));
    HALA_CHECK_ARG(!hala_circuit_text_empty(entry_target));
    HALA_CHECK_ARG(!hala_circuit_text_empty(package_id));
    HALA_CHECK_ARG(required_object_count > 0u);
    HALA_CHECK_ARG(required_object_count <= HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX);
    HALA_CHECK_ARG(entry->route_count < HALA_CIRCUIT_WORKSPACE_ROUTE_MAX);

    route = &entry->routes[entry->route_count++];
    memset(route, 0, sizeof(*route));
    hala_circuit_copy_text(route->route_id, sizeof(route->route_id), route_id);
    hala_circuit_copy_text(route->target, sizeof(route->target), target);
    hala_circuit_copy_text(route->entry_target, sizeof(route->entry_target), entry_target);
    hala_circuit_copy_text(route->package_id, sizeof(route->package_id), package_id);
    route->required_object_count = required_object_count;
    for (i = 0u; i < required_object_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(required_objects[i]));
        HALA_CHECK_ARG(hala_circuit_workspace_object_known(required_objects[i]));
        hala_circuit_copy_text(
            route->required_objects[i],
            sizeof(route->required_objects[i]),
            required_objects[i]);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_add_diagnostic_tag(
    hala_circuit_workspace_entry_t* entry,
    const char* diagnostic_tag) {
    HALA_CHECK_PTR(entry);
    HALA_CHECK_ARG(!hala_circuit_text_empty(diagnostic_tag));
    HALA_CHECK_ARG(entry->diagnostic_tag_count < HALA_CIRCUIT_WORKSPACE_TAG_MAX);
    hala_circuit_copy_text(
        entry->diagnostic_tags[entry->diagnostic_tag_count++],
        HALA_CIRCUIT_SCHEMATIC_TEXT_MAX,
        diagnostic_tag);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_add_public_sample_package(
    hala_circuit_workspace_entry_t* entry,
    const char* sample_id,
    const char* display_name,
    const char* asset_path,
    const char* workflow_id,
    const char* bundle_name,
    const char* const* required_objects,
    uint32_t required_object_count,
    const char* const* integration_targets,
    uint32_t integration_target_count) {
    hala_circuit_public_sample_package_t* package;
    uint32_t i;
    HALA_CHECK_PTR(entry);
    HALA_CHECK_PTR(required_objects);
    HALA_CHECK_PTR(integration_targets);
    HALA_CHECK_ARG(!hala_circuit_text_empty(sample_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(display_name));
    HALA_CHECK_ARG(!hala_circuit_text_empty(asset_path));
    HALA_CHECK_ARG(hala_circuit_workflow_known(workflow_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(bundle_name));
    HALA_CHECK_ARG(required_object_count > 0u);
    HALA_CHECK_ARG(
        required_object_count <= HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX);
    HALA_CHECK_ARG(integration_target_count > 0u);
    HALA_CHECK_ARG(
        integration_target_count <= HALA_CIRCUIT_WORKSPACE_TARGET_MAX);
    HALA_CHECK_ARG(
        entry->public_sample_package_count < HALA_CIRCUIT_WORKSPACE_SAMPLE_MAX);
    HALA_CHECK_ARG(
        hala_circuit_workspace_entry_find_public_sample_package(entry, sample_id) < 0);

    for (i = 0u; i < required_object_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(required_objects[i]));
        HALA_CHECK_ARG(hala_circuit_workspace_object_known(required_objects[i]));
    }
    for (i = 0u; i < integration_target_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(integration_targets[i]));
        HALA_CHECK_ARG(
            hala_circuit_integration_target_known(integration_targets[i]));
    }

    package = &entry->public_sample_packages[entry->public_sample_package_count];
    memset(package, 0, sizeof(*package));
    hala_circuit_copy_text(package->sample_id, sizeof(package->sample_id), sample_id);
    hala_circuit_copy_text(
        package->display_name,
        sizeof(package->display_name),
        display_name);
    hala_circuit_copy_text(
        package->asset_path,
        sizeof(package->asset_path),
        asset_path);
    hala_circuit_copy_text(
        package->workflow_id,
        sizeof(package->workflow_id),
        workflow_id);
    hala_circuit_copy_text(
        package->bundle_name,
        sizeof(package->bundle_name),
        bundle_name);
    package->required_object_count = required_object_count;
    package->integration_target_count = integration_target_count;
    for (i = 0u; i < required_object_count; ++i) {
        hala_circuit_copy_text(
            package->required_objects[i],
            sizeof(package->required_objects[i]),
            required_objects[i]);
    }
    for (i = 0u; i < integration_target_count; ++i) {
        hala_circuit_copy_text(
            package->integration_targets[i],
            sizeof(package->integration_targets[i]),
            integration_targets[i]);
    }
    ++entry->public_sample_package_count;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_add_template_asset(
    hala_circuit_workspace_entry_t* entry,
    const char* template_id,
    const char* scenario,
    const char* workflow_id,
    const char* asset_path,
    const char* commitment,
    const char* reference_profile) {
    hala_circuit_template_asset_t* asset;
    HALA_CHECK_PTR(entry);
    HALA_CHECK_ARG(!hala_circuit_text_empty(template_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(scenario));
    HALA_CHECK_ARG(hala_circuit_workflow_known(workflow_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(asset_path));
    HALA_CHECK_ARG(hala_circuit_commitment_level_known(commitment));
    HALA_CHECK_ARG(hala_circuit_reference_profile_known(reference_profile));
    HALA_CHECK_ARG(entry->template_asset_count < HALA_CIRCUIT_WORKSPACE_TEMPLATE_MAX);
    HALA_CHECK_ARG(
        hala_circuit_workspace_entry_find_template_asset(entry, template_id) < 0);

    asset = &entry->template_assets[entry->template_asset_count];
    memset(asset, 0, sizeof(*asset));
    hala_circuit_copy_text(asset->template_id, sizeof(asset->template_id), template_id);
    hala_circuit_copy_text(asset->scenario, sizeof(asset->scenario), scenario);
    hala_circuit_copy_text(asset->workflow_id, sizeof(asset->workflow_id), workflow_id);
    hala_circuit_copy_text(asset->asset_path, sizeof(asset->asset_path), asset_path);
    hala_circuit_copy_text(asset->commitment, sizeof(asset->commitment), commitment);
    hala_circuit_copy_text(
        asset->reference_profile,
        sizeof(asset->reference_profile),
        reference_profile);
    ++entry->template_asset_count;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_build(
    hala_circuit_workspace_entry_t* entry,
    const hala_circuit_bundle_t* bundle) {
    const char* workspace_objects[] = {"schematic_object", "connection_topology_table", "layout_record", "explanation_card"};
    const char* scheduler_objects[] = {"schematic_object", "connection_topology_table", "layout_record", "explanation_card"};
    const char* project_objects[] = {"schematic_object", "connection_topology_table", "layout_record", "explanation_card"};
    HALA_CHECK_PTR(entry);
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_ARG(hala_circuit_bundle_entries_ready(bundle));
    HALA_CHECK_ARG(hala_circuit_bundle_entries_match(bundle));

    hala_circuit_workspace_entry_init(entry);
    hala_circuit_copy_text(entry->workspace_entry, sizeof(entry->workspace_entry), bundle->workspace_entry);
    hala_circuit_copy_text(entry->scheduler_entry, sizeof(entry->scheduler_entry), bundle->scheduler_entry);
    hala_circuit_copy_text(entry->project_entry, sizeof(entry->project_entry), bundle->project_entry);
    hala_circuit_semantic_push_text_list(
        entry->integration_targets,
        &entry->integration_target_count,
        HALA_CIRCUIT_WORKSPACE_TARGET_MAX,
        s_hala_circuit_public_targets,
        (uint32_t)(sizeof(s_hala_circuit_public_targets) /
                   sizeof(s_hala_circuit_public_targets[0])));

    HALA_CHECK(hala_circuit_workspace_entry_add_route(
        entry,
        "circuit.schematic.desktop_workspace_entry",
        "desktop_shell.workspace",
        entry->workspace_entry,
        bundle->result_object_package,
        workspace_objects,
        4u));
    HALA_CHECK(hala_circuit_workspace_entry_add_route(
        entry,
        "circuit.schematic.task_scheduler_entry",
        "task_scheduler",
        entry->scheduler_entry,
        bundle->netlist_cache_package,
        scheduler_objects,
        4u));
    HALA_CHECK(hala_circuit_workspace_entry_add_route(
        entry,
        "circuit.schematic.project_space_entry",
        "project_space",
        entry->project_entry,
        bundle->regression_sample_package,
        project_objects,
        4u));

    hala_circuit_workspace_route_add_tag(&entry->routes[0], "workspace_entry_ready");
    hala_circuit_workspace_route_add_tag(&entry->routes[0], "formal_objects_frozen");
    hala_circuit_workspace_route_add_tag(&entry->routes[0], "public_mainline");
    hala_circuit_workspace_route_add_tag(&entry->routes[1], "scheduler_entry_ready");
    hala_circuit_workspace_route_add_tag(&entry->routes[1], "formal_objects_frozen");
    hala_circuit_workspace_route_add_tag(&entry->routes[1], "public_mainline");
    hala_circuit_workspace_route_add_tag(&entry->routes[2], "project_entry_ready");
    hala_circuit_workspace_route_add_tag(&entry->routes[2], "public_sample_ready");
    hala_circuit_workspace_route_add_tag(&entry->routes[2], "public_mainline");

    HALA_CHECK(hala_circuit_workspace_entry_add_public_sample_package(
        entry,
        "teaching_voltage_divider_bundle",
        "schematic modeling teaching sample",
        "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        "circuit_object_modeling_and_system_boundary_confirmation",
        "teaching_voltage_divider",
        workspace_objects,
        4u,
        s_hala_circuit_public_targets,
        3u));
    HALA_CHECK(hala_circuit_workspace_entry_add_public_sample_package(
        entry,
        "device_library_rc_filter_repro_bundle",
        "device library research reproduction sample",
        "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        "device_and_netlist_asset_loading",
        "device_library_rc_filter_repro",
        workspace_objects,
        4u,
        s_hala_circuit_public_targets,
        3u));
    HALA_CHECK(hala_circuit_workspace_entry_add_public_sample_package(
        entry,
        "solver_condition_lc_startup_bundle",
        "solver strategy and operating condition sample",
        "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        "solver_strategy_and_operating_condition_configuration",
        "solver_condition_lc_startup",
        workspace_objects,
        4u,
        s_hala_circuit_public_targets,
        3u));

    HALA_CHECK(hala_circuit_workspace_entry_add_template_asset(
        entry,
        "schematic_boundary_confirmation_contract",
        "formal object and system boundary confirmation contract",
        "circuit_object_modeling_and_system_boundary_confirmation",
        "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        "public_mainline",
        "ltspice_workflow_reference"));
    HALA_CHECK(hala_circuit_workspace_entry_add_template_asset(
        entry,
        "device_library_loading_contract",
        "device model library and netlist asset loading template",
        "device_and_netlist_asset_loading",
        "rsrc/hala-circuit/templates/device_library_loading_contract.json",
        "public_mainline",
        "pspice_capability_threshold"));
    HALA_CHECK(hala_circuit_workspace_entry_add_template_asset(
        entry,
        "solver_condition_setup_contract",
        "solver strategy and operating condition configuration template",
        "solver_strategy_and_operating_condition_configuration",
        "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
        "public_mainline",
        "matlab_simscape_electrical_result_interpretation_threshold"));
    HALA_CHECK(hala_circuit_workspace_entry_add_template_asset(
        entry,
        "hardware_promotion_evaluation",
        "AVX2 AVX512 CUDA promotion evaluation",
        "solver_strategy_and_operating_condition_configuration",
        "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
        "internal_validation",
        "pspice_capability_threshold"));
    HALA_CHECK(hala_circuit_workspace_entry_add_template_asset(
        entry,
        "external_reference_exit",
        "external bridge replacement and exit plan",
        "device_and_netlist_asset_loading",
        "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
        "internal_validation",
        "ltspice_workflow_reference"));

    HALA_CHECK(hala_circuit_workspace_entry_add_diagnostic_tag(entry, "workspace_entry_ready"));
    HALA_CHECK(hala_circuit_workspace_entry_add_diagnostic_tag(entry, "formal_objects_frozen"));
    HALA_CHECK(hala_circuit_workspace_entry_add_diagnostic_tag(entry, "foundation_frozen"));
    HALA_CHECK(hala_circuit_workspace_entry_add_diagnostic_tag(entry, "public_mainline"));
    HALA_CHECK(hala_circuit_workspace_entry_add_diagnostic_tag(entry, "public_sample_ready"));
    HALA_CHECK(hala_circuit_workspace_entry_add_diagnostic_tag(entry, "template_assets_ready"));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_validate(
    const hala_circuit_workspace_entry_t* entry,
    const hala_circuit_bundle_t* bundle) {
    uint32_t i;
    uint32_t j;
    int has_workspace_route = 0;
    int has_scheduler_route = 0;
    int has_project_route = 0;
    HALA_CHECK_PTR(entry);
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_ARG(entry->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(entry->entry_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(entry->foundation_packet_asset));
    HALA_CHECK_ARG(strcmp(entry->workspace_entry, bundle->workspace_entry) == 0);
    HALA_CHECK_ARG(strcmp(entry->scheduler_entry, bundle->scheduler_entry) == 0);
    HALA_CHECK_ARG(strcmp(entry->project_entry, bundle->project_entry) == 0);
    HALA_CHECK_ARG(entry->route_count >= 3u);
    HALA_CHECK_ARG(entry->integration_target_count > 0u);
    HALA_CHECK_ARG(
        entry->integration_target_count <= HALA_CIRCUIT_WORKSPACE_TARGET_MAX);
    HALA_CHECK_ARG(
        entry->public_sample_package_count <= HALA_CIRCUIT_WORKSPACE_SAMPLE_MAX);
    HALA_CHECK_ARG(
        entry->template_asset_count <= HALA_CIRCUIT_WORKSPACE_TEMPLATE_MAX);

    for (i = 0u; i < entry->integration_target_count; ++i) {
        HALA_CHECK_ARG(
            hala_circuit_integration_target_known(entry->integration_targets[i]));
        for (j = i + 1u; j < entry->integration_target_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(entry->integration_targets[i], entry->integration_targets[j]) != 0);
        }
    }

    for (i = 0u; i < entry->route_count; ++i) {
        const hala_circuit_workspace_route_t* route = &entry->routes[i];
        HALA_CHECK_ARG(hala_circuit_workspace_route_complete(route));
        HALA_CHECK_ARG(hala_circuit_text_in_list(
            entry->integration_targets,
            entry->integration_target_count,
            route->target));
        if (strcmp(route->target, "desktop_shell.workspace") == 0) {
            HALA_CHECK_ARG(strcmp(route->entry_target, entry->workspace_entry) == 0);
            has_workspace_route = 1;
        } else if (strcmp(route->target, "task_scheduler") == 0) {
            HALA_CHECK_ARG(strcmp(route->entry_target, entry->scheduler_entry) == 0);
            has_scheduler_route = 1;
        } else if (strcmp(route->target, "project_space") == 0) {
            HALA_CHECK_ARG(strcmp(route->entry_target, entry->project_entry) == 0);
            has_project_route = 1;
        } else {
            return HALA_ERR_INVALID_ARG;
        }
    }

    HALA_CHECK_ARG(has_workspace_route);
    HALA_CHECK_ARG(has_scheduler_route);
    HALA_CHECK_ARG(has_project_route);
    HALA_CHECK_ARG(entry->public_sample_package_count > 0u);
    for (i = 0u; i < entry->public_sample_package_count; ++i) {
        const hala_circuit_public_sample_package_t* package =
            &entry->public_sample_packages[i];
        HALA_CHECK_ARG(hala_circuit_public_sample_package_complete(package));
        for (j = i + 1u; j < entry->public_sample_package_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(
                    package->sample_id,
                    entry->public_sample_packages[j].sample_id) != 0);
        }
        for (j = 0u; j < package->integration_target_count; ++j) {
            uint32_t route_index;
            int matched_route = 0;
            for (route_index = 0u; route_index < entry->route_count; ++route_index) {
                if (strcmp(
                        package->integration_targets[j],
                        entry->routes[route_index].target) == 0) {
                    matched_route = 1;
                    break;
                }
            }
            HALA_CHECK_ARG(matched_route);
        }
    }
    HALA_CHECK_ARG(entry->template_asset_count > 0u);
    for (i = 0u; i < entry->template_asset_count; ++i) {
        const hala_circuit_template_asset_t* asset = &entry->template_assets[i];
        HALA_CHECK_ARG(hala_circuit_template_asset_complete(asset));
        for (j = i + 1u; j < entry->template_asset_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(
                    asset->template_id,
                    entry->template_assets[j].template_id) != 0);
        }
    }
    for (i = 0u;
         i < (uint32_t)(sizeof(s_hala_circuit_workspace_workflows) /
                        sizeof(s_hala_circuit_workspace_workflows[0]));
         ++i) {
        const hala_circuit_workspace_workflow_descriptor_t* workflow =
            &s_hala_circuit_workspace_workflows[i];
        HALA_CHECK_ARG(
            hala_circuit_workspace_has_public_sample_for_workflow(
                entry,
                workflow->workflow_id) ||
            hala_circuit_workspace_has_public_template_for_workflow(
                entry,
                workflow->workflow_id));
        HALA_CHECK_ARG(
            hala_circuit_workspace_acceptance_case_count_for_workflow(
                workflow->workflow_id) > 0u);
        for (j = 0u; j < workflow->derived_output_count; ++j) {
            HALA_CHECK_ARG(hala_circuit_workspace_workflow_derived_output_has_deliverable(
                workflow->workflow_id,
                workflow->derived_outputs[j]));
        }
    }
    HALA_CHECK_ARG(entry->diagnostic_tag_count > 0u);
    return HALA_OK;
}

HALA_EXPORT const hala_circuit_public_sample_package_t*
hala_circuit_workspace_entry_public_sample_package(
    const hala_circuit_workspace_entry_t* entry,
    const char* sample_id) {
    int index;
    if (entry == NULL || entry->abi_version != HALA_CIRCUIT_SCHEMATIC_ABI_V1) {
        return NULL;
    }
    index = hala_circuit_workspace_entry_find_public_sample_package(entry, sample_id);
    if (index < 0) {
        return NULL;
    }
    return &entry->public_sample_packages[index];
}

HALA_EXPORT const char* hala_circuit_workspace_entry_integration_target(
    const hala_circuit_workspace_entry_t* entry,
    const char* target) {
    int index;
    if (entry == NULL || entry->abi_version != HALA_CIRCUIT_SCHEMATIC_ABI_V1) {
        return NULL;
    }
    index = hala_circuit_workspace_entry_find_integration_target(entry, target);
    if (index < 0) {
        return NULL;
    }
    return entry->integration_targets[index];
}

HALA_EXPORT const hala_circuit_workspace_route_t*
hala_circuit_workspace_entry_route_contract(
    const hala_circuit_workspace_entry_t* entry,
    const char* route_id) {
    int index;
    if (entry == NULL || entry->abi_version != HALA_CIRCUIT_SCHEMATIC_ABI_V1) {
        return NULL;
    }
    index = hala_circuit_workspace_entry_find_route_contract(entry, route_id);
    if (index < 0) {
        return NULL;
    }
    return &entry->routes[index];
}

HALA_EXPORT const hala_circuit_template_asset_t*
hala_circuit_workspace_entry_template_asset(
    const hala_circuit_workspace_entry_t* entry,
    const char* template_id) {
    int index;
    if (entry == NULL || entry->abi_version != HALA_CIRCUIT_SCHEMATIC_ABI_V1) {
        return NULL;
    }
    index = hala_circuit_workspace_entry_find_template_asset(entry, template_id);
    if (index < 0) {
        return NULL;
    }
    return &entry->template_assets[index];
}

static void hala_circuit_acceptance_push_message(
    hala_circuit_acceptance_report_t* report,
    const char* message) {
    if (report == NULL || report->failure_count >= 8u) {
        return;
    }
    hala_circuit_copy_text(
        report->messages[report->failure_count],
        HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX,
        message);
    ++report->failure_count;
}

static int hala_circuit_bundle_entries_ready(const hala_circuit_bundle_t* bundle) {
    if (bundle == NULL) {
        return 0;
    }
    return !hala_circuit_text_empty(bundle->result_object_package) &&
           !hala_circuit_text_empty(bundle->netlist_cache_package) &&
           !hala_circuit_text_empty(bundle->regression_sample_package) &&
           !hala_circuit_text_empty(bundle->workspace_entry) &&
           !hala_circuit_text_empty(bundle->scheduler_entry) &&
           !hala_circuit_text_empty(bundle->project_entry);
}

static int hala_circuit_bundle_entries_match(const hala_circuit_bundle_t* bundle) {
    if (bundle == NULL) {
        return 0;
    }
    return strcmp(bundle->schematic.workspace_entry, bundle->workspace_entry) == 0 &&
           strcmp(bundle->schematic.project_entry, bundle->project_entry) == 0;
}

static int hala_circuit_workspace_object_known(const char* object_id) {
    return strcmp(object_id, "schematic_object") == 0 ||
           strcmp(object_id, "connection_topology_table") == 0 ||
           strcmp(object_id, "layout_record") == 0 ||
           strcmp(object_id, "explanation_card") == 0;
}

static int hala_circuit_workflow_known(const char* workflow_id) {
    if (hala_circuit_text_empty(workflow_id)) {
        return 0;
    }
    return strcmp(
               workflow_id,
               "circuit_object_modeling_and_system_boundary_confirmation") == 0 ||
           strcmp(workflow_id, "device_and_netlist_asset_loading") == 0 ||
           strcmp(
               workflow_id,
               "solver_strategy_and_operating_condition_configuration") == 0;
}

static int hala_circuit_integration_target_known(const char* target) {
    if (hala_circuit_text_empty(target)) {
        return 0;
    }
    return strcmp(target, "desktop_shell.workspace") == 0 ||
           strcmp(target, "task_scheduler") == 0 ||
           strcmp(target, "project_space") == 0;
}

static int hala_circuit_reference_profile_known(const char* reference_profile) {
    if (hala_circuit_text_empty(reference_profile)) {
        return 0;
    }
    return strcmp(reference_profile, "ltspice_workflow_reference") == 0 ||
           strcmp(reference_profile, "pspice_capability_threshold") == 0 ||
           strcmp(
               reference_profile,
               "matlab_simscape_electrical_result_interpretation_threshold") == 0;
}

static void hala_circuit_workspace_route_add_tag(
    hala_circuit_workspace_route_t* route,
    const char* diagnostic_tag) {
    if (route == NULL || hala_circuit_text_empty(diagnostic_tag) ||
        route->diagnostic_tag_count >= HALA_CIRCUIT_WORKSPACE_TAG_MAX) {
        return;
    }
    hala_circuit_copy_text(
        route->diagnostic_tags[route->diagnostic_tag_count++],
        HALA_CIRCUIT_SCHEMATIC_TEXT_MAX,
        diagnostic_tag);
}

static int hala_circuit_workspace_route_complete(
    const hala_circuit_workspace_route_t* route) {
    uint32_t i;
    if (route == NULL ||
        hala_circuit_text_empty(route->route_id) ||
        hala_circuit_text_empty(route->target) ||
        hala_circuit_text_empty(route->entry_target) ||
        hala_circuit_text_empty(route->package_id) ||
        route->required_object_count == 0u) {
        return 0;
    }
    for (i = 0u; i < route->required_object_count; ++i) {
        if (hala_circuit_text_empty(route->required_objects[i]) ||
            !hala_circuit_workspace_object_known(route->required_objects[i])) {
            return 0;
        }
    }
    return 1;
}

static int hala_circuit_workspace_entry_find_public_sample_package(
    const hala_circuit_workspace_entry_t* entry,
    const char* sample_id) {
    uint32_t i;
    if (entry == NULL || hala_circuit_text_empty(sample_id)) {
        return -1;
    }
    for (i = 0u; i < entry->public_sample_package_count; ++i) {
        if (strcmp(entry->public_sample_packages[i].sample_id, sample_id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int hala_circuit_workspace_entry_find_route_contract(
    const hala_circuit_workspace_entry_t* entry,
    const char* route_id) {
    uint32_t i;
    if (entry == NULL || hala_circuit_text_empty(route_id)) {
        return -1;
    }
    for (i = 0u; i < entry->route_count; ++i) {
        if (strcmp(entry->routes[i].route_id, route_id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int hala_circuit_workspace_entry_find_template_asset(
    const hala_circuit_workspace_entry_t* entry,
    const char* template_id) {
    uint32_t i;
    if (entry == NULL || hala_circuit_text_empty(template_id)) {
        return -1;
    }
    for (i = 0u; i < entry->template_asset_count; ++i) {
        if (strcmp(entry->template_assets[i].template_id, template_id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int hala_circuit_workspace_entry_find_integration_target(
    const hala_circuit_workspace_entry_t* entry,
    const char* target) {
    uint32_t i;
    if (entry == NULL || hala_circuit_text_empty(target)) {
        return -1;
    }
    for (i = 0u; i < entry->integration_target_count; ++i) {
        if (strcmp(entry->integration_targets[i], target) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int hala_circuit_public_sample_package_complete(
    const hala_circuit_public_sample_package_t* package) {
    uint32_t i;
    if (package == NULL ||
        hala_circuit_text_empty(package->sample_id) ||
        hala_circuit_text_empty(package->display_name) ||
        hala_circuit_text_empty(package->asset_path) ||
        !hala_circuit_workflow_known(package->workflow_id) ||
        hala_circuit_text_empty(package->bundle_name) ||
        package->required_object_count == 0u ||
        package->required_object_count > HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX ||
        package->integration_target_count == 0u ||
        package->integration_target_count > HALA_CIRCUIT_WORKSPACE_TARGET_MAX) {
        return 0;
    }
    for (i = 0u; i < package->required_object_count; ++i) {
        if (hala_circuit_text_empty(package->required_objects[i]) ||
            !hala_circuit_workspace_object_known(package->required_objects[i])) {
            return 0;
        }
    }
    for (i = 0u; i < package->integration_target_count; ++i) {
        if (hala_circuit_text_empty(package->integration_targets[i]) ||
            !hala_circuit_integration_target_known(package->integration_targets[i])) {
            return 0;
        }
    }
    return 1;
}

static int hala_circuit_template_asset_complete(
    const hala_circuit_template_asset_t* asset) {
    return asset != NULL &&
           !hala_circuit_text_empty(asset->template_id) &&
           !hala_circuit_text_empty(asset->scenario) &&
           hala_circuit_workflow_known(asset->workflow_id) &&
           !hala_circuit_text_empty(asset->asset_path) &&
           hala_circuit_commitment_level_known(asset->commitment) &&
           hala_circuit_reference_profile_known(asset->reference_profile);
}

static int hala_circuit_template_required_entries_complete(
    const hala_circuit_template_required_entries_t* entries) {
    return entries != NULL &&
           !hala_circuit_text_empty(entries->workspace_entry) &&
           !hala_circuit_text_empty(entries->project_entry) &&
           !hala_circuit_text_empty(entries->scheduler_entry) &&
           !hala_circuit_text_empty(entries->solver_entry);
}

static int hala_circuit_template_bridge_policy_complete(
    const hala_circuit_template_bridge_policy_t* policy) {
    uint32_t i;
    if (policy == NULL ||
        policy->required_field_count == 0u ||
        policy->required_field_count > HALA_CIRCUIT_FOUNDATION_FIELD_MAX ||
        hala_circuit_text_empty(policy->default_exit_stage)) {
        return 0;
    }
    for (i = 0u; i < policy->required_field_count; ++i) {
        if (hala_circuit_text_empty(policy->required_fields[i])) {
            return 0;
        }
    }
    return 1;
}

static int hala_circuit_template_hardware_policy_complete(
    const hala_circuit_template_hardware_policy_t* policy) {
    uint32_t i;
    if (policy == NULL ||
        hala_circuit_text_empty(policy->default_path) ||
        policy->promotion_candidate_count == 0u ||
        policy->promotion_candidate_count > HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX ||
        hala_circuit_text_empty(policy->promotion_rule)) {
        return 0;
    }
    for (i = 0u; i < policy->promotion_candidate_count; ++i) {
        if (hala_circuit_text_empty(policy->promotion_candidates[i])) {
            return 0;
        }
    }
    return 1;
}

static int hala_circuit_schematic_boundary_confirmation_contract_complete(
    const hala_circuit_schematic_boundary_confirmation_contract_t* contract) {
    uint32_t i;
    if (contract == NULL ||
        hala_circuit_text_empty(contract->template_id) ||
        hala_circuit_text_empty(contract->stage_name) ||
        !hala_circuit_workflow_known(contract->workflow_id) ||
        hala_circuit_text_empty(contract->scenario) ||
        contract->required_object_count == 0u ||
        contract->required_object_count > HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX ||
        !hala_circuit_template_required_entries_complete(&contract->required_entries) ||
        contract->boundary_rule_count == 0u ||
        contract->boundary_rule_count > HALA_CIRCUIT_FOUNDATION_FIELD_MAX ||
        contract->acceptance_evidence_count == 0u ||
        contract->acceptance_evidence_count > HALA_CIRCUIT_REFERENCE_ASSET_MAX ||
        !hala_circuit_reference_profile_known(contract->reference_profile)) {
        return 0;
    }
    for (i = 0u; i < contract->required_object_count; ++i) {
        if (hala_circuit_text_empty(contract->required_objects[i]) ||
            !hala_circuit_workspace_object_known(contract->required_objects[i])) {
            return 0;
        }
    }
    for (i = 0u; i < contract->boundary_rule_count; ++i) {
        if (hala_circuit_text_empty(contract->boundary_rules[i])) {
            return 0;
        }
    }
    for (i = 0u; i < contract->acceptance_evidence_count; ++i) {
        if (hala_circuit_text_empty(contract->acceptance_evidence[i])) {
            return 0;
        }
    }
    return 1;
}

static int hala_circuit_device_library_loading_contract_complete(
    const hala_circuit_device_library_loading_contract_t* contract) {
    uint32_t i;
    if (contract == NULL ||
        hala_circuit_text_empty(contract->template_id) ||
        hala_circuit_text_empty(contract->stage_name) ||
        !hala_circuit_workflow_known(contract->workflow_id) ||
        hala_circuit_text_empty(contract->scenario) ||
        contract->required_object_count == 0u ||
        contract->required_object_count > HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX ||
        contract->required_asset_count == 0u ||
        contract->required_asset_count > HALA_CIRCUIT_REFERENCE_ASSET_MAX ||
        !hala_circuit_template_bridge_policy_complete(&contract->bridge_policy) ||
        contract->acceptance_evidence_count == 0u ||
        contract->acceptance_evidence_count > HALA_CIRCUIT_REFERENCE_ASSET_MAX ||
        !hala_circuit_reference_profile_known(contract->reference_profile)) {
        return 0;
    }
    for (i = 0u; i < contract->required_object_count; ++i) {
        if (hala_circuit_text_empty(contract->required_objects[i]) ||
            !hala_circuit_workspace_object_known(contract->required_objects[i])) {
            return 0;
        }
    }
    for (i = 0u; i < contract->required_asset_count; ++i) {
        if (hala_circuit_text_empty(contract->required_assets[i])) {
            return 0;
        }
    }
    for (i = 0u; i < contract->acceptance_evidence_count; ++i) {
        if (hala_circuit_text_empty(contract->acceptance_evidence[i])) {
            return 0;
        }
    }
    return 1;
}

static int hala_circuit_solver_condition_setup_contract_complete(
    const hala_circuit_solver_condition_setup_contract_t* contract) {
    uint32_t i;
    if (contract == NULL ||
        hala_circuit_text_empty(contract->template_id) ||
        hala_circuit_text_empty(contract->stage_name) ||
        !hala_circuit_workflow_known(contract->workflow_id) ||
        hala_circuit_text_empty(contract->scenario) ||
        contract->required_object_count == 0u ||
        contract->required_object_count > HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX ||
        contract->required_output_count == 0u ||
        contract->required_output_count > HALA_CIRCUIT_REFERENCE_ASSET_MAX ||
        contract->required_diagnostic_count == 0u ||
        contract->required_diagnostic_count > HALA_CIRCUIT_FOUNDATION_FIELD_MAX ||
        !hala_circuit_template_hardware_policy_complete(&contract->hardware_policy) ||
        !hala_circuit_reference_profile_known(contract->reference_profile)) {
        return 0;
    }
    for (i = 0u; i < contract->required_object_count; ++i) {
        if (hala_circuit_text_empty(contract->required_objects[i]) ||
            !hala_circuit_workspace_object_known(contract->required_objects[i])) {
            return 0;
        }
    }
    for (i = 0u; i < contract->required_output_count; ++i) {
        if (hala_circuit_text_empty(contract->required_outputs[i])) {
            return 0;
        }
    }
    for (i = 0u; i < contract->required_diagnostic_count; ++i) {
        if (hala_circuit_text_empty(contract->required_diagnostics[i])) {
            return 0;
        }
    }
    return 1;
}

static void hala_circuit_semantic_push_text(
    char items[][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* text) {
    if (items == NULL || count == NULL || hala_circuit_text_empty(text) || *count >= capacity) {
        return;
    }
    hala_circuit_copy_text(
        items[*count],
        HALA_CIRCUIT_SCHEMATIC_TEXT_MAX,
        text);
    ++(*count);
}

static void hala_circuit_semantic_push_text_list(
    char items[][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* const* values,
    uint32_t value_count) {
    uint32_t i;
    if (values == NULL) {
        return;
    }
    for (i = 0u; i < value_count; ++i) {
        hala_circuit_semantic_push_text(items, count, capacity, values[i]);
    }
}

static void hala_circuit_semantic_push_long_text(
    char items[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* text) {
    if (items == NULL || count == NULL || hala_circuit_text_empty(text) || *count >= capacity) {
        return;
    }
    hala_circuit_copy_text(
        items[*count],
        HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX,
        text);
    ++(*count);
}

static void hala_circuit_semantic_push_long_text_list(
    char items[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* const* values,
    uint32_t value_count) {
    uint32_t i;
    if (values == NULL) {
        return;
    }
    for (i = 0u; i < value_count; ++i) {
        hala_circuit_semantic_push_long_text(items, count, capacity, values[i]);
    }
}

static int hala_circuit_text_in_list(
    const char items[][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX],
    uint32_t count,
    const char* text) {
    uint32_t i;
    if (items == NULL || hala_circuit_text_empty(text)) {
        return 0;
    }
    for (i = 0u; i < count; ++i) {
        if (strcmp(items[i], text) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_circuit_long_text_in_list(
    const char items[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t count,
    const char* text) {
    uint32_t i;
    if (items == NULL || hala_circuit_text_empty(text)) {
        return 0;
    }
    for (i = 0u; i < count; ++i) {
        if (strcmp(items[i], text) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_circuit_stage_rank(const char* stage_name) {
    if (hala_circuit_text_empty(stage_name)) {
        return -1;
    }
    if (strcmp(stage_name, "foundation_frozen") == 0) {
        return 0;
    }
    if (strcmp(stage_name, "first_usable_capability") == 0) {
        return 1;
    }
    if (strcmp(stage_name, "cross_module_coordination") == 0) {
        return 2;
    }
    if (strcmp(stage_name, "performance_closure") == 0) {
        return 3;
    }
    return -1;
}

static int hala_circuit_commitment_level_known(const char* commitment) {
    if (hala_circuit_text_empty(commitment)) {
        return 0;
    }
    return strcmp(commitment, "public_mainline") == 0 ||
           strcmp(commitment, "internal_validation") == 0;
}

static int hala_circuit_object_semantic_complete(
    const hala_circuit_formal_object_semantic_t* semantic) {
    return semantic != NULL &&
           !hala_circuit_text_empty(semantic->object_id) &&
           !hala_circuit_text_empty(semantic->schema_version) &&
           !hala_circuit_text_empty(semantic->version_tag) &&
           semantic->payload_field_count > 0u &&
           semantic->workflow_role_count > 0u &&
           semantic->integration_target_count > 0u &&
           semantic->runtime_alignment_count > 0u;
}

static int hala_circuit_parameter_semantic_complete(
    const hala_circuit_parameter_semantic_t* semantic) {
    return semantic != NULL &&
           !hala_circuit_text_empty(semantic->family_id) &&
           semantic->component_kind_count > 0u &&
           semantic->parameter_key_count > 0u &&
           !hala_circuit_text_empty(semantic->unit_policy) &&
           !hala_circuit_text_empty(semantic->default_policy) &&
           !hala_circuit_text_empty(semantic->result_interpretation) &&
           semantic->required_workflow_count > 0u;
}

static int hala_circuit_result_rule_complete(
    const hala_circuit_result_interpretation_rule_t* rule) {
    return rule != NULL &&
           !hala_circuit_text_empty(rule->rule_id) &&
           !hala_circuit_text_empty(rule->object_id) &&
           rule->audience_count > 0u &&
           rule->required_evidence_count > 0u &&
           rule->diagnostic_tag_count > 0u &&
           !hala_circuit_text_empty(rule->summary);
}

static int hala_circuit_capability_commitment_complete(
    const hala_circuit_capability_commitment_t* commitment) {
    return commitment != NULL &&
           !hala_circuit_text_empty(commitment->capability_id) &&
           !hala_circuit_text_empty(commitment->summary) &&
           hala_circuit_commitment_level_known(commitment->commitment) &&
           hala_circuit_stage_rank(commitment->current_stage) >= 0 &&
           hala_circuit_stage_rank(commitment->promotion_stage) >= 0 &&
           commitment->related_workflow_count > 0u &&
           commitment->acceptance_evidence_count > 0u &&
           !hala_circuit_text_empty(commitment->promotion_condition);
}

static int hala_circuit_alignment_entry_complete(
    const hala_circuit_alignment_entry_t* entry) {
    return entry != NULL &&
           !hala_circuit_text_empty(entry->key) &&
           !hala_circuit_text_empty(entry->value);
}

static int hala_circuit_shared_foundation_reuse_point_complete(
    const hala_circuit_shared_foundation_reuse_point_t* reuse_point) {
    return reuse_point != NULL &&
           !hala_circuit_text_empty(reuse_point->reuse_id) &&
           !hala_circuit_text_empty(reuse_point->foundation_owner) &&
           !hala_circuit_text_empty(reuse_point->alignment_key) &&
           !hala_circuit_text_empty(reuse_point->summary) &&
           !hala_circuit_text_empty(reuse_point->written_back_to) &&
           reuse_point->reusable_artifact_count > 0u &&
           reuse_point->reusable_artifact_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX &&
           reuse_point->consuming_workflow_count > 0u &&
           reuse_point->consuming_workflow_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX &&
           reuse_point->diagnostic_tag_count > 0u &&
           reuse_point->diagnostic_tag_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX;
}

static int hala_circuit_foundation_external_bridge_complete(
    const hala_circuit_foundation_external_bridge_t* bridge) {
    return bridge != NULL &&
           !hala_circuit_text_empty(bridge->bridge_id) &&
           !hala_circuit_text_empty(bridge->upstream) &&
           !hala_circuit_text_empty(bridge->scope) &&
           hala_circuit_commitment_level_known(bridge->commitment) &&
           !hala_circuit_text_empty(bridge->replacement_plan) &&
           !hala_circuit_text_empty(bridge->exit_condition);
}

static int hala_circuit_find_alignment_entry(
    const hala_circuit_alignment_entry_t* entries,
    uint32_t count,
    const char* key) {
    uint32_t i;
    if (entries == NULL || hala_circuit_text_empty(key)) {
        return -1;
    }
    for (i = 0u; i < count; ++i) {
        if (strcmp(entries[i].key, key) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static const hala_circuit_shared_foundation_reuse_point_t*
hala_circuit_find_shared_foundation_reuse_point(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* reuse_id) {
    uint32_t i;
    if (manifest == NULL || hala_circuit_text_empty(reuse_id)) {
        return NULL;
    }
    for (i = 0u; i < manifest->shared_foundation_reuse_point_count; ++i) {
        if (strcmp(manifest->shared_foundation_reuse_points[i].reuse_id, reuse_id) == 0) {
            return &manifest->shared_foundation_reuse_points[i];
        }
    }
    return NULL;
}

static int hala_circuit_find_foundation_external_bridge(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* bridge_id) {
    uint32_t i;
    if (manifest == NULL || hala_circuit_text_empty(bridge_id)) {
        return -1;
    }
    for (i = 0u; i < manifest->external_bridge_count; ++i) {
        if (strcmp(manifest->external_bridges[i].bridge_id, bridge_id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static const hala_circuit_formal_object_semantic_t* hala_circuit_find_object_semantic(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* object_id) {
    uint32_t i;
    if (manifest == NULL || hala_circuit_text_empty(object_id)) {
        return NULL;
    }
    for (i = 0u; i < manifest->object_semantic_count; ++i) {
        if (strcmp(manifest->object_semantics[i].object_id, object_id) == 0) {
            return &manifest->object_semantics[i];
        }
    }
    return NULL;
}

static const hala_circuit_parameter_semantic_t* hala_circuit_find_parameter_semantic(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* family_id) {
    uint32_t i;
    if (manifest == NULL || hala_circuit_text_empty(family_id)) {
        return NULL;
    }
    for (i = 0u; i < manifest->parameter_semantic_count; ++i) {
        if (strcmp(manifest->parameter_semantics[i].family_id, family_id) == 0) {
            return &manifest->parameter_semantics[i];
        }
    }
    return NULL;
}

static const hala_circuit_result_interpretation_rule_t*
hala_circuit_find_result_rule(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* rule_id) {
    uint32_t i;
    if (manifest == NULL || hala_circuit_text_empty(rule_id)) {
        return NULL;
    }
    for (i = 0u; i < manifest->result_rule_count; ++i) {
        if (strcmp(manifest->result_rules[i].rule_id, rule_id) == 0) {
            return &manifest->result_rules[i];
        }
    }
    return NULL;
}

static const hala_circuit_capability_commitment_t* hala_circuit_find_capability_commitment(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* capability_id) {
    uint32_t i;
    if (manifest == NULL || hala_circuit_text_empty(capability_id)) {
        return NULL;
    }
    for (i = 0u; i < manifest->capability_commitment_count; ++i) {
        if (strcmp(manifest->capability_commitments[i].capability_id, capability_id) == 0) {
            return &manifest->capability_commitments[i];
        }
    }
    return NULL;
}

static hala_circuit_capability_commitment_t* hala_circuit_append_capability_commitment(
    hala_circuit_foundation_manifest_t* manifest,
    const char* capability_id,
    const char* summary,
    const char* commitment,
    const char* current_stage,
    const char* promotion_stage,
    const char* promotion_condition) {
    hala_circuit_capability_commitment_t* item;
    if (manifest == NULL ||
        manifest->capability_commitment_count >= HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX) {
        return NULL;
    }
    item = &manifest->capability_commitments[manifest->capability_commitment_count++];
    memset(item, 0, sizeof(*item));
    hala_circuit_copy_text(item->capability_id, sizeof(item->capability_id), capability_id);
    hala_circuit_copy_text(item->summary, sizeof(item->summary), summary);
    hala_circuit_copy_text(item->commitment, sizeof(item->commitment), commitment);
    hala_circuit_copy_text(item->current_stage, sizeof(item->current_stage), current_stage);
    hala_circuit_copy_text(item->promotion_stage, sizeof(item->promotion_stage), promotion_stage);
    hala_circuit_copy_text(
        item->promotion_condition,
        sizeof(item->promotion_condition),
        promotion_condition);
    return item;
}

static hala_circuit_shared_foundation_reuse_point_t*
hala_circuit_append_shared_foundation_reuse_point(
    hala_circuit_foundation_manifest_t* manifest,
    const char* reuse_id,
    const char* foundation_owner,
    const char* alignment_key,
    const char* summary,
    const char* written_back_to) {
    hala_circuit_shared_foundation_reuse_point_t* item;
    if (manifest == NULL ||
        manifest->shared_foundation_reuse_point_count >=
            HALA_CIRCUIT_SHARED_REUSE_POINT_MAX) {
        return NULL;
    }
    item = &manifest->shared_foundation_reuse_points[
        manifest->shared_foundation_reuse_point_count++];
    memset(item, 0, sizeof(*item));
    hala_circuit_copy_text(item->reuse_id, sizeof(item->reuse_id), reuse_id);
    hala_circuit_copy_text(
        item->foundation_owner,
        sizeof(item->foundation_owner),
        foundation_owner);
    hala_circuit_copy_text(item->alignment_key, sizeof(item->alignment_key), alignment_key);
    hala_circuit_copy_text(item->summary, sizeof(item->summary), summary);
    hala_circuit_copy_text(item->written_back_to, sizeof(item->written_back_to), written_back_to);
    return item;
}

static void hala_circuit_alignment_push(
    hala_circuit_alignment_entry_t* entries,
    uint32_t* count,
    uint32_t capacity,
    const char* key,
    const char* value) {
    hala_circuit_alignment_entry_t* entry;
    if (entries == NULL || count == NULL ||
        hala_circuit_text_empty(key) ||
        hala_circuit_text_empty(value) ||
        *count >= capacity) {
        return;
    }
    entry = &entries[*count];
    memset(entry, 0, sizeof(*entry));
    hala_circuit_copy_text(entry->key, sizeof(entry->key), key);
    hala_circuit_copy_text(entry->value, sizeof(entry->value), value);
    ++(*count);
}

static int hala_circuit_explanation_ready(const hala_circuit_explanation_card_t* card) {
    return hala_circuit_explanation_card_validate(card) == HALA_OK;
}

static int hala_circuit_external_reference_bridge_complete(
    const hala_circuit_external_reference_bridge_t* bridge) {
    return bridge != NULL &&
           !hala_circuit_text_empty(bridge->bridge_id) &&
           !hala_circuit_text_empty(bridge->upstream) &&
           !hala_circuit_text_empty(bridge->scope) &&
           !hala_circuit_text_empty(bridge->replacement_plan) &&
           !hala_circuit_text_empty(bridge->exit_condition);
}

static int hala_circuit_external_reference_exit_plan_find_bridge(
    const hala_circuit_external_reference_exit_plan_t* plan,
    const char* bridge_id) {
    uint32_t i;
    if (plan == NULL || hala_circuit_text_empty(bridge_id)) {
        return -1;
    }
    for (i = 0u; i < plan->bridge_count; ++i) {
        if (strcmp(plan->bridges[i].bridge_id, bridge_id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int hala_circuit_hardware_promotion_lane_complete(
    const hala_circuit_hardware_promotion_lane_t* lane) {
    return lane != NULL &&
           !hala_circuit_text_empty(lane->lane_id) &&
           !hala_circuit_text_empty(lane->scope) &&
           !hala_circuit_text_empty(lane->promotion_rule);
}

static int hala_circuit_hardware_promotion_evaluation_find_lane(
    const hala_circuit_hardware_promotion_evaluation_t* evaluation,
    const char* lane_id) {
    uint32_t i;
    if (evaluation == NULL || hala_circuit_text_empty(lane_id)) {
        return -1;
    }
    for (i = 0u; i < evaluation->promotion_lane_count; ++i) {
        if (strcmp(evaluation->promotion_lanes[i].lane_id, lane_id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static hala_status_t hala_circuit_get_expected_bridge_replacement_phase(
    char* buffer,
    size_t buffer_size) {
    hala_circuit_foundation_manifest_t manifest;

    HALA_CHECK_PTR(buffer);
    HALA_CHECK_ARG(buffer_size > 0u);
    buffer[0] = '\0';
    memset(&manifest, 0, sizeof(manifest));
    hala_circuit_foundation_manifest_init(&manifest);
    HALA_CHECK(hala_circuit_foundation_manifest_build(&manifest));
    HALA_CHECK_ARG(!hala_circuit_text_empty(
        manifest.external_bridge_policy.replacement_phase));
    hala_circuit_copy_text(
        buffer,
        buffer_size,
        manifest.external_bridge_policy.replacement_phase);
    return HALA_OK;
}

HALA_EXPORT void hala_circuit_foundation_manifest_init(
    hala_circuit_foundation_manifest_t* manifest) {
    if (manifest == NULL) {
        return;
    }
    memset(manifest, 0, sizeof(*manifest));
    manifest->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
    hala_circuit_copy_text(manifest->packet_id, sizeof(manifest->packet_id), "P1-CIRCUIT-SCHEMATIC-001");
    hala_circuit_copy_text(manifest->stage_name, sizeof(manifest->stage_name), "foundation_frozen");
    hala_circuit_copy_text(manifest->version_tag, sizeof(manifest->version_tag), "hala.circuit.foundation.v1");
    hala_circuit_copy_text(
        manifest->workspace_entry_id,
        sizeof(manifest->workspace_entry_id),
        "workspace_entry.circuit_schematic_modeling_foundation");
    hala_circuit_copy_text(
        manifest->workspace_entry_asset,
        sizeof(manifest->workspace_entry_asset),
        "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json");
    hala_circuit_semantic_push_text(
        manifest->runtime_alignment,
        &manifest->runtime_alignment_count,
        HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
        "runtime.error_model");
    hala_circuit_semantic_push_text(
        manifest->runtime_alignment,
        &manifest->runtime_alignment_count,
        HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
        "runtime.diagnostic_tags");
    hala_circuit_semantic_push_text(
        manifest->runtime_alignment,
        &manifest->runtime_alignment_count,
        HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
        "memory.object_pool");
    hala_circuit_semantic_push_text(
        manifest->runtime_alignment,
        &manifest->runtime_alignment_count,
        HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
        "array.tensor_sparse_container");
    hala_circuit_semantic_push_text(
        manifest->runtime_alignment,
        &manifest->runtime_alignment_count,
        HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
        "numeric.special_function_core");
}

static hala_status_t hala_circuit_build_foundation_alignment_contracts(
    hala_circuit_foundation_manifest_t* manifest) {
    const char* const integration_targets[] = {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    };
    const char* const reference_profiles[] = {
        "ltspice_workflow_reference",
        "pspice_capability_threshold",
        "matlab_simscape_electrical_result_interpretation_threshold",
    };
    const char* const asset_paths[] = {
        "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
        "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        "rsrc/hala-circuit/templates/device_library_loading_contract.json",
        "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
        "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
        "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
    };
    const char* const all_workflows[] = {
        "circuit_object_modeling_and_system_boundary_confirmation",
        "device_and_netlist_asset_loading",
        "solver_strategy_and_operating_condition_configuration",
    };
    const char* const device_solver_workflows[] = {
        "device_and_netlist_asset_loading",
        "solver_strategy_and_operating_condition_configuration",
    };
    const char* const runtime_error_artifacts[] = {
        "frozen_bundle_validation_diagnostics",
        "acceptance_gate_failure_reports",
    };
    const char* const runtime_error_tags[] = {
        "runtime.error_model",
        "formal_objects_frozen",
    };
    const char* const diagnostic_tag_artifacts[] = {
        "schematic_validation_tags",
        "workspace_route_tags",
        "acceptance_gate_tags",
    };
    const char* const diagnostic_tag_tags[] = {
        "runtime.diagnostic_tags",
        "formal_objects_frozen",
    };
    const char* const object_pool_artifacts[] = {
        "schematic_object_pool_contract",
        "layout_cache_pool_contract",
    };
    const char* const object_pool_tags[] = {
        "memory.object_pool",
        "formal_objects_frozen",
    };
    const char* const sparse_container_artifacts[] = {
        "topology_sparse_operator_contract",
        "solver_condition_snapshot_asset",
    };
    const char* const sparse_container_tags[] = {
        "runtime.diagnostic_tags",
        "scheduler_entry_ready",
    };
    const char* const numeric_core_artifacts[] = {
        "parameter_semantic_numeric_policy",
        "model_library_scalar_normalization",
    };
    const char* const numeric_core_tags[] = {
        "runtime.diagnostic_tags",
        "public_sample_ready",
    };
    hala_circuit_external_reference_exit_plan_t exit_plan;
    hala_circuit_hardware_promotion_evaluation_t hardware_evaluation;
    hala_circuit_shared_foundation_reuse_point_t* reuse_point;
    uint32_t i;
    HALA_CHECK_PTR(manifest);

    hala_circuit_semantic_push_text_list(
        manifest->integration_targets,
        &manifest->integration_target_count,
        HALA_CIRCUIT_WORKSPACE_TARGET_MAX,
        integration_targets,
        (uint32_t)(sizeof(integration_targets) / sizeof(integration_targets[0])));
    hala_circuit_semantic_push_text_list(
        manifest->reference_profiles,
        &manifest->reference_profile_count,
        HALA_CIRCUIT_REFERENCE_PROFILE_MAX,
        reference_profiles,
        (uint32_t)(sizeof(reference_profiles) / sizeof(reference_profiles[0])));

    hala_circuit_alignment_push(
        manifest->shared_foundation_alignment,
        &manifest->shared_foundation_alignment_count,
        HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX,
        "runtime_error_model",
        "runtime.error_model");
    hala_circuit_alignment_push(
        manifest->shared_foundation_alignment,
        &manifest->shared_foundation_alignment_count,
        HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX,
        "runtime_diagnostic_tags",
        "runtime.diagnostic_tags");
    hala_circuit_alignment_push(
        manifest->shared_foundation_alignment,
        &manifest->shared_foundation_alignment_count,
        HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX,
        "memory_object_pool",
        "memory.object_pool");
    hala_circuit_alignment_push(
        manifest->shared_foundation_alignment,
        &manifest->shared_foundation_alignment_count,
        HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX,
        "tensor_sparse_container",
        "array.tensor_sparse_container");
    hala_circuit_alignment_push(
        manifest->shared_foundation_alignment,
        &manifest->shared_foundation_alignment_count,
        HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX,
        "numeric_special_function_core",
        "numeric.special_function_core");

    reuse_point = hala_circuit_append_shared_foundation_reuse_point(
        manifest,
        "runtime_error_model_reuse",
        "runtime.error_model",
        "runtime_error_model",
        "schematic bundle validation and acceptance failures stay on the shared runtime error model instead of private exception lanes",
        "02.foundation/runtime_error_model");
    if (reuse_point != NULL) {
        hala_circuit_semantic_push_text_list(
            reuse_point->reusable_artifacts,
            &reuse_point->reusable_artifact_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            runtime_error_artifacts,
            (uint32_t)(sizeof(runtime_error_artifacts) / sizeof(runtime_error_artifacts[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->consuming_workflows,
            &reuse_point->consuming_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->diagnostic_tags,
            &reuse_point->diagnostic_tag_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            runtime_error_tags,
            (uint32_t)(sizeof(runtime_error_tags) / sizeof(runtime_error_tags[0])));
    }
    reuse_point = hala_circuit_append_shared_foundation_reuse_point(
        manifest,
        "runtime_diagnostic_tags_reuse",
        "runtime.diagnostic_tags",
        "runtime_diagnostic_tags",
        "schematic modeling publishes validation, workspace-route, and acceptance tags through the shared diagnostic vocabulary",
        "02.foundation/runtime_diagnostic_tags");
    if (reuse_point != NULL) {
        hala_circuit_semantic_push_text_list(
            reuse_point->reusable_artifacts,
            &reuse_point->reusable_artifact_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            diagnostic_tag_artifacts,
            (uint32_t)(sizeof(diagnostic_tag_artifacts) / sizeof(diagnostic_tag_artifacts[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->consuming_workflows,
            &reuse_point->consuming_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->diagnostic_tags,
            &reuse_point->diagnostic_tag_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            diagnostic_tag_tags,
            (uint32_t)(sizeof(diagnostic_tag_tags) / sizeof(diagnostic_tag_tags[0])));
    }
    reuse_point = hala_circuit_append_shared_foundation_reuse_point(
        manifest,
        "memory_object_pool_reuse",
        "memory.object_pool",
        "memory_object_pool",
        "formal schematic objects and intermediate layout caches stay on the shared object-pool contract during freeze",
        "02.foundation/memory_object_pool");
    if (reuse_point != NULL) {
        hala_circuit_semantic_push_text_list(
            reuse_point->reusable_artifacts,
            &reuse_point->reusable_artifact_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            object_pool_artifacts,
            (uint32_t)(sizeof(object_pool_artifacts) / sizeof(object_pool_artifacts[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->consuming_workflows,
            &reuse_point->consuming_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->diagnostic_tags,
            &reuse_point->diagnostic_tag_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            object_pool_tags,
            (uint32_t)(sizeof(object_pool_tags) / sizeof(object_pool_tags[0])));
    }
    reuse_point = hala_circuit_append_shared_foundation_reuse_point(
        manifest,
        "tensor_sparse_container_reuse",
        "array.tensor_sparse_container",
        "tensor_sparse_container",
        "connection topology tables and solver condition snapshots reuse the shared tensor and sparse-container lane",
        "02.foundation/tensor_sparse_container");
    if (reuse_point != NULL) {
        hala_circuit_semantic_push_text_list(
            reuse_point->reusable_artifacts,
            &reuse_point->reusable_artifact_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            sparse_container_artifacts,
            (uint32_t)(sizeof(sparse_container_artifacts) / sizeof(sparse_container_artifacts[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->consuming_workflows,
            &reuse_point->consuming_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->diagnostic_tags,
            &reuse_point->diagnostic_tag_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            sparse_container_tags,
            (uint32_t)(sizeof(sparse_container_tags) / sizeof(sparse_container_tags[0])));
    }
    reuse_point = hala_circuit_append_shared_foundation_reuse_point(
        manifest,
        "numeric_special_function_core_reuse",
        "numeric.special_function_core",
        "numeric_special_function_core",
        "parameter semantics and compact-model scalar interpretation reuse the shared numeric core instead of private evaluators",
        "02.foundation/numeric_special_function_core");
    if (reuse_point != NULL) {
        hala_circuit_semantic_push_text_list(
            reuse_point->reusable_artifacts,
            &reuse_point->reusable_artifact_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            numeric_core_artifacts,
            (uint32_t)(sizeof(numeric_core_artifacts) / sizeof(numeric_core_artifacts[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->consuming_workflows,
            &reuse_point->consuming_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            device_solver_workflows,
            (uint32_t)(sizeof(device_solver_workflows) / sizeof(device_solver_workflows[0])));
        hala_circuit_semantic_push_text_list(
            reuse_point->diagnostic_tags,
            &reuse_point->diagnostic_tag_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            numeric_core_tags,
            (uint32_t)(sizeof(numeric_core_tags) / sizeof(numeric_core_tags[0])));
    }

    hala_circuit_alignment_push(
        manifest->reference_alignment,
        &manifest->reference_alignment_count,
        HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX,
        "ltspice",
        "workflow_organization_reference_only");
    hala_circuit_alignment_push(
        manifest->reference_alignment,
        &manifest->reference_alignment_count,
        HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX,
        "pspice",
        "capability_threshold_and_template_reference_only");
    hala_circuit_alignment_push(
        manifest->reference_alignment,
        &manifest->reference_alignment_count,
        HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX,
        "matlab_simscape_electrical",
        "result_interpretation_reference_only");

    hala_circuit_copy_text(
        manifest->external_bridge_policy.bridge_scope,
        sizeof(manifest->external_bridge_policy.bridge_scope),
        "foundation_frozen_templates_and_migration_only");
    hala_circuit_copy_text(
        manifest->external_bridge_policy.replacement_phase,
        sizeof(manifest->external_bridge_policy.replacement_phase),
        "first_usable_capability");
    hala_circuit_copy_text(
        manifest->external_bridge_policy.exit_evidence_asset,
        sizeof(manifest->external_bridge_policy.exit_evidence_asset),
        "rsrc/hala-circuit/bridge-plans/external_reference_exit.json");

    hala_circuit_external_reference_exit_plan_init(&exit_plan);
    HALA_CHECK(hala_circuit_external_reference_exit_plan_build(&exit_plan));
    for (i = 0u; i < exit_plan.bridge_count; ++i) {
        hala_circuit_foundation_external_bridge_t* bridge;
        HALA_CHECK_ARG(manifest->external_bridge_count < HALA_CIRCUIT_EXTERNAL_BRIDGE_MAX);
        bridge = &manifest->external_bridges[manifest->external_bridge_count++];
        memset(bridge, 0, sizeof(*bridge));
        hala_circuit_copy_text(bridge->bridge_id, sizeof(bridge->bridge_id), exit_plan.bridges[i].bridge_id);
        hala_circuit_copy_text(bridge->upstream, sizeof(bridge->upstream), exit_plan.bridges[i].upstream);
        hala_circuit_copy_text(bridge->scope, sizeof(bridge->scope), exit_plan.bridges[i].scope);
        hala_circuit_copy_text(bridge->commitment, sizeof(bridge->commitment), "internal_validation");
        hala_circuit_copy_text(
            bridge->replacement_plan,
            sizeof(bridge->replacement_plan),
            exit_plan.bridges[i].replacement_plan);
        hala_circuit_copy_text(
            bridge->exit_condition,
            sizeof(bridge->exit_condition),
            exit_plan.bridges[i].exit_condition);
    }

    hala_circuit_hardware_promotion_evaluation_init(&hardware_evaluation);
    HALA_CHECK(hala_circuit_hardware_promotion_evaluation_build(&hardware_evaluation));
    for (i = 0u; i < hardware_evaluation.promotion_lane_count; ++i) {
        hala_circuit_semantic_push_text(
            manifest->hardware_evaluation_lanes,
            &manifest->hardware_evaluation_lane_count,
            HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX,
            hardware_evaluation.promotion_lanes[i].lane_id);
    }

    hala_circuit_semantic_push_long_text_list(
        manifest->asset_paths,
        &manifest->asset_path_count,
        HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX,
        asset_paths,
        (uint32_t)(sizeof(asset_paths) / sizeof(asset_paths[0])));

    HALA_CHECK_ARG(manifest->integration_target_count == 3u);
    HALA_CHECK_ARG(manifest->reference_profile_count == 3u);
    HALA_CHECK_ARG(manifest->shared_foundation_alignment_count == 5u);
    HALA_CHECK_ARG(manifest->shared_foundation_reuse_point_count == 5u);
    HALA_CHECK_ARG(manifest->reference_alignment_count == 3u);
    HALA_CHECK_ARG(manifest->external_bridge_count == exit_plan.bridge_count);
    HALA_CHECK_ARG(
        manifest->hardware_evaluation_lane_count ==
        hardware_evaluation.promotion_lane_count);
    HALA_CHECK_ARG(manifest->asset_path_count == 10u);
    return HALA_OK;
}

static void hala_circuit_build_foundation_object_semantics(
    hala_circuit_foundation_manifest_t* manifest) {
    hala_circuit_formal_object_semantic_t* semantic;

    semantic = &manifest->object_semantics[manifest->object_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->object_id, sizeof(semantic->object_id), "schematic_object");
    hala_circuit_copy_text(semantic->schema_version, sizeof(semantic->schema_version), "hala.circuit.schematic.v1");
    hala_circuit_copy_text(semantic->version_tag, sizeof(semantic->version_tag), "hala.circuit.foundation.v1");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "object_id");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "display_name");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "schema_version");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "components");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "nets");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "boundary_ports");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "workspace_entry");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "project_entry");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_entry");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_object_modeling_and_system_boundary_confirmation");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "desktop_shell.workspace");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "task_scheduler");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "project_space");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.error_model");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.diagnostic_tags");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "memory.object_pool");

    semantic = &manifest->object_semantics[manifest->object_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->object_id, sizeof(semantic->object_id), "connection_topology_table");
    hala_circuit_copy_text(semantic->schema_version, sizeof(semantic->schema_version), "hala.circuit.schematic.v1");
    hala_circuit_copy_text(semantic->version_tag, sizeof(semantic->version_tag), "hala.circuit.foundation.v1");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "node_names");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "branches");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "adjacency");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "incidence");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "connected_group_count");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_object_modeling_and_system_boundary_confirmation");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "desktop_shell.workspace");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "task_scheduler");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "project_space");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.error_model");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.diagnostic_tags");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "array.tensor_sparse_container");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "numeric.special_function_core");

    semantic = &manifest->object_semantics[manifest->object_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->object_id, sizeof(semantic->object_id), "layout_record");
    hala_circuit_copy_text(semantic->schema_version, sizeof(semantic->schema_version), "hala.circuit.schematic.v1");
    hala_circuit_copy_text(semantic->version_tag, sizeof(semantic->version_tag), "hala.circuit.foundation.v1");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "layout_id");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "sheet_name");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "sheet_size_mm");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "grid_mm");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "placements");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "wires");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "annotations");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_object_modeling_and_system_boundary_confirmation");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "desktop_shell.workspace");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "task_scheduler");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "project_space");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.error_model");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.diagnostic_tags");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "memory.object_pool");

    semantic = &manifest->object_semantics[manifest->object_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->object_id, sizeof(semantic->object_id), "explanation_card");
    hala_circuit_copy_text(semantic->schema_version, sizeof(semantic->schema_version), "hala.circuit.schematic.v1");
    hala_circuit_copy_text(semantic->version_tag, sizeof(semantic->version_tag), "hala.circuit.foundation.v1");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "card_id");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "title");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "summary");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "public_promises");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "internal_only");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "notes");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "migration_reference");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "benchmark_references");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "external_bridge_provider");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "replacement_phase");
    hala_circuit_semantic_push_text(semantic->payload_fields, &semantic->payload_field_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "exit_condition");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_object_modeling_and_system_boundary_confirmation");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
    hala_circuit_semantic_push_text(semantic->workflow_roles, &semantic->workflow_role_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "desktop_shell.workspace");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "task_scheduler");
    hala_circuit_semantic_push_text(semantic->integration_targets, &semantic->integration_target_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "project_space");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.error_model");
    hala_circuit_semantic_push_text(semantic->runtime_alignment, &semantic->runtime_alignment_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.diagnostic_tags");
}

static void hala_circuit_build_foundation_parameter_semantics(
    hala_circuit_foundation_manifest_t* manifest) {
    hala_circuit_parameter_semantic_t* semantic;

    semantic = &manifest->parameter_semantics[manifest->parameter_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->family_id, sizeof(semantic->family_id), "passive_impedance_value");
    hala_circuit_copy_text(semantic->unit_policy, sizeof(semantic->unit_policy), "store passive values in base SI units and publish unit labels only when bridging to human-facing assets");
    hala_circuit_copy_text(semantic->default_policy, sizeof(semantic->default_policy), "finite passive impedance values are required before topology and solver configuration proceed");
    hala_circuit_copy_text(semantic->result_interpretation, sizeof(semantic->result_interpretation), "explain how passive magnitude changes topology weight and operating conditions");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "resistor");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "capacitor");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "inductor");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "resistance");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "capacitance");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "inductance");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_object_modeling_and_system_boundary_confirmation");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");

    semantic = &manifest->parameter_semantics[manifest->parameter_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->family_id, sizeof(semantic->family_id), "passive_initial_state");
    hala_circuit_copy_text(semantic->unit_policy, sizeof(semantic->unit_policy), "store initial conditions in SI units and omit zero values from public assets unless explanation requires them");
    hala_circuit_copy_text(semantic->default_policy, sizeof(semantic->default_policy), "initial state is optional until solver configuration or replayable teaching samples request it");
    hala_circuit_copy_text(semantic->result_interpretation, sizeof(semantic->result_interpretation), "report stored energy assumptions whenever transient behavior depends on them");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "capacitor");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "inductor");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "initial_voltage");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "initial_current");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");

    semantic = &manifest->parameter_semantics[manifest->parameter_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->family_id, sizeof(semantic->family_id), "source_bias_value");
    hala_circuit_copy_text(semantic->unit_policy, sizeof(semantic->unit_policy), "store source bias values in SI base units and keep voltage and current drivers distinct");
    hala_circuit_copy_text(semantic->default_policy, sizeof(semantic->default_policy), "public samples require a finite source bias and may not depend on external simulator placeholders");
    hala_circuit_copy_text(semantic->result_interpretation, sizeof(semantic->result_interpretation), "state the nominal driving condition in user-visible language");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "voltagesource");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "currentsource");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "voltage");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "current");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_object_modeling_and_system_boundary_confirmation");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");

    semantic = &manifest->parameter_semantics[manifest->parameter_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->family_id, sizeof(semantic->family_id), "source_ac_sweep_value");
    hala_circuit_copy_text(semantic->unit_policy, sizeof(semantic->unit_policy), "store AC magnitude in SI units, phase in degrees, and frequency in hertz");
    hala_circuit_copy_text(semantic->default_policy, sizeof(semantic->default_policy), "AC sweep values are optional until solver strategy or benchmark templates request them");
    hala_circuit_copy_text(semantic->result_interpretation, sizeof(semantic->result_interpretation), "explain sweep intent and phase convention when attaching small-signal evidence");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "voltagesource");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "currentsource");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "ac_magnitude");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "ac_phase");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "frequency");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");

    semantic = &manifest->parameter_semantics[manifest->parameter_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->family_id, sizeof(semantic->family_id), "diode_model_value");
    hala_circuit_copy_text(semantic->unit_policy, sizeof(semantic->unit_policy), "store diode model coefficients in stable public keys independent of vendor card syntax");
    hala_circuit_copy_text(semantic->default_policy, sizeof(semantic->default_policy), "diode coefficients become required only when device-library loading claims a full model");
    hala_circuit_copy_text(semantic->result_interpretation, sizeof(semantic->result_interpretation), "explain conduction assumptions instead of mirroring a foreign simulator card");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "diode");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "saturation_current");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "thermal_voltage");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "ideality_factor");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");

    semantic = &manifest->parameter_semantics[manifest->parameter_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->family_id, sizeof(semantic->family_id), "mosfet_model_value");
    hala_circuit_copy_text(semantic->unit_policy, sizeof(semantic->unit_policy), "store compact-model scalars in stable public keys and keep bridge card names outside frozen payloads");
    hala_circuit_copy_text(semantic->default_policy, sizeof(semantic->default_policy), "MOSFET coefficients are optional during foundation freeze unless acceptance assets depend on them");
    hala_circuit_copy_text(semantic->result_interpretation, sizeof(semantic->result_interpretation), "describe switching and gain assumptions in public language");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "mosfet");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "transconductance");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "threshold_voltage");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "channel_length_modulation");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");

    semantic = &manifest->parameter_semantics[manifest->parameter_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->family_id, sizeof(semantic->family_id), "opamp_macro_value");
    hala_circuit_copy_text(semantic->unit_policy, sizeof(semantic->unit_policy), "store macro-model values with stable public keys and consistent default units");
    hala_circuit_copy_text(semantic->default_policy, sizeof(semantic->default_policy), "op-amp macro values remain optional until a public asset claims active analog behavior");
    hala_circuit_copy_text(semantic->result_interpretation, sizeof(semantic->result_interpretation), "explain linear range and bandwidth limits when reporting results");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "opamp");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "gain");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "bandwidth");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "slew_rate");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_strategy_and_operating_condition_configuration");

    semantic = &manifest->parameter_semantics[manifest->parameter_semantic_count++];
    memset(semantic, 0, sizeof(*semantic));
    hala_circuit_copy_text(semantic->family_id, sizeof(semantic->family_id), "generic_scalar_value");
    hala_circuit_copy_text(semantic->unit_policy, sizeof(semantic->unit_policy), "generic value is a compatibility bridge that must be resolved before public freeze assets are published");
    hala_circuit_copy_text(semantic->default_policy, sizeof(semantic->default_policy), "generic value may appear in internal validation flows but cannot remain the only public parameter contract");
    hala_circuit_copy_text(semantic->result_interpretation, sizeof(semantic->result_interpretation), "flag generic scalar usage as a migration aid that still needs a domain-specific explanation");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "resistor");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "capacitor");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "inductor");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "voltagesource");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "currentsource");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "diode");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "mosfet");
    hala_circuit_semantic_push_text(semantic->component_kinds, &semantic->component_kind_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "opamp");
    hala_circuit_semantic_push_text(semantic->parameter_keys, &semantic->parameter_key_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "value");
    hala_circuit_semantic_push_text(semantic->required_workflows, &semantic->required_workflow_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "device_and_netlist_asset_loading");
}

static void hala_circuit_build_foundation_capabilities(
    hala_circuit_foundation_manifest_t* manifest) {
    hala_circuit_capability_commitment_t* capability;
    const char* const public_capabilities[] = {
        "formal_schematic_object",
        "formal_connection_topology_table",
        "formal_layout_record",
        "formal_explanation_card",
        "official_result_object_package",
        "official_netlist_solver_cache_package",
        "official_regression_sample_package",
        "stable_json_asset_import_export",
        "frozen_stage_acceptance_evidence",
        "workspace_scheduler_project_entrypoints",
    };
    const char* const internal_capabilities[] = {
        "ltspice_workflow_reference_lane",
        "pspice_capability_threshold_lane",
        "simscape_result_interpretation_lane",
        "avx2_transient_small_signal_evaluation",
        "avx512_parameter_scan_and_monte_carlo_evaluation",
        "cuda_parameter_scan_and_waveform_postprocess_evaluation",
        "external_bridge_exit_plan",
    };
    const char* const all_workflows[] = {
        "circuit_object_modeling_and_system_boundary_confirmation",
        "device_and_netlist_asset_loading",
        "solver_strategy_and_operating_condition_configuration",
    };
    const char* const modeling_loading_workflows[] = {
        "circuit_object_modeling_and_system_boundary_confirmation",
        "device_and_netlist_asset_loading",
    };
    const char* const loading_solver_workflows[] = {
        "device_and_netlist_asset_loading",
        "solver_strategy_and_operating_condition_configuration",
    };
    const char* const solver_workflow[] = {
        "solver_strategy_and_operating_condition_configuration",
    };
    const char* const loading_workflow[] = {
        "device_and_netlist_asset_loading",
    };
    const char* const all_targets[] = {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    };
    const char* const workspace_project_targets[] = {
        "desktop_shell.workspace",
        "project_space",
    };
    const char* const scheduler_target[] = {
        "task_scheduler",
    };
    const char* const project_target[] = {
        "project_space",
    };
    const char* const public_bundle_evidence[] = {
        "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
    };
    const char* const result_package_evidence[] = {
        "circuit_result_object_package",
        "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
    };
    const char* const solver_cache_evidence[] = {
        "netlist_solver_cache_package",
        "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
    };
    const char* const regression_package_evidence[] = {
        "industry_case_regression_sample_package",
        "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
    };
    const char* const stable_json_evidence[] = {
        "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
        "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        "rsrc/hala-circuit/templates/device_library_loading_contract.json",
        "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
    };
    const char* const acceptance_perf_evidence[] = {
        "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
        "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
        "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json",
        "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
    };
    const char* const workspace_entry_evidence[] = {
        "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
    };
    const char* const ltspice_evidence[] = {
        "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
        "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
    };
    const char* const pspice_evidence[] = {
        "rsrc/hala-circuit/templates/device_library_loading_contract.json",
        "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
    };
    const char* const simscape_evidence[] = {
        "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
    };
    const char* const hardware_evidence[] = {
        "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
    };
    const char* const bridge_exit_evidence[] = {
        "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
        "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
    };

    hala_circuit_semantic_push_text_list(
        manifest->public_capabilities,
        &manifest->public_capability_count,
        HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX,
        public_capabilities,
        (uint32_t)(sizeof(public_capabilities) / sizeof(public_capabilities[0])));
    hala_circuit_semantic_push_text_list(
        manifest->internal_validation_capabilities,
        &manifest->internal_validation_capability_count,
        HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX,
        internal_capabilities,
        (uint32_t)(sizeof(internal_capabilities) / sizeof(internal_capabilities[0])));

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "formal_schematic_object",
        "freeze the schematic object as the formal object carrier for modeling, asset loading, and solver setup",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "object semantics, boundary roles, version tag, and diagnostics remain stable across the three public workflows");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            public_bundle_evidence,
            (uint32_t)(sizeof(public_bundle_evidence) / sizeof(public_bundle_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_targets,
            (uint32_t)(sizeof(all_targets) / sizeof(all_targets[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "formal_connection_topology_table",
        "freeze the connection topology table as the formal carrier for graph connectivity and solver-cache readiness",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "topology diagnostics, sparse containers, and connected-group evidence stay replayable in public samples");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            public_bundle_evidence,
            (uint32_t)(sizeof(public_bundle_evidence) / sizeof(public_bundle_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_targets,
            (uint32_t)(sizeof(all_targets) / sizeof(all_targets[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "formal_layout_record",
        "freeze the layout record as the formal sheet, placement, wire, and annotation carrier for teaching and research assets",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "layout readability and traceability remain stable in teaching and reproducibility assets without temporary scripts");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            public_bundle_evidence,
            (uint32_t)(sizeof(public_bundle_evidence) / sizeof(public_bundle_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_targets,
            (uint32_t)(sizeof(all_targets) / sizeof(all_targets[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "formal_explanation_card",
        "freeze the explanation card as the formal narrative carrier for promises, references, diagnostics, and bridge-exit wording",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "public promises, internal-only notes, and bridge exit conditions remain separated under the shared diagnostic vocabulary");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            public_bundle_evidence,
            (uint32_t)(sizeof(public_bundle_evidence) / sizeof(public_bundle_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_targets,
            (uint32_t)(sizeof(all_targets) / sizeof(all_targets[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "official_result_object_package",
        "publish the circuit result object package as the formal public carrier for schematic, layout, and explanation objects",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "the public package keeps all frozen objects discoverable through workspace and project entry contracts");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            result_package_evidence,
            (uint32_t)(sizeof(result_package_evidence) / sizeof(result_package_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            workspace_project_targets,
            (uint32_t)(sizeof(workspace_project_targets) / sizeof(workspace_project_targets[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "official_netlist_solver_cache_package",
        "publish the netlist and solver cache package as the formal public carrier for topology and solver-condition reuse",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "topology and solver-condition assets remain scheduler-ready without requiring private cache models");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            solver_cache_evidence,
            (uint32_t)(sizeof(solver_cache_evidence) / sizeof(solver_cache_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            scheduler_target,
            (uint32_t)(sizeof(scheduler_target) / sizeof(scheduler_target[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "official_regression_sample_package",
        "publish the regression sample package as the formal public carrier for teaching and research replay assets",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "sample assets stay stable enough for long-term regression and direct reuse by algorithm engineers and application researchers");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            regression_package_evidence,
            (uint32_t)(sizeof(regression_package_evidence) / sizeof(regression_package_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            project_target,
            (uint32_t)(sizeof(project_target) / sizeof(project_target[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "stable_json_asset_import_export",
        "commit to stable JSON asset import and export for the frozen schematic bundle and template assets",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "official object paths and template paths remain usable without ad-hoc bridge scripts");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            stable_json_evidence,
            (uint32_t)(sizeof(stable_json_evidence) / sizeof(stable_json_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_targets,
            (uint32_t)(sizeof(all_targets) / sizeof(all_targets[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "frozen_stage_acceptance_evidence",
        "commit to quantitative acceptance evidence across functionality, numerical stability, and performance ceiling",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "all three public workflows retain passing acceptance evidence in long-term regression");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            acceptance_perf_evidence,
            (uint32_t)(sizeof(acceptance_perf_evidence) / sizeof(acceptance_perf_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_targets,
            (uint32_t)(sizeof(all_targets) / sizeof(all_targets[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "workspace_scheduler_project_entrypoints",
        "commit to whole-machine desktop, scheduler, and project entrypoints for frozen schematic bundles",
        "public_mainline",
        "foundation_frozen",
        "foundation_frozen",
        "all frozen objects enter the unified shell, scheduler, and project space through the same formal routes");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_workflows,
            (uint32_t)(sizeof(all_workflows) / sizeof(all_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            workspace_entry_evidence,
            (uint32_t)(sizeof(workspace_entry_evidence) / sizeof(workspace_entry_evidence[0])));
        hala_circuit_semantic_push_text_list(
            capability->integration_targets,
            &capability->integration_target_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            all_targets,
            (uint32_t)(sizeof(all_targets) / sizeof(all_targets[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "ltspice_workflow_reference_lane",
        "keep LTspice as an internal workflow-organization reference lane without making it the default implementation path",
        "internal_validation",
        "foundation_frozen",
        "first_usable_capability",
        "remain reference-only unless migration reporting still needs formal wording after self-owned bundles are stable");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            modeling_loading_workflows,
            (uint32_t)(sizeof(modeling_loading_workflows) / sizeof(modeling_loading_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            ltspice_evidence,
            (uint32_t)(sizeof(ltspice_evidence) / sizeof(ltspice_evidence[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "pspice_capability_threshold_lane",
        "keep PSpice as an internal capability-threshold and template-comparison lane",
        "internal_validation",
        "foundation_frozen",
        "cross_module_coordination",
        "stay internal unless cross-module acceptance reporting explicitly requires a formal benchmark-reference lane");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            loading_solver_workflows,
            (uint32_t)(sizeof(loading_solver_workflows) / sizeof(loading_solver_workflows[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            pspice_evidence,
            (uint32_t)(sizeof(pspice_evidence) / sizeof(pspice_evidence[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "simscape_result_interpretation_lane",
        "keep MATLAB Simscape Electrical as an internal result-interpretation threshold lane",
        "internal_validation",
        "foundation_frozen",
        "cross_module_coordination",
        "stay internal until self-owned explanation rules fully cover solver-condition narratives across modules");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            solver_workflow,
            (uint32_t)(sizeof(solver_workflow) / sizeof(solver_workflow[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            simscape_evidence,
            (uint32_t)(sizeof(simscape_evidence) / sizeof(simscape_evidence[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "avx2_transient_small_signal_evaluation",
        "keep AVX2 transient and small-signal acceleration as an internal evaluation lane during freeze",
        "internal_validation",
        "foundation_frozen",
        "performance_closure",
        "promote only when AVX2 shows measurable user-visible gains on transient and small-signal batches");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            solver_workflow,
            (uint32_t)(sizeof(solver_workflow) / sizeof(solver_workflow[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            hardware_evidence,
            (uint32_t)(sizeof(hardware_evidence) / sizeof(hardware_evidence[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "avx512_parameter_scan_and_monte_carlo_evaluation",
        "keep AVX-512 parameter scanning and Monte Carlo acceleration as an internal evaluation lane during freeze",
        "internal_validation",
        "foundation_frozen",
        "performance_closure",
        "promote only when AVX-512 materially shortens public parameter-scan and Monte Carlo tasks");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            solver_workflow,
            (uint32_t)(sizeof(solver_workflow) / sizeof(solver_workflow[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            hardware_evidence,
            (uint32_t)(sizeof(hardware_evidence) / sizeof(hardware_evidence[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "cuda_parameter_scan_and_waveform_postprocess_evaluation",
        "keep CUDA parameter scanning and waveform post-processing as an internal evaluation lane during freeze",
        "internal_validation",
        "foundation_frozen",
        "performance_closure",
        "promote only when CUDA improves large-scale user-facing scans or waveform post-processing in real workflows");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            solver_workflow,
            (uint32_t)(sizeof(solver_workflow) / sizeof(solver_workflow[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            hardware_evidence,
            (uint32_t)(sizeof(hardware_evidence) / sizeof(hardware_evidence[0])));
    }

    capability = hala_circuit_append_capability_commitment(
        manifest,
        "external_bridge_exit_plan",
        "keep the external-bridge replacement and exit plan as an internal control lane during freeze",
        "internal_validation",
        "foundation_frozen",
        "first_usable_capability",
        "bridge plans may promote only after self-owned loaders fully replace temporary bridge fields in public bundles");
    if (capability != NULL) {
        hala_circuit_semantic_push_text_list(
            capability->related_workflows,
            &capability->related_workflow_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            loading_workflow,
            (uint32_t)(sizeof(loading_workflow) / sizeof(loading_workflow[0])));
        hala_circuit_semantic_push_text_list(
            capability->acceptance_evidence,
            &capability->acceptance_evidence_count,
            HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
            bridge_exit_evidence,
            (uint32_t)(sizeof(bridge_exit_evidence) / sizeof(bridge_exit_evidence[0])));
    }
}

static void hala_circuit_build_foundation_result_rules(
    hala_circuit_foundation_manifest_t* manifest) {
    hala_circuit_result_interpretation_rule_t* rule;

    rule = &manifest->result_rules[manifest->result_rule_count++];
    memset(rule, 0, sizeof(*rule));
    hala_circuit_copy_text(rule->rule_id, sizeof(rule->rule_id), "boundary_confirmation_explanation");
    hala_circuit_copy_text(rule->object_id, sizeof(rule->object_id), "schematic_object");
    hala_circuit_copy_text(rule->summary, sizeof(rule->summary), "boundary confirmation must name formal ports, net roles, and entry targets without inventing private error semantics");
    hala_circuit_semantic_push_text(rule->audiences, &rule->audience_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_power_algorithm_engineer");
    hala_circuit_semantic_push_text(rule->audiences, &rule->audience_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_power_application_researcher");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "boundary_ports");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "nets");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "workspace_entry");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "solver_entry");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.error_model");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.diagnostic_tags");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "formal_objects_frozen");

    rule = &manifest->result_rules[manifest->result_rule_count++];
    memset(rule, 0, sizeof(*rule));
    hala_circuit_copy_text(rule->rule_id, sizeof(rule->rule_id), "topology_connectivity_interpretation");
    hala_circuit_copy_text(rule->object_id, sizeof(rule->object_id), "connection_topology_table");
    hala_circuit_copy_text(rule->summary, sizeof(rule->summary), "topology interpretation must explain connectivity and disconnected groups with shared diagnostic tags");
    hala_circuit_semantic_push_text(rule->audiences, &rule->audience_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_power_algorithm_engineer");
    hala_circuit_semantic_push_text(rule->audiences, &rule->audience_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_power_application_researcher");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "node_names");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "branches");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "connected_group_count");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "diagnostics");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.error_model");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.diagnostic_tags");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "scheduler_entry_ready");

    rule = &manifest->result_rules[manifest->result_rule_count++];
    memset(rule, 0, sizeof(*rule));
    hala_circuit_copy_text(rule->rule_id, sizeof(rule->rule_id), "layout_teaching_readability");
    hala_circuit_copy_text(rule->object_id, sizeof(rule->object_id), "layout_record");
    hala_circuit_copy_text(rule->summary, sizeof(rule->summary), "layout interpretation must keep teaching and research assets traceable through sheets, wires, and annotations");
    hala_circuit_semantic_push_text(rule->audiences, &rule->audience_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_power_algorithm_engineer");
    hala_circuit_semantic_push_text(rule->audiences, &rule->audience_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_power_application_researcher");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "placements");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "wires");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "annotations");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "sheet_size_mm");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.error_model");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.diagnostic_tags");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "workspace_entry_ready");

    rule = &manifest->result_rules[manifest->result_rule_count++];
    memset(rule, 0, sizeof(*rule));
    hala_circuit_copy_text(rule->rule_id, sizeof(rule->rule_id), "explanation_card_public_narrative");
    hala_circuit_copy_text(rule->object_id, sizeof(rule->object_id), "explanation_card");
    hala_circuit_copy_text(rule->summary, sizeof(rule->summary), "public explanation cards must separate formal promises from internal-only bridge notes and publish exit conditions when bridges remain");
    hala_circuit_semantic_push_text(rule->audiences, &rule->audience_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_power_algorithm_engineer");
    hala_circuit_semantic_push_text(rule->audiences, &rule->audience_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "circuit_power_application_researcher");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "summary");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "public_promises");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "migration_reference");
    hala_circuit_semantic_push_text(rule->required_evidence, &rule->required_evidence_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "benchmark_references");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.error_model");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "runtime.diagnostic_tags");
    hala_circuit_semantic_push_text(rule->diagnostic_tags, &rule->diagnostic_tag_count, HALA_CIRCUIT_FOUNDATION_FIELD_MAX, "public_sample_ready");
}

HALA_EXPORT hala_status_t hala_circuit_foundation_manifest_build(
    hala_circuit_foundation_manifest_t* manifest) {
    HALA_CHECK_PTR(manifest);
    hala_circuit_foundation_manifest_init(manifest);
    HALA_CHECK(hala_circuit_build_foundation_alignment_contracts(manifest));
    hala_circuit_build_foundation_capabilities(manifest);
    hala_circuit_build_foundation_object_semantics(manifest);
    hala_circuit_build_foundation_parameter_semantics(manifest);
    hala_circuit_build_foundation_result_rules(manifest);
    HALA_CHECK_ARG(manifest->public_capability_count > 0u);
    HALA_CHECK_ARG(manifest->internal_validation_capability_count > 0u);
    HALA_CHECK_ARG(
        manifest->capability_commitment_count ==
        manifest->public_capability_count +
            manifest->internal_validation_capability_count);
    HALA_CHECK_ARG(manifest->object_semantic_count == HALA_CIRCUIT_FOUNDATION_OBJECT_MAX);
    HALA_CHECK_ARG(manifest->parameter_semantic_count == HALA_CIRCUIT_FOUNDATION_PARAMETER_MAX);
    HALA_CHECK_ARG(manifest->result_rule_count == HALA_CIRCUIT_FOUNDATION_RULE_MAX);
    HALA_CHECK_ARG(manifest->integration_target_count == 3u);
    HALA_CHECK_ARG(manifest->reference_profile_count == 3u);
    HALA_CHECK_ARG(manifest->shared_foundation_alignment_count == 5u);
    HALA_CHECK_ARG(manifest->reference_alignment_count == 3u);
    HALA_CHECK_ARG(manifest->external_bridge_count == 3u);
    HALA_CHECK_ARG(manifest->hardware_evaluation_lane_count == 3u);
    HALA_CHECK_ARG(manifest->asset_path_count == 10u);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_foundation_manifest_validate(
    const hala_circuit_foundation_manifest_t* manifest,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_workspace_entry_t* entry) {
    hala_circuit_foundation_manifest_t expected;
    const hala_circuit_capability_commitment_t* bridge_capability;
    const hala_circuit_formal_object_semantic_t* schematic_semantic;
    const hala_circuit_formal_object_semantic_t* topology_semantic;
    const hala_circuit_formal_object_semantic_t* layout_semantic;
    const hala_circuit_formal_object_semantic_t* explanation_semantic;
    uint32_t i;
    uint32_t j;
    int stage_rank;
    int has_schematic_rule = 0;
    int has_topology_rule = 0;
    int has_layout_rule = 0;
    int has_explanation_rule = 0;
    HALA_CHECK_PTR(manifest);
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(entry);
    HALA_CHECK_ARG(manifest->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->packet_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->stage_name));
    HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->version_tag));
    HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->workspace_entry_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->workspace_entry_asset));
    HALA_CHECK_ARG(manifest->runtime_alignment_count >= 2u);
    HALA_CHECK_ARG(
        manifest->integration_target_count > 0u &&
        manifest->integration_target_count <= HALA_CIRCUIT_WORKSPACE_TARGET_MAX);
    HALA_CHECK_ARG(
        manifest->reference_profile_count > 0u &&
        manifest->reference_profile_count <= HALA_CIRCUIT_REFERENCE_PROFILE_MAX);
    HALA_CHECK_ARG(
        manifest->shared_foundation_alignment_count > 0u &&
        manifest->shared_foundation_alignment_count <= HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX);
    HALA_CHECK_ARG(
        manifest->reference_alignment_count > 0u &&
        manifest->reference_alignment_count <= HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX);
    HALA_CHECK_ARG(
        manifest->external_bridge_count > 0u &&
        manifest->external_bridge_count <= HALA_CIRCUIT_EXTERNAL_BRIDGE_MAX);
    HALA_CHECK_ARG(
        manifest->hardware_evaluation_lane_count > 0u &&
        manifest->hardware_evaluation_lane_count <=
            HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX);
    HALA_CHECK_ARG(
        manifest->asset_path_count > 0u &&
        manifest->asset_path_count <= HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);
    HALA_CHECK_ARG(manifest->public_capability_count > 0u);
    HALA_CHECK_ARG(manifest->internal_validation_capability_count > 0u);
    HALA_CHECK_ARG(
        manifest->capability_commitment_count ==
        manifest->public_capability_count +
            manifest->internal_validation_capability_count);
    HALA_CHECK_ARG(manifest->object_semantic_count == HALA_CIRCUIT_FOUNDATION_OBJECT_MAX);
    HALA_CHECK_ARG(manifest->parameter_semantic_count == HALA_CIRCUIT_FOUNDATION_PARAMETER_MAX);
    HALA_CHECK_ARG(manifest->result_rule_count == HALA_CIRCUIT_FOUNDATION_RULE_MAX);
    HALA_CHECK_ARG(hala_circuit_text_in_list(
        manifest->runtime_alignment,
        manifest->runtime_alignment_count,
        "runtime.error_model"));
    HALA_CHECK_ARG(hala_circuit_text_in_list(
        manifest->runtime_alignment,
        manifest->runtime_alignment_count,
        "runtime.diagnostic_tags"));
    stage_rank = hala_circuit_stage_rank(manifest->stage_name);
    HALA_CHECK_ARG(stage_rank >= 0);
    for (i = 0u; i < manifest->integration_target_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_integration_target_known(manifest->integration_targets[i]));
        HALA_CHECK_ARG(hala_circuit_text_in_list(
            entry->integration_targets,
            entry->integration_target_count,
            manifest->integration_targets[i]));
        for (j = i + 1u; j < manifest->integration_target_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(manifest->integration_targets[i], manifest->integration_targets[j]) != 0);
        }
    }
    for (i = 0u; i < manifest->reference_profile_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_reference_profile_known(manifest->reference_profiles[i]));
        for (j = i + 1u; j < manifest->reference_profile_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(manifest->reference_profiles[i], manifest->reference_profiles[j]) != 0);
        }
    }
    for (i = 0u; i < manifest->shared_foundation_alignment_count; ++i) {
        HALA_CHECK_ARG(
            hala_circuit_alignment_entry_complete(&manifest->shared_foundation_alignment[i]));
        HALA_CHECK_ARG(hala_circuit_text_in_list(
            manifest->runtime_alignment,
            manifest->runtime_alignment_count,
            manifest->shared_foundation_alignment[i].value));
        for (j = i + 1u; j < manifest->shared_foundation_alignment_count; ++j) {
            HALA_CHECK_ARG(strcmp(
                               manifest->shared_foundation_alignment[i].key,
                               manifest->shared_foundation_alignment[j].key) != 0);
        }
    }
    for (i = 0u; i < manifest->reference_alignment_count; ++i) {
        HALA_CHECK_ARG(
            hala_circuit_alignment_entry_complete(&manifest->reference_alignment[i]));
        for (j = i + 1u; j < manifest->reference_alignment_count; ++j) {
            HALA_CHECK_ARG(strcmp(
                               manifest->reference_alignment[i].key,
                               manifest->reference_alignment[j].key) != 0);
        }
    }
    HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->external_bridge_policy.bridge_scope));
    HALA_CHECK_ARG(
        hala_circuit_stage_rank(manifest->external_bridge_policy.replacement_phase) > stage_rank);
    HALA_CHECK_ARG(
        hala_circuit_long_text_in_list(
            manifest->asset_paths,
            manifest->asset_path_count,
            manifest->external_bridge_policy.exit_evidence_asset));
    for (i = 0u; i < manifest->external_bridge_count; ++i) {
        const hala_circuit_foundation_external_bridge_t* bridge =
            &manifest->external_bridges[i];
        HALA_CHECK_ARG(hala_circuit_foundation_external_bridge_complete(bridge));
        HALA_CHECK_ARG(strcmp(bridge->commitment, "internal_validation") == 0);
        for (j = i + 1u; j < manifest->external_bridge_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(bridge->bridge_id, manifest->external_bridges[j].bridge_id) != 0);
        }
    }
    for (i = 0u; i < manifest->hardware_evaluation_lane_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->hardware_evaluation_lanes[i]));
        HALA_CHECK_ARG(hala_circuit_find_capability_commitment(
                           manifest,
                           manifest->hardware_evaluation_lanes[i]) != NULL);
        for (j = i + 1u; j < manifest->hardware_evaluation_lane_count; ++j) {
            HALA_CHECK_ARG(strcmp(
                               manifest->hardware_evaluation_lanes[i],
                               manifest->hardware_evaluation_lanes[j]) != 0);
        }
    }
    for (i = 0u; i < manifest->asset_path_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->asset_paths[i]));
        for (j = i + 1u; j < manifest->asset_path_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(manifest->asset_paths[i], manifest->asset_paths[j]) != 0);
        }
    }
    HALA_CHECK_ARG(hala_circuit_long_text_in_list(
        manifest->asset_paths,
        manifest->asset_path_count,
        manifest->workspace_entry_asset));
    for (i = 0u; i < manifest->public_capability_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->public_capabilities[i]));
        HALA_CHECK_ARG(!hala_circuit_text_in_list(
            manifest->internal_validation_capabilities,
            manifest->internal_validation_capability_count,
            manifest->public_capabilities[i]));
        HALA_CHECK_ARG(
            hala_circuit_find_capability_commitment(manifest, manifest->public_capabilities[i]) != NULL);
        for (j = i + 1u; j < manifest->public_capability_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(manifest->public_capabilities[i], manifest->public_capabilities[j]) != 0);
        }
    }
    for (i = 0u; i < manifest->internal_validation_capability_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(manifest->internal_validation_capabilities[i]));
        HALA_CHECK_ARG(!hala_circuit_text_in_list(
            manifest->public_capabilities,
            manifest->public_capability_count,
            manifest->internal_validation_capabilities[i]));
        HALA_CHECK_ARG(hala_circuit_find_capability_commitment(
                           manifest,
                           manifest->internal_validation_capabilities[i]) != NULL);
        for (j = i + 1u; j < manifest->internal_validation_capability_count; ++j) {
            HALA_CHECK_ARG(strcmp(
                               manifest->internal_validation_capabilities[i],
                               manifest->internal_validation_capabilities[j]) != 0);
        }
    }
    HALA_CHECK_ARG(strcmp(entry->entry_id, manifest->workspace_entry_id) == 0);
    HALA_CHECK(hala_circuit_workspace_entry_validate(entry, bundle));

    schematic_semantic = hala_circuit_find_object_semantic(manifest, "schematic_object");
    topology_semantic = hala_circuit_find_object_semantic(manifest, "connection_topology_table");
    layout_semantic = hala_circuit_find_object_semantic(manifest, "layout_record");
    explanation_semantic = hala_circuit_find_object_semantic(manifest, "explanation_card");
    HALA_CHECK_PTR(schematic_semantic);
    HALA_CHECK_PTR(topology_semantic);
    HALA_CHECK_PTR(layout_semantic);
    HALA_CHECK_PTR(explanation_semantic);
    HALA_CHECK_ARG(strcmp(schematic_semantic->schema_version, bundle->schematic.schema_version) == 0);
    HALA_CHECK_ARG(strcmp(topology_semantic->schema_version, bundle->topology.schema_version) == 0);
    HALA_CHECK_ARG(strcmp(layout_semantic->schema_version, bundle->layout.schema_version) == 0);
    HALA_CHECK_ARG(strcmp(explanation_semantic->schema_version, bundle->explanation.schema_version) == 0);
    HALA_CHECK_ARG(bundle->topology.node_count == bundle->schematic.net_count);
    HALA_CHECK_ARG(bundle->layout.placement_count == bundle->schematic.component_count);
    HALA_CHECK_ARG(hala_circuit_explanation_ready(&bundle->explanation));

    for (i = 0u; i < manifest->object_semantic_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_object_semantic_complete(&manifest->object_semantics[i]));
        HALA_CHECK_ARG(hala_circuit_workspace_object_known(manifest->object_semantics[i].object_id));
    }
    for (i = 0u; i < manifest->parameter_semantic_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_parameter_semantic_complete(&manifest->parameter_semantics[i]));
    }
    for (i = 0u; i < manifest->result_rule_count; ++i) {
        const hala_circuit_result_interpretation_rule_t* rule = &manifest->result_rules[i];
        HALA_CHECK_ARG(hala_circuit_result_rule_complete(rule));
        HALA_CHECK_ARG(hala_circuit_workspace_object_known(rule->object_id));
        if (strcmp(rule->object_id, "schematic_object") == 0) {
            has_schematic_rule = 1;
        } else if (strcmp(rule->object_id, "connection_topology_table") == 0) {
            has_topology_rule = 1;
        } else if (strcmp(rule->object_id, "layout_record") == 0) {
            has_layout_rule = 1;
        } else if (strcmp(rule->object_id, "explanation_card") == 0) {
            has_explanation_rule = 1;
        }
    }
    for (i = 0u; i < manifest->capability_commitment_count; ++i) {
        const hala_circuit_capability_commitment_t* commitment = &manifest->capability_commitments[i];
        int is_public = hala_circuit_text_in_list(
            manifest->public_capabilities,
            manifest->public_capability_count,
            commitment->capability_id);
        int is_internal = hala_circuit_text_in_list(
            manifest->internal_validation_capabilities,
            manifest->internal_validation_capability_count,
            commitment->capability_id);
        HALA_CHECK_ARG(hala_circuit_capability_commitment_complete(commitment));
        HALA_CHECK_ARG(is_public || is_internal);
        HALA_CHECK_ARG(!(is_public && is_internal));
        HALA_CHECK_ARG(strcmp(commitment->current_stage, manifest->stage_name) == 0);
        if (is_public) {
            HALA_CHECK_ARG(strcmp(commitment->commitment, "public_mainline") == 0);
            HALA_CHECK_ARG(strcmp(commitment->promotion_stage, manifest->stage_name) == 0);
            HALA_CHECK_ARG(commitment->integration_target_count > 0u);
        } else {
            HALA_CHECK_ARG(strcmp(commitment->commitment, "internal_validation") == 0);
            HALA_CHECK_ARG(hala_circuit_stage_rank(commitment->promotion_stage) > stage_rank);
        }
        for (j = i + 1u; j < manifest->capability_commitment_count; ++j) {
            HALA_CHECK_ARG(strcmp(
                               commitment->capability_id,
                               manifest->capability_commitments[j].capability_id) != 0);
        }
        for (j = 0u; j < commitment->related_workflow_count; ++j) {
            HALA_CHECK_ARG(hala_circuit_workflow_known(commitment->related_workflows[j]));
        }
        for (j = 0u; j < commitment->acceptance_evidence_count; ++j) {
            HALA_CHECK_ARG(!hala_circuit_text_empty(commitment->acceptance_evidence[j]));
        }
        for (j = 0u; j < commitment->integration_target_count; ++j) {
            HALA_CHECK_ARG(hala_circuit_integration_target_known(commitment->integration_targets[j]));
        }
    }
    bridge_capability = hala_circuit_find_capability_commitment(
        manifest,
        "external_bridge_exit_plan");
    HALA_CHECK_ARG(bridge_capability != NULL);
    if (!hala_circuit_text_empty(bundle->explanation.external_bridge_provider)) {
        HALA_CHECK_ARG(
            strcmp(bundle->explanation.replacement_phase, bridge_capability->promotion_stage) == 0);
    }
    memset(&expected, 0, sizeof(expected));
    HALA_CHECK(hala_circuit_foundation_manifest_build(&expected));
    HALA_CHECK_ARG(manifest->integration_target_count == expected.integration_target_count);
    HALA_CHECK_ARG(manifest->reference_profile_count == expected.reference_profile_count);
    HALA_CHECK_ARG(
        manifest->shared_foundation_alignment_count ==
        expected.shared_foundation_alignment_count);
    HALA_CHECK_ARG(manifest->reference_alignment_count == expected.reference_alignment_count);
    HALA_CHECK_ARG(manifest->external_bridge_count == expected.external_bridge_count);
    HALA_CHECK_ARG(
        manifest->hardware_evaluation_lane_count ==
        expected.hardware_evaluation_lane_count);
    HALA_CHECK_ARG(manifest->asset_path_count == expected.asset_path_count);
    HALA_CHECK_ARG(strcmp(
                       manifest->external_bridge_policy.bridge_scope,
                       expected.external_bridge_policy.bridge_scope) == 0);
    HALA_CHECK_ARG(strcmp(
                       manifest->external_bridge_policy.replacement_phase,
                       expected.external_bridge_policy.replacement_phase) == 0);
    HALA_CHECK_ARG(strcmp(
                       manifest->external_bridge_policy.exit_evidence_asset,
                       expected.external_bridge_policy.exit_evidence_asset) == 0);
    for (i = 0u; i < expected.integration_target_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_text_in_list(
            manifest->integration_targets,
            manifest->integration_target_count,
            expected.integration_targets[i]));
    }
    for (i = 0u; i < expected.reference_profile_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_text_in_list(
            manifest->reference_profiles,
            manifest->reference_profile_count,
            expected.reference_profiles[i]));
    }
    for (i = 0u; i < expected.shared_foundation_alignment_count; ++i) {
        int actual_index = hala_circuit_find_alignment_entry(
            manifest->shared_foundation_alignment,
            manifest->shared_foundation_alignment_count,
            expected.shared_foundation_alignment[i].key);
        HALA_CHECK_ARG(actual_index >= 0);
        HALA_CHECK_ARG(strcmp(
                           manifest->shared_foundation_alignment[actual_index].value,
                           expected.shared_foundation_alignment[i].value) == 0);
    }
    for (i = 0u; i < expected.reference_alignment_count; ++i) {
        int actual_index = hala_circuit_find_alignment_entry(
            manifest->reference_alignment,
            manifest->reference_alignment_count,
            expected.reference_alignment[i].key);
        HALA_CHECK_ARG(actual_index >= 0);
        HALA_CHECK_ARG(strcmp(
                           manifest->reference_alignment[actual_index].value,
                           expected.reference_alignment[i].value) == 0);
    }
    for (i = 0u; i < expected.external_bridge_count; ++i) {
        int actual_index = hala_circuit_find_foundation_external_bridge(
            manifest,
            expected.external_bridges[i].bridge_id);
        HALA_CHECK_ARG(actual_index >= 0);
        HALA_CHECK_ARG(strcmp(
                           manifest->external_bridges[actual_index].upstream,
                           expected.external_bridges[i].upstream) == 0);
        HALA_CHECK_ARG(strcmp(
                           manifest->external_bridges[actual_index].scope,
                           expected.external_bridges[i].scope) == 0);
        HALA_CHECK_ARG(strcmp(
                           manifest->external_bridges[actual_index].commitment,
                           expected.external_bridges[i].commitment) == 0);
        HALA_CHECK_ARG(strcmp(
                           manifest->external_bridges[actual_index].replacement_plan,
                           expected.external_bridges[i].replacement_plan) == 0);
        HALA_CHECK_ARG(strcmp(
                           manifest->external_bridges[actual_index].exit_condition,
                           expected.external_bridges[i].exit_condition) == 0);
    }
    for (i = 0u; i < expected.hardware_evaluation_lane_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_text_in_list(
            manifest->hardware_evaluation_lanes,
            manifest->hardware_evaluation_lane_count,
            expected.hardware_evaluation_lanes[i]));
    }
    for (i = 0u; i < expected.asset_path_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_long_text_in_list(
            manifest->asset_paths,
            manifest->asset_path_count,
            expected.asset_paths[i]));
    }
    HALA_CHECK_ARG(has_schematic_rule);
    HALA_CHECK_ARG(has_topology_rule);
    HALA_CHECK_ARG(has_layout_rule);
    HALA_CHECK_ARG(has_explanation_rule);
    return HALA_OK;
}

HALA_EXPORT const hala_circuit_capability_commitment_t*
hala_circuit_foundation_manifest_capability_commitment(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* capability_id) {
    if (manifest == NULL || manifest->abi_version != HALA_CIRCUIT_SCHEMATIC_ABI_V1) {
        return NULL;
    }
    return hala_circuit_find_capability_commitment(manifest, capability_id);
}

HALA_EXPORT const hala_circuit_foundation_external_bridge_t*
hala_circuit_foundation_manifest_external_bridge(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* bridge_id) {
    int index;
    if (manifest == NULL || manifest->abi_version != HALA_CIRCUIT_SCHEMATIC_ABI_V1) {
        return NULL;
    }
    index = hala_circuit_find_foundation_external_bridge(manifest, bridge_id);
    if (index < 0) {
        return NULL;
    }
    return &manifest->external_bridges[index];
}

HALA_EXPORT const hala_circuit_formal_object_semantic_t*
hala_circuit_foundation_manifest_object_semantic(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* object_id) {
    if (manifest == NULL || manifest->abi_version != HALA_CIRCUIT_SCHEMATIC_ABI_V1) {
        return NULL;
    }
    return hala_circuit_find_object_semantic(manifest, object_id);
}

HALA_EXPORT const hala_circuit_parameter_semantic_t*
hala_circuit_foundation_manifest_parameter_semantic(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* family_id) {
    if (manifest == NULL || manifest->abi_version != HALA_CIRCUIT_SCHEMATIC_ABI_V1) {
        return NULL;
    }
    return hala_circuit_find_parameter_semantic(manifest, family_id);
}

HALA_EXPORT const hala_circuit_result_interpretation_rule_t*
hala_circuit_foundation_manifest_result_rule(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* rule_id) {
    if (manifest == NULL || manifest->abi_version != HALA_CIRCUIT_SCHEMATIC_ABI_V1) {
        return NULL;
    }
    return hala_circuit_find_result_rule(manifest, rule_id);
}

static void hala_circuit_json_write_template_required_entries(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_template_required_entries_t* entries,
    uint32_t indent_level) {
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "workspace_entry");
    hala_circuit_json_append_json_string(writer, entries->workspace_entry);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "project_entry");
    hala_circuit_json_append_json_string(writer, entries->project_entry);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "scheduler_entry");
    hala_circuit_json_append_json_string(writer, entries->scheduler_entry);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "solver_entry");
    hala_circuit_json_append_json_string(writer, entries->solver_entry);
    hala_circuit_json_append_text(writer, "\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

static void hala_circuit_json_write_template_bridge_policy(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_template_bridge_policy_t* policy,
    uint32_t indent_level) {
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "external_bridge_allowed");
    hala_circuit_json_append_text(
        writer,
        policy->external_bridge_allowed != 0u ? "true" : "false");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "required_fields");
    hala_circuit_json_write_text_list(
        writer,
        policy->required_fields,
        policy->required_field_count,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "default_exit_stage");
    hala_circuit_json_append_json_string(writer, policy->default_exit_stage);
    hala_circuit_json_append_text(writer, "\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

static void hala_circuit_json_write_template_hardware_policy(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_template_hardware_policy_t* policy,
    uint32_t indent_level) {
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "default_path");
    hala_circuit_json_append_json_string(writer, policy->default_path);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "promotion_candidates");
    hala_circuit_json_write_text_list(
        writer,
        policy->promotion_candidates,
        policy->promotion_candidate_count,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "promotion_rule");
    hala_circuit_json_append_json_string(writer, policy->promotion_rule);
    hala_circuit_json_append_text(writer, "\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

HALA_EXPORT void hala_circuit_schematic_boundary_confirmation_contract_init(
    hala_circuit_schematic_boundary_confirmation_contract_t* contract) {
    if (contract == NULL) {
        return;
    }
    memset(contract, 0, sizeof(*contract));
    contract->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
}

HALA_EXPORT hala_status_t hala_circuit_schematic_boundary_confirmation_contract_build(
    hala_circuit_schematic_boundary_confirmation_contract_t* contract) {
    HALA_CHECK_PTR(contract);
    hala_circuit_schematic_boundary_confirmation_contract_init(contract);
    hala_circuit_copy_text(
        contract->template_id,
        sizeof(contract->template_id),
        "schematic_boundary_confirmation_contract");
    hala_circuit_copy_text(
        contract->stage_name,
        sizeof(contract->stage_name),
        "foundation_frozen");
    hala_circuit_copy_text(
        contract->workflow_id,
        sizeof(contract->workflow_id),
        "circuit_object_modeling_and_system_boundary_confirmation");
    hala_circuit_copy_text(
        contract->scenario,
        sizeof(contract->scenario),
        "formal boundary confirmation for schematic object modeling");
    hala_circuit_semantic_push_text_list(
        contract->required_objects,
        &contract->required_object_count,
        HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX,
        s_hala_circuit_workspace_required_objects,
        (uint32_t)(sizeof(s_hala_circuit_workspace_required_objects) /
                   sizeof(s_hala_circuit_workspace_required_objects[0])));
    hala_circuit_copy_text(
        contract->required_entries.workspace_entry,
        sizeof(contract->required_entries.workspace_entry),
        "hala.workspace.schematic");
    hala_circuit_copy_text(
        contract->required_entries.project_entry,
        sizeof(contract->required_entries.project_entry),
        "hala.project.circuit");
    hala_circuit_copy_text(
        contract->required_entries.scheduler_entry,
        sizeof(contract->required_entries.scheduler_entry),
        "hala.scheduler.circuit");
    hala_circuit_copy_text(
        contract->required_entries.solver_entry,
        sizeof(contract->required_entries.solver_entry),
        "hala.circuit.solver.config");
    hala_circuit_semantic_push_long_text_list(
        contract->boundary_rules,
        &contract->boundary_rule_count,
        HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
        s_hala_circuit_boundary_confirmation_rules,
        (uint32_t)(sizeof(s_hala_circuit_boundary_confirmation_rules) /
                   sizeof(s_hala_circuit_boundary_confirmation_rules[0])));
    hala_circuit_semantic_push_long_text(
        contract->acceptance_evidence,
        &contract->acceptance_evidence_count,
        HALA_CIRCUIT_REFERENCE_ASSET_MAX,
        "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json");
    hala_circuit_copy_text(
        contract->reference_profile,
        sizeof(contract->reference_profile),
        "ltspice_workflow_reference");
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_schematic_boundary_confirmation_contract_validate(
    const hala_circuit_schematic_boundary_confirmation_contract_t* contract) {
    hala_circuit_schematic_boundary_confirmation_contract_t expected;
    uint32_t i;
    HALA_CHECK_PTR(contract);
    HALA_CHECK_ARG(contract->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(
        hala_circuit_schematic_boundary_confirmation_contract_complete(contract));
    HALA_CHECK(hala_circuit_schematic_boundary_confirmation_contract_build(&expected));
    HALA_CHECK_ARG(strcmp(contract->template_id, expected.template_id) == 0);
    HALA_CHECK_ARG(strcmp(contract->stage_name, expected.stage_name) == 0);
    HALA_CHECK_ARG(strcmp(contract->workflow_id, expected.workflow_id) == 0);
    HALA_CHECK_ARG(strcmp(contract->scenario, expected.scenario) == 0);
    HALA_CHECK_ARG(contract->required_object_count == expected.required_object_count);
    HALA_CHECK_ARG(contract->boundary_rule_count == expected.boundary_rule_count);
    HALA_CHECK_ARG(
        contract->acceptance_evidence_count == expected.acceptance_evidence_count);
    HALA_CHECK_ARG(
        strcmp(
            contract->required_entries.workspace_entry,
            expected.required_entries.workspace_entry) == 0);
    HALA_CHECK_ARG(
        strcmp(contract->required_entries.project_entry, expected.required_entries.project_entry) ==
        0);
    HALA_CHECK_ARG(
        strcmp(
            contract->required_entries.scheduler_entry,
            expected.required_entries.scheduler_entry) == 0);
    HALA_CHECK_ARG(
        strcmp(contract->required_entries.solver_entry, expected.required_entries.solver_entry) ==
        0);
    for (i = 0u; i < contract->required_object_count; ++i) {
        HALA_CHECK_ARG(strcmp(contract->required_objects[i], expected.required_objects[i]) == 0);
    }
    for (i = 0u; i < contract->boundary_rule_count; ++i) {
        HALA_CHECK_ARG(strcmp(contract->boundary_rules[i], expected.boundary_rules[i]) == 0);
    }
    for (i = 0u; i < contract->acceptance_evidence_count; ++i) {
        HALA_CHECK_ARG(
            strcmp(contract->acceptance_evidence[i], expected.acceptance_evidence[i]) == 0);
    }
    HALA_CHECK_ARG(
        strcmp(contract->reference_profile, expected.reference_profile) == 0);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_schematic_boundary_confirmation_contract_format_json(
    const hala_circuit_schematic_boundary_confirmation_contract_t* contract,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    HALA_CHECK_PTR(contract);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK(hala_circuit_schematic_boundary_confirmation_contract_validate(contract));
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "template_id");
    hala_circuit_json_append_json_string(&writer, contract->template_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "stage");
    hala_circuit_json_append_json_string(&writer, contract->stage_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "workflow_id");
    hala_circuit_json_append_json_string(&writer, contract->workflow_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "scenario");
    hala_circuit_json_append_json_string(&writer, contract->scenario);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "required_objects");
    hala_circuit_json_write_text_list(
        &writer,
        contract->required_objects,
        contract->required_object_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "required_entries");
    hala_circuit_json_write_template_required_entries(
        &writer,
        &contract->required_entries,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "boundary_rules");
    hala_circuit_json_write_long_text_list(
        &writer,
        contract->boundary_rules,
        contract->boundary_rule_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "acceptance_evidence");
    hala_circuit_json_write_long_text_list(
        &writer,
        contract->acceptance_evidence,
        contract->acceptance_evidence_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "reference_profile");
    hala_circuit_json_append_json_string(&writer, contract->reference_profile);
    hala_circuit_json_append_text(&writer, "\n}\n");
    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_schematic_boundary_confirmation_contract_write_json_file(
    const hala_circuit_schematic_boundary_confirmation_contract_t* contract,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(contract);
    HALA_CHECK_PTR(path);
    status = hala_circuit_schematic_boundary_confirmation_contract_format_json(
        contract,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_schematic_boundary_confirmation_contract_format_json(
        contract,
        json,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT void hala_circuit_device_library_loading_contract_init(
    hala_circuit_device_library_loading_contract_t* contract) {
    if (contract == NULL) {
        return;
    }
    memset(contract, 0, sizeof(*contract));
    contract->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
}

HALA_EXPORT hala_status_t hala_circuit_device_library_loading_contract_build(
    hala_circuit_device_library_loading_contract_t* contract) {
    HALA_CHECK_PTR(contract);
    hala_circuit_device_library_loading_contract_init(contract);
    hala_circuit_copy_text(
        contract->template_id,
        sizeof(contract->template_id),
        "device_library_loading_contract");
    hala_circuit_copy_text(
        contract->stage_name,
        sizeof(contract->stage_name),
        "foundation_frozen");
    hala_circuit_copy_text(
        contract->workflow_id,
        sizeof(contract->workflow_id),
        "device_and_netlist_asset_loading");
    hala_circuit_copy_text(
        contract->scenario,
        sizeof(contract->scenario),
        "formal device library and netlist asset loading template");
    hala_circuit_semantic_push_text_list(
        contract->required_objects,
        &contract->required_object_count,
        HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX,
        s_hala_circuit_workspace_required_objects,
        (uint32_t)(sizeof(s_hala_circuit_workspace_required_objects) /
                   sizeof(s_hala_circuit_workspace_required_objects[0])));
    hala_circuit_semantic_push_long_text_list(
        contract->required_assets,
        &contract->required_asset_count,
        HALA_CIRCUIT_REFERENCE_ASSET_MAX,
        s_hala_circuit_device_library_required_assets,
        (uint32_t)(sizeof(s_hala_circuit_device_library_required_assets) /
                   sizeof(s_hala_circuit_device_library_required_assets[0])));
    contract->bridge_policy.external_bridge_allowed = 1u;
    hala_circuit_semantic_push_text_list(
        contract->bridge_policy.required_fields,
        &contract->bridge_policy.required_field_count,
        HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
        s_hala_circuit_device_library_bridge_fields,
        (uint32_t)(sizeof(s_hala_circuit_device_library_bridge_fields) /
                   sizeof(s_hala_circuit_device_library_bridge_fields[0])));
    hala_circuit_copy_text(
        contract->bridge_policy.default_exit_stage,
        sizeof(contract->bridge_policy.default_exit_stage),
        "first_usable_capability");
    hala_circuit_semantic_push_long_text(
        contract->acceptance_evidence,
        &contract->acceptance_evidence_count,
        HALA_CIRCUIT_REFERENCE_ASSET_MAX,
        "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json");
    hala_circuit_copy_text(
        contract->reference_profile,
        sizeof(contract->reference_profile),
        "pspice_capability_threshold");
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_device_library_loading_contract_validate(
    const hala_circuit_device_library_loading_contract_t* contract) {
    hala_circuit_device_library_loading_contract_t expected;
    uint32_t i;
    HALA_CHECK_PTR(contract);
    HALA_CHECK_ARG(contract->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(hala_circuit_device_library_loading_contract_complete(contract));
    HALA_CHECK(hala_circuit_device_library_loading_contract_build(&expected));
    HALA_CHECK_ARG(strcmp(contract->template_id, expected.template_id) == 0);
    HALA_CHECK_ARG(strcmp(contract->stage_name, expected.stage_name) == 0);
    HALA_CHECK_ARG(strcmp(contract->workflow_id, expected.workflow_id) == 0);
    HALA_CHECK_ARG(strcmp(contract->scenario, expected.scenario) == 0);
    HALA_CHECK_ARG(contract->required_object_count == expected.required_object_count);
    HALA_CHECK_ARG(contract->required_asset_count == expected.required_asset_count);
    HALA_CHECK_ARG(
        contract->bridge_policy.external_bridge_allowed ==
        expected.bridge_policy.external_bridge_allowed);
    HALA_CHECK_ARG(
        contract->bridge_policy.required_field_count ==
        expected.bridge_policy.required_field_count);
    HALA_CHECK_ARG(
        strcmp(
            contract->bridge_policy.default_exit_stage,
            expected.bridge_policy.default_exit_stage) == 0);
    HALA_CHECK_ARG(
        contract->acceptance_evidence_count == expected.acceptance_evidence_count);
    for (i = 0u; i < contract->required_object_count; ++i) {
        HALA_CHECK_ARG(strcmp(contract->required_objects[i], expected.required_objects[i]) == 0);
    }
    for (i = 0u; i < contract->required_asset_count; ++i) {
        HALA_CHECK_ARG(strcmp(contract->required_assets[i], expected.required_assets[i]) == 0);
    }
    for (i = 0u; i < contract->bridge_policy.required_field_count; ++i) {
        HALA_CHECK_ARG(
            strcmp(
                contract->bridge_policy.required_fields[i],
                expected.bridge_policy.required_fields[i]) == 0);
    }
    for (i = 0u; i < contract->acceptance_evidence_count; ++i) {
        HALA_CHECK_ARG(
            strcmp(contract->acceptance_evidence[i], expected.acceptance_evidence[i]) == 0);
    }
    HALA_CHECK_ARG(
        strcmp(contract->reference_profile, expected.reference_profile) == 0);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_device_library_loading_contract_format_json(
    const hala_circuit_device_library_loading_contract_t* contract,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    HALA_CHECK_PTR(contract);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK(hala_circuit_device_library_loading_contract_validate(contract));
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "template_id");
    hala_circuit_json_append_json_string(&writer, contract->template_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "stage");
    hala_circuit_json_append_json_string(&writer, contract->stage_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "workflow_id");
    hala_circuit_json_append_json_string(&writer, contract->workflow_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "scenario");
    hala_circuit_json_append_json_string(&writer, contract->scenario);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "required_objects");
    hala_circuit_json_write_text_list(
        &writer,
        contract->required_objects,
        contract->required_object_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "required_assets");
    hala_circuit_json_write_long_text_list(
        &writer,
        contract->required_assets,
        contract->required_asset_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "bridge_policy");
    hala_circuit_json_write_template_bridge_policy(
        &writer,
        &contract->bridge_policy,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "acceptance_evidence");
    hala_circuit_json_write_long_text_list(
        &writer,
        contract->acceptance_evidence,
        contract->acceptance_evidence_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "reference_profile");
    hala_circuit_json_append_json_string(&writer, contract->reference_profile);
    hala_circuit_json_append_text(&writer, "\n}\n");
    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_device_library_loading_contract_write_json_file(
    const hala_circuit_device_library_loading_contract_t* contract,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(contract);
    HALA_CHECK_PTR(path);
    status = hala_circuit_device_library_loading_contract_format_json(
        contract,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_device_library_loading_contract_format_json(
        contract,
        json,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT void hala_circuit_solver_condition_setup_contract_init(
    hala_circuit_solver_condition_setup_contract_t* contract) {
    if (contract == NULL) {
        return;
    }
    memset(contract, 0, sizeof(*contract));
    contract->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
}

HALA_EXPORT hala_status_t hala_circuit_solver_condition_setup_contract_build(
    hala_circuit_solver_condition_setup_contract_t* contract) {
    HALA_CHECK_PTR(contract);
    hala_circuit_solver_condition_setup_contract_init(contract);
    hala_circuit_copy_text(
        contract->template_id,
        sizeof(contract->template_id),
        "solver_condition_setup_contract");
    hala_circuit_copy_text(
        contract->stage_name,
        sizeof(contract->stage_name),
        "foundation_frozen");
    hala_circuit_copy_text(
        contract->workflow_id,
        sizeof(contract->workflow_id),
        "solver_strategy_and_operating_condition_configuration");
    hala_circuit_copy_text(
        contract->scenario,
        sizeof(contract->scenario),
        "formal solver strategy and operating condition configuration template");
    hala_circuit_semantic_push_text_list(
        contract->required_objects,
        &contract->required_object_count,
        HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX,
        s_hala_circuit_workspace_required_objects,
        (uint32_t)(sizeof(s_hala_circuit_workspace_required_objects) /
                   sizeof(s_hala_circuit_workspace_required_objects[0])));
    hala_circuit_semantic_push_long_text_list(
        contract->required_outputs,
        &contract->required_output_count,
        HALA_CIRCUIT_REFERENCE_ASSET_MAX,
        s_hala_circuit_solver_condition_required_outputs,
        (uint32_t)(sizeof(s_hala_circuit_solver_condition_required_outputs) /
                   sizeof(s_hala_circuit_solver_condition_required_outputs[0])));
    hala_circuit_semantic_push_text_list(
        contract->required_diagnostics,
        &contract->required_diagnostic_count,
        HALA_CIRCUIT_FOUNDATION_FIELD_MAX,
        s_hala_circuit_solver_condition_required_diagnostics,
        (uint32_t)(sizeof(s_hala_circuit_solver_condition_required_diagnostics) /
                   sizeof(s_hala_circuit_solver_condition_required_diagnostics[0])));
    hala_circuit_copy_text(
        contract->hardware_policy.default_path,
        sizeof(contract->hardware_policy.default_path),
        "cpu_baseline");
    hala_circuit_semantic_push_text_list(
        contract->hardware_policy.promotion_candidates,
        &contract->hardware_policy.promotion_candidate_count,
        HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX,
        s_hala_circuit_solver_condition_promotion_candidates,
        (uint32_t)(sizeof(s_hala_circuit_solver_condition_promotion_candidates) /
                   sizeof(s_hala_circuit_solver_condition_promotion_candidates[0])));
    hala_circuit_copy_text(
        contract->hardware_policy.promotion_rule,
        sizeof(contract->hardware_policy.promotion_rule),
        "promote only after measurable user-visible benefit");
    hala_circuit_copy_text(
        contract->reference_profile,
        sizeof(contract->reference_profile),
        "matlab_simscape_electrical_result_interpretation_threshold");
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_solver_condition_setup_contract_validate(
    const hala_circuit_solver_condition_setup_contract_t* contract) {
    hala_circuit_solver_condition_setup_contract_t expected;
    uint32_t i;
    HALA_CHECK_PTR(contract);
    HALA_CHECK_ARG(contract->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(hala_circuit_solver_condition_setup_contract_complete(contract));
    HALA_CHECK(hala_circuit_solver_condition_setup_contract_build(&expected));
    HALA_CHECK_ARG(strcmp(contract->template_id, expected.template_id) == 0);
    HALA_CHECK_ARG(strcmp(contract->stage_name, expected.stage_name) == 0);
    HALA_CHECK_ARG(strcmp(contract->workflow_id, expected.workflow_id) == 0);
    HALA_CHECK_ARG(strcmp(contract->scenario, expected.scenario) == 0);
    HALA_CHECK_ARG(contract->required_object_count == expected.required_object_count);
    HALA_CHECK_ARG(contract->required_output_count == expected.required_output_count);
    HALA_CHECK_ARG(
        contract->required_diagnostic_count == expected.required_diagnostic_count);
    HALA_CHECK_ARG(
        strcmp(
            contract->hardware_policy.default_path,
            expected.hardware_policy.default_path) == 0);
    HALA_CHECK_ARG(
        contract->hardware_policy.promotion_candidate_count ==
        expected.hardware_policy.promotion_candidate_count);
    HALA_CHECK_ARG(
        strcmp(
            contract->hardware_policy.promotion_rule,
            expected.hardware_policy.promotion_rule) == 0);
    for (i = 0u; i < contract->required_object_count; ++i) {
        HALA_CHECK_ARG(strcmp(contract->required_objects[i], expected.required_objects[i]) == 0);
    }
    for (i = 0u; i < contract->required_output_count; ++i) {
        HALA_CHECK_ARG(strcmp(contract->required_outputs[i], expected.required_outputs[i]) == 0);
    }
    for (i = 0u; i < contract->required_diagnostic_count; ++i) {
        HALA_CHECK_ARG(
            strcmp(
                contract->required_diagnostics[i],
                expected.required_diagnostics[i]) == 0);
    }
    for (i = 0u; i < contract->hardware_policy.promotion_candidate_count; ++i) {
        HALA_CHECK_ARG(
            strcmp(
                contract->hardware_policy.promotion_candidates[i],
                expected.hardware_policy.promotion_candidates[i]) == 0);
    }
    HALA_CHECK_ARG(
        strcmp(contract->reference_profile, expected.reference_profile) == 0);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_solver_condition_setup_contract_format_json(
    const hala_circuit_solver_condition_setup_contract_t* contract,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    HALA_CHECK_PTR(contract);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK(hala_circuit_solver_condition_setup_contract_validate(contract));
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "template_id");
    hala_circuit_json_append_json_string(&writer, contract->template_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "stage");
    hala_circuit_json_append_json_string(&writer, contract->stage_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "workflow_id");
    hala_circuit_json_append_json_string(&writer, contract->workflow_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "scenario");
    hala_circuit_json_append_json_string(&writer, contract->scenario);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "required_objects");
    hala_circuit_json_write_text_list(
        &writer,
        contract->required_objects,
        contract->required_object_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "required_outputs");
    hala_circuit_json_write_long_text_list(
        &writer,
        contract->required_outputs,
        contract->required_output_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "required_diagnostics");
    hala_circuit_json_write_text_list(
        &writer,
        contract->required_diagnostics,
        contract->required_diagnostic_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "hardware_policy");
    hala_circuit_json_write_template_hardware_policy(
        &writer,
        &contract->hardware_policy,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "reference_profile");
    hala_circuit_json_append_json_string(&writer, contract->reference_profile);
    hala_circuit_json_append_text(&writer, "\n}\n");
    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_solver_condition_setup_contract_write_json_file(
    const hala_circuit_solver_condition_setup_contract_t* contract,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(contract);
    HALA_CHECK_PTR(path);
    status = hala_circuit_solver_condition_setup_contract_format_json(
        contract,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_solver_condition_setup_contract_format_json(
        contract,
        json,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_export_template_json(
    const char* template_id,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    HALA_CHECK_PTR(template_id);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    if (strcmp(template_id, "schematic_boundary_confirmation_contract") == 0) {
        hala_circuit_schematic_boundary_confirmation_contract_t contract;
        HALA_CHECK(hala_circuit_schematic_boundary_confirmation_contract_build(&contract));
        return hala_circuit_schematic_boundary_confirmation_contract_format_json(
            &contract,
            buffer,
            buffer_size,
            out_size);
    }
    if (strcmp(template_id, "device_library_loading_contract") == 0) {
        hala_circuit_device_library_loading_contract_t contract;
        HALA_CHECK(hala_circuit_device_library_loading_contract_build(&contract));
        return hala_circuit_device_library_loading_contract_format_json(
            &contract,
            buffer,
            buffer_size,
            out_size);
    }
    if (strcmp(template_id, "solver_condition_setup_contract") == 0) {
        hala_circuit_solver_condition_setup_contract_t contract;
        HALA_CHECK(hala_circuit_solver_condition_setup_contract_build(&contract));
        return hala_circuit_solver_condition_setup_contract_format_json(
            &contract,
            buffer,
            buffer_size,
            out_size);
    }
    return HALA_ERR_INVALID_ARG;
}

HALA_EXPORT void hala_circuit_external_reference_exit_plan_init(
    hala_circuit_external_reference_exit_plan_t* plan) {
    if (plan == NULL) {
        return;
    }
    memset(plan, 0, sizeof(*plan));
    plan->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
    hala_circuit_copy_text(plan->plan_id, sizeof(plan->plan_id), "external_reference_exit");
    hala_circuit_copy_text(plan->stage_name, sizeof(plan->stage_name), "foundation_frozen");
    hala_circuit_copy_text(plan->topic, sizeof(plan->topic), "schematic_modeling");
}

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_add_bridge(
    hala_circuit_external_reference_exit_plan_t* plan,
    const char* bridge_id,
    const char* upstream,
    const char* scope,
    const char* replacement_plan,
    const char* exit_condition) {
    hala_circuit_external_reference_bridge_t* bridge;
    HALA_CHECK_PTR(plan);
    HALA_CHECK_ARG(plan->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(bridge_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(upstream));
    HALA_CHECK_ARG(!hala_circuit_text_empty(scope));
    HALA_CHECK_ARG(!hala_circuit_text_empty(replacement_plan));
    HALA_CHECK_ARG(!hala_circuit_text_empty(exit_condition));
    HALA_CHECK_ARG(plan->bridge_count < HALA_CIRCUIT_EXTERNAL_BRIDGE_MAX);
    HALA_CHECK_ARG(
        hala_circuit_external_reference_exit_plan_find_bridge(plan, bridge_id) < 0);
    bridge = &plan->bridges[plan->bridge_count++];
    memset(bridge, 0, sizeof(*bridge));
    hala_circuit_copy_text(bridge->bridge_id, sizeof(bridge->bridge_id), bridge_id);
    hala_circuit_copy_text(bridge->upstream, sizeof(bridge->upstream), upstream);
    hala_circuit_copy_text(bridge->scope, sizeof(bridge->scope), scope);
    hala_circuit_copy_text(
        bridge->replacement_plan,
        sizeof(bridge->replacement_plan),
        replacement_plan);
    hala_circuit_copy_text(
        bridge->exit_condition,
        sizeof(bridge->exit_condition),
        exit_condition);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_build(
    hala_circuit_external_reference_exit_plan_t* plan) {
    HALA_CHECK_PTR(plan);
    hala_circuit_external_reference_exit_plan_init(plan);
    HALA_CHECK(hala_circuit_external_reference_exit_plan_add_bridge(
        plan,
        "ltspice_workflow_reference",
        "LTspice",
        "workflow comparison, migration wording, and teaching sample organization only",
        "retain self-owned object model and keep LTspice mapping in template assets only",
        "formal schematic objects and teaching samples run end-to-end without LTspice-specific assumptions"));
    HALA_CHECK(hala_circuit_external_reference_exit_plan_add_bridge(
        plan,
        "pspice_capability_threshold",
        "PSpice",
        "capability threshold comparison, template wording, and acceptance result interpretation only",
        "keep self-owned acceptance gates and use PSpice numbers only as benchmark evidence",
        "frozen acceptance cases and solver narratives remain stable on self-owned implementations"));
    HALA_CHECK(hala_circuit_external_reference_exit_plan_add_bridge(
        plan,
        "simscape_result_interpretation_reference",
        "MATLAB Simscape Electrical",
        "result interpretation standards and template threshold comparison only",
        "move all public explanation cards and templates to self-owned interpretation rules",
        "public workflows explain operating conditions and results without Simscape-specific bridge text"));
    HALA_CHECK_ARG(plan->bridge_count == 3u);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_validate(
    const hala_circuit_external_reference_exit_plan_t* plan) {
    hala_circuit_external_reference_exit_plan_t expected;
    uint32_t i;
    uint32_t j;
    HALA_CHECK_PTR(plan);
    HALA_CHECK_ARG(plan->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(plan->plan_id));
    HALA_CHECK_ARG(strcmp(plan->stage_name, "foundation_frozen") == 0);
    HALA_CHECK_ARG(strcmp(plan->topic, "schematic_modeling") == 0);
    HALA_CHECK_ARG(
        plan->bridge_count > 0u && plan->bridge_count <= HALA_CIRCUIT_EXTERNAL_BRIDGE_MAX);
    for (i = 0u; i < plan->bridge_count; ++i) {
        HALA_CHECK_ARG(
            hala_circuit_external_reference_bridge_complete(&plan->bridges[i]));
        for (j = i + 1u; j < plan->bridge_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(plan->bridges[i].bridge_id, plan->bridges[j].bridge_id) != 0);
        }
    }
    HALA_CHECK(hala_circuit_external_reference_exit_plan_build(&expected));
    HALA_CHECK_ARG(strcmp(plan->plan_id, expected.plan_id) == 0);
    HALA_CHECK_ARG(strcmp(plan->stage_name, expected.stage_name) == 0);
    HALA_CHECK_ARG(strcmp(plan->topic, expected.topic) == 0);
    HALA_CHECK_ARG(plan->bridge_count == expected.bridge_count);
    for (i = 0u; i < expected.bridge_count; ++i) {
        int actual_index = hala_circuit_external_reference_exit_plan_find_bridge(
            plan,
            expected.bridges[i].bridge_id);
        HALA_CHECK_ARG(actual_index >= 0);
        HALA_CHECK_ARG(
            strcmp(plan->bridges[actual_index].upstream, expected.bridges[i].upstream) == 0);
        HALA_CHECK_ARG(
            strcmp(plan->bridges[actual_index].scope, expected.bridges[i].scope) == 0);
        HALA_CHECK_ARG(strcmp(
                           plan->bridges[actual_index].replacement_plan,
                           expected.bridges[i].replacement_plan) == 0);
        HALA_CHECK_ARG(strcmp(
                           plan->bridges[actual_index].exit_condition,
                           expected.bridges[i].exit_condition) == 0);
    }
    return HALA_OK;
}

HALA_EXPORT void hala_circuit_hardware_promotion_evaluation_init(
    hala_circuit_hardware_promotion_evaluation_t* evaluation) {
    if (evaluation == NULL) {
        return;
    }
    memset(evaluation, 0, sizeof(*evaluation));
    evaluation->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
    hala_circuit_copy_text(
        evaluation->profile_id,
        sizeof(evaluation->profile_id),
        "hardware_promotion_evaluation");
    hala_circuit_copy_text(
        evaluation->stage_name,
        sizeof(evaluation->stage_name),
        "foundation_frozen");
    hala_circuit_copy_text(
        evaluation->topic,
        sizeof(evaluation->topic),
        "schematic_modeling");
}

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_add_lane(
    hala_circuit_hardware_promotion_evaluation_t* evaluation,
    const char* lane_id,
    const char* scope,
    const char* promotion_rule) {
    hala_circuit_hardware_promotion_lane_t* lane;
    HALA_CHECK_PTR(evaluation);
    HALA_CHECK_ARG(evaluation->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(lane_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(scope));
    HALA_CHECK_ARG(!hala_circuit_text_empty(promotion_rule));
    HALA_CHECK_ARG(
        evaluation->promotion_lane_count < HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX);
    HALA_CHECK_ARG(
        hala_circuit_hardware_promotion_evaluation_find_lane(evaluation, lane_id) < 0);
    lane = &evaluation->promotion_lanes[evaluation->promotion_lane_count++];
    memset(lane, 0, sizeof(*lane));
    hala_circuit_copy_text(lane->lane_id, sizeof(lane->lane_id), lane_id);
    hala_circuit_copy_text(lane->scope, sizeof(lane->scope), scope);
    hala_circuit_copy_text(
        lane->promotion_rule,
        sizeof(lane->promotion_rule),
        promotion_rule);
    return HALA_OK;
}

HALA_EXPORT hala_status_t
hala_circuit_hardware_promotion_evaluation_add_evidence_asset(
    hala_circuit_hardware_promotion_evaluation_t* evaluation,
    const char* asset_path) {
    HALA_CHECK_PTR(evaluation);
    HALA_CHECK_ARG(evaluation->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(asset_path));
    HALA_CHECK_ARG(
        evaluation->evidence_asset_count < HALA_CIRCUIT_REFERENCE_ASSET_MAX);
    HALA_CHECK_ARG(!hala_circuit_long_text_in_list(
        evaluation->evidence_assets,
        evaluation->evidence_asset_count,
        asset_path));
    hala_circuit_copy_text(
        evaluation->evidence_assets[evaluation->evidence_asset_count++],
        HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX,
        asset_path);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_build(
    hala_circuit_hardware_promotion_evaluation_t* evaluation) {
    HALA_CHECK_PTR(evaluation);
    hala_circuit_hardware_promotion_evaluation_init(evaluation);
    hala_circuit_copy_text(
        evaluation->baseline.path,
        sizeof(evaluation->baseline.path),
        "cpu_baseline");
    evaluation->baseline.accepted_min_performance_score = 0.6;
    HALA_CHECK(hala_circuit_hardware_promotion_evaluation_add_lane(
        evaluation,
        "avx2_transient_small_signal_evaluation",
        "transient and small-signal batch path",
        "keep only if end-to-end workflow latency improves"));
    HALA_CHECK(hala_circuit_hardware_promotion_evaluation_add_lane(
        evaluation,
        "avx512_parameter_scan_and_monte_carlo_evaluation",
        "parameter scan and monte carlo batch path",
        "keep only if public operating-condition studies speed up materially"));
    HALA_CHECK(hala_circuit_hardware_promotion_evaluation_add_lane(
        evaluation,
        "cuda_parameter_scan_and_waveform_postprocess_evaluation",
        "large parameter scan and waveform postprocess path",
        "keep only if user-visible throughput improves without splitting error semantics"));
    HALA_CHECK(hala_circuit_hardware_promotion_evaluation_add_evidence_asset(
        evaluation,
        "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json"));
    HALA_CHECK(hala_circuit_hardware_promotion_evaluation_add_evidence_asset(
        evaluation,
        "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json"));
    HALA_CHECK(hala_circuit_hardware_promotion_evaluation_add_evidence_asset(
        evaluation,
        "rsrc/hala-circuit/freeze-stage/solver_condition_lc_startup.json"));
    HALA_CHECK_ARG(evaluation->promotion_lane_count == 3u);
    HALA_CHECK_ARG(evaluation->evidence_asset_count == 3u);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_validate(
    const hala_circuit_hardware_promotion_evaluation_t* evaluation) {
    hala_circuit_hardware_promotion_evaluation_t expected;
    uint32_t i;
    uint32_t j;
    HALA_CHECK_PTR(evaluation);
    HALA_CHECK_ARG(evaluation->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(evaluation->profile_id));
    HALA_CHECK_ARG(strcmp(evaluation->stage_name, "foundation_frozen") == 0);
    HALA_CHECK_ARG(strcmp(evaluation->topic, "schematic_modeling") == 0);
    HALA_CHECK_ARG(!hala_circuit_text_empty(evaluation->baseline.path));
    HALA_CHECK_ARG(isfinite(evaluation->baseline.accepted_min_performance_score));
    HALA_CHECK_ARG(evaluation->baseline.accepted_min_performance_score >= 0.0);
    HALA_CHECK_ARG(evaluation->baseline.accepted_min_performance_score <= 1.0);
    HALA_CHECK_ARG(
        evaluation->promotion_lane_count > 0u &&
        evaluation->promotion_lane_count <= HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX);
    HALA_CHECK_ARG(
        evaluation->evidence_asset_count > 0u &&
        evaluation->evidence_asset_count <= HALA_CIRCUIT_REFERENCE_ASSET_MAX);
    for (i = 0u; i < evaluation->promotion_lane_count; ++i) {
        HALA_CHECK_ARG(
            hala_circuit_hardware_promotion_lane_complete(
                &evaluation->promotion_lanes[i]));
        for (j = i + 1u; j < evaluation->promotion_lane_count; ++j) {
            HALA_CHECK_ARG(strcmp(
                               evaluation->promotion_lanes[i].lane_id,
                               evaluation->promotion_lanes[j].lane_id) != 0);
        }
    }
    for (i = 0u; i < evaluation->evidence_asset_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(evaluation->evidence_assets[i]));
        for (j = i + 1u; j < evaluation->evidence_asset_count; ++j) {
            HALA_CHECK_ARG(
                strcmp(evaluation->evidence_assets[i], evaluation->evidence_assets[j]) != 0);
        }
    }
    HALA_CHECK(hala_circuit_hardware_promotion_evaluation_build(&expected));
    HALA_CHECK_ARG(strcmp(evaluation->profile_id, expected.profile_id) == 0);
    HALA_CHECK_ARG(strcmp(evaluation->stage_name, expected.stage_name) == 0);
    HALA_CHECK_ARG(strcmp(evaluation->topic, expected.topic) == 0);
    HALA_CHECK_ARG(strcmp(evaluation->baseline.path, expected.baseline.path) == 0);
    HALA_CHECK_ARG(fabs(
                       evaluation->baseline.accepted_min_performance_score -
                       expected.baseline.accepted_min_performance_score) <= 1.0e-12);
    HALA_CHECK_ARG(evaluation->promotion_lane_count == expected.promotion_lane_count);
    HALA_CHECK_ARG(evaluation->evidence_asset_count == expected.evidence_asset_count);
    for (i = 0u; i < expected.promotion_lane_count; ++i) {
        int actual_index = hala_circuit_hardware_promotion_evaluation_find_lane(
            evaluation,
            expected.promotion_lanes[i].lane_id);
        HALA_CHECK_ARG(actual_index >= 0);
        HALA_CHECK_ARG(strcmp(
                           evaluation->promotion_lanes[actual_index].scope,
                           expected.promotion_lanes[i].scope) == 0);
        HALA_CHECK_ARG(strcmp(
                           evaluation->promotion_lanes[actual_index].promotion_rule,
                           expected.promotion_lanes[i].promotion_rule) == 0);
    }
    for (i = 0u; i < expected.evidence_asset_count; ++i) {
        HALA_CHECK_ARG(hala_circuit_long_text_in_list(
            evaluation->evidence_assets,
            evaluation->evidence_asset_count,
            expected.evidence_assets[i]));
    }
    return HALA_OK;
}

static void hala_circuit_json_writer_init(
    hala_circuit_json_writer_t* writer,
    char* buffer,
    size_t capacity) {
    if (writer == NULL) {
        return;
    }
    writer->buffer = buffer;
    writer->capacity = capacity;
    writer->used = 0u;
    writer->overflow = 0;
    if (buffer != NULL && capacity > 0u) {
        buffer[0] = '\0';
    }
}

static void hala_circuit_json_append_bytes(
    hala_circuit_json_writer_t* writer,
    const char* text,
    size_t length) {
    size_t copy_length = 0u;
    size_t write_offset = 0u;
    size_t writable = 0u;
    if (writer == NULL || text == NULL || length == 0u) {
        return;
    }
    if (writer->buffer != NULL && writer->capacity > 0u) {
        write_offset = writer->used;
        if (write_offset >= writer->capacity - 1u) {
            writer->overflow = 1;
        } else {
            writable = (writer->capacity - 1u) - write_offset;
            copy_length = HALA_MIN(length, writable);
            if (copy_length > 0u) {
                memcpy(writer->buffer + write_offset, text, copy_length);
            }
            if (copy_length < length) {
                writer->overflow = 1;
            }
        }
    }
    writer->used += length;
}

static void hala_circuit_json_append_char(
    hala_circuit_json_writer_t* writer,
    char value) {
    hala_circuit_json_append_bytes(writer, &value, 1u);
}

static void hala_circuit_json_append_text(
    hala_circuit_json_writer_t* writer,
    const char* text) {
    if (text == NULL) {
        return;
    }
    hala_circuit_json_append_bytes(writer, text, strlen(text));
}

static void hala_circuit_json_append_indent(
    hala_circuit_json_writer_t* writer,
    uint32_t level) {
    uint32_t i;
    for (i = 0u; i < level; ++i) {
        hala_circuit_json_append_text(writer, "  ");
    }
}

static void hala_circuit_json_append_uint32(
    hala_circuit_json_writer_t* writer,
    uint32_t value) {
    char text[32];
    int written = snprintf(text, sizeof(text), "%u", (unsigned)value);
    if (written > 0 && (size_t)written < sizeof(text)) {
        hala_circuit_json_append_bytes(writer, text, (size_t)written);
    }
}

static void hala_circuit_json_append_size(
    hala_circuit_json_writer_t* writer,
    size_t value) {
    char text[32];
    int written = snprintf(text, sizeof(text), "%zu", value);
    if (written > 0 && (size_t)written < sizeof(text)) {
        hala_circuit_json_append_bytes(writer, text, (size_t)written);
    }
}

static void hala_circuit_json_append_double(
    hala_circuit_json_writer_t* writer,
    double value) {
    char text[64];
    int written;
    double rounded;
    if (!isfinite(value)) {
        hala_circuit_json_append_text(writer, "null");
        return;
    }
    rounded = floor(value);
    if (fabs(value - rounded) <= 1.0e-12 && fabs(value) < 9007199254740992.0) {
        written = snprintf(text, sizeof(text), "%.1f", value);
    } else {
        written = snprintf(text, sizeof(text), "%.17g", value);
    }
    if (written > 0 && (size_t)written < sizeof(text)) {
        hala_circuit_json_append_bytes(writer, text, (size_t)written);
    }
}

static void hala_circuit_json_append_bool(
    hala_circuit_json_writer_t* writer,
    int value) {
    hala_circuit_json_append_text(writer, value ? "true" : "false");
}

static void hala_circuit_json_append_json_string(
    hala_circuit_json_writer_t* writer,
    const char* text) {
    const unsigned char* cursor = (const unsigned char*)(text != NULL ? text : "");
    hala_circuit_json_append_char(writer, '"');
    while (*cursor != 0u) {
        char escape[7];
        switch (*cursor) {
            case '\"':
                hala_circuit_json_append_text(writer, "\\\"");
                break;
            case '\\':
                hala_circuit_json_append_text(writer, "\\\\");
                break;
            case '\b':
                hala_circuit_json_append_text(writer, "\\b");
                break;
            case '\f':
                hala_circuit_json_append_text(writer, "\\f");
                break;
            case '\n':
                hala_circuit_json_append_text(writer, "\\n");
                break;
            case '\r':
                hala_circuit_json_append_text(writer, "\\r");
                break;
            case '\t':
                hala_circuit_json_append_text(writer, "\\t");
                break;
            default:
                if (*cursor < 0x20u) {
                    int written = snprintf(escape, sizeof(escape), "\\u%04x", (unsigned)*cursor);
                    if (written > 0 && (size_t)written < sizeof(escape)) {
                        hala_circuit_json_append_bytes(writer, escape, (size_t)written);
                    }
                } else {
                    hala_circuit_json_append_char(writer, (char)*cursor);
                }
                break;
        }
        ++cursor;
    }
    hala_circuit_json_append_char(writer, '"');
}

static void hala_circuit_json_append_key(
    hala_circuit_json_writer_t* writer,
    uint32_t indent_level,
    const char* key) {
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_json_string(writer, key);
    hala_circuit_json_append_text(writer, ": ");
}

static hala_status_t hala_circuit_json_finalize(
    hala_circuit_json_writer_t* writer,
    size_t* out_size) {
    size_t required;
    size_t terminator_offset;
    HALA_CHECK_PTR(writer);
    HALA_CHECK_ARG(writer->buffer == NULL ? writer->capacity == 0u : writer->capacity > 0u);
    HALA_CHECK_ARG(writer->used < SIZE_MAX);
    required = writer->used + 1u;
    if (out_size != NULL) {
        *out_size = required;
    }
    if (writer->buffer != NULL) {
        terminator_offset = HALA_MIN(writer->used, writer->capacity - 1u);
        writer->buffer[terminator_offset] = '\0';
        if (required > writer->capacity || writer->overflow) {
            return (hala_status_t)HALA_ERR_OVERFLOW;
        }
    }
    return HALA_OK;
}

static const char* hala_circuit_port_direction_name(
    hala_circuit_port_direction_t direction) {
    switch (direction) {
        case HALA_CIRCUIT_PORT_INPUT:
            return "input";
        case HALA_CIRCUIT_PORT_OUTPUT:
            return "output";
        case HALA_CIRCUIT_PORT_BIDIRECTIONAL:
            return "bidirectional";
        case HALA_CIRCUIT_PORT_POWER:
            return "power";
        case HALA_CIRCUIT_PORT_GROUND:
            return "ground";
        default:
            return "unknown";
    }
}

static void hala_circuit_json_write_text_list(
    hala_circuit_json_writer_t* writer,
    const char items[][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX],
    uint32_t count,
    uint32_t indent_level) {
    uint32_t i;
    if (count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u; i < count; ++i) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_json_string(writer, items[i]);
        if (i + 1u < count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, ']');
}

static void hala_circuit_json_write_long_text_list(
    hala_circuit_json_writer_t* writer,
    const char items[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t count,
    uint32_t indent_level) {
    uint32_t i;
    if (count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u; i < count; ++i) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_json_string(writer, items[i]);
        if (i + 1u < count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, ']');
}

static void hala_circuit_json_write_const_text_list(
    hala_circuit_json_writer_t* writer,
    const char* const* items,
    uint32_t count,
    uint32_t indent_level) {
    uint32_t i;
    if (count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u; i < count; ++i) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_json_string(writer, items[i]);
        if (i + 1u < count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, ']');
}

static void hala_circuit_json_write_alignment_map(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_alignment_entry_t* entries,
    uint32_t count,
    uint32_t indent_level) {
    uint32_t i;
    if (count == 0u) {
        hala_circuit_json_append_text(writer, "{}");
        return;
    }
    hala_circuit_json_append_text(writer, "{\n");
    for (i = 0u; i < count; ++i) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_json_string(writer, entries[i].key);
        hala_circuit_json_append_text(writer, ": ");
        hala_circuit_json_append_json_string(writer, entries[i].value);
        if (i + 1u < count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

static void hala_circuit_json_write_foundation_external_bridges(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_foundation_external_bridge_t* bridges,
    uint32_t count,
    uint32_t indent_level) {
    uint32_t i;
    if (count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u; i < count; ++i) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "bridge_id");
        hala_circuit_json_append_json_string(writer, bridges[i].bridge_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "upstream");
        hala_circuit_json_append_json_string(writer, bridges[i].upstream);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "scope");
        hala_circuit_json_append_json_string(writer, bridges[i].scope);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "commitment");
        hala_circuit_json_append_json_string(writer, bridges[i].commitment);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "replacement_plan");
        hala_circuit_json_append_json_string(writer, bridges[i].replacement_plan);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "exit_condition");
        hala_circuit_json_append_json_string(writer, bridges[i].exit_condition);
        hala_circuit_json_append_char(writer, '\n');
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_char(writer, '}');
        if (i + 1u < count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, ']');
}

static void hala_circuit_json_write_component_parameters(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_component_record_t* component,
    uint32_t indent_level) {
    uint32_t i;
    if (component == NULL || component->parameter_count == 0u) {
        hala_circuit_json_append_text(writer, "{}");
        return;
    }
    hala_circuit_json_append_text(writer, "{\n");
    for (i = 0u; i < component->parameter_count; ++i) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_json_string(writer, component->parameters[i].key);
        hala_circuit_json_append_text(writer, ": ");
        hala_circuit_json_append_double(writer, component->parameters[i].value);
        if (i + 1u < component->parameter_count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

static hala_status_t hala_circuit_json_write_topology_adjacency_matrix(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_topology_table_t* topology,
    uint32_t indent_level) {
    uint32_t* counts = NULL;
    uint32_t branch_index;
    uint32_t row;
    uint32_t col;
    size_t total_cells;
    HALA_CHECK_PTR(writer);
    HALA_CHECK_PTR(topology);
    if (topology->node_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
        return HALA_OK;
    }
    HALA_CHECK_ARG((size_t)topology->node_count <= SIZE_MAX / (size_t)topology->node_count);
    total_cells = (size_t)topology->node_count * (size_t)topology->node_count;
    counts = (uint32_t*)hala_calloc(total_cells, sizeof(*counts));
    HALA_CHECK_ALLOC(counts);
    for (branch_index = 0u; branch_index < topology->branch_count; ++branch_index) {
        const hala_circuit_topology_branch_t* branch = &topology->branches[branch_index];
        size_t forward = (size_t)branch->source_node_index * (size_t)topology->node_count +
                         (size_t)branch->target_node_index;
        size_t backward = (size_t)branch->target_node_index * (size_t)topology->node_count +
                          (size_t)branch->source_node_index;
        counts[forward] += 1u;
        counts[backward] += 1u;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (row = 0u; row < topology->node_count; ++row) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_char(writer, '[');
        for (col = 0u; col < topology->node_count; ++col) {
            if (col > 0u) {
                hala_circuit_json_append_text(writer, ", ");
            }
            hala_circuit_json_append_double(
                writer,
                (double)counts[(size_t)row * (size_t)topology->node_count + (size_t)col]);
        }
        hala_circuit_json_append_char(writer, ']');
        if (row + 1u < topology->node_count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, ']');
    hala_free(counts);
    return HALA_OK;
}

static void hala_circuit_json_write_topology_incidence_matrix(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_topology_table_t* topology,
    uint32_t indent_level) {
    uint32_t row;
    uint32_t col;
    if (topology == NULL || topology->node_count == 0u || topology->branch_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (row = 0u; row < topology->node_count; ++row) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_char(writer, '[');
        for (col = 0u; col < topology->branch_count; ++col) {
            const hala_circuit_topology_branch_t* branch = &topology->branches[col];
            double value = 0.0;
            if (branch->source_node_index == row) {
                value = 1.0;
            } else if (branch->target_node_index == row) {
                value = -1.0;
            }
            if (col > 0u) {
                hala_circuit_json_append_text(writer, ", ");
            }
            hala_circuit_json_append_double(writer, value);
        }
        hala_circuit_json_append_char(writer, ']');
        if (row + 1u < topology->node_count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, ']');
}

static hala_status_t hala_circuit_json_write_file_bytes(
    const char* path,
    const char* text,
    size_t length) {
    FILE* file;
    HALA_CHECK_PTR(path);
    HALA_CHECK_PTR(text);
    file = fopen(path, "wb");
    if (file == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    if (length > 0u && fwrite(text, 1u, length, file) != length) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fflush(file) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fclose(file) != 0) {
        return (hala_status_t)HALA_ERR_IO;
    }
    return HALA_OK;
}

static hala_status_t hala_circuit_get_current_directory(char* buffer, size_t capacity) {
    HALA_CHECK_PTR(buffer);
    HALA_CHECK_ARG(capacity > 0u);
#if defined(_WIN32)
    if (_getcwd(buffer, (int)capacity) == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
#else
    if (getcwd(buffer, capacity) == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
#endif
    return HALA_OK;
}

static int hala_circuit_trim_path_to_parent(char* path) {
    char* last_forward;
    char* last_backward;
    char* last_separator;
    size_t length;
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    length = strlen(path);
    while (length > 0u && (path[length - 1u] == '/' || path[length - 1u] == '\\')) {
        if (length == 1u || (length == 3u && path[1] == ':')) {
            return 0;
        }
        path[length - 1u] = '\0';
        length -= 1u;
    }
    last_forward = strrchr(path, '/');
    last_backward = strrchr(path, '\\');
    last_separator =
        (last_forward != NULL && (last_backward == NULL || last_forward > last_backward))
            ? last_forward
            : last_backward;
    if (last_separator == NULL) {
        return 0;
    }
    if (last_separator == path) {
        path[1] = '\0';
        return 1;
    }
    if (last_separator == path + 2 && path[1] == ':') {
        path[3] = '\0';
        return 1;
    }
    *last_separator = '\0';
    return 1;
}

static hala_status_t hala_circuit_join_path(
    char* out_path,
    size_t out_capacity,
    const char* left,
    const char* right) {
    size_t left_len;
    int written;
    HALA_CHECK_PTR(out_path);
    HALA_CHECK_PTR(left);
    HALA_CHECK_PTR(right);
    HALA_CHECK_ARG(out_capacity > 0u);
    left_len = strlen(left);
    written = snprintf(
        out_path,
        out_capacity,
        "%s%s%s",
        left,
        (left_len > 0u && left[left_len - 1u] != '/' && left[left_len - 1u] != '\\') ? "/" : "",
        right);
    HALA_CHECK_ARG(written >= 0);
    HALA_CHECK_ARG((size_t)written < out_capacity);
    return HALA_OK;
}

static int hala_circuit_path_exists(const char* path) {
    FILE* file;
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    fclose(file);
    return 1;
}

static hala_status_t hala_circuit_resolve_project_root_from_base(
    char* base_path,
    char* out_root,
    size_t out_capacity) {
    char probe[1024];
    HALA_CHECK_PTR(base_path);
    HALA_CHECK_PTR(out_root);
    HALA_CHECK_ARG(out_capacity > 0u);
    while (base_path[0] != '\0') {
        if (hala_circuit_join_path(
                probe,
                sizeof(probe),
                base_path,
                "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json") == HALA_OK &&
            hala_circuit_path_exists(probe)) {
            hala_circuit_copy_text(out_root, out_capacity, base_path);
            return HALA_OK;
        }
        if (!hala_circuit_trim_path_to_parent(base_path)) {
            break;
        }
    }
    return (hala_status_t)HALA_ERR_IO;
}

static hala_status_t hala_circuit_locate_project_root(
    char* out_root,
    size_t out_capacity) {
    char cwd[1024];
    char probe[1024];
    const char* env_root = getenv("HALA_CIRCUIT_PROJECT_ROOT");
    HALA_CHECK_PTR(out_root);
    HALA_CHECK_ARG(out_capacity > 0u);
    if (env_root != NULL && env_root[0] != '\0') {
        HALA_CHECK(hala_circuit_join_path(
            probe,
            sizeof(probe),
            env_root,
            "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json"));
        if (hala_circuit_path_exists(probe)) {
            hala_circuit_copy_text(out_root, out_capacity, env_root);
            return HALA_OK;
        }
    }
    HALA_CHECK(hala_circuit_get_current_directory(cwd, sizeof(cwd)));
    return hala_circuit_resolve_project_root_from_base(cwd, out_root, out_capacity);
}

static uint32_t hala_circuit_sha256_rotr32(uint32_t value, uint32_t shift) {
    return (value >> shift) | (value << (32u - shift));
}

static void hala_circuit_sha256_hex(
    const void* data,
    size_t size,
    char digest_hex[65]) {
    static const uint32_t initial_state[8] = {
        UINT32_C(0x6a09e667), UINT32_C(0xbb67ae85), UINT32_C(0x3c6ef372), UINT32_C(0xa54ff53a),
        UINT32_C(0x510e527f), UINT32_C(0x9b05688c), UINT32_C(0x1f83d9ab), UINT32_C(0x5be0cd19),
    };
    static const uint32_t round_constants[64] = {
        UINT32_C(0x428a2f98), UINT32_C(0x71374491), UINT32_C(0xb5c0fbcf), UINT32_C(0xe9b5dba5),
        UINT32_C(0x3956c25b), UINT32_C(0x59f111f1), UINT32_C(0x923f82a4), UINT32_C(0xab1c5ed5),
        UINT32_C(0xd807aa98), UINT32_C(0x12835b01), UINT32_C(0x243185be), UINT32_C(0x550c7dc3),
        UINT32_C(0x72be5d74), UINT32_C(0x80deb1fe), UINT32_C(0x9bdc06a7), UINT32_C(0xc19bf174),
        UINT32_C(0xe49b69c1), UINT32_C(0xefbe4786), UINT32_C(0x0fc19dc6), UINT32_C(0x240ca1cc),
        UINT32_C(0x2de92c6f), UINT32_C(0x4a7484aa), UINT32_C(0x5cb0a9dc), UINT32_C(0x76f988da),
        UINT32_C(0x983e5152), UINT32_C(0xa831c66d), UINT32_C(0xb00327c8), UINT32_C(0xbf597fc7),
        UINT32_C(0xc6e00bf3), UINT32_C(0xd5a79147), UINT32_C(0x06ca6351), UINT32_C(0x14292967),
        UINT32_C(0x27b70a85), UINT32_C(0x2e1b2138), UINT32_C(0x4d2c6dfc), UINT32_C(0x53380d13),
        UINT32_C(0x650a7354), UINT32_C(0x766a0abb), UINT32_C(0x81c2c92e), UINT32_C(0x92722c85),
        UINT32_C(0xa2bfe8a1), UINT32_C(0xa81a664b), UINT32_C(0xc24b8b70), UINT32_C(0xc76c51a3),
        UINT32_C(0xd192e819), UINT32_C(0xd6990624), UINT32_C(0xf40e3585), UINT32_C(0x106aa070),
        UINT32_C(0x19a4c116), UINT32_C(0x1e376c08), UINT32_C(0x2748774c), UINT32_C(0x34b0bcb5),
        UINT32_C(0x391c0cb3), UINT32_C(0x4ed8aa4a), UINT32_C(0x5b9cca4f), UINT32_C(0x682e6ff3),
        UINT32_C(0x748f82ee), UINT32_C(0x78a5636f), UINT32_C(0x84c87814), UINT32_C(0x8cc70208),
        UINT32_C(0x90befffa), UINT32_C(0xa4506ceb), UINT32_C(0xbef9a3f7), UINT32_C(0xc67178f2),
    };
    static const char hex_digits[] = "0123456789abcdef";
    const uint8_t* bytes = (const uint8_t*)data;
    uint32_t state[8];
    uint64_t bit_length;
    uint32_t total_blocks;
    uint32_t block_index;
    uint32_t output_index;
    if (digest_hex == NULL) {
        return;
    }
    for (output_index = 0u; output_index < 8u; ++output_index) {
        state[output_index] = initial_state[output_index];
    }
    bit_length = ((uint64_t)size) * UINT64_C(8);
    total_blocks = (uint32_t)(((size + 9u) + 63u) / 64u);
    for (block_index = 0u; block_index < total_blocks; ++block_index) {
        uint8_t chunk[64];
        uint32_t words[64];
        uint32_t i;
        uint32_t a;
        uint32_t b;
        uint32_t c;
        uint32_t d;
        uint32_t e;
        uint32_t f;
        uint32_t g;
        uint32_t h;
        size_t block_offset = (size_t)block_index * 64u;
        memset(chunk, 0, sizeof(chunk));
        for (i = 0u; i < 64u; ++i) {
            size_t src_index = block_offset + (size_t)i;
            if (src_index < size) {
                chunk[i] = bytes[src_index];
            } else if (src_index == size) {
                chunk[i] = 0x80u;
            }
        }
        if (block_index == (total_blocks - 1u)) {
            chunk[56] = (uint8_t)(bit_length >> 56);
            chunk[57] = (uint8_t)(bit_length >> 48);
            chunk[58] = (uint8_t)(bit_length >> 40);
            chunk[59] = (uint8_t)(bit_length >> 32);
            chunk[60] = (uint8_t)(bit_length >> 24);
            chunk[61] = (uint8_t)(bit_length >> 16);
            chunk[62] = (uint8_t)(bit_length >> 8);
            chunk[63] = (uint8_t)bit_length;
        }
        for (i = 0u; i < 16u; ++i) {
            words[i] =
                ((uint32_t)chunk[i * 4u] << 24) |
                ((uint32_t)chunk[i * 4u + 1u] << 16) |
                ((uint32_t)chunk[i * 4u + 2u] << 8) |
                (uint32_t)chunk[i * 4u + 3u];
        }
        for (i = 16u; i < 64u; ++i) {
            uint32_t s0 =
                hala_circuit_sha256_rotr32(words[i - 15u], 7u) ^
                hala_circuit_sha256_rotr32(words[i - 15u], 18u) ^
                (words[i - 15u] >> 3u);
            uint32_t s1 =
                hala_circuit_sha256_rotr32(words[i - 2u], 17u) ^
                hala_circuit_sha256_rotr32(words[i - 2u], 19u) ^
                (words[i - 2u] >> 10u);
            words[i] = words[i - 16u] + s0 + words[i - 7u] + s1;
        }
        a = state[0];
        b = state[1];
        c = state[2];
        d = state[3];
        e = state[4];
        f = state[5];
        g = state[6];
        h = state[7];
        for (i = 0u; i < 64u; ++i) {
            uint32_t s1 = hala_circuit_sha256_rotr32(e, 6u) ^
                          hala_circuit_sha256_rotr32(e, 11u) ^
                          hala_circuit_sha256_rotr32(e, 25u);
            uint32_t choice = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + s1 + choice + round_constants[i] + words[i];
            uint32_t s0 = hala_circuit_sha256_rotr32(a, 2u) ^
                          hala_circuit_sha256_rotr32(a, 13u) ^
                          hala_circuit_sha256_rotr32(a, 22u);
            uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = s0 + majority;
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
    for (output_index = 0u; output_index < 8u; ++output_index) {
        uint32_t word = state[output_index];
        uint32_t nibble_index;
        for (nibble_index = 0u; nibble_index < 8u; ++nibble_index) {
            uint32_t shift = 28u - (nibble_index * 4u);
            digest_hex[(output_index * 8u) + nibble_index] =
                hex_digits[(word >> shift) & 0x0fu];
        }
    }
    digest_hex[64] = '\0';
}

static hala_status_t hala_circuit_read_binary_file(
    const char* path,
    uint8_t** out_bytes,
    size_t* out_size) {
    FILE* file;
    long file_size;
    uint8_t* bytes = NULL;
    HALA_CHECK_PTR(path);
    HALA_CHECK_PTR(out_bytes);
    HALA_CHECK_PTR(out_size);
    *out_bytes = NULL;
    *out_size = 0u;
    file = fopen(path, "rb");
    if (file == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    file_size = ftell(file);
    if (file_size < 0L) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    if (file_size > 0L) {
        bytes = (uint8_t*)hala_calloc((size_t)file_size, sizeof(*bytes));
        HALA_CHECK_ALLOC(bytes);
        if (fread(bytes, 1u, (size_t)file_size, file) != (size_t)file_size) {
            hala_free(bytes);
            fclose(file);
            return (hala_status_t)HALA_ERR_IO;
        }
    }
    if (fclose(file) != 0) {
        hala_free(bytes);
        return (hala_status_t)HALA_ERR_IO;
    }
    *out_bytes = bytes;
    *out_size = (size_t)file_size;
    return HALA_OK;
}

static const hala_circuit_asset_entry_t* hala_circuit_find_asset_entry(
    const char* asset_name) {
    uint32_t i;
    if (hala_circuit_text_empty(asset_name)) {
        return NULL;
    }
    for (i = 0u;
         i < (uint32_t)(sizeof(s_hala_circuit_asset_index) /
                        sizeof(s_hala_circuit_asset_index[0]));
         ++i) {
        if (strcmp(s_hala_circuit_asset_index[i].asset_name, asset_name) == 0) {
            return &s_hala_circuit_asset_index[i];
        }
    }
    return NULL;
}

static hala_status_t hala_circuit_resolve_runtime_asset_path(
    const char* asset_path,
    char* out_path,
    size_t out_capacity) {
    char project_root[1024];
    HALA_CHECK_PTR(asset_path);
    HALA_CHECK_PTR(out_path);
    HALA_CHECK_ARG(out_capacity > 0u);
    if (hala_circuit_locate_project_root(project_root, sizeof(project_root)) == HALA_OK &&
        hala_circuit_join_path(out_path, out_capacity, project_root, asset_path) == HALA_OK &&
        hala_circuit_path_exists(out_path)) {
        return HALA_OK;
    }
    hala_circuit_copy_text(out_path, out_capacity, asset_path);
    return HALA_OK;
}

static hala_status_t hala_circuit_resolve_asset_path_from_root(
    const char* root_path,
    const char* asset_path,
    char* out_path,
    size_t out_capacity) {
    HALA_CHECK_PTR(asset_path);
    HALA_CHECK_PTR(out_path);
    HALA_CHECK_ARG(out_capacity > 0u);
    if (root_path != NULL && root_path[0] != '\0') {
        return hala_circuit_join_path(out_path, out_capacity, root_path, asset_path);
    }
    return hala_circuit_resolve_runtime_asset_path(asset_path, out_path, out_capacity);
}

static hala_status_t hala_circuit_create_directory(const char* path) {
    int rc;
    HALA_CHECK_PTR(path);
    HALA_CHECK_ARG(path[0] != '\0');
#if defined(_WIN32)
    rc = _mkdir(path);
#else
    rc = mkdir(path, 0777);
#endif
    if (rc == 0 || errno == EEXIST) {
        return HALA_OK;
    }
    return (hala_status_t)HALA_ERR_IO;
}

static hala_status_t hala_circuit_ensure_directory_tree(const char* path) {
    char partial[1024];
    size_t length;
    size_t i;
    size_t start = 0u;
    hala_status_t status = HALA_OK;

    HALA_CHECK_PTR(path);
    HALA_CHECK_ARG(path[0] != '\0');

    length = strlen(path);
    HALA_CHECK_ARG(length < sizeof(partial));
    memcpy(partial, path, length + 1u);

    while (length > 1u &&
           (partial[length - 1u] == '/' || partial[length - 1u] == '\\')) {
        if (length == 3u && partial[1] == ':') {
            break;
        }
        partial[length - 1u] = '\0';
        --length;
    }

    if (length >= 3u &&
        partial[1] == ':' &&
        (partial[2] == '/' || partial[2] == '\\')) {
        start = 3u;
    } else if (partial[0] == '/' || partial[0] == '\\') {
        start = 1u;
    }

    for (i = start; i < length; ++i) {
        char saved;
        if (partial[i] != '/' && partial[i] != '\\') {
            continue;
        }
        saved = partial[i];
        partial[i] = '\0';
        if (partial[0] != '\0') {
            status = hala_circuit_create_directory(partial);
            if (status != HALA_OK) {
                partial[i] = saved;
                return status;
            }
        }
        partial[i] = saved;
    }

    return hala_circuit_create_directory(partial);
}

HALA_EXPORT int32_t hala_circuit_asset_index_count(void) {
    return (int32_t)(sizeof(s_hala_circuit_asset_index) /
                     sizeof(s_hala_circuit_asset_index[0]));
}

HALA_EXPORT const hala_circuit_asset_entry_t* hala_circuit_asset_index_at(
    int32_t index) {
    if (index < 0 || index >= hala_circuit_asset_index_count()) {
        return NULL;
    }
    return &s_hala_circuit_asset_index[index];
}

HALA_EXPORT int32_t hala_circuit_frozen_asset_count(void) {
    return hala_circuit_asset_index_count();
}

HALA_EXPORT const char* hala_circuit_frozen_asset_path_at(int32_t index) {
    const hala_circuit_asset_entry_t* entry = hala_circuit_asset_index_at(index);
    return entry == NULL ? NULL : entry->asset_path;
}

HALA_EXPORT int32_t hala_circuit_frozen_asset_name_count(void) {
    return hala_circuit_asset_index_count();
}

HALA_EXPORT const char* hala_circuit_frozen_asset_name_at(int32_t index) {
    const hala_circuit_asset_entry_t* entry = hala_circuit_asset_index_at(index);
    return entry == NULL ? NULL : entry->asset_name;
}

HALA_EXPORT const char* hala_circuit_frozen_asset_path_by_name(
    const char* asset_name) {
    const hala_circuit_asset_entry_t* entry = hala_circuit_find_asset_entry(asset_name);
    return entry == NULL ? NULL : entry->asset_path;
}

HALA_EXPORT hala_status_t hala_circuit_load_frozen_asset_text(
    const char* asset_name,
    char* buffer,
    size_t buffer_size,
    size_t* out_text_size) {
    const hala_circuit_asset_entry_t* entry;
    char resolved_path[1024];
    uint8_t* bytes = NULL;
    size_t byte_count = 0u;
    hala_status_t status;

    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);

    entry = hala_circuit_find_asset_entry(asset_name);
    if (entry == NULL) {
        if (out_text_size != NULL) {
            *out_text_size = 0u;
        }
        return (hala_status_t)HALA_ERR_INVALID_ARG;
    }

    HALA_CHECK(hala_circuit_resolve_runtime_asset_path(
        entry->asset_path,
        resolved_path,
        sizeof(resolved_path)));
    status = hala_circuit_read_binary_file(resolved_path, &bytes, &byte_count);
    if (status != HALA_OK) {
        if (out_text_size != NULL) {
            *out_text_size = 0u;
        }
        return status;
    }

    if (out_text_size != NULL) {
        *out_text_size = byte_count + 1u;
    }
    if (buffer == NULL) {
        hala_free(bytes);
        return HALA_OK;
    }
    if (buffer_size < byte_count + 1u) {
        hala_free(bytes);
        return (hala_status_t)HALA_ERR_OVERFLOW;
    }
    if (byte_count > 0u && bytes != NULL) {
        memcpy(buffer, bytes, byte_count);
    }
    buffer[byte_count] = '\0';
    hala_free(bytes);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_archive_assets(
    const char* root_path,
    hala_circuit_archived_asset_t* archived_assets,
    int32_t archived_capacity,
    int32_t* archived_count) {
    int32_t total = hala_circuit_frozen_asset_count();
    int32_t i;

    HALA_CHECK_PTR(root_path);
    HALA_CHECK_ARG(root_path[0] != '\0');
    HALA_CHECK_ARG(archived_capacity >= 0);
    if (archived_assets == NULL && archived_capacity != 0) {
        return (hala_status_t)HALA_ERR_INVALID_ARG;
    }
    if (archived_assets != NULL && archived_capacity < total) {
        if (archived_count != NULL) {
            *archived_count = total;
        }
        return (hala_status_t)HALA_ERR_RESOURCE;
    }
    if (archived_count != NULL) {
        *archived_count = total;
    }

    HALA_CHECK(hala_circuit_ensure_directory_tree(root_path));
    for (i = 0; i < total; ++i) {
        const hala_circuit_asset_entry_t* entry = hala_circuit_asset_index_at(i);
        char source_path[1024];
        char archived_path[1024];
        char archived_directory[1024];
        uint8_t* bytes = NULL;
        size_t byte_count = 0u;
        hala_status_t status;

        if (entry == NULL) {
            return (hala_status_t)HALA_ERR_STATE;
        }

        HALA_CHECK(hala_circuit_resolve_runtime_asset_path(
            entry->asset_path,
            source_path,
            sizeof(source_path)));
        HALA_CHECK(hala_circuit_join_path(
            archived_path,
            sizeof(archived_path),
            root_path,
            entry->asset_path));
        hala_circuit_copy_text(
            archived_directory,
            sizeof(archived_directory),
            archived_path);
        if (!hala_circuit_trim_path_to_parent(archived_directory)) {
            return (hala_status_t)HALA_ERR_STATE;
        }
        HALA_CHECK(hala_circuit_ensure_directory_tree(archived_directory));
        status = hala_circuit_read_binary_file(source_path, &bytes, &byte_count);
        if (status != HALA_OK) {
            hala_free(bytes);
            return status;
        }
        status = hala_circuit_json_write_file_bytes(
            archived_path,
            (const char*)(bytes != NULL ? bytes : (const uint8_t*)""),
            byte_count);
        hala_free(bytes);
        if (status != HALA_OK) {
            return status;
        }
        if (archived_assets != NULL) {
            hala_circuit_copy_text(
                archived_assets[i].asset_path,
                sizeof(archived_assets[i].asset_path),
                entry->asset_path);
            hala_circuit_copy_text(
                archived_assets[i].archived_path,
                sizeof(archived_assets[i].archived_path),
                archived_path);
        }
    }

    return HALA_OK;
}

static int hala_circuit_workspace_route_carries_required_objects(
    const hala_circuit_workspace_route_t* route) {
    uint32_t i;
    if (route == NULL) {
        return 0;
    }
    for (i = 0u; i < (uint32_t)(sizeof(s_hala_circuit_workspace_required_objects) /
                                 sizeof(s_hala_circuit_workspace_required_objects[0]));
         ++i) {
        if (!hala_circuit_text_in_list(
                route->required_objects,
                route->required_object_count,
                s_hala_circuit_workspace_required_objects[i])) {
            return 0;
        }
    }
    return 1;
}

static const hala_circuit_workspace_route_t* hala_circuit_workspace_find_route_by_target(
    const hala_circuit_workspace_entry_t* entry,
    const char* target) {
    uint32_t i;
    if (entry == NULL || hala_circuit_text_empty(target)) {
        return NULL;
    }
    for (i = 0u; i < entry->route_count; ++i) {
        if (strcmp(entry->routes[i].target, target) == 0) {
            return &entry->routes[i];
        }
    }
    return NULL;
}

static int hala_circuit_workspace_has_public_sample_for_workflow(
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id) {
    uint32_t i;
    if (entry == NULL || hala_circuit_text_empty(workflow_id)) {
        return 0;
    }
    for (i = 0u; i < entry->public_sample_package_count; ++i) {
        if (strcmp(entry->public_sample_packages[i].workflow_id, workflow_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int hala_circuit_workspace_has_public_template_for_workflow(
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id) {
    uint32_t i;
    if (entry == NULL || hala_circuit_text_empty(workflow_id)) {
        return 0;
    }
    for (i = 0u; i < entry->template_asset_count; ++i) {
        if (strcmp(entry->template_assets[i].workflow_id, workflow_id) == 0 &&
            strcmp(entry->template_assets[i].commitment, "public_mainline") == 0) {
            return 1;
        }
    }
    return 0;
}

static uint32_t hala_circuit_workspace_sample_count_for_workflow(
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id) {
    uint32_t i;
    uint32_t count = 0u;
    if (entry == NULL || hala_circuit_text_empty(workflow_id)) {
        return 0u;
    }
    for (i = 0u; i < entry->public_sample_package_count; ++i) {
        if (strcmp(entry->public_sample_packages[i].workflow_id, workflow_id) == 0) {
            ++count;
        }
    }
    return count;
}

static uint32_t hala_circuit_workspace_template_count_for_workflow(
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id) {
    uint32_t i;
    uint32_t count = 0u;
    if (entry == NULL || hala_circuit_text_empty(workflow_id)) {
        return 0u;
    }
    for (i = 0u; i < entry->template_asset_count; ++i) {
        if (strcmp(entry->template_assets[i].workflow_id, workflow_id) == 0) {
            ++count;
        }
    }
    return count;
}

static uint32_t hala_circuit_workspace_acceptance_case_count_for_workflow(
    const char* workflow_id) {
    uint32_t i;
    uint32_t count = 0u;
    if (hala_circuit_text_empty(workflow_id)) {
        return 0u;
    }
    for (i = 0u;
         i < (uint32_t)(sizeof(s_hala_circuit_workspace_acceptance_cases) /
                        sizeof(s_hala_circuit_workspace_acceptance_cases[0]));
         ++i) {
        if (strcmp(s_hala_circuit_workspace_acceptance_cases[i].workflow_id, workflow_id) == 0) {
            ++count;
        }
    }
    return count;
}

static int hala_circuit_workspace_workflow_derived_output_has_deliverable(
    const char* workflow_id,
    const char* asset_path) {
    return !hala_circuit_text_empty(workflow_id) &&
           !hala_circuit_text_empty(asset_path) &&
           strcmp(
               workflow_id,
               "solver_strategy_and_operating_condition_configuration") == 0 &&
           strcmp(
               asset_path,
               "netlist_solver_cache_package/solver_condition_snapshot") == 0;
}

static uint32_t hala_circuit_workspace_workflow_derived_output_deliverable_count(
    const hala_circuit_workspace_workflow_descriptor_t* workflow) {
    uint32_t i;
    uint32_t count = 0u;
    if (workflow == NULL) {
        return 0u;
    }
    for (i = 0u; i < workflow->derived_output_count; ++i) {
        if (hala_circuit_workspace_workflow_derived_output_has_deliverable(
                workflow->workflow_id,
                workflow->derived_outputs[i])) {
            ++count;
        }
    }
    return count;
}

HALA_EXPORT void hala_circuit_foundation_asset_sync_report_init(
    hala_circuit_foundation_asset_sync_report_t* report) {
    if (report == NULL) {
        return;
    }
    memset(report, 0, sizeof(*report));
    report->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
}

static void hala_circuit_foundation_asset_status_add_drift_field(
    hala_circuit_foundation_asset_status_t* status,
    const char* drift_field) {
    if (status == NULL || hala_circuit_text_empty(drift_field) ||
        status->drift_field_count >= HALA_CIRCUIT_FOUNDATION_FIELD_MAX) {
        return;
    }
    hala_circuit_copy_text(
        status->drift_fields[status->drift_field_count],
        sizeof(status->drift_fields[status->drift_field_count]),
        drift_field);
    status->drift_field_count += 1u;
}

static void hala_circuit_foundation_asset_sync_report_add_path(
    char entries[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t* count,
    uint32_t capacity,
    const char* path) {
    if (entries == NULL || count == NULL || hala_circuit_text_empty(path) ||
        *count >= capacity) {
        return;
    }
    hala_circuit_copy_text(entries[*count], sizeof(entries[*count]), path);
    *count += 1u;
}

static void hala_circuit_foundation_asset_sync_report_add_diagnostic(
    hala_circuit_foundation_asset_sync_report_t* report,
    const char* code,
    const char* severity,
    const char* message) {
    hala_circuit_foundation_asset_sync_diagnostic_t* diagnostic;
    if (report == NULL || hala_circuit_text_empty(code) ||
        hala_circuit_text_empty(severity) ||
        hala_circuit_text_empty(message) ||
        report->diagnostic_count >= HALA_CIRCUIT_REFERENCE_ASSET_MAX) {
        return;
    }
    diagnostic = &report->diagnostics[report->diagnostic_count++];
    hala_circuit_copy_text(diagnostic->code, sizeof(diagnostic->code), code);
    hala_circuit_copy_text(
        diagnostic->severity,
        sizeof(diagnostic->severity),
        severity);
    hala_circuit_copy_text(
        diagnostic->message,
        sizeof(diagnostic->message),
        message);
}

static hala_status_t hala_circuit_export_workspace_entry_asset_json(
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_status_t status;
    hala_circuit_bundle_t bundle;
    hala_circuit_workspace_entry_t entry;
    memset(&bundle, 0, sizeof(bundle));
    memset(&entry, 0, sizeof(entry));
    status = hala_circuit_build_public_sample_by_id(
        "teaching_voltage_divider_bundle",
        &bundle);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_circuit_workspace_entry_build(&entry, &bundle);
    if (status == HALA_OK) {
        status = hala_circuit_workspace_entry_format_json(
            &entry,
            buffer,
            buffer_size,
            out_size);
    }
    hala_circuit_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_export_frozen_asset_json(
    const char* asset_name,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    HALA_CHECK_PTR(asset_name);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);

    if (strcmp(asset_name, "foundation_packet") == 0) {
        hala_circuit_foundation_manifest_t manifest;
        memset(&manifest, 0, sizeof(manifest));
        hala_circuit_foundation_manifest_init(&manifest);
        HALA_CHECK(hala_circuit_foundation_manifest_build(&manifest));
        return hala_circuit_foundation_manifest_format_json(
            &manifest,
            buffer,
            buffer_size,
            out_size);
    }
    if (strcmp(asset_name, "foundation_workspace_entry") == 0) {
        return hala_circuit_export_workspace_entry_asset_json(
            buffer,
            buffer_size,
            out_size);
    }
    if (strcmp(asset_name, "teaching_voltage_divider") == 0) {
        return hala_circuit_export_sample_json(
            "teaching_voltage_divider_bundle",
            buffer,
            buffer_size,
            out_size);
    }
    if (strcmp(asset_name, "device_library_rc_filter_repro") == 0) {
        return hala_circuit_export_sample_json(
            "device_library_rc_filter_repro_bundle",
            buffer,
            buffer_size,
            out_size);
    }
    if (strcmp(asset_name, "solver_condition_lc_startup") == 0) {
        return hala_circuit_export_sample_json(
            "solver_condition_lc_startup_bundle",
            buffer,
            buffer_size,
            out_size);
    }
    if (strcmp(asset_name, "schematic_boundary_confirmation_contract") == 0 ||
        strcmp(asset_name, "device_library_loading_contract") == 0 ||
        strcmp(asset_name, "solver_condition_setup_contract") == 0) {
        return hala_circuit_export_template_json(
            asset_name,
            buffer,
            buffer_size,
            out_size);
    }
    if (strcmp(asset_name, "external_reference_exit") == 0) {
        hala_circuit_external_reference_exit_plan_t plan;
        memset(&plan, 0, sizeof(plan));
        hala_circuit_external_reference_exit_plan_init(&plan);
        HALA_CHECK(hala_circuit_external_reference_exit_plan_build(&plan));
        return hala_circuit_external_reference_exit_plan_format_json(
            &plan,
            buffer,
            buffer_size,
            out_size);
    }
    if (strcmp(asset_name, "hardware_promotion_evaluation") == 0) {
        hala_circuit_hardware_promotion_evaluation_t evaluation;
        memset(&evaluation, 0, sizeof(evaluation));
        hala_circuit_hardware_promotion_evaluation_init(&evaluation);
        HALA_CHECK(hala_circuit_hardware_promotion_evaluation_build(&evaluation));
        return hala_circuit_hardware_promotion_evaluation_format_json(
            &evaluation,
            buffer,
            buffer_size,
            out_size);
    }
    return (hala_status_t)HALA_ERR_INVALID_ARG;
}

HALA_EXPORT hala_status_t hala_circuit_export_frozen_asset_write_json_file(
    const char* asset_name,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;

    HALA_CHECK_PTR(asset_name);
    HALA_CHECK_PTR(path);

    status = hala_circuit_export_frozen_asset_json(asset_name, NULL, 0u, &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_export_frozen_asset_json(asset_name, json, size, &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

static hala_status_t hala_circuit_copy_text_without_cr(
    const char* source,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    const char* cursor;
    size_t used = 0u;
    HALA_CHECK_PTR(source);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    for (cursor = source; *cursor != '\0'; ++cursor) {
        if (*cursor == '\r') {
            continue;
        }
        if (buffer != NULL) {
            HALA_CHECK_ARG(used + 1u < buffer_size);
            buffer[used] = *cursor;
        }
        used += 1u;
    }
    if (out_size != NULL) {
        *out_size = used + 1u;
    }
    if (buffer == NULL) {
        return HALA_OK;
    }
    HALA_CHECK_ARG(used + 1u <= buffer_size);
    buffer[used] = '\0';
    return HALA_OK;
}

static hala_status_t hala_circuit_strip_workspace_self_inventory_entry(
    const char* source,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    static const char* const key =
        "\"rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json\"";
    const char* match;
    const char* start;
    const char* open_brace;
    const char* after = NULL;
    const char* end;
    size_t prefix_size;
    size_t suffix_size;
    HALA_CHECK_PTR(source);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);

    match = strstr(source, key);
    if (match == NULL) {
        size_t full_size = strlen(source) + 1u;
        if (out_size != NULL) {
            *out_size = full_size;
        }
        if (buffer == NULL) {
            return HALA_OK;
        }
        HALA_CHECK_ARG(full_size <= buffer_size);
        memcpy(buffer, source, full_size);
        return HALA_OK;
    }

    start = match;
    while (start > source && start[-1] != '\n') {
        --start;
    }
    open_brace = strchr(match, '{');
    if (open_brace == NULL) {
        return (hala_status_t)HALA_ERR_STATE;
    }
    {
        uint32_t depth = 0u;
        const char* cursor = open_brace;
        while (*cursor != '\0') {
            if (*cursor == '{') {
                depth += 1u;
            } else if (*cursor == '}') {
                depth -= 1u;
                if (depth == 0u) {
                    cursor += 1;
                    after = cursor;
                    break;
                }
            }
            cursor += 1;
        }
        HALA_CHECK_ARG(depth == 0u);
        HALA_CHECK_PTR(after);
    }

    if (*after == ',') {
        after += 1;
    }
    if (*after == '\n') {
        after += 1;
    }
    end = source + strlen(source);
    prefix_size = (size_t)(start - source);
    suffix_size = (size_t)(end - after);
    if (out_size != NULL) {
        *out_size = prefix_size + suffix_size + 1u;
    }
    if (buffer == NULL) {
        return HALA_OK;
    }
    HALA_CHECK_ARG(prefix_size + suffix_size + 1u <= buffer_size);
    if (prefix_size > 0u) {
        memcpy(buffer, source, prefix_size);
    }
    if (suffix_size > 0u) {
        memcpy(buffer + prefix_size, after, suffix_size);
    }
    buffer[prefix_size + suffix_size] = '\0';
    return HALA_OK;
}

static int hala_circuit_foundation_asset_text_matches_expected(
    const char* asset_name,
    const char* expected_text,
    const char* actual_text) {
    char* normalized_expected = NULL;
    char* normalized_actual = NULL;
    char* stripped_expected = NULL;
    char* stripped_actual = NULL;
    size_t normalized_expected_size = 0u;
    size_t normalized_actual_size = 0u;
    size_t stripped_expected_size = 0u;
    size_t stripped_actual_size = 0u;
    int matched = 0;

    if (hala_circuit_text_empty(expected_text) || hala_circuit_text_empty(actual_text)) {
        return 0;
    }
    if (strcmp(expected_text, actual_text) == 0) {
        return 1;
    }

    if (hala_circuit_copy_text_without_cr(
            expected_text,
            NULL,
            0u,
            &normalized_expected_size) != HALA_OK ||
        hala_circuit_copy_text_without_cr(
            actual_text,
            NULL,
            0u,
            &normalized_actual_size) != HALA_OK) {
        return 0;
    }
    normalized_expected =
        (char*)hala_calloc(normalized_expected_size, sizeof(*normalized_expected));
    normalized_actual =
        (char*)hala_calloc(normalized_actual_size, sizeof(*normalized_actual));
    if (normalized_expected == NULL || normalized_actual == NULL) {
        goto cleanup;
    }
    if (hala_circuit_copy_text_without_cr(
            expected_text,
            normalized_expected,
            normalized_expected_size,
            &normalized_expected_size) != HALA_OK ||
        hala_circuit_copy_text_without_cr(
            actual_text,
            normalized_actual,
            normalized_actual_size,
            &normalized_actual_size) != HALA_OK) {
        goto cleanup;
    }
    if (strcmp(normalized_expected, normalized_actual) == 0) {
        matched = 1;
        goto cleanup;
    }
    if (asset_name == NULL ||
        strcmp(asset_name, "foundation_workspace_entry") != 0) {
        goto cleanup;
    }

    if (hala_circuit_strip_workspace_self_inventory_entry(
            normalized_expected,
            NULL,
            0u,
            &stripped_expected_size) != HALA_OK ||
        hala_circuit_strip_workspace_self_inventory_entry(
            normalized_actual,
            NULL,
            0u,
            &stripped_actual_size) != HALA_OK) {
        goto cleanup;
    }
    stripped_expected =
        (char*)hala_calloc(stripped_expected_size, sizeof(*stripped_expected));
    stripped_actual =
        (char*)hala_calloc(stripped_actual_size, sizeof(*stripped_actual));
    if (stripped_expected == NULL || stripped_actual == NULL) {
        goto cleanup;
    }
    if (hala_circuit_strip_workspace_self_inventory_entry(
            normalized_expected,
            stripped_expected,
            stripped_expected_size,
            &stripped_expected_size) != HALA_OK ||
        hala_circuit_strip_workspace_self_inventory_entry(
            normalized_actual,
            stripped_actual,
            stripped_actual_size,
            &stripped_actual_size) != HALA_OK) {
        goto cleanup;
    }
    matched = (strcmp(stripped_expected, stripped_actual) == 0) ? 1 : 0;

cleanup:
    hala_free(normalized_expected);
    hala_free(normalized_actual);
    hala_free(stripped_expected);
    hala_free(stripped_actual);
    return matched;
}

HALA_EXPORT hala_status_t hala_circuit_verify_foundation_assets(
    const char* root_path,
    hala_circuit_foundation_asset_sync_report_t* report) {
    char effective_root[1024];
    int32_t total_assets;
    int32_t i;
    HALA_CHECK_PTR(report);
    hala_circuit_foundation_asset_sync_report_init(report);

    if (root_path != NULL && root_path[0] != '\0') {
        hala_circuit_copy_text(
            effective_root,
            sizeof(effective_root),
            root_path);
    } else if (hala_circuit_locate_project_root(
                   effective_root,
                   sizeof(effective_root)) != HALA_OK) {
        HALA_CHECK(hala_circuit_get_current_directory(
            effective_root,
            sizeof(effective_root)));
    }
    hala_circuit_copy_text(
        report->root_path,
        sizeof(report->root_path),
        effective_root);

    total_assets = hala_circuit_asset_index_count();
    HALA_CHECK_ARG(total_assets >= 0);
    HALA_CHECK_ARG(
        (uint32_t)total_assets <= HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);

    for (i = 0; i < total_assets; ++i) {
        const hala_circuit_asset_entry_t* entry = hala_circuit_asset_index_at(i);
        hala_circuit_foundation_asset_status_t* asset_status;
        uint8_t* actual_bytes = NULL;
        char* actual_text = NULL;
        char* expected_text = NULL;
        size_t actual_byte_count = 0u;
        size_t expected_text_size = 0u;
        hala_status_t status = HALA_OK;

        if (entry == NULL) {
            return (hala_status_t)HALA_ERR_STATE;
        }
        asset_status = &report->asset_statuses[report->asset_status_count++];
        hala_circuit_copy_text(
            asset_status->asset_name,
            sizeof(asset_status->asset_name),
            entry->asset_name);
        hala_circuit_copy_text(
            asset_status->asset_path,
            sizeof(asset_status->asset_path),
            entry->asset_path);
        hala_circuit_copy_text(
            asset_status->asset_kind,
            sizeof(asset_status->asset_kind),
            entry->asset_kind);
        HALA_CHECK(hala_circuit_resolve_asset_path_from_root(
            report->root_path,
            entry->asset_path,
            asset_status->resolved_path,
            sizeof(asset_status->resolved_path)));

        if (!hala_circuit_path_exists(asset_status->resolved_path)) {
            hala_circuit_foundation_asset_status_add_drift_field(
                asset_status,
                "missing");
            hala_circuit_foundation_asset_sync_report_add_path(
                report->missing_assets,
                &report->missing_asset_count,
                HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX,
                entry->asset_path);
            hala_circuit_foundation_asset_sync_report_add_path(
                report->drifted_assets,
                &report->drifted_asset_count,
                HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX,
                entry->asset_path);
            continue;
        }

        HALA_CHECK_GOTO(hala_circuit_read_binary_file(
                            asset_status->resolved_path,
                            &actual_bytes,
                            &actual_byte_count),
                        cleanup_asset_check);
        asset_status->exists = 1u;
        asset_status->size_bytes = actual_byte_count;
        hala_circuit_sha256_hex(
            actual_bytes,
            actual_byte_count,
            asset_status->sha256);

        actual_text = (char*)hala_calloc(actual_byte_count + 1u, sizeof(*actual_text));
        HALA_CHECK_ALLOC_GOTO(actual_text, cleanup_asset_check);
        if (actual_byte_count > 0u && actual_bytes != NULL) {
            memcpy(actual_text, actual_bytes, actual_byte_count);
        }
        actual_text[actual_byte_count] = '\0';

        HALA_CHECK_GOTO(hala_circuit_export_frozen_asset_json(
                            entry->asset_name,
                            NULL,
                            0u,
                            &expected_text_size),
                        cleanup_asset_check);
        expected_text = (char*)hala_calloc(expected_text_size, sizeof(*expected_text));
        HALA_CHECK_ALLOC_GOTO(expected_text, cleanup_asset_check);
        HALA_CHECK_GOTO(hala_circuit_export_frozen_asset_json(
                            entry->asset_name,
                            expected_text,
                            expected_text_size,
                            &expected_text_size),
                        cleanup_asset_check);

        if (!hala_circuit_foundation_asset_text_matches_expected(
                entry->asset_name,
                expected_text,
                actual_text)) {
            hala_circuit_foundation_asset_status_add_drift_field(
                asset_status,
                "document");
        }

cleanup_asset_check:
        hala_free(actual_bytes);
        hala_free(actual_text);
        hala_free(expected_text);
        if (status != HALA_OK) {
            return status;
        }
        asset_status->in_sync = asset_status->drift_field_count == 0u ? 1u : 0u;
        if (asset_status->in_sync == 0u) {
            hala_circuit_foundation_asset_sync_report_add_path(
                report->drifted_assets,
                &report->drifted_asset_count,
                HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX,
                entry->asset_path);
        }
    }

    report->checked_asset_count = report->asset_status_count;
    report->in_sync = report->drifted_asset_count == 0u ? 1u : 0u;

    if (report->missing_asset_count > 0u) {
        hala_circuit_foundation_asset_sync_report_add_diagnostic(
            report,
            "HALA_CIRCUIT_RESOURCE_ASSETS_MISSING",
            "warning",
            "one or more frozen schematic-modeling assets are missing from the foundation asset set");
    }
    if (report->drifted_asset_count > 0u) {
        hala_circuit_foundation_asset_sync_report_add_diagnostic(
            report,
            "HALA_CIRCUIT_RESOURCE_ASSET_DRIFT",
            "warning",
            "one or more frozen schematic-modeling assets have drifted away from the generated foundation contract");
    }
    if (report->diagnostic_count == 0u) {
        hala_circuit_foundation_asset_sync_report_add_diagnostic(
            report,
            "HALA_CIRCUIT_RESOURCE_ASSETS_IN_SYNC",
            "info",
            "all frozen schematic-modeling assets match the generated foundation contract");
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_validate(
    const hala_circuit_foundation_asset_sync_report_t* report) {
    uint32_t i;
    HALA_CHECK_PTR(report);
    HALA_CHECK_ARG(report->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(
        report->asset_status_count == (uint32_t)hala_circuit_asset_index_count());
    HALA_CHECK_ARG(report->checked_asset_count == report->asset_status_count);
    HALA_CHECK_ARG(
        report->asset_status_count <= HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);
    HALA_CHECK_ARG(
        report->missing_asset_count <= HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);
    HALA_CHECK_ARG(
        report->drifted_asset_count <= HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);
    HALA_CHECK_ARG(report->diagnostic_count > 0u);
    HALA_CHECK_ARG(report->diagnostic_count <= HALA_CIRCUIT_REFERENCE_ASSET_MAX);
    HALA_CHECK_ARG(
        report->in_sync ==
        (report->drifted_asset_count == 0u ? 1u : 0u));
    if (report->in_sync != 0u) {
        HALA_CHECK_ARG(report->missing_asset_count == 0u);
    }
    for (i = 0u; i < report->asset_status_count; ++i) {
        const hala_circuit_foundation_asset_status_t* status =
            &report->asset_statuses[i];
        HALA_CHECK_ARG(!hala_circuit_text_empty(status->asset_name));
        HALA_CHECK_ARG(!hala_circuit_text_empty(status->asset_path));
        HALA_CHECK_ARG(!hala_circuit_text_empty(status->resolved_path));
        HALA_CHECK_ARG(!hala_circuit_text_empty(status->asset_kind));
        HALA_CHECK_ARG(
            status->drift_field_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
        if (status->in_sync != 0u) {
            HALA_CHECK_ARG(status->exists != 0u);
            HALA_CHECK_ARG(status->drift_field_count == 0u);
        } else {
            HALA_CHECK_ARG(status->drift_field_count > 0u);
        }
    }
    return HALA_OK;
}

static void hala_circuit_sync_report_append_uint32_line(
    hala_circuit_json_writer_t* writer,
    const char* label,
    uint32_t value) {
    char line[128];
    int written;
    if (writer == NULL || hala_circuit_text_empty(label)) {
        return;
    }
    written = snprintf(line, sizeof(line), "%s: %u\n", label, (unsigned int)value);
    if (written < 0) {
        return;
    }
    if ((size_t)written >= sizeof(line)) {
        writer->overflow = 1;
        return;
    }
    hala_circuit_json_append_text(writer, line);
}

static void hala_circuit_sync_report_append_bool_line(
    hala_circuit_json_writer_t* writer,
    const char* label,
    uint32_t value) {
    if (writer == NULL || hala_circuit_text_empty(label)) {
        return;
    }
    hala_circuit_json_append_text(writer, label);
    hala_circuit_json_append_text(writer, ": ");
    hala_circuit_json_append_text(writer, value != 0u ? "yes\n" : "no\n");
}

static void hala_circuit_sync_report_append_path_lines(
    hala_circuit_json_writer_t* writer,
    const char* prefix,
    const char entries[][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX],
    uint32_t count) {
    uint32_t i;
    char line[768];
    int written;
    if (writer == NULL || hala_circuit_text_empty(prefix)) {
        return;
    }
    for (i = 0u; i < count; ++i) {
        written = snprintf(
            line,
            sizeof(line),
            "%s[%u]: %s\n",
            prefix,
            (unsigned int)i,
            entries[i]);
        if (written < 0) {
            continue;
        }
        if ((size_t)written >= sizeof(line)) {
            writer->overflow = 1;
            return;
        }
        hala_circuit_json_append_text(writer, line);
    }
}

static void hala_circuit_sync_report_format_drift_fields(
    char* buffer,
    size_t capacity,
    const char fields[][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX],
    uint32_t count) {
    uint32_t i;
    size_t used = 0u;
    if (buffer == NULL || capacity == 0u) {
        return;
    }
    if (count == 0u) {
        hala_circuit_copy_text(buffer, capacity, "-");
        return;
    }
    buffer[0] = '\0';
    for (i = 0u; i < count; ++i) {
        int written;
        written = snprintf(
            buffer + used,
            capacity - used,
            "%s%s",
            i == 0u ? "" : ",",
            fields[i]);
        if (written < 0) {
            buffer[0] = '\0';
            return;
        }
        if ((size_t)written >= capacity - used) {
            if (capacity > 1u) {
                buffer[capacity - 1u] = '\0';
            }
            return;
        }
        used += (size_t)written;
    }
}

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_format_text(
    const hala_circuit_foundation_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    uint32_t i;
    HALA_CHECK_PTR(report);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK(hala_circuit_foundation_asset_sync_report_validate(report));

    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_append_text(&writer, "RootPath: ");
    hala_circuit_json_append_text(&writer, report->root_path);
    hala_circuit_json_append_char(&writer, '\n');
    hala_circuit_sync_report_append_uint32_line(
        &writer,
        "CheckedAssets",
        report->checked_asset_count);
    hala_circuit_sync_report_append_bool_line(
        &writer,
        "InSync",
        report->in_sync);
    hala_circuit_sync_report_append_uint32_line(
        &writer,
        "MissingAssets",
        report->missing_asset_count);
    hala_circuit_sync_report_append_uint32_line(
        &writer,
        "DriftedAssets",
        report->drifted_asset_count);
    hala_circuit_sync_report_append_uint32_line(
        &writer,
        "Diagnostics",
        report->diagnostic_count);
    hala_circuit_sync_report_append_path_lines(
        &writer,
        "Missing",
        report->missing_assets,
        report->missing_asset_count);
    hala_circuit_sync_report_append_path_lines(
        &writer,
        "Drifted",
        report->drifted_assets,
        report->drifted_asset_count);
    for (i = 0u; i < report->asset_status_count; ++i) {
        const hala_circuit_foundation_asset_status_t* status =
            &report->asset_statuses[i];
        char line[1024];
        char drift[256];
        int written;
        hala_circuit_sync_report_format_drift_fields(
            drift,
            sizeof(drift),
            status->drift_fields,
            status->drift_field_count);
        written = snprintf(
            line,
            sizeof(line),
            "AssetStatus[%u]: %s exists=%s in_sync=%s drift=%s\n",
            (unsigned int)i,
            status->asset_path,
            status->exists != 0u ? "yes" : "no",
            status->in_sync != 0u ? "yes" : "no",
            drift);
        if (written < 0) {
            continue;
        }
        if ((size_t)written >= sizeof(line)) {
            writer.overflow = 1;
            break;
        }
        hala_circuit_json_append_text(&writer, line);
    }
    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_write_text_file(
    const hala_circuit_foundation_asset_sync_report_t* report,
    const char* path) {
    hala_status_t status;
    char* text = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(path);
    status = hala_circuit_foundation_asset_sync_report_format_text(
        report,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    text = (char*)hala_calloc(size, sizeof(*text));
    HALA_CHECK_ALLOC(text);
    status = hala_circuit_foundation_asset_sync_report_format_text(
        report,
        text,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, text, size - 1u);
    }
    hala_free(text);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_format_json(
    const hala_circuit_foundation_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    uint32_t i;
    HALA_CHECK_PTR(report);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK(hala_circuit_foundation_asset_sync_report_validate(report));

    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "root_path");
    hala_circuit_json_append_json_string(&writer, report->root_path);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "checked_assets");
    hala_circuit_json_append_uint32(&writer, report->checked_asset_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "in_sync");
    hala_circuit_json_append_bool(&writer, report->in_sync != 0u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "missing_assets");
    hala_circuit_json_write_long_text_list(
        &writer,
        report->missing_assets,
        report->missing_asset_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "drifted_assets");
    hala_circuit_json_write_long_text_list(
        &writer,
        report->drifted_assets,
        report->drifted_asset_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "asset_statuses");
    if (report->asset_status_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < report->asset_status_count; ++i) {
            const hala_circuit_foundation_asset_status_t* status =
                &report->asset_statuses[i];
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "asset_name");
            hala_circuit_json_append_json_string(&writer, status->asset_name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "asset_path");
            hala_circuit_json_append_json_string(&writer, status->asset_path);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "resolved_path");
            hala_circuit_json_append_json_string(&writer, status->resolved_path);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "asset_kind");
            hala_circuit_json_append_json_string(&writer, status->asset_kind);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "exists");
            hala_circuit_json_append_bool(&writer, status->exists != 0u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "in_sync");
            hala_circuit_json_append_bool(&writer, status->in_sync != 0u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "size_bytes");
            hala_circuit_json_append_size(&writer, status->size_bytes);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "sha256");
            hala_circuit_json_append_json_string(&writer, status->sha256);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "drift_fields");
            hala_circuit_json_write_text_list(
                &writer,
                status->drift_fields,
                status->drift_field_count,
                3u);
            hala_circuit_json_append_text(&writer, "\n");
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < report->asset_status_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "diagnostics");
    if (report->diagnostic_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < report->diagnostic_count; ++i) {
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "code");
            hala_circuit_json_append_json_string(
                &writer,
                report->diagnostics[i].code);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "severity");
            hala_circuit_json_append_json_string(
                &writer,
                report->diagnostics[i].severity);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "message");
            hala_circuit_json_append_json_string(
                &writer,
                report->diagnostics[i].message);
            hala_circuit_json_append_text(&writer, "\n");
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < report->diagnostic_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, "\n}\n");
    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_write_json_file(
    const hala_circuit_foundation_asset_sync_report_t* report,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(path);
    status = hala_circuit_foundation_asset_sync_report_format_json(
        report,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_foundation_asset_sync_report_format_json(
        report,
        json,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT void hala_circuit_formal_asset_sync_report_init(
    hala_circuit_formal_asset_sync_report_t* report) {
    if (report == NULL) {
        return;
    }
    memset(report, 0, sizeof(*report));
    report->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
}

static void hala_circuit_formal_asset_status_add_drift_field(
    hala_circuit_formal_asset_document_status_t* status,
    const char* drift_field) {
    if (status == NULL || hala_circuit_text_empty(drift_field) ||
        status->drift_field_count >= HALA_CIRCUIT_FOUNDATION_FIELD_MAX) {
        return;
    }
    hala_circuit_copy_text(
        status->drift_fields[status->drift_field_count],
        sizeof(status->drift_fields[status->drift_field_count]),
        drift_field);
    status->drift_field_count += 1u;
}

static void hala_circuit_formal_asset_sync_report_add_diagnostic(
    hala_circuit_formal_asset_sync_report_t* report,
    const char* code,
    const char* severity,
    const char* message) {
    hala_circuit_foundation_asset_sync_diagnostic_t* diagnostic;
    if (report == NULL || hala_circuit_text_empty(code) ||
        hala_circuit_text_empty(severity) ||
        hala_circuit_text_empty(message) ||
        report->diagnostic_count >= HALA_CIRCUIT_REFERENCE_ASSET_MAX) {
        return;
    }
    diagnostic = &report->diagnostics[report->diagnostic_count++];
    hala_circuit_copy_text(diagnostic->code, sizeof(diagnostic->code), code);
    hala_circuit_copy_text(
        diagnostic->severity,
        sizeof(diagnostic->severity),
        severity);
    hala_circuit_copy_text(
        diagnostic->message,
        sizeof(diagnostic->message),
        message);
}

HALA_EXPORT hala_status_t hala_circuit_verify_formal_asset_documents(
    const hala_circuit_bundle_t* bundle,
    const char* root_path,
    hala_circuit_formal_asset_sync_report_t* report) {
    static const hala_circuit_bundle_asset_emit_fn emitters[] = {
        hala_circuit_emit_schematic_object_asset_json,
        hala_circuit_emit_topology_table_asset_json,
        hala_circuit_emit_layout_record_asset_json,
        hala_circuit_emit_explanation_card_asset_json,
        hala_circuit_emit_solver_condition_snapshot_asset_json,
        hala_circuit_emit_workspace_entry_asset_json,
        hala_circuit_emit_bundle_asset_json,
    };
    char effective_root[1024];
    const char* workspace_entry_asset_path = NULL;
    const char* asset_paths[sizeof(emitters) / sizeof(emitters[0])];
    hala_circuit_acceptance_report_t acceptance_report;
    uint32_t i;

    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(report);
    hala_circuit_formal_asset_sync_report_init(report);

    if (root_path != NULL && root_path[0] != '\0') {
        hala_circuit_copy_text(
            effective_root,
            sizeof(effective_root),
            root_path);
    } else {
        HALA_CHECK(hala_circuit_get_current_directory(
            effective_root,
            sizeof(effective_root)));
    }
    HALA_CHECK(hala_circuit_bundle_export_precheck(bundle, NULL, 0u));
    memset(&acceptance_report, 0, sizeof(acceptance_report));
    hala_circuit_bundle_collect_acceptance_report(bundle, &acceptance_report);
    hala_circuit_copy_text(
        report->root_path,
        sizeof(report->root_path),
        effective_root);

    workspace_entry_asset_path =
        hala_circuit_frozen_asset_path_by_name("foundation_workspace_entry");
    HALA_CHECK_PTR(workspace_entry_asset_path);
    HALA_CHECK(hala_circuit_format_regression_sample_asset_path(
        bundle,
        report->regression_sample_asset_path,
        sizeof(report->regression_sample_asset_path)));

    asset_paths[0] = "circuit_result_object_package/schematic_object";
    asset_paths[1] = "netlist_solver_cache_package/connection_topology_table";
    asset_paths[2] = "circuit_result_object_package/layout_record";
    asset_paths[3] = "circuit_result_object_package/explanation_card";
    asset_paths[4] = "netlist_solver_cache_package/solver_condition_snapshot";
    asset_paths[5] = workspace_entry_asset_path;
    asset_paths[6] = report->regression_sample_asset_path;

    HALA_CHECK_ARG(
        (uint32_t)(sizeof(asset_paths) / sizeof(asset_paths[0])) <=
        HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);

    for (i = 0u; i < (uint32_t)(sizeof(asset_paths) / sizeof(asset_paths[0])); ++i) {
        hala_circuit_formal_asset_document_status_t* asset_status;
        uint8_t* actual_bytes = NULL;
        char* actual_text = NULL;
        char* expected_text = NULL;
        size_t actual_byte_count = 0u;
        size_t expected_text_size = 0u;
        hala_status_t status = HALA_OK;

        asset_status = &report->asset_statuses[report->asset_status_count++];
        hala_circuit_copy_text(
            asset_status->asset_path,
            sizeof(asset_status->asset_path),
            asset_paths[i]);
        HALA_CHECK(hala_circuit_join_path(
            asset_status->resolved_path,
            sizeof(asset_status->resolved_path),
            report->root_path,
            asset_paths[i]));

        if (!hala_circuit_path_exists(asset_status->resolved_path)) {
            hala_circuit_formal_asset_status_add_drift_field(
                asset_status,
                "missing");
            hala_circuit_foundation_asset_sync_report_add_path(
                report->missing_assets,
                &report->missing_asset_count,
                HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX,
                asset_paths[i]);
            hala_circuit_foundation_asset_sync_report_add_path(
                report->drifted_assets,
                &report->drifted_asset_count,
                HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX,
                asset_paths[i]);
            continue;
        }

        HALA_CHECK_GOTO(hala_circuit_read_binary_file(
                            asset_status->resolved_path,
                            &actual_bytes,
                            &actual_byte_count),
                        cleanup_asset_check);
        asset_status->exists = 1u;
        asset_status->size_bytes = actual_byte_count;
        hala_circuit_sha256_hex(
            actual_bytes,
            actual_byte_count,
            asset_status->sha256);

        actual_text =
            (char*)hala_calloc(actual_byte_count + 1u, sizeof(*actual_text));
        HALA_CHECK_ALLOC_GOTO(actual_text, cleanup_asset_check);
        if (actual_byte_count > 0u && actual_bytes != NULL) {
            memcpy(actual_text, actual_bytes, actual_byte_count);
        }
        actual_text[actual_byte_count] = '\0';

        HALA_CHECK_GOTO(hala_circuit_format_bundle_asset_document_json(
                            bundle,
                            &acceptance_report,
                            emitters[i],
                            &expected_text,
                            &expected_text_size),
                        cleanup_asset_check);

        if (!hala_circuit_foundation_asset_text_matches_expected(
                NULL,
                expected_text,
                actual_text)) {
            hala_circuit_formal_asset_status_add_drift_field(
                asset_status,
                "document");
        }

cleanup_asset_check:
        hala_free(actual_bytes);
        hala_free(actual_text);
        hala_free(expected_text);
        if (status != HALA_OK) {
            return status;
        }
        asset_status->in_sync = asset_status->drift_field_count == 0u ? 1u : 0u;
        if (asset_status->in_sync == 0u) {
            hala_circuit_foundation_asset_sync_report_add_path(
                report->drifted_assets,
                &report->drifted_asset_count,
                HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX,
                asset_paths[i]);
        }
    }

    report->checked_asset_count = report->asset_status_count;
    report->in_sync = report->drifted_asset_count == 0u ? 1u : 0u;

    if (report->missing_asset_count > 0u) {
        hala_circuit_formal_asset_sync_report_add_diagnostic(
            report,
            "HALA_CIRCUIT_FORMAL_ASSET_DOCUMENTS_MISSING",
            "warning",
            "one or more formal asset documents are missing from the exported frozen bundle");
    }
    if (report->drifted_asset_count > 0u) {
        hala_circuit_formal_asset_sync_report_add_diagnostic(
            report,
            "HALA_CIRCUIT_FORMAL_ASSET_DOCUMENT_DRIFT",
            "warning",
            "one or more formal asset documents have drifted away from the frozen bundle export contract");
    }
    if (report->diagnostic_count == 0u) {
        hala_circuit_formal_asset_sync_report_add_diagnostic(
            report,
            "HALA_CIRCUIT_FORMAL_ASSET_DOCUMENTS_IN_SYNC",
            "info",
            "all formal asset documents match the frozen bundle export contract");
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_validate(
    const hala_circuit_formal_asset_sync_report_t* report) {
    uint32_t i;
    HALA_CHECK_PTR(report);
    HALA_CHECK_ARG(report->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(report->root_path));
    HALA_CHECK_ARG(!hala_circuit_text_empty(report->regression_sample_asset_path));
    HALA_CHECK_ARG(report->checked_asset_count == report->asset_status_count);
    HALA_CHECK_ARG(report->asset_status_count > 0u);
    HALA_CHECK_ARG(
        report->asset_status_count <= HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);
    HALA_CHECK_ARG(
        report->missing_asset_count <= HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);
    HALA_CHECK_ARG(
        report->drifted_asset_count <= HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);
    HALA_CHECK_ARG(report->diagnostic_count > 0u);
    HALA_CHECK_ARG(report->diagnostic_count <= HALA_CIRCUIT_REFERENCE_ASSET_MAX);
    HALA_CHECK_ARG(
        report->in_sync ==
        (report->drifted_asset_count == 0u ? 1u : 0u));
    if (report->in_sync != 0u) {
        HALA_CHECK_ARG(report->missing_asset_count == 0u);
    }
    for (i = 0u; i < report->asset_status_count; ++i) {
        const hala_circuit_formal_asset_document_status_t* status =
            &report->asset_statuses[i];
        HALA_CHECK_ARG(!hala_circuit_text_empty(status->asset_path));
        HALA_CHECK_ARG(!hala_circuit_text_empty(status->resolved_path));
        HALA_CHECK_ARG(
            status->drift_field_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
        if (status->in_sync != 0u) {
            HALA_CHECK_ARG(status->exists != 0u);
            HALA_CHECK_ARG(status->drift_field_count == 0u);
        } else {
            HALA_CHECK_ARG(status->drift_field_count > 0u);
        }
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_format_text(
    const hala_circuit_formal_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    uint32_t i;
    HALA_CHECK_PTR(report);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK(hala_circuit_formal_asset_sync_report_validate(report));

    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_append_text(&writer, "RootPath: ");
    hala_circuit_json_append_text(&writer, report->root_path);
    hala_circuit_json_append_char(&writer, '\n');
    hala_circuit_sync_report_append_uint32_line(
        &writer,
        "CheckedAssets",
        report->checked_asset_count);
    hala_circuit_sync_report_append_bool_line(
        &writer,
        "InSync",
        report->in_sync);
    hala_circuit_sync_report_append_uint32_line(
        &writer,
        "MissingAssets",
        report->missing_asset_count);
    hala_circuit_sync_report_append_uint32_line(
        &writer,
        "DriftedAssets",
        report->drifted_asset_count);
    hala_circuit_sync_report_append_uint32_line(
        &writer,
        "Diagnostics",
        report->diagnostic_count);
    hala_circuit_sync_report_append_path_lines(
        &writer,
        "Missing",
        report->missing_assets,
        report->missing_asset_count);
    hala_circuit_sync_report_append_path_lines(
        &writer,
        "Drifted",
        report->drifted_assets,
        report->drifted_asset_count);
    for (i = 0u; i < report->asset_status_count; ++i) {
        const hala_circuit_formal_asset_document_status_t* status =
            &report->asset_statuses[i];
        char line[1024];
        char drift[256];
        int written;
        hala_circuit_sync_report_format_drift_fields(
            drift,
            sizeof(drift),
            status->drift_fields,
            status->drift_field_count);
        written = snprintf(
            line,
            sizeof(line),
            "AssetStatus[%u]: %s exists=%s in_sync=%s drift=%s\n",
            (unsigned int)i,
            status->asset_path,
            status->exists != 0u ? "yes" : "no",
            status->in_sync != 0u ? "yes" : "no",
            drift);
        if (written < 0) {
            continue;
        }
        if ((size_t)written >= sizeof(line)) {
            writer.overflow = 1;
            break;
        }
        hala_circuit_json_append_text(&writer, line);
    }
    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_write_text_file(
    const hala_circuit_formal_asset_sync_report_t* report,
    const char* path) {
    hala_status_t status;
    char* text = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(path);
    status = hala_circuit_formal_asset_sync_report_format_text(
        report,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    text = (char*)hala_calloc(size, sizeof(*text));
    HALA_CHECK_ALLOC(text);
    status = hala_circuit_formal_asset_sync_report_format_text(
        report,
        text,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, text, size - 1u);
    }
    hala_free(text);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_format_json(
    const hala_circuit_formal_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    uint32_t i;
    HALA_CHECK_PTR(report);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK(hala_circuit_formal_asset_sync_report_validate(report));

    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "root_path");
    hala_circuit_json_append_json_string(&writer, report->root_path);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "regression_sample_asset_path");
    hala_circuit_json_append_json_string(
        &writer,
        report->regression_sample_asset_path);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "checked_assets");
    hala_circuit_json_append_uint32(&writer, report->checked_asset_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "in_sync");
    hala_circuit_json_append_bool(&writer, report->in_sync != 0u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "missing_assets");
    hala_circuit_json_write_long_text_list(
        &writer,
        report->missing_assets,
        report->missing_asset_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "drifted_assets");
    hala_circuit_json_write_long_text_list(
        &writer,
        report->drifted_assets,
        report->drifted_asset_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "asset_statuses");
    if (report->asset_status_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < report->asset_status_count; ++i) {
            const hala_circuit_formal_asset_document_status_t* status =
                &report->asset_statuses[i];
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "asset_path");
            hala_circuit_json_append_json_string(&writer, status->asset_path);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "resolved_path");
            hala_circuit_json_append_json_string(&writer, status->resolved_path);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "exists");
            hala_circuit_json_append_bool(&writer, status->exists != 0u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "in_sync");
            hala_circuit_json_append_bool(&writer, status->in_sync != 0u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "size_bytes");
            hala_circuit_json_append_size(&writer, status->size_bytes);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "sha256");
            hala_circuit_json_append_json_string(&writer, status->sha256);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "drift_fields");
            hala_circuit_json_write_text_list(
                &writer,
                status->drift_fields,
                status->drift_field_count,
                3u);
            hala_circuit_json_append_text(&writer, "\n");
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < report->asset_status_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "diagnostics");
    if (report->diagnostic_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < report->diagnostic_count; ++i) {
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "code");
            hala_circuit_json_append_json_string(
                &writer,
                report->diagnostics[i].code);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "severity");
            hala_circuit_json_append_json_string(
                &writer,
                report->diagnostics[i].severity);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "message");
            hala_circuit_json_append_json_string(
                &writer,
                report->diagnostics[i].message);
            hala_circuit_json_append_text(&writer, "\n");
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < report->diagnostic_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, "\n}\n");
    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_write_json_file(
    const hala_circuit_formal_asset_sync_report_t* report,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(path);
    status = hala_circuit_formal_asset_sync_report_format_json(
        report,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_formal_asset_sync_report_format_json(
        report,
        json,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

static hala_status_t hala_circuit_workspace_collect_asset_inventory(
    hala_circuit_workspace_asset_status_t* statuses,
    uint32_t capacity,
    uint32_t* out_missing_asset_count) {
    uint32_t asset_count;
    uint32_t i;
    uint32_t missing_asset_count = 0u;
    HALA_CHECK_PTR(statuses);
    HALA_CHECK_PTR(out_missing_asset_count);
    asset_count = (uint32_t)(sizeof(s_hala_circuit_asset_index) /
                             sizeof(s_hala_circuit_asset_index[0]));
    HALA_CHECK_ARG(capacity >= asset_count);
    memset(statuses, 0, sizeof(*statuses) * capacity);
    for (i = 0u; i < asset_count; ++i) {
        const hala_circuit_asset_entry_t* asset = &s_hala_circuit_asset_index[i];
        char resolved_path[1024];
        uint8_t* bytes = NULL;
        size_t byte_count = 0u;
        statuses[i].asset_path = asset->asset_path;
        HALA_CHECK(hala_circuit_resolve_runtime_asset_path(
            asset->asset_path,
            resolved_path,
            sizeof(resolved_path)));
        if (!hala_circuit_path_exists(resolved_path)) {
            statuses[i].exists = 0u;
            statuses[i].size_bytes = 0u;
            statuses[i].sha256[0] = '\0';
            ++missing_asset_count;
            continue;
        }
        if (hala_circuit_read_binary_file(resolved_path, &bytes, &byte_count) != HALA_OK) {
            statuses[i].exists = 0u;
            statuses[i].size_bytes = 0u;
            statuses[i].sha256[0] = '\0';
            ++missing_asset_count;
            continue;
        }
        statuses[i].exists = 1u;
        statuses[i].size_bytes = byte_count;
        hala_circuit_sha256_hex(bytes, byte_count, statuses[i].sha256);
        hala_free(bytes);
    }
    *out_missing_asset_count = missing_asset_count;
    return HALA_OK;
}

static hala_status_t hala_circuit_workspace_prepare_acceptance_evaluation(
    const hala_circuit_workspace_entry_t* entry,
    hala_circuit_workspace_case_report_t* case_reports,
    uint32_t case_report_capacity,
    hala_circuit_workspace_acceptance_summary_t* summary) {
    static const char* const gate_targets[3] = {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    };
    uint32_t i;
    uint32_t service_covered = 0u;
    uint32_t acceptance_covered = 0u;
    uint32_t carrier_check_count = 2u;
    uint32_t carrier_pass_count = 2u;
    HALA_CHECK_PTR(entry);
    HALA_CHECK_PTR(case_reports);
    HALA_CHECK_PTR(summary);
    HALA_CHECK_ARG(
        case_report_capacity >=
        (uint32_t)(sizeof(s_hala_circuit_workspace_acceptance_cases) /
                   sizeof(s_hala_circuit_workspace_acceptance_cases[0])));
    memset(case_reports, 0, sizeof(*case_reports) * case_report_capacity);
    memset(summary, 0, sizeof(*summary));
    summary->formal_object_coverage_ratio = 1.0;
    summary->required_workflow_coverage_ratio = 1.0;
    summary->case_count =
        (uint32_t)(sizeof(s_hala_circuit_workspace_acceptance_cases) /
                   sizeof(s_hala_circuit_workspace_acceptance_cases[0]));
    for (i = 0u;
         i < (uint32_t)(sizeof(s_hala_circuit_public_workflows) /
                        sizeof(s_hala_circuit_public_workflows[0]));
         ++i) {
        if (hala_circuit_workspace_has_public_sample_for_workflow(
                entry,
                s_hala_circuit_public_workflows[i]) ||
            hala_circuit_workspace_has_public_template_for_workflow(
                entry,
                s_hala_circuit_public_workflows[i])) {
            ++service_covered;
        }
        if (hala_circuit_workspace_has_public_sample_for_workflow(
                entry,
                s_hala_circuit_public_workflows[i])) {
            ++acceptance_covered;
        }
    }
    summary->public_workflow_service_coverage_ratio =
        (double)service_covered /
        (double)(sizeof(s_hala_circuit_public_workflows) /
                 sizeof(s_hala_circuit_public_workflows[0]));
    summary->public_workflow_acceptance_coverage_ratio =
        (double)acceptance_covered /
        (double)(sizeof(s_hala_circuit_public_workflows) /
                 sizeof(s_hala_circuit_public_workflows[0]));
    for (i = 0u; i < (uint32_t)(sizeof(gate_targets) / sizeof(gate_targets[0])); ++i) {
        const hala_circuit_workspace_route_t* route =
            hala_circuit_workspace_find_route_by_target(entry, gate_targets[i]);
        ++carrier_check_count;
        if (hala_circuit_workspace_route_carries_required_objects(route)) {
            ++carrier_pass_count;
        }
    }
    summary->formal_carrier_coverage_ratio =
        carrier_check_count > 0u ? (double)carrier_pass_count / (double)carrier_check_count : 0.0;
    for (i = 0u;
         i < (uint32_t)(sizeof(s_hala_circuit_workspace_acceptance_cases) /
                        sizeof(s_hala_circuit_workspace_acceptance_cases[0]));
         ++i) {
        hala_circuit_bundle_t bundle;
        hala_circuit_acceptance_report_t validation_report;
        hala_status_t status;
        const hala_circuit_workspace_acceptance_case_descriptor_t* descriptor =
            &s_hala_circuit_workspace_acceptance_cases[i];
        hala_circuit_workspace_case_report_t* case_report = &case_reports[i];
        memset(&bundle, 0, sizeof(bundle));
        memset(&validation_report, 0, sizeof(validation_report));
        status = hala_circuit_build_public_sample(descriptor->sample_id, &bundle);
        if (status != HALA_OK) {
            case_report->build_failed = 1u;
            case_report->failure_count = 1u;
            case_report->accepted = 0u;
            continue;
        }
        status = hala_circuit_bundle_validate(&bundle, &validation_report);
        case_report->functional_score = validation_report.functional_score;
        case_report->numerical_score = validation_report.numerical_score;
        case_report->performance_score = validation_report.performance_score;
        if (status != HALA_OK) {
            case_report->validation_failed = 1u;
            case_report->failure_count += 1u;
        } else {
            case_report->validation_message_count = validation_report.failure_count;
            for (uint32_t message_index = 0u;
                 message_index < validation_report.failure_count && message_index < 8u;
                 ++message_index) {
                hala_circuit_copy_text(
                    case_report->validation_messages[message_index],
                    sizeof(case_report->validation_messages[message_index]),
                    validation_report.messages[message_index]);
            }
            case_report->failure_count += validation_report.failure_count;
        }
        if (case_report->functional_score < descriptor->functional_threshold) {
            case_report->functional_threshold_failed = 1u;
            case_report->failure_count += 1u;
        }
        if (case_report->numerical_score < descriptor->numerical_threshold) {
            case_report->numerical_threshold_failed = 1u;
            case_report->failure_count += 1u;
        }
        if (case_report->performance_score < descriptor->performance_threshold) {
            case_report->performance_threshold_failed = 1u;
            case_report->failure_count += 1u;
        }
        if (!hala_circuit_text_empty(bundle.explanation.external_bridge_provider) &&
            strcmp(bundle.explanation.replacement_phase, "first_usable_capability") != 0) {
            case_report->bridge_stage_mismatch = 1u;
            case_report->failure_count += 1u;
        }
        case_report->accepted =
            (case_report->failure_count == 0u && status == HALA_OK &&
             validation_report.accepted != 0u)
                ? 1u
                : 0u;
        if (i == 0u || case_report->numerical_score < summary->min_builtin_numerical_score) {
            summary->min_builtin_numerical_score = case_report->numerical_score;
        }
        if (i == 0u || case_report->performance_score < summary->min_builtin_performance_score) {
            summary->min_builtin_performance_score = case_report->performance_score;
        }
        hala_circuit_bundle_destroy(&bundle);
    }
    if (summary->formal_object_coverage_ratio + 1.0e-12 < 1.0) {
        summary->failing_gate_ids[summary->failing_gate_count++] = "formal_object_coverage";
    }
    if (summary->required_workflow_coverage_ratio + 1.0e-12 < 1.0) {
        summary->failing_gate_ids[summary->failing_gate_count++] = "workflow_coverage";
    }
    if (summary->min_builtin_numerical_score + 1.0e-12 < 0.99) {
        summary->failing_gate_ids[summary->failing_gate_count++] =
            "frozen_bundle_numerical_stability";
    }
    if (summary->min_builtin_performance_score + 1.0e-12 < 0.6) {
        summary->failing_gate_ids[summary->failing_gate_count++] =
            "hardware_promotion_readiness_baseline";
    }
    if (summary->public_workflow_service_coverage_ratio + 1.0e-12 < 1.0) {
        summary->failing_gate_ids[summary->failing_gate_count++] =
            "public_workflow_service_coverage";
    }
    if (summary->public_workflow_acceptance_coverage_ratio + 1.0e-12 < 1.0) {
        summary->failing_gate_ids[summary->failing_gate_count++] =
            "public_workflow_acceptance_coverage";
    }
    if (summary->formal_carrier_coverage_ratio + 1.0e-12 < 1.0) {
        summary->failing_gate_ids[summary->failing_gate_count++] = "formal_carrier_coverage";
    }
    summary->passed = summary->failing_gate_count == 0u;
    for (i = 0u; i < summary->case_count; ++i) {
        if (case_reports[i].accepted == 0u) {
            summary->passed = 0u;
            break;
        }
    }
    return HALA_OK;
}

static void hala_circuit_json_write_workspace_case_diagnostics(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_workspace_acceptance_case_descriptor_t* descriptor,
    const hala_circuit_workspace_case_report_t* report,
    uint32_t indent_level) {
    uint32_t emitted = 0u;
    uint32_t i;
    if (report->failure_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    if (report->build_failed != 0u) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "code");
        hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_SAMPLE_BUILD_FAILED");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
        hala_circuit_json_append_json_string(writer, "warning");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "message");
        hala_circuit_json_append_json_string(
            writer,
            "acceptance case bundle could not be built from the frozen public sample");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "case_id");
        hala_circuit_json_append_json_string(writer, descriptor->sample_id);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        emitted += 1u;
    }
    if (report->validation_failed != 0u) {
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "code");
        hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_BUNDLE_VALIDATION_FAILED");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
        hala_circuit_json_append_json_string(writer, "warning");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "message");
        hala_circuit_json_append_json_string(
            writer,
            "acceptance case bundle failed validation before frozen-threshold evaluation");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "case_id");
        hala_circuit_json_append_json_string(writer, descriptor->sample_id);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        emitted += 1u;
    }
    for (i = 0u; i < report->validation_message_count; ++i) {
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "code");
        hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_BUNDLE_VALIDATION_MESSAGE");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
        hala_circuit_json_append_json_string(writer, "warning");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "message");
        hala_circuit_json_append_json_string(writer, report->validation_messages[i]);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "case_id");
        hala_circuit_json_append_json_string(writer, descriptor->sample_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "message_index");
        hala_circuit_json_append_uint32(writer, i);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        emitted += 1u;
    }
    if (report->functional_threshold_failed != 0u) {
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "code");
        hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_FUNCTIONAL_THRESHOLD_NOT_MET");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
        hala_circuit_json_append_json_string(writer, "warning");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "message");
        hala_circuit_json_append_json_string(
            writer,
            "acceptance case does not meet the frozen functional threshold");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "case_id");
        hala_circuit_json_append_json_string(writer, descriptor->sample_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "functional_score");
        hala_circuit_json_append_double(writer, report->functional_score);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "required_score");
        hala_circuit_json_append_double(writer, descriptor->functional_threshold);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        emitted += 1u;
    }
    if (report->numerical_threshold_failed != 0u) {
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "code");
        hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_NUMERICAL_THRESHOLD_NOT_MET");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
        hala_circuit_json_append_json_string(writer, "warning");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "message");
        hala_circuit_json_append_json_string(
            writer,
            "acceptance case does not meet the frozen numerical threshold");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "case_id");
        hala_circuit_json_append_json_string(writer, descriptor->sample_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "numerical_score");
        hala_circuit_json_append_double(writer, report->numerical_score);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "required_score");
        hala_circuit_json_append_double(writer, descriptor->numerical_threshold);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        emitted += 1u;
    }
    if (report->performance_threshold_failed != 0u) {
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "code");
        hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_PERFORMANCE_THRESHOLD_NOT_MET");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
        hala_circuit_json_append_json_string(writer, "warning");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "message");
        hala_circuit_json_append_json_string(
            writer,
            "acceptance case does not meet the frozen performance threshold");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "case_id");
        hala_circuit_json_append_json_string(writer, descriptor->sample_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "performance_score");
        hala_circuit_json_append_double(writer, report->performance_score);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "required_score");
        hala_circuit_json_append_double(writer, descriptor->performance_threshold);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        emitted += 1u;
    }
    if (report->bridge_stage_mismatch != 0u) {
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "code");
        hala_circuit_json_append_json_string(
            writer,
            "HALA_CIRCUIT_BRIDGE_REPLACEMENT_STAGE_MISMATCH");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
        hala_circuit_json_append_json_string(writer, "warning");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "message");
        hala_circuit_json_append_json_string(
            writer,
            "external bridge replacement stage must align with the frozen bridge-exit policy");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "case_id");
        hala_circuit_json_append_json_string(writer, descriptor->sample_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "expected_replacement_phase");
        hala_circuit_json_append_json_string(writer, "first_usable_capability");
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
    }
    hala_circuit_json_append_char(writer, '\n');
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, ']');
}

static void hala_circuit_json_write_workspace_acceptance_evaluation(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_workspace_case_report_t* case_reports,
    const hala_circuit_workspace_acceptance_summary_t* summary,
    uint32_t indent_level) {
    uint32_t i;
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "metrics");
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "formal_object_coverage_ratio");
    hala_circuit_json_append_double(writer, summary->formal_object_coverage_ratio);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "required_workflow_coverage_ratio");
    hala_circuit_json_append_double(writer, summary->required_workflow_coverage_ratio);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "public_workflow_service_coverage_ratio");
    hala_circuit_json_append_double(writer, summary->public_workflow_service_coverage_ratio);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "public_workflow_acceptance_coverage_ratio");
    hala_circuit_json_append_double(writer, summary->public_workflow_acceptance_coverage_ratio);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "formal_carrier_coverage_ratio");
    hala_circuit_json_append_double(writer, summary->formal_carrier_coverage_ratio);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "min_builtin_numerical_score");
    hala_circuit_json_append_double(writer, summary->min_builtin_numerical_score);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "min_builtin_performance_score");
    hala_circuit_json_append_double(writer, summary->min_builtin_performance_score);
    hala_circuit_json_append_text(writer, "\n");
    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "},\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "case_reports");
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u; i < summary->case_count; ++i) {
        const hala_circuit_workspace_acceptance_case_descriptor_t* descriptor =
            &s_hala_circuit_workspace_acceptance_cases[i];
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "case");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "case_id");
        hala_circuit_json_append_json_string(writer, descriptor->sample_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "scenario");
        hala_circuit_json_append_json_string(writer, descriptor->scenario);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "workflow_id");
        hala_circuit_json_append_json_string(writer, descriptor->workflow_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "bundle_name");
        hala_circuit_json_append_json_string(writer, descriptor->bundle_name);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "asset_path");
        hala_circuit_json_append_json_string(writer, descriptor->asset_path);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "required_objects");
        hala_circuit_json_write_const_text_list(
            writer,
            s_hala_circuit_workspace_required_objects,
            (uint32_t)(sizeof(s_hala_circuit_workspace_required_objects) /
                       sizeof(s_hala_circuit_workspace_required_objects[0])),
            indent_level + 4u);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "thresholds");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 5u, "functional_threshold");
        hala_circuit_json_append_double(writer, descriptor->functional_threshold);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 5u, "numerical_threshold");
        hala_circuit_json_append_double(writer, descriptor->numerical_threshold);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 5u, "performance_threshold");
        hala_circuit_json_append_double(writer, descriptor->performance_threshold);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 4u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 3u);
        hala_circuit_json_append_text(writer, "},\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "functional_score");
        hala_circuit_json_append_double(writer, case_reports[i].functional_score);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "numerical_score");
        hala_circuit_json_append_double(writer, case_reports[i].numerical_score);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "performance_score");
        hala_circuit_json_append_double(writer, case_reports[i].performance_score);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "failure_count");
        hala_circuit_json_append_uint32(writer, case_reports[i].failure_count);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "diagnostics");
        hala_circuit_json_write_workspace_case_diagnostics(
            writer,
            descriptor,
            &case_reports[i],
            indent_level + 3u);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "accepted");
        hala_circuit_json_append_bool(writer, case_reports[i].accepted != 0u);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}");
        if (i + 1u < summary->case_count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "],\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "passed");
    hala_circuit_json_append_bool(writer, summary->passed != 0u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "failing_gate_ids");
    hala_circuit_json_write_const_text_list(
        writer,
        summary->failing_gate_ids,
        summary->failing_gate_count,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "diagnostics");
    hala_circuit_json_append_text(writer, "[\n");
    hala_circuit_json_append_indent(writer, indent_level + 2u);
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "code");
    hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_ACCEPTANCE_EVALUATED");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "severity");
    hala_circuit_json_append_json_string(writer, "info");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "message");
    hala_circuit_json_append_json_string(
        writer,
        "foundation-frozen schematic acceptance evidence has been evaluated");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "context");
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 4u, "case_count");
    hala_circuit_json_append_uint32(writer, summary->case_count);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 4u, "failing_gate_count");
    hala_circuit_json_append_uint32(writer, summary->failing_gate_count);
    hala_circuit_json_append_text(writer, "\n");
    hala_circuit_json_append_indent(writer, indent_level + 3u);
    hala_circuit_json_append_text(writer, "}\n");
    hala_circuit_json_append_indent(writer, indent_level + 2u);
    hala_circuit_json_append_text(writer, "}");
    if (summary->failing_gate_count > 0u) {
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "code");
        hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_ACCEPTANCE_GATES_FAILED");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "severity");
        hala_circuit_json_append_json_string(writer, "warning");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "message");
        hala_circuit_json_append_json_string(
            writer,
            "one or more foundation-frozen acceptance gates are not satisfied");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "failing_gate_ids");
        hala_circuit_json_write_const_text_list(
            writer,
            summary->failing_gate_ids,
            summary->failing_gate_count,
            indent_level + 4u);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 3u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}");
    }
    hala_circuit_json_append_char(writer, '\n');
    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "]\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "}");
}

static void hala_circuit_json_write_workspace_asset_inventory(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_workspace_asset_status_t* statuses,
    uint32_t count,
    uint32_t indent_level) {
    uint32_t i;
    hala_circuit_json_append_text(writer, "{\n");
    for (i = 0u; i < count; ++i) {
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_json_string(writer, statuses[i].asset_path);
        hala_circuit_json_append_text(writer, ": {\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "exists");
        hala_circuit_json_append_bool(writer, statuses[i].exists != 0u);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "size_bytes");
        hala_circuit_json_append_size(writer, statuses[i].size_bytes);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "sha256");
        hala_circuit_json_append_json_string(writer, statuses[i].sha256);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        if (i + 1u < count) {
            hala_circuit_json_append_char(writer, ',');
        }
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "}");
}

static void hala_circuit_json_write_workspace_review_public_sample_packages(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id,
    uint32_t indent_level) {
    uint32_t i;
    uint32_t emitted = 0u;
    if (entry == NULL || hala_circuit_text_empty(workflow_id)) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u; i < entry->public_sample_package_count; ++i) {
        const hala_circuit_public_sample_package_t* package =
            &entry->public_sample_packages[i];
        if (strcmp(package->workflow_id, workflow_id) != 0) {
            continue;
        }
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "sample_id");
        hala_circuit_json_append_json_string(writer, package->sample_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "display_name");
        hala_circuit_json_append_json_string(writer, package->display_name);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "asset_path");
        hala_circuit_json_append_json_string(writer, package->asset_path);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "workflow_id");
        hala_circuit_json_append_json_string(writer, package->workflow_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "bundle_name");
        hala_circuit_json_append_json_string(writer, package->bundle_name);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "required_objects");
        hala_circuit_json_write_text_list(
            writer,
            package->required_objects,
            package->required_object_count,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "integration_targets");
        hala_circuit_json_write_text_list(
            writer,
            package->integration_targets,
            package->integration_target_count,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        ++emitted;
    }
    if (emitted > 0u) {
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "]");
}

static void hala_circuit_json_write_workspace_review_template_assets(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_workspace_entry_t* entry,
    const char* workflow_id,
    uint32_t indent_level) {
    uint32_t i;
    uint32_t emitted = 0u;
    if (entry == NULL || hala_circuit_text_empty(workflow_id)) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u; i < entry->template_asset_count; ++i) {
        const hala_circuit_template_asset_t* asset = &entry->template_assets[i];
        if (strcmp(asset->workflow_id, workflow_id) != 0) {
            continue;
        }
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "template_id");
        hala_circuit_json_append_json_string(writer, asset->template_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "scenario");
        hala_circuit_json_append_json_string(writer, asset->scenario);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "workflow_id");
        hala_circuit_json_append_json_string(writer, asset->workflow_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "asset_path");
        hala_circuit_json_append_json_string(writer, asset->asset_path);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "commitment");
        hala_circuit_json_append_json_string(writer, asset->commitment);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "reference_profile");
        hala_circuit_json_append_json_string(writer, asset->reference_profile);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        ++emitted;
    }
    if (emitted > 0u) {
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "]");
}

static void hala_circuit_json_write_workspace_review_acceptance_cases(
    hala_circuit_json_writer_t* writer,
    const char* workflow_id,
    uint32_t indent_level) {
    uint32_t i;
    uint32_t emitted = 0u;
    if (hala_circuit_text_empty(workflow_id)) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u;
         i < (uint32_t)(sizeof(s_hala_circuit_workspace_acceptance_cases) /
                        sizeof(s_hala_circuit_workspace_acceptance_cases[0]));
         ++i) {
        const hala_circuit_workspace_acceptance_case_descriptor_t* descriptor =
            &s_hala_circuit_workspace_acceptance_cases[i];
        if (strcmp(descriptor->workflow_id, workflow_id) != 0) {
            continue;
        }
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "case_id");
        hala_circuit_json_append_json_string(writer, descriptor->sample_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "scenario");
        hala_circuit_json_append_json_string(writer, descriptor->scenario);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "workflow_id");
        hala_circuit_json_append_json_string(writer, descriptor->workflow_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "asset_path");
        hala_circuit_json_append_json_string(writer, descriptor->asset_path);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "bundle_name");
        hala_circuit_json_append_json_string(writer, descriptor->bundle_name);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        ++emitted;
    }
    if (emitted > 0u) {
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "]");
}

static void hala_circuit_json_write_workspace_review_integration_routes(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_workspace_entry_t* entry,
    uint32_t indent_level) {
    uint32_t i;
    if (entry == NULL || entry->route_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u; i < entry->route_count; ++i) {
        const hala_circuit_workspace_route_t* route = &entry->routes[i];
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "route_id");
        hala_circuit_json_append_json_string(writer, route->route_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "target");
        hala_circuit_json_append_json_string(writer, route->target);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "entry_target");
        hala_circuit_json_append_json_string(writer, route->entry_target);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "package_id");
        hala_circuit_json_append_json_string(writer, route->package_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "required_objects");
        hala_circuit_json_write_text_list(
            writer,
            route->required_objects,
            route->required_object_count,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "diagnostic_tags");
        hala_circuit_json_write_text_list(
            writer,
            route->diagnostic_tags,
            route->diagnostic_tag_count,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        if (i + 1u < entry->route_count) {
            hala_circuit_json_append_text(writer, ",");
        }
        hala_circuit_json_append_text(writer, "\n");
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "]");
}

static void hala_circuit_json_write_workspace_review_derived_output_deliverables(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_workspace_workflow_descriptor_t* workflow,
    uint32_t indent_level) {
    uint32_t i;
    uint32_t emitted = 0u;
    static const char* const solver_snapshot_audience[2] = {
        "circuit_algorithm_engineer",
        "circuit_application_researcher",
    };
    if (workflow == NULL) {
        hala_circuit_json_append_text(writer, "[]");
        return;
    }
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u; i < workflow->derived_output_count; ++i) {
        if (!hala_circuit_workspace_workflow_derived_output_has_deliverable(
                workflow->workflow_id,
                workflow->derived_outputs[i])) {
            continue;
        }
        if (emitted > 0u) {
            hala_circuit_json_append_text(writer, ",\n");
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "deliverable_id");
        hala_circuit_json_append_json_string(writer, "foundation_solver_snapshot_output");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "category");
        hala_circuit_json_append_json_string(writer, "functional");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "asset_path");
        hala_circuit_json_append_json_string(writer, workflow->derived_outputs[i]);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "stage");
        hala_circuit_json_append_json_string(writer, "foundation_frozen");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "commitment");
        hala_circuit_json_append_json_string(writer, "public_mainline");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "audience");
        hala_circuit_json_write_const_text_list(
            writer,
            solver_snapshot_audience,
            2u,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        ++emitted;
    }
    if (emitted > 0u) {
        hala_circuit_json_append_char(writer, '\n');
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "]");
}

static void hala_circuit_json_write_workspace_workflow_reviews(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_workspace_entry_t* entry,
    uint32_t indent_level) {
    uint32_t i;
    hala_circuit_json_append_text(writer, "[\n");
    for (i = 0u;
         i < (uint32_t)(sizeof(s_hala_circuit_workspace_workflows) /
                        sizeof(s_hala_circuit_workspace_workflows[0]));
         ++i) {
        const hala_circuit_workspace_workflow_descriptor_t* workflow =
            &s_hala_circuit_workspace_workflows[i];
        uint32_t sample_count =
            hala_circuit_workspace_sample_count_for_workflow(entry, workflow->workflow_id);
        uint32_t template_count =
            hala_circuit_workspace_template_count_for_workflow(entry, workflow->workflow_id);
        uint32_t acceptance_case_count =
            hala_circuit_workspace_acceptance_case_count_for_workflow(
                workflow->workflow_id);
        uint32_t route_count = entry == NULL ? 0u : entry->route_count;
        uint32_t derived_output_deliverable_count =
            hala_circuit_workspace_workflow_derived_output_deliverable_count(workflow);

        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "workflow");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "workflow_id");
        hala_circuit_json_append_json_string(writer, workflow->workflow_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "display_name");
        hala_circuit_json_append_json_string(writer, workflow->display_name);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "required_objects");
        hala_circuit_json_write_const_text_list(
            writer,
            workflow->required_objects,
            workflow->required_object_count,
            indent_level + 3u);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "outputs");
        hala_circuit_json_write_const_text_list(
            writer,
            workflow->outputs,
            workflow->output_count,
            indent_level + 3u);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "derived_outputs");
        hala_circuit_json_write_const_text_list(
            writer,
            workflow->derived_outputs,
            workflow->derived_output_count,
            indent_level + 3u);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "commitment");
        hala_circuit_json_append_json_string(writer, workflow->commitment);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "},\n");

        hala_circuit_json_append_key(writer, indent_level + 2u, "public_sample_packages");
        hala_circuit_json_write_workspace_review_public_sample_packages(
            writer,
            entry,
            workflow->workflow_id,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, ",\n");

        hala_circuit_json_append_key(writer, indent_level + 2u, "template_assets");
        hala_circuit_json_write_workspace_review_template_assets(
            writer,
            entry,
            workflow->workflow_id,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, ",\n");

        hala_circuit_json_append_key(writer, indent_level + 2u, "acceptance_cases");
        hala_circuit_json_write_workspace_review_acceptance_cases(
            writer,
            workflow->workflow_id,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, ",\n");

        hala_circuit_json_append_key(writer, indent_level + 2u, "integration_routes");
        hala_circuit_json_write_workspace_review_integration_routes(
            writer,
            entry,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, ",\n");

        hala_circuit_json_append_key(writer, indent_level + 2u, "derived_output_deliverables");
        hala_circuit_json_write_workspace_review_derived_output_deliverables(
            writer,
            workflow,
            indent_level + 2u);
        hala_circuit_json_append_text(writer, ",\n");

        hala_circuit_json_append_key(writer, indent_level + 2u, "diagnostics");
        hala_circuit_json_append_text(writer, "[\n");
        hala_circuit_json_append_indent(writer, indent_level + 3u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "code");
        hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_WORKFLOW_REVIEW_READY");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "severity");
        hala_circuit_json_append_json_string(writer, "info");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "message");
        hala_circuit_json_append_json_string(
            writer,
            "workflow review is ready with frozen objects, evidence, and integration routes");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 4u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 5u, "workflow_id");
        hala_circuit_json_append_json_string(writer, workflow->workflow_id);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 5u, "template_count");
        hala_circuit_json_append_uint32(writer, template_count);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 5u, "sample_count");
        hala_circuit_json_append_uint32(writer, sample_count);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 5u, "acceptance_case_count");
        hala_circuit_json_append_uint32(writer, acceptance_case_count);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 5u, "route_count");
        hala_circuit_json_append_uint32(writer, route_count);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 5u, "derived_output_count");
        hala_circuit_json_append_uint32(writer, workflow->derived_output_count);
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(
            writer,
            indent_level + 5u,
            "derived_output_deliverable_count");
        hala_circuit_json_append_uint32(writer, derived_output_deliverable_count);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 4u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 3u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "]\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
        if (i + 1u <
            (uint32_t)(sizeof(s_hala_circuit_workspace_workflows) /
                       sizeof(s_hala_circuit_workspace_workflows[0]))) {
            hala_circuit_json_append_text(writer, ",");
        }
        hala_circuit_json_append_text(writer, "\n");
    }
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "]");
}

static void hala_circuit_json_write_workspace_diagnostics(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_workspace_entry_t* entry,
    const hala_circuit_workspace_acceptance_summary_t* summary,
    uint32_t indent_level) {
    hala_circuit_json_append_text(writer, "[\n");
    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "code");
    hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_FOUNDATION_FROZEN");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
    hala_circuit_json_append_json_string(writer, "info");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "message");
    hala_circuit_json_append_json_string(
        writer,
        "schematic modeling freezes formal objects, workflow contracts, acceptance cases, and integration targets");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "context");
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "formal_objects");
    hala_circuit_json_append_uint32(writer, 4u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "acceptance_cases");
    hala_circuit_json_append_uint32(writer, summary->case_count);
    hala_circuit_json_append_text(writer, "\n");
    hala_circuit_json_append_indent(writer, indent_level + 2u);
    hala_circuit_json_append_text(writer, "}\n");
    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "},\n");

    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "code");
    hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_INTERNAL_LANES_NOT_PUBLIC");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
    hala_circuit_json_append_json_string(writer, "warning");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "message");
    hala_circuit_json_append_json_string(
        writer,
        "LTspice, PSpice, Simscape, and hardware promotion tracks remain internal-validation lanes during the foundation-frozen stage");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "context");
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "internal_validation_capabilities");
    hala_circuit_json_append_uint32(writer, 7u);
    hala_circuit_json_append_text(writer, "\n");
    hala_circuit_json_append_indent(writer, indent_level + 2u);
    hala_circuit_json_append_text(writer, "}\n");
    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "},\n");

    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "code");
    hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_ACCEPTANCE_EVALUATED");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
    hala_circuit_json_append_json_string(writer, "info");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "message");
    hala_circuit_json_append_json_string(
        writer,
        "foundation-frozen schematic acceptance evidence has been evaluated");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "context");
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "case_count");
    hala_circuit_json_append_uint32(writer, summary->case_count);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "failing_gate_count");
    hala_circuit_json_append_uint32(writer, summary->failing_gate_count);
    hala_circuit_json_append_text(writer, "\n");
    hala_circuit_json_append_indent(writer, indent_level + 2u);
    hala_circuit_json_append_text(writer, "}\n");
    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "}");

    if (summary->missing_asset_count > 0u) {
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "code");
        hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_RESOURCE_ASSETS_MISSING");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
        hala_circuit_json_append_json_string(writer, "warning");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "message");
        hala_circuit_json_append_json_string(
            writer,
            "one or more frozen schematic-modeling assets are missing from the foundation asset set");
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_append_key(writer, indent_level + 2u, "context");
        hala_circuit_json_append_text(writer, "{\n");
        hala_circuit_json_append_key(writer, indent_level + 3u, "missing_asset_count");
        hala_circuit_json_append_uint32(writer, summary->missing_asset_count);
        hala_circuit_json_append_text(writer, "\n");
        hala_circuit_json_append_indent(writer, indent_level + 2u);
        hala_circuit_json_append_text(writer, "}\n");
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_text(writer, "}");
    }

    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "code");
    hala_circuit_json_append_json_string(writer, "HALA_CIRCUIT_WORKSPACE_ENTRY_READY");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "severity");
    hala_circuit_json_append_json_string(writer, "info");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "message");
    hala_circuit_json_append_json_string(
        writer,
        "foundation-frozen schematic workspace entry is ready for frozen bundles and public samples");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 2u, "context");
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "entry_id");
    hala_circuit_json_append_json_string(writer, entry->entry_id);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "route_count");
    hala_circuit_json_append_uint32(writer, entry->route_count);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 3u, "public_sample_count");
    hala_circuit_json_append_uint32(writer, entry->public_sample_package_count);
    hala_circuit_json_append_text(writer, "\n");
    hala_circuit_json_append_indent(writer, indent_level + 2u);
    hala_circuit_json_append_text(writer, "}\n");
    hala_circuit_json_append_indent(writer, indent_level + 1u);
    hala_circuit_json_append_text(writer, "}\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "]");
}

static hala_status_t hala_circuit_bundle_export_precheck(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size) {
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK_ARG(bundle->schematic.abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    if (bundle->topology.node_count > 0u || bundle->topology.branch_count > 0u) {
        HALA_CHECK_ARG(bundle->topology.abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    }
    if (bundle->layout.placement_count > 0u ||
        bundle->layout.wire_count > 0u ||
        bundle->layout.annotation_count > 0u) {
        HALA_CHECK_ARG(bundle->layout.abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    }
    HALA_CHECK_ARG(bundle->explanation.abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    return HALA_OK;
}

static void hala_circuit_bundle_collect_acceptance_report(
    const hala_circuit_bundle_t* bundle,
    hala_circuit_acceptance_report_t* report) {
    if (report == NULL) {
        return;
    }
    memset(report, 0, sizeof(*report));
    if (bundle == NULL) {
        return;
    }
    if (hala_circuit_bundle_validate(bundle, report) != HALA_OK) {
        memset(report, 0, sizeof(*report));
    }
}

static hala_status_t hala_circuit_format_regression_sample_asset_path(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size) {
    static const char s_hala_circuit_schematic_suffix[] = "_schematic";
    const char* object_id;
    size_t object_id_length;
    size_t suffix_length;
    char sample_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    int written;
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(buffer);
    HALA_CHECK_ARG(buffer_size > 0u);
    HALA_CHECK_ARG(!hala_circuit_text_empty(bundle->regression_sample_package));
    object_id = bundle->schematic.object_id;
    HALA_CHECK_ARG(!hala_circuit_text_empty(object_id));
    object_id_length = strlen(object_id);
    suffix_length = strlen(s_hala_circuit_schematic_suffix);
    if (object_id_length > suffix_length &&
        strcmp(object_id + object_id_length - suffix_length, s_hala_circuit_schematic_suffix) == 0) {
        object_id_length -= suffix_length;
    }
    HALA_CHECK_ARG(object_id_length > 0u);
    HALA_CHECK_ARG(object_id_length < sizeof(sample_name));
    memcpy(sample_name, object_id, object_id_length);
    sample_name[object_id_length] = '\0';
    written = snprintf(
        buffer,
        buffer_size,
        "%s/%s.json",
        bundle->regression_sample_package,
        sample_name);
    HALA_CHECK_ARG(written > 0);
    HALA_CHECK_ARG((size_t)written < buffer_size);
    return HALA_OK;
}

static void hala_circuit_json_append_indented_block(
    hala_circuit_json_writer_t* writer,
    const char* text,
    uint32_t indent_level) {
    const char* cursor = text;
    if (writer == NULL || text == NULL) {
        return;
    }
    while (*cursor != '\0') {
        hala_circuit_json_append_char(writer, *cursor);
        if (*cursor == '\n' && cursor[1] != '\0') {
            hala_circuit_json_append_indent(writer, indent_level);
        }
        ++cursor;
    }
}

static void hala_circuit_json_write_bundle_benchmark_references(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    uint32_t indent_level) {
    if (hala_circuit_text_empty(bundle->explanation.benchmark_reference_a) &&
        hala_circuit_text_empty(bundle->explanation.benchmark_reference_b)) {
        hala_circuit_json_append_text(writer, "[]");
    } else {
        uint32_t benchmark_count = 0u;
        const char* benchmarks[2];
        if (!hala_circuit_text_empty(bundle->explanation.benchmark_reference_a)) {
            benchmarks[benchmark_count++] = bundle->explanation.benchmark_reference_a;
        }
        if (!hala_circuit_text_empty(bundle->explanation.benchmark_reference_b)) {
            benchmarks[benchmark_count++] = bundle->explanation.benchmark_reference_b;
        }
        hala_circuit_json_write_const_text_list(
            writer,
            benchmarks,
            benchmark_count,
            indent_level);
    }
}

static void hala_circuit_json_write_basic_diagnostic(
    hala_circuit_json_writer_t* writer,
    uint32_t indent_level,
    const char* code,
    const char* severity,
    const char* message) {
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "code");
    hala_circuit_json_append_json_string(writer, code);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "severity");
    hala_circuit_json_append_json_string(writer, severity);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "message");
    hala_circuit_json_append_json_string(writer, message);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "context");
    hala_circuit_json_append_text(writer, "{}\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

HALA_EXPORT void hala_circuit_foundation_freeze_gate_report_init(
    hala_circuit_foundation_freeze_gate_report_t* report) {
    if (report == NULL) {
        return;
    }
    memset(report, 0, sizeof(*report));
    report->abi_version = HALA_CIRCUIT_SCHEMATIC_ABI_V1;
    hala_circuit_copy_text(
        report->gate_id,
        sizeof(report->gate_id),
        "schematic_modeling_foundation_freeze_gate");
    hala_circuit_copy_text(report->topic, sizeof(report->topic), "schematic_modeling");
    hala_circuit_copy_text(report->stage_name, sizeof(report->stage_name), "foundation_frozen");
    hala_circuit_copy_text(
        report->version_tag,
        sizeof(report->version_tag),
        "hala.circuit.foundation.v1");
}

static void hala_circuit_foundation_freeze_gate_report_add_failure(
    hala_circuit_foundation_freeze_gate_report_t* report,
    const char* gate_id) {
    uint32_t i;
    if (report == NULL || hala_circuit_text_empty(gate_id)) {
        return;
    }
    for (i = 0u; i < report->failing_gate_count; ++i) {
        if (strcmp(report->failing_gate_ids[i], gate_id) == 0) {
            report->failure_count = report->failing_gate_count;
            return;
        }
    }
    if (report->failing_gate_count >= HALA_CIRCUIT_FREEZE_GATE_MAX) {
        return;
    }
    hala_circuit_copy_text(
        report->failing_gate_ids[report->failing_gate_count],
        sizeof(report->failing_gate_ids[report->failing_gate_count]),
        gate_id);
    report->failing_gate_count += 1u;
    report->failure_count = report->failing_gate_count;
}

static void hala_circuit_foundation_freeze_gate_report_add_diagnostic(
    hala_circuit_foundation_freeze_gate_report_t* report,
    const char* code,
    const char* severity,
    const char* message) {
    hala_circuit_foundation_asset_sync_diagnostic_t* diagnostic;
    if (report == NULL || hala_circuit_text_empty(code) ||
        hala_circuit_text_empty(severity) ||
        hala_circuit_text_empty(message) ||
        report->diagnostic_count >= HALA_CIRCUIT_REFERENCE_ASSET_MAX) {
        return;
    }
    diagnostic = &report->diagnostics[report->diagnostic_count++];
    hala_circuit_copy_text(diagnostic->code, sizeof(diagnostic->code), code);
    hala_circuit_copy_text(diagnostic->severity, sizeof(diagnostic->severity), severity);
    hala_circuit_copy_text(diagnostic->message, sizeof(diagnostic->message), message);
}

HALA_EXPORT hala_status_t hala_circuit_evaluate_foundation_freeze_gate(
    hala_circuit_foundation_freeze_gate_report_t* report) {
    hala_circuit_bundle_t bundle;
    hala_circuit_workspace_entry_t entry;
    hala_circuit_foundation_manifest_t manifest;
    hala_circuit_workspace_case_report_t case_reports[3];
    hala_circuit_workspace_acceptance_summary_t acceptance_summary;
    hala_status_t manifest_status;
    uint32_t i;
    uint32_t ready_object_semantics = 0u;
    uint32_t accepted_cases = 0u;
    uint32_t served_sample_workflows = 0u;
    uint32_t served_template_workflows = 0u;
    uint32_t integration_route_count = 0u;
    uint32_t ready_reuse_points = 0u;
    uint32_t workflow_count;

    HALA_CHECK_PTR(report);
    hala_circuit_foundation_freeze_gate_report_init(report);
    memset(&bundle, 0, sizeof(bundle));
    memset(&entry, 0, sizeof(entry));
    memset(&manifest, 0, sizeof(manifest));
    memset(case_reports, 0, sizeof(case_reports));
    memset(&acceptance_summary, 0, sizeof(acceptance_summary));

    hala_circuit_bundle_init(&bundle);
    hala_circuit_workspace_entry_init(&entry);
    hala_circuit_foundation_manifest_init(&manifest);

    HALA_CHECK(hala_circuit_build_public_sample("teaching_voltage_divider_bundle", &bundle));
    HALA_CHECK(hala_circuit_workspace_entry_build(&entry, &bundle));
    HALA_CHECK(hala_circuit_foundation_manifest_build(&manifest));
    HALA_CHECK(hala_circuit_workspace_prepare_acceptance_evaluation(
        &entry,
        case_reports,
        (uint32_t)(sizeof(case_reports) / sizeof(case_reports[0])),
        &acceptance_summary));

    manifest_status = hala_circuit_foundation_manifest_validate(&manifest, &bundle, &entry);
    if (manifest_status != HALA_OK) {
        hala_circuit_foundation_freeze_gate_report_add_failure(
            report,
            "foundation_manifest_contract");
    }

    report->formal_object_count =
        (uint32_t)(sizeof(s_hala_circuit_workspace_required_objects) /
                   sizeof(s_hala_circuit_workspace_required_objects[0]));
    report->object_semantic_count = manifest.object_semantic_count;
    for (i = 0u; i < manifest.object_semantic_count; ++i) {
        if (hala_circuit_object_semantic_complete(&manifest.object_semantics[i]) &&
            hala_circuit_workspace_object_known(manifest.object_semantics[i].object_id)) {
            ++ready_object_semantics;
        }
    }
    report->object_semantic_ready_count = ready_object_semantics;
    report->object_semantic_coverage_ratio =
        report->formal_object_count > 0u
            ? (double)ready_object_semantics / (double)report->formal_object_count
            : 0.0;

    workflow_count = (uint32_t)(sizeof(s_hala_circuit_public_workflows) /
                                sizeof(s_hala_circuit_public_workflows[0]));
    report->public_workflow_count = workflow_count;
    for (i = 0u; i < workflow_count; ++i) {
        if (hala_circuit_workspace_has_public_sample_for_workflow(
                &entry,
                s_hala_circuit_public_workflows[i])) {
            ++served_sample_workflows;
        }
        if (hala_circuit_workspace_has_public_template_for_workflow(
                &entry,
                s_hala_circuit_public_workflows[i])) {
            ++served_template_workflows;
        }
    }
    report->public_sample_workflow_count = served_sample_workflows;
    report->public_template_workflow_count = served_template_workflows;
    report->workflow_service_coverage_ratio =
        acceptance_summary.public_workflow_service_coverage_ratio;
    report->workflow_acceptance_coverage_ratio =
        acceptance_summary.public_workflow_acceptance_coverage_ratio;
    report->acceptance_case_count = acceptance_summary.case_count;
    report->min_builtin_numerical_score = acceptance_summary.min_builtin_numerical_score;
    report->min_builtin_performance_score = acceptance_summary.min_builtin_performance_score;
    for (i = 0u; i < acceptance_summary.case_count; ++i) {
        if (case_reports[i].accepted != 0u) {
            ++accepted_cases;
        }
    }
    report->accepted_acceptance_case_count = accepted_cases;

    report->integration_target_count = entry.integration_target_count;
    report->route_contract_count = entry.route_count;
    for (i = 0u; i < manifest.integration_target_count; ++i) {
        const hala_circuit_workspace_route_t* route =
            hala_circuit_workspace_find_route_by_target(&entry, manifest.integration_targets[i]);
        if (route != NULL && hala_circuit_workspace_route_carries_required_objects(route)) {
            ++integration_route_count;
        }
    }
    report->integration_target_coverage_ratio =
        manifest.integration_target_count > 0u
            ? (double)integration_route_count / (double)manifest.integration_target_count
            : 0.0;

    report->shared_reuse_point_count = manifest.shared_foundation_reuse_point_count;
    for (i = 0u; i < manifest.shared_foundation_reuse_point_count; ++i) {
        const hala_circuit_shared_foundation_reuse_point_t* reuse_point =
            &manifest.shared_foundation_reuse_points[i];
        uint32_t workflow_index;
        int ready = hala_circuit_shared_foundation_reuse_point_complete(reuse_point) &&
                    hala_circuit_find_alignment_entry(
                        manifest.shared_foundation_alignment,
                        manifest.shared_foundation_alignment_count,
                        reuse_point->alignment_key) >= 0 &&
                    hala_circuit_text_in_list(
                        manifest.runtime_alignment,
                        manifest.runtime_alignment_count,
                        reuse_point->foundation_owner);
        for (workflow_index = 0u;
             ready && workflow_index < reuse_point->consuming_workflow_count;
             ++workflow_index) {
            if (!hala_circuit_workflow_known(reuse_point->consuming_workflows[workflow_index])) {
                ready = 0;
            }
        }
        if (ready) {
            ++ready_reuse_points;
        }
    }
    report->shared_reuse_ready_count = ready_reuse_points;
    report->shared_foundation_reuse_ratio =
        report->shared_reuse_point_count > 0u
            ? (double)ready_reuse_points / (double)report->shared_reuse_point_count
            : 0.0;

    report->public_capability_count = manifest.public_capability_count;
    report->internal_validation_capability_count = manifest.internal_validation_capability_count;
    report->external_bridge_count = manifest.external_bridge_count;
    report->hardware_evaluation_lane_count = manifest.hardware_evaluation_lane_count;
    report->asset_path_count = manifest.asset_path_count;

    if (report->object_semantic_ready_count != report->formal_object_count ||
        report->object_semantic_count != report->formal_object_count) {
        hala_circuit_foundation_freeze_gate_report_add_failure(
            report,
            "formal_object_semantics_frozen");
    }
    if (report->workflow_service_coverage_ratio + 1.0e-12 < 1.0 ||
        report->public_template_workflow_count == 0u) {
        hala_circuit_foundation_freeze_gate_report_add_failure(
            report,
            "public_workflow_service_coverage");
    }
    if (report->workflow_acceptance_coverage_ratio + 1.0e-12 < 1.0 ||
        report->accepted_acceptance_case_count != report->acceptance_case_count) {
        hala_circuit_foundation_freeze_gate_report_add_failure(
            report,
            "public_workflow_acceptance_coverage");
    }
    if (report->min_builtin_numerical_score + 1.0e-12 < 0.99 ||
        report->min_builtin_performance_score + 1.0e-12 < 0.6) {
        hala_circuit_foundation_freeze_gate_report_add_failure(
            report,
            "quantitative_acceptance_thresholds");
    }
    if (report->integration_target_coverage_ratio + 1.0e-12 < 1.0 ||
        report->integration_target_count != manifest.integration_target_count ||
        report->route_contract_count < manifest.integration_target_count) {
        hala_circuit_foundation_freeze_gate_report_add_failure(
            report,
            "whole_machine_integration_routes");
    }
    if (report->shared_foundation_reuse_ratio + 1.0e-12 < 1.0 ||
        report->shared_reuse_point_count < 5u) {
        hala_circuit_foundation_freeze_gate_report_add_failure(
            report,
            "shared_foundation_reuse_points");
    }
    if (report->public_capability_count == 0u ||
        report->internal_validation_capability_count == 0u ||
        report->external_bridge_count != 3u ||
        report->hardware_evaluation_lane_count != 3u) {
        hala_circuit_foundation_freeze_gate_report_add_failure(
            report,
            "public_internal_lane_boundary");
    }
    if (report->asset_path_count !=
        (uint32_t)(sizeof(s_hala_circuit_asset_index) / sizeof(s_hala_circuit_asset_index[0]))) {
        hala_circuit_foundation_freeze_gate_report_add_failure(
            report,
            "foundation_asset_paths");
    }

    report->failure_count = report->failing_gate_count;
    report->ready = report->failure_count == 0u ? 1u : 0u;
    hala_circuit_foundation_freeze_gate_report_add_diagnostic(
        report,
        "HALA_CIRCUIT_FOUNDATION_FREEZE_GATE_EVALUATED",
        "info",
        "foundation-frozen schematic gate evaluated formal objects, shared reuse points, workflow evidence, and whole-machine entries");
    if (report->ready != 0u) {
        hala_circuit_foundation_freeze_gate_report_add_diagnostic(
            report,
            "HALA_CIRCUIT_FOUNDATION_FREEZE_GATE_READY",
            "info",
            "schematic modeling foundation gate is ready for the frozen object baseline");
    } else {
        hala_circuit_foundation_freeze_gate_report_add_diagnostic(
            report,
            "HALA_CIRCUIT_FOUNDATION_FREEZE_GATE_BLOCKED",
            "warning",
            "one or more foundation-frozen schematic gate checks did not pass");
    }

    hala_circuit_bundle_destroy(&bundle);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_foundation_freeze_gate_report_validate(
    const hala_circuit_foundation_freeze_gate_report_t* report) {
    uint32_t i;
    uint32_t expected_ready;
    HALA_CHECK_PTR(report);
    HALA_CHECK_ARG(report->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(report->gate_id));
    HALA_CHECK_ARG(strcmp(report->stage_name, "foundation_frozen") == 0);
    HALA_CHECK_ARG(strcmp(report->version_tag, "hala.circuit.foundation.v1") == 0);
    HALA_CHECK_ARG(report->formal_object_count == 4u);
    HALA_CHECK_ARG(report->object_semantic_count <= HALA_CIRCUIT_FOUNDATION_OBJECT_MAX);
    HALA_CHECK_ARG(report->object_semantic_ready_count <= report->object_semantic_count);
    HALA_CHECK_ARG(report->public_workflow_count == 3u);
    HALA_CHECK_ARG(report->public_sample_workflow_count <= report->public_workflow_count);
    HALA_CHECK_ARG(report->public_template_workflow_count <= report->public_workflow_count);
    HALA_CHECK_ARG(report->accepted_acceptance_case_count <= report->acceptance_case_count);
    HALA_CHECK_ARG(report->integration_target_count <= HALA_CIRCUIT_WORKSPACE_TARGET_MAX);
    HALA_CHECK_ARG(report->route_contract_count <= HALA_CIRCUIT_WORKSPACE_ROUTE_MAX);
    HALA_CHECK_ARG(report->shared_reuse_ready_count <= report->shared_reuse_point_count);
    HALA_CHECK_ARG(report->failing_gate_count <= HALA_CIRCUIT_FREEZE_GATE_MAX);
    HALA_CHECK_ARG(report->failure_count == report->failing_gate_count);
    HALA_CHECK_ARG(report->diagnostic_count > 0u);
    HALA_CHECK_ARG(report->diagnostic_count <= HALA_CIRCUIT_REFERENCE_ASSET_MAX);
    HALA_CHECK_ARG(isfinite(report->object_semantic_coverage_ratio));
    HALA_CHECK_ARG(isfinite(report->workflow_service_coverage_ratio));
    HALA_CHECK_ARG(isfinite(report->workflow_acceptance_coverage_ratio));
    HALA_CHECK_ARG(isfinite(report->shared_foundation_reuse_ratio));
    HALA_CHECK_ARG(isfinite(report->integration_target_coverage_ratio));
    HALA_CHECK_ARG(isfinite(report->min_builtin_numerical_score));
    HALA_CHECK_ARG(isfinite(report->min_builtin_performance_score));
    HALA_CHECK_ARG(
        report->object_semantic_coverage_ratio >= 0.0 &&
        report->object_semantic_coverage_ratio <= 1.0);
    HALA_CHECK_ARG(
        report->workflow_service_coverage_ratio >= 0.0 &&
        report->workflow_service_coverage_ratio <= 1.0);
    HALA_CHECK_ARG(
        report->workflow_acceptance_coverage_ratio >= 0.0 &&
        report->workflow_acceptance_coverage_ratio <= 1.0);
    HALA_CHECK_ARG(
        report->shared_foundation_reuse_ratio >= 0.0 &&
        report->shared_foundation_reuse_ratio <= 1.0);
    HALA_CHECK_ARG(
        report->integration_target_coverage_ratio >= 0.0 &&
        report->integration_target_coverage_ratio <= 1.0);
    for (i = 0u; i < report->failing_gate_count; ++i) {
        uint32_t j;
        HALA_CHECK_ARG(!hala_circuit_text_empty(report->failing_gate_ids[i]));
        for (j = i + 1u; j < report->failing_gate_count; ++j) {
            HALA_CHECK_ARG(strcmp(report->failing_gate_ids[i], report->failing_gate_ids[j]) != 0);
        }
    }
    for (i = 0u; i < report->diagnostic_count; ++i) {
        HALA_CHECK_ARG(!hala_circuit_text_empty(report->diagnostics[i].code));
        HALA_CHECK_ARG(!hala_circuit_text_empty(report->diagnostics[i].severity));
        HALA_CHECK_ARG(!hala_circuit_text_empty(report->diagnostics[i].message));
    }
    expected_ready = report->failure_count == 0u ? 1u : 0u;
    HALA_CHECK_ARG(report->ready == expected_ready);
    if (report->ready != 0u) {
        HALA_CHECK_ARG(report->object_semantic_coverage_ratio + 1.0e-12 >= 1.0);
        HALA_CHECK_ARG(report->workflow_service_coverage_ratio + 1.0e-12 >= 1.0);
        HALA_CHECK_ARG(report->workflow_acceptance_coverage_ratio + 1.0e-12 >= 1.0);
        HALA_CHECK_ARG(report->shared_foundation_reuse_ratio + 1.0e-12 >= 1.0);
        HALA_CHECK_ARG(report->integration_target_coverage_ratio + 1.0e-12 >= 1.0);
        HALA_CHECK_ARG(report->accepted_acceptance_case_count == report->acceptance_case_count);
        HALA_CHECK_ARG(report->min_builtin_numerical_score + 1.0e-12 >= 0.99);
        HALA_CHECK_ARG(report->min_builtin_performance_score + 1.0e-12 >= 0.6);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_foundation_freeze_gate_report_format_json(
    const hala_circuit_foundation_freeze_gate_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    uint32_t i;
    HALA_CHECK_PTR(report);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK(hala_circuit_foundation_freeze_gate_report_validate(report));
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "gate_id");
    hala_circuit_json_append_json_string(&writer, report->gate_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "topic");
    hala_circuit_json_append_json_string(&writer, report->topic);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "stage");
    hala_circuit_json_append_json_string(&writer, report->stage_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "version_tag");
    hala_circuit_json_append_json_string(&writer, report->version_tag);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "ready");
    hala_circuit_json_append_bool(&writer, report->ready != 0u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "metrics");
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 2u, "formal_object_count");
    hala_circuit_json_append_uint32(&writer, report->formal_object_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "object_semantic_count");
    hala_circuit_json_append_uint32(&writer, report->object_semantic_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "object_semantic_ready_count");
    hala_circuit_json_append_uint32(&writer, report->object_semantic_ready_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "object_semantic_coverage_ratio");
    hala_circuit_json_append_double(&writer, report->object_semantic_coverage_ratio);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "public_workflow_count");
    hala_circuit_json_append_uint32(&writer, report->public_workflow_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "public_sample_workflow_count");
    hala_circuit_json_append_uint32(&writer, report->public_sample_workflow_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "public_template_workflow_count");
    hala_circuit_json_append_uint32(&writer, report->public_template_workflow_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "workflow_service_coverage_ratio");
    hala_circuit_json_append_double(&writer, report->workflow_service_coverage_ratio);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "workflow_acceptance_coverage_ratio");
    hala_circuit_json_append_double(&writer, report->workflow_acceptance_coverage_ratio);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "acceptance_case_count");
    hala_circuit_json_append_uint32(&writer, report->acceptance_case_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "accepted_acceptance_case_count");
    hala_circuit_json_append_uint32(&writer, report->accepted_acceptance_case_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "min_builtin_numerical_score");
    hala_circuit_json_append_double(&writer, report->min_builtin_numerical_score);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "min_builtin_performance_score");
    hala_circuit_json_append_double(&writer, report->min_builtin_performance_score);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "integration_target_count");
    hala_circuit_json_append_uint32(&writer, report->integration_target_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "route_contract_count");
    hala_circuit_json_append_uint32(&writer, report->route_contract_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "integration_target_coverage_ratio");
    hala_circuit_json_append_double(&writer, report->integration_target_coverage_ratio);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "shared_reuse_point_count");
    hala_circuit_json_append_uint32(&writer, report->shared_reuse_point_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "shared_reuse_ready_count");
    hala_circuit_json_append_uint32(&writer, report->shared_reuse_ready_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "shared_foundation_reuse_ratio");
    hala_circuit_json_append_double(&writer, report->shared_foundation_reuse_ratio);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "public_capability_count");
    hala_circuit_json_append_uint32(&writer, report->public_capability_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "internal_validation_capability_count");
    hala_circuit_json_append_uint32(&writer, report->internal_validation_capability_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "external_bridge_count");
    hala_circuit_json_append_uint32(&writer, report->external_bridge_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "hardware_evaluation_lane_count");
    hala_circuit_json_append_uint32(&writer, report->hardware_evaluation_lane_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "asset_path_count");
    hala_circuit_json_append_uint32(&writer, report->asset_path_count);
    hala_circuit_json_append_text(&writer, "\n");
    hala_circuit_json_append_indent(&writer, 1u);
    hala_circuit_json_append_text(&writer, "},\n");
    hala_circuit_json_append_key(&writer, 1u, "failing_gate_ids");
    hala_circuit_json_write_text_list(
        &writer,
        report->failing_gate_ids,
        report->failing_gate_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "failure_count");
    hala_circuit_json_append_uint32(&writer, report->failure_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "diagnostics");
    hala_circuit_json_append_text(&writer, "[\n");
    for (i = 0u; i < report->diagnostic_count; ++i) {
        hala_circuit_json_write_basic_diagnostic(
            &writer,
            2u,
            report->diagnostics[i].code,
            report->diagnostics[i].severity,
            report->diagnostics[i].message);
        if (i + 1u < report->diagnostic_count) {
            hala_circuit_json_append_char(&writer, ',');
        }
        hala_circuit_json_append_char(&writer, '\n');
    }
    hala_circuit_json_append_indent(&writer, 1u);
    hala_circuit_json_append_text(&writer, "]\n");
    hala_circuit_json_append_text(&writer, "}\n");
    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_foundation_freeze_gate_report_write_json_file(
    const hala_circuit_foundation_freeze_gate_report_t* report,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(path);
    status = hala_circuit_foundation_freeze_gate_report_format_json(
        report,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_foundation_freeze_gate_report_format_json(
        report,
        json,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

static void hala_circuit_json_write_solver_condition_snapshot_diagnostics(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report,
    uint32_t indent_level) {
    uint32_t i;
    int functional_threshold_failed;
    int numerical_threshold_failed;
    int performance_threshold_failed;

    functional_threshold_failed =
        report->functional_score < bundle->acceptance.functional_threshold;
    numerical_threshold_failed =
        report->numerical_score < bundle->acceptance.numerical_threshold;
    performance_threshold_failed =
        report->performance_score < bundle->acceptance.performance_threshold;

    hala_circuit_json_append_text(writer, "[\n");
    hala_circuit_json_write_basic_diagnostic(
        writer,
        indent_level + 1u,
        "HALA_CIRCUIT_ACCEPTANCE_EVALUATED",
        "info",
        "foundation-frozen schematic acceptance evidence has been evaluated");

    for (i = 0u; i < report->failure_count; ++i) {
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_write_basic_diagnostic(
            writer,
            indent_level + 1u,
            "HALA_CIRCUIT_BUNDLE_VALIDATION_FAILURE",
            "error",
            report->messages[i]);
    }
    if (functional_threshold_failed) {
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_write_basic_diagnostic(
            writer,
            indent_level + 1u,
            "HALA_CIRCUIT_FUNCTIONAL_GATE_BELOW_THRESHOLD",
            "warning",
            "functional acceptance score fell below the frozen threshold");
    }
    if (numerical_threshold_failed) {
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_write_basic_diagnostic(
            writer,
            indent_level + 1u,
            "HALA_CIRCUIT_NUMERICAL_GATE_BELOW_THRESHOLD",
            "warning",
            "numerical acceptance score fell below the frozen threshold");
    }
    if (performance_threshold_failed) {
        hala_circuit_json_append_text(writer, ",\n");
        hala_circuit_json_write_basic_diagnostic(
            writer,
            indent_level + 1u,
            "HALA_CIRCUIT_PERFORMANCE_GATE_BELOW_THRESHOLD",
            "warning",
            "performance acceptance score fell below the frozen threshold");
    }
    hala_circuit_json_append_char(writer, '\n');
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, ']');
}

static void hala_circuit_json_write_schematic_object_asset(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    uint32_t indent_level) {
    uint32_t i;
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "object_id");
    hala_circuit_json_append_json_string(writer, bundle->schematic.object_id);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "display_name");
    hala_circuit_json_append_json_string(writer, bundle->schematic.display_name);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "schema_version");
    hala_circuit_json_append_json_string(writer, bundle->schematic.schema_version);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "stage_name");
    hala_circuit_json_append_json_string(writer, bundle->schematic.stage_name);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "source_format");
    hala_circuit_json_append_json_string(writer, bundle->schematic.source_format);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "workspace_entry");
    hala_circuit_json_append_json_string(writer, bundle->schematic.workspace_entry);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "project_entry");
    hala_circuit_json_append_json_string(writer, bundle->schematic.project_entry);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "solver_entry");
    hala_circuit_json_append_json_string(writer, bundle->schematic.solver_entry);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "components");
    if (bundle->schematic.component_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
    } else {
        hala_circuit_json_append_text(writer, "[\n");
        for (i = 0u; i < bundle->schematic.component_count; ++i) {
            const hala_circuit_component_record_t* component =
                &bundle->schematic.components[i];
            uint32_t terminal;
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_text(writer, "{\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "identifier");
            hala_circuit_json_append_json_string(writer, component->refdes);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "kind");
            hala_circuit_json_append_json_string(writer, component->kind);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "model");
            hala_circuit_json_append_json_string(writer, component->model_card);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "nodes");
            if (component->terminal_count == 0u) {
                hala_circuit_json_append_text(writer, "[]");
            } else {
                hala_circuit_json_append_text(writer, "[\n");
                for (terminal = 0u; terminal < component->terminal_count; ++terminal) {
                    hala_circuit_json_append_indent(writer, indent_level + 4u);
                    hala_circuit_json_append_json_string(
                        writer,
                        component->net_names[terminal]);
                    if (terminal + 1u < component->terminal_count) {
                        hala_circuit_json_append_char(writer, ',');
                    }
                    hala_circuit_json_append_char(writer, '\n');
                }
                hala_circuit_json_append_indent(writer, indent_level + 3u);
                hala_circuit_json_append_char(writer, ']');
            }
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "parameters");
            hala_circuit_json_write_component_parameters(
                writer,
                component,
                indent_level + 3u);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "notes");
            hala_circuit_json_append_text(writer, "[]\n");
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_char(writer, '}');
            if (i + 1u < bundle->schematic.component_count) {
                hala_circuit_json_append_char(writer, ',');
            }
            hala_circuit_json_append_char(writer, '\n');
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_char(writer, ']');
    }
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "nets");
    if (bundle->schematic.net_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
    } else {
        hala_circuit_json_append_text(writer, "[\n");
        for (i = 0u; i < bundle->schematic.net_count; ++i) {
            const hala_circuit_net_record_t* net = &bundle->schematic.nets[i];
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_text(writer, "{\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "name");
            hala_circuit_json_append_json_string(writer, net->name);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "kind");
            hala_circuit_json_append_json_string(writer, net->kind);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "boundary_role");
            hala_circuit_json_append_json_string(writer, net->boundary_role);
            hala_circuit_json_append_char(writer, '\n');
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_char(writer, '}');
            if (i + 1u < bundle->schematic.net_count) {
                hala_circuit_json_append_char(writer, ',');
            }
            hala_circuit_json_append_char(writer, '\n');
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_char(writer, ']');
    }
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "boundary_ports");
    if (bundle->schematic.boundary_port_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
    } else {
        hala_circuit_json_append_text(writer, "[\n");
        for (i = 0u; i < bundle->schematic.boundary_port_count; ++i) {
            const hala_circuit_boundary_port_t* port =
                &bundle->schematic.boundary_ports[i];
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_text(writer, "{\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "name");
            hala_circuit_json_append_json_string(writer, port->name);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "net_name");
            hala_circuit_json_append_json_string(writer, port->net_name);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "role");
            hala_circuit_json_append_json_string(writer, port->role);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "direction");
            hala_circuit_json_append_json_string(
                writer,
                hala_circuit_port_direction_name(port->direction));
            hala_circuit_json_append_char(writer, '\n');
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_char(writer, '}');
            if (i + 1u < bundle->schematic.boundary_port_count) {
                hala_circuit_json_append_char(writer, ',');
            }
            hala_circuit_json_append_char(writer, '\n');
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_char(writer, ']');
    }
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "diagnostics");
    hala_circuit_json_append_text(writer, "[]\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

static hala_status_t hala_circuit_json_write_topology_table_asset(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    uint32_t indent_level) {
    uint32_t i;
    hala_status_t status;
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "schema_version");
    hala_circuit_json_append_json_string(writer, bundle->topology.schema_version);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "node_names");
    if (bundle->topology.node_names == NULL || bundle->topology.node_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
    } else {
        hala_circuit_json_write_text_list(
            writer,
            bundle->topology.node_names,
            bundle->topology.node_count,
            indent_level + 1u);
    }
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "branches");
    if (bundle->topology.branch_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
    } else {
        hala_circuit_json_append_text(writer, "[\n");
        for (i = 0u; i < bundle->topology.branch_count; ++i) {
            const hala_circuit_topology_branch_t* branch =
                &bundle->topology.branches[i];
            const char* source_name =
                branch->source_node_index < bundle->topology.node_count
                    ? bundle->topology.node_names[branch->source_node_index]
                    : "";
            const char* target_name =
                branch->target_node_index < bundle->topology.node_count
                    ? bundle->topology.node_names[branch->target_node_index]
                    : "";
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_text(writer, "{\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "branch_id");
            hala_circuit_json_append_json_string(writer, branch->branch_id);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "component_id");
            hala_circuit_json_append_json_string(writer, branch->component_ref);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "source_node");
            hala_circuit_json_append_json_string(writer, source_name);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "target_node");
            hala_circuit_json_append_json_string(writer, target_name);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "nominal_weight");
            hala_circuit_json_append_double(writer, branch->nominal_weight);
            hala_circuit_json_append_char(writer, '\n');
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_char(writer, '}');
            if (i + 1u < bundle->topology.branch_count) {
                hala_circuit_json_append_char(writer, ',');
            }
            hala_circuit_json_append_char(writer, '\n');
        }
        hala_circuit_json_append_indent(writer, indent_level + 1u);
        hala_circuit_json_append_char(writer, ']');
    }
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "adjacency");
    status = hala_circuit_json_write_topology_adjacency_matrix(
        writer,
        &bundle->topology,
        indent_level + 1u);
    if (status != HALA_OK) {
        return status;
    }
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "incidence");
    hala_circuit_json_write_topology_incidence_matrix(
        writer,
        &bundle->topology,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "connected_group_count");
    hala_circuit_json_append_uint32(writer, bundle->topology.connected_group_count);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "diagnostics");
    hala_circuit_json_append_text(writer, "[]\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
    return HALA_OK;
}

static void hala_circuit_json_write_layout_record_asset(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    uint32_t indent_level) {
    uint32_t i;
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "layout_id");
    hala_circuit_json_append_json_string(writer, bundle->layout.layout_id);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "schema_version");
    hala_circuit_json_append_json_string(writer, bundle->layout.schema_version);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "sheet_name");
    hala_circuit_json_append_json_string(writer, bundle->layout.sheet_name);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "sheet_size_mm");
    hala_circuit_json_append_text(writer, "[");
    hala_circuit_json_append_double(writer, bundle->layout.sheet_width_mm);
    hala_circuit_json_append_text(writer, ", ");
    hala_circuit_json_append_double(writer, bundle->layout.sheet_height_mm);
    hala_circuit_json_append_text(writer, "],\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "grid_mm");
    hala_circuit_json_append_text(writer, "[");
    hala_circuit_json_append_double(writer, bundle->layout.grid_x_mm);
    hala_circuit_json_append_text(writer, ", ");
    hala_circuit_json_append_double(writer, bundle->layout.grid_y_mm);
    hala_circuit_json_append_text(writer, "],\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "placements");
    if (bundle->layout.placement_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
    } else {
        for (i = 0u; i < bundle->layout.placement_count; ++i) {
            const hala_circuit_layout_placement_t* placement =
                &bundle->layout.placements[i];
            if (i == 0u) {
                hala_circuit_json_append_text(writer, "[\n");
            }
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_text(writer, "{\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "refdes");
            hala_circuit_json_append_json_string(writer, placement->refdes);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "symbol_name");
            hala_circuit_json_append_json_string(writer, placement->symbol_name);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "x_mm");
            hala_circuit_json_append_double(writer, placement->x_mm);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "y_mm");
            hala_circuit_json_append_double(writer, placement->y_mm);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "rotation_deg");
            hala_circuit_json_append_double(writer, placement->rotation_deg);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "mirrored");
            hala_circuit_json_append_bool(writer, placement->mirrored != 0u);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "sheet_name");
            hala_circuit_json_append_json_string(writer, placement->sheet_name);
            hala_circuit_json_append_char(writer, '\n');
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_char(writer, '}');
            if (i + 1u < bundle->layout.placement_count) {
                hala_circuit_json_append_char(writer, ',');
            } else {
                hala_circuit_json_append_char(writer, '\n');
                hala_circuit_json_append_indent(writer, indent_level + 1u);
                hala_circuit_json_append_char(writer, ']');
            }
            hala_circuit_json_append_char(writer, '\n');
        }
    }
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "wires");
    if (bundle->layout.wire_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
    } else {
        for (i = 0u; i < bundle->layout.wire_count; ++i) {
            const hala_circuit_layout_wire_t* wire = &bundle->layout.wires[i];
            if (i == 0u) {
                hala_circuit_json_append_text(writer, "[\n");
            }
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_text(writer, "{\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "net_name");
            hala_circuit_json_append_json_string(writer, wire->net_name);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "x0_mm");
            hala_circuit_json_append_double(writer, wire->x0_mm);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "y0_mm");
            hala_circuit_json_append_double(writer, wire->y0_mm);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "x1_mm");
            hala_circuit_json_append_double(writer, wire->x1_mm);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "y1_mm");
            hala_circuit_json_append_double(writer, wire->y1_mm);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "sheet_name");
            hala_circuit_json_append_json_string(writer, wire->sheet_name);
            hala_circuit_json_append_char(writer, '\n');
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_char(writer, '}');
            if (i + 1u < bundle->layout.wire_count) {
                hala_circuit_json_append_char(writer, ',');
            } else {
                hala_circuit_json_append_char(writer, '\n');
                hala_circuit_json_append_indent(writer, indent_level + 1u);
                hala_circuit_json_append_char(writer, ']');
            }
            hala_circuit_json_append_char(writer, '\n');
        }
    }
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "annotations");
    if (bundle->layout.annotation_count == 0u) {
        hala_circuit_json_append_text(writer, "[]");
    } else {
        for (i = 0u; i < bundle->layout.annotation_count; ++i) {
            const hala_circuit_layout_annotation_t* annotation =
                &bundle->layout.annotations[i];
            if (i == 0u) {
                hala_circuit_json_append_text(writer, "[\n");
            }
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_text(writer, "{\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "label");
            hala_circuit_json_append_json_string(writer, annotation->label);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "x_mm");
            hala_circuit_json_append_double(writer, annotation->x_mm);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "y_mm");
            hala_circuit_json_append_double(writer, annotation->y_mm);
            hala_circuit_json_append_text(writer, ",\n");
            hala_circuit_json_append_key(writer, indent_level + 3u, "sheet_name");
            hala_circuit_json_append_json_string(writer, annotation->sheet_name);
            hala_circuit_json_append_char(writer, '\n');
            hala_circuit_json_append_indent(writer, indent_level + 2u);
            hala_circuit_json_append_char(writer, '}');
            if (i + 1u < bundle->layout.annotation_count) {
                hala_circuit_json_append_char(writer, ',');
            } else {
                hala_circuit_json_append_char(writer, '\n');
                hala_circuit_json_append_indent(writer, indent_level + 1u);
                hala_circuit_json_append_char(writer, ']');
            }
            hala_circuit_json_append_char(writer, '\n');
        }
    }
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "diagnostics");
    hala_circuit_json_append_text(writer, "[]\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

static void hala_circuit_json_write_explanation_card_asset(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    uint32_t indent_level) {
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "card_id");
    hala_circuit_json_append_json_string(writer, bundle->explanation.card_id);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "schema_version");
    hala_circuit_json_append_json_string(writer, bundle->explanation.schema_version);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "title");
    hala_circuit_json_append_json_string(writer, bundle->explanation.title);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "summary");
    hala_circuit_json_append_json_string(writer, bundle->explanation.summary);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "public_promises");
    hala_circuit_json_write_text_list(
        writer,
        bundle->explanation.public_promises,
        bundle->explanation.public_promise_count,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "internal_only");
    hala_circuit_json_write_text_list(
        writer,
        bundle->explanation.internal_only,
        bundle->explanation.internal_only_count,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "notes");
    hala_circuit_json_write_long_text_list(
        writer,
        bundle->explanation.notes,
        bundle->explanation.note_count,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "migration_reference");
    hala_circuit_json_append_json_string(writer, bundle->explanation.migration_reference);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "benchmark_references");
    hala_circuit_json_write_bundle_benchmark_references(
        writer,
        bundle,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "external_bridge_provider");
    hala_circuit_json_append_json_string(
        writer,
        bundle->explanation.external_bridge_provider);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "replacement_phase");
    hala_circuit_json_append_json_string(writer, bundle->explanation.replacement_phase);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "exit_condition");
    hala_circuit_json_append_json_string(writer, bundle->explanation.exit_condition);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "diagnostics");
    hala_circuit_json_append_text(writer, "[]\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

static void hala_circuit_json_write_acceptance_gate_asset(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report,
    uint32_t indent_level) {
    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "functional_threshold");
    hala_circuit_json_append_double(writer, bundle->acceptance.functional_threshold);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "numerical_threshold");
    hala_circuit_json_append_double(writer, bundle->acceptance.numerical_threshold);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "performance_threshold");
    hala_circuit_json_append_double(writer, bundle->acceptance.performance_threshold);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "functional_score");
    hala_circuit_json_append_double(writer, report->functional_score);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "numerical_score");
    hala_circuit_json_append_double(writer, report->numerical_score);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "performance_score");
    hala_circuit_json_append_double(writer, report->performance_score);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "accepted");
    hala_circuit_json_append_bool(writer, report->accepted != 0u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "diagnostics");
    hala_circuit_json_append_text(writer, "[]\n");
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

static void hala_circuit_json_write_solver_condition_snapshot_asset(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report,
    uint32_t indent_level) {
    char snapshot_id[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    snprintf(
        snapshot_id,
        sizeof(snapshot_id),
        "%s_solver_condition_snapshot",
        bundle->schematic.object_id);
    snapshot_id[sizeof(snapshot_id) - 1u] = '\0';

    hala_circuit_json_append_text(writer, "{\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "snapshot_id");
    hala_circuit_json_append_json_string(writer, snapshot_id);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "schema_version");
    hala_circuit_json_append_json_string(writer, bundle->schematic.schema_version);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "stage_name");
    hala_circuit_json_append_json_string(writer, bundle->schematic.stage_name);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "source_schematic_object");
    hala_circuit_json_append_json_string(writer, bundle->schematic.object_id);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "workspace_entry");
    hala_circuit_json_append_json_string(writer, bundle->workspace_entry);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "scheduler_entry");
    hala_circuit_json_append_json_string(writer, bundle->scheduler_entry);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "project_entry");
    hala_circuit_json_append_json_string(writer, bundle->project_entry);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "topology_asset");
    hala_circuit_json_append_json_string(
        writer,
        "netlist_solver_cache_package/connection_topology_table");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "layout_asset");
    hala_circuit_json_append_json_string(
        writer,
        "circuit_result_object_package/layout_record");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "explanation_asset");
    hala_circuit_json_append_json_string(
        writer,
        "circuit_result_object_package/explanation_card");
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "component_count");
    hala_circuit_json_append_uint32(writer, bundle->schematic.component_count);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "net_count");
    hala_circuit_json_append_uint32(writer, bundle->schematic.net_count);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "boundary_port_count");
    hala_circuit_json_append_uint32(writer, bundle->schematic.boundary_port_count);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "connected_group_count");
    hala_circuit_json_append_uint32(writer, bundle->topology.connected_group_count);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "solver_ready");
    hala_circuit_json_append_bool(
        writer,
        report->accepted != 0u && bundle->topology.connected_group_count <= 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "summary");
    hala_circuit_json_append_json_string(writer, bundle->explanation.summary);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "benchmark_references");
    hala_circuit_json_write_bundle_benchmark_references(
        writer,
        bundle,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "external_bridge_provider");
    hala_circuit_json_append_json_string(
        writer,
        bundle->explanation.external_bridge_provider);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "replacement_phase");
    hala_circuit_json_append_json_string(writer, bundle->explanation.replacement_phase);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "exit_condition");
    hala_circuit_json_append_json_string(writer, bundle->explanation.exit_condition);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "acceptance");
    hala_circuit_json_write_acceptance_gate_asset(
        writer,
        bundle,
        report,
        indent_level + 1u);
    hala_circuit_json_append_text(writer, ",\n");
    hala_circuit_json_append_key(writer, indent_level + 1u, "diagnostics");
    hala_circuit_json_write_solver_condition_snapshot_diagnostics(
        writer,
        bundle,
        report,
        indent_level + 1u);
    hala_circuit_json_append_char(writer, '\n');
    hala_circuit_json_append_indent(writer, indent_level);
    hala_circuit_json_append_char(writer, '}');
}

static hala_status_t hala_circuit_emit_schematic_object_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report) {
    (void)report;
    HALA_CHECK_PTR(writer);
    HALA_CHECK_PTR(bundle);
    hala_circuit_json_write_schematic_object_asset(writer, bundle, 0u);
    hala_circuit_json_append_char(writer, '\n');
    return HALA_OK;
}

static hala_status_t hala_circuit_emit_topology_table_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report) {
    hala_status_t status;
    (void)report;
    HALA_CHECK_PTR(writer);
    HALA_CHECK_PTR(bundle);
    status = hala_circuit_json_write_topology_table_asset(writer, bundle, 0u);
    if (status != HALA_OK) {
        return status;
    }
    hala_circuit_json_append_char(writer, '\n');
    return HALA_OK;
}

static hala_status_t hala_circuit_emit_layout_record_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report) {
    (void)report;
    HALA_CHECK_PTR(writer);
    HALA_CHECK_PTR(bundle);
    hala_circuit_json_write_layout_record_asset(writer, bundle, 0u);
    hala_circuit_json_append_char(writer, '\n');
    return HALA_OK;
}

static hala_status_t hala_circuit_emit_explanation_card_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report) {
    (void)report;
    HALA_CHECK_PTR(writer);
    HALA_CHECK_PTR(bundle);
    hala_circuit_json_write_explanation_card_asset(writer, bundle, 0u);
    hala_circuit_json_append_char(writer, '\n');
    return HALA_OK;
}

static hala_status_t hala_circuit_emit_solver_condition_snapshot_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report) {
    HALA_CHECK_PTR(writer);
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(report);
    hala_circuit_json_write_solver_condition_snapshot_asset(writer, bundle, report, 0u);
    hala_circuit_json_append_char(writer, '\n');
    return HALA_OK;
}

static hala_status_t hala_circuit_emit_workspace_entry_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report) {
    hala_status_t status;
    hala_circuit_workspace_entry_t entry;
    char* entry_json = NULL;
    size_t entry_json_size = 0u;
    (void)report;
    HALA_CHECK_PTR(writer);
    HALA_CHECK_PTR(bundle);

    memset(&entry, 0, sizeof(entry));
    status = hala_circuit_workspace_entry_build(&entry, bundle);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_circuit_workspace_entry_validate(&entry, bundle);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_circuit_workspace_entry_format_json(
        &entry,
        NULL,
        0u,
        &entry_json_size);
    if (status != HALA_OK) {
        return status;
    }
    entry_json = (char*)hala_calloc(entry_json_size, sizeof(*entry_json));
    HALA_CHECK_ALLOC(entry_json);
    status = hala_circuit_workspace_entry_format_json(
        &entry,
        entry_json,
        entry_json_size,
        &entry_json_size);
    if (status == HALA_OK) {
        hala_circuit_json_append_indented_block(writer, entry_json, 0u);
    }
    hala_free(entry_json);
    return status;
}

static hala_status_t hala_circuit_emit_bundle_asset_json(
    hala_circuit_json_writer_t* writer,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report) {
    hala_status_t status;
    char* bundle_json = NULL;
    size_t bundle_json_size = 0u;
    (void)report;
    HALA_CHECK_PTR(writer);
    HALA_CHECK_PTR(bundle);

    status = hala_circuit_bundle_format_json(bundle, NULL, 0u, &bundle_json_size);
    if (status != HALA_OK) {
        return status;
    }
    bundle_json = (char*)hala_calloc(bundle_json_size, sizeof(*bundle_json));
    HALA_CHECK_ALLOC(bundle_json);
    status = hala_circuit_bundle_format_json(
        bundle,
        bundle_json,
        bundle_json_size,
        &bundle_json_size);
    if (status == HALA_OK) {
        hala_circuit_json_append_indented_block(writer, bundle_json, 0u);
    }
    hala_free(bundle_json);
    return status;
}

static hala_status_t hala_circuit_format_bundle_asset_document_json(
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report,
    hala_circuit_bundle_asset_emit_fn emit_asset,
    char** out_json,
    size_t* out_size) {
    hala_status_t status;
    hala_circuit_json_writer_t writer;
    char* json = NULL;
    size_t json_size = 0u;

    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(emit_asset);
    HALA_CHECK_PTR(out_json);
    HALA_CHECK_PTR(out_size);
    *out_json = NULL;
    *out_size = 0u;

    hala_circuit_json_writer_init(&writer, NULL, 0u);
    status = emit_asset(&writer, bundle, report);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_circuit_json_finalize(&writer, &json_size);
    if (status != HALA_OK) {
        return status;
    }

    json = (char*)hala_calloc(json_size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    hala_circuit_json_writer_init(&writer, json, json_size);
    status = emit_asset(&writer, bundle, report);
    if (status != HALA_OK) {
        hala_free(json);
        return status;
    }
    status = hala_circuit_json_finalize(&writer, &json_size);
    if (status != HALA_OK) {
        hala_free(json);
        return status;
    }

    *out_json = json;
    *out_size = json_size;
    return HALA_OK;
}

static hala_status_t hala_circuit_write_bundle_asset_document(
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_acceptance_report_t* report,
    const char* root_path,
    const char* asset_path,
    hala_circuit_bundle_asset_emit_fn emit_asset) {
    hala_status_t status;
    char resolved_path[HALA_CIRCUIT_SCHEMATIC_PATH_MAX];
    char resolved_directory[HALA_CIRCUIT_SCHEMATIC_PATH_MAX];
    char* json = NULL;
    size_t json_size = 0u;

    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(root_path);
    HALA_CHECK_PTR(asset_path);
    HALA_CHECK_PTR(emit_asset);
    HALA_CHECK_ARG(root_path[0] != '\0');
    HALA_CHECK_ARG(asset_path[0] != '\0');

    status = hala_circuit_format_bundle_asset_document_json(
        bundle,
        report,
        emit_asset,
        &json,
        &json_size);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_circuit_join_path(
        resolved_path,
        sizeof(resolved_path),
        root_path,
        asset_path);
    if (status != HALA_OK) {
        goto cleanup;
    }
    hala_circuit_copy_text(
        resolved_directory,
        sizeof(resolved_directory),
        resolved_path);
    if (!hala_circuit_trim_path_to_parent(resolved_directory)) {
        status = (hala_status_t)HALA_ERR_STATE;
        goto cleanup;
    }
    status = hala_circuit_ensure_directory_tree(resolved_directory);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_json_write_file_bytes(
        resolved_path,
        json,
        json_size > 0u ? json_size - 1u : 0u);

cleanup:
    hala_free(json);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_bundle_format_json(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    hala_circuit_acceptance_report_t report;
    uint32_t i;
    hala_status_t status;
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK_ARG(bundle->schematic.abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    if (bundle->topology.node_count > 0u || bundle->topology.branch_count > 0u) {
        HALA_CHECK_ARG(bundle->topology.abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    }
    if (bundle->layout.placement_count > 0u ||
        bundle->layout.wire_count > 0u ||
        bundle->layout.annotation_count > 0u) {
        HALA_CHECK_ARG(bundle->layout.abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    }
    HALA_CHECK_ARG(bundle->explanation.abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    memset(&report, 0, sizeof(report));
    if (hala_circuit_bundle_validate(bundle, &report) != HALA_OK) {
        memset(&report, 0, sizeof(report));
    }
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);

    hala_circuit_json_append_text(&writer, "{\n");

    hala_circuit_json_append_key(&writer, 1u, "schematic");
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 2u, "object_id");
    hala_circuit_json_append_json_string(&writer, bundle->schematic.object_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "display_name");
    hala_circuit_json_append_json_string(&writer, bundle->schematic.display_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "schema_version");
    hala_circuit_json_append_json_string(&writer, bundle->schematic.schema_version);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "stage_name");
    hala_circuit_json_append_json_string(&writer, bundle->schematic.stage_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "source_format");
    hala_circuit_json_append_json_string(&writer, bundle->schematic.source_format);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "workspace_entry");
    hala_circuit_json_append_json_string(&writer, bundle->schematic.workspace_entry);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "project_entry");
    hala_circuit_json_append_json_string(&writer, bundle->schematic.project_entry);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "solver_entry");
    hala_circuit_json_append_json_string(&writer, bundle->schematic.solver_entry);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "components");
    if (bundle->schematic.component_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < bundle->schematic.component_count; ++i) {
            const hala_circuit_component_record_t* component = &bundle->schematic.components[i];
            uint32_t terminal;
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 4u, "identifier");
            hala_circuit_json_append_json_string(&writer, component->refdes);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "kind");
            hala_circuit_json_append_json_string(&writer, component->kind);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "model");
            hala_circuit_json_append_json_string(&writer, component->model_card);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "nodes");
            if (component->terminal_count == 0u) {
                hala_circuit_json_append_text(&writer, "[]");
            } else {
                hala_circuit_json_append_text(&writer, "[\n");
                for (terminal = 0u; terminal < component->terminal_count; ++terminal) {
                    hala_circuit_json_append_indent(&writer, 5u);
                    hala_circuit_json_append_json_string(&writer, component->net_names[terminal]);
                    if (terminal + 1u < component->terminal_count) {
                        hala_circuit_json_append_char(&writer, ',');
                    }
                    hala_circuit_json_append_char(&writer, '\n');
                }
                hala_circuit_json_append_indent(&writer, 4u);
                hala_circuit_json_append_char(&writer, ']');
            }
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "parameters");
            hala_circuit_json_write_component_parameters(&writer, component, 4u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "notes");
            hala_circuit_json_append_text(&writer, "[]\n");
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < bundle->schematic.component_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 2u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "nets");
    if (bundle->schematic.net_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < bundle->schematic.net_count; ++i) {
            const hala_circuit_net_record_t* net = &bundle->schematic.nets[i];
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 4u, "name");
            hala_circuit_json_append_json_string(&writer, net->name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "kind");
            hala_circuit_json_append_json_string(&writer, net->kind);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "boundary_role");
            hala_circuit_json_append_json_string(&writer, net->boundary_role);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < bundle->schematic.net_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 2u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "boundary_ports");
    if (bundle->schematic.boundary_port_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < bundle->schematic.boundary_port_count; ++i) {
            const hala_circuit_boundary_port_t* port = &bundle->schematic.boundary_ports[i];
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 4u, "name");
            hala_circuit_json_append_json_string(&writer, port->name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "net_name");
            hala_circuit_json_append_json_string(&writer, port->net_name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "role");
            hala_circuit_json_append_json_string(&writer, port->role);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "direction");
            hala_circuit_json_append_json_string(
                &writer,
                hala_circuit_port_direction_name(port->direction));
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < bundle->schematic.boundary_port_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 2u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "diagnostics");
    hala_circuit_json_append_text(&writer, "[]\n");
    hala_circuit_json_append_indent(&writer, 1u);
    hala_circuit_json_append_text(&writer, "},\n");

    hala_circuit_json_append_key(&writer, 1u, "topology");
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 2u, "schema_version");
    hala_circuit_json_append_json_string(&writer, bundle->topology.schema_version);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "node_names");
    if (bundle->topology.node_names == NULL || bundle->topology.node_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_write_text_list(
            &writer,
            bundle->topology.node_names,
            bundle->topology.node_count,
            2u);
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "branches");
    if (bundle->topology.branch_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < bundle->topology.branch_count; ++i) {
            const hala_circuit_topology_branch_t* branch = &bundle->topology.branches[i];
            const char* source_name = branch->source_node_index < bundle->topology.node_count
                ? bundle->topology.node_names[branch->source_node_index]
                : "";
            const char* target_name = branch->target_node_index < bundle->topology.node_count
                ? bundle->topology.node_names[branch->target_node_index]
                : "";
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 4u, "branch_id");
            hala_circuit_json_append_json_string(&writer, branch->branch_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "component_id");
            hala_circuit_json_append_json_string(&writer, branch->component_ref);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "source_node");
            hala_circuit_json_append_json_string(&writer, source_name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "target_node");
            hala_circuit_json_append_json_string(&writer, target_name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "nominal_weight");
            hala_circuit_json_append_double(&writer, branch->nominal_weight);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < bundle->topology.branch_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 2u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "adjacency");
    status = hala_circuit_json_write_topology_adjacency_matrix(&writer, &bundle->topology, 2u);
    if (status != HALA_OK) {
        return status;
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "incidence");
    hala_circuit_json_write_topology_incidence_matrix(&writer, &bundle->topology, 2u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "connected_group_count");
    hala_circuit_json_append_uint32(&writer, bundle->topology.connected_group_count);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "diagnostics");
    hala_circuit_json_append_text(&writer, "[]\n");
    hala_circuit_json_append_indent(&writer, 1u);
    hala_circuit_json_append_text(&writer, "},\n");

    hala_circuit_json_append_key(&writer, 1u, "layout");
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 2u, "layout_id");
    hala_circuit_json_append_json_string(&writer, bundle->layout.layout_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "schema_version");
    hala_circuit_json_append_json_string(&writer, bundle->layout.schema_version);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "sheet_name");
    hala_circuit_json_append_json_string(&writer, bundle->layout.sheet_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "sheet_size_mm");
    hala_circuit_json_append_text(&writer, "[");
    hala_circuit_json_append_double(&writer, bundle->layout.sheet_width_mm);
    hala_circuit_json_append_text(&writer, ", ");
    hala_circuit_json_append_double(&writer, bundle->layout.sheet_height_mm);
    hala_circuit_json_append_text(&writer, "],\n");
    hala_circuit_json_append_key(&writer, 2u, "grid_mm");
    hala_circuit_json_append_text(&writer, "[");
    hala_circuit_json_append_double(&writer, bundle->layout.grid_x_mm);
    hala_circuit_json_append_text(&writer, ", ");
    hala_circuit_json_append_double(&writer, bundle->layout.grid_y_mm);
    hala_circuit_json_append_text(&writer, "],\n");
    hala_circuit_json_append_key(&writer, 2u, "placements");
    if (bundle->layout.placement_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        for (i = 0u; i < bundle->layout.placement_count; ++i) {
            const hala_circuit_layout_placement_t* placement = &bundle->layout.placements[i];
            if (i == 0u) {
                hala_circuit_json_append_text(&writer, "[\n");
            }
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 4u, "refdes");
            hala_circuit_json_append_json_string(&writer, placement->refdes);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "symbol_name");
            hala_circuit_json_append_json_string(&writer, placement->symbol_name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "x_mm");
            hala_circuit_json_append_double(&writer, placement->x_mm);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "y_mm");
            hala_circuit_json_append_double(&writer, placement->y_mm);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "rotation_deg");
            hala_circuit_json_append_double(&writer, placement->rotation_deg);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "mirrored");
            hala_circuit_json_append_bool(&writer, placement->mirrored != 0u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "sheet_name");
            hala_circuit_json_append_json_string(&writer, placement->sheet_name);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < bundle->layout.placement_count) {
                hala_circuit_json_append_char(&writer, ',');
            } else {
                hala_circuit_json_append_char(&writer, '\n');
                hala_circuit_json_append_indent(&writer, 2u);
                hala_circuit_json_append_char(&writer, ']');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "wires");
    if (bundle->layout.wire_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        for (i = 0u; i < bundle->layout.wire_count; ++i) {
            const hala_circuit_layout_wire_t* wire = &bundle->layout.wires[i];
            if (i == 0u) {
                hala_circuit_json_append_text(&writer, "[\n");
            }
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 4u, "net_name");
            hala_circuit_json_append_json_string(&writer, wire->net_name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "x0_mm");
            hala_circuit_json_append_double(&writer, wire->x0_mm);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "y0_mm");
            hala_circuit_json_append_double(&writer, wire->y0_mm);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "x1_mm");
            hala_circuit_json_append_double(&writer, wire->x1_mm);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "y1_mm");
            hala_circuit_json_append_double(&writer, wire->y1_mm);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "sheet_name");
            hala_circuit_json_append_json_string(&writer, wire->sheet_name);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < bundle->layout.wire_count) {
                hala_circuit_json_append_char(&writer, ',');
            } else {
                hala_circuit_json_append_char(&writer, '\n');
                hala_circuit_json_append_indent(&writer, 2u);
                hala_circuit_json_append_char(&writer, ']');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "annotations");
    if (bundle->layout.annotation_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        for (i = 0u; i < bundle->layout.annotation_count; ++i) {
            const hala_circuit_layout_annotation_t* annotation = &bundle->layout.annotations[i];
            if (i == 0u) {
                hala_circuit_json_append_text(&writer, "[\n");
            }
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 4u, "label");
            hala_circuit_json_append_json_string(&writer, annotation->label);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "x_mm");
            hala_circuit_json_append_double(&writer, annotation->x_mm);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "y_mm");
            hala_circuit_json_append_double(&writer, annotation->y_mm);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 4u, "sheet_name");
            hala_circuit_json_append_json_string(&writer, annotation->sheet_name);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 3u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < bundle->layout.annotation_count) {
                hala_circuit_json_append_char(&writer, ',');
            } else {
                hala_circuit_json_append_char(&writer, '\n');
                hala_circuit_json_append_indent(&writer, 2u);
                hala_circuit_json_append_char(&writer, ']');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "diagnostics");
    hala_circuit_json_append_text(&writer, "[]\n");
    hala_circuit_json_append_indent(&writer, 1u);
    hala_circuit_json_append_text(&writer, "},\n");

    hala_circuit_json_append_key(&writer, 1u, "explanation");
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 2u, "card_id");
    hala_circuit_json_append_json_string(&writer, bundle->explanation.card_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "schema_version");
    hala_circuit_json_append_json_string(&writer, bundle->explanation.schema_version);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "title");
    hala_circuit_json_append_json_string(&writer, bundle->explanation.title);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "summary");
    hala_circuit_json_append_json_string(&writer, bundle->explanation.summary);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "public_promises");
    hala_circuit_json_write_text_list(
        &writer,
        bundle->explanation.public_promises,
        bundle->explanation.public_promise_count,
        2u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "internal_only");
    hala_circuit_json_write_text_list(
        &writer,
        bundle->explanation.internal_only,
        bundle->explanation.internal_only_count,
        2u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "notes");
    hala_circuit_json_write_long_text_list(
        &writer,
        bundle->explanation.notes,
        bundle->explanation.note_count,
        2u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "migration_reference");
    hala_circuit_json_append_json_string(&writer, bundle->explanation.migration_reference);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "benchmark_references");
    if (hala_circuit_text_empty(bundle->explanation.benchmark_reference_a) &&
        hala_circuit_text_empty(bundle->explanation.benchmark_reference_b)) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        uint32_t benchmark_count = 0u;
        const char* benchmarks[2];
        if (!hala_circuit_text_empty(bundle->explanation.benchmark_reference_a)) {
            benchmarks[benchmark_count++] = bundle->explanation.benchmark_reference_a;
        }
        if (!hala_circuit_text_empty(bundle->explanation.benchmark_reference_b)) {
            benchmarks[benchmark_count++] = bundle->explanation.benchmark_reference_b;
        }
        hala_circuit_json_write_const_text_list(&writer, benchmarks, benchmark_count, 2u);
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "external_bridge_provider");
    hala_circuit_json_append_json_string(&writer, bundle->explanation.external_bridge_provider);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "replacement_phase");
    hala_circuit_json_append_json_string(&writer, bundle->explanation.replacement_phase);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "exit_condition");
    hala_circuit_json_append_json_string(&writer, bundle->explanation.exit_condition);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "diagnostics");
    hala_circuit_json_append_text(&writer, "[]\n");
    hala_circuit_json_append_indent(&writer, 1u);
    hala_circuit_json_append_text(&writer, "},\n");

    hala_circuit_json_append_key(&writer, 1u, "acceptance");
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 2u, "functional_threshold");
    hala_circuit_json_append_double(&writer, bundle->acceptance.functional_threshold);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "numerical_threshold");
    hala_circuit_json_append_double(&writer, bundle->acceptance.numerical_threshold);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "performance_threshold");
    hala_circuit_json_append_double(&writer, bundle->acceptance.performance_threshold);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "functional_score");
    hala_circuit_json_append_double(&writer, report.functional_score);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "numerical_score");
    hala_circuit_json_append_double(&writer, report.numerical_score);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "performance_score");
    hala_circuit_json_append_double(&writer, report.performance_score);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "accepted");
    hala_circuit_json_append_bool(&writer, report.accepted != 0u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "diagnostics");
    hala_circuit_json_append_text(&writer, "[]\n");
    hala_circuit_json_append_indent(&writer, 1u);
    hala_circuit_json_append_text(&writer, "},\n");

    hala_circuit_json_append_key(&writer, 1u, "result_object_package");
    hala_circuit_json_append_json_string(&writer, bundle->result_object_package);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "netlist_cache_package");
    hala_circuit_json_append_json_string(&writer, bundle->netlist_cache_package);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "regression_sample_package");
    hala_circuit_json_append_json_string(&writer, bundle->regression_sample_package);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "workspace_entry");
    hala_circuit_json_append_json_string(&writer, bundle->workspace_entry);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "scheduler_entry");
    hala_circuit_json_append_json_string(&writer, bundle->scheduler_entry);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "project_entry");
    hala_circuit_json_append_json_string(&writer, bundle->project_entry);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "diagnostics");
    hala_circuit_json_append_text(&writer, "[]\n");
    hala_circuit_json_append_text(&writer, "}\n");

    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_bundle_write_json_file(
    const hala_circuit_bundle_t* bundle,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(path);
    status = hala_circuit_bundle_format_json(bundle, NULL, 0u, &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_bundle_format_json(bundle, json, size, &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_bundle_validate(
    const hala_circuit_bundle_t* bundle,
    hala_circuit_acceptance_report_t* report) {
    double functional_score = 0.0;
    double numerical_score = 0.0;
    double performance_score = 0.0;
    hala_circuit_workspace_entry_t workspace_entry;
    uint32_t i;
    uint32_t placed_components = 0u;
    uint32_t wired_nets = 0u;
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(report);
    memset(report, 0, sizeof(*report));

    if (hala_circuit_schematic_object_validate(&bundle->schematic) == HALA_OK) {
        functional_score += 0.30;
    } else {
        hala_circuit_acceptance_push_message(report, "schematic object is incomplete");
    }
    if (!hala_circuit_text_empty(bundle->topology.schema_version) &&
        strcmp(bundle->topology.schema_version, bundle->schematic.schema_version) == 0 &&
        bundle->topology.node_count == bundle->schematic.net_count &&
        bundle->topology.branch_count > 0u &&
        bundle->topology.adjacency_offsets != NULL &&
        bundle->topology.adjacency_indices != NULL &&
        bundle->topology.adjacency_branch_indices != NULL) {
        functional_score += 0.20;
    } else {
        hala_circuit_acceptance_push_message(report, "topology table is missing or mismatched");
    }
    if (hala_circuit_layout_record_validate(&bundle->schematic, &bundle->layout) == HALA_OK) {
        functional_score += 0.15;
    } else {
        hala_circuit_acceptance_push_message(report, "layout record is incomplete");
    }
    if (!hala_circuit_text_empty(bundle->explanation.schema_version) &&
        strcmp(bundle->explanation.schema_version, bundle->schematic.schema_version) == 0 &&
        hala_circuit_explanation_ready(&bundle->explanation)) {
        functional_score += 0.20;
    } else {
        hala_circuit_acceptance_push_message(report, "explanation card lacks public workflow promises or bridge exit data");
    }
    hala_circuit_workspace_entry_init(&workspace_entry);
    if (hala_circuit_workspace_entry_build(&workspace_entry, bundle) == HALA_OK &&
        hala_circuit_workspace_entry_validate(&workspace_entry, bundle) == HALA_OK) {
        functional_score += 0.15;
    } else {
        hala_circuit_acceptance_push_message(report, "workspace entry routes are missing or inconsistent");
    }

    if (bundle->schematic.component_count > 0u) {
        uint32_t finite_components = 0u;
        for (i = 0u; i < bundle->schematic.component_count; ++i) {
            if (hala_circuit_component_has_finite_parameters(&bundle->schematic.components[i]) &&
                hala_circuit_component_has_frozen_primary_parameter(&bundle->schematic.components[i])) {
                ++finite_components;
            }
        }
        numerical_score = (double)finite_components / (double)bundle->schematic.component_count;
        if (bundle->topology.connected_group_count <= 1u) {
            numerical_score = 0.5 * (numerical_score + 1.0);
        }
    }

    for (i = 0u; i < bundle->layout.placement_count; ++i) {
        uint32_t component_index;
        for (component_index = 0u; component_index < bundle->schematic.component_count; ++component_index) {
            if (strcmp(bundle->layout.placements[i].refdes, bundle->schematic.components[component_index].refdes) == 0) {
                ++placed_components;
                break;
            }
        }
    }
    for (i = 0u; i < bundle->schematic.net_count; ++i) {
        uint32_t wire_index;
        for (wire_index = 0u; wire_index < bundle->layout.wire_count; ++wire_index) {
            if (strcmp(bundle->schematic.nets[i].name, bundle->layout.wires[wire_index].net_name) == 0) {
                ++wired_nets;
                break;
            }
        }
    }
    if (bundle->schematic.component_count > 0u) {
        double layout_ratio = (double)placed_components / (double)bundle->schematic.component_count;
        double wire_ratio = bundle->schematic.net_count > 0u
            ? (double)wired_nets / (double)bundle->schematic.net_count
            : 1.0;
        double sparsity_ratio = 1.0;
        if (bundle->topology.node_count <= 3u) {
            sparsity_ratio = bundle->topology.node_count <= 1u ? 1.0 : 0.75;
        } else {
            double dense_pairs = (double)bundle->topology.node_count * (double)(bundle->topology.node_count - 1u);
            double used_pairs = (double)(bundle->topology.branch_count * 2u);
            sparsity_ratio = 1.0 - HALA_MIN(1.0, used_pairs / HALA_MAX(dense_pairs, 1.0));
        }
        performance_score = 0.4 * layout_ratio + 0.3 * wire_ratio + 0.3 * sparsity_ratio;
    }

    report->functional_score = functional_score;
    report->numerical_score = numerical_score;
    report->performance_score = performance_score;
    report->accepted =
        functional_score >= bundle->acceptance.functional_threshold &&
        numerical_score >= bundle->acceptance.numerical_threshold &&
        performance_score >= bundle->acceptance.performance_threshold;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_solver_condition_snapshot_format_json(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    hala_circuit_acceptance_report_t report;
    HALA_CHECK(hala_circuit_bundle_export_precheck(bundle, buffer, buffer_size));
    hala_circuit_bundle_collect_acceptance_report(bundle, &report);
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_write_solver_condition_snapshot_asset(
        &writer,
        bundle,
        &report,
        0u);
    hala_circuit_json_append_char(&writer, '\n');
    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_solver_condition_snapshot_write_json_file(
    const hala_circuit_bundle_t* bundle,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(path);
    status = hala_circuit_solver_condition_snapshot_format_json(
        bundle,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_solver_condition_snapshot_format_json(
        bundle,
        json,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_formal_asset_documents_write_directory(
    const hala_circuit_bundle_t* bundle,
    const char* root_path) {
    hala_status_t status;
    hala_circuit_acceptance_report_t report;
    const char* workspace_entry_asset_path = NULL;
    char regression_sample_asset_path[HALA_CIRCUIT_SCHEMATIC_PATH_MAX];

    HALA_CHECK_PTR(root_path);
    HALA_CHECK_ARG(root_path[0] != '\0');
    status = hala_circuit_bundle_export_precheck(bundle, NULL, 0u);
    if (status != HALA_OK) {
        return status;
    }
    hala_circuit_bundle_collect_acceptance_report(bundle, &report);
    status = hala_circuit_format_regression_sample_asset_path(
        bundle,
        regression_sample_asset_path,
        sizeof(regression_sample_asset_path));
    if (status != HALA_OK) {
        return status;
    }
    workspace_entry_asset_path =
        hala_circuit_frozen_asset_path_by_name("foundation_workspace_entry");
    HALA_CHECK_PTR(workspace_entry_asset_path);

    HALA_CHECK(hala_circuit_ensure_directory_tree(root_path));
    HALA_CHECK(hala_circuit_write_bundle_asset_document(
        bundle,
        &report,
        root_path,
        "circuit_result_object_package/schematic_object",
        hala_circuit_emit_schematic_object_asset_json));
    HALA_CHECK(hala_circuit_write_bundle_asset_document(
        bundle,
        &report,
        root_path,
        "netlist_solver_cache_package/connection_topology_table",
        hala_circuit_emit_topology_table_asset_json));
    HALA_CHECK(hala_circuit_write_bundle_asset_document(
        bundle,
        &report,
        root_path,
        "circuit_result_object_package/layout_record",
        hala_circuit_emit_layout_record_asset_json));
    HALA_CHECK(hala_circuit_write_bundle_asset_document(
        bundle,
        &report,
        root_path,
        "circuit_result_object_package/explanation_card",
        hala_circuit_emit_explanation_card_asset_json));
    HALA_CHECK(hala_circuit_write_bundle_asset_document(
        bundle,
        &report,
        root_path,
        "netlist_solver_cache_package/solver_condition_snapshot",
        hala_circuit_emit_solver_condition_snapshot_asset_json));
    HALA_CHECK(hala_circuit_write_bundle_asset_document(
        bundle,
        &report,
        root_path,
        workspace_entry_asset_path,
        hala_circuit_emit_workspace_entry_asset_json));
    HALA_CHECK(hala_circuit_write_bundle_asset_document(
        bundle,
        &report,
        root_path,
        regression_sample_asset_path,
        hala_circuit_emit_bundle_asset_json));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_formal_asset_documents_format_json(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_status_t status;
    hala_circuit_json_writer_t writer;
    hala_circuit_acceptance_report_t report;
    const char* workspace_entry_asset_path = NULL;
    char* workspace_entry_json = NULL;
    size_t workspace_entry_json_size = 0u;
    char regression_sample_asset_path[HALA_CIRCUIT_SCHEMATIC_PATH_MAX];
    char* bundle_json = NULL;
    size_t bundle_json_size = 0u;

    status = hala_circuit_bundle_export_precheck(bundle, buffer, buffer_size);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_circuit_bundle_format_json(bundle, NULL, 0u, &bundle_json_size);
    if (status != HALA_OK) {
        return status;
    }
    bundle_json = (char*)hala_calloc(bundle_json_size, sizeof(*bundle_json));
    HALA_CHECK_ALLOC(bundle_json);
    status = hala_circuit_bundle_format_json(
        bundle,
        bundle_json,
        bundle_json_size,
        &bundle_json_size);
    if (status != HALA_OK) {
        goto cleanup;
    }
    status = hala_circuit_format_regression_sample_asset_path(
        bundle,
        regression_sample_asset_path,
        sizeof(regression_sample_asset_path));
    if (status != HALA_OK) {
        goto cleanup;
    }
    workspace_entry_asset_path =
        hala_circuit_frozen_asset_path_by_name("foundation_workspace_entry");
    HALA_CHECK_PTR(workspace_entry_asset_path);

    hala_circuit_bundle_collect_acceptance_report(bundle, &report);
    {
        hala_circuit_workspace_entry_t entry;
        memset(&entry, 0, sizeof(entry));
        status = hala_circuit_workspace_entry_build(&entry, bundle);
        if (status != HALA_OK) {
            goto cleanup;
        }
        status = hala_circuit_workspace_entry_validate(&entry, bundle);
        if (status != HALA_OK) {
            goto cleanup;
        }
        status = hala_circuit_workspace_entry_format_json(
            &entry,
            NULL,
            0u,
            &workspace_entry_json_size);
        if (status != HALA_OK) {
            goto cleanup;
        }
        workspace_entry_json =
            (char*)hala_calloc(workspace_entry_json_size, sizeof(*workspace_entry_json));
        HALA_CHECK_ALLOC(workspace_entry_json);
        status = hala_circuit_workspace_entry_format_json(
            &entry,
            workspace_entry_json,
            workspace_entry_json_size,
            &workspace_entry_json_size);
        if (status != HALA_OK) {
            goto cleanup;
        }
    }
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);
    hala_circuit_json_append_text(&writer, "{\n");

    hala_circuit_json_append_key(&writer, 1u, "circuit_result_object_package/schematic_object");
    hala_circuit_json_write_schematic_object_asset(&writer, bundle, 1u);
    hala_circuit_json_append_text(&writer, ",\n");

    hala_circuit_json_append_key(
        &writer,
        1u,
        "netlist_solver_cache_package/connection_topology_table");
    status = hala_circuit_json_write_topology_table_asset(&writer, bundle, 1u);
    if (status != HALA_OK) {
        goto cleanup;
    }
    hala_circuit_json_append_text(&writer, ",\n");

    hala_circuit_json_append_key(&writer, 1u, "circuit_result_object_package/layout_record");
    hala_circuit_json_write_layout_record_asset(&writer, bundle, 1u);
    hala_circuit_json_append_text(&writer, ",\n");

    hala_circuit_json_append_key(&writer, 1u, "circuit_result_object_package/explanation_card");
    hala_circuit_json_write_explanation_card_asset(&writer, bundle, 1u);
    hala_circuit_json_append_text(&writer, ",\n");

    hala_circuit_json_append_key(
        &writer,
        1u,
        "netlist_solver_cache_package/solver_condition_snapshot");
    hala_circuit_json_write_solver_condition_snapshot_asset(
        &writer,
        bundle,
        &report,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");

    hala_circuit_json_append_key(&writer, 1u, workspace_entry_asset_path);
    hala_circuit_json_append_indented_block(&writer, workspace_entry_json, 1u);
    hala_circuit_json_append_text(&writer, ",\n");

    hala_circuit_json_append_key(&writer, 1u, regression_sample_asset_path);
    hala_circuit_json_append_indented_block(&writer, bundle_json, 1u);
    hala_circuit_json_append_text(&writer, "}\n");

    status = hala_circuit_json_finalize(&writer, out_size);

cleanup:
    hala_free(workspace_entry_json);
    hala_free(bundle_json);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_formal_asset_documents_write_json_file(
    const hala_circuit_bundle_t* bundle,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(path);
    status = hala_circuit_formal_asset_documents_format_json(bundle, NULL, 0u, &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_formal_asset_documents_format_json(bundle, json, size, &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

static hala_status_t hala_circuit_resolve_formal_asset_bundle_sample_id(
    const char* root_path,
    const char* sample_id,
    char* out_sample_id,
    size_t out_capacity) {
    uint32_t i;
    uint32_t match_count = 0u;
    const char* matched_sample_id = NULL;

    HALA_CHECK_PTR(root_path);
    HALA_CHECK_ARG(root_path[0] != '\0');
    HALA_CHECK_PTR(out_sample_id);
    HALA_CHECK_ARG(out_capacity > 0u);

    if (!hala_circuit_text_empty(sample_id)) {
        hala_circuit_copy_text(out_sample_id, out_capacity, sample_id);
        return HALA_OK;
    }

    for (i = 0u;
         i < (uint32_t)(sizeof(s_hala_circuit_workspace_acceptance_cases) /
                        sizeof(s_hala_circuit_workspace_acceptance_cases[0]));
         ++i) {
        char sample_path[1024];
        const hala_circuit_workspace_acceptance_case_descriptor_t* descriptor =
            &s_hala_circuit_workspace_acceptance_cases[i];

        HALA_CHECK(hala_circuit_join_path(
            sample_path,
            sizeof(sample_path),
            root_path,
            descriptor->asset_path));
        if (hala_circuit_path_exists(sample_path)) {
            matched_sample_id = descriptor->sample_id;
            match_count += 1u;
        }
    }

    HALA_CHECK_ARG(match_count == 1u);
    hala_circuit_copy_text(out_sample_id, out_capacity, matched_sample_id);
    return HALA_OK;
}

static hala_status_t hala_circuit_resolve_formal_asset_documents_json_sample_id(
    const char* formal_asset_documents_json,
    const char* sample_id,
    char* out_sample_id,
    size_t out_capacity) {
    uint32_t i;
    uint32_t match_count = 0u;
    const char* matched_sample_id = NULL;

    HALA_CHECK_PTR(formal_asset_documents_json);
    HALA_CHECK_ARG(formal_asset_documents_json[0] != '\0');
    HALA_CHECK_PTR(out_sample_id);
    HALA_CHECK_ARG(out_capacity > 0u);

    if (!hala_circuit_text_empty(sample_id)) {
        hala_circuit_copy_text(out_sample_id, out_capacity, sample_id);
        return HALA_OK;
    }

    for (i = 0u;
         i < (uint32_t)(sizeof(s_hala_circuit_workspace_acceptance_cases) /
                        sizeof(s_hala_circuit_workspace_acceptance_cases[0]));
         ++i) {
        const hala_circuit_workspace_acceptance_case_descriptor_t* descriptor =
            &s_hala_circuit_workspace_acceptance_cases[i];
        if (strstr(formal_asset_documents_json, descriptor->asset_path) != NULL) {
            matched_sample_id = descriptor->sample_id;
            match_count += 1u;
        }
    }

    HALA_CHECK_ARG(match_count == 1u);
    hala_circuit_copy_text(out_sample_id, out_capacity, matched_sample_id);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_load_formal_asset_bundle(
    const char* root_path,
    const char* sample_id,
    hala_circuit_bundle_t* bundle) {
    hala_status_t status;
    char resolved_sample_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    hala_circuit_formal_asset_sync_report_t report;

    HALA_CHECK_PTR(root_path);
    HALA_CHECK_ARG(root_path[0] != '\0');
    HALA_CHECK_PTR(bundle);

    memset(resolved_sample_id, 0, sizeof(resolved_sample_id));
    memset(&report, 0, sizeof(report));

    status = hala_circuit_resolve_formal_asset_bundle_sample_id(
        root_path,
        sample_id,
        resolved_sample_id,
        sizeof(resolved_sample_id));
    if (status != HALA_OK) {
        return status;
    }

    status = hala_circuit_build_public_sample_by_id(resolved_sample_id, bundle);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_circuit_verify_formal_asset_documents(bundle, root_path, &report);
    if (status != HALA_OK) {
        hala_circuit_bundle_destroy(bundle);
        hala_circuit_bundle_init(bundle);
        return status;
    }

    if (report.in_sync == 0u) {
        hala_circuit_bundle_destroy(bundle);
        hala_circuit_bundle_init(bundle);
        return HALA_ERR_INVALID_ARG;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_circuit_load_formal_asset_bundle_json(
    const char* formal_asset_documents_json,
    const char* sample_id,
    hala_circuit_bundle_t* bundle) {
    hala_status_t status;
    char resolved_sample_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char* expected_json = NULL;
    size_t expected_json_size = 0u;

    HALA_CHECK_PTR(formal_asset_documents_json);
    HALA_CHECK_ARG(formal_asset_documents_json[0] != '\0');
    HALA_CHECK_PTR(bundle);

    memset(resolved_sample_id, 0, sizeof(resolved_sample_id));

    status = hala_circuit_resolve_formal_asset_documents_json_sample_id(
        formal_asset_documents_json,
        sample_id,
        resolved_sample_id,
        sizeof(resolved_sample_id));
    if (status != HALA_OK) {
        return status;
    }

    status = hala_circuit_build_public_sample_by_id(resolved_sample_id, bundle);
    if (status != HALA_OK) {
        return status;
    }

    status = hala_circuit_formal_asset_documents_format_json(
        bundle,
        NULL,
        0u,
        &expected_json_size);
    if (status != HALA_OK) {
        goto cleanup;
    }
    expected_json = (char*)hala_calloc(expected_json_size, sizeof(*expected_json));
    HALA_CHECK_ALLOC_GOTO(expected_json, cleanup);
    status = hala_circuit_formal_asset_documents_format_json(
        bundle,
        expected_json,
        expected_json_size,
        &expected_json_size);
    if (status != HALA_OK) {
        goto cleanup;
    }
    if (!hala_circuit_foundation_asset_text_matches_expected(
            NULL,
            expected_json,
            formal_asset_documents_json)) {
        status = (hala_status_t)HALA_ERR_INVALID_ARG;
        goto cleanup;
    }

cleanup:
    hala_free(expected_json);
    if (status != HALA_OK) {
        hala_circuit_bundle_destroy(bundle);
        hala_circuit_bundle_init(bundle);
    }
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_load_formal_asset_bundle_json_file(
    const char* path,
    const char* sample_id,
    hala_circuit_bundle_t* bundle) {
    hala_status_t status;
    uint8_t* bytes = NULL;
    char* formal_asset_documents_json = NULL;
    size_t byte_count = 0u;

    HALA_CHECK_PTR(path);
    HALA_CHECK_ARG(path[0] != '\0');
    HALA_CHECK_PTR(bundle);

    status = hala_circuit_read_binary_file(path, &bytes, &byte_count);
    if (status != HALA_OK) {
        return status;
    }

    formal_asset_documents_json =
        (char*)hala_calloc(byte_count + 1u, sizeof(*formal_asset_documents_json));
    HALA_CHECK_ALLOC_GOTO(formal_asset_documents_json, cleanup);
    if (byte_count > 0u && bytes != NULL) {
        memcpy(formal_asset_documents_json, bytes, byte_count);
    }
    formal_asset_documents_json[byte_count] = '\0';
    status = hala_circuit_load_formal_asset_bundle_json(
        formal_asset_documents_json,
        sample_id,
        bundle);

cleanup:
    hala_free(formal_asset_documents_json);
    hala_free(bytes);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_export_sample_formal_asset_documents_json(
    const char* sample_id,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_status_t status;
    hala_circuit_bundle_t bundle;
    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    memset(&bundle, 0, sizeof(bundle));

    status = hala_circuit_build_public_sample_by_id(sample_id, &bundle);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_circuit_formal_asset_documents_format_json(
        &bundle,
        buffer,
        buffer_size,
        out_size);
    hala_circuit_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT hala_status_t
hala_circuit_export_sample_formal_asset_documents_write_directory(
    const char* sample_id,
    const char* root_path) {
    hala_status_t status;
    hala_circuit_bundle_t bundle;

    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_PTR(root_path);
    memset(&bundle, 0, sizeof(bundle));

    status = hala_circuit_build_public_sample_by_id(sample_id, &bundle);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_circuit_formal_asset_documents_write_directory(&bundle, root_path);
    hala_circuit_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT hala_status_t
hala_circuit_export_sample_formal_asset_documents_write_json_file(
    const char* sample_id,
    const char* path) {
    hala_status_t status;
    hala_circuit_bundle_t bundle;

    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_PTR(path);
    memset(&bundle, 0, sizeof(bundle));

    status = hala_circuit_build_public_sample_by_id(sample_id, &bundle);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_circuit_formal_asset_documents_write_json_file(&bundle, path);
    hala_circuit_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_format_json(
    const hala_circuit_workspace_entry_t* entry,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    hala_circuit_workspace_case_report_t case_reports[3];
    hala_circuit_workspace_acceptance_summary_t acceptance_summary;
    hala_circuit_workspace_asset_status_t asset_statuses[10];
    uint32_t missing_asset_count = 0u;
    uint32_t i;
    HALA_CHECK_PTR(entry);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK_ARG(entry->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(entry->route_count <= HALA_CIRCUIT_WORKSPACE_ROUTE_MAX);
    HALA_CHECK_ARG(
        entry->public_sample_package_count <= HALA_CIRCUIT_WORKSPACE_SAMPLE_MAX);
    HALA_CHECK_ARG(
        entry->template_asset_count <= HALA_CIRCUIT_WORKSPACE_TEMPLATE_MAX);
    HALA_CHECK_ARG(
        entry->integration_target_count <= HALA_CIRCUIT_WORKSPACE_TARGET_MAX);
    HALA_CHECK_ARG(entry->diagnostic_tag_count <= HALA_CIRCUIT_WORKSPACE_TAG_MAX);
    HALA_CHECK(hala_circuit_workspace_prepare_acceptance_evaluation(
        entry,
        case_reports,
        (uint32_t)(sizeof(case_reports) / sizeof(case_reports[0])),
        &acceptance_summary));
    HALA_CHECK(hala_circuit_workspace_collect_asset_inventory(
        asset_statuses,
        (uint32_t)(sizeof(asset_statuses) / sizeof(asset_statuses[0])),
        &missing_asset_count));
    acceptance_summary.missing_asset_count = missing_asset_count;
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);

    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "entry_id");
    hala_circuit_json_append_json_string(&writer, entry->entry_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "foundation_packet_asset");
    hala_circuit_json_append_json_string(&writer, entry->foundation_packet_asset);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "route_contracts");
    if (entry->route_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < entry->route_count; ++i) {
            const hala_circuit_workspace_route_t* route = &entry->routes[i];
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "route_id");
            hala_circuit_json_append_json_string(&writer, route->route_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "target");
            hala_circuit_json_append_json_string(&writer, route->target);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "entry_target");
            hala_circuit_json_append_json_string(&writer, route->entry_target);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "package_id");
            hala_circuit_json_append_json_string(&writer, route->package_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "required_objects");
            hala_circuit_json_write_text_list(
                &writer,
                route->required_objects,
                route->required_object_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "diagnostic_tags");
            hala_circuit_json_write_text_list(
                &writer,
                route->diagnostic_tags,
                route->diagnostic_tag_count,
                3u);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < entry->route_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "public_sample_packages");
    if (entry->public_sample_package_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < entry->public_sample_package_count; ++i) {
            const hala_circuit_public_sample_package_t* package =
                &entry->public_sample_packages[i];
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "sample_id");
            hala_circuit_json_append_json_string(&writer, package->sample_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "display_name");
            hala_circuit_json_append_json_string(&writer, package->display_name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "asset_path");
            hala_circuit_json_append_json_string(&writer, package->asset_path);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "workflow_id");
            hala_circuit_json_append_json_string(&writer, package->workflow_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "bundle_name");
            hala_circuit_json_append_json_string(&writer, package->bundle_name);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "required_objects");
            hala_circuit_json_write_text_list(
                &writer,
                package->required_objects,
                package->required_object_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "integration_targets");
            hala_circuit_json_write_text_list(
                &writer,
                package->integration_targets,
                package->integration_target_count,
                3u);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < entry->public_sample_package_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "template_assets");
    if (entry->template_asset_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < entry->template_asset_count; ++i) {
            const hala_circuit_template_asset_t* asset = &entry->template_assets[i];
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "template_id");
            hala_circuit_json_append_json_string(&writer, asset->template_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "scenario");
            hala_circuit_json_append_json_string(&writer, asset->scenario);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "workflow_id");
            hala_circuit_json_append_json_string(&writer, asset->workflow_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "asset_path");
            hala_circuit_json_append_json_string(&writer, asset->asset_path);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "commitment");
            hala_circuit_json_append_json_string(&writer, asset->commitment);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "reference_profile");
            hala_circuit_json_append_json_string(&writer, asset->reference_profile);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < entry->template_asset_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "acceptance_evaluation");
    hala_circuit_json_write_workspace_acceptance_evaluation(
        &writer,
        case_reports,
        &acceptance_summary,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "workflow_reviews");
    hala_circuit_json_write_workspace_workflow_reviews(&writer, entry, 1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "asset_inventory");
    hala_circuit_json_write_workspace_asset_inventory(
        &writer,
        asset_statuses,
        (uint32_t)(sizeof(asset_statuses) / sizeof(asset_statuses[0])),
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "integration_targets");
    hala_circuit_json_write_text_list(
        &writer,
        entry->integration_targets,
        entry->integration_target_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "diagnostics");
    hala_circuit_json_write_workspace_diagnostics(
        &writer,
        entry,
        &acceptance_summary,
        1u);
    hala_circuit_json_append_text(&writer, "\n}\n");

    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_write_json_file(
    const hala_circuit_workspace_entry_t* entry,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(entry);
    HALA_CHECK_PTR(path);
    status = hala_circuit_workspace_entry_format_json(entry, NULL, 0u, &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_workspace_entry_format_json(entry, json, size, &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_foundation_manifest_format_json(
    const hala_circuit_foundation_manifest_t* manifest,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    uint32_t i;
    HALA_CHECK_PTR(manifest);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK_ARG(manifest->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(
        manifest->public_capability_count <= HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX);
    HALA_CHECK_ARG(
        manifest->internal_validation_capability_count <=
        HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX);
    HALA_CHECK_ARG(
        manifest->runtime_alignment_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
    HALA_CHECK_ARG(
        manifest->integration_target_count <= HALA_CIRCUIT_WORKSPACE_TARGET_MAX);
    HALA_CHECK_ARG(
        manifest->reference_profile_count <= HALA_CIRCUIT_REFERENCE_PROFILE_MAX);
    HALA_CHECK_ARG(
        manifest->shared_foundation_alignment_count <= HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX);
    HALA_CHECK_ARG(
        manifest->reference_alignment_count <= HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX);
    HALA_CHECK_ARG(manifest->external_bridge_count <= HALA_CIRCUIT_EXTERNAL_BRIDGE_MAX);
    HALA_CHECK_ARG(
        manifest->hardware_evaluation_lane_count <=
        HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX);
    HALA_CHECK_ARG(
        manifest->asset_path_count <= HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX);
    HALA_CHECK_ARG(
        manifest->capability_commitment_count <= HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX);
    HALA_CHECK_ARG(manifest->object_semantic_count <= HALA_CIRCUIT_FOUNDATION_OBJECT_MAX);
    HALA_CHECK_ARG(
        manifest->parameter_semantic_count <= HALA_CIRCUIT_FOUNDATION_PARAMETER_MAX);
    HALA_CHECK_ARG(manifest->result_rule_count <= HALA_CIRCUIT_FOUNDATION_RULE_MAX);
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);

    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "packet");
    hala_circuit_json_append_json_string(&writer, manifest->packet_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "stage");
    hala_circuit_json_append_json_string(&writer, manifest->stage_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "version_tag");
    hala_circuit_json_append_json_string(&writer, manifest->version_tag);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "workspace_entry_id");
    hala_circuit_json_append_json_string(&writer, manifest->workspace_entry_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "workspace_entry_asset");
    hala_circuit_json_append_json_string(&writer, manifest->workspace_entry_asset);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "public_capabilities");
    hala_circuit_json_write_text_list(
        &writer,
        manifest->public_capabilities,
        manifest->public_capability_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "internal_validation_capabilities");
    hala_circuit_json_write_text_list(
        &writer,
        manifest->internal_validation_capabilities,
        manifest->internal_validation_capability_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "runtime_alignment");
    hala_circuit_json_write_text_list(
        &writer,
        manifest->runtime_alignment,
        manifest->runtime_alignment_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "integration_targets");
    hala_circuit_json_write_text_list(
        &writer,
        manifest->integration_targets,
        manifest->integration_target_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "reference_profiles");
    hala_circuit_json_write_text_list(
        &writer,
        manifest->reference_profiles,
        manifest->reference_profile_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    for (i = 0u; i < manifest->shared_foundation_alignment_count; ++i) {
        HALA_CHECK_ARG(
            hala_circuit_alignment_entry_complete(&manifest->shared_foundation_alignment[i]));
    }
    hala_circuit_json_append_key(&writer, 1u, "shared_foundation_alignment");
    hala_circuit_json_write_alignment_map(
        &writer,
        manifest->shared_foundation_alignment,
        manifest->shared_foundation_alignment_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    for (i = 0u; i < manifest->reference_alignment_count; ++i) {
        HALA_CHECK_ARG(
            hala_circuit_alignment_entry_complete(&manifest->reference_alignment[i]));
    }
    hala_circuit_json_append_key(&writer, 1u, "reference_alignment");
    hala_circuit_json_write_alignment_map(
        &writer,
        manifest->reference_alignment,
        manifest->reference_alignment_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    for (i = 0u; i < manifest->external_bridge_count; ++i) {
        HALA_CHECK_ARG(
            hala_circuit_foundation_external_bridge_complete(&manifest->external_bridges[i]));
    }
    hala_circuit_json_append_key(&writer, 1u, "external_bridges");
    hala_circuit_json_write_foundation_external_bridges(
        &writer,
        manifest->external_bridges,
        manifest->external_bridge_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "external_bridge_policy");
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 2u, "bridge_scope");
    hala_circuit_json_append_json_string(
        &writer,
        manifest->external_bridge_policy.bridge_scope);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "replacement_phase");
    hala_circuit_json_append_json_string(
        &writer,
        manifest->external_bridge_policy.replacement_phase);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "exit_evidence_asset");
    hala_circuit_json_append_json_string(
        &writer,
        manifest->external_bridge_policy.exit_evidence_asset);
    hala_circuit_json_append_text(&writer, "\n");
    hala_circuit_json_append_indent(&writer, 1u);
    hala_circuit_json_append_text(&writer, "},\n");
    hala_circuit_json_append_key(&writer, 1u, "hardware_evaluation_lanes");
    hala_circuit_json_write_text_list(
        &writer,
        manifest->hardware_evaluation_lanes,
        manifest->hardware_evaluation_lane_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "asset_paths");
    hala_circuit_json_write_long_text_list(
        &writer,
        manifest->asset_paths,
        manifest->asset_path_count,
        1u);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "capability_commitments");
    if (manifest->capability_commitment_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < manifest->capability_commitment_count; ++i) {
            const hala_circuit_capability_commitment_t* commitment =
                &manifest->capability_commitments[i];
            HALA_CHECK_ARG(
                commitment->related_workflow_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            HALA_CHECK_ARG(
                commitment->acceptance_evidence_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            HALA_CHECK_ARG(
                commitment->integration_target_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "capability_id");
            hala_circuit_json_append_json_string(&writer, commitment->capability_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "summary");
            hala_circuit_json_append_json_string(&writer, commitment->summary);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "commitment");
            hala_circuit_json_append_json_string(&writer, commitment->commitment);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "current_stage");
            hala_circuit_json_append_json_string(&writer, commitment->current_stage);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "promotion_stage");
            hala_circuit_json_append_json_string(&writer, commitment->promotion_stage);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "related_workflows");
            hala_circuit_json_write_text_list(
                &writer,
                commitment->related_workflows,
                commitment->related_workflow_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "acceptance_evidence");
            hala_circuit_json_write_text_list(
                &writer,
                commitment->acceptance_evidence,
                commitment->acceptance_evidence_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "integration_targets");
            hala_circuit_json_write_text_list(
                &writer,
                commitment->integration_targets,
                commitment->integration_target_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "promotion_condition");
            hala_circuit_json_append_json_string(&writer, commitment->promotion_condition);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < manifest->capability_commitment_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "object_semantics");
    if (manifest->object_semantic_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < manifest->object_semantic_count; ++i) {
            const hala_circuit_formal_object_semantic_t* semantic =
                &manifest->object_semantics[i];
            HALA_CHECK_ARG(semantic->payload_field_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            HALA_CHECK_ARG(semantic->workflow_role_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            HALA_CHECK_ARG(
                semantic->integration_target_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            HALA_CHECK_ARG(
                semantic->runtime_alignment_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "object_id");
            hala_circuit_json_append_json_string(&writer, semantic->object_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "schema_version");
            hala_circuit_json_append_json_string(&writer, semantic->schema_version);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "version_tag");
            hala_circuit_json_append_json_string(&writer, semantic->version_tag);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "payload_fields");
            hala_circuit_json_write_text_list(
                &writer,
                semantic->payload_fields,
                semantic->payload_field_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "workflow_roles");
            hala_circuit_json_write_text_list(
                &writer,
                semantic->workflow_roles,
                semantic->workflow_role_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "integration_targets");
            hala_circuit_json_write_text_list(
                &writer,
                semantic->integration_targets,
                semantic->integration_target_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "runtime_alignment");
            hala_circuit_json_write_text_list(
                &writer,
                semantic->runtime_alignment,
                semantic->runtime_alignment_count,
                3u);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < manifest->object_semantic_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "parameter_semantics");
    if (manifest->parameter_semantic_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < manifest->parameter_semantic_count; ++i) {
            const hala_circuit_parameter_semantic_t* semantic =
                &manifest->parameter_semantics[i];
            HALA_CHECK_ARG(
                semantic->component_kind_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            HALA_CHECK_ARG(
                semantic->parameter_key_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            HALA_CHECK_ARG(
                semantic->required_workflow_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "family_id");
            hala_circuit_json_append_json_string(&writer, semantic->family_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "component_kinds");
            hala_circuit_json_write_text_list(
                &writer,
                semantic->component_kinds,
                semantic->component_kind_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "parameter_keys");
            hala_circuit_json_write_text_list(
                &writer,
                semantic->parameter_keys,
                semantic->parameter_key_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "unit_policy");
            hala_circuit_json_append_json_string(&writer, semantic->unit_policy);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "default_policy");
            hala_circuit_json_append_json_string(&writer, semantic->default_policy);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "result_interpretation");
            hala_circuit_json_append_json_string(&writer, semantic->result_interpretation);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "required_workflows");
            hala_circuit_json_write_text_list(
                &writer,
                semantic->required_workflows,
                semantic->required_workflow_count,
                3u);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < manifest->parameter_semantic_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "result_interpretation_rules");
    if (manifest->result_rule_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < manifest->result_rule_count; ++i) {
            const hala_circuit_result_interpretation_rule_t* rule =
                &manifest->result_rules[i];
            HALA_CHECK_ARG(rule->audience_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            HALA_CHECK_ARG(
                rule->required_evidence_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            HALA_CHECK_ARG(
                rule->diagnostic_tag_count <= HALA_CIRCUIT_FOUNDATION_FIELD_MAX);
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "rule_id");
            hala_circuit_json_append_json_string(&writer, rule->rule_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "object_id");
            hala_circuit_json_append_json_string(&writer, rule->object_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "audiences");
            hala_circuit_json_write_text_list(
                &writer,
                rule->audiences,
                rule->audience_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "required_evidence");
            hala_circuit_json_write_text_list(
                &writer,
                rule->required_evidence,
                rule->required_evidence_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "diagnostic_tags");
            hala_circuit_json_write_text_list(
                &writer,
                rule->diagnostic_tags,
                rule->diagnostic_tag_count,
                3u);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "summary");
            hala_circuit_json_append_json_string(&writer, rule->summary);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < manifest->result_rule_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, "\n}\n");

    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_foundation_manifest_write_json_file(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(manifest);
    HALA_CHECK_PTR(path);
    status = hala_circuit_foundation_manifest_format_json(manifest, NULL, 0u, &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_foundation_manifest_format_json(manifest, json, size, &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_format_json(
    const hala_circuit_external_reference_exit_plan_t* plan,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    uint32_t i;
    HALA_CHECK_PTR(plan);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK_ARG(plan->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(plan->plan_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(plan->stage_name));
    HALA_CHECK_ARG(!hala_circuit_text_empty(plan->topic));
    HALA_CHECK_ARG(plan->bridge_count <= HALA_CIRCUIT_EXTERNAL_BRIDGE_MAX);
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);

    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "plan_id");
    hala_circuit_json_append_json_string(&writer, plan->plan_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "stage");
    hala_circuit_json_append_json_string(&writer, plan->stage_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "topic");
    hala_circuit_json_append_json_string(&writer, plan->topic);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "bridges");
    if (plan->bridge_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < plan->bridge_count; ++i) {
            const hala_circuit_external_reference_bridge_t* bridge = &plan->bridges[i];
            HALA_CHECK_ARG(hala_circuit_external_reference_bridge_complete(bridge));
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "bridge_id");
            hala_circuit_json_append_json_string(&writer, bridge->bridge_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "upstream");
            hala_circuit_json_append_json_string(&writer, bridge->upstream);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "scope");
            hala_circuit_json_append_json_string(&writer, bridge->scope);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "replacement_plan");
            hala_circuit_json_append_json_string(&writer, bridge->replacement_plan);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "exit_condition");
            hala_circuit_json_append_json_string(&writer, bridge->exit_condition);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < plan->bridge_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, "\n}\n");

    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_write_json_file(
    const hala_circuit_external_reference_exit_plan_t* plan,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(plan);
    HALA_CHECK_PTR(path);
    status = hala_circuit_external_reference_exit_plan_format_json(
        plan,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_external_reference_exit_plan_format_json(
        plan,
        json,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_format_json(
    const hala_circuit_hardware_promotion_evaluation_t* evaluation,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_circuit_json_writer_t writer;
    uint32_t i;
    HALA_CHECK_PTR(evaluation);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    HALA_CHECK_ARG(evaluation->abi_version == HALA_CIRCUIT_SCHEMATIC_ABI_V1);
    HALA_CHECK_ARG(!hala_circuit_text_empty(evaluation->profile_id));
    HALA_CHECK_ARG(!hala_circuit_text_empty(evaluation->stage_name));
    HALA_CHECK_ARG(!hala_circuit_text_empty(evaluation->topic));
    HALA_CHECK_ARG(!hala_circuit_text_empty(evaluation->baseline.path));
    HALA_CHECK_ARG(isfinite(evaluation->baseline.accepted_min_performance_score));
    HALA_CHECK_ARG(
        evaluation->promotion_lane_count <= HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX);
    HALA_CHECK_ARG(
        evaluation->evidence_asset_count <= HALA_CIRCUIT_REFERENCE_ASSET_MAX);
    hala_circuit_json_writer_init(&writer, buffer, buffer_size);

    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 1u, "profile_id");
    hala_circuit_json_append_json_string(&writer, evaluation->profile_id);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "stage");
    hala_circuit_json_append_json_string(&writer, evaluation->stage_name);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "topic");
    hala_circuit_json_append_json_string(&writer, evaluation->topic);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "baseline");
    hala_circuit_json_append_text(&writer, "{\n");
    hala_circuit_json_append_key(&writer, 2u, "path");
    hala_circuit_json_append_json_string(&writer, evaluation->baseline.path);
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 2u, "accepted_min_performance_score");
    hala_circuit_json_append_double(
        &writer,
        evaluation->baseline.accepted_min_performance_score);
    hala_circuit_json_append_text(&writer, "\n");
    hala_circuit_json_append_indent(&writer, 1u);
    hala_circuit_json_append_text(&writer, "},\n");
    hala_circuit_json_append_key(&writer, 1u, "promotion_lanes");
    if (evaluation->promotion_lane_count == 0u) {
        hala_circuit_json_append_text(&writer, "[]");
    } else {
        hala_circuit_json_append_text(&writer, "[\n");
        for (i = 0u; i < evaluation->promotion_lane_count; ++i) {
            const hala_circuit_hardware_promotion_lane_t* lane =
                &evaluation->promotion_lanes[i];
            HALA_CHECK_ARG(hala_circuit_hardware_promotion_lane_complete(lane));
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_text(&writer, "{\n");
            hala_circuit_json_append_key(&writer, 3u, "lane_id");
            hala_circuit_json_append_json_string(&writer, lane->lane_id);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "scope");
            hala_circuit_json_append_json_string(&writer, lane->scope);
            hala_circuit_json_append_text(&writer, ",\n");
            hala_circuit_json_append_key(&writer, 3u, "promotion_rule");
            hala_circuit_json_append_json_string(&writer, lane->promotion_rule);
            hala_circuit_json_append_char(&writer, '\n');
            hala_circuit_json_append_indent(&writer, 2u);
            hala_circuit_json_append_char(&writer, '}');
            if (i + 1u < evaluation->promotion_lane_count) {
                hala_circuit_json_append_char(&writer, ',');
            }
            hala_circuit_json_append_char(&writer, '\n');
        }
        hala_circuit_json_append_indent(&writer, 1u);
        hala_circuit_json_append_char(&writer, ']');
    }
    hala_circuit_json_append_text(&writer, ",\n");
    hala_circuit_json_append_key(&writer, 1u, "evidence_assets");
    hala_circuit_json_write_long_text_list(
        &writer,
        evaluation->evidence_assets,
        evaluation->evidence_asset_count,
        1u);
    hala_circuit_json_append_text(&writer, "\n}\n");

    return hala_circuit_json_finalize(&writer, out_size);
}

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_write_json_file(
    const hala_circuit_hardware_promotion_evaluation_t* evaluation,
    const char* path) {
    hala_status_t status;
    char* json = NULL;
    size_t size = 0u;
    HALA_CHECK_PTR(evaluation);
    HALA_CHECK_PTR(path);
    status = hala_circuit_hardware_promotion_evaluation_format_json(
        evaluation,
        NULL,
        0u,
        &size);
    if (status != HALA_OK) {
        return status;
    }
    json = (char*)hala_calloc(size, sizeof(*json));
    HALA_CHECK_ALLOC(json);
    status = hala_circuit_hardware_promotion_evaluation_format_json(
        evaluation,
        json,
        size,
        &size);
    if (status == HALA_OK) {
        status = hala_circuit_json_write_file_bytes(path, json, size - 1u);
    }
    hala_free(json);
    return status;
}

HALA_EXPORT hala_status_t hala_circuit_export_sample_json(
    const char* sample_id,
    char* buffer,
    size_t buffer_size,
    size_t* out_size) {
    hala_status_t status;
    hala_circuit_bundle_t bundle;
    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_ARG(buffer == NULL ? buffer_size == 0u : buffer_size > 0u);
    memset(&bundle, 0, sizeof(bundle));

    status = hala_circuit_build_public_sample_by_id(sample_id, &bundle);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_circuit_bundle_format_json(&bundle, buffer, buffer_size, out_size);
    hala_circuit_bundle_destroy(&bundle);
    return status;
}

HALA_EXPORT int hala_circuit_bundle_run_self_check(void) {
    hala_circuit_bundle_t bundle;
    hala_circuit_acceptance_report_t report;
    hala_circuit_workspace_entry_t entry;
    hala_circuit_foundation_manifest_t manifest;
    hala_circuit_external_reference_exit_plan_t exit_plan;
    hala_circuit_hardware_promotion_evaluation_t hardware_evaluation;
    char* bundle_json = NULL;
    char* entry_json = NULL;
    char* manifest_json = NULL;
    char* exit_plan_json = NULL;
    char* hardware_evaluation_json = NULL;
    char* template_json = NULL;
    size_t bundle_json_size = 0u;
    size_t entry_json_size = 0u;
    size_t manifest_json_size = 0u;
    size_t exit_plan_json_size = 0u;
    size_t hardware_evaluation_json_size = 0u;
    size_t template_json_size = 0u;
    int result = 0;

    hala_circuit_bundle_init(&bundle);
    hala_circuit_workspace_entry_init(&entry);
    hala_circuit_foundation_manifest_init(&manifest);
    hala_circuit_external_reference_exit_plan_init(&exit_plan);
    hala_circuit_hardware_promotion_evaluation_init(&hardware_evaluation);
    if (hala_circuit_build_public_sample("teaching_voltage_divider", &bundle) != HALA_OK) {
        result = 1;
        goto cleanup;
    }
    if (hala_circuit_bundle_validate(&bundle, &report) != HALA_OK || report.accepted == 0u) {
        result = 10;
        goto cleanup;
    }
    if (hala_circuit_workspace_entry_build(&entry, &bundle) != HALA_OK ||
        hala_circuit_workspace_entry_validate(&entry, &bundle) != HALA_OK) {
        result = 11;
        goto cleanup;
    }
    if (entry.public_sample_package_count != 3u ||
        entry.template_asset_count != 5u) {
        result = 11;
        goto cleanup;
    }
    if (hala_circuit_foundation_manifest_build(&manifest) != HALA_OK ||
        hala_circuit_foundation_manifest_validate(&manifest, &bundle, &entry) != HALA_OK) {
        result = 12;
        goto cleanup;
    }
    if (hala_circuit_external_reference_exit_plan_build(&exit_plan) != HALA_OK ||
        hala_circuit_external_reference_exit_plan_validate(&exit_plan) != HALA_OK) {
        result = 16;
        goto cleanup;
    }
    if (hala_circuit_hardware_promotion_evaluation_build(&hardware_evaluation) != HALA_OK ||
        hala_circuit_hardware_promotion_evaluation_validate(&hardware_evaluation) != HALA_OK) {
        result = 17;
        goto cleanup;
    }
    if (hala_circuit_bundle_format_json(&bundle, NULL, 0u, &bundle_json_size) != HALA_OK ||
        bundle_json_size == 0u) {
        result = 13;
        goto cleanup;
    }
    bundle_json = (char*)hala_calloc(bundle_json_size, sizeof(*bundle_json));
    if (bundle_json == NULL ||
        hala_circuit_bundle_format_json(&bundle, bundle_json, bundle_json_size, &bundle_json_size) != HALA_OK ||
        strstr(bundle_json, "\"schematic\"") == NULL ||
        strstr(bundle_json, "\"acceptance\"") == NULL) {
        result = 13;
        goto cleanup;
    }
    if (hala_circuit_workspace_entry_format_json(&entry, NULL, 0u, &entry_json_size) != HALA_OK ||
        entry_json_size == 0u) {
        result = 14;
        goto cleanup;
    }
    entry_json = (char*)hala_calloc(entry_json_size, sizeof(*entry_json));
    if (entry_json == NULL ||
        hala_circuit_workspace_entry_format_json(&entry, entry_json, entry_json_size, &entry_json_size) != HALA_OK ||
        strstr(entry_json, "\"route_contracts\"") == NULL ||
        strstr(entry_json, "\"public_sample_packages\"") == NULL ||
        strstr(entry_json, "\"template_assets\"") == NULL ||
        strstr(entry_json, "\"acceptance_evaluation\"") == NULL ||
        strstr(entry_json, "\"workflow_reviews\"") == NULL ||
        strstr(entry_json, "\"asset_inventory\"") == NULL ||
        strstr(entry_json, "\"integration_targets\"") == NULL ||
        strstr(entry_json, "\"teaching_voltage_divider_bundle\"") == NULL ||
        strstr(entry_json, "\"solver_strategy_and_operating_condition_configuration\"") == NULL ||
        strstr(entry_json, "\"foundation_solver_snapshot_output\"") == NULL ||
        strstr(entry_json, "\"hardware_promotion_evaluation\"") == NULL ||
        strstr(entry_json, "\"HALA_CIRCUIT_WORKSPACE_ENTRY_READY\"") == NULL) {
        result = 14;
        goto cleanup;
    }
    if (hala_circuit_foundation_manifest_format_json(
            &manifest, NULL, 0u, &manifest_json_size) != HALA_OK ||
        manifest_json_size == 0u) {
        result = 15;
        goto cleanup;
    }
    manifest_json = (char*)hala_calloc(manifest_json_size, sizeof(*manifest_json));
    if (manifest_json == NULL ||
        hala_circuit_foundation_manifest_format_json(
            &manifest, manifest_json, manifest_json_size, &manifest_json_size) != HALA_OK ||
        strstr(manifest_json, "\"integration_targets\"") == NULL ||
        strstr(manifest_json, "\"reference_profiles\"") == NULL ||
        strstr(manifest_json, "\"shared_foundation_alignment\"") == NULL ||
        strstr(manifest_json, "\"reference_alignment\"") == NULL ||
        strstr(manifest_json, "\"external_bridges\"") == NULL ||
        strstr(manifest_json, "\"external_bridge_policy\"") == NULL ||
        strstr(manifest_json, "\"hardware_evaluation_lanes\"") == NULL ||
        strstr(manifest_json, "\"asset_paths\"") == NULL ||
        strstr(manifest_json, "\"capability_commitments\"") == NULL ||
        strstr(manifest_json, "\"result_interpretation_rules\"") == NULL) {
        result = 15;
        goto cleanup;
    }
    if (hala_circuit_external_reference_exit_plan_format_json(
            &exit_plan, NULL, 0u, &exit_plan_json_size) != HALA_OK ||
        exit_plan_json_size == 0u) {
        result = 16;
        goto cleanup;
    }
    exit_plan_json = (char*)hala_calloc(exit_plan_json_size, sizeof(*exit_plan_json));
    if (exit_plan_json == NULL ||
        hala_circuit_external_reference_exit_plan_format_json(
            &exit_plan, exit_plan_json, exit_plan_json_size, &exit_plan_json_size) != HALA_OK ||
        strstr(exit_plan_json, "\"bridges\"") == NULL ||
        strstr(exit_plan_json, "\"ltspice_workflow_reference\"") == NULL ||
        strstr(exit_plan_json, "\"simscape_result_interpretation_reference\"") == NULL) {
        result = 16;
        goto cleanup;
    }
    if (hala_circuit_hardware_promotion_evaluation_format_json(
            &hardware_evaluation, NULL, 0u, &hardware_evaluation_json_size) != HALA_OK ||
        hardware_evaluation_json_size == 0u) {
        result = 17;
        goto cleanup;
    }
    hardware_evaluation_json =
        (char*)hala_calloc(hardware_evaluation_json_size, sizeof(*hardware_evaluation_json));
    if (hardware_evaluation_json == NULL ||
        hala_circuit_hardware_promotion_evaluation_format_json(
            &hardware_evaluation,
            hardware_evaluation_json,
            hardware_evaluation_json_size,
            &hardware_evaluation_json_size) != HALA_OK ||
        strstr(hardware_evaluation_json, "\"promotion_lanes\"") == NULL ||
        strstr(hardware_evaluation_json, "\"cpu_baseline\"") == NULL ||
        strstr(
            hardware_evaluation_json,
            "\"cuda_parameter_scan_and_waveform_postprocess_evaluation\"") == NULL) {
        result = 17;
        goto cleanup;
    }
    if (hala_circuit_export_template_json(
            "schematic_boundary_confirmation_contract", NULL, 0u, &template_json_size) != HALA_OK ||
        template_json_size == 0u) {
        result = 20;
        goto cleanup;
    }
    template_json = (char*)hala_calloc(template_json_size, sizeof(*template_json));
    if (template_json == NULL ||
        hala_circuit_export_template_json(
            "schematic_boundary_confirmation_contract",
            template_json,
            template_json_size,
            &template_json_size) != HALA_OK ||
        strstr(template_json, "\"required_entries\"") == NULL ||
        strstr(template_json, "\"hala.circuit.solver.config\"") == NULL) {
        result = 20;
        goto cleanup;
    }
    hala_free(template_json);
    template_json = NULL;
    template_json_size = 0u;
    if (hala_circuit_export_template_json(
            "device_library_loading_contract", NULL, 0u, &template_json_size) != HALA_OK ||
        template_json_size == 0u) {
        result = 21;
        goto cleanup;
    }
    template_json = (char*)hala_calloc(template_json_size, sizeof(*template_json));
    if (template_json == NULL ||
        hala_circuit_export_template_json(
            "device_library_loading_contract",
            template_json,
            template_json_size,
            &template_json_size) != HALA_OK ||
        strstr(template_json, "\"bridge_policy\"") == NULL ||
        strstr(template_json, "\"first_usable_capability\"") == NULL) {
        result = 21;
        goto cleanup;
    }
    hala_free(template_json);
    template_json = NULL;
    template_json_size = 0u;
    if (hala_circuit_export_template_json(
            "solver_condition_setup_contract", NULL, 0u, &template_json_size) != HALA_OK ||
        template_json_size == 0u) {
        result = 22;
        goto cleanup;
    }
    template_json = (char*)hala_calloc(template_json_size, sizeof(*template_json));
    if (template_json == NULL ||
        hala_circuit_export_template_json(
            "solver_condition_setup_contract",
            template_json,
            template_json_size,
            &template_json_size) != HALA_OK ||
        strstr(template_json, "\"hardware_policy\"") == NULL ||
        strstr(template_json, "\"cpu_baseline\"") == NULL) {
        result = 22;
        goto cleanup;
    }
    hala_free(bundle_json);
    bundle_json = NULL;
    bundle_json_size = 0u;
    hala_circuit_bundle_destroy(&bundle);
    if (hala_circuit_build_public_sample(
            "device_library_rc_filter_repro_bundle", &bundle) != HALA_OK ||
        hala_circuit_bundle_validate(&bundle, &report) != HALA_OK ||
        report.accepted == 0u) {
        result = 18;
        goto cleanup;
    }
    if (hala_circuit_export_sample_json(
            "device_library_rc_filter_repro_bundle", NULL, 0u, &bundle_json_size) != HALA_OK ||
        bundle_json_size == 0u) {
        result = 18;
        goto cleanup;
    }
    bundle_json = (char*)hala_calloc(bundle_json_size, sizeof(*bundle_json));
    if (bundle_json == NULL ||
        hala_circuit_export_sample_json(
            "device_library_rc_filter_repro_bundle",
            bundle_json,
            bundle_json_size,
            &bundle_json_size) != HALA_OK ||
        strstr(bundle_json, "\"device_library_rc_filter_repro_schematic\"") == NULL ||
        strstr(bundle_json, "\"temporary_model_card_bridge\"") == NULL) {
        result = 18;
        goto cleanup;
    }
    hala_free(bundle_json);
    bundle_json = NULL;
    bundle_json_size = 0u;
    hala_circuit_bundle_destroy(&bundle);
    if (hala_circuit_build_public_sample("solver_condition_lc_startup", &bundle) != HALA_OK ||
        hala_circuit_bundle_validate(&bundle, &report) != HALA_OK ||
        report.accepted == 0u) {
        result = 19;
        goto cleanup;
    }
    if (hala_circuit_export_sample_json(
            "solver_condition_lc_startup_bundle", NULL, 0u, &bundle_json_size) != HALA_OK ||
        bundle_json_size == 0u) {
        result = 19;
        goto cleanup;
    }
    bundle_json = (char*)hala_calloc(bundle_json_size, sizeof(*bundle_json));
    if (bundle_json == NULL ||
        hala_circuit_export_sample_json(
            "solver_condition_lc_startup_bundle",
            bundle_json,
            bundle_json_size,
            &bundle_json_size) != HALA_OK ||
        strstr(bundle_json, "\"solver_condition_lc_startup_schematic\"") == NULL ||
        strstr(bundle_json, "\"initial_current\"") == NULL) {
        result = 19;
        goto cleanup;
    }

cleanup:
    hala_free(template_json);
    hala_free(hardware_evaluation_json);
    hala_free(exit_plan_json);
    hala_free(manifest_json);
    hala_free(entry_json);
    hala_free(bundle_json);
    hala_circuit_bundle_destroy(&bundle);
    return result;
}
