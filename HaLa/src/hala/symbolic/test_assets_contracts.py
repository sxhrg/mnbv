import json
from dataclasses import replace

import pytest

import hala.symbolic as symbolic
from hala.symbolic import assets as symbolic_assets
from hala.symbolic import (
    SymbolicAssetPackageKind,
    SymbolicCapabilityCommitment,
    SymbolicCheckedInAssetDrift,
    SymbolicDeliveryAssetDigest,
    SymbolicDeliveryCategory,
    SymbolicExternalBridge,
    SymbolicExpressionObject,
    SymbolicFormalAssetPackLedgerEntry,
    SymbolicFormalFoundationAssetLedgerEntry,
    SymbolicFormalObjectLedgerEntry,
    SymbolicHardwarePath,
    SymbolicHardwarePathKind,
    SymbolicHybridSamplePackage,
    SymbolicIrVersionDescriptor,
    SymbolicNodeTagTableEntry,
    SymbolicResultObjectPackage,
    SymbolicRuleRewriteCachePackage,
    SymbolicSharedSubexpressionIndex,
    SymbolicStage,
    SymbolicStageMilestone,
    SymbolicStatusDescriptor,
    SymbolicTemplateAsset,
    SymbolicWorkflowContract,
    SymbolicWorkflowKind,
    SymbolicWorkspaceEntry,
    hala_symbolic_formal_asset,
    hala_symbolic_formal_asset_document,
    hala_symbolic_formal_asset_document_read,
    hala_symbolic_formal_asset_documents,
    hala_symbolic_formal_asset_names,
    hala_symbolic_formal_asset_pack_payload,
    hala_symbolic_formal_external_bridge_document,
    hala_symbolic_formal_external_bridge_document_read,
    hala_symbolic_formal_external_bridge_documents,
    hala_symbolic_formal_external_bridge_find,
    hala_symbolic_formal_external_bridges,
    hala_symbolic_formal_checked_in_asset_drift_find,
    hala_symbolic_formal_checked_in_asset_drifts,
    hala_symbolic_formal_delivery_asset_digest_find,
    hala_symbolic_formal_delivery_asset_digests,
    hala_symbolic_formal_delivery_category_assets,
    hala_symbolic_formal_hardware_path_find,
    hala_symbolic_formal_hardware_paths,
    hala_symbolic_formal_hardware_path_document,
    hala_symbolic_formal_hardware_path_document_read,
    hala_symbolic_formal_hardware_path_documents,
    hala_symbolic_formal_capability_commitment_find,
    hala_symbolic_formal_capability_commitments,
    hala_symbolic_formal_capability_commitment_document,
    hala_symbolic_formal_capability_commitment_document_read,
    hala_symbolic_formal_capability_commitment_documents,
    hala_symbolic_formal_foundation_asset,
    hala_symbolic_formal_foundation_asset_from_path,
    hala_symbolic_formal_foundation_asset_names,
    hala_symbolic_formal_foundation_asset_name_from_path,
    hala_symbolic_formal_foundation_asset_path,
    hala_symbolic_formal_foundation_asset_paths,
    hala_symbolic_formal_foundation_asset_document,
    hala_symbolic_formal_foundation_asset_document_read,
    hala_symbolic_formal_foundation_asset_documents,
    hala_symbolic_formal_asset_pack_ledger,
    hala_symbolic_formal_asset_pack_ledger_find,
    hala_symbolic_formal_asset_pack_document,
    hala_symbolic_formal_asset_pack_document_read,
    hala_symbolic_formal_asset_pack_documents,
    hala_symbolic_formal_foundation_asset_ledger,
    hala_symbolic_formal_foundation_asset_ledger_find,
    hala_symbolic_formal_foundation_manifest,
    hala_symbolic_formal_object_carriers,
    hala_symbolic_formal_object_document,
    hala_symbolic_formal_object_document_read,
    hala_symbolic_formal_object_documents,
    hala_symbolic_formal_object_ledger,
    hala_symbolic_formal_object_ledger_find,
    hala_symbolic_formal_object_payload,
    hala_symbolic_formal_stage_milestone_document,
    hala_symbolic_formal_stage_milestone_document_read,
    hala_symbolic_formal_stage_milestone_documents,
    hala_symbolic_formal_stage_milestone_find,
    hala_symbolic_formal_stage_milestones,
    hala_symbolic_formal_template_asset_document,
    hala_symbolic_formal_template_asset_document_read,
    hala_symbolic_formal_template_asset_documents,
    hala_symbolic_formal_template_asset_find,
    hala_symbolic_formal_template_assets,
    hala_symbolic_formal_workflow_contract_document,
    hala_symbolic_formal_workflow_contract_document_read,
    hala_symbolic_formal_workflow_contract_documents,
    hala_symbolic_formal_workflow_contract_find,
    hala_symbolic_formal_workflow_contracts,
    hala_symbolic_formal_workspace_entry,
    hala_symbolic_rule_rewrite_cache_package,
    hala_symbolic_status_catalog,
    hala_symbolic_status_descriptor,
    hala_symbolic_status_diagnostic_tag,
    hala_symbolic_status_message,
    hala_symbolic_status_name,
    hala_symbolic_validate_formal_foundation_assets,
    hala_symbolic_validate_formal_asset_packs,
    hala_symbolic_validate_formal_object_carriers,
    hala_symbolic_workspace_entry,
)


@pytest.mark.parametrize(
    ("pack_id", "expected_type", "expected_path"),
    [
        (
            SymbolicAssetPackageKind.RESULT_OBJECT,
            SymbolicResultObjectPackage,
            "packages/symbolic-result-object-package/shared_binomial_result_object.json",
        ),
        (
            SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
            SymbolicRuleRewriteCachePackage,
            "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json",
        ),
        (
            SymbolicAssetPackageKind.HYBRID_SAMPLE,
            SymbolicHybridSamplePackage,
            "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json",
        ),
    ],
)
def test_symbolic_formal_asset_pack_payload_returns_typed_payload(
    pack_id,
    expected_type,
    expected_path,
):
    payload = hala_symbolic_formal_asset_pack_payload(pack_id)

    assert isinstance(payload, expected_type)
    assert payload.asset_path == expected_path


def test_symbolic_formal_asset_pack_payload_is_public_export():
    assert "hala_symbolic_formal_asset_pack_payload" in symbolic.__all__


def test_symbolic_rule_rewrite_cache_package_normalizes_empty_strategy_to_frozen_default():
    package = hala_symbolic_rule_rewrite_cache_package("x + x", selected_strategy="")

    assert package.selected_strategy == "default-derivation-strategy"
    assert package.reusable_cache_keys[1] == "strategy:default-derivation-strategy"


def test_symbolic_workspace_entry_matches_frozen_workspace_asset_for_teaching_sample():
    formal_workspace = hala_symbolic_formal_workspace_entry()
    live_workspace = hala_symbolic_workspace_entry(
        formal_workspace.expression_object.expression_text,
        workflow_kind=formal_workspace.workflow_contract.workflow_id,
        asset_kind=formal_workspace.primary_asset_pack.pack_id,
        expression_text=formal_workspace.expression_object.expression_text,
        sample_id=formal_workspace.acceptance_sample_id,
    )

    assert live_workspace.status == formal_workspace.status
    assert live_workspace.acceptance_sample_id == formal_workspace.acceptance_sample_id
    assert live_workspace.frozen_objects == formal_workspace.frozen_objects
    assert live_workspace.desktop_shell_entry == formal_workspace.desktop_shell_entry
    assert live_workspace.scheduler_entry == formal_workspace.scheduler_entry
    assert live_workspace.project_space_entry == formal_workspace.project_space_entry
    assert live_workspace.workspace_targets == formal_workspace.workspace_targets
    assert live_workspace.acceptance_report == formal_workspace.acceptance_report
    assert live_workspace.expression_object == formal_workspace.expression_object
    assert live_workspace.node_tag_table == formal_workspace.node_tag_table
    assert (
        live_workspace.ir_version_descriptor
        == formal_workspace.ir_version_descriptor
    )
    assert (
        live_workspace.shared_subexpression_index
        == formal_workspace.shared_subexpression_index
    )


