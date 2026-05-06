// hola/media/ffmpeg_encoder.cpp - FFmpeg 编码器完整实现
#include "hola/media/ffmpeg_encoder.h"
#include "hola/media/ffmpeg_decoder.h" // 格式转换工具
#include "hola/core/logger.h"

#ifdef HOLA_WITH_FFMPEG

namespace hola {

FFmpegEncoder::FFmpegEncoder() = default;

FFmpegEncoder::~FFmpegEncoder() {
    close();
}

bool FFmpegEncoder::open(const Config& config) {
    close();

    // 根据输出格式创建 AVFormatContext
    const char* format_name = nullptr;
    if (!config.format.empty()) format_name = config.format.c_str();

    int ret = avformat_alloc_output_context2(&fmt_ctx_, nullptr, format_name,
                                              config.path.c_str());
    if (ret < 0 || !fmt_ctx_) {
        HOLA_ERROR("avformat_alloc_output_context2 failed for: %s", config.path.c_str());
        return false;
    }

    // 添加视频流
    if (config.video.is_valid() && !config.video_codec.empty()) {
        if (!add_video_stream(config)) {
            close();
            return false;
        }
    }

    // 添加音频流
    if (config.audio.is_valid() && !config.audio_codec.empty()) {
        if (!add_audio_stream(config)) {
            close();
            return false;
        }
    }

    // 打开视频编码器
    if (video_stream_) {
        if (!open_video_codec(config)) {
            close();
            return false;
        }
    }

    // 打开音频编码器
    if (audio_stream_) {
        if (!open_audio_codec(config)) {
            close();
            return false;
        }
    }

    // 打开输出文件
    if (!(fmt_ctx_->oformat->flags & AVFMT_NOFILE)) {
        ret = avio_open(&fmt_ctx_->pb, config.path.c_str(), AVIO_FLAG_WRITE);
        if (ret < 0) {
            char errbuf[AV_ERROR_MAX_STRING_SIZE];
            av_strerror(ret, errbuf, sizeof(errbuf));
            HOLA_ERROR("avio_open failed: %s (%s)", config.path.c_str(), errbuf);
            close();
            return false;
        }
    }

    // 写入文件头
    ret = avformat_write_header(fmt_ctx_, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        HOLA_ERROR("avformat_write_header failed: %s", errbuf);
        close();
        return false;
    }

    header_written_ = true;
    video_pts_ = 0;
    audio_pts_ = 0;

    HOLA_INFO("Encoder opened: %s [%s]", config.path.c_str(),
              fmt_ctx_->oformat->long_name);
    return true;
}

void FFmpegEncoder::close() {
    if (fmt_ctx_ && header_written_) {
        // 刷新编码器
        if (video_ctx_) encode_and_write(video_ctx_, nullptr, video_stream_);
        if (audio_ctx_) encode_and_write(audio_ctx_, nullptr, audio_stream_);
        av_write_trailer(fmt_ctx_);
        header_written_ = false;
    }

    if (sws_ctx_) { sws_freeContext(sws_ctx_); sws_ctx_ = nullptr; }
    if (swr_ctx_) { swr_free(&swr_ctx_); }
    if (video_frame_) { av_frame_free(&video_frame_); }
    if (audio_frame_) { av_frame_free(&audio_frame_); }
    if (video_ctx_) { avcodec_free_context(&video_ctx_); }
    if (audio_ctx_) { avcodec_free_context(&audio_ctx_); }

    if (fmt_ctx_) {
        if (!(fmt_ctx_->oformat->flags & AVFMT_NOFILE) && fmt_ctx_->pb) {
            avio_closep(&fmt_ctx_->pb);
        }
        avformat_free_context(fmt_ctx_);
        fmt_ctx_ = nullptr;
    }

    video_stream_ = nullptr;
    audio_stream_ = nullptr;
}

bool FFmpegEncoder::add_video_stream(const Config& config) {
    const AVCodec* codec = avcodec_find_encoder_by_name(config.video_codec.c_str());
    if (!codec) {
        // 尝试通过 codec_id 查找
        if (config.video_codec == "h264") codec = avcodec_find_encoder(AV_CODEC_ID_H264);
        else if (config.video_codec == "hevc" || config.video_codec == "h265")
            codec = avcodec_find_encoder(AV_CODEC_ID_HEVC);
        else if (config.video_codec == "prores")
            codec = avcodec_find_encoder(AV_CODEC_ID_PRORES);
        else if (config.video_codec == "dnxhd")
            codec = avcodec_find_encoder(AV_CODEC_ID_DNXHD);
        else if (config.video_codec == "vp9")
            codec = avcodec_find_encoder(AV_CODEC_ID_VP9);
        else if (config.video_codec == "av1")
            codec = avcodec_find_encoder(AV_CODEC_ID_AV1);
    }

    if (!codec) {
        HOLA_ERROR("Video codec not found: %s", config.video_codec.c_str());
        return false;
    }

    video_stream_ = avformat_new_stream(fmt_ctx_, nullptr);
    if (!video_stream_) {
        HOLA_ERROR("avformat_new_stream (video) failed");
        return false;
    }
    video_stream_->id = fmt_ctx_->nb_streams - 1;

    video_ctx_ = avcodec_alloc_context3(codec);
    if (!video_ctx_) return false;

    video_ctx_->codec_id = codec->id;
    video_ctx_->width = config.video.width;
    video_ctx_->height = config.video.height;
    video_ctx_->time_base = {config.frame_rate.num() > 0 ?
        static_cast<int>(config.frame_rate.den()) : 1,
        config.frame_rate.num() > 0 ?
        static_cast<int>(config.frame_rate.num()) : 24};
    video_stream_->time_base = video_ctx_->time_base;

    // 选择编码器支持的像素格式
    if (codec->pix_fmts) {
        video_ctx_->pix_fmt = codec->pix_fmts[0]; // 使用编码器首选格式
    } else {
        video_ctx_->pix_fmt = AV_PIX_FMT_YUV420P;
    }

    // 码率/质量
    if (config.video_bitrate > 0) {
        video_ctx_->bit_rate = config.video_bitrate;
    }
    if (config.quality >= 0) {
        video_ctx_->flags |= AV_CODEC_FLAG_QSCALE;
        video_ctx_->global_quality = FF_QP2LAMBDA * config.quality;
    }

    // GOP 设置
    video_ctx_->gop_size = 12;
    video_ctx_->max_b_frames = 2;

    // H.264 特定设置
    if (codec->id == AV_CODEC_ID_H264) {
        av_opt_set(video_ctx_->priv_data, "preset", "medium", 0);
        if (config.quality >= 0) {
            char crf[16];
            std::snprintf(crf, sizeof(crf), "%d", config.quality);
            av_opt_set(video_ctx_->priv_data, "crf", crf, 0);
        }
    }

    // HEVC 特定设置
    if (codec->id == AV_CODEC_ID_HEVC) {
        av_opt_set(video_ctx_->priv_data, "preset", "medium", 0);
        if (config.quality >= 0) {
            char crf[16];
            std::snprintf(crf, sizeof(crf), "%d", config.quality);
            av_opt_set(video_ctx_->priv_data, "crf", crf, 0);
        }
    }

    // ProRes 特定设置
    if (codec->id == AV_CODEC_ID_PRORES) {
        video_ctx_->pix_fmt = AV_PIX_FMT_YUV422P10LE;
        av_opt_set_int(video_ctx_->priv_data, "profile", 2, 0); // ProRes 422
    }

    // 多线程
    video_ctx_->thread_count = 0;

    if (fmt_ctx_->oformat->flags & AVFMT_GLOBALHEADER) {
        video_ctx_->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    return true;
}

bool FFmpegEncoder::add_audio_stream(const Config& config) {
    const AVCodec* codec = avcodec_find_encoder_by_name(config.audio_codec.c_str());
    if (!codec) {
        if (config.audio_codec == "aac") codec = avcodec_find_encoder(AV_CODEC_ID_AAC);
        else if (config.audio_codec == "pcm_s16le") codec = avcodec_find_encoder(AV_CODEC_ID_PCM_S16LE);
        else if (config.audio_codec == "pcm_s24le") codec = avcodec_find_encoder(AV_CODEC_ID_PCM_S24LE);
        else if (config.audio_codec == "pcm_f32le") codec = avcodec_find_encoder(AV_CODEC_ID_PCM_F32LE);
        else if (config.audio_codec == "flac") codec = avcodec_find_encoder(AV_CODEC_ID_FLAC);
        else if (config.audio_codec == "opus") codec = avcodec_find_encoder(AV_CODEC_ID_OPUS);
    }

    if (!codec) {
        HOLA_ERROR("Audio codec not found: %s", config.audio_codec.c_str());
        return false;
    }

    audio_stream_ = avformat_new_stream(fmt_ctx_, nullptr);
    if (!audio_stream_) return false;
    audio_stream_->id = fmt_ctx_->nb_streams - 1;

    audio_ctx_ = avcodec_alloc_context3(codec);
    if (!audio_ctx_) return false;

    audio_ctx_->codec_id = codec->id;
    audio_ctx_->sample_rate = config.audio.sample_rate;
    audio_ctx_->time_base = {1, config.audio.sample_rate};
    audio_stream_->time_base = audio_ctx_->time_base;

    // 选择编码器支持的采样格式
    if (codec->sample_fmts) {
        audio_ctx_->sample_fmt = codec->sample_fmts[0];
    } else {
        audio_ctx_->sample_fmt = AV_SAMPLE_FMT_FLTP;
    }

    // 声道布局
    AVChannelLayout ch_layout = {};
    av_channel_layout_default(&ch_layout, config.audio.channels);
    av_channel_layout_copy(&audio_ctx_->ch_layout, &ch_layout);
    av_channel_layout_uninit(&ch_layout);

    if (config.audio_bitrate > 0) {
        audio_ctx_->bit_rate = config.audio_bitrate;
    } else {
        audio_ctx_->bit_rate = 192000; // 默认 192kbps
    }

    if (fmt_ctx_->oformat->flags & AVFMT_GLOBALHEADER) {
        audio_ctx_->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    return true;
}

bool FFmpegEncoder::open_video_codec(const Config& config) {
    int ret = avcodec_open2(video_ctx_, nullptr, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        HOLA_ERROR("Video avcodec_open2 failed: %s", errbuf);
        return false;
    }

    ret = avcodec_parameters_from_context(video_stream_->codecpar, video_ctx_);
    if (ret < 0) return false;

    // 分配编码器输入帧
    video_frame_ = av_frame_alloc();
    if (!video_frame_) return false;
    video_frame_->format = video_ctx_->pix_fmt;
    video_frame_->width = video_ctx_->width;
    video_frame_->height = video_ctx_->height;
    ret = av_frame_get_buffer(video_frame_, 32);
    if (ret < 0) return false;

    // 创建像素格式转换器（从 RGBA8 输入转为编码器格式）
    sws_ctx_ = sws_getContext(
        config.video.width, config.video.height, AV_PIX_FMT_RGBA,
        video_ctx_->width, video_ctx_->height, video_ctx_->pix_fmt,
        SWS_BILINEAR, nullptr, nullptr, nullptr);

    if (!sws_ctx_) {
        HOLA_ERROR("Encoder sws_getContext failed");
        return false;
    }

    HOLA_DEBUG("Video encoder opened: %s %dx%d pix_fmt=%d",
               avcodec_get_name(video_ctx_->codec_id),
               video_ctx_->width, video_ctx_->height, video_ctx_->pix_fmt);
    return true;
}

bool FFmpegEncoder::open_audio_codec(const Config& config) {
    int ret = avcodec_open2(audio_ctx_, nullptr, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        HOLA_ERROR("Audio avcodec_open2 failed: %s", errbuf);
        return false;
    }

    ret = avcodec_parameters_from_context(audio_stream_->codecpar, audio_ctx_);
    if (ret < 0) return false;

    audio_frame_size_ = audio_ctx_->frame_size;
    if (audio_frame_size_ <= 0) audio_frame_size_ = 1024;

    // 分配音频帧
    audio_frame_ = av_frame_alloc();
    if (!audio_frame_) return false;
    audio_frame_->format = audio_ctx_->sample_fmt;
    av_channel_layout_copy(&audio_frame_->ch_layout, &audio_ctx_->ch_layout);
    audio_frame_->sample_rate = audio_ctx_->sample_rate;
    audio_frame_->nb_samples = audio_frame_size_;
    ret = av_frame_get_buffer(audio_frame_, 0);
    if (ret < 0) return false;

    // 创建重采样器（从 F32P 输入转为编码器格式）
    AVSampleFormat input_fmt = AV_SAMPLE_FMT_FLTP;
    if (input_fmt != audio_ctx_->sample_fmt ||
        config.audio.sample_rate != audio_ctx_->sample_rate) {
        ret = swr_alloc_set_opts2(&swr_ctx_,
            &audio_ctx_->ch_layout, audio_ctx_->sample_fmt, audio_ctx_->sample_rate,
            &audio_ctx_->ch_layout, input_fmt, config.audio.sample_rate,
            0, nullptr);
        if (ret < 0 || !swr_ctx_) return false;
        ret = swr_init(swr_ctx_);
        if (ret < 0) return false;
    }

    HOLA_DEBUG("Audio encoder opened: %s %dHz %dch",
               avcodec_get_name(audio_ctx_->codec_id),
               audio_ctx_->sample_rate, audio_ctx_->ch_layout.nb_channels);
    return true;
}

bool FFmpegEncoder::write_video_frame(const DecodedFrame& frame) {
    if (!video_ctx_ || !video_frame_ || !sws_ctx_) return false;

    int ret = av_frame_make_writable(video_frame_);
    if (ret < 0) return false;

    // 确定输入像素格式
    AVPixelFormat src_fmt = AV_PIX_FMT_RGBA;
    if (frame.format == PixelFormat::RGBA32F) src_fmt = AV_PIX_FMT_RGBAF32LE;
    else if (frame.format == PixelFormat::BGRA8) src_fmt = AV_PIX_FMT_BGRA;
    else if (frame.format == PixelFormat::RGB8) src_fmt = AV_PIX_FMT_RGB24;

    // 如果输入格式变了，重建 sws
    // （简化：假设输入格式一致）

    // 设置源数据指针
    const u8* src_data[4] = { frame.data->data(), nullptr, nullptr, nullptr };
    int src_linesize[4] = { frame.linesize[0], 0, 0, 0 };

    if (src_linesize[0] == 0) {
        // 估算 linesize
        int bpp = (src_fmt == AV_PIX_FMT_RGBAF32LE) ? 16 :
                  (src_fmt == AV_PIX_FMT_RGBA || src_fmt == AV_PIX_FMT_BGRA) ? 4 : 3;
        src_linesize[0] = frame.width * bpp;
    }

    // 像素格式转换
    sws_scale(sws_ctx_,
        src_data, src_linesize, 0, frame.height,
        video_frame_->data, video_frame_->linesize);

    video_frame_->pts = video_pts_++;

    return encode_and_write(video_ctx_, video_frame_, video_stream_);
}

bool FFmpegEncoder::write_audio_samples(const BufferPtr& samples, i32 num_samples) {
    if (!audio_ctx_ || !audio_frame_) return false;

    int ret = av_frame_make_writable(audio_frame_);
    if (ret < 0) return false;

    i32 channels = audio_ctx_->ch_layout.nb_channels;

    if (swr_ctx_) {
        // 通过重采样器转换
        const u8* in_data[8] = {};
        bool planar = true; // 输入假设为 F32P
        if (planar) {
            size_t plane_size = static_cast<size_t>(num_samples) * sizeof(f32);
            for (int ch = 0; ch < channels && ch < 8; ++ch) {
                in_data[ch] = samples->data() + ch * plane_size;
            }
        } else {
            in_data[0] = samples->data();
        }

        audio_frame_->nb_samples = audio_frame_size_;
        int converted = swr_convert(swr_ctx_,
            audio_frame_->data, audio_frame_size_,
            in_data, num_samples);
        if (converted < 0) return false;
        audio_frame_->nb_samples = converted;
    } else {
        // 直接拷贝
        audio_frame_->nb_samples = std::min(num_samples, audio_frame_size_);
        int data_size = av_samples_get_buffer_size(nullptr, channels,
            audio_frame_->nb_samples, audio_ctx_->sample_fmt, 1);
        if (data_size > 0 && samples->size() >= static_cast<size_t>(data_size)) {
            if (av_sample_fmt_is_planar(audio_ctx_->sample_fmt)) {
                int plane_size = data_size / channels;
                for (int ch = 0; ch < channels; ++ch) {
                    std::memcpy(audio_frame_->data[ch],
                               samples->data() + ch * plane_size, plane_size);
                }
            } else {
                std::memcpy(audio_frame_->data[0], samples->data(), data_size);
            }
        }
    }

    audio_frame_->pts = audio_pts_;
    audio_pts_ += audio_frame_->nb_samples;

    return encode_and_write(audio_ctx_, audio_frame_, audio_stream_);
}

bool FFmpegEncoder::finalize() {
    if (!fmt_ctx_ || !header_written_) return false;

    // 刷新视频编码器
    if (video_ctx_) {
        encode_and_write(video_ctx_, nullptr, video_stream_);
    }

    // 刷新音频编码器
    if (audio_ctx_) {
        encode_and_write(audio_ctx_, nullptr, audio_stream_);
    }

    int ret = av_write_trailer(fmt_ctx_);
    header_written_ = false;

    if (ret < 0) {
        HOLA_ERROR("av_write_trailer failed");
        return false;
    }

    HOLA_INFO("Encoding finalized successfully");
    return true;
}

bool FFmpegEncoder::encode_and_write(AVCodecContext* ctx, AVFrame* frame, AVStream* stream) {
    int ret = avcodec_send_frame(ctx, frame);
    if (ret < 0 && ret != AVERROR_EOF) {
        if (ret != AVERROR(EAGAIN)) {
            HOLA_WARN("avcodec_send_frame failed: %d", ret);
            return false;
        }
    }

    AVPacket* pkt = av_packet_alloc();
    if (!pkt) return false;

    while (true) {
        ret = avcodec_receive_packet(ctx, pkt);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            av_packet_free(&pkt);
            return true;
        }
        if (ret < 0) {
            av_packet_free(&pkt);
            return false;
        }

        // 时间基转换
        av_packet_rescale_ts(pkt, ctx->time_base, stream->time_base);
        pkt->stream_index = stream->index;

        ret = av_interleaved_write_frame(fmt_ctx_, pkt);
        if (ret < 0) {
            HOLA_WARN("av_interleaved_write_frame failed: %d", ret);
            av_packet_free(&pkt);
            return false;
        }
    }

    av_packet_free(&pkt);
    return true;
}

namespace ffmpeg {

EncoderPtr create_encoder() {
    return std::make_shared<FFmpegEncoder>();
}

} // namespace ffmpeg

} // namespace hola

#endif // HOLA_WITH_FFMPEG
