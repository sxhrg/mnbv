// hola/app/shortcut.cpp - Keyboard shortcut system implementation
#include "hola/app/shortcut.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include <fstream>
#include <sstream>
#include <algorithm>

namespace hola {

// ============================================================================
// Shortcut
// ============================================================================

bool Shortcut::matches(i32 key_code, Modifier mods) const {
    return key == key_code && modifiers == mods;
}

std::string Shortcut::to_string() const {
    if (!display_name.empty()) return display_name;

    std::string result;
    if (has_modifier(modifiers, Modifier::Ctrl)) result += "Ctrl+";
    if (has_modifier(modifiers, Modifier::Shift)) result += "Shift+";
    if (has_modifier(modifiers, Modifier::Alt)) result += "Alt+";
    if (has_modifier(modifiers, Modifier::Super)) result += "Super+";

    // Printable ASCII range
    if (key >= 32 && key <= 126) {
        result += static_cast<char>(key);
    } else {
        // Named keys
        switch (key) {
            case 256: result += "Escape"; break;
            case 257: result += "Enter"; break;
            case 258: result += "Tab"; break;
            case 259: result += "Backspace"; break;
            case 260: result += "Insert"; break;
            case 261: result += "Delete"; break;
            case 262: result += "Right"; break;
            case 263: result += "Left"; break;
            case 264: result += "Down"; break;
            case 265: result += "Up"; break;
            case 268: result += "Home"; break;
            case 269: result += "End"; break;
            case 32:  result += "Space"; break;
            default:  result += "Key(" + std::to_string(key) + ")"; break;
        }
    }
    return result;
}

// ============================================================================
// ShortcutManager
// ============================================================================

ShortcutManager& ShortcutManager::instance() {
    static ShortcutManager mgr;
    return mgr;
}

void ShortcutManager::register_shortcut(std::string action, i32 key, Modifier mods, std::string display) {
    Shortcut sc;
    sc.key = key;
    sc.modifiers = mods;
    sc.action = std::move(action);
    sc.display_name = std::move(display);
    shortcuts_.push_back(std::move(sc));
}

std::string ShortcutManager::handle_key(i32 key_code, Modifier mods) const {
    for (auto& sc : shortcuts_) {
        if (sc.matches(key_code, mods)) {
            return sc.action;
        }
    }
    return {};
}

const Shortcut* ShortcutManager::find_by_action(std::string_view action) const {
    for (auto& sc : shortcuts_) {
        if (sc.action == action) return &sc;
    }
    return nullptr;
}

void ShortcutManager::register_defaults() {
    clear();

    // File operations
    register_shortcut("new_project",    'N', Modifier::Ctrl, "Ctrl+N");
    register_shortcut("open_project",   'O', Modifier::Ctrl, "Ctrl+O");
    register_shortcut("save_project",   'S', Modifier::Ctrl, "Ctrl+S");
    register_shortcut("export",         'E', Modifier::Ctrl | Modifier::Shift, "Ctrl+Shift+E");

    // Edit operations
    register_shortcut("undo",           'Z', Modifier::Ctrl, "Ctrl+Z");
    register_shortcut("redo",           'Z', Modifier::Ctrl | Modifier::Shift, "Ctrl+Shift+Z");
    register_shortcut("cut",            'X', Modifier::Ctrl, "Ctrl+X");
    register_shortcut("copy",           'C', Modifier::Ctrl, "Ctrl+C");
    register_shortcut("paste",          'V', Modifier::Ctrl, "Ctrl+V");
    register_shortcut("delete_selected", 261, Modifier::None, "Delete");  // GLFW_KEY_DELETE = 261

    // Playback
    register_shortcut("toggle_play",    32, Modifier::None, "Space");     // GLFW_KEY_SPACE = 32
    register_shortcut("reverse",        'J', Modifier::None, "J");
    register_shortcut("pause",          'K', Modifier::None, "K");
    register_shortcut("forward",        'L', Modifier::None, "L");

    // Timeline editing
    register_shortcut("set_in_point",   'I', Modifier::None, "I");
    register_shortcut("set_out_point",  'O', Modifier::None, "O");
    register_shortcut("razor_tool",     'C', Modifier::None, "C");
    register_shortcut("selection_tool", 'V', Modifier::None, "V");

    // Navigation
    register_shortcut("fit_to_viewer",  'F', Modifier::None, "F");
    register_shortcut("goto_start",     268, Modifier::None, "Home");     // GLFW_KEY_HOME = 268
    register_shortcut("goto_end",       269, Modifier::None, "End");      // GLFW_KEY_END = 269
}

Result<void> ShortcutManager::save(std::string_view path) const {
    std::string path_str(path);
    std::ofstream file(path_str);
    if (!file.is_open()) {
        return Status::io_error(
            "Failed to open file for writing: " + path_str,
            "shortcut_manager.save");
    }

    JsonWriter jw;
    jw.begin_array();
    for (auto& sc : shortcuts_) {
        jw.begin_object();
        jw.write("action", std::string_view(sc.action));
        jw.write("key", static_cast<i64>(sc.key));
        jw.write("modifiers", static_cast<i64>(static_cast<u32>(sc.modifiers)));
        jw.write("display", std::string_view(sc.display_name));
        jw.end_object();
    }
    jw.end_array();

    file << jw.to_string() << "\n";
    file.close();
    return {};
}

Result<void> ShortcutManager::load(std::string_view path) {
    std::string path_str(path);
    std::ifstream file(path_str);
    if (!file.is_open()) {
        return Status::io_error(
            "Failed to open shortcut file: " + path_str,
            "shortcut_manager.load");
    }

    std::stringstream ss;
    ss << file.rdbuf();
    std::string json = ss.str();
    file.close();

    shortcuts_.clear();

    JsonReader reader(json);
    auto tok = reader.next();
    if (tok != JsonReader::Token::ArrayBegin) {
        return Status::parse_error("Expected array", "shortcut_manager.load");
    }

    while (true) {
        tok = reader.next();
        if (tok == JsonReader::Token::ArrayEnd) break;
        if (tok == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), "shortcut_manager.load");
        }
        if (tok != JsonReader::Token::ObjectBegin) continue;

