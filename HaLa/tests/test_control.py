"""
HaLa 控制系统模块测试
"""

from pathlib import Path
from unittest import mock

import pytest
import numpy as np


class TestTransferFunction:
    """传递函数测试"""

    def test_create_tf(self):
        """创建传递函数"""
        from hala.control import tf

        G = tf([1], [1, 2, 1])
        assert G is not None
        assert len(G.den) == 3

    def test_tf_poles(self):
        """传递函数极点"""
        from hala.control import tf

        G = tf([1], [1, 3, 2])  # 1/((s+1)(s+2))
        poles = G.poles
        assert len(poles) == 2
        assert np.allclose(sorted(np.real(poles)), [-2, -1])

    def test_tf_zeros(self):
        """传递函数零点"""
        from hala.control import tf

        G = tf([1, 1], [1, 3, 2])  # (s+1)/((s+1)(s+2))
        zeros = G.zeros
        assert len(zeros) == 1
        assert np.isclose(zeros[0], -1)

    def test_tf_arithmetic(self):
        """传递函数运算"""
        from hala.control import tf

        G1 = tf([1], [1, 1])
        G2 = tf([2], [1, 2])

        # 加法
        G_add = G1 + G2
        assert G_add is not None

        # 乘法
        G_mul = G1 * G2
        assert G_mul is not None


class TestStateSpace:
    """状态空间测试"""

    def test_create_ss(self):
        """创建状态空间模型"""
        from hala.control import ss

        A = [[0, 1], [-2, -3]]
        B = [[0], [1]]
        C = [[1, 0]]
        D = [[0]]

        sys = ss(A, B, C, D)
        assert sys.nstates == 2
        assert sys.ninputs == 1
        assert sys.noutputs == 1

    def test_ss_poles(self):
        """状态空间极点"""
        from hala.control import ss

        A = [[0, 1], [-2, -3]]
        B = [[0], [1]]
        C = [[1, 0]]
        D = [[0]]

        sys = ss(A, B, C, D)
        poles = sys.poles
        assert len(poles) == 2


class TestConversion:
    """模型转换测试"""

    def test_tf2ss(self):
        """传递函数转状态空间"""
        from hala.control import tf, tf2ss

        G = tf([1], [1, 2, 1])
        sys = tf2ss(G)
        assert sys.nstates == 2

    def test_ss2tf(self):
        """状态空间转传递函数"""
        from hala.control import ss, ss2tf

        A = [[0, 1], [-1, -2]]
        B = [[0], [1]]
        C = [[1, 0]]
        D = [[0]]

        sys = ss(A, B, C, D)
        G = ss2tf(sys)
        assert G is not None


class TestAnalysis:
    """系统分析测试"""

    def test_is_stable(self):
        """稳定性判断"""
        from hala.control import tf, is_stable

        # 稳定系统
        G_stable = tf([1], [1, 2, 1])
        assert is_stable(G_stable)

        # 不稳定系统
        G_unstable = tf([1], [1, -1])
        assert not is_stable(G_unstable)

    def test_dcgain(self):
        """直流增益"""
        from hala.control import tf, dcgain

        G = tf([2], [1, 1])  # 2/(s+1), DC gain = 2
        assert np.isclose(dcgain(G), 2)

    def test_controllability(self):
        """可控性"""
        from hala.control import ss, is_controllable

        # 可控系统
        A = [[0, 1], [-2, -3]]
        B = [[0], [1]]
        C = [[1, 0]]
        D = [[0]]
        sys = ss(A, B, C, D)
        assert is_controllable(sys)


class TestTimeResponse:
    """时域响应测试"""

    def test_step_response(self):
        """阶跃响应"""
        from hala.control import tf, step_response

        G = tf([1], [1, 1])
        resp = step_response(G)

        assert len(resp.time) > 0
        assert len(resp.output) > 0
        # 稳态值应接近 1
        assert np.isclose(resp.output[-1], 1, atol=0.1)

    def test_impulse_response(self):
        """脉冲响应"""
        from hala.control import tf, impulse_response

        G = tf([1], [1, 1])
        resp = impulse_response(G)

        assert len(resp.time) > 0
        assert len(resp.output) > 0