def test_symbolic_formal_asset_pack_ledger_returns_typed_entries():
    ledger = hala_symbolic_formal_asset_pack_ledger()

    assert tuple(entry.formal_asset_pack.pack_id for entry in ledger) == (
        SymbolicAssetPackageKind.RESULT_OBJECT,
        SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
        SymbolicAssetPackageKind.HYBRID_SAMPLE,
    )
    assert all(isinstance(entry, SymbolicFormalAssetPackLedgerEntry) for entry in ledger)
    assert all(
        entry.payload
        == hala_symbolic_formal_asset_pack_payload(entry.formal_asset_pack.pack_id)
        for entry in ledger
    )


def test_symbolic_formal_asset_pack_ledger_find_accepts_enum_and_string():
    enum_match = hala_symbolic_formal_asset_pack_ledger_find(
        SymbolicAssetPackageKind.RESULT_OBJECT
    )
    string_match = hala_symbolic_formal_asset_pack_ledger_find(
        SymbolicAssetPackageKind.RESULT_OBJECT.value
    )

    assert isinstance(enum_match, SymbolicFormalAssetPackLedgerEntry)
    assert enum_match == string_match
    assert enum_match.payload.asset_path == (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
    )


def test_symbolic_formal_asset_pack_ledger_find_returns_none_for_unknown():
    assert hala_symbolic_formal_asset_pack_ledger_find("missing-pack") is None


def test_symbolic_formal_asset_pack_ledger_helpers_are_public_exports():
    assert "hala_symbolic_formal_asset_pack_ledger" in symbolic.__all__
    assert "hala_symbolic_formal_asset_pack_ledger_find" in symbolic.__all__


def test_symbolic_formal_asset_pack_document_helpers_preserve_bundle_documents():
    documents = hala_symbolic_formal_asset_pack_documents()
    result_object_path = (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
    )

    assert tuple(documents) == tuple(
        entry.formal_asset_pack.asset_path for entry in hala_symbolic_formal_asset_pack_ledger()
    )
    assert hala_symbolic_formal_asset_pack_document(result_object_path) == (
        hala_symbolic_formal_asset_pack_payload(SymbolicAssetPackageKind.RESULT_OBJECT).to_dict()
    )


def test_symbolic_formal_asset_pack_document_read_round_trips_checked_in_json():
    assert hala_symbolic_formal_asset_pack_document_read(
        "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json"
    ) == symbolic_assets.hala_symbolic_asset_text("rewrite_cache_template")


def test_symbolic_formal_asset_pack_document_helpers_reject_unknown_assets():
    assert hala_symbolic_formal_asset_pack_document("missing-pack.json") is None
    with pytest.raises(
        KeyError,
        match="unknown symbolic formal asset pack document: missing-pack.json",
    ):
        hala_symbolic_formal_asset_pack_document_read("missing-pack.json")


def test_symbolic_formal_asset_pack_document_helpers_are_public_exports():
    assert "hala_symbolic_formal_asset_pack_documents" in symbolic.__all__
    assert "hala_symbolic_formal_asset_pack_document" in symbolic.__all__
    assert "hala_symbolic_formal_asset_pack_document_read" in symbolic.__all__


def test_symbolic_formal_asset_pack_payload_rejects_unknown_pack():
    with pytest.raises(KeyError, match="unknown symbolic formal asset pack"):
        hala_symbolic_formal_asset_pack_payload("unknown-pack")


def test_symbolic_formal_object_carriers_returns_frozen_object_ledger():
    carriers = hala_symbolic_formal_object_carriers()

    assert tuple(carriers) == (
        "expression-object",
        "node-tag-table",
        "shared-subexpression-index",
        "ir-version-descriptor",
    )
    assert isinstance(carriers["expression-object"], SymbolicExpressionObject)
    assert isinstance(carriers["node-tag-table"], tuple)
    assert carriers["node-tag-table"]
    assert all(
        isinstance(entry, SymbolicNodeTagTableEntry)
        for entry in carriers["node-tag-table"]
    )
    assert isinstance(
        carriers["shared-subexpression-index"],
        SymbolicSharedSubexpressionIndex,
    )
    assert isinstance(
        carriers["ir-version-descriptor"],
        SymbolicIrVersionDescriptor,
    )


def test_symbolic_formal_object_carriers_is_public_export():
    assert "hala_symbolic_formal_object_carriers" in symbolic.__all__


def test_symbolic_formal_object_ledger_returns_typed_entries():
    ledger = hala_symbolic_formal_object_ledger()

    assert tuple(entry.formal_object.object_id for entry in ledger) == (
        "expression-object",
        "node-tag-table",
        "shared-subexpression-index",
        "ir-version-descriptor",
    )
    assert all(isinstance(entry, SymbolicFormalObjectLedgerEntry) for entry in ledger)
    assert all(
        entry.payload == hala_symbolic_formal_object_payload(entry.formal_object.object_id)
        for entry in ledger
    )


def test_symbolic_formal_object_ledger_find_returns_validated_entry():
    entry = hala_symbolic_formal_object_ledger_find("shared-subexpression-index")

    assert isinstance(entry, SymbolicFormalObjectLedgerEntry)
    assert entry.formal_object.asset_path.endswith("#shared_subexpression_index")
    assert isinstance(entry.payload, SymbolicSharedSubexpressionIndex)


def test_symbolic_formal_object_ledger_find_returns_none_for_unknown():
    assert hala_symbolic_formal_object_ledger_find("missing-object") is None


def test_symbolic_formal_object_ledger_helpers_are_public_exports():
    assert "hala_symbolic_formal_object_ledger" in symbolic.__all__
    assert "hala_symbolic_formal_object_ledger_find" in symbolic.__all__


def test_symbolic_formal_object_document_helpers_preserve_fragment_documents():
    documents = hala_symbolic_formal_object_documents()
    shared_subexpression_locator = (
        "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json"
        "#shared_subexpression_index"
    )
    document = hala_symbolic_formal_object_document(shared_subexpression_locator)

    assert tuple(documents) == tuple(
        entry.formal_object.asset_path for entry in hala_symbolic_formal_object_ledger()
    )
    assert document == hala_symbolic_formal_object_payload(
        "shared-subexpression-index"
    ).to_dict()


def test_symbolic_formal_object_document_read_resolves_checked_in_fragment():
    locator = (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
        "#ir_version_descriptor"
    )

    assert json.loads(hala_symbolic_formal_object_document_read(locator)) == (
        hala_symbolic_formal_object_document(locator)
    )


def test_symbolic_formal_object_document_helpers_reject_unknown_assets():
    assert hala_symbolic_formal_object_document("missing-object.json#payload") is None
    with pytest.raises(
        KeyError,
        match="unknown symbolic formal object document: missing-object.json#payload",
    ):
        hala_symbolic_formal_object_document_read("missing-object.json#payload")


def test_symbolic_formal_object_document_helpers_are_public_exports():
    assert "hala_symbolic_formal_object_documents" in symbolic.__all__
    assert "hala_symbolic_formal_object_document" in symbolic.__all__
    assert "hala_symbolic_formal_object_document_read" in symbolic.__all__


def test_symbolic_formal_object_payload_is_public_export():
    assert "hala_symbolic_formal_object_payload" in symbolic.__all__


def test_symbolic_formal_workspace_entry_returns_typed_payload():
    payload = hala_symbolic_formal_workspace_entry()

    assert isinstance(payload, SymbolicWorkspaceEntry)
    assert payload.acceptance_sample_id == "teaching-shared-binomial"
    assert payload.status == "ok"


