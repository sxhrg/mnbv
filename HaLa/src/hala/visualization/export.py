"""
HaLa 可视化 - 导出工具

提供图形导出、样式设置、颜色映射等工具函数。
"""

import io
from pathlib import Path
import numpy as np
from typing import TYPE_CHECKING, Optional, Dict, List, Tuple, Union


if TYPE_CHECKING:
    from hala.visualization._foundation import (
        Visualization2DAcceptanceReport,
        Visualization2DFoundationAssetValidationSummary,
        Visualization2DFrozenAssetAlignmentReport,
        Visualization2DResultObjectPackage,
        Visualization2DSceneCachePackage,
        Visualization2DViewAssetLoadPlan,
        Visualization2DWorkspaceArchiveAssetGroup,
        Visualization2DWorkspaceArchiveManifest,
        Visualization2DWorkspaceSurfaceRecord,
    )


def _get_plt():
    import matplotlib.pyplot as plt
    return plt


# ============ 图形导出 ============

def save_figure(fig=None, filename: str = 'figure.png', dpi: int = 150,
                bbox_inches: str = 'tight', **kwargs):
    """
    保存图形

    参数
    ----
    fig : Figure, optional — matplotlib Figure 对象
    filename : str — 文件名（支持 png, pdf, svg, eps）
    dpi : int — 分辨率
    bbox_inches : str — 边界裁剪方式
    """
    plt = _get_plt()
    if fig is None:
        fig = plt.gcf()
    fig.savefig(filename, dpi=dpi, bbox_inches=bbox_inches, **kwargs)


def to_svg(fig=None) -> str:
    """导出为 SVG 字符串"""
    plt = _get_plt()
    if fig is None:
        fig = plt.gcf()
    buf = io.StringIO()
    fig.savefig(buf, format='svg', bbox_inches='tight')
    return buf.getvalue()


def to_png_bytes(fig=None, dpi: int = 150) -> bytes:
    """导出为 PNG 字节"""
    plt = _get_plt()
    if fig is None:
        fig = plt.gcf()
    buf = io.BytesIO()
    fig.savefig(buf, format='png', dpi=dpi, bbox_inches='tight')
    return buf.getvalue()


def to_html(fig=None, filename: Optional[str] = None) -> str:
    """
    导出为 HTML（嵌入 base64 图片）

    参数
    ----
    fig : Figure, optional
    filename : str, optional — 保存文件名

    返回
    ----
    html : str — HTML 字符串
    """
    import base64
    png_bytes = to_png_bytes(fig)
    b64 = base64.b64encode(png_bytes).decode('utf-8')
    html = f'''<!DOCTYPE html>
<html>
<head><title>HaLa Figure</title></head>
<body>
<img src="data:image/png;base64,{b64}" />
</body>
</html>'''

    if filename:
        with open(filename, 'w', encoding='utf-8') as f:
            f.write(html)

    return html


def figure_to_array(fig=None, dpi: int = 100) -> np.ndarray:
    """
    将 matplotlib Figure 转换为 numpy 数组

    返回
    ----
    image : ndarray (H, W, 4) — RGBA 图像
    """
    plt = _get_plt()
    if fig is None:
        fig = plt.gcf()
    fig.canvas.draw()
    buf = fig.canvas.buffer_rgba()
    image = np.asarray(buf)
    return image


def multi_page_pdf(figures, filename: str):
    """
    多页 PDF 导出

    参数
    ----
    figures : list of Figure — 图形列表
    filename : str — PDF 文件名
    """
    from matplotlib.backends.backend_pdf import PdfPages
    with PdfPages(filename) as pdf:
        for fig in figures:
            pdf.savefig(fig, bbox_inches='tight')


def _resolve_visualization_2d_package(
    package: Union[str, "Visualization2DResultObjectPackage"],
) -> "Visualization2DResultObjectPackage":
    if isinstance(package, str):
        from hala.visualization._foundation import hala_visualization_2d_acceptance_sample_package

        return hala_visualization_2d_acceptance_sample_package(package)
    return package


