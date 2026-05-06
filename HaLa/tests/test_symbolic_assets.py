import pytest

import hala.symbolic as symbolic
from hala.symbolic import (
    SymbolicAssetPackageKind,
    SymbolicCrossModulePacket,
    SymbolicFirstUsablePacket,
    SymbolicFirstUsableWorkflowCapability,
    SymbolicHardwarePathKind,
    SymbolicHardwarePromotionEvaluation,
    SymbolicHybridSamplePackage,
    SymbolicPerformanceClosurePacket,
    SymbolicResearchSampleAsset,
    SymbolicResultObjectPackage,
    SymbolicRuleRewriteCachePackage,
    SymbolicStage,
    SymbolicTeachingSampleAsset,
    SymbolicWorkflowKind,
    SymbolicWorkspaceEntry,
    hala_symbolic_expression_tree_ir_teaching_sample,
    hala_symbolic_formal_cross_module_packet,
    hala_symbolic_formal_first_usable_packet,
    hala_symbolic_formal_hardware_promotion_evaluation,
    hala_symbolic_formal_hybrid_symbolic_numeric_sample,
    hala_symbolic_formal_modeling_domain_capability,
    hala_symbolic_formal_parser_asset_load_capability,
    hala_symbolic_formal_performance_closure_packet,
    hala_symbolic_formal_rewrite_cache_template,
    hala_symbolic_formal_rule_strategy_capability,
    hala_symbolic_formal_shared_binomial_result_object,
    hala_symbolic_formal_workspace_entry,
    hala_symbolic_lexer_parser_reproduction_sample,
)

EXPECTED_WORKSPACE_TARGETS = (
    "hala://desktop/symbolic-workspace/expression-object",
    "hala://scheduler/symbolic-ir",
    "hala://project/symbolic-assets",
)


def test_symbolic_sample_helpers_are_public_exports():
    assert "hala_symbolic_expression_tree_ir_teaching_sample" in symbolic.__all__
    assert "hala_symbolic_lexer_parser_reproduction_sample" in symbolic.__all__
    assert "SymbolicTeachingSampleAsset" in symbolic.__all__
    assert "SymbolicResearchSampleAsset" in symbolic.__all__


def test_symbolic_sample_helpers_return_typed_frozen_assets():
    teaching_asset = hala_symbolic_expression_tree_ir_teaching_sample()
    research_asset = hala_symbolic_lexer_parser_reproduction_sample()

    assert isinstance(teaching_asset, SymbolicTeachingSampleAsset)
    assert isinstance(research_asset, SymbolicResearchSampleAsset)

    assert teaching_asset.asset_path == "teaching_samples/expression_tree_ir_teaching_sample.json"
    assert research_asset.asset_path == "research_samples/lexer_parser_reproduction_sample.json"

    assert teaching_asset.sample.sample_id == "teaching-shared-binomial"
    assert research_asset.sample.sample_id == "parser-research-piecewise"


def test_symbolic_first_usable_capability_helpers_are_public_exports():
    assert "hala_symbolic_formal_modeling_domain_capability" in symbolic.__all__
    assert "hala_symbolic_formal_parser_asset_load_capability" in symbolic.__all__
    assert "hala_symbolic_formal_rule_strategy_capability" in symbolic.__all__
    assert "SymbolicFirstUsableWorkflowCapability" in symbolic.__all__


