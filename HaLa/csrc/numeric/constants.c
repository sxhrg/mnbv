#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_constants.h"

#include <string.h>

typedef struct {
    const char* key;
    int         index;
} hala_const_alias_t;

#define HALA_DD(hi_v, lo_v) { (double)(hi_v), (double)(lo_v) }
#define HALA_CONST_ROW(name_v, symbol_v, hi_v, lo_v, unit_v, source_v, precision_v) \
    { (name_v), (symbol_v), (double)(hi_v), HALA_DD((hi_v), (lo_v)), (unit_v), (source_v), (precision_v) }

enum {
    HALA_CONST_IDX_PI = 0,
    HALA_CONST_IDX_PI_2,
    HALA_CONST_IDX_TAU,
    HALA_CONST_IDX_E,
    HALA_CONST_IDX_SQRT2,
    HALA_CONST_IDX_SQRT3,
    HALA_CONST_IDX_LN2,
    HALA_CONST_IDX_LN10,
    HALA_CONST_IDX_LOG2E,
    HALA_CONST_IDX_LOG10E,
    HALA_CONST_IDX_EULER_GAMMA,
    HALA_CONST_IDX_GOLDEN_RATIO,
    HALA_CONST_IDX_CATALAN,
    HALA_CONST_IDX_APERY,
    HALA_CONST_IDX_INV_SQRT2,
    HALA_CONST_IDX_SPEED_OF_LIGHT,
    HALA_CONST_IDX_PLANCK,
    HALA_CONST_IDX_HBAR,
    HALA_CONST_IDX_BOLTZMANN,
    HALA_CONST_IDX_AVOGADRO,
    HALA_CONST_IDX_ELEM_CHARGE,
    HALA_CONST_IDX_EPSILON_0,
    HALA_CONST_IDX_MU_0,
    HALA_CONST_IDX_GRAV_CONST,
    HALA_CONST_IDX_STD_GRAVITY,
    HALA_CONST_IDX_ELECTRON_MASS,
    HALA_CONST_IDX_PROTON_MASS,
    HALA_CONST_IDX_NEUTRON_MASS,
    HALA_CONST_IDX_FINE_STRUCTURE,
    HALA_CONST_IDX_RYDBERG,
    HALA_CONST_IDX_GAS_CONSTANT,
    HALA_CONST_IDX_STEFAN_BOLTZMANN,
    HALA_CONST_IDX_BOHR_RADIUS,
    HALA_CONST_IDX_BOHR_MAGNETON,
    HALA_CONST_IDX_ATOMIC_MASS,
    HALA_CONST_IDX_WIEN_DISPLACEMENT,
    HALA_CONST_IDX_COUNT
};

static const char s_source_archive[] =
    "DLMF 1.0.29; SI 2019 exact definitions; CODATA 2018 recommended values";
static const char s_version_signature[] =
    "hala.constants.registry.v1.dd31.entries36";
static const char s_precision_release_note[] =
    "value_f64 stores the nearest IEEE-754 double; value_dd stores a hi+lo split "
    "for ~31-digit math references and exact decimal recovery when source digits permit.";

