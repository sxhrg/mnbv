// hola/media/media_cache.cpp - media cache implementation

#include "hola/media/media_cache.h"

#include "hola/img/convert.h"
#include "hola/img/image.h"
#include "hola/media/media_io.h"
#include "hola/media_fmt/thumbnail.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace hola::media {

namespace {

struct DiskEntryInfo {
    fs::path path;
    fs::file_time_type last_write;
    std::size_t size = 0;
};

std::vector<DiskEntryInfo> collect_cache_files(const std::string& cache_directory) {
    std::vector<DiskEntryInfo> files;
    std::error_code ec;
    if (!fs::exists(cache_directory, ec)) {
        return files;
    }

    fs::recursive_directory_iterator it(cache_directory, ec);
    const fs::recursive_directory_iterator end;
    while (!ec && it != end) {
        const fs::directory_entry entry = *it;
        it.increment(ec);
        if (ec) {
            break;
        }

        std::error_code entry_ec;
        if (!entry.is_regular_file(entry_ec) || entry.path().extension() != ".cache") {
            continue;
        }

        DiskEntryInfo info;
        info.path = entry.path();
        info.last_write = entry.last_write_time(entry_ec);
        if (entry_ec) {
            continue;
        }
        info.size = static_cast<std::size_t>(entry.file_size(entry_ec));
        if (entry_ec) {
            continue;
        }
        files.push_back(std::move(info));
    }

    return files;
}

void remove_empty_shards(const std::string& cache_directory) {
    std::error_code ec;
    if (!fs::exists(cache_directory, ec)) {
        return;
    }

    fs::directory_iterator it(cache_directory, ec);
    const fs::directory_iterator end;
    while (!ec && it != end) {
        const fs::directory_entry entry = *it;
        it.increment(ec);
        if (ec) {
            break;
        }

        std::error_code entry_ec;
        if (entry.is_directory(entry_ec) && fs::is_empty(entry.path(), entry_ec) && !entry_ec) {
            fs::remove(entry.path(), entry_ec);
        }
    }
}

i32 thumbnail_edge(ThumbnailSize size) {
    return static_cast<i32>(size);
}

void clear_cache_directory(const std::string& cache_directory) {
    std::error_code ec;
    fs::remove_all(cache_directory, ec);
    fs::create_directories(cache_directory, ec);
}

void trim_cache_directory_to_budget(const std::string& cache_directory, std::size_t max_size_bytes) {
    if (max_size_bytes == 0) {
        clear_cache_directory(cache_directory);
        return;
    }

    std::size_t total_size = 0;
    auto files = collect_cache_files(cache_directory);
    for (const auto& file : files) {
        total_size += file.size;
    }

    if (total_size <= max_size_bytes) {
        return;
    }

    std::sort(files.begin(), files.end(), [](const DiskEntryInfo& lhs, const DiskEntryInfo& rhs) {
        return lhs.last_write < rhs.last_write;
    });

    for (const auto& file : files) {
        if (total_size <= max_size_bytes) {
            break;
        }
        std::error_code ec;
        fs::remove(file.path, ec);
        if (!ec) {
            total_size = (file.size > total_size) ? 0 : (total_size - file.size);
        }
    }

    remove_empty_shards(cache_directory);
}

std::shared_ptr<img::Image> convert_to_rgba8(const img::Image& image) {
    if (image.format() == PixelFormat::RGBA8) {
        return std::shared_ptr<img::Image>(image.clone());
    }

    auto converted = img::convert(image, PixelFormat::RGBA8);
    if (!converted.ok()) {
        return nullptr;
    }
    return converted.value();
}

std::shared_ptr<u8[]> copy_image_pixels(const img::Image& image,
                                        i32& out_width,
                                        i32& out_height) {
    std::shared_ptr<img::Image> rgba_image;
    const img::Image* source = &image;

    if (image.format() != PixelFormat::RGBA8) {
        rgba_image = convert_to_rgba8(image);
        if (!rgba_image) {
            out_width = 0;
            out_height = 0;
            return nullptr;
        }
        source = rgba_image.get();
    }

    out_width = source->width();
    out_height = source->height();
    if (out_width <= 0 || out_height <= 0) {
        out_width = 0;
        out_height = 0;
        return nullptr;
    }

    const std::size_t row_bytes = static_cast<std::size_t>(out_width) * 4;
    const std::size_t total_bytes = row_bytes * static_cast<std::size_t>(out_height);
    auto buffer = std::shared_ptr<u8[]>(new u8[total_bytes]);

    for (i32 y = 0; y < out_height; ++y) {
        std::memcpy(buffer.get() + row_bytes * static_cast<std::size_t>(y),
                    source->row(y),
                    row_bytes);
    }

    return buffer;
}

std::shared_ptr<img::Image> generate_image_thumbnail(const std::string& source_path,
                                                     i32 max_edge) {
    media_fmt::ThumbnailParams params;
    params.max_width = max_edge;
    params.max_height = max_edge;
    params.maintain_aspect = true;
    params.apply_orientation = true;

    auto thumbnail = media_fmt::generate_thumbnail(source_path, params);
    if (!thumbnail.ok()) {
        return nullptr;
    }

    if (thumbnail.value()->format() == PixelFormat::RGBA8) {
        return thumbnail.value();
    }

    return convert_to_rgba8(*thumbnail.value());
}

std::shared_ptr<img::Image> generate_decoded_thumbnail(const std::string& source_path,
                                                       f64 frame_time,
                                                       i32 max_edge) {
    auto probe_result = ::hola::MediaProbe::probe_result(source_path);
    if (!probe_result.ok()) {
        return nullptr;
    }

    const StreamInfo* video = probe_result.value().first_video_stream();
    if (!video) {
        return nullptr;
    }

    auto decoder = ::hola::ffmpeg::create_decoder();
    if (!decoder) {
        return nullptr;
    }

    if (!decoder->open(source_path, video->index)) {
        return nullptr;
    }

    const f64 duration = std::max(0.0, probe_result.value().duration.to_double());
    f64 clamped_time = std::max(0.0, frame_time);
    if (duration > 0.0) {
        clamped_time = std::min(clamped_time, std::max(0.0, duration - 0.001));
    }

    DecodedFrame frame;
    bool decoded = decoder->decode_at(Rational::from_double(clamped_time), frame);
    if (!decoded && clamped_time > 0.0) {
        decoded = decoder->decode_at(Rational{}, frame);
    }
    if (!decoded) {
        decoded = decoder->decode_next(frame);
    }
    decoder->close();

    if (!decoded || !frame.data || frame.width <= 0 || frame.height <= 0) {
        return nullptr;
    }

    auto wrapped = img::Image::wrap(frame.data, frame.width, frame.height, frame.format, frame.linesize[0]);
    if (!wrapped.ok()) {
        return nullptr;
    }

    media_fmt::ThumbnailParams params;
    params.max_width = max_edge;
    params.max_height = max_edge;
    params.maintain_aspect = true;
    params.apply_orientation = false;

    auto thumbnail = media_fmt::generate_thumbnail_from_image(*wrapped.value(), params);
    if (!thumbnail.ok()) {
        return nullptr;
    }

    if (thumbnail.value()->format() == PixelFormat::RGBA8) {
        return thumbnail.value();
    }

    return convert_to_rgba8(*thumbnail.value());
}

void blit_rgba_centered(const u8* source,
                        i32 source_width,
                        i32 source_height,
                        u8* destination,
                        i32 destination_width,
                        i32 destination_height,
                        i32 offset_x,
                        i32 offset_y) {
    if (!source || !destination || source_width <= 0 || source_height <= 0) {
        return;
    }

    const i32 copy_width = std::min(source_width, destination_width - offset_x);
    const i32 copy_height = std::min(source_height, destination_height - offset_y);
    if (copy_width <= 0 || copy_height <= 0) {
        return;
    }

    const std::size_t source_row_bytes = static_cast<std::size_t>(source_width) * 4;
    const std::size_t destination_row_bytes = static_cast<std::size_t>(destination_width) * 4;
    const std::size_t copy_row_bytes = static_cast<std::size_t>(copy_width) * 4;

    for (i32 y = 0; y < copy_height; ++y) {
        const u8* source_row = source + static_cast<std::size_t>(y) * source_row_bytes;
        u8* destination_row = destination
            + static_cast<std::size_t>(offset_y + y) * destination_row_bytes
            + static_cast<std::size_t>(offset_x) * 4;
        std::memcpy(destination_row, source_row, copy_row_bytes);
    }
}

} // namespace

