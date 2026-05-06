import ctypes
from pathlib import Path
from types import SimpleNamespace

import pytest

from hala.symbolic import (
    SymbolicAssetPackageKind,
    SymbolicWorkflowKind,
    hala_symbolic_foundation_packet,
    hala_symbolic_shared_subexpression_index,
)
from hala.symbolic import _native_bridge as symbolic_native_bridge
from hala.symbolic import _foundation as symbolic_foundation
from hala.symbolic._foundation import (
    _NativeSymbolicFoundationPacketSnapshot,
    _configure_native_symbolic_analysis_exports,
    _NativeHalaSymParseResult,
    _NativeSymbolicExpressionObject,
    _NativeSymbolicRuleRewriteCachePackage,
    _NativeSymbolicSharedSubexpressionIndex,
    _NativeSymbolicWorkspaceEntry,
    _NATIVE_STATUS_OK,
    _SYMBOLIC_DEFAULT_REWRITE_RULES,
    _native_asset_package_kind_value,
    _native_workflow_kind_value,
    _symbolic_native_lib,
)
from hala.symbolic._native_bridge import (
    _FOUNDATION_EXPORTS,
    _FOUNDATION_REQUIRED_STATUS_DESCRIPTORS,
    _foundation_status_catalog_smoke,
    _missing_exports,
)
from hala.symbolic._native_bridge import (
    _candidate_symbolic_libraries,
    symbolic_native_library,
)


_FOUNDATION_PACKAGE_INIT_EXPORTS = (
    "hala_symbolic_result_object_package_init",
    "hala_symbolic_rule_rewrite_cache_package_init",
    "hala_symbolic_hybrid_sample_package_init",
)

_FOUNDATION_ANALYSIS_EXPORTS = (
    "hala_sym_to_string",
    "hala_symbolic_expression_object_init",
    "hala_symbolic_shared_subexpression_index_init",
    "hala_symbolic_shared_subexpression_index_build",
    "hala_symbolic_shared_subexpression_index_destroy",
)

_FOUNDATION_ACCEPTANCE_EXPORTS = (
    "hala_symbolic_acceptance_gate_default",
    "hala_symbolic_acceptance_report_build",
    "hala_symbolic_acceptance_report_build_for_sample",
)

_FOUNDATION_STAGE_PACKET_EXPORTS = (
    "hala_symbolic_foundation_packet_get",
    "hala_symbolic_first_usable_workflow_capability_init",
    "hala_symbolic_first_usable_workflow_capability_build",
    "hala_symbolic_first_usable_workflow_capability_build_by_workflow",
    "hala_symbolic_first_usable_workflow_capability_destroy",
    "hala_symbolic_workspace_entry_build",
    "hala_symbolic_workspace_entry_build_for_sample",
    "hala_symbolic_performance_closure_packet_init",
    "hala_symbolic_performance_closure_packet_build",
    "hala_symbolic_performance_closure_packet_destroy",
)

_FOUNDATION_CORE_REGISTRY_FIND_EXPORTS = (
    "hala_symbolic_workflow_contract_find",
    "hala_symbolic_formal_object_find",
    "hala_symbolic_formal_asset_pack_find",
    "hala_symbolic_acceptance_sample_find",
)

_FOUNDATION_STATUS_CATALOG_EXPORTS = (
    "hala_symbolic_status_descriptor_count",
    "hala_symbolic_status_descriptor_get",
    "hala_symbolic_status_descriptor_find",
    "hala_symbolic_status_name",
    "hala_symbolic_status_diagnostic_tag",
    "hala_symbolic_status_message",
)


def test_symbolic_native_foundation_exports_cover_package_initializers():
    missing = set(_FOUNDATION_PACKAGE_INIT_EXPORTS) - set(_FOUNDATION_EXPORTS)

    assert not missing


def test_symbolic_native_foundation_exports_cover_analysis_builders():
    missing = set(_FOUNDATION_ANALYSIS_EXPORTS) - set(_FOUNDATION_EXPORTS)

    assert not missing


