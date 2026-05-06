"""HaLa 可视化 - 动画

提供基于 matplotlib.animation 的动画功能，支持线条动画、散点动画、
3D 曲面动画、热力图动画、轨迹动画、相图动画、波动动画等，
并提供动画构建器和保存工具。
"""

import numpy as np
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation
from mpl_toolkits.mplot3d import Axes3D
from typing import Optional, Callable, List, Tuple, Any, Dict


def animate_line(x: np.ndarray, y_func: Callable[[int], np.ndarray],
                 frames: int = 100, interval: int = 50,
                 figsize: Tuple[float, float] = (10, 6),
                 title: str = '线条动画',
                 xlabel: str = 'x', ylabel: str = 'y',
                 xlim: Optional[Tuple[float, float]] = None,
                 ylim: Optional[Tuple[float, float]] = None,
                 **kwargs) -> FuncAnimation:
    """线条动画

    根据帧函数动态更新线条数据。

    Parameters
    ----------
    x : np.ndarray
        x 轴数据（固定不变）
    y_func : callable
        帧函数，签名为 y_func(frame_index) -> np.ndarray，返回每帧的 y 数据
    frames : int, optional
        总帧数，默认 100
    interval : int, optional
        帧间隔（毫秒），默认 50
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题
    xlabel : str, optional
        x 轴标签
    ylabel : str, optional
        y 轴标签
    xlim : tuple, optional
        x 轴范围，None 则自动
    ylim : tuple, optional
        y 轴范围，None 则自动
    **kwargs
        传递给 ax.plot 的额外参数

    Returns
    -------
    FuncAnimation
        动画对象

    Examples
    --------
    >>> x = np.linspace(0, 2*np.pi, 200)
    >>> anim = animate_line(x, lambda f: np.sin(x + f*0.1), frames=200)
    >>> plt.show()
    """
    fig, ax = plt.subplots(figsize=figsize)
    ax.set_title(title)
    ax.set_xlabel(xlabel)
    ax.set_ylabel(ylabel)

    # 初始绘制
    y0 = y_func(0)
    line, = ax.plot(x, y0, **kwargs)

    if xlim is not None:
        ax.set_xlim(xlim)
    else:
        ax.set_xlim(x.min(), x.max())

    if ylim is not None:
        ax.set_ylim(ylim)

    ax.grid(True, alpha=0.3)

    def init():
        """初始化函数"""
        line.set_ydata(y_func(0))
        return (line,)

    def update(frame):
        """更新函数"""
        y = y_func(frame)
        line.set_ydata(y)
        # 自动调整 y 轴范围
        if ylim is None:
            ymin, ymax = y.min(), y.max()
            margin = (ymax - ymin) * 0.1 + 1e-10
            ax.set_ylim(ymin - margin, ymax + margin)
        return (line,)

    anim = FuncAnimation(fig, update, init_func=init,
                         frames=frames, interval=interval, blit=False)
    return anim


def animate_scatter(xy_func: Callable[[int], Tuple[np.ndarray, np.ndarray]],
                    frames: int = 100, interval: int = 50,
                    figsize: Tuple[float, float] = (8, 8),
                    title: str = '散点动画',
                    xlim: Optional[Tuple[float, float]] = None,
                    ylim: Optional[Tuple[float, float]] = None,
                    **kwargs) -> FuncAnimation:
    """散点动画

    根据帧函数动态更新散点位置。

    Parameters
    ----------
    xy_func : callable
        帧函数，签名为 xy_func(frame_index) -> (x_array, y_array)
    frames : int, optional
        总帧数
    interval : int, optional
        帧间隔（毫秒）
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题
    xlim : tuple, optional
        x 轴范围
    ylim : tuple, optional
        y 轴范围
    **kwargs
        传递给 ax.scatter 的额外参数

    Returns
    -------
    FuncAnimation
        动画对象
    """
    fig, ax = plt.subplots(figsize=figsize)
    ax.set_title(title)

    # 初始散点
    x0, y0 = xy_func(0)
    scatter = ax.scatter(x0, y0, **kwargs)

    if xlim:
        ax.set_xlim(xlim)
    if ylim:
        ax.set_ylim(ylim)
    ax.grid(True, alpha=0.3)

    def update(frame):
        """更新散点位置"""
        x, y = xy_func(frame)
        scatter.set_offsets(np.column_stack([x, y]))
        # 自动调整范围
        if xlim is None:
            margin_x = (x.max() - x.min()) * 0.1 + 1e-10
            ax.set_xlim(x.min() - margin_x, x.max() + margin_x)
        if ylim is None:
            margin_y = (y.max() - y.min()) * 0.1 + 1e-10
            ax.set_ylim(y.min() - margin_y, y.max() + margin_y)
        return (scatter,)

    anim = FuncAnimation(fig, update, frames=frames,
                         interval=interval, blit=False)
    return anim


