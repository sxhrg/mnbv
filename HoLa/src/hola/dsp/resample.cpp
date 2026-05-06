// hola/dsp/resample.cpp - sample rate conversion implementation
#include "hola/dsp/resample.h"
#include "hola/algo/math_utils.h"
#include "hola/algo/special_functions.h"
#include <cmath>
#include <algorithm>
#include <vector>

namespace hola::dsp {

using namespace hola;

static constexpr i32 kSincTaps = 8; // half-width; total kernel = 2*kSincTaps

Result<std::shared_ptr<AudioBuffer>> resample_ratio(
    const AudioBuffer& input,
    f64 ratio,
    ResampleQuality quality)
{
    if (ratio <= 0.0) {
        return Status::invalid_argument("Resample ratio must be positive", "dsp");
    }

    i32 ch = input.channels();
    i32 src_n = input.sample_count();
    i32 sr = input.sample_rate();
    if (ch <= 0 || src_n <= 0 || sr <= 0) {
        return Status::invalid_argument("Invalid input buffer", "dsp");
    }

    i32 dst_n = std::max(1, static_cast<i32>(std::round(static_cast<f64>(src_n) * ratio)));
    auto output = AudioBuffer::create(ch, dst_n, sr);
    if (!output) {
        return Status::internal("Failed to allocate output buffer", "dsp");
    }

    const f32* src = input.data();
    f32* dst = output->data();

    f64 src_step = 1.0 / ratio; // step in source per output sample

    for (i32 c = 0; c < ch; ++c) {
        for (i32 i = 0; i < dst_n; ++i) {
            f64 src_pos = static_cast<f64>(i) * src_step;

            f32 val = 0.0f;

            switch (quality) {
                case ResampleQuality::Nearest: {
                    i32 idx = std::clamp(static_cast<i32>(std::round(src_pos)), 0, src_n - 1);
                    val = src[idx * ch + c];
                    break;
                }
                case ResampleQuality::Linear: {
                    i32 idx0 = static_cast<i32>(std::floor(src_pos));
                    f64 frac = src_pos - static_cast<f64>(idx0);
                    i32 idx1 = idx0 + 1;
                    idx0 = std::clamp(idx0, 0, src_n - 1);
                    idx1 = std::clamp(idx1, 0, src_n - 1);
                    f32 s0 = src[idx0 * ch + c];
                    f32 s1 = src[idx1 * ch + c];
                    val = static_cast<f32>(s0 + (s1 - s0) * frac);
                    break;
                }
                case ResampleQuality::Sinc: {
                    i32 center = static_cast<i32>(std::floor(src_pos));
                    f64 frac = src_pos - static_cast<f64>(center);
                    f64 sum = 0.0;
                    f64 weight_sum = 0.0;
                    for (i32 k = -kSincTaps + 1; k <= kSincTaps; ++k) {
                        i32 idx = center + k;
                        if (idx < 0 || idx >= src_n) continue;
                        f64 w = algo::lanczos_kernel(frac - static_cast<f64>(k), kSincTaps);
                        sum += static_cast<f64>(src[idx * ch + c]) * w;
                        weight_sum += w;
                    }
                    if (weight_sum > 1e-12) {
                        val = static_cast<f32>(sum / weight_sum);
                    }
                    break;
                }
            }

            dst[i * ch + c] = val;
        }
    }

    return output;
}

Result<std::shared_ptr<AudioBuffer>> resample(
    const AudioBuffer& input,
    i32 target_sample_rate,
    ResampleQuality quality)
{
    if (target_sample_rate <= 0) {
        return Status::invalid_argument("Target sample rate must be positive", "dsp");
    }
    if (input.sample_rate() <= 0) {
        return Status::invalid_argument("Input sample rate is invalid", "dsp");
    }

    f64 ratio = static_cast<f64>(target_sample_rate) / static_cast<f64>(input.sample_rate());
    auto result = resample_ratio(input, ratio, quality);
    if (!result.ok()) return result.error();

    // The output buffer should report the target sample rate.
    // Since AudioBuffer::create sets sample_rate from the input's rate,
    // we need to create a new buffer with the correct rate.
    auto& buf = result.value();
    i32 dst_n = buf->sample_count();
    i32 ch = buf->channels();
    auto output = AudioBuffer::create(ch, dst_n, target_sample_rate);
    if (!output) {
        return Status::internal("Failed to allocate output buffer", "dsp");
    }
    std::copy(buf->data(), buf->data() + buf->total_samples(), output->data());
    return output;
}

} // namespace hola::dsp
