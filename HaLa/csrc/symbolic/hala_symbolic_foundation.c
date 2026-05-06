#define HALA_BUILDING
#include "hala_symbolic_expr.h"
#include "hala_symbolic_parser.h"

#include <math.h>
#include <string.h>

#define HALA_SYMBOLIC_IR_ABI_REVISION 1u
#define HALA_SYMBOLIC_ARRAY_COUNT(values) ((uint32_t)(sizeof(values) / sizeof((values)[0])))

typedef struct {
    uint32_t node_count;
    uint32_t edge_count;
    uint32_t max_depth;
    uint32_t symbol_node_count;
    uint32_t numeric_leaf_count;
    uint32_t function_node_count;
    uint32_t validation_issue_count;
    uint32_t undefined_node_count;
    uint32_t nonfinite_numeric_count;
    uint32_t accumulated_flags;
} hala_symbolic_metrics_t;

typedef struct {
    hala_symbolic_shared_subexpression_index_t* index;
    hala_status_t status;
    uint32_t postorder_index;
} hala_symbolic_index_build_t;

typedef struct hala_symbolic_numeric_scope_t {
    const char* name;
    double value;
    const struct hala_symbolic_numeric_scope_t* parent;
} hala_symbolic_numeric_scope_t;

static const hala_symbolic_ir_version_descriptor_t s_ir_descriptor = {
    HALA_SYM_IR_VERSION,
    HALA_SYMBOLIC_IR_ABI_REVISION,
    1u,
    0u,
    0u,
    HALA_SYM_IR_VERSION_STR,
    "ir-version-descriptor",
    "foundation-freeze",
    "semantic-versioning-with-frozen-tag-table-and-object-carriers"
};

static const hala_symbolic_status_descriptor_t s_status_descriptors[] = {
    {
        HALA_OK,
        "ok",
        "HALA_SYMBOLIC_STATUS_OK",
        "info",
        "symbolic foundation operation completed successfully"
    },
    {
        HALA_ERR_NULL_PTR,
        "null_pointer",
        "HALA_RUNTIME_NULL_PTR",
        "error",
        "symbolic foundation received a null pointer"
    },
    {
        HALA_ERR_INVALID_ARG,
        "invalid_argument",
        "HALA_RUNTIME_INVALID_ARGUMENT",
        "error",
        "symbolic foundation received an invalid argument"
    },
    {
        HALA_ERR_ALLOC,
        "allocation_failed",
        "HALA_RUNTIME_ALLOCATION_FAILED",
        "error",
        "symbolic foundation failed to allocate memory"
    },
    {
        HALA_SYMBOLIC_ERR_NULL_TREE,
        "null_tree",
        "HALA_SYMBOLIC_NULL_TREE",
        "error",
        "symbolic foundation expected a non-null expression tree"
    },
    {
        HALA_SYMBOLIC_ERR_INVALID_TREE,
        "invalid_tree",
        "HALA_SYMBOLIC_INVALID_TREE",
        "error",
        "symbolic foundation rejected an invalid expression tree"
    },
    {
        HALA_SYMBOLIC_ERR_INDEX_BUILD,
        "index_build_failed",
        "HALA_SYMBOLIC_INDEX_BUILD_FAILED",
        "error",
        "symbolic foundation failed to build the shared-subexpression index"
    },
    {
        HALA_SYMBOLIC_ERR_INDEX_LOOKUP,
        "index_lookup_failed",
        "HALA_SYMBOLIC_INDEX_LOOKUP_FAILED",
        "error",
        "symbolic foundation failed to look up the shared-subexpression index"
    },
    {
        HALA_SYMBOLIC_ERR_WORKFLOW,
        "workflow_error",
        "HALA_SYMBOLIC_WORKFLOW_ERROR",
        "error",
        "symbolic foundation rejected the requested workflow contract"
    },
    {
        HALA_SYMBOLIC_ERR_ASSET_PACKAGE,
        "asset_package_error",
        "HALA_SYMBOLIC_ASSET_PACKAGE_ERROR",
        "error",
        "symbolic foundation rejected the requested asset package"
    },
    {
        HALA_SYMBOLIC_ERR_ACCEPTANCE_SAMPLE,
        "acceptance_sample_error",
        "HALA_SYMBOLIC_ACCEPTANCE_SAMPLE_ERROR",
        "error",
        "symbolic foundation rejected the requested acceptance sample"
    }
};

static hala_symbolic_node_tag_table_entry_t s_node_tag_table[HALA_SYM_TAG_COUNT];
static int s_node_tag_table_ready = 0;

static const hala_symbolic_workflow_contract_t s_workflows[] = {
    {
        HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN,
        "expression-modeling-and-domain-boundary-confirmation",
        "public-mainline",
        "unified-runtime-and-error-model",
        "input-parsing-and-formula-asset-loading",
        "wolfram-mathematica-modeling-workflow",
        1u
    },
    {
        HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD,
        "input-parsing-and-formula-asset-loading",
        "public-mainline",
        "expression-modeling-and-domain-boundary-confirmation",
        "rule-selection-and-derivation-strategy-configuration",
        "sympy-parser-and-asset-interpretation-threshold",
        1u
    },
    {
        HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY,
        "rule-selection-and-derivation-strategy-configuration",
        "public-mainline",
        "input-parsing-and-formula-asset-loading",
        "symbolic-result-object-package",
        "maple-rule-template-and-result-interpretation-threshold",
        1u
    }
};

static const hala_symbolic_asset_package_t s_asset_packages[] = {
    {
        HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT,
        "symbolic-result-object-package",
        "rsrc/hala-symbolic/packages/symbolic-result-object-package",
        "formal carrier for expression objects, tag tables, shared-subexpression indexes and ir version descriptors",
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        1u,
        1u,
        1u
    },
    {
        HALA_SYMBOLIC_ASSET_PACKAGE_RULE_REWRITE_CACHE,
        "rule-and-rewrite-cache-package",
        "rsrc/hala-symbolic/packages/rule-and-rewrite-cache-package",
        "formal cache carrier for normalized rewrite inputs, selected strategies and reusable shared-subexpression traces",
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        1u,
        1u,
        1u
    },
    {
        HALA_SYMBOLIC_ASSET_PACKAGE_HYBRID_SAMPLE,
        "hybrid-symbolic-numeric-sample-package",
        "rsrc/hala-symbolic/packages/hybrid-symbolic-numeric-sample-package",
        "formal sample carrier for symbolic teaching cases, parser research reproductions and mixed symbolic-numeric validation",
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        1u,
        1u,
        1u
    }
};

static const hala_symbolic_acceptance_sample_t s_acceptance_samples[] = {
    {
        "teaching-shared-binomial",
        "expression-tree-and-ir-teaching-sample",
        "((x + 1)^2) + ((x + 1)^2)",
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN),
        7u,
        1u,
        0.85,
        0.90,
        0.70,
        "the shared-subexpression index should report one repeated power subtree and a stable public expression object"
    },
    {
        "parser-research-piecewise",
        "lexer-parser-research-reproduction",
        "Piecewise((x^2, x >= 0), (-x, x < 0))",
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD),
        8u,
        0u,
        0.85,
        0.90,
        0.60,
        "the node-tag table should keep control-form arity and relation semantics interpretable for parser experiments"
    },
    {
        "hybrid-symbolic-numeric-summation",
        "mixed-symbolic-numeric-sample-package",
        "Sum((x + 1)^2, {x, 0, 8})",
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        6u,
        0u,
        0.85,
        0.90,
        0.65,
        "the result object package should preserve calculus intent while remaining consumable by numeric follow-up tasks"
    }
};

static const hala_symbolic_hardware_path_t s_hardware_paths[] = {
    {
        HALA_SYMBOLIC_HARDWARE_PATH_AVX2_TOKEN_SCAN,
        "avx2-token-scan",
        "symbolic-lexical-scan-and-token-batch",
        "promote-only-when-parser-latency-and-user-visible-throughput-improve",
        1u,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD)
    },
    {
        HALA_SYMBOLIC_HARDWARE_PATH_AVX512_PATTERN_BATCH,
        "avx512-pattern-batch",
        "large-expression-pattern-matching-and-batch-rewrite",
        "promote-only-when-rule-selection-and-batch-rewrite-show-clear-mainline-benefit",
        0u,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY)
    },
    {
        HALA_SYMBOLIC_HARDWARE_PATH_CUDA_HYBRID_SUBTASK,
        "cuda-hybrid-subtask",
        "hybrid-symbolic-numeric-subtasks",
        "promote-only-when-mixed-symbolic-numeric-workflows-win-end-to-end",
        0u,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY)
    }
};

static const char* const s_public_capabilities[] = {
    "formal_expression_object",
    "formal_node_tag_table",
    "formal_shared_subexpression_index",
    "formal_ir_version_descriptor",
    "formal_symbolic_result_object_package",
    "formal_rule_rewrite_cache_package",
    "formal_hybrid_symbolic_numeric_sample_package",
    "formal_workspace_entry"
};

static const char* const s_frozen_objects[] = {
    "expression-object",
    "node-tag-table",
    "shared-subexpression-index",
    "ir-version-descriptor"
};

static const char* const s_internal_validation_capabilities[] = {
    "wolfram_mathematica_workflow_reference",
    "maple_template_threshold",
    "sympy_result_interpretation_threshold",
    "avx2_symbol_scan_batch_evaluation",
    "avx512_pattern_batch_evaluation",
    "cuda_hybrid_symbolic_numeric_evaluation"
};

static const char* const s_runtime_alignment[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core"
};

static const char* const s_integration_targets[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space"
};

static const char* const s_workspace_targets[] = {
    "hala://desktop/symbolic-workspace/expression-object",
    "hala://scheduler/symbolic-ir",
    "hala://project/symbolic-assets"
};

static const char* const s_user_roles[] = {
    "symbolic-computing-algorithm-engineer",
    "symbolic-computing-application-researcher"
};

static const char* const s_reference_profiles[] = {
    "wolfram_mathematica_workflow_reference",
    "maple_template_threshold",
    "sympy_result_interpretation_threshold"
};

static const hala_symbolic_formal_object_t s_formal_objects[] = {
    {
        "expression-object",
        "Expression Object",
        "packages/symbolic-result-object-package/shared_binomial_result_object.json#expression_object",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_FORMAL_OBJECT_EXPRESSION_OBJECT,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        HALA_SYMBOLIC_OBJECT_VERSION_TAG
    },
    {
        "node-tag-table",
        "Node Tag Table",
        "packages/symbolic-result-object-package/shared_binomial_result_object.json#node_tag_table",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        HALA_SYMBOLIC_OBJECT_VERSION_TAG
    },
    {
        "shared-subexpression-index",
        "Shared Subexpression Index",
        "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json#shared_subexpression_index",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_SUBEXPR_INDEX,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        HALA_SYMBOLIC_OBJECT_VERSION_TAG
    },
    {
        "ir-version-descriptor",
        "IR Version Descriptor",
        "packages/symbolic-result-object-package/shared_binomial_result_object.json#ir_version_descriptor",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_FORMAL_OBJECT_IR_VERSION_DESCRIPTOR,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        HALA_SYMBOLIC_OBJECT_VERSION_TAG
    }
};

static const hala_symbolic_formal_asset_pack_t s_formal_asset_packs[] = {
    {
        HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT,
        "Symbolic Result Object Package",
        "packages/symbolic-result-object-package/shared_binomial_result_object.json",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_FORMAL_OBJECT_EXPRESSION_OBJECT |
            HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE |
            HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_SUBEXPR_INDEX |
            HALA_SYMBOLIC_FORMAL_OBJECT_IR_VERSION_DESCRIPTOR,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        HALA_SYMBOLIC_OBJECT_VERSION_TAG
    },
    {
        HALA_SYMBOLIC_ASSET_PACKAGE_RULE_REWRITE_CACHE,
        "Rule And Rewrite Cache Package",
        "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_FORMAL_OBJECT_EXPRESSION_OBJECT |
            HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE |
            HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_SUBEXPR_INDEX |
            HALA_SYMBOLIC_FORMAL_OBJECT_IR_VERSION_DESCRIPTOR,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        HALA_SYMBOLIC_OBJECT_VERSION_TAG
    },
    {
        HALA_SYMBOLIC_ASSET_PACKAGE_HYBRID_SAMPLE,
        "Hybrid Symbolic Numeric Sample Package",
        "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_FORMAL_OBJECT_EXPRESSION_OBJECT |
            HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE |
            HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_SUBEXPR_INDEX |
            HALA_SYMBOLIC_FORMAL_OBJECT_IR_VERSION_DESCRIPTOR,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        HALA_SYMBOLIC_OBJECT_VERSION_TAG
    }
};

static const char* const s_default_rewrite_rules[] = {
    "normalize-add-mul-canonical-order",
    "capture-shared-subexpressions-before-rule-selection"
};

static const char s_default_rewrite_strategy[] =
    "default-derivation-strategy";

static const char* const s_hybrid_sample_default_binding_names[] = {
    "x"
};

static const double s_hybrid_sample_default_binding_values[] = {
    3.0
};

static const hala_symbolic_template_asset_t s_template_assets[] = {
    {
        "expression_tree_ir_teaching_sample",
        "Expression Tree And IR Teaching Sample",
        "teaching_samples/expression_tree_ir_teaching_sample.json",
        "expression-tree-and-ir-teaching-sample",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN)
    },
    {
        "lexer_parser_reproduction_sample",
        "Lexer Parser Reproduction Sample",
        "research_samples/lexer_parser_reproduction_sample.json",
        "lexer-parser-research-reproduction",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD)
    },
    {
        "hardware_promotion_evaluation",
        "Hardware Promotion Evaluation",
        "performance_profiles/hardware_promotion_evaluation.json",
        "performance-closure-reference",
        HALA_SYMBOLIC_COMMITMENT_INTERNAL_VALIDATION,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY)
    }
};

static const hala_symbolic_external_bridge_t* const s_external_bridges =
    (const hala_symbolic_external_bridge_t*)0;

#define HALA_SYMBOLIC_EXTERNAL_BRIDGE_COUNT 0u

#define HALA_SYMBOLIC_FORMAL_OBJECT_MASK_ALL \
    (HALA_SYMBOLIC_FORMAL_OBJECT_EXPRESSION_OBJECT | \
     HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE | \
     HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_SUBEXPR_INDEX | \
     HALA_SYMBOLIC_FORMAL_OBJECT_IR_VERSION_DESCRIPTOR)

static const char* const s_capability_formal_expression_assets[] = {
    HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET_PATH,
    HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET_PATH
};

static const char* const s_capability_parser_tag_assets[] = {
    HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET_PATH,
    HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET_PATH
};

static const char* const s_capability_rule_rewrite_assets[] = {
    HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET_PATH,
    HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET_PATH
};

static const char* const s_capability_workspace_routing_assets[] = {
    HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET_PATH,
    HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET_PATH,
    HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET_PATH
};

static const char* const s_capability_delivery_audit_assets[] = {
    HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET_PATH,
    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET_PATH,
    HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET_PATH
};

static const char* const s_capability_hardware_assets[] = {
    HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET_PATH,
    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET_PATH
};

