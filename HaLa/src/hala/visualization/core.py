"""
HaLa 可视化核心模块

提供可视化系统的配置管理、样式系统、调色板和后端控制。
此模块不从 hala.visualization 导入任何内容，以避免循环导入。
"""

from __future__ import annotations

import copy
from typing import Any, Dict, List, Optional, Sequence, Union

# ---------------------------------------------------------------------------
# 样式定义 (Style definitions)
# ---------------------------------------------------------------------------

# 通用 HaLa 调色板
_HALA_COLORS = [
    "#4C72B0", "#DD8452", "#55A868", "#C44E52",
    "#8172B3", "#937860", "#DA8BC3", "#8C8C8C",
    "#CCB974", "#64B5CD",
]

_STYLES: Dict[str, Dict[str, Any]] = {
    "default": {
        "figure.figsize": [8.0, 6.0],
        "figure.dpi": 100,
        "figure.facecolor": "white",
        "figure.edgecolor": "white",
        "font.size": 12,
        "font.family": "sans-serif",
        "axes.titlesize": 14,
        "axes.labelsize": 12,
        "axes.linewidth": 1.0,
        "axes.grid": False,
        "axes.facecolor": "white",
        "axes.edgecolor": "black",
        "axes.prop_cycle": _HALA_COLORS,
        "lines.linewidth": 1.5,
        "lines.markersize": 6,
        "xtick.labelsize": 10,
        "ytick.labelsize": 10,
        "xtick.direction": "out",
        "ytick.direction": "out",
        "legend.fontsize": 10,
        "legend.frameon": True,
        "grid.alpha": 0.7,
        "grid.linewidth": 0.5,
        "grid.linestyle": "--",
        "grid.color": "#cccccc",
    },
    "hala": {
        "figure.figsize": [9.0, 6.5],
        "figure.dpi": 100,
        "figure.facecolor": "#f8f9fa",
        "figure.edgecolor": "#f8f9fa",
        "font.size": 12,
        "font.family": "sans-serif",
        "axes.titlesize": 15,
        "axes.labelsize": 13,
        "axes.linewidth": 1.2,
        "axes.grid": True,
        "axes.facecolor": "#ffffff",
        "axes.edgecolor": "#333333",
        "axes.prop_cycle": _HALA_COLORS,
        "lines.linewidth": 2.0,
        "lines.markersize": 7,
        "xtick.labelsize": 11,
        "ytick.labelsize": 11,
        "xtick.direction": "out",
        "ytick.direction": "out",
        "legend.fontsize": 11,
        "legend.frameon": True,
        "grid.alpha": 0.4,
        "grid.linewidth": 0.6,
        "grid.linestyle": "-",
        "grid.color": "#e0e0e0",
    },
    "dark": {
        "figure.figsize": [9.0, 6.5],
        "figure.dpi": 100,
        "figure.facecolor": "#1e1e1e",
        "figure.edgecolor": "#1e1e1e",
        "font.size": 12,
        "font.family": "sans-serif",
        "axes.titlesize": 15,
        "axes.labelsize": 13,
        "axes.linewidth": 1.2,
        "axes.grid": True,
        "axes.facecolor": "#2d2d2d",
        "axes.edgecolor": "#cccccc",
        "axes.prop_cycle": [
            "#58a6ff", "#f0883e", "#3fb950", "#f85149",
            "#bc8cff", "#d2a8ff", "#79c0ff", "#e3b341",
            "#56d4dd", "#db61a2",
        ],
        "axes.labelcolor": "#cccccc",
        "text.color": "#cccccc",
        "xtick.color": "#cccccc",
        "ytick.color": "#cccccc",
        "lines.linewidth": 2.0,
        "lines.markersize": 7,
        "xtick.labelsize": 11,
        "ytick.labelsize": 11,
        "xtick.direction": "out",
        "ytick.direction": "out",
        "legend.fontsize": 11,
        "legend.frameon": True,
        "legend.facecolor": "#2d2d2d",
        "legend.edgecolor": "#555555",
        "grid.alpha": 0.3,
        "grid.linewidth": 0.5,
        "grid.linestyle": "-",
        "grid.color": "#444444",
    },
    "publication": {
        "figure.figsize": [6.4, 4.8],
        "figure.dpi": 150,
        "figure.facecolor": "white",
        "figure.edgecolor": "white",
        "font.size": 10,
        "font.family": "serif",
        "axes.titlesize": 12,
        "axes.labelsize": 11,
        "axes.linewidth": 0.8,
        "axes.grid": False,
        "axes.facecolor": "white",
        "axes.edgecolor": "black",
        "axes.prop_cycle": [
            "#000000", "#555555", "#999999", "#cccccc",
            "#4C72B0", "#DD8452", "#55A868", "#C44E52",
        ],
        "lines.linewidth": 1.2,
        "lines.markersize": 5,
        "xtick.labelsize": 9,
        "ytick.labelsize": 9,
        "xtick.direction": "in",
        "ytick.direction": "in",
        "xtick.major.size": 4,
        "ytick.major.size": 4,
        "xtick.minor.size": 2,
        "ytick.minor.size": 2,
        "legend.fontsize": 9,
        "legend.frameon": False,
        "grid.alpha": 0.5,
        "grid.linewidth": 0.4,
        "grid.linestyle": ":",
        "grid.color": "#cccccc",
    },
    "presentation": {
        "figure.figsize": [12.0, 8.0],
        "figure.dpi": 100,
        "figure.facecolor": "white",
        "figure.edgecolor": "white",
        "font.size": 16,
        "font.family": "sans-serif",
        "axes.titlesize": 22,
        "axes.labelsize": 18,
        "axes.linewidth": 1.5,
        "axes.grid": True,
        "axes.facecolor": "white",
        "axes.edgecolor": "#333333",
        "axes.prop_cycle": [
            "#4C72B0", "#DD8452", "#55A868", "#C44E52",
            "#8172B3", "#937860", "#DA8BC3", "#8C8C8C",
        ],
        "lines.linewidth": 3.0,
        "lines.markersize": 10,
        "xtick.labelsize": 14,
        "ytick.labelsize": 14,
        "xtick.direction": "out",
        "ytick.direction": "out",
        "legend.fontsize": 14,
        "legend.frameon": True,
        "grid.alpha": 0.3,
        "grid.linewidth": 0.8,
        "grid.linestyle": "-",
        "grid.color": "#dddddd",
    },
    "minimal": {
        "figure.figsize": [8.0, 6.0],
        "figure.dpi": 100,
        "figure.facecolor": "white",
        "figure.edgecolor": "white",
        "font.size": 11,
        "font.family": "sans-serif",
        "axes.titlesize": 13,
        "axes.labelsize": 11,
        "axes.linewidth": 0.5,
        "axes.grid": False,
        "axes.facecolor": "white",
        "axes.edgecolor": "#aaaaaa",
        "axes.spines.top": False,
        "axes.spines.right": False,
        "axes.prop_cycle": _HALA_COLORS,
        "lines.linewidth": 1.8,
        "lines.markersize": 6,
        "xtick.labelsize": 10,
        "ytick.labelsize": 10,
        "xtick.direction": "out",
        "ytick.direction": "out",
        "legend.fontsize": 10,
        "legend.frameon": False,
        "grid.alpha": 0.3,
        "grid.linewidth": 0.4,
        "grid.linestyle": "-",
        "grid.color": "#eeeeee",
    },
}

