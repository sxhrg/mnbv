"""
Circuit Netlist Module

Circuit class for building and solving circuits, SPICE netlist parsing
and export.  Pure NumPy.
"""

import numpy as np
from typing import Dict, List, Tuple, Optional

from hala.circuit.components import (
    Component, Resistor, Capacitor, Inductor,
    VoltageSource, CurrentSource, Diode,
)


# Special node constants
Ground = "0"
GND = "0"


class Node:
    """Circuit node."""

    def __init__(self, name: str):
        self.name = name
        self.voltage = 0.0

    def __repr__(self):
        return f"Node({self.name})"

    def __str__(self):
        return self.name


class Circuit:
    """
    Circuit container: holds components and nodes, builds MNA matrices,
    and provides convenience methods for DC / AC analysis.

    Examples
    --------
    >>> ckt = Circuit("RC Filter")
    >>> ckt.add_resistor(1000, "in", "out")
    >>> ckt.add_capacitor(1e-6, "out", "0")
    >>> ckt.add_component(VoltageSource(value=5, nodes=("in", "0")))
    >>> result = ckt.solve_dc()
    """

    def __init__(self, name: str = "Circuit"):
        self.name = name
        self.components: List[Component] = []
        self._nodes: set = set()
        self._ground = "0"

    # ---------- add helpers ----------

    def add_component(self, component: Component) -> 'Circuit':
        """Add an arbitrary component."""
        self.components.append(component)
        if hasattr(component, 'nodes'):
            for nd in component.nodes:
                if nd and nd != self._ground:
                    self._nodes.add(nd)
        return self

    # Alias
    add = add_component

    def add_resistor(self, value: float, n1: str, n2: str,
                     name: str = "") -> 'Circuit':
        r = Resistor(value=value, nodes=(n1, n2), name=name)
        return self.add_component(r)

    def add_capacitor(self, value: float, n1: str, n2: str,
                      name: str = "") -> 'Circuit':
        c = Capacitor(value=value, nodes=(n1, n2), name=name)
        return self.add_component(c)

    def add_inductor(self, value: float, n1: str, n2: str,
                     name: str = "") -> 'Circuit':
        l = Inductor(value=value, nodes=(n1, n2), name=name)
        return self.add_component(l)

    def add_voltage_source(self, value: float, n_pos: str, n_neg: str,
                           name: str = "", **kwargs) -> 'Circuit':
        vs = VoltageSource(value=value, nodes=(n_pos, n_neg), name=name, **kwargs)
        return self.add_component(vs)

    def add_current_source(self, value: float, n_pos: str, n_neg: str,
                           name: str = "", **kwargs) -> 'Circuit':
        cs = CurrentSource(value=value, nodes=(n_pos, n_neg), name=name, **kwargs)
        return self.add_component(cs)

    # ---------- queries ----------

    def get_nodes(self) -> List[str]:
        """Return sorted list of non-ground node names."""
        return sorted(self._nodes)

    def count_voltage_sources(self) -> int:
        count = 0
        for comp in self.components:
            if hasattr(comp, 'voltage') and not hasattr(comp, 'resistance'):
                count += 1
        return count

    def get_component(self, name: str) -> Optional[Component]:
        for comp in self.components:
            if comp.name == name:
                return comp
        return None

    def remove(self, component_name: str):
        self.components = [c for c in self.components if c.name != component_name]

    # ---------- MNA matrices ----------

    def get_mna_matrices(self) -> Tuple[np.ndarray, np.ndarray]:
        """
        Build the MNA conductance matrix G and excitation vector I.

        Returns
        -------
        G : ndarray, shape (m, m)
        I : ndarray, shape (m,)
            where m = n_nodes + n_voltage_sources.
        """
        nodes = self.get_nodes()
        n_nodes = len(nodes)
        n_vsrc = self.count_voltage_sources()
        size = n_nodes + n_vsrc

        G = np.zeros((size, size))
        I = np.zeros(size)
        node_idx = {nd: i for i, nd in enumerate(nodes)}

        vs_idx = n_nodes
        for comp in self.components:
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

            elif hasattr(comp, 'voltage') and not hasattr(comp, 'resistance'):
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
                cur = comp.current if hasattr(comp, 'current') else comp.value
                if i1 >= 0:
                    I[i1] -= cur
                if i2 >= 0:
                    I[i2] += cur

        return G, I

    # ---------- solve ----------

    def solve_dc(self) -> Dict[str, float]:
        """Solve DC operating point. Returns node voltages and source currents."""
        from hala.circuit.analysis import dc_analysis
        return dc_analysis(self)

    def solve_ac(self, frequencies: np.ndarray):
        """AC sweep. Returns AnalysisResult."""
        from hala.circuit.analysis import ac_analysis
        return ac_analysis(self, frequencies)

    # ---------- SPICE export ----------

    def to_spice(self) -> str:
        lines = [f"* {self.name}"]
        for comp in self.components:
            if hasattr(comp, 'spice'):
                lines.append(comp.spice())
        lines.append(".END")
        return "\n".join(lines)

    def __repr__(self):
        return f"Circuit('{self.name}', {len(self.components)} components)"


