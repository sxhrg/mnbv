"""
HaLa Physical Modeling Module

Provides acausal (equation-based) physical modeling components for
multi-domain simulation (mechanical, electrical, thermal, hydraulic).
Inspired by Modelica-style component modeling. Uses only numpy.

Components are connected through physical ports that carry across/through
variable pairs (e.g., voltage/current, force/velocity).
"""

import numpy as np
from typing import Dict, List, Tuple, Optional, Callable, Any, Set
from dataclasses import dataclass, field


# ============================================================
# Physical Ports & Connectors
# ============================================================

@dataclass
class PhysicalPort:
    """
    A physical connection port with across and through variables.

    In different domains:
    - Electrical: across=voltage, through=current
    - Mechanical (translational): across=velocity, through=force
    - Mechanical (rotational): across=angular_velocity, through=torque
    - Thermal: across=temperature, through=heat_flow
    - Hydraulic: across=pressure, through=flow_rate
    """
    name: str
    domain: str  # 'electrical', 'mechanical_t', 'mechanical_r', 'thermal', 'hydraulic'
    across: float = 0.0  # potential-like variable
    through: float = 0.0  # flow-like variable
    component_name: str = ""

    @property
    def key(self) -> str:
        return f"{self.component_name}.{self.name}"


@dataclass
class PhysicalConnection:
    """Connection between two physical ports (enforces Kirchhoff-like laws)."""
    port_a: PhysicalPort
    port_b: PhysicalPort


# ============================================================
# Base Component
# ============================================================

class PhysicalComponent:
    """
    Base class for acausal physical components.

    Each component defines:
    - ports: physical connection points
    - parameters: component parameters
    - equations: implicit equations F(x, x', t) = 0

    Subclasses must implement `equations()` which returns residuals.
    """

    def __init__(self, name: str, domain: str = "electrical"):
        self.name = name
        self.domain = domain
        self.ports: Dict[str, PhysicalPort] = {}
        self.params: Dict[str, float] = {}
        self.states: Dict[str, float] = {}
        self.state_derivatives: Dict[str, float] = {}

    def add_port(self, port_name: str) -> PhysicalPort:
        """Add a physical port to this component."""
        port = PhysicalPort(port_name, self.domain, component_name=self.name)
        self.ports[port_name] = port
        return port

    def equations(self, t: float) -> List[float]:
        """
        Return equation residuals. Must be overridden.

        Returns a list of residuals that should all equal zero.
        """
        raise NotImplementedError

    def n_equations(self) -> int:
        """Number of equations this component contributes."""
        return 0

    def __repr__(self):
        return f"{self.__class__.__name__}('{self.name}')"


# ============================================================
# Electrical Components
# ============================================================

class Resistor(PhysicalComponent):
    """
    Electrical resistor: v = R * i

    Parameters
    ----------
    R : float
        Resistance in Ohms.
    """

    def __init__(self, name: str, R: float = 1.0):
        super().__init__(name, "electrical")
        self.params["R"] = R
        self.add_port("p")  # positive
        self.add_port("n")  # negative

    def equations(self, t: float) -> List[float]:
        v = self.ports["p"].across - self.ports["n"].across
        i = self.ports["p"].through
        return [v - self.params["R"] * i]

    def n_equations(self) -> int:
        return 1


class Capacitor(PhysicalComponent):
    """
    Electrical capacitor: i = C * dv/dt

    Parameters
    ----------
    C : float
        Capacitance in Farads.
    v0 : float
        Initial voltage.
    """

    def __init__(self, name: str, C: float = 1e-6, v0: float = 0.0):
        super().__init__(name, "electrical")
        self.params["C"] = C
        self.states["v"] = v0
        self.state_derivatives["v"] = 0.0
        self.add_port("p")
        self.add_port("n")

    def equations(self, t: float) -> List[float]:
        v = self.ports["p"].across - self.ports["n"].across
        i = self.ports["p"].through
        # v = state, i = C * dv/dt
        return [
            v - self.states["v"],
            i - self.params["C"] * self.state_derivatives["v"],
        ]

    def n_equations(self) -> int:
        return 2


class Inductor(PhysicalComponent):
    """
    Electrical inductor: v = L * di/dt

    Parameters
    ----------
    L : float
        Inductance in Henrys.
    i0 : float
        Initial current.
    """

    def __init__(self, name: str, L: float = 1e-3, i0: float = 0.0):
        super().__init__(name, "electrical")
        self.params["L"] = L
        self.states["i"] = i0
        self.state_derivatives["i"] = 0.0
        self.add_port("p")
        self.add_port("n")

    def equations(self, t: float) -> List[float]:
        v = self.ports["p"].across - self.ports["n"].across
        i = self.ports["p"].through
        return [
            i - self.states["i"],
            v - self.params["L"] * self.state_derivatives["i"],
        ]

    def n_equations(self) -> int:
        return 2


