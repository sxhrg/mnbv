// tests/test_log_sanitizer.cpp - Tests for hola::security::LogSanitizer
#include "test_framework.h"
#include "hola/security/log_sanitizer.h"
#include <cstring>

using namespace hola;
using namespace hola::security;

// ============================================================================
// Custom substring rules
// ============================================================================

TEST(sanitizer_substring_replace) {
    LogSanitizer san;
    san.add_rule({"password123", "***"});
    auto result = san.sanitize("login with password123 ok");
    ASSERT_EQ(result, "login with *** ok");
    return true;
}

TEST(sanitizer_multiple_occurrences) {
    LogSanitizer san;
    san.add_rule({"secret", "[REDACTED]"});
    auto result = san.sanitize("secret data and more secret stuff");
    ASSERT_EQ(result, "[REDACTED] data and more [REDACTED] stuff");
    return true;
}

TEST(sanitizer_no_match) {
    LogSanitizer san;
    san.add_rule({"xyz", "***"});
    auto result = san.sanitize("nothing to replace here");
    ASSERT_EQ(result, "nothing to replace here");
    return true;
}

TEST(sanitizer_empty_input) {
    LogSanitizer san;
    san.add_rule({"abc", "***"});
    auto result = san.sanitize("");
    ASSERT_EQ(result, "");
    return true;
}

TEST(sanitizer_add_empty_pattern_rejected) {
    LogSanitizer san;
    auto s = san.add_rule({"", "***"});
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::InvalidArgument);
    return true;
}

// ============================================================================
// Remove rule
// ============================================================================

TEST(sanitizer_remove_rule) {
    LogSanitizer san;
    san.add_rule({"aaa", "A"});
    san.add_rule({"bbb", "B"});
    ASSERT_EQ(static_cast<i32>(san.rules().size()), 2);

    auto s = san.remove_rule(0);
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(static_cast<i32>(san.rules().size()), 1);
    ASSERT_EQ(san.rules()[0].pattern, "bbb");

    auto result = san.sanitize("aaa bbb");
    ASSERT_EQ(result, "aaa B");
    return true;
}

TEST(sanitizer_remove_out_of_range) {
    LogSanitizer san;
    san.add_rule({"x", "y"});
    auto s1 = san.remove_rule(-1);
    ASSERT_TRUE(!s1.ok());
    auto s2 = san.remove_rule(5);
    ASSERT_TRUE(!s2.ok());
    return true;
}

TEST(sanitizer_clear) {
    LogSanitizer san;
    san.add_rule({"a", "b"});
    san.add_rule({"c", "d"});
    san.clear();
    ASSERT_EQ(static_cast<i32>(san.rules().size()), 0);
    auto result = san.sanitize("a c");
    ASSERT_EQ(result, "a c");
    return true;
}

// ============================================================================
// Pre-defined: email_rule
// ============================================================================

TEST(sanitizer_email_basic) {
    LogSanitizer san;
    san.add_rule(email_rule());
    auto result = san.sanitize("contact user@example.com for info");
    ASSERT_EQ(result, "contact [EMAIL] for info");
    return true;
}

TEST(sanitizer_email_multiple) {
    LogSanitizer san;
    san.add_rule(email_rule());
    auto result = san.sanitize("from alice@test.org to bob@mail.co.uk done");
    ASSERT_TRUE(result.find("alice@") == std::string::npos);
    ASSERT_TRUE(result.find("bob@") == std::string::npos);
    ASSERT_TRUE(result.find("[EMAIL]") != std::string::npos);
    return true;
}

TEST(sanitizer_email_no_false_positive) {
    LogSanitizer san;
    san.add_rule(email_rule());
    // @ without proper domain should not match
    auto result = san.sanitize("value@123 and plain text");
    // "123" has no dot, so not a valid email domain
    ASSERT_EQ(result, "value@123 and plain text");
    return true;
}

// ============================================================================
// Pre-defined: ip_rule
// ============================================================================

TEST(sanitizer_ip_basic) {
    LogSanitizer san;
    san.add_rule(ip_rule());
    auto result = san.sanitize("connected to 192.168.1.100 on port 8080");
    ASSERT_EQ(result, "connected to [IP] on port 8080");
    return true;
}

TEST(sanitizer_ip_multiple) {
    LogSanitizer san;
    san.add_rule(ip_rule());
    auto result = san.sanitize("from 10.0.0.1 to 172.16.0.255 ok");
    ASSERT_TRUE(result.find("10.0.0.1") == std::string::npos);
    ASSERT_TRUE(result.find("172.16.0.255") == std::string::npos);
    return true;
}

TEST(sanitizer_ip_invalid_not_matched) {
    LogSanitizer san;
    san.add_rule(ip_rule());
    // 999.999.999.999 has octets > 255
    auto result = san.sanitize("addr 999.999.999.999 end");
    ASSERT_EQ(result, "addr 999.999.999.999 end");
    return true;
}

TEST(sanitizer_ip_localhost) {
    LogSanitizer san;
    san.add_rule(ip_rule());
    auto result = san.sanitize("localhost 127.0.0.1 ok");
    ASSERT_EQ(result, "localhost [IP] ok");
    return true;
}

// ============================================================================
// Pre-defined: path_rule
// ============================================================================

TEST(sanitizer_path_windows) {
    LogSanitizer san;
    san.add_rule(path_rule());
    auto result = san.sanitize("file at C:\\Users\\JohnDoe\\Documents\\report.txt");
    ASSERT_TRUE(result.find("JohnDoe") == std::string::npos);
    ASSERT_TRUE(result.find("[USER]") != std::string::npos);
    return true;
}

TEST(sanitizer_path_unix) {
    LogSanitizer san;
    san.add_rule(path_rule());
    auto result = san.sanitize("reading /home/alice/data.csv");
    ASSERT_TRUE(result.find("alice") == std::string::npos);
    ASSERT_TRUE(result.find("[USER]") != std::string::npos);
    return true;
}

TEST(sanitizer_path_no_false_positive) {
    LogSanitizer san;
    san.add_rule(path_rule());
    auto result = san.sanitize("path /var/log/syslog is fine");
    ASSERT_EQ(result, "path /var/log/syslog is fine");
    return true;
}

// ============================================================================
// Multiple rules stacked
// ============================================================================

TEST(sanitizer_stacked_rules) {
    LogSanitizer san;
    san.add_rule(email_rule());
    san.add_rule(ip_rule());
    san.add_rule({"token_abc", "[TOKEN]"});

    auto result = san.sanitize("user@example.com from 10.0.0.1 with token_abc");
    ASSERT_TRUE(result.find("user@") == std::string::npos);
    ASSERT_TRUE(result.find("10.0.0.1") == std::string::npos);
    ASSERT_TRUE(result.find("token_abc") == std::string::npos);
    ASSERT_TRUE(result.find("[EMAIL]") != std::string::npos);
    ASSERT_TRUE(result.find("[IP]") != std::string::npos);
    ASSERT_TRUE(result.find("[TOKEN]") != std::string::npos);
    return true;
}

TEST(sanitizer_rules_span) {
    LogSanitizer san;
    san.add_rule({"a", "1"});
    san.add_rule({"b", "2"});
    san.add_rule({"c", "3"});
    auto r = san.rules();
    ASSERT_EQ(static_cast<i32>(r.size()), 3);
    ASSERT_EQ(r[0].pattern, "a");
    ASSERT_EQ(r[1].replacement, "2");
    ASSERT_EQ(r[2].pattern, "c");
    return true;
}