def animate_surface(x: np.ndarray, y: np.ndarray,
                    z_func: Callable[[np.ndarray, np.ndarray, int], np.ndarray],
                    frames: int = 60, interval: int = 100,
                    figsize: Tuple[float, float] = (10, 8),
                    title: str = '3D曲面动画',
                    cmap: str = 'viridis') -> FuncAnimation:
    """3D 曲面动画

    动态更新 3D 曲面数据。

    Parameters
    ----------
    x : np.ndarray
        x 网格坐标（2D）
    y : np.ndarray
        y 网格坐标（2D）
    z_func : callable
        帧函数，签名为 z_func(X, Y, frame) -> Z
    frames : int, optional
        总帧数
    interval : int, optional
        帧间隔（毫秒）
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题
    cmap : str, optional
        颜色映射

    Returns
    -------
    FuncAnimation
        动画对象
    """
    fig = plt.figure(figsize=figsize)
    ax = fig.add_subplot(111, projection='3d')
    ax.set_title(title)

    # 初始曲面
    z0 = z_func(x, y, 0)
    surf_container = [ax.plot_surface(x, y, z0, cmap=cmap, alpha=0.8)]

    def update(frame):
        """更新曲面"""
        # 移除旧曲面
        surf_container[0].remove()
        z = z_func(x, y, frame)
        surf_container[0] = ax.plot_surface(x, y, z, cmap=cmap, alpha=0.8)
        return []

    anim = FuncAnimation(fig, update, frames=frames,
                         interval=interval, blit=False)
    return anim


def animate_heatmap(data_func: Callable[[int], np.ndarray],
                    frames: int = 60, interval: int = 100,
                    figsize: Tuple[float, float] = (8, 6),
                    title: str = '热力图动画',
                    cmap: str = 'hot',
                    vmin: Optional[float] = None,
                    vmax: Optional[float] = None) -> FuncAnimation:
    """热力图动画

    动态更新热力图数据。

    Parameters
    ----------
    data_func : callable
        帧函数，签名为 data_func(frame) -> 2D np.ndarray
    frames : int, optional
        总帧数
    interval : int, optional
        帧间隔（毫秒）
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题
    cmap : str, optional
        颜色映射
    vmin : float, optional
        颜色最小值
    vmax : float, optional
        颜色最大值

    Returns
    -------
    FuncAnimation
        动画对象
    """
    fig, ax = plt.subplots(figsize=figsize)
    ax.set_title(title)

    data0 = data_func(0)
    im = ax.imshow(data0, cmap=cmap, vmin=vmin, vmax=vmax,
                   aspect='auto', interpolation='nearest')
    fig.colorbar(im, ax=ax)

    def update(frame):
        """更新热力图数据"""
        data = data_func(frame)
        im.set_data(data)
        if vmin is None or vmax is None:
            im.set_clim(data.min(), data.max())
        return (im,)

    anim = FuncAnimation(fig, update, frames=frames,
                         interval=interval, blit=False)
    return anim


