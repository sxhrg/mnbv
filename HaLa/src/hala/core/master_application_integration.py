"""Direction 01 whole-machine integration contracts for HaLa."""

from __future__ import annotations

import copy
from pathlib import Path
from typing import Any, Dict, Iterable, Mapping, Tuple


MASTER_APPLICATION_INTEGRATION_PACKET = "P1-MASTER-APPLICATION-INTEGRATION-001"
MASTER_APPLICATION_INTEGRATION_VERSION_TAG = "hala.master_application.integration.v1"
MASTER_APPLICATION_INTEGRATION_STAGE = "foundation_freeze"
MASTER_APPLICATION_PLAN_REFERENCE = "HaLa-PLAN-01"

_PROJECT_ROOT = Path(__file__).resolve().parents[3]

_WORKFLOW_BINDINGS = (
    "整机契约冻结与公共对象定稿",
    "25 个方向并行开发的合同评审",
    "共享能力缺口回写到算法库",
    "桌面壳层、任务系统与数据库联调",
    "结果、日志、报告与模板统一交付",
    "Windows 首发体验、安装与硬件适配",
    "企业交付、离线分发与版本治理",
)

_SERVED_ROLES = (
    "平台架构师",
    "桌面与交互工程负责人",
    "算法库接口协调负责人",
    "任务调度与性能工程师",
    "数据与工程空间负责人",
    "质量与验收负责人",
    "产品与交付负责人",
)

