// tests/test_json.cpp
#include "test_framework.h"

#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"

#include <cmath>
#include <string>

using namespace hola;

// ============================================================
// JsonWriter tests
// ============================================================

TEST(json_writer_empty_object) {
    JsonWriter w;
    w.begin_object();
    w.end_object();
    ASSERT_EQ(w.to_string(), std::string("{}"));
    return true;
}

TEST(json_writer_nested_objects) {
    JsonWriter w;
    w.begin_object();
    w.key("outer");
    w.begin_object();
    w.write("inner", std::string_view("value"));
    w.end_object();
    w.end_object();
    ASSERT_EQ(w.to_string(), std::string(R"({"outer":{"inner":"value"}})"));
    return true;
}

TEST(json_writer_c_string_values_remain_strings) {
    JsonWriter w;
    const char* dynamic_value = "runtime";
    const char* null_value = nullptr;

    w.begin_object();
    w.write("literal", "value");
    w.write("dynamic", dynamic_value);
    w.write("nullish", null_value);
    w.end_object();

    ASSERT_EQ(w.to_string(),
              std::string(R"({"literal":"value","dynamic":"runtime","nullish":null})"));
    return true;
}

TEST(json_writer_array) {
    JsonWriter w;
    w.begin_array();
    w.value_i64(1);
    w.value_i64(2);
    w.value_i64(3);
    w.end_array();
    ASSERT_EQ(w.to_string(), std::string("[1,2,3]"));
    return true;
}

TEST(json_writer_string_escaping) {
    JsonWriter w;
    w.begin_object();
    w.write("backslash", std::string_view("a\\b"));
    w.write("quotes", std::string_view("a\"b"));
    w.write("newline", std::string_view("a\nb"));
    w.write("tab", std::string_view("a\tb"));
    w.write("cr", std::string_view("a\rb"));
    w.write("winpath", std::string_view("C:\\Users\\test"));
    w.end_object();

    std::string json = w.to_string();
    // Verify escape sequences are present
    ASSERT_TRUE(json.find("a\\\\b") != std::string::npos);
    ASSERT_TRUE(json.find("a\\\"b") != std::string::npos);
    ASSERT_TRUE(json.find("a\\nb") != std::string::npos);
    ASSERT_TRUE(json.find("a\\tb") != std::string::npos);
    ASSERT_TRUE(json.find("a\\rb") != std::string::npos);
    ASSERT_TRUE(json.find("C:\\\\Users\\\\test") != std::string::npos);
    return true;
}

TEST(json_writer_control_char_escaping) {
    JsonWriter w;
    w.begin_object();
    // \x01 is a control character that should be escaped as \u0001
    std::string ctrl_str = "a";
    ctrl_str += '\x01';
    ctrl_str += "b";
    w.write("ctrl", std::string_view(ctrl_str));
    w.end_object();
    ASSERT_TRUE(w.to_string().find("\\u0001") != std::string::npos);
    return true;
}

TEST(json_writer_numbers) {
    JsonWriter w;
    w.begin_object();
    w.write("pos", i64(42));
    w.write("neg", i64(-7));
    w.write("zero", i64(0));
    w.write("pi", f64(3.14159265358979323846));
    w.write("negf", f64(-1.5));
    w.end_object();

    std::string json = w.to_string();
    ASSERT_TRUE(json.find("\"pos\":42") != std::string::npos);
    ASSERT_TRUE(json.find("\"neg\":-7") != std::string::npos);
    ASSERT_TRUE(json.find("\"zero\":0") != std::string::npos);
    ASSERT_TRUE(json.find("\"negf\":-1.5") != std::string::npos);
    return true;
}

TEST(json_writer_bool_and_null) {
    JsonWriter w;
    w.begin_object();
    w.write("yes", true);
    w.write("no", false);
    w.write_null("nothing");
    w.end_object();
    ASSERT_EQ(w.to_string(), std::string(R"({"yes":true,"no":false,"nothing":null})"));
    return true;
}

TEST(json_writer_reset) {
    JsonWriter w;
    w.begin_object();
    w.write("a", i64(1));
    w.end_object();
    ASSERT_EQ(w.to_string(), std::string(R"({"a":1})"));

    w.reset();
    w.begin_array();
    w.value_bool(true);
    w.end_array();
    ASSERT_EQ(w.to_string(), std::string("[true]"));
    return true;
}

TEST(json_writer_mixed_array) {
    JsonWriter w;
    w.begin_array();
    w.value_string("hello");
    w.value_i64(42);
    w.value_bool(true);
    w.value_null();
    w.end_array();
    ASSERT_EQ(w.to_string(), std::string(R"(["hello",42,true,null])"));
    return true;
}