# ---------------------------------------------------------------------------
# 调色板注册表 (Color palette registry)
# ---------------------------------------------------------------------------

_PALETTE_REGISTRY: Dict[str, Optional[str]] = {
    # None 表示使用自定义 HaLa 调色板，字符串表示 matplotlib cmap 名称
    "default": None,
    "viridis": "viridis",
    "plasma": "plasma",
    "inferno": "inferno",
    "magma": "magma",
    "cividis": "cividis",
    "tab10": "tab10",
    "tab20": "tab20",
    "Set1": "Set1",
    "Set2": "Set2",
    "Paired": "Paired",
    "Dark2": "Dark2",
}

# ---------------------------------------------------------------------------
# 可视化配置类 (_VisualizationConfig)
# ---------------------------------------------------------------------------


class _VisualizationConfig:
    """可视化系统的全局配置单例。

    保存当前后端名称、样式名称、默认参数等状态。
    """

    _instance: Optional["_VisualizationConfig"] = None

    def __new__(cls) -> "_VisualizationConfig":
        if cls._instance is None:
            cls._instance = super().__new__(cls)
            cls._instance._initialized = False
        return cls._instance

    def __init__(self) -> None:
        if self._initialized:
            return
        self._initialized = True
        self.backend: str = "matplotlib"
        self.style: str = "default"
        self.custom_style: Dict[str, Any] = {}
        self.defaults: Dict[str, Any] = {}
        self._figure_manager: Optional[Any] = None
        self._backend_initialized: bool = False

    # -- 便捷方法 ----------------------------------------------------------

    def reset(self) -> None:
        """将配置重置为出厂默认值。"""
        self.backend = "matplotlib"
        self.style = "default"
        self.custom_style = {}
        self.defaults = {}
        self._figure_manager = None
        self._backend_initialized = False

    def get_style_dict(self) -> Dict[str, Any]:
        """返回当前生效的完整样式字典（内置 + 自定义覆盖）。"""
        base = copy.deepcopy(_STYLES.get(self.style, _STYLES["default"]))
        base.update(self.custom_style)
        return base


