#include "hola/rhi/pipeline.h"
#include "hola/img/filter.h"
#include "hola/img/resize.h"
#include "hola/img/blend.h"
#include "hola/img/adjust.h"
#include "hola/img/convert.h"
#include "hola/colorscience/tonemap.h"
#include <chrono>

namespace hola::rhi {

RenderPipeline::RenderPipeline(ResourcePool* pool)
    : pool_(pool) {}

void RenderPipeline::define_input(std::string name, std::shared_ptr<img::Image> image) {
    resources_[std::move(name)] = std::move(image);
}

void RenderPipeline::define_output(std::string name, i32 width, i32 height, PixelFormat format) {
    std::shared_ptr<img::Image> img;
    if (pool_) {
        img = pool_->acquire(width, height, format);
    } else {
        auto r = img::Image::create(width, height, format);
        if (r.ok()) img = r.value();
    }
    if (img) {
        resources_[std::move(name)] = std::move(img);
    }
}

void RenderPipeline::add_resize(std::string_view input, std::string_view output, i32 width, i32 height) {
    RenderOp op;
    op.type = RenderOp::Type::Resize;
    op.input_resource = std::string(input);
    op.output_resource = std::string(output);
    op.int_params[0] = width;
    op.int_params[1] = height;
    ops_.push_back(std::move(op));
}

void RenderPipeline::add_blur(std::string_view input, std::string_view output, f32 sigma) {
    RenderOp op;
    op.type = RenderOp::Type::Filter;
    op.input_resource = std::string(input);
    op.output_resource = std::string(output);
    op.params[0] = sigma;
    op.int_params[0] = 0; // 0 = blur
    ops_.push_back(std::move(op));
}

void RenderPipeline::add_sharpen(std::string_view input, std::string_view output, f32 amount) {
    RenderOp op;
    op.type = RenderOp::Type::Filter;
    op.input_resource = std::string(input);
    op.output_resource = std::string(output);
    op.params[0] = amount;
    op.int_params[0] = 1; // 1 = sharpen
    ops_.push_back(std::move(op));
}

void RenderPipeline::add_blend(std::string_view dst, std::string_view src, std::string_view output, i32 blend_mode, f32 opacity) {
    RenderOp op;
    op.type = RenderOp::Type::Blend;
    op.input_resource = std::string(dst);
    op.input_resource_b = std::string(src);
    op.output_resource = std::string(output);
    op.int_params[0] = blend_mode;
    op.params[0] = opacity;
    ops_.push_back(std::move(op));
}

void RenderPipeline::add_brightness_contrast(std::string_view input, std::string_view output, f32 brightness, f32 contrast) {
    RenderOp op;
    op.type = RenderOp::Type::Adjust;
    op.input_resource = std::string(input);
    op.output_resource = std::string(output);
    op.int_params[0] = 0; // 0 = brightness/contrast
    op.params[0] = brightness;
    op.params[1] = contrast;
    ops_.push_back(std::move(op));
}

void RenderPipeline::add_hsl_adjust(std::string_view input, std::string_view output, f32 hue, f32 saturation, f32 lightness) {
    RenderOp op;
    op.type = RenderOp::Type::Adjust;
    op.input_resource = std::string(input);
    op.output_resource = std::string(output);
    op.int_params[0] = 1; // 1 = HSL
    op.params[0] = hue;
    op.params[1] = saturation;
    op.params[2] = lightness;
    ops_.push_back(std::move(op));
}

void RenderPipeline::add_exposure(std::string_view input, std::string_view output, f32 ev) {
    RenderOp op;
    op.type = RenderOp::Type::Adjust;
    op.input_resource = std::string(input);
    op.output_resource = std::string(output);
    op.int_params[0] = 2; // 2 = exposure
    op.params[0] = ev;
    ops_.push_back(std::move(op));
}

void RenderPipeline::add_tonemap(std::string_view input, std::string_view output, i32 operator_type, f32 exposure) {
    RenderOp op;
    op.type = RenderOp::Type::ToneMap;
    op.input_resource = std::string(input);
    op.output_resource = std::string(output);
    op.int_params[0] = operator_type;
    op.params[0] = exposure;
    ops_.push_back(std::move(op));
}

void RenderPipeline::add_custom(std::string_view input, std::string_view output, RenderOp::CustomFunc func) {
    RenderOp op;
    op.type = RenderOp::Type::Custom;
    op.input_resource = std::string(input);
    op.output_resource = std::string(output);
    op.custom_func = std::move(func);
    ops_.push_back(std::move(op));
}

Result<void> RenderPipeline::execute(CancelTokenPtr cancel) {
    auto t0 = std::chrono::high_resolution_clock::now();

    for (const auto& op : ops_) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Pipeline execution cancelled", "rhi");
        }
        HOLA_TRY(execute_op(op));
    }

    auto t1 = std::chrono::high_resolution_clock::now();
    last_exec_ms_ = std::chrono::duration<f64, std::milli>(t1 - t0).count();
    return {};
}