// ============================================================
// JsonReader tests
// ============================================================

TEST(json_reader_simple_object) {
    JsonReader r(R"({"name":"Alice","age":30})");

    ASSERT_EQ(r.next(), JsonReader::Token::ObjectBegin);
    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("name"));
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("Alice"));
    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("age"));
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(30));
    ASSERT_EQ(r.next(), JsonReader::Token::ObjectEnd);
    ASSERT_EQ(r.next(), JsonReader::Token::End);
    return true;
}

TEST(json_reader_nested_objects) {
    JsonReader r(R"({"a":{"b":1}})");

    ASSERT_EQ(r.next(), JsonReader::Token::ObjectBegin);
    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("a"));
    ASSERT_EQ(r.next(), JsonReader::Token::ObjectBegin);
    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("b"));
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(1));
    ASSERT_EQ(r.next(), JsonReader::Token::ObjectEnd);
    ASSERT_EQ(r.next(), JsonReader::Token::ObjectEnd);
    ASSERT_EQ(r.next(), JsonReader::Token::End);
    return true;
}

TEST(json_reader_array) {
    JsonReader r(R"([1,2,3])");

    ASSERT_EQ(r.next(), JsonReader::Token::ArrayBegin);
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(1));
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(2));
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(3));
    ASSERT_EQ(r.next(), JsonReader::Token::ArrayEnd);
    ASSERT_EQ(r.next(), JsonReader::Token::End);
    return true;
}

TEST(json_reader_empty_object_and_array) {
    JsonReader r1("{}");
    ASSERT_EQ(r1.next(), JsonReader::Token::ObjectBegin);
    ASSERT_EQ(r1.next(), JsonReader::Token::ObjectEnd);
    ASSERT_EQ(r1.next(), JsonReader::Token::End);

    JsonReader r2("[]");
    ASSERT_EQ(r2.next(), JsonReader::Token::ArrayBegin);
    ASSERT_EQ(r2.next(), JsonReader::Token::ArrayEnd);
    ASSERT_EQ(r2.next(), JsonReader::Token::End);
    return true;
}

TEST(json_reader_string_unescaping) {
    JsonReader r(R"({"a":"hello\nworld","b":"C:\\Users\\test","c":"say \"hi\""})");

    ASSERT_EQ(r.next(), JsonReader::Token::ObjectBegin);

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("a"));
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("hello\nworld"));

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("b"));
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("C:\\Users\\test"));

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("c"));
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("say \"hi\""));

    ASSERT_EQ(r.next(), JsonReader::Token::ObjectEnd);
    return true;
}

TEST(json_reader_unicode_escape) {
    // \u0041 = 'A'
    JsonReader r(R"(["\u0041"])");
    ASSERT_EQ(r.next(), JsonReader::Token::ArrayBegin);
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("A"));
    ASSERT_EQ(r.next(), JsonReader::Token::ArrayEnd);
    return true;
}

TEST(json_reader_numbers) {
    JsonReader r(R"([42, -7, 3.14, 1e10, 0, -0.5])");

    ASSERT_EQ(r.next(), JsonReader::Token::ArrayBegin);

    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(42));

    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(-7));

    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_NEAR(r.number_value(), 3.14, 1e-9);

    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_NEAR(r.number_value(), 1e10, 1.0);

    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(0));

    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_NEAR(r.number_value(), -0.5, 1e-9);

    ASSERT_EQ(r.next(), JsonReader::Token::ArrayEnd);
    return true;
}

TEST(json_reader_booleans_and_null) {
    JsonReader r(R"([true, false, null])");

    ASSERT_EQ(r.next(), JsonReader::Token::ArrayBegin);

    ASSERT_EQ(r.next(), JsonReader::Token::Bool);
    ASSERT_EQ(r.bool_value(), true);

    ASSERT_EQ(r.next(), JsonReader::Token::Bool);
    ASSERT_EQ(r.bool_value(), false);

    ASSERT_EQ(r.next(), JsonReader::Token::Null);

    ASSERT_EQ(r.next(), JsonReader::Token::ArrayEnd);
    return true;
}

TEST(json_reader_skip_value) {
    JsonReader r(R"({"skip":{"nested":[1,2,3]},"keep":"yes"})");

    ASSERT_EQ(r.next(), JsonReader::Token::ObjectBegin);
    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("skip"));
    ASSERT_EQ(r.next(), JsonReader::Token::ObjectBegin);
    auto result = r.skip_value();
    ASSERT_TRUE(result.ok());

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("keep"));
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("yes"));
    ASSERT_EQ(r.next(), JsonReader::Token::ObjectEnd);
    return true;
}

