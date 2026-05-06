// hola/effects/audio_effects.cpp - Audio processing effect nodes implementation
// All DSP algorithms are self-implemented in pure C++. No external audio libraries.
#include "hola/effects/audio_effects.h"
#include "hola/effects/effects_common.h"
#include <cmath>
#include <algorithm>
#include <vector>
#include <functional>
#include <any>

namespace hola {

// ---- helpers ----

static f32 read_f32(const Node* node, const char* id, f32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<f32>(); } catch (...) {}
    return def;
}

static i32 read_i32(const Node* node, const char* id, i32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<i32>(); } catch (...) {}
    return def;
}

// Audio sample rate used by all audio effects
static constexpr f64 AUDIO_SAMPLE_RATE = 48000.0;
static constexpr f64 PI = 3.14159265358979323846;

// ============================================================================
// GainNode - dB gain with linear conversion and hard clamp
// ============================================================================

GainNode::GainNode() {
    add_input({"gain_db", "Gain (dB)", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
}

NodePtr GainNode::copy() const { return std::make_shared<GainNode>(); }

void GainNode::value(const NodeValueTable& input_values,
                     const NodeGlobals& globals,
                     NodeValueTable& output) const {
    f32 gain_db = fx::clampf(read_f32(this, "gain_db", 0.0f), -60.0f, 24.0f);
    f32 linear = static_cast<f32>(std::pow(10.0, static_cast<f64>(gain_db) / 20.0));

    GenerateJobData job_data;
    job_data.process_fn = [linear](f32* data, i32 width, i32 height) {
        // width = number of frames, height = number of channels
        i64 total_samples = static_cast<i64>(width) * height;
        for (i64 i = 0; i < total_samples; ++i) {
            data[i] = fx::clampf(data[i] * linear, -1.0f, 1.0f);
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// PanNode - Equal-power panning law (constant power)
// left_gain = cos((pan+1) * PI/4), right_gain = sin((pan+1) * PI/4)
// ============================================================================

PanNode::PanNode() {
    add_input({"pan", "Pan", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
}

NodePtr PanNode::copy() const { return std::make_shared<PanNode>(); }

void PanNode::value(const NodeValueTable& input_values,
                    const NodeGlobals& globals,
                    NodeValueTable& output) const {
    f32 pan = fx::clampf(read_f32(this, "pan", 0.0f), -1.0f, 1.0f);

    f32 angle = static_cast<f32>((static_cast<f64>(pan) + 1.0) * PI / 4.0);
    f32 left_gain  = std::cos(angle);
    f32 right_gain = std::sin(angle);

    GenerateJobData job_data;
    job_data.process_fn = [left_gain, right_gain](f32* data, i32 width, i32 height) {
        // width = frames, height = channels
        // Only apply panning to stereo (height == 2)
        if (height < 2) return;

        i32 channels = height;
        for (i32 f = 0; f < width; ++f) {
            i64 base = static_cast<i64>(f) * channels;
            data[base + 0] *= left_gain;
            data[base + 1] *= right_gain;
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// ParametricEQNode - Biquad filter (Audio EQ Cookbook, Robert Bristow-Johnson)
// filter_type: 0=peak, 1=lowshelf, 2=highshelf, 3=lowpass, 4=highpass
// ============================================================================

ParametricEQNode::ParametricEQNode() {
    add_input({"freq",        "Frequency (Hz)", ValueType::Float, NodeValue(ValueType::Float, 1000.0f), false, true, false});
    add_input({"gain_db",     "Gain (dB)",      ValueType::Float, NodeValue(ValueType::Float, 0.0f),    false, true, false});
    add_input({"q",           "Q",              ValueType::Float, NodeValue(ValueType::Float, 1.0f),    false, true, false});
    add_input({"filter_type", "Filter Type",    ValueType::Int,   NodeValue(ValueType::Int, 0),         false, true, false});
}

NodePtr ParametricEQNode::copy() const { return std::make_shared<ParametricEQNode>(); }

void ParametricEQNode::value(const NodeValueTable& input_values,
                              const NodeGlobals& globals,
                              NodeValueTable& output) const {
    f32 freq    = fx::clampf(read_f32(this, "freq", 1000.0f), 20.0f, 20000.0f);
    f32 gain_db = fx::clampf(read_f32(this, "gain_db", 0.0f), -24.0f, 24.0f);
    f32 q       = fx::clampf(read_f32(this, "q", 1.0f), 0.1f, 20.0f);
    i32 ftype   = std::max(0, std::min(read_i32(this, "filter_type", 0), 4));

    // Map filter_type int to BiquadType enum
    fx::BiquadType bq_type;
    switch (ftype) {
        case 0: bq_type = fx::BiquadType::Peaking;   break;
        case 1: bq_type = fx::BiquadType::LowShelf;  break;
        case 2: bq_type = fx::BiquadType::HighShelf;  break;
        case 3: bq_type = fx::BiquadType::LowPass;   break;
        case 4: bq_type = fx::BiquadType::HighPass;   break;
        default: bq_type = fx::BiquadType::Peaking;   break;
    }

    // Compute biquad coefficients using the shared utility
    fx::BiquadCoeffs coeffs = fx::biquad_calc(bq_type, AUDIO_SAMPLE_RATE,
                                               static_cast<f64>(freq),
                                               static_cast<f64>(q),
                                               static_cast<f64>(gain_db));

    GenerateJobData job_data;
    job_data.process_fn = [coeffs](f32* data, i32 width, i32 height) {
        // width = frames, height = channels
        i32 channels = height;

        // Maintain biquad state per channel
        std::vector<fx::BiquadState> states(channels);

        for (i32 f = 0; f < width; ++f) {
            for (i32 ch = 0; ch < channels; ++ch) {
                i64 idx = static_cast<i64>(f) * channels + ch;
                f64 input = static_cast<f64>(data[idx]);
                f64 output = states[ch].process(coeffs, input);
                data[idx] = static_cast<f32>(output);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// CompressorNode - Envelope follower with attack/release + gain reduction
// ============================================================================

CompressorNode::CompressorNode() {
    add_input({"threshold_db", "Threshold (dB)", ValueType::Float, NodeValue(ValueType::Float, -20.0f), false, true, false});
    add_input({"ratio",        "Ratio",          ValueType::Float, NodeValue(ValueType::Float, 4.0f),   false, true, false});
    add_input({"attack_ms",    "Attack (ms)",    ValueType::Float, NodeValue(ValueType::Float, 10.0f),  false, true, false});
    add_input({"release_ms",   "Release (ms)",   ValueType::Float, NodeValue(ValueType::Float, 100.0f), false, true, false});
    add_input({"makeup_db",    "Makeup (dB)",    ValueType::Float, NodeValue(ValueType::Float, 0.0f),   false, true, false});
}

NodePtr CompressorNode::copy() const { return std::make_shared<CompressorNode>(); }

void CompressorNode::value(const NodeValueTable& input_values,
                            const NodeGlobals& globals,
                            NodeValueTable& output) const {
    f32 threshold_db = fx::clampf(read_f32(this, "threshold_db", -20.0f), -60.0f, 0.0f);
    f32 ratio        = fx::clampf(read_f32(this, "ratio", 4.0f), 1.0f, 100.0f);
    f32 attack_ms    = fx::clampf(read_f32(this, "attack_ms", 10.0f), 0.1f, 500.0f);
    f32 release_ms   = fx::clampf(read_f32(this, "release_ms", 100.0f), 1.0f, 5000.0f);
    f32 makeup_db    = fx::clampf(read_f32(this, "makeup_db", 0.0f), -12.0f, 36.0f);

    // Precompute constants
    f64 threshold_lin = std::pow(10.0, static_cast<f64>(threshold_db) / 20.0);
    f64 makeup_lin    = std::pow(10.0, static_cast<f64>(makeup_db) / 20.0);

    // Attack/release coefficients: coeff = exp(-1 / (time_seconds * sample_rate))
    f64 attack_coeff  = std::exp(-1.0 / (static_cast<f64>(attack_ms) * 0.001 * AUDIO_SAMPLE_RATE));
    f64 release_coeff = std::exp(-1.0 / (static_cast<f64>(release_ms) * 0.001 * AUDIO_SAMPLE_RATE));
    f64 ratio_val     = static_cast<f64>(ratio);

    GenerateJobData job_data;
    job_data.process_fn = [=](f32* data, i32 width, i32 height) {
        // width = frames, height = channels
        i32 channels = height;
        f64 envelope = 0.0;

        for (i32 f = 0; f < width; ++f) {
            // Detect peak across all channels for this frame
            f64 peak = 0.0;
            for (i32 ch = 0; ch < channels; ++ch) {
                i64 idx = static_cast<i64>(f) * channels + ch;
                f64 abs_sample = std::abs(static_cast<f64>(data[idx]));
                if (abs_sample > peak) peak = abs_sample;
            }

            // Envelope follower: fast attack, slow release
            if (peak > envelope) {
                envelope = attack_coeff * envelope + (1.0 - attack_coeff) * peak;
            } else {
                envelope = release_coeff * envelope + (1.0 - release_coeff) * peak;
            }

            // Compute gain reduction
            f64 gain = 1.0;
            if (envelope > threshold_lin && envelope > 1e-10) {
                // How many dB above threshold
                f64 env_db = 20.0 * std::log10(envelope);
                f64 thresh_db = static_cast<f64>(threshold_db);
                f64 over_db = env_db - thresh_db;

                // Compressed output level in dB
                f64 compressed_db = thresh_db + over_db / ratio_val;

                // Gain reduction = desired level / actual level (in linear)
                gain = std::pow(10.0, (compressed_db - env_db) / 20.0);
            }

            // Apply gain + makeup to all channels
            for (i32 ch = 0; ch < channels; ++ch) {
                i64 idx = static_cast<i64>(f) * channels + ch;
                data[idx] = fx::clampf(static_cast<f32>(static_cast<f64>(data[idx]) * gain * makeup_lin),
                                       -1.0f, 1.0f);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// ReverbNode - Schroeder reverb
// 4 parallel comb filters + 2 series allpass filters
// Comb delays: 1557, 1617, 1491, 1422 samples (at 48kHz)
// Allpass delays: 225, 556 samples
// ============================================================================

ReverbNode::ReverbNode() {
    add_input({"room_size", "Room Size", ValueType::Float, NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"damping",   "Damping",   ValueType::Float, NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"wet",       "Wet",       ValueType::Float, NodeValue(ValueType::Float, 0.3f), false, true, false});
    add_input({"dry",       "Dry",       ValueType::Float, NodeValue(ValueType::Float, 0.7f), false, true, false});
}

NodePtr ReverbNode::copy() const { return std::make_shared<ReverbNode>(); }

void ReverbNode::value(const NodeValueTable& input_values,
                        const NodeGlobals& globals,
                        NodeValueTable& output) const {
    f32 room_size = fx::clampf(read_f32(this, "room_size", 0.5f), 0.0f, 1.0f);
    f32 damping   = fx::clampf(read_f32(this, "damping", 0.5f), 0.0f, 1.0f);
    f32 wet       = fx::clampf(read_f32(this, "wet", 0.3f), 0.0f, 1.0f);
    f32 dry       = fx::clampf(read_f32(this, "dry", 0.7f), 0.0f, 1.0f);

    // Feedback amount derived from room_size: scale [0,1] -> [0.7, 0.98]
    f64 feedback = 0.7 + static_cast<f64>(room_size) * 0.28;
    f64 damp     = static_cast<f64>(damping);

    GenerateJobData job_data;
    job_data.process_fn = [feedback, damp, wet, dry](f32* data, i32 width, i32 height) {
        // width = frames, height = channels
        i32 channels = height;
        i32 num_frames = width;

        // Comb filter delay lengths (samples at 48kHz)
        static constexpr i32 COMB_DELAYS[4] = { 1557, 1617, 1491, 1422 };
        // Allpass filter delay lengths
        static constexpr i32 AP_DELAYS[2] = { 225, 556 };

        // Process each channel independently
        for (i32 ch = 0; ch < channels; ++ch) {

            // ---- Comb filters (4 parallel) ----
            // Each comb filter: circular buffer + lowpass in feedback loop
            struct CombFilter {
                std::vector<f64> buffer;
                i32 size = 0;
                i32 write_pos = 0;
                f64 filter_state = 0.0; // one-pole lowpass state for damping
            };

            CombFilter combs[4];
            for (i32 c = 0; c < 4; ++c) {
                combs[c].size = COMB_DELAYS[c];
                combs[c].buffer.resize(combs[c].size, 0.0);
                combs[c].write_pos = 0;
                combs[c].filter_state = 0.0;
            }

            // ---- Allpass filters (2 series) ----
            struct AllpassFilter {
                std::vector<f64> buffer;
                i32 size = 0;
                i32 write_pos = 0;
            };

            AllpassFilter allpasses[2];
            for (i32 a = 0; a < 2; ++a) {
                allpasses[a].size = AP_DELAYS[a];
                allpasses[a].buffer.resize(allpasses[a].size, 0.0);
                allpasses[a].write_pos = 0;
            }

            static constexpr f64 AP_GAIN = 0.5; // allpass feedback coefficient

            for (i32 f = 0; f < num_frames; ++f) {
                i64 idx = static_cast<i64>(f) * channels + ch;
                f64 input = static_cast<f64>(data[idx]);

                // Sum output of 4 parallel comb filters
                f64 comb_sum = 0.0;
                for (i32 c = 0; c < 4; ++c) {
                    auto& cb = combs[c];

                    // Read from delay line
                    f64 delayed = cb.buffer[cb.write_pos];

                    // One-pole lowpass in feedback path (damping)
                    // filter_state = delayed * (1 - damp) + filter_state * damp
                    cb.filter_state = delayed * (1.0 - damp) + cb.filter_state * damp;

                    // Write: input + feedback * filtered_delayed
                    cb.buffer[cb.write_pos] = input + feedback * cb.filter_state;

                    // Advance write position
                    cb.write_pos = (cb.write_pos + 1) % cb.size;

                    comb_sum += delayed;
                }

                // Pass through 2 series allpass filters
                f64 ap_out = comb_sum;
                for (i32 a = 0; a < 2; ++a) {
                    auto& ap = allpasses[a];

                    f64 delayed = ap.buffer[ap.write_pos];
                    f64 ap_input = ap_out;

                    // Allpass: output = -input + delayed
                    // buffer[write] = input + gain * delayed
                    ap_out = -ap_input + delayed;
                    ap.buffer[ap.write_pos] = ap_input + AP_GAIN * delayed;

                    ap.write_pos = (ap.write_pos + 1) % ap.size;
                }

                // Mix dry/wet
                data[idx] = fx::clampf(static_cast<f32>(
                    static_cast<f64>(dry) * input + static_cast<f64>(wet) * ap_out),
                    -1.0f, 1.0f);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// DelayNode - Circular buffer delay line with feedback
// ============================================================================

DelayNode::DelayNode() {
    add_input({"delay_ms", "Delay (ms)", ValueType::Float, NodeValue(ValueType::Float, 250.0f), false, true, false});
    add_input({"feedback", "Feedback",   ValueType::Float, NodeValue(ValueType::Float, 0.3f),   false, true, false});
    add_input({"wet",      "Wet",        ValueType::Float, NodeValue(ValueType::Float, 0.5f),   false, true, false});
    add_input({"dry",      "Dry",        ValueType::Float, NodeValue(ValueType::Float, 0.5f),   false, true, false});
}

NodePtr DelayNode::copy() const { return std::make_shared<DelayNode>(); }

void DelayNode::value(const NodeValueTable& input_values,
                       const NodeGlobals& globals,
                       NodeValueTable& output) const {
    f32 delay_ms = fx::clampf(read_f32(this, "delay_ms", 250.0f), 0.0f, 5000.0f);
    f32 feedback = fx::clampf(read_f32(this, "feedback", 0.3f), 0.0f, 0.95f);
    f32 wet      = fx::clampf(read_f32(this, "wet", 0.5f), 0.0f, 1.0f);
    f32 dry      = fx::clampf(read_f32(this, "dry", 0.5f), 0.0f, 1.0f);

    // delay_samples = delay_ms * 48000 / 1000
    i32 delay_samples = static_cast<i32>(static_cast<f64>(delay_ms) * AUDIO_SAMPLE_RATE / 1000.0);
    if (delay_samples < 1) delay_samples = 1;

    GenerateJobData job_data;
    job_data.process_fn = [delay_samples, feedback, wet, dry](f32* data, i32 width, i32 height) {
        // width = frames, height = channels
        i32 channels = height;
        i32 num_frames = width;

        // Process each channel independently with its own delay buffer
        for (i32 ch = 0; ch < channels; ++ch) {
            std::vector<f32> buffer(delay_samples, 0.0f);
            i32 write_pos = 0;
            i32 read_pos = 0; // read_pos starts at 0, write_pos starts at 0
                               // since buffer is zeroed, first delay_samples outputs are 0

            for (i32 f = 0; f < num_frames; ++f) {
                i64 idx = static_cast<i64>(f) * channels + ch;
                f32 input = data[idx];

                // Read delayed sample
                f32 delayed = buffer[read_pos];

                // Write to delay buffer: input + feedback * delayed
                buffer[write_pos] = input + feedback * delayed;

                // Output: dry * input + wet * delayed
                data[idx] = fx::clampf(dry * input + wet * delayed, -1.0f, 1.0f);

                // Advance positions
                write_pos = (write_pos + 1) % delay_samples;
                read_pos  = (read_pos + 1) % delay_samples;
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// LimiterNode - Brick-wall limiter with instant attack, smooth release
// ============================================================================

LimiterNode::LimiterNode() {
    add_input({"ceiling_db", "Ceiling (dB)", ValueType::Float, NodeValue(ValueType::Float, -0.3f), false, true, false});
    add_input({"release_ms", "Release (ms)", ValueType::Float, NodeValue(ValueType::Float, 50.0f), false, true, false});
}

NodePtr LimiterNode::copy() const { return std::make_shared<LimiterNode>(); }

void LimiterNode::value(const NodeValueTable& input_values,
                         const NodeGlobals& globals,
                         NodeValueTable& output) const {
    f32 ceiling_db = fx::clampf(read_f32(this, "ceiling_db", -0.3f), -24.0f, 0.0f);
    f32 release_ms = fx::clampf(read_f32(this, "release_ms", 50.0f), 1.0f, 1000.0f);

    f64 ceiling_lin  = std::pow(10.0, static_cast<f64>(ceiling_db) / 20.0);
    f64 release_coeff = std::exp(-1.0 / (static_cast<f64>(release_ms) * 0.001 * AUDIO_SAMPLE_RATE));

    GenerateJobData job_data;
    job_data.process_fn = [ceiling_lin, release_coeff](f32* data, i32 width, i32 height) {
        // width = frames, height = channels
        i32 channels = height;
        i32 num_frames = width;

        // Peak envelope tracker (shared across channels for linked limiting)
        f64 envelope = 0.0;

        for (i32 f = 0; f < num_frames; ++f) {
            // Find peak across all channels for this frame
            f64 peak = 0.0;
            for (i32 ch = 0; ch < channels; ++ch) {
                i64 idx = static_cast<i64>(f) * channels + ch;
                f64 abs_sample = std::abs(static_cast<f64>(data[idx]));
                if (abs_sample > peak) peak = abs_sample;
            }

            // Envelope follower: instant attack (no smoothing when rising),
            // smooth release (exponential decay)
            if (peak > envelope) {
                envelope = peak; // instant attack
            } else {
                envelope = release_coeff * envelope + (1.0 - release_coeff) * peak;
            }

            // Compute gain: if envelope exceeds ceiling, reduce gain
            f64 gain = 1.0;
            if (envelope > ceiling_lin && envelope > 1e-10) {
                gain = ceiling_lin / envelope;
            }

            // Apply gain to all channels
            for (i32 ch = 0; ch < channels; ++ch) {
                i64 idx = static_cast<i64>(f) * channels + ch;
                data[idx] = fx::clampf(static_cast<f32>(static_cast<f64>(data[idx]) * gain),
                                       -1.0f, 1.0f);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

} // namespace hola