@pytest.mark.parametrize(
    (
        "helper",
        "asset_path",
        "capability_id",
        "workflow_id",
        "primary_asset_kind",
        "acceptance_sample_id",
    ),
    [
        (
            hala_symbolic_formal_modeling_domain_capability,
            "capabilities/formal_modeling_domain_capability.json",
            "formal-modeling-domain-capability",
            SymbolicWorkflowKind.MODELING_DOMAIN,
            SymbolicAssetPackageKind.RESULT_OBJECT,
            "teaching-shared-binomial",
        ),
        (
            hala_symbolic_formal_parser_asset_load_capability,
            "capabilities/formal_parser_asset_load_capability.json",
            "formal-parser-asset-load-capability",
            SymbolicWorkflowKind.PARSE_ASSET_LOAD,
            SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
            "parser-research-piecewise",
        ),
        (
            hala_symbolic_formal_rule_strategy_capability,
            "capabilities/formal_rule_strategy_capability.json",
            "formal-rule-strategy-capability",
            SymbolicWorkflowKind.RULE_STRATEGY,
            SymbolicAssetPackageKind.HYBRID_SAMPLE,
            "hybrid-symbolic-numeric-summation",
        ),
    ],
)
def test_symbolic_first_usable_capability_helpers_return_typed_frozen_assets(
    helper,
    asset_path,
    capability_id,
    workflow_id,
    primary_asset_kind,
    acceptance_sample_id,
):
    capability = helper()

    assert isinstance(capability, SymbolicFirstUsableWorkflowCapability)
    assert capability.asset_path == asset_path
    assert capability.capability_id == capability_id
    assert capability.workflow_id == workflow_id
    assert capability.primary_asset_kind == primary_asset_kind
    assert capability.acceptance_sample.sample_id == acceptance_sample_id


def test_symbolic_formal_workspace_and_package_helpers_are_public_exports():
    assert "hala_symbolic_formal_workspace_entry" in symbolic.__all__
    assert "hala_symbolic_formal_shared_binomial_result_object" in symbolic.__all__
    assert "hala_symbolic_formal_rewrite_cache_template" in symbolic.__all__
    assert "hala_symbolic_formal_hybrid_symbolic_numeric_sample" in symbolic.__all__
    assert "SymbolicWorkspaceEntry" in symbolic.__all__
    assert "SymbolicResultObjectPackage" in symbolic.__all__
    assert "SymbolicRuleRewriteCachePackage" in symbolic.__all__
    assert "SymbolicHybridSamplePackage" in symbolic.__all__


def test_symbolic_formal_packet_helpers_and_types_are_public_exports():
    assert "hala_symbolic_formal_first_usable_packet" in symbolic.__all__
    assert "hala_symbolic_formal_cross_module_packet" in symbolic.__all__
    assert "hala_symbolic_formal_performance_closure_packet" in symbolic.__all__
    assert "hala_symbolic_formal_hardware_promotion_evaluation" in symbolic.__all__
    assert "SymbolicFirstUsablePacket" in symbolic.__all__
    assert "SymbolicCrossModulePacket" in symbolic.__all__
    assert "SymbolicPerformanceClosurePacket" in symbolic.__all__
    assert "SymbolicHardwarePromotionEvaluation" in symbolic.__all__


@pytest.mark.parametrize(
    ("helper", "expected_type", "expected_packet", "expected_stage"),
    [
        (
            hala_symbolic_formal_first_usable_packet,
            SymbolicFirstUsablePacket,
            "P1-SYMBOLIC-FIRST-USABLE-001",
            SymbolicStage.FIRST_USABLE,
        ),
        (
            hala_symbolic_formal_cross_module_packet,
            SymbolicCrossModulePacket,
            "P1-SYMBOLIC-CROSS-MODULE-001",
            SymbolicStage.CROSS_MODULE,
        ),
        (
            hala_symbolic_formal_performance_closure_packet,
            SymbolicPerformanceClosurePacket,
            "P1-SYMBOLIC-PERFORMANCE-CLOSURE-001",
            SymbolicStage.PERFORMANCE_CLOSURE,
        ),
        (
            hala_symbolic_formal_hardware_promotion_evaluation,
            SymbolicHardwarePromotionEvaluation,
            "P1-SYMBOLIC-HARDWARE-EVALUATION-001",
            SymbolicStage.FOUNDATION_FREEZE,
        ),
    ],
)
def test_symbolic_formal_packet_helpers_return_typed_packets(
    helper,
    expected_type,
    expected_packet,
    expected_stage,
):
    packet = helper()

    assert isinstance(packet, expected_type)
    assert packet.packet == expected_packet
    assert packet.stage == expected_stage

    if helper is hala_symbolic_formal_first_usable_packet:
        assert packet.capability_count == 3
        assert packet.ready_capability_count == 3
        assert packet.workflow_ids == (
            SymbolicWorkflowKind.MODELING_DOMAIN,
            SymbolicWorkflowKind.PARSE_ASSET_LOAD,
            SymbolicWorkflowKind.RULE_STRATEGY,
        )
    elif helper is hala_symbolic_formal_cross_module_packet:
        assert packet.cross_module_ready is True
        assert packet.workspace_routing_ready is True
        assert packet.project_space_asset_reuse_ready is True
        assert packet.review_commitment_ids == ("workspace-routing-entry",)
        assert packet.workspace_entry.status == "ok"
    elif helper is hala_symbolic_formal_performance_closure_packet:
        assert packet.performance_closure_ready is True
        assert packet.hardware_path_count == 3
        assert packet.promotion_ready_path_ids == (
            SymbolicHardwarePathKind.AVX2_TOKEN_SCAN,
        )
        assert packet.deferred_path_ids == (
            SymbolicHardwarePathKind.AVX512_PATTERN_BATCH,
            SymbolicHardwarePathKind.CUDA_HYBRID_SUBTASK,
        )
        assert (
            packet.performance_profile_asset
            == "performance_profiles/hardware_promotion_evaluation.json"
        )
    else:
        assert packet.asset_path == "performance_profiles/hardware_promotion_evaluation.json"
        assert packet.evaluation_ready_path_ids == (
            SymbolicHardwarePathKind.AVX2_TOKEN_SCAN,
            SymbolicHardwarePathKind.AVX512_PATTERN_BATCH,
        )
        assert packet.promotion_ready_path_ids == (
            SymbolicHardwarePathKind.AVX2_TOKEN_SCAN,
        )
        assert packet.blocked_path_ids == (
            SymbolicHardwarePathKind.AVX512_PATTERN_BATCH,
            SymbolicHardwarePathKind.CUDA_HYBRID_SUBTASK,
        )
        assert packet.regression_window_green is True