def test_symbolic_formal_workspace_entry_is_public_export():
    assert "hala_symbolic_formal_workspace_entry" in symbolic.__all__


def test_symbolic_formal_asset_document_helpers_preserve_stage_packet_documents():
    documents = hala_symbolic_formal_asset_documents()
    first_usable_document = hala_symbolic_formal_asset_document("first_usable_packet.json")
    capability_document = hala_symbolic_formal_asset_document(
        "capabilities/formal_modeling_domain_capability.json"
    )

    assert tuple(documents) == tuple(
        symbolic_assets._ASSET_FILES[name] for name in hala_symbolic_formal_asset_names()
    )
    assert documents["first_usable_packet.json"] == first_usable_document
    assert first_usable_document == hala_symbolic_formal_asset("first_usable_packet").to_dict()
    assert capability_document == hala_symbolic_formal_asset(
        "formal_modeling_domain_capability"
    ).to_dict()


def test_symbolic_formal_asset_document_read_round_trips_checked_in_json():
    assert hala_symbolic_formal_asset_document_read(
        "first_usable_packet.json"
    ) == symbolic_assets.hala_symbolic_asset_text("first_usable_packet")


def test_symbolic_formal_asset_document_helpers_reject_unknown_assets():
    assert hala_symbolic_formal_asset_document("missing-formal-asset.json") is None
    with pytest.raises(
        KeyError,
        match="unknown symbolic formal asset document: missing-formal-asset.json",
    ):
        hala_symbolic_formal_asset_document_read("missing-formal-asset.json")


def test_symbolic_formal_asset_document_helpers_are_public_exports():
    assert "hala_symbolic_formal_asset_documents" in symbolic.__all__
    assert "hala_symbolic_formal_asset_document" in symbolic.__all__
    assert "hala_symbolic_formal_asset_document_read" in symbolic.__all__


def test_symbolic_formal_foundation_asset_names_returns_audited_freeze_set():
    names = hala_symbolic_formal_foundation_asset_names()

    assert names == (
        "foundation_packet",
        "foundation_freeze_snapshot",
        "workspace_entry",
        "shared_binomial_result_object",
        "rewrite_cache_template",
        "hybrid_symbolic_numeric_sample",
        "expression_tree_ir_teaching_sample",
        "lexer_parser_reproduction_sample",
        "hardware_promotion_evaluation",
        "foundation_delivery_audit",
    )


def test_symbolic_formal_foundation_asset_paths_match_audited_freeze_set():
    paths = hala_symbolic_formal_foundation_asset_paths()

    assert paths == (
        "foundation_packet.json",
        "acceptance_reports/foundation_freeze_snapshot.json",
        "workspace_entry.json",
        "packages/symbolic-result-object-package/shared_binomial_result_object.json",
        "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json",
        "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json",
        "teaching_samples/expression_tree_ir_teaching_sample.json",
        "research_samples/lexer_parser_reproduction_sample.json",
        "performance_profiles/hardware_promotion_evaluation.json",
        "acceptance_reports/foundation_delivery_audit.json",
    )


def test_symbolic_formal_foundation_asset_name_helpers_are_public_exports():
    assert "hala_symbolic_formal_foundation_asset_names" in symbolic.__all__
    assert "hala_symbolic_formal_foundation_asset_paths" in symbolic.__all__


def test_symbolic_formal_foundation_asset_returns_typed_bundle_payload():
    asset = hala_symbolic_formal_foundation_asset("workspace_entry")

    assert isinstance(asset, SymbolicWorkspaceEntry)
    assert asset.acceptance_sample_id == "teaching-shared-binomial"


def test_symbolic_formal_foundation_packet_freezes_workspace_targets():
    foundation_packet = symbolic_assets.hala_symbolic_formal_foundation_packet()
    workspace_entry = hala_symbolic_formal_workspace_entry()

    assert foundation_packet.workspace_targets == workspace_entry.workspace_targets
    assert foundation_packet.workspace_targets == (
        "hala://desktop/symbolic-workspace/expression-object",
        "hala://scheduler/symbolic-ir",
        "hala://project/symbolic-assets",
    )


def test_symbolic_formal_foundation_asset_path_returns_audited_bundle_path():
    assert (
        hala_symbolic_formal_foundation_asset_path("foundation_delivery_audit")
        == symbolic_assets.hala_symbolic_asset_path("foundation_delivery_audit")
    )


def test_symbolic_formal_foundation_asset_name_from_path_accepts_fragments():
    assert (
        hala_symbolic_formal_foundation_asset_name_from_path("workspace_entry.json#status")
        == "workspace_entry"
    )


def test_symbolic_formal_foundation_asset_from_path_returns_typed_fragment():
    assert hala_symbolic_formal_foundation_asset_from_path("workspace_entry.json#status") == "ok"


def test_symbolic_formal_foundation_asset_helpers_reject_non_foundation_assets():
    with pytest.raises(KeyError, match="unknown symbolic formal foundation asset: first_usable_packet"):
        hala_symbolic_formal_foundation_asset("first_usable_packet")

    with pytest.raises(
        KeyError,
        match="unknown symbolic formal foundation asset path: first_usable_packet.json",
    ):
        hala_symbolic_formal_foundation_asset_name_from_path("first_usable_packet.json")

    with pytest.raises(
        KeyError,
        match="unknown symbolic formal foundation asset path: first_usable_packet.json",
    ):
        hala_symbolic_formal_foundation_asset_from_path("first_usable_packet.json")


def test_symbolic_formal_foundation_asset_helpers_are_public_exports():
    assert "hala_symbolic_formal_foundation_asset" in symbolic.__all__
    assert "hala_symbolic_formal_foundation_asset_path" in symbolic.__all__
    assert "hala_symbolic_formal_foundation_asset_name_from_path" in symbolic.__all__
    assert "hala_symbolic_formal_foundation_asset_from_path" in symbolic.__all__


def test_symbolic_formal_foundation_asset_document_helpers_preserve_bundle_documents():
    documents = hala_symbolic_formal_foundation_asset_documents()
    workspace_document = hala_symbolic_formal_foundation_asset_document("workspace_entry.json")
    audit_document = hala_symbolic_formal_foundation_asset_document(
        "acceptance_reports/foundation_delivery_audit.json"
    )

    assert tuple(documents.keys()) == hala_symbolic_formal_foundation_asset_paths()
    assert documents["workspace_entry.json"] == workspace_document
    assert workspace_document == hala_symbolic_formal_foundation_asset("workspace_entry").to_dict()
    assert audit_document == hala_symbolic_formal_foundation_asset(
        "foundation_delivery_audit"
    ).to_dict()


def test_symbolic_formal_foundation_asset_document_read_round_trips_checked_in_json():
    assert hala_symbolic_formal_foundation_asset_document_read(
        "workspace_entry.json"
    ) == symbolic_assets.hala_symbolic_asset_text("workspace_entry")


def test_symbolic_formal_foundation_asset_document_helpers_reject_unknown_assets():
    assert hala_symbolic_formal_foundation_asset_document("missing-foundation-asset.json") is None
    with pytest.raises(
        KeyError,
        match="unknown symbolic formal foundation asset document: missing-foundation-asset.json",
    ):
        hala_symbolic_formal_foundation_asset_document_read("missing-foundation-asset.json")


def test_symbolic_formal_foundation_asset_document_helpers_are_public_exports():
    assert "hala_symbolic_formal_foundation_asset_documents" in symbolic.__all__
    assert "hala_symbolic_formal_foundation_asset_document" in symbolic.__all__
    assert "hala_symbolic_formal_foundation_asset_document_read" in symbolic.__all__


