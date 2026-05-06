"""HaLa 可视化 - 仪表盘

提供基于 matplotlib 的仪表盘功能，支持多面板布局、指标卡片、仪表盘、
表格等组件，以及快速仪表盘、监控仪表盘、对比仪表盘等预设模板。
"""

import numpy as np
import matplotlib.pyplot as plt
import matplotlib.patches as mpatches
from matplotlib.gridspec import GridSpec
from typing import Optional, List, Dict, Tuple, Any, Union


class Dashboard:
    """仪表盘

    提供网格布局的多面板仪表盘，支持多种图表类型和数据展示组件。

    Parameters
    ----------
    title : str, optional
        仪表盘标题
    layout : tuple, optional
        网格布局 (行数, 列数)，默认 (2, 2)
    figsize : tuple, optional
        图形尺寸，默认 (12, 8)

    Examples
    --------
    >>> dash = Dashboard('系统监控', layout=(2, 3), figsize=(15, 10))
    >>> dash.add_plot(0, 0, 'line', {'x': t, 'y': cpu_usage}, title='CPU')
    >>> dash.add_metric(0, 1, '内存', 75.3, unit='%')
    >>> dash.add_gauge(0, 2, 85, 0, 100, 'CPU温度')
    >>> dash.show()
    """

    def __init__(self, title: str = '仪表盘',
                 layout: Tuple[int, int] = (2, 2),
                 figsize: Tuple[float, float] = (12, 8)):
        """初始化仪表盘

        Parameters
        ----------
        title : str
            仪表盘标题
        layout : tuple
            网格布局 (行数, 列数)
        figsize : tuple
            图形尺寸
        """
        self.title = title
        self.layout = layout
        self.figsize = figsize
        # 面板存储: {(row, col): panel_info}
        self._panels: Dict[Tuple[int, int], Dict[str, Any]] = {}
        self.fig = None
        self.axes = None
        # 面板 ID 映射
        self._panel_id_map: Dict[str, Tuple[int, int]] = {}
        self._id_counter = 0

    def _next_id(self) -> str:
        """生成下一个面板 ID"""
        pid = f"panel_{self._id_counter}"
        self._id_counter += 1
        return pid

    def add_plot(self, row: int, col: int, plot_type: str,
                 data: Dict[str, Any], title: str = '',
                 **kwargs) -> str:
        """添加子图

        Parameters
        ----------
        row : int
            行索引（从 0 开始）
        col : int
            列索引（从 0 开始）
        plot_type : str
            图表类型: 'line', 'bar', 'scatter', 'area', 'pie', 'hist'
        data : dict
            数据字典，根据 plot_type 不同包含不同键:
            - line/scatter/area: {'x': array, 'y': array}
            - bar: {'x': labels, 'y': values}
            - pie: {'labels': list, 'values': list}
            - hist: {'data': array, 'bins': int}
        title : str, optional
            子图标题
        **kwargs
            传递给绑图函数的额外参数

        Returns
        -------
        str
            面板 ID，用于后续更新
        """
        pid = self._next_id()
        self._panels[(row, col)] = {
            'type': 'plot',
            'plot_type': plot_type,
            'data': data,
            'title': title,
            'kwargs': kwargs,
            'id': pid
        }
        self._panel_id_map[pid] = (row, col)
        return pid

    def add_metric(self, row: int, col: int, name: str,
                   value: Union[int, float], unit: str = '',
                   color: str = '#2196F3',
                   delta: Optional[float] = None) -> str:
        """添加指标卡片

        在指定位置显示一个大数字指标。

        Parameters
        ----------
        row : int
            行索引
        col : int
            列索引
        name : str
            指标名称
        value : int or float
            指标值
        unit : str, optional
            单位
        color : str, optional
            主题颜色
        delta : float, optional
            变化量，正值显示绿色上箭头，负值显示红色下箭头

        Returns
        -------
        str
            面板 ID
        """
        pid = self._next_id()
        self._panels[(row, col)] = {
            'type': 'metric',
            'name': name,
            'value': value,
            'unit': unit,
            'color': color,
            'delta': delta,
            'id': pid
        }
        self._panel_id_map[pid] = (row, col)
        return pid

    def add_gauge(self, row: int, col: int, value: float,
                  min_val: float = 0, max_val: float = 100,
                  label: str = '',
                  colors: Optional[List[str]] = None) -> str:
        """添加仪表盘（表盘样式）

        Parameters
        ----------
        row : int
            行索引
        col : int
            列索引
        value : float
            当前值
        min_val : float, optional
            最小值
        max_val : float, optional
            最大值
        label : str, optional
            标签
        colors : list of str, optional
            区间颜色列表，默认绿-黄-红三色

        Returns
        -------
        str
            面板 ID
        """
        pid = self._next_id()
        if colors is None:
            colors = ['#4CAF50', '#FFC107', '#F44336']
        self._panels[(row, col)] = {
            'type': 'gauge',
            'value': value,
            'min_val': min_val,
            'max_val': max_val,
            'label': label,
            'colors': colors,
            'id': pid
        }
        self._panel_id_map[pid] = (row, col)
        return pid

    def add_table(self, row: int, col: int,
                  data: List[List[Any]], headers: List[str],
                  title: str = '') -> str:
        """添加表格

        Parameters
        ----------
        row : int
            行索引
        col : int
            列索引
        data : list of list
            表格数据，每个子列表为一行
        headers : list of str
            列标题
        title : str, optional
            表格标题

        Returns
        -------
        str
            面板 ID
        """
        pid = self._next_id()
        self._panels[(row, col)] = {
            'type': 'table',
            'data': data,
            'headers': headers,
            'title': title,
            'id': pid
        }
        self._panel_id_map[pid] = (row, col)
        return pid

    def _render_plot(self, ax: plt.Axes, panel: Dict) -> None:
        """渲染子图面板"""
        ptype = panel['plot_type']
        data = panel['data']
        kwargs = panel['kwargs']

        if ptype == 'line':
            ax.plot(data['x'], data['y'], **kwargs)
        elif ptype == 'bar':
            ax.bar(data['x'], data['y'], **kwargs)
        elif ptype == 'scatter':
            ax.scatter(data['x'], data['y'], **kwargs)
        elif ptype == 'area':
            ax.fill_between(data['x'], data['y'], alpha=0.4, **kwargs)
            ax.plot(data['x'], data['y'], lw=1.5)
        elif ptype == 'pie':
            ax.pie(data['values'], labels=data['labels'],
                   autopct='%1.1f%%', **kwargs)
        elif ptype == 'hist':
            bins = data.get('bins', 30)
            ax.hist(data['data'], bins=bins, **kwargs)

        if panel['title']:
            ax.set_title(panel['title'], fontsize=11, fontweight='bold')
        ax.grid(True, alpha=0.2)

    def _render_metric(self, ax: plt.Axes, panel: Dict) -> None:
        """渲染指标卡片"""
        ax.set_xlim(0, 1)
        ax.set_ylim(0, 1)
        ax.axis('off')

        # 背景色块
        bg = mpatches.FancyBboxPatch(
            (0.05, 0.05), 0.9, 0.9,
            boxstyle="round,pad=0.05",
            facecolor=panel['color'], alpha=0.1,
            edgecolor=panel['color'], linewidth=2
        )
        ax.add_patch(bg)

        # 指标名称
        ax.text(0.5, 0.78, panel['name'], ha='center', va='center',
                fontsize=13, color='#666666', fontweight='bold')

        # 指标值
        value_text = f"{panel['value']:.1f}{panel['unit']}" if isinstance(
            panel['value'], float) else f"{panel['value']}{panel['unit']}"
        ax.text(0.5, 0.45, value_text, ha='center', va='center',
                fontsize=28, color=panel['color'], fontweight='bold')

        # 变化量
        if panel['delta'] is not None:
            delta = panel['delta']
            arrow = '\u2191' if delta >= 0 else '\u2193'  # 上/下箭头
            d_color = '#4CAF50' if delta >= 0 else '#F44336'
            ax.text(0.5, 0.18, f"{arrow} {abs(delta):.1f}",
                    ha='center', va='center', fontsize=12, color=d_color)

    def _render_gauge(self, ax: plt.Axes, panel: Dict) -> None:
        """渲染仪表盘"""
        ax.set_xlim(-1.3, 1.3)
        ax.set_ylim(-0.5, 1.3)
        ax.set_aspect('equal')
        ax.axis('off')

        value = panel['value']
        min_val = panel['min_val']
        max_val = panel['max_val']
        colors = panel['colors']

        # 绘制弧形背景
        n_segments = len(colors)
        angles_per_seg = np.pi / n_segments
        for i, color in enumerate(colors):
            theta_start = np.pi - i * angles_per_seg
            theta_end = theta_start - angles_per_seg
            theta = np.linspace(theta_start, theta_end, 50)
            x_outer = 1.0 * np.cos(theta)
            y_outer = 1.0 * np.sin(theta)
            x_inner = 0.7 * np.cos(theta)
            y_inner = 0.7 * np.sin(theta)
            verts_x = np.concatenate([x_outer, x_inner[::-1]])
            verts_y = np.concatenate([y_outer, y_inner[::-1]])
            ax.fill(verts_x, verts_y, color=color, alpha=0.3)

        # 指针
        ratio = np.clip((value - min_val) / (max_val - min_val + 1e-10), 0, 1)
        angle = np.pi * (1 - ratio)
        needle_x = 0.85 * np.cos(angle)
        needle_y = 0.85 * np.sin(angle)
        ax.annotate('', xy=(needle_x, needle_y), xytext=(0, 0),
                    arrowprops=dict(arrowstyle='->', color='#333', lw=2.5))

        # 中心圆
        circle = plt.Circle((0, 0), 0.06, color='#333', zorder=5)
        ax.add_patch(circle)

        # 数值文本
        ax.text(0, -0.25, f"{value:.1f}", ha='center', va='center',
                fontsize=20, fontweight='bold', color='#333')
        if panel['label']:
            ax.text(0, -0.42, panel['label'], ha='center', va='center',
                    fontsize=11, color='#666')

    def _render_table(self, ax: plt.Axes, panel: Dict) -> None:
        """渲染表格"""
        ax.axis('off')
        if panel['title']:
            ax.set_title(panel['title'], fontsize=11, fontweight='bold')

        table = ax.table(
            cellText=panel['data'],
            colLabels=panel['headers'],
            loc='center',
            cellLoc='center'
        )
        table.auto_set_font_size(False)
        table.set_fontsize(9)
        table.scale(1, 1.4)

        # 设置表头样式
        for j in range(len(panel['headers'])):
            cell = table[0, j]
            cell.set_facecolor('#2196F3')
            cell.set_text_props(color='white', fontweight='bold')

    def update(self, panel_id: str, new_data: Any) -> None:
        """更新面板数据

        Parameters
        ----------
        panel_id : str
            面板 ID（由 add_* 方法返回）
        new_data : any
            新数据，格式取决于面板类型
        """
        if panel_id not in self._panel_id_map:
            raise ValueError(f"未找到面板 ID: {panel_id}")

        pos = self._panel_id_map[panel_id]
        panel = self._panels[pos]

        if panel['type'] == 'plot':
            panel['data'] = new_data
        elif panel['type'] == 'metric':
            if isinstance(new_data, dict):
                panel.update(new_data)
            else:
                panel['value'] = new_data
        elif panel['type'] == 'gauge':
            if isinstance(new_data, dict):
                panel.update(new_data)
            else:
                panel['value'] = new_data
        elif panel['type'] == 'table':
            panel['data'] = new_data

        # 如果图形已显示，重新渲染对应面板
        if self.fig is not None and self.axes is not None:
            row, col = pos
            ax = self.axes[row, col]
            ax.cla()
            self._render_panel(ax, panel)
            self.fig.canvas.draw_idle()

    def _render_panel(self, ax: plt.Axes, panel: Dict) -> None:
        """渲染单个面板"""
        ptype = panel['type']
        if ptype == 'plot':
            self._render_plot(ax, panel)
        elif ptype == 'metric':
            self._render_metric(ax, panel)
        elif ptype == 'gauge':
            self._render_gauge(ax, panel)
        elif ptype == 'table':
            self._render_table(ax, panel)

    def show(self) -> None:
        """显示仪表盘"""
        rows, cols = self.layout
        self.fig, self.axes = plt.subplots(rows, cols, figsize=self.figsize)

        # 确保 axes 是二维数组
        if rows == 1 and cols == 1:
            self.axes = np.array([[self.axes]])
        elif rows == 1:
            self.axes = self.axes[np.newaxis, :]
        elif cols == 1:
            self.axes = self.axes[:, np.newaxis]

        self.fig.suptitle(self.title, fontsize=16, fontweight='bold', y=0.98)

        # 渲染所有面板
        for (r, c), panel in self._panels.items():
            if r < rows and c < cols:
                self._render_panel(self.axes[r, c], panel)

        # 隐藏空面板
        for r in range(rows):
            for c in range(cols):
                if (r, c) not in self._panels:
                    self.axes[r, c].axis('off')

        self.fig.tight_layout(rect=[0, 0, 1, 0.95])
        plt.show()

    def save(self, filename: str, dpi: int = 150,
             bbox_inches: str = 'tight') -> None:
        """保存仪表盘到文件

        Parameters
        ----------
        filename : str
            输出文件名
        dpi : int, optional
            分辨率
        bbox_inches : str, optional
            边界裁剪方式
        """
        if self.fig is None:
            # 先渲染再保存
            self.show()
            plt.close()
        self.fig.savefig(filename, dpi=dpi, bbox_inches=bbox_inches)


