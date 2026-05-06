// hola/app/project_manager.cpp - Project management implementation
#include "hola/app/project_manager.h"
#include <filesystem>
#include <fstream>
#include <chrono>
#include <algorithm>
#include <sstream>

namespace fs = std::filesystem;

namespace hola {

// ============================================================================
// ProjectManager
// ============================================================================

Result<void> ProjectManager::create_project(const ProjectSettings& settings) {
    // Close any existing project first
    if (project_open_) {
        HOLA_TRY(close_project());
    }

    settings_ = settings;

    // Create directories if specified and non-empty
    auto ensure_dir = [](const std::string& dir) -> Result<void> {
        if (dir.empty()) return {};
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec) {
            return Status::io_error(
                "Failed to create directory '" + dir + "': " + ec.message(),
                "project_manager.create");
        }
        return {};
    };

    HOLA_TRY(ensure_dir(settings_.working_dir));
    HOLA_TRY(ensure_dir(settings_.proxy_dir));
    HOLA_TRY(ensure_dir(settings_.cache_dir));

    project_open_ = true;
    modified_ = false;
    assets_.clear();

    // If working_dir is set, derive a default project path
    if (!settings_.working_dir.empty()) {
        project_path_ = (fs::path(settings_.working_dir) /
                         (settings_.name + ".hola")).string();
    } else {
        project_path_.clear();
    }

    return {};
}

Result<void> ProjectManager::open_project(std::string_view path) {
    if (path.empty()) {
        return Status::invalid_argument("Project path is empty", "project_manager.open");
    }

    std::string path_str(path);
    if (!fs::exists(path_str)) {
        return Status::not_found(
            "Project file not found: " + path_str, "project_manager.open");
    }

    if (project_open_) {
        HOLA_TRY(close_project());
    }

    HOLA_TRY(read_project_file(path));

    project_path_ = path_str;
    project_open_ = true;
    modified_ = false;

    auto now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    last_save_time_ = now;

    // Add to recent projects
    add_recent(settings_.name, path);

    return {};
}

Result<void> ProjectManager::save_project() {
    if (!project_open_) {
        return Status::failed_precondition(
            "No project is open", "project_manager.save");
    }
    if (project_path_.empty()) {
        return Status::failed_precondition(
            "Project has no save path", "project_manager.save");
    }

    HOLA_TRY(write_project_file(project_path_));

    modified_ = false;
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    last_save_time_ = now;

    return {};
}

Result<void> ProjectManager::save_project_as(std::string_view path) {
    if (!project_open_) {
        return Status::failed_precondition(
            "No project is open", "project_manager.save_as");
    }
    if (path.empty()) {
        return Status::invalid_argument(
            "Save path is empty", "project_manager.save_as");
    }

    HOLA_TRY(write_project_file(path));

    project_path_ = std::string(path);
    modified_ = false;
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    last_save_time_ = now;

    return {};
}

Result<void> ProjectManager::close_project() {
    if (!project_open_) {
        return {};
    }

    settings_ = ProjectSettings{};
    project_path_.clear();
    project_open_ = false;
    modified_ = false;
    assets_.clear();

    return {};
}

void ProjectManager::add_recent(std::string_view name, std::string_view path) {
    // Remove existing entry with same path
    recent_.erase(
        std::remove_if(recent_.begin(), recent_.end(),
            [&](const RecentProject& r) { return r.path == path; }),
        recent_.end());

    auto now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    RecentProject entry;
    entry.name = std::string(name);
    entry.path = std::string(path);
    entry.last_opened = now;

    // Insert at front (most recent first)
    recent_.insert(recent_.begin(), entry);

    // Keep at most 20 recent projects
    if (recent_.size() > 20) {
        recent_.resize(20);
    }
}

Result<void> ProjectManager::load_recent_list(std::string_view path) {
    std::string path_str(path);
    std::ifstream file(path_str);
    if (!file.is_open()) {
        return Status::io_error(
            "Failed to open recent list: " + path_str, "project_manager.load_recent");
    }

    std::stringstream ss;
    ss << file.rdbuf();
    std::string json = ss.str();
    file.close();

    recent_.clear();

    JsonReader reader(json);
    auto tok = reader.next();
    if (tok != JsonReader::Token::ArrayBegin) {
        return Status::parse_error("Expected array", "project_manager.load_recent");
    }

    while (true) {
        tok = reader.next();
        if (tok == JsonReader::Token::ArrayEnd) break;
        if (tok == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), "project_manager.load_recent");
        }
        if (tok != JsonReader::Token::ObjectBegin) continue;

        RecentProject entry;
        while (true) {
            tok = reader.next();
            if (tok == JsonReader::Token::ObjectEnd) break;
            if (tok == JsonReader::Token::Error) {
                return Status::parse_error(reader.error_message(), "project_manager.load_recent");
            }
            if (tok == JsonReader::Token::Key) {
                auto key = reader.string_value();
                tok = reader.next();
                if (key == "name" && tok == JsonReader::Token::String) {
                    entry.name = std::string(reader.string_value());
                } else if (key == "path" && tok == JsonReader::Token::String) {
                    entry.path = std::string(reader.string_value());
                } else if (key == "last_opened" && tok == JsonReader::Token::Number) {
                    entry.last_opened = reader.integer_value();
                } else {
                    reader.skip_value();
                }
            }
        }
        recent_.push_back(std::move(entry));
    }

    return {};
}

