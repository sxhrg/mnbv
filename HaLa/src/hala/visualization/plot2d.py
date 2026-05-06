"""
HaLa 2D 绑图模块

提供各种 2D 图形绑制功能。
"""

from typing import Union, List, Optional, Any, Tuple, Sequence
import numpy as np
import matplotlib.pyplot as plt
from matplotlib.axes import Axes
from matplotlib.figure import Figure

from hala.numeric.matrix import Matrix, ArrayLike


def _to_array(data: Any) -> np.ndarray:
    """转换为 NumPy 数组"""
    if isinstance(data, Matrix):
        return data.data
    return np.asarray(data)


def plot(
    *args,
    ax: Optional[Axes] = None,
    label: Optional[str] = None,
    color: Optional[str] = None,
    linestyle: Optional[str] = None,
    linewidth: Optional[float] = None,
    marker: Optional[str] = None,
    markersize: Optional[float] = None,
    **kwargs
) -> List:
    """
    绑制线图

    Args:
        *args: 数据，支持以下格式：
            - plot(y): 以索引为 x
            - plot(x, y): 指定 x 和 y
            - plot(x1, y1, x2, y2, ...): 多条曲线
            - plot(x, y, 'fmt'): 带格式字符串
        ax: 目标坐标轴
        label: 图例标签
        color: 颜色
        linestyle: 线型 ('-', '--', '-.', ':')
        linewidth: 线宽
        marker: 标记 ('o', 's', '^', 'v', 'd', etc.)
        markersize: 标记大小
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Line2D 对象列表

    Examples:
        >>> x = linspace(0, 2*pi, 100)
        >>> plot(x, sin(x))
        >>> plot(x, sin(x), 'r--', label='sin')
        >>> plot(x, sin(x), x, cos(x))
    """
    if ax is None:
        ax = plt.gca()

    # 转换数据
    converted_args = []
    for arg in args:
        if isinstance(arg, (Matrix, list, tuple)) and not isinstance(arg, str):
            converted_args.append(_to_array(arg))
        else:
            converted_args.append(arg)

    # 构建关键字参数
    plot_kwargs = kwargs.copy()
    if label is not None:
        plot_kwargs['label'] = label
    if color is not None:
        plot_kwargs['color'] = color
    if linestyle is not None:
        plot_kwargs['linestyle'] = linestyle
    if linewidth is not None:
        plot_kwargs['linewidth'] = linewidth
    if marker is not None:
        plot_kwargs['marker'] = marker
    if markersize is not None:
        plot_kwargs['markersize'] = markersize

    return ax.plot(*converted_args, **plot_kwargs)


def scatter(
    x: ArrayLike,
    y: ArrayLike,
    s: Optional[Union[float, ArrayLike]] = None,
    c: Optional[Union[str, ArrayLike]] = None,
    marker: str = 'o',
    alpha: Optional[float] = None,
    ax: Optional[Axes] = None,
    label: Optional[str] = None,
    cmap: Optional[str] = None,
    **kwargs
) -> Any:
    """
    绑制散点图

    Args:
        x: x 坐标
        y: y 坐标
        s: 点大小
        c: 颜色或颜色数组
        marker: 标记形状
        alpha: 透明度
        ax: 目标坐标轴
        label: 图例标签
        cmap: 颜色映射
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        PathCollection 对象

    Examples:
        >>> x = rand(100)
        >>> y = rand(100)
        >>> scatter(x, y)
        >>> scatter(x, y, s=50, c='red', alpha=0.5)
        >>> scatter(x, y, c=x+y, cmap='viridis')
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)
    y = _to_array(y)
    if s is not None and not isinstance(s, (int, float)):
        s = _to_array(s)
    if c is not None and not isinstance(c, str):
        c = _to_array(c)

    return ax.scatter(
        x, y, s=s, c=c, marker=marker, alpha=alpha,
        label=label, cmap=cmap, **kwargs
    )


def bar(
    x: ArrayLike,
    height: ArrayLike,
    width: float = 0.8,
    bottom: Optional[ArrayLike] = None,
    align: str = 'center',
    color: Optional[Union[str, List[str]]] = None,
    edgecolor: Optional[str] = None,
    ax: Optional[Axes] = None,
    label: Optional[str] = None,
    **kwargs
) -> Any:
    """
    绑制柱状图

    Args:
        x: x 坐标
        height: 柱高
        width: 柱宽
        bottom: 柱底位置
        align: 对齐方式 ('center', 'edge')
        color: 填充颜色
        edgecolor: 边框颜色
        ax: 目标坐标轴
        label: 图例标签
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        BarContainer 对象

    Examples:
        >>> x = ['A', 'B', 'C', 'D']
        >>> y = [10, 20, 15, 25]
        >>> bar(x, y)
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x) if not isinstance(x[0], str) else x
    height = _to_array(height)
    if bottom is not None:
        bottom = _to_array(bottom)

    return ax.bar(
        x, height, width=width, bottom=bottom, align=align,
        color=color, edgecolor=edgecolor, label=label, **kwargs
    )


