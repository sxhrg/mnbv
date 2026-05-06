// hola/core/file_io.cpp
#include "hola/core/file_io.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

namespace hola::io {

Result<std::string> read_text_file(std::string_view path) {
    std::string p(path);
    std::ifstream f(p, std::ios::in);
    if (!f.is_open()) {
        return Status::io_error("Failed to open file for reading: " + p);
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    if (f.bad()) {
        return Status::io_error("Error reading file: " + p);
    }
    return ss.str();
}

Result<std::vector<u8>> read_binary_file(std::string_view path) {
    std::string p(path);
    std::ifstream f(p, std::ios::in | std::ios::binary | std::ios::ate);
    if (!f.is_open()) {
        return Status::io_error("Failed to open file for reading: " + p);
    }
    auto size = f.tellg();
    f.seekg(0, std::ios::beg);
    std::vector<u8> data(static_cast<size_t>(size));
    if (size > 0) {
        f.read(reinterpret_cast<char*>(data.data()), size);
        if (f.bad()) {
            return Status::io_error("Error reading file: " + p);
        }
    }
    return data;
}

Result<void> write_text_file(std::string_view path, std::string_view content) {
    std::string p(path);
    std::ofstream f(p, std::ios::out | std::ios::trunc);
    if (!f.is_open()) {
        return Status::io_error("Failed to open file for writing: " + p);
    }
    f.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (f.bad()) {
        return Status::io_error("Error writing file: " + p);
    }
    return {};
}

Result<void> write_binary_file(std::string_view path, const u8* data, size_t size) {
    std::string p(path);
    std::ofstream f(p, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!f.is_open()) {
        return Status::io_error("Failed to open file for writing: " + p);
    }
    if (size > 0) {
        f.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
        if (f.bad()) {
            return Status::io_error("Error writing file: " + p);
        }
    }
    return {};
}

Result<void> append_text_file(std::string_view path, std::string_view content) {
    std::string p(path);
    std::ofstream f(p, std::ios::out | std::ios::app);
    if (!f.is_open()) {
        return Status::io_error("Failed to open file for appending: " + p);
    }
    f.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (f.bad()) {
        return Status::io_error("Error appending to file: " + p);
    }
    return {};
}

Result<void> copy_file(std::string_view src, std::string_view dst) {
    auto data = read_binary_file(src);
    if (!data.ok()) return data.error();
    const auto& bytes = data.value();
    return write_binary_file(dst, bytes.data(), bytes.size());
}

Result<void> move_file(std::string_view src, std::string_view dst) {
    std::string s(src), d(dst);
    if (std::rename(s.c_str(), d.c_str()) != 0) {
        // Fallback: copy + remove
        HOLA_TRY(copy_file(src, dst));
        HOLA_TRY(remove_file(src));
    }
    return {};
}

Result<void> remove_file(std::string_view path) {
    std::string p(path);
    if (std::remove(p.c_str()) != 0) {
        return Status::io_error("Failed to remove file: " + p);
    }
    return {};
}

} // namespace hola::io
