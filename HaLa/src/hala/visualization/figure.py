"""
HaLa 图形管理模块

提供图形创建、布局、保存等功能。
"""

from typing import Union, List, Optional, Any, Tuple, Literal
import matplotlib.pyplot as plt
from matplotlib.figure import Figure
from matplotlib.axes import Axes


def figure(
    num: Optional[Union[int, str]] = None,
    figsize: Optional[Tuple[float, float]] = None,
    dpi: Optional[float] = None,
    facecolor: Optional[str] = None,
    edgecolor: Optional[str] = None,
    **kwargs
) -> Figure:
    """
    创建新图形

    Args:
        num: 图形编号或名称
        figsize: 图形大小 (宽, 高)，单位英寸
        dpi: 分辨率
        facecolor: 背景色
        edgecolor: 边框色
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Figure 对象

    Examples:
        >>> fig = figure(figsize=(10, 6))
        >>> fig = figure(1, figsize=(8, 8), dpi=150)
    """
    return plt.figure(
        num=num, figsize=figsize, dpi=dpi,
        facecolor=facecolor, edgecolor=edgecolor, **kwargs
    )


def subplot(
    *args,
    **kwargs
) -> Axes:
    """
    创建子图

    Args:
        *args: 子图位置，支持以下格式：
            - subplot(nrows, ncols, index)
            - subplot(pos) 其中 pos 是三位数如 221
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Axes 对象

    Examples:
        >>> subplot(2, 2, 1)  # 2x2 网格的第1个
        >>> subplot(221)      # 同上
    """
    return plt.subplot(*args, **kwargs)


def subplots(
    nrows: int = 1,
    ncols: int = 1,
    *,
    sharex: Union[bool, str] = False,
    sharey: Union[bool, str] = False,
    squeeze: bool = True,
    figsize: Optional[Tuple[float, float]] = None,
    dpi: Optional[float] = None,
    **kwargs
) -> Tuple[Figure, Any]:
    """
    创建图形和子图网格

    Args:
        nrows: 行数
        ncols: 列数
        sharex: 共享 x 轴
        sharey: 共享 y 轴
        squeeze: 是否压缩单元素数组
        figsize: 图形大小
        dpi: 分辨率
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        (Figure, Axes 或 Axes 数组)

    Examples:
        >>> fig, ax = subplots()
        >>> fig, axes = subplots(2, 3, figsize=(12, 8))
        >>> fig, (ax1, ax2) = subplots(1, 2, sharex=True)
    """
    return plt.subplots(
        nrows, ncols, sharex=sharex, sharey=sharey,
        squeeze=squeeze, figsize=figsize, dpi=dpi, **kwargs
    )


def show(block: Optional[bool] = None):
    """
    显示所有图形

    Args:
        block: 是否阻塞执行

    Examples:
        >>> plot(x, y)
        >>> show()
    """
    plt.show(block=block)


def savefig(
    fname: str,
    dpi: Optional[float] = None,
    format: Optional[str] = None,
    transparent: bool = False,
    bbox_inches: Optional[str] = 'tight',
    pad_inches: float = 0.1,
    **kwargs
):
    """
    保存图形到文件

    Args:
        fname: 文件名（支持 png, pdf, svg, eps 等）
        dpi: 分辨率
        format: 文件格式（从文件名自动推断）
        transparent: 透明背景
        bbox_inches: 边界框 ('tight' 自动裁剪)
        pad_inches: 边距
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> plot(x, y)
        >>> savefig('figure.png', dpi=300)
        >>> savefig('figure.pdf')
    """
    plt.savefig(
        fname, dpi=dpi, format=format, transparent=transparent,
        bbox_inches=bbox_inches, pad_inches=pad_inches, **kwargs
    )


def close(fig: Optional[Union[Figure, int, str, Literal['all']]] = None):
    """
    关闭图形

    Args:
        fig: 要关闭的图形，可以是：
            - Figure 对象
            - 图形编号
            - 图形名称
            - 'all' 关闭所有
            - None 关闭当前图形

    Examples:
        >>> close()       # 关闭当前图形
        >>> close('all')  # 关闭所有图形
        >>> close(1)      # 关闭图形 1
    """
    plt.close(fig)