def test_symbolic_native_foundation_exports_cover_acceptance_builders():
    missing = set(_FOUNDATION_ACCEPTANCE_EXPORTS) - set(_FOUNDATION_EXPORTS)

    assert not missing


def test_symbolic_native_foundation_exports_cover_stage_packet_builders():
    missing = set(_FOUNDATION_STAGE_PACKET_EXPORTS) - set(_FOUNDATION_EXPORTS)

    assert not missing


def test_symbolic_native_foundation_exports_cover_core_registry_finders():
    missing = set(_FOUNDATION_CORE_REGISTRY_FIND_EXPORTS) - set(_FOUNDATION_EXPORTS)

    assert not missing


def test_symbolic_native_foundation_exports_cover_status_catalog():
    missing = set(_FOUNDATION_STATUS_CATALOG_EXPORTS) - set(_FOUNDATION_EXPORTS)

    assert not missing


@pytest.mark.parametrize("missing_export", _FOUNDATION_PACKAGE_INIT_EXPORTS)
def test_symbolic_native_foundation_export_scan_flags_missing_package_initializer(
    missing_export,
):
    fake_lib = SimpleNamespace(
        **{
            export_name: object()
            for export_name in _FOUNDATION_EXPORTS
            if export_name != missing_export
        }
    )

    assert _missing_exports(fake_lib, _FOUNDATION_EXPORTS) == (missing_export,)


@pytest.mark.parametrize("missing_export", _FOUNDATION_ANALYSIS_EXPORTS)
def test_symbolic_native_foundation_export_scan_flags_missing_analysis_builder(
    missing_export,
):
    fake_lib = SimpleNamespace(
        **{
            export_name: object()
            for export_name in _FOUNDATION_EXPORTS
            if export_name != missing_export
        }
    )

    assert _missing_exports(fake_lib, _FOUNDATION_EXPORTS) == (missing_export,)


@pytest.mark.parametrize("missing_export", _FOUNDATION_ACCEPTANCE_EXPORTS)
def test_symbolic_native_foundation_export_scan_flags_missing_acceptance_builder(
    missing_export,
):
    fake_lib = SimpleNamespace(
        **{
            export_name: object()
            for export_name in _FOUNDATION_EXPORTS
            if export_name != missing_export
        }
    )

    assert _missing_exports(fake_lib, _FOUNDATION_EXPORTS) == (missing_export,)


@pytest.mark.parametrize("missing_export", _FOUNDATION_STAGE_PACKET_EXPORTS)
def test_symbolic_native_foundation_export_scan_flags_missing_stage_packet_builder(
    missing_export,
):
    fake_lib = SimpleNamespace(
        **{
            export_name: object()
            for export_name in _FOUNDATION_EXPORTS
            if export_name != missing_export
        }
    )

    assert _missing_exports(fake_lib, _FOUNDATION_EXPORTS) == (missing_export,)


@pytest.mark.parametrize("missing_export", _FOUNDATION_CORE_REGISTRY_FIND_EXPORTS)
def test_symbolic_native_foundation_export_scan_flags_missing_core_registry_finder(
    missing_export,
):
    fake_lib = SimpleNamespace(
        **{
            export_name: object()
            for export_name in _FOUNDATION_EXPORTS
            if export_name != missing_export
        }
    )

    assert _missing_exports(fake_lib, _FOUNDATION_EXPORTS) == (missing_export,)


@pytest.mark.parametrize("missing_export", _FOUNDATION_STATUS_CATALOG_EXPORTS)
def test_symbolic_native_foundation_export_scan_flags_missing_status_catalog(
    missing_export,
):
    fake_lib = SimpleNamespace(
        **{
            export_name: object()
            for export_name in _FOUNDATION_EXPORTS
            if export_name != missing_export
        }
    )

    assert _missing_exports(fake_lib, _FOUNDATION_EXPORTS) == (missing_export,)


class _FakeNativeFunction:
    def __init__(self, func):
        self._func = func

    def __call__(self, *args):
        return self._func(*args)


