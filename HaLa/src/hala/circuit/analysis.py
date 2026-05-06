"""
Circuit Analysis Module

DC operating point (MNA), AC sweep, transient analysis, nodal analysis,
and mesh analysis.  Pure NumPy.
"""

import numpy as np
from typing import Dict, List, Tuple, Optional
from dataclasses import dataclass


@dataclass
class AnalysisResult:
    """Container for analysis results."""
    analysis_type: str
    data: Dict[str, np.ndarray]

    def __getitem__(self, key: str):
        return self.data.get(key)

    def keys(self):
        return self.data.keys()


# ====================== DC Analysis (MNA) ======================

def dc_analysis(circuit) -> Dict[str, float]:
    """
    DC operating point via Modified Nodal Analysis (MNA).

    Builds the conductance matrix G and current vector I, then solves
    G @ V = I for node voltages and voltage-source currents.

    Parameters
    ----------
    circuit : Circuit
        Circuit object with components and node information.

    Returns
    -------
    result : dict
        Node voltages keyed as 'V(node_name)' and source currents as
        'I(source_name)'.
    """
    nodes = circuit.get_nodes()
    n_nodes = len(nodes)
    n_vsrc = circuit.count_voltage_sources()
    size = n_nodes + n_vsrc

    G = np.zeros((size, size))
    I = np.zeros(size)
    node_idx = {node: i for i, node in enumerate(nodes)}

    vs_idx = n_nodes
    for comp in circuit.components:
        n1 = comp.nodes[0] if len(comp.nodes) > 0 else ""
        n2 = comp.nodes[1] if len(comp.nodes) > 1 else ""
        i1 = node_idx.get(n1, -1)
        i2 = node_idx.get(n2, -1)

        if hasattr(comp, 'resistance'):
            # Resistor stamp
            g = 1.0 / comp.resistance
            if i1 >= 0:
                G[i1, i1] += g
            if i2 >= 0:
                G[i2, i2] += g
            if i1 >= 0 and i2 >= 0:
                G[i1, i2] -= g
                G[i2, i1] -= g

        elif hasattr(comp, 'voltage') and not hasattr(comp, 'resistance'):
            # Voltage source stamp
            v = comp.voltage if hasattr(comp, 'voltage') else comp.value
            if i1 >= 0:
                G[i1, vs_idx] += 1.0
                G[vs_idx, i1] += 1.0
            if i2 >= 0:
                G[i2, vs_idx] -= 1.0
                G[vs_idx, i2] -= 1.0
            I[vs_idx] = v
            vs_idx += 1

        elif hasattr(comp, 'current') and not hasattr(comp, 'resistance'):
            # Current source stamp
            cur = comp.current if hasattr(comp, 'current') else comp.value
            if i1 >= 0:
                I[i1] -= cur
            if i2 >= 0:
                I[i2] += cur

    # Solve
    try:
        x = np.linalg.solve(G, I)
    except np.linalg.LinAlgError:
        x = np.linalg.lstsq(G, I, rcond=None)[0]

    result = {}
    for node, idx in node_idx.items():
        result[f'V({node})'] = float(x[idx])

    # Extract voltage-source currents
    vs_count = 0
    for comp in circuit.components:
        if hasattr(comp, 'voltage') and not hasattr(comp, 'resistance'):
            result[f'I({comp.name})'] = float(x[n_nodes + vs_count])
            vs_count += 1

    return result


# ====================== AC Analysis ======================

