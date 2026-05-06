// Copyright (c) 2025 HoLa Video Editor. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//
// hola/color/hdr_pipeline.h - HDR/ACES 管线
// 对标 DaVinci Resolve HDR / Baselight HDR：
// - ACES 色彩管理管线 (ACEScg 工作空间)
// - HDR 色调映射 (PQ/HLG/Reinhard/ACES Filmic)
// - 色域映射 (gamut mapping/clipping)
// - HDR 元数据 (MaxCLL/MaxFALL/MDCV)
// - 区域色调映射 (zone-based HDR grading)
// - HDR 直方图与波形 (nits 刻度)

#pragma once

#include "hola/core/types.h"
#include "hola/core/signal.h"
#include "hola/node/node.h"
#include "hola/effects/effects_common.h"

#include <array>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <functional>

namespace hola {

// ============================================================================
// Forward declarations
// ============================================================================
class ColorManager;

// ============================================================================
// Constants
// ============================================================================
namespace hdr {

// ST 2084 (PQ) constants
constexpr f64 PQ_M1  = 0.1593017578125;        // 2610 / 16384
constexpr f64 PQ_M2  = 78.84375;               // 2523 / 32 * 128
constexpr f64 PQ_C1  = 0.8359375;              // 3424 / 4096
constexpr f64 PQ_C2  = 18.8515625;             // 2413 / 128
constexpr f64 PQ_C3  = 18.6875;                // 2392 / 128
constexpr f64 PQ_MAX_NITS = 10000.0;

// HLG constants
constexpr f64 HLG_A  = 0.17883277;
constexpr f64 HLG_B  = 0.28466892;             // 1 - 4 * HLG_A
constexpr f64 HLG_C  = 0.55991073;             // 0.5 - HLG_A * ln(4 * HLG_A)
constexpr f64 HLG_SYSTEM_GAMMA = 1.2;

// ARRI LogC (EI 800) constants
constexpr f64 LOGC_CUT    = 0.010591;
constexpr f64 LOGC_A      = 5.555556;
constexpr f64 LOGC_B      = 0.052272;
constexpr f64 LOGC_C      = 0.247190;
constexpr f64 LOGC_D      = 0.385537;
constexpr f64 LOGC_E      = 5.367655;
constexpr f64 LOGC_F      = 0.092809;

// Sony S-Log3 constants
constexpr f64 SLOG3_A     = 0.432699;
constexpr f64 SLOG3_B     = 0.01125;
constexpr f64 SLOG3_C     = 0.0105;
constexpr f64 SLOG3_D     = 0.616596;
constexpr f64 SLOG3_E     = 0.03;
constexpr f64 SLOG3_F     = 155.0 / 1023.0;

// Panasonic V-Log constants
constexpr f64 VLOG_CUT_POINT = 0.01;
constexpr f64 VLOG_B      = 0.00873;
constexpr f64 VLOG_C      = 0.241514;
constexpr f64 VLOG_D      = 0.598206;

// Zone boundaries (normalized luminance 0..1)
constexpr f32 ZONE_BLACK_UPPER     = 0.02f;
constexpr f32 ZONE_DARK_UPPER      = 0.08f;
constexpr f32 ZONE_SHADOW_UPPER    = 0.25f;
constexpr f32 ZONE_LIGHT_UPPER     = 0.55f;
constexpr f32 ZONE_HIGHLIGHT_UPPER = 0.85f;
// Specular: 0.85 .. 1.0+

} // namespace hdr

// ============================================================================
// 3x3 Matrix helper
// ============================================================================
struct Mat3 {
    f64 m[3][3] = {};

    constexpr Mat3() = default;
    constexpr Mat3(f64 m00, f64 m01, f64 m02,
                   f64 m10, f64 m11, f64 m12,
                   f64 m20, f64 m21, f64 m22)
        : m{{m00, m01, m02}, {m10, m11, m12}, {m20, m21, m22}} {}

    // Matrix * vector
    void transform(f64 r, f64 g, f64 b, f64& out_r, f64& out_g, f64& out_b) const;

    // Matrix * matrix
    Mat3 operator*(const Mat3& rhs) const;

    // Inverse (Cramer's rule)
    Mat3 inverse() const;