class TestFreqResponse:
    """频域响应测试"""

    def test_bode(self):
        """Bode 图数据"""
        from hala.control import tf, bode

        G = tf([1], [1, 1])
        mag, phase, freq = bode(G)

        assert len(mag) > 0
        assert len(phase) > 0
        assert len(freq) > 0

    def test_margin(self):
        """稳定裕度"""
        from hala.control import tf, stability_margins

        G = tf([1], [1, 2, 1])
        m = stability_margins(G)

        assert m.gm is not None
        assert m.pm is not None


class TestRootLocus:
    """根轨迹测试"""

    def test_root_locus(self):
        """根轨迹计算"""
        from hala.control import tf, root_locus

        G = tf([1], [1, 3, 2, 0])
        roots, gains = root_locus(G, plot=False)

        assert roots.shape[1] == len(gains)


class TestDesign:
    """控制器设计测试"""

    def test_place(self):
        """极点配置"""
        from hala.control import place

        A = [[0, 1], [0, 0]]
        B = [[0], [1]]
        K = place(A, B, [-1, -2])

        # 验证闭环极点
        A_cl = np.array(A) - np.array(B) @ K.reshape(1, -1)
        poles = np.linalg.eigvals(A_cl)
        assert np.allclose(sorted(np.real(poles)), [-2, -1])

    def test_lqr(self):
        """LQR 设计"""
        from hala.control import lqr

        A = [[0, 1], [0, 0]]
        B = [[0], [1]]
        Q = [[1, 0], [0, 1]]
        R = [[1]]

        K, S, E = lqr(A, B, Q, R)
        assert K is not None
        assert S is not None

    def test_pid(self):
        """PID 控制器"""
        from hala.control import pid

        C = pid(1, 0.5, 0.1)
        assert C is not None


class TestConnect:
    """系统连接测试"""

    def test_series(self):
        """串联"""
        from hala.control import tf, series

        G1 = tf([1], [1, 1])
        G2 = tf([2], [1, 2])
        G = series(G1, G2)

        # 串联后的直流增益应为 1*2 = 2
        from hala.control import dcgain
        assert np.isclose(dcgain(G), 2)

    def test_parallel(self):
        """并联"""
        from hala.control import tf, parallel

        G1 = tf([1], [1, 1])
        G2 = tf([1], [1, 2])
        G = parallel(G1, G2)

        # 并联后的直流增益应为 1+0.5 = 1.5
        from hala.control import dcgain
        assert np.isclose(dcgain(G), 1.5)

    def test_feedback(self):
        """反馈"""
        from hala.control import tf, feedback, dcgain

        G = tf([10], [1, 1])  # 开环增益 10
        T = feedback(G)       # 单位负反馈

        # 闭环直流增益 = 10/(1+10) ≈ 0.909
        assert np.isclose(dcgain(T), 10/11, atol=0.01)


