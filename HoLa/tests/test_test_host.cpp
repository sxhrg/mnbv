// tests/test_test_host.cpp - Tests for hola::diag TestHost framework
#include "test_framework.h"
#include "hola/diag/test_host.h"

using namespace hola;
using namespace hola::diag;

// ============================================================
// TestHost add_suite tests
// ============================================================

TEST(test_host_add_suite_ok) {
    TestHost host;
    TestSuite suite;
    suite.name = "basic";
    suite.cases.push_back({"pass_test", "basic", []() { return TestResult::Pass; }});
    auto status = host.add_suite(std::move(suite));
    ASSERT_TRUE(status.ok());
    return true;
}

TEST(test_host_add_suite_empty_name) {
    TestHost host;
    TestSuite suite;
    suite.name = "";
    auto status = host.add_suite(std::move(suite));
    ASSERT_TRUE(!status.ok());
    ASSERT_TRUE(status.code() == StatusCode::InvalidArgument);
    return true;
}

TEST(test_host_add_suite_duplicate) {
    TestHost host;
    TestSuite s1;
    s1.name = "dup";
    auto st1 = host.add_suite(std::move(s1));
    ASSERT_TRUE(st1.ok());

    TestSuite s2;
    s2.name = "dup";
    auto st2 = host.add_suite(std::move(s2));
    ASSERT_TRUE(!st2.ok());
    ASSERT_TRUE(st2.code() == StatusCode::AlreadyExists);
    return true;
}

// ============================================================
// TestHost run_all tests
// ============================================================

TEST(test_host_run_all_mixed_results) {
    TestHost host;
    TestSuite suite;
    suite.name = "mixed";
    suite.cases.push_back({"t_pass", "mixed", []() { return TestResult::Pass; }});
    suite.cases.push_back({"t_fail", "mixed", []() { return TestResult::Fail; }});
    suite.cases.push_back({"t_skip", "mixed", []() { return TestResult::Skip; }});
    suite.cases.push_back({"t_error", "mixed", []() { return TestResult::Error; }});
    host.add_suite(std::move(suite));

    auto report = host.run_all();
    ASSERT_EQ(report.total, 4);
    ASSERT_EQ(report.passed, 1);
    ASSERT_EQ(report.failed, 1);
    ASSERT_EQ(report.skipped, 1);
    ASSERT_EQ(report.errors, 1);
    ASSERT_TRUE(!report.all_passed());
    ASSERT_EQ(static_cast<i32>(report.results.size()), 4);
    return true;
}

TEST(test_host_run_all_all_pass) {
    TestHost host;
    TestSuite suite;
    suite.name = "allpass";
    suite.cases.push_back({"a", "allpass", []() { return TestResult::Pass; }});
    suite.cases.push_back({"b", "allpass", []() { return TestResult::Pass; }});
    suite.cases.push_back({"c", "allpass", []() { return TestResult::Pass; }});
    host.add_suite(std::move(suite));

    auto report = host.run_all();
    ASSERT_EQ(report.total, 3);
    ASSERT_EQ(report.passed, 3);
    ASSERT_TRUE(report.all_passed());
    return true;
}

TEST(test_host_run_all_empty) {
    TestHost host;
    auto report = host.run_all();
    ASSERT_EQ(report.total, 0);
    ASSERT_TRUE(!report.all_passed()); // no tests = not "all passed"
    return true;
}

TEST(test_host_run_all_multiple_suites) {
    TestHost host;

    TestSuite s1;
    s1.name = "suite_a";
    s1.cases.push_back({"a1", "suite_a", []() { return TestResult::Pass; }});
    s1.cases.push_back({"a2", "suite_a", []() { return TestResult::Fail; }});
    host.add_suite(std::move(s1));

    TestSuite s2;
    s2.name = "suite_b";
    s2.cases.push_back({"b1", "suite_b", []() { return TestResult::Pass; }});
    host.add_suite(std::move(s2));

    auto report = host.run_all();
    ASSERT_EQ(report.total, 3);
    ASSERT_EQ(report.passed, 2);
    ASSERT_EQ(report.failed, 1);
    return true;
}