_LANE_DEFINITIONS = (
    {
        "lane_id": "desktop_shell_workspace",
        "display_name": "统一桌面壳层与工作区",
        "aliases": (
            "desktop_shell.workspace",
            "desktop_shell_workspace",
            "unified_desktop_shell_workspace",
            "desktop_workspace",
            "hala://desktop",
        ),
        "source_docs": (
            "csrc/include/hala/shell/active_context.h",
            "csrc/include/hala/shell/workspace_session.h",
            "csrc/include/hala/shell/recent_projects.h",
            "csrc/include/hala/shell/result_dock.h",
            "csrc/shell/context/active_context.cpp",
            "csrc/shell/workspace/workspace_session.cpp",
            "csrc/shell/recent/recent_projects.cpp",
            "csrc/shell/result_dock/result_dock.cpp",
        ),
        "support_keywords": ("workspace_entry", "workspace", "panel_layout"),
        "gap_note": (
            "原生壳层类已经存在，但当前公开 Python 面仍缺少一个把工作区会话、"
            "最近项目、结果停靠区收束成正式整机入口的统一表面。"
        ),
    },
    {
        "lane_id": "task_scheduler",
        "display_name": "统一任务调度器",
        "aliases": (
            "task_scheduler",
            "unified_task_scheduler",
            "hala://scheduler",
        ),
        "source_docs": (
            "src/hala/parallel/scheduler_assets.py",
            "src/hala/parallel/assets/scheduler_workspace_entry.json",
            "csrc/accel/task_scheduler.h",
            "csrc/accel/task_scheduler.c",
            "csrc/tests/test_task_scheduler.c",
        ),
        "support_keywords": ("scheduler", "workflow_runtime", "thread_pool", "gpu_job_ticket"),
        "gap_note": (
            "调度器已经形成正式冻结件，但它仍主要作为并行方向的能力存在，"
            "还没有成为所有整机入口共同复用的唯一调度总线。"
        ),
    },
    {
        "lane_id": "project_engineering_space",
        "display_name": "统一项目与工程空间",
        "aliases": (
            "project_space",
            "project_engineering_space",
            "hala://project",
        ),
        "source_docs": (
            "src/hala/core/project_engineering_space.py",
            "src/hala/core/foundation.py",
            "csrc/include/hala/shell/workspace_session.h",
            "csrc/shell/workspace/workspace_session.cpp",
            "src/hala/parallel/assets/scheduler_workspace_entry.json",
        ),
        "support_keywords": ("project_engineering_package", "workspace_entry", "project_space"),
        "gap_note": (
            "跨专题 workspace entry 很多，但仓库里还没有一个统一的项目对象目录、"
            "工程包索引和项目空间查询 API。"
        ),
    },
    {
        "lane_id": "data_directory_database",
        "display_name": "统一数据目录与数据库",
        "aliases": (
            "hala://data",
            "unified_database",
            "database",
            "reporting.database",
            "routing.database",
            "统一数据目录与数据库",
        ),
        "source_docs": (
            "src/hala/core/data_directory_database.py",
            "tests/test_data_directory_database.py",
        ),
        "support_keywords": (
            "diagnostic_cache_pack",
            "result_object_pack",
            "reproducibility_credential",
            "data/",
        ),
        "gap_note": (
            "目前只有各专题分散声明的 `hala://data/...` 路由和若干 database 字样，"
            "仓库中还没有一个统一的数据目录/数据库注册表或查询服务。"
        ),
    },
    {
        "lane_id": "visualization_report",
        "display_name": "统一可视化与报告系统",
        "aliases": (
            "hala://report",
            "report_archive",
            "unified_report",
            "unified_visualization",
            "统一可视化与报告系统",
        ),
        "source_docs": (
            "src/hala/visualization/_foundation.py",
            "src/hala/visualization/assets/visualization_2d_foundation_freeze_manifest.json",
            "src/hala/visualization/assets/visualization_2d_workspace_templates.json",
        ),
        "support_keywords": ("report_archive", "result_description", "visualization", "preview"),
        "gap_note": (
            "可视化方向已经有较完整的冻结面，但整机层还没有一个统一报告索引与跨专题查看入口。"
        ),
    },
    {
        "lane_id": "diagnostic_center",
        "display_name": "统一日志与诊断中心",
        "aliases": (
            "diagnostic_center",
            "diagnostic",
            "diagnostics",
            "统一日志与诊断中心",
        ),
        "source_docs": (
            "src/hala/core/results.py",
            "src/hala/core/foundation.py",
            "src/hala/numeric/_diagnostics.py",
        ),
        "support_keywords": ("acceptance_report", "diagnostic_cache_pack", "HALA_", "diagnostic"),
        "gap_note": (
            "诊断记录已经在多专题内冻结，但仍散落在 packet/report/cache 里，"
            "缺少一个统一查询、聚合和回放的诊断中心模块。"
        ),
    },
    {
        "lane_id": "help_template_system",
        "display_name": "统一帮助与模板系统",
        "aliases": (
            "help_template",
            "template",
            "templates",
            "workspace_template",
            "统一帮助与模板系统",
        ),
        "source_docs": (
            "src/hala/visualization/assets/visualization_2d_workspace_templates.json",
            "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json",
            "src/hala/control/assets/classic_control_teaching_template.json",
            "rsrc/hala-numeric/templates/units_help_template_bundle.json",
            "rsrc/hala-numeric/templates/matfunc_help_template_bundle.json",
        ),
        "support_keywords": ("template", "help_template", "public_samples"),
        "gap_note": (
            "模板和帮助资产已经分散存在，但仓库里还没有一个统一帮助/模板目录来按角色、"
            "工作流和交付场景检索它们。"
        ),
    },
    {
        "lane_id": "publish_offline_delivery",
        "display_name": "统一发布与离线分发",
        "aliases": (
            "publish_distribution",
            "distribution",
            "offline",
            "release",
            "installer",
            "packaging",
            "统一发布与离线分发",
        ),
        "source_docs": (
            "csrc/include/hala/shell/delivery_registry.h",
            "csrc/include/hala/shell/offline_distribution_registry.h",
            "csrc/include/hala/shell/release_train_registry.h",
            "csrc/shell/delivery/delivery_registry.cpp",
            "csrc/shell/delivery/offline_distribution_registry.cpp",
            "csrc/shell/delivery/release_train_registry.cpp",
            "csrc/tests/test_shell_delivery_registry.cpp",
            "csrc/tests/test_shell_offline_distribution.cpp",
            "csrc/tests/test_shell_release_train_registry.cpp",
            "ops/scripts/run_phase1_installed_package_smoke.ps1",
            "ops/scripts/run_phase1_windows_loader_probe.ps1",
            "ops/scripts/run_phase1_windows_regression_gate.ps1",
            "docs/phase1/windows_loader_packaging_evidence.md",
            "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json",
            "rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json",
            "rsrc/hala-numeric/distribution/phase1_release_train_bundle.json",
            "rsrc/hala-numeric/distribution/units_offline_delivery_bundle.json",
            "rsrc/hala-numeric/distribution/units_offline_package_index.json",
        ),
        "support_keywords": (
            "distribution",
            "offline",
            "packaging",
            "installed_package",
            "installation_image",
            "component_manifest",
            "driver_check_result",
            "rollback_image",
            "offline_package_index",
            "release_train",
            "release_candidate",
        ),
        "gap_note": (
            "当前已经有原生 delivery registry、units 离线分发清单和若干 Windows 打包脚本，"
            "但还没有一个统一的整机发布目录把 installer、update、权限与离线证据串成正式产品闭环。"
        ),
    },
)