static const hala_symbolic_capability_commitment_t s_capability_commitments[] = {
    {
        "formal-expression-object-carrier",
        "Formal Expression Object Carrier",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_STAGE_ID_FOUNDATION_FREEZE,
        HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_FORMAL_OBJECT_MASK_ALL,
        s_capability_formal_expression_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_capability_formal_expression_assets),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        s_user_roles,
        HALA_SYMBOLIC_ARRAY_COUNT(s_user_roles),
        HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_FUNCTIONALITY) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_DOCUMENTATION) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_DIAGNOSTICS),
        "promote when the frozen expression object, node-tag table, shared-subexpression index and IR descriptor stay regression-stable across modeling, parsing and rule-strategy workflows"
    },
    {
        "parser-tag-interpretation-contract",
        "Parser Tag Interpretation Contract",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_STAGE_ID_FOUNDATION_FREEZE,
        HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD),
        HALA_SYMBOLIC_FORMAL_OBJECT_EXPRESSION_OBJECT |
            HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE |
            HALA_SYMBOLIC_FORMAL_OBJECT_IR_VERSION_DESCRIPTOR,
        s_capability_parser_tag_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_capability_parser_tag_assets),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        s_user_roles,
        HALA_SYMBOLIC_ARRAY_COUNT(s_user_roles),
        HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_FUNCTIONALITY) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_TEMPLATES) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_PUBLIC_SAMPLES),
        "promote when parser research reproductions no longer depend on temporary scripts and the tag table remains interpretable for formal parser assets"
    },
    {
        "rule-rewrite-cache-routing",
        "Rule Rewrite Cache Routing",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_STAGE_ID_FOUNDATION_FREEZE,
        HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_FORMAL_OBJECT_EXPRESSION_OBJECT |
            HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_SUBEXPR_INDEX |
            HALA_SYMBOLIC_FORMAL_OBJECT_IR_VERSION_DESCRIPTOR,
        s_capability_rule_rewrite_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_capability_rule_rewrite_assets),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        s_user_roles,
        HALA_SYMBOLIC_ARRAY_COUNT(s_user_roles),
        HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_FUNCTIONALITY) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_TEMPLATES) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_DIAGNOSTICS),
        "promote when rule-selection and derivation-strategy workflows can reuse frozen cache carriers and shared-subexpression traces in formal task flows"
    },
    {
        "workspace-routing-entry",
        "Workspace Routing Entry",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_STAGE_ID_FOUNDATION_FREEZE,
        HALA_SYMBOLIC_STAGE_ID_CROSS_MODULE,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_FORMAL_OBJECT_MASK_ALL,
        s_capability_workspace_routing_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_capability_workspace_routing_assets),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        s_user_roles,
        HALA_SYMBOLIC_ARRAY_COUNT(s_user_roles),
        HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_FUNCTIONALITY) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_DIAGNOSTICS) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_DOCUMENTATION),
        "promote when desktop shell, scheduler and project-space routing consume the same frozen workspace entry without per-module forks"
    },
    {
        "foundation-delivery-coverage-audit",
        "Foundation Delivery Coverage Audit",
        HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SYMBOLIC_STAGE_ID_FOUNDATION_FREEZE,
        HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_FORMAL_OBJECT_MASK_ALL,
        s_capability_delivery_audit_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_capability_delivery_audit_assets),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        s_user_roles,
        HALA_SYMBOLIC_ARRAY_COUNT(s_user_roles),
        HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_FUNCTIONALITY) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_PERFORMANCE) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_DIAGNOSTICS) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_DOCUMENTATION) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_TEMPLATES) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_PUBLIC_SAMPLES),
        "promote when delivery audit coverage remains complete and the frozen asset bundle keeps matching formal checked-in engineering assets"
    },
    {
        "hardware-promotion-evaluation",
        "Hardware Promotion Evaluation",
        HALA_SYMBOLIC_COMMITMENT_INTERNAL_VALIDATION,
        HALA_SYMBOLIC_STAGE_ID_FOUNDATION_FREEZE,
        HALA_SYMBOLIC_STAGE_ID_PERFORMANCE_CLOSURE,
        HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD) |
            HALA_SYMBOLIC_WORKFLOW_MASK(HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY),
        HALA_SYMBOLIC_FORMAL_OBJECT_EXPRESSION_OBJECT |
            HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_SUBEXPR_INDEX,
        s_capability_hardware_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_capability_hardware_assets),
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
            HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
            HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE,
        s_user_roles,
        HALA_SYMBOLIC_ARRAY_COUNT(s_user_roles),
        HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_PERFORMANCE) |
            HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(HALA_SYMBOLIC_DELIVERY_CATEGORY_DIAGNOSTICS),
        "keep internal until AVX2, AVX-512 or CUDA paths improve end-to-end user-visible throughput without regressing stability or integration complexity"
    }
};

static const char* const s_stage_foundation_freeze_exit_criteria[] = {
    "expression-object, node-tag-table, shared-subexpression-index and ir-version-descriptor are versioned and regression-stable",
    "delivery audit covers functionality, performance, diagnostics, documentation, templates and public samples",
    "workspace entry routes frozen symbolic results into desktop shell, scheduler and project space"
};

static const char* const s_stage_foundation_freeze_blocked_by[] = {
    "private exception semantics outside unified-runtime-and-error-model",
    "private cache models outside unified-memory-and-object-pool",
    "private shared operator exits outside tensor and sparse-container baselines"
};

static const char* const s_stage_foundation_freeze_promotions[] = {
    "formal-modeling-domain-capability",
    "formal-parser-asset-load-capability",
    "formal-rule-strategy-capability"
};

static const char* const s_stage_first_usable_exit_criteria[] = {
    "algorithm engineers and application researchers complete formal tasks without temporary scripts",
    "formal result object, rewrite cache and hybrid sample packages are reused directly in official workflows"
};

static const char* const s_stage_first_usable_blocked_by[] = {
    "foundation-freeze regressions",
    "missing formal asset carriers in public workflows"
};

static const char* const s_stage_first_usable_promotions[] = {
    "cross-module-workspace-routing",
    "project-space-asset-reuse"
};

static const char* const s_stage_cross_module_exit_criteria[] = {
    "desktop shell, scheduler and project space share the same frozen symbolic carriers",
    "shared diagnostics and memory recovery points are reused instead of duplicated inside the symbolic direction"
};

static const char* const s_stage_cross_module_blocked_by[] = {
    "cross-module coupling remains unresolved",
    "formal assets diverge between symbolic and shared runtime layers"
};

static const char* const s_stage_cross_module_promotions[] = {
    "performance-closure-hardware-review"
};

static const char* const s_stage_performance_closure_exit_criteria[] = {
    "hardware promotion improves user-visible latency or throughput in formal symbolic workflows",
    "long regression windows remain green after any promoted hardware path lands on the mainline"
};

static const char* const s_stage_performance_closure_blocked_by[] = {
    "no measurable end-to-end user-visible gain",
    "numerical stability or integration regressions after hardware promotion"
};

static const char* const s_stage_performance_closure_promotions[] = {
    "frozen-mainline-performance-baseline"
};

static const hala_symbolic_stage_milestone_t s_stage_milestones[] = {
    {
        HALA_SYMBOLIC_STAGE_ID_FOUNDATION_FREEZE,
        "freeze formal object semantics, shared-foundation reclaim points, acceptance samples and workspace routing carriers",
        s_stage_foundation_freeze_exit_criteria,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_foundation_freeze_exit_criteria),
        s_stage_foundation_freeze_blocked_by,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_foundation_freeze_blocked_by),
        s_stage_foundation_freeze_promotions,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_foundation_freeze_promotions)
    },
    {
        HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE,
        "promote modeling, parser asset-loading and rule-strategy workflows into first public usable capabilities",
        s_stage_first_usable_exit_criteria,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_first_usable_exit_criteria),
        s_stage_first_usable_blocked_by,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_first_usable_blocked_by),
        s_stage_first_usable_promotions,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_first_usable_promotions)
    },
    {
        HALA_SYMBOLIC_STAGE_ID_CROSS_MODULE,
        "resolve cross-module coupling with runtime, memory pool, tensor-sparse containers, scheduler and workspace surfaces",
        s_stage_cross_module_exit_criteria,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_cross_module_exit_criteria),
        s_stage_cross_module_blocked_by,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_cross_module_blocked_by),
        s_stage_cross_module_promotions,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_cross_module_promotions)
    },
    {
        HALA_SYMBOLIC_STAGE_ID_PERFORMANCE_CLOSURE,
        "review AVX2, AVX-512 and CUDA promotions strictly by end-to-end user-visible benefit",
        s_stage_performance_closure_exit_criteria,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_performance_closure_exit_criteria),
        s_stage_performance_closure_blocked_by,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_performance_closure_blocked_by),
        s_stage_performance_closure_promotions,
        HALA_SYMBOLIC_ARRAY_COUNT(s_stage_performance_closure_promotions)
    }
};

static const char* const s_first_usable_modeling_reusable_assets[] = {
    HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET_PATH,
    HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET_PATH
};

static const char* const s_first_usable_modeling_supporting_assets[] = {
    HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET_PATH,
    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET_PATH,
    HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET_PATH
};

static const char* const s_first_usable_parser_reusable_assets[] = {
    HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET_PATH,
    HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET_PATH
};

static const char* const s_first_usable_parser_supporting_assets[] = {
    HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET_PATH,
    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET_PATH,
    HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET_PATH
};

static const char* const s_first_usable_rule_reusable_assets[] = {
    HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET_PATH,
    HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET_PATH
};

static const char* const s_first_usable_rule_supporting_assets[] = {
    HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET_PATH,
    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET_PATH,
    HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET_PATH
};

static const hala_symbolic_first_usable_workflow_profile_t s_first_usable_workflow_profiles[] = {
    {
        "formal-modeling-domain-capability",
        "Formal Modeling Domain Capability",
        HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE,
        HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN,
        HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT,
        HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET_PATH,
        "teaching-shared-binomial",
        HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_ASSET_PATH,
        s_first_usable_modeling_reusable_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_modeling_reusable_assets),
        s_first_usable_modeling_supporting_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_modeling_supporting_assets),
        "promote when algorithm engineers complete modeling and domain-boundary tasks directly from the frozen result object package and workspace routing"
    },
    {
        "formal-parser-asset-load-capability",
        "Formal Parser Asset-Load Capability",
        HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE,
        HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD,
        HALA_SYMBOLIC_ASSET_PACKAGE_RULE_REWRITE_CACHE,
        HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET_PATH,
        "parser-research-piecewise",
        HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_ASSET_PATH,
        s_first_usable_parser_reusable_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_parser_reusable_assets),
        s_first_usable_parser_supporting_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_parser_supporting_assets),
        "promote when parser researchers load formulas and frozen rewrite-cache assets without temporary translation scripts"
    },
    {
        "formal-rule-strategy-capability",
        "Formal Rule Strategy Capability",
        HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE,
        HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY,
        HALA_SYMBOLIC_ASSET_PACKAGE_HYBRID_SAMPLE,
        HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET_PATH,
        "hybrid-symbolic-numeric-summation",
        HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_ASSET_PATH,
        s_first_usable_rule_reusable_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_rule_reusable_assets),
        s_first_usable_rule_supporting_assets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_rule_supporting_assets),
        "promote when rule-selection tasks reuse the hybrid symbolic-numeric package and workspace routing without per-task custom glue"
    }
};

static const hala_symbolic_acceptance_gate_t s_default_acceptance_gate = {
    "foundation-freeze-gate",
    0.85,
    0.90,
    0.70,
    16u,
    1u,
    1u
};

static const hala_symbolic_foundation_packet_t s_foundation_packet = {
    HALA_SYMBOLIC_FOUNDATION_PACKET_ID,
    HALA_SYMBOLIC_STAGE_FOUNDATION_FREEZE,
    s_frozen_objects,
    HALA_SYMBOLIC_ARRAY_COUNT(s_frozen_objects),
    s_public_capabilities,
    HALA_SYMBOLIC_ARRAY_COUNT(s_public_capabilities),
    s_internal_validation_capabilities,
    HALA_SYMBOLIC_ARRAY_COUNT(s_internal_validation_capabilities),
    s_runtime_alignment,
    HALA_SYMBOLIC_ARRAY_COUNT(s_runtime_alignment),
    s_integration_targets,
    HALA_SYMBOLIC_ARRAY_COUNT(s_integration_targets),
    s_reference_profiles,
    HALA_SYMBOLIC_ARRAY_COUNT(s_reference_profiles),
    &s_ir_descriptor,
    s_formal_objects,
    HALA_SYMBOLIC_ARRAY_COUNT(s_formal_objects),
    s_formal_asset_packs,
    HALA_SYMBOLIC_ARRAY_COUNT(s_formal_asset_packs),
    s_workflows,
    HALA_SYMBOLIC_ARRAY_COUNT(s_workflows),
    &s_default_acceptance_gate,
    s_acceptance_samples,
    HALA_SYMBOLIC_ARRAY_COUNT(s_acceptance_samples),
    s_template_assets,
    HALA_SYMBOLIC_ARRAY_COUNT(s_template_assets),
    s_hardware_paths,
    HALA_SYMBOLIC_ARRAY_COUNT(s_hardware_paths),
    s_external_bridges,
    HALA_SYMBOLIC_EXTERNAL_BRIDGE_COUNT,
    s_capability_commitments,
    HALA_SYMBOLIC_ARRAY_COUNT(s_capability_commitments),
    s_stage_milestones,
    HALA_SYMBOLIC_ARRAY_COUNT(s_stage_milestones),
    s_workspace_targets,
    HALA_SYMBOLIC_ARRAY_COUNT(s_workspace_targets),
    HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET_PATH
};

static double hala_symbolic_clamp_unit(double value) {
    if (value < 0.0) {
        return 0.0;
    }
    if (value > 1.0) {
        return 1.0;
    }
    return value;
}

static uint32_t hala_symbolic_next_power_of_two(uint32_t value) {
    uint32_t result = 1u;
    while (result < value) {
        result <<= 1u;
    }
    return result;
}

static const char* hala_symbolic_string_list_get(
    const char* const* values,
    uint32_t count,
    int32_t index)
{
    if (!values || index < 0 || (uint32_t)index >= count) {
        return (const char*)0;
    }
    return values[index];
}

static char* hala_symbolic_strdup_owned(const char* value)
{
    size_t length;
    char* copy;

    if (!value) {
        return (char*)0;
    }

    length = strlen(value);
    copy = (char*)hala_calloc(length + 1u, sizeof(char));
    if (!copy) {
        return (char*)0;
    }

    memcpy(copy, value, length + 1u);
    return copy;
}

static void hala_symbolic_owned_string_array_destroy(
    const char** values,
    uint32_t count)
{
    uint32_t i;

    if (!values) {
        return;
    }

    for (i = 0u; i < count; ++i) {
        hala_free((void*)values[i]);
    }
    hala_free((void*)values);
}

static hala_status_t hala_symbolic_dup_string_array(
    const char* const* values,
    uint32_t count,
    const char*** out_values)
{
    const char** copies;
    uint32_t i;

    if (!out_values) {
        return HALA_ERR_NULL_PTR;
    }

    *out_values = (const char**)0;
    if (count == 0u) {
        return HALA_OK;
    }
    if (!values) {
        return HALA_ERR_INVALID_ARG;
    }

    copies = (const char**)hala_calloc(count, sizeof(const char*));
    if (!copies) {
        return HALA_ERR_ALLOC;
    }

    for (i = 0u; i < count; ++i) {
        if (!values[i]) {
            hala_symbolic_owned_string_array_destroy(copies, count);
            return HALA_ERR_INVALID_ARG;
        }
        copies[i] = hala_symbolic_strdup_owned(values[i]);
        if (!copies[i]) {
            hala_symbolic_owned_string_array_destroy(copies, count);
            return HALA_ERR_ALLOC;
        }
    }

    *out_values = copies;
    return HALA_OK;
}

static hala_status_t hala_symbolic_dup_expr_string(
    const HalaSymExpr* expr,
    char** out_value)
{
    int required;
    char* text;
    int written;

    if (!out_value) {
        return HALA_ERR_NULL_PTR;
    }

    *out_value = (char*)0;
    if (!expr) {
        return HALA_SYMBOLIC_ERR_NULL_TREE;
    }

    required = hala_sym_to_string((HalaSymContext*)0, expr, (char*)0, 0);
    if (required < 0) {
        return HALA_SYMBOLIC_ERR_INVALID_TREE;
    }

    text = (char*)hala_calloc((size_t)required + 1u, sizeof(char));
    if (!text) {
        return HALA_ERR_ALLOC;
    }

    written = hala_sym_to_string((HalaSymContext*)0, expr, text, required + 1);
    if (written < 0) {
        hala_free(text);
        return HALA_SYMBOLIC_ERR_INVALID_TREE;
    }

    *out_value = text;
    return HALA_OK;
}

static hala_status_t hala_symbolic_dup_prefixed_string(
    const char* prefix,
    const char* value,
    char** out_value)
{
    size_t prefix_length;
    size_t value_length;
    char* text;

    if (!prefix || !out_value) {
        return HALA_ERR_NULL_PTR;
    }

    *out_value = (char*)0;
    if (!value) {
        return HALA_ERR_INVALID_ARG;
    }

    prefix_length = strlen(prefix);
    value_length = strlen(value);
    text = (char*)hala_calloc(prefix_length + value_length + 1u, sizeof(char));
    if (!text) {
        return HALA_ERR_ALLOC;
    }

    memcpy(text, prefix, prefix_length);
    memcpy(text + prefix_length, value, value_length + 1u);
    *out_value = text;
    return HALA_OK;
}

static hala_status_t hala_symbolic_dup_hex_key(
    const char* prefix,
    uint32_t value,
    char** out_value)
{
    char buffer[16];

    if (!out_value) {
        return HALA_ERR_NULL_PTR;
    }

    snprintf(buffer, sizeof(buffer), "%08x", value);
    return hala_symbolic_dup_prefixed_string(prefix, buffer, out_value);
}

static hala_status_t hala_symbolic_dup_u32_key(
    const char* prefix,
    uint32_t value,
    char** out_value)
{
    char buffer[32];

    if (!out_value) {
        return HALA_ERR_NULL_PTR;
    }

    snprintf(buffer, sizeof(buffer), "%u", value);
    return hala_symbolic_dup_prefixed_string(prefix, buffer, out_value);
}

static void hala_symbolic_numeric_binding_array_destroy(
    const char** names,
    double* values,
    uint32_t count)
{
    hala_symbolic_owned_string_array_destroy(names, count);
    hala_free(values);
}

