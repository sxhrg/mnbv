import json
import shutil
from dataclasses import replace
from pathlib import Path

import hala.simulate.foundation as simulate_foundation
from hala.simulate import (
    BlockDiagram,
    hala_blockdiagram_acceptance_case,
    hala_blockdiagram_load_block_diagram,
    hala_blockdiagram_load_workspace_route_block_diagram,
    hala_blockdiagram_load_package,
    hala_blockdiagram_foundation_boundary,
    hala_blockdiagram_load_block_diagram_object,
    hala_blockdiagram_load_connection_topology_table,
    hala_blockdiagram_load_formal_object,
    hala_blockdiagram_load_foundation_boundary,
    hala_blockdiagram_load_layout_record,
    hala_blockdiagram_public_sample_package,
    hala_blockdiagram_load_semantic_card,
    hala_blockdiagram_research_sample_package,
    hala_blockdiagram_stage_deliverable,
    hala_blockdiagram_template_asset,
    teaching_blockdiagram_sample,
)
from hala.simulate.components import Gain, StepSource


FREEZE_CONTRACT_CODES = {
    "HALA_FREEZE_PACKAGE_VERSION_MISMATCH",
    "HALA_FREEZE_OBJECT_VERSION_MISMATCH",
    "HALA_FREEZE_SCHEMA_VERSION_MISMATCH",
    "HALA_FREEZE_DIAGRAM_NAME_MISMATCH",
    "HALA_FREEZE_WORKSPACE_ENTRY_MISMATCH",
    "HALA_FREEZE_SCHEDULER_ENTRY_MISMATCH",
    "HALA_FREEZE_PROJECT_ENTRY_MISMATCH",
    "HALA_FREEZE_PARAMETER_SCHEMA_MISMATCH",
    "HALA_FREEZE_BOUNDARY_INPUT_MISMATCH",
    "HALA_FREEZE_BOUNDARY_OUTPUT_MISMATCH",
    "HALA_FREEZE_ENTRY_BLOCKS_MISMATCH",
    "HALA_FREEZE_EXIT_BLOCKS_MISMATCH",
    "HALA_FREEZE_FAN_IN_MISMATCH",
    "HALA_FREEZE_FAN_OUT_MISMATCH",
    "HALA_FREEZE_BOUNDARY_ROLE_INVALID",
    "HALA_FREEZE_BOUNDARY_ROLE_MISMATCH",
    "HALA_FREEZE_SEMANTIC_BOUNDARY_INPUT_MISMATCH",
    "HALA_FREEZE_SEMANTIC_BOUNDARY_OUTPUT_MISMATCH",
}


def _diagnostic_codes(records):
    return {record.code for record in records}


def _assert_materialized_foundation_assets(
    written_paths,
    freeze_stage_root: Path,
):
    expected_names = {
        "blockdiagram_foundation_freeze.json",
        "blockdiagram_foundation_packet.json",
        "blockdiagram_foundation_boundary.json",
        "blockdiagram_foundation_manifest.json",
        "blockdiagram_foundation_workspace_entry.json",
        "blockdiagram_acceptance_evaluation.json",
        "blockdiagram_teaching_sample.json",
        "blockdiagram_research_sample.json",
        "blockdiagram_hardware_promotion_evaluation.json",
    }

    assert freeze_stage_root.is_dir()
    assert len(written_paths) == len(expected_names)
    assert {path.parent.resolve() for path in written_paths} == {freeze_stage_root}
    assert {path.name for path in written_paths} == expected_names
    assert all(path.exists() for path in written_paths)


def test_freeze_contract_allows_canonical_teaching_sample():
    package = teaching_blockdiagram_sample().freeze()
    report = BlockDiagram.from_package_dict(package.to_dict()).assess_acceptance()

    assert _diagnostic_codes(package.diagnostics).isdisjoint(FREEZE_CONTRACT_CODES)
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" not in _diagnostic_codes(report.diagnostics)
    assert report.passed


def test_freeze_contract_flags_entry_exit_mismatches():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["block_diagram_object"]["entry_blocks"] = ["gain"]
    payload["block_diagram_object"]["exit_blocks"] = ["gain"]

    report = BlockDiagram.from_package_dict(payload).assess_acceptance()
    codes = _diagnostic_codes(report.diagnostics)

    assert "HALA_FREEZE_ENTRY_BLOCKS_MISMATCH" in codes
    assert "HALA_FREEZE_EXIT_BLOCKS_MISMATCH" in codes
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" in codes
    assert not report.passed


def test_freeze_contract_flags_fan_counter_mismatches():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["connection_topology_table"]["fan_in"]["gain"] = 0
    payload["connection_topology_table"]["fan_out"]["step"] = 0

    report = BlockDiagram.from_package_dict(payload).assess_acceptance()
    codes = _diagnostic_codes(report.diagnostics)

    assert "HALA_FREEZE_FAN_IN_MISMATCH" in codes
    assert "HALA_FREEZE_FAN_OUT_MISMATCH" in codes
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" in codes
    assert not report.passed


def test_freeze_contract_loads_research_sample_from_explicit_alias_path(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json"
    )
    alias_path = (tmp_path / "research.alias.min.json").resolve()
    shutil.copyfile(source_path, alias_path)
    expected = hala_blockdiagram_research_sample_package().to_dict()

    loaded_diagram = BlockDiagram.load_package(str(alias_path))
    loaded_package = simulate_foundation._load_package(str(alias_path))
    package_report = BlockDiagram.from_package_dict(loaded_package.to_dict()).assess_acceptance()
    diagram_report = loaded_diagram.assess_acceptance()

    assert loaded_diagram.freeze().to_dict() == expected
    assert loaded_package.to_dict() == expected
    assert diagram_report.passed
    assert package_report.passed
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" not in _diagnostic_codes(diagram_report.diagnostics)
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" not in _diagnostic_codes(package_report.diagnostics)


def test_freeze_contract_loads_research_sample_from_inline_json_text_and_mapping():
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json"
    )
    source_text = source_path.read_text(encoding="utf-8")
    expected = hala_blockdiagram_research_sample_package().to_dict()

    loaded_from_text = BlockDiagram.load_package(source_text)
    loaded_from_mapping = BlockDiagram.load_package(json.loads(source_text))
    text_report = loaded_from_text.assess_acceptance()
    mapping_report = loaded_from_mapping.assess_acceptance()

    assert loaded_from_text.freeze().to_dict() == expected
    assert loaded_from_mapping.freeze().to_dict() == expected
    assert text_report.passed
    assert mapping_report.passed
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" not in _diagnostic_codes(text_report.diagnostics)
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" not in _diagnostic_codes(mapping_report.diagnostics)


def test_load_package_resolves_internal_hardware_promotion_aliases():
    expected = simulate_foundation.hala_blockdiagram_hardware_promotion_evaluation_package().to_dict()

    for reference in (
        "blockdiagram_hardware_promotion_evaluation",
        "hardware_promotion_evaluation",
        "blockdiagram_hardware_promotion_evaluation.json",
    ):
        loaded = BlockDiagram.load_package(reference, require_executable_blocks=True)

        assert loaded.freeze().to_dict() == expected


def test_foundation_lookup_helpers_match_collection_surfaces():
    template = simulate_foundation.hala_blockdiagram_template_assets()[0]
    public_sample = simulate_foundation.hala_blockdiagram_public_sample_packages()[0]
    public_case = simulate_foundation.hala_blockdiagram_acceptance_suite(public_only=True)[0]
    public_deliverable = next(
        item for item in simulate_foundation.hala_blockdiagram_stage_deliverables() if item.public
    )

    assert hala_blockdiagram_template_asset(template.template_id) == template
    assert hala_blockdiagram_public_sample_package(public_sample.sample_id) == public_sample
    assert hala_blockdiagram_public_sample_package(
        public_sample.sample_id.removeprefix("blockdiagram_")
    ) == public_sample
    assert (
        hala_blockdiagram_acceptance_case(
            public_case.case_id,
            public_only=True,
        )
        == public_case
    )
    assert (
        hala_blockdiagram_stage_deliverable(
            public_deliverable.deliverable_id,
            public_only=True,
        )
        == public_deliverable
    )