    // Transpose
    Mat3 transpose() const;

    // Identity
    static Mat3 identity();
};

// ============================================================================
// HDRMetadata
// ============================================================================
struct HDRMetadata {
    // Content light level
    f32 max_cll  = 1000.0f;    // Maximum Content Light Level (nits)
    f32 max_fall = 400.0f;     // Maximum Frame-Average Light Level (nits)

    // Mastering display color volume (MDCV)
    struct DisplayPrimaries {
        f32 rx = 0.708f, ry = 0.292f;   // Red
        f32 gx = 0.170f, gy = 0.797f;   // Green
        f32 bx = 0.131f, by = 0.046f;   // Blue
        f32 wx = 0.3127f, wy = 0.3290f; // White point (D65)
    } primaries;

    f32 min_luminance = 0.0001f;  // cd/m^2
    f32 max_luminance = 1000.0f;  // cd/m^2

    // HDR format
    enum class Format : u32 {
        HDR10,
        HDR10Plus,
        DolbyVision,
        HLG,
        Custom
    };
    Format format = Format::HDR10;

    // Serialize to/from metadata blob
    std::vector<u8> serialize() const;
    bool deserialize(const u8* data, u32 size);

    // Presets
    static HDRMetadata preset_hdr10_1000();
    static HDRMetadata preset_hdr10_4000();
    static HDRMetadata preset_hlg();
    static HDRMetadata preset_dolby_cinema();

    // Validate metadata ranges
    bool validate() const;
};

// ============================================================================
// TransferFunctions - EOTF / OETF 静态方法
// ============================================================================
class TransferFunctions {
public:
    // PQ (ST 2084) - 10000 nits peak
    static f64 pq_eotf(f64 N);                // signal -> linear (0..10000 nits)
    static f64 pq_oetf(f64 L);                // linear (nits) -> signal
    static void pq_eotf_rgb(f64& r, f64& g, f64& b);
    static void pq_oetf_rgb(f64& r, f64& g, f64& b);

    // HLG (BT.2100)
    static f64 hlg_oetf(f64 E);               // scene linear -> HLG signal
    static f64 hlg_eotf(f64 Ep);              // HLG signal -> display linear
    static void hlg_oetf_rgb(f64& r, f64& g, f64& b);
    static void hlg_eotf_rgb(f64& r, f64& g, f64& b);

    // sRGB
    static f64 srgb_eotf(f64 V);              // sRGB -> linear
    static f64 srgb_oetf(f64 L);              // linear -> sRGB
    static void srgb_eotf_rgb(f64& r, f64& g, f64& b);
    static void srgb_oetf_rgb(f64& r, f64& g, f64& b);

    // ARRI LogC (EI 800)
    static f64 logc_encode(f64 linear);
    static f64 logc_decode(f64 code_value);
    static void logc_encode_rgb(f64& r, f64& g, f64& b);
    static void logc_decode_rgb(f64& r, f64& g, f64& b);

    // Sony S-Log3
    static f64 slog3_encode(f64 linear);
    static f64 slog3_decode(f64 code_value);
    static void slog3_encode_rgb(f64& r, f64& g, f64& b);
    static void slog3_decode_rgb(f64& r, f64& g, f64& b);

    // Panasonic V-Log
    static f64 vlog_encode(f64 linear);
    static f64 vlog_decode(f64 code_value);
    static void vlog_encode_rgb(f64& r, f64& g, f64& b);
    static void vlog_decode_rgb(f64& r, f64& g, f64& b);

    // Generic dispatch by TransferFunction enum
    static f64 encode(TransferFunction tf, f64 linear);
    static f64 decode(TransferFunction tf, f64 encoded);
    static void encode_rgb(TransferFunction tf, f64& r, f64& g, f64& b);
    static void decode_rgb(TransferFunction tf, f64& r, f64& g, f64& b);
};

// ============================================================================
// ColorSpaceMatrix - 3x3 色彩空间转换矩阵
// ============================================================================
class ColorSpaceMatrix {
public:
    // Primary RGB <-> XYZ matrices
    static Mat3 rgb_to_xyz(ColorSpace cs);
    static Mat3 xyz_to_rgb(ColorSpace cs);

