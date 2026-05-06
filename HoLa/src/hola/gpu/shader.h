#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>

namespace hola {

enum class ShaderStage2 : u8 { Vertex, Fragment, Compute };

struct ShaderSource2 {
    ShaderStage2 stage;
    std::string source_code;        // GLSL/HLSL source
    std::string entry_point = "main";
    std::string label;
};

// Compiled shader (abstract - actual compilation depends on backend)
class Shader {
public:
    static Result<std::shared_ptr<Shader>> compile(const ShaderSource2& source);

    ShaderStage2 stage() const { return stage_; }
    const std::string& label() const { return label_; }
    bool is_valid() const { return valid_; }
    const std::string& error_log() const { return error_log_; }

    // Get uniform/binding info
    struct UniformInfo {
        std::string name;
        enum class Type { Float, Vec2, Vec3, Vec4, Mat3, Mat4, Int, Sampler2D } type;
        i32 location = -1;
        i32 binding = -1;
    };
    const std::vector<UniformInfo>& uniforms() const { return uniforms_; }

private:
    Shader() = default;
    ShaderStage2 stage_;
    std::string label_;
    bool valid_ = false;
    std::string error_log_;
    std::vector<UniformInfo> uniforms_;
    std::string source_;            // keep source for reflection

    void parse_uniforms();
};

// Shader program (linked vertex + fragment, or standalone compute)
class ShaderProgram {
public:
    static Result<std::shared_ptr<ShaderProgram>> create(
        std::shared_ptr<Shader> vertex,
        std::shared_ptr<Shader> fragment);

    static Result<std::shared_ptr<ShaderProgram>> create_compute(
        std::shared_ptr<Shader> compute);

    bool is_valid() const { return valid_; }
    const std::vector<Shader::UniformInfo>& uniforms() const { return uniforms_; }

    // Set uniform values (stored for CPU execution)
    void set_float(std::string_view name, f32 value);
    void set_vec4(std::string_view name, f32 x, f32 y, f32 z, f32 w);
    void set_mat4(std::string_view name, const f32* data);
    void set_int(std::string_view name, i32 value);

    f32 get_float(std::string_view name) const;

private:
    ShaderProgram() = default;
    bool valid_ = false;
    std::vector<Shader::UniformInfo> uniforms_;
    std::unordered_map<std::string, std::vector<f32>> uniform_values_;
};

// Shader library (cache compiled shaders)
class ShaderLibrary {
public:
    static ShaderLibrary& instance();

    std::shared_ptr<ShaderProgram> get_or_compile(
        std::string_view name,
        const ShaderSource2& vertex,
        const ShaderSource2& fragment);

    std::shared_ptr<ShaderProgram> get(std::string_view name) const;
    bool has(std::string_view name) const;
    void clear();
    i32 count() const;

    // Register built-in shaders
    void register_builtins();

private:
    ShaderLibrary() = default;
    std::unordered_map<std::string, std::shared_ptr<ShaderProgram>> programs_;
};

} // namespace hola