def test_symbolic_native_status_catalog_smoke_rejects_diagnostic_tag_drift():
    descriptors = tuple(
        SimpleNamespace(
            status_code=index,
            status_name=status_name.encode("utf-8"),
            diagnostic_tag=(
                b"HALA_SYMBOLIC_STATUS_DRIFTED"
                if status_name == "ok"
                else diagnostic_tag.encode("utf-8")
            ),
            severity_name=severity_name.encode("utf-8"),
            default_message=b"status message",
        )
        for index, (status_name, diagnostic_tag, severity_name) in enumerate(
            _FOUNDATION_REQUIRED_STATUS_DESCRIPTORS
        )
    )
    descriptors_by_status = {item.status_code: item for item in descriptors}
    fake_lib = SimpleNamespace(
        hala_symbolic_status_descriptor_count=_FakeNativeFunction(
            lambda: len(descriptors)
        ),
        hala_symbolic_status_descriptor_get=_FakeNativeFunction(
            lambda index: SimpleNamespace(contents=descriptors[index])
        ),
        hala_symbolic_status_descriptor_find=_FakeNativeFunction(
            lambda status: SimpleNamespace(contents=descriptors_by_status[status])
        ),
        hala_symbolic_status_name=_FakeNativeFunction(
            lambda status: descriptors_by_status[status].status_name
        ),
        hala_symbolic_status_diagnostic_tag=_FakeNativeFunction(
            lambda status: descriptors_by_status[status].diagnostic_tag
        ),
        hala_symbolic_status_message=_FakeNativeFunction(
            lambda status: descriptors_by_status[status].default_message
        ),
    )

    ready, diagnostic = _foundation_status_catalog_smoke(fake_lib)

    assert ready is False
    assert diagnostic.startswith("status_catalog_descriptor_mismatch:")
    assert "HALA_SYMBOLIC_STATUS_DRIFTED" in diagnostic


@pytest.mark.parametrize(
    ("helper_name", "native_name", "registry_name", "lookup_value", "sentinel_factory"),
    [
        (
            "hala_symbolic_workflow_contract_find",
            "_native_symbolic_workflow_contract_find",
            "hala_symbolic_workflow_contracts",
            SymbolicWorkflowKind.RULE_STRATEGY,
            lambda: symbolic_foundation.hala_symbolic_workflow_contracts()[-1],
        ),
        (
            "hala_symbolic_formal_object_find",
            "_native_symbolic_formal_object_find",
            "hala_symbolic_formal_objects",
            "shared-subexpression-index",
            lambda: symbolic_foundation.hala_symbolic_formal_objects()[2],
        ),
        (
            "hala_symbolic_formal_asset_pack_find",
            "_native_symbolic_formal_asset_pack_find",
            "hala_symbolic_formal_asset_packs",
            SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
            lambda: symbolic_foundation.hala_symbolic_formal_asset_packs()[1],
        ),
        (
            "hala_symbolic_acceptance_sample_find",
            "_native_symbolic_acceptance_sample_find",
            "hala_symbolic_acceptance_samples",
            "parser-research-piecewise",
            lambda: symbolic_foundation.hala_symbolic_acceptance_samples()[1],
        ),
    ],
)
def test_symbolic_core_registry_find_helpers_prefer_native_lookup(
    monkeypatch,
    helper_name,
    native_name,
    registry_name,
    lookup_value,
    sentinel_factory,
):
    sentinel = sentinel_factory()
    helper = getattr(symbolic_foundation, helper_name)

    monkeypatch.setattr(symbolic_foundation, native_name, lambda value: sentinel)
    monkeypatch.setattr(
        symbolic_foundation,
        registry_name,
        lambda: pytest.fail(
            f"{helper_name} should not scan {registry_name} when native lookup is available"
        ),
    )

    assert helper(lookup_value) == sentinel


