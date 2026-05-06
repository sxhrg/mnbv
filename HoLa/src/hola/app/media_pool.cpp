// hola/app/media_pool.cpp - 媒体池管理实现
#include "hola/app/media_pool.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <cstring>

namespace fs = std::filesystem;

namespace hola {

// ============================================================================
// MediaItem
// ============================================================================

MediaItem::MediaItem() : uid_(s_next_uid_.fetch_add(1, std::memory_order_relaxed)) {}

MediaItem::MediaItem(const std::string& path)
    : uid_(s_next_uid_.fetch_add(1, std::memory_order_relaxed))
    , file_path_(path) {
    name_ = fs::path(path).stem().string();
    detect_type();
}

void MediaItem::detect_type() {
    std::string ext = fs::path(file_path_).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    if (ext == ".mp4" || ext == ".mov" || ext == ".avi" || ext == ".mkv" ||
        ext == ".mxf" || ext == ".r3d" || ext == ".braw" || ext == ".arri") {
        type_ = MediaType::Video;
    } else if (ext == ".wav" || ext == ".mp3" || ext == ".aac" || ext == ".flac" ||
               ext == ".aiff" || ext == ".ogg") {
        type_ = MediaType::Audio;
    } else if (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".tiff" ||
               ext == ".tif" || ext == ".exr" || ext == ".dpx" || ext == ".bmp") {
        type_ = MediaType::Image;
    } else if (ext == ".srt" || ext == ".ass" || ext == ".vtt") {
        type_ = MediaType::Subtitle;
    } else {
        type_ = MediaType::Other;
    }
}

bool MediaItem::probe() {
    if (!fs::exists(file_path_)) {
        online_ = false;
        return false;
    }

    online_ = true;
    file_size_ = static_cast<i64>(fs::file_size(file_path_));

    // 基本元数据（实际项目中由 FFmpeg 探测）
    if (type_ == MediaType::Video || type_ == MediaType::Image) {
        // 默认值，实际需要 FFmpeg 探测
        if (video_params_.width == 0) {
            video_params_.width = 1920;
            video_params_.height = 1080;
            video_params_.frame_rate = Rational(24, 1);
            video_params_.pixel_format = "yuv420p";
        }
    }
    if (type_ == MediaType::Audio || type_ == MediaType::Video) {
        if (audio_params_.sample_rate == 0) {
            audio_params_.sample_rate = 48000;
            audio_params_.channels = 2;
            audio_params_.sample_format = "f32";
        }
    }

    probed_ = true;
    return true;
}

void MediaItem::set_proxy_path(const std::string& path) {
    proxy_path_ = path;
    has_proxy_ = !path.empty() && fs::exists(path);
}

std::atomic<u64> MediaItem::s_next_uid_{1};

// ============================================================================
// MediaBin
// ============================================================================

MediaBin::MediaBin() : uid_(s_next_uid_.fetch_add(1, std::memory_order_relaxed)) {}

MediaBin::MediaBin(const std::string& name)
    : uid_(s_next_uid_.fetch_add(1, std::memory_order_relaxed))
    , name_(name) {}

void MediaBin::add_item(std::shared_ptr<MediaItem> item) {
    items_.push_back(std::move(item));
}

void MediaBin::remove_item(u64 uid) {
    items_.erase(std::remove_if(items_.begin(), items_.end(),
        [uid](const auto& item) { return item->uid() == uid; }), items_.end());
}

std::shared_ptr<MediaItem> MediaBin::find_item(u64 uid) const {
    for (auto& item : items_) {
        if (item->uid() == uid) return item;
    }
    return nullptr;
}

std::shared_ptr<MediaItem> MediaBin::find_by_name(const std::string& name) const {
    for (auto& item : items_) {
        if (item->name() == name) return item;
    }
    return nullptr;
}

MediaBin& MediaBin::add_sub_bin(const std::string& name) {
    sub_bins_.emplace_back(name);
    return sub_bins_.back();
}

void MediaBin::remove_sub_bin(i32 index) {
    if (index >= 0 && index < static_cast<i32>(sub_bins_.size()))
        sub_bins_.erase(sub_bins_.begin() + index);
}

MediaBin* MediaBin::find_sub_bin(const std::string& name) {
    for (auto& bin : sub_bins_) {
        if (bin.name() == name) return &bin;
    }
    return nullptr;
}

std::vector<std::shared_ptr<MediaItem>> MediaBin::all_items_recursive() const {
    std::vector<std::shared_ptr<MediaItem>> result = items_;
    for (auto& sub : sub_bins_) {
        auto sub_items = sub.all_items_recursive();
        result.insert(result.end(), sub_items.begin(), sub_items.end());
    }
    return result;
}

std::atomic<u64> MediaBin::s_next_uid_{1};

// ============================================================================
// MediaPool
// ============================================================================

MediaPool::MediaPool() : root_bin_("Root") {}
MediaPool::~MediaPool() = default;

std::shared_ptr<MediaItem> MediaPool::import_file(const std::string& path) {
    // 检查是否已导入
    auto existing = find_by_path(path);
    if (existing) return existing;

    auto item = std::make_shared<MediaItem>(path);
    item->probe();
    root_bin_.add_item(item);
    item_imported.emit(*item);
    return item;
}

std::vector<std::shared_ptr<MediaItem>> MediaPool::import_directory(
    const std::string& dir, bool recursive) {
    std::vector<std::shared_ptr<MediaItem>> result;

    if (!fs::exists(dir) || !fs::is_directory(dir)) return result;

    auto iterate = [&](auto& entry) {
        if (entry.is_regular_file()) {
            std::string ext = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            // 过滤已知媒体格式
            static const std::vector<std::string> media_exts = {
                ".mp4", ".mov", ".avi", ".mkv", ".mxf", ".r3d", ".braw",
                ".wav", ".mp3", ".aac", ".flac", ".aiff",
                ".jpg", ".jpeg", ".png", ".tiff", ".tif", ".exr", ".dpx",
                ".srt", ".ass", ".vtt"
            };
            bool is_media = std::find(media_exts.begin(), media_exts.end(), ext) != media_exts.end();
            if (is_media) {
                auto item = import_file(entry.path().string());
                if (item) result.push_back(item);
            }
        }
    };

    if (recursive) {
        for (auto& entry : fs::recursive_directory_iterator(dir)) iterate(entry);
    } else {
        for (auto& entry : fs::directory_iterator(dir)) iterate(entry);
    }
    return result;
}

void MediaPool::remove_item(u64 uid) {
    // 从所有 bin 中递归移除
    remove_from_bin(root_bin_, uid);
}

void MediaPool::remove_from_bin(MediaBin& bin, u64 uid) {
    bin.remove_item(uid);
    for (i32 i = 0; i < bin.sub_bin_count(); ++i) {
        remove_from_bin(bin.sub_bins()[i], uid);
    }
}

std::shared_ptr<MediaItem> MediaPool::find(u64 uid) const {
    return find_in_bin(root_bin_, uid);
}

std::shared_ptr<MediaItem> MediaPool::find_in_bin(const MediaBin& bin, u64 uid) const {
    auto item = bin.find_item(uid);
    if (item) return item;
    for (auto& sub : bin.sub_bins()) {
        item = find_in_bin(sub, uid);
        if (item) return item;
    }
    return nullptr;
}

std::shared_ptr<MediaItem> MediaPool::find_by_path(const std::string& path) const {
    auto all = root_bin_.all_items_recursive();
    for (auto& item : all) {
        if (item->file_path() == path) return item;
    }
    return nullptr;
}

std::shared_ptr<MediaItem> MediaPool::find_by_name(const std::string& name) const {
    auto all = root_bin_.all_items_recursive();
    for (auto& item : all) {
        if (item->name() == name) return item;
    }
    return nullptr;
}

std::vector<std::shared_ptr<MediaItem>> MediaPool::all_items() const {
    return root_bin_.all_items_recursive();
}

std::vector<std::shared_ptr<MediaItem>> MediaPool::items_of_type(MediaType type) const {
    auto all = root_bin_.all_items_recursive();
    std::vector<std::shared_ptr<MediaItem>> result;
    for (auto& item : all) {
        if (item->type() == type) result.push_back(item);
    }
    return result;
}

std::vector<std::shared_ptr<MediaItem>> MediaPool::search(const std::string& query) const {
    auto all = root_bin_.all_items_recursive();
    std::vector<std::shared_ptr<MediaItem>> result;
    std::string lower_query = query;
    std::transform(lower_query.begin(), lower_query.end(), lower_query.begin(), ::tolower);

    for (auto& item : all) {
        std::string lower_name = item->name();
        std::transform(lower_name.begin(), lower_name.end(), lower_name.begin(), ::tolower);
        if (lower_name.find(lower_query) != std::string::npos) {
            result.push_back(item);
        }
    }
    return result;
}

void MediaPool::relink_offline(const std::string& search_dir) {
    auto all = root_bin_.all_items_recursive();
    for (auto& item : all) {
        if (item->is_online()) continue;

        std::string filename = fs::path(item->file_path()).filename().string();
        // 在搜索目录中递归查找同名文件
        for (auto& entry : fs::recursive_directory_iterator(search_dir)) {
            if (entry.is_regular_file() && entry.path().filename().string() == filename) {
                item->set_file_path(entry.path().string());
                item->probe();
                if (item->is_online()) break;
            }
        }
    }
}

void MediaPool::generate_proxies(const std::string& proxy_dir, i32 proxy_width) {
    if (!fs::exists(proxy_dir)) fs::create_directories(proxy_dir);

    auto videos = items_of_type(MediaType::Video);
    for (auto& item : videos) {
        if (item->has_proxy()) continue;
        // 代理文件路径
        std::string proxy_name = std::to_string(item->uid()) + "_proxy.mp4";
        std::string proxy_path = (fs::path(proxy_dir) / proxy_name).string();
        // 实际生成需要 FFmpeg 编码，这里只设置路径
        item->set_proxy_path(proxy_path);
    }
}

void MediaPool::set_use_proxies(bool v) { use_proxies_ = v; }

i64 MediaPool::total_size() const {
    auto all = root_bin_.all_items_recursive();
    i64 total = 0;
    for (auto& item : all) total += item->file_size();
    return total;
}

i32 MediaPool::total_count() const {
    return static_cast<i32>(root_bin_.all_items_recursive().size());
}

} // namespace hola
