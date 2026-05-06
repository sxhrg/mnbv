// hola/color/color_space_registry.cpp - 色彩空间注册表实现
#include "hola/color/color_space_registry.h"

#include <algorithm>

namespace hola::color {

ColorSpaceRegistry& ColorSpaceRegistry::instance() {
    static ColorSpaceRegistry reg;
    return reg;
}

ColorSpaceRegistry::ColorSpaceRegistry() {
    register_builtins();
}

Status ColorSpaceRegistry::register_space(ColorSpaceInfo info) {
    std::lock_guard lock(mutex_);

    i32 key = static_cast<i32>(info.id);
    if (id_index_.count(key)) {
        return Status(StatusCode::AlreadyExists,
                      "Color space already registered: " + info.name, "color");
    }
    if (name_index_.count(info.name)) {
        return Status(StatusCode::AlreadyExists,
                      "Color space name already registered: " + info.name, "color");
    }

    size_t idx = spaces_.size();
    std::string name_copy = info.name;
    spaces_.push_back(std::move(info));
    id_index_[key] = idx;
    name_index_[std::move(name_copy)] = idx;
    return {};
}

const ColorSpaceInfo* ColorSpaceRegistry::find(ColorSpace id) const {
    std::lock_guard lock(mutex_);
    auto it = id_index_.find(static_cast<i32>(id));
    if (it == id_index_.end()) return nullptr;
    return &spaces_[it->second];
}

const ColorSpaceInfo* ColorSpaceRegistry::find_by_name(std::string_view name) const {
    std::lock_guard lock(mutex_);
    auto it = name_index_.find(std::string(name));
    if (it == name_index_.end()) return nullptr;
    return &spaces_[it->second];
}

std::vector<const ColorSpaceInfo*> ColorSpaceRegistry::enumerate() const {
    std::lock_guard lock(mutex_);
    std::vector<const ColorSpaceInfo*> result;
    result.reserve(spaces_.size());
    for (auto& s : spaces_) {
        result.push_back(&s);
    }
    return result;
}

size_t ColorSpaceRegistry::size() const {
    std::lock_guard lock(mutex_);
    return spaces_.size();
}

void ColorSpaceRegistry::clear() {
    std::lock_guard lock(mutex_);
    spaces_.clear();
    id_index_.clear();
    name_index_.clear();
}

void ColorSpaceRegistry::register_builtins() {
    // sRGB
    spaces_.push_back({"sRGB", ColorSpace::sRGB, primaries_srgb,
                        TransferFunction::sRGB, false, false});
    // Linear sRGB
    spaces_.push_back({"Linear sRGB", ColorSpace::Linear, primaries_srgb,
                        TransferFunction::Linear, true, false});
    // Rec.709 (same primaries as sRGB, gamma 2.2 transfer)
    spaces_.push_back({"Rec.709", ColorSpace::Rec709, primaries_srgb,
                        TransferFunction::Gamma22, false, false});
    // Rec.2020
    spaces_.push_back({"Rec.2020", ColorSpace::Rec2020, primaries_rec2020,
                        TransferFunction::Gamma22, false, false});
    // ACEScg (AP1, linear, scene-referred)
    spaces_.push_back({"ACEScg", ColorSpace::ACEScg, primaries_acescg,
                        TransferFunction::Linear, true, true});
    // ACES2065-1 (AP0, linear, scene-referred)
    spaces_.push_back({"ACES2065-1", ColorSpace::ACES2065_1, primaries_aces,
                        TransferFunction::Linear, true, true});
    // DCI-P3
    spaces_.push_back({"DCI-P3", ColorSpace::DCI_P3, primaries_dci_p3,
                        TransferFunction::Gamma26, false, false});
    // ARRI Log C
    spaces_.push_back({"Log C", ColorSpace::Log_C, primaries_srgb,
                        TransferFunction::Log, false, true});
    // Sony S-Log3
    spaces_.push_back({"S-Log3", ColorSpace::S_Log3, primaries_srgb,
                        TransferFunction::Log, false, true});
    // Panasonic V-Log
    spaces_.push_back({"V-Log", ColorSpace::V_Log, primaries_srgb,
                        TransferFunction::Log, false, true});

    // Build indices
    for (size_t i = 0; i < spaces_.size(); ++i) {
        id_index_[static_cast<i32>(spaces_[i].id)] = i;
        name_index_[spaces_[i].name] = i;
    }
}

} // namespace hola::color