std::size_t CacheKey::hash() const {
    std::size_t combined = source_path_hash;
    combined ^= std::hash<i64>()(frame_number) + 0x9e3779b9 + (combined << 6) + (combined >> 2);
    combined ^= std::hash<i32>()(width) + 0x9e3779b9 + (combined << 6) + (combined >> 2);
    combined ^= std::hash<i32>()(height) + 0x9e3779b9 + (combined << 6) + (combined >> 2);
    combined ^= std::hash<i32>()(format) + 0x9e3779b9 + (combined << 6) + (combined >> 2);
    return combined;
}

bool CacheKey::operator==(const CacheKey& other) const {
    return source_path_hash == other.source_path_hash &&
           frame_number == other.frame_number &&
           width == other.width &&
           height == other.height &&
           format == other.format;
}

MemoryCache::MemoryCache(std::size_t capacity_bytes)
    : capacity_bytes_(capacity_bytes) {}

bool MemoryCache::put(const CacheKey& key,
                      std::shared_ptr<u8[]> data,
                      std::size_t size) {
    if (!data || size == 0 || capacity_bytes_ == 0 || size > capacity_bytes_) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    auto existing = lookup_.find(key);
    if (existing != lookup_.end()) {
        current_usage_ -= existing->second->size_bytes;
        lru_list_.erase(existing->second);
        lookup_.erase(existing);
    }

    while (current_usage_ + size > capacity_bytes_) {
        if (!evict_one_unlocked()) {
            return false;
        }
    }

    CacheEntry entry;
    entry.key = key;
    entry.data = std::move(data);
    entry.size_bytes = size;
    entry.last_access_time = std::chrono::steady_clock::now();
    entry.access_count = 1;

    lru_list_.push_front(std::move(entry));
    lookup_[key] = lru_list_.begin();
    current_usage_ += size;
    return true;
}

