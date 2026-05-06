// hola/core/json_writer.cpp
#include "hola/core/json_writer.h"

#include <cstdio>

namespace hola {

JsonWriter::JsonWriter() {
    stack_.push_back({Context::Root, 0});
}

void JsonWriter::begin_object() {
    if (!expect_value_) {
        write_separator();
    }
    buffer_ += '{';
    stack_.push_back({Context::Object, 0});
    expect_value_ = false;
}

void JsonWriter::end_object() {
    if (stack_.size() > 1 && stack_.back().ctx == Context::Object) {
        stack_.pop_back();
    }
    buffer_ += '}';
    if (!stack_.empty()) {
        stack_.back().count++;
    }
    expect_value_ = false;
}

void JsonWriter::begin_array() {
    if (!expect_value_) {
        write_separator();
    }
    buffer_ += '[';
    stack_.push_back({Context::Array, 0});
    expect_value_ = false;
}

void JsonWriter::end_array() {
    if (stack_.size() > 1 && stack_.back().ctx == Context::Array) {
        stack_.pop_back();
    }
    buffer_ += ']';
    if (!stack_.empty()) {
        stack_.back().count++;
    }
    expect_value_ = false;
}

void JsonWriter::key(std::string_view k) {
    write_separator();
    write_escaped_string(k);
    buffer_ += ':';
    expect_value_ = true;
}

void JsonWriter::value_string(std::string_view v) {
    if (!expect_value_) {
        write_separator();
    }
    write_escaped_string(v);
    if (!stack_.empty()) {
        stack_.back().count++;
    }
    expect_value_ = false;
}

void JsonWriter::value_i64(i64 v) {
    if (!expect_value_) {
        write_separator();
    }
    buffer_ += std::to_string(v);
    if (!stack_.empty()) {
        stack_.back().count++;
    }
    expect_value_ = false;
}

void JsonWriter::value_f64(f64 v) {
    if (!expect_value_) {
        write_separator();
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.17g", v);
    buffer_ += buf;
    if (!stack_.empty()) {
        stack_.back().count++;
    }
    expect_value_ = false;
}

void JsonWriter::value_bool(bool v) {
    if (!expect_value_) {
        write_separator();
    }
    buffer_ += v ? "true" : "false";
    if (!stack_.empty()) {
        stack_.back().count++;
    }
    expect_value_ = false;
}

void JsonWriter::value_null() {
    if (!expect_value_) {
        write_separator();
    }
    buffer_ += "null";
    if (!stack_.empty()) {
        stack_.back().count++;
    }
    expect_value_ = false;
}

void JsonWriter::write(std::string_view k, std::string_view v) {
    key(k);
    value_string(v);
}

void JsonWriter::write(std::string_view k, const char* v) {
    key(k);
    if (v == nullptr) {
        value_null();
        return;
    }
    value_string(v);
}

void JsonWriter::write(std::string_view k, i64 v) {
    key(k);
    value_i64(v);
}

void JsonWriter::write(std::string_view k, f64 v) {
    key(k);
    value_f64(v);
}

void JsonWriter::write(std::string_view k, bool v) {
    key(k);
    value_bool(v);
}

void JsonWriter::write_null(std::string_view k) {
    key(k);
    value_null();
}

std::string JsonWriter::to_string() const {
    return buffer_;
}

void JsonWriter::reset() {
    buffer_.clear();
    stack_.clear();
    stack_.push_back({Context::Root, 0});
    expect_value_ = false;
}

void JsonWriter::write_separator() {
    if (!stack_.empty() && stack_.back().count > 0) {
        buffer_ += ',';
    }
}

void JsonWriter::write_escaped_string(std::string_view s) {
    buffer_ += '"';
    for (char c : s) {
        switch (c) {
            case '\\': buffer_ += "\\\\"; break;
            case '"':  buffer_ += "\\\""; break;
            case '\n': buffer_ += "\\n";  break;
            case '\r': buffer_ += "\\r";  break;
            case '\t': buffer_ += "\\t";  break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x",
                                  static_cast<unsigned int>(static_cast<unsigned char>(c)));
                    buffer_ += buf;
                } else {
                    buffer_ += c;
                }
                break;
        }
    }
    buffer_ += '"';
}

} // namespace hola