_ACCEPTANCE_GATES = (
    {
        "gate_id": "whole_machine_lane_count_gate",
        "metric_id": "lane_count",
        "comparison": "eq",
        "threshold": 8,
        "summary": "整机正式收口能力必须完整覆盖八条主线能力名称。",
    },
    {
        "gate_id": "whole_machine_lane_coverage_gate",
        "metric_id": "covered_lane_count",
        "comparison": "eq",
        "threshold": 8,
        "summary": "当前已实现专题必须在八条整机主线里都至少留下一个可追踪落点。",
    },
    {
        "gate_id": "desktop_shell_trace_gate",
        "metric_id": "desktop_foundation_count",
        "comparison": "gte",
        "threshold": 1,
        "summary": "统一桌面壳层与工作区至少要有一个专题和原生壳层源码同时可追踪。",
    },
    {
        "gate_id": "scheduler_trace_gate",
        "metric_id": "scheduler_foundation_count",
        "comparison": "gte",
        "threshold": 1,
        "summary": "统一任务调度器必须已经形成正式专题冻结件。",
    },
    {
        "gate_id": "template_and_delivery_trace_gate",
        "metric_id": "template_and_delivery_asset_count",
        "comparison": "gte",
        "threshold": 4,
        "summary": "帮助模板与发布离线分发至少要有可追踪的正式资产与脚本证据。",
    },
)

_STATUS_RANK = {
    "missing": 3,
    "in_progress": 2,
    "route_only": 1,
    "foundation_frozen": 0,
}

_PRIORITY_LANE_ORDER = {
    "publish_offline_delivery": 0,
}


def _iter_strings(value: Any) -> Iterable[str]:
    if value is None:
        return
    if isinstance(value, str):
        yield value
        return
    if isinstance(value, Mapping):
        for key, item in value.items():
            yield str(key)
            yield from _iter_strings(item)
        return
    if isinstance(value, (list, tuple, set)):
        for item in value:
            yield from _iter_strings(item)


def _existing_paths(paths: Iterable[str]) -> Tuple[str, ...]:
    existing = []
    for raw_path in paths:
        if (_PROJECT_ROOT / raw_path).exists():
            existing.append(raw_path)
    return tuple(existing)


def _is_foundation_entry(value: Any) -> bool:
    return (
        isinstance(value, Mapping)
        and "source_docs" in value
        and any(name in value for name in ("packet", "packet_id", "workspace_entry_id"))
    )


def _foundation_entries(snapshot: Mapping[str, Any]) -> Dict[str, Mapping[str, Any]]:
    entries: Dict[str, Mapping[str, Any]] = {}
    for key, value in snapshot.items():
        if key in {"master_application_integration", "native_backends", "diagnostics"}:
            continue
        if _is_foundation_entry(value):
            entries[str(key)] = value
    return entries


def _entry_tokens(entry: Mapping[str, Any]) -> Tuple[str, ...]:
    tokens = []
    for field_name in (
        "integration_targets",
        "whole_machine_routes",
        "route_contracts",
        "asset_paths",
        "workspace_entry",
        "source_docs",
        "public_capabilities",
        "formal_objects",
    ):
        if field_name in entry:
            tokens.extend(_iter_strings(entry[field_name]))
    return tuple(tokens)


