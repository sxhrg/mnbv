"""
HaLa Physical Units and Dimensional Analysis Module

A lightweight units system built on NumPy:
- SI base and derived units
- Automatic dimensional analysis and unit conversion
- Quantity class with unit-aware arithmetic
- Unit registry with custom unit definitions
- Temperature conversions (absolute and relative)
- CGS, Imperial, and natural unit systems
- Dimensionless analysis (Buckingham Pi theorem)
"""

import numpy as np
from typing import Dict, Optional, Tuple, Union, List
from dataclasses import dataclass
from copy import deepcopy


# ====================== Dimension Representation ======================

# SI base dimensions: [length, mass, time, current, temperature, amount, luminosity]
# Stored as a 7-element integer array of exponents.

DIM_NAMES = ['L', 'M', 'T', 'I', 'Theta', 'N', 'J']
DIM_LABELS = ['length', 'mass', 'time', 'current', 'temperature',
              'amount', 'luminous_intensity']

DIMENSIONLESS = np.zeros(7, dtype=int)


@dataclass(frozen=True)
class Dimension:
    """Physical dimension as a vector of SI base dimension exponents."""
    exponents: Tuple[int, ...]

    def __post_init__(self):
        if len(self.exponents) != 7:
            object.__setattr__(self, 'exponents',
                               tuple(list(self.exponents) + [0] * (7 - len(self.exponents))))

    @property
    def is_dimensionless(self) -> bool:
        return all(e == 0 for e in self.exponents)

    def __mul__(self, other: 'Dimension') -> 'Dimension':
        return Dimension(tuple(a + b for a, b in zip(self.exponents, other.exponents)))

    def __truediv__(self, other: 'Dimension') -> 'Dimension':
        return Dimension(tuple(a - b for a, b in zip(self.exponents, other.exponents)))

    def __pow__(self, n: int) -> 'Dimension':
        return Dimension(tuple(e * n for e in self.exponents))

    def __eq__(self, other) -> bool:
        if not isinstance(other, Dimension):
            return False
        return self.exponents == other.exponents

    def __hash__(self) -> int:
        return hash(self.exponents)

    def __repr__(self) -> str:
        if self.is_dimensionless:
            return "dimensionless"
        parts = []
        for name, exp in zip(DIM_NAMES, self.exponents):
            if exp == 1:
                parts.append(name)
            elif exp != 0:
                parts.append(f"{name}^{exp}")
        return " * ".join(parts)


# Standard dimensions
DIM_LENGTH = Dimension((1, 0, 0, 0, 0, 0, 0))
DIM_MASS = Dimension((0, 1, 0, 0, 0, 0, 0))
DIM_TIME = Dimension((0, 0, 1, 0, 0, 0, 0))
DIM_CURRENT = Dimension((0, 0, 0, 1, 0, 0, 0))
DIM_TEMPERATURE = Dimension((0, 0, 0, 0, 1, 0, 0))
DIM_AMOUNT = Dimension((0, 0, 0, 0, 0, 1, 0))
DIM_LUMINOSITY = Dimension((0, 0, 0, 0, 0, 0, 1))
DIM_NONE = Dimension((0, 0, 0, 0, 0, 0, 0))

# Derived dimensions
DIM_VELOCITY = DIM_LENGTH / DIM_TIME
DIM_ACCELERATION = DIM_VELOCITY / DIM_TIME
DIM_FORCE = DIM_MASS * DIM_ACCELERATION
DIM_ENERGY = DIM_FORCE * DIM_LENGTH
DIM_POWER = DIM_ENERGY / DIM_TIME
DIM_PRESSURE = DIM_FORCE / DIM_LENGTH**2
DIM_CHARGE = DIM_CURRENT * DIM_TIME
DIM_VOLTAGE = DIM_ENERGY / DIM_CHARGE
DIM_RESISTANCE = DIM_VOLTAGE / DIM_CURRENT
DIM_CAPACITANCE = DIM_CHARGE / DIM_VOLTAGE
DIM_FREQUENCY = Dimension((0, 0, -1, 0, 0, 0, 0))
DIM_AREA = DIM_LENGTH**2
DIM_VOLUME = DIM_LENGTH**3
DIM_DENSITY = DIM_MASS / DIM_VOLUME
DIM_MOMENTUM = DIM_MASS * DIM_VELOCITY
DIM_ANGULAR_MOMENTUM = DIM_MOMENTUM * DIM_LENGTH