def test_symbolic_native_probe_reports_foundation_contract_smoke_diagnostic(
    monkeypatch,
):
    assessment = symbolic_native_bridge._LibraryAssessment(
        lib=SimpleNamespace(),
        path="fake-symbolic.dll",
        missing_legacy=(),
        missing_foundation=(),
        foundation_contract_ready=False,
        foundation_contract_diagnostic=(
            "undefined_contract_mismatch: "
            "object_status=0 object_field_status=0 undefined_node_count=0 "
            "index_status=0 index_field_status=0"
        ),
    )
    symbolic_native_bridge.symbolic_native_probe.cache_clear()
    monkeypatch.setattr(
        symbolic_native_bridge,
        "_assessed_libraries",
        lambda: (assessment,),
    )

    try:
        probe = symbolic_native_bridge.symbolic_native_probe()
    finally:
        symbolic_native_bridge.symbolic_native_probe.cache_clear()

    assert probe.library_loaded is True
    assert probe.foundation_ready is False
    assert probe.missing_foundation_exports == ()
    assert probe.foundation_library_path == "fake-symbolic.dll"
    assert probe.foundation_contract_diagnostic.startswith(
        "undefined_contract_mismatch:"
    )


def test_symbolic_native_expression_object_marks_undefined_root_invalid():
    lib = symbolic_native_library(require="foundation")
    if lib is None or not _configure_native_symbolic_analysis_exports(lib):
        pytest.skip("foundation native library unavailable")

    ctx = lib.hala_sym_context_create()
    if not ctx:
        pytest.skip("foundation native context unavailable")

    parse_result = _NativeHalaSymParseResult()
    expression_object = _NativeSymbolicExpressionObject()
    should_free_parse_result = False

    try:
        parse_result = lib.hala_sym_parse(ctx, b"Undefined")
        should_free_parse_result = True

        assert parse_result.expr
        assert int(parse_result.error_count) == 0

        status = int(
            lib.hala_symbolic_expression_object_init(
                ctypes.byref(expression_object),
                parse_result.expr,
            )
        )

        assert status != _NATIVE_STATUS_OK
        assert int(expression_object.status) != _NATIVE_STATUS_OK
        assert int(expression_object.undefined_node_count) == 1
    finally:
        if should_free_parse_result:
            lib.hala_sym_parse_result_free(ctx, ctypes.byref(parse_result))
        lib.hala_sym_context_destroy(ctx)


def _configured_foundation_native_lib():
    lib = _symbolic_native_lib()
    if lib is None:
        pytest.skip("foundation native library unavailable")
    return lib


def test_symbolic_native_shared_subexpression_index_marks_undefined_root_invalid():
    lib = _configured_foundation_native_lib()
    ctx = lib.hala_sym_context_create()
    if not ctx:
        pytest.skip("foundation native context unavailable")

    parse_result = _NativeHalaSymParseResult()
    shared_index = _NativeSymbolicSharedSubexpressionIndex()
    should_free_parse_result = False

    try:
        parse_result = lib.hala_sym_parse(ctx, b"Undefined")
        should_free_parse_result = True

        assert parse_result.expr
        assert int(parse_result.error_count) == 0

        status = int(
            lib.hala_symbolic_shared_subexpression_index_build(
                ctypes.byref(shared_index),
                parse_result.expr,
            )
        )

        assert status != _NATIVE_STATUS_OK
        assert int(shared_index.status) != _NATIVE_STATUS_OK
        assert int(shared_index.entry_count) == 0
    finally:
        lib.hala_symbolic_shared_subexpression_index_destroy(ctypes.byref(shared_index))
        if should_free_parse_result:
            lib.hala_sym_parse_result_free(ctx, ctypes.byref(parse_result))
        lib.hala_sym_context_destroy(ctx)


def test_symbolic_shared_subexpression_index_marks_undefined_root_invalid():
    shared_index = hala_symbolic_shared_subexpression_index(
        None,
        expression_text="Undefined",
    )

    assert shared_index.status == "invalid_tree"
    assert shared_index.entry_count == 1
    assert shared_index.total_occurrences == 1