static hala_status_t hala_symbolic_dup_numeric_binding_array(
    const char* const* names,
    const double* values,
    uint32_t count,
    const char*** out_names,
    double** out_values,
    uint32_t* out_count)
{
    hala_status_t status;
    double* copy_values;

    if (!out_names || !out_values || !out_count) {
        return HALA_ERR_NULL_PTR;
    }

    *out_names = (const char**)0;
    *out_values = (double*)0;
    *out_count = 0u;
    if (count == 0u) {
        return HALA_OK;
    }
    if (!names || !values) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_symbolic_dup_string_array(names, count, out_names);
    if (status != HALA_OK) {
        return status;
    }

    copy_values = (double*)hala_calloc(count, sizeof(double));
    if (!copy_values) {
        hala_symbolic_owned_string_array_destroy(*out_names, count);
        *out_names = (const char**)0;
        return HALA_ERR_ALLOC;
    }

    memcpy(copy_values, values, (size_t)count * sizeof(double));
    *out_values = copy_values;
    *out_count = count;
    return HALA_OK;
}

static hala_status_t hala_symbolic_default_sample_numeric_bindings(
    const hala_symbolic_acceptance_sample_t* sample,
    const char*** out_names,
    double** out_values,
    uint32_t* out_count)
{
    if (!out_names || !out_values || !out_count) {
        return HALA_ERR_NULL_PTR;
    }

    *out_names = (const char**)0;
    *out_values = (double*)0;
    *out_count = 0u;
    if (!sample) {
        return HALA_OK;
    }

    if (strcmp(sample->sample_name, "hybrid-symbolic-numeric-summation") != 0) {
        return HALA_OK;
    }

    return hala_symbolic_dup_numeric_binding_array(
        s_hybrid_sample_default_binding_names,
        s_hybrid_sample_default_binding_values,
        HALA_SYMBOLIC_ARRAY_COUNT(s_hybrid_sample_default_binding_names),
        out_names,
        out_values,
        out_count);
}

static bool hala_symbolic_double_to_int64_exact(double value, int64_t* out_value)
{
    double rounded;

    if (!out_value || !isfinite(value)) {
        return false;
    }

    rounded = value >= 0.0 ? floor(value + 0.5) : ceil(value - 0.5);
    if (fabs(value - rounded) > 1.0e-9) {
        return false;
    }
    if (rounded < (double)INT64_MIN || rounded > (double)INT64_MAX) {
        return false;
    }

    *out_value = (int64_t)rounded;
    return true;
}

static bool hala_symbolic_numeric_binding_lookup(
    const hala_symbolic_numeric_scope_t* scope,
    const char* const* binding_names,
    const double* binding_values,
    uint32_t binding_count,
    const char* name,
    double* out_value)
{
    const hala_symbolic_numeric_scope_t* cursor;
    uint32_t i;

    if (!name || !out_value) {
        return false;
    }

    for (cursor = scope; cursor; cursor = cursor->parent) {
        if (cursor->name && strcmp(cursor->name, name) == 0) {
            *out_value = cursor->value;
            return true;
        }
    }

    if (!binding_names || !binding_values) {
        return false;
    }

    for (i = 0u; i < binding_count; ++i) {
        if (binding_names[i] && strcmp(binding_names[i], name) == 0) {
            *out_value = binding_values[i];
            return true;
        }
    }

    return false;
}

static bool hala_symbolic_eval_numeric_preview(
    const HalaSymExpr* expr,
    const hala_symbolic_numeric_scope_t* scope,
    const char* const* binding_names,
    const double* binding_values,
    uint32_t binding_count,
    double* out_value)
{
    uint32_t i;
    double left;
    double right;

    if (!expr || !out_value) {
        return false;
    }

    switch (expr->tag) {
        case HALA_SYM_INTEGER:
            *out_value = (double)expr->data.ival;
            return isfinite(*out_value) ? true : false;

        case HALA_SYM_RATIONAL:
            if (expr->data.rational.den == 0) {
                return false;
            }
            *out_value = (double)expr->data.rational.num /
                         (double)expr->data.rational.den;
            return isfinite(*out_value) ? true : false;

        case HALA_SYM_FLOAT:
            *out_value = expr->data.fval;
            return isfinite(*out_value) ? true : false;

        case HALA_SYM_COMPLEX:
            if (expr->data.complex_value.im != 0.0) {
                return false;
            }
            *out_value = expr->data.complex_value.re;
            return isfinite(*out_value) ? true : false;

        case HALA_SYM_SYMBOL:
            return hala_symbolic_numeric_binding_lookup(
                scope,
                binding_names,
                binding_values,
                binding_count,
                expr->data.symbol,
                out_value);

        case HALA_SYM_ADD:
            *out_value = 0.0;
            for (i = 0u; i < expr->child_count; ++i) {
                if (!hala_symbolic_eval_numeric_preview(
                        expr->children[i],
                        scope,
                        binding_names,
                        binding_values,
                        binding_count,
                        &left)) {
                    return false;
                }
                *out_value += left;
            }
            return isfinite(*out_value) ? true : false;

        case HALA_SYM_MUL:
            *out_value = 1.0;
            for (i = 0u; i < expr->child_count; ++i) {
                if (!hala_symbolic_eval_numeric_preview(
                        expr->children[i],
                        scope,
                        binding_names,
                        binding_values,
                        binding_count,
                        &left)) {
                    return false;
                }
                *out_value *= left;
            }
            return isfinite(*out_value) ? true : false;

        case HALA_SYM_POW:
            if (expr->child_count != 2u) {
                return false;
            }
            if (!hala_symbolic_eval_numeric_preview(
                    expr->children[0],
                    scope,
                    binding_names,
                    binding_values,
                    binding_count,
                    &left) ||
                !hala_symbolic_eval_numeric_preview(
                    expr->children[1],
                    scope,
                    binding_names,
                    binding_values,
                    binding_count,
                    &right)) {
                return false;
            }
            *out_value = pow(left, right);
            return isfinite(*out_value) ? true : false;

        case HALA_SYM_NEG:
            if (expr->child_count != 1u) {
                return false;
            }
            if (!hala_symbolic_eval_numeric_preview(
                    expr->children[0],
                    scope,
                    binding_names,
                    binding_values,
                    binding_count,
                    &left)) {
                return false;
            }
            *out_value = -left;
            return isfinite(*out_value) ? true : false;

        case HALA_SYM_SIN:
        case HALA_SYM_COS:
        case HALA_SYM_TAN:
        case HALA_SYM_EXP:
        case HALA_SYM_LOG:
        case HALA_SYM_LOG2:
        case HALA_SYM_LOG10:
        case HALA_SYM_SQRT:
        case HALA_SYM_CBRT:
        case HALA_SYM_ABS:
            if (expr->child_count != 1u) {
                return false;
            }
            if (!hala_symbolic_eval_numeric_preview(
                    expr->children[0],
                    scope,
                    binding_names,
                    binding_values,
                    binding_count,
                    &left)) {
                return false;
            }
            switch (expr->tag) {
                case HALA_SYM_SIN: *out_value = sin(left); break;
                case HALA_SYM_COS: *out_value = cos(left); break;
                case HALA_SYM_TAN: *out_value = tan(left); break;
                case HALA_SYM_EXP: *out_value = exp(left); break;
                case HALA_SYM_LOG: *out_value = log(left); break;
                case HALA_SYM_LOG2: *out_value = log(left) / log(2.0); break;
                case HALA_SYM_LOG10: *out_value = log10(left); break;
                case HALA_SYM_SQRT: *out_value = sqrt(left); break;
                case HALA_SYM_CBRT:
                    *out_value = left < 0.0
                        ? -pow(-left, 1.0 / 3.0)
                        : pow(left, 1.0 / 3.0);
                    break;
                case HALA_SYM_ABS: *out_value = fabs(left); break;
                default: return false;
            }
            return isfinite(*out_value) ? true : false;

        case HALA_SYM_SUM:
        case HALA_SYM_PRODUCT:
            if (expr->child_count != 4u ||
                !expr->children[1] ||
                expr->children[1]->tag != HALA_SYM_SYMBOL) {
                return false;
            }

            if (!hala_symbolic_eval_numeric_preview(
                    expr->children[2],
                    scope,
                    binding_names,
                    binding_values,
                    binding_count,
                    &left) ||
                !hala_symbolic_eval_numeric_preview(
                    expr->children[3],
                    scope,
                    binding_names,
                    binding_values,
                    binding_count,
                    &right)) {
                return false;
            }

            {
                int64_t lower_bound;
                int64_t upper_bound;
                int64_t cursor;

                if (!hala_symbolic_double_to_int64_exact(left, &lower_bound) ||
                    !hala_symbolic_double_to_int64_exact(right, &upper_bound)) {
                    return false;
                }
                if (upper_bound < lower_bound) {
                    *out_value = expr->tag == HALA_SYM_SUM ? 0.0 : 1.0;
                    return true;
                }
                if (((double)upper_bound - (double)lower_bound) > 1000000.0) {
                    return false;
                }

                *out_value = expr->tag == HALA_SYM_SUM ? 0.0 : 1.0;
                for (cursor = lower_bound; ; ++cursor) {
                    hala_symbolic_numeric_scope_t local_scope;

                    local_scope.name = expr->children[1]->data.symbol;
                    local_scope.value = (double)cursor;
                    local_scope.parent = scope;
                    if (!hala_symbolic_eval_numeric_preview(
                            expr->children[0],
                            &local_scope,
                            binding_names,
                            binding_values,
                            binding_count,
                            &left)) {
                        return false;
                    }

                    if (expr->tag == HALA_SYM_SUM) {
                        *out_value += left;
                    } else {
                        *out_value *= left;
                    }
                    if (!isfinite(*out_value) || cursor == upper_bound) {
                        break;
                    }
                }
                return isfinite(*out_value) ? true : false;
            }

        default:
            return false;
    }
}

HALA_EXPORT const char* hala_symbolic_commitment_level_name(
    hala_symbolic_commitment_level_t level)
{
    switch (level) {
        case HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE:
            return "public_mainline";
        case HALA_SYMBOLIC_COMMITMENT_INTERNAL_VALIDATION:
            return "internal_validation";
        default:
            return (const char*)0;
    }
}

HALA_EXPORT const char* hala_symbolic_stage_name(hala_symbolic_stage_t stage)
{
    switch (stage) {
        case HALA_SYMBOLIC_STAGE_ID_FOUNDATION_FREEZE:
            return HALA_SYMBOLIC_STAGE_FOUNDATION_FREEZE;
        case HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE:
            return HALA_SYMBOLIC_STAGE_FIRST_USABLE;
        case HALA_SYMBOLIC_STAGE_ID_CROSS_MODULE:
            return HALA_SYMBOLIC_STAGE_CROSS_MODULE;
        case HALA_SYMBOLIC_STAGE_ID_PERFORMANCE_CLOSURE:
            return HALA_SYMBOLIC_STAGE_PERFORMANCE_CLOSURE;
        default:
            return (const char*)0;
    }
}

HALA_EXPORT const char* hala_symbolic_delivery_category_name(
    hala_symbolic_delivery_category_t category)
{
    switch (category) {
        case HALA_SYMBOLIC_DELIVERY_CATEGORY_FUNCTIONALITY:
            return "functionality";
        case HALA_SYMBOLIC_DELIVERY_CATEGORY_PERFORMANCE:
            return "performance";
        case HALA_SYMBOLIC_DELIVERY_CATEGORY_DIAGNOSTICS:
            return "diagnostics";
        case HALA_SYMBOLIC_DELIVERY_CATEGORY_DOCUMENTATION:
            return "documentation";
        case HALA_SYMBOLIC_DELIVERY_CATEGORY_TEMPLATES:
            return "templates";
        case HALA_SYMBOLIC_DELIVERY_CATEGORY_PUBLIC_SAMPLES:
            return "public_samples";
        default:
            return (const char*)0;
    }
}

HALA_EXPORT int32_t hala_symbolic_status_descriptor_count(void)
{
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_status_descriptors);
}

HALA_EXPORT const hala_symbolic_status_descriptor_t* hala_symbolic_status_descriptor_get(
    int32_t index)
{
    if (index < 0 ||
        (uint32_t)index >= HALA_SYMBOLIC_ARRAY_COUNT(s_status_descriptors)) {
        return (const hala_symbolic_status_descriptor_t*)0;
    }
    return &s_status_descriptors[index];
}

HALA_EXPORT const hala_symbolic_status_descriptor_t* hala_symbolic_status_descriptor_find(
    hala_status_t status_code)
{
    uint32_t i;

    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_status_descriptors); ++i) {
        if (s_status_descriptors[i].status_code == status_code) {
            return &s_status_descriptors[i];
        }
    }

    return (const hala_symbolic_status_descriptor_t*)0;
}

HALA_EXPORT const char* hala_symbolic_status_name(hala_status_t status_code)
{
    const hala_symbolic_status_descriptor_t* descriptor =
        hala_symbolic_status_descriptor_find(status_code);
    return descriptor ? descriptor->status_name : (const char*)0;
}

HALA_EXPORT const char* hala_symbolic_status_diagnostic_tag(
    hala_status_t status_code)
{
    const hala_symbolic_status_descriptor_t* descriptor =
        hala_symbolic_status_descriptor_find(status_code);
    return descriptor ? descriptor->diagnostic_tag : (const char*)0;
}

HALA_EXPORT const char* hala_symbolic_status_message(hala_status_t status_code)
{
    const hala_symbolic_status_descriptor_t* descriptor =
        hala_symbolic_status_descriptor_find(status_code);
    return descriptor ? descriptor->default_message : (const char*)0;
}

static uint32_t hala_symbolic_workflow_mask_contains(
    uint32_t workflow_mask,
    hala_symbolic_workflow_kind_t workflow_kind)
{
    if ((uint32_t)workflow_kind >= HALA_SYMBOLIC_WORKFLOW_COUNT) {
        return 0u;
    }
    return (workflow_mask & HALA_SYMBOLIC_WORKFLOW_MASK(workflow_kind)) != 0u;
}

static uint32_t hala_symbolic_tag_is_reserved(HalaSymTag tag) {
    const char* tag_name = hala_sym_tag_name(tag);
    return (tag_name && strncmp(tag_name, "RESERVED_", 9u) == 0) ? 1u : 0u;
}

static const char* hala_symbolic_tag_family(HalaSymTag tag) {
    if (hala_symbolic_tag_is_reserved(tag) != 0u) {
        return "reserved";
    }

    switch (tag) {
        case HALA_SYM_INTEGER:
        case HALA_SYM_RATIONAL:
        case HALA_SYM_FLOAT:
        case HALA_SYM_COMPLEX:
        case HALA_SYM_SYMBOL:
        case HALA_SYM_STRING:
        case HALA_SYM_BOOLEAN:
        case HALA_SYM_UNDEFINED:
            return "atom";
        case HALA_SYM_ADD:
        case HALA_SYM_MUL:
        case HALA_SYM_POW:
        case HALA_SYM_NEG:
            return "arithmetic";
        case HALA_SYM_EQ:
        case HALA_SYM_NE:
        case HALA_SYM_LT:
        case HALA_SYM_LE:
        case HALA_SYM_GT:
        case HALA_SYM_GE:
            return "relation";
        case HALA_SYM_AND:
        case HALA_SYM_OR:
        case HALA_SYM_NOT:
        case HALA_SYM_IMPLIES:
            return "logic";
        case HALA_SYM_FUNC_CALL:
        case HALA_SYM_SIN:
        case HALA_SYM_COS:
        case HALA_SYM_TAN:
        case HALA_SYM_ASIN:
        case HALA_SYM_ACOS:
        case HALA_SYM_ATAN:
        case HALA_SYM_SINH:
        case HALA_SYM_COSH:
        case HALA_SYM_TANH:
        case HALA_SYM_EXP:
        case HALA_SYM_LOG:
        case HALA_SYM_LOG2:
        case HALA_SYM_LOG10:
        case HALA_SYM_SQRT:
        case HALA_SYM_CBRT:
        case HALA_SYM_ABS:
        case HALA_SYM_SIGN:
        case HALA_SYM_FLOOR:
        case HALA_SYM_CEIL:
        case HALA_SYM_ROUND:
            return "function";
        case HALA_SYM_DERIVATIVE:
        case HALA_SYM_INTEGRAL:
        case HALA_SYM_LIMIT:
        case HALA_SYM_SUM:
        case HALA_SYM_PRODUCT:
            return "calculus";
        case HALA_SYM_LIST:
        case HALA_SYM_SET:
        case HALA_SYM_TUPLE:
        case HALA_SYM_RANGE:
        case HALA_SYM_MATRIX:
        case HALA_SYM_VECTOR:
        case HALA_SYM_SEQUENCE:
        case HALA_SYM_COMPOUND:
            return "collection";
        case HALA_SYM_EQUATION:
        case HALA_SYM_INEQUALITY:
            return "relation";
        case HALA_SYM_ASSIGN:
        case HALA_SYM_RULE:
        case HALA_SYM_RULE_DELAYED:
            return "rewrite";
        case HALA_SYM_PATTERN:
        case HALA_SYM_PATTERN_TEST:
        case HALA_SYM_BLANK:
        case HALA_SYM_BLANK_SEQ:
        case HALA_SYM_BLANK_NULL_SEQ:
            return "pattern";
        case HALA_SYM_PIECEWISE:
        case HALA_SYM_CONDITIONAL:
        case HALA_SYM_LAMBDA:
            return "control";
        default:
            return "other";
    }
}

