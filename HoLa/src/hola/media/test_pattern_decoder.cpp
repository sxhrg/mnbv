// hola/media/test_pattern_decoder.cpp - fallback media probing and test-pattern decoder
#include "hola/media/test_pattern_decoder.h"

#include "hola/media/media_io.h"
#include "hola/media_fmt/format_detect.h"
#include "hola/media_fmt/metadata.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <mutex>
#include <string_view>

namespace hola {

namespace {

constexpr char kMediaIoDomain[] = "media_io";

using MetadataFormat = media_fmt::ContainerFormat;
using MetadataStream = media_fmt::StreamInfo;

std::string format_name(MetadataFormat format) {
    return media_fmt::get_format_info(format).name;
}

StreamInfo::Type convert_stream_type(MetadataStream::Type type) {
    switch (type) {
        case MetadataStream::Type::Video:
            return StreamInfo::Type::Video;
        case MetadataStream::Type::Audio:
            return StreamInfo::Type::Audio;
        case MetadataStream::Type::Subtitle:
            return StreamInfo::Type::Subtitle;
        case MetadataStream::Type::Data:
            return StreamInfo::Type::Data;
        case MetadataStream::Type::Unknown:
        default:
            return StreamInfo::Type::Unknown;
    }
}

SampleFormat convert_sample_format(i32 bits_per_sample) {
    switch (bits_per_sample) {
        case 8:
            return SampleFormat::U8;
        case 16:
            return SampleFormat::S16;
        case 24:
        case 32:
            return SampleFormat::S32;
        case 64:
            return SampleFormat::F64;
        default:
            return SampleFormat::None;
    }
}

StreamInfo convert_stream_info(const MetadataStream& stream) {
    StreamInfo out;
    out.index = stream.index;
    out.type = convert_stream_type(stream.type);
    out.codec_name = stream.codec_name;
    out.width = stream.width;
    out.height = stream.height;
    out.frame_rate = stream.frame_rate > 0.0 ? Rational::from_double(stream.frame_rate) : Rational{};
    out.time_base = stream.frame_rate > 0.0 ? Rational::from_double(1.0 / stream.frame_rate) : Rational{};
    out.sample_rate = stream.sample_rate;
    out.channels = stream.channels;
    out.sample_format = convert_sample_format(stream.bits_per_sample);
    out.duration = stream.duration_seconds > 0.0 ? Rational::from_double(stream.duration_seconds) : Rational{};
    out.total_frames = stream.frame_count;
    out.bitrate = stream.bitrate;
    out.pixel_format = PixelFormat::None;
    out.color_space = ColorSpace::None;
    return out;
}

MediaInfo convert_media_info(const media_fmt::MediaMetadata& metadata) {
    MediaInfo info;
    info.path = metadata.file_path;
    info.duration = metadata.duration_seconds > 0.0
        ? Rational::from_double(metadata.duration_seconds)
        : Rational{};
    info.file_size = metadata.file_size;
    info.format_name = format_name(metadata.container);
    info.streams.reserve(metadata.streams.size());
    for (const auto& stream : metadata.streams) {
        info.streams.push_back(convert_stream_info(stream));
    }
    return info;
}

Result<std::shared_ptr<img::Image>> make_rgba_image(i32 width, i32 height) {
    return img::Image::create(width, height, PixelFormat::RGBA8);
}

void write_pixel(img::Image& image, i32 x, i32 y, u8 r, u8 g, u8 b, u8 a = 255) {
    if (x < 0 || y < 0 || x >= image.width() || y >= image.height()) {
        return;
    }
    u8* pixel = image.row(y) + static_cast<size_t>(x) * 4;
    pixel[0] = r;
    pixel[1] = g;
    pixel[2] = b;
    pixel[3] = a;
}

} // namespace

TestPatternDecoder::TestPatternDecoder() = default;

TestPatternDecoder::TestPatternDecoder(Config config)
    : config_(std::move(config)) {}

Result<std::shared_ptr<img::Image>> TestPatternDecoder::decode_frame(i64 frame_number) {
    if (frame_number < 0 || frame_number >= config_.total_frames) {
        return Status::invalid_argument("frame number out of range", std::string(kMediaIoDomain));
    }

    switch (frame_number % 3) {
        case 0:
            return generate_color_bars(frame_number);
        case 1:
            return generate_countdown(frame_number);
        default:
            return generate_moving_gradient(frame_number);
    }
}

f64 TestPatternDecoder::duration_seconds() const {
    const f64 fps = config_.frame_rate.to_double();
    if (fps <= 0.0) {
        return 0.0;
    }
    return static_cast<f64>(config_.total_frames) / fps;
}

std::shared_ptr<img::Image> TestPatternDecoder::generate_color_bars(i64 frame) {
    auto image_result = make_rgba_image(config_.width, config_.height);
    if (!image_result.ok()) {
        return nullptr;
    }

    auto image = image_result.value();
    static constexpr std::array<std::array<u8, 3>, 8> kBars = {{
        {255, 255, 255},
        {255, 255, 0},
        {0, 255, 255},
        {0, 255, 0},
        {255, 0, 255},
        {255, 0, 0},
        {0, 0, 255},
        {0, 0, 0},
    }};

    const i32 bar_width = std::max<i32>(1, config_.width / static_cast<i32>(kBars.size()));
    for (i32 y = 0; y < config_.height; ++y) {
        for (i32 x = 0; x < config_.width; ++x) {
            const size_t index =
                std::min<size_t>(kBars.size() - 1, static_cast<size_t>(x / bar_width));
            const auto& rgb = kBars[index];
            write_pixel(*image, x, y, rgb[0], rgb[1], rgb[2]);
        }
    }

    const i32 marker_x = static_cast<i32>(frame % std::max<i64>(1, config_.width));
    for (i32 y = 0; y < config_.height; ++y) {
        write_pixel(*image, marker_x, y, 255, 128, 0);
    }

    return image;
}

std::shared_ptr<img::Image> TestPatternDecoder::generate_countdown(i64 frame) {
    auto image_result = make_rgba_image(config_.width, config_.height);
    if (!image_result.ok()) {
        return nullptr;
    }

    auto image = image_result.value();
    image->fill(0.08f, 0.08f, 0.08f, 1.0f);

    const i32 cx = config_.width / 2;
    const i32 cy = config_.height / 2;
    const i32 radius = std::max(8, std::min(config_.width, config_.height) / 3);
    const i32 number = static_cast<i32>(config_.total_frames - frame - 1) % 10;

    for (i32 y = 0; y < config_.height; ++y) {
        for (i32 x = 0; x < config_.width; ++x) {
            const i32 dx = x - cx;
            const i32 dy = y - cy;
            const i32 dist2 = dx * dx + dy * dy;
            if (dist2 <= radius * radius && dist2 >= (radius - 4) * (radius - 4)) {
                write_pixel(*image, x, y, 220, 220, 220);
            }
        }
    }

    for (i32 x = 0; x < config_.width; ++x) {
        write_pixel(*image, x, cy, 96, 96, 96);
    }
    for (i32 y = 0; y < config_.height; ++y) {
        write_pixel(*image, cx, y, 96, 96, 96);
    }

    const i32 box_half = std::max(12, std::min(config_.width, config_.height) / 10);
    for (i32 y = cy - box_half; y <= cy + box_half; ++y) {
        for (i32 x = cx - box_half; x <= cx + box_half; ++x) {
            write_pixel(*image, x, y, 20 * number, 220 - 18 * number, 48 + 16 * number);
        }
    }

    return image;
}

std::shared_ptr<img::Image> TestPatternDecoder::generate_moving_gradient(i64 frame) {
    auto image_result = make_rgba_image(config_.width, config_.height);
    if (!image_result.ok()) {
        return nullptr;
    }

    auto image = image_result.value();
    const f64 frame_phase = static_cast<f64>(frame % 120) / 120.0;
    for (i32 y = 0; y < config_.height; ++y) {
        const f64 v = config_.height > 1
            ? static_cast<f64>(y) / static_cast<f64>(config_.height - 1)
            : 0.0;
        for (i32 x = 0; x < config_.width; ++x) {
            const f64 u = config_.width > 1
                ? static_cast<f64>(x) / static_cast<f64>(config_.width - 1)
                : 0.0;
            const u8 r = static_cast<u8>(std::clamp((u + frame_phase) * 255.0, 0.0, 255.0));
            const u8 g = static_cast<u8>(std::clamp((1.0 - u) * 255.0, 0.0, 255.0));
            const u8 b = static_cast<u8>(std::clamp(v * 255.0, 0.0, 255.0));
            write_pixel(*image, x, y, r, g, b);
        }
    }

    return image;
}

DecoderCache::DecoderCache(i32 max_decoders)
    : max_decoders_(std::max(1, max_decoders)) {}

DecoderCache::~DecoderCache() {
    flush();
}

DecoderPtr DecoderCache::get(const std::string& path, i32 stream_index) {
    auto result = get_result(path, stream_index);
    return result.ok() ? result.value() : nullptr;
}

Result<DecoderPtr> DecoderCache::get_result(const std::string& path, i32 stream_index) {
    if (path.empty()) {
        return Status::invalid_argument("Decoder path cannot be empty", std::string(kMediaIoDomain));
    }

    std::scoped_lock lock(mutex_);
    for (auto& entry : entries_) {
        if (!entry.in_use && entry.path == path && entry.stream_index == stream_index &&
            entry.decoder != nullptr && entry.decoder->is_open()) {
            entry.in_use = true;
            return entry.decoder;
        }
    }

    DecoderPtr decoder = ffmpeg::create_decoder();
    if (!decoder) {
        return Status::unsupported("No decoder backend is available", std::string(kMediaIoDomain));
    }
    if (!decoder->open(path, stream_index)) {
        return Status::io_error("Failed to open decoder for: " + path, std::string(kMediaIoDomain));
    }

    auto slot = std::find_if(entries_.begin(), entries_.end(), [](const Entry& entry) {
        return !entry.in_use;
    });
    if (slot == entries_.end()) {
        if (static_cast<i32>(entries_.size()) >= max_decoders_) {
            return Status::resource_exhausted("No decoder cache slots available",
                                              std::string(kMediaIoDomain));
        }
        entries_.push_back({});
        slot = std::prev(entries_.end());
    }

    slot->path = path;
    slot->stream_index = stream_index;
    slot->decoder = decoder;
    slot->in_use = true;
    return decoder;
}

void DecoderCache::release(DecoderPtr decoder) {
    if (!decoder) {
        return;
    }

    std::scoped_lock lock(mutex_);
    for (auto& entry : entries_) {
        if (entry.decoder == decoder) {
            entry.in_use = false;
            return;
        }
    }
}

void DecoderCache::flush() {
    std::scoped_lock lock(mutex_);
    for (auto& entry : entries_) {
        if (entry.decoder) {
            entry.decoder->close();
        }
    }
    entries_.clear();
}

MediaInfo MediaProbe::probe(const std::string& path) {
    auto result = probe_result(path);
    if (!result.ok()) {
        MediaInfo info;
        info.path = path;
        return info;
    }
    return result.value();
}

Result<MediaInfo> MediaProbe::probe_result(const std::string& path) {
    if (path.empty()) {
        return Status::invalid_argument("Media path cannot be empty", std::string(kMediaIoDomain));
    }
    if (!std::filesystem::exists(std::filesystem::u8path(path))) {
        return Status::io_error("Media file not found: " + path, std::string(kMediaIoDomain));
    }

    auto metadata = media_fmt::probe(path);
    if (!metadata.ok()) {
        return metadata.error();
    }

    return convert_media_info(metadata.value());
}

bool MediaProbe::is_supported(const std::string& path) {
    return media_fmt::detect_by_extension(path).format != MetadataFormat::Unknown;
}

std::vector<std::string> MediaProbe::supported_formats() {
    auto extensions = media_fmt::supported_extensions(true, true, true);
    std::sort(extensions.begin(), extensions.end());
    extensions.erase(std::unique(extensions.begin(), extensions.end()), extensions.end());
    return extensions;
}

namespace ffmpeg {

#ifndef HOLA_WITH_FFMPEG

DecoderPtr create_decoder() {
    return nullptr;
}

EncoderPtr create_encoder() {
    return nullptr;
}

#endif

} // namespace ffmpeg

} // namespace hola
