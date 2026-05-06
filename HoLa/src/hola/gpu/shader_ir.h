// hola/gpu/shader_ir.h - 着色器中间表达
// 家族13"渲染与GPU抽象库"奠基组件B
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::gpu {

// 着色器阶段
enum class ShaderStage : i32 {
    Vertex,
    Fragment,
    Compute,
    Geometry,
    TessControl,
    TessEval,
};

// 数据类型
enum class DataType : i32 {
    Float,
    Vec2,
    Vec3,
    Vec4,
    Mat3,
    Mat4,
    Int,
    UInt,
    Bool,
    Sampler2D,
    Image2D,
};

// 着色器参数
struct ShaderParam {
    std::string name;
    DataType    type    = DataType::Float;
    i32         binding = 0;
    i32         set     = 0;
};

// 着色器IR
class ShaderIR {
public:
    ShaderIR() = default;
    ShaderIR(std::string name, ShaderStage stage)
        : name_(std::move(name)), stage_(stage) {}

    const std::string& name() const { return name_; }
    ShaderStage stage() const { return stage_; }

    const std::string& source_code() const { return source_code_; }
    void set_source_code(std::string src) { source_code_ = std::move(src); }

    const std::vector<ShaderParam>& inputs() const { return inputs_; }
    const std::vector<ShaderParam>& outputs() const { return outputs_; }
    const std::vector<ShaderParam>& uniforms() const { return uniforms_; }

    ShaderIR& add_input(ShaderParam p)   { inputs_.push_back(std::move(p));   return *this; }
    ShaderIR& add_output(ShaderParam p)  { outputs_.push_back(std::move(p));  return *this; }
    ShaderIR& add_uniform(ShaderParam p) { uniforms_.push_back(std::move(p)); return *this; }

    // 在所有参数列表中按名称查找
    const ShaderParam* find_param(std::string_view name) const;

    // 验证：检查binding冲突、必要字段
    Status validate() const;

private:
    std::string name_;
    ShaderStage stage_ = ShaderStage::Vertex;
    std::string source_code_;
    std::vector<ShaderParam> inputs_;
    std::vector<ShaderParam> outputs_;
    std::vector<ShaderParam> uniforms_;
};

// 着色器库（单例）
class ShaderIRLibrary {
public:
    static ShaderIRLibrary& instance();

    Status register_shader(ShaderIR shader);
    const ShaderIR* find(std::string_view name) const;
    std::vector<const ShaderIR*> enumerate() const;
    i32 size() const;
    void clear();

private:
    ShaderIRLibrary() = default;
    ShaderIRLibrary(const ShaderIRLibrary&) = delete;
    ShaderIRLibrary& operator=(const ShaderIRLibrary&) = delete;

    mutable std::mutex mutex_;
    std::unordered_map<std::string, ShaderIR> shaders_;
};

} // namespace hola::gpu