static void hala_symbolic_tag_arity(HalaSymTag tag, int32_t* min_arity, int32_t* max_arity) {
    *min_arity = 0;
    *max_arity = 0;

    if (hala_symbolic_tag_is_reserved(tag) != 0u) {
        return;
    }

    switch (tag) {
        case HALA_SYM_INTEGER:
        case HALA_SYM_RATIONAL:
        case HALA_SYM_FLOAT:
        case HALA_SYM_COMPLEX:
        case HALA_SYM_SYMBOL:
        case HALA_SYM_STRING:
        case HALA_SYM_BOOLEAN:
        case HALA_SYM_UNDEFINED:
            return;
        case HALA_SYM_ADD:
        case HALA_SYM_MUL:
        case HALA_SYM_LIST:
        case HALA_SYM_SET:
        case HALA_SYM_TUPLE:
        case HALA_SYM_SEQUENCE:
        case HALA_SYM_COMPOUND:
            *min_arity = (tag == HALA_SYM_ADD || tag == HALA_SYM_MUL) ? 2 : 0;
            *max_arity = HALA_SYMBOLIC_TAG_ARITY_VARIADIC;
            return;
        case HALA_SYM_AND:
        case HALA_SYM_OR:
            *min_arity = 2;
            *max_arity = HALA_SYMBOLIC_TAG_ARITY_VARIADIC;
            return;
        case HALA_SYM_NEG:
        case HALA_SYM_NOT:
        case HALA_SYM_SIN:
        case HALA_SYM_COS:
        case HALA_SYM_TAN:
        case HALA_SYM_ASIN:
        case HALA_SYM_ACOS:
        case HALA_SYM_ATAN:
        case HALA_SYM_SINH:
        case HALA_SYM_COSH:
        case HALA_SYM_TANH:
        case HALA_SYM_EXP:
        case HALA_SYM_LOG:
        case HALA_SYM_LOG2:
        case HALA_SYM_LOG10:
        case HALA_SYM_SQRT:
        case HALA_SYM_CBRT:
        case HALA_SYM_ABS:
        case HALA_SYM_SIGN:
        case HALA_SYM_FLOOR:
        case HALA_SYM_CEIL:
        case HALA_SYM_ROUND:
        case HALA_SYM_BLANK:
        case HALA_SYM_BLANK_SEQ:
        case HALA_SYM_BLANK_NULL_SEQ:
            *min_arity = 1;
            *max_arity = 1;
            return;
        case HALA_SYM_POW:
        case HALA_SYM_EQ:
        case HALA_SYM_NE:
        case HALA_SYM_LT:
        case HALA_SYM_LE:
        case HALA_SYM_GT:
        case HALA_SYM_GE:
        case HALA_SYM_IMPLIES:
        case HALA_SYM_RANGE:
        case HALA_SYM_EQUATION:
        case HALA_SYM_INEQUALITY:
        case HALA_SYM_ASSIGN:
        case HALA_SYM_RULE:
        case HALA_SYM_RULE_DELAYED:
        case HALA_SYM_PATTERN:
        case HALA_SYM_PATTERN_TEST:
        case HALA_SYM_CONDITIONAL:
        case HALA_SYM_LAMBDA:
            *min_arity = 2;
            *max_arity = 2;
            return;
        case HALA_SYM_FUNC_CALL:
            *min_arity = 1;
            *max_arity = HALA_SYMBOLIC_TAG_ARITY_VARIADIC;
            return;
        case HALA_SYM_DERIVATIVE:
        case HALA_SYM_LIMIT:
            *min_arity = 2;
            *max_arity = 3;
            return;
        case HALA_SYM_INTEGRAL:
        case HALA_SYM_SUM:
        case HALA_SYM_PRODUCT:
            *min_arity = 2;
            *max_arity = 4;
            return;
        case HALA_SYM_MATRIX:
        case HALA_SYM_VECTOR:
        case HALA_SYM_PIECEWISE:
            *min_arity = 1;
            *max_arity = HALA_SYMBOLIC_TAG_ARITY_VARIADIC;
            return;
        default:
            *min_arity = 0;
            *max_arity = 0;
            return;
    }
}

static uint32_t hala_symbolic_tag_properties(HalaSymTag tag) {
    uint32_t properties = HALA_SYMBOLIC_TAG_PROPERTY_PUBLIC;

    if ((int)tag >= (int)HALA_SYM_INTEGER && (int)tag <= (int)HALA_SYM_UNDEFINED) {
        properties |= HALA_SYMBOLIC_TAG_PROPERTY_ATOM;
    }
    if ((int)tag >= (int)HALA_SYM_INTEGER && (int)tag <= (int)HALA_SYM_COMPLEX) {
        properties |= HALA_SYMBOLIC_TAG_PROPERTY_NUMERIC;
    }

    switch (tag) {
        case HALA_SYM_ADD:
        case HALA_SYM_MUL:
            properties |= HALA_SYMBOLIC_TAG_PROPERTY_COMMUTATIVE |
                HALA_SYMBOLIC_TAG_PROPERTY_ASSOCIATIVE;
            break;
        case HALA_SYM_LIST:
        case HALA_SYM_SET:
        case HALA_SYM_TUPLE:
        case HALA_SYM_RANGE:
        case HALA_SYM_MATRIX:
        case HALA_SYM_VECTOR:
        case HALA_SYM_SEQUENCE:
        case HALA_SYM_COMPOUND:
            properties |= HALA_SYMBOLIC_TAG_PROPERTY_COLLECTION;
            break;
        case HALA_SYM_PATTERN:
        case HALA_SYM_PATTERN_TEST:
        case HALA_SYM_BLANK:
        case HALA_SYM_BLANK_SEQ:
        case HALA_SYM_BLANK_NULL_SEQ:
            properties |= HALA_SYMBOLIC_TAG_PROPERTY_PATTERN;
            break;
        case HALA_SYM_DERIVATIVE:
        case HALA_SYM_INTEGRAL:
        case HALA_SYM_LIMIT:
        case HALA_SYM_SUM:
        case HALA_SYM_PRODUCT:
            properties |= HALA_SYMBOLIC_TAG_PROPERTY_CALCULUS;
            break;
        case HALA_SYM_EQ:
        case HALA_SYM_NE:
        case HALA_SYM_LT:
        case HALA_SYM_LE:
        case HALA_SYM_GT:
        case HALA_SYM_GE:
        case HALA_SYM_EQUATION:
        case HALA_SYM_INEQUALITY:
            properties |= HALA_SYMBOLIC_TAG_PROPERTY_RELATION;
            break;
        case HALA_SYM_AND:
        case HALA_SYM_OR:
        case HALA_SYM_NOT:
        case HALA_SYM_IMPLIES:
            properties |= HALA_SYMBOLIC_TAG_PROPERTY_LOGIC;
            break;
        case HALA_SYM_ASSIGN:
        case HALA_SYM_RULE:
        case HALA_SYM_RULE_DELAYED:
            properties |= HALA_SYMBOLIC_TAG_PROPERTY_REWRITE;
            break;
        case HALA_SYM_FUNC_CALL:
        case HALA_SYM_SIN:
        case HALA_SYM_COS:
        case HALA_SYM_TAN:
        case HALA_SYM_ASIN:
        case HALA_SYM_ACOS:
        case HALA_SYM_ATAN:
        case HALA_SYM_SINH:
        case HALA_SYM_COSH:
        case HALA_SYM_TANH:
        case HALA_SYM_EXP:
        case HALA_SYM_LOG:
        case HALA_SYM_LOG2:
        case HALA_SYM_LOG10:
        case HALA_SYM_SQRT:
        case HALA_SYM_CBRT:
        case HALA_SYM_ABS:
        case HALA_SYM_SIGN:
        case HALA_SYM_FLOOR:
        case HALA_SYM_CEIL:
        case HALA_SYM_ROUND:
            properties |= HALA_SYMBOLIC_TAG_PROPERTY_CALLABLE;
            break;
        case HALA_SYM_PIECEWISE:
        case HALA_SYM_CONDITIONAL:
        case HALA_SYM_LAMBDA:
            properties |= HALA_SYMBOLIC_TAG_PROPERTY_CONTROL;
            break;
        default:
            break;
    }

    return properties;
}

static void hala_symbolic_node_tag_table_prepare(void) {
    uint32_t index;
    if (s_node_tag_table_ready) {
        return;
    }

    for (index = 0; index < HALA_SYM_TAG_COUNT; ++index) {
        int32_t min_arity = 0;
        int32_t max_arity = 0;
        HalaSymTag tag = (HalaSymTag)index;

        hala_symbolic_tag_arity(tag, &min_arity, &max_arity);

        s_node_tag_table[index].tag = tag;
        s_node_tag_table[index].tag_name = hala_sym_tag_name(tag);
        s_node_tag_table[index].family_name = hala_symbolic_tag_family(tag);
        s_node_tag_table[index].min_arity = min_arity;
        s_node_tag_table[index].max_arity = max_arity;
        s_node_tag_table[index].property_flags = hala_symbolic_tag_properties(tag);
    }

    s_node_tag_table_ready = 1;
}

static uint32_t hala_symbolic_scan_expr(
    const HalaSymExpr* expr,
    uint32_t depth,
    hala_symbolic_metrics_t* metrics)
{
    uint32_t subtree_node_count = 1u;
    uint32_t child_index;
    const hala_symbolic_node_tag_table_entry_t* tag_entry;

    if (!expr || !metrics) {
        return 0u;
    }

    metrics->node_count++;
    metrics->accumulated_flags |= expr->flags;
    if (depth > metrics->max_depth) {
        metrics->max_depth = depth;
    }

    if (expr->tag == HALA_SYM_SYMBOL) {
        metrics->symbol_node_count++;
    }
    if (expr->tag == HALA_SYM_UNDEFINED) {
        metrics->undefined_node_count++;
    }
    if (expr->child_count == 0u && hala_sym_is_number(expr)) {
        metrics->numeric_leaf_count++;
    }

    if ((expr->tag == HALA_SYM_FLOAT && !isfinite(expr->data.fval)) ||
        (expr->tag == HALA_SYM_COMPLEX &&
            (!isfinite(expr->data.complex_value.re) || !isfinite(expr->data.complex_value.im)))) {
        metrics->nonfinite_numeric_count++;
    }

    hala_symbolic_node_tag_table_prepare();
    tag_entry = hala_symbolic_node_tag_table_find(expr->tag);
    if (!tag_entry) {
        metrics->validation_issue_count++;
    } else {
        if ((int32_t)expr->child_count < tag_entry->min_arity) {
            metrics->validation_issue_count++;
        }
        if (tag_entry->max_arity != HALA_SYMBOLIC_TAG_ARITY_VARIADIC &&
            (int32_t)expr->child_count > tag_entry->max_arity) {
            metrics->validation_issue_count++;
        }
        if (tag_entry->property_flags & HALA_SYMBOLIC_TAG_PROPERTY_CALLABLE) {
            metrics->function_node_count++;
        }
    }

    metrics->edge_count += expr->child_count;
    for (child_index = 0u; child_index < expr->child_count; ++child_index) {
        if (!expr->children || !expr->children[child_index]) {
            metrics->validation_issue_count++;
            continue;
        }
        subtree_node_count += hala_symbolic_scan_expr(
            expr->children[child_index],
            depth + 1u,
            metrics);
    }

    return subtree_node_count;
}

static uint32_t hala_symbolic_index_bucket_mask(
    const hala_symbolic_shared_subexpression_index_t* index)
{
    return index->bucket_capacity - 1u;
}

static void hala_symbolic_index_reset_buckets(
    hala_symbolic_shared_subexpression_index_t* index)
{
    uint32_t i;
    for (i = 0u; i < index->bucket_capacity; ++i) {
        index->bucket_to_entry[i] = -1;
    }
}

static hala_status_t hala_symbolic_index_allocate(
    hala_symbolic_shared_subexpression_index_t* index,
    uint32_t entry_capacity)
{
    uint32_t bucket_capacity;

    if (!index || entry_capacity == 0u) {
        return HALA_SYMBOLIC_ERR_INDEX_BUILD;
    }

    bucket_capacity = hala_symbolic_next_power_of_two(entry_capacity * 2u);
    if (bucket_capacity < 8u) {
        bucket_capacity = 8u;
    }

    index->entries = (hala_symbolic_shared_subexpression_entry_t*)hala_calloc(
        entry_capacity,
        sizeof(hala_symbolic_shared_subexpression_entry_t));
    if (!index->entries) {
        return HALA_ERR_ALLOC;
    }

    index->bucket_to_entry = (int32_t*)hala_calloc(bucket_capacity, sizeof(int32_t));
    if (!index->bucket_to_entry) {
        hala_free(index->entries);
        index->entries = (hala_symbolic_shared_subexpression_entry_t*)0;
        return HALA_ERR_ALLOC;
    }

    index->entry_capacity = entry_capacity;
    index->bucket_capacity = bucket_capacity;
    hala_symbolic_index_reset_buckets(index);
    return HALA_OK;
}

static hala_symbolic_shared_subexpression_entry_t* hala_symbolic_index_insert_or_find(
    hala_symbolic_shared_subexpression_index_t* index,
    const HalaSymExpr* expr,
    uint32_t subtree_node_count,
    uint32_t first_postorder_index)
{
    uint32_t hash;
    uint32_t slot;
    uint32_t probe_distance = 0u;
    int32_t entry_index;

    if (!index || !expr || !index->entries || !index->bucket_to_entry || index->bucket_capacity == 0u) {
        return (hala_symbolic_shared_subexpression_entry_t*)0;
    }

    hash = hala_sym_hash((HalaSymExpr*)expr);
    slot = hash & hala_symbolic_index_bucket_mask(index);

    for (;;) {
        entry_index = index->bucket_to_entry[slot];
        if (entry_index < 0) {
            hala_symbolic_shared_subexpression_entry_t* entry;
            if (index->entry_count >= index->entry_capacity) {
                return (hala_symbolic_shared_subexpression_entry_t*)0;
            }

            entry = &index->entries[index->entry_count];
            entry->expr = expr;
            entry->structural_hash = hash;
            entry->occurrence_count = 1u;
            entry->subtree_node_count = subtree_node_count;
            entry->first_postorder_index = first_postorder_index;
            index->bucket_to_entry[slot] = (int32_t)index->entry_count;
            index->entry_count++;
            index->total_occurrences++;
            if (probe_distance > index->max_probe_distance) {
                index->max_probe_distance = probe_distance;
            }
            return entry;
        }

        if (index->entries[entry_index].structural_hash == hash &&
            hala_sym_equal((const HalaSymExpr*)index->entries[entry_index].expr, expr)) {
            hala_symbolic_shared_subexpression_entry_t* entry = &index->entries[entry_index];
            entry->occurrence_count++;
            index->total_occurrences++;
            if (entry->occurrence_count == 2u) {
                index->shared_entry_count++;
            }
            if (probe_distance > index->max_probe_distance) {
                index->max_probe_distance = probe_distance;
            }
            return entry;
        }

        slot = (slot + 1u) & hala_symbolic_index_bucket_mask(index);
        probe_distance++;
        if (probe_distance >= index->bucket_capacity) {
            return (hala_symbolic_shared_subexpression_entry_t*)0;
        }
    }
}

static uint32_t hala_symbolic_index_build_recursive(
    hala_symbolic_index_build_t* build,
    const HalaSymExpr* expr)
{
    uint32_t subtree_node_count = 1u;
    uint32_t child_index;

    if (!build || !expr || build->status != HALA_OK) {
        return 0u;
    }

    for (child_index = 0u; child_index < expr->child_count; ++child_index) {
        if (!expr->children || !expr->children[child_index]) {
            build->status = HALA_SYMBOLIC_ERR_INVALID_TREE;
            return 0u;
        }
        subtree_node_count += hala_symbolic_index_build_recursive(
            build,
            expr->children[child_index]);
        if (build->status != HALA_OK) {
            return 0u;
        }
    }

    if (!hala_symbolic_index_insert_or_find(
            build->index,
            expr,
            subtree_node_count,
            build->postorder_index)) {
        build->status = HALA_SYMBOLIC_ERR_INDEX_BUILD;
        return 0u;
    }

    build->postorder_index++;
    return subtree_node_count;
}

static void hala_symbolic_expression_object_zero(hala_symbolic_expression_object_t* out) {
    memset(out, 0, sizeof(*out));
    out->object_name = "expression-object";
    out->node_tag_table_name = "node-tag-table";
    out->shared_subexpression_index_name = "shared-subexpression-index";
    out->ir_version_name = s_ir_descriptor.object_name;
}

HALA_EXPORT const hala_symbolic_ir_version_descriptor_t* hala_symbolic_ir_version_descriptor_get(void) {
    return &s_ir_descriptor;
}

HALA_EXPORT int32_t hala_symbolic_node_tag_table_count(void) {
    return HALA_SYM_TAG_COUNT;
}

HALA_EXPORT const hala_symbolic_node_tag_table_entry_t* hala_symbolic_node_tag_table_get(int32_t index) {
    hala_symbolic_node_tag_table_prepare();
    if (index < 0 || index >= HALA_SYM_TAG_COUNT) {
        return (const hala_symbolic_node_tag_table_entry_t*)0;
    }
    return &s_node_tag_table[index];
}

