// hola/core/json_writer.h - streaming JSON writer with safe string escaping
#pragma once

#include "hola/core/types.h"
#include <string>
#include <string_view>
#include <vector>

namespace hola {

class JsonWriter {
public:
    JsonWriter();

    void begin_object();
    void end_object();
    void begin_array();
    void end_array();

    void key(std::string_view k);

    void value_string(std::string_view v);
    void value_i64(i64 v);
    void value_f64(f64 v);
    void value_bool(bool v);
    void value_null();

    // Convenience: key + value in one call
    void write(std::string_view k, const char* v);
    void write(std::string_view k, std::string_view v);
    void write(std::string_view k, i64 v);
    void write(std::string_view k, f64 v);
    void write(std::string_view k, bool v);
    void write_null(std::string_view k);

    std::string to_string() const;
    void reset();

private:
    void write_separator();
    void write_escaped_string(std::string_view s);

    std::string buffer_;
    // Track state for comma insertion
    enum class Context { Root, Object, Array };
    struct Frame {
        Context ctx;
        i32 count; // number of items written in this frame
    };
    std::vector<Frame> stack_;
    bool expect_value_ = false; // true after key() is called
};

} // namespace hola