def test_symbolic_native_rule_rewrite_cache_package_uses_frozen_default_rules():
    lib = _configured_foundation_native_lib()
    ctx = lib.hala_sym_context_create()
    if not ctx:
        pytest.skip("foundation native context unavailable")

    parse_result = _NativeHalaSymParseResult()
    native_package = _NativeSymbolicRuleRewriteCachePackage()
    should_free_parse_result = False

    try:
        parse_result = lib.hala_sym_parse(ctx, b"x + x")
        should_free_parse_result = True

        assert parse_result.expr
        assert int(parse_result.error_count) == 0

        status = int(
            lib.hala_symbolic_rule_rewrite_cache_package_build(
                ctypes.byref(native_package),
                parse_result.expr,
                b"x + x",
                None,
                ctypes.POINTER(ctypes.c_char_p)(),
                0,
            )
        )

        assert status == _NATIVE_STATUS_OK
        assert int(native_package.status) == _NATIVE_STATUS_OK
        assert int(native_package.rewrite_rule_count) == len(
            _SYMBOLIC_DEFAULT_REWRITE_RULES
        )
        assert tuple(
            native_package.rewrite_rules[index].decode("utf-8")
            for index in range(int(native_package.rewrite_rule_count))
        ) == _SYMBOLIC_DEFAULT_REWRITE_RULES
    finally:
        lib.hala_symbolic_rule_rewrite_cache_package_destroy(
            ctypes.byref(native_package)
        )
        if should_free_parse_result:
            lib.hala_sym_parse_result_free(ctx, ctypes.byref(parse_result))
        lib.hala_sym_context_destroy(ctx)


def test_symbolic_native_workspace_entry_build_rejects_undefined_root():
    lib = _configured_foundation_native_lib()
    ctx = lib.hala_sym_context_create()
    if not ctx:
        pytest.skip("foundation native context unavailable")

    parse_result = _NativeHalaSymParseResult()
    workspace_entry = _NativeSymbolicWorkspaceEntry()
    should_free_parse_result = False

    try:
        parse_result = lib.hala_sym_parse(ctx, b"Undefined")
        should_free_parse_result = True

        assert parse_result.expr
        assert int(parse_result.error_count) == 0

        status = int(
            lib.hala_symbolic_workspace_entry_build(
                ctypes.byref(workspace_entry),
                parse_result.expr,
                _native_workflow_kind_value(SymbolicWorkflowKind.MODELING_DOMAIN),
                _native_asset_package_kind_value(SymbolicAssetPackageKind.RESULT_OBJECT),
            )
        )

        assert status != _NATIVE_STATUS_OK
        assert int(workspace_entry.status) != _NATIVE_STATUS_OK
        assert int(workspace_entry.expression_object.status) != _NATIVE_STATUS_OK
        assert int(workspace_entry.expression_object.undefined_node_count) == 1
    finally:
        lib.hala_symbolic_workspace_entry_destroy(ctypes.byref(workspace_entry))
        if should_free_parse_result:
            lib.hala_sym_parse_result_free(ctx, ctypes.byref(parse_result))
        lib.hala_sym_context_destroy(ctx)