def _matches_lane(entry: Mapping[str, Any], lane: Mapping[str, Any]) -> bool:
    tokens = tuple(token.lower() for token in _entry_tokens(entry))
    for alias in lane["aliases"]:
        alias_lower = str(alias).lower()
        if any(alias_lower in token for token in tokens):
            return True
    for keyword in lane["support_keywords"]:
        keyword_lower = str(keyword).lower()
        if any(keyword_lower in token for token in tokens):
            return True
    return False


def _matching_assets(entry: Mapping[str, Any], lane: Mapping[str, Any], *, limit: int = 6) -> Tuple[str, ...]:
    asset_paths = tuple(str(item) for item in entry.get("asset_paths", ()))
    if not asset_paths:
        return ()
    aliases = tuple(str(alias).lower() for alias in lane["aliases"])
    keywords = tuple(str(keyword).lower() for keyword in lane["support_keywords"])
    matched = []
    for asset_path in asset_paths:
        lowered = asset_path.lower()
        if any(alias in lowered for alias in aliases) or any(keyword in lowered for keyword in keywords):
            matched.append(asset_path)
        if len(matched) >= limit:
            break
    return tuple(matched)


def _compare_metric(metric_value: int, comparison: str, threshold: int) -> bool:
    if comparison == "eq":
        return metric_value == threshold
    if comparison == "gte":
        return metric_value >= threshold
    raise ValueError(f"unsupported comparison: {comparison}")


def _lane_risk_key(lane: Mapping[str, Any]) -> Tuple[int, int, int, str]:
    return (
        int(_PRIORITY_LANE_ORDER.get(str(lane["lane_id"]), 1)),
        -int(_STATUS_RANK.get(str(lane["status"]), 0)),
        len(tuple(lane["supporting_assets"])),
        int(lane["integrated_foundation_count"]),
        str(lane["lane_id"]),
    )


