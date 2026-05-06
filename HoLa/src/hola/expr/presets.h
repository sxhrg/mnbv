#pragma once
#include "hola/core/types.h"
#include <string>
#include <vector>
#include <unordered_map>

namespace hola::expr {

struct ExprPreset {
    std::string name;
    std::string category;       // "Motion", "Oscillation", "Random", "Color", "Utility"
    std::string description;
    std::string expression;     // the expression text
    std::vector<std::string> required_variables; // variables the expression expects
};

class ExprPresetLibrary {
public:
    static ExprPresetLibrary& instance();

    void add(ExprPreset preset);
    const ExprPreset* find(std::string_view name) const;
    std::vector<const ExprPreset*> in_category(std::string_view category) const;
    std::vector<std::string> categories() const;
    std::vector<const ExprPreset*> all() const;
    i32 count() const;
    void clear();

    // Register built-in presets
    void register_builtins();

private:
    ExprPresetLibrary() = default;
    std::vector<ExprPreset> presets_;
};

} // namespace hola::expr
