/**
 * hala_test_framework.hpp - Comprehensive C++ Test Framework for HaLa
 *
 * Features:
 * - Test registration and discovery
 * - Rich assertion macros
 * - Test fixtures
 * - Parameterized tests
 * - Detailed test reporting
 */
#ifndef HALA_TEST_FRAMEWORK_HPP
#define HALA_TEST_FRAMEWORK_HPP

#include <iostream>
#include <vector>
#include <string>
#include <functional>
#include <sstream>
#include <cmath>
#include <memory>
#include <chrono>
#include <iomanip>

namespace hala {
namespace test {

// Test result status
enum class TestStatus {
    PASSED,
    FAILED,
    SKIPPED
};

// Test result structure
struct TestResult {
    std::string name;
    TestStatus status;
    std::string message;
    double duration_ms;
    std::string file;
    int line;

    TestResult() : status(TestStatus::PASSED), duration_ms(0.0), line(0) {}
};

// Test case base class
class TestCase {
public:
    virtual ~TestCase() = default;
    virtual void SetUp() {}
    virtual void TearDown() {}
    virtual void TestBody() = 0;

    std::string GetName() const { return name_; }
    void SetName(const std::string& name) { name_ = name; }

protected:
    std::string name_;
};

// Test registry for automatic test discovery
class TestRegistry {
public:
    using TestFactory = std::function<std::unique_ptr<TestCase>()>;

    struct TestInfo {
        std::string suite_name;
        std::string test_name;
        TestFactory factory;
        std::string file;
        int line;
    };

    static TestRegistry& Instance() {
        static TestRegistry instance;
        return instance;
    }

    void RegisterTest(const std::string& suite_name,
                     const std::string& test_name,
                     TestFactory factory,
                     const std::string& file,
                     int line) {
        TestInfo info;
        info.suite_name = suite_name;
        info.test_name = test_name;
        info.factory = factory;
        info.file = file;
        info.line = line;
        tests_.push_back(info);
    }

    const std::vector<TestInfo>& GetTests() const { return tests_; }

private:
    TestRegistry() = default;
    std::vector<TestInfo> tests_;
};

// Test exception for assertion failures
class TestException : public std::exception {
public:
    TestException(const std::string& msg, const std::string& file, int line)
        : message_(msg), file_(file), line_(line) {
        std::ostringstream oss;
        oss << file << ":" << line << ": " << msg;
        full_message_ = oss.str();
    }

    const char* what() const noexcept override {
        return full_message_.c_str();
    }

    const std::string& GetMessage() const { return message_; }
    const std::string& GetFile() const { return file_; }
    int GetLine() const { return line_; }

private:
    std::string message_;
    std::string file_;
    int line_;
    std::string full_message_;
};

// Test runner
class TestRunner {
public:
    TestRunner() : verbose_(false) {}

    void SetVerbose(bool verbose) { verbose_ = verbose; }

    int RunAllTests() {
        auto& registry = TestRegistry::Instance();
        const auto& tests = registry.GetTests();

        std::cout << "\n";
        std::cout << "========================================\n";
        std::cout << "  HaLa Test Framework\n";
        std::cout << "========================================\n";
        std::cout << "Running " << tests.size() << " tests\n\n";

        auto start_time = std::chrono::high_resolution_clock::now();

        std::string current_suite;
        int suite_passed = 0;
        int suite_failed = 0;

        for (const auto& test_info : tests) {
            if (test_info.suite_name != current_suite) {
                if (!current_suite.empty()) {
                    PrintSuiteSummary(current_suite, suite_passed, suite_failed);
                }
                current_suite = test_info.suite_name;
                suite_passed = 0;
                suite_failed = 0;
                std::cout << "\n[Suite] " << current_suite << "\n";
            }

            TestResult result = RunTest(test_info);
            results_.push_back(result);

            if (result.status == TestStatus::PASSED) {
                suite_passed++;
            } else if (result.status == TestStatus::FAILED) {
                suite_failed++;
            }
        }

        if (!current_suite.empty()) {
            PrintSuiteSummary(current_suite, suite_passed, suite_failed);
        }

        auto end_time = std::chrono::high_resolution_clock::now();
        double total_duration = std::chrono::duration<double, std::milli>(
            end_time - start_time).count();

        PrintFinalSummary(total_duration);

        return GetFailedCount() > 0 ? 1 : 0;
    }

