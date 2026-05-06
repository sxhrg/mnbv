#include "model_loader.h"
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <stdexcept>

namespace hala {
namespace model_zoo {

ModelLoader::ModelLoader()
    : cache_dir_("./model_cache"),
      max_cache_size_(5),
      cache_strategy_(CacheStrategy::LRU) {
    std::filesystem::create_directories(cache_dir_);
}

ModelLoader::~ModelLoader() {
    clear_cache();
}

std::shared_ptr<Model> ModelLoader::load_model(const std::string& name,
                                              const std::string& version,
                                              const LoadConfig& config) {
    std::lock_guard<std::mutex> lock(cache_mutex_);

    std::string cache_key = get_cache_key(name, version);

    // 检查缓存
    if (config.use_cache) {
        auto it = cache_.find(cache_key);
        if (it != cache_.end()) {
            update_cache_stats(cache_key);
            return it->second.model;
        }
    }

    // 创建新模型
    auto model = ModelRegistry::instance().create_model(name, version);

    // 设置设备
    model->set_device(config.device);
    model->eval();

    // 包装为shared_ptr
    std::shared_ptr<Model> shared_model(std::move(model));

    // 添加到缓存
    if (config.use_cache) {
        evict_if_needed();

        CacheEntry entry;
        entry.model = shared_model;
        entry.access_count = 1;
        entry.last_access = std::chrono::system_clock::now();
        entry.size_bytes = shared_model->get_metadata().model_size_bytes;

        cache_[cache_key] = entry;
    }

    return shared_model;
}

std::shared_ptr<Model> ModelLoader::load_from_file(const std::string& path,
                                                   const std::string& format,
                                                   const LoadConfig& config) {
    // 根据格式加载模型
    // 这里需要实现具体的文件加载逻辑
    throw std::runtime_error("load_from_file not implemented yet");
}

std::shared_ptr<Model> ModelLoader::load_from_url(const std::string& url,
                                                  const LoadConfig& config) {
    std::string local_path = download_model(url);
    return load_from_file(local_path, "auto", config);
}

void ModelLoader::clear_cache() {
    std::lock_guard<std::mutex> lock(cache_mutex_);
    cache_.clear();
}

void ModelLoader::remove_from_cache(const std::string& key) {
    std::lock_guard<std::mutex> lock(cache_mutex_);
    cache_.erase(key);
}

size_t ModelLoader::get_cache_size() const {
    std::lock_guard<std::mutex> lock(cache_mutex_);
    return cache_.size();
}

std::vector<std::string> ModelLoader::list_cached_models() const {
    std::lock_guard<std::mutex> lock(cache_mutex_);

    std::vector<std::string> models;
    models.reserve(cache_.size());

    for (const auto& pair : cache_) {
        models.push_back(pair.first);
    }

    return models;
}

void ModelLoader::set_cache_dir(const std::string& dir) {
    cache_dir_ = dir;
    std::filesystem::create_directories(cache_dir_);
}

void ModelLoader::set_max_cache_size(size_t size) {
    max_cache_size_ = size;
}

void ModelLoader::set_cache_strategy(CacheStrategy strategy) {
    cache_strategy_ = strategy;
}

void ModelLoader::preload_models(const std::vector<std::string>& model_names) {
    for (const auto& name : model_names) {
        try {
            load_model(name);
        } catch (const std::exception& e) {
            // 记录错误但继续
        }
    }
}

std::string ModelLoader::get_cache_key(const std::string& name,
                                      const std::string& version) const {
    return name + ":" + version;
}

void ModelLoader::evict_if_needed() {
    if (cache_.size() < max_cache_size_) {
        return;
    }

    std::string key_to_evict;

    switch (cache_strategy_) {
        case CacheStrategy::LRU: {
            auto oldest = cache_.begin();
            for (auto it = cache_.begin(); it != cache_.end(); ++it) {
                if (it->second.last_access < oldest->second.last_access) {
                    oldest = it;
                }
            }
            key_to_evict = oldest->first;
            break;
        }
        case CacheStrategy::LFU: {
            auto least_used = cache_.begin();
            for (auto it = cache_.begin(); it != cache_.end(); ++it) {
                if (it->second.access_count < least_used->second.access_count) {
                    least_used = it;
                }
            }
            key_to_evict = least_used->first;
            break;
        }
        case CacheStrategy::FIFO: {
            key_to_evict = cache_.begin()->first;
            break;
        }
        default:
            break;
    }

    if (!key_to_evict.empty()) {
        cache_.erase(key_to_evict);
    }
}

void ModelLoader::update_cache_stats(const std::string& key) {
    auto it = cache_.find(key);
    if (it != cache_.end()) {
        it->second.access_count++;
        it->second.last_access = std::chrono::system_clock::now();
    }
}

std::string ModelLoader::download_model(const std::string& url) {
    // 实现模型下载逻辑
    throw std::runtime_error("download_model not implemented yet");
}

// ModelDownloader implementation
ModelDownloader::ModelDownloader()
    : download_dir_("./models") {
    std::filesystem::create_directories(download_dir_);
}

std::string ModelDownloader::download(const std::string& url, const std::string& dest_dir) {
    // 实现HTTP下载逻辑
    throw std::runtime_error("download not implemented yet");
}

bool ModelDownloader::is_downloaded(const std::string& model_name,
                                   const std::string& version) const {
    std::string path = get_local_path(model_name, version);
    return std::filesystem::exists(path);
}

std::string ModelDownloader::get_local_path(const std::string& model_name,
                                           const std::string& version) const {
    return download_dir_ + "/" + model_name + "_" + version + ".model";
}

bool ModelDownloader::verify_checksum(const std::string& path,
                                     const std::string& expected_hash) const {
    std::string actual_hash = compute_checksum(path);
    return actual_hash == expected_hash;
}

void ModelDownloader::set_download_dir(const std::string& dir) {
    download_dir_ = dir;
    std::filesystem::create_directories(download_dir_);
}

void ModelDownloader::set_progress_callback(ProgressCallback callback) {
    progress_callback_ = callback;
}

std::string ModelDownloader::compute_checksum(const std::string& path) const {
    // 实现SHA256或MD5校验和计算
    throw std::runtime_error("compute_checksum not implemented yet");
}

} // namespace model_zoo
} // namespace hala
