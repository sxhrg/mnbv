// hola/core/cache_manager.cpp
#include "hola/core/cache_manager.h"
#include "hola/core/file_io.h"
#include "hola/core/path_utils.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <mutex>

namespace hola {

static i64 now_unix() {
    static std::atomic<i64> last_tick{0};

    const auto tp = std::chrono::system_clock::now();
    const i64 current_tick = std::chrono::duration_cast<std::chrono::milliseconds>(
        tp.time_since_epoch()).count();

    i64 observed = last_tick.load(std::memory_order_relaxed);
    while (true) {
        const i64 next_tick = std::max(current_tick, observed + 1);
        if (last_tick.compare_exchange_weak(observed,
                                            next_tick,
                                            std::memory_order_release,
                                            std::memory_order_relaxed)) {
            return next_tick;
        }
    }
}

static std::string to_hex(std::string_view input) {
    // Simple FNV-1a 64-bit hash, output as hex
    u64 hash = 14695981039346656037ULL;
    for (char c : input) {
        hash ^= static_cast<u8>(c);
        hash *= 1099511628211ULL;
    }
    char buf[17];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(hash));
    return std::string(buf);
}

CacheManager::CacheManager(std::string_view cache_dir, i64 max_size_bytes)
    : cache_dir_(cache_dir), max_size_bytes_(max_size_bytes) {}

std::string CacheManager::key_to_filename(std::string_view key) const {
    return path::join(cache_dir_, to_hex(key) + ".cache");
}

Result<void> CacheManager::put(std::string_view key, const u8* data, size_t size, std::string_view category) {
    std::lock_guard<std::mutex> lock(mutex_);

    // Remove old entry if exists
    std::string k(key);
    auto it = entries_.find(k);
    if (it != entries_.end()) {
        std::string old_path = it->second.file_path;
        entries_.erase(it);
        std::remove(old_path.c_str());
    }

    // Ensure cache dir exists
    HOLA_TRY(path::create_directories(cache_dir_));

    std::string file = key_to_filename(key);
    HOLA_TRY(io::write_binary_file(file, data, size));

    CacheEntry entry;
    entry.key = k;
    entry.file_path = file;
    entry.size_bytes = static_cast<i64>(size);
    entry.last_access = now_unix();
    entry.created = entry.last_access;
    entry.category = std::string(category);
    entries_[k] = std::move(entry);

    // Evict if over budget (unlock not needed, call internal)
    i64 total = 0;
    for (const auto& [_, e] : entries_) {
        total += e.size_bytes;
    }
    if (total > max_size_bytes_) {
        // Sort by last_access ascending
        std::vector<std::string> keys;
        keys.reserve(entries_.size());
        for (const auto& [ek, _] : entries_) {
            keys.push_back(ek);
        }
        std::sort(keys.begin(), keys.end(), [this](const std::string& a, const std::string& b) {
            return entries_.at(a).last_access < entries_.at(b).last_access;
        });
        for (const auto& ek : keys) {
            if (total <= max_size_bytes_) break;
            auto eit = entries_.find(ek);
            if (eit == entries_.end()) continue;
            total -= eit->second.size_bytes;
            std::remove(eit->second.file_path.c_str());
            entries_.erase(eit);
        }
    }

    return {};
}

Result<std::vector<u8>> CacheManager::get(std::string_view key) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string k(key);
    auto it = entries_.find(k);
    if (it == entries_.end()) {
        ++misses_;
        return Status::not_found("Cache miss: " + k);
    }
    auto data = io::read_binary_file(it->second.file_path);
    if (!data.ok()) {
        // File gone, remove entry
        entries_.erase(it);
        ++misses_;
        return data.error();
    }
    it->second.last_access = now_unix();
    ++hits_;
    return data;
}

bool CacheManager::contains(std::string_view key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.count(std::string(key)) > 0;
}

