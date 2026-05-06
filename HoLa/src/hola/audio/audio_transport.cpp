#include "hola/audio/audio_transport.h"
#include "hola/algo/timing.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace hola::audio {

namespace {

constexpr std::string_view kTransportDomain = "audio_transport";
constexpr std::string_view kSyncDomain = "audio_sync";
constexpr f64 kMinPlaybackRate = 0.125;
constexpr f64 kMaxPlaybackRate = 8.0;

i64 quantize_sample_position(f64 sample_position) {
    return static_cast<i64>(std::floor(sample_position + 1e-9));
}

bool is_finite_number(f64 value) {
    return std::isfinite(value) != 0;
}

} // namespace

bool AudioLoopRange::is_valid(i64 session_start_sample) const {
    if (!enabled) {
        return true;
    }
    return start_sample >= session_start_sample && end_sample > start_sample;
}

bool AudioPunchRange::is_valid(i64 session_start_sample) const {
    if (!enabled) {
        return true;
    }
    return in_sample >= session_start_sample && out_sample > in_sample;
}

bool AudioPunchRange::contains(i64 sample_position) const {
    return enabled && sample_position >= in_sample && sample_position < out_sample;
}

i32 AudioLatencyCompensation::output_offset_samples() const {
    return output_latency_samples + manual_offset_samples;
}

i32 AudioLatencyCompensation::input_offset_samples() const {
    return input_latency_samples + manual_offset_samples;
}

AudioTransportClock::AudioTransportClock(const AudioTimeContext& context)
    : context_(context.is_valid() ? context : AudioTimeContext{}) {
    exact_sample_position_ = static_cast<f64>(context_.session_start_sample);
}

Result<void> AudioTransportClock::set_time_context(const AudioTimeContext& context) {
    HOLA_TRY(validate_audio_time_context(context));

    if (loop_.enabled && !loop_.is_valid(context.session_start_sample)) {
        return Status::failed_precondition(
            "Audio loop range falls before the new session start sample",
            std::string(kTransportDomain));
    }
    if (punch_.enabled && !punch_.is_valid(context.session_start_sample)) {
        return Status::failed_precondition(
            "Audio punch range falls before the new session start sample",
            std::string(kTransportDomain));
    }
    if (drop_frame_ && !supports_drop_frame_timecode(context.frame_rate)) {
        return Status::failed_precondition(
            "Drop-frame timecode is not supported by the new frame rate",
            std::string(kTransportDomain));
    }

    context_ = context;
    if (transport_sample() < context_.session_start_sample) {
        exact_sample_position_ = static_cast<f64>(context_.session_start_sample);
    }

    auto snapshot_res = publish_snapshot(false, 0);
    if (!snapshot_res.ok()) {
        return snapshot_res.error();
    }
    return {};
}

bool AudioTransportClock::is_running() const {
    return state_ == AudioTransportState::Playing || state_ == AudioTransportState::Recording;
}

Result<void> AudioTransportClock::set_drop_frame(bool enabled) {
    if (enabled && !supports_drop_frame_timecode(context_.frame_rate)) {
        return Status::invalid_argument(
            "Drop-frame timecode requires a drop-frame-capable frame rate",
            std::string(kTransportDomain));
    }
    drop_frame_ = enabled;
    auto snapshot_res = publish_snapshot(false, 0);
    if (!snapshot_res.ok()) {
        return snapshot_res.error();
    }
    return {};
}

Result<void> AudioTransportClock::set_playback_rate(f64 rate) {
    if (!is_finite_number(rate) || rate < kMinPlaybackRate || rate > kMaxPlaybackRate) {
        return Status::invalid_argument(
            "Playback rate must be finite and within [0.125, 8.0]",
            std::string(kTransportDomain));
    }
    playback_rate_ = rate;
    auto snapshot_res = publish_snapshot(false, 0);
    if (!snapshot_res.ok()) {
        return snapshot_res.error();
    }
    return {};
}

i64 AudioTransportClock::transport_sample() const {
    return std::max(context_.session_start_sample, quantize_sample_position(exact_sample_position_));
}

Result<void> AudioTransportClock::set_preroll_samples(i64 samples) {
    if (samples < 0) {
        return Status::invalid_argument("Preroll samples must be non-negative",
                                        std::string(kTransportDomain));
    }
    preroll_samples_ = samples;
    return {};
}

