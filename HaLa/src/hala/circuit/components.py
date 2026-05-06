"""
Circuit Components Module

Base Component class and concrete element types: Resistor, Capacitor,
Inductor, VoltageSource, CurrentSource, Diode, MOSFET, OpAmp.
Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional
from dataclasses import dataclass, field


# ====================== Base Component ======================

@dataclass
class Component:
    """Base class for all circuit elements."""
    name: str = ""
    nodes: Tuple[str, ...] = ("", "")

    def __post_init__(self):
        if not self.name:
            self.name = f"{self.__class__.__name__}_{id(self) % 10000}"


# ====================== Passive Elements ======================

@dataclass
class Resistor(Component):
    """
    Resistor.

    Parameters
    ----------
    value : float
        Resistance in Ohms.
    node1, node2 : str
        Connected nodes.
    """
    value: float = 1000.0

    @property
    def resistance(self):
        return self.value

    def impedance(self, freq: float = 0.0) -> complex:
        return complex(self.value, 0.0)

    def spice(self) -> str:
        return f"R{self.name} {self.nodes[0]} {self.nodes[1]} {self.value}"


@dataclass
class Capacitor(Component):
    """
    Capacitor.

    Parameters
    ----------
    value : float
        Capacitance in Farads.
    initial_voltage : float
        Initial voltage across the capacitor (V).
    """
    value: float = 1e-6
    initial_voltage: float = 0.0

    @property
    def capacitance(self):
        return self.value

    def impedance(self, freq: float) -> complex:
        if freq == 0:
            return complex(float('inf'), 0.0)
        omega = 2.0 * np.pi * freq
        return complex(0.0, -1.0 / (omega * self.value))

    def reactance(self, freq: float) -> float:
        if freq == 0:
            return float('inf')
        return 1.0 / (2.0 * np.pi * freq * self.value)

    def spice(self) -> str:
        ic = f" IC={self.initial_voltage}" if self.initial_voltage != 0 else ""
        return f"C{self.name} {self.nodes[0]} {self.nodes[1]} {self.value}{ic}"


@dataclass
class Inductor(Component):
    """
    Inductor.

    Parameters
    ----------
    value : float
        Inductance in Henrys.
    initial_current : float
        Initial current through the inductor (A).
    """
    value: float = 1e-3
    initial_current: float = 0.0

    @property
    def inductance(self):
        return self.value

    def impedance(self, freq: float) -> complex:
        omega = 2.0 * np.pi * freq
        return complex(0.0, omega * self.value)

    def reactance(self, freq: float) -> float:
        return 2.0 * np.pi * freq * self.value

    def spice(self) -> str:
        ic = f" IC={self.initial_current}" if self.initial_current != 0 else ""
        return f"L{self.name} {self.nodes[0]} {self.nodes[1]} {self.value}{ic}"


# ====================== Sources ======================

@dataclass
class VoltageSource(Component):
    """
    Voltage source (DC, AC, or time-varying).

    Parameters
    ----------
    value : float
        DC voltage (V).
    ac_magnitude : float
        AC magnitude (V).
    ac_phase : float
        AC phase (degrees).
    frequency : float
        Frequency for transient waveforms (Hz).
    waveform : str
        'dc', 'sin', 'pulse', 'pwl'.
    """
    value: float = 0.0
    ac_magnitude: float = 0.0
    ac_phase: float = 0.0
    frequency: float = 0.0
    waveform: str = 'dc'

    @property
    def voltage(self):
        return self.value

    @voltage.setter
    def voltage(self, v):
        self.value = v

    def value_at(self, t: float) -> float:
        """Instantaneous voltage at time *t*."""
        if self.waveform == 'dc':
            return self.value
        elif self.waveform == 'sin':
            phase_rad = np.deg2rad(self.ac_phase)
            return self.value + self.ac_magnitude * np.sin(
                2.0 * np.pi * self.frequency * t + phase_rad)
        return self.value

    def spice(self) -> str:
        if self.waveform == 'dc':
            ac = f" AC {self.ac_magnitude} {self.ac_phase}" if self.ac_magnitude else ""
            return f"V{self.name} {self.nodes[0]} {self.nodes[1]} DC {self.value}{ac}"
        elif self.waveform == 'sin':
            return (f"V{self.name} {self.nodes[0]} {self.nodes[1]} "
                    f"SIN({self.value} {self.ac_magnitude} {self.frequency})")
        return f"V{self.name} {self.nodes[0]} {self.nodes[1]} {self.value}"


@dataclass
class CurrentSource(Component):
    """
    Current source.

    Parameters
    ----------
    value : float
        DC current (A).
    ac_magnitude : float
        AC magnitude (A).
    ac_phase : float
        AC phase (degrees).
    """
    value: float = 0.0
    ac_magnitude: float = 0.0
    ac_phase: float = 0.0

    @property
    def current(self):
        return self.value

    @current.setter
    def current(self, i):
        self.value = i

    def spice(self) -> str:
        ac = f" AC {self.ac_magnitude} {self.ac_phase}" if self.ac_magnitude else ""
        return f"I{self.name} {self.nodes[0]} {self.nodes[1]} DC {self.value}{ac}"


# ====================== Semiconductor Devices ======================

@dataclass
class Diode(Component):
    """
    Diode (Shockley model).

    Parameters
    ----------
    Is : float
        Saturation current (A).
    Vt : float
        Thermal voltage (V), ~26 mV at room temperature.
    n : float
        Ideality factor.
    """
    Is: float = 1e-14
    Vt: float = 0.026
    n: float = 1.0

    def current_at(self, V: float) -> float:
        """Diode current: I = Is * (exp(V / (n*Vt)) - 1)."""
        return self.Is * (np.exp(V / (self.n * self.Vt)) - 1.0)

    def conductance(self, V: float) -> float:
        """Small-signal conductance dI/dV at bias V."""
        return self.Is / (self.n * self.Vt) * np.exp(V / (self.n * self.Vt))

    def spice(self) -> str:
        return f"D{self.name} {self.nodes[0]} {self.nodes[1]} DMODEL"


@dataclass
class MOSFET(Component):
    """
    Simple MOSFET (square-law model).

    Parameters
    ----------
    Kn : float
        Transconductance parameter (A/V^2).
    Vth : float
        Threshold voltage (V).
    lambda_ : float
        Channel-length modulation parameter (1/V).
    mos_type : str
        'nmos' or 'pmos'.
    """
    Kn: float = 1e-3
    Vth: float = 0.7
    lambda_: float = 0.0
    mos_type: str = 'nmos'
    nodes: Tuple[str, str, str] = ("", "", "")  # D, G, S

    def drain_current(self, Vgs: float, Vds: float) -> float:
        """Compute drain current in saturation / triode."""
        if self.mos_type == 'pmos':
            Vgs, Vds = -Vgs, -Vds

        if Vgs <= self.Vth:
            return 0.0  # cutoff

        Vov = Vgs - self.Vth
        if Vds >= Vov:
            # Saturation
            Id = 0.5 * self.Kn * Vov ** 2 * (1.0 + self.lambda_ * Vds)
        else:
            # Triode
            Id = self.Kn * (Vov * Vds - 0.5 * Vds ** 2) * (1.0 + self.lambda_ * Vds)

        return Id if self.mos_type == 'nmos' else -Id

    def spice(self) -> str:
        return (f"M{self.name} {' '.join(self.nodes)} "
                f"{'NMOS' if self.mos_type == 'nmos' else 'PMOS'}")


@dataclass
class OpAmp(Component):
    """
    Operational amplifier (simplified model).

    Parameters
    ----------
    gain : float
        Open-loop voltage gain.
    bandwidth : float
        Gain-bandwidth product (Hz).
    slew_rate : float
        Slew rate (V/us).
    """
    gain: float = 1e5
    bandwidth: float = 1e6
    slew_rate: float = 1.0
    nodes: Tuple[str, str, str] = ("", "", "")  # out, in+, in-

    def output_voltage(self, v_plus: float, v_minus: float,
                       v_supply: float = 15.0) -> float:
        """Compute output voltage (clipped to supply rails)."""
        v_out = self.gain * (v_plus - v_minus)
        return float(np.clip(v_out, -v_supply, v_supply))

    def closed_loop_gain(self, Rf: float, Rin: float) -> float:
        """Inverting amplifier closed-loop gain: -Rf / Rin."""
        return -Rf / Rin

    def spice(self) -> str:
        return f"X{self.name} {' '.join(self.nodes)} OPAMP"


__all__ = [
    'Component',
    'Resistor', 'Capacitor', 'Inductor',
    'VoltageSource', 'CurrentSource',
    'Diode', 'MOSFET', 'OpAmp',
]
