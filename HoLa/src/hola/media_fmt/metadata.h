#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/media_fmt/format_detect.h"

#include <map>
#include <string>
#include <vector>

namespace hola::media_fmt {

struct StreamInfo {
    enum class Type { Unknown = 0, Video, Audio, Subtitle, Data };

    i32 index = -1;
    Type type = Type::Unknown;
    std::string codec_name;
    i32 width = 0;
    i32 height = 0;
    f64 frame_rate = 0.0;
    i64 frame_count = 0;
    std::string pixel_format;
    i32 bit_depth = 0;
    i32 sample_rate = 0;
    i32 channels = 0;
    i32 bits_per_sample = 0;
    f64 duration_seconds = 0.0;
    i64 bitrate = 0;
};

struct MediaMetadata {
    ContainerFormat container = ContainerFormat::Unknown;
    std::string file_path;
    i64 file_size = 0;
    f64 duration_seconds = 0.0;
    i64 bitrate = 0;
    std::vector<StreamInfo> streams;
    std::map<std::string, std::string> tags;

    i32 video_stream_count() const;
    i32 audio_stream_count() const;
    const StreamInfo* first_video_stream() const;
    const StreamInfo* first_audio_stream() const;
};

Result<MediaMetadata> probe_wav(const std::string& path);
Result<MediaMetadata> probe_png(const std::string& path);
Result<MediaMetadata> probe_bmp(const std::string& path);
Result<MediaMetadata> probe(const std::string& path);

} // namespace hola::media_fmt