def test_symbolic_formal_foundation_asset_ledger_returns_typed_entries():
    ledger = hala_symbolic_formal_foundation_asset_ledger()

    assert tuple(entry.asset_name for entry in ledger) == (
        hala_symbolic_formal_foundation_asset_names()
    )
    assert tuple(entry.asset_path for entry in ledger) == (
        hala_symbolic_formal_foundation_asset_paths()
    )
    assert all(isinstance(entry, SymbolicFormalFoundationAssetLedgerEntry) for entry in ledger)
    assert all(
        entry.payload == hala_symbolic_formal_foundation_asset(entry.asset_name)
        for entry in ledger
    )


def test_symbolic_formal_foundation_asset_ledger_find_returns_bundle_entry():
    entry = hala_symbolic_formal_foundation_asset_ledger_find("workspace_entry")

    assert isinstance(entry, SymbolicFormalFoundationAssetLedgerEntry)
    assert entry.asset_path == "workspace_entry.json"
    assert isinstance(entry.payload, SymbolicWorkspaceEntry)
    assert entry.payload.acceptance_sample_id == "teaching-shared-binomial"


def test_symbolic_formal_foundation_asset_ledger_find_returns_none_for_unknown():
    assert hala_symbolic_formal_foundation_asset_ledger_find("missing-foundation-asset") is None


def test_symbolic_formal_foundation_asset_ledger_helpers_are_public_exports():
    assert "hala_symbolic_formal_foundation_asset_ledger" in symbolic.__all__
    assert "hala_symbolic_formal_foundation_asset_ledger_find" in symbolic.__all__


def test_symbolic_formal_delivery_asset_digests_returns_typed_entries():
    digests = hala_symbolic_formal_delivery_asset_digests()
    audit = symbolic_assets.hala_symbolic_formal_foundation_delivery_audit()

    assert digests == audit.asset_digests
    assert len(digests) == audit.asset_count
    assert all(isinstance(item, SymbolicDeliveryAssetDigest) for item in digests)


def test_symbolic_formal_delivery_asset_digest_find_returns_descriptor():
    digest = hala_symbolic_formal_delivery_asset_digest_find("foundation_packet.json")

    assert isinstance(digest, SymbolicDeliveryAssetDigest)
    assert digest.asset_path == "foundation_packet.json"
    assert SymbolicDeliveryCategory.DIAGNOSTICS in digest.delivery_categories


def test_symbolic_formal_delivery_asset_digest_find_returns_none_for_unknown():
    assert hala_symbolic_formal_delivery_asset_digest_find("missing-foundation-asset.json") is None


def test_symbolic_formal_delivery_category_assets_filters_audit_assets():
    assert hala_symbolic_formal_delivery_category_assets(
        SymbolicDeliveryCategory.PUBLIC_SAMPLES
    ) == (
        "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json",
        "teaching_samples/expression_tree_ir_teaching_sample.json",
        "research_samples/lexer_parser_reproduction_sample.json",
    )
    assert hala_symbolic_formal_delivery_category_assets("missing-category") == ()


def test_symbolic_formal_checked_in_asset_drift_helpers_surface_audit_drifts(monkeypatch):
    assert hala_symbolic_formal_checked_in_asset_drifts() == ()
    assert hala_symbolic_formal_checked_in_asset_drift_find("foundation_packet.json") is None

    audit = symbolic_assets.hala_symbolic_formal_foundation_delivery_audit()
    drift = SymbolicCheckedInAssetDrift(
        asset_name="foundation_packet",
        asset_path="foundation_packet.json",
        drift_kind="content_drift",
        generated_sha256="1" * 64,
        checked_in_sha256="2" * 64,
    )

    monkeypatch.setattr(
        symbolic_assets,
        "hala_symbolic_formal_foundation_delivery_audit",
        lambda: replace(
            audit,
            checked_in_asset_match=False,
            checked_in_asset_drift_count=1,
            checked_in_asset_drifts=(drift,),
        ),
    )

    assert hala_symbolic_formal_checked_in_asset_drifts() == (drift,)
    assert hala_symbolic_formal_checked_in_asset_drift_find("foundation_packet.json") == drift


def test_symbolic_formal_foundation_manifest_indexes_delivery_and_ledger_views():
    manifest = hala_symbolic_formal_foundation_manifest()

    assert manifest["packet"] == symbolic.HALA_SYMBOLIC_FOUNDATION_PACKET
    assert manifest["stage"] == SymbolicStage.FOUNDATION_FREEZE.value
    assert manifest["delivery_audit_asset"] == "acceptance_reports/foundation_delivery_audit.json"
    assert manifest["foundation_ready"] is True
    assert manifest["audit_ready"] is True
    assert manifest["required_delivery_categories"] == tuple(
        item.value for item in SymbolicDeliveryCategory
    )
    assert manifest["missing_delivery_categories"] == ()
    assert manifest["foundation_assets"]["foundation_delivery_audit"] == (
        "acceptance_reports/foundation_delivery_audit.json"
    )
    assert manifest["delivery_asset_digests"]["foundation_packet.json"]["asset_path"] == (
        "foundation_packet.json"
    )
    assert manifest["delivery_category_assets"]["templates"] == (
        "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json",
        "research_samples/lexer_parser_reproduction_sample.json",
    )
    assert manifest["checked_in_asset_drifts"] == {}
    assert manifest["formal_object_assets"]["expression-object"] == (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
        "#expression_object"
    )
    assert manifest["formal_asset_pack_assets"]["symbolic-result-object-package"] == (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
    )


def test_symbolic_formal_delivery_query_helpers_are_public_exports():
    assert "hala_symbolic_formal_delivery_asset_digests" in symbolic.__all__
    assert "hala_symbolic_formal_delivery_asset_digest_find" in symbolic.__all__
    assert "hala_symbolic_formal_delivery_category_assets" in symbolic.__all__
    assert "hala_symbolic_formal_checked_in_asset_drifts" in symbolic.__all__
    assert "hala_symbolic_formal_checked_in_asset_drift_find" in symbolic.__all__
    assert "hala_symbolic_formal_foundation_manifest" in symbolic.__all__


def test_symbolic_formal_workflow_contracts_returns_typed_registry():
    workflows = hala_symbolic_formal_workflow_contracts()

    assert tuple(item.workflow_id for item in workflows) == (
        SymbolicWorkflowKind.MODELING_DOMAIN,
        SymbolicWorkflowKind.PARSE_ASSET_LOAD,
        SymbolicWorkflowKind.RULE_STRATEGY,
    )
    assert all(isinstance(item, SymbolicWorkflowContract) for item in workflows)


def test_symbolic_formal_workflow_contract_find_accepts_enum_and_string():
    enum_match = hala_symbolic_formal_workflow_contract_find(
        SymbolicWorkflowKind.RULE_STRATEGY
    )
    string_match = hala_symbolic_formal_workflow_contract_find(
        SymbolicWorkflowKind.RULE_STRATEGY.value
    )

    assert isinstance(enum_match, SymbolicWorkflowContract)
    assert enum_match == string_match
    assert (
        enum_match.benchmark_reference
        == "maple-rule-template-and-result-interpretation-threshold"
    )


def test_symbolic_formal_workflow_contract_find_returns_none_for_unknown():
    assert hala_symbolic_formal_workflow_contract_find("missing-workflow") is None


def test_symbolic_formal_workflow_contract_helpers_are_public_exports():
    assert "hala_symbolic_formal_workflow_contracts" in symbolic.__all__
    assert "hala_symbolic_formal_workflow_contract_find" in symbolic.__all__


def test_symbolic_formal_template_assets_returns_typed_registry():
    template_assets = hala_symbolic_formal_template_assets()

    assert tuple(item.asset_id for item in template_assets) == (
        "expression_tree_ir_teaching_sample",
        "lexer_parser_reproduction_sample",
        "hardware_promotion_evaluation",
    )
    assert all(isinstance(item, SymbolicTemplateAsset) for item in template_assets)