HALA_EXPORT const hala_symbolic_node_tag_table_entry_t* hala_symbolic_node_tag_table_find(HalaSymTag tag) {
    hala_symbolic_node_tag_table_prepare();
    if ((int32_t)tag < 0 || (int32_t)tag >= HALA_SYM_TAG_COUNT) {
        return (const hala_symbolic_node_tag_table_entry_t*)0;
    }
    return &s_node_tag_table[(int32_t)tag];
}

HALA_EXPORT hala_status_t hala_symbolic_expression_object_init(
    hala_symbolic_expression_object_t* out,
    const HalaSymExpr* root)
{
    hala_symbolic_metrics_t metrics;
    hala_symbolic_shared_subexpression_index_t index;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_expression_object_zero(out);
    if (!root) {
        out->status = HALA_SYMBOLIC_ERR_NULL_TREE;
        return out->status;
    }

    memset(&metrics, 0, sizeof(metrics));
    hala_symbolic_scan_expr(root, 1u, &metrics);

    out->root = root;
    out->root_tag = root->tag;
    out->ir_version = HALA_SYM_IR_VERSION;
    out->structural_hash = hala_sym_hash((HalaSymExpr*)root);
    out->node_count = metrics.node_count;
    out->edge_count = metrics.edge_count;
    out->max_depth = metrics.max_depth;
    out->symbol_node_count = metrics.symbol_node_count;
    out->numeric_leaf_count = metrics.numeric_leaf_count;
    out->function_node_count = metrics.function_node_count;
    out->validation_issue_count = metrics.validation_issue_count;
    out->undefined_node_count = metrics.undefined_node_count;
    out->nonfinite_numeric_count = metrics.nonfinite_numeric_count;
    out->accumulated_flags = metrics.accumulated_flags;

    if (hala_symbolic_shared_subexpression_index_init(&index) == HALA_OK &&
        hala_symbolic_shared_subexpression_index_build(&index, root) == HALA_OK) {
        out->repeated_subexpression_count = index.shared_entry_count;
        out->repeated_occurrence_count = index.total_occurrences - index.entry_count;
        hala_symbolic_shared_subexpression_index_destroy(&index);
    } else {
        out->repeated_subexpression_count = 0u;
        out->repeated_occurrence_count = 0u;
        hala_symbolic_shared_subexpression_index_destroy(&index);
    }

    if (!hala_symbolic_node_tag_table_find(root->tag) ||
        root->tag == HALA_SYM_UNDEFINED ||
        out->validation_issue_count > 0u) {
        out->status = HALA_SYMBOLIC_ERR_INVALID_TREE;
    } else {
        out->status = HALA_OK;
    }

    return out->status;
}

HALA_EXPORT hala_status_t hala_symbolic_shared_subexpression_index_init(
    hala_symbolic_shared_subexpression_index_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out, 0, sizeof(*out));
    out->status = HALA_OK;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_shared_subexpression_index_build(
    hala_symbolic_shared_subexpression_index_t* out,
    const HalaSymExpr* root)
{
    hala_symbolic_metrics_t metrics;
    hala_symbolic_index_build_t build;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    memset(out, 0, sizeof(*out));
    hala_symbolic_shared_subexpression_index_init(out);

    if (!root) {
        out->status = HALA_SYMBOLIC_ERR_NULL_TREE;
        return out->status;
    }

    memset(&metrics, 0, sizeof(metrics));
    hala_symbolic_scan_expr(root, 1u, &metrics);
    if (metrics.node_count == 0u ||
        metrics.undefined_node_count > 0u ||
        metrics.validation_issue_count > 0u) {
        out->status = HALA_SYMBOLIC_ERR_INVALID_TREE;
        return out->status;
    }

    status = hala_symbolic_index_allocate(out, metrics.node_count);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    build.index = out;
    build.status = HALA_OK;
    build.postorder_index = 0u;
    hala_symbolic_index_build_recursive(&build, root);
    out->status = build.status;
    return out->status;
}

HALA_EXPORT void hala_symbolic_shared_subexpression_index_destroy(
    hala_symbolic_shared_subexpression_index_t* index)
{
    if (!index) {
        return;
    }
    hala_free(index->entries);
    hala_free(index->bucket_to_entry);
    memset(index, 0, sizeof(*index));
}

HALA_EXPORT const hala_symbolic_shared_subexpression_entry_t* hala_symbolic_shared_subexpression_index_get(
    const hala_symbolic_shared_subexpression_index_t* index,
    int32_t entry_index)
{
    if (!index || entry_index < 0 || (uint32_t)entry_index >= index->entry_count) {
        return (const hala_symbolic_shared_subexpression_entry_t*)0;
    }
    return &index->entries[entry_index];
}

HALA_EXPORT const hala_symbolic_shared_subexpression_entry_t* hala_symbolic_shared_subexpression_index_find(
    const hala_symbolic_shared_subexpression_index_t* index,
    const HalaSymExpr* expr)
{
    uint32_t hash;
    uint32_t slot;
    uint32_t probe_distance = 0u;
    int32_t entry_index;

    if (!index || !expr || !index->bucket_to_entry || index->bucket_capacity == 0u) {
        return (const hala_symbolic_shared_subexpression_entry_t*)0;
    }

    hash = hala_sym_hash((HalaSymExpr*)expr);
    slot = hash & (index->bucket_capacity - 1u);

    for (;;) {
        entry_index = index->bucket_to_entry[slot];
        if (entry_index < 0) {
            return (const hala_symbolic_shared_subexpression_entry_t*)0;
        }
        if (index->entries[entry_index].structural_hash == hash &&
            hala_sym_equal((const HalaSymExpr*)index->entries[entry_index].expr, expr)) {
            return &index->entries[entry_index];
        }
        slot = (slot + 1u) & (index->bucket_capacity - 1u);
        probe_distance++;
        if (probe_distance >= index->bucket_capacity) {
            return (const hala_symbolic_shared_subexpression_entry_t*)0;
        }
    }
}

static void hala_symbolic_result_object_package_zero(
    hala_symbolic_result_object_package_t* out)
{
    memset(out, 0, sizeof(*out));
    hala_symbolic_expression_object_zero(&out->expression_object);
    hala_symbolic_shared_subexpression_index_init(&out->shared_subexpression_index);
    hala_symbolic_node_tag_table_prepare();
    out->package_kind = HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT;
    out->asset_package = &s_asset_packages[HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT];
    out->formal_asset_pack = &s_formal_asset_packs[HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT];
    out->package_name = out->asset_package->package_name;
    out->asset_path = out->formal_asset_pack->asset_path;
    out->frozen_objects = s_frozen_objects;
    out->frozen_object_count = HALA_SYMBOLIC_ARRAY_COUNT(s_frozen_objects);
    out->node_tag_table = s_node_tag_table;
    out->node_tag_table_count = HALA_SYM_TAG_COUNT;
    out->ir_version_descriptor = &s_ir_descriptor;
    out->workspace_targets = s_workspace_targets;
    out->workspace_target_count = HALA_SYMBOLIC_ARRAY_COUNT(s_workspace_targets);
    out->status = HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_result_object_package_init(
    hala_symbolic_result_object_package_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_result_object_package_zero(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_result_object_package_build(
    hala_symbolic_result_object_package_t* out,
    const HalaSymExpr* root,
    const char* expression_text)
{
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_result_object_package_zero(out);
    if (!root) {
        out->status = HALA_SYMBOLIC_ERR_NULL_TREE;
        return out->status;
    }

    status = hala_symbolic_expression_object_init(&out->expression_object, root);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    status = hala_symbolic_shared_subexpression_index_build(
        &out->shared_subexpression_index,
        root);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    if (expression_text) {
        out->expression_text = hala_symbolic_strdup_owned(expression_text);
        if (!out->expression_text) {
            status = HALA_ERR_ALLOC;
            goto fail;
        }
    } else {
        status = hala_symbolic_dup_expr_string(root, &out->expression_text);
        if (status != HALA_OK) {
            goto fail;
        }
    }

    status = hala_symbolic_dup_expr_string(root, &out->normalized_expression_text);
    if (status != HALA_OK) {
        goto fail;
    }

    out->status = HALA_OK;
    return HALA_OK;

fail:
    hala_symbolic_result_object_package_destroy(out);
    hala_symbolic_result_object_package_zero(out);
    out->status = status;
    return status;
}

HALA_EXPORT void hala_symbolic_result_object_package_destroy(
    hala_symbolic_result_object_package_t* package)
{
    if (!package) {
        return;
    }

    hala_free(package->expression_text);
    hala_free(package->normalized_expression_text);
    hala_symbolic_shared_subexpression_index_destroy(
        &package->shared_subexpression_index);
    memset(package, 0, sizeof(*package));
}

static void hala_symbolic_rule_rewrite_cache_package_zero(
    hala_symbolic_rule_rewrite_cache_package_t* out)
{
    memset(out, 0, sizeof(*out));
    hala_symbolic_expression_object_zero(&out->expression_object);
    hala_symbolic_shared_subexpression_index_init(&out->shared_subexpression_index);
    hala_symbolic_node_tag_table_prepare();
    out->package_kind = HALA_SYMBOLIC_ASSET_PACKAGE_RULE_REWRITE_CACHE;
    out->asset_package = &s_asset_packages[HALA_SYMBOLIC_ASSET_PACKAGE_RULE_REWRITE_CACHE];
    out->formal_asset_pack = &s_formal_asset_packs[HALA_SYMBOLIC_ASSET_PACKAGE_RULE_REWRITE_CACHE];
    out->package_name = out->asset_package->package_name;
    out->asset_path = out->formal_asset_pack->asset_path;
    out->frozen_objects = s_frozen_objects;
    out->frozen_object_count = HALA_SYMBOLIC_ARRAY_COUNT(s_frozen_objects);
    out->node_tag_table = s_node_tag_table;
    out->node_tag_table_count = HALA_SYM_TAG_COUNT;
    out->ir_version_descriptor = &s_ir_descriptor;
    out->workspace_targets = s_workspace_targets;
    out->workspace_target_count = HALA_SYMBOLIC_ARRAY_COUNT(s_workspace_targets);
    out->status = HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_rule_rewrite_cache_package_init(
    hala_symbolic_rule_rewrite_cache_package_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_rule_rewrite_cache_package_zero(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_rule_rewrite_cache_package_build(
    hala_symbolic_rule_rewrite_cache_package_t* out,
    const HalaSymExpr* root,
    const char* expression_text,
    const char* selected_strategy,
    const char* const* rewrite_rules,
    uint32_t rewrite_rule_count)
{
    const char* effective_strategy = selected_strategy;
    const char* const* effective_rules = rewrite_rules;
    uint32_t effective_rule_count = rewrite_rule_count;
    char* cache_key = (char*)0;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_rule_rewrite_cache_package_zero(out);
    if (!root) {
        out->status = HALA_SYMBOLIC_ERR_NULL_TREE;
        return out->status;
    }

    if (!effective_strategy || effective_strategy[0] == '\0') {
        effective_strategy = s_default_rewrite_strategy;
    }

    if (!effective_rules && effective_rule_count == 0u) {
        effective_rules = s_default_rewrite_rules;
        effective_rule_count = HALA_SYMBOLIC_ARRAY_COUNT(s_default_rewrite_rules);
    } else if (!effective_rules && effective_rule_count > 0u) {
        out->status = HALA_ERR_INVALID_ARG;
        return out->status;
    }

    status = hala_symbolic_expression_object_init(&out->expression_object, root);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    status = hala_symbolic_shared_subexpression_index_build(
        &out->shared_subexpression_index,
        root);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    if (expression_text) {
        out->expression_text = hala_symbolic_strdup_owned(expression_text);
        if (!out->expression_text) {
            status = HALA_ERR_ALLOC;
            goto fail;
        }
    } else {
        status = hala_symbolic_dup_expr_string(root, &out->expression_text);
        if (status != HALA_OK) {
            goto fail;
        }
    }

    status = hala_symbolic_dup_expr_string(root, &out->normalized_expression_text);
    if (status != HALA_OK) {
        goto fail;
    }

    out->selected_strategy = hala_symbolic_strdup_owned(effective_strategy);
    if (!out->selected_strategy) {
        status = HALA_ERR_ALLOC;
        goto fail;
    }

    status = hala_symbolic_dup_string_array(
        effective_rules,
        effective_rule_count,
        &out->rewrite_rules);
    if (status != HALA_OK) {
        goto fail;
    }
    out->rewrite_rule_count = effective_rule_count;

    out->reusable_cache_keys =
        (const char**)hala_calloc(3u, sizeof(const char*));
    if (!out->reusable_cache_keys) {
        status = HALA_ERR_ALLOC;
        goto fail;
    }
    out->reusable_cache_key_count = 3u;

    status = hala_symbolic_dup_hex_key(
        "expr:",
        out->expression_object.structural_hash,
        &cache_key);
    if (status != HALA_OK) {
        goto fail;
    }
    out->reusable_cache_keys[0] = cache_key;
    cache_key = (char*)0;

    status = hala_symbolic_dup_prefixed_string(
        "strategy:",
        out->selected_strategy,
        &cache_key);
    if (status != HALA_OK) {
        goto fail;
    }
    out->reusable_cache_keys[1] = cache_key;
    cache_key = (char*)0;

    status = hala_symbolic_dup_u32_key(
        "shared:",
        out->shared_subexpression_index.shared_entry_count,
        &cache_key);
    if (status != HALA_OK) {
        goto fail;
    }
    out->reusable_cache_keys[2] = cache_key;

    out->status = HALA_OK;
    return HALA_OK;

fail:
    hala_symbolic_rule_rewrite_cache_package_destroy(out);
    hala_symbolic_rule_rewrite_cache_package_zero(out);
    out->status = status;
    return status;
}

HALA_EXPORT void hala_symbolic_rule_rewrite_cache_package_destroy(
    hala_symbolic_rule_rewrite_cache_package_t* package)
{
    if (!package) {
        return;
    }

    hala_free(package->expression_text);
    hala_free(package->normalized_expression_text);
    hala_free(package->selected_strategy);
    hala_symbolic_owned_string_array_destroy(
        package->rewrite_rules,
        package->rewrite_rule_count);
    hala_symbolic_owned_string_array_destroy(
        package->reusable_cache_keys,
        package->reusable_cache_key_count);
    hala_symbolic_shared_subexpression_index_destroy(
        &package->shared_subexpression_index);
    memset(package, 0, sizeof(*package));
}

static void hala_symbolic_hybrid_sample_package_zero(
    hala_symbolic_hybrid_sample_package_t* out)
{
    memset(out, 0, sizeof(*out));
    hala_symbolic_expression_object_zero(&out->expression_object);
    hala_symbolic_shared_subexpression_index_init(&out->shared_subexpression_index);
    hala_symbolic_node_tag_table_prepare();
    out->package_kind = HALA_SYMBOLIC_ASSET_PACKAGE_HYBRID_SAMPLE;
    out->asset_package = &s_asset_packages[HALA_SYMBOLIC_ASSET_PACKAGE_HYBRID_SAMPLE];
    out->formal_asset_pack = &s_formal_asset_packs[HALA_SYMBOLIC_ASSET_PACKAGE_HYBRID_SAMPLE];
    out->package_name = out->asset_package->package_name;
    out->asset_path = out->formal_asset_pack->asset_path;
    out->frozen_objects = s_frozen_objects;
    out->frozen_object_count = HALA_SYMBOLIC_ARRAY_COUNT(s_frozen_objects);
    out->node_tag_table = s_node_tag_table;
    out->node_tag_table_count = HALA_SYM_TAG_COUNT;
    out->ir_version_descriptor = &s_ir_descriptor;
    out->workspace_targets = s_workspace_targets;
    out->workspace_target_count = HALA_SYMBOLIC_ARRAY_COUNT(s_workspace_targets);
    out->status = HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_hybrid_sample_package_init(
    hala_symbolic_hybrid_sample_package_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_hybrid_sample_package_zero(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_hybrid_sample_package_build(
    hala_symbolic_hybrid_sample_package_t* out,
    const HalaSymExpr* root,
    const char* expression_text,
    const char* sample_name,
    const char* const* numeric_binding_names,
    const double* numeric_binding_values,
    uint32_t numeric_binding_count)
{
    const hala_symbolic_acceptance_sample_t* sample = (const hala_symbolic_acceptance_sample_t*)0;
    const char** default_binding_names = (const char**)0;
    double* default_binding_values = (double*)0;
    uint32_t default_binding_count = 0u;
    const char* const* effective_binding_names = numeric_binding_names;
    const double* effective_binding_values = numeric_binding_values;
    uint32_t effective_binding_count = numeric_binding_count;
    double preview_value = 0.0;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_hybrid_sample_package_zero(out);
    if (!root) {
        out->status = HALA_SYMBOLIC_ERR_NULL_TREE;
        return out->status;
    }
    if (sample_name && sample_name[0] == '\0') {
        sample_name = (const char*)0;
    }
    if (numeric_binding_count > 0u &&
        (!numeric_binding_names || !numeric_binding_values)) {
        out->status = HALA_ERR_INVALID_ARG;
        return out->status;
    }

    if (sample_name) {
        sample = hala_symbolic_acceptance_sample_find(sample_name);
        if (!sample) {
            out->status = HALA_SYMBOLIC_ERR_ACCEPTANCE_SAMPLE;
            return out->status;
        }
    }

    status = hala_symbolic_expression_object_init(&out->expression_object, root);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    status = hala_symbolic_shared_subexpression_index_build(
        &out->shared_subexpression_index,
        root);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    if (expression_text) {
        out->expression_text = hala_symbolic_strdup_owned(expression_text);
        if (!out->expression_text) {
            status = HALA_ERR_ALLOC;
            goto fail;
        }
    } else {
        status = hala_symbolic_dup_expr_string(root, &out->expression_text);
        if (status != HALA_OK) {
            goto fail;
        }
    }

    status = hala_symbolic_dup_expr_string(root, &out->normalized_expression_text);
    if (status != HALA_OK) {
        goto fail;
    }

    if (effective_binding_count == 0u) {
        status = hala_symbolic_default_sample_numeric_bindings(
            sample,
            &default_binding_names,
            &default_binding_values,
            &default_binding_count);
        if (status != HALA_OK) {
            goto fail;
        }
        effective_binding_names = default_binding_names;
        effective_binding_values = default_binding_values;
        effective_binding_count = default_binding_count;
    }

    status = hala_symbolic_dup_numeric_binding_array(
        effective_binding_names,
        effective_binding_values,
        effective_binding_count,
        &out->numeric_binding_names,
        &out->numeric_binding_values,
        &out->numeric_binding_count);
    if (status != HALA_OK) {
        goto fail;
    }

    if (hala_symbolic_eval_numeric_preview(
            root,
            (const hala_symbolic_numeric_scope_t*)0,
            out->numeric_binding_names,
            out->numeric_binding_values,
            out->numeric_binding_count,
            &preview_value)) {
        out->has_numeric_preview = 1u;
        out->numeric_preview = preview_value;
    }

    out->acceptance_sample = sample;
    out->acceptance_sample_name = sample ? sample->sample_name : (const char*)0;

    hala_symbolic_numeric_binding_array_destroy(
        default_binding_names,
        default_binding_values,
        default_binding_count);
    out->status = HALA_OK;
    return HALA_OK;

fail:
    hala_symbolic_numeric_binding_array_destroy(
        default_binding_names,
        default_binding_values,
        default_binding_count);
    hala_symbolic_hybrid_sample_package_destroy(out);
    hala_symbolic_hybrid_sample_package_zero(out);
    out->status = status;
    return status;
}

HALA_EXPORT void hala_symbolic_hybrid_sample_package_destroy(
    hala_symbolic_hybrid_sample_package_t* package)
{
    if (!package) {
        return;
    }

    hala_free(package->expression_text);
    hala_free(package->normalized_expression_text);
    hala_symbolic_numeric_binding_array_destroy(
        package->numeric_binding_names,
        package->numeric_binding_values,
        package->numeric_binding_count);
    hala_symbolic_shared_subexpression_index_destroy(
        &package->shared_subexpression_index);
    memset(package, 0, sizeof(*package));
}

HALA_EXPORT int32_t hala_symbolic_workflow_contract_count(void) {
    return (int32_t)(sizeof(s_workflows) / sizeof(s_workflows[0]));
}

HALA_EXPORT const hala_symbolic_workflow_contract_t* hala_symbolic_workflow_contract_get(int32_t index) {
    if (index < 0 || index >= hala_symbolic_workflow_contract_count()) {
        return (const hala_symbolic_workflow_contract_t*)0;
    }
    return &s_workflows[index];
}

HALA_EXPORT const hala_symbolic_workflow_contract_t* hala_symbolic_workflow_contract_find(
    hala_symbolic_workflow_kind_t kind)
{
    int32_t i;
    for (i = 0; i < hala_symbolic_workflow_contract_count(); ++i) {
        if (s_workflows[i].kind == kind) {
            return &s_workflows[i];
        }
    }
    return (const hala_symbolic_workflow_contract_t*)0;
}

HALA_EXPORT int32_t hala_symbolic_asset_package_count(void) {
    return (int32_t)(sizeof(s_asset_packages) / sizeof(s_asset_packages[0]));
}

HALA_EXPORT const hala_symbolic_asset_package_t* hala_symbolic_asset_package_get(int32_t index) {
    if (index < 0 || index >= hala_symbolic_asset_package_count()) {
        return (const hala_symbolic_asset_package_t*)0;
    }
    return &s_asset_packages[index];
}

HALA_EXPORT const hala_symbolic_asset_package_t* hala_symbolic_asset_package_find(
    hala_symbolic_asset_package_kind_t kind)
{
    int32_t i;
    for (i = 0; i < hala_symbolic_asset_package_count(); ++i) {
        if (s_asset_packages[i].kind == kind) {
            return &s_asset_packages[i];
        }
    }
    return (const hala_symbolic_asset_package_t*)0;
}

HALA_EXPORT int32_t hala_symbolic_frozen_object_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_frozen_objects);
}

HALA_EXPORT const char* hala_symbolic_frozen_object_get(int32_t index) {
    return hala_symbolic_string_list_get(
        s_frozen_objects,
        HALA_SYMBOLIC_ARRAY_COUNT(s_frozen_objects),
        index);
}

HALA_EXPORT int32_t hala_symbolic_public_capability_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_public_capabilities);
}

HALA_EXPORT const char* hala_symbolic_public_capability_get(int32_t index) {
    return hala_symbolic_string_list_get(
        s_public_capabilities,
        HALA_SYMBOLIC_ARRAY_COUNT(s_public_capabilities),
        index);
}

HALA_EXPORT int32_t hala_symbolic_internal_validation_capability_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_internal_validation_capabilities);
}

HALA_EXPORT const char* hala_symbolic_internal_validation_capability_get(int32_t index) {
    return hala_symbolic_string_list_get(
        s_internal_validation_capabilities,
        HALA_SYMBOLIC_ARRAY_COUNT(s_internal_validation_capabilities),
        index);
}

HALA_EXPORT int32_t hala_symbolic_runtime_alignment_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_runtime_alignment);
}

HALA_EXPORT const char* hala_symbolic_runtime_alignment_get(int32_t index) {
    return hala_symbolic_string_list_get(
        s_runtime_alignment,
        HALA_SYMBOLIC_ARRAY_COUNT(s_runtime_alignment),
        index);
}

HALA_EXPORT int32_t hala_symbolic_integration_target_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_integration_targets);
}

