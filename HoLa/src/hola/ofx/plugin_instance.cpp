// hola/ofx/plugin_instance.cpp - Plugin instance management (mock implementation)
#include "hola/ofx/plugin_instance.h"
#include <cmath>
#include <cstring>
#include <sstream>

namespace hola {

// ---- Mock effect helpers ----

namespace {

// Simple box blur on RGBA8 image data
void apply_box_blur(const u8* src, u8* dst, i32 w, i32 h, i32 stride, i32 radius) {
    if (radius <= 0) {
        std::memcpy(dst, src, static_cast<size_t>(stride) * h);
        return;
    }
    // Clamp radius to image dimensions
    radius = std::min(radius, std::min(w / 2, h / 2));
    if (radius <= 0) {
        std::memcpy(dst, src, static_cast<size_t>(stride) * h);
        return;
    }

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            i32 r_sum = 0, g_sum = 0, b_sum = 0, a_sum = 0;
            i32 count = 0;

            i32 y0 = std::max(0, y - radius);
            i32 y1 = std::min(h - 1, y + radius);
            i32 x0 = std::max(0, x - radius);
            i32 x1 = std::min(w - 1, x + radius);

            for (i32 ky = y0; ky <= y1; ++ky) {
                for (i32 kx = x0; kx <= x1; ++kx) {
                    const u8* p = src + ky * stride + kx * 4;
                    r_sum += p[0];
                    g_sum += p[1];
                    b_sum += p[2];
                    a_sum += p[3];
                    ++count;
                }
            }

            u8* out = dst + y * stride + x * 4;
            out[0] = static_cast<u8>(r_sum / count);
            out[1] = static_cast<u8>(g_sum / count);
            out[2] = static_cast<u8>(b_sum / count);
            out[3] = static_cast<u8>(a_sum / count);
        }
    }
}

// Brightness/contrast adjustment
void apply_brightness_contrast(const u8* src, u8* dst, i32 w, i32 h, i32 stride,
                                f64 brightness, f64 contrast) {
    f64 factor = (259.0 * (contrast * 255.0 + 255.0)) / (255.0 * (259.0 - contrast * 255.0));

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            const u8* in = src + y * stride + x * 4;
            u8* out = dst + y * stride + x * 4;

            for (i32 c = 0; c < 3; ++c) {
                f64 val = static_cast<f64>(in[c]);
                val += brightness * 255.0;
                val = factor * (val - 128.0) + 128.0;
                val = std::clamp(val, 0.0, 255.0);
                out[c] = static_cast<u8>(val);
            }
            out[3] = in[3]; // preserve alpha
        }
    }
}

// Mix/blend two images: out = from * (1 - amount) + to * amount
void apply_mix(const u8* from, const u8* to, u8* dst,
               i32 w, i32 h, i32 stride, f64 amount) {
    amount = std::clamp(amount, 0.0, 1.0);
    f64 inv = 1.0 - amount;

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            const u8* a = from + y * stride + x * 4;
            const u8* b = to + y * stride + x * 4;
            u8* out = dst + y * stride + x * 4;

            for (i32 c = 0; c < 4; ++c) {
                out[c] = static_cast<u8>(a[c] * inv + b[c] * amount);
            }
        }
    }
}

// Generate a solid color image
void fill_solid(u8* dst, i32 w, i32 h, i32 stride, f64 r, f64 g, f64 b, f64 a) {
    u8 cr = static_cast<u8>(std::clamp(r, 0.0, 1.0) * 255.0);
    u8 cg = static_cast<u8>(std::clamp(g, 0.0, 1.0) * 255.0);
    u8 cb = static_cast<u8>(std::clamp(b, 0.0, 1.0) * 255.0);
    u8 ca = static_cast<u8>(std::clamp(a, 0.0, 1.0) * 255.0);

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            u8* p = dst + y * stride + x * 4;
            p[0] = cr; p[1] = cg; p[2] = cb; p[3] = ca;
        }
    }
}

// Generate a gradient pattern
void fill_gradient(u8* dst, i32 w, i32 h, i32 stride, f64 time) {
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f64 u = static_cast<f64>(x) / std::max(1, w - 1);
            f64 v = static_cast<f64>(y) / std::max(1, h - 1);
            // Animate with time
            f64 phase = std::fmod(time * 0.1, 1.0);

            u8* p = dst + y * stride + x * 4;
            p[0] = static_cast<u8>(std::clamp((u + phase), 0.0, 1.0) * 255.0);
            p[1] = static_cast<u8>(std::clamp(v, 0.0, 1.0) * 255.0);
            p[2] = static_cast<u8>(std::clamp(1.0 - u, 0.0, 1.0) * 255.0);
            p[3] = 255;
        }
    }
}

} // anonymous namespace

