#pragma once

#include "window.hpp"
#include "renderer.hpp"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace hala {
namespace gui {

enum class MouseButton {
    Left,
    Right,
    Middle
};

enum class KeyCode {
    Unknown = 0,
    Backspace = VK_BACK,
    Tab = VK_TAB,
    Enter = VK_RETURN,
    Shift = VK_SHIFT,
    Control = VK_CONTROL,
    Alt = VK_MENU,
    Pause = VK_PAUSE,
    CapsLock = VK_CAPITAL,
    Escape = VK_ESCAPE,
    Space = VK_SPACE,
    PageUp = VK_PRIOR,
    PageDown = VK_NEXT,
    End = VK_END,
    Home = VK_HOME,
    Left = VK_LEFT,
    Up = VK_UP,
    Right = VK_RIGHT,
    Down = VK_DOWN,
    Insert = VK_INSERT,
    Delete = VK_DELETE,
    Key0 = '0', Key1, Key2, Key3, Key4, Key5, Key6, Key7, Key8, Key9,
    A = 'A', B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    F1 = VK_F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12
};

struct MouseEvent {
    int x, y;
    MouseButton button;
    bool shift, ctrl, alt;
    int delta;
};

struct KeyEvent {
    KeyCode key;
    bool shift, ctrl, alt;
    wchar_t character;
    bool isRepeat;
};

class Widget {
public:
    Widget();
    virtual ~Widget();

    virtual void draw(Renderer* renderer) = 0;
    virtual void update(float deltaTime) {}

    void setPosition(float x, float y);
    void setSize(float width, float height);
    void setBounds(const Rect& bounds);

    Point getPosition() const { return Point(bounds_.x, bounds_.y); }
    float getWidth() const { return bounds_.width; }
    float getHeight() const { return bounds_.height; }
    Rect getBounds() const { return bounds_; }

    void setVisible(bool visible) { visible_ = visible; }
    bool isVisible() const { return visible_; }

    void setEnabled(bool enabled) { enabled_ = enabled; }
    bool isEnabled() const { return enabled_; }

    void setParent(Widget* parent);
    Widget* getParent() const { return parent_; }

    void addChild(Widget* child);
    void removeChild(Widget* child);
    const std::vector<Widget*>& getChildren() const { return children_; }

    bool containsPoint(float x, float y) const;

    virtual void onMouseEnter() {}
    virtual void onMouseLeave() {}
    virtual void onMouseMove(const MouseEvent& e) {}
    virtual void onMouseDown(const MouseEvent& e) {}
    virtual void onMouseUp(const MouseEvent& e) {}
    virtual void onMouseWheel(const MouseEvent& e) {}
    virtual void onClick() {}
    virtual void onDoubleClick() {}

    virtual void onKeyDown(const KeyEvent& e) {}
    virtual void onKeyUp(const KeyEvent& e) {}
    virtual void onChar(wchar_t c) {}

    virtual void onFocus() {}
    virtual void onBlur() {}

    virtual void onResize(float width, float height) {}

protected:
    Rect bounds_;
    bool visible_;
    bool enabled_;
    bool hovered_;
    bool focused_;
    Widget* parent_;
    std::vector<Widget*> children_;
};

class Button : public Widget {
public:
    Button(const std::wstring& text = L"");

    void draw(Renderer* renderer) override;

    void setText(const std::wstring& text) { text_ = text; }
    std::wstring getText() const { return text_; }

    void setBackgroundColor(const Color& color) { bgColor_ = color; }
    void setTextColor(const Color& color) { textColor_ = color; }
    void setHoverColor(const Color& color) { hoverColor_ = color; }
    void setPressedColor(const Color& color) { pressedColor_ = color; }

    void setOnClick(std::function<void()> callback) { onClickCallback_ = callback; }

