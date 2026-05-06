// hola/core/json_reader.h - SAX-style JSON reader/tokenizer
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <vector>

namespace hola {

class JsonReader {
public:
    enum class Token {
        ObjectBegin, ObjectEnd,
        ArrayBegin, ArrayEnd,
        Key, String, Number, Bool, Null,
        End, Error
    };

    explicit JsonReader(std::string_view input);

    Token next();

    std::string_view string_value() const;
    f64 number_value() const;
    i64 integer_value() const;
    bool bool_value() const;

    Result<void> skip_value();

    bool has_error() const;
    std::string error_message() const;
    size_t error_offset() const;
    size_t current_offset() const;

private:
    void skip_whitespace();
    Token read_string();
    Token read_number();
    Token read_literal(std::string_view expected, Token tok);
    bool unescape_string();
    void set_error(std::string msg);

    std::string_view input_;
    size_t pos_ = 0;

    // Current token value storage
    std::string string_buf_;
    f64 number_ = 0.0;
    i64 integer_ = 0;
    bool bool_ = false;
    bool is_integer_ = false;

    // Error state
    bool error_ = false;
    std::string error_msg_;
    size_t error_pos_ = 0;

    // Context tracking for key vs string distinction
    enum class Expect { Value, KeyOrEnd, Comma, ColonValue };
    struct Frame { bool is_object; };
    std::vector<Frame> stack_;
    Expect expect_ = Expect::Value;
};

} // namespace hola