std::shared_ptr<u8[]> MemoryCache::get(const CacheKey& key, std::size_t* out_size) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto found = lookup_.find(key);
    if (found == lookup_.end()) {
        ++misses_;
        if (out_size) {
            *out_size = 0;
        }
        return nullptr;
    }

    ++hits_;

    auto list_it = found->second;
    list_it->last_access_time = std::chrono::steady_clock::now();
    ++list_it->access_count;

    if (list_it != lru_list_.begin()) {
        lru_list_.splice(lru_list_.begin(), lru_list_, list_it);
    }

    if (out_size) {
        *out_size = lru_list_.front().size_bytes;
    }
    return lru_list_.front().data;
}

bool MemoryCache::evict_one_unlocked() {
    for (auto it = lru_list_.rbegin(); it != lru_list_.rend(); ++it) {
        if (it->pinned) {
            continue;
        }

        current_usage_ -= it->size_bytes;
        lookup_.erase(it->key);
        lru_list_.erase(std::prev(it.base()));
        return true;
    }

    return false;
}

void MemoryCache::evict_lru() {
    std::lock_guard<std::mutex> lock(mutex_);
    evict_one_unlocked();
}

void MemoryCache::trim_to_fit(std::size_t target_usage_bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::size_t clamped_target = std::min(target_usage_bytes, capacity_bytes_);
    while (current_usage_ > clamped_target) {
        if (!evict_one_unlocked()) {
            break;
        }
    }
}