def hist(
    x: ArrayLike,
    bins: Union[int, ArrayLike] = 10,
    range: Optional[Tuple[float, float]] = None,
    density: bool = False,
    cumulative: bool = False,
    color: Optional[str] = None,
    edgecolor: Optional[str] = 'black',
    alpha: Optional[float] = None,
    ax: Optional[Axes] = None,
    label: Optional[str] = None,
    **kwargs
) -> Tuple:
    """
    绑制直方图

    Args:
        x: 数据
        bins: 分箱数或分箱边界
        range: 数据范围
        density: 是否归一化为概率密度
        cumulative: 是否累积
        color: 填充颜色
        edgecolor: 边框颜色
        alpha: 透明度
        ax: 目标坐标轴
        label: 图例标签
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        (n, bins, patches)

    Examples:
        >>> data = randn(1000)
        >>> hist(data, bins=30)
        >>> hist(data, density=True, alpha=0.7)
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)
    if not isinstance(bins, int):
        bins = _to_array(bins)

    return ax.hist(
        x, bins=bins, range=range, density=density, cumulative=cumulative,
        color=color, edgecolor=edgecolor, alpha=alpha, label=label, **kwargs
    )


def pie(
    x: ArrayLike,
    labels: Optional[List[str]] = None,
    explode: Optional[ArrayLike] = None,
    colors: Optional[List[str]] = None,
    autopct: Optional[str] = None,
    shadow: bool = False,
    startangle: float = 0,
    ax: Optional[Axes] = None,
    **kwargs
) -> Tuple:
    """
    绑制饼图

    Args:
        x: 数据
        labels: 标签
        explode: 突出显示
        colors: 颜色列表
        autopct: 百分比格式 (如 '%1.1f%%')
        shadow: 阴影
        startangle: 起始角度
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        (patches, texts) 或 (patches, texts, autotexts)

    Examples:
        >>> sizes = [30, 25, 20, 15, 10]
        >>> labels = ['A', 'B', 'C', 'D', 'E']
        >>> pie(sizes, labels=labels, autopct='%1.1f%%')
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)
    if explode is not None:
        explode = _to_array(explode)

    return ax.pie(
        x, labels=labels, explode=explode, colors=colors,
        autopct=autopct, shadow=shadow, startangle=startangle, **kwargs
    )


