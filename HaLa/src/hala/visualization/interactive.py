"""HaLa 可视化 - 交互式绑图

提供基于 matplotlib 的交互式绑图功能，包括滑块、按钮、复选框等控件，
以及联动绑图、十字准线、缩放、平移等交互特性。
"""

import numpy as np
import matplotlib.pyplot as plt
from matplotlib.widgets import Slider, Button, CheckButtons
from matplotlib.backend_bases import MouseEvent
from typing import Optional, Callable, List, Tuple, Dict, Any


class InteractivePlot:
    """交互式绑图基类

    提供统一的交互控件管理接口，支持滑块、按钮、复选框等控件。

    Parameters
    ----------
    figsize : tuple, optional
        图形尺寸，默认 (10, 8)
    title : str, optional
        图形标题，默认 ''

    Examples
    --------
    >>> plot = InteractivePlot(figsize=(12, 6), title='交互式示例')
    >>> plot.add_slider('频率', 0.1, 10.0, 1.0, on_freq_change)
    >>> plot.add_button('重置', on_reset)
    >>> plot.show()
    """

    def __init__(self, figsize: Tuple[float, float] = (10, 8), title: str = ''):
        """初始化交互式绑图

        Parameters
        ----------
        figsize : tuple
            图形尺寸 (宽, 高)，单位英寸
        title : str
            图形标题
        """
        self.figsize = figsize
        self.title = title
        self.fig = None
        self.ax = None
        # 存储所有控件及其回调
        self._sliders: List[Dict[str, Any]] = []
        self._buttons: List[Dict[str, Any]] = []
        self._checkboxes: List[Dict[str, Any]] = []
        # 控件对象引用（防止被垃圾回收）
        self._widget_refs: List[Any] = []
        # 当前底部偏移量，用于排列控件
        self._bottom_offset = 0.05

    def add_slider(self, name: str, min_val: float, max_val: float,
                   init_val: float, callback: Optional[Callable] = None) -> None:
        """添加滑块控件

        Parameters
        ----------
        name : str
            滑块名称/标签
        min_val : float
            最小值
        max_val : float
            最大值
        init_val : float
            初始值
        callback : callable, optional
            值变化时的回调函数，签名为 callback(val)
        """
        self._sliders.append({
            'name': name,
            'min_val': min_val,
            'max_val': max_val,
            'init_val': init_val,
            'callback': callback
        })

    def add_button(self, name: str, callback: Optional[Callable] = None) -> None:
        """添加按钮控件

        Parameters
        ----------
        name : str
            按钮文本
        callback : callable, optional
            点击时的回调函数，签名为 callback(event)
        """
        self._buttons.append({
            'name': name,
            'callback': callback
        })

    def add_checkbox(self, name: str, initial: bool = False,
                     callback: Optional[Callable] = None) -> None:
        """添加复选框控件

        Parameters
        ----------
        name : str
            复选框标签
        initial : bool
            初始选中状态，默认 False
        callback : callable, optional
            状态变化时的回调函数，签名为 callback(label)
        """
        self._checkboxes.append({
            'name': name,
            'initial': initial,
            'callback': callback
        })

    def _build_layout(self) -> None:
        """构建图形布局，为控件预留空间"""
        # 计算需要的底部空间
        n_controls = len(self._sliders) + len(self._buttons) + len(self._checkboxes)
        bottom_margin = 0.08 + n_controls * 0.05
        bottom_margin = min(bottom_margin, 0.5)  # 限制最大底部空间

        self.fig = plt.figure(figsize=self.figsize)
        self.ax = self.fig.add_axes([0.1, bottom_margin, 0.8, 0.85 - bottom_margin])
        if self.title:
            self.ax.set_title(self.title)

        self._bottom_offset = 0.05

    def _create_widgets(self) -> None:
        """创建所有控件的 matplotlib widget 对象"""
        # 创建滑块
        for slider_info in self._sliders:
            ax_slider = self.fig.add_axes(
                [0.2, self._bottom_offset, 0.6, 0.03]
            )
            slider = Slider(
                ax_slider,
                slider_info['name'],
                slider_info['min_val'],
                slider_info['max_val'],
                valinit=slider_info['init_val']
            )
            if slider_info['callback'] is not None:
                slider.on_changed(slider_info['callback'])
            self._widget_refs.append(slider)
            self._bottom_offset += 0.05

        # 创建按钮
        btn_x = 0.2
        for btn_info in self._buttons:
            ax_btn = self.fig.add_axes(
                [btn_x, self._bottom_offset, 0.12, 0.04]
            )
            button = Button(ax_btn, btn_info['name'])
            if btn_info['callback'] is not None:
                button.on_clicked(btn_info['callback'])
            self._widget_refs.append(button)
            btn_x += 0.15
            # 换行处理
            if btn_x > 0.8:
                btn_x = 0.2
                self._bottom_offset += 0.05

        if self._buttons:
            self._bottom_offset += 0.05

        # 创建复选框
        if self._checkboxes:
            labels = [cb['name'] for cb in self._checkboxes]
            actives = [cb['initial'] for cb in self._checkboxes]
            height = len(labels) * 0.04
            ax_check = self.fig.add_axes(
                [0.2, self._bottom_offset, 0.15, height]
            )
            check = CheckButtons(ax_check, labels, actives)
            # 绑定回调
            for cb_info in self._checkboxes:
                if cb_info['callback'] is not None:
                    check.on_clicked(cb_info['callback'])
            self._widget_refs.append(check)
            self._bottom_offset += height + 0.02

    def show(self) -> None:
        """显示交互式图形

        构建布局、创建控件并显示图形窗口。
        """
        self._build_layout()
        self._create_widgets()
        plt.show()