# 全局配置实例
_config = _VisualizationConfig()

# ---------------------------------------------------------------------------
# FigureManager
# ---------------------------------------------------------------------------


class _FigureManager:
    """管理所有活跃的 matplotlib Figure 对象。"""

    def __init__(self) -> None:
        self._figures: Dict[int, Any] = {}
        self._current_fig_id: Optional[int] = None
        self._next_id: int = 1

    def register(self, fig: Any) -> int:
        """注册一个 figure 并返回其 ID。"""
        fid = self._next_id
        self._next_id += 1
        self._figures[fid] = fig
        self._current_fig_id = fid
        return fid

    def get_current(self) -> Any:
        """返回当前活跃的 figure，如果没有则返回 None。"""
        if self._current_fig_id is not None:
            return self._figures.get(self._current_fig_id)
        return None

    def get(self, fid: int) -> Any:
        return self._figures.get(fid)

    def close(self, fid: Optional[int] = None) -> None:
        if fid is None:
            fid = self._current_fig_id
        if fid is not None and fid in self._figures:
            del self._figures[fid]
            if self._current_fig_id == fid:
                self._current_fig_id = max(self._figures) if self._figures else None

    def close_all(self) -> None:
        self._figures.clear()
        self._current_fig_id = None
        self._next_id = 1

    @property
    def figures(self) -> Dict[int, Any]:
        return dict(self._figures)


# ---------------------------------------------------------------------------
# 内部辅助函数
# ---------------------------------------------------------------------------


def _apply_mpl_style(style_dict: Dict[str, Any]) -> None:
    """将样式字典应用到 matplotlib rcParams。

    ``axes.prop_cycle`` 接受颜色列表并自动转换为 ``cycler``。
    """
    import matplotlib as mpl
    import matplotlib.pyplot as plt
    from cycler import cycler as _cycler

    for key, value in style_dict.items():
        if key == "axes.prop_cycle":
            if isinstance(value, (list, tuple)):
                mpl.rcParams["axes.prop_cycle"] = _cycler(color=value)
            else:
                mpl.rcParams["axes.prop_cycle"] = value
        else:
            try:
                mpl.rcParams[key] = value
            except (KeyError, ValueError):
                # 忽略 matplotlib 不认识的键（如自定义扩展键）
                pass


# ---------------------------------------------------------------------------
# 公共 API — 后端管理
# ---------------------------------------------------------------------------

_SUPPORTED_BACKENDS = ("matplotlib", "plotly", "bokeh", "altair")


def set_backend(name: str) -> None:
    """设置可视化后端。

    Parameters
    ----------
    name : str
        后端名称，如 ``'matplotlib'``、``'plotly'`` 等。
    """
    name = name.lower().strip()
    if name not in _SUPPORTED_BACKENDS:
        raise ValueError(
            f"不支持的后端 '{name}'。可选: {', '.join(_SUPPORTED_BACKENDS)}"
        )
    _config.backend = name
    _config._backend_initialized = False


def get_backend() -> str:
    """返回当前后端名称。"""
    return _config.backend


# ---------------------------------------------------------------------------
# 公共 API — 样式管理
# ---------------------------------------------------------------------------


def set_style(style: str) -> None:
    """设置绘图样式。

    Parameters
    ----------
    style : str
        样式名称，必须是 :func:`available_styles` 返回的名称之一。
    """
    if style not in _STYLES:
        raise ValueError(
            f"未知样式 '{style}'。可用样式: {', '.join(sorted(_STYLES))}"
        )
    _config.style = style
    _config.custom_style = {}
    # 如果后端已初始化，立即应用
    if _config._backend_initialized and _config.backend == "matplotlib":
        _apply_mpl_style(_config.get_style_dict())


