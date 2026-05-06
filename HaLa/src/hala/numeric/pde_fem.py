"""
HaLa 有限元方法 (FEM) 模块

提供 1D/2D 有限元求解器，支持三角形和四边形网格，
可求解椭圆型、抛物型偏微分方程。
"""

from typing import Union, Callable, Tuple, Optional, List, Dict, Any
import numpy as np
from hala.numeric.matrix import Matrix, ArrayLike


# ============================================================
# 网格数据结构
# ============================================================

class FEMesh:
    """有限元网格"""

    def __init__(self, nodes: ArrayLike, elements: ArrayLike, element_type: str = "triangle"):
        """
        Args:
            nodes: 节点坐标数组，形状 (n_nodes, dim)
            elements: 单元连接数组，形状 (n_elements, nodes_per_element)
            element_type: 'triangle', 'quad', 'line'
        """
        self.nodes = np.asarray(nodes, dtype=float)
        self.elements = np.asarray(elements, dtype=int)
        self.element_type = element_type
        self.n_nodes = len(self.nodes)
        self.n_elements = len(self.elements)
        self.dim = self.nodes.shape[1] if self.nodes.ndim > 1 else 1

    @staticmethod
    def unit_interval(n_elements: int = 10) -> "FEMesh":
        """生成 [0,1] 上的均匀一维网格"""
        nodes = np.linspace(0, 1, n_elements + 1).reshape(-1, 1)
        elements = np.column_stack([np.arange(n_elements), np.arange(1, n_elements + 1)])
        return FEMesh(nodes, elements, "line")

    @staticmethod
    def unit_square(nx: int = 10, ny: int = 10) -> "FEMesh":
        """生成 [0,1]x[0,1] 上的三角形网格"""
        x = np.linspace(0, 1, nx + 1)
        y = np.linspace(0, 1, ny + 1)
        xx, yy = np.meshgrid(x, y)
        nodes = np.column_stack([xx.ravel(), yy.ravel()])

        elements = []
        for j in range(ny):
            for i in range(nx):
                n0 = j * (nx + 1) + i
                n1 = n0 + 1
                n2 = n0 + (nx + 1)
                n3 = n2 + 1
                elements.append([n0, n1, n2])
                elements.append([n1, n3, n2])

        return FEMesh(nodes, np.array(elements), "triangle")

    @staticmethod
    def rectangle(x_range, y_range, nx=10, ny=10) -> "FEMesh":
        """生成矩形区域上的三角形网格"""
        x = np.linspace(x_range[0], x_range[1], nx + 1)
        y = np.linspace(y_range[0], y_range[1], ny + 1)
        xx, yy = np.meshgrid(x, y)
        nodes = np.column_stack([xx.ravel(), yy.ravel()])

        elements = []
        for j in range(ny):
            for i in range(nx):
                n0 = j * (nx + 1) + i
                n1 = n0 + 1
                n2 = n0 + (nx + 1)
                n3 = n2 + 1
                elements.append([n0, n1, n2])
                elements.append([n1, n3, n2])

        return FEMesh(nodes, np.array(elements), "triangle")

    def boundary_nodes(self) -> np.ndarray:
        """返回边界节点索引"""
        if self.dim == 1:
            return np.array([0, self.n_nodes - 1])

        # 2D: 找到只属于一个单元的边
        edge_count = {}
        for elem in self.elements:
            n_local = len(elem)
            for i in range(n_local):
                edge = tuple(sorted([elem[i], elem[(i + 1) % n_local]]))
                edge_count[edge] = edge_count.get(edge, 0) + 1

        boundary = set()
        for edge, count in edge_count.items():
            if count == 1:
                boundary.update(edge)
        return np.array(sorted(boundary))


# ============================================================
# 有限元求解器
# ============================================================

