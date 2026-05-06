#include "theme.hpp"
#include <fstream>
#include <sstream>

namespace hala {
namespace gui {

// Theme implementation
Theme::Theme()
    : mode_(ThemeMode::Light)
    , spacing_(8.0f)
    , borderRadius_(4.0f)
    , borderWidth_(1.0f)
    , fontFamily_(L"Segoe UI")
    , fontSize_(14.0f) {
    initializeDefaultColors();
}

Theme::~Theme() {
}

void Theme::initializeDefaultColors() {
    // Light theme colors
    lightColors_.background = Color::fromRGB(255, 255, 255);
    lightColors_.foreground = Color::fromRGB(240, 240, 240);
    lightColors_.primary = Color::fromRGB(70, 130, 180);
    lightColors_.secondary = Color::fromRGB(100, 149, 237);
    lightColors_.accent = Color::fromRGB(65, 105, 225);
    lightColors_.border = Color::fromRGB(200, 200, 200);
    lightColors_.hover = Color::fromRGB(230, 240, 250);
    lightColors_.pressed = Color::fromRGB(210, 230, 245);
    lightColors_.disabled = Color::fromRGB(180, 180, 180);
    lightColors_.text = Color::fromRGB(0, 0, 0);
    lightColors_.textSecondary = Color::fromRGB(100, 100, 100);
    lightColors_.success = Color::fromRGB(40, 167, 69);
    lightColors_.warning = Color::fromRGB(255, 193, 7);
    lightColors_.error = Color::fromRGB(220, 53, 69);

    // Dark theme colors
    darkColors_.background = Color::fromRGB(30, 30, 30);
    darkColors_.foreground = Color::fromRGB(45, 45, 45);
    darkColors_.primary = Color::fromRGB(100, 149, 237);
    darkColors_.secondary = Color::fromRGB(70, 130, 180);
    darkColors_.accent = Color::fromRGB(135, 206, 250);
    darkColors_.border = Color::fromRGB(60, 60, 60);
    darkColors_.hover = Color::fromRGB(55, 55, 55);
    darkColors_.pressed = Color::fromRGB(65, 65, 65);
    darkColors_.disabled = Color::fromRGB(80, 80, 80);
    darkColors_.text = Color::fromRGB(255, 255, 255);
    darkColors_.textSecondary = Color::fromRGB(180, 180, 180);
    darkColors_.success = Color::fromRGB(40, 167, 69);
    darkColors_.warning = Color::fromRGB(255, 193, 7);
    darkColors_.error = Color::fromRGB(220, 53, 69);
}

void Theme::setMode(ThemeMode mode) {
    mode_ = mode;
}

const ColorScheme& Theme::getColorScheme() const {
    if (mode_ == ThemeMode::Dark) {
        return darkColors_;
    } else if (mode_ == ThemeMode::Auto) {
        // Check system theme preference
        HKEY hKey;
        DWORD value = 0;
        DWORD size = sizeof(DWORD);

        if (RegOpenKeyExW(HKEY_CURRENT_USER,
                          L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                          0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, nullptr,
                            reinterpret_cast<LPBYTE>(&value), &size);
            RegCloseKey(hKey);

            return value ? lightColors_ : darkColors_;
        }
    }

    return lightColors_;
}

Color Theme::getColor(const std::string& name) const {
    auto it = customColors_.find(name);
    if (it != customColors_.end()) {
        return it->second;
    }

    const ColorScheme& scheme = getColorScheme();

    if (name == "background") return scheme.background;
    if (name == "foreground") return scheme.foreground;
    if (name == "primary") return scheme.primary;
    if (name == "secondary") return scheme.secondary;
    if (name == "accent") return scheme.accent;
    if (name == "border") return scheme.border;
    if (name == "hover") return scheme.hover;
    if (name == "pressed") return scheme.pressed;
    if (name == "disabled") return scheme.disabled;
    if (name == "text") return scheme.text;
    if (name == "textSecondary") return scheme.textSecondary;
    if (name == "success") return scheme.success;
    if (name == "warning") return scheme.warning;
    if (name == "error") return scheme.error;

    return Color::fromRGB(0, 0, 0);
}

void Theme::setColor(const std::string& name, const Color& color) {
    customColors_[name] = color;
}

Theme& Theme::getDefault() {
    static Theme defaultTheme;
    return defaultTheme;
}

// StyleSheet implementation
StyleSheet::StyleSheet() {
}

void StyleSheet::setStyle(const std::string& selector, const Style& style) {
    styles_[selector] = style;
}

const StyleSheet::Style* StyleSheet::getStyle(const std::string& selector) const {
    auto it = styles_.find(selector);
    if (it != styles_.end()) {
        return &it->second;
    }
    return nullptr;
}

void StyleSheet::loadFromString(const std::string& css) {
    // Simple CSS parser (basic implementation)
    std::istringstream stream(css);
    std::string line;
    std::string currentSelector;
    Style currentStyle = {};
    bool inBlock = false;

    while (std::getline(stream, line)) {
        // Remove whitespace
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);

        if (line.empty() || line[0] == '#') continue;

        if (!inBlock) {
            size_t bracePos = line.find('{');
            if (bracePos != std::string::npos) {
                currentSelector = line.substr(0, bracePos);
                currentSelector.erase(0, currentSelector.find_first_not_of(" \t"));
                currentSelector.erase(currentSelector.find_last_not_of(" \t") + 1);
                inBlock = true;
                currentStyle = {};
            }
        } else {
            if (line.find('}') != std::string::npos) {
                styles_[currentSelector] = currentStyle;
                inBlock = false;
            } else {
                size_t colonPos = line.find(':');
                if (colonPos != std::string::npos) {
                    std::string property = line.substr(0, colonPos);
                    std::string value = line.substr(colonPos + 1);

                    property.erase(0, property.find_first_not_of(" \t"));
                    property.erase(property.find_last_not_of(" \t") + 1);

                    value.erase(0, value.find_first_not_of(" \t"));
                    value.erase(value.find_last_not_of(" \t;") + 1);

                    // Parse properties (simplified)
                    if (property == "font-size") {
                        currentStyle.fontSize = std::stof(value);
                    } else if (property == "padding") {
                        currentStyle.padding = std::stof(value);
                    } else if (property == "margin") {
                        currentStyle.margin = std::stof(value);
                    } else if (property == "border-width") {
                        currentStyle.borderWidth = std::stof(value);
                    } else if (property == "border-radius") {
                        currentStyle.borderRadius = std::stof(value);
                    }
                }
            }
        }
    }
}

void StyleSheet::loadFromFile(const std::string& path) {
    std::ifstream file(path);
    if (file.is_open()) {
        std::stringstream buffer;
        buffer << file.rdbuf();
        loadFromString(buffer.str());
    }
}

}}