def animate_trajectory(trajectory: np.ndarray, interval: int = 50,
                       figsize: Tuple[float, float] = (8, 8),
                       title: str = '轨迹动画',
                       trail_length: int = 20,
                       color: str = 'blue') -> FuncAnimation:
    """轨迹动画

    逐步绘制轨迹路径，带有拖尾效果。

    Parameters
    ----------
    trajectory : np.ndarray
        轨迹数据，形状为 (N, 2)，每行为 (x, y)
    interval : int, optional
        帧间隔（毫秒）
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题
    trail_length : int, optional
        拖尾长度（帧数）
    color : str, optional
        轨迹颜色

    Returns
    -------
    FuncAnimation
        动画对象
    """
    fig, ax = plt.subplots(figsize=figsize)
    ax.set_title(title)

    # 设置坐标范围
    margin = 0.1
    x_range = trajectory[:, 0].max() - trajectory[:, 0].min()
    y_range = trajectory[:, 1].max() - trajectory[:, 1].min()
    ax.set_xlim(trajectory[:, 0].min() - margin * x_range,
                trajectory[:, 0].max() + margin * x_range)
    ax.set_ylim(trajectory[:, 1].min() - margin * y_range,
                trajectory[:, 1].max() + margin * y_range)
    ax.grid(True, alpha=0.3)

    # 完整轨迹（淡色）
    ax.plot(trajectory[:, 0], trajectory[:, 1], color=color, alpha=0.15, lw=0.5)

    # 动态线条和点
    trail_line, = ax.plot([], [], color=color, lw=2, alpha=0.6)
    point, = ax.plot([], [], 'o', color=color, markersize=8)

    def update(frame):
        """更新轨迹"""
        start = max(0, frame - trail_length)
        trail_line.set_data(trajectory[start:frame+1, 0],
                            trajectory[start:frame+1, 1])
        point.set_data([trajectory[frame, 0]], [trajectory[frame, 1]])
        return trail_line, point

    anim = FuncAnimation(fig, update, frames=len(trajectory),
                         interval=interval, blit=True)
    return anim


def animate_phase_portrait(trajectories: List[np.ndarray],
                           interval: int = 50,
                           figsize: Tuple[float, float] = (8, 8),
                           title: str = '相图动画',
                           colors: Optional[List[str]] = None) -> FuncAnimation:
    """相图动画

    同时动画显示多条相空间轨迹。

    Parameters
    ----------
    trajectories : list of np.ndarray
        轨迹列表，每个元素形状为 (N, 2)
    interval : int, optional
        帧间隔（毫秒）
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题
    colors : list of str, optional
        每条轨迹的颜色

    Returns
    -------
    FuncAnimation
        动画对象
    """
    fig, ax = plt.subplots(figsize=figsize)
    ax.set_title(title)
    ax.set_xlabel('x')
    ax.set_ylabel('dx/dt')
    ax.grid(True, alpha=0.3)

    # 默认颜色
    if colors is None:
        cmap = plt.cm.get_cmap('tab10')
        colors = [cmap(i / max(len(trajectories) - 1, 1))
                  for i in range(len(trajectories))]

    # 计算全局范围
    all_x = np.concatenate([t[:, 0] for t in trajectories])
    all_y = np.concatenate([t[:, 1] for t in trajectories])
    margin = 0.1
    ax.set_xlim(all_x.min() - margin * np.ptp(all_x),
                all_x.max() + margin * np.ptp(all_x))
    ax.set_ylim(all_y.min() - margin * np.ptp(all_y),
                all_y.max() + margin * np.ptp(all_y))

    # 创建线条和点
    lines = []
    points = []
    for i, traj in enumerate(trajectories):
        line, = ax.plot([], [], color=colors[i], lw=1.5, alpha=0.7)
        pt, = ax.plot([], [], 'o', color=colors[i], markersize=6)
        lines.append(line)
        points.append(pt)

    max_frames = max(len(t) for t in trajectories)

    def update(frame):
        """更新所有轨迹"""
        artists = []
        for i, traj in enumerate(trajectories):
            idx = min(frame, len(traj) - 1)
            lines[i].set_data(traj[:idx+1, 0], traj[:idx+1, 1])
            points[i].set_data([traj[idx, 0]], [traj[idx, 1]])
            artists.extend([lines[i], points[i]])
        return artists

    anim = FuncAnimation(fig, update, frames=max_frames,
                         interval=interval, blit=True)
    return anim


