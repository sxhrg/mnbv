#pragma once

#include "hola/audio/audio_format.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/timecode.h"
#include "hola/core/types.h"

#include <cstddef>
#include <vector>

namespace hola::audio {

enum class AudioTransportState : i32 {
    Stopped = 0,
    Playing,
    Paused,
    Recording,
};

struct AudioLoopRange {
    i64 start_sample = 0;
    i64 end_sample = 0;
    bool enabled = false;

    bool is_valid(i64 session_start_sample = 0) const;
    i64 length_samples() const { return end_sample - start_sample; }
};

struct AudioPunchRange {
    i64 in_sample = 0;
    i64 out_sample = 0;
    bool enabled = false;

    bool is_valid(i64 session_start_sample = 0) const;
    bool contains(i64 sample_position) const;
};

struct AudioLatencyCompensation {
    i32 output_latency_samples = 0;
    i32 input_latency_samples = 0;
    i32 manual_offset_samples = 0;

    i32 output_offset_samples() const;
    i32 input_offset_samples() const;
};

struct AudioTransportSnapshot {
    AudioTransportState state = AudioTransportState::Stopped;
    i64 transport_sample = 0;
    i64 audible_sample = 0;
    i64 capture_sample = 0;
    Rational time{0, 1};
    Rational frame_position{0, 1};
    i64 frame_index = 0;
    Timecode timecode;
    bool drop_frame = false;
    f64 playback_rate = 1.0;
    bool loop_enabled = false;
    i64 loop_start_sample = 0;
    i64 loop_end_sample = 0;
    bool punch_enabled = false;
    i64 punch_in_sample = 0;
    i64 punch_out_sample = 0;
    bool record_input_active = false;
    bool wrapped = false;
    i32 wrap_count = 0;
};

class AudioTransportClock {
public:
    explicit AudioTransportClock(const AudioTimeContext& context = {});

    Signal<AudioTransportState> state_changed;
    Signal<AudioTransportSnapshot> snapshot_changed;
    Signal<AudioTransportSnapshot> loop_wrapped;

    const AudioTimeContext& time_context() const { return context_; }
    Result<void> set_time_context(const AudioTimeContext& context);

    AudioTransportState state() const { return state_; }
    bool is_running() const;
    bool is_recording() const { return state_ == AudioTransportState::Recording; }

    bool drop_frame() const { return drop_frame_; }
    Result<void> set_drop_frame(bool enabled);

    f64 playback_rate() const { return playback_rate_; }
    Result<void> set_playback_rate(f64 rate);

    i64 transport_sample() const;
    i64 preroll_samples() const { return preroll_samples_; }
    Result<void> set_preroll_samples(i64 samples);
    Result<void> set_preroll_seconds(f64 seconds);

    const AudioLoopRange& loop_range() const { return loop_; }
    Result<void> set_loop_range(i64 start_sample, i64 end_sample);
    void clear_loop_range();

    const AudioPunchRange& punch_range() const { return punch_; }
    Result<void> set_punch_range(i64 in_sample, i64 out_sample);
    void clear_punch_range();

    const AudioLatencyCompensation& latency_compensation() const { return latency_; }
    Result<void> set_latency_compensation(const AudioLatencyCompensation& latency);

    Result<void> seek_to_sample(i64 sample_position);
    Result<void> seek_to_time(const Rational& time);
    Result<void> seek_to_frame(const Rational& frame_position);
    Result<void> seek_to_timecode(const Timecode& timecode);

    Result<AudioTransportSnapshot> play();
    Result<AudioTransportSnapshot> record();
    Result<AudioTransportSnapshot> pause();
    Result<AudioTransportSnapshot> stop();
    Result<AudioTransportSnapshot> rewind();
    Result<AudioTransportSnapshot> advance(i64 rendered_samples);
    Result<AudioTransportSnapshot> snapshot() const;

private:
    Result<AudioTransportSnapshot> transition_to(AudioTransportState state);
    Result<AudioTransportSnapshot> publish_snapshot(bool wrapped, i32 wrap_count);
    Result<AudioTransportSnapshot> make_snapshot(bool wrapped, i32 wrap_count) const;
    bool record_input_active_at(i64 transport_sample) const;

    AudioTimeContext context_;
    AudioTransportState state_ = AudioTransportState::Stopped;
    bool drop_frame_ = false;
    f64 playback_rate_ = 1.0;
    f64 exact_sample_position_ = 0.0;
    i64 preroll_samples_ = 0;
    AudioLoopRange loop_;
    AudioPunchRange punch_;
    AudioLatencyCompensation latency_;
};

struct AudioSyncCorrection {
    i64 local_sample = 0;
    i64 reference_sample = 0;
    i64 predicted_reference_sample = 0;
    i64 offset_samples = 0;
    i64 suggested_nudge_samples = 0;
    f64 drift_ppm = 0.0;
    f64 suggested_playback_rate = 1.0;
    f64 rms_error_samples = 0.0;
    size_t observation_count = 0;
    bool stable = false;
};

class AudioSyncCalibrator {
public:
    explicit AudioSyncCalibrator(i32 sample_rate = 48000, size_t max_observations = 32);

    Result<void> set_sample_rate(i32 sample_rate);
    i32 sample_rate() const { return sample_rate_; }

    Result<void> set_max_observations(size_t max_observations);
    size_t max_observations() const { return max_observations_; }
    size_t observation_count() const { return observations_.size(); }

    void reset();

    Result<AudioSyncCorrection> observe(i64 local_sample, i64 reference_sample);
    Result<AudioSyncCorrection> correction_for(i64 local_sample) const;
    Result<i64> predict_reference_sample(i64 local_sample) const;

private:
    struct Observation {
        i64 local_sample = 0;
        i64 reference_sample = 0;
    };

    Result<AudioSyncCorrection> compute_correction(i64 local_sample) const;

    i32 sample_rate_ = 48000;
    size_t max_observations_ = 32;
    std::vector<Observation> observations_;
};

} // namespace hola::audio
