// hola/media/ffmpeg_decoder.cpp - FFmpeg 解码器完整实现
#include "hola/media/ffmpeg_decoder.h"
#include "hola/core/logger.h"

#ifdef HOLA_WITH_FFMPEG

namespace hola {

// ---- 格式转换工具 ----

PixelFormat av_to_hola_pixel_format(AVPixelFormat fmt) {
    switch (fmt) {
        case AV_PIX_FMT_RGBA:       return PixelFormat::RGBA8;
        case AV_PIX_FMT_BGRA:       return PixelFormat::BGRA8;
        case AV_PIX_FMT_RGB24:      return PixelFormat::RGB8;
        case AV_PIX_FMT_YUV420P:    return PixelFormat::YUV420P;
        case AV_PIX_FMT_YUV422P:    return PixelFormat::YUV422P;
        case AV_PIX_FMT_YUV444P:    return PixelFormat::YUV444P;
        case AV_PIX_FMT_NV12:       return PixelFormat::NV12;
        case AV_PIX_FMT_YUV420P10LE:return PixelFormat::YUV420P10;
        case AV_PIX_FMT_YUV422P10LE:return PixelFormat::YUV422P10;
        case AV_PIX_FMT_YUV444P10LE:return PixelFormat::YUV444P10;
        case AV_PIX_FMT_RGBAF32LE:  return PixelFormat::RGBA32F;
        default:                     return PixelFormat::None;
    }
}

AVPixelFormat hola_to_av_pixel_format(PixelFormat fmt) {
    switch (fmt) {
        case PixelFormat::RGBA8:     return AV_PIX_FMT_RGBA;
        case PixelFormat::BGRA8:     return AV_PIX_FMT_BGRA;
        case PixelFormat::RGB8:      return AV_PIX_FMT_RGB24;
        case PixelFormat::YUV420P:   return AV_PIX_FMT_YUV420P;
        case PixelFormat::YUV422P:   return AV_PIX_FMT_YUV422P;
        case PixelFormat::YUV444P:   return AV_PIX_FMT_YUV444P;
        case PixelFormat::NV12:      return AV_PIX_FMT_NV12;
        case PixelFormat::YUV420P10: return AV_PIX_FMT_YUV420P10LE;
        case PixelFormat::YUV422P10: return AV_PIX_FMT_YUV422P10LE;
        case PixelFormat::YUV444P10: return AV_PIX_FMT_YUV444P10LE;
        case PixelFormat::RGBA32F:   return AV_PIX_FMT_RGBAF32LE;
        default:                     return AV_PIX_FMT_NONE;
    }
}

SampleFormat av_to_hola_sample_format(AVSampleFormat fmt) {
    switch (fmt) {
        case AV_SAMPLE_FMT_U8:   return SampleFormat::U8;
        case AV_SAMPLE_FMT_S16:  return SampleFormat::S16;
        case AV_SAMPLE_FMT_S32:  return SampleFormat::S32;
        case AV_SAMPLE_FMT_FLT:  return SampleFormat::F32;
        case AV_SAMPLE_FMT_DBL:  return SampleFormat::F64;
        case AV_SAMPLE_FMT_U8P:  return SampleFormat::U8P;
        case AV_SAMPLE_FMT_S16P: return SampleFormat::S16P;
        case AV_SAMPLE_FMT_S32P: return SampleFormat::S32P;
        case AV_SAMPLE_FMT_FLTP: return SampleFormat::F32P;
        case AV_SAMPLE_FMT_DBLP: return SampleFormat::F64P;
        default:                  return SampleFormat::None;
    }
}

AVSampleFormat hola_to_av_sample_format(SampleFormat fmt) {
    switch (fmt) {
        case SampleFormat::U8:   return AV_SAMPLE_FMT_U8;
        case SampleFormat::S16:  return AV_SAMPLE_FMT_S16;
        case SampleFormat::S32:  return AV_SAMPLE_FMT_S32;
        case SampleFormat::F32:  return AV_SAMPLE_FMT_FLT;
        case SampleFormat::F64:  return AV_SAMPLE_FMT_DBL;
        case SampleFormat::U8P:  return AV_SAMPLE_FMT_U8P;
        case SampleFormat::S16P: return AV_SAMPLE_FMT_S16P;
        case SampleFormat::S32P: return AV_SAMPLE_FMT_S32P;
        case SampleFormat::F32P: return AV_SAMPLE_FMT_FLTP;
        case SampleFormat::F64P: return AV_SAMPLE_FMT_DBLP;
        default:                  return AV_SAMPLE_FMT_NONE;
    }
}

// ---- FFmpegDecoder ----

FFmpegDecoder::FFmpegDecoder() {
    frame_  = av_frame_alloc();
    packet_ = av_packet_alloc();
}

FFmpegDecoder::~FFmpegDecoder() {
    close();
    av_frame_free(&frame_);
    av_packet_free(&packet_);
}

bool FFmpegDecoder::open(const std::string& path, i32 stream_index) {
    close();
    path_ = path;

    // 打开输入文件
    int ret = avformat_open_input(&fmt_ctx_, path.c_str(), nullptr, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        HOLA_ERROR("avformat_open_input failed: %s (%s)", path.c_str(), errbuf);
        return false;
    }

    // 探测流信息
    ret = avformat_find_stream_info(fmt_ctx_, nullptr);
    if (ret < 0) {
        HOLA_ERROR("avformat_find_stream_info failed: %s", path.c_str());
        close();
        return false;
    }

    // 选择流
    if (stream_index >= 0) {
        if (stream_index >= static_cast<i32>(fmt_ctx_->nb_streams)) {
            HOLA_ERROR("Stream index %d out of range (total: %u)", stream_index, fmt_ctx_->nb_streams);
            close();
            return false;
        }
        stream_idx_ = stream_index;
    } else {
        // 自动选择最佳视频流，如果没有则选音频流
        stream_idx_ = av_find_best_stream(fmt_ctx_, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (stream_idx_ < 0) {
            stream_idx_ = av_find_best_stream(fmt_ctx_, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        }
        if (stream_idx_ < 0) {
            HOLA_ERROR("No suitable stream found in: %s", path.c_str());
            close();
            return false;
        }
    }

    AVStream* stream = fmt_ctx_->streams[stream_idx_];
    const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (!codec) {
        HOLA_ERROR("Unsupported codec: %s", avcodec_get_name(stream->codecpar->codec_id));
        close();
        return false;
    }

    // 创建解码器上下文
    codec_ctx_ = avcodec_alloc_context3(codec);
    if (!codec_ctx_) {
        HOLA_ERROR("avcodec_alloc_context3 failed");
        close();
        return false;
    }

    ret = avcodec_parameters_to_context(codec_ctx_, stream->codecpar);
    if (ret < 0) {
        HOLA_ERROR("avcodec_parameters_to_context failed");
        close();
        return false;
    }

    // 设置多线程解码
    codec_ctx_->thread_count = 0; // 自动选择线程数
    codec_ctx_->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;

    // 打开解码器
    ret = avcodec_open2(codec_ctx_, codec, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        HOLA_ERROR("avcodec_open2 failed: %s", errbuf);
        close();
        return false;
    }

    // 设置视频像素格式转换器
    if (codec_ctx_->codec_type == AVMEDIA_TYPE_VIDEO) {
        // 高位深源使用 RGBA32F，否则使用 RGBA8
        if (codec_ctx_->pix_fmt == AV_PIX_FMT_YUV420P10LE ||
            codec_ctx_->pix_fmt == AV_PIX_FMT_YUV422P10LE ||
            codec_ctx_->pix_fmt == AV_PIX_FMT_YUV444P10LE ||
            codec_ctx_->bits_per_raw_sample > 8) {
            dst_pix_fmt_ = AV_PIX_FMT_RGBAF32LE;
        } else {
            dst_pix_fmt_ = AV_PIX_FMT_RGBA;
        }

        sws_ctx_ = sws_getContext(
            codec_ctx_->width, codec_ctx_->height, codec_ctx_->pix_fmt,
            codec_ctx_->width, codec_ctx_->height, dst_pix_fmt_,
            SWS_BILINEAR, nullptr, nullptr, nullptr);

        if (!sws_ctx_) {
            HOLA_ERROR("sws_getContext failed");
            close();
            return false;
        }
    }

    // 设置音频重采样器
    if (codec_ctx_->codec_type == AVMEDIA_TYPE_AUDIO) {
        ret = swr_alloc_set_opts2(&swr_ctx_,
            &codec_ctx_->ch_layout, dst_smp_fmt_, dst_sample_rate_,
            &codec_ctx_->ch_layout, codec_ctx_->sample_fmt, codec_ctx_->sample_rate,
            0, nullptr);

        if (ret < 0 || !swr_ctx_) {
            HOLA_ERROR("swr_alloc_set_opts2 failed");
            close();
            return false;
        }

        ret = swr_init(swr_ctx_);
        if (ret < 0) {
            HOLA_ERROR("swr_init failed");
            close();
            return false;
        }
    }

    fill_stream_info();
    eof_ = false;
    last_seek_pts_ = AV_NOPTS_VALUE;

    HOLA_DEBUG("Opened decoder: %s [stream %d: %s %dx%d]",
               path.c_str(), stream_idx_, codec->name,
               codec_ctx_->width, codec_ctx_->height);
    return true;
}

void FFmpegDecoder::close() {
    if (sws_ctx_) { sws_freeContext(sws_ctx_); sws_ctx_ = nullptr; }
    if (swr_ctx_) { swr_free(&swr_ctx_); }
    if (codec_ctx_) { avcodec_free_context(&codec_ctx_); }
    if (fmt_ctx_) { avformat_close_input(&fmt_ctx_); }
    stream_idx_ = -1;
    eof_ = false;
    last_seek_pts_ = AV_NOPTS_VALUE;
}

void FFmpegDecoder::fill_stream_info() {
    if (!fmt_ctx_ || stream_idx_ < 0) return;

    AVStream* stream = fmt_ctx_->streams[stream_idx_];
    stream_info_.index = stream_idx_;
    stream_info_.codec_name = avcodec_get_name(stream->codecpar->codec_id);
    stream_info_.time_base = av_rational(stream->time_base);

    if (stream->duration != AV_NOPTS_VALUE) {
        stream_info_.duration = Rational(stream->duration * stream->time_base.num,
                                         stream->time_base.den);
    } else if (fmt_ctx_->duration != AV_NOPTS_VALUE) {
        stream_info_.duration = Rational(fmt_ctx_->duration, AV_TIME_BASE);
    }

    stream_info_.bitrate = stream->codecpar->bit_rate;

    if (codec_ctx_->codec_type == AVMEDIA_TYPE_VIDEO) {
        stream_info_.type = StreamInfo::Type::Video;
        stream_info_.width = codec_ctx_->width;
        stream_info_.height = codec_ctx_->height;
        stream_info_.pixel_format = av_to_hola_pixel_format(codec_ctx_->pix_fmt);
        stream_info_.frame_rate = av_rational(av_guess_frame_rate(fmt_ctx_, stream, nullptr));

        if (stream->nb_frames > 0) {
            stream_info_.total_frames = stream->nb_frames;
        } else if (!stream_info_.frame_rate.is_null() && !stream_info_.duration.is_null()) {
            stream_info_.total_frames = static_cast<i64>(
                stream_info_.duration.to_double() * stream_info_.frame_rate.to_double());
        }

        // 色彩空间检测
        switch (stream->codecpar->color_space) {
            case AVCOL_SPC_BT709:    stream_info_.color_space = ColorSpace::Rec709; break;
            case AVCOL_SPC_BT2020_NCL:
            case AVCOL_SPC_BT2020_CL: stream_info_.color_space = ColorSpace::Rec2020; break;
            default:                   stream_info_.color_space = ColorSpace::sRGB; break;
        }
    } else if (codec_ctx_->codec_type == AVMEDIA_TYPE_AUDIO) {
        stream_info_.type = StreamInfo::Type::Audio;
        stream_info_.sample_rate = codec_ctx_->sample_rate;
        stream_info_.channels = codec_ctx_->ch_layout.nb_channels;
        stream_info_.sample_format = av_to_hola_sample_format(codec_ctx_->sample_fmt);

        if (stream_info_.sample_rate > 0 && !stream_info_.duration.is_null()) {
            stream_info_.total_frames = static_cast<i64>(
                stream_info_.duration.to_double() * stream_info_.sample_rate);
        }
    }
}

bool FFmpegDecoder::seek(const Rational& time) {
    if (!fmt_ctx_ || stream_idx_ < 0) return false;

    AVStream* stream = fmt_ctx_->streams[stream_idx_];

    // 将 Rational 时间转为流时间基的时间戳
    i64 target_ts = av_rescale_q(
        static_cast<i64>(time.to_double() * AV_TIME_BASE),
        {1, AV_TIME_BASE},
        stream->time_base);

    // 避免重复 seek 到相同位置
    if (target_ts == last_seek_pts_ && !eof_) return true;

    int ret = av_seek_frame(fmt_ctx_, stream_idx_, target_ts,
                            AVSEEK_FLAG_BACKWARD);
    if (ret < 0) {
        // 尝试不带 BACKWARD 标志
        ret = av_seek_frame(fmt_ctx_, stream_idx_, target_ts, 0);
        if (ret < 0) {
            HOLA_WARN("Seek failed to time %f", time.to_double());
            return false;
        }
    }

    avcodec_flush_buffers(codec_ctx_);
    eof_ = false;
    last_seek_pts_ = target_ts;
    return true;
}

bool FFmpegDecoder::read_and_decode(AVFrame* frame) {
    if (!fmt_ctx_ || !codec_ctx_ || eof_) return false;

    while (true) {
        // 先尝试从解码器接收帧
        int ret = avcodec_receive_frame(codec_ctx_, frame);
        if (ret == 0) return true;
        if (ret == AVERROR_EOF) { eof_ = true; return false; }
        if (ret != AVERROR(EAGAIN)) return false;

        // 需要更多数据，读取下一个包
        while (true) {
            ret = av_read_frame(fmt_ctx_, packet_);
            if (ret == AVERROR_EOF) {
                // 文件结束，刷新解码器
                avcodec_send_packet(codec_ctx_, nullptr);
                break;
            }
            if (ret < 0) return false;

            if (packet_->stream_index == stream_idx_) {
                ret = avcodec_send_packet(codec_ctx_, packet_);
                av_packet_unref(packet_);
                if (ret < 0 && ret != AVERROR(EAGAIN)) return false;
                break;
            }
            av_packet_unref(packet_);
        }
    }
}

bool FFmpegDecoder::decode_next(DecodedFrame& out) {
    if (!read_and_decode(frame_)) return false;

    bool ok;
    if (codec_ctx_->codec_type == AVMEDIA_TYPE_VIDEO) {
        ok = convert_video_frame(frame_, out);
    } else {
        ok = convert_audio_frame(frame_, out);
    }

    av_frame_unref(frame_);
    return ok;
}

bool FFmpegDecoder::decode_at(const Rational& time, DecodedFrame& out) {
    if (!seek(time)) return false;

    AVStream* stream = fmt_ctx_->streams[stream_idx_];
    i64 target_ts = av_rescale_q(
        static_cast<i64>(time.to_double() * AV_TIME_BASE),
        {1, AV_TIME_BASE},
        stream->time_base);

    // 解码直到找到目标时间戳的帧
    // 对于视频，需要跳过 seek 点到目标之间的非关键帧
    int max_attempts = 300; // 防止无限循环
    while (max_attempts-- > 0) {
        if (!read_and_decode(frame_)) return false;

        i64 frame_pts = frame_->pts;
        if (frame_pts == AV_NOPTS_VALUE) frame_pts = frame_->best_effort_timestamp;

        // 对于视频：找到 pts >= target 的帧
        // 对于音频：找到包含 target 时间的帧
        if (codec_ctx_->codec_type == AVMEDIA_TYPE_VIDEO) {
            if (frame_pts >= target_ts) {
                bool ok = convert_video_frame(frame_, out);
                av_frame_unref(frame_);
                return ok;
            }
        } else {
            // 音频帧可能跨越多个采样，检查范围
            i64 frame_end = frame_pts + frame_->nb_samples;
            if (frame_end >= target_ts) {
                bool ok = convert_audio_frame(frame_, out);
                av_frame_unref(frame_);
                return ok;
            }
        }

        av_frame_unref(frame_);
    }

    HOLA_WARN("decode_at: exceeded max attempts for time %f", time.to_double());
    return false;
}

void FFmpegDecoder::flush() {
    if (codec_ctx_) {
        avcodec_flush_buffers(codec_ctx_);
    }
    eof_ = false;
    last_seek_pts_ = AV_NOPTS_VALUE;
}

bool FFmpegDecoder::convert_video_frame(AVFrame* src, DecodedFrame& dst) {
    if (!sws_ctx_) return false;

    i32 w = src->width;
    i32 h = src->height;

    // 计算输出缓冲区大小
    int dst_linesize[4] = {};
    int buf_size = av_image_get_buffer_size(dst_pix_fmt_, w, h, 32);
    if (buf_size < 0) return false;

    auto buffer = Buffer::Alloc(static_cast<size_t>(buf_size));
    if (!buffer) return false;

    // 设置目标平面指针
    u8* dst_data[4] = {};
    av_image_fill_arrays(dst_data, dst_linesize, buffer->data(), dst_pix_fmt_, w, h, 32);

    // 执行像素格式转换
    int out_h = sws_scale(sws_ctx_,
        src->data, src->linesize, 0, h,
        dst_data, dst_linesize);

    if (out_h != h) {
        HOLA_WARN("sws_scale returned %d rows, expected %d", out_h, h);
    }

    // 填充输出
    dst.data = buffer;
    dst.width = w;
    dst.height = h;
    dst.format = (dst_pix_fmt_ == AV_PIX_FMT_RGBAF32LE) ? PixelFormat::RGBA32F : PixelFormat::RGBA8;
    dst.is_key_frame = (src->flags & AV_FRAME_FLAG_KEY) != 0;

    // 时间戳
    i64 pts = src->pts;
    if (pts == AV_NOPTS_VALUE) pts = src->best_effort_timestamp;
    dst.pts = pts;

    if (pts != AV_NOPTS_VALUE && stream_idx_ >= 0) {
        AVStream* stream = fmt_ctx_->streams[stream_idx_];
        dst.time = Rational(pts * stream->time_base.num, stream->time_base.den);
    }

    for (int i = 0; i < 4; ++i) dst.linesize[i] = dst_linesize[i];

    return true;
}

bool FFmpegDecoder::convert_audio_frame(AVFrame* src, DecodedFrame& dst) {
    i32 channels = src->ch_layout.nb_channels;
    i32 nb_samples = src->nb_samples;

    if (swr_ctx_) {
        // 计算重采样后的采样数
        i64 out_samples = swr_get_delay(swr_ctx_, codec_ctx_->sample_rate) + nb_samples;
        out_samples = av_rescale_rnd(out_samples, dst_sample_rate_,
                                     codec_ctx_->sample_rate, AV_ROUND_UP);

        // 分配输出缓冲区
        int bytes_per_sample = av_get_bytes_per_sample(dst_smp_fmt_);
        bool planar = av_sample_fmt_is_planar(dst_smp_fmt_);
        size_t buf_size;
        if (planar) {
            buf_size = static_cast<size_t>(out_samples) * bytes_per_sample * channels;
        } else {
            buf_size = static_cast<size_t>(out_samples) * bytes_per_sample * channels;
        }

        auto buffer = Buffer::Alloc(buf_size);
        if (!buffer) return false;

        u8* out_data[8] = {};
        if (planar) {
            size_t plane_size = static_cast<size_t>(out_samples) * bytes_per_sample;
            for (int ch = 0; ch < channels && ch < 8; ++ch) {
                out_data[ch] = buffer->data() + ch * plane_size;
            }
        } else {
            out_data[0] = buffer->data();
        }

        int converted = swr_convert(swr_ctx_, out_data, static_cast<int>(out_samples),
                                     const_cast<const u8**>(src->data), nb_samples);
        if (converted < 0) {
            HOLA_WARN("swr_convert failed");
            return false;
        }

        dst.data = buffer;
        nb_samples = converted;
    } else {
        // 无需重采样，直接拷贝
        int data_size = av_samples_get_buffer_size(nullptr, channels, nb_samples,
                                                    codec_ctx_->sample_fmt, 1);
        if (data_size < 0) return false;

        auto buffer = Buffer::Alloc(static_cast<size_t>(data_size));
        if (!buffer) return false;

        if (av_sample_fmt_is_planar(codec_ctx_->sample_fmt)) {
            int plane_size = data_size / channels;
            for (int ch = 0; ch < channels; ++ch) {
                std::memcpy(buffer->data() + ch * plane_size,
                           src->data[ch], plane_size);
            }
        } else {
            std::memcpy(buffer->data(), src->data[0], data_size);
        }

        dst.data = buffer;
    }

    // 时间戳
    i64 pts = src->pts;
    if (pts == AV_NOPTS_VALUE) pts = src->best_effort_timestamp;
    dst.pts = pts;

    if (pts != AV_NOPTS_VALUE && stream_idx_ >= 0) {
        AVStream* stream = fmt_ctx_->streams[stream_idx_];
        dst.time = Rational(pts * stream->time_base.num, stream->time_base.den);
    }

    dst.width = nb_samples;   // 音频帧用 width 存采样数
    dst.height = channels;    // 用 height 存声道数
    dst.format = PixelFormat::None;
    dst.is_key_frame = true;  // 音频帧都是关键帧

    return true;
}

namespace ffmpeg {

DecoderPtr create_decoder() {
    return std::make_shared<FFmpegDecoder>();
}

} // namespace ffmpeg

} // namespace hola

#endif // HOLA_WITH_FFMPEG
