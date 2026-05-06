#include "hola/media/proxy_transcode.h"

#include "hola/core/logger.h"
#include "hola/core/path_utils.h"
#include "hola/img/io.h"
#include "hola/img/resize.h"
#include "hola/media/media_io.h"
#include "hola/media_fmt/format_detect.h"
#include "hola/media_fmt/thumbnail.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <limits>
#include <unordered_set>
#include <utility>

namespace hola::media {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view k_domain = "media.proxy_transcode";

struct ResolvedProxyRequest {
    StableId asset_id;
    AssetInfo asset;
    ProxyProfile profile;
    ProxyMediaKind media_kind = ProxyMediaKind::Unknown;
    std::string output_path;
};

struct SizedImage {
    std::shared_ptr<img::Image> image;
    i32 width = 0;
    i32 height = 0;
};

Result<void> check_cancelled(CancelToken* cancel) {
    if (cancel != nullptr && cancel->is_cancelled()) {
        const std::string reason = cancel->cancel_reason();
        return Status::cancelled(
            reason.empty() ? "Proxy transcode cancelled"
                           : "Proxy transcode cancelled: " + reason,
            std::string(k_domain));
    }
    return {};
}

std::string to_lower_ascii(std::string_view text) {
    std::string lowered(text);
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return lowered;
}

bool is_reserved_windows_device_name(std::string_view text) {
    size_t stem_end = text.find('.');
    if (stem_end == std::string_view::npos) {
        stem_end = text.size();
    }

    std::string stem = to_lower_ascii(text.substr(0, stem_end));
    while (!stem.empty() && (stem.back() == ' ' || stem.back() == '.')) {
        stem.pop_back();
    }
    if (stem.empty()) {
        return false;
    }

    static const std::unordered_set<std::string> k_reserved = {
        "con",  "prn",  "aux",  "nul",
        "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
        "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9",
    };
    return k_reserved.contains(stem);
}

std::string sanitize_path_component(std::string_view text,
                                    std::string_view fallback = "proxy") {
    std::string sanitized;
    sanitized.reserve(text.size());

    for (char ch : text) {
        switch (ch) {
            case '<':
            case '>':
            case ':':
            case '"':
            case '/':
            case '\\':
            case '|':
            case '?':
            case '*':
                sanitized.push_back('_');
                break;
            default:
                sanitized.push_back(static_cast<unsigned char>(ch) < 32u ? '_' : ch);
                break;
        }
    }

    while (!sanitized.empty() && (sanitized.back() == ' ' || sanitized.back() == '.')) {
        sanitized.pop_back();
    }
    if (sanitized.empty()) {
        sanitized = std::string(fallback);
    }
    if (is_reserved_windows_device_name(sanitized)) {
        sanitized.insert(sanitized.begin(), '_');
    }
    return sanitized;
}

std::string normalize_extension(std::string extension, std::string_view fallback) {
    if (extension.empty()) {
        extension = std::string(fallback);
    }
    if (!extension.empty() && extension.front() != '.') {
        extension.insert(extension.begin(), '.');
    }
    return to_lower_ascii(extension);
}

ProxyMediaKind infer_kind_from_format(const media_fmt::FormatInfo& format_info) {
    if (format_info.is_image) {
        return ProxyMediaKind::Image;
    }
    if (format_info.is_video) {
        return ProxyMediaKind::Video;
    }
    if (format_info.is_audio) {
        return ProxyMediaKind::Audio;
    }
    return ProxyMediaKind::Unknown;
}

ProxyMediaKind infer_kind_from_asset(const AssetInfo& asset) {
    const std::string media_type = to_lower_ascii(asset.media_type);
    if (media_type == "image" || media_type == "image_sequence") {
        return ProxyMediaKind::Image;
    }
    if (media_type == "audio") {
        return ProxyMediaKind::Audio;
    }
    if (media_type == "video") {
        return ProxyMediaKind::Video;
    }
    return ProxyMediaKind::Unknown;
}

ProxyMediaKind infer_kind_from_probe(const MediaInfo& info) {
    if (info.first_video_stream() != nullptr) {
        return ProxyMediaKind::Video;
    }
    if (info.first_audio_stream() != nullptr) {
        return ProxyMediaKind::Audio;
    }
    return ProxyMediaKind::Unknown;
}

ProxyMediaKind infer_media_kind(const AssetInfo& asset, std::string_view source_path) {
    if (const ProxyMediaKind from_asset = infer_kind_from_asset(asset);
        from_asset != ProxyMediaKind::Unknown) {
        return from_asset;
    }

    const auto format_info = media_fmt::detect_by_extension(source_path);
    if (const ProxyMediaKind from_format = infer_kind_from_format(format_info);
        from_format != ProxyMediaKind::Unknown) {
        return from_format;
    }

    return ProxyMediaKind::Unknown;
}

std::string kind_subdirectory(ProxyMediaKind kind) {
    switch (kind) {
        case ProxyMediaKind::Image: return "images";
        case ProxyMediaKind::Audio: return "audio";
        case ProxyMediaKind::Video: return "video";
        case ProxyMediaKind::Unknown:
        default:
            return "media";
    }
}

std::string default_extension_for_kind(ProxyMediaKind kind, const ProxyProfile& profile) {
    switch (kind) {
        case ProxyMediaKind::Image:
            return normalize_extension(profile.image_extension, ".bmp");
        case ProxyMediaKind::Audio:
            return normalize_extension(profile.audio_extension, ".m4a");
        case ProxyMediaKind::Video:
            return normalize_extension(profile.video_extension, ".mp4");
        case ProxyMediaKind::Unknown:
        default:
            return ".bin";
    }
}

Result<AssetInfo> resolve_asset_info(const ProxyRequest& request,
                                     AssetRegistry* registry,
                                     StableId& asset_id) {
    AssetInfo asset = request.asset;
    asset_id = request.asset_id.is_nil() ? asset.id : request.asset_id;

    if ((asset.source_path.empty() || asset.name.empty() || asset.media_type.empty()) &&
        registry != nullptr &&
        !asset_id.is_nil()) {
        const AssetInfo* registered = registry->find(asset_id);
        if (registered == nullptr) {
            return Status::not_found(
                "Asset not found in registry: " + asset_id.to_string(),
                std::string(k_domain));
        }
        if (asset.source_path.empty()) asset.source_path = registered->source_path;
        if (asset.name.empty()) asset.name = registered->name;
        if (asset.media_type.empty()) asset.media_type = registered->media_type;
        if (asset.proxy_path.empty()) asset.proxy_path = registered->proxy_path;
        if (asset.id.is_nil()) asset.id = registered->id;
        if (asset_id.is_nil()) asset_id = registered->id;
    }

    if (asset.source_path.empty()) {
        return Status::invalid_argument(
            "Proxy transcode requires an asset source_path",
            std::string(k_domain));
    }
    if (asset.name.empty()) {
        asset.name = std::string(path::stem(asset.source_path));
    }
    if (asset.id.is_nil()) {
        asset.id = asset_id;
    }
    return asset;
}

Result<std::string> build_output_path(const AssetInfo& asset,
                                      const StableId& asset_id,
                                      ProxyMediaKind media_kind,
                                      const ProxyProfile& profile) {
    const std::string source_parent = std::string(path::parent(asset.source_path));
    const std::string root = profile.output_root.empty()
        ? path::normalize((fs::path(source_parent) / "_hola_proxy").generic_string())
        : path::normalize(profile.output_root);

    fs::path output_root{root};
    output_root /= fs::path(kind_subdirectory(media_kind));

    std::string file_name = sanitize_path_component(asset.name, "asset") + "_" +
        sanitize_path_component(profile.name, "proxy");
    if (!asset_id.is_nil()) {
        file_name += "_" + asset_id.to_string();
    }
    file_name += default_extension_for_kind(media_kind, profile);

    return path::normalize((output_root / fs::path(file_name)).generic_string());
}

Result<std::string> resolve_output_path(const ProxyRequest& request,
                                        const AssetInfo& asset,
                                        const StableId& asset_id,
                                        ProxyMediaKind media_kind) {
    if (request.output_path.empty()) {
        return build_output_path(asset, asset_id, media_kind, request.profile);
    }

    fs::path output{request.output_path};
    if (!path::is_absolute(request.output_path)) {
        if (!request.profile.output_root.empty()) {
            output = fs::path(request.profile.output_root) / output;
        } else {
            output = fs::path(std::string(path::parent(asset.source_path))) / output;
        }
    }

    if (!output.has_extension()) {
        output += default_extension_for_kind(media_kind, request.profile);
    }
    return path::normalize(output.generic_string());
}

Result<ResolvedProxyRequest> resolve_request(const ProxyRequest& request,
                                             AssetRegistry* registry) {
    ResolvedProxyRequest resolved;

    StableId asset_id;
    auto asset_result = resolve_asset_info(request, registry, asset_id);
    if (!asset_result) {
        return asset_result.error();
    }

    resolved.asset = std::move(asset_result.value());
    resolved.profile = request.profile;
    resolved.asset_id = asset_id.is_nil() ? resolved.asset.id : asset_id;

    if (!path::is_file(resolved.asset.source_path)) {
        return Status::not_found(
            "Proxy source file does not exist: " + resolved.asset.source_path,
            std::string(k_domain));
    }

    resolved.media_kind = infer_media_kind(resolved.asset, resolved.asset.source_path);
    if (resolved.media_kind == ProxyMediaKind::Unknown) {
        auto probe_result = MediaProbe::probe_result(resolved.asset.source_path);
        if (probe_result) {
            resolved.media_kind = infer_kind_from_probe(probe_result.value());
        }
    }
    if (resolved.media_kind == ProxyMediaKind::Unknown) {
        return Status::unsupported(
            "Unable to determine proxy media kind for: " + resolved.asset.source_path,
            std::string(k_domain));
    }

    auto output_path_result = resolve_output_path(request,
                                                  resolved.asset,
                                                  resolved.asset_id,
                                                  resolved.media_kind);
    if (!output_path_result) {
        return output_path_result.error();
    }
    resolved.output_path = std::move(output_path_result.value());
    return resolved;
}

void emit_progress(Signal<ProxyProgress>* progress,
                   const ResolvedProxyRequest& request,
                   i32 asset_index,
                   i32 asset_count,
                   i64 units_done,
                   i64 units_total,
                   std::string_view message) {
    if (progress == nullptr) {
        return;
    }

    ProxyProgress update;
    update.asset_id = request.asset_id;
    update.asset_index = asset_index;
    update.asset_count = asset_count;
    update.media_kind = request.media_kind;
    update.source_path = request.asset.source_path;
    update.destination_path = request.output_path;
    update.units_done = std::max<i64>(0, units_done);
    update.units_total = std::max<i64>(0, units_total);
    if (update.units_total > 0) {
        update.asset_percent = std::clamp(
            static_cast<f64>(update.units_done) / static_cast<f64>(update.units_total),
            0.0,
            1.0);
    }
    if (asset_count > 0) {
        update.total_percent =
            (static_cast<f64>(std::max(0, asset_index - 1)) + update.asset_percent) /
            static_cast<f64>(asset_count);
    }
    update.message = std::string(message);
    progress->emit(update);
}

Result<void> update_registry_proxy_path(const ResolvedProxyRequest& request,
                                        AssetRegistry* registry,
                                        std::string_view proxy_path) {
    if (registry == nullptr || !request.profile.update_registry || request.asset_id.is_nil()) {
        return {};
    }

    const AssetInfo* registered = registry->find(request.asset_id);
    if (registered == nullptr) {
        return Status::not_found(
            "Cannot update proxy path for missing asset: " + request.asset_id.to_string(),
            std::string(k_domain));
    }

    AssetInfo updated = *registered;
    updated.proxy_path = std::string(proxy_path);
    return registry->update(request.asset_id, updated);
}

void populate_result_from_probe(ProxyResult& result, const MediaInfo& info) {
    if (const StreamInfo* video = info.first_video_stream()) {
        result.output_width = video->width;
        result.output_height = video->height;
    }
    if (const StreamInfo* audio = info.first_audio_stream()) {
        result.output_sample_rate = audio->sample_rate;
    }
}

Result<MediaInfo> verify_proxy_output(std::string_view output_path) {
    auto probe_result = MediaProbe::probe_result(std::string(output_path));
    if (!probe_result) {
        return Status::io_error(
            "Generated proxy could not be probed: " + std::string(output_path) +
                " (" + probe_result.error().to_string() + ")",
            std::string(k_domain));
    }
    return probe_result;
}

std::pair<i32, i32> fit_dimensions(i32 src_width,
                                   i32 src_height,
                                   i32 max_width,
                                   i32 max_height,
                                   bool require_even) {
    if (src_width <= 0 || src_height <= 0) {
        return {0, 0};
    }

    if (max_width <= 0) {
        max_width = src_width;
    }
    if (max_height <= 0) {
        max_height = src_height;
    }

    const f64 scale_x = static_cast<f64>(max_width) / static_cast<f64>(src_width);
    const f64 scale_y = static_cast<f64>(max_height) / static_cast<f64>(src_height);
    const f64 scale = std::min(1.0, std::min(scale_x, scale_y));

    i32 dst_width = std::max(1, static_cast<i32>(std::llround(static_cast<f64>(src_width) * scale)));
    i32 dst_height = std::max(1, static_cast<i32>(std::llround(static_cast<f64>(src_height) * scale)));

    if (require_even) {
        if (dst_width > 1 && (dst_width % 2) != 0) {
            --dst_width;
        }
        if (dst_height > 1 && (dst_height % 2) != 0) {
            --dst_height;
        }
    }

    return {std::max(1, dst_width), std::max(1, dst_height)};
}

Result<SizedImage> load_and_scale_image_proxy(const ResolvedProxyRequest& request) {
    media_fmt::ThumbnailParams thumb_params;
    thumb_params.max_width = std::max(1, request.profile.max_width);
    thumb_params.max_height = std::max(1, request.profile.max_height);
    thumb_params.maintain_aspect = true;
    thumb_params.apply_orientation = true;

    auto thumb_result = media_fmt::generate_thumbnail(request.asset.source_path, thumb_params);
    if (thumb_result) {
        SizedImage sized;
        sized.image = thumb_result.value();
        sized.width = sized.image->width();
        sized.height = sized.image->height();
        return sized;
    }

    auto load_result = img::load_image(request.asset.source_path);
    if (!load_result) {
        return thumb_result.error();
    }

    auto [dst_width, dst_height] = fit_dimensions(load_result.value()->width(),
                                                  load_result.value()->height(),
                                                  request.profile.max_width,
                                                  request.profile.max_height,
                                                  false);

    img::ResizeParams resize_params;
    resize_params.dst_width = dst_width;
    resize_params.dst_height = dst_height;
    resize_params.filter = img::FilterMode::Lanczos3;

    auto resized = img::resize(*load_result.value(), resize_params);
    if (!resized) {
        return resized.error();
    }

    SizedImage sized;
    sized.image = resized.value();
    sized.width = dst_width;
    sized.height = dst_height;
    return sized;
}

Result<ProxyResult> generate_image_proxy(const ResolvedProxyRequest& request,
                                         AssetRegistry* registry,
                                         Signal<ProxyProgress>* progress,
                                         CancelToken* cancel,
                                         i32 asset_index,
                                         i32 asset_count) {
    HOLA_TRY(check_cancelled(cancel));
    emit_progress(progress, request, asset_index, asset_count, 0, 1, "loading_image");

    auto sized_image = load_and_scale_image_proxy(request);
    if (!sized_image) {
        return sized_image.error();
    }

    HOLA_TRY(check_cancelled(cancel));
    HOLA_TRY(path::create_directories(std::string(path::parent(request.output_path))));

    auto save_result = img::save_image(*sized_image.value().image, request.output_path);
    if (!save_result) {
        return save_result.error();
    }

    auto verify_result = verify_proxy_output(request.output_path);
    if (!verify_result) {
        return verify_result.error();
    }

    ProxyResult result;
    result.asset_id = request.asset_id;
    result.state = ProxyTaskState::Completed;
    result.media_kind = ProxyMediaKind::Image;
    result.source_path = request.asset.source_path;
    result.destination_path = request.output_path;
    result.output_width = sized_image.value().width;
    result.output_height = sized_image.value().height;
    populate_result_from_probe(result, verify_result.value());

    auto registry_update = update_registry_proxy_path(request, registry, request.output_path);
    if (!registry_update) {
        return registry_update.error();
    }
    result.registry_updated = registry != nullptr && request.profile.update_registry && !request.asset_id.is_nil();

    emit_progress(progress, request, asset_index, asset_count, 1, 1, "completed");
    return result;
}

f64 select_duration_seconds(const MediaInfo& info) {
    f64 duration = info.duration.to_double();
    if (duration > 0.0) {
        return duration;
    }

    for (const auto& stream : info.streams) {
        duration = std::max(duration, stream.duration.to_double());
    }
    return duration;
}

Rational choose_output_frame_rate(const StreamInfo& video_stream,
                                  const ProxyProfile& profile) {
    Rational frame_rate = video_stream.frame_rate;
    if (frame_rate.is_null() || frame_rate.to_double() <= 0.0) {
        frame_rate = Rational(30, 1);
    }

    if (!profile.max_frame_rate.is_null() &&
        profile.max_frame_rate.to_double() > 0.0 &&
        frame_rate.to_double() > profile.max_frame_rate.to_double()) {
        return profile.max_frame_rate;
    }
    return frame_rate;
}

f64 frame_time_seconds(const DecodedFrame& frame, i64 ordinal, f64 fallback_step) {
    if (!frame.time.is_null()) {
        return std::max(0.0, frame.time.to_double());
    }
    if (frame.pts > 0 && fallback_step > 0.0) {
        return static_cast<f64>(frame.pts) * fallback_step;
    }
    if (fallback_step > 0.0) {
        return static_cast<f64>(ordinal) * fallback_step;
    }
    return static_cast<f64>(ordinal);
}

Result<ProxyResult> generate_av_proxy(const ResolvedProxyRequest& request,
                                      AssetRegistry* registry,
                                      Signal<ProxyProgress>* progress,
                                      CancelToken* cancel,
                                      i32 asset_index,
                                      i32 asset_count) {
    HOLA_TRY(check_cancelled(cancel));

    auto source_probe = MediaProbe::probe_result(request.asset.source_path);
    if (!source_probe) {
        return source_probe.error();
    }

    const StreamInfo* source_video = source_probe.value().first_video_stream();
    const StreamInfo* source_audio = source_probe.value().first_audio_stream();

    const bool want_video = request.media_kind == ProxyMediaKind::Video && source_video != nullptr;
    const bool want_audio = request.profile.include_audio && source_audio != nullptr;
    if (!want_video && !want_audio) {
        return Status::unsupported(
            "No transcodable streams found for proxy generation: " + request.asset.source_path,
            std::string(k_domain));
    }

    DecoderPtr video_decoder;
    DecoderPtr audio_decoder;

    if (want_video) {
        video_decoder = ffmpeg::create_decoder();
        if (!video_decoder) {
            return Status::unsupported(
                "Video proxy generation requires FFmpeg support",
                std::string(k_domain));
        }
        if (!video_decoder->open(request.asset.source_path, source_video->index)) {
            return Status::io_error(
                "Failed to open video decoder for: " + request.asset.source_path,
                std::string(k_domain));
        }
    }

    if (want_audio) {
        audio_decoder = ffmpeg::create_decoder();
        if (!audio_decoder) {
            return Status::unsupported(
                "Audio proxy generation requires FFmpeg support",
                std::string(k_domain));
        }
        if (!audio_decoder->open(request.asset.source_path, source_audio->index)) {
            return Status::io_error(
                "Failed to open audio decoder for: " + request.asset.source_path,
                std::string(k_domain));
        }
    }

    EncoderPtr encoder = ffmpeg::create_encoder();
    if (!encoder) {
        return Status::unsupported(
            "Proxy encoding requires FFmpeg support",
            std::string(k_domain));
    }

    Encoder::Config config;
    config.path = request.output_path;
    config.quality = request.profile.quality;
    config.audio_bitrate = request.profile.audio_bitrate;
    config.video_bitrate = request.profile.video_bitrate;

    Rational output_frame_rate(30, 1);
    if (want_video) {
        auto [dst_width, dst_height] = fit_dimensions(source_video->width,
                                                      source_video->height,
                                                      request.profile.max_width,
                                                      request.profile.max_height,
                                                      true);
        if (dst_width <= 0 || dst_height <= 0) {
            return Status::invalid_argument(
                "Invalid proxy dimensions requested for video asset",
                std::string(k_domain));
        }

        output_frame_rate = choose_output_frame_rate(*source_video, request.profile);
        config.video_codec = request.profile.video_codec;
        config.video.width = dst_width;
        config.video.height = dst_height;
        config.video.format = PixelFormat::RGBA8;
        config.video.color_space = source_video->color_space;
        config.video.bit_depth = 8;
        config.frame_rate = output_frame_rate;
    }

    if (want_audio) {
        config.audio_codec = request.profile.audio_codec;
        config.audio.sample_rate = request.profile.audio_sample_rate > 0
            ? request.profile.audio_sample_rate
            : 48'000;
        config.audio.channels = std::max(1, source_audio->channels);
        config.audio.format = SampleFormat::F32P;
    }

    HOLA_TRY(path::create_directories(std::string(path::parent(request.output_path))));
    if (!encoder->open(config)) {
        return Status::io_error(
            "Failed to open proxy encoder for: " + request.output_path,
            std::string(k_domain));
    }

    const f64 source_duration_seconds = select_duration_seconds(source_probe.value());
    const i64 progress_total_units = source_duration_seconds > 0.0
        ? std::max<i64>(1, static_cast<i64>(std::llround(source_duration_seconds * 1000.0)))
        : 0;

    emit_progress(progress, request, asset_index, asset_count, 0, progress_total_units, "transcoding");

    DecodedFrame next_video;
    DecodedFrame next_audio;
    bool has_next_video = want_video && video_decoder->decode_next(next_video);
    bool has_next_audio = want_audio && audio_decoder->decode_next(next_audio);
    i64 video_ordinal = 0;
    i64 audio_ordinal = 0;
    i64 written_video_frames = 0;
    i64 written_audio_frames = 0;

    const f64 source_video_rate = (want_video && !source_video->frame_rate.is_null() &&
                                   source_video->frame_rate.to_double() > 0.0)
        ? source_video->frame_rate.to_double()
        : 0.0;
    const f64 source_video_step = source_video_rate > 0.0 ? (1.0 / source_video_rate) : 0.0;
    const f64 target_video_rate = output_frame_rate.to_double();
    const f64 target_video_step = target_video_rate > 0.0 ? (1.0 / target_video_rate) : 0.0;
    f64 next_video_write_time = 0.0;
    f64 latest_progress_time = 0.0;

    while (has_next_video || has_next_audio) {
        HOLA_TRY(check_cancelled(cancel));

        const f64 video_time = has_next_video
            ? frame_time_seconds(next_video, video_ordinal, source_video_step)
            : std::numeric_limits<f64>::infinity();
        const f64 audio_time = has_next_audio
            ? frame_time_seconds(next_audio, audio_ordinal, 0.0)
            : std::numeric_limits<f64>::infinity();

        const bool use_video = has_next_video && (!has_next_audio || video_time <= audio_time);
        if (use_video) {
            const bool should_write = written_video_frames == 0 ||
                target_video_step <= 0.0 ||
                video_time + 1e-6 >= next_video_write_time;
            if (should_write) {
                if (!encoder->write_video_frame(next_video)) {
                    return Status::io_error(
                        "Failed while writing proxy video frame to: " + request.output_path,
                        std::string(k_domain));
                }
                ++written_video_frames;
                if (target_video_step > 0.0) {
                    next_video_write_time = (written_video_frames == 1)
                        ? target_video_step
                        : next_video_write_time + target_video_step;
                }
            }
            latest_progress_time = std::max(latest_progress_time, video_time);
            ++video_ordinal;
            has_next_video = video_decoder->decode_next(next_video);
        } else {
            if (!encoder->write_audio_samples(next_audio.data, next_audio.width)) {
                return Status::io_error(
                    "Failed while writing proxy audio samples to: " + request.output_path,
                    std::string(k_domain));
            }
            ++written_audio_frames;
            latest_progress_time = std::max(latest_progress_time, audio_time);
            ++audio_ordinal;
            has_next_audio = audio_decoder->decode_next(next_audio);
        }

        if (progress_total_units > 0) {
            const i64 units_done = std::clamp(
                static_cast<i64>(std::llround(latest_progress_time * 1000.0)),
                static_cast<i64>(0),
                progress_total_units);
            emit_progress(progress,
                          request,
                          asset_index,
                          asset_count,
                          units_done,
                          progress_total_units,
                          use_video ? "transcoding_video" : "transcoding_audio");
        }
    }

    if (!encoder->finalize()) {
        return Status::io_error(
            "Failed to finalize proxy output: " + request.output_path,
            std::string(k_domain));
    }

    auto verify_result = verify_proxy_output(request.output_path);
    if (!verify_result) {
        return verify_result.error();
    }

    ProxyResult result;
    result.asset_id = request.asset_id;
    result.state = ProxyTaskState::Completed;
    result.media_kind = request.media_kind;
    result.source_path = request.asset.source_path;
    result.destination_path = request.output_path;
    result.video_frames_written = written_video_frames;
    result.audio_frames_written = written_audio_frames;
    populate_result_from_probe(result, verify_result.value());

    auto registry_update = update_registry_proxy_path(request, registry, request.output_path);
    if (!registry_update) {
        return registry_update.error();
    }
    result.registry_updated = registry != nullptr && request.profile.update_registry && !request.asset_id.is_nil();

    emit_progress(progress,
                  request,
                  asset_index,
                  asset_count,
                  progress_total_units,
                  progress_total_units,
                  "completed");
    return result;
}

Result<ProxyResult> try_reuse_existing_proxy(const ResolvedProxyRequest& request,
                                             AssetRegistry* registry,
                                             Signal<ProxyProgress>* progress,
                                             i32 asset_index,
                                             i32 asset_count) {
    if (request.profile.overwrite_existing || !path::is_file(request.output_path)) {
        return Status::not_found("Proxy output requires regeneration", std::string(k_domain));
    }

    auto probe_result = verify_proxy_output(request.output_path);
    if (!probe_result) {
        return probe_result.error();
    }

    ProxyResult result;
    result.asset_id = request.asset_id;
    result.state = ProxyTaskState::Skipped;
    result.media_kind = request.media_kind;
    result.source_path = request.asset.source_path;
    result.destination_path = request.output_path;
    result.detail = "reused_existing_proxy";
    result.reused_existing = true;
    populate_result_from_probe(result, probe_result.value());

    auto registry_update = update_registry_proxy_path(request, registry, request.output_path);
    if (!registry_update) {
        return registry_update.error();
    }
    result.registry_updated = registry != nullptr && request.profile.update_registry && !request.asset_id.is_nil();

    emit_progress(progress, request, asset_index, asset_count, 1, 1, "skipped_existing");
    return result;
}

Result<ProxyResult> run_resolved_request(const ResolvedProxyRequest& request,
                                         AssetRegistry* registry,
                                         Signal<ProxyProgress>* progress,
                                         CancelToken* cancel,
                                         i32 asset_index,
                                         i32 asset_count) {
    if (auto existing = try_reuse_existing_proxy(request, registry, progress, asset_index, asset_count);
        existing.ok()) {
        return existing;
    }

    switch (request.media_kind) {
        case ProxyMediaKind::Image:
            return generate_image_proxy(request, registry, progress, cancel, asset_index, asset_count);
        case ProxyMediaKind::Audio:
        case ProxyMediaKind::Video:
            return generate_av_proxy(request, registry, progress, cancel, asset_index, asset_count);
        case ProxyMediaKind::Unknown:
        default:
            return Status::unsupported("Unsupported proxy media kind", std::string(k_domain));
    }
}

ProxyResult make_failed_result(const ProxyRequest& request,
                               std::string destination_path,
                               Status error) {
    ProxyResult result;
    result.asset_id = request.asset_id.is_nil() ? request.asset.id : request.asset_id;
    result.state = ProxyTaskState::Failed;
    result.media_kind = infer_media_kind(request.asset, request.asset.source_path);
    result.source_path = request.asset.source_path;
    result.destination_path = std::move(destination_path);
    result.detail = error.to_string();
    return result;
}

} // namespace