        Shortcut sc;
        while (true) {
            tok = reader.next();
            if (tok == JsonReader::Token::ObjectEnd) break;
            if (tok == JsonReader::Token::Error) {
                return Status::parse_error(reader.error_message(), "shortcut_manager.load");
            }
            if (tok == JsonReader::Token::Key) {
                auto key = reader.string_value();
                tok = reader.next();
                if (key == "action" && tok == JsonReader::Token::String) {
                    sc.action = std::string(reader.string_value());
                } else if (key == "key" && tok == JsonReader::Token::Number) {
                    sc.key = static_cast<i32>(reader.integer_value());
                } else if (key == "modifiers" && tok == JsonReader::Token::Number) {
                    sc.modifiers = static_cast<Modifier>(static_cast<u32>(reader.integer_value()));
                } else if (key == "display" && tok == JsonReader::Token::String) {
                    sc.display_name = std::string(reader.string_value());
                } else {
                    reader.skip_value();
                }
            }
        }
        shortcuts_.push_back(std::move(sc));
    }

    return {};
}

Result<void> ShortcutManager::rebind(std::string_view action, i32 new_key, Modifier new_mods) {
    for (auto& sc : shortcuts_) {
        if (sc.action == action) {
            sc.key = new_key;
            sc.modifiers = new_mods;
            sc.display_name.clear();  // regenerate on next to_string()
            return {};
        }
    }
    return Status::not_found(
        "Shortcut action not found: " + std::string(action),
        "shortcut_manager.rebind");
}

bool ShortcutManager::has_conflict(i32 key, Modifier mods) const {
    i32 count = 0;
    for (auto& sc : shortcuts_) {
        if (sc.key == key && sc.modifiers == mods) {
            ++count;
            if (count > 1) return true;
        }
    }
    return false;
}

void ShortcutManager::clear() {
    shortcuts_.clear();
}

} // namespace hola