HALA_EXPORT const char* hala_symbolic_integration_target_get(int32_t index) {
    return hala_symbolic_string_list_get(
        s_integration_targets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_integration_targets),
        index);
}

HALA_EXPORT int32_t hala_symbolic_reference_profile_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_reference_profiles);
}

HALA_EXPORT const char* hala_symbolic_reference_profile_get(int32_t index) {
    return hala_symbolic_string_list_get(
        s_reference_profiles,
        HALA_SYMBOLIC_ARRAY_COUNT(s_reference_profiles),
        index);
}

HALA_EXPORT int32_t hala_symbolic_formal_object_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_formal_objects);
}

HALA_EXPORT const hala_symbolic_formal_object_t* hala_symbolic_formal_object_get(int32_t index) {
    if (index < 0 || (uint32_t)index >= HALA_SYMBOLIC_ARRAY_COUNT(s_formal_objects)) {
        return (const hala_symbolic_formal_object_t*)0;
    }
    return &s_formal_objects[index];
}

HALA_EXPORT const hala_symbolic_formal_object_t* hala_symbolic_formal_object_find(
    const char* object_id)
{
    uint32_t i;
    if (!object_id) {
        return (const hala_symbolic_formal_object_t*)0;
    }
    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_formal_objects); ++i) {
        if (strcmp(s_formal_objects[i].object_id, object_id) == 0) {
            return &s_formal_objects[i];
        }
    }
    return (const hala_symbolic_formal_object_t*)0;
}

HALA_EXPORT int32_t hala_symbolic_formal_asset_pack_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_formal_asset_packs);
}

HALA_EXPORT const hala_symbolic_formal_asset_pack_t* hala_symbolic_formal_asset_pack_get(
    int32_t index)
{
    if (index < 0 || (uint32_t)index >= HALA_SYMBOLIC_ARRAY_COUNT(s_formal_asset_packs)) {
        return (const hala_symbolic_formal_asset_pack_t*)0;
    }
    return &s_formal_asset_packs[index];
}

HALA_EXPORT const hala_symbolic_formal_asset_pack_t* hala_symbolic_formal_asset_pack_find(
    hala_symbolic_asset_package_kind_t kind)
{
    uint32_t i;
    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_formal_asset_packs); ++i) {
        if (s_formal_asset_packs[i].kind == kind) {
            return &s_formal_asset_packs[i];
        }
    }
    return (const hala_symbolic_formal_asset_pack_t*)0;
}

HALA_EXPORT int32_t hala_symbolic_acceptance_sample_count(void) {
    return (int32_t)(sizeof(s_acceptance_samples) / sizeof(s_acceptance_samples[0]));
}

HALA_EXPORT const hala_symbolic_acceptance_sample_t* hala_symbolic_acceptance_sample_get(int32_t index) {
    if (index < 0 || index >= hala_symbolic_acceptance_sample_count()) {
        return (const hala_symbolic_acceptance_sample_t*)0;
    }
    return &s_acceptance_samples[index];
}

HALA_EXPORT const hala_symbolic_acceptance_sample_t* hala_symbolic_acceptance_sample_find(
    const char* sample_name)
{
    int32_t i;
    if (!sample_name) {
        return (const hala_symbolic_acceptance_sample_t*)0;
    }
    for (i = 0; i < hala_symbolic_acceptance_sample_count(); ++i) {
        if (strcmp(s_acceptance_samples[i].sample_name, sample_name) == 0) {
            return &s_acceptance_samples[i];
        }
    }
    return (const hala_symbolic_acceptance_sample_t*)0;
}

HALA_EXPORT hala_status_t hala_symbolic_acceptance_gate_default(
    hala_symbolic_acceptance_gate_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    *out = s_default_acceptance_gate;
    return HALA_OK;
}

static hala_status_t hala_symbolic_acceptance_report_build_internal(
    const hala_symbolic_expression_object_t* object,
    const hala_symbolic_shared_subexpression_index_t* index,
    const hala_symbolic_acceptance_gate_t* gate,
    const hala_symbolic_acceptance_sample_t* sample,
    hala_symbolic_acceptance_report_t* out)
{
    hala_symbolic_acceptance_gate_t local_gate;
    double functionality_score = 0.0;
    double stability_score = 1.0;
    double performance_score = 0.10;
    double functionality_floor;
    double stability_floor;
    double performance_floor;
    double shared_ratio = 0.0;
    const hala_symbolic_acceptance_gate_t* effective_gate = gate;

    if (!object || !out) {
        return HALA_ERR_NULL_PTR;
    }

    if (!effective_gate) {
        hala_symbolic_acceptance_gate_default(&local_gate);
        effective_gate = &local_gate;
    }

    memset(out, 0, sizeof(*out));
    functionality_floor = effective_gate->functionality_floor;
    stability_floor = effective_gate->stability_floor;
    performance_floor = effective_gate->performance_floor;

    if (sample) {
        if (sample->minimum_functionality_score > functionality_floor) {
            functionality_floor = sample->minimum_functionality_score;
        }
        if (sample->minimum_stability_score > stability_floor) {
            stability_floor = sample->minimum_stability_score;
        }
        if (sample->minimum_performance_score > performance_floor) {
            performance_floor = sample->minimum_performance_score;
        }
    }

    if (object->root) {
        functionality_score += 0.25;
    }
    if (object->node_count > 0u) {
        functionality_score += 0.20;
    }
    if (object->structural_hash != 0u) {
        functionality_score += 0.20;
    }
    if (hala_symbolic_node_tag_table_find(object->root_tag)) {
        functionality_score += 0.15;
    }
    if (index && index->entry_count > 0u) {
        functionality_score += 0.20;
    }

    if (object->status != HALA_OK) {
        stability_score -= 0.40;
    }
    if (object->validation_issue_count > 0u) {
        stability_score -= 0.25;
    }
    if (object->undefined_node_count > 0u) {
        stability_score -= 0.20;
    }
    if (object->nonfinite_numeric_count > 0u) {
        stability_score -= 0.15;
    }

    if (object->node_count > 0u) {
        performance_score += 0.20;
        if (object->repeated_occurrence_count > 0u) {
            shared_ratio = (double)object->repeated_occurrence_count / (double)object->node_count;
        }
        if (shared_ratio > 0.30) {
            shared_ratio = 0.30;
        }
        performance_score += shared_ratio;
        if (object->max_depth <= object->node_count) {
            performance_score += 0.10;
        }
    }
    if (index && index->entry_count > 0u) {
        performance_score += 0.20;
        if (index->bucket_capacity >= index->entry_count * 2u) {
            performance_score += 0.10;
        }
    }

    if (sample) {
        if (object->node_count < sample->minimum_node_count) {
            functionality_score -= 0.15;
        }
        if (object->repeated_subexpression_count <
            sample->minimum_shared_subexpression_count) {
            performance_score -= 0.15;
        }
    }

    out->functionality_score = hala_symbolic_clamp_unit(functionality_score);
    out->stability_score = hala_symbolic_clamp_unit(stability_score);
    out->performance_score = hala_symbolic_clamp_unit(performance_score);
    functionality_floor = hala_symbolic_clamp_unit(functionality_floor);
    stability_floor = hala_symbolic_clamp_unit(stability_floor);
    performance_floor = hala_symbolic_clamp_unit(performance_floor);
    out->functionality_pass = out->functionality_score >= functionality_floor ? 1u : 0u;
    out->stability_pass = out->stability_score >= stability_floor ? 1u : 0u;
    out->performance_pass = out->performance_score >= performance_floor ? 1u : 0u;
    out->status = HALA_OK;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_acceptance_report_build(
    const hala_symbolic_expression_object_t* object,
    const hala_symbolic_shared_subexpression_index_t* index,
    const hala_symbolic_acceptance_gate_t* gate,
    hala_symbolic_acceptance_report_t* out)
{
    return hala_symbolic_acceptance_report_build_internal(
        object,
        index,
        gate,
        (const hala_symbolic_acceptance_sample_t*)0,
        out);
}

HALA_EXPORT hala_status_t hala_symbolic_acceptance_report_build_for_sample(
    const hala_symbolic_expression_object_t* object,
    const hala_symbolic_shared_subexpression_index_t* index,
    const hala_symbolic_acceptance_gate_t* gate,
    const hala_symbolic_acceptance_sample_t* sample,
    hala_symbolic_acceptance_report_t* out)
{
    return hala_symbolic_acceptance_report_build_internal(
        object,
        index,
        gate,
        sample,
        out);
}

HALA_EXPORT int32_t hala_symbolic_hardware_path_count(void) {
    return (int32_t)(sizeof(s_hardware_paths) / sizeof(s_hardware_paths[0]));
}

HALA_EXPORT const hala_symbolic_hardware_path_t* hala_symbolic_hardware_path_get(int32_t index) {
    if (index < 0 || index >= hala_symbolic_hardware_path_count()) {
        return (const hala_symbolic_hardware_path_t*)0;
    }
    return &s_hardware_paths[index];
}

HALA_EXPORT const hala_symbolic_hardware_path_t* hala_symbolic_hardware_path_find(
    hala_symbolic_hardware_path_kind_t kind)
{
    int32_t i;
    for (i = 0; i < hala_symbolic_hardware_path_count(); ++i) {
        if (s_hardware_paths[i].kind == kind) {
            return &s_hardware_paths[i];
        }
    }
    return (const hala_symbolic_hardware_path_t*)0;
}

HALA_EXPORT int32_t hala_symbolic_template_asset_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_template_assets);
}

HALA_EXPORT const hala_symbolic_template_asset_t* hala_symbolic_template_asset_get(int32_t index) {
    if (index < 0 || (uint32_t)index >= HALA_SYMBOLIC_ARRAY_COUNT(s_template_assets)) {
        return (const hala_symbolic_template_asset_t*)0;
    }
    return &s_template_assets[index];
}

HALA_EXPORT const hala_symbolic_template_asset_t* hala_symbolic_template_asset_find(
    const char* asset_id)
{
    uint32_t i;
    if (!asset_id) {
        return (const hala_symbolic_template_asset_t*)0;
    }
    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_template_assets); ++i) {
        if (strcmp(s_template_assets[i].asset_id, asset_id) == 0) {
            return &s_template_assets[i];
        }
    }
    return (const hala_symbolic_template_asset_t*)0;
}

HALA_EXPORT int32_t hala_symbolic_external_bridge_count(void) {
    return (int32_t)HALA_SYMBOLIC_EXTERNAL_BRIDGE_COUNT;
}