def build_master_application_integration_entry(snapshot: Mapping[str, Any]) -> Dict[str, Any]:
    foundations = _foundation_entries(snapshot)
    lanes = []

    for lane in _LANE_DEFINITIONS:
        integrated = sorted(
            foundation_id
            for foundation_id, entry in foundations.items()
            if _matches_lane(entry, lane)
        )
        supporting_assets = []
        for foundation_id in integrated:
            supporting_assets.extend(_matching_assets(foundations[foundation_id], lane))
        unique_assets = []
        for asset_path in supporting_assets:
            if asset_path not in unique_assets:
                unique_assets.append(asset_path)
        source_docs = _existing_paths(
            ("src/hala/core/master_application_integration.py",) + tuple(lane["source_docs"])
        )
        if integrated and len(source_docs) > 1:
            status = "foundation_frozen"
        elif integrated:
            status = "route_only"
        elif len(source_docs) > 1:
            status = "in_progress"
        else:
            status = "missing"
        gap_notes = []
        if not integrated:
            gap_notes.append("当前没有专题显式把资产或路由收敛到这一整机能力。")
        gap_notes.append(str(lane["gap_note"]))
        lanes.append(
            {
                "lane_id": lane["lane_id"],
                "display_name": lane["display_name"],
                "status": status,
                "integrated_foundations": integrated,
                "integrated_foundation_count": len(integrated),
                "source_docs": list(source_docs),
                "supporting_assets": unique_assets[:6],
                "gap_notes": gap_notes,
            }
        )

    lane_index = {lane["lane_id"]: lane for lane in lanes}
    metrics = {
        "lane_count": len(lanes),
        "covered_lane_count": sum(1 for lane in lanes if lane["integrated_foundation_count"] > 0),
        "desktop_foundation_count": lane_index["desktop_shell_workspace"]["integrated_foundation_count"],
        "scheduler_foundation_count": lane_index["task_scheduler"]["integrated_foundation_count"],
        "template_and_delivery_asset_count": (
            len(lane_index["help_template_system"]["supporting_assets"])
            + len(lane_index["publish_offline_delivery"]["supporting_assets"])
        ),
    }

    gate_results = []
    diagnostics = []
    for gate in _ACCEPTANCE_GATES:
        metric_value = int(metrics[gate["metric_id"]])
        passed = _compare_metric(metric_value, gate["comparison"], int(gate["threshold"]))
        gate_results.append(
            {
                "gate_id": gate["gate_id"],
                "metric_id": gate["metric_id"],
                "comparison": gate["comparison"],
                "threshold": int(gate["threshold"]),
                "measured": metric_value,
                "passed": passed,
                "summary": gate["summary"],
            }
        )
        if not passed:
            diagnostics.append(
                {
                    "code": "HALA_MASTER_APPLICATION_GATE_FAILED",
                    "severity": "warning",
                    "message": "master application integration gate failed",
                    "context": {
                        "gate_id": gate["gate_id"],
                        "metric_id": gate["metric_id"],
                        "measured": metric_value,
                        "threshold": int(gate["threshold"]),
                    },
                }
            )

    prioritized_lanes = sorted(lanes, key=_lane_risk_key)
    highest_risk_gaps = [
        {
            "lane_id": lane["lane_id"],
            "display_name": lane["display_name"],
            "status": lane["status"],
            "integrated_foundation_count": lane["integrated_foundation_count"],
            "supporting_asset_count": len(lane["supporting_assets"]),
            "summary": lane["gap_notes"][-1],
        }
        for lane in prioritized_lanes[:5]
    ]
    priority_lane = prioritized_lanes[0]
    priority_target_files = ["src/hala/core/master_application_integration.py"]
    for raw_path in priority_lane["source_docs"]:
        if raw_path not in priority_target_files:
            priority_target_files.append(raw_path)

    return {
        "packet": MASTER_APPLICATION_INTEGRATION_PACKET,
        "stage": MASTER_APPLICATION_INTEGRATION_STAGE,
        "version_tag": MASTER_APPLICATION_INTEGRATION_VERSION_TAG,
        "plan_reference": MASTER_APPLICATION_PLAN_REFERENCE,
        "workflow_bindings": list(_WORKFLOW_BINDINGS),
        "served_roles": list(_SERVED_ROLES),
        "covered_foundations": sorted(foundations),
        "covered_foundation_count": len(foundations),
        "integration_lanes": lanes,
        "acceptance_gates": copy.deepcopy(_ACCEPTANCE_GATES),
        "acceptance_report": {
            "passed": all(item["passed"] for item in gate_results),
            "gate_results": gate_results,
            "metrics": metrics,
            "diagnostics": diagnostics,
        },
        "highest_risk_gaps": highest_risk_gaps,
        "priority_recommendation": {
            "lane_id": priority_lane["lane_id"],
            "display_name": priority_lane["display_name"],
            "status": priority_lane["status"],
            "summary": priority_lane["gap_notes"][-1],
            "target_files": priority_target_files,
            "basis": {
                "integrated_foundation_count": priority_lane["integrated_foundation_count"],
                "supporting_asset_count": len(priority_lane["supporting_assets"]),
            },
        },
        "source_docs": {
            "python_surface": [
                "src/hala/core/data_directory_database.py",
                "src/hala/core/master_application_integration.py",
                "src/hala/core/project_engineering_space.py",
                "src/hala/core/workspace_registry.py",
                "src/hala/core/foundation.py",
                "src/hala/core/__init__.py",
                "src/hala/__init__.py",
            ],
            "native_shell_surface": list(
                _existing_paths(
                    (
                        "csrc/include/hala/shell/active_context.h",
                        "csrc/include/hala/shell/workspace_session.h",
                        "csrc/include/hala/shell/result_dock.h",
                        "csrc/shell/context/active_context.cpp",
                        "csrc/shell/workspace/workspace_session.cpp",
                        "csrc/shell/result_dock/result_dock.cpp",
                    )
                )
            ),
            "scheduler_surface": list(
                _existing_paths(
                    (
                        "src/hala/parallel/scheduler_assets.py",
                        "csrc/accel/task_scheduler.h",
                        "csrc/accel/task_scheduler.c",
                    )
                )
            ),
            "visualization_surface": list(
                _existing_paths(
                    (
                        "src/hala/visualization/_foundation.py",
                        "src/hala/visualization/assets/visualization_2d_workspace_templates.json",
                    )
                )
            ),
            "delivery_surface": list(
                _existing_paths(
                    (
                        "csrc/include/hala/shell/delivery_registry.h",
                        "csrc/include/hala/shell/offline_distribution_registry.h",
                        "csrc/include/hala/shell/release_train_registry.h",
                        "csrc/shell/delivery/delivery_registry.cpp",
                        "csrc/shell/delivery/offline_distribution_registry.cpp",
                        "csrc/shell/delivery/release_train_registry.cpp",
                        "csrc/tests/test_shell_delivery_registry.cpp",
                        "csrc/tests/test_shell_offline_distribution.cpp",
                        "csrc/tests/test_shell_release_train_registry.cpp",
                        "ops/scripts/run_phase1_installed_package_smoke.ps1",
                        "ops/scripts/run_phase1_windows_loader_probe.ps1",
                        "ops/scripts/run_phase1_windows_regression_gate.ps1",
                        "docs/phase1/windows_loader_packaging_evidence.md",
                        "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json",
                        "rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json",
                        "rsrc/hala-numeric/distribution/phase1_release_train_bundle.json",
                        "rsrc/hala-numeric/distribution/units_offline_delivery_bundle.json",
                        "rsrc/hala-numeric/distribution/units_offline_package_index.json",
                    )
                )
            ),
        },
    }


