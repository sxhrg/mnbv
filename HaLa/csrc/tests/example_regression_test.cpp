/**
 * example_regression_test.cpp - Example using the regression test framework
 *
 * Demonstrates:
 * - Regression test suite
 * - Test result persistence
 * - Coverage tracking
 * - CI/CD integration
 */
#include "hala_regression_test.hpp"
#include "hala_test_framework.hpp"
#include <cmath>
#include <vector>

// Sample test functions
void TestBasicMath() {
    if (2 + 2 != 4) {
        throw std::runtime_error("Basic math failed");
    }
}

void TestFloatingPoint() {
    double a = 0.1 + 0.2;
    double b = 0.3;
    if (std::abs(a - b) > 1e-10) {
        throw std::runtime_error("Floating point comparison failed");
    }
}

void TestVectorOperations() {
    std::vector<int> vec = {1, 2, 3, 4, 5};
    int sum = 0;
    for (int val : vec) {
        sum += val;
    }
    if (sum != 15) {
        throw std::runtime_error("Vector sum failed");
    }
}

void TestTrigonometry() {
    double pi = std::acos(-1.0);
    if (std::abs(std::sin(pi)) > 1e-10) {
        throw std::runtime_error("sin(pi) should be ~0");
    }
    if (std::abs(std::cos(pi) + 1.0) > 1e-10) {
        throw std::runtime_error("cos(pi) should be ~-1");
    }
}

void TestSorting() {
    std::vector<int> vec = {5, 2, 8, 1, 9};
    std::sort(vec.begin(), vec.end());
    std::vector<int> expected = {1, 2, 5, 8, 9};
    if (vec != expected) {
        throw std::runtime_error("Sorting failed");
    }
}

void TestStringOperations() {
    std::string str1 = "Hello";
    std::string str2 = "World";
    std::string result = str1 + " " + str2;
    if (result != "Hello World") {
        throw std::runtime_error("String concatenation failed");
    }
}

// Regression test suite
void RunRegressionSuite() {
    hala::regression::RegressionTestRunner runner;
    runner.SetOutputDirectory("./test_results");

    // Define test suite
    std::vector<std::pair<std::string, std::function<void()>>> math_tests = {
        {"BasicMath", TestBasicMath},
        {"FloatingPoint", TestFloatingPoint},
        {"Trigonometry", TestTrigonometry}
    };

    std::vector<std::pair<std::string, std::function<void()>>> container_tests = {
        {"VectorOperations", TestVectorOperations},
        {"Sorting", TestSorting}
    };

    std::vector<std::pair<std::string, std::function<void()>>> string_tests = {
        {"StringOperations", TestStringOperations}
    };

    // Run test suites
    runner.RunSuite("MathTests", math_tests);
    runner.RunSuite("ContainerTests", container_tests);
    runner.RunSuite("StringTests", string_tests);

    // Add coverage information
    auto& coverage = runner.GetCoverageTracker();
    coverage.AddFile("math_module.cpp", 100, 95);
    coverage.AddFunction("math_module.cpp", 10, 9);
    coverage.AddFile("container_module.cpp", 150, 140);
    coverage.AddFunction("container_module.cpp", 15, 14);
    coverage.AddFile("string_module.cpp", 80, 75);
    coverage.AddFunction("string_module.cpp", 8, 7);

    // Print coverage report
    coverage.PrintReport();
    coverage.SaveToFile("./test_results/coverage_report.txt");
}

// CI/CD integration example
void CheckCIEnvironment() {
    std::cout << "\n========================================\n";
    std::cout << "  CI/CD Environment Check\n";
    std::cout << "========================================\n";

    if (hala::regression::CIHelper::IsRunningInCI()) {
        std::cout << "Running in CI: YES\n";
        std::cout << "CI System: " << hala::regression::CIHelper::GetCISystem() << "\n";
    } else {
        std::cout << "Running in CI: NO\n";
        std::cout << "Running in local development environment\n";
    }

    std::cout << "========================================\n\n";
}

// Database persistence example
void TestDatabasePersistence() {
    std::cout << "\n========================================\n";
    std::cout << "  Database Persistence Test\n";
    std::cout << "========================================\n";

    hala::regression::RegressionDatabase db;

    // Add some test results
    hala::regression::RegressionTestResult result1;
    result1.test_name = "Test1";
    result1.suite_name = "Suite1";
    result1.passed = true;
    result1.duration_ms = 10.5;
    db.AddResult(result1);

    hala::regression::RegressionTestResult result2;
    result2.test_name = "Test2";
    result2.suite_name = "Suite1";
    result2.passed = false;
    result2.duration_ms = 5.2;
    result2.error_message = "Assertion failed";
    db.AddResult(result2);

    // Save to file
    db.SaveToFile("./test_results/test_database.txt");
    std::cout << "Database saved to: ./test_results/test_database.txt\n";

    // Load from file
    hala::regression::RegressionDatabase db2;
    if (db2.LoadFromFile("./test_results/test_database.txt")) {
        std::cout << "Database loaded successfully\n";
    } else {
        std::cout << "Failed to load database\n";
    }

    std::cout << "========================================\n\n";
}

// Generate JUnit XML for CI
void GenerateJUnitReport() {
    hala::regression::TestSuiteResult suite;
    suite.suite_name = "ExampleSuite";
    suite.total_tests = 3;
    suite.passed_tests = 2;
    suite.failed_tests = 1;
    suite.total_duration_ms = 150.5;

    hala::regression::RegressionTestResult test1;
    test1.test_name = "PassingTest";
    test1.passed = true;
    test1.duration_ms = 50.0;
    suite.test_results.push_back(test1);

    hala::regression::RegressionTestResult test2;
    test2.test_name = "FailingTest";
    test2.passed = false;
    test2.duration_ms = 75.5;
    test2.error_message = "Expected 5 but got 3";
    suite.test_results.push_back(test2);

    hala::regression::RegressionTestResult test3;
    test3.test_name = "AnotherPassingTest";
    test3.passed = true;
    test3.duration_ms = 25.0;
    suite.test_results.push_back(test3);

    hala::regression::CIHelper::GenerateJUnitXML(suite, "./test_results/junit_report.xml");
    std::cout << "JUnit XML report generated: ./test_results/junit_report.xml\n";
}

int main() {
    std::cout << "\n========================================\n";
    std::cout << "  HaLa Regression Test Suite\n";
    std::cout << "========================================\n";

    // Check CI environment
    CheckCIEnvironment();

    // Run regression tests
    RunRegressionSuite();

    // Test database persistence
    TestDatabasePersistence();

    // Generate JUnit report
    std::cout << "\n--- Generating JUnit Report ---\n";
    GenerateJUnitReport();

    std::cout << "\n========================================\n";
    std::cout << "  All regression tests completed\n";
    std::cout << "========================================\n\n";

    return 0;
}
