/**
 * hala_regression_test.hpp - Regression Testing Framework
 *
 * Features:
 * - Regression test suite management
 * - Automated test execution
 * - Test coverage tracking
 * - CI/CD integration support
 * - Test result persistence
 */
#ifndef HALA_REGRESSION_TEST_HPP
#define HALA_REGRESSION_TEST_HPP

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <map>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace hala {
namespace regression {

// Test coverage information
struct CoverageInfo {
    std::string file;
    size_t lines_total;
    size_t lines_covered;
    size_t functions_total;
    size_t functions_covered;
    double coverage_percentage;

    CoverageInfo()
        : lines_total(0), lines_covered(0),
          functions_total(0), functions_covered(0),
          coverage_percentage(0.0) {}
};

// Regression test result
struct RegressionTestResult {
    std::string test_name;
    std::string suite_name;
    bool passed;
    double duration_ms;
    std::string error_message;
    std::string timestamp;

    RegressionTestResult()
        : passed(false), duration_ms(0.0) {}
};

// Test suite result
struct TestSuiteResult {
    std::string suite_name;
    std::vector<RegressionTestResult> test_results;
    size_t total_tests;
    size_t passed_tests;
    size_t failed_tests;
    double total_duration_ms;
    std::string timestamp;

    TestSuiteResult()
        : total_tests(0), passed_tests(0), failed_tests(0),
          total_duration_ms(0.0) {}
};

// Regression test database
class RegressionDatabase {
public:
    void AddResult(const RegressionTestResult& result) {
        results_.push_back(result);
    }

    void AddSuiteResult(const TestSuiteResult& suite_result) {
        suite_results_[suite_result.suite_name] = suite_result;
    }

    const std::vector<RegressionTestResult>& GetResults() const {
        return results_;
    }

    bool HasSuiteResult(const std::string& suite_name) const {
        return suite_results_.find(suite_name) != suite_results_.end();
    }

    const TestSuiteResult& GetSuiteResult(const std::string& suite_name) const {
        return suite_results_.at(suite_name);
    }

    void SaveToFile(const std::string& filename) const {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Failed to open file for writing: " << filename << "\n";
            return;
        }

        file << "# HaLa Regression Test Results\n";
        file << "# Generated: " << GetCurrentTimestamp() << "\n\n";

        for (const auto& pair : suite_results_) {
            const auto& suite = pair.second;
            file << "## Suite: " << suite.suite_name << "\n";
            file << "Timestamp: " << suite.timestamp << "\n";
            file << "Total: " << suite.total_tests << "\n";
            file << "Passed: " << suite.passed_tests << "\n";
            file << "Failed: " << suite.failed_tests << "\n";
            file << "Duration: " << suite.total_duration_ms << " ms\n\n";

            for (const auto& result : suite.test_results) {
                file << "  Test: " << result.test_name << "\n";
                file << "    Status: " << (result.passed ? "PASSED" : "FAILED") << "\n";
                file << "    Duration: " << result.duration_ms << " ms\n";
                if (!result.passed && !result.error_message.empty()) {
                    file << "    Error: " << result.error_message << "\n";
                }
            }
            file << "\n";
        }

        file.close();
    }

    bool LoadFromFile(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            return false;
        }

        // Simple parsing - in production, use proper format (JSON, XML, etc.)
        std::string line;
        TestSuiteResult current_suite;
        bool in_suite = false;

        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#') {
                continue;
            }

            if (line.substr(0, 8) == "## Suite") {
                if (in_suite) {
                    suite_results_[current_suite.suite_name] = current_suite;
                }
                current_suite = TestSuiteResult();
                size_t pos = line.find(':');
                if (pos != std::string::npos) {
                    current_suite.suite_name = line.substr(pos + 2);
                }
                in_suite = true;
            }
        }

        if (in_suite) {
            suite_results_[current_suite.suite_name] = current_suite;
        }

        file.close();
        return true;
    }

    void Clear() {
        results_.clear();
        suite_results_.clear();
    }

private:
    std::string GetCurrentTimestamp() const {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        return oss.str();
    }

    std::vector<RegressionTestResult> results_;
    std::map<std::string, TestSuiteResult> suite_results_;
};

