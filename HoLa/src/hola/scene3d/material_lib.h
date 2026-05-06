#pragma once
#include "hola/scene3d/mesh.h"
#include "hola/core/status.h"
#include <string>
#include <unordered_map>
#include <memory>
#include <vector>

namespace hola::scene3d {

class MaterialLibrary {
public:
    static MaterialLibrary& instance();

    void add(std::string name, Material mat);
    const Material* find(std::string_view name) const;
    std::vector<std::string> names() const;
    void clear();
    i32 count() const;

    // Built-in materials
    void register_builtins();

    // Save/load
    Result<void> save(std::string_view path) const;
    static Result<MaterialLibrary> load(std::string_view path);

private:
    MaterialLibrary() = default;
    std::unordered_map<std::string, Material> materials_;
};

// Built-in material presets
namespace materials {
    Material default_gray();
    Material red_plastic();
    Material blue_metal();
    Material gold();
    Material glass();
    Material emissive_white();
    Material checker();
    Material wireframe();
} // namespace materials

} // namespace hola::scene3d
