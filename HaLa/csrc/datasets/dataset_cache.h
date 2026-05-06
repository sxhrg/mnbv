#ifndef HALA_DATASET_CACHE_H
#define HALA_DATASET_CACHE_H

#include <string>
#include <filesystem>
#include <fstream>
#include <curl/curl.h>
#include <openssl/sha.h>
#include <iomanip>
#include <sstream>

namespace hala {
namespace datasets {

// 数据集缓存管理器
class DatasetCache {
public:
    static DatasetCache& instance() {
        static DatasetCache cache;
        return cache;
    }

    // 设置缓存目录
    void set_cache_dir(const std::string& dir) {
        cache_dir_ = dir;
        std::filesystem::create_directories(cache_dir_);
    }

    std::string get_cache_dir() const {
        return cache_dir_;
    }

    // 获取数据集路径
    std::string get_dataset_path(const std::string& name, const std::string& version = "latest") {
        std::string dataset_dir = cache_dir_ + "/" + name + "/" + version;
        return dataset_dir;
    }

    // 检查数据集是否已缓存
    bool is_cached(const std::string& name, const std::string& version = "latest") {
        std::string path = get_dataset_path(name, version);
        return std::filesystem::exists(path);
    }

    // 下载数据集
    bool download_dataset(const std::string& url, const std::string& name,
                         const std::string& version = "latest",
                         const std::string& expected_hash = "") {
        std::string dataset_dir = get_dataset_path(name, version);
        std::filesystem::create_directories(dataset_dir);

        std::string filename = extract_filename(url);
        std::string filepath = dataset_dir + "/" + filename;

        // 如果已存在且哈希匹配，跳过下载
        if (std::filesystem::exists(filepath)) {
            if (expected_hash.empty() || verify_hash(filepath, expected_hash)) {
                return true;
            }
        }

        // 下载文件
        if (!download_file(url, filepath)) {
            return false;
        }

        // 验证哈希
        if (!expected_hash.empty() && !verify_hash(filepath, expected_hash)) {
            std::filesystem::remove(filepath);
            return false;
        }

        // 如果是压缩文件，解压
        if (is_archive(filename)) {
            extract_archive(filepath, dataset_dir);
        }

        return true;
    }

    // 清理缓存
    void clear_cache(const std::string& name = "") {
        if (name.empty()) {
            std::filesystem::remove_all(cache_dir_);
            std::filesystem::create_directories(cache_dir_);
        } else {
            std::string dataset_dir = cache_dir_ + "/" + name;
            std::filesystem::remove_all(dataset_dir);
        }
    }

    // 获取缓存大小
    size_t get_cache_size(const std::string& name = "") {
        std::string path = name.empty() ? cache_dir_ : cache_dir_ + "/" + name;
        return calculate_directory_size(path);
    }

private:
    DatasetCache() {
        // 默认缓存目录
        const char* home = std::getenv("HOME");
        if (!home) {
            home = std::getenv("USERPROFILE"); // Windows
        }
        cache_dir_ = std::string(home) + "/.hala/datasets";
        std::filesystem::create_directories(cache_dir_);

        // 初始化CURL
        curl_global_init(CURL_GLOBAL_DEFAULT);
    }

    ~DatasetCache() {
        curl_global_cleanup();
    }

    // 下载文件回调
    static size_t write_callback(void* contents, size_t size, size_t nmemb, void* userp) {
        size_t total_size = size * nmemb;
        std::ofstream* file = static_cast<std::ofstream*>(userp);
        file->write(static_cast<char*>(contents), total_size);
        return total_size;
    }

    // 下载进度回调
    static int progress_callback(void* clientp, curl_off_t dltotal, curl_off_t dlnow,
                                 curl_off_t ultotal, curl_off_t ulnow) {
        if (dltotal > 0) {
            double progress = static_cast<double>(dlnow) / static_cast<double>(dltotal) * 100.0;
            printf("\rDownloading: %.1f%%", progress);
            fflush(stdout);
        }
        return 0;
    }

    bool download_file(const std::string& url, const std::string& filepath) {
        CURL* curl = curl_easy_init();
        if (!curl) {
            return false;
        }

        std::ofstream file(filepath, std::ios::binary);
        if (!file) {
            curl_easy_cleanup(curl);
            return false;
        }

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &file);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progress_callback);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

        CURLcode res = curl_easy_perform(curl);
        curl_easy_cleanup(curl);
        file.close();

        if (res != CURLE_OK) {
            std::filesystem::remove(filepath);
            return false;
        }

        printf("\n");
        return true;
    }

    std::string calculate_sha256(const std::string& filepath) {
        std::ifstream file(filepath, std::ios::binary);
        if (!file) {
            return "";
        }

        SHA256_CTX sha256;
        SHA256_Init(&sha256);

        char buffer[8192];
        while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
            SHA256_Update(&sha256, buffer, file.gcount());
        }

        unsigned char hash[SHA256_DIGEST_LENGTH];
        SHA256_Final(hash, &sha256);

        std::stringstream ss;
        for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i) {
            ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(hash[i]);
        }

        return ss.str();
    }

    bool verify_hash(const std::string& filepath, const std::string& expected_hash) {
        std::string actual_hash = calculate_sha256(filepath);
        return actual_hash == expected_hash;
    }

    std::string extract_filename(const std::string& url) {
        size_t pos = url.find_last_of('/');
        if (pos != std::string::npos) {
            return url.substr(pos + 1);
        }
        return url;
    }

    bool is_archive(const std::string& filename) {
        return filename.ends_with(".zip") || filename.ends_with(".tar.gz") ||
               filename.ends_with(".tgz") || filename.ends_with(".tar");
    }

    void extract_archive(const std::string& filepath, const std::string& dest_dir) {
        std::string cmd;
        if (filepath.ends_with(".zip")) {
            cmd = "unzip -q \"" + filepath + "\" -d \"" + dest_dir + "\"";
        } else if (filepath.ends_with(".tar.gz") || filepath.ends_with(".tgz")) {
            cmd = "tar -xzf \"" + filepath + "\" -C \"" + dest_dir + "\"";
        } else if (filepath.ends_with(".tar")) {
            cmd = "tar -xf \"" + filepath + "\" -C \"" + dest_dir + "\"";
        }

        if (!cmd.empty()) {
            system(cmd.c_str());
        }
    }

    size_t calculate_directory_size(const std::string& path) {
        size_t size = 0;
        if (std::filesystem::exists(path)) {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(path)) {
                if (entry.is_regular_file()) {
                    size += entry.file_size();
                }
            }
        }
        return size;
    }

    std::string cache_dir_;
};

} // namespace datasets
} // namespace hala

#endif // HALA_DATASET_CACHE_H