// Coverage tracker
class CoverageTracker {
public:
    void AddFile(const std::string& filename, size_t total_lines, size_t covered_lines) {
        CoverageInfo info;
        info.file = filename;
        info.lines_total = total_lines;
        info.lines_covered = covered_lines;
        info.coverage_percentage = (total_lines > 0) ?
            (100.0 * covered_lines / total_lines) : 0.0;
        coverage_[filename] = info;
    }

    void AddFunction(const std::string& filename, size_t total_funcs, size_t covered_funcs) {
        if (coverage_.find(filename) != coverage_.end()) {
            coverage_[filename].functions_total = total_funcs;
            coverage_[filename].functions_covered = covered_funcs;
        }
    }

    double GetOverallCoverage() const {
        size_t total_lines = 0;
        size_t covered_lines = 0;

        for (const auto& pair : coverage_) {
            total_lines += pair.second.lines_total;
            covered_lines += pair.second.lines_covered;
        }

        return (total_lines > 0) ? (100.0 * covered_lines / total_lines) : 0.0;
    }

    void PrintReport() const {
        std::cout << "\n";
        std::cout << "========================================\n";
        std::cout << "  Coverage Report\n";
        std::cout << "========================================\n";

        for (const auto& pair : coverage_) {
            const auto& info = pair.second;
            std::cout << info.file << ":\n";
            std::cout << "  Lines: " << info.lines_covered << "/" << info.lines_total
                      << " (" << std::fixed << std::setprecision(1)
                      << info.coverage_percentage << "%)\n";
            if (info.functions_total > 0) {
                std::cout << "  Functions: " << info.functions_covered << "/"
                          << info.functions_total << "\n";
            }
        }

        std::cout << "\nOverall Coverage: " << std::fixed << std::setprecision(1)
                  << GetOverallCoverage() << "%\n";
        std::cout << "========================================\n\n";
    }

    void SaveToFile(const std::string& filename) const {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Failed to open coverage file: " << filename << "\n";
            return;
        }

        file << "# HaLa Test Coverage Report\n\n";
        file << "Overall Coverage: " << std::fixed << std::setprecision(2)
             << GetOverallCoverage() << "%\n\n";

        for (const auto& pair : coverage_) {
            const auto& info = pair.second;
            file << info.file << "\n";
            file << "  Lines: " << info.lines_covered << "/" << info.lines_total
                 << " (" << info.coverage_percentage << "%)\n";
            if (info.functions_total > 0) {
                file << "  Functions: " << info.functions_covered << "/"
                     << info.functions_total << "\n";
            }
        }

        file.close();
    }

private:
    std::map<std::string, CoverageInfo> coverage_;
};

// CI/CD integration helper
class CIHelper {
public:
    // Generate JUnit XML format for CI systems
    static void GenerateJUnitXML(const TestSuiteResult& suite_result,
                                 const std::string& filename) {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Failed to open JUnit XML file: " << filename << "\n";
            return;
        }

        file << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
        file << "<testsuite name=\"" << suite_result.suite_name << "\" ";
        file << "tests=\"" << suite_result.total_tests << "\" ";
        file << "failures=\"" << suite_result.failed_tests << "\" ";
        file << "time=\"" << (suite_result.total_duration_ms / 1000.0) << "\">\n";

        for (const auto& result : suite_result.test_results) {
            file << "  <testcase name=\"" << result.test_name << "\" ";
            file << "classname=\"" << suite_result.suite_name << "\" ";
            file << "time=\"" << (result.duration_ms / 1000.0) << "\"";

            if (!result.passed) {
                file << ">\n";
                file << "    <failure message=\"Test failed\">";
                file << result.error_message;
                file << "</failure>\n";
                file << "  </testcase>\n";
            } else {
                file << "/>\n";
            }
        }

        file << "</testsuite>\n";
        file.close();
    }

    // Check if running in CI environment
    static bool IsRunningInCI() {
        // Check common CI environment variables
        const char* ci_vars[] = {
            "CI", "CONTINUOUS_INTEGRATION",
            "JENKINS_HOME", "TRAVIS", "CIRCLECI",
            "GITHUB_ACTIONS", "GITLAB_CI"
        };

        for (const char* var : ci_vars) {
            if (std::getenv(var) != nullptr) {
                return true;
            }
        }
        return false;
    }

    // Get CI system name
    static std::string GetCISystem() {
        if (std::getenv("JENKINS_HOME")) return "Jenkins";
        if (std::getenv("TRAVIS")) return "Travis CI";
        if (std::getenv("CIRCLECI")) return "Circle CI";
        if (std::getenv("GITHUB_ACTIONS")) return "GitHub Actions";
        if (std::getenv("GITLAB_CI")) return "GitLab CI";
        return "Unknown";
    }
};

