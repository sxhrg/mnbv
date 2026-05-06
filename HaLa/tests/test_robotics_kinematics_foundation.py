from dataclasses import replace

import pytest

from hala.robotics import (
    RoboticsKinematicsStage,
    hala_robotics_kinematics_acceptance_case_at,
    hala_robotics_kinematics_acceptance_case_count,
    hala_robotics_kinematics_acceptance_gate_default,
    hala_robotics_kinematics_foundation_workspace_entry,
    hala_robotics_kinematics_public_sample_inventory_find,
    hala_robotics_kinematics_public_sample_package_at,
    hala_robotics_kinematics_public_sample_package_count,
    hala_robotics_kinematics_public_sample_package_find,
    hala_robotics_kinematics_public_sample_packages,
    hala_robotics_kinematics_run_acceptance_case_by_index,
    hala_robotics_kinematics_template_asset_find,
)


def test_public_sample_package_lookup_helpers():
    packages = hala_robotics_kinematics_public_sample_packages()

    assert packages
    assert hala_robotics_kinematics_public_sample_package_count() == len(packages)
    assert hala_robotics_kinematics_public_sample_package_at(-1) is None
    assert hala_robotics_kinematics_public_sample_package_at(len(packages)) is None

    sensor_package = hala_robotics_kinematics_public_sample_package_at(2)
    assert sensor_package is not None
    assert sensor_package == packages[2]
    assert sensor_package.sample_id == "robotics_kinematics_sensor_case_v1"

    package_by_id = hala_robotics_kinematics_public_sample_package_find(
        sensor_package.sample_id
    )
    assert package_by_id == sensor_package
    assert hala_robotics_kinematics_public_sample_package_find("missing_sample") is None

    inventory = hala_robotics_kinematics_public_sample_inventory_find(
        sensor_package.sample_id
    )
    assert inventory is not None
    assert sensor_package.template_id == inventory.template_id
    assert sensor_package.asset_path == inventory.asset_path
    assert sensor_package.explain_report.ready_for_freeze == inventory.ready_for_freeze
    assert sensor_package.result_package.package_path == inventory.result_package_path
    assert sensor_package.cache_package.package_path == inventory.cache_package_path
    assert (
        sensor_package.scenario_package.package_path
        == inventory.scenario_package_path
    )


def test_dynamics_template_uses_canonical_replay_entrypoints():
    dynamics_template_path = (
        "rsrc/hala-robotics/templates/"
        "robotics_kinematics_dynamics_replay_template.json"
    )
    legacy_template_path = (
        "rsrc/hala-robotics/templates/"
        "robotics_kinematics_planning_control_template.json"
    )

    dynamics_template = hala_robotics_kinematics_template_asset_find(
        "robotics_kinematics_dynamics_replay"
    )
    assert dynamics_template is not None
    assert dynamics_template.asset_path == dynamics_template_path

    workspace = hala_robotics_kinematics_foundation_workspace_entry()
    assert tuple(asset.template_id for asset in workspace.template_assets) == (
        "robotics_kinematics_teaching",
        "robotics_kinematics_sensor_mount",
        "robotics_kinematics_dynamics_replay",
    )
    assert tuple(asset.asset_path for asset in workspace.template_assets) == (
        "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
        "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
        dynamics_template_path,
    )
    assert workspace.asset_inventory["template_assets"] == (
        "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
        "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
        dynamics_template_path,
    )
    assert legacy_template_path not in workspace.asset_inventory["template_assets"]
    assert legacy_template_path not in tuple(
        asset.asset_path for asset in workspace.template_assets
    )

    dynamics_inventory = hala_robotics_kinematics_public_sample_inventory_find(
        "robotics_kinematics_dynamics_case_v1"
    )
    assert dynamics_inventory is not None
    assert dynamics_inventory.template_id == "robotics_kinematics_dynamics_replay"
    assert dynamics_inventory.asset_path == (
        "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json"
    )


@pytest.mark.parametrize(
    "index",
    range(hala_robotics_kinematics_acceptance_case_count()),
)
def test_run_acceptance_case_by_index_summary(index: int):
    gate = replace(
        hala_robotics_kinematics_acceptance_gate_default(),
        max_runtime_us=100_000.0,
    )
    summary = hala_robotics_kinematics_run_acceptance_case_by_index(index, gate)

    assert summary.case_count == 1
    assert summary.passed_case_count == 1
    assert summary.passes_functionality
    assert summary.passes_numerical_stability
    assert summary.passes_performance


def test_run_acceptance_case_by_index_can_include_report():
    gate = replace(
        hala_robotics_kinematics_acceptance_gate_default(),
        max_runtime_us=100_000.0,
    )
    acceptance_case = hala_robotics_kinematics_acceptance_case_at(2)

    summary, report = hala_robotics_kinematics_run_acceptance_case_by_index(
        2,
        gate,
        include_report=True,
    )

    assert summary.case_count == 1
    assert summary.passed_case_count == 1
    assert report.stage is RoboticsKinematicsStage.FOUNDATION_FREEZE
    assert report.ready_for_freeze
    assert report.template_id == acceptance_case.template_id
    assert report.diagnostic_tags