def interactive_plot(func: Callable, x_range: Tuple[float, float, int],
                     params: Dict[str, Tuple[float, float, float]],
                     title: str = '交互式函数绑图') -> InteractivePlot:
    """带参数滑块的函数绑图

    为给定函数创建交互式绑图，每个参数对应一个滑块。

    Parameters
    ----------
    func : callable
        绑图函数，签名为 func(x, **params) -> y
    x_range : tuple
        x 轴范围 (start, stop, num_points)
    params : dict
        参数字典，键为参数名，值为 (min, max, init) 元组
    title : str, optional
        图形标题

    Returns
    -------
    InteractivePlot
        交互式绑图对象

    Examples
    --------
    >>> def sine(x, freq=1.0, amp=1.0):
    ...     return amp * np.sin(freq * x)
    >>> plot = interactive_plot(sine, (0, 10, 500),
    ...     {'freq': (0.1, 5.0, 1.0), 'amp': (0.1, 3.0, 1.0)})
    """
    ip = InteractivePlot(title=title)
    x = np.linspace(x_range[0], x_range[1], x_range[2])

    # 当前参数值
    current_params = {name: vals[2] for name, vals in params.items()}

    # 存储线条引用（闭包中使用）
    line_ref = [None]

    def _update(_val=None):
        """更新绑图数据"""
        y = func(x, **current_params)
        if line_ref[0] is not None:
            line_ref[0].set_ydata(y)
            ip.ax.relim()
            ip.ax.autoscale_view()
            ip.fig.canvas.draw_idle()

    # 为每个参数添加滑块
    for pname, (pmin, pmax, pinit) in params.items():
        def make_callback(name):
            def cb(val):
                current_params[name] = val
                _update()
            return cb
        ip.add_slider(pname, pmin, pmax, pinit, make_callback(pname))

    # 重写 show 方法以绑制初始曲线
    original_show = ip.show

    def custom_show():
        ip._build_layout()
        ip._create_widgets()
        y = func(x, **current_params)
        line_ref[0], = ip.ax.plot(x, y, lw=2)
        ip.ax.set_xlabel('x')
        ip.ax.set_ylabel('y')
        plt.show()

    ip.show = custom_show
    return ip


