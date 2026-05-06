#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>

namespace hola {

struct PluginInfo {
    std::string identifier;         // unique plugin ID e.g. "com.vendor.blur"
    std::string name;               // display name
    std::string group;              // plugin group/category
    std::string version;
    std::string vendor;
    std::string description;
    std::string file_path;          // path to .ofx bundle

    // Capabilities
    bool supports_tiles = false;
    bool supports_multi_resolution = false;
    bool supports_temporal_access = false;
    bool is_generator = false;      // no input required
    bool is_transition = false;     // two inputs

    // Supported pixel depths
    bool supports_byte = false;     // 8-bit
    bool supports_short = false;    // 16-bit
    bool supports_float = false;    // 32-bit float

    // Supported contexts
    bool context_filter = false;
    bool context_general = false;
    bool context_generator = false;
    bool context_transition = false;
};

// Scan a directory for OFX plugins
Result<std::vector<PluginInfo>> scan_ofx_directory(std::string_view dir_path);

// Scan standard OFX plugin paths for the current platform
Result<std::vector<PluginInfo>> scan_standard_paths();

// Get standard OFX plugin directories for current platform
std::vector<std::string> get_ofx_plugin_paths();

// Validate a plugin bundle structure
Result<PluginInfo> validate_plugin_bundle(std::string_view bundle_path);

} // namespace hola
