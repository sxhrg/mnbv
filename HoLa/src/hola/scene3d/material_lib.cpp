#include "hola/scene3d/material_lib.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include "hola/core/file_io.h"

namespace hola::scene3d {

// ============================================================================
// MaterialLibrary singleton
// ============================================================================

MaterialLibrary& MaterialLibrary::instance() {
    static MaterialLibrary lib;
    return lib;
}

void MaterialLibrary::add(std::string name, Material mat) {
    mat.name = name;
    materials_[std::move(name)] = std::move(mat);
}

const Material* MaterialLibrary::find(std::string_view name) const {
    auto it = materials_.find(std::string(name));
    if (it != materials_.end()) return &it->second;
    return nullptr;
}

std::vector<std::string> MaterialLibrary::names() const {
    std::vector<std::string> result;
    result.reserve(materials_.size());
    for (auto& [k, v] : materials_) {
        result.push_back(k);
    }
    return result;
}

void MaterialLibrary::clear() {
    materials_.clear();
}

i32 MaterialLibrary::count() const {
    return static_cast<i32>(materials_.size());
}

void MaterialLibrary::register_builtins() {
    add("default_gray", materials::default_gray());
    add("red_plastic", materials::red_plastic());
    add("blue_metal", materials::blue_metal());
    add("gold", materials::gold());
    add("glass", materials::glass());
    add("emissive_white", materials::emissive_white());
    add("checker", materials::checker());
    add("wireframe", materials::wireframe());
}

// ============================================================================
// Save / Load
// ============================================================================

static void write_vec3(JsonWriter& w, std::string_view key, const algo::Vec3& v) {
    w.key(key);
    w.begin_array();
    w.value_f64(static_cast<f64>(v.x));
    w.value_f64(static_cast<f64>(v.y));
    w.value_f64(static_cast<f64>(v.z));
    w.end_array();
}

Result<void> MaterialLibrary::save(std::string_view path) const {
    JsonWriter w;
    w.begin_object();
    w.write("version", static_cast<i64>(1));
    w.key("materials");
    w.begin_array();
    for (auto& [name, mat] : materials_) {
        w.begin_object();
        w.write("name", std::string_view(name));
        write_vec3(w, "diffuse", mat.diffuse);
        write_vec3(w, "specular", mat.specular);
        write_vec3(w, "emissive", mat.emissive);
        w.write("shininess", static_cast<f64>(mat.shininess));
        w.write("opacity", static_cast<f64>(mat.opacity));
        if (!mat.diffuse_texture.empty()) {
            w.write("diffuse_texture", std::string_view(mat.diffuse_texture));
        }
        w.end_object();
    }
    w.end_array();
    w.end_object();
    return io::write_text_file(path, w.to_string());
}

static algo::Vec3 read_vec3(JsonReader& r) {
    algo::Vec3 v;
    auto t = r.next();
    if (t == JsonReader::Token::Number) v.x = static_cast<f32>(r.number_value());
    t = r.next();
    if (t == JsonReader::Token::Number) v.y = static_cast<f32>(r.number_value());
    t = r.next();
    if (t == JsonReader::Token::Number) v.z = static_cast<f32>(r.number_value());
    r.next(); // ArrayEnd
    return v;
}

Result<MaterialLibrary> MaterialLibrary::load(std::string_view path) {
    auto text_result = io::read_text_file(path);
    if (!text_result.ok()) return text_result.error();

    JsonReader r(text_result.value());
    MaterialLibrary lib;

    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected object at root", "material_lib");
    }

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = r.string_value();
        auto val_tok = r.next();