def test_symbolic_workspace_entry_prefers_native_contract_payload(monkeypatch):
    expression_text = "((x + 1)^2) + ((x + 1)^2)"
    native_gate = symbolic_foundation.SymbolicAcceptanceGate(
        gate_id="native-workspace-gate",
        functionality_floor=0.91,
        stability_floor=0.92,
        performance_floor=0.73,
        long_regression_window=9,
        requires_engineer_workflow=True,
        requires_researcher_workflow=False,
    )
    native_report = symbolic_foundation.SymbolicAcceptanceReport(
        functionality_score=0.97,
        stability_score=0.96,
        performance_score=0.89,
        functionality_pass=True,
        stability_pass=True,
        performance_pass=True,
        passed=True,
        failing_dimensions=(),
        diagnostics=(),
    )
    native_workflow = symbolic_foundation.SymbolicWorkflowContract(
        workflow_id=SymbolicWorkflowKind.MODELING_DOMAIN,
        public_scope="native-workspace-scope",
        upstream_dependency="runtime.error_model",
        downstream_consumer="symbolic-result-object-package",
        benchmark_reference="native-workspace-benchmark",
        public_commitment=True,
        produced_assets=("native-result-object",),
    )
    native_asset_pack = symbolic_foundation.SymbolicFormalAssetPack(
        pack_id=SymbolicAssetPackageKind.RESULT_OBJECT,
        display_name="Native Workspace Asset Pack",
        asset_path="packages/symbolic-result-object-package/native_workspace_result.json",
        included_objects=(
            "expression-object",
            "node-tag-table",
            "shared-subexpression-index",
            "ir-version-descriptor",
        ),
        integration_targets=(
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space",
        ),
        workflow_mask=(SymbolicWorkflowKind.MODELING_DOMAIN,),
        commitment=symbolic_foundation.SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        schema_version=1,
        version_tag="hala.symbolic.foundation.v1",
    )
    native_payload = {
        "frozen_objects": symbolic_foundation.hala_symbolic_frozen_objects(),
        "expression_object": symbolic_foundation.hala_symbolic_expression_object(
            expression_text,
            expression_text=expression_text,
        ),
        "node_tag_table": symbolic_foundation.hala_symbolic_node_tag_table(),
        "shared_subexpression_index": symbolic_foundation.hala_symbolic_shared_subexpression_index(
            expression_text,
            expression_text=expression_text,
        ),
        "ir_version_descriptor": symbolic_foundation.hala_symbolic_ir_version_descriptor(),
        "acceptance_gate": native_gate,
        "acceptance_report": native_report,
        "acceptance_sample_id": "teaching-shared-binomial",
        "workflow_contract": native_workflow,
        "primary_asset_pack": native_asset_pack,
        "desktop_shell_entry": "hala://native/desktop",
        "scheduler_entry": "hala://native/scheduler",
        "project_space_entry": "hala://native/project",
        "workspace_targets": (
            "hala://native/desktop",
            "hala://native/scheduler",
            "hala://native/project",
        ),
        "status": "ok",
    }

    monkeypatch.setattr(
        symbolic_foundation,
        "_native_symbolic_workspace_entry_payload",
        lambda *args, **kwargs: native_payload,
    )
    monkeypatch.setattr(
        symbolic_foundation,
        "hala_symbolic_acceptance_gate",
        lambda: symbolic_foundation.SymbolicAcceptanceGate(
            gate_id="stale-gate",
            functionality_floor=0.1,
            stability_floor=0.1,
            performance_floor=0.1,
            long_regression_window=1,
            requires_engineer_workflow=False,
            requires_researcher_workflow=False,
        ),
    )
    monkeypatch.setattr(
        symbolic_foundation,
        "hala_symbolic_acceptance_report",
        lambda *args, **kwargs: symbolic_foundation.SymbolicAcceptanceReport(
            functionality_score=0.0,
            stability_score=0.0,
            performance_score=0.0,
            functionality_pass=False,
            stability_pass=False,
            performance_pass=False,
            passed=False,
            failing_dimensions=("functional_completeness",),
            diagnostics=(),
        ),
    )
    monkeypatch.setattr(
        symbolic_foundation,
        "hala_symbolic_workflow_contract_find",
        lambda *_args, **_kwargs: symbolic_foundation.SymbolicWorkflowContract(
            workflow_id=SymbolicWorkflowKind.MODELING_DOMAIN,
            public_scope="stale-scope",
            upstream_dependency="stale-upstream",
            downstream_consumer="stale-downstream",
            benchmark_reference="stale-benchmark",
            public_commitment=False,
            produced_assets=("stale-asset",),
        ),
    )
    monkeypatch.setattr(
        symbolic_foundation,
        "hala_symbolic_formal_asset_pack_find",
        lambda *_args, **_kwargs: symbolic_foundation.SymbolicFormalAssetPack(
            pack_id=SymbolicAssetPackageKind.RESULT_OBJECT,
            display_name="Stale Asset Pack",
            asset_path="packages/stale.json",
            included_objects=("expression-object",),
            integration_targets=("desktop_shell.workspace",),
            workflow_mask=(SymbolicWorkflowKind.MODELING_DOMAIN,),
            commitment=symbolic_foundation.SymbolicCommitmentLevel.INTERNAL_VALIDATION,
            schema_version=0,
            version_tag="stale",
        ),
    )

    workspace = symbolic_foundation.hala_symbolic_workspace_entry(
        expression_text,
        SymbolicWorkflowKind.MODELING_DOMAIN,
        SymbolicAssetPackageKind.RESULT_OBJECT,
        expression_text=expression_text,
        sample_id="teaching-shared-binomial",
    )

    assert workspace.acceptance_gate == native_gate
    assert workspace.acceptance_report == native_report
    assert workspace.workflow_contract == native_workflow
    assert workspace.primary_asset_pack == native_asset_pack
    assert workspace.acceptance_sample_id == "teaching-shared-binomial"
    assert workspace.workspace_targets == native_payload["workspace_targets"]