def animate_wave(x: np.ndarray,
                 wave_func: Callable[[np.ndarray, int], np.ndarray],
                 frames: int = 200, interval: int = 30,
                 figsize: Tuple[float, float] = (12, 5),
                 title: str = '波动动画',
                 ylim: Optional[Tuple[float, float]] = None,
                 fill: bool = False,
                 fill_alpha: float = 0.2) -> FuncAnimation:
    """波动动画

    适用于波动方程、行波、驻波等的可视化。

    Parameters
    ----------
    x : np.ndarray
        空间坐标
    wave_func : callable
        波函数，签名为 wave_func(x, frame) -> y
    frames : int, optional
        总帧数
    interval : int, optional
        帧间隔（毫秒）
    figsize : tuple, optional
        图形尺寸
    title : str, optional
        图形标题
    ylim : tuple, optional
        y 轴范围
    fill : bool, optional
        是否填充波形下方区域
    fill_alpha : float, optional
        填充透明度

    Returns
    -------
    FuncAnimation
        动画对象
    """
    fig, ax = plt.subplots(figsize=figsize)
    ax.set_title(title)
    ax.set_xlabel('x')
    ax.set_ylabel('振幅')
    ax.set_xlim(x.min(), x.max())
    if ylim:
        ax.set_ylim(ylim)
    ax.grid(True, alpha=0.3)

    y0 = wave_func(x, 0)
    line, = ax.plot(x, y0, lw=2, color='steelblue')

    # 可选填充
    fill_collection = None
    if fill:
        fill_collection = ax.fill_between(x, y0, alpha=fill_alpha, color='steelblue')

    def update(frame):
        """更新波形"""
        nonlocal fill_collection
        y = wave_func(x, frame)
        line.set_ydata(y)

        if fill and fill_collection is not None:
            fill_collection.remove()
            fill_collection = ax.fill_between(x, y, alpha=fill_alpha, color='steelblue')

        if ylim is None:
            ymin, ymax = y.min(), y.max()
            m = (ymax - ymin) * 0.15 + 1e-10
            ax.set_ylim(ymin - m, ymax + m)

        return (line,)

    anim = FuncAnimation(fig, update, frames=frames,
                         interval=interval, blit=False)
    return anim


def save_animation(anim: FuncAnimation, filename: str,
                   fps: int = 30, dpi: int = 100,
                   writer: Optional[str] = None) -> None:
    """保存动画到文件

    支持 mp4、gif、html 等格式。

    Parameters
    ----------
    anim : FuncAnimation
        动画对象
    filename : str
        输出文件名，根据扩展名自动选择 writer
    fps : int, optional
        帧率，默认 30
    dpi : int, optional
        分辨率，默认 100
    writer : str, optional
        指定 writer，None 则根据扩展名自动选择

    Examples
    --------
    >>> save_animation(anim, 'wave.mp4', fps=30)
    >>> save_animation(anim, 'wave.gif', fps=15)
    """
    if writer is None:
        ext = filename.rsplit('.', 1)[-1].lower()
        writer_map = {
            'mp4': 'ffmpeg',
            'avi': 'ffmpeg',
            'mov': 'ffmpeg',
            'gif': 'pillow',
            'html': 'html',
        }
        writer = writer_map.get(ext, 'ffmpeg')

    anim.save(filename, writer=writer, fps=fps, dpi=dpi)


