// SPDX-License-Identifier: Apache-2.0
// hola/effects/denoise.h - Professional Noise Reduction Engine
// Comparable to DaVinci Resolve temporal/spatial NR and Neat Video:
// - Non-Local Means (NLM) spatial denoising
// - Temporal denoising (multi-frame accumulation)
// - Wavelet domain denoising
// - Chroma/Luma separated denoising
// - Noise analysis / automatic parameter estimation

#ifndef HOLA_EFFECTS_DENOISE_H
#define HOLA_EFFECTS_DENOISE_H

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: ai/
//   Target direction: Direction 11 - AI
// Dependencies on this file should gradually shift to the new location.

#include "hola/core/types.h"
#include "hola/core/signal.h"
#include "../node/node.h"
#include "hola/effects/effects_common.h"

#include <vector>
#include <memory>
#include <array>
#include <deque>

namespace hola {

// ---------------------------------------------------------------------------
// NoiseProfile
// ---------------------------------------------------------------------------
struct NoiseProfile {
  std::array<f32, 3> sigma_per_channel{0.0f, 0.0f, 0.0f};
  f32 sigma_luminance{0.0f};
  f32 sigma_chrominance{0.0f};
  std::vector<f32> noise_curve;
  i32 estimated_iso{0};
  f32 snr_db{0.0f};
  bool valid{false};

  void reset();
};

// ---------------------------------------------------------------------------
// NoiseAnalyzer
// ---------------------------------------------------------------------------
class NoiseAnalyzer {
public:
  NoiseAnalyzer();
  ~NoiseAnalyzer();

  NoiseProfile compute_profile(const f32* pixels, i32 width, i32 height) const;
  f32 auto_threshold(const NoiseProfile& profile) const;

  void set_block_size(i32 size);
  i32  block_size() const;
  void set_flatness_threshold(f32 t);
  f32  flatness_threshold() const;

private:
  f32 compute_block_variance(const f32* pixels, i32 width, i32 height,
                             i32 bx, i32 by, i32 channel) const;
  f32 compute_block_gradient(const f32* pixels, i32 width, i32 height,
                             i32 bx, i32 by) const;

  i32 block_size_{16};
  f32 flatness_threshold_{0.02f};
};

// ---------------------------------------------------------------------------
// NLMDenoiser - Non-Local Means
// ---------------------------------------------------------------------------
class NLMDenoiser {
public:
  NLMDenoiser();
  ~NLMDenoiser();

  void set_patch_size(i32 size);
  i32  patch_size() const;
  void set_search_window(i32 size);
  i32  search_window() const;
  void set_h_luminance(f32 h);
  f32  h_luminance() const;
  void set_h_chrominance(f32 h);
  f32  h_chrominance() const;

  void process(f32* pixels, i32 width, i32 height) const;

private:
  f32 patch_distance(const f32* pixels, i32 width, i32 height,
                     i32 x1, i32 y1, i32 x2, i32 y2) const;
  f32 patch_distance_channel(const f32* pixels, i32 width, i32 height,
                             i32 x1, i32 y1, i32 x2, i32 y2, i32 ch) const;
  void build_gaussian_kernel();

  i32 patch_size_{3};
  i32 search_window_{10};
  f32 h_luminance_{0.10f};
  f32 h_chrominance_{0.10f};
  std::vector<f32> gaussian_kernel_;
};

// ---------------------------------------------------------------------------
// WaveletDenoiser
// ---------------------------------------------------------------------------
class WaveletDenoiser {
public:
  enum class WaveletType : i32 {
    Haar = 0,
    Daubechies4,
    Biorthogonal
  };

  enum class ThresholdMode : i32 {
    Soft = 0,
    Hard,
    BayesShrink
  };

  WaveletDenoiser();
  ~WaveletDenoiser();

  void set_wavelet_type(WaveletType type);
  WaveletType wavelet_type() const;
  void set_levels(i32 levels);
  i32  levels() const;
  void set_threshold_mode(ThresholdMode mode);
  ThresholdMode threshold_mode() const;
  void set_threshold_strength(f32 strength);
  f32  threshold_strength() const;