TEST(json_reader_error_malformed) {
    JsonReader r1("{bad}");
    ASSERT_EQ(r1.next(), JsonReader::Token::ObjectBegin);
    ASSERT_EQ(r1.next(), JsonReader::Token::Error);
    ASSERT_TRUE(r1.has_error());

    JsonReader r2(R"({"a":})");
    ASSERT_EQ(r2.next(), JsonReader::Token::ObjectBegin);
    ASSERT_EQ(r2.next(), JsonReader::Token::Key);
    ASSERT_EQ(r2.next(), JsonReader::Token::Error);

    JsonReader r3("[,]");
    ASSERT_EQ(r3.next(), JsonReader::Token::ArrayBegin);
    ASSERT_EQ(r3.next(), JsonReader::Token::Error);
    return true;
}

TEST(json_reader_error_unterminated_string) {
    JsonReader r(R"(["hello)");
    ASSERT_EQ(r.next(), JsonReader::Token::ArrayBegin);
    ASSERT_EQ(r.next(), JsonReader::Token::Error);
    ASSERT_TRUE(r.has_error());
    return true;
}

// ============================================================
// Round-trip tests
// ============================================================

TEST(json_roundtrip_simple) {
    // Write
    JsonWriter w;
    w.begin_object();
    w.write("name", std::string_view("Alice"));
    w.write("age", i64(30));
    w.write("score", f64(99.5));
    w.write("active", true);
    w.write_null("deleted");
    w.end_object();

    std::string json = w.to_string();

    // Read back
    JsonReader r(json);
    ASSERT_EQ(r.next(), JsonReader::Token::ObjectBegin);

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("name"));
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("Alice"));

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("age"));
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(30));

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("score"));
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_NEAR(r.number_value(), 99.5, 1e-9);

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("active"));
    ASSERT_EQ(r.next(), JsonReader::Token::Bool);
    ASSERT_EQ(r.bool_value(), true);

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("deleted"));
    ASSERT_EQ(r.next(), JsonReader::Token::Null);

    ASSERT_EQ(r.next(), JsonReader::Token::ObjectEnd);
    ASSERT_EQ(r.next(), JsonReader::Token::End);
    ASSERT_TRUE(!r.has_error());
    return true;
}

TEST(json_roundtrip_escaped_strings) {
    JsonWriter w;
    w.begin_object();
    w.write("path", std::string_view("C:\\Users\\test\\file.txt"));
    w.write("msg", std::string_view("line1\nline2\ttab"));
    w.write("quote", std::string_view("he said \"hi\""));
    w.end_object();

    std::string json = w.to_string();

    JsonReader r(json);
    ASSERT_EQ(r.next(), JsonReader::Token::ObjectBegin);

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("path"));
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("C:\\Users\\test\\file.txt"));

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("msg"));
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("line1\nline2\ttab"));

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("quote"));
    ASSERT_EQ(r.next(), JsonReader::Token::String);
    ASSERT_EQ(r.string_value(), std::string_view("he said \"hi\""));

    ASSERT_EQ(r.next(), JsonReader::Token::ObjectEnd);
    ASSERT_EQ(r.next(), JsonReader::Token::End);
    return true;
}

TEST(json_roundtrip_nested_array) {
    JsonWriter w;
    w.begin_object();
    w.key("items");
    w.begin_array();
    w.value_i64(10);
    w.value_i64(20);
    w.value_i64(30);
    w.end_array();
    w.write("count", i64(3));
    w.end_object();

    std::string json = w.to_string();

    JsonReader r(json);
    ASSERT_EQ(r.next(), JsonReader::Token::ObjectBegin);

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("items"));
    ASSERT_EQ(r.next(), JsonReader::Token::ArrayBegin);
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(10));
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(20));
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(30));
    ASSERT_EQ(r.next(), JsonReader::Token::ArrayEnd);

    ASSERT_EQ(r.next(), JsonReader::Token::Key);
    ASSERT_EQ(r.string_value(), std::string_view("count"));
    ASSERT_EQ(r.next(), JsonReader::Token::Number);
    ASSERT_EQ(r.integer_value(), i64(3));

    ASSERT_EQ(r.next(), JsonReader::Token::ObjectEnd);
    ASSERT_EQ(r.next(), JsonReader::Token::End);
    return true;
}
