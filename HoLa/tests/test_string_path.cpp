// tests/test_string_path.cpp
#include "test_framework.h"

#include "hola/core/string_utils.h"
#include "hola/core/path_utils.h"

using namespace hola;

// ---- str::trim ----

TEST(str_trim_spaces) {
    ASSERT_EQ(str::trim("  hello  "), std::string_view("hello"));
    return true;
}

TEST(str_trim_tabs) {
    ASSERT_EQ(str::trim("\t\thello\t\t"), std::string_view("hello"));
    return true;
}

TEST(str_trim_empty) {
    ASSERT_EQ(str::trim(""), std::string_view(""));
    ASSERT_EQ(str::trim("   "), std::string_view(""));
    return true;
}

TEST(str_trim_no_whitespace) {
    ASSERT_EQ(str::trim("hello"), std::string_view("hello"));
    return true;
}

TEST(str_trim_left_right) {
    ASSERT_EQ(str::trim_left("  hello  "), std::string_view("hello  "));
    ASSERT_EQ(str::trim_right("  hello  "), std::string_view("  hello"));
    return true;
}

// ---- str::split ----

TEST(str_split_by_char) {
    auto parts = str::split("a,b,c", ',');
    ASSERT_EQ(parts.size(), size_t(3));
    ASSERT_EQ(parts[0], std::string("a"));
    ASSERT_EQ(parts[1], std::string("b"));
    ASSERT_EQ(parts[2], std::string("c"));
    return true;
}

TEST(str_split_by_string) {
    auto parts = str::split("a::b::c", "::");
    ASSERT_EQ(parts.size(), size_t(3));
    ASSERT_EQ(parts[0], std::string("a"));
    ASSERT_EQ(parts[1], std::string("b"));
    ASSERT_EQ(parts[2], std::string("c"));
    return true;
}

TEST(str_split_empty_parts) {
    auto parts = str::split(",a,,b,", ',');
    ASSERT_EQ(parts.size(), size_t(5));
    ASSERT_EQ(parts[0], std::string(""));
    ASSERT_EQ(parts[1], std::string("a"));
    ASSERT_EQ(parts[2], std::string(""));
    ASSERT_EQ(parts[3], std::string("b"));
    ASSERT_EQ(parts[4], std::string(""));
    return true;
}

TEST(str_split_no_delimiter) {
    auto parts = str::split("hello", ',');
    ASSERT_EQ(parts.size(), size_t(1));
    ASSERT_EQ(parts[0], std::string("hello"));
    return true;
}

// ---- str::join ----

TEST(str_join_normal) {
    std::vector<std::string> v = {"a", "b", "c"};
    ASSERT_EQ(str::join(v, ", "), std::string("a, b, c"));
    return true;
}

TEST(str_join_empty_vector) {
    std::vector<std::string> v;
    ASSERT_EQ(str::join(v, ", "), std::string(""));
    return true;
}

TEST(str_join_single_element) {
    std::vector<std::string> v = {"only"};
    ASSERT_EQ(str::join(v, ", "), std::string("only"));
    return true;
}

// ---- str::to_lower / to_upper ----

TEST(str_to_lower) {
    ASSERT_EQ(str::to_lower("Hello WORLD"), std::string("hello world"));
    return true;
}

TEST(str_to_upper) {
    ASSERT_EQ(str::to_upper("Hello world"), std::string("HELLO WORLD"));
    return true;
}

// ---- str::starts_with / ends_with / contains ----

TEST(str_starts_with) {
    ASSERT_TRUE(str::starts_with("hello world", "hello"));
    ASSERT_TRUE(!str::starts_with("hello world", "world"));
    ASSERT_TRUE(str::starts_with("hello", "hello"));
    ASSERT_TRUE(str::starts_with("hello", ""));
    return true;
}

TEST(str_ends_with) {
    ASSERT_TRUE(str::ends_with("hello world", "world"));
    ASSERT_TRUE(!str::ends_with("hello world", "hello"));
    ASSERT_TRUE(str::ends_with("hello", "hello"));
    ASSERT_TRUE(str::ends_with("hello", ""));
    return true;
}

TEST(str_contains) {
    ASSERT_TRUE(str::contains("hello world", "lo wo"));
    ASSERT_TRUE(!str::contains("hello world", "xyz"));
    ASSERT_TRUE(str::contains("hello", ""));
    return true;
}

// ---- str::replace_all ----

TEST(str_replace_all_single) {
    ASSERT_EQ(str::replace_all("hello world", "world", "there"), std::string("hello there"));
    return true;
}

TEST(str_replace_all_multiple) {
    ASSERT_EQ(str::replace_all("aabaa", "a", "x"), std::string("xxbxx"));
    return true;
}