def interactive_scatter(x: np.ndarray, y: np.ndarray,
                        labels: Optional[List[str]] = None,
                        figsize: Tuple[float, float] = (10, 8),
                        title: str = '可点击散点图') -> plt.Figure:
    """可点击的散点图

    点击数据点时显示其坐标和标签信息。

    Parameters
    ----------
    x : np.ndarray
        x 坐标数组
    y : np.ndarray
        y 坐标数组
    labels : list of str, optional
        每个点的标签
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题

    Returns
    -------
    matplotlib.figure.Figure
        图形对象
    """
    fig, ax = plt.subplots(figsize=figsize)
    scatter = ax.scatter(x, y, picker=True, pickradius=5, s=50, alpha=0.7)
    ax.set_title(title)

    # 注释对象（用于显示点击信息）
    annot = ax.annotate("", xy=(0, 0), xytext=(15, 15),
                        textcoords="offset points",
                        bbox=dict(boxstyle="round,pad=0.3", fc="yellow", alpha=0.8),
                        arrowprops=dict(arrowstyle="->"))
    annot.set_visible(False)

    def on_pick(event):
        """处理点击事件"""
        ind = event.ind[0]
        xi, yi = x[ind], y[ind]
        text = f"({xi:.3f}, {yi:.3f})"
        if labels is not None and ind < len(labels):
            text = f"{labels[ind]}\n{text}"
        annot.xy = (xi, yi)
        annot.set_text(text)
        annot.set_visible(True)
        fig.canvas.draw_idle()

    def on_click(event):
        """点击空白处隐藏注释"""
        if event.inaxes == ax and not hasattr(event, 'ind'):
            annot.set_visible(False)
            fig.canvas.draw_idle()

    fig.canvas.mpl_connect('pick_event', on_pick)
    fig.canvas.mpl_connect('button_press_event', on_click)

    return fig


def linked_plots(plots_data: List[Tuple[np.ndarray, np.ndarray]],
                 link_type: str = 'x',
                 figsize: Tuple[float, float] = (12, 8),
                 titles: Optional[List[str]] = None) -> plt.Figure:
    """联动绑图

    创建多个子图，它们的轴范围联动变化。

    Parameters
    ----------
    plots_data : list of tuple
        每个元素为 (x, y) 数据对
    link_type : str, optional
        联动类型: 'x' 仅x轴联动, 'y' 仅y轴联动, 'both' 双轴联动
    figsize : tuple, optional
        图形尺寸
    titles : list of str, optional
        每个子图的标题

    Returns
    -------
    matplotlib.figure.Figure
        图形对象
    """
    n = len(plots_data)
    fig, axes = plt.subplots(n, 1, figsize=figsize, squeeze=False)
    axes = axes.flatten()

    # 绑制每个子图
    for i, (x, y) in enumerate(plots_data):
        axes[i].plot(x, y, lw=1.5)
        if titles and i < len(titles):
            axes[i].set_title(titles[i])
        axes[i].grid(True, alpha=0.3)

    # 设置轴联动
    if n > 1:
        share_x = link_type in ('x', 'both')
        share_y = link_type in ('y', 'both')
        if share_x:
            for i in range(1, n):
                axes[i].sharex(axes[0])
        if share_y:
            for i in range(1, n):
                axes[i].sharey(axes[0])

    fig.tight_layout()
    return fig