// Regression test runner
class RegressionTestRunner {
public:
    RegressionTestRunner() : database_(), coverage_tracker_() {}

    void SetOutputDirectory(const std::string& dir) {
        output_dir_ = dir;
    }

    void RunSuite(const std::string& suite_name,
                 const std::vector<std::pair<std::string, std::function<void()>>>& tests) {
        TestSuiteResult suite_result;
        suite_result.suite_name = suite_name;
        suite_result.timestamp = GetCurrentTimestamp();

        std::cout << "\n";
        std::cout << "========================================\n";
        std::cout << "  Regression Suite: " << suite_name << "\n";
        std::cout << "========================================\n";

        for (const auto& test_pair : tests) {
            RegressionTestResult result = RunTest(test_pair.first, test_pair.second);
            suite_result.test_results.push_back(result);

            if (result.passed) {
                suite_result.passed_tests++;
            } else {
                suite_result.failed_tests++;
            }
            suite_result.total_duration_ms += result.duration_ms;
        }

        suite_result.total_tests = tests.size();
        database_.AddSuiteResult(suite_result);

        PrintSuiteSummary(suite_result);

        // Save results
        if (!output_dir_.empty()) {
            std::string results_file = output_dir_ + "/" + suite_name + "_results.txt";
            database_.SaveToFile(results_file);

            if (CIHelper::IsRunningInCI()) {
                std::string junit_file = output_dir_ + "/" + suite_name + "_junit.xml";
                CIHelper::GenerateJUnitXML(suite_result, junit_file);
            }
        }
    }

    const RegressionDatabase& GetDatabase() const {
        return database_;
    }

    CoverageTracker& GetCoverageTracker() {
        return coverage_tracker_;
    }

private:
    RegressionTestResult RunTest(const std::string& test_name,
                                 std::function<void()> test_func) {
        RegressionTestResult result;
        result.test_name = test_name;
        result.timestamp = GetCurrentTimestamp();

        std::cout << "  [TEST] " << test_name << " ... ";
        std::cout.flush();

        auto start = std::chrono::high_resolution_clock::now();

        try {
            test_func();
            result.passed = true;
            std::cout << "\033[32mPASSED\033[0m";
        } catch (const std::exception& e) {
            result.passed = false;
            result.error_message = e.what();
            std::cout << "\033[31mFAILED\033[0m";
        } catch (...) {
            result.passed = false;
            result.error_message = "Unknown exception";
            std::cout << "\033[31mFAILED\033[0m";
        }

        auto end = std::chrono::high_resolution_clock::now();
        result.duration_ms = std::chrono::duration<double, std::milli>(end - start).count();

        std::cout << " (" << std::fixed << std::setprecision(2)
                  << result.duration_ms << " ms)\n";

        return result;
    }

    void PrintSuiteSummary(const TestSuiteResult& suite_result) const {
        std::cout << "\n";
        std::cout << "Suite Summary:\n";
        std::cout << "  Total:    " << suite_result.total_tests << "\n";
        std::cout << "  Passed:   \033[32m" << suite_result.passed_tests << "\033[0m\n";
        std::cout << "  Failed:   ";
        if (suite_result.failed_tests > 0) {
            std::cout << "\033[31m" << suite_result.failed_tests << "\033[0m\n";
        } else {
            std::cout << suite_result.failed_tests << "\n";
        }
        std::cout << "  Duration: " << std::fixed << std::setprecision(2)
                  << suite_result.total_duration_ms << " ms\n";
        std::cout << "========================================\n\n";
    }

    std::string GetCurrentTimestamp() const {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        return oss.str();
    }

    RegressionDatabase database_;
    CoverageTracker coverage_tracker_;
    std::string output_dir_;
};

} // namespace regression
} // namespace hala

#endif // HALA_REGRESSION_TEST_HPP