// ---- PluginInstance ----

void PluginInstance::setup_default_params() {
    // Common "mix" parameter for all effects
    {
        OfxParamDef def;
        def.name = "mix";
        def.label = "Mix";
        def.hint = "Blend between original and effect output";
        def.type = OfxParamDef::Type::Double;
        def.default_double = 1.0;
        def.min_val = 0.0;
        def.max_val = 1.0;
        def.display_min = 0.0;
        def.display_max = 1.0;
        param_defs_.push_back(def);
    }

    // Add effect-specific parameters based on identifier
    std::string id = info_.identifier;

    if (id.find("blur") != std::string::npos || id.find("Blur") != std::string::npos) {
        OfxParamDef def;
        def.name = "radius";
        def.label = "Radius";
        def.hint = "Blur radius in pixels";
        def.type = OfxParamDef::Type::Int;
        def.default_int = 3;
        def.min_val = 0;
        def.max_val = 100;
        def.display_min = 0;
        def.display_max = 50;
        param_defs_.push_back(def);
    } else if (id.find("bright") != std::string::npos || id.find("Bright") != std::string::npos ||
               id.find("contrast") != std::string::npos || id.find("Contrast") != std::string::npos) {
        {
            OfxParamDef def;
            def.name = "brightness";
            def.label = "Brightness";
            def.hint = "Brightness adjustment";
            def.type = OfxParamDef::Type::Double;
            def.default_double = 0.0;
            def.min_val = -1.0;
            def.max_val = 1.0;
            def.display_min = -1.0;
            def.display_max = 1.0;
            param_defs_.push_back(def);
        }
        {
            OfxParamDef def;
            def.name = "contrast";
            def.label = "Contrast";
            def.hint = "Contrast adjustment";
            def.type = OfxParamDef::Type::Double;
            def.default_double = 0.0;
            def.min_val = -1.0;
            def.max_val = 1.0;
            def.display_min = -1.0;
            def.display_max = 1.0;
            param_defs_.push_back(def);
        }
    } else if (id.find("color") != std::string::npos || id.find("Color") != std::string::npos) {
        OfxParamDef def;
        def.name = "color";
        def.label = "Color";
        def.hint = "Target color";
        def.type = OfxParamDef::Type::Color;
        def.default_color[0] = 1.0;
        def.default_color[1] = 1.0;
        def.default_color[2] = 1.0;
        def.default_color[3] = 1.0;
        param_defs_.push_back(def);
    } else {
        // Generic effect: add an "amount" parameter
        OfxParamDef def;
        def.name = "amount";
        def.label = "Amount";
        def.hint = "Effect amount";
        def.type = OfxParamDef::Type::Double;
        def.default_double = 0.5;
        def.min_val = 0.0;
        def.max_val = 1.0;
        def.display_min = 0.0;
        def.display_max = 1.0;
        param_defs_.push_back(def);
    }

    // Create corresponding expr::Parameter entries
    for (auto& def : param_defs_) {
        switch (def.type) {
        case OfxParamDef::Type::Double:
        case OfxParamDef::Type::Double2D:
        case OfxParamDef::Type::Double3D: {
            auto& p = params_.add(def.name, def.default_double);
            p.set_display_name(def.label);
            if (def.min_val < def.max_val) {
                p.set_range(def.min_val, def.max_val);
            }
            break;
        }
        case OfxParamDef::Type::Int: {
            auto& p = params_.add(def.name, static_cast<i32>(def.default_int));
            p.set_display_name(def.label);
            break;
        }
        case OfxParamDef::Type::Bool: {
            auto& p = params_.add(def.name, def.default_bool);
            p.set_display_name(def.label);
            break;
        }
        case OfxParamDef::Type::String:
        case OfxParamDef::Type::Choice: {
            auto& p = params_.add(def.name, def.default_string);
            p.set_display_name(def.label);
            break;
        }
        case OfxParamDef::Type::Color: {
            std::vector<f64> color_vec = {
                def.default_color[0], def.default_color[1],
                def.default_color[2], def.default_color[3]
            };
            auto& p = params_.add(def.name, color_vec);
            p.set_display_name(def.label);
            break;
        }
        }
    }
}

Result<std::shared_ptr<PluginInstance>> PluginInstance::create(const PluginInfo& info) {
    if (info.identifier.empty()) {
        return Status::invalid_argument("Plugin identifier is empty", "ofx");
    }

    // Use shared_ptr with a custom construction since constructor is private
    auto inst = std::shared_ptr<PluginInstance>(new PluginInstance());
    inst->info_ = info;
    inst->setup_default_params();
    inst->loaded_ = true;

    return inst;
}

