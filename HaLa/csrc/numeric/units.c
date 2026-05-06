#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_units.h"

#include <math.h>
#include <string.h>

enum {
    HALA_DIM_LENGTH = 0,
    HALA_DIM_MASS = 1,
    HALA_DIM_TIME = 2,
    HALA_DIM_CURRENT = 3,
    HALA_DIM_TEMPERATURE = 4,
    HALA_DIM_AMOUNT = 5,
    HALA_DIM_LUMINOSITY = 6,
    HALA_DIM_COUNT = 7
};

#define HALA_DIMENSION(L, M, T, I, K, N, J) \
    {{(int8_t)(L), (int8_t)(M), (int8_t)(T), (int8_t)(I), (int8_t)(K), (int8_t)(N), (int8_t)(J)}}

typedef struct {
    const char* key;
    const hala_unit_t* unit;
} hala_unit_alias_t;

static int s_find_first_dimension_mismatch(hala_dimension_t a, hala_dimension_t b) {
    int i;
    for (i = 0; i < HALA_DIM_COUNT; ++i) {
        if (a.exp[i] != b.exp[i]) {
            return i;
        }
    }
    return -1;
}

static const char* s_dimension_axis_name(int axis) {
    switch (axis) {
        case HALA_DIM_LENGTH:
            return "length";
        case HALA_DIM_MASS:
            return "mass";
        case HALA_DIM_TIME:
            return "time";
        case HALA_DIM_CURRENT:
            return "current";
        case HALA_DIM_TEMPERATURE:
            return "temperature";
        case HALA_DIM_AMOUNT:
            return "amount";
        case HALA_DIM_LUMINOSITY:
            return "luminosity";
        default:
            return NULL;
    }
}

static int s_unit_exact_match(const hala_unit_t* a, const hala_unit_t* b) {
    if (a == NULL || b == NULL) {
        return 0;
    }
    return a->scale == b->scale &&
           a->offset == b->offset &&
           hala_dimension_eq(a->dim, b->dim);
}

static int8_t s_clamp_exp(int value) {
    if (value > 127) {
        return INT8_C(127);
    }
    if (value < -128) {
        return (int8_t)-128;
    }
    return (int8_t)value;
}

static const hala_unit_t s_unit_meter = {
    1.0, 0.0, HALA_DIMENSION(1, 0, 0, 0, 0, 0, 0), "m"
};
static const hala_unit_t s_unit_kilogram = {
    1.0, 0.0, HALA_DIMENSION(0, 1, 0, 0, 0, 0, 0), "kg"
};
static const hala_unit_t s_unit_second = {
    1.0, 0.0, HALA_DIMENSION(0, 0, 1, 0, 0, 0, 0), "s"
};
static const hala_unit_t s_unit_ampere = {
    1.0, 0.0, HALA_DIMENSION(0, 0, 0, 1, 0, 0, 0), "A"
};
static const hala_unit_t s_unit_kelvin = {
    1.0, 0.0, HALA_DIMENSION(0, 0, 0, 0, 1, 0, 0), "K"
};
static const hala_unit_t s_unit_mole = {
    1.0, 0.0, HALA_DIMENSION(0, 0, 0, 0, 0, 1, 0), "mol"
};
static const hala_unit_t s_unit_candela = {
    1.0, 0.0, HALA_DIMENSION(0, 0, 0, 0, 0, 0, 1), "cd"
};