std::string_view proxy_media_kind_name(ProxyMediaKind kind) {
    switch (kind) {
        case ProxyMediaKind::Image: return "image";
        case ProxyMediaKind::Audio: return "audio";
        case ProxyMediaKind::Video: return "video";
        case ProxyMediaKind::Unknown:
        default:
            return "unknown";
    }
}

std::string_view proxy_task_state_name(ProxyTaskState state) {
    switch (state) {
        case ProxyTaskState::Completed: return "completed";
        case ProxyTaskState::Skipped: return "skipped";
        case ProxyTaskState::Failed: return "failed";
        default: return "unknown";
    }
}

Result<std::string> ProxyTranscoder::make_output_path(const ProxyRequest& request,
                                                      AssetRegistry* registry) {
    auto resolved = resolve_request(request, registry);
    if (!resolved) {
        return resolved.error();
    }
    return resolved.value().output_path;
}

Result<ProxyResult> ProxyTranscoder::run(const ProxyRequest& request,
                                         AssetRegistry* registry,
                                         Signal<ProxyProgress>* progress,
                                         CancelToken* cancel) {
    HOLA_TRY(check_cancelled(cancel));

    auto resolved = resolve_request(request, registry);
    if (!resolved) {
        return resolved.error();
    }

    return run_resolved_request(resolved.value(), registry, progress, cancel, 1, 1);
}