# ====================== Unit Definition ======================

@dataclass
class Unit:
    """
    A physical unit with a scale factor relative to SI and a dimension.

    Example: km = Unit('km', 1000.0, DIM_LENGTH)
    """
    name: str
    scale: float          # Multiplier to convert to SI base
    dimension: Dimension
    offset: float = 0.0   # For temperature units (Celsius, Fahrenheit)

    def __repr__(self) -> str:
        return self.name

    def __mul__(self, other: 'Unit') -> 'Unit':
        return Unit(f"{self.name}*{other.name}",
                    self.scale * other.scale,
                    self.dimension * other.dimension)

    def __truediv__(self, other: 'Unit') -> 'Unit':
        return Unit(f"{self.name}/{other.name}",
                    self.scale / other.scale,
                    self.dimension / other.dimension)

    def __pow__(self, n: int) -> 'Unit':
        return Unit(f"{self.name}^{n}",
                    self.scale ** n,
                    self.dimension ** n)

    def is_compatible(self, other: 'Unit') -> bool:
        """Check if two units have the same dimension."""
        return self.dimension == other.dimension


# ====================== SI Base Units ======================

# Length
meter = Unit('m', 1.0, DIM_LENGTH)
kilometer = Unit('km', 1e3, DIM_LENGTH)
centimeter = Unit('cm', 1e-2, DIM_LENGTH)
millimeter = Unit('mm', 1e-3, DIM_LENGTH)
micrometer = Unit('um', 1e-6, DIM_LENGTH)
nanometer = Unit('nm', 1e-9, DIM_LENGTH)
angstrom = Unit('A', 1e-10, DIM_LENGTH)

# Mass
kilogram = Unit('kg', 1.0, DIM_MASS)
gram = Unit('g', 1e-3, DIM_MASS)
milligram = Unit('mg', 1e-6, DIM_MASS)
tonne = Unit('t', 1e3, DIM_MASS)

# Time
second = Unit('s', 1.0, DIM_TIME)
millisecond = Unit('ms', 1e-3, DIM_TIME)
microsecond = Unit('us', 1e-6, DIM_TIME)
minute = Unit('min', 60.0, DIM_TIME)
hour = Unit('hr', 3600.0, DIM_TIME)
day = Unit('day', 86400.0, DIM_TIME)
year = Unit('yr', 365.25 * 86400.0, DIM_TIME)

# Current
ampere = Unit('A', 1.0, DIM_CURRENT)
milliampere = Unit('mA', 1e-3, DIM_CURRENT)

# Temperature
kelvin = Unit('K', 1.0, DIM_TEMPERATURE)
celsius = Unit('degC', 1.0, DIM_TEMPERATURE, offset=273.15)
fahrenheit = Unit('degF', 5/9, DIM_TEMPERATURE, offset=255.372)

# Amount
mole = Unit('mol', 1.0, DIM_AMOUNT)

# Luminous intensity
candela = Unit('cd', 1.0, DIM_LUMINOSITY)

# ====================== Derived SI Units ======================

newton = Unit('N', 1.0, DIM_FORCE)
joule = Unit('J', 1.0, DIM_ENERGY)
watt = Unit('W', 1.0, DIM_POWER)
pascal = Unit('Pa', 1.0, DIM_PRESSURE)
hertz = Unit('Hz', 1.0, DIM_FREQUENCY)
coulomb = Unit('C', 1.0, DIM_CHARGE)
volt = Unit('V', 1.0, DIM_VOLTAGE)
ohm = Unit('ohm', 1.0, DIM_RESISTANCE)
farad = Unit('F', 1.0, DIM_CAPACITANCE)

# Common derived
kilonewton = Unit('kN', 1e3, DIM_FORCE)
megapascal = Unit('MPa', 1e6, DIM_PRESSURE)
gigapascal = Unit('GPa', 1e9, DIM_PRESSURE)
kilojoule = Unit('kJ', 1e3, DIM_ENERGY)
megajoule = Unit('MJ', 1e6, DIM_ENERGY)
kilowatt = Unit('kW', 1e3, DIM_POWER)
megawatt = Unit('MW', 1e6, DIM_POWER)
gigawatt = Unit('GW', 1e9, DIM_POWER)
kilohertz = Unit('kHz', 1e3, DIM_FREQUENCY)
megahertz = Unit('MHz', 1e6, DIM_FREQUENCY)
gigahertz = Unit('GHz', 1e9, DIM_FREQUENCY)