def crosshair_plot(x: np.ndarray, y: np.ndarray,
                   figsize: Tuple[float, float] = (10, 7),
                   title: str = '十字准线绑图',
                   line_color: str = 'red',
                   line_alpha: float = 0.5) -> plt.Figure:
    """带十字准线的绑图

    鼠标移动时显示十字准线和坐标值。

    Parameters
    ----------
    x : np.ndarray
        x 数据
    y : np.ndarray
        y 数据
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题
    line_color : str, optional
        准线颜色
    line_alpha : float, optional
        准线透明度

    Returns
    -------
    matplotlib.figure.Figure
        图形对象
    """
    fig, ax = plt.subplots(figsize=figsize)
    ax.plot(x, y, lw=1.5)
    ax.set_title(title)
    ax.grid(True, alpha=0.3)

    # 创建十字准线
    hline = ax.axhline(y=0, color=line_color, alpha=line_alpha, lw=0.8, visible=False)
    vline = ax.axvline(x=0, color=line_color, alpha=line_alpha, lw=0.8, visible=False)

    # 坐标文本
    coord_text = ax.text(0.02, 0.98, '', transform=ax.transAxes,
                         va='top', ha='left', fontsize=9,
                         bbox=dict(boxstyle='round,pad=0.3', fc='white', alpha=0.8))

    def on_move(event: MouseEvent):
        """鼠标移动事件处理"""
        if event.inaxes != ax:
            hline.set_visible(False)
            vline.set_visible(False)
            coord_text.set_text('')
            fig.canvas.draw_idle()
            return

        hline.set_ydata([event.ydata, event.ydata])
        vline.set_xdata([event.xdata, event.xdata])
        hline.set_visible(True)
        vline.set_visible(True)
        coord_text.set_text(f'x={event.xdata:.4f}\ny={event.ydata:.4f}')
        fig.canvas.draw_idle()

    fig.canvas.mpl_connect('motion_notify_event', on_move)
    return fig


def zoom_plot(x: np.ndarray, y: np.ndarray,
              zoom_factor: float = 2.0,
              figsize: Tuple[float, float] = (10, 7),
              title: str = '可缩放绑图') -> plt.Figure:
    """可缩放绑图

    使用鼠标滚轮缩放图形，以鼠标位置为中心。

    Parameters
    ----------
    x : np.ndarray
        x 数据
    y : np.ndarray
        y 数据
    zoom_factor : float, optional
        每次滚轮的缩放倍率，默认 2.0
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题

    Returns
    -------
    matplotlib.figure.Figure
        图形对象
    """
    fig, ax = plt.subplots(figsize=figsize)
    ax.plot(x, y, lw=1.5)
    ax.set_title(title)
    ax.grid(True, alpha=0.3)

    def on_scroll(event):
        """鼠标滚轮缩放处理"""
        if event.inaxes != ax:
            return

        # 获取当前轴范围
        xlim = ax.get_xlim()
        ylim = ax.get_ylim()

        # 计算缩放比例
        if event.button == 'up':
            scale = 1.0 / zoom_factor
        elif event.button == 'down':
            scale = zoom_factor
        else:
            return

        # 以鼠标位置为中心缩放
        xdata, ydata = event.xdata, event.ydata
        new_width = (xlim[1] - xlim[0]) * scale
        new_height = (ylim[1] - ylim[0]) * scale

        # 计算新的轴范围，保持鼠标位置不变
        rel_x = (xdata - xlim[0]) / (xlim[1] - xlim[0])
        rel_y = (ydata - ylim[0]) / (ylim[1] - ylim[0])

        ax.set_xlim([xdata - new_width * rel_x, xdata + new_width * (1 - rel_x)])
        ax.set_ylim([ydata - new_height * rel_y, ydata + new_height * (1 - rel_y)])
        fig.canvas.draw_idle()

    fig.canvas.mpl_connect('scroll_event', on_scroll)
    return fig