def ac_analysis(circuit, freq_range: np.ndarray) -> AnalysisResult:
    """
    AC small-signal sweep.

    Builds the complex admittance matrix Y(jw) at each frequency and
    solves for node voltages.

    Parameters
    ----------
    circuit : Circuit
    freq_range : array-like, shape (nf,)
        Frequency points (Hz).

    Returns
    -------
    AnalysisResult with 'frequency', 'V(node)_mag', 'V(node)_phase' arrays.
    """
    freq_range = np.asarray(freq_range, dtype=float)
    nf = len(freq_range)
    nodes = circuit.get_nodes()
    n_nodes = len(nodes)
    node_idx = {node: i for i, node in enumerate(nodes)}

    results = {'frequency': freq_range}
    for node in nodes:
        results[f'V({node})_mag'] = np.zeros(nf)
        results[f'V({node})_phase'] = np.zeros(nf)

    for fi, freq in enumerate(freq_range):
        omega = 2.0 * np.pi * freq

        # Build admittance matrix
        Y = np.zeros((n_nodes, n_nodes), dtype=complex)
        I_vec = np.zeros(n_nodes, dtype=complex)

        for comp in circuit.components:
            n1 = comp.nodes[0] if len(comp.nodes) > 0 else ""
            n2 = comp.nodes[1] if len(comp.nodes) > 1 else ""
            i1 = node_idx.get(n1, -1)
            i2 = node_idx.get(n2, -1)

            # Compute admittance
            y = None
            if hasattr(comp, 'resistance'):
                y = 1.0 / comp.resistance
            elif hasattr(comp, 'capacitance'):
                y = 1j * omega * comp.capacitance
            elif hasattr(comp, 'inductance'):
                if omega > 0:
                    y = 1.0 / (1j * omega * comp.inductance)
                else:
                    y = 1e9  # short at DC

            if y is not None:
                if i1 >= 0:
                    Y[i1, i1] += y
                if i2 >= 0:
                    Y[i2, i2] += y
                if i1 >= 0 and i2 >= 0:
                    Y[i1, i2] -= y
                    Y[i2, i1] -= y

            # AC excitation
            if hasattr(comp, 'ac_magnitude') and comp.ac_magnitude > 0:
                phase_rad = np.deg2rad(comp.ac_phase)
                ac_val = comp.ac_magnitude * np.exp(1j * phase_rad)
                if hasattr(comp, 'current'):
                    if i1 >= 0:
                        I_vec[i1] -= ac_val
                    if i2 >= 0:
                        I_vec[i2] += ac_val
                elif hasattr(comp, 'voltage'):
                    # Treat AC voltage source as ideal: inject large admittance
                    big_y = 1e6
                    if i1 >= 0:
                        Y[i1, i1] += big_y
                        I_vec[i1] += big_y * ac_val
                    if i2 >= 0:
                        Y[i2, i2] += big_y
                        I_vec[i2] -= big_y * ac_val
                    if i1 >= 0 and i2 >= 0:
                        Y[i1, i2] -= big_y
                        Y[i2, i1] -= big_y

        # Solve Y @ V = I
        try:
            V = np.linalg.solve(Y, I_vec)
        except np.linalg.LinAlgError:
            V = np.linalg.lstsq(Y, I_vec, rcond=None)[0]

        for node, idx in node_idx.items():
            results[f'V({node})_mag'][fi] = np.abs(V[idx])
            results[f'V({node})_phase'][fi] = np.angle(V[idx], deg=True)

    return AnalysisResult(analysis_type='AC', data=results)


# ====================== Transient Analysis ======================

