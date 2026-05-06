"""
HaLa Finite Element Assembly Module

Provides global stiffness/mass matrix assembly, boundary condition application
(Dirichlet, Neumann), static linear solver, modal analysis, Newmark-beta
transient integration, Newton-Raphson nonlinear solver, stress/strain
recovery, and Von Mises stress computation. Pure NumPy.
"""

import numpy as np
from typing import (
    Dict, List, Tuple, Optional, Callable, Any, Union,
)
from dataclasses import dataclass, field

from hala.fem.elements import (
    Element, get_element,
    d_matrix_plane_stress, d_matrix_plane_strain, d_matrix_3d,
)


# ---------------------------------------------------------------------------
# Mesh connectivity helper
# ---------------------------------------------------------------------------

@dataclass
class FEMesh:
    """
    Lightweight finite-element mesh container.

    Parameters
    ----------
    nodes : ndarray, shape (n_nodes, n_dim)
        Nodal coordinates.
    elements : ndarray, shape (n_elements, nodes_per_element)
        Connectivity (0-based node indices).
    element_type : str
        Element type name (e.g. ``"tri3"``, ``"quad4"``).
    """
    nodes: np.ndarray
    elements: np.ndarray
    element_type: str

    @property
    def n_nodes(self) -> int:
        return self.nodes.shape[0]

    @property
    def n_elements(self) -> int:
        return self.elements.shape[0]

    @property
    def n_dim(self) -> int:
        return self.nodes.shape[1]

    @property
    def n_dof(self) -> int:
        return self.n_nodes * self.n_dim


# ---------------------------------------------------------------------------
# Global Assembly
# ---------------------------------------------------------------------------

def assemble_stiffness(mesh: FEMesh, D: np.ndarray,
                       thickness: float = 1.0) -> np.ndarray:
    """
    Assemble the global stiffness matrix.

    Parameters
    ----------
    mesh : FEMesh
    D : ndarray
        Constitutive matrix (3x3 for 2-D, 6x6 for 3-D).
    thickness : float
        Element thickness (2-D only).

    Returns
    -------
    K : ndarray, shape (n_dof, n_dof)
    """
    elem = get_element(mesh.element_type)
    ndim = mesh.n_dim
    ndof = mesh.n_dof
    K = np.zeros((ndof, ndof))

    for e in range(mesh.n_elements):
        conn = mesh.elements[e]
        coords = mesh.nodes[conn]
        Ke = elem.stiffness_matrix(coords, D, thickness)
        # Scatter into global
        dofs = _element_dofs(conn, ndim)
        for i, gi in enumerate(dofs):
            for j, gj in enumerate(dofs):
                K[gi, gj] += Ke[i, j]
    return K


def assemble_mass(mesh: FEMesh, rho: float = 1.0,
                  thickness: float = 1.0,
                  lumped: bool = False) -> np.ndarray:
    """
    Assemble the global mass matrix.

    Parameters
    ----------
    mesh : FEMesh
    rho : float
        Mass density.
    thickness : float
    lumped : bool
        If True, return a diagonal (lumped) mass matrix.

    Returns
    -------
    M : ndarray, shape (n_dof, n_dof)
    """
    elem = get_element(mesh.element_type)
    ndim = mesh.n_dim
    ndof = mesh.n_dof
    M = np.zeros((ndof, ndof))

    for e in range(mesh.n_elements):
        conn = mesh.elements[e]
        coords = mesh.nodes[conn]
        Me = elem.mass_matrix(coords, rho, thickness, lumped=lumped)
        dofs = _element_dofs(conn, ndim)
        for i, gi in enumerate(dofs):
            for j, gj in enumerate(dofs):
                M[gi, gj] += Me[i, j]
    return M