static const hala_unit_t s_unit_newton = {
    1.0, 0.0, HALA_DIMENSION(1, 1, -2, 0, 0, 0, 0), "N"
};
static const hala_unit_t s_unit_joule = {
    1.0, 0.0, HALA_DIMENSION(2, 1, -2, 0, 0, 0, 0), "J"
};
static const hala_unit_t s_unit_watt = {
    1.0, 0.0, HALA_DIMENSION(2, 1, -3, 0, 0, 0, 0), "W"
};
static const hala_unit_t s_unit_pascal = {
    1.0, 0.0, HALA_DIMENSION(-1, 1, -2, 0, 0, 0, 0), "Pa"
};
static const hala_unit_t s_unit_hertz = {
    1.0, 0.0, HALA_DIMENSION(0, 0, -1, 0, 0, 0, 0), "Hz"
};
static const hala_unit_t s_unit_volt = {
    1.0, 0.0, HALA_DIMENSION(2, 1, -3, -1, 0, 0, 0), "V"
};
static const hala_unit_t s_unit_ohm = {
    1.0, 0.0, HALA_DIMENSION(2, 1, -3, -2, 0, 0, 0), "Ohm"
};
static const hala_unit_t s_unit_celsius = {
    1.0, 273.15, HALA_DIMENSION(0, 0, 0, 0, 1, 0, 0), "degC"
};
static const hala_unit_t s_unit_kilometer = {
    1000.0, 0.0, HALA_DIMENSION(1, 0, 0, 0, 0, 0, 0), "km"
};
static const hala_unit_t s_unit_gram = {
    0.001, 0.0, HALA_DIMENSION(0, 1, 0, 0, 0, 0, 0), "g"
};
static const hala_unit_t s_unit_minute = {
    60.0, 0.0, HALA_DIMENSION(0, 0, 1, 0, 0, 0, 0), "min"
};
static const hala_unit_t s_unit_hour = {
    3600.0, 0.0, HALA_DIMENSION(0, 0, 1, 0, 0, 0, 0), "h"
};
static const hala_unit_t s_unit_electronvolt = {
    1.602176634e-19, 0.0, HALA_DIMENSION(2, 1, -2, 0, 0, 0, 0), "eV"
};

static const hala_unit_t s_unit_centimeter = {
    0.01, 0.0, HALA_DIMENSION(1, 0, 0, 0, 0, 0, 0), "cm"
};
static const hala_unit_t s_unit_millimeter = {
    0.001, 0.0, HALA_DIMENSION(1, 0, 0, 0, 0, 0, 0), "mm"
};
static const hala_unit_t s_unit_millisecond = {
    0.001, 0.0, HALA_DIMENSION(0, 0, 1, 0, 0, 0, 0), "ms"
};
static const hala_unit_t s_unit_microsecond = {
    1e-6, 0.0, HALA_DIMENSION(0, 0, 1, 0, 0, 0, 0), "us"
};
static const hala_unit_t s_unit_kilohertz = {
    1000.0, 0.0, HALA_DIMENSION(0, 0, -1, 0, 0, 0, 0), "kHz"
};
static const hala_unit_t s_unit_megahertz = {
    1000000.0, 0.0, HALA_DIMENSION(0, 0, -1, 0, 0, 0, 0), "MHz"
};
static const hala_unit_t s_unit_kilowatt = {
    1000.0, 0.0, HALA_DIMENSION(2, 1, -3, 0, 0, 0, 0), "kW"
};
static const hala_unit_t s_unit_megawatt = {
    1000000.0, 0.0, HALA_DIMENSION(2, 1, -3, 0, 0, 0, 0), "MW"
};