    const std::vector<TestResult>& GetResults() const { return results_; }

    int GetPassedCount() const {
        int count = 0;
        for (const auto& r : results_) {
            if (r.status == TestStatus::PASSED) count++;
        }
        return count;
    }

    int GetFailedCount() const {
        int count = 0;
        for (const auto& r : results_) {
            if (r.status == TestStatus::FAILED) count++;
        }
        return count;
    }

private:
    TestResult RunTest(const TestRegistry::TestInfo& test_info) {
        TestResult result;
        result.name = test_info.test_name;
        result.file = test_info.file;
        result.line = test_info.line;

        std::cout << "  [TEST] " << test_info.test_name << " ... ";
        std::cout.flush();

        auto test = test_info.factory();
        test->SetName(test_info.test_name);

        auto start = std::chrono::high_resolution_clock::now();

        try {
            test->SetUp();
            test->TestBody();
            test->TearDown();

            result.status = TestStatus::PASSED;
            std::cout << "\033[32mPASSED\033[0m";
        } catch (const TestException& e) {
            result.status = TestStatus::FAILED;
            result.message = e.GetMessage();
            result.file = e.GetFile();
            result.line = e.GetLine();
            std::cout << "\033[31mFAILED\033[0m";
            if (verbose_) {
                std::cout << "\n    " << e.what();
            }
        } catch (const std::exception& e) {
            result.status = TestStatus::FAILED;
            result.message = std::string("Unexpected exception: ") + e.what();
            std::cout << "\033[31mFAILED\033[0m";
            if (verbose_) {
                std::cout << "\n    " << e.what();
            }
        } catch (...) {
            result.status = TestStatus::FAILED;
            result.message = "Unknown exception";
            std::cout << "\033[31mFAILED\033[0m";
        }

        auto end = std::chrono::high_resolution_clock::now();
        result.duration_ms = std::chrono::duration<double, std::milli>(end - start).count();

        std::cout << " (" << std::fixed << std::setprecision(2)
                  << result.duration_ms << " ms)\n";

        return result;
    }

    void PrintSuiteSummary(const std::string& suite, int passed, int failed) {
        std::cout << "  [Summary] " << suite << ": ";
        if (failed == 0) {
            std::cout << "\033[32m" << passed << " passed\033[0m\n";
        } else {
            std::cout << "\033[32m" << passed << " passed\033[0m, "
                      << "\033[31m" << failed << " failed\033[0m\n";
        }
    }

    void PrintFinalSummary(double total_duration) {
        std::cout << "\n========================================\n";
        std::cout << "  Test Results\n";
        std::cout << "========================================\n";

        int passed = GetPassedCount();
        int failed = GetFailedCount();
        int total = results_.size();

        std::cout << "Total:  " << total << " tests\n";
        std::cout << "Passed: \033[32m" << passed << "\033[0m\n";
        std::cout << "Failed: ";
        if (failed > 0) {
            std::cout << "\033[31m" << failed << "\033[0m\n";
        } else {
            std::cout << failed << "\n";
        }
        std::cout << "Time:   " << std::fixed << std::setprecision(2)
                  << total_duration << " ms\n";

        if (failed > 0) {
            std::cout << "\n\033[31mFailed Tests:\033[0m\n";
            for (const auto& r : results_) {
                if (r.status == TestStatus::FAILED) {
                    std::cout << "  - " << r.name << "\n";
                    std::cout << "    " << r.file << ":" << r.line << "\n";
                    std::cout << "    " << r.message << "\n";
                }
            }
        }

        std::cout << "========================================\n\n";
    }