def test_symbolic_formal_template_asset_find_returns_descriptor():
    template_asset = hala_symbolic_formal_template_asset_find(
        "lexer_parser_reproduction_sample"
    )

    assert isinstance(template_asset, SymbolicTemplateAsset)
    assert template_asset.scenario_name == "lexer-parser-research-reproduction"


def test_symbolic_formal_template_asset_find_returns_none_for_unknown():
    assert hala_symbolic_formal_template_asset_find("missing-template-asset") is None


def test_symbolic_formal_template_asset_helpers_are_public_exports():
    assert "hala_symbolic_formal_template_assets" in symbolic.__all__
    assert "hala_symbolic_formal_template_asset_find" in symbolic.__all__


def test_symbolic_formal_hardware_paths_returns_typed_registry():
    hardware_paths = hala_symbolic_formal_hardware_paths()

    assert tuple(item.path_id for item in hardware_paths) == (
        SymbolicHardwarePathKind.AVX2_TOKEN_SCAN,
        SymbolicHardwarePathKind.AVX512_PATTERN_BATCH,
        SymbolicHardwarePathKind.CUDA_HYBRID_SUBTASK,
    )
    assert all(isinstance(item, SymbolicHardwarePath) for item in hardware_paths)


def test_symbolic_formal_hardware_path_find_accepts_enum_and_string():
    enum_match = hala_symbolic_formal_hardware_path_find(
        SymbolicHardwarePathKind.AVX2_TOKEN_SCAN
    )
    string_match = hala_symbolic_formal_hardware_path_find(
        SymbolicHardwarePathKind.AVX2_TOKEN_SCAN.value
    )

    assert isinstance(enum_match, SymbolicHardwarePath)
    assert enum_match == string_match
    assert enum_match.promoted_to_mainline is True


def test_symbolic_formal_hardware_path_find_returns_none_for_unknown():
    assert hala_symbolic_formal_hardware_path_find("missing-hardware-path") is None


def test_symbolic_formal_hardware_path_helpers_are_public_exports():
    assert "hala_symbolic_formal_hardware_paths" in symbolic.__all__
    assert "hala_symbolic_formal_hardware_path_find" in symbolic.__all__


def test_symbolic_formal_external_bridges_returns_empty_typed_registry():
    external_bridges = hala_symbolic_formal_external_bridges()

    assert external_bridges == ()
    assert all(isinstance(item, SymbolicExternalBridge) for item in external_bridges)


def test_symbolic_formal_external_bridge_find_returns_none_for_unknown():
    assert hala_symbolic_formal_external_bridge_find("missing-external-bridge") is None


def test_symbolic_formal_external_bridge_helpers_are_public_exports():
    assert "hala_symbolic_formal_external_bridges" in symbolic.__all__
    assert "hala_symbolic_formal_external_bridge_find" in symbolic.__all__


def test_symbolic_status_catalog_returns_frozen_foundation_registry():
    catalog = hala_symbolic_status_catalog()

    assert tuple(item.status_name for item in catalog) == (
        "ok",
        "null_pointer",
        "invalid_argument",
        "allocation_failed",
        "null_tree",
        "invalid_tree",
        "index_build_failed",
        "index_lookup_failed",
        "workflow_error",
        "asset_package_error",
        "acceptance_sample_error",
    )
    assert all(isinstance(item, SymbolicStatusDescriptor) for item in catalog)


def test_symbolic_status_descriptor_accepts_status_name_and_diagnostic_tag():
    descriptor_by_name = hala_symbolic_status_descriptor("invalid_tree")
    descriptor_by_tag = hala_symbolic_status_descriptor("HALA_SYMBOLIC_INVALID_TREE")

    assert descriptor_by_name == descriptor_by_tag
    assert descriptor_by_name is not None
    assert descriptor_by_name.severity.value == "error"
    assert descriptor_by_name.default_message == (
        "symbolic foundation rejected an invalid expression tree"
    )
    assert hala_symbolic_status_diagnostic_tag("invalid_tree") == (
        "HALA_SYMBOLIC_INVALID_TREE"
    )
    assert hala_symbolic_status_name("HALA_SYMBOLIC_INVALID_TREE") == "invalid_tree"
    assert hala_symbolic_status_message("workflow_error") == (
        "symbolic foundation rejected the requested workflow contract"
    )


def test_symbolic_status_catalog_exposes_native_codes_when_available():
    catalog = hala_symbolic_status_catalog()

    if any(item.status_code is not None for item in catalog):
        assert all(item.status_code is not None for item in catalog)
        ok_descriptor = hala_symbolic_status_descriptor("ok")
        assert ok_descriptor is not None
        assert hala_symbolic_status_descriptor(ok_descriptor.status_code) == ok_descriptor
    else:
        assert all(item.status_code is None for item in catalog)


def test_symbolic_status_helpers_are_public_exports():
    assert "SymbolicStatusDescriptor" in symbolic.__all__
    assert "hala_symbolic_status_catalog" in symbolic.__all__
    assert "hala_symbolic_status_descriptor" in symbolic.__all__
    assert "hala_symbolic_status_diagnostic_tag" in symbolic.__all__
    assert "hala_symbolic_status_message" in symbolic.__all__
    assert "hala_symbolic_status_name" in symbolic.__all__


def test_symbolic_formal_capability_commitments_returns_typed_registry():
    commitments = hala_symbolic_formal_capability_commitments()

    assert tuple(item.capability_id for item in commitments) == (
        "formal-expression-object-carrier",
        "parser-tag-interpretation-contract",
        "rule-rewrite-cache-routing",
        "workspace-routing-entry",
        "foundation-delivery-coverage-audit",
        "hardware-promotion-evaluation",
    )
    assert all(isinstance(item, SymbolicCapabilityCommitment) for item in commitments)


def test_symbolic_formal_capability_commitment_find_returns_formal_descriptor():
    commitment = hala_symbolic_formal_capability_commitment_find("workspace-routing-entry")

    assert isinstance(commitment, SymbolicCapabilityCommitment)
    assert commitment.review_stage == SymbolicStage.CROSS_MODULE
    assert commitment.supporting_assets == (
        "workspace_entry.json",
        "packages/symbolic-result-object-package/shared_binomial_result_object.json",
        "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json",
    )


def test_symbolic_formal_capability_commitment_find_returns_none_for_unknown():
    assert (
        hala_symbolic_formal_capability_commitment_find("missing-capability-commitment")
        is None
    )


def test_symbolic_formal_capability_commitment_helpers_are_public_exports():
    assert "hala_symbolic_formal_capability_commitments" in symbolic.__all__
    assert "hala_symbolic_formal_capability_commitment_find" in symbolic.__all__


def test_symbolic_formal_foundation_registry_document_helpers_preserve_documents():
    workflow_documents = hala_symbolic_formal_workflow_contract_documents()
    template_documents = hala_symbolic_formal_template_asset_documents()
    hardware_documents = hala_symbolic_formal_hardware_path_documents()
    external_documents = hala_symbolic_formal_external_bridge_documents()
    capability_documents = hala_symbolic_formal_capability_commitment_documents()
    stage_documents = hala_symbolic_formal_stage_milestone_documents()

    assert tuple(workflow_documents) == tuple(
        item.workflow_id.value for item in hala_symbolic_formal_workflow_contracts()
    )
    assert hala_symbolic_formal_workflow_contract_document(
        SymbolicWorkflowKind.RULE_STRATEGY
    ) == hala_symbolic_formal_workflow_contract_find(
        SymbolicWorkflowKind.RULE_STRATEGY
    ).to_dict()

    assert tuple(template_documents) == tuple(
        item.asset_id for item in hala_symbolic_formal_template_assets()
    )
    assert hala_symbolic_formal_template_asset_document(
        "lexer_parser_reproduction_sample"
    ) == hala_symbolic_formal_template_asset_find(
        "lexer_parser_reproduction_sample"
    ).to_dict()

    assert tuple(hardware_documents) == tuple(
        item.path_id.value for item in hala_symbolic_formal_hardware_paths()
    )
    assert hala_symbolic_formal_hardware_path_document(
        SymbolicHardwarePathKind.AVX2_TOKEN_SCAN
    ) == hala_symbolic_formal_hardware_path_find(
        SymbolicHardwarePathKind.AVX2_TOKEN_SCAN
    ).to_dict()

    assert tuple(capability_documents) == tuple(
        item.capability_id for item in hala_symbolic_formal_capability_commitments()
    )
    assert hala_symbolic_formal_capability_commitment_document(
        "workspace-routing-entry"
    ) == hala_symbolic_formal_capability_commitment_find(
        "workspace-routing-entry"
    ).to_dict()

    assert external_documents == {}
    assert hala_symbolic_formal_external_bridge_document("missing-external-bridge") is None

    assert tuple(stage_documents) == tuple(
        item.stage.value for item in hala_symbolic_formal_stage_milestones()
    )
    assert hala_symbolic_formal_stage_milestone_document(
        SymbolicStage.PERFORMANCE_CLOSURE
    ) == hala_symbolic_formal_stage_milestone_find(
        SymbolicStage.PERFORMANCE_CLOSURE
    ).to_dict()


