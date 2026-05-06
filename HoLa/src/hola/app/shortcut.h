// hola/app/shortcut.h - Keyboard shortcut system
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>

namespace hola {

// Modifier keys
enum class Modifier : u32 {
    None = 0,
    Ctrl = 1,
    Shift = 2,
    Alt = 4,
    Super = 8,  // Windows/Command key
};

inline Modifier operator|(Modifier a, Modifier b) {
    return static_cast<Modifier>(static_cast<u32>(a) | static_cast<u32>(b));
}
inline bool has_modifier(Modifier set, Modifier check) {
    return (static_cast<u32>(set) & static_cast<u32>(check)) != 0;
}

struct Shortcut {
    i32 key = 0;                // GLFW key code or ASCII
    Modifier modifiers = Modifier::None;
    std::string action;         // command name
    std::string display_name;   // human-readable "Ctrl+S"

    bool matches(i32 key_code, Modifier mods) const;
    std::string to_string() const;
};

class ShortcutManager {
public:
    static ShortcutManager& instance();

    // Register a shortcut
    void register_shortcut(std::string action, i32 key, Modifier mods, std::string display = "");

    // Handle a key press, returns the action name if matched
    std::string handle_key(i32 key_code, Modifier mods) const;

    // Get shortcut for an action
    const Shortcut* find_by_action(std::string_view action) const;

    // Get all shortcuts
    const std::vector<Shortcut>& all_shortcuts() const { return shortcuts_; }

    // Register default shortcuts
    void register_defaults();

    // Save/load custom shortcuts
    Result<void> save(std::string_view path) const;
    Result<void> load(std::string_view path);

    // Rebind a shortcut
    Result<void> rebind(std::string_view action, i32 new_key, Modifier new_mods);

    // Check for conflicts
    bool has_conflict(i32 key, Modifier mods) const;

    void clear();

private:
    ShortcutManager() = default;
    std::vector<Shortcut> shortcuts_;
};

} // namespace hola