TEST(str_replace_all_no_match) {
    ASSERT_EQ(str::replace_all("hello", "xyz", "abc"), std::string("hello"));
    return true;
}

// ---- str::try_parse ----

TEST(str_try_parse_int) {
    int val = 0;
    ASSERT_TRUE(str::try_parse("42", val));
    ASSERT_EQ(val, 42);
    return true;
}

TEST(str_try_parse_negative_int) {
    int val = 0;
    ASSERT_TRUE(str::try_parse("-7", val));
    ASSERT_EQ(val, -7);
    return true;
}

TEST(str_try_parse_invalid) {
    int val = 0;
    ASSERT_TRUE(!str::try_parse("abc", val));
    ASSERT_TRUE(!str::try_parse("12abc", val));
    ASSERT_TRUE(!str::try_parse("", val));
    return true;
}

// ---- str::is_blank ----

TEST(str_is_blank) {
    ASSERT_TRUE(str::is_blank(""));
    ASSERT_TRUE(str::is_blank("   "));
    ASSERT_TRUE(str::is_blank("\t\n "));
    ASSERT_TRUE(!str::is_blank("hello"));
    ASSERT_TRUE(!str::is_blank(" a "));
    return true;
}

// ---- path::normalize ----

TEST(path_normalize_backslashes) {
    auto result = path::normalize("a\\b\\c");
    ASSERT_EQ(result, std::string("a/b/c"));
    return true;
}

TEST(path_normalize_double_slashes) {
    auto result = path::normalize("a//b///c");
    ASSERT_EQ(result, std::string("a/b/c"));
    return true;
}

// ---- path::to_native ----

TEST(path_to_native) {
#ifdef _WIN32
    ASSERT_EQ(path::to_native("a/b/c"), std::string("a\\b\\c"));
#else
    ASSERT_EQ(path::to_native("a/b/c"), std::string("a/b/c"));
#endif
    return true;
}

// ---- path::join ----

TEST(path_join_relative) {
    ASSERT_EQ(path::join("a/b", "c/d"), std::string("a/b/c/d"));
    return true;
}

TEST(path_join_absolute_child) {
#ifdef _WIN32
    ASSERT_EQ(path::join("a/b", "C:/abs"), std::string("C:/abs"));
#else
    ASSERT_EQ(path::join("a/b", "/abs"), std::string("/abs"));
#endif
    return true;
}

TEST(path_join_trailing_slash) {
    ASSERT_EQ(path::join("a/b/", "c"), std::string("a/b/c"));
    return true;
}

// ---- path::filename / stem / extension / parent ----

TEST(path_filename) {
    ASSERT_EQ(path::filename("a/b/file.txt"), std::string_view("file.txt"));
    ASSERT_EQ(path::filename("file.txt"), std::string_view("file.txt"));
    ASSERT_EQ(path::filename("a\\b\\file.txt"), std::string_view("file.txt"));
    return true;
}

TEST(path_stem) {
    ASSERT_EQ(path::stem("a/b/file.txt"), std::string_view("file"));
    ASSERT_EQ(path::stem("a/b/file"), std::string_view("file"));
    ASSERT_EQ(path::stem("a/b/.hidden"), std::string_view(".hidden"));
    return true;
}

TEST(path_extension) {
    ASSERT_EQ(path::extension("a/b/file.txt"), std::string_view(".txt"));
    ASSERT_EQ(path::extension("a/b/file"), std::string_view(""));
    ASSERT_EQ(path::extension("a/b/file.tar.gz"), std::string_view(".gz"));
    ASSERT_EQ(path::extension("a/b/.hidden"), std::string_view(""));
    return true;
}

TEST(path_parent) {
    ASSERT_EQ(path::parent("a/b/file.txt"), std::string_view("a/b"));
    ASSERT_EQ(path::parent("file.txt"), std::string_view(""));
    ASSERT_EQ(path::parent("/file.txt"), std::string_view("/"));
    return true;
}

// ---- path::is_absolute ----

TEST(path_is_absolute) {
#ifdef _WIN32
    ASSERT_TRUE(path::is_absolute("C:/foo"));
    ASSERT_TRUE(path::is_absolute("C:\\foo"));
    ASSERT_TRUE(path::is_absolute("\\\\server\\share"));
    ASSERT_TRUE(path::is_absolute("/foo"));
#else
    ASSERT_TRUE(path::is_absolute("/foo"));
    ASSERT_TRUE(!path::is_absolute("C:/foo"));
#endif
    ASSERT_TRUE(!path::is_absolute("relative/path"));
    ASSERT_TRUE(!path::is_absolute(""));
    return true;
}