class VoltageSource(PhysicalComponent):
    """
    Ideal voltage source.

    Parameters
    ----------
    V : float or callable
        Voltage value or function V(t).
    """

    def __init__(self, name: str, V: Any = 1.0):
        super().__init__(name, "electrical")
        self.params["V"] = V
        self.add_port("p")
        self.add_port("n")

    def equations(self, t: float) -> List[float]:
        v = self.ports["p"].across - self.ports["n"].across
        V = self.params["V"]
        v_src = V(t) if callable(V) else V
        return [v - v_src]

    def n_equations(self) -> int:
        return 1


class CurrentSource(PhysicalComponent):
    """
    Ideal current source.

    Parameters
    ----------
    I : float or callable
        Current value or function I(t).
    """

    def __init__(self, name: str, I: Any = 1.0):
        super().__init__(name, "electrical")
        self.params["I"] = I
        self.add_port("p")
        self.add_port("n")

    def equations(self, t: float) -> List[float]:
        i = self.ports["p"].through
        I = self.params["I"]
        i_src = I(t) if callable(I) else I
        return [i - i_src]

    def n_equations(self) -> int:
        return 1


class Ground(PhysicalComponent):
    """Electrical ground (reference node, voltage = 0)."""

    def __init__(self, name: str = "ground"):
        super().__init__(name, "electrical")
        self.add_port("p")

    def equations(self, t: float) -> List[float]:
        return [self.ports["p"].across]

    def n_equations(self) -> int:
        return 1


# ============================================================
# Mechanical (Translational) Components
# ============================================================

class Mass(PhysicalComponent):
    """
    Translational mass: F = m * a

    Parameters
    ----------
    m : float
        Mass in kg.
    v0 : float
        Initial velocity.
    x0 : float
        Initial position.
    """

    def __init__(self, name: str, m: float = 1.0, v0: float = 0.0, x0: float = 0.0):
        super().__init__(name, "mechanical_t")
        self.params["m"] = m
        self.states["v"] = v0
        self.states["x"] = x0
        self.state_derivatives["v"] = 0.0
        self.state_derivatives["x"] = v0
        self.add_port("flange")

    def equations(self, t: float) -> List[float]:
        F = self.ports["flange"].through
        v = self.states["v"]
        return [
            self.ports["flange"].across - v,
            F - self.params["m"] * self.state_derivatives["v"],
            self.state_derivatives["x"] - v,
        ]

    def n_equations(self) -> int:
        return 3


class Spring(PhysicalComponent):
    """
    Linear spring: F = k * (x_a - x_b)

    Parameters
    ----------
    k : float
        Spring constant (N/m).
    """

    def __init__(self, name: str, k: float = 1.0):
        super().__init__(name, "mechanical_t")
        self.params["k"] = k
        self.states["dx"] = 0.0  # relative displacement
        self.state_derivatives["dx"] = 0.0
        self.add_port("flange_a")
        self.add_port("flange_b")

    def equations(self, t: float) -> List[float]:
        v_a = self.ports["flange_a"].across
        v_b = self.ports["flange_b"].across
        F = self.ports["flange_a"].through
        return [
            self.state_derivatives["dx"] - (v_a - v_b),
            F - self.params["k"] * self.states["dx"],
            self.ports["flange_a"].through + self.ports["flange_b"].through,
        ]

    def n_equations(self) -> int:
        return 3


class Damper(PhysicalComponent):
    """
    Linear damper: F = d * (v_a - v_b)

    Parameters
    ----------
    d : float
        Damping coefficient (N·s/m).
    """

    def __init__(self, name: str, d: float = 1.0):
        super().__init__(name, "mechanical_t")
        self.params["d"] = d
        self.add_port("flange_a")
        self.add_port("flange_b")

    def equations(self, t: float) -> List[float]:
        v_a = self.ports["flange_a"].across
        v_b = self.ports["flange_b"].across
        F = self.ports["flange_a"].through
        return [
            F - self.params["d"] * (v_a - v_b),
            self.ports["flange_a"].through + self.ports["flange_b"].through,
        ]

    def n_equations(self) -> int:
        return 2


class FixedWall(PhysicalComponent):
    """Fixed wall (velocity = 0)."""

    def __init__(self, name: str = "wall"):
        super().__init__(name, "mechanical_t")
        self.add_port("flange")

    def equations(self, t: float) -> List[float]:
        return [self.ports["flange"].across]

    def n_equations(self) -> int:
        return 1


