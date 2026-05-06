"""
HaLa 3D 绑图模块

提供各种 3D 图形绑制功能。
"""

from typing import Union, List, Optional, Any, Tuple, Callable
import numpy as np
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d import Axes3D

from hala.numeric.matrix import Matrix, ArrayLike


def _to_array(data: Any) -> np.ndarray:
    """转换为 NumPy 数组"""
    if isinstance(data, Matrix):
        return data.data
    return np.asarray(data)


def _get_3d_axes(ax: Optional[Axes3D] = None) -> Axes3D:
    """获取或创建 3D 坐标轴"""
    if ax is not None:
        return ax
    fig = plt.gcf()
    # 检查是否已有 3D 坐标轴
    for existing_ax in fig.axes:
        if hasattr(existing_ax, 'get_zlim'):
            return existing_ax
    # 创建新的 3D 坐标轴
    return fig.add_subplot(111, projection='3d')


def plot3d(
    x: ArrayLike,
    y: ArrayLike,
    z: ArrayLike,
    ax: Optional[Axes3D] = None,
    color: Optional[str] = None,
    linestyle: Optional[str] = None,
    linewidth: Optional[float] = None,
    marker: Optional[str] = None,
    label: Optional[str] = None,
    **kwargs
) -> List:
    """
    绑制 3D 线图

    Args:
        x: x 坐标
        y: y 坐标
        z: z 坐标
        ax: 目标 3D 坐标轴
        color: 颜色
        linestyle: 线型
        linewidth: 线宽
        marker: 标记
        label: 图例标签
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Line3D 对象列表

    Examples:
        >>> t = linspace(0, 4*pi, 100)
        >>> x = cos(t)
        >>> y = sin(t)
        >>> z = t
        >>> plot3d(x, y, z)
    """
    ax = _get_3d_axes(ax)

    x = _to_array(x)
    y = _to_array(y)
    z = _to_array(z)

    plot_kwargs = kwargs.copy()
    if color is not None:
        plot_kwargs['color'] = color
    if linestyle is not None:
        plot_kwargs['linestyle'] = linestyle
    if linewidth is not None:
        plot_kwargs['linewidth'] = linewidth
    if marker is not None:
        plot_kwargs['marker'] = marker
    if label is not None:
        plot_kwargs['label'] = label

    return ax.plot(x, y, z, **plot_kwargs)


def scatter3d(
    x: ArrayLike,
    y: ArrayLike,
    z: ArrayLike,
    s: Optional[Union[float, ArrayLike]] = None,
    c: Optional[Union[str, ArrayLike]] = None,
    marker: str = 'o',
    alpha: Optional[float] = None,
    ax: Optional[Axes3D] = None,
    label: Optional[str] = None,
    cmap: Optional[str] = None,
    **kwargs
) -> Any:
    """
    绑制 3D 散点图

    Args:
        x: x 坐标
        y: y 坐标
        z: z 坐标
        s: 点大小
        c: 颜色或颜色数组
        marker: 标记形状
        alpha: 透明度
        ax: 目标 3D 坐标轴
        label: 图例标签
        cmap: 颜色映射
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Path3DCollection 对象

    Examples:
        >>> x = rand(100)
        >>> y = rand(100)
        >>> z = rand(100)
        >>> scatter3d(x, y, z, c=z, cmap='viridis')
    """
    ax = _get_3d_axes(ax)

    x = _to_array(x)
    y = _to_array(y)
    z = _to_array(z)
    if s is not None and not isinstance(s, (int, float)):
        s = _to_array(s)
    if c is not None and not isinstance(c, str):
        c = _to_array(c)

    return ax.scatter(
        x, y, z, s=s, c=c, marker=marker, alpha=alpha,
        label=label, cmap=cmap, **kwargs
    )


def surface(
    X: ArrayLike,
    Y: ArrayLike,
    Z: ArrayLike,
    ax: Optional[Axes3D] = None,
    cmap: Optional[str] = 'viridis',
    alpha: Optional[float] = None,
    rstride: int = 1,
    cstride: int = 1,
    antialiased: bool = True,
    **kwargs
) -> Any:
    """
    绑制 3D 曲面图

    Args:
        X: x 网格
        Y: y 网格
        Z: z 值
        ax: 目标 3D 坐标轴
        cmap: 颜色映射
        alpha: 透明度
        rstride: 行步长
        cstride: 列步长
        antialiased: 抗锯齿
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Poly3DCollection 对象

    Examples:
        >>> x = linspace(-3, 3, 50)
        >>> y = linspace(-3, 3, 50)
        >>> X, Y = meshgrid(x, y)
        >>> Z = sin(sqrt(X**2 + Y**2))
        >>> surface(X, Y, Z)
    """
    ax = _get_3d_axes(ax)

    X = _to_array(X)
    Y = _to_array(Y)
    Z = _to_array(Z)

    return ax.plot_surface(
        X, Y, Z, cmap=cmap, alpha=alpha,
        rstride=rstride, cstride=cstride, antialiased=antialiased, **kwargs
    )


