// hola/core/config.h - hierarchical configuration system
// Supports layered config: defaults -> system -> user -> project
// Uses JSON files as storage format
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>
#include <optional>
#include <mutex>

namespace hola {

class Config {
public:
    // Value types supported in config
    using Value = std::variant<std::monostate, bool, i64, f64, std::string>;

    Config() = default;

    // Load config from a JSON file and replace the target layer with the parsed keys
    enum class Layer { Defaults = 0, System = 1, User = 2, Project = 3 };
    Result<void> load_file(std::string_view path, Layer layer = Layer::User);

    // Save current effective config to a JSON file
    Result<void> save_file(std::string_view path) const;

    // Set a value at a specific layer (default: Project layer)
    void set(std::string_view key, Value value, Layer layer = Layer::Project);

    // Get a value (highest layer wins)
    Value get(std::string_view key) const;

    // Typed getters with defaults
    bool get_bool(std::string_view key, bool default_val = false) const;
    i64 get_i64(std::string_view key, i64 default_val = 0) const;
    f64 get_f64(std::string_view key, f64 default_val = 0.0) const;
    std::string get_string(std::string_view key, std::string_view default_val = "") const;

    // Check if a key exists in any layer
    bool has(std::string_view key) const;

    // Remove a key from a specific layer
    void remove(std::string_view key, Layer layer = Layer::Project);

    // Clear all values in a specific layer
    void clear_layer(Layer layer);

    // Clear everything
    void clear();

    // Get all keys across all layers
    std::vector<std::string> keys() const;

    // Get the layer where a key is defined (highest priority)
    std::optional<Layer> defined_in(std::string_view key) const;

private:
    static constexpr i32 NUM_LAYERS = 4;

    struct LayerData {
        std::unordered_map<std::string, Value> values;
    };

    LayerData layers_[NUM_LAYERS];
    mutable std::mutex mutex_;

    // Find the highest-priority layer that has this key
    const Value* resolve(std::string_view key) const;

    // Collect all unique keys (caller must hold mutex_)
    std::vector<std::string> keys_unlocked() const;
};

} // namespace hola
