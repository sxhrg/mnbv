/**
 * tutorial.c - Tutorial examples and expert templates
 * Topic 25. Pure C11.
 */
#define HALA_BUILDING
#include "../include/hala_tutorial.h"
#include <string.h>
#include <stdint.h>

static const hala_tutorial_entry_t s_tutorials[] = {
    /* Difficulty 1: Beginner */
    {"sqrt2_newton",     "rootfinding",    "Newton method for sqrt(2)",              1, 1.41421356237309504},
    {"pi_leibniz",       "series",         "Leibniz series for pi/4",               1, 0.78539816339744830},
    {"e_taylor",         "series",         "Taylor series for e",                   1, 2.71828182845904523},
    {"integral_sin",     "quadrature",     "Integral of sin(x) from 0 to pi",      1, 2.0},
    {"ode_decay",        "ode",            "Exponential decay dy/dt=-y",            1, 0.36787944117144232},
    {"linear_interp",    "interpolation",  "Linear interpolation of sin(x)",        1, 0.70710678118654752},
    {"trapezoid_rule",   "quadrature",     "Trapezoid rule for x^2 on [0,1]",      1, 0.33333333333333333},
    {"forward_diff",     "differentiation","Forward difference of sin at x=1",      1, 0.54030230586813972},
    /* Difficulty 2: Intermediate */
    {"runge_phenomenon", "interpolation",  "Runge phenomenon demonstration",        2, 0.03846153846153846},
    {"cancellation",     "error_analysis", "Catastrophic cancellation demo",        2, 1e-15},
    {"gauss_quad",       "quadrature",     "Gauss-Legendre exact for polynomials",  2, 0.66666666666666666},
    {"brent_root",       "rootfinding",    "Brent method for cos(x)=0",            2, 1.57079632679489662},
    {"cubic_spline",     "interpolation",  "Natural cubic spline interpolation",    2, 0.0},
    {"romberg_int",      "quadrature",     "Romberg integration of exp(x)",         2, 1.71828182845904524},
    {"dd_arithmetic",    "multiprecision", "DoubleDouble pi computation",           2, 3.14159265358979324},
    {"interval_sqrt",    "interval",       "Interval sqrt([4,9]) = [2,3]",         2, 2.5},
    {"monte_carlo_pi",   "random",         "Monte Carlo estimation of pi",          2, 3.14159265358979324},
    {"chebyshev_approx", "approximation",  "Chebyshev approximation of sin(x)",    2, 0.0},
    /* Difficulty 3: Advanced */
    {"condition_number", "error_analysis", "Hilbert matrix condition number",       3, 4.766e+5},
    {"stiff_ode",        "ode",            "Stiff ODE: dy/dt=-1000y",              3, 0.0},
    {"bessel_j0",        "special_func",   "Bessel J0 zeros",                      3, 2.40482555769577277},
    {"elliptic_agm",     "special_func",   "Complete elliptic K via AGM",           3, 1.85407467730137192},
    {"dopri5_orbit",     "ode",            "Kepler orbit with DOPRI5",              3, 0.0},
    {"poly_roots",       "rootfinding",    "Wilkinson polynomial roots",            3, 1.0},
    {"tanh_sinh_sing",   "quadrature",     "Tanh-sinh for endpoint singularity",    3, 3.14159265358979324},
    {"levin_divergent",  "series",         "Levin u-transform for divergent series",3, 0.59634736232319407},
};

HALA_EXPORT int32_t hala_tutorial_count(void) {
    return (int32_t)(sizeof(s_tutorials) / sizeof(s_tutorials[0]));
}

static const hala_tutorial_entry_t* s_tutorial_at(int32_t index) {
    if (index < 0 || index >= hala_tutorial_count()) return (const hala_tutorial_entry_t*)0;
    return &s_tutorials[index];
}

HALA_EXPORT int32_t hala_tutorial_find(const char* name) {
    if (!name) return -1;
    for (int32_t i = 0; i < hala_tutorial_count(); i++) {
        if (strcmp(s_tutorials[i].name, name) == 0) return i;
    }
    return -1;
}

HALA_EXPORT const hala_tutorial_entry_t* hala_tutorial_entry(int32_t index) {
    return s_tutorial_at(index);
}

HALA_EXPORT const char* hala_tutorial_name(int32_t index) {
    const hala_tutorial_entry_t* entry = s_tutorial_at(index);
    return entry ? entry->name : (const char*)0;
}

HALA_EXPORT const char* hala_tutorial_category(int32_t index) {
    const hala_tutorial_entry_t* entry = s_tutorial_at(index);
    return entry ? entry->category : (const char*)0;
}

HALA_EXPORT const char* hala_tutorial_description(int32_t index) {
    const hala_tutorial_entry_t* entry = s_tutorial_at(index);
    return entry ? entry->description : (const char*)0;
}

HALA_EXPORT double hala_tutorial_reference(int32_t index) {
    const hala_tutorial_entry_t* entry = s_tutorial_at(index);
    return entry ? entry->reference_value : 0.0;
}

HALA_EXPORT int32_t hala_tutorial_difficulty(int32_t index) {
    const hala_tutorial_entry_t* entry = s_tutorial_at(index);
    return entry ? entry->difficulty : 0;
}