# ====================== Imperial Units ======================

inch = Unit('in', 0.0254, DIM_LENGTH)
foot = Unit('ft', 0.3048, DIM_LENGTH)
yard = Unit('yd', 0.9144, DIM_LENGTH)
mile = Unit('mi', 1609.344, DIM_LENGTH)
nautical_mile = Unit('nmi', 1852.0, DIM_LENGTH)

pound_mass = Unit('lbm', 0.453592, DIM_MASS)
ounce = Unit('oz', 0.0283495, DIM_MASS)
slug = Unit('slug', 14.5939, DIM_MASS)

pound_force = Unit('lbf', 4.44822, DIM_FORCE)

psi = Unit('psi', 6894.76, DIM_PRESSURE)
atmosphere = Unit('atm', 101325.0, DIM_PRESSURE)
bar = Unit('bar', 1e5, DIM_PRESSURE)
torr = Unit('torr', 133.322, DIM_PRESSURE)

calorie = Unit('cal', 4.184, DIM_ENERGY)
kilocalorie = Unit('kcal', 4184.0, DIM_ENERGY)
btu = Unit('BTU', 1055.06, DIM_ENERGY)
electronvolt = Unit('eV', 1.602176634e-19, DIM_ENERGY)

horsepower = Unit('hp', 745.7, DIM_POWER)

gallon = Unit('gal', 3.78541e-3, DIM_VOLUME)
liter = Unit('L', 1e-3, DIM_VOLUME)
milliliter = Unit('mL', 1e-6, DIM_VOLUME)

# ====================== CGS Units ======================

dyne = Unit('dyn', 1e-5, DIM_FORCE)
erg = Unit('erg', 1e-7, DIM_ENERGY)
poise = Unit('P', 0.1, DIM_MASS / (DIM_LENGTH * DIM_TIME))
stokes = Unit('St', 1e-4, DIM_LENGTH**2 / DIM_TIME)
gauss = Unit('G', 1e-4, DIM_MASS / (DIM_CURRENT * DIM_TIME**2))

# ====================== Natural / Astronomical Units ======================

light_year = Unit('ly', 9.461e15, DIM_LENGTH)
parsec = Unit('pc', 3.086e16, DIM_LENGTH)
astronomical_unit = Unit('AU', 1.496e11, DIM_LENGTH)
solar_mass = Unit('M_sun', 1.989e30, DIM_MASS)
earth_mass = Unit('M_earth', 5.972e24, DIM_MASS)


# ====================== Physical Constants ======================

class PhysicalConstants:
    """Fundamental physical constants in SI units."""
    c = 299792458.0                    # speed of light [m/s]
    G = 6.67430e-11                    # gravitational constant [m^3 kg^-1 s^-2]
    h = 6.62607015e-34                 # Planck constant [J s]
    hbar = 1.054571817e-34             # reduced Planck constant [J s]
    k_B = 1.380649e-23                 # Boltzmann constant [J/K]
    N_A = 6.02214076e23               # Avogadro number [1/mol]
    e = 1.602176634e-19               # elementary charge [C]
    epsilon_0 = 8.8541878128e-12      # vacuum permittivity [F/m]
    mu_0 = 1.25663706212e-6           # vacuum permeability [H/m]
    m_e = 9.1093837015e-31            # electron mass [kg]
    m_p = 1.67262192369e-27           # proton mass [kg]
    m_n = 1.67492749804e-27           # neutron mass [kg]
    sigma = 5.670374419e-8            # Stefan-Boltzmann constant [W m^-2 K^-4]
    R = 8.314462618                    # gas constant [J mol^-1 K^-1]
    alpha = 7.2973525693e-3           # fine structure constant
    a_0 = 5.29177210903e-11           # Bohr radius [m]
    Ry = 13.605693122994              # Rydberg energy [eV]
    g = 9.80665                        # standard gravity [m/s^2]


constants = PhysicalConstants()


# ====================== Quantity Class ======================