def test_symbolic_formal_foundation_registry_document_reads_round_trip_canonical_json():
    assert json.loads(
        hala_symbolic_formal_workflow_contract_document_read(
            SymbolicWorkflowKind.MODELING_DOMAIN
        )
    ) == hala_symbolic_formal_workflow_contract_document(
        SymbolicWorkflowKind.MODELING_DOMAIN
    )
    assert json.loads(
        hala_symbolic_formal_template_asset_document_read(
            "hardware_promotion_evaluation"
        )
    ) == hala_symbolic_formal_template_asset_document("hardware_promotion_evaluation")
    assert json.loads(
        hala_symbolic_formal_hardware_path_document_read(
            SymbolicHardwarePathKind.CUDA_HYBRID_SUBTASK
        )
    ) == hala_symbolic_formal_hardware_path_document(
        SymbolicHardwarePathKind.CUDA_HYBRID_SUBTASK
    )
    assert json.loads(
        hala_symbolic_formal_capability_commitment_document_read(
            "foundation-delivery-coverage-audit"
        )
    ) == hala_symbolic_formal_capability_commitment_document(
        "foundation-delivery-coverage-audit"
    )
    assert json.loads(
        hala_symbolic_formal_stage_milestone_document_read(
            SymbolicStage.PERFORMANCE_CLOSURE
        )
    ) == hala_symbolic_formal_stage_milestone_document(
        SymbolicStage.PERFORMANCE_CLOSURE
    )


def test_symbolic_formal_foundation_registry_document_helpers_reject_unknown_ids():
    assert hala_symbolic_formal_workflow_contract_document("missing-workflow") is None
    assert hala_symbolic_formal_template_asset_document("missing-template-asset") is None
    assert hala_symbolic_formal_hardware_path_document("missing-hardware-path") is None
    assert hala_symbolic_formal_external_bridge_document("missing-external-bridge") is None
    assert (
        hala_symbolic_formal_capability_commitment_document("missing-capability-commitment")
        is None
    )
    assert hala_symbolic_formal_stage_milestone_document("missing-stage") is None

    with pytest.raises(KeyError, match="unknown symbolic formal workflow contract"):
        hala_symbolic_formal_workflow_contract_document_read("missing-workflow")
    with pytest.raises(KeyError, match="unknown symbolic formal template asset"):
        hala_symbolic_formal_template_asset_document_read("missing-template-asset")
    with pytest.raises(KeyError, match="unknown symbolic formal hardware path"):
        hala_symbolic_formal_hardware_path_document_read("missing-hardware-path")
    with pytest.raises(KeyError, match="unknown symbolic formal external bridge"):
        hala_symbolic_formal_external_bridge_document_read("missing-external-bridge")
    with pytest.raises(KeyError, match="unknown symbolic formal capability commitment"):
        hala_symbolic_formal_capability_commitment_document_read(
            "missing-capability-commitment"
        )
    with pytest.raises(KeyError, match="unknown symbolic formal stage milestone"):
        hala_symbolic_formal_stage_milestone_document_read("missing-stage")


def test_symbolic_formal_foundation_registry_document_helpers_are_public_exports():
    assert "hala_symbolic_formal_workflow_contract_documents" in symbolic.__all__
    assert "hala_symbolic_formal_workflow_contract_document" in symbolic.__all__
    assert "hala_symbolic_formal_workflow_contract_document_read" in symbolic.__all__
    assert "hala_symbolic_formal_template_asset_documents" in symbolic.__all__
    assert "hala_symbolic_formal_template_asset_document" in symbolic.__all__
    assert "hala_symbolic_formal_template_asset_document_read" in symbolic.__all__
    assert "hala_symbolic_formal_hardware_path_documents" in symbolic.__all__
    assert "hala_symbolic_formal_hardware_path_document" in symbolic.__all__
    assert "hala_symbolic_formal_hardware_path_document_read" in symbolic.__all__
    assert "hala_symbolic_formal_external_bridge_documents" in symbolic.__all__
    assert "hala_symbolic_formal_external_bridge_document" in symbolic.__all__
    assert "hala_symbolic_formal_external_bridge_document_read" in symbolic.__all__
    assert "hala_symbolic_formal_capability_commitment_documents" in symbolic.__all__
    assert "hala_symbolic_formal_capability_commitment_document" in symbolic.__all__
    assert "hala_symbolic_formal_capability_commitment_document_read" in symbolic.__all__
    assert "hala_symbolic_formal_stage_milestone_documents" in symbolic.__all__
    assert "hala_symbolic_formal_stage_milestone_document" in symbolic.__all__
    assert "hala_symbolic_formal_stage_milestone_document_read" in symbolic.__all__


def test_symbolic_formal_stage_milestones_returns_typed_registry():
    milestones = hala_symbolic_formal_stage_milestones()

    assert tuple(item.stage for item in milestones) == (
        SymbolicStage.FOUNDATION_FREEZE,
        SymbolicStage.FIRST_USABLE,
        SymbolicStage.CROSS_MODULE,
        SymbolicStage.PERFORMANCE_CLOSURE,
    )
    assert all(isinstance(item, SymbolicStageMilestone) for item in milestones)


def test_symbolic_formal_stage_milestone_find_accepts_enum_and_string():
    enum_match = hala_symbolic_formal_stage_milestone_find(SymbolicStage.CROSS_MODULE)
    string_match = hala_symbolic_formal_stage_milestone_find(
        SymbolicStage.CROSS_MODULE.value
    )

    assert isinstance(enum_match, SymbolicStageMilestone)
    assert enum_match == string_match
    assert enum_match.promotion_targets == ("performance-closure-hardware-review",)


def test_symbolic_formal_stage_milestone_find_returns_none_for_unknown():
    assert hala_symbolic_formal_stage_milestone_find("missing-stage") is None


def test_symbolic_formal_stage_milestone_helpers_are_public_exports():
    assert "hala_symbolic_formal_stage_milestones" in symbolic.__all__
    assert "hala_symbolic_formal_stage_milestone_find" in symbolic.__all__


def test_symbolic_validate_formal_asset_packs_returns_all_frozen_packages():
    payloads = hala_symbolic_validate_formal_asset_packs()

    assert tuple(payloads) == (
        "symbolic-result-object-package",
        "rule-and-rewrite-cache-package",
        "hybrid-symbolic-numeric-sample-package",
    )
    assert isinstance(
        payloads["symbolic-result-object-package"],
        SymbolicResultObjectPackage,
    )
    assert isinstance(
        payloads["rule-and-rewrite-cache-package"],
        SymbolicRuleRewriteCachePackage,
    )
    assert isinstance(
        payloads["hybrid-symbolic-numeric-sample-package"],
        SymbolicHybridSamplePackage,
    )


