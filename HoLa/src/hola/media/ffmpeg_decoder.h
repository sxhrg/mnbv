// hola/media/ffmpeg_decoder.h - FFmpeg 解码器完整实现
// 封装 libavformat/libavcodec/libswscale，提供帧精确解码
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
#include <libavutil/pixdesc.h>
}

namespace hola {

// ---- FFmpeg 像素格式转换工具 ----
PixelFormat av_to_hola_pixel_format(AVPixelFormat fmt);
AVPixelFormat hola_to_av_pixel_format(PixelFormat fmt);
SampleFormat av_to_hola_sample_format(AVSampleFormat fmt);
AVSampleFormat hola_to_av_sample_format(SampleFormat fmt);

// ---- FFmpegDecoder: 完整的视频/音频解码器 ----
class FFmpegDecoder : public Decoder {
public:
    FFmpegDecoder();
    ~FFmpegDecoder() override;

    bool open(const std::string& path, i32 stream_index = -1) override;
    void close() override;
    bool is_open() const override { return fmt_ctx_ != nullptr; }

    const StreamInfo& stream_info() const override { return stream_info_; }

    bool seek(const Rational& time) override;
    bool decode_next(DecodedFrame& frame) override;
    bool decode_at(const Rational& time, DecodedFrame& frame) override;
    void flush() override;

private:
    // 从 AVFrame 转换为 DecodedFrame
    bool convert_video_frame(AVFrame* src, DecodedFrame& dst);
    bool convert_audio_frame(AVFrame* src, DecodedFrame& dst);

    // 读取并解码下一帧（内部）
    bool read_and_decode(AVFrame* frame);

    // 填充 StreamInfo
    void fill_stream_info();

    // 将 AVRational 转为 Rational
    static Rational av_rational(AVRational r) { return Rational(r.num, r.den); }

    AVFormatContext*  fmt_ctx_     = nullptr;
    AVCodecContext*   codec_ctx_   = nullptr;
    SwsContext*       sws_ctx_     = nullptr;
    SwrContext*       swr_ctx_     = nullptr;
    AVFrame*          frame_       = nullptr;
    AVPacket*         packet_      = nullptr;

    i32               stream_idx_  = -1;
    StreamInfo        stream_info_;
    std::string       path_;

    // 目标输出格式（视频统一转为 RGBA32F，音频转为 F32P）
    AVPixelFormat     dst_pix_fmt_ = AV_PIX_FMT_RGBA;
    AVSampleFormat    dst_smp_fmt_ = AV_SAMPLE_FMT_FLTP;
    i32               dst_sample_rate_ = 48000;

    // 上一次 seek 的时间戳，用于避免重复 seek
    i64               last_seek_pts_ = AV_NOPTS_VALUE;
    bool              eof_ = false;
};

} // namespace hola

#endif // HOLA_WITH_FFMPEG