# ============================================================
# Thermal Components
# ============================================================

class ThermalMass(PhysicalComponent):
    """
    Thermal capacitance: Q = C * dT/dt

    Parameters
    ----------
    C : float
        Thermal capacitance (J/K).
    T0 : float
        Initial temperature (K).
    """

    def __init__(self, name: str, C: float = 1.0, T0: float = 293.15):
        super().__init__(name, "thermal")
        self.params["C"] = C
        self.states["T"] = T0
        self.state_derivatives["T"] = 0.0
        self.add_port("port")

    def equations(self, t: float) -> List[float]:
        Q = self.ports["port"].through
        return [
            self.ports["port"].across - self.states["T"],
            Q - self.params["C"] * self.state_derivatives["T"],
        ]

    def n_equations(self) -> int:
        return 2


class ThermalResistor(PhysicalComponent):
    """
    Thermal resistance: Q = (T_a - T_b) / R

    Parameters
    ----------
    R : float
        Thermal resistance (K/W).
    """

    def __init__(self, name: str, R: float = 1.0):
        super().__init__(name, "thermal")
        self.params["R"] = R
        self.add_port("port_a")
        self.add_port("port_b")

    def equations(self, t: float) -> List[float]:
        T_a = self.ports["port_a"].across
        T_b = self.ports["port_b"].across
        Q = self.ports["port_a"].through
        return [
            Q - (T_a - T_b) / self.params["R"],
            self.ports["port_a"].through + self.ports["port_b"].through,
        ]

    def n_equations(self) -> int:
        return 2


class FixedTemperature(PhysicalComponent):
    """Fixed temperature boundary condition."""

    def __init__(self, name: str, T: float = 293.15):
        super().__init__(name, "thermal")
        self.params["T"] = T
        self.add_port("port")

    def equations(self, t: float) -> List[float]:
        return [self.ports["port"].across - self.params["T"]]

    def n_equations(self) -> int:
        return 1


# ============================================================
# Physical System (assembles and solves)
# ============================================================