# ====================== SPICE Parser ======================

def _parse_value(s: str) -> float:
    """Parse a SPICE value string with engineering suffixes."""
    s = s.strip().upper()
    multipliers = {
        'F': 1e-15, 'P': 1e-12, 'N': 1e-9, 'U': 1e-6,
        'M': 1e-3, 'K': 1e3, 'MEG': 1e6, 'G': 1e9, 'T': 1e12,
    }
    for suffix, mult in sorted(multipliers.items(), key=lambda x: -len(x[0])):
        if s.endswith(suffix):
            return float(s[:-len(suffix)]) * mult
    return float(s)


def parse_spice(netlist_str: str) -> Circuit:
    """
    Parse a simple SPICE netlist string into a Circuit.

    Supported elements: R, C, L, V, I, D.

    Parameters
    ----------
    netlist_str : str

    Returns
    -------
    Circuit
    """
    circuit = Circuit()
    lines = netlist_str.strip().split('\n')

    for line in lines:
        line = line.strip()
        if not line or line.startswith('.'):
            continue
        if line.startswith('*'):
            if not circuit.name or circuit.name == "Circuit":
                circuit.name = line[1:].strip()
            continue

        parts = line.split()
        if not parts:
            continue

        elem = parts[0].upper()
        name = parts[0][1:] if len(parts[0]) > 1 else str(id(line) % 10000)

        try:
            if elem.startswith('R'):
                val = _parse_value(parts[3])
                circuit.add_component(Resistor(value=val, nodes=(parts[1], parts[2]), name=name))

            elif elem.startswith('C'):
                val = _parse_value(parts[3])
                circuit.add_component(Capacitor(value=val, nodes=(parts[1], parts[2]), name=name))

            elif elem.startswith('L'):
                val = _parse_value(parts[3])
                circuit.add_component(Inductor(value=val, nodes=(parts[1], parts[2]), name=name))

            elif elem.startswith('V'):
                dc_val = 0.0
                ac_mag = 0.0
                ac_phase = 0.0
                i = 3
                while i < len(parts):
                    p = parts[i].upper()
                    if p == 'DC' and i + 1 < len(parts):
                        dc_val = _parse_value(parts[i + 1])
                        i += 2
                    elif p == 'AC' and i + 1 < len(parts):
                        ac_mag = _parse_value(parts[i + 1])
                        i += 2
                        if i < len(parts):
                            try:
                                ac_phase = float(parts[i])
                                i += 1
                            except ValueError:
                                pass
                    else:
                        try:
                            dc_val = _parse_value(p)
                        except ValueError:
                            pass
                        i += 1

                circuit.add_component(VoltageSource(
                    value=dc_val, ac_magnitude=ac_mag, ac_phase=ac_phase,
                    nodes=(parts[1], parts[2]), name=name))

            elif elem.startswith('I'):
                val = _parse_value(parts[3])
                circuit.add_component(CurrentSource(
                    value=val, nodes=(parts[1], parts[2]), name=name))

            elif elem.startswith('D'):
                circuit.add_component(Diode(nodes=(parts[1], parts[2]), name=name))

        except (IndexError, ValueError):
            pass  # skip unparseable lines

    return circuit


def export_spice(circuit: Circuit, filename: str = None) -> str:
    """
    Export a Circuit to SPICE netlist format.

    Parameters
    ----------
    circuit : Circuit
    filename : str, optional
        If given, write the netlist to this file.

    Returns
    -------
    netlist : str
    """
    netlist = circuit.to_spice()
    if filename:
        with open(filename, 'w') as f:
            f.write(netlist)
    return netlist


__all__ = [
    'Circuit', 'Node', 'Ground', 'GND',
    'parse_spice', 'export_spice',
]