Result<ProxyBatchResult> ProxyTranscoder::run_batch(const ProxyBatchRequest& request,
                                                    AssetRegistry& registry,
                                                    Signal<ProxyProgress>* progress,
                                                    CancelToken* cancel) {
    HOLA_TRY(check_cancelled(cancel));

    std::vector<ProxyRequest> requests;
    requests.reserve(request.asset_ids.empty() ? registry.size() : request.asset_ids.size());

    if (!request.asset_ids.empty()) {
        for (const auto& asset_id : request.asset_ids) {
            const AssetInfo* asset = registry.find(asset_id);

            ProxyRequest item;
            item.asset_id = asset_id;
            item.profile = request.profile;
            if (asset != nullptr) {
                item.asset = *asset;
            }
            requests.push_back(std::move(item));
        }
    } else {
        const auto assets = registry.all_assets();
        for (const AssetInfo* asset : assets) {
            if (asset == nullptr) {
                continue;
            }

            ProxyRequest item;
            item.asset_id = asset->id;
            item.asset = *asset;
            item.profile = request.profile;
            requests.push_back(std::move(item));
        }
    }

    std::sort(requests.begin(), requests.end(), [](const ProxyRequest& lhs, const ProxyRequest& rhs) {
        if (lhs.asset.source_path != rhs.asset.source_path) {
            return lhs.asset.source_path < rhs.asset.source_path;
        }
        return lhs.asset_id < rhs.asset_id;
    });

    ProxyBatchResult batch;
    batch.items.reserve(requests.size());

    const i32 asset_count = static_cast<i32>(requests.size());
    for (i32 index = 0; index < asset_count; ++index) {
        HOLA_TRY(check_cancelled(cancel));

        const ProxyRequest& item_request = requests[static_cast<size_t>(index)];
        auto resolved = resolve_request(item_request, &registry);
        if (!resolved) {
            batch.items.push_back(make_failed_result(item_request, {}, resolved.error()));
            ++batch.failed;
            continue;
        }

        auto item_result = run_resolved_request(resolved.value(),
                                                &registry,
                                                progress,
                                                cancel,
                                                index + 1,
                                                asset_count);
        if (!item_result) {
            if (item_result.error().code() == StatusCode::Cancelled) {
                return item_result.error();
            }

            batch.items.push_back(make_failed_result(item_request,
                                                     resolved.value().output_path,
                                                     item_result.error()));
            ++batch.failed;
            continue;
        }

        if (item_result.value().state == ProxyTaskState::Skipped) {
            ++batch.skipped;
        } else {
            ++batch.completed;
        }
        batch.items.push_back(std::move(item_result.value()));
    }

    return batch;
}

} // namespace hola::media