    std::vector<TestResult> results_;
    bool verbose_;
};

// Assertion helpers
namespace internal {

template<typename T>
std::string ToString(const T& value) {
    std::ostringstream oss;
    oss << value;
    return oss.str();
}

inline void AssertTrue(bool condition, const std::string& expr,
                      const std::string& file, int line) {
    if (!condition) {
        throw TestException("Expected true: " + expr, file, line);
    }
}

inline void AssertFalse(bool condition, const std::string& expr,
                       const std::string& file, int line) {
    if (condition) {
        throw TestException("Expected false: " + expr, file, line);
    }
}

template<typename T1, typename T2>
void AssertEqual(const T1& expected, const T2& actual,
                const std::string& expected_expr,
                const std::string& actual_expr,
                const std::string& file, int line) {
    if (!(expected == actual)) {
        std::ostringstream oss;
        oss << "Expected: " << expected_expr << " == " << actual_expr << "\n"
            << "  Expected: " << ToString(expected) << "\n"
            << "  Actual:   " << ToString(actual);
        throw TestException(oss.str(), file, line);
    }
}

template<typename T1, typename T2>
void AssertNotEqual(const T1& expected, const T2& actual,
                   const std::string& expected_expr,
                   const std::string& actual_expr,
                   const std::string& file, int line) {
    if (expected == actual) {
        std::ostringstream oss;
        oss << "Expected: " << expected_expr << " != " << actual_expr << "\n"
            << "  Both are: " << ToString(expected);
        throw TestException(oss.str(), file, line);
    }
}

inline void AssertNear(double expected, double actual, double tolerance,
                      const std::string& expected_expr,
                      const std::string& actual_expr,
                      const std::string& file, int line) {
    double diff = std::abs(expected - actual);
    if (diff > tolerance) {
        std::ostringstream oss;
        oss << "Expected: " << expected_expr << " ≈ " << actual_expr
            << " (tolerance: " << tolerance << ")\n"
            << "  Expected: " << std::scientific << std::setprecision(15) << expected << "\n"
            << "  Actual:   " << actual << "\n"
            << "  Diff:     " << diff;
        throw TestException(oss.str(), file, line);
    }
}

template<typename T>
void AssertNull(const T* ptr, const std::string& expr,
               const std::string& file, int line) {
    if (ptr != nullptr) {
        throw TestException("Expected NULL: " + expr, file, line);
    }
}

template<typename T>
void AssertNotNull(const T* ptr, const std::string& expr,
                  const std::string& file, int line) {
    if (ptr == nullptr) {
        throw TestException("Expected not NULL: " + expr, file, line);
    }
}

template<typename T1, typename T2>
void AssertLess(const T1& val1, const T2& val2,
               const std::string& expr1, const std::string& expr2,
               const std::string& file, int line) {
    if (!(val1 < val2)) {
        std::ostringstream oss;
        oss << "Expected: " << expr1 << " < " << expr2 << "\n"
            << "  " << expr1 << " = " << ToString(val1) << "\n"
            << "  " << expr2 << " = " << ToString(val2);
        throw TestException(oss.str(), file, line);
    }
}

template<typename T1, typename T2>
void AssertLessEqual(const T1& val1, const T2& val2,
                    const std::string& expr1, const std::string& expr2,
                    const std::string& file, int line) {
    if (!(val1 <= val2)) {
        std::ostringstream oss;
        oss << "Expected: " << expr1 << " <= " << expr2 << "\n"
            << "  " << expr1 << " = " << ToString(val1) << "\n"
            << "  " << expr2 << " = " << ToString(val2);
        throw TestException(oss.str(), file, line);
    }
}

template<typename T1, typename T2>
void AssertGreater(const T1& val1, const T2& val2,
                  const std::string& expr1, const std::string& expr2,
                  const std::string& file, int line) {
    if (!(val1 > val2)) {
        std::ostringstream oss;
        oss << "Expected: " << expr1 << " > " << expr2 << "\n"
            << "  " << expr1 << " = " << ToString(val1) << "\n"
            << "  " << expr2 << " = " << ToString(val2);
        throw TestException(oss.str(), file, line);
    }
}

template<typename T1, typename T2>
void AssertGreaterEqual(const T1& val1, const T2& val2,
                       const std::string& expr1, const std::string& expr2,
                       const std::string& file, int line) {
    if (!(val1 >= val2)) {
        std::ostringstream oss;
        oss << "Expected: " << expr1 << " >= " << expr2 << "\n"
            << "  " << expr1 << " = " << ToString(val1) << "\n"
            << "  " << expr2 << " = " << ToString(val2);
        throw TestException(oss.str(), file, line);
    }
}

} // namespace internal

} // namespace test
} // namespace hala