def transient_analysis(circuit, t_span: Tuple[float, float],
                       dt: float) -> AnalysisResult:
    """
    Time-domain transient simulation using trapezoidal integration
    with companion models for capacitors and inductors.

    Parameters
    ----------
    circuit : Circuit
    t_span : (t_start, t_stop)
    dt : float
        Time step (seconds).

    Returns
    -------
    AnalysisResult with 'time' and 'V(node)' arrays.
    """
    t_start, t_stop = t_span
    time = np.arange(t_start, t_stop + dt * 0.5, dt)
    N = len(time)

    nodes = circuit.get_nodes()
    n_nodes = len(nodes)
    node_idx = {node: i for i, node in enumerate(nodes)}

    results = {'time': time}
    for node in nodes:
        results[f'V({node})'] = np.zeros(N)

    # State: previous node voltages
    V_prev = np.zeros(n_nodes)

    # Capacitor / inductor state
    cap_state = {}  # comp.name -> voltage across
    ind_state = {}  # comp.name -> current through

    for comp in circuit.components:
        if hasattr(comp, 'capacitance'):
            cap_state[comp.name] = getattr(comp, 'initial_voltage', 0.0)
        elif hasattr(comp, 'inductance'):
            ind_state[comp.name] = getattr(comp, 'initial_current', 0.0)

    n_vsrc = circuit.count_voltage_sources()

    for ti in range(N):
        t = time[ti]
        size = n_nodes + n_vsrc

        G = np.zeros((size, size))
        I_vec = np.zeros(size)

        vs_idx = n_nodes
        for comp in circuit.components:
            n1 = comp.nodes[0] if len(comp.nodes) > 0 else ""
            n2 = comp.nodes[1] if len(comp.nodes) > 1 else ""
            i1 = node_idx.get(n1, -1)
            i2 = node_idx.get(n2, -1)

            if hasattr(comp, 'resistance'):
                g = 1.0 / comp.resistance
                if i1 >= 0:
                    G[i1, i1] += g
                if i2 >= 0:
                    G[i2, i2] += g
                if i1 >= 0 and i2 >= 0:
                    G[i1, i2] -= g
                    G[i2, i1] -= g

            elif hasattr(comp, 'capacitance'):
                # Trapezoidal companion: G_eq = 2C/dt, I_eq = G_eq*V_prev + I_prev
                g_eq = 2.0 * comp.capacitance / dt
                v_cap = cap_state.get(comp.name, 0.0)
                # Previous voltage across capacitor
                v1_prev = V_prev[i1] if i1 >= 0 else 0.0
                v2_prev = V_prev[i2] if i2 >= 0 else 0.0
                v_prev_across = v1_prev - v2_prev
                i_eq = g_eq * v_prev_across

                if i1 >= 0:
                    G[i1, i1] += g_eq
                    I_vec[i1] += i_eq
                if i2 >= 0:
                    G[i2, i2] += g_eq
                    I_vec[i2] -= i_eq
                if i1 >= 0 and i2 >= 0:
                    G[i1, i2] -= g_eq
                    G[i2, i1] -= g_eq

            elif hasattr(comp, 'inductance'):
                # Trapezoidal companion: R_eq = 2L/dt, V_eq = R_eq*I_prev + V_prev
                r_eq = 2.0 * comp.inductance / dt
                g_eq = 1.0 / r_eq
                i_prev = ind_state.get(comp.name, 0.0)
                v1_prev = V_prev[i1] if i1 >= 0 else 0.0
                v2_prev = V_prev[i2] if i2 >= 0 else 0.0
                i_eq = i_prev + (v1_prev - v2_prev) / r_eq

                if i1 >= 0:
                    G[i1, i1] += g_eq
                    I_vec[i1] += i_eq
                if i2 >= 0:
                    G[i2, i2] += g_eq
                    I_vec[i2] -= i_eq
                if i1 >= 0 and i2 >= 0:
                    G[i1, i2] -= g_eq
                    G[i2, i1] -= g_eq

            elif hasattr(comp, 'voltage') and not hasattr(comp, 'resistance'):
                # Voltage source (possibly time-varying)
                if hasattr(comp, 'value_at'):
                    v = comp.value_at(t)
                else:
                    v = comp.voltage if hasattr(comp, 'voltage') else comp.value
                if i1 >= 0:
                    G[i1, vs_idx] += 1.0
                    G[vs_idx, i1] += 1.0
                if i2 >= 0:
                    G[i2, vs_idx] -= 1.0
                    G[vs_idx, i2] -= 1.0
                I_vec[vs_idx] = v
                vs_idx += 1

            elif hasattr(comp, 'current') and not hasattr(comp, 'resistance'):
                cur = comp.current if hasattr(comp, 'current') else comp.value
                if i1 >= 0:
                    I_vec[i1] -= cur
                if i2 >= 0:
                    I_vec[i2] += cur

        # Solve
        try:
            x = np.linalg.solve(G, I_vec)
        except np.linalg.LinAlgError:
            x = np.linalg.lstsq(G, I_vec, rcond=None)[0]

        # Store results
        for node, idx in node_idx.items():
            results[f'V({node})'][ti] = x[idx]

        # Update state
        V_new = x[:n_nodes]

        for comp in circuit.components:
            n1 = comp.nodes[0] if len(comp.nodes) > 0 else ""
            n2 = comp.nodes[1] if len(comp.nodes) > 1 else ""
            i1 = node_idx.get(n1, -1)
            i2 = node_idx.get(n2, -1)

            if hasattr(comp, 'capacitance'):
                v1_new = V_new[i1] if i1 >= 0 else 0.0
                v2_new = V_new[i2] if i2 >= 0 else 0.0
                cap_state[comp.name] = v1_new - v2_new

            elif hasattr(comp, 'inductance'):
                v1_new = V_new[i1] if i1 >= 0 else 0.0
                v2_new = V_new[i2] if i2 >= 0 else 0.0
                v1_prev = V_prev[i1] if i1 >= 0 else 0.0
                v2_prev = V_prev[i2] if i2 >= 0 else 0.0
                r_eq = 2.0 * comp.inductance / dt
                i_prev = ind_state.get(comp.name, 0.0)
                i_new = i_prev + ((v1_prev - v2_prev) + (v1_new - v2_new)) / r_eq
                ind_state[comp.name] = i_new

        V_prev = V_new.copy()

    return AnalysisResult(analysis_type='Transient', data=results)


# ====================== Nodal Analysis ======================

