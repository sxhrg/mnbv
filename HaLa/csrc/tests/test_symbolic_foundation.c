#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../symbolic/hala_symbolic_expr.h"
#include "hala_test.h"

#include <string.h>

static HalaSymExpr* make_shared_binomial(HalaSymContext* ctx) {
    HalaSymExpr* left;
    HalaSymExpr* right;

    left = hala_sym_pow(
        ctx,
        hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_integer(ctx, 1)),
        hala_sym_integer(ctx, 2));
    right = hala_sym_pow(
        ctx,
        hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_integer(ctx, 1)),
        hala_sym_integer(ctx, 2));
    return hala_sym_add(ctx, left, right);
}

TEST(catalog_and_tag_table_are_stable) {
    const hala_symbolic_ir_version_descriptor_t* descriptor;
    const hala_symbolic_node_tag_table_entry_t* add_entry;
    const hala_symbolic_workflow_contract_t* workflow;
    const hala_symbolic_asset_package_t* asset_package;
    const hala_symbolic_acceptance_sample_t* sample;
    const hala_symbolic_hardware_path_t* hardware_path;

    descriptor = hala_symbolic_ir_version_descriptor_get();
    ASSERT_NOT_NULL(descriptor);
    ASSERT_EQ(descriptor->api_version, HALA_SYM_IR_VERSION);
    ASSERT_EQ(descriptor->abi_revision, 1u);
    ASSERT_TRUE(strcmp(descriptor->version_string, HALA_SYM_IR_VERSION_STR) == 0);
    ASSERT_TRUE(strcmp(descriptor->object_name, "ir-version-descriptor") == 0);

    ASSERT_EQ(hala_symbolic_node_tag_table_count(), HALA_SYM_TAG_COUNT);
    add_entry = hala_symbolic_node_tag_table_find(HALA_SYM_ADD);
    ASSERT_NOT_NULL(add_entry);
    ASSERT_EQ(add_entry->tag, HALA_SYM_ADD);
    ASSERT_TRUE(strcmp(add_entry->tag_name, "ADD") == 0);
    ASSERT_TRUE(strcmp(add_entry->family_name, "arithmetic") == 0);
    ASSERT_EQ(add_entry->min_arity, 2);
    ASSERT_EQ(add_entry->max_arity, HALA_SYMBOLIC_TAG_ARITY_VARIADIC);
    ASSERT_TRUE((add_entry->property_flags & HALA_SYMBOLIC_TAG_PROPERTY_COMMUTATIVE) != 0u);
    ASSERT_TRUE((add_entry->property_flags & HALA_SYMBOLIC_TAG_PROPERTY_ASSOCIATIVE) != 0u);
    ASSERT_TRUE((add_entry->property_flags & HALA_SYMBOLIC_TAG_PROPERTY_PUBLIC) != 0u);
    ASSERT_TRUE(hala_symbolic_node_tag_table_get(-1) == NULL);
    ASSERT_TRUE(hala_symbolic_node_tag_table_get(HALA_SYM_TAG_COUNT) == NULL);

    ASSERT_EQ(hala_symbolic_workflow_contract_count(), HALA_SYMBOLIC_WORKFLOW_COUNT);
    workflow = hala_symbolic_workflow_contract_find(HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN);
    ASSERT_NOT_NULL(workflow);
    ASSERT_TRUE(strcmp(workflow->workflow_name, "expression-modeling-and-domain-boundary-confirmation") == 0);

    ASSERT_EQ(hala_symbolic_asset_package_count(), HALA_SYMBOLIC_ASSET_PACKAGE_COUNT);
    asset_package = hala_symbolic_asset_package_find(HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT);
    ASSERT_NOT_NULL(asset_package);
    ASSERT_TRUE(strcmp(asset_package->package_name, "symbolic-result-object-package") == 0);

    ASSERT_EQ(hala_symbolic_acceptance_sample_count(), 3);
    sample = hala_symbolic_acceptance_sample_get(0);
    ASSERT_NOT_NULL(sample);
    ASSERT_TRUE(strcmp(sample->sample_name, "teaching-shared-binomial") == 0);

    ASSERT_EQ(hala_symbolic_hardware_path_count(), HALA_SYMBOLIC_HARDWARE_PATH_COUNT);
    hardware_path = hala_symbolic_hardware_path_get(HALA_SYMBOLIC_HARDWARE_PATH_AVX2_TOKEN_SCAN);
    ASSERT_NOT_NULL(hardware_path);
    ASSERT_TRUE(strcmp(hardware_path->path_name, "avx2-token-scan") == 0);
    PASS();
}