static const hala_unit_alias_t s_unit_aliases[] = {
    {"m", &s_unit_meter},
    {"meter", &s_unit_meter},
    {"metre", &s_unit_meter},
    {"kg", &s_unit_kilogram},
    {"kilogram", &s_unit_kilogram},
    {"s", &s_unit_second},
    {"sec", &s_unit_second},
    {"second", &s_unit_second},
    {"A", &s_unit_ampere},
    {"ampere", &s_unit_ampere},
    {"K", &s_unit_kelvin},
    {"kelvin", &s_unit_kelvin},
    {"mol", &s_unit_mole},
    {"mole", &s_unit_mole},
    {"cd", &s_unit_candela},
    {"candela", &s_unit_candela},
    {"N", &s_unit_newton},
    {"newton", &s_unit_newton},
    {"J", &s_unit_joule},
    {"joule", &s_unit_joule},
    {"W", &s_unit_watt},
    {"watt", &s_unit_watt},
    {"Pa", &s_unit_pascal},
    {"pascal", &s_unit_pascal},
    {"Hz", &s_unit_hertz},
    {"hertz", &s_unit_hertz},
    {"V", &s_unit_volt},
    {"volt", &s_unit_volt},
    {"Ohm", &s_unit_ohm},
    {"ohm", &s_unit_ohm},
    {"degC", &s_unit_celsius},
    {"Celsius", &s_unit_celsius},
    {"celsius", &s_unit_celsius},
    {"km", &s_unit_kilometer},
    {"kilometer", &s_unit_kilometer},
    {"kilometre", &s_unit_kilometer},
    {"g", &s_unit_gram},
    {"gram", &s_unit_gram},
    {"min", &s_unit_minute},
    {"minute", &s_unit_minute},
    {"h", &s_unit_hour},
    {"hr", &s_unit_hour},
    {"hour", &s_unit_hour},
    {"eV", &s_unit_electronvolt},
    {"electronvolt", &s_unit_electronvolt},
    {"cm", &s_unit_centimeter},
    {"centimeter", &s_unit_centimeter},
    {"centimetre", &s_unit_centimeter},
    {"mm", &s_unit_millimeter},
    {"millimeter", &s_unit_millimeter},
    {"millimetre", &s_unit_millimeter},
    {"ms", &s_unit_millisecond},
    {"millisecond", &s_unit_millisecond},
    {"us", &s_unit_microsecond},
    {"microsecond", &s_unit_microsecond},
    {"kHz", &s_unit_kilohertz},
    {"MHz", &s_unit_megahertz},
    {"kW", &s_unit_kilowatt},
    {"MW", &s_unit_megawatt}
};

HALA_EXPORT int hala_dimension_eq(hala_dimension_t a, hala_dimension_t b) {
    int i;
    for (i = 0; i < HALA_DIM_COUNT; ++i) {
        if (a.exp[i] != b.exp[i]) {
            return 0;
        }
    }
    return 1;
}

HALA_EXPORT hala_dimension_t hala_dimension_mul(hala_dimension_t a, hala_dimension_t b) {
    hala_dimension_t out;
    int i;

    for (i = 0; i < HALA_DIM_COUNT; ++i) {
        out.exp[i] = s_clamp_exp((int)a.exp[i] + (int)b.exp[i]);
    }
    return out;
}

HALA_EXPORT hala_dimension_t hala_dimension_div(hala_dimension_t a, hala_dimension_t b) {
    hala_dimension_t out;
    int i;

    for (i = 0; i < HALA_DIM_COUNT; ++i) {
        out.exp[i] = s_clamp_exp((int)a.exp[i] - (int)b.exp[i]);
    }
    return out;
}

HALA_EXPORT hala_dimension_t hala_dimension_pow(hala_dimension_t d, int n) {
    hala_dimension_t out;
    int i;

    for (i = 0; i < HALA_DIM_COUNT; ++i) {
        out.exp[i] = s_clamp_exp((int)d.exp[i] * n);
    }
    return out;
}

HALA_EXPORT hala_dimension_t hala_dimension_none(void) {
    hala_dimension_t out;
    memset(&out, 0, sizeof(out));
    return out;
}

HALA_EXPORT double hala_unit_convert(double value,
                                     const hala_unit_t* from_unit,
                                     const hala_unit_t* to_unit,
                                     int* ok) {
    double si_value;

    if (ok != NULL) {
        *ok = 0;
    }
    if (from_unit == NULL || to_unit == NULL) {
        return NAN;
    }
    if (!hala_dimension_eq(from_unit->dim, to_unit->dim)) {
        return NAN;
    }

    si_value = (value + from_unit->offset) * from_unit->scale;
    if (ok != NULL) {
        *ok = 1;
    }
    return si_value / to_unit->scale - to_unit->offset;
}

HALA_EXPORT int hala_unit_compatible(const hala_unit_t* a, const hala_unit_t* b) {
    if (a == NULL || b == NULL) {
        return 0;
    }
    return hala_dimension_eq(a->dim, b->dim);
}