Result<std::shared_ptr<img::Image>> PluginInstance::render(
    const img::Image& input, f64 time, i32 output_width, i32 output_height) {

    if (!loaded_) {
        return Status::failed_precondition("Plugin instance not loaded", "ofx");
    }

    i32 w = output_width > 0 ? output_width : input.width();
    i32 h = output_height > 0 ? output_height : input.height();

    auto output = img::Image::create(w, h, input.format());
    if (!output.ok()) return output.error();

    auto& out_img = output.value();
    std::string id = info_.identifier;

    // Get mix parameter
    f64 mix = 1.0;
    if (auto* p = params_.find("mix")) {
        mix = p->get_f64(1.0);
    }

    if (id.find("blur") != std::string::npos || id.find("Blur") != std::string::npos) {
        i32 radius = 3;
        if (auto* p = params_.find("radius")) {
            radius = p->get_i32(3);
        }
        apply_box_blur(input.data(), out_img->data(), w, h, out_img->stride(), radius);
    } else if (id.find("bright") != std::string::npos || id.find("Bright") != std::string::npos ||
               id.find("contrast") != std::string::npos || id.find("Contrast") != std::string::npos) {
        f64 brightness = 0.0;
        f64 contrast = 0.0;
        if (auto* p = params_.find("brightness")) brightness = p->get_f64(0.0);
        if (auto* p = params_.find("contrast")) contrast = p->get_f64(0.0);
        apply_brightness_contrast(input.data(), out_img->data(), w, h, out_img->stride(),
                                   brightness, contrast);
    } else {
        // Default: copy input to output
        std::memcpy(out_img->data(), input.data(),
                     static_cast<size_t>(std::min(input.stride(), out_img->stride())) * std::min(input.height(), h));
    }

    // Apply mix: blend between original and effect
    if (mix < 1.0 && mix >= 0.0) {
        // Create a temp copy of the effect output
        auto temp = out_img->clone();
        apply_mix(input.data(), temp->data(), out_img->data(),
                  w, h, out_img->stride(), mix);
    }

    return out_img;
}

Result<std::shared_ptr<img::Image>> PluginInstance::render_transition(
    const img::Image& from, const img::Image& to,
    f64 transition_amount, f64 /*time*/) {

    if (!loaded_) {
        return Status::failed_precondition("Plugin instance not loaded", "ofx");
    }

    i32 w = from.width();
    i32 h = from.height();

    auto output = img::Image::create(w, h, from.format());
    if (!output.ok()) return output.error();

    auto& out_img = output.value();
    apply_mix(from.data(), to.data(), out_img->data(), w, h, out_img->stride(), transition_amount);

    return out_img;
}

Result<std::shared_ptr<img::Image>> PluginInstance::render_generator(
    i32 width, i32 height, f64 time) {

    if (!loaded_) {
        return Status::failed_precondition("Plugin instance not loaded", "ofx");
    }

    if (width <= 0 || height <= 0) {
        return Status::invalid_argument("Generator output dimensions must be positive", "ofx");
    }

    auto output = img::Image::create(width, height, PixelFormat::RGBA8);
    if (!output.ok()) return output.error();

    auto& out_img = output.value();
    std::string id = info_.identifier;

    if (id.find("color") != std::string::npos || id.find("Color") != std::string::npos ||
        id.find("solid") != std::string::npos || id.find("Solid") != std::string::npos) {
        f64 r = 1.0, g = 1.0, b = 1.0, a = 1.0;
        if (auto* p = params_.find("color")) {
            auto val = p->value();
            if (auto* vec = std::get_if<std::vector<f64>>(&val)) {
                if (vec->size() >= 1) r = (*vec)[0];
                if (vec->size() >= 2) g = (*vec)[1];
                if (vec->size() >= 3) b = (*vec)[2];
                if (vec->size() >= 4) a = (*vec)[3];
            }
        }
        fill_solid(out_img->data(), width, height, out_img->stride(), r, g, b, a);
    } else {
        // Default generator: gradient
        fill_gradient(out_img->data(), width, height, out_img->stride(), time);
    }

    return out_img;
}