def assemble_load_vector(mesh: FEMesh,
                         body_force: Optional[np.ndarray] = None,
                         thickness: float = 1.0) -> np.ndarray:
    """
    Assemble a global load vector from a constant body force.

    Parameters
    ----------
    mesh : FEMesh
    body_force : ndarray, shape (n_dim,) or None
        Body force per unit volume.  If None, returns zeros.
    thickness : float
        Element thickness (2-D only).

    Returns
    -------
    F : ndarray, shape (n_dof,)
    """
    ndof = mesh.n_dof
    F = np.zeros(ndof)
    if body_force is None:
        return F
    elem = get_element(mesh.element_type)
    ndim = mesh.n_dim
    bf = np.asarray(body_force, dtype=float).reshape(-1)
    if bf.shape != (ndim,):
        raise ValueError(
            f"body_force must have shape ({ndim},), got {bf.shape}"
        )
    if thickness <= 0.0:
        raise ValueError(f"thickness must be positive, got {thickness}")

    qp, qw = elem.default_quadrature()
    for e in range(mesh.n_elements):
        conn = mesh.elements[e]
        coords = mesh.nodes[conn]
        dofs = _element_dofs(conn, ndim)
        fe = np.zeros(len(dofs))
        for pt, w in zip(qp, qw):
            N = elem.shape_functions(pt)
            dN = elem.shape_derivatives(pt)
            J = dN @ coords
            det_J = abs(np.linalg.det(J))
            factor = w * det_J
            if ndim == 2:
                factor *= thickness
            for a in range(elem.n_nodes):
                for d in range(ndim):
                    fe[ndim * a + d] += N[a] * bf[d] * factor
        for i, gi in enumerate(dofs):
            F[gi] += fe[i]
    return F


def _element_dofs(conn: np.ndarray, ndim: int) -> np.ndarray:
    """Map element connectivity to global DOF indices."""
    dofs = []
    for node in conn:
        for d in range(ndim):
            dofs.append(ndim * node + d)
    return np.array(dofs, dtype=int)


# ---------------------------------------------------------------------------
# Boundary Conditions
# ---------------------------------------------------------------------------

@dataclass
class DirichletBC:
    """
    Dirichlet (essential) boundary condition.

    Parameters
    ----------
    node : int
        Node index.
    dof : int
        Local DOF at the node (0 = x, 1 = y, 2 = z).
    value : float
        Prescribed displacement value.
    """
    node: int
    dof: int
    value: float = 0.0

    @property
    def global_dof(self) -> int:
        """Not valid without knowing ndim; use helper."""
        return -1  # placeholder


@dataclass
class NeumannBC:
    """
    Neumann (natural) boundary condition -- point force.

    Parameters
    ----------
    node : int
    dof : int
    value : float
        Force magnitude.
    """
    node: int
    dof: int
    value: float = 0.0