def test_foundation_lookup_helpers_respect_public_only_and_missing_ids():
    internal_template = hala_blockdiagram_template_asset("blockdiagram_hardware_promotion_evaluation")
    internal_sample = hala_blockdiagram_public_sample_package(
        "blockdiagram_hardware_promotion_evaluation",
        public_only=False,
    )
    internal_case = hala_blockdiagram_acceptance_case(
        "blockdiagram_hardware_promotion_evaluation_case",
        public_only=False,
    )
    internal_deliverable = hala_blockdiagram_stage_deliverable(
        "blockdiagram_hardware_internal_validation_template",
        public_only=False,
    )

    assert internal_template is not None
    assert (
        internal_template.commitment
        == simulate_foundation.BlockDiagramCommitmentLevel.INTERNAL_VALIDATION
    )
    assert internal_sample is not None
    assert (
        internal_sample.commitment
        == simulate_foundation.BlockDiagramCommitmentLevel.INTERNAL_VALIDATION
    )
    assert internal_case is not None
    assert not internal_case.public
    assert internal_deliverable is not None
    assert not internal_deliverable.public

    assert hala_blockdiagram_public_sample_package(
        "blockdiagram_hardware_promotion_evaluation"
    ) is None
    assert (
        hala_blockdiagram_acceptance_case(
            "blockdiagram_hardware_promotion_evaluation_case",
            public_only=True,
        )
        is None
    )
    assert (
        hala_blockdiagram_stage_deliverable(
            "blockdiagram_hardware_internal_validation_template",
            public_only=True,
        )
        is None
    )
    assert hala_blockdiagram_template_asset("blockdiagram_missing_template") is None
    assert hala_blockdiagram_public_sample_package(
        "blockdiagram_missing_sample",
        public_only=False,
    ) is None
    assert (
        hala_blockdiagram_acceptance_case(
            "blockdiagram_missing_case",
            public_only=False,
        )
        is None
    )
    assert (
        hala_blockdiagram_stage_deliverable(
            "blockdiagram_missing_deliverable",
            public_only=False,
        )
        is None
    )


def test_foundation_packet_warns_when_template_workflow_drops_from_public_sample(monkeypatch):
    template = simulate_foundation.hala_blockdiagram_template_assets()[0]
    public_samples = list(simulate_foundation.hala_blockdiagram_public_sample_packages(public_only=True))
    all_samples = simulate_foundation.hala_blockdiagram_public_sample_packages(public_only=False)
    broken_public_samples = []

    for sample in public_samples:
        if sample.template_id == template.template_id:
            broken_public_samples.append(
                replace(
                    sample,
                    workflow_ids=tuple(
                        workflow_id
                        for workflow_id in sample.workflow_ids
                        if workflow_id != template.workflow_id
                    ),
                )
            )
            continue
        broken_public_samples.append(sample)

    broken_all_samples = tuple(broken_public_samples) + tuple(
        sample
        for sample in all_samples
        if sample.commitment != simulate_foundation.BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
    )

    def _fake_public_sample_packages(*, public_only=True):
        return tuple(broken_public_samples) if public_only else broken_all_samples

    simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
    simulate_foundation.hala_blockdiagram_foundation_workspace_entry.cache_clear()
    monkeypatch.setattr(
        simulate_foundation,
        "hala_blockdiagram_public_sample_packages",
        _fake_public_sample_packages,
    )

    try:
        packet = simulate_foundation.hala_blockdiagram_foundation_packet()
    finally:
        simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
        simulate_foundation.hala_blockdiagram_foundation_workspace_entry.cache_clear()

    diagnostic = next(
        record
        for record in packet.diagnostics
        if record.code == "HALA_BLOCKDIAGRAM_TEMPLATE_SAMPLE_WORKFLOW_MISMATCH"
    )

    assert diagnostic.context["template_id"] == template.template_id
    assert diagnostic.context["workflow_id"] == template.workflow_id
    assert diagnostic.context["sample_id"] == template.template_id
    assert template.workflow_id not in diagnostic.context["sample_workflow_ids"]


def test_foundation_workspace_entry_requires_template_acceptance_workflow_alignment(monkeypatch):
    template = simulate_foundation.hala_blockdiagram_template_assets()[0]
    public_cases = simulate_foundation.hala_blockdiagram_acceptance_suite(public_only=True)
    all_cases = simulate_foundation.hala_blockdiagram_acceptance_suite(public_only=False)
    broken_public_cases = []

    for case in public_cases:
        if case.template_id == template.template_id:
            broken_public_cases.append(
                replace(
                    case,
                    workflow_lanes=tuple(
                        workflow_id
                        for workflow_id in case.workflow_lanes
                        if workflow_id != template.workflow_id
                    ),
                )
            )
            continue
        broken_public_cases.append(case)

    broken_all_cases = tuple(broken_public_cases) + tuple(
        case for case in all_cases if not case.public
    )

    def _fake_acceptance_suite(case_id=None, *, public_only=False):
        cases = tuple(broken_public_cases) if public_only else broken_all_cases
        if case_id is not None:
            return tuple(case for case in cases if case.case_id == str(case_id))
        return cases

    simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
    simulate_foundation.hala_blockdiagram_foundation_workspace_entry.cache_clear()
    monkeypatch.setattr(
        simulate_foundation,
        "hala_blockdiagram_acceptance_suite",
        _fake_acceptance_suite,
    )

    try:
        workspace_entry = simulate_foundation.hala_blockdiagram_foundation_workspace_entry()
    finally:
        simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
        simulate_foundation.hala_blockdiagram_foundation_workspace_entry.cache_clear()

    diagnostic = next(
        record
        for record in workspace_entry.diagnostics
        if record.code == "HALA_BLOCKDIAGRAM_TEMPLATE_ACCEPTANCE_WORKFLOW_MISMATCH"
    )
    ready_record = next(
        record
        for record in workspace_entry.diagnostics
        if record.code == "HALA_BLOCKDIAGRAM_WORKSPACE_ENTRY_READY"
    )

    assert diagnostic.context["template_id"] == template.template_id
    assert diagnostic.context["workflow_id"] == template.workflow_id
    assert ready_record.context["template_contract_ready"] is False


def test_foundation_workspace_entry_requires_route_sample_workflow_alignment(monkeypatch):
    route = next(
        item
        for item in simulate_foundation.hala_blockdiagram_workspace_route_contracts()
        if item.route_id == "route.blockdiagram.task_scheduler"
    )
    missing_workflow = "solver_strategy_and_experiment_configuration"
    public_samples = simulate_foundation.hala_blockdiagram_public_sample_packages(public_only=True)
    all_samples = simulate_foundation.hala_blockdiagram_public_sample_packages(public_only=False)
    broken_public_samples = tuple(
        replace(
            sample,
            workflow_ids=tuple(
                workflow_id
                for workflow_id in sample.workflow_ids
                if workflow_id != missing_workflow
            ),
        )
        for sample in public_samples
    )
    broken_all_samples = broken_public_samples + tuple(
        sample
        for sample in all_samples
        if sample.commitment != simulate_foundation.BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
    )

    def _fake_public_sample_packages(*, public_only=True):
        return broken_public_samples if public_only else broken_all_samples

    simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
    simulate_foundation.hala_blockdiagram_foundation_workspace_entry.cache_clear()
    monkeypatch.setattr(
        simulate_foundation,
        "hala_blockdiagram_public_sample_packages",
        _fake_public_sample_packages,
    )

    try:
        workspace_entry = simulate_foundation.hala_blockdiagram_foundation_workspace_entry()
    finally:
        simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
        simulate_foundation.hala_blockdiagram_foundation_workspace_entry.cache_clear()

    diagnostic = next(
        record
        for record in workspace_entry.diagnostics
        if record.code == "HALA_BLOCKDIAGRAM_ROUTE_SAMPLE_WORKFLOW_GAP"
        and record.context["route_id"] == route.route_id
    )
    route_ready_record = next(
        record
        for record in workspace_entry.diagnostics
        if record.code == "HALA_BLOCKDIAGRAM_ROUTE_READY"
        and record.context["route_id"] == route.route_id
    )
    ready_record = next(
        record
        for record in workspace_entry.diagnostics
        if record.code == "HALA_BLOCKDIAGRAM_WORKSPACE_ENTRY_READY"
    )

    assert missing_workflow in route.workflow_ids
    assert diagnostic.context["missing_workflow_ids"] == [missing_workflow]
    assert route_ready_record.context["passed"] is False
    assert ready_record.context["route_contract_ready"] is False