def wireframe(
    X: ArrayLike,
    Y: ArrayLike,
    Z: ArrayLike,
    ax: Optional[Axes3D] = None,
    color: Optional[str] = None,
    rstride: int = 1,
    cstride: int = 1,
    **kwargs
) -> Any:
    """
    绑制 3D 线框图

    Args:
        X: x 网格
        Y: y 网格
        Z: z 值
        ax: 目标 3D 坐标轴
        color: 颜色
        rstride: 行步长
        cstride: 列步长
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Line3DCollection 对象

    Examples:
        >>> x = linspace(-3, 3, 30)
        >>> y = linspace(-3, 3, 30)
        >>> X, Y = meshgrid(x, y)
        >>> Z = sin(X) * cos(Y)
        >>> wireframe(X, Y, Z)
    """
    ax = _get_3d_axes(ax)

    X = _to_array(X)
    Y = _to_array(Y)
    Z = _to_array(Z)

    return ax.plot_wireframe(
        X, Y, Z, color=color, rstride=rstride, cstride=cstride, **kwargs
    )


def contour3d(
    X: ArrayLike,
    Y: ArrayLike,
    Z: ArrayLike,
    levels: Optional[Union[int, ArrayLike]] = None,
    ax: Optional[Axes3D] = None,
    cmap: Optional[str] = None,
    **kwargs
) -> Any:
    """
    绑制 3D 等高线图

    Args:
        X: x 网格
        Y: y 网格
        Z: z 值
        levels: 等高线数量或位置
        ax: 目标 3D 坐标轴
        cmap: 颜色映射
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        QuadContourSet 对象

    Examples:
        >>> x = linspace(-3, 3, 50)
        >>> y = linspace(-3, 3, 50)
        >>> X, Y = meshgrid(x, y)
        >>> Z = sin(X) * cos(Y)
        >>> contour3d(X, Y, Z, levels=10)
    """
    ax = _get_3d_axes(ax)

    X = _to_array(X)
    Y = _to_array(Y)
    Z = _to_array(Z)

    return ax.contour(X, Y, Z, levels=levels, cmap=cmap, **kwargs)


def contourf3d(
    X: ArrayLike,
    Y: ArrayLike,
    Z: ArrayLike,
    levels: Optional[Union[int, ArrayLike]] = None,
    ax: Optional[Axes3D] = None,
    cmap: Optional[str] = None,
    **kwargs
) -> Any:
    """
    绑制 3D 填充等高线图

    参数同 contour3d
    """
    ax = _get_3d_axes(ax)

    X = _to_array(X)
    Y = _to_array(Y)
    Z = _to_array(Z)

    return ax.contourf(X, Y, Z, levels=levels, cmap=cmap, **kwargs)


def bar3d(
    x: ArrayLike,
    y: ArrayLike,
    z: ArrayLike,
    dx: Union[float, ArrayLike] = 0.5,
    dy: Union[float, ArrayLike] = 0.5,
    dz: Union[float, ArrayLike] = None,
    ax: Optional[Axes3D] = None,
    color: Optional[Union[str, List[str]]] = None,
    alpha: Optional[float] = None,
    **kwargs
) -> Any:
    """
    绑制 3D 柱状图

    Args:
        x: x 坐标
        y: y 坐标
        z: z 底部坐标
        dx: x 方向宽度
        dy: y 方向宽度
        dz: z 方向高度（柱高）
        ax: 目标 3D 坐标轴
        color: 颜色
        alpha: 透明度
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Poly3DCollection 对象
    """
    ax = _get_3d_axes(ax)

    x = _to_array(x).flatten()
    y = _to_array(y).flatten()
    z = _to_array(z).flatten()

    if dz is None:
        dz = z.copy()
        z = np.zeros_like(z)
    else:
        dz = _to_array(dz).flatten()

    return ax.bar3d(x, y, z, dx, dy, dz, color=color, alpha=alpha, **kwargs)


def quiver3d(
    X: ArrayLike,
    Y: ArrayLike,
    Z: ArrayLike,
    U: ArrayLike,
    V: ArrayLike,
    W: ArrayLike,
    ax: Optional[Axes3D] = None,
    length: float = 1,
    normalize: bool = False,
    color: Optional[str] = None,
    **kwargs
) -> Any:
    """
    绑制 3D 向量场

    Args:
        X, Y, Z: 向量起点坐标
        U, V, W: 向量分量
        ax: 目标 3D 坐标轴
        length: 箭头长度缩放
        normalize: 是否归一化
        color: 颜色
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Line3DCollection 对象

    Examples:
        >>> x, y, z = meshgrid(arange(-1, 1, 0.5), arange(-1, 1, 0.5), arange(-1, 1, 0.5))
        >>> u, v, w = -y, x, z*0
        >>> quiver3d(x, y, z, u, v, w)
    """
    ax = _get_3d_axes(ax)

    X = _to_array(X)
    Y = _to_array(Y)
    Z = _to_array(Z)
    U = _to_array(U)
    V = _to_array(V)
    W = _to_array(W)

    return ax.quiver(X, Y, Z, U, V, W, length=length, normalize=normalize, color=color, **kwargs)


