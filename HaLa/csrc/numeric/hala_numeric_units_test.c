#include "../include/hala_units.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <string.h>

TEST(dimension_arithmetic_matches_si_exponents) {
    const hala_dimension_t none = hala_dimension_none();
    const hala_dimension_t length = hala_unit_meter()->dim;
    const hala_dimension_t time = hala_unit_second()->dim;
    const hala_dimension_t mass = hala_unit_kilogram()->dim;
    const hala_dimension_t speed = hala_dimension_div(length, time);
    const hala_dimension_t acceleration = hala_dimension_div(speed, time);
    const hala_dimension_t force = hala_dimension_mul(mass, acceleration);
    const hala_dimension_t area = hala_dimension_pow(length, 2);

    ASSERT_TRUE(hala_dimension_eq(none, hala_dimension_div(length, length)));
    ASSERT_TRUE(hala_dimension_eq(force, hala_unit_newton()->dim));
    ASSERT_TRUE(hala_dimension_eq(area, hala_dimension_mul(length, length)));
    ASSERT_EQ(speed.exp[0], 1);
    ASSERT_EQ(speed.exp[2], -1);
    ASSERT_EQ(acceleration.exp[2], -2);
    PASS();
}

TEST(lookup_and_getters_share_registry_entries) {
    const hala_unit_t* meter = hala_unit_meter();
    const hala_unit_t* celsius = hala_unit_celsius();
    const hala_unit_t* electronvolt = hala_unit_electronvolt();

    ASSERT_NOT_NULL(meter);
    ASSERT_NOT_NULL(celsius);
    ASSERT_NOT_NULL(electronvolt);
    ASSERT_TRUE(hala_unit_lookup("m") == meter);
    ASSERT_TRUE(hala_unit_lookup("meter") == meter);
    ASSERT_TRUE(hala_unit_lookup("degC") == celsius);
    ASSERT_TRUE(hala_unit_lookup("eV") == electronvolt);
    ASSERT_TRUE(strcmp(meter->symbol, "m") == 0);
    ASSERT_TRUE(strcmp(celsius->symbol, "degC") == 0);
    ASSERT_TRUE(strcmp(electronvolt->symbol, "eV") == 0);
    PASS();
}

TEST(convert_handles_scale_and_offset_units) {
    int ok = 0;
    double value = 0.0;

    value = hala_unit_convert(1.25, hala_unit_kilometer(), hala_unit_meter(), &ok);
    ASSERT_EQ(ok, 1);
    ASSERT_NEAR(value, 1250.0, 1e-12);

    value = hala_unit_convert(750.0, hala_unit_gram(), hala_unit_kilogram(), &ok);
    ASSERT_EQ(ok, 1);
    ASSERT_NEAR(value, 0.75, 1e-15);

    value = hala_unit_convert(2.0, hala_unit_hour(), hala_unit_minute(), &ok);
    ASSERT_EQ(ok, 1);
    ASSERT_NEAR(value, 120.0, 1e-12);

    value = hala_unit_convert(25.0, hala_unit_celsius(), hala_unit_kelvin(), &ok);
    ASSERT_EQ(ok, 1);
    ASSERT_NEAR(value, 298.15, 1e-12);

    value = hala_unit_convert(298.15, hala_unit_kelvin(), hala_unit_celsius(), &ok);
    ASSERT_EQ(ok, 1);
    ASSERT_NEAR(value, 25.0, 1e-12);

    value = hala_unit_convert(1.0, hala_unit_electronvolt(), hala_unit_joule(), &ok);
    ASSERT_EQ(ok, 1);
    ASSERT_NEAR(value, 1.602176634e-19, 1e-30);
    PASS();
}

TEST(mismatch_and_null_inputs_fail_cleanly) {
    int ok = 1;
    double value = hala_unit_convert(1.0, hala_unit_meter(), hala_unit_second(), &ok);

    ASSERT_EQ(ok, 0);
    ASSERT_TRUE(isnan(value));

    ok = 1;
    value = hala_unit_convert(1.0, NULL, hala_unit_meter(), &ok);
    ASSERT_EQ(ok, 0);
    ASSERT_TRUE(isnan(value));

    ASSERT_EQ(hala_unit_compatible(hala_unit_meter(), hala_unit_second()), 0);
    ASSERT_EQ(hala_unit_compatible(hala_unit_meter(), hala_unit_kilometer()), 1);
    ASSERT_TRUE(hala_unit_lookup("missing_unit") == NULL);
    ASSERT_TRUE(hala_unit_lookup(NULL) == NULL);
    PASS();
}

