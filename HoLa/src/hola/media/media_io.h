#pragma once

#include "hola/core/buffer.h"
#include "hola/core/rational.h"
#include "hola/core/status.h"
#include "hola/core/time_range.h"
#include "hola/core/types.h"

#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace hola {

struct StreamInfo {
    enum class Type { Unknown, Video, Audio, Subtitle, Data };

    i32 index = -1;
    Type type = Type::Unknown;
    std::string codec_name;

    i32 width = 0;
    i32 height = 0;
    PixelFormat pixel_format = PixelFormat::None;
    Rational frame_rate;
    Rational time_base;
    ColorSpace color_space = ColorSpace::None;

    i32 sample_rate = 0;
    i32 channels = 0;
    SampleFormat sample_format = SampleFormat::None;

    Rational duration;
    i64 total_frames = 0;
    i64 bitrate = 0;
};

struct MediaInfo {
    std::string path;
    Rational duration;
    i64 file_size = 0;
    std::string format_name;
    std::vector<StreamInfo> streams;

    const StreamInfo* first_video_stream() const {
        for (const auto& stream : streams) {
            if (stream.type == StreamInfo::Type::Video) {
                return &stream;
            }
        }
        return nullptr;
    }

    const StreamInfo* first_audio_stream() const {
        for (const auto& stream : streams) {
            if (stream.type == StreamInfo::Type::Audio) {
                return &stream;
            }
        }
        return nullptr;
    }
};

struct DecodedFrame {
    BufferPtr data;
    i64 pts = 0;
    Rational time;
    i32 width = 0;
    i32 height = 0;
    PixelFormat format = PixelFormat::None;
    i32 linesize[4] = {};
    bool is_key_frame = false;
};

class Decoder {
public:
    virtual ~Decoder() = default;

    virtual bool open(const std::string& path, i32 stream_index = -1) = 0;
    virtual void close() = 0;
    virtual bool is_open() const = 0;
    virtual const StreamInfo& stream_info() const = 0;
    virtual bool seek(const Rational& time) = 0;
    virtual bool decode_next(DecodedFrame& frame) = 0;
    virtual bool decode_at(const Rational& time, DecodedFrame& frame) = 0;
    virtual void flush() = 0;
};

using DecoderPtr = std::shared_ptr<Decoder>;

class Encoder {
public:
    virtual ~Encoder() = default;

    struct Config {
        std::string path;
        std::string format;
        std::string video_codec;
        std::string audio_codec;
        VideoParams video;
        AudioParams audio;
        Rational frame_rate;
        i64 video_bitrate = 0;
        i64 audio_bitrate = 0;
        i32 quality = -1;
    };

    virtual bool open(const Config& config) = 0;
    virtual void close() = 0;
    virtual bool is_open() const = 0;
    virtual bool write_video_frame(const DecodedFrame& frame) = 0;
    virtual bool write_audio_samples(const BufferPtr& samples, i32 num_samples) = 0;
    virtual bool finalize() = 0;
};

using EncoderPtr = std::shared_ptr<Encoder>;

class DecoderCache {
public:
    DecoderCache(i32 max_decoders = 16);
    ~DecoderCache();

    DecoderPtr get(const std::string& path, i32 stream_index);
    Result<DecoderPtr> get_result(const std::string& path, i32 stream_index);
    void release(DecoderPtr decoder);
    void flush();

private:
    struct Entry {
        std::string path;
        i32 stream_index = -1;
        DecoderPtr decoder;
        bool in_use = false;
    };

    std::vector<Entry> entries_;
    i32 max_decoders_ = 0;
    std::mutex mutex_;
};

class MediaProbe {
public:
    static MediaInfo probe(const std::string& path);
    static Result<MediaInfo> probe_result(const std::string& path);
    static bool is_supported(const std::string& path);
    static std::vector<std::string> supported_formats();
};

namespace ffmpeg {
DecoderPtr create_decoder();
EncoderPtr create_encoder();
} // namespace ffmpeg

} // namespace hola