def test_symbolic_validate_formal_foundation_assets_rejects_formal_object_registry_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            formal_objects = [dict(item) for item in payload["formal_objects"]]
            formal_objects[0]["object_id"] = "broken-expression-object"
            drifted["formal_objects"] = formal_objects
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_FORMAL_OBJECTS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_formal_asset_pack_id_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_freeze_snapshot":
            drifted = dict(payload)
            drifted["formal_asset_pack_ids"] = ["broken-pack"] + payload["formal_asset_pack_ids"][1:]
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_FORMAL_ASSET_PACK_IDS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_formal_asset_pack_descriptor_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            formal_asset_packs = [dict(item) for item in payload["formal_asset_packs"]]
            formal_asset_packs[0]["workflow_mask"] = [
                "input-parsing-and-formula-asset-loading"
            ]
            drifted["formal_asset_packs"] = formal_asset_packs
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_FORMAL_ASSET_PACKS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_workflow_descriptor_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            workflows = [dict(item) for item in payload["workflows"]]
            workflows[0]["benchmark_reference"] = "broken-workflow-benchmark"
            drifted["workflows"] = workflows
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_WORKFLOW_RECORDS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_acceptance_sample_descriptor_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            acceptance_samples = [dict(item) for item in payload["acceptance_samples"]]
            acceptance_samples[0]["scenario_name"] = "broken-acceptance-scenario"
            drifted["acceptance_samples"] = acceptance_samples
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_ACCEPTANCE_SAMPLE_RECORDS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_template_asset_descriptor_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            template_assets = [dict(item) for item in payload["template_assets"]]
            template_assets[0]["scenario_name"] = "broken-template-scenario"
            drifted["template_assets"] = template_assets
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_TEMPLATE_ASSET_RECORDS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_hardware_path_descriptor_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            hardware_paths = [dict(item) for item in payload["hardware_paths"]]
            hardware_paths[0]["promotion_rule"] = "broken-hardware-promotion-rule"
            drifted["hardware_paths"] = hardware_paths
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_HARDWARE_PATH_RECORDS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_capability_commitment_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            capability_commitments = [
                dict(item) for item in payload["capability_commitments"]
            ]
            capability_commitments[0]["review_rule"] = "broken-review-rule"
            drifted["capability_commitments"] = capability_commitments
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_COMMITMENT_RECORDS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_packet_stage_milestone_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            stage_milestones = [dict(item) for item in payload["stage_milestones"]]
            stage_milestones[0]["focus"] = "broken-foundation-packet-focus"
            drifted["stage_milestones"] = stage_milestones
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MILESTONE_RECORDS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_formal_foundation_packet_rejects_workspace_target_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            drifted["workspace_targets"] = [
                "hala://desktop/symbolic-workspace/expression-object",
                "hala://scheduler/symbolic-ir",
                "hala://project/broken-symbolic-assets",
            ]
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_TARGETS_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_foundation_packet()


def test_symbolic_formal_foundation_packet_rejects_external_bridge_descriptor_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json
    foundation = symbolic_assets._hala_symbolic_foundation_module()
    expected_bridge = foundation.SymbolicExternalBridge(
        bridge_id="legacy-cas-interop",
        upstream="legacy-cas-runtime",
        scope="cross-module",
        replacement_plan="freeze symbolic workspace routing through formal assets",
        exit_condition="all public workflows reuse frozen symbolic assets without legacy bridge hops",
        commitment=foundation.SymbolicCommitmentLevel.INTERNAL_VALIDATION,
    )

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_packet":
            drifted = dict(payload)
            drifted["external_bridges"] = [
                {
                    "bridge_id": expected_bridge.bridge_id,
                    "upstream": "drifted-legacy-cas-runtime",
                    "scope": expected_bridge.scope,
                    "replacement_plan": expected_bridge.replacement_plan,
                    "exit_condition": expected_bridge.exit_condition,
                    "commitment": expected_bridge.commitment.value,
                }
            ]
            return drifted
        return payload

    monkeypatch.setattr(
        foundation,
        "hala_symbolic_external_bridges",
        lambda: (expected_bridge,),
    )
    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_EXTERNAL_BRIDGES_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_foundation_packet()


def test_symbolic_validate_formal_foundation_assets_rejects_snapshot_evaluation_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_freeze_snapshot":
            drifted = dict(payload)
            evaluations = [dict(item) for item in payload["evaluations"]]
            evaluations[0]["workspace_status"] = "native_backend_pending"
            drifted["evaluations"] = evaluations
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_EVALUATIONS_BASELINE_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_snapshot_stage_milestone_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_freeze_snapshot":
            drifted = dict(payload)
            stage_milestones = [dict(item) for item in payload["stage_milestones"]]
            stage_milestones[0]["focus"] = "broken-stage-focus"
            drifted["stage_milestones"] = stage_milestones
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MILESTONES_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_formal_foundation_freeze_snapshot_rejects_external_bridge_id_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_freeze_snapshot":
            drifted = dict(payload)
            drifted["external_bridge_ids"] = ["stale-external-bridge"]
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_EXTERNAL_BRIDGE_IDS_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_foundation_freeze_snapshot()


def test_symbolic_validate_formal_foundation_assets_rejects_delivery_audit_digest_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_delivery_audit":
            drifted = dict(payload)
            asset_digests = [dict(item) for item in payload["asset_digests"]]
            asset_digests[0]["sha256"] = "0" * 64
            drifted["asset_digests"] = asset_digests
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_DIGESTS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_foundation_assets_rejects_delivery_audit_diagnostics_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "foundation_delivery_audit":
            drifted = dict(payload)
            diagnostics = [dict(item) for item in payload["diagnostics"]]
            diagnostics[0]["code"] = "HALA_SYMBOLIC_DELIVERY_AUDIT_BROKEN"
            drifted["diagnostics"] = diagnostics
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_DIAGNOSTICS_MISMATCH",
    ):
        hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)


def test_symbolic_validate_formal_object_carriers_rejects_unknown_root_tag(monkeypatch):
    original_loader = symbolic_assets.hala_symbolic_formal_asset_from_path
    expression_object_path = (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
        "#expression_object"
    )

    def _corrupt_loader(asset_path: str):
        payload = original_loader(asset_path)
        if asset_path == expression_object_path:
            return replace(payload, root_tag="NONEXISTENT_ROOT")
        return payload

    monkeypatch.setattr(
        symbolic_assets,
        "hala_symbolic_formal_asset_from_path",
        _corrupt_loader,
    )

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_OBJECT_ROOT_TAG_UNKNOWN",
    ):
        hala_symbolic_validate_formal_object_carriers()


def test_symbolic_formal_object_payload_rejects_root_tag_drift(monkeypatch):
    original_loader = symbolic_assets.hala_symbolic_formal_asset_from_path
    expression_object_path = (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
        "#expression_object"
    )

    def _drifted_loader(asset_path: str):
        payload = original_loader(asset_path)
        if asset_path == expression_object_path:
            return replace(payload, root_tag="BROKEN_ROOT_TAG")
        return payload

    monkeypatch.setattr(
        symbolic_assets,
        "hala_symbolic_formal_asset_from_path",
        _drifted_loader,
    )

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_OBJECT_ROOT_TAG_UNKNOWN",
    ):
        hala_symbolic_formal_object_payload("expression-object")


def test_symbolic_validate_formal_object_carriers_rejects_node_count_link_drift(
    monkeypatch,
):
    original_loader = symbolic_assets.hala_symbolic_formal_asset_from_path
    expression_object_path = (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
        "#expression_object"
    )

    def _drifted_loader(asset_path: str):
        payload = original_loader(asset_path)
        if asset_path == expression_object_path:
            return replace(payload, node_count=payload.node_count + 1)
        return payload

    monkeypatch.setattr(
        symbolic_assets,
        "hala_symbolic_formal_asset_from_path",
        _drifted_loader,
    )

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_NODE_COUNT_MISMATCH",
    ):
        hala_symbolic_validate_formal_object_carriers()


