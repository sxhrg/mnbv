#ifndef HALA_MODEL_LOADER_H
#define HALA_MODEL_LOADER_H

#include <string>
#include <memory>
#include <unordered_map>
#include <functional>
#include "model_registry.h"

namespace hala {
namespace model_zoo {

// 模型缓存策略
enum class CacheStrategy {
    NO_CACHE,       // 不缓存
    LRU,            // 最近最少使用
    LFU,            // 最不经常使用
    FIFO            // 先进先出
};

// 模型加载配置
struct LoadConfig {
    std::string device = "cpu";
    bool use_cache = true;
    CacheStrategy cache_strategy = CacheStrategy::LRU;
    size_t max_cache_size = 5;
    bool lazy_load = false;
    bool quantize = false;
    int quantize_bits = 8;
    bool prune = false;
    float prune_ratio = 0.0f;
    std::unordered_map<std::string, std::string> custom_options;
};

// 模型缓存项
struct CacheEntry {
    std::shared_ptr<Model> model;
    size_t access_count;
    std::chrono::system_clock::time_point last_access;
    size_t size_bytes;
};

// 模型加载器
class ModelLoader {
public:
    ModelLoader();
    ~ModelLoader();

    // 加载模型
    std::shared_ptr<Model> load_model(const std::string& name,
                                     const std::string& version = "latest",
                                     const LoadConfig& config = LoadConfig());

    // 从文件加载
    std::shared_ptr<Model> load_from_file(const std::string& path,
                                         const std::string& format,
                                         const LoadConfig& config = LoadConfig());

    // 从URL下载并加载
    std::shared_ptr<Model> load_from_url(const std::string& url,
                                        const LoadConfig& config = LoadConfig());

    // 缓存管理
    void clear_cache();
    void remove_from_cache(const std::string& key);
    size_t get_cache_size() const;
    std::vector<std::string> list_cached_models() const;

    // 配置
    void set_cache_dir(const std::string& dir);
    void set_max_cache_size(size_t size);
    void set_cache_strategy(CacheStrategy strategy);

    // 预加载
    void preload_models(const std::vector<std::string>& model_names);

private:
    std::string cache_dir_;
    size_t max_cache_size_;
    CacheStrategy cache_strategy_;
    std::unordered_map<std::string, CacheEntry> cache_;
    mutable std::mutex cache_mutex_;

    std::string get_cache_key(const std::string& name, const std::string& version) const;
    void evict_if_needed();
    void update_cache_stats(const std::string& key);
    std::string download_model(const std::string& url);
};

// 模型下载器
class ModelDownloader {
public:
    ModelDownloader();

    // 下载模型
    std::string download(const std::string& url, const std::string& dest_dir);

    // 检查模型是否已下载
    bool is_downloaded(const std::string& model_name, const std::string& version) const;

    // 获取本地路径
    std::string get_local_path(const std::string& model_name, const std::string& version) const;

    // 验证模型文件
    bool verify_checksum(const std::string& path, const std::string& expected_hash) const;

    // 设置下载目录
    void set_download_dir(const std::string& dir);

    // 进度回调
    using ProgressCallback = std::function<void(size_t downloaded, size_t total)>;
    void set_progress_callback(ProgressCallback callback);

private:
    std::string download_dir_;
    ProgressCallback progress_callback_;

    std::string compute_checksum(const std::string& path) const;
};

} // namespace model_zoo
} // namespace hala

#endif // HALA_MODEL_LOADER_H
