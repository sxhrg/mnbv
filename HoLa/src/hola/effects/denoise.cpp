// SPDX-License-Identifier: Apache-2.0
// hola/effects/denoise.cpp - Professional Noise Reduction Engine Implementation

#include "hola/effects/denoise.h"
#include "hola/algo/statistics.h"
#include "hola/effects/effects_common.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

namespace hola {

namespace {

const f32 kPi = 3.14159265358979323846f;
const f32 kSqrt2 = 1.41421356237309504880f;
const f32 kInvSqrt2 = 0.70710678118654752440f;

f32 read_f32(const Node* node, const char* id, f32 def) {
  try {
    NodeValue value = node->get_value(id);
    if (!value.is_null()) {
      return value.get<f32>();
    }
  } catch (...) {}
  return def;
}

i32 read_i32(const Node* node, const char* id, i32 def) {
  try {
    NodeValue value = node->get_value(id);
    if (!value.is_null()) {
      return value.get<i32>();
    }
  } catch (...) {}
  return def;
}

bool read_bool(const Node* node, const char* id, bool def) {
  try {
    NodeValue value = node->get_value(id);
    if (!value.is_null()) {
      return value.get<bool>();
    }
  } catch (...) {}
  return def;
}

inline f32 sqr(f32 x) { return x * x; }

inline i32 clamp_i(i32 v, i32 lo, i32 hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

inline f32 rgb_to_y(f32 r, f32 g, f32 b) {
  return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

inline f32 rgb_to_cb(f32 r, f32 g, f32 b) {
  return -0.1146f * r - 0.3854f * g + 0.5f * b + 0.5f;
}

inline f32 rgb_to_cr(f32 r, f32 g, f32 b) {
  return 0.5f * r - 0.4542f * g - 0.0458f * b + 0.5f;
}

inline void ycbcr_to_rgb(f32 y, f32 cb, f32 cr, f32& r, f32& g, f32& b) {
  cb -= 0.5f;
  cr -= 0.5f;
  r = y + 1.5748f * cr;
  g = y - 0.1873f * cb - 0.4681f * cr;
  b = y + 1.8556f * cb;
}

}  // namespace

// ===========================================================================
// NoiseProfile
// ===========================================================================

void NoiseProfile::reset() {
  sigma_per_channel = {0.0f, 0.0f, 0.0f};
  sigma_luminance = 0.0f;
  sigma_chrominance = 0.0f;
  noise_curve.clear();
  estimated_iso = 0;
  snr_db = 0.0f;
  valid = false;
}

// ===========================================================================
// NoiseAnalyzer
// ===========================================================================

NoiseAnalyzer::NoiseAnalyzer() = default;
NoiseAnalyzer::~NoiseAnalyzer() = default;

void NoiseAnalyzer::set_block_size(i32 size) {
  block_size_ = std::max(size, static_cast<i32>(4));
}

i32 NoiseAnalyzer::block_size() const { return block_size_; }

void NoiseAnalyzer::set_flatness_threshold(f32 t) {
  flatness_threshold_ = fx::clampf(t, 0.001f, 1.0f);
}

f32 NoiseAnalyzer::flatness_threshold() const { return flatness_threshold_; }

f32 NoiseAnalyzer::compute_block_variance(const f32* pixels, i32 width, i32 height,
                                          i32 bx, i32 by, i32 channel) const {
  algo::RunningMoments moments;

  i32 x0 = bx * block_size_;
  i32 y0 = by * block_size_;
  i32 x1 = std::min(x0 + block_size_, width);
  i32 y1 = std::min(y0 + block_size_, height);

  for (i32 y = y0; y < y1; ++y) {
    for (i32 x = x0; x < x1; ++x) {
      f32 val = pixels[(y * width + x) * 4 + channel];
      moments.push(val);
    }
  }

  return static_cast<f32>(moments.variance_population());
}

f32 NoiseAnalyzer::compute_block_gradient(const f32* pixels, i32 width, i32 height,
                                          i32 bx, i32 by) const {
  f32 max_grad = 0.0f;
  i32 x0 = bx * block_size_;
  i32 y0 = by * block_size_;
  i32 x1 = std::min(x0 + block_size_ - 1, width - 1);
  i32 y1 = std::min(y0 + block_size_ - 1, height - 1);

  for (i32 y = y0; y < y1; ++y) {
    for (i32 x = x0; x < x1; ++x) {
      f32 lum_c = fx::luminance(pixels[(y * width + x) * 4],
                                pixels[(y * width + x) * 4 + 1],
                                pixels[(y * width + x) * 4 + 2]);
      f32 lum_r = fx::luminance(pixels[(y * width + x + 1) * 4],
                                pixels[(y * width + x + 1) * 4 + 1],
                                pixels[(y * width + x + 1) * 4 + 2]);
      f32 lum_d = fx::luminance(pixels[((y + 1) * width + x) * 4],
                                pixels[((y + 1) * width + x) * 4 + 1],
                                pixels[((y + 1) * width + x) * 4 + 2]);

      f32 gx = std::abs(lum_r - lum_c);
      f32 gy = std::abs(lum_d - lum_c);
      f32 grad = std::sqrt(gx * gx + gy * gy);
      if (grad > max_grad) max_grad = grad;
    }
  }
  return max_grad;
}

NoiseProfile NoiseAnalyzer::compute_profile(const f32* pixels, i32 width, i32 height) const {
  NoiseProfile profile;
  profile.reset();

  if (!pixels || width < block_size_ || height < block_size_) {
    return profile;
  }

  i32 blocks_x = width / block_size_;
  i32 blocks_y = height / block_size_;

  std::array<std::vector<f32>, 3> channel_variances;
  std::vector<f32> luma_variances;

  std::vector<f32> curve_sum(256, 0.0f);
  std::vector<i32> curve_count(256, 0);

  for (i32 by = 0; by < blocks_y; ++by) {
    for (i32 bx = 0; bx < blocks_x; ++bx) {
      f32 grad = compute_block_gradient(pixels, width, height, bx, by);
      if (grad > flatness_threshold_) continue;

      for (i32 ch = 0; ch < 3; ++ch) {
        f32 var = compute_block_variance(pixels, width, height, bx, by, ch);
        channel_variances[ch].push_back(var);
      }

      algo::RunningMoments luminance_moments;
      i32 x0 = bx * block_size_;
      i32 y0 = by * block_size_;
      i32 x1_b = std::min(x0 + block_size_, width);
      i32 y1_b = std::min(y0 + block_size_, height);

      for (i32 y = y0; y < y1_b; ++y) {
        for (i32 x = x0; x < x1_b; ++x) {
          i32 idx = (y * width + x) * 4;
          f32 lum = rgb_to_y(pixels[idx], pixels[idx + 1], pixels[idx + 2]);
          luminance_moments.push(lum);
        }
      }

      if (luminance_moments.count() > 1) {
        f32 mean = static_cast<f32>(luminance_moments.mean());
        f32 var = static_cast<f32>(luminance_moments.variance_population());
        luma_variances.push_back(var);

        i32 bin = clamp_i(static_cast<i32>(mean * 255.0f), 0, 255);
        curve_sum[bin] += std::sqrt(var);
        curve_count[bin] += 1;
      }
    }
  }

  if (luma_variances.empty()) {
    return profile;
  }

  for (i32 ch = 0; ch < 3; ++ch) {
    auto& v = channel_variances[ch];
    if (v.empty()) continue;
    f32 median_var = static_cast<f32>(algo::median(std::span<const f32>(v.data(), v.size())));
    profile.sigma_per_channel[ch] = std::sqrt(median_var);
  }

  f32 median_luma_var = static_cast<f32>(
      algo::median(std::span<const f32>(luma_variances.data(), luma_variances.size())));
  profile.sigma_luminance = std::sqrt(median_luma_var);

  f32 chroma_sigma = 0.0f;
  for (i32 ch = 0; ch < 3; ++ch) {
    chroma_sigma += profile.sigma_per_channel[ch];
  }
  chroma_sigma /= 3.0f;
  profile.sigma_chrominance = std::max(chroma_sigma - profile.sigma_luminance * 0.5f, 0.001f);

  profile.noise_curve.resize(256, profile.sigma_luminance);
  for (i32 i = 0; i < 256; ++i) {
    if (curve_count[i] > 2) {
      profile.noise_curve[i] = curve_sum[i] / static_cast<f32>(curve_count[i]);
    }
  }

  // Smooth the noise curve with a box filter
  std::vector<f32> smoothed(256);
  for (i32 i = 0; i < 256; ++i) {
    f32 s = 0.0f;
    i32 c = 0;
    for (i32 j = std::max(0, i - 8); j <= std::min(255, i + 8); ++j) {
      s += profile.noise_curve[j];
      ++c;
    }
    smoothed[i] = s / static_cast<f32>(c);
  }
  profile.noise_curve = smoothed;

  if (profile.sigma_luminance > 1e-6f) {
    f32 signal_power = 0.5f;
    profile.snr_db = 20.0f * std::log10(signal_power / profile.sigma_luminance);
  }

  if (profile.sigma_luminance > 0.0f) {
    profile.estimated_iso = static_cast<i32>(profile.sigma_luminance * 12800.0f);
    profile.estimated_iso = clamp_i(profile.estimated_iso, 100, 25600);
  }

  profile.valid = true;
  return profile;
}

f32 NoiseAnalyzer::auto_threshold(const NoiseProfile& profile) const {
  if (!profile.valid) return 0.1f;
  return fx::clampf(profile.sigma_luminance * 1.2f, 0.01f, 0.5f);
}

// ===========================================================================
// NLMDenoiser
// ===========================================================================

NLMDenoiser::NLMDenoiser() {
  build_gaussian_kernel();
}

NLMDenoiser::~NLMDenoiser() = default;

void NLMDenoiser::set_patch_size(i32 size) {
  patch_size_ = clamp_i(size, 1, 7);
  build_gaussian_kernel();
}

i32 NLMDenoiser::patch_size() const { return patch_size_; }

void NLMDenoiser::set_search_window(i32 size) {
  search_window_ = clamp_i(size, 3, 21);
}

i32 NLMDenoiser::search_window() const { return search_window_; }

void NLMDenoiser::set_h_luminance(f32 h) {
  h_luminance_ = fx::clampf(h, 0.001f, 1.0f);
}

f32 NLMDenoiser::h_luminance() const { return h_luminance_; }

void NLMDenoiser::set_h_chrominance(f32 h) {
  h_chrominance_ = fx::clampf(h, 0.001f, 1.0f);
}

f32 NLMDenoiser::h_chrominance() const { return h_chrominance_; }

void NLMDenoiser::build_gaussian_kernel() {
  i32 size = 2 * patch_size_ + 1;
  gaussian_kernel_.resize(size * size);
  f32 sigma = static_cast<f32>(patch_size_) * 0.5f;
  f32 norm = 0.0f;

  for (i32 dy = -patch_size_; dy <= patch_size_; ++dy) {
    for (i32 dx = -patch_size_; dx <= patch_size_; ++dx) {
      f32 w = std::exp(-(sqr(static_cast<f32>(dx)) + sqr(static_cast<f32>(dy)))
                       / (2.0f * sigma * sigma));
      gaussian_kernel_[(dy + patch_size_) * size + (dx + patch_size_)] = w;
      norm += w;
    }
  }

  f32 inv_norm = 1.0f / norm;
  for (auto& w : gaussian_kernel_) {
    w *= inv_norm;
  }
}

f32 NLMDenoiser::patch_distance(const f32* pixels, i32 width, i32 height,
                                i32 x1, i32 y1, i32 x2, i32 y2) const {
  f32 dist = 0.0f;
  i32 ksize = 2 * patch_size_ + 1;

  for (i32 dy = -patch_size_; dy <= patch_size_; ++dy) {
    for (i32 dx = -patch_size_; dx <= patch_size_; ++dx) {
      i32 ax = clamp_i(x1 + dx, 0, width - 1);
      i32 ay = clamp_i(y1 + dy, 0, height - 1);
      i32 bx = clamp_i(x2 + dx, 0, width - 1);
      i32 by = clamp_i(y2 + dy, 0, height - 1);

      i32 idx_a = (ay * width + ax) * 4;
      i32 idx_b = (by * width + bx) * 4;

      f32 lum_a = rgb_to_y(pixels[idx_a], pixels[idx_a + 1], pixels[idx_a + 2]);
      f32 lum_b = rgb_to_y(pixels[idx_b], pixels[idx_b + 1], pixels[idx_b + 2]);

      f32 w = gaussian_kernel_[(dy + patch_size_) * ksize + (dx + patch_size_)];
      dist += w * sqr(lum_a - lum_b);
    }
  }
  return dist;
}

f32 NLMDenoiser::patch_distance_channel(const f32* pixels, i32 width, i32 height,
                                        i32 x1, i32 y1, i32 x2, i32 y2, i32 ch) const {
  f32 dist = 0.0f;
  i32 ksize = 2 * patch_size_ + 1;

  for (i32 dy = -patch_size_; dy <= patch_size_; ++dy) {
    for (i32 dx = -patch_size_; dx <= patch_size_; ++dx) {
      i32 ax = clamp_i(x1 + dx, 0, width - 1);
      i32 ay = clamp_i(y1 + dy, 0, height - 1);
      i32 bx = clamp_i(x2 + dx, 0, width - 1);
      i32 by = clamp_i(y2 + dy, 0, height - 1);

      f32 va = pixels[(ay * width + ax) * 4 + ch];
      f32 vb = pixels[(by * width + bx) * 4 + ch];

      f32 w = gaussian_kernel_[(dy + patch_size_) * ksize + (dx + patch_size_)];
      dist += w * sqr(va - vb);
    }
  }
  return dist;
}

void NLMDenoiser::process(f32* pixels, i32 width, i32 height) const {
  if (!pixels || width <= 0 || height <= 0) return;

  i32 total = width * height * 4;
  std::vector<f32> output(total);
  std::memcpy(output.data(), pixels, total * sizeof(f32));

  f32 h_lum_sq = h_luminance_ * h_luminance_;
  f32 h_chr_sq = h_chrominance_ * h_chrominance_;

  for (i32 y = 0; y < height; ++y) {
    for (i32 x = 0; x < width; ++x) {
      f32 weight_sum_lum = 0.0f;
      f32 weight_sum_chr = 0.0f;
      f32 acc_y = 0.0f;
      f32 acc_cb = 0.0f;
      f32 acc_cr = 0.0f;

      i32 idx_c = (y * width + x) * 4;
      f32 center_r = pixels[idx_c];
      f32 center_g = pixels[idx_c + 1];
      f32 center_b = pixels[idx_c + 2];

      f32 center_lum = rgb_to_y(center_r, center_g, center_b);
      f32 center_cb  = rgb_to_cb(center_r, center_g, center_b);
      f32 center_cr  = rgb_to_cr(center_r, center_g, center_b);

      i32 sy0 = std::max(0, y - search_window_);
      i32 sy1 = std::min(height - 1, y + search_window_);
      i32 sx0 = std::max(0, x - search_window_);
      i32 sx1 = std::min(width - 1, x + search_window_);

      for (i32 sy = sy0; sy <= sy1; ++sy) {
        for (i32 sx = sx0; sx <= sx1; ++sx) {
          f32 d_lum = patch_distance(pixels, width, height, x, y, sx, sy);
          f32 w_lum = std::exp(-d_lum / h_lum_sq);

          i32 idx_s = (sy * width + sx) * 4;
          f32 sr = pixels[idx_s];
          f32 sg = pixels[idx_s + 1];
          f32 sb = pixels[idx_s + 2];

          f32 s_cb = rgb_to_cb(sr, sg, sb);
          f32 s_cr = rgb_to_cr(sr, sg, sb);
          f32 s_lum = rgb_to_y(sr, sg, sb);

          f32 d_chr = sqr(s_cb - center_cb) + sqr(s_cr - center_cr);
          f32 w_chr = std::exp(-d_chr / h_chr_sq) * w_lum;

          acc_y  += w_lum * s_lum;
          acc_cb += w_chr * s_cb;
          acc_cr += w_chr * s_cr;

          weight_sum_lum += w_lum;
          weight_sum_chr += w_chr;
        }
      }

      if (weight_sum_lum > 1e-10f) acc_y /= weight_sum_lum;
      else acc_y = center_lum;

      if (weight_sum_chr > 1e-10f) {
        acc_cb /= weight_sum_chr;
        acc_cr /= weight_sum_chr;
      } else {
        acc_cb = center_cb;
        acc_cr = center_cr;
      }

      f32 out_r, out_g, out_b;
      ycbcr_to_rgb(acc_y, acc_cb, acc_cr, out_r, out_g, out_b);

      output[idx_c]     = fx::clampf(out_r, 0.0f, 1.0f);
      output[idx_c + 1] = fx::clampf(out_g, 0.0f, 1.0f);
      output[idx_c + 2] = fx::clampf(out_b, 0.0f, 1.0f);
    }
  }

  std::memcpy(pixels, output.data(), total * sizeof(f32));
}

// ===========================================================================
// WaveletDenoiser
// ===========================================================================

WaveletDenoiser::WaveletDenoiser() = default;
WaveletDenoiser::~WaveletDenoiser() = default;

void WaveletDenoiser::set_wavelet_type(WaveletType type) { wavelet_type_ = type; }
WaveletDenoiser::WaveletType WaveletDenoiser::wavelet_type() const { return wavelet_type_; }

void WaveletDenoiser::set_levels(i32 levels) { levels_ = clamp_i(levels, 1, 8); }
i32 WaveletDenoiser::levels() const { return levels_; }

void WaveletDenoiser::set_threshold_mode(ThresholdMode mode) { threshold_mode_ = mode; }
WaveletDenoiser::ThresholdMode WaveletDenoiser::threshold_mode() const { return threshold_mode_; }

void WaveletDenoiser::set_threshold_strength(f32 strength) {
  threshold_strength_ = fx::clampf(strength, 0.0f, 4.0f);
}
f32 WaveletDenoiser::threshold_strength() const { return threshold_strength_; }

void WaveletDenoiser::haar_forward(std::vector<f32>& data, i32 length) const {
  if (length < 2) return;
  std::vector<f32> temp(length);
  i32 half = length / 2;

  for (i32 i = 0; i < half; ++i) {
    temp[i]        = (data[2 * i] + data[2 * i + 1]) * kInvSqrt2;
    temp[half + i] = (data[2 * i] - data[2 * i + 1]) * kInvSqrt2;
  }

  for (i32 i = 0; i < length; ++i) {
    data[i] = temp[i];
  }
}

void WaveletDenoiser::haar_inverse(std::vector<f32>& data, i32 length) const {
  if (length < 2) return;
  std::vector<f32> temp(length);
  i32 half = length / 2;

  for (i32 i = 0; i < half; ++i) {
    temp[2 * i]     = (data[i] + data[half + i]) * kInvSqrt2;
    temp[2 * i + 1] = (data[i] - data[half + i]) * kInvSqrt2;
  }

  for (i32 i = 0; i < length; ++i) {
    data[i] = temp[i];
  }
}

void WaveletDenoiser::forward_transform(std::vector<f32>& data, i32 length, i32 lvls) const {
  i32 cur_len = length;
  for (i32 l = 0; l < lvls && cur_len >= 2; ++l) {
    // Extract sub-array
    std::vector<f32> sub(data.begin(), data.begin() + cur_len);
    haar_forward(sub, cur_len);
    for (i32 i = 0; i < cur_len; ++i) {
      data[i] = sub[i];
    }
    cur_len /= 2;
  }
}

void WaveletDenoiser::inverse_transform(std::vector<f32>& data, i32 length, i32 lvls) const {
  // Determine the smallest sub-band length
  i32 cur_len = length;
  for (i32 l = 0; l < lvls - 1 && cur_len >= 2; ++l) {
    cur_len /= 2;
  }

  for (i32 l = 0; l < lvls && cur_len <= length; ++l) {
    std::vector<f32> sub(data.begin(), data.begin() + cur_len);
    haar_inverse(sub, cur_len);
    for (i32 i = 0; i < cur_len; ++i) {
      data[i] = sub[i];
    }
    cur_len *= 2;
  }
}

f32 WaveletDenoiser::compute_median_absolute_deviation(const std::vector<f32>& coeffs,
                                                       i32 start, i32 length) const {
  if (length <= 0) return 0.0f;
  return static_cast<f32>(algo::gaussian_sigma_from_mad(
      std::span<const f32>(coeffs.data() + start, static_cast<size_t>(length))));
}

f32 WaveletDenoiser::bayes_shrink_threshold(const std::vector<f32>& coeffs,
                                            f32 sigma_noise, i32 start, i32 length) const {
  if (length <= 0 || sigma_noise < 1e-10f) return 0.0f;

  // Estimate signal variance: var_signal = max(var_total - sigma_noise^2, 0)
  f32 var_total = static_cast<f32>(algo::mean_square(
      std::span<const f32>(coeffs.data() + start, static_cast<size_t>(length))));
  f32 var_signal = std::max(var_total - sigma_noise * sigma_noise, 0.0f);

  if (var_signal < 1e-10f) {
    // All noise, threshold everything
    f32 max_val = 0.0f;
    for (i32 i = 0; i < length; ++i) {
      max_val = std::max(max_val, std::abs(coeffs[start + i]));
    }
    return max_val;
  }

  f32 sigma_signal = std::sqrt(var_signal);
  return (sigma_noise * sigma_noise) / sigma_signal;
}

void WaveletDenoiser::threshold(std::vector<f32>& coeffs, f32 sigma,
                                i32 detail_start, i32 length) const {
  f32 thresh = sigma * threshold_strength_;

  if (threshold_mode_ == ThresholdMode::BayesShrink) {
    thresh = bayes_shrink_threshold(coeffs, sigma, detail_start, length);
    thresh *= threshold_strength_;
  }

  for (i32 i = detail_start; i < detail_start + length; ++i) {
    f32 val = coeffs[i];
    if (threshold_mode_ == ThresholdMode::Hard ||
        (threshold_mode_ == ThresholdMode::BayesShrink && threshold_strength_ > 2.0f)) {
      // Hard thresholding
      if (std::abs(val) < thresh) {
        coeffs[i] = 0.0f;
      }
    } else {
      // Soft thresholding
      if (std::abs(val) < thresh) {
        coeffs[i] = 0.0f;
      } else {
        coeffs[i] = (val > 0.0f) ? (val - thresh) : (val + thresh);
      }
    }
  }
}

void WaveletDenoiser::process(f32* pixels, i32 width, i32 height) const {
  if (!pixels || width <= 0 || height <= 0) return;

  // Process each channel independently (R, G, B; skip alpha)
  for (i32 ch = 0; ch < 3; ++ch) {
    // Process rows
    for (i32 y = 0; y < height; ++y) {
      // Round down to power of 2 for wavelet
      i32 w_pow2 = 1;
      while (w_pow2 * 2 <= width) w_pow2 *= 2;

      std::vector<f32> row(w_pow2);
      for (i32 x = 0; x < w_pow2; ++x) {
        row[x] = pixels[(y * width + x) * 4 + ch];
      }

      forward_transform(row, w_pow2, levels_);

      // Estimate noise from finest detail coefficients
      i32 detail_len = w_pow2 / 2;
      f32 sigma = compute_median_absolute_deviation(row, detail_len, detail_len);

      // Threshold each detail level
      i32 cur_len = w_pow2;
      for (i32 l = 0; l < levels_ && cur_len >= 2; ++l) {
        i32 half = cur_len / 2;
        threshold(row, sigma, half, half);
        cur_len = half;
      }

      inverse_transform(row, w_pow2, levels_);

      for (i32 x = 0; x < w_pow2; ++x) {
        pixels[(y * width + x) * 4 + ch] = fx::clampf(row[x], 0.0f, 1.0f);
      }
    }

    // Process columns
    for (i32 x = 0; x < width; ++x) {
      i32 h_pow2 = 1;
      while (h_pow2 * 2 <= height) h_pow2 *= 2;

      std::vector<f32> col(h_pow2);
      for (i32 y = 0; y < h_pow2; ++y) {
        col[y] = pixels[(y * width + x) * 4 + ch];
      }

      forward_transform(col, h_pow2, levels_);

      i32 detail_len = h_pow2 / 2;
      f32 sigma = compute_median_absolute_deviation(col, detail_len, detail_len);

      i32 cur_len = h_pow2;
      for (i32 l = 0; l < levels_ && cur_len >= 2; ++l) {
        i32 half = cur_len / 2;
        threshold(col, sigma, half, half);
        cur_len = half;
      }

      inverse_transform(col, h_pow2, levels_);

      for (i32 y = 0; y < h_pow2; ++y) {
        pixels[(y * width + x) * 4 + ch] = fx::clampf(col[y], 0.0f, 1.0f);
      }
    }
  }
}

// ===========================================================================
// TemporalDenoiser
// ===========================================================================

TemporalDenoiser::TemporalDenoiser() = default;
TemporalDenoiser::~TemporalDenoiser() = default;

void TemporalDenoiser::set_motion_threshold(f32 t) {
  motion_threshold_ = fx::clampf(t, 0.001f, 1.0f);
}
f32 TemporalDenoiser::motion_threshold() const { return motion_threshold_; }

void TemporalDenoiser::set_max_frames(i32 n) {
  max_frames_ = clamp_i(n, 2, 16);
}
i32 TemporalDenoiser::max_frames() const { return max_frames_; }

void TemporalDenoiser::set_blend_strength(f32 s) {
  blend_strength_ = fx::clampf(s, 0.0f, 1.0f);
}
f32 TemporalDenoiser::blend_strength() const { return blend_strength_; }

void TemporalDenoiser::add_frame(const f32* pixels, i32 width, i32 height) {
  if (!pixels || width <= 0 || height <= 0) return;

  FrameData frame;
  frame.width = width;
  frame.height = height;
  i32 total = width * height * 4;
  frame.pixels.resize(total);
  std::memcpy(frame.pixels.data(), pixels, total * sizeof(f32));

  frame_buffer_.push_back(std::move(frame));

  while (static_cast<i32>(frame_buffer_.size()) > max_frames_) {
    frame_buffer_.pop_front();
  }
}

f32 TemporalDenoiser::compute_motion(const f32* a, const f32* b, i32 idx) const {
  f32 dr = a[idx]     - b[idx];
  f32 dg = a[idx + 1] - b[idx + 1];
  f32 db = a[idx + 2] - b[idx + 2];
  return std::sqrt(dr * dr + dg * dg + db * db);
}

void TemporalDenoiser::estimate_motion_field(const FrameData& ref, const FrameData& cur,
                                             std::vector<f32>& motion_mask) const {
  i32 width = cur.width;
  i32 height = cur.height;
  motion_mask.resize(width * height, 0.0f);

  if (ref.width != width || ref.height != height) {
    // Dimension mismatch: mark everything as motion
    std::fill(motion_mask.begin(), motion_mask.end(), 1.0f);
    return;
  }

  const f32* ref_px = ref.pixels.data();
  const f32* cur_px = cur.pixels.data();

  // Per-pixel motion detection with a small neighborhood for robustness
  for (i32 y = 0; y < height; ++y) {
    for (i32 x = 0; x < width; ++x) {
      f32 max_diff = 0.0f;

      // Check 3x3 neighborhood for motion
      for (i32 dy = -1; dy <= 1; ++dy) {
        for (i32 dx = -1; dx <= 1; ++dx) {
          i32 nx = clamp_i(x + dx, 0, width - 1);
          i32 ny = clamp_i(y + dy, 0, height - 1);
          i32 idx = (ny * width + nx) * 4;

          f32 diff = compute_motion(ref_px, cur_px, idx);
          if (diff > max_diff) max_diff = diff;
        }
      }

      // Smooth motion mask value [0..1]
      f32 motion = fx::clampf(max_diff / motion_threshold_, 0.0f, 1.0f);
      motion_mask[y * width + x] = motion;
    }
  }

  // Dilate motion mask to avoid artifacts at motion boundaries
  std::vector<f32> dilated(width * height);
  for (i32 y = 0; y < height; ++y) {
    for (i32 x = 0; x < width; ++x) {
      f32 max_m = motion_mask[y * width + x];
      for (i32 dy = -2; dy <= 2; ++dy) {
        for (i32 dx = -2; dx <= 2; ++dx) {
          i32 nx = clamp_i(x + dx, 0, width - 1);
          i32 ny = clamp_i(y + dy, 0, height - 1);
          f32 m = motion_mask[ny * width + nx];
          if (m > max_m) max_m = m;
        }
      }
      dilated[y * width + x] = max_m;
    }
  }
  motion_mask = dilated;
}

void TemporalDenoiser::process(f32* output, i32 width, i32 height) const {
  if (frame_buffer_.empty() || !output) return;

  const FrameData& current = frame_buffer_.back();
  if (current.width != width || current.height != height) return;

  i32 total = width * height * 4;
  std::memcpy(output, current.pixels.data(), total * sizeof(f32));

  if (frame_buffer_.size() < 2) return;

  // Accumulate from reference frames
  i32 num_refs = static_cast<i32>(frame_buffer_.size()) - 1;
  std::vector<f32> accum(total, 0.0f);
  std::vector<f32> weight_map(width * height, 0.0f);

  for (i32 f = 0; f < num_refs; ++f) {
    const FrameData& ref = frame_buffer_[f];
    std::vector<f32> motion_mask;
    estimate_motion_field(ref, current, motion_mask);

    // Temporal distance weight: more recent frames get higher weight
    f32 temporal_weight = static_cast<f32>(f + 1) / static_cast<f32>(num_refs);
    temporal_weight = temporal_weight * temporal_weight;  // quadratic falloff

    for (i32 y = 0; y < height; ++y) {
      for (i32 x = 0; x < width; ++x) {
        i32 px_idx = y * width + x;
        f32 motion = motion_mask[px_idx];

        // Only blend where there is no significant motion
        f32 w = (1.0f - motion) * temporal_weight * blend_strength_;

        i32 idx = px_idx * 4;
        accum[idx]     += ref.pixels[idx]     * w;
        accum[idx + 1] += ref.pixels[idx + 1] * w;
        accum[idx + 2] += ref.pixels[idx + 2] * w;
        weight_map[px_idx] += w;
      }
    }
  }

  // Blend accumulated result with current frame
  for (i32 y = 0; y < height; ++y) {
    for (i32 x = 0; x < width; ++x) {
      i32 px_idx = y * width + x;
      f32 w = weight_map[px_idx];
      i32 idx = px_idx * 4;

      if (w > 1e-6f) {
        f32 total_w = 1.0f + w;
        f32 inv_w = 1.0f / total_w;
        output[idx]     = fx::clampf((output[idx]     + accum[idx])     * inv_w, 0.0f, 1.0f);
        output[idx + 1] = fx::clampf((output[idx + 1] + accum[idx + 1]) * inv_w, 0.0f, 1.0f);
        output[idx + 2] = fx::clampf((output[idx + 2] + accum[idx + 2]) * inv_w, 0.0f, 1.0f);
      }
      // Alpha pass-through (already copied)
    }
  }
}

void TemporalDenoiser::flush() {
  frame_buffer_.clear();
}

// ===========================================================================
// DenoiseNode
// ===========================================================================

DenoiseNode::DenoiseNode()
    : analyzer_(std::make_shared<NoiseAnalyzer>()),
      nlm_(std::make_shared<NLMDenoiser>()),
      wavelet_(std::make_shared<WaveletDenoiser>()),
      temporal_(std::make_shared<TemporalDenoiser>()) {
  add_input({"spatial_mode", "Spatial Mode", ValueType::Int,
             NodeValue(ValueType::Int, static_cast<i32>(spatial_mode_)), false, true, false});
  add_input({"temporal_enabled", "Temporal Enabled", ValueType::Bool,
             NodeValue(ValueType::Bool, temporal_enabled_), false, true, false});
  add_input({"luma_strength", "Luma Strength", ValueType::Float,
             NodeValue(ValueType::Float, luma_strength_), false, true, false});
  add_input({"chroma_strength", "Chroma Strength", ValueType::Float,
             NodeValue(ValueType::Float, chroma_strength_), false, true, false});
  add_input({"mix", "Mix", ValueType::Float,
             NodeValue(ValueType::Float, mix_), false, true, false});
  add_input({"auto_analyze", "Auto Analyze", ValueType::Bool,
             NodeValue(ValueType::Bool, auto_analyze_), false, true, false});
}

DenoiseNode::~DenoiseNode() = default;

std::string DenoiseNode::id() const {
  return "hola.effect.denoise";
}

std::string DenoiseNode::name() const {
  return "Denoise";
}

std::string DenoiseNode::category() const {
  return "Effect/Noise Reduction";
}

NodePtr DenoiseNode::copy() const {
  auto node = std::make_shared<DenoiseNode>();
  node->set_spatial_mode(spatial_mode_);
  node->set_temporal_enabled(temporal_enabled_);
  node->set_luma_strength(luma_strength_);
  node->set_chroma_strength(chroma_strength_);
  node->set_mix(mix_);
  node->set_auto_analyze(auto_analyze_);

  node->nlm_->set_patch_size(nlm_->patch_size());
  node->nlm_->set_search_window(nlm_->search_window());
  node->nlm_->set_h_luminance(nlm_->h_luminance());
  node->nlm_->set_h_chrominance(nlm_->h_chrominance());

  node->wavelet_->set_wavelet_type(wavelet_->wavelet_type());
  node->wavelet_->set_levels(wavelet_->levels());
  node->wavelet_->set_threshold_mode(wavelet_->threshold_mode());
  node->wavelet_->set_threshold_strength(wavelet_->threshold_strength());

  node->temporal_->set_motion_threshold(temporal_->motion_threshold());
  node->temporal_->set_max_frames(temporal_->max_frames());
  node->temporal_->set_blend_strength(temporal_->blend_strength());

  return node;
}

void DenoiseNode::set_spatial_mode(SpatialMode mode) {
  spatial_mode_ = mode;
  set_value("spatial_mode", NodeValue(ValueType::Int, static_cast<i32>(mode)));
}
DenoiseNode::SpatialMode DenoiseNode::spatial_mode() const { return spatial_mode_; }

void DenoiseNode::set_temporal_enabled(bool enabled) {
  temporal_enabled_ = enabled;
  set_value("temporal_enabled", NodeValue(ValueType::Bool, enabled));
}
bool DenoiseNode::temporal_enabled() const { return temporal_enabled_; }

void DenoiseNode::set_luma_strength(f32 strength) {
  luma_strength_ = fx::clampf(strength, 0.0f, 1.0f);
  set_value("luma_strength", NodeValue(ValueType::Float, luma_strength_));
}
f32 DenoiseNode::luma_strength() const { return luma_strength_; }

void DenoiseNode::set_chroma_strength(f32 strength) {
  chroma_strength_ = fx::clampf(strength, 0.0f, 1.0f);
  set_value("chroma_strength", NodeValue(ValueType::Float, chroma_strength_));
}
f32 DenoiseNode::chroma_strength() const { return chroma_strength_; }

void DenoiseNode::set_mix(f32 m) {
  mix_ = fx::clampf(m, 0.0f, 1.0f);
  set_value("mix", NodeValue(ValueType::Float, mix_));
}
f32 DenoiseNode::mix() const { return mix_; }

void DenoiseNode::set_auto_analyze(bool enabled) {
  auto_analyze_ = enabled;
  set_value("auto_analyze", NodeValue(ValueType::Bool, enabled));
}
bool DenoiseNode::auto_analyze() const { return auto_analyze_; }

void DenoiseNode::apply_bilateral(f32* pixels, i32 width, i32 height,
                                  f32 luma_strength, f32 chroma_strength) const {
  // Simple bilateral filter as an alternative spatial mode
  // Uses spatial Gaussian + range Gaussian weighting
  i32 radius = 5;
  f32 sigma_s = 3.0f;
  f32 sigma_r_lum = luma_strength * 0.3f + 0.01f;
  f32 sigma_r_chr = chroma_strength * 0.3f + 0.01f;

  i32 total = width * height * 4;
  std::vector<f32> output(total);
  std::memcpy(output.data(), pixels, total * sizeof(f32));

  for (i32 y = 0; y < height; ++y) {
    for (i32 x = 0; x < width; ++x) {
      i32 idx_c = (y * width + x) * 4;
      f32 cr = pixels[idx_c];
      f32 cg = pixels[idx_c + 1];
      f32 cb = pixels[idx_c + 2];

      f32 c_lum = rgb_to_y(cr, cg, cb);
      f32 c_cb  = rgb_to_cb(cr, cg, cb);
      f32 c_cr  = rgb_to_cr(cr, cg, cb);

      f32 sum_y = 0.0f, sum_cb_v = 0.0f, sum_cr_v = 0.0f;
      f32 wsum_y = 0.0f, wsum_c = 0.0f;

      for (i32 dy = -radius; dy <= radius; ++dy) {
        for (i32 dx = -radius; dx <= radius; ++dx) {
          i32 nx = clamp_i(x + dx, 0, width - 1);
          i32 ny = clamp_i(y + dy, 0, height - 1);
          i32 idx_n = (ny * width + nx) * 4;

          f32 nr = pixels[idx_n];
          f32 ng = pixels[idx_n + 1];
          f32 nb = pixels[idx_n + 2];

          f32 n_lum = rgb_to_y(nr, ng, nb);
          f32 n_cb  = rgb_to_cb(nr, ng, nb);
          f32 n_cr  = rgb_to_cr(nr, ng, nb);

          // Spatial weight
          f32 dist_sq = sqr(static_cast<f32>(dx)) + sqr(static_cast<f32>(dy));
          f32 ws = std::exp(-dist_sq / (2.0f * sigma_s * sigma_s));

          // Range weight for luminance
          f32 wr_y = std::exp(-sqr(n_lum - c_lum) / (2.0f * sigma_r_lum * sigma_r_lum));
          f32 w_y = ws * wr_y;

          // Range weight for chrominance
          f32 chr_dist = sqr(n_cb - c_cb) + sqr(n_cr - c_cr);
          f32 wr_c = std::exp(-chr_dist / (2.0f * sigma_r_chr * sigma_r_chr));
          f32 w_c = ws * wr_c;

          sum_y    += w_y * n_lum;
          sum_cb_v += w_c * n_cb;
          sum_cr_v += w_c * n_cr;
          wsum_y   += w_y;
          wsum_c   += w_c;
        }
      }

      f32 out_lum = (wsum_y > 1e-10f) ? (sum_y / wsum_y) : c_lum;
      f32 out_cb  = (wsum_c > 1e-10f) ? (sum_cb_v / wsum_c) : c_cb;
      f32 out_cr  = (wsum_c > 1e-10f) ? (sum_cr_v / wsum_c) : c_cr;

      f32 out_r, out_g, out_b;
      ycbcr_to_rgb(out_lum, out_cb, out_cr, out_r, out_g, out_b);

      output[idx_c]     = fx::clampf(out_r, 0.0f, 1.0f);
      output[idx_c + 1] = fx::clampf(out_g, 0.0f, 1.0f);
      output[idx_c + 2] = fx::clampf(out_b, 0.0f, 1.0f);
    }
  }

  std::memcpy(pixels, output.data(), total * sizeof(f32));
}

void DenoiseNode::apply_spatial(f32* pixels, i32 width, i32 height,
                                SpatialMode spatial_mode,
                                f32 luma_strength,
                                f32 chroma_strength) const {
  switch (spatial_mode) {
    case SpatialMode::NLM: {
      nlm_->set_h_luminance(luma_strength * 0.3f);
      nlm_->set_h_chrominance(chroma_strength * 0.3f);
      nlm_->process(pixels, width, height);
      break;
    }
    case SpatialMode::Wavelet: {
      wavelet_->set_threshold_strength(luma_strength * 2.0f);
      wavelet_->process(pixels, width, height);
      break;
    }
    case SpatialMode::Bilateral: {
      apply_bilateral(pixels, width, height, luma_strength, chroma_strength);
      break;
    }
  }
}

void DenoiseNode::value(const NodeValueTable& input_values,
                        const NodeGlobals& globals,
                        NodeValueTable& output) const {
  (void)input_values;
  (void)globals;

  SpatialMode spatial_mode = static_cast<SpatialMode>(
      std::clamp(read_i32(this, "spatial_mode", static_cast<i32>(spatial_mode_)), 0, 2));
  bool temporal_enabled = read_bool(this, "temporal_enabled", temporal_enabled_);
  f32 luma_strength = fx::clampf(read_f32(this, "luma_strength", luma_strength_), 0.0f, 1.0f);
  f32 chroma_strength = fx::clampf(read_f32(this, "chroma_strength", chroma_strength_), 0.0f, 1.0f);
  f32 mix = fx::clampf(read_f32(this, "mix", mix_), 0.0f, 1.0f);
  bool auto_analyze = read_bool(this, "auto_analyze", auto_analyze_);

  auto analyzer = analyzer_;
  auto temporal = temporal_;
  auto self = this;

  GenerateJobData job_data;
  job_data.process_fn =
      [self, analyzer, temporal, spatial_mode, temporal_enabled, luma_strength, chroma_strength, mix, auto_analyze](
          f32* data, i32 width, i32 height) {
        if (!data || width <= 0 || height <= 0) {
          return;
        }

        i64 total = static_cast<i64>(width) * height * 4;
        std::vector<f32> original;
        if (mix < 1.0f) {
          original.assign(data, data + total);
        }

        if (auto_analyze) {
          NoiseProfile profile = analyzer->compute_profile(data, width, height);
          if (profile.valid) {
            self->profile_updated.emit(profile);
          }
        }

        if (luma_strength > 0.001f || chroma_strength > 0.001f) {
          self->apply_spatial(data, width, height, spatial_mode, luma_strength, chroma_strength);
        }

        if (temporal_enabled) {
          temporal->add_frame(data, width, height);
          std::vector<f32> temporal_out(static_cast<size_t>(total));
          temporal->process(temporal_out.data(), width, height);
          std::memcpy(data, temporal_out.data(), static_cast<size_t>(total) * sizeof(f32));
        }

        if (mix < 1.0f && !original.empty()) {
          for (i64 i = 0; i < total; ++i) {
            data[i] = fx::lerpf(original[static_cast<size_t>(i)], data[i], mix);
          }
        }
      };

  RenderJob job;
  job.type = JobType::Generate;
  job.data = std::any(job_data);
  output.push("_job", NodeValue(ValueType::None, job));
}

}  // namespace hola