    // Direct RGB-to-RGB conversion (via XYZ intermediate)
    static Mat3 conversion_matrix(ColorSpace src, ColorSpace dst);

    // Specific well-known matrices
    static Mat3 rec709_to_rec2020();
    static Mat3 rec2020_to_rec709();
    static Mat3 rec709_to_acescg();
    static Mat3 acescg_to_rec709();
    static Mat3 rec709_to_dci_p3();
    static Mat3 dci_p3_to_rec709();
    static Mat3 aces_ap0_to_ap1();
    static Mat3 aces_ap1_to_ap0();

    // Chromatic adaptation (Bradford)
    static Mat3 bradford_adaptation(f64 src_wx, f64 src_wy,
                                    f64 dst_wx, f64 dst_wy);

    // NPM (Normalized Primary Matrix) from chromaticity coordinates
    static Mat3 npm_from_primaries(f64 rx, f64 ry,
                                   f64 gx, f64 gy,
                                   f64 bx, f64 by,
                                   f64 wx, f64 wy);

private:
    // Chromaticity coordinates for known color spaces
    struct Primaries {
        f64 rx, ry, gx, gy, bx, by, wx, wy;
    };
    static Primaries get_primaries(ColorSpace cs);
};

// ============================================================================
// ToneMapper - HDR 色调映射
// ============================================================================
class ToneMapper {
public:
    enum class Mode : u32 {
        None = 0,
        Reinhard,
        ReinhardExtended,
        ACESFilmic,
        AgX,
        Hable,
        ACES_RRT
    };

    enum class LuminanceMode : u32 {
        PerChannel,     // Apply tone map per R,G,B independently
        Luminance,      // Compute luminance, tone map, scale RGB
        MaxChannel      // Tone map max(R,G,B), scale others
    };

    struct Settings {
        Mode           mode           = Mode::ACESFilmic;
        LuminanceMode  lum_mode       = LuminanceMode::Luminance;
        f32            peak_nits      = 1000.0f;
        f32            paper_white    = 203.0f;    // SDR reference white in nits
        f32            shoulder       = 0.97f;
        f32            crosstalk      = 0.04f;
        f32            saturation     = 1.0f;
        bool           clamp_output   = true;
    };

    ToneMapper();
    explicit ToneMapper(const Settings& settings);

    void set_settings(const Settings& s);
    const Settings& get_settings() const;

    // Process single pixel (linear, scene-referred, in nits)
    void process(f64& r, f64& g, f64& b, f64 a = 1.0) const;

    // Process buffer (interleaved RGBA f32)
    void process_buffer(f32* rgba, u32 pixel_count) const;

    // Individual tone map operators (static, operate on 0..1 normalized)
    static f64 reinhard(f64 x);
    static f64 reinhard_extended(f64 x, f64 white_point);
    static f64 aces_filmic(f64 x);
    static f64 agx_base(f64 x);
    static f64 hable(f64 x);
    static f64 aces_rrt(f64 x);

    Signal<const Settings&> on_settings_changed;

private:
    Settings m_settings;
    f64 apply_operator(f64 x) const;
};

// ============================================================================
// GamutMapper - 色域映射 / 压缩
// ============================================================================
class GamutMapper {
public:
    enum class Mode : u32 {
        Clip = 0,       // Hard clip to destination gamut
        Compress,       // Smooth compression
        SoftClip        // Soft clip with knee
    };

    struct Settings {
        Mode       mode          = Mode::Compress;
        ColorSpace src_gamut     = ColorSpace::ACEScg;
        ColorSpace dst_gamut     = ColorSpace::Rec2020;
        f32        threshold     = 0.75f;   // Compression starts at this % of gamut boundary
        f32        limit         = 1.2f;    // Max excursion before full compression
        bool       preserve_hue  = true;
        f32        softclip_knee = 0.8f;
    };

    GamutMapper();
    explicit GamutMapper(const Settings& settings);

    void set_settings(const Settings& s);
    const Settings& get_settings() const;

    // Map single pixel (linear RGB in source gamut -> linear RGB in dest gamut)
    void map(f64& r, f64& g, f64& b) const;

    // Process buffer
    void map_buffer(f32* rgb, u32 pixel_count, u32 stride = 4) const;