class TestClassicControlFoundation:
    """缁忓吀鎺у埗 foundation freeze 娴嬭瘯"""

    def test_topic01_foundation_freeze_delivery_contract_public_api_regression(self):
        import hala.control as control

        checklist = control.classic_control_delivery_checklist()
        checklist_by_category = {item.category.value: item for item in checklist}
        expected_categories = {
            "function",
            "performance",
            "diagnostics",
            "documentation",
            "templates",
            "public_samples",
            "integration",
        }

        assert len(checklist) == len(expected_categories)
        assert set(checklist_by_category) == expected_categories
        assert all(item.ready is True for item in checklist)
        assert set(checklist_by_category["function"].asset_paths) == {
            "control_identification_result_object_package",
            "tuning_closed_loop_cache_package",
            "bench_regression_sample_package",
        }
        assert set(checklist_by_category["performance"].asset_paths) == {
            "rsrc/hala-control/assets/classic_control_performance_profile.json",
        }
        assert set(checklist_by_category["diagnostics"].asset_paths) == {
            "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
            "rsrc/hala-control/assets/classic_control_default_acceptance.json",
        }
        assert set(checklist_by_category["documentation"].asset_paths) == {
            "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
        }
        assert set(checklist_by_category["templates"].asset_paths) == {
            "rsrc/hala-control/assets/classic_control_teaching_template.json",
            "rsrc/hala-control/assets/classic_control_frequency_research_template.json",
        }
        assert set(checklist_by_category["public_samples"].asset_paths) == {
            "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
            "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
        }
        assert set(checklist_by_category["integration"].asset_paths) == {
            "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
        }

        templates = control.classic_control_template_assets()
        assert {item.template_id for item in templates} == {
            "classic_control_teaching_template",
            "classic_control_frequency_research_template",
        }

        public_samples = control.classic_control_public_sample_packages()
        public_samples_by_id = {item.sample_id: item for item in public_samples}
        assert set(public_samples_by_id) == {
            "classic_control_teaching_case_v1",
            "classic_control_frequency_research_case_v1",
        }
        for sample in public_samples_by_id.values():
            assert {
                "HALA_CONTROL_PUBLIC_SAMPLE_ACCEPTANCE",
                "HALA_CONTROL_DIAGNOSTIC_CONTRACT_VALIDATED",
            }.issubset({diagnostic.code for diagnostic in sample.diagnostics})

        frozen_teaching_sample = control.classic_control_load_frozen_sample_package(
            "classic_control_teaching_case_v1"
        )
        frozen_research_sample = control.classic_control_load_frozen_sample_package(
            "classic_control_frequency_research_case_v1"
        )

        assert frozen_teaching_sample.package_kind == "bench_regression_sample_package"
        assert frozen_teaching_sample.package_name == "teaching_second_order_servo"
        assert frozen_research_sample.package_kind == "bench_regression_sample_package"
        assert (
            frozen_research_sample.package_name
            == "research_nonminimum_phase_frequency_case"
        )

    def test_frozen_asset_public_api_regression(self):
        from hala.control import (
            classic_control_foundation_asset_names,
            classic_control_frozen_asset_descriptor_find,
            classic_control_frozen_asset_descriptors,
            classic_control_frozen_asset_text,
        )

        asset_names = classic_control_foundation_asset_names()
        descriptors = classic_control_frozen_asset_descriptors()

        assert set(asset_names) == {item.asset_id for item in descriptors}
        assert {"foundation_packet", "workspace_entry"}.issubset(set(asset_names))

        descriptor_by_id = classic_control_frozen_asset_descriptor_find("foundation_packet")
        descriptor_by_path = classic_control_frozen_asset_descriptor_find(
            "rsrc/hala-control/assets/classic_control_foundation_freeze.json"
        )
        descriptor_by_filename = classic_control_frozen_asset_descriptor_find(
            "classic_control_foundation_freeze.json"
        )

        assert descriptor_by_id is not None
        assert descriptor_by_id == descriptor_by_path == descriptor_by_filename

        asset_text = classic_control_frozen_asset_text("foundation_packet")
        filename_text = classic_control_frozen_asset_text(
            "classic_control_foundation_freeze.json"
        )

        assert "P15-CLASSIC-CONTROL-FOUNDATION-001" in asset_text
        assert asset_text == filename_text

        assert classic_control_frozen_asset_descriptor_find("unknown_frozen_asset") is None
        with pytest.raises(KeyError):
            classic_control_frozen_asset_text("unknown_frozen_asset")

    def test_foundation_manifest_and_source_docs_public_api_regression(self):
        from hala.control import (
            classic_control_foundation_manifest,
            classic_control_foundation_source_docs,
            hala_control_classic_foundation_manifest,
            hala_control_classic_foundation_source_docs,
        )

        manifest = classic_control_foundation_manifest()
        alias_manifest = hala_control_classic_foundation_manifest()
        source_docs = classic_control_foundation_source_docs()
        alias_source_docs = hala_control_classic_foundation_source_docs()

        assert classic_control_foundation_manifest is hala_control_classic_foundation_manifest
        assert (
            classic_control_foundation_source_docs
            is hala_control_classic_foundation_source_docs
        )
        assert source_docs == alias_source_docs
        assert manifest["source_docs"] == alias_manifest["source_docs"]
        assert manifest["asset_paths"] == alias_manifest["asset_paths"]
        assert manifest["workspace_entry_routes"] == alias_manifest["workspace_entry_routes"]
        assert manifest["integration_targets"] == alias_manifest["integration_targets"]
        assert manifest["reference_profiles"] == alias_manifest["reference_profiles"]
        assert manifest["external_bridges"] == alias_manifest["external_bridges"]
        assert manifest["promotion_rules"] == alias_manifest["promotion_rules"]
        assert (
            manifest["shared_foundation_reuse_points"]
            == alias_manifest["shared_foundation_reuse_points"]
        )

        assert manifest["foundation_ready"] is True
        assert manifest["workspace_entry_id"] == "workspace_entry.classic_control_foundation"

        expected_source_doc_groups = {
            "python_surface",
            "native_surface",
            "rust_surface",
            "asset_surface",
            "validation_surface",
        }
        assert set(source_docs) == expected_source_doc_groups
        assert set(manifest["source_docs"]) == expected_source_doc_groups
        assert manifest["source_docs"] == {key: list(paths) for key, paths in source_docs.items()}
        assert alias_manifest["source_docs"] == {
            key: list(paths) for key, paths in alias_source_docs.items()
        }

        assert "src/hala/control/foundation.py" in source_docs["python_surface"]
        assert "src/hala/control/__init__.py" in source_docs["python_surface"]
        assert "csrc/legacy/control/hala_control_classic_freeze.h" in source_docs["native_surface"]
        assert "csrc/legacy/control/hala_control_classic_freeze.c" in source_docs["native_surface"]
        assert "rsrc/hala-control/src/lib.rs" in source_docs["rust_surface"]
        assert "tests/test_control.py" in source_docs["validation_surface"]

        route_ids = [route["route_id"] for route in manifest["workspace_entry_routes"]]
        route_targets = [route["target"] for route in manifest["workspace_entry_routes"]]
        assert route_ids == [
            "control.classic.desktop_workspace_entry",
            "control.classic.task_scheduler_entry",
            "control.classic.project_space_entry",
        ]
        assert route_targets == [
            "desktop_workspace",
            "task_scheduler",
            "project_space",
        ]
        assert manifest["integration_targets"] == [
            "desktop_workspace",
            "task_scheduler",
            "project_space",
        ]

        assert manifest["reference_profiles"] == [
            "matlab_control_system_toolbox_workflow_reference",
            "simulink_control_design_threshold_reference",
            "scilab_xcos_result_interpretation_reference",
        ]
        assert [bridge["bridge_id"] for bridge in manifest["external_bridges"]] == [
            "matlab_workflow_reference_bridge",
            "simulink_threshold_reference_bridge",
            "legacy_mat_csv_format_bridge",
        ]
        assert [
            rule["capability_id"]
            for rule in manifest["promotion_rules"]
            if rule["target_stage"] == "first_usable_capability"
        ] == [
            "control_identification_result_object_package",
            "tuning_closed_loop_cache_package",
        ]
        assert [point["reuse_id"] for point in manifest["shared_foundation_reuse_points"]] == [
            "shared_runtime_error_model",
            "shared_runtime_diagnostic_labels",
            "shared_memory_object_pool",
            "shared_array_tensor_sparse_container",
            "shared_numeric_special_core",
        ]

    def test_frozen_asset_paths_public_api_regression(self):
        from hala.control import (
            classic_control_asset_paths,
            classic_control_foundation_manifest,
            hala_control_classic_asset_paths,
        )

        expected_asset_paths = (
            "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
            "rsrc/hala-control/assets/classic_control_default_acceptance.json",
            "rsrc/hala-control/assets/classic_control_teaching_template.json",
            "rsrc/hala-control/assets/classic_control_frequency_research_template.json",
            "rsrc/hala-control/assets/classic_control_performance_profile.json",
            "rsrc/hala-control/assets/classic_control_diagnostic_contract.json",
            "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
            "rsrc/hala-control/assets/classic_control_teaching_case_package.json",
            "rsrc/hala-control/assets/classic_control_frequency_research_case_package.json",
            "rsrc/hala-control/assets/classic_control_result_object_case_package.json",
            "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json",
        )
        key_asset_paths = {
            "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
            "rsrc/hala-control/assets/classic_control_default_acceptance.json",
            "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json",
        }

        public_asset_paths = classic_control_asset_paths()
        alias_asset_paths = hala_control_classic_asset_paths()
        manifest_asset_paths = classic_control_foundation_manifest()["asset_paths"]

        assert len(expected_asset_paths) == 11
        assert key_asset_paths.issubset(set(expected_asset_paths))
        assert public_asset_paths == expected_asset_paths
        assert alias_asset_paths == expected_asset_paths
        assert public_asset_paths == alias_asset_paths
        assert manifest_asset_paths == list(expected_asset_paths)

    def test_foundation_packet_and_workspace_entry(self):
        from hala.control import (
            classic_control_diagnostic_contract,
            classic_control_foundation_packet,
            classic_control_foundation_workspace_entry,
        )

        packet = classic_control_foundation_packet()
        workspace = classic_control_foundation_workspace_entry()
        diagnostic_contract = classic_control_diagnostic_contract()

        assert packet.packet == "P15-CLASSIC-CONTROL-FOUNDATION-001"
        assert packet.stage.value == "foundation_freeze"
        assert packet.version_semantics == "classic_control.foundation.v1"
        assert packet.acceptance_evaluation.passed is True
        assert len(packet.acceptance_gates) == 3
        assert len(packet.route_contracts) == 3
        assert workspace.entry_id == "workspace_entry.classic_control_foundation"
        assert workspace.acceptance_evaluation.passed is True
        assert packet.workspace_entry_id == workspace.entry_id
        assert len(diagnostic_contract.acceptance_notes) >= 3

    def test_first_usable_readiness_public_api_regression(self):
        import hala.control as control

        report = control.classic_control_first_usable_readiness_report()
        formatted = control.classic_control_first_usable_readiness_report_format(report)

        assert control.classic_control_foundation_freeze_ready() is True
        assert report.packet_id == "P15-CLASSIC-CONTROL-FOUNDATION-001"
        assert report.current_stage.value == "foundation_freeze"
        assert report.target_stage.value == "first_usable_capability"
        assert report.foundation_ready is True
        assert report.acceptance_all_passed is True
        assert report.status == "blocked"
        assert report.blocking_reasons == ("blocking_bridges",)
        assert report.pending_promotion_capability_ids == (
            "control_identification_result_object_package",
            "tuning_closed_loop_cache_package",
        )
        assert report.blocking_bridge_ids == (
            "matlab_workflow_reference_bridge",
            "legacy_mat_csv_format_bridge",
        )
        assert "FoundationReady: yes" in formatted
        assert "Status: blocked" in formatted
        assert "BlockingReason[0]: blocking_bridges" in formatted

    def test_foundation_packet_uses_packaged_assets_when_external_rsrc_is_missing(self):
        import hala.control.foundation as control_foundation

        missing_root = Path(__file__).resolve().parent / "_missing_control_rsrc_root"
        control_foundation._foundation_asset.cache_clear()
        control_foundation._diagnostic_contract_asset.cache_clear()
        try:
            with mock.patch.object(control_foundation, "_project_root", return_value=missing_root):
                packet = control_foundation.classic_control_foundation_packet()
        finally:
            control_foundation._foundation_asset.cache_clear()
            control_foundation._diagnostic_contract_asset.cache_clear()

        assert packet.acceptance_evaluation.passed is True
        assert len(packet.public_sample_packages) >= 1


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
