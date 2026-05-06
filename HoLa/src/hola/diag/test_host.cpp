// hola/diag/test_host.cpp - Integrated test host implementation
#include "hola/diag/test_host.h"

#include <chrono>

namespace hola::diag {

const char* test_result_name(TestResult r) {
    switch (r) {
        case TestResult::Pass:  return "PASS";
        case TestResult::Fail:  return "FAIL";
        case TestResult::Skip:  return "SKIP";
        case TestResult::Error: return "ERROR";
    }
    return "UNKNOWN";
}

Status TestHost::add_suite(TestSuite suite) {
    if (suite.name.empty()) {
        return Status::invalid_argument("Suite name cannot be empty", "test_host");
    }
    for (const auto& s : suites_) {
        if (s.name == suite.name) {
            return Status::already_exists("Suite already registered: " + suite.name, "test_host");
        }
    }
    suites_.push_back(std::move(suite));
    return {};
}

void TestHost::run_case(TestCase& tc, TestReport& report) {
    report.total++;

    auto t0 = std::chrono::steady_clock::now();
    TestResult result = TestResult::Error;
    try {
        result = tc.run();
    } catch (const std::exception& e) {
        result = TestResult::Error;
        tc.error_message = e.what();
    } catch (...) {
        result = TestResult::Error;
        tc.error_message = "Unknown exception";
    }
    auto t1 = std::chrono::steady_clock::now();
    tc.duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

    report.total_duration_ms += tc.duration_ms;

    switch (result) {
        case TestResult::Pass:  report.passed++;  break;
        case TestResult::Fail:  report.failed++;  break;
        case TestResult::Skip:  report.skipped++; break;
        case TestResult::Error: report.errors++;  break;
    }

    std::string full_name = tc.suite + "::" + tc.name;
    report.results.emplace_back(std::move(full_name), result);
}

TestReport TestHost::run_all() {
    TestReport report;
    for (auto& suite : suites_) {
        for (auto& tc : suite.cases) {
            run_case(tc, report);
        }
    }
    return report;
}

TestReport TestHost::run_suite(std::string_view name) {
    TestReport report;
    for (auto& suite : suites_) {
        if (suite.name == name) {
            for (auto& tc : suite.cases) {
                run_case(tc, report);
            }
            return report;
        }
    }
    return report;
}

TestResult TestHost::run_single(std::string_view suite_name, std::string_view test_name) {
    for (auto& suite : suites_) {
        if (suite.name == suite_name) {
            for (auto& tc : suite.cases) {
                if (tc.name == test_name) {
                    TestReport dummy;
                    run_case(tc, dummy);
                    if (!dummy.results.empty()) {
                        return dummy.results[0].second;
                    }
                }
            }
        }
    }
    return TestResult::Error;
}

} // namespace hola::diag
