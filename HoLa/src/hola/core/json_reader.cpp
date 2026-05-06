// hola/core/json_reader.cpp
#include "hola/core/json_reader.h"

#include <charconv>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace hola {

JsonReader::JsonReader(std::string_view input)
    : input_(input) {}

void JsonReader::skip_whitespace() {
    while (pos_ < input_.size()) {
        char c = input_[pos_];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            ++pos_;
        } else {
            break;
        }
    }
}

void JsonReader::set_error(std::string msg) {
    if (!error_) {
        error_ = true;
        error_msg_ = std::move(msg);
        error_pos_ = pos_;
    }
}

bool JsonReader::has_error() const { return error_; }
std::string JsonReader::error_message() const { return error_msg_; }
size_t JsonReader::error_offset() const { return error_pos_; }
size_t JsonReader::current_offset() const { return pos_; }

std::string_view JsonReader::string_value() const { return string_buf_; }
f64 JsonReader::number_value() const { return number_; }
i64 JsonReader::integer_value() const { return integer_; }
bool JsonReader::bool_value() const { return bool_; }

JsonReader::Token JsonReader::next() {
    if (error_) return Token::Error;

    skip_whitespace();

    if (pos_ >= input_.size()) {
        if (!stack_.empty()) {
            set_error("unexpected end of input");
            return Token::Error;
        }
        return Token::End;
    }

    char c = input_[pos_];

    // Handle comma expectations
    if (expect_ == Expect::Comma) {
        if (c == ',') {
            ++pos_;
            skip_whitespace();
            if (pos_ >= input_.size()) {
                set_error("unexpected end of input after comma");
                return Token::Error;
            }
            c = input_[pos_];
            if (!stack_.empty() && stack_.back().is_object) {
                expect_ = Expect::KeyOrEnd;
                // Fall through to read key
            } else {
                expect_ = Expect::Value;
                // Fall through to read value
            }
        } else if (c == '}') {
            if (stack_.empty() || !stack_.back().is_object) {
                set_error("unexpected '}'");
                return Token::Error;
            }
            stack_.pop_back();
            ++pos_;
            if (!stack_.empty()) {
                expect_ = Expect::Comma;
            } else {
                expect_ = Expect::Value;
            }
            return Token::ObjectEnd;
        } else if (c == ']') {
            if (stack_.empty() || stack_.back().is_object) {
                set_error("unexpected ']'");
                return Token::Error;
            }
            stack_.pop_back();
            ++pos_;
            if (!stack_.empty()) {
                expect_ = Expect::Comma;
            } else {
                expect_ = Expect::Value;
            }
            return Token::ArrayEnd;
        } else {
            set_error("expected ',' or closing bracket");
            return Token::Error;
        }
    }

    // Handle colon after key
    if (expect_ == Expect::ColonValue) {
        if (c != ':') {
            set_error("expected ':' after object key");
            return Token::Error;
        }
        ++pos_;
        skip_whitespace();
        if (pos_ >= input_.size()) {
            set_error("unexpected end of input after ':'");
            return Token::Error;
        }
        c = input_[pos_];
        expect_ = Expect::Value;
        // Fall through to read value
    }

    // Handle key-or-end in object context
    if (expect_ == Expect::KeyOrEnd) {
        if (c == '}') {
            if (stack_.empty() || !stack_.back().is_object) {
                set_error("unexpected '}'");
                return Token::Error;
            }
            stack_.pop_back();
            ++pos_;
            if (!stack_.empty()) {
                expect_ = Expect::Comma;
            } else {
                expect_ = Expect::Value;
            }
            return Token::ObjectEnd;
        }
        if (c != '"') {
            set_error("expected string key in object");
            return Token::Error;
        }
        Token tok = read_string();
        if (tok == Token::Error) return tok;
        expect_ = Expect::ColonValue;
        return Token::Key;
    }

    // Expect::Value - read a value
    switch (c) {
        case '{':
            ++pos_;
            stack_.push_back({true});
            expect_ = Expect::KeyOrEnd;
            return Token::ObjectBegin;
        case '[':
            ++pos_;
            stack_.push_back({false});
            expect_ = Expect::Value;
            return Token::ArrayBegin;
        case ']':
            // Empty array case
            if (!stack_.empty() && !stack_.back().is_object) {
                stack_.pop_back();
                ++pos_;
                if (!stack_.empty()) {
                    expect_ = Expect::Comma;
                } else {
                    expect_ = Expect::Value;
                }
                return Token::ArrayEnd;
            }
            set_error("unexpected ']'");
            return Token::Error;
        case '"': {
            Token tok = read_string();
            if (tok == Token::Error) return tok;
            if (!stack_.empty()) {
                expect_ = Expect::Comma;
            }
            return Token::String;
        }
        case 't':
            return read_literal("true", Token::Bool);
        case 'f':
            return read_literal("false", Token::Bool);
        case 'n':
            return read_literal("null", Token::Null);
        default:
            if (c == '-' || (c >= '0' && c <= '9')) {
                return read_number();
            }
            set_error(std::string("unexpected character '") + c + "'");
            return Token::Error;
    }
}