        if (key == "materials" && val_tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto mt = r.next();
                if (mt == JsonReader::Token::ArrayEnd) break;
                if (mt != JsonReader::Token::ObjectBegin) break;

                Material mat;
                while (true) {
                    auto ft = r.next();
                    if (ft == JsonReader::Token::ObjectEnd) break;
                    if (ft != JsonReader::Token::Key) break;
                    auto fkey = std::string(r.string_value());
                    auto fval = r.next();
                    if (fkey == "name" && fval == JsonReader::Token::String) {
                        mat.name = std::string(r.string_value());
                    } else if (fkey == "diffuse" && fval == JsonReader::Token::ArrayBegin) {
                        mat.diffuse = read_vec3(r);
                    } else if (fkey == "specular" && fval == JsonReader::Token::ArrayBegin) {
                        mat.specular = read_vec3(r);
                    } else if (fkey == "emissive" && fval == JsonReader::Token::ArrayBegin) {
                        mat.emissive = read_vec3(r);
                    } else if (fkey == "shininess" && fval == JsonReader::Token::Number) {
                        mat.shininess = static_cast<f32>(r.number_value());
                    } else if (fkey == "opacity" && fval == JsonReader::Token::Number) {
                        mat.opacity = static_cast<f32>(r.number_value());
                    } else if (fkey == "diffuse_texture" && fval == JsonReader::Token::String) {
                        mat.diffuse_texture = std::string(r.string_value());
                    }
                }
                lib.add(mat.name, std::move(mat));
            }
        } else {
            // skip version or unknown
        }
    }

    if (r.has_error()) {
        return Status::parse_error(r.error_message(), "material_lib");
    }

    return lib;
}

// ============================================================================
// Built-in material presets
// ============================================================================

namespace materials {

Material default_gray() {
    Material m;
    m.name = "default_gray";
    m.diffuse = {0.6f, 0.6f, 0.6f};
    m.specular = {0.3f, 0.3f, 0.3f};
    m.shininess = 32.0f;
    m.opacity = 1.0f;
    return m;
}

Material red_plastic() {
    Material m;
    m.name = "red_plastic";
    m.diffuse = {0.8f, 0.1f, 0.1f};
    m.specular = {0.9f, 0.9f, 0.9f};
    m.shininess = 64.0f;
    m.opacity = 1.0f;
    return m;
}

Material blue_metal() {
    Material m;
    m.name = "blue_metal";
    m.diffuse = {0.15f, 0.2f, 0.6f};
    m.specular = {1.0f, 1.0f, 1.0f};
    m.shininess = 128.0f;
    m.opacity = 1.0f;
    return m;
}

Material gold() {
    Material m;
    m.name = "gold";
    m.diffuse = {0.83f, 0.69f, 0.22f};
    m.specular = {1.0f, 0.94f, 0.54f};
    m.shininess = 96.0f;
    m.opacity = 1.0f;
    return m;
}

Material glass() {
    Material m;
    m.name = "glass";
    m.diffuse = {0.1f, 0.1f, 0.1f};
    m.specular = {1.0f, 1.0f, 1.0f};
    m.shininess = 256.0f;
    m.opacity = 0.3f;
    return m;
}

Material emissive_white() {
    Material m;
    m.name = "emissive_white";
    m.diffuse = {0.0f, 0.0f, 0.0f};
    m.specular = {0.0f, 0.0f, 0.0f};
    m.emissive = {1.0f, 1.0f, 1.0f};
    m.shininess = 0.0f;
    m.opacity = 1.0f;
    return m;
}

Material checker() {
    Material m;
    m.name = "checker";
    m.diffuse = {0.9f, 0.9f, 0.9f};
    m.specular = {0.2f, 0.2f, 0.2f};
    m.shininess = 16.0f;
    m.opacity = 1.0f;
    m.diffuse_texture = "builtin://checker";
    return m;
}

Material wireframe() {
    Material m;
    m.name = "wireframe";
    m.diffuse = {0.0f, 1.0f, 0.0f};
    m.specular = {0.0f, 0.0f, 0.0f};
    m.emissive = {0.0f, 0.4f, 0.0f};
    m.shininess = 0.0f;
    m.opacity = 1.0f;
    return m;
}

} // namespace materials

} // namespace hola::scene3d