void MemoryCache::clear_unused(std::chrono::steady_clock::duration max_idle) {
    std::lock_guard<std::mutex> lock(mutex_);

    const auto now = std::chrono::steady_clock::now();
    for (auto it = lru_list_.begin(); it != lru_list_.end(); ) {
        if (!it->pinned && now - it->last_access_time > max_idle) {
            current_usage_ -= it->size_bytes;
            lookup_.erase(it->key);
            it = lru_list_.erase(it);
        } else {
            ++it;
        }
    }
}

void MemoryCache::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    lru_list_.clear();
    lookup_.clear();
    current_usage_ = 0;
    hits_ = 0;
    misses_ = 0;
}

f64 MemoryCache::hit_rate() const {
    std::lock_guard<std::mutex> lock(mutex_);
    const u64 total = hits_ + misses_;
    if (total == 0) {
        return 0.0;
    }
    return static_cast<f64>(hits_) / static_cast<f64>(total);
}

DiskCache::DiskCache(const std::string& cache_directory, std::size_t max_size_bytes)
    : cache_directory_(cache_directory),
      max_size_bytes_(max_size_bytes) {
    std::error_code ec;
    fs::create_directories(cache_directory_, ec);
}

std::string DiskCache::file_path_for(const CacheKey& key) const {
    std::ostringstream stream;
    stream << std::hex << std::setfill('0') << std::setw(16) << key.hash();
    const std::string hash_text = stream.str();

    const std::string shard = hash_text.substr(0, 2);
    const std::string filename = hash_text.substr(2) + ".cache";
    return (fs::path(cache_directory_) / shard / filename).string();
}

bool DiskCache::put(const CacheKey& key, const u8* data, std::size_t size) {
    if (!data || size == 0 || max_size_bytes_ == 0) {
        return false;
    }

    const std::size_t stored_bytes = sizeof(CacheKey) + sizeof(std::size_t) + size;
    if (stored_bytes > max_size_bytes_) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    const std::string path = file_path_for(key);
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    if (ec) {
        return false;
    }

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output.is_open()) {
        return false;
    }

    output.write(reinterpret_cast<const char*>(&key), static_cast<std::streamsize>(sizeof(CacheKey)));
    output.write(reinterpret_cast<const char*>(&size), static_cast<std::streamsize>(sizeof(std::size_t)));
    output.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    output.close();

    if (!output.good()) {
        return false;
    }

    trim_cache_directory_to_budget(cache_directory_, max_size_bytes_);
    return true;
}

std::shared_ptr<u8[]> DiskCache::get(const CacheKey& key, std::size_t& out_size) {
    std::lock_guard<std::mutex> lock(mutex_);

    const std::string path = file_path_for(key);
    std::error_code ec;
    if (!fs::exists(path, ec) || ec) {
        out_size = 0;
        return nullptr;
    }

    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) {
        out_size = 0;
        return nullptr;
    }

    CacheKey stored_key;
    input.read(reinterpret_cast<char*>(&stored_key), static_cast<std::streamsize>(sizeof(CacheKey)));
    if (!input || !(stored_key == key)) {
        out_size = 0;
        return nullptr;
    }

    std::size_t stored_size = 0;
    input.read(reinterpret_cast<char*>(&stored_size), static_cast<std::streamsize>(sizeof(std::size_t)));
    if (!input || stored_size == 0) {
        out_size = 0;
        return nullptr;
    }

    auto buffer = std::shared_ptr<u8[]>(new u8[stored_size]);
    input.read(reinterpret_cast<char*>(buffer.get()), static_cast<std::streamsize>(stored_size));
    if (!input) {
        out_size = 0;
        return nullptr;
    }

    fs::last_write_time(path, fs::file_time_type::clock::now(), ec);
    out_size = stored_size;
    return buffer;
}

