"""
HaLa Finite Element Elements Module

Provides element shape functions, derivatives, Gauss quadrature rules,
Jacobian computation, element stiffness/mass matrices, B-matrix and D-matrix
for linear elasticity. Supports Tri3, Tri6, Quad4, Quad8, Tet4, Hex8.
Pure NumPy.
"""

import numpy as np
from typing import (
    Dict, List, Tuple, Optional, Callable, Any, Union,
)
from dataclasses import dataclass, field


# ---------------------------------------------------------------------------
# Gauss Quadrature Rules
# ---------------------------------------------------------------------------

def gauss_1d(n: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    Return Gauss-Legendre points and weights on [-1, 1].

    Parameters
    ----------
    n : int
        Number of quadrature points (1..5 supported).

    Returns
    -------
    points : ndarray, shape (n,)
    weights : ndarray, shape (n,)
    """
    rules = {
        1: (np.array([0.0]),
            np.array([2.0])),
        2: (np.array([-1.0 / np.sqrt(3.0), 1.0 / np.sqrt(3.0)]),
            np.array([1.0, 1.0])),
        3: (np.array([-np.sqrt(3.0 / 5.0), 0.0, np.sqrt(3.0 / 5.0)]),
            np.array([5.0 / 9.0, 8.0 / 9.0, 5.0 / 9.0])),
        4: (np.array([-0.8611363116, -0.3399810436,
                       0.3399810436,  0.8611363116]),
            np.array([0.3478548451, 0.6521451549,
                      0.6521451549, 0.3478548451])),
        5: (np.array([-0.9061798459, -0.5384693101, 0.0,
                       0.5384693101,  0.9061798459]),
            np.array([0.2369268851, 0.4786286705, 0.5688888889,
                      0.4786286705, 0.2369268851])),
    }
    if n not in rules:
        raise ValueError(f"gauss_1d supports n=1..5, got {n}")
    return rules[n]


def gauss_triangle(order: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    Gauss quadrature on the reference triangle (0,0)-(1,0)-(0,1).

    Parameters
    ----------
    order : int
        1 (1 pt), 2 (3 pts), or 3 (4 pts).

    Returns
    -------
    points : ndarray, shape (npts, 2)  -- (xi, eta) coordinates
    weights : ndarray, shape (npts,)   -- includes the 0.5 area factor
    """
    if order == 1:
        pts = np.array([[1.0 / 3.0, 1.0 / 3.0]])
        wts = np.array([0.5])
    elif order == 2:
        pts = np.array([
            [1.0 / 6.0, 1.0 / 6.0],
            [2.0 / 3.0, 1.0 / 6.0],
            [1.0 / 6.0, 2.0 / 3.0],
        ])
        wts = np.array([1.0 / 6.0, 1.0 / 6.0, 1.0 / 6.0])
    elif order == 3:
        pts = np.array([
            [1.0 / 3.0, 1.0 / 3.0],
            [1.0 / 5.0, 1.0 / 5.0],
            [3.0 / 5.0, 1.0 / 5.0],
            [1.0 / 5.0, 3.0 / 5.0],
        ])
        wts = np.array([-27.0 / 96.0, 25.0 / 96.0, 25.0 / 96.0, 25.0 / 96.0])
    else:
        raise ValueError(f"gauss_triangle supports order=1,2,3, got {order}")
    return pts, wts


def gauss_quad(nx: int, ny: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    Tensor-product Gauss quadrature on [-1,1]^2.

    Parameters
    ----------
    nx, ny : int
        Number of points in each direction.

    Returns
    -------
    points : ndarray, shape (nx*ny, 2)
    weights : ndarray, shape (nx*ny,)
    """
    px, wx = gauss_1d(nx)
    py, wy = gauss_1d(ny)
    pts = []
    wts = []
    for i in range(nx):
        for j in range(ny):
            pts.append([px[i], py[j]])
            wts.append(wx[i] * wy[j])
    return np.array(pts), np.array(wts)


def gauss_tet(order: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    Gauss quadrature on the reference tetrahedron
    (0,0,0)-(1,0,0)-(0,1,0)-(0,0,1).

    Parameters
    ----------
    order : int
        1 (1 pt) or 2 (4 pts).

    Returns
    -------
    points : ndarray, shape (npts, 3)
    weights : ndarray, shape (npts,)  -- includes 1/6 volume factor
    """
    if order == 1:
        pts = np.array([[0.25, 0.25, 0.25]])
        wts = np.array([1.0 / 6.0])
    elif order == 2:
        a = 0.1381966011250105
        b = 0.5854101966249685
        pts = np.array([
            [a, a, a],
            [b, a, a],
            [a, b, a],
            [a, a, b],
        ])
        wts = np.array([1.0 / 24.0] * 4)
    else:
        raise ValueError(f"gauss_tet supports order=1,2, got {order}")
    return pts, wts


def gauss_hex(nx: int, ny: int, nz: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    Tensor-product Gauss quadrature on [-1,1]^3.

    Parameters
    ----------
    nx, ny, nz : int

    Returns
    -------
    points : ndarray, shape (nx*ny*nz, 3)
    weights : ndarray, shape (nx*ny*nz,)
    """
    px, wx = gauss_1d(nx)
    py, wy = gauss_1d(ny)
    pz, wz = gauss_1d(nz)
    pts = []
    wts = []
    for i in range(nx):
        for j in range(ny):
            for k in range(nz):
                pts.append([px[i], py[j], pz[k]])
                wts.append(wx[i] * wy[j] * wz[k])
    return np.array(pts), np.array(wts)


# ---------------------------------------------------------------------------
# D-matrix (constitutive) for linear elasticity
# ---------------------------------------------------------------------------

def d_matrix_plane_stress(E: float, nu: float) -> np.ndarray:
    """
    Plane-stress constitutive matrix (3x3).

    Parameters
    ----------
    E : float
        Young's modulus.
    nu : float
        Poisson's ratio.
    """
    c = E / (1.0 - nu * nu)
    return c * np.array([
        [1.0,  nu,  0.0],
        [nu,  1.0,  0.0],
        [0.0, 0.0, (1.0 - nu) / 2.0],
    ])


def d_matrix_plane_strain(E: float, nu: float) -> np.ndarray:
    """
    Plane-strain constitutive matrix (3x3).
    """
    c = E / ((1.0 + nu) * (1.0 - 2.0 * nu))
    return c * np.array([
        [1.0 - nu,      nu,       0.0],
        [nu,       1.0 - nu,      0.0],
        [0.0,      0.0,      (1.0 - 2.0 * nu) / 2.0],
    ])


def d_matrix_3d(E: float, nu: float) -> np.ndarray:
    """
    3-D isotropic linear elastic constitutive matrix (6x6).

    Voigt ordering: [sigma_xx, sigma_yy, sigma_zz, tau_yz, tau_xz, tau_xy].
    """
    lam = E * nu / ((1.0 + nu) * (1.0 - 2.0 * nu))
    mu = E / (2.0 * (1.0 + nu))
    D = np.zeros((6, 6))
    D[0, 0] = D[1, 1] = D[2, 2] = lam + 2.0 * mu
    D[0, 1] = D[0, 2] = D[1, 0] = D[1, 2] = D[2, 0] = D[2, 1] = lam
    D[3, 3] = D[4, 4] = D[5, 5] = mu
    return D


# ---------------------------------------------------------------------------
# Base Element Class
# ---------------------------------------------------------------------------

class Element:
    """
    Abstract base for isoparametric finite elements.

    Subclasses must implement :meth:`shape_functions` and
    :meth:`shape_derivatives`.
    """
    n_nodes: int = 0
    n_dim: int = 0
    name: str = "Element"

    def shape_functions(self, xi: np.ndarray) -> np.ndarray:
        """Evaluate shape functions at natural coordinate *xi*."""
        raise NotImplementedError

    def shape_derivatives(self, xi: np.ndarray) -> np.ndarray:
        """
        Evaluate shape function derivatives w.r.t. natural coordinates.

        Returns
        -------
        dN : ndarray, shape (n_dim, n_nodes)
        """
        raise NotImplementedError

    def jacobian(self, xi: np.ndarray, coords: np.ndarray) -> np.ndarray:
        """
        Compute the Jacobian matrix at *xi*.

        Parameters
        ----------
        xi : ndarray, shape (n_dim,)
        coords : ndarray, shape (n_nodes, n_dim)

        Returns
        -------
        J : ndarray, shape (n_dim, n_dim)
        """
        dN = self.shape_derivatives(xi)  # (n_dim, n_nodes)
        return dN @ coords  # (n_dim, n_dim)

    def b_matrix(self, xi: np.ndarray, coords: np.ndarray) -> Tuple[np.ndarray, float]:
        """
        Compute the strain-displacement (B) matrix.

        Parameters
        ----------
        xi : ndarray
        coords : ndarray, shape (n_nodes, n_dim)

        Returns
        -------
        B : ndarray
        det_J : float
        """
        dN = self.shape_derivatives(xi)
        J = dN @ coords
        det_J = np.linalg.det(J)
        dN_dx = np.linalg.solve(J, dN)  # (n_dim, n_nodes)

        if self.n_dim == 2:
            nn = self.n_nodes
            B = np.zeros((3, 2 * nn))
            for i in range(nn):
                B[0, 2 * i]     = dN_dx[0, i]
                B[1, 2 * i + 1] = dN_dx[1, i]
                B[2, 2 * i]     = dN_dx[1, i]
                B[2, 2 * i + 1] = dN_dx[0, i]
        elif self.n_dim == 3:
            nn = self.n_nodes
            B = np.zeros((6, 3 * nn))
            for i in range(nn):
                B[0, 3 * i]     = dN_dx[0, i]
                B[1, 3 * i + 1] = dN_dx[1, i]
                B[2, 3 * i + 2] = dN_dx[2, i]
                B[3, 3 * i + 1] = dN_dx[2, i]
                B[3, 3 * i + 2] = dN_dx[1, i]
                B[4, 3 * i]     = dN_dx[2, i]
                B[4, 3 * i + 2] = dN_dx[0, i]
                B[5, 3 * i]     = dN_dx[1, i]
                B[5, 3 * i + 1] = dN_dx[0, i]
        else:
            raise ValueError("b_matrix only for 2D/3D elements")
        return B, det_J

    def stiffness_matrix(self, coords: np.ndarray, D: np.ndarray,
                         thickness: float = 1.0,
                         quad_points: Optional[np.ndarray] = None,
                         quad_weights: Optional[np.ndarray] = None) -> np.ndarray:
        """
        Compute the element stiffness matrix K_e = integral(B^T D B dV).

        Parameters
        ----------
        coords : ndarray, shape (n_nodes, n_dim)
        D : ndarray
            Constitutive matrix.
        thickness : float
            Thickness (2-D only).
        quad_points, quad_weights : ndarray or None
            If None, default quadrature is used.

        Returns
        -------
        K_e : ndarray
        """
        if quad_points is None or quad_weights is None:
            quad_points, quad_weights = self.default_quadrature()
        ndof = self.n_nodes * self.n_dim
        K = np.zeros((ndof, ndof))
        for qp, w in zip(quad_points, quad_weights):
            B, det_J = self.b_matrix(qp, coords)
            factor = w * abs(det_J)
            if self.n_dim == 2:
                factor *= thickness
            K += factor * (B.T @ D @ B)
        return K

    def mass_matrix(self, coords: np.ndarray, rho: float = 1.0,
                    thickness: float = 1.0,
                    quad_points: Optional[np.ndarray] = None,
                    quad_weights: Optional[np.ndarray] = None,
                    lumped: bool = False) -> np.ndarray:
        """
        Compute the element mass matrix M_e = integral(rho N^T N dV).

        Parameters
        ----------
        coords : ndarray, shape (n_nodes, n_dim)
        rho : float
            Mass density.
        thickness : float
        lumped : bool
            If True, return a diagonal (lumped) mass matrix.

        Returns
        -------
        M_e : ndarray
        """
        if quad_points is None or quad_weights is None:
            quad_points, quad_weights = self.default_quadrature()
        ndof = self.n_nodes * self.n_dim
        M = np.zeros((ndof, ndof))
        for qp, w in zip(quad_points, quad_weights):
            N = self.shape_functions(qp)  # (n_nodes,)
            dN = self.shape_derivatives(qp)
            J = dN @ coords
            det_J = np.linalg.det(J)
            # Build N-matrix for vector field
            Nmat = np.zeros((self.n_dim, ndof))
            for i in range(self.n_nodes):
                for d in range(self.n_dim):
                    Nmat[d, self.n_dim * i + d] = N[i]
            factor = w * abs(det_J) * rho
            if self.n_dim == 2:
                factor *= thickness
            M += factor * (Nmat.T @ Nmat)
        if lumped:
            row_sums = np.sum(M, axis=1)
            M = np.diag(row_sums)
        return M

    def default_quadrature(self) -> Tuple[np.ndarray, np.ndarray]:
        """Return default quadrature points and weights."""
        raise NotImplementedError


# ---------------------------------------------------------------------------
# 2-D Triangle Elements
# ---------------------------------------------------------------------------

class Tri3(Element):
    """3-node linear triangle on reference domain (0,0)-(1,0)-(0,1)."""
    n_nodes = 3
    n_dim = 2
    name = "Tri3"

    def shape_functions(self, xi: np.ndarray) -> np.ndarray:
        x, y = xi[0], xi[1]
        return np.array([1.0 - x - y, x, y])

    def shape_derivatives(self, xi: np.ndarray) -> np.ndarray:
        return np.array([
            [-1.0, 1.0, 0.0],   # dN/dxi
            [-1.0, 0.0, 1.0],   # dN/deta
        ])

    def default_quadrature(self):
        return gauss_triangle(1)


class Tri6(Element):
    """6-node quadratic triangle on reference domain (0,0)-(1,0)-(0,1)."""
    n_nodes = 6
    n_dim = 2
    name = "Tri6"

    def shape_functions(self, xi: np.ndarray) -> np.ndarray:
        L1 = 1.0 - xi[0] - xi[1]
        L2 = xi[0]
        L3 = xi[1]
        return np.array([
            L1 * (2.0 * L1 - 1.0),
            L2 * (2.0 * L2 - 1.0),
            L3 * (2.0 * L3 - 1.0),
            4.0 * L1 * L2,
            4.0 * L2 * L3,
            4.0 * L3 * L1,
        ])

    def shape_derivatives(self, xi: np.ndarray) -> np.ndarray:
        L1 = 1.0 - xi[0] - xi[1]
        L2 = xi[0]
        L3 = xi[1]
        dN_dxi = np.array([
            -(4.0 * L1 - 1.0),
             (4.0 * L2 - 1.0),
             0.0,
             4.0 * (L1 - L2),
             4.0 * L3,
            -4.0 * L3,
        ])
        dN_deta = np.array([
            -(4.0 * L1 - 1.0),
             0.0,
             (4.0 * L3 - 1.0),
            -4.0 * L2,
             4.0 * L2,
             4.0 * (L1 - L3),
        ])
        return np.array([dN_dxi, dN_deta])

    def default_quadrature(self):
        return gauss_triangle(2)


# ---------------------------------------------------------------------------
# 2-D Quadrilateral Elements
# ---------------------------------------------------------------------------

class Quad4(Element):
    """4-node bilinear quadrilateral on [-1,1]^2."""
    n_nodes = 4
    n_dim = 2
    name = "Quad4"

    def shape_functions(self, xi: np.ndarray) -> np.ndarray:
        s, t = xi[0], xi[1]
        return 0.25 * np.array([
            (1.0 - s) * (1.0 - t),
            (1.0 + s) * (1.0 - t),
            (1.0 + s) * (1.0 + t),
            (1.0 - s) * (1.0 + t),
        ])

    def shape_derivatives(self, xi: np.ndarray) -> np.ndarray:
        s, t = xi[0], xi[1]
        dN_ds = 0.25 * np.array([
            -(1.0 - t), (1.0 - t), (1.0 + t), -(1.0 + t),
        ])
        dN_dt = 0.25 * np.array([
            -(1.0 - s), -(1.0 + s), (1.0 + s), (1.0 - s),
        ])
        return np.array([dN_ds, dN_dt])

    def default_quadrature(self):
        return gauss_quad(2, 2)


class Quad8(Element):
    """8-node serendipity quadrilateral on [-1,1]^2."""
    n_nodes = 8
    n_dim = 2
    name = "Quad8"

    # Node ordering: corners 0-3, then mid-sides 4-7
    _node_xi = np.array([
        [-1, -1], [1, -1], [1, 1], [-1, 1],
        [0, -1], [1, 0], [0, 1], [-1, 0],
    ], dtype=float)

    def shape_functions(self, xi: np.ndarray) -> np.ndarray:
        s, t = xi[0], xi[1]
        N = np.empty(8)
        # Corner nodes
        N[0] = 0.25 * (1 - s) * (1 - t) * (-s - t - 1)
        N[1] = 0.25 * (1 + s) * (1 - t) * ( s - t - 1)
        N[2] = 0.25 * (1 + s) * (1 + t) * ( s + t - 1)
        N[3] = 0.25 * (1 - s) * (1 + t) * (-s + t - 1)
        # Mid-side nodes
        N[4] = 0.5 * (1 - s * s) * (1 - t)
        N[5] = 0.5 * (1 + s) * (1 - t * t)
        N[6] = 0.5 * (1 - s * s) * (1 + t)
        N[7] = 0.5 * (1 - s) * (1 - t * t)
        return N

    def shape_derivatives(self, xi: np.ndarray) -> np.ndarray:
        s, t = xi[0], xi[1]
        dN_ds = np.empty(8)
        dN_dt = np.empty(8)
        # Corner nodes
        dN_ds[0] = 0.25 * (1 - t) * (2 * s + t)
        dN_ds[1] = 0.25 * (1 - t) * (2 * s - t)
        dN_ds[2] = 0.25 * (1 + t) * (2 * s + t)
        dN_ds[3] = 0.25 * (1 + t) * (2 * s - t)
        dN_dt[0] = 0.25 * (1 - s) * (s + 2 * t)
        dN_dt[1] = 0.25 * (1 + s) * (-s + 2 * t)
        dN_dt[2] = 0.25 * (1 + s) * (s + 2 * t)
        dN_dt[3] = 0.25 * (1 - s) * (-s + 2 * t)
        # Mid-side nodes
        dN_ds[4] = -s * (1 - t)
        dN_ds[5] = 0.5 * (1 - t * t)
        dN_ds[6] = -s * (1 + t)
        dN_ds[7] = -0.5 * (1 - t * t)
        dN_dt[4] = -0.5 * (1 - s * s)
        dN_dt[5] = -t * (1 + s)
        dN_dt[6] = 0.5 * (1 - s * s)
        dN_dt[7] = -t * (1 - s)
        return np.array([dN_ds, dN_dt])

    def default_quadrature(self):
        return gauss_quad(3, 3)


# ---------------------------------------------------------------------------
# 3-D Tetrahedral Element
# ---------------------------------------------------------------------------

class Tet4(Element):
    """4-node linear tetrahedron on (0,0,0)-(1,0,0)-(0,1,0)-(0,0,1)."""
    n_nodes = 4
    n_dim = 3
    name = "Tet4"

    def shape_functions(self, xi: np.ndarray) -> np.ndarray:
        r, s, t = xi[0], xi[1], xi[2]
        return np.array([1.0 - r - s - t, r, s, t])

    def shape_derivatives(self, xi: np.ndarray) -> np.ndarray:
        return np.array([
            [-1.0, 1.0, 0.0, 0.0],  # dN/dr
            [-1.0, 0.0, 1.0, 0.0],  # dN/ds
            [-1.0, 0.0, 0.0, 1.0],  # dN/dt
        ])

    def default_quadrature(self):
        return gauss_tet(1)


# ---------------------------------------------------------------------------
# 3-D Hexahedral Element
# ---------------------------------------------------------------------------

class Hex8(Element):
    """8-node trilinear hexahedron on [-1,1]^3."""
    n_nodes = 8
    n_dim = 3
    name = "Hex8"

    # Natural coordinates of the 8 nodes
    _node_xi = np.array([
        [-1, -1, -1], [1, -1, -1], [1, 1, -1], [-1, 1, -1],
        [-1, -1,  1], [1, -1,  1], [1, 1,  1], [-1, 1,  1],
    ], dtype=float)

    def shape_functions(self, xi: np.ndarray) -> np.ndarray:
        s, t, u = xi[0], xi[1], xi[2]
        N = np.empty(8)
        for i in range(8):
            si, ti, ui = self._node_xi[i]
            N[i] = 0.125 * (1 + si * s) * (1 + ti * t) * (1 + ui * u)
        return N

    def shape_derivatives(self, xi: np.ndarray) -> np.ndarray:
        s, t, u = xi[0], xi[1], xi[2]
        dN = np.empty((3, 8))
        for i in range(8):
            si, ti, ui = self._node_xi[i]
            dN[0, i] = 0.125 * si * (1 + ti * t) * (1 + ui * u)
            dN[1, i] = 0.125 * (1 + si * s) * ti * (1 + ui * u)
            dN[2, i] = 0.125 * (1 + si * s) * (1 + ti * t) * ui
        return dN

    def default_quadrature(self):
        return gauss_hex(2, 2, 2)


# ---------------------------------------------------------------------------
# Utility: element by name
# ---------------------------------------------------------------------------

_ELEMENT_MAP: Dict[str, type] = {
    "tri3": Tri3, "tri6": Tri6,
    "quad4": Quad4, "quad8": Quad8,
    "tet4": Tet4, "hex8": Hex8,
}


def get_element(name: str) -> Element:
    """
    Instantiate an element by name.

    Parameters
    ----------
    name : str
        One of ``tri3``, ``tri6``, ``quad4``, ``quad8``, ``tet4``, ``hex8``
        (case-insensitive).

    Returns
    -------
    Element instance
    """
    key = name.strip().lower()
    if key not in _ELEMENT_MAP:
        raise ValueError(f"Unknown element '{name}'. "
                         f"Available: {list(_ELEMENT_MAP.keys())}")
    return _ELEMENT_MAP[key]()


# ---------------------------------------------------------------------------
# Convenience: compute B and D at a point
# ---------------------------------------------------------------------------

def compute_b_matrix(element: Element, xi: np.ndarray,
                     coords: np.ndarray) -> Tuple[np.ndarray, float]:
    """Shortcut for ``element.b_matrix(xi, coords)``."""
    return element.b_matrix(xi, coords)


def compute_stiffness(element: Element, coords: np.ndarray,
                      D: np.ndarray, thickness: float = 1.0) -> np.ndarray:
    """Shortcut for ``element.stiffness_matrix(coords, D, thickness)``."""
    return element.stiffness_matrix(coords, D, thickness)


def compute_mass(element: Element, coords: np.ndarray,
                 rho: float = 1.0, thickness: float = 1.0,
                 lumped: bool = False) -> np.ndarray:
    """Shortcut for ``element.mass_matrix(coords, rho, thickness, lumped=lumped)``."""
    return element.mass_matrix(coords, rho, thickness, lumped=lumped)