def contour(
    *args,
    levels: Optional[Union[int, ArrayLike]] = None,
    colors: Optional[Union[str, List[str]]] = None,
    cmap: Optional[str] = None,
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    绑制等高线图

    Args:
        *args: 数据，支持以下格式：
            - contour(Z): 自动生成 X, Y
            - contour(X, Y, Z): 指定网格
        levels: 等高线数量或位置
        colors: 颜色
        cmap: 颜色映射
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        QuadContourSet 对象

    Examples:
        >>> x = linspace(-3, 3, 100)
        >>> y = linspace(-3, 3, 100)
        >>> X, Y = meshgrid(x, y)
        >>> Z = sin(X) * cos(Y)
        >>> contour(X, Y, Z, levels=20)
    """
    if ax is None:
        ax = plt.gca()

    converted_args = [_to_array(arg) for arg in args]

    return ax.contour(*converted_args, levels=levels, colors=colors, cmap=cmap, **kwargs)


def contourf(
    *args,
    levels: Optional[Union[int, ArrayLike]] = None,
    cmap: Optional[str] = None,
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    绑制填充等高线图

    参数同 contour

    Examples:
        >>> contourf(X, Y, Z, levels=20, cmap='viridis')
    """
    if ax is None:
        ax = plt.gca()

    converted_args = [_to_array(arg) for arg in args]

    return ax.contourf(*converted_args, levels=levels, cmap=cmap, **kwargs)


def imshow(
    X: ArrayLike,
    cmap: Optional[str] = None,
    aspect: Optional[str] = None,
    interpolation: Optional[str] = None,
    vmin: Optional[float] = None,
    vmax: Optional[float] = None,
    origin: str = 'upper',
    extent: Optional[Tuple[float, float, float, float]] = None,
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    显示图像/矩阵

    Args:
        X: 图像数据
        cmap: 颜色映射
        aspect: 纵横比 ('auto', 'equal', float)
        interpolation: 插值方法
        vmin, vmax: 颜色范围
        origin: 原点位置 ('upper', 'lower')
        extent: 坐标范围 (left, right, bottom, top)
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        AxesImage 对象

    Examples:
        >>> data = rand(10, 10)
        >>> imshow(data, cmap='hot')
    """
    if ax is None:
        ax = plt.gca()

    X = _to_array(X)

    return ax.imshow(
        X, cmap=cmap, aspect=aspect, interpolation=interpolation,
        vmin=vmin, vmax=vmax, origin=origin, extent=extent, **kwargs
    )


def errorbar(
    x: ArrayLike,
    y: ArrayLike,
    yerr: Optional[ArrayLike] = None,
    xerr: Optional[ArrayLike] = None,
    fmt: str = '',
    capsize: Optional[float] = None,
    ax: Optional[Axes] = None,
    label: Optional[str] = None,
    **kwargs
) -> Any:
    """
    绑制带误差棒的图

    Args:
        x: x 坐标
        y: y 坐标
        yerr: y 误差
        xerr: x 误差
        fmt: 格式字符串
        capsize: 误差棒端点大小
        ax: 目标坐标轴
        label: 图例标签
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        ErrorbarContainer 对象

    Examples:
        >>> x = array([1, 2, 3, 4, 5])
        >>> y = array([2, 4, 5, 4, 5])
        >>> yerr = array([0.5, 0.4, 0.3, 0.4, 0.5])
        >>> errorbar(x, y, yerr=yerr, fmt='o-', capsize=3)
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)
    y = _to_array(y)
    if yerr is not None:
        yerr = _to_array(yerr)
    if xerr is not None:
        xerr = _to_array(xerr)

    return ax.errorbar(
        x, y, yerr=yerr, xerr=xerr, fmt=fmt,
        capsize=capsize, label=label, **kwargs
    )


def fill_between(
    x: ArrayLike,
    y1: ArrayLike,
    y2: Union[ArrayLike, float] = 0,
    alpha: Optional[float] = None,
    color: Optional[str] = None,
    ax: Optional[Axes] = None,
    label: Optional[str] = None,
    **kwargs
) -> Any:
    """
    填充两条曲线之间的区域

    Args:
        x: x 坐标
        y1: 上边界
        y2: 下边界（默认 0）
        alpha: 透明度
        color: 填充颜色
        ax: 目标坐标轴
        label: 图例标签
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        PolyCollection 对象

    Examples:
        >>> x = linspace(0, 2*pi, 100)
        >>> y = sin(x)
        >>> fill_between(x, y, alpha=0.3)
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)
    y1 = _to_array(y1)
    if not isinstance(y2, (int, float)):
        y2 = _to_array(y2)

    return ax.fill_between(x, y1, y2, alpha=alpha, color=color, label=label, **kwargs)


def stem(
    x: ArrayLike,
    y: ArrayLike,
    linefmt: Optional[str] = None,
    markerfmt: Optional[str] = None,
    basefmt: Optional[str] = None,
    ax: Optional[Axes] = None,
    label: Optional[str] = None,
    **kwargs
) -> Any:
    """
    绑制茎叶图

    Args:
        x: x 坐标
        y: y 坐标
        linefmt: 茎线格式
        markerfmt: 标记格式
        basefmt: 基线格式
        ax: 目标坐标轴
        label: 图例标签

    Returns:
        StemContainer 对象
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)
    y = _to_array(y)

    return ax.stem(x, y, linefmt=linefmt, markerfmt=markerfmt, basefmt=basefmt, label=label, **kwargs)