class Quantity:
    """
    A physical quantity: a numerical value with an associated unit.

    Supports unit-aware arithmetic with automatic dimensional checking.

    Examples
    --------
    >>> v = Quantity(100, kilometer) / Quantity(2, hour)
    >>> v.to(meter / second)
    Quantity(13.8889, m/s)
    """

    __slots__ = ('value', 'unit')

    def __init__(self, value: Union[float, np.ndarray], unit: Unit = None):
        if unit is None:
            unit = Unit('1', 1.0, DIM_NONE)
        if isinstance(value, np.ndarray):
            self.value = value.astype(float)
        else:
            self.value = float(value)
        self.unit = unit

    def to_si(self) -> 'Quantity':
        """Convert to SI base units."""
        if self.unit.offset != 0.0:
            new_val = self.value * self.unit.scale + self.unit.offset
        else:
            new_val = self.value * self.unit.scale
        dim = self.unit.dimension
        # Build SI unit name from dimension
        parts = []
        si_names = ['m', 'kg', 's', 'A', 'K', 'mol', 'cd']
        for name, exp in zip(si_names, dim.exponents):
            if exp == 1:
                parts.append(name)
            elif exp != 0:
                parts.append(f"{name}^{exp}")
        si_name = "*".join(parts) if parts else "1"
        return Quantity(new_val, Unit(si_name, 1.0, dim))

    def to(self, target_unit: Unit) -> 'Quantity':
        """Convert to a different unit of the same dimension."""
        if not self.unit.is_compatible(target_unit):
            raise ValueError(
                f"Cannot convert {self.unit.dimension} to {target_unit.dimension}")
        # Convert to SI first
        if self.unit.offset != 0.0:
            si_val = self.value * self.unit.scale + self.unit.offset
        else:
            si_val = self.value * self.unit.scale
        # Convert from SI to target
        if target_unit.offset != 0.0:
            new_val = (si_val - target_unit.offset) / target_unit.scale
        else:
            new_val = si_val / target_unit.scale
        return Quantity(new_val, target_unit)

    def __repr__(self) -> str:
        if isinstance(self.value, np.ndarray):
            return f"Quantity({self.value}, {self.unit})"
        return f"Quantity({self.value:g}, {self.unit})"

    def __add__(self, other: 'Quantity') -> 'Quantity':
        if not isinstance(other, Quantity):
            other = Quantity(other)
        if not self.unit.is_compatible(other.unit):
            raise ValueError(f"Dimension mismatch: {self.unit.dimension} vs {other.unit.dimension}")
        # Convert other to same unit
        other_converted = other.to(self.unit)
        return Quantity(self.value + other_converted.value, self.unit)

    def __sub__(self, other: 'Quantity') -> 'Quantity':
        if not isinstance(other, Quantity):
            other = Quantity(other)
        if not self.unit.is_compatible(other.unit):
            raise ValueError(f"Dimension mismatch: {self.unit.dimension} vs {other.unit.dimension}")
        other_converted = other.to(self.unit)
        return Quantity(self.value - other_converted.value, self.unit)

    def __mul__(self, other) -> 'Quantity':
        if isinstance(other, Quantity):
            return Quantity(self.value * other.value * self.unit.scale * other.unit.scale,
                            Unit(f"{self.unit}*{other.unit}", 1.0,
                                 self.unit.dimension * other.unit.dimension))
        return Quantity(self.value * other, self.unit)

    def __rmul__(self, other) -> 'Quantity':
        return self.__mul__(other)

    def __truediv__(self, other) -> 'Quantity':
        if isinstance(other, Quantity):
            return Quantity(self.value * self.unit.scale / (other.value * other.unit.scale),
                            Unit(f"{self.unit}/{other.unit}", 1.0,
                                 self.unit.dimension / other.unit.dimension))
        return Quantity(self.value / other, self.unit)

    def __rtruediv__(self, other) -> 'Quantity':
        inv_dim = Dimension(tuple(-e for e in self.unit.dimension.exponents))
        return Quantity(other / (self.value * self.unit.scale),
                        Unit(f"1/{self.unit}", 1.0, inv_dim))

    def __pow__(self, n: int) -> 'Quantity':
        return Quantity((self.value * self.unit.scale) ** n,
                        Unit(f"({self.unit})^{n}", 1.0, self.unit.dimension ** n))

    def __neg__(self) -> 'Quantity':
        return Quantity(-self.value, self.unit)

    def __abs__(self) -> 'Quantity':
        return Quantity(abs(self.value), self.unit)

    def __float__(self) -> float:
        return float(self.value)

    def __lt__(self, other: 'Quantity') -> bool:
        other_conv = other.to(self.unit)
        return self.value < other_conv.value

    def __le__(self, other: 'Quantity') -> bool:
        other_conv = other.to(self.unit)
        return self.value <= other_conv.value

    def __gt__(self, other: 'Quantity') -> bool:
        other_conv = other.to(self.unit)
        return self.value > other_conv.value

    def __ge__(self, other: 'Quantity') -> bool:
        other_conv = other.to(self.unit)
        return self.value >= other_conv.value