HALA_EXPORT const hala_symbolic_external_bridge_t* hala_symbolic_external_bridge_get(int32_t index) {
    if (!s_external_bridges ||
        index < 0 ||
        (uint32_t)index >= HALA_SYMBOLIC_EXTERNAL_BRIDGE_COUNT) {
        return (const hala_symbolic_external_bridge_t*)0;
    }
    return &s_external_bridges[index];
}

HALA_EXPORT const hala_symbolic_external_bridge_t* hala_symbolic_external_bridge_find(
    const char* bridge_id)
{
    uint32_t i;

    if (!s_external_bridges || !bridge_id) {
        return (const hala_symbolic_external_bridge_t*)0;
    }

    for (i = 0u; i < HALA_SYMBOLIC_EXTERNAL_BRIDGE_COUNT; ++i) {
        const char* candidate_id = s_external_bridges[i].bridge_id;
        if (candidate_id && strcmp(candidate_id, bridge_id) == 0) {
            return &s_external_bridges[i];
        }
    }

    return (const hala_symbolic_external_bridge_t*)0;
}

HALA_EXPORT int32_t hala_symbolic_capability_commitment_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_capability_commitments);
}

HALA_EXPORT const hala_symbolic_capability_commitment_t* hala_symbolic_capability_commitment_get(
    int32_t index)
{
    if (index < 0 || (uint32_t)index >= HALA_SYMBOLIC_ARRAY_COUNT(s_capability_commitments)) {
        return (const hala_symbolic_capability_commitment_t*)0;
    }
    return &s_capability_commitments[index];
}

HALA_EXPORT const hala_symbolic_capability_commitment_t* hala_symbolic_capability_commitment_find(
    const char* capability_id)
{
    uint32_t i;
    if (!capability_id) {
        return (const hala_symbolic_capability_commitment_t*)0;
    }
    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_capability_commitments); ++i) {
        if (strcmp(s_capability_commitments[i].capability_id, capability_id) == 0) {
            return &s_capability_commitments[i];
        }
    }
    return (const hala_symbolic_capability_commitment_t*)0;
}

HALA_EXPORT int32_t hala_symbolic_stage_milestone_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_stage_milestones);
}

HALA_EXPORT const hala_symbolic_stage_milestone_t* hala_symbolic_stage_milestone_get(
    int32_t index)
{
    if (index < 0 || (uint32_t)index >= HALA_SYMBOLIC_ARRAY_COUNT(s_stage_milestones)) {
        return (const hala_symbolic_stage_milestone_t*)0;
    }
    return &s_stage_milestones[index];
}

HALA_EXPORT const hala_symbolic_stage_milestone_t* hala_symbolic_stage_milestone_find(
    hala_symbolic_stage_t stage)
{
    uint32_t i;
    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_stage_milestones); ++i) {
        if (s_stage_milestones[i].stage == stage) {
            return &s_stage_milestones[i];
        }
    }
    return (const hala_symbolic_stage_milestone_t*)0;
}

HALA_EXPORT int32_t hala_symbolic_first_usable_workflow_profile_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_workflow_profiles);
}

HALA_EXPORT const hala_symbolic_first_usable_workflow_profile_t* hala_symbolic_first_usable_workflow_profile_get(
    int32_t index)
{
    if (index < 0 ||
        (uint32_t)index >= HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_workflow_profiles)) {
        return (const hala_symbolic_first_usable_workflow_profile_t*)0;
    }
    return &s_first_usable_workflow_profiles[index];
}

HALA_EXPORT const hala_symbolic_first_usable_workflow_profile_t* hala_symbolic_first_usable_workflow_profile_find(
    const char* capability_id)
{
    uint32_t i;
    if (!capability_id) {
        return (const hala_symbolic_first_usable_workflow_profile_t*)0;
    }
    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_workflow_profiles); ++i) {
        if (strcmp(s_first_usable_workflow_profiles[i].capability_id, capability_id) == 0) {
            return &s_first_usable_workflow_profiles[i];
        }
    }
    return (const hala_symbolic_first_usable_workflow_profile_t*)0;
}

HALA_EXPORT const hala_symbolic_first_usable_workflow_profile_t* hala_symbolic_first_usable_workflow_profile_find_by_workflow(
    hala_symbolic_workflow_kind_t workflow_kind)
{
    uint32_t i;
    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_workflow_profiles); ++i) {
        if (s_first_usable_workflow_profiles[i].workflow_kind == workflow_kind) {
            return &s_first_usable_workflow_profiles[i];
        }
    }
    return (const hala_symbolic_first_usable_workflow_profile_t*)0;
}

HALA_EXPORT const char* hala_symbolic_first_usable_packet_asset_path(void) {
    return HALA_SYMBOLIC_FIRST_USABLE_PACKET_ASSET_PATH;
}

HALA_EXPORT const char* hala_symbolic_cross_module_packet_asset_path(void) {
    return HALA_SYMBOLIC_CROSS_MODULE_PACKET_ASSET_PATH;
}

HALA_EXPORT const char* hala_symbolic_performance_closure_packet_asset_path(void) {
    return HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ASSET_PATH;
}

HALA_EXPORT int32_t hala_symbolic_workspace_target_count(void) {
    return (int32_t)HALA_SYMBOLIC_ARRAY_COUNT(s_workspace_targets);
}

HALA_EXPORT const char* hala_symbolic_workspace_target_get(int32_t index) {
    return hala_symbolic_string_list_get(
        s_workspace_targets,
        HALA_SYMBOLIC_ARRAY_COUNT(s_workspace_targets),
        index);
}

HALA_EXPORT const char* hala_symbolic_foundation_delivery_audit_asset_path(void) {
    return HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET_PATH;
}

HALA_EXPORT const hala_symbolic_foundation_packet_t* hala_symbolic_foundation_packet_get(void) {
    return &s_foundation_packet;
}

static uint32_t hala_symbolic_acceptance_report_passed(
    const hala_symbolic_acceptance_report_t* report)
{
    if (!report) {
        return 0u;
    }
    return (report->functionality_pass != 0u &&
            report->stability_pass != 0u &&
            report->performance_pass != 0u)
        ? 1u
        : 0u;
}

static void hala_symbolic_first_usable_workflow_capability_zero(
    hala_symbolic_first_usable_workflow_capability_t* out)
{
    memset(out, 0, sizeof(*out));
    out->stage = HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE;
    out->status = HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_first_usable_workflow_capability_init(
    hala_symbolic_first_usable_workflow_capability_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_first_usable_workflow_capability_zero(out);
    return HALA_OK;
}

HALA_EXPORT void hala_symbolic_first_usable_workflow_capability_destroy(
    hala_symbolic_first_usable_workflow_capability_t* capability)
{
    if (!capability) {
        return;
    }

    hala_symbolic_result_object_package_destroy(&capability->result_object_package);
    hala_symbolic_rule_rewrite_cache_package_destroy(
        &capability->rule_rewrite_cache_package);
    hala_symbolic_hybrid_sample_package_destroy(&capability->hybrid_sample_package);
    hala_symbolic_workspace_entry_destroy(&capability->workspace_entry);
    hala_sym_context_destroy(capability->owned_context);
    memset(capability, 0, sizeof(*capability));
}

static hala_status_t hala_symbolic_first_usable_workflow_capability_build_profile(
    hala_symbolic_first_usable_workflow_capability_t* out,
    const hala_symbolic_first_usable_workflow_profile_t* profile)
{
    const hala_symbolic_acceptance_sample_t* sample;
    const hala_symbolic_formal_asset_pack_t* primary_asset_pack;
    const char* expression_text;
    HalaSymContext* owned_context;
    HalaSymParseResult parse_result;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_first_usable_workflow_capability_zero(out);
    if (!profile) {
        out->status = HALA_ERR_INVALID_ARG;
        return out->status;
    }

    sample = hala_symbolic_acceptance_sample_find(profile->acceptance_sample_name);
    if (!sample || !sample->expression_text) {
        out->status = HALA_SYMBOLIC_ERR_ACCEPTANCE_SAMPLE;
        return out->status;
    }

    primary_asset_pack = hala_symbolic_formal_asset_pack_find(profile->primary_asset_kind);
    if (!primary_asset_pack) {
        out->status = HALA_SYMBOLIC_ERR_ASSET_PACKAGE;
        return out->status;
    }

    owned_context = hala_sym_context_create();
    if (!owned_context) {
        out->status = HALA_ERR_ALLOC;
        return out->status;
    }

    memset(&parse_result, 0, sizeof(parse_result));
    expression_text = sample->expression_text;
    parse_result = hala_sym_parse(owned_context, expression_text);
    if (!parse_result.expr || parse_result.error_count != 0u) {
        hala_sym_parse_result_free(owned_context, &parse_result);
        hala_sym_context_destroy(owned_context);
        out->status = HALA_SYMBOLIC_ERR_INVALID_TREE;
        return out->status;
    }

    out->capability_id = profile->capability_id;
    out->display_name = profile->display_name;
    out->asset_path = profile->capability_asset_path;
    out->stage = profile->stage;
    out->workflow_kind = profile->workflow_kind;
    out->primary_asset_kind = profile->primary_asset_kind;
    out->acceptance_sample = sample;
    out->primary_asset_pack = primary_asset_pack;
    out->reusable_asset_paths = profile->reusable_asset_paths;
    out->reusable_asset_path_count = profile->reusable_asset_path_count;
    out->supporting_asset_paths = profile->supporting_asset_paths;
    out->supporting_asset_path_count = profile->supporting_asset_path_count;
    out->review_rule = profile->review_rule;
    out->owned_context = owned_context;
    out->root = parse_result.expr;

    switch (profile->primary_asset_kind) {
        case HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT:
            status = hala_symbolic_result_object_package_build(
                &out->result_object_package,
                out->root,
                expression_text);
            break;
        case HALA_SYMBOLIC_ASSET_PACKAGE_RULE_REWRITE_CACHE:
            status = hala_symbolic_rule_rewrite_cache_package_build(
                &out->rule_rewrite_cache_package,
                out->root,
                expression_text,
                (const char*)0,
                (const char* const*)0,
                0u);
            break;
        case HALA_SYMBOLIC_ASSET_PACKAGE_HYBRID_SAMPLE:
            status = hala_symbolic_hybrid_sample_package_build(
                &out->hybrid_sample_package,
                out->root,
                expression_text,
                sample->sample_name,
                (const char* const*)0,
                (const double*)0,
                0u);
            break;
        default:
            status = HALA_SYMBOLIC_ERR_ASSET_PACKAGE;
            break;
    }
    if (status != HALA_OK) {
        hala_sym_parse_result_free(owned_context, &parse_result);
        hala_symbolic_first_usable_workflow_capability_destroy(out);
        hala_symbolic_first_usable_workflow_capability_zero(out);
        out->status = status;
        return status;
    }

    status = hala_symbolic_workspace_entry_build_for_sample(
        &out->workspace_entry,
        out->root,
        profile->workflow_kind,
        profile->primary_asset_kind,
        sample->sample_name);
    hala_sym_parse_result_free(owned_context, &parse_result);
    if (status != HALA_OK) {
        hala_symbolic_first_usable_workflow_capability_destroy(out);
        hala_symbolic_first_usable_workflow_capability_zero(out);
        out->status = status;
        return status;
    }

    out->acceptance_passed = hala_symbolic_acceptance_report_passed(
        &out->workspace_entry.acceptance_report);
    out->status = HALA_OK;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_first_usable_workflow_capability_build(
    hala_symbolic_first_usable_workflow_capability_t* out,
    const char* capability_id)
{
    const hala_symbolic_first_usable_workflow_profile_t* profile;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    profile = hala_symbolic_first_usable_workflow_profile_find(capability_id);
    if (!profile) {
        out->status = HALA_ERR_INVALID_ARG;
        return out->status;
    }

    return hala_symbolic_first_usable_workflow_capability_build_profile(out, profile);
}

HALA_EXPORT hala_status_t hala_symbolic_first_usable_workflow_capability_build_by_workflow(
    hala_symbolic_first_usable_workflow_capability_t* out,
    hala_symbolic_workflow_kind_t workflow_kind)
{
    const hala_symbolic_first_usable_workflow_profile_t* profile;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    profile = hala_symbolic_first_usable_workflow_profile_find_by_workflow(workflow_kind);
    if (!profile) {
        out->status = HALA_SYMBOLIC_ERR_WORKFLOW;
        return out->status;
    }

    return hala_symbolic_first_usable_workflow_capability_build_profile(out, profile);
}

HALA_EXPORT hala_status_t hala_symbolic_workspace_entry_init(
    hala_symbolic_workspace_entry_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out, 0, sizeof(*out));
    hala_symbolic_node_tag_table_prepare();
    out->node_tag_table = s_node_tag_table;
    out->node_tag_table_count = HALA_SYM_TAG_COUNT;
    out->ir_version_descriptor = &s_ir_descriptor;
    out->frozen_objects = s_frozen_objects;
    out->frozen_object_count = HALA_SYMBOLIC_ARRAY_COUNT(s_frozen_objects);
    hala_symbolic_acceptance_gate_default(&out->acceptance_gate);
    out->foundation_packet = &s_foundation_packet;
    out->desktop_shell_entry = s_workspace_targets[0];
    out->scheduler_entry = s_workspace_targets[1];
    out->project_space_entry = s_workspace_targets[2];
    out->workspace_targets = s_workspace_targets;
    out->workspace_target_count = HALA_SYMBOLIC_ARRAY_COUNT(s_workspace_targets);
    out->status = HALA_OK;
    return HALA_OK;
}

static hala_status_t hala_symbolic_workspace_entry_build_internal(
    hala_symbolic_workspace_entry_t* out,
    const HalaSymExpr* root,
    hala_symbolic_workflow_kind_t workflow_kind,
    hala_symbolic_asset_package_kind_t asset_kind,
    const char* sample_name)
{
    const hala_symbolic_workflow_contract_t* workflow_contract;
    const hala_symbolic_asset_package_t* asset_package;
    const hala_symbolic_formal_asset_pack_t* formal_asset_pack;
    const hala_symbolic_acceptance_sample_t* acceptance_sample = (const hala_symbolic_acceptance_sample_t*)0;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    memset(out, 0, sizeof(*out));
    hala_symbolic_workspace_entry_init(out);

    workflow_contract = hala_symbolic_workflow_contract_find(workflow_kind);
    if (!workflow_contract) {
        out->status = HALA_SYMBOLIC_ERR_WORKFLOW;
        return out->status;
    }

    asset_package = hala_symbolic_asset_package_find(asset_kind);
    if (!asset_package) {
        out->status = HALA_SYMBOLIC_ERR_ASSET_PACKAGE;
        return out->status;
    }

    formal_asset_pack = hala_symbolic_formal_asset_pack_find(asset_kind);
    if (!formal_asset_pack) {
        out->status = HALA_SYMBOLIC_ERR_ASSET_PACKAGE;
        return out->status;
    }

    if (!hala_symbolic_workflow_mask_contains(asset_package->workflow_mask, workflow_kind) ||
        !hala_symbolic_workflow_mask_contains(formal_asset_pack->workflow_mask, workflow_kind)) {
        out->status = HALA_SYMBOLIC_ERR_WORKFLOW;
        return out->status;
    }

    if (sample_name) {
        acceptance_sample = hala_symbolic_acceptance_sample_find(sample_name);
        if (!acceptance_sample) {
            out->status = HALA_SYMBOLIC_ERR_ACCEPTANCE_SAMPLE;
            return out->status;
        }
        if (!hala_symbolic_workflow_mask_contains(acceptance_sample->workflow_mask, workflow_kind)) {
            out->status = HALA_SYMBOLIC_ERR_WORKFLOW;
            return out->status;
        }
    }

    status = hala_symbolic_expression_object_init(&out->expression_object, root);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    status = hala_symbolic_shared_subexpression_index_init(&out->shared_subexpression_index);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    status = hala_symbolic_shared_subexpression_index_build(&out->shared_subexpression_index, root);
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    if (acceptance_sample) {
        status = hala_symbolic_acceptance_report_build_for_sample(
            &out->expression_object,
            &out->shared_subexpression_index,
            &out->acceptance_gate,
            acceptance_sample,
            &out->acceptance_report);
    } else {
        status = hala_symbolic_acceptance_report_build(
            &out->expression_object,
            &out->shared_subexpression_index,
            &out->acceptance_gate,
            &out->acceptance_report);
    }
    if (status != HALA_OK) {
        out->status = status;
        return out->status;
    }

    out->acceptance_sample = acceptance_sample;
    out->acceptance_sample_name = acceptance_sample ? acceptance_sample->sample_name : (const char*)0;
    out->workflow_contract = workflow_contract;
    out->primary_asset_package = asset_package;
    out->primary_formal_asset_pack = formal_asset_pack;
    out->foundation_packet = &s_foundation_packet;
    out->status = HALA_OK;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_workspace_entry_build(
    hala_symbolic_workspace_entry_t* out,
    const HalaSymExpr* root,
    hala_symbolic_workflow_kind_t workflow_kind,
    hala_symbolic_asset_package_kind_t asset_kind)
{
    return hala_symbolic_workspace_entry_build_internal(
        out,
        root,
        workflow_kind,
        asset_kind,
        (const char*)0);
}

HALA_EXPORT hala_status_t hala_symbolic_workspace_entry_build_for_sample(
    hala_symbolic_workspace_entry_t* out,
    const HalaSymExpr* root,
    hala_symbolic_workflow_kind_t workflow_kind,
    hala_symbolic_asset_package_kind_t asset_kind,
    const char* sample_name)
{
    return hala_symbolic_workspace_entry_build_internal(
        out,
        root,
        workflow_kind,
        asset_kind,
        sample_name);
}

HALA_EXPORT void hala_symbolic_workspace_entry_destroy(
    hala_symbolic_workspace_entry_t* entry)
{
    if (!entry) {
        return;
    }
    hala_symbolic_shared_subexpression_index_destroy(&entry->shared_subexpression_index);
    memset(entry, 0, sizeof(*entry));
}

typedef struct {
    hala_symbolic_acceptance_report_t acceptance_report;
    hala_status_t workspace_status;
} hala_symbolic_sample_workspace_result_t;

typedef struct {
    uint32_t evaluation_count;
    uint32_t passed_evaluation_count;
    uint32_t performance_pass_count;
    double minimum_performance_score;
    uint32_t foundation_ready;
    hala_status_t status;
} hala_symbolic_foundation_summary_t;

typedef struct {
    uint32_t capability_count;
    uint32_t ready_capability_count;
    uint32_t first_usable_ready;
    hala_status_t status;
} hala_symbolic_first_usable_summary_t;

typedef struct {
    uint32_t workspace_routing_ready;
    uint32_t project_space_asset_reuse_ready;
    uint32_t external_bridge_retirement_ready;
    uint32_t cross_module_ready;
    hala_status_t status;
} hala_symbolic_cross_module_summary_t;

static void hala_symbolic_foundation_summary_zero(
    hala_symbolic_foundation_summary_t* out)
{
    memset(out, 0, sizeof(*out));
    out->minimum_performance_score = 1.0;
    out->status = HALA_OK;
}

static void hala_symbolic_first_usable_summary_zero(
    hala_symbolic_first_usable_summary_t* out)
{
    memset(out, 0, sizeof(*out));
    out->status = HALA_OK;
}

static void hala_symbolic_cross_module_summary_zero(
    hala_symbolic_cross_module_summary_t* out)
{
    memset(out, 0, sizeof(*out));
    out->status = HALA_OK;
}

static uint32_t hala_symbolic_hardware_path_evaluation_ready(
    const hala_symbolic_hardware_path_t* path,
    uint32_t native_review_harness_ready)
{
    if (!path || native_review_harness_ready == 0u) {
        return 0u;
    }

    switch (path->kind) {
        case HALA_SYMBOLIC_HARDWARE_PATH_AVX2_TOKEN_SCAN:
        case HALA_SYMBOLIC_HARDWARE_PATH_AVX512_PATTERN_BATCH:
            return 1u;
        case HALA_SYMBOLIC_HARDWARE_PATH_CUDA_HYBRID_SUBTASK:
        default:
            return 0u;
    }
}

static uint32_t hala_symbolic_hardware_path_gain_evidence_ready(
    const hala_symbolic_hardware_path_t* path)
{
    if (!path) {
        return 0u;
    }

    return (path->promoted_to_mainline != 0u) ? 1u : 0u;
}

static hala_status_t hala_symbolic_sample_workspace_result_build(
    hala_symbolic_sample_workspace_result_t* out,
    const char* sample_name,
    hala_symbolic_workflow_kind_t workflow_kind,
    hala_symbolic_asset_package_kind_t asset_kind)
{
    const hala_symbolic_acceptance_sample_t* sample;
    HalaSymContext* ctx = (HalaSymContext*)0;
    HalaSymParseResult parse_result;
    hala_symbolic_workspace_entry_t workspace;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    memset(out, 0, sizeof(*out));
    memset(&parse_result, 0, sizeof(parse_result));
    memset(&workspace, 0, sizeof(workspace));

    sample = hala_symbolic_acceptance_sample_find(sample_name);
    if (!sample || !sample->expression_text) {
        return HALA_SYMBOLIC_ERR_ACCEPTANCE_SAMPLE;
    }

    ctx = hala_sym_context_create();
    if (!ctx) {
        return HALA_ERR_ALLOC;
    }

    parse_result = hala_sym_parse(ctx, sample->expression_text);
    if (!parse_result.expr || parse_result.error_count != 0u) {
        status = HALA_SYMBOLIC_ERR_INVALID_TREE;
        goto cleanup;
    }

    status = hala_symbolic_workspace_entry_build_for_sample(
        &workspace,
        parse_result.expr,
        workflow_kind,
        asset_kind,
        sample_name);
    if (status != HALA_OK) {
        goto cleanup;
    }

    out->acceptance_report = workspace.acceptance_report;
    out->workspace_status = workspace.status;
    status = HALA_OK;

cleanup:
    hala_symbolic_workspace_entry_destroy(&workspace);
    hala_sym_parse_result_free(ctx, &parse_result);
    hala_sym_context_destroy(ctx);
    return status;
}

static hala_status_t hala_symbolic_foundation_summary_build(
    hala_symbolic_foundation_summary_t* out)
{
    static const struct {
        const char* sample_name;
        hala_symbolic_workflow_kind_t workflow_kind;
        hala_symbolic_asset_package_kind_t asset_kind;
    } sample_bindings[] = {
        {
            "teaching-shared-binomial",
            HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN,
            HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT
        },
        {
            "parser-research-piecewise",
            HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD,
            HALA_SYMBOLIC_ASSET_PACKAGE_RULE_REWRITE_CACHE
        },
        {
            "hybrid-symbolic-numeric-summation",
            HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY,
            HALA_SYMBOLIC_ASSET_PACKAGE_HYBRID_SAMPLE
        }
    };
    uint32_t i;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_foundation_summary_zero(out);

    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(sample_bindings); ++i) {
        hala_symbolic_sample_workspace_result_t evaluation;
        hala_status_t status = hala_symbolic_sample_workspace_result_build(
            &evaluation,
            sample_bindings[i].sample_name,
            sample_bindings[i].workflow_kind,
            sample_bindings[i].asset_kind);
        if (status != HALA_OK) {
            out->status = status;
            return status;
        }

        out->evaluation_count++;
        if (hala_symbolic_acceptance_report_passed(&evaluation.acceptance_report) &&
            evaluation.workspace_status == HALA_OK) {
            out->passed_evaluation_count++;
        }
        if (evaluation.acceptance_report.performance_pass != 0u) {
            out->performance_pass_count++;
        }
        if (evaluation.acceptance_report.performance_score <
            out->minimum_performance_score) {
            out->minimum_performance_score =
                evaluation.acceptance_report.performance_score;
        }
    }

    out->foundation_ready =
        (out->evaluation_count > 0u &&
         out->passed_evaluation_count == out->evaluation_count)
        ? 1u
        : 0u;
    out->status = HALA_OK;
    return HALA_OK;
}

static hala_status_t hala_symbolic_first_usable_summary_build(
    const hala_symbolic_foundation_summary_t* foundation_summary,
    hala_symbolic_first_usable_summary_t* out)
{
    uint32_t i;

    if (!foundation_summary || !out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_first_usable_summary_zero(out);
    out->capability_count =
        HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_workflow_profiles);

    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_workflow_profiles); ++i) {
        hala_symbolic_first_usable_workflow_capability_t capability;
        hala_status_t status;

        memset(&capability, 0, sizeof(capability));
        status = hala_symbolic_first_usable_workflow_capability_build_profile(
            &capability,
            &s_first_usable_workflow_profiles[i]);
        if (status != HALA_OK) {
            hala_symbolic_first_usable_workflow_capability_destroy(&capability);
            out->status = status;
            return status;
        }

        if (capability.acceptance_passed != 0u &&
            capability.workspace_entry.status == HALA_OK) {
            out->ready_capability_count++;
        }

        hala_symbolic_first_usable_workflow_capability_destroy(&capability);
    }

    out->first_usable_ready =
        (foundation_summary->foundation_ready != 0u &&
         out->capability_count > 0u &&
         out->ready_capability_count == out->capability_count)
        ? 1u
        : 0u;
    out->status = HALA_OK;
    return HALA_OK;
}