class FEMSolver:
    """有限元求解器"""

    def __init__(self, mesh: FEMesh):
        self.mesh = mesh

    def solve_poisson(
        self,
        f: Callable,
        bc_dirichlet: Optional[Dict[int, float]] = None,
        bc_neumann: Optional[Dict[int, float]] = None,
    ) -> np.ndarray:
        """
        求解 Poisson 方程: -∇²u = f

        Args:
            f: 源项函数 f(x) 或 f(x,y)
            bc_dirichlet: Dirichlet 边界条件 {节点索引: 值}
            bc_neumann: Neumann 边界条件 {节点索引: 通量值}

        Returns:
            节点处的解向量
        """
        K = self._assemble_stiffness()
        F = self._assemble_load(f)

        if bc_neumann:
            for node_idx, flux in bc_neumann.items():
                F[node_idx] += flux

        if bc_dirichlet is None:
            bc_dirichlet = {}

        u = self._apply_bc_and_solve(K, F, bc_dirichlet)
        return u

    def solve_diffusion(
        self,
        kappa: Union[float, Callable],
        f: Callable,
        bc_dirichlet: Optional[Dict[int, float]] = None,
    ) -> np.ndarray:
        """
        求解扩散方程: -∇·(κ∇u) = f

        Args:
            kappa: 扩散系数（常数或函数）
            f: 源项函数
            bc_dirichlet: Dirichlet 边界条件

        Returns:
            节点处的解向量
        """
        K = self._assemble_stiffness(kappa)
        F = self._assemble_load(f)

        if bc_dirichlet is None:
            bc_dirichlet = {}

        return self._apply_bc_and_solve(K, F, bc_dirichlet)

    def solve_helmholtz(
        self,
        k_wave: float,
        f: Callable,
        bc_dirichlet: Optional[Dict[int, float]] = None,
    ) -> np.ndarray:
        """
        求解 Helmholtz 方程: -∇²u - k²u = f

        Args:
            k_wave: 波数
            f: 源项函数
            bc_dirichlet: Dirichlet 边界条件

        Returns:
            节点处的解向量
        """
        K = self._assemble_stiffness()
        M = self._assemble_mass()
        F = self._assemble_load(f)

        A = K - k_wave ** 2 * M

        if bc_dirichlet is None:
            bc_dirichlet = {}

        return self._apply_bc_and_solve(A, F, bc_dirichlet)

    def solve_heat_transient(
        self,
        f: Callable,
        u0: ArrayLike,
        t_span: Tuple[float, float],
        dt: float,
        bc_dirichlet: Optional[Dict[int, float]] = None,
        theta: float = 0.5,
    ) -> Tuple[np.ndarray, np.ndarray]:
        """
        求解瞬态热传导方程: ∂u/∂t - ∇²u = f

        使用 θ-方法时间推进（θ=0 显式, θ=0.5 Crank-Nicolson, θ=1 隐式）

        Args:
            f: 源项函数 f(x) 或 f(x,y)
            u0: 初始温度分布
            t_span: 时间区间
            dt: 时间步长
            bc_dirichlet: Dirichlet 边界条件
            theta: θ-方法参数

        Returns:
            (时间数组, 解数组)，解数组形状 (n_times, n_nodes)
        """
        K = self._assemble_stiffness()
        M = self._assemble_mass()
        F = self._assemble_load(f)

        if bc_dirichlet is None:
            bc_dirichlet = {}

        u = np.asarray(u0, dtype=float).copy()
        t0, tf = t_span
        t = t0

        times = [t0]
        solutions = [u.copy()]

        A_lhs = M + theta * dt * K
        A_rhs = M - (1 - theta) * dt * K

        while t < tf - 1e-14:
            if t + dt > tf:
                dt = tf - t

            rhs = A_rhs @ u + dt * F

            # 应用边界条件
            u_new = self._apply_bc_and_solve(A_lhs.copy(), rhs.copy(), bc_dirichlet)

            t += dt
            u = u_new
            times.append(t)
            solutions.append(u.copy())

        return np.array(times), np.array(solutions)

    # ============================================================
    # 矩阵组装
    # ============================================================

    def _assemble_stiffness(self, kappa=None) -> np.ndarray:
        """组装刚度矩阵"""
        n = self.mesh.n_nodes
        K = np.zeros((n, n))

        if self.mesh.element_type == "line":
            self._assemble_stiffness_1d(K, kappa)
        elif self.mesh.element_type == "triangle":
            self._assemble_stiffness_tri(K, kappa)
        elif self.mesh.element_type == "quad":
            self._assemble_stiffness_quad(K, kappa)

        return K

    def _assemble_stiffness_1d(self, K, kappa):
        """一维线性单元刚度矩阵组装"""
        for elem in self.mesh.elements:
            i, j = elem[0], elem[1]
            x0, x1 = self.mesh.nodes[i, 0], self.mesh.nodes[j, 0]
            h = abs(x1 - x0)

            if kappa is not None:
                xm = (x0 + x1) / 2
                k_val = kappa(xm) if callable(kappa) else kappa
            else:
                k_val = 1.0

            ke = k_val / h * np.array([[1, -1], [-1, 1]])
            for a in range(2):
                for b in range(2):
                    K[elem[a], elem[b]] += ke[a, b]

    def _assemble_stiffness_tri(self, K, kappa):
        """三角形线性单元刚度矩阵组装"""
        for elem in self.mesh.elements:
            coords = self.mesh.nodes[elem]
            x1, y1 = coords[0]
            x2, y2 = coords[1]
            x3, y3 = coords[2]

            area = 0.5 * abs((x2 - x1) * (y3 - y1) - (x3 - x1) * (y2 - y1))
            if area < 1e-15:
                continue

            # 形函数梯度
            b = np.array([y2 - y3, y3 - y1, y1 - y2]) / (2 * area)
            c = np.array([x3 - x2, x1 - x3, x2 - x1]) / (2 * area)

            if kappa is not None:
                xc = np.mean(coords[:, 0])
                yc = np.mean(coords[:, 1])
                k_val = kappa(xc, yc) if callable(kappa) else kappa
            else:
                k_val = 1.0

            ke = k_val * area * (np.outer(b, b) + np.outer(c, c))
            for a in range(3):
                for bb in range(3):
                    K[elem[a], elem[bb]] += ke[a, bb]

    def _assemble_stiffness_quad(self, K, kappa):
        """四边形双线性单元刚度矩阵组装（2x2 Gauss 积分）"""
        gp = 1.0 / np.sqrt(3)
        gauss_pts = [(-gp, -gp), (gp, -gp), (gp, gp), (-gp, gp)]
        gauss_wts = [1.0, 1.0, 1.0, 1.0]

        for elem in self.mesh.elements:
            coords = self.mesh.nodes[elem]
            ke = np.zeros((4, 4))

            for (xi, eta), w in zip(gauss_pts, gauss_wts):
                dN_dxi = np.array([
                    [-(1 - eta), (1 - eta), (1 + eta), -(1 + eta)],
                    [-(1 - xi), -(1 + xi), (1 + xi), (1 - xi)]
                ]) / 4.0

                J = dN_dxi @ coords
                detJ = np.linalg.det(J)
                if abs(detJ) < 1e-15:
                    continue

                dN_dx = np.linalg.solve(J, dN_dxi)

                if kappa is not None:
                    N = np.array([(1-xi)*(1-eta), (1+xi)*(1-eta),
                                  (1+xi)*(1+eta), (1-xi)*(1+eta)]) / 4.0
                    pt = N @ coords
                    k_val = kappa(*pt) if callable(kappa) else kappa
                else:
                    k_val = 1.0

                ke += k_val * w * detJ * (dN_dx.T @ dN_dx)

            for a in range(4):
                for b in range(4):
                    K[elem[a], elem[b]] += ke[a, b]

    def _assemble_mass(self) -> np.ndarray:
        """组装质量矩阵"""
        n = self.mesh.n_nodes
        M = np.zeros((n, n))

        if self.mesh.element_type == "line":
            for elem in self.mesh.elements:
                i, j = elem[0], elem[1]
                h = abs(self.mesh.nodes[j, 0] - self.mesh.nodes[i, 0])
                me = h / 6.0 * np.array([[2, 1], [1, 2]])
                for a in range(2):
                    for b in range(2):
                        M[elem[a], elem[b]] += me[a, b]

        elif self.mesh.element_type == "triangle":
            for elem in self.mesh.elements:
                coords = self.mesh.nodes[elem]
                x1, y1 = coords[0]
                x2, y2 = coords[1]
                x3, y3 = coords[2]
                area = 0.5 * abs((x2 - x1) * (y3 - y1) - (x3 - x1) * (y2 - y1))
                me = area / 12.0 * np.array([[2, 1, 1], [1, 2, 1], [1, 1, 2]])
                for a in range(3):
                    for b in range(3):
                        M[elem[a], elem[b]] += me[a, b]

        return M

    def _assemble_load(self, f: Callable) -> np.ndarray:
        """组装载荷向量"""
        n = self.mesh.n_nodes
        F = np.zeros(n)

        if self.mesh.element_type == "line":
            for elem in self.mesh.elements:
                i, j = elem[0], elem[1]
                x0, x1 = self.mesh.nodes[i, 0], self.mesh.nodes[j, 0]
                h = abs(x1 - x0)
                xm = (x0 + x1) / 2
                f_val = f(xm)
                F[i] += f_val * h / 2
                F[j] += f_val * h / 2

        elif self.mesh.element_type == "triangle":
            for elem in self.mesh.elements:
                coords = self.mesh.nodes[elem]
                x1, y1 = coords[0]
                x2, y2 = coords[1]
                x3, y3 = coords[2]
                area = 0.5 * abs((x2 - x1) * (y3 - y1) - (x3 - x1) * (y2 - y1))
                xc = np.mean(coords[:, 0])
                yc = np.mean(coords[:, 1])
                f_val = f(xc, yc)
                for a in range(3):
                    F[elem[a]] += f_val * area / 3

        return F

    def _apply_bc_and_solve(
        self, A: np.ndarray, b: np.ndarray, bc_dirichlet: Dict[int, float]
    ) -> np.ndarray:
        """应用 Dirichlet 边界条件并求解"""
        for node_idx, val in bc_dirichlet.items():
            A[node_idx, :] = 0
            A[:, node_idx] = 0
            A[node_idx, node_idx] = 1.0
            b[node_idx] = val
            # 修正右端向量
            b -= A[:, node_idx] * val
            b[node_idx] = val

        return np.linalg.solve(A, b)