def _resolve_visualization_2d_archive_inputs(
    package: Union[str, "Visualization2DResultObjectPackage"],
    scene_cache_package: Optional["Visualization2DSceneCachePackage"],
    acceptance_report: Optional["Visualization2DAcceptanceReport"],
) -> Tuple[
    "Visualization2DResultObjectPackage",
    Optional["Visualization2DSceneCachePackage"],
    Optional["Visualization2DAcceptanceReport"],
]:
    if not isinstance(package, str):
        return package, scene_cache_package, acceptance_report

    from hala.visualization._foundation import (
        hala_visualization_2d_acceptance_sample,
        hala_visualization_2d_acceptance_sample_package,
        hala_visualization_2d_acceptance_sample_report,
        hala_visualization_2d_scene_cache_package,
    )

    sample = hala_visualization_2d_acceptance_sample(package)
    resolved_package = hala_visualization_2d_acceptance_sample_package(package)
    resolved_scene_cache_package = scene_cache_package
    resolved_acceptance_report = acceptance_report

    if resolved_scene_cache_package is None:
        resolved_scene_cache_package = hala_visualization_2d_scene_cache_package(
            f"{resolved_package.package_id}_scene_cache",
            resolved_package,
            render_strategy_id=sample.render_strategy_id,
        )
    if resolved_acceptance_report is None:
        resolved_acceptance_report = hala_visualization_2d_acceptance_sample_report(
            package,
        )

    return (
        resolved_package,
        resolved_scene_cache_package,
        resolved_acceptance_report,
    )


def save_preview_svg(
    package: Union[str, "Visualization2DResultObjectPackage"],
    filename: Optional[Union[str, Path]] = None,
    *,
    width: int = 1080,
    height: int = 720,
) -> str:
    """Render a native HaLa 2D preview SVG from a result package or sample id."""
    from hala.visualization._foundation import hala_visualization_2d_preview_svg

    resolved_package = _resolve_visualization_2d_package(package)
    svg_payload = hala_visualization_2d_preview_svg(
        resolved_package,
        width=width,
        height=height,
    )
    if filename is not None:
        target = Path(filename)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(svg_payload, encoding='utf-8')
    return svg_payload


def archive_visualization_package(
    root: Union[str, Path],
    package: Union[str, "Visualization2DResultObjectPackage"],
    *,
    scene_cache_package: Optional["Visualization2DSceneCachePackage"] = None,
    acceptance_report: Optional["Visualization2DAcceptanceReport"] = None,
    preview_svg: Optional[str] = None,
    width: int = 1080,
    height: int = 720,
) -> Dict[str, str]:
    """
    Archive a native HaLa 2D result package under ``root``.

    Passing a sample id resolves that sample's result package and, unless
    explicitly provided, its frozen scene cache and acceptance report. Use
    ``archive_visualization_sample`` when the full sample bundle is required.
    """
    from hala.visualization._foundation import hala_visualization_2d_archive_result_object_package

    (
        resolved_package,
        resolved_scene_cache_package,
        resolved_acceptance_report,
    ) = _resolve_visualization_2d_archive_inputs(
        package,
        scene_cache_package,
        acceptance_report,
    )
    svg_payload = preview_svg
    if svg_payload is None:
        svg_payload = save_preview_svg(
            resolved_package,
            width=width,
            height=height,
        )
    return hala_visualization_2d_archive_result_object_package(
        root,
        resolved_package,
        scene_cache_package=resolved_scene_cache_package,
        acceptance_report=resolved_acceptance_report,
        preview_svg=svg_payload,
    )


def archive_visualization_sample(
    root: Union[str, Path],
    sample_id: str,
) -> Dict[str, str]:
    """Archive the full native bundle for one acceptance sample."""
    from hala.visualization._foundation import hala_visualization_2d_archive_acceptance_sample

    return hala_visualization_2d_archive_acceptance_sample(root, sample_id)


def archive_visualization_samples(
    root: Union[str, Path],
    *,
    public_only: bool = False,
) -> Dict[str, Dict[str, str]]:
    """Archive all acceptance samples, optionally restricting to public examples."""
    from hala.visualization._foundation import hala_visualization_2d_archive_acceptance_samples

    return hala_visualization_2d_archive_acceptance_samples(root, public_only=public_only)


def archive_visualization_workspace(
    root: Union[str, Path],
    *,
    public_only: bool = False,
) -> Dict[str, str]:
    """Archive the first-usable visualization workspace bundle under ``root``."""
    from hala.visualization._foundation import hala_visualization_2d_archive_workspace

    return hala_visualization_2d_archive_workspace(root, public_only=public_only)


def archive_visualization_foundation(
    root: Union[str, Path],
) -> Dict[str, str]:
    """Archive the frozen visualization foundation bundle under ``root``."""
    from hala.visualization._foundation import hala_visualization_2d_archive_foundation

    return hala_visualization_2d_archive_foundation(root)


def foundation_asset_validation_summary() -> "Visualization2DFoundationAssetValidationSummary":
    """Return the typed frozen foundation asset validation summary."""
    from hala.visualization._foundation import (
        hala_visualization_2d_foundation_asset_validation_summary_contract,
    )

    return hala_visualization_2d_foundation_asset_validation_summary_contract()