def quick_dashboard(data_dict: Dict[str, Any],
                    title: str = '快速仪表盘',
                    figsize: Tuple[float, float] = (14, 10)) -> Dashboard:
    """快速创建仪表盘

    根据数据字典自动创建仪表盘，自动推断图表类型。

    Parameters
    ----------
    data_dict : dict
        数据字典，键为面板标题，值为数据:
        - np.ndarray: 自动绘制折线图
        - dict with 'x','y': 折线图
        - float/int: 指标卡片
        - list of list: 表格
    title : str, optional
        仪表盘标题
    figsize : tuple, optional
        图形尺寸

    Returns
    -------
    Dashboard
        仪表盘对象

    Examples
    --------
    >>> quick_dashboard({
    ...     'CPU使用率': np.random.rand(100),
    ...     '内存': 75.3,
    ...     '请求数': 12345
    ... })
    """
    n = len(data_dict)
    cols = min(n, 3)
    rows = (n + cols - 1) // cols

    dash = Dashboard(title=title, layout=(rows, cols), figsize=figsize)

    for i, (name, data) in enumerate(data_dict.items()):
        r, c = divmod(i, cols)

        if isinstance(data, (int, float)):
            # 数值 -> 指标卡片
            dash.add_metric(r, c, name, data)
        elif isinstance(data, np.ndarray):
            if data.ndim == 1:
                # 一维数组 -> 折线图
                dash.add_plot(r, c, 'line',
                              {'x': np.arange(len(data)), 'y': data},
                              title=name)
            elif data.ndim == 2:
                # 二维数组 -> 表格
                headers = [f'列{j}' for j in range(data.shape[1])]
                table_data = data.tolist()
                dash.add_table(r, c, table_data, headers, title=name)
        elif isinstance(data, dict):
            plot_type = data.pop('type', 'line')
            dash.add_plot(r, c, plot_type, data, title=name)
        elif isinstance(data, list):
            if all(isinstance(row, list) for row in data):
                headers = [f'列{j}' for j in range(len(data[0]))]
                dash.add_table(r, c, data, headers, title=name)

    return dash


