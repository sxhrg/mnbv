/**
 * hala_numerical_test.hpp - Numerical Precision Testing Framework
 *
 * Features:
 * - Reference result library
 * - Relative error checking
 * - Absolute error checking
 * - ULP (Unit in Last Place) comparison
 * - Floating-point comparison utilities
 */
#ifndef HALA_NUMERICAL_TEST_HPP
#define HALA_NUMERICAL_TEST_HPP

#include <cmath>
#include <limits>
#include <string>
#include <sstream>
#include <iomanip>
#include <vector>
#include <map>
#include <cstdint>
#include <cstring>

namespace hala {
namespace numerical {

// Floating-point utilities
template<typename T>
struct FloatTraits;

template<>
struct FloatTraits<float> {
    using IntType = uint32_t;
    static constexpr int mantissa_bits = 23;
    static constexpr int exponent_bits = 8;
    static constexpr IntType sign_mask = 0x80000000;
    static constexpr IntType exponent_mask = 0x7F800000;
    static constexpr IntType mantissa_mask = 0x007FFFFF;
};

template<>
struct FloatTraits<double> {
    using IntType = uint64_t;
    static constexpr int mantissa_bits = 52;
    static constexpr int exponent_bits = 11;
    static constexpr IntType sign_mask = 0x8000000000000000ULL;
    static constexpr IntType exponent_mask = 0x7FF0000000000000ULL;
    static constexpr IntType mantissa_mask = 0x000FFFFFFFFFFFFFULL;
};

// Convert float to integer representation
template<typename T>
typename FloatTraits<T>::IntType FloatToInt(T value) {
    typename FloatTraits<T>::IntType result;
    std::memcpy(&result, &value, sizeof(T));
    return result;
}

// Convert integer to float representation
template<typename T>
T IntToFloat(typename FloatTraits<T>::IntType value) {
    T result;
    std::memcpy(&result, &value, sizeof(T));
    return result;
}

// Calculate ULP (Units in Last Place) distance
template<typename T>
int64_t UlpDistance(T a, T b) {
    // Handle special cases
    if (std::isnan(a) || std::isnan(b)) {
        return std::numeric_limits<int64_t>::max();
    }
    if (a == b) {
        return 0;
    }
    if (std::isinf(a) || std::isinf(b)) {
        return std::numeric_limits<int64_t>::max();
    }

    // Convert to integer representation
    auto int_a = FloatToInt<T>(a);
    auto int_b = FloatToInt<T>(b);

    // Handle sign differences
    using IntType = typename FloatTraits<T>::IntType;
    constexpr IntType sign_mask = FloatTraits<T>::sign_mask;

    if ((int_a & sign_mask) != (int_b & sign_mask)) {
        // Different signs - check if both are close to zero
        if (int_a == sign_mask || int_b == sign_mask) {
            // One is -0.0
            return static_cast<int64_t>(int_a ^ int_b);
        }
        // Different signs and not zero
        return std::numeric_limits<int64_t>::max();
    }

    // Same sign - calculate distance
    int64_t distance = static_cast<int64_t>(int_a > int_b ? int_a - int_b : int_b - int_a);
    return distance;
}

// Comparison result
struct ComparisonResult {
    bool passed;
    double absolute_error;
    double relative_error;
    int64_t ulp_distance;
    std::string message;

    ComparisonResult()
        : passed(false), absolute_error(0.0), relative_error(0.0), ulp_distance(0) {}
};

// Numerical comparator
template<typename T>
class NumericalComparator {
public:
    NumericalComparator()
        : abs_tolerance_(std::numeric_limits<T>::epsilon() * 10),
          rel_tolerance_(std::numeric_limits<T>::epsilon() * 100),
          ulp_tolerance_(4) {}

    void SetAbsoluteTolerance(T tol) { abs_tolerance_ = tol; }
    void SetRelativeTolerance(T tol) { rel_tolerance_ = tol; }
    void SetUlpTolerance(int64_t tol) { ulp_tolerance_ = tol; }

