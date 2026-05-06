// hola/core/path_utils.h - filesystem path utilities
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>

namespace hola::path {

// Normalize path separators (forward slashes on all platforms)
std::string normalize(std::string_view p);

// Convert to native path separators (backslash on Windows)
std::string to_native(std::string_view p);

// Join two path components
std::string join(std::string_view base, std::string_view child);

// Extract components
std::string_view filename(std::string_view p);
std::string_view stem(std::string_view p);
std::string_view extension(std::string_view p);
std::string_view parent(std::string_view p);

// Queries
bool is_absolute(std::string_view p);
bool exists(std::string_view p);
bool is_directory(std::string_view p);
bool is_file(std::string_view p);

// File size (returns -1 on error)
i64 file_size(std::string_view p);

// Create directory (and parents)
Result<void> create_directories(std::string_view p);

} // namespace hola::path