def boxplot(
    x: ArrayLike,
    positions: Optional[ArrayLike] = None,
    widths: Optional[float] = None,
    vert: bool = True,
    ax: Optional[Axes] = None,
    labels: Optional[List[str]] = None,
    **kwargs
) -> dict:
    """
    绘制箱线图

    Args:
        x: 数据（一维或二维）
        positions: 箱体位置
        widths: 箱体宽度
        vert: 是否垂直
        ax: 目标坐标轴
        labels: 标签

    Returns:
        包含箱线图元素的字典
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)

    return ax.boxplot(x, positions=positions, widths=widths, vert=vert, labels=labels, **kwargs)


def violinplot(
    dataset: ArrayLike,
    positions: Optional[ArrayLike] = None,
    vert: bool = True,
    widths: float = 0.5,
    showmeans: bool = False,
    showmedians: bool = False,
    ax: Optional[Axes] = None,
    **kwargs
) -> dict:
    """
    绘制小提琴图

    Args:
        dataset: 数据（一维或二维）
        positions: 位置
        vert: 是否垂直
        widths: 宽度
        showmeans: 是否显示均值
        showmedians: 是否显示中位数
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        包含小提琴图元素的字典

    Examples:
        >>> data = [randn(100), randn(100) + 1, randn(100) + 2]
        >>> violinplot(data, showmeans=True, showmedians=True)
    """
    if ax is None:
        ax = plt.gca()

    dataset = _to_array(dataset)

    return ax.violinplot(
        dataset, positions=positions, vert=vert, widths=widths,
        showmeans=showmeans, showmedians=showmedians, **kwargs
    )


def barh(
    y: ArrayLike,
    width: ArrayLike,
    height: float = 0.8,
    left: Optional[ArrayLike] = None,
    align: str = 'center',
    color: Optional[Union[str, List[str]]] = None,
    edgecolor: Optional[str] = None,
    ax: Optional[Axes] = None,
    label: Optional[str] = None,
    **kwargs
) -> Any:
    """
    绘制水平柱状图

    Args:
        y: y 坐标
        width: 柱宽
        height: 柱高
        left: 柱左侧位置
        align: 对齐方式 ('center', 'edge')
        color: 填充颜色
        edgecolor: 边框颜色
        ax: 目标坐标轴
        label: 图例标签
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        BarContainer 对象

    Examples:
        >>> categories = ['A', 'B', 'C', 'D']
        >>> values = [10, 20, 15, 25]
        >>> barh(categories, values)
    """
    if ax is None:
        ax = plt.gca()

    y = _to_array(y) if not isinstance(y[0], str) else y
    width = _to_array(width)
    if left is not None:
        left = _to_array(left)

    return ax.barh(
        y, width, height=height, left=left, align=align,
        color=color, edgecolor=edgecolor, label=label, **kwargs
    )


def pcolor(
    *args,
    cmap: Optional[str] = None,
    vmin: Optional[float] = None,
    vmax: Optional[float] = None,
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    绘制伪彩色图

    Args:
        *args: 数据，支持以下格式：
            - pcolor(C): 自动生成 X, Y
            - pcolor(X, Y, C): 指定网格
        cmap: 颜色映射
        vmin, vmax: 颜色范围
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Collection 对象

    Examples:
        >>> x = linspace(0, 1, 10)
        >>> y = linspace(0, 1, 10)
        >>> X, Y = meshgrid(x, y)
        >>> C = X**2 + Y**2
        >>> pcolor(X, Y, C, cmap='viridis')
    """
    if ax is None:
        ax = plt.gca()

    converted_args = [_to_array(arg) for arg in args]

    return ax.pcolor(*converted_args, cmap=cmap, vmin=vmin, vmax=vmax, **kwargs)