void CacheManager::remove(std::string_view key) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string k(key);
    auto it = entries_.find(k);
    if (it != entries_.end()) {
        std::remove(it->second.file_path.c_str());
        entries_.erase(it);
    }
}

Result<void> CacheManager::evict_to_budget() {
    std::lock_guard<std::mutex> lock(mutex_);
    i64 total = 0;
    for (const auto& [_, e] : entries_) {
        total += e.size_bytes;
    }
    if (total <= max_size_bytes_) return {};

    std::vector<std::string> keys;
    keys.reserve(entries_.size());
    for (const auto& [k, _] : entries_) {
        keys.push_back(k);
    }
    std::sort(keys.begin(), keys.end(), [this](const std::string& a, const std::string& b) {
        return entries_.at(a).last_access < entries_.at(b).last_access;
    });
    for (const auto& k : keys) {
        if (total <= max_size_bytes_) break;
        auto it = entries_.find(k);
        if (it == entries_.end()) continue;
        total -= it->second.size_bytes;
        std::remove(it->second.file_path.c_str());
        entries_.erase(it);
    }
    return {};
}

i64 CacheManager::current_size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    i64 total = 0;
    for (const auto& [_, e] : entries_) {
        total += e.size_bytes;
    }
    return total;
}

i64 CacheManager::max_size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return max_size_bytes_;
}

void CacheManager::set_max_size(i64 bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    max_size_bytes_ = bytes;
}

i32 CacheManager::entry_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(entries_.size());
}

Result<void> CacheManager::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [_, e] : entries_) {
        std::remove(e.file_path.c_str());
    }
    entries_.clear();
    hits_ = 0;
    misses_ = 0;
    return {};
}

Result<void> CacheManager::save_index() const {
    std::lock_guard<std::mutex> lock(mutex_);
    JsonWriter w;
    w.begin_object();
    w.key("entries");
    w.begin_array();
    for (const auto& [_, e] : entries_) {
        w.begin_object();
        w.write("key", std::string_view(e.key));
        w.write("file_path", std::string_view(e.file_path));
        w.write("size_bytes", e.size_bytes);
        w.write("last_access", e.last_access);
        w.write("created", e.created);
        w.write("category", std::string_view(e.category));
        w.end_object();
    }
    w.end_array();
    w.end_object();

    std::string index_path = path::join(cache_dir_, "index.json");
    return io::write_text_file(index_path, w.to_string());
}

Result<void> CacheManager::load_index() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string index_path = path::join(cache_dir_, "index.json");
    auto text = io::read_text_file(index_path);
    if (!text.ok()) return text.error();

    entries_.clear();

    JsonReader r(text.value());
    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected object at root");
    }

    tok = r.next(); // Key "entries"
    if (tok != JsonReader::Token::Key) {
        return Status::parse_error("Expected 'entries' key");
    }

    tok = r.next(); // ArrayBegin
    if (tok != JsonReader::Token::ArrayBegin) {
        return Status::parse_error("Expected array for 'entries'");
    }

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ArrayEnd) break;
        if (tok != JsonReader::Token::ObjectBegin) {
            return Status::parse_error("Expected object in entries array");
        }

        CacheEntry entry;
        while (true) {
            tok = r.next();
            if (tok == JsonReader::Token::ObjectEnd) break;
            if (tok != JsonReader::Token::Key) {
                return Status::parse_error("Expected key in entry object");
            }
            std::string key(r.string_value());
            tok = r.next();

            if (key == "key") {
                entry.key = std::string(r.string_value());
            } else if (key == "file_path") {
                entry.file_path = std::string(r.string_value());
            } else if (key == "size_bytes") {
                entry.size_bytes = r.integer_value();
            } else if (key == "last_access") {
                entry.last_access = r.integer_value();
            } else if (key == "created") {
                entry.created = r.integer_value();
            } else if (key == "category") {
                entry.category = std::string(r.string_value());
            }
        }
        entries_[entry.key] = std::move(entry);
    }

    return {};
}

} // namespace hola