Result<void> AudioTransportClock::set_preroll_seconds(f64 seconds) {
    auto samples_res = seconds_to_samples(seconds, context_.sample_rate, AudioTimeRounding::Nearest);
    if (!samples_res.ok()) {
        return samples_res.error();
    }
    return set_preroll_samples(samples_res.value());
}

Result<void> AudioTransportClock::set_loop_range(i64 start_sample, i64 end_sample) {
    AudioLoopRange loop{start_sample, end_sample, true};
    if (!loop.is_valid(context_.session_start_sample)) {
        return Status::invalid_argument("Loop range must be ordered and stay within the session",
                                        std::string(kTransportDomain));
    }
    loop_ = loop;
    auto snapshot_res = publish_snapshot(false, 0);
    if (!snapshot_res.ok()) {
        return snapshot_res.error();
    }
    return {};
}

void AudioTransportClock::clear_loop_range() {
    loop_ = {};
    (void)publish_snapshot(false, 0);
}

Result<void> AudioTransportClock::set_punch_range(i64 in_sample, i64 out_sample) {
    AudioPunchRange punch{in_sample, out_sample, true};
    if (!punch.is_valid(context_.session_start_sample)) {
        return Status::invalid_argument("Punch range must be ordered and stay within the session",
                                        std::string(kTransportDomain));
    }
    punch_ = punch;
    auto snapshot_res = publish_snapshot(false, 0);
    if (!snapshot_res.ok()) {
        return snapshot_res.error();
    }
    return {};
}

void AudioTransportClock::clear_punch_range() {
    punch_ = {};
    (void)publish_snapshot(false, 0);
}

Result<void> AudioTransportClock::set_latency_compensation(const AudioLatencyCompensation& latency) {
    if (latency.output_latency_samples < 0 || latency.input_latency_samples < 0) {
        return Status::invalid_argument("Audio device latencies must be non-negative",
                                        std::string(kTransportDomain));
    }
    latency_ = latency;
    auto snapshot_res = publish_snapshot(false, 0);
    if (!snapshot_res.ok()) {
        return snapshot_res.error();
    }
    return {};
}

Result<void> AudioTransportClock::seek_to_sample(i64 sample_position) {
    if (sample_position < context_.session_start_sample) {
        return Status::invalid_argument("Seek target cannot precede the session start sample",
                                        std::string(kTransportDomain));
    }
    exact_sample_position_ = static_cast<f64>(sample_position);
    auto snapshot_res = publish_snapshot(false, 0);
    if (!snapshot_res.ok()) {
        return snapshot_res.error();
    }
    return {};
}

Result<void> AudioTransportClock::seek_to_time(const Rational& time) {
    auto sample_res =
        time_to_sample_position(time, context_, AudioTimeRounding::Nearest);
    if (!sample_res.ok()) {
        return sample_res.error();
    }
    return seek_to_sample(sample_res.value());
}

Result<void> AudioTransportClock::seek_to_frame(const Rational& frame_position) {
    auto sample_res =
        frame_to_sample_position(frame_position, context_, AudioTimeRounding::Nearest);
    if (!sample_res.ok()) {
        return sample_res.error();
    }
    return seek_to_sample(sample_res.value());
}

Result<void> AudioTransportClock::seek_to_timecode(const Timecode& timecode) {
    auto sample_res =
        timecode_to_sample_position(timecode, context_, AudioTimeRounding::Nearest);
    if (!sample_res.ok()) {
        return sample_res.error();
    }
    return seek_to_sample(sample_res.value());
}

Result<AudioTransportSnapshot> AudioTransportClock::play() {
    return transition_to(AudioTransportState::Playing);
}

Result<AudioTransportSnapshot> AudioTransportClock::record() {
    return transition_to(AudioTransportState::Recording);
}

Result<AudioTransportSnapshot> AudioTransportClock::pause() {
    if (!is_running()) {
        return Status::failed_precondition("Pause requires the transport to be running",
                                           std::string(kTransportDomain));
    }
    return transition_to(AudioTransportState::Paused);
}

Result<AudioTransportSnapshot> AudioTransportClock::stop() {
    return transition_to(AudioTransportState::Stopped);
}