def test_foundation_workspace_entry_rejects_formal_object_ledger_drift(monkeypatch):
    broken_asset = json.loads(json.dumps(simulate_foundation._foundation_asset()))
    broken_asset["formal_objects"] = [
        item
        for item in broken_asset["formal_objects"]
        if item["object_id"] != "semantic_card"
    ]

    simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
    simulate_foundation.hala_blockdiagram_foundation_workspace_entry.cache_clear()
    monkeypatch.setattr(simulate_foundation, "_foundation_asset", lambda: broken_asset)

    try:
        packet = simulate_foundation.hala_blockdiagram_foundation_packet()
        workspace_entry = simulate_foundation.hala_blockdiagram_foundation_workspace_entry()
    finally:
        simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
        simulate_foundation.hala_blockdiagram_foundation_workspace_entry.cache_clear()

    diagnostic = next(
        record
        for record in packet.diagnostics
        if record.code == "HALA_BLOCKDIAGRAM_FORMAL_OBJECT_LEDGER_MISMATCH"
    )
    ready_record = next(
        record
        for record in workspace_entry.diagnostics
        if record.code == "HALA_BLOCKDIAGRAM_WORKSPACE_ENTRY_READY"
    )

    assert "semantic_card" in packet.frozen_objects
    assert "semantic_card" not in {item.object_id for item in packet.formal_objects}
    assert diagnostic.context["missing_objects"] == ["semantic_card"]
    assert ready_record.context["formal_object_ledger_ready"] is False


def test_formal_object_round_trip_restores_executable_diagram(tmp_path):
    research_asset = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json"
    )
    research_alias = (tmp_path / "research.formal.alias.min.json").resolve()
    shutil.copyfile(research_asset, research_alias)
    expected = hala_blockdiagram_research_sample_package().to_dict()

    loaded = BlockDiagram.from_formal_objects(
        hala_blockdiagram_load_block_diagram_object("research_sample"),
        hala_blockdiagram_load_connection_topology_table("blockdiagram_research_sample"),
        layout_record=hala_blockdiagram_load_layout_record(research_alias),
        semantic_card=hala_blockdiagram_load_semantic_card(research_asset),
        require_executable_blocks=True,
    )

    assert loaded.freeze().to_dict() == expected


def test_formal_object_restore_accepts_custom_factory_mapping():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    step_block = next(
        block
        for block in payload["block_diagram_object"]["blocks"]
        if block["block_name"] == "step"
    )
    step_block["block_kind"] = "LegacyStepCallableAlias"

    def legacy_step_factory(name, step_time, initial, final_value):
        return StepSource(
            name=name,
            step_time=step_time,
            initial=initial,
            final_value=final_value,
        )

    package = simulate_foundation.BlockDiagramAssetPackage.from_dict(payload)
    loaded = BlockDiagram.from_formal_objects(
        package.block_diagram_object,
        package.connection_topology_table,
        layout_record=package.layout_record,
        semantic_card=package.semantic_card,
        diagnostics=package.diagnostics,
        block_factory={"LegacyStepCallableAlias": legacy_step_factory},
        require_executable_blocks=True,
    )
    restored_step = loaded.blocks["step"]

    assert isinstance(restored_step, StepSource)
    assert restored_step.step_time == step_block["parameters"]["step_time"]
    assert restored_step.initial == step_block["parameters"]["initial_value"]
    assert restored_step.final_value == step_block["parameters"]["final_value"]


def test_blockdiagram_loader_restores_formal_object_package_references_and_propagates_strict_gaps():
    expected = hala_blockdiagram_research_sample_package().to_dict()
    loaded = hala_blockdiagram_load_block_diagram(
        "research_sample",
        require_executable_blocks=True,
    )

    assert loaded.freeze().to_dict() == expected

    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["block_diagram_object"]["blocks"][0]["block_kind"] = "UnknownExecutableGapBlock"

    try:
        hala_blockdiagram_load_block_diagram(
            payload,
            require_executable_blocks=True,
        )
    except ValueError as exc:
        message = str(exc)
        assert "HALA_BLOCK_FACTORY_EXECUTABLE_GAP" in message
        assert "package restore contains frozen placeholder blocks" in message
        assert "step" in message
    else:
        raise AssertionError("expected blockdiagram loader to reject frozen placeholder blocks")


def test_frozen_template_assets_match_formal_builders():
    template_assets = (
        ("blockdiagram_teaching_sample", "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json"),
        ("blockdiagram_research_sample", "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json"),
        (
            "blockdiagram_hardware_promotion_evaluation",
            "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json",
        ),
    )

    for template_id, asset_path in template_assets:
        frozen_package = simulate_foundation._load_package(asset_path).to_dict()
        rebuilt_package = BlockDiagram.load_package(asset_path).freeze().to_dict()
        expected_package = (
            simulate_foundation.build_blockdiagram_template(
                template_id,
                include_internal=True,
            )
            .freeze()
            .to_dict()
        )

        assert frozen_package == expected_package
        assert rebuilt_package == expected_package


def test_foundation_freeze_formal_objects_publish_required_integration_targets():
    foundation_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json"
    )
    payload = json.loads(foundation_path.read_text(encoding="utf-8"))
    required_targets = payload["acceptance_thresholds"]["functional_completeness"][
        "required_integration_targets"
    ]
    exported_objects = payload["formal_objects"]
    formal_objects = simulate_foundation.hala_blockdiagram_formal_objects()

    assert required_targets
    assert len(exported_objects) == len(formal_objects)
    assert all(item["integration_targets"] == required_targets for item in exported_objects)
    assert all(object_.integration_targets == tuple(required_targets) for object_ in formal_objects)


def test_freeze_contract_flags_import_and_attached_mismatches():
    diagram = teaching_blockdiagram_sample()
    package = diagram.freeze()
    diagram.set_layout(replace(package.layout_record, version="hala.layout.legacy.v0"))
    diagram.set_semantic_card(replace(package.semantic_card, version="hala.semantic.legacy.v0"))
    current_codes = _diagnostic_codes(diagram.freeze().diagnostics)

    assert "HALA_FREEZE_OBJECT_VERSION_MISMATCH" in current_codes

    payload = package.to_dict()
    payload["version"] = "hala.package.legacy.v0"
    payload["block_diagram_object"]["schema_version"] = "hala.simulate.blockdiagram.object.v0"
    payload["block_diagram_object"]["blocks"][0]["parameter_schema_version"] = (
        "hala.simulate.blockdiagram.parameters.v0"
    )
    payload["block_diagram_object"]["blocks"][0]["boundary_role"] = "external"
    payload["block_diagram_object"]["boundary_inputs"] = ["gain.in[0]"]
    payload["semantic_card"]["boundary_outputs"] = []

    imported = BlockDiagram.from_package_dict(payload)
    report = imported.assess_acceptance()
    imported_codes = _diagnostic_codes(report.diagnostics)

    assert "HALA_FREEZE_PACKAGE_VERSION_MISMATCH" in imported_codes
    assert "HALA_FREEZE_SCHEMA_VERSION_MISMATCH" in imported_codes
    assert "HALA_FREEZE_PARAMETER_SCHEMA_MISMATCH" in imported_codes
    assert "HALA_FREEZE_BOUNDARY_INPUT_MISMATCH" in imported_codes
    assert "HALA_FREEZE_BOUNDARY_ROLE_INVALID" in imported_codes
    assert "HALA_FREEZE_SEMANTIC_BOUNDARY_OUTPUT_MISMATCH" in imported_codes
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" in imported_codes
    assert not report.passed


def test_freeze_contract_rejects_whole_machine_entry_drift():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["block_diagram_object"]["workspace_entry"] = "hala.workspace.private_lane"
    payload["block_diagram_object"]["scheduler_entry"] = "hala.scheduler.private_lane"
    payload["block_diagram_object"]["project_entry"] = "hala.project.private_lane"

    imported = BlockDiagram.from_package_dict(payload)
    report = imported.assess_acceptance()
    codes = _diagnostic_codes(report.diagnostics)

    assert "HALA_FREEZE_WORKSPACE_ENTRY_MISMATCH" in codes
    assert "HALA_FREEZE_SCHEDULER_ENTRY_MISMATCH" in codes
    assert "HALA_FREEZE_PROJECT_ENTRY_MISMATCH" in codes
    assert "HALA_ACCEPTANCE_ENTRY_ALIGNMENT_FAIL" in codes
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" in codes
    assert not report.passed


def test_freeze_contract_rejects_layout_record_topology_drift():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["layout_record"]["nodes"] = [
        node
        for node in payload["layout_record"]["nodes"]
        if node["block_name"] != "gain"
    ]
    payload["layout_record"]["wires"][0]["target_key"] = "integrator.in[0]"

    report = BlockDiagram.from_package_dict(payload).assess_acceptance()
    codes = _diagnostic_codes(report.diagnostics)

    assert "HALA_FREEZE_LAYOUT_NODE_MISMATCH" in codes
    assert "HALA_FREEZE_LAYOUT_WIRE_MISMATCH" in codes
    assert "HALA_ACCEPTANCE_FREEZE_CONTRACT_FAIL" in codes
    assert not report.passed