    ComparisonResult Compare(T expected, T actual) const {
        ComparisonResult result;

        // Handle special cases
        if (std::isnan(expected) && std::isnan(actual)) {
            result.passed = true;
            result.message = "Both NaN";
            return result;
        }

        if (std::isnan(expected) || std::isnan(actual)) {
            result.passed = false;
            result.message = "One value is NaN";
            return result;
        }

        if (std::isinf(expected) && std::isinf(actual)) {
            result.passed = (expected == actual);
            result.message = result.passed ? "Both infinity (same sign)" : "Both infinity (different signs)";
            return result;
        }

        if (std::isinf(expected) || std::isinf(actual)) {
            result.passed = false;
            result.message = "One value is infinity";
            return result;
        }

        // Calculate errors
        result.absolute_error = std::abs(expected - actual);

        T max_magnitude = std::max(std::abs(expected), std::abs(actual));
        if (max_magnitude > std::numeric_limits<T>::epsilon()) {
            result.relative_error = result.absolute_error / max_magnitude;
        } else {
            result.relative_error = 0.0;
        }

        result.ulp_distance = UlpDistance(expected, actual);

        // Check tolerances
        bool abs_ok = result.absolute_error <= abs_tolerance_;
        bool rel_ok = result.relative_error <= rel_tolerance_;
        bool ulp_ok = result.ulp_distance <= ulp_tolerance_;

        result.passed = abs_ok || rel_ok || ulp_ok;

        // Build message
        std::ostringstream oss;
        oss << std::scientific << std::setprecision(15);
        oss << "Expected: " << expected << "\n";
        oss << "Actual:   " << actual << "\n";
        oss << "Abs err:  " << result.absolute_error << " (tol: " << abs_tolerance_ << ")\n";
        oss << "Rel err:  " << result.relative_error << " (tol: " << rel_tolerance_ << ")\n";
        oss << "ULP dist: " << result.ulp_distance << " (tol: " << ulp_tolerance_ << ")";
        result.message = oss.str();

        return result;
    }

    ComparisonResult CompareArrays(const T* expected, const T* actual, size_t size) const {
        ComparisonResult result;
        result.passed = true;

        double max_abs_error = 0.0;
        double max_rel_error = 0.0;
        int64_t max_ulp_distance = 0;
        size_t first_mismatch = 0;
        bool found_mismatch = false;

        for (size_t i = 0; i < size; ++i) {
            ComparisonResult elem_result = Compare(expected[i], actual[i]);

            if (!elem_result.passed && !found_mismatch) {
                first_mismatch = i;
                found_mismatch = true;
                result.passed = false;
            }

            max_abs_error = std::max(max_abs_error, elem_result.absolute_error);
            max_rel_error = std::max(max_rel_error, elem_result.relative_error);
            max_ulp_distance = std::max(max_ulp_distance, elem_result.ulp_distance);
        }

        result.absolute_error = max_abs_error;
        result.relative_error = max_rel_error;
        result.ulp_distance = max_ulp_distance;

        std::ostringstream oss;
        oss << "Array size: " << size << "\n";
        oss << std::scientific << std::setprecision(15);
        oss << "Max abs error: " << max_abs_error << "\n";
        oss << "Max rel error: " << max_rel_error << "\n";
        oss << "Max ULP dist:  " << max_ulp_distance;

        if (!result.passed) {
            oss << "\nFirst mismatch at index " << first_mismatch << ":\n";
            oss << "  Expected: " << expected[first_mismatch] << "\n";
            oss << "  Actual:   " << actual[first_mismatch];
        }

        result.message = oss.str();
        return result;
    }

private:
    T abs_tolerance_;
    T rel_tolerance_;
    int64_t ulp_tolerance_;
};

// Reference result library
template<typename T>
class ReferenceLibrary {
public:
    struct ReferenceData {
        std::vector<T> inputs;
        std::vector<T> outputs;
        std::string description;
    };

    void AddReference(const std::string& name, const ReferenceData& data) {
        references_[name] = data;
    }

    bool HasReference(const std::string& name) const {
        return references_.find(name) != references_.end();
    }

    const ReferenceData& GetReference(const std::string& name) const {
        return references_.at(name);
    }

    void Clear() {
        references_.clear();
    }