TEST(constraint_cards_capture_policy_and_dimension_rules) {
    hala_unit_constraint_card_t distance_card;
    hala_unit_constraint_card_t exact_distance_card;
    hala_unit_constraint_card_t area_card;
    hala_unit_violation_evidence_t evidence;
    const hala_dimension_t area_dim = hala_dimension_pow(hala_unit_meter()->dim, 2);
    const hala_unit_t square_centimeter = {
        1.0e-4, 0.0, {{2, 0, 0, 0, 0, 0, 0}}, "cm2"
    };

    ASSERT_EQ(hala_unit_constraint_card_from_unit(
                  &distance_card, hala_unit_meter(), 0, 1, "mesh_spacing"),
              HALA_OK);
    ASSERT_EQ(hala_unit_constraint_card_from_unit(
                  &exact_distance_card, hala_unit_meter(), 1, 1, "mesh_spacing"),
              HALA_OK);
    ASSERT_EQ(hala_unit_constraint_card_from_dimension(
                  &area_card, area_dim, "panel_area"),
              HALA_OK);

    ASSERT_EQ(hala_unit_constraint_card_accepts(
                  &distance_card, hala_unit_kilometer(), &evidence),
              1);
    ASSERT_TRUE(strcmp(evidence.reason, "ok") == 0);
    ASSERT_EQ(evidence.compatible, 1);
    ASSERT_EQ(evidence.exact_match, 0);
    ASSERT_EQ(evidence.auto_convert_available, 1);

    ASSERT_EQ(hala_unit_constraint_card_accepts(
                  &exact_distance_card, hala_unit_kilometer(), &evidence),
              0);
    ASSERT_TRUE(strcmp(evidence.reason, "exact_unit_required") == 0);
    ASSERT_EQ(evidence.compatible, 1);
    ASSERT_EQ(evidence.exact_match, 0);
    ASSERT_EQ(evidence.auto_convert_available, 0);

    ASSERT_EQ(hala_unit_constraint_card_accepts(
                  &distance_card, hala_unit_second(), &evidence),
              0);
    ASSERT_TRUE(strcmp(evidence.reason, "dimension_mismatch") == 0);
    ASSERT_TRUE(strcmp(evidence.axis_name, "length") == 0);
    ASSERT_EQ(evidence.first_mismatch_axis, 0);
    ASSERT_EQ(evidence.expected_exponent, 1);
    ASSERT_EQ(evidence.observed_exponent, 0);

    ASSERT_EQ(hala_unit_constraint_card_accepts(
                  &area_card, &square_centimeter, &evidence),
              1);
    ASSERT_TRUE(strcmp(evidence.reason, "ok") == 0);
    ASSERT_EQ(evidence.compatible, 1);
    ASSERT_EQ(evidence.auto_convert_available, 0);
    ASSERT_TRUE(evidence.expected_symbol == NULL);

    ASSERT_EQ(hala_unit_constraint_card_from_unit(
                  NULL, hala_unit_meter(), 0, 1, "mesh_spacing"),
              HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_unit_constraint_card_from_unit(
                  &distance_card, NULL, 0, 1, "mesh_spacing"),
              HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_unit_constraint_card_from_dimension(
                  NULL, area_dim, "panel_area"),
              HALA_ERR_NULL_PTR);
    PASS();
}