class AnimationBuilder:
    """动画构建器

    提供链式 API 来构建复杂动画，支持多个动画元素的组合。

    Parameters
    ----------
    fig : matplotlib.figure.Figure, optional
        图形对象，None 则自动创建
    ax : matplotlib.axes.Axes, optional
        坐标轴对象，None 则自动创建

    Examples
    --------
    >>> builder = AnimationBuilder()
    >>> builder.add_artist(lambda ax, f: ax.plot(x, np.sin(x + f*0.1)))
    >>> builder.set_init(lambda ax: ax.set_xlim(0, 2*np.pi))
    >>> anim = builder.build(frames=100, interval=50)
    >>> plt.show()
    """

    def __init__(self, fig: Optional[plt.Figure] = None,
                 ax: Optional[plt.Axes] = None,
                 figsize: Tuple[float, float] = (10, 6)):
        """初始化动画构建器

        Parameters
        ----------
        fig : Figure, optional
            图形对象
        ax : Axes, optional
            坐标轴对象
        figsize : tuple, optional
            图形尺寸（仅在自动创建时使用）
        """
        if fig is None or ax is None:
            self.fig, self.ax = plt.subplots(figsize=figsize)
        else:
            self.fig = fig
            self.ax = ax

        # 动画元素函数列表
        self._artist_funcs: List[Callable] = []
        # 初始化函数
        self._init_func: Optional[Callable] = None
        # 标题模板
        self._title_template: Optional[str] = None
        # 额外配置
        self._config: Dict[str, Any] = {}

    def add_artist(self, artist_func: Callable) -> 'AnimationBuilder':
        """添加动画元素

        Parameters
        ----------
        artist_func : callable
            动画元素函数，签名为 artist_func(ax, frame) -> artist 或 list of artists
            每帧调用此函数来更新图形元素

        Returns
        -------
        AnimationBuilder
            返回自身以支持链式调用
        """
        self._artist_funcs.append(artist_func)
        return self

    def set_init(self, init_func: Callable) -> 'AnimationBuilder':
        """设置初始化函数

        Parameters
        ----------
        init_func : callable
            初始化函数，签名为 init_func(ax)
            在动画开始前调用一次

        Returns
        -------
        AnimationBuilder
            返回自身以支持链式调用
        """
        self._init_func = init_func
        return self

    def set_title_template(self, template: str) -> 'AnimationBuilder':
        """设置标题模板

        Parameters
        ----------
        template : str
            标题模板字符串，使用 {frame} 作为帧号占位符

        Returns
        -------
        AnimationBuilder
            返回自身以支持链式调用
        """
        self._title_template = template
        return self

    def set_config(self, **kwargs) -> 'AnimationBuilder':
        """设置额外配置

        Parameters
        ----------
        **kwargs
            配置参数，如 xlabel, ylabel, xlim, ylim, grid 等

        Returns
        -------
        AnimationBuilder
            返回自身以支持链式调用
        """
        self._config.update(kwargs)
        return self

    def build(self, frames: int = 100, interval: int = 50,
              blit: bool = False, repeat: bool = True) -> FuncAnimation:
        """构建动画

        Parameters
        ----------
        frames : int, optional
            总帧数
        interval : int, optional
            帧间隔（毫秒）
        blit : bool, optional
            是否使用 blitting 加速
        repeat : bool, optional
            是否循环播放

        Returns
        -------
        FuncAnimation
            构建好的动画对象
        """
        # 应用配置
        if 'xlabel' in self._config:
            self.ax.set_xlabel(self._config['xlabel'])
        if 'ylabel' in self._config:
            self.ax.set_ylabel(self._config['ylabel'])
        if 'xlim' in self._config:
            self.ax.set_xlim(self._config['xlim'])
        if 'ylim' in self._config:
            self.ax.set_ylim(self._config['ylim'])
        if self._config.get('grid', False):
            self.ax.grid(True, alpha=0.3)

        def init():
            """动画初始化"""
            if self._init_func is not None:
                self._init_func(self.ax)
            return []

        def update(frame):
            """动画更新"""
            # 清除上一帧的内容（保留坐标轴设置）
            self.ax.cla()
            # 重新应用配置
            if 'xlabel' in self._config:
                self.ax.set_xlabel(self._config['xlabel'])
            if 'ylabel' in self._config:
                self.ax.set_ylabel(self._config['ylabel'])
            if 'xlim' in self._config:
                self.ax.set_xlim(self._config['xlim'])
            if 'ylim' in self._config:
                self.ax.set_ylim(self._config['ylim'])
            if self._config.get('grid', False):
                self.ax.grid(True, alpha=0.3)

            # 更新标题
            if self._title_template:
                self.ax.set_title(self._title_template.format(frame=frame))

            # 调用所有动画元素函数
            artists = []
            for func in self._artist_funcs:
                result = func(self.ax, frame)
                if result is not None:
                    if isinstance(result, (list, tuple)):
                        artists.extend(result)
                    else:
                        artists.append(result)
            return artists

        anim = FuncAnimation(self.fig, update, init_func=init,
                             frames=frames, interval=interval,
                             blit=blit, repeat=repeat)
        return anim