    // Check if pixel is within destination gamut
    bool is_in_gamut(f64 r, f64 g, f64 b) const;

    Signal<const Settings&> on_settings_changed;

private:
    Settings m_settings;
    Mat3     m_src_to_dst;
    Mat3     m_dst_to_src;

    void rebuild_matrices();
    f64  compress_channel(f64 value) const;
    void hue_preserving_clip(f64& r, f64& g, f64& b) const;
};

// ============================================================================
// ZoneToneMap - 区域色调映射 (DaVinci HDR Wheels 风格)
// ============================================================================
class ZoneToneMap {
public:
    enum class Zone : u32 {
        Black = 0,
        Dark,
        Shadow,
        Light,
        Highlight,
        Specular,
        Count
    };

    struct ZoneParams {
        f32 exposure    = 0.0f;    // stops (-6..+6)
        f32 saturation  = 1.0f;    // multiplier (0..3)
        f32 hue_shift   = 0.0f;    // degrees (-180..180)
        f32 contrast    = 1.0f;    // multiplier (0..3)
        f32 pivot       = 0.5f;    // contrast pivot (0..1)
        f32 tint        = 0.0f;    // green-magenta (-1..1)
        f32 temperature = 0.0f;    // warm-cool (-1..1)
    };

    struct Settings {
        std::array<ZoneParams, static_cast<u32>(Zone::Count)> zones;
        f32 falloff       = 1.0f;   // Zone transition smoothness (0.1..3.0)
        f32 max_nits      = 1000.0f;
        bool enabled      = true;
    };

    ZoneToneMap();
    explicit ZoneToneMap(const Settings& settings);

    void set_settings(const Settings& s);
    const Settings& get_settings() const;

    void set_zone(Zone zone, const ZoneParams& params);
    const ZoneParams& get_zone(Zone zone) const;

    // Process single pixel (linear, scene-referred)
    void process(f64& r, f64& g, f64& b) const;

    // Process buffer
    void process_buffer(f32* rgba, u32 pixel_count) const;

    // Get zone weight for a given luminance (0..1)
    f32 zone_weight(Zone zone, f32 luminance) const;

    // Reset all zones to defaults
    void reset();

    Signal<Zone, const ZoneParams&> on_zone_changed;

private:
    Settings m_settings;

    // Smooth step for zone boundaries
    static f64 smoothstep(f64 edge0, f64 edge1, f64 x);

    // Compute zone weights for a luminance value
    void compute_zone_weights(f64 luminance, f64 weights[6]) const;

    // Apply zone adjustments
    void apply_zone(f64& r, f64& g, f64& b, const ZoneParams& params, f64 weight) const;

    // RGB <-> HSL helpers
    static void rgb_to_hsl(f64 r, f64 g, f64 b, f64& h, f64& s, f64& l);
    static void hsl_to_rgb(f64 h, f64 s, f64 l, f64& r, f64& g, f64& b);
};

// ============================================================================
// HDRAnalyzer - HDR 内容分析
// ============================================================================
class HDRAnalyzer {
public:
    struct AnalysisResult {
        f32 max_cll       = 0.0f;
        f32 max_fall      = 0.0f;
        f32 min_nits      = 0.0f;
        f32 avg_nits      = 0.0f;
        f32 median_nits   = 0.0f;

        // Histogram (256 bins, log-nits scale from 0.001 to 10000)
        std::array<u32, 256> nits_histogram = {};
        u32 total_pixels  = 0;

        // Gamut analysis
        f32 rec709_coverage   = 0.0f;   // % of pixels within Rec.709
        f32 p3_coverage       = 0.0f;   // % of pixels within DCI-P3
        f32 rec2020_coverage  = 0.0f;   // % of pixels within Rec.2020
        u32 out_of_gamut_pixels = 0;    // Pixels outside target gamut

        // Luminance zones distribution
        std::array<f32, 6> zone_percentages = {};  // % of pixels per zone
    };

    HDRAnalyzer();

    // Analyze a frame buffer (linear RGBA f32, in nits)
    AnalysisResult analyze(const f32* rgba, u32 width, u32 height,
                           ColorSpace working_space = ColorSpace::ACEScg) const;

