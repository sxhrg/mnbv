// hola/gpu/shader.cpp - Shader compilation framework (CPU-side stub)
#include "hola/gpu/shader.h"

#include <algorithm>
#include <cstring>
#include <regex>
#include <sstream>

namespace hola {

// ============================================================
// Shader
// ============================================================

Result<std::shared_ptr<Shader>> Shader::compile(const ShaderSource2& source) {
    auto shader = std::shared_ptr<Shader>(new Shader());
    shader->stage_ = source.stage;
    shader->label_ = source.label;
    shader->source_ = source.source_code;

    // Basic validation
    if (source.source_code.empty()) {
        shader->valid_ = false;
        shader->error_log_ = "Empty shader source";
        return shader;
    }

    // Check for entry point
    std::string entry = source.entry_point.empty() ? "main" : source.entry_point;
    if (source.source_code.find(entry) == std::string::npos) {
        shader->valid_ = false;
        shader->error_log_ = "Entry point '" + entry + "' not found in source";
        return shader;
    }

    // Stage-specific keyword validation
    bool has_stage_keyword = false;
    switch (source.stage) {
        case ShaderStage2::Vertex:
            has_stage_keyword = source.source_code.find("gl_Position") != std::string::npos
                             || source.source_code.find("SV_Position") != std::string::npos
                             || source.source_code.find("vertex") != std::string::npos
                             || source.source_code.find("void " + entry) != std::string::npos;
            break;
        case ShaderStage2::Fragment:
            has_stage_keyword = source.source_code.find("gl_Frag") != std::string::npos
                             || source.source_code.find("SV_Target") != std::string::npos
                             || source.source_code.find("out ") != std::string::npos
                             || source.source_code.find("void " + entry) != std::string::npos;
            break;
        case ShaderStage2::Compute:
            has_stage_keyword = source.source_code.find("local_size") != std::string::npos
                             || source.source_code.find("numthreads") != std::string::npos
                             || source.source_code.find("void " + entry) != std::string::npos;
            break;
    }

    if (!has_stage_keyword) {
        shader->valid_ = false;
        shader->error_log_ = "Source does not appear to be a valid shader for the specified stage";
        return shader;
    }

    // Parse uniforms from source
    shader->parse_uniforms();
    shader->valid_ = true;

    return shader;
}

void Shader::parse_uniforms() {
    uniforms_.clear();

    // Match patterns like: "uniform float name;" or "uniform sampler2D name;"
    // Also handle "uniform type name = default;"
    // Regex: uniform\s+(float|vec2|vec3|vec4|mat3|mat4|int|sampler2D)\s+(\w+)
    static const std::regex uniform_re(
        R"(uniform\s+(float|vec2|vec3|vec4|mat3|mat4|int|sampler2D)\s+(\w+))",
        std::regex::optimize);

    auto begin = std::sregex_iterator(source_.begin(), source_.end(), uniform_re);
    auto end = std::sregex_iterator();

    i32 location = 0;
    i32 binding = 0;

    for (auto it = begin; it != end; ++it) {
        auto& match = *it;
        UniformInfo info;
        std::string type_str = match[1].str();
        info.name = match[2].str();

        if (type_str == "float")      info.type = UniformInfo::Type::Float;
        else if (type_str == "vec2")   info.type = UniformInfo::Type::Vec2;
        else if (type_str == "vec3")   info.type = UniformInfo::Type::Vec3;
        else if (type_str == "vec4")   info.type = UniformInfo::Type::Vec4;
        else if (type_str == "mat3")   info.type = UniformInfo::Type::Mat3;
        else if (type_str == "mat4")   info.type = UniformInfo::Type::Mat4;
        else if (type_str == "int")    info.type = UniformInfo::Type::Int;
        else if (type_str == "sampler2D") info.type = UniformInfo::Type::Sampler2D;

        if (info.type == UniformInfo::Type::Sampler2D) {
            info.binding = binding++;
            info.location = -1;
        } else {
            info.location = location++;
            info.binding = -1;
        }

        uniforms_.push_back(std::move(info));
    }
}

// ============================================================
// ShaderProgram
// ============================================================

Result<std::shared_ptr<ShaderProgram>> ShaderProgram::create(
    std::shared_ptr<Shader> vertex,
    std::shared_ptr<Shader> fragment)
{
    if (!vertex || !fragment) {
        return Status::invalid_argument("Vertex and fragment shaders must not be null", "gpu");
    }
    if (!vertex->is_valid()) {
        return Status::failed_precondition("Vertex shader is not valid: " + vertex->error_log(), "gpu");
    }
    if (!fragment->is_valid()) {
        return Status::failed_precondition("Fragment shader is not valid: " + fragment->error_log(), "gpu");
    }
    if (vertex->stage() != ShaderStage2::Vertex) {
        return Status::invalid_argument("First shader must be a vertex shader", "gpu");
    }
    if (fragment->stage() != ShaderStage2::Fragment) {
        return Status::invalid_argument("Second shader must be a fragment shader", "gpu");
    }

    auto program = std::shared_ptr<ShaderProgram>(new ShaderProgram());

    // Merge uniforms from both shaders
    for (auto& u : vertex->uniforms()) {
        program->uniforms_.push_back(u);
    }
    for (auto& u : fragment->uniforms()) {
        // Avoid duplicates
        bool found = false;
        for (auto& existing : program->uniforms_) {
            if (existing.name == u.name) { found = true; break; }
        }
        if (!found) {
            program->uniforms_.push_back(u);
        }
    }

    program->valid_ = true;
    return program;
}

Result<std::shared_ptr<ShaderProgram>> ShaderProgram::create_compute(
    std::shared_ptr<Shader> compute)
{
    if (!compute) {
        return Status::invalid_argument("Compute shader must not be null", "gpu");
    }
    if (!compute->is_valid()) {
        return Status::failed_precondition("Compute shader is not valid: " + compute->error_log(), "gpu");
    }
    if (compute->stage() != ShaderStage2::Compute) {
        return Status::invalid_argument("Shader must be a compute shader", "gpu");
    }

    auto program = std::shared_ptr<ShaderProgram>(new ShaderProgram());
    program->uniforms_ = compute->uniforms();
    program->valid_ = true;
    return program;
}

void ShaderProgram::set_float(std::string_view name, f32 value) {
    uniform_values_[std::string(name)] = {value};
}

void ShaderProgram::set_vec4(std::string_view name, f32 x, f32 y, f32 z, f32 w) {
    uniform_values_[std::string(name)] = {x, y, z, w};
}

void ShaderProgram::set_mat4(std::string_view name, const f32* data) {
    std::vector<f32> v(16);
    std::memcpy(v.data(), data, 16 * sizeof(f32));
    uniform_values_[std::string(name)] = std::move(v);
}

void ShaderProgram::set_int(std::string_view name, i32 value) {
    f32 fval;
    std::memcpy(&fval, &value, sizeof(f32));
    uniform_values_[std::string(name)] = {fval};
}

f32 ShaderProgram::get_float(std::string_view name) const {
    auto it = uniform_values_.find(std::string(name));
    if (it != uniform_values_.end() && !it->second.empty()) {
        return it->second[0];
    }
    return 0.0f;
}

// ============================================================
// ShaderLibrary
// ============================================================

ShaderLibrary& ShaderLibrary::instance() {
    static ShaderLibrary lib;
    return lib;
}

std::shared_ptr<ShaderProgram> ShaderLibrary::get_or_compile(
    std::string_view name,
    const ShaderSource2& vertex,
    const ShaderSource2& fragment)
{
    std::string key(name);
    auto it = programs_.find(key);
    if (it != programs_.end()) return it->second;

    auto vs = Shader::compile(vertex);
    if (!vs.ok()) return nullptr;
    auto fs = Shader::compile(fragment);
    if (!fs.ok()) return nullptr;

    auto prog = ShaderProgram::create(vs.value(), fs.value());
    if (!prog.ok()) return nullptr;

    programs_[key] = prog.value();
    return prog.value();
}

std::shared_ptr<ShaderProgram> ShaderLibrary::get(std::string_view name) const {
    auto it = programs_.find(std::string(name));
    if (it != programs_.end()) return it->second;
    return nullptr;
}

bool ShaderLibrary::has(std::string_view name) const {
    return programs_.count(std::string(name)) > 0;
}

void ShaderLibrary::clear() {
    programs_.clear();
}

i32 ShaderLibrary::count() const {
    return static_cast<i32>(programs_.size());
}

void ShaderLibrary::register_builtins() {
    // Passthrough shader
    {
        ShaderSource2 vs;
        vs.stage = ShaderStage2::Vertex;
        vs.source_code =
            "#version 450\n"
            "void main() {\n"
            "    vec2 positions[3] = vec2[](vec2(-1,-1), vec2(3,-1), vec2(-1,3));\n"
            "    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);\n"
            "}\n";
        vs.label = "passthrough.vert";

        ShaderSource2 fs;
        fs.stage = ShaderStage2::Fragment;
        fs.source_code =
            "#version 450\n"
            "uniform sampler2D tex;\n"
            "out vec4 frag_color;\n"
            "void main() {\n"
            "    frag_color = texture(tex, gl_FragCoord.xy);\n"
            "}\n";
        fs.label = "passthrough.frag";

        get_or_compile("passthrough", vs, fs);
    }

    // Solid color shader
    {
        ShaderSource2 vs;
        vs.stage = ShaderStage2::Vertex;
        vs.source_code =
            "#version 450\n"
            "void main() {\n"
            "    vec2 positions[3] = vec2[](vec2(-1,-1), vec2(3,-1), vec2(-1,3));\n"
            "    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);\n"
            "}\n";
        vs.label = "solid_color.vert";

        ShaderSource2 fs;
        fs.stage = ShaderStage2::Fragment;
        fs.source_code =
            "#version 450\n"
            "uniform vec4 color;\n"
            "out vec4 frag_color;\n"
            "void main() {\n"
            "    frag_color = color;\n"
            "}\n";
        fs.label = "solid_color.frag";

        get_or_compile("solid_color", vs, fs);
    }

    // Texture blit shader
    {
        ShaderSource2 vs;
        vs.stage = ShaderStage2::Vertex;
        vs.source_code =
            "#version 450\n"
            "uniform mat4 transform;\n"
            "void main() {\n"
            "    vec2 positions[3] = vec2[](vec2(-1,-1), vec2(3,-1), vec2(-1,3));\n"
            "    gl_Position = transform * vec4(positions[gl_VertexIndex], 0.0, 1.0);\n"
            "}\n";
        vs.label = "blit.vert";

        ShaderSource2 fs;
        fs.stage = ShaderStage2::Fragment;
        fs.source_code =
            "#version 450\n"
            "uniform sampler2D src_tex;\n"
            "uniform float opacity;\n"
            "out vec4 frag_color;\n"
            "void main() {\n"
            "    frag_color = texture(src_tex, gl_FragCoord.xy) * opacity;\n"
            "}\n";
        fs.label = "blit.frag";

        get_or_compile("blit", vs, fs);
    }

    // Blur shader
    {
        ShaderSource2 vs;
        vs.stage = ShaderStage2::Vertex;
        vs.source_code =
            "#version 450\n"
            "void main() {\n"
            "    vec2 positions[3] = vec2[](vec2(-1,-1), vec2(3,-1), vec2(-1,3));\n"
            "    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);\n"
            "}\n";
        vs.label = "blur.vert";

        ShaderSource2 fs;
        fs.stage = ShaderStage2::Fragment;
        fs.source_code =
            "#version 450\n"
            "uniform sampler2D src_tex;\n"
            "uniform float radius;\n"
            "uniform int direction;\n"
            "out vec4 frag_color;\n"
            "void main() {\n"
            "    frag_color = texture(src_tex, gl_FragCoord.xy);\n"
            "}\n";
        fs.label = "blur.frag";

        get_or_compile("blur", vs, fs);
    }

    // Blend shader
    {
        ShaderSource2 vs;
        vs.stage = ShaderStage2::Vertex;
        vs.source_code =
            "#version 450\n"
            "void main() {\n"
            "    vec2 positions[3] = vec2[](vec2(-1,-1), vec2(3,-1), vec2(-1,3));\n"
            "    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);\n"
            "}\n";
        vs.label = "blend.vert";

        ShaderSource2 fs;
        fs.stage = ShaderStage2::Fragment;
        fs.source_code =
            "#version 450\n"
            "uniform sampler2D fg_tex;\n"
            "uniform sampler2D bg_tex;\n"
            "uniform float opacity;\n"
            "uniform int blend_mode;\n"
            "out vec4 frag_color;\n"
            "void main() {\n"
            "    vec4 fg = texture(fg_tex, gl_FragCoord.xy);\n"
            "    vec4 bg = texture(bg_tex, gl_FragCoord.xy);\n"
            "    frag_color = mix(bg, fg, fg.a * opacity);\n"
            "}\n";
        fs.label = "blend.frag";

        get_or_compile("blend", vs, fs);
    }
}

} // namespace hola