def get_style() -> str:
    """返回当前样式名称。"""
    return _config.style


def available_styles() -> List[str]:
    """返回所有可用样式名称的列表。"""
    return sorted(_STYLES.keys())


def apply_style(style_dict: Dict[str, Any]) -> None:
    """应用自定义样式字典（覆盖当前样式中的对应项）。

    Parameters
    ----------
    style_dict : dict
        键值对与 matplotlib rcParams 兼容。
    """
    _config.custom_style.update(style_dict)
    if _config._backend_initialized and _config.backend == "matplotlib":
        _apply_mpl_style(_config.get_style_dict())


def reset_style() -> None:
    """将样式重置为 ``'default'`` 并清除所有自定义覆盖。"""
    _config.style = "default"
    _config.custom_style = {}
    if _config._backend_initialized and _config.backend == "matplotlib":
        import matplotlib as mpl
        mpl.rcdefaults()
        _apply_mpl_style(_STYLES["default"])


# ---------------------------------------------------------------------------
# 公共 API — 调色板
# ---------------------------------------------------------------------------


def color_palette(
    name: str = "default",
    n_colors: int = 10,
) -> List[str]:
    """获取指定调色板的颜色列表。

    Parameters
    ----------
    name : str
        调色板名称。支持: ``'default'``, ``'viridis'``, ``'plasma'``,
        ``'inferno'``, ``'magma'``, ``'cividis'``, ``'tab10'``, ``'tab20'``,
        ``'Set1'``, ``'Set2'``, ``'Paired'``, ``'Dark2'``。
    n_colors : int
        需要的颜色数量。

    Returns
    -------
    list[str]
        十六进制颜色字符串列表。
    """
    if name not in _PALETTE_REGISTRY:
        raise ValueError(
            f"未知调色板 '{name}'。可用: {', '.join(sorted(_PALETTE_REGISTRY))}"
        )

    cmap_name = _PALETTE_REGISTRY[name]

    if cmap_name is None:
        # 使用内置 HaLa 调色板，循环取色
        colors = []
        for i in range(n_colors):
            colors.append(_HALA_COLORS[i % len(_HALA_COLORS)])
        return colors

    # 使用 matplotlib colormap
    import matplotlib.pyplot as plt
    import matplotlib.colors as mcolors

    cmap = plt.get_cmap(cmap_name)
    if hasattr(cmap, "colors") and cmap.N <= 256:
        # 离散型 colormap（如 tab10）
        raw = [cmap(i % cmap.N) for i in range(n_colors)]
    else:
        # 连续型 colormap（如 viridis）
        raw = [cmap(i / max(n_colors - 1, 1)) for i in range(n_colors)]

    return [mcolors.to_hex(c) for c in raw]


# ---------------------------------------------------------------------------
# 公共 API — 初始化与 FigureManager
# ---------------------------------------------------------------------------


def init_visualization() -> None:
    """初始化可视化系统。

    根据当前后端和样式配置进行初始化。对于 matplotlib 后端，
    会设置 rcParams 并准备 FigureManager。
    """
    if _config.backend == "matplotlib":
        import matplotlib
        # 尝试使用非交互式后端以避免 GUI 线程问题（可按需切换）
        try:
            matplotlib.use("TkAgg", force=False)
        except Exception:
            pass
        _apply_mpl_style(_config.get_style_dict())
        _config._backend_initialized = True
        # 确保 FigureManager 存在
        if _config._figure_manager is None:
            _config._figure_manager = _FigureManager()
    else:
        _config._backend_initialized = True


def get_figure_manager() -> _FigureManager:
    """获取 FigureManager 单例。

    如果尚未初始化，会自动创建一个。

    Returns
    -------
    _FigureManager
        全局 figure 管理器实例。
    """
    if _config._figure_manager is None:
        _config._figure_manager = _FigureManager()
    return _config._figure_manager


# ---------------------------------------------------------------------------
# __all__
# ---------------------------------------------------------------------------

__all__ = [
    # 后端
    "set_backend",
    "get_backend",
    # 样式
    "set_style",
    "get_style",
    "available_styles",
    "apply_style",
    "reset_style",
    # 调色板
    "color_palette",
    # 初始化
    "init_visualization",
    "get_figure_manager",
    # 内部（供其他 hala.visualization 子模块使用）
    "_VisualizationConfig",
    "_FigureManager",
    "_config",
]