    // Compute just MaxCLL/MaxFALL (faster, no histogram)
    void compute_light_levels(const f32* rgba, u32 pixel_count,
                              f32& out_max_cll, f32& out_max_fall) const;

    // Nits histogram only
    void compute_nits_histogram(const f32* rgba, u32 pixel_count,
                                std::array<u32, 256>& histogram) const;

    // Gamut coverage analysis
    void compute_gamut_coverage(const f32* rgba, u32 pixel_count,
                                ColorSpace src, ColorSpace target,
                                f32& coverage_pct, u32& oog_count) const;

    // Map nits value to histogram bin
    static u32 nits_to_bin(f32 nits);
    static f32 bin_to_nits(u32 bin);

    Signal<const AnalysisResult&> on_analysis_complete;
};

// ============================================================================
// ACESPipeline - 完整 ACES 色彩管理管线节点
// ============================================================================
class ACESPipeline : public Node {
public:
    // Input Device Transform identifiers
    enum class IDT : u32 {
        None = 0,
        sRGB,
        Rec709,
        Rec2020,
        DCI_P3,
        ARRI_LogC_EI800,
        Sony_SLog3_SGamut3,
        Panasonic_VLog_VGamut,
        REDWideGamutRGB_Log3G10,
        Custom
    };

    // Output Device Transform identifiers
    enum class ODT : u32 {
        None = 0,
        sRGB,
        Rec709_100nits,
        Rec709_D60sim,
        P3_D65_48nits,
        P3_D65_1000nits_ST2084,
        Rec2020_1000nits_ST2084,
        Rec2020_4000nits_ST2084,
        DCDM,
        Custom
    };

    struct Settings {
        IDT            idt            = IDT::sRGB;
        ODT            odt            = ODT::Rec709_100nits;
        bool           apply_rrt      = true;
        f32            exposure_bias  = 0.0f;   // stops
        bool           gamut_compress = true;
        std::string    custom_idt_name;
        std::string    custom_odt_name;

        // Tone mapping override
        ToneMapper::Settings tone_map;

        // Zone grading
        ZoneToneMap::Settings zone_grade;

        // Gamut mapping
        GamutMapper::Settings gamut_map;
    };

    ACESPipeline();
    explicit ACESPipeline(const std::string& name);
    ~ACESPipeline() override;

    std::string id() const override { return "hola.color.aces_pipeline"; }
    std::string name() const override { return node_name_; }
    std::string category() const override { return "Color"; }
    NodePtr copy() const override;
    void value(const NodeValueTable& input_values,
               const NodeGlobals& globals,
               NodeValueTable& output) const override;

    void set_settings(const Settings& s);
    const Settings& get_settings() const;

    // Full pipeline: IDT -> ACEScg -> [Look] -> RRT -> ODT
    void process(f32* rgba, u32 width, u32 height);

    // Individual stages (for debugging / partial pipeline)
    void apply_idt(f32* rgba, u32 pixel_count);
    void apply_exposure(f32* rgba, u32 pixel_count);
    void apply_look(f32* rgba, u32 pixel_count);
    void apply_rrt(f32* rgba, u32 pixel_count);
    void apply_odt(f32* rgba, u32 pixel_count);

    // Analysis
    HDRAnalyzer::AnalysisResult analyze_at_stage(const f32* rgba, u32 pixel_count,
                                                  const std::string& stage) const;

    Signal<const Settings&> on_pipeline_changed;

private:
    std::string node_name_ = "ACES Pipeline";
    Settings      m_settings;
    ToneMapper    m_tone_mapper;
    GamutMapper   m_gamut_mapper;
    ZoneToneMap   m_zone_grade;
    HDRAnalyzer   m_analyzer;

    // Cached matrices
    Mat3 m_idt_matrix;
    Mat3 m_odt_matrix;

    void rebuild_pipeline();
    Mat3 get_idt_matrix(IDT idt) const;
    Mat3 get_odt_matrix(ODT odt) const;
    ColorSpace idt_to_colorspace(IDT idt) const;
    TransferFunction idt_to_transfer(IDT idt) const;
    TransferFunction odt_to_transfer(ODT odt) const;
};

} // namespace hola