void DiskCache::cleanup_old_entries(i32 max_age_days) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (max_age_days <= 0) {
        clear_cache_directory(cache_directory_);
        return;
    }

    const auto now = fs::file_time_type::clock::now();
    const auto max_age = std::chrono::hours(24 * max_age_days);
    for (const auto& file : collect_cache_files(cache_directory_)) {
        if (now - file.last_write > max_age) {
            std::error_code ec;
            fs::remove(file.path, ec);
        }
    }

    remove_empty_shards(cache_directory_);
}

void DiskCache::trim_to_budget() {
    std::lock_guard<std::mutex> lock(mutex_);
    trim_cache_directory_to_budget(cache_directory_, max_size_bytes_);
}

void DiskCache::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    clear_cache_directory(cache_directory_);
}

std::size_t DiskCache::get_total_size() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::size_t total_size = 0;
    for (const auto& file : collect_cache_files(cache_directory_)) {
        total_size += file.size;
    }
    return total_size;
}

TwoLevelCache::TwoLevelCache(std::size_t memory_bytes,
                             const std::string& disk_dir,
                             std::size_t disk_bytes)
    : memory_cache_(memory_bytes),
      disk_cache_(disk_dir, disk_bytes) {}

std::shared_ptr<u8[]> TwoLevelCache::get(const CacheKey& key, std::size_t& out_size) {
    auto memory_data = memory_cache_.get(key, &out_size);
    if (memory_data) {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        ++memory_hits_;
        return memory_data;
    }

    auto disk_data = disk_cache_.get(key, out_size);
    if (disk_data) {
        memory_cache_.put(key, disk_data, out_size);
        std::lock_guard<std::mutex> lock(stats_mutex_);
        ++disk_hits_;
        return disk_data;
    }

    std::lock_guard<std::mutex> lock(stats_mutex_);
    ++misses_;
    out_size = 0;
    return nullptr;
}

void TwoLevelCache::put(const CacheKey& key,
                        std::shared_ptr<u8[]> data,
                        std::size_t size) {
    if (!data || size == 0) {
        return;
    }

    memory_cache_.put(key, data, size);
    disk_cache_.put(key, data.get(), size);
}

void TwoLevelCache::clear() {
    memory_cache_.clear();
    disk_cache_.clear();
}

void TwoLevelCache::clear_unused(std::chrono::steady_clock::duration memory_max_idle,
                                 i32 disk_max_age_days) {
    memory_cache_.clear_unused(memory_max_idle);
    disk_cache_.cleanup_old_entries(disk_max_age_days);
    disk_cache_.trim_to_budget();
}

CacheStats TwoLevelCache::stats() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    CacheStats stats;
    stats.memory_hits = memory_hits_;
    stats.disk_hits = disk_hits_;
    stats.misses = misses_;
    stats.memory_used = memory_cache_.current_usage();
    stats.disk_used = disk_cache_.get_total_size();
    return stats;
}

void ThumbnailGenerator::downscale_nearest(const u8* src,
                                           i32 src_w,
                                           i32 src_h,
                                           u8* dst,
                                           i32 dst_w,
                                           i32 dst_h,
                                           i32 channels) {
    if (!src || !dst || src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0 || channels <= 0) {
        return;
    }

    for (i32 y = 0; y < dst_h; ++y) {
        const i32 source_y = std::min(src_h - 1, y * src_h / dst_h);
        for (i32 x = 0; x < dst_w; ++x) {
            const i32 source_x = std::min(src_w - 1, x * src_w / dst_w);
            const u8* source_pixel = src + (source_y * src_w + source_x) * channels;
            u8* destination_pixel = dst + (y * dst_w + x) * channels;
            for (i32 c = 0; c < channels; ++c) {
                destination_pixel[c] = source_pixel[c];
            }
        }
    }
}

