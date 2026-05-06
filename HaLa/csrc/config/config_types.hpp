#pragma once

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <variant>
#include <optional>
#include <functional>
#include <stdexcept>

namespace hala {
namespace config {

// Configuration value types
using ConfigValue = std::variant<
    bool,
    int64_t,
    double,
    std::string,
    std::vector<bool>,
    std::vector<int64_t>,
    std::vector<double>,
    std::vector<std::string>
>;

// Parameter type enumeration
enum class ParamType {
    BOOL,
    INT,
    FLOAT,
    STRING,
    BOOL_ARRAY,
    INT_ARRAY,
    FLOAT_ARRAY,
    STRING_ARRAY
};

// Configuration level
enum class ConfigLevel {
    GLOBAL,      // System-wide configuration
    USER,        // User-specific configuration
    PROJECT,     // Project-specific configuration
    RUNTIME      // Runtime overrides
};

// Parameter constraints
struct ParamConstraints {
    std::optional<int64_t> min_int;
    std::optional<int64_t> max_int;
    std::optional<double> min_float;
    std::optional<double> max_float;
    std::optional<size_t> min_length;
    std::optional<size_t> max_length;
    std::vector<std::string> allowed_values;
    std::function<bool(const ConfigValue&)> custom_validator;
};

// Parameter metadata
struct ParamMetadata {
    std::string name;
    std::string description;
    ParamType type;
    ConfigValue default_value;
    ParamConstraints constraints;
    std::vector<std::string> dependencies;  // Other parameters this depends on
    bool required = false;
    bool hidden = false;  // Hidden from documentation
    std::string category;  // For grouping parameters
    std::string version;   // Version when parameter was added
};

// Configuration source
enum class ConfigSource {
    DEFAULT,
    FILE_JSON,
    FILE_YAML,
    FILE_INI,
    COMMAND_LINE,
    ENVIRONMENT,
    RUNTIME
};

// Configuration entry with metadata
struct ConfigEntry {
    ConfigValue value;
    ConfigSource source;
    ConfigLevel level;
    std::string file_path;  // If from file
    bool is_modified = false;
};

// Configuration error types
class ConfigException : public std::runtime_error {
public:
    explicit ConfigException(const std::string& msg) : std::runtime_error(msg) {}
};

class ParseException : public ConfigException {
public:
    explicit ParseException(const std::string& msg) : ConfigException(msg) {}
};

class ValidationException : public ConfigException {
public:
    explicit ValidationException(const std::string& msg) : ConfigException(msg) {}
};

class DependencyException : public ConfigException {
public:
    explicit DependencyException(const std::string& msg) : ConfigException(msg) {}
};

// Configuration change callback
using ConfigChangeCallback = std::function<void(const std::string& key, const ConfigValue& old_value, const ConfigValue& new_value)>;

// Configuration version info
struct ConfigVersion {
    int major = 1;
    int minor = 0;
    int patch = 0;

    std::string to_string() const {
        return std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
    }

    bool operator<(const ConfigVersion& other) const {
        if (major != other.major) return major < other.major;
        if (minor != other.minor) return minor < other.minor;
        return patch < other.patch;
    }

    bool operator==(const ConfigVersion& other) const {
        return major == other.major && minor == other.minor && patch == other.patch;
    }
};

} // namespace config
} // namespace hala
