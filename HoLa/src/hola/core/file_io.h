// hola/core/file_io.h - basic file I/O utilities
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <string>
#include <string_view>
#include <vector>

namespace hola::io {

Result<std::string> read_text_file(std::string_view path);
Result<std::vector<u8>> read_binary_file(std::string_view path);
Result<void> write_text_file(std::string_view path, std::string_view content);
Result<void> write_binary_file(std::string_view path, const u8* data, size_t size);
Result<void> append_text_file(std::string_view path, std::string_view content);
Result<void> copy_file(std::string_view src, std::string_view dst);
Result<void> move_file(std::string_view src, std::string_view dst);
Result<void> remove_file(std::string_view path);

} // namespace hola::io