def test_symbolic_validate_formal_object_carriers_rejects_root_entry_hash_drift(
    monkeypatch,
):
    original_loader = symbolic_assets.hala_symbolic_formal_asset_from_path
    expression_object_path = (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
        "#expression_object"
    )

    def _drifted_loader(asset_path: str):
        payload = original_loader(asset_path)
        if asset_path == expression_object_path:
            return replace(payload, structural_hash=0)
        return payload

    monkeypatch.setattr(
        symbolic_assets,
        "hala_symbolic_formal_asset_from_path",
        _drifted_loader,
    )

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_ROOT_ENTRY_MISMATCH",
    ):
        hala_symbolic_validate_formal_object_carriers()


def test_symbolic_formal_workspace_entry_rejects_nested_expression_object_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "workspace_entry":
            drifted = dict(payload)
            expression_object = dict(payload["expression_object"])
            expression_object["root_tag"] = "BROKEN_ROOT_TAG"
            drifted["expression_object"] = expression_object
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_OBJECT_ROOT_TAG_UNKNOWN",
    ):
        hala_symbolic_formal_workspace_entry()


def test_symbolic_formal_workspace_entry_rejects_acceptance_report_drift(monkeypatch):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "workspace_entry":
            drifted = dict(payload)
            acceptance_report = dict(payload["acceptance_report"])
            acceptance_report["performance_score"] = 0.0
            drifted["acceptance_report"] = acceptance_report
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_ACCEPTANCE_REPORT_MISMATCH",
    ):
        hala_symbolic_formal_workspace_entry()


def test_symbolic_formal_workspace_entry_rejects_workflow_contract_drift(monkeypatch):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "workspace_entry":
            drifted = dict(payload)
            workflow_contract = dict(payload["workflow_contract"])
            workflow_contract["benchmark_reference"] = "broken-workflow-baseline"
            drifted["workflow_contract"] = workflow_contract
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_WORKFLOW_CONTRACT_MISMATCH",
    ):
        hala_symbolic_formal_workspace_entry()


def test_symbolic_validate_formal_object_carriers_rejects_node_tag_table_baseline_drift(
    monkeypatch,
):
    original_loader = symbolic_assets.hala_symbolic_formal_asset_from_path
    node_tag_table_path = (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
        "#node_tag_table"
    )

    def _drifted_loader(asset_path: str):
        payload = original_loader(asset_path)
        if asset_path == node_tag_table_path:
            return (replace(payload[0], tag_name="BROKEN_INTEGER"),) + payload[1:]
        return payload

    monkeypatch.setattr(
        symbolic_assets,
        "hala_symbolic_formal_asset_from_path",
        _drifted_loader,
    )

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE_BASELINE_MISMATCH",
    ):
        hala_symbolic_validate_formal_object_carriers()


def test_symbolic_validate_formal_asset_packs_rejects_workspace_target_drift(
    monkeypatch,
):
    original_loader = symbolic_assets.hala_symbolic_formal_asset_from_path
    result_object_path = (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
    )

    def _drifted_loader(asset_path: str):
        payload = original_loader(asset_path)
        if asset_path == result_object_path:
            return replace(
                payload,
                workspace_targets=(
                    "hala://desktop/symbolic-workspace/expression-object",
                    "hala://scheduler/symbolic-ir",
                    "hala://project/broken-symbolic-assets",
                ),
            )
        return payload

    monkeypatch.setattr(
        symbolic_assets,
        "hala_symbolic_formal_asset_from_path",
        _drifted_loader,
    )

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_PACK_WORKSPACE_TARGETS_MISMATCH",
    ):
        hala_symbolic_validate_formal_asset_packs()


def test_symbolic_formal_asset_pack_payload_rejects_workspace_target_drift(
    monkeypatch,
):
    original_loader = symbolic_assets.hala_symbolic_formal_asset_from_path
    result_object_path = (
        "packages/symbolic-result-object-package/shared_binomial_result_object.json"
    )

    def _drifted_loader(asset_path: str):
        payload = original_loader(asset_path)
        if asset_path == result_object_path:
            return replace(
                payload,
                workspace_targets=(
                    "hala://desktop/symbolic-workspace/expression-object",
                    "hala://scheduler/symbolic-ir",
                    "hala://project/broken-symbolic-assets",
                ),
            )
        return payload

    monkeypatch.setattr(
        symbolic_assets,
        "hala_symbolic_formal_asset_from_path",
        _drifted_loader,
    )

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_PACK_WORKSPACE_TARGETS_MISMATCH",
    ):
        hala_symbolic_formal_asset_pack_payload(SymbolicAssetPackageKind.RESULT_OBJECT)


def test_symbolic_formal_first_usable_packet_rejects_ready_count_drift(monkeypatch):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "first_usable_packet":
            drifted = dict(payload)
            drifted["ready_capability_count"] = 0
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_READY_COUNT_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_first_usable_packet()


def test_symbolic_formal_first_usable_packet_rejects_stage_milestone_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "first_usable_packet":
            drifted = dict(payload)
            stage_milestone = dict(payload["stage_milestone"])
            stage_milestone["focus"] = "broken-first-usable-stage-focus"
            drifted["stage_milestone"] = stage_milestone
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_STAGE_MILESTONE_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_first_usable_packet()


def test_symbolic_formal_modeling_domain_capability_rejects_workspace_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "formal_modeling_domain_capability":
            drifted = dict(payload)
            workspace_entry = dict(payload["workspace_entry"])
            workspace_entry["status"] = "broken-workspace-status"
            drifted["workspace_entry"] = workspace_entry
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_WORKSPACE_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_modeling_domain_capability()


def test_symbolic_formal_cross_module_packet_rejects_integration_target_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "cross_module_packet":
            drifted = dict(payload)
            drifted["shared_integration_targets"] = payload["shared_integration_targets"][:-1]
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_INTEGRATION_TARGETS_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_cross_module_packet()


def test_symbolic_formal_cross_module_packet_rejects_active_external_bridge_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "cross_module_packet":
            drifted = dict(payload)
            drifted["active_external_bridge_ids"] = ["stale-external-bridge"]
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_ACTIVE_BRIDGES_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_cross_module_packet()


def test_symbolic_formal_cross_module_packet_rejects_stage_milestone_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "cross_module_packet":
            drifted = dict(payload)
            stage_milestone = dict(payload["stage_milestone"])
            stage_milestone["focus"] = "broken-cross-module-stage-focus"
            drifted["stage_milestone"] = stage_milestone
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_STAGE_MILESTONE_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_cross_module_packet()


def test_symbolic_formal_performance_closure_packet_rejects_promotion_ready_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "performance_closure_packet":
            drifted = dict(payload)
            drifted["promotion_ready_path_ids"] = []
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_PROMOTION_READY_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_performance_closure_packet()


def test_symbolic_formal_performance_closure_packet_rejects_stage_milestone_drift(
    monkeypatch,
):
    original_loader = symbolic_assets._hala_symbolic_asset_json

    def _drifted_loader(name: str):
        payload = original_loader(name)
        if name == "performance_closure_packet":
            drifted = dict(payload)
            stage_milestone = dict(payload["stage_milestone"])
            stage_milestone["focus"] = "broken-performance-stage-focus"
            drifted["stage_milestone"] = stage_milestone
            return drifted
        return payload

    monkeypatch.setattr(symbolic_assets, "_hala_symbolic_asset_json", _drifted_loader)

    with pytest.raises(
        ValueError,
        match="HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_STAGE_MILESTONE_MISMATCH",
    ):
        symbolic_assets.hala_symbolic_formal_performance_closure_packet()