def title(
    label: str,
    fontsize: Optional[float] = None,
    fontweight: Optional[str] = None,
    loc: str = 'center',
    pad: Optional[float] = None,
    **kwargs
):
    """
    设置标题

    Args:
        label: 标题文本
        fontsize: 字体大小
        fontweight: 字体粗细 ('normal', 'bold', etc.)
        loc: 位置 ('center', 'left', 'right')
        pad: 与图形的间距
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> title('My Plot')
        >>> title('My Plot', fontsize=16, fontweight='bold')
    """
    plt.title(label, fontsize=fontsize, fontweight=fontweight, loc=loc, pad=pad, **kwargs)


def xlabel(
    label: str,
    fontsize: Optional[float] = None,
    **kwargs
):
    """
    设置 x 轴标签

    Args:
        label: 标签文本
        fontsize: 字体大小
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> xlabel('Time (s)')
    """
    plt.xlabel(label, fontsize=fontsize, **kwargs)


def ylabel(
    label: str,
    fontsize: Optional[float] = None,
    **kwargs
):
    """
    设置 y 轴标签

    Args:
        label: 标签文本
        fontsize: 字体大小
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> ylabel('Amplitude')
    """
    plt.ylabel(label, fontsize=fontsize, **kwargs)


def zlabel(
    label: str,
    fontsize: Optional[float] = None,
    **kwargs
):
    """
    设置 z 轴标签（3D 图形）

    Args:
        label: 标签文本
        fontsize: 字体大小
        **kwargs: 传递给 matplotlib 的其他参数
    """
    ax = plt.gca()
    if hasattr(ax, 'set_zlabel'):
        ax.set_zlabel(label, fontsize=fontsize, **kwargs)
    else:
        raise ValueError("当前坐标轴不是 3D 坐标轴")


def legend(
    *args,
    loc: Optional[Union[str, int]] = None,
    fontsize: Optional[float] = None,
    frameon: Optional[bool] = None,
    title: Optional[str] = None,
    **kwargs
):
    """
    显示图例

    Args:
        *args: 标签列表（可选）
        loc: 位置 ('best', 'upper right', 'lower left', etc.)
        fontsize: 字体大小
        frameon: 是否显示边框
        title: 图例标题
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> plot(x, y1, label='sin')
        >>> plot(x, y2, label='cos')
        >>> legend()
        >>> legend(['sin', 'cos'], loc='upper right')
    """
    plt.legend(*args, loc=loc, fontsize=fontsize, frameon=frameon, title=title, **kwargs)


def grid(
    visible: Optional[bool] = None,
    which: str = 'major',
    axis: str = 'both',
    **kwargs
):
    """
    显示/隐藏网格

    Args:
        visible: 是否显示
        which: 'major', 'minor', 'both'
        axis: 'both', 'x', 'y'
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> grid()
        >>> grid(True, linestyle='--', alpha=0.5)
    """
    plt.grid(visible=visible, which=which, axis=axis, **kwargs)


def axis(
    option: Optional[Union[str, List[float]]] = None
) -> Tuple[float, float, float, float]:
    """
    设置/获取坐标轴范围

    Args:
        option: 可以是：
            - None: 返回当前范围
            - [xmin, xmax, ymin, ymax]: 设置范围
            - 'equal': 等比例
            - 'scaled': 缩放
            - 'tight': 紧凑
            - 'auto': 自动
            - 'off': 隐藏坐标轴
            - 'on': 显示坐标轴

    Returns:
        (xmin, xmax, ymin, ymax)

    Examples:
        >>> axis([0, 10, -1, 1])
        >>> axis('equal')
    """
    return plt.axis(option)


def xlim(
    left: Optional[float] = None,
    right: Optional[float] = None,
    **kwargs
) -> Tuple[float, float]:
    """
    设置/获取 x 轴范围

    Args:
        left: 左边界
        right: 右边界

    Returns:
        (left, right)

    Examples:
        >>> xlim(0, 10)
        >>> xlim()  # 获取当前范围
    """
    return plt.xlim(left, right, **kwargs)


