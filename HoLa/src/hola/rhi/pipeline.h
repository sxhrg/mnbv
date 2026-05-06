#pragma once
#include "hola/rhi/render_graph.h"
#include "hola/rhi/resource_pool.h"
#include "hola/img/image.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include <memory>
#include <vector>
#include <functional>

namespace hola::rhi {

// A render operation in the pipeline
struct RenderOp {
    enum class Type {
        LoadImage,          // load an image into a resource
        Resize,             // resize image
        ColorConvert,       // color space conversion
        Filter,             // apply filter (blur, sharpen, etc.)
        Blend,              // blend two images
        Adjust,             // color adjustment (brightness, contrast, etc.)
        ToneMap,            // HDR tone mapping
        Transform,          // 2D transform (translate, rotate, scale)
        Custom,             // custom function
    };

    Type type;
    std::string input_resource;     // name of input resource
    std::string input_resource_b;   // second input (for blend)
    std::string output_resource;    // name of output resource

    // Parameters (type-specific)
    f32 params[16] = {};
    i32 int_params[4] = {};
    std::string string_param;

    // Custom operation
    using CustomFunc = std::function<Result<void>(img::Image& output, const img::Image& input)>;
    CustomFunc custom_func;
};

// High-level render pipeline that builds and executes a render graph
class RenderPipeline {
public:
    explicit RenderPipeline(ResourcePool* pool = nullptr);

    // Define resources
    void define_input(std::string name, std::shared_ptr<img::Image> image);
    void define_output(std::string name, i32 width, i32 height, PixelFormat format = PixelFormat::RGBA8);

    // Add operations
    void add_resize(std::string_view input, std::string_view output, i32 width, i32 height);
    void add_blur(std::string_view input, std::string_view output, f32 sigma);
    void add_sharpen(std::string_view input, std::string_view output, f32 amount);
    void add_blend(std::string_view dst, std::string_view src, std::string_view output, i32 blend_mode, f32 opacity);
    void add_brightness_contrast(std::string_view input, std::string_view output, f32 brightness, f32 contrast);
    void add_hsl_adjust(std::string_view input, std::string_view output, f32 hue, f32 saturation, f32 lightness);
    void add_exposure(std::string_view input, std::string_view output, f32 ev);
    void add_tonemap(std::string_view input, std::string_view output, i32 operator_type, f32 exposure);
    void add_custom(std::string_view input, std::string_view output, RenderOp::CustomFunc func);

    // Execute the pipeline
    Result<void> execute(CancelTokenPtr cancel = nullptr);

    // Get output image after execution
    std::shared_ptr<img::Image> get_output(std::string_view name) const;

    // Reset for reuse
    void reset();

    // Stats
    i32 operation_count() const;
    f64 last_execution_ms() const;

private:
    ResourcePool* pool_;
    std::vector<RenderOp> ops_;
    std::unordered_map<std::string, std::shared_ptr<img::Image>> resources_;
    f64 last_exec_ms_ = 0;

    Result<void> execute_op(const RenderOp& op);
};

} // namespace hola::rhi