void ThumbnailGenerator::downscale_box(const u8* src,
                                       i32 src_w,
                                       i32 src_h,
                                       u8* dst,
                                       i32 dst_w,
                                       i32 dst_h,
                                       i32 channels) {
    if (!src || !dst || src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0 || channels <= 0) {
        return;
    }

    const f64 x_ratio = static_cast<f64>(src_w) / static_cast<f64>(dst_w);
    const f64 y_ratio = static_cast<f64>(src_h) / static_cast<f64>(dst_h);

    for (i32 y = 0; y < dst_h; ++y) {
        i32 y_start = static_cast<i32>(y * y_ratio);
        i32 y_end = static_cast<i32>((y + 1) * y_ratio);
        y_end = std::max(y_start + 1, std::min(y_end, src_h));

        for (i32 x = 0; x < dst_w; ++x) {
            i32 x_start = static_cast<i32>(x * x_ratio);
            i32 x_end = static_cast<i32>((x + 1) * x_ratio);
            x_end = std::max(x_start + 1, std::min(x_end, src_w));

            for (i32 channel = 0; channel < channels; ++channel) {
                f64 sum = 0.0;
                i32 sample_count = 0;

                for (i32 sy = y_start; sy < y_end; ++sy) {
                    for (i32 sx = x_start; sx < x_end; ++sx) {
                        sum += src[(sy * src_w + sx) * channels + channel];
                        ++sample_count;
                    }
                }

                dst[(y * dst_w + x) * channels + channel] = static_cast<u8>(
                    sample_count > 0 ? sum / static_cast<f64>(sample_count) : 0.0);
            }
        }
    }
}

std::shared_ptr<u8[]> ThumbnailGenerator::generate(const std::string& source_path,
                                                   f64 frame_time,
                                                   ThumbnailSize size,
                                                   i32& out_width,
                                                   i32& out_height) {
    out_width = 0;
    out_height = 0;

    if (source_path.empty()) {
        return nullptr;
    }

    const i32 max_edge = thumbnail_edge(size);
    std::shared_ptr<img::Image> thumbnail = generate_image_thumbnail(source_path, max_edge);
    if (!thumbnail) {
        thumbnail = generate_decoded_thumbnail(source_path, frame_time, max_edge);
    }
    if (!thumbnail) {
        return nullptr;
    }

    return copy_image_pixels(*thumbnail, out_width, out_height);
}

std::shared_ptr<u8[]> ThumbnailGenerator::generate_strip(const std::string& source_path,
                                                         i32 count,
                                                         ThumbnailSize size,
                                                         i32& out_strip_width,
                                                         i32& out_strip_height) {
    out_strip_width = 0;
    out_strip_height = 0;

    if (source_path.empty() || count <= 0) {
        return nullptr;
    }

    const i32 cell_size = thumbnail_edge(size);
    out_strip_width = cell_size * count;
    out_strip_height = cell_size;

    const std::size_t total_bytes =
        static_cast<std::size_t>(out_strip_width) * static_cast<std::size_t>(out_strip_height) * 4;
    auto strip = std::shared_ptr<u8[]>(new u8[total_bytes]);
    std::memset(strip.get(), 0, total_bytes);

    f64 duration = 0.0;
    bool can_sample_over_time = false;
    auto probe_result = ::hola::MediaProbe::probe_result(source_path);
    if (probe_result.ok()) {
        if (const StreamInfo* video = probe_result.value().first_video_stream()) {
            duration = std::max(0.0, probe_result.value().duration.to_double());
            can_sample_over_time = video->total_frames > 1 || duration > 1.0;
        }
    }

    for (i32 index = 0; index < count; ++index) {
        f64 sample_time = 0.0;
        if (can_sample_over_time && duration > 0.0) {
            sample_time = duration * (static_cast<f64>(index) + 0.5) / static_cast<f64>(count);
            sample_time = std::min(sample_time, std::max(0.0, duration - 0.001));
        }

        i32 thumbnail_width = 0;
        i32 thumbnail_height = 0;
        auto thumbnail = generate(source_path, sample_time, size, thumbnail_width, thumbnail_height);
        if (!thumbnail || thumbnail_width <= 0 || thumbnail_height <= 0) {
            continue;
        }

        const i32 offset_x = index * cell_size + std::max(0, (cell_size - thumbnail_width) / 2);
        const i32 offset_y = std::max(0, (cell_size - thumbnail_height) / 2);
        blit_rgba_centered(thumbnail.get(),
                           thumbnail_width,
                           thumbnail_height,
                           strip.get(),
                           out_strip_width,
                           out_strip_height,
                           offset_x,
                           offset_y);
    }

    return strip;
}