// Assertion macros
#define ASSERT_TRUE(condition) \
    hala::test::internal::AssertTrue((condition), #condition, __FILE__, __LINE__)

#define ASSERT_FALSE(condition) \
    hala::test::internal::AssertFalse((condition), #condition, __FILE__, __LINE__)

#define ASSERT_EQ(expected, actual) \
    hala::test::internal::AssertEqual((expected), (actual), #expected, #actual, __FILE__, __LINE__)

#define ASSERT_NE(expected, actual) \
    hala::test::internal::AssertNotEqual((expected), (actual), #expected, #actual, __FILE__, __LINE__)

#define ASSERT_NEAR(expected, actual, tolerance) \
    hala::test::internal::AssertNear((expected), (actual), (tolerance), #expected, #actual, __FILE__, __LINE__)

#define ASSERT_NULL(ptr) \
    hala::test::internal::AssertNull((ptr), #ptr, __FILE__, __LINE__)

#define ASSERT_NOT_NULL(ptr) \
    hala::test::internal::AssertNotNull((ptr), #ptr, __FILE__, __LINE__)

#define ASSERT_LT(val1, val2) \
    hala::test::internal::AssertLess((val1), (val2), #val1, #val2, __FILE__, __LINE__)

#define ASSERT_LE(val1, val2) \
    hala::test::internal::AssertLessEqual((val1), (val2), #val1, #val2, __FILE__, __LINE__)

#define ASSERT_GT(val1, val2) \
    hala::test::internal::AssertGreater((val1), (val2), #val1, #val2, __FILE__, __LINE__)

#define ASSERT_GE(val1, val2) \
    hala::test::internal::AssertGreaterEqual((val1), (val2), #val1, #val2, __FILE__, __LINE__)

// Test definition macros
#define TEST_CLASS_NAME(suite_name, test_name) \
    suite_name##_##test_name##_Test

#define TEST(suite_name, test_name) \
    class TEST_CLASS_NAME(suite_name, test_name) : public hala::test::TestCase { \
    public: \
        void TestBody() override; \
    }; \
    namespace { \
    struct TEST_CLASS_NAME(suite_name, test_name)##_Registrar { \
        TEST_CLASS_NAME(suite_name, test_name)##_Registrar() { \
            hala::test::TestRegistry::Instance().RegisterTest( \
                #suite_name, #test_name, \
                []() -> std::unique_ptr<hala::test::TestCase> { \
                    return std::make_unique<TEST_CLASS_NAME(suite_name, test_name)>(); \
                }, \
                __FILE__, __LINE__); \
        } \
    }; \
    static TEST_CLASS_NAME(suite_name, test_name)##_Registrar \
        TEST_CLASS_NAME(suite_name, test_name)##_registrar_instance; \
    } \
    void TEST_CLASS_NAME(suite_name, test_name)::TestBody()

// Test fixture macro
#define TEST_F(fixture_class, test_name) \
    class fixture_class##_##test_name##_Test : public fixture_class { \
    public: \
        void TestBody() override; \
    }; \
    namespace { \
    struct fixture_class##_##test_name##_Registrar { \
        fixture_class##_##test_name##_Registrar() { \
            hala::test::TestRegistry::Instance().RegisterTest( \
                #fixture_class, #test_name, \
                []() -> std::unique_ptr<hala::test::TestCase> { \
                    return std::make_unique<fixture_class##_##test_name##_Test>(); \
                }, \
                __FILE__, __LINE__); \
        } \
    }; \
    static fixture_class##_##test_name##_Registrar \
        fixture_class##_##test_name##_registrar_instance; \
    } \
    void fixture_class##_##test_name##_Test::TestBody()

// Main function helper
#define RUN_ALL_TESTS() \
    hala::test::TestRunner().RunAllTests()

#endif // HALA_TEST_FRAMEWORK_HPP