def test_acceptance_flags_missing_internal_validation_capabilities():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["semantic_card"]["internal_validation_capabilities"] = []

    report = BlockDiagram.from_package_dict(payload).assess_acceptance()
    codes = _diagnostic_codes(report.diagnostics)

    assert "HALA_SEMANTIC_INTERNAL_VALIDATION_GAP" in codes
    assert "HALA_ACCEPTANCE_INTERNAL_VALIDATION_GAP" in codes


def test_acceptance_rejects_missing_solver_profiles():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["semantic_card"]["solver_profiles"] = []

    report = BlockDiagram.from_package_dict(payload).assess_acceptance()
    codes = _diagnostic_codes(report.diagnostics)

    assert "HALA_SEMANTIC_SOLVER_PROFILE_GAP" in codes
    assert "HALA_ACCEPTANCE_SOLVER_PROFILE_GAP" in codes
    assert not report.passed


def test_acceptance_rejects_frozen_placeholder_blocks():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["block_diagram_object"]["blocks"][0]["block_kind"] = "UnknownExecutableGapBlock"

    report = BlockDiagram.from_package_dict(payload).assess_acceptance()
    codes = _diagnostic_codes(report.diagnostics)

    assert "HALA_BLOCK_FACTORY_FROZEN_FALLBACK" in codes
    assert "HALA_ACCEPTANCE_EXECUTABLE_BLOCK_FACTORY_GAP" in codes
    assert "HALA_ACCEPTANCE_STABILITY_FAIL" in codes
    assert "HALA_ACCEPTANCE_PERFORMANCE_FAIL" in codes
    assert not report.passed


def test_simulation_rejects_frozen_placeholder_blocks():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["block_diagram_object"]["blocks"][0]["block_kind"] = "UnknownExecutableGapBlock"

    imported = BlockDiagram.from_package_dict(payload)

    try:
        imported.simulate()
    except ValueError as exc:
        message = str(exc)
        assert "HALA_BLOCK_FACTORY_EXECUTABLE_GAP" in message
        assert "step" in message
    else:
        raise AssertionError("expected simulate() to reject frozen placeholder blocks")


def test_strict_package_restore_rejects_frozen_placeholder_blocks():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["block_diagram_object"]["blocks"][0]["block_kind"] = "UnknownExecutableGapBlock"

    imported = BlockDiagram.from_package_dict(payload)
    assert imported.blocks["step"].__class__.__name__ == "FrozenBlock"

    try:
        BlockDiagram.from_package_dict(payload, require_executable_blocks=True)
    except ValueError as exc:
        message = str(exc)
        assert "HALA_BLOCK_FACTORY_EXECUTABLE_GAP" in message
        assert "package restore contains frozen placeholder blocks" in message
        assert "step" in message
    else:
        raise AssertionError("expected strict package restore to reject frozen placeholder blocks")


def test_strict_load_package_rejects_frozen_placeholder_blocks():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["block_diagram_object"]["blocks"][0]["block_kind"] = "UnknownExecutableGapBlock"

    imported = BlockDiagram.load_package(payload)
    assert imported.blocks["step"].__class__.__name__ == "FrozenBlock"

    try:
        BlockDiagram.load_package(payload, require_executable_blocks=True)
    except ValueError as exc:
        message = str(exc)
        assert "HALA_BLOCK_FACTORY_EXECUTABLE_GAP" in message
        assert "package restore contains frozen placeholder blocks" in message
        assert "step" in message
    else:
        raise AssertionError("expected strict load_package() to reject frozen placeholder blocks")


def test_strict_restore_accepts_custom_factory_mapping():
    def build_payload():
        payload = teaching_blockdiagram_sample().freeze().to_dict()
        step_block = next(
            block
            for block in payload["block_diagram_object"]["blocks"]
            if block["block_name"] == "step"
        )
        step_block["block_kind"] = "LegacyStepCallableAlias"
        return payload, step_block

    def legacy_step_factory(name, step_time, initial, final_value):
        return StepSource(
            name=name,
            step_time=step_time,
            initial=initial,
            final_value=final_value,
        )

    for loader in (BlockDiagram.from_package_dict, BlockDiagram.load_package):
        payload, step_block = build_payload()
        imported = loader(
            payload,
            block_factory={"LegacyStepCallableAlias": legacy_step_factory},
            require_executable_blocks=True,
        )
        restored_step = imported.blocks["step"]

        assert isinstance(restored_step, StepSource)
        assert restored_step.step_time == step_block["parameters"]["step_time"]
        assert restored_step.initial == step_block["parameters"]["initial_value"]
        assert restored_step.final_value == step_block["parameters"]["final_value"]
        assert restored_step.__class__.__name__ != "FrozenBlock"


def test_refreeze_preserves_frozen_placeholder_block_metadata():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    block_payload = payload["block_diagram_object"]["blocks"][0]
    block_payload["block_kind"] = "UnknownExecutableGapBlock"
    block_payload["parameter_schema_version"] = "hala.simulate.blockdiagram.parameters.legacy.v0"
    block_payload["parameter_units"] = {
        "step_time": "ms",
        "initial_value": "V",
        "final_value": "V",
    }

    refrozen = BlockDiagram.from_package_dict(payload).freeze().to_dict()
    refrozen_block = refrozen["block_diagram_object"]["blocks"][0]

    assert refrozen_block["block_kind"] == "UnknownExecutableGapBlock"
    assert (
        refrozen_block["parameter_schema_version"]
        == "hala.simulate.blockdiagram.parameters.legacy.v0"
    )
    assert refrozen_block["parameters"] == block_payload["parameters"]
    assert refrozen_block["parameter_units"] == block_payload["parameter_units"]


def test_refreeze_preserves_imported_factory_alias_metadata():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    gain_block = next(
        block
        for block in payload["block_diagram_object"]["blocks"]
        if block["block_name"] == "gain"
    )
    gain_block["block_kind"] = "LegacyGainAlias"
    gain_block["parameter_schema_version"] = "hala.simulate.blockdiagram.parameters.alias.v2"

    refrozen = BlockDiagram.from_package_dict(
        payload,
        block_factory={"LegacyGainAlias": Gain},
    ).freeze().to_dict()
    refrozen_gain = next(
        block
        for block in refrozen["block_diagram_object"]["blocks"]
        if block["block_name"] == "gain"
    )

    assert refrozen_gain["block_kind"] == "LegacyGainAlias"
    assert (
        refrozen_gain["parameter_schema_version"]
        == "hala.simulate.blockdiagram.parameters.alias.v2"
    )


def test_refreeze_preserves_imported_parameter_payload_for_custom_factory_restore():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    gain_block = next(
        block
        for block in payload["block_diagram_object"]["blocks"]
        if block["block_name"] == "gain"
    )
    gain_block["block_kind"] = "LegacyGainAlias"
    gain_block["parameter_schema_version"] = "hala.simulate.blockdiagram.parameters.alias.v3"
    gain_block["parameters"]["legacy_bias"] = 2.5
    gain_block["parameter_units"]["legacy_bias"] = "dB"

    def legacy_gain_factory(name, K, **_):
        return Gain(name, K=K)

    imported = BlockDiagram.from_package_dict(
        payload,
        block_factory={"LegacyGainAlias": legacy_gain_factory},
    )
    imported.blocks["gain"].gain = 7.5
    imported.blocks["gain"].K = 7.5
    refrozen = imported.freeze().to_dict()
    refrozen_gain = next(
        block
        for block in refrozen["block_diagram_object"]["blocks"]
        if block["block_name"] == "gain"
    )

    assert refrozen_gain["block_kind"] == "LegacyGainAlias"
    assert (
        refrozen_gain["parameter_schema_version"]
        == "hala.simulate.blockdiagram.parameters.alias.v3"
    )
    assert refrozen_gain["parameters"]["K"] == 7.5
    assert refrozen_gain["parameters"]["legacy_bias"] == 2.5
    assert refrozen_gain["parameter_units"]["legacy_bias"] == "dB"


def test_refreeze_preserves_mutated_frozen_placeholder_parameter_view():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    step_block = next(
        block
        for block in payload["block_diagram_object"]["blocks"]
        if block["block_name"] == "step"
    )
    step_block["block_kind"] = "UnknownExecutableGapBlock"

    imported = BlockDiagram.from_package_dict(payload)
    restored_step = imported.blocks["step"]
    restored_step.parameters["step_time"] = 2.5
    restored_step.parameters["final_value"] = 4.0
    restored_step.parameter_units["final_value"] = "kV"

    refrozen = imported.freeze().to_dict()
    refrozen_step = next(
        block
        for block in refrozen["block_diagram_object"]["blocks"]
        if block["block_name"] == "step"
    )

    assert refrozen_step["block_kind"] == "UnknownExecutableGapBlock"
    assert refrozen_step["parameters"]["step_time"] == 2.5
    assert refrozen_step["parameters"]["final_value"] == 4.0
    assert refrozen_step["parameter_units"]["final_value"] == "kV"


