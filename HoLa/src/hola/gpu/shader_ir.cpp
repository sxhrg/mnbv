// hola/gpu/shader_ir.cpp - 着色器中间表达实现
#include "hola/gpu/shader_ir.h"

#include <set>

namespace hola::gpu {

// ---- ShaderIR ----

const ShaderParam* ShaderIR::find_param(std::string_view name) const {
    for (auto& p : inputs_) {
        if (p.name == name) return &p;
    }
    for (auto& p : outputs_) {
        if (p.name == name) return &p;
    }
    for (auto& p : uniforms_) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

Status ShaderIR::validate() const {
    // 名称不能为空
    if (name_.empty()) {
        return Status::invalid_argument("shader name is empty", "shader_ir");
    }

    // 检查binding冲突：同一set内binding不能重复（分inputs/outputs/uniforms各自检查）
    auto check_bindings = [](const std::vector<ShaderParam>& params, const char* list_name) -> Status {
        // key = (set, binding)
        std::set<std::pair<i32, i32>> seen;
        for (auto& p : params) {
            if (p.name.empty()) {
                return Status::invalid_argument(
                    std::string(list_name) + " param has empty name", "shader_ir");
            }
            auto key = std::make_pair(p.set, p.binding);
            if (seen.count(key)) {
                return Status(StatusCode::AlreadyExists,
                    std::string(list_name) + " binding conflict: set=" +
                    std::to_string(p.set) + " binding=" + std::to_string(p.binding),
                    "shader_ir");
            }
            seen.insert(key);
        }
        return {};
    };

    auto s = check_bindings(inputs_, "input");
    if (!s.ok()) return s;
    s = check_bindings(outputs_, "output");
    if (!s.ok()) return s;
    s = check_bindings(uniforms_, "uniform");
    if (!s.ok()) return s;

    return {};
}

// ---- ShaderIRLibrary ----

ShaderIRLibrary& ShaderIRLibrary::instance() {
    static ShaderIRLibrary lib;
    return lib;
}

Status ShaderIRLibrary::register_shader(ShaderIR shader) {
    auto s = shader.validate();
    if (!s.ok()) return s;

    std::lock_guard lock(mutex_);
    auto name = shader.name();
    if (shaders_.count(name)) {
        return Status(StatusCode::AlreadyExists,
            "shader already registered: " + name, "shader_ir");
    }
    shaders_.emplace(std::move(name), std::move(shader));
    return {};
}

const ShaderIR* ShaderIRLibrary::find(std::string_view name) const {
    std::lock_guard lock(mutex_);
    auto it = shaders_.find(std::string(name));
    if (it != shaders_.end()) return &it->second;
    return nullptr;
}

std::vector<const ShaderIR*> ShaderIRLibrary::enumerate() const {
    std::lock_guard lock(mutex_);
    std::vector<const ShaderIR*> result;
    result.reserve(shaders_.size());
    for (auto& [k, v] : shaders_) {
        result.push_back(&v);
    }
    return result;
}

i32 ShaderIRLibrary::size() const {
    std::lock_guard lock(mutex_);
    return static_cast<i32>(shaders_.size());
}

void ShaderIRLibrary::clear() {
    std::lock_guard lock(mutex_);
    shaders_.clear();
}

} // namespace hola::gpu