Result<AudioTransportSnapshot> AudioTransportClock::rewind() {
    exact_sample_position_ = static_cast<f64>(context_.session_start_sample);
    return publish_snapshot(false, 0);
}

Result<AudioTransportSnapshot> AudioTransportClock::advance(i64 rendered_samples) {
    if (rendered_samples < 0) {
        return Status::invalid_argument("Rendered sample count must be non-negative",
                                        std::string(kTransportDomain));
    }

    bool wrapped = false;
    i32 wrap_count = 0;

    if (is_running() && rendered_samples > 0) {
        exact_sample_position_ += static_cast<f64>(rendered_samples) * playback_rate_;

        if (loop_.enabled && loop_.length_samples() > 0 &&
            exact_sample_position_ >= static_cast<f64>(loop_.end_sample)) {
            const f64 loop_start = static_cast<f64>(loop_.start_sample);
            const f64 loop_length = static_cast<f64>(loop_.length_samples());
            const f64 loop_offset = exact_sample_position_ - loop_start;
            wrap_count = std::max<i32>(1, static_cast<i32>(std::floor(loop_offset / loop_length)));
            const f64 wrapped_offset = std::fmod(loop_offset, loop_length);
            exact_sample_position_ = loop_start + wrapped_offset;
            wrapped = true;
        }
    }

    return publish_snapshot(wrapped, wrap_count);
}

Result<AudioTransportSnapshot> AudioTransportClock::snapshot() const {
    return make_snapshot(false, 0);
}

Result<AudioTransportSnapshot> AudioTransportClock::transition_to(AudioTransportState state) {
    if (state_ != state) {
        state_ = state;
        state_changed.emit(state_);
    }
    return publish_snapshot(false, 0);
}

Result<AudioTransportSnapshot> AudioTransportClock::publish_snapshot(bool wrapped, i32 wrap_count) {
    auto snapshot_res = make_snapshot(wrapped, wrap_count);
    if (!snapshot_res.ok()) {
        return snapshot_res.error();
    }
    snapshot_changed.emit(snapshot_res.value());
    if (wrapped) {
        loop_wrapped.emit(snapshot_res.value());
    }
    return snapshot_res;
}

Result<AudioTransportSnapshot> AudioTransportClock::make_snapshot(bool wrapped, i32 wrap_count) const {
    AudioTransportSnapshot snapshot;
    snapshot.state = state_;
    snapshot.transport_sample = transport_sample();
    snapshot.audible_sample =
        snapshot.transport_sample - static_cast<i64>(latency_.output_offset_samples());
    snapshot.capture_sample =
        snapshot.transport_sample + static_cast<i64>(latency_.input_offset_samples());
    snapshot.drop_frame = drop_frame_;
    snapshot.playback_rate = playback_rate_;
    snapshot.loop_enabled = loop_.enabled;
    snapshot.loop_start_sample = loop_.start_sample;
    snapshot.loop_end_sample = loop_.end_sample;
    snapshot.punch_enabled = punch_.enabled;
    snapshot.punch_in_sample = punch_.in_sample;
    snapshot.punch_out_sample = punch_.out_sample;
    snapshot.record_input_active = record_input_active_at(snapshot.transport_sample);
    snapshot.wrapped = wrapped;
    snapshot.wrap_count = wrap_count;

    auto time_res = sample_position_to_time(snapshot.transport_sample, context_);
    if (!time_res.ok()) {
        return time_res.error();
    }
    snapshot.time = time_res.value();

    auto frame_res = sample_position_to_frame(snapshot.transport_sample, context_);
    if (!frame_res.ok()) {
        return frame_res.error();
    }
    snapshot.frame_position = frame_res.value();

    auto frame_index_res =
        sample_position_to_frame_index(snapshot.transport_sample, context_, AudioTimeRounding::Nearest);
    if (!frame_index_res.ok()) {
        return frame_index_res.error();
    }
    snapshot.frame_index = frame_index_res.value();

    auto timecode_res = sample_position_to_timecode(
        snapshot.transport_sample,
        context_,
        drop_frame_,
        AudioTimeRounding::Nearest);
    if (!timecode_res.ok()) {
        return timecode_res.error();
    }
    snapshot.timecode = timecode_res.value();

    return snapshot;
}