def frozen_asset_alignment_report() -> "Visualization2DFrozenAssetAlignmentReport":
    """Return the typed frozen asset alignment report."""
    from hala.visualization._foundation import hala_visualization_2d_frozen_asset_alignment_report_contract

    return hala_visualization_2d_frozen_asset_alignment_report_contract()


def workspace_surface_records(
    *,
    public_only: bool = False,
) -> Dict[str, "Visualization2DWorkspaceSurfaceRecord"]:
    """Return the archived workspace surface records for the current visualization workspace."""
    from hala.visualization._foundation import hala_visualization_2d_workspace_surface_records

    return hala_visualization_2d_workspace_surface_records(public_only=public_only)


def workspace_surface_record(
    record_id: str,
    *,
    public_only: bool = False,
) -> "Visualization2DWorkspaceSurfaceRecord":
    """Return one archived workspace surface record by id."""
    from hala.visualization._foundation import hala_visualization_2d_workspace_surface_record

    return hala_visualization_2d_workspace_surface_record(
        record_id,
        public_only=public_only,
    )


def workspace_archive_manifest(
    *,
    public_only: bool = False,
) -> "Visualization2DWorkspaceArchiveManifest":
    """Return the typed archive manifest for the current visualization workspace."""
    from hala.visualization._foundation import hala_visualization_2d_workspace_archive_manifest

    return hala_visualization_2d_workspace_archive_manifest(public_only=public_only)


def workspace_archive_assets(
    asset_group: "Visualization2DWorkspaceArchiveAssetGroup",
    *,
    public_only: bool = False,
) -> Dict[str, str]:
    """Return one grouped asset mapping from the workspace archive manifest."""
    from hala.visualization._foundation import hala_visualization_2d_workspace_archive_assets

    return hala_visualization_2d_workspace_archive_assets(
        asset_group,
        public_only=public_only,
    )


def workspace_archive_asset(
    asset_group: "Visualization2DWorkspaceArchiveAssetGroup",
    asset_id: str,
    *,
    public_only: bool = False,
) -> str:
    """Return one asset path from the workspace archive manifest."""
    from hala.visualization._foundation import hala_visualization_2d_workspace_archive_asset

    return hala_visualization_2d_workspace_archive_asset(
        asset_group,
        asset_id,
        public_only=public_only,
    )


# ============ 样式设置 ============

def view_asset_load_plan(
    *,
    public_only: bool = False,
) -> "Visualization2DViewAssetLoadPlan":
    """Return the frozen view-asset load plan used by workspace archive loaders."""
    from hala.visualization._foundation import hala_visualization_2d_view_asset_load_plan

    return hala_visualization_2d_view_asset_load_plan(public_only=public_only)


def set_publication_style():
    """设置出版物风格"""
    plt = _get_plt()
    plt.rcParams.update({
        'font.size': 10,
        'font.family': 'serif',
        'axes.linewidth': 0.8,
        'axes.labelsize': 11,
        'xtick.labelsize': 9,
        'ytick.labelsize': 9,
        'legend.fontsize': 9,
        'figure.figsize': (6.4, 4.0),
        'figure.dpi': 150,
        'savefig.dpi': 300,
        'lines.linewidth': 1.2,
        'lines.markersize': 4,
        'grid.alpha': 0.3,
        'grid.linewidth': 0.5,
    })


def set_presentation_style():
    """设置演示风格（大字体、粗线条）"""
    plt = _get_plt()
    plt.rcParams.update({
        'font.size': 14,
        'font.family': 'sans-serif',
        'axes.linewidth': 1.5,
        'axes.labelsize': 16,
        'xtick.labelsize': 12,
        'ytick.labelsize': 12,
        'legend.fontsize': 12,
        'figure.figsize': (10, 6),
        'figure.dpi': 100,
        'lines.linewidth': 2.5,
        'lines.markersize': 8,
        'grid.alpha': 0.3,
    })


def set_dark_style():
    """设置暗色风格"""
    plt = _get_plt()
    try:
        plt.style.use('dark_background')
    except Exception:
        plt.rcParams.update({
            'figure.facecolor': '#1e1e1e',
            'axes.facecolor': '#2d2d2d',
            'axes.edgecolor': '#555555',
            'text.color': '#cccccc',
            'axes.labelcolor': '#cccccc',
            'xtick.color': '#999999',
            'ytick.color': '#999999',
            'grid.color': '#444444',
        })


