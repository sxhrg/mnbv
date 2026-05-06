// hola/ofx/plugin_scanner.cpp - Plugin discovery and scanning
#include "hola/ofx/plugin_scanner.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>

namespace hola {

namespace fs = std::filesystem;

// Simple JSON value extraction helpers (no external dependency)
namespace {

std::string extract_json_string(const std::string& json, const std::string& key) {
    std::string search = "\"" + key + "\"";
    auto pos = json.find(search);
    if (pos == std::string::npos) return {};

    // Find the colon after the key
    pos = json.find(':', pos + search.size());
    if (pos == std::string::npos) return {};

    // Find the opening quote of the value
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return {};

    auto end = json.find('"', pos + 1);
    if (end == std::string::npos) return {};

    return json.substr(pos + 1, end - pos - 1);
}

bool extract_json_bool(const std::string& json, const std::string& key, bool default_val = false) {
    std::string search = "\"" + key + "\"";
    auto pos = json.find(search);
    if (pos == std::string::npos) return default_val;

    pos = json.find(':', pos + search.size());
    if (pos == std::string::npos) return default_val;

    // Skip whitespace
    pos++;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) pos++;

    if (pos < json.size() && json[pos] == 't') return true;
    if (pos < json.size() && json[pos] == 'f') return false;
    return default_val;
}

// Read entire file into string
std::string read_file_contents(const fs::path& path) {
    std::ifstream ifs(path, std::ios::in | std::ios::binary);
    if (!ifs) return {};
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return ss.str();
}

// Determine the platform-specific binary subdirectory within an OFX bundle
std::string get_platform_subdir() {
#if defined(_WIN32)
#  if defined(_M_X64) || defined(__x86_64__)
    return "Win64";
#  else
    return "Win32";
#  endif
#elif defined(__APPLE__)
    return "MacOS";
#elif defined(__linux__)
#  if defined(__x86_64__)
    return "Linux-x86-64";
#  elif defined(__aarch64__)
    return "Linux-arm-64";
#  else
    return "Linux-x86";
#  endif
#else
    return "Unknown";
#endif
}

// Extract a display name from a bundle path (e.g. "MyBlur.ofx" -> "MyBlur")
std::string name_from_bundle(const fs::path& bundle_path) {
    std::string stem = bundle_path.stem().string();
    return stem;
}

PluginInfo parse_sidecar_json(const std::string& json, const fs::path& bundle_path) {
    PluginInfo info;
    info.file_path = bundle_path.string();

    info.identifier = extract_json_string(json, "identifier");
    info.name = extract_json_string(json, "name");
    info.group = extract_json_string(json, "group");
    info.version = extract_json_string(json, "version");
    info.vendor = extract_json_string(json, "vendor");
    info.description = extract_json_string(json, "description");

    info.supports_tiles = extract_json_bool(json, "supports_tiles");
    info.supports_multi_resolution = extract_json_bool(json, "supports_multi_resolution");
    info.supports_temporal_access = extract_json_bool(json, "supports_temporal_access");
    info.is_generator = extract_json_bool(json, "is_generator");
    info.is_transition = extract_json_bool(json, "is_transition");

    info.supports_byte = extract_json_bool(json, "supports_byte", true);
    info.supports_short = extract_json_bool(json, "supports_short");
    info.supports_float = extract_json_bool(json, "supports_float");

    info.context_filter = extract_json_bool(json, "context_filter", true);
    info.context_general = extract_json_bool(json, "context_general");
    info.context_generator = extract_json_bool(json, "context_generator");
    info.context_transition = extract_json_bool(json, "context_transition");

    // Fill in defaults if identifier/name are missing
    if (info.identifier.empty()) {
        info.identifier = "com.unknown." + name_from_bundle(bundle_path);
    }
    if (info.name.empty()) {
        info.name = name_from_bundle(bundle_path);
    }

    return info;
}

} // anonymous namespace