class PhysicalSystem:
    """
    Assembles physical components into a DAE system and solves it.

    Examples
    --------
    >>> sys = PhysicalSystem("RC_circuit")
    >>> vs = VoltageSource("vs", V=5.0)
    >>> r = Resistor("r", R=1000)
    >>> c = Capacitor("c", C=1e-6)
    >>> gnd = Ground("gnd")
    >>> sys.add(vs, r, c, gnd)
    >>> sys.connect(vs, "p", r, "p")
    >>> sys.connect(r, "n", c, "p")
    >>> sys.connect(c, "n", gnd, "p")
    >>> sys.connect(vs, "n", gnd, "p")
    >>> result = sys.simulate(t_span=(0, 0.01), dt=1e-5)
    """

    def __init__(self, name: str = "System"):
        self.name = name
        self.components: Dict[str, PhysicalComponent] = {}
        self.connections: List[PhysicalConnection] = []
        self._nodes: Dict[str, List[PhysicalPort]] = {}

    def add(self, *components: PhysicalComponent) -> "PhysicalSystem":
        """Add one or more components."""
        for comp in components:
            if comp.name in self.components:
                raise ValueError(f"Component '{comp.name}' already exists")
            self.components[comp.name] = comp
        return self

    def connect(
        self,
        comp_a: PhysicalComponent,
        port_a: str,
        comp_b: PhysicalComponent,
        port_b: str,
    ) -> "PhysicalSystem":
        """
        Connect two ports. Connected ports share the same across variable
        and their through variables sum to zero (Kirchhoff's laws).
        """
        pa = comp_a.ports[port_a]
        pb = comp_b.ports[port_b]
        self.connections.append(PhysicalConnection(pa, pb))

        # Group into nodes
        key_a = pa.key
        key_b = pb.key

        # Find existing node
        node_a = None
        node_b = None
        for node_name, ports in self._nodes.items():
            for p in ports:
                if p.key == key_a:
                    node_a = node_name
                if p.key == key_b:
                    node_b = node_name

        if node_a is None and node_b is None:
            node_name = f"node_{len(self._nodes)}"
            self._nodes[node_name] = [pa, pb]
        elif node_a is not None and node_b is None:
            self._nodes[node_a].append(pb)
        elif node_a is None and node_b is not None:
            self._nodes[node_b].append(pa)
        elif node_a != node_b:
            # Merge nodes
            self._nodes[node_a].extend(self._nodes[node_b])
            del self._nodes[node_b]

        return self

    def simulate(
        self,
        t_span: Tuple[float, float] = (0, 1),
        dt: float = 0.001,
        method: str = "implicit_euler",
    ) -> Dict[str, np.ndarray]:
        """
        Simulate the physical system.

        Parameters
        ----------
        t_span : tuple
            (start_time, end_time).
        dt : float
            Time step.
        method : str
            'implicit_euler' or 'trapezoidal'.

        Returns
        -------
        dict
            Dictionary with 'time' and component state histories.
        """
        t0, tf = t_span
        times = np.arange(t0, tf + dt * 0.5, dt)

        # Collect all state variables
        state_names = []
        state_values = []
        deriv_values = []

        for comp in self.components.values():
            for sname, sval in comp.states.items():
                state_names.append(f"{comp.name}.{sname}")
                state_values.append(sval)
                deriv_values.append(comp.state_derivatives.get(sname, 0.0))

        x = np.array(state_values)
        xdot = np.array(deriv_values)
        n_states = len(x)

        # Collect node across variables
        node_names = list(self._nodes.keys())
        n_nodes = len(node_names)

        # Collect through variables (one per port pair per connection)
        n_through = sum(comp.n_equations() for comp in self.components.values()) - n_states

        # Storage
        history = {"time": times}
        for sn in state_names:
            history[sn] = np.zeros(len(times))
        history[state_names[0] if state_names else "dummy"] = np.zeros(len(times))

        # Initialize history
        for i, sn in enumerate(state_names):
            history[sn][0] = x[i]

        # Time stepping with implicit Euler
        for step in range(1, len(times)):
            t = times[step]

            # Simple implicit Euler: solve F(x_new, (x_new - x)/dt, t) = 0
            x_new = x.copy()

            for newton_iter in range(20):
                xdot_new = (x_new - x) / dt

                # Update component states
                idx = 0
                for comp in self.components.values():
                    for sname in comp.states:
                        comp.states[sname] = x_new[idx]
                        comp.state_derivatives[sname] = xdot_new[idx]
                        idx += 1

                # Update node across variables (simple averaging)
                for node_name, ports in self._nodes.items():
                    avg = np.mean([p.across for p in ports])
                    for p in ports:
                        p.across = avg

                # Collect all residuals
                residuals = []
                for comp in self.components.values():
                    residuals.extend(comp.equations(t))

                # Add node connection equations (across equality)
                for node_name, ports in self._nodes.items():
                    for i in range(1, len(ports)):
                        residuals.append(ports[0].across - ports[i].across)

                # Add through-variable sum = 0 for each node
                for node_name, ports in self._nodes.items():
                    residuals.append(sum(p.through for p in ports))

                res = np.array(residuals[:n_states] if n_states > 0 else residuals)
                if len(res) == 0:
                    break

                res_norm = np.linalg.norm(res)
                if res_norm < 1e-10:
                    break

                # Numerical Jacobian
                J = np.zeros((len(res), n_states))
                eps = 1e-8
                for j in range(n_states):
                    x_pert = x_new.copy()
                    x_pert[j] += eps * (1 + abs(x_new[j]))
                    xdot_pert = (x_pert - x) / dt

                    idx2 = 0
                    for comp in self.components.values():
                        for sname in comp.states:
                            comp.states[sname] = x_pert[idx2]
                            comp.state_derivatives[sname] = xdot_pert[idx2]
                            idx2 += 1

                    res_pert = []
                    for comp in self.components.values():
                        res_pert.extend(comp.equations(t))
                    res_pert = np.array(res_pert[:n_states])

                    J[:, j] = (res_pert - res) / (eps * (1 + abs(x_new[j])))

                # Restore states
                idx2 = 0
                for comp in self.components.values():
                    for sname in comp.states:
                        comp.states[sname] = x_new[idx2]
                        comp.state_derivatives[sname] = xdot_new[idx2]
                        idx2 += 1

                try:
                    dx = np.linalg.lstsq(J, -res, rcond=None)[0]
                except np.linalg.LinAlgError:
                    break

                x_new += dx

            x = x_new
            for i, sn in enumerate(state_names):
                history[sn][step] = x[i]

        return history

    def __repr__(self):
        return (f"PhysicalSystem('{self.name}', "
                f"components={len(self.components)}, "
                f"nodes={len(self._nodes)})")


__all__ = [
    "PhysicalPort",
    "PhysicalConnection",
    "PhysicalComponent",
    "Resistor",
    "Capacitor",
    "Inductor",
    "VoltageSource",
    "CurrentSource",
    "Ground",
    "Mass",
    "Spring",
    "Damper",
    "FixedWall",
    "ThermalMass",
    "ThermalResistor",
    "FixedTemperature",
    "PhysicalSystem",
]