def monitoring_dashboard(metrics_history: Dict[str, np.ndarray],
                         title: str = '监控仪表盘',
                         figsize: Tuple[float, float] = (15, 10)) -> Dashboard:
    """监控仪表盘

    专为时序监控数据设计的仪表盘，每个指标显示趋势图和当前值。

    Parameters
    ----------
    metrics_history : dict
        指标历史数据，键为指标名，值为时序数组
    title : str, optional
        仪表盘标题
    figsize : tuple, optional
        图形尺寸

    Returns
    -------
    Dashboard
        仪表盘对象

    Examples
    --------
    >>> monitoring_dashboard({
    ...     'CPU': np.random.rand(200) * 100,
    ...     '内存': np.random.rand(200) * 80 + 20,
    ...     '磁盘IO': np.random.rand(200) * 50,
    ... })
    """
    n = len(metrics_history)
    # 每个指标占一行：左边趋势图，右边当前值
    rows = n
    cols = 2

    dash = Dashboard(title=title, layout=(rows, cols), figsize=figsize)

    for i, (name, history) in enumerate(metrics_history.items()):
        # 左侧：趋势图
        x = np.arange(len(history))
        dash.add_plot(i, 0, 'area', {'x': x, 'y': history},
                      title=f'{name} 趋势', color='steelblue')

        # 右侧：当前值仪表盘
        current = float(history[-1]) if len(history) > 0 else 0
        prev = float(history[-2]) if len(history) > 1 else current
        delta = current - prev
        dash.add_metric(i, 1, f'{name} 当前值', current,
                        delta=delta)

    return dash


