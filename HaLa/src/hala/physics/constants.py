"""
HaLa Physics - Physical Constants

Fundamental physical constants in SI units.
"""

import numpy as np

# Speed of light in vacuum (m/s)
c = 299792458.0

# Planck constant (J*s)
h = 6.62607015e-34

# Reduced Planck constant (J*s)
hbar = h / (2 * np.pi)

# Boltzmann constant (J/K)
k_B = 1.380649e-23

# Elementary charge (C)
e = 1.602176634e-19

# Gravitational constant (m^3 kg^-1 s^-2)
G = 6.67430e-11

# Vacuum permittivity (F/m)
epsilon_0 = 8.8541878128e-12

# Vacuum permeability (H/m)
mu_0 = 1.25663706212e-6

# Electron mass (kg)
m_e = 9.1093837015e-31

# Proton mass (kg)
m_p = 1.67262192369e-27

# Neutron mass (kg)
m_n = 1.67492749804e-27

# Avogadro constant (1/mol)
N_A = 6.02214076e23

# Gas constant (J/(mol*K))
R = 8.314462618

# Stefan-Boltzmann constant (W/(m^2*K^4))
sigma = 5.670374419e-8

# Coulomb constant (N*m^2/C^2)
k_e = 1.0 / (4 * np.pi * epsilon_0)

# Fine-structure constant (dimensionless)
alpha = e ** 2 / (4 * np.pi * epsilon_0 * hbar * c)

# Bohr radius (m)
a_0 = hbar / (m_e * c * alpha)

# Rydberg constant (1/m)
R_inf = m_e * e ** 4 / (8 * epsilon_0 ** 2 * h ** 3 * c)

# Standard acceleration of gravity (m/s^2)
g = 9.80665

# Atomic mass unit (kg)
u = 1.66053906660e-27

# Electron volt (J)
eV = e

# Planck length (m)
l_P = np.sqrt(hbar * G / c ** 3)

# Planck time (s)
t_P = np.sqrt(hbar * G / c ** 5)

# Planck mass (kg)
m_P = np.sqrt(hbar * c / G)

# Planck temperature (K)
T_P = m_P * c ** 2 / k_B