def test_custom_factory_restore_accepts_source_style_class_signature():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    step_block = next(
        block
        for block in payload["block_diagram_object"]["blocks"]
        if block["block_name"] == "step"
    )
    step_block["block_kind"] = "LegacyStepSourceAlias"

    imported = BlockDiagram.from_package_dict(
        payload,
        block_factory={"LegacyStepSourceAlias": StepSource},
    )
    restored_step = imported.blocks["step"]
    refrozen = imported.freeze().to_dict()
    refrozen_step = next(
        block
        for block in refrozen["block_diagram_object"]["blocks"]
        if block["block_name"] == "step"
    )

    assert isinstance(restored_step, StepSource)
    assert restored_step.step_time == step_block["parameters"]["step_time"]
    assert restored_step.initial == step_block["parameters"]["initial_value"]
    assert restored_step.final_value == step_block["parameters"]["final_value"]
    assert refrozen_step["block_kind"] == "LegacyStepSourceAlias"
    assert refrozen_step["parameters"] == step_block["parameters"]


def test_custom_factory_restore_accepts_source_style_callable_signature():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    step_block = next(
        block
        for block in payload["block_diagram_object"]["blocks"]
        if block["block_name"] == "step"
    )
    step_block["block_kind"] = "LegacyStepCallableAlias"

    def legacy_step_factory(name, step_time, initial, final_value):
        return StepSource(
            name=name,
            step_time=step_time,
            initial=initial,
            final_value=final_value,
        )

    imported = BlockDiagram.from_package_dict(
        payload,
        block_factory={"LegacyStepCallableAlias": legacy_step_factory},
    )
    restored_step = imported.blocks["step"]
    refrozen = imported.freeze().to_dict()
    refrozen_step = next(
        block
        for block in refrozen["block_diagram_object"]["blocks"]
        if block["block_name"] == "step"
    )

    assert isinstance(restored_step, StepSource)
    assert restored_step.step_time == step_block["parameters"]["step_time"]
    assert restored_step.initial == step_block["parameters"]["initial_value"]
    assert restored_step.final_value == step_block["parameters"]["final_value"]
    assert refrozen_step["block_kind"] == "LegacyStepCallableAlias"
    assert refrozen_step["parameters"] == step_block["parameters"]


def test_freeze_semantic_card_formal_declarations_are_idempotent():
    diagram = teaching_blockdiagram_sample()
    canonical = diagram.freeze().semantic_card
    diagram.set_semantic_card(
        replace(
            canonical,
            public_capabilities=canonical.public_capabilities
            + (canonical.public_capabilities[0],),
            internal_validation_capabilities=canonical.internal_validation_capabilities
            + (canonical.internal_validation_capabilities[0],),
            notes=canonical.notes + (canonical.notes[0],),
            workflow_bindings=canonical.workflow_bindings + (canonical.workflow_bindings[0],),
            promotion_path=canonical.promotion_path + (canonical.promotion_path[0],),
            asset_paths=canonical.asset_paths + (canonical.asset_paths[0],),
            reference_systems=canonical.reference_systems
            + (canonical.reference_systems[0],),
            integration_targets=canonical.integration_targets
            + (canonical.integration_targets[0],),
            solver_profiles=canonical.solver_profiles + (canonical.solver_profiles[0],),
            boundary_outputs=canonical.boundary_outputs + (canonical.boundary_outputs[0],),
        )
    )

    refreshed = diagram.freeze().semantic_card

    assert refreshed.public_capabilities == canonical.public_capabilities
    assert (
        refreshed.internal_validation_capabilities
        == canonical.internal_validation_capabilities
    )
    assert refreshed.notes == canonical.notes
    assert refreshed.workflow_bindings == canonical.workflow_bindings
    assert refreshed.promotion_path == canonical.promotion_path
    assert refreshed.asset_paths == canonical.asset_paths
    assert refreshed.reference_systems == canonical.reference_systems
    assert refreshed.integration_targets == canonical.integration_targets
    assert refreshed.solver_profiles == canonical.solver_profiles
    assert refreshed.boundary_outputs == canonical.boundary_outputs


def test_acceptance_rejects_duplicate_formal_declarations():
    payload = teaching_blockdiagram_sample().freeze().to_dict()
    payload["semantic_card"]["public_capabilities"].append(
        payload["semantic_card"]["public_capabilities"][0]
    )
    payload["semantic_card"]["solver_profiles"].append(
        payload["semantic_card"]["solver_profiles"][0]
    )

    report = BlockDiagram.from_package_dict(payload).assess_acceptance()
    codes = _diagnostic_codes(report.diagnostics)
    duplicate_diagnostic = next(
        record
        for record in report.diagnostics
        if record.code == "HALA_ACCEPTANCE_DUPLICATE_FORMAL_DECLARATIONS"
    )

    assert "HALA_SEMANTIC_DUPLICATE_FORMAL_DECLARATIONS" in codes
    assert "HALA_ACCEPTANCE_DUPLICATE_FORMAL_DECLARATIONS" in codes
    assert duplicate_diagnostic.context["duplicate_formal_declarations"] == {
        "public_capabilities": [payload["semantic_card"]["public_capabilities"][0]],
        "solver_profiles": [payload["semantic_card"]["solver_profiles"][0]],
    }
    assert not report.passed


def test_acceptance_requires_bridge_replacement_and_exit_plan():
    payload = hala_blockdiagram_research_sample_package().to_dict()
    payload["semantic_card"]["replacement_plan"] = ""
    payload["semantic_card"]["exit_condition"] = ""

    report = BlockDiagram.from_package_dict(payload).assess_acceptance()
    codes = _diagnostic_codes(report.diagnostics)

    assert "HALA_SEMANTIC_BRIDGE_EXIT_GAP" in codes
    assert "HALA_ACCEPTANCE_BRIDGE_EXIT_GAP" in codes
    assert not report.passed


def test_foundation_freeze_loads_from_alias_copy(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json"
    )
    alias_path = (tmp_path / "foundation-freeze.alias.json").resolve()
    shutil.copyfile(source_path, alias_path)

    loaded_freeze = simulate_foundation.hala_blockdiagram_load_foundation_freeze(alias_path)
    expected_payload = json.loads(source_path.read_text(encoding="utf-8"))

    assert loaded_freeze["packet"] == expected_payload["packet"]
    assert loaded_freeze["workspace_entry_id"] == expected_payload["workspace_entry_id"]
    assert loaded_freeze["asset_paths"] == expected_payload["asset_paths"]
    assert loaded_freeze["formal_objects"] == expected_payload["formal_objects"]


def test_foundation_freeze_loads_from_inline_json_bytes():
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json"
    )
    source_bytes = source_path.read_bytes()
    expected_payload = json.loads(source_bytes.decode("utf-8"))
    loaded_freeze = simulate_foundation.hala_blockdiagram_load_foundation_freeze(source_bytes)

    assert loaded_freeze["packet"] == expected_payload["packet"]
    assert loaded_freeze["workspace_entry_id"] == expected_payload["workspace_entry_id"]
    assert loaded_freeze["route_contracts"] == expected_payload["route_contracts"]
    assert loaded_freeze["asset_paths"] == expected_payload["asset_paths"]


def test_foundation_freeze_rejects_contract_drift(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json"
    )
    alias_path = (tmp_path / "foundation-freeze.drift.json").resolve()
    payload = json.loads(source_path.read_text(encoding="utf-8"))
    payload["route_contracts"][0]["target"] = "private_scheduler_lane"
    alias_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    try:
        simulate_foundation.hala_blockdiagram_load_foundation_freeze(alias_path)
    except ValueError as exc:
        assert "drifted from the frozen contract" in str(exc)
    else:
        raise AssertionError("expected drifted foundation freeze payload to be rejected")


def test_acceptance_evaluation_loads_from_alias_copy(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json"
    )
    alias_path = (tmp_path / "acceptance-evaluation.alias.json").resolve()
    shutil.copyfile(source_path, alias_path)

    loaded_evaluation = simulate_foundation.hala_blockdiagram_load_acceptance_evaluation(alias_path)
    expected_payload = json.loads(source_path.read_text(encoding="utf-8"))
    expected_case_names = tuple(
        item["diagram_name"] for item in expected_payload["case_reports"]
    )

    assert loaded_evaluation.passed == expected_payload["passed"]
    assert loaded_evaluation.failing_gate_ids == tuple(expected_payload["failing_gate_ids"])
    assert tuple(report.diagram_name for report in loaded_evaluation.case_reports) == expected_case_names
    assert loaded_evaluation.metrics == expected_payload["metrics"]


