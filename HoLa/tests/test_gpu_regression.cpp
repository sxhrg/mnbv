// tests/test_gpu_regression.cpp - Tests for hola::diag GPU regression matrix
#include "test_framework.h"
#include "hola/diag/gpu_regression.h"

#include <cstring>

using namespace hola;
using namespace hola::diag;

// ============================================================
// compare_golden tests
// ============================================================

TEST(gpu_regression_compare_exact_match) {
    GoldenSample golden;
    golden.name = "exact";
    golden.expected_data = {0x01, 0x02, 0x03, 0x04};
    golden.tolerance_bytes = 0;

    std::vector<u8> actual = {0x01, 0x02, 0x03, 0x04};
    auto r = compare_golden(golden, actual);
    ASSERT_TRUE(r == RegressionResult::Match);
    return true;
}

TEST(gpu_regression_compare_exact_mismatch) {
    GoldenSample golden;
    golden.name = "mismatch";
    golden.expected_data = {0x01, 0x02, 0x03, 0x04};
    golden.tolerance_bytes = 0;

    std::vector<u8> actual = {0x01, 0x02, 0xFF, 0x04};
    auto r = compare_golden(golden, actual);
    ASSERT_TRUE(r == RegressionResult::Mismatch);
    return true;
}

TEST(gpu_regression_compare_size_mismatch) {
    GoldenSample golden;
    golden.name = "size_diff";
    golden.expected_data = {0x01, 0x02, 0x03};
    golden.tolerance_bytes = 0;

    std::vector<u8> actual = {0x01, 0x02};
    auto r = compare_golden(golden, actual);
    ASSERT_TRUE(r == RegressionResult::Mismatch);
    return true;
}

TEST(gpu_regression_compare_empty_golden_is_missing) {
    GoldenSample golden;
    golden.name = "empty";
    // expected_data is empty

    std::vector<u8> actual = {0x01};
    auto r = compare_golden(golden, actual);
    ASSERT_TRUE(r == RegressionResult::Missing);
    return true;
}

TEST(gpu_regression_compare_tolerance_within) {
    GoldenSample golden;
    golden.name = "tolerant";
    golden.expected_data = {0x01, 0x02, 0x03, 0x04, 0x05};
    golden.tolerance_bytes = 2;

    // 2 bytes differ, tolerance is 2 -> Match
    std::vector<u8> actual = {0x01, 0xFF, 0x03, 0xFF, 0x05};
    auto r = compare_golden(golden, actual);
    ASSERT_TRUE(r == RegressionResult::Match);
    return true;
}

TEST(gpu_regression_compare_tolerance_exceeded) {
    GoldenSample golden;
    golden.name = "over_tol";
    golden.expected_data = {0x01, 0x02, 0x03, 0x04, 0x05};
    golden.tolerance_bytes = 1;

    // 3 bytes differ, tolerance is 1 -> Mismatch
    std::vector<u8> actual = {0xFF, 0xFF, 0xFF, 0x04, 0x05};
    auto r = compare_golden(golden, actual);
    ASSERT_TRUE(r == RegressionResult::Mismatch);
    return true;
}

TEST(gpu_regression_compare_tolerance_size_diff) {
    GoldenSample golden;
    golden.name = "tol_size";
    golden.expected_data = {0x01, 0x02, 0x03};
    golden.tolerance_bytes = 5;

    // actual is shorter by 1, but all matching bytes match -> 1 diff from size
    std::vector<u8> actual = {0x01, 0x02};
    auto r = compare_golden(golden, actual);
    ASSERT_TRUE(r == RegressionResult::Match); // 1 diff <= 5 tolerance
    return true;
}

// ============================================================
// RegressionMatrix CRUD tests
// ============================================================

TEST(gpu_regression_matrix_add_and_count) {
    RegressionMatrix matrix;
    ASSERT_EQ(matrix.count(), 0);

    GoldenSample s1;
    s1.name = "sample_a";
    s1.expected_data = {0xAA};
    auto st = matrix.add_sample(std::move(s1));
    ASSERT_TRUE(st.ok());
    ASSERT_EQ(matrix.count(), 1);

    GoldenSample s2;
    s2.name = "sample_b";
    s2.expected_data = {0xBB};
    st = matrix.add_sample(std::move(s2));
    ASSERT_TRUE(st.ok());
    ASSERT_EQ(matrix.count(), 2);
    return true;
}

TEST(gpu_regression_matrix_add_empty_name) {
    RegressionMatrix matrix;
    GoldenSample s;
    s.name = "";
    auto st = matrix.add_sample(std::move(s));
    ASSERT_TRUE(!st.ok());
    ASSERT_TRUE(st.code() == StatusCode::InvalidArgument);
    return true;
}

TEST(gpu_regression_matrix_add_duplicate) {
    RegressionMatrix matrix;
    GoldenSample s1;
    s1.name = "dup";
    s1.expected_data = {0x01};
    matrix.add_sample(std::move(s1));

    GoldenSample s2;
    s2.name = "dup";
    s2.expected_data = {0x02};
    auto st = matrix.add_sample(std::move(s2));
    ASSERT_TRUE(!st.ok());
    ASSERT_TRUE(st.code() == StatusCode::AlreadyExists);
    return true;
}