# ====================== Unit Conversion Helpers ======================

def convert(value: float, from_unit: Unit, to_unit: Unit) -> float:
    """Quick conversion between compatible units."""
    q = Quantity(value, from_unit)
    return q.to(to_unit).value


def convert_temperature(value: float, from_unit: str, to_unit: str) -> float:
    """
    Convert temperature between K, C, F, R (Rankine).

    Parameters
    ----------
    value : temperature value
    from_unit : 'K', 'C', 'F', or 'R'
    to_unit : 'K', 'C', 'F', or 'R'
    """
    # First convert to Kelvin
    if from_unit == 'K':
        k = value
    elif from_unit == 'C':
        k = value + 273.15
    elif from_unit == 'F':
        k = (value - 32) * 5/9 + 273.15
    elif from_unit == 'R':
        k = value * 5/9
    else:
        raise ValueError(f"Unknown temperature unit: {from_unit}")

    # Then convert from Kelvin
    if to_unit == 'K':
        return k
    elif to_unit == 'C':
        return k - 273.15
    elif to_unit == 'F':
        return (k - 273.15) * 9/5 + 32
    elif to_unit == 'R':
        return k * 9/5
    else:
        raise ValueError(f"Unknown temperature unit: {to_unit}")


# ====================== Dimensional Analysis ======================

def buckingham_pi(variables: Dict[str, Dimension],
                  n_fundamental: int = None) -> List[Dict[str, int]]:
    """
    Buckingham Pi theorem: find dimensionless groups.

    Given a set of variables with their dimensions, finds the independent
    dimensionless combinations (Pi groups).

    Parameters
    ----------
    variables : dict mapping variable names to Dimension objects
    n_fundamental : number of fundamental dimensions (auto-detected if None)

    Returns
    -------
    pi_groups : list of dicts mapping variable names to exponents
                Each dict represents one dimensionless group.

    Example
    -------
    >>> # Drag force depends on: F, rho, v, L, mu
    >>> vars = {
    ...     'F': DIM_FORCE,
    ...     'rho': DIM_DENSITY,
    ...     'v': DIM_VELOCITY,
    ...     'L': DIM_LENGTH,
    ...     'mu': DIM_MASS / (DIM_LENGTH * DIM_TIME),
    ... }
    >>> groups = buckingham_pi(vars)
    """
    names = list(variables.keys())
    dims = [variables[n] for n in names]
    n_vars = len(names)

    # Build dimension matrix
    M = np.array([list(d.exponents) for d in dims], dtype=float).T  # 7 x n_vars

    # Remove zero rows
    nonzero_rows = np.any(np.abs(M) > 1e-15, axis=1)
    M_reduced = M[nonzero_rows, :]

    if n_fundamental is None:
        n_fundamental = int(np.linalg.matrix_rank(M_reduced))

    n_pi = n_vars - n_fundamental

    if n_pi <= 0:
        return []

    # Find null space of M_reduced
    _, S, Vt = np.linalg.svd(M_reduced)
    null_space = Vt[n_fundamental:, :]  # rows of Vt corresponding to zero singular values

    pi_groups = []
    for row in null_space:
        # Round to nearest integer for cleaner results
        row_int = np.round(row / np.min(np.abs(row[np.abs(row) > 0.1])) if np.any(np.abs(row) > 0.1) else row).astype(int)
        group = {}
        for i, name in enumerate(names):
            if row_int[i] != 0:
                group[name] = int(row_int[i])
        if group:
            pi_groups.append(group)

    return pi_groups


def check_dimensional_consistency(lhs_dim: Dimension, rhs_dim: Dimension) -> bool:
    """Check if two sides of an equation have consistent dimensions."""
    return lhs_dim == rhs_dim


# ====================== Unit Registry ======================

