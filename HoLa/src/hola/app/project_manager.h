// hola/app/project_manager.h - Project management
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/stable_id.h"
#include "hola/core/config.h"
#include "hola/core/asset_id.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include <string>
#include <vector>
#include <memory>

namespace hola {

struct ProjectSettings {
    std::string name = "Untitled";
    i32 width = 1920;
    i32 height = 1080;
    Rational frame_rate = Rational(24, 1);
    i32 sample_rate = 48000;
    i32 audio_channels = 2;
    std::string color_space = "sRGB";
    std::string working_dir;        // project directory
    std::string proxy_dir;          // proxy media directory
    std::string cache_dir;          // render cache directory
};

struct RecentProject {
    std::string name;
    std::string path;
    i64 last_opened = 0;
};

class ProjectManager {
public:
    ProjectManager() = default;

    // Create new project
    Result<void> create_project(const ProjectSettings& settings);

    // Open existing project
    Result<void> open_project(std::string_view path);

    // Save current project
    Result<void> save_project();

    // Save as new location
    Result<void> save_project_as(std::string_view path);

    // Close current project
    Result<void> close_project();

    // Project state
    bool has_project() const { return project_open_; }
    bool is_modified() const { return modified_; }
    void mark_modified() { modified_ = true; }
    const ProjectSettings& settings() const { return settings_; }
    ProjectSettings& settings() { return settings_; }
    const std::string& project_path() const { return project_path_; }

    // Asset registry for this project
    AssetRegistry& assets() { return assets_; }
    const AssetRegistry& assets() const { return assets_; }

    // Recent projects
    void add_recent(std::string_view name, std::string_view path);
    const std::vector<RecentProject>& recent_projects() const { return recent_; }
    Result<void> load_recent_list(std::string_view path);
    Result<void> save_recent_list(std::string_view path) const;

    // Auto-save
    void set_auto_save_interval(i32 seconds) { auto_save_interval_ = seconds; }
    void check_auto_save();

private:
    ProjectSettings settings_;
    std::string project_path_;
    bool project_open_ = false;
    bool modified_ = false;
    AssetRegistry assets_;
    std::vector<RecentProject> recent_;
    i32 auto_save_interval_ = 300;  // 5 minutes
    i64 last_save_time_ = 0;

    Result<void> write_project_file(std::string_view path);
    Result<void> read_project_file(std::string_view path);
};

} // namespace hola