Result<void> RenderPipeline::execute_op(const RenderOp& op) {
    // Get input image
    auto in_it = resources_.find(op.input_resource);
    if (in_it == resources_.end() || !in_it->second) {
        return Status::not_found("Input resource not found: " + op.input_resource, "rhi");
    }
    const auto& input = in_it->second;

    switch (op.type) {
    case RenderOp::Type::Resize: {
        img::ResizeParams rp;
        rp.dst_width = op.int_params[0];
        rp.dst_height = op.int_params[1];
        rp.filter = img::FilterMode::Bilinear;
        auto result = img::resize(*input, rp);
        if (!result.ok()) return result.error();
        resources_[op.output_resource] = result.value();
        break;
    }
    case RenderOp::Type::Filter: {
        if (op.int_params[0] == 0) {
            // Gaussian blur
            auto result = img::gaussian_blur(*input, op.params[0]);
            if (!result.ok()) return result.error();
            resources_[op.output_resource] = result.value();
        } else {
            // Sharpen
            auto result = img::sharpen(*input, op.params[0]);
            if (!result.ok()) return result.error();
            resources_[op.output_resource] = result.value();
        }
        break;
    }
    case RenderOp::Type::Blend: {
        auto b_it = resources_.find(op.input_resource_b);
        if (b_it == resources_.end() || !b_it->second) {
            return Status::not_found("Second input resource not found: " + op.input_resource_b, "rhi");
        }
        auto mode = static_cast<img::BlendMode>(op.int_params[0]);
        auto result = img::blend(*input, *b_it->second, mode, op.params[0]);
        if (!result.ok()) return result.error();
        resources_[op.output_resource] = result.value();
        break;
    }
    case RenderOp::Type::Adjust: {
        if (op.int_params[0] == 0) {
            // Brightness/contrast
            auto result = img::adjust_brightness_contrast(*input, op.params[0], op.params[1]);
            if (!result.ok()) return result.error();
            resources_[op.output_resource] = result.value();
        } else if (op.int_params[0] == 1) {
            // HSL
            auto result = img::adjust_hsl(*input, op.params[0], op.params[1], op.params[2]);
            if (!result.ok()) return result.error();
            resources_[op.output_resource] = result.value();
        } else {
            // Exposure
            auto result = img::adjust_exposure(*input, op.params[0]);
            if (!result.ok()) return result.error();
            resources_[op.output_resource] = result.value();
        }
        break;
    }
    case RenderOp::Type::ToneMap: {
        // Tonemap operates on float data; we work on a clone to avoid mutating input
        auto clone = input->clone();
        if (!clone) {
            return Status::internal("Failed to clone image for tonemap", "rhi");
        }
        color::ToneMapParams tp;
        tp.op = static_cast<color::ToneMapOperator>(op.int_params[0]);
        tp.exposure = op.params[0];

        // Unpack to float buffer, tonemap, repack
        const auto& info = clone->format_info();
        i32 bpp = info.bytes_per_pixel;
        i32 w = clone->width();
        i32 h = clone->height();
        std::vector<f32> buf(static_cast<size_t>(w) * h * 4);

        for (i32 y = 0; y < h; ++y) {
            const u8* row = clone->row(y);
            for (i32 x = 0; x < w; ++x) {
                size_t idx = (static_cast<size_t>(y) * w + x) * 4;
                img::unpack_pixel(row + x * bpp, clone->format(),
                    buf[idx], buf[idx + 1], buf[idx + 2], buf[idx + 3]);
            }
        }

        color::tonemap_buffer(buf.data(), w * h, 4, tp);

        for (i32 y = 0; y < h; ++y) {
            u8* row = clone->row(y);
            for (i32 x = 0; x < w; ++x) {
                size_t idx = (static_cast<size_t>(y) * w + x) * 4;
                img::pack_pixel(buf[idx], buf[idx + 1], buf[idx + 2], buf[idx + 3],
                    clone->format(), row + x * bpp);
            }
        }

        resources_[op.output_resource] = clone;
        break;
    }
    case RenderOp::Type::Custom: {
        if (!op.custom_func) {
            return Status::invalid_argument("Custom op has no function", "rhi");
        }
        // Create output image same size/format as input
        auto out_result = img::Image::create(input->width(), input->height(), input->format());
        if (!out_result.ok()) return out_result.error();
        auto output = out_result.value();
        HOLA_TRY(op.custom_func(*output, *input));
        resources_[op.output_resource] = output;
        break;
    }
    default:
        return Status::unsupported("Unsupported render op type", "rhi");
    }

    return {};
}

std::shared_ptr<img::Image> RenderPipeline::get_output(std::string_view name) const {
    auto it = resources_.find(std::string(name));
    if (it == resources_.end()) return nullptr;
    return it->second;
}

void RenderPipeline::reset() {
    ops_.clear();
    resources_.clear();
    last_exec_ms_ = 0;
}

i32 RenderPipeline::operation_count() const {
    return static_cast<i32>(ops_.size());
}

f64 RenderPipeline::last_execution_ms() const {
    return last_exec_ms_;
}

} // namespace hola::rhi