def pan_plot(x: np.ndarray, y: np.ndarray,
             figsize: Tuple[float, float] = (10, 7),
             title: str = '可平移绑图') -> plt.Figure:
    """可平移绑图

    按住鼠标左键拖动以平移视图。

    Parameters
    ----------
    x : np.ndarray
        x 数据
    y : np.ndarray
        y 数据
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题

    Returns
    -------
    matplotlib.figure.Figure
        图形对象
    """
    fig, ax = plt.subplots(figsize=figsize)
    ax.plot(x, y, lw=1.5)
    ax.set_title(title)
    ax.grid(True, alpha=0.3)

    # 平移状态
    pan_state = {'active': False, 'start_x': None, 'start_y': None,
                 'xlim': None, 'ylim': None}

    def on_press(event):
        """鼠标按下：记录起始位置"""
        if event.inaxes != ax or event.button != 1:
            return
        pan_state['active'] = True
        pan_state['start_x'] = event.xdata
        pan_state['start_y'] = event.ydata
        pan_state['xlim'] = ax.get_xlim()
        pan_state['ylim'] = ax.get_ylim()

    def on_release(event):
        """鼠标释放：结束平移"""
        pan_state['active'] = False

    def on_motion(event):
        """鼠标移动：执行平移"""
        if not pan_state['active'] or event.inaxes != ax:
            return
        dx = pan_state['start_x'] - event.xdata
        dy = pan_state['start_y'] - event.ydata
        ax.set_xlim(pan_state['xlim'][0] + dx, pan_state['xlim'][1] + dx)
        ax.set_ylim(pan_state['ylim'][0] + dy, pan_state['ylim'][1] + dy)
        fig.canvas.draw_idle()

    fig.canvas.mpl_connect('button_press_event', on_press)
    fig.canvas.mpl_connect('button_release_event', on_release)
    fig.canvas.mpl_connect('motion_notify_event', on_motion)
    return fig


def data_cursor(ax: plt.Axes, x: np.ndarray, y: np.ndarray,
                formatter: Optional[Callable] = None,
                snap: bool = True,
                color: str = 'red',
                marker_size: float = 8) -> Dict[str, Any]:
    """数据游标

    在绑图上添加数据游标，鼠标悬停时自动吸附到最近的数据点并显示信息。

    Parameters
    ----------
    ax : matplotlib.axes.Axes
        目标坐标轴
    x : np.ndarray
        x 数据
    y : np.ndarray
        y 数据
    formatter : callable, optional
        自定义格式化函数，签名为 formatter(xi, yi, idx) -> str
    snap : bool, optional
        是否吸附到最近数据点，默认 True
    color : str, optional
        游标颜色，默认 'red'
    marker_size : float, optional
        标记大小，默认 8

    Returns
    -------
    dict
        包含游标组件的字典: {'marker': ..., 'annotation': ..., 'disconnect': callable}

    Examples
    --------
    >>> fig, ax = plt.subplots()
    >>> ax.plot(x, y)
    >>> cursor = data_cursor(ax, x, y)
    >>> plt.show()
    """
    fig = ax.get_figure()

    # 创建标记点
    marker, = ax.plot([], [], 'o', color=color, markersize=marker_size,
                      visible=False, zorder=10)

    # 创建注释框
    annot = ax.annotate("", xy=(0, 0), xytext=(20, 20),
                        textcoords="offset points",
                        bbox=dict(boxstyle="round,pad=0.4", fc="lightyellow",
                                  ec=color, alpha=0.9),
                        arrowprops=dict(arrowstyle="->", color=color),
                        fontsize=9, visible=False)

    def _find_nearest(xval: float) -> int:
        """找到最近的数据点索引"""
        idx = np.argmin(np.abs(x - xval))
        return idx

    def on_move(event):
        """鼠标移动事件"""
        if event.inaxes != ax:
            marker.set_visible(False)
            annot.set_visible(False)
            fig.canvas.draw_idle()
            return

        if snap:
            idx = _find_nearest(event.xdata)
            xi, yi = x[idx], y[idx]
        else:
            xi, yi = event.xdata, event.ydata
            idx = _find_nearest(xi)

        marker.set_data([xi], [yi])
        marker.set_visible(True)

        # 格式化文本
        if formatter is not None:
            text = formatter(xi, yi, idx)
        else:
            text = f"x: {xi:.4f}\ny: {yi:.4f}\nidx: {idx}"

        annot.xy = (xi, yi)
        annot.set_text(text)
        annot.set_visible(True)
        fig.canvas.draw_idle()

    cid = fig.canvas.mpl_connect('motion_notify_event', on_move)

    def disconnect():
        """断开事件连接"""
        fig.canvas.mpl_disconnect(cid)
        marker.set_visible(False)
        annot.set_visible(False)

    return {
        'marker': marker,
        'annotation': annot,
        'disconnect': disconnect
    }