Result<void> ProjectManager::save_recent_list(std::string_view path) const {
    std::string path_str(path);
    std::ofstream file(path_str);
    if (!file.is_open()) {
        return Status::io_error(
            "Failed to open file for writing: " + path_str,
            "project_manager.save_recent");
    }

    JsonWriter jw;
    jw.begin_array();
    for (auto& r : recent_) {
        jw.begin_object();
        jw.write("name", std::string_view(r.name));
        jw.write("path", std::string_view(r.path));
        jw.write("last_opened", r.last_opened);
        jw.end_object();
    }
    jw.end_array();

    file << jw.to_string() << "\n";
    file.close();
    return {};
}

void ProjectManager::check_auto_save() {
    if (!project_open_ || !modified_ || project_path_.empty()) return;
    if (auto_save_interval_ <= 0) return;

    auto now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    if (now - last_save_time_ >= auto_save_interval_) {
        // Auto-save to a backup file
        std::string backup = project_path_ + ".autosave";
        write_project_file(backup);
        last_save_time_ = now;
    }
}

Result<void> ProjectManager::write_project_file(std::string_view path) {
    std::string path_str(path);
    std::ofstream file(path_str);
    if (!file.is_open()) {
        return Status::io_error(
            "Failed to open file for writing: " + path_str,
            "project_manager.write");
    }

    JsonWriter jw;
    jw.begin_object();

    // Project settings
    jw.write("name", std::string_view(settings_.name));
    jw.write("width", static_cast<i64>(settings_.width));
    jw.write("height", static_cast<i64>(settings_.height));

    jw.key("frame_rate");
    jw.begin_array();
    jw.value_i64(settings_.frame_rate.num());
    jw.value_i64(settings_.frame_rate.den());
    jw.end_array();

    jw.write("sample_rate", static_cast<i64>(settings_.sample_rate));
    jw.write("audio_channels", static_cast<i64>(settings_.audio_channels));
    jw.write("color_space", std::string_view(settings_.color_space));
    jw.write("working_dir", std::string_view(settings_.working_dir));
    jw.write("proxy_dir", std::string_view(settings_.proxy_dir));
    jw.write("cache_dir", std::string_view(settings_.cache_dir));

    // Asset count (assets are saved separately via AssetRegistry::save_to_json)
    jw.write("asset_count", static_cast<i64>(assets_.size()));

    jw.end_object();

    file << jw.to_string() << "\n";
    file.close();

    // Save assets alongside the project file
    if (assets_.size() > 0) {
        std::string assets_path = path_str + ".assets";
        auto r = assets_.save_to_json(assets_path);
        if (!r.ok()) return r;
    }

    return {};
}

Result<void> ProjectManager::read_project_file(std::string_view path) {
    std::string path_str(path);
    std::ifstream file(path_str);
    if (!file.is_open()) {
        return Status::io_error(
            "Failed to open project file: " + path_str,
            "project_manager.read");
    }

    std::stringstream ss;
    ss << file.rdbuf();
    std::string json = ss.str();
    file.close();

    settings_ = ProjectSettings{};
    assets_.clear();

    JsonReader reader(json);
    auto tok = reader.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected object", "project_manager.read");
    }

    while (true) {
        tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), "project_manager.read");
        }
        if (tok != JsonReader::Token::Key) continue;

        auto key = std::string(reader.string_value());
        tok = reader.next();

        if (key == "name" && tok == JsonReader::Token::String) {
            settings_.name = std::string(reader.string_value());
        } else if (key == "width" && tok == JsonReader::Token::Number) {
            settings_.width = static_cast<i32>(reader.integer_value());
        } else if (key == "height" && tok == JsonReader::Token::Number) {
            settings_.height = static_cast<i32>(reader.integer_value());
        } else if (key == "frame_rate" && tok == JsonReader::Token::ArrayBegin) {
            tok = reader.next();
            i64 num = reader.integer_value();
            tok = reader.next();
            i64 den = reader.integer_value();
            tok = reader.next(); // ArrayEnd
            settings_.frame_rate = Rational(num, den);
        } else if (key == "sample_rate" && tok == JsonReader::Token::Number) {
            settings_.sample_rate = static_cast<i32>(reader.integer_value());
        } else if (key == "audio_channels" && tok == JsonReader::Token::Number) {
            settings_.audio_channels = static_cast<i32>(reader.integer_value());
        } else if (key == "color_space" && tok == JsonReader::Token::String) {
            settings_.color_space = std::string(reader.string_value());
        } else if (key == "working_dir" && tok == JsonReader::Token::String) {
            settings_.working_dir = std::string(reader.string_value());
        } else if (key == "proxy_dir" && tok == JsonReader::Token::String) {
            settings_.proxy_dir = std::string(reader.string_value());
        } else if (key == "cache_dir" && tok == JsonReader::Token::String) {
            settings_.cache_dir = std::string(reader.string_value());
        } else {
            reader.skip_value();
        }
    }

    // Load assets if the file exists
    std::string assets_path = path_str + ".assets";
    if (fs::exists(assets_path)) {
        auto r = assets_.load_from_json(assets_path);
        // Non-fatal: project can exist without assets file
        (void)r;
    }

    return {};
}

} // namespace hola