def test_acceptance_evaluation_loads_from_inline_json_mapping():
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json"
    )
    payload = json.loads(source_path.read_text(encoding="utf-8"))

    loaded_evaluation = simulate_foundation.hala_blockdiagram_load_acceptance_evaluation(payload)

    assert loaded_evaluation.passed == payload["passed"]
    assert loaded_evaluation.failing_gate_ids == tuple(payload["failing_gate_ids"])
    assert tuple(report.diagram_name for report in loaded_evaluation.case_reports) == tuple(
        item["diagram_name"] for item in payload["case_reports"]
    )
    assert loaded_evaluation.metrics == payload["metrics"]


def test_acceptance_evaluation_rejects_contract_drift(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json"
    )
    alias_path = (tmp_path / "acceptance-evaluation.drift.json").resolve()
    payload = json.loads(source_path.read_text(encoding="utf-8"))
    payload["metrics"]["functional_completeness_floor"] = 0.5
    alias_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    try:
        simulate_foundation.hala_blockdiagram_load_acceptance_evaluation(alias_path)
    except ValueError as exc:
        assert "drifted from the frozen contract" in str(exc)
    else:
        raise AssertionError("expected drifted acceptance evaluation payload to be rejected")


def test_foundation_workspace_entry_loads_from_alias_copy(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json"
    )
    alias_path = (tmp_path / "workspace-entry.alias.json").resolve()
    shutil.copyfile(source_path, alias_path)

    loaded_entry = simulate_foundation.hala_blockdiagram_load_foundation_workspace_entry(alias_path)
    expected_payload = json.loads(source_path.read_text(encoding="utf-8"))
    expected_routes = tuple(
        item["route_id"] for item in expected_payload["route_contracts"]
    )
    expected_sample_ids = tuple(
        item["sample_id"] for item in expected_payload["public_sample_packages"]
    )

    assert loaded_entry.entry_id == expected_payload["entry_id"]
    assert loaded_entry.integration_targets == tuple(expected_payload["integration_targets"])
    assert tuple(route.route_id for route in loaded_entry.route_contracts) == expected_routes
    assert tuple(sample.sample_id for sample in loaded_entry.public_sample_packages) == expected_sample_ids
    assert loaded_entry.acceptance_evaluation.passed == expected_payload["acceptance_evaluation"]["passed"]


def test_foundation_workspace_entry_loads_from_inline_json_text():
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json"
    )
    source_text = source_path.read_text(encoding="utf-8")
    expected_payload = json.loads(source_text)
    loaded_entry = simulate_foundation.hala_blockdiagram_load_foundation_workspace_entry(source_text)

    assert loaded_entry.entry_id == expected_payload["entry_id"]
    assert loaded_entry.integration_targets == tuple(expected_payload["integration_targets"])
    assert tuple(route.route_id for route in loaded_entry.route_contracts) == tuple(
        item["route_id"] for item in expected_payload["route_contracts"]
    )
    assert loaded_entry.acceptance_evaluation.passed == expected_payload["acceptance_evaluation"]["passed"]


def test_foundation_workspace_entry_rejects_contract_drift(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json"
    )
    alias_path = (tmp_path / "workspace-entry.drift.json").resolve()
    payload = json.loads(source_path.read_text(encoding="utf-8"))
    payload["route_contracts"][0]["target"] = "private_scheduler_lane"
    alias_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    try:
        simulate_foundation.hala_blockdiagram_load_foundation_workspace_entry(alias_path)
    except ValueError as exc:
        assert "drifted from the frozen contract" in str(exc)
    else:
        raise AssertionError("expected drifted workspace entry payload to be rejected")


def test_workspace_route_block_diagram_loader_restores_public_sample_from_workspace_entry(
    tmp_path,
):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json"
    )
    alias_path = (tmp_path / "workspace-entry.route.alias.json").resolve()
    shutil.copyfile(source_path, alias_path)

    diagram = hala_blockdiagram_load_workspace_route_block_diagram(
        "hala.scheduler.blockdiagram",
        "research_sample",
        workspace_entry=alias_path,
    )

    assert diagram.freeze().to_dict() == hala_blockdiagram_research_sample_package().to_dict()


def test_workspace_route_block_diagram_loader_rejects_loaded_package_workflow_drift(
    tmp_path,
):
    workflow_id = "solver_strategy_and_experiment_configuration"
    payload = hala_blockdiagram_research_sample_package().to_dict()
    payload["semantic_card"]["workflow_bindings"] = [
        item for item in payload["semantic_card"]["workflow_bindings"] if item != workflow_id
    ]
    package_path = (tmp_path / "research-route-workflow-drift.json").resolve()
    package_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    sample = hala_blockdiagram_public_sample_package("research_sample")
    assert sample is not None
    drifted_sample = replace(sample, package_asset=str(package_path))

    try:
        hala_blockdiagram_load_workspace_route_block_diagram(
            "route.blockdiagram.task_scheduler",
            drifted_sample,
        )
    except ValueError as exc:
        message = str(exc)
        assert "loaded block-diagram package does not expose every workflow required" in message
        assert workflow_id in message
    else:
        raise AssertionError("expected workspace route loader to reject package workflow drift")


def test_workspace_route_block_diagram_loader_rejects_loaded_package_entry_drift(
    tmp_path,
):
    payload = hala_blockdiagram_research_sample_package().to_dict()
    payload["block_diagram_object"]["scheduler_entry"] = "hala.scheduler.private_lane"
    package_path = (tmp_path / "research-route-entry-drift.json").resolve()
    package_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    sample = hala_blockdiagram_public_sample_package("research_sample")
    assert sample is not None
    drifted_sample = replace(sample, package_asset=str(package_path))

    try:
        hala_blockdiagram_load_workspace_route_block_diagram(
            "route.blockdiagram.task_scheduler",
            drifted_sample,
        )
    except ValueError as exc:
        message = str(exc)
        assert "does not match the workspace route entry bindings" in message
        assert "scheduler_entry" in message
    else:
        raise AssertionError("expected workspace route loader to reject package entry drift")


def test_workspace_route_block_diagram_loader_rejects_internal_only_sample_reference():
    try:
        hala_blockdiagram_load_workspace_route_block_diagram(
            "route.blockdiagram.desktop_shell",
            "hardware_promotion_evaluation",
        )
    except KeyError as exc:
        assert "unknown public block-diagram sample reference" in str(exc)
    else:
        raise AssertionError("expected internal-only sample to be rejected by the workspace loader")


def test_foundation_packet_loads_from_alias_copy(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json"
    )
    alias_path = (tmp_path / "foundation-packet.alias.json").resolve()
    shutil.copyfile(source_path, alias_path)

    loaded_packet = simulate_foundation.hala_blockdiagram_load_foundation_packet(alias_path)
    expected_payload = json.loads(source_path.read_text(encoding="utf-8"))

    assert loaded_packet.packet == expected_payload["packet"]
    assert loaded_packet.workspace_entry_id == expected_payload["workspace_entry_id"]
    assert tuple(route.route_id for route in loaded_packet.route_contracts) == tuple(
        item["route_id"] for item in expected_payload["route_contracts"]
    )
    assert loaded_packet.acceptance_evaluation.passed == expected_payload["acceptance_evaluation"]["passed"]


def test_foundation_packet_rejects_inline_contract_drift():
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json"
    )
    payload = json.loads(source_path.read_text(encoding="utf-8"))
    payload["route_contracts"][0]["target"] = "private_scheduler_lane"

    try:
        simulate_foundation.hala_blockdiagram_load_foundation_packet(payload)
    except ValueError as exc:
        assert "drifted from the frozen contract" in str(exc)
    else:
        raise AssertionError("expected inline drifted foundation packet payload to be rejected")


def test_foundation_packet_rejects_contract_drift(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json"
    )
    alias_path = (tmp_path / "foundation-packet.drift.json").resolve()
    payload = json.loads(source_path.read_text(encoding="utf-8"))
    payload["route_contracts"][0]["target"] = "private_scheduler_lane"
    alias_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    try:
        simulate_foundation.hala_blockdiagram_load_foundation_packet(alias_path)
    except ValueError as exc:
        assert "drifted from the frozen contract" in str(exc)
    else:
        raise AssertionError("expected drifted foundation packet payload to be rejected")