def set_chinese_font():
    """设置中文字体支持"""
    plt = _get_plt()
    import matplotlib
    # 尝试常见中文字体
    fonts = ['SimHei', 'Microsoft YaHei', 'STSong', 'WenQuanYi Micro Hei',
             'Noto Sans CJK SC', 'PingFang SC']
    for font in fonts:
        try:
            matplotlib.font_manager.FontProperties(family=font)
            plt.rcParams['font.sans-serif'] = [font] + plt.rcParams.get('font.sans-serif', [])
            plt.rcParams['axes.unicode_minus'] = False
            return
        except Exception:
            continue


def reset_style():
    """重置为默认样式"""
    plt = _get_plt()
    plt.rcdefaults()


# ============ 颜色工具 ============

def create_colormap(colors: List, name: str = 'custom', N: int = 256):
    """
    创建自定义颜色映射

    参数
    ----
    colors : list — 颜色列表（RGB 元组或十六进制字符串）
    name : str — 颜色映射名称
    N : int — 颜色数量

    返回
    ----
    cmap : LinearSegmentedColormap
    """
    from matplotlib.colors import LinearSegmentedColormap

    # 转换十六进制颜色
    rgb_colors = []
    for c in colors:
        if isinstance(c, str) and c.startswith('#'):
            r = int(c[1:3], 16) / 255
            g = int(c[3:5], 16) / 255
            b = int(c[5:7], 16) / 255
            rgb_colors.append((r, g, b))
        else:
            rgb_colors.append(c)

    return LinearSegmentedColormap.from_list(name, rgb_colors, N=N)


def get_color_cycle(n: int, cmap: str = 'tab10') -> List[Tuple]:
    """
    获取 n 个颜色

    参数
    ----
    n : int — 颜色数量
    cmap : str — 颜色映射名称

    返回
    ----
    colors : list of tuple — RGB 颜色列表
    """
    plt = _get_plt()
    cm = plt.cm.get_cmap(cmap)
    return [cm(i / max(n - 1, 1)) for i in range(n)]


def hex_to_rgb(hex_color: str) -> Tuple[float, float, float]:
    """十六进制颜色转 RGB"""
    hex_color = hex_color.lstrip('#')
    return tuple(int(hex_color[i:i+2], 16) / 255 for i in (0, 2, 4))


def rgb_to_hex(r: float, g: float, b: float) -> str:
    """RGB 转十六进制颜色"""
    return '#{:02x}{:02x}{:02x}'.format(int(r * 255), int(g * 255), int(b * 255))


# ============ LaTeX 工具 ============

def latex_table(data, headers: List[str], caption: Optional[str] = None,
                label: Optional[str] = None, fmt: str = '.4f') -> str:
    """
    生成 LaTeX 表格

    参数
    ----
    data : array-like — 表格数据
    headers : list of str — 列标题
    caption : str, optional — 表格标题
    label : str, optional — 引用标签
    fmt : str — 数字格式

    返回
    ----
    latex : str — LaTeX 代码
    """
    data = np.asarray(data)
    n_cols = len(headers)
    col_spec = '|' + '|'.join(['c'] * n_cols) + '|'

    lines = []
    lines.append('\\begin{table}[htbp]')
    lines.append('\\centering')
    if caption:
        lines.append(f'\\caption{{{caption}}}')
    if label:
        lines.append(f'\\label{{{label}}}')
    lines.append(f'\\begin{{tabular}}{{{col_spec}}}')
    lines.append('\\hline')
    lines.append(' & '.join(headers) + ' \\\\')
    lines.append('\\hline')

    for row in data:
        cells = []
        for val in row:
            if isinstance(val, (int, np.integer)):
                cells.append(str(val))
            elif isinstance(val, (float, np.floating)):
                cells.append(f'{val:{fmt}}')
            else:
                cells.append(str(val))
        lines.append(' & '.join(cells) + ' \\\\')

    lines.append('\\hline')
    lines.append('\\end{tabular}')
    lines.append('\\end{table}')

    return '\n'.join(lines)


# ============ 布局工具 ============

def subplot_mosaic(mosaic_str: str, figsize: Optional[Tuple] = None, **kwargs):
    """
    马赛克布局

    参数
    ----
    mosaic_str : str — 布局字符串，如 "AB\\nCC"
    figsize : tuple, optional — 图形大小

    返回
    ----
    fig, axes : Figure, dict — 图形和轴字典
    """
    plt = _get_plt()
    if figsize:
        fig, axes = plt.subplot_mosaic(mosaic_str, figsize=figsize, **kwargs)
    else:
        fig, axes = plt.subplot_mosaic(mosaic_str, **kwargs)
    return fig, axes