def test_symbolic_native_workspace_entry_payload_matches_live_workspace_contract():
    _configured_foundation_native_lib()
    expression_text = "((x + 1)^2) + ((x + 1)^2)"
    payload = symbolic_foundation._native_symbolic_workspace_entry_payload(
        expression_text,
        workflow_kind=SymbolicWorkflowKind.MODELING_DOMAIN,
        asset_kind=SymbolicAssetPackageKind.RESULT_OBJECT,
        sample_id="teaching-shared-binomial",
    )
    if payload is None:
        pytest.skip("native workspace payload unavailable")

    workspace = symbolic_foundation.hala_symbolic_workspace_entry(
        expression_text,
        SymbolicWorkflowKind.MODELING_DOMAIN,
        SymbolicAssetPackageKind.RESULT_OBJECT,
        expression_text=expression_text,
        sample_id="teaching-shared-binomial",
    )

    assert payload["acceptance_gate"] == workspace.acceptance_gate
    assert payload["acceptance_report"] == workspace.acceptance_report
    assert payload["acceptance_sample_id"] == workspace.acceptance_sample_id
    assert payload["workflow_contract"] == workspace.workflow_contract
    assert payload["primary_asset_pack"] == workspace.primary_asset_pack
    assert payload["status"] == workspace.status


def test_symbolic_foundation_helpers_prefer_native_packet_snapshot(monkeypatch):
    snapshot = _NativeSymbolicFoundationPacketSnapshot(
        packet_id="P1-SYMBOLIC-FOUNDATION-001",
        stage_name="foundation-freeze",
        frozen_object_count=0,
        public_capability_count=0,
        internal_validation_capability_count=0,
        runtime_alignment_count=0,
        integration_target_count=0,
        reference_profile_count=0,
        formal_object_count=0,
        formal_asset_pack_count=0,
        workflow_contract_count=0,
        acceptance_sample_count=0,
        template_asset_count=0,
        hardware_path_count=0,
        external_bridge_count=0,
        capability_commitment_count=0,
        stage_milestone_count=0,
        workspace_targets=("hala://snapshot/desktop", "hala://snapshot/scheduler"),
        delivery_audit_asset_path="acceptance_reports/native-foundation-audit.json",
    )
    monkeypatch.setattr(
        symbolic_foundation,
        "_native_symbolic_foundation_packet_snapshot",
        lambda: snapshot,
    )
    monkeypatch.setattr(
        symbolic_foundation,
        "_native_symbolic_workspace_targets",
        lambda: ("hala://stale/workspace",),
    )
    monkeypatch.setattr(
        symbolic_foundation,
        "_native_symbolic_foundation_delivery_audit_asset_path",
        lambda: "acceptance_reports/stale-audit.json",
    )

    assert symbolic_foundation._symbolic_workspace_targets() == snapshot.workspace_targets
    assert (
        symbolic_foundation._symbolic_foundation_delivery_audit_asset_path()
        == snapshot.delivery_audit_asset_path
    )


def test_symbolic_native_foundation_packet_snapshot_matches_python_packet():
    _configured_foundation_native_lib()
    snapshot = symbolic_foundation._native_symbolic_foundation_packet_snapshot()
    if snapshot is None:
        pytest.skip("foundation native packet snapshot unavailable")

    packet = hala_symbolic_foundation_packet()

    assert snapshot.packet_id == packet.packet
    assert snapshot.stage_name.replace("-", "_") == packet.stage.value
    assert snapshot.delivery_audit_asset_path == packet.delivery_audit_asset
    assert snapshot.workspace_targets == packet.workspace_targets
    assert snapshot.formal_object_count == len(packet.formal_objects)
    assert snapshot.formal_asset_pack_count == len(packet.formal_asset_packs)
    assert snapshot.workflow_contract_count == len(packet.workflows)