WaveformData WaveformCache::generate(const f32* audio_samples,
                                     i64 sample_count,
                                     i32 channels,
                                     i32 block_size) {
    WaveformData data;
    data.block_size = block_size;
    data.channels = channels;

    if (!audio_samples || sample_count <= 0 || channels <= 0 || block_size <= 0) {
        return data;
    }

    const i64 block_count = (sample_count + block_size - 1) / block_size;
    data.min_values.resize(static_cast<std::size_t>(block_count * channels), 0.0f);
    data.max_values.resize(static_cast<std::size_t>(block_count * channels), 0.0f);

    for (i64 block_index = 0; block_index < block_count; ++block_index) {
        const i64 block_start = block_index * block_size;
        const i64 block_end = std::min(sample_count, block_start + block_size);

        for (i32 channel = 0; channel < channels; ++channel) {
            f32 min_value = 1.0f;
            f32 max_value = -1.0f;

            for (i64 sample_index = block_start; sample_index < block_end; ++sample_index) {
                const f32 sample = audio_samples[sample_index * channels + channel];
                min_value = std::min(min_value, sample);
                max_value = std::max(max_value, sample);
            }

            const std::size_t value_index = static_cast<std::size_t>(block_index * channels + channel);
            data.min_values[value_index] = min_value;
            data.max_values[value_index] = max_value;
        }
    }

    return data;
}

WaveformPeaks WaveformCache::get_range(const WaveformData& data,
                                       i64 start_sample,
                                       i64 end_sample,
                                       i32 target_width) const {
    WaveformPeaks peaks;
    if (data.block_size <= 0 || data.channels <= 0 || target_width <= 0) {
        return peaks;
    }

    peaks.min_peaks.resize(static_cast<std::size_t>(target_width), 0.0f);
    peaks.max_peaks.resize(static_cast<std::size_t>(target_width), 0.0f);

    const i64 sample_range = end_sample - start_sample;
    if (sample_range <= 0) {
        return peaks;
    }

    const f64 samples_per_pixel = static_cast<f64>(sample_range) / static_cast<f64>(target_width);
    const i64 total_blocks = static_cast<i64>(data.min_values.size()) / data.channels;

    for (i32 pixel = 0; pixel < target_width; ++pixel) {
        const i64 pixel_start = start_sample + static_cast<i64>(pixel * samples_per_pixel);
        const i64 pixel_end = start_sample + static_cast<i64>((pixel + 1) * samples_per_pixel);

        i64 block_start = std::max<i64>(0, pixel_start / data.block_size);
        i64 block_end = std::min<i64>(total_blocks, (pixel_end + data.block_size - 1) / data.block_size);
        if (block_end <= block_start) {
            block_end = std::min(total_blocks, block_start + 1);
        }

        f32 min_value = 1.0f;
        f32 max_value = -1.0f;

        for (i64 block = block_start; block < block_end; ++block) {
            for (i32 channel = 0; channel < data.channels; ++channel) {
                const std::size_t value_index = static_cast<std::size_t>(block * data.channels + channel);
                min_value = std::min(min_value, data.min_values[value_index]);
                max_value = std::max(max_value, data.max_values[value_index]);
            }
        }

        peaks.min_peaks[static_cast<std::size_t>(pixel)] = min_value;
        peaks.max_peaks[static_cast<std::size_t>(pixel)] = max_value;
    }

    return peaks;
}

Prefetcher::Prefetcher(TwoLevelCache& cache)
    : cache_(cache) {}

void Prefetcher::set_playhead(f64 time) {
    std::lock_guard<std::mutex> lock(mutex_);
    playhead_time_ = time;
}

void Prefetcher::set_direction(bool forward) {
    std::lock_guard<std::mutex> lock(mutex_);
    forward_ = forward;
}