TEST(gpu_regression_matrix_find) {
    RegressionMatrix matrix;
    GoldenSample s;
    s.name = "findme";
    s.description = "test sample";
    s.expected_data = {0x42};
    matrix.add_sample(std::move(s));

    const auto* found = matrix.find("findme");
    ASSERT_TRUE(found != nullptr);
    ASSERT_TRUE(found->name == "findme");
    ASSERT_TRUE(found->description == "test sample");
    ASSERT_EQ(static_cast<i32>(found->expected_data.size()), 1);
    ASSERT_EQ(found->expected_data[0], 0x42);

    const auto* not_found = matrix.find("nope");
    ASSERT_TRUE(not_found == nullptr);
    return true;
}

TEST(gpu_regression_matrix_clear) {
    RegressionMatrix matrix;
    GoldenSample s;
    s.name = "temp";
    s.expected_data = {0x01};
    matrix.add_sample(std::move(s));
    ASSERT_EQ(matrix.count(), 1);

    matrix.clear();
    ASSERT_EQ(matrix.count(), 0);
    ASSERT_TRUE(matrix.find("temp") == nullptr);
    return true;
}

// ============================================================
// RegressionMatrix run_check tests
// ============================================================

TEST(gpu_regression_matrix_run_check_match) {
    RegressionMatrix matrix;
    GoldenSample s;
    s.name = "check_ok";
    s.expected_data = {0x10, 0x20, 0x30};
    matrix.add_sample(std::move(s));

    std::vector<u8> actual = {0x10, 0x20, 0x30};
    auto r = matrix.run_check("check_ok", actual);
    ASSERT_TRUE(r == RegressionResult::Match);
    return true;
}

TEST(gpu_regression_matrix_run_check_missing_sample) {
    RegressionMatrix matrix;
    std::vector<u8> actual = {0x01};
    auto r = matrix.run_check("nonexistent", actual);
    ASSERT_TRUE(r == RegressionResult::Missing);
    return true;
}

// ============================================================
// RegressionMatrix run_all tests
// ============================================================

TEST(gpu_regression_matrix_run_all) {
    RegressionMatrix matrix;

    GoldenSample s1;
    s1.name = "alpha";
    s1.expected_data = {0xAA, 0xBB};
    matrix.add_sample(std::move(s1));

    GoldenSample s2;
    s2.name = "beta";
    s2.expected_data = {0xCC, 0xDD};
    matrix.add_sample(std::move(s2));

    GoldenSample s3;
    s3.name = "gamma";
    s3.expected_data = {0xEE};
    matrix.add_sample(std::move(s3));

    auto results = matrix.run_all([](std::string_view name) -> std::vector<u8> {
        if (name == "alpha") return {0xAA, 0xBB};       // match
        if (name == "beta")  return {0xCC, 0x00};        // mismatch
        if (name == "gamma") return {0xEE};              // match
        return {};
    });

    ASSERT_EQ(static_cast<i32>(results.size()), 3);

    // Find results by name
    RegressionResult r_alpha = RegressionResult::Error;
    RegressionResult r_beta = RegressionResult::Error;
    RegressionResult r_gamma = RegressionResult::Error;
    for (const auto& [name, res] : results) {
        if (name == "alpha") r_alpha = res;
        if (name == "beta")  r_beta = res;
        if (name == "gamma") r_gamma = res;
    }

    ASSERT_TRUE(r_alpha == RegressionResult::Match);
    ASSERT_TRUE(r_beta == RegressionResult::Mismatch);
    ASSERT_TRUE(r_gamma == RegressionResult::Match);
    return true;
}

TEST(gpu_regression_matrix_run_all_producer_throws) {
    RegressionMatrix matrix;
    GoldenSample s;
    s.name = "crashy";
    s.expected_data = {0x01};
    matrix.add_sample(std::move(s));

    auto results = matrix.run_all([](std::string_view) -> std::vector<u8> {
        throw std::runtime_error("producer failed");
    });

    ASSERT_EQ(static_cast<i32>(results.size()), 1);
    ASSERT_TRUE(results[0].second == RegressionResult::Error);
    return true;
}

TEST(gpu_regression_matrix_run_all_empty) {
    RegressionMatrix matrix;
    auto results = matrix.run_all([](std::string_view) -> std::vector<u8> {
        return {};
    });
    ASSERT_TRUE(results.empty());
    return true;
}

// ============================================================
// regression_result_name tests
// ============================================================

TEST(gpu_regression_result_name_strings) {
    ASSERT_TRUE(std::string(regression_result_name(RegressionResult::Match))    == "MATCH");
    ASSERT_TRUE(std::string(regression_result_name(RegressionResult::Mismatch)) == "MISMATCH");
    ASSERT_TRUE(std::string(regression_result_name(RegressionResult::Missing))  == "MISSING");
    ASSERT_TRUE(std::string(regression_result_name(RegressionResult::Error))    == "ERROR");
    return true;
}
