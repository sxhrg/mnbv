"""Direction 01 publish/offline-delivery contracts for HaLa."""

from __future__ import annotations

import copy
import json
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Dict, Tuple


PUBLISH_OFFLINE_DELIVERY_PACKET = "P1-PUBLISH-OFFLINE-DELIVERY-001"
PUBLISH_OFFLINE_DELIVERY_STAGE = "first_usable_capability"
PUBLISH_OFFLINE_DELIVERY_VERSION_TAG = "hala.publish.offline_delivery.v1"
PUBLISH_OFFLINE_DELIVERY_PLAN_REFERENCE = "HaLa-PLAN-01"

_PROJECT_ROOT = Path(__file__).resolve().parents[3]
_FORMAL_OBJECTS = (
    "installation_image",
    "component_manifest",
    "driver_check_result",
    "incremental_patch",
    "rollback_image",
    "offline_package_index",
)
_DELIVERY_CHANNELS = (
    "desktop",
    "enterprise_intranet",
    "teaching",
    "industry_delivery",
)
_WHOLE_MACHINE_ROUTES = {
    "delivery.offline_distribution": "hala://delivery/offline",
    "diagnostic_center": "hala://diagnostics/delivery/offline",
    "help.template_system": "hala://help/delivery/offline",
    "visualization.report_system": "hala://report/delivery/offline",
}
_ARTIFACT_CHANNELS = {
    "installation_image": "desktop",
    "component_manifest": "teaching",
    "driver_check_result": "desktop",
    "incremental_patch": "enterprise_intranet",
    "rollback_image": "enterprise_intranet",
    "offline_package_index": "desktop",
}
_ARTIFACT_STATES = {
    "installation_image": "scripted",
    "component_manifest": "available",
    "driver_check_result": "scripted",
    "incremental_patch": "available",
    "rollback_image": "available",
    "offline_package_index": "available",
}
_ARTIFACT_SUMMARIES = {
    "installation_image": (
        "scripted installed-package smoke that validates the current wheel-based Windows "
        "release image"
    ),
    "component_manifest": (
        "frozen component manifest that currently seeds the offline release payload"
    ),
    "driver_check_result": (
        "scripted loader/driver probe that captures the current Windows-first native "
        "loading facts"
    ),
    "incremental_patch": (
        "formal incremental patch entry recorded in the unified offline package index and "
        "bound to the current packaging evidence"
    ),
    "rollback_image": (
        "formal rollback image entry recorded in the unified offline package index and "
        "bound to the current packaging evidence"
    ),
    "offline_package_index": (
        "frozen offline package index that binds the current formal objects, help "
        "templates, and public samples together"
    ),
}


@dataclass(frozen=True)
class DeliveryArtifactRecord:
    artifact_id: str
    object_id: str
    state: str
    channel: str
    logical_asset: str
    source_path: str
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return {
            "artifact_id": self.artifact_id,
            "object_id": self.object_id,
            "state": self.state,
            "channel": self.channel,
            "logical_asset": self.logical_asset,
            "source_path": self.source_path,
            "exists_on_disk": (_PROJECT_ROOT / self.source_path).exists(),
            "summary": self.summary,
        }


def _json_document(relative_path: str) -> Dict[str, Any]:
    return json.loads((_PROJECT_ROOT / relative_path).read_text(encoding="utf-8"))


def _delivery_artifacts() -> Tuple[DeliveryArtifactRecord, ...]:
    artifacts = []
    for item in units_offline_package_index_document().get("artifacts", ()):
        object_id = str(item.get("kind", ""))
        if object_id not in _FORMAL_OBJECTS:
            continue
        artifacts.append(
            DeliveryArtifactRecord(
                artifact_id=str(item["artifact_id"]),
                object_id=object_id,
                state=_ARTIFACT_STATES[object_id],
                channel=_ARTIFACT_CHANNELS[object_id],
                logical_asset=str(item["logical_asset"]),
                source_path=str(item["source_path"]),
                summary=_ARTIFACT_SUMMARIES[object_id],
            )
        )
    return tuple(artifacts)


def _artifact_documents() -> Tuple[Dict[str, Any], ...]:
    return tuple(item.to_dict() for item in _delivery_artifacts())


def _artifact_state_counts() -> Dict[str, int]:
    counts = {"available": 0, "scripted": 0, "planned": 0}
    for item in _delivery_artifacts():
        counts[item.state] = counts.get(item.state, 0) + 1
    return counts