class UnitRegistry:
    """
    Registry for looking up units by name/symbol.

    Allows defining custom units and performing string-based conversions.
    """

    def __init__(self):
        self._units: Dict[str, Unit] = {}
        self._register_defaults()

    def _register_defaults(self):
        """Register all built-in units."""
        default_units = {
            'm': meter, 'km': kilometer, 'cm': centimeter, 'mm': millimeter,
            'um': micrometer, 'nm': nanometer,
            'kg': kilogram, 'g': gram, 'mg': milligram, 't': tonne,
            's': second, 'ms': millisecond, 'min': minute, 'hr': hour,
            'day': day, 'yr': year,
            'A': ampere, 'mA': milliampere,
            'K': kelvin, 'degC': celsius, 'degF': fahrenheit,
            'mol': mole, 'cd': candela,
            'N': newton, 'kN': kilonewton,
            'J': joule, 'kJ': kilojoule, 'MJ': megajoule,
            'W': watt, 'kW': kilowatt, 'MW': megawatt,
            'Pa': pascal, 'MPa': megapascal, 'GPa': gigapascal,
            'Hz': hertz, 'kHz': kilohertz, 'MHz': megahertz, 'GHz': gigahertz,
            'C': coulomb, 'V': volt, 'ohm': ohm, 'F': farad,
            'in': inch, 'ft': foot, 'yd': yard, 'mi': mile,
            'lbm': pound_mass, 'oz': ounce, 'lbf': pound_force,
            'psi': psi, 'atm': atmosphere, 'bar': bar, 'torr': torr,
            'cal': calorie, 'kcal': kilocalorie, 'BTU': btu, 'eV': electronvolt,
            'hp': horsepower,
            'gal': gallon, 'L': liter, 'mL': milliliter,
            'dyn': dyne, 'erg': erg,
            'ly': light_year, 'pc': parsec, 'AU': astronomical_unit,
        }
        self._units.update(default_units)

    def register(self, symbol: str, unit: Unit):
        """Register a custom unit."""
        self._units[symbol] = unit

    def get(self, symbol: str) -> Unit:
        """Look up a unit by symbol."""
        if symbol not in self._units:
            raise KeyError(f"Unknown unit: {symbol}")
        return self._units[symbol]

    def convert(self, value: float, from_sym: str, to_sym: str) -> float:
        """Convert a value between units by symbol name."""
        return convert(value, self.get(from_sym), self.get(to_sym))

    def list_units(self, dimension: Dimension = None) -> List[str]:
        """List all registered units, optionally filtered by dimension."""
        if dimension is None:
            return list(self._units.keys())
        return [name for name, u in self._units.items()
                if u.dimension == dimension]


# Global registry
registry = UnitRegistry()


# ====================== Exports ======================

__all__ = [
    'Dimension', 'Unit', 'Quantity', 'PhysicalConstants', 'UnitRegistry',
    'DIM_LENGTH', 'DIM_MASS', 'DIM_TIME', 'DIM_CURRENT', 'DIM_TEMPERATURE',
    'DIM_AMOUNT', 'DIM_LUMINOSITY', 'DIM_NONE',
    'DIM_VELOCITY', 'DIM_ACCELERATION', 'DIM_FORCE', 'DIM_ENERGY',
    'DIM_POWER', 'DIM_PRESSURE', 'DIM_CHARGE', 'DIM_VOLTAGE',
    'DIM_FREQUENCY', 'DIM_AREA', 'DIM_VOLUME', 'DIM_DENSITY',
    'meter', 'kilometer', 'centimeter', 'millimeter', 'micrometer', 'nanometer',
    'kilogram', 'gram', 'tonne',
    'second', 'millisecond', 'minute', 'hour', 'day', 'year',
    'ampere', 'kelvin', 'celsius', 'fahrenheit', 'mole', 'candela',
    'newton', 'joule', 'watt', 'pascal', 'hertz', 'coulomb', 'volt', 'ohm', 'farad',
    'inch', 'foot', 'yard', 'mile', 'pound_mass', 'pound_force', 'psi', 'atmosphere',
    'bar', 'calorie', 'electronvolt', 'horsepower', 'liter',
    'light_year', 'parsec', 'astronomical_unit',
    'constants', 'registry',
    'convert', 'convert_temperature', 'buckingham_pi',
    'check_dimensional_consistency',
]