# ============================================================
# 便捷函数
# ============================================================

def solve_poisson_1d(
    f: Callable,
    n_elements: int = 50,
    bc_left: float = 0.0,
    bc_right: float = 0.0,
) -> Tuple[np.ndarray, np.ndarray]:
    """
    求解一维 Poisson 方程 -u'' = f(x) on [0,1]

    Args:
        f: 源项函数
        n_elements: 单元数量
        bc_left: 左边界值
        bc_right: 右边界值

    Returns:
        (节点坐标, 解向量)
    """
    mesh = FEMesh.unit_interval(n_elements)
    solver = FEMSolver(mesh)
    bc = {0: bc_left, mesh.n_nodes - 1: bc_right}
    u = solver.solve_poisson(f, bc_dirichlet=bc)
    return mesh.nodes.ravel(), u


def solve_poisson_2d(
    f: Callable,
    nx: int = 20,
    ny: int = 20,
    bc_value: float = 0.0,
) -> Tuple[np.ndarray, np.ndarray]:
    """
    求解二维 Poisson 方程 -∇²u = f(x,y) on [0,1]²

    边界条件: u = bc_value on ∂Ω

    Args:
        f: 源项函数 f(x, y)
        nx, ny: x/y 方向单元数
        bc_value: 边界值

    Returns:
        (节点坐标数组, 解向量)
    """
    mesh = FEMesh.unit_square(nx, ny)
    solver = FEMSolver(mesh)
    boundary = mesh.boundary_nodes()
    bc = {int(idx): bc_value for idx in boundary}
    u = solver.solve_poisson(f, bc_dirichlet=bc)
    return mesh.nodes, u


__all__ = [
    "FEMesh",
    "FEMSolver",
    "solve_poisson_1d",
    "solve_poisson_2d",
]
