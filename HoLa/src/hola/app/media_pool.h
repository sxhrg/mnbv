// hola/app/media_pool.h - 媒体池（素材管理）
// 对标 Premiere Pro 项目面板 / DaVinci Resolve 媒体池：
// - 导入/组织/搜索媒体素材
// - 元数据管理
// - 文件夹/Bin 组织
// - 代理链接
#pragma once

#include "hola/core/types.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include <vector>
#include <memory>
#include <string>
#include <atomic>
#include <filesystem>

namespace hola {

// ---- 媒体类型 ----
enum class MediaType : i32 {
    Unknown = 0,
    Video,
    Audio,
    Image,
    Subtitle,
    Other,
};

// ---- 视频参数 ----
struct MediaVideoParams {
    i32         width = 0;
    i32         height = 0;
    Rational    frame_rate;
    std::string pixel_format;
};

// ---- 音频参数 ----
struct MediaAudioParams {
    i32         sample_rate = 0;
    i32         channels = 0;
    std::string sample_format;
};

// ---- 媒体项 ----
class MediaItem {
public:
    MediaItem();
    explicit MediaItem(const std::string& path);

    u64 uid() const { return uid_; }

    // 文件信息
    const std::string& file_path() const { return file_path_; }
    void set_file_path(const std::string& path) { file_path_ = path; }
    const std::string& name() const { return name_; }
    void set_name(const std::string& n) { name_ = n; }

    MediaType type() const { return type_; }

    // 探测元数据
    bool probe();
    bool is_probed() const { return probed_; }

    // 在线状态
    bool is_online() const { return online_; }

    // 文件大小
    i64 file_size() const { return file_size_; }

    // 视频/音频参数
    const MediaVideoParams& video_params() const { return video_params_; }
    const MediaAudioParams& audio_params() const { return audio_params_; }

    // 代理
    bool has_proxy() const { return has_proxy_; }
    const std::string& proxy_path() const { return proxy_path_; }
    void set_proxy_path(const std::string& path);

private:
    void detect_type();

    u64             uid_;
    std::string     file_path_;
    std::string     name_;
    MediaType       type_ = MediaType::Unknown;
    bool            online_ = false;
    bool            probed_ = false;
    i64             file_size_ = 0;
    MediaVideoParams video_params_;
    MediaAudioParams audio_params_;
    std::string     proxy_path_;
    bool            has_proxy_ = false;

    static std::atomic<u64> s_next_uid_;
};

// ---- 媒体文件夹（Bin）----
class MediaBin {
public:
    MediaBin();
    explicit MediaBin(const std::string& name);

    u64 uid() const { return uid_; }
    const std::string& name() const { return name_; }
    void set_name(const std::string& n) { name_ = n; }

    // 媒体项管理
    void add_item(std::shared_ptr<MediaItem> item);
    void remove_item(u64 uid);
    std::shared_ptr<MediaItem> find_item(u64 uid) const;
    std::shared_ptr<MediaItem> find_by_name(const std::string& name) const;
    const std::vector<std::shared_ptr<MediaItem>>& items() const { return items_; }

    // 子文件夹
    MediaBin& add_sub_bin(const std::string& name);
    void remove_sub_bin(i32 index);
    MediaBin* find_sub_bin(const std::string& name);
    std::vector<MediaBin>& sub_bins() { return sub_bins_; }
    const std::vector<MediaBin>& sub_bins() const { return sub_bins_; }
    i32 sub_bin_count() const { return static_cast<i32>(sub_bins_.size()); }

    // 递归获取所有媒体项
    std::vector<std::shared_ptr<MediaItem>> all_items_recursive() const;

private:
    u64             uid_;
    std::string     name_;
    std::vector<std::shared_ptr<MediaItem>> items_;
    std::vector<MediaBin> sub_bins_;

    static std::atomic<u64> s_next_uid_;
};

// ---- 媒体池 ----
class MediaPool {
public:
    MediaPool();
    ~MediaPool();

    // 导入
    std::shared_ptr<MediaItem> import_file(const std::string& path);
    std::vector<std::shared_ptr<MediaItem>> import_directory(const std::string& dir, bool recursive = false);

    // 删除
    void remove_item(u64 uid);

    // 查找
    std::shared_ptr<MediaItem> find(u64 uid) const;
    std::shared_ptr<MediaItem> find_by_path(const std::string& path) const;
    std::shared_ptr<MediaItem> find_by_name(const std::string& name) const;

    // 所有媒体项
    std::vector<std::shared_ptr<MediaItem>> all_items() const;
    std::vector<std::shared_ptr<MediaItem>> items_of_type(MediaType type) const;

    // 搜索
    std::vector<std::shared_ptr<MediaItem>> search(const std::string& query) const;

    // 文件夹管理
    MediaBin& root_bin() { return root_bin_; }
    const MediaBin& root_bin() const { return root_bin_; }

    // 重新链接离线素材
    void relink_offline(const std::string& search_dir);

    // 代理
    void generate_proxies(const std::string& proxy_dir, i32 proxy_width = 960);
    void set_use_proxies(bool v);
    bool use_proxies() const { return use_proxies_; }

    // 统计
    i64 total_size() const;
    i32 total_count() const;

    // 信号
    Signal<const MediaItem&> item_imported;

private:
    void remove_from_bin(MediaBin& bin, u64 uid);
    std::shared_ptr<MediaItem> find_in_bin(const MediaBin& bin, u64 uid) const;

    MediaBin root_bin_;
    bool use_proxies_ = false;
};

} // namespace hola
