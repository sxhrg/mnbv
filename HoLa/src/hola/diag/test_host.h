// hola/diag/test_host.h - Integrated test host framework
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <string>
#include <string_view>
#include <vector>
#include <functional>

namespace hola::diag {

enum class TestResult : i32 {
    Pass = 0,
    Fail,
    Skip,
    Error
};

const char* test_result_name(TestResult r);

struct TestCase {
    std::string name;
    std::string suite;
    std::function<TestResult()> run;
    i64 duration_ms = 0;
    std::string error_message;
};

struct TestSuite {
    std::string name;
    std::vector<TestCase> cases;
};

struct TestReport {
    i32 total = 0;
    i32 passed = 0;
    i32 failed = 0;
    i32 skipped = 0;
    i32 errors = 0;
    i64 total_duration_ms = 0;
    std::vector<std::pair<std::string, TestResult>> results;

    bool all_passed() const { return total > 0 && failed == 0 && errors == 0; }
};

class TestHost {
public:
    Status add_suite(TestSuite suite);
    TestReport run_all();
    TestReport run_suite(std::string_view name);
    TestResult run_single(std::string_view suite, std::string_view test);

private:
    void run_case(TestCase& tc, TestReport& report);
    std::vector<TestSuite> suites_;
};

} // namespace hola::diag