def ylim(
    bottom: Optional[float] = None,
    top: Optional[float] = None,
    **kwargs
) -> Tuple[float, float]:
    """
    设置/获取 y 轴范围

    Args:
        bottom: 下边界
        top: 上边界

    Returns:
        (bottom, top)

    Examples:
        >>> ylim(-1, 1)
    """
    return plt.ylim(bottom, top, **kwargs)


def zlim(
    bottom: Optional[float] = None,
    top: Optional[float] = None
) -> Tuple[float, float]:
    """
    设置/获取 z 轴范围（3D 图形）

    Args:
        bottom: 下边界
        top: 上边界

    Returns:
        (bottom, top)
    """
    ax = plt.gca()
    if hasattr(ax, 'set_zlim'):
        if bottom is not None or top is not None:
            ax.set_zlim(bottom, top)
        return ax.get_zlim()
    else:
        raise ValueError("当前坐标轴不是 3D 坐标轴")


def xticks(
    ticks: Optional[List] = None,
    labels: Optional[List[str]] = None,
    **kwargs
):
    """
    设置 x 轴刻度

    Args:
        ticks: 刻度位置
        labels: 刻度标签
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> xticks([0, 1, 2, 3])
        >>> xticks([0, 1, 2], ['a', 'b', 'c'])
    """
    return plt.xticks(ticks, labels, **kwargs)


def yticks(
    ticks: Optional[List] = None,
    labels: Optional[List[str]] = None,
    **kwargs
):
    """
    设置 y 轴刻度

    Args:
        ticks: 刻度位置
        labels: 刻度标签
        **kwargs: 传递给 matplotlib 的其他参数
    """
    return plt.yticks(ticks, labels, **kwargs)


def colorbar(
    mappable: Optional[Any] = None,
    ax: Optional[Axes] = None,
    label: Optional[str] = None,
    **kwargs
):
    """
    添加颜色条

    Args:
        mappable: 可映射对象（如 imshow 返回值）
        ax: 目标坐标轴
        label: 颜色条标签
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Colorbar 对象

    Examples:
        >>> im = imshow(data)
        >>> colorbar(im, label='Value')
    """
    cb = plt.colorbar(mappable, ax=ax, **kwargs)
    if label is not None:
        cb.set_label(label)
    return cb


def tight_layout(
    pad: float = 1.08,
    h_pad: Optional[float] = None,
    w_pad: Optional[float] = None,
    **kwargs
):
    """
    自动调整子图布局

    Args:
        pad: 整体边距
        h_pad: 子图间垂直间距
        w_pad: 子图间水平间距
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> subplots(2, 2)
        >>> # ... 绑图 ...
        >>> tight_layout()
    """
    plt.tight_layout(pad=pad, h_pad=h_pad, w_pad=w_pad, **kwargs)


def suptitle(
    t: str,
    fontsize: Optional[float] = None,
    fontweight: Optional[str] = None,
    **kwargs
):
    """
    设置图形总标题

    Args:
        t: 标题文本
        fontsize: 字体大小
        fontweight: 字体粗细
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> fig, axes = subplots(2, 2)
        >>> suptitle('Main Title', fontsize=16)
    """
    plt.suptitle(t, fontsize=fontsize, fontweight=fontweight, **kwargs)


def text(
    x: float,
    y: float,
    s: str,
    fontsize: Optional[float] = None,
    color: Optional[str] = None,
    ha: Optional[str] = None,
    va: Optional[str] = None,
    **kwargs
):
    """
    在图中添加文本

    Args:
        x: x 坐标
        y: y 坐标
        s: 文本内容
        fontsize: 字体大小
        color: 颜色
        ha: 水平对齐 ('left', 'center', 'right')
        va: 垂直对齐 ('top', 'center', 'bottom')
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> text(0.5, 0.5, 'Hello', fontsize=12, ha='center')
    """
    plt.text(x, y, s, fontsize=fontsize, color=color, ha=ha, va=va, **kwargs)


def annotate(
    text: str,
    xy: Tuple[float, float],
    xytext: Optional[Tuple[float, float]] = None,
    arrowprops: Optional[dict] = None,
    fontsize: Optional[float] = None,
    **kwargs
):
    """
    添加带箭头的注释

    Args:
        text: 注释文本
        xy: 箭头指向的点
        xytext: 文本位置
        arrowprops: 箭头属性
        fontsize: 字体大小
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> annotate('Peak', xy=(2, 1), xytext=(3, 1.5),
        ...          arrowprops=dict(arrowstyle='->'))
    """
    plt.annotate(text, xy=xy, xytext=xytext, arrowprops=arrowprops, fontsize=fontsize, **kwargs)