static uint32_t hala_symbolic_count_internal_external_bridges(void)
{
    uint32_t count = 0u;
    uint32_t i;

    if (!s_external_bridges || HALA_SYMBOLIC_EXTERNAL_BRIDGE_COUNT == 0u) {
        return 0u;
    }

    for (i = 0u; i < HALA_SYMBOLIC_EXTERNAL_BRIDGE_COUNT; ++i) {
        if (s_external_bridges[i].commitment ==
            HALA_SYMBOLIC_COMMITMENT_INTERNAL_VALIDATION) {
            count++;
        }
    }

    return count;
}

static hala_status_t hala_symbolic_cross_module_summary_build(
    const hala_symbolic_first_usable_summary_t* first_usable_summary,
    hala_symbolic_cross_module_summary_t* out)
{
    hala_symbolic_sample_workspace_result_t workspace_sample;
    uint32_t shared_integration_mask =
        HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
        HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
        HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE;
    uint32_t project_space_ready_count = 0u;
    uint32_t i;
    hala_status_t status;

    if (!first_usable_summary || !out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_cross_module_summary_zero(out);

    status = hala_symbolic_sample_workspace_result_build(
        &workspace_sample,
        "teaching-shared-binomial",
        HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN,
        HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT);
    if (status != HALA_OK) {
        out->status = status;
        return status;
    }

    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_workflow_profiles); ++i) {
        const hala_symbolic_formal_asset_pack_t* asset_pack =
            hala_symbolic_formal_asset_pack_find(
                s_first_usable_workflow_profiles[i].primary_asset_kind);
        if (!asset_pack) {
            out->status = HALA_SYMBOLIC_ERR_ASSET_PACKAGE;
            return out->status;
        }

        shared_integration_mask &= asset_pack->integration_target_mask;
        if ((asset_pack->integration_target_mask &
             HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE) != 0u) {
            project_space_ready_count++;
        }
    }

    out->workspace_routing_ready =
        (first_usable_summary->first_usable_ready != 0u &&
         workspace_sample.workspace_status == HALA_OK &&
         shared_integration_mask ==
             (HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL |
              HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER |
              HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE))
        ? 1u
        : 0u;
    out->project_space_asset_reuse_ready =
        (first_usable_summary->first_usable_ready != 0u &&
         project_space_ready_count ==
             HALA_SYMBOLIC_ARRAY_COUNT(s_first_usable_workflow_profiles))
        ? 1u
        : 0u;
    out->external_bridge_retirement_ready =
        (out->workspace_routing_ready != 0u &&
         out->project_space_asset_reuse_ready != 0u)
        ? 1u
        : 0u;
    out->cross_module_ready =
        (out->external_bridge_retirement_ready != 0u &&
         hala_symbolic_count_internal_external_bridges() == 0u)
        ? 1u
        : 0u;
    out->status = HALA_OK;
    return HALA_OK;
}

static uint32_t hala_symbolic_count_review_commitments(
    hala_symbolic_stage_t review_stage)
{
    uint32_t count = 0u;
    uint32_t i;

    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_capability_commitments); ++i) {
        if (s_capability_commitments[i].review_stage == review_stage) {
            count++;
        }
    }

    return count;
}

static uint32_t hala_symbolic_count_workflow_mask(uint32_t workflow_mask)
{
    uint32_t count = 0u;
    uint32_t i;

    for (i = 0u; i < (uint32_t)HALA_SYMBOLIC_WORKFLOW_COUNT; ++i) {
        if ((workflow_mask & HALA_SYMBOLIC_WORKFLOW_MASK(i)) != 0u) {
            count++;
        }
    }

    return count;
}

static void hala_symbolic_performance_closure_packet_zero(
    hala_symbolic_performance_closure_packet_t* out)
{
    memset(out, 0, sizeof(*out));
    out->packet_id = HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ID;
    out->stage = HALA_SYMBOLIC_STAGE_ID_PERFORMANCE_CLOSURE;
    out->schema_version = HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION;
    out->version_tag = HALA_SYMBOLIC_OBJECT_VERSION_TAG;
    out->minimum_performance_score = 1.0;
    out->long_regression_window = s_default_acceptance_gate.long_regression_window;
    out->performance_profile_asset_path = HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET_PATH;
    out->stage_milestone = hala_symbolic_stage_milestone_find(
        HALA_SYMBOLIC_STAGE_ID_PERFORMANCE_CLOSURE);
    out->status = HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_performance_closure_packet_init(
    hala_symbolic_performance_closure_packet_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_performance_closure_packet_zero(out);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_symbolic_performance_closure_packet_build(
    hala_symbolic_performance_closure_packet_t* out)
{
    hala_symbolic_foundation_summary_t foundation_summary;
    hala_symbolic_first_usable_summary_t first_usable_summary;
    hala_symbolic_cross_module_summary_t cross_module_summary;
    uint32_t review_commitment_count;
    uint32_t evaluation_ready_path_count = 0u;
    uint32_t gain_evidence_path_count = 0u;
    uint32_t promotion_ready_path_count = 0u;
    uint32_t promoted_path_count = 0u;
    uint32_t deferred_path_count = 0u;
    uint32_t workflow_mask = 0u;
    uint32_t regression_window_green;
    uint32_t i;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    hala_symbolic_performance_closure_packet_zero(out);
    hala_symbolic_foundation_summary_zero(&foundation_summary);
    hala_symbolic_first_usable_summary_zero(&first_usable_summary);
    hala_symbolic_cross_module_summary_zero(&cross_module_summary);

    status = hala_symbolic_foundation_summary_build(&foundation_summary);
    if (status != HALA_OK) {
        out->status = status;
        return status;
    }

    status = hala_symbolic_first_usable_summary_build(
        &foundation_summary,
        &first_usable_summary);
    if (status != HALA_OK) {
        out->status = status;
        return status;
    }

    status = hala_symbolic_cross_module_summary_build(
        &first_usable_summary,
        &cross_module_summary);
    if (status != HALA_OK) {
        out->status = status;
        return status;
    }

    regression_window_green =
        (foundation_summary.evaluation_count > 0u &&
         foundation_summary.performance_pass_count ==
             foundation_summary.evaluation_count &&
         foundation_summary.minimum_performance_score >=
             s_default_acceptance_gate.performance_floor)
        ? 1u
        : 0u;

    for (i = 0u; i < HALA_SYMBOLIC_ARRAY_COUNT(s_hardware_paths); ++i) {
        uint32_t evaluation_ready = hala_symbolic_hardware_path_evaluation_ready(
            &s_hardware_paths[i],
            foundation_summary.foundation_ready);
        uint32_t gain_evidence = hala_symbolic_hardware_path_gain_evidence_ready(
            &s_hardware_paths[i]);
        if (s_hardware_paths[i].promoted_to_mainline != 0u) {
            promoted_path_count++;
        } else {
            deferred_path_count++;
        }
        if (evaluation_ready != 0u) {
            evaluation_ready_path_count++;
        }
        if (gain_evidence != 0u) {
            gain_evidence_path_count++;
        }
        if (evaluation_ready != 0u &&
            gain_evidence != 0u &&
            regression_window_green != 0u)
        {
            promotion_ready_path_count++;
        }
        workflow_mask |= s_hardware_paths[i].workflow_mask;
    }

    review_commitment_count = hala_symbolic_count_review_commitments(
        HALA_SYMBOLIC_STAGE_ID_PERFORMANCE_CLOSURE);

    out->foundation_ready = foundation_summary.foundation_ready;
    out->first_usable_ready = first_usable_summary.first_usable_ready;
    out->cross_module_ready = cross_module_summary.cross_module_ready;
    out->review_commitment_count = review_commitment_count;
    out->hardware_path_count = HALA_SYMBOLIC_ARRAY_COUNT(s_hardware_paths);
    out->evaluation_ready_path_count = evaluation_ready_path_count;
    out->gain_evidence_path_count = gain_evidence_path_count;
    out->promotion_ready_path_count = promotion_ready_path_count;
    out->promoted_path_count = promoted_path_count;
    out->deferred_path_count = deferred_path_count;
    out->workflow_count = hala_symbolic_count_workflow_mask(workflow_mask);
    out->evaluation_count = foundation_summary.evaluation_count;
    out->performance_pass_count = foundation_summary.performance_pass_count;
    out->minimum_performance_score = foundation_summary.minimum_performance_score;
    out->regression_window_green = regression_window_green;
    out->review_ready =
        (cross_module_summary.cross_module_ready != 0u &&
         review_commitment_count > 0u &&
         out->hardware_path_count > 0u)
        ? 1u
        : 0u;
    out->user_visible_gain_evidence =
        (gain_evidence_path_count > 0u) ? 1u : 0u;
    out->performance_closure_ready =
        (out->review_ready != 0u &&
         promotion_ready_path_count > 0u)
        ? 1u
        : 0u;
    out->status = HALA_OK;
    return HALA_OK;
}

HALA_EXPORT void hala_symbolic_performance_closure_packet_destroy(
    hala_symbolic_performance_closure_packet_t* packet)
{
    if (!packet) {
        return;
    }

    memset(packet, 0, sizeof(*packet));
}