std::string PluginInstance::serialize_params() const {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"identifier\": \"" << info_.identifier << "\",\n";
    oss << "  \"params\": {\n";

    bool first = true;
    for (auto& up : params_.params()) {
        if (!first) oss << ",\n";
        first = false;

        auto& p = *up;
        oss << "    \"" << p.name() << "\": ";

        auto& val = p.value();
        if (auto* b = std::get_if<bool>(&val)) {
            oss << (*b ? "true" : "false");
        } else if (auto* i = std::get_if<i32>(&val)) {
            oss << *i;
        } else if (auto* i64v = std::get_if<i64>(&val)) {
            oss << *i64v;
        } else if (auto* f = std::get_if<f32>(&val)) {
            oss << *f;
        } else if (auto* d = std::get_if<f64>(&val)) {
            oss << *d;
        } else if (auto* s = std::get_if<std::string>(&val)) {
            oss << "\"" << *s << "\"";
        } else if (auto* fv = std::get_if<std::vector<f32>>(&val)) {
            oss << "[";
            for (size_t j = 0; j < fv->size(); ++j) {
                if (j > 0) oss << ", ";
                oss << (*fv)[j];
            }
            oss << "]";
        } else if (auto* dv = std::get_if<std::vector<f64>>(&val)) {
            oss << "[";
            for (size_t j = 0; j < dv->size(); ++j) {
                if (j > 0) oss << ", ";
                oss << (*dv)[j];
            }
            oss << "]";
        } else {
            oss << "null";
        }
    }

    oss << "\n  }\n}";
    return oss.str();
}

Result<void> PluginInstance::deserialize_params(std::string_view json) {
    // Minimal JSON parser: find "params" block and extract key-value pairs
    std::string data(json);

    auto params_pos = data.find("\"params\"");
    if (params_pos == std::string::npos) {
        return Status::parse_error("Missing 'params' key in JSON", "ofx");
    }

    // Find the opening brace of the params object
    auto brace_pos = data.find('{', params_pos);
    if (brace_pos == std::string::npos) {
        return Status::parse_error("Malformed params object", "ofx");
    }

    // For each parameter we know about, try to find and parse its value
    for (auto& up : params_.params()) {
        auto& p = *up;
        std::string key = "\"" + p.name() + "\"";
        auto key_pos = data.find(key, brace_pos);
        if (key_pos == std::string::npos) continue;

        auto colon_pos = data.find(':', key_pos + key.size());
        if (colon_pos == std::string::npos) continue;

        // Skip whitespace after colon
        size_t val_start = colon_pos + 1;
        while (val_start < data.size() && (data[val_start] == ' ' || data[val_start] == '\t' || data[val_start] == '\n'))
            val_start++;

        if (val_start >= data.size()) continue;

        char ch = data[val_start];

        if (ch == '"') {
            // String value
            auto end_quote = data.find('"', val_start + 1);
            if (end_quote != std::string::npos) {
                p.set_value(data.substr(val_start + 1, end_quote - val_start - 1));
            }
        } else if (ch == 't' || ch == 'f') {
            // Boolean
            p.set_value(ch == 't');
        } else if (ch == '[') {
            // Array of doubles
            std::vector<f64> arr;
            size_t pos = val_start + 1;
            while (pos < data.size() && data[pos] != ']') {
                while (pos < data.size() && (data[pos] == ' ' || data[pos] == ',')) pos++;
                if (pos >= data.size() || data[pos] == ']') break;
                char* end_ptr = nullptr;
                double v = std::strtod(data.c_str() + pos, &end_ptr);
                if (end_ptr == data.c_str() + pos) break;
                arr.push_back(v);
                pos = static_cast<size_t>(end_ptr - data.c_str());
            }
            p.set_value(arr);
        } else if (ch == '-' || (ch >= '0' && ch <= '9')) {
            // Number -- check if it contains a dot
            std::string num_str;
            size_t pos = val_start;
            bool has_dot = false;
            while (pos < data.size() && (data[pos] == '-' || data[pos] == '.' ||
                   (data[pos] >= '0' && data[pos] <= '9') || data[pos] == 'e' || data[pos] == 'E')) {
                if (data[pos] == '.') has_dot = true;
                num_str += data[pos];
                pos++;
            }

            if (has_dot) {
                p.set_value(std::stod(num_str));
            } else {
                p.set_value(static_cast<i32>(std::stoi(num_str)));
            }
        }
    }

    return Result<void>{};
}

// ---- PluginCache ----

PluginCache& PluginCache::instance() {
    static PluginCache cache;
    return cache;
}

std::shared_ptr<PluginInstance> PluginCache::get_or_create(const PluginInfo& info) {
    auto it = instances_.find(info.identifier);
    if (it != instances_.end()) {
        return it->second;
    }

    auto result = PluginInstance::create(info);
    if (!result.ok()) {
        return nullptr;
    }

    auto inst = std::move(result.value());
    instances_[info.identifier] = inst;
    return inst;
}

void PluginCache::release(const std::string& identifier) {
    instances_.erase(identifier);
}

void PluginCache::clear() {
    instances_.clear();
}

i32 PluginCache::active_count() const {
    return static_cast<i32>(instances_.size());
}

} // namespace hola