def apply_dirichlet(K: np.ndarray, F: np.ndarray,
                    bcs: List[DirichletBC],
                    ndim: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    Apply Dirichlet BCs by the penalty method.

    Modifies copies of *K* and *F* and returns them.

    Parameters
    ----------
    K : ndarray, shape (n_dof, n_dof)
    F : ndarray, shape (n_dof,)
    bcs : list of DirichletBC
    ndim : int
        Number of spatial dimensions.

    Returns
    -------
    K_mod, F_mod : ndarray
    """
    K_mod = K.copy()
    F_mod = F.copy()
    penalty = 1e20 * np.max(np.abs(np.diag(K_mod))) if np.any(K_mod) else 1e30
    for bc in bcs:
        gdof = ndim * bc.node + bc.dof
        K_mod[gdof, gdof] += penalty
        F_mod[gdof] += penalty * bc.value
    return K_mod, F_mod


def apply_dirichlet_elimination(K: np.ndarray, F: np.ndarray,
                                bcs: List[DirichletBC],
                                ndim: int) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    Apply Dirichlet BCs by row/column elimination.

    Returns
    -------
    K_red : ndarray
        Reduced stiffness matrix.
    F_red : ndarray
        Reduced load vector.
    free_dofs : ndarray
        Indices of free DOFs.
    """
    n = K.shape[0]
    fixed = set()
    bc_vals = {}
    for bc in bcs:
        gdof = ndim * bc.node + bc.dof
        fixed.add(gdof)
        bc_vals[gdof] = bc.value
    free = np.array(sorted(set(range(n)) - fixed), dtype=int)

    # Adjust RHS for non-zero prescribed values
    F_mod = F.copy()
    for gdof, val in bc_vals.items():
        if val != 0.0:
            F_mod -= K[:, gdof] * val

    K_red = K[np.ix_(free, free)]
    F_red = F_mod[free]
    return K_red, F_red, free


def apply_neumann(F: np.ndarray, bcs: List[NeumannBC],
                  ndim: int) -> np.ndarray:
    """
    Apply Neumann (point force) BCs to the load vector.

    Returns a modified copy of *F*.
    """
    F_mod = F.copy()
    for bc in bcs:
        gdof = ndim * bc.node + bc.dof
        F_mod[gdof] += bc.value
    return F_mod


# ---------------------------------------------------------------------------
# Static Linear Solver
# ---------------------------------------------------------------------------

def solve_static(mesh: FEMesh, D: np.ndarray,
                 dirichlet_bcs: List[DirichletBC],
                 neumann_bcs: Optional[List[NeumannBC]] = None,
                 body_force: Optional[np.ndarray] = None,
                 thickness: float = 1.0) -> Dict[str, np.ndarray]:
    """
    Solve a static linear elasticity problem.

    Parameters
    ----------
    mesh : FEMesh
    D : ndarray
        Constitutive matrix.
    dirichlet_bcs : list of DirichletBC
    neumann_bcs : list of NeumannBC or None
    body_force : ndarray or None
    thickness : float

    Returns
    -------
    dict with ``displacements`` (n_nodes, n_dim), ``reaction_forces`` (n_dof,).
    """
    K = assemble_stiffness(mesh, D, thickness)
    F = assemble_load_vector(mesh, body_force, thickness=thickness)
    if neumann_bcs:
        F = apply_neumann(F, neumann_bcs, mesh.n_dim)

    K_red, F_red, free = apply_dirichlet_elimination(
        K, F, dirichlet_bcs, mesh.n_dim)

    u_free = np.linalg.solve(K_red, F_red)

    # Full displacement vector
    u = np.zeros(mesh.n_dof)
    for bc in dirichlet_bcs:
        gdof = mesh.n_dim * bc.node + bc.dof
        u[gdof] = bc.value
    u[free] = u_free

    reactions = K @ u - F
    displacements = u.reshape(mesh.n_nodes, mesh.n_dim)
    return {"displacements": displacements, "reaction_forces": reactions}


# ---------------------------------------------------------------------------
# Modal Analysis
# ---------------------------------------------------------------------------

def modal_analysis(mesh: FEMesh, D: np.ndarray,
                   rho: float = 1.0,
                   dirichlet_bcs: Optional[List[DirichletBC]] = None,
                   n_modes: int = 6,
                   thickness: float = 1.0) -> Dict[str, np.ndarray]:
    """
    Compute natural frequencies and mode shapes via generalised eigenvalue
    problem K phi = omega^2 M phi.

    Parameters
    ----------
    mesh : FEMesh
    D : ndarray
    rho : float
    dirichlet_bcs : list of DirichletBC or None
    n_modes : int
    thickness : float

    Returns
    -------
    dict with ``frequencies`` (Hz), ``angular_frequencies``,
    ``mode_shapes`` (n_modes, n_dof).
    """
    K = assemble_stiffness(mesh, D, thickness)
    M = assemble_mass(mesh, rho, thickness)

    if dirichlet_bcs:
        _, _, free = apply_dirichlet_elimination(
            K, np.zeros(mesh.n_dof), dirichlet_bcs, mesh.n_dim)
        K_r = K[np.ix_(free, free)]
        M_r = M[np.ix_(free, free)]
    else:
        K_r = K
        M_r = M
        free = np.arange(mesh.n_dof)

    # Solve generalised eigenvalue problem: K v = lam M v
    # Convert to standard: M^{-1} K v = lam v  (only for SPD M)
    try:
        L = np.linalg.cholesky(M_r)
        L_inv = np.linalg.inv(L)
        A = L_inv @ K_r @ L_inv.T
        eigvals, eigvecs_t = np.linalg.eigh(A)
        eigvecs_r = np.linalg.solve(L.T, eigvecs_t)
    except np.linalg.LinAlgError:
        # Fallback: direct solve
        M_inv = np.linalg.inv(M_r)
        eigvals, eigvecs_r = np.linalg.eig(M_inv @ K_r)
        idx = np.argsort(np.real(eigvals))
        eigvals = np.real(eigvals[idx])
        eigvecs_r = np.real(eigvecs_r[:, idx])

    # Keep only positive eigenvalues
    pos = eigvals > 1e-12
    eigvals = eigvals[pos]
    eigvecs_r = eigvecs_r[:, pos]

    n_modes = min(n_modes, len(eigvals))
    omega = np.sqrt(eigvals[:n_modes])
    freq = omega / (2.0 * np.pi)

    # Expand mode shapes to full DOF
    modes_full = np.zeros((n_modes, mesh.n_dof))
    for m in range(n_modes):
        modes_full[m, free] = eigvecs_r[:, m]

    return {
        "frequencies": freq,
        "angular_frequencies": omega,
        "mode_shapes": modes_full,
    }


# ---------------------------------------------------------------------------
# Newmark-Beta Transient Solver
# ---------------------------------------------------------------------------

def newmark_beta(mesh: FEMesh, D: np.ndarray, rho: float,
                 dirichlet_bcs: List[DirichletBC],
                 force_func: Callable[[float], np.ndarray],
                 dt: float, n_steps: int,
                 thickness: float = 1.0,
                 beta: float = 0.25, gamma: float = 0.5,
                 damping_alpha: float = 0.0,
                 damping_beta_coeff: float = 0.0) -> Dict[str, np.ndarray]:
    """
    Newmark-beta time integration for structural dynamics.

    M a + C v + K u = F(t)

    Rayleigh damping: C = alpha * M + beta_coeff * K.

    Parameters
    ----------
    mesh : FEMesh
    D : ndarray
    rho : float
    dirichlet_bcs : list of DirichletBC
    force_func : callable
        ``force_func(t) -> ndarray (n_dof,)``
    dt : float
        Time step.
    n_steps : int
    thickness : float
    beta, gamma : float
        Newmark parameters (default: average acceleration).
    damping_alpha, damping_beta_coeff : float
        Rayleigh damping coefficients.

    Returns
    -------
    dict with ``time``, ``displacements``, ``velocities``, ``accelerations``.
    Each displacement array has shape (n_steps+1, n_dof).
    """
    K = assemble_stiffness(mesh, D, thickness)
    M = assemble_mass(mesh, rho, thickness)
    C = damping_alpha * M + damping_beta_coeff * K

    ndof = mesh.n_dof
    ndim = mesh.n_dim

    # Identify free DOFs
    fixed_dofs = set()
    for bc in dirichlet_bcs:
        fixed_dofs.add(ndim * bc.node + bc.dof)
    free = np.array(sorted(set(range(ndof)) - fixed_dofs), dtype=int)

    # Reduced matrices
    Kr = K[np.ix_(free, free)]
    Mr = M[np.ix_(free, free)]
    Cr = C[np.ix_(free, free)]

    # Effective stiffness
    K_eff = Kr + gamma / (beta * dt) * Cr + 1.0 / (beta * dt ** 2) * Mr

    # Initial conditions
    u_hist = np.zeros((n_steps + 1, ndof))
    v_hist = np.zeros((n_steps + 1, ndof))
    a_hist = np.zeros((n_steps + 1, ndof))
    t_hist = np.linspace(0, n_steps * dt, n_steps + 1)

    # Initial acceleration: M a0 = F0 - K u0 - C v0
    F0 = force_func(0.0)
    rhs0 = F0[free] - Kr @ u_hist[0, free] - Cr @ v_hist[0, free]
    a_hist[0, free] = np.linalg.solve(Mr, rhs0)

    for step in range(n_steps):
        t_new = t_hist[step + 1]
        F_new = force_func(t_new)

        u_n = u_hist[step, free]
        v_n = v_hist[step, free]
        a_n = a_hist[step, free]

        # Predictors
        u_pred = u_n + dt * v_n + (0.5 - beta) * dt ** 2 * a_n
        v_pred = v_n + (1.0 - gamma) * dt * a_n

        # Effective load
        F_eff = (F_new[free]
                 + Mr @ (1.0 / (beta * dt ** 2) * u_pred
                         + 1.0 / (beta * dt) * v_n
                         + (0.5 / beta - 1.0) * a_n)
                 + Cr @ (gamma / (beta * dt) * u_pred
                         + (gamma / beta - 1.0) * v_n
                         + dt * (gamma / (2.0 * beta) - 1.0) * a_n))

        # Actually, use the standard Newmark formulation:
        # K_eff * u_{n+1} = F_eff
        # Recompute properly
        F_eff2 = (F_new[free]
                  + Mr @ (1.0 / (beta * dt ** 2) * u_n
                          + 1.0 / (beta * dt) * v_n
                          + (1.0 / (2.0 * beta) - 1.0) * a_n)
                  + Cr @ (gamma / (beta * dt) * u_n
                          + (gamma / beta - 1.0) * v_n
                          + dt * (gamma / (2.0 * beta) - 1.0) * a_n))

        u_new = np.linalg.solve(K_eff, F_eff2)
        a_new = (1.0 / (beta * dt ** 2)) * (u_new - u_n) \
                - 1.0 / (beta * dt) * v_n \
                - (1.0 / (2.0 * beta) - 1.0) * a_n
        v_new = v_n + dt * ((1.0 - gamma) * a_n + gamma * a_new)

        u_hist[step + 1, free] = u_new
        v_hist[step + 1, free] = v_new
        a_hist[step + 1, free] = a_new

    return {
        "time": t_hist,
        "displacements": u_hist,
        "velocities": v_hist,
        "accelerations": a_hist,
    }


# ---------------------------------------------------------------------------
# Newton-Raphson Nonlinear Solver
# ---------------------------------------------------------------------------

def newton_raphson(mesh: FEMesh,
                   tangent_func: Callable[[np.ndarray, FEMesh], np.ndarray],
                   residual_func: Callable[[np.ndarray, FEMesh], np.ndarray],
                   dirichlet_bcs: List[DirichletBC],
                   u0: Optional[np.ndarray] = None,
                   max_iter: int = 50,
                   tol: float = 1e-10) -> Dict[str, Any]:
    """
    Newton-Raphson solver for nonlinear FEM problems.

    At each iteration solves  K_t * delta_u = -R  where K_t is the tangent
    stiffness and R is the residual.

    Parameters
    ----------
    mesh : FEMesh
    tangent_func : callable
        ``tangent_func(u, mesh) -> K_t``  tangent stiffness at displacement *u*.
    residual_func : callable
        ``residual_func(u, mesh) -> R``  residual vector at displacement *u*.
    dirichlet_bcs : list of DirichletBC
    u0 : ndarray or None
        Initial guess (default: zeros).
    max_iter : int
    tol : float
        Convergence tolerance on residual norm.

    Returns
    -------
    dict with ``displacement``, ``converged``, ``iterations``,
    ``residual_norms``.
    """
    ndof = mesh.n_dof
    ndim = mesh.n_dim
    u = np.zeros(ndof) if u0 is None else u0.copy()

    # Apply prescribed displacements
    for bc in dirichlet_bcs:
        gdof = ndim * bc.node + bc.dof
        u[gdof] = bc.value

    fixed = set()
    for bc in dirichlet_bcs:
        fixed.add(ndim * bc.node + bc.dof)
    free = np.array(sorted(set(range(ndof)) - fixed), dtype=int)

    residual_norms = []
    converged = False

    for it in range(max_iter):
        R = residual_func(u, mesh)
        R_free = R[free]
        rnorm = np.linalg.norm(R_free)
        residual_norms.append(rnorm)

        if rnorm < tol:
            converged = True
            break

        Kt = tangent_func(u, mesh)
        Kt_r = Kt[np.ix_(free, free)]
        du = np.linalg.solve(Kt_r, -R_free)
        u[free] += du

    return {
        "displacement": u.reshape(mesh.n_nodes, ndim),
        "converged": converged,
        "iterations": len(residual_norms),
        "residual_norms": np.array(residual_norms),
    }


# ---------------------------------------------------------------------------
# Stress / Strain Recovery
# ---------------------------------------------------------------------------

def recover_stress_strain(mesh: FEMesh, D: np.ndarray,
                          displacements: np.ndarray) -> Dict[str, np.ndarray]:
    """
    Recover element-centroid stresses and strains from nodal displacements.

    Parameters
    ----------
    mesh : FEMesh
    D : ndarray
    displacements : ndarray, shape (n_nodes, n_dim)

    Returns
    -------
    dict with ``strains`` (n_elements, n_strain_components),
    ``stresses`` (n_elements, n_strain_components),
    ``centroids`` (n_elements, n_dim).
    """
    elem = get_element(mesh.element_type)
    ndim = mesh.n_dim
    u_flat = displacements.ravel()

    # Centroid in natural coordinates
    if mesh.element_type.lower() in ("tri3", "tri6"):
        xi_c = np.array([1.0 / 3.0, 1.0 / 3.0])
    elif mesh.element_type.lower() in ("tet4",):
        xi_c = np.array([0.25, 0.25, 0.25])
    else:
        xi_c = np.zeros(ndim)  # origin for quad/hex

    n_comp = 3 if ndim == 2 else 6
    strains = np.zeros((mesh.n_elements, n_comp))
    stresses = np.zeros((mesh.n_elements, n_comp))
    centroids = np.zeros((mesh.n_elements, ndim))

    for e in range(mesh.n_elements):
        conn = mesh.elements[e]
        coords = mesh.nodes[conn]
        centroids[e] = np.mean(coords, axis=0)
        dofs = _element_dofs(conn, ndim)
        ue = u_flat[dofs]
        B, _ = elem.b_matrix(xi_c, coords)
        eps = B @ ue
        sig = D @ eps
        strains[e] = eps
        stresses[e] = sig

    return {"strains": strains, "stresses": stresses, "centroids": centroids}


# ---------------------------------------------------------------------------
# Von Mises Stress
# ---------------------------------------------------------------------------

def von_mises_stress(stresses: np.ndarray, ndim: int = 2) -> np.ndarray:
    """
    Compute Von Mises equivalent stress from stress components.

    Parameters
    ----------
    stresses : ndarray, shape (n, 3) for 2-D or (n, 6) for 3-D
        Stress components in Voigt notation.
    ndim : int
        2 or 3.

    Returns
    -------
    vm : ndarray, shape (n,)
    """
    stresses = np.atleast_2d(stresses)
    if ndim == 2:
        # [sigma_xx, sigma_yy, tau_xy]
        sxx = stresses[:, 0]
        syy = stresses[:, 1]
        txy = stresses[:, 2]
        vm = np.sqrt(sxx ** 2 - sxx * syy + syy ** 2 + 3.0 * txy ** 2)
    elif ndim == 3:
        # [sigma_xx, sigma_yy, sigma_zz, tau_yz, tau_xz, tau_xy]
        sxx = stresses[:, 0]
        syy = stresses[:, 1]
        szz = stresses[:, 2]
        tyz = stresses[:, 3]
        txz = stresses[:, 4]
        txy = stresses[:, 5]
        vm = np.sqrt(0.5 * ((sxx - syy) ** 2 + (syy - szz) ** 2 + (szz - sxx) ** 2)
                     + 3.0 * (txy ** 2 + tyz ** 2 + txz ** 2))
    else:
        raise ValueError("ndim must be 2 or 3")
    return vm


# ---------------------------------------------------------------------------
# Convenience: full pipeline
# ---------------------------------------------------------------------------

def solve_and_postprocess(mesh: FEMesh, E: float, nu: float,
                          dirichlet_bcs: List[DirichletBC],
                          neumann_bcs: Optional[List[NeumannBC]] = None,
                          body_force: Optional[np.ndarray] = None,
                          plane: str = "stress",
                          thickness: float = 1.0) -> Dict[str, Any]:
    """
    One-call static solve + stress recovery + Von Mises.

    Parameters
    ----------
    mesh : FEMesh
    E : float
        Young's modulus.
    nu : float
        Poisson's ratio.
    dirichlet_bcs, neumann_bcs : list
    body_force : ndarray or None
    plane : str
        ``"stress"`` or ``"strain"`` (2-D only).
    thickness : float

    Returns
    -------
    dict with ``displacements``, ``reaction_forces``, ``strains``,
    ``stresses``, ``von_mises``, ``centroids``.
    """
    ndim = mesh.n_dim
    if ndim == 2:
        if plane == "stress":
            D = d_matrix_plane_stress(E, nu)
        else:
            D = d_matrix_plane_strain(E, nu)
    else:
        D = d_matrix_3d(E, nu)

    result = solve_static(mesh, D, dirichlet_bcs, neumann_bcs,
                          body_force, thickness)
    ss = recover_stress_strain(mesh, D, result["displacements"])
    vm = von_mises_stress(ss["stresses"], ndim)

    result.update(ss)
    result["von_mises"] = vm
    return result