static const hala_const_entry_t s_registry[HALA_CONST_IDX_COUNT] = {
    HALA_CONST_ROW("pi", "pi", 3.1415926535897931, 1.2246467991473532e-16, "",
                   "DLMF / exact identity", "~31 digits (DD)"),
    HALA_CONST_ROW("pi_2", "pi/2", 1.5707963267948966, 6.123233995736766e-17, "",
                   "DLMF / exact identity", "~31 digits (DD)"),
    HALA_CONST_ROW("tau", "tau", 6.2831853071795862, 2.4492935982947064e-16, "",
                   "DLMF / exact identity", "~31 digits (DD)"),
    HALA_CONST_ROW("e", "e", 2.7182818284590451, 1.4456468917292502e-16, "",
                   "DLMF", "~31 digits (DD)"),
    HALA_CONST_ROW("sqrt2", "sqrt(2)", 1.4142135623730951, -9.6672933134529135e-17, "",
                   "Algebraic exact", "~31 digits (DD)"),
    HALA_CONST_ROW("sqrt3", "sqrt(3)", 1.7320508075688772, 1.0035084221806903e-16, "",
                   "Algebraic exact", "~31 digits (DD)"),
    HALA_CONST_ROW("ln2", "ln(2)", 0.69314718055994529, 2.3190468138462996e-17, "",
                   "DLMF", "~31 digits (DD)"),
    HALA_CONST_ROW("ln10", "ln(10)", 2.3025850929940459, -2.1707562233822494e-16, "",
                   "DLMF", "~31 digits (DD)"),
    HALA_CONST_ROW("log2e", "log2(e)", 1.4426950408889634, 2.0355273740931033e-17, "",
                   "DLMF", "~31 digits (DD)"),
    HALA_CONST_ROW("log10e", "log10(e)", 0.43429448190325182, 1.0983196502167651e-17, "",
                   "DLMF", "~31 digits (DD)"),
    HALA_CONST_ROW("euler_gamma", "gamma", 0.57721566490153287, -4.9429151524306449e-18, "",
                   "DLMF", "~31 digits (DD)"),
    HALA_CONST_ROW("golden_ratio", "phi", 1.6180339887498949, -5.4321152036825061e-17, "",
                   "Algebraic exact", "~31 digits (DD)"),
    HALA_CONST_ROW("catalan", "G_catalan", 0.91596559417721901, 3.7475584215149838e-18, "",
                   "DLMF", "~31 digits (DD)"),
    HALA_CONST_ROW("apery", "zeta(3)", 1.2020569031595942, 4.8758910103795318e-17, "",
                   "DLMF", "~31 digits (DD)"),
    HALA_CONST_ROW("inv_sqrt2", "1/sqrt(2)", 0.70710678118654757, -4.8336466567264567e-17, "",
                   "Algebraic exact", "~31 digits (DD)"),
    HALA_CONST_ROW("speed_of_light", "c", 299792458.0, 0.0, "m/s",
                   "SI 2019", "exact decimal"),
    HALA_CONST_ROW("planck", "h", 6.6260701499999998e-34, 1.7027509332425372e-50, "J*s",
                   "SI 2019", "exact decimal"),
    HALA_CONST_ROW("hbar", "hbar", 1.054571817e-34, 5.6111208367235069e-52, "J*s",
                   "SI 2019 derived", "~31 digits (DD)"),
    HALA_CONST_ROW("boltzmann", "k_B", 1.3806490000000001e-23, -9.2152160558203792e-40, "J/K",
                   "SI 2019", "exact decimal"),
    HALA_CONST_ROW("avogadro", "N_A", 6.0221407599999999e+23, 12976128.0, "1/mol",
                   "SI 2019", "exact decimal"),
    HALA_CONST_ROW("elem_charge", "e_charge", 1.6021766339999999e-19, 1.0624376995477963e-35, "C",
                   "SI 2019", "exact decimal"),
    HALA_CONST_ROW("epsilon_0", "epsilon_0", 8.8541878128000006e-12, -6.0485535388184671e-28, "F/m",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("mu_0", "mu_0", 1.2566370621199999e-06, 5.6807463376662421e-23, "H/m",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("grav_const", "G_grav", 6.6742999999999994e-11, 6.2099875633073569e-27, "m^3/(kg*s^2)",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("std_gravity", "g_0", 9.8066499999999994, 5.7696070143720131e-16, "m/s^2",
                   "Standard reference", "exact decimal"),
    HALA_CONST_ROW("electron_mass", "m_e", 9.1093837015000008e-31, -7.9003439765985485e-47, "kg",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("proton_mass", "m_p", 1.6726219236900001e-27, -9.6841162774428414e-44, "kg",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("neutron_mass", "m_n", 1.67492749804e-27, -1.3328050338420201e-44, "kg",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("fine_structure", "alpha", 0.0072973525693000004, -3.7584038707905165e-19, "",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("rydberg", "R_inf", 10973731.568159999, 6.7412853240966801e-10, "1/m",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("gas_constant", "R", 8.3144626180000003, -3.0461887945421042e-16, "J/(mol*K)",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("stefan_boltzmann", "sigma_sb", 5.6703744189999999e-08, 9.1341404443584526e-25, "W/(m^2*K^4)",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("bohr_radius", "a_0", 5.2917721090299998e-11, 1.8688182983312008e-27, "m",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("bohr_magneton", "mu_B", 9.2740100783000004e-24, -4.4241654050422078e-40, "J/T",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("atomic_mass", "u", 1.6605390666e-27, 2.8831416869127238e-44, "kg",
                   "CODATA 2018", "published digits"),
    HALA_CONST_ROW("wien_displacement", "b", 0.002897771955, -2.7730111540336112e-20, "m*K",
                   "CODATA 2018", "published digits")
};

static const hala_const_alias_t s_aliases[] = {
    { "phi", HALA_CONST_IDX_GOLDEN_RATIO },
    { "gamma", HALA_CONST_IDX_EULER_GAMMA },
    { "1_sqrt2", HALA_CONST_IDX_INV_SQRT2 },
    { "1/sqrt2", HALA_CONST_IDX_INV_SQRT2 },
    { "zeta3", HALA_CONST_IDX_APERY },
    { "c", HALA_CONST_IDX_SPEED_OF_LIGHT },
    { "h", HALA_CONST_IDX_PLANCK },
    { "k_B", HALA_CONST_IDX_BOLTZMANN },
    { "N_A", HALA_CONST_IDX_AVOGADRO },
    { "e_charge", HALA_CONST_IDX_ELEM_CHARGE },
    { "epsilon0", HALA_CONST_IDX_EPSILON_0 },
    { "eps0", HALA_CONST_IDX_EPSILON_0 },
    { "mu0", HALA_CONST_IDX_MU_0 },
    { "g_0", HALA_CONST_IDX_STD_GRAVITY },
    { "R_inf", HALA_CONST_IDX_RYDBERG },
    { "R", HALA_CONST_IDX_GAS_CONSTANT },
    { "sigma", HALA_CONST_IDX_STEFAN_BOLTZMANN },
    { "a_0", HALA_CONST_IDX_BOHR_RADIUS },
    { "mu_B", HALA_CONST_IDX_BOHR_MAGNETON },
    { "u", HALA_CONST_IDX_ATOMIC_MASS },
    { "b", HALA_CONST_IDX_WIEN_DISPLACEMENT }
};

static const hala_const_entry_t* s_const_entry_at(int index) {
    if (index < 0 || index >= HALA_CONST_IDX_COUNT) {
        return (const hala_const_entry_t*)0;
    }
    return &s_registry[index];
}

HALA_EXPORT hala_dd_t hala_const_pi_dd(void) {
    return s_registry[HALA_CONST_IDX_PI].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_e_dd(void) {
    return s_registry[HALA_CONST_IDX_E].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_sqrt2_dd(void) {
    return s_registry[HALA_CONST_IDX_SQRT2].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_ln2_dd(void) {
    return s_registry[HALA_CONST_IDX_LN2].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_ln10_dd(void) {
    return s_registry[HALA_CONST_IDX_LN10].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_euler_gamma_dd(void) {
    return s_registry[HALA_CONST_IDX_EULER_GAMMA].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_golden_ratio_dd(void) {
    return s_registry[HALA_CONST_IDX_GOLDEN_RATIO].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_catalan_dd(void) {
    return s_registry[HALA_CONST_IDX_CATALAN].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_c_dd(void) {
    return s_registry[HALA_CONST_IDX_SPEED_OF_LIGHT].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_h_planck_dd(void) {
    return s_registry[HALA_CONST_IDX_PLANCK].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_k_b_dd(void) {
    return s_registry[HALA_CONST_IDX_BOLTZMANN].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_n_a_dd(void) {
    return s_registry[HALA_CONST_IDX_AVOGADRO].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_e_charge_dd(void) {
    return s_registry[HALA_CONST_IDX_ELEM_CHARGE].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_epsilon_0_dd(void) {
    return s_registry[HALA_CONST_IDX_EPSILON_0].value_dd;
}

HALA_EXPORT hala_dd_t hala_const_mu_0_dd(void) {
    return s_registry[HALA_CONST_IDX_MU_0].value_dd;
}

HALA_EXPORT const hala_const_entry_t* hala_const_lookup(const char* name) {
    int i;

    if (name == (const char*)0 || *name == '\0') {
        return (const hala_const_entry_t*)0;
    }

    for (i = 0; i < HALA_CONST_IDX_COUNT; ++i) {
        if (strcmp(name, s_registry[i].name) == 0) {
            return &s_registry[i];
        }
    }

    for (i = 0; i < (int)(sizeof(s_aliases) / sizeof(s_aliases[0])); ++i) {
        if (strcmp(name, s_aliases[i].key) == 0) {
            return s_const_entry_at(s_aliases[i].index);
        }
    }

    return (const hala_const_entry_t*)0;
}

HALA_EXPORT int hala_const_count(void) {
    return HALA_CONST_IDX_COUNT;
}

HALA_EXPORT const hala_const_entry_t* hala_const_get(int index) {
    return s_const_entry_at(index);
}

HALA_EXPORT const char* hala_const_source_archive(void) {
    return s_source_archive;
}

HALA_EXPORT const char* hala_const_version_signature(void) {
    return s_version_signature;
}

HALA_EXPORT const char* hala_const_precision_release_note(void) {
    return s_precision_release_note;
}