def test_foundation_manifest_loads_from_alias_copy(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json"
    )
    alias_path = (tmp_path / "foundation-manifest.alias.json").resolve()
    shutil.copyfile(source_path, alias_path)

    loaded_manifest = simulate_foundation.hala_blockdiagram_load_foundation_manifest(alias_path)
    expected_payload = json.loads(source_path.read_text(encoding="utf-8"))

    assert loaded_manifest["foundation_boundary"].stage.value == expected_payload["foundation_boundary"]["stage"]
    assert loaded_manifest["foundation_packet"].packet == expected_payload["foundation_packet"]["packet"]
    assert loaded_manifest["workspace_entry"].entry_id == expected_payload["workspace_entry"]["entry_id"]
    assert loaded_manifest["acceptance_evaluation"].passed == expected_payload["acceptance_evaluation"]["passed"]
    assert loaded_manifest["asset_paths"] == expected_payload["asset_paths"]


def test_foundation_manifest_loads_from_inline_json_bytes():
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json"
    )
    source_bytes = source_path.read_bytes()
    expected_payload = json.loads(source_bytes.decode("utf-8"))
    loaded_manifest = simulate_foundation.hala_blockdiagram_load_foundation_manifest(source_bytes)

    assert loaded_manifest["foundation_boundary"].stage.value == expected_payload["foundation_boundary"]["stage"]
    assert loaded_manifest["foundation_packet"].packet == expected_payload["foundation_packet"]["packet"]
    assert loaded_manifest["workspace_entry"].entry_id == expected_payload["workspace_entry"]["entry_id"]
    assert loaded_manifest["acceptance_evaluation"].passed == expected_payload["acceptance_evaluation"]["passed"]
    assert loaded_manifest["asset_paths"] == expected_payload["asset_paths"]


def test_foundation_manifest_rejects_contract_drift(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json"
    )
    alias_path = (tmp_path / "foundation-manifest.drift.json").resolve()
    payload = json.loads(source_path.read_text(encoding="utf-8"))
    payload["route_contracts"][0]["target"] = "private_scheduler_lane"
    alias_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    try:
        simulate_foundation.hala_blockdiagram_load_foundation_manifest(alias_path)
    except ValueError as exc:
        assert "drifted from the frozen contract" in str(exc)
    else:
        raise AssertionError("expected drifted foundation manifest payload to be rejected")


def test_write_foundation_assets_materializes_repo_style_freeze_stage_tree(tmp_path):
    export_root = (tmp_path / "materialized-bundle").resolve()
    freeze_stage_root = export_root / "rsrc/hala-simulate/freeze-stage"
    written_paths = simulate_foundation.hala_blockdiagram_write_foundation_assets(export_root)

    _assert_materialized_foundation_assets(written_paths, freeze_stage_root)

    exported_packet = json.loads(
        (freeze_stage_root / "blockdiagram_foundation_packet.json").read_text(encoding="utf-8")
    )
    exported_workspace_entry = json.loads(
        (freeze_stage_root / "blockdiagram_foundation_workspace_entry.json").read_text(
            encoding="utf-8"
        )
    )
    loaded_teaching = BlockDiagram.load_package(
        freeze_stage_root / "blockdiagram_teaching_sample.json"
    )

    assert exported_packet["packet"] == simulate_foundation.HALA_BLOCKDIAGRAM_FOUNDATION_PACKET
    assert exported_workspace_entry["entry_id"] == exported_packet["workspace_entry_id"]
    assert exported_packet["asset_paths"] == list(simulate_foundation._canonical_asset_paths())
    assert loaded_teaching.freeze().to_dict() == (
        simulate_foundation.hala_blockdiagram_teaching_sample_package().to_dict()
    )


def test_write_foundation_assets_accepts_hala_simulate_root(tmp_path):
    export_root = (tmp_path / "materialized-bundle" / "rsrc" / "hala-simulate").resolve()
    freeze_stage_root = export_root / "freeze-stage"

    written_paths = simulate_foundation.hala_blockdiagram_write_foundation_assets(export_root)

    _assert_materialized_foundation_assets(written_paths, freeze_stage_root)


def test_write_foundation_assets_accepts_explicit_freeze_stage_root(tmp_path):
    freeze_stage_root = (
        tmp_path / "materialized-bundle" / "rsrc" / "hala-simulate" / "freeze-stage"
    ).resolve()

    written_paths = simulate_foundation.hala_blockdiagram_write_foundation_assets(
        freeze_stage_root
    )

    _assert_materialized_foundation_assets(written_paths, freeze_stage_root)


def test_write_foundation_assets_reuses_existing_freeze_stage_child(tmp_path):
    export_root = (tmp_path / "custom-export-root").resolve()
    freeze_stage_root = export_root / "freeze-stage"
    freeze_stage_root.mkdir(parents=True)

    written_paths = simulate_foundation.hala_blockdiagram_write_foundation_assets(export_root)

    _assert_materialized_foundation_assets(written_paths, freeze_stage_root)


def test_write_foundation_assets_preserves_canonical_contract_payloads(monkeypatch, tmp_path):
    export_root = (tmp_path / "canonical-export").resolve()
    freeze_stage_root = export_root / "rsrc" / "hala-simulate" / "freeze-stage"
    canonical_asset_dir = (
        Path(__file__).resolve().parents[3] / "rsrc/hala-simulate/freeze-stage"
    )

    def _forbidden_cached_callable():
        def _unexpected_dynamic_call(*args, **kwargs):
            raise AssertionError("dynamic foundation assembly should not be used for canonical writes")

        _unexpected_dynamic_call.cache_clear = lambda: None
        return _unexpected_dynamic_call

    monkeypatch.setattr(
        simulate_foundation,
        "hala_blockdiagram_acceptance_evaluation",
        _forbidden_cached_callable(),
    )
    monkeypatch.setattr(
        simulate_foundation,
        "hala_blockdiagram_foundation_packet",
        _forbidden_cached_callable(),
    )
    monkeypatch.setattr(
        simulate_foundation,
        "hala_blockdiagram_foundation_boundary",
        _forbidden_cached_callable(),
    )
    monkeypatch.setattr(
        simulate_foundation,
        "hala_blockdiagram_foundation_workspace_entry",
        _forbidden_cached_callable(),
    )
    monkeypatch.setattr(
        simulate_foundation,
        "hala_blockdiagram_foundation_manifest",
        _forbidden_cached_callable(),
    )

    written_paths = simulate_foundation.hala_blockdiagram_write_foundation_assets(export_root)

    _assert_materialized_foundation_assets(written_paths, freeze_stage_root)

    for asset_name in (
        "blockdiagram_foundation_freeze.json",
        "blockdiagram_acceptance_evaluation.json",
        "blockdiagram_foundation_packet.json",
        "blockdiagram_foundation_boundary.json",
        "blockdiagram_foundation_workspace_entry.json",
        "blockdiagram_foundation_manifest.json",
    ):
        assert json.loads((freeze_stage_root / asset_name).read_text(encoding="utf-8")) == json.loads(
            (canonical_asset_dir / asset_name).read_text(encoding="utf-8")
        )


def test_foundation_boundary_loads_from_alias_copy(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json"
    )
    alias_path = (tmp_path / "foundation-boundary.alias.json").resolve()
    shutil.copyfile(source_path, alias_path)
    expected_payload = json.loads(source_path.read_text(encoding="utf-8"))

    loaded_boundary = hala_blockdiagram_load_foundation_boundary(alias_path)

    assert loaded_boundary.stage.value == expected_payload["stage"]
    assert {
        item.capability for item in loaded_boundary.public_mainline.capabilities
    } == {
        item["capability"] for item in expected_payload["public_mainline"]["capabilities"]
    }
    assert {
        item.capability for item in loaded_boundary.internal_validation.capabilities
    } == {
        item["capability"] for item in expected_payload["internal_validation"]["capabilities"]
    }


def test_foundation_boundary_loads_from_inline_json_bytes():
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json"
    )
    source_bytes = source_path.read_bytes()
    expected_payload = json.loads(source_bytes.decode("utf-8"))

    loaded_boundary = hala_blockdiagram_load_foundation_boundary(source_bytes)

    assert loaded_boundary.stage.value == expected_payload["stage"]
    assert tuple(loaded_boundary.asset_paths) == tuple(expected_payload["asset_paths"])


def test_foundation_boundary_rejects_contract_drift(tmp_path):
    source_path = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json"
    )
    alias_path = (tmp_path / "foundation-boundary.drift.json").resolve()
    payload = json.loads(source_path.read_text(encoding="utf-8"))
    payload["public_mainline"]["route_contracts"][0]["target"] = "private_scheduler_lane"
    alias_path.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    try:
        hala_blockdiagram_load_foundation_boundary(alias_path)
    except ValueError as exc:
        assert "drifted from the frozen contract" in str(exc)
    else:
        raise AssertionError("expected drifted foundation boundary payload to be rejected")