TEST(conversion_records_capture_audit_metadata) {
    hala_unit_auto_conversion_record_t record;

    ASSERT_EQ(hala_unit_convert_record(
                  1.25, hala_unit_kilometer(), hala_unit_meter(),
                  "mesh_spacing", &record),
              HALA_OK);
    ASSERT_NEAR(record.output_value, 1250.0, 1e-12);
    ASSERT_NEAR(record.si_value, 1250.0, 1e-12);
    ASSERT_NEAR(record.scale_ratio, 1000.0, 1e-12);
    ASSERT_NEAR(record.source_offset, 0.0, 0.0);
    ASSERT_NEAR(record.target_offset, 0.0, 0.0);
    ASSERT_EQ(record.compatible, 1);
    ASSERT_EQ(record.exact_match, 0);
    ASSERT_EQ(record.used_auto_conversion, 1);
    ASSERT_TRUE(record.source_unit == hala_unit_kilometer());
    ASSERT_TRUE(record.target_unit == hala_unit_meter());
    ASSERT_TRUE(strcmp(record.context, "mesh_spacing") == 0);

    ASSERT_EQ(hala_unit_convert_record(
                  25.0, hala_unit_celsius(), hala_unit_kelvin(),
                  "temperature", &record),
              HALA_OK);
    ASSERT_NEAR(record.output_value, 298.15, 1e-12);
    ASSERT_NEAR(record.si_value, 298.15, 1e-12);
    ASSERT_NEAR(record.source_offset, 273.15, 1e-12);
    ASSERT_NEAR(record.target_offset, 0.0, 0.0);
    ASSERT_EQ(record.used_auto_conversion, 1);

    ASSERT_EQ(hala_unit_convert_record(
                  3.0, hala_unit_meter(), hala_unit_meter(),
                  "mesh_spacing", &record),
              HALA_OK);
    ASSERT_NEAR(record.output_value, 3.0, 0.0);
    ASSERT_EQ(record.exact_match, 1);
    ASSERT_EQ(record.used_auto_conversion, 0);

    ASSERT_EQ(hala_unit_convert_record(
                  1.0, hala_unit_meter(), hala_unit_second(),
                  "bad_conversion", &record),
              HALA_ERR_INVALID_ARG);
    ASSERT_EQ(record.compatible, 0);
    ASSERT_TRUE(isnan(record.output_value));

    ASSERT_EQ(hala_unit_convert_record(
                  1.0, NULL, hala_unit_meter(),
                  "bad_conversion", &record),
              HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_unit_convert_record(
                  1.0, hala_unit_meter(), hala_unit_second(),
                  "bad_conversion", NULL),
              HALA_ERR_NULL_PTR);
    PASS();
}

TEST(violation_evidence_reports_context_and_missing_units) {
    hala_unit_constraint_card_t exact_distance_card;
    hala_unit_violation_evidence_t evidence;

    ASSERT_EQ(hala_unit_constraint_card_from_unit(
                  &exact_distance_card, hala_unit_meter(), 1, 0, "mesh_spacing"),
              HALA_OK);

    ASSERT_EQ(hala_unit_violation_evidence_build(
                  &exact_distance_card, hala_unit_second(), &evidence),
              HALA_OK);
    ASSERT_TRUE(strcmp(evidence.context, "mesh_spacing") == 0);
    ASSERT_TRUE(strcmp(evidence.reason, "dimension_mismatch") == 0);
    ASSERT_TRUE(strcmp(evidence.expected_symbol, "m") == 0);
    ASSERT_TRUE(strcmp(evidence.observed_symbol, "s") == 0);
    ASSERT_TRUE(strcmp(evidence.axis_name, "length") == 0);

    ASSERT_EQ(hala_unit_violation_evidence_build(
                  &exact_distance_card, hala_unit_kilometer(), &evidence),
              HALA_OK);
    ASSERT_TRUE(strcmp(evidence.reason, "exact_unit_required") == 0);
    ASSERT_EQ(evidence.compatible, 1);
    ASSERT_EQ(evidence.first_mismatch_axis, -1);
    ASSERT_TRUE(strcmp(evidence.expected_symbol, "m") == 0);
    ASSERT_TRUE(strcmp(evidence.observed_symbol, "km") == 0);

    ASSERT_EQ(hala_unit_violation_evidence_build(
                  &exact_distance_card, NULL, &evidence),
              HALA_OK);
    ASSERT_TRUE(strcmp(evidence.reason, "missing_unit") == 0);
    ASSERT_TRUE(evidence.observed_symbol == NULL);
    ASSERT_EQ(evidence.compatible, 0);

    ASSERT_EQ(hala_unit_violation_evidence_build(
                  NULL, hala_unit_meter(), &evidence),
              HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_unit_violation_evidence_build(
                  &exact_distance_card, hala_unit_meter(), NULL),
              HALA_ERR_NULL_PTR);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_units");

    RUN_TEST(dimension_arithmetic_matches_si_exponents);
    RUN_TEST(lookup_and_getters_share_registry_entries);
    RUN_TEST(convert_handles_scale_and_offset_units);
    RUN_TEST(mismatch_and_null_inputs_fail_cleanly);
    RUN_TEST(constraint_cards_capture_policy_and_dimension_rules);
    RUN_TEST(conversion_records_capture_audit_metadata);
    RUN_TEST(violation_evidence_reports_context_and_missing_units);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