HALA_EXPORT hala_status_t hala_unit_constraint_card_from_unit(
    hala_unit_constraint_card_t* card,
    const hala_unit_t* canonical_unit,
    int32_t require_exact_unit,
    int32_t allow_auto_convert,
    const char* context) {
    if (card == NULL || canonical_unit == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    card->expected_dim = canonical_unit->dim;
    card->canonical_unit = canonical_unit;
    card->require_exact_unit = require_exact_unit ? 1 : 0;
    card->allow_auto_convert = require_exact_unit ? 0 : (allow_auto_convert ? 1 : 0);
    card->context = context;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_unit_constraint_card_from_dimension(
    hala_unit_constraint_card_t* card,
    hala_dimension_t expected_dim,
    const char* context) {
    if (card == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    card->expected_dim = expected_dim;
    card->canonical_unit = NULL;
    card->require_exact_unit = 0;
    card->allow_auto_convert = 0;
    card->context = context;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_unit_convert_record(
    double value,
    const hala_unit_t* from_unit,
    const hala_unit_t* to_unit,
    const char* context,
    hala_unit_auto_conversion_record_t* out) {
    int ok = 0;

    if (out == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(out, 0, sizeof(*out));
    out->input_value = value;
    out->output_value = NAN;
    out->si_value = NAN;
    out->scale_ratio = NAN;
    out->source_offset = from_unit != NULL ? from_unit->offset : NAN;
    out->target_offset = to_unit != NULL ? to_unit->offset : NAN;
    out->source_unit = from_unit;
    out->target_unit = to_unit;
    out->context = context;

    if (from_unit == NULL || to_unit == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    out->compatible = hala_dimension_eq(from_unit->dim, to_unit->dim) ? 1 : 0;
    if (!out->compatible) {
        return HALA_ERR_INVALID_ARG;
    }

    out->si_value = (value + from_unit->offset) * from_unit->scale;
    out->output_value = hala_unit_convert(value, from_unit, to_unit, &ok);
    if (!ok) {
        return HALA_ERR_INVALID_ARG;
    }

    out->scale_ratio = from_unit->scale / to_unit->scale;
    out->exact_match = s_unit_exact_match(from_unit, to_unit);
    out->used_auto_conversion = out->exact_match ? 0 : 1;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_unit_violation_evidence_build(
    const hala_unit_constraint_card_t* card,
    const hala_unit_t* observed_unit,
    hala_unit_violation_evidence_t* out) {
    int mismatch_axis = -1;
    int exact_match = 0;
    int compatible = 0;

    if (card == NULL || out == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(out, 0, sizeof(*out));
    out->context = card->context;
    out->expected_symbol = card->canonical_unit != NULL ? card->canonical_unit->symbol : NULL;
    out->expected_dim = card->expected_dim;
    out->observed_dim = hala_dimension_none();
    out->first_mismatch_axis = -1;

    if (observed_unit == NULL) {
        out->reason = "missing_unit";
        return HALA_OK;
    }

    out->observed_symbol = observed_unit->symbol;
    out->observed_dim = observed_unit->dim;
    compatible = hala_dimension_eq(card->expected_dim, observed_unit->dim) ? 1 : 0;
    exact_match = card->canonical_unit != NULL && s_unit_exact_match(card->canonical_unit, observed_unit);

    out->compatible = compatible;
    out->exact_match = exact_match;
    out->auto_convert_available = compatible &&
                                  !exact_match &&
                                  card->canonical_unit != NULL &&
                                  card->allow_auto_convert;

    if (!compatible) {
        mismatch_axis = s_find_first_dimension_mismatch(card->expected_dim, observed_unit->dim);
        out->reason = "dimension_mismatch";
        out->first_mismatch_axis = mismatch_axis;
        out->axis_name = s_dimension_axis_name(mismatch_axis);
        if (mismatch_axis >= 0) {
            out->expected_exponent = card->expected_dim.exp[mismatch_axis];
            out->observed_exponent = observed_unit->dim.exp[mismatch_axis];
        }
        return HALA_OK;
    }

    if (card->require_exact_unit &&
        card->canonical_unit != NULL &&
        !exact_match) {
        out->reason = "exact_unit_required";
        return HALA_OK;
    }

    out->reason = "ok";
    return HALA_OK;
}

HALA_EXPORT int32_t hala_unit_constraint_card_accepts(
    const hala_unit_constraint_card_t* card,
    const hala_unit_t* observed_unit,
    hala_unit_violation_evidence_t* evidence) {
    if (card == NULL) {
        if (evidence != NULL) {
            memset(evidence, 0, sizeof(*evidence));
            evidence->reason = "missing_card";
            evidence->first_mismatch_axis = -1;
        }
        return 0;
    }

    if (evidence != NULL) {
        (void)hala_unit_violation_evidence_build(card, observed_unit, evidence);
    }

    if (observed_unit == NULL) {
        return 0;
    }
    if (!hala_dimension_eq(card->expected_dim, observed_unit->dim)) {
        return 0;
    }
    if (card->require_exact_unit &&
        card->canonical_unit != NULL &&
        !s_unit_exact_match(card->canonical_unit, observed_unit)) {
        return 0;
    }
    return 1;
}

HALA_EXPORT const hala_unit_t* hala_unit_meter(void) {
    return &s_unit_meter;
}

HALA_EXPORT const hala_unit_t* hala_unit_kilogram(void) {
    return &s_unit_kilogram;
}

HALA_EXPORT const hala_unit_t* hala_unit_second(void) {
    return &s_unit_second;
}

HALA_EXPORT const hala_unit_t* hala_unit_ampere(void) {
    return &s_unit_ampere;
}

HALA_EXPORT const hala_unit_t* hala_unit_kelvin(void) {
    return &s_unit_kelvin;
}

HALA_EXPORT const hala_unit_t* hala_unit_mole(void) {
    return &s_unit_mole;
}

HALA_EXPORT const hala_unit_t* hala_unit_candela(void) {
    return &s_unit_candela;
}

HALA_EXPORT const hala_unit_t* hala_unit_newton(void) {
    return &s_unit_newton;
}

HALA_EXPORT const hala_unit_t* hala_unit_joule(void) {
    return &s_unit_joule;
}

HALA_EXPORT const hala_unit_t* hala_unit_watt(void) {
    return &s_unit_watt;
}

HALA_EXPORT const hala_unit_t* hala_unit_pascal(void) {
    return &s_unit_pascal;
}

HALA_EXPORT const hala_unit_t* hala_unit_hertz(void) {
    return &s_unit_hertz;
}

HALA_EXPORT const hala_unit_t* hala_unit_volt(void) {
    return &s_unit_volt;
}

HALA_EXPORT const hala_unit_t* hala_unit_ohm(void) {
    return &s_unit_ohm;
}

HALA_EXPORT const hala_unit_t* hala_unit_celsius(void) {
    return &s_unit_celsius;
}

HALA_EXPORT const hala_unit_t* hala_unit_kilometer(void) {
    return &s_unit_kilometer;
}

HALA_EXPORT const hala_unit_t* hala_unit_gram(void) {
    return &s_unit_gram;
}

HALA_EXPORT const hala_unit_t* hala_unit_minute(void) {
    return &s_unit_minute;
}

HALA_EXPORT const hala_unit_t* hala_unit_hour(void) {
    return &s_unit_hour;
}

HALA_EXPORT const hala_unit_t* hala_unit_electronvolt(void) {
    return &s_unit_electronvolt;
}

HALA_EXPORT const hala_unit_t* hala_unit_lookup(const char* symbol) {
    size_t i;

    if (symbol == NULL || *symbol == '\0') {
        return NULL;
    }

    for (i = 0; i < sizeof(s_unit_aliases) / sizeof(s_unit_aliases[0]); ++i) {
        if (strcmp(symbol, s_unit_aliases[i].key) == 0) {
            return s_unit_aliases[i].unit;
        }
    }
    return NULL;
}
