#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_constants.h"
#include "../tests/hala_test.h"

#include <string.h>

static int s_same_dd(hala_dd_t a, hala_dd_t b) {
    return a.hi == b.hi && a.lo == b.lo;
}

TEST(dd_accessors_match_frozen_registry_entries) {
    const hala_const_entry_t* pi = hala_const_lookup("pi");
    const hala_const_entry_t* planck = hala_const_lookup("planck");
    const hala_const_entry_t* light = hala_const_lookup("c");
    hala_dd_t pi_dd = hala_const_pi_dd();
    hala_dd_t planck_dd = hala_const_h_planck_dd();
    hala_dd_t light_dd = hala_const_c_dd();

    ASSERT_NOT_NULL(pi);
    ASSERT_NOT_NULL(planck);
    ASSERT_NOT_NULL(light);

    ASSERT_EQ(pi_dd.hi, 3.1415926535897931);
    ASSERT_EQ(pi_dd.lo, 1.2246467991473532e-16);
    ASSERT_TRUE(s_same_dd(pi_dd, pi->value_dd));
    ASSERT_TRUE(strcmp(pi->precision, "~31 digits (DD)") == 0);

    ASSERT_TRUE(planck_dd.lo != 0.0);
    ASSERT_TRUE(s_same_dd(planck_dd, planck->value_dd));
    ASSERT_TRUE(strcmp(planck->source, "SI 2019") == 0);
    ASSERT_TRUE(strcmp(planck->precision, "exact decimal") == 0);

    ASSERT_EQ(light_dd.hi, 299792458.0);
    ASSERT_EQ(light_dd.lo, 0.0);
    ASSERT_TRUE(s_same_dd(light_dd, light->value_dd));
    ASSERT_TRUE(strcmp(light->unit, "m/s") == 0);
    PASS();
}

TEST(lookup_supports_canonical_names_and_standard_aliases) {
    const hala_const_entry_t* inv_sqrt2 = hala_const_lookup("1/sqrt2");
    const hala_const_entry_t* boltzmann = hala_const_lookup("k_B");
    const hala_const_entry_t* rydberg = hala_const_lookup("R_inf");
    const hala_const_entry_t* gas = hala_const_lookup("R");
    const hala_const_entry_t* missing = hala_const_lookup("missing_constant");

    ASSERT_NOT_NULL(inv_sqrt2);
    ASSERT_NOT_NULL(boltzmann);
    ASSERT_NOT_NULL(rydberg);
    ASSERT_NOT_NULL(gas);
    ASSERT_TRUE(missing == NULL);

    ASSERT_TRUE(strcmp(inv_sqrt2->name, "inv_sqrt2") == 0);
    ASSERT_TRUE(strcmp(boltzmann->name, "boltzmann") == 0);
    ASSERT_TRUE(strcmp(boltzmann->unit, "J/K") == 0);
    ASSERT_TRUE(strcmp(rydberg->name, "rydberg") == 0);
    ASSERT_TRUE(strcmp(gas->name, "gas_constant") == 0);
    ASSERT_TRUE(hala_const_lookup(NULL) == NULL);
    ASSERT_TRUE(hala_const_lookup("") == NULL);
    PASS();
}

TEST(registry_iteration_order_and_bounds_are_stable) {
    const hala_const_entry_t* first = hala_const_get(0);
    const hala_const_entry_t* last = hala_const_get(hala_const_count() - 1);

    ASSERT_EQ(hala_const_count(), 36);
    ASSERT_NOT_NULL(first);
    ASSERT_NOT_NULL(last);
    ASSERT_TRUE(strcmp(first->name, "pi") == 0);
    ASSERT_TRUE(strcmp(last->name, "wien_displacement") == 0);
    ASSERT_TRUE(hala_const_get(-1) == NULL);
    ASSERT_TRUE(hala_const_get(hala_const_count()) == NULL);
    PASS();
}

TEST(metadata_strings_are_present_and_descriptive) {
    const char* source_archive = hala_const_source_archive();
    const char* version = hala_const_version_signature();
    const char* precision_note = hala_const_precision_release_note();

    ASSERT_NOT_NULL(source_archive);
    ASSERT_NOT_NULL(version);
    ASSERT_NOT_NULL(precision_note);

    ASSERT_TRUE(strstr(source_archive, "DLMF") != NULL);
    ASSERT_TRUE(strstr(source_archive, "SI 2019") != NULL);
    ASSERT_TRUE(strstr(source_archive, "CODATA 2018") != NULL);
    ASSERT_TRUE(strstr(version, "entries36") != NULL);
    ASSERT_TRUE(strstr(version, "dd31") != NULL);
    ASSERT_TRUE(strstr(precision_note, "hi+lo") != NULL);
    ASSERT_TRUE(strstr(precision_note, "IEEE-754") != NULL);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_constants");

    RUN_TEST(dd_accessors_match_frozen_registry_entries);
    RUN_TEST(lookup_supports_canonical_names_and_standard_aliases);
    RUN_TEST(registry_iteration_order_and_bounds_are_stable);
    RUN_TEST(metadata_strings_are_present_and_descriptive);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
