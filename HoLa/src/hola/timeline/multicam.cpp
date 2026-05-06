// hola/timeline/multicam.cpp - Multicam editing implementation
#include "hola/timeline/multicam.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numeric>

namespace hola {
namespace {

bool is_valid_angle_index(const std::vector<CameraAngle>& angles, i32 index) {
    return index >= 0 && index < static_cast<i32>(angles.size());
}

Rational multicam_start_offset(const std::vector<CameraAngle>& angles) {
    Rational start(0);
    for (const auto& angle : angles) {
        if (angle.sync_offset < start) {
            start = angle.sync_offset;
        }
    }
    return start;
}

Rational normalized_multicam_media_in(const std::vector<CameraAngle>& angles) {
    const Rational start = multicam_start_offset(angles);
    return start < Rational(0) ? Rational(0) - start : Rational(0);
}

Rational probed_duration_or_zero(const CameraAngle& angle) {
    auto probe = MediaProbe::probe_result(angle.media_path);
    if (!probe.ok() || probe.value().duration <= Rational(0)) {
        return Rational(0);
    }
    return probe.value().duration;
}

Rational total_multicam_duration(const std::vector<CameraAngle>& angles) {
    if (angles.empty()) {
        return Rational(0);
    }

    const Rational start = multicam_start_offset(angles);
    Rational latest_end = start;
    bool has_known_duration = false;

    for (const auto& angle : angles) {
        const Rational duration = probed_duration_or_zero(angle);
        if (duration <= Rational(0)) {
            continue;
        }

        const Rational effective_end = angle.sync_offset + duration;
        if (!has_known_duration || effective_end > latest_end) {
            latest_end = effective_end;
        }
        has_known_duration = true;
    }

    if (!has_known_duration) {
        return Rational(0);
    }
    return latest_end - start;
}

i32 first_enabled_angle_index(const std::vector<CameraAngle>& angles) {
    for (i32 index = 0; index < static_cast<i32>(angles.size()); ++index) {
        if (angles[index].enabled) {
            return index;
        }
    }
    return 0;
}

i32 default_audio_angle_index(const std::vector<CameraAngle>& angles, i32 fallback_index) {
    for (i32 index = 0; index < static_cast<i32>(angles.size()); ++index) {
        if (angles[index].enabled && angles[index].use_audio) {
            return index;
        }
    }
    return fallback_index;
}

TimeRange clip_time_range(const ClipNode& clip) {
    return TimeRange(clip.in_point(), clip.duration());
}

} // namespace

// ============================================================================
// MulticamClipNode
// ============================================================================

MulticamClipNode::MulticamClipNode()
    : ClipNode()
{
}

NodePtr MulticamClipNode::copy() const {
    auto clone = std::make_shared<MulticamClipNode>();
    clone->set_in_point(in_point());
    clone->set_out_point(out_point());
    clone->set_media_in(media_in());
    clone->set_media_path(media_path());
    clone->set_speed(speed());
    clone->set_enabled(is_enabled());
    clone->angles_ = angles_;
    clone->cuts_ = cuts_;
    clone->active_angle_ = active_angle_;
    clone->audio_angle_ = audio_angle_;
    return clone;
}

void MulticamClipNode::add_angle(CameraAngle angle) {
    angle.angle_index = static_cast<i32>(angles_.size());
    angles_.push_back(std::move(angle));
    invalidate_cache(clip_time_range(*this));
    graph_changed.emit();
}

void MulticamClipNode::remove_angle(i32 index) {
    if (index < 0 || index >= static_cast<i32>(angles_.size())) {
        return;
    }

    angles_.erase(angles_.begin() + index);

    for (i32 i = 0; i < static_cast<i32>(angles_.size()); ++i) {
        angles_[i].angle_index = i;
    }

    cuts_.erase(
        std::remove_if(cuts_.begin(), cuts_.end(),
                       [index](const MulticamCut& cut) {
                           return cut.angle_index == index;
                       }),
        cuts_.end());

    for (auto& cut : cuts_) {
        if (cut.angle_index > index) {
            --cut.angle_index;
        }
    }

    auto remap_angle_index = [index, size = static_cast<i32>(angles_.size())](i32& angle) {
        if (size <= 0) {
            angle = 0;
            return;
        }
        if (angle > index) {
            --angle;
        } else if (angle == index) {
            angle = std::min(index, size - 1);
        }
        angle = std::clamp(angle, 0, size - 1);
    };

    remap_angle_index(active_angle_);
    remap_angle_index(audio_angle_);

    invalidate_cache(clip_time_range(*this));
    graph_changed.emit();
}

void MulticamClipNode::set_active_angle(i32 index) {
    if (!is_valid_angle_index(angles_, index) || active_angle_ == index) {
        return;
    }

    active_angle_ = index;
    invalidate_cache(clip_time_range(*this));
}

void MulticamClipNode::set_audio_angle(i32 index) {
    if (!is_valid_angle_index(angles_, index) || audio_angle_ == index) {
        return;
    }

    audio_angle_ = index;
    invalidate_cache(clip_time_range(*this));
}

void MulticamClipNode::add_cut(const Rational& time, i32 angle_index) {
    if (!is_valid_angle_index(angles_, angle_index)) {
        return;
    }
    if (time <= in_point()) {
        set_active_angle(angle_index);
        return;
    }
    if (time >= out_point()) {
        return;
    }

    for (auto& cut : cuts_) {
        if (cut.time == time) {
            cut.angle_index = angle_index;
            invalidate_cache(TimeRange(time, out_point() - time));
            return;
        }
    }

    MulticamCut new_cut{time, angle_index};
    auto it = std::lower_bound(cuts_.begin(), cuts_.end(), new_cut,
                               [](const MulticamCut& lhs, const MulticamCut& rhs) {
                                   return lhs.time < rhs.time;
                               });
    cuts_.insert(it, new_cut);

    invalidate_cache(TimeRange(time, out_point() - time));
}

void MulticamClipNode::remove_cut(const Rational& time) {
    auto it = std::remove_if(cuts_.begin(), cuts_.end(),
                             [&time](const MulticamCut& cut) {
                                 return cut.time == time;
                             });
    if (it != cuts_.end()) {
        cuts_.erase(it, cuts_.end());
        if (time < out_point()) {
            const Rational invalidation_start = time < in_point() ? in_point() : time;
            invalidate_cache(TimeRange(invalidation_start, out_point() - invalidation_start));
        }
    }
}

i32 MulticamClipNode::angle_at(const Rational& time) const {
    i32 result = active_angle_;

    for (auto it = cuts_.rbegin(); it != cuts_.rend(); ++it) {
        if (it->time <= time) {
            result = it->angle_index;
            break;
        }
    }

    if (result < 0 || result >= static_cast<i32>(angles_.size())) {
        result = 0;
    }

    return result;
}

void MulticamClipNode::value(const NodeValueTable& input_values,
                             const NodeGlobals& globals,
                             NodeValueTable& output) const {
    (void)input_values;

    if (angles_.empty() || !is_enabled()) {
        return;
    }
    if (globals.time < in_point() || globals.time >= out_point()) {
        return;
    }

    const i32 current_angle = angle_at(globals.time);
    if (!is_valid_angle_index(angles_, current_angle)) {
        return;
    }

    const CameraAngle& angle = angles_[current_angle];
    if (!angle.enabled) {
        return;
    }

    const Rational media_time = adjust_input_time(globals.time);

    RenderJob job;
    job.type = JobType::Footage;

    struct FootageRequest {
        std::string path;
        Rational time;
        VideoParams video_params;
        AudioParams audio_params;
    };

    FootageRequest req;
    req.path = angle.media_path;
    req.time = media_time;
    req.video_params = globals.video_params;
    req.audio_params = globals.audio_params;
    job.data = req;

    output.push("_job", NodeValue(ValueType::Footage, job));
    output.push("_multicam_angle_index", NodeValue(ValueType::Int, current_angle));
    output.push("_multicam_media_path", NodeValue(ValueType::String, angle.media_path));

    if (audio_angle_ != current_angle &&
        is_valid_angle_index(angles_, audio_angle_)) {
        const CameraAngle& audio_src = angles_[audio_angle_];
        if (audio_src.enabled && audio_src.use_audio) {
            const Rational audio_media_time =
                globals.time - in_point() + media_in() + audio_src.sync_offset;

            RenderJob audio_job;
            audio_job.type = JobType::Footage;

            FootageRequest audio_req;
            audio_req.path = audio_src.media_path;
            audio_req.time = audio_media_time;
            audio_req.video_params = globals.video_params;
            audio_req.audio_params = globals.audio_params;
            audio_job.data = audio_req;

            output.push("_multicam_audio_job", NodeValue(ValueType::Footage, audio_job));
            output.push("_multicam_audio_media_path",
                        NodeValue(ValueType::String, audio_src.media_path));
        }
    }
}

Rational MulticamClipNode::adjust_input_time(const Rational& time) const {
    Rational base_time = time - in_point() + media_in();

    const i32 current_angle = angle_at(time);
    if (current_angle >= 0 && current_angle < static_cast<i32>(angles_.size())) {
        base_time = base_time + angles_[current_angle].sync_offset;
    }

    return base_time;
}

// ============================================================================
// MulticamSource
// ============================================================================

MulticamSource::MulticamSource() = default;
MulticamSource::~MulticamSource() = default;

void MulticamSource::add_angle(CameraAngle angle) {
    angle.angle_index = static_cast<i32>(angles_.size());
    angles_.push_back(std::move(angle));
}

void MulticamSource::remove_angle(i32 index) {
    if (index < 0 || index >= static_cast<i32>(angles_.size())) {
        return;
    }

    angles_.erase(angles_.begin() + index);
    for (i32 i = 0; i < static_cast<i32>(angles_.size()); ++i) {
        angles_[i].angle_index = i;
    }
}

bool MulticamSource::synchronize() {
    if (angles_.size() < 2) {
        return true;
    }

    angles_[0].sync_offset = Rational(0);

    switch (sync_method_) {
    case SyncMethod::Timecode: {
        MediaInfo ref_info = MediaProbe::probe(angles_[0].media_path);
        const StreamInfo* ref_video = ref_info.first_video_stream();
        Rational ref_start = ref_video ? Rational(0) : Rational(0);
        if (ref_video && !ref_video->time_base.is_null()) {
            ref_start = Rational(0);
        }
        (void)ref_start;

        for (i32 i = 1; i < static_cast<i32>(angles_.size()); ++i) {
            MediaInfo info = MediaProbe::probe(angles_[i].media_path);
            const StreamInfo* video = info.first_video_stream();
            if (video && !video->time_base.is_null()) {
                angles_[i].sync_offset = Rational(0);
            } else {
                angles_[i].sync_offset = Rational(0);
            }
        }
        return true;
    }

    case SyncMethod::AudioWaveform:
        for (i32 i = 1; i < static_cast<i32>(angles_.size()); ++i) {
            angles_[i].sync_offset = sync_by_audio_waveform(0, i);
        }
        return true;

    case SyncMethod::Marker:
        for (i32 i = 1; i < static_cast<i32>(angles_.size()); ++i) {
            angles_[i].sync_offset = Rational(0);
        }
        return true;

    case SyncMethod::Manual:
        return true;
    }

    return false;
}

Rational MulticamSource::sync_by_audio_waveform(i32 ref_angle, i32 target_angle) {
    if (!is_valid_angle_index(angles_, ref_angle) ||
        !is_valid_angle_index(angles_, target_angle)) {
        return Rational(0);
    }

    const i32 analysis_sample_rate = 8000;
    const f64 analysis_duration_sec = 30.0;
    const i32 analysis_samples = static_cast<i32>(analysis_sample_rate * analysis_duration_sec);

    auto ref_decoder = ffmpeg::create_decoder();
    if (!ref_decoder || !ref_decoder->open(angles_[ref_angle].media_path)) {
        return Rational(0);
    }

    auto tgt_decoder = ffmpeg::create_decoder();
    if (!tgt_decoder || !tgt_decoder->open(angles_[target_angle].media_path)) {
        ref_decoder->close();
        return Rational(0);
    }

    auto build_envelope = [&](Decoder* decoder, i32 num_bins) -> std::vector<f64> {
        std::vector<f64> envelope(num_bins, 0.0);
        std::vector<i32> counts(num_bins, 0);
        const StreamInfo& info = decoder->stream_info();
        if (info.sample_rate <= 0) {
            return envelope;
        }

        const f64 ratio = static_cast<f64>(info.sample_rate) / analysis_sample_rate;
        if (!(ratio > 0.0)) {
            return envelope;
        }

        i64 processed_samples = 0;

        DecodedFrame frame;
        while (decoder->decode_next(frame)) {
            if (!frame.data || frame.width <= 0 || frame.height <= 0) {
                continue;
            }

            const i32 channels = frame.height > 0 ? frame.height : 1;
            const i32 samples_per_channel = frame.width;
            const f32* samples = reinterpret_cast<const f32*>(frame.data->data());
            if (!samples) {
                continue;
            }

            for (i32 sample = 0; sample < samples_per_channel; ++sample) {
                const i32 bin = static_cast<i32>(
                    static_cast<f64>(processed_samples + sample) / ratio);
                if (bin >= num_bins) {
                    break;
                }

                f64 value = 0.0;
                for (i32 channel = 0; channel < channels; ++channel) {
                    const i64 sample_index =
                        static_cast<i64>(channel) * samples_per_channel + sample;
                    value += std::fabs(static_cast<f64>(samples[sample_index]));
                }

                envelope[bin] += value / static_cast<f64>(channels);
                ++counts[bin];
            }

            processed_samples += samples_per_channel;
            if (processed_samples >= static_cast<i64>(std::ceil(ratio * num_bins))) {
                break;
            }
        }

        for (i32 bin = 0; bin < num_bins; ++bin) {
            if (counts[bin] > 0) {
                envelope[bin] /= static_cast<f64>(counts[bin]);
            }
        }

        return envelope;
    };

    std::vector<f64> ref_env = build_envelope(ref_decoder.get(), analysis_samples);
    std::vector<f64> tgt_env = build_envelope(tgt_decoder.get(), analysis_samples);

    ref_decoder->close();
    tgt_decoder->close();

    const i32 max_lag = analysis_samples / 2;
    f64 best_corr = -1e30;
    i32 best_offset = 0;

    f64 tgt_energy = 0.0;
    for (i32 i = 0; i < analysis_samples; ++i) {
        tgt_energy += tgt_env[i] * tgt_env[i];
    }
    if (tgt_energy < 1e-12) {
        return Rational(0);
    }

    for (i32 lag = -max_lag; lag <= max_lag; ++lag) {
        f64 corr = 0.0;
        f64 ref_energy = 0.0;

        for (i32 i = 0; i < analysis_samples; ++i) {
            const i32 ref_index = i + lag;
            if (ref_index < 0 || ref_index >= analysis_samples) {
                continue;
            }

            corr += ref_env[ref_index] * tgt_env[i];
            ref_energy += ref_env[ref_index] * ref_env[ref_index];
        }

        const f64 denom = std::sqrt(ref_energy * tgt_energy);
        if (denom > 1e-12) {
            corr /= denom;
        }

        if (corr > best_corr) {
            best_corr = corr;
            best_offset = lag;
        }
    }

    return Rational(best_offset, analysis_sample_rate);
}

std::shared_ptr<MulticamClipNode> MulticamSource::create_multicam_clip() const {
    auto clip = std::make_shared<MulticamClipNode>();

    for (const auto& angle : angles_) {
        clip->add_angle(angle);
    }

    clip->set_in_point(Rational(0));
    clip->set_out_point(total_duration());
    clip->set_media_in(normalized_multicam_media_in(angles_));

    const i32 active_idx = first_enabled_angle_index(angles_);
    clip->set_active_angle(active_idx);

    const i32 audio_idx = default_audio_angle_index(angles_, active_idx);
    clip->set_audio_angle(audio_idx);

    return clip;
}

Rational MulticamSource::total_duration() const {
    return total_multicam_duration(angles_);
}

// ============================================================================
// MulticamEditor
// ============================================================================

MulticamEditor::MulticamEditor() = default;

void MulticamEditor::set_clip(MulticamClipNode* clip) {
    clip_ = clip;
    recording_ = false;
    recording_angle_ = 0;
}

void MulticamEditor::start_recording() {
    if (!clip_) {
        return;
    }
    recording_ = true;
    recording_angle_ = clip_->active_angle();
}

void MulticamEditor::stop_recording() {
    recording_ = false;
}

void MulticamEditor::switch_angle(i32 angle_index, const Rational& time) {
    if (!clip_) {
        return;
    }
    if (angle_index < 0 || angle_index >= clip_->angle_count()) {
        return;
    }

    if (recording_) {
        if (angle_index != clip_->angle_at(time)) {
            clip_->add_cut(time, angle_index);
        }
        recording_angle_ = angle_index;
    } else {
        clip_->set_active_angle(angle_index);
    }

    angle_switched.emit(angle_index);
}

std::vector<std::shared_ptr<ClipNode>> MulticamEditor::flatten() const {
    std::vector<std::shared_ptr<ClipNode>> result;
    if (!clip_) {
        return result;
    }

    const auto& angles = clip_->angles();
    const auto& cuts = clip_->cuts();
    if (angles.empty()) {
        return result;
    }

    struct Segment {
        Rational start;
        Rational end;
        i32 angle_index;
    };

    std::vector<Segment> segments;

    const Rational clip_in = clip_->in_point();
    const Rational clip_out = clip_->out_point();

    if (cuts.empty()) {
        segments.push_back({clip_in, clip_out, clip_->active_angle()});
    } else {
        if (cuts.front().time > clip_in) {
            segments.push_back({clip_in, cuts.front().time, clip_->active_angle()});
        }

        for (i32 i = 0; i < static_cast<i32>(cuts.size()); ++i) {
            Rational segment_start = cuts[i].time;
            Rational segment_end =
                (i + 1 < static_cast<i32>(cuts.size())) ? cuts[i + 1].time : clip_out;

            if (segment_start < clip_in) {
                segment_start = clip_in;
            }
            if (segment_end > clip_out) {
                segment_end = clip_out;
            }

            if (segment_end > segment_start) {
                segments.push_back({segment_start, segment_end, cuts[i].angle_index});
            }
        }
    }

    for (const auto& segment : segments) {
        if (segment.angle_index < 0 ||
            segment.angle_index >= static_cast<i32>(angles.size())) {
            continue;
        }

        const CameraAngle& angle = angles[segment.angle_index];
        auto segment_clip = std::make_shared<ClipNode>();
        segment_clip->set_in_point(segment.start);
        segment_clip->set_out_point(segment.end);
        segment_clip->set_media_path(angle.media_path);

        const Rational segment_media_in =
            (segment.start - clip_in) + clip_->media_in() + angle.sync_offset;
        segment_clip->set_media_in(segment_media_in);

        segment_clip->set_label(angle.name);
        segment_clip->set_speed(clip_->speed());
        segment_clip->set_enabled(clip_->is_enabled());

        result.push_back(std::move(segment_clip));
    }

    return result;
}

} // namespace hola