def master_application_integration_manifest() -> Dict[str, Any]:
    from hala.core.foundation import foundation_manifest

    return copy.deepcopy(foundation_manifest()["master_application_integration"])


def master_application_convergence_status() -> Dict[str, Any]:
    manifest = master_application_integration_manifest()
    acceptance_report = manifest["acceptance_report"]
    metrics = acceptance_report["metrics"]
    lanes = tuple(manifest["integration_lanes"])
    status_counts: Dict[str, int] = {}
    for lane in lanes:
        status = str(lane["status"])
        status_counts[status] = status_counts.get(status, 0) + 1

    return {
        "packet": manifest["packet"],
        "stage": manifest["stage"],
        "version_tag": manifest["version_tag"],
        "plan_reference": manifest["plan_reference"],
        "passed": bool(acceptance_report["passed"]),
        "lane_count": int(metrics["lane_count"]),
        "covered_lane_count": int(metrics["covered_lane_count"]),
        "covered_foundation_count": int(manifest["covered_foundation_count"]),
        "status_counts": status_counts,
        "priority_recommendation": copy.deepcopy(manifest["priority_recommendation"]),
        "highest_risk_gaps": copy.deepcopy(manifest["highest_risk_gaps"]),
    }


def master_application_convergence_status_text() -> str:
    status = master_application_convergence_status()
    priority = status["priority_recommendation"]
    risk_lines = [
        f"- {item['lane_id']}: {item['status']} "
        f"foundations={item['integrated_foundation_count']} assets={item['supporting_asset_count']}"
        for item in status["highest_risk_gaps"]
    ]
    target_files = priority.get("target_files", ())
    target_file_lines = [f"- {path}" for path in target_files[:6]]
    status_counts = ", ".join(
        f"{name}={count}" for name, count in sorted(status["status_counts"].items())
    )
    return "\n".join(
        [
            f"Packet: {status['packet']}",
            f"Stage: {status['stage']}",
            f"PlanReference: {status['plan_reference']}",
            f"AcceptancePassed: {'yes' if status['passed'] else 'no'}",
            f"Lanes: {status['covered_lane_count']}/{status['lane_count']} covered",
            f"CoveredFoundations: {status['covered_foundation_count']}",
            f"LaneStatuses: {status_counts}",
            (
                "PriorityLane: "
                f"{priority['lane_id']} ({priority['status']}) - {priority['summary']}"
            ),
            "PriorityTargetFiles:",
            *(target_file_lines if target_file_lines else ["- <none>"]),
            "HighestRiskGaps:",
            *(risk_lines if risk_lines else ["- <none>"]),
        ]
    )


__all__ = [
    "MASTER_APPLICATION_INTEGRATION_PACKET",
    "MASTER_APPLICATION_INTEGRATION_STAGE",
    "MASTER_APPLICATION_INTEGRATION_VERSION_TAG",
    "build_master_application_integration_entry",
    "master_application_convergence_status",
    "master_application_convergence_status_text",
    "master_application_integration_manifest",
]