def plot_parametric_surface(
    func: Callable,
    u_range: Tuple[float, float],
    v_range: Tuple[float, float],
    u_num: int = 50,
    v_num: int = 50,
    ax: Optional[Axes3D] = None,
    **kwargs
) -> Any:
    """
    绑制参数曲面

    Args:
        func: 参数方程 func(u, v) -> (x, y, z)
        u_range: u 参数范围 (u_min, u_max)
        v_range: v 参数范围 (v_min, v_max)
        u_num: u 方向采样点数
        v_num: v 方向采样点数
        ax: 目标 3D 坐标轴
        **kwargs: 传递给 surface 的其他参数

    Returns:
        Poly3DCollection 对象

    Examples:
        >>> # 绑制球面
        >>> def sphere(u, v):
        ...     x = cos(u) * sin(v)
        ...     y = sin(u) * sin(v)
        ...     z = cos(v)
        ...     return x, y, z
        >>> plot_parametric_surface(sphere, (0, 2*pi), (0, pi))
    """
    u = np.linspace(u_range[0], u_range[1], u_num)
    v = np.linspace(v_range[0], v_range[1], v_num)
    U, V = np.meshgrid(u, v)

    X, Y, Z = func(U, V)

    return surface(X, Y, Z, ax=ax, **kwargs)


def plot_trisurf(
    x: ArrayLike,
    y: ArrayLike,
    z: ArrayLike,
    ax: Optional[Axes3D] = None,
    cmap: Optional[str] = 'viridis',
    alpha: Optional[float] = None,
    linewidth: float = 0,
    antialiased: bool = True,
    **kwargs
) -> Any:
    """
    绘制三角网格曲面

    Args:
        x: x 坐标（一维数组）
        y: y 坐标（一维数组）
        z: z 坐标（一维数组）
        ax: 目标 3D 坐标轴
        cmap: 颜色映射
        alpha: 透明度
        linewidth: 线宽
        antialiased: 抗锯齿
        **kwargs: 传递给 matplotlib 的其他参数

    Returns:
        Poly3DCollection 对象

    Examples:
        >>> # 绘制不规则数据的三角曲面
        >>> x = rand(100)
        >>> y = rand(100)
        >>> z = sin(5*x) * cos(5*y)
        >>> plot_trisurf(x, y, z, cmap='viridis')
    """
    ax = _get_3d_axes(ax)

    x = _to_array(x).flatten()
    y = _to_array(y).flatten()
    z = _to_array(z).flatten()

    return ax.plot_trisurf(
        x, y, z, cmap=cmap, alpha=alpha,
        linewidth=linewidth, antialiased=antialiased, **kwargs
    )


def plot_surface(
    X: ArrayLike,
    Y: ArrayLike,
    Z: ArrayLike,
    ax: Optional[Axes3D] = None,
    **kwargs
) -> Any:
    """
    绘制曲面图（surface 函数的别名）

    这是为了与 MATLAB 命名习惯保持一致

    Args:
        X: x 网格
        Y: y 网格
        Z: z 值
        ax: 目标 3D 坐标轴
        **kwargs: 传递给 surface 的其他参数

    Returns:
        Poly3DCollection 对象

    Examples:
        >>> x = linspace(-3, 3, 50)
        >>> y = linspace(-3, 3, 50)
        >>> X, Y = meshgrid(x, y)
        >>> Z = sin(sqrt(X**2 + Y**2))
        >>> plot_surface(X, Y, Z)
    """
    return surface(X, Y, Z, ax=ax, **kwargs)


def meshgrid(
    x: ArrayLike,
    y: ArrayLike,
    z: Optional[ArrayLike] = None,
    indexing: str = 'xy'
) -> Tuple:
    """
    创建网格坐标

    Args:
        x: x 坐标向量
        y: y 坐标向量
        z: z 坐标向量（可选）
        indexing: 索引方式 ('xy' 或 'ij')

    Returns:
        网格坐标元组

    Examples:
        >>> x = linspace(-1, 1, 10)
        >>> y = linspace(-1, 1, 10)
        >>> X, Y = meshgrid(x, y)
    """
    from hala.numeric.matrix import Matrix

    x = _to_array(x)
    y = _to_array(y)

    if z is None:
        X, Y = np.meshgrid(x, y, indexing=indexing)
        return Matrix(X, copy=False), Matrix(Y, copy=False)
    else:
        z = _to_array(z)
        X, Y, Z = np.meshgrid(x, y, z, indexing=indexing)
        return Matrix(X, copy=False), Matrix(Y, copy=False), Matrix(Z, copy=False)