def axhline(
    y: float = 0,
    xmin: float = 0,
    xmax: float = 1,
    color: Optional[str] = None,
    linestyle: Optional[str] = None,
    linewidth: Optional[float] = None,
    **kwargs
):
    """
    添加水平线

    Args:
        y: y 坐标
        xmin: 起点（0-1 比例）
        xmax: 终点（0-1 比例）
        color: 颜色
        linestyle: 线型
        linewidth: 线宽
    """
    plt.axhline(y=y, xmin=xmin, xmax=xmax, color=color, linestyle=linestyle, linewidth=linewidth, **kwargs)


def axvline(
    x: float = 0,
    ymin: float = 0,
    ymax: float = 1,
    color: Optional[str] = None,
    linestyle: Optional[str] = None,
    linewidth: Optional[float] = None,
    **kwargs
):
    """
    添加垂直线

    Args:
        x: x 坐标
        ymin: 起点（0-1 比例）
        ymax: 终点（0-1 比例）
        color: 颜色
        linestyle: 线型
        linewidth: 线宽
    """
    plt.axvline(x=x, ymin=ymin, ymax=ymax, color=color, linestyle=linestyle, linewidth=linewidth, **kwargs)


def draw():
    """
    重绘当前图形

    立即更新图形显示，用于动画或交互式更新

    Examples:
        >>> plot(x, y)
        >>> draw()  # 强制刷新显示
    """
    plt.draw()


def pause(interval: float):
    """
    暂停指定时间并更新图形

    Args:
        interval: 暂停时间（秒）

    Examples:
        >>> for i in range(10):
        ...     plot(x, y * i)
        ...     pause(0.1)  # 动画效果
    """
    plt.pause(interval)


def clf():
    """
    清除当前图形

    删除当前图形中的所有坐标轴，但保留窗口

    Examples:
        >>> plot(x, y)
        >>> clf()  # 清空图形
        >>> plot(x, z)  # 重新绘制
    """
    plt.clf()


def cla():
    """
    清除当前坐标轴

    删除当前坐标轴中的所有内容

    Examples:
        >>> plot(x, y)
        >>> cla()  # 清空坐标轴
        >>> plot(x, z)  # 在同一坐标轴重新绘制
    """
    plt.cla()


def subplots_adjust(
    left: Optional[float] = None,
    bottom: Optional[float] = None,
    right: Optional[float] = None,
    top: Optional[float] = None,
    wspace: Optional[float] = None,
    hspace: Optional[float] = None
):
    """
    精细调整子图布局参数

    Args:
        left: 子图左边距（0-1 比例）
        bottom: 子图下边距（0-1 比例）
        right: 子图右边距（0-1 比例）
        top: 子图上边距（0-1 比例）
        wspace: 子图间水平间距（相对于子图宽度）
        hspace: 子图间垂直间距（相对于子图高度）

    Examples:
        >>> fig, axes = subplots(2, 2)
        >>> # ... 绘图 ...
        >>> subplots_adjust(left=0.1, right=0.9, top=0.9, bottom=0.1,
        ...                 wspace=0.3, hspace=0.3)
    """
    plt.subplots_adjust(
        left=left, bottom=bottom, right=right, top=top,
        wspace=wspace, hspace=hspace
    )


def xscale(value: str, **kwargs):
    """
    设置 x 轴缩放类型

    Args:
        value: 缩放类型 ('linear', 'log', 'symlog', 'logit')
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> plot(x, y)
        >>> xscale('log')  # 对数缩放
    """
    plt.xscale(value, **kwargs)


def yscale(value: str, **kwargs):
    """
    设置 y 轴缩放类型

    Args:
        value: 缩放类型 ('linear', 'log', 'symlog', 'logit')
        **kwargs: 传递给 matplotlib 的其他参数

    Examples:
        >>> plot(x, y)
        >>> yscale('log')  # 对数缩放
    """
    plt.yscale(value, **kwargs)


# 类型提示需要的导入