bool AudioTransportClock::record_input_active_at(i64 transport_sample) const {
    if (state_ != AudioTransportState::Recording) {
        return false;
    }
    return !punch_.enabled || punch_.contains(transport_sample);
}

AudioSyncCalibrator::AudioSyncCalibrator(i32 sample_rate, size_t max_observations) {
    (void)set_sample_rate(sample_rate);
    (void)set_max_observations(max_observations);
}

Result<void> AudioSyncCalibrator::set_sample_rate(i32 sample_rate) {
    if (sample_rate <= 0) {
        return Status::invalid_argument("Sample rate must be positive", std::string(kSyncDomain));
    }
    sample_rate_ = sample_rate;
    return {};
}

Result<void> AudioSyncCalibrator::set_max_observations(size_t max_observations) {
    if (max_observations == 0) {
        return Status::invalid_argument("Max observations must be at least 1",
                                        std::string(kSyncDomain));
    }
    max_observations_ = max_observations;
    if (observations_.size() > max_observations_) {
        observations_.erase(observations_.begin(),
                            observations_.begin() +
                                static_cast<std::ptrdiff_t>(observations_.size() - max_observations_));
    }
    return {};
}

void AudioSyncCalibrator::reset() {
    observations_.clear();
}

Result<AudioSyncCorrection> AudioSyncCalibrator::observe(i64 local_sample, i64 reference_sample) {
    if (local_sample < 0 || reference_sample < 0) {
        return Status::invalid_argument("Sync observations must be non-negative sample positions",
                                        std::string(kSyncDomain));
    }
    if (!observations_.empty()) {
        const Observation& last = observations_.back();
        if (local_sample <= last.local_sample) {
            return Status::invalid_argument("Sync observations must advance local sample positions",
                                            std::string(kSyncDomain));
        }
        if (reference_sample <= last.reference_sample) {
            return Status::invalid_argument(
                "Sync observations must advance reference sample positions",
                std::string(kSyncDomain));
        }
    }

    observations_.push_back({local_sample, reference_sample});
    if (observations_.size() > max_observations_) {
        observations_.erase(observations_.begin());
    }
    return compute_correction(local_sample);
}

Result<AudioSyncCorrection> AudioSyncCalibrator::correction_for(i64 local_sample) const {
    if (local_sample < 0) {
        return Status::invalid_argument("Local sample position must be non-negative",
                                        std::string(kSyncDomain));
    }
    return compute_correction(local_sample);
}

Result<i64> AudioSyncCalibrator::predict_reference_sample(i64 local_sample) const {
    auto correction_res = correction_for(local_sample);
    if (!correction_res.ok()) {
        return correction_res.error();
    }
    return correction_res.value().predicted_reference_sample;
}

Result<AudioSyncCorrection> AudioSyncCalibrator::compute_correction(i64 local_sample) const {
    if (observations_.empty()) {
        return Status::failed_precondition("Sync calibration requires at least one observation",
                                           std::string(kSyncDomain));
    }

    AudioSyncCorrection correction;
    correction.local_sample = local_sample;
    correction.reference_sample = observations_.back().reference_sample;
    const f64 stable_error_limit = std::max(4.0, static_cast<f64>(sample_rate_) / 4000.0);
    algo::timing::DriftEstimator estimator({max_observations_, stable_error_limit});
    for (const Observation& observation : observations_) {
        auto observe_res =
            estimator.observe(observation.local_sample, observation.reference_sample);
        if (!observe_res.ok()) {
            return observe_res.error().with_context("audio sync calibration");
        }
    }

    auto estimate_res = estimator.estimate(local_sample);
    if (!estimate_res.ok()) {
        return estimate_res.error().with_context("audio sync calibration");
    }

    const algo::timing::DriftEstimate& estimate = estimate_res.value();
    correction.predicted_reference_sample = estimate.predicted_reference_time;
    correction.offset_samples = estimate.offset;
    correction.suggested_nudge_samples = estimate.offset;
    correction.drift_ppm = estimate.drift_ppm;
    correction.suggested_playback_rate = estimate.slope;
    correction.rms_error_samples = estimate.rms_error;
    correction.observation_count = estimate.observation_count;
    correction.stable = estimate.stable;

    return correction;
}

} // namespace hola::audio