// ============================================================
// TestHost run_suite tests
// ============================================================

TEST(test_host_run_suite_specific) {
    TestHost host;

    TestSuite s1;
    s1.name = "target";
    s1.cases.push_back({"t1", "target", []() { return TestResult::Pass; }});
    s1.cases.push_back({"t2", "target", []() { return TestResult::Pass; }});
    host.add_suite(std::move(s1));

    TestSuite s2;
    s2.name = "other";
    s2.cases.push_back({"o1", "other", []() { return TestResult::Fail; }});
    host.add_suite(std::move(s2));

    auto report = host.run_suite("target");
    ASSERT_EQ(report.total, 2);
    ASSERT_EQ(report.passed, 2);
    ASSERT_TRUE(report.all_passed());
    return true;
}

TEST(test_host_run_suite_nonexistent) {
    TestHost host;
    auto report = host.run_suite("no_such_suite");
    ASSERT_EQ(report.total, 0);
    return true;
}

// ============================================================
// TestHost run_single tests
// ============================================================

TEST(test_host_run_single_pass) {
    TestHost host;
    TestSuite suite;
    suite.name = "single";
    suite.cases.push_back({"ok_test", "single", []() { return TestResult::Pass; }});
    suite.cases.push_back({"fail_test", "single", []() { return TestResult::Fail; }});
    host.add_suite(std::move(suite));

    auto r1 = host.run_single("single", "ok_test");
    ASSERT_TRUE(r1 == TestResult::Pass);

    auto r2 = host.run_single("single", "fail_test");
    ASSERT_TRUE(r2 == TestResult::Fail);
    return true;
}

TEST(test_host_run_single_not_found) {
    TestHost host;
    auto r = host.run_single("no_suite", "no_test");
    ASSERT_TRUE(r == TestResult::Error);
    return true;
}

// ============================================================
// TestHost exception handling
// ============================================================

TEST(test_host_exception_becomes_error) {
    TestHost host;
    TestSuite suite;
    suite.name = "exc";
    suite.cases.push_back({"throws", "exc", []() -> TestResult {
        throw std::runtime_error("boom");
    }});
    host.add_suite(std::move(suite));

    auto report = host.run_all();
    ASSERT_EQ(report.total, 1);
    ASSERT_EQ(report.errors, 1);
    ASSERT_TRUE(!report.all_passed());
    return true;
}

// ============================================================
// TestReport tests
// ============================================================

TEST(test_report_all_passed_with_skips) {
    TestHost host;
    TestSuite suite;
    suite.name = "skippy";
    suite.cases.push_back({"p", "skippy", []() { return TestResult::Pass; }});
    suite.cases.push_back({"s", "skippy", []() { return TestResult::Skip; }});
    host.add_suite(std::move(suite));

    auto report = host.run_all();
    ASSERT_EQ(report.total, 2);
    ASSERT_EQ(report.passed, 1);
    ASSERT_EQ(report.skipped, 1);
    ASSERT_TRUE(report.all_passed()); // skips don't count as failures
    return true;
}

TEST(test_report_duration_tracked) {
    TestHost host;
    TestSuite suite;
    suite.name = "timed";
    suite.cases.push_back({"fast", "timed", []() { return TestResult::Pass; }});
    host.add_suite(std::move(suite));

    auto report = host.run_all();
    ASSERT_TRUE(report.total_duration_ms >= 0);
    return true;
}

TEST(test_result_name_strings) {
    ASSERT_TRUE(std::string(test_result_name(TestResult::Pass))  == "PASS");
    ASSERT_TRUE(std::string(test_result_name(TestResult::Fail))  == "FAIL");
    ASSERT_TRUE(std::string(test_result_name(TestResult::Skip))  == "SKIP");
    ASSERT_TRUE(std::string(test_result_name(TestResult::Error)) == "ERROR");
    return true;
}