def test_foundation_boundary_splits_public_mainline_and_internal_validation():
    boundary = hala_blockdiagram_foundation_boundary()
    public_case_ids = {
        case.case_id
        for case in simulate_foundation.hala_blockdiagram_acceptance_suite(public_only=True)
    }
    all_case_ids = {
        case.case_id
        for case in simulate_foundation.hala_blockdiagram_acceptance_suite(public_only=False)
    }
    public_sample_ids = {
        sample.sample_id
        for sample in simulate_foundation.hala_blockdiagram_public_sample_packages(public_only=True)
    }
    all_sample_ids = {
        sample.sample_id
        for sample in simulate_foundation.hala_blockdiagram_public_sample_packages(public_only=False)
    }
    public_deliverables = {
        item.deliverable_id
        for item in simulate_foundation.hala_blockdiagram_stage_deliverables()
        if item.public
    }
    all_deliverables = {
        item.deliverable_id for item in simulate_foundation.hala_blockdiagram_stage_deliverables()
    }
    public_route_ids = {
        route.route_id
        for route in simulate_foundation.hala_blockdiagram_workspace_route_contracts()
        if route.public
    }
    all_route_ids = {
        route.route_id for route in simulate_foundation.hala_blockdiagram_workspace_route_contracts()
    }

    assert boundary.stage == simulate_foundation.BlockDiagramFoundationStage.FOUNDATION_FREEZE
    assert boundary.frozen_objects == (
        "block_diagram_object",
        "connection_topology_table",
        "layout_record",
        "semantic_card",
    )
    assert {
        item.capability for item in boundary.public_mainline.capabilities
    } == set(simulate_foundation.hala_blockdiagram_foundation_packet().public_capabilities)
    assert {
        item.capability for item in boundary.internal_validation.capabilities
    } == set(
        simulate_foundation.hala_blockdiagram_foundation_packet().internal_validation_capabilities
    )
    assert {item.template_id for item in boundary.public_mainline.template_assets} == {
        "blockdiagram_teaching_sample",
        "blockdiagram_research_sample",
    }
    assert {item.template_id for item in boundary.internal_validation.template_assets} == {
        "blockdiagram_hardware_promotion_evaluation",
    }
    assert {item.sample_id for item in boundary.public_mainline.sample_packages} == public_sample_ids
    assert {item.sample_id for item in boundary.internal_validation.sample_packages} == (
        all_sample_ids - public_sample_ids
    )
    assert {item.case_id for item in boundary.public_mainline.acceptance_cases} == public_case_ids
    assert {item.case_id for item in boundary.internal_validation.acceptance_cases} == (
        all_case_ids - public_case_ids
    )
    assert {item.deliverable_id for item in boundary.public_mainline.stage_deliverables} == (
        public_deliverables
    )
    assert {item.deliverable_id for item in boundary.internal_validation.stage_deliverables} == (
        all_deliverables - public_deliverables
    )
    assert {item.route_id for item in boundary.public_mainline.route_contracts} == public_route_ids
    assert {item.route_id for item in boundary.internal_validation.route_contracts} == (
        all_route_ids - public_route_ids
    )
    assert {item.capability_id for item in boundary.public_mainline.promotion_rules} == set()
    assert {item.capability_id for item in boundary.internal_validation.promotion_rules} == {
        "format_bridge_exit_plan",
        "avx2_realtime_component_evaluation",
        "avx512_batch_simulation_evaluation",
        "cuda_parameter_scan_evaluation",
    }


def test_native_export_readiness_contract_includes_foundation_boundary(monkeypatch):
    expected_boundary_asset = (
        "foundation_boundary",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json",
    )

    assert expected_boundary_asset in simulate_foundation._NATIVE_EXPORT_CANONICAL_JSON_ASSETS

    simulate_foundation._foundation_asset.cache_clear()
    simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
    monkeypatch.setattr(simulate_foundation, "_native_asset_exports_ready", lambda: True)
    monkeypatch.setattr(simulate_foundation, "_prefer_native_asset_exports", lambda: False)

    try:
        packet = simulate_foundation.hala_blockdiagram_foundation_packet()
    finally:
        simulate_foundation.hala_blockdiagram_foundation_packet.cache_clear()
        simulate_foundation._foundation_asset.cache_clear()

    ready_diagnostic = next(
        record
        for record in packet.diagnostics
        if record.code == "HALA_BLOCKDIAGRAM_NATIVE_ASSET_EXPORTS_READY"
    )

    assert (
        ready_diagnostic.context["json_asset_count"]
        == len(simulate_foundation._NATIVE_EXPORT_CANONICAL_JSON_ASSETS)
    )
    assert ready_diagnostic.context["json_asset_count"] == 6


def test_foundation_surface_packet_advertises_restore_loaders():
    freeze_stage_root = Path(__file__).resolve().parents[3] / "rsrc/hala-simulate/freeze-stage"
    packet_asset = freeze_stage_root / "blockdiagram_foundation_packet.json"
    workspace_entry_asset = freeze_stage_root / "blockdiagram_foundation_workspace_entry.json"
    manifest_asset = freeze_stage_root / "blockdiagram_foundation_manifest.json"
    packet = simulate_foundation.hala_blockdiagram_load_foundation_packet(packet_asset)
    workspace_entry = simulate_foundation.hala_blockdiagram_load_foundation_workspace_entry(
        workspace_entry_asset
    )
    manifest = simulate_foundation.hala_blockdiagram_load_foundation_manifest(manifest_asset)
    expected_restore_operations = {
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
        "hala_blockdiagram_load_semantic_card",
    }

    packet_operations = set(packet.surface_packet.operations)
    workspace_operations = set(workspace_entry.foundation_packet.surface_packet.operations)
    manifest_operations = set(manifest["surface_packet"].operations)

    assert expected_restore_operations.issubset(packet_operations)
    assert expected_restore_operations.issubset(workspace_operations)
    assert expected_restore_operations.issubset(manifest_operations)
    assert packet_operations == workspace_operations
    assert packet_operations == manifest_operations
    assert len(packet.surface_packet.operations) == len(packet_operations)


def test_package_loader_accepts_alias_paths_inline_json_and_package_instances(tmp_path):
    teaching_package = teaching_blockdiagram_sample().freeze()
    research_package = hala_blockdiagram_research_sample_package()
    research_asset = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json"
    )
    research_alias = tmp_path / "research.package.alias.min.json"
    shutil.copyfile(research_asset, research_alias)
    source_text = research_asset.read_text(encoding="utf-8")

    assert hala_blockdiagram_load_package("teaching_sample") == teaching_package
    assert hala_blockdiagram_load_package(research_alias) == research_package
    assert hala_blockdiagram_load_package(source_text) == research_package
    assert hala_blockdiagram_load_package(research_package) is research_package


def test_formal_object_loaders_extract_frozen_sections_from_public_sample_references(tmp_path):
    teaching_package = teaching_blockdiagram_sample().freeze()
    research_package = hala_blockdiagram_research_sample_package()
    research_asset = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json"
    )
    research_alias = tmp_path / "research.sample.alias.min.json"
    shutil.copyfile(research_asset, research_alias)

    assert hala_blockdiagram_load_block_diagram_object("teaching_sample") == (
        teaching_package.block_diagram_object
    )
    assert hala_blockdiagram_load_connection_topology_table("blockdiagram_teaching_sample") == (
        teaching_package.connection_topology_table
    )
    assert hala_blockdiagram_load_layout_record(str(research_alias)) == research_package.layout_record
    assert hala_blockdiagram_load_semantic_card(research_asset) == research_package.semantic_card


def test_formal_object_loader_accepts_inline_json_and_package_instance():
    research_asset = (
        Path(__file__).resolve().parents[3]
        / "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json"
    )
    source_text = research_asset.read_text(encoding="utf-8")
    package = hala_blockdiagram_research_sample_package()

    assert hala_blockdiagram_load_formal_object(
        "layout_record",
        reference=source_text,
    ) == package.layout_record
    assert hala_blockdiagram_load_formal_object(
        "semantic_card",
        reference=package,
    ) == package.semantic_card


def test_formal_object_loader_supports_internal_validation_package_and_rejects_unknown_id():
    hardware_package = simulate_foundation.hala_blockdiagram_hardware_promotion_evaluation_package()

    assert hala_blockdiagram_load_formal_object(
        "connection_topology_table",
        reference="hardware_promotion_evaluation",
    ) == hardware_package.connection_topology_table

    try:
        hala_blockdiagram_load_formal_object(
            "workspace_entry",
            reference="teaching_sample",
        )
    except KeyError as exc:
        assert "unknown block-diagram formal object id" in str(exc)
    else:
        raise AssertionError("expected unknown formal object id to be rejected")
