import hala
from hala.cli.main import main as cli_main
from hala.core import (
    master_application_convergence_status,
    master_application_convergence_status_text,
    master_application_integration_manifest,
)


def test_master_application_integration_manifest_is_public():
    assert callable(hala.master_application_integration_manifest)
    assert callable(master_application_integration_manifest)

    manifest = master_application_integration_manifest()
    top_level_manifest = hala.master_application_integration_manifest()

    assert top_level_manifest["packet"] == manifest["packet"]
    assert manifest["packet"] == "P1-MASTER-APPLICATION-INTEGRATION-001"
    assert manifest["stage"] == "foundation_freeze"
    assert manifest["version_tag"] == "hala.master_application.integration.v1"
    assert manifest["plan_reference"] == "HaLa-PLAN-01"
    assert manifest["acceptance_report"]["passed"] is True
    assert "data_directory_database" in manifest["covered_foundations"]
    assert "project_engineering_space" in manifest["covered_foundations"]
    assert "publish_offline_delivery" in manifest["covered_foundations"]
    assert "parallel_scheduler_foundation" in manifest["covered_foundations"]
    assert "visualization_2d_foundation" in manifest["covered_foundations"]

    lane_index = {item["lane_id"]: item for item in manifest["integration_lanes"]}
    assert len(lane_index) == 8
    assert {
        item["display_name"] for item in manifest["integration_lanes"]
    } == {
        "统一桌面壳层与工作区",
        "统一任务调度器",
        "统一项目与工程空间",
        "统一数据目录与数据库",
        "统一可视化与报告系统",
        "统一日志与诊断中心",
        "统一帮助与模板系统",
        "统一发布与离线分发",
    }

    assert "parallel_scheduler_foundation" in lane_index["task_scheduler"]["integrated_foundations"]
    assert "visualization_2d_foundation" in lane_index["visualization_report"]["integrated_foundations"]
    assert lane_index["data_directory_database"]["status"] == "foundation_frozen"
    assert lane_index["data_directory_database"]["integrated_foundation_count"] >= 20
    assert lane_index["project_engineering_space"]["status"] == "foundation_frozen"
    assert lane_index["project_engineering_space"]["integrated_foundation_count"] >= 10
    assert any(
        path.endswith("src/hala/core/project_engineering_space.py")
        for path in lane_index["project_engineering_space"]["source_docs"]
    )
    assert any(
        path.endswith("src/hala/core/data_directory_database.py")
        for path in lane_index["data_directory_database"]["source_docs"]
    )
    assert lane_index["publish_offline_delivery"]["integrated_foundation_count"] >= 1
    assert lane_index["help_template_system"]["integrated_foundation_count"] >= 1
    assert any(
        path.endswith("csrc/include/hala/shell/delivery_registry.h")
        for path in lane_index["publish_offline_delivery"]["source_docs"]
    )
    assert any(
        path.endswith("csrc/include/hala/shell/offline_distribution_registry.h")
        for path in lane_index["publish_offline_delivery"]["source_docs"]
    )
    assert any(
        path.endswith("rsrc/hala-numeric/distribution/units_offline_delivery_bundle.json")
        for path in lane_index["publish_offline_delivery"]["source_docs"]
    )
    assert any(
        path.endswith("rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json")
        for path in lane_index["publish_offline_delivery"]["source_docs"]
    )
    assert any(
        path.endswith("csrc/include/hala/shell/release_train_registry.h")
        for path in lane_index["publish_offline_delivery"]["source_docs"]
    )
    assert any(
        path.endswith("src/hala/core/master_application_integration.py")
        for path in manifest["source_docs"]["python_surface"]
    )
    assert any(
        path.endswith("src/hala/core/data_directory_database.py")
        for path in manifest["source_docs"]["python_surface"]
    )
    assert any(
        path.endswith("src/hala/core/project_engineering_space.py")
        for path in manifest["source_docs"]["python_surface"]
    )
    assert any(
        path.endswith("src/hala/core/workspace_registry.py")
        for path in manifest["source_docs"]["python_surface"]
    )
    assert manifest["priority_recommendation"]["lane_id"] == "publish_offline_delivery"
    assert "ops/scripts/run_phase1_installed_package_smoke.ps1" in manifest["priority_recommendation"]["target_files"]
    assert manifest["priority_recommendation"]["basis"]["supporting_asset_count"] == len(
        lane_index["publish_offline_delivery"]["supporting_assets"]
    )
    assert any(
        item["lane_id"] == "publish_offline_delivery" for item in manifest["highest_risk_gaps"]
    )
    assert any(
        path.endswith("csrc/tests/test_shell_offline_distribution.cpp")
        for path in manifest["source_docs"]["delivery_surface"]
    )
    assert any(
        path.endswith("rsrc/hala-numeric/distribution/units_offline_delivery_bundle.json")
        for path in manifest["source_docs"]["delivery_surface"]
    )
    assert any(
        path.endswith("csrc/tests/test_shell_release_train_registry.cpp")
        for path in manifest["source_docs"]["delivery_surface"]
    )
    assert any(
        path.endswith("rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json")
        for path in manifest["source_docs"]["delivery_surface"]
    )
    assert any(
        path.endswith("rsrc/hala-numeric/distribution/phase1_release_train_bundle.json")
        for path in manifest["source_docs"]["delivery_surface"]
    )


def test_master_application_convergence_status_is_public_and_actionable():
    assert callable(hala.master_application_convergence_status)
    assert callable(hala.master_application_convergence_status_text)
    assert callable(master_application_convergence_status)
    assert callable(master_application_convergence_status_text)

    status = master_application_convergence_status()
    top_level_status = hala.master_application_convergence_status()

    assert top_level_status["packet"] == status["packet"]
    assert status["packet"] == "P1-MASTER-APPLICATION-INTEGRATION-001"
    assert status["stage"] == "foundation_freeze"
    assert status["plan_reference"] == "HaLa-PLAN-01"
    assert status["passed"] is True
    assert status["lane_count"] == 8
    assert status["covered_lane_count"] == 8
    assert status["covered_foundation_count"] >= 20
    assert status["status_counts"]["foundation_frozen"] >= 1
    assert status["priority_recommendation"]["lane_id"] == "publish_offline_delivery"
    assert status["priority_recommendation"]["target_files"]
    assert any(
        item["lane_id"] == "publish_offline_delivery"
        for item in status["highest_risk_gaps"]
    )

    rendered = master_application_convergence_status_text()
    assert "Packet: P1-MASTER-APPLICATION-INTEGRATION-001" in rendered
    assert "Lanes: 8/8 covered" in rendered
    assert "PriorityLane: publish_offline_delivery" in rendered


def test_cli_prints_convergence_status_without_entering_repl(capsys):
    assert cli_main(["--convergence-status"]) == 0
    rendered = capsys.readouterr().out

    assert "Packet: P1-MASTER-APPLICATION-INTEGRATION-001" in rendered
    assert "AcceptancePassed: yes" in rendered
    assert "PriorityLane: publish_offline_delivery" in rendered


def test_cli_prints_convergence_status_json(capsys):
    assert cli_main(["--convergence-json"]) == 0
    rendered = capsys.readouterr().out

    assert '"packet": "P1-MASTER-APPLICATION-INTEGRATION-001"' in rendered
    assert '"lane_count": 8' in rendered
    assert '"priority_recommendation"' in rendered
