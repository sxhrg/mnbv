#pragma once

#include "hola/core/buffer.h"
#include "hola/core/types.h"
#include "hola/gpu/gpu_device.h"

#include "hola/colorscience/convert.h"
#include "hola/colorscience/gamut.h"
#include "hola/colorscience/grading.h"
#include "hola/colorscience/lut.h"
#include "hola/colorscience/transfer.h"

#include <memory>
#include <string>
#include <vector>

namespace hola {

struct ColorTransform {
    std::string src_space;
    std::string dst_space;
    std::string display;
    std::string view;
    std::string look;

    enum class Type {
        ColorSpace,
        Display,
        Look,
    } type = Type::ColorSpace;
};

class CpuColorProcessor {
public:
    virtual ~CpuColorProcessor() = default;

    // Apply in-place to RGBA float pixels.
    virtual void apply(f32* rgba_data, i64 num_pixels) = 0;

    // Apply from src to dst RGBA float pixels.
    virtual void apply(const f32* src, f32* dst, i64 num_pixels) = 0;

    // Apply to a single RGBA pixel.
    virtual void apply_rgba(f32* pixel) = 0;

    virtual bool is_noop() const = 0;
    virtual std::string cache_id() const = 0;
};

using CpuColorProcessorPtr = std::shared_ptr<CpuColorProcessor>;

class GpuColorProcessor {
public:
    struct LutTexture {
        std::string name;
        i32 width = 0;
        i32 height = 0;
        i32 depth = 0; // 0 = 2D, >0 = 3D
        BufferPtr data;
    };

    virtual ~GpuColorProcessor() = default;

    virtual std::string shader_code() const = 0;
    virtual std::vector<LutTexture> lut_textures() const = 0;

    virtual void set_exposure(f32 value) {}
    virtual void set_contrast(f32 value) {}
    virtual void set_gamma(f32 value) {}

    virtual bool is_noop() const = 0;
    virtual std::string cache_id() const = 0;
};

using GpuColorProcessorPtr = std::shared_ptr<GpuColorProcessor>;

class ColorManager {
public:
    ColorManager();
    ~ColorManager();

    bool load_config(const std::string& path);
    bool load_builtin_config(const std::string& name = "aces_1.2");
    bool is_loaded() const { return loaded_; }

    std::vector<std::string> color_spaces() const;
    std::vector<std::string> displays() const;
    std::vector<std::string> views(const std::string& display) const;
    std::vector<std::string> looks() const;

    std::string default_scene_space() const;
    std::string default_display() const;
    std::string default_view(const std::string& display) const;

    CpuColorProcessorPtr create_cpu_processor(const ColorTransform& transform);
    GpuColorProcessorPtr create_gpu_processor(const ColorTransform& transform);

    CpuColorProcessorPtr create_cpu_processor(const std::string& src, const std::string& dst);
    GpuColorProcessorPtr create_display_processor(
        const std::string& src,
        const std::string& display,
        const std::string& view);

    void set_working_space(const std::string& space) { working_space_ = space; }
    const std::string& working_space() const { return working_space_; }

private:
    bool loaded_ = false;
    std::string config_path_;
    std::string working_space_ = "ACEScg";

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace hola
