/**
 * hala_units.h - Unit system and dimensional consistency
 *
 * Frozen objects: unit system table, dimension constraint card,
 * auto-conversion record, violation diagnostic evidence.
 */
#pragma once
#ifndef HALA_UNITS_H
#define HALA_UNITS_H

#include "hala_platform.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── 7 SI base dimensions ───────────────────────────────────────── */
/* Index: 0=length 1=mass 2=time 3=current 4=temperature 5=amount 6=luminosity */

typedef struct {
    int8_t exp[7];   /* rational exponents stored as int8 (sufficient for SI) */
} hala_dimension_t;

/* ── Unit ───────────────────────────────────────────────────────── */

typedef struct {
    double           scale;      /* multiply by this to get SI base value  */
    double           offset;     /* additive offset (non-zero for °C, °F)  */
    hala_dimension_t dim;
    const char*      symbol;     /* e.g. "m", "kg", "N"                    */
} hala_unit_t;

typedef struct {
    hala_dimension_t   expected_dim;
    const hala_unit_t* canonical_unit;
    int32_t            require_exact_unit;
    int32_t            allow_auto_convert;
    const char*        context;
} hala_unit_constraint_card_t;

typedef struct {
    double             input_value;
    double             output_value;
    double             si_value;
    double             scale_ratio;
    double             source_offset;
    double             target_offset;
    const hala_unit_t* source_unit;
    const hala_unit_t* target_unit;
    const char*        context;
    int32_t            compatible;
    int32_t            exact_match;
    int32_t            used_auto_conversion;
} hala_unit_auto_conversion_record_t;

typedef struct {
    const char*      context;
    const char*      reason;
    const char*      axis_name;
    const char*      expected_symbol;
    const char*      observed_symbol;
    hala_dimension_t expected_dim;
    hala_dimension_t observed_dim;
    int32_t          compatible;
    int32_t          exact_match;
    int32_t          auto_convert_available;
    int32_t          first_mismatch_axis;
    int32_t          expected_exponent;
    int32_t          observed_exponent;
} hala_unit_violation_evidence_t;

/* ── Dimension helpers ──────────────────────────────────────────── */

/** Returns 1 if a and b have identical dimension exponents. */
HALA_EXPORT int    hala_dimension_eq(hala_dimension_t a, hala_dimension_t b);

/** Multiply dimensions (add exponents): for A*B. */
HALA_EXPORT hala_dimension_t hala_dimension_mul(hala_dimension_t a, hala_dimension_t b);

/** Divide dimensions (subtract exponents): for A/B. */
HALA_EXPORT hala_dimension_t hala_dimension_div(hala_dimension_t a, hala_dimension_t b);

/** Raise dimension to integer power. */
HALA_EXPORT hala_dimension_t hala_dimension_pow(hala_dimension_t d, int n);

/** Dimensionless sentinel. */
HALA_EXPORT hala_dimension_t hala_dimension_none(void);

/* ── Conversion ─────────────────────────────────────────────────── */

/** Convert value from from_unit to to_unit.
 *  Returns NaN and sets *ok=0 if dimensions mismatch. */
HALA_EXPORT double hala_unit_convert(double value,
                                     const hala_unit_t* from_unit,
                                     const hala_unit_t* to_unit,
                                     int* ok);

/** Dimension check: returns 1 if from and to are compatible. */
HALA_EXPORT int hala_unit_compatible(const hala_unit_t* a, const hala_unit_t* b);

HALA_EXPORT hala_status_t hala_unit_constraint_card_from_unit(
    hala_unit_constraint_card_t* card,
    const hala_unit_t* canonical_unit,
    int32_t require_exact_unit,
    int32_t allow_auto_convert,
    const char* context);

HALA_EXPORT hala_status_t hala_unit_constraint_card_from_dimension(
    hala_unit_constraint_card_t* card,
    hala_dimension_t expected_dim,
    const char* context);

HALA_EXPORT int32_t hala_unit_constraint_card_accepts(
    const hala_unit_constraint_card_t* card,
    const hala_unit_t* observed_unit,
    hala_unit_violation_evidence_t* evidence);

HALA_EXPORT hala_status_t hala_unit_convert_record(
    double value,
    const hala_unit_t* from_unit,
    const hala_unit_t* to_unit,
    const char* context,
    hala_unit_auto_conversion_record_t* out);

HALA_EXPORT hala_status_t hala_unit_violation_evidence_build(
    const hala_unit_constraint_card_t* card,
    const hala_unit_t* observed_unit,
    hala_unit_violation_evidence_t* out);

/* ── Predefined SI base units ───────────────────────────────────── */

HALA_EXPORT const hala_unit_t* hala_unit_meter(void);
HALA_EXPORT const hala_unit_t* hala_unit_kilogram(void);
HALA_EXPORT const hala_unit_t* hala_unit_second(void);
HALA_EXPORT const hala_unit_t* hala_unit_ampere(void);
HALA_EXPORT const hala_unit_t* hala_unit_kelvin(void);
HALA_EXPORT const hala_unit_t* hala_unit_mole(void);
HALA_EXPORT const hala_unit_t* hala_unit_candela(void);

/* ── Predefined derived units ───────────────────────────────────── */

HALA_EXPORT const hala_unit_t* hala_unit_newton(void);       /* kg·m/s²       */
HALA_EXPORT const hala_unit_t* hala_unit_joule(void);        /* kg·m²/s²      */
HALA_EXPORT const hala_unit_t* hala_unit_watt(void);         /* kg·m²/s³      */
HALA_EXPORT const hala_unit_t* hala_unit_pascal(void);       /* kg/(m·s²)     */
HALA_EXPORT const hala_unit_t* hala_unit_hertz(void);        /* 1/s           */
HALA_EXPORT const hala_unit_t* hala_unit_volt(void);         /* kg·m²/(A·s³)  */
HALA_EXPORT const hala_unit_t* hala_unit_ohm(void);          /* kg·m²/(A²·s³) */
HALA_EXPORT const hala_unit_t* hala_unit_celsius(void);      /* K, offset -273.15 */
HALA_EXPORT const hala_unit_t* hala_unit_kilometer(void);    /* 1000 m        */
HALA_EXPORT const hala_unit_t* hala_unit_gram(void);         /* 0.001 kg      */
HALA_EXPORT const hala_unit_t* hala_unit_minute(void);       /* 60 s          */
HALA_EXPORT const hala_unit_t* hala_unit_hour(void);         /* 3600 s        */
HALA_EXPORT const hala_unit_t* hala_unit_electronvolt(void); /* 1.602176634e-19 J */

/* ── Registry lookup ────────────────────────────────────────────── */

/** Look up a unit by symbol string. Returns NULL if not found. */
HALA_EXPORT const hala_unit_t* hala_unit_lookup(const char* symbol);

#ifdef __cplusplus
}
#endif

#endif /* HALA_UNITS_H */