def pcolormesh(
    *args,
    cmap: Optional[str] = None,
    vmin: Optional[float] = None,
    vmax: Optional[float] = None,
    shading: str = 'auto',
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    绘制伪彩色网格图（更快的 pcolor）

    Args:
        *args: 数据，支持以下格式：
            - pcolormesh(C): 自动生成 X, Y
            - pcolormesh(X, Y, C): 指定网格
        cmap: 颜色映射
        vmin, vmax: 颜色范围
        shading: 着色方式 ('auto', 'flat', 'gouraud')
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        QuadMesh 对象

    Examples:
        >>> x = linspace(-3, 3, 100)
        >>> y = linspace(-3, 3, 100)
        >>> X, Y = meshgrid(x, y)
        >>> Z = sin(sqrt(X**2 + Y**2))
        >>> pcolormesh(X, Y, Z, cmap='RdBu', shading='gouraud')
    """
    if ax is None:
        ax = plt.gca()

    converted_args = [_to_array(arg) for arg in args]

    return ax.pcolormesh(
        *converted_args, cmap=cmap, vmin=vmin, vmax=vmax,
        shading=shading, **kwargs
    )


def quiver(
    *args,
    scale: Optional[float] = None,
    scale_units: Optional[str] = None,
    width: Optional[float] = None,
    color: Optional[Union[str, ArrayLike]] = None,
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    绘制二维向量场（箭头图）

    Args:
        *args: 数据，支持以下格式：
            - quiver(U, V): 自动生成位置
            - quiver(X, Y, U, V): 指定位置和向量
        scale: 箭头缩放因子
        scale_units: 缩放单位
        width: 箭头宽度
        color: 颜色
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Quiver 对象

    Examples:
        >>> x = linspace(-2, 2, 20)
        >>> y = linspace(-2, 2, 20)
        >>> X, Y = meshgrid(x, y)
        >>> U = -Y
        >>> V = X
        >>> quiver(X, Y, U, V)
    """
    if ax is None:
        ax = plt.gca()

    converted_args = [_to_array(arg) for arg in args]
    if color is not None and not isinstance(color, str):
        color = _to_array(color)

    return ax.quiver(
        *converted_args, scale=scale, scale_units=scale_units,
        width=width, color=color, **kwargs
    )


def streamplot(
    X: ArrayLike,
    Y: ArrayLike,
    U: ArrayLike,
    V: ArrayLike,
    density: Union[float, Tuple[float, float]] = 1,
    color: Optional[Union[str, ArrayLike]] = None,
    linewidth: Optional[Union[float, ArrayLike]] = None,
    cmap: Optional[str] = None,
    arrowsize: float = 1,
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    绘制流线图

    Args:
        X: x 网格
        Y: y 网格
        U: x 方向速度
        V: y 方向速度
        density: 流线密度
        color: 颜色或颜色数组
        linewidth: 线宽
        cmap: 颜色映射
        arrowsize: 箭头大小
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        StreamplotSet 对象

    Examples:
        >>> x = linspace(-3, 3, 100)
        >>> y = linspace(-3, 3, 100)
        >>> X, Y = meshgrid(x, y)
        >>> U = -Y
        >>> V = X
        >>> streamplot(X, Y, U, V, density=2, color='b')
    """
    if ax is None:
        ax = plt.gca()

    X = _to_array(X)
    Y = _to_array(Y)
    U = _to_array(U)
    V = _to_array(V)
    if color is not None and not isinstance(color, str):
        color = _to_array(color)
    if linewidth is not None and not isinstance(linewidth, (int, float)):
        linewidth = _to_array(linewidth)

    return ax.streamplot(
        X, Y, U, V, density=density, color=color,
        linewidth=linewidth, cmap=cmap, arrowsize=arrowsize, **kwargs
    )


def stackplot(
    x: ArrayLike,
    *args,
    labels: Optional[List[str]] = None,
    colors: Optional[List[str]] = None,
    baseline: str = 'zero',
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    绘制堆叠面积图

    Args:
        x: x 坐标
        *args: y 数据序列
        labels: 标签列表
        colors: 颜色列表
        baseline: 基线 ('zero', 'sym', 'wiggle', 'weighted_wiggle')
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        PolyCollection 列表

    Examples:
        >>> x = linspace(0, 10, 100)
        >>> y1 = sin(x)
        >>> y2 = sin(x) + 1
        >>> y3 = sin(x) + 2
        >>> stackplot(x, y1, y2, y3, labels=['A', 'B', 'C'])
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)
    converted_args = [_to_array(arg) for arg in args]

    return ax.stackplot(
        x, *converted_args, labels=labels, colors=colors,
        baseline=baseline, **kwargs
    )


def axhspan(
    ymin: float,
    ymax: float,
    xmin: float = 0,
    xmax: float = 1,
    color: Optional[str] = None,
    alpha: Optional[float] = None,
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    添加水平跨度矩形

    Args:
        ymin: y 下边界
        ymax: y 上边界
        xmin: x 起点（0-1 比例）
        xmax: x 终点（0-1 比例）
        color: 颜色
        alpha: 透明度
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Polygon 对象

    Examples:
        >>> plot(x, y)
        >>> axhspan(0.5, 1.5, alpha=0.3, color='red')
    """
    if ax is None:
        ax = plt.gca()

    return ax.axhspan(ymin, ymax, xmin, xmax, color=color, alpha=alpha, **kwargs)


def axvspan(
    xmin: float,
    xmax: float,
    ymin: float = 0,
    ymax: float = 1,
    color: Optional[str] = None,
    alpha: Optional[float] = None,
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    添加垂直跨度矩形

    Args:
        xmin: x 左边界
        xmax: x 右边界
        ymin: y 起点（0-1 比例）
        ymax: y 终点（0-1 比例）
        color: 颜色
        alpha: 透明度
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Polygon 对象

    Examples:
        >>> plot(x, y)
        >>> axvspan(2, 4, alpha=0.3, color='green')
    """
    if ax is None:
        ax = plt.gca()

    return ax.axvspan(xmin, xmax, ymin, ymax, color=color, alpha=alpha, **kwargs)


def polar(
    theta: ArrayLike,
    r: ArrayLike,
    ax: Optional[Axes] = None,
    **kwargs
) -> List:
    """
    绘制极坐标图

    Args:
        theta: 角度（弧度）
        r: 半径
        ax: 目标坐标轴
        **kwargs: 传递给 plot 的其他参数

    Returns:
        Line2D 对象列表

    Examples:
        >>> theta = linspace(0, 2*pi, 100)
        >>> r = 1 + sin(5*theta)
        >>> polar(theta, r)
    """
    if ax is None:
        # 创建或获取极坐标轴
        fig = plt.gcf()
        for existing_ax in fig.axes:
            if existing_ax.name == 'polar':
                ax = existing_ax
                break
        else:
            ax = plt.subplot(111, projection='polar')

    theta = _to_array(theta)
    r = _to_array(r)

    return ax.plot(theta, r, **kwargs)


def loglog(
    *args,
    ax: Optional[Axes] = None,
    **kwargs
) -> List:
    """
    绘制双对数坐标图

    Args:
        *args: 同 plot 函数
        ax: 目标坐标轴
        **kwargs: 传递给 plot 的其他参数

    Returns:
        Line2D 对象列表

    Examples:
        >>> x = logspace(0, 3, 100)
        >>> y = x**2
        >>> loglog(x, y)
    """
    if ax is None:
        ax = plt.gca()

    converted_args = []
    for arg in args:
        if isinstance(arg, (Matrix, list, tuple)) and not isinstance(arg, str):
            converted_args.append(_to_array(arg))
        else:
            converted_args.append(arg)

    return ax.loglog(*converted_args, **kwargs)


def semilogx(
    *args,
    ax: Optional[Axes] = None,
    **kwargs
) -> List:
    """
    绘制 x 轴对数坐标图

    Args:
        *args: 同 plot 函数
        ax: 目标坐标轴
        **kwargs: 传递给 plot 的其他参数

    Returns:
        Line2D 对象列表

    Examples:
        >>> x = logspace(0, 3, 100)
        >>> y = sin(x)
        >>> semilogx(x, y)
    """
    if ax is None:
        ax = plt.gca()

    converted_args = []
    for arg in args:
        if isinstance(arg, (Matrix, list, tuple)) and not isinstance(arg, str):
            converted_args.append(_to_array(arg))
        else:
            converted_args.append(arg)

    return ax.semilogx(*converted_args, **kwargs)


def semilogy(
    *args,
    ax: Optional[Axes] = None,
    **kwargs
) -> List:
    """
    绘制 y 轴对数坐标图

    Args:
        *args: 同 plot 函数
        ax: 目标坐标轴
        **kwargs: 传递给 plot 的其他参数

    Returns:
        Line2D 对象列表

    Examples:
        >>> x = linspace(0, 10, 100)
        >>> y = exp(x)
        >>> semilogy(x, y)
    """
    if ax is None:
        ax = plt.gca()

    converted_args = []
    for arg in args:
        if isinstance(arg, (Matrix, list, tuple)) and not isinstance(arg, str):
            converted_args.append(_to_array(arg))
        else:
            converted_args.append(arg)

    return ax.semilogy(*converted_args, **kwargs)


def hexbin(
    x: ArrayLike,
    y: ArrayLike,
    C: Optional[ArrayLike] = None,
    gridsize: int = 100,
    cmap: Optional[str] = None,
    reduce_C_function: Any = np.mean,
    mincnt: Optional[int] = None,
    ax: Optional[Axes] = None,
    **kwargs
) -> Any:
    """
    绘制六边形分箱图

    Args:
        x: x 坐标
        y: y 坐标
        C: 颜色值（可选）
        gridsize: 网格大小
        cmap: 颜色映射
        reduce_C_function: 聚合函数
        mincnt: 最小计数
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        PolyCollection 对象

    Examples:
        >>> x = randn(10000)
        >>> y = randn(10000)
        >>> hexbin(x, y, gridsize=50, cmap='Blues')
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)
    y = _to_array(y)
    if C is not None:
        C = _to_array(C)

    return ax.hexbin(
        x, y, C=C, gridsize=gridsize, cmap=cmap,
        reduce_C_function=reduce_C_function, mincnt=mincnt, **kwargs
    )


def hist2d(
    x: ArrayLike,
    y: ArrayLike,
    bins: Union[int, Tuple[int, int], ArrayLike] = 10,
    range: Optional[Any] = None,
    density: bool = False,
    cmap: Optional[str] = None,
    ax: Optional[Axes] = None,
    **kwargs
) -> Tuple:
    """
    绘制二维直方图

    Args:
        x: x 数据
        y: y 数据
        bins: 分箱数
        range: 数据范围
        density: 是否归一化
        cmap: 颜色映射
        ax: 目标坐标轴
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        (h, xedges, yedges, image)

    Examples:
        >>> x = randn(10000)
        >>> y = randn(10000)
        >>> hist2d(x, y, bins=50, cmap='viridis')
    """
    if ax is None:
        ax = plt.gca()

    x = _to_array(x)
    y = _to_array(y)

    return ax.hist2d(
        x, y, bins=bins, range=range, density=density,
        cmap=cmap, **kwargs
    )


# 导入缺失的绘图函数以便使用
def plot_trisurf(*args, **kwargs):
    """三角网格曲面图（需要从 plot3d 导入）"""
    from hala.visualization.plot3d import plot_trisurf as _plot_trisurf
    return _plot_trisurf(*args, **kwargs)


def plot_surface(*args, **kwargs):
    """曲面图别名（需要从 plot3d 导入）"""
    from hala.visualization.plot3d import surface as _surface
    return _surface(*args, **kwargs)
