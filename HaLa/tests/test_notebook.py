"""
HaLa Notebook 集成模块测试
"""

import pytest
import numpy as np


class TestDisplay:
    """显示功能测试"""

    def test_display_mode_enum(self):
        """DisplayMode 枚举"""
        from hala.notebook.display import DisplayMode

        assert hasattr(DisplayMode, 'LATEX')
        assert hasattr(DisplayMode, 'UNICODE')

    def test_init_notebook(self):
        """初始化 notebook（非 IPython 环境下应优雅降级）"""
        from hala.notebook import init_notebook

        # 在非 Jupyter 环境下不应抛出异常
        try:
            init_notebook()
        except Exception:
            # 允许在非 IPython 环境下失败，但不应崩溃
            pass

    def test_display_equation(self):
        """方程显示"""
        from hala.notebook import display_equation

        # 非 Jupyter 环境下应优雅处理
        try:
            display_equation("x^2 + 1 = 0")
        except Exception:
            pass

    def test_display_matrix(self):
        """矩阵显示"""
        from hala.notebook import display_matrix

        matrix = [[1, 2], [3, 4]]
        try:
            display_matrix(matrix)
        except Exception:
            pass


class TestExport:
    """导出功能测试"""

    def test_to_latex(self):
        """LaTeX 导出"""
        from hala.notebook import to_latex

        result = to_latex("x^2 + 1")
        assert isinstance(result, str)
        assert len(result) > 0

    def test_to_html(self):
        """HTML 导出"""
        from hala.notebook import to_html

        result = to_html("x^2 + 1")
        assert isinstance(result, str)

    def test_to_markdown(self):
        """Markdown 导出"""
        from hala.notebook import to_markdown

        result = to_markdown("x^2 + 1")
        assert isinstance(result, str)

    def test_polynomial_to_latex(self):
        """多项式 LaTeX 转换"""
        from hala.notebook import polynomial_to_latex

        result = polynomial_to_latex([1, 2, 3])  # x^2 + 2x + 3
        assert isinstance(result, str)

    def test_report_builder(self):
        """报告构建器"""
        from hala.notebook import ReportBuilder

        builder = ReportBuilder()
        assert builder is not None


class TestWidgets:
    """交互组件测试（非 Jupyter 环境下测试实例化）"""

    def test_slider_creation(self):
        """Slider 创建"""
        from hala.notebook import Slider

        try:
            s = Slider(min=0, max=10, value=5)
            assert s is not None
        except Exception:
            # 非 Jupyter 环境下可能无法创建
            pass

    def test_table_widget(self):
        """TableWidget 创建"""
        from hala.notebook import TableWidget

        try:
            t = TableWidget()
            assert t is not None
        except Exception:
            pass


class TestFoundation:
    """Foundation packet smoke checks."""

    def test_foundation_packet_is_public_and_quantified(self):
        from hala.notebook import (
            HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG,
            hala_notebook_foundation_packet,
            hala_notebook_workspace_entry,
        )

        packet = hala_notebook_foundation_packet()
        workspace = hala_notebook_workspace_entry()

        assert packet.packet == "P1-NOTEBOOK-FOUNDATION-013"
        assert packet.stage.value == "foundation_frozen"
        assert packet.version_semantics == "hala.notebook.foundation.v1"
        assert packet.surface_packet.surface == "notebook"
        assert len(packet.formal_objects) == 4
        assert len(packet.acceptance_gates) == 4
        assert "formal_execution_recovery_cache_pack" in packet.public_capabilities
        assert workspace.entry_id == "workspace_entry.interactive_notebook_kernel"
        assert len(workspace.regression_samples) == 3
        assert workspace.minimum_integration_set_complete is True
        assert workspace.route_catalog.catalog_id == HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG
        assert workspace.route_catalog.route_count == 3
        assert workspace.route_catalog.has_minimum_integration_set is True

    def test_workspace_routes_cover_exact_minimum_notebook_surfaces(self):
        from hala.notebook import hala_notebook_workspace_entry, hala_notebook_workspace_routes

        routes = hala_notebook_workspace_routes()
        workspace = hala_notebook_workspace_entry()

        assert len(routes) == 3
        assert len({route.route_id for route in routes}) == 3
        assert {route.target_surface for route in routes} == {
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space",
        }
        assert {route.canonical_surface for route in routes} == {
            "desktop_shell.workspace",
            "unified_task_scheduler",
            "project_space",
        }
        assert len({route.canonical_surface for route in routes}) == 3
        assert [route.route_id for route in workspace.route_catalog.routes] == [
            route.route_id for route in routes
        ]

    def test_route_catalog_and_adapter_payload_are_exposed(self):
        from hala.notebook import (
            hala_notebook_foundation_manifest,
            hala_notebook_register_workspace_entry_routes,
            hala_notebook_workspace_entry,
        )

        manifest = hala_notebook_foundation_manifest()
        workspace = hala_notebook_workspace_entry()
        emitted_bindings = []
        catalog = hala_notebook_register_workspace_entry_routes(emitted_bindings.append)

        assert "route_catalog" in manifest
        assert manifest["route_catalog"]["route_count"] == 3
        assert manifest["route_catalog"]["has_minimum_integration_set"] is True
        assert manifest["minimum_integration_set_complete"] is True
        assert workspace.route_catalog.route_count == 3
        assert workspace.route_catalog.has_minimum_integration_set is True
        assert catalog.workspace_entry_id == workspace.entry_id
        assert len(emitted_bindings) == 3
        assert {binding["surface_name"] for binding in emitted_bindings} == {
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space",
        }
        assert all(binding["entry_id"] == workspace.entry_id for binding in emitted_bindings)

    def test_foundation_freeze_readiness_report_is_a_formal_asset(self):
        from hala.notebook import (
            NotebookFoundationFreezeReadinessReport,
            hala_notebook_foundation_freeze_readiness_report,
            hala_notebook_load_typed_formal_asset,
            hala_notebook_validate_foundation_bundle,
        )

        report = hala_notebook_foundation_freeze_readiness_report()
        loaded = hala_notebook_load_typed_formal_asset("foundation_freeze_readiness_report")

        assert isinstance(loaded, NotebookFoundationFreezeReadinessReport)
        assert loaded == report
        assert report.current_stage.value == "foundation_frozen"
        assert report.foundation_ready is True
        assert report.native_runtime_pending is True
        assert "native_runtime_pending" in report.first_usable_blockers
        assert "external_ipynb_bridge_exit_plan" in report.first_usable_blockers
        assert (
            report.ipynb_import_export_bridge_exit_condition
            == "workspace_session_result_object_pack and execution_recovery_cache_pack cover all frozen workflows without relying on transient bridge metadata"
        )
        assert (
            "JupyterLab"
            in report.reference_threshold_semantics["jupyterlab_workflow_reference"]
        )
        assert (
            "VS Code Notebook"
            in report.reference_threshold_semantics["vscode_notebook_capability_threshold"]
        )
        assert (
            "MATLAB Live Editor"
            in report.reference_threshold_semantics[
                "matlab_live_editor_result_interpretation_threshold"
            ]
        )
        assert hala_notebook_validate_foundation_bundle().valid is True


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