void Prefetcher::set_strategy(PrefetchStrategy strategy) {
    std::lock_guard<std::mutex> lock(mutex_);
    strategy_ = strategy;
}

void Prefetcher::set_prefetch_range(i32 frames_ahead, i32 frames_behind) {
    std::lock_guard<std::mutex> lock(mutex_);
    frames_ahead_ = frames_ahead;
    frames_behind_ = frames_behind;
}

std::shared_ptr<u8[]> Prefetcher::request_frame(const CacheKey& key, std::size_t& out_size) {
    return cache_.get(key, out_size);
}

void Prefetcher::tick() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty()) {
        return;
    }

    const PrefetchRequest request = queue_.top();
    queue_.pop();

    std::size_t out_size = 0;
    auto cached = cache_.get(request.key, out_size);
    if (cached) {
        on_frame_ready.emit(request.key);
    }
}

void Prefetcher::clear_queue() {
    std::lock_guard<std::mutex> lock(mutex_);
    while (!queue_.empty()) {
        queue_.pop();
    }
}

MediaCacheManager::MediaCacheManager() {
    rebuild_caches();
}

void MediaCacheManager::set_memory_limit(std::size_t bytes) {
    memory_limit_ = bytes;
    rebuild_caches();
}

void MediaCacheManager::set_disk_limit(std::size_t bytes) {
    disk_limit_ = bytes;
    rebuild_caches();
}

void MediaCacheManager::set_disk_path(const std::string& path) {
    disk_path_ = path;
    rebuild_caches();
}

void MediaCacheManager::rebuild_caches() {
    const std::size_t frame_memory = static_cast<std::size_t>(memory_limit_ * 0.7);
    const std::size_t thumbnail_memory = memory_limit_ - frame_memory;
    const std::size_t frame_disk = static_cast<std::size_t>(disk_limit_ * 0.8);
    const std::size_t thumbnail_disk = disk_limit_ - frame_disk;

    frame_cache_ = std::make_unique<TwoLevelCache>(frame_memory, disk_path_ + "/frames", frame_disk);
    thumbnail_cache_ =
        std::make_unique<TwoLevelCache>(thumbnail_memory, disk_path_ + "/thumbnails", thumbnail_disk);
}

TwoLevelCache& MediaCacheManager::frame_cache() {
    return *frame_cache_;
}

TwoLevelCache& MediaCacheManager::thumbnail_cache() {
    return *thumbnail_cache_;
}

WaveformCache& MediaCacheManager::waveform_cache() {
    return waveform_cache_;
}

void MediaCacheManager::clear_all() {
    if (frame_cache_) {
        frame_cache_->clear();
    }
    if (thumbnail_cache_) {
        thumbnail_cache_->clear();
    }
    waveform_cache_ = WaveformCache{};
}

void MediaCacheManager::clear_unused() {
    if (frame_cache_) {
        frame_cache_->clear_unused(std::chrono::minutes(10), 7);
    }
    if (thumbnail_cache_) {
        thumbnail_cache_->clear_unused(std::chrono::hours(24), 30);
    }
}

CacheStats MediaCacheManager::get_stats() const {
    CacheStats total;

    if (frame_cache_) {
        const CacheStats frame_stats = frame_cache_->stats();
        total.memory_hits += frame_stats.memory_hits;
        total.disk_hits += frame_stats.disk_hits;
        total.misses += frame_stats.misses;
        total.memory_used += frame_stats.memory_used;
        total.disk_used += frame_stats.disk_used;
    }

    if (thumbnail_cache_) {
        const CacheStats thumbnail_stats = thumbnail_cache_->stats();
        total.memory_hits += thumbnail_stats.memory_hits;
        total.disk_hits += thumbnail_stats.disk_hits;
        total.misses += thumbnail_stats.misses;
        total.memory_used += thumbnail_stats.memory_used;
        total.disk_used += thumbnail_stats.disk_used;
    }

    return total;
}

} // namespace hola::media
