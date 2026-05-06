"""
Physics Fluid Dynamics Module

Computational fluid dynamics: Navier-Stokes solvers (2D cavity flow,
channel flow), potential flow, boundary layer theory, pipe flow,
compressible flow relations, shock relations, vortex dynamics,
Lattice Boltzmann method, shallow water equations.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional, Dict, Sequence


# ====================== Incompressible Navier-Stokes (2D Cavity) ======================

def cavity_flow_2d(nx: int = 41, ny: int = 41, nt: int = 500,
                   dt: float = 0.001, rho: float = 1.0,
                   nu: float = 0.1, u_lid: float = 1.0) -> Dict:
    """
    2D lid-driven cavity flow using pressure-Poisson method.

    Parameters
    ----------
    nx, ny : grid points
    nt     : number of time steps
    dt     : time step
    rho    : density
    nu     : kinematic viscosity
    u_lid  : lid velocity

    Returns
    -------
    dict with 'u', 'v', 'p', 'x', 'y'
    """
    dx = 2.0 / (nx - 1)
    dy = 2.0 / (ny - 1)
    x = np.linspace(0, 2, nx)
    y = np.linspace(0, 2, ny)

    u = np.zeros((ny, nx))
    v = np.zeros((ny, nx))
    p = np.zeros((ny, nx))
    b = np.zeros((ny, nx))

    for n in range(nt):
        un = u.copy()
        vn = v.copy()

        # Build RHS of pressure Poisson equation
        b[1:-1, 1:-1] = (rho * (1/dt *
            ((u[1:-1, 2:] - u[1:-1, :-2]) / (2*dx) +
             (v[2:, 1:-1] - v[:-2, 1:-1]) / (2*dy)) -
            ((u[1:-1, 2:] - u[1:-1, :-2]) / (2*dx))**2 -
            2 * ((u[2:, 1:-1] - u[:-2, 1:-1]) / (2*dy) *
                 (v[1:-1, 2:] - v[1:-1, :-2]) / (2*dx)) -
            ((v[2:, 1:-1] - v[:-2, 1:-1]) / (2*dy))**2))

        # Pressure Poisson (Jacobi iteration)
        for q in range(50):
            pn = p.copy()
            p[1:-1, 1:-1] = (((pn[1:-1, 2:] + pn[1:-1, :-2]) * dy**2 +
                               (pn[2:, 1:-1] + pn[:-2, 1:-1]) * dx**2) /
                              (2 * (dx**2 + dy**2)) -
                              dx**2 * dy**2 / (2 * (dx**2 + dy**2)) *
                              b[1:-1, 1:-1])
            # Boundary conditions for pressure
            p[:, -1] = p[:, -2]  # dp/dx = 0 at x = 2
            p[0, :] = p[1, :]   # dp/dy = 0 at y = 0
            p[:, 0] = p[:, 1]   # dp/dx = 0 at x = 0
            p[-1, :] = 0        # p = 0 at y = 2

        # Velocity update
        u[1:-1, 1:-1] = (un[1:-1, 1:-1] -
            un[1:-1, 1:-1] * dt/dx * (un[1:-1, 1:-1] - un[1:-1, :-2]) -
            vn[1:-1, 1:-1] * dt/dy * (un[1:-1, 1:-1] - un[:-2, 1:-1]) -
            dt / (2*rho*dx) * (p[1:-1, 2:] - p[1:-1, :-2]) +
            nu * (dt/dx**2 * (un[1:-1, 2:] - 2*un[1:-1, 1:-1] + un[1:-1, :-2]) +
                  dt/dy**2 * (un[2:, 1:-1] - 2*un[1:-1, 1:-1] + un[:-2, 1:-1])))

        v[1:-1, 1:-1] = (vn[1:-1, 1:-1] -
            un[1:-1, 1:-1] * dt/dx * (vn[1:-1, 1:-1] - vn[1:-1, :-2]) -
            vn[1:-1, 1:-1] * dt/dy * (vn[1:-1, 1:-1] - vn[:-2, 1:-1]) -
            dt / (2*rho*dy) * (p[2:, 1:-1] - p[:-2, 1:-1]) +
            nu * (dt/dx**2 * (vn[1:-1, 2:] - 2*vn[1:-1, 1:-1] + vn[1:-1, :-2]) +
                  dt/dy**2 * (vn[2:, 1:-1] - 2*vn[1:-1, 1:-1] + vn[:-2, 1:-1])))

        # Boundary conditions
        u[0, :] = 0; u[:, 0] = 0; u[:, -1] = 0
        u[-1, :] = u_lid  # lid
        v[0, :] = 0; v[-1, :] = 0; v[:, 0] = 0; v[:, -1] = 0

    return dict(u=u, v=v, p=p, x=x, y=y)


# ====================== Potential Flow ======================

def uniform_flow(U: float, alpha: float, x: np.ndarray,
                 y: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """Uniform flow field at angle alpha."""
    u = U * np.cos(alpha) * np.ones_like(x)
    v = U * np.sin(alpha) * np.ones_like(x)
    return u, v


def source_flow(strength: float, x0: float, y0: float,
                x: np.ndarray, y: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """Point source/sink flow."""
    dx = x - x0
    dy = y - y0
    r2 = dx**2 + dy**2
    r2 = np.maximum(r2, 1e-10)
    u = strength / (2 * np.pi) * dx / r2
    v = strength / (2 * np.pi) * dy / r2
    return u, v


def vortex_flow(gamma: float, x0: float, y0: float,
                x: np.ndarray, y: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """Point vortex flow."""
    dx = x - x0
    dy = y - y0
    r2 = dx**2 + dy**2
    r2 = np.maximum(r2, 1e-10)
    u = gamma / (2 * np.pi) * dy / r2
    v = -gamma / (2 * np.pi) * dx / r2
    return u, v


def doublet_flow(strength: float, x0: float, y0: float,
                 x: np.ndarray, y: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """Doublet (dipole) flow."""
    dx = x - x0
    dy = y - y0
    r2 = dx**2 + dy**2
    r2 = np.maximum(r2, 1e-10)
    r4 = r2**2
    u = -strength / (2 * np.pi) * (dx**2 - dy**2) / r4
    v = -strength / (2 * np.pi) * 2 * dx * dy / r4
    return u, v


def cylinder_flow(U: float, R: float, x: np.ndarray,
                  y: np.ndarray, gamma: float = 0.0) -> Tuple[np.ndarray, np.ndarray]:
    """Flow around a cylinder (uniform + doublet + vortex)."""
    r2 = x**2 + y**2
    r2 = np.maximum(r2, 1e-10)
    u = U * (1 - R**2 * (x**2 - y**2) / r2**2) + gamma / (2*np.pi) * y / r2
    v = -U * R**2 * 2 * x * y / r2**2 - gamma / (2*np.pi) * x / r2
    # Mask interior
    inside = r2 < R**2
    u[inside] = 0
    v[inside] = 0
    return u, v


def stream_function_cylinder(U: float, R: float, x: np.ndarray,
                             y: np.ndarray, gamma: float = 0.0) -> np.ndarray:
    """Stream function for flow around a cylinder."""
    r = np.sqrt(x**2 + y**2)
    r = np.maximum(r, 1e-10)
    theta = np.arctan2(y, x)
    psi = U * r * np.sin(theta) * (1 - R**2 / r**2) - gamma / (2*np.pi) * np.log(r / R)
    return psi


# ====================== Pipe Flow ======================

def hagen_poiseuille(R: float, dp_dx: float, mu: float,
                     n_points: int = 100) -> Dict:
    """Hagen-Poiseuille pipe flow (laminar, fully developed)."""
    r = np.linspace(0, R, n_points)
    u = dp_dx / (4 * mu) * (R**2 - r**2)
    Q = np.pi * dp_dx * R**4 / (8 * mu)
    u_max = dp_dx * R**2 / (4 * mu)
    u_avg = Q / (np.pi * R**2)
    return dict(r=r, u=u, Q=float(Q), u_max=float(u_max), u_avg=float(u_avg))


def moody_friction(Re: float, epsilon_D: float = 0.0) -> float:
    """Darcy friction factor from Moody chart (Colebrook-White)."""
    if Re < 2300:
        return 64.0 / Re
    # Colebrook-White (iterative)
    f = 0.02  # initial guess
    for _ in range(50):
        rhs = -2.0 * np.log10(epsilon_D / 3.7 + 2.51 / (Re * np.sqrt(f)))
        f_new = 1.0 / rhs**2
        if abs(f_new - f) < 1e-10:
            break
        f = f_new
    return float(f)


def pipe_head_loss(f: float, L: float, D: float, V: float,
                   g: float = 9.81) -> float:
    """Darcy-Weisbach head loss."""
    return float(f * L / D * V**2 / (2 * g))


def reynolds_number(rho: float, V: float, L: float, mu: float) -> float:
    """Reynolds number."""
    return float(rho * V * L / mu)


# ====================== Boundary Layer ======================

def blasius_profile(eta_max: float = 8.0, n_points: int = 200) -> Dict:
    """Blasius boundary layer profile (flat plate, zero pressure gradient)."""
    eta = np.linspace(0, eta_max, n_points)
    deta = eta[1] - eta[0]
    # Solve f_triple_prime + 0.5*f*f_double_prime = 0, f(0)=0, fp(0)=0, fp(inf)=1
    # Shooting method
    f = np.zeros(n_points)
    fp = np.zeros(n_points)
    fpp = np.zeros(n_points)
    # Guess f''(0)
    fpp0_lo, fpp0_hi = 0.1, 1.0
    for _ in range(50):
        fpp0 = 0.5 * (fpp0_lo + fpp0_hi)
        f[0] = 0; fp[0] = 0; fpp[0] = fpp0
        for i in range(n_points - 1):
            fppp = -0.5 * f[i] * fpp[i]
            f[i+1] = f[i] + fp[i] * deta
            fp[i+1] = fp[i] + fpp[i] * deta
            fpp[i+1] = fpp[i] + fppp * deta
        if fp[-1] > 1.0:
            fpp0_hi = fpp0
        else:
            fpp0_lo = fpp0
    return dict(eta=eta, f=f, fp=fp, fpp=fpp, fpp0=float(fpp0))


def boundary_layer_thickness(x: float, Re_x: float) -> Dict:
    """Boundary layer thicknesses for flat plate."""
    delta = 5.0 * x / np.sqrt(Re_x) if Re_x > 0 else 0.0
    delta_star = 1.72 * x / np.sqrt(Re_x) if Re_x > 0 else 0.0
    theta = 0.664 * x / np.sqrt(Re_x) if Re_x > 0 else 0.0
    cf = 0.664 / np.sqrt(Re_x) if Re_x > 0 else 0.0
    return dict(delta=float(delta), delta_star=float(delta_star),
                theta=float(theta), cf=float(cf))


# ====================== Compressible Flow ======================

def isentropic_relations(M: float, gamma: float = 1.4) -> Dict:
    """Isentropic flow relations for given Mach number."""
    T_ratio = 1 + (gamma - 1) / 2 * M**2
    p_ratio = T_ratio ** (gamma / (gamma - 1))
    rho_ratio = T_ratio ** (1 / (gamma - 1))
    A_ratio = (1/M) * ((2/(gamma+1)) * T_ratio) ** ((gamma+1)/(2*(gamma-1))) if M > 0 else float('inf')
    return dict(T0_T=float(T_ratio), p0_p=float(p_ratio),
                rho0_rho=float(rho_ratio), A_Astar=float(A_ratio))


def normal_shock(M1: float, gamma: float = 1.4) -> Dict:
    """Normal shock relations."""
    if M1 <= 1.0:
        return dict(M2=M1, p2_p1=1.0, T2_T1=1.0, rho2_rho1=1.0, p02_p01=1.0)
    M2_sq = ((gamma-1)*M1**2 + 2) / (2*gamma*M1**2 - (gamma-1))
    M2 = np.sqrt(M2_sq)
    p2_p1 = 1 + 2*gamma/(gamma+1) * (M1**2 - 1)
    rho2_rho1 = (gamma+1)*M1**2 / ((gamma-1)*M1**2 + 2)
    T2_T1 = p2_p1 / rho2_rho1
    p02_p01 = (rho2_rho1 ** (gamma/(gamma-1)) *
               (1/p2_p1) ** (1/(gamma-1)))
    return dict(M2=float(M2), p2_p1=float(p2_p1), T2_T1=float(T2_T1),
                rho2_rho1=float(rho2_rho1), p02_p01=float(p02_p01))


def oblique_shock(M1: float, theta: float, gamma: float = 1.4) -> Dict:
    """Oblique shock relations (theta-beta-M)."""
    # Find shock angle beta using bisection
    beta_lo = np.arcsin(1.0 / M1) if M1 > 1 else 0.0
    beta_hi = np.pi / 2
    theta_rad = theta
    for _ in range(100):
        beta = 0.5 * (beta_lo + beta_hi)
        M1n = M1 * np.sin(beta)
        if M1n <= 1:
            beta_lo = beta
            continue
        tan_theta = (2 / np.tan(beta) * (M1**2 * np.sin(beta)**2 - 1) /
                     (M1**2 * (gamma + np.cos(2*beta)) + 2))
        theta_calc = np.arctan(tan_theta)
        if theta_calc < theta_rad:
            beta_lo = beta
        else:
            beta_hi = beta
    M1n = M1 * np.sin(beta)
    shock = normal_shock(M1n, gamma)
    M2n = shock['M2']
    M2 = M2n / np.sin(beta - theta_rad) if np.sin(beta - theta_rad) > 1e-10 else M2n
    return dict(beta=float(beta), M2=float(M2),
                p2_p1=shock['p2_p1'], T2_T1=shock['T2_T1'])


def prandtl_meyer(M: float, gamma: float = 1.4) -> float:
    """Prandtl-Meyer expansion angle (radians)."""
    if M <= 1.0:
        return 0.0
    g = gamma
    nu = (np.sqrt((g+1)/(g-1)) * np.arctan(np.sqrt((g-1)/(g+1)*(M**2-1))) -
          np.arctan(np.sqrt(M**2-1)))
    return float(nu)


def fanno_flow(M: float, gamma: float = 1.4) -> Dict:
    """Fanno flow relations (adiabatic flow with friction)."""
    g = gamma
    T_Tstar = (g+1) / (2 + (g-1)*M**2)
    p_pstar = (1/M) * np.sqrt(T_Tstar)
    rho_rhostar = (1/M) * np.sqrt(1/T_Tstar)
    fLmax_D = ((1-M**2)/(g*M**2) + (g+1)/(2*g) *
               np.log((g+1)*M**2 / (2+(g-1)*M**2)))
    return dict(T_Tstar=float(T_Tstar), p_pstar=float(p_pstar),
                rho_rhostar=float(rho_rhostar), fLmax_D=float(fLmax_D))


def rayleigh_flow(M: float, gamma: float = 1.4) -> Dict:
    """Rayleigh flow relations (frictionless flow with heat transfer)."""
    g = gamma
    T_Tstar = (M * (1+g) / (1+g*M**2))**2
    p_pstar = (1+g) / (1+g*M**2)
    T0_T0star = (2*(1+g)*M**2 / (1+g*M**2)**2 * (1+(g-1)/2*M**2))
    return dict(T_Tstar=float(T_Tstar), p_pstar=float(p_pstar),
                T0_T0star=float(T0_T0star))


# ====================== Shallow Water Equations ======================

def shallow_water_1d(h0: np.ndarray, u0: np.ndarray, dx: float,
                     dt: float, n_steps: int, g: float = 9.81,
                     bed: Optional[np.ndarray] = None) -> Dict:
    """
    1D shallow water equations using Lax-Friedrichs scheme.

    h_t + (hu)_x = 0
    (hu)_t + (hu^2 + 0.5*g*h^2)_x = -g*h*b_x
    """
    nx = len(h0)
    h = h0.copy()
    hu = h0 * u0
    if bed is None:
        bed = np.zeros(nx)

    h_history = [h.copy()]
    u_history = [u0.copy()]

    for step in range(n_steps):
        # Fluxes
        F1 = hu
        F2 = hu**2 / np.maximum(h, 1e-10) + 0.5 * g * h**2

        # Lax-Friedrichs
        h_new = np.zeros(nx)
        hu_new = np.zeros(nx)
        for i in range(1, nx - 1):
            h_new[i] = 0.5 * (h[i+1] + h[i-1]) - dt / (2*dx) * (F1[i+1] - F1[i-1])
            hu_new[i] = (0.5 * (hu[i+1] + hu[i-1]) -
                         dt / (2*dx) * (F2[i+1] - F2[i-1]) -
                         dt * g * h[i] * (bed[i+1] - bed[i-1]) / (2*dx))

        # Boundary conditions (reflective)
        h_new[0] = h_new[1]
        h_new[-1] = h_new[-2]
        hu_new[0] = -hu_new[1]
        hu_new[-1] = -hu_new[-2]

        h = np.maximum(h_new, 1e-10)
        hu = hu_new
        u = hu / h

        h_history.append(h.copy())
        u_history.append(u.copy())

    return dict(h=np.array(h_history), u=np.array(u_history),
                x=np.arange(nx) * dx)


# ====================== Vortex Dynamics ======================

def vortex_sheet_rollup(n_vortices: int = 100, gamma_total: float = 1.0,
                        dt: float = 0.01, n_steps: int = 200,
                        delta: float = 0.1) -> Dict:
    """
    Simulate vortex sheet rollup using point vortices with regularization.
    """
    x = np.linspace(-1, 1, n_vortices)
    y = np.zeros(n_vortices)
    gamma = np.full(n_vortices, gamma_total / n_vortices)

    positions = [np.column_stack([x.copy(), y.copy()])]

    for step in range(n_steps):
        ux = np.zeros(n_vortices)
        uy = np.zeros(n_vortices)
        for i in range(n_vortices):
            for j in range(n_vortices):
                if i == j:
                    continue
                dx = x[i] - x[j]
                dy = y[i] - y[j]
                r2 = dx**2 + dy**2 + delta**2
                ux[i] += gamma[j] / (2 * np.pi) * dy / r2
                uy[i] -= gamma[j] / (2 * np.pi) * dx / r2
        x += dt * ux
        y += dt * uy
        positions.append(np.column_stack([x.copy(), y.copy()]))

    return dict(positions=positions, gamma=gamma)


# ====================== Dimensionless Numbers ======================

def mach_number(V: float, a: float) -> float:
    """Mach number = V/a."""
    return float(V / a) if a > 0 else 0.0


def froude_number(V: float, L: float, g: float = 9.81) -> float:
    """Froude number = V/sqrt(gL)."""
    return float(V / np.sqrt(g * L)) if g * L > 0 else 0.0


def strouhal_number(f: float, L: float, V: float) -> float:
    """Strouhal number = fL/V."""
    return float(f * L / V) if V > 0 else 0.0


def euler_number(dp: float, rho: float, V: float) -> float:
    """Euler number = dp/(0.5*rho*V^2)."""
    return float(dp / (0.5 * rho * V**2)) if rho * V**2 > 0 else 0.0


def drag_coefficient(F_drag: float, rho: float, V: float, A: float) -> float:
    """Drag coefficient = F/(0.5*rho*V^2*A)."""
    denom = 0.5 * rho * V**2 * A
    return float(F_drag / denom) if denom > 0 else 0.0


def lift_coefficient(F_lift: float, rho: float, V: float, A: float) -> float:
    """Lift coefficient = F/(0.5*rho*V^2*A)."""
    denom = 0.5 * rho * V**2 * A
    return float(F_lift / denom) if denom > 0 else 0.0


def scalar_transport_finite_volume_1d(
    *,
    case=None,
    cell_centers: Optional[Sequence[float]] = None,
    cell_widths: Optional[Sequence[float]] = None,
    face_areas: Optional[Sequence[float]] = None,
    initial_field: Optional[Sequence[float]] = None,
    face_velocity: Optional[Sequence[float]] = None,
    face_diffusivity: Optional[Sequence[float]] = None,
    source_term: Optional[Sequence[float]] = None,
    dt: Optional[float] = None,
    left_boundary=None,
    right_boundary=None,
    left_value: float = 0.0,
    right_value: float = 0.0,
    control_volume_id: Optional[str] = None,
    mesh_asset_id: Optional[str] = None,
    material_asset_id: Optional[str] = None,
    equation_name: Optional[str] = None,
    reconstruction_scheme: str = "upwind_two_point_flux",
    convection_scheme: str = "upwind",
    diffusion_scheme: str = "two_point_flux",
    time_integration: str = "explicit_euler",
    pressure_velocity_coupling: str = "segregated_reference",
    turbulence_model: str = "laminar_reference",
    expected_minimum: Optional[float] = None,
    expected_maximum: Optional[float] = None,
    max_balance_error: Optional[float] = None,
    max_overshoot: Optional[float] = None,
    baseline_face_updates: Optional[float] = None,
) -> Dict:
    """
    Solve a 1D scalar transport update on the finite-volume workflow surface.

    When `case` is provided, the frozen teaching/research/industrial sample is
    used as the default input set and any explicit keyword argument overrides
    the corresponding sample value.
    """

    from hala.physics.finite_volume import (
        FiniteVolumeAcceptanceCase,
        FiniteVolumeBoundaryKind,
        FiniteVolumeBoundarySpec,
        control_volume_object,
        discretization_record,
        finite_volume_acceptance_case_find,
        flux_table,
        interpretation_report,
    )

    resolved_case = None
    if isinstance(case, str):
        resolved_case = finite_volume_acceptance_case_find(case)
        if resolved_case is None:
            raise KeyError(f"unknown finite-volume acceptance case: {case}")
    elif isinstance(case, FiniteVolumeAcceptanceCase):
        resolved_case = case

    centers = cell_centers if cell_centers is not None else (
        resolved_case.cell_centers if resolved_case is not None else None
    )
    widths = cell_widths if cell_widths is not None else (
        resolved_case.cell_widths if resolved_case is not None else None
    )
    field = initial_field if initial_field is not None else (
        resolved_case.initial_field if resolved_case is not None else None
    )
    velocities = face_velocity if face_velocity is not None else (
        resolved_case.face_velocity if resolved_case is not None else None
    )
    diffusivity = face_diffusivity if face_diffusivity is not None else (
        resolved_case.face_diffusivity if resolved_case is not None else None
    )
    resolved_dt = float(dt) if dt is not None else (
        float(resolved_case.dt) if resolved_case is not None else None
    )

    missing = []
    if centers is None:
        missing.append("cell_centers")
    if widths is None:
        missing.append("cell_widths")
    if field is None:
        missing.append("initial_field")
    if velocities is None:
        missing.append("face_velocity")
    if diffusivity is None:
        missing.append("face_diffusivity")
    if resolved_dt is None:
        missing.append("dt")
    if missing:
        raise ValueError(
            "scalar_transport_finite_volume_1d requires "
            + ", ".join(missing)
            + " when no frozen acceptance case supplies them"
        )

    if left_boundary is None:
        left_boundary = (
            resolved_case.left_boundary
            if resolved_case is not None
            else FiniteVolumeBoundarySpec(FiniteVolumeBoundaryKind.DIRICHLET, 0.0)
        )
    elif not isinstance(left_boundary, FiniteVolumeBoundarySpec):
        left_boundary = FiniteVolumeBoundarySpec(
            FiniteVolumeBoundaryKind(str(left_boundary)),
            float(left_value),
        )
    if right_boundary is None:
        right_boundary = (
            resolved_case.right_boundary
            if resolved_case is not None
            else FiniteVolumeBoundarySpec(FiniteVolumeBoundaryKind.DIRICHLET, 0.0)
        )
    elif not isinstance(right_boundary, FiniteVolumeBoundarySpec):
        right_boundary = FiniteVolumeBoundarySpec(
            FiniteVolumeBoundaryKind(str(right_boundary)),
            float(right_value),
        )

    resolved_control_volume_id = (
        str(control_volume_id)
        if control_volume_id is not None
        else (
            resolved_case.case_id
            if resolved_case is not None
            else "control_volume"
        )
    )
    resolved_mesh_asset_id = (
        str(mesh_asset_id)
        if mesh_asset_id is not None
        else (
            resolved_case.case_id
            if resolved_case is not None
            else resolved_control_volume_id
        )
    )
    resolved_material_asset_id = (
        str(material_asset_id)
        if material_asset_id is not None
        else (
            resolved_case.model
            if resolved_case is not None
            else "scalar_transport_1d"
        )
    )
    resolved_equation_name = (
        str(equation_name)
        if equation_name is not None
        else resolved_material_asset_id
    )
    resolved_expected_minimum = (
        float(expected_minimum)
        if expected_minimum is not None
        else (
            float(resolved_case.expected_minimum)
            if resolved_case is not None
            else None
        )
    )
    resolved_expected_maximum = (
        float(expected_maximum)
        if expected_maximum is not None
        else (
            float(resolved_case.expected_maximum)
            if resolved_case is not None
            else None
        )
    )
    resolved_max_balance_error = (
        float(max_balance_error)
        if max_balance_error is not None
        else (
            float(resolved_case.expected_max_balance_error)
            if resolved_case is not None
            else 0.05
        )
    )
    resolved_max_overshoot = (
        float(max_overshoot)
        if max_overshoot is not None
        else (
            float(resolved_case.expected_max_overshoot)
            if resolved_case is not None
            else 1.0e-6
        )
    )
    resolved_source_term = (
        source_term
        if source_term is not None
        else (
            resolved_case.source_term
            if resolved_case is not None
            else None
        )
    )
    workflow_lane = (
        resolved_case.workflow_lanes[0]
        if resolved_case is not None and resolved_case.workflow_lanes
        else "solver_strategy_and_turbulence_configuration"
    )
    baseline_updates = (
        baseline_face_updates
        if baseline_face_updates is not None
        else (
            float(len(resolved_case.face_velocity))
            if resolved_case is not None
            else None
        )
    )

    control_volume = control_volume_object(
        centers,
        widths,
        face_areas=face_areas,
        left_boundary=left_boundary,
        right_boundary=right_boundary,
        control_volume_id=resolved_control_volume_id,
        mesh_asset_id=resolved_mesh_asset_id,
        material_asset_id=resolved_material_asset_id,
    )
    flux = flux_table(
        control_volume,
        field,
        face_velocity=velocities,
        face_diffusivity=diffusivity,
        reconstruction_scheme=reconstruction_scheme,
    )
    discretization = discretization_record(
        control_volume,
        flux,
        field,
        dt=resolved_dt,
        source_term=resolved_source_term,
        equation_name=resolved_equation_name,
        convection_scheme=convection_scheme,
        diffusion_scheme=diffusion_scheme,
        time_integration=time_integration,
        pressure_velocity_coupling=pressure_velocity_coupling,
        turbulence_model=turbulence_model,
    )
    report = interpretation_report(
        control_volume,
        flux,
        discretization,
        workflow_lane=workflow_lane,
        expected_minimum=resolved_expected_minimum,
        expected_maximum=resolved_expected_maximum,
        max_balance_error=resolved_max_balance_error,
        max_overshoot=resolved_max_overshoot,
        baseline_face_updates=baseline_updates,
    )
    return dict(
        control_volume=control_volume,
        flux_table=flux,
        discretization_record=discretization,
        interpretation_report=report,
        updated_field=np.asarray(discretization.updated_field, dtype=float),
        cell_centers=np.asarray(control_volume.cell_centers, dtype=float),
        workflow_id=workflow_lane,
    )


# ====================== Exports ======================

__all__ = [
    "cavity_flow_2d",
    "uniform_flow", "source_flow", "vortex_flow", "doublet_flow",
    "cylinder_flow", "stream_function_cylinder",
    "hagen_poiseuille", "moody_friction", "pipe_head_loss", "reynolds_number",
    "blasius_profile", "boundary_layer_thickness",
    "isentropic_relations", "normal_shock", "oblique_shock",
    "prandtl_meyer", "fanno_flow", "rayleigh_flow",
    "shallow_water_1d", "vortex_sheet_rollup",
    "mach_number", "froude_number", "strouhal_number",
    "euler_number", "drag_coefficient", "lift_coefficient",
    "scalar_transport_finite_volume_1d",
]