def test_symbolic_foundation_packet_reports_native_workspace_routing_drift(monkeypatch):
    baseline_packet = hala_symbolic_foundation_packet()
    drifted_snapshot = _NativeSymbolicFoundationPacketSnapshot(
        packet_id=baseline_packet.packet,
        stage_name=baseline_packet.stage.value.replace("_", "-"),
        frozen_object_count=len(baseline_packet.frozen_objects),
        public_capability_count=len(baseline_packet.public_capabilities),
        internal_validation_capability_count=len(
            baseline_packet.internal_validation_capabilities
        ),
        runtime_alignment_count=len(baseline_packet.runtime_alignment),
        integration_target_count=len(baseline_packet.integration_targets),
        reference_profile_count=len(baseline_packet.reference_profiles),
        formal_object_count=len(baseline_packet.formal_objects),
        formal_asset_pack_count=len(baseline_packet.formal_asset_packs),
        workflow_contract_count=len(baseline_packet.workflows),
        acceptance_sample_count=len(baseline_packet.acceptance_samples),
        template_asset_count=len(baseline_packet.template_assets),
        hardware_path_count=len(baseline_packet.hardware_paths),
        external_bridge_count=len(baseline_packet.external_bridges),
        capability_commitment_count=len(baseline_packet.capability_commitments),
        stage_milestone_count=len(baseline_packet.stage_milestones),
        workspace_targets=(
            "hala://desktop/drifted-symbolic-workspace",
            "hala://scheduler/drifted-symbolic-ir",
            "hala://project/drifted-symbolic-assets",
        ),
        delivery_audit_asset_path="acceptance_reports/drifted_foundation_delivery_audit.json",
    )
    monkeypatch.setattr(
        symbolic_foundation,
        "_native_symbolic_foundation_packet_snapshot",
        lambda: drifted_snapshot,
    )

    packet = hala_symbolic_foundation_packet()
    mismatch = next(
        item
        for item in packet.diagnostics
        if item.code == "HALA_SYMBOLIC_FOUNDATION_NATIVE_PACKET_MISMATCH"
    )
    mismatch_fields = {
        entry["field"]: entry for entry in mismatch.context["mismatches"]
    }

    assert mismatch_fields["workspace_targets"]["expected"] == list(
        baseline_packet.workspace_targets
    )
    assert mismatch_fields["workspace_targets"]["native"] == list(
        drifted_snapshot.workspace_targets
    )
    assert mismatch_fields["delivery_audit_asset"]["expected"] == (
        baseline_packet.delivery_audit_asset
    )
    assert mismatch_fields["delivery_audit_asset"]["native"] == (
        drifted_snapshot.delivery_audit_asset_path
    )


def test_symbolic_native_candidate_library_order_prefers_package_local_copy():
    candidates = _candidate_symbolic_libraries()
    package_local = Path("src/hala/symbolic/libhala_symbolic.dll").resolve()
    csrc_fallback = Path("csrc/symbolic/libhala_symbolic.dll").resolve()

    package_index = candidates.index(package_local)
    fallback_index = candidates.index(csrc_fallback)

    assert package_index < fallback_index


def test_symbolic_native_build_script_tracks_required_core_sources():
    script_path = Path("csrc/symbolic/build_symbolic_native.ps1")
    script_text = script_path.read_text(encoding="utf-8")

    assert "csrc\\\\core\\\\hala_array.c" in script_text
    assert "csrc\\\\core\\\\hala_container.c" in script_text
    assert "csrc\\\\core\\\\hala_dtype.c" in script_text
    assert "csrc\\\\core\\\\hala_scalar.c" in script_text
    assert '$defaultMirrorPath = Join-Path $RepoRoot "csrc\\\\symbolic\\\\libhala_symbolic.dll"' in script_text
