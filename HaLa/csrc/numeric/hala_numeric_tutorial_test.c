#include "../include/hala_tutorial.h"
#include "../tests/hala_test.h"

#include <string.h>

TEST(catalog_is_frozen_and_indexable) {
    const int32_t count = hala_tutorial_count();
    ASSERT_EQ(count, 26);

    for (int32_t i = 0; i < count; ++i) {
        const hala_tutorial_entry_t* entry = hala_tutorial_entry(i);
        ASSERT_NOT_NULL(entry);
        ASSERT_NOT_NULL(entry->name);
        ASSERT_NOT_NULL(entry->category);
        ASSERT_NOT_NULL(entry->description);
        ASSERT_TRUE(entry->difficulty >= 1);
        ASSERT_TRUE(entry->difficulty <= 3);
        ASSERT_TRUE(strcmp(hala_tutorial_name(i), entry->name) == 0);
        ASSERT_TRUE(strcmp(hala_tutorial_category(i), entry->category) == 0);
        ASSERT_TRUE(strcmp(hala_tutorial_description(i), entry->description) == 0);
        ASSERT_NEAR(hala_tutorial_reference(i), entry->reference_value, 0.0);
        ASSERT_EQ(hala_tutorial_difficulty(i), entry->difficulty);
        ASSERT_EQ(hala_tutorial_find(entry->name), i);
    }

    ASSERT_TRUE(strcmp(hala_tutorial_name(0), "sqrt2_newton") == 0);
    ASSERT_TRUE(strcmp(hala_tutorial_name(count - 1), "levin_divergent") == 0);
    PASS();
}

TEST(find_returns_expected_entries) {
    const int32_t gauss_quad = hala_tutorial_find("gauss_quad");
    const int32_t monte_carlo_pi = hala_tutorial_find("monte_carlo_pi");
    const hala_tutorial_entry_t* gauss_quad_entry = hala_tutorial_entry(gauss_quad);
    const hala_tutorial_entry_t* monte_carlo_entry = hala_tutorial_entry(monte_carlo_pi);

    ASSERT_EQ(gauss_quad, 10);
    ASSERT_EQ(monte_carlo_pi, 16);

    ASSERT_NOT_NULL(gauss_quad_entry);
    ASSERT_NOT_NULL(monte_carlo_entry);

    ASSERT_TRUE(strcmp(gauss_quad_entry->category, "quadrature") == 0);
    ASSERT_TRUE(strcmp(gauss_quad_entry->description, "Gauss-Legendre exact for polynomials") == 0);
    ASSERT_EQ(gauss_quad_entry->difficulty, 2);
    ASSERT_NEAR(gauss_quad_entry->reference_value, 2.0 / 3.0, 1e-15);

    ASSERT_TRUE(strcmp(monte_carlo_entry->category, "random") == 0);
    ASSERT_EQ(monte_carlo_entry->difficulty, 2);
    ASSERT_NEAR(monte_carlo_entry->reference_value, 3.14159265358979324, 0.0);
    PASS();
}

TEST(invalid_queries_are_rejected_cleanly) {
    ASSERT_EQ(hala_tutorial_find(NULL), -1);
    ASSERT_EQ(hala_tutorial_find("missing_entry"), -1);
    ASSERT_TRUE(hala_tutorial_entry(-1) == NULL);
    ASSERT_TRUE(hala_tutorial_entry(hala_tutorial_count()) == NULL);
    ASSERT_TRUE(hala_tutorial_name(-1) == NULL);
    ASSERT_TRUE(hala_tutorial_category(hala_tutorial_count()) == NULL);
    ASSERT_TRUE(hala_tutorial_description(-7) == NULL);
    ASSERT_NEAR(hala_tutorial_reference(-1), 0.0, 0.0);
    ASSERT_EQ(hala_tutorial_difficulty(hala_tutorial_count()), 0);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_tutorial");

    RUN_TEST(catalog_is_frozen_and_indexable);
    RUN_TEST(find_returns_expected_entries);
    RUN_TEST(invalid_queries_are_rejected_cleanly);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
