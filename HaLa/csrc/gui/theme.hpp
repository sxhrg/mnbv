#pragma once

#include <string>
#include <unordered_map>
#include <memory>
#include "renderer.hpp"

namespace hala {
namespace gui {

enum class ThemeMode {
    Light,
    Dark,
    Auto
};

struct ColorScheme {
    Color background;
    Color foreground;
    Color primary;
    Color secondary;
    Color accent;
    Color border;
    Color hover;
    Color pressed;
    Color disabled;
    Color text;
    Color textSecondary;
    Color success;
    Color warning;
    Color error;
};

class Theme {
public:
    Theme();
    ~Theme();

    void setMode(ThemeMode mode);
    ThemeMode getMode() const { return mode_; }

    const ColorScheme& getColorScheme() const;

    void setLightColors(const ColorScheme& colors) { lightColors_ = colors; }
    void setDarkColors(const ColorScheme& colors) { darkColors_ = colors; }

    Color getColor(const std::string& name) const;
    void setColor(const std::string& name, const Color& color);

    float getSpacing() const { return spacing_; }
    void setSpacing(float spacing) { spacing_ = spacing; }

    float getBorderRadius() const { return borderRadius_; }
    void setBorderRadius(float radius) { borderRadius_ = radius; }

    float getBorderWidth() const { return borderWidth_; }
    void setBorderWidth(float width) { borderWidth_ = width; }

    std::wstring getFontFamily() const { return fontFamily_; }
    void setFontFamily(const std::wstring& family) { fontFamily_ = family; }

    float getFontSize() const { return fontSize_; }
    void setFontSize(float size) { fontSize_ = size; }

    static Theme& getDefault();

private:
    void initializeDefaultColors();

    ThemeMode mode_;
    ColorScheme lightColors_;
    ColorScheme darkColors_;
    std::unordered_map<std::string, Color> customColors_;

    float spacing_;
    float borderRadius_;
    float borderWidth_;
    std::wstring fontFamily_;
    float fontSize_;
};

class StyleSheet {
public:
    struct Style {
        Color backgroundColor;
        Color foregroundColor;
        Color borderColor;
        float borderWidth;
        float borderRadius;
        float padding;
        float margin;
        std::wstring fontFamily;
        float fontSize;
        bool bold;
        bool italic;
    };

    StyleSheet();

    void setStyle(const std::string& selector, const Style& style);
    const Style* getStyle(const std::string& selector) const;

    void loadFromString(const std::string& css);
    void loadFromFile(const std::string& path);

private:
    std::unordered_map<std::string, Style> styles_;
};

}}