  void process(f32* pixels, i32 width, i32 height) const;
  void forward_transform(std::vector<f32>& data, i32 length, i32 levels) const;
  void inverse_transform(std::vector<f32>& data, i32 length, i32 levels) const;
  void threshold(std::vector<f32>& coeffs, f32 sigma, i32 detail_start, i32 length) const;

private:
  void haar_forward(std::vector<f32>& data, i32 length) const;
  void haar_inverse(std::vector<f32>& data, i32 length) const;
  f32 compute_median_absolute_deviation(const std::vector<f32>& coeffs,
                                        i32 start, i32 length) const;
  f32 bayes_shrink_threshold(const std::vector<f32>& coeffs,
                             f32 sigma_noise, i32 start, i32 length) const;

  WaveletType   wavelet_type_{WaveletType::Haar};
  i32           levels_{4};
  ThresholdMode threshold_mode_{ThresholdMode::BayesShrink};
  f32           threshold_strength_{1.0f};
};

// ---------------------------------------------------------------------------
// TemporalDenoiser
// ---------------------------------------------------------------------------
class TemporalDenoiser {
public:
  TemporalDenoiser();
  ~TemporalDenoiser();

  void set_motion_threshold(f32 t);
  f32  motion_threshold() const;
  void set_max_frames(i32 n);
  i32  max_frames() const;
  void set_blend_strength(f32 s);
  f32  blend_strength() const;

  void add_frame(const f32* pixels, i32 width, i32 height);
  void process(f32* output, i32 width, i32 height) const;
  void flush();

private:
  struct FrameData {
    std::vector<f32> pixels;
    i32 width{0};
    i32 height{0};
  };

  f32 compute_motion(const f32* a, const f32* b, i32 idx) const;
  void estimate_motion_field(const FrameData& ref, const FrameData& cur,
                             std::vector<f32>& motion_mask) const;

  f32 motion_threshold_{0.05f};
  i32 max_frames_{5};
  f32 blend_strength_{0.6f};
  std::deque<FrameData> frame_buffer_;
};

// ---------------------------------------------------------------------------
// DenoiseNode
// ---------------------------------------------------------------------------
class DenoiseNode : public Node {
public:
  enum class SpatialMode : i32 {
    NLM = 0,
    Wavelet,
    Bilateral
  };

  DenoiseNode();
  ~DenoiseNode() override;

  std::string id()       const override;
  std::string name()     const override;
  std::string category() const override;
  NodePtr copy() const override;
  void value(const NodeValueTable& input_values,
             const NodeGlobals& globals,
             NodeValueTable& output) const override;

  void set_spatial_mode(SpatialMode mode);
  SpatialMode spatial_mode() const;
  void set_temporal_enabled(bool enabled);
  bool temporal_enabled() const;
  void set_luma_strength(f32 strength);
  f32  luma_strength() const;
  void set_chroma_strength(f32 strength);
  f32  chroma_strength() const;
  void set_mix(f32 mix);
  f32  mix() const;
  void set_auto_analyze(bool enabled);
  bool auto_analyze() const;

  Signal<const NoiseProfile&> profile_updated;

private:
  void apply_spatial(f32* pixels, i32 width, i32 height,
                     SpatialMode spatial_mode,
                     f32 luma_strength,
                     f32 chroma_strength) const;
  void apply_bilateral(f32* pixels, i32 width, i32 height,
                       f32 luma_strength,
                       f32 chroma_strength) const;

  SpatialMode spatial_mode_{SpatialMode::NLM};
  bool        temporal_enabled_{false};
  f32         luma_strength_{0.5f};
  f32         chroma_strength_{0.5f};
  f32         mix_{1.0f};
  bool        auto_analyze_{true};

  std::shared_ptr<NoiseAnalyzer>    analyzer_;
  std::shared_ptr<NLMDenoiser>      nlm_;
  std::shared_ptr<WaveletDenoiser>  wavelet_;
  std::shared_ptr<TemporalDenoiser> temporal_;
};

}  // namespace hola

#endif  // HOLA_EFFECTS_DENOISE_H