def comparison_dashboard(datasets: List[np.ndarray],
                         labels: List[str],
                         title: str = '对比仪表盘',
                         figsize: Tuple[float, float] = (14, 10)) -> Dashboard:
    """对比仪表盘

    用于多组数据的对比分析，包含叠加折线图、柱状图、统计表格。

    Parameters
    ----------
    datasets : list of np.ndarray
        数据集列表，每个为一维数组
    labels : list of str
        数据集标签
    title : str, optional
        仪表盘标题
    figsize : tuple, optional
        图形尺寸

    Returns
    -------
    Dashboard
        仪表盘对象

    Examples
    --------
    >>> comparison_dashboard(
    ...     [np.random.randn(100), np.random.randn(100) + 1],
    ...     ['模型A', '模型B']
    ... )
    """
    dash = Dashboard(title=title, layout=(2, 2), figsize=figsize)

    # 左上：叠加折线图
    # 使用第一个数据集的 x 轴
    x = np.arange(max(len(d) for d in datasets))
    # 只绘制第一个数据集（叠加需要自定义渲染）
    dash.add_plot(0, 0, 'line',
                  {'x': x[:len(datasets[0])], 'y': datasets[0]},
                  title='趋势对比', label=labels[0], alpha=0.8)

    # 右上：柱状图对比（均值）
    means = [float(np.mean(d)) for d in datasets]
    dash.add_plot(0, 1, 'bar',
                  {'x': labels, 'y': means},
                  title='均值对比', color='steelblue')

    # 左下：直方图（第一个数据集）
    dash.add_plot(1, 0, 'hist',
                  {'data': datasets[0], 'bins': 30},
                  title=f'{labels[0]} 分布', alpha=0.7, color='steelblue')

    # 右下：统计表格
    headers = ['指标'] + labels
    stats_data = []
    stat_names = ['均值', '标准差', '最小值', '最大值', '中位数']
    stat_funcs = [np.mean, np.std, np.min, np.max, np.median]
    for sname, sfunc in zip(stat_names, stat_funcs):
        row = [sname] + [f"{sfunc(d):.3f}" for d in datasets]
        stats_data.append(row)
    dash.add_table(1, 1, stats_data, headers, title='统计摘要')

    return dash