JsonReader::Token JsonReader::read_string() {
    if (pos_ >= input_.size() || input_[pos_] != '"') {
        set_error("expected '\"'");
        return Token::Error;
    }
    ++pos_; // skip opening quote

    string_buf_.clear();
    bool has_escape = false;

    while (pos_ < input_.size()) {
        char c = input_[pos_];
        if (c == '"') {
            ++pos_; // skip closing quote
            return Token::String; // token type adjusted by caller
        }
        if (c == '\\') {
            has_escape = true;
            ++pos_;
            if (pos_ >= input_.size()) {
                set_error("unexpected end of input in string escape");
                return Token::Error;
            }
            char esc = input_[pos_];
            switch (esc) {
                case '"':  string_buf_ += '"';  break;
                case '\\': string_buf_ += '\\'; break;
                case '/':  string_buf_ += '/';  break;
                case 'b':  string_buf_ += '\b'; break;
                case 'f':  string_buf_ += '\f'; break;
                case 'n':  string_buf_ += '\n'; break;
                case 'r':  string_buf_ += '\r'; break;
                case 't':  string_buf_ += '\t'; break;
                case 'u': {
                    if (pos_ + 4 >= input_.size()) {
                        set_error("incomplete \\uXXXX escape");
                        return Token::Error;
                    }
                    unsigned int cp = 0;
                    for (int i = 1; i <= 4; ++i) {
                        char h = input_[pos_ + i];
                        cp <<= 4;
                        if (h >= '0' && h <= '9') cp |= (h - '0');
                        else if (h >= 'a' && h <= 'f') cp |= (h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') cp |= (h - 'A' + 10);
                        else {
                            set_error("invalid hex digit in \\uXXXX escape");
                            return Token::Error;
                        }
                    }
                    pos_ += 4; // skip the 4 hex digits
                    // Encode as UTF-8
                    if (cp < 0x80) {
                        string_buf_ += static_cast<char>(cp);
                    } else if (cp < 0x800) {
                        string_buf_ += static_cast<char>(0xC0 | (cp >> 6));
                        string_buf_ += static_cast<char>(0x80 | (cp & 0x3F));
                    } else {
                        string_buf_ += static_cast<char>(0xE0 | (cp >> 12));
                        string_buf_ += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                        string_buf_ += static_cast<char>(0x80 | (cp & 0x3F));
                    }
                    break;
                }
                default:
                    set_error(std::string("invalid escape character '\\") + esc + "'");
                    return Token::Error;
            }
        } else {
            string_buf_ += c;
        }
        ++pos_;
    }

    set_error("unterminated string");
    return Token::Error;
}

JsonReader::Token JsonReader::read_number() {
    size_t start = pos_;
    bool has_dot = false;
    bool has_exp = false;

    // Optional minus
    if (pos_ < input_.size() && input_[pos_] == '-') {
        ++pos_;
    }

    // Leading digits
    if (pos_ >= input_.size() || input_[pos_] < '0' || input_[pos_] > '9') {
        set_error("invalid number");
        return Token::Error;
    }

    // Check for leading zero
    if (input_[pos_] == '0') {
        ++pos_;
        // After a leading zero, next must not be a digit
    } else {
        while (pos_ < input_.size() && input_[pos_] >= '0' && input_[pos_] <= '9') {
            ++pos_;
        }
    }

    // Optional fraction
    if (pos_ < input_.size() && input_[pos_] == '.') {
        has_dot = true;
        ++pos_;
        if (pos_ >= input_.size() || input_[pos_] < '0' || input_[pos_] > '9') {
            set_error("invalid number: expected digit after '.'");
            return Token::Error;
        }
        while (pos_ < input_.size() && input_[pos_] >= '0' && input_[pos_] <= '9') {
            ++pos_;
        }
    }

    // Optional exponent
    if (pos_ < input_.size() && (input_[pos_] == 'e' || input_[pos_] == 'E')) {
        has_exp = true;
        ++pos_;
        if (pos_ < input_.size() && (input_[pos_] == '+' || input_[pos_] == '-')) {
            ++pos_;
        }
        if (pos_ >= input_.size() || input_[pos_] < '0' || input_[pos_] > '9') {
            set_error("invalid number: expected digit in exponent");
            return Token::Error;
        }
        while (pos_ < input_.size() && input_[pos_] >= '0' && input_[pos_] <= '9') {
            ++pos_;
        }
    }

    std::string_view num_str = input_.substr(start, pos_ - start);

    is_integer_ = !has_dot && !has_exp;

    if (is_integer_) {
        // Try to parse as i64
        auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), integer_);
        if (ec != std::errc{}) {
            // Overflow or other error - fall back to float
            is_integer_ = false;
        } else {
            number_ = static_cast<f64>(integer_);
        }
    }

    if (!is_integer_) {
        // Parse as double
        // std::from_chars for double may not be available on all compilers,
        // use strtod as fallback
        std::string tmp(num_str);
        char* end = nullptr;
        number_ = std::strtod(tmp.c_str(), &end);
        if (end != tmp.c_str() + tmp.size()) {
            set_error("invalid number format");
            return Token::Error;
        }
        integer_ = static_cast<i64>(number_);
    }

    if (!stack_.empty()) {
        expect_ = Expect::Comma;
    }
    return Token::Number;
}