def test_symbolic_formal_workspace_entry_helper_returns_typed_frozen_asset():
    workspace_entry = hala_symbolic_formal_workspace_entry()

    assert isinstance(workspace_entry, SymbolicWorkspaceEntry)
    assert workspace_entry.acceptance_sample_id == "teaching-shared-binomial"
    assert workspace_entry.workflow_contract.workflow_id == SymbolicWorkflowKind.MODELING_DOMAIN
    assert workspace_entry.primary_asset_pack.pack_id == SymbolicAssetPackageKind.RESULT_OBJECT
    assert workspace_entry.primary_asset_pack.asset_path == (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
    )
    assert workspace_entry.status == "ok"
    assert workspace_entry.desktop_shell_entry == EXPECTED_WORKSPACE_TARGETS[0]
    assert workspace_entry.scheduler_entry == EXPECTED_WORKSPACE_TARGETS[1]
    assert workspace_entry.project_space_entry == EXPECTED_WORKSPACE_TARGETS[2]
    assert workspace_entry.workspace_targets == EXPECTED_WORKSPACE_TARGETS


@pytest.mark.parametrize(
    ("helper", "expected_type", "asset_path", "package_id", "acceptance_sample_id"),
    [
        (
            hala_symbolic_formal_shared_binomial_result_object,
            SymbolicResultObjectPackage,
            "packages/symbolic-result-object-package/shared_binomial_result_object.json",
            SymbolicAssetPackageKind.RESULT_OBJECT,
            None,
        ),
        (
            hala_symbolic_formal_rewrite_cache_template,
            SymbolicRuleRewriteCachePackage,
            "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json",
            SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
            None,
        ),
        (
            hala_symbolic_formal_hybrid_symbolic_numeric_sample,
            SymbolicHybridSamplePackage,
            "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json",
            SymbolicAssetPackageKind.HYBRID_SAMPLE,
            "hybrid-symbolic-numeric-summation",
        ),
    ],
)
def test_symbolic_formal_package_helpers_return_typed_frozen_assets(
    helper,
    expected_type,
    asset_path,
    package_id,
    acceptance_sample_id,
):
    package = helper()

    assert isinstance(package, expected_type)
    assert package.asset_path == asset_path
    assert package.package_id == package_id
    assert package.workspace_targets == EXPECTED_WORKSPACE_TARGETS
    assert package.expression_object.status == "ok"
    assert package.shared_subexpression_index.status == "ok"

    if acceptance_sample_id is not None:
        assert package.acceptance_sample_id == acceptance_sample_id