    void onMouseEnter() override { hovered_ = true; }
    void onMouseLeave() override { hovered_ = false; pressed_ = false; }
    void onMouseDown(const MouseEvent& e) override;
    void onMouseUp(const MouseEvent& e) override;

private:
    std::wstring text_;
    Color bgColor_;
    Color textColor_;
    Color hoverColor_;
    Color pressedColor_;
    bool pressed_;
    std::function<void()> onClickCallback_;
};

class Label : public Widget {
public:
    Label(const std::wstring& text = L"");

    void draw(Renderer* renderer) override;

    void setText(const std::wstring& text) { text_ = text; }
    std::wstring getText() const { return text_; }

    void setTextColor(const Color& color) { textColor_ = color; }
    void setFontSize(float size) { fontSize_ = size; }
    void setAlignment(DWRITE_TEXT_ALIGNMENT halign, DWRITE_PARAGRAPH_ALIGNMENT valign) {
        halign_ = halign;
        valign_ = valign;
    }

private:
    std::wstring text_;
    Color textColor_;
    float fontSize_;
    DWRITE_TEXT_ALIGNMENT halign_;
    DWRITE_PARAGRAPH_ALIGNMENT valign_;
};

class TextBox : public Widget {
public:
    TextBox(const std::wstring& text = L"");

    void draw(Renderer* renderer) override;

    void setText(const std::wstring& text);
    std::wstring getText() const { return text_; }

    void setPlaceholder(const std::wstring& placeholder) { placeholder_ = placeholder; }
    void setTextColor(const Color& color) { textColor_ = color; }
    void setBackgroundColor(const Color& color) { bgColor_ = color; }
    void setBorderColor(const Color& color) { borderColor_ = color; }

    void setReadOnly(bool readOnly) { readOnly_ = readOnly; }
    bool isReadOnly() const { return readOnly_; }

    void setOnTextChanged(std::function<void(const std::wstring&)> callback) {
        onTextChangedCallback_ = callback;
    }

    void onMouseDown(const MouseEvent& e) override;
    void onKeyDown(const KeyEvent& e) override;
    void onChar(wchar_t c) override;
    void onFocus() override { focused_ = true; }
    void onBlur() override { focused_ = false; cursorPos_ = 0; }

private:
    std::wstring text_;
    std::wstring placeholder_;
    Color textColor_;
    Color bgColor_;
    Color borderColor_;
    bool readOnly_;
    int cursorPos_;
    float cursorBlinkTime_;
    std::function<void(const std::wstring&)> onTextChangedCallback_;
};

class CheckBox : public Widget {
public:
    CheckBox(const std::wstring& text = L"");

    void draw(Renderer* renderer) override;

    void setChecked(bool checked);
    bool isChecked() const { return checked_; }

    void setText(const std::wstring& text) { text_ = text; }
    std::wstring getText() const { return text_; }

    void setOnChanged(std::function<void(bool)> callback) {
        onChangedCallback_ = callback;
    }

    void onMouseDown(const MouseEvent& e) override;

private:
    std::wstring text_;
    bool checked_;
    std::function<void(bool)> onChangedCallback_;
};

class Slider : public Widget {
public:
    Slider(float min = 0.0f, float max = 100.0f, float value = 0.0f);

    void draw(Renderer* renderer) override;

    void setValue(float value);
    float getValue() const { return value_; }

    void setRange(float min, float max);
    float getMin() const { return min_; }
    float getMax() const { return max_; }

    void setOnValueChanged(std::function<void(float)> callback) {
        onValueChangedCallback_ = callback;
    }

    void onMouseDown(const MouseEvent& e) override;
    void onMouseMove(const MouseEvent& e) override;
    void onMouseUp(const MouseEvent& e) override;

private:
    float min_, max_, value_;
    bool dragging_;
    std::function<void(float)> onValueChangedCallback_;
};

class Panel : public Widget {
public:
    Panel();

    void draw(Renderer* renderer) override;

    void setBackgroundColor(const Color& color) { bgColor_ = color; }
    void setBorderColor(const Color& color) { borderColor_ = color; }
    void setBorderWidth(float width) { borderWidth_ = width; }

private:
    Color bgColor_;
    Color borderColor_;
    float borderWidth_;
};

}}
