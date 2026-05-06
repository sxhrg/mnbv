"""
HaLa 有限元网格生成

提供各种几何形状的网格生成功能。
"""

import numpy as np
from typing import Tuple, Optional

try:
    import fenics as fe
    HAS_FENICS = True
except ImportError:
    try:
        import dolfin as fe
        HAS_FENICS = True
    except ImportError:
        HAS_FENICS = False

from hala.fem.core import Mesh, _check_fenics


def unit_square_mesh(nx: int = 8, ny: int = 8,
                     diagonal: str = "right") -> Mesh:
    """
    创建单位正方形网格 [0,1] x [0,1]

    参数
    ----
    nx : int
        x 方向单元数
    ny : int
        y 方向单元数
    diagonal : str
        对角线方向 ("left", "right", "crossed")

    返回
    ----
    Mesh
        网格对象

    示例
    ----
    >>> mesh = unit_square_mesh(32, 32)
    """
    return Mesh.unit_square(nx, ny, diagonal)


def unit_cube_mesh(nx: int = 8, ny: int = 8, nz: int = 8) -> Mesh:
    """
    创建单位立方体网格 [0,1] x [0,1] x [0,1]

    参数
    ----
    nx, ny, nz : int
        各方向单元数

    返回
    ----
    Mesh
        网格对象
    """
    return Mesh.unit_cube(nx, ny, nz)


def rectangle_mesh(p0: Tuple[float, float], p1: Tuple[float, float],
                   nx: int, ny: int, diagonal: str = "right") -> Mesh:
    """
    创建矩形网格

    参数
    ----
    p0 : tuple
        左下角坐标 (x0, y0)
    p1 : tuple
        右上角坐标 (x1, y1)
    nx, ny : int
        各方向单元数
    diagonal : str
        对角线方向

    返回
    ----
    Mesh
        网格对象

    示例
    ----
    >>> mesh = rectangle_mesh((0, 0), (2, 1), 40, 20)
    """
    _check_fenics()
    mesh = fe.RectangleMesh(fe.Point(p0), fe.Point(p1), nx, ny, diagonal)
    return Mesh(mesh)


def box_mesh(p0: Tuple[float, float, float],
             p1: Tuple[float, float, float],
             nx: int, ny: int, nz: int) -> Mesh:
    """
    创建长方体网格

    参数
    ----
    p0 : tuple
        一个角点坐标 (x0, y0, z0)
    p1 : tuple
        对角点坐标 (x1, y1, z1)
    nx, ny, nz : int
        各方向单元数

    返回
    ----
    Mesh
        网格对象
    """
    _check_fenics()
    mesh = fe.BoxMesh(fe.Point(p0), fe.Point(p1), nx, ny, nz)
    return Mesh(mesh)


def circle_mesh(center: Tuple[float, float] = (0, 0),
                radius: float = 1.0,
                resolution: int = 16) -> Mesh:
    """
    创建圆形网格

    参数
    ----
    center : tuple
        圆心坐标
    radius : float
        半径
    resolution : int
        边界分辨率

    返回
    ----
    Mesh
        网格对象

    注意
    ----
    需要 mshr 模块（FEniCS 的网格生成组件）
    """
    _check_fenics()
    try:
        import mshr
        domain = mshr.Circle(fe.Point(center), radius)
        mesh = mshr.generate_mesh(domain, resolution)
        return Mesh(mesh)
    except ImportError:
        raise ImportError("圆形网格需要 mshr 模块")


def sphere_mesh(center: Tuple[float, float, float] = (0, 0, 0),
                radius: float = 1.0,
                resolution: int = 16) -> Mesh:
    """
    创建球形网格

    参数
    ----
    center : tuple
        球心坐标
    radius : float
        半径
    resolution : int
        分辨率

    返回
    ----
    Mesh
        网格对象
    """
    _check_fenics()
    try:
        import mshr
        domain = mshr.Sphere(fe.Point(center), radius)
        mesh = mshr.generate_mesh(domain, resolution)
        return Mesh(mesh)
    except ImportError:
        raise ImportError("球形网格需要 mshr 模块")


def polygon_mesh(vertices: np.ndarray, resolution: int = 16) -> Mesh:
    """
    创建多边形网格

    参数
    ----
    vertices : ndarray
        顶点坐标数组 (n x 2)
    resolution : int
        分辨率

    返回
    ----
    Mesh
        网格对象
    """
    _check_fenics()
    try:
        import mshr
        points = [fe.Point(v) for v in vertices]
        domain = mshr.Polygon(points)
        mesh = mshr.generate_mesh(domain, resolution)
        return Mesh(mesh)
    except ImportError:
        raise ImportError("多边形网格需要 mshr 模块")


def read_mesh(filename: str) -> Mesh:
    """
    从文件读取网格

    支持格式: XML, HDF5, XDMF

    参数
    ----
    filename : str
        文件路径

    返回
    ----
    Mesh
        网格对象

    示例
    ----
    >>> mesh = read_mesh("mesh.xml")
    >>> mesh = read_mesh("mesh.h5")
    """
    _check_fenics()

    if filename.endswith('.xml'):
        mesh = fe.Mesh(filename)
    elif filename.endswith('.h5') or filename.endswith('.hdf5'):
        mesh = fe.Mesh()
        hdf = fe.HDF5File(mesh.mpi_comm(), filename, "r")
        hdf.read(mesh, "/mesh", False)
        hdf.close()
    elif filename.endswith('.xdmf'):
        mesh = fe.Mesh()
        with fe.XDMFFile(filename) as f:
            f.read(mesh)
    else:
        raise ValueError(f"不支持的文件格式: {filename}")

    return Mesh(mesh)


def write_mesh(mesh: Mesh, filename: str):
    """
    将网格写入文件

    支持格式: XML, HDF5, XDMF, VTK

    参数
    ----
    mesh : Mesh
        网格对象
    filename : str
        文件路径

    示例
    ----
    >>> write_mesh(mesh, "output.xml")
    >>> write_mesh(mesh, "output.pvd")
    """
    _check_fenics()

    if filename.endswith('.xml'):
        fe.File(filename) << mesh._mesh
    elif filename.endswith('.h5') or filename.endswith('.hdf5'):
        hdf = fe.HDF5File(mesh._mesh.mpi_comm(), filename, "w")
        hdf.write(mesh._mesh, "/mesh")
        hdf.close()
    elif filename.endswith('.xdmf'):
        with fe.XDMFFile(filename) as f:
            f.write(mesh._mesh)
    elif filename.endswith('.pvd') or filename.endswith('.vtu'):
        fe.File(filename) << mesh._mesh
    else:
        raise ValueError(f"不支持的文件格式: {filename}")


def refine_mesh(mesh: Mesh, markers=None) -> Mesh:
    """
    细化网格

    参数
    ----
    mesh : Mesh
        原始网格
    markers : MeshFunction, optional
        单元标记（用于自适应细化）

    返回
    ----
    Mesh
        细化后的网格
    """
    _check_fenics()

    if markers is not None:
        refined = fe.refine(mesh._mesh, markers)
    else:
        refined = fe.refine(mesh._mesh)

    return Mesh(refined)