def nodal_analysis(circuit) -> Dict[str, float]:
    """
    Basic nodal analysis (KCL at every non-ground node).

    Equivalent to dc_analysis for circuits without voltage sources.
    For circuits with voltage sources, use dc_analysis (MNA) instead.
    """
    nodes = circuit.get_nodes()
    n = len(nodes)
    node_idx = {nd: i for i, nd in enumerate(nodes)}

    G = np.zeros((n, n))
    I = np.zeros(n)

    for comp in circuit.components:
        n1 = comp.nodes[0] if len(comp.nodes) > 0 else ""
        n2 = comp.nodes[1] if len(comp.nodes) > 1 else ""
        i1 = node_idx.get(n1, -1)
        i2 = node_idx.get(n2, -1)

        if hasattr(comp, 'resistance'):
            g = 1.0 / comp.resistance
            if i1 >= 0:
                G[i1, i1] += g
            if i2 >= 0:
                G[i2, i2] += g
            if i1 >= 0 and i2 >= 0:
                G[i1, i2] -= g
                G[i2, i1] -= g

        elif hasattr(comp, 'current') and not hasattr(comp, 'resistance'):
            cur = comp.current if hasattr(comp, 'current') else comp.value
            if i1 >= 0:
                I[i1] -= cur
            if i2 >= 0:
                I[i2] += cur

    try:
        x = np.linalg.solve(G, I)
    except np.linalg.LinAlgError:
        x = np.linalg.lstsq(G, I, rcond=None)[0]

    return {f'V({nd})': float(x[idx]) for nd, idx in node_idx.items()}


# ====================== Mesh Analysis ======================

def mesh_analysis(circuit) -> Dict[str, float]:
    """
    Mesh (loop) analysis for planar circuits.

    Identifies independent loops and solves KVL equations.  This is a
    simplified implementation that works for series-parallel topologies.

    Returns
    -------
    result : dict
        Mesh currents keyed as 'I_mesh_0', 'I_mesh_1', ...
    """
    # Build a simple graph to find loops
    edges = []
    edge_components = []
    node_set = set()

    for comp in circuit.components:
        n1 = comp.nodes[0] if len(comp.nodes) > 0 else "0"
        n2 = comp.nodes[1] if len(comp.nodes) > 1 else "0"
        edges.append((n1, n2))
        edge_components.append(comp)
        node_set.add(n1)
        node_set.add(n2)

    node_list = sorted(node_set)
    n_edges = len(edges)
    n_nodes = len(node_list)
    n_meshes = n_edges - n_nodes + 1

    if n_meshes <= 0:
        return {}

    # Build incidence matrix
    nidx = {nd: i for i, nd in enumerate(node_list)}
    A = np.zeros((n_nodes, n_edges))
    for e, (n1, n2) in enumerate(edges):
        A[nidx[n1], e] = 1
        A[nidx[n2], e] = -1

    # Find mesh matrix B from null space of A (reduced)
    # Remove ground row
    gnd_idx = nidx.get("0", 0)
    A_red = np.delete(A, gnd_idx, axis=0)

    # SVD to find null space
    U, S, Vt = np.linalg.svd(A_red)
    rank = np.sum(S > 1e-10)
    B = Vt[rank:, :]  # mesh matrix rows

    if B.shape[0] == 0:
        return {}

    n_meshes = B.shape[0]

    # Build mesh impedance matrix and voltage vector
    Z = np.zeros((n_meshes, n_meshes))
    V = np.zeros(n_meshes)

    for m in range(n_meshes):
        for e in range(n_edges):
            if abs(B[m, e]) < 1e-10:
                continue
            comp = edge_components[e]

            if hasattr(comp, 'resistance'):
                for m2 in range(n_meshes):
                    Z[m, m2] += comp.resistance * B[m, e] * B[m2, e]

            elif hasattr(comp, 'voltage') and not hasattr(comp, 'resistance'):
                v = comp.voltage if hasattr(comp, 'voltage') else comp.value
                V[m] += v * B[m, e]

    # Solve Z @ I_mesh = V
    try:
        I_mesh = np.linalg.solve(Z, V)
    except np.linalg.LinAlgError:
        I_mesh = np.linalg.lstsq(Z, V, rcond=None)[0]

    return {f'I_mesh_{m}': float(I_mesh[m]) for m in range(n_meshes)}


__all__ = [
    'AnalysisResult',
    'dc_analysis',
    'ac_analysis',
    'transient_analysis',
    'nodal_analysis',
    'mesh_analysis',
]