std::vector<std::string> get_ofx_plugin_paths() {
    std::vector<std::string> paths;

#if defined(_WIN32)
    paths.push_back("C:/Program Files/Common Files/OFX/Plugins");
    // User-local path via APPDATA
    if (const char* appdata = std::getenv("APPDATA")) {
        paths.push_back(std::string(appdata) + "/OFX/Plugins");
    }
#elif defined(__APPLE__)
    paths.push_back("/Library/OFX/Plugins");
    if (const char* home = std::getenv("HOME")) {
        paths.push_back(std::string(home) + "/Library/OFX/Plugins");
    }
#else
    paths.push_back("/usr/OFX/Plugins");
    if (const char* home = std::getenv("HOME")) {
        paths.push_back(std::string(home) + "/.OFX/Plugins");
    }
#endif

    return paths;
}

Result<PluginInfo> validate_plugin_bundle(std::string_view bundle_path) {
    fs::path bp(bundle_path);

    // Must exist and be a directory
    std::error_code ec;
    if (!fs::exists(bp, ec) || !fs::is_directory(bp, ec)) {
        return Status::not_found(
            "Bundle path does not exist or is not a directory: " + std::string(bundle_path), "ofx");
    }

    // Must end with .ofx
    std::string ext = bp.extension().string();
    if (ext != ".ofx") {
        return Status::invalid_argument(
            "Bundle does not have .ofx extension: " + std::string(bundle_path), "ofx");
    }

    // Check for Contents/<platform>/ subdirectory
    std::string platform_dir = get_platform_subdir();
    fs::path contents_dir = bp / "Contents" / platform_dir;

    bool has_binary = false;
    if (fs::exists(contents_dir, ec) && fs::is_directory(contents_dir, ec)) {
        for (auto& entry : fs::directory_iterator(contents_dir, ec)) {
            if (entry.is_regular_file()) {
                auto e = entry.path().extension().string();
                if (e == ".ofx" || e == ".dll" || e == ".so" || e == ".dylib") {
                    has_binary = true;
                    break;
                }
            }
        }
    }

    // Try to read JSON sidecar: <bundle>.json (next to the bundle) or inside the bundle
    fs::path sidecar_outside = fs::path(std::string(bundle_path) + ".json");
    fs::path sidecar_inside = bp / "Contents" / "plugin.json";

    std::string json;
    if (fs::exists(sidecar_outside, ec)) {
        json = read_file_contents(sidecar_outside);
    } else if (fs::exists(sidecar_inside, ec)) {
        json = read_file_contents(sidecar_inside);
    }

    PluginInfo info;
    if (!json.empty()) {
        info = parse_sidecar_json(json, bp);
    } else {
        // Derive minimal info from the bundle path itself
        info.file_path = bp.string();
        info.name = name_from_bundle(bp);
        info.identifier = "com.unknown." + info.name;
        info.supports_byte = true;
        info.context_filter = true;
    }

    if (!has_binary) {
        // Still return the info but note it in description
        if (info.description.empty()) {
            info.description = "No platform binary found for " + platform_dir;
        }
    }

    return info;
}

Result<std::vector<PluginInfo>> scan_ofx_directory(std::string_view dir_path) {
    fs::path dp(dir_path);
    std::error_code ec;

    if (!fs::exists(dp, ec)) {
        // Not an error -- just return empty list for non-existent directories
        return std::vector<PluginInfo>{};
    }

    if (!fs::is_directory(dp, ec)) {
        return Status::invalid_argument(
            "Path is not a directory: " + std::string(dir_path), "ofx");
    }

    std::vector<PluginInfo> results;

    // Recursively find directories ending in .ofx
    for (auto& entry : fs::recursive_directory_iterator(dp, fs::directory_options::skip_permission_denied, ec)) {
        if (!entry.is_directory(ec)) continue;

        std::string ext = entry.path().extension().string();
        if (ext != ".ofx") continue;

        auto result = validate_plugin_bundle(entry.path().string());
        if (result.ok()) {
            results.push_back(std::move(result.value()));
        }
        // Skip invalid bundles silently
    }

    return results;
}

Result<std::vector<PluginInfo>> scan_standard_paths() {
    std::vector<PluginInfo> all_plugins;

    for (auto& path : get_ofx_plugin_paths()) {
        auto result = scan_ofx_directory(path);
        if (result.ok()) {
            auto& plugins = result.value();
            all_plugins.insert(all_plugins.end(),
                               std::make_move_iterator(plugins.begin()),
                               std::make_move_iterator(plugins.end()));
        }
    }

    return all_plugins;
}

} // namespace hola