JsonReader::Token JsonReader::read_literal(std::string_view expected, Token tok) {
    if (pos_ + expected.size() > input_.size()) {
        set_error(std::string("unexpected end of input, expected '") + std::string(expected) + "'");
        return Token::Error;
    }

    if (input_.substr(pos_, expected.size()) != expected) {
        set_error(std::string("expected '") + std::string(expected) + "'");
        return Token::Error;
    }

    pos_ += expected.size();

    if (tok == Token::Bool) {
        bool_ = (expected == "true");
    }

    if (!stack_.empty()) {
        expect_ = Expect::Comma;
    }
    return tok;
}

Result<void> JsonReader::skip_value() {
    if (error_) {
        return Status::parse_error(error_msg_, "json");
    }

    // The current token has already been consumed by next().
    // We need to skip composite values (objects/arrays) by reading until balanced.
    // For primitives, the value is already consumed, so just return.

    // We'll use a depth counter approach: call next() repeatedly.
    // But we need to know what the *last* token was. Since skip_value is called
    // after next(), we check what we need to skip based on context.
    // Actually, the caller should call skip_value() right after getting
    // ObjectBegin or ArrayBegin to skip the entire composite.

    // Count nesting depth. We start at 1 because we're inside the composite.
    i32 depth = 1;
    while (depth > 0) {
        Token tok = next();
        switch (tok) {
            case Token::ObjectBegin:
            case Token::ArrayBegin:
                ++depth;
                break;
            case Token::ObjectEnd:
            case Token::ArrayEnd:
                --depth;
                break;
            case Token::Error:
                return Status::parse_error(error_msg_, "json");
            case Token::End:
                return Status::parse_error("unexpected end while skipping value", "json");
            default:
                break;
        }
    }
    return {};
}

} // namespace hola