    size_t Size() const {
        return references_.size();
    }

private:
    std::map<std::string, ReferenceData> references_;
};

// Numerical test utilities
namespace util {

template<typename T>
bool IsClose(T a, T b, T rtol = std::numeric_limits<T>::epsilon() * 100,
             T atol = std::numeric_limits<T>::epsilon() * 10) {
    if (std::isnan(a) || std::isnan(b)) {
        return false;
    }
    if (a == b) {
        return true;
    }
    T diff = std::abs(a - b);
    return diff <= atol || diff <= rtol * std::max(std::abs(a), std::abs(b));
}

template<typename T>
bool AllClose(const T* a, const T* b, size_t size,
              T rtol = std::numeric_limits<T>::epsilon() * 100,
              T atol = std::numeric_limits<T>::epsilon() * 10) {
    for (size_t i = 0; i < size; ++i) {
        if (!IsClose(a[i], b[i], rtol, atol)) {
            return false;
        }
    }
    return true;
}

template<typename T>
T MaxAbsoluteError(const T* expected, const T* actual, size_t size) {
    T max_error = 0;
    for (size_t i = 0; i < size; ++i) {
        T error = std::abs(expected[i] - actual[i]);
        max_error = std::max(max_error, error);
    }
    return max_error;
}

template<typename T>
T MaxRelativeError(const T* expected, const T* actual, size_t size) {
    T max_error = 0;
    for (size_t i = 0; i < size; ++i) {
        T abs_error = std::abs(expected[i] - actual[i]);
        T magnitude = std::max(std::abs(expected[i]), std::abs(actual[i]));
        if (magnitude > std::numeric_limits<T>::epsilon()) {
            T rel_error = abs_error / magnitude;
            max_error = std::max(max_error, rel_error);
        }
    }
    return max_error;
}

template<typename T>
int64_t MaxUlpDistance(const T* expected, const T* actual, size_t size) {
    int64_t max_dist = 0;
    for (size_t i = 0; i < size; ++i) {
        int64_t dist = UlpDistance(expected[i], actual[i]);
        max_dist = std::max(max_dist, dist);
    }
    return max_dist;
}

} // namespace util

} // namespace numerical
} // namespace hala

// Numerical assertion macros
#define ASSERT_FLOAT_EQ(expected, actual) \
    do { \
        hala::numerical::NumericalComparator<float> comp; \
        auto result = comp.Compare((expected), (actual)); \
        if (!result.passed) { \
            throw hala::test::TestException( \
                "Float comparison failed:\n" + result.message, \
                __FILE__, __LINE__); \
        } \
    } while(0)

#define ASSERT_DOUBLE_EQ(expected, actual) \
    do { \
        hala::numerical::NumericalComparator<double> comp; \
        auto result = comp.Compare((expected), (actual)); \
        if (!result.passed) { \
            throw hala::test::TestException( \
                "Double comparison failed:\n" + result.message, \
                __FILE__, __LINE__); \
        } \
    } while(0)

#define ASSERT_ARRAY_NEAR(expected, actual, size, tolerance) \
    do { \
        using T = std::remove_pointer<decltype(expected)>::type; \
        hala::numerical::NumericalComparator<T> comp; \
        comp.SetAbsoluteTolerance(tolerance); \
        auto result = comp.CompareArrays((expected), (actual), (size)); \
        if (!result.passed) { \
            throw hala::test::TestException( \
                "Array comparison failed:\n" + result.message, \
                __FILE__, __LINE__); \
        } \
    } while(0)

#define ASSERT_ULP_NEAR(expected, actual, ulp_tolerance) \
    do { \
        using T = decltype(expected); \
        int64_t ulp_dist = hala::numerical::UlpDistance<T>((expected), (actual)); \
        if (ulp_dist > (ulp_tolerance)) { \
            std::ostringstream oss; \
            oss << "ULP distance too large: " << ulp_dist \
                << " > " << (ulp_tolerance); \
            throw hala::test::TestException(oss.str(), __FILE__, __LINE__); \
        } \
    } while(0)

#endif // HALA_NUMERICAL_TEST_HPP
