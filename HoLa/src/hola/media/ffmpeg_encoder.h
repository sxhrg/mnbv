// hola/media/ffmpeg_encoder.h - FFmpeg 编码器完整实现
// 封装 libavformat/libavcodec/libswscale，提供视频/音频编码输出
#pragma once

#include "hola/media/media_io.h"

#ifdef HOLA_WITH_FFMPEG

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/channel_layout.h>
}

namespace hola {

class FFmpegEncoder : public Encoder {
public:
    FFmpegEncoder();
    ~FFmpegEncoder() override;

    bool open(const Config& config) override;
    void close() override;
    bool is_open() const override { return fmt_ctx_ != nullptr; }

    bool write_video_frame(const DecodedFrame& frame) override;
    bool write_audio_samples(const BufferPtr& samples, i32 num_samples) override;
    bool finalize() override;

private:
    bool add_video_stream(const Config& config);
    bool add_audio_stream(const Config& config);
    bool open_video_codec(const Config& config);
    bool open_audio_codec(const Config& config);
    bool encode_and_write(AVCodecContext* ctx, AVFrame* frame, AVStream* stream);

    AVFormatContext*  fmt_ctx_       = nullptr;

    // 视频
    AVCodecContext*   video_ctx_     = nullptr;
    AVStream*         video_stream_  = nullptr;
    SwsContext*       sws_ctx_       = nullptr;
    AVFrame*          video_frame_   = nullptr;  // 编码器输入格式的帧
    i64               video_pts_     = 0;

    // 音频
    AVCodecContext*   audio_ctx_     = nullptr;
    AVStream*         audio_stream_  = nullptr;
    SwrContext*       swr_ctx_       = nullptr;
    AVFrame*          audio_frame_   = nullptr;
    i64               audio_pts_     = 0;
    i32               audio_frame_size_ = 0;

    bool              header_written_ = false;
};

} // namespace hola

#endif // HOLA_WITH_FFMPEG