def build_publish_offline_delivery_entry() -> Dict[str, Any]:
    artifacts = _artifact_documents()
    state_counts = _artifact_state_counts()
    active_objects = {
        item["object_id"] for item in artifacts if item["state"] in {"available", "scripted"}
    }
    minimum_objects = {
        "installation_image",
        "component_manifest",
        "driver_check_result",
        "offline_package_index",
    }
    return {
        "packet": PUBLISH_OFFLINE_DELIVERY_PACKET,
        "stage": PUBLISH_OFFLINE_DELIVERY_STAGE,
        "version_tag": PUBLISH_OFFLINE_DELIVERY_VERSION_TAG,
        "plan_reference": PUBLISH_OFFLINE_DELIVERY_PLAN_REFERENCE,
        "formal_objects": list(_FORMAL_OBJECTS),
        "delivery_channels": list(_DELIVERY_CHANNELS),
        "whole_machine_routes": dict(_WHOLE_MACHINE_ROUTES),
        "integration_targets": [
            "visualization.report_system",
            "diagnostic_center",
            "help.template_system",
            "delivery.offline_distribution",
        ],
        "asset_paths": sorted(
            {
                "src/hala/core/publish_offline_delivery.py",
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
                "docs/phase1/windows_loader_packaging_evidence.md",
                "rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json",
                "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json",
                "rsrc/hala-numeric/distribution/units_offline_delivery_bundle.json",
                "rsrc/hala-numeric/distribution/units_offline_package_index.json",
                "rsrc/hala-numeric/distribution/phase1_release_train_bundle.json",
            }
        ),
        "artifacts": list(artifacts),
        "state_counts": state_counts,
        "acceptance_report": {
            "passed": minimum_objects <= active_objects,
            "has_minimum_desktop_delivery_set": minimum_objects <= active_objects,
            "has_full_release_set": set(_FORMAL_OBJECTS) <= active_objects,
            "active_object_count": len(active_objects),
            "missing_objects": sorted(set(_FORMAL_OBJECTS) - active_objects),
        },
        "source_docs": {
            "python_surface": [
                "src/hala/core/publish_offline_delivery.py",
                "src/hala/core/foundation.py",
                "src/hala/core/__init__.py",
                "src/hala/__init__.py",
            ],
            "native_surface": [
                "csrc/include/hala/shell/delivery_registry.h",
                "csrc/shell/delivery/delivery_registry.cpp",
                "csrc/include/hala/shell/offline_distribution_registry.h",
                "csrc/shell/delivery/offline_distribution_registry.cpp",
                "csrc/include/hala/shell/release_train_registry.h",
                "csrc/shell/delivery/release_train_registry.cpp",
            ],
            "asset_surface": [
                "ops/scripts/run_phase1_installed_package_smoke.ps1",
                "ops/scripts/run_phase1_windows_loader_probe.ps1",
                "docs/phase1/windows_loader_packaging_evidence.md",
                "rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json",
                "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json",
                "rsrc/hala-numeric/distribution/units_offline_delivery_bundle.json",
                "rsrc/hala-numeric/distribution/units_offline_package_index.json",
                "rsrc/hala-numeric/distribution/phase1_release_train_bundle.json",
            ],
            "validation_surface": [
                "tests/test_publish_offline_delivery.py",
                "csrc/tests/test_shell_delivery_registry.cpp",
                "csrc/tests/test_shell_offline_distribution.cpp",
                "csrc/tests/test_shell_release_train_registry.cpp",
                "tests/test_master_application_integration.py",
            ],
        },
    }


def publish_offline_delivery_manifest() -> Dict[str, Any]:
    from hala.core.foundation import foundation_manifest

    return copy.deepcopy(foundation_manifest()["publish_offline_delivery"])


def units_distribution_manifest_document() -> Dict[str, Any]:
    return _json_document("rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json")


def units_offline_delivery_bundle_document() -> Dict[str, Any]:
    return _json_document("rsrc/hala-numeric/distribution/units_offline_delivery_bundle.json")


def units_offline_package_index_document() -> Dict[str, Any]:
    return _json_document("rsrc/hala-numeric/distribution/units_offline_package_index.json")


def phase1_delivery_guard_bundle_document() -> Dict[str, Any]:
    return _json_document("rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json")


def phase1_release_train_bundle_document() -> Dict[str, Any]:
    return _json_document("rsrc/hala-numeric/distribution/phase1_release_train_bundle.json")


__all__ = [
    "PUBLISH_OFFLINE_DELIVERY_PACKET",
    "PUBLISH_OFFLINE_DELIVERY_PLAN_REFERENCE",
    "PUBLISH_OFFLINE_DELIVERY_STAGE",
    "PUBLISH_OFFLINE_DELIVERY_VERSION_TAG",
    "DeliveryArtifactRecord",
    "build_publish_offline_delivery_entry",
    "publish_offline_delivery_manifest",
    "units_distribution_manifest_document",
    "units_offline_delivery_bundle_document",
    "units_offline_package_index_document",
    "phase1_delivery_guard_bundle_document",
    "phase1_release_train_bundle_document",
]