TEST(shared_subexpression_index_finds_repeated_power_term) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* expr;
    HalaSymExpr* probe;
    hala_symbolic_shared_subexpression_index_t index;
    const hala_symbolic_shared_subexpression_entry_t* entry;

    ASSERT_NOT_NULL(ctx);
    expr = make_shared_binomial(ctx);
    ASSERT_NOT_NULL(expr);

    ASSERT_EQ(hala_symbolic_shared_subexpression_index_init(&index), HALA_OK);
    ASSERT_EQ(hala_symbolic_shared_subexpression_index_build(&index, expr), HALA_OK);
    ASSERT_TRUE(index.entry_count >= 5u);
    ASSERT_TRUE(index.shared_entry_count >= 1u);
    ASSERT_TRUE(index.total_occurrences > index.entry_count);
    ASSERT_TRUE(index.max_probe_distance < index.bucket_capacity);
    ASSERT_NOT_NULL(hala_symbolic_shared_subexpression_index_get(&index, 0));
    ASSERT_TRUE(hala_symbolic_shared_subexpression_index_get(&index, -1) == NULL);

    probe = hala_sym_pow(
        ctx,
        hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_integer(ctx, 1)),
        hala_sym_integer(ctx, 2));
    ASSERT_NOT_NULL(probe);
    entry = hala_symbolic_shared_subexpression_index_find(&index, probe);
    ASSERT_NOT_NULL(entry);
    ASSERT_TRUE(entry->occurrence_count >= 2u);
    ASSERT_TRUE(entry->subtree_node_count >= 5u);
    ASSERT_EQ(entry->structural_hash, hala_sym_hash(probe));

    hala_symbolic_shared_subexpression_index_destroy(&index);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(expression_object_and_acceptance_report_capture_metrics) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* expr;
    hala_symbolic_expression_object_t object;
    hala_symbolic_shared_subexpression_index_t index;
    hala_symbolic_acceptance_gate_t gate;
    hala_symbolic_acceptance_report_t report;

    ASSERT_NOT_NULL(ctx);
    expr = make_shared_binomial(ctx);
    ASSERT_NOT_NULL(expr);

    ASSERT_EQ(hala_symbolic_expression_object_init(&object, expr), HALA_OK);
    ASSERT_TRUE(object.root == expr);
    ASSERT_EQ(object.root_tag, HALA_SYM_ADD);
    ASSERT_EQ(object.ir_version, HALA_SYM_IR_VERSION);
    ASSERT_TRUE(object.structural_hash != 0u);
    ASSERT_TRUE(object.node_count >= 7u);
    ASSERT_TRUE(object.edge_count >= 6u);
    ASSERT_TRUE(object.max_depth >= 4u);
    ASSERT_TRUE(object.symbol_node_count >= 2u);
    ASSERT_TRUE(object.numeric_leaf_count >= 2u);
    ASSERT_EQ(object.function_node_count, 0u);
    ASSERT_EQ(object.validation_issue_count, 0u);
    ASSERT_EQ(object.undefined_node_count, 0u);
    ASSERT_EQ(object.nonfinite_numeric_count, 0u);
    ASSERT_TRUE(object.repeated_subexpression_count >= 1u);
    ASSERT_TRUE(object.repeated_occurrence_count >= 1u);
    ASSERT_TRUE(strcmp(object.object_name, "expression-object") == 0);

    ASSERT_EQ(hala_symbolic_shared_subexpression_index_init(&index), HALA_OK);
    ASSERT_EQ(hala_symbolic_shared_subexpression_index_build(&index, expr), HALA_OK);
    ASSERT_EQ(hala_symbolic_acceptance_gate_default(&gate), HALA_OK);
    ASSERT_EQ(hala_symbolic_acceptance_report_build(&object, &index, &gate, &report), HALA_OK);
    ASSERT_TRUE(report.functionality_score >= gate.functionality_floor);
    ASSERT_TRUE(report.stability_score >= gate.stability_floor);
    ASSERT_TRUE(report.performance_score >= gate.performance_floor);
    ASSERT_EQ(report.functionality_pass, 1u);
    ASSERT_EQ(report.stability_pass, 1u);
    ASSERT_EQ(report.performance_pass, 1u);

    hala_symbolic_shared_subexpression_index_destroy(&index);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(workspace_entry_build_wires_catalog_entries_and_rejects_invalid_inputs) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* expr;
    hala_symbolic_workspace_entry_t entry;

    ASSERT_NOT_NULL(ctx);
    expr = make_shared_binomial(ctx);
    ASSERT_NOT_NULL(expr);

    ASSERT_EQ(hala_symbolic_workspace_entry_init(&entry), HALA_OK);
    ASSERT_TRUE(strcmp(entry.desktop_shell_entry, "hala://desktop/symbolic-workspace/expression-object") == 0);
    ASSERT_TRUE(strcmp(entry.scheduler_entry, "hala://scheduler/symbolic-ir") == 0);
    ASSERT_TRUE(strcmp(entry.project_space_entry, "hala://project/symbolic-assets") == 0);

    ASSERT_EQ(
        hala_symbolic_workspace_entry_build(
            &entry,
            expr,
            HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN,
            HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT),
        HALA_OK);
    ASSERT_NOT_NULL(entry.workflow_contract);
    ASSERT_NOT_NULL(entry.primary_asset_package);
    ASSERT_TRUE(strcmp(entry.workflow_contract->workflow_name, "expression-modeling-and-domain-boundary-confirmation") == 0);
    ASSERT_TRUE(strcmp(entry.primary_asset_package->package_name, "symbolic-result-object-package") == 0);
    ASSERT_EQ(entry.acceptance_report.functionality_pass, 1u);
    ASSERT_EQ(entry.acceptance_report.stability_pass, 1u);
    ASSERT_EQ(entry.acceptance_report.performance_pass, 1u);

    hala_symbolic_workspace_entry_destroy(&entry);
    ASSERT_TRUE(entry.workflow_contract == NULL);
    ASSERT_EQ(entry.shared_subexpression_index.entry_count, 0u);

    ASSERT_EQ(
        hala_symbolic_workspace_entry_build(
            &entry,
            expr,
            (hala_symbolic_workflow_kind_t)77,
            HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT),
        HALA_SYMBOLIC_ERR_WORKFLOW);
    ASSERT_EQ(
        hala_symbolic_workspace_entry_build(
            &entry,
            expr,
            HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN,
            (hala_symbolic_asset_package_kind_t)77),
        HALA_SYMBOLIC_ERR_ASSET_PACKAGE);
    ASSERT_EQ(
        hala_symbolic_workspace_entry_build(
            &entry,
            NULL,
            HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN,
            HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT),
        HALA_SYMBOLIC_ERR_NULL_TREE);

    hala_sym_context_destroy(ctx);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("Symbolic Foundation");

    RUN_TEST(catalog_and_tag_table_are_stable);
    RUN_TEST(shared_subexpression_index_finds_repeated_power_term);
    RUN_TEST(expression_object_and_acceptance_report_capture_metrics);
    RUN_TEST(workspace_entry_build_wires_catalog_entries_and_rejects_invalid_inputs);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
