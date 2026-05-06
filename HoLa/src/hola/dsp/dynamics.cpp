// hola/dsp/dynamics.cpp - dynamics processing implementation
#include "hola/dsp/dynamics.h"
#include <cmath>
#include <algorithm>

namespace hola::dsp {

using namespace hola;

// Envelope follower coefficient from time constant in ms
static f32 env_coeff(f32 time_ms, f32 sample_rate) {
    if (time_ms <= 0.0f) return 0.0f;
    return std::exp(-1.0f / (time_ms * 0.001f * sample_rate));
}

// Compute gain reduction in dB for compressor
static f32 compressor_gain_db(f32 input_db, const CompressorParams& p) {
    f32 overshoot = input_db - p.threshold_db;
    if (p.knee_db > 0.0f && overshoot > -p.knee_db / 2.0f && overshoot < p.knee_db / 2.0f) {
        // Soft knee region
        f32 x = overshoot + p.knee_db / 2.0f;
        f32 compressed = x * x / (2.0f * p.knee_db);
        return compressed * (1.0f / p.ratio - 1.0f);
    } else if (overshoot <= -p.knee_db / 2.0f) {
        return 0.0f;
    } else {
        return overshoot * (1.0f / p.ratio - 1.0f);
    }
}

Result<void> apply_compressor(AudioBuffer& buffer, const CompressorParams& params) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    if (ch <= 0 || n <= 0) return Status::invalid_argument("Empty buffer", "dsp");
    if (params.ratio < 1.0f) return Status::invalid_argument("Ratio must be >= 1.0", "dsp");

    f32 sr = static_cast<f32>(buffer.sample_rate());
    f32 attack_coeff = env_coeff(params.attack_ms, sr);
    f32 release_coeff = env_coeff(params.release_ms, sr);
    f32 makeup_linear = db_to_linear(params.makeup_gain_db);

    f32 env_db = -120.0f;
    f32* data = buffer.data();

    for (i32 i = 0; i < n; ++i) {
        // Detect peak across all channels for this sample
        f32 peak = 0.0f;
        for (i32 c = 0; c < ch; ++c) {
            f32 abs_val = std::abs(data[i * ch + c]);
            if (abs_val > peak) peak = abs_val;
        }

        f32 input_db = linear_to_db(peak);
        f32 target_db = compressor_gain_db(input_db, params);

        // Smooth envelope
        if (target_db < env_db) {
            env_db = attack_coeff * env_db + (1.0f - attack_coeff) * target_db;
        } else {
            env_db = release_coeff * env_db + (1.0f - release_coeff) * target_db;
        }

        f32 gain = db_to_linear(env_db) * makeup_linear;
        for (i32 c = 0; c < ch; ++c) {
            data[i * ch + c] *= gain;
        }
    }
    return {};
}

Result<void> apply_limiter(AudioBuffer& buffer, const LimiterParams& params) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    if (ch <= 0 || n <= 0) return Status::invalid_argument("Empty buffer", "dsp");

    f32 ceiling = db_to_linear(params.ceiling_db);
    f32 sr = static_cast<f32>(buffer.sample_rate());
    f32 release_coeff = env_coeff(params.release_ms, sr);

    f32 gain = 1.0f;
    f32* data = buffer.data();

    for (i32 i = 0; i < n; ++i) {
        // Find peak across channels
        f32 peak = 0.0f;
        for (i32 c = 0; c < ch; ++c) {
            f32 abs_val = std::abs(data[i * ch + c]);
            if (abs_val > peak) peak = abs_val;
        }

        // Compute required gain
        f32 target_gain = (peak > ceiling) ? ceiling / peak : 1.0f;

        // Instant attack, smooth release
        if (target_gain < gain) {
            gain = target_gain;
        } else {
            gain = release_coeff * gain + (1.0f - release_coeff) * target_gain;
        }

        for (i32 c = 0; c < ch; ++c) {
            data[i * ch + c] *= gain;
        }
    }
    return {};
}

Result<void> apply_gate(AudioBuffer& buffer, const GateParams& params) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    if (ch <= 0 || n <= 0) return Status::invalid_argument("Empty buffer", "dsp");

    f32 sr = static_cast<f32>(buffer.sample_rate());
    f32 attack_coeff = env_coeff(params.attack_ms, sr);
    f32 release_coeff = env_coeff(params.release_ms, sr);
    f32 range_linear = db_to_linear(params.range_db);

    f32 env = 0.0f;
    f32* data = buffer.data();

    for (i32 i = 0; i < n; ++i) {
        f32 peak = 0.0f;
        for (i32 c = 0; c < ch; ++c) {
            f32 abs_val = std::abs(data[i * ch + c]);
            if (abs_val > peak) peak = abs_val;
        }

        f32 input_db = linear_to_db(peak);
        f32 target = (input_db >= params.threshold_db) ? 1.0f : range_linear;

        if (target > env) {
            env = attack_coeff * env + (1.0f - attack_coeff) * target;
        } else {
            env = release_coeff * env + (1.0f - release_coeff) * target;
        }

        for (i32 c = 0; c < ch; ++c) {
            data[i * ch + c] *= env;
        }
    }
    return {};
}

Result<void> normalize(AudioBuffer& buffer, f32 target_db) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    if (ch <= 0 || n <= 0) return Status::invalid_argument("Empty buffer", "dsp");

    auto peaks = buffer.peak_levels();
    f32 max_peak = 0.0f;
    for (f32 p : peaks) {
        if (p > max_peak) max_peak = p;
    }

    if (max_peak < 1e-10f) return {}; // silence, nothing to normalize

    f32 target_linear = db_to_linear(target_db);
    f32 gain = target_linear / max_peak;

    f32* data = buffer.data();
    i32 total = n * ch;
    for (i32 i = 0; i < total; ++i) {
        data[i] *= gain;
    }
    return {};
}

void apply_gain(AudioBuffer& buffer, f32 gain_db) {
    f32 gain = db_to_linear(gain_db);
    f32* data = buffer.data();
    i32 total = buffer.sample_count() * buffer.channels();
    for (i32 i = 0; i < total; ++i) {
        data[i] *= gain;
    }
}

} // namespace hola::dsp
